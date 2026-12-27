/* ANetCHESS -- a picture at the top of the screen.  See stage.h. */
#include "stage.h"
#include "caps.h"
#include <stdio.h>
#define APC "\x1b_SyncTERM:"
#define ST  "\x1b\\"
#define PW 80
/* The nearest of 256 colors, but keeping the hue: plain nearest turns every
 * dark brown and green gray. */
Color st_shade(Color c)
{
    static short memo[4096];                 /* by 4 bits of each; 0: not worked out yet */
    static const unsigned char L[6] = { 0, 95, 135, 175, 215, 255 };
    int r = TC_R(c), g = TC_G(c), b = TC_B(c), k = (r >> 4) << 8 | (g >> 4) << 4 | b >> 4, i, best = 16;
    long least = 1L << 30;
    if (term_24bit()) return c;
    for (i = 0; i < TWINS; i++) if (g_twin[i].rgb == c) return term_256() ? g_twin[i].x256 : g_twin[i].dos;
    if (memo[k]) return (Color)memo[k];
    r = (r & 0xF0) + 8; g = (g & 0xF0) + 8; b = (b & 0xF0) + 8;
    for (i = 16; i < 256; i++) {
        int R = i < 232 ? L[(i - 16) / 36] : 8 + (i - 232) * 10, G = i < 232 ? L[(i - 16) / 6 % 6] : R, B = i < 232 ? L[(i - 16) % 6] : R;
        int y = (r * 3 + g * 6 + b) / 10 - (R * 3 + G * 6 + B) / 10, u = (r - g) - (R - G), v = (g - b) - (G - B);
        long d = 2L * y * y + 2L * u * u + 2L * v * v;
        if (r - g > 14 && g - b > 14 && (R <= G || G <= B)) d += 40L * (r - b) * (r - b) / 4;
        if (d < least && i != 255) { least = d; best = i; }
    }
    memo[k] = (short)best;
    return (Color)best;
}
static char s_back[100];
void st_again(void) { if (caps_hd_on()) scr_pre(s_back); }
void st_still(int picture, int rows)
{
    const LoArt *a = &g_lo_picture[picture];
    const unsigned *px;
    int x, y;
    int hd = caps_hd_on() && caps_picture_ready(picture);
    scr_clear(ATTR(GRAY, BLACK)); scr_invalidate();
    if (hd) {
        char b[80];
        int w = g_hd_picture[g_hds - g_hd_sheets][picture].w, h = rows * g_hds->ch;
        scr_hole(1, 1, (w + g_hds->cw - 1) / g_hds->cw, rows); caps_draw_picture(picture, 1, rows);
        snprintf(s_back, sizeof s_back, APC "P;Paste;B=0;SX=0;SY=0;SW=%d;SH=%d;DX=0;DY=0" ST, w, h);
        snprintf(b, sizeof b, APC "P;Copy;B=0;X=0;Y=0;W=%d;H=%d" ST, w, h); scr_pre(b);
        return;
    }
    px = term_24bit() ? a->px : a->flat;
    for (y = 0; y < rows && y * 2 + 1 < a->h; y++) for (x = 0; x < PW; x++) scr_putc2(x + 1, y + 1, 0xDF, st_shade(px[y * 2 * PW + x]), st_shade(px[(y * 2 + 1) * PW + x]));
}
