/* core/slz.h — lector de relieve lunar en formato SLZ1 (las zonas de tools/zones.py).
 * © 2026 Santiago Roland, Sculptor Astro Soft. GNU General Public License, versión 3 o posterior.
 *
 * Un .slz es una grilla cilíndrica de alturas en metros sobre la esfera de 1737,4 km (int16), con la fila 0 al
 * norte. La muestra (i, j) está en el centro del píxel:
 *     longitud = lon_min + (i + 0.5)/ppd,  latitud = lat_min + h/ppd − (j + 0.5)/ppd.
 * Cabecera de 32 bytes little-endian (ver tools/zones.py) y después zlib de los residuos del predictor
 * O + N − NO. Sin GTK: lo usan el programa, las pruebas y, traducido línea por línea, Lunar Observer. */
#ifndef SL_SLZ_H
#define SL_SLZ_H

#include <stdint.h>
#include <stddef.h>

typedef struct {
    int ppd, lat_min, lon_min, w, h, hmin, hmax, src;
    int16_t *v;   /* w·h alturas, fila 0 al norte */
} SlzGrid;

/* Lee un .slz entero. 0 si anduvo; −1 si no (err dice por qué). */
int slz_read(const char *path, SlzGrid *g, char *err, size_t errlen);
/* Lo mismo desde memoria (los bytes del archivo). */
int slz_decode(const unsigned char *buf, size_t len, SlzGrid *g, char *err, size_t errlen);
void slz_free(SlzGrid *g);

#endif
