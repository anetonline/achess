/* ANetCHESS -- terminal capabilities and the color setting. See caps.h.
 * The query strings follow SyncTERM's docs/cterm.adoc (Device Attributes,
 * CTerm Device Attributes, APC SyncTERM:VER, Q;midi, Q;JXL, the cache, the
 * pixel APCs, XTWINOPS 16, DECSET 33/35/2026). */
#include "caps.h"
#include "term.h"
#include "hd.h"
#include "inflate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define APC "\x1b_SyncTERM:"
#define ST  "\x1b\\"

static int s_ice = 0, s_sync = 0, s_cache = 0;
static int s_hd = 0, s_hd_failed = 0;

static void collect(int ms, const int *flag)
{
    uint64_t end = term_now() + (uint64_t)ms;
    while (term_now() < end && term_online() && !(flag && *flag)) term_key(50);   /* replies land in g_caps */
}

/* wait for the next cache listing: 1 got one, 0 none came */
static int list_wait(int ms)
{
    int before = g_caps.cache_replies;
    uint64_t end = term_now() + (uint64_t)ms;
    while (g_caps.cache_replies == before && term_now() < end && term_online()) term_key(50);
    return g_caps.cache_replies != before;
}
/* the same, but no longer than until *flag is set */
static int list_wait_or(int ms, const int *flag)
{
    int before = g_caps.cache_replies;
    uint64_t end = term_now() + (uint64_t)ms;
    while (g_caps.cache_replies == before && !*flag && term_now() < end && term_online()) term_key(50);
    return g_caps.cache_replies != before;
}

void caps_detect(void)
{
    term_ctl("\x1b[c");                               /* Device Attributes */
    collect(1500, &g_caps.answered);
    if (!g_caps.answered) return;
    if (!g_caps.cterm) {
        /* a modern terminal: its name, then Secondary DA (replies come in
         * order, so when DA2 is in, any XTVERSION reply is too) */
        term_ctl("\x1b[>0q\x1b[>c");
        collect(800, &g_caps.da2);
        return;
    }
    term_ctl("\x1b[<c");                              /* CTerm feature list */
    collect(1200, &g_caps.ctda);
    if (!g_caps.ctda) return;
    /* SyncTERM 1.1 and later ignore an APC they don't know.  Each of these
     * needs its cache working (SyncTERM drops every APC otherwise), so the
     * listing is the test. */
    term_ctl(APC "VER" ST APC "C;L;anetchess-*.mid" ST "\x1b[=3n\x1b[16t");
    /* two ways to ask for the cell size: SyncTERM 1.10 answers only the first */
    /* replies come in order, and the cell size is no APC: once it's here, a
     * listing that isn't never will be.  A slow line gets its time. */
    s_cache = list_wait_or(6000, &g_caps.cell_h);
    if (g_caps.rev_major >= 2 || (g_caps.rev_major == 1 && g_caps.rev_minor >= 333))
        term_ctl(APC "Q;midi" ST);                    /* can this session play MIDI? */
    if (g_caps.rev_major >= 2 || (g_caps.rev_major == 1 && g_caps.rev_minor >= 329))
        term_ctl(APC "Q;libsndfile" ST);              /* can it play sound files? */
    if (g_caps.pixels) term_ctl(APC "Q;JXL" ST);
    collect(400, NULL);
}

void caps_start(void)
{
    if (g_caps.cterm) {
        /* 33: blink means bright background; 35: and the text doesn't
         * blink too (SyncTERM 2.0 treats the two separately) */
        term_ctl("\x1b[?33h\x1b[?35h");
        term_set_ice(1);
        s_ice = 1;
        if (g_caps.rev_major >= 2 || strstr(g_caps.ident, "RGTERM")) { term_set_sync(1); s_sync = 1; }   /* synchronized output: SyncTERM 2.0, RGTerm */
    }
}

void caps_stop(void)
{
    if (s_ice) term_ctl("\x1b[?35l\x1b[?33l");
    term_set_ice(0);
    term_set_sync(0);
    s_ice = s_sync = s_hd = 0;
}

int caps_cache_ok(void) { return s_cache; }

