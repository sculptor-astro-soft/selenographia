/* Selenographia — íconos de la barra, dibujados con Cairo en 24×24 según el
 * criterio común de la familia (sculptor_icons.h).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "sl_icons.h"
#include "sculptor_icons.h"

#include <math.h>

#define INK 0.1, 0.1, 0.15

static void disk(cairo_t *cr, double x, double y, double r)
{
    cairo_new_path(cr);
    cairo_arc(cr, x, y, r, 0, 2 * M_PI);
}

/* La Luna llena con mares, como en el mapa. */
static void moon(cairo_t *cr, double r)
{
    disk(cr, 12, 12, r);
    cairo_set_source_rgb(cr, 0.86, 0.86, 0.82);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0.35, 0.35, 0.38);
    cairo_set_line_width(cr, 1);
    cairo_stroke(cr);
    cairo_set_source_rgb(cr, 0.55, 0.56, 0.6);
    double m[][3] = { { 9, 9, 3 }, { 14.5, 8.5, 2.2 }, { 8.5, 14.5, 2.4 }, { 14, 13.5, 1.6 } };
    for (int i = 0; i < 4; i++) { disk(cr, m[i][0] * r / 9.5 + 12 * (1 - r / 9.5), m[i][1] * r / 9.5 + 12 * (1 - r / 9.5), m[i][2] * r / 9.5); cairo_fill(cr); }
}

static void icon_map(cairo_t *cr) { moon(cr, 9.5); }

static void icon_image(cairo_t *cr)
{
    cairo_set_source_rgb(cr, 0.12, 0.12, 0.16);
    cairo_rectangle(cr, 1.5, 3.5, 21, 17);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0.45, 0.45, 0.5);
    cairo_set_line_width(cr, 1);
    cairo_stroke(cr);
    /* creciente: disco claro menos un disco del color del fondo */
    disk(cr, 12, 12, 6.5);
    cairo_set_source_rgb(cr, 0.92, 0.9, 0.82);
    cairo_fill(cr);
    disk(cr, 9, 11, 6.2);
    cairo_set_source_rgb(cr, 0.12, 0.12, 0.16);
    cairo_fill(cr);
}

static void icon_now(cairo_t *cr)
{
    disk(cr, 12, 12, 9.5);
    cairo_set_source_rgb(cr, 0.97, 0.97, 0.95);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, INK);
    cairo_set_line_width(cr, 1.3);
    cairo_stroke(cr);
    for (int i = 0; i < 12; i++) {
        double a = i * M_PI / 6;
        cairo_move_to(cr, 12 + 7.8 * sin(a), 12 - 7.8 * cos(a));
        cairo_line_to(cr, 12 + 8.8 * sin(a), 12 - 8.8 * cos(a));
    }
    cairo_set_line_width(cr, 1);
    cairo_stroke(cr);
    cairo_set_line_width(cr, 1.6);
    cairo_move_to(cr, 12, 12); cairo_line_to(cr, 12, 6);
    cairo_move_to(cr, 12, 12); cairo_line_to(cr, 16, 13.5);
    cairo_stroke(cr);
    cairo_set_source_rgb(cr, 0.85, 0.65, 0.2);
    disk(cr, 12, 12, 1.3);
    cairo_fill(cr);
}

/* El limbo ajustado: arco claro y la circunferencia verde de la detección. */
static void icon_limb(cairo_t *cr)
{
    cairo_set_source_rgb(cr, 0.75, 0.75, 0.72);
    cairo_set_line_width(cr, 3);
    cairo_new_path(cr);
    cairo_arc(cr, 12, 12, 8, M_PI * 0.6, M_PI * 1.6);
    cairo_stroke(cr);
    cairo_set_source_rgb(cr, 0.1, 0.55, 0.2);
    cairo_set_line_width(cr, 1.4);
    double dsh[2] = { 2.2, 1.6 };
    cairo_set_dash(cr, dsh, 2, 0);
    disk(cr, 12, 12, 9.5);
    cairo_stroke(cr);
    cairo_set_dash(cr, NULL, 0, 0);
    cairo_set_source_rgb(cr, INK);
    cairo_move_to(cr, 10, 12); cairo_line_to(cr, 14, 12);
    cairo_move_to(cr, 12, 10); cairo_line_to(cr, 12, 14);
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);
}

