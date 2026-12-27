/* ANetCHESS -- when a game is over, and how moves are written. */
#ifndef AC_RULES_H
#define AC_RULES_H
#include "chess.h"
#include <stddef.h>
enum { OVER_NO, OVER_MATE, OVER_STALEMATE, OVER_BARE, OVER_REPEATED, OVER_FIFTY, OVER_LONG };     /* all but mate are draws */
int  game_over(ChessGame *g);                         /* OVER_*; mate: the side to move has lost */
const char *over_words(int why);                      /* "checkmate", "stalemate", ... */
void move_san(ChessGame *g, const ChessMove *m, char *out, size_t n);        /* "Nf3+", before it's played */
void move_uci(const ChessMove *m, char out[6]);       /* "g1f3", "e7e8n" */
/* What a player typed: e2e4, e7-e8=N, e7e8n, Nf3, exd5, O-O.  Any case where it's clear.
 * 1: *m; 0: no such legal move; -1: it needs a promotion piece (*m: with a queen); -2: more than one piece could. */
int  move_read(ChessGame *g, const char *text, ChessMove *m);
int  move_play(ChessGame *g, const char *uci);        /* the move, if it's legal */
#endif
