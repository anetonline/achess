/* ANetCHESS -- the leaderboards: this BBS beside all of them. */
#include "daily.h"
#include "hot.h"
#include "play.h"
#include "points.h"
#include "scorehub.h"
#include "snd.h"
#include "ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define ROWS 13
typedef struct { char name[64]; long score; } Row;
static int s_board;
/* the hub's answer comes in by itself, from the sync running beside us */
static long file_sum(void) { HubRow r[ROWS]; long age, s = 0; int i, n = hub_board(s_board == 0 ? HUB_CAREER : s_board == 1 ? HUB_BESTDAY : HUB_TODAY, r, ROWS, &age); for (i = 0; i < n; i++) s = s * 31 + r[i].score + r[i].player[0]; return s + n + (age >= 0); }
static long s_sum;
static int tick(void) { long n = file_sum(); int c = n != s_sum; s_sum = n; return c; }
static int by_score(const void *a, const void *b) { long x = ((const Row *)a)->score, y = ((const Row *)b)->score; return x < y ? 1 : x > y ? -1 : strcmp(((const Row *)a)->name, ((const Row *)b)->name); }

static int here(Row *out, const char *player, char *line, size_t cap)      /* this BBS's; line: how the player is doing */
{
    int n = 0, i, k;
    if (s_board == 2) {
        DailyRow *r = malloc(sizeof *r * ROWS), me;
        n = r ? daily_board(daily_today(), r, ROWS) : 0;
        for (i = 0; i < n; i++) { snprintf(out[i].name, sizeof out[i].name, "%s", r[i].name); out[i].score = r[i].score; }
        free(r);
        daily_get(player, daily_today(), &me);
        if (me.step < PUZZLES) snprintf(line, cap, "Three quick mates wait for you: Daily Challenge in the main menu.");
        else if (me.streak > 1) snprintf(line, cap, "You solved %d of %d for %ld points. %d days in a row!", me.solved, PUZZLES, me.score, me.streak);
        else snprintf(line, cap, "You solved %d of %d for %ld points. Come back tomorrow for three more.", me.solved, PUZZLES, me.score);
        return n;
    }
    {
        PointsRow *r = malloc(sizeof *r * 1024);
        Row *all = malloc(sizeof *all * 1024);
        k = r && all ? points_load(r, 1024) : 0;
        snprintf(line, cap, "Win a game for points and you're on the board.");
        for (i = 0; i < k; i++) {
            long v = s_board ? r[i].best : r[i].total;
            if (!strcmp(r[i].name, player)) snprintf(line, cap, "You: %ld points. Won %ld, drew %ld, lost %ld. Best day: %ld.", r[i].total, r[i].wins, r[i].draws, r[i].losses, r[i].best);
            if (v > 0) { snprintf(all[n].name, sizeof all[n].name, "%s", r[i].name); all[n++].score = v; }
        }
        if (n) qsort(all, (size_t)n, sizeof *all, by_score);
        if (n > ROWS) n = ROWS;
        if (n) memcpy(out, all, sizeof *all * (size_t)n);
        free(r); free(all);
    }
    return n;
}
void leaders(const char *player, int board)
{
    static const char *const TAB[] = { " Career ", " Best day ", " Daily Challenge " }, *const ABOUT[] = { "All the points a player has ever won.", "The most points won in one day.", "Today's three mates. They change at midnight UTC." };
    static const char *const BOARD[] = { HUB_CAREER, HUB_BESTDAY, HUB_TODAY };
    s_board = board;
    hub_spawn_sync();                                       /* what's new, in the background */
    for (;;) {
        Row a[ROWS];
        HubRow h[ROWS];
        char line[120];
        long age;
        int n, i, x = 21, k;
        ui_page(" LEADERS ");
        for (i = 0; i < 3; i++) { int w = (int)strlen(TAB[i]); ui_word(x, 3, TAB[i], w, 2, i == s_board); hot_area(x, 3, w, 1, "CBD"[i]); x += w + 2; }
        scr_center(4, ABOUT[s_board], ATTR(DGRAY, BLACK));
        scr_put(3, 6, "THIS BBS", ATTR(LCYAN, BLACK)); scr_put(34, 6, "ALL BBSES", ATTR(LCYAN, BLACK));
        for (i = 0; i < 28; i++) scr_putc(3 + i, 7, 0xC4, ATTR(DGRAY, BLACK));
        for (i = 0; i < 45; i++) scr_putc(34 + i, 7, 0xC4, ATTR(DGRAY, BLACK));
        n = here(a, player, line, sizeof line);
        for (i = 0; i < n; i++) {
            scr_printf(2, 8 + i, ATTR(DGRAY, BLACK), "%3d", i + 1); scr_printf(6, 8 + i, ATTR(strcmp(a[i].name, player) ? WHITE : YELLOW, BLACK), "%.16s", a[i].name);
            scr_printf(23, 8 + i, ATTR(LGREEN, BLACK), "%8ld", a[i].score);
        }
        if (!n) { scr_put(3, 9, "Nobody yet.", ATTR(GRAY, BLACK)); scr_put(3, 10, "The top spot is free.", ATTR(GRAY, BLACK)); }
        s_sum = file_sum();
        n = hub_board(BOARD[s_board], h, ROWS, &age);
        for (i = 0; i < n; i++) {
            scr_printf(34, 8 + i, ATTR(DGRAY, BLACK), "%2d", i + 1); scr_printf(37, 8 + i, ATTR(strcmp(h[i].player, player) ? WHITE : YELLOW, BLACK), "%.14s", h[i].player);
            scr_printf(52, 8 + i, ATTR(LGREEN, BLACK), "%8ld", h[i].score); scr_printf(62, 8 + i, ATTR(GRAY, BLACK), "%.17s", h[i].bbs);
        }
        if (!hub_enabled()) { scr_put(34, 9, "Score sharing isn't set up on this BBS.", ATTR(GRAY, BLACK)); scr_put(34, 10, "The sysop can turn it on.", ATTR(DGRAY, BLACK)); }
        else if (!n) scr_put(34, 9, age < 0 ? "Nothing from the hub yet." : "Nobody has shared a score yet.", ATTR(GRAY, BLACK));
        else if (age > 86400) scr_printf(46, 6, ATTR(DGRAY, BLACK), "(%ld day%s old)", age / 86400, age >= 172800 ? "s" : "");
        scr_center(22, line, ATTR(YELLOW, BLACK));
        ui_footer("~Left/~Right board   ~Q back"); scr_flush();
        g_ui_tick = tick;
        k = ui_key(IDLE_MS);
        if (k == KEY_TICK) continue;
        if (k == KEY_LEFT || k == KEY_RIGHT) s_board = (s_board + (k == KEY_LEFT ? 2 : 1)) % 3;
        else if (k == 'C' || k == 'B' || k == 'D') s_board = k == 'C' ? 0 : k == 'B' ? 1 : 2;
        else return;
        snd_sfx(SFX_SELECT);
    }
}
