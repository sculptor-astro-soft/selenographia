/* core/relief.c — relieve de la Luna: global de 16 px/grado, zonas de 64 y 128 a demanda, pendientes y sombras
 * proyectadas. Ver relief.h.
 * © 2026 Santiago Roland, Sculptor Astro Soft. GNU General Public License, versión 3 o posterior. */
#include "relief.h"
#include "slz.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define R_KM 1737.4
#define D2R_ (M_PI / 180.0)
#define NLAT (180 / RL_ZONE_DEG)
#define NLON (360 / RL_ZONE_DEG)

enum { Z_UNKNOWN = 0, Z_LOADED, Z_ABSENT };

typedef struct {
    SlzGrid g;
    unsigned long used;
} Zone;

struct Relief {
    SlzGrid glob;                    /* 16 px/grado, la Luna entera */
    float cellmax[180][360];         /* metros: máximo de cada grado (y sus vecinos), para saltar en las sombras */
    double hmax;
    char **dirs;
    int ndirs;
    size_t budget, bytes;
    unsigned long clock;
    Zone *z[RL_LEVELS - 1][NLAT][NLON];
    unsigned char st[RL_LEVELS - 1][NLAT][NLON];
};

int relief_ppd(int level) { return level <= 0 ? 16 : level == 1 ? 64 : 128; }

int relief_level_for(double deg_per_px)
{
    /* Un píxel de relieve puede medir hasta 1,5 píxeles de pantalla sin que se note. */
    if (deg_per_px >= 1.5 / 16) return 0;
    if (deg_per_px >= 1.5 / 64) return 1;
    return 2;
}

void relief_zone_name(RlZone z, char *out, size_t len)
{
    snprintf(out, len, "z%03d_%c%02d_%03d.slz", relief_ppd(z.level), z.lat_min >= 0 ? 'N' : 'S', abs(z.lat_min),
             z.lon_min);
}

int relief_zone_exists(RlZone z)
{
    return z.level >= 1 && z.level < RL_LEVELS && z.lat_min >= -90 && z.lat_min <= 80 &&
           (z.lon_min >= 260 || z.lon_min <= 90);
}

static void build_cellmax(Relief *r)
{
    float (*m)[360] = malloc(sizeof(float[180][360]));
    if (!m) return;
    const SlzGrid *g = &r->glob;
    for (int a = 0; a < 180; a++)
        for (int o = 0; o < 360; o++) m[a][o] = -1e9f;
    r->hmax = -1e9;
    for (int j = 0; j < g->h; j++) {
        int a = j * 180 / g->h;
        for (int i = 0; i < g->w; i++) {
            int o = i * 360 / g->w;
            float v = g->v[(size_t)j * g->w + i];
            if (v > m[a][o]) m[a][o] = v;
            if (v > r->hmax) r->hmax = v;
        }
    }
    /* Con los vecinos y un margen: las zonas finas tienen picos un poco más altos que el promedio de 16 px/grado. */
    for (int a = 0; a < 180; a++)
        for (int o = 0; o < 360; o++) {
            float x = -1e9f;
            for (int da = -1; da <= 1; da++)
                for (int dl = -1; dl <= 1; dl++) {
                    int aa = a + da, oo = (o + dl + 360) % 360;
                    if (aa < 0 || aa > 179) continue;
                    if (m[aa][oo] > x) x = m[aa][oo];
                }
            r->cellmax[a][o] = x + 400.0f;
        }
    r->hmax += 400.0;
    free(m);
}

Relief *relief_new(const char *global, const char *const *dirs, int ndirs, size_t budget)
{
    Relief *r = calloc(1, sizeof *r);
    if (!r) return NULL;
    char err[200];
    if (!global || slz_read(global, &r->glob, err, sizeof err) != 0 || r->glob.lon_min != 0 || r->glob.lat_min != -90 ||
        r->glob.w != 360 * r->glob.ppd || r->glob.h != 180 * r->glob.ppd) {
        slz_free(&r->glob);
        free(r);
        return NULL;
    }
    build_cellmax(r);
    r->budget = budget;
    r->dirs = calloc(ndirs > 0 ? ndirs : 1, sizeof(char *));
    for (int i = 0; i < ndirs; i++)
        if (dirs[i]) r->dirs[r->ndirs++] = strdup(dirs[i]);
    return r;
}

void relief_free(Relief *r)
{
    if (!r) return;
    for (int l = 0; l < RL_LEVELS - 1; l++)
        for (int a = 0; a < NLAT; a++)
            for (int o = 0; o < NLON; o++)
                if (r->z[l][a][o]) {
                    slz_free(&r->z[l][a][o]->g);
                    free(r->z[l][a][o]);
                }
    for (int i = 0; i < r->ndirs; i++) free(r->dirs[i]);
    free(r->dirs);
    slz_free(&r->glob);
    free(r);
}

void relief_begin(Relief *r)
{
    if (r) r->clock++;
}

