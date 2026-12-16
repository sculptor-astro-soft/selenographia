/* Selenographia — pruebas del núcleo (sin GTK).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior.
 * Uso: tests/test_core   (desde la raíz del repo: lee data/moon/features.tsv) */
#include "../core/moon.h"
#include "../core/sltime.h"
#include "../core/features.h"
#include "../core/place.h"
#include "../core/limb.h"
#include "../core/obs.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../core/sas_compat.h"

static int fails, checks;

#define CHECK(cond, ...) do { checks++; if (!(cond)) { fails++; printf("FALLA %s:%d: ", __FILE__, __LINE__); \
    printf(__VA_ARGS__); printf("\n"); } } while (0)
#define NEAR(a, b, tol) CHECK(fabs((a) - (b)) <= (tol), "%s = %.6f, se esperaba %.6f ± %g", #a, (double)(a), (double)(b), (double)(tol))

static void test_time(void)
{
    double jd;
    CHECK(sl_parse_iso("2026-12-01T21:05:30", &jd), "parse");
    NEAR(jd, 2461376.379, 1e-3);
    char s[40];
    sl_fmt_iso(jd, s, sizeof s, 'T');
    CHECK(!strcmp(s, "2026-12-01T21:05:30Z"), "fmt %s", s);
    CHECK(!sl_parse_iso("2026-13-01", &jd), "mes 13");
    NEAR(sl_jd(1992, 4, 12, 0, 0, 0), 2448724.5, 1e-9);
    NEAR(sl_delta_t(sl_jd(2026, 1, 1, 0, 0, 0)), 75.0, 8.0);
}

/* Meeus, ejemplos 47.a, 48.a y 53.a (1992 abril 12, 0 h TD). */
static void test_meeus(void)
{
    SlMoon m;
    double jde = 2448724.5;
    sl_moon_tt(jde, jde, NULL, &m);
    NEAR(m.lambda, 133.167265, 2e-4);   /* aparente; la nutación es la de baja precisión */
    NEAR(m.beta, -3.229126, 1e-6);
    NEAR(m.dist_km, 368409.7, 0.1);
    NEAR(m.ra, 134.688470, 2e-4);
    NEAR(m.dec, 13.768368, 2e-4);
    NEAR(m.hp, 0.991990, 1e-5);
    NEAR(m.l_opt, -1.206, 1e-3);
    NEAR(m.b_opt, 4.194, 1e-3);
    NEAR(m.l_phys, -0.025, 1e-3);
    NEAR(m.b_phys, 0.006, 1e-3);
    NEAR(m.l_geo, -1.23, 0.006);
    NEAR(m.b_geo, 4.20, 0.006);
    NEAR(m.P_geo, 15.08, 0.006);
    /* Sin sitio, la libración "vista" es la geocéntrica. */
    NEAR(m.l, m.l_geo, 1e-6);
    NEAR(m.b, m.b_geo, 1e-6);
    NEAR(m.P, m.P_geo, 1e-6);
    NEAR(m.sun_l, 67.89, 0.02);
    NEAR(m.sun_b, 1.46, 0.01);
    NEAR(m.illum, 0.6786, 2e-4);
    NEAR(m.chi, 285.0, 0.1);
}

