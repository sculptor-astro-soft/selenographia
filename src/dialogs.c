/* Selenographia — diálogos: instrumentos, observación, preferencias, formación, notas, teclas.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior.
 * (Los de instrumentos, observación nueva y notas vienen de Heliographia.) */
#include "about.h"
#include "app.h"
#include "session.h"
#include "version.h"
#include "../core/sltime.h"
#include "i18n.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void sl_message(App *a, GtkMessageType t, const char *fmt, ...)
{
    char s[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s, sizeof s, fmt, ap);
    va_end(ap);
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(a->win), GTK_DIALOG_MODAL, t, GTK_BUTTONS_CLOSE, "%s", s);
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
}

int sl_confirm(App *a, const char *fmt, ...)
{
    char s[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s, sizeof s, fmt, ap);
    va_end(ap);
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(a->win), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION,
                                          GTK_BUTTONS_OK_CANCEL, "%s", s);
    int r = gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_OK;
    gtk_widget_destroy(d);
    return r;
}

void sl_instruments_store(App *a)
{
    char p[1200];
    snprintf(p, sizeof p, "%s/instruments.json", sl_data_dir());
    if (sl_instruments_save(p, &a->instr) != 0) sl_message(a, GTK_MESSAGE_ERROR, _("No se pudo guardar %s"), p);
}

/* ---------- tabla de formulario ---------- */

static GtkWidget *row(GtkWidget *table, int r, const char *label, GtkWidget *w)
{
    GtkWidget *l = gtk_label_new(label);
    gtk_misc_set_alignment(GTK_MISC(l), 1, 0.5);
    gtk_table_attach(GTK_TABLE(table), l, 0, 1, r, r + 1, GTK_FILL, GTK_FILL, 4, 2);
    gtk_table_attach(GTK_TABLE(table), w, 1, 2, r, r + 1, GTK_EXPAND | GTK_FILL, GTK_FILL, 4, 2);
    return w;
}

static GtkWidget *spin(double lo, double hi, double step, int digits)
{
    GtkWidget *s = gtk_spin_button_new_with_range(lo, hi, step);
    gtk_spin_button_set_digits(GTK_SPIN_BUTTON(s), (guint)digits);
    return s;
}

/* ---------- instrumentos ---------- */

typedef struct {
    App *a;
    GtkListStore *store;
    GtkWidget *list, *name, *aperture, *focal, *pixel, *scale, *sw, *sh, *method, *mirror;
    GtkWidget *scale_info;
    int sel;
    int loading;
} InstrDlg;

static void instr_fill_list(InstrDlg *d)
{
    d->loading = 1;
    gtk_list_store_clear(d->store);
    for (int i = 0; i < d->a->instr.n; i++) {
        GtkTreeIter it;
        gtk_list_store_append(d->store, &it);
        gtk_list_store_set(d->store, &it, 0, d->a->instr.v[i].name[0] ? d->a->instr.v[i].name : d->a->instr.v[i].id, 1, i, -1);
    }
    if (d->sel >= 0 && d->sel < d->a->instr.n) {
        GtkTreePath *p = gtk_tree_path_new_from_indices(d->sel, -1);
        gtk_tree_selection_select_path(gtk_tree_view_get_selection(GTK_TREE_VIEW(d->list)), p);
        gtk_tree_path_free(p);
    }
    d->loading = 0;
}

static void instr_update_scale(InstrDlg *d)
{
    SlInstrument t;
    sl_instrument_default(&t);
    t.focal_mm = gtk_spin_button_get_value(GTK_SPIN_BUTTON(d->focal));
    t.pixel_um = gtk_spin_button_get_value(GTK_SPIN_BUTTON(d->pixel));
    t.scale = gtk_spin_button_get_value(GTK_SPIN_BUTTON(d->scale));
    double sc = sl_instrument_scale(&t);
    char s[200];
    if (sc > 0) {
        SlMoon m;
        sl_moon(sl_jd_now(), NULL, &m);
        int w = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(d->sw)), h = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(d->sh));
        if (w > 0 && h > 0)
            snprintf(s, sizeof s, _("%.4f″/px → la Luna mide hoy %.0f px; un cuadro cubre %.1f′ × %.1f′"), sc,
                     2 * m.sd / sc, w * sc / 60, h * sc / 60);
        else snprintf(s, sizeof s, _("%.4f″/px → la Luna mide hoy %.0f px de diámetro"), sc, 2 * m.sd / sc);
    } else snprintf(s, sizeof s, _("escala desconocida: la imagen se ubica con dos o más formaciones"));
    gtk_label_set_text(GTK_LABEL(d->scale_info), s);
}

