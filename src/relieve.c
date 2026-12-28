/* Selenographia — el relieve fino: las zonas de 64 y 128 px/grado de la versión «relieve» en GitHub.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior.
 *
 * Dos formas de tenerlas, a elección del usuario:
 *   - bajarlas a demanda: después de cada dibujo completo, las zonas que faltaron en la vista se bajan con curl, de
 *     a una, en un hilo; se comprueban con el tamaño y el SHA-256 de zonas.txt y el mapa se vuelve a dibujar. Se
 *     pregunta una vez antes de usar la red (Preferencias → Relieve fino para cambiarlo).
 *   - instalar un paquete (relieve-064.zip o relieve-128.zip) sin dar red al programa: se eligen en el diálogo y se
 *     copian las zonas a la carpeta del usuario.
 * Solo se piden archivos públicos: no se envía nada del usuario. */
#include "app.h"
#include "i18n.h"
#include "../core/slz.h"

#include <glib/gstdio.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include "../core/sas_compat.h"

#define RELIEVE_URL "https://github.com/sculptor-astro-soft/selenographia/releases/download/relieve/"
#define RELIEVE_PAGE "https://github.com/sculptor-astro-soft/selenographia/releases/tag/relieve"

static GMutex LOCK;
static GQueue *QUEUE;            /* nombres por bajar */
static GHashTable *SEEN;         /* pedidos en esta sesión (bajados, en cola o fallidos) */
static GHashTable *SUMS;         /* nombre → "tamaño sha256" de zonas.txt */
static GThread *WORKER;
static int FAILED, DONE;
static App *APP;

/* ---------- zonas.txt y la comprobación ---------- */

static int fetch(const char *url, const char *dest)
{
    char *tmp = g_strconcat(dest, ".part", NULL);
    char *argv[] = { "curl", "-fsSL", "--retry", "3", "--connect-timeout", "20", "--max-time", "600",
                     "-A", "Selenographia", "-o", tmp, (char *)url, NULL };
    int r = sas_run(argv);
    if (r == 0) r = g_rename(tmp, dest) == 0 ? 0 : -1;
    else g_remove(tmp);
    g_free(tmp);
    return r;
}

static void load_sums(const char *dir)
{
    if (SUMS) return;
    char *p = g_build_filename(dir, "zonas.txt", NULL), *txt = NULL;
    if (!g_file_get_contents(p, &txt, NULL, NULL)) {
        char *url = g_strconcat(RELIEVE_URL, "zonas.txt", NULL);
        if (fetch(url, p) == 0) g_file_get_contents(p, &txt, NULL, NULL);
        g_free(url);
    }
    g_free(p);
    if (!txt) return;
    SUMS = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    char **lines = g_strsplit(txt, "\n", -1);
    for (char **l = lines; *l; l++) {
        char name[64], sha[80];
        long size;
        if (sscanf(*l, "%63s %ld %79s", name, &size, sha) == 3)
            g_hash_table_insert(SUMS, g_strdup(name), g_strdup_printf("%ld %s", size, sha));
    }
    g_strfreev(lines);
    g_free(txt);
}

/* El archivo es una zona SLZ1 sana y, si hay zonas.txt, coincide con él. */
static int zone_ok(const char *name, const char *path)
{
    gchar *buf = NULL;
    gsize len = 0;
    if (!g_file_get_contents(path, &buf, &len, NULL)) return 0;
    int ok = 1;
    const char *sum = SUMS ? g_hash_table_lookup(SUMS, name) : NULL;
    if (sum) {
        char *sha = g_compute_checksum_for_data(G_CHECKSUM_SHA256, (const guchar *)buf, len);
        long size = atol(sum);
        ok = (long)len == size && !strcmp(strchr(sum, ' ') + 1, sha);
        g_free(sha);
    }
    if (ok) {
        SlzGrid g;
        char err[200];
        ok = slz_decode((const unsigned char *)buf, len, &g, err, sizeof err) == 0;
        slz_free(&g);
    }
    g_free(buf);
    return ok;
}

/* ---------- el hilo que baja ---------- */

static gboolean got_zone(gpointer p)
{
    (void)p;
    moonmap_relief_rescan();
    if (APP && APP->area) gtk_widget_queue_draw(APP->area);
    return FALSE;
}

