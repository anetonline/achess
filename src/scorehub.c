/* ANetCHESS -- A-Net Score Hub client (adapted from ANetRACE).  See scorehub.h.
 *
 * Wire format (identical to the hub's Python worker and PUMPKO's native one):
 *   outbox line   game \t yyyy-mm-dd \t player \t score \t story|daily \n
 *   event_id      sha256(bbs \0 decimal byte offset of the line \0 line incl. \n)
 *   POST /v1/score  {"game","bbs","player","mode","score","timestamp","event_id"}
 *                   X-A-Net-Signature: hmac-sha256(secret, body) in hex
 *   GET  /v1/leaderboard?game=..&mode=..  -> data/interbbs-<mode>.tsv
 *   GET  ..?game=anetchess-puzzle&mode=daily&day=yyyymmdd -> data/interbbs-puzzle.tsv, the day in its first line
 *   POST /v1/enroll/auto {"bbs","game"}   -> {"secret": ...}
 * A byte-offset checkpoint (data/interbbs-sync.cursor) advances only after the
 * hub acknowledges a line; the event id makes any retry idempotent. */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "scorehub.h"
#include "sha256.h"
#include "version.h"
#ifndef _WIN32
#include "exepath.h"
#endif
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#define RMDIR(p) _rmdir(p)
#else
#include <fcntl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#define MKDIR(p) mkdir((p), 0700)
#define RMDIR(p) rmdir(p)
#endif

#define CURSOR_FILE "data/interbbs-sync.cursor"
#define LOCK_DIR    "data/interbbs-sync.lock"

typedef struct { char url[256], game[49], bbs[65], secret[160]; } Cfg;

static int write_atomic(const char *path, const char *text, int private_file);
static int g_quiet = 0;
static char g_log[2048];                 /* what this run said, for data/interbbs-sync.log */
static void say(const char *fmt, const char *a)
{
    size_t n = strlen(g_log);
    if (n < sizeof g_log - 1) snprintf(g_log + n, sizeof g_log - n, fmt, a ? a : "");
    if (!g_quiet) { printf(fmt, a ? a : ""); fflush(stdout); }
}

/* Background syncs print nowhere, so the last result is kept in a file
 * the sysop can read (PUMPKO keeps hub/sync-windows-error.log the same way). */
static void write_log(int rc)
{
    char text[2200];
    time_t t = time(NULL);
    struct tm *tm = gmtime(&t);
    snprintf(text, sizeof text, "%04d-%02d-%02d %02d:%02d:%02d UTC  %s\n%s",
             tm ? tm->tm_year + 1900 : 0, tm ? tm->tm_mon + 1 : 0, tm ? tm->tm_mday : 0,
             tm ? tm->tm_hour : 0, tm ? tm->tm_min : 0, tm ? tm->tm_sec : 0, rc ? "FAILED" : "ok", g_log);
    write_atomic("data/interbbs-sync.log", text, 0);
}

/* ------------------------------------------------------------------ */
/*  Tiny JSON helpers (flat objects only: all the hub ever sends)      */
/* ------------------------------------------------------------------ */
/* copy a string value, \uXXXX outside ASCII becomes '?' */
static int json_str(const char *s, const char *key, char *out, size_t cap)
{
    char pat[80];
    const char *p;
    size_t n = 0;
    snprintf(pat, sizeof pat, "\"%s\"", key);
    for (p = s; (p = strstr(p, pat)) != NULL; p += strlen(pat)) {
        const char *q = p + strlen(pat);
        while (isspace((unsigned char)*q)) q++;
        if (*q != ':') continue;
        q++;
        while (isspace((unsigned char)*q)) q++;
        if (*q != '"') return 0;
        for (q++; *q && *q != '"'; q++) {
            char c = *q;
            if (c == '\\') {
                q++;
                switch (*q) {
                    case 'n': case 'r': case 't': c = ' '; break;
                    case 'u': {
                        int i; unsigned v = 0;
                        for (i = 1; i <= 4; i++) { if (!isxdigit((unsigned char)q[i])) return 0; v = v * 16 + (unsigned)(isdigit((unsigned char)q[i]) ? q[i] - '0' : (tolower((unsigned char)q[i]) - 'a' + 10)); }
                        q += 4;
                        c = (v >= 32 && v < 127) ? (char)v : '?';
                        break;
                    }
                    case 0: return 0;
                    default: c = *q;
                }
            } else if ((unsigned char)c >= 0x80) c = '?';          /* UTF-8 bytes: keep the screen CP437-clean */
            else if ((unsigned char)c < 32) c = ' ';
            if (n + 1 >= cap) return 0;
            out[n++] = c;
        }
        if (*q != '"') return 0;
        out[n] = 0;
        return 1;
    }
    return 0;
}