static void instr_load_form(InstrDlg *d)
{
    d->loading = 1;
    SlInstrument def, *in = &def;
    sl_instrument_default(&def);
    if (d->sel >= 0 && d->sel < d->a->instr.n) in = &d->a->instr.v[d->sel];
    gtk_entry_set_text(GTK_ENTRY(d->name), in->name);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(d->aperture), in->aperture_mm);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(d->focal), in->focal_mm);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(d->pixel), in->pixel_um);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(d->scale), in->scale);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(d->sw), in->sensor_w);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(d->sh), in->sensor_h);
    gtk_combo_box_set_active(GTK_COMBO_BOX(d->method), in->method);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(d->mirror), in->mirror);
    instr_update_scale(d);
    d->loading = 0;
}

static void instr_read_form(InstrDlg *d, SlInstrument *in)
{
    snprintf(in->name, sizeof in->name, "%s", gtk_entry_get_text(GTK_ENTRY(d->name)));
    in->aperture_mm = gtk_spin_button_get_value(GTK_SPIN_BUTTON(d->aperture));
    in->focal_mm = gtk_spin_button_get_value(GTK_SPIN_BUTTON(d->focal));
    in->pixel_um = gtk_spin_button_get_value(GTK_SPIN_BUTTON(d->pixel));
    in->scale = gtk_spin_button_get_value(GTK_SPIN_BUTTON(d->scale));
    in->sensor_w = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(d->sw));
    in->sensor_h = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(d->sh));
    in->method = (SlMethod)gtk_combo_box_get_active(GTK_COMBO_BOX(d->method));
    in->mirror = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(d->mirror));
}

static void instr_selected(GtkTreeSelection *s, InstrDlg *d)
{
    if (d->loading) return;
    GtkTreeModel *m;
    GtkTreeIter it;
    if (!gtk_tree_selection_get_selected(s, &m, &it)) return;
    gtk_tree_model_get(m, &it, 1, &d->sel, -1);
    instr_load_form(d);
}

static void instr_changed(GtkWidget *w, InstrDlg *d)
{
    (void)w;
    if (!d->loading) instr_update_scale(d);
}

