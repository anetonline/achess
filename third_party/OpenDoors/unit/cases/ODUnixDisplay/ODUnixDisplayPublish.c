#if defined(__linux__)
#define UT_CUSTOM_MOCK___errno_location
#else
#define UT_CUSTOM_MOCK___error
#endif
static int ut_errno;
#if defined(__linux__)
int *utm___errno_location(void) { return(&ut_errno); }
#else
int *utm___error(void) { return(&ut_errno); }
#endif

#define UT_CUSTOM_MOCK_ODUnixDisplayStart
#define UT_CUSTOM_MOCK_ODUnixDisplayStop
#define UT_CUSTOM_MOCK_waitpid
#define UT_CUSTOM_MOCK_memcpy

#define UT_CUSTOM_MOCK_ODDisplayConsoleRender
#define UT_CUSTOM_MOCK_ODDisplayConsoleClose
#define UT_CUSTOM_MOCK_ODBitmapShutdown
static int ut_render_error;
static unsigned ut_renders, ut_console_closes;
static unsigned char ut_direct_screen[80 * 25 * 2];

int utm_ODDisplayConsoleRender(tODDisplayConsole *console, const unsigned char *cells,
   unsigned column, unsigned row, int visible)
{
   UT_ASSERT_EQ_PTR(pLocalConsole, console);
   UT_ASSERT_EQ_PTR(ut_direct_screen, cells);
   UT_ASSERT_EQ_UINT(2, column);
   UT_ASSERT_EQ_UINT(3, row);
   UT_ASSERT_EQ_INT(1, visible);
   ++ut_renders;
   return(ut_render_error);
}

static unsigned ut_bitmap_stops;
void utm_ODBitmapShutdown(void) { ++ut_bitmap_stops; }

void utm_ODDisplayConsoleClose(tODDisplayConsole *console, int output_only_terminal)
{
   UT_ASSERT_EQ_PTR(pLocalConsole, console);
   UT_ASSERT_EQ_INT(1, output_only_terminal);
   ++ut_console_closes;
}

static tODUnixDisplayShared ut_shared;
static int ut_starts;
static int ut_stops;
static pid_t ut_wait_result;
static int ut_wait_error;

void utm_ODUnixDisplayStart(int interactive, unsigned width, unsigned height)
{
   UT_ASSERT_EQ_UINT(80, width);
   UT_ASSERT_EQ_UINT(25, height);
   UT_ASSERT_EQ_INT(0, interactive);
   ++ut_starts;
}
void utm_ODUnixDisplayStop(void) { ++ut_stops; pDisplay = NULL; }

pid_t utm_waitpid(pid_t pid, int *status, int flags)
{
   UT_ASSERT_EQ_INT(17, pid);
   UT_ASSERT_EQ_PTR(NULL, status);
   UT_ASSERT_EQ_INT(WNOHANG, flags);
   ut_errno = ut_wait_error;
   return(ut_wait_result);
}

void *utm_memcpy(void *destination, const void *source, size_t size)
{
   return(memcpy(destination, source, size));
}

