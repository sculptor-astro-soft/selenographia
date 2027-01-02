/* Selenographia — ventana principal.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior.
 *
 * Izquierda: fichas de las observaciones e imágenes de la abierta.
 * Centro: el mapa de la Luna (1) o la imagen actual con los nombres encima (2).
 * Derecha: fecha, efeméride, búsqueda y «para mirar ahora» (mapa); ubicación y formaciones
 * marcadas (imagen). Abajo: información de lo que está bajo el puntero y barra de estado.
 */
#include "app.h"
#include "cli.h"
#include "imgload.h"
#include "session.h"
#include "version.h"
#include "splash.h"
#include "splash_img.h"
#include "app_icon.h"
#include "../core/sltime.h"
#include "i18n.h"
#include "sculptor_icons.h"
#include "sl_icons.h"

#include <gdk/gdkkeysyms.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/sas_compat.h"

#define D2R (M_PI / 180.0)
#define R2D (180.0 / M_PI)
#define KM_PER_DEG (2 * M_PI * SL_MOON_RADIUS_KM / 360.0)

enum { CARD_PIX, CARD_TEXT, CARD_DIR, CARD_N };
enum { IM_PIX, IM_TEXT, IM_INDEX, IM_N };
enum { LS_TEXT, LS_INDEX, LS_N };

static const char *MONTHS[] = { N_("enero"), N_("febrero"), N_("marzo"), N_("abril"), N_("mayo"), N_("junio"),
                                N_("julio"), N_("agosto"), N_("septiembre"), N_("octubre"), N_("noviembre"),
                                N_("diciembre") };

static void refresh_images(App *a);
static void refresh_side(App *a);
static void set_image(App *a, int idx);
static void set_view(App *a, int view);
static void update_moon(App *a);
static void sync_toggles(App *a);

/* ---------- utilidades ---------- */

static void status(App *a, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void status(App *a, const char *fmt, ...)
{
    char s[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s, sizeof s, fmt, ap);
    va_end(ap);
    gtk_statusbar_pop(GTK_STATUSBAR(a->statusbar), 1);
    gtk_statusbar_push(GTK_STATUSBAR(a->statusbar), 1, s);
}

static void info(App *a, const char *markup)
{
    gtk_label_set_markup(GTK_LABEL(a->info_label), markup);
}

static void pump(void)
{
    while (gtk_events_pending()) gtk_main_iteration_do(FALSE);
}

static const char *base_name(const char *p)
{
    const char *b = sas_last_sep(p);
    return b ? b + 1 : p;
}

static int editable(App *a)
{
    return a->obs && !a->obs->sealed;
}

static SlImage *cur_image(App *a)
{
    return a->obs && a->cur >= 0 && a->cur < a->obs->nimages ? &a->obs->images[a->cur] : NULL;
}

static const SlSite *site_of(App *a)
{
    if (a->obs && a->follow) return a->obs->has_site ? &a->obs->site : NULL;
    return a->st.has_site ? &a->st.site : NULL;
}

static void update_mode(App *a)
{
    char s[256] = "";
    if (a->view == VIEW_IMAGE && a->marking)
        snprintf(s, sizeof s, _("MARCAR — clic sobre una formación conocida y elegí su nombre · Esc termina"));
    else if (a->obs && a->obs->sealed) snprintf(s, sizeof s, _("Sellada: solo se agregan notas (A)"));
    gtk_label_set_text(GTK_LABEL(a->mode_label), s);
}

/* ---------- tema ---------- */

void app_apply_theme(App *a)
{
#ifdef _WIN32
    /* El tema MS-Windows dibuja entradas, listas, botones y la barra con Windows mismo e ignora los colores de los
     * gtkrc: la visión nocturna salía medio blanca. Con la visión nocturna o el aspecto clásico, el tema Raleigh
     * (viene en el zip), que sí los toma; al apagarlos, otra vez el aspecto de Windows. Igual que Uranographia. */
    g_object_set(gtk_settings_get_default(), "gtk-theme-name",
                 a->st.night || a->st.classic_theme ? "Raleigh" : "MS-Windows", NULL);
#endif
    char **files = g_new0(char *, a->n_rc_default + 3);
    int k = 0;
    for (int i = 0; i < a->n_rc_default; i++) files[k++] = g_strdup(a->rc_default[i]);
    if (a->st.classic_theme) files[k++] = g_build_filename(app_datadir(), "themes", "classic.gtkrc", NULL);
    if (a->st.night) files[k++] = g_build_filename(app_datadir(), "themes", "night.gtkrc", NULL);
    gtk_rc_set_default_files(files);
    gtk_rc_reparse_all_for_settings(gtk_settings_get_default(), TRUE);
    gtk_rc_reset_styles(gtk_settings_get_default());
    g_strfreev(files);
    a->mo.night = a->st.night;
    if (a->area) gtk_widget_queue_draw(a->area);
}

/* ---------- efeméride ---------- */

static double view_jd(App *a)
{
    SlImage *im = cur_image(a);
    if (a->obs && a->follow) return a->view == VIEW_IMAGE && im ? sl_image_jd(a->obs, im) : a->obs->jd;
    return a->map_jd;
}

static void update_moon(App *a)
{
    sl_moon(view_jd(a), site_of(a), &a->moon);
}

static void fmt_local(App *a, double jd, char *out, size_t n)
{
    if (isnan(jd)) { snprintf(out, n, "—"); return; }
    char s[40];
    sl_fmt_iso(jd, s, sizeof s, ' ');
    snprintf(out, n, "%s", s + 11);   /* solo la hora (UT) */
}

static void refresh_ephem(App *a)
{
    const SlMoon *m = &a->moon;
    char d[40], lib[96], buf[2048];
    sl_fmt_iso(m->jd, d, sizeof d, ' ');
    if (!gtk_widget_has_focus(a->date_entry)) gtk_entry_set_text(GTK_ENTRY(a->date_entry), d);
    moonmap_libration_text(m, lib, sizeof lib);
    int n = snprintf(buf, sizeof buf,
        _("<b>%s</b> · edad %.1f d\nIluminada %.1f %%\nColongitud <b>%.2f°</b>\nSol en lat. %+.2f°\n"
          "Libración l %+.2f° b %+.2f°\n  <small>%s</small>\nEje %.2f° · semidiám. %.1f″"),
        m->waxing ? _("Creciente") : _("Menguante"), m->age, m->illum * 100, m->colong, m->sun_b, m->l, m->b, lib, m->P, m->sd);
    const SlSite *s = site_of(a);
    if (s && n > 0 && (size_t)n < sizeof buf) {
        double r, t, st;
        sl_moon_riseset(floor(m->jd - 0.5) + 0.5, s, &r, &t, &st);
        char rs[40], ts[40], ss[40];
        fmt_local(a, r, rs, sizeof rs);
        fmt_local(a, t, ts, sizeof ts);
        fmt_local(a, st, ss, sizeof ss);
        snprintf(buf + n, sizeof buf - (size_t)n,
                 _("\nAltura %.1f° · azimut %.0f°\nSol a %.1f°\n<small>Sale %s · tránsito %s · se pone %s UT</small>"),
                 m->alt, m->az, m->sun_alt, rs, ts, ss);
    } else if (n > 0 && (size_t)n < sizeof buf) {
        snprintf(buf + n, sizeof buf - (size_t)n, _("\n<small>Geocéntrica: el sitio va en Preferencias</small>"));
    }
    gtk_label_set_markup(GTK_LABEL(a->eph_label), buf);
}

static void refresh_tonight(App *a)
{
    a->filling++;
    gtk_list_store_clear(a->tonight);
    int idx[80];
    int n = moonmap_terminator_list(&a->moon, &a->fs, a->st.tonight_min_km, a->st.tonight_max_alt, idx, 80);
    for (int i = 0; i < n; i++) {
        const SlFeature *f = &a->fs.f[idx[i]];
        char s[256];
        snprintf(s, sizeof s, "%s  <small>%.0f km · Sol %.1f°</small>", f->name, f->diam,
                 sl_sun_alt_at(&a->moon, f->lon, f->lat));
        GtkTreeIter it;
        gtk_list_store_append(a->tonight, &it);
        gtk_list_store_set(a->tonight, &it, LS_TEXT, s, LS_INDEX, idx[i], -1);
    }
    char t[160];
    snprintf(t, sizeof t, a->moon.waxing ? _("Amanecer lunar: %d formaciones con sombras largas")
                                         : _("Atardecer lunar: %d formaciones con sombras largas"), n);
    gtk_label_set_text(GTK_LABEL(a->tonight_label), t);
    a->filling--;
}

/* ---------- formación elegida ---------- */

static void feature_info(App *a, int k)
{
    if (k < 0 || k >= a->fs.n) return;
    const SlFeature *f = &a->fs.f[k];
    const SlMoon *m = &a->moon;
    double xi, eta;
    double z = sl_sel_to_disk(m, f->lon, f->lat, &xi, &eta);
    double alt = sl_sun_alt_at(m, f->lon, f->lat);
    double cr = fmod(360.0 - f->lon + 720.0, 360.0), cs = fmod(180.0 - f->lon + 720.0, 360.0);
    char rise[40], set[40], s[1024];
    sl_fmt_iso(sl_next_colong(m->jd, cr), rise, sizeof rise, ' ');
    sl_fmt_iso(sl_next_colong(m->jd, cs), set, sizeof set, ' ');
    char *name = g_markup_escape_text(f->name, -1), *alias = g_markup_escape_text(f->alias, -1);
    char diam[40] = "", sun[80];
    if (f->diam > 0) snprintf(diam, sizeof diam, _(", %.1f km"), f->diam);
    if (z < 0) snprintf(sun, sizeof sun, "%s", _("del otro lado ahora"));
    else if (alt < 0) snprintf(sun, sizeof sun, "%s", _("de noche"));
    else snprintf(sun, sizeof sun, _("Sol a %.1f°"), alt);
    snprintf(s, sizeof s, _("<b>%s</b>%s%s%s — %s%s · lat %+.2f° lon %+.2f° · %s · amanecer %s UT (col. %.1f°) · "
                            "atardecer %s UT (col. %.1f°)"),
             name, alias[0] ? " (" : "", alias, alias[0] ? ")" : "", sl_ftype_name(f->type), diam, f->lat, f->lon, sun,
             rise, cr, set, cs);
    g_free(name);
    g_free(alias);
    info(a, s);
}

static void select_feature(App *a, int k, int center)
{
    a->selected = k;
    a->mo.selected = k;
    if (k >= 0) {
        feature_info(a, k);
        if (center) {
            double xi, eta;
            if (sl_sel_to_disk(&a->moon, a->fs.f[k].lon, a->fs.f[k].lat, &xi, &eta) > -0.2) {
                a->mo.pan_xi = xi;
                a->mo.pan_eta = eta;
                if (a->mo.zoom < 2.5) {
                    double r = a->fs.f[k].diam / 2 / KM_PER_DEG;
                    a->mo.zoom = fmax(2.5, fmin(10, 8.0 / fmax(r, 1)));
                }
            }
            if (a->view != VIEW_MAP) set_view(a, VIEW_MAP);
        }
    }
    gtk_widget_queue_draw(a->area);
}

/* ---------- panel derecho ---------- */

static const char *PLACE_NAME[] = { N_("sin ubicar"), N_("por el limbo"), N_("por formaciones"), N_("a mano") };

static void refresh_image_side(App *a)
{
    char s[1024];
    if (!a->obs) {
        gtk_label_set_markup(GTK_LABEL(a->obs_label), _("<i>Sin observación abierta.\nN crea una nueva.</i>"));
        gtk_label_set_text(GTK_LABEL(a->place_label), "");
        gtk_list_store_clear(a->ties);
        return;
    }
    SlObs *o = a->obs;
    char d[40];
    sl_fmt_iso(o->jd, d, sizeof d, ' ');
    static const char *SEE[] = { "—", "I", "II", "III", "IV", "V" };
    char *ins = g_markup_escape_text(o->instr.name[0] ? o->instr.name : o->instrument, -1);
    char *tg = g_markup_escape_text(o->target, -1);
    snprintf(s, sizeof s, _("<b>%s UT</b>%s%s\n%s\nSeeing %s · transparencia %d%s"), d, tg[0] ? "\n" : "", tg, ins,
             SEE[o->seeing >= 0 && o->seeing <= 5 ? o->seeing : 0], o->transparency, o->sealed ? _("\n<b>Sellada</b>") : "");
    g_free(ins);
    g_free(tg);
    gtk_label_set_markup(GTK_LABEL(a->obs_label), s);
    SlImage *im = cur_image(a);
    a->filling++;
    gtk_list_store_clear(a->ties);
    if (!im) {
        gtk_label_set_text(GTK_LABEL(a->place_label), o->nimages ? _("Elegí una imagen.") : _("Sin imágenes: I importa."));
    } else {
        int n = snprintf(s, sizeof s, _("%s %d de %d: %s\nUbicada %s"), im->kind == SL_KIND_DRAWING ? _("Dibujo") : _("Imagen"),
                         a->cur + 1, o->nimages, base_name(im->path), _(PLACE_NAME[im->placement]));
        if (im->place.ok && n > 0 && (size_t)n < sizeof s)
            snprintf(s + n, sizeof s - (size_t)n, _("\nRadio %.0f px · giro %.1f°%s\nResiduo %.1f px"),
                     sl_place_radius_px(&im->place), sl_place_angle(&im->place),
                     im->place.mirror ? _(" · espejada") : "", im->place.rms_px);
        gtk_label_set_text(GTK_LABEL(a->place_label), s);
        for (int i = 0; i < im->nties; i++) {
            char t[200];
            snprintf(t, sizeof t, "%s  <small>(%.0f, %.0f)</small>", im->ties[i].feature, im->ties[i].x + 1, im->ties[i].y + 1);
            GtkTreeIter it;
            gtk_list_store_append(a->ties, &it);
            gtk_list_store_set(a->ties, &it, LS_TEXT, t, LS_INDEX, i, -1);
        }
    }
    a->filling--;
}

static void refresh_side(App *a)
{
    update_moon(a);
    refresh_ephem(a);
    refresh_tonight(a);
    refresh_image_side(a);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(a->follow_check), a->follow);
    gtk_widget_set_sensitive(a->follow_check, a->obs != NULL);
    if (a->view == VIEW_MAP) { gtk_widget_show(a->map_box); gtk_widget_hide(a->img_box); }
    else { gtk_widget_hide(a->map_box); gtk_widget_show(a->img_box); }
    update_mode(a);
}

