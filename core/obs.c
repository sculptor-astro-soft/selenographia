/* Selenographia — instrumentos y observaciones.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior.
 * (La misma forma que en Heliographia: JSON escrito a mano, lector de Uranographia.) */
#define _GNU_SOURCE
#include "obs.h"
#include "sltime.h"
#include "json.h"
#include "gettext.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *METHOD_ID[] = { "imaging", "afocal", "visual" };
static const char *METHOD_NAME[] = { N_("Cámara a foco primario"), N_("Afocal (ocular + celular)"), N_("Visual (dibujo)") };

const char *sl_method_id(SlMethod m) { return m < SL_METHOD_COUNT ? METHOD_ID[m] : METHOD_ID[0]; }
const char *sl_method_name(SlMethod m) { return _(m < SL_METHOD_COUNT ? METHOD_NAME[m] : METHOD_NAME[0]); }
SlMethod sl_method_from_id(const char *s)
{
    for (int i = 0; i < SL_METHOD_COUNT; i++) if (s && !strcmp(s, METHOD_ID[i])) return (SlMethod)i;
    return SL_METHOD_IMAGING;
}

static void copystr(char *dst, size_t n, const char *src)
{
    snprintf(dst, n, "%s", src ? src : "");
}

/* ---------- escritura JSON ---------- */

static void js(FILE *f, const char *s)
{
    fputc('"', f);
    for (const unsigned char *p = (const unsigned char *)(s ? s : ""); *p; p++) {
        switch (*p) {
        case '"': fputs("\\\"", f); break;
        case '\\': fputs("\\\\", f); break;
        case '\n': fputs("\\n", f); break;
        case '\r': fputs("\\r", f); break;
        case '\t': fputs("\\t", f); break;
        default:
            if (*p < 0x20) fprintf(f, "\\u%04x", *p);
            else fputc(*p, f);
        }
    }
    fputc('"', f);
}

static void jnum(FILE *f, double v)
{
    if (!isfinite(v)) fputs("null", f);
    else fprintf(f, "%.10g", v);
}

static void jdate(FILE *f, double jd)
{
    if (!(jd > 0)) { fputs("null", f); return; }
    char s[40];
    sl_fmt_iso(jd, s, sizeof s, 'T');
    js(f, s);
}

static FILE *open_tmp(const char *path, char *tmp, size_t n)
{
    snprintf(tmp, n, "%s.tmp%d", path, (int)getpid());
    return fopen(tmp, "w");
}

static int close_tmp(FILE *f, const char *tmp, const char *path)
{
    int bad = ferror(f);
    if (fclose(f) != 0) bad = 1;
    if (bad || rename(tmp, path) != 0) { remove(tmp); return -1; }
    return 0;
}

static double jget_date(const JVal *o, const char *key)
{
    double jd = 0;
    const char *s = json_str(json_get(o, key), NULL);
    if (s) sl_parse_iso(s, &jd);
    return jd;
}

/* ---------- instrumentos ---------- */

void sl_instrument_default(SlInstrument *in)
{
    memset(in, 0, sizeof *in);
}

double sl_instrument_scale(const SlInstrument *in)
{
    if (in->scale > 0) return in->scale;
    if (in->focal_mm > 0 && in->pixel_um > 0) return 206.264806 * in->pixel_um / in->focal_mm;
    return 0;
}

static void instr_write(FILE *f, const SlInstrument *in, const char *ind)
{
    fprintf(f, "{\n%s  \"id\": ", ind); js(f, in->id);
    fprintf(f, ",\n%s  \"name\": ", ind); js(f, in->name);
    fprintf(f, ",\n%s  \"aperture_mm\": ", ind); jnum(f, in->aperture_mm);
    fprintf(f, ",\n%s  \"focal_mm\": ", ind); jnum(f, in->focal_mm);
    fprintf(f, ",\n%s  \"pixel_um\": ", ind); jnum(f, in->pixel_um);
    fprintf(f, ",\n%s  \"scale_arcsec_px\": ", ind); jnum(f, in->scale);
    fprintf(f, ",\n%s  \"sensor_w\": %d, \"sensor_h\": %d", ind, in->sensor_w, in->sensor_h);
    fprintf(f, ",\n%s  \"method\": ", ind); js(f, sl_method_id(in->method));
    fprintf(f, ",\n%s  \"mirror\": %s\n%s}", ind, in->mirror ? "true" : "false", ind);
}

