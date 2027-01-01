/* ANetCHESS -- terminal layer. See term.h. */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "OpenDoor.h"
#include "term.h"
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#endif

TermCaps g_caps;

/* A cell's colors are any Colors.  The front buffer keeps what the terminal
 * really shows as a "look": fg | bg << 32 after fitting the colors to the
 * output depth and folding bright backgrounds (-1 = unknown). */
typedef struct { unsigned char ch; Color fg, bg; } Cell;
typedef struct { unsigned char ch; int64_t key; } Shown;
static Cell  g_back[SCR_H][SCR_W];
static Shown g_front[SCR_H][SCR_W];
static int   g_front_valid = 0;
static int64_t t_attr = -1;            /* what the terminal is set to between frames (-1 = unknown) */
static int   t_x = -1, t_y = -1;
static int   g_ice = 0, g_sync = 0, g_depth = DEPTH_16;

/* Output is collected here and handed to od_disp_emu() in one call per
 * frame.  od_disp_emu() needs a NUL-terminated string, which is safe:
 * scr_putc() never stores a 0 byte. */
static char   g_out[96 * 1024];
static size_t g_outlen = 0;
static unsigned long g_sends = 0;     /* how many times output has gone out */

static void out_send(void)
{
    if (!g_outlen) return;
    g_sends++;
    g_out[g_outlen] = '\0';
#ifdef _WIN32
    /* not od_disp_emu() for a caller: it also draws all of it in the window on
     * the BBS computer, letter by letter, and the caller waits for that */
    if (od_control.baud) od_disp(g_out, (INT)g_outlen, FALSE);
    else
#endif
    od_disp_emu(g_out, TRUE);
    g_outlen = 0;
}
static void out_raw(const char *s, size_t n)
{
    if (g_outlen + n + 1 >= sizeof(g_out)) out_send();    /* never expected; flush early */
    memcpy(g_out + g_outlen, s, n);
    g_outlen += n;
}
static void out_str(const char *s) { out_raw(s, strlen(s)); }

/* Control strings: the caller's terminal only.  The local window's ANSI
 * emulator doesn't know APC/OSC/DCS strings and would print them. */
void term_ctl(const char *s)
{
    out_send();                                      /* keep the byte order */
    if (*s) od_disp(s, (INT)strlen(s), FALSE);
}

/* ------------------------------------------------------------------ */
/*  Colors                                                             */
/* ------------------------------------------------------------------ */
void term_set_ice(int on) { if (g_ice != !!on) { g_ice = !!on; scr_invalidate(); } }
void term_set_sync(int on) { g_sync = !!on; }
int scr_ice_ok(void) { return g_ice; }
void term_set_depth(int depth)
{
    if (depth != DEPTH_256 && depth != DEPTH_24BIT) depth = DEPTH_16;
    if (g_depth != depth) { g_depth = depth; scr_invalidate(); }
}
int term_depth(void) { return g_depth; }
int term_256(void) { return g_depth != DEPTH_16; }
int term_24bit(void) { return g_depth == DEPTH_24BIT; }

static const int ANSI_FG[8] = { 30, 34, 32, 36, 31, 35, 33, 37 };
static const int XLV[6] = { 0, 95, 135, 175, 215, 255 };
static const unsigned char VGA_RGB[16][3] = {
    {0,0,0},{0,0,170},{0,170,0},{0,170,170},{170,0,0},{170,0,170},{170,85,0},{170,170,170},
    {85,85,85},{85,85,255},{85,255,85},{85,255,255},{255,85,85},{255,85,255},{255,255,85},{255,255,255} };

void term_rgb_of(Color c, int rgb[3])
{
    if (TC_IS(c)) { rgb[0] = TC_R(c); rgb[1] = TC_G(c); rgb[2] = TC_B(c); }
    else if ((c & 255) < 16) { rgb[0] = VGA_RGB[c & 15][0]; rgb[1] = VGA_RGB[c & 15][1]; rgb[2] = VGA_RGB[c & 15][2]; }
    else if ((c & 255) < 232) { int i = (int)(c & 255) - 16; rgb[0] = XLV[i / 36]; rgb[1] = XLV[i / 6 % 6]; rgb[2] = XLV[i % 6]; }
    else rgb[0] = rgb[1] = rgb[2] = 8 + 10 * ((int)(c & 255) - 232);
}

/* the nearest DOS color to each xterm color, built once */
uint8_t term_dos_of(uint8_t xc)
{
    static uint8_t map[256];
    static int built = 0;
    if (xc < 16) return xc;
    if (!built) {
        int i, k;
        for (i = 16; i < 256; i++) {
            int v[3];
            long best = -1;
            term_rgb_of((Color)i, v);
            for (k = 0; k < 16; k++) {
                long dr = v[0] - VGA_RGB[k][0], dg = v[1] - VGA_RGB[k][1], db = v[2] - VGA_RGB[k][2];
                long d = 3 * dr * dr + 4 * dg * dg + 2 * db * db;
                if (best < 0 || d < best) { best = d; map[i] = (uint8_t)k; }
            }
        }
        built = 1;
    }
    return map[xc];
}

