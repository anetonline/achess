int strcmp(const char *left, const char *right);

#define UT_CUSTOM_MOCK_st_console_display_create
#define UT_CUSTOM_MOCK_st_console_display_destroy
#define UT_CUSTOM_MOCK_st_console_create_on_display
#define UT_CUSTOM_MOCK_st_console_register_static_font
#define UT_CUSTOM_MOCK_st_console_destroy
#define UT_CUSTOM_MOCK_st_console_set_title
#define UT_CUSTOM_MOCK_getenv
#define UT_CUSTOM_MOCK_calloc
#define UT_CUSTOM_MOCK_malloc
#define UT_CUSTOM_MOCK_free
#define UT_CUSTOM_MOCK_ttyname_r
#define UT_CUSTOM_MOCK_open
#define UT_CUSTOM_MOCK_close

static st_console_t *const ut_console = (st_console_t *)1;
static tODDisplayConsole ut_display;
static struct st_console_cell ut_cells[100 * 30];
static unsigned ut_width = 80, ut_height = 25;
#ifdef ODPLAT_NIX
static tODTerminalOutput ut_terminal;
#endif
static size_t ut_alloc_failure;
static const char ut_path[] = "/dev/pts/7";
static int ut_ttyname_error, ut_open_error;
static unsigned ut_opens, ut_closes, ut_frees;
static enum st_console_backend ut_backend;
static int ut_output_only, ut_create_error, ut_font_error;
static uint16_t ut_font_id;
static unsigned ut_titles, ut_destroyed;
static unsigned ut_creates;
static st_console_display_t *const ut_host = (st_console_display_t *)1;
static unsigned ut_displays_destroyed;
static int ut_display_error;
static const char *ut_wayland_display, *ut_wayland_socket, *ut_runtime_dir;

void *utm_calloc(size_t count, size_t size)
{
   UT_ASSERT_EQ_UINT(1, count);
   if(size == ut_alloc_failure)
      return(NULL);
   if(size == sizeof(ut_display))
   {
      ut_display.console = NULL;
      ut_display.display = NULL;
#ifdef ODPLAT_NIX
      ut_display.terminal = NULL;
#endif
      return(&ut_display);
   }
#ifdef ODPLAT_NIX
   UT_ASSERT_EQ_UINT(sizeof(ut_terminal), size);
   return(&ut_terminal);
#else
   return(NULL);
#endif
}

void *utm_malloc(size_t size)
{
   UT_ASSERT_EQ_UINT(ut_width * ut_height * sizeof(ut_cells[0]), size);
   return(size == ut_alloc_failure ? NULL : ut_cells);
}

void utm_free(void *pointer)
{
   if(pointer == ut_cells)
      return;
#ifdef ODPLAT_NIX
   UT_ASSERT(pointer == &ut_display || pointer == &ut_terminal);
#else
   UT_ASSERT_EQ_PTR(&ut_display, pointer);
#endif
   ++ut_frees;
}

#ifdef ODPLAT_NIX
int utm_ttyname_r(int fd, char *path, size_t size)
{
   UT_ASSERT_EQ_INT(STDOUT_FILENO, fd);
   UT_ASSERT(size >= sizeof(ut_path));
   memcpy(path, ut_path, sizeof(ut_path));
   return(ut_ttyname_error);
}

int utm_open(const char *path, int flags, ...)
{
   UT_ASSERT(strcmp(ut_path, path) == 0);
   UT_ASSERT_EQ_INT(O_WRONLY | O_NOCTTY | O_NONBLOCK | O_CLOEXEC, flags);
   ++ut_opens;
   return(ut_open_error ? -1 : 7);
}

int utm_close(int fd)
{
   UT_ASSERT_EQ_INT(7, fd);
   ++ut_closes;
   return(0);
}

char *utm_getenv(const char *name)
{
   if(strcmp(name, "WAYLAND_DISPLAY") == 0)
      return((char *)ut_wayland_display);
   if(strcmp(name, "WAYLAND_SOCKET") == 0)
      return((char *)ut_wayland_socket);
   UT_ASSERT(strcmp(name, "XDG_RUNTIME_DIR") == 0);
   return((char *)ut_runtime_dir);
}

#endif

int utm_st_console_display_create(st_console_display_t **host,
   const struct st_console_display_config *display)
{
   UT_ASSERT_EQ_INT(ut_backend, display->backend);
   UT_ASSERT_EQ_INT(ut_output_only, display->ansi_io != NULL);
#ifdef ODPLAT_NIX
   if(ut_output_only)
   {
      UT_ASSERT(display->ansi_io->write != NULL);
      UT_ASSERT_EQ_PTR(&ut_terminal, display->ansi_io->context);
      UT_ASSERT_EQ_INT(7, ut_terminal.fd);
   }
#endif
   if(!ut_display_error)
      *host = ut_host;
   return(ut_display_error);
}

