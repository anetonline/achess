/* Whole-frame local graphics on the session's st_console display. */

#define BUILDING_OPENDOORS

#include <stddef.h>
#include "OpenDoor.h"
#include "ODBitmap.h"

#if defined(OD_UNIX_LOCAL_DISPLAY) || defined(OD_WINDOWS_LOCAL_DISPLAY)
#include "ODCore.h"
#include "ODDisplayConsole.h"
#include "st_console.h"
#include "third_party/st_console/src/base/io_error/io_error.h"
#include "third_party/st_console/src/base/time/st_time.h"

struct ODBitmap {
   st_console_t *console;
   unsigned palette_size;
   BOOL close_requested;
};

static tODBitmap LocalBitmap;

static int ODBitmapOpenMode(st_console_display_t *display, const tODBitmapMode *mode)
{
   const struct st_console_config config = {
      .columns = 1,
      .rows = 1,
      .cell_width = 1,
      .cell_height = 1,
      .pixel_width = mode->width,
      .pixel_height = mode->height,
      .aspect_width = mode->aspect_width,
      .aspect_height = mode->aspect_height,
      .preserve_window_size = true
   };
   st_console_t *console;
   int result;

   result = st_console_create_on_display(&console, display, &config);
   if(result == 0)
   {
      result = st_console_set_cursor(console, false, ST_CONSOLE_CURSOR_UNDERLINE);
      if(result == 0)
         result = st_console_set_title(console, "OpenDoors");
      if(result == 0)
         result = st_console_display_activate(display, console);
      if(result == 0)
      {
         LocalBitmap.console = console;
         LocalBitmap.palette_size = mode->palette_size;
         LocalBitmap.close_requested = FALSE;
         return(OD_BITMAP_OK);
      }
      st_console_destroy(console);
   }

   if(result == IO_ERROR_NOT_SUPPORTED || result == IO_ERROR_OUT_OF_RANGE)
      return(OD_BITMAP_UNAVAILABLE);
   return(OD_BITMAP_ERROR);
}

static int ODBitmapCopyFrame(void *context, const struct st_pixel_buffer *pixels,
   struct st_console_rect *changed)
{
   const tODBitmapFrame *frame = context;
   uint32_t colors[256];
   size_t x, y;

   /* Check the last row using division so an untrusted stride cannot wrap. */
   if(frame->stride < pixels->width || frame->length < pixels->width)
      return(IO_ERROR_INVALID_ARGUMENT);
   if(pixels->height - 1 > (frame->length - pixels->width) / frame->stride)
      return(IO_ERROR_INVALID_ARGUMENT);

   for(y = 0; y < pixels->height; ++y)
   {
      const BYTE *row = frame->pixels + y * frame->stride;
      for(x = 0; x < pixels->width; ++x)
         if(row[x] >= LocalBitmap.palette_size)
            return(IO_ERROR_INVALID_ARGUMENT);
   }
   for(x = 0; x < LocalBitmap.palette_size; ++x)
   {
      const tODBitmapColor *color = &frame->palette[x];
      colors[x] = ST_CONSOLE_COLOR_RGB_VALUE(color->red, color->green, color->blue);
   }

   /* Resolve both planes while holding one raster write lock. That makes
    * the indices and palette one update, and leaves no borrowed pointers. */
   for(y = 0; y < pixels->height; ++y)
   {
      const BYTE *row = frame->pixels + y * frame->stride;
      for(x = 0; x < pixels->width; ++x)
         st_pixel_buffer_set_solid(pixels, y * pixels->width + x, colors[row[x]]);
   }
   changed->width = pixels->width;
   changed->height = pixels->height;
   return(0);
}

static BOOL ODBitmapTranslateEvent(const struct st_console_event *input,
   tODBitmapEvent *event)
{
   static const tODBitmapEventType mouse_types[] = {
      OD_BITMAP_MOUSE_MOVE, OD_BITMAP_MOUSE_BUTTON, OD_BITMAP_MOUSE_WHEEL
   };
   unsigned short key;

   if(input->type == ST_CONSOLE_EVENT_CLOSE)
      event->type = OD_BITMAP_CLOSE;
   else if(input->type == ST_CONSOLE_EVENT_MOUSE)
   {
      event->type = mouse_types[input->data.mouse.action];
      event->data.mouse.x = input->data.mouse.pixel_x;
      event->data.mouse.y = input->data.mouse.pixel_y;
      event->data.mouse.buttons = input->data.mouse.buttons;
      event->data.mouse.wheel_x = input->data.mouse.wheel_x;
      event->data.mouse.wheel_y = input->data.mouse.wheel_y;
   }
   else
   {
      key = ODDisplayConsoleKey(input);
      if(key == 0)
         return(FALSE);
      event->type = key > 255 ? OD_BITMAP_EXTENDED_KEY : OD_BITMAP_CHARACTER;
      event->data.key = (BYTE)(key > 255 ? key >> 8 : key);
   }
   return(TRUE);
}

void ODBitmapShutdown(void)
{
   od_local_bitmap_close(&LocalBitmap);
}
#endif

