/* Selenographia — el mapa ortográfico de la Luna.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "moonmap.h"
#include "../core/sltime.h"
#include "../core/relief.h"
#include "i18n.h"

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <pango/pangocairo.h>
#ifndef _WIN32
#include <fontconfig/fontconfig.h>
#include <pango/pangofc-fontmap.h>
#endif
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/sas_compat.h"

#define D2R (M_PI / 180.0)
#define R2D (180.0 / M_PI)
#define KM_PER_DEG (2 * M_PI * SL_MOON_RADIUS_KM / 360.0)

static const char *SERIF_CAPS = "Marcellus SC, Serif";
static const char *LABEL_FONT = "Sans";

void moonmap_opts_default(MapOpts *o)
{
    memset(o, 0, sizeof *o);
    o->zoom = 1;
    o->grid = 0;
    o->craters = 1;
    o->names = 1;
    o->terminator = 1;
    o->cartouche = 1;
    o->shade = 1;
    o->libration = 1;
    o->selected = -1;
    o->name_scale = 1;
}

void moonmap_fonts(const char *datadir)
{
    static int done;
    if (done) return;
    done = 1;
    static const char *files[] = { "MarcellusSC-Regular.ttf", "EBGaramond-Italic.ttf" };
    int any = 0;
    for (size_t i = 0; i < sizeof files / sizeof *files; i++) {
        char p[1200];
        snprintf(p, sizeof p, "%s/fonts/%s", datadir, files[i]);
#ifdef _WIN32                     /* solo para este proceso, como con fontconfig */
        if (sas_add_font(p)) any = 1;
    }
    (void)any;
#else
        if (FcConfigAppFontAddFile(FcConfigGetCurrent(), (const FcChar8 *)p)) any = 1;
    }
    if (any) {
        PangoFontMap *fm = pango_cairo_font_map_get_default();
        if (PANGO_IS_FC_FONT_MAP(fm)) pango_fc_font_map_config_changed(PANGO_FC_FONT_MAP(fm));
    }
#endif
}

/* ---------- transformaciones ---------- */

double moonmap_scale(const MapOpts *o, int w, int h)
{
    return (w < h ? w : h) * 0.45 * (o->zoom > 0 ? o->zoom : 1);
}

static void flips(const MapOpts *o, double *fx, double *fy)
{
    *fx = (o->south_up ? -1 : 1) * (o->mirror ? -1 : 1);
    *fy = o->south_up ? -1 : 1;
}

void moonmap_disk_to_screen(const MapOpts *o, int w, int h, double xi, double eta, double *sx, double *sy)
{
    double s = moonmap_scale(o, w, h), fx, fy;
    flips(o, &fx, &fy);
    *sx = w / 2.0 + s * fx * (xi - o->pan_xi);
    *sy = h / 2.0 - s * fy * (eta - o->pan_eta);
}

void moonmap_screen_to_disk(const MapOpts *o, int w, int h, double sx, double sy, double *xi, double *eta)
{
    double s = moonmap_scale(o, w, h), fx, fy;
    flips(o, &fx, &fy);
    *xi = (sx - w / 2.0) / (s * fx) + o->pan_xi;
    *eta = -(sy - h / 2.0) / (s * fy) + o->pan_eta;
}

static void body_to_sky(const SlMoon *m, const float v[3], double out[3])
{
    for (int i = 0; i < 3; i++) out[i] = m->rot[i][0] * v[0] + m->rot[i][1] * v[1] + m->rot[i][2] * v[2];
}

static void sel_vec(double lon, double lat, float v[3])
{
    v[0] = (float)(cos(lat * D2R) * cos(lon * D2R));
    v[1] = (float)(cos(lat * D2R) * sin(lon * D2R));
    v[2] = (float)sin(lat * D2R);
}

/* ---------- colores ---------- */

typedef struct { double r, g, b; } Rgb;

static Rgb col_sky(const MapOpts *o)
{
    if (o->print) return (Rgb){ 1, 1, 1 };
    if (o->night) return (Rgb){ 0.02, 0, 0 };
    return (Rgb){ 0.043, 0.071, 0.125 };   /* #0b1220, la noche de la familia */
}

static void set_ink(cairo_t *cr, const MapOpts *o, double a)
{
    if (o->night) cairo_set_source_rgba(cr, 0.95, 0.22, 0.12, a);
    else if (o->print) cairo_set_source_rgba(cr, 0.1, 0.1, 0.12, a);
    else cairo_set_source_rgba(cr, 0.92, 0.90, 0.84, a);
}

static void set_gold(cairo_t *cr, const MapOpts *o, double a)
{
    if (o->night) cairo_set_source_rgba(cr, 1.0, 0.55, 0.2, a);
    else if (o->print) cairo_set_source_rgba(cr, 0.55, 0.38, 0.05, a);
    else cairo_set_source_rgba(cr, 0.851, 0.690, 0.329, a);   /* #d9b054 */
}

/* ---------- sombreado ---------- */

typedef struct { float v[3]; float c_in, c_out; } Dark;

static int dark_list(const SlFeatures *fs, Dark **out)
{
    int n = 0;
    Dark *d = NULL;
    if (fs)
        for (int i = 0; i < fs->n; i++) {
            const SlFeature *f = &fs->f[i];
            if (!sl_ftype_is_dark(f->type) || f->diam < 40) continue;
            Dark *nd = realloc(d, (size_t)(n + 1) * sizeof *d);
            if (!nd) break;
            d = nd;
            /* El diámetro del Gazetteer es el mayor largo: el radio "efectivo" es menor. */
            double r = f->diam / 2.0 / KM_PER_DEG * (f->diam > 600 ? 0.78 : 0.85) * D2R;
            memcpy(d[n].v, f->v, sizeof d[n].v);
            d[n].c_in = (float)cos(r * 0.8);
            d[n].c_out = (float)cos(r * 1.12);
            n++;
        }
    *out = d;
    return n;
}

/* ---------- texturas: albedo LROC y relieve LOLA ---------- */

/* data/moon/albedo.jpg: mosaico LROC WAC (CGI Moon Kit, NASA SVS), en gris, 4096×2048.
 * data/moon/relief.jpg: elevación LOLA de 8 bits (ldem_3_8bit), 1024×512.
 * Las dos en proyección cilíndrica: longitud −180° a la izquierda, norte arriba. */
static struct {
    unsigned char *alb;
    int aw, ah;
    float *gx, *gy;   /* pendientes hacia el Este y el Norte (adimensionales) */
    int ew, eh;
    int tried;
} TEX;

