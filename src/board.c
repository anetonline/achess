/* ANetCHESS -- the board on the screen.  See board.h.
 *
 * HD: image buffer 0 holds the empty board, buffer 1 the men and marks
 * (caps.c).  A square is mended by pasting its piece of buffer 0 back, then
 * whatever stands on it.  Else: squares of 7 x 5 half-block pixels. */
#include "board.h"
#include "caps.h"
#include "stage.h"
#include <stdio.h>
#include <string.h>
#define APC "\x1b_SyncTERM:"
#define ST  "\x1b\\"
#define TW 7
#define TH 5
#define LEFT 3                                              /* half blocks: the board's first column and row */
#define TOP 2

static int s_flip, s_hd;
static signed char s_man[64];                               /* 0: none; 1-12: HD_MEN + 1 */
static unsigned char s_mark[64], s_shown[64];               /* s_shown: it's on the screen as it is here */
static int s_moving = -1, s_mx, s_my;                       /* a man between squares (its square: s_moving), in board units or px */

static int view(int i) { return s_flip ? 63 - i : i; }      /* its own inverse */
static int light(int i) { return !(((i >> 3) + i) & 1); }

/* ---- HD ---- */
static int px(int u) { return u * g_hds->cw / 8; }
static int py(int u) { return u * g_hds->ch / 16; }
static void sprite(int id, int x, int y, int mask)
{
    const HdRect *r = &g_hds->rect[id];
    char b[220];
    if (mask) snprintf(b, sizeof b, APC "P;Paste;B=1;MBUF;SX=%d;SY=%d;SW=%d;SH=%d;MX=%d;MY=%d;DX=%d;DY=%d" ST, r->x, r->y, r->w, r->h, r->x, r->y, x, y);
    else snprintf(b, sizeof b, APC "P;Paste;B=1;SX=%d;SY=%d;SW=%d;SH=%d;DX=%d;DY=%d" ST, r->x, r->y, r->w, r->h, x, y);
    scr_pre(b);
}
static void hd_square(int i)
{
    int v = view(i), x = px(FRAME_UNITS + (v & 7) * SQ_UNITS), y = py(FRAME_UNITS + (v >> 3) * SQ_UNITS), m = s_mark[i], dark = !light(i);
    int w = px(FRAME_UNITS + ((v & 7) + 1) * SQ_UNITS) - x, h = py(FRAME_UNITS + ((v >> 3) + 1) * SQ_UNITS) - y;
    char b[160];
    snprintf(b, sizeof b, APC "P;Paste;B=0;SX=%d;SY=%d;SW=%d;SH=%d;DX=%d;DY=%d" ST, x, y, w, h, x, y); scr_pre(b);
    if (m & (MK_LAST | MK_PICK | MK_CHECK)) sprite((m & MK_CHECK ? HD_CHECK : m & MK_PICK ? HD_PICK : HD_LAST) + dark, x, y, 0);
    if (m & MK_TAKE) sprite(HD_TAKE, x, y, 1);
    if (s_man[i] && i != s_moving) sprite(HD_MEN + s_man[i] - 1, x, y, 1);
    if (m & MK_DOT) sprite(HD_DOT, x, y, 1);
    if (m & MK_HINT) sprite(HD_HINT, x, y, 1);
    if (m & MK_CURSOR) sprite(HD_CURSOR, x, y, 1);
}

/* ---- half blocks ---- */
typedef struct { Color rgb; unsigned char x256, dos; } Ink;
enum { I_LIGHT, I_DARK, I_LASTL, I_LASTD, I_PICKL, I_PICKD, I_CHECKL, I_CHECKD, I_WHITE, I_WSHADE, I_BLACK, I_BSHADE, I_DOT, I_TAKE, I_CURSOR, I_HINT };
static const Ink INK[] = {
    { TC_RGB(198, 154, 102), 179, CYAN }, { TC_RGB(116, 72, 44), 94, BLUE }, { TC_RGB(206, 192, 84), 185, BROWN }, { TC_RGB(150, 136, 40), 142, BROWN },
    { TC_RGB(130, 184, 110), 114, GREEN }, { TC_RGB(66, 130, 66), 65, GREEN }, { TC_RGB(226, 104, 80), 203, MAGENTA }, { TC_RGB(176, 52, 40), 124, MAGENTA },
    { TC_RGB(252, 247, 234), 231, WHITE }, { TC_RGB(214, 204, 182), 252, GRAY }, { TC_RGB(30, 25, 28), 233, BLACK }, { TC_RGB(62, 50, 50), 237, BLACK },
    { TC_RGB(70, 200, 90), 77, LGREEN }, { TC_RGB(255, 110, 70), 209, LRED }, { TC_RGB(255, 228, 90), 227, YELLOW }, { TC_RGB(90, 210, 255), 81, LCYAN } };
