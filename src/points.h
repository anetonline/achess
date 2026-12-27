/* ANetCHESS -- career points.  Every finished game earns points; they make
 * the door's own "This BBS" board and, when the A-Net Score Hub is set up
 * (scorehub.h), the network-wide Career and Best Day boards.
 *
 *   vs the computer   win 5 / 10 / 25 / 50 / 100 / 200 (Rookie .. Master),
 *                     draw half; practice games score nothing
 *   local match       win 40, draw 15  (a human on this BBS)
 *   hotseat games score nothing: one caller plays both sides.
 *
 * A match gets its points in the same step that ends it (match.c). */
#ifndef ANETCHESS_POINTS_H
#define ANETCHESS_POINTS_H

#define POINTS_PATH     "hub_points.dat"
#define POINTS_CREDITED "hub_credited.dat"

enum { OUTCOME_LOSS, OUTCOME_DRAW, OUTCOME_WIN };

typedef struct {
    char name[64];
    long total, day, day_points;        /* day = UTC yyyymmdd of day_points */
    long wins, draws, losses, best;     /* best: the most in one day (since 3.0) */
} PointsRow;

/* credit one finished game vs the computer; difficulty: BRAIN_* */
void points_vs_computer(const char *player, int difficulty, int outcome);

/* a match between two callers: winner 0 White, 1 Black, 2 a draw; call it once (match.c) */
#define POINTS_MATCH_WIN 40
#define POINTS_MATCH_DRAW 15
#define POINTS_MATCH_QUICK 10                      /* a mate in the first ten moves: no trading fool's mates */
void points_match(const char *white, const char *black, int winner, long points);

/* every player, highest total first; returns the count */
int points_load(PointsRow *rows, int max);

/* see names.h */
int  points_has(const char *name);
void points_rename(const char *from, const char *to);

/* the points a finished game is worth (for messages) */
long points_value_computer(int difficulty, int outcome);

#endif