static void publishes_two_complete_frames_and_handles_child_exit(void)
{
   static unsigned char cells[80 * 25 * 2];

   bDisplayAttempted = 0;
   DisplayChild = 0;
   utt_ODUnixDisplayPublish(cells, 80, 25, 1, 4, 1);
   UT_ASSERT_EQ_INT(1, ut_starts);
   utt_ODUnixDisplayPublish(cells, 80, 25, 1, 4, 1);
   UT_ASSERT_EQ_INT(1, ut_starts);

   DisplayChild = 17;
   pDisplay = &ut_shared;
   nWriteSlot = 0;
   atomic_init(&ut_shared.pending, 2);
   cells[0] = 'A';
   cells[sizeof(cells) - 1] = 0x17;
   utt_ODUnixDisplayPublish(cells, 80, 25, 1, 4, 1);
   UT_ASSERT_EQ_UINT(OD_UNIX_DISPLAY_READY, atomic_load(&ut_shared.pending));
   UT_ASSERT_EQ_UINT(2, nWriteSlot);
   UT_ASSERT_EQ_INT('A', ut_shared.frames[0].cells[0]);
   UT_ASSERT_EQ_INT(0x17, ut_shared.frames[0].cells[sizeof(cells) - 1]);
   UT_ASSERT_EQ_INT(1, ut_shared.frames[0].column);
   UT_ASSERT_EQ_INT(4, ut_shared.frames[0].row);
   UT_ASSERT_EQ_INT(1, ut_shared.frames[0].visible);

   bInteractiveDisplay = 1;
   cells[0] = 'B';
   utt_ODUnixDisplayPublish(cells, 80, 25, 4, 7, 0);
   UT_ASSERT_EQ_UINT(2 | OD_UNIX_DISPLAY_READY, atomic_load(&ut_shared.pending));
   UT_ASSERT_EQ_INT('B', ut_shared.frames[2].cells[0]);
   UT_ASSERT_EQ_INT(0, ut_shared.frames[2].visible);

   bInteractiveDisplay = 0;
   ut_wait_result = 17;
   utt_ODUnixDisplayPublish(cells, 80, 25, 0, 0, 1);
   UT_ASSERT_EQ_INT(1, ut_stops);
   UT_ASSERT_EQ_INT(0, DisplayChild);
   UT_ASSERT_EQ_INT(1, bDisplayAttempted);
}

static void handles_child_reaped_by_application(void)
{
   static unsigned char cells[80 * 25 * 2];
   bDisplayAttempted = 1;
   DisplayChild = 17;
   pDisplay = NULL;
   ut_stops = 0;
   ut_wait_result = -1;
   ut_wait_error = EINTR;
   utt_ODUnixDisplayPublish(cells, 80, 25, 0, 0, 0);
   UT_ASSERT_EQ_INT(0, ut_stops);
   ut_wait_error = ECHILD;
   utt_ODUnixDisplayPublish(cells, 80, 25, 0, 0, 0);
   UT_ASSERT_EQ_INT(1, ut_stops);
}

static void publishes_directly_to_the_in_process_display(void)
{
   bDisplayAttempted = 1;
   bOutputOnlyTerminal = 1;
   pLocalConsole = (tODDisplayConsole *)1;
   utt_ODUnixDisplayPublish(ut_direct_screen, 80, 25, 2, 3, 1);
   UT_ASSERT_EQ_UINT(1, ut_renders);
   UT_ASSERT_EQ_UINT(0, ut_console_closes);
   ut_render_error = 1;
   utt_ODUnixDisplayPublish(ut_direct_screen, 80, 25, 2, 3, 1);
   UT_ASSERT_EQ_UINT(2, ut_renders);
   UT_ASSERT_EQ_UINT(1, ut_console_closes);
   UT_ASSERT_EQ_UINT(1, ut_bitmap_stops);
   UT_ASSERT_EQ_PTR(NULL, pLocalConsole);
}

static void publishes_an_expanded_frame_to_the_helper(void)
{
   static unsigned char cells[100 * 30 * 2];

   bDisplayAttempted = 1;
   bInteractiveDisplay = 1;
   DisplayChild = 17;
   pDisplay = &ut_shared;
   nWriteSlot = 0;
   atomic_store(&ut_shared.pending, 2);
   cells[sizeof(cells) - 2] = 'Z';
   utt_ODUnixDisplayPublish(cells, 100, 30, 99, 29, 1);
   UT_ASSERT_EQ_UINT(OD_UNIX_DISPLAY_READY, atomic_load(&ut_shared.pending));
   UT_ASSERT_EQ_INT('Z', ut_shared.frames[0].cells[sizeof(cells) - 2]);
   UT_ASSERT_EQ_UINT(99, ut_shared.frames[0].column);
   UT_ASSERT_EQ_UINT(29, ut_shared.frames[0].row);
}

static const UTTestCase ut_cases[] = {
   {"in-process publication", publishes_directly_to_the_in_process_display},
   {"complete publication", publishes_two_complete_frames_and_handles_child_exit},
   {"external reaper", handles_child_reaped_by_application},
   {"expanded helper frame", publishes_an_expanded_frame_to_the_helper}
};