static void instr_read(const JVal *o, SlInstrument *in)
{
    sl_instrument_default(in);
    copystr(in->id, sizeof in->id, json_str(json_get(o, "id"), ""));
    copystr(in->name, sizeof in->name, json_str(json_get(o, "name"), ""));
    in->aperture_mm = json_num(json_get(o, "aperture_mm"), 0);
    in->focal_mm = json_num(json_get(o, "focal_mm"), 0);
    in->pixel_um = json_num(json_get(o, "pixel_um"), 0);
    in->scale = json_num(json_get(o, "scale_arcsec_px"), 0);
    in->sensor_w = (int)json_num(json_get(o, "sensor_w"), 0);
    in->sensor_h = (int)json_num(json_get(o, "sensor_h"), 0);
    in->method = sl_method_from_id(json_str(json_get(o, "method"), NULL));
    in->mirror = json_bool(json_get(o, "mirror"), 0);
}

int sl_instruments_load(const char *path, SlInstruments *list)
{
    list->v = NULL;
    list->n = 0;
    JVal *root = json_load(path);
    if (!root) return 0;
    const JVal *arr = json_get(root, "instruments");
    int n = json_len(arr);
    if (n > 0) list->v = calloc((size_t)n, sizeof *list->v);
    for (int i = 0; i < n && list->v; i++) {
        instr_read(json_at(arr, i), &list->v[list->n]);
        if (list->v[list->n].id[0]) list->n++;
    }
    json_free(root);
    return list->n;
}

int sl_instruments_save(const char *path, const SlInstruments *list)
{
    char tmp[1100];
    FILE *f = open_tmp(path, tmp, sizeof tmp);
    if (!f) return -1;
    fprintf(f, "{\n  \"format\": \"selenographia-instruments\", \"version\": 1,\n  \"instruments\": [");
    for (int i = 0; i < list->n; i++) {
        fputs(i ? ",\n    " : "\n    ", f);
        instr_write(f, &list->v[i], "    ");
    }
    fputs("\n  ]\n}\n", f);
    return close_tmp(f, tmp, path);
}

void sl_instruments_free(SlInstruments *list)
{
    free(list->v);
    list->v = NULL;
    list->n = 0;
}

SlInstrument *sl_instruments_find(const SlInstruments *list, const char *id)
{
    for (int i = 0; i < list->n; i++) if (id && !strcmp(list->v[i].id, id)) return &list->v[i];
    return NULL;
}

SlInstrument *sl_instruments_add(SlInstruments *list, const SlInstrument *in)
{
    SlInstrument *old = sl_instruments_find(list, in->id);
    if (old) { *old = *in; return old; }
    SlInstrument *v = realloc(list->v, (size_t)(list->n + 1) * sizeof *v);
    if (!v) return NULL;
    list->v = v;
    list->v[list->n] = *in;
    return &list->v[list->n++];
}

void sl_instruments_remove(SlInstruments *list, const char *id)
{
    for (int i = 0; i < list->n; i++)
        if (!strcmp(list->v[i].id, id)) {
            memmove(&list->v[i], &list->v[i + 1], (size_t)(list->n - i - 1) * sizeof *list->v);
            list->n--;
            return;
        }
}

void sl_instrument_make_id(const SlInstruments *list, const char *name, char *out, size_t len)
{
    char base[40];
    size_t k = 0;
    int dash = 1;
    for (const unsigned char *p = (const unsigned char *)name; *p && k < sizeof base - 1; p++) {
        if (isalnum(*p)) { base[k++] = (char)tolower(*p); dash = 0; }
        else if (*p >= 0x80) continue;
        else if (!dash) { base[k++] = '-'; dash = 1; }
    }
    while (k && base[k - 1] == '-') k--;
    base[k] = 0;
    if (!k) snprintf(base, sizeof base, "instrumento");
    snprintf(out, len, "%s", base);
    for (int i = 2; list && sl_instruments_find(list, out); i++) snprintf(out, len, "%s-%d", base, i);
}

/* ---------- directorios ---------- */

static char g_datadir[1024];