static void test_moon_site(void)
{
    SlSite mvd = { -34.90, -56.17, 30, "Montevideo" };
    SlMoon m, g;
    double jd = sl_jd(2026, 12, 1, 6, 0, 0);
    sl_moon(jd, &mvd, &m);
    sl_moon(jd, NULL, &g);
    /* La luna nueva del 9 de noviembre de 2026 fue a las 07:02 UT. */
    double nm = sl_prev_new_moon(jd);
    NEAR(nm, sl_jd(2026, 11, 9, 7, 2, 0), 3.0 / 1440);
    NEAR(m.age, jd - nm, 1e-6);
    CHECK(!m.waxing, "menguante");
    /* Topocéntrica: el semidiámetro y la libración se mueven, pero poco. */
    CHECK(fabs(m.l - g.l) < 1.1 && fabs(m.b - g.b) < 1.1, "libración topocéntrica %.2f %.2f / %.2f %.2f", m.l, m.b, g.l, g.b);
    CHECK(m.sd > 880 && m.sd < 1010, "semidiámetro %.1f", m.sd);
    /* Ida y vuelta selenográficas ↔ disco. */
    for (double lat = -80; lat <= 80; lat += 20)
        for (double lon = -80; lon <= 80; lon += 20) {
            double xi, eta, lo, la;
            double z = sl_sel_to_disk(&m, lon, lat, &xi, &eta);
            if (z <= 0) continue;
            CHECK(sl_disk_to_sel(&m, xi, eta, &lo, &la), "disco");
            NEAR(lo, lon, 1e-6);
            NEAR(la, lat, 1e-6);
        }
    /* El punto subobservador está en el centro del disco. */
    double xi, eta;
    NEAR(sl_sel_to_disk(&m, m.l, m.b, &xi, &eta), 1.0, 1e-9);
    /* Altura del Sol: 90° en el punto subsolar, 0 en el terminador. */
    NEAR(sl_sun_alt_at(&m, m.sun_l, m.sun_b), 90.0, 1e-6);
    NEAR(sl_sun_alt_at(&m, m.sun_l + 90, 0), 0.0, fabs(m.sun_b) + 1e-6);
    /* La colongitud vuelve a valer lo mismo un mes sinódico (±1 día) después. */
    double t = sl_next_colong(jd + 1, m.colong);
    CHECK(fabs(t - jd - 29.53) < 1.0, "misma colongitud a los %.2f días", t - jd);
    double r, tr, s;
    sl_moon_riseset(sl_jd(2026, 12, 1, 3, 0, 0), &mvd, &r, &tr, &s);
    CHECK(!isnan(r) && !isnan(s) && !isnan(tr), "salida, tránsito y puesta");
    sl_moon(r, &mvd, &m);
    NEAR(m.alt, -0.5667 - m.sd / 3600.0, 0.01);
}

static SlFeatures FS;

static void test_features(void)
{
    char err[256];
    int ok = sl_features_load("data/moon/features.tsv", &FS, err, sizeof err);
    if (ok != 0) ok = sl_features_load("share/selenographia/moon/features.tsv", &FS, err, sizeof err);   /* el zip de Windows */
    CHECK(ok == 0, "%s", err);
    if (ok) return;
    CHECK(FS.n > 9000, "%d formaciones", FS.n);
    int k = sl_features_find(&FS, "Copernicus");
    CHECK(k >= 0, "Copernicus");
    if (k >= 0) {
        NEAR(FS.f[k].lat, 9.62, 0.01);
        NEAR(FS.f[k].lon, -20.08, 0.01);
        CHECK(FS.f[k].type == SL_FT_CRATER, "tipo");
    }
    CHECK(sl_features_find(&FS, "copernicus") == k, "mayúsculas");
    int s = sl_features_find(&FS, "Copernicus A");
    CHECK(s >= 0 && FS.f[s].type == SL_FT_SATELLITE && FS.f[s].parent == k, "satélite");
    CHECK(sl_features_find(&FS, "Schrödinger") >= 0, "tildes");
    int out[10];
    int n = sl_features_search(&FS, "imbri", out, 10);
    CHECK(n >= 1 && !strcmp(FS.f[out[0]].name, "Mare Imbrium"), "búsqueda mare imbrium");
    n = sl_features_search(&FS, "showers", out, 10);
    CHECK(n >= 1 && !strcmp(FS.f[out[0]].name, "Mare Imbrium"), "búsqueda en inglés");
    int at = sl_features_at(&FS, -20.0, 9.6, 0, 20);
    CHECK(at == k, "formación en el centro de Copernicus: %s", at >= 0 ? FS.f[at].name : "-");
    CHECK(sl_features_find(&FS, "Mare Orientale") >= 0, "cara oculta / limbo");
}