static gboolean worker_done(gpointer p)
{
    (void)p;
    if (WORKER) g_thread_join(WORKER);
    WORKER = NULL;
    if (APP && APP->statusbar) {
        char s[200];
        if (FAILED) snprintf(s, sizeof s, _("Relieve fino: %d zonas bajadas, %d no se pudieron bajar"), DONE, FAILED);
        else snprintf(s, sizeof s, _("Relieve fino: %d zonas bajadas"), DONE);
        gtk_statusbar_pop(GTK_STATUSBAR(APP->statusbar), 2);
        gtk_statusbar_push(GTK_STATUSBAR(APP->statusbar), 2, s);
    }
    /* Si mientras tanto se pidió algo más, se sigue. */
    g_mutex_lock(&LOCK);
    int more = QUEUE && !g_queue_is_empty(QUEUE);
    g_mutex_unlock(&LOCK);
    if (more) relieve_after_draw(APP);
    return FALSE;
}

static gpointer worker(gpointer p)
{
    char *dir = p;
    g_mkdir_with_parents(dir, 0755);
    load_sums(dir);
    for (;;) {
        g_mutex_lock(&LOCK);
        char *name = g_queue_pop_head(QUEUE);
        g_mutex_unlock(&LOCK);
        if (!name) break;
        char *dest = g_build_filename(dir, name, NULL), *url = g_strconcat(RELIEVE_URL, name, NULL);
        if (fetch(url, dest) == 0 && zone_ok(name, dest)) {
            DONE++;
            g_idle_add(got_zone, NULL);
        } else {
            g_remove(dest);
            FAILED++;
        }
        g_free(dest);
        g_free(url);
        g_free(name);
    }
    g_free(dir);
    g_idle_add(worker_done, NULL);
    return NULL;
}

static void start_worker(void)
{
    if (WORKER || !moonmap_relief_dir()) return;
    WORKER = g_thread_new("relieve", worker, g_strdup(moonmap_relief_dir()));
}

static int enqueue_missing(void)
{
    RlZone miss[96];
    int n = moonmap_relief_missing(miss, 96), added = 0;
    if (n > 96) n = 96;
    if (!SEEN) SEEN = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
    g_mutex_lock(&LOCK);
    if (!QUEUE) QUEUE = g_queue_new();
    for (int i = 0; i < n; i++) {
        char nm[40];
        relief_zone_name(miss[i], nm, sizeof nm);
        if (g_hash_table_contains(SEEN, nm)) continue;
        g_hash_table_add(SEEN, g_strdup(nm));
        /* Primero las de la vista (vienen primero en la lista), después las del margen para las sombras. */
        g_queue_push_tail(QUEUE, g_strdup(nm));
        added++;
    }
    g_mutex_unlock(&LOCK);
    return added;
}

/* ---------- el permiso ---------- */

static int ask_permission(App *a)
{
    GtkWidget *d = gtk_message_dialog_new(GTK_WINDOW(a->win), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION, GTK_BUTTONS_NONE,
                                          "%s", _("¿Bajar el relieve fino de esta zona?"));
    gtk_message_dialog_format_secondary_text(
        GTK_MESSAGE_DIALOG(d), "%s",
        _("Para ver las sombras y el relieve en detalle, Selenographia puede bajar de internet las zonas que hagan "
          "falta (de un cuarto a un megabyte y medio cada una), de la versión «relieve» de su repositorio en GitHub. Solo se "
          "piden esos archivos: no se envía nada tuyo.\n\n"
          "Si preferís no darle red al programa, podés instalar el paquete entero desde Preferencias → Relieve fino. "
          "Sin las zonas, el mapa usa el relieve de toda la Luna que viene con el programa."));
    gtk_dialog_add_buttons(GTK_DIALOG(d), _("_No, gracias"), GTK_RESPONSE_NO, _("_Bajar cuando haga falta"),
                           GTK_RESPONSE_YES, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(d), GTK_RESPONSE_YES);
    int r = gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    if (r != GTK_RESPONSE_YES && r != GTK_RESPONSE_NO) return 0;   /* cerrado sin elegir: se vuelve a preguntar */
    a->st.relief_net = r == GTK_RESPONSE_YES ? 1 : 2;
    settings_save(&a->st);
    return a->st.relief_net == 1;
}

static gboolean ask_later(gpointer p)
{
    App *a = p;
    if (ask_permission(a) && enqueue_missing()) start_worker();
    return FALSE;
}

