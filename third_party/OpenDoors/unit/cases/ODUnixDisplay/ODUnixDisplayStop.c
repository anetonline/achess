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

#define UT_CUSTOM_MOCK_close
#define UT_CUSTOM_MOCK_munmap
#define UT_CUSTOM_MOCK_nanosleep
#define UT_CUSTOM_MOCK_waitpid
#define UT_CUSTOM_MOCK_tcsetattr

#define UT_CUSTOM_MOCK_ODDisplayConsoleClose
#define UT_CUSTOM_MOCK_ODBitmapShutdown
static unsigned ut_console_closes, ut_bitmap_stops;

void utm_ODBitmapShutdown(void)
{
   ++ut_bitmap_stops;
}

void utm_ODDisplayConsoleClose(tODDisplayConsole *console, int output_only_terminal)
{
   UT_ASSERT_EQ_PTR(pLocalConsole, console);
   UT_ASSERT_EQ_UINT(1, ut_bitmap_stops);
   UT_ASSERT_EQ_INT(bOutputOnlyTerminal, output_only_terminal);
   ++ut_console_closes;
}

static tODUnixDisplayShared ut_shared;
static unsigned ut_closes;
static unsigned ut_unmaps;
static unsigned ut_sleeps;
static unsigned ut_terminal_restores;
static unsigned ut_waits;
static int ut_reap;
static int ut_wait_error;

int utm_tcsetattr(int fd, int action, const struct termios *attributes)
{
   UT_ASSERT_EQ_INT(STDIN_FILENO, fd);
   UT_ASSERT_EQ_INT(TCSANOW, action);
   UT_ASSERT_EQ_PTR(&DisplayTerminal, attributes);
   ++ut_terminal_restores;
   return(0);
}

int utm_close(int fd)
{
   UT_ASSERT_EQ_INT(13, fd);
   ++ut_closes;
   return(0);
}

int utm_munmap(void *mapping, size_t length)
{
   UT_ASSERT_EQ_PTR(&ut_shared, mapping);
   UT_ASSERT_EQ_UINT(sizeof(ut_shared), length);
   ++ut_unmaps;
   return(0);
}

int utm_nanosleep(const struct timespec *duration, struct timespec *remaining)
{
   UT_ASSERT_EQ_INT(10000000, duration->tv_nsec);
   UT_ASSERT_EQ_PTR(NULL, remaining);
   ++ut_sleeps;
   return(0);
}

pid_t utm_waitpid(pid_t pid, int *status, int flags)
{
   UT_ASSERT_EQ_INT(17, pid);
   UT_ASSERT_EQ_PTR(NULL, status);
   UT_ASSERT_EQ_INT(WNOHANG, flags);
   ++ut_waits;
   if(ut_wait_error)
   {
      ut_errno = ut_waits == 1 ? EINTR : ECHILD;
      return(-1);
   }
   return(ut_reap && ut_waits > 1 ? pid : 0);
}

static void closes_lifetime_pipe_and_reaps_without_waiting_indefinitely(void)
{
   nDisplayPipe = 13;
   bRestoreDisplayTerminal = 1;
   pDisplay = &ut_shared;
   DisplayChild = 17;
   bDisplayAttempted = 1;
   ut_reap = 1;
   utt_ODUnixDisplayStop();
   UT_ASSERT_EQ_UINT(1, ut_closes);
   UT_ASSERT_EQ_UINT(1, ut_unmaps);
   UT_ASSERT_EQ_UINT(1, ut_sleeps);
   UT_ASSERT_EQ_UINT(1, ut_terminal_restores);
   UT_ASSERT_EQ_INT(0, bRestoreDisplayTerminal);
   UT_ASSERT_EQ_INT(0, DisplayChild);
   UT_ASSERT_EQ_INT(0, bDisplayAttempted);

   utt_ODUnixDisplayStop();
   UT_ASSERT_EQ_UINT(1, ut_closes);
   UT_ASSERT_EQ_UINT(1, ut_unmaps);
   ut_reap = 0;
   ut_waits = 0;
   DisplayChild = 17;
   utt_ODUnixDisplayStop();
   UT_ASSERT_EQ_UINT(20, ut_waits);
   UT_ASSERT_EQ_INT(1, bDisplayAttempted);

   ut_wait_error = 1;
   ut_waits = 0;
   utt_ODUnixDisplayStop();
   UT_ASSERT_EQ_UINT(2, ut_waits);
   UT_ASSERT_EQ_INT(0, DisplayChild);
}

static void closes_the_in_process_display(void)
{
   nDisplayPipe = -1;
   pLocalConsole = (tODDisplayConsole *)1;
   bOutputOnlyTerminal = 0;
   utt_ODUnixDisplayStop();
   UT_ASSERT_EQ_UINT(1, ut_console_closes);
   UT_ASSERT_EQ_UINT(1, ut_bitmap_stops);
   UT_ASSERT_EQ_PTR(NULL, pLocalConsole);
   UT_ASSERT_EQ_INT(0, bOutputOnlyTerminal);
}

static const UTTestCase ut_cases[] = {
   {"in-process shutdown", closes_the_in_process_display},
   {"bounded shutdown", closes_lifetime_pipe_and_reaps_without_waiting_indefinitely}
};