void sl_instruments_dialog(App *a)
{
    InstrDlg d = { 0 };
    d.a = a;
    d.sel = a->instr.n ? 0 : -1;
    if (a->obs) for (int i = 0; i < a->instr.n; i++) if (!strcmp(a->instr.v[i].id, a->obs->instrument)) d.sel = i;
    GtkWidget *dlg = gtk_dialog_new_with_buttons(_("Instrumentos"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL, NULL);
    gtk_dialog_add_button(GTK_DIALOG(dlg), _("Nuevo"), 1);
    gtk_dialog_add_button(GTK_DIALOG(dlg), _("Borrar"), 2);
    gtk_dialog_add_button(GTK_DIALOG(dlg), GTK_STOCK_SAVE, 3);
    gtk_dialog_add_button(GTK_DIALOG(dlg), GTK_STOCK_CLOSE, GTK_RESPONSE_CLOSE);
    gtk_window_set_default_size(GTK_WINDOW(dlg), 780, 380);
    GtkWidget *hb = gtk_hbox_new(FALSE, 8);
    gtk_container_set_border_width(GTK_CONTAINER(hb), 6);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dlg))), hb, TRUE, TRUE, 0);

    d.store = gtk_list_store_new(2, G_TYPE_STRING, G_TYPE_INT);
    d.list = gtk_tree_view_new_with_model(GTK_TREE_MODEL(d.store));
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(d.list), FALSE);
    gtk_tree_view_append_column(GTK_TREE_VIEW(d.list),
        gtk_tree_view_column_new_with_attributes("", gtk_cell_renderer_text_new(), "text", 0, NULL));
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(d.list)), "changed", G_CALLBACK(instr_selected), &d);
    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sc), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sc), d.list);
    gtk_widget_set_size_request(sc, 250, -1);
    gtk_box_pack_start(GTK_BOX(hb), sc, FALSE, TRUE, 0);

    GtkWidget *t = gtk_table_new(11, 2, FALSE);
    gtk_box_pack_start(GTK_BOX(hb), t, TRUE, TRUE, 0);
    int r = 0;
    d.name = row(t, r++, _("Nombre"), gtk_entry_new());
    gtk_entry_set_width_chars(GTK_ENTRY(d.name), 36);
    d.aperture = row(t, r++, _("Abertura (mm)"), spin(0, 2000, 1, 0));
    d.focal = row(t, r++, _("Focal (mm)"), spin(0, 50000, 1, 0));
    d.pixel = row(t, r++, _("Píxel (µm)"), spin(0, 50, 0.01, 2));
    d.scale = row(t, r++, _("Escala medida (″/px, 0 = calcular)"), spin(0, 100, 0.0001, 4));
    d.sw = row(t, r++, _("Sensor ancho (px, 0 = no controlar)"), spin(0, 100000, 1, 0));
    d.sh = row(t, r++, _("Sensor alto (px)"), spin(0, 100000, 1, 0));
    d.scale_info = gtk_label_new("");
    gtk_misc_set_alignment(GTK_MISC(d.scale_info), 0, 0.5);
    gtk_table_attach(GTK_TABLE(t), d.scale_info, 1, 2, r, r + 1, GTK_FILL, GTK_FILL, 4, 0); r++;
    d.method = row(t, r++, _("Método"), gtk_combo_box_new_text());
    for (int i = 0; i < SL_METHOD_COUNT; i++)
        gtk_combo_box_append_text(GTK_COMBO_BOX(d.method), sl_method_name((SlMethod)i));
    d.mirror = row(t, r++, "", gtk_check_button_new_with_label(_("Imagen espejada (diagonal)")));
    GtkWidget *note = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(note), _("<small>Con la escala, Selenographia sabe cuánto mide la Luna en la imagen y "
                                          "busca el limbo con ese radio.\nEn afocal o en dibujos la escala no se conoce: "
                                          "se ubican con dos o más formaciones.</small>"));
    gtk_misc_set_alignment(GTK_MISC(note), 0, 0.5);
    gtk_table_attach(GTK_TABLE(t), note, 0, 2, r, r + 1, GTK_FILL, GTK_FILL, 4, 6);
    g_signal_connect(d.focal, "value-changed", G_CALLBACK(instr_changed), &d);
    g_signal_connect(d.pixel, "value-changed", G_CALLBACK(instr_changed), &d);
    g_signal_connect(d.scale, "value-changed", G_CALLBACK(instr_changed), &d);
    g_signal_connect(d.sw, "value-changed", G_CALLBACK(instr_changed), &d);
    g_signal_connect(d.sh, "value-changed", G_CALLBACK(instr_changed), &d);

    instr_fill_list(&d);
    instr_load_form(&d);
    gtk_widget_show_all(dlg);
    for (;;) {
        int resp = gtk_dialog_run(GTK_DIALOG(dlg));
        if (resp == 1) {
            d.sel = -1;
            gtk_tree_selection_unselect_all(gtk_tree_view_get_selection(GTK_TREE_VIEW(d.list)));
            instr_load_form(&d);
            gtk_widget_grab_focus(d.name);
        } else if (resp == 2) {
            if (d.sel < 0) continue;
            if (!sl_confirm(a, _("¿Borrar «%s»?\n\nLas observaciones hechas con él conservan su copia del instrumento."),
                            a->instr.v[d.sel].name))
                continue;
            sl_instruments_remove(&a->instr, a->instr.v[d.sel].id);
            sl_instruments_store(a);
            d.sel = a->instr.n ? 0 : -1;
            instr_fill_list(&d);
            instr_load_form(&d);
        } else if (resp == 3) {
            SlInstrument in;
            if (d.sel >= 0) in = a->instr.v[d.sel];
            else sl_instrument_default(&in);
            instr_read_form(&d, &in);
            if (!in.name[0]) { sl_message(a, GTK_MESSAGE_WARNING, _("Poné un nombre al instrumento.")); continue; }
            if (d.sel < 0) sl_instrument_make_id(&a->instr, in.name, in.id, sizeof in.id);
            SlInstrument *saved = sl_instruments_add(&a->instr, &in);
            sl_instruments_store(a);
            d.sel = (int)(saved - a->instr.v);
            if (a->obs && !a->obs->sealed && !strcmp(a->obs->instrument, in.id)) {
                a->obs->instr = in;
                app_changed(a);
            }
            instr_fill_list(&d);
        } else break;
    }
    gtk_widget_destroy(dlg);
    g_object_unref(d.store);
}

/* ---------- observación nueva y datos de la observación ---------- */

static const char *ANTONIADI[] = { N_("sin dato"), N_("I — perfecto"), N_("II — leves ondulaciones"),
                                   N_("III — moderado"), N_("IV — malo"), N_("V — muy malo") };

