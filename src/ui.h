/* ANetCHESS -- pages, the line of keys at the bottom, and waiting for a key or a click. */
#ifndef AC_UI_H
#define AC_UI_H
#include "term.h"
#define KEY_TICK 400                        /* g_ui_tick said so */
#define IDLE_MS (10 * 60 * 1000)
int  ui_key(int ms);                        /* upper-cased; a click on something is its key; KEY_NONE: time's up, or the caller is gone */
int  ui_key_typed(int ms);                  /* the same, letters as typed */
int  ui_poll(void);                         /* a key already waiting, else KEY_NONE; keeps the music going */
extern void (*g_ui_hover)(void);            /* told when the mouse moves (unset by ui_page) */
extern int (*g_ui_tick)(void);              /* asked once a second while waiting; 1: ui_key() returns KEY_TICK (unset by ui_page) */
extern void (*g_ui_beat)(void);             /* called often, all through the door */
extern int g_ui_raw_click;                  /* 1: a click on nothing comes back as KEY_CLICK */
void ui_mouse(void);                        /* on, as the player set it */
void ui_page(const char *title);            /* a clear framed screen, rows 1-23 */
void ui_forget(void);                       /* another kind of screen: no footer, nothing to click */
void ui_footer(const char *text);           /* "~Left/~Right level   ~Q back": what follows a ~ is a key; click it or press it */
void ui_word(int x, int y, const char *t, int len, unsigned keys, int on);     /* a word on a lightbar; keys: bits, which letters are yellow */
int  ui_wrap(int x, int y, int w, int rows, const char *text, uint8_t attr);   /* rows used; clears the rest */
#endif