static unsigned char s_px[8 * TH][8 * TW];
static Color ink(int n) { return term_24bit() ? INK[n].rgb : term_256() ? INK[n].x256 : INK[n].dos; }
static void lo_man(int man, int x, int y)
{
    int i, j, k = (man - 1) % 6, black = man > 6;
    for (j = 0; j < TH; j++) for (i = 0; i < TW; i++) {
        char c = g_small[k][j][i];
        if (c != '.' && x + i >= 0 && x + i < 8 * TW && y + j >= 0 && y + j < 8 * TH) s_px[y + j][x + i] = (unsigned char)((black ? I_BLACK : I_WHITE) + (c == '+'));
    }
}
static void lo_board(void)
{
    int v, x, y;
    for (v = 0; v < 64; v++) {
        int i = view(v), m = s_mark[i], X = (v & 7) * TW, Y = (v >> 3) * TH, c = (m & MK_CHECK ? I_CHECKL : m & MK_PICK ? I_PICKL : m & MK_LAST ? I_LASTL : I_LIGHT) + !light(i);
        for (y = 0; y < TH; y++) for (x = 0; x < TW; x++) s_px[Y + y][X + x] = (unsigned char)c;
        if (s_man[i] && i != s_moving) lo_man(s_man[i], X, Y);
        if (m & MK_DOT) { s_px[Y + 2][X + 3] = I_DOT; s_px[Y + 2][X + 2] = I_DOT; s_px[Y + 2][X + 4] = I_DOT; }
        if (m & (MK_TAKE | MK_HINT | MK_CURSOR)) {
            unsigned char e = m & MK_CURSOR ? I_CURSOR : m & MK_HINT ? I_HINT : I_TAKE;
            for (x = 0; x < TW; x += TW - 1) for (y = 0; y < TH; y++) if (y != 2) s_px[Y + y][X + x] = e;
            s_px[Y][X + 1] = s_px[Y][X + TW - 2] = s_px[Y + TH - 1][X + 1] = s_px[Y + TH - 1][X + TW - 2] = e;
        }
    }
    if (s_moving >= 0) lo_man(s_man[s_moving], s_mx, s_my);
    for (y = 0; y < 4 * TH; y++) for (x = 0; x < 8 * TW; x++) {
        Color t = ink(s_px[y * 2][x]), b = ink(s_px[y * 2 + 1][x]);
        if (b >= 8 && b < 16 && t < 8) scr_putc2(LEFT + x, TOP + y, 0xDC, b, t);      /* 16 colors: a bright one has to be the text color */
        else scr_putc2(LEFT + x, TOP + y, 0xDF, t, b);
    }
    for (v = 0; v < 64; v++) {                              /* so small, they need their letter (not the pawns) */
        int i = view(v), man = s_man[i];
        if (man && (man - 1) % 6 && i != s_moving && s_moving < 0) scr_putc2(LEFT + (v & 7) * TW + 3, TOP + ((v >> 3) * TH + 3) / 2, (unsigned char)" NBRQK"[(man - 1) % 6], ink(man > 6 ? I_WSHADE : I_BLACK), ink(man > 6 ? I_BLACK : I_WSHADE));
    }
}