static GtkWidget *seeing_combo(int v)
{
    GtkWidget *c = gtk_combo_box_new_text();
    for (int i = 0; i < 6; i++) gtk_combo_box_append_text(GTK_COMBO_BOX(c), _(ANTONIADI[i]));
    gtk_combo_box_set_active(GTK_COMBO_BOX(c), v >= 0 && v <= 5 ? v : 0);
    return c;
}

static void site_text(const App *a, char *s, size_t n)
{
    if (a->st.has_site)
        snprintf(s, n, _("%s (%.4f°, %.4f°) — se cambia en Preferencias"), a->st.site.name[0] ? a->st.site.name : _("sitio"),
                 a->st.site.lat, a->st.site.lon);
    else snprintf(s, n, _("sin sitio: efeméride geocéntrica (Preferencias → Sitio)"));
}

int sl_new_obs_dialog(App *a)
{
    if (!a->instr.n) {
        sl_message(a, GTK_MESSAGE_INFO, _("Primero cargá un instrumento: telescopio y cámara, celular afocal, o el ocular "
                                          "para los dibujos."));
        sl_instruments_dialog(a);
        if (!a->instr.n) return 0;
    }
    GtkWidget *dlg = gtk_dialog_new_with_buttons(_("Observación nueva"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL,
                                                 GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, _("Crear"), GTK_RESPONSE_OK, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(dlg), GTK_RESPONSE_OK);
    GtkWidget *t = gtk_table_new(9, 2, FALSE);
    gtk_container_set_border_width(GTK_CONTAINER(t), 8);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dlg))), t, TRUE, TRUE, 0);
    char now[40], st[200];
    sl_fmt_iso(sl_jd_now(), now, sizeof now, ' ');
    int r = 0;
    GtkWidget *date = row(t, r++, _("Fecha y hora (UT)"), gtk_entry_new());
    gtk_entry_set_text(GTK_ENTRY(date), now);
    gtk_entry_set_activates_default(GTK_ENTRY(date), TRUE);
    GtkWidget *instr = row(t, r++, _("Instrumento"), gtk_combo_box_new_text());
    int act = 0;
    for (int i = 0; i < a->instr.n; i++) {
        gtk_combo_box_append_text(GTK_COMBO_BOX(instr), a->instr.v[i].name);
        if (!strcmp(a->st.instrument, a->instr.v[i].id)) act = i;
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(instr), act);
    GtkWidget *obs = row(t, r++, _("Observador"), gtk_entry_new());
    gtk_entry_set_text(GTK_ENTRY(obs), a->st.observer);
    GtkWidget *target = row(t, r++, _("Zona o formación"), gtk_entry_new());
    if (a->selected >= 0) gtk_entry_set_text(GTK_ENTRY(target), a->fs.f[a->selected].name);
    GtkWidget *seeing = row(t, r++, _("Seeing (Antoniadi)"), seeing_combo(0));
    GtkWidget *transp = row(t, r++, _("Transparencia (1–5, 0 = sin dato)"), spin(0, 5, 1, 0));
    GtkWidget *note = row(t, r++, _("Nota"), gtk_entry_new());
    site_text(a, st, sizeof st);
    GtkWidget *site = row(t, r++, _("Sitio"), gtk_label_new(st));
    gtk_misc_set_alignment(GTK_MISC(site), 0, 0.5);
    GtkWidget *hint = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(hint), _("<small>Una observación usa un solo instrumento. Con otro instrumento el mismo "
                                          "día, creá otra observación.</small>"));
    gtk_table_attach(GTK_TABLE(t), hint, 0, 2, r, r + 1, GTK_FILL, GTK_FILL, 4, 6);
    gtk_widget_show_all(dlg);
    int made = 0;
    while (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_OK) {
        double jd;
        if (!sl_parse_iso(gtk_entry_get_text(GTK_ENTRY(date)), &jd)) {
            sl_message(a, GTK_MESSAGE_WARNING, _("Fecha inválida. Usá 2026-12-01 23:30 (hora universal)."));
            continue;
        }
        int i = gtk_combo_box_get_active(GTK_COMBO_BOX(instr));
        if (i < 0) continue;
        snprintf(a->st.observer, sizeof a->st.observer, "%s", gtk_entry_get_text(GTK_ENTRY(obs)));
        snprintf(a->st.instrument, sizeof a->st.instrument, "%s", a->instr.v[i].id);
        settings_save(&a->st);
        SlObs *o = sl_obs_new(sl_data_dir(), jd, &a->instr.v[i], a->st.observer, a->st.has_site ? &a->st.site : NULL);
        snprintf(o->target, sizeof o->target, "%s", gtk_entry_get_text(GTK_ENTRY(target)));
        o->seeing = gtk_combo_box_get_active(GTK_COMBO_BOX(seeing));
        o->transparency = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(transp));
        snprintf(o->note, sizeof o->note, "%s", gtk_entry_get_text(GTK_ENTRY(note)));
        char err[256];
        if (sl_save(o, &a->fs, err, sizeof err) != 0) {
            sl_message(a, GTK_MESSAGE_ERROR, _("No se pudo crear la observación: %s"), err);
            sl_obs_free(o);
            continue;
        }
        char dir[1024];
        snprintf(dir, sizeof dir, "%s", o->dir);
        sl_obs_free(o);
        gtk_widget_destroy(dlg);
        dlg = NULL;
        app_open_obs(a, dir);
        app_refresh_cards(a);
        made = 1;
        break;
    }
    if (dlg) gtk_widget_destroy(dlg);
    return made;
}

