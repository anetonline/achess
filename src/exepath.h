/* exepath.h - the running program's own path, for systems other than Windows.
 * Returns its length, or <= 0 when unknown. The caller adds the final NUL. */
#ifndef AC_EXEPATH_H
#define AC_EXEPATH_H
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
static int ac_exe_path(char *out, size_t size)
{
    char raw[PATH_MAX], real[PATH_MAX];
    uint32_t n = sizeof raw;
    if (_NSGetExecutablePath(raw, &n) != 0 || !realpath(raw, real) || strlen(real) >= size) return -1;
    memcpy(out, real, strlen(real));
    return (int)strlen(real);
}
#elif defined(__FreeBSD__)
#include <sys/types.h>
#include <sys/sysctl.h>
static int ac_exe_path(char *out, size_t size)
{
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PATHNAME, -1 };
    size_t n = size;
    if (sysctl(mib, 4, out, &n, NULL, 0) != 0 || n < 2) return -1;
    return (int)n - 1;
}
#else
#define ac_exe_path(out, size) readlink("/proc/self/exe", (out), (size) - 1)
#endif
#endif