void app_changed(App *a)
{
    if (!a->obs) return;
    char err[256];
    if (sl_save(a->obs, &a->fs, err, sizeof err) != 0) sl_message(a, GTK_MESSAGE_ERROR, _("No se pudo guardar: %s"), err);
    refresh_side(a);
    gtk_widget_queue_draw(a->area);
}

void app_settings_changed(App *a)
{
    a->mo.south_up = a->st.south_up;
    a->mo.mirror = a->st.mirror;
    sync_toggles(a);
    refresh_side(a);
    gtk_widget_queue_draw(a->area);
}

/* ---------- fichas ---------- */

typedef struct {
    char *dir, *key, *text;
    double sort;
    GdkPixbuf *pix;
} CardRow;

static int cmp_card(const void *x, const void *y)
{
    const CardRow *p = x, *q = y;
    int c = strcmp(q->key, p->key);
    if (c) return c;
    return p->sort < q->sort ? 1 : p->sort > q->sort ? -1 : 0;
}

void app_refresh_cards(App *a)
{
    a->filling++;
    gtk_tree_store_clear(a->cards);
    int n;
    char **v = sl_obs_list(sl_data_dir(), &n);
    CardRow *rows = calloc((size_t)(n ? n : 1), sizeof *rows);
    int nr = 0;
    for (int i = 0; i < n && rows; i++) {
        char err[256];
        SlObs *o = sl_obs_load(v[i], err, sizeof err);
        if (!o) continue;
        CardRow *r = &rows[nr++];
        int y, mo, d, h, mi;
        double s;
        sl_cal(o->jd + 0.5 / 86400.0, &y, &mo, &d, &h, &mi, &s);
        SlMoon m;
        sl_obs_moon(o, NULL, &m);
        if (a->st.group_by == 1) r->key = g_strdup(o->instr.name[0] ? o->instr.name : o->instrument);
        else if (a->st.group_by == 2) {
            int b = (int)(m.colong / 30) * 30;
            r->key = g_strdup_printf(_("colongitud %03d°–%03d°"), b, b + 30);
        } else r->key = g_strdup_printf("%04d-%02d", y, mo);
        r->sort = o->jd;
        char *tg = g_markup_escape_text(o->target[0] ? o->target : _("(sin zona)"), -1);
        char *mon = g_utf8_substring(_(MONTHS[mo - 1]), 0, 3);   /* tres letras, no tres bytes */
        r->text = g_strdup_printf(_("<b>%02d %s %04d %02d:%02d</b>\n%s\ncol. %.1f° · %d imág.%s"), d, mon,
                                  y, h, mi, tg, m.colong, o->nimages, o->sealed ? _(" · sellada") : "");
        g_free(mon);
        g_free(tg);
        r->dir = g_strdup(v[i]);
        char tp[1200];
        sl_obs_thumb_path(o, tp, sizeof tp);
        r->pix = gdk_pixbuf_new_from_file_at_size(tp, 48, 48, NULL);
        sl_obs_free(o);
    }
    sl_strv_free(v, n);
    if (nr) qsort(rows, (size_t)nr, sizeof *rows, cmp_card);
    GtkTreeIter parent, it, sel;
    int have_sel = 0;
    const char *last = NULL;
    for (int i = 0; i < nr; i++) {
        if (!last || strcmp(last, rows[i].key)) {
            char title[160];
            if (a->st.group_by == 0) {
                int y = 0, mo = 1;
                sscanf(rows[i].key, "%d-%d", &y, &mo);
                snprintf(title, sizeof title, "<b>%s %d</b>", _(MONTHS[(mo - 1) % 12]), y);
            } else {
                char *e = g_markup_escape_text(rows[i].key, -1);
                snprintf(title, sizeof title, "<b>%s</b>", e);
                g_free(e);
            }
            gtk_tree_store_append(a->cards, &parent, NULL);
            gtk_tree_store_set(a->cards, &parent, CARD_TEXT, title, CARD_DIR, "", -1);
            last = rows[i].key;
        }
        gtk_tree_store_append(a->cards, &it, &parent);
        gtk_tree_store_set(a->cards, &it, CARD_PIX, rows[i].pix, CARD_TEXT, rows[i].text, CARD_DIR, rows[i].dir, -1);
        if (a->obs && !strcmp(a->obs->dir, rows[i].dir)) { sel = it; have_sel = 1; }
    }
    gtk_tree_view_expand_all(GTK_TREE_VIEW(a->cards_view));
    if (have_sel) {
        GtkTreePath *p = gtk_tree_model_get_path(GTK_TREE_MODEL(a->cards), &sel);
        gtk_tree_selection_select_path(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->cards_view)), p);
        gtk_tree_view_scroll_to_cell(GTK_TREE_VIEW(a->cards_view), p, NULL, FALSE, 0, 0);
        gtk_tree_path_free(p);
    }
    for (int i = 0; i < nr; i++) {
        g_free(rows[i].dir);
        g_free(rows[i].key);
        g_free(rows[i].text);
        if (rows[i].pix) g_object_unref(rows[i].pix);
    }
    free(rows);
    a->filling--;
}

static void on_card(GtkTreeSelection *s, App *a)
{
    if (a->filling) return;
    GtkTreeModel *m;
    GtkTreeIter it;
    if (!gtk_tree_selection_get_selected(s, &m, &it)) return;
    char *dir = NULL;
    gtk_tree_model_get(m, &it, CARD_DIR, &dir, -1);
    if (dir && dir[0] && (!a->obs || strcmp(a->obs->dir, dir))) app_open_obs(a, dir);
    g_free(dir);
}

static void on_group_by(GtkComboBox *c, App *a)
{
    a->st.group_by = gtk_combo_box_get_active(c);
    settings_save(&a->st);
    app_refresh_cards(a);
}

void app_open_obs(App *a, const char *dir)
{
    char err[256];
    SlObs *o = sl_obs_load(dir, err, sizeof err);
    if (!o) { sl_message(a, GTK_MESSAGE_ERROR, "%s", err); return; }
    sl_obs_free(a->obs);
    a->obs = o;
    if (a->img) { pm_image_free(a->img); a->img = NULL; }
    a->cur = -1;
    a->marking = 0;
    a->follow = 1;
    refresh_images(a);
    if (o->nimages) set_image(a, 0);
    else {
        refresh_side(a);
        gtk_widget_queue_draw(a->area);
    }
    status(a, _("Observación %s"), o->id);
}

/* ---------- imágenes ---------- */

static void refresh_images(App *a)
{
    a->filling++;
    gtk_list_store_clear(a->images);
    for (int i = 0; a->obs && i < a->obs->nimages; i++) {
        const SlImage *im = &a->obs->images[i];
        GdkPixbuf *pb = sl_img_thumb_cached(a->obs->dir, im->path, 64);
        char s[512];
        char *nm = g_markup_escape_text(base_name(im->path), -1);
        snprintf(s, sizeof s, "<b>%d</b> %s\n<small>%s · %s</small>", i + 1, nm,
                 im->kind == SL_KIND_DRAWING ? _("dibujo") : _("imagen"), _(PLACE_NAME[im->placement]));
        g_free(nm);
        GtkTreeIter it;
        gtk_list_store_append(a->images, &it);
        gtk_list_store_set(a->images, &it, IM_PIX, pb, IM_TEXT, s, IM_INDEX, i, -1);
        if (pb) g_object_unref(pb);
        if (i == a->cur) {
            GtkTreePath *p = gtk_tree_model_get_path(GTK_TREE_MODEL(a->images), &it);
            gtk_tree_selection_select_path(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->images_view)), p);
            gtk_tree_path_free(p);
        }
    }
    a->filling--;
}

static void build_lut(App *a)
{
    if (!a->img) return;
    static const PmPreset map[] = { PM_PRESET_MOON, PM_PRESET_PLANET, PM_PRESET_MINMAX, PM_PRESET_BRIGHT };
    PmDisplay d;
    pm_display_default(&d);
    double b, w;
    if (pm_preset_range(a->img, map[a->preset & 3], &b, &w) == 0 && w > b) { d.black = b; d.white = w; }
    pm_lut_build(&a->lut, &d, a->img);
}

static void set_image(App *a, int idx)
{
    if (!a->obs || idx < 0 || idx >= a->obs->nimages) return;
    if (a->img) { pm_image_free(a->img); a->img = NULL; }
    a->cur = idx;
    SlImgInfo inf;
    char err[256];
    status(a, _("Leyendo %s…"), base_name(a->obs->images[idx].path));
    pump();
    if (sl_img_load(a->obs->images[idx].path, &a->img, &inf, err, sizeof err) != 0)
        status(a, _("No se pudo leer %s: %s"), a->obs->images[idx].path, err);
    else
        status(a, _("Imagen %d de %d: %s (%d×%d)"), idx + 1, a->obs->nimages, base_name(a->obs->images[idx].path), inf.w, inf.h);
    build_lut(a);
    a->ifit = 1;
    refresh_images(a);
    set_view(a, VIEW_IMAGE);
}

static void on_image_row(GtkTreeSelection *s, App *a)
{
    if (a->filling) return;
    GtkTreeModel *m;
    GtkTreeIter it;
    if (!gtk_tree_selection_get_selected(s, &m, &it)) return;
    int i;
    gtk_tree_model_get(m, &it, IM_INDEX, &i, -1);
    if (i != a->cur || a->view != VIEW_IMAGE) set_image(a, i);
}

static void import_files(App *a, SlImageKind kind)
{
    if (!a->obs && !sl_new_obs_dialog(a)) return;
    if (!editable(a)) { status(a, _("La observación está sellada.")); return; }
    GtkWidget *dlg = gtk_file_chooser_dialog_new(kind == SL_KIND_DRAWING ? _("Importar dibujos") : _("Importar imágenes"),
                                                 GTK_WINDOW(a->win), GTK_FILE_CHOOSER_ACTION_OPEN, GTK_STOCK_CANCEL,
                                                 GTK_RESPONSE_CANCEL, GTK_STOCK_OPEN, GTK_RESPONSE_ACCEPT, NULL);
    gtk_file_chooser_set_select_multiple(GTK_FILE_CHOOSER(dlg), TRUE);
    GtkFileFilter *f = gtk_file_filter_new();
    gtk_file_filter_set_name(f, _("Imágenes (FITS, PNG, JPG, TIFF, BMP)"));
    const char *pats[] = { "*.fit", "*.fits", "*.fts", "*.FIT", "*.FITS", "*.png", "*.PNG", "*.jpg", "*.jpeg", "*.JPG",
                           "*.tif", "*.tiff", "*.TIF", "*.bmp", "*.BMP", NULL };
    for (int i = 0; pats[i]; i++) gtk_file_filter_add_pattern(f, pats[i]);
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dlg), f);
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        GSList *l = gtk_file_chooser_get_filenames(GTK_FILE_CHOOSER(dlg));
        gtk_widget_destroy(dlg);
        dlg = NULL;
        int first = -1, bad = 0;
        GString *errs = g_string_new("");
        for (GSList *p = l; p; p = p->next) {
            char msg[1024];
            status(a, _("Importando %s…"), base_name(p->data));
            pump();
            int k = sl_import(a->obs, p->data, kind, &a->fs, msg, sizeof msg);
            if (k < 0) { bad++; g_string_append_printf(errs, "%s\n", msg); }
            else if (first < 0) first = k;
            status(a, "%s", msg);
            g_free(p->data);
        }
        g_slist_free(l);
        app_changed(a);
        app_refresh_cards(a);
        if (first >= 0) set_image(a, first);
        else refresh_images(a);
        if (bad) sl_message(a, GTK_MESSAGE_WARNING, _("No se importaron %d archivos:\n\n%s"), bad, errs->str);
        g_string_free(errs, TRUE);
    }
    if (dlg) gtk_widget_destroy(dlg);
}

static void find_limb(App *a, int fixed)
{
    SlImage *im = cur_image(a);
    if (!im || !a->img) return;
    if (!editable(a)) { status(a, _("La observación está sellada.")); return; }
    double r = fixed ? sl_obs_radius_px(a->obs, im) : 0;
    if (fixed && r <= 0) status(a, _("La escala del instrumento no se conoce: se busca con radio libre."));
    char msg[768];
    status(a, _("Buscando el limbo…"));
    pump();
    sl_find_limb(a->obs, a->cur, a->img, r, &a->fs, msg, sizeof msg);
    status(a, "%s", msg);
    app_changed(a);
    refresh_images(a);
}

