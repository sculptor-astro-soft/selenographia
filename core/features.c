/* Selenographia — formaciones lunares con nombre.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "features.h"
#include "gettext.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define D2R (M_PI / 180.0)
#define R2D (180.0 / M_PI)
#define MOON_KM_PER_DEG (2 * M_PI * 1737.4 / 360.0)

static const struct { const char *id; const char *name; } TYPES[SL_FT_COUNT] = {
    { "Crater", N_("cráter") }, { "Satellite Feature", N_("cráter satélite") }, { "Mare", N_("mar") },
    { "Oceanus", N_("océano") }, { "Lacus", N_("lago") }, { "Sinus", N_("bahía") }, { "Palus", N_("pantano") },
    { "Mons", N_("monte") }, { "Promontorium", N_("promontorio") }, { "Vallis", N_("valle") },
    { "Rima", N_("rima") }, { "Dorsum", N_("dorso") }, { "Rupes", N_("escarpe") }, { "Catena", N_("cadena de cráteres") },
    { "Planitia", N_("llanura") }, { "Albedo Feature", N_("formación de albedo") },
    { "Astronaut-named features", N_("nombre de astronautas") }, { "Statio", N_("estación") }, { "", N_("formación") },
};

const char *sl_ftype_id(SlFeatureType t) { return t < SL_FT_COUNT ? TYPES[t].id : ""; }
const char *sl_ftype_name(SlFeatureType t) { return _(TYPES[t < SL_FT_COUNT ? t : SL_FT_OTHER].name); }

SlFeatureType sl_ftype_from_id(const char *s)
{
    for (int i = 0; i < SL_FT_OTHER; i++)
        if (s && !strcmp(s, TYPES[i].id)) return (SlFeatureType)i;
    return SL_FT_OTHER;
}

int sl_ftype_is_dark(SlFeatureType t)
{
    return t == SL_FT_MARE || t == SL_FT_OCEANUS || t == SL_FT_LACUS || t == SL_FT_SINUS || t == SL_FT_PALUS;
}

/* Minúsculas y sin tildes (UTF-8 de Latin-1 a ASCII), para comparar nombres. */
static void fold(const char *s, char *out, int len)
{
    int k = 0;
    const unsigned char *p = (const unsigned char *)s;
    while (*p && k < len - 1) {
        unsigned c = *p++;
        if (c == 0xC3 && (*p & 0xC0) == 0x80) {
            /* U+00C0–U+00DF y U+00E0–U+00FF: la misma letra sin tilde */
            static const char map[] = "aaaaaaaceeeeiiiidnooooo/ouuuuyts";
            c = (unsigned char)map[(*p++ - 0x80) & 0x1F];
        } else if (c >= 0x80) {
            while ((*p & 0xC0) == 0x80) p++;
            continue;
        }
        out[k++] = (char)tolower((int)c);
    }
    out[k] = 0;
}

void sl_feature_parent_name(const char *name, char *out, int len)
{
    snprintf(out, (size_t)len, "%s", name);
    char *sp = strrchr(out, ' ');
    if (sp && sp[1] && !sp[2] && isupper((unsigned char)sp[1])) *sp = 0;
}

static int cmp_name(const void *a, const void *b)
{
    return strcmp(((const SlFeature *)a)->name, ((const SlFeature *)b)->name);
}

