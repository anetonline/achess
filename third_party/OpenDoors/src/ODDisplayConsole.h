#ifndef OD_DISPLAY_CONSOLE_H
#define OD_DISPLAY_CONSOLE_H

#define OD_DISPLAY_COLUMNS 80
#define OD_DISPLAY_ROWS 25

typedef struct ODDisplayConsole tODDisplayConsole;
struct st_console_event;
struct st_console_display;

unsigned short ODDisplayConsoleKey(const struct st_console_event *event);

typedef enum {
   kODDisplayTTY,
   kODDisplayWayland,
   kODDisplayX11,
   kODDisplayQuartz,
   kODDisplaySDL,
   kODDisplayGDI
} tODDisplayBackend;

tODDisplayConsole *ODDisplayConsoleOpen(tODDisplayBackend backend, int interactive,
   unsigned width, unsigned height);
/* A null screen retries pending output on an output-only terminal. */
int ODDisplayConsoleRender(tODDisplayConsole *console, const unsigned char *screen,
   unsigned column, unsigned row, int visible);
int ODDisplayConsoleReadKey(tODDisplayConsole *console, unsigned short *key,
   unsigned char *shift_status);
struct st_console_display *ODDisplayConsoleBitmapDisplay(void);
void ODDisplayConsoleClose(tODDisplayConsole *console, int output_only_terminal);

#endif