void utm_st_console_display_destroy(st_console_display_t *host)
{
   if(host != NULL)
   {
      UT_ASSERT_EQ_PTR(ut_host, host);
      ++ut_displays_destroyed;
   }
}

int utm_st_console_create_on_display(st_console_t **console,
   st_console_display_t *host, const struct st_console_config *config)
{
   ++ut_creates;
   UT_ASSERT_EQ_PTR(ut_host, host);
   UT_ASSERT_EQ_UINT(ut_width, config->columns);
   UT_ASSERT_EQ_UINT(ut_height, config->rows);
   UT_ASSERT_EQ_UINT(8, config->cell_width);
   UT_ASSERT_EQ_UINT(16, config->cell_height);
   UT_ASSERT_EQ_INT(ut_backend != ST_CONSOLE_BACKEND_ANSI, config->preserve_window_size);
   if(!ut_create_error)
      *console = ut_console;
   return(ut_create_error);
}

int utm_st_console_register_static_font(st_console_t *console, const struct st_console_font *font,
   uint16_t *id)
{
   UT_ASSERT_EQ_PTR(ut_console, console);
   UT_ASSERT_EQ_UINT(256, font->glyph_count);
   UT_ASSERT_EQ_UINT(256 * 16, font->bitmap_size);
   UT_ASSERT_EQ_UINT(16, font->glyph_stride);
   *id = ut_font_id;
   return(ut_font_error);
}

void utm_st_console_destroy(st_console_t *console)
{
   if(console != NULL)
   {
      UT_ASSERT_EQ_PTR(ut_console, console);
      ++ut_destroyed;
   }
}

int utm_st_console_set_title(st_console_t *console, const char *title)
{
   UT_ASSERT_EQ_PTR(ut_console, console);
   UT_ASSERT(strcmp("OpenDoors", title) == 0);
   ++ut_titles;
   return(0);
}

static void selects_terminal_keyboard_access_and_registers_windows(void)
{
   ut_backend = ST_CONSOLE_BACKEND_ANSI;
   UT_ASSERT_EQ_PTR(&ut_display, utt_ODDisplayConsoleOpen(kODDisplayTTY, 1, 80, 25));
   UT_ASSERT_NULL(bitmap_display);
#ifdef ODPLAT_NIX
   UT_ASSERT_EQ_UINT(0, ut_opens);
   ut_output_only = 1;
   UT_ASSERT_EQ_PTR(&ut_display, utt_ODDisplayConsoleOpen(kODDisplayTTY, 0, 80, 25));
   UT_ASSERT_EQ_UINT(1, ut_opens);
   UT_ASSERT_EQ_UINT(0, ut_titles);
   UT_ASSERT_NULL(bitmap_display);
#endif

   ut_output_only = 0;
   ut_backend = ST_CONSOLE_BACKEND_X11;
   UT_ASSERT_EQ_PTR(&ut_display, utt_ODDisplayConsoleOpen(kODDisplayX11, 0, 80, 25));
   UT_ASSERT_EQ_PTR(ut_host, bitmap_display);
   ut_backend = ST_CONSOLE_BACKEND_GDI;
   ut_width = 100;
   ut_height = 30;
   UT_ASSERT_EQ_PTR(&ut_display, utt_ODDisplayConsoleOpen(kODDisplayGDI, 1, 100, 30));
   UT_ASSERT_EQ_UINT(100, ut_display.width);
   UT_ASSERT_EQ_UINT(30, ut_display.height);
   ut_width = 80;
   ut_height = 25;
   UT_ASSERT_EQ_PTR(ut_host, bitmap_display);
   UT_ASSERT_EQ_UINT(2, ut_titles);
}

static void destroys_consoles_after_font_failures(void)
{
   ut_backend = ST_CONSOLE_BACKEND_SDL;
   bitmap_display = NULL;
   ut_alloc_failure = sizeof(ut_display);
   UT_ASSERT_NULL(utt_ODDisplayConsoleOpen(kODDisplaySDL, 1, 80, 25));
   ut_alloc_failure = 80 * 25 * sizeof(ut_cells[0]);
   UT_ASSERT_NULL(utt_ODDisplayConsoleOpen(kODDisplaySDL, 1, 80, 25));
   ut_alloc_failure = 0;
   ut_display_error = 1;
   UT_ASSERT_NULL(utt_ODDisplayConsoleOpen(kODDisplaySDL, 1, 80, 25));
   UT_ASSERT_EQ_UINT(0, ut_displays_destroyed);
   ut_display_error = 0;
   ut_create_error = 1;
   UT_ASSERT_EQ_PTR(NULL, utt_ODDisplayConsoleOpen(kODDisplaySDL, 1, 80, 25));
   UT_ASSERT_EQ_UINT(0, ut_destroyed);
   ut_create_error = 0;
   ut_font_error = 1;
   UT_ASSERT_EQ_PTR(NULL, utt_ODDisplayConsoleOpen(kODDisplaySDL, 1, 80, 25));
   ut_font_error = 0;
   ut_font_id = 1;
   UT_ASSERT_EQ_PTR(NULL, utt_ODDisplayConsoleOpen(kODDisplaySDL, 1, 80, 25));
   UT_ASSERT_EQ_UINT(2, ut_destroyed);
   UT_ASSERT_EQ_UINT(3, ut_displays_destroyed);
   UT_ASSERT_NULL(bitmap_display);
}

