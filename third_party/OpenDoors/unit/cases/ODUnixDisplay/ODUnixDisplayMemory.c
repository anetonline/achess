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

#include <stdarg.h>
#define UT_CUSTOM_MOCK_snprintf
#define UT_CUSTOM_MOCK_shm_open
#define UT_CUSTOM_MOCK_shm_unlink
#define UT_CUSTOM_MOCK_ftruncate
#define UT_CUSTOM_MOCK_getpid
#define UT_CUSTOM_MOCK_close

static unsigned ut_opens;
static unsigned ut_closes;
static unsigned ut_unlinks;
static int ut_open_error;
static int ut_always_collides;
static int ut_unlink_error;
static int ut_size_error;

int utm_snprintf(char *buffer, size_t size, const char *format, ...)
{
   va_list args;
   int result;
   va_start(args, format);
   result = vsnprintf(buffer, size, format, args);
   va_end(args);
   return(result);
}

pid_t utm_getpid(void) { return(123); }

#ifdef __APPLE__
/* Darwin declares shm_open as variadic. The caller passes an int literal. */
int utm_shm_open(const char *name, int flags, ...)
{
   va_list args;
   int mode;

   va_start(args, flags);
   mode = va_arg(args, int);
   va_end(args);
#else
int utm_shm_open(const char *name, int flags, mode_t mode)
{
#endif
   UT_ASSERT(strncmp(name, "/od-7b-", 7) == 0);
   UT_ASSERT_EQ_INT(O_RDWR | O_CREAT | O_EXCL, flags);
   UT_ASSERT_EQ_INT(0600, mode);
   if((ut_opens++ == 0 && ut_open_error != 0) || ut_always_collides)
   {
      ut_errno = ut_open_error;
      return(-1);
   }
   return(17);
}

int utm_shm_unlink(const char *name)
{
   UT_ASSERT(strncmp(name, "/od-7b-", 7) == 0);
   ++ut_unlinks;
   return(ut_unlink_error);
}

int utm_ftruncate(int fd, off_t length)
{
   UT_ASSERT_EQ_INT(17, fd);
   UT_ASSERT_EQ_UINT(sizeof(tODUnixDisplayShared), length);
   return(ut_size_error);
}

int utm_close(int fd)
{
   UT_ASSERT_EQ_INT(17, fd);
   ++ut_closes;
   return(0);
}

static void retries_collisions_and_discards_failed_allocations(void)
{
   ut_opens = ut_unlinks = ut_closes = 0;
   ut_open_error = EEXIST;
   UT_ASSERT_EQ_INT(17, utt_ODUnixDisplayMemory());
   UT_ASSERT_EQ_UINT(2, ut_opens);
   UT_ASSERT_EQ_UINT(1, ut_unlinks);
   UT_ASSERT_EQ_UINT(0, ut_closes);

   ut_opens = 0;
   ut_open_error = EACCES;
   UT_ASSERT_EQ_INT(-1, utt_ODUnixDisplayMemory());
   UT_ASSERT_EQ_UINT(1, ut_opens);

   ut_size_error = -1;
   UT_ASSERT_EQ_INT(-1, utt_ODUnixDisplayMemory());
   UT_ASSERT_EQ_UINT(1, ut_closes);
   ut_unlink_error = -1;
   UT_ASSERT_EQ_INT(-1, utt_ODUnixDisplayMemory());
   UT_ASSERT_EQ_UINT(2, ut_closes);

   ut_always_collides = 1;
   ut_opens = 0;
   ut_open_error = EEXIST;
   UT_ASSERT_EQ_INT(-1, utt_ODUnixDisplayMemory());
   UT_ASSERT_EQ_UINT(16, ut_opens);
}

static const UTTestCase ut_cases[] = {
   {"collision and cleanup", retries_collisions_and_discards_failed_allocations}
};
