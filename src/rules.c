/* ANetCHESS -- when a game is over, and how moves are written.  See rules.h. */
#include "rules.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* Neither side can ever be mated: bare kings, one minor piece, or bishops all on one color. */
static int bare(const ChessGame *g)
{
    int i, knights = 0, light = 0, dark = 0;
    for (i = 0; i < 128; i++) {
        if (i & 0x88) { i += 7; continue; }
        switch (g->board[i].type) {
        case 0: case CHESS_KING: break;
        case CHESS_KNIGHT: knights++; break;
        case CHESS_BISHOP: if (((i >> 4) + (i & 7)) & 1) dark++; else light++; break;
        default: return 0;
        }
    }
    return knights ? knights + light + dark == 1 : !light || !dark;
}
int game_over(ChessGame *g)
{
    ChessMove m[CHESS_MAX_MOVES];
    int i, same = 1;
    if (!chess_generate_moves(g, m, CHESS_MAX_MOVES, NULL, 1)) return chess_in_check(g) ? OVER_MATE : OVER_STALEMATE;
    if (bare(g)) return OVER_BARE;
    for (i = g->history_len - 2; i >= 0 && i >= g->history_len - g->half_moves; i -= 2) if (g->history[i].hash == g->hash && ++same == 3) return OVER_REPEATED;
    if (g->half_moves >= 100) return OVER_FIFTY;
    return g->history_len >= CHESS_MAX_HISTORY - 200 ? OVER_LONG : OVER_NO;      /* room for the computer to look ahead */
}
const char *over_words(int why)
{
    static const char *const W[] = { "", "checkmate", "stalemate", "not enough pieces left", "same position three times", "50 moves without progress", "a very long game" };
    return why >= 0 && why <= OVER_LONG ? W[why] : "";
}

void move_uci(const ChessMove *m, char out[6])
{
    chess_algebraic_from_square(m->from, out);
    chess_algebraic_from_square(m->to, out + 2);
    out[4] = m->promotion; out[5] = 0;
}
void move_san(ChessGame *g, const ChessMove *m, char *out, size_t n)
{
    char b[16], *p = b, sq[3];
    ChessMove l[CHESS_MAX_MOVES];
    int i, k;
    if (m->flags & CHESS_KSIDE_CASTLE) p += sprintf(p, "O-O");
    else if (m->flags & CHESS_QSIDE_CASTLE) p += sprintf(p, "O-O-O");
    else {
        int takes = m->flags & (CHESS_CAPTURE | CHESS_EP_CAPTURE), twin = 0, file = 0, rank = 0;
        chess_algebraic_from_square(m->from, sq);
        if (m->piece == CHESS_PAWN) { if (takes) *p++ = sq[0]; }
        else {
            *p++ = (char)(m->piece - 32);
            k = chess_generate_moves(g, l, CHESS_MAX_MOVES, NULL, 1);
            for (i = 0; i < k; i++) if (l[i].to == m->to && l[i].piece == m->piece && l[i].from != m->from) { twin = 1; file |= (l[i].from & 7) == (m->from & 7); rank |= l[i].from >> 4 == m->from >> 4; }
            if (twin && (!file || rank)) *p++ = sq[0];
            if (file) *p++ = sq[1];
        }
        if (takes) *p++ = 'x';
        chess_algebraic_from_square(m->to, sq); *p++ = sq[0]; *p++ = sq[1];
        if (m->promotion) { *p++ = '='; *p++ = (char)(m->promotion - 32); }
    }
    chess_make_move(g, m);
    if (chess_in_check(g)) *p++ = chess_generate_moves(g, l, CHESS_MAX_MOVES, NULL, 1) ? '+' : '#';
    chess_undo_move(g, NULL);
    *p = 0;
    snprintf(out, n, "%s", b);
}

int move_play(ChessGame *g, const char *uci)
{
    ChessMove l[CHESS_MAX_MOVES];
    int i, n = chess_generate_moves(g, l, CHESS_MAX_MOVES, NULL, 1);
    for (i = 0; i < n; i++) { char u[6]; move_uci(&l[i], u); if (!strcmp(u, uci)) { chess_make_move(g, &l[i]); return 1; } }
    return 0;
}

/* like strcmp, for SAN: O and 0 in castling, no case where fold */
static int same_text(const char *a, const char *b, int fold)
{
    for (; *a && *b; a++, b++) if (*a != *b && !(fold && tolower((unsigned char)*a) == tolower((unsigned char)*b))) return 0;
    return !*a && !*b;
}
int move_read(ChessGame *g, const char *text, ChessMove *m)
{
    ChessMove l[CHESS_MAX_MOVES];
    char t[12], low[12];
    int i, n = 0, k = chess_generate_moves(g, l, CHESS_MAX_MOVES, NULL, 1), fold, hits;
    for (; *text; text++) {                          /* what doesn't matter goes */
        char c = *text == '0' ? 'O' : *text;
        if (strchr(" -=+#x:.X!?\t", c)) continue;
        if (n >= 10) return 0;
        t[n++] = c;
    }
    t[n] = 0;
    for (i = 0; i <= n; i++) low[i] = (char)tolower((unsigned char)t[i]);
    if (n == 4 || n == 5) for (i = 0; i < k; i++) {
        char u[6];
        move_uci(&l[i], u);
        if (!strcmp(u, low)) { *m = l[i]; return 1; }
        if (n == 4 && l[i].promotion == CHESS_QUEEN && !strncmp(u, low, 4)) { *m = l[i]; return -1; }
    }
    if (n < 2) return 0;
    /* SAN: as written first; then without regard to case (bxc3 is a pawn's before a bishop's) */
    for (fold = 0; fold < 2; fold++) {
        int pass;
        for (pass = 0; pass < (fold ? 2 : 1); pass++) for (hits = i = 0; i < k; i++) {
            char s[16], a[16], alt[16], sq[3];
            int j, q = 0, hit;
            if (fold && !pass && l[i].piece != CHESS_PAWN) continue;
            move_san(g, &l[i], s, sizeof s);
            for (j = 0; s[j]; j++) if (!strchr("-=+#x", s[j])) a[q++] = s[j];
            a[q] = 0;
            hit = same_text(a, t, fold);
            if (!hit && l[i].piece != CHESS_PAWN && !(l[i].flags & (CHESS_KSIDE_CASTLE | CHESS_QSIDE_CASTLE))) {     /* more than it needs, like Ngf3, is fine */
                char to[3], p = (char)(l[i].piece - 32);
                chess_algebraic_from_square(l[i].from, sq); chess_algebraic_from_square(l[i].to, to);
                snprintf(alt, sizeof alt, "%c%c%s", p, sq[0], to); hit = same_text(alt, t, fold);
                if (!hit) { snprintf(alt, sizeof alt, "%c%c%s", p, sq[1], to); hit = same_text(alt, t, fold); }
                if (!hit) { snprintf(alt, sizeof alt, "%c%s%s", p, sq, to); hit = same_text(alt, t, fold); }
                if (!hit) { snprintf(alt, sizeof alt, "%c%s", p, to); hit = same_text(alt, t, fold); }          /* less: then two of them hit */
            }
            if (hit) { *m = l[i]; hits++; }
            else if (l[i].promotion == CHESS_QUEEN) { a[q - 1] = 0; if (same_text(a, t, fold)) { *m = l[i]; return -1; } }
        }
        if (hits) return hits == 1 ? 1 : -2;
    }
    return 0;
}
