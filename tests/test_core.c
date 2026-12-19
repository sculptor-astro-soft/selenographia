/* Selenographia — pruebas del núcleo (sin GTK).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior.
 * Uso: tests/test_core   (desde la raíz del repo: lee data/moon/features.tsv) */
#include "../core/moon.h"
#include "../core/sltime.h"
#include "../core/features.h"
#include "../core/place.h"
#include "../core/limb.h"
#include "../core/obs.h"
#include "../core/slz.h"
#include "../core/relief.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <zlib.h>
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

/* Escribe un .slz como tools/zones.py (predictor O + N − NO y zlib), para las pruebas. */
static int write_slz(const char *path, int ppd, int lat_min, int lon_min, int w, int h, const int16_t *v)
{
    size_t n = (size_t)w * h;
    unsigned char *res = malloc(n * 2);
    uLongf zl = compressBound((uLong)(n * 2));
    unsigned char *z = malloc(zl);
    int hmin = 32767, hmax = -32768;
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int o = i ? v[(size_t)j * w + i - 1] : 0, nn = j ? v[(size_t)(j - 1) * w + i] : 0;
            int no = i && j ? v[(size_t)(j - 1) * w + i - 1] : 0, x = v[(size_t)j * w + i];
            unsigned r = (unsigned)(x - (o + nn - no)) & 0xFFFF;
            res[2 * ((size_t)j * w + i)] = r & 0xFF;
            res[2 * ((size_t)j * w + i) + 1] = r >> 8;
            if (x < hmin) hmin = x;
            if (x > hmax) hmax = x;
        }
    compress2(z, &zl, res, (uLong)(n * 2), 6);
    unsigned char hd[32] = { 'S', 'L', 'Z', '1' };
    int f[8] = { ppd, lat_min, lon_min, w, h, hmin, hmax, 1 };
    for (int k = 0; k < 8; k++) { hd[4 + 2 * k] = f[k] & 0xFF; hd[5 + 2 * k] = (f[k] >> 8) & 0xFF; }
    for (int k = 0; k < 4; k++) hd[20 + k] = (zl >> (8 * k)) & 0xFF;
    FILE *fp = fopen(path, "wb");
    int ok = fp && fwrite(hd, 1, 32, fp) == 32 && fwrite(z, 1, zl, fp) == zl;
    if (fp) fclose(fp);
    free(res);
    free(z);
    return ok;
}

static void sel(double lon, double lat, double v[3])
{
    v[0] = cos(lat * M_PI / 180) * cos(lon * M_PI / 180);
    v[1] = cos(lat * M_PI / 180) * sin(lon * M_PI / 180);
    v[2] = sin(lat * M_PI / 180);
}

/* Relieve sintético: un llano con un cono de 3 km en (0.03125°, 0.03125°), el centro de un píxel de 16 px/grado,
 * y una zona de 64 px/grado con una rampa. Con el Sol a 5° desde el Este, la sombra del cono llega a ~39,5 km
 * hacia el Oeste: L·tan(5° − L/R) + L²/2R = 3 km (sin la curvatura serían 34,3). */
