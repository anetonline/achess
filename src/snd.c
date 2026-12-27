/* ANetCHESS -- sound.  See snd.h.  Every string here was checked against
 * SyncTERM's docs/cterm.adoc (Audio APCs, "ANSI" Music). */
#include "snd.h"
#include "caps.h"
#include "term.h"
#include "music.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

SndPrefs g_snd = { 1, 1 };

#define APC "\x1b_SyncTERM:"
#define ST  "\x1b\\"

static int s_started = 0, s_synth = 0, s_ansi = 0, s_midi = 0;
static int s_track = MUS_NONE, s_uploaded[MUS_COUNT], s_seen_events = 0;
static uint64_t s_flushed_at = 0;        /* our own Flush: its "went idle" is expected */
static uint64_t s_next_due = 0;           /* when the copy playing now ends: queue another then */
static int s_chan = 0, s_temp = 0;
static int s_files = 0;                   /* sound files, not tones */
static unsigned char s_have[SOUND_FILES], s_loaded[SOUND_FILES];   /* in the terminal's cache; in its slot */

/* Audio APCs arrived in SyncTERM 1.10, CTerm revision 1.329; 2.0 is 2.x.
 * Like every APC they need SyncTERM's cache to work. */
static int has_audio_apc(void)
{
    return g_caps.cterm && caps_cache_ok() && (g_caps.rev_major >= 2 || (g_caps.rev_major == 1 && g_caps.rev_minor >= 329));
}

int snd_kind(void) { return s_files ? 3 : s_synth ? 2 : s_ansi ? 1 : 0; }
int snd_music_ok(void) { return s_midi; }

const char *snd_describe(void)
{
    if (s_synth) return s_midi ? "sound effects and music" : "sound effects, no music here";
    if (s_ansi) return "a few ANSI music tunes";
    return "none on this terminal";
}

/* ------------------------------------------------------------------ */
/*  Effects                                                            */
/* ------------------------------------------------------------------ */
/* The effects are sound files, kept in SyncTERM's cache, so each is sent once
 * per BBS, when it's first needed.  A terminal that can't decode files gets
 * the tones in PATCHES.
 * Slots 1.. hold the masters; a sound plays a copy (Queue empties
 * the slot it plays) from slots 100-163, on channels 2-9 in turn so short
 * sounds overlap instead of waiting in one channel's queue.  Channel 10:
 * jingles. */
typedef struct { const char *wave; int hz, ms, vol; } Patch;
static const Patch PATCHES[] = {
    { "SQ",             180,  35, 26 },   /* 0 a man set down */
    { "SAW",            140,  70, 30 },   /* 1 a man taken */
    { "SINE_HARM",      932, 220, 28 },   /* 2 check, your turn */
    { "SINE_HARM",      784, 700, 36 },   /* 3 won */
    { "SINE_SAW_CHORD", 220, 700, 30 },   /* 4 lost */
    { "SAW",            110, 120, 20 },   /* 5 no such move */
    { "SIN",           1100,  25, 16 },   /* 6 click */
};

static void synth(int slot, const char *wave, int hz, const char *dur)
{
    char b[160];
    snprintf(b, sizeof b, APC "A;Synth;S=%d;W=%s;F=%d;T=%s" ST, slot, wave, hz, dur);
    term_ctl(b);
}

static void play_slot(int slot, int vol)
{
    char b[220];
    int temp = 100 + (s_temp++ % 64), chan = 2 + (s_chan++ % 8);
    snprintf(b, sizeof b, APC "A;Copy;S=%d;D=%d" ST APC "A;Queue;C=%d;S=%d;I=3;O=25;V=%d" ST, slot, temp, chan, temp, vol);
    term_ctl(b);
}

/* "ANSI" music: CSI | <music> SO, then SI to undo SO on terminals that
 * don't play it (the CTerm manual's own advice).  MB: background. */
static void ansi_music(const char *tune)
{
    char b[200];
    snprintf(b, sizeof b, "\x1b[|MB%s\x0e\x0f", tune);
    term_ctl(b);
}

#define TONES ((int)(sizeof PATCHES / sizeof PATCHES[0]))
static int tone_of(int id)
{
    static const signed char T[SFX_COUNT] = { [SFX_MOVE] = 0, [SFX_TAKE] = 1, [SFX_PICK] = 6, [SFX_CASTLE] = 0, [SFX_CROWN] = 2, [SFX_CHECK] = 2, [SFX_WIN] = 3, [SFX_LOSE] = 4,
                                              [SFX_DRAW] = 2, [SFX_BAD] = 5, [SFX_SELECT] = 6, [SFX_START] = 0, [SFX_HINT] = 2, [SFX_TURN] = 2, [SFX_CLOCK] = 6 };
    return id >= 0 && id < SFX_COUNT ? T[id] : -1;
}

