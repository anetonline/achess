/* The bank for Today's Challenge: positions from games the computer plays
 * against itself, each with exactly one move that mates (in one, or in two).
 *   cc -O2 -Isrc tools/make_puzzles.c src/mates.c src/chess.c src/rules.c src/brain.c -lm -o mp && ./mp DAYS > src/puzzle_data.c */
#include "brain.h"
#include "mates.h"
#include "rules.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct { char fen[CHESS_FEN_MAX]; } Puz;
static ChessGame g;
static int men(void) { int i, n = 0; for (i = 0; i < 128; i++) if (!(i & 0x88) && g.board[i].type) n++; return n; }
static int checks(void)                                     /* wrong turns: moves that give check */
{
    ChessMove l[CHESS_MAX_MOVES];
    int i, n = chess_generate_moves(&g, l, CHESS_MAX_MOVES, NULL, 1), k = 0;
    for (i = 0; i < n; i++) { chess_make_move(&g, &l[i]); k += chess_king_attacked(&g, g.turn); chess_undo_move(&g, NULL); }
    return k;
}
int main(int c, char **v)
{
    int days = c > 1 ? atoi(v[1]) : 366, need1 = days * 2, need2 = days, n1 = 0, n2 = 0, game, i;
    Puz *one = calloc((size_t)need1, sizeof *one), *two = calloc((size_t)need2, sizeof *two);
    for (game = 1; n1 < need1 || n2 < need2; game++) {
        int got1 = 0, got2 = 0;
        chess_init(&g);
        while (!game_over(&g) && g.history_len < 160) {
            BrainNote n;
            ChessMove m;
            if (g.history_len > 14 && men() >= 8 && checks() >= 2) {
                int k = mate_in_1(&g, &m), black = g.turn == CHESS_BLACK;
                if (k == 1 && !got1 && n1 < need1 && (n1 & 1) == black) { chess_generate_fen(&g, one[n1++].fen, CHESS_FEN_MAX); got1 = 1; }
                if (!k && !got2 && n2 < need2 && mate_in_2(&g, &m, 2) == 1) {
                    ChessMove l[CHESS_MAX_MOVES];
                    int easy;
                    chess_make_move(&g, &m); easy = chess_king_attacked(&g, g.turn) && chess_generate_moves(&g, l, CHESS_MAX_MOVES, NULL, 1) <= 3; chess_undo_move(&g, NULL);
                    if (easy) { chess_generate_fen(&g, two[n2++].fen, CHESS_FEN_MAX); got2 = 1; }
                }
            }
            brain_move(&g, rand() % 3 ? BRAIN_ROOKIE : BRAIN_EASY, (unsigned)(game * 7919 + g.history_len), 100000, NULL, &m, &n);
            chess_make_move(&g, &m);
        }
        if (game % 50 == 0) fprintf(stderr, "%d games: %d and %d\n", game, n1, n2);
    }
    printf("/* Today's Challenge: three a day, mate in one, mate in one, mate in two.  Made by tools/make_puzzles.c: do not edit. */\n#include \"daily.h\"\nconst char *const g_puzzle[PUZZLE_DAYS][3] = {\n");
    for (i = 0; i < days; i++) printf("    { \"%s\",\n      \"%s\",\n      \"%s\" },\n", one[i * 2].fen, one[i * 2 + 1].fen, two[i].fen);
    printf("};\n");
    return 0;
}