static void test_relief(void)
{
    const int W = 5760, H = 2880;
    int16_t *g = calloc((size_t)W * H, sizeof *g);
    const double pk = 0.5 / 16, Hm = 3000, rad_km = 8;
    for (int j = H / 2 - 12; j < H / 2 + 12; j++)
        for (int i = -12; i < 12; i++) {
            double lon = (i + 0.5) / 16, lat = 90 - (j + 0.5) / 16;
            double d = hypot(lon - pk, lat - pk) * M_PI / 180 * SL_MOON_RADIUS_KM;
            if (d < rad_km) g[(size_t)j * W + (i + W) % W] = (int16_t)lrint(Hm * (1 - d / rad_km));
        }
    char dir[256], gp[300], zp[320];
    snprintf(dir, sizeof dir, "/tmp/sl_relief_%d", (int)getpid());
    mkdir(dir, 0755);
    snprintf(gp, sizeof gp, "%s/relief16.slz", dir);
    CHECK(write_slz(gp, 16, -90, 0, W, H, g), "escribir el global");
    /* Zona de 64 px/grado de 0° a 10°N, 20° a 30°E: rampa de 1 m por columna. */
    int16_t *zv = malloc(640 * 640 * sizeof *zv);
    for (int j = 0; j < 640; j++)
        for (int i = 0; i < 640; i++) zv[j * 640 + i] = (int16_t)(i - 300);
    snprintf(zp, sizeof zp, "%s/z064_N00_020.slz", dir);
    CHECK(write_slz(zp, 64, 0, 20, 640, 640, zv), "escribir la zona");

    SlzGrid sg;
    char err[200];
    CHECK(slz_read(zp, &sg, err, sizeof err) == 0, "leer la zona: %s", err);
    CHECK(sg.ppd == 64 && sg.w == 640 && sg.lat_min == 0 && sg.lon_min == 20 && sg.hmin == -300 && sg.hmax == 339,
          "cabecera %d %d %d %d %d %d", sg.ppd, sg.w, sg.lat_min, sg.lon_min, sg.hmin, sg.hmax);
    int same = 1;
    for (int k = 0; k < 640 * 640; k++) same &= sg.v[k] == zv[k];
    CHECK(same, "la zona se lee igual que se escribió");
    slz_free(&sg);

    const char *dirs[1] = { dir };
    Relief *r = relief_new(gp, dirs, 1, 8 << 20);
    CHECK(r != NULL, "relief_new");
    if (!r) return;
    NEAR(relief_height(r, pk, pk, 2), Hm, 1);
    NEAR(relief_height(r, 40, 40, 2), 0, 1e-9);
    CHECK(relief_level_for(1.0 / 8) == 0 && relief_level_for(1.0 / 40) == 1 && relief_level_for(1.0 / 200) == 2,
          "niveles por acercamiento");
    char nm[40];
    relief_zone_name((RlZone){ 2, -20, 340 }, nm, sizeof nm);
    CHECK(!strcmp(nm, "z128_S20_340.slz"), "nombre %s", nm);
    CHECK(relief_zone_exists((RlZone){ 1, 0, 350 }) && !relief_zone_exists((RlZone){ 1, 0, 180 }), "zonas que existen");

    /* La zona aparece al prepararla; a 128 no está y se usa la de 64. Faltan las otras tres de 20°–40°E. */
    relief_begin(r);
    RlZone miss[8];
    int nm2 = relief_prepare(r, 1, 1, 15, 21, 35, miss, 8);
    CHECK(nm2 == 3, "faltan %d zonas (se esperaban 3)", nm2);
    CHECK(relief_level_at(r, 25.0, 5.0, 2) == 1, "nivel en la zona: %d", relief_level_at(r, 25, 5, 2));
    NEAR(relief_height(r, 20 + (100 + 0.5) / 64, 5, 2), 100 - 300, 1e-6);
    double ge, gn;
    relief_gradient(r, 25, 5, 1, 0, &ge, &gn);
    NEAR(ge, 1.0 / (SL_MOON_RADIUS_KM * 1000 * M_PI / 180 / 64 * cos(5 * M_PI / 180)), 1e-4);
    NEAR(gn, 0, 1e-9);

    /* Sombra del cono con el Sol a 5° sobre el horizonte del pico, desde el Este. */
    double u[3], b[3];
    sel(pk + 85, pk, u);
    double tip = 0;
    for (double km = 2; km <= 70; km += 0.5) {
        double lon = pk - km / (SL_MOON_RADIUS_KM * M_PI / 180);
        sel(lon, pk, b);
        double f = relief_sunlit(r, b, relief_height(r, lon, pk, 0), u, 0);
        if (f < 0.5) tip = km;
    }
    NEAR(tip, 39.5, 1.5);
    sel(pk + 20.0 / (SL_MOON_RADIUS_KM * M_PI / 180), pk, b);
    NEAR(relief_sunlit(r, b, 0, u, 0), 1, 0);   /* del lado del Sol, nada lo tapa */
    sel(pk - 20.0 / (SL_MOON_RADIUS_KM * M_PI / 180), pk + 0.5, b);
    NEAR(relief_sunlit(r, b, 0, u, 0), 1, 0);   /* al costado de la sombra */
    /* La cima sigue al Sol aunque el llano ya esté de noche (Sol 1° bajo el horizonte del pico): 3 km alcanzan. */
    sel(pk - 89 - 1, pk, u);
    sel(pk + 1, pk, b);
    NEAR(relief_sunlit(r, b, 0, u, 0), 0, 0);
    sel(pk, pk, b);
    sel(pk - 91, pk, u);
    CHECK(relief_sunlit(r, b, Hm, u, 0) > 0.99, "la cima iluminada detrás del terminador: %g",
          relief_sunlit(r, b, Hm, u, 0));
    relief_free(r);
    remove(zp);
    remove(gp);
    rmdir(dir);
    free(zv);
    free(g);
}