void sl_mkdirs(const char *path)
{
    char tmp[1024];
    snprintf(tmp, sizeof tmp, "%s", path);
    for (char *p = tmp + 1; *p; p++)
        if (*p == '/') { *p = 0; mkdir(tmp, 0755); *p = '/'; }
    mkdir(tmp, 0755);
}

void sl_set_data_dir(const char *dir)
{
    snprintf(g_datadir, sizeof g_datadir, "%s", dir);
    sl_mkdirs(g_datadir);
}

const char *sl_data_dir(void)
{
    if (g_datadir[0]) return g_datadir;
    const char *env = getenv("SELENOGRAPHIA_DATA"), *xdg = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
    if (env && env[0]) snprintf(g_datadir, sizeof g_datadir, "%s", env);
    else if (xdg && xdg[0]) snprintf(g_datadir, sizeof g_datadir, "%s/selenographia", xdg);
    else snprintf(g_datadir, sizeof g_datadir, "%s/.local/share/selenographia", home ? home : "/tmp");
    sl_mkdirs(g_datadir);
    return g_datadir;
}

/* ---------- observación ---------- */

SlObs *sl_obs_new(const char *datadir, double jd, const SlInstrument *instr, const char *observer, const SlSite *site)
{
    SlObs *o = calloc(1, sizeof *o);
    if (!o) return NULL;
    o->jd = jd;
    o->instr = *instr;
    copystr(o->instrument, sizeof o->instrument, instr->id);
    copystr(o->observer, sizeof o->observer, observer);
    if (site) { o->site = *site; o->has_site = 1; }
    int y, mo, d, h, mi;
    double s;
    sl_cal(jd + 0.5 / 86400.0, &y, &mo, &d, &h, &mi, &s);
    char base[64];
    snprintf(base, sizeof base, "%04d-%02d-%02d_%02d%02d_%.24s", y, mo, d, h, mi, instr->id[0] ? instr->id : "obs");
    snprintf(o->id, sizeof o->id, "%s", base);
    for (int i = 2;; i++) {
        snprintf(o->dir, sizeof o->dir, "%s/observations/%s", datadir, o->id);
        struct stat st;
        if (stat(o->dir, &st) != 0) break;
        snprintf(o->id, sizeof o->id, "%.52s-%d", base, i % 100000);
    }
    return o;
}

void sl_obs_free(SlObs *o)
{
    if (!o) return;
    free(o->notes_after);
    free(o->images);
    free(o);
}

static const char *KIND_ID[] = { "image", "drawing" };
static const char *PLACE_ID[] = { "none", "limb", "features", "manual" };