/* RGB to the nearest of the xterm cube (16-231) and gray ramp (232-255) */
uint8_t term_x256_of(Color c)
{
    /* the nearest by brightness and hue, not channel by channel: that turned
     * dark browns green.  Remembered, for every 32 x 32 x 32 of them. */
    static uint8_t known[32768];
    int v[3], i, y, u, w, best = 16, key;
    long least = 0x7FFFFFFF;
    if (!TC_IS(c)) return (uint8_t)c;
    v[0] = TC_R(c); v[1] = TC_G(c); v[2] = TC_B(c);
    key = (v[0] >> 3) << 10 | (v[1] >> 3) << 5 | v[2] >> 3;
    if (known[key]) return known[key];
    for (i = 0; i < 3; i++) v[i] = (v[i] & ~7) + 4;
    y = 299 * v[0] + 587 * v[1] + 114 * v[2]; u = v[2] * 1000 - y; w = v[0] * 1000 - y;
    for (i = 16; i < 255; i++) {
        int t[3], ty;
        long dy, du, dw, d;
        term_rgb_of((Color)i, t);
        ty = 299 * t[0] + 587 * t[1] + 114 * t[2];
        dy = (y - ty) / 1000; du = (u - (t[2] * 1000 - ty)) / 1000; dw = (w - (t[0] * 1000 - ty)) / 1000;
        d = 2 * dy * dy + du * du / 2 + 2 * dw * dw;
        if (d < least) { least = d; best = i; }
    }
    return known[key] = (uint8_t)best;
}

#define KF(k) ((Color)((uint64_t)(k) & 0xFFFFFFFFu))
#define KB(k) ((Color)((uint64_t)(k) >> 32))
#define KEY_OF(f, b) ((int64_t)((uint64_t)(f) | ((uint64_t)(b) << 32)))
static int64_t look(Color fg, Color bg)
{
    if (g_depth != DEPTH_24BIT) { fg = term_x256_of(fg); bg = term_x256_of(bg); }
    if (g_depth == DEPTH_16) {
        fg = term_dos_of((uint8_t)fg); bg = term_dos_of((uint8_t)bg);
        if (!g_ice) bg &= 7;                          /* no bright backgrounds: the dark twin */
    }
    return (int64_t)((uint64_t)fg | ((uint64_t)bg << 32));
}
static int classic(int64_t k) { Color f = KF(k), b = KB(k); return f < 16 && b < 16 && (b < 8 || g_ice); }
static int legacy(int64_t k) { return (int)((KF(k) & 15) | ((KB(k) & 15) << 4)); }

static void sgr_full(int a, char *buf)
{
    int fg = a & 15, bg = (a >> 4) & 15;
    sprintf(buf, "\x1b[0;%s%s%d;%dm", (fg & 8) ? "1;" : "", (bg & 8) ? "5;" : "", ANSI_FG[fg & 7], ANSI_FG[bg & 7] + 10);
}
/* shortest 16-color SGR from attribute `from` (-1 unknown) to `to` */
static void sgr_delta(int from, int to, char *buf)
{
    int ff = from & 15, tf = to & 15, fb = (from >> 4) & 15, tb = (to >> 4) & 15;
    char *p = buf;
    if (from < 0 || ((ff & 8) && !(tf & 8)) || ((fb & 8) && !(tb & 8))) { sgr_full(to, buf); return; }   /* bold/blink off needs reset */
    p += sprintf(p, "\x1b[");
    if (!(ff & 8) && (tf & 8)) p += sprintf(p, "1;");
    if (!(fb & 8) && (tb & 8)) p += sprintf(p, "5;");
    if ((ff & 7) != (tf & 7)) p += sprintf(p, "%d;", ANSI_FG[tf & 7]);
    if ((fb & 7) != (tb & 7)) p += sprintf(p, "%d;", ANSI_FG[tb & 7] + 10);
    if (p == buf + 2) { buf[0] = '\0'; return; }
    p[-1] = 'm';
    *p = '\0';
}
static char *spec_fg(Color f, char *p)
{
    if (f < 16) return p + sprintf(p, "%s%d", (f & 8) ? "1;" : "", ANSI_FG[f & 7]);
    if (TC_IS(f)) return p + sprintf(p, "38;2;%d;%d;%d", TC_R(f), TC_G(f), TC_B(f));
    return p + sprintf(p, "38;5;%u", (unsigned)f);
}
static char *spec_bg(Color b, char *p)
{
    if (b < 8) return p + sprintf(p, "%d", ANSI_FG[b] + 10);
    if (b < 16) return g_ice ? p + sprintf(p, "5;%d", ANSI_FG[b & 7] + 10) : p + sprintf(p, "48;5;%d", ANSI_FG[b & 7] - 30 + 8);
    if (TC_IS(b)) return p + sprintf(p, "48;2;%d;%d;%d", TC_R(b), TC_G(b), TC_B(b));
    return p + sprintf(p, "48;5;%u", (unsigned)b);
}
/* bold (bright DOS fg) and blink (iCE bright bg) would also act on a 38;5 /
 * 38;2 color: change just one side only when neither is on */
static int sgr_flags(int64_t k) { Color f = KF(k), b = KB(k); return (f < 16 && (f & 8)) || (b >= 8 && b < 16 && g_ice); }

static void sgr_to(int64_t from, int64_t to, char *buf)
{
    char *p = buf;
    if (classic(to) && from >= 0 && classic(from)) { sgr_delta(legacy(from), legacy(to), buf); return; }
    if (classic(to)) { sgr_full(legacy(to), buf); return; }
    if (from >= 0 && !sgr_flags(from) && !sgr_flags(to)) {
        p += sprintf(p, "\x1b[");
        if (KF(from) != KF(to)) { p = spec_fg(KF(to), p); *p++ = ';'; }
        if (KB(from) != KB(to)) { p = spec_bg(KB(to), p); *p++ = ';'; }
        if (p == buf + 2) { buf[0] = 0; return; }
        p[-1] = 'm'; *p = 0;
        return;
    }
    p += sprintf(p, "\x1b[0;");
    p = spec_fg(KF(to), p); *p++ = ';';
    p = spec_bg(KB(to), p);
    strcpy(p, "m");
}

