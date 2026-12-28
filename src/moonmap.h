/* Selenographia — el mapa ortográfico de la Luna, con la libración y la iluminación del momento.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior.
 *
 * Solo Cairo y Pango (sin GTK): lo usan la ventana y la línea de comandos (--map).
 *
 * El disco se ve como desde el sitio: ξ al Oeste del cielo, η al Norte. Con norte arriba y sin
 * espejo, el Oeste del cielo (donde está Mare Crisium, el Este lunar) queda a la derecha, como
 * a simple vista o en un refractor sin diagonal girado; sur arriba es la vista del telescopio en
 * el hemisferio sur, y el espejo es el de la diagonal.
 *
 * Capas: sombreado (mares esquemáticos con la iluminación de Lommel-Seeliger), grilla
 * selenográfica, contornos de cráteres, terminador, nombres IAU según el acercamiento (los que
 * están cerca del terminador, en dorado: lo que hay que mirar esta noche), puntos cardinales,
 * la libración y un cartucho con los datos.
 */
#ifndef SL_MOONMAP_H
#define SL_MOONMAP_H

#include <cairo.h>
#include "../core/moon.h"
#include "../core/features.h"
#include "../core/relief.h"

typedef struct {
    int    south_up, mirror;
    double zoom;              /* 1: el disco entero entra */
    double pan_xi, pan_eta;   /* punto del disco en el centro de la vista */
    int    night;             /* rojo sobre negro */
    int    print;             /* papel: fondo blanco */
    int    grid, craters, names, terminator, cartouche, shade, libration;
    int    selected;          /* formación marcada, −1 ninguna */
    double name_scale;        /* tamaño de los nombres (1 normal) */
    int    schematic;         /* 1: la Luna esquemática (mares como manchas) en vez del mosaico LRO */
    int    draft;             /* 1: arrastrando (se corre lo ya calculado); 2: vista previa gruesa */
} MapOpts;

typedef struct {
    cairo_surface_t *shade;
    double key[13];
    int step;
} MapCache;

void   moonmap_opts_default(MapOpts *o);
/* Registra las fuentes de la familia (data/fonts) para el proceso. */
void   moonmap_fonts(const char *datadir);
/* Carga data/moon/albedo.jpg (LROC) y relief.jpg (LOLA). Sin ellas el mapa es esquemático. 1 si hay albedo. */
int    moonmap_textures(const char *datadir);

/* Relieve fino: 1 si está el global de 16 px/grado. La carpeta del usuario para las zonas, las que faltaron en la
 * última vista (las que convendría bajar) y, después de bajarlas o instalarlas, moonmap_relief_rescan(). */
int    moonmap_relief(void);
const char *moonmap_relief_dir(void);
int    moonmap_relief_missing(RlZone *out, int max);
void   moonmap_relief_rescan(void);
unsigned moonmap_relief_gen(void);   /* cambia con cada moonmap_relief_rescan() */

/* La Luna del momento (albedo, relieve y sombras) con otra geometría: to_disk(ud, x, y, &ξ, &η) da el punto del disco
 * de cada píxel de salida; px_per_radius, píxeles por radio lunar. Lo de fuera del disco queda transparente. Para
 * comparar con una imagen ubicada. */
typedef void (*SlToDisk)(void *ud, double x, double y, double *xi, double *eta);
cairo_surface_t *moonmap_render_field(int w, int h, const SlMoon *m, const SlFeatures *fs, const MapOpts *o,
                                      double px_per_radius, SlToDisk to_disk, void *ud);

void   moonmap_draw(cairo_t *cr, int w, int h, const SlMoon *m, const SlFeatures *fs, const MapOpts *o,
                    MapCache *cache);
void   moonmap_cache_free(MapCache *c);

double moonmap_scale(const MapOpts *o, int w, int h);   /* píxeles por radio lunar */
void   moonmap_disk_to_screen(const MapOpts *o, int w, int h, double xi, double eta, double *sx, double *sy);
void   moonmap_screen_to_disk(const MapOpts *o, int w, int h, double sx, double sy, double *xi, double *eta);

/* Formación bajo el puntero (−1 si ninguna). */
int    moonmap_pick(const MapOpts *o, int w, int h, const SlMoon *m, const SlFeatures *fs, double sx, double sy);

/* Para mirar ahora: formaciones visibles de al menos min_km con el Sol entre 0 y max_alt grados
 * (las sombras largas), de mayor a menor. Devuelve cuántas. */
int    moonmap_terminator_list(const SlMoon *m, const SlFeatures *fs, double min_km, double max_alt, int *out, int max);

/* PNG del mapa (para --map). */
int    moonmap_png(const char *path, int size, const SlMoon *m, const SlFeatures *fs, const MapOpts *o);

/* Texto de la libración: "7.2° hacia el Oeste-Sur…", para el panel y el cartucho. */
void   moonmap_libration_text(const SlMoon *m, char *out, int len);

#endif
