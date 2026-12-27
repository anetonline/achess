/* ANetCHESS -- the computer player. */
#ifndef AC_BRAIN_H
#define AC_BRAIN_H
#include "chess.h"
enum { BRAIN_ROOKIE, BRAIN_EASY, BRAIN_MEDIUM, BRAIN_HARD, BRAIN_EXPERT, BRAIN_MASTER, BRAIN_LEVELS };
typedef struct { int score, depth; long nodes; int booked; } BrainNote;      /* score: hundredths of a pawn, for the side to move */
/* The move for the side to move; 0 if there is none.  poll: called now and
 * then while it thinks; when it returns 1 the best move so far has to do.
 * max_ms: the longest it may take. */
int brain_move(ChessGame *g, int level, unsigned seed, int max_ms, int (*poll)(void), ChessMove *out, BrainNote *note);
const char *opening_name(const ChessGame *g);        /* of a game played from the start; "" before there is one */
int brain_eval(const ChessGame *g);                  /* a quick look, for the side to move */
#define BRAIN_MATE 30000                             /* minus the half moves until it */
#endif
