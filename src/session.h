/* Selenographia — operaciones sobre una observación que usan la ventana y la línea de comandos:
 * importar imágenes (con la búsqueda del limbo), guardar con la miniatura de la ficha.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef SL_SESSION_H
#define SL_SESSION_H

#include <stddef.h>
#include "../core/obs.h"
#include "../core/image.h"
#include "../core/limb.h"

/* Importa una imagen o un dibujo: lo lee, controla el instrumento, toma la hora de la
 * cabecera y, si es una imagen con escala conocida, busca el limbo con radio fijo. Devuelve el
 * índice nuevo o −1; msg cuenta qué pasó. */
int  sl_import(SlObs *o, const char *path, SlImageKind kind, const SlFeatures *fs, char *msg, size_t len);

/* Busca el limbo en la imagen (ya cargada) con radio fijo (r_fixed > 0) o libre, y reubica. */
int  sl_find_limb(SlObs *o, int index, const PmImage *img, double r_fixed, const SlFeatures *fs, char *msg, size_t len);

/* Guarda observation.json y la miniatura de la ficha (thumb.png). */
int  sl_save(SlObs *o, const SlFeatures *fs, char *err, size_t errlen);

/* Miniatura de la ficha: la primera imagen, o la Luna de ese momento si no hay imágenes. */
void sl_obs_thumb_path(const SlObs *o, char *out, size_t n);

#endif
