/* ANetCHESS -- unfinished games.  See saves.h. */
#include "saves.h"
#include "files.h"
#include "rules.h"
#include "brain.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <process.h>
#define getpid _getpid
#define strcasecmp _stricmp
#else
#include <strings.h>
#include <unistd.h>
#endif
const char *const LEVEL_NAME[] = { "Rookie", "Easy", "Medium", "Hard", "Expert", "Master" };

static void path_of(const char *player, char *out, size_t n)       /* the same names 2.x used */
{
    char safe[64];
    size_t i = 0;
    for (; *player && i + 1 < sizeof safe; player++) {
        char c = *player;
        safe[i++] = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' ? c : '_';
    }
    safe[i] = 0;
    snprintf(out, n, "saves/%s.save", i ? safe : "player");
}
/* Whose save it is: the session that began or went on with the game last has
 * its mark in the file.  An older one (a dropped line that lingers, another
 * node) finds a mark that isn't its own: it can't write over the newer game,
 * nor be paid for it. */
#define LOCK "data/saves.lock"
static char s_mark[48];
static int s_fresh;                                         /* a new game: its first save replaces what is there */
static int mark_read(const char *path, char *out, size_t n) /* 0: no save */
{
    static char line[256];
    int start = 1;
    FILE *f = fopen(path, "r");
    out[0] = 0;
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) {
        int whole = strchr(line, '\n') != NULL;
        line[strcspn(line, "\r\n")] = 0;
        if (start && !strncmp(line, "mark=", 5)) { snprintf(out, n, "%.40s", line + 5); break; }
        start = whole;
    }
    fclose(f);
    return 1;
}
static void mark_new(char *out, size_t n)
{
    static unsigned count;
    snprintf(out, n, "%lx-%lx-%lx-%x", (unsigned long)time(NULL), (unsigned long)clock(), (unsigned long)getpid(), ++count);
}
static int mine(const char *path)
{
    char m[48];
    return s_fresh || (mark_read(path, m, sizeof m) && !strcmp(m, s_mark));
}
static int put(const char *player, const ChessGame *g, const GameInfo *info, const char *mark)
{
    char path[128], tmp[160], fen[CHESS_FEN_MAX], u[6];
    FILE *f;
    int i, ok;
    make_dir("saves");
    path_of(player, path, sizeof path); snprintf(tmp, sizeof tmp, "%s.%d.tmp", path, (int)getpid());
    if (!(f = fopen(tmp, "w"))) return 0;
    chess_generate_fen(g, fen, sizeof fen);
    fprintf(f, "fen=%s\nmode=%s\nplayer_color=%c\ndifficulty=%s\npractice=%d\n", fen, info->mode == MODE_COMPUTER ? "computer" : "pvp", info->me, LEVEL_NAME[info->level], info->practice);
    fprintf(f, "mark=%s\n", mark);
    if (info->start[0]) fprintf(f, "start=%s\n", info->start);
    fprintf(f, "moves=");
    for (i = 0; i < g->history_len; i++) { move_uci(&g->history[i].move, u); fprintf(f, "%s ", u); }
    fprintf(f, "\nend=1\n");
    ok = !ferror(f);
    if (fclose(f) || !ok) { remove(tmp); return 0; }
    return replace_file(tmp, path);
}
void save_fresh(void) { s_fresh = 1; }
int save_put(const char *player, const ChessGame *g, const GameInfo *info)
{
    char path[128], m[48];
    void *l = lock_file(LOCK);
    int ok = 0;
    if (!l) return 0;
    path_of(player, path, sizeof path);
    if (!mine(path)) ok = -1;
    else {
        if (s_fresh) mark_new(m, sizeof m); else snprintf(m, sizeof m, "%s", s_mark);
        if ((ok = put(player, g, info, m)) != 0) { snprintf(s_mark, sizeof s_mark, "%s", m); s_fresh = 0; }
    }
    unlock_file(l);
    return ok;
}
int save_take(const char *player, ChessGame *g, GameInfo *info)
{
    char path[128], m[48];
    void *l = lock_file(LOCK);
    int ok = 0;
    if (!l) return 0;
    path_of(player, path, sizeof path);
    if (save_load(player, g, info)) {
        ok = 1; s_fresh = 0; mark_new(m, sizeof m);
        if (put(player, g, info, m)) snprintf(s_mark, sizeof s_mark, "%s", m);
        else mark_read(path, s_mark, sizeof s_mark);        /* a full disk: go on as it stands */
    }
    unlock_file(l);
    return ok;
}
int save_load(const char *player, ChessGame *g, GameInfo *info)
{
    static char line[CHESS_MAX_HISTORY * 6 + 64];
    char path[128], fen[CHESS_FEN_MAX] = "", *moves = NULL;
    GameInfo m = { MODE_TWO, BRAIN_EASY, 0, CHESS_WHITE, "" };
    ChessGame *t = malloc(sizeof *t);
    FILE *f;
    int i, ok = 0;
    path_of(player, path, sizeof path);
    f = t ? fopen(path, "r") : NULL;
    if (!f) { free(t); return 0; }
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!strncmp(line, "fen=", 4)) snprintf(fen, sizeof fen, "%s", line + 4);
        else if (!strncmp(line, "start=", 6)) snprintf(m.start, sizeof m.start, "%s", line + 6);
        else if (!strncmp(line, "mode=", 5)) m.mode = strcmp(line + 5, "computer") ? MODE_TWO : MODE_COMPUTER;
        else if (!strncmp(line, "player_color=", 13)) m.me = line[13] == CHESS_BLACK ? CHESS_BLACK : CHESS_WHITE;
        else if (!strncmp(line, "practice=", 9)) m.practice = line[9] == '1';
        else if (!strncmp(line, "difficulty=", 11)) { for (i = 0; i < BRAIN_LEVELS; i++) if (!strcasecmp(line + 11, LEVEL_NAME[i])) m.level = i; }
        else if (!strncmp(line, "moves=", 6)) { free(moves); if ((moves = malloc(strlen(line)))) strcpy(moves, line + 6); }
    }
    fclose(f);
    if (moves) {                                            /* play them again: the game with its history */
        char *w, now[CHESS_FEN_MAX];
        chess_init(t);
        ok = !m.start[0] || chess_load_fen(t, m.start);
        for (w = strtok(moves, " "); ok && w; w = strtok(NULL, " ")) ok = move_play(t, w);
        if (ok && fen[0]) { chess_generate_fen(t, now, sizeof now); ok = !strcmp(now, fen); }
        free(moves);
    }
    if (!ok) { ok = fen[0] && chess_load_fen(t, fen); if (ok) snprintf(m.start, sizeof m.start, "%s", fen); }      /* from 2.x: only the position */
    if (ok) { *g = *t; *info = m; }
    free(t);
    return ok;
}
int save_end(const char *player)
{
    char p[128];
    void *l = lock_file(LOCK);
    int ok;
    if (!l) return 0;
    path_of(player, p, sizeof p);
    if ((ok = mine(p)) != 0) { remove(p); s_fresh = 1; }
    unlock_file(l);
    return ok;
}
int save_exists(const char *player)
{
    char p[128];
    FILE *f;
    path_of(player, p, sizeof p);
    if (!(f = fopen(p, "r"))) return 0;
    fclose(f);
    return 1;
}
void save_rename(const char *from, const char *to)
{
    char a[128], b[128];
    path_of(from, a, sizeof a); path_of(to, b, sizeof b);
    if (strcmp(a, b) && save_exists(from) && !save_exists(to)) rename(a, b);
}
