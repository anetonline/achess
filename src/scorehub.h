/* ANetCHESS -- score sharing through the A-Net Score Hub
 * (https://scores.a-net.online), the same hub and protocol PUMPKO and
 * ANetRACE use.  Separate from (and alongside) the netmail InterBBS.
 *
 * The door only appends to data/interbbs-outbox.tsv and reads the cached
 * leaderboards; the network work is done by `anetchess -hub sync`, which the
 * door starts in the background on launch and on exit (a sysop may also run
 * it from cron or the Task Scheduler).  Hub configuration: hub/sync.json. */
#ifndef ANETCHESS_SCOREHUB_H
#define ANETCHESS_SCOREHUB_H

#define HUB_GAME     "anetchess"
#define HUB_PUZZLE   "anetchess-puzzle"     /* the Daily Challenge: a board for each UTC day */
#define HUB_HUB      "https://scores.a-net.online"
#define HUB_CONFIG   "hub/sync.json"
#define HUB_OUTBOX   "data/interbbs-outbox.tsv"

/* the hub keeps two boards per game; ANetCHESS uses them for: */
#define HUB_CAREER   "story"     /* career points (they only ever grow) */
#define HUB_BESTDAY  "daily"     /* most points earned in one UTC day */

#define HUB_TODAY    "puzzle"    /* today's Daily Challenge */

typedef struct { char bbs[33], player[33]; long score; } HubRow;

int  hub_enabled(void);                                    /* hub/sync.json present */
void hub_queue(const char *player, long score, const char *board);
int  hub_board(const char *board, HubRow *rows, int max, long *age_s);   /* cached copy */
void hub_spawn_sync(void);                                 /* background, never blocks */

/* `-hub enroll "BBS"`, `-hub sync`, `-hub test`; returns the exit code, or -1 if argv isn't one */
int  hub_cli(int argc, char *argv[]);

#endif