/* SyncTERM: CTerm feature 6, which text-mode SyncTERM leaves out.  Other
 * terminals: answering Secondary DA or XTVERSION means a modern emulator,
 * and they all do 256 colors.  Classic BBS terminals answer neither. */
int caps_can_256(void)
{
    if (g_caps.cterm) return g_caps.ext_pal;
    return g_caps.da2 || g_caps.ident[0];
}

/* 24-bit: SyncTERM has done 38;2 since 1.1, alongside the extended palette.
 * Elsewhere only terminals known for it: a few modern ones (macOS Terminal)
 * stop at 256, so Auto stays at 256 for one it doesn't know. */
int caps_can_24bit(void)
{
    static const char *const KNOWN[] = { "kitty", "WezTerm", "iTerm2", "foot", "ghostty", "Ghostty", "Alacritty",
                                         "XTerm", "tmux", "mintty", "Konsole", "contour", "rio", "Windows Terminal" };
    size_t i;
    if (g_caps.cterm) return g_caps.ext_pal;
    for (i = 0; i < sizeof KNOWN / sizeof KNOWN[0]; i++) if (g_caps.ident[0] && strstr(g_caps.ident, KNOWN[i])) return 1;
    if (!g_caps.da2) return 0;
    if (g_caps.da2_kind == 0) return g_caps.da2_ver == 10 || g_caps.da2_ver == 95 || g_caps.da2_ver == 136;
    return g_caps.da2_kind == 41 || g_caps.da2_kind == 65 || g_caps.da2_kind == 77 || g_caps.da2_kind == 84;
}

/* HD: SyncTERM's pixel operations (CTerm feature 4) with the extended
 * palette, a cache that answers, a cell size the art can be scaled to, and
 * SyncTERM 2.0, whose synchronized output shows a moving picture as one. */
static const HdSheet *sheet(void)
{
    int i;
    for (i = 0; i < HD_SHEETS; i++) if (g_hd_sheets[i].cw == g_caps.cell_w && g_hd_sheets[i].ch == g_caps.cell_h) return &g_hd_sheets[i];
    return NULL;
}
static int cell_ok(void) { return sheet() != NULL; }
/* the image buffers, masks and pastes: CTerm 1.329, which is SyncTERM 1.10 (RGTerm says 1.333) */
static int hd_version(void) { return g_caps.rev_major >= 2 || (g_caps.rev_major == 1 && g_caps.rev_minor >= 329); }
int caps_can_hd(void)
{
    return g_caps.cterm && g_caps.ctda && g_caps.pixels && g_caps.ext_pal && s_cache && !s_hd_failed && hd_version() && cell_ok();
}

/* Why this SyncTERM can't show HD, and what to do about it: up to 58
 * characters.  NULL when it can, or when the terminal isn't SyncTERM. */
const char *caps_hd_why_not(void)
{
    if (!g_caps.cterm || caps_can_hd()) return NULL;
    if (!g_caps.ctda || !hd_version()) return "HD needs a newer SyncTERM (1.10 or later).";
    if (!g_caps.pixels || !g_caps.ext_pal) return "HD needs SyncTERM running in a window, not text mode.";
    if (!s_cache || s_hd_failed) return "HD is off: SyncTERM couldn't save the art in its cache.";
    if (g_caps.cell_w <= 0 || g_caps.cell_h <= 0) return "HD is off: SyncTERM didn't give its character size.";
    return "For HD set SyncTERM's Screen Mode to 80x25.";
}
int caps_hd_on(void) { return s_hd; }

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

/* APC SyncTERM:<verb><base64 of data> ST */
static int apc_b64(const char *verb, const unsigned char *data, unsigned size)
{
    size_t n = strlen(APC) + strlen(verb) + (size + 2) / 3 * 4 + strlen(ST) + 1;
    char *s = malloc(n);
    if (!s) return 0;
    snprintf(s, n, APC "%s", verb);
    b64(data, size, s + strlen(s));
    strcat(s, ST);
    term_ctl(s);
    free(s);
    return 1;
}