/* Relieve fino (core/relief.c): data/moon/relief16.slz (16 px/grado, siempre) y las zonas de 64 y 128 px/grado
 * de la versión «relieve», en la carpeta del usuario o en la del programa. Sin relief16.slz, el relief.jpg de antes. */
static Relief *RL;
static unsigned RL_GEN;
static RlZone RL_MISS[96];
static int RL_NMISS;
static char *RL_USER_DIR;

static unsigned char *load_gray(const char *path, int *w, int *h)
{
    GdkPixbuf *pb = gdk_pixbuf_new_from_file(path, NULL);
    if (!pb) return NULL;
    int W = gdk_pixbuf_get_width(pb), H = gdk_pixbuf_get_height(pb), n = gdk_pixbuf_get_n_channels(pb);
    int rs = gdk_pixbuf_get_rowstride(pb);
    const guchar *px = gdk_pixbuf_get_pixels(pb);
    unsigned char *g = malloc((size_t)W * H);
    if (g)
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                const guchar *q = px + (size_t)y * rs + (size_t)x * n;
                g[(size_t)y * W + x] = n >= 3 ? (unsigned char)((q[0] * 77 + q[1] * 150 + q[2] * 29) >> 8) : q[0];
            }
    g_object_unref(pb);
    *w = W;
    *h = H;
    return g;
}

int moonmap_textures(const char *datadir)
{
    if (TEX.tried) return TEX.alb != NULL;
    TEX.tried = 1;
    char p[1200];
    snprintf(p, sizeof p, "%s/moon/albedo.jpg", datadir);
    TEX.alb = load_gray(p, &TEX.aw, &TEX.ah);
    snprintf(p, sizeof p, "%s/moon/relief.jpg", datadir);
    int ew, eh;
    unsigned char *e = load_gray(p, &ew, &eh);
    if (e) {
        TEX.gx = malloc((size_t)ew * eh * sizeof(float));
        TEX.gy = malloc((size_t)ew * eh * sizeof(float));
        if (TEX.gx && TEX.gy) {
            TEX.ew = ew;
            TEX.eh = eh;
            /* ~78 m por nivel (de −9 a +11 km en 256 niveles); un píxel mide 2πR/ew km en el ecuador. */
            const double dz = 0.078, dx = 2 * M_PI * SL_MOON_RADIUS_KM / ew;
            for (int y = 0; y < eh; y++) {
                double lat = 90.0 - (y + 0.5) * 180.0 / eh, c = fmax(cos(lat * D2R), 0.05);
                int ym = y > 0 ? y - 1 : y, yp = y < eh - 1 ? y + 1 : y;
                for (int x = 0; x < ew; x++) {
                    int xm = (x + ew - 1) % ew, xp = (x + 1) % ew;
                    double ex = (e[(size_t)y * ew + xp] - e[(size_t)y * ew + xm]) * dz / (2 * dx * c);
                    double ey = (e[(size_t)ym * ew + x] - e[(size_t)yp * ew + x]) * dz / ((yp - ym) * dx);
                    TEX.gx[(size_t)y * ew + x] = (float)ex;
                    TEX.gy[(size_t)y * ew + x] = (float)ey;
                }
            }
        } else {
            free(TEX.gx);
            free(TEX.gy);
            TEX.gx = TEX.gy = NULL;
        }
        free(e);
    }
    snprintf(p, sizeof p, "%s/moon/relief16.slz", datadir);
    RL_USER_DIR = g_build_filename(g_get_user_data_dir(), "selenographia", "relieve", NULL);
    char *sys = g_build_filename(datadir, "moon", "relieve", NULL);
    const char *dirs[3] = { g_getenv("SELENOGRAPHIA_RELIEVE"), RL_USER_DIR, sys };
    RL = relief_new(p, dirs, 3, (size_t)96 << 20);   /* 96 MB de zonas: unas 28 de 128 px/grado */
    g_free(sys);
    return TEX.alb != NULL;
}

int moonmap_relief(void) { return RL != NULL; }

const char *moonmap_relief_dir(void) { return RL_USER_DIR; }

int moonmap_relief_missing(RlZone *out, int max)
{
    int n = RL_NMISS < max ? RL_NMISS : max;
    if (out) memcpy(out, RL_MISS, (size_t)n * sizeof *out);
    return RL_NMISS;
}

void moonmap_relief_rescan(void)
{
    relief_rescan(RL);
    RL_GEN++;
}

static inline double tex_albedo(double lon, double lat)
{
    double fx = (lon + 180.0) / 360.0 * TEX.aw - 0.5, fy = (90.0 - lat) / 180.0 * TEX.ah - 0.5;
    int x0 = (int)floor(fx), y0 = (int)floor(fy);
    double tx = fx - x0, ty = fy - y0;
    int x1 = x0 + 1, y1 = y0 + 1;
    x0 = (x0 % TEX.aw + TEX.aw) % TEX.aw;
    x1 = (x1 % TEX.aw + TEX.aw) % TEX.aw;
    if (y0 < 0) y0 = 0;
    if (y1 >= TEX.ah) y1 = TEX.ah - 1;
    if (y1 < 0) y1 = 0;
    if (y0 >= TEX.ah) y0 = TEX.ah - 1;
    const unsigned char *r0 = TEX.alb + (size_t)y0 * TEX.aw, *r1 = TEX.alb + (size_t)y1 * TEX.aw;
    double a = r0[x0] + (r0[x1] - r0[x0]) * tx, b = r1[x0] + (r1[x1] - r1[x0]) * tx;
    return (a + (b - a) * ty) / 255.0;
}

static inline void tex_slope(double lon, double lat, double *gx, double *gy)
{
    double fx = (lon + 180.0) / 360.0 * TEX.ew - 0.5, fy = (90.0 - lat) / 180.0 * TEX.eh - 0.5;
    int x0 = (int)floor(fx), y0 = (int)floor(fy);
    double tx = fx - x0, ty = fy - y0;
    int x1 = ((x0 + 1) % TEX.ew + TEX.ew) % TEX.ew;
    x0 = (x0 % TEX.ew + TEX.ew) % TEX.ew;
    int y1 = y0 + 1;
    if (y0 < 0) y0 = 0;
    if (y0 >= TEX.eh) y0 = TEX.eh - 1;
    if (y1 >= TEX.eh) y1 = TEX.eh - 1;
    size_t i00 = (size_t)y0 * TEX.ew + x0, i01 = (size_t)y0 * TEX.ew + x1, i10 = (size_t)y1 * TEX.ew + x0,
           i11 = (size_t)y1 * TEX.ew + x1;
    *gx = (TEX.gx[i00] * (1 - tx) + TEX.gx[i01] * tx) * (1 - ty) + (TEX.gx[i10] * (1 - tx) + TEX.gx[i11] * tx) * ty;
    *gy = (TEX.gy[i00] * (1 - tx) + TEX.gy[i01] * tx) * (1 - ty) + (TEX.gy[i10] * (1 - tx) + TEX.gy[i11] * tx) * ty;
}