static int json_num(const char *s, const char *key, long long *v)
{
    char pat[80];
    const char *p;
    snprintf(pat, sizeof pat, "\"%s\"", key);
    for (p = s; (p = strstr(p, pat)) != NULL; p += strlen(pat)) {
        const char *q = p + strlen(pat);
        char *end;
        while (isspace((unsigned char)*q)) q++;
        if (*q != ':') continue;
        q++;
        while (isspace((unsigned char)*q)) q++;
        if (*q == 't') { *v = 1; return !strncmp(q, "true", 4); }
        *v = strtoll(q, &end, 10);
        return end != q;
    }
    return 0;
}

static int json_escape(const char *src, char *dst, size_t cap)
{
    size_t n = 0;
    for (; *src; src++) {
        unsigned char c = (unsigned char)*src;
        if (c < 32 || c == 127) return 0;
        if (c == '"' || c == '\\') { if (n + 2 >= cap) return 0; dst[n++] = '\\'; }
        if (n + 1 >= cap) return 0;
        dst[n++] = (char)c;
    }
    dst[n] = 0;
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Files                                                              */
/* ------------------------------------------------------------------ */
static char *slurp(const char *path, long max)
{
    FILE *f = fopen(path, "rb");
    long n;
    char *s;
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) || (n = ftell(f)) < 0 || n > max) { fclose(f); return NULL; }
    rewind(f);
    s = malloc((size_t)n + 1);
    if (!s || fread(s, 1, (size_t)n, f) != (size_t)n) { free(s); fclose(f); return NULL; }
    s[n] = 0;
    fclose(f);
    return s;
}

static int write_atomic(const char *path, const char *text, int private_file)
{
    char tmp[300];
    FILE *f;
    size_t n = strlen(text);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
#ifndef _WIN32
    {
        int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, private_file ? 0600 : 0644);
        if (fd < 0) return 0;
        f = fdopen(fd, "wb");
        if (!f) { close(fd); remove(tmp); return 0; }
    }
#else
    (void)private_file;
    f = fopen(tmp, "wb");
    if (!f) return 0;
#endif
    if (fwrite(text, 1, n, f) != n || fflush(f)) { fclose(f); remove(tmp); return 0; }
    if (fclose(f)) { remove(tmp); return 0; }
#ifdef _WIN32
    if (!MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) { remove(tmp); return 0; }
#else
    if (rename(tmp, path)) { remove(tmp); return 0; }
#endif
    return 1;
}

static int load_cfg(Cfg *c)
{
    char *s = slurp(HUB_CONFIG, 65536);
    int ok;
    memset(c, 0, sizeof *c);
    if (!s) return 0;
    ok = json_str(s, "url", c->url, sizeof c->url) && json_str(s, "bbs", c->bbs, sizeof c->bbs)
      && json_str(s, "secret", c->secret, sizeof c->secret);
    if (!json_str(s, "game", c->game, sizeof c->game)) snprintf(c->game, sizeof c->game, "%s", HUB_GAME);
    free(s);
    while (ok && strlen(c->url) && c->url[strlen(c->url) - 1] == '/') c->url[strlen(c->url) - 1] = 0;
    return ok;
}