static void clear_ties(App *a)
{
    SlImage *im = cur_image(a);
    if (!im || !editable(a)) return;
    im->nties = 0;
    char msg[256];
    sl_image_locate(a->obs, im, &a->fs, 0, msg, sizeof msg);
    status(a, "%s", msg);
    app_changed(a);
    refresh_images(a);
}

/* ---------- vista de la imagen ---------- */

/* Lado a lado: la imagen a la izquierda y la Luna calculada a la derecha, con la misma vista. */
static int split_view(App *a)
{
    SlImage *im = cur_image(a);
    return a->compare == 2 && a->img && im && im->place.ok;
}

static PmView img_view(App *a, int W, int H)
{
    PmView v = { 0 };
    v.flip_y = 1;
    v.night = a->st.night;
    if (!a->img) { v.zoom = 1; return v; }
    if (split_view(a)) W /= 2;   /* lado a lado: la imagen ocupa la mitad izquierda */
    if (a->ifit) {
        a->iz = fmin((double)W / a->img->w, (double)H / a->img->h);
        a->ix0 = (a->img->w - W / a->iz) / 2;
        a->iy0 = (a->img->h - H / a->iz) / 2;
    }
    v.zoom = a->iz;
    v.x0 = a->ix0;
    v.y0 = a->iy0;
    return v;
}

static void mem_to_screen(App *a, const PmView *v, double x, double y, double *sx, double *sy)
{
    *sx = (x + 0.5 - v->x0) * v->zoom;
    *sy = (a->img->h - (y + 0.5) - v->y0) * v->zoom;
}

static void screen_to_mem(App *a, const PmView *v, double sx, double sy, double *x, double *y)
{
    *x = v->x0 + sx / v->zoom - 0.5;
    *y = a->img->h - v->y0 - sy / v->zoom - 0.5;
}

static int disk_to_screen(App *a, const PmView *v, const SlImage *im, double xi, double eta, double *sx, double *sy)
{
    double x, y;
    sl_place_disk_to_img(&im->place, xi, eta, &x, &y);
    mem_to_screen(a, v, x, y, sx, sy);
    return 1;
}

/* Polilínea de un círculo menor (centro en el globo, radio ang) sobre la imagen. */
static void img_circle(App *a, cairo_t *cr, const PmView *v, const SlImage *im, const SlMoon *m, const float c[3],
                       double ang, int n)
{
    double e1[3], e2[3], cc[3] = { c[0], c[1], c[2] };
    double ax[3] = { fabs(cc[0]) < 0.9 ? 1 : 0, fabs(cc[0]) < 0.9 ? 0 : 1, 0 };
    e1[0] = ax[1] * cc[2] - ax[2] * cc[1];
    e1[1] = ax[2] * cc[0] - ax[0] * cc[2];
    e1[2] = ax[0] * cc[1] - ax[1] * cc[0];
    double l = sqrt(e1[0] * e1[0] + e1[1] * e1[1] + e1[2] * e1[2]);
    for (int i = 0; i < 3; i++) e1[i] /= l;
    e2[0] = cc[1] * e1[2] - cc[2] * e1[1];
    e2[1] = cc[2] * e1[0] - cc[0] * e1[2];
    e2[2] = cc[0] * e1[1] - cc[1] * e1[0];
    double ca = cos(ang * D2R), sa = sin(ang * D2R);
    int pen = 0;
    for (int k = 0; k < n; k++) {
        double t = 2 * M_PI * k / (n - 1), p[3], q[3];
        for (int i = 0; i < 3; i++) p[i] = cc[i] * ca + (e1[i] * cos(t) + e2[i] * sin(t)) * sa;
        for (int i = 0; i < 3; i++) q[i] = m->rot[i][0] * p[0] + m->rot[i][1] * p[1] + m->rot[i][2] * p[2];
        if (q[2] < 0) { pen = 0; continue; }
        double sx, sy;
        disk_to_screen(a, v, im, q[0], q[1], &sx, &sy);
        if (pen) cairo_line_to(cr, sx, sy); else cairo_move_to(cr, sx, sy);
        pen = 1;
    }
}

typedef struct { double x0, y0, x1, y1; } Box;

typedef struct {
    App *a;
    PmView v;
    const SlPlace *pl;
} FieldGeom;

static void field_to_disk(void *ud, double x, double y, double *xi, double *eta)
{
    FieldGeom *g = ud;
    double ix, iy;
    screen_to_mem(g->a, &g->v, x, y, &ix, &iy);
    sl_place_img_to_disk(g->pl, ix, iy, xi, eta);
}

/* La Luna calculada para la hora de la imagen, con la misma geometría: encima (con su opacidad) o en la mitad
 * derecha. Se guarda mientras no cambie la vista; al arrastrar se muestra la anterior. */
static void draw_compare(App *a, cairo_t *cr, const PmView *v, const SlImage *im, int W, int H)
{
    SlMoon m;
    sl_obs_moon(a->obs, im, &m);
    int split = a->compare == 2, fw = split ? W / 2 : W;
    double key[12] = { a->cur, v->zoom, v->x0, v->y0, fw, H, a->compare, a->st.night, m.jd,
                       moonmap_relief_gen(), !a->st.realistic, im->place.a + im->place.b * 7 + im->place.tx * 13 };
    if (!a->cmp_surf || (memcmp(key, a->cmp_key, sizeof key) && !a->dragging)) {
        if (a->cmp_surf) cairo_surface_destroy(a->cmp_surf);
        MapOpts o = a->mo;
        o.night = a->st.night;
        o.schematic = !a->st.realistic;
        o.print = 0;
        FieldGeom g = { a, *v, &im->place };
        a->cmp_surf = moonmap_render_field(fw, H, &m, &a->fs, &o, sl_place_radius_px(&im->place) * v->zoom,
                                           field_to_disk, &g);
        memcpy(a->cmp_key, key, sizeof key);
        relieve_after_draw(a);
    }
    cairo_save(cr);
    if (split) {
        int night = a->st.night;
        cairo_rectangle(cr, fw, 0, W - fw, H);
        cairo_clip(cr);
        cairo_set_source_rgb(cr, night ? 0.04 : 0.12, night ? 0 : 0.12, night ? 0 : 0.13);
        cairo_paint(cr);
        cairo_set_source_surface(cr, a->cmp_surf, fw, 0);
        cairo_paint(cr);
        cairo_reset_clip(cr);
        cairo_set_source_rgba(cr, night ? 0.6 : 0.75, night ? 0 : 0.75, night ? 0 : 0.75, 0.8);
        cairo_set_line_width(cr, 1);
        cairo_move_to(cr, fw + 0.5, 0);
        cairo_line_to(cr, fw + 0.5, H);
        cairo_stroke(cr);
    } else {
        cairo_set_source_surface(cr, a->cmp_surf, 0, 0);
        cairo_paint_with_alpha(cr, a->compare_alpha);
    }
    cairo_restore(cr);
}

static void draw_image(App *a, cairo_t *cr, int W, int H)
{
    int night = a->st.night;
    cairo_set_source_rgb(cr, night ? 0.04 : 0.12, night ? 0 : 0.12, night ? 0 : 0.13);
    cairo_paint(cr);
    SlImage *im = cur_image(a);
    if (!a->img || !im) {
        cairo_set_source_rgb(cr, night ? 0.6 : 0.75, night ? 0 : 0.75, night ? 0 : 0.75);
        cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr, 13);
        cairo_move_to(cr, 20, 30);
        cairo_show_text(cr, !a->obs ? _("N crea una observación nueva; 1 vuelve al mapa")
                            : a->obs->nimages ? _("No se pudo leer la imagen")
                                              : _("Sin imágenes: I importa imágenes, D dibujos"));
        return;
    }
    PmView v = img_view(a, W, H);
    GdkPixbuf *pb = gdk_pixbuf_new(GDK_COLORSPACE_RGB, FALSE, 8, W, H);
    pm_render_rgb(a->img, &a->lut, &v, gdk_pixbuf_get_pixels(pb), W, H, gdk_pixbuf_get_rowstride(pb),
                  night ? 0x0a0000 : 0x1e1e21);
    gdk_cairo_set_source_pixbuf(cr, pb, 0, 0);
    cairo_paint(cr);
    g_object_unref(pb);
    if (a->compare && im->place.ok) draw_compare(a, cr, &v, im, W, H);

    double gr = night ? 1.0 : 0.85, gg = night ? 0.25 : 0.69, gb = night ? 0.1 : 0.33;
    /* Limbo ajustado. */
    if (im->limb_r > 0) {
        double sx, sy;
        mem_to_screen(a, &v, im->limb_cx, im->limb_cy, &sx, &sy);
        double dash[] = { 6, 4 };
        cairo_set_dash(cr, dash, 2, 0);
        cairo_set_line_width(cr, 1);
        cairo_set_source_rgba(cr, night ? 0.9 : 0.3, night ? 0.1 : 0.85, night ? 0 : 1.0, 0.8);
        cairo_arc(cr, sx, sy, im->limb_r * v.zoom, 0, 2 * M_PI);
        cairo_stroke(cr);
        cairo_set_dash(cr, NULL, 0, 0);
    }
    /* Lo que se dibuja encima, solo dentro de la imagen. */
    double ex0, ey0, ex1, ey1;
    mem_to_screen(a, &v, -0.5, a->img->h - 0.5, &ex0, &ey0);
    mem_to_screen(a, &v, a->img->w - 0.5, -0.5, &ex1, &ey1);
    cairo_save(cr);
    cairo_rectangle(cr, ex0, ey0, ex1 - ex0, ey1 - ey0);
    cairo_clip(cr);
    if (im->place.ok) {
        SlMoon m;
        sl_obs_moon(a->obs, im, &m);
        double rimg = sl_place_radius_px(&im->place), s = rimg * v.zoom;   /* píxeles de pantalla por radio lunar */
        /* Grilla y terminador. */
        if (a->mo.grid) {
            cairo_set_source_rgba(cr, gr, gg, gb, 0.35);
            cairo_set_line_width(cr, 0.7);
            for (int lon = -180; lon < 180; lon += 10) {
                int pen = 0;
                for (int lat = -90; lat <= 90; lat += 2) {
                    double xi, eta;
                    if (sl_sel_to_disk(&m, lon, lat, &xi, &eta) < 0) { pen = 0; continue; }
                    double sx, sy;
                    disk_to_screen(a, &v, im, xi, eta, &sx, &sy);
                    if (pen) cairo_line_to(cr, sx, sy); else cairo_move_to(cr, sx, sy);
                    pen = 1;
                }
                cairo_stroke(cr);
            }
            for (int lat = -80; lat <= 80; lat += 10) {
                int pen = 0;
                for (int lon = -180; lon <= 180; lon += 2) {
                    double xi, eta;
                    if (sl_sel_to_disk(&m, lon, lat, &xi, &eta) < 0) { pen = 0; continue; }
                    double sx, sy;
                    disk_to_screen(a, &v, im, xi, eta, &sx, &sy);
                    if (pen) cairo_line_to(cr, sx, sy); else cairo_move_to(cr, sx, sy);
                    pen = 1;
                }
                cairo_stroke(cr);
            }
        }
        if (a->mo.terminator) {
            float su[3] = { (float)(cos(m.sun_b * D2R) * cos(m.sun_l * D2R)), (float)(cos(m.sun_b * D2R) * sin(m.sun_l * D2R)),
                            (float)sin(m.sun_b * D2R) };
            double dash[] = { 4, 3 };
            cairo_set_dash(cr, dash, 2, 0);
            cairo_set_source_rgba(cr, gr, gg, gb, 0.6);
            cairo_set_line_width(cr, 1);
            img_circle(a, cr, &v, im, &m, su, 90, 181);
            cairo_stroke(cr);
            cairo_set_dash(cr, NULL, 0, 0);
        }
        /* Nombres y contornos. */
        PangoLayout *lay = pango_cairo_create_layout(cr);
        int maxb = 600, nb = 0;
        Box *boxes = malloc((size_t)maxb * sizeof *boxes);
        for (int pass = 0; pass < 3 && boxes; pass++)
            for (int i = 0; i < a->fs.n; i++) {
                const SlFeature *f = &a->fs.f[i];
                int dark = sl_ftype_is_dark(f->type);
                if ((pass == 0) != dark && !(pass == 1 && f->type == SL_FT_CRATER) && !(pass == 2 && f->type != SL_FT_CRATER && !dark))
                    continue;
                if (pass == 1 && f->type != SL_FT_CRATER) continue;
                double xi, eta;
                double z = sl_sel_to_disk(&m, f->lon, f->lat, &xi, &eta);
                if (z < 0.02) continue;
                double sx, sy;
                disk_to_screen(a, &v, im, xi, eta, &sx, &sy);
                double ang = f->diam / 2 / KM_PER_DEG, rpx = s * sin(fmin(ang, 90) * D2R);
                if (sx + rpx < 0 || sx - rpx > W || sy + rpx < 0 || sy - rpx > H) continue;
                if (a->mo.craters && (f->type == SL_FT_CRATER || (f->type == SL_FT_SATELLITE && rpx > 10)) && rpx > 5) {
                    cairo_set_source_rgba(cr, gr, gg, gb, i == a->selected ? 0.95 : 0.45);
                    cairo_set_line_width(cr, i == a->selected ? 2 : 0.8);
                    img_circle(a, cr, &v, im, &m, f->v, ang, 37);
                    cairo_stroke(cr);
                }
                if (!a->mo.names) continue;
                int tied = 0;
                for (int t = 0; t < im->nties; t++) if (!strcmp(im->ties[t].feature, f->name)) tied = 1;
                if (tied) continue;
                double need = dark ? 30 : f->type == SL_FT_CRATER ? 9 : f->type == SL_FT_SATELLITE ? 18 : 30;
                if (2 * rpx * sqrt(z) < need && i != a->selected) continue;
                const char *txt = f->name;
                if (f->type == SL_FT_SATELLITE && f->parent >= 0) { const char *sp = strrchr(f->name, ' '); txt = sp ? sp + 1 : txt; }
                PangoFontDescription *fd = pango_font_description_from_string(dark ? "Marcellus SC, Serif" : "Sans");
                pango_font_description_set_absolute_size(fd, (dark ? 15 : 11.5) * PANGO_SCALE);
                pango_layout_set_font_description(lay, fd);
                pango_font_description_free(fd);
                pango_layout_set_text(lay, txt, -1);
                int tw, th;
                pango_layout_get_pixel_size(lay, &tw, &th);
                double tx = dark || rpx > tw * 0.6 ? sx - tw / 2.0 : sx + rpx + 3, ty = sy - th / 2.0;
                Box b = { tx - 1, ty, tx + tw + 1, ty + th };
                int ok = nb < maxb;
                for (int k = 0; k < nb && ok; k++)
                    if (b.x0 < boxes[k].x1 && b.x1 > boxes[k].x0 && b.y0 < boxes[k].y1 && b.y1 > boxes[k].y0) ok = 0;
                if (!ok) continue;
                boxes[nb++] = b;
                cairo_move_to(cr, tx, ty);
                pango_cairo_layout_path(cr, lay);
                cairo_set_source_rgba(cr, 0, 0, 0, 0.7);
                cairo_set_line_width(cr, 2.6);
                cairo_stroke(cr);
                cairo_move_to(cr, tx, ty);
                if (night) cairo_set_source_rgb(cr, 0.95, 0.15, 0.05);
                else if (i == a->selected) cairo_set_source_rgb(cr, gr, gg, gb);
                else cairo_set_source_rgb(cr, 0.95, 0.93, 0.85);
                pango_cairo_show_layout(cr, lay);
            }
        free(boxes);
        g_object_unref(lay);
    }
    /* Formaciones marcadas: la cruz donde se marcó y una línea hasta donde la pone la solución. */
    SlMoon m;
    sl_obs_moon(a->obs, im, &m);
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 12);
    for (int i = 0; i < im->nties; i++) {
        double sx, sy;
        mem_to_screen(a, &v, im->ties[i].x, im->ties[i].y, &sx, &sy);
        cairo_set_source_rgb(cr, night ? 1 : 0.2, night ? 0.2 : 1.0, night ? 0 : 0.4);
        cairo_set_line_width(cr, 1.5);
        cairo_move_to(cr, sx - 9, sy); cairo_line_to(cr, sx - 3, sy);
        cairo_move_to(cr, sx + 3, sy); cairo_line_to(cr, sx + 9, sy);
        cairo_move_to(cr, sx, sy - 9); cairo_line_to(cr, sx, sy - 3);
        cairo_move_to(cr, sx, sy + 3); cairo_line_to(cr, sx, sy + 9);
        cairo_stroke(cr);
        cairo_move_to(cr, sx + 11, sy - 6);
        cairo_show_text(cr, im->ties[i].feature);
        int k = sl_features_find(&a->fs, im->ties[i].feature);
        if (im->place.ok && k >= 0) {
            double xi, eta, px, py;
            sl_sel_to_disk(&m, a->fs.f[k].lon, a->fs.f[k].lat, &xi, &eta);
            disk_to_screen(a, &v, im, xi, eta, &px, &py);
            cairo_set_source_rgba(cr, gr, gg, gb, 0.9);
            cairo_move_to(cr, sx, sy);
            cairo_line_to(cr, px, py);
            cairo_stroke(cr);
        }
    }
    cairo_restore(cr);
}