/* Lo que necesitan los hilos que pintan: todo de solo lectura salvo las filas de data, que no se pisan. */
typedef struct {
    int w, h, step, ax, bx, ay, by, stride, real, nd, level, nthreads, field;
    const SlMoon *m;
    const MapOpts *o;
    SlToDisk to_disk;      /* píxel de salida → punto del disco (ξ, η) */
    void *ud;
    unsigned char *data;
    Dark *dk;
    double u[3], sc, deg_px, relief, exag;
} Shade;

typedef struct {
    const Shade *S;
    int k;
} ShadeJob;

/* El Sol a menos de 25° (o algo detrás del horizonte, por los picos): ahí se buscan sombras proyectadas. */
#define SHADOW_MU0 0.4226
#define SHADOW_NIGHT -0.12

static void shade_rows(const Shade *S, int k)
{
    const SlMoon *m = S->m;
    const MapOpts *o = S->o;
    const double *u = S->u;
    const int step = S->step;
    for (int y = S->ay + k * step; y < S->by; y += step * S->nthreads) {
        for (int x = S->ax; x < S->bx; x += step) {
            double xi, eta;
            S->to_disk(S->ud, x + step * 0.5, y + step * 0.5, &xi, &eta);
            double rr = sqrt(xi * xi + eta * eta);
            double alpha = step > 1 ? (rr < 1 ? 1 : 0) : fmax(0, fmin(1, (1.0 - rr) * S->sc + 0.5));   /* borde suavizado */
            if (alpha <= 0) continue;
            if (rr >= 0.999999) { xi *= 0.999999 / rr; eta *= 0.999999 / rr; }
            double r2 = xi * xi + eta * eta;
            double z = sqrt(1.0 - r2);
            /* Normal en el globo: rotᵀ·(ξ, η, ζ). */
            double b0 = m->rot[0][0] * xi + m->rot[1][0] * eta + m->rot[2][0] * z;
            double b1 = m->rot[0][1] * xi + m->rot[1][1] * eta + m->rot[2][1] * z;
            double b2 = m->rot[0][2] * xi + m->rot[1][2] * eta + m->rot[2][2] * z;
            double mu0g = b0 * u[0] + b1 * u[1] + b2 * u[2];
            double v;
            if (S->real) {
                double lon = atan2(b1, b0) * R2D, lat = asin(fmax(-1, fmin(1, b2))) * R2D;
                double t = tex_albedo(lon, lat), mu0 = mu0g, sunf = 1;
                double gx = 0, gy = 0;
                int have = 0;
                if (RL && mu0g > SHADOW_NIGHT) {
                    relief_gradient(RL, lon, lat, S->level, S->deg_px, &gx, &gy);
                    gx *= S->exag;
                    gy *= S->exag;
                    have = 1;
                } else if (S->relief > 0 && mu0g > -0.25) {
                    tex_slope(lon, lat, &gx, &gy);
                    gx *= S->relief;
                    gy *= S->relief;
                    have = 1;
                }
                double c = sqrt(b0 * b0 + b1 * b1);
                if (have && c > 1e-6) {
                    /* La normal inclinada por las pendientes: hacia el Este e = (−s1, s0, 0)/c,
                     * hacia el Norte n = (−s2·s0/c, −s2·s1/c, c). */
                    double ex = -b1 / c, ey = b0 / c, nx = -b2 * b0 / c, ny = -b2 * b1 / c, nz = c;
                    double N0 = b0 - gx * ex - gy * nx, N1 = b1 - gx * ey - gy * ny, N2 = b2 - gy * nz;
                    double nl = sqrt(N0 * N0 + N1 * N1 + N2 * N2);
                    mu0 = (N0 * u[0] + N1 * u[1] + N2 * u[2]) / nl;
                }
                if (RL) {
                    /* Sombras proyectadas: desde el punto, hacia el Sol, ¿algo lo tapa? Solo cerca del terminador. */
                    if (mu0g > SHADOW_NIGHT && mu0g < SHADOW_MU0) {
                        double bb[3] = { b0, b1, b2 };
                        sunf = relief_sunlit(RL, bb, relief_height(RL, lon, lat, S->level), u, S->level);
                    } else if (mu0g <= SHADOW_NIGHT) {
                        sunf = 0;
                    }
                    double dark = t * 0.06;   /* luz cenicienta, y la rebotada en las sombras */
                    double lit = dark;
                    if (mu0 > 0 && sunf > 0) {
                        double ls = 2.0 * mu0 / (mu0 + z + 0.02);
                        lit = fmax(t * sqrt(fmin(ls, 2.2)) * 1.05, dark);
                    }
                    v = dark + (lit - dark) * sunf;
                    if (v > 1) v = 1;
                } else if (mu0g > 0) {
                    /* Lommel-Seeliger en lineal; la textura viene con gamma: t·LS^(≈1/2). Del lado de día,
                     * lo que el relieve deja en sombra conserva algo de luz rebotada. */
                    double m0 = fmax(mu0, 0.0), ls = 2.0 * m0 / (m0 + z + 0.02);
                    v = t * fmax(sqrt(fmin(ls, 2.2)) * 1.05, 0.14);
                    if (mu0g < 0.02) v *= 0.4 + 0.6 * mu0g / 0.02;   /* el terminador no es un filo */
                    if (v > 1) v = 1;
                } else {
                    v = t * 0.06;   /* luz cenicienta */
                }
            } else {
                double dark = 0;
                for (int k2 = 0; k2 < S->nd; k2++) {
                    const Dark *d = &S->dk[k2];
                    double cc = b0 * d->v[0] + b1 * d->v[1] + b2 * d->v[2];
                    if (cc <= d->c_out) continue;
                    double t = cc >= d->c_in ? 1 : (cc - d->c_out) / (d->c_in - d->c_out);
                    t = t * t * (3 - 2 * t);
                    if (t > dark) dark = t;
                }
                double albedo = 0.86 - 0.36 * dark;
                if (mu0g > 0) {
                    v = albedo * 2.0 * mu0g / (mu0g + z + 0.02);
                    if (mu0g < 0.025) v *= 0.35 + 0.65 * mu0g / 0.025;
                    if (v > 1) v = 1;
                } else {
                    v = albedo * 0.055;
                }
            }
            Rgb c;
            if (o->night) c = (Rgb){ 0.42 * v + 0.03, 0.02 * v, 0.01 * v };   /* oscuro: no encandila */
            else if (o->print) c = (Rgb){ 0.15 + 0.8 * v, 0.15 + 0.79 * v, 0.15 + 0.76 * v };
            else if (S->real) c = (Rgb){ 0.03 + 0.97 * v, 0.03 + 0.96 * v, 0.04 + 0.92 * v };
            else c = (Rgb){ 0.06 + 0.92 * v, 0.07 + 0.89 * v, 0.09 + 0.82 * v };
            unsigned A = (unsigned)(alpha * 255 + 0.5);
            unsigned R = (unsigned)(fmin(1, c.r) * alpha * 255 + 0.5);
            unsigned G = (unsigned)(fmin(1, c.g) * alpha * 255 + 0.5);
            unsigned B = (unsigned)(fmin(1, c.b) * alpha * 255 + 0.5);
            uint32_t pix = (A << 24) | (R << 16) | (G << 8) | B;
            for (int yy = y; yy < y + step && yy < S->by; yy++) {
                uint32_t *row = (uint32_t *)(S->data + (size_t)yy * (size_t)S->stride);
                for (int xx = x; xx < x + step && xx < S->bx; xx++) row[xx] = pix;
            }
        }
    }
}

