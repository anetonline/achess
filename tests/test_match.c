/* Matches, with several nodes at once: test_match, in an empty folder with a data/ in it. */
#include "match.h"
#include "points.h"
#include "rules.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
uint64_t term_now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000; }
void hub_queue(const char *p, long s, const char *b) { (void)p; (void)s; (void)b; }
static long total(const char *who) { static PointsRow r[1024]; int n = points_load(r, 1024), i; for (i = 0; i < n; i++) if (!strcmp(r[i].name, who)) return r[i].total; return -1; }
static Match M;
static void id_of(const char *who, char *id) { Match *a; int n = match_list(who, &a); assert(n > 0); strcpy(id, a[0].id); free(a); }
int main(void)
{
    static const char *MATE[] = { "f2f3", "e7e5", "g2g4", "d8h4" };
    char id[32]; int i, k, off;
    static ChessGame g;
    /* 2.x matches: one going, one mated without anybody knowing, one done with its points, one done without */
    { FILE *f = fopen("local_games.dat", "w"); fputs("game_id=l1\nstatus=ACTIVE\nwhite_player=Ann\nblack_player=Ben\nfen=rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1\ngame_id=l2\nstatus=ACTIVE\nwhite_player=Cat\nblack_player=Dan\nfen=rnb1kbnr/pppp1ppp/8/4p3/6Pq/5P2/PPPPP2P/RNBQKBNR w KQkq - 1 3\ngame_id=l3\nstatus=COMPLETED\nwhite_player=Eve\nblack_player=Fay\nfen=x\nresult=WHITE_WINS\nreason=checkmate\ngame_id=l4\nstatus=COMPLETED\nwhite_player=Gus\nblack_player=Hal\nfen=x\nresult=DRAW\nreason=stalemate\n", f); fclose(f);
      f = fopen("hub_credited.dat", "w"); fputs("L:l3\n", f); fclose(f); }
    match_import(); match_import();
    assert(match_get("l1", &M) && M.state == MATCH_ON && match_turn(&M) == 1 && match_game(&M, &g)); assert(match_get("l2", &M) && M.state == MATCH_DONE && M.winner == 1);
    assert(total("Dan") == 40 && total("Eve") == -1 && total("Gus") == 15 && total("Hal") == 15 && access("local_games.dat", F_OK));
    assert(match_move("l1", 1, 0, "e7e5") && match_get("l1", &M) && match_turn(&M) == 0);
    /* offers */
    assert(match_offer("Bob", "Joe", 1) == 1 && match_offer("Joe", "Bob", 1) == -1 && match_offer("Bob", "Bob", 1) == 0);
    assert(match_waiting("Joe", &off) == 0 && off == 1 && match_waiting("Bob", &off) == 0 && off == 0);
    id_of("Joe", id); assert(!match_move(id, 0, 0, "e2e4")); assert(match_answer(id, 1) && !match_answer(id, 0));
    assert(match_get(id, &M) && !strcmp(M.name[0], "Bob") && match_turn(&M) == 0);
    assert(!match_move(id, 1, 0, "e7e5") && !match_move(id, 0, 1, "e2e4") && !match_move(id, 0, 0, "e2e5"));
    for (i = 0; i < 4; i++) assert(match_move(id, i & 1, i, MATE[i]) == 1);
    assert(match_get(id, &M) && M.state == MATCH_DONE && M.winner == 1 && M.why == OVER_MATE && M.points == 10 && total("Joe") == 10 && total("Bob") == 0);
    assert(!match_end(id, 0, WHY_RESIGNED) && total("Bob") == 0); assert(match_waiting("Bob", &off) == 1);
    match_seen(id, 0); assert(match_waiting("Bob", &off) == 0 && match_waiting("Joe", &off) == 1); match_seen(id, 1); assert(!match_get(id, &M));
    /* a quick resignation is worth nothing */
    match_offer("Bob", "Joe", 0); id_of("Joe", id); assert(match_get(id, &M) && !strcmp(M.name[0], "Joe")); match_answer(id, 1); assert(match_end(id, 1, WHY_RESIGNED) && match_get(id, &M) && !M.points && total("Bob") == 0);
    match_rename("Joe", "Joseph"); assert(match_has("Joseph") && !match_has("Joe"));
    /* eight nodes, each in its own match, all at once: nothing lost */
    for (i = 0; i < 8; i++) { char a[8], b[8]; sprintf(a, "a%d", i); sprintf(b, "b%d", i); if (!fork()) { static const char *SH[] = { "g1f3 ", "g8f6 ", "f3g1 ", "f6g8 " };
        match_offer(a, b, 1); id_of(b, id); match_answer(id, 1); for (k = 0; k < 6; k++) { char u[6]; memcpy(u, SH[k % 4], 4); u[4] = 0; if (!match_move(id, k & 1, k, u)) _exit(1); here_beat(a, id); } _exit(0); } }
    for (i = 0; i < 8; i++) { int st; wait(&st); assert(WIFEXITED(st) && !WEXITSTATUS(st)); }
    for (i = 0; i < 8; i++) { char a[8]; sprintf(a, "a%d", i); id_of(a, id); assert(match_get(id, &M) && strlen(M.moves) == 30); assert(here_is(a, NULL, 0)); here_gone(a); assert(!here_is(a, NULL, 0)); }
    puts("matches: all good");
    return 0;
}
