/* Selenographia — efeméride lunar (Meeus, caps. 11, 12, 13, 22, 25, 47, 48 y 53).
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "moon.h"
#include "sltime.h"

#include <math.h>
#include <string.h>

#include "meeus47.h"

#define D2R (M_PI / 180.0)
#define R2D (180.0 / M_PI)
#define AU_KM 149597870.7
#define EARTH_EQ_KM 6378.14
#define MOON_I 1.54242          /* inclinación del ecuador lunar medio (IAU) */

static double norm360(double a)
{
    a = fmod(a, 360.0);
    return a < 0 ? a + 360.0 : a;
}

static double norm180(double a)
{
    a = norm360(a);
    return a > 180.0 ? a - 360.0 : a;
}

static double poly(double T, double a0, double a1, double a2, double a3, double a4)
{
    return a0 + T * (a1 + T * (a2 + T * (a3 + T * a4)));
}

/* ---------- vectores ---------- */

static void vec_from(double lon, double lat, double v[3])
{
    v[0] = cos(lat * D2R) * cos(lon * D2R);
    v[1] = cos(lat * D2R) * sin(lon * D2R);
    v[2] = sin(lat * D2R);
}

static void vec_to(const double v[3], double *lon, double *lat)
{
    double r = sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    *lon = r > 0 ? atan2(v[1], v[0]) * R2D : 0;
    *lat = r > 0 ? asin(fmax(-1.0, fmin(1.0, v[2] / r))) * R2D : 0;
}

static void mat_mul(double a[3][3], double b[3][3], double out[3][3])
{
    double t[3][3];
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) t[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
    memcpy(out, t, sizeof t);
}

static void mat_vec(double a[3][3], const double v[3], double out[3])
{
    double t[3];
    for (int i = 0; i < 3; i++) t[i] = a[i][0] * v[0] + a[i][1] * v[1] + a[i][2] * v[2];
    memcpy(out, t, sizeof t);
}

static void mat_tvec(double a[3][3], const double v[3], double out[3])
{
    double t[3];
    for (int i = 0; i < 3; i++) t[i] = a[0][i] * v[0] + a[1][i] * v[1] + a[2][i] * v[2];
    memcpy(out, t, sizeof t);
}

/* Columnas: Oeste, Norte y hacia el observador, en ecuatoriales, para la dirección (α, δ). */
static void sky_basis(double ra, double dec, double e[3][3])
{
    double sa = sin(ra * D2R), ca = cos(ra * D2R), sd = sin(dec * D2R), cd = cos(dec * D2R);
    e[0][0] = sa;       e[0][1] = -sd * ca; e[0][2] = -cd * ca;
    e[1][0] = -ca;      e[1][1] = -sd * sa; e[1][2] = -cd * sa;
    e[2][0] = 0;        e[2][1] = cd;       e[2][2] = -sd;
}

/* ---------- Sol, nutación, tiempo sidéreo ---------- */

static void nutation(double T, double *dpsi, double *deps)
{
    double om = (125.04452 - 1934.136261 * T) * D2R;
    double L = (280.4665 + 36000.7698 * T) * D2R, Lm = (218.3165 + 481267.8813 * T) * D2R;
    *dpsi = (-17.20 * sin(om) - 1.32 * sin(2 * L) - 0.23 * sin(2 * Lm) + 0.21 * sin(2 * om)) / 3600.0;
    *deps = (9.20 * cos(om) + 0.57 * cos(2 * L) + 0.10 * cos(2 * Lm) - 0.09 * cos(2 * om)) / 3600.0;
}

static double mean_obliquity(double T)
{
    return 23.0 + (26.0 + (21.448 - T * (46.8150 + T * (0.00059 - T * 0.001813))) / 60.0) / 60.0;
}

