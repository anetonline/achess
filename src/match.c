/* ANetCHESS -- matches between two callers.  See match.h. */
#include "match.h"
#include "files.h"
#include "points.h"
#include "rules.h"
#include "term.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#define PATH "data/matches.dat"
#define LOCK "data/matches.lock"
#define HERE "data/online.dat"
#define HERE_LOCK "data/online.lock"
#define OLD "local_games.dat"
#define DAY 86400LL

/* ---- the file: a line each, tabs between ---- */
static void put(FILE *f, const Match *m)
{
    fprintf(f, "%s\t%s\t%s\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%lld\t%s\t%s\t%s\t%s\n", m->id, m->name[0], m->name[1], m->state, m->asker, m->winner, m->why, m->points, m->draw,
            m->seen[0], m->seen[1], m->since, m->start, m->say[0], m->say[1], m->moves);
}
static int take(char *line, Match *m)
{
    char *f[16], *p = line;
    int n = 0;
    line[strcspn(line, "\r\n")] = 0;
    for (;;) { f[n++] = p; if (n == 16 || !(p = strchr(p, '\t'))) break; *p++ = 0; }
    if (n < 16 || !f[0][0] || !f[1][0] || !f[2][0]) return 0;
    memset(m, 0, sizeof *m - sizeof m->moves);
    snprintf(m->id, sizeof m->id, "%.31s", f[0]); snprintf(m->name[0], sizeof m->name[0], "%.63s", f[1]); snprintf(m->name[1], sizeof m->name[1], "%.63s", f[2]);
    m->state = atoi(f[3]); m->asker = atoi(f[4]) == 1; m->winner = atoi(f[5]); m->why = atoi(f[6]); m->points = atoi(f[7]); m->draw = atoi(f[8]); m->seen[0] = atoi(f[9]); m->seen[1] = atoi(f[10]); m->since = atoll(f[11]);
    snprintf(m->start, sizeof m->start, "%.127s", f[12]); snprintf(m->say[0], MATCH_SAY, "%.63s", f[13]); snprintf(m->say[1], MATCH_SAY, "%.63s", f[14]);
    snprintf(m->moves, sizeof m->moves, "%.11199s", f[15]);
    return m->state >= MATCH_OFFERED && m->state <= MATCH_DONE && m->winner >= 0 && m->winner <= 2;
}
static Match *load(int *n)
{
    static char line[MATCH_MOVES + 700];
    int cap = 16;
    Match *a = malloc(sizeof *a * (size_t)cap);
    FILE *f = a ? fopen(PATH, "r") : NULL;
    *n = 0;
    while (f && *n < MATCH_MAX && fgets(line, sizeof line, f)) {
        if (*n == cap) { Match *b = realloc(a, sizeof *a * (size_t)(cap * 2)); if (!b) break; a = b; cap *= 2; }
        *n += take(line, &a[*n]);
    }
    if (f) fclose(f);
    return a;
}
static int store(const Match *a, int n)
{
    FILE *f = fopen(PATH ".tmp", "w");
    long long now = (long long)time(NULL);
    int i, ok;
    if (!f) return 0;
    for (i = 0; i < n; i++) {                               /* what's over and known, or was never answered, goes */
        if (a[i].state == MATCH_DONE && ((a[i].seen[0] && a[i].seen[1]) || now - a[i].since > 30 * DAY)) continue;
        if (a[i].state == MATCH_OFFERED && now - a[i].since > 30 * DAY) continue;
        put(f, &a[i]);
    }
    ok = !ferror(f);
    if (fclose(f) || !ok) { remove(PATH ".tmp"); return 0; }
    return replace_file(PATH ".tmp", PATH);
}
static Match *find(Match *a, int n, const char *id) { int i; for (i = 0; i < n; i++) if (!strcmp(a[i].id, id)) return &a[i]; return NULL; }

/* a change to one match, with nobody else in between */
typedef struct { void *lock; Match *all, *m; int n; } Edit;
static int edit(Edit *e, const char *id)
{
    memset(e, 0, sizeof *e);
    if (!(e->lock = lock_file(LOCK))) return 0;
    e->all = load(&e->n);
    if (e->all && (!id || (e->m = find(e->all, e->n, id)))) return 1;
    free(e->all); unlock_file(e->lock);
    return 0;
}
static int done(Edit *e, int save) { int ok = !save || store(e->all, e->n); free(e->all); unlock_file(e->lock); return save && ok; }