static gpointer shade_thread(gpointer p)
{
    ShadeJob *j = p;
    shade_rows(j->S, j->k);
    return NULL;
}

typedef struct {
    const MapOpts *o;
    int w, h;
} MapGeom;

static void map_to_disk(void *ud, double x, double y, double *xi, double *eta)
{
    const MapGeom *g = ud;
    moonmap_screen_to_disk(g->o, g->w, g->h, x, y, xi, eta);
}

/* Las zonas de relieve que necesita la vista, cargadas antes de pintar (los hilos solo leen). */
static int relief_for_view(SlToDisk to_disk, void *ud, const SlMoon *m, int ax, int bx, int ay, int by, double sc)
{
    if (!RL) return 0;
    int level = relief_level_for(R2D / sc);
    relief_begin(RL);
    RL_NMISS = 0;
    if (level == 0) return 0;
    double la0 = 90, la1 = -90, lo0 = 360, lo1 = -360;
    int n = 0;
    for (int j = 0; j <= 24; j++)
        for (int i = 0; i <= 24; i++) {
            double xi, eta, lon, lat;
            to_disk(ud, ax + (bx - ax) * i / 24.0, ay + (by - ay) * j / 24.0, &xi, &eta);
            if (xi * xi + eta * eta >= 1 || !sl_disk_to_sel(m, xi, eta, &lon, &lat)) continue;
            if (lon > 180) lon -= 360;
            la0 = fmin(la0, lat);
            la1 = fmax(la1, lat);
            lo0 = fmin(lo0, lon);
            lo1 = fmax(lo1, lon);
            n++;
        }
    if (!n) return 0;
    if (lo1 - lo0 > 200) lo0 = lo1 = 0;   /* toda la vuelta */
    double c = fmax(cos(fmax(fabs(la0), fabs(la1)) * D2R), 0.1);
    /* La vista al nivel pedido, con medio grado de margen; alrededor, hasta 4°, las de 64 para las sombras. */
    RL_NMISS = relief_prepare(RL, level, la0 - 0.5, la1 + 0.5, lo0 - 0.5 / c, lo1 + 0.5 / c, RL_MISS,
                              (int)(sizeof RL_MISS / sizeof RL_MISS[0]));
    if (level > 1) {
        RlZone more[64];
        int k = relief_prepare(RL, 1, la0 - 4, la1 + 4, lo0 - 4 / c, lo1 + 4 / c, more, 64);
        for (int i = 0; i < k && i < 64 && RL_NMISS < (int)(sizeof RL_MISS / sizeof RL_MISS[0]); i++)
            RL_MISS[RL_NMISS++] = more[i];
    }
    return level;
}

/* Pinta el sombreado en una superficie nueva de w×h. Los píxeles de [ax,bx)×[ay,by) se pasan al disco con to_disk;
 * sc: píxeles por radio lunar (el borde suavizado y el nivel de relieve). step > 1: un píxel de cada step×step
 * (vista previa rápida mientras se acerca con la rueda). */
static cairo_surface_t *shade_surface(int w, int h, const SlMoon *m, const SlFeatures *fs, const MapOpts *o, int step,
                                      SlToDisk to_disk, void *ud, int ax, int bx, int ay, int by, double sc)
{
    Shade S = { 0 };
    S.w = w;
    S.h = h;
    S.m = m;
    S.o = o;
    S.to_disk = to_disk;
    S.ud = ud;
    S.ax = ax;
    S.bx = bx;
    S.ay = ay;
    S.by = by;
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
    if (cairo_surface_status(s) != CAIRO_STATUS_SUCCESS) return s;
    cairo_surface_flush(s);
    S.data = cairo_image_surface_get_data(s);
    S.stride = cairo_image_surface_get_stride(s);
    memset(S.data, 0, (size_t)S.stride * (size_t)h);
    S.real = TEX.alb != NULL && !o->schematic;
    S.nd = S.real ? 0 : dark_list(fs, &S.dk);
    {
        float sv[3];
        sel_vec(m->sun_l, m->sun_b, sv);
        S.u[0] = sv[0]; S.u[1] = sv[1]; S.u[2] = sv[2];
    }
    S.sc = sc;
    S.step = step < 1 ? 1 : step;
    S.deg_px = R2D / S.sc;
    /* Sin el relieve fino: el mapa LOLA de 8 bits, muy suavizado (10 km por píxel), con las pendientes ×3. */
    S.relief = TEX.gx ? 3.0 : 0;
    if (S.real && RL) {
        S.level = relief_for_view(to_disk, ud, m, S.ax, S.bx, S.ay, S.by, S.sc);
        /* El global de 16 px/grado (1,9 km) todavía suaviza: un poco de exageración; las zonas, al natural. */
        S.exag = S.level == 0 ? 1.6 : 1.0;
    }
    int nt = (int)g_get_num_processors();
    if (nt < 1) nt = 1;
    if (nt > 8) nt = 8;
    S.nthreads = nt;
    ShadeJob jobs[8];
    GThread *th[8] = { 0 };
    for (int k = 0; k < nt; k++) {
        jobs[k].S = &S;
        jobs[k].k = k;
        if (k > 0) th[k] = g_thread_new("sombras", shade_thread, &jobs[k]);
    }
    shade_rows(&S, 0);
    for (int k = 1; k < nt; k++)
        if (th[k]) g_thread_join(th[k]);
        else shade_rows(&S, k);
    free(S.dk);
    cairo_surface_mark_dirty(s);
    return s;
}

