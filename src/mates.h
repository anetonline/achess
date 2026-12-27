/* ANetCHESS -- short forced mates. */
#ifndef AC_MATES_H
#define AC_MATES_H
#include "chess.h"
int mate_in_1(ChessGame *g, ChessMove *m);           /* how many moves mate at once; *m: one of them */
int mate_forced(ChessGame *g);                       /* the side to move (about to be mated): every reply allows a mate in 1, and there is a reply */
int mate_in_2(ChessGame *g, ChessMove *m, int enough);     /* how many first moves force it (stops counting at enough) */
int mate_reply(ChessGame *g, ChessMove *m);          /* the defense that leaves the fewest mates; 0: there's none */
#endif
