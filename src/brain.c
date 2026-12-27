/* ANetCHESS -- the computer player: alpha-beta with iterative deepening, a
 * table of positions seen, null moves, reductions and a capture search at the
 * end of every line.  The weaker levels see less, misjudge a little, and now
 * and then don't look.  See brain.h. */
#if !defined(_WIN32) && !defined(__FreeBSD__) && !defined(__APPLE__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "brain.h"
#include "openings.h"
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
static long long now_ms(void) { return (long long)GetTickCount64(); }
#else
#include <time.h>
static long long now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000LL + t.tv_nsec / 1000000; }
#endif
#define INF 32000
#define MAX_PLY 60
#define WHITE_(p) ((p).color == CHESS_WHITE)
#define OTHER(c) ((c) == CHESS_WHITE ? CHESS_BLACK : CHESS_WHITE)

/* depth: how far; nodes: how long; noise: how far off a move's worth may seem
 * (1/100 pawn); slip: percent of moves picked without looking; quiet: follow
 * captures to the end; book: half moves from OPENINGS */
static const struct { int depth, noise, slip, quiet, book; long nodes; } LEVEL[BRAIN_LEVELS] = {
    { 1, 150, 25, 0,  2, 20000 },
    { 1, 190, 22, 1,  4, 50000 },
    { 1, 100, 10, 1,  8, 150000 },
    { 2,  60,  3, 1, 12, 400000 },
    { 4,  30,  0, 1, 16, 900000 },
    { MAX_PLY - 10, 0, 0, 1, 20, 60000000 },
};

/* ------------------------------------------------------------------ */
/*  What a position is worth                                           */
/* ------------------------------------------------------------------ */
static int kind(char t) { switch (t) { case CHESS_PAWN: return 0; case CHESS_KNIGHT: return 1; case CHESS_BISHOP: return 2; case CHESS_ROOK: return 3; case CHESS_QUEEN: return 4; default: return 5; } }
static const int WORTH[6] = { 100, 320, 335, 500, 960, 0 };
static signed char s_mid[6][64], s_end[6][64];       /* by row from the far side, then file */
static int s_ready;
static void tables(void)
{
    int k, r, f;
    if (s_ready) return;
    for (r = 0; r < 8; r++) for (f = 0; f < 8; f++) {
        int up = 7 - r, cf = f < 4 ? f : 7 - f, cr = r < 4 ? r : 7 - r, mid = cf + cr, i = r * 8 + f;     /* up: rows from home; mid: 0 corner .. 6 center */
        int adv = up - 1;                                       /* a pawn's steps */
        s_mid[0][i] = (signed char)(up == 0 || up == 7 ? 0 : (cf == 3 ? (up == 1 ? -18 : up == 2 ? 2 : up == 3 ? 24 : 30) : cf == 2 ? (up == 3 ? 10 : 2 * adv) : (f == 6 || f == 1) && up == 2 ? 4 : cf == 0 ? -4 + adv * 2 : adv * 2) + (up == 6 ? 45 : up == 5 ? 18 : 0) - (f > 4 && up == 3 ? 8 : 0));
        s_end[0][i] = (signed char)(up == 0 || up == 7 ? 0 : adv * adv * 4);
        s_mid[1][i] = (signed char)(-34 + mid * 10 - (up == 0 ? 12 : 0) + (up >= 4 && up <= 5 && cf >= 2 ? 8 : 0));
        s_end[1][i] = (signed char)(-30 + mid * 8);
        s_mid[2][i] = (signed char)(-12 + mid * 4 - (up == 0 ? 10 : 0) + ((f == 1 || f == 6) && up == 1 ? 12 : 0));
        s_end[2][i] = (signed char)(-10 + mid * 3);
        s_mid[3][i] = (signed char)((up == 6 ? 16 : 0) + (up == 0 ? (cf == 3 ? 10 : cf == 2 ? 6 : 0) : 0) - (cf == 0 && up && up != 6 ? 4 : 0));
        s_end[3][i] = (signed char)(up == 6 ? 12 : up > 3 ? 4 : 0);
        s_mid[4][i] = (signed char)(-6 + mid * 2 - (up > 2 && up < 6 ? 5 : 0));
        s_end[4][i] = (signed char)(-20 + mid * 7);
        s_mid[5][i] = (signed char)(up == 0 ? (f == 6 || f == 1 ? 34 : f == 2 || f == 7 || f == 0 ? 18 : f == 4 ? 2 : -8) : up == 1 ? -18 - cf * 4 : -40 - 4 * mid);
        s_end[5][i] = (signed char)(-42 + mid * 13);
    }
    for (k = 0; k < 1; k++) s_ready = 1;
}
static const int KN[8] = { -18, -33, -31, -14, 18, 33, 31, 14 }, DI[8] = { -17, -15, 17, 15, -16, 1, 16, -1 };

