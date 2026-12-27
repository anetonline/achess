/* ANetCHESS -- the board on the screen: pixels in HD, else half blocks.  Only
 * squares that change are sent.  Squares are 0-63 here: a8 = 0, h8 = 7, h1 = 63. */
#ifndef AC_BOARD_H
#define AC_BOARD_H
#include "chess.h"
enum { MK_LAST = 1, MK_PICK = 2, MK_CHECK = 4, MK_DOT = 8, MK_TAKE = 16, MK_CURSOR = 32, MK_HINT = 64 };
#define SQ64(sq) (((sq) >> 4) * 8 + ((sq) & 7))            /* from chess.h's squares, and back */
#define SQ88(i) (((i) >> 3) << 4 | ((i) & 7))
void board_open(int flip);                                 /* clears the screen; flip: Black at the bottom */
int  board_side_x(void);                                   /* where the text beside it may start, and how wide it is */
int  board_side_w(void);
void board_set(const ChessGame *g, const unsigned char marks[64]);       /* with the next scr_flush() */
void board_slide(int from, int to);                        /* the man there now; flushes; board_set() then settles it */
int  board_at(int col, int row);                           /* the square under a character cell, -1: none */
#endif
