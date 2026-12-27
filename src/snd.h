/* ANetCHESS -- sound effects and music.  Only for a terminal that says it can:
 *
 *   SyncTERM, cache working, audio APCs   sound files (tools/make_sounds.py),
 *   (SyncTERM 1.10 and later)             or tones if it can't decode files
 *   SyncTERM 2.0 with MIDI                + music
 *   any other SyncTERM                    "ANSI music": a few short tunes
 *
 * Every other terminal is sent none of it.  SyncTERM reference: docs/cterm.adoc
 * (Audio APCs, "ANSI" Music). */
#ifndef AC_SND_H
#define AC_SND_H

#include "sound_ids.h"            /* SFX_* */

enum { MUS_NONE, MUS_MENU, MUS_THINK, MUS_PUZZLE, MUS_COUNT };       /* the order in tools/make_music.py */

typedef struct { int sound, music; } SndPrefs;
extern SndPrefs g_snd;           /* the player's settings */

void snd_start(void);            /* after caps_detect(): load the patches */
void snd_stop(void);             /* fade out, put the terminal back */
void snd_apply(void);            /* after a setting changed */
int  snd_kind(void);             /* 0 none, 1 ANSI music beeps, 2 tones, 3 sound files */
int  snd_music_ok(void);         /* the terminal can play the music */
void snd_sfx(int id);
void snd_at(int id, int vol);    /* vol: percent */
void snd_idle(void);             /* while a menu waits: sends the next sound the terminal hasn't got */
void snd_music(int track);       /* MUS_*; MUS_NONE stops; the same track keeps playing */
void snd_poll(void);             /* between frames: loops the music */
const char *snd_describe(void);  /* for the options screen */

#endif
