/* ANetCHESS -- a picture at the top of the screen: menus and the end of a game. */
#ifndef AC_STAGE_H
#define AC_STAGE_H
#include "term.h"
#include "hd.h"
void  st_still(int picture, int rows);       /* clears the screen first; rows: all of it is 13 */
void  st_again(void);                        /* the st_still() picture back, without sending it (HD) */
Color st_shade(Color c);                     /* as this terminal shows it: in 256 colors, keeping the hue */
#endif
