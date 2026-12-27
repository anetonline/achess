/* ANetCHESS -- short forced mates.  See mates.h. */
#include "mates.h"
int mate_in_1(ChessGame *g, ChessMove *m)
{
    ChessMove l[CHESS_MAX_MOVES];
    int i, n = chess_generate_moves(g, l, CHESS_MAX_MOVES, NULL, 1), k = 0;
    for (i = 0; i < n; i++) {
        chess_make_move(g, &l[i]);
        if (chess_king_attacked(g, g->turn) && chess_in_checkmate(g)) { if (m) *m = l[i]; k++; }
        chess_undo_move(g, NULL);
    }
    return k;
}
int mate_reply(ChessGame *g, ChessMove *m)
{
    ChessMove l[CHESS_MAX_MOVES];
    int i, n = chess_generate_moves(g, l, CHESS_MAX_MOVES, NULL, 1), least = 9999;
    for (i = 0; i < n; i++) {
        int k;
        chess_make_move(g, &l[i]); k = mate_in_1(g, NULL); chess_undo_move(g, NULL);
        if (k < least) { least = k; *m = l[i]; }
    }
    return n > 0;
}
int mate_forced(ChessGame *g)
{
    ChessMove l[CHESS_MAX_MOVES];
    int i, n = chess_generate_moves(g, l, CHESS_MAX_MOVES, NULL, 1), k = 1;
    for (i = 0; i < n && k; i++) { chess_make_move(g, &l[i]); k = mate_in_1(g, NULL); chess_undo_move(g, NULL); }
    return n > 0 && k > 0;
}
int mate_in_2(ChessGame *g, ChessMove *m, int enough)
{
    ChessMove l[CHESS_MAX_MOVES];
    int i, n = chess_generate_moves(g, l, CHESS_MAX_MOVES, NULL, 1), k = 0;
    for (i = 0; i < n && k < enough; i++) { chess_make_move(g, &l[i]); if (mate_forced(g)) { *m = l[i]; k++; } chess_undo_move(g, NULL); }
    return k;
}