int brain_eval(const ChessGame *g)
{
    int i, c, mid = 0, end = 0, phase = 0, v, mat[2] = { 0, 0 }, bishops[2] = { 0, 0 };
    signed char most[2][10], least[2][10];           /* each file's pawns: the furthest and the last, by steps; -1 none */
    unsigned char many[2][10];
    tables();
    memset(most, -1, sizeof most); memset(least, -1, sizeof least); memset(many, 0, sizeof many);
    for (i = 0; i < 120; i++) {
        ChessPiece p;
        if (i & 0x88) { i += 7; continue; }
        p = g->board[i];
        if (p.type == CHESS_PAWN) {
            int up = WHITE_(p) ? 7 - (i >> 4) : i >> 4, f = (i & 7) + 1;
            c = !WHITE_(p); many[c][f]++;
            if (up > most[c][f]) most[c][f] = (signed char)up;
            if (least[c][f] < 0 || up < least[c][f]) least[c][f] = (signed char)up;
        }
    }
    for (i = 0; i < 120; i++) {
        ChessPiece p;
        int k, up, f, m, e, j, s, n;
        if (i & 0x88) { i += 7; continue; }
        p = g->board[i];
        if (!p.type) continue;
        c = !WHITE_(p); k = kind(p.type); f = i & 7; up = c ? i >> 4 : 7 - (i >> 4);
        m = s_mid[k][(7 - up) * 8 + f]; e = s_end[k][(7 - up) * 8 + f];
        mat[c] += WORTH[k]; m += WORTH[k]; e += k == 0 ? 118 : WORTH[k]; f++;
        switch (k) {
        case 0: {
            int foe = !c, passed = 1;
            for (j = f - 1; j <= f + 1; j++) if (most[foe][j] >= 0 && 7 - least[foe][j] > up) passed = 0;      /* a black pawn's steps, seen from the other side */
            if (passed && most[c][f] == up) { static const int P[8] = { 0, 5, 10, 22, 45, 85, 140, 0 }; m += P[up] / 2; e += P[up]; }
            if (!many[c][f - 1] && !many[c][f + 1]) { m -= 12; e -= 14; }
            if (many[c][f] > 1 && most[c][f] == up) { m -= 10; e -= 20; }
            break; }
        case 1:
            for (n = j = 0; j < 8; j++) { s = i + KN[j]; if (!(s & 0x88) && !(g->board[s].type && g->board[s].color == p.color)) n++; }
            m += 4 * (n - 4); e += 4 * (n - 4); phase += 1; break;
        case 2: case 3: case 4:
            for (n = 0, j = k == 3 ? 4 : 0; j < (k == 2 ? 4 : 8); j++) for (s = i + DI[j]; !(s & 0x88); s += DI[j]) { if (!(g->board[s].type && g->board[s].color == p.color)) n++; if (g->board[s].type) break; }
            if (k == 2) { m += 4 * (n - 6); e += 4 * (n - 6); bishops[c]++; phase += 1; }
            else if (k == 3) { m += 2 * (n - 7); e += 4 * (n - 7); phase += 2; if (!many[c][f]) { m += many[!c][f] ? 10 : 22; e += 8; } }
            else { m += n - 13; e += 2 * (n - 13); phase += 4; }
            break;
        default: {
            int shield = 0;
            for (j = f - 1; j <= f + 1; j++) if (j >= 1 && j <= 8) shield += least[c][j] < 0 ? -16 : least[c][j] == 1 ? 10 : least[c][j] == 2 ? 6 : -4;
            if (up <= 1) m += shield;
            break; }
        }
        if (c) { mid -= m; end -= e; } else { mid += m; end += e; }
    }
    if (bishops[0] > 1) { mid += 28; end += 45; }
    if (bishops[1] > 1) { mid -= 28; end -= 45; }
    if (phase > 24) phase = 24;
    v = (mid * phase + end * (24 - phase)) / 24;
    /* won endings: the lone king to the edge, ours close to it */
    c = mat[0] > mat[1] ? 0 : 1;
    if (mat[!c] == 0 && mat[c] >= 500) {
        int k = g->kings[!c], o = g->kings[c], r = k >> 4, f = k & 7, d = abs((k >> 4) - (o >> 4)) + abs((k & 7) - (o & 7)), w = 12 * ((r < 4 ? 3 - r : r - 4) + (f < 4 ? 3 - f : f - 4)) + 6 * (14 - d) + 200;
        v += c ? -w : w;
    }
    /* no pawns and hardly ahead: that isn't won */
    if (abs(v) < 400 && abs(mat[0] - mat[1]) < 400) { int a = 1, f; c = mat[0] >= mat[1] ? 0 : 1; for (f = 1; f < 9; f++) if (many[c][f]) a = 0; if (a) v /= 4; }
    v = g->turn == CHESS_WHITE ? v : -v;
    return v + 8;
}

