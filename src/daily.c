/* ANetCHESS -- Today's Challenge: the days and the scores.  See daily.h. */
#include "daily.h"
#include "files.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define PATH "data/daily.dat"
#define LOCK "data/daily.lock"
#define MAX 2048

long daily_today(void)
{
    time_t t = time(NULL);
    struct tm *tm = gmtime(&t);
    return tm ? (tm->tm_year + 1900) * 10000L + (tm->tm_mon + 1) * 100L + tm->tm_mday : 0;
}
static long number(long day)                                /* days since 1970, from yyyymmdd */
{
    long y = day / 10000, m = day / 100 % 100, d = day % 100, era, yoe, doy;
    if (m <= 2) { y--; m += 12; }
    era = y / 400; yoe = y - era * 400; doy = (153 * (m - 3) + 2) / 5 + d - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}
int daily_index(long day) { long n = number(day) % PUZZLE_DAYS; return (int)(n < 0 ? n + PUZZLE_DAYS : n); }

static int load(DailyRow *r)
{
    FILE *f = fopen(PATH, "r");
    char line[200];
    int n = 0, at;
    if (!f) return 0;
    while (n < MAX && fgets(line, sizeof line, f)) {
        DailyRow *p = &r[n];
        line[strcspn(line, "\r\n")] = 0; at = 0;
        if (sscanf(line, "%ld %ld %d %d %d %d %d %n", &p->day, &p->score, &p->step, &p->tries, &p->solved, &p->streak, &p->seen, &at) < 7 || !at || !line[at]) continue;
        if (p->step < 0 || p->step > PUZZLES || p->tries < 0) continue;
        snprintf(p->name, sizeof p->name, "%.63s", line + at); n++;
    }
    fclose(f);
    return n;
}
static int store(const DailyRow *r, int n)
{
    FILE *f = fopen(PATH ".tmp", "w");
    int i, ok;
    if (!f) return 0;
    for (i = 0; i < n; i++) fprintf(f, "%ld %ld %d %d %d %d %d %s\n", r[i].day, r[i].score, r[i].step, r[i].tries, r[i].solved, r[i].streak, r[i].seen, r[i].name);
    ok = !ferror(f);
    if (fclose(f) || !ok) { remove(PATH ".tmp"); return 0; }
    return replace_file(PATH ".tmp", PATH);
}
void daily_get(const char *name, long day, DailyRow *r)
{
    DailyRow *a = malloc(sizeof *a * MAX);
    int i, n = a ? load(a) : 0, streak = 0;
    for (i = 0; i < n; i++) if (!strcmp(a[i].name, name)) {
        if (a[i].day == day) { *r = a[i]; free(a); return; }
        if (a[i].step == PUZZLES && number(day) - number(a[i].day) == 1) streak = a[i].streak;
    }
    free(a);
    memset(r, 0, sizeof *r); snprintf(r->name, sizeof r->name, "%s", name); r->day = day; r->streak = streak;
}
/* r was made from `was`: if the file no longer says so, another session has
 * been at it, and this one doesn't get to play the day over */
static int same(const DailyRow *a, const DailyRow *b) { return a->day == b->day && a->score == b->score && a->step == b->step && a->tries == b->tries && a->solved == b->solved && a->seen == b->seen; }
int daily_put(DailyRow *was, const DailyRow *r)
{
    DailyRow *a = malloc(sizeof *a * MAX);
    void *l = a ? lock_file(LOCK) : NULL;
    int i, n, ok = 0;
    if (l) {
        n = load(a);
        for (i = 0; i < n; i++) if (!strcmp(a[i].name, r->name)) break;
        if (i < n && (a[i].day > r->day || (a[i].day == r->day && !same(&a[i], was)))) { unlock_file(l); free(a); return -1; }
        if (i == MAX) { int k; for (i = k = 0; k < n; k++) if (a[k].day < a[i].day) i = k; }      /* full: the one who was here longest ago */
        a[i] = *r; if (i == n) n++;
        ok = store(a, n);
        if (ok) *was = *r;
        unlock_file(l);
    }
    free(a);
    return ok;
}
int daily_board(long day, DailyRow *r, int max)
{
    DailyRow *a = malloc(sizeof *a * MAX);
    int i, j, n = a ? load(a) : 0, k = 0;
    for (i = 0; i < n; i++) if (a[i].day == day && a[i].step == PUZZLES) {
        for (j = k < max ? k++ : max; j > 0 && r[j - 1].score < a[i].score; j--) if (j < max) r[j] = r[j - 1];
        if (j < max) r[j] = a[i];
    }
    free(a);
    return k;
}
void daily_rename(const char *from, const char *to)
{
    DailyRow *a = malloc(sizeof *a * MAX);
    void *l = a ? lock_file(LOCK) : NULL;
    int i, n;
    if (l) { n = load(a); for (i = 0; i < n; i++) if (!strcmp(a[i].name, from)) snprintf(a[i].name, sizeof a[i].name, "%s", to); store(a, n); unlock_file(l); }
    free(a);
}