void sl_sun(double jde, double *lambda, double *r_au, double *eps)
{
    double T = (jde - 2451545.0) / 36525.0;
    double L0 = norm360(280.46646 + 36000.76983 * T + 0.0003032 * T * T);
    double M = norm360(357.52911 + 35999.05029 * T - 0.0001537 * T * T);
    double ecc = 0.016708634 - 0.000042037 * T - 0.0000001267 * T * T;
    double C = (1.914602 - 0.004817 * T - 0.000014 * T * T) * sin(M * D2R)
             + (0.019993 - 0.000101 * T) * sin(2 * M * D2R) + 0.000289 * sin(3 * M * D2R);
    double nu = M + C;
    *r_au = 1.000001018 * (1 - ecc * ecc) / (1 + ecc * cos(nu * D2R));
    double dpsi, deps;
    nutation(T, &dpsi, &deps);
    *lambda = norm360(L0 + C - 0.00569 + dpsi);   /* aberración y nutación */
    *eps = mean_obliquity(T) + deps;
}

static void ecl_to_eq(double lam, double bet, double eps, double *ra, double *dec)
{
    double sl = sin(lam * D2R), cl = cos(lam * D2R), se = sin(eps * D2R), ce = cos(eps * D2R);
    double sb = sin(bet * D2R), cb = cos(bet * D2R);
    *ra = norm360(atan2(sl * ce * cb - sb * se, cl * cb) * R2D);
    *dec = asin(sb * ce + cb * se * sl) * R2D;
}

/* Tiempo sidéreo aparente de Greenwich, grados (cap. 12). */
static double gast(double jd_ut, double dpsi, double eps)
{
    double T = (jd_ut - 2451545.0) / 36525.0;
    double th = 280.46061837 + 360.98564736629 * (jd_ut - 2451545.0) + T * T * (0.000387933 - T / 38710000.0);
    return norm360(th + dpsi * cos(eps * D2R));
}

/* ---------- Luna geocéntrica (cap. 47) ---------- */

static void moon_position(double T, double *lam, double *bet, double *dist)
{
    double Lp = poly(T, 218.3164477, 481267.88123421, -0.0015786, 1.0 / 538841, -1.0 / 65194000);
    double D = poly(T, 297.8501921, 445267.1114034, -0.0018819, 1.0 / 545868, -1.0 / 113065000) * D2R;
    double M = poly(T, 357.5291092, 35999.0502909, -0.0001535, 1.0 / 24490000, 0) * D2R;
    double Mp = poly(T, 134.9633964, 477198.8675055, 0.0087414, 1.0 / 69699, -1.0 / 14712000) * D2R;
    double F = poly(T, 93.272095, 483202.0175233, -0.0036539, -1.0 / 3526000, 1.0 / 863310000) * D2R;
    double A1 = (119.75 + 131.849 * T) * D2R, A2 = (53.09 + 479264.29 * T) * D2R, A3 = (313.45 + 481266.484 * T) * D2R;
    double E = 1 - 0.002516 * T - 0.0000074 * T * T;
    double Lr = Lp * D2R;
    double sl = 3958 * sin(A1) + 1962 * sin(Lr - F) + 318 * sin(A2), sr = 0;
    double sb = -2235 * sin(Lr) + 382 * sin(A3) + 175 * sin(A1 - F) + 175 * sin(A1 + F)
              + 127 * sin(Lr - Mp) - 115 * sin(Lr + Mp);
    for (int i = 0; i < 60; i++) {
        const signed char *a = T47A_ARG[i];
        double arg = a[0] * D + a[1] * M + a[2] * Mp + a[3] * F;
        double e = a[1] == 0 ? 1 : (a[1] == 1 || a[1] == -1 ? E : E * E);
        sl += T47A_LR[i][0] * e * sin(arg);
        sr += T47A_LR[i][1] * e * cos(arg);
        const signed char *b = T47B_ARG[i];
        arg = b[0] * D + b[1] * M + b[2] * Mp + b[3] * F;
        e = b[1] == 0 ? 1 : (b[1] == 1 || b[1] == -1 ? E : E * E);
        sb += T47B_B[i] * e * sin(arg);
    }
    *lam = norm360(Lp + sl * 1e-6);
    *bet = sb * 1e-6;
    *dist = 385000.56 + sr * 1e-3;
}

