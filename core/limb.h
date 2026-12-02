/* Selenographia — búsqueda del limbo lunar en una imagen (de Heliographia).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior.
 *
 * Un cuadro de la sesión muestra a menudo solo un arco corto del limbo. Con
 * un arco corto el radio queda muy mal determinado, pero el radio en píxeles
 * se conoce de antemano: semidiámetro de la efeméride / escala del
 * instrumento. Por eso el ajuste normal es con RADIO FIJO (solo el centro,
 * dos parámetros); el ajuste con radio libre sirve para calibrar la escala
 * (arcos largos o disco entero) y para la proyección afocal.
 *
 * Puntos del limbo: se recorren filas y columnas desde los bordes del cuadro;
 * solo cuentan las transiciones cielo → disco en las que el cielo toca el
 * borde, así las manchas (oscuras pero rodeadas de disco) nunca dan puntos.
 * La posición es el cruce a mitad de camino entre el cielo y el disco cerca
 * del limbo, con interpolación sub-píxel.
 *
 * En la Luna solo el limbo iluminado da puntos: el lado nocturno se confunde
 * con el cielo. Donde el terminador toca el borde de la imagen aparecen puntos
 * falsos (el terminador no es un círculo de radio R), que RANSAC descarta.
 */
#ifndef SL_LIMB_H
#define SL_LIMB_H

#include "image.h"

typedef struct {
    double x, y;      /* posición en la imagen (memoria, 0-based) */
    double nx, ny;    /* dirección hacia el disco (unitaria) */
    int    inlier;
} SlLimbPoint;

typedef struct {
    int    ok;           /* 1 si hay ajuste */
    int    fixed_radius; /* 1 si el radio se fijó */
    double cx, cy, r;    /* centro y radio, píxeles de la imagen */
    double rms;          /* residuo de los puntos usados, píxeles */
    int    npoints, ninliers;
    double span_deg;     /* arco cubierto por los puntos usados */
    double sky, disk;    /* niveles de cielo y de disco junto al limbo */
    char   msg[160];     /* por qué no hubo ajuste, o avisos */
} SlLimbFit;

/* Puntos del limbo del canal 0 (o la luminancia si hay 3 canales).
 * Devuelve la cantidad; *pts queda en memoria nueva (free). */
int  sl_limb_points(const PmImage *img, SlLimbPoint **pts, double *sky, double *disk);

/* r_fixed > 0: ajusta solo el centro con ese radio. r_fixed <= 0: radio libre.
 * Usa RANSAC para descartar fáculas, manchas en el borde o ruido. */
int  sl_limb_fit(const PmImage *img, double r_fixed, SlLimbFit *fit);

/* Lo mismo sobre puntos ya extraídos (para pruebas y para reusar). */
int  sl_limb_fit_points(SlLimbPoint *pts, int n, double r_fixed, SlLimbFit *fit);

#endif
