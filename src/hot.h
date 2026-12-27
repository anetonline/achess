/* ANetCHESS -- words and places on the screen that can be clicked. */
#ifndef AA_HOT_H
#define AA_HOT_H
#include <stdint.h>
void hot_clear(void);
void hot_area(int x, int y, int w, int h, int key);               /* a click there is this key */
void hot(int x, int y, const char *text, int key, uint8_t attr);  /* put the text, too */
int  hot_at(int x, int y);                                        /* 0: nothing there */
#endif