/* ---------- dibujo ---------- */

static gboolean on_expose(GtkWidget *w, GdkEventExpose *e, App *a)
{
    (void)e;
    cairo_t *cr = gdk_cairo_create(w->window);
    int W = w->allocation.width, H = w->allocation.height;
    if (a->view == VIEW_IMAGE) draw_image(a, cr, W, H);
    else {
        a->mo.night = a->st.night;
        a->mo.grid = a->st.grid;
        a->mo.craters = a->st.craters;
        a->mo.names = a->st.names;
        a->mo.terminator = a->st.terminator;
        a->mo.libration = a->st.libration;
        a->mo.schematic = !a->st.realistic;
        a->mo.cartouche = !a->full;
        moonmap_draw(cr, W, H, &a->moon, &a->fs, &a->mo, &a->mcache);
        if (!a->mo.draft && a->mo.shade && !a->mo.schematic) relieve_after_draw(a);
    }
    cairo_destroy(cr);
    return TRUE;
}

static void set_view(App *a, int view)
{
    a->view = view;
    if (view != VIEW_IMAGE) a->marking = 0;
    GtkAction *ac = gtk_action_group_get_action(a->actions, view == VIEW_MAP ? "ViewMap" : "ViewImage");
    a->filling++;
    gtk_radio_action_set_current_value(GTK_RADIO_ACTION(ac), view);
    a->filling--;
    refresh_side(a);
    gtk_widget_queue_draw(a->area);
}

/* ---------- puntero ---------- */

static void pointer_info(App *a, double sx, double sy)
{
    int W = a->area->allocation.width, H = a->area->allocation.height;
    char s[1024];
    double lon, lat;
    const SlMoon *m = &a->moon;
    SlMoon mi;
    int have = 0, k = -1;
    double scale = 1;   /* píxeles de pantalla por grado selenográfico en el centro */
    if (a->view == VIEW_MAP) {
        double xi, eta;
        moonmap_screen_to_disk(&a->mo, W, H, sx, sy, &xi, &eta);
        have = sl_disk_to_sel(m, xi, eta, &lon, &lat);
        scale = moonmap_scale(&a->mo, W, H) * D2R;
        if (have) k = moonmap_pick(&a->mo, W, H, m, &a->fs, sx, sy);
        if (!have) { info(a, ""); return; }
        int n = snprintf(s, sizeof s, _("lat %+.2f° lon %+.2f° · Sol a %.1f°"), lat, lon, sl_sun_alt_at(m, lon, lat));
        if (k >= 0 && n > 0) {
            char *e = g_markup_escape_text(a->fs.f[k].name, -1);
            snprintf(s + n, sizeof s - (size_t)n, " · <b>%s</b> (%s, %.0f km)", e, sl_ftype_name(a->fs.f[k].type), a->fs.f[k].diam);
            g_free(e);
        }
        info(a, s);
        return;
    }
    SlImage *im = cur_image(a);
    if (!a->img || !im) return;
    PmView v = img_view(a, W, H);
    double x, y;
    screen_to_mem(a, &v, sx, sy, &x, &y);
    int n = snprintf(s, sizeof s, "x %.1f  y %.1f", x + 1, y + 1);
    if (x >= -0.5 && y >= -0.5 && x < a->img->w - 0.5 && y < a->img->h - 0.5 && n > 0)
        n += snprintf(s + n, sizeof s - (size_t)n, _(" · valor %.0f"),
                      pm_image_get(a->img, 0, (int)floor(x + 0.5), (int)floor(y + 0.5)));
    if (im->place.ok) {
        sl_obs_moon(a->obs, im, &mi);
        double xi, eta;
        sl_place_img_to_disk(&im->place, x, y, &xi, &eta);
        if (sl_disk_to_sel(&mi, xi, eta, &lon, &lat)) {
            scale = sl_place_radius_px(&im->place) * v.zoom * D2R;
            k = sl_features_at(&a->fs, lon, lat, 5.0 / fmax(scale, 1e-6), 8.0 / fmax(scale, 1e-6) * KM_PER_DEG);
            if (n > 0 && (size_t)n < sizeof s)
                n += snprintf(s + n, sizeof s - (size_t)n, _(" · lat %+.2f° lon %+.2f° · Sol a %.1f°"), lat, lon,
                              sl_sun_alt_at(&mi, lon, lat));
            if (k >= 0 && n > 0 && (size_t)n < sizeof s) {
                char *e = g_markup_escape_text(a->fs.f[k].name, -1);
                snprintf(s + n, sizeof s - (size_t)n, " · <b>%s</b> (%.0f km)", e, a->fs.f[k].diam);
                g_free(e);
            }
        } else if (n > 0 && (size_t)n < sizeof s) snprintf(s + n, sizeof s - (size_t)n, _(" · fuera del disco"));
    }
    info(a, s);
}

/* Mientras se acerca o se mueve con las teclas: vista previa gruesa al instante y la completa
 * cuando se queda quieto un momento (en una PC vieja el redibujo completo tarda). */
static gboolean refine_cb(gpointer p)
{
    App *a = p;
    a->refine_id = 0;
    a->mo.draft = 0;
    gtk_widget_queue_draw(a->area);
    return FALSE;
}

static void preview(App *a)
{
    if (a->view != VIEW_MAP) return;
    a->mo.draft = 2;
    if (a->refine_id) g_source_remove(a->refine_id);
    a->refine_id = g_timeout_add(220, refine_cb, a);
}

static void zoom_at(App *a, double f, double sx, double sy)
{
    int W = a->area->allocation.width, H = a->area->allocation.height;
    if (a->view == VIEW_MAP) {
        double xi, eta, nx, ny;
        moonmap_screen_to_disk(&a->mo, W, H, sx, sy, &xi, &eta);
        a->mo.zoom = fmax(0.5, fmin(60, a->mo.zoom * f));
        moonmap_screen_to_disk(&a->mo, W, H, sx, sy, &nx, &ny);
        a->mo.pan_xi += xi - nx;
        a->mo.pan_eta += eta - ny;
        if (a->mo.zoom <= 1.0) { a->mo.pan_xi = a->mo.pan_eta = 0; }
        preview(a);
    } else if (a->img) {
        PmView v = img_view(a, W, H);
        double x = v.x0 + sx / v.zoom, y = v.y0 + sy / v.zoom;
        a->iz = fmax(0.02, fmin(32, v.zoom * f));
        a->ix0 = x - sx / a->iz;
        a->iy0 = y - sy / a->iz;
        a->ifit = 0;
    }
    gtk_widget_queue_draw(a->area);
}

static void mark_at(App *a, double sx, double sy)
{
    SlImage *im = cur_image(a);
    if (!im || !a->img || !editable(a)) return;
    if (im->nties >= SL_MAX_TIES) { status(a, _("Ya hay %d formaciones marcadas en esta imagen."), SL_MAX_TIES); return; }
    int W = a->area->allocation.width, H = a->area->allocation.height;
    PmView v = img_view(a, W, H);
    double x, y;
    screen_to_mem(a, &v, sx, sy, &x, &y);
    /* Si ya está ubicada, se sugieren las formaciones cercanas al clic. */
    int sug[40], ns = 0;
    if (im->place.ok) {
        SlMoon m;
        sl_obs_moon(a->obs, im, &m);
        double xi, eta, lon, lat;
        sl_place_img_to_disk(&im->place, x, y, &xi, &eta);
        if (sl_disk_to_sel(&m, xi, eta, &lon, &lat)) {
            double pl[3] = { cos(lat * D2R) * cos(lon * D2R), cos(lat * D2R) * sin(lon * D2R), sin(lat * D2R) };
            double best_d[40];
            for (int i = 0; i < a->fs.n; i++) {
                const SlFeature *f = &a->fs.f[i];
                if (f->diam < 2) continue;
                double d = acos(fmax(-1, fmin(1, pl[0] * f->v[0] + pl[1] * f->v[1] + pl[2] * f->v[2]))) * R2D;
                d = fmax(0, d - f->diam / 2 / KM_PER_DEG * 0.5);
                if (d > 4) continue;
                int j = ns < 40 ? ns++ : 39;
                if (j == 39 && ns == 40 && d >= best_d[39]) continue;
                while (j > 0 && best_d[j - 1] > d) { best_d[j] = best_d[j - 1]; sug[j] = sug[j - 1]; j--; }
                best_d[j] = d;
                sug[j] = i;
            }
        }
    }
    int k = sl_feature_dialog(a, sug, ns);
    if (k < 0) return;
    SlImgTie *t = &im->ties[im->nties++];
    t->x = x;
    t->y = y;
    snprintf(t->feature, sizeof t->feature, "%s", a->fs.f[k].name);
    char msg[256];
    sl_image_locate(a->obs, im, &a->fs, 1, msg, sizeof msg);
    status(a, "%s", msg);
    app_changed(a);
    refresh_images(a);
}

static void unmark_at(App *a, double sx, double sy)
{
    SlImage *im = cur_image(a);
    if (!im || !a->img || !editable(a) || !im->nties) return;
    int W = a->area->allocation.width, H = a->area->allocation.height;
    PmView v = img_view(a, W, H);
    int best = -1;
    double bd = 15;
    for (int i = 0; i < im->nties; i++) {
        double px, py;
        mem_to_screen(a, &v, im->ties[i].x, im->ties[i].y, &px, &py);
        double d = hypot(px - sx, py - sy);
        if (d < bd) { bd = d; best = i; }
    }
    if (best < 0) return;
    memmove(&im->ties[best], &im->ties[best + 1], (size_t)(im->nties - best - 1) * sizeof *im->ties);
    im->nties--;
    char msg[256];
    sl_image_locate(a->obs, im, &a->fs, 1, msg, sizeof msg);
    status(a, "%s", msg);
    app_changed(a);
    refresh_images(a);
}

