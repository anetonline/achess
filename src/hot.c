/* ANetCHESS -- clickable places.  See hot.h. */
#include "hot.h"
#include "term.h"
#include <string.h>
static struct { int x, y, w, h, key; } s_hot[48];
static int s_n;
void hot_clear(void) { s_n = 0; }
void hot_area(int x, int y, int w, int h, int key)
{
    if (s_n < (int)(sizeof s_hot / sizeof s_hot[0])) { s_hot[s_n].x = x; s_hot[s_n].y = y; s_hot[s_n].w = w; s_hot[s_n].h = h; s_hot[s_n++].key = key; }
}
void hot(int x, int y, const char *text, int key, uint8_t attr) { scr_put(x, y, text, attr); hot_area(x - 1, y, (int)strlen(text) + 2, 1, key); }
int hot_at(int x, int y)
{
    int i;
    for (i = s_n - 1; i >= 0; i--) if (x >= s_hot[i].x && x < s_hot[i].x + s_hot[i].w && y >= s_hot[i].y && y < s_hot[i].y + s_hot[i].h) return s_hot[i].key;      /* the last put is on top */
    return 0;
}