/* Marcar una formación: cráter con la retícula naranja y su rótulo. */
static void icon_mark(cairo_t *cr)
{
    disk(cr, 10, 13, 5);
    cairo_set_source_rgb(cr, 0.7, 0.7, 0.68);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0.35, 0.35, 0.38);
    cairo_set_line_width(cr, 1);
    cairo_stroke(cr);
    disk(cr, 10.8, 13.8, 3.2);
    cairo_set_source_rgb(cr, 0.5, 0.5, 0.52);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, 0.95, 0.5, 0.1);
    cairo_set_line_width(cr, 1.5);
    cairo_move_to(cr, 10, 5); cairo_line_to(cr, 10, 9);
    cairo_move_to(cr, 10, 17); cairo_line_to(cr, 10, 21);
    cairo_move_to(cr, 2, 13); cairo_line_to(cr, 6, 13);
    cairo_move_to(cr, 14, 13); cairo_line_to(cr, 17, 13);
    cairo_stroke(cr);
    cairo_set_source_rgb(cr, INK);
    cairo_set_line_width(cr, 1.3);
    cairo_move_to(cr, 15, 9); cairo_line_to(cr, 19, 4.5); cairo_line_to(cr, 23, 4.5);
    cairo_stroke(cr);
}

/* Sur arriba: la aguja de la brújula de Uranographia, con el sur (rojo) arriba. */
static void icon_south(cairo_t *cr)
{
    cairo_set_source_rgb(cr, 0.3, 0.3, 0.35);
    cairo_set_line_width(cr, 1.2);
    disk(cr, 12, 12, 9.5);
    cairo_stroke(cr);
    cairo_set_source_rgb(cr, 0.35, 0.35, 0.4);
    cairo_move_to(cr, 12, 20.5); cairo_line_to(cr, 15, 12); cairo_line_to(cr, 9, 12); cairo_close_path(cr); cairo_fill(cr);
    cairo_set_source_rgb(cr, 0.2, 0.4, 0.9);
    cairo_move_to(cr, 12, 3.5); cairo_line_to(cr, 15, 12); cairo_line_to(cr, 9, 12); cairo_close_path(cr); cairo_fill(cr);
}

/* Espejo: el de Astrographia (triángulo lleno y su reflejo). */
static void icon_mirror(cairo_t *cr)
{
    cairo_set_line_width(cr, 1.2);
    cairo_set_source_rgb(cr, 0.15, 0.15, 0.2);
    cairo_move_to(cr, 10.5, 4); cairo_line_to(cr, 3, 18); cairo_line_to(cr, 10.5, 18); cairo_close_path(cr); cairo_fill(cr);
    cairo_move_to(cr, 13.5, 4); cairo_line_to(cr, 21, 18); cairo_line_to(cr, 13.5, 18); cairo_close_path(cr); cairo_stroke(cr);
    double dsh[2] = { 2, 1.5 };
    cairo_set_dash(cr, dsh, 2, 0);
    cairo_move_to(cr, 12, 1); cairo_line_to(cr, 12, 22); cairo_stroke(cr);
}

/* Grilla selenográfica: paralelos y meridianos sobre el disco. */
static void icon_grid(cairo_t *cr)
{
    moon(cr, 9.5);
    cairo_set_source_rgb(cr, 0.2, 0.4, 0.9);
    cairo_set_line_width(cr, 0.9);
    for (int i = -1; i <= 1; i++) {
        double y = 12 + i * 4.8, h = sqrt(9.5 * 9.5 - (i * 4.8) * (i * 4.8));
        cairo_move_to(cr, 12 - h, y); cairo_line_to(cr, 12 + h, y);
    }
    cairo_stroke(cr);
    for (int i = -1; i <= 1; i++) {
        cairo_save(cr);
        cairo_translate(cr, 12, 12);
        cairo_scale(cr, i == 0 ? 0.02 : 0.55, 1);
        disk(cr, 0, 0, 9.5);
        cairo_restore(cr);
        cairo_stroke(cr);
    }
}

static void icon_night(cairo_t *cr)
{
    cairo_set_source_rgb(cr, 0.75, 0.05, 0.05);
    disk(cr, 12, 12, 8.5);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, 0.1, 0, 0);
    disk(cr, 15.5, 9.5, 7);
    cairo_fill(cr);
}

void sl_icons_init(void)
{
    static const SculptorIcon I[] = {
        { "sl-map", icon_map }, { "sl-image", icon_image }, { "sl-now", icon_now }, { "sl-limb", icon_limb },
        { "sl-mark", icon_mark }, { "sl-south", icon_south }, { "sl-mirror", icon_mirror }, { "sl-grid", icon_grid },
        { "sl-night", icon_night },
    };
    sculptor_icons_add(I, (int)G_N_ELEMENTS(I));
}