/* is `name` in this BBS's cache?  1 yes, 0 no, -1 no answer */
static int s_list_ms = 2500;
int caps_cached(const char *name)
{
    char q[96];
    snprintf(q, sizeof q, APC "C;L;%s" ST, name);
    term_ctl(q);
    if (!list_wait(s_list_ms)) return -1;
    {
        const char *p = g_caps.cache;
        size_t n = strlen(name);
        while (*p) {
            if (!strncmp(p, name, n) && (p[n] == '\n' || p[n] == 0)) return 1;
            p = strchr(p, '\n');
            if (!p) break;
            p++;
        }
    }
    return 0;
}

int caps_store(const char *name, const unsigned char *data, unsigned size)
{
    char verb[96];
    int ok;
    snprintf(verb, sizeof verb, "C;S;%s;", name);
    if (!apc_b64(verb, data, size)) return 0;
    s_list_ms = 60000;                                /* the answer comes after the picture: a slow line takes a while */
    ok = caps_cached(name) == 1;
    s_list_ms = 2500;
    return ok;
}

/* The art goes into this BBS's SyncTERM cache once (the name carries a hash
 * of it, and SyncTERM keeps the file between calls), then into image buffer 1
 * each session: the JPEG XL where SyncTERM decodes it, else the PPM.  The PBM
 * mask cuts the sprites out of either: SyncTERM ignores a JPEG XL's alpha. */
static int store_ppm(const char *name, const unsigned char *z, unsigned zsize, unsigned size)
{
    unsigned char *p = malloc(size);
    int ok = p && inflate_raw(z, zsize, p, size) && caps_store(name, p, size);
    free(p);
    return ok;
}
static void sending(unsigned kb)
{
    char line[80];
    scr_clear(ATTR(GRAY, BLACK));
    scr_center(11, "Sending the HD graphics to your terminal...", ATTR(WHITE, BLACK));
    snprintf(line, sizeof line, "about %u KB, once: SyncTERM keeps them for this BBS", kb);
    scr_center(13, line, ATTR(DGRAY, BLACK));
    scr_flush();
}
static int s_hd_ready = 0;
static int have(const char *name, int kind, const HdPicture *t)     /* kind: 0 mask, 1 sheet, 2 picture t */
{
    int jxl = g_caps.jxl == 1, ok;
    unsigned size = kind == 0 ? g_hds->pbm_size : kind == 1 ? (jxl ? g_hds->jxl_size : g_hds->ppm_size) : (jxl ? t->jxl_size : t->ppm_size);
    if (caps_cached(name) == 1) return 1;
    if (size > 30000) sending(size / 3 * 4 / 1024);
    ok = kind == 0 ? caps_store(name, g_hds->pbm, g_hds->pbm_size)
       : kind == 1 ? (jxl ? caps_store(name, g_hds->jxl, g_hds->jxl_size) : store_ppm(name, g_hds->ppmz, g_hds->ppmz_size, g_hds->ppm_size))
       : (jxl ? caps_store(name, t->jxl, t->jxl_size) : store_ppm(name, t->ppmz, t->ppmz_size, t->ppm_size));
    scr_invalidate();
    if (!ok) s_hd_failed = 1;                      /* a full cache, or a read-only one: stay in 24-bit */
    return ok;
}
static int hd_prepare(void)
{
    int jxl = g_caps.jxl == 1;
    char b[160];
    if (s_hd_ready) return 1;
    if (s_hd_failed || !sheet()) return 0;
    g_hds = sheet();
    if (!have(g_hds->pbm_file, 0, NULL) || !have(jxl ? g_hds->jxl_file : g_hds->ppm_file, 1, NULL)) return 0;
    snprintf(b, sizeof b, APC "C;%s;B=1;%s" ST APC "C;LoadPBM;%s" ST, jxl ? "LoadJXL" : "LoadPPM", jxl ? g_hds->jxl_file : g_hds->ppm_file, g_hds->pbm_file);
    term_ctl(b);
    s_hd_ready = 1;
    return 1;
}

