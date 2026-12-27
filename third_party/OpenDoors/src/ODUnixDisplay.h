#ifndef OD_UNIX_DISPLAY_H
#define OD_UNIX_DISPLAY_H

#include <limits.h>
#include <stdatomic.h>
#include <stdint.h>

_Static_assert(ATOMIC_INT_LOCK_FREE == 2,
   "The Unix display requires a lock-free shared slot index");

#define OD_UNIX_DISPLAY_MAX_BYTES (UCHAR_MAX * UCHAR_MAX * 2)
#define OD_UNIX_DISPLAY_READY 4u
#define OD_UNIX_DISPLAY_SLOT 3u
#define OD_UNIX_DISPLAY_MEMORY_FD 3
#define OD_UNIX_DISPLAY_PIPE_FD 4
#define OD_UNIX_DISPLAY_KEY_COUNT 64

/* Each process owns one slot. An atomic exchange trades it for the third
 * slot. The door can replace an unread frame without touching the reader's
 * slot, and neither process holds a lock the other could die waiting for. */
typedef struct {
   unsigned char cells[OD_UNIX_DISPLAY_MAX_BYTES];
   unsigned char column;
   unsigned char row;
   unsigned char visible;
} tODUnixDisplayFrame;

typedef struct {
   unsigned width;
   unsigned height;
   atomic_uint pending;
   atomic_uint interactive;
   atomic_uint key_write;
   atomic_uint key_read;
   uint16_t keys[OD_UNIX_DISPLAY_KEY_COUNT];
   tODUnixDisplayFrame frames[3];
} tODUnixDisplayShared;

/* A positive result selects the local session. Zero permits stdio fallback.
 * A negative result means the helper may still own the terminal. */
int ODUnixDisplayStartLocal(unsigned width, unsigned height);
int ODUnixDisplayReadKey(unsigned short *key);
void ODUnixDisplayPoll(void);
int ODUnixDisplayIsTTY(void);
/* Release an interactive terminal for a blocking child. A positive result
 * requires restarting the local display. A negative result means it is busy. */
int ODUnixDisplaySuspendTerminal(void);
void ODUnixDisplayPublish(const void *cells, unsigned width, unsigned height,
   unsigned column, unsigned row, int visible);
void ODUnixDisplayStop(void);

#endif
