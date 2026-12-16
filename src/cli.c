/* Selenographia — línea de comandos sin ventana.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "cli.h"
#include "imgload.h"
#include "moonmap.h"
#include "session.h"
#include "settings.h"
#include "version.h"
#include "../core/sltime.h"
#include "i18n.h"

#include <glib.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "../core/sas_compat.h"

static void usage(FILE *f)
{
    fprintf(f,
        _("Selenographia %s — la Luna: efeméride, atlas y observaciones.\n\n"
        "Uso: selenographia [opciones]          (sin acciones abre la ventana)\n\n"
        "  --ephem [FECHA]             efeméride lunar: fase, edad, colongitud, libración, eje,\n"
        "                              semidiámetro, salida y puesta\n"
        "  --map ARCHIVO.png [FECHA]   mapa de la Luna de ese momento\n"
        "        [--size PX] [--south | --north] [--mirror] [--grid] [--print] [--night]\n"
        "        [--schematic]  (la Luna esquemática en vez del mosaico LRO)\n"
        "        [--zoom Z] [--center FORMACIÓN]\n"
        "  --tonight [FECHA]           formaciones cerca del terminador (sombras largas)\n"
        "        [--min KM] [--max-alt GRADOS]\n"
        "  --feature NOMBRE [FECHA]    datos de una formación y altura del Sol sobre ella\n"
        "  --search TEXTO              busca formaciones por nombre (también en inglés)\n"
        "  --colong GRADOS [FECHA] [--count N]  próximas fechas con esa colongitud\n"
        "  --instruments               lista los instrumentos\n"
        "  --new-instrument NOMBRE [--focal MM] [--pixel UM] [--aperture MM] [--sensor ANCHOxALTO]\n"
        "        [--scale SEG/PX] [--method imaging|afocal|visual] [--mirror]\n"
        "                              agrega un instrumento\n"
        "  --list                      lista las observaciones\n"
        "  --show OBS                  muestra una observación (id o carpeta)\n"
        "  --new --instrument ID [--date FECHA] [--observer NOMBRE] [--target TEXTO]\n"
        "        [--import ARCHIVOS…] [--drawing ARCHIVOS…]\n"
        "                              crea una observación (fecha UT, por defecto ahora)\n"
        "  --obs OBS --import ARCHIVOS… | --drawing ARCHIVOS…   agrega imágenes o dibujos\n"
        "  --mark OBS N FORMACIÓN X Y  marca una formación en la imagen N (píxeles FITS, desde 1)\n"
        "                              y vuelve a ubicar la imagen\n"
        "  --seal OBS                  sella (cierra) una observación\n"
        "  --site LAT,LON[,ALT]        sitio del observador (por defecto el de Preferencias)\n"
        "  --geocentric                sin sitio: efeméride geocéntrica\n"
        "  --data DIR                  carpeta de datos (por defecto ~/.local/share/selenographia)\n"
        "  --version, --help\n\n"
        "FECHA: 2026-12-01T23:30:00 o \"2026-12-01 23:30\" (UT); por defecto, ahora.\n"
        "Longitudes del sitio positivas al Este (Montevideo: -34.90,-56.17).\n"), SL_VERSION);
}

int sl_cli_wants(int argc, char **argv)
{
    static const char *acts[] = { "--ephem", "--map", "--tonight", "--feature", "--search", "--colong", "--instruments",
                                  "--new-instrument", "--new-instrument",
                                  "--list", "--show", "--new", "--obs", "--seal", "--mark", "--version", "--help", "-h", NULL };
    for (int i = 1; i < argc; i++)
        for (int k = 0; acts[k]; k++)
            if (!strcmp(argv[i], acts[k])) return 1;
    return 0;
}

static const char *opt(int argc, char **argv, const char *name)
{
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], name)) return argv[i + 1];
    return NULL;
}

static int flag(int argc, char **argv, const char *name)
{
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], name)) return 1;
    return 0;
}

/* El argumento que sigue a una acción, si no es otra opción. */
static const char *arg_after(int argc, char **argv, const char *name, int skip)
{
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], name)) {
            int j = i + 1 + skip;
            if (j < argc && strncmp(argv[j], "--", 2)) return argv[j];
            return NULL;
        }
    return NULL;
}