int match_changed(void)
{
    static long long size = -1, when = -1;
    static long serial;
    struct stat st;
    long long s = 0, w = 0;
    int now;
    if (!stat(PATH, &st)) { s = (long long)st.st_size; w = (long long)st.st_mtime; }
    now = s != size || w != when;
    /* two changes within the clock's second and of one length would look alike: look again for a moment after each */
    if (now) serial = 3; else if (serial > 0) { serial--; now = 1; }
    size = s; when = w;
    return now;
}
int match_get(const char *id, Match *m)
{
    int n, ok = 0;
    Match *a = load(&n), *p = a ? find(a, n, id) : NULL;
    if (p) { *m = *p; ok = 1; }
    free(a);
    return ok;
}
int match_mine(const Match *m, const char *player) { return !strcmp(m->name[0], player) ? 0 : !strcmp(m->name[1], player) ? 1 : -1; }
static int plies(const Match *m) { int n = 0; const char *p; for (p = m->moves; *p; p++) n += *p == ' '; return n; }
int match_turn(const Match *m)
{
    const char *p = strchr(m->start, ' ');
    return (plies(m) + (p && p[1] == 'b')) & 1;
}
int match_game(const Match *m, ChessGame *g)
{
    const char *p = m->moves;
    if (m->start[0]) { if (!chess_load_fen(g, m->start)) return 0; } else chess_init(g);
    while (*p) {
        char u[8];
        int n = (int)strcspn(p, " ");
        if (n > 5) return 0;
        memcpy(u, p, (size_t)n); u[n] = 0;
        if (n && !move_play(g, u)) return 0;
        p += n; while (*p == ' ') p++;
    }
    return 1;
}
/* what they'd want to see first */
static int rank(const Match *m, const char *player)
{
    int me = match_mine(m, player);
    if (m->state == MATCH_DONE) return 0;
    if (m->state == MATCH_OFFERED) return m->asker == me ? 4 : 1;
    return match_turn(m) == me ? 2 : 3;
}
int match_list(const char *player, Match **all)
{
    int n, i, j, k = 0;
    Match *a = load(&n), t;
    *all = a;
    if (!a) return 0;
    for (i = 0; i < n; i++) { int me = match_mine(&a[i], player); if (me >= 0 && !(a[i].state == MATCH_DONE && a[i].seen[me])) { if (k != i) a[k] = a[i]; k++; } }
    for (i = 1; i < k; i++) for (j = i; j > 0 && rank(&a[j], player) < rank(&a[j - 1], player); j--) { t = a[j]; a[j] = a[j - 1]; a[j - 1] = t; }
    return k;
}
int match_waiting(const char *player, int *offers)
{
    Match *a;
    int n = match_list(player, &a), i, w = 0;
    *offers = 0;
    for (i = 0; i < n; i++) { int r = rank(&a[i], player); if (r == 1) ++*offers; else if (r == 0 || r == 2) w++; }
    free(a);
    return w;
}
int match_offer(const char *from, const char *to, int white)
{
    Edit e;
    Match *b, *m;
    int i;
    static unsigned serial;
    if (!strcmp(from, to) || !edit(&e, NULL)) return 0;
    for (i = 0; i < e.n; i++) if (e.all[i].state != MATCH_DONE && match_mine(&e.all[i], from) >= 0 && match_mine(&e.all[i], to) >= 0) { done(&e, 0); return -1; }
    if (e.n >= MATCH_MAX || !(b = realloc(e.all, sizeof *b * (size_t)(e.n + 1)))) { done(&e, 0); return 0; }
    e.all = b; m = &b[e.n++];
    memset(m, 0, sizeof *m);
do snprintf(m->id, sizeof m->id, "m%08llx%04x", (unsigned long long)time(NULL) & 0xffffffffULL, ((unsigned)term_now() + ++serial) & 0xffff); while (find(e.all, e.n - 1, m->id));
    snprintf(m->name[!white], sizeof m->name[0], "%s", from); snprintf(m->name[white], sizeof m->name[0], "%s", to);
    m->asker = !white; m->draw = -1; m->since = (long long)time(NULL);
    return done(&e, 1);
}
int match_answer(const char *id, int yes)
{
    Edit e;
    if (!edit(&e, id)) return 0;
    if (e.m->state != MATCH_OFFERED) { done(&e, 0); return 0; }
    if (yes) { e.m->state = MATCH_ON; e.m->since = (long long)time(NULL); }
    else { *e.m = e.all[e.n - 1]; e.n--; }
    return done(&e, 1);
}
/* how it ended goes in once, and so do its points */
static void finish(Match *m, int winner, int why)
{
    m->state = MATCH_DONE; m->winner = winner; m->why = why; m->draw = -1; m->since = (long long)time(NULL); m->seen[0] = m->seen[1] = 0;
    if (plies(m) < MATCH_POINTS_PLIES && !m->start[0]) m->points = why == OVER_MATE ? POINTS_MATCH_QUICK : 0;
    else m->points = winner == 2 ? POINTS_MATCH_DRAW : POINTS_MATCH_WIN;
    if (m->points) points_match(m->name[0], m->name[1], winner, m->points);
}
int match_move(const char *id, int side, int ply, const char *uci)
{
    Edit e;
    ChessGame *g;
    int over, ok = 0;
    if (!edit(&e, id)) return 0;
    g = malloc(sizeof *g);
    if (g && e.m->state == MATCH_ON && plies(e.m) == ply && match_turn(e.m) == side && strlen(e.m->moves) + strlen(uci) + 2 < MATCH_MOVES && match_game(e.m, g) && move_play(g, uci)) {
        strcat(e.m->moves, uci); strcat(e.m->moves, " ");
        e.m->since = (long long)time(NULL); if (e.m->draw != side) e.m->draw = -1;
        over = game_over(g);
        if (over) finish(e.m, over == OVER_MATE ? side : 2, over);
        ok = 1;
    }
    free(g);
    return done(&e, ok);
}
int match_end(const char *id, int winner, int why)
{
    Edit e;
    if (!edit(&e, id)) return 0;
    if (e.m->state != MATCH_ON) { done(&e, 0); return 0; }
    finish(e.m, winner, why);
    return done(&e, 1);
}
int match_draw(const char *id, int side)
{
    Edit e;
    if (!edit(&e, id)) return 0;
    if (e.m->state != MATCH_ON) { done(&e, 0); return 0; }
    e.m->draw = side;
    return done(&e, 1);
}
int match_say(const char *id, int side, const char *text)
{
    Edit e;
    char *p;
    if (!edit(&e, id)) return 0;
    snprintf(e.m->say[side], MATCH_SAY, "%.63s", text);
    for (p = e.m->say[side]; *p; p++) if ((unsigned char)*p < 32) *p = ' ';
    return done(&e, 1);
}
int match_seen(const char *id, int side)
{
    Edit e;
    if (!edit(&e, id)) return 0;
    e.m->seen[side] = 1;
    return done(&e, 1);
}
int match_has(const char *player)
{
    int n, i, hit = 0;
    Match *a = load(&n);
    for (i = 0; a && i < n; i++) hit |= match_mine(&a[i], player) >= 0;
    free(a);
    return hit;
}
void match_rename(const char *from, const char *to)
{
    Edit e;
    int i, k;
    if (!edit(&e, NULL)) return;
    for (i = 0; i < e.n; i++) for (k = 0; k < 2; k++) if (!strcmp(e.all[i].name[k], from)) snprintf(e.all[i].name[k], sizeof e.all[i].name[k], "%s", to);
    done(&e, 1);
}

