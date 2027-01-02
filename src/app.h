/* Selenographia — ventana principal.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef SL_APP_H
#define SL_APP_H

#include <gtk/gtk.h>
#include "../core/obs.h"
#include "../core/stretch.h"
#include "moonmap.h"
#include "settings.h"

enum { VIEW_MAP = 0, VIEW_IMAGE = 1 };

typedef struct {
    GtkWidget *win, *menubar, *toolbar, *statusbar, *info_label, *mode_label;
    GtkWidget *paned_l, *paned_r, *left_nb, *right_scroll;
    GtkWidget *area;
    GtkWidget *cards_view, *images_view, *group_combo;
    GtkTreeStore *cards;
    GtkListStore *images;
    /* panel derecho: mapa */
    GtkWidget *map_box, *date_entry, *eph_label, *follow_check;
    GtkWidget *search_entry, *search_view, *tonight_view, *tonight_label;
    GtkListStore *search, *tonight;
    /* panel derecho: imagen */
    GtkWidget *img_box, *obs_label, *place_label, *ties_view, *preset_combo;
    GtkListStore *ties;
    GtkActionGroup *actions;
    GtkUIManager *ui;

    Settings st;
    SlFeatures fs;
    SlInstruments instr;
    SlObs *obs;
    int    cur;             /* imagen actual, −1 ninguna */
    PmImage *img;
    PmLut  lut;
    int    preset;
    double iz, ix0, iy0;    /* vista de la imagen: zoom y origen (PmView) */
    int    ifit;
    int    marking;

    int    view;
    double map_jd;
    int    follow;          /* el mapa a la hora de la observación abierta */
    SlMoon moon;
    MapOpts mo;
    MapCache mcache;
    int    selected;        /* formación elegida, −1 */

    gboolean dragging, dragged;
    double drag_x, drag_y, drag_a, drag_b;
    int    full;
    guint  refine_id;       /* redibujo completo después de la vista previa */
    int    filling;
    char   rc_default[8][512];
    int    n_rc_default;
    int    relief_asked;    /* ya se preguntó si bajar el relieve fino */
    /* Comparar una imagen ubicada con la Luna calculada a la misma hora: 0 no, 1 encima, 2 lado a lado. */
    int    compare;
    double compare_alpha;   /* opacidad de la Luna calculada encima */
    GtkWidget *cmp_combo, *cmp_scale;
    cairo_surface_t *cmp_surf;
    double cmp_key[12];
} App;

/* dialogs.c */
void sl_message(App *a, GtkMessageType t, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
int  sl_confirm(App *a, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
void sl_instruments_dialog(App *a);
void sl_instruments_store(App *a);
int  sl_new_obs_dialog(App *a);           /* 1 si se creó y abrió */
void sl_obs_dialog(App *a);               /* datos de la observación abierta */
void sl_prefs_dialog(App *a);
void sl_keys_dialog(App *a);
void sl_help_dialog(App *a);
void sl_about_dialog(App *a);
void sl_note_dialog(App *a);
/* ¿Qué formación es? suggest: índices sugeridos (cerca del clic), o NULL. Devuelve el índice o −1. */
int  sl_feature_dialog(App *a, const int *suggest, int nsuggest);

/* relieve.c: las zonas de relieve fino (bajarlas con permiso o instalar un paquete) */
void relieve_after_draw(App *a);         /* después de un dibujo completo del mapa */
void relieve_dialog(App *a);

/* app.c */
void app_open_obs(App *a, const char *dir);
void app_refresh_cards(App *a);
void app_changed(App *a);                 /* guarda y actualiza todo */
void app_apply_theme(App *a);
void app_settings_changed(App *a);

#endif
