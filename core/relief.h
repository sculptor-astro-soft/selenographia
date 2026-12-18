/* core/relief.h — el relieve de la Luna para el mapa: el global de 16 px/grado y las zonas finas de 64 y 128
 * px/grado (tools/zones.py), con las pendientes y las sombras proyectadas.
 * © 2026 Santiago Roland, Sculptor Astro Soft. GNU General Public License, versión 3 o posterior.
 *
 * Sin GTK ni hilos propios. Las zonas se cargan del disco en relief_prepare(), antes de dibujar; durante el
 * dibujo todo es de solo lectura, así que relief_height(), relief_gradient() y relief_sunlit() se pueden llamar
 * desde varios hilos a la vez. Lunar Observer (MoonMap.kt) es una copia de este archivo. */
#ifndef SL_RELIEF_H
#define SL_RELIEF_H

#include <stddef.h>

#define RL_LEVELS 3          /* 0: global de 16 px/grado; 1: zonas de 64; 2: zonas de 128 */
#define RL_ZONE_DEG 10
#define RL_SUN_SEMIDIAM 0.00465   /* radianes: el Sol visto desde la Luna mide medio grado */

typedef struct Relief Relief;

typedef struct {
    int level, lat_min, lon_min;
} RlZone;

int relief_ppd(int level);
/* El nivel que alcanza para un píxel de pantalla de tantos grados (el más grueso que no se nota). */
int relief_level_for(double deg_per_px);
/* Nombre del archivo de una zona: «z128_S20_340.slz». */
void relief_zone_name(RlZone z, char *out, size_t len);
/* ¿Existe esa zona en la versión «relieve»? (cara visible y libración: longitudes de 260° a 100° Este) */
int relief_zone_exists(RlZone z);

/* global: el .slz de 16 px/grado (si falta, no hay relieve). dirs: carpetas donde buscar las zonas, en orden.
 * budget: cuánta memoria pueden ocupar las zonas cargadas (las menos usadas se descargan). */
Relief *relief_new(const char *global, const char *const *dirs, int ndirs, size_t budget);
void relief_free(Relief *r);
/* Vuelve a mirar en las carpetas las zonas que antes faltaban (después de bajar o instalar). */
void relief_rescan(Relief *r);

/* Empieza una vista nueva: lo que se prepare desde ahora queda en memoria mientras dure la vista. */
void relief_begin(Relief *r);
/* Carga las zonas del nivel que tocan la región (grados; lon0 > lon1 cruza los 0°). Devuelve cuántas de las que
 * existen faltan en el disco y anota hasta max de ellas en missing. */
int relief_prepare(Relief *r, int level, double lat0, double lat1, double lon0, double lon1, RlZone *missing, int max);
/* El nivel más fino que tiene cargado todo ese punto (≤ level). */
int relief_level_at(const Relief *r, double lon, double lat, int level);

/* Altura en metros sobre 1737,4 km, con el nivel más fino cargado que no pase de level. */
double relief_height(const Relief *r, double lon, double lat, int level);
/* Pendientes hacia el Este y hacia el Norte (dz/ds, sin unidades), con diferencias a step_deg grados. */
void relief_gradient(const Relief *r, double lon, double lat, int level, double step_deg, double *ge, double *gn);
/* Fracción del disco del Sol que se ve desde el punto b (vector unitario en ejes selenográficos) a h0 metros,
 * con el Sol en la dirección unitaria u: 0 en sombra proyectada, 1 al Sol, en medio la penumbra. */
double relief_sunlit(const Relief *r, const double b[3], double h0, const double u[3], int level);
/* Altura máxima de toda la Luna en el global, en metros. */
double relief_hmax(const Relief *r);

#endif
