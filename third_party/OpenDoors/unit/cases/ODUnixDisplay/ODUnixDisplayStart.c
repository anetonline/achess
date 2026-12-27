int strcmp(const char *left, const char *right);

#define UT_CUSTOM_MOCK_getenv
#define UT_CUSTOM_MOCK_strcmp
#define UT_CUSTOM_MOCK_isatty
#define UT_CUSTOM_MOCK_tcgetattr
#define UT_CUSTOM_MOCK_ODDisplayConsoleOpen
#define UT_CUSTOM_MOCK_ODUnixDisplayStartProcess

static const char *ut_mode;
static int ut_terminal, ut_input_terminal, ut_terminal_error;
static int ut_interactive, ut_open_failure;
static tODDisplayBackend ut_failed_backend;
static unsigned ut_opens, ut_spawns;
static tODDisplayBackend ut_backend;
static const char *ut_helper_mode;
static tODDisplayConsole *const ut_console = (tODDisplayConsole *)1;

char *utm_getenv(const char *name)
{
   UT_ASSERT(strcmp(name, "OPENDOORS_LOCAL_DISPLAY") == 0);
   return((char *)ut_mode);
}

int utm_strcmp(const char *left, const char *right) { return(strcmp(left, right)); }

int utm_isatty(int fd)
{
   UT_ASSERT(fd == STDIN_FILENO || fd == STDOUT_FILENO);
   return(fd == STDIN_FILENO ? ut_input_terminal : ut_terminal);
}

int utm_tcgetattr(int fd, struct termios *attributes)
{
   UT_ASSERT_EQ_INT(STDIN_FILENO, fd);
   UT_ASSERT_EQ_PTR(&DisplayTerminal, attributes);
   return(ut_terminal_error ? -1 : 0);
}

tODDisplayConsole *utm_ODDisplayConsoleOpen(tODDisplayBackend backend, int interactive,
   unsigned width, unsigned height)
{
   UT_ASSERT_EQ_UINT(interactive ? 100 : 80, width);
   UT_ASSERT_EQ_UINT(interactive ? 30 : 25, height);
   UT_ASSERT_EQ_INT(ut_interactive, interactive);
   ++ut_opens;
   ut_backend = backend;
   return(ut_open_failure && backend == ut_failed_backend ? NULL : ut_console);
}

void utm_ODUnixDisplayStartProcess(const char *mode, int interactive,
   unsigned width, unsigned height)
{
   UT_ASSERT_EQ_UINT(interactive ? 100 : 80, width);
   UT_ASSERT_EQ_UINT(interactive ? 30 : 25, height);
   UT_ASSERT_EQ_INT(ut_interactive, interactive);
   ++ut_spawns;
   ut_helper_mode = mode;
}

static void isolates_terminal_output_and_input(void)
{
   ut_mode = "invalid";
   utt_ODUnixDisplayStart(0, 80, 25);
   ut_mode = "tty";
   od_control.od_com_method = COM_SOCKET;
   utt_ODUnixDisplayStart(0, 80, 25);
   ut_terminal = 1;
   od_control.od_com_method = COM_STDIO;
   utt_ODUnixDisplayStart(0, 80, 25);
   UT_ASSERT_EQ_UINT(0, ut_opens);
   UT_ASSERT_EQ_UINT(0, ut_spawns);

   od_control.od_com_method = COM_SOCKET;
   utt_ODUnixDisplayStart(0, 80, 25);
   UT_ASSERT_EQ_INT(kODDisplayTTY, ut_backend);
   UT_ASSERT_EQ_INT(1, bOutputOnlyTerminal);
   UT_ASSERT_EQ_INT(0, bRestoreDisplayTerminal);

   ut_interactive = 1;
   utt_ODUnixDisplayStart(1, 100, 30);
   UT_ASSERT_EQ_UINT(1, ut_opens);
   ut_input_terminal = 1;
   ut_terminal_error = 1;
   utt_ODUnixDisplayStart(1, 100, 30);
   UT_ASSERT_EQ_UINT(1, ut_opens);
   ut_terminal_error = 0;
   ut_mode = NULL;
   utt_ODUnixDisplayStart(1, 100, 30);
   UT_ASSERT_EQ_UINT(2, ut_opens);
   UT_ASSERT_EQ_INT(kODDisplayTTY, ut_backend);
   UT_ASSERT_EQ_PTR(ut_console, pLocalConsole);
   UT_ASSERT_EQ_INT(1, bRestoreDisplayTerminal);
   UT_ASSERT_EQ_INT(0, bOutputOnlyTerminal);

   ut_open_failure = 1;
   ut_failed_backend = kODDisplayTTY;
   bRestoreDisplayTerminal = 0;
   utt_ODUnixDisplayStart(1, 100, 30);
   UT_ASSERT_EQ_PTR(NULL, pLocalConsole);
   UT_ASSERT_EQ_INT(0, bRestoreDisplayTerminal);
}

