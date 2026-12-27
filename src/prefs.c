/* ANetCHESS -- each player's settings.  See prefs.h. */
#include "prefs.h"
#include "files.h"
#include "caps.h"
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <process.h>
#define getpid _getpid
#else
#include <unistd.h>
#endif

Prefs g_prefs = { COLOR_AUTO, 1, 1, 1 };

static void path_of(const char *name, char *out, size_t n)
{
    unsigned h = 2166136261u;
    for (; *name; name++) {
        unsigned char c = (unsigned char)*name;
        if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + 32);
        h = (h ^ c) * 16777619u;
    }
    snprintf(out, n, "data/players/%08x.txt", h);
}

void prefs_load(const char *name)
{
    char path[64], key[32];
    int v;
    FILE *f;
    path_of(name, path, sizeof path);
    f = fopen(path, "r");
    if (!f) return;
    while (fscanf(f, "%31s %d", key, &v) == 2) {
        if (!strcmp(key, "colors") && v >= 0 && v < NCOLOR_PREFS) g_prefs.colors = v;
        else if (!strcmp(key, "sound")) g_prefs.sound = !!v;
        else if (!strcmp(key, "music")) g_prefs.music = !!v;
        else if (!strcmp(key, "mouse")) g_prefs.mouse = !!v;
    }
    fclose(f);
}

void prefs_save(const char *name)
{
    char path[64], tmp[96];
    FILE *f;
    make_dir("data"); make_dir("data/players");
    path_of(name, path, sizeof path);
    snprintf(tmp, sizeof tmp, "%s.%d.tmp", path, (int)getpid());
    f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "colors %d\nsound %d\nmusic %d\nmouse %d\n", g_prefs.colors, g_prefs.sound, g_prefs.music, g_prefs.mouse);
    if (fclose(f) != 0) { remove(tmp); return; }
    replace_file(tmp, path);
}