void sl_obs_dialog(App *a)
{
    SlObs *o = a->obs;
    if (!o) return;
    if (o->sealed) { sl_message(a, GTK_MESSAGE_INFO, _("La observación está sellada: solo se agregan notas (A).")); return; }
    GtkWidget *dlg = gtk_dialog_new_with_buttons(_("Datos de la observación"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL,
                                                 GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, GTK_STOCK_OK, GTK_RESPONSE_OK, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(dlg), GTK_RESPONSE_OK);
    GtkWidget *t = gtk_table_new(8, 2, FALSE);
    gtk_container_set_border_width(GTK_CONTAINER(t), 8);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dlg))), t, TRUE, TRUE, 0);
    char d[40];
    sl_fmt_iso(o->jd, d, sizeof d, ' ');
    int r = 0;
    GtkWidget *date = row(t, r++, _("Fecha y hora (UT)"), gtk_entry_new());
    gtk_entry_set_text(GTK_ENTRY(date), d);
    GtkWidget *dur = row(t, r++, _("Duración (min)"), spin(0, 1440, 5, 0));
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(dur), o->duration_min);
    GtkWidget *obs = row(t, r++, _("Observador"), gtk_entry_new());
    gtk_entry_set_text(GTK_ENTRY(obs), o->observer);
    GtkWidget *target = row(t, r++, _("Zona o formación"), gtk_entry_new());
    gtk_entry_set_text(GTK_ENTRY(target), o->target);
    GtkWidget *seeing = row(t, r++, _("Seeing (Antoniadi)"), seeing_combo(o->seeing));
    GtkWidget *transp = row(t, r++, _("Transparencia (1–5, 0 = sin dato)"), spin(0, 5, 1, 0));
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(transp), o->transparency);
    GtkWidget *tv = gtk_text_view_new();
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(tv), GTK_WRAP_WORD);
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv)), o->note, -1);
    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sc), GTK_SHADOW_IN);
    gtk_widget_set_size_request(sc, 380, 110);
    gtk_container_add(GTK_CONTAINER(sc), tv);
    row(t, r++, _("Notas"), sc);
    gtk_widget_show_all(dlg);
    while (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_OK) {
        double jd;
        if (!sl_parse_iso(gtk_entry_get_text(GTK_ENTRY(date)), &jd)) {
            sl_message(a, GTK_MESSAGE_WARNING, _("Fecha inválida. Usá 2026-12-01 23:30 (hora universal)."));
            continue;
        }
        o->jd = jd;
        o->duration_min = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(dur));
        snprintf(o->observer, sizeof o->observer, "%s", gtk_entry_get_text(GTK_ENTRY(obs)));
        snprintf(o->target, sizeof o->target, "%s", gtk_entry_get_text(GTK_ENTRY(target)));
        o->seeing = gtk_combo_box_get_active(GTK_COMBO_BOX(seeing));
        o->transparency = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(transp));
        GtkTextBuffer *b = gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv));
        GtkTextIter s, e;
        gtk_text_buffer_get_bounds(b, &s, &e);
        char *txt = gtk_text_buffer_get_text(b, &s, &e, FALSE);
        snprintf(o->note, sizeof o->note, "%s", txt ? txt : "");
        g_free(txt);
        /* La hora cambia la efeméride: las imágenes sin hora propia se reubican. */
        for (int i = 0; i < o->nimages; i++) {
            char m[256];
            if (o->images[i].nties) sl_image_locate(o, &o->images[i], &a->fs, 0, m, sizeof m);
        }
        app_changed(a);
        app_refresh_cards(a);
        break;
    }
    gtk_widget_destroy(dlg);
}

/* ---------- preferencias ---------- */