static void write_obs(FILE *f, const SlObs *o)
{
    fprintf(f, "{\n  \"format\": \"selenographia-observation\", \"version\": 1,\n  \"id\": "); js(f, o->id);
    fprintf(f, ",\n  \"date_ut\": "); jdate(f, o->jd);
    fprintf(f, ",\n  \"duration_min\": %d", o->duration_min);
    fprintf(f, ",\n  \"observer\": "); js(f, o->observer);
    fprintf(f, ",\n  \"instrument\": "); js(f, o->instrument);
    fprintf(f, ",\n  \"instrument_data\": "); instr_write(f, &o->instr, "  ");
    if (o->has_site) {
        fprintf(f, ",\n  \"site\": { \"name\": "); js(f, o->site.name);
        fprintf(f, ", \"lat\": "); jnum(f, o->site.lat);
        fprintf(f, ", \"lon\": "); jnum(f, o->site.lon);
        fprintf(f, ", \"alt_m\": "); jnum(f, o->site.alt_m);
        fputs(" }", f);
    }
    fprintf(f, ",\n  \"seeing\": %d, \"transparency\": %d", o->seeing, o->transparency);
    fprintf(f, ",\n  \"target\": "); js(f, o->target);
    fprintf(f, ",\n  \"note\": "); js(f, o->note);

    /* La efeméride a la hora de la observación, para leer la ficha sin el programa. */
    SlMoon m;
    sl_obs_moon(o, NULL, &m);
    fprintf(f, ",\n  \"ephemeris\": { \"colongitude\": %.3f, \"sun_lat\": %.3f, \"libration_lon\": %.3f, "
               "\"libration_lat\": %.3f, \"axis_pa\": %.3f, \"semidiameter_arcsec\": %.2f, \"illuminated\": %.4f, "
               "\"age_days\": %.2f, \"altitude\": %.2f }",
            m.colong, m.sun_b, m.l, m.b, m.P, m.sd, m.illum, m.age, m.alt);

    fprintf(f, ",\n  \"sealed\": "); jdate(f, o->sealed ? o->sealed_jd : 0);
    fprintf(f, ",\n  \"notes_after\": [");
    for (int i = 0; i < o->nnotes; i++) {
        fprintf(f, "%s\n    { \"date\": ", i ? "," : "");
        jdate(f, o->notes_after[i].jd);
        fprintf(f, ", \"text\": ");
        js(f, o->notes_after[i].text);
        fputs(" }", f);
    }
    fprintf(f, "%s],\n  \"images\": [", o->nnotes ? "\n  " : "");
    for (int i = 0; i < o->nimages; i++) {
        const SlImage *im = &o->images[i];
        fprintf(f, "%s\n    {\n      \"path\": ", i ? "," : ""); js(f, im->path);
        fprintf(f, ",\n      \"label\": "); js(f, im->label);
        fprintf(f, ",\n      \"kind\": \"%s\"", KIND_ID[im->kind]);
        fprintf(f, ",\n      \"date_ut\": "); jdate(f, im->jd);
        fprintf(f, ",\n      \"w\": %d, \"h\": %d", im->w, im->h);
        fprintf(f, ",\n      \"placement\": \"%s\"", PLACE_ID[im->placement]);
        if (im->place.ok) {
            fprintf(f, ",\n      \"transform\": { \"a\": %.12g, \"b\": %.12g, \"tx\": %.12g, \"ty\": %.12g, \"mirror\": %s, "
                       "\"rms_px\": %.3f }",
                    im->place.a, im->place.b, im->place.tx, im->place.ty, im->place.mirror ? "true" : "false",
                    im->place.rms_px);
        }
        if (im->limb_r > 0)
            fprintf(f, ",\n      \"limb\": { \"cx\": %.3f, \"cy\": %.3f, \"r\": %.3f, \"rms\": %.3f, \"npoints\": %d }",
                    im->limb_cx, im->limb_cy, im->limb_r, im->limb_rms, im->limb_npoints);
        fprintf(f, ",\n      \"features\": [");
        for (int k = 0; k < im->nties; k++) {
            fprintf(f, "%s{ \"name\": ", k ? ", " : "");
            js(f, im->ties[k].feature);
            fprintf(f, ", \"x\": %.2f, \"y\": %.2f }", im->ties[k].x, im->ties[k].y);
        }
        fputs("]\n    }", f);
    }
    fprintf(f, "%s]\n}\n", o->nimages ? "\n  " : "");
}

int sl_obs_save(SlObs *o, char *err, size_t errlen)
{
    sl_mkdirs(o->dir);
    char path[1100], tmp[1200];
    snprintf(path, sizeof path, "%s/observation.json", o->dir);
    FILE *f = open_tmp(path, tmp, sizeof tmp);
    if (!f) { snprintf(err, errlen, _("no se pudo escribir %s: %s"), path, strerror(errno)); return -1; }
    write_obs(f, o);
    if (close_tmp(f, tmp, path) != 0) { snprintf(err, errlen, _("no se pudo escribir %s"), path); return -1; }
    return 0;
}

