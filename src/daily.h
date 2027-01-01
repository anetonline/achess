/* ANetCHESS -- Today's Challenge: three quick mates, the same for every caller
 * on every BBS until midnight UTC.  One go each day. */
#ifndef AC_DAILY_H
#define AC_DAILY_H
#define PUZZLE_DAYS 730
#define PUZZLES 3
extern const char *const g_puzzle[PUZZLE_DAYS][PUZZLES];      /* mate in one, mate in one, mate in two */
/* data/daily.dat, a line for each player: how their latest day went, or is going */
typedef struct { char name[64]; long day, score; int step, tries, solved, streak, seen; } DailyRow;      /* step: puzzles done; tries: wrong ones at this puzzle, and it has been on the screen */
long daily_today(void);                                       /* yyyymmdd, UTC */
int  daily_index(long day);                                   /* which three */
void daily_get(const char *name, long day, DailyRow *r);      /* a fresh one if they haven't started */
int  daily_put(DailyRow *was, const DailyRow *r);             /* was: as last read or written. 1; 0: disk trouble; -1: another session has played on */
int  daily_board(long day, DailyRow *r, int max);             /* who has finished, best first */
void daily_rename(const char *from, const char *to);
#endif
