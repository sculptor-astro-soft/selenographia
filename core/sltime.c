/* Selenographia — fechas (Meeus, cap. 7).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "sltime.h"

#include <math.h>
#include <stdio.h>
#include <time.h>

double sl_jd(int y, int mo, int d, int h, int mi, double s)
{
    if (mo <= 2) { y--; mo += 12; }
    int a = y / 100, b = 2 - a + a / 4;
    double day = d + (h + mi / 60.0 + s / 3600.0) / 24.0;
    return floor(365.25 * (y + 4716)) + floor(30.6001 * (mo + 1)) + day + b - 1524.5;
}

void sl_cal(double jd, int *y, int *mo, int *d, int *h, int *mi, double *s)
{
    /* Redondeo a la milésima de segundo para no mostrar 59.9999 s. */
    jd = floor(jd * 86400000.0 + 0.5) / 86400000.0;
    double z = floor(jd + 0.5), f = jd + 0.5 - z;
    double alpha = floor((z - 1867216.25) / 36524.25);
    double a = z + 1 + alpha - floor(alpha / 4);
    double b = a + 1524, c = floor((b - 122.1) / 365.25);
    double dd = floor(365.25 * c), e = floor((b - dd) / 30.6001);
    *d = (int)(b - dd - floor(30.6001 * e));
    *mo = (int)(e < 14 ? e - 1 : e - 13);
    *y = (int)(*mo > 2 ? c - 4716 : c - 4715);
    double secs = f * 86400.0;
    *h = (int)(secs / 3600);
    secs -= *h * 3600.0;
    *mi = (int)(secs / 60);
    *s = secs - *mi * 60.0;
}

int sl_parse_iso(const char *str, double *jd)
{
    int y, mo, d, h = 0, mi = 0;
    double s = 0;
    char sep;
    if (!str) return 0;
    int n = sscanf(str, "%d-%d-%d%c%d:%d:%lf", &y, &mo, &d, &sep, &h, &mi, &s);
    if (n < 3) return 0;
    if (n > 3 && sep != 'T' && sep != ' ' && sep != 't') return 0;
    if (n > 3 && n < 6) return 0;   /* hora incompleta */
    if (mo < 1 || mo > 12 || d < 1 || d > 31 || h < 0 || h > 23 || mi < 0 || mi > 59 || s < 0 || s >= 61)
        return 0;
    *jd = sl_jd(y, mo, d, h, mi, s);
    return 1;
}

void sl_fmt_iso(double jd, char *out, int len, char sep)
{
    int y, mo, d, h, mi;
    double s;
    sl_cal(jd + (sep == ' ' ? 30.0 / 86400.0 : 0.5 / 86400.0), &y, &mo, &d, &h, &mi, &s);
    if (sep == ' ')
        snprintf(out, (size_t)len, "%04d-%02d-%02d %02d:%02d", y, mo, d, h, mi);
    else
        snprintf(out, (size_t)len, "%04d-%02d-%02dT%02d:%02d:%02dZ", y, mo, d, h, mi, (int)s);
}

double sl_jd_now(void)
{
    return 2440587.5 + (double)time(NULL) / 86400.0;
}

double sl_delta_t(double jd)
{
    double y = 2000.0 + (jd - 2451544.5) / 365.2425;
    double t;
    if (y < 1986) { t = y - 1975; return 45.45 + 1.067 * t - t * t / 260 - t * t * t / 718; }
    if (y < 2005) {
        t = y - 2000;
        return 63.86 + t * (0.3345 + t * (-0.060374 + t * (0.0017275 + t * (0.000651814 + t * 0.00002373599))));
    }
    if (y < 2050) { t = y - 2000; return 62.92 + t * (0.32217 + t * 0.005589); }
    if (y < 2150) { double u = (y - 1820) / 100; return -20 + 32 * u * u - 0.5628 * (2150 - y); }
    double u = (y - 1820) / 100;
    return -20 + 32 * u * u;
}