/* ------------------------------------------------------------------ */
/*  The cell buffer                                                    */
/* ------------------------------------------------------------------ */
void scr_clear(uint8_t attr)
{
    int x, y;
    for (y = 0; y < SCR_H; y++)
        for (x = 0; x < SCR_W; x++) { g_back[y][x].ch = ' '; g_back[y][x].fg = attr & 15; g_back[y][x].bg = attr >> 4; }
}

void scr_putc2(int x, int y, unsigned char c, Color fg, Color bg)
{
    if (x < 1 || y < 1 || x > SCR_W || y > SCR_H) return;
    if (x == SCR_W && y == SCR_H) return;             /* writing here scrolls the screen */
    if (c < 32 || c == 127 || c == 255) c = ' ';      /* control bytes are never safe to send */
    g_back[y - 1][x - 1].ch = c;
    g_back[y - 1][x - 1].fg = fg;
    g_back[y - 1][x - 1].bg = bg;
}
void scr_putc(int x, int y, unsigned char c, uint8_t attr) { scr_putc2(x, y, c, attr & 15, attr >> 4); }

void scr_put(int x, int y, const char *s, uint8_t attr)
{
    for (; *s; s++, x++) scr_putc(x, y, (unsigned char)*s, attr);
}
void scr_put2(int x, int y, const char *s, Color fg, Color bg)
{
    for (; *s; s++, x++) scr_putc2(x, y, (unsigned char)*s, fg, bg);
}

void scr_center(int y, const char *s, uint8_t attr)
{
    scr_put((SCR_W - (int)strlen(s)) / 2 + 1, y, s, attr);
}

void scr_fill(int x, int y, int w, int h, unsigned char c, uint8_t attr)
{
    int i, j;
    for (j = 0; j < h; j++) for (i = 0; i < w; i++) scr_putc(x + i, y + j, c, attr);
}

void scr_box(int x, int y, int w, int h, uint8_t attr, const char *title)
{
    int i;
    scr_putc(x, y, 0xDA, attr); scr_putc(x + w - 1, y, 0xBF, attr);
    scr_putc(x, y + h - 1, 0xC0, attr); scr_putc(x + w - 1, y + h - 1, 0xD9, attr);
    for (i = 1; i < w - 1; i++) { scr_putc(x + i, y, 0xC4, attr); scr_putc(x + i, y + h - 1, 0xC4, attr); }
    for (i = 1; i < h - 1; i++) { scr_putc(x, y + i, 0xB3, attr); scr_putc(x + w - 1, y + i, 0xB3, attr); }
    if (title && *title) { char t[80]; snprintf(t, sizeof t, " %s ", title); scr_put(x + 2, y, t, attr); }
}

void scr_printf(int x, int y, uint8_t attr, const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    scr_put(x, y, buf, attr);
}

uint8_t scr_attr(int x, int y)
{
    Cell *c;
    if (x < 1 || y < 1 || x > SCR_W || y > SCR_H) return 7;
    c = &g_back[y - 1][x - 1];
    return (uint8_t)(term_dos_of(term_x256_of(c->fg)) | (term_dos_of(term_x256_of(c->bg)) << 4));
}

void scr_invalidate(void) { g_front_valid = 0; t_attr = -1; t_x = t_y = -1; }

/* A hole is a cell with character 0: scr_flush() leaves it alone, and doesn't
 * know what the terminal shows there. */
void scr_hole(int x, int y, int w, int h)
{
    int i, j;
    for (j = y - 1; j < y - 1 + h && j < SCR_H; j++)
        for (i = x - 1; i < x - 1 + w && i < SCR_W; i++) { g_back[j][i].ch = 0; g_front[j][i].ch = 0; g_front[j][i].key = -1; }
}

static char  *g_pre = NULL;
static size_t g_prelen = 0, g_precap = 0;
void scr_pre(const char *s)
{
    size_t n = strlen(s);
    if (g_prelen + n + 1 > g_precap) {
        size_t cap = (g_prelen + n + 1) * 2 + 4096;
        char *p = realloc(g_pre, cap);
        if (!p) return;
        g_pre = p; g_precap = cap;
    }
    memcpy(g_pre + g_prelen, s, n + 1);
    g_prelen += n;
}

/* Half blocks, blanks and full blocks in 256 or 24-bit colors can each be drawn
 * more than one way; take the one that needs the fewest color codes after cur.
 * A blank's own text color (or a full block's background) is left as it was. */
static int64_t cheapest(int64_t cur, int64_t want, unsigned char *ch)
{
    Color cf = KF(cur), cb = KB(cur), f = KF(want), b = KB(want);
    if (cur < 0 || cf < 16 || cb < 16 || b < 16) return want;
    if (*ch == ' ' || *ch == 0xDB) {
        Color c = *ch == ' ' ? b : f;
        if (c < 16) return want;
        if (c == cb) { *ch = ' '; return cur; }
        if (c == cf) { *ch = 0xDB; return cur; }
        *ch = ' ';
        return KEY_OF(cf, c);
    }
    if ((*ch == 0xDF || *ch == 0xDC) && f >= 16 && (f != cf) + (b != cb) > (b != cf) + (f != cb)) {
        *ch = *ch == 0xDF ? 0xDC : 0xDF;
        return KEY_OF(b, f);
    }
    return want;
}

