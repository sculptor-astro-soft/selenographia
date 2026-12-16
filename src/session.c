/* Selenographia — importar, buscar el limbo, guardar con miniatura.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "session.h"
#include "imgload.h"
#include "moonmap.h"
#include "i18n.h"
#include "settings.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../core/sas_compat.h"

int sl_find_limb(SlObs *o, int index, const PmImage *img, double r_fixed, const SlFeatures *fs, char *msg, size_t len)
{
    SlImage *im = &o->images[index];
    SlLimbFit f;
    if (!sl_limb_fit(img, r_fixed, &f) || !f.ok) {
        snprintf(msg, len, _("No se encontró el limbo: %s"), f.msg[0] ? f.msg : _("sin puntos"));
        return 0;
    }
    im->limb_cx = f.cx;
    im->limb_cy = f.cy;
    im->limb_r = f.r;
    im->limb_rms = f.rms;
    im->limb_npoints = f.ninliers;
    char loc[256];
    sl_image_locate(o, im, fs, 0, loc, sizeof loc);
    snprintf(msg, len, _("Limbo: centro (%.1f, %.1f), radio %.1f px%s, %d puntos, residuo %.2f px, arco %.0f°. %s"),
             f.cx + 1, f.cy + 1, f.r, f.fixed_radius ? _(" (fijo)") : "", f.ninliers, f.rms, f.span_deg, loc);
    return 1;
}

int sl_import(SlObs *o, const char *path, SlImageKind kind, const SlFeatures *fs, char *msg, size_t len)
{
    PmImage *img = NULL;
    SlImgInfo info;
    char err[256];
    if (sl_img_load(path, &img, &info, err, sizeof err) != 0) {
        snprintf(msg, len, "%s: %s", path, err);
        return -1;
    }
    int idx = sl_obs_add_image(o, path, kind, info.w, info.h, info.jd, info.focal_mm, info.pixel_um, err, sizeof err);
    if (idx < 0) {
        snprintf(msg, len, "%s: %s", path, err);
        pm_image_free(img);
        return -1;
    }
    GdkPixbuf *pb = sl_img_thumb(img, 160);
    if (pb) {
        sl_img_thumb_store(o->dir, path, pb);
        g_object_unref(pb);
    }
    const char *b = sas_last_sep(path);
    snprintf(msg, len, _("%s: %d×%d%s"), b ? b + 1 : path, info.w, info.h,
             info.jd > 0 ? _(", con hora en la cabecera") : "");
    double r = sl_obs_radius_px(o, &o->images[idx]);
    if (kind == SL_KIND_IMAGE && r > 0 && o->instr.method == SL_METHOD_IMAGING) {
        char lm[512];
        sl_find_limb(o, idx, img, r, fs, lm, sizeof lm);
        size_t l = strlen(msg);
        snprintf(msg + l, len - l, ". %s", lm);
    } else if (kind == SL_KIND_IMAGE) {
        /* Sin escala (afocal): radio libre, y solo si se ve un arco largo (disco entero o casi). */
        SlLimbFit f;
        if (sl_limb_fit(img, 0, &f) && f.ok && f.span_deg >= 120 && f.rms < 3) {
            char lm[512];
            sl_find_limb(o, idx, img, 0, fs, lm, sizeof lm);
            size_t l = strlen(msg);
            snprintf(msg + l, len - l, ". %s", lm);
        }
    }
    pm_image_free(img);
    return idx;
}

void sl_obs_thumb_path(const SlObs *o, char *out, size_t n)
{
    snprintf(out, n, "%s/thumb.png", o->dir);
}

static void write_thumb(SlObs *o, const SlFeatures *fs)
{
    char p[1200];
    sl_obs_thumb_path(o, p, sizeof p);
    for (int i = 0; i < o->nimages; i++) {
        GdkPixbuf *pb = sl_img_thumb_cached(o->dir, o->images[i].path, 96);
        if (pb) {
            gdk_pixbuf_save(pb, p, "png", NULL, NULL);
            g_object_unref(pb);
            return;
        }
    }
    /* Sin imágenes: la Luna de ese momento. */
    moonmap_textures(app_datadir());
    SlMoon m;
    sl_obs_moon(o, NULL, &m);
    MapOpts mo;
    moonmap_opts_default(&mo);
    mo.names = mo.craters = mo.cartouche = mo.libration = mo.terminator = 0;
    mo.zoom = 1.08;
    moonmap_png(p, 96, &m, fs, &mo);
}

int sl_save(SlObs *o, const SlFeatures *fs, char *err, size_t errlen)
{
    if (sl_obs_save(o, err, errlen) != 0) return -1;
    write_thumb(o, fs);
    return 0;
}
