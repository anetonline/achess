/* Optional Unix operator display. */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#ifdef __APPLE__
#define _DARWIN_C_SOURCE
#endif
#define BUILDING_OPENDOORS

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#elif defined(__FreeBSD__)
#include <sys/sysctl.h>
#endif
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#include "OpenDoor.h"
#include "ODUnixDisplay.h"
#include "ODDisplayConsole.h"
#include "ODBitmap.h"

extern char **environ;

static tODDisplayConsole *pLocalConsole;
static tODUnixDisplayShared *pDisplay;
static pid_t DisplayChild;
static int nDisplayPipe = -1;
static unsigned nWriteSlot;
static int bDisplayAttempted;
static int bInteractiveDisplay;
static int bRestoreDisplayTerminal;
static int bOutputOnlyTerminal;
static struct termios DisplayTerminal;

static int ODUnixDisplayHelperPath(char *path)
{
   static const char helper[] = "opendoors-local-display";
   char *filename;

#ifdef __APPLE__
   char executable[PATH_MAX];
   uint32_t size = sizeof(executable);

   if(_NSGetExecutablePath(executable, &size) != 0
      || realpath(executable, path) == NULL)
      return(0);
#elif defined(__FreeBSD__)
   const int mib[] = {CTL_KERN, KERN_PROC, KERN_PROC_PATHNAME, -1};
   size_t size = PATH_MAX;

   path[0] = '\0';
   if(sysctl(mib, sizeof(mib) / sizeof(mib[0]), path, &size, NULL, 0) != 0)
      return(0);
#else
   ssize_t length = readlink("/proc/self/exe", path, PATH_MAX);

   if(length < 0 || length >= PATH_MAX)
      return(0);
   path[length] = '\0';
#endif

   if(path[0] != '/')
      return(0);
   filename = strrchr(path, '/') + 1;
   if((size_t)(filename - path) + sizeof(helper) > PATH_MAX)
      return(0);
   memcpy(filename, helper, sizeof(helper));
   return(1);
}

static int ODUnixDisplayMemory(void)
{
   static unsigned nSequence;
   char name[32];
   unsigned attempt;
   int fd;

   for(attempt = 0; attempt < 16; ++attempt)
   {
      snprintf(name, sizeof(name), "/od-%lx-%x", (unsigned long)getpid(),
         ++nSequence);
      fd = shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600);
      if(fd != -1)
      {
         if(shm_unlink(name) == 0
            && ftruncate(fd, sizeof(tODUnixDisplayShared)) == 0)
            return(fd);
         close(fd);
         return(-1);
      }
      if(errno != EEXIST)
         break;
   }
   return(-1);
}

static pid_t ODUnixDisplaySpawn(const char *path, const char *mode,
   int reader, int memory, int interactive)
{
   posix_spawn_file_actions_t actions;
   posix_spawnattr_t attributes;
   pid_t child;
   int result;
   char *args[] = {(char *)path, (char *)mode, interactive ? "local" : NULL, NULL};

   if(posix_spawn_file_actions_init(&actions) != 0)
      return(0);
   result = posix_spawnattr_init(&attributes);
   if(result != 0)
   {
      posix_spawn_file_actions_destroy(&actions);
      return(0);
   }
#ifdef POSIX_SPAWN_CLOEXEC_DEFAULT
   result = posix_spawnattr_setflags(&attributes, POSIX_SPAWN_CLOEXEC_DEFAULT);
   if(result == 0)
#endif
      result = posix_spawn_file_actions_adddup2(&actions, reader,
         OD_UNIX_DISPLAY_PIPE_FD);
   if(result == 0)
      result = posix_spawn_file_actions_adddup2(&actions, memory,
         OD_UNIX_DISPLAY_MEMORY_FD);
   if(result == 0)
      result = posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO,
         "/dev/null", O_WRONLY, 0);
   if(result == 0)
      result = posix_spawn_file_actions_addopen(&actions, STDIN_FILENO,
         "/dev/null", O_RDONLY, 0);
   if(result == 0)
      result = posix_spawn_file_actions_addopen(&actions, STDERR_FILENO,
         "/dev/null", O_WRONLY, 0);
#ifdef OD_HAVE_SPAWN_CLOSEFROM
   if(result == 0)
      result = posix_spawn_file_actions_addclosefrom_np(&actions,
         OD_UNIX_DISPLAY_PIPE_FD + 1);
#endif
   if(result == 0)
      result = posix_spawn(&child, path, &actions, &attributes, args, environ);
   posix_spawnattr_destroy(&attributes);
   posix_spawn_file_actions_destroy(&actions);
   return(result == 0 ? child : 0);
}

