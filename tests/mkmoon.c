/* Selenographia — imágenes lunares sintéticas con ubicación conocida, para probar.
 * Uso: tests/mkmoon DIR        (desde la raíz del repo: lee data/moon/features.tsv)
 *
 *   luna-crisium.fits  refractor 80 f/15 + SV205 (0.249″/px), 1600×1200, con el limbo iluminado
 *   luna-copernicus.fits  el mismo instrumento, sin limbo: se ubica con formaciones
 *   luna-afocal.fits   disco entero, 1000×1000, escala desconocida (celular al ocular)
 *
 * La Luna se dibuja con la efeméride: mares más oscuros, cráteres con borde y sombra del
 * lado opuesto al Sol, iluminación de Lommel-Seeliger. Imprime la ubicación verdadera.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "../core/moon.h"
#include "../core/sltime.h"
#include "../core/features.h"
#include "../core/place.h"
#include "../core/fits.h"
#include "../core/header.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define D2R (M_PI / 180.0)
#define KM_PER_DEG (2 * M_PI * SL_MOON_RADIUS_KM / 360.0)

typedef struct { float v[3]; float cosr, r; int dark; } Blob;

static Blob *blobs;
static int nblobs;

static void make_blobs(const SlFeatures *fs, double min_km)
{
    blobs = calloc((size_t)fs->n, sizeof *blobs);
    for (int i = 0; i < fs->n; i++) {
        const SlFeature *f = &fs->f[i];
        int dark = sl_ftype_is_dark(f->type);
        if (!dark && !(f->type == SL_FT_CRATER || f->type == SL_FT_SATELLITE)) continue;
        if (f->diam < (dark ? 40 : min_km)) continue;
        Blob *b = &blobs[nblobs++];
        memcpy(b->v, f->v, sizeof b->v);
        b->r = (float)(f->diam / 2 / KM_PER_DEG * D2R * (dark ? 0.8 : 1.0));
        b->cosr = (float)cos(b->r * (dark ? 1.15 : 1.25));
        b->dark = dark;
    }
}

/* Brillo de un punto del globo (vector unitario s), con el Sol en u. */
static double surface(const double s[3], const double u[3])
{
    double albedo = 0.85, relief = 0;
    for (int k = 0; k < nblobs; k++) {
        const Blob *b = &blobs[k];
        double c = s[0] * b->v[0] + s[1] * b->v[1] + s[2] * b->v[2];
        if (c < b->cosr) continue;
        double d = acos(fmin(1, c)) / b->r;   /* distancia al centro en radios del cráter */
        if (b->dark) { albedo -= 0.3 * fmin(1, fmax(0, (1.15 - d) / 0.35)); continue; }
        /* Pendiente local: el lado que mira al Sol más claro, el otro en sombra. */
        double t[3] = { b->v[0] - c * s[0], b->v[1] - c * s[1], b->v[2] - c * s[2] };   /* hacia el centro del cráter */
        double tl = sqrt(t[0] * t[0] + t[1] * t[1] + t[2] * t[2]) + 1e-12;
        double us = u[0] * s[0] + u[1] * s[1] + u[2] * s[2];
        double ut = (u[0] * t[0] + u[1] * t[1] + u[2] * t[2]) / tl;   /* Sol del lado del centro */
        (void)us;
        if (d < 0.85) relief += -0.35 * ut * sin(d / 0.85 * M_PI / 2);      /* pared interior */
        else if (d < 1.25) relief += 0.25 * ut * cos((d - 0.85) / 0.4 * M_PI / 2) + 0.05;   /* borde */
    }
    double mu0 = s[0] * u[0] + s[1] * u[1] + s[2] * u[2];
    return fmax(0, albedo) * fmax(0, mu0 + relief * fmin(1, 4 * mu0 + 0.2));
}

static void print_ties(const SlFeatures *fs, const SlMoon *m, const SlPlace *p, int W, int H, const char **names)
{
    for (int i = 0; names[i]; i++) {
        int k = sl_features_find(fs, names[i]);
        double xi, eta, x, y;
        if (k < 0 || sl_sel_to_disk(m, fs->f[k].lon, fs->f[k].lat, &xi, &eta) < 0) continue;
        sl_place_disk_to_img(p, xi, eta, &x, &y);
        if (x >= 0 && y >= 0 && x < W && y < H) printf("    %s en (%.1f, %.1f)\n", names[i], x + 1, y + 1);
    }
}

