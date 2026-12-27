#define UT_CUSTOM_MOCK_ODUnixDisplayStart
#define UT_CUSTOM_MOCK_ODUnixDisplayStop
#define UT_CUSTOM_MOCK_nanosleep
#define UT_CUSTOM_MOCK_waitpid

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

static tODUnixDisplayShared ut_shared;
static tODDisplayConsole *ut_console;
static unsigned ut_sleeps;
static unsigned ut_stops;
static int ut_starts;
static int ut_becomes_ready;
static pid_t ut_child;
static pid_t ut_wait_result;

void utm_ODUnixDisplayStart(int interactive, unsigned width, unsigned height)
{
   UT_ASSERT_EQ_UINT(100, width);
   UT_ASSERT_EQ_UINT(30, height);
   UT_ASSERT_EQ_INT(1, interactive);
   ++ut_starts;
   pLocalConsole = ut_console;
   DisplayChild = ut_child;
   pDisplay = &ut_shared;
}

void utm_ODUnixDisplayStop(void)
{
   ++ut_stops;
   pDisplay = NULL;
}

int utm_nanosleep(const struct timespec *duration, struct timespec *remaining)
{
   UT_ASSERT_EQ_INT(10000000, duration->tv_nsec);
   UT_ASSERT_EQ_PTR(NULL, remaining);
   ++ut_sleeps;
   if(ut_becomes_ready)
      atomic_store(&ut_shared.interactive, 1);
   return(0);
}

pid_t utm_waitpid(pid_t child, int *status, int flags)
{
   UT_ASSERT_EQ_INT(21, child);
   UT_ASSERT_EQ_INT(WNOHANG, flags);
   UT_ASSERT_EQ_PTR(NULL, status);
   return(ut_wait_result);
}

static void recognizes_a_ready_helper_and_bounds_startup_failure(void)
{
   ut_child = 21;
   ut_becomes_ready = 1;
   ut_wait_result = -1;
   ut_errno = EINTR;
   ut_sleeps = ut_stops = 0;
   atomic_store(&ut_shared.interactive, 0);
   UT_ASSERT_EQ_INT(1, utt_ODUnixDisplayStartLocal(100, 30));
   UT_ASSERT_EQ_UINT(1, ut_sleeps);
   UT_ASSERT_EQ_UINT(0, ut_stops);
   UT_ASSERT_EQ_INT(1, bInteractiveDisplay);
   UT_ASSERT_EQ_INT(1, bDisplayAttempted);

   bInteractiveDisplay = 0;
   ut_becomes_ready = 0;
   ut_wait_result = 0;
   ut_sleeps = 0;
   atomic_store(&ut_shared.interactive, 0);
   UT_ASSERT_EQ_INT(-1, utt_ODUnixDisplayStartLocal(100, 30));
   UT_ASSERT_EQ_UINT(100, ut_sleeps);
   UT_ASSERT_EQ_UINT(1, ut_stops);
   UT_ASSERT_EQ_INT(0, bInteractiveDisplay);
   UT_ASSERT_EQ_INT(1, bDisplayAttempted);
}

static void handles_failed_launch_and_early_child_death(void)
{
   atomic_store(&ut_shared.interactive, 0);
   ut_sleeps = 0;
   ut_stops = 0;
   ut_child = 0;
   UT_ASSERT_EQ_INT(0, utt_ODUnixDisplayStartLocal(100, 30));
   UT_ASSERT_EQ_UINT(0, ut_sleeps);
   ut_child = 21;
   ut_wait_result = 21;
   UT_ASSERT_EQ_INT(0, utt_ODUnixDisplayStartLocal(100, 30));
   UT_ASSERT_EQ_UINT(0, ut_sleeps);
   UT_ASSERT_EQ_UINT(2, ut_stops);
   UT_ASSERT_EQ_INT(0, DisplayChild);
   ut_wait_result = -1;
   ut_errno = ECHILD;
   UT_ASSERT_EQ_INT(0, utt_ODUnixDisplayStartLocal(100, 30));
   UT_ASSERT_EQ_UINT(3, ut_stops);
}

static void recognizes_an_in_process_display_without_waiting(void)
{
   ut_console = (tODDisplayConsole *)1;
   ut_sleeps = ut_stops = 0;
   UT_ASSERT_EQ_INT(1, utt_ODUnixDisplayStartLocal(100, 30));
   UT_ASSERT_EQ_UINT(0, ut_sleeps);
   UT_ASSERT_EQ_UINT(0, ut_stops);
   UT_ASSERT_EQ_INT(1, bInteractiveDisplay);
   UT_ASSERT_EQ_INT(1, bDisplayAttempted);
   ut_console = NULL;
}

static const UTTestCase ut_cases[] = {
   {"in-process display", recognizes_an_in_process_display_without_waiting},
   {"viewer readiness", recognizes_a_ready_helper_and_bounds_startup_failure},
   {"early exit", handles_failed_launch_and_early_child_death}
};