ODAPIDEF int ODCALL od_local_bitmap_open(const tODBitmapMode *mode, tODBitmap **out)
{
   if(out == NULL)
      return(OD_BITMAP_ERROR);
   *out = NULL;
   if(mode == NULL || mode->width == 0 || mode->height == 0
      || ((mode->aspect_width == 0) != (mode->aspect_height == 0))
      || mode->palette_size == 0)
      return(OD_BITMAP_ERROR);
   if(mode->pixel_format != OD_BITMAP_INDEX8 || mode->palette_size > 256)
      return(OD_BITMAP_UNAVAILABLE);

#if defined(OD_UNIX_LOCAL_DISPLAY) || defined(OD_WINDOWS_LOCAL_DISPLAY)
   {
      st_console_display_t *display;
      int result;

      if(!bODInitialized || LocalBitmap.console != NULL)
         return(OD_BITMAP_ERROR);
      if(od_control.od_silent_mode)
         return(OD_BITMAP_UNAVAILABLE);
      display = ODDisplayConsoleBitmapDisplay();
      if(display == NULL)
         return(OD_BITMAP_UNAVAILABLE);
      result = ODBitmapOpenMode(display, mode);
      if(result == OD_BITMAP_OK)
         *out = &LocalBitmap;
      return(result);
   }
#else
   return(OD_BITMAP_UNAVAILABLE);
#endif
}

ODAPIDEF int ODCALL od_local_bitmap_present(tODBitmap *bitmap, const tODBitmapFrame *frame)
{
#if defined(OD_UNIX_LOCAL_DISPLAY) || defined(OD_WINDOWS_LOCAL_DISPLAY)
   if(bitmap != &LocalBitmap || bitmap->console == NULL || bitmap->close_requested)
      return(OD_BITMAP_ERROR);
   if(frame == NULL || frame->pixels == NULL || frame->palette == NULL)
      return(OD_BITMAP_ERROR);
   if(st_console_modify_pixels(bitmap->console, ODBitmapCopyFrame, (void *)frame) == 0
      && st_console_present(bitmap->console) == 0)
      return(OD_BITMAP_OK);
#else
   (void)bitmap;
   (void)frame;
#endif
   return(OD_BITMAP_ERROR);
}

ODAPIDEF int ODCALL od_local_bitmap_wait(tODBitmap *bitmap, tODBitmapEvent *event,
   tODMilliSec timeout)
{
#if defined(OD_UNIX_LOCAL_DISPLAY) || defined(OD_WINDOWS_LOCAL_DISPLAY)
   struct st_console_event input;
   tODTimer timer;
   tODMilliSec slice;
   int result;

   if(bitmap != &LocalBitmap || bitmap->console == NULL || bitmap->close_requested
      || event == NULL)
      return(OD_BITMAP_ERROR);
   if(timeout != 0 && timeout != OD_NO_TIMEOUT)
      ODTimerStart(&timer, timeout);

   for(;;)
   {
      result = st_console_event_try(bitmap->console, &input);
      if(result == IO_ERROR_WOULD_BLOCK && timeout != 0)
      {
         struct timespec deadline;

         slice = timeout == OD_NO_TIMEOUT ? 50 : ODTimerLeft(&timer);
         if(slice == 0)
            return(OD_BITMAP_TIMEOUT);
         if(slice > 50)
            slice = 50;
         if(st_time_utc_deadline_after_ms(&deadline, slice) != 0)
            return(OD_BITMAP_ERROR);
         result = st_console_event_timedwait(bitmap->console, &input, &deadline);
      }
      if(result == 0)
      {
         if(ODBitmapTranslateEvent(&input, event))
         {
            if(event->type == OD_BITMAP_CLOSE)
               bitmap->close_requested = TRUE;
            else if(od_control.baud == 0)
               ODInQueueResetLastActivity(hODInputQueue);
            return(OD_BITMAP_OK);
         }
      }
      else if(result == IO_ERROR_TIMED_OUT)
      {
         /* A door waiting for window input still services session timers. */
         od_kernel();
         if(bitmap->console == NULL)
            return(OD_BITMAP_ERROR);
      }
      else
         return(result == IO_ERROR_WOULD_BLOCK ? OD_BITMAP_TIMEOUT : OD_BITMAP_ERROR);
      if(timeout != 0 && timeout != OD_NO_TIMEOUT && ODTimerLeft(&timer) == 0)
         return(OD_BITMAP_TIMEOUT);
   }
#else
   (void)bitmap;
   (void)event;
   (void)timeout;
   return(OD_BITMAP_ERROR);
#endif
}

ODAPIDEF int ODCALL od_local_bitmap_set_pointer_visible(tODBitmap *bitmap, BOOL visible)
{
#if defined(OD_UNIX_LOCAL_DISPLAY) || defined(OD_WINDOWS_LOCAL_DISPLAY)
   int result;

   if(bitmap != &LocalBitmap || bitmap->console == NULL || bitmap->close_requested)
      return(OD_BITMAP_ERROR);
   result = st_console_set_pointer_visible(bitmap->console, visible != FALSE);
   if(result == 0)
      return(OD_BITMAP_OK);
   if(result == IO_ERROR_NOT_SUPPORTED)
      return(OD_BITMAP_UNAVAILABLE);
#else
   (void)bitmap;
   (void)visible;
#endif
   return(OD_BITMAP_ERROR);
}

ODAPIDEF void ODCALL od_local_bitmap_close(tODBitmap *bitmap)
{
#if defined(OD_UNIX_LOCAL_DISPLAY) || defined(OD_WINDOWS_LOCAL_DISPLAY)
   /* Destroying the active console reactivates its retained text peer. */
   if(bitmap == &LocalBitmap && bitmap->console != NULL)
   {
      st_console_destroy(bitmap->console);
      bitmap->console = NULL;
   }
#else
   (void)bitmap;
#endif
}