static cairo_surface_t *render_shade(int w, int h, const SlMoon *m, const SlFeatures *fs, const MapOpts *o, int step)
{
    double x0, y0, x1, y1;
    moonmap_disk_to_screen(o, w, h, -1, -1, &x0, &y0);
    moonmap_disk_to_screen(o, w, h, 1, 1, &x1, &y1);
    MapGeom g = { o, w, h };
    return shade_surface(w, h, m, fs, o, step, map_to_disk, &g, (int)floor(fmax(0, fmin(x0, x1))),
                         (int)ceil(fmin(w, fmax(x0, x1))), (int)floor(fmax(0, fmin(y0, y1))),
                         (int)ceil(fmin(h, fmax(y0, y1))), moonmap_scale(o, w, h));
}

cairo_surface_t *moonmap_render_field(int w, int h, const SlMoon *m, const SlFeatures *fs, const MapOpts *o,
                                      double px_per_radius, SlToDisk to_disk, void *ud)
{
    return shade_surface(w, h, m, fs, o, 1, to_disk, ud, 0, w, 0, h, px_per_radius);
}

unsigned moonmap_relief_gen(void) { return RL_GEN; }

void moonmap_cache_free(MapCache *c)
{
    if (c && c->shade) cairo_surface_destroy(c->shade);
    if (c) memset(c, 0, sizeof *c);
}

/* ---------- líneas sobre la esfera ---------- */

/* Polilínea de puntos en el sistema del cielo; solo los tramos visibles (ζ > 0). */
static void sky_path(cairo_t *cr, const MapOpts *o, int w, int h, double (*p)[3], int n)
{
    int pen = 0;
    for (int i = 0; i < n; i++) {
        if (p[i][2] < 0) { pen = 0; continue; }
        double sx, sy;
        moonmap_disk_to_screen(o, w, h, p[i][0], p[i][1], &sx, &sy);
        if (pen) cairo_line_to(cr, sx, sy); else cairo_move_to(cr, sx, sy);
        pen = 1;
    }
}

/* Círculo menor de radio ang (grados) alrededor de c (en el cielo). */
static int small_circle(const double c[3], double ang, double (*p)[3], int n)
{
    double e1[3], e2[3];
    double a[3] = { fabs(c[0]) < 0.9 ? 1 : 0, fabs(c[0]) < 0.9 ? 0 : 1, 0 };
    e1[0] = a[1] * c[2] - a[2] * c[1];
    e1[1] = a[2] * c[0] - a[0] * c[2];
    e1[2] = a[0] * c[1] - a[1] * c[0];
    double l = sqrt(e1[0] * e1[0] + e1[1] * e1[1] + e1[2] * e1[2]);
    for (int i = 0; i < 3; i++) e1[i] /= l;
    e2[0] = c[1] * e1[2] - c[2] * e1[1];
    e2[1] = c[2] * e1[0] - c[0] * e1[2];
    e2[2] = c[0] * e1[1] - c[1] * e1[0];
    double ca = cos(ang * D2R), sa = sin(ang * D2R);
    for (int k = 0; k < n; k++) {
        double t = 2 * M_PI * k / (n - 1), ct = cos(t), st = sin(t);
        for (int i = 0; i < 3; i++) p[k][i] = c[i] * ca + (e1[i] * ct + e2[i] * st) * sa;
    }
    return n;
}

static void draw_grid(cairo_t *cr, int w, int h, const SlMoon *m, const MapOpts *o)
{
    double step = o->zoom >= 4 ? 5 : o->zoom >= 2 ? 10 : 15;
    double p[181][3];
    set_ink(cr, o, o->print ? 0.25 : 0.18);
    cairo_set_line_width(cr, 0.6);
    for (double lon = -180; lon < 180; lon += step) {
        int n = 0;
        for (double lat = -90; lat <= 90.001 && n < 181; lat += 1, n++) {
            float v[3];
            sel_vec(lon, lat, v);
            body_to_sky(m, v, p[n]);
        }
        sky_path(cr, o, w, h, p, n);
        cairo_stroke(cr);
    }
    for (double lat = -90 + step; lat < 90; lat += step) {
        int n = 0;
        for (double lon = -180; lon <= 180.001 && n < 181; lon += 2, n++) {
            float v[3];
            sel_vec(lon, lat, v);
            body_to_sky(m, v, p[n]);
        }
        sky_path(cr, o, w, h, p, n);
        cairo_stroke(cr);
    }
    /* Ecuador y meridiano central un poco más marcados. */
    set_ink(cr, o, o->print ? 0.45 : 0.32);
    for (int k = 0; k < 2; k++) {
        int n = 0;
        for (double t = -90; t <= 90.001 && n < 181; t += 1, n++) {
            float v[3];
            sel_vec(k ? 0 : t, k ? t : 0, v);
            body_to_sky(m, v, p[n]);
        }
        sky_path(cr, o, w, h, p, n);
        cairo_stroke(cr);
    }
}

static void draw_terminator(cairo_t *cr, int w, int h, const SlMoon *m, const MapOpts *o)
{
    float sv[3];
    sel_vec(m->sun_l, m->sun_b, sv);
    double c[3], p[121][3];
    body_to_sky(m, sv, c);
    small_circle(c, 90.0, p, 121);
    set_gold(cr, o, 0.55);
    cairo_set_line_width(cr, 1.0);
    double dash[] = { 4, 3 };
    cairo_set_dash(cr, dash, 2, 0);
    sky_path(cr, o, w, h, p, 121);
    cairo_stroke(cr);
    cairo_set_dash(cr, NULL, 0, 0);
}

/* ---------- nombres ---------- */

typedef struct { double x0, y0, x1, y1; } Box;

static int box_free(const Box *b, int n, Box c)
{
    for (int i = 0; i < n; i++)
        if (c.x0 < b[i].x1 && c.x1 > b[i].x0 && c.y0 < b[i].y1 && c.y1 > b[i].y0) return 0;
    return 1;
}

typedef struct { int idx; double key; } Cand;

static int cmp_cand(const void *a, const void *b)
{
    double d = ((const Cand *)b)->key - ((const Cand *)a)->key;
    return d > 0 ? 1 : d < 0 ? -1 : 0;
}