void scr_flush(void)
{
    int x, y, cx = t_x, cy = t_y;
    int64_t cur = t_attr;
    char esc[80];
    size_t start;
    unsigned long sends = g_sends;
    if (g_sync) out_str("\x1b[?2026h");              /* the frame appears all at once */
    start = g_outlen;
    if (!g_front_valid) {
        out_str("\x1b[0m\x1b[2J\x1b[H");
        cur = 7; cx = 0; cy = 0;
        for (y = 0; y < SCR_H; y++) for (x = 0; x < SCR_W; x++) { g_front[y][x].ch = ' '; g_front[y][x].key = -1; }
        g_front_valid = 1;
    }
    if (g_prelen) { term_ctl(g_pre); g_prelen = 0; }
    for (y = 0; y < SCR_H; y++) {
        for (x = 0; x < SCR_W; x++) {
            Cell b = g_back[y][x];
            int64_t bs = look(b.fg, b.bg);
            unsigned char ch = b.ch;
            if ((x == SCR_W - 1 && y == SCR_H - 1) || !ch) continue;
            if (ch == g_front[y][x].ch && bs == g_front[y][x].key) continue;
            /* re-sending a short run of unchanged cells beats a cursor jump,
             * as long as they need no color change */
            if (cy == y && cx < x && x - cx <= 4) {
                int k, ok = 1;
                for (k = cx; k < x; k++) {
                    int64_t ck = look(g_back[y][k].fg, g_back[y][k].bg);
                    if (!g_back[y][k].ch) { ok = 0; break; }
                    if (ck != cur && !(g_back[y][k].ch == ' ' && cur >= 0 && KB(ck) == KB(cur))) { ok = 0; break; }
                }
                if (ok) { for (k = cx; k < x; k++) out_raw((const char *)&g_back[y][k].ch, 1); cx = x; }
            }
            if (cy == y && cx < x) { sprintf(esc, x - cx == 1 ? "\x1b[C" : "\x1b[%dC", x - cx); out_str(esc); }
            else if (cy != y || cx != x) { sprintf(esc, "\x1b[%d;%dH", y + 1, x + 1); out_str(esc); }
            if (bs != cur) {
                /* the same look without a color change when possible: a half
                 * block flipped (upper in fg/bg == lower in bg/fg), or a blank
                 * / full block that only needs the matching color */
                int64_t sw = (int64_t)((uint64_t)KB(bs) | ((uint64_t)KF(bs) << 32));
                if ((ch == 0xDF || ch == 0xDC) && cur >= 0 && sw == cur && (classic(sw) ? (KB(sw) < 8 || g_ice) : 1)) ch = ch == 0xDF ? 0xDC : 0xDF;
                else if (ch == ' ' && cur >= 0 && KB(bs) == KB(cur)) ;
                else if (ch == 0xDB && cur >= 0 && KF(bs) == KF(cur)) ;
                else {
                    int64_t to = cheapest(cur, bs, &ch);
                    if (to != cur) { sgr_to(cur, to, esc); out_str(esc); cur = to; }
                }
            }
            out_raw((const char *)&ch, 1);
            g_front[y][x].ch = b.ch;                 /* the logical cell, even if drawn flipped */
            g_front[y][x].key = bs;
            cx = x + 1; cy = y;
            if (cx >= SCR_W) { cx = -1; cy = -1; }
        }
    }
    t_attr = cur; t_x = cx; t_y = cy;
    if (g_sync) {
        if (g_sends == sends && g_outlen == start) g_outlen = start - 8;   /* nothing changed: drop the empty BSU */
        else out_str("\x1b[?2026l");
    }
    out_send();
}

/* ------------------------------------------------------------------ */
/*  Input                                                              */
/* ------------------------------------------------------------------ */
/* Input is read with GETIN_RAW and escape sequences are decoded here.
 * OpenDoors' own translation appends every byte that arrives soon after an
 * ESC to a small buffer with no bounds check, so an ESC followed by a burst
 * of keys -- easy in an action game -- writes past it.  Raw mode never
 * touches that buffer.  Terminal replies (Device Attributes, the CTerm
 * feature list, version strings, cell size) are decoded into g_caps here
 * and never come back as keys. */
#define SEQ_BYTE_MS 120          /* a sequence's bytes arrive as one burst */
#define ESC_NEXT_MS 150          /* ...but a relaying BBS can split ESC from the rest */

static int g_pend[64];
static int g_npend = 0;

/* next byte, pushed-back first; -1 timeout; local extended keys come back
 * as 0x1000 | scan code */
static int rd(int wait_ms)
{
    tODInputEvent ev;
    if (g_npend) {
        int c = g_pend[0];
        memmove(g_pend, g_pend + 1, (size_t)(--g_npend) * sizeof g_pend[0]);
        return c;
    }
    if (!od_get_input(&ev, (tODMilliSec)(wait_ms < 0 ? 0 : wait_ms), GETIN_RAW)) return -1;
    if (ev.EventType == EVENT_EXTENDED_KEY) return 0x1000 | (unsigned char)ev.chKeyPress;
    return (unsigned char)ev.chKeyPress;
}
static void unrd(int c)
{
    if (g_npend >= (int)(sizeof g_pend / sizeof g_pend[0])) return;
    memmove(g_pend + 1, g_pend, (size_t)g_npend * sizeof g_pend[0]);
    g_pend[0] = c;
    g_npend++;
}