/* Copernicus con el relieve real (data/moon/relief16.slz, 16 px/grado; se saltea si no está). Con el Sol a 4° sobre
 * la cresta del borde Este, a la mañana, la sombra del borde cae sobre el fondo hacia el Oeste y tiene que llegar
 * hasta donde el rayo rasante desde la cresta vuelve a tocar el terreno del mismo relieve, con la curvatura. La
 * profundidad (cresta menos fondo) tiene que estar cerca de los 3,8 km medidos por LOLA, aunque 16 px/grado
 * (1,9 km) la achica un poco. */
static void test_copernicus(void)
{
    const char *dirs[1] = { NULL };
    Relief *r = relief_new("data/moon/relief16.slz", dirs, 0, 0);
    if (!r) {
        printf("(sin data/moon/relief16.slz: se saltea la prueba de Copernicus)\n");
        return;
    }
    const double lat = 9.62, lon0 = -20.08, kmdeg = SL_MOON_RADIUS_KM * M_PI / 180 * cos(lat * M_PI / 180);
    /* La cresta Este: lo más alto entre 30 y 70 km al Este del centro; el fondo: lo más bajo a menos de 25 km. */
    double crest = -1e9, ccrest = 0, floor_h = 1e9;
    for (double km = 30; km <= 70; km += 0.25) {
        double h = relief_height(r, lon0 + km / kmdeg, lat, 0);
        if (h > crest) crest = h, ccrest = km;
    }
    for (double km = -25; km <= 25; km += 0.25) floor_h = fmin(floor_h, relief_height(r, lon0 + km / kmdeg, lat, 0));
    double depth = crest - floor_h;
    CHECK(depth > 2600 && depth < 4300, "profundidad de Copernicus %.0f m (LOLA: unos 3800 m)", depth);
    /* El Sol a 4° sobre el horizonte de la cresta, desde el Este (a 16 px/grado la pared interna queda en unos 9°:
     * con el Sol más alto no hace sombra). */
    const double e = 4.0;
    double clon = lon0 + ccrest / kmdeg, u[3], b[3], up[3];
    sel(clon, lat, up);
    /* El Este local de la cresta, levantado e grados: el Sol de la mañana sobre su horizonte. */
    const double east[3] = { -sin(clon * M_PI / 180), cos(clon * M_PI / 180), 0 };
    for (int k = 0; k < 3; k++) u[k] = cos(e * M_PI / 180) * east[k] + sin(e * M_PI / 180) * up[k];
    double tip = 0, expect = 0;
    int dark = 0;
    for (double km = 0.25; km < ccrest + 40; km += 0.25) {
        double lo = clon - km / kmdeg;
        sel(lo, lat, b);
        if (relief_sunlit(r, b, relief_height(r, lo, lat, 0), u, 0) < 0.5) dark = 1;
        else if (dark) { tip = km; break; }   /* la primera luz después de la sombra del borde */
    }
    /* Lo esperado: donde el rayo rasante desde la cresta vuelve a tocar el terreno, con la curvatura. */
    dark = 0;
    for (double km = 0.25; km < ccrest + 40; km += 0.25) {
        double ray = crest / 1000.0 - km * tan(e * M_PI / 180) + km * km / (2 * SL_MOON_RADIUS_KM);   /* la superficie se curva hacia abajo */
        if (relief_height(r, clon - km / kmdeg, lat, 0) / 1000.0 < ray) dark = 1;
        else if (dark) { expect = km; break; }
    }
    printf("Copernicus: cresta Este a %.1f km del centro, %.0f m sobre el fondo; con el Sol a %.0f° la sombra llega a "
           "%.1f km de la cresta (la geometría: %.1f km)\n", ccrest, depth, e, tip, expect);
    CHECK(expect > 10 && fabs(tip - expect) <= 2.0, "sombra del borde de Copernicus %.1f km, se esperaba %.1f ± 2", tip,
          expect);
    relief_free(r);
}

int main(void)
{
    test_time();
    test_meeus();
    test_moon_site();
    test_features();
    test_place();
    test_limb();
    test_relief();
    test_copernicus();
    if (FS.n) test_obs();
    sl_features_free(&FS);
    printf("%d comprobaciones, %d fallas\n", checks, fails);
    return fails != 0;
}
