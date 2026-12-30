/* ANetCHESS -- starting up: odd drop files, and finding our own folder. */
#include "door.h"
#include "OpenDoor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#include <process.h>
#include <io.h>
#define getpid _getpid
#define strcasecmp _stricmp
#else
#include <strings.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include "exepath.h"
#endif
/* ------------------------------------------------------------------ */
/*  DOOR32.SYS fix-ups                         */
/* ------------------------------------------------------------------ */
/* 1. A negative handle (written by some BBSes for "use stdio") becomes a
 *    local/stdio session: lines 1-2 become 0 / 0.
 * 2. On Windows, comm type 0 still carries a baud rate, which makes
 *    OpenDoors try a serial port; line 3 becomes 0.
 * 3. OpenDoors keeps only 59 characters of the drop file's path, so a
 *    longer one was "Unable to read door information (drop) file": it gets
 *    a copy with a short name.
 * A real handle is never touched; OpenDoors gets a copy, not the BBS's file. */
static char g_fixed_drop[128];
#ifndef _WIN32
static char g_drop_dir[64];
#endif

/* the private copy goes as soon as OpenDoors has read it, and on any exit */
void drop_cleanup(void)
{
    if (g_fixed_drop[0]) { remove(g_fixed_drop); g_fixed_drop[0] = 0; }
#ifndef _WIN32
    if (g_drop_dir[0]) { rmdir(g_drop_dir); g_drop_dir[0] = 0; }
#endif
}

/* Only a file named *door32.sys is ever rewritten: a DOOR.SYS starts with
   "COM0:", which also reads as 0, and turning it into a DOOR32.SYS copy
   made the door quit at once (errorlevel 3) on Windows. */
static int is_door32(const char *path)
{
    size_t n = strlen(path);
    return n >= 10 && strcasecmp(path + n - 10, "door32.sys") == 0;
}

void fix_drop_file(int argc, char *argv[])
{
    int i;
    for (i = 1; i < argc - 1; i++) {
        if (strcasecmp(argv[i], "-D") == 0 || strcasecmp(argv[i], "-DROPFILE") == 0) {
            FILE *in = fopen(argv[i + 1], "r"), *out;
            char line[256], l1[64] = "", l2[64] = "", l3[64] = "";
            int n = 0, neg, local_win = 0, no_speed, ok;
            int too_long = strlen(argv[i + 1]) >= sizeof od_control.info_path;
            if (!in) return;
            if (!is_door32(argv[i + 1])) { fclose(in); return; }
            if (!fgets(l1, sizeof l1, in) || !fgets(l2, sizeof l2, in)) { fclose(in); return; }
            if (!fgets(l3, sizeof l3, in)) l3[0] = 0;
            neg = atoi(l2) < 0;
            /* a caller on a socket whose speed is 0: OpenDoors would take that for
             * a local session, and the caller would see nothing */
            no_speed = atoi(l1) == 2 && atoi(l2) > 0 && atoi(l3) == 0;
#ifdef _WIN32
            local_win = neg || atoi(l1) == 0;
#endif
            if (!neg && !local_win && !too_long && !no_speed) { fclose(in); return; }
            rewind(in);
#ifdef _WIN32
            snprintf(g_fixed_drop, sizeof g_fixed_drop, "od%ddoor32.sys", (int)getpid());
            out = fopen(g_fixed_drop, "w");
#else
            /* a private folder and a file that must not exist yet: nothing
             * another account put in /tmp can be followed or read */
            strcpy(g_drop_dir, "/tmp/chess-drop-XXXXXX");
            if (!mkdtemp(g_drop_dir)) { fclose(in); g_drop_dir[0] = 0; return; }
            snprintf(g_fixed_drop, sizeof g_fixed_drop, "%s/door32.sys", g_drop_dir);
            {
                int fd = open(g_fixed_drop, O_WRONLY | O_CREAT | O_EXCL, 0600);
                out = fd < 0 ? NULL : fdopen(fd, "w");
                if (fd >= 0 && !out) close(fd);
            }
#endif
            atexit(drop_cleanup);
            if (!out) { fclose(in); drop_cleanup(); return; }
            while (fgets(line, sizeof line, in)) {
                n++;
                if (n <= 2) fputs(neg ? "0\n" : line, out);
                else if (n == 3 && local_win) fputs("0\n", out);
                else if (n == 3 && no_speed) fputs("38400\n", out);
                else fputs(line, out);
            }
            ok = !ferror(in) && !ferror(out);
            fclose(in);
            if (fclose(out)) ok = 0;
            if (!ok) { drop_cleanup(); return; }
            argv[i + 1] = g_fixed_drop;
            return;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  Start in the door's own folder                                     */
/* ------------------------------------------------------------------ */
/* Every file the door keeps (data/, anetchess.cfg, scores.json) is relative to the
 * working directory.  Synchronet starts a door in its own folder, but Mystic
 * and some others start it in the BBS's folder.  Unless the working folder
 * already holds the door's files (anetchess.cfg, saves/, hub_points.dat) or its
 * program, move to the program's folder, first making the drop-file path
 * (and OpenDoors' DOORDROP_INI / BBSDEV_DRP) absolute so they still point at
 * the right files. */
static int exists(const char *p)
{
#ifdef _WIN32
    return _access(p, 0) == 0;
#else
    return access(p, F_OK) == 0;
#endif
}

static char g_abs_path[3][1100];

static const char *absolute(const char *path, int slot)
{
#ifdef _WIN32
    if (!_fullpath(g_abs_path[slot], path, sizeof g_abs_path[slot])) return path;
    return g_abs_path[slot];
#else
    char cwd[512];
    if (path[0] == '/' || !getcwd(cwd, sizeof cwd) || strlen(cwd) + strlen(path) + 2 > sizeof g_abs_path[slot]) return path;
    snprintf(g_abs_path[slot], sizeof g_abs_path[slot], "%s/%s", cwd, path);
    return g_abs_path[slot];
#endif
}

static void absolute_env(const char *var, int slot)
{
    const char *v = getenv(var);
    if (!v || !*v) return;
    v = absolute(v, slot);
#ifdef _WIN32
    {
        static char kv[2][1200];
        snprintf(kv[slot - 1], sizeof kv[0], "%s=%s", var, v);
        _putenv(kv[slot - 1]);
    }
#else
    setenv(var, v, 1);
#endif
}

void go_home(int argc, char *argv[])
{
    char exe[1024], *slash;
    int i;
    if (exists("anetchess.cfg") || exists("saves") || exists("hub_points.dat")) return;
#ifdef _WIN32
    {
        DWORD n = GetModuleFileNameA(NULL, exe, sizeof exe);
        if (n == 0 || n >= sizeof exe) return;
        slash = strrchr(exe, '\\');
        if (!slash) slash = strrchr(exe, '/');
    }
#else
    {
        ssize_t n = ac_exe_path(exe, sizeof exe);
        if (n <= 0) return;
        exe[n] = 0;
        slash = strrchr(exe, '/');
    }
#endif
    if (!slash || exists(slash + 1)) return;           /* already in the program's folder */
    slash[slash == exe ? 1 : 0] = 0;
    for (i = 1; i < argc - 1; i++)
        if (strcasecmp(argv[i], "-D") == 0 || strcasecmp(argv[i], "-DROPFILE") == 0) { argv[i + 1] = (char *)absolute(argv[i + 1], 0); break; }
    absolute_env("DOORDROP_INI", 1);
    absolute_env("BBSDEV_DRP", 2);
#ifdef _WIN32
    if (_chdir(exe) != 0) return;
#else
    if (chdir(exe) != 0) return;
#endif
}