SlObs *sl_obs_load(const char *dir, char *err, size_t errlen)
{
    char path[1100];
    snprintf(path, sizeof path, "%s/observation.json", dir);
    JVal *r = json_load(path);
    if (!r) { snprintf(err, errlen, _("no hay observation.json en %s"), dir); return NULL; }
    SlObs *o = calloc(1, sizeof *o);
    if (!o) { json_free(r); snprintf(err, errlen, _("sin memoria")); return NULL; }
    snprintf(o->dir, sizeof o->dir, "%s", dir);
    copystr(o->id, sizeof o->id, json_str(json_get(r, "id"), ""));
    if (!o->id[0]) {
        const char *b = strrchr(dir, '/');
        copystr(o->id, sizeof o->id, b ? b + 1 : dir);
    }
    o->jd = jget_date(r, "date_ut");
    o->duration_min = (int)json_num(json_get(r, "duration_min"), 0);
    copystr(o->observer, sizeof o->observer, json_str(json_get(r, "observer"), ""));
    copystr(o->instrument, sizeof o->instrument, json_str(json_get(r, "instrument"), ""));
    if (json_get(r, "instrument_data")) instr_read(json_get(r, "instrument_data"), &o->instr);
    else { sl_instrument_default(&o->instr); copystr(o->instr.id, sizeof o->instr.id, o->instrument); }
    const JVal *site = json_get(r, "site");
    if (json_is(site, J_OBJ)) {
        o->has_site = 1;
        copystr(o->site.name, sizeof o->site.name, json_str(json_get(site, "name"), ""));
        o->site.lat = json_num(json_get(site, "lat"), 0);
        o->site.lon = json_num(json_get(site, "lon"), 0);
        o->site.alt_m = json_num(json_get(site, "alt_m"), 0);
    }
    o->seeing = (int)json_num(json_get(r, "seeing"), 0);
    o->transparency = (int)json_num(json_get(r, "transparency"), 0);
    copystr(o->target, sizeof o->target, json_str(json_get(r, "target"), ""));
    copystr(o->note, sizeof o->note, json_str(json_get(r, "note"), ""));
    o->sealed_jd = jget_date(r, "sealed");
    o->sealed = o->sealed_jd > 0;
    const JVal *na = json_get(r, "notes_after");
    if (json_len(na) > 0) o->notes_after = calloc((size_t)json_len(na), sizeof *o->notes_after);
    for (int i = 0; i < json_len(na) && o->notes_after; i++) {
        o->notes_after[i].jd = jget_date(json_at(na, i), "date");
        copystr(o->notes_after[i].text, sizeof o->notes_after[i].text, json_str(json_get(json_at(na, i), "text"), ""));
        o->nnotes++;
    }
    const JVal *ia = json_get(r, "images");
    if (json_len(ia) > 0) o->images = calloc((size_t)json_len(ia), sizeof *o->images);
    for (int i = 0; i < json_len(ia) && o->images; i++) {
        const JVal *e = json_at(ia, i);
        SlImage *im = &o->images[o->nimages++];
        copystr(im->path, sizeof im->path, json_str(json_get(e, "path"), ""));
        copystr(im->label, sizeof im->label, json_str(json_get(e, "label"), ""));
        im->kind = !strcmp(json_str(json_get(e, "kind"), "image"), "drawing") ? SL_KIND_DRAWING : SL_KIND_IMAGE;
        im->jd = jget_date(e, "date_ut");
        im->w = (int)json_num(json_get(e, "w"), 0);
        im->h = (int)json_num(json_get(e, "h"), 0);
        const char *pl = json_str(json_get(e, "placement"), "none");
        for (int k = 0; k < 4; k++) if (!strcmp(pl, PLACE_ID[k])) im->placement = (SlPlacement)k;
        const JVal *t = json_get(e, "transform");
        if (json_is(t, J_OBJ)) {
            im->place.a = json_num(json_get(t, "a"), 0);
            im->place.b = json_num(json_get(t, "b"), 0);
            im->place.tx = json_num(json_get(t, "tx"), 0);
            im->place.ty = json_num(json_get(t, "ty"), 0);
            im->place.mirror = json_bool(json_get(t, "mirror"), 0);
            im->place.rms_px = json_num(json_get(t, "rms_px"), 0);
            im->place.ok = im->place.a != 0 || im->place.b != 0;
        }
        if (!im->place.ok) im->placement = SL_PLACE_NONE;
        const JVal *l = json_get(e, "limb");
        if (json_is(l, J_OBJ)) {
            im->limb_cx = json_num(json_get(l, "cx"), 0);
            im->limb_cy = json_num(json_get(l, "cy"), 0);
            im->limb_r = json_num(json_get(l, "r"), 0);
            im->limb_rms = json_num(json_get(l, "rms"), 0);
            im->limb_npoints = (int)json_num(json_get(l, "npoints"), 0);
        }
        const JVal *fa = json_get(e, "features");
        for (int k = 0; k < json_len(fa) && im->nties < SL_MAX_TIES; k++) {
            const JVal *te = json_at(fa, k);
            SlImgTie *ti = &im->ties[im->nties++];
            copystr(ti->feature, sizeof ti->feature, json_str(json_get(te, "name"), ""));
            ti->x = json_num(json_get(te, "x"), 0);
            ti->y = json_num(json_get(te, "y"), 0);
        }
    }
    json_free(r);
    return o;
}

