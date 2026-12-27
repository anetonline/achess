#if defined(__linux__)
#define UT_CUSTOM_MOCK___errno_location
#else
#define UT_CUSTOM_MOCK___error
#endif

#define UT_CUSTOM_MOCK_write

static tODTerminalOutput ut_terminal;
static int ut_errno;
static ssize_t ut_write_result;
static unsigned ut_writes;

#if defined(__linux__)
int *utm___errno_location(void) { return(&ut_errno); }
#else
int *utm___error(void) { return(&ut_errno); }
#endif

ssize_t utm_write(int fd, const void *bytes, size_t size)
{
   UT_ASSERT_EQ_INT(7, fd);
   UT_ASSERT_EQ_PTR(ut_terminal.bytes + ut_terminal.offset, bytes);
   UT_ASSERT_EQ_UINT(ut_terminal.length - ut_terminal.offset, size);
   ++ut_writes;
   return(ut_write_result);
}

static void keeps_the_remainder_after_a_short_or_blocked_write(void)
{
   ut_terminal.fd = 7;
   UT_ASSERT_EQ_INT(0, utt_terminal_flush(&ut_terminal));
   UT_ASSERT_EQ_UINT(0, ut_writes);

   ut_terminal.length = 24;
   ut_write_result = 10;
   UT_ASSERT_EQ_INT(1, utt_terminal_flush(&ut_terminal));
   UT_ASSERT_EQ_UINT(10, ut_terminal.offset);
   ut_write_result = -1;
   ut_errno = EAGAIN;
   UT_ASSERT_EQ_INT(1, utt_terminal_flush(&ut_terminal));
   UT_ASSERT_EQ_UINT(10, ut_terminal.offset);
   ut_errno = EINTR;
   UT_ASSERT_EQ_INT(1, utt_terminal_flush(&ut_terminal));
   UT_ASSERT_EQ_UINT(10, ut_terminal.offset);

   ut_write_result = 14;
   UT_ASSERT_EQ_INT(0, utt_terminal_flush(&ut_terminal));
   UT_ASSERT_EQ_UINT(0, ut_terminal.offset);
   UT_ASSERT_EQ_UINT(0, ut_terminal.length);
   UT_ASSERT_EQ_UINT(4, ut_writes);
}

static void reports_permanent_write_errors(void)
{
   ut_terminal.fd = 7;
   ut_terminal.length = 24;
   ut_write_result = -1;
   ut_errno = EIO;
   UT_ASSERT_EQ_INT(-1, utt_terminal_flush(&ut_terminal));
}

static const UTTestCase ut_cases[] = {
   {"physical tty backpressure", keeps_the_remainder_after_a_short_or_blocked_write},
   {"physical tty error", reports_permanent_write_errors}
};