/* ---------- libración y eje (cap. 53), geocéntricos ---------- */

typedef struct { double F, Om, rho, sigma, tau, dpsi, eps; } Lib53;

static void lib53_init(double T, double dpsi, double eps, Lib53 *k)
{
    k->F = poly(T, 93.272095, 483202.0175233, -0.0036539, -1.0 / 3526000, 1.0 / 863310000);
    k->Om = poly(T, 125.0445479, -1934.1362891, 0.0020754, 1.0 / 467441, -1.0 / 60616000);
    k->dpsi = dpsi;
    k->eps = eps;
    double D = poly(T, 297.8501921, 445267.1114034, -0.0018819, 1.0 / 545868, -1.0 / 113065000) * D2R;
    double M = poly(T, 357.5291092, 35999.0502909, -0.0001535, 1.0 / 24490000, 0) * D2R;
    double Mp = poly(T, 134.9633964, 477198.8675055, 0.0087414, 1.0 / 69699, -1.0 / 14712000) * D2R;
    double F = k->F * D2R, Om = k->Om * D2R;
    double E = 1 - 0.002516 * T - 0.0000074 * T * T;
    double K1 = (119.75 + 131.849 * T) * D2R, K2 = (72.56 + 20.186 * T) * D2R;
    k->rho = -0.02752 * cos(Mp) - 0.02245 * sin(F) + 0.00684 * cos(Mp - 2 * F) - 0.00293 * cos(2 * F)
           - 0.00085 * cos(2 * F - 2 * D) - 0.00054 * cos(Mp - 2 * D) - 0.00020 * sin(Mp + F)
           - 0.00020 * cos(Mp + 2 * F) - 0.00020 * cos(Mp - F) + 0.00014 * cos(Mp + 2 * F - 2 * D);
    k->sigma = -0.02816 * sin(Mp) + 0.02244 * cos(F) - 0.00682 * sin(Mp - 2 * F) - 0.00279 * sin(2 * F)
             - 0.00083 * sin(2 * F - 2 * D) + 0.00069 * sin(Mp - 2 * D) + 0.00040 * cos(Mp + F)
             - 0.00025 * sin(2 * Mp) - 0.00023 * sin(Mp + 2 * F) + 0.00020 * cos(Mp - F)
             + 0.00019 * sin(Mp - F) + 0.00013 * sin(Mp + 2 * F - 2 * D) - 0.00010 * cos(Mp - 3 * F);
    k->tau = 0.02520 * E * sin(M) + 0.00473 * sin(2 * Mp - 2 * F) - 0.00467 * sin(Mp) + 0.00396 * sin(K1)
           + 0.00276 * sin(2 * Mp - 2 * D) + 0.00196 * sin(Om) - 0.00183 * cos(Mp - F)
           + 0.00115 * sin(Mp - 2 * D) - 0.00096 * sin(Mp - D) + 0.00046 * sin(2 * F - 2 * D)
           - 0.00039 * sin(Mp - F) - 0.00032 * sin(Mp - M - D) + 0.00027 * sin(2 * Mp - M - 2 * D)
           + 0.00023 * sin(K2) - 0.00014 * sin(2 * D) + 0.00014 * cos(2 * Mp - 2 * F)
           - 0.00012 * sin(Mp - 2 * F) - 0.00012 * sin(2 * Mp) + 0.00011 * sin(2 * Mp - 2 * M - 2 * D);
}

/* λ sin nutación, β: libraciones óptica (lo, bo), física (lp, bp). */
static void lib53(const Lib53 *k, double lam, double bet, double *lo, double *bo, double *lp, double *bp)
{
    double I = MOON_I * D2R, W = (lam - k->Om) * D2R, b = bet * D2R;
    double A = atan2(sin(W) * cos(b) * cos(I) - sin(b) * sin(I), cos(W) * cos(b));
    *lo = norm180(A * R2D - k->F);
    *bo = asin(-sin(W) * cos(b) * sin(I) - sin(b) * cos(I)) * R2D;
    *lp = -k->tau + (k->rho * cos(A) + k->sigma * sin(A)) * tan(*bo * D2R);
    *bp = k->sigma * cos(A) - k->rho * sin(A);
}