static gboolean on_press(GtkWidget *w, GdkEventButton *e, App *a)
{
    gtk_widget_grab_focus(w);
    if (e->type == GDK_2BUTTON_PRESS && e->button == 1) {
        if (a->view == VIEW_MAP) zoom_at(a, 2.0, e->x, e->y);
        else { a->ifit = 1; gtk_widget_queue_draw(a->area); }
        return TRUE;
    }
    if (e->type != GDK_BUTTON_PRESS) return TRUE;
    if (e->button == 3 && a->view == VIEW_IMAGE) { unmark_at(a, e->x, e->y); return TRUE; }
    if (e->button == 1) {
        if (a->view == VIEW_IMAGE && a->marking) { mark_at(a, e->x, e->y); return TRUE; }
        a->dragging = TRUE;
        if (a->view == VIEW_MAP && !a->refine_id) a->mo.draft = 1;   /* arrastrar corre lo ya dibujado */
        a->dragged = FALSE;
        a->drag_x = e->x;
        a->drag_y = e->y;
        if (a->view == VIEW_MAP) { a->drag_a = a->mo.pan_xi; a->drag_b = a->mo.pan_eta; }
        else {
            int W = w->allocation.width, H = w->allocation.height;
            PmView v = img_view(a, W, H);
            a->drag_a = v.x0;
            a->drag_b = v.y0;
        }
    }
    return TRUE;
}

static gboolean on_motion(GtkWidget *w, GdkEventMotion *e, App *a)
{
    if (a->dragging) {
        double dx = e->x - a->drag_x, dy = e->y - a->drag_y;
        if (fabs(dx) + fabs(dy) > 3) a->dragged = TRUE;
        if (a->dragged) {
            if (a->view == VIEW_MAP) {
                double s = moonmap_scale(&a->mo, w->allocation.width, w->allocation.height);
                double fx = (a->mo.south_up ? -1 : 1) * (a->mo.mirror ? -1 : 1), fy = a->mo.south_up ? -1 : 1;
                a->mo.pan_xi = a->drag_a - dx / (s * fx);
                a->mo.pan_eta = a->drag_b + dy / (s * fy);
            } else if (a->img) {
                a->ifit = 0;
                a->ix0 = a->drag_a - dx / a->iz;
                a->iy0 = a->drag_b - dy / a->iz;
            }
            gtk_widget_queue_draw(w);
        }
    }
    pointer_info(a, e->x, e->y);
    gdk_event_request_motions(e);
    return TRUE;
}

static gboolean on_release(GtkWidget *w, GdkEventButton *e, App *a)
{
    (void)w;
    if (e->button == 1 && a->dragging) {
        a->dragging = FALSE;
        if (a->mo.draft == 1) { a->mo.draft = 0; gtk_widget_queue_draw(a->area); }
        if (!a->dragged && a->view == VIEW_MAP) {
            int W = a->area->allocation.width, H = a->area->allocation.height;
            int k = moonmap_pick(&a->mo, W, H, &a->moon, &a->fs, e->x, e->y);
            select_feature(a, k, 0);
        }
    }
    return TRUE;
}

static gboolean on_scroll(GtkWidget *w, GdkEventScroll *e, App *a)
{
    (void)w;
    if (e->direction == GDK_SCROLL_UP) zoom_at(a, 1.25, e->x, e->y);
    else if (e->direction == GDK_SCROLL_DOWN) zoom_at(a, 0.8, e->x, e->y);
    return TRUE;
}

/* ---------- fecha ---------- */

static void set_map_jd(App *a, double jd)
{
    a->map_jd = jd;
    a->follow = 0;
    if (a->view != VIEW_MAP) a->view = VIEW_MAP;
    set_view(a, VIEW_MAP);
}

static void step_time(App *a, double days)
{
    set_map_jd(a, view_jd(a) + days);
}

static void on_date_activate(GtkEntry *e, App *a)
{
    double jd;
    if (sl_parse_iso(gtk_entry_get_text(e), &jd)) set_map_jd(a, jd);
    else status(a, _("Fecha inválida. Usá 2026-12-01 23:30 (hora universal)."));
    gtk_widget_grab_focus(a->area);
}

static void on_follow(GtkToggleButton *b, App *a)
{
    if (a->filling) return;
    a->follow = gtk_toggle_button_get_active(b) && a->obs;
    if (!a->follow) a->map_jd = a->moon.jd;
    refresh_side(a);
    gtk_widget_queue_draw(a->area);
}

static void btn_now(GtkWidget *w, App *a) { (void)w; set_map_jd(a, sl_jd_now()); }
static void btn_hm(GtkWidget *w, App *a) { (void)w; step_time(a, -1.0 / 24); }
static void btn_hp(GtkWidget *w, App *a) { (void)w; step_time(a, 1.0 / 24); }
static void btn_dm(GtkWidget *w, App *a) { (void)w; step_time(a, -1); }
static void btn_dp(GtkWidget *w, App *a) { (void)w; step_time(a, 1); }

/* ---------- búsqueda y listas ---------- */

static void on_search(GtkEditable *e, App *a)
{
    (void)e;
    gtk_list_store_clear(a->search);
    const char *q = gtk_entry_get_text(GTK_ENTRY(a->search_entry));
    int idx[60];
    int n = q[0] ? sl_features_search(&a->fs, q, idx, 60) : 0;
    for (int i = 0; i < n; i++) {
        const SlFeature *f = &a->fs.f[idx[i]];
        char s[256];
        char *nm = g_markup_escape_text(f->name, -1);
        snprintf(s, sizeof s, "%s  <small>%s · %.0f km</small>", nm, sl_ftype_name(f->type), f->diam);
        g_free(nm);
        GtkTreeIter it;
        gtk_list_store_append(a->search, &it);
        gtk_list_store_set(a->search, &it, LS_TEXT, s, LS_INDEX, idx[i], -1);
    }
}

static void on_search_activate(GtkEntry *e, App *a)
{
    (void)e;
    GtkTreeIter it;
    if (gtk_tree_model_get_iter_first(GTK_TREE_MODEL(a->search), &it)) {
        int k;
        gtk_tree_model_get(GTK_TREE_MODEL(a->search), &it, LS_INDEX, &k, -1);
        select_feature(a, k, 1);
        gtk_widget_grab_focus(a->area);
    }
}

static void on_list_pick(GtkTreeSelection *s, App *a)
{
    if (a->filling) return;
    GtkTreeModel *m;
    GtkTreeIter it;
    if (!gtk_tree_selection_get_selected(s, &m, &it)) return;
    int k;
    gtk_tree_model_get(m, &it, LS_INDEX, &k, -1);
    select_feature(a, k, 1);
}

static void on_compare(GtkComboBox *c, App *a)
{
    a->compare = gtk_combo_box_get_active(c);
    if (a->compare < 0) a->compare = 0;
    gtk_widget_set_sensitive(a->cmp_scale, a->compare == 1);
    if (a->compare && a->view != VIEW_IMAGE) set_view(a, VIEW_IMAGE);
    a->ifit = 1;   /* al partir o juntar la vista, la imagen vuelve a entrar entera */
    if (cur_image(a) && !cur_image(a)->place.ok && a->compare)
        gtk_statusbar_push(GTK_STATUSBAR(a->statusbar), 1, _("Para comparar, primero ubicá la imagen sobre la Luna (L o M)"));
    gtk_widget_queue_draw(a->area);
}

static void on_compare_alpha(GtkRange *r, App *a)
{
    a->compare_alpha = gtk_range_get_value(r);
    gtk_widget_queue_draw(a->area);
}

static void on_preset(GtkComboBox *c, App *a)
{
    a->preset = gtk_combo_box_get_active(c);
    build_lut(a);
    gtk_widget_queue_draw(a->area);
}

/* ---------- acciones ---------- */

static void act_new(GtkAction *x, App *a) { (void)x; sl_new_obs_dialog(a); }
static void act_import(GtkAction *x, App *a) { (void)x; import_files(a, SL_KIND_IMAGE); }
static void act_import_drawing(GtkAction *x, App *a) { (void)x; import_files(a, SL_KIND_DRAWING); }
static void act_quit(GtkAction *x, App *a) { (void)x; (void)a; gtk_main_quit(); }
static void act_instruments(GtkAction *x, App *a) { (void)x; sl_instruments_dialog(a); }
static void act_obs(GtkAction *x, App *a) { (void)x; sl_obs_dialog(a); }
static void act_note(GtkAction *x, App *a) { (void)x; sl_note_dialog(a); }
static void act_prefs(GtkAction *x, App *a) { (void)x; sl_prefs_dialog(a); }
static void act_relief(GtkAction *x, App *a) { (void)x; relieve_dialog(a); }
static void act_keys(GtkAction *x, App *a) { (void)x; sl_keys_dialog(a); }
static void act_guide(GtkAction *x, App *a) { (void)x; sl_help_dialog(a); }
static void act_about(GtkAction *x, App *a) { (void)x; sl_about_dialog(a); }
static void act_now(GtkAction *x, App *a) { (void)x; set_map_jd(a, sl_jd_now()); }
static void act_limb(GtkAction *x, App *a) { (void)x; find_limb(a, 1); }
static void act_limb_free(GtkAction *x, App *a) { (void)x; find_limb(a, 0); }
static void act_clear_ties(GtkAction *x, App *a) { (void)x; clear_ties(a); }

static void act_mark(GtkAction *x, App *a)
{
    (void)x;
    if (!cur_image(a)) { status(a, _("Primero abrí una imagen (pestaña Imágenes).")); return; }
    if (!editable(a)) { status(a, _("La observación está sellada.")); return; }
    if (a->view != VIEW_IMAGE) set_view(a, VIEW_IMAGE);
    a->marking = !a->marking;
    update_mode(a);
}

static void act_seal(GtkAction *x, App *a)
{
    (void)x;
    if (!a->obs || a->obs->sealed) return;
    if (!sl_confirm(a, _("¿Sellar la observación?\n\nDespués no se cambian las imágenes ni su ubicación; solo se agregan "
                         "notas, cada una con su fecha.")))
        return;
    sl_obs_seal(a->obs);
    a->marking = 0;
    app_changed(a);
    app_refresh_cards(a);
}

static void act_remove_image(GtkAction *x, App *a)
{
    (void)x;
    SlImage *im = cur_image(a);
    if (!im || !editable(a)) return;
    if (!sl_confirm(a, _("¿Sacar «%s» de la observación?\n\nEl archivo no se borra."), base_name(im->path))) return;
    sl_obs_remove_image(a->obs, a->cur);
    if (a->img) { pm_image_free(a->img); a->img = NULL; }
    int n = a->obs->nimages;
    a->cur = -1;
    app_changed(a);
    app_refresh_cards(a);
    if (n) set_image(a, 0); else { refresh_images(a); set_view(a, VIEW_MAP); }
}

static void act_export_map(GtkAction *x, App *a)
{
    (void)x;
    GtkWidget *dlg = gtk_file_chooser_dialog_new(_("Exportar el mapa (PNG)"), GTK_WINDOW(a->win), GTK_FILE_CHOOSER_ACTION_SAVE,
                                                 GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, GTK_STOCK_SAVE, GTK_RESPONSE_ACCEPT, NULL);
    gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(dlg), TRUE);
    char name[80], d[40];
    sl_fmt_iso(a->moon.jd, d, sizeof d, 'T');
    d[16] = 0;
    for (char *p = d; *p; p++) if (*p == ':') *p = '-';
    snprintf(name, sizeof name, "luna-%s.png", d);
    gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(dlg), name);
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        char *f = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dlg));
        MapOpts mo = a->mo;
        mo.cartouche = 1;
        int W = a->area->allocation.width, H = a->area->allocation.height, size = 1600;
        /* El mismo encuadre que en pantalla, a 1600 px. */
        mo.zoom = a->mo.zoom * (double)(W < H ? W : H) / size * ((double)size / (W < H ? W : H));
        if (moonmap_png(f, size, &a->moon, &a->fs, &mo) == 0) status(a, _("Mapa guardado en %s"), f);
        else sl_message(a, GTK_MESSAGE_ERROR, _("No se pudo escribir %s"), f);
        g_free(f);
    }
    gtk_widget_destroy(dlg);
}

static void act_view(GtkRadioAction *x, GtkRadioAction *cur, App *a)
{
    (void)x;
    if (a->filling) return;
    int v = gtk_radio_action_get_current_value(cur);
    if (v == VIEW_IMAGE && !cur_image(a) && a->obs && a->obs->nimages) { set_image(a, 0); return; }
    set_view(a, v);
}

static void act_zoom_in(GtkAction *x, App *a) { (void)x; zoom_at(a, 1.4, a->area->allocation.width / 2.0, a->area->allocation.height / 2.0); }
static void act_zoom_out(GtkAction *x, App *a) { (void)x; zoom_at(a, 1 / 1.4, a->area->allocation.width / 2.0, a->area->allocation.height / 2.0); }
static void act_zoom_fit(GtkAction *x, App *a)
{
    (void)x;
    if (a->view == VIEW_MAP) { a->mo.zoom = 1; a->mo.pan_xi = a->mo.pan_eta = 0; }
    else a->ifit = 1;
    gtk_widget_queue_draw(a->area);
}

typedef struct { const char *name; size_t off; } Toggle;
static const Toggle TOGGLES[] = {
    { "Grid", offsetof(Settings, grid) }, { "Craters", offsetof(Settings, craters) }, { "Names", offsetof(Settings, names) },
    { "Terminator", offsetof(Settings, terminator) }, { "Libration", offsetof(Settings, libration) },
    { "Realistic", offsetof(Settings, realistic) },
    { "SouthUp", offsetof(Settings, south_up) }, { "Mirror", offsetof(Settings, mirror) }, { "Night", offsetof(Settings, night) },
};