#ifdef ODPLAT_NIX
static void releases_resources_after_a_failed_terminal_setup(void)
{
   ut_backend = ST_CONSOLE_BACKEND_ANSI;
   ut_output_only = 1;
   ut_frees = ut_closes = ut_opens = ut_creates = 0;

   ut_alloc_failure = sizeof(ut_display);
   UT_ASSERT_EQ_PTR(NULL, utt_ODDisplayConsoleOpen(kODDisplayTTY, 0, 80, 25));
   UT_ASSERT_EQ_UINT(0, ut_frees);
   ut_alloc_failure = 0;
   ut_ttyname_error = ENOTTY;
   UT_ASSERT_EQ_PTR(NULL, utt_ODDisplayConsoleOpen(kODDisplayTTY, 0, 80, 25));
   UT_ASSERT_EQ_UINT(1, ut_frees);
   ut_ttyname_error = 0;
   ut_alloc_failure = sizeof(ut_terminal);
   UT_ASSERT_EQ_PTR(NULL, utt_ODDisplayConsoleOpen(kODDisplayTTY, 0, 80, 25));
   UT_ASSERT_EQ_UINT(2, ut_frees);
   UT_ASSERT_EQ_UINT(0, ut_opens);
   ut_alloc_failure = 0;
   ut_open_error = 1;
   UT_ASSERT_EQ_PTR(NULL, utt_ODDisplayConsoleOpen(kODDisplayTTY, 0, 80, 25));
   UT_ASSERT_EQ_UINT(4, ut_frees);
   UT_ASSERT_EQ_UINT(0, ut_closes);
   UT_ASSERT_EQ_UINT(0, ut_creates);
   ut_open_error = 0;
   ut_create_error = 1;
   UT_ASSERT_EQ_PTR(NULL, utt_ODDisplayConsoleOpen(kODDisplayTTY, 0, 80, 25));
   UT_ASSERT_EQ_UINT(6, ut_frees);
   UT_ASSERT_EQ_UINT(1, ut_closes);
   UT_ASSERT_EQ_UINT(1, ut_creates);
   ut_create_error = 0;
   ut_output_only = 0;
}

static void only_probes_wayland_when_a_compositor_socket_can_be_named(void)
{
   ut_creates = 0;
   ut_backend = ST_CONSOLE_BACKEND_WAYLAND;
   ut_font_id = 0;
   UT_ASSERT_EQ_PTR(NULL, utt_ODDisplayConsoleOpen(kODDisplayWayland, 0, 80, 25));
   ut_wayland_display = "wayland-1";
   ut_runtime_dir = "";
   UT_ASSERT_EQ_PTR(NULL, utt_ODDisplayConsoleOpen(kODDisplayWayland, 0, 80, 25));
   UT_ASSERT_EQ_UINT(0, ut_creates);

   ut_runtime_dir = "/run/user/1000";
   ut_wayland_display = NULL;
   UT_ASSERT_EQ_PTR(&ut_display, utt_ODDisplayConsoleOpen(kODDisplayWayland, 0, 80, 25));
   ut_runtime_dir = NULL;
   ut_wayland_display = "/tmp/door-wayland";
   UT_ASSERT_EQ_PTR(&ut_display, utt_ODDisplayConsoleOpen(kODDisplayWayland, 0, 80, 25));
   ut_wayland_display = NULL;
   ut_wayland_socket = "5";
   UT_ASSERT_EQ_PTR(&ut_display, utt_ODDisplayConsoleOpen(kODDisplayWayland, 0, 80, 25));
   UT_ASSERT_EQ_UINT(3, ut_creates);
}

#endif

static const UTTestCase ut_cases[] = {
   {"console setup", selects_terminal_keyboard_access_and_registers_windows},
   {"failed setup", destroys_consoles_after_font_failures},
#ifdef ODPLAT_NIX
   {"failed terminal setup", releases_resources_after_a_failed_terminal_setup},
   {"Wayland socket discovery", only_probes_wayland_when_a_compositor_socket_can_be_named}
#endif
};
