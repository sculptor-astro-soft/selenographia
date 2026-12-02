/* Selenographia — efeméride lunar local, sin internet.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior.
 *
 * Meeus, Astronomical Algorithms (2.ª ed.):
 *   cap. 47  posición de la Luna (ELP-2000/82 truncada: ~10″ en longitud, ~4″ en latitud);
 *   cap. 25  posición del Sol de baja precisión (0.01°);
 *   cap. 22  nutación (términos principales);
 *   cap. 48  fase, fracción iluminada y ángulo de posición del limbo brillante;
 *   cap. 53  libraciones óptica y física, ángulo de posición del eje, Sol selenográfico.
 *
 * Lo topocéntrico se hace con vectores: la orientación del globo lunar (cap. 53) se pasa
 * a un sistema ecuatorial y desde ahí se mira la Luna desde el lugar del observador. Así
 * la libración, el ángulo del eje y el semidiámetro son los que se ven desde el sitio
 * (la diferencia con los geocéntricos llega a ~1° en la libración y ~1.8 % en el
 * semidiámetro con la Luna alta). El punto subsolar sale del vector Luna → Sol.
 *
 * Convenciones: ángulos en grados; longitudes selenográficas positivas hacia el Este
 * de la Luna (Mare Crisium), que en el cielo es el lado Oeste (convención IAU 1961);
 * longitudes terrestres positivas al Este; ángulos de posición desde el Norte celeste
 * hacia el Este. Fechas en día juliano UT; ΔT se agrega internamente.
 */
#ifndef SL_MOON_H
#define SL_MOON_H

#define SL_MOON_RADIUS_KM 1737.4

typedef struct {
    double lat, lon;     /* grados; longitud positiva al Este */
    double alt_m;
    char   name[64];
} SlSite;

typedef struct {
    double jd, jde, delta_t;

    /* Luna geocéntrica, aparente (con nutación) */
    double lambda, beta, dist_km;
    double ra, dec;

    /* Luna vista desde el sitio (igual a la geocéntrica si no hay sitio) */
    int    topo;
    double ra_t, dec_t, dist_t_km;
    double alt, az;      /* altura sin refracción y azimut desde el Norte hacia el Este */
    double q;            /* ángulo paraláctico */
    double ha;           /* ángulo horario local, grados (−180, 180] */
    double sd;           /* semidiámetro aparente, segundos de arco */
    double hp;           /* paralaje horizontal ecuatorial, grados */

    /* Sol */
    double sun_lambda, sun_ra, sun_dec, sun_r_au, sun_alt;

    /* Iluminación */
    double phase_angle;  /* ángulo Sol–Luna–observador */
    double illum;        /* fracción iluminada del disco, 0–1 */
    double elong;        /* elongación geocéntrica, 0–360 (0 = luna nueva, 180 = llena) */
    double chi;          /* ángulo de posición del punto medio del limbo brillante */
    double age;          /* días desde la última luna nueva */
    int    waxing;       /* 1: creciente */

    /* Libraciones y orientación (topocéntricas si hay sitio) */
    double l_opt, b_opt; /* óptica, geocéntrica */
    double l_phys, b_phys;
    double l, b;         /* total: punto selenográfico que mira al observador */
    double P;            /* ángulo de posición del eje de rotación (polo norte) */
    double l_geo, b_geo, P_geo;

    /* Sol sobre la Luna */
    double sun_l, sun_b; /* punto subsolar selenográfico */
    double colong;       /* colongitud solar, 0–360 (≈ 0 cuarto creciente, 90 llena, 180 menguante, 270 nueva) */

    /* Matriz del globo: columnas = ejes selenográficos (x hacia lon 0, z polo norte) en
     * el sistema del cielo del observador (ξ al Oeste, η al Norte, ζ hacia el observador). */
    double rot[3][3];
} SlMoon;

/* site = NULL: geocéntrica. */
void   sl_moon(double jd_ut, const SlSite *site, SlMoon *m);
/* Con TT dado (para las pruebas con los ejemplos de Meeus). */
void   sl_moon_tt(double jde, double jd_ut, const SlSite *site, SlMoon *m);

/* Posición del Sol de baja precisión: longitud aparente λ, distancia R (UA), oblicuidad verdadera. */
void   sl_sun(double jde, double *lambda, double *r_au, double *eps);

/* Altura del Sol sobre el horizonte lunar en un punto (lon, lat selenográficas), grados. */
double sl_sun_alt_at(const SlMoon *m, double lon, double lat);

/* Punto selenográfico → disco visto por el observador, en radios lunares: ξ al Oeste del
 * cielo, η al Norte. Devuelve ζ (> 0 si el punto se ve). */
double sl_sel_to_disk(const SlMoon *m, double lon, double lat, double *xi, double *eta);
/* Disco → selenográficas. 0 si (ξ, η) cae fuera del disco. */
int    sl_disk_to_sel(const SlMoon *m, double xi, double eta, double *lon, double *lat);

/* Salida, tránsito y puesta de la Luna (UT) en las 24 h que empiezan en jd0; NaN si no hay. */
void   sl_moon_riseset(double jd0, const SlSite *site, double *rise, double *transit, double *set);

/* Luna nueva anterior a jd (UT). */
double sl_prev_new_moon(double jd_ut);

/* Próxima fecha (UT), desde jd, en que la colongitud vale c (± 0.01°). */
double sl_next_colong(double jd_ut, double c);

#endif
