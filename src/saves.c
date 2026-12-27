/* ANetCHESS -- unfinished games.  See saves.h. */
#include "saves.h"
#include "files.h"
#include "rules.h"
#include "brain.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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
int save_put(const char *player, const ChessGame *g, const GameInfo *info)
{
    char path[128], tmp[160], fen[CHESS_FEN_MAX], u[6];
    FILE *f;
    int i, ok;
    make_dir("saves");
    path_of(player, path, sizeof path); snprintf(tmp, sizeof tmp, "%s.%d.tmp", path, (int)getpid());
    if (!(f = fopen(tmp, "w"))) return 0;
    chess_generate_fen(g, fen, sizeof fen);
    fprintf(f, "fen=%s\nmode=%s\nplayer_color=%c\ndifficulty=%s\npractice=%d\n", fen, info->mode == MODE_COMPUTER ? "computer" : "pvp", info->me, LEVEL_NAME[info->level], info->practice);
    if (info->start[0]) fprintf(f, "start=%s\n", info->start);
    fprintf(f, "moves=");
    for (i = 0; i < g->history_len; i++) { move_uci(&g->history[i].move, u); fprintf(f, "%s ", u); }
    fprintf(f, "\nend=1\n");
    ok = !ferror(f);
    if (fclose(f) || !ok) { remove(tmp); return 0; }
    return replace_file(tmp, path);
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
void save_drop(const char *player) { char p[128]; path_of(player, p, sizeof p); remove(p); }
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