static int get_date(const char *s, double *jd)
{
    if (!s) { *jd = sl_jd_now(); return 1; }
    if (!sl_parse_iso(s, jd)) {
        fprintf(stderr, _("fecha no válida: %s\n"), s);
        return 0;
    }
    return 1;
}

static const SlSite *get_site(int argc, char **argv, const Settings *st, SlSite *buf)
{
    if (flag(argc, argv, "--geocentric")) return NULL;
    const char *s = opt(argc, argv, "--site");
    if (s) {
        memset(buf, 0, sizeof *buf);
        if (sscanf(s, "%lf,%lf,%lf", &buf->lat, &buf->lon, &buf->alt_m) >= 2) return buf;
        fprintf(stderr, _("sitio no válido: %s (LAT,LON[,ALT])\n"), s);
    }
    if (st->has_site) { *buf = st->site; return buf; }
    return NULL;
}

static int load_features(SlFeatures *fs)
{
    char p[1200], err[256];
    snprintf(p, sizeof p, "%s/moon/features.tsv", app_datadir());
    if (sl_features_load(p, fs, err, sizeof err) != 0) {
        fprintf(stderr, "%s\n", err);
        return 0;
    }
    return 1;
}

static void fmt_time(double jd, char *out, size_t n)
{
    if (isnan(jd)) snprintf(out, n, "—");
    else sl_fmt_iso(jd, out, (int)n, ' ');
}

static void print_ephem(const SlMoon *m, const SlSite *site)
{
    char d[40], lib[96];
    sl_fmt_iso(m->jd, d, sizeof d, ' ');
    moonmap_libration_text(m, lib, sizeof lib);
    if (site) printf(_("Fecha             %s UT, desde %.4f, %.4f (%s)\n"), d, site->lat, site->lon,
                     site->name[0] ? site->name : _("sitio"));
    else printf(_("Fecha             %s UT, geocéntrica\n"), d);
    printf(_("Edad              %.2f días (%s)\n"), m->age, m->waxing ? _("creciente") : _("menguante"));
    printf(_("Iluminada         %.1f %%   ángulo de fase %.2f°   limbo brillante %.1f°\n"), m->illum * 100,
           m->phase_angle, m->chi);
    printf(_("Colongitud        %.3f°   Sol en latitud selenográfica %+.3f°\n"), m->colong, m->sun_b);
    printf(_("Libración         l %+.3f°  b %+.3f°  (%s)\n"), m->l, m->b, lib);
    printf(_("  geocéntrica     l %+.3f°  b %+.3f°  (óptica %+.3f° %+.3f°, física %+.3f° %+.3f°)\n"), m->l_geo,
           m->b_geo, m->l_opt, m->b_opt, m->l_phys, m->b_phys);
    printf(_("Eje (P)           %.3f°\n"), m->P);
    printf(_("Semidiámetro      %.1f″   distancia %.0f km   paralaje %.4f°\n"), m->sd, m->dist_t_km, m->hp);
    printf(_("Posición          AR %.4f°  Dec %+.4f°  (aparente%s)\n"), m->ra_t, m->dec_t,
           m->topo ? _(", topocéntrica") : "");
    if (site) {
        printf(_("Altura            %.2f°   azimut %.2f°   Sol a %.1f°\n"), m->alt, m->az, m->sun_alt);
        double r, t, s;
        sl_moon_riseset(floor(m->jd - 0.5) + 0.5, site, &r, &t, &s);
        char a[40], b[40], c[40];
        fmt_time(r, a, sizeof a);
        fmt_time(t, b, sizeof b);
        fmt_time(s, c, sizeof c);
        printf(_("Ese día (UT)      sale %s · tránsito %s · se pone %s\n"), a, b, c);
    }
}