static void directs_native_windows_to_the_door_and_main_thread_backends_to_the_helper(void)
{
   ut_interactive = 1;
   ut_opens = ut_spawns = 0;
   ut_open_failure = 0;
   ut_mode = "x11";
   utt_ODUnixDisplayStart(1, 100, 30);
   UT_ASSERT_EQ_INT(kODDisplayX11, ut_backend);
   ut_mode = "wayland";
   utt_ODUnixDisplayStart(1, 100, 30);
   UT_ASSERT_EQ_INT(kODDisplayWayland, ut_backend);
   UT_ASSERT_EQ_UINT(2, ut_opens);
   UT_ASSERT_EQ_UINT(0, ut_spawns);

   ut_mode = NULL;
   ut_input_terminal = 0;
   utt_ODUnixDisplayStart(1, 100, 30);
#ifdef __APPLE__
   UT_ASSERT(strcmp(ut_helper_mode, "quartz") == 0);
#else
   UT_ASSERT_EQ_INT(kODDisplayWayland, ut_backend);
#endif
   ut_input_terminal = 1;
   ut_terminal = 0;
   ut_open_failure = 1;
   ut_failed_backend = kODDisplayWayland;
   utt_ODUnixDisplayStart(1, 100, 30);
#ifdef __APPLE__
   UT_ASSERT_EQ_UINT(2, ut_spawns);
   UT_ASSERT_EQ_UINT(2, ut_opens);
#else
   UT_ASSERT_EQ_INT(kODDisplayX11, ut_backend);
   UT_ASSERT_EQ_UINT(5, ut_opens);
   UT_ASSERT_EQ_UINT(0, ut_spawns);
#endif

   ut_mode = "quartz";
   utt_ODUnixDisplayStart(1, 100, 30);
   UT_ASSERT(strcmp(ut_helper_mode, "quartz") == 0);
   ut_mode = "sdl";
   utt_ODUnixDisplayStart(1, 100, 30);
   UT_ASSERT(strcmp(ut_helper_mode, "sdl") == 0);
}

static void chooses_an_operator_destination_by_default_for_remote_calls(void)
{
   ut_interactive = 0;
   ut_opens = ut_spawns = 0;
   ut_open_failure = 0;
   ut_mode = NULL;
   ut_input_terminal = 0;
   ut_terminal = 1;
   od_control.od_com_method = COM_SOCKET;
   utt_ODUnixDisplayStart(0, 80, 25);
   UT_ASSERT_EQ_UINT(1, ut_opens);
   UT_ASSERT_EQ_INT(kODDisplayTTY, ut_backend);
   UT_ASSERT_EQ_INT(1, bOutputOnlyTerminal);
   UT_ASSERT_EQ_INT(0, bRestoreDisplayTerminal);

   ut_terminal = 0;
   utt_ODUnixDisplayStart(0, 80, 25);
   ut_terminal = 1;
   od_control.od_com_method = COM_STDIO;
   utt_ODUnixDisplayStart(0, 80, 25);
#ifdef __APPLE__
   UT_ASSERT_EQ_UINT(1, ut_opens);
   UT_ASSERT_EQ_UINT(2, ut_spawns);
   UT_ASSERT(strcmp(ut_helper_mode, "quartz") == 0);
#else
   UT_ASSERT_EQ_UINT(3, ut_opens);
   UT_ASSERT_EQ_UINT(0, ut_spawns);
   UT_ASSERT_EQ_INT(kODDisplayWayland, ut_backend);
#endif

   ut_opens = ut_spawns = 0;
   ut_mode = "off";
   utt_ODUnixDisplayStart(0, 80, 25);
   UT_ASSERT_EQ_UINT(0, ut_opens);
   UT_ASSERT_EQ_UINT(0, ut_spawns);
}

static const UTTestCase ut_cases[] = {
   {"in-process terminal routing", isolates_terminal_output_and_input},
   {"window backend selection", directs_native_windows_to_the_door_and_main_thread_backends_to_the_helper},
   {"remote operator display defaults", chooses_an_operator_destination_by_default_for_remote_calls}
};
