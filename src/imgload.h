/* Selenographia — lectura de las imágenes de una observación y miniaturas (de Heliographia).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior.
 *
 * FITS y BMP con el lector de Photometria; PNG, JPG y TIFF con GdkPixbuf
 * (8 bits). Todo se pasa a un solo plano de luminancia en float y con la
 * fila 0 abajo (convención FITS), así todas las imágenes usan las mismas
 * coordenadas: x a la derecha, y hacia arriba.
 */
#ifndef SL_IMGLOAD_H
#define SL_IMGLOAD_H

#include <gdk-pixbuf/gdk-pixbuf.h>
#include "../core/image.h"

typedef struct {
    int    w, h;
    double jd;         /* mitad de la exposición (UT), 0 si no se sabe */
    double focal_mm;   /* FOCALLEN, 0 si no hay */
    double pixel_um;   /* XPIXSZ (con binning), 0 si no hay */
} SlImgInfo;

int  sl_img_load(const char *path, PmImage **img, SlImgInfo *info, char *err, size_t errlen);

/* Miniatura de lado máximo size, estirada entre los percentiles 0.5 y 99.9. */
GdkPixbuf *sl_img_thumb(const PmImage *img, int size);

/* Miniatura guardada en la carpeta de la observación (cache/), o NULL. */
GdkPixbuf *sl_img_thumb_cached(const char *obsdir, const char *path, int size);
void       sl_img_thumb_store(const char *obsdir, const char *path, GdkPixbuf *pb);

#endif