static int save_cfg(const Cfg *c)
{
    char b[65 * 2], u[256 * 2], g[49 * 2], s[160 * 2], text[1200];
    if (!json_escape(c->bbs, b, sizeof b) || !json_escape(c->url, u, sizeof u) ||
        !json_escape(c->game, g, sizeof g) || !json_escape(c->secret, s, sizeof s)) return 0;
    snprintf(text, sizeof text, "{\n  \"url\": \"%s\",\n  \"game\": \"%s\",\n  \"bbs\": \"%s\",\n  \"secret\": \"%s\"\n}\n", u, g, b, s);
    MKDIR("hub");
    return write_atomic(HUB_CONFIG, text, 1);
}

/* plain http only to this machine, for testing a hub locally */
static int url_ok(const char *url)
{
    if (!strncmp(url, "https://", 8)) return 1;
    return !strncmp(url, "http://127.0.0.1:", 17) || !strncmp(url, "http://localhost:", 17);
}

/* ------------------------------------------------------------------ */
/*  HTTP                                                               */
/* ------------------------------------------------------------------ */
/* Returns a malloc'd body (or NULL on a transport failure) and the status. */
#ifdef _WIN32
static char *http(const char *url, const char *body, const char *sig, long *status)
{
    URL_COMPONENTSW u;
    wchar_t wide[1024], host[256], path[768], extra[512], full[1300], hdr[256] = L"Content-Type: application/json\r\n";
    HINTERNET ses = 0, con = 0, req = 0;
    DWORD avail, got, total = 0, st = 0, sz = sizeof st, cap = 65536;
    char *out = NULL;
    *status = 0;
    if (!MultiByteToWideChar(CP_UTF8, 0, url, -1, wide, 1024)) return NULL;
    memset(&u, 0, sizeof u);
    u.dwStructSize = sizeof u;
    u.lpszHostName = host; u.dwHostNameLength = 255;
    u.lpszUrlPath = path; u.dwUrlPathLength = 767;
    u.lpszExtraInfo = extra; u.dwExtraInfoLength = 511;
    if (!WinHttpCrackUrl(wide, 0, 0, &u)) return NULL;
    host[u.dwHostNameLength] = 0; path[u.dwUrlPathLength] = 0; extra[u.dwExtraInfoLength] = 0;
    wcscpy(full, path); wcscat(full, extra);
    ses = WinHttpOpen(L"ANetCHESS/" CHESS_VERSION_W, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!ses) goto done;
    {   /* Windows 7 SP1 doesn't turn TLS 1.2 on by default */
        DWORD prot = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
        WinHttpSetOption(ses, WINHTTP_OPTION_SECURE_PROTOCOLS, &prot, sizeof prot);
    }
    WinHttpSetTimeouts(ses, 5000, 5000, 10000, 10000);
    con = WinHttpConnect(ses, host, u.nPort, 0);
    if (!con) goto done;
    req = WinHttpOpenRequest(con, body ? L"POST" : L"GET", full, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                             u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (!req) goto done;
    if (sig && strlen(sig) == 64) {
        wchar_t ws[70];
        MultiByteToWideChar(CP_ACP, 0, sig, -1, ws, 70);
        wcscat(hdr, L"X-A-Net-Signature: "); wcscat(hdr, ws); wcscat(hdr, L"\r\n");
    }
    if (!WinHttpSendRequest(req, hdr, (DWORD)wcslen(hdr), (LPVOID)body, body ? (DWORD)strlen(body) : 0, body ? (DWORD)strlen(body) : 0, 0)) goto done;
    if (!WinHttpReceiveResponse(req, NULL)) goto done;
    if (!WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &st, &sz, NULL)) goto done;
    out = malloc(cap);
    if (!out) goto done;
    for (;;) {
        if (!WinHttpQueryDataAvailable(req, &avail)) { free(out); out = NULL; goto done; }
        if (!avail) break;
        if (avail >= cap - total) { free(out); out = NULL; goto done; }
        got = 0;
        if (!WinHttpReadData(req, out + total, avail, &got) || !got) { free(out); out = NULL; goto done; }
        total += got;
    }
    out[total] = 0;
    *status = (long)st;
done:
    if (req) WinHttpCloseHandle(req);
    if (con) WinHttpCloseHandle(con);
    if (ses) WinHttpCloseHandle(ses);
    return out;
}
#else
/* curl does TLS with the system's trust store.  No shell, no secret in argv
 * (only the signature, which is useless without the body). */
