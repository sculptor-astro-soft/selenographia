/* Selenographia — fechas: día juliano, calendario y texto ISO.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior.
 * (Las mismas funciones que la efeméride de Heliographia, con el prefijo sl_.) */
#ifndef SL_TIME_H
#define SL_TIME_H

/* Día juliano de una fecha y hora del calendario gregoriano. */
double sl_jd(int y, int mo, int d, int h, int mi, double s);
void   sl_cal(double jd, int *y, int *mo, int *d, int *h, int *mi, double *s);

/* "2026-12-01T13:45:00", "2026-12-01 13:45" o "2026-12-01". 1 si se pudo. */
int    sl_parse_iso(const char *s, double *jd);
/* "2026-12-01T13:45:00Z" (sep = 'T') o "2026-12-01 13:45" (sep = ' ', sin segundos ni Z). */
void   sl_fmt_iso(double jd, char *out, int len, char sep);
double sl_jd_now(void);

/* ΔT = TT − UT en segundos (Espenak y Meeus, 2006). */
double sl_delta_t(double jd_ut);

#endif