void relieve_after_draw(App *a)
{
    APP = a;
    if (!moonmap_relief() || moonmap_relief_missing(NULL, 0) == 0 || a->st.relief_net == 2) return;
    if (a->st.relief_net == 0) {
        if (a->relief_asked) return;
        a->relief_asked = 1;
        g_idle_add(ask_later, a);   /* fuera del dibujo */
        return;
    }
    if (enqueue_missing() || (QUEUE && !g_queue_is_empty(QUEUE))) start_worker();
}

/* ---------- instalar un paquete .zip (sin red) ---------- */

static unsigned r16(const unsigned char *p) { return p[0] | (unsigned)p[1] << 8; }
static unsigned long r32(const unsigned char *p)
{
    return p[0] | (unsigned long)p[1] << 8 | (unsigned long)p[2] << 16 | (unsigned long)p[3] << 24;
}

/* Copia a dir las zonas z???_*.slz de un zip (guardadas o comprimidas con deflate). Devuelve cuántas, −1 si el
 * archivo no es un zip, −2 si no se pudo abrir. */
static int install_zip(const char *zip, const char *dir, int *bad)
{
    FILE *f = fopen(zip, "rb");
    if (!f) return -2;
    fseek(f, 0, SEEK_END);
    long size = ftell(f), tail = size < 66000 ? size : 66000;
    unsigned char *t = malloc((size_t)tail);
    fseek(f, size - tail, SEEK_SET);
    if (!t || fread(t, 1, (size_t)tail, f) != (size_t)tail) {
        free(t);
        fclose(f);
        return -1;
    }
    long eocd = -1;
    for (long i = tail - 22; i >= 0; i--)
        if (r32(t + i) == 0x06054b50UL) {
            eocd = i;
            break;
        }
    if (eocd < 0) {
        free(t);
        fclose(f);
        return -1;
    }
    unsigned n = r16(t + eocd + 10);
    unsigned long cdsize = r32(t + eocd + 12), cdoff = r32(t + eocd + 16);
    free(t);
    unsigned char *cd = malloc(cdsize ? cdsize : 1);
    fseek(f, (long)cdoff, SEEK_SET);
    if (!cd || fread(cd, 1, cdsize, f) != cdsize) {
        free(cd);
        fclose(f);
        return -1;
    }
    g_mkdir_with_parents(dir, 0755);
    int count = 0;
    unsigned long p = 0;
    for (unsigned e = 0; e < n && p + 46 <= cdsize && r32(cd + p) == 0x02014b50UL; e++) {
        unsigned method = r16(cd + p + 10), nl = r16(cd + p + 28), xl = r16(cd + p + 30), cl = r16(cd + p + 32);
        unsigned long csz = r32(cd + p + 20), usz = r32(cd + p + 24), loff = r32(cd + p + 42);
        char name[128] = "";
        const char *full = (const char *)cd + p + 46;
        const char *base = full;
        for (unsigned k = 0; k < nl; k++)
            if (full[k] == '/' || full[k] == '\\') base = full + k + 1;
        unsigned bl = (unsigned)(full + nl - base);
        if (bl < sizeof name) {
            memcpy(name, base, bl);
            name[bl] = 0;
        }
        p += 46 + nl + xl + cl;
        if (strlen(name) < 8 || name[0] != 'z' || !g_str_has_suffix(name, ".slz") || usz > (64UL << 20)) continue;
        unsigned char lh[30];
        fseek(f, (long)loff, SEEK_SET);
        if (fread(lh, 1, 30, f) != 30 || r32(lh) != 0x04034b50UL) continue;
        fseek(f, (long)(loff + 30 + r16(lh + 26) + r16(lh + 28)), SEEK_SET);
        unsigned char *c = malloc(csz ? csz : 1), *u = malloc(usz ? usz : 1);
        int ok = c && u && fread(c, 1, csz, f) == csz;
        if (ok && method == 8) {
            z_stream zs = { 0 };
            zs.next_in = c;
            zs.avail_in = (uInt)csz;
            zs.next_out = u;
            zs.avail_out = (uInt)usz;
            ok = inflateInit2(&zs, -MAX_WBITS) == Z_OK && inflate(&zs, Z_FINISH) == Z_STREAM_END && zs.total_out == usz;
            inflateEnd(&zs);
        } else if (ok && method == 0 && csz == usz) {
            memcpy(u, c, usz);
        } else {
            ok = 0;
        }
        if (ok) {
            SlzGrid g;
            char err[200];
            ok = slz_decode(u, usz, &g, err, sizeof err) == 0;
            slz_free(&g);
        }
        if (ok) {
            char *dest = g_build_filename(dir, name, NULL);
            ok = g_file_set_contents(dest, (const gchar *)u, (gssize)usz, NULL);
            g_free(dest);
        }
        if (ok) count++;
        else if (bad) (*bad)++;
        free(c);
        free(u);
    }
    free(cd);
    fclose(f);
    return count;
}

