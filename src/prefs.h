/* ANetCHESS -- each player's settings (data/players/). */
#ifndef AC_PREFS_H
#define AC_PREFS_H
typedef struct { int colors, sound, music, mouse; } Prefs;
extern Prefs g_prefs;
void prefs_load(const char *name);
void prefs_save(const char *name);
#endif
