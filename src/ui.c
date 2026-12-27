/* ANetCHESS -- pages, footers, keys.  See ui.h. */
#include "ui.h"
#include "hot.h"
#include "prefs.h"
#include "snd.h"
#include <stdio.h>
#include <string.h>

static char s_foot[120];                                    /* the bottom line's text, while there is one */
static int s_foot_at;
void (*g_ui_hover)(void);
int g_ui_raw_click;
int (*g_ui_tick)(void);
void (*g_ui_beat)(void);

static void relight(void)
{
    int was = s_foot_at;
    if (!s_foot[0]) return;
    ui_footer(s_foot);
    if (was != s_foot_at) scr_flush();
}
static int sorted(int k)                                    /* what the mouse did, as a key */
{
    if (k == KEY_HOVER) { relight(); if (g_ui_hover) g_ui_hover(); return KEY_NONE; }
    if (k == KEY_CLICK && !(k = hot_at(g_mouse_x, g_mouse_y))) return g_ui_raw_click ? KEY_CLICK : KEY_NONE;
    return k;
}
int ui_poll(void) { snd_poll(); if (g_ui_beat) g_ui_beat(); return sorted(term_key(0)); }
int ui_key_typed(int ms)
{
    uint64_t end = term_now() + (uint64_t)ms;
    static uint64_t tick;
    while (term_online() && term_now() < end) {
        uint64_t left = end - term_now();
        int k;
        snd_poll(); snd_idle(); if (g_ui_beat) g_ui_beat();
        if (g_ui_tick && term_now() >= tick) { tick = term_now() + 1000; if (g_ui_tick()) return KEY_TICK; }
        if ((k = sorted(term_key_typed(left < 200 ? (int)left : 200))) != KEY_NONE) return k;
    }
    return KEY_NONE;
}
int ui_key(int ms) { int k = ui_key_typed(ms); return k >= 'a' && k <= 'z' ? k - 32 : k; }
void ui_mouse(void) { term_mouse(g_prefs.mouse ? MOUSE_HOVER : MOUSE_OFF); }
void ui_forget(void) { hot_clear(); s_foot[0] = 0; s_foot_at = 0; g_ui_hover = NULL; g_ui_tick = NULL; g_ui_raw_click = 0; ui_mouse(); }
void ui_page(const char *title) { scr_clear(ATTR(GRAY, BLACK)); ui_forget(); scr_box(1, 1, 80, 23, ATTR(BROWN, BLACK), title); }

/* white on blue when it's lit, its key yellow */
void ui_word(int x, int y, const char *t, int len, unsigned keys, int on)
{
    int i;
    for (i = 0; i < len; i++) {
        int key = i < 32 && keys >> i & 1;
        if (on && term_24bit()) scr_putc2(x + i, y, (unsigned char)t[i], key ? TC_RGB(255, 236, 120) : TC_RGB(255, 255, 255), TC_RGB(32, 48, 160));
        else scr_putc(x + i, y, (unsigned char)t[i], on ? ATTR(key ? YELLOW : WHITE, BLUE) : ATTR(key ? YELLOW : GRAY, BLACK));
    }
}
void ui_footer(const char *text)
{
    static const struct { const char *name; int key; } K[] = { { "Left", KEY_LEFT }, { "Right", KEY_RIGHT }, { "Up", KEY_UP }, { "Down", KEY_DOWN }, { "Enter", KEY_ENTER }, { "Esc", KEY_ESC } };
    int n = 0, x;
    const char *p;
    if (text != s_foot) snprintf(s_foot, sizeof s_foot, "%s", text);
    for (p = s_foot; *p; p++) n += *p != '~';
    scr_fill(1, 24, 80, 1, ' ', ATTR(GRAY, BLACK));
    s_foot_at = 0;
    for (p = s_foot, x = 41 - n / 2; *p; ) {
        char w[80];
        int len = 0, key = 0, naming = 0;
        unsigned keys = 0, i;
        while (*p == ' ') { p++; x++; }
        if (!*p) break;
        while (*p && len < 78 && strncmp(p, "   ", 3) && !(len && *p == '~')) {
            if (*p == '~') { naming = 1; p++; for (i = 0; i < sizeof K / sizeof K[0]; i++) if (!strncmp(p, K[i].name, strlen(K[i].name))) key = K[i].key; if (!key) key = (unsigned char)*p; continue; }
            if (*p == ' ' || *p == '/') naming = 0;
            if (naming) keys |= 1u << len;
            w[len++] = *p++;
        }
        if (key) { int on = g_mouse_y == 24 && g_mouse_x >= x && g_mouse_x < x + len && g_prefs.mouse && term_mouse_ok(); if (on) s_foot_at = x; hot_area(x, 24, len, 1, key); ui_word(x, 24, w, len, keys, on); }
        else { w[len] = 0; scr_put(x, 24, w, ATTR(DGRAY, BLACK)); }
        x += len;
    }
}
int ui_wrap(int x, int y, int w, int rows, const char *text, uint8_t attr)
{
    int r = 0;
    scr_fill(x, y, w, rows, ' ', attr);
    while (*text && r < rows) {
        int n = (int)strlen(text), i;
        if (n > w) { for (i = w; i > 0 && text[i] != ' '; i--) ; n = i ? i : w; }
        for (i = 0; i < n; i++) scr_putc(x + i, y + r, (unsigned char)text[i], attr);
        for (text += n; *text == ' '; text++) ;
        r++;
    }
    return r;
}