static void sync_toggles(App *a)
{
    a->filling++;
    for (size_t i = 0; i < sizeof TOGGLES / sizeof *TOGGLES; i++) {
        GtkAction *ac = gtk_action_group_get_action(a->actions, TOGGLES[i].name);
        gtk_toggle_action_set_active(GTK_TOGGLE_ACTION(ac), *(int *)((char *)&a->st + TOGGLES[i].off));
    }
    a->filling--;
}

static void act_toggle(GtkToggleAction *t, App *a)
{
    if (a->filling) return;
    const char *name = gtk_action_get_name(GTK_ACTION(t));
    for (size_t i = 0; i < sizeof TOGGLES / sizeof *TOGGLES; i++)
        if (!strcmp(name, TOGGLES[i].name)) *(int *)((char *)&a->st + TOGGLES[i].off) = gtk_toggle_action_get_active(t);
    a->mo.south_up = a->st.south_up;
    a->mo.mirror = a->st.mirror;
    if (!strcmp(name, "Night")) {
        app_apply_theme(a);
        sculptor_toolbar_apply(a->toolbar, a->st.night);
    }
    settings_save(&a->st);
    gtk_widget_queue_draw(a->area);
}

static void set_full(App *a, int on)
{
    a->full = on;
    GtkWidget *ws[] = { a->menubar, a->toolbar, gtk_paned_get_child1(GTK_PANED(a->paned_l)), a->right_scroll };
    for (int i = 0; i < 4; i++) {
        if (on) gtk_widget_hide(ws[i]); else gtk_widget_show(ws[i]);
    }
    if (on) gtk_window_fullscreen(GTK_WINDOW(a->win)); else gtk_window_unfullscreen(GTK_WINDOW(a->win));
    gtk_widget_queue_draw(a->area);
}

static void act_full(GtkAction *x, App *a) { (void)x; set_full(a, !a->full); }

static const GtkActionEntry ACTIONS[] = {
    { "FileMenu", NULL, N_("_Archivo"), NULL, NULL, NULL },
    { "ObsMenu", NULL, N_("_Observación"), NULL, NULL, NULL },
    { "ImageMenu", NULL, N_("_Imagen"), NULL, NULL, NULL },
    { "MapMenu", NULL, N_("_Mapa"), NULL, NULL, NULL },
    { "ViewMenu", NULL, N_("_Ver"), NULL, NULL, NULL },
    { "EditMenu", NULL, N_("_Preferencias"), NULL, NULL, NULL },
    { "HelpMenu", NULL, N_("Ay_uda"), NULL, NULL, NULL },
    { "New", GTK_STOCK_NEW, N_("_Nueva observación…"), "<control>n", N_("Observación nueva (N)"), G_CALLBACK(act_new) },
    { "Import", GTK_STOCK_OPEN, N_("_Importar imágenes…"), "<control>i", N_("Imágenes de la observación: FITS, PNG, JPG, TIFF (I)"), G_CALLBACK(act_import) },
    { "ImportDrawing", NULL, N_("Importar _dibujos…"), NULL, N_("Dibujos al ocular escaneados o fotografiados (D)"), G_CALLBACK(act_import_drawing) },
    { "ExportMap", NULL, N_("_Exportar el mapa (PNG)…"), "<control>e", NULL, G_CALLBACK(act_export_map) },
    { "Quit", NULL, N_("_Salir"), "<control>q", NULL, G_CALLBACK(act_quit) },
    { "Instruments", NULL, N_("_Instrumentos…"), NULL, NULL, G_CALLBACK(act_instruments) },
    { "ObsData", NULL, N_("_Datos de la observación…"), NULL, N_("Fecha, seeing, transparencia, zona y notas"), G_CALLBACK(act_obs) },
    { "Note", NULL, N_("Agregar una _nota…"), NULL, N_("Nota fechada (A)"), G_CALLBACK(act_note) },
    { "Seal", NULL, N_("_Sellar…"), NULL, N_("Cerrar la observación (C)"), G_CALLBACK(act_seal) },
    { "Limb", "sl-limb", N_("Buscar el _limbo"), NULL, N_("Con el radio de la efeméride y la escala del instrumento (L)"), G_CALLBACK(act_limb) },
    { "LimbFree", NULL, N_("Buscar el limbo con radio _libre"), NULL, N_("Para medir la escala con un arco largo o el disco entero"), G_CALLBACK(act_limb_free) },
    { "Mark", "sl-mark", N_("_Marcar formación"), NULL, N_("Clic sobre una formación de la imagen y elegir su nombre (M)"), G_CALLBACK(act_mark) },
    { "ClearTies", NULL, N_("_Quitar las marcas"), NULL, NULL, G_CALLBACK(act_clear_ties) },
    { "RemoveImage", NULL, N_("Sacar la imagen de la observación…"), NULL, NULL, G_CALLBACK(act_remove_image) },
    { "Now", "sl-now", N_("_Ahora"), NULL, N_("El mapa a la hora actual (H)"), G_CALLBACK(act_now) },
    { "ZoomIn", GTK_STOCK_ZOOM_IN, N_("_Acercar"), NULL, NULL, G_CALLBACK(act_zoom_in) },
    { "ZoomOut", GTK_STOCK_ZOOM_OUT, N_("A_lejar"), NULL, NULL, G_CALLBACK(act_zoom_out) },
    { "ZoomFit", GTK_STOCK_ZOOM_FIT, N_("_Todo"), NULL, NULL, G_CALLBACK(act_zoom_fit) },
    { "Full", GTK_STOCK_FULLSCREEN, N_("_Pantalla completa"), "F11", N_("P o F11; Esc para salir"), G_CALLBACK(act_full) },
    { "Prefs", NULL, N_("_Preferencias…"), NULL, N_("Orientación, observador, sitio, idioma"), G_CALLBACK(act_prefs) },
    { "Relief", NULL, N_("_Relieve fino…"), NULL, N_("Las zonas de relieve de 64 y 128 px/grado: bajarlas o instalar un paquete"), G_CALLBACK(act_relief) },
    { "Guide", GTK_STOCK_HELP, N_("_Guía de uso"), NULL, NULL, G_CALLBACK(act_guide) },
    { "Keys", NULL, N_("_Teclas"), "F1", NULL, G_CALLBACK(act_keys) },
    { "About", NULL, N_("_Acerca de Selenographia"), NULL, NULL, G_CALLBACK(act_about) },
};

static const GtkToggleActionEntry TOGGLE_ACTIONS[] = {
    { "Grid", "sl-grid", N_("_Grilla selenográfica"), NULL, N_("Latitudes y longitudes selenográficas (G)"), G_CALLBACK(act_toggle), FALSE },
    { "Craters", NULL, N_("_Contornos de cráteres"), NULL, N_("Los bordes de los cráteres (K)"), G_CALLBACK(act_toggle), TRUE },
    { "Names", NULL, N_("_Nombres"), NULL, N_("Nombres de la IAU (B)"), G_CALLBACK(act_toggle), TRUE },
    { "Terminator", NULL, N_("_Terminador"), NULL, N_("El límite entre el día y la noche lunar (T)"), G_CALLBACK(act_toggle), TRUE },
    { "Libration", NULL, N_("_Libración"), NULL, N_("La flecha en el limbo que se asoma"), G_CALLBACK(act_toggle), TRUE },
    { "Realistic", NULL, N_("Luna _realista (LRO)"), NULL, N_("El mosaico de la NASA con relieve, o la Luna esquemática (R)"), G_CALLBACK(act_toggle), TRUE },
    { "SouthUp", "sl-south", N_("_Sur arriba"), NULL, N_("Norte o sur arriba (S)"), G_CALLBACK(act_toggle), FALSE },
    { "Mirror", "sl-mirror", N_("_Espejo E-O (diagonal)"), NULL, N_("La imagen espejada por la diagonal (E)"), G_CALLBACK(act_toggle), FALSE },
    { "Night", "sl-night", N_("Visión _nocturna"), "F12", N_("Rojo sobre negro (V o F12)"), G_CALLBACK(act_toggle), FALSE },
};

static const GtkRadioActionEntry VIEW_ACTIONS[] = {
    { "ViewMap", "sl-map", N_("_Mapa"), NULL, N_("La Luna del momento (1)"), VIEW_MAP },
    { "ViewImage", "sl-image", N_("_Imagen"), NULL, N_("La imagen con los nombres encima (2)"), VIEW_IMAGE },
};

static const char *UI =
    "<ui><menubar name='Menu'>"
    "<menu action='FileMenu'><menuitem action='New'/><menuitem action='Import'/><menuitem action='ImportDrawing'/>"
    "<separator/><menuitem action='ExportMap'/><separator/><menuitem action='Quit'/></menu>"
    "<menu action='ObsMenu'><menuitem action='ObsData'/><menuitem action='Note'/><menuitem action='Seal'/><separator/>"
    "<menuitem action='Instruments'/></menu>"
    "<menu action='ImageMenu'><menuitem action='Limb'/><menuitem action='LimbFree'/><separator/><menuitem action='Mark'/>"
    "<menuitem action='ClearTies'/><separator/><menuitem action='RemoveImage'/></menu>"
    "<menu action='MapMenu'><menuitem action='Now'/><separator/><menuitem action='Grid'/><menuitem action='Craters'/>"
    "<menuitem action='Names'/><menuitem action='Terminator'/><menuitem action='Libration'/><menuitem action='Realistic'/><separator/>"
    "<menuitem action='SouthUp'/><menuitem action='Mirror'/><separator/><menuitem action='ExportMap'/></menu>"
    "<menu action='ViewMenu'><menuitem action='ViewMap'/><menuitem action='ViewImage'/><separator/>"
    "<menuitem action='ZoomIn'/><menuitem action='ZoomOut'/><menuitem action='ZoomFit'/><separator/>"
    "<menuitem action='Night'/><menuitem action='Full'/></menu>"
    "<menu action='EditMenu'><menuitem action='Prefs'/><menuitem action='Relief'/></menu>"
    "<menu action='HelpMenu'><menuitem action='Guide'/><menuitem action='Keys'/><menuitem action='About'/></menu>"
    "</menubar>"
    "<toolbar name='Tools'><toolitem action='New'/><toolitem action='Import'/><separator/>"
    "<toolitem action='ViewMap'/><toolitem action='ViewImage'/><separator/><toolitem action='Now'/>"
    "<separator/><toolitem action='Limb'/><toolitem action='Mark'/><separator/><toolitem action='SouthUp'/>"
    "<toolitem action='Mirror'/><toolitem action='Grid'/><toolitem action='Night'/></toolbar></ui>";

/* ---------- teclado ---------- */

static gboolean on_key(GtkWidget *w, GdkEventKey *e, App *a)
{
    (void)w;
    GtkWidget *f = gtk_window_get_focus(GTK_WINDOW(a->win));
    if (f && (GTK_IS_ENTRY(f) || GTK_IS_TEXT_VIEW(f))) {
        if (e->keyval == GDK_Escape) { gtk_widget_grab_focus(a->area); return TRUE; }
        return FALSE;   /* mientras se escribe, las letras son letras */
    }
    if (e->state & (GDK_CONTROL_MASK | GDK_MOD1_MASK)) return FALSE;
    GtkAction *ac;
    switch (e->keyval) {
    case GDK_1: set_view(a, VIEW_MAP); return TRUE;
    case GDK_2:
        if (cur_image(a)) set_view(a, VIEW_IMAGE);
        else if (a->obs && a->obs->nimages) set_image(a, 0);
        return TRUE;
    case GDK_h: case GDK_H: set_map_jd(a, sl_jd_now()); return TRUE;
    case GDK_bracketleft: step_time(a, -1.0 / 24); return TRUE;
    case GDK_bracketright: step_time(a, 1.0 / 24); return TRUE;
    case GDK_braceleft: step_time(a, -1); return TRUE;
    case GDK_braceright: step_time(a, 1); return TRUE;
    case GDK_plus: case GDK_KP_Add: case GDK_equal: act_zoom_in(NULL, a); return TRUE;
    case GDK_minus: case GDK_KP_Subtract: act_zoom_out(NULL, a); return TRUE;
    case GDK_0: case GDK_KP_0: act_zoom_fit(NULL, a); return TRUE;
    case GDK_n: case GDK_N: sl_new_obs_dialog(a); return TRUE;
    case GDK_i: case GDK_I: import_files(a, SL_KIND_IMAGE); return TRUE;
    case GDK_d: case GDK_D: import_files(a, SL_KIND_DRAWING); return TRUE;
    case GDK_l: case GDK_L: find_limb(a, 1); return TRUE;
    case GDK_m: case GDK_M: act_mark(NULL, a); return TRUE;
    case GDK_c: case GDK_C: act_seal(NULL, a); return TRUE;
    case GDK_a: case GDK_A: sl_note_dialog(a); return TRUE;
    case GDK_x: case GDK_X:
        if (a->view == VIEW_IMAGE) gtk_combo_box_set_active(GTK_COMBO_BOX(a->cmp_combo), (a->compare + 1) % 3);
        return TRUE;
    case GDK_slash: gtk_widget_grab_focus(a->search_entry); if (a->view != VIEW_MAP) set_view(a, VIEW_MAP); return TRUE;
    case GDK_Tab: case GDK_ISO_Left_Tab:
        if (a->obs && a->obs->nimages) {
            int d = e->keyval == GDK_ISO_Left_Tab || (e->state & GDK_SHIFT_MASK) ? -1 : 1;
            set_image(a, ((a->cur < 0 ? 0 : a->cur) + d + a->obs->nimages) % a->obs->nimages);
        }
        return TRUE;
    case GDK_p: case GDK_P: case GDK_F11: set_full(a, !a->full); return TRUE;
    case GDK_Escape:
        if (a->marking) { a->marking = 0; update_mode(a); }
        else if (a->full) set_full(a, 0);
        else select_feature(a, -1, 0);
        return TRUE;
    case GDK_Left: case GDK_Right: case GDK_Up: case GDK_Down: {
        double dx = e->keyval == GDK_Left ? -60 : e->keyval == GDK_Right ? 60 : 0;
        double dy = e->keyval == GDK_Up ? -60 : e->keyval == GDK_Down ? 60 : 0;
        if (a->view == VIEW_MAP) {
            double s = moonmap_scale(&a->mo, a->area->allocation.width, a->area->allocation.height);
            double fx = (a->mo.south_up ? -1 : 1) * (a->mo.mirror ? -1 : 1), fy = a->mo.south_up ? -1 : 1;
            a->mo.pan_xi += dx / (s * fx);
            a->mo.pan_eta -= dy / (s * fy);
            a->mo.draft = 1;   /* corre lo ya dibujado; el completo, al soltar la tecla */
            if (a->refine_id) g_source_remove(a->refine_id);
            a->refine_id = g_timeout_add(220, refine_cb, a);
        } else if (a->img) {
            img_view(a, a->area->allocation.width, a->area->allocation.height);
            a->ifit = 0;
            a->ix0 += dx / a->iz;
            a->iy0 += dy / a->iz;
        }
        gtk_widget_queue_draw(a->area);
        return TRUE;
    }
    default: break;
    }
    const char *t = NULL;
    switch (e->keyval) {
    case GDK_g: case GDK_G: t = "Grid"; break;
    case GDK_k: case GDK_K: t = "Craters"; break;
    case GDK_b: case GDK_B: t = "Names"; break;
    case GDK_t: case GDK_T: t = "Terminator"; break;
    case GDK_r: case GDK_R: t = "Realistic"; break;
    case GDK_s: case GDK_S: t = "SouthUp"; break;
    case GDK_e: case GDK_E: t = "Mirror"; break;
    case GDK_v: case GDK_V: t = "Night"; break;
    default: break;
    }
    if (t) {
        ac = gtk_action_group_get_action(a->actions, t);
        gtk_toggle_action_set_active(GTK_TOGGLE_ACTION(ac), !gtk_toggle_action_get_active(GTK_TOGGLE_ACTION(ac)));
        return TRUE;
    }
    return FALSE;
}