static void test_place(void)
{
    /* Una semejanza conocida, con espejo, y sus formaciones. */
    SlPlace truth, p;
    sl_place_from_circle(&truth, 812.5, -3100.0, 3850.0, 33.0, 1);
    SlTie t[4];
    const double pts[4][2] = { { -0.47, 0.02 }, { -0.20, -0.62 }, { -0.55, 0.40 }, { -0.30, 0.10 } };
    for (int i = 0; i < 4; i++) {
        t[i].xi = pts[i][0];
        t[i].eta = pts[i][1];
        sl_place_disk_to_img(&truth, t[i].xi, t[i].eta, &t[i].x, &t[i].y);
        t[i].x += (i % 2 ? 0.4 : -0.3);   /* errores de marcado */
        t[i].y += (i % 2 ? -0.2 : 0.5);
    }
    CHECK(sl_place_solve(&p, t, 2, 0, 1), "dos formaciones");
    NEAR(sl_place_radius_px(&p), 3850.0, 10.0);
    NEAR(sl_place_angle(&p), 33.0, 0.2);
    CHECK(sl_place_solve(&p, t, 4, 3850.0, -1), "cuatro, paridad libre");
    CHECK(p.mirror == 1, "paridad detectada");
    NEAR(sl_place_angle(&p), 33.0, 0.05);
    CHECK(p.rms_px < 1.0, "residuo %.2f", p.rms_px);
    double cx, cy;
    sl_place_center(&p, &cx, &cy);
    NEAR(cx, 812.5, 1.5);
    NEAR(cy, -3100.0, 1.5);
    /* Centro y radio del limbo más una formación: el giro. */
    CHECK(sl_place_rotation(&p, 812.5, -3100.0, 3850.0, 1, t, 1), "giro");
    NEAR(sl_place_angle(&p), 33.0, 0.05);
    double x, y, xi, eta;
    sl_place_disk_to_img(&p, 0.1, 0.2, &x, &y);
    sl_place_img_to_disk(&p, x, y, &xi, &eta);
    NEAR(xi, 0.1, 1e-9);
    NEAR(eta, 0.2, 1e-9);
}

/* Una imagen sintética con un arco del limbo iluminado y el terminador tocando el borde. */
static void test_limb(void)
{
    const int W = 800, H = 600;
    PmImage *img = pm_image_new(W, H, 1);
    double cx = -1200, cy = 300, R = 1500;   /* el limbo cruza la imagen */
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            double u = (x - cx) / R, v = (y - cy) / R, r2 = u * u + v * v, val = 200;
            if (r2 < 1) val = (u > 0.62 + 0.05 * v) ? 9000 + 300 * sin(x * 0.3) : 300;   /* terminador en u = 0.62 */
            img->data[(size_t)y * W + x] = (float)(val + (rand() % 41 - 20));
        }
    SlLimbFit f;
    CHECK(sl_limb_fit(img, R, &f) && f.ok, "limbo: %s", f.msg);
    NEAR(f.cx, cx, 2.0);
    NEAR(f.cy, cy, 2.0);
    pm_image_free(img);
}

