/* The rules: perft against the published counts, draws, notation, damaged positions, and the position numbers. */
#include "chess.h"
#include "rules.h"
#include "brain.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static ChessGame g;
static void perft(const char *f, int d, long want) { long n; assert(chess_load_fen(&g, f)); n = chess_perft(&g, d); printf("perft %d: %ld\n", d, n); assert(n == want); }
static void rd(const char *f, const char *t, int want, const char *uci) { ChessMove m; char u[6]; int r; assert(chess_load_fen(&g, f)); r = move_read(&g, t, &m); if (r > 0) move_uci(&m, u); else strcpy(u, ""); if (r != want || (r > 0 && strcmp(u, uci))) { printf("%s: %d %s\n", t, r, u); abort(); } }
#define START "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"
int main(void)
{
    int i, k;
    perft(START, 4, 197281);
    perft("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 3, 97862);
    perft("8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 5, 674624);
    perft("r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 4, 422333);
    perft("rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 3, 62379);
    /* the number kept up to date move by move is the number worked out from nothing */
    srand(7);
    for (k = 0; k < 300; k++) {
        chess_init(&g);
        for (i = 0; i < 150 && !game_over(&g); i++) {
            ChessMove m[CHESS_MAX_MOVES], r;
            int n = chess_generate_moves(&g, m, CHESS_MAX_MOVES, NULL, 1);
            char f[CHESS_FEN_MAX], san[16];
            static ChessGame h;
            uint64_t was = g.hash;
            r = m[rand() % n];
            move_san(&g, &r, san, sizeof san); assert(g.hash == was);
            { ChessMove q; int rr = move_read(&g, san, &q); assert(rr == 1 && q.from == r.from && q.to == r.to && q.promotion == r.promotion); }
            chess_make_move(&g, &r); chess_undo_move(&g, NULL); assert(g.hash == was);
            chess_make_move(&g, &r);
            chess_generate_fen(&g, f, sizeof f); assert(chess_load_fen(&h, f)); assert(h.hash == g.hash);
        }
    }
    rd(START, "e2e4", 1, "e2e4"); rd(START, "E2-E4", 1, "e2e4"); rd(START, "e4", 1, "e2e4"); rd(START, "nf3", 1, "g1f3"); rd(START, "Ngf3", 1, "g1f3"); rd(START, "Ng1f3", 1, "g1f3"); rd(START, "e5", 0, ""); rd(START, "zz", 0, ""); rd(START, "", 0, "");
    rd("4k3/P7/8/8/8/8/8/4K3 w - - 0 1", "a7a8", -1, ""); rd("4k3/P7/8/8/8/8/8/4K3 w - - 0 1", "a8", -1, ""); rd("4k3/P7/8/8/8/8/8/4K3 w - - 0 1", "a8=N", 1, "a7a8n"); rd("4k3/P7/8/8/8/8/8/4K3 w - - 0 1", "a7a8r", 1, "a7a8r");
    rd("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1", "0-0-0", 1, "e1c1"); rd("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1", "o-o", 1, "e1g1");
    rd("4k3/8/8/8/8/8/4K3/R6R w - - 0 1", "Rd1", -2, ""); rd("4k3/8/8/8/8/8/4K3/R6R w - - 0 1", "Rad1", 1, "a1d1");
    rd("4k3/8/8/2p5/1P6/8/4K3/B7 w - - 0 1", "bxc5", 1, "b4c5"); rd("4k3/8/8/4p3/3P4/2B5/4K3/8 w - - 0 1", "dxe5", 1, "d4e5");
    /* draws */
    assert(chess_load_fen(&g, "8/8/4k3/8/8/4K3/8/8 w - - 0 1") && game_over(&g) == OVER_BARE);
    assert(chess_load_fen(&g, "8/8/4k3/8/8/4K1N1/8/8 w - - 0 1") && game_over(&g) == OVER_BARE);
    assert(chess_load_fen(&g, "8/8/4k1n1/8/8/4K1N1/8/8 w - - 0 1") && game_over(&g) == OVER_NO);
    assert(chess_load_fen(&g, "8/8/4k3/8/8/4K1P1/8/8 w - - 0 1") && game_over(&g) == OVER_NO);
    assert(chess_load_fen(&g, "7k/5Q2/8/8/8/8/8/K7 b - - 0 1") && game_over(&g) == OVER_STALEMATE);
    assert(chess_load_fen(&g, "7k/6Q1/6K1/8/8/8/8/8 b - - 0 1") && game_over(&g) == OVER_MATE);
    assert(chess_load_fen(&g, "7k/8/6K1/8/8/8/8/R7 w - - 100 90") && game_over(&g) == OVER_FIFTY);
    chess_init(&g);
    for (i = 0; i < 2; i++) { assert(game_over(&g) == OVER_NO); assert(move_play(&g, "g1f3") && move_play(&g, "g8f6") && move_play(&g, "f3g1") && move_play(&g, "f6g8")); }
    assert(game_over(&g) == OVER_REPEATED);
    /* damaged files */
    assert(!chess_load_fen(&g, "8/8/8/8/8/8/8/8 w - - 0 1")); assert(!chess_load_fen(&g, "K7/8/8/8/8/8/8/8 w - - 0 1")); assert(!chess_load_fen(&g, "k6P/8/8/8/8/8/8/K7 w - - 0 1")); assert(!chess_load_fen(&g, "k7/8/8/8/8/8/8/K6p w - - 0 1")); assert(!chess_load_fen(&g, "garbage"));
    assert(chess_load_fen(&g, "4k3/8/8/8/8/8/8/4K3 w KQkq e6 0 1") && !g.castling[0] && !g.castling[1] && g.ep_square == CHESS_EMPTY_SQ);
    /* names */
    chess_init(&g); assert(!*opening_name(&g)); move_play(&g, "e2e4"); assert(!strcmp(opening_name(&g), "King's Pawn")); move_play(&g, "c7c5"); assert(!strcmp(opening_name(&g), "Sicilian Defense")); move_play(&g, "g1f3"); move_play(&g, "d7d6"); move_play(&g, "d2d4"); move_play(&g, "c5d4"); move_play(&g, "f3d4"); move_play(&g, "g8f6"); move_play(&g, "b1c3"); move_play(&g, "a7a6"); printf("%s\n", opening_name(&g)); assert(!strcmp(opening_name(&g), "Sicilian, Najdorf"));
    puts("rules: all good");
    return 0;
}