/* ---- 2.x kept every match ever in local_games.dat, and which had their points in hub_credited.dat ---- */
static int credited(const char *id)
{
    FILE *f = fopen(POINTS_CREDITED, "r");
    char line[96];
    int hit = 0;
    if (!f) return 0;
    while (!hit && fgets(line, sizeof line, f)) { line[strcspn(line, "\r\n")] = 0; hit = !strncmp(line, "L:", 2) && !strcmp(line + 2, id); }
    fclose(f);
    return hit;
}
static void bring(Edit *e, const Match *m, int completed, int winner, const char *fen)
{
    Match *b;
    ChessGame *g;
    int over;
    if (!m->id[0] || !m->name[0][0] || !m->name[1][0]) return;
    if (completed) { if (!credited(m->id)) points_match(m->name[0], m->name[1], winner, winner == 2 ? POINTS_MATCH_DRAW : POINTS_MATCH_WIN); return; }      /* known to both long ago */
    if (find(e->all, e->n, m->id) || e->n >= MATCH_MAX || !(b = realloc(e->all, sizeof *b * (size_t)(e->n + 1)))) return;
    e->all = b; b += e->n;
    *b = *m; b->state = MATCH_ON; b->draw = -1; b->since = (long long)time(NULL);
    snprintf(b->start, sizeof b->start, "%s", fen);
    if (!(g = malloc(sizeof *g))) return;
    if (chess_load_fen(g, fen)) {
        e->n++;
        over = game_over(g);                                /* 2.x didn't say so until the loser came by */
        if (over) finish(b, over == OVER_MATE ? g->turn == CHESS_WHITE : 2, over);
    }
    free(g);
}
void match_import(void)
{
    FILE *f = fopen(OLD, "r");
    char line[512], fen[CHESS_FEN_MAX] = "";
    Edit e;
    Match m;
    int completed = 0, winner = 2, any = 0;
    if (!f) return;
    if (!edit(&e, NULL)) { fclose(f); return; }
    fclose(f); f = fopen(OLD, "r");                         /* another node may have done it while we waited */
    if (!f) { done(&e, 0); return; }
    memset(&m, 0, sizeof m);
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!strncmp(line, "game_id=", 8)) {
            if (any) bring(&e, &m, completed, winner, fen);
            memset(&m, 0, sizeof m); fen[0] = 0; completed = 0; winner = 2; any = 1;
            snprintf(m.id, sizeof m.id, "%.31s", line + 8);
        } else if (!strncmp(line, "white_player=", 13)) snprintf(m.name[0], sizeof m.name[0], "%.63s", line + 13);
        else if (!strncmp(line, "black_player=", 13)) snprintf(m.name[1], sizeof m.name[1], "%.63s", line + 13);
        else if (!strncmp(line, "fen=", 4)) snprintf(fen, sizeof fen, "%.127s", line + 4);
        else if (!strncmp(line, "status=", 7)) completed = !strcmp(line + 7, "COMPLETED");
        else if (!strncmp(line, "result=", 7)) winner = !strcmp(line + 7, "WHITE_WINS") ? 0 : !strcmp(line + 7, "BLACK_WINS") ? 1 : 2;
    }
    if (any) bring(&e, &m, completed, winner, fen);
    fclose(f);
    { int n = e.n; Match *a = e.all; if (store(a, n)) { remove(OLD ".done"); rename(OLD, OLD ".done"); } free(a); unlock_file(e.lock); }
}

