/* SyncTERM console presenter for the OpenDoors operator screen. */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <errno.h>
#include <poll.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ODUnixDisplay.h"
#include "ODDisplayConsole.h"

#ifdef OD_DISPLAY_QUARTZ
int st_console_quartz_run_application(int argc, char **argv,
   int (*application_main)(int, char **));
#endif
#ifdef OD_DISPLAY_SDL
int st_console_sdl_run_application(int argc, char **argv,
   int (*application_main)(int, char **));
#endif

static void queue_key(tODUnixDisplayShared *mapping, uint16_t key)
{
   unsigned write = atomic_load_explicit(&mapping->key_write, memory_order_relaxed);
   unsigned next = (write + 1) % OD_UNIX_DISPLAY_KEY_COUNT;

   if(next != atomic_load_explicit(&mapping->key_read, memory_order_acquire))
   {
      mapping->keys[write] = key;
      atomic_store_explicit(&mapping->key_write, next, memory_order_release);
   }
}

static int display_main(int argc, char **argv)
{
   tODDisplayBackend backend = strcmp(argv[1], "sdl") == 0 ? kODDisplaySDL : kODDisplayQuartz;
   unsigned read_slot = 1;
   struct pollfd lifetime = {.fd = OD_UNIX_DISPLAY_PIPE_FD, .events = POLLIN};
   tODUnixDisplayShared *mapping;
   tODDisplayConsole *console;
   struct stat state;
   unsigned short key;
   int input;
   int result = 0;
   int interactive = argc == 3;

   if(fstat(OD_UNIX_DISPLAY_MEMORY_FD, &state) != 0
      || state.st_size != (off_t)sizeof(*mapping))
      return(1);
   mapping = mmap(NULL, sizeof(*mapping), PROT_READ | PROT_WRITE, MAP_SHARED,
      OD_UNIX_DISPLAY_MEMORY_FD, 0);
   close(OD_UNIX_DISPLAY_MEMORY_FD);
   if(mapping == MAP_FAILED)
      return(1);

   if(mapping->width < 1 || mapping->width > UCHAR_MAX
      || mapping->height < 1 || mapping->height > UCHAR_MAX)
   {
      munmap(mapping, sizeof(*mapping));
      return(1);
   }
   console = ODDisplayConsoleOpen(backend, interactive,
      mapping->width, mapping->height);
   if(console == NULL)
   {
      munmap(mapping, sizeof(*mapping));
      return(1);
   }
   if(interactive)
      atomic_store_explicit(&mapping->interactive, 1, memory_order_release);
   while(result == 0)
   {
      while((input = ODDisplayConsoleReadKey(console, &key, NULL)) > 0)
      {
         if(interactive)
            queue_key(mapping, key);
      }
      if(input < 0)
         break;
      if(atomic_load_explicit(&mapping->pending, memory_order_acquire)
         & OD_UNIX_DISPLAY_READY)
      {
         const tODUnixDisplayFrame *frame;

         read_slot = atomic_exchange_explicit(&mapping->pending, read_slot,
            memory_order_acq_rel) & OD_UNIX_DISPLAY_SLOT;
         if(read_slot >= 3)
         {
            result = 1;
            break;
         }
         frame = &mapping->frames[read_slot];
         if(ODDisplayConsoleRender(console, frame->cells, frame->column, frame->row,
            frame->visible) != 0)
         {
            result = 1;
            break;
         }
      }
      int ready = poll(&lifetime, 1, 16);
      if(ready > 0)
         break;
      if(ready < 0 && errno != EINTR)
         result = 1;
   }

   ODDisplayConsoleClose(console, 0);
   munmap(mapping, sizeof(*mapping));
   return(result);
}

int main(int argc, char **argv)
{
   if(argc != 2 && (argc != 3 || strcmp(argv[2], "local") != 0))
      return(1);

   /* All descriptors past the inherited mapping belong to the door. Older
    * posix_spawn implementations do not have a close-from action. */
#if !defined(__APPLE__) && !defined(OD_HAVE_SPAWN_CLOSEFROM)
   long limit = sysconf(_SC_OPEN_MAX);
   for(int fd = OD_UNIX_DISPLAY_PIPE_FD + 1; fd < limit; ++fd)
      close(fd);
#endif

#ifdef OD_DISPLAY_QUARTZ
   if(strcmp(argv[1], "quartz") == 0)
      return(st_console_quartz_run_application(argc, argv, display_main));
#endif
#ifdef OD_DISPLAY_SDL
   if(strcmp(argv[1], "sdl") == 0)
      return(st_console_sdl_run_application(argc, argv, display_main));
#endif
   return(1);
}