static void test_obs(void)
{
    char dir[] = "/tmp/selenographia-test-XXXXXX";
    if (!mkdtemp(dir)) return;
    SlInstrument in;
    sl_instrument_default(&in);
    snprintf(in.id, sizeof in.id, "refr80-sv205");
    snprintf(in.name, sizeof in.name, "Refractor 80 f/15 + SV205");
    in.focal_mm = 1200;
    in.pixel_um = 1.45;
    in.sensor_w = 3264;
    in.sensor_h = 2448;
    in.mirror = 1;
    NEAR(sl_instrument_scale(&in), 0.2492, 1e-3);
    SlSite site = { -34.9, -56.17, 30, "Montevideo" };
    double jd = sl_jd(2026, 12, 20, 23, 30, 0);
    SlObs *o = sl_obs_new(dir, jd, &in, "Observador", &site);
    char err[256], msg[256];
    CHECK(sl_obs_add_image(o, "/tmp/x.fits", SL_KIND_IMAGE, 4000, 3000, 0, 0, 0, err, sizeof err) < 0, "sensor más grande");
    CHECK(sl_obs_add_image(o, "/tmp/x.fits", SL_KIND_IMAGE, 1600, 1200, 0, 1200, 1.45, err, sizeof err) == 0, "%s", err);
    CHECK(sl_obs_add_image(o, "/tmp/y.fits", SL_KIND_IMAGE, 1600, 1200, 0, 600, 1.45, err, sizeof err) < 0, "focal distinta");
    CHECK(sl_obs_add_image(o, "/tmp/d.png", SL_KIND_DRAWING, 900, 900, 0, 0, 0, err, sizeof err) == 1, "%s", err);

    /* Ubicar la imagen 0 con tres formaciones sintéticas, a la escala del instrumento. */
    SlMoon m;
    sl_obs_moon(o, &o->images[0], &m);
    double R = sl_obs_radius_px(o, &o->images[0]);
    CHECK(R > 3550 && R < 4100, "radio %.0f px", R);   /* diámetro ~7100–8100 px */
    SlPlace truth;
    sl_place_from_circle(&truth, 300, -2500, R, -20.0, 1);
    const char *names[3] = { "Copernicus", "Eratosthenes", "Reinhold" };
    SlImage *im = &o->images[0];
    for (int i = 0; i < 3; i++) {
        int k = sl_features_find(&FS, names[i]);
        double xi, eta;
        sl_sel_to_disk(&m, FS.f[k].lon, FS.f[k].lat, &xi, &eta);
        sl_place_disk_to_img(&truth, xi, eta, &im->ties[i].x, &im->ties[i].y);
        snprintf(im->ties[i].feature, sizeof im->ties[i].feature, "%s", names[i]);
    }
    im->nties = 3;
    CHECK(sl_image_locate(o, im, &FS, 1, msg, sizeof msg), "%s", msg);
    CHECK(im->placement == SL_PLACE_FEATURES && im->place.mirror == 1, "ubicada: %s", msg);
    NEAR(sl_place_angle(&im->place), -20.0, 0.01);
    CHECK(sl_obs_save(o, err, sizeof err) == 0, "%s", err);
    SlObs *b = sl_obs_load(o->dir, err, sizeof err);
    CHECK(b != NULL, "%s", err);
    if (b) {
        CHECK(b->nimages == 2 && b->images[1].kind == SL_KIND_DRAWING, "imágenes");
        CHECK(b->has_site && fabs(b->site.lat + 34.9) < 1e-9, "sitio");
        CHECK(b->images[0].nties == 3 && !strcmp(b->images[0].ties[1].feature, "Eratosthenes"), "formaciones");
        NEAR(b->images[0].place.a, im->place.a, 1e-15);
        NEAR(b->jd, jd, 1.0 / 86400);
        sl_obs_seal(b);
        CHECK(sl_obs_add_image(b, "/tmp/z.fits", SL_KIND_IMAGE, 100, 100, 0, 0, 0, err, sizeof err) < 0, "sellada");
        sl_obs_add_note(b, "nota después del sello");
        sl_obs_save(b, err, sizeof err);
        sl_obs_free(b);
        b = sl_obs_load(o->dir, err, sizeof err);
        CHECK(b && b->sealed && b->nnotes == 1, "sello y nota");
        sl_obs_free(b);
    }
    int n;
    char **v = sl_obs_list(dir, &n);
    CHECK(n == 1, "lista");
    sl_strv_free(v, n);
    sl_obs_free(o);
    sas_rmtree(dir);
}

int main(void)
{
    test_time();
    test_meeus();
    test_moon_site();
    test_features();
    test_place();
    test_limb();
    if (FS.n) test_obs();
    sl_features_free(&FS);
    printf("%d comprobaciones, %d fallas\n", checks, fails);
    return fails != 0;
}