static int ext_key(int scan)
{
    switch (scan) {
        case OD_KEY_UP: return KEY_UP;
        case OD_KEY_DOWN: return KEY_DOWN;
        case OD_KEY_LEFT: return KEY_LEFT;
        case OD_KEY_RIGHT: return KEY_RIGHT;
    }
    return KEY_NONE;
}

static void da_reply(int priv, const long *v, int nv, int final)
{
    int i;
    if (final == 'c' && priv == '=' && nv >= 5 && v[0] == 67 && v[1] == 84 && v[2] == 101 && v[3] == 114 && v[4] == 109) {
        g_caps.answered = g_caps.cterm = 1;            /* "CTerm" */
        g_caps.rev_major = nv > 5 ? (int)v[5] : 0;
        g_caps.rev_minor = nv > 6 ? (int)v[6] : 0;
    } else if (final == 'c' && priv == '?') {
        g_caps.answered = 1;
    } else if (final == 'c' && priv == '>') {
        g_caps.da2 = 1; g_caps.da2_kind = (int)v[0]; g_caps.da2_ver = nv > 1 ? (int)v[1] : 0;
    } else if (final == 'c' && priv == '<' && nv >= 1 && v[0] == 0) {
        g_caps.ctda = 1;
        for (i = 1; i < nv; i++) {
            if (v[i] == 2) g_caps.ice_ok = 1;
            if (v[i] == 3) g_caps.pal = 1;
            if (v[i] == 4) g_caps.pixels = 1;
            if (v[i] == 6) g_caps.ext_pal = 1;
            if (v[i] == 8) g_caps.keys = 1;
            if (v[i] == 9) g_caps.pads = 1;
        }
    } else if (final == 'n' && priv == '=' && nv >= 3 && v[0] == 3) {     /* CSI = 3 ; height ; width n: the cell size; CSI 6 t knows better */
        if (!g_caps.cell_h) { g_caps.cell_h = (int)v[1]; g_caps.cell_w = (int)v[2]; }
    } else if (final == 'n' && priv == '=' && nv >= 3 && v[0] == 7) {
        /* audio: 7;102;avail answers the MIDI query; 7;<channel>;<state> is a
         * channel's state (sent by itself when an armed channel goes idle) */
        if (v[1] == 102) g_caps.midi = v[2] ? 1 : 0;
        else if (v[1] == 100) g_caps.sndfile = v[2] ? 1 : 0;
        else if (v[1] <= 16) { g_caps.audio_chan = (int)v[1]; g_caps.audio_state = (int)v[2]; g_caps.audio_events++; }
    }
}

/* ------------------------------------------------------------------ */
/*  Held keys and gamepads (SyncTERM 2.0: docs/cterm.adoc, CSI = 1 h,  */
/*  CSI = 2 h, CSI = 6 h).  Key numbers are evdev's.                   */
/* ------------------------------------------------------------------ */
static int g_holding = 0;
static unsigned char g_down[768];                /* evdev keys and buttons */
static int g_axis_x, g_axis_y, g_hat_x, g_hat_y, g_trig_r, g_trig_l;
static int g_kq[32], g_nkq = 0;                  /* presses that came several to a report */