/* ---------- el diálogo ---------- */

static int count_zones(const char *dir, const char *prefix)
{
    int n = 0;
    GDir *d = dir ? g_dir_open(dir, 0, NULL) : NULL;
    if (!d) return 0;
    const char *e;
    while ((e = g_dir_read_name(d)))
        if (g_str_has_prefix(e, prefix) && g_str_has_suffix(e, ".slz")) n++;
    g_dir_close(d);
    return n;
}

static void status_text(GtkWidget *label)
{
    const char *dir = moonmap_relief_dir();
    char *sys = g_build_filename(app_datadir(), "moon", "relieve", NULL);
    int n64 = count_zones(dir, "z064_") + count_zones(sys, "z064_");
    int n128 = count_zones(dir, "z128_") + count_zones(sys, "z128_");
    char *s = g_strdup_printf(_("Zonas instaladas: %d de 360 a 64 px/grado y %d de 360 a 128 px/grado.\n"
                                "Carpeta: %s"),
                              n64, n128, dir ? dir : "—");
    gtk_label_set_text(GTK_LABEL(label), s);
    g_free(s);
    g_free(sys);
}

static void on_install(GtkButton *b, gpointer label)
{
    GtkWidget *top = gtk_widget_get_toplevel(GTK_WIDGET(b));
    GtkWidget *fc = gtk_file_chooser_dialog_new(_("Instalar un paquete de relieve"), GTK_WINDOW(top),
                                                GTK_FILE_CHOOSER_ACTION_OPEN, GTK_STOCK_CANCEL, GTK_RESPONSE_CANCEL,
                                                GTK_STOCK_OPEN, GTK_RESPONSE_ACCEPT, NULL);
    GtkFileFilter *ff = gtk_file_filter_new();
    gtk_file_filter_set_name(ff, _("Paquetes de relieve (relieve-*.zip)"));
    gtk_file_filter_add_pattern(ff, "*.zip");
    gtk_file_filter_add_pattern(ff, "*.ZIP");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(fc), ff);
    /* El paquete se baja con el navegador: se empieza por Descargas (o por la carpeta personal). */
    const char *dl = g_get_user_special_dir(G_USER_DIRECTORY_DOWNLOAD);
    gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(fc),
                                        dl && g_file_test(dl, G_FILE_TEST_IS_DIR) ? dl : g_get_home_dir());
    if (gtk_dialog_run(GTK_DIALOG(fc)) == GTK_RESPONSE_ACCEPT) {
        char *zip = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(fc));
        gtk_widget_destroy(fc);
        fc = NULL;
        GdkCursor *cur = gdk_cursor_new(GDK_WATCH);
        gdk_window_set_cursor(top->window, cur);
        while (gtk_events_pending()) gtk_main_iteration();
        int bad = 0, n = install_zip(zip, moonmap_relief_dir(), &bad);
        gdk_window_set_cursor(top->window, NULL);
        gdk_cursor_unref(cur);
        moonmap_relief_rescan();
        if (APP && APP->area) gtk_widget_queue_draw(APP->area);
        status_text(label);
        GtkWidget *m;
        char *base = g_path_get_basename(zip);
        if (n == -2)
            m = gtk_message_dialog_new(GTK_WINDOW(top), GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE,
                                       _("No se pudo abrir %s."), base);
        else if (n < 0)
            m = gtk_message_dialog_new(GTK_WINDOW(top), GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE,
                                       _("%s no es un archivo zip."), base);
        else if (bad)
            m = gtk_message_dialog_new(GTK_WINDOW(top), GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING, GTK_BUTTONS_CLOSE,
                                       _("Se instalaron %d zonas; %d estaban dañadas y se saltearon."), n, bad);
        else
            m = gtk_message_dialog_new(GTK_WINDOW(top), GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_CLOSE,
                                       _("Se instalaron %d zonas."), n);
        gtk_dialog_run(GTK_DIALOG(m));
        gtk_widget_destroy(m);
        g_free(base);
        g_free(zip);
    }
    if (fc) gtk_widget_destroy(fc);
}