int sl_features_load(const char *path, SlFeatures *fs, char *err, int errlen)
{
    memset(fs, 0, sizeof *fs);
    FILE *f = fopen(path, "rb");
    if (!f) { snprintf(err, (size_t)errlen, _("no se pudo abrir: %s"), path); return -1; }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n <= 0 || n > 64L * 1024 * 1024) { fclose(f); snprintf(err, (size_t)errlen, _("archivo vacío: %s"), path); return -1; }
    fs->buf = malloc((size_t)n + 1);
    if (!fs->buf || fread(fs->buf, 1, (size_t)n, f) != (size_t)n) {
        fclose(f); free(fs->buf); fs->buf = NULL;
        snprintf(err, (size_t)errlen, _("no se pudo leer: %s"), path);
        return -1;
    }
    fclose(f);
    fs->buf[n] = 0;
    int lines = 0;
    for (long i = 0; i < n; i++) lines += fs->buf[i] == '\n';
    fs->f = calloc((size_t)lines + 1, sizeof *fs->f);
    if (!fs->f) { free(fs->buf); fs->buf = NULL; snprintf(err, (size_t)errlen, _("sin memoria")); return -1; }
    char *save = NULL;
    for (char *line = strtok_r(fs->buf, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        if (line[0] == '#' || !line[0]) continue;
        char *col[6] = { 0 };
        int c = 0;
        col[c++] = line;
        for (char *p = line; *p && c < 6; p++)
            if (*p == '\t') { *p = 0; col[c++] = p + 1; }
        if (c < 5) continue;
        char *cr = strchr(col[c - 1], '\r');
        if (cr) *cr = 0;
        SlFeature *ft = &fs->f[fs->n++];
        ft->name = col[0];
        ft->type = sl_ftype_from_id(col[1]);
        ft->lat = (float)strtod(col[2], NULL);
        ft->lon = (float)strtod(col[3], NULL);
        ft->diam = (float)strtod(col[4], NULL);
        ft->alias = c > 5 ? col[5] : "";
        double la = ft->lat * D2R, lo = ft->lon * D2R;
        ft->v[0] = (float)(cos(la) * cos(lo));
        ft->v[1] = (float)(cos(la) * sin(lo));
        ft->v[2] = (float)sin(la);
        ft->parent = -1;
    }
    qsort(fs->f, (size_t)fs->n, sizeof *fs->f, cmp_name);
    for (int i = 0; i < fs->n; i++)
        if (fs->f[i].type == SL_FT_SATELLITE) {
            char p[128];
            sl_feature_parent_name(fs->f[i].name, p, sizeof p);
            fs->f[i].parent = sl_features_find(fs, p);
        }
    return 0;
}

void sl_features_free(SlFeatures *fs)
{
    free(fs->f);
    free(fs->buf);
    memset(fs, 0, sizeof *fs);
}

int sl_features_find(const SlFeatures *fs, const char *name)
{
    char q[160], t[160];
    fold(name, q, sizeof q);
    /* Búsqueda binaria por el nombre ASCII y, si no, recorrido con tildes plegadas. */
    int lo = 0, hi = fs->n - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2, c = strcmp(fs->f[mid].name, name);
        if (!c) return mid;
        if (c < 0) lo = mid + 1; else hi = mid - 1;
    }
    for (int i = 0; i < fs->n; i++) {
        fold(fs->f[i].name, t, sizeof t);
        if (!strcmp(t, q)) return i;
    }
    return -1;
}

static int rank(const SlFeature *f)
{
    if (sl_ftype_is_dark(f->type)) return 0;
    if (f->type == SL_FT_SATELLITE) return 3;
    if (f->type == SL_FT_ASTRONAUT || f->type == SL_FT_STATIO) return 4;
    return f->diam >= 20 ? 1 : 2;
}

int sl_features_search(const SlFeatures *fs, const char *query, int *out, int max)
{
    char q[160], t[160];
    fold(query, q, sizeof q);
    if (!q[0] || max <= 0) return 0;
    int n = 0;
    for (int pass = 0; pass < 2 && n < max; pass++)          /* primero los que empiezan con q */
        for (int r = 0; r <= 4 && n < max; r++)
            for (int i = 0; i < fs->n && n < max; i++) {
                const SlFeature *f = &fs->f[i];
                if (rank(f) != r) continue;
                fold(f->name, t, sizeof t);
                char *hit = strstr(t, q);
                if (!hit && f->alias[0]) {
                    fold(f->alias, t, sizeof t);
                    hit = strstr(t, q);
                }
                if (!hit || (pass == 0) != (hit == t)) continue;
                out[n++] = i;
            }
    return n;
}

int sl_features_at(const SlFeatures *fs, double lon, double lat, double tol_deg, double min_diam)
{
    double la = lat * D2R, lo = lon * D2R;
    double p[3] = { cos(la) * cos(lo), cos(la) * sin(lo), sin(la) };
    int best = -1;
    double bscore = 1e9;
    for (int i = 0; i < fs->n; i++) {
        const SlFeature *f = &fs->f[i];
        if (min_diam > 0 && f->diam < min_diam) continue;
        double d = acos(fmax(-1.0, fmin(1.0, p[0] * f->v[0] + p[1] * f->v[1] + p[2] * f->v[2]))) * R2D;
        double r = f->diam / 2.0 / MOON_KM_PER_DEG;
        if (d > r + tol_deg) continue;
        /* Entre las que lo contienen gana la más chica (Copernicus antes que Mare Insularum). */
        double score = (d <= r ? 0 : 1000) + r + (d > r ? d - r : 0);
        if (score < bscore) { bscore = score; best = i; }
    }
    return best;
}