/* A whole picture, sent the first time it's needed.  0: HD has just gone off. */
int caps_picture_ready(int id)
{
    static unsigned char ready[PIC_COUNT];
    const HdPicture *t = &g_hd_picture[g_hds - g_hd_sheets][id];
    if (!s_hd) return 0;
    if (!ready[id]) {
        if (!have(g_caps.jxl == 1 ? t->jxl_file : t->ppm_file, 2, t)) { s_hd = 0; term_set_depth(DEPTH_24BIT); return 0; }
        ready[id] = 1;
    }
    return 1;
}
void caps_draw_picture(int id, int row, int rows)
{
    const HdPicture *t = &g_hd_picture[g_hds - g_hd_sheets][id];
    char b[160];
    snprintf(b, sizeof b, APC "C;%s;SW=%d;SH=%d;DX=0;DY=%d;%s" ST, g_caps.jxl == 1 ? "DrawJXL" : "DrawPPM", t->w, rows * g_hds->ch, (row - 1) * g_hds->ch, g_caps.jxl == 1 ? t->jxl_file : t->ppm_file);
    scr_pre(b);
}

void caps_set_color(int pref)
{
    int d = DEPTH_16;
    s_hd = (pref == COLOR_HD || pref == COLOR_AUTO) && caps_can_hd() && hd_prepare();
    if (s_hd || pref == COLOR_HD || pref == COLOR_24BIT || (pref == COLOR_AUTO && caps_can_24bit())) d = DEPTH_24BIT;
    else if (pref == COLOR_256 || (pref == COLOR_AUTO && caps_can_256())) d = DEPTH_256;
    if (pref == COLOR_HD && !s_hd && !caps_can_24bit()) d = caps_can_256() ? DEPTH_256 : DEPTH_16;
    term_set_depth(d);
}

/* the next one of them this terminal can show */
int caps_next_color(int pref)
{
    int i;
    for (i = 1; i <= NCOLOR_PREFS; i++) {
        int p = (pref + i) % NCOLOR_PREFS;
        if (p == COLOR_AUTO || p == COLOR_16 || (p == COLOR_256 && caps_can_256()) || (p == COLOR_24BIT && caps_can_24bit()) || (p == COLOR_HD && caps_can_hd())) return p;
    }
    return COLOR_AUTO;
}

/* what the screen is showing right now, for the Options screen */
const char *caps_display_name(void)
{
    return s_hd ? "HD" : term_24bit() ? "24-bit" : term_256() ? "256 colors" : "16 colors";
}

const char *caps_color_name(int pref)
{
    if (pref == COLOR_16) return "16 colors";
    if (pref == COLOR_256) return "256 colors";
    if (pref == COLOR_24BIT) return "24-bit color";
    if (pref == COLOR_HD) return s_hd ? "HD pixel graphics" : "HD (not on this terminal)";
    return s_hd ? "Auto (HD pixel graphics)" : caps_can_24bit() ? "Auto (24-bit color)" : caps_can_256() ? "Auto (256 colors)" : "Auto (16 colors)";
}

static const char *da2_name(void)
{
    switch (g_caps.da2_kind) {
        case 0:
            if (g_caps.da2_ver == 10) return "Windows Terminal";
            if (g_caps.da2_ver == 95) return "iTerm2";
            if (g_caps.da2_ver == 136) return "PuTTY";
            return "VT100-class terminal";
        case 1: return "VT220-class terminal";
        case 41: return "xterm";
        case 65: return "VTE terminal";
        case 77: return "mintty";
        case 83: return "GNU screen";
        case 84: return "tmux";
        case 85: return "rxvt-unicode";
    }
    return "ANSI terminal";
}

const char *caps_describe(void)
{
    static char buf[120];
    const char *c = caps_can_hd() ? ", HD" : caps_can_24bit() ? ", 24-bit color" : caps_can_256() ? ", 256 colors" : "";
    if (g_caps.cterm)
        snprintf(buf, sizeof buf, "%s (CTerm %d.%d)%s%s", g_caps.ident[0] ? g_caps.ident : g_caps.ctda ? "SyncTERM" : "CTerm terminal",
                 g_caps.rev_major, g_caps.rev_minor, *c ? c : s_ice ? ", iCE color" : "", g_caps.midi == 1 ? ", MIDI" : "");
    else if (g_caps.ident[0]) snprintf(buf, sizeof buf, "%s%s", g_caps.ident, c);
    else if (g_caps.da2) snprintf(buf, sizeof buf, "%s%s", da2_name(), c);
    else if (g_caps.answered) snprintf(buf, sizeof buf, "ANSI terminal");
    else snprintf(buf, sizeof buf, "ANSI terminal (no replies)");
    return buf;
}
