char *strrchr(const char *path, int character);

#define UT_CUSTOM_MOCK_strrchr
#define UT_CUSTOM_MOCK_memcpy

static char ut_executable[PATH_MAX];
static int ut_lookup_fails;

char *utm_strrchr(const char *path, int character)
{
   return(strrchr(path, character));
}

void *utm_memcpy(void *destination, const void *source, size_t size)
{
   return(memcpy(destination, source, size));
}

#ifdef __APPLE__
#define UT_CUSTOM_MOCK__NSGetExecutablePath
#define UT_CUSTOM_MOCK_realpath

static int ut_resolve_fails;

int utm__NSGetExecutablePath(char *path, uint32_t *size)
{
   UT_ASSERT_EQ_UINT(PATH_MAX, *size);
   strcpy(path, "/launch-door");
   return(ut_lookup_fails ? -1 : 0);
}

char *utm_realpath(const char *path, char *resolved)
{
   UT_ASSERT(strcmp(path, "/launch-door") == 0);
   return(ut_resolve_fails ? NULL : strcpy(resolved, ut_executable));
}
#elif defined(__FreeBSD__)
#define UT_CUSTOM_MOCK_sysctl

int utm_sysctl(const int *mib, unsigned int mib_size, void *output, size_t *size,
   const void *input, size_t input_size)
{
   UT_ASSERT_EQ_UINT(4, mib_size);
   UT_ASSERT_EQ_INT(CTL_KERN, mib[0]);
   UT_ASSERT_EQ_INT(KERN_PROC, mib[1]);
   UT_ASSERT_EQ_INT(KERN_PROC_PATHNAME, mib[2]);
   UT_ASSERT_EQ_INT(-1, mib[3]);
   UT_ASSERT_EQ_UINT(PATH_MAX, *size);
   UT_ASSERT_EQ_PTR(NULL, input);
   UT_ASSERT_EQ_UINT(0, input_size);
   if(ut_lookup_fails)
      return(-1);
   *size = strlen(ut_executable) + 1;
   memcpy(output, ut_executable, *size);
   return(0);
}
#else
#define UT_CUSTOM_MOCK_readlink

static int ut_truncated;

ssize_t utm_readlink(const char *name, char *path, size_t size)
{
   UT_ASSERT(strcmp(name, "/proc/self/exe") == 0);
   UT_ASSERT_EQ_UINT(PATH_MAX, size);
   if(ut_lookup_fails)
      return(-1);
   if(ut_truncated)
      return(size);
   size = strlen(ut_executable);
   memcpy(path, ut_executable, size);
   return(size);
}
#endif

static void replaces_only_the_executables_basename(void)
{
   char path[PATH_MAX];

   strcpy(ut_executable, "/door bundle/game");
   UT_ASSERT_EQ_INT(1, utt_ODUnixDisplayHelperPath(path));
   UT_ASSERT(strcmp(path, "/door bundle/opendoors-local-display") == 0);

   strcpy(ut_executable, "/door");
   UT_ASSERT_EQ_INT(1, utt_ODUnixDisplayHelperPath(path));
   UT_ASSERT(strcmp(path, "/opendoors-local-display") == 0);
}

static void rejects_an_unusable_executable_path(void)
{
   char path[PATH_MAX];

   ut_lookup_fails = 1;
   UT_ASSERT_EQ_INT(0, utt_ODUnixDisplayHelperPath(path));
   ut_lookup_fails = 0;
#ifdef __APPLE__
   ut_resolve_fails = 1;
   UT_ASSERT_EQ_INT(0, utt_ODUnixDisplayHelperPath(path));
   ut_resolve_fails = 0;
#elif !defined(__FreeBSD__)
   ut_truncated = 1;
   UT_ASSERT_EQ_INT(0, utt_ODUnixDisplayHelperPath(path));
   ut_truncated = 0;
#endif

   strcpy(ut_executable, "door");
   UT_ASSERT_EQ_INT(0, utt_ODUnixDisplayHelperPath(path));

   memset(ut_executable, 'd', sizeof(ut_executable));
   ut_executable[0] = '/';
   ut_executable[sizeof(ut_executable) - 3] = '/';
   ut_executable[sizeof(ut_executable) - 1] = '\0';
   UT_ASSERT_EQ_INT(0, utt_ODUnixDisplayHelperPath(path));
}

static const UTTestCase ut_cases[] = {
   {"helper beside the executable", replaces_only_the_executables_basename},
   {"unusable executable path", rejects_an_unusable_executable_path}
};
