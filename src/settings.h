/* Selenographia — preferencias (~/.config/selenographia/desktop.ini) y carpeta de los datos del programa.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#ifndef SL_SETTINGS_H
#define SL_SETTINGS_H

#include "../core/moon.h"

typedef struct {
    int    south_up;        /* orientación por defecto: 1 sur arriba (hemisferio sur) */
    int    mirror;          /* espejo E-O por defecto (diagonal) */
    char   observer[96];
    int    splash;          /* mostrar la presentación al iniciar */
    int    classic_theme;   /* tema «Clásico Unix» */
    int    night;
    int    has_site;
    SlSite site;
    char   instrument[48];  /* último instrumento usado */
    int    grid, craters, names, terminator, libration;
    int    realistic;       /* 1: mosaico LRO; 0: la Luna esquemática */
    int    group_by;        /* fichas: 0 fecha, 1 instrumento, 2 colongitud */
    double tonight_min_km, tonight_max_alt;
    int    relief_net;      /* relieve fino: 0 preguntar, 1 bajar las zonas que falten, 2 no usar la red */
} Settings;

void settings_default(Settings *s);
void settings_load(Settings *s);
void settings_save(const Settings *s);

/* Carpeta de los datos del programa (data/moon, data/fonts, data/themes): $SELENOGRAPHIA_SHARE,
 * junto al ejecutable (data/, ../data, ../share/selenographia; por /proc/self/exe en Linux y
 * /proc/curproc/exe en los BSD) o DATADIR. */
const char *app_datadir(void);

#endif
