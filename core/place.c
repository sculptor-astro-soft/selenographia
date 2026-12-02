/* Selenographia — ubicación de una imagen sobre la Luna.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "place.h"

#include <math.h>
#include <string.h>

#define D2R (M_PI / 180.0)
#define R2D (180.0 / M_PI)

void sl_place_img_to_disk(const SlPlace *p, double x, double y, double *xi, double *eta)
{
    double xp = p->mirror ? -x : x;
    *xi = p->a * xp - p->b * y + p->tx;
    *eta = p->b * xp + p->a * y + p->ty;
}

void sl_place_disk_to_img(const SlPlace *p, double xi, double eta, double *x, double *y)
{
    double s2 = p->a * p->a + p->b * p->b;
    double u = xi - p->tx, v = eta - p->ty;
    double xp = s2 > 0 ? (p->a * u + p->b * v) / s2 : 0;
    *y = s2 > 0 ? (-p->b * u + p->a * v) / s2 : 0;
    *x = p->mirror ? -xp : xp;
}

double sl_place_radius_px(const SlPlace *p)
{
    double s = hypot(p->a, p->b);
    return s > 0 ? 1.0 / s : 0;
}

double sl_place_angle(const SlPlace *p)
{
    return atan2(p->b, p->a) * R2D;
}

void sl_place_center(const SlPlace *p, double *cx, double *cy)
{
    sl_place_disk_to_img(p, 0, 0, cx, cy);
}

void sl_place_from_circle(SlPlace *p, double cx, double cy, double r_px, double theta_deg, int mirror)
{
    memset(p, 0, sizeof *p);
    p->mirror = mirror;
    p->a = cos(theta_deg * D2R) / r_px;
    p->b = sin(theta_deg * D2R) / r_px;
    double cxp = mirror ? -cx : cx;
    p->tx = -(p->a * cxp - p->b * cy);
    p->ty = -(p->b * cxp + p->a * cy);
    p->ok = r_px > 0;
}

void sl_place_residuals(SlPlace *p, const SlTie *t, int n)
{
    double r = sl_place_radius_px(p), ss = 0, mx = 0;
    for (int i = 0; i < n; i++) {
        double xi, eta;
        sl_place_img_to_disk(p, t[i].x, t[i].y, &xi, &eta);
        double d = hypot(xi - t[i].xi, eta - t[i].eta) * r;
        ss += d * d;
        if (d > mx) mx = d;
    }
    p->rms_px = n > 0 ? sqrt(ss / n) : 0;
    p->max_px = mx;
}

int sl_place_rotation(SlPlace *p, double cx, double cy, double r_px, int mirror, const SlTie *t, int n)
{
    if (r_px <= 0 || n < 1) return 0;
    /* El giro que lleva los vectores (imagen − centro) a los del disco: promedio pesado por la
     * distancia al centro (los puntos cerca del centro dicen poco del giro). */
    double sc = 0, ss = 0;
    double cxp = mirror ? -cx : cx;
    for (int i = 0; i < n; i++) {
        double ux = (mirror ? -t[i].x : t[i].x) - cxp, uy = t[i].y - cy;
        double dx = t[i].xi, dy = t[i].eta;
        sc += ux * dx + uy * dy;
        ss += ux * dy - uy * dx;
    }
    if (sc == 0 && ss == 0) return 0;
    sl_place_from_circle(p, cx, cy, r_px, atan2(ss, sc) * R2D, mirror);
    sl_place_residuals(p, t, n);
    return 1;
}

/* Semejanza por mínimos cuadrados con paridad dada (Umeyama, en 2D). */
static int solve_one(SlPlace *p, const SlTie *t, int n, double r_px, int mirror)
{
    double mx = 0, my = 0, mu = 0, mv = 0;
    for (int i = 0; i < n; i++) {
        mx += mirror ? -t[i].x : t[i].x;
        my += t[i].y;
        mu += t[i].xi;
        mv += t[i].eta;
    }
    mx /= n; my /= n; mu /= n; mv /= n;
    double sc = 0, ss = 0, sxx = 0;
    for (int i = 0; i < n; i++) {
        double ux = (mirror ? -t[i].x : t[i].x) - mx, uy = t[i].y - my;
        double dx = t[i].xi - mu, dy = t[i].eta - mv;
        sc += ux * dx + uy * dy;
        ss += ux * dy - uy * dx;
        sxx += ux * ux + uy * uy;
    }
    if (sxx <= 0) return 0;
    double a, b;
    if (r_px > 0) {
        double th = atan2(ss, sc);
        a = cos(th) / r_px;
        b = sin(th) / r_px;
    } else {
        a = sc / sxx;
        b = ss / sxx;
    }
    if (a == 0 && b == 0) return 0;
    memset(p, 0, sizeof *p);
    p->mirror = mirror;
    p->a = a;
    p->b = b;
    p->tx = mu - (a * mx - b * my);
    p->ty = mv - (b * mx + a * my);
    p->ok = 1;
    sl_place_residuals(p, t, n);
    return 1;
}

int sl_place_solve(SlPlace *p, const SlTie *t, int n, double r_px, int mirror)
{
    if (n < 2) return 0;
    if (mirror >= 0 || n < 3) return solve_one(p, t, n, r_px, mirror > 0);
    SlPlace p0, p1;
    int ok0 = solve_one(&p0, t, n, r_px, 0), ok1 = solve_one(&p1, t, n, r_px, 1);
    if (!ok0 && !ok1) return 0;
    *p = (!ok1 || (ok0 && p0.rms_px <= p1.rms_px)) ? p0 : p1;
    return 1;
}