static void label_text(const SlFeature *f, int letter_only, char *out, int len)
{
    if (letter_only) {
        const char *sp = strrchr(f->name, ' ');
        snprintf(out, (size_t)len, "%s", sp ? sp + 1 : f->name);
    } else if (sl_ftype_is_dark(f->type)) {
        /* MARE IMBRIUM, en versalitas espaciadas como en los atlas clásicos. */
        int k = 0;
        for (const char *p = f->name; *p && k < len - 2; p++) {
            out[k++] = *p;
            if (*p != ' ' && p[1] && k < len - 2) out[k++] = ' ';
        }
        out[k] = 0;
    } else {
        snprintf(out, (size_t)len, "%s", f->name);
    }
}

static void draw_features(cairo_t *cr, int w, int h, const SlMoon *m, const SlFeatures *fs, const MapOpts *o)
{
    if (!fs || fs->n == 0) return;
    double s = moonmap_scale(o, w, h);
    Cand *cand = malloc((size_t)fs->n * sizeof *cand);
    if (!cand) return;
    int nc = 0;
    double p[49][3];
    PangoLayout *lay = pango_cairo_create_layout(cr);

    for (int i = 0; i < fs->n; i++) {
        const SlFeature *f = &fs->f[i];
        double c[3];
        body_to_sky(m, f->v, c);
        if (c[2] < -0.02) continue;
        double sx, sy;
        moonmap_disk_to_screen(o, w, h, c[0], c[1], &sx, &sy);
        double ang = f->diam / 2.0 / KM_PER_DEG;           /* radio angular, grados */
        double rpx = s * sin(fmin(ang, 90) * D2R);
        if (sx + rpx < -40 || sx - rpx > w + 40 || sy + rpx < -40 || sy - rpx > h + 40) continue;
        int dark = sl_ftype_is_dark(f->type);
        int crater = f->type == SL_FT_CRATER || f->type == SL_FT_SATELLITE;
        /* Contorno de los cráteres. */
        if (o->craters && !o->draft && crater && rpx >= 3 && (f->type == SL_FT_CRATER || rpx >= 6)) {
            small_circle(c, ang, p, rpx > 30 ? 49 : 25);
            double alt = sl_sun_alt_at(m, f->lon, f->lat);
            /* Sobre la textura real los cráteres ya se ven: el contorno solo los marca, muy tenue. */
            double k = TEX.alb && o->shade && !o->schematic ? 0.35 : 1.0;
            if (o->night) cairo_set_source_rgba(cr, 0.7, 0.05, 0.02, (alt > 0 ? 0.5 : 0.35) * k);
            else if (o->print) cairo_set_source_rgba(cr, 0.1, 0.1, 0.1, 0.5 * k);
            else if (alt > 0) cairo_set_source_rgba(cr, 0.16, 0.15, 0.14, 0.42 * k);
            else cairo_set_source_rgba(cr, 0.8, 0.8, 0.85, 0.16 * k);
            cairo_set_line_width(cr, rpx > 20 ? 1.0 : 0.7);
            sky_path(cr, o, w, h, p, rpx > 30 ? 49 : 25);
            cairo_stroke(cr);
        }
        if (!o->names || c[2] < 0.03) continue;
        /* Qué nombres según el tamaño en pantalla. */
        double need = dark ? 22 : f->type == SL_FT_SATELLITE ? (o->zoom >= 2 ? 12 : 1e9) : f->type == SL_FT_CRATER ? 9 : 30;
        if (f->type == SL_FT_ASTRONAUT || f->type == SL_FT_STATIO || f->type == SL_FT_ALBEDO) need = 60;
        if (2 * rpx * sqrt(c[2]) < need) continue;
        double key = dark ? 1e6 + f->diam : f->type == SL_FT_SATELLITE ? f->diam : 1e4 + f->diam;
        if (i == o->selected) key = 1e9;
        cand[nc++] = (Cand){ i, key };
    }
    qsort(cand, (size_t)nc, sizeof *cand, cmp_cand);

    int maxbox = nc + 8;
    Box *boxes = malloc((size_t)maxbox * sizeof *boxes);
    int nb = 0;
    if (!boxes) { free(cand); g_object_unref(lay); return; }
    for (int k = 0; k < nc && nb < maxbox; k++) {
        const SlFeature *f = &fs->f[cand[k].idx];
        double c[3];
        body_to_sky(m, f->v, c);
        double sx, sy;
        moonmap_disk_to_screen(o, w, h, c[0], c[1], &sx, &sy);
        int dark = sl_ftype_is_dark(f->type);
        double ang = f->diam / 2.0 / KM_PER_DEG, rpx = s * sin(fmin(ang, 90) * D2R);
        int letter = f->type == SL_FT_SATELLITE && f->parent >= 0;
        char txt[160];
        label_text(f, letter, txt, sizeof txt);
        double alt = sl_sun_alt_at(m, f->lon, f->lat);
        int hot = !dark && alt > -0.5 && alt < 10 && f->diam >= 8;
        double px = dark ? fmax(10, fmin(17, 8 + rpx / 25)) : letter ? 8.5 : fmax(9, fmin(12.5, 8.5 + rpx / 30));
        px *= o->name_scale > 0 ? o->name_scale : 1;
        PangoFontDescription *fd = pango_font_description_from_string(dark ? SERIF_CAPS : LABEL_FONT);
        pango_font_description_set_absolute_size(fd, px * PANGO_SCALE);
        if (hot) pango_font_description_set_weight(fd, PANGO_WEIGHT_BOLD);
        pango_layout_set_font_description(lay, fd);
        pango_font_description_free(fd);
        pango_layout_set_text(lay, txt, -1);
        int tw, th;
        pango_layout_get_pixel_size(lay, &tw, &th);
        double tx, ty;
        if (dark || rpx > tw * 0.6) { tx = sx - tw / 2.0; ty = sy - th / 2.0; }
        else { tx = sx + rpx * sqrt(fmax(c[2], 0.2)) + 2; ty = sy - th / 2.0; }
        Box b = { tx - 1, ty, tx + tw + 1, ty + th };
        if (b.x1 < 0 || b.x0 > w || b.y1 < 0 || b.y0 > h) continue;
        if (!box_free(boxes, nb, b)) continue;
        boxes[nb++] = b;
        /* Un halo del color del fondo para que se lea sobre la Luna. */
        cairo_move_to(cr, tx, ty);
        pango_cairo_layout_path(cr, lay);
        if (o->night) cairo_set_source_rgba(cr, 0, 0, 0, 0.75);
        else if (o->print) cairo_set_source_rgba(cr, 1, 1, 1, 0.8);
        else cairo_set_source_rgba(cr, 0.04, 0.06, 0.1, dark ? 0.35 : 0.55);
        cairo_set_line_width(cr, 2.4);
        cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
        cairo_stroke(cr);
        cairo_move_to(cr, tx, ty);
        double fade = alt < -1 && !o->print ? 0.55 : 1.0;   /* del lado nocturno, más tenues */
        if (hot || cand[k].idx == o->selected) set_gold(cr, o, 1);
        else if (dark) set_ink(cr, o, 0.8 * fade);
        else set_ink(cr, o, 0.95 * fade);
        pango_cairo_show_layout(cr, lay);
    }
    free(boxes);
    free(cand);
    g_object_unref(lay);
}

