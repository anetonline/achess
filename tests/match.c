/* The levels against each other, and mates to find.  match [games] */
#include "brain.h"
#include "rules.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static ChessGame g;
static int play(int w, int b, unsigned seed)
{
    BrainNote n; ChessMove m; int o;
    chess_init(&g);
    while (!(o = game_over(&g))) { brain_move(&g, g.turn == CHESS_WHITE ? w : b, seed += 77, 400, NULL, &m, &n); chess_make_move(&g, &m); }
    return o == OVER_MATE ? g.turn == CHESS_WHITE ? -1 : 1 : 0;
}
int main(int c, char **v)
{
    static const char *N[] = { "rookie", "easy", "medium", "hard", "expert", "master" };
    static const struct { const char *f, *best; } T[] = {
        { "6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1", "a1a8" }, { "r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4", "h5f7" },
        { "2bqkbn1/2pppp2/np2N3/r3P1p1/p2N2B1/5Q2/PPPPKPP1/RNB2r2 w KQkq - 0 1", "f3f7" },                    /* mate in two */
        { "r2qkb1r/pp2nppp/3p4/2pNN1B1/2BnP3/3P4/PPP2PPP/R2bK2R w KQkq - 1 1", "d5f6" }, { "kbK5/pp6/1P6/8/8/8/8/R7 w - - 0 1", "a1a6" } };
    int games = c > 1 ? atoi(v[1]) : 20, a, i, bad = 0;
    for (i = 0; i < 5; i++) { ChessMove m; BrainNote n; char u[6]; chess_load_fen(&g, T[i].f); brain_move(&g, BRAIN_MASTER, 1, 3000, NULL, &m, &n); move_uci(&m, u); printf("%s %s score %d depth %d nodes %ld\n", u, strcmp(u, T[i].best) ? "WRONG" : "ok", n.score, n.depth, n.nodes); bad |= !!strcmp(u, T[i].best); }
    { ChessMove m; BrainNote n; char u[6]; chess_load_fen(&g, "r1bq1rk1/pp2bppp/2n1pn2/2pp4/3P1B2/2PBPN2/PP1N1PPP/R2QK2R w KQ - 0 8"); brain_move(&g, BRAIN_MASTER, 1, 2000, NULL, &m, &n); move_uci(&m, u); printf("middle game: %s score %d depth %d nodes %ld in 2 s\n", u, n.score, n.depth, n.nodes); }
    for (a = 1; a < BRAIN_LEVELS; a++) { int W = 0, D = 0, L = 0; for (i = 0; i < games; i++) { int r = i & 1 ? -play(a - 1, a, (unsigned)i * 991) : play(a, a - 1, (unsigned)i * 991); if (r > 0) W++; else if (r < 0) L++; else D++; } printf("%s v %s: won %d drew %d lost %d\n", N[a], N[a - 1], W, D, L); fflush(stdout); }
    return bad;
}