static char *http(const char *url, const char *body, const char *sig, long *status)
{
    char in[] = "/tmp/anetchess-body-XXXXXX", out[] = "/tmp/anetchess-reply-XXXXXX", code[] = "/tmp/anetchess-code-XXXXXX";
    char data[64], hdr[128];
    int fd, st;
    pid_t pid;
    char *reply = NULL, *c;
    *status = 0;
    if ((fd = mkstemp(out)) < 0) return NULL;
    close(fd);
    if ((fd = mkstemp(code)) < 0) { unlink(out); return NULL; }
    close(fd);
    if (body) {
        FILE *f;
        if ((fd = mkstemp(in)) < 0) { unlink(out); unlink(code); return NULL; }
        f = fdopen(fd, "wb");
        if (!f || fwrite(body, 1, strlen(body), f) != strlen(body) || fclose(f)) { unlink(in); unlink(out); unlink(code); return NULL; }
        snprintf(data, sizeof data, "@%s", in);
    }
    snprintf(hdr, sizeof hdr, "X-A-Net-Signature: %s", sig ? sig : "");
    pid = fork();
    if (pid < 0) { if (body) unlink(in); unlink(out); unlink(code); return NULL; }
    if (pid == 0) {
        int nul = open("/dev/null", O_RDWR), cf = open(code, O_WRONLY | O_TRUNC);
        if (nul >= 0) { dup2(nul, 0); if (g_quiet) dup2(nul, 2); }
        if (cf >= 0) dup2(cf, 1);
        if (body)
            execlp("curl", "curl", "-q", "--silent", "--show-error", "--max-time", "20", "--proto", "=http,https",
                   "--output", out, "--write-out", "%{http_code}", "--header", "Content-Type: application/json",
                   "--header", hdr, "--data-binary", data, url, (char *)NULL);
        else
            execlp("curl", "curl", "-q", "--silent", "--show-error", "--max-time", "20", "--proto", "=http,https",
                   "--output", out, "--write-out", "%{http_code}", url, (char *)NULL);
        _exit(127);
    }
    while (waitpid(pid, &st, 0) < 0 && errno == EINTR) ;
    if (body) unlink(in);
    c = slurp(code, 64);
    unlink(code);
    if (c) { *status = atol(c); free(c); }
    if (WIFEXITED(st) && WEXITSTATUS(st) == 0 && *status > 0) reply = slurp(out, 1 << 20);
    else if (WIFEXITED(st) && WEXITSTATUS(st) == 127) say("curl is not installed%s\n", "");
    unlink(out);
    return reply;
}
#endif

/* ------------------------------------------------------------------ */
/*  Door side                                                          */
/* ------------------------------------------------------------------ */
static long utc_today(void)
{
    time_t t = time(NULL);
    struct tm *tm = gmtime(&t);
    return tm ? (tm->tm_year + 1900) * 10000L + (tm->tm_mon + 1) * 100L + tm->tm_mday : 0;
}
int hub_enabled(void)
{
    struct stat st;
    return stat(HUB_CONFIG, &st) == 0;
}