static int key_of_evdev(int k)
{
    static const char ROW[] = "\0\x1b" "1234567890\0\0\0\0QWERTYUIOP\0\0\0\0ASDFGHJKL\0\0\0\0\0ZXCVBNM";
    switch (k) {
        case 1: return KEY_ESC;     case 14: return KEY_BKSP;
        case 28: case 96: return KEY_ENTER;
        case 57: return ' ';
        case 103: return KEY_UP;    case 108: return KEY_DOWN;
        case 105: return KEY_LEFT;  case 106: return KEY_RIGHT;
        case 71: return '7';        case 72: return '8';  case 73: return '9';
        case 75: return '4';        case 76: return '5';  case 77: return '6';
        case 79: return '1';        case 80: return '2';  case 81: return '3';  case 82: return '0';
        /* a gamepad, for the menus too: A fires, B uses, X / Y choose, Start pauses */
        case 304: return ' ';       case 305: return 'X';
        case 307: case 308: case 310: case 311: return 'Z';
        case 315: return 'P';       case 314: return 'Q';
        case 544: return KEY_UP;    case 545: return KEY_DOWN;
        case 546: return KEY_LEFT;  case 547: return KEY_RIGHT;
    }
    if (k > 1 && k < (int)sizeof ROW - 1 && ROW[k]) return (unsigned char)ROW[k];
    return KEY_NONE;
}
static int key_queue(int k)                       /* the first comes back now, the rest wait */
{
    if (k != KEY_NONE && g_nkq < 32) g_kq[g_nkq++] = k;
    return KEY_NONE;
}
static void key_edges(const long *v, int nv, int down)
{
    int i;
    for (i = 0; i < nv; i++) {
        if (v[i] <= 0 || v[i] >= (long)sizeof g_down) continue;
        if (down && !g_down[v[i]]) key_queue(key_of_evdev((int)v[i]));
        g_down[v[i]] = (unsigned char)down;
    }
}
static int unzig(long n) { return (int)((n & 1) ? -((n + 1) / 2) : n / 2); }
static void pad_report(const long *v, int nv)
{
    if (nv >= 5 && v[0] == 3) {
        int code = (int)v[3], val = unzig(v[4]);
        if (v[2] == 1) { long k = code; key_edges(&k, 1, v[4] != 0); }
        else if (v[2] == 3) switch (code) {
            case 0:  g_axis_x = val; break;
            case 1:  g_axis_y = val; break;
            case 16: if (val && val != g_hat_x) key_queue(val < 0 ? KEY_LEFT : KEY_RIGHT); g_hat_x = val; break;
            case 17: if (val && val != g_hat_y) key_queue(val < 0 ? KEY_UP : KEY_DOWN); g_hat_y = val; break;
            case 5: case 9:  g_trig_r = val; break;
            case 2: case 10: g_trig_l = val; break;
        }
    } else if (nv >= 2 && v[0] == 5) {             /* unplugged: nothing stays held */
        int i;
        for (i = 256; i < (int)sizeof g_down; i++) g_down[i] = 0;
        g_axis_x = g_axis_y = g_hat_x = g_hat_y = g_trig_r = g_trig_l = 0;
    }
}
int term_hold_start(void)
{
    if (!g_caps.keys) return 0;
    if (!g_holding) {
        memset(g_down, 0, sizeof g_down);
        g_axis_x = g_axis_y = g_hat_x = g_hat_y = g_trig_r = g_trig_l = 0;
        g_nkq = 0;
        term_ctl("\x1b[=1h\x1b[=2h");
        if (g_caps.pads) term_ctl("\x1b[=6h");
        g_holding = 1;
    }
    return 1;
}
void term_hold_stop(void)
{
    if (!g_holding) return;
    term_ctl("\x1b[=2l\x1b[=1l");
    if (g_caps.pads) term_ctl("\x1b[=6l");
    g_holding = 0;
    g_nkq = 0;
    memset(g_down, 0, sizeof g_down);
}
int term_held(int what)
{
    const unsigned char *d = g_down;
    if (!g_holding) return 0;
    switch (what) {
        case HOLD_UP:    return d[103] || d[17] || d[72] || d[544] || g_hat_y < 0 || g_axis_y < -16000;
        case HOLD_DOWN:  return d[108] || d[31] || d[80] || d[545] || g_hat_y > 0 || g_axis_y > 16000 || g_trig_l > 12000;
        case HOLD_LEFT:  return d[105] || d[30] || d[75] || d[546] || g_hat_x < 0;
        case HOLD_RIGHT: return d[106] || d[32] || d[77] || d[547] || g_hat_x > 0;
        case HOLD_FIRE:  return d[57] || d[33] || d[76] || d[29] || d[97] || d[304] || g_trig_r > 12000;
    }
    return 0;
}
int term_down(int evdev) { return g_holding && evdev > 0 && evdev < (int)sizeof g_down && g_down[evdev]; }
float term_stick(void)
{
    float v = g_holding ? (float)g_axis_x / 32767.0f : 0;
    if (v > -0.18f && v < 0.18f) return 0;
    v = v < 0 ? (v + 0.18f) / 0.82f : (v - 0.18f) / 0.82f;
    return v < -1 ? -1 : v > 1 ? 1 : v;
}

/* ------------------------------------------------------------------ */
/*  Frame pacing                                                       */
/* ------------------------------------------------------------------ */
#define PACE_MAX 32
static uint64_t g_pace_at[PACE_MAX];
static int g_pace_sent = 0, g_pace_seen = 0, g_pace_rtt = 0, g_pace_last = 0, g_pace_off = 0;
static int ping(int wait_ms)            /* ms until the terminal has taken in everything sent so far; -1 no answer */
{
    uint64_t t0 = term_now();
    g_caps.acks = 0;
    term_ctl("\x1b[5n");
    while (!g_caps.acks) {
        if (term_now() - t0 > (uint64_t)wait_ms || !term_online()) return -1;
        term_key(5);
    }
    return (int)(term_now() - t0);
}
/* Lets the line run empty, then times it: a delay measured with frames
 * already queued up would pass for the line's own. */