/* ------------------------------------------------------------------ */
/*  Looking ahead                                                      */
/* ------------------------------------------------------------------ */
typedef struct { uint64_t key; short score; signed char depth; unsigned char from, to, promo, type; } Seen;
enum { S_NONE, S_EXACT, S_LEAST, S_MOST };
#define SEEN_BITS 17
static Seen *s_seen;
static ChessGame s_g;                                /* the game with just the moves a repetition could go back to */
static unsigned short s_killer[MAX_PLY + 4][2];
static int s_hist[2][128][128];
static long s_nodes, s_limit;
static long long s_until;
static int s_stop, s_quiet, (*s_poll)(void);
#define CODE(m) ((unsigned short)((m)->from << 8 | (m)->to))

static void look_up(void)                            /* now and then: is the time up? */
{
    if (s_nodes >= s_limit) { s_stop = 1; return; }
    if ((s_nodes & 1023) == 0 && (now_ms() >= s_until || ((s_nodes & 8191) == 0 && s_poll && s_poll()))) s_stop = 1;
}
static void order(const ChessMove *m, int n, int *w, const Seen *t, int ply)
{
    int i;
    for (i = 0; i < n; i++) {
        if (t && t->from == m[i].from && t->to == m[i].to && t->promo == (unsigned char)m[i].promotion) w[i] = 1 << 30;
        else if (m[i].captured) w[i] = (1 << 26) + WORTH[kind(m[i].captured)] * 16 - WORTH[kind(m[i].piece)] + (m[i].promotion == CHESS_QUEEN ? 9000 : 0);
        else if (m[i].promotion == CHESS_QUEEN) w[i] = 1 << 26;
        else if (m[i].promotion) w[i] = -1;
        else if (CODE(&m[i]) == s_killer[ply][0]) w[i] = 1 << 25;
        else if (CODE(&m[i]) == s_killer[ply][1]) w[i] = (1 << 25) - 1;
        else w[i] = s_hist[m[i].color == CHESS_BLACK][m[i].from][m[i].to];
    }
}
static void next(ChessMove *m, int *w, int i, int n)
{
    int j, b = i, tw;
    ChessMove t;
    for (j = i + 1; j < n; j++) if (w[j] > w[b]) b = j;
    if (b != i) { t = m[i]; m[i] = m[b]; m[b] = t; tw = w[i]; w[i] = w[b]; w[b] = tw; }
}
static int captures(ChessGame *g, int alpha, int beta, int ply)
{
    ChessMove m[CHESS_MAX_MOVES];
    int w[CHESS_MAX_MOVES], i, n, k, v, best, check;
    char us = g->turn;
    s_nodes++; look_up();
    if (s_stop) return 0;
    check = ply < 40 && chess_in_check(g);
    best = check ? -BRAIN_MATE + ply : brain_eval(g);
    if (!check) { if (best >= beta || ply >= MAX_PLY) return best; if (best > alpha) alpha = best; }
    n = chess_generate_moves(g, m, CHESS_MAX_MOVES, NULL, 0);
    if (!check) { for (i = k = 0; i < n; i++) if (m[i].captured ? !m[i].promotion || m[i].promotion == CHESS_QUEEN : m[i].promotion == CHESS_QUEEN) m[k++] = m[i]; n = k; }
    order(m, n, w, NULL, ply < MAX_PLY ? ply : MAX_PLY);
    for (i = 0; i < n; i++) {
        next(m, w, i, n);
        if (!check && !m[i].promotion) {
            if (best + WORTH[kind(m[i].captured)] + 180 < alpha) continue;                                  /* can't help */
            if (WORTH[kind(m[i].piece)] > WORTH[kind(m[i].captured)] + 60 && chess_attacked(g, OTHER(us), m[i].to)) {          /* loses more than it takes, if a pawn guards it */
                int d = us == CHESS_WHITE ? -16 : 16, a = m[i].to + d - 1, b = m[i].to + d + 1;
                if ((!(a & 0x88) && g->board[a].type == CHESS_PAWN && g->board[a].color != us) || (!(b & 0x88) && g->board[b].type == CHESS_PAWN && g->board[b].color != us)) continue;
            }
        }
        chess_make_move(g, &m[i]);
        if (chess_king_attacked(g, us)) { chess_undo_move(g, NULL); continue; }
        v = -captures(g, -beta, -alpha, ply + 1);
        chess_undo_move(g, NULL);
        if (s_stop) return 0;
        if (v > best) { best = v; if (v > alpha) alpha = v; if (v >= beta) break; }
    }
    return best;
}
static int again(const ChessGame *g)                 /* been here before: as good as a draw */
{
    int i;
    for (i = g->history_len - 2; i >= 0 && i >= g->history_len - g->half_moves; i -= 2) if (g->history[i].hash == g->hash) return 1;
    return 0;
}
static int search(ChessGame *g, int depth, int alpha, int beta, int ply, int null_ok)
{
    ChessMove m[CHESS_MAX_MOVES];
    int w[CHESS_MAX_MOVES], i, n, v, best = -INF, check, played = 0, first = alpha, bi = -1;
    char us = g->turn;
    Seen *t = &s_seen[g->hash & ((1u << SEEN_BITS) - 1)];
    if (g->half_moves >= 100 || again(g)) return 0;
    check = chess_in_check(g);
    if (check) depth++;
    if (depth <= 0) return s_quiet ? captures(g, alpha, beta, ply) : (s_nodes++, brain_eval(g));
    s_nodes++; look_up();
    if (s_stop) return 0;
    if (ply >= MAX_PLY) return brain_eval(g);
    if (alpha < -BRAIN_MATE + ply) alpha = -BRAIN_MATE + ply;
    if (beta > BRAIN_MATE - ply - 1) beta = BRAIN_MATE - ply - 1;
    if (alpha >= beta) return alpha;
    if (t->key != g->hash || !t->type) t = NULL;
    else if (t->depth >= depth && beta - alpha == 1) {
        v = t->score; if (v > BRAIN_MATE - 200) v -= ply; else if (v < -BRAIN_MATE + 200) v += ply;
        if (t->type == S_EXACT || (t->type == S_LEAST && v >= beta) || (t->type == S_MOST && v <= alpha)) return v;
    }
    /* so good that even passing wins?  Not with only pawns: there, passing can be the best there is */
    if (null_ok && !check && depth >= 3 && beta - alpha == 1 && abs(beta) < BRAIN_MATE - 200 && brain_eval(g) >= beta) {
        int big = 0;
        for (i = 0; i < 120; i++) { if (i & 0x88) { i += 7; continue; } if (g->board[i].type && g->board[i].color == us && g->board[i].type != CHESS_PAWN && g->board[i].type != CHESS_KING) { big = 1; break; } }
        if (big) {
            int ep = g->ep_square;
            uint64_t h = g->hash;
            g->turn = OTHER(us); g->ep_square = CHESS_EMPTY_SQ; g->hash = h ^ 0x5DEECE66D1234567ULL;       /* never mistaken for a real position */
            v = -search(g, depth - 1 - (depth > 6 ? 3 : 2), -beta, -beta + 1, ply + 1, 0);
            g->turn = us; g->ep_square = ep; g->hash = h;
            if (s_stop) return 0;
            if (v >= beta) return abs(v) > BRAIN_MATE - 200 ? beta : v;
        }
    }
    n = chess_generate_moves(g, m, CHESS_MAX_MOVES, NULL, 0);
    order(m, n, w, t, ply);
    for (i = 0; i < n; i++) {
        int quiet, d = depth - 1;
        next(m, w, i, n);
        quiet = !m[i].captured && !m[i].promotion;
        chess_make_move(g, &m[i]);
        if (chess_king_attacked(g, us)) { chess_undo_move(g, NULL); continue; }
        played++;
        if (played == 1) v = -search(g, d, -beta, -alpha, ply + 1, 1);
        else {
            int less = quiet && !check && depth >= 3 && played > 4 && w[i] < 1 << 25 && !chess_in_check(g) ? 1 + (played > 12 && depth > 4) : 0;
            v = -search(g, d - less, -alpha - 1, -alpha, ply + 1, 1);
            if (less && v > alpha && !s_stop) v = -search(g, d, -alpha - 1, -alpha, ply + 1, 1);
            if (v > alpha && v < beta && !s_stop) v = -search(g, d, -beta, -alpha, ply + 1, 1);
        }
        chess_undo_move(g, NULL);
        if (s_stop) return 0;
        if (v > best) {
            best = v; bi = i;
            if (v > alpha) alpha = v;
            if (v >= beta) {
                if (quiet) {
                    int *h = &s_hist[us == CHESS_BLACK][m[i].from][m[i].to];
                    *h += depth * depth; if (*h > 1 << 24) *h = 1 << 24;
                    if (s_killer[ply][0] != CODE(&m[i])) { s_killer[ply][1] = s_killer[ply][0]; s_killer[ply][0] = CODE(&m[i]); }
                }
                break;
            }
        }
    }
    if (!played) return check ? -BRAIN_MATE + ply : 0;
    t = &s_seen[g->hash & ((1u << SEEN_BITS) - 1)];
    if (t->key == g->hash || t->depth <= depth || !t->type || (s_nodes & 3) == 0) {
        v = best; if (v > BRAIN_MATE - 200) v += ply; else if (v < -BRAIN_MATE + 200) v -= ply;
        t->key = g->hash; t->score = (short)v; t->depth = (signed char)depth; t->type = best >= beta ? S_LEAST : best > first ? S_EXACT : S_MOST;
        t->from = m[bi].from & 255; t->to = m[bi].to & 255; t->promo = (unsigned char)m[bi].promotion;
    }
    return best;
}

