/* Selenographia — instrumentos y observaciones.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior.
 *
 * Una OBSERVACIÓN es una sesión con UN instrumento: fecha y hora UT, sitio, seeing y
 * transparencia, notas, y sus imágenes y dibujos. Cada imagen se ubica sobre la Luna
 * (place.h) y desde ahí se leen coordenadas selenográficas y nombres.
 *
 * En disco, cada observación es una carpeta con observation.json, thumb.png (la
 * miniatura de la ficha) y cache/ (miniaturas de las imágenes). Sin base de datos:
 * la lista de fichas se arma recorriendo las carpetas.
 */
#ifndef SL_OBS_H
#define SL_OBS_H

#include <stddef.h>
#include "moon.h"
#include "place.h"
#include "features.h"

/* ---------- instrumentos ---------- */

typedef enum { SL_METHOD_IMAGING = 0, SL_METHOD_AFOCAL, SL_METHOD_VISUAL, SL_METHOD_COUNT } SlMethod;

typedef struct {
    char   id[48];          /* identificador corto, sin espacios */
    char   name[96];        /* "Refractor 80 f/15 + SV205" */
    double aperture_mm, focal_mm;
    double pixel_um;        /* 0 si no corresponde */
    double scale;           /* ″/px medida; 0 = calcular con focal y píxel */
    int    sensor_w, sensor_h;   /* 0 = sin controlar */
    SlMethod method;
    int    mirror;          /* 1: imagen espejada (diagonal) */
} SlInstrument;

const char *sl_method_id(SlMethod m);
const char *sl_method_name(SlMethod m);
SlMethod    sl_method_from_id(const char *s);

void   sl_instrument_default(SlInstrument *in);
/* Escala en ″/px: la medida, o 206265·píxel/focal; 0 si no se sabe. */
double sl_instrument_scale(const SlInstrument *in);

typedef struct {
    SlInstrument *v;
    int n;
} SlInstruments;

int  sl_instruments_load(const char *path, SlInstruments *list);   /* 0 si no existe: lista vacía */
int  sl_instruments_save(const char *path, const SlInstruments *list);
void sl_instruments_free(SlInstruments *list);
SlInstrument *sl_instruments_find(const SlInstruments *list, const char *id);
SlInstrument *sl_instruments_add(SlInstruments *list, const SlInstrument *in);
void sl_instruments_remove(SlInstruments *list, const char *id);
void sl_instrument_make_id(const SlInstruments *list, const char *name, char *out, size_t len);

/* ---------- imágenes de una observación ---------- */

typedef enum { SL_KIND_IMAGE = 0, SL_KIND_DRAWING } SlImageKind;
typedef enum { SL_PLACE_NONE = 0, SL_PLACE_LIMB, SL_PLACE_FEATURES, SL_PLACE_MANUAL } SlPlacement;

#define SL_MAX_TIES 12

typedef struct {
    double x, y;
    char   feature[96];     /* nombre IAU */
} SlImgTie;

typedef struct {
    char   path[1024];
    char   label[96];       /* "Copernicus y Eratóstenes", libre */
    SlImageKind kind;
    double jd;              /* hora de la imagen (UT); 0 = la de la observación */
    int    w, h;
    SlPlacement placement;
    SlPlace place;
    double limb_cx, limb_cy, limb_r, limb_rms;   /* último ajuste del limbo (0 si no hubo) */
    int    limb_npoints;
    SlImgTie ties[SL_MAX_TIES];
    int    nties;
} SlImage;

typedef struct {
    double jd;
    char   text[1024];
} SlNote;

typedef struct {
    char    id[64];         /* nombre de la carpeta */
    char    dir[1024];
    double  jd;             /* fecha y hora de la observación (UT) */
    int     duration_min;
    char    observer[96];
    char    instrument[48]; /* id (no cambia) */
    SlInstrument instr;     /* copia del instrumento al crear la observación */
    SlSite  site;
    int     has_site;
    int     seeing;         /* Antoniadi I–V (1–5), 0 = sin dato */
    int     transparency;   /* 1–5, 0 = sin dato */
    char    target[128];    /* zona o formación principal ("Copernicus") */
    char    note[2048];
    int     sealed;
    double  sealed_jd;
    SlNote *notes_after; int nnotes;
    SlImage *images; int nimages;
} SlObs;

SlObs *sl_obs_new(const char *datadir, double jd, const SlInstrument *instr, const char *observer,
                  const SlSite *site);
void   sl_obs_free(SlObs *o);
int    sl_obs_save(SlObs *o, char *err, size_t errlen);
SlObs *sl_obs_load(const char *dir, char *err, size_t errlen);

/* Directorio de datos: $SELENOGRAPHIA_DATA, o $XDG_DATA_HOME/selenographia, o
 * ~/.local/share/selenographia. Se crea si no existe. */
const char *sl_data_dir(void);
void        sl_set_data_dir(const char *dir);
void        sl_mkdirs(const char *path);

/* Agrega una imagen; −1 (mensaje en err) si la observación está sellada o la imagen no es
 * del instrumento (tamaño del sensor, FOCALLEN, XPIXSZ). Los dibujos no se controlan. */
int    sl_obs_add_image(SlObs *o, const char *path, SlImageKind kind, int w, int h, double jd,
                        double focal_mm, double pixel_um, char *err, size_t errlen);
void   sl_obs_remove_image(SlObs *o, int index);
double sl_image_jd(const SlObs *o, const SlImage *im);

/* Efeméride a la hora de una imagen (o de la observación con im = NULL), desde su sitio. */
void   sl_obs_moon(const SlObs *o, const SlImage *im, SlMoon *m);
/* Radio de la Luna en píxeles para el instrumento a esa hora; 0 si la escala no se conoce. */
double sl_obs_radius_px(const SlObs *o, const SlImage *im);

/* Recalcula la ubicación de la imagen con lo que tiene: centro y radio del limbo más una o
 * más formaciones (giro), o dos o más formaciones solas. Con tres o más formaciones y
 * mirror_auto se prueba también la paridad. Devuelve 1 si quedó ubicada; msg dice cómo. */
int    sl_image_locate(const SlObs *o, SlImage *im, const SlFeatures *features, int mirror_auto, char *msg, size_t len);

int    sl_obs_seal(SlObs *o);
int    sl_obs_add_note(SlObs *o, const char *text);

char **sl_obs_list(const char *datadir, int *n);
void   sl_strv_free(char **v, int n);

#endif