static void b64(const unsigned char *in, size_t n, char *out);
static void send_file(const char *name, const unsigned char *data, unsigned size)
{
    size_t n = strlen(APC "C;S;") + strlen(name) + 1 + ((size_t)size + 2) / 3 * 4 + strlen(ST) + 1;
    char *s = malloc(n);
    if (!s) return;
    snprintf(s, n, APC "C;S;%s;", name);
    b64(data, size, s + strlen(s));
    strcat(s, ST);
    term_ctl(s);
    free(s);
}
static long s_rate = 0;                   /* bytes a second this line takes, once known */
/* Would sending this file now hold up the picture? */
static int ready(int f)
{
    long size = (long)g_sound_files[f].size * 4 / 3;
    return s_loaded[f] || s_have[f] || size < (s_rate ? s_rate / 8 : 8000);
}
static void load(int f)
{
    char b[120];
    if (s_loaded[f]) return;
    if (!s_have[f]) { send_file(g_sound_files[f].file, g_sound_files[f].data, g_sound_files[f].size); s_have[f] = 1; }
    snprintf(b, sizeof b, APC "A;Load;S=%d;%s" ST, 1 + f, g_sound_files[f].file);
    term_ctl(b);
    s_loaded[f] = 1;
}
/* A menu is waiting for a key: a good time to send what isn't there yet, one
 * at a time, each after the terminal has taken in the one before. */
static int s_idle_acks = -1;
static uint64_t s_idle_at;
static long s_idle_size;
void snd_idle(void)
{
    int i;
    if (!s_started || !s_files || !g_snd.sound) return;
    if (s_idle_acks >= 0 && g_caps.acks == s_idle_acks && term_now() - s_idle_at < 5000) return;
    if (s_idle_acks >= 0 && s_idle_size > 8000) {
        long ms = (long)(term_now() - s_idle_at), rate = s_idle_size * 1000 / (ms > 0 ? ms : 1);
        if (rate > s_rate) s_rate = rate;
    }
    s_idle_acks = -1;
    for (i = 0; i < SOUND_FILES; i++) if (!s_loaded[i]) {
        int big = !s_have[i];
        load(i);
        if (!big) continue;                       /* a few bytes: no need to wait */
        s_idle_acks = g_caps.acks; s_idle_at = term_now(); s_idle_size = (long)g_sound_files[i].size * 4 / 3;
        term_ctl("\x1b[5n");
        return;
    }
}

void snd_sfx(int id) { snd_at(id, 100); }
void snd_at(int id, int vol)              /* vol: percent, for things farther off */
{
    if (!s_started || !g_snd.sound || id < 0 || id >= SFX_COUNT || vol < 8) return;
    if (s_files) {                            /* a different version from the last time */
        static unsigned char turn[SFX_COUNT];
        int f = g_sound_of[id][0] + turn[id]++ % g_sound_of[id][1], k;
        for (k = 0; k < g_sound_of[id][1] && !ready(f); k++) f = g_sound_of[id][0] + k;
        if (!ready(f)) return;                /* better no sound than a frozen picture */
        load(f);
        play_slot(1 + f, 85 * vol / 100);
        return;
    }
    if (s_synth) { if ((id = tone_of(id)) >= 0) play_slot(1 + id, PATCHES[id].vol * vol / 100); return; }
    if (s_ansi) {                             /* beeps for the moments that matter */
        if (id == SFX_WIN) ansi_music("T160L16O3GO4CEG8E16G4");
        else if (id == SFX_LOSE) ansi_music("T120L8O3AGFE4");
        else if (id == SFX_CHECK) ansi_music("T200L16O4A#F8");
        else if (id == SFX_TURN) ansi_music("T200L16O4G>C8");
    }
}

