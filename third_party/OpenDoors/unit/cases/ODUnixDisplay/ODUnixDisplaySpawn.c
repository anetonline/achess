int strcmp(const char *left, const char *right);

#define UT_CUSTOM_MOCK_posix_spawn_file_actions_init
#define UT_CUSTOM_MOCK_posix_spawn_file_actions_destroy
#define UT_CUSTOM_MOCK_posix_spawnattr_init
#define UT_CUSTOM_MOCK_posix_spawnattr_destroy
#define UT_CUSTOM_MOCK_posix_spawn_file_actions_adddup2
#define UT_CUSTOM_MOCK_posix_spawn_file_actions_addopen
#define UT_CUSTOM_MOCK_posix_spawn
#ifdef POSIX_SPAWN_CLOEXEC_DEFAULT
#define UT_CUSTOM_MOCK_posix_spawnattr_setflags
#endif

static unsigned ut_actions;
static unsigned ut_attributes;
static unsigned ut_duplicates;
static unsigned ut_redirects;
static unsigned ut_spawn_calls;
static int ut_failure;
static const char *ut_mode;
static int ut_interactive;
static const char *ut_path = "/opendoors-helper";

int utm_posix_spawn_file_actions_init(posix_spawn_file_actions_t *actions)
{
   UT_ASSERT(actions != NULL);
   return(ut_failure == 1 ? EIO : 0);
}
int utm_posix_spawn_file_actions_destroy(posix_spawn_file_actions_t *actions)
{
   UT_ASSERT(actions != NULL);
   ++ut_actions;
   return(0);
}
int utm_posix_spawnattr_init(posix_spawnattr_t *attributes)
{
   UT_ASSERT(attributes != NULL);
   return(ut_failure == 2 ? EIO : 0);
}
int utm_posix_spawnattr_destroy(posix_spawnattr_t *attributes)
{
   UT_ASSERT(attributes != NULL);
   ++ut_attributes;
   return(0);
}
#ifdef POSIX_SPAWN_CLOEXEC_DEFAULT
int utm_posix_spawnattr_setflags(posix_spawnattr_t *attributes, short flags)
{
   UT_ASSERT(attributes != NULL);
   UT_ASSERT_EQ_INT(POSIX_SPAWN_CLOEXEC_DEFAULT, flags);
   return(ut_failure == 5 ? EIO : 0);
}
#endif
int utm_posix_spawn_file_actions_adddup2(posix_spawn_file_actions_t *actions,
   int oldfd, int newfd)
{
   UT_ASSERT(actions != NULL);
   UT_ASSERT((oldfd == 14 && newfd == OD_UNIX_DISPLAY_PIPE_FD)
      || (oldfd == 15 && newfd == OD_UNIX_DISPLAY_MEMORY_FD));
   ++ut_duplicates;
   return(ut_failure == 3 ? EIO : 0);
}
int utm_posix_spawn_file_actions_addopen(posix_spawn_file_actions_t *actions,
   int fd, const char *path, int flags, mode_t mode)
{
   UT_ASSERT(actions != NULL);
   UT_ASSERT(fd == STDIN_FILENO || fd == STDOUT_FILENO || fd == STDERR_FILENO);
   UT_ASSERT(strcmp(path, "/dev/null") == 0);
   UT_ASSERT_EQ_INT(fd == STDIN_FILENO ? O_RDONLY : O_WRONLY, flags);
   UT_ASSERT_EQ_INT(0, mode);
   ++ut_redirects;
   return(0);
}
int utm_posix_spawn(pid_t *child, const char *path,
   const posix_spawn_file_actions_t *actions, const posix_spawnattr_t *attributes,
   char *const args[], char *const env[])
{
   UT_ASSERT(actions != NULL && attributes != NULL);
   UT_ASSERT_EQ_PTR(ut_path, path);
   UT_ASSERT_EQ_PTR(path, args[0]);
   UT_ASSERT_EQ_PTR(ut_mode, args[1]);
   if(ut_interactive)
      UT_ASSERT(strcmp(args[2], "local") == 0);
   else
      UT_ASSERT_EQ_PTR(NULL, args[2]);
   UT_ASSERT_EQ_PTR(NULL, args[3]);
   UT_ASSERT_EQ_PTR(environ, env);
   ++ut_spawn_calls;
   *child = 21;
   return(ut_failure == 4 ? EIO : 0);
}

static void passes_only_display_descriptors_and_cleans_up_spawn_state(void)
{
   ut_mode = "sdl";
   UT_ASSERT_EQ_INT(21, utt_ODUnixDisplaySpawn(ut_path, ut_mode, 14, 15, ut_interactive));
   UT_ASSERT_EQ_UINT(2, ut_duplicates);
   UT_ASSERT_EQ_UINT(3, ut_redirects);
   UT_ASSERT_EQ_UINT(1, ut_actions);
   UT_ASSERT_EQ_UINT(1, ut_attributes);

   ut_mode = "quartz";
   ut_interactive = 1;
   ut_redirects = 0;
   UT_ASSERT_EQ_INT(21, utt_ODUnixDisplaySpawn(ut_path, ut_mode, 14, 15, ut_interactive));
   UT_ASSERT_EQ_UINT(3, ut_redirects);

   for(ut_failure = 1; ut_failure <= 4; ++ut_failure)
      UT_ASSERT_EQ_INT(0, utt_ODUnixDisplaySpawn(ut_path, ut_mode, 14, 15, ut_interactive));
   UT_ASSERT_EQ_UINT(5, ut_actions);
   UT_ASSERT_EQ_UINT(4, ut_attributes);
   UT_ASSERT_EQ_UINT(3, ut_spawn_calls);
#ifdef POSIX_SPAWN_CLOEXEC_DEFAULT
   UT_ASSERT_EQ_INT(0, utt_ODUnixDisplaySpawn(ut_path, ut_mode, 14, 15, ut_interactive));
   UT_ASSERT_EQ_UINT(3, ut_spawn_calls);
#endif
}

static const UTTestCase ut_cases[] = {
   {"launch and cleanup", passes_only_display_descriptors_and_cleans_up_spawn_state}
};