void relieve_dialog(App *a)
{
    APP = a;
    GtkWidget *d = gtk_dialog_new_with_buttons(_("Relieve fino"), GTK_WINDOW(a->win), GTK_DIALOG_MODAL,
                                               GTK_STOCK_CLOSE, GTK_RESPONSE_CLOSE, NULL);
    GtkWidget *box = gtk_vbox_new(FALSE, 8);
    gtk_container_set_border_width(GTK_CONTAINER(box), 12);
    gtk_box_pack_start(GTK_BOX(GTK_DIALOG(d)->vbox), box, TRUE, TRUE, 0);
    GtkWidget *intro = gtk_label_new(
        _("El relieve de toda la Luna (16 px/grado, unos 2 km) viene con el programa. Para acercarse con sombras y "
          "detalle hacen falta las zonas de 64 y 128 px/grado (unos 500 y 250 m), de SLDEM2015 y LOLA, que se bajan "
          "aparte: a demanda, o en un paquete."));
    gtk_label_set_line_wrap(GTK_LABEL(intro), TRUE);
    gtk_widget_set_size_request(intro, 460, -1);
    gtk_misc_set_alignment(GTK_MISC(intro), 0, 0);
    gtk_box_pack_start(GTK_BOX(box), intro, FALSE, FALSE, 0);
    GtkWidget *net = gtk_check_button_new_with_mnemonic(_("_Bajar de internet las zonas que hagan falta"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(net), a->st.relief_net == 1);
    gtk_box_pack_start(GTK_BOX(box), net, FALSE, FALSE, 0);
    GtkWidget *hint = gtk_label_new(_("Solo se piden los archivos de las zonas, a GitHub; no se envía nada tuyo."));
    gtk_misc_set_alignment(GTK_MISC(hint), 0, 0);
    gtk_box_pack_start(GTK_BOX(box), hint, FALSE, FALSE, 0);
    GtkWidget *status = gtk_label_new("");
    gtk_label_set_line_wrap(GTK_LABEL(status), TRUE);
    gtk_label_set_selectable(GTK_LABEL(status), TRUE);
    gtk_widget_set_size_request(status, 460, -1);
    gtk_misc_set_alignment(GTK_MISC(status), 0, 0);
    status_text(status);
    gtk_box_pack_start(GTK_BOX(box), status, FALSE, FALSE, 4);
    GtkWidget *pk = gtk_label_new(NULL);
    char *mk = g_markup_printf_escaped(_("Sin red: bajá <b>relieve-064.zip</b> (unos 130 MB) o <b>relieve-128.zip</b> "
                                         "(unos 420 MB) de <a href=\"%s\">la versión «relieve»</a> e instalalo acá."),
                                       RELIEVE_PAGE);
    gtk_label_set_markup(GTK_LABEL(pk), mk);
    g_free(mk);
    gtk_label_set_line_wrap(GTK_LABEL(pk), TRUE);
    gtk_widget_set_size_request(pk, 460, -1);
    gtk_misc_set_alignment(GTK_MISC(pk), 0, 0);
    gtk_box_pack_start(GTK_BOX(box), pk, FALSE, FALSE, 0);
    GtkWidget *bb = gtk_hbutton_box_new();
    gtk_button_box_set_layout(GTK_BUTTON_BOX(bb), GTK_BUTTONBOX_START);
    GtkWidget *inst = gtk_button_new_with_mnemonic(_("_Instalar un paquete…"));
    g_signal_connect(inst, "clicked", G_CALLBACK(on_install), status);
    gtk_container_add(GTK_CONTAINER(bb), inst);
    gtk_box_pack_start(GTK_BOX(box), bb, FALSE, FALSE, 0);
    gtk_widget_show_all(d);
    gtk_dialog_run(GTK_DIALOG(d));
    int want = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(net)) ? 1 : 2;
    if (want != a->st.relief_net) {
        a->st.relief_net = want;
        settings_save(&a->st);
        if (want == 1) {
            if (SEEN) g_hash_table_remove_all(SEEN);   /* volver a probar lo que falló */
            gtk_widget_queue_draw(a->area);
        }
    }
    gtk_widget_destroy(d);
}