void sl_prefs_dialog(App *a)
{
    Settings *s = &a->st;
    GtkWidget *dlg = gtk_dialog_new_with_buttons(_("Preferencias"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL,
                                                 GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, GTK_STOCK_OK, GTK_RESPONSE_OK, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(dlg), GTK_RESPONSE_OK);
    GtkWidget *t = gtk_table_new(12, 2, FALSE);
    gtk_container_set_border_width(GTK_CONTAINER(t), 10);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dlg))), t, TRUE, TRUE, 0);
    int r = 0;
    GtkWidget *n = gtk_radio_button_new_with_mnemonic(NULL, _("_Norte arriba"));
    GtkWidget *sth = gtk_radio_button_new_with_mnemonic_from_widget(GTK_RADIO_BUTTON(n), _("_Sur arriba (hemisferio sur)"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(s->south_up ? sth : n), TRUE);
    GtkWidget *hb = gtk_hbox_new(FALSE, 10);
    gtk_box_pack_start(GTK_BOX(hb), n, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hb), sth, FALSE, FALSE, 0);
    row(t, r++, _("Orientación por defecto:"), hb);
    GtkWidget *mir = row(t, r++, "", gtk_check_button_new_with_mnemonic(_("_Espejo Este-Oeste (diagonal)")));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(mir), s->mirror);
    GtkWidget *obs = row(t, r++, _("Observador por defecto:"), gtk_entry_new());
    gtk_entry_set_text(GTK_ENTRY(obs), s->observer);
    GtkWidget *use = row(t, r++, _("Sitio:"), gtk_check_button_new_with_mnemonic(
        _("_Usar el sitio (libración, semidiámetro y altura desde el lugar)")));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(use), s->has_site);
    GtkWidget *sname = row(t, r++, _("Nombre del sitio:"), gtk_entry_new());
    gtk_entry_set_text(GTK_ENTRY(sname), s->site.name);
    GtkWidget *lat = row(t, r++, _("Latitud (°, + Norte):"), spin(-90, 90, 0.0001, 4));
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(lat), s->site.lat);
    GtkWidget *lon = row(t, r++, _("Longitud (°, + Este):"), spin(-180, 180, 0.0001, 4));
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(lon), s->site.lon);
    GtkWidget *alt = row(t, r++, _("Altura (m):"), spin(-500, 6000, 1, 0));
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(alt), s->site.alt_m);
    GtkWidget *spl = row(t, r++, "", gtk_check_button_new_with_mnemonic(_("Mostrar la _presentación al iniciar")));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(spl), s->splash);
    GtkWidget *thm = row(t, r++, "", gtk_check_button_new_with_mnemonic(_("Tema «Clásico _Unix» (Motif / NeXT)")));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(thm), s->classic_theme);
    GtkWidget *lang = row(t, r++, _("Idioma:"), i18n_combo_new());
    GtkWidget *hint = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(hint), _("<small>Las longitudes al Oeste son negativas (Montevideo: −34.90, −56.17).\n"
                                          "El idioma es el mismo para todas las apps de Sculptor Astro Soft.</small>"));
    gtk_misc_set_alignment(GTK_MISC(hint), 0, 0.5);
    gtk_table_attach(GTK_TABLE(t), hint, 0, 2, r, r + 1, GTK_FILL, GTK_FILL, 4, 6);
    gtk_widget_show_all(dlg);
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_OK) {
        s->south_up = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(sth));
        s->mirror = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(mir));
        snprintf(s->observer, sizeof s->observer, "%s", gtk_entry_get_text(GTK_ENTRY(obs)));
        s->has_site = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(use));
        snprintf(s->site.name, sizeof s->site.name, "%s", gtk_entry_get_text(GTK_ENTRY(sname)));
        s->site.lat = gtk_spin_button_get_value(GTK_SPIN_BUTTON(lat));
        s->site.lon = gtk_spin_button_get_value(GTK_SPIN_BUTTON(lon));
        s->site.alt_m = gtk_spin_button_get_value(GTK_SPIN_BUTTON(alt));
        s->splash = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(spl));
        int theme = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(thm));
        int theme_changed = theme != s->classic_theme;
        s->classic_theme = theme;
        settings_save(s);
        if (theme_changed) app_apply_theme(a);
        if (i18n_combo_apply(lang)) i18n_restart_notice(GTK_WINDOW(dlg));
        app_settings_changed(a);
    }
    gtk_widget_destroy(dlg);
}

/* ---------- ¿qué formación es? ---------- */

typedef struct {
    App *a;
    GtkListStore *store;
    GtkWidget *entry, *list;
    const int *suggest;
    int nsuggest;
} FeatDlg;