static void draw_selected(cairo_t *cr, int w, int h, const SlMoon *m, const SlFeatures *fs, const MapOpts *o)
{
    if (!fs || o->selected < 0 || o->selected >= fs->n) return;
    const SlFeature *f = &fs->f[o->selected];
    double c[3], p[49][3];
    body_to_sky(m, f->v, c);
    if (c[2] < 0) return;
    double ang = fmax(f->diam / 2.0 / KM_PER_DEG, 0.6);
    small_circle(c, ang * 1.25, p, 49);
    set_gold(cr, o, 0.95);
    cairo_set_line_width(cr, 1.6);
    sky_path(cr, o, w, h, p, 49);
    cairo_stroke(cr);
}

/* ---------- alrededor del disco ---------- */

static void text_at(cairo_t *cr, PangoLayout *lay, const char *font, double px, const char *s, double x, double y,
                    double ax, double ay)
{
    PangoFontDescription *fd = pango_font_description_from_string(font);
    pango_font_description_set_absolute_size(fd, px * PANGO_SCALE);
    pango_layout_set_font_description(lay, fd);
    pango_font_description_free(fd);
    pango_layout_set_markup(lay, s, -1);
    int tw, th;
    pango_layout_get_pixel_size(lay, &tw, &th);
    cairo_move_to(cr, x - ax * tw, y - ay * th);
    pango_cairo_show_layout(cr, lay);
}

void moonmap_libration_text(const SlMoon *m, char *out, int len)
{
    double tot = hypot(m->l, m->b);
    const char *ew = m->l >= 0 ? _("Este") : _("Oeste"), *ns = m->b >= 0 ? _("Norte") : _("Sur");
    if (tot < 0.5) snprintf(out, (size_t)len, _("libración pequeña (%.1f°)"), tot);
    else if (fabs(m->l) > 2.5 * fabs(m->b))
        snprintf(out, (size_t)len, _("%.1f° hacia el limbo %s"), tot, ew);
    else if (fabs(m->b) > 2.5 * fabs(m->l))
        snprintf(out, (size_t)len, _("%.1f° hacia el limbo %s"), tot, ns);
    else snprintf(out, (size_t)len, _("%.1f° hacia el %s-%s"), tot, ns, ew);
}

static void draw_frame(cairo_t *cr, int w, int h, const SlMoon *m, const MapOpts *o)
{
    PangoLayout *lay = pango_cairo_create_layout(cr);
    /* Puntos cardinales del cielo. */
    struct { double xi, eta; const char *t; } card[4] = {
        { 0, 1, C_("punto cardinal", "N") }, { 0, -1, C_("punto cardinal", "S") },
        { -1, 0, C_("punto cardinal", "E") }, { 1, 0, C_("punto cardinal", "O") } };
    double s = moonmap_scale(o, w, h);
    double off = 1 + 14.0 / s;
    set_ink(cr, o, 0.7);
    for (int i = 0; i < 4; i++) {
        double sx, sy;
        moonmap_disk_to_screen(o, w, h, card[i].xi * off, card[i].eta * off, &sx, &sy);
        if (sx < 0 || sx > w || sy < 0 || sy > h) continue;
        text_at(cr, lay, SERIF_CAPS, 12, card[i].t, sx, sy, 0.5, 0.5);
    }
    /* La libración: el limbo que se asoma. */
    if (o->libration) {
        double x0, y0;
        sl_sel_to_disk(m, 0, 0, &x0, &y0);
        double r = hypot(x0, y0);
        if (r > 1e-4) {
            double dx = -x0 / r, dy = -y0 / r, sx, sy, ex, ey;
            moonmap_disk_to_screen(o, w, h, dx * 1.012, dy * 1.012, &sx, &sy);
            moonmap_disk_to_screen(o, w, h, dx * (1 + 26 / s), dy * (1 + 26 / s), &ex, &ey);
            set_gold(cr, o, 0.9);
            cairo_set_line_width(cr, 2);
            cairo_move_to(cr, ex, ey);
            cairo_line_to(cr, sx, sy);
            cairo_stroke(cr);
            double ang = atan2(sy - ey, sx - ex);
            cairo_move_to(cr, sx, sy);
            cairo_line_to(cr, sx - 8 * cos(ang - 0.4), sy - 8 * sin(ang - 0.4));
            cairo_line_to(cr, sx - 8 * cos(ang + 0.4), sy - 8 * sin(ang + 0.4));
            cairo_close_path(cr);
            cairo_fill(cr);
        }
    }
    g_object_unref(lay);
}

static void draw_cartouche(cairo_t *cr, int w, int h, const SlMoon *m, const MapOpts *o)
{
    char date[40], lib[96], buf[1024];
    sl_fmt_iso(m->jd, date, sizeof date, ' ');
    moonmap_libration_text(m, lib, sizeof lib);
    int sdm = (int)(m->sd / 60), sds = (int)fmod(m->sd, 60);
    snprintf(buf, sizeof buf,
             _("<b>%s UT</b>\nEdad %.1f d · iluminada %.0f %% · %s\nColongitud %.2f° · Sol en lat. %+.2f°\n"
               "Libración l %+.2f° b %+.2f° · %s\nEje %.1f° · semidiámetro %d′ %02d″"),
             date, m->age, m->illum * 100, m->waxing ? _("creciente") : _("menguante"), m->colong, m->sun_b,
             m->l, m->b, lib, m->P, sdm, sds);
    PangoLayout *lay = pango_cairo_create_layout(cr);
    PangoFontDescription *fd = pango_font_description_from_string(LABEL_FONT);
    pango_font_description_set_absolute_size(fd, 11 * PANGO_SCALE);
    pango_layout_set_font_description(lay, fd);
    pango_font_description_free(fd);
    pango_layout_set_markup(lay, buf, -1);
    int tw, th;
    pango_layout_get_pixel_size(lay, &tw, &th);
    double x = 10, y = h - th - 10;
    cairo_rectangle(cr, x - 6, y - 5, tw + 12, th + 10);
    Rgb bg = col_sky(o);
    cairo_set_source_rgba(cr, bg.r, bg.g, bg.b, 0.82);
    cairo_fill_preserve(cr);
    set_gold(cr, o, 0.7);
    cairo_set_line_width(cr, 1);
    cairo_stroke(cr);
    set_ink(cr, o, 0.95);
    cairo_move_to(cr, x, y);
    pango_cairo_show_layout(cr, lay);
    g_object_unref(lay);
}