void relief_rescan(Relief *r)
{
    if (!r) return;
    for (int l = 0; l < RL_LEVELS - 1; l++)
        for (int a = 0; a < NLAT; a++)
            for (int o = 0; o < NLON; o++)
                if (r->st[l][a][o] == Z_ABSENT) r->st[l][a][o] = Z_UNKNOWN;
}

double relief_hmax(const Relief *r) { return r ? r->hmax : 0; }

static void evict(Relief *r)
{
    while (r->bytes > r->budget) {
        Zone *old = NULL;
        int L = 0, A = 0, O = 0;
        for (int l = 0; l < RL_LEVELS - 1; l++)
            for (int a = 0; a < NLAT; a++)
                for (int o = 0; o < NLON; o++) {
                    Zone *z = r->z[l][a][o];
                    if (z && z->used < r->clock && (!old || z->used < old->used)) {
                        old = z;
                        L = l, A = a, O = o;
                    }
                }
        if (!old) return;   /* todo lo que queda se usa en esta vista */
        r->bytes -= (size_t)old->g.w * old->g.h * sizeof(int16_t);
        slz_free(&old->g);
        free(old);
        r->z[L][A][O] = NULL;
        r->st[L][A][O] = Z_UNKNOWN;
    }
}

static int load_zone(Relief *r, int level, int a, int o)
{
    RlZone k = { level, a * RL_ZONE_DEG - 90, o * RL_ZONE_DEG };
    char name[64], path[2048], err[200];
    relief_zone_name(k, name, sizeof name);
    for (int i = 0; i < r->ndirs; i++) {
        snprintf(path, sizeof path, "%s/%s", r->dirs[i], name);
        Zone *z = calloc(1, sizeof *z);
        if (!z) return 0;
        if (slz_read(path, &z->g, err, sizeof err) == 0 && z->g.ppd == relief_ppd(level) &&
            z->g.w == RL_ZONE_DEG * z->g.ppd && z->g.h == RL_ZONE_DEG * z->g.ppd && z->g.lat_min == k.lat_min &&
            z->g.lon_min == k.lon_min) {
            z->used = r->clock;
            r->z[level - 1][a][o] = z;
            r->st[level - 1][a][o] = Z_LOADED;
            r->bytes += (size_t)z->g.w * z->g.h * sizeof(int16_t);
            return 1;
        }
        slz_free(&z->g);
        free(z);
    }
    r->st[level - 1][a][o] = Z_ABSENT;
    return 0;
}

int relief_prepare(Relief *r, int level, double lat0, double lat1, double lon0, double lon1, RlZone *missing, int max)
{
    if (!r || level < 1) return 0;
    if (level >= RL_LEVELS) level = RL_LEVELS - 1;
    int nmiss = 0;
    int a0 = (int)floor((fmax(-90, fmin(lat0, lat1)) + 90) / RL_ZONE_DEG);
    int a1 = (int)floor((fmin(89.999, fmax(lat0, lat1)) + 90) / RL_ZONE_DEG);
    lon0 = fmod(fmod(lon0, 360) + 360, 360);
    lon1 = fmod(fmod(lon1, 360) + 360, 360);
    int o0 = (int)floor(lon0 / RL_ZONE_DEG), o1 = (int)floor(lon1 / RL_ZONE_DEG);
    int no = (o1 - o0 + NLON) % NLON + 1;
    if (lon0 == lon1) no = NLON;
    /* Primero se marca lo que se va a usar, para que evict() no lo descargue. */
    for (int pass = 0; pass < 2; pass++)
        for (int a = a0; a <= a1; a++)
            for (int k = 0; k < no; k++) {
                int o = (o0 + k) % NLON;
                RlZone z = { level, a * RL_ZONE_DEG - 90, o * RL_ZONE_DEG };
                if (!relief_zone_exists(z)) continue;
                Zone *p = r->z[level - 1][a][o];
                if (pass == 0) {
                    if (p) p->used = r->clock;
                    continue;
                }
                if (!p && r->st[level - 1][a][o] == Z_UNKNOWN) load_zone(r, level, a, o);
                if (!r->z[level - 1][a][o]) {
                    if (missing && nmiss < max) missing[nmiss] = z;
                    nmiss++;
                }
            }
    evict(r);
    return nmiss;
}

/* Una muestra del nivel en coordenadas de píxel globales (X hacia el Este desde 0°, Y hacia el Sur desde 90°N). */
static inline int sample(const Relief *r, int level, long X, long Y, float *out)
{
    int p = relief_ppd(level);
    long W = 360L * p, H = 180L * p;
    X %= W;
    if (X < 0) X += W;
    if (Y < 0) Y = 0;
    if (Y >= H) Y = H - 1;
    if (level == 0) {
        *out = r->glob.v[(size_t)Y * r->glob.w + X];
        return 1;
    }
    long Z = (long)RL_ZONE_DEG * p;
    int a = NLAT - 1 - (int)(Y / Z), o = (int)(X / Z);
    const Zone *z = r->z[level - 1][a][o];
    if (!z) return 0;
    *out = z->g.v[(size_t)(Y % Z) * Z + (X % Z)];
    return 1;
}

