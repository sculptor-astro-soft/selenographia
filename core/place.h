/* Selenographia — ubicación de una imagen (o un dibujo) sobre la Luna.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior.
 *
 * La imagen y el disco lunar visto por el observador se relacionan por una semejanza
 * (escala, giro, traslación) con paridad conocida o no:
 *
 *     x' = espejo ? −x : x
 *     ξ  = a·x' − b·y + tx          (ξ: radios lunares hacia el Oeste del cielo)
 *     η  = b·x' + a·y + ty          (η: hacia el Norte)
 *
 * con (x, y) en píxeles de la imagen, 0-based e y hacia arriba (convención FITS).
 * La escala es s = √(a² + b²) radios por píxel (el radio del disco es 1/s píxeles)
 * y el giro θ = atan2(b, a).
 *
 * Tres maneras de fijarla:
 *   - LIMBO: el centro y el radio salen del ajuste del limbo (radio fijo = semidiámetro
 *     de la efeméride / escala del instrumento); el giro, de una o más formaciones
 *     marcadas (o del ángulo de la cámara, si se conoce).
 *   - FORMACIONES: dos o más formaciones con nombre marcadas en la imagen; con dos sale
 *     exacta, con tres o más por mínimos cuadrados y con residuo. Con la escala conocida
 *     se fija (más robusto); con tres o más se puede probar la paridad.
 *   - MANUAL: el usuario da centro, radio y giro.
 */
#ifndef SL_PLACE_H
#define SL_PLACE_H

typedef struct {
    double x, y;        /* en la imagen */
    double xi, eta;     /* en el disco (de la efeméride a la hora de la imagen) */
} SlTie;

typedef struct {
    int    ok;
    double a, b, tx, ty;
    int    mirror;
    double rms_px;      /* residuo de las formaciones, píxeles (0 si no hay cómo medirlo) */
    double max_px;      /* mayor residuo */
} SlPlace;

void   sl_place_img_to_disk(const SlPlace *p, double x, double y, double *xi, double *eta);
void   sl_place_disk_to_img(const SlPlace *p, double xi, double eta, double *x, double *y);
double sl_place_radius_px(const SlPlace *p);       /* 1/s */
double sl_place_angle(const SlPlace *p);           /* θ, grados */
/* Centro del disco en la imagen. */
void   sl_place_center(const SlPlace *p, double *cx, double *cy);

/* Desde centro, radio y giro. */
void   sl_place_from_circle(SlPlace *p, double cx, double cy, double r_px, double theta_deg, int mirror);

/* Giro a partir de centro y radio conocidos y n ≥ 1 formaciones. Devuelve 1 si se pudo. */
int    sl_place_rotation(SlPlace *p, double cx, double cy, double r_px, int mirror, const SlTie *t, int n);

/* Semejanza con n ≥ 2 formaciones. r_px > 0 fija la escala. mirror: 0, 1, o −1 para
 * probar las dos (hace falta n ≥ 3) y quedarse con la de menor residuo. */
int    sl_place_solve(SlPlace *p, const SlTie *t, int n, double r_px, int mirror);

/* Residuos de las formaciones con la ubicación actual. */
void   sl_place_residuals(SlPlace *p, const SlTie *t, int n);

#endif