static double pa53(const Lib53 *k, double ra_app, double b_total)
{
    double I = MOON_I * D2R;
    double V = (k->Om + k->dpsi + k->sigma / sin(I)) * D2R;
    double X = sin(I + k->rho * D2R) * sin(V);
    double Y = sin(I + k->rho * D2R) * cos(V) * cos(k->eps * D2R) - cos(I + k->rho * D2R) * sin(k->eps * D2R);
    double w = atan2(X, Y);
    double s = sqrt(X * X + Y * Y) * cos(ra_app * D2R - w) / cos(b_total * D2R);
    return norm360(asin(fmax(-1.0, fmin(1.0, s))) * R2D);
}

/* Matriz globo → cielo para un punto subobservador (l, b) y un ángulo del eje P. */
static void body_to_sky(double l, double b, double P, double m[3][3])
{
    double cl = cos(l * D2R), sl = sin(l * D2R), cb = cos(b * D2R), sb = sin(b * D2R);
    double cp = cos(P * D2R), sp = sin(P * D2R);
    double rz[3][3] = { { cl, sl, 0 }, { -sl, cl, 0 }, { 0, 0, 1 } };          /* Rz(−l) */
    double bb[3][3] = { { 0, 1, 0 }, { -sb, 0, cb }, { cb, 0, sb } };
    double rp[3][3] = { { cp, -sp, 0 }, { sp, cp, 0 }, { 0, 0, 1 } };
    double t[3][3];
    mat_mul(bb, rz, t);
    mat_mul(rp, t, m);
}

/* ---------- todo junto ---------- */

