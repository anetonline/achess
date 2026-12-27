#define UT_CUSTOM_MOCK_ODDisplayConsoleReadKey

int utm_ODDisplayConsoleReadKey(tODDisplayConsole *console, unsigned short *key,
   unsigned char *shift_status)
{
   UT_ASSERT_NULL(shift_status);
   UT_ASSERT_EQ_PTR(pLocalConsole, console);
   *key = OD_KEY_UP << 8;
   return(1);
}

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
static pid_t ut_wait_result;

pid_t utm_waitpid(pid_t child, int *status, int flags)
{
   UT_ASSERT_EQ_INT(19, child);
   UT_ASSERT_EQ_INT(WNOHANG, flags);
   UT_ASSERT_EQ_PTR(NULL, status);
   return(ut_wait_result);
}

static void reads_local_keys_in_order_and_wraps_the_ring(void)
{
   unsigned short key = 0;
   bInteractiveDisplay = 0;
   UT_ASSERT_EQ_INT(0, utt_ODUnixDisplayReadKey(&key));
   bInteractiveDisplay = 1;
   DisplayChild = 19;
   pDisplay = &ut_shared;
   atomic_store(&ut_shared.key_read, OD_UNIX_DISPLAY_KEY_COUNT - 1);
   atomic_store(&ut_shared.key_write, 1);
   ut_shared.keys[OD_UNIX_DISPLAY_KEY_COUNT - 1] = 'x';
   ut_shared.keys[0] = OD_KEY_UP << 8;
   ut_wait_result = 0;
   UT_ASSERT_EQ_INT(1, utt_ODUnixDisplayReadKey(&key));
   UT_ASSERT_EQ_UINT('x', key);
   UT_ASSERT_EQ_INT(1, utt_ODUnixDisplayReadKey(&key));
   UT_ASSERT_EQ_UINT(OD_KEY_UP << 8, key);
   UT_ASSERT_EQ_INT(0, utt_ODUnixDisplayReadKey(&key));
}

static void reports_an_exited_or_reaped_helper(void)
{
   unsigned short key = 0;
   bInteractiveDisplay = 1;
   DisplayChild = 0;
   UT_ASSERT_EQ_INT(-1, utt_ODUnixDisplayReadKey(&key));

   DisplayChild = 19;
   ut_wait_result = 19;
   UT_ASSERT_EQ_INT(-1, utt_ODUnixDisplayReadKey(&key));
   UT_ASSERT_EQ_INT(0, DisplayChild);

   DisplayChild = 19;
   ut_wait_result = -1;
   ut_errno = EINTR;
   pDisplay = &ut_shared;
   atomic_store(&ut_shared.key_read, 0);
   atomic_store(&ut_shared.key_write, 0);
   UT_ASSERT_EQ_INT(0, utt_ODUnixDisplayReadKey(&key));
   ut_errno = ECHILD;
   UT_ASSERT_EQ_INT(-1, utt_ODUnixDisplayReadKey(&key));
   UT_ASSERT_EQ_INT(0, DisplayChild);
}

static void reads_the_in_process_keyboard(void)
{
   unsigned short key = 0;
   pLocalConsole = (tODDisplayConsole *)1;
   bInteractiveDisplay = 1;
   UT_ASSERT_EQ_INT(1, utt_ODUnixDisplayReadKey(&key));
   UT_ASSERT_EQ_UINT(OD_KEY_UP << 8, key);
   pLocalConsole = NULL;
}

static const UTTestCase ut_cases[] = {
   {"in-process key", reads_the_in_process_keyboard},
   {"local key order", reads_local_keys_in_order_and_wraps_the_ring},
   {"exited helper", reports_an_exited_or_reaped_helper}
};