static void print_feature(const SlFeatures *fs, int k, const SlMoon *m)
{
    const SlFeature *f = &fs->f[k];
    double xi, eta;
    double z = sl_sel_to_disk(m, f->lon, f->lat, &xi, &eta);
    double alt = sl_sun_alt_at(m, f->lon, f->lat);
    printf("%s", f->name);
    if (f->alias[0]) printf(" (%s)", f->alias);
    printf(_(" — %s"), sl_ftype_name(f->type));
    if (f->diam > 0) printf(_(", %.1f km"), f->diam);
    printf(_("\n  latitud %+.3f°  longitud %+.3f°"), f->lat, f->lon);
    if (z < 0) printf(_("  — del otro lado de la Luna ahora\n"));
    else {
        printf(_("  — en el disco a %.3f radios del centro\n"), hypot(xi, eta));
        printf(_("  Sol a %.1f° sobre el horizonte lunar"), alt);
        if (alt < 0) printf(_(" (noche lunar)"));
        else if (alt < 10) printf(_(" (sombras largas: buen momento)"));
        printf("\n");
    }
    /* Amanecer y atardecer: colongitud con Sol a 0° en la longitud de la formación. */
    double c_rise = fmod(360.0 - f->lon + 720.0, 360.0), c_set = fmod(180.0 - f->lon + 720.0, 360.0);
    double tr = sl_next_colong(m->jd, c_rise), ts = sl_next_colong(m->jd, c_set);
    char a[40], b[40];
    fmt_time(tr, a, sizeof a);
    fmt_time(ts, b, sizeof b);
    printf(_("  próximo amanecer (colongitud %.1f°): %s UT\n  próximo atardecer (colongitud %.1f°): %s UT\n"),
           c_rise, a, c_set, b);
}

/* Texto con ancho fijo en caracteres (no en bytes: "cráter" ocupa 6). */
static const char *padded(const char *t, int w, char *buf, size_t n)
{
    int len = (int)g_utf8_strlen(t, -1);
    snprintf(buf, n, "%s%*s", t, len < w ? w - len : 0, "");
    return buf;
}

static SlObs *open_obs(const char *ref)
{
    char dir[1200], err[256];
    struct stat st;
    if (stat(ref, &st) == 0 && S_ISDIR(st.st_mode)) snprintf(dir, sizeof dir, "%s", ref);
    else snprintf(dir, sizeof dir, "%s/observations/%s", sl_data_dir(), ref);
    SlObs *o = sl_obs_load(dir, err, sizeof err);
    if (!o) fprintf(stderr, "%s\n", err);
    return o;
}

static const char *PLACE_NAME[] = { N_("sin ubicar"), N_("limbo"), N_("formaciones"), N_("a mano") };

static void print_obs(const SlObs *o)
{
    char d[40];
    sl_fmt_iso(o->jd, d, sizeof d, ' ');
    SlMoon m;
    sl_obs_moon(o, NULL, &m);
    printf(_("%s\n  %s UT · %s · %s%s\n"), o->id, d, o->instr.name[0] ? o->instr.name : o->instrument,
           o->observer, o->sealed ? _(" · sellada") : "");
    if (o->target[0]) printf(_("  zona: %s\n"), o->target);
    printf(_("  colongitud %.2f° · libración %+.2f° %+.2f° · iluminada %.0f %% · edad %.1f d\n"), m.colong, m.l, m.b,
           m.illum * 100, m.age);
    for (int i = 0; i < o->nimages; i++) {
        const SlImage *im = &o->images[i];
        const char *b = sas_last_sep(im->path);
        printf(_("  %2d %s %s  %d×%d  %s"), i + 1, im->kind == SL_KIND_DRAWING ? _("dibujo") : _("imagen"),
               b ? b + 1 : im->path, im->w, im->h, _(PLACE_NAME[im->placement]));
        if (im->place.ok) printf(_(" (radio %.0f px, giro %.1f°%s, residuo %.1f px)"), sl_place_radius_px(&im->place),
                                 sl_place_angle(&im->place), im->place.mirror ? _(", espejada") : "", im->place.rms_px);
        printf("\n");
    }
    if (o->note[0]) printf(_("  nota: %s\n"), o->note);
    for (int i = 0; i < o->nnotes; i++) {
        sl_fmt_iso(o->notes_after[i].jd, d, sizeof d, ' ');
        printf(_("  nota del %s: %s\n"), d, o->notes_after[i].text);
    }
}