static inline int height_at(const Relief *r, double lon, double lat, int level, double *out)
{
    int p = relief_ppd(level);
    double fx = lon * p - 0.5, fy = (90.0 - lat) * p - 0.5;
    long X = (long)floor(fx), Y = (long)floor(fy);
    double tx = fx - X, ty = fy - Y;
    float a, b, c, d;
    if (!sample(r, level, X, Y, &a) || !sample(r, level, X + 1, Y, &b) || !sample(r, level, X, Y + 1, &c) ||
        !sample(r, level, X + 1, Y + 1, &d))
        return 0;
    *out = (a + (b - a) * tx) * (1 - ty) + (c + (d - c) * tx) * ty;
    return 1;
}

double relief_height(const Relief *r, double lon, double lat, int level)
{
    if (!r) return 0;
    if (lon < 0) lon += 360;
    if (level >= RL_LEVELS) level = RL_LEVELS - 1;
    double h;
    for (int l = level; l > 0; l--)
        if (height_at(r, lon, lat, l, &h)) return h;
    height_at(r, lon, lat, 0, &h);
    return h;
}

int relief_level_at(const Relief *r, double lon, double lat, int level)
{
    if (!r) return 0;
    if (lon < 0) lon += 360;
    if (level >= RL_LEVELS) level = RL_LEVELS - 1;
    double h;
    for (int l = level; l > 0; l--)
        if (height_at(r, lon, lat, l, &h)) return l;
    return 0;
}

void relief_gradient(const Relief *r, double lon, double lat, int level, double step_deg, double *ge, double *gn)
{
    *ge = *gn = 0;
    if (!r) return;
    level = relief_level_at(r, lon, lat, level);
    double d = fmax(step_deg, 1.0 / relief_ppd(level));
    double c = fmax(cos(lat * D2R_), 0.02);
    double dx = d * D2R_ * R_KM * 1000.0;
    *ge = (relief_height(r, lon + d / c, lat, level) - relief_height(r, lon - d / c, lat, level)) / (2 * dx);
    *gn = (relief_height(r, lon, fmin(lat + d, 90), level) - relief_height(r, lon, fmax(lat - d, -90), level)) / (2 * dx);
}

double relief_sunlit(const Relief *r, const double b[3], double h0, const double u[3], int level)
{
    if (!r) return 1;
    level = relief_level_at(r, atan2(b[1], b[0]) / D2R_, asin(fmax(-1, fmin(1, b[2]))) / D2R_, level);
    const double ds0 = 1.0 / relief_ppd(level) * D2R_ * R_KM;   /* un píxel de relieve, km */
    const double rp = R_KM + h0 / 1000.0, top = R_KM + r->hmax / 1000.0;
    double P[3] = { b[0] * rp, b[1] * rp, b[2] * rp };
    double best = 1e9;   /* el ángulo más bajo por encima del terreno, radianes */
    double s = ds0;
    while (s < 600.0) {
        double Q[3] = { P[0] + s * u[0], P[1] + s * u[1], P[2] + s * u[2] };
        double q = sqrt(Q[0] * Q[0] + Q[1] * Q[1] + Q[2] * Q[2]);
        double rising = Q[0] * u[0] + Q[1] * u[1] + Q[2] * u[2];
        if (q > top && rising > 0) break;   /* por encima de todo y alejándose */
        double lat = asin(Q[2] / q) / D2R_, lon = atan2(Q[1], Q[0]) / D2R_;
        if (lon < 0) lon += 360;
        /* Lo cercano con el nivel de la vista; lo lejano alcanza con uno más grueso. */
        int l = s < 25 * ds0 + 8 ? level : s < 120 ? (level < 1 ? level : 1) : 0;
        double ht = R_KM + relief_height(r, lon, lat, l) / 1000.0;
        double clear = (q - ht) / s;
        if (clear < best) best = clear;
        if (best < -RL_SUN_SEMIDIAM) return 0;
        /* Saltos más largos mientras el rayo va bien por encima del máximo de esa zona. */
        int ia = (int)((90.0 - lat)), io = (int)lon;
        if (ia > 179) ia = 179;
        if (ia < 0) ia = 0;
        if (io > 359) io = 359;
        double above = q - (R_KM + r->cellmax[ia][io] / 1000.0);
        if (above > 0 && rising > 0) s += fmin(12.0, fmax(s * 0.25, above * 0.5));
        else s += fmin(fmax(s * 0.05, ds0), 1.0 / relief_ppd(l) * D2R_ * R_KM);   /* nunca más de un píxel del nivel */
    }
    double f = (best + RL_SUN_SEMIDIAM) / (2 * RL_SUN_SEMIDIAM);
    if (f <= 0) return 0;
    if (f >= 1) return 1;
    return f * f * (3 - 2 * f);
}