/* ---------- construcción ---------- */

static GtkWidget *frame_box(const char *title, GtkWidget *child)
{
    GtkWidget *f = gtk_frame_new(title);
    if (GTK_IS_CONTAINER(child)) gtk_container_set_border_width(GTK_CONTAINER(child), 4);
    else if (GTK_IS_MISC(child)) gtk_misc_set_padding(GTK_MISC(child), 4, 4);
    gtk_container_add(GTK_CONTAINER(f), child);
    return f;
}

static GtkWidget *list_view(GtkListStore *store, int height, GCallback on_sel, App *a)
{
    GtkWidget *tv = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(tv), FALSE);
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    g_object_set(r, "ellipsize", PANGO_ELLIPSIZE_END, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(tv), gtk_tree_view_column_new_with_attributes("", r, "markup", LS_TEXT, NULL));
    if (on_sel) g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(tv)), "changed", on_sel, a);
    gtk_widget_set_can_focus(tv, TRUE);
    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sc), GTK_SHADOW_IN);
    gtk_widget_set_size_request(sc, -1, height);
    gtk_container_add(GTK_CONTAINER(sc), tv);
    g_object_set_data(G_OBJECT(sc), "tv", tv);
    return sc;
}

static GtkWidget *small_button(const char *label, GCallback cb, App *a)
{
    GtkWidget *b = gtk_button_new_with_label(label);
    gtk_widget_set_can_focus(b, FALSE);
    g_signal_connect(b, "clicked", cb, a);
    return b;
}

static GtkWidget *action_button(App *a, const char *name)
{
    GtkWidget *b = gtk_button_new();
    gtk_activatable_set_related_action(GTK_ACTIVATABLE(b), gtk_action_group_get_action(a->actions, name));
    gtk_widget_set_can_focus(b, FALSE);
    return b;
}