void hub_queue(const char *player, long score, const char *board)
{
    char name[33], line[200];
    size_t i, n = 0;
    time_t t = time(NULL);
    struct tm *tm = gmtime(&t);
    static unsigned long seq = 0;
    int puzzle = !strcmp(board, HUB_TODAY);
    FILE *f;
    if (!hub_enabled() || score <= 0) return;
    if (score > 100000000L) score = 100000000L;
    /* the hub wants 1-32 printable characters; like PUMPKO, anything else
     * (tabs, CP437 high bytes) becomes '_' so it can't wedge the queue */
    for (i = 0; player[i] && n < 32; i++) {
        unsigned char c = (unsigned char)player[i];
        name[n++] = (c < 32 || c >= 127 || c == '\t') ? '_' : (char)c;
    }
    while (n && name[n - 1] == ' ') n--;
    name[n] = 0;
    if (!n) return;
    /* PUMPKO's outbox shape: game, UTC yyyymmdd, player, score, board, unique tag */
    snprintf(line, sizeof line, "%s\t%04d%02d%02d\t%s\t%ld\t%s\t%ld-%lu-anetchess\n", puzzle ? HUB_PUZZLE : HUB_GAME,
             tm ? tm->tm_year + 1900 : 2026, tm ? tm->tm_mon + 1 : 1, tm ? tm->tm_mday : 1, name, score, puzzle ? "daily" : board,
             (long)t, ++seq);
    f = fopen(HUB_OUTBOX, "ab");                 /* one short write: appends from several nodes don't interleave */
    if (!f) return;
    fwrite(line, 1, strlen(line), f);
    fclose(f);
}

int hub_board(const char *board, HubRow *rows, int max, long *age_s)
{
    char path[64], line[256];
    FILE *f;
    struct stat st;
    int n = 0;
    snprintf(path, sizeof path, "data/interbbs-%s.tsv", board);
    if (age_s) *age_s = -1;
    f = fopen(path, "r");
    if (!f) return 0;
    if (age_s && stat(path, &st) == 0) *age_s = (long)(time(NULL) - st.st_mtime);
    if (!strcmp(board, HUB_TODAY) && (!fgets(line, sizeof line, f) || atol(line) != utc_today())) { fclose(f); if (age_s) *age_s = -1; return 0; }      /* yesterday's */
    while (n < max && fgets(line, sizeof line, f)) {
        char *a = strtok(line, "\t"), *b = strtok(NULL, "\t"), *c = strtok(NULL, "\r\n");
        char *p;
        if (!a || !b || !c) continue;
        snprintf(rows[n].bbs, sizeof rows[n].bbs, "%s", a);
        snprintf(rows[n].player, sizeof rows[n].player, "%s", b);
        for (p = rows[n].bbs; *p; p++) if ((unsigned char)*p < 32 || (unsigned char)*p >= 127) *p = '?';
        for (p = rows[n].player; *p; p++) if ((unsigned char)*p < 32 || (unsigned char)*p >= 127) *p = '?';
        rows[n].score = atol(c);
        n++;
    }
    fclose(f);
    return n;
}

void hub_spawn_sync(void)
{
    if (!hub_enabled()) return;
#ifdef _WIN32
    {
        char exe[MAX_PATH], cmd[MAX_PATH + 32];
        STARTUPINFOA si;
        PROCESS_INFORMATION pi;
        if (!GetModuleFileNameA(NULL, exe, sizeof exe)) return;
        snprintf(cmd, sizeof cmd, "\"%s\" -hub sync --quiet", exe);
        memset(&si, 0, sizeof si);
        si.cb = sizeof si;
        /* no handle inheritance: the caller's socket must not leak into it */
        if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW | DETACHED_PROCESS, NULL, NULL, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
    }
#else
    {
        char exe[1024];
        ssize_t n = ac_exe_path(exe, sizeof exe - 1);
        pid_t pid;
        if (n <= 0) return;
        exe[n] = 0;
        pid = fork();
        if (pid < 0) return;
        if (pid == 0) {                               /* double fork: no zombie, no tie to the door */
            pid_t g;
            int fd, nul;
            setsid();
            g = fork();
            if (g != 0) _exit(0);
            nul = open("/dev/null", O_RDWR);
            for (fd = 0; fd < 3; fd++) dup2(nul, fd);
            for (fd = 3; fd < 1024; fd++) close(fd);   /* the caller's socket included */
            execl(exe, exe, "-hub", "sync", "--quiet", (char *)NULL);
            _exit(127);
        }
        while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) ;
    }
#endif
}

