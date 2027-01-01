/* Today's Challenge: a day is kept, and another node can't play it over. */
#include "daily.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    DailyRow r, was, late, b[8];
    daily_get("Ann", 20261231, &r); was = late = r; assert(!r.step && !r.streak && !r.score);
    r.seen = 1; assert(daily_put(&was, &r) == 1); r.tries = 1; assert(daily_put(&was, &r) == 1);
    { DailyRow x = late; x.step = 1; x.score = 150; assert(daily_put(&late, &x) == -1); }
    r.step = PUZZLES; r.score = 210; r.streak = 1; assert(daily_put(&was, &r) == 1);
    daily_get("Ann", 20261231, &r); assert(r.step == PUZZLES && r.score == 210);
    daily_get("Ann", 20270101, &r); assert(!r.step && r.streak == 1);       /* over New Year */
    was = r; r.seen = 1; assert(daily_put(&was, &r) == 1);
    { DailyRow x = late; x.step = PUZZLES; assert(daily_put(&late, &x) == -1); }      /* yesterday is over */
    daily_get("Bob", 20270101, &r); was = r; r.step = PUZZLES; r.score = 300; assert(daily_put(&was, &r) == 1);
    assert(daily_board(20270101, b, 8) == 1 && !strcmp(b[0].name, "Bob"));
    puts("daily: all good");
    return 0;
}