/* ------------------------------------------------------------------ */
/*  Openings                                                           */
/* ------------------------------------------------------------------ */
static int from_start(const ChessGame *g) { return g->history_len && g->history_len == (g->move_number - 1) * 2 + (g->turn == CHESS_BLACK); }
static int played_text(const ChessGame *g, char *b, int max)          /* "e2e4 e7e5 " */
{
    int i, n = 0;
    for (i = 0; i < g->history_len && i < max; i++) { chess_algebraic_from_square(g->history[i].move.from, b + n); chess_algebraic_from_square(g->history[i].move.to, b + n + 2); n += 4; b[n++] = ' '; }
    b[n] = 0;
    return n;
}
const char *opening_name(const ChessGame *g)
{
    char b[25 * 5 + 5];
    int i, n, best = 0;
    const char *name = "";
    if (!from_start(g)) return "";
    n = played_text(g, b, 24);
    for (i = 0; i < OPENING_COUNT; i++) {
        /* named once the game has followed the line long enough to be nothing else: as far as it differs from every other line */
        int l = (int)strlen(OPENINGS[i].moves), j, own = 0;
        for (j = 0; j < OPENING_COUNT; j++) if (j != i) { int k = 0; const char *a = OPENINGS[i].moves, *c = OPENINGS[j].moves; while (a[k] && a[k] == c[k]) k++; if (!a[k]) own = l; else { k = k / 5 * 5 + 4; if (k > own) own = k; } }
        if (own > l) own = l;
        if (n >= own && own > best && !strncmp(b, OPENINGS[i].moves, (size_t)own)) { best = own; name = OPENINGS[i].name; }
    }
    return *name == '-' ? name + 1 : name;
}
static unsigned s_rnd;
static unsigned rnd(unsigned n) { s_rnd ^= s_rnd << 13; s_rnd ^= s_rnd >> 17; s_rnd ^= s_rnd << 5; return n ? s_rnd % n : 0; }
static int from_book(const ChessGame *g, int max, const ChessMove *m, int n, ChessMove *out)
{
    char b[25 * 5 + 5];
    int i, k, len, hits = 0;
    if (g->history_len >= max || (g->history_len && !from_start(g)) || (!g->history_len && g->hash != s_g.hash)) return 0;
    if (!g->history_len) { char f[CHESS_FEN_MAX]; chess_generate_fen(g, f, sizeof f); if (strncmp(f, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq", 50)) return 0; }
    len = played_text(g, b, 24);
    for (i = 0; i < OPENING_COUNT; i++) {
        const char *l = OPENINGS[i].moves;
        if (OPENINGS[i].name[0] == '-' || strncmp(b, l, (size_t)len) || (int)strlen(l) < len + 4) continue;
        for (k = 0; k < n; k++) { char u[5]; chess_algebraic_from_square(m[k].from, u); chess_algebraic_from_square(m[k].to, u + 2); if (!strncmp(u, l + len, 4) && rnd((unsigned)++hits) == 0) *out = m[k]; }
    }
    return hits > 0;
}

int brain_move(ChessGame *real, int level, unsigned seed, int max_ms, int (*poll)(void), ChessMove *out, BrainNote *note)
{
    ChessMove m[CHESS_MAX_MOVES], best;
    int n, i, d, keep, off[CHESS_MAX_MOVES];
    long long began = now_ms();
    ChessGame *g = &s_g;
    if (level < 0) level = 0;
    if (level >= BRAIN_LEVELS) level = BRAIN_LEVELS - 1;
    memset(note, 0, sizeof *note);
    /* a copy, with only the moves since the last capture or pawn move: room for the search, and the caller's game stays as it is */
    keep = real->half_moves < real->history_len ? real->half_moves : real->history_len;
    memcpy(g->board, real->board, sizeof g->board); memcpy(g->kings, real->kings, sizeof g->kings); memcpy(g->castling, real->castling, sizeof g->castling);
    g->turn = real->turn; g->ep_square = real->ep_square; g->half_moves = real->half_moves; g->move_number = real->move_number; g->hash = real->hash;
    memcpy(g->history, real->history + real->history_len - keep, (size_t)keep * sizeof g->history[0]); g->history_len = keep;
    s_rnd = seed * 2654435761u ^ (unsigned)(g->hash >> 7); if (!s_rnd) s_rnd = 1;
    if (!(n = chess_generate_moves(g, m, CHESS_MAX_MOVES, NULL, 1))) return 0;
    if (from_book(real, LEVEL[level].book, m, n, out)) { note->booked = 1; return 1; }
    if (!s_seen && !(s_seen = calloc((size_t)1 << SEEN_BITS, sizeof *s_seen))) { *out = m[rnd((unsigned)n)]; return 1; }
    memset(s_seen, 0, sizeof *s_seen << SEEN_BITS);
    memset(s_killer, 0, sizeof s_killer); memset(s_hist, 0, sizeof s_hist);
    s_nodes = 0; s_limit = LEVEL[level].nodes; s_until = began + max_ms; s_stop = 0; s_quiet = LEVEL[level].quiet; s_poll = poll;
    for (i = 0; i < n; i++) { off[i] = LEVEL[level].noise ? (int)rnd((unsigned)LEVEL[level].noise * 2 + 1) - LEVEL[level].noise : 0; }
    for (i = n - 1; i > 0; i--) { int j = (int)rnd((unsigned)i + 1); ChessMove t = m[i]; m[i] = m[j]; m[j] = t; }     /* equals: any of them */
    best = m[0];
    if (LEVEL[level].slip && (int)rnd(100) < LEVEL[level].slip) {      /* didn't look; but nobody overlooks a mate in one or being in check */
        *out = m[rnd((unsigned)n)];
        for (i = 0; i < n; i++) { ChessMove r[CHESS_MAX_MOVES]; chess_make_move(g, &m[i]); if (chess_in_check(g) && !chess_generate_moves(g, r, CHESS_MAX_MOVES, NULL, 1)) *out = m[i]; chess_undo_move(g, NULL); }
        return 1;
    }
    for (d = 1; d <= LEVEL[level].depth && !s_stop; d++) {
        int alpha = -INF, bi = 0, noise = LEVEL[level].noise;
        for (i = 0; i < n; i++) {
            int v, less = d >= 4 && i > 5 && !m[i].captured && !m[i].promotion ? 1 : 0;
            chess_make_move(g, &m[i]);
            if (noise) v = -search(g, d - 1, -INF, INF, 1, 1);         /* each one's true worth, before misjudging it */
            else if (!i) v = -search(g, d - 1, -INF, INF, 1, 1);
            else {
                v = -search(g, d - 1 - less, -alpha - 1, -alpha, 1, 1);
                if (v > alpha && !s_stop) v = -search(g, d - 1, -INF, -alpha, 1, 1);
            }
            chess_undo_move(g, NULL);
            if (s_stop) break;
            if (abs(v) < BRAIN_MATE - 200) v += off[i];                /* a mate it sees is no matter of taste */
            if (v > alpha) { alpha = v; bi = i; best = m[i]; note->score = v; note->depth = d; }
        }
        /* a depth cut short still counts for the moves it got to: the best one so far came first */
        { ChessMove t = m[bi]; int o = off[bi]; memmove(m + 1, m, (size_t)bi * sizeof *m); memmove(off + 1, off, (size_t)bi * sizeof *off); m[0] = t; off[0] = o; }
        if (abs(alpha) > BRAIN_MATE - 200 && BRAIN_MATE - abs(alpha) <= d) break;     /* mate found: it won't get shorter */
        if (n == 1) break;
        if (now_ms() - began > max_ms / 2) break;                      /* the next depth wouldn't finish */
    }
    note->nodes = s_nodes;
    *out = best;
    return 1;
}