void sl_moon_tt(double jde, double jd_ut, const SlSite *site, SlMoon *m)
{
    memset(m, 0, sizeof *m);
    m->jd = jd_ut;
    m->jde = jde;
    m->delta_t = (jde - jd_ut) * 86400.0;
    double T = (jde - 2451545.0) / 36525.0;
    double dpsi, deps;
    nutation(T, &dpsi, &deps);
    double eps = mean_obliquity(T) + deps;

    double lam, bet, dist;
    moon_position(T, &lam, &bet, &dist);
    m->lambda = norm360(lam + dpsi);
    m->beta = bet;
    m->dist_km = dist;
    ecl_to_eq(m->lambda, bet, eps, &m->ra, &m->dec);

    double slam, sr;
    sl_sun(jde, &slam, &sr, &(double){ 0 });
    m->sun_lambda = slam;
    m->sun_r_au = sr;
    ecl_to_eq(slam, 0, eps, &m->sun_ra, &m->sun_dec);

    /* Libración y eje geocéntricos (cap. 53). */
    Lib53 k;
    lib53_init(T, dpsi, eps, &k);
    lib53(&k, lam, bet, &m->l_opt, &m->b_opt, &m->l_phys, &m->b_phys);
    m->l_geo = norm180(m->l_opt + m->l_phys);
    m->b_geo = m->b_opt + m->b_phys;
    m->P_geo = pa53(&k, m->ra, m->b_geo);

    /* Globo → ecuatorial. */
    double msky[3][3], eg[3][3], q[3][3];
    body_to_sky(m->l_geo, m->b_geo, m->P_geo, msky);
    sky_basis(m->ra, m->dec, eg);
    mat_mul(eg, msky, q);

    double mv[3], sv[3], obs[3] = { 0, 0, 0 };
    vec_from(m->ra, m->dec, mv);
    vec_from(m->sun_ra, m->sun_dec, sv);
    for (int i = 0; i < 3; i++) { mv[i] *= dist; sv[i] *= sr * AU_KM; }

    double theta = gast(jd_ut, dpsi, eps);
    double phi = 0, lst = theta;
    if (site) {
        phi = site->lat;
        lst = norm360(theta + site->lon);
        double u = atan(0.99664719 * tan(phi * D2R));
        double h = site->alt_m / 6378140.0;
        double rs = 0.99664719 * sin(u) + h * sin(phi * D2R), rc = cos(u) + h * cos(phi * D2R);
        obs[0] = EARTH_EQ_KM * rc * cos(lst * D2R);
        obs[1] = EARTH_EQ_KM * rc * sin(lst * D2R);
        obs[2] = EARTH_EQ_KM * rs;
        m->topo = 1;
    }
    double tv[3] = { mv[0] - obs[0], mv[1] - obs[1], mv[2] - obs[2] };
    m->dist_t_km = sqrt(tv[0] * tv[0] + tv[1] * tv[1] + tv[2] * tv[2]);
    vec_to(tv, &m->ra_t, &m->dec_t);
    m->ra_t = norm360(m->ra_t);
    m->sd = 358473400.0 / m->dist_t_km;
    m->hp = asin(EARTH_EQ_KM / dist) * R2D;

    /* Altura, azimut, ángulo paraláctico (para un sitio; sin sitio, en el meridiano de Greenwich y el ecuador). */
    double H = norm180(lst - m->ra_t);
    double sp = sin(phi * D2R), cp = cos(phi * D2R), sd = sin(m->dec_t * D2R), cd = cos(m->dec_t * D2R);
    m->ha = H;
    m->alt = asin(sp * sd + cp * cd * cos(H * D2R)) * R2D;
    m->az = norm360(atan2(sin(H * D2R), cos(H * D2R) * sp - tan(m->dec_t * D2R) * cp) * R2D + 180.0);
    m->q = atan2(sin(H * D2R), tan(phi * D2R) * cd - sd * cos(H * D2R)) * R2D;
    double Hs = norm180(lst - m->sun_ra);
    m->sun_alt = asin(sp * sin(m->sun_dec * D2R) + cp * cos(m->sun_dec * D2R) * cos(Hs * D2R)) * R2D;

    /* Globo visto desde el sitio. */
    double et[3][3];
    sky_basis(m->ra_t, m->dec_t, et);
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) m->rot[i][j] = et[0][i] * q[0][j] + et[1][i] * q[1][j] + et[2][i] * q[2][j];
    double toward[3] = { 0, 0, 1 }, sub[3], pole[3] = { 0, 0, 1 }, ps[3];
    mat_tvec(m->rot, toward, sub);
    vec_to(sub, &m->l, &m->b);
    mat_vec(m->rot, pole, ps);
    m->P = norm360(atan2(-ps[0], ps[1]) * R2D);

    /* Sol sobre la Luna: dirección Luna → Sol en el globo. */
    double ms[3] = { sv[0] - mv[0], sv[1] - mv[1], sv[2] - mv[2] }, sb[3];
    mat_tvec(q, ms, sb);
    vec_to(sb, &m->sun_l, &m->sun_b);
    m->colong = norm360(90.0 - m->sun_l);

    /* Iluminación (cap. 48), desde el sitio. */
    double to_obs[3] = { -tv[0], -tv[1], -tv[2] };
    double dot = ms[0] * to_obs[0] + ms[1] * to_obs[1] + ms[2] * to_obs[2];
    double n1 = sqrt(ms[0] * ms[0] + ms[1] * ms[1] + ms[2] * ms[2]);
    m->phase_angle = acos(fmax(-1.0, fmin(1.0, dot / (n1 * m->dist_t_km)))) * R2D;
    m->illum = (1 + cos(m->phase_angle * D2R)) / 2;
    m->elong = norm360(m->lambda - m->sun_lambda);
    m->waxing = m->elong < 180.0;
    double da = (m->sun_ra - m->ra_t) * D2R, d0 = m->sun_dec * D2R, dm = m->dec_t * D2R;
    m->chi = norm360(atan2(cos(d0) * sin(da), sin(d0) * cos(dm) - cos(d0) * sin(dm) * cos(da)) * R2D);
}