static void build(App *a)
{
    a->win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(a->win), "Sculptor Selenographia");
    gtk_window_set_default_size(GTK_WINDOW(a->win), 1380, 880);
    g_signal_connect(a->win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(a->win, "key-press-event", G_CALLBACK(on_key), a);

    sl_icons_init();
    a->actions = gtk_action_group_new("main");
    gtk_action_group_set_translation_domain(a->actions, GETTEXT_PACKAGE);
    gtk_action_group_add_actions(a->actions, ACTIONS, G_N_ELEMENTS(ACTIONS), a);
    gtk_action_group_add_toggle_actions(a->actions, TOGGLE_ACTIONS, G_N_ELEMENTS(TOGGLE_ACTIONS), a);
    gtk_action_group_add_radio_actions(a->actions, VIEW_ACTIONS, G_N_ELEMENTS(VIEW_ACTIONS), VIEW_MAP, G_CALLBACK(act_view), a);
    a->ui = gtk_ui_manager_new();
    gtk_ui_manager_insert_action_group(a->ui, a->actions, 0);
    gtk_ui_manager_add_ui_from_string(a->ui, UI, -1, NULL);
    gtk_window_add_accel_group(GTK_WINDOW(a->win), gtk_ui_manager_get_accel_group(a->ui));
    /* Etiquetas cortas para la barra de herramientas. */
    static const char *SHORT[][2] = { { "New", N_("Nueva") }, { "Import", N_("Importar") }, { "Now", N_("Ahora") },
                                      { "Limb", N_("Limbo") }, { "Mark", N_("Marcar") }, { "SouthUp", N_("Sur arriba") },
                                      { "Mirror", N_("Espejo") }, { "Grid", N_("Grilla") }, { "Night", N_("Noche") },
                                      { "ViewMap", N_("Mapa") }, { "ViewImage", N_("Imagen") } };
    for (size_t i = 0; i < G_N_ELEMENTS(SHORT); i++)
        gtk_action_set_short_label(gtk_action_group_get_action(a->actions, SHORT[i][0]), _(SHORT[i][1]));

    GtkWidget *vbox = gtk_vbox_new(FALSE, 0);
    gtk_container_add(GTK_CONTAINER(a->win), vbox);
    a->menubar = gtk_ui_manager_get_widget(a->ui, "/Menu");
    a->toolbar = gtk_ui_manager_get_widget(a->ui, "/Tools");
    sculptor_toolbar_apply(a->toolbar, a->st.night);   /* 20 px, solo íconos: criterio de la familia */
    gtk_box_pack_start(GTK_BOX(vbox), a->menubar, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), a->toolbar, FALSE, FALSE, 0);

    a->paned_l = gtk_hpaned_new();
    gtk_box_pack_start(GTK_BOX(vbox), a->paned_l, TRUE, TRUE, 0);

    /* Izquierda: fichas e imágenes. */
    a->left_nb = gtk_notebook_new();
    gtk_widget_set_size_request(a->left_nb, 190, -1);
    GtkWidget *cbox = gtk_vbox_new(FALSE, 2);
    GtkWidget *gh = gtk_hbox_new(FALSE, 4);
    gtk_box_pack_start(GTK_BOX(gh), gtk_label_new(_("Agrupar:")), FALSE, FALSE, 2);
    a->group_combo = gtk_combo_box_new_text();
    gtk_combo_box_append_text(GTK_COMBO_BOX(a->group_combo), _("por fecha"));
    gtk_combo_box_append_text(GTK_COMBO_BOX(a->group_combo), _("por instrumento"));
    gtk_combo_box_append_text(GTK_COMBO_BOX(a->group_combo), _("por colongitud"));
    gtk_combo_box_set_active(GTK_COMBO_BOX(a->group_combo), a->st.group_by);
    gtk_widget_set_can_focus(a->group_combo, FALSE);
    g_signal_connect(a->group_combo, "changed", G_CALLBACK(on_group_by), a);
    gtk_box_pack_start(GTK_BOX(gh), a->group_combo, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(cbox), gh, FALSE, FALSE, 2);
    a->cards = gtk_tree_store_new(CARD_N, GDK_TYPE_PIXBUF, G_TYPE_STRING, G_TYPE_STRING);
    a->cards_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(a->cards));
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(a->cards_view), FALSE);
    /* Sin sangría ni flechitas: los grupos siempre están abiertos y el ancho va para la ficha. */
    gtk_tree_view_set_show_expanders(GTK_TREE_VIEW(a->cards_view), FALSE);
    gtk_tree_view_set_level_indentation(GTK_TREE_VIEW(a->cards_view), 0);
    GtkTreeViewColumn *col = gtk_tree_view_column_new();
    GtkCellRenderer *rp = gtk_cell_renderer_pixbuf_new(), *rt = gtk_cell_renderer_text_new();
    g_object_set(rt, "ellipsize", PANGO_ELLIPSIZE_END, NULL);
    gtk_tree_view_column_pack_start(col, rp, FALSE);
    gtk_tree_view_column_pack_start(col, rt, TRUE);
    gtk_tree_view_column_add_attribute(col, rp, "pixbuf", CARD_PIX);
    gtk_tree_view_column_add_attribute(col, rt, "markup", CARD_TEXT);
    gtk_tree_view_append_column(GTK_TREE_VIEW(a->cards_view), col);
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->cards_view)), "changed", G_CALLBACK(on_card), a);
    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(sc), a->cards_view);
    gtk_box_pack_start(GTK_BOX(cbox), sc, TRUE, TRUE, 0);
    gtk_notebook_append_page(GTK_NOTEBOOK(a->left_nb), cbox, gtk_label_new(_("Fichas")));

    a->images = gtk_list_store_new(IM_N, GDK_TYPE_PIXBUF, G_TYPE_STRING, G_TYPE_INT);
    a->images_view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(a->images));
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(a->images_view), FALSE);
    col = gtk_tree_view_column_new();
    rp = gtk_cell_renderer_pixbuf_new();
    rt = gtk_cell_renderer_text_new();
    gtk_tree_view_column_pack_start(col, rp, FALSE);
    gtk_tree_view_column_pack_start(col, rt, TRUE);
    gtk_tree_view_column_add_attribute(col, rp, "pixbuf", IM_PIX);
    gtk_tree_view_column_add_attribute(col, rt, "markup", IM_TEXT);
    gtk_tree_view_append_column(GTK_TREE_VIEW(a->images_view), col);
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(a->images_view)), "changed", G_CALLBACK(on_image_row), a);
    sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(sc), a->images_view);
    gtk_notebook_append_page(GTK_NOTEBOOK(a->left_nb), sc, gtk_label_new(_("Imágenes")));
    gtk_paned_pack1(GTK_PANED(a->paned_l), a->left_nb, FALSE, FALSE);

    a->paned_r = gtk_hpaned_new();
    gtk_paned_pack2(GTK_PANED(a->paned_l), a->paned_r, TRUE, FALSE);

    /* Centro. */
    a->area = gtk_drawing_area_new();
    gtk_widget_set_can_focus(a->area, TRUE);
    gtk_widget_add_events(a->area, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_POINTER_MOTION_MASK |
                                   GDK_POINTER_MOTION_HINT_MASK | GDK_SCROLL_MASK | GDK_KEY_PRESS_MASK);
    g_signal_connect(a->area, "expose-event", G_CALLBACK(on_expose), a);
    g_signal_connect(a->area, "button-press-event", G_CALLBACK(on_press), a);
    g_signal_connect(a->area, "button-release-event", G_CALLBACK(on_release), a);
    g_signal_connect(a->area, "motion-notify-event", G_CALLBACK(on_motion), a);
    g_signal_connect(a->area, "scroll-event", G_CALLBACK(on_scroll), a);
    gtk_paned_pack1(GTK_PANED(a->paned_r), a->area, TRUE, FALSE);

    /* Derecha. */
    GtkWidget *rv = gtk_vbox_new(FALSE, 6);
    gtk_container_set_border_width(GTK_CONTAINER(rv), 4);
    a->right_scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(a->right_scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(a->right_scroll), rv);
    gtk_widget_set_size_request(a->right_scroll, 266, -1);   /* 248 de contenido + la barra de desplazamiento */
    gtk_paned_pack2(GTK_PANED(a->paned_r), a->right_scroll, FALSE, FALSE);

    a->map_box = gtk_vbox_new(FALSE, 6);
    gtk_box_pack_start(GTK_BOX(rv), a->map_box, TRUE, TRUE, 0);
    GtkWidget *db = gtk_vbox_new(FALSE, 3);
    a->date_entry = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(a->date_entry), 16);
    g_signal_connect(a->date_entry, "activate", G_CALLBACK(on_date_activate), a);
    gtk_box_pack_start(GTK_BOX(db), a->date_entry, FALSE, FALSE, 0);
    GtkWidget *bh = gtk_hbox_new(FALSE, 2);
    /* Compacta: « ‹ Ahora › », con el paso en el tooltip. */
    struct { const char *label, *tip; GCallback cb; int expand; } B[] = {
        { "«", N_("Un día antes ({)"), G_CALLBACK(btn_dm), 0 }, { "‹", N_("Una hora antes ([)"), G_CALLBACK(btn_hm), 0 },
        { N_("Ahora"), N_("La hora actual (H)"), G_CALLBACK(btn_now), 1 },
        { "›", N_("Una hora después (])"), G_CALLBACK(btn_hp), 0 }, { "»", N_("Un día después (})"), G_CALLBACK(btn_dp), 0 } };
    for (int i = 0; i < 5; i++) {
        GtkWidget *b = small_button(i == 2 ? _(B[i].label) : B[i].label, B[i].cb, a);
        gtk_widget_set_tooltip_text(b, _(B[i].tip));
        gtk_box_pack_start(GTK_BOX(bh), b, B[i].expand, TRUE, 0);
    }
    gtk_box_pack_start(GTK_BOX(db), bh, FALSE, FALSE, 0);
    a->follow_check = gtk_check_button_new_with_label(_("A la hora de la observación abierta"));
    {
        GtkWidget *l = gtk_bin_get_child(GTK_BIN(a->follow_check));
        gtk_label_set_line_wrap(GTK_LABEL(l), TRUE);
        gtk_widget_set_size_request(l, 200, -1);
    }
    gtk_widget_set_can_focus(a->follow_check, FALSE);
    g_signal_connect(a->follow_check, "toggled", G_CALLBACK(on_follow), a);
    gtk_box_pack_start(GTK_BOX(db), a->follow_check, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(a->map_box), frame_box(_("Fecha y hora (UT)"), db), FALSE, FALSE, 0);
    a->eph_label = gtk_label_new("");
    gtk_misc_set_alignment(GTK_MISC(a->eph_label), 0, 0);
    gtk_label_set_selectable(GTK_LABEL(a->eph_label), FALSE);
    gtk_label_set_line_wrap(GTK_LABEL(a->eph_label), TRUE);
    gtk_widget_set_size_request(a->eph_label, 220, -1);
    gtk_box_pack_start(GTK_BOX(a->map_box), frame_box(_("Efeméride"), a->eph_label), FALSE, FALSE, 0);

    GtkWidget *sb = gtk_vbox_new(FALSE, 3);
    a->search_entry = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(a->search_entry), 12);
    g_signal_connect(a->search_entry, "changed", G_CALLBACK(on_search), a);
    g_signal_connect(a->search_entry, "activate", G_CALLBACK(on_search_activate), a);
    gtk_box_pack_start(GTK_BOX(sb), a->search_entry, FALSE, FALSE, 0);
    a->search = gtk_list_store_new(LS_N, G_TYPE_STRING, G_TYPE_INT);
    GtkWidget *sl = list_view(a->search, 90, G_CALLBACK(on_list_pick), a);
    a->search_view = g_object_get_data(G_OBJECT(sl), "tv");
    gtk_box_pack_start(GTK_BOX(sb), sl, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(a->map_box), frame_box(_("Buscar formación (/)"), sb), FALSE, FALSE, 0);

    GtkWidget *tb = gtk_vbox_new(FALSE, 3);
    a->tonight_label = gtk_label_new("");
    gtk_misc_set_alignment(GTK_MISC(a->tonight_label), 0, 0.5);
    gtk_label_set_line_wrap(GTK_LABEL(a->tonight_label), TRUE);
    gtk_widget_set_size_request(a->tonight_label, 220, -1);
    gtk_box_pack_start(GTK_BOX(tb), a->tonight_label, FALSE, FALSE, 0);
    a->tonight = gtk_list_store_new(LS_N, G_TYPE_STRING, G_TYPE_INT);
    GtkWidget *tl = list_view(a->tonight, 200, G_CALLBACK(on_list_pick), a);
    a->tonight_view = g_object_get_data(G_OBJECT(tl), "tv");
    gtk_box_pack_start(GTK_BOX(tb), tl, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(a->map_box), frame_box(_("Para mirar ahora"), tb), TRUE, TRUE, 0);

    a->img_box = gtk_vbox_new(FALSE, 6);
    gtk_box_pack_start(GTK_BOX(rv), a->img_box, TRUE, TRUE, 0);
    a->obs_label = gtk_label_new("");
    gtk_misc_set_alignment(GTK_MISC(a->obs_label), 0, 0);
    gtk_label_set_line_wrap(GTK_LABEL(a->obs_label), TRUE);
    gtk_widget_set_size_request(a->obs_label, 220, -1);
    gtk_box_pack_start(GTK_BOX(a->img_box), frame_box(_("Observación"), a->obs_label), FALSE, FALSE, 0);
    GtkWidget *pb = gtk_vbox_new(FALSE, 3);
    a->place_label = gtk_label_new("");
    gtk_misc_set_alignment(GTK_MISC(a->place_label), 0, 0);
    gtk_label_set_line_wrap(GTK_LABEL(a->place_label), TRUE);
    gtk_widget_set_size_request(a->place_label, 220, -1);
    gtk_box_pack_start(GTK_BOX(pb), a->place_label, FALSE, FALSE, 0);
    GtkWidget *b2 = gtk_hbox_new(TRUE, 2);
    gtk_box_pack_start(GTK_BOX(b2), action_button(a, "Limb"), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(b2), action_button(a, "Mark"), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(pb), b2, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(pb), action_button(a, "LimbFree"), FALSE, FALSE, 0);
    GtkWidget *hint = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(hint), _("<small>Con el limbo, una formación marcada da el giro. Sin limbo hacen "
                                          "falta dos (con tres o más se detecta también si la imagen está espejada).</small>"));
    gtk_label_set_line_wrap(GTK_LABEL(hint), TRUE);
    gtk_widget_set_size_request(hint, 220, -1);
    gtk_misc_set_alignment(GTK_MISC(hint), 0, 0);
    gtk_box_pack_start(GTK_BOX(pb), hint, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(a->img_box), frame_box(_("Ubicación sobre la Luna"), pb), FALSE, FALSE, 0);
    GtkWidget *mb = gtk_vbox_new(FALSE, 3);
    a->ties = gtk_list_store_new(LS_N, G_TYPE_STRING, G_TYPE_INT);
    gtk_box_pack_start(GTK_BOX(mb), list_view(a->ties, 120, NULL, a), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(mb), action_button(a, "ClearTies"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(a->img_box), frame_box(_("Formaciones marcadas"), mb), TRUE, TRUE, 0);
    GtkWidget *cb = gtk_vbox_new(FALSE, 3);
    a->cmp_combo = gtk_combo_box_new_text();
    const char *cm[] = { N_("No"), N_("Encima"), N_("Lado a lado") };
    for (int i = 0; i < 3; i++) gtk_combo_box_append_text(GTK_COMBO_BOX(a->cmp_combo), _(cm[i]));
    gtk_combo_box_set_active(GTK_COMBO_BOX(a->cmp_combo), 0);
    gtk_widget_set_can_focus(a->cmp_combo, FALSE);
    gtk_widget_set_tooltip_text(a->cmp_combo, _("La Luna a la hora de la imagen, con su relieve y sus sombras, "
                                                "para reconocer cráteres chicos (X)"));
    g_signal_connect(a->cmp_combo, "changed", G_CALLBACK(on_compare), a);
    gtk_box_pack_start(GTK_BOX(cb), a->cmp_combo, FALSE, FALSE, 0);
    a->cmp_scale = gtk_hscale_new_with_range(0, 1, 0.05);
    gtk_scale_set_draw_value(GTK_SCALE(a->cmp_scale), FALSE);
    gtk_range_set_value(GTK_RANGE(a->cmp_scale), a->compare_alpha);
    gtk_widget_set_can_focus(a->cmp_scale, FALSE);
    gtk_widget_set_sensitive(a->cmp_scale, FALSE);
    g_signal_connect(a->cmp_scale, "value-changed", G_CALLBACK(on_compare_alpha), a);
    gtk_box_pack_start(GTK_BOX(cb), a->cmp_scale, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(a->img_box), frame_box(_("Comparar con la Luna calculada"), cb), FALSE, FALSE, 0);
    a->preset_combo = gtk_combo_box_new_text();
    const char *pr[] = { N_("Luna (0.1–99.99 %)"), N_("Planetaria (1–99.9 %)"), N_("Mínimo–máximo"), N_("Brillante (0.5–99.95 %)") };
    for (int i = 0; i < 4; i++) gtk_combo_box_append_text(GTK_COMBO_BOX(a->preset_combo), _(pr[i]));
    gtk_combo_box_set_active(GTK_COMBO_BOX(a->preset_combo), 0);
    gtk_widget_set_can_focus(a->preset_combo, FALSE);
    g_signal_connect(a->preset_combo, "changed", G_CALLBACK(on_preset), a);
    gtk_box_pack_start(GTK_BOX(a->img_box), frame_box(_("Brillo"), a->preset_combo), FALSE, FALSE, 0);

    /* Abajo: información y estado. */
    GtkWidget *bot = gtk_hbox_new(FALSE, 6);
    a->info_label = gtk_label_new("");
    gtk_misc_set_alignment(GTK_MISC(a->info_label), 0, 0.5);
    gtk_label_set_ellipsize(GTK_LABEL(a->info_label), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(bot), a->info_label, TRUE, TRUE, 6);
    a->mode_label = gtk_label_new("");
    gtk_box_pack_end(GTK_BOX(bot), a->mode_label, FALSE, FALSE, 6);
    gtk_box_pack_start(GTK_BOX(vbox), frame_box(NULL, bot), FALSE, FALSE, 0);
    a->statusbar = gtk_statusbar_new();
    gtk_box_pack_start(GTK_BOX(vbox), a->statusbar, FALSE, FALSE, 0);
    gtk_paned_set_position(GTK_PANED(a->paned_l), 200);
}

/* ---------- main ---------- */

int main(int argc, char **argv)
{
    sas_crash_handler("selenographia"); /* Windows: si se cae, dice dónde */
    sas_args_utf8(&argc, &argv);      /* Windows: los nombres de archivo con tildes, en UTF-8 */
    i18n_init(LOCALEDIR);
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "--data")) sl_set_data_dir(argv[i + 1]);
    if (sl_cli_wants(argc, argv)) { sas_attach_console(); return sl_cli_run(argc, argv); }

    App *a = g_new0(App, 1);
    a->cur = -1;
    a->selected = -1;
    a->compare_alpha = 0.5;
    settings_load(&a->st);
    moonmap_opts_default(&a->mo);
    a->mo.south_up = a->st.south_up;
    a->mo.mirror = a->st.mirror;
    a->map_jd = sl_jd_now();
    gtk_init(&argc, &argv);
    app_icon_init();                 /* antes de la primera ventana, la presentación incluida */
    {
        char **def = gtk_rc_get_default_files();
        for (int i = 0; def && def[i] && i < 8; i++) snprintf(a->rc_default[a->n_rc_default++], 512, "%s", def[i]);
    }
    app_apply_theme(a);
    const SplashText st = { "Selenographia", "Lunar observing log, relief along the terminator and librations", SL_VERSION };
    if (a->st.splash) splash_show(splash_png, sizeof splash_png, &st);
    splash_step(0.2, _("Leyendo la nomenclatura de la IAU…"));
    char p[1200], err[256];
    snprintf(p, sizeof p, "%s/moon/features.tsv", app_datadir());
    if (sl_features_load(p, &a->fs, err, sizeof err) != 0) fprintf(stderr, "selenographia: %s\n", err);
    moonmap_fonts(app_datadir());
    splash_step(0.4, _("Leyendo el mapa de la Luna (LRO)…"));
    moonmap_textures(app_datadir());
    splash_step(0.5, _("Leyendo los instrumentos…"));
    snprintf(p, sizeof p, "%s/instruments.json", sl_data_dir());
    sl_instruments_load(p, &a->instr);
    splash_step(0.7, _("Armando la ventana…"));
    build(a);
    sync_toggles(a);
    splash_close();
    gtk_widget_show_all(a->win);
    app_refresh_cards(a);
    refresh_side(a);
    gtk_widget_grab_focus(a->area);
    if (!a->fs.n) sl_message(a, GTK_MESSAGE_WARNING, _("No se encontró la nomenclatura (%s): el mapa sale sin nombres."), p);
    status(a, _("Selenographia %s — F1 muestra las teclas%s"), SL_VERSION,
           a->st.has_site ? "" : _(" · sin sitio: efeméride geocéntrica (Preferencias)"));
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "--open")) {
            char dir[1200];
            if (g_file_test(argv[i + 1], G_FILE_TEST_IS_DIR)) snprintf(dir, sizeof dir, "%s", argv[i + 1]);
            else snprintf(dir, sizeof dir, "%s/observations/%s", sl_data_dir(), argv[i + 1]);
            app_open_obs(a, dir);
            app_refresh_cards(a);
        }
    for (int i = 1; i + 1 < argc; i++) {
        if (!strcmp(argv[i], "--image") && a->obs) set_image(a, atoi(argv[i + 1]) - 1);
        if (!strcmp(argv[i], "--view")) set_view(a, !strcmp(argv[i + 1], "image") ? VIEW_IMAGE : VIEW_MAP);
        if (!strcmp(argv[i], "--date")) { double jd; if (sl_parse_iso(argv[i + 1], &jd)) set_map_jd(a, jd); }
        if (!strcmp(argv[i], "--center")) { int k = sl_features_find(&a->fs, argv[i + 1]); if (k >= 0) select_feature(a, k, 1); }
    }
    gtk_main();
    sl_obs_free(a->obs);
    if (a->img) pm_image_free(a->img);
    moonmap_cache_free(&a->mcache);
    sl_instruments_free(&a->instr);
    sl_features_free(&a->fs);
    g_free(a);
    return 0;
}
