int strcmp(const char *left, const char *right);

#define UT_CUSTOM_MOCK_getenv
#define UT_CUSTOM_MOCK_pipe
#define UT_CUSTOM_MOCK_fcntl
#define UT_CUSTOM_MOCK_close
#define UT_CUSTOM_MOCK_ODUnixDisplayMemory
#define UT_CUSTOM_MOCK_mmap
#define UT_CUSTOM_MOCK_munmap
#define UT_CUSTOM_MOCK_ODUnixDisplaySpawn
#define UT_CUSTOM_MOCK_ODUnixDisplayHelperPath

static const char *ut_mode;
static const char *ut_path;
static int ut_interactive;
static int ut_succeeded;
static int ut_pipe_failure;
static int ut_reader_failure;
static int ut_writer_failure;
static int ut_allocation_failure;
static int ut_memory_dup_failure;
static int ut_mapping_failure;
static int ut_missing_executable;
static unsigned ut_helper_lookups;
static unsigned ut_pipes;
static unsigned ut_closes;
static unsigned ut_unmaps;
static tODUnixDisplayShared ut_shared;
static const char ut_sibling[] = "/door directory/opendoors-local-display";

char *utm_getenv(const char *name)
{
   UT_ASSERT(strcmp(name, "OPENDOORS_LOCAL_DISPLAY_HELPER") == 0);
   return((char *)ut_path);
}

int utm_ODUnixDisplayHelperPath(char *path)
{
   ++ut_helper_lookups;
   if(ut_missing_executable)
      return(0);
   memcpy(path, ut_sibling, sizeof(ut_sibling));
   return(1);
}

int utm_pipe(int ends[2])
{
   ++ut_pipes;
   ends[0] = 3;
   ends[1] = 4;
   return(ut_pipe_failure ? -1 : 0);
}

int utm_fcntl(int fd, int command, ...)
{
   UT_ASSERT_EQ_INT(F_DUPFD_CLOEXEC, command);
   if(fd == 3)
      return(ut_reader_failure ? -1 : 5);
   if(fd == 4)
      return(ut_writer_failure ? -1 : 6);
   UT_ASSERT_EQ_INT(7, fd);
   return(ut_memory_dup_failure ? -1 : 8);
}

int utm_close(int fd)
{
   UT_ASSERT(fd == 3 || fd == 4 || fd == 5 || fd == 6 || fd == 7 || fd == 8);
   ++ut_closes;
   return(0);
}

int utm_ODUnixDisplayMemory(void) { return(ut_allocation_failure ? -1 : 7); }

void *utm_mmap(void *address, size_t length, int protection, int flags,
   int fd, off_t offset)
{
   UT_ASSERT_EQ_PTR(NULL, address);
   UT_ASSERT_EQ_UINT(sizeof(ut_shared), length);
   UT_ASSERT_EQ_INT(PROT_READ | PROT_WRITE, protection);
   UT_ASSERT_EQ_INT(MAP_SHARED, flags);
   UT_ASSERT_EQ_INT(8, fd);
   UT_ASSERT_EQ_INT(0, offset);
   return(ut_mapping_failure ? MAP_FAILED : &ut_shared);
}

int utm_munmap(void *mapping, size_t length)
{
   UT_ASSERT_EQ_PTR(&ut_shared, mapping);
   UT_ASSERT_EQ_UINT(sizeof(ut_shared), length);
   ++ut_unmaps;
   return(0);
}

pid_t utm_ODUnixDisplaySpawn(const char *path, const char *mode,
   int reader, int memory, int interactive)
{
   if(ut_path != NULL)
      UT_ASSERT_EQ_PTR(ut_path, path);
   else
      UT_ASSERT(strcmp(path, ut_sibling) == 0);
   UT_ASSERT(strcmp(ut_mode, mode) == 0);
   UT_ASSERT_EQ_INT(ut_interactive, interactive);
   UT_ASSERT_EQ_INT(5, reader);
   UT_ASSERT_EQ_INT(8, memory);
   UT_ASSERT_EQ_UINT(2, atomic_load(&ut_shared.pending));
   return(ut_succeeded ? 19 : 0);
}

static void selects_the_helper_and_transfers_owned_descriptors(void)
{
   nDisplayPipe = -1;
   ut_mode = "sdl";
   ut_interactive = 1;
   ut_path = "relative";
   utt_ODUnixDisplayStartProcess(ut_mode, ut_interactive, 100, 30);
   UT_ASSERT_EQ_UINT(0, ut_pipes);
   UT_ASSERT_EQ_UINT(0, ut_helper_lookups);

   ut_path = "/opendoors-helper";
   ut_succeeded = 0;
   utt_ODUnixDisplayStartProcess(ut_mode, ut_interactive, 100, 30);
   UT_ASSERT_EQ_UINT(6, ut_closes);
   UT_ASSERT_EQ_UINT(1, ut_unmaps);
   UT_ASSERT_EQ_PTR(NULL, pDisplay);
   UT_ASSERT_EQ_INT(-1, nDisplayPipe);

   ut_path = NULL;
   ut_missing_executable = 1;
   utt_ODUnixDisplayStartProcess(ut_mode, ut_interactive, 100, 30);
   UT_ASSERT_EQ_UINT(1, ut_pipes);
   ut_missing_executable = 0;
   ut_succeeded = 1;
   utt_ODUnixDisplayStartProcess(ut_mode, ut_interactive, 100, 30);
   UT_ASSERT_EQ_UINT(2, ut_helper_lookups);
   UT_ASSERT_EQ_INT(19, DisplayChild);
   UT_ASSERT_EQ_INT(6, nDisplayPipe);
   UT_ASSERT_EQ_PTR(&ut_shared, pDisplay);
   UT_ASSERT_EQ_UINT(100, ut_shared.width);
   UT_ASSERT_EQ_UINT(30, ut_shared.height);
   UT_ASSERT_EQ_UINT(0, nWriteSlot);
}

static void closes_partial_resources_on_errors(void)
{
   nDisplayPipe = -1;
   DisplayChild = 0;
   pDisplay = NULL;
   ut_succeeded = 0;

   ut_pipe_failure = 1;
   utt_ODUnixDisplayStartProcess(ut_mode, ut_interactive, 100, 30);
   ut_pipe_failure = 0;
   ut_reader_failure = 1;
   utt_ODUnixDisplayStartProcess(ut_mode, ut_interactive, 100, 30);
   ut_reader_failure = 0;
   ut_writer_failure = 1;
   utt_ODUnixDisplayStartProcess(ut_mode, ut_interactive, 100, 30);
   ut_writer_failure = 0;
   ut_allocation_failure = 1;
   utt_ODUnixDisplayStartProcess(ut_mode, ut_interactive, 100, 30);
   ut_allocation_failure = 0;
   ut_memory_dup_failure = 1;
   utt_ODUnixDisplayStartProcess(ut_mode, ut_interactive, 100, 30);
   ut_memory_dup_failure = 0;
   ut_mapping_failure = 1;
   utt_ODUnixDisplayStartProcess(ut_mode, ut_interactive, 100, 30);
   ut_mapping_failure = 0;
   UT_ASSERT_EQ_INT(-1, nDisplayPipe);
   UT_ASSERT_EQ_INT(0, DisplayChild);
   UT_ASSERT_EQ_PTR(NULL, pDisplay);
}

static const UTTestCase ut_cases[] = {
   {"helper path and descriptors", selects_the_helper_and_transfers_owned_descriptors},
   {"descriptor failures", closes_partial_resources_on_errors}
};