/* ---------- imágenes ---------- */

int sl_obs_add_image(SlObs *o, const char *path, SlImageKind kind, int w, int h, double jd,
                     double focal_mm, double pixel_um, char *err, size_t errlen)
{
    if (o->sealed) { snprintf(err, errlen, _("la observación está sellada")); return -1; }
    const SlInstrument *in = &o->instr;
    if (kind == SL_KIND_IMAGE && in->method == SL_METHOD_IMAGING) {
        if (in->sensor_w > 0 && in->sensor_h > 0 && !((w == in->sensor_w && h == in->sensor_h) ||
                                                      (w == in->sensor_h && h == in->sensor_w) ||
                                                      (w <= in->sensor_w && h <= in->sensor_h))) {
            snprintf(err, errlen, _("la imagen mide %d×%d y el sensor de «%s» %d×%d: es de otro instrumento"),
                     w, h, in->name, in->sensor_w, in->sensor_h);
            return -1;
        }
        if (focal_mm > 0 && in->focal_mm > 0 && fabs(focal_mm - in->focal_mm) > 0.1 * in->focal_mm) {
            snprintf(err, errlen, _("FOCALLEN = %.0f mm y «%s» tiene %.0f mm: es de otro instrumento"),
                     focal_mm, in->name, in->focal_mm);
            return -1;
        }
        if (pixel_um > 0 && in->pixel_um > 0 && fabs(pixel_um - in->pixel_um) > 0.05 * in->pixel_um
            && fabs(pixel_um - 2 * in->pixel_um) > 0.05 * in->pixel_um) {
            snprintf(err, errlen, _("XPIXSZ = %.2f µm y «%s» tiene %.2f µm: es de otro instrumento"),
                     pixel_um, in->name, in->pixel_um);
            return -1;
        }
    }
    SlImage *v = realloc(o->images, (size_t)(o->nimages + 1) * sizeof *v);
    if (!v) { snprintf(err, errlen, _("sin memoria")); return -1; }
    o->images = v;
    SlImage *im = &o->images[o->nimages];
    memset(im, 0, sizeof *im);
    copystr(im->path, sizeof im->path, path);
    im->kind = kind;
    im->w = w;
    im->h = h;
    im->jd = jd;
    return o->nimages++;
}

void sl_obs_remove_image(SlObs *o, int index)
{
    if (o->sealed || index < 0 || index >= o->nimages) return;
    memmove(&o->images[index], &o->images[index + 1], (size_t)(o->nimages - index - 1) * sizeof *o->images);
    o->nimages--;
}

double sl_image_jd(const SlObs *o, const SlImage *im)
{
    return im && im->jd > 0 ? im->jd : o->jd;
}

void sl_obs_moon(const SlObs *o, const SlImage *im, SlMoon *m)
{
    sl_moon(sl_image_jd(o, im), o->has_site ? &o->site : NULL, m);
}

double sl_obs_radius_px(const SlObs *o, const SlImage *im)
{
    double sc = sl_instrument_scale(&o->instr);
    if (sc <= 0 || (im && im->kind == SL_KIND_DRAWING)) return 0;
    SlMoon m;
    sl_obs_moon(o, im, &m);
    return m.sd / sc;
}

