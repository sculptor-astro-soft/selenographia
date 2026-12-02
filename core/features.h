/* Selenographia — formaciones lunares con nombre (nomenclatura IAU).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior.
 *
 * data/moon/features.tsv: Gazetteer of Planetary Nomenclature (IAU WGPSN / USGS),
 * toda la Luna, cara oculta incluida (la libración deja ver una franja), con los
 * cráteres satélite ("Copernicus A"). Ver tools/gazetteer.py.
 */
#ifndef SL_FEATURES_H
#define SL_FEATURES_H

typedef enum {
    SL_FT_CRATER = 0, SL_FT_SATELLITE, SL_FT_MARE, SL_FT_OCEANUS, SL_FT_LACUS, SL_FT_SINUS, SL_FT_PALUS,
    SL_FT_MONS, SL_FT_PROMONTORIUM, SL_FT_VALLIS, SL_FT_RIMA, SL_FT_DORSUM, SL_FT_RUPES, SL_FT_CATENA,
    SL_FT_PLANITIA, SL_FT_ALBEDO, SL_FT_ASTRONAUT, SL_FT_STATIO, SL_FT_OTHER, SL_FT_COUNT
} SlFeatureType;

typedef struct {
    char  *name;      /* nombre IAU, ASCII ("Schrodinger") */
    char  *alias;     /* nombre en inglés de mares y similares, o "" */
    SlFeatureType type;
    float lat, lon;   /* grados, longitud Este positiva */
    float diam;       /* km; 0 si no se sabe */
    float v[3];       /* vector unitario selenográfico */
    int   parent;     /* cráter principal de un satélite, −1 si no hay */
} SlFeature;

typedef struct {
    SlFeature *f;
    int n;
    char *buf;
} SlFeatures;

/* 0 si se pudo; −1 (y mensaje en err) si no. */
int  sl_features_load(const char *path, SlFeatures *fs, char *err, int errlen);
void sl_features_free(SlFeatures *fs);

const char *sl_ftype_id(SlFeatureType t);     /* "Crater", "Mare"… (como el Gazetteer) */
const char *sl_ftype_name(SlFeatureType t);   /* "cráter", "mar"… (para mostrar) */
SlFeatureType sl_ftype_from_id(const char *s);
/* Mares, océanos, lagos, bahías y pantanos (se dibujan como manchas oscuras). */
int  sl_ftype_is_dark(SlFeatureType t);

/* Índice por nombre exacto, sin distinguir mayúsculas ni tildes; −1 si no está. */
int  sl_features_find(const SlFeatures *fs, const char *name);
/* Hasta max índices cuyo nombre (o nombre en inglés) contiene q, los principales primero. */
int  sl_features_search(const SlFeatures *fs, const char *q, int *out, int max);
/* La formación más cercana a (lon, lat) que lo contiene o está a menos de tol_deg de su borde;
 * con min_diam > 0 ignora las más chicas. −1 si ninguna. */
int  sl_features_at(const SlFeatures *fs, double lon, double lat, double tol_deg, double min_diam);

/* "Copernicus A" → "Copernicus"; copia en out. */
void sl_feature_parent_name(const char *name, char *out, int len);

#endif
