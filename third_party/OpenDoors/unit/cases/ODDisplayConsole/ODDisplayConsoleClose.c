#define UT_CUSTOM_MOCK_st_console_destroy
#define UT_CUSTOM_MOCK_st_console_display_destroy
#define UT_CUSTOM_MOCK_terminal_write
#define UT_CUSTOM_MOCK_terminal_flush
#define UT_CUSTOM_MOCK_close
#define UT_CUSTOM_MOCK_free

static struct st_console_cell ut_cells[1];
static tODDisplayConsole ut_display = {
   .console = (st_console_t *)1, .display = (st_console_display_t *)1, .cells = ut_cells
};
static unsigned ut_destroyed, ut_displays_destroyed, ut_frees;
#ifdef ODPLAT_NIX
static tODTerminalOutput ut_terminal;
static size_t ut_reset_prefix;
static unsigned ut_newlines, ut_flushes, ut_closes;
#endif

void utm_st_console_destroy(st_console_t *console)
{
   UT_ASSERT_EQ_PTR(ut_display.console, console);
#ifdef ODPLAT_NIX
   if(ut_display.terminal != NULL)
   {
      UT_ASSERT_EQ_UINT(ut_reset_prefix, ut_terminal.length);
      UT_ASSERT_EQ_UINT(0, ut_terminal.offset);
      if(ut_reset_prefix)
         UT_ASSERT_EQ_INT(24, ut_terminal.bytes[0]);
   }
#endif
   ++ut_destroyed;
}

void utm_st_console_display_destroy(st_console_display_t *display)
{
   UT_ASSERT_EQ_PTR(ut_display.display, display);
   UT_ASSERT_EQ_UINT(ut_displays_destroyed + 1, ut_destroyed);
   ++ut_displays_destroyed;
}

#ifdef ODPLAT_NIX
int utm_terminal_write(void *terminal, const void *text, size_t size)
{
   const char *bytes = text;
   UT_ASSERT_EQ_PTR(&ut_terminal, terminal);
   UT_ASSERT_EQ_UINT(2, size);
   UT_ASSERT_EQ_INT('\r', bytes[0]);
   UT_ASSERT_EQ_INT('\n', bytes[1]);
   ++ut_newlines;
   return(0);
}

int utm_terminal_flush(tODTerminalOutput *terminal)
{
   UT_ASSERT_EQ_PTR(&ut_terminal, terminal);
   UT_ASSERT(ut_destroyed > 0);
   ++ut_flushes;
   return(1);
}

int utm_close(int fd)
{
   UT_ASSERT_EQ_INT(7, fd);
   UT_ASSERT_EQ_UINT(ut_closes + 1, ut_flushes);
   ++ut_closes;
   return(0);
}

#endif

void utm_free(void *pointer)
{
   if(pointer == ut_cells)
      return;
#ifdef ODPLAT_NIX
   UT_ASSERT(pointer == &ut_display || pointer == &ut_terminal);
#else
   UT_ASSERT_EQ_PTR(&ut_display, pointer);
#endif
   ++ut_frees;
}

#ifdef ODPLAT_NIX
static void attempts_terminal_cleanup_without_waiting_for_output(void)
{
   unsigned before = ut_frees;

   utt_ODDisplayConsoleClose(&ut_display, 0);
   UT_ASSERT_EQ_UINT(0, ut_flushes);
   UT_ASSERT_EQ_UINT(0, ut_closes);
   UT_ASSERT_EQ_UINT(before + 1, ut_frees);

   ut_display.terminal = &ut_terminal;
   ut_terminal.fd = 7;
   ut_terminal.length = 29;
   ut_terminal.offset = 12;
   ut_reset_prefix = 1;
   utt_ODDisplayConsoleClose(&ut_display, 1);
   UT_ASSERT_EQ_UINT(1, ut_newlines);
   UT_ASSERT_EQ_UINT(1, ut_closes);

   ut_reset_prefix = 0;
   utt_ODDisplayConsoleClose(&ut_display, 0);
   UT_ASSERT_EQ_UINT(1, ut_newlines);
   UT_ASSERT_EQ_UINT(2, ut_closes);

}

#endif

static void releases_the_text_display_and_revokes_the_borrowed_handle(void)
{
   unsigned before = ut_frees;

   bitmap_display = (st_console_display_t *)2;
   utt_ODDisplayConsoleClose(&ut_display, 0);
   UT_ASSERT_EQ_PTR((st_console_display_t *)2, bitmap_display);
   bitmap_display = ut_display.display;
   utt_ODDisplayConsoleClose(&ut_display, 0);
   UT_ASSERT_NULL(bitmap_display);
   UT_ASSERT_EQ_UINT(before + 2, ut_frees);
}

static const UTTestCase ut_cases[] = {
   {"display ownership", releases_the_text_display_and_revokes_the_borrowed_handle},
#ifdef ODPLAT_NIX
   {"best-effort terminal cleanup", attempts_terminal_cleanup_without_waiting_for_output}
#endif
};