/* ------------------------------------------------------------------ */
/*  Sync                                                               */
/* ------------------------------------------------------------------ */
static int fetch_board(const Cfg *c, const char *mode)
{
    char url[400], *reply, *p, text[8192], gm[64], path[64];
    const char *game = c->game;
    long st, day = 0;
    size_t used = 0;
    int ok = 0;
    snprintf(path, sizeof path, "data/interbbs-%s.tsv", mode);
    text[0] = 0;
    if (!strcmp(mode, HUB_TODAY)) {
        game = HUB_PUZZLE; mode = "daily"; day = utc_today();
        used = (size_t)snprintf(text, sizeof text, "%ld\n", day);
        snprintf(url, sizeof url, "%s/v1/leaderboard?game=%s&mode=daily&day=%08ld", c->url, game, day);
    } else snprintf(url, sizeof url, "%s/v1/leaderboard?game=%s&mode=%s", c->url, game, mode);
    reply = http(url, NULL, NULL, &st);
    if (!reply) return 0;
    if (st == 404) { free(reply); return write_atomic(path, text, 0); }
    if (st != 200 || !json_str(reply, "game", gm, sizeof gm) || strcmp(gm, game) ||
        !json_str(reply, "mode", gm, sizeof gm) || strcmp(gm, mode) || !(p = strstr(reply, "\"scores\""))) { free(reply); return 0; }
    if (day && (!json_str(reply, "day", gm, sizeof gm) || atol(gm) != day)) { free(reply); return 0; }      /* a hub without boards for each day sends its best ever */
    /* walk the array object by object, honoring strings */
    p = strchr(p, '[');
    while (p && *p && *p != ']') {
        char *o = strchr(p, '{'), *e, obj[600];
        int depth = 0, instr = 0;
        HubRow r;
        long long sc;
        int n;
        if (!o) break;
        for (e = o; *e; e++) {
            if (instr) { if (*e == '\\' && e[1]) e++; else if (*e == '"') instr = 0; }
            else if (*e == '"') instr = 1;
            else if (*e == '{') depth++;
            else if (*e == '}' && --depth == 0) break;
        }
        if (!*e || (size_t)(e - o) >= sizeof obj) break;
        memcpy(obj, o, (size_t)(e - o + 1));
        obj[e - o + 1] = 0;
        p = e + 1;
        if (!json_str(obj, "bbs", r.bbs, sizeof r.bbs) || !json_str(obj, "player", r.player, sizeof r.player) || !json_num(obj, "score", &sc)) continue;
        { char *q; for (q = r.bbs; *q; q++) if (*q == '\t') *q = ' '; for (q = r.player; *q; q++) if (*q == '\t') *q = ' '; }
        n = snprintf(text + used, sizeof text - used, "%s\t%s\t%lld\n", r.bbs, r.player, sc);
        if (n < 0 || (size_t)n >= sizeof text - used) break;
        used += (size_t)n;
    }
    ok = write_atomic(path, text, 0);
    free(reply);
    return ok;
}

static int take_lock(void)
{
    struct stat st;
    if (MKDIR(LOCK_DIR) == 0) return 1;
    /* a worker that died hard leaves its lock behind: give up on it after 15 minutes */
    if (stat(LOCK_DIR, &st) == 0 && time(NULL) - st.st_mtime > 15 * 60) {
        RMDIR(LOCK_DIR);
        return MKDIR(LOCK_DIR) == 0;
    }
    return 0;
}