static void feat_fill(FeatDlg *d)
{
    gtk_list_store_clear(d->store);
    const char *q = gtk_entry_get_text(GTK_ENTRY(d->entry));
    int idx[200], n;
    if (q[0]) n = sl_features_search(&d->a->fs, q, idx, 200);
    else {
        n = d->nsuggest < 200 ? d->nsuggest : 200;
        for (int i = 0; i < n; i++) idx[i] = d->suggest[i];
    }
    for (int i = 0; i < n; i++) {
        const SlFeature *f = &d->a->fs.f[idx[i]];
        char s[256];
        snprintf(s, sizeof s, "%s  <small>%s, %.0f km, %+.1f° %+.1f°</small>", f->name, sl_ftype_name(f->type), f->diam,
                 f->lat, f->lon);
        GtkTreeIter it;
        gtk_list_store_append(d->store, &it);
        gtk_list_store_set(d->store, &it, 0, s, 1, idx[i], -1);
    }
    GtkTreePath *p = gtk_tree_path_new_first();
    gtk_tree_selection_select_path(gtk_tree_view_get_selection(GTK_TREE_VIEW(d->list)), p);
    gtk_tree_path_free(p);
}

static void feat_changed(GtkEditable *e, FeatDlg *d) { (void)e; feat_fill(d); }

static void feat_activated(GtkTreeView *tv, GtkTreePath *p, GtkTreeViewColumn *c, GtkWidget *dlg)
{
    (void)tv; (void)p; (void)c;
    gtk_dialog_response(GTK_DIALOG(dlg), GTK_RESPONSE_OK);
}

int sl_feature_dialog(App *a, const int *suggest, int nsuggest)
{
    FeatDlg d = { a, NULL, NULL, NULL, suggest, nsuggest };
    GtkWidget *dlg = gtk_dialog_new_with_buttons(_("¿Qué formación es?"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL,
                                                 GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL, GTK_STOCK_OK, GTK_RESPONSE_OK, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(dlg), GTK_RESPONSE_OK);
    gtk_window_set_default_size(GTK_WINDOW(dlg), 460, 380);
    GtkWidget *vb = gtk_vbox_new(FALSE, 6);
    gtk_container_set_border_width(GTK_CONTAINER(vb), 8);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dlg))), vb, TRUE, TRUE, 0);
    GtkWidget *l = gtk_label_new(nsuggest ? _("Las más cercanas al clic; escribí para buscar otra (también en inglés):")
                                          : _("Escribí el nombre (Copernicus, Plato, Mare Crisium…):"));
    gtk_misc_set_alignment(GTK_MISC(l), 0, 0.5);
    gtk_box_pack_start(GTK_BOX(vb), l, FALSE, FALSE, 0);
    d.entry = gtk_entry_new();
    gtk_entry_set_activates_default(GTK_ENTRY(d.entry), TRUE);
    gtk_box_pack_start(GTK_BOX(vb), d.entry, FALSE, FALSE, 0);
    d.store = gtk_list_store_new(2, G_TYPE_STRING, G_TYPE_INT);
    d.list = gtk_tree_view_new_with_model(GTK_TREE_MODEL(d.store));
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(d.list), FALSE);
    gtk_tree_view_append_column(GTK_TREE_VIEW(d.list),
        gtk_tree_view_column_new_with_attributes("", gtk_cell_renderer_text_new(), "markup", 0, NULL));
    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sc), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sc), d.list);
    gtk_box_pack_start(GTK_BOX(vb), sc, TRUE, TRUE, 0);
    g_signal_connect(d.entry, "changed", G_CALLBACK(feat_changed), &d);
    g_signal_connect(d.list, "row-activated", G_CALLBACK(feat_activated), dlg);
    feat_fill(&d);
    gtk_widget_show_all(dlg);
    int res = -1;
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_OK) {
        GtkTreeModel *m;
        GtkTreeIter it;
        if (gtk_tree_selection_get_selected(gtk_tree_view_get_selection(GTK_TREE_VIEW(d.list)), &m, &it))
            gtk_tree_model_get(m, &it, 1, &res, -1);
        else {
            int k = sl_features_find(&a->fs, gtk_entry_get_text(GTK_ENTRY(d.entry)));
            if (k >= 0) res = k;
        }
    }
    gtk_widget_destroy(dlg);
    g_object_unref(d.store);
    return res;
}

/* ---------- nota ---------- */