/* ---- both ---- */
void board_open(int flip)
{
    int i;
    s_flip = !!flip; s_moving = -1;
    memset(s_man, 0, sizeof s_man); memset(s_mark, 0, sizeof s_mark); memset(s_shown, 0, sizeof s_shown);
    s_hd = caps_hd_on() && caps_picture_ready(PIC_BOARD + s_flip);
    if (s_hd) { memset(s_shown, 1, sizeof s_shown); st_still(PIC_BOARD + s_flip, 23); return; }
    scr_clear(ATTR(GRAY, BLACK));
    for (i = 0; i < 8; i++) {
        scr_putc(LEFT + i * TW + 3, TOP + 4 * TH, (unsigned char)(s_flip ? 'h' - i : 'a' + i), ATTR(BROWN, BLACK));
        scr_putc(1, TOP + (i * TH + 2) / 2, (unsigned char)(s_flip ? '1' + i : '8' - i), ATTR(BROWN, BLACK));
    }
}
int board_side_x(void) { return s_hd ? 48 : 61; }
int board_side_w(void) { return s_hd ? 32 : 20; }
void board_set(const ChessGame *g, const unsigned char marks[64])
{
    static const char T[] = "pnbrqk";
    int i;
    s_moving = -1;
    for (i = 0; i < 64; i++) {
        ChessPiece p = g->board[SQ88(i)];
        int man = p.type ? (int)(strchr(T, p.type) - T) + 1 + (p.color == CHESS_BLACK ? 6 : 0) : 0;
        if (man != s_man[i] || marks[i] != s_mark[i]) { s_man[i] = (signed char)man; s_mark[i] = marks[i]; s_shown[i] = 0; }
        if (s_hd && !s_shown[i]) { hd_square(i); s_shown[i] = 1; }
    }
    if (!s_hd) lo_board();
}
static void mend(int x, int y)                              /* HD: every square the moving man was over */
{
    int c, r;
    for (r = y / SQ_UNITS; r <= (y + SQ_UNITS - 1) / SQ_UNITS && r < 8; r++) for (c = x / SQ_UNITS; c <= (x + SQ_UNITS - 1) / SQ_UNITS && c < 8; c++) s_shown[view(r * 8 + c)] = 0;
}
void board_slide(int from, int to)
{
    int a = view(from), b = view(to), n = 8, f, i, u = s_hd ? SQ_UNITS : 1, w = s_hd ? SQ_UNITS : TW, h = s_hd ? SQ_UNITS : TH;
    if (!s_man[from] || (!g_caps.cterm && !g_caps.da2)) return;      /* a plain ANSI caller may be on a slow line */
    (void)u;
    s_moving = from; s_shown[from] = 0;
    for (f = 1; f <= n && term_online(); f++) {
        uint64_t next = term_now() + 32;
        int t = f * f * (3 * n - 2 * f), all = n * n * n;       /* off slowly, and in again */
        s_mx = ((a & 7) * (all - t) + (b & 7) * t) * w / all; s_my = ((a >> 3) * (all - t) + (b >> 3) * t) * h / all;
        if (s_hd) {
            for (i = 0; i < 64; i++) if (!s_shown[i]) { hd_square(i); s_shown[i] = 1; }
            sprite(HD_MEN + s_man[from] - 1, px(FRAME_UNITS + s_mx), py(FRAME_UNITS + s_my), 1);
            mend(s_mx, s_my);
        } else lo_board();
        scr_flush();
        if (term_now() < next) term_sleep((int)(next - term_now()));
    }
    s_man[from] = 0; s_shown[from] = 0; s_shown[to] = 0; s_moving = -1;
}
int board_at(int col, int row)
{
    int x, y;
    if (s_hd) {
        x = (col - 1) * 8 + 4 - FRAME_UNITS; y = (row - 1) * 16 + 8 - FRAME_UNITS;
        if (x < 0 || y < 0 || x >= 8 * SQ_UNITS || y >= 8 * SQ_UNITS) return -1;
        return view(y / SQ_UNITS * 8 + x / SQ_UNITS);
    }
    x = col - LEFT; y = (row - TOP) * 2;
    if (x < 0 || y < 0 || x >= 8 * TW || y >= 8 * TH) return -1;
    return view(y / TH * 8 + x / TW);
}