static void moon_quick(double jd_ut, const SlSite *site, SlMoon *m)
{
    sl_moon_tt(jd_ut + sl_delta_t(jd_ut) / 86400.0, jd_ut, site, m);
}

void sl_moon(double jd_ut, const SlSite *site, SlMoon *m)
{
    moon_quick(jd_ut, site, m);
    m->age = jd_ut - sl_prev_new_moon(jd_ut);
}

double sl_prev_new_moon(double jd)
{
    SlMoon m;
    moon_quick(jd, NULL, &m);
    double t = jd - m.elong / 12.1907;
    for (int i = 0; i < 6; i++) {
        moon_quick(t, NULL, &m);
        double e = norm180(m.elong);
        t -= e / 12.1907;
        if (fabs(e) < 1e-5) break;
    }
    if (t > jd) t -= 29.530589;
    return t;
}

double sl_next_colong(double jd, double c)
{
    SlMoon m;
    moon_quick(jd, NULL, &m);
    double t = jd + norm360(c - m.colong) / 12.1907;
    for (int i = 0; i < 8; i++) {
        moon_quick(t, NULL, &m);
        double e = norm180(c - m.colong);
        t += e / 12.1907;
        if (fabs(e) < 0.005) break;
    }
    if (t < jd) t += 29.530589;
    return t;
}

double sl_sun_alt_at(const SlMoon *m, double lon, double lat)
{
    double s[3], u[3];
    vec_from(lon, lat, s);
    vec_from(m->sun_l, m->sun_b, u);
    return asin(fmax(-1.0, fmin(1.0, s[0] * u[0] + s[1] * u[1] + s[2] * u[2]))) * R2D;
}

double sl_sel_to_disk(const SlMoon *m, double lon, double lat, double *xi, double *eta)
{
    double s[3], d[3];
    vec_from(lon, lat, s);
    mat_vec((double (*)[3])m->rot, s, d);
    *xi = d[0];
    *eta = d[1];
    return d[2];
}

int sl_disk_to_sel(const SlMoon *m, double xi, double eta, double *lon, double *lat)
{
    double r2 = xi * xi + eta * eta;
    if (r2 > 1.0) return 0;
    double d[3] = { xi, eta, sqrt(1.0 - r2) }, s[3];
    mat_tvec((double (*)[3])m->rot, d, s);
    vec_to(s, lon, lat);
    *lon = norm180(*lon);
    return 1;
}

void sl_moon_riseset(double jd0, const SlSite *site, double *rise, double *transit, double *set)
{
    *rise = *transit = *set = NAN;
    const int N = 144;
    double ft[145], ht[145];
    SlMoon m;
    for (int i = 0; i <= N; i++) {
        double t = jd0 + (double)i / N;
        moon_quick(t, site, &m);
        ft[i] = m.alt + 0.5667 + m.sd / 3600.0;
        ht[i] = m.ha;
    }
    for (int i = 0; i < N; i++) {
        double t0 = jd0 + (double)i / N, t1 = jd0 + (double)(i + 1) / N;
        int up = ft[i] < 0 && ft[i + 1] >= 0, down = ft[i] >= 0 && ft[i + 1] < 0;
        int tr = ht[i] < 0 && ht[i + 1] >= 0 && ht[i + 1] - ht[i] < 90;
        if ((up && isnan(*rise)) || (down && isnan(*set))) {
            double a = t0, b = t1, fa = ft[i];
            for (int k = 0; k < 30; k++) {
                double c = (a + b) / 2;
                moon_quick(c, site, &m);
                double fc = m.alt + 0.5667 + m.sd / 3600.0;
                if ((fc < 0) == (fa < 0)) { a = c; fa = fc; } else b = c;
            }
            if (up) *rise = (a + b) / 2; else *set = (a + b) / 2;
        }
        if (tr && isnan(*transit)) {
            double a = t0, b = t1;
            for (int k = 0; k < 30; k++) {
                double c = (a + b) / 2;
                moon_quick(c, site, &m);
                if (m.ha < 0) a = c; else b = c;
            }
            *transit = (a + b) / 2;
        }
    }
}