static int import_files(SlObs *o, int argc, char **argv, const SlFeatures *fs)
{
    int bad = 0;
    SlImageKind kind = SL_KIND_IMAGE;
    int on = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--import")) { on = 1; kind = SL_KIND_IMAGE; continue; }
        if (!strcmp(argv[i], "--drawing")) { on = 1; kind = SL_KIND_DRAWING; continue; }
        if (!strncmp(argv[i], "--", 2)) { on = 0; continue; }
        if (!on) continue;
        char msg[1024];
        int k = sl_import(o, argv[i], kind, fs, msg, sizeof msg);
        printf("%s\n", msg);
        if (k < 0) bad++;
    }
    return bad;
}

int sl_cli_run(int argc, char **argv)
{
    if (flag(argc, argv, "--help") || flag(argc, argv, "-h")) { usage(stdout); return 0; }
    if (flag(argc, argv, "--version")) { printf("Selenographia %s\n", SL_VERSION); return 0; }
    Settings st;
    settings_load(&st);
    SlSite sbuf;
    const SlSite *site = get_site(argc, argv, &st, &sbuf);
    double jd;

    if (flag(argc, argv, "--ephem")) {
        if (!get_date(arg_after(argc, argv, "--ephem", 0), &jd)) return 2;
        SlMoon m;
        sl_moon(jd, site, &m);
        print_ephem(&m, site);
        if (!site) printf(_("\n(Sin sitio: los valores son geocéntricos. --site LAT,LON o Preferencias.)\n"));
        return 0;
    }

    SlFeatures fs;
    memset(&fs, 0, sizeof fs);
    int need_fs = flag(argc, argv, "--map") || flag(argc, argv, "--tonight") || flag(argc, argv, "--feature") ||
                  flag(argc, argv, "--search") || flag(argc, argv, "--new") || flag(argc, argv, "--obs") ||
                  flag(argc, argv, "--mark") || flag(argc, argv, "--seal");
    if (need_fs && !load_features(&fs)) return 1;
    int rc = 0;

    if (flag(argc, argv, "--map")) {
        const char *out = arg_after(argc, argv, "--map", 0);
        if (!out) { fprintf(stderr, _("--map necesita el archivo PNG\n")); rc = 2; goto end; }
        if (!get_date(arg_after(argc, argv, "--map", 1), &jd)) { rc = 2; goto end; }
        SlMoon m;
        sl_moon(jd, site, &m);
        MapOpts mo;
        moonmap_opts_default(&mo);
        mo.south_up = flag(argc, argv, "--south") ? 1 : flag(argc, argv, "--north") ? 0 : st.south_up;
        mo.mirror = flag(argc, argv, "--mirror");
        mo.grid = flag(argc, argv, "--grid");
        mo.print = flag(argc, argv, "--print");
        mo.night = flag(argc, argv, "--night");
        mo.schematic = flag(argc, argv, "--schematic") || !st.realistic;
        const char *z = opt(argc, argv, "--zoom"), *c = opt(argc, argv, "--center"), *sz = opt(argc, argv, "--size");
        if (z) mo.zoom = fmax(0.5, atof(z));
        if (c) {
            int k = sl_features_find(&fs, c);
            if (k < 0) { fprintf(stderr, _("no se encontró «%s»\n"), c); rc = 2; goto end; }
            sl_sel_to_disk(&m, fs.f[k].lon, fs.f[k].lat, &mo.pan_xi, &mo.pan_eta);
            mo.selected = k;
        }
        int size = sz ? atoi(sz) : 1200;
        if (size < 64 || size > 12000) size = 1200;
        moonmap_fonts(app_datadir());
        moonmap_textures(app_datadir());
        if (moonmap_png(out, size, &m, &fs, &mo) != 0) { fprintf(stderr, _("no se pudo escribir %s\n"), out); rc = 1; }
        else printf(_("%s: %d×%d\n"), out, size, size);
        goto end;
    }

    if (flag(argc, argv, "--tonight")) {
        if (!get_date(arg_after(argc, argv, "--tonight", 0), &jd)) { rc = 2; goto end; }
        SlMoon m;
        sl_moon(jd, site, &m);
        const char *mn = opt(argc, argv, "--min"), *ma = opt(argc, argv, "--max-alt");
        int idx[60];
        int n = moonmap_terminator_list(&m, &fs, mn ? atof(mn) : st.tonight_min_km, ma ? atof(ma) : st.tonight_max_alt,
                                        idx, 60);
        char d[40];
        sl_fmt_iso(jd, d, sizeof d, ' ');
        printf(_("%s UT — colongitud %.2f°, %s. Cerca del terminador:\n"), d, m.colong,
               m.waxing ? _("amanecer lunar (creciente)") : _("atardecer lunar (menguante)"));
        for (int i = 0; i < n; i++) {
            const SlFeature *f = &fs.f[idx[i]];
            char b1[160], b2[80];
            printf(_("  %s %s %6.1f km   Sol a %4.1f°   lat %+6.2f° lon %+7.2f°\n"), padded(f->name, 28, b1, sizeof b1),
                   padded(sl_ftype_name(f->type), 12, b2, sizeof b2), f->diam, sl_sun_alt_at(&m, f->lon, f->lat), f->lat, f->lon);
        }
        if (!n) printf(_("  (nada: la Luna está nueva o el terminador cae en el limbo)\n"));
        goto end;
    }

    if (flag(argc, argv, "--feature")) {
        const char *name = arg_after(argc, argv, "--feature", 0);
        if (!name) { fprintf(stderr, _("--feature necesita un nombre\n")); rc = 2; goto end; }
        if (!get_date(arg_after(argc, argv, "--feature", 1), &jd)) { rc = 2; goto end; }
        int k = sl_features_find(&fs, name);
        if (k < 0) {
            int hits[5];
            int n = sl_features_search(&fs, name, hits, 5);
            if (n == 0) { fprintf(stderr, _("no se encontró «%s»\n"), name); rc = 1; goto end; }
            k = hits[0];
        }
        SlMoon m;
        sl_moon(jd, site, &m);
        print_feature(&fs, k, &m);
        goto end;
    }

    if (flag(argc, argv, "--search")) {
        const char *q = arg_after(argc, argv, "--search", 0);
        int hits[40];
        int n = q ? sl_features_search(&fs, q, hits, 40) : 0;
        for (int i = 0; i < n; i++) {
            const SlFeature *f = &fs.f[hits[i]];
            char b1[160], b2[80];
            printf("  %s %s %7.1f km  %+7.2f° %+8.2f°  %s\n", padded(f->name, 30, b1, sizeof b1),
                   padded(sl_ftype_name(f->type), 18, b2, sizeof b2), f->diam, f->lat, f->lon, f->alias);
        }
        if (!n) printf(_("nada\n"));
        goto end;
    }

    if (flag(argc, argv, "--colong")) {
        const char *c = arg_after(argc, argv, "--colong", 0);
        if (!c) { fprintf(stderr, _("--colong necesita los grados\n")); rc = 2; goto end; }
        if (!get_date(arg_after(argc, argv, "--colong", 1), &jd)) { rc = 2; goto end; }
        const char *cn = opt(argc, argv, "--count");
        int count = cn ? atoi(cn) : 6;
        double t = jd;
        for (int i = 0; i < count && i < 100; i++) {
            t = sl_next_colong(t, atof(c));
            SlMoon m;
            sl_moon(t, site, &m);
            char d[40];
            sl_fmt_iso(t, d, sizeof d, ' ');
            printf(_("  %s UT   libración l %+5.2f° b %+5.2f°   Sol en lat. %+5.2f°%s\n"), d, m.l, m.b, m.sun_b,
                   site ? (m.alt > 0 ? _("   (Luna arriba)") : _("   (Luna bajo el horizonte)")) : "");
            t += 1;
        }
        goto end;
    }

    char ip[1200];
    snprintf(ip, sizeof ip, "%s/instruments.json", sl_data_dir());
    SlInstruments instr;
    sl_instruments_load(ip, &instr);

    if (flag(argc, argv, "--new-instrument")) {
        const char *name = arg_after(argc, argv, "--new-instrument", 0);
        if (!name) { fprintf(stderr, _("--new-instrument necesita el nombre\n")); rc = 2; }
        else {
            SlInstrument in;
            sl_instrument_default(&in);
            snprintf(in.name, sizeof in.name, "%s", name);
            const char *v;
            if ((v = opt(argc, argv, "--focal"))) in.focal_mm = atof(v);
            if ((v = opt(argc, argv, "--pixel"))) in.pixel_um = atof(v);
            if ((v = opt(argc, argv, "--aperture"))) in.aperture_mm = atof(v);
            if ((v = opt(argc, argv, "--scale"))) in.scale = atof(v);
            if ((v = opt(argc, argv, "--sensor"))) sscanf(v, "%dx%d", &in.sensor_w, &in.sensor_h);
            if ((v = opt(argc, argv, "--method"))) in.method = sl_method_from_id(v);
            in.mirror = flag(argc, argv, "--mirror");
            sl_instrument_make_id(&instr, in.name, in.id, sizeof in.id);
            sl_instruments_add(&instr, &in);
            if (sl_instruments_save(ip, &instr) != 0) { fprintf(stderr, _("no se pudo escribir %s\n"), ip); rc = 1; }
            else printf(_("%s: %s · %.4f″/px\n"), in.id, in.name, sl_instrument_scale(&in));
        }
    } else if (flag(argc, argv, "--instruments")) {
        for (int i = 0; i < instr.n; i++) {
            const SlInstrument *in = &instr.v[i];
            printf(_("  %-24s %s · %s · %.3f″/px%s\n"), in->id, in->name, sl_method_name(in->method),
                   sl_instrument_scale(in), in->mirror ? _(" · espejada") : "");
        }
        if (!instr.n) printf(_("(sin instrumentos: se crean en la ventana, Observación → Instrumentos)\n"));
    } else if (flag(argc, argv, "--list")) {
        int n;
        char **v = sl_obs_list(sl_data_dir(), &n);
        for (int i = 0; i < n; i++) {
            char err[256];
            SlObs *o = sl_obs_load(v[i], err, sizeof err);
            if (!o) continue;
            char d[40];
            sl_fmt_iso(o->jd, d, sizeof d, ' ');
            SlMoon m;
            sl_obs_moon(o, NULL, &m);
            printf(_("%-40s %s  col. %6.2f°  %2d imág.  %s%s\n"), o->id, d, m.colong, o->nimages, o->target,
                   o->sealed ? _("  [sellada]") : "");
            sl_obs_free(o);
        }
        sl_strv_free(v, n);
    } else if (flag(argc, argv, "--show")) {
        const char *ref = arg_after(argc, argv, "--show", 0);
        SlObs *o = ref ? open_obs(ref) : NULL;
        if (!o) rc = 1;
        else { print_obs(o); sl_obs_free(o); }
    } else if (flag(argc, argv, "--mark")) {
        const char *ref = arg_after(argc, argv, "--mark", 0), *ni = arg_after(argc, argv, "--mark", 1);
        const char *fn = arg_after(argc, argv, "--mark", 2), *xs = arg_after(argc, argv, "--mark", 3),
                   *ys = arg_after(argc, argv, "--mark", 4);
        SlObs *o = ref ? open_obs(ref) : NULL;
        if (!o || !ni || !fn || !xs || !ys) { if (o) fprintf(stderr, _("--mark OBS N FORMACIÓN X Y\n")); rc = o ? 2 : 1; }
        else {
            int n = atoi(ni) - 1, k = sl_features_find(&fs, fn);
            char err[256], msg[256];
            if (n < 0 || n >= o->nimages) { fprintf(stderr, _("no hay imagen %s\n"), ni); rc = 2; }
            else if (k < 0) { fprintf(stderr, _("no se encontró «%s»\n"), fn); rc = 2; }
            else if (o->sealed) { fprintf(stderr, _("la observación está sellada\n")); rc = 1; }
            else if (o->images[n].nties >= SL_MAX_TIES) { fprintf(stderr, _("ya hay %d marcas\n"), SL_MAX_TIES); rc = 1; }
            else {
                SlImage *im = &o->images[n];
                SlImgTie *t = &im->ties[im->nties++];
                snprintf(t->feature, sizeof t->feature, "%s", fs.f[k].name);
                t->x = atof(xs) - 1;
                t->y = atof(ys) - 1;
                sl_image_locate(o, im, &fs, 1, msg, sizeof msg);
                printf("%s\n", msg);
                if (sl_save(o, &fs, err, sizeof err) != 0) { fprintf(stderr, "%s\n", err); rc = 1; }
            }
        }
        sl_obs_free(o);
    } else if (flag(argc, argv, "--seal")) {
        const char *ref = arg_after(argc, argv, "--seal", 0);
        SlObs *o = ref ? open_obs(ref) : NULL;
        char err[256];
        if (!o) rc = 1;
        else {
            if (sl_obs_seal(o)) {
                if (sl_save(o, &fs, err, sizeof err) != 0) { fprintf(stderr, "%s\n", err); rc = 1; }
                else printf(_("%s sellada\n"), o->id);
            } else printf(_("%s ya estaba sellada\n"), o->id);
            sl_obs_free(o);
        }
    } else if (flag(argc, argv, "--new")) {
        const char *id = opt(argc, argv, "--instrument");
        SlInstrument *in = id ? sl_instruments_find(&instr, id) : NULL;
        if (!in) {
            fprintf(stderr, _("--new necesita --instrument ID (ver --instruments)\n"));
            rc = 2;
        } else if (get_date(opt(argc, argv, "--date"), &jd)) {
            const char *who = opt(argc, argv, "--observer");
            SlObs *o = sl_obs_new(sl_data_dir(), jd, in, who ? who : st.observer, site);
            const char *tg = opt(argc, argv, "--target");
            if (tg) snprintf(o->target, sizeof o->target, "%s", tg);
            sl_mkdirs(o->dir);
            rc = import_files(o, argc, argv, &fs) ? 1 : 0;
            char err[256];
            if (sl_save(o, &fs, err, sizeof err) != 0) { fprintf(stderr, "%s\n", err); rc = 1; }
            else print_obs(o);
            sl_obs_free(o);
        } else rc = 2;
    } else if (flag(argc, argv, "--obs")) {
        const char *ref = opt(argc, argv, "--obs");
        SlObs *o = ref ? open_obs(ref) : NULL;
        if (!o) rc = 1;
        else {
            rc = import_files(o, argc, argv, &fs) ? 1 : 0;
            char err[256];
            if (sl_save(o, &fs, err, sizeof err) != 0) { fprintf(stderr, "%s\n", err); rc = 1; }
            else print_obs(o);
            sl_obs_free(o);
        }
    }
    sl_instruments_free(&instr);
end:
    sl_features_free(&fs);
    return rc;
}
