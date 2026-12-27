/* ANetCHESS -- matches between two callers of this BBS (data/matches.dat).
 * One file, changed only under a lock.  Two players in the same match at once
 * see each other's moves as they're made; otherwise it waits for them. */
#ifndef AC_MATCH_H
#define AC_MATCH_H
#include "chess.h"
enum { MATCH_OFFERED, MATCH_ON, MATCH_DONE };
enum { WHY_RESIGNED = 100, WHY_AGREED, WHY_AWAY };          /* or OVER_* */
#define MATCH_MOVES 11200
#define MATCH_SAY 64
#define MATCH_MAX 512
#define MATCH_AWAY_DAYS 14                                  /* no move for so long: the other one may claim the win */
#define MATCH_POINTS_PLIES 20                               /* a resignation before this many half moves is worth nothing */
typedef struct {
    char id[32], name[2][64];                               /* 0 White, 1 Black */
    int state, asker, winner, why, points, draw;            /* asker: who offered it; winner 0, 1, 2 = draw; draw: who offers one, -1 nobody */
    int seen[2];                                            /* they know how it ended */
    long long since;                                        /* the last move, or the offer */
    char start[CHESS_FEN_MAX], say[2][MATCH_SAY];           /* start: "" for the usual position */
    char moves[MATCH_MOVES];                                /* "e2e4 e7e5 " */
} Match;
void match_import(void);                                    /* once: the 2.x file, local_games.dat */
int  match_get(const char *id, Match *m);
int  match_list(const char *player, Match **all);           /* theirs, what waits for them first; free(*all) */
int  match_changed(void);                                   /* 1: the file isn't as it was at the last call */
int  match_mine(const Match *m, const char *player);        /* 0, 1; -1: not in it */
int  match_turn(const Match *m);
int  match_game(const Match *m, ChessGame *g);              /* played through; 0: damaged */
int  match_offer(const char *from, const char *to, int white);       /* white: the asker's color.  0: couldn't, -1: they have one open already */
int  match_answer(const char *id, int yes);                 /* or the asker takes it back: no */
int  match_move(const char *id, int side, int ply, const char *uci); /* 0: it isn't the game you thought */
int  match_end(const char *id, int winner, int why);
int  match_draw(const char *id, int side);                  /* -1: no thanks */
int  match_say(const char *id, int side, const char *text);
int  match_seen(const char *id, int side);
int  match_waiting(const char *player, int *offers);        /* how many wait for their move, or to be looked at */
int  match_has(const char *player);
void match_rename(const char *from, const char *to);

/* who is in the door now (data/online.dat) */
void here_beat(const char *player, const char *where);      /* often: it does something every 20 s, or when `where` changes */
void here_gone(const char *player);
int  here_is(const char *player, char *where, int n);       /* where: "", or a match's id */
#endif
