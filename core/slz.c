/* core/slz.c — lector de relieve lunar en formato SLZ1. Ver slz.h y tools/zones.py.
 * © 2026 Santiago Roland, Sculptor Astro Soft. GNU General Public License, versión 3 o posterior. */
#include "slz.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

static unsigned rd16(const unsigned char *p) { return p[0] | (unsigned)p[1] << 8; }
static uint32_t rd32(const unsigned char *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static int sd16(const unsigned char *p) { return (int16_t)rd16(p); }

int slz_decode(const unsigned char *b, size_t len, SlzGrid *g, char *err, size_t errlen)
{
    memset(g, 0, sizeof *g);
    if (len < 32 || memcmp(b, "SLZ1", 4) != 0) {
        snprintf(err, errlen, "no es un archivo SLZ1");
        return -1;
    }
    g->ppd = (int)rd16(b + 4);
    g->lat_min = sd16(b + 6);
    g->lon_min = sd16(b + 8);
    g->w = (int)rd16(b + 10);
    g->h = (int)rd16(b + 12);
    g->hmin = sd16(b + 14);
    g->hmax = sd16(b + 16);
    g->src = (int)rd16(b + 18);
    uint32_t zlen = rd32(b + 20);
    if (g->ppd <= 0 || g->w <= 0 || g->h <= 0 || zlen > len - 32) {
        snprintf(err, errlen, "cabecera SLZ1 dañada");
        return -1;
    }
    size_t n = (size_t)g->w * g->h;
    unsigned char *res = malloc(n * 2);
    g->v = malloc(n * sizeof(int16_t));
    if (!res || !g->v) {
        free(res);
        slz_free(g);
        snprintf(err, errlen, "sin memoria");
        return -1;
    }
    uLongf out = (uLongf)(n * 2);
    if (uncompress(res, &out, b + 32, zlen) != Z_OK || out != n * 2) {
        free(res);
        slz_free(g);
        snprintf(err, errlen, "datos SLZ1 dañados");
        return -1;
    }
    /* v = (r + O + N − NO) mod 65536; O, N, NO = 0 fuera de la grilla. */
    for (int j = 0; j < g->h; j++) {
        const unsigned char *r = res + (size_t)j * g->w * 2;
        int16_t *row = g->v + (size_t)j * g->w;
        const int16_t *up = j > 0 ? row - g->w : NULL;
        int left = 0, upleft = 0;
        for (int i = 0; i < g->w; i++) {
            int u = up ? up[i] : 0;
            int v = (int)(uint16_t)(rd16(r + 2 * i) + left + u - upleft);
            row[i] = (int16_t)v;
            left = row[i];
            upleft = u;
        }
    }
    free(res);
    return 0;
}

int slz_read(const char *path, SlzGrid *g, char *err, size_t errlen)
{
    memset(g, 0, sizeof *g);
    FILE *f = fopen(path, "rb");
    if (!f) {
        snprintf(err, errlen, "no se puede abrir %s", path);
        return -1;
    }
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *b = len > 0 ? malloc((size_t)len) : NULL;
    if (!b || fread(b, 1, (size_t)len, f) != (size_t)len) {
        free(b);
        fclose(f);
        snprintf(err, errlen, "no se puede leer %s", path);
        return -1;
    }
    fclose(f);
    int r = slz_decode(b, (size_t)len, g, err, errlen);
    free(b);
    return r;
}

void slz_free(SlzGrid *g)
{
    free(g->v);
    g->v = NULL;
}
