/* ANetCHESS -- career points.  See points.h. */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "points.h"
#include "scorehub.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#define MKDIR(p) _mkdir(p)
#define RMDIR(p) _rmdir(p)
#define SLEEP_MS(n) Sleep(n)
#else
#include <unistd.h>
#define MKDIR(p) mkdir((p), 0755)
#define RMDIR(p) rmdir(p)
#define SLEEP_MS(n) do { struct timespec ts_ = { 0, (n) * 1000000L }; nanosleep(&ts_, NULL); } while (0)
#endif

#define LOCK_DIR         "hub_points.lock"
#define MAX_ROWS         1024

static long utc_day(void)
{
    time_t t = time(NULL);
    struct tm *tm = gmtime(&t);
    return tm ? (tm->tm_year + 1900) * 10000L + (tm->tm_mon + 1) * 100L + tm->tm_mday : 0;
}

/* Several nodes can finish games at once: one writer at a time.  A lock
 * left by a crashed process is given up on after two minutes. */
static int lock_points(void)
{
    int i;
    for (i = 0; i < 50; i++) {
        struct stat st;
        if (MKDIR(LOCK_DIR) == 0) return 1;
        if (stat(LOCK_DIR, &st) == 0 && time(NULL) - st.st_mtime > 120) RMDIR(LOCK_DIR);
        SLEEP_MS(100);
    }
    return 0;
}
static void unlock_points(void) { RMDIR(LOCK_DIR); }

static int load_rows(PointsRow *rows, int max)
{
    FILE *f = fopen(POINTS_PATH, "r");
    char line[256];
    int n = 0;
    if (!f) return 0;
    while (n < max && fgets(line, sizeof line, f)) {
        PointsRow *r = &rows[n];
        char *tab = strchr(line, '\t');
        if (!tab || tab == line) continue;
        *tab = 0;
        memset(r, 0, sizeof *r);
        snprintf(r->name, sizeof r->name, "%.63s", line);
        if (sscanf(tab + 1, "%ld %ld %ld %ld %ld %ld %ld", &r->total, &r->day, &r->day_points, &r->wins, &r->draws, &r->losses, &r->best) >= 3) { if (r->best < r->day_points) r->best = r->day_points; n++; }
    }
    fclose(f);
    return n;
}

static int save_rows(const PointsRow *rows, int n)
{
    char tmp[64];
    FILE *f;
    int i;
    snprintf(tmp, sizeof tmp, "%s.tmp", POINTS_PATH);
    f = fopen(tmp, "w");
    if (!f) return 0;
    for (i = 0; i < n; i++)
        fprintf(f, "%s\t%ld %ld %ld %ld %ld %ld %ld\n", rows[i].name, rows[i].total, rows[i].day, rows[i].day_points,
                rows[i].wins, rows[i].draws, rows[i].losses, rows[i].best);
    if (fclose(f)) { remove(tmp); return 0; }
#ifdef _WIN32
    if (!MoveFileExA(tmp, POINTS_PATH, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) { remove(tmp); return 0; }
#else
    if (rename(tmp, POINTS_PATH)) { remove(tmp); return 0; }
#endif
    return 1;
}

/* add to one player's row (caller holds the lock); count_today = 0 for
 * games that finished before points existed, so they don't fake a best day */
static void credit(PointsRow *rows, int *n, const char *name, long pts, int outcome, int count_today)
{
    PointsRow *r = NULL;
    long today = utc_day();
    int i;
    char clean[64];
    size_t k;
    if (!name || !name[0]) return;
    snprintf(clean, sizeof clean, "%s", name);
    for (k = 0; clean[k]; k++) if (clean[k] == '\t' || clean[k] == '\n' || clean[k] == '\r') clean[k] = ' ';
    for (i = 0; i < *n; i++) if (!strcmp(rows[i].name, clean)) { r = &rows[i]; break; }
    if (!r) {
        if (*n >= MAX_ROWS) return;
        r = &rows[(*n)++];
        memset(r, 0, sizeof *r);
        snprintf(r->name, sizeof r->name, "%s", clean);
    }
    if (outcome == OUTCOME_WIN) r->wins++;
    else if (outcome == OUTCOME_DRAW) r->draws++;
    else r->losses++;
    if (pts <= 0) return;
    r->total += pts;
    hub_queue(r->name, r->total, HUB_CAREER);
    if (count_today) {
        if (r->day != today) { r->day = today; r->day_points = 0; }
        r->day_points += pts; if (r->best < r->day_points) r->best = r->day_points;
        hub_queue(r->name, r->day_points, HUB_BESTDAY);   /* the hub keeps each player's best day */
    }
}

long points_value_computer(int difficulty, int outcome)
{
    static const long WIN[6] = { 5, 10, 25, 50, 100, 200 };
    if (difficulty < 0) difficulty = 0;
    if (difficulty > 5) difficulty = 5;
    return outcome == OUTCOME_WIN ? WIN[difficulty] : outcome == OUTCOME_DRAW ? (WIN[difficulty] + 1) / 2 : 0;
}

void points_vs_computer(const char *player, int difficulty, int outcome)
{
    PointsRow *rows = malloc(sizeof(PointsRow) * MAX_ROWS);
    int n;
    if (!rows) return;
    if (!lock_points()) { free(rows); return; }
    n = load_rows(rows, MAX_ROWS);
    credit(rows, &n, player, points_value_computer(difficulty, outcome), outcome, 1);
    save_rows(rows, n);
    unlock_points();
    free(rows);
}

void points_match(const char *white, const char *black, int winner, long points)
{
    PointsRow *rows = malloc(sizeof(PointsRow) * MAX_ROWS);
    int n;
    if (!rows) return;
    if (!lock_points()) { free(rows); return; }
    n = load_rows(rows, MAX_ROWS);
    if (winner == 2) { credit(rows, &n, white, points, OUTCOME_DRAW, 1); credit(rows, &n, black, points, OUTCOME_DRAW, 1); }
    else { credit(rows, &n, winner ? black : white, points, OUTCOME_WIN, 1); credit(rows, &n, winner ? white : black, 0, OUTCOME_LOSS, 1); }
    save_rows(rows, n);
    unlock_points();
    free(rows);
}

int points_load(PointsRow *rows, int max)
{
    int n = load_rows(rows, max), i, j;
    for (i = 1; i < n; i++) {                  /* insertion sort, highest total first */
        PointsRow key = rows[i];
        for (j = i - 1; j >= 0 && rows[j].total < key.total; j--) rows[j + 1] = rows[j];
        rows[j + 1] = key;
    }
    return n;
}

/* see names.h */
int points_has(const char *name)
{
    PointsRow *rows = malloc(sizeof(PointsRow) * MAX_ROWS);
    int i, n, hit = 0;
    if (!rows) return 0;
    n = load_rows(rows, MAX_ROWS);
    for (i = 0; i < n && !hit; i++) if (!strcmp(rows[i].name, name)) hit = 1;
    free(rows);
    return hit;
}

void points_rename(const char *from, const char *to)
{
    PointsRow *rows = malloc(sizeof(PointsRow) * MAX_ROWS);
    int i, n, changed = 0;
    if (!rows) return;
    if (!lock_points()) { free(rows); return; }
    n = load_rows(rows, MAX_ROWS);
    for (i = 0; i < n; i++)
        if (!strcmp(rows[i].name, from)) { snprintf(rows[i].name, sizeof rows[i].name, "%s", to); changed = 1; }
    if (changed) save_rows(rows, n);
    unlock_points();
    free(rows);
}