void sl_note_dialog(App *a)
{
    if (!a->obs) return;
    GtkWidget *dlg = gtk_dialog_new_with_buttons(a->obs->sealed ? _("Nota agregada después del sello") : _("Nota de la observación"),
                                                 GTK_WINDOW(a->win), GTK_DIALOG_MODAL, GTK_STOCK_CANCEL,
                                                 GTK_RESPONSE_CANCEL, GTK_STOCK_ADD, GTK_RESPONSE_OK, NULL);
    gtk_window_set_default_size(GTK_WINDOW(dlg), 460, 220);
    GtkWidget *tv = gtk_text_view_new();
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(tv), GTK_WRAP_WORD);
    GtkWidget *sc = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sc), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(sc), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(sc), tv);
    gtk_container_set_border_width(GTK_CONTAINER(sc), 6);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dlg))), sc, TRUE, TRUE, 0);
    gtk_widget_show_all(dlg);
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_OK) {
        GtkTextBuffer *b = gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv));
        GtkTextIter s, e;
        gtk_text_buffer_get_bounds(b, &s, &e);
        char *txt = gtk_text_buffer_get_text(b, &s, &e, FALSE);
        if (txt && txt[0] && sl_obs_add_note(a->obs, txt) == 0) {
            app_changed(a);
            app_refresh_cards(a);
        }
        g_free(txt);
    }
    gtk_widget_destroy(dlg);
}

/* ---------- teclas y acerca de ---------- */

void sl_keys_dialog(App *a)
{
    static const char *K[][2] = {
        { "1 / 2", N_("vista Mapa / Imagen") },
        { "H", N_("el mapa ahora (hora actual)") },
        { "[ / ]", N_("una hora antes / después") }, { "{ / }", N_("un día antes / después") },
        { "S", N_("norte o sur arriba") }, { "E", N_("espejo Este-Oeste (diagonal)") },
        { "G", N_("grilla selenográfica") }, { "T", N_("terminador") }, { "K", N_("contornos de cráteres") },
        { "B", N_("nombres") }, { "R", N_("Luna realista (LRO) o esquemática") }, { "/", N_("buscar una formación") },
        { "+ / − / 0", N_("acercar / alejar / todo; la rueda también acerca") }, { N_("Flechas"), N_("mover") },
        { "N", N_("observación nueva") }, { "I / D", N_("importar imágenes / dibujos") },
        { N_("Tab / Mayús+Tab"), N_("imagen siguiente / anterior") },
        { "L", N_("buscar el limbo (radio fijo de la efeméride)") },
        { "M", N_("marcar una formación en la imagen (clic, y elegir el nombre)") },
        { N_("clic derecho"), N_("en la imagen: quitar la marca más cercana") },
        { "C", N_("sellar (cerrar) la observación") }, { "A", N_("agregar una nota") },
        { N_("V / F12"), N_("visión nocturna") }, { N_("P / F11"), N_("pantalla completa") },
        { N_("Esc"), N_("salir del modo marcar o de la pantalla completa") }, { "Ctrl+Q", N_("salir") },
    };
    GString *s = g_string_new("");
    for (size_t i = 0; i < sizeof K / sizeof *K; i++)
        g_string_append_printf(s, "<tt><b>%-16s</b></tt> %s\n", _(K[i][0]), _(K[i][1]));
    g_string_append(s, _("\nLas teclas de una letra no actúan mientras se escribe en un campo."));
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(a->win), GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_CLOSE, NULL);
    gtk_window_set_title(GTK_WINDOW(d), _("Teclas"));
    gtk_message_dialog_set_markup(GTK_MESSAGE_DIALOG(d), s->str);
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    g_string_free(s, TRUE);
}

/* La guía de uso: docs/ayuda/<idioma>.txt, metida en el programa por tools/make_help.sh. */
#include "help_text.h"
void sl_help_dialog(App *a) { help_show(GTK_WINDOW(a->win), HELP_DOCS); }

void sl_about_dialog(App *a)
{
    const AboutText t = { "selenographia", "Selenographia", SL_VERSION,
        "Lunar observing log, relief along the terminator and librations",
        _("Efeméride lunar local con libración y terminador, nombres IAU sobre la Luna y sobre las propias "
                 "imágenes, y fichas de observación.\n"
                 "\n"
                 "Efeméride según J. Meeus, Astronomical Algorithms (caps. 47, 48 y 53). Nomenclatura: Gazetteer of "
                 "Planetary Nomenclature, IAU WGPSN / USGS (dominio público). Núcleo FITS de Photometria; limbo de "
                 "Heliographia.") };
    about_show(GTK_WINDOW(a->win), &t, NULL, NULL, NULL);
}
