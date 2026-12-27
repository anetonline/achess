/* Common st_console presenter for in-process and helper displays. */

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#define BUILDING_OPENDOORS

#include <stdlib.h>
#include <string.h>

#include "OpenDoor.h"
#include "ODDisplayConsole.h"
#include "st_console.h"
#include "st_codepage.h"
#include "cp437.h"

#ifdef ODPLAT_NIX
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <unistd.h>

typedef struct {
   int fd;
   size_t offset;
   size_t length;
   /* Room for one 80x25 ANSI update, including styles and positioning. */
   unsigned char bytes[128 * OD_DISPLAY_COLUMNS * OD_DISPLAY_ROWS];
   bool pending;
   unsigned char cells[OD_DISPLAY_COLUMNS * OD_DISPLAY_ROWS * 2];
   unsigned column;
   unsigned row;
   int visible;
} tODTerminalOutput;

static int terminal_write(void *context, const void *data, size_t size)
{
   tODTerminalOutput *terminal = context;

   if(size > sizeof(terminal->bytes) - terminal->length)
      return(ENOBUFS);
   memcpy(terminal->bytes + terminal->length, data, size);
   terminal->length += size;
   return(0);
}

/* One nonblocking write per attempt. Keep any partial escape sequence in
 * order with the rest of the update. Positive means there are bytes left. */
static int terminal_flush(tODTerminalOutput *terminal)
{
   ssize_t written;

   if(terminal->length == 0)
      return(0);
   written = write(terminal->fd, terminal->bytes + terminal->offset,
      terminal->length - terminal->offset);
   if(written < 0)
      return(errno == EAGAIN || errno == EINTR ? 1 : -1);
   terminal->offset += (size_t)written;
   if(terminal->offset != terminal->length)
      return(1);
   terminal->offset = terminal->length = 0;
   return(0);
}

#endif

struct ODDisplayConsole {
   st_console_t *console;
   st_console_display_t *display;
   struct st_console_cell *cells;
   unsigned width;
   unsigned height;
#ifdef ODPLAT_NIX
   tODTerminalOutput *terminal;
#endif
};

static st_console_display_t *bitmap_display;

st_console_display_t *ODDisplayConsoleBitmapDisplay(void)
{
   return(bitmap_display);
}