static void ODUnixDisplayStartProcess(const char *mode, int interactive,
   unsigned width, unsigned height)
{
   const char *path = getenv("OPENDOORS_LOCAL_DISPLAY_HELPER");
   char sibling[PATH_MAX];
   int pipeEnds[2];
   int reader;
   int writer;
   int fd;
   int memory;
   void *mapping;

   if(path == NULL)
   {
      if(!ODUnixDisplayHelperPath(sibling))
         return;
      path = sibling;
   }
   if(path[0] != '/' || pipe(pipeEnds) != 0)
      return;

   reader = fcntl(pipeEnds[0], F_DUPFD_CLOEXEC, OD_UNIX_DISPLAY_PIPE_FD + 1);
   writer = fcntl(pipeEnds[1], F_DUPFD_CLOEXEC, OD_UNIX_DISPLAY_PIPE_FD + 1);
   close(pipeEnds[0]);
   close(pipeEnds[1]);
   if(reader == -1 || writer == -1)
   {
      if(reader != -1) close(reader);
      if(writer != -1) close(writer);
      return;
   }

   fd = ODUnixDisplayMemory();
   if(fd == -1)
      goto done_pipe;
   memory = fcntl(fd, F_DUPFD_CLOEXEC, OD_UNIX_DISPLAY_PIPE_FD + 1);
   close(fd);
   if(memory == -1)
      goto done_pipe;
   mapping = mmap(NULL, sizeof(tODUnixDisplayShared), PROT_READ | PROT_WRITE,
      MAP_SHARED, memory, 0);
   if(mapping != MAP_FAILED)
   {
      pDisplay = mapping;
      pDisplay->width = width;
      pDisplay->height = height;
      atomic_init(&pDisplay->pending, 2u);
      atomic_init(&pDisplay->interactive, 0);
      atomic_init(&pDisplay->key_write, 0);
      atomic_init(&pDisplay->key_read, 0);
      nWriteSlot = 0;
      DisplayChild = ODUnixDisplaySpawn(path, mode, reader, memory, interactive);
      if(DisplayChild != 0)
         nDisplayPipe = writer;
      else
      {
         munmap(pDisplay, sizeof(*pDisplay));
         pDisplay = NULL;
      }
   }
   close(memory);

done_pipe:
   close(reader);
   if(nDisplayPipe == -1)
      close(writer);
}

static void ODUnixDisplayStart(int interactive, unsigned width, unsigned height)
{
   const char *mode = getenv("OPENDOORS_LOCAL_DISPLAY");

   if(mode == NULL)
   {
      int terminal = interactive ? isatty(STDIN_FILENO)
         : od_control.od_com_method == COM_SOCKET;
      mode = terminal && isatty(STDOUT_FILENO) ? "tty" : "window";
   }
   if(strcmp(mode, "tty") == 0)
   {
      if(!isatty(STDOUT_FILENO))
         return;
      if(interactive)
      {
         if(!isatty(STDIN_FILENO) || tcgetattr(STDIN_FILENO, &DisplayTerminal) != 0)
            return;
      }
      else if(od_control.od_com_method != COM_SOCKET)
         return;
      pLocalConsole = ODDisplayConsoleOpen(kODDisplayTTY, interactive, width, height);
      if(pLocalConsole != NULL)
      {
         bRestoreDisplayTerminal = interactive;
         bOutputOnlyTerminal = !interactive;
      }
   }
   else if(strcmp(mode, "x11") == 0)
      pLocalConsole = ODDisplayConsoleOpen(kODDisplayX11, interactive, width, height);
   else if(strcmp(mode, "wayland") == 0)
      pLocalConsole = ODDisplayConsoleOpen(kODDisplayWayland, interactive, width, height);
   else if(strcmp(mode, "window") == 0)
   {
#ifdef __APPLE__
      ODUnixDisplayStartProcess("quartz", interactive, width, height);
#else
      pLocalConsole = ODDisplayConsoleOpen(kODDisplayWayland, interactive, width, height);
      if(pLocalConsole == NULL)
         pLocalConsole = ODDisplayConsoleOpen(kODDisplayX11, interactive, width, height);
#endif
   }
   else if(strcmp(mode, "quartz") == 0 || strcmp(mode, "sdl") == 0)
      ODUnixDisplayStartProcess(mode, interactive, width, height);
}

int ODUnixDisplayStartLocal(unsigned width, unsigned height)
{
   const struct timespec delay = {0, 10000000};
   unsigned attempt;
   pid_t result;

   /* The caller can keep using its terminal when an optional helper fails
    * to start. Once initialized, an interactive helper owns the session. */
   ODUnixDisplayStart(1, width, height);
   if(pLocalConsole != NULL)
   {
      bInteractiveDisplay = 1;
      bDisplayAttempted = 1;
      return(1);
   }
   for(attempt = 0; DisplayChild != 0 && attempt < 100; ++attempt)
   {
      if(atomic_load_explicit(&pDisplay->interactive, memory_order_acquire))
      {
         bInteractiveDisplay = 1;
         bDisplayAttempted = 1;
         return(1);
      }
      result = waitpid(DisplayChild, NULL, WNOHANG);
      if(result == DisplayChild || (result == -1 && errno == ECHILD))
      {
         DisplayChild = 0;
         break;
      }
      nanosleep(&delay, NULL);
   }
   ODUnixDisplayStop();
   bDisplayAttempted = 1;
   return(DisplayChild != 0 ? -1 : 0);
}