void term_pace_reset(void)
{
    int a, b;
    g_pace_off = !g_caps.answered;
    g_pace_rtt = g_pace_last = 0;
    if (!g_pace_off && ping(6000) >= 0) {
        a = ping(2000); b = ping(2000);
        if (a >= 0 && b >= 0) g_pace_rtt = (a < b ? a : b) + 1;
    }
    g_pace_sent = g_pace_seen = 0;
    g_caps.acks = 0;
}
void term_pace_sent(void)
{
    if (g_pace_off) return;
    g_pace_at[g_pace_sent % PACE_MAX] = term_now();
    g_pace_sent++;
    term_ctl("\x1b[5n");
}
int term_pace_ready(int frame_ms)
{
    int out, limit;
    if (g_pace_off) return 1;
    while (g_pace_seen < g_caps.acks && g_pace_seen < g_pace_sent) {
        int rtt = (int)(term_now() - g_pace_at[g_pace_seen % PACE_MAX]);
        if (!g_pace_rtt || rtt < g_pace_rtt) g_pace_rtt = rtt > 0 ? rtt : 1;
        g_pace_last = rtt;
        g_pace_seen++;
    }
    out = g_pace_sent - g_pace_seen;
    /* what a line this long always has under way, and two frames more; one
     * when they are piling up (a slow line): fewer frames, but no lag */
    limit = (g_pace_rtt ? g_pace_rtt : 150) / frame_ms + (g_pace_last > g_pace_rtt + 150 ? 1 : 3);
    if (limit > PACE_MAX - 2) limit = PACE_MAX - 2;
    if (out < limit) return 1;
    if (term_now() - g_pace_at[g_pace_seen % PACE_MAX] > 4000) {   /* no answers: a terminal that can't, so don't wait */
        if (!g_caps.acks) g_pace_off = 1;
        g_pace_sent = g_pace_seen = 0; g_caps.acks = 0;
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/*  The mouse (DECSET 1000 clicks, 1003 every move, 1006 SGR reports)  */
/* ------------------------------------------------------------------ */
int g_mouse_x, g_mouse_y, g_mouse_down;      /* down: the left button is held */
static int g_mouse = MOUSE_OFF;
int term_mouse_ok(void) { return g_caps.cterm || g_caps.da2 || g_caps.ident[0]; }
void term_mouse(int mode)
{
    if (!term_mouse_ok()) mode = MOUSE_OFF;
    if (mode == g_mouse) return;
    if (g_mouse) term_ctl("\x1b[?1003l\x1b[?1000l\x1b[?1006l");
    if (mode) term_ctl(mode == MOUSE_HOVER ? "\x1b[?1006h\x1b[?1003h" : "\x1b[?1006h\x1b[?1000h");
    g_mouse = mode; g_mouse_down = 0;
}
static int mouse_report(const long *v, int nv, int final)       /* CSI < button ; x ; y M (m: let go) */
{
    int moved;
    if (nv < 3 || !g_mouse || v[1] < 1 || v[2] < 1 || v[1] > 1000 || v[2] > 1000) return KEY_NONE;
    moved = v[1] != g_mouse_x || v[2] != g_mouse_y;
    g_mouse_x = (int)v[1]; g_mouse_y = (int)v[2];
    if (v[0] & 64) return KEY_NONE;                        /* the wheel */
    if ((v[0] & 3) == 0) g_mouse_down = final == 'M'; else if ((v[0] & 35) == 35) g_mouse_down = 0;
    if (v[0] & 32) return g_mouse == MOUSE_HOVER && moved ? KEY_HOVER : KEY_NONE;
    return final == 'M' && (v[0] & ~28L) == 0 ? KEY_CLICK : KEY_NONE;      /* the left button, whatever Shift and Ctrl do */
}

/* after an ESC: a key, or KEY_NONE for a sequence that was consumed */
static int escape_sequence(void)
{
    int c, n = 0, nv = 0, priv = 0, interm = 0;
    long v[17];
    memset(v, 0, sizeof v);
    c = rd(ESC_NEXT_MS);
    if (c < 0) return KEY_ESC;                         /* a real Esc keypress */
    if (c & 0x1000) { unrd(c); return KEY_ESC; }
    if (c == '_' || c == ']' || c == 'P' || c == '^' || c == 'X') {
        /* APC / OSC / DCS / PM / SOS: read to ST (ESC \) or BEL.  Two name
         * the terminal (APC SyncTERM:VER;<v> and XTVERSION's DCS >|<name>) */
        int prev = 0, k, kind = c, len = 0;
        char s[8192];
        for (k = 0; k < 65536; k++) {
            c = rd(SEQ_BYTE_MS);
            if (c < 0 || (c & 0x1000)) break;
            if (c == 7 || (prev == 27 && c == '\\')) break;
            if (c != 27 && len < (int)sizeof s - 1) s[len++] = (char)c;
            prev = c;
        }
        s[len] = 0;
        if (kind == '_' && !strncmp(s, "SyncTERM:C;L\n", 13)) {     /* a cache listing: keep the names */
            const char *q = s + 13;
            int o = 0;
            while (*q && o < (int)sizeof g_caps.cache - 2) {
                while (*q && *q != '\t' && *q != '\n' && o < (int)sizeof g_caps.cache - 2) g_caps.cache[o++] = *q++;
                while (*q && *q != '\n') q++;
                if (*q == '\n') { q++; g_caps.cache[o++] = '\n'; }
            }
            g_caps.cache[o] = 0;
            g_caps.cache_replies++;
            return KEY_NONE;
        }
        {
            const char *name = kind == '_' && !strncmp(s, "SyncTERM:VER;", 13) ? s + 13
                             : kind == 'P' && !strncmp(s, ">|", 2) ? s + 2 : NULL;
            if (name) {
                int i, o = 0;
                for (i = 0; name[i] && o < (int)sizeof g_caps.ident - 1; i++)
                    if (name[i] >= 32 && name[i] < 127) g_caps.ident[o++] = name[i];
                g_caps.ident[o] = 0;
            }
        }
        return KEY_NONE;
    }
    if (c != '[' && c != 'O') { unrd(c); return KEY_ESC; }   /* Esc, then some other key */
    if (c == 'O') {                                    /* SS3: ESC O x */
        c = rd(SEQ_BYTE_MS);
        switch (c) {
            case 'A': return KEY_UP;   case 'B': return KEY_DOWN;
            case 'C': return KEY_RIGHT; case 'D': return KEY_LEFT;
        }
        if (c >= 0 && (c & 0x1000)) unrd(c);
        return KEY_NONE;
    }
    for (;;) {                                         /* CSI: parameters, then one final byte */
        c = rd(SEQ_BYTE_MS);
        if (c < 0) return KEY_NONE;
        if (c & 0x1000) { unrd(c); return KEY_NONE; }
        if (++n > 90) {                                /* runaway: read to its final byte, drop it */
            int k;
            for (k = 0; k < 256 && !(c >= 0x40 && c <= 0x7E); k++) { c = rd(SEQ_BYTE_MS); if (c < 0 || (c & 0x1000)) break; }
            return KEY_NONE;
        }
        if (c >= '0' && c <= '9') { if (v[nv] < 1000000) v[nv] = v[nv] * 10 + (c - '0'); continue; }
        if (c == ';' || c == ':') { if (nv < 16) nv++; continue; }
        if (c >= 0x3C && c <= 0x3F && n == 1) { priv = c; continue; }
        if (c >= 0x20 && c <= 0x2F) { interm = c; continue; }
        break;
    }
    nv++;
    if (n == 1 && c == 'M') { rd(SEQ_BYTE_MS); rd(SEQ_BYTE_MS); rd(SEQ_BYTE_MS); return KEY_NONE; }   /* X10 mouse */
    if (priv == '=' && interm == '-' && c == 'n' && v[0] == 1) { g_caps.jxl = v[1] == 1; return KEY_NONE; }   /* Q;JXL */
    if (priv == '=' && !interm && (c == 'K' || c == 'k')) { key_edges(v, nv, c == 'K'); return KEY_NONE; }
    if (priv == '=' && !interm && c == 'J') { pad_report(v, nv); return KEY_NONE; }
    if (!priv && !interm && c == 'n' && v[0] == 0) { g_caps.acks++; return KEY_NONE; }
    if (priv == '<' && !interm && (c == 'M' || c == 'm')) return mouse_report(v, nv, c);
    if (priv && !interm && (c == 'c' || c == 'n')) { da_reply(priv, v, nv, c); return KEY_NONE; }
    if (!priv && !interm && c == 't' && nv >= 3 && v[0] == 6) { g_caps.cell_h = (int)v[1]; g_caps.cell_w = (int)v[2]; return KEY_NONE; }
    if (priv || interm) return KEY_NONE;
    switch (c) {
        case 'A': return KEY_UP;
        case 'B': return KEY_DOWN;
        case 'C': return KEY_RIGHT;
        case 'D': return KEY_LEFT;
    }
    return KEY_NONE;                                   /* F-keys, Home, mouse reports... ignored */
}

static int g_keepcase = 0;
int term_key_typed(int wait_ms)          /* like term_key(), letters as typed */
{
    int k;
    g_keepcase = 1;
    k = term_key(wait_ms);
    g_keepcase = 0;
    return k;
}

int term_key(int wait_ms)
{
    uint64_t end = term_now() + (uint64_t)(wait_ms < 0 ? 0 : wait_ms);
    for (;;) {
        int c, left = (int)((int64_t)(end - term_now()));
        if (g_nkq) {
            int k = g_kq[0];
            memmove(g_kq, g_kq + 1, (size_t)--g_nkq * sizeof g_kq[0]);
            return k;
        }
        c = rd(left > 0 ? left : 0);
        if (c < 0) return KEY_NONE;
        if (c & 0x1000) { int k = ext_key(c & 0xFF); if (k) return k; continue; }
        if (c == 27) { int k = escape_sequence(); if (k) return k; if (left <= 0 && !g_nkq) return KEY_NONE; continue; }
        if (c == 0 || c == 0xE0) {                     /* DOORWAY / PC scan code pair */
            int sc = rd(40);
            return sc < 0 ? KEY_NONE : ext_key(sc & 0xFF);
        }
        if (c == '\r') {                               /* swallow the NUL / LF of CR NUL, CR LF */
            int n2 = rd(0);
            if (n2 >= 0 && n2 != 0 && n2 != '\n') unrd(n2);
            return KEY_ENTER;
        }
        if (c == '\n') return KEY_NONE;                /* the LF of a CR LF Enter */
        if (c == 8 || c == 127) return KEY_BKSP;
        if (c < 32 || c > 126) return KEY_NONE;
        if (c >= 'a' && c <= 'z' && !g_keepcase) c -= 32;
        return c;
    }
}

int term_dir(int k)
{
    switch (k) {
        /* arrow keys only: letters and digits are menu hotkeys ([A]wards,
         * [D]aily, [1] Grand Prix...), so they must never move a selection */
        case KEY_UP: case KEY_DOWN: case KEY_LEFT: case KEY_RIGHT: return k;
    }
    return 0;
}

uint64_t term_now(void)
{
#ifdef _WIN32
    return (uint64_t)GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)(ts.tv_nsec / 1000000);
#endif
}

void term_sleep(int ms) { if (ms > 0) od_sleep((tODMilliSec)ms); }

/* od_carrier() is meaningless in local mode (it reports FALSE there). */
int term_online(void) { return od_control.baud == 0 || od_carrier(); }

/* Read and drop input until the terminal's audio channel reports going idle
 * (and briefly after), at most max_ms.  On exit: that report must reach the
 * door, not the BBS's menu, where it would arrive as typed keys. */
void term_drain(int max_ms, int want_audio)
{
    uint64_t start = term_now(), quiet_from = 0;
    int ev0 = g_caps.audio_events;
    out_send();
    while (term_now() - start < (uint64_t)max_ms && term_online()) {
        term_key(50);
        if (!want_audio || g_caps.audio_events != ev0) {
            if (!quiet_from) quiet_from = term_now();
            if (term_now() - quiet_from >= 250) break;
        }
    }
    g_npend = 0;
}

void term_init(void)
{
    out_str("\x1b[0m\x1b[?25l\x1b[2J\x1b[H");
    out_send();
    scr_clear(7);
    scr_invalidate();
}

void term_shutdown(void)
{
    term_mouse(MOUSE_OFF);
    term_hold_stop();
    out_str("\x1b[0m\x1b[2J\x1b[H\x1b[?25h");
    out_send();
    scr_invalidate();
}