tODDisplayConsole *ODDisplayConsoleOpen(tODDisplayBackend backend, int interactive,
   unsigned width, unsigned height)
{
   static const struct st_console_font font = {
      .bitmap = font_0_8x16,
      .bitmap_size = sizeof(font_0_8x16),
      .width = 8,
      .height = 16,
      .glyph_count = 256,
      .row_stride = 1,
      .glyph_stride = 16,
      .mapping = codepage_0_mapping,
      .mapping_count = sizeof(codepage_0_mapping) / sizeof(codepage_0_mapping[0]),
      .fallback_glyph = '?'
   };
#ifdef ODPLAT_NIX
   struct st_console_ansi_io ansi = {.write = terminal_write};
#endif
   struct st_console_config config = {
      .columns = width,
      .rows = height,
      .cell_width = 8,
      .cell_height = 16
   };
   struct st_console_display_config display = {0};
   static const enum st_console_backend backends[] = {
      ST_CONSOLE_BACKEND_ANSI, ST_CONSOLE_BACKEND_WAYLAND, ST_CONSOLE_BACKEND_X11,
      ST_CONSOLE_BACKEND_QUARTZ, ST_CONSOLE_BACKEND_SDL, ST_CONSOLE_BACKEND_GDI
   };
   tODDisplayConsole *display_console;
   uint16_t font_id;

#ifdef ODPLAT_NIX
   if(backend == kODDisplayWayland)
   {
      const char *name = getenv("WAYLAND_DISPLAY");
      const char *runtime = getenv("XDG_RUNTIME_DIR");
      bool absolute_path = name != NULL && name[0] == '/';
      bool runtime_dir = runtime != NULL && runtime[0] != '\0';

      /* libwayland reports a missing runtime directory on stderr. */
      if(!absolute_path && !runtime_dir && getenv("WAYLAND_SOCKET") == NULL)
         return(NULL);
   }
#else
   (void)interactive;
#endif
   display.backend = backends[backend];
   config.preserve_window_size = backend != kODDisplayTTY;
   display_console = calloc(1, sizeof(*display_console));
   if(display_console == NULL)
      return(NULL);
   display_console->width = width;
   display_console->height = height;
   display_console->cells = malloc((size_t)width * height
      * sizeof(*display_console->cells));
   if(display_console->cells == NULL)
   {
      free(display_console);
      return(NULL);
   }
#ifdef ODPLAT_NIX
   if(backend == kODDisplayTTY && !interactive)
   {
      char path[PATH_MAX];
      tODTerminalOutput *terminal;

      /* Open a separate file description so stdout and inherited copies
       * keep their original blocking behavior. */
      if(ttyname_r(STDOUT_FILENO, path, sizeof(path)) != 0)
         goto failed;
      terminal = calloc(1, sizeof(*terminal));
      if(terminal == NULL)
         goto failed;
      display_console->terminal = terminal;
      terminal->fd = open(path, O_WRONLY | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
      if(terminal->fd == -1)
         goto failed;
      ansi.context = terminal;
      display.ansi_io = &ansi;
   }
#endif
   if(st_console_display_create(&display_console->display, &display) != 0)
      goto failed;
   if(st_console_create_on_display(&display_console->console,
      display_console->display, &config) != 0)
      goto failed;
   if(st_console_register_static_font(display_console->console, &font, &font_id) != 0
      || font_id != 0)
      goto failed;
   if(backend != kODDisplayTTY)
   {
      (void)st_console_set_title(display_console->console, "OpenDoors");
      bitmap_display = display_console->display;
   }
   return(display_console);

failed:
   st_console_destroy(display_console->console);
   st_console_display_destroy(display_console->display);
#ifdef ODPLAT_NIX
   if(display_console->terminal != NULL)
   {
      if(display_console->terminal->fd != -1)
         close(display_console->terminal->fd);
      free(display_console->terminal);
   }
#endif
   free(display_console->cells);
   free(display_console);
   return(NULL);
}

int ODDisplayConsoleRender(tODDisplayConsole *display_console, const unsigned char *screen,
   unsigned column, unsigned row, int visible)
{
   static const unsigned int colours[] =
      {0, 4, 2, 6, 1, 5, 3, 7, 8, 12, 10, 14, 9, 13, 11, 15};
   struct st_console_rect rectangle = {0, 0};
   struct st_console_cell *cells = display_console->cells;
   size_t cells_count = (size_t)display_console->width * display_console->height;
   bool cursor_visible;
   size_t index;
   int result;
   uint32_t columns;
   uint32_t rows;
   st_console_t *console = display_console->console;
#ifdef ODPLAT_NIX
   tODTerminalOutput *terminal = display_console->terminal;

   if(terminal != NULL)
   {
      result = terminal_flush(terminal);
      if(result < 0)
         return(1);
      if(result > 0)
      {
         /* Keep the newest screen while the previous ANSI update drains.
          * The renderer computes its next diff against the drained update. */
         if(screen != NULL)
         {
            memcpy(terminal->cells, screen, sizeof(terminal->cells));
            terminal->column = column;
            terminal->row = row;
            terminal->visible = visible;
            terminal->pending = true;
         }
         return(0);
      }
      if(screen == NULL)
      {
         if(!terminal->pending)
            return(0);
         screen = terminal->cells;
         column = terminal->column;
         row = terminal->row;
         visible = terminal->visible;
      }
      terminal->pending = false;
   }
#endif
   if(st_console_size(console, &columns, &rows) != 0)
      return(1);
   rectangle.width = columns < display_console->width ? columns : display_console->width;
   rectangle.height = rows < display_console->height ? rows : display_console->height;
   cursor_visible = visible && column < rectangle.width && row < rectangle.height;

   for(index = 0; index < cells_count; ++index)
   {
      const unsigned char *source = screen + index * 2;
      cells[index] = (struct st_console_cell){
         .glyph = source[0] != 0 ? source[0] : ' ',
         .foreground = colours[source[1] & 15u],
         .background = colours[(source[1] >> 4) & 7u],
         .flags = (source[1] & 0x80) ? ST_CONSOLE_CELL_BLINK : 0
      };
   }

   if(st_console_begin_update(console) != 0)
      return(1);
   result = st_console_write_complete_cells(console, &rectangle, cells,
      display_console->width);
   if(result == 0 && cursor_visible)
      result = st_console_set_position(console, column, row);
   if(result == 0)
      result = st_console_set_cursor(console, cursor_visible,
         ST_CONSOLE_CURSOR_UNDERLINE);
   if(st_console_end_update(console) != 0 || result != 0)
      return(1);
   if(st_console_present(console) != 0)
      return(1);
#ifdef ODPLAT_NIX
   return(terminal != NULL && terminal_flush(terminal) < 0);
#else
   return(0);
#endif
}

unsigned short ODDisplayConsoleKey(const struct st_console_event *event)
{
   static const uint8_t extended[] = {
      OD_KEY_UP, OD_KEY_DOWN, OD_KEY_LEFT, OD_KEY_RIGHT, OD_KEY_INSERT,
      OD_KEY_DELETE, OD_KEY_HOME, OD_KEY_END, OD_KEY_PGUP, OD_KEY_PGDN,
      OD_KEY_F1, OD_KEY_F2, OD_KEY_F3, OD_KEY_F4, OD_KEY_F5, OD_KEY_F6,
      OD_KEY_F7, OD_KEY_F8, OD_KEY_F9, OD_KEY_F10, OD_KEY_F11, OD_KEY_F12
   };
   uint16_t key = 0;
   uint8_t character;

   switch(event->type)
   {
      case ST_CONSOLE_EVENT_KEY_CODE:
         if(event->data.key.code == '\t' && (event->data.key.modifiers & ST_CONSOLE_MODIFIER_SHIFT))
            key = OD_KEY_SHIFTTAB << 8;
         else if(event->data.key.code < 128)
            key = event->data.key.code;
         else if(event->data.key.code >= ST_CONSOLE_KEY_UP
            && event->data.key.code <= ST_CONSOLE_KEY_F12)
            key = (uint16_t)extended[event->data.key.code - ST_CONSOLE_KEY_UP] << 8;
         break;
      case ST_CONSOLE_EVENT_TEXT:
         if(st_codepage_from_unicode(&character, ST_CODEPAGE_CP437, event->data.text.codepoint))
            key = character;
         break;
      case ST_CONSOLE_EVENT_DOORWAY_KEY:
         key = (uint16_t)event->data.doorway_key.scan_code << 8;
         break;
      case ST_CONSOLE_EVENT_CODEPAGE_BYTE:
         key = event->data.codepage_byte;
         break;
      default:
         break;
   }
   return(key);
}

int ODDisplayConsoleReadKey(tODDisplayConsole *console, unsigned short *key,
   unsigned char *shift_status)
{
   struct st_console_event event;

   while(st_console_event_try(console->console, &event) == 0)
   {
      if(event.type == ST_CONSOLE_EVENT_CLOSE)
         return(-1);
      *key = ODDisplayConsoleKey(&event);
      if(*key != 0)
      {
         if(shift_status != NULL)
         {
            uint32_t modifiers = 0;
            if(event.type == ST_CONSOLE_EVENT_KEY_CODE)
               modifiers = event.data.key.modifiers;
            else if(event.type == ST_CONSOLE_EVENT_TEXT)
               modifiers = event.data.text.modifiers;
            *shift_status = (unsigned char)(((modifiers & ST_CONSOLE_MODIFIER_SHIFT) << 1)
               | ((modifiers & ST_CONSOLE_MODIFIER_CONTROL) << 1)
               | ((modifiers & ST_CONSOLE_MODIFIER_ALT) << 1)
               | ((modifiers & ST_CONSOLE_MODIFIER_CAPS_LOCK) << 2)
               | (modifiers & ST_CONSOLE_MODIFIER_NUM_LOCK));
         }
         return(1);
      }
   }
   return(0);
}

void ODDisplayConsoleClose(tODDisplayConsole *console, int output_only_terminal)
{
#ifdef ODPLAT_NIX
   tODTerminalOutput *terminal = console->terminal;

   if(terminal != NULL)
   {
      /* Discard queued display output. Cancel an escape sequence that was
       * partially written so the terminal can interpret the reset. */
      terminal->length = terminal->offset != 0 ? 1 : 0;
      terminal->bytes[0] = '\030';
      terminal->offset = 0;
   }
#else
   (void)output_only_terminal;
#endif
   if(bitmap_display == console->display)
      bitmap_display = NULL;
   st_console_destroy(console->console);
   st_console_display_destroy(console->display);
#ifdef ODPLAT_NIX
   if(terminal != NULL)
   {
      if(output_only_terminal)
         (void)terminal_write(terminal, "\r\n", 2);
      (void)terminal_flush(terminal);
      close(terminal->fd);
      free(terminal);
   }
#endif
   free(console->cells);
   free(console);
}