static int do_sync(int upload)
{
    Cfg c;
    FILE *f;
    long long offset = 0;
    char *cur, line[512];
    int sent = 0, failed = 0;
    if (!load_cfg(&c)) { say("No usable %s - run: anetchess -hub enroll \"Your BBS Name\"\n", HUB_CONFIG); return 1; }
    if (strlen(c.secret) < 32 || !url_ok(c.url)) { say("%s: the hub url must be https and the secret at least 32 characters\n", HUB_CONFIG); return 1; }
    MKDIR("data");
    if (upload) {
        if (!take_lock()) { say("Another sync is running; skipped.%s\n", ""); return 0; }
        if ((cur = slurp(CURSOR_FILE, 64)) != NULL) { offset = atoll(cur); free(cur); }
        f = fopen(HUB_OUTBOX, "rb");
        if (f) {
            fseek(f, 0, SEEK_END);
            if (ftell(f) < offset) { say("The outbox is shorter than the checkpoint; refusing to skip scores.%s\n", ""); fclose(f); RMDIR(LOCK_DIR); return 1; }
            fseek(f, (long)offset, SEEK_SET);
            while (fgets(line, sizeof line, f)) {
                size_t len = strlen(line);
                char copy[512], *field[6], *p, num[32], eid[65], sig[65], pe[80], body[600], url[300], *reply, cs[24];
                int nf = 1;
                long st;
                long long ack = 0;
                SHA h;
                unsigned char d[32];
                if (!len || line[len - 1] != '\n') break;            /* half-written: next time */
                memcpy(copy, line, len + 1);
                copy[strcspn(copy, "\r\n")] = 0;
                field[0] = copy;
                for (p = copy; *p && nf < 6; p++) if (*p == '\t') { *p = 0; field[nf++] = p + 1; }
                if (nf < 5 || (strcmp(field[0], c.game) && strcmp(field[0], HUB_PUZZLE)) || (strcmp(field[4], "story") && strcmp(field[4], "daily")) ||
                    !*field[2] || strlen(field[2]) > 32 || !*field[3] || strspn(field[3], "0123456789") != strlen(field[3]) || strlen(field[3]) > 9 ||
                    !json_escape(field[2], pe, sizeof pe)) {
                    say("Skipping a malformed outbox line.%s\n", "");   /* only this door writes it; never wedge the queue */
                    offset += (long long)len;
                    goto advance;
                }
                if (!strcmp(field[0], HUB_PUZZLE) && atol(field[1]) != utc_today()) { offset += (long long)len; goto advance; }      /* the hub files it under the day it arrives: too late */
                sha_init(&h);
                sha_add(&h, c.bbs, strlen(c.bbs) + 1);
                snprintf(num, sizeof num, "%lld", offset);
                sha_add(&h, num, strlen(num) + 1);
                sha_add(&h, line, len);
                sha_end(&h, d);
                hex_digest(d, eid);
                {
                    char eb[140];
                    if (!json_escape(c.bbs, eb, sizeof eb)) { failed = 1; break; }
                    snprintf(body, sizeof body, "{\"game\":\"%s\",\"bbs\":\"%s\",\"player\":\"%s\",\"mode\":\"%s\",\"score\":%lld,\"timestamp\":%lld,\"event_id\":\"%s\"}",
                             field[0], eb, pe, field[4], atoll(field[3]), (long long)time(NULL), eid);
                }
                hmac_hex(c.secret, body, strlen(body), sig);
                snprintf(url, sizeof url, "%s/v1/score", c.url);
                reply = http(url, body, sig, &st);
                if (!reply || st != 200 || !json_num(reply, "ok", &ack) || !ack) {
                    char why[80] = "";
                    if (reply) json_str(reply, "error", why, sizeof why);
                    snprintf(cs, sizeof cs, "%ld", st);
                    say("The hub did not accept a score (HTTP %s", cs);
                    free(reply);
                    if (st == 400 || (st == 403 && !strcmp(field[0], HUB_PUZZLE))) {      /* it never will: don't hold up the rest */
                        say(") %s - left out.\n", why);
                        offset += (long long)len;
                        goto advance;
                    }
                    say(") %s - kept for the next try.\n", why);
                    failed = 1;
                    break;
                }
                free(reply);
                offset += (long long)len;
                sent++;
            advance:
                snprintf(num, sizeof num, "%lld\n", offset);
                if (!write_atomic(CURSOR_FILE, num, 0)) { failed = 1; break; }
            }
            fclose(f);
        }
        RMDIR(LOCK_DIR);
    }
    {
        char n[16];
        int b1 = fetch_board(&c, "story"), b2 = fetch_board(&c, "daily"), b3 = fetch_board(&c, HUB_TODAY);
        snprintf(n, sizeof n, "%d", sent);
        if (upload) say("Uploaded %s score(s). ", n);
        say("%s\n", b1 && b2 && b3 ? "Leaderboards refreshed." : "Could not refresh the leaderboards.");
        return failed || !b1 || !b2 || !b3;
    }
}

