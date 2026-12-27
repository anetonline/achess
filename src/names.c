/* The name a caller plays under.  See names.h. */
#include "names.h"
#include "OpenDoor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#define NM_MKDIR(p) _mkdir(p)
#define NM_RMDIR(p) _rmdir(p)
#else
#include <unistd.h>
#define NM_MKDIR(p) mkdir((p), 0755)
#define NM_RMDIR(p) rmdir(p)
#endif

#define NAMES_PATH "data/names.dat"
#define NAMES_LOCK "data/names.lock"
#define NAME_MAX_LEN 40

static void nap(int ms)
{
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    usleep((useconds_t)ms * 1000);
#endif
}

/* a directory as a lock: mkdir is atomic everywhere; a stale one (crash)
 * is cleared after a minute */
static int lock_names(void)
{
    int i;
    for (i = 0; i < 100; i++) {
        struct stat st;
        if (NM_MKDIR(NAMES_LOCK) == 0) return 1;
        if (stat(NAMES_LOCK, &st) == 0 && time(NULL) - st.st_mtime > 60) NM_RMDIR(NAMES_LOCK);
        nap(50);
    }
    return 0;
}
static void unlock_names(void) { NM_RMDIR(NAMES_LOCK); }

static int ieq(const char *a, const char *b)
{
    while (*a && *b) {
        int x = (unsigned char)*a++, y = (unsigned char)*b++;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return 0;
    }
    return *a == *b;
}

/* trims spaces and drops characters the data files use as separators */
static void tidy(const char *in, char *out, size_t n)
{
    size_t j = 0;
    while (*in == ' ') in++;
    for (; *in && j + 1 < n && j < NAME_MAX_LEN; in++) {
        unsigned char c = (unsigned char)*in;
        if (c < 32 || c == 127 || c == '\t' || c == '|' || c == '=') continue;
        out[j++] = (char)c;
    }
    while (j > 0 && out[j - 1] == ' ') j--;
    out[j] = 0;
}

/* looks up real -> shown; *taken_by_other set if any other caller shows `cand` */
static int lookup(const char *real, char *shown, size_t n, const char *cand, int *taken_by_other)
{
    FILE *f = fopen(NAMES_PATH, "r");
    char line[200];
    int found = 0;
    if (taken_by_other) *taken_by_other = 0;
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) {
        char *tab = strchr(line, '\t');
        line[strcspn(line, "\r\n")] = 0;
        if (!tab) continue;
        *tab = 0;
        if (!strcmp(line, real)) { if (shown) snprintf(shown, n, "%s", tab + 1); found = 1; }
        else if (cand && taken_by_other && ieq(tab + 1, cand)) *taken_by_other = 1;
    }
    fclose(f);
    return found;
}

static void remember(const char *real, const char *shown)
{
    FILE *f = fopen(NAMES_PATH, "a");
    if (!f) return;
    fprintf(f, "%s\t%s\n", real, shown);
    fclose(f);
}

/* free for this caller: nobody else shows it, and no records sit under it
 * (records under the caller's own real name are theirs) */
static int name_free(const NamesHooks *h, const char *real, const char *cand)
{
    int other;
    lookup(real, NULL, 0, cand, &other);
    if (other) return 0;
    if (ieq(cand, real)) return 1;
    return !(h->in_use && h->in_use(cand));
}

static int ask(const NamesHooks *h, const char *alias, const char *real)
{
    char c;
    od_clr_scr();
    od_set_attrib(0x0E);
    od_printf("\r\n\r\n  %s\r\n\r\n", h->game);
    od_set_attrib(0x0F);
    od_printf("  Which name would you like to play under?\r\n\r\n");
    od_set_attrib(0x0B);
    od_printf("    [A] ");
    od_set_attrib(0x0F);
    od_printf("%s", alias);
    od_set_attrib(0x07);
    od_printf("   (your alias)\r\n\r\n");
    od_set_attrib(0x0B);
    od_printf("    [R] ");
    od_set_attrib(0x0F);
    od_printf("%s", real);
    od_set_attrib(0x07);
    od_printf("   (your real name)\r\n\r\n");
    od_set_attrib(0x08);
    od_printf("  It's shown on the scores and to other players. You'll only be\r\n"
              "  asked once; your sysop can change it later.\r\n\r\n");
    od_set_attrib(0x07);
    od_printf("  Your choice: ");
    c = od_get_answer("AaRr");
    od_printf("%c\r\n", c >= 'a' ? c - 32 : c);
    return c == 'A' || c == 'a';
}

void names_choose(const NamesHooks *h, char *out, size_t outsize)
{
    char real[64], alias[64], shown[64];
    int locked;
    tidy(od_control.user_name, real, sizeof real);
    tidy(od_control.user_handle, alias, sizeof alias);
    if (!real[0]) snprintf(real, sizeof real, "%s", alias[0] ? alias : "Player");

    NM_MKDIR("data");
    if (lookup(real, shown, sizeof shown, NULL, NULL) && shown[0]) {     /* asked before */
        snprintf(out, outsize, "%s", shown);
        return;
    }

    {
        int alias_ok = alias[0] && !ieq(alias, real) && name_free(h, real, alias);
        int real_ok = name_free(h, real, real);
        int use_alias;
        if (alias_ok && real_ok) use_alias = ask(h, alias, real);
        else if (alias_ok) use_alias = 1;                     /* the real name is someone's alias here */
        else use_alias = 0;
        if (use_alias) snprintf(shown, sizeof shown, "%s", alias);
        else if (real_ok) snprintf(shown, sizeof shown, "%s", real);
        else snprintf(shown, sizeof shown, "%.40s-%u", real, (unsigned)od_control.user_num);   /* both taken */
    }

    /* record it, then move any old records over; under a lock so two nodes
     * can't hand out the same name at once */
    locked = lock_names();
    {
        char again[64];
        if (lookup(real, again, sizeof again, NULL, NULL) && again[0]) snprintf(shown, sizeof shown, "%s", again);
        else {
            remember(real, shown);
            if (strcmp(shown, real) && h->in_use && h->in_use(real) && h->migrate) h->migrate(real, shown);
        }
    }
    if (locked) unlock_names();
    snprintf(out, outsize, "%s", shown);
}

int names_list(char (*out)[64], int max)
{
    FILE *f = fopen(NAMES_PATH, "r");
    char line[200];
    int n = 0, i;
    if (!f) return 0;
    while (n < max && fgets(line, sizeof line, f)) {
        char *tab = strchr(line, '\t');
        line[strcspn(line, "\r\n")] = 0;
        if (!tab || !tab[1]) continue;
        for (i = 0; i < n; i++) if (!strcmp(out[i], tab + 1)) break;
        if (i == n) snprintf(out[n++], 64, "%.63s", tab + 1);
    }
    fclose(f);
    return n;
}
