/* ANetCHESS -- files several nodes share.  See files.h. */
#if !defined(_WIN32) && !defined(__FreeBSD__) && !defined(__APPLE__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include "files.h"
#include <stdint.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

void make_dir(const char *path)
{
#ifdef _WIN32
    _mkdir(path);
#else
    mkdir(path, 0755);
#endif
}

int replace_file(const char *tmp, const char *path)
{
#ifdef _WIN32
    int i;
    for (i = 0; i < 40; i++) {           /* another node may have it open for a moment */
        if (MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return 1;
        Sleep(50);
    }
#else
    if (rename(tmp, path) == 0) return 1;
#endif
    remove(tmp);
    return 0;
}

/* The system drops the lock if the door dies, so none is ever left behind. */
void *lock_file(const char *path)
{
    int i;
#ifdef _WIN32
    for (i = 0; i < 100; i++) {
        HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h != INVALID_HANDLE_VALUE) return h;
        Sleep(50);
    }
    return NULL;
#else
    int fd = open(path, O_RDWR | O_CREAT, 0644);
    struct flock l = { 0 };
    if (fd < 0) return NULL;
    l.l_type = F_WRLCK; l.l_whence = SEEK_SET;
    for (i = 0; i < 100; i++) {
        struct timespec ts = { 0, 50000000 };
        if (fcntl(fd, F_SETLK, &l) == 0) return (void *)(intptr_t)(fd + 1);
        nanosleep(&ts, NULL);
    }
    close(fd);
    return NULL;
#endif
}

void unlock_file(void *lock)
{
    if (!lock) return;
#ifdef _WIN32
    CloseHandle((HANDLE)lock);
#else
    close((int)((intptr_t)lock - 1));
#endif
}
