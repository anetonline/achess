/* ANetCHESS -- a game on the board. */
#ifndef AC_PLAY_H
#define AC_PLAY_H
#include "saves.h"
void play_start(const char *player);                       /* once, with the name the caller plays under */
void play_new(const GameInfo *info);                       /* a new game, until it ends or is left */
void play_saved(void);
void play_daily(void);                                     /* Today's Challenge, or how it went */
void play_match(const char *id);                           /* the player's match with somebody, going on or just over */
const char *play_where(void);                              /* the match on the screen now, or "" */
void leaders(const char *player, int board);                /* 0 career, 1 best day, 2 Daily Challenge: this BBS and all of them (leaders.c) */
long play_worth(int level, int draw);                      /* points against the computer */
#endif