/* ---- who is here ---- */
typedef struct { char name[64], where[32]; long long at; } Here;
static int here_load(Here *h, int max)
{
    FILE *f = fopen(HERE, "r");
    char line[200];
    long long now = (long long)time(NULL);
    int n = 0;
    if (!f) return 0;
    while (n < max && fgets(line, sizeof line, f)) {
        char *a = strchr(line, '\t'), *b = a ? strchr(a + 1, '\t') : NULL;
        line[strcspn(line, "\r\n")] = 0;
        if (!b) continue;
        *a++ = 0; *b++ = 0;
        h[n].at = atoll(line); snprintf(h[n].where, sizeof h[n].where, "%.31s", a); snprintf(h[n].name, sizeof h[n].name, "%.63s", b);
        if (now - h[n].at < 60 && now >= h[n].at - 5) n++;
    }
    fclose(f);
    return n;
}
static void here_put(const char *player, const char *where)      /* where NULL: gone */
{
    Here h[128];
    void *l = lock_file(HERE_LOCK);
    FILE *f;
    int n, i;
    if (!l) return;
    n = here_load(h, 127);
    for (i = 0; i < n; i++) if (!strcmp(h[i].name, player)) { h[i--] = h[n - 1]; n--; }
    if (where) { snprintf(h[n].name, sizeof h[n].name, "%.63s", player); snprintf(h[n].where, sizeof h[n].where, "%.31s", where); h[n++].at = (long long)time(NULL); }
    if ((f = fopen(HERE ".tmp", "w"))) {
        for (i = 0; i < n; i++) fprintf(f, "%lld\t%s\t%s\n", h[i].at, h[i].where, h[i].name);
        if (fclose(f)) remove(HERE ".tmp"); else replace_file(HERE ".tmp", HERE);
    }
    unlock_file(l);
}
void here_beat(const char *player, const char *where)
{
    static uint64_t next;
    static char was[32] = "?";
    if (term_now() < next && !strcmp(was, where)) return;
    next = term_now() + 20000; snprintf(was, sizeof was, "%.31s", where);
    here_put(player, where);
}
void here_gone(const char *player) { here_put(player, NULL); }
int here_is(const char *player, char *where, int n)
{
    Here h[128];
    int i, k = here_load(h, 128);
    for (i = 0; i < k; i++) if (!strcmp(h[i].name, player)) { if (where) snprintf(where, (size_t)n, "%s", h[i].where); return 1; }
    return 0;
}