/* ---------- todo ---------- */

void moonmap_draw(cairo_t *cr, int w, int h, const SlMoon *m, const SlFeatures *fs, const MapOpts *o, MapCache *cache)
{
    Rgb bg = col_sky(o);
    cairo_save(cr);
    cairo_rectangle(cr, 0, 0, w, h);
    cairo_clip(cr);
    cairo_set_source_rgb(cr, bg.r, bg.g, bg.b);
    cairo_paint(cr);

    double key[13] = { w, h, m->jd, m->l, m->P, o->zoom, o->pan_xi, o->pan_eta,
                       o->south_up * 2 + o->mirror, o->night * 2 + o->print + 4 * o->schematic, m->sun_l, (double)(fs ? fs->n : 0),
                       (double)RL_GEN };
    if (o->shade) {
        cairo_surface_t *sh = NULL;
        double ox = 0, oy = 0;
        /* Igual salvo el desplazamiento (pan_xi, pan_eta, índices 6 y 7): al arrastrar se corre lo ya calculado. */
        int same_but_pan = cache && cache->shade && !memcmp(cache->key, key, 6 * sizeof(double)) &&
                           !memcmp(cache->key + 8, key + 8, 5 * sizeof(double));
        if (cache && cache->shade && !memcmp(cache->key, key, sizeof key) && (cache->step == 1 || o->draft))
            sh = cache->shade;
        else if (o->draft == 1 && same_but_pan) {
            sh = cache->shade;
            MapOpts old = *o;
            old.pan_xi = cache->key[6];
            old.pan_eta = cache->key[7];
            double x0, y0, x1, y1;
            moonmap_disk_to_screen(&old, w, h, 0, 0, &x0, &y0);
            moonmap_disk_to_screen(o, w, h, 0, 0, &x1, &y1);
            ox = x1 - x0;
            oy = y1 - y0;
        } else {
            int step = o->draft == 2 ? 4 : 1;
            sh = render_shade(w, h, m, fs, o, step);
            if (cache) {
                if (cache->shade) cairo_surface_destroy(cache->shade);
                cache->shade = sh;
                cache->step = step;
                memcpy(cache->key, key, sizeof key);
            }
        }
        cairo_set_source_surface(cr, sh, ox, oy);
        cairo_paint(cr);
        if (!cache) cairo_surface_destroy(sh);
    } else {
        double cx, cy;
        moonmap_disk_to_screen(o, w, h, 0, 0, &cx, &cy);
        cairo_arc(cr, cx, cy, moonmap_scale(o, w, h), 0, 2 * M_PI);
        set_ink(cr, o, 0.8);
        cairo_set_line_width(cr, 1.2);
        cairo_stroke(cr);
    }
    if (o->grid) draw_grid(cr, w, h, m, o);
    if (o->terminator) draw_terminator(cr, w, h, m, o);
    draw_features(cr, w, h, m, fs, o);
    draw_selected(cr, w, h, m, fs, o);
    draw_frame(cr, w, h, m, o);
    if (o->cartouche) draw_cartouche(cr, w, h, m, o);
    cairo_restore(cr);
}

int moonmap_pick(const MapOpts *o, int w, int h, const SlMoon *m, const SlFeatures *fs, double sx, double sy)
{
    if (!fs) return -1;
    double xi, eta, lon, lat;
    moonmap_screen_to_disk(o, w, h, sx, sy, &xi, &eta);
    if (!sl_disk_to_sel(m, xi, eta, &lon, &lat)) return -1;
    double s = moonmap_scale(o, w, h);
    /* Tolerancia: unos 6 píxeles; solo formaciones que se dibujan a este acercamiento. */
    double tol = 6.0 / s * R2D;
    double min_km = 5.0 / s * SL_MOON_RADIUS_KM;
    return sl_features_at(fs, lon, lat, tol, min_km);
}

int moonmap_terminator_list(const SlMoon *m, const SlFeatures *fs, double min_km, double max_alt, int *out, int max)
{
    if (!fs) return 0;
    Cand *c = malloc((size_t)fs->n * sizeof *c);
    if (!c) return 0;
    int n = 0;
    for (int i = 0; i < fs->n; i++) {
        const SlFeature *f = &fs->f[i];
        if (f->diam < min_km || f->type == SL_FT_SATELLITE || f->type == SL_FT_ASTRONAUT || f->type == SL_FT_STATIO)
            continue;
        double xi, eta;
        if (sl_sel_to_disk(m, f->lon, f->lat, &xi, &eta) < 0.15) continue;
        double alt = sl_sun_alt_at(m, f->lon, f->lat);
        if (alt < 0 || alt > max_alt) continue;
        /* Las formaciones lineales (rimas, dorsos, valles…) dan su largo, no su ancho: pesan menos. */
        int linear = f->type == SL_FT_RIMA || f->type == SL_FT_DORSUM || f->type == SL_FT_RUPES || f->type == SL_FT_CATENA ||
                     f->type == SL_FT_VALLIS;
        c[n++] = (Cand){ i, linear ? f->diam * 0.4 : f->diam };
    }
    qsort(c, (size_t)n, sizeof *c, cmp_cand);
    if (n > max) n = max;
    for (int i = 0; i < n; i++) out[i] = c[i].idx;
    free(c);
    return n;
}

int moonmap_png(const char *path, int size, const SlMoon *m, const SlFeatures *fs, const MapOpts *o)
{
    cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, size, size);
    cairo_t *cr = cairo_create(s);
    moonmap_draw(cr, size, size, m, fs, o, NULL);
    cairo_destroy(cr);
    cairo_status_t st = cairo_surface_write_to_png(s, path);
    cairo_surface_destroy(s);
    return st == CAIRO_STATUS_SUCCESS ? 0 : -1;
}
