/* Random games, every position written out for crosscheck.py to compare with another chess library.  crosscheck GAMES SEED */
#include "rules.h"
#include <stdio.h>
#include <stdlib.h>
static ChessGame g;
int main(int c, char **v)
{
    int games = c > 1 ? atoi(v[1]) : 100, i, k, n, o;
    srand(c > 2 ? (unsigned)atoi(v[2]) : 1);
    for (i = 0; i < games; i++) {
        chess_init(&g);
        printf("G\n");
        for (;;) {
            ChessMove m[CHESS_MAX_MOVES], *best;
            char f[CHESS_FEN_MAX], u[6], s[16];
            o = game_over(&g); n = chess_generate_moves(&g, m, CHESS_MAX_MOVES, NULL, 1);
            chess_generate_fen(&g, f, sizeof f); printf("P|%s|%d|%d|", f, o, chess_king_attacked(&g, g.turn));
            for (k = 0; k < n; k++) { move_uci(&m[k], u); move_san(&g, &m[k], s, sizeof s); printf("%s=%s ", u, s); }
            if (o || !n) { printf("|-\n"); break; }
            best = &m[rand() % n];                          /* take, promote and castle more often than chance would */
            if (rand() % 3) for (k = 0; k < n; k++) if ((m[k].flags & (CHESS_EP_CAPTURE | CHESS_KSIDE_CASTLE | CHESS_QSIDE_CASTLE)) || (m[k].promotion && rand() % 4 == 0) || (m[k].captured && i % 3 == 0 && rand() % 4 == 0)) best = &m[k];
            move_uci(best, u); printf("|%s\n", u); chess_make_move(&g, best);
        }
    }
    return 0;
}