int sl_image_locate(const SlObs *o, SlImage *im, const SlFeatures *fs, int mirror_auto, char *msg, size_t len)
{
    SlMoon m;
    sl_obs_moon(o, im, &m);
    SlTie t[SL_MAX_TIES];
    int n = 0, hidden = 0;
    for (int i = 0; i < im->nties; i++) {
        int k = fs ? sl_features_find(fs, im->ties[i].feature) : -1;
        if (k < 0) continue;
        double z = sl_sel_to_disk(&m, fs->f[k].lon, fs->f[k].lat, &t[n].xi, &t[n].eta);
        if (z < -0.05) { hidden++; continue; }
        t[n].x = im->ties[i].x;
        t[n].y = im->ties[i].y;
        n++;
    }
    int mirror = o->instr.mirror;
    msg[0] = 0;
    if (im->limb_r > 0 && n >= 1) {
        sl_place_rotation(&im->place, im->limb_cx, im->limb_cy, im->limb_r, mirror, t, n);
        im->placement = SL_PLACE_LIMB;
        snprintf(msg, len, _("Limbo y %d formación(es): residuo %.1f px"), n, im->place.rms_px);
    } else if (n >= 2) {
        double r = sl_obs_radius_px(o, im);
        int fix = r > 0 && im->kind == SL_KIND_IMAGE && o->instr.method == SL_METHOD_IMAGING;
        int mm = (mirror_auto && n >= 3) || (im->kind == SL_KIND_DRAWING && n >= 3) ? -1 : mirror;
        if (!sl_place_solve(&im->place, t, n, fix ? r : 0, mm)) {
            snprintf(msg, len, _("Las formaciones marcadas no alcanzan para ubicar la imagen"));
            return 0;
        }
        im->placement = SL_PLACE_FEATURES;
        snprintf(msg, len, _("%d formaciones%s: residuo %.1f px%s"), n, fix ? _(", escala del instrumento") : "",
                 im->place.rms_px, im->place.mirror != mirror ? _(" · imagen espejada") : "");
    } else if (im->limb_r > 0) {
        sl_place_from_circle(&im->place, im->limb_cx, im->limb_cy, im->limb_r, 0, mirror);
        im->placement = SL_PLACE_LIMB;
        snprintf(msg, len, _("Limbo ubicado; falta el giro: marcá una formación conocida"));
    } else {
        im->placement = SL_PLACE_NONE;
        im->place.ok = 0;
        snprintf(msg, len, n == 1 ? _("Falta otra formación (o el limbo) para ubicar la imagen")
                                  : _("Sin ubicar: buscá el limbo o marcá dos formaciones"));
        return 0;
    }
    if (hidden) {
        size_t l = strlen(msg);
        snprintf(msg + l, len - l, _(" · %d formación(es) del otro lado de la Luna, ignoradas"), hidden);
    }
    return 1;
}

int sl_obs_seal(SlObs *o)
{
    if (o->sealed) return 0;
    o->sealed_jd = sl_jd_now();
    o->sealed = 1;
    return 1;
}

int sl_obs_add_note(SlObs *o, const char *text)
{
    if (!text || !text[0]) return -1;
    if (!o->sealed) {
        size_t l = strlen(o->note);
        snprintf(o->note + l, sizeof o->note - l, "%s%s", l ? "\n" : "", text);
        return 0;
    }
    SlNote *v = realloc(o->notes_after, (size_t)(o->nnotes + 1) * sizeof *v);
    if (!v) return -1;
    o->notes_after = v;
    o->notes_after[o->nnotes].jd = sl_jd_now();
    copystr(o->notes_after[o->nnotes].text, sizeof o->notes_after[o->nnotes].text, text);
    o->nnotes++;
    return 0;
}

/* ---------- lista ---------- */

static int cmp_desc(const void *a, const void *b)
{
    return strcmp(*(char *const *)b, *(char *const *)a);
}

char **sl_obs_list(const char *datadir, int *n)
{
    char dir[1100];
    snprintf(dir, sizeof dir, "%s/observations", datadir);
    *n = 0;
    DIR *d = opendir(dir);
    if (!d) return NULL;
    char **v = NULL;
    int cap = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char p[1400];
        struct stat st;
        snprintf(p, sizeof p, "%s/%s/observation.json", dir, e->d_name);
        if (stat(p, &st) != 0) continue;
        if (*n == cap) {
            cap = cap ? cap * 2 : 32;
            char **nv = realloc(v, (size_t)cap * sizeof *nv);
            if (!nv) break;
            v = nv;
        }
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        v[(*n)++] = strdup(p);
    }
    closedir(d);
    if (*n) qsort(v, (size_t)*n, sizeof *v, cmp_desc);
    return v;
}

void sl_strv_free(char **v, int n)
{
    for (int i = 0; i < n; i++) free(v[i]);
    free(v);
}
