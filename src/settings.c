/* Selenographia — preferencias y carpeta de los datos del programa.
 * Copyright (C) 2026 Sculptor Astro Soft. GPL v3 o posterior. */
#include "settings.h"

#include <glib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../core/sas_compat.h"

#ifndef DATADIR
#define DATADIR "/usr/local/share/selenographia"
#endif

void settings_default(Settings *s)
{
    memset(s, 0, sizeof *s);
    s->south_up = 0;
    s->splash = 1;
    s->craters = 1;
    s->names = 1;
    s->terminator = 1;
    s->libration = 1;
    s->realistic = 1;
    s->tonight_min_km = 20;
    s->tonight_max_alt = 8;
    snprintf(s->observer, sizeof s->observer, "%s", g_get_real_name());
    if (!strcmp(s->observer, "Unknown")) s->observer[0] = 0;
}

static char *ini_path(void)
{
    return g_build_filename(g_get_user_config_dir(), "selenographia", "desktop.ini", NULL);
}

static int geti(GKeyFile *k, const char *g, const char *key, int def)
{
    GError *e = NULL;
    int v = g_key_file_get_integer(k, g, key, &e);
    if (e) { g_error_free(e); return def; }
    return v;
}

static double getd(GKeyFile *k, const char *g, const char *key, double def)
{
    GError *e = NULL;
    double v = g_key_file_get_double(k, g, key, &e);
    if (e) { g_error_free(e); return def; }
    return v;
}

static void getstr(GKeyFile *k, const char *g, const char *key, char *out, size_t n)
{
    char *v = g_key_file_get_string(k, g, key, NULL);
    if (v) { snprintf(out, n, "%s", v); g_free(v); }
}

void settings_load(Settings *s)
{
    settings_default(s);
    char *p = ini_path();
    GKeyFile *k = g_key_file_new();
    if (g_key_file_load_from_file(k, p, G_KEY_FILE_NONE, NULL)) {
        s->south_up = geti(k, "app", "south_up", s->south_up);
        s->mirror = geti(k, "app", "mirror", s->mirror);
        s->splash = geti(k, "app", "splash", s->splash);
        s->classic_theme = geti(k, "app", "theme", s->classic_theme);
        s->night = geti(k, "app", "night", s->night);
        s->group_by = geti(k, "app", "group_by", s->group_by);
        getstr(k, "app", "observer", s->observer, sizeof s->observer);
        getstr(k, "app", "instrument", s->instrument, sizeof s->instrument);
        s->has_site = geti(k, "site", "set", 0);
        getstr(k, "site", "name", s->site.name, sizeof s->site.name);
        s->site.lat = getd(k, "site", "lat", 0);
        s->site.lon = getd(k, "site", "lon", 0);
        s->site.alt_m = getd(k, "site", "alt_m", 0);
        s->grid = geti(k, "map", "grid", s->grid);
        s->craters = geti(k, "map", "craters", s->craters);
        s->names = geti(k, "map", "names", s->names);
        s->terminator = geti(k, "map", "terminator", s->terminator);
        s->libration = geti(k, "map", "libration", s->libration);
    s->realistic = geti(k, "map", "realistic", s->realistic);
    s->relief_net = geti(k, "map", "relief_download", s->relief_net);
        s->tonight_min_km = getd(k, "map", "tonight_min_km", s->tonight_min_km);
        s->tonight_max_alt = getd(k, "map", "tonight_max_alt", s->tonight_max_alt);
    }
    g_key_file_free(k);
    g_free(p);
}

void settings_save(const Settings *s)
{
    char *p = ini_path(), *dir = g_path_get_dirname(p);
    g_mkdir_with_parents(dir, 0755);
    GKeyFile *k = g_key_file_new();
    g_key_file_set_integer(k, "app", "south_up", s->south_up);
    g_key_file_set_integer(k, "app", "mirror", s->mirror);
    g_key_file_set_integer(k, "app", "splash", s->splash);
    g_key_file_set_integer(k, "app", "theme", s->classic_theme);
    g_key_file_set_integer(k, "app", "night", s->night);
    g_key_file_set_integer(k, "app", "group_by", s->group_by);
    g_key_file_set_string(k, "app", "observer", s->observer);
    g_key_file_set_string(k, "app", "instrument", s->instrument);
    g_key_file_set_integer(k, "site", "set", s->has_site);
    g_key_file_set_string(k, "site", "name", s->site.name);
    g_key_file_set_double(k, "site", "lat", s->site.lat);
    g_key_file_set_double(k, "site", "lon", s->site.lon);
    g_key_file_set_double(k, "site", "alt_m", s->site.alt_m);
    g_key_file_set_integer(k, "map", "grid", s->grid);
    g_key_file_set_integer(k, "map", "craters", s->craters);
    g_key_file_set_integer(k, "map", "names", s->names);
    g_key_file_set_integer(k, "map", "terminator", s->terminator);
    g_key_file_set_integer(k, "map", "libration", s->libration);
    g_key_file_set_integer(k, "map", "realistic", s->realistic);
    g_key_file_set_integer(k, "map", "relief_download", s->relief_net);
    g_key_file_set_double(k, "map", "tonight_min_km", s->tonight_min_km);
    g_key_file_set_double(k, "map", "tonight_max_alt", s->tonight_max_alt);
    gsize len;
    char *data = g_key_file_to_data(k, &len, NULL);
    g_file_set_contents(p, data, (gssize)len, NULL);
    g_free(data);
    g_key_file_free(k);
    g_free(dir);
    g_free(p);
}

static int has_data(const char *dir)
{
    char p[1200];
    struct stat st;
    snprintf(p, sizeof p, "%s/moon/features.tsv", dir);
    return stat(p, &st) == 0;
}

const char *app_datadir(void)
{
    static char dir[1024];
    if (dir[0]) return dir;
    const char *env = getenv("SELENOGRAPHIA_SHARE");
    if (env && has_data(env)) { snprintf(dir, sizeof dir, "%s", env); return dir; }
    char exe[1024];
#ifdef _WIN32
    ssize_t n = -1;                     /* Windows: share\selenographia junto a bin\, abajo */
#else
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (n <= 0) n = readlink("/proc/curproc/exe", exe, sizeof exe - 1);
#endif
    if (n > 0) {
        exe[n] = 0;
        char *d = g_path_get_dirname(exe);
        const char *rel[] = { "data", "../data", "../share/selenographia" };
        for (int i = 0; i < 3; i++) {
            char *c = g_build_filename(d, rel[i], NULL);
            if (has_data(c)) {
                char *r = realpath(c, NULL);
                snprintf(dir, sizeof dir, "%s", r ? r : c);
                free(r);
                g_free(c);
                g_free(d);
                return dir;
            }
            g_free(c);
        }
        g_free(d);
    }
    if (has_data("data")) { snprintf(dir, sizeof dir, "data"); return dir; }
    char top[400];                      /* Windows: …\share\selenographia, junto a bin\ */
    if (sas_prog_dir(top, sizeof top)) snprintf(dir, sizeof dir, "%s\\share\\selenographia", top);
    else snprintf(dir, sizeof dir, "%s", DATADIR);
    return dir;
}
