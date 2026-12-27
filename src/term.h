/* ANetCHESS -- terminal layer (shared with ANetRACE and RDQ3): an 80x24 cell
 * buffer that sends only what changed since the last frame, keyboard
 * input, terminal replies, and timing.
 * Screen output goes through od_disp_emu() so the local OpenDoors window
 * shows what the caller sees; control strings for the caller's terminal
 * alone (queries, modes) go through term_ctl(). */
#ifndef AC_TERM_H
#define AC_TERM_H

#include <stdint.h>
#include <stddef.h>

#define SCR_W 80
#define SCR_H 24

/* DOS color numbers (0-15). Attribute = fg | (bg << 4).  bg 8-15 shows only
 * when the terminal has bright backgrounds (term_set_ice); otherwise its
 * dark twin. */
enum { BLACK, BLUE, GREEN, CYAN, RED, MAGENTA, BROWN, GRAY,
       DGRAY, LBLUE, LGREEN, LCYAN, LRED, LMAGENTA, YELLOW, WHITE };
#define ATTR(fg, bg) ((uint8_t)((fg) | ((bg) << 4)))

/* More colors.  A Color is a DOS color (0-15), an xterm 256-color index
 * (16-254; 255 stays free for "transparent"), or, with bit 24 set, RGB.
 * Cells and pixels may always hold any of them: in 256-color output RGB
 * is shown as the nearest xterm color, and in 16-color output everything
 * as the nearest DOS color. */
typedef uint32_t Color;
#define XC(r, g, b) ((uint8_t)(16 + 36 * (r) + 6 * (g) + (b)))   /* r, g, b: 0-5 */
#define XGRAY(n)    ((uint8_t)(232 + (n)))                       /* n: 0 (near black) - 22 */
#define TC(r, g, b) ((Color)(0x1000000u | ((uint32_t)((r) & 255) << 16) | ((uint32_t)((g) & 255) << 8) | (uint32_t)((b) & 255)))
#define TC_IS(c)    (((c) & 0x1000000u) != 0)
#define TC_RGB(r, g, b) (0x1000000u | (unsigned)(r) << 16 | (unsigned)(g) << 8 | (unsigned)(b))
#define TC_R(c)     ((int)(((c) >> 16) & 255))
#define TC_G(c)     ((int)(((c) >> 8) & 255))
#define TC_B(c)     ((int)((c) & 255))

enum { DEPTH_16 = 16, DEPTH_256 = 256, DEPTH_24BIT = 24 };
void     term_set_depth(int depth);    /* DEPTH_*: what SGR the terminal gets */
int      term_depth(void);
int      term_256(void);               /* 256 colors or more */
int      term_24bit(void);
void     term_set_ice(int on);         /* bright backgrounds available */
int      scr_ice_ok(void);
void     term_set_sync(int on);        /* wrap frames in synchronized updates */
uint8_t  term_dos_of(uint8_t xc);      /* the nearest DOS color */
uint8_t  term_x256_of(Color c);        /* the nearest 0-255 color */
void     term_rgb_of(Color c, int rgb[3]);

/* Keys returned by term_key(). Printable keys come back upper-cased. */
enum { KEY_NONE = 0, KEY_UP = 256, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_ENTER, KEY_ESC, KEY_BKSP,
       KEY_CLICK, KEY_HOVER };      /* the mouse: at g_mouse_x, g_mouse_y */

/* What the caller's terminal said about itself (see caps.c). */
typedef struct {
    int answered;                      /* replied to Device Attributes at all */
    int cterm, rev_major, rev_minor;   /* SyncTERM (CTerm) and its revision */
    int ctda, ice_ok, pal, pixels, ext_pal;   /* CTerm feature list */
    int da2, da2_kind, da2_ver;        /* answered Secondary DA: a modern terminal */
    char ident[48];                    /* SyncTERM:VER, or XTVERSION */
    int cell_w, cell_h;                /* one character cell in pixels (CSI 16 t) */
    int jxl;                           /* SyncTERM decodes JPEG XL (Q;JXL): 1 yes */
    char cache[4096];                  /* the last SyncTERM:C;L listing (names, one per line) */
    int cache_replies;
    int midi;                          /* Q;midi: 1 this session can play MIDI */
    int sndfile;                       /* Q;libsndfile: 1 it can play sound files */
    int keys, pads;                    /* it can report key releases; gamepads */
    int acks;                          /* CSI 0 n replies so far (term_pace) */
    int audio_chan, audio_state, audio_events;   /* the last audio channel report, and a count */
} TermCaps;
extern TermCaps g_caps;

void     term_init(void);
void     term_shutdown(void);
void     term_ctl(const char *s);      /* to the caller's terminal only */

void     scr_clear(uint8_t attr);
void     scr_put(int x, int y, const char *s, uint8_t attr);      /* 1-based; CP437 bytes */
void     scr_putc(int x, int y, unsigned char c, uint8_t attr);
void     scr_putc2(int x, int y, unsigned char c, Color fg, Color bg);
void     scr_put2(int x, int y, const char *s, Color fg, Color bg);
void     scr_center(int y, const char *s, uint8_t attr);
void     scr_fill(int x, int y, int w, int h, unsigned char c, uint8_t attr);
void     scr_box(int x, int y, int w, int h, uint8_t attr, const char *title);
void     scr_printf(int x, int y, uint8_t attr, const char *fmt, ...);
uint8_t  scr_attr(int x, int y);     /* attribute currently in the back buffer (as DOS colors) */
void     scr_flush(void);
void     scr_invalidate(void);         /* next flush repaints everything */
void     scr_hole(int x, int y, int w, int h);   /* these cells show a picture: no text there until some is put */
void     scr_pre(const char *s);       /* pixel commands for the next flush, before its text (caller's terminal only) */

int      term_key(int wait_ms);        /* KEY_NONE on timeout */
int      term_key_typed(int wait_ms);  /* the same, letters not upper-cased */
int      term_dir(int k);              /* arrow keys -> KEY_UP.., anything else 0 */

/* Held keys: a terminal that reports key releases (SyncTERM 2.0), and any
 * gamepad on it.  While it's on, term_key() still returns each press once. */
enum { HOLD_UP, HOLD_DOWN, HOLD_LEFT, HOLD_RIGHT, HOLD_FIRE, HOLD_COUNT };
int      term_hold_start(void);        /* 1 = this terminal does it */
void     term_hold_stop(void);
int      term_held(int what);
int      term_down(int evdev);         /* one key, by its evdev number */
float    term_stick(void);             /* a gamepad's stick, left -1 .. 1 right */

/* The mouse, on terminals that name themselves (plain ANSI ones are sent
 * nothing).  Every left click comes back as KEY_CLICK; MOUSE_HOVER: each
 * character cell it moves to, as KEY_HOVER, too. */
enum { MOUSE_OFF, MOUSE_CLICKS, MOUSE_HOVER };
void     term_mouse(int mode);
int      term_mouse_ok(void);
extern int g_mouse_x, g_mouse_y, g_mouse_down;       /* character cells, 1-based */

/* Frame pacing: each frame ends with a question the terminal answers when it
 * has drawn that far; a slow line then gets fewer frames, not a growing lag. */
int      term_pace_ready(int frame_ms);   /* may another frame go out? */
void     term_pace_sent(void);
void     term_pace_reset(void);
uint64_t term_now(void);               /* milliseconds, monotonic */
void     term_sleep(int ms);
int      term_online(void);
void     term_drain(int max_ms, int want_audio);   /* on exit: swallow late terminal reports */

#endif