int ODUnixDisplayReadKey(unsigned short *key)
{
   unsigned read;
   unsigned write;
   pid_t result;

   if(!bInteractiveDisplay)
      return(0);
   if(pLocalConsole != NULL)
      return(ODDisplayConsoleReadKey(pLocalConsole, key, NULL));
   if(DisplayChild == 0)
      return(-1);
   result = waitpid(DisplayChild, NULL, WNOHANG);
   if(result == DisplayChild || (result == -1 && errno == ECHILD))
   {
      DisplayChild = 0;
      return(-1);
   }

   read = atomic_load_explicit(&pDisplay->key_read, memory_order_relaxed);
   write = atomic_load_explicit(&pDisplay->key_write, memory_order_acquire);
   if(read == write)
      return(0);
   *key = pDisplay->keys[read];
   atomic_store_explicit(&pDisplay->key_read,
      (read + 1) % OD_UNIX_DISPLAY_KEY_COUNT, memory_order_release);
   return(1);
}

void ODUnixDisplayPoll(void)
{
   unsigned short key;
   int result;

   if(pLocalConsole == NULL || bInteractiveDisplay)
      return;
   if(bOutputOnlyTerminal)
      result = -ODDisplayConsoleRender(pLocalConsole, NULL, 0, 0, 0);
   else
   {
      while((result = ODDisplayConsoleReadKey(pLocalConsole, &key, NULL)) > 0)
      {
      }
   }
   if(result < 0)
   {
      ODUnixDisplayStop();
      bDisplayAttempted = 1;
   }
}

int ODUnixDisplayIsTTY(void)
{
   return(pLocalConsole != NULL && (bRestoreDisplayTerminal || bOutputOnlyTerminal));
}

int ODUnixDisplaySuspendTerminal(void)
{
   if(!bRestoreDisplayTerminal)
      return(0);
   ODUnixDisplayStop();
   return(DisplayChild != 0 ? -1 : 1);
}

void ODUnixDisplayPublish(const void *cells, unsigned width, unsigned height,
   unsigned column, unsigned row, int visible)
{
   tODUnixDisplayFrame *frame;
   pid_t result;

   if(!bDisplayAttempted)
   {
      bDisplayAttempted = 1;
      ODUnixDisplayStart(0, width, height);
   }
   if(pLocalConsole != NULL)
   {
      if(ODDisplayConsoleRender(pLocalConsole, cells, column, row, visible) != 0)
      {
         ODBitmapShutdown();
         ODDisplayConsoleClose(pLocalConsole, bOutputOnlyTerminal);
         pLocalConsole = NULL;
      }
      return;
   }
   if(DisplayChild == 0)
      return;
   if(!bInteractiveDisplay)
   {
      result = waitpid(DisplayChild, NULL, WNOHANG);
      if(result == DisplayChild || (result == -1 && errno == ECHILD))
      {
         DisplayChild = 0;
         ODUnixDisplayStop();
         bDisplayAttempted = 1;
         return;
      }
   }

   if(pDisplay == NULL)
      return;

   frame = &pDisplay->frames[nWriteSlot];
   memcpy(frame->cells, cells, (size_t)width * height * 2);
   frame->column = (unsigned char)column;
   frame->row = (unsigned char)row;
   frame->visible = (unsigned char)(visible != 0);
   nWriteSlot = atomic_exchange_explicit(&pDisplay->pending,
      nWriteSlot | OD_UNIX_DISPLAY_READY, memory_order_acq_rel)
      & OD_UNIX_DISPLAY_SLOT;
}

void ODUnixDisplayStop(void)
{
   const struct timespec delay = {0, 10000000};
   unsigned attempt;
   pid_t result;

   if(pLocalConsole != NULL)
   {
      ODBitmapShutdown();
      ODDisplayConsoleClose(pLocalConsole, bOutputOnlyTerminal);
      pLocalConsole = NULL;
   }
   bOutputOnlyTerminal = 0;
   if(nDisplayPipe != -1)
   {
      close(nDisplayPipe);
      nDisplayPipe = -1;
   }
   if(pDisplay != NULL)
   {
      munmap(pDisplay, sizeof(*pDisplay));
      pDisplay = NULL;
   }
   for(attempt = 0; DisplayChild != 0 && attempt < 20; ++attempt)
   {
      result = waitpid(DisplayChild, NULL, WNOHANG);
      if(result == DisplayChild || (result == -1 && errno != EINTR))
         DisplayChild = 0;
      else
         nanosleep(&delay, NULL);
   }
   /* Restore the terminal before a blocking child or the shell takes over. */
   if(bRestoreDisplayTerminal)
   {
      tcsetattr(STDIN_FILENO, TCSANOW, &DisplayTerminal);
      bRestoreDisplayTerminal = 0;
   }
   bInteractiveDisplay = 0;
   bDisplayAttempted = DisplayChild != 0;
}