static int render(const char *path, int W, int H, const SlMoon *m, const SlPlace *p, double focal, double pix,
                  double jd, unsigned seed)
{
    PmImage *img = pm_image_new(W, H, 1);
    img->hdr = pm_header_new();
    double u[3] = { cos(m->sun_b * D2R) * cos(m->sun_l * D2R), cos(m->sun_b * D2R) * sin(m->sun_l * D2R), sin(m->sun_b * D2R) };
    srand(seed);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            double xi, eta, val = 400;
            sl_place_img_to_disk(p, x, y, &xi, &eta);
            double r2 = xi * xi + eta * eta;
            if (r2 < 1) {
                double z = sqrt(1 - r2), d[3] = { xi, eta, z }, s[3];
                for (int i = 0; i < 3; i++) s[i] = m->rot[0][i] * d[0] + m->rot[1][i] * d[1] + m->rot[2][i] * d[2];
                double b = surface(s, u);
                double mu0 = s[0] * u[0] + s[1] * u[1] + s[2] * u[2];
                double ls = mu0 > 0 ? 2 / (mu0 + z + 0.05) : 0;
                val = 400 + 36000 * b * fmin(ls, 2.5) / 1.0 + 1500 * (mu0 <= 0);   /* luz cenicienta */
            }
            img->data[(size_t)y * W + x] = (float)(val + (rand() % 301 - 150));
        }
    char date[40];
    sl_fmt_iso(jd, date, sizeof date, 'T');
    date[19] = 0;
    pm_header_set_str(img->hdr, "DATE-OBS", date, "UT");
    pm_header_set_double(img->hdr, "EXPTIME", 0.004, "s");
    if (focal > 0) pm_header_set_double(img->hdr, "FOCALLEN", focal, "mm");
    if (pix > 0) pm_header_set_double(img->hdr, "XPIXSZ", pix, "um");
    pm_header_set_str(img->hdr, "OBJECT", "Moon", NULL);
    char msg[256];
    int rc = pm_fits_write(path, img, 16, msg, sizeof msg);
    if (rc != 0) fprintf(stderr, "%s\n", msg);
    pm_image_free(img);
    return rc;
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    SlFeatures fs;
    char err[256];
    if (sl_features_load("data/moon/features.tsv", &fs, err, sizeof err) != 0) { fprintf(stderr, "%s\n", err); return 1; }
    make_blobs(&fs, 6);
    SlSite site = { -34.90, -56.17, 30, "Montevideo" };
    double jd = sl_jd(2026, 12, 20, 23, 30, 0);
    SlMoon m;
    sl_moon(jd, &site, &m);
    double scale = 206.264806 * 1.45 / 1200, R = m.sd / scale;
    char path[1024];

    /* 1. Mare Crisium con el limbo: el centro de la imagen un poco hacia el limbo desde el mar. */
    int k = sl_features_find(&fs, "Mare Crisium");
    double cx, cy;
    sl_sel_to_disk(&m, fs.f[k].lon, fs.f[k].lat, &cx, &cy);
    double rr = hypot(cx, cy);
    cx += cx / rr * 0.12;
    cy += cy / rr * 0.12;
    SlPlace p;
    /* Con la imagen espejada (diagonal) y la cámara girada 25°. */
    sl_place_from_circle(&p, 0, 0, R, 25.0, 1);
    double ix, iy;
    sl_place_disk_to_img(&p, cx, cy, &ix, &iy);
    sl_place_from_circle(&p, 800 - ix, 600 - iy, R, 25.0, 1);
    snprintf(path, sizeof path, "%s/luna-crisium.fits", dir);
    render(path, 1600, 1200, &m, &p, 1200, 1.45, jd, 1);
    double c0x, c0y;
    sl_place_center(&p, &c0x, &c0y);
    printf("%s: centro de la Luna (%.1f, %.1f), radio %.1f px, giro 25°, espejada\n", path, c0x + 1, c0y + 1, R);
    const char *t1[] = { "Picard", "Peirce", "Proclus", "Cleomedes", "Mare Crisium", NULL };
    print_ties(&fs, &m, &p, 1600, 1200, t1);

    /* 2. Copernicus, sin limbo, a la misma escala; la cámara girada −40°. */
    k = sl_features_find(&fs, "Copernicus");
    sl_sel_to_disk(&m, fs.f[k].lon, fs.f[k].lat, &cx, &cy);
    sl_place_from_circle(&p, 0, 0, R, -40.0, 1);
    sl_place_disk_to_img(&p, cx, cy, &ix, &iy);
    sl_place_from_circle(&p, 800 - ix, 600 - iy, R, -40.0, 1);
    snprintf(path, sizeof path, "%s/luna-copernicus.fits", dir);
    render(path, 1600, 1200, &m, &p, 1200, 1.45, jd + 20 / 1440.0, 2);
    printf("%s: giro −40°, espejada, radio %.1f px\n", path, R);
    const char *t2[] = { "Copernicus", "Eratosthenes", "Reinhold", "Stadius", "Gay-Lussac", NULL };
    print_ties(&fs, &m, &p, 1600, 1200, t2);

    /* 3. Disco entero afocal, escala desconocida. */
    sl_place_from_circle(&p, 500, 500, 440, -70.0, 0);
    snprintf(path, sizeof path, "%s/luna-afocal.fits", dir);
    render(path, 1000, 1000, &m, &p, 0, 0, jd + 40 / 1440.0, 3);
    printf("%s: radio 440 px, giro −70°, sin espejo\n", path);
    const char *t3[] = { "Tycho", "Copernicus", "Plato", "Mare Crisium", NULL };
    print_ties(&fs, &m, &p, 1000, 1000, t3);
    sl_features_free(&fs);
    free(blobs);
    return 0;
}