static int do_enroll(const char *bbs, const char *url)
{
    Cfg c;
    char body[300], eb[140], ep[300], *reply, cs[24];
    long st;
    if (load_cfg(&c) && strlen(c.secret) >= 32) {
        say(HUB_CONFIG " already holds an enrolled identity (%s). Keep it; delete the file only if you mean to start over.\n", c.bbs);
        return 1;
    }
    if (!*bbs || strlen(bbs) > 20 || strpbrk(bbs, "\t\"\\") || !json_escape(bbs, eb, sizeof eb)) { say("The BBS name must be 1-20 characters (as in PUMPKO's setup), without quotes or tabs.%s\n", ""); return 2; }
    memset(&c, 0, sizeof c);
    snprintf(c.url, sizeof c.url, "%s", url ? url : HUB_HUB);
    while (strlen(c.url) && c.url[strlen(c.url) - 1] == '/') c.url[strlen(c.url) - 1] = 0;
    if (!url_ok(c.url)) { say("The hub address must start with https://%s\n", ""); return 2; }
    snprintf(c.game, sizeof c.game, "%s", HUB_GAME);
    snprintf(c.bbs, sizeof c.bbs, "%s", bbs);
    snprintf(body, sizeof body, "{\"bbs\":\"%s\",\"game\":\"%s\"}", eb, HUB_GAME);
    snprintf(ep, sizeof ep, "%s/v1/enroll/auto", c.url);
    reply = http(ep, body, NULL, &st);
    if (!reply) { say("Could not reach %s\n", c.url); return 1; }
    if ((st != 200 && st != 201) || !json_str(reply, "secret", c.secret, sizeof c.secret) || strlen(c.secret) < 32) {
        char why[120] = "";
        json_str(reply, "error", why, sizeof why);
        snprintf(cs, sizeof cs, "%ld", st);
        say("Enrollment refused (HTTP %s): ", cs);
        say("%s\n", why);
        if (st == 409) say("That BBS name is already enrolled. If it's yours (PUMPKO, for example), copy its bbs and secret into %s instead.\n", HUB_CONFIG);
        free(reply);
        return 1;
    }
    free(reply);
    if (!save_cfg(&c)) { say("Could not write %s\n", HUB_CONFIG); return 1; }
    say("Enrolled as \"%s\". Credentials saved in " HUB_CONFIG " - keep that file private.\n", c.bbs);
    return do_sync(0);
}

int hub_cli(int argc, char *argv[])
{
    int i;
    if (argc >= 2 && (!strcmp(argv[1], "-ibbs") || !strcmp(argv[1], "-IBBS"))) {
        /* old cron jobs: say why nothing happens instead of an OpenDoors error */
        printf("ANetCHESS no longer uses netmail InterBBS; `-ibbs` does nothing.\n"
               "Scores are shared through the A-Net Score Hub instead: anetchess -hub enroll \"Your BBS Name\"\n");
        return 0;
    }
    if (argc < 2 || strcmp(argv[1], "-hub")) return -1;
    for (i = 1; i < argc; i++) if (!strcmp(argv[i], "--quiet")) g_quiet = 1;
    if (argc >= 3 && !strcmp(argv[2], "sync")) { int rc = do_sync(1); if (hub_enabled()) write_log(rc); return rc; }
    if (argc >= 3 && !strcmp(argv[2], "test")) return do_sync(0);
    if (argc >= 4 && !strcmp(argv[2], "enroll")) return do_enroll(argv[3], argc >= 5 && strcmp(argv[4], "--quiet") ? argv[4] : NULL);
    say("Usage: anetchess -hub enroll \"Your BBS Name\" [hub-url] | -hub sync | -hub test%s\n", "");
    return 2;
}