/* ------------------------------------------------------------------ */
/*  Music (SyncTERM 2.0 MIDI)                                          */
/* ------------------------------------------------------------------ */
static void b64(const unsigned char *in, size_t n, char *out)
{
    static const char T[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t i, o = 0;
    for (i = 0; i + 2 < n; i += 3) {
        out[o++] = T[in[i] >> 2]; out[o++] = T[((in[i] & 3) << 4) | (in[i + 1] >> 4)];
        out[o++] = T[((in[i + 1] & 15) << 2) | (in[i + 2] >> 6)]; out[o++] = T[in[i + 2] & 63];
    }
    if (n - i == 1) { out[o++] = T[in[i] >> 2]; out[o++] = T[(in[i] & 3) << 4]; out[o++] = '='; out[o++] = '='; }
    else if (n - i == 2) { out[o++] = T[in[i] >> 2]; out[o++] = T[((in[i] & 3) << 4) | (in[i + 1] >> 4)]; out[o++] = T[(in[i + 1] & 15) << 2]; out[o++] = '='; }
    out[o] = 0;
}

/* Channel 0 is a FIFO and SyncTERM starts the next file the moment one
 * ends, so the loop has no gap as long as the next copy is already queued:
 * `copies` go in now, and snd_poll() adds one each time a copy should have
 * finished.  (QueueMIDI has no crossfade -- that's for PCM channels.) */
static void queue_track(int track, int copies)
{
    const MusicTrack *m = music_track(track);
    char b[200];
    int i;
    if (!m) return;
    if (!s_uploaded[track]) {                 /* into this BBS's SyncTERM cache, once */
        send_file(m->file, m->data, (unsigned)m->size);
        s_uploaded[track] = 1;
    }
    for (i = 0; i < copies; i++) {
        snprintf(b, sizeof b, APC "A;QueueMIDI;%s" ST, m->file);
        term_ctl(b);
    }
    term_ctl(APC "A;Update;C=0" ST);              /* a safety net: told if it ever runs dry */
    s_next_due = term_now() + (uint64_t)m->ms;
}

void snd_music(int track)
{
    if (!s_started || !s_midi) return;
    if (!g_snd.music) track = MUS_NONE;
    if (track == s_track) return;
    s_track = MUS_NONE;
    term_ctl(APC "A;Flush;C=0;O=400" ST);
    s_flushed_at = term_now();
    if (track != MUS_NONE) { s_track = track; queue_track(track, 2); }
}

void snd_poll(void)
{
    if (!s_started) return;
    if (s_track == MUS_NONE || !s_midi || !g_snd.music) { s_seen_events = g_caps.audio_events; return; }
    if (g_caps.audio_events != s_seen_events) {
        s_seen_events = g_caps.audio_events;
        /* channel 0 ran dry after all (a stall, a dropped command): start over.
         * Not the stop our own Flush made when the track changed: just arm the
         * report again. */
        if (g_caps.audio_chan == 0 && g_caps.audio_state == 0) {
            if (term_now() - s_flushed_at < 2000) term_ctl(APC "A;Update;C=0" ST);
            else queue_track(s_track, 2);
            return;
        }
    }
    if (term_now() >= s_next_due) {                   /* one copy done: keep one waiting */
        const MusicTrack *m = music_track(s_track);
        char b[120];
        if (!m) return;
        snprintf(b, sizeof b, APC "A;QueueMIDI;%s" ST, m->file);
        term_ctl(b);
        s_next_due += (uint64_t)m->ms;
        if (s_next_due < term_now()) s_next_due = term_now() + (uint64_t)m->ms;   /* the door was busy a long time */
    }
}

/* ------------------------------------------------------------------ */
/*  On / off                                                           */
/* ------------------------------------------------------------------ */
void snd_apply(void)
{
    if (!s_started) return;
    if (!g_snd.music && s_track != MUS_NONE) snd_music(MUS_NONE);
}

/* what this BBS's SyncTERM cache already has (from an earlier call) */
static int listing(const char *what)
{
    int before = g_caps.cache_replies;
    uint64_t end = term_now() + 2000;
    char b[64];
    snprintf(b, sizeof b, APC "C;L;%s" ST, what);
    term_ctl(b);
    while (g_caps.cache_replies == before && term_now() < end && term_online()) term_key(50);
    return g_caps.cache_replies != before;
}
static int listed(const char *file)
{
    const char *p = strstr(g_caps.cache, file);
    size_t n = strlen(file);
    return p && (p == g_caps.cache || p[-1] == '\n') && (p[n] == '\n' || !p[n]);
}

void snd_start(void)
{
    int i;
    s_started = 1;
    s_seen_events = g_caps.audio_events;
    if (!g_caps.cterm) return;
    s_synth = has_audio_apc();
    s_ansi = !s_synth;
    s_midi = s_synth && g_caps.midi == 1;
    if (!s_synth) return;
    memset(s_have, 0, sizeof s_have);
    memset(s_loaded, 0, sizeof s_loaded);
    if (s_midi && listing("anetchess-*.mid"))
        for (i = 1; i < MUS_COUNT; i++) { const MusicTrack *m = music_track(i); if (m && listed(m->file)) s_uploaded[i] = 1; }
    if (listing("anetchess-*.wav"))                /* by now "can it play files" is answered too */
        for (i = 0; i < SOUND_FILES; i++) s_have[i] = (unsigned char)listed(g_sound_files[i].file);
    s_files = g_caps.sndfile == 1;
    for (i = 2; i < 12 && s_files; i++) {     /* channels start at -12 dB, too quiet for these */
        char b[80];
        snprintf(b, sizeof b, APC "A;Volume;C=%d;V=-5dB" ST, i);
        term_ctl(b);
    }
    for (i = 0; i < TONES && !s_files; i++) {
        char dur[16];
        snprintf(dur, sizeof dur, "%d", PATCHES[i].ms);
        synth(1 + i, PATCHES[i].wave, PATCHES[i].hz, dur);
    }
}

void snd_stop(void)
{
    int music;
    if (!s_started) return;
    music = s_midi && s_track != MUS_NONE;
    if (music) term_ctl(APC "A;Flush;C=0;O=300" ST);
    /* SyncTERM answers the fade with "channel idle" (CSI = 7;0;0 n): read
     * it here, or the BBS's menu gets it as typed keys after the door */
    if (music) term_drain(1500, 1);
    s_track = MUS_NONE;
    s_started = s_synth = s_ansi = s_midi = s_files = 0;
}
