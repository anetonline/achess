/* ANetCHESS -- the matches page.  See lobby.h. */
#include "lobby.h"
#include "hot.h"
#include "match.h"
#include "names.h"
#include "play.h"
#include "snd.h"
#include "ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define ROWS 14
static const char *s_me;
static int tick(void) { static int n; return match_changed() || ++n % 5 == 0; }      /* every 5 s in any case: who's here */

/* a yes or no page */
static int choose(const char *title, const char *line, const char *line2, const char *a, int ka, const char *b, int kb)
{
    int k;
    ui_page(title);
    scr_center(8, line, ATTR(WHITE, BLACK)); scr_center(10, line2, ATTR(GRAY, BLACK));
    hot(38 - (int)strlen(a), 14, a, ka, ATTR(YELLOW, BLUE)); hot(43, 14, b, kb, ATTR(YELLOW, BLUE));
    ui_footer("Press the letter, or click   ~Esc back"); scr_flush();
    do k = ui_key(IDLE_MS); while (k != ka && k != kb && k != KEY_ESC && k != KEY_NONE);
    return k;
}
typedef struct { char name[64]; int here; } Who;
static int by_name(const void *a, const void *b)
{
    const Who *x = a, *y = b;
    const char *p = x->name, *q = y->name;
    if (x->here != y->here) return y->here - x->here;
    for (; *p && *q; p++, q++) { int c = *p >= 'A' && *p <= 'Z' ? *p + 32 : *p, d = *q >= 'A' && *q <= 'Z' ? *q + 32 : *q; if (c != d) return c - d; }
    return *p - *q;
}
static int pick_player(char *out)
{
    enum { MANY = 1000 };
    char (*n)[64] = malloc(MANY * 64);
    Who *w = malloc(MANY * sizeof *w);
    int i, c = 0, k, sel = 0, top = 0, got = 0;
    if (n && w) {
        int all = names_list(n, MANY);
        for (i = 0; i < all; i++) if (strcmp(n[i], s_me)) { snprintf(w[c].name, sizeof w[c].name, "%s", n[i]); w[c].here = here_is(n[i], NULL, 0); c++; }
        qsort(w, (size_t)c, sizeof *w, by_name);
        while (!got) {
            ui_page(" WHO DO YOU WANT TO PLAY? ");
            if (sel < top) top = sel;
            if (sel >= top + 17) top = sel - 16;
            for (i = 0; i < 17 && top + i < c; i++) {
                char b[80];
                snprintf(b, sizeof b, "  %-44.44s", w[top + i].name);
                ui_word(16, 4 + i, b, 46, 0, top + i == sel); hot_area(16, 4 + i, 46, 1, 500 + top + i);
                if (w[top + i].here) scr_put(63, 4 + i, "here now", ATTR(LGREEN, BLACK));
            }
            if (!c) { scr_center(9, "Nobody else has been in here yet.", ATTR(GRAY, BLACK)); scr_center(11, "Tell a friend on this BBS to look in, then challenge them.", ATTR(GRAY, BLACK)); }
            ui_footer(c ? "~Up/~Down, or a first letter   ~Enter chooses   ~Esc back" : "~Esc back"); scr_flush();
            k = ui_key(IDLE_MS);
            if (k == KEY_NONE || k == KEY_ESC || (!c && k == 'Q')) break;
            if (k == KEY_UP && sel) sel--;
            else if (k == KEY_DOWN && sel < c - 1) sel++;
            else if (k == KEY_ENTER && c) got = 1;
            else if (k >= 500 && k < 500 + c) { sel = k - 500; got = 1; }
            else if (k > 32 && k < 127 && c) { for (i = 1; i <= c; i++) { char f = w[(sel + i) % c].name[0]; if ((f >= 'a' && f <= 'z' ? f - 32 : f) == k) { sel = (sel + i) % c; break; } } }
        }
        if (got) strcpy(out, w[sel].name);
    }
    free(n); free(w);
    return got;
}
static void challenge(char *said, size_t n)
{
    char who[64], b[120];
    int k, r;
    if (!pick_player(who)) return;
    snprintf(b, sizeof b, "Challenge %s", who);
    k = choose(" A NEW MATCH ", b, "Which side will you play? White moves first.", "  White  ", 'W', "  Black  ", 'B');
    if (k != 'W' && k != 'B') return;
    r = match_offer(s_me, who, k == 'W');
    snprintf(said, n, r > 0 ? here_is(who, NULL, 0) ? "%s is here now and will see it in a moment." : "%s will see it on the next visit." : r < 0 ? "You already have a match with %s." : "That didn't work. Try again in a moment.", who);
    snd_sfx(r > 0 ? SFX_START : SFX_BAD);
}
static const char *ago(long long since)
{
    static char b[24];
    long long s = (long long)time(NULL) - since;
    if (s < 0) s = 0;
    if (s < 3600) snprintf(b, sizeof b, "%lld min", s / 60); else if (s < 172800) snprintf(b, sizeof b, "%lld hours", s / 3600); else snprintf(b, sizeof b, "%lld days", s / 86400);
    return b;
}
void lobby(const char *player)
{
    char said[120] = "", at[32] = "";
    int sel = 0;
    uint64_t idle = term_now();
    s_me = player;
    while (term_online() && term_now() - idle < IDLE_MS) {
        Match *m;
        int n = match_list(player, &m), i, k, go = 0;
        if (at[0]) for (i = 0; i < n; i++) if (!strcmp(m[i].id, at)) sel = i;      /* the light stays on the same match */
        if (sel >= n) sel = n ? n - 1 : 0;
        ui_page(" MATCHES ");
        scr_put(5, 3, "Opponent                    You are   Move   Last move", ATTR(LCYAN, BLACK));
        for (i = 0; i < n && i < ROWS; i++) {
            const Match *a = &m[i];
            int me = match_mine(a, player), moves = 0, here = here_is(a->name[!me], NULL, 0), mine = a->state == MATCH_DONE || (a->state == MATCH_OFFERED ? a->asker != me : match_turn(a) == me);
            const char *p, *what = a->state == MATCH_DONE ? a->winner == 2 ? "A draw" : a->winner == me ? "You won!" : "You lost" : a->state == MATCH_OFFERED ? a->asker == me ? "Not answered" : "Challenge!" : match_turn(a) == me ? "Your move" : "Their move";
            char b[100];
            for (p = a->moves; *p; p++) moves += *p == ' ';
            snprintf(b, sizeof b, " %-26.26s  %-7s  %4d   %-10s  %-12s", a->name[!me], me ? "Black" : "White", moves / 2 + 1, ago(a->since), what);
            ui_word(4, 5 + i, b, 69, 0, i == sel); hot_area(4, 5 + i, 69, 1, 500 + i);
            if (i != sel && mine) scr_put(60, 5 + i, what, ATTR(YELLOW, BLACK));
            if (here) scr_put(74, 5 + i, "here", ATTR(LGREEN, BLACK));
        }
        if (!n) { scr_center(8, "No matches yet. Press N to challenge somebody on this BBS.", ATTR(GRAY, BLACK)); scr_center(10, "Both here? You'll see each other's moves at once.", ATTR(GRAY, BLACK)); scr_center(11, "If not, make your move and look in again tomorrow.", ATTR(GRAY, BLACK)); }
        scr_center(20, said, ATTR(LGREEN, BLACK));
        scr_center(22, "A win is worth 40 points and a draw 15, in games of 10 moves or more.", ATTR(DGRAY, BLACK));
        ui_footer(n ? "~Up/~Down   ~Enter opens it   ~New match   ~Q back" : "~New match   ~Q back"); scr_flush();
        g_ui_tick = tick;
        k = ui_key(IDLE_MS);
        if (k != KEY_TICK) { idle = term_now(); said[0] = 0; }
        if (k == KEY_NONE || k == 'Q' || k == KEY_ESC) { free(m); return; }
        if (k == KEY_UP && sel) sel--;
        else if (k == KEY_DOWN && sel < n - 1 && sel < ROWS - 1) sel++;
        else if (k == KEY_ENTER && n) go = 1;
        else if (k >= 500 && k < 500 + n) { sel = k - 500; go = 1; }
        snprintf(at, sizeof at, "%s", n ? m[sel].id : "");
        if (k == 'N') challenge(said, sizeof said);
        if (go) {
            const Match *a = &m[sel];
            int me = match_mine(a, player);
            char b[120];
            snd_sfx(SFX_SELECT);
            if (a->state != MATCH_OFFERED) play_match(a->id);
            else if (a->asker == me) {
                snprintf(b, sizeof b, "%s hasn't answered yet.", a->name[!me]);
                if (choose(" YOUR CHALLENGE ", b, "Take it back?", "  Yes  ", 'Y', "  No  ", 'N') == 'Y') match_answer(a->id, 0);
            } else {
                snprintf(b, sizeof b, "%s challenges you!", a->name[!me]);
                k = choose(" A CHALLENGE ", b, me ? "You'd play Black, and they move first." : "You'd play White, and you move first.", "  Accept  ", 'A', "  Decline  ", 'D');
                if (k == 'A' && match_answer(a->id, 1)) play_match(a->id);
                else if (k == 'D') match_answer(a->id, 0);
            }
        }
        free(m);
    }
}
