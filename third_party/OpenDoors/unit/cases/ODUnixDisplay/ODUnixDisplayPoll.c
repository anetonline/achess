#define UT_CUSTOM_MOCK_ODDisplayConsoleReadKey
#define UT_CUSTOM_MOCK_ODDisplayConsoleRender
#define UT_CUSTOM_MOCK_ODUnixDisplayStop

static int ut_keys, ut_result, ut_render_error;
static unsigned ut_reads, ut_stops, ut_retries;

int utm_ODDisplayConsoleRender(tODDisplayConsole *console, const unsigned char *screen,
   unsigned column, unsigned row, int visible)
{
   UT_ASSERT_EQ_PTR(pLocalConsole, console);
   UT_ASSERT_EQ_PTR(NULL, screen);
   UT_ASSERT_EQ_UINT(0, column);
   UT_ASSERT_EQ_UINT(0, row);
   UT_ASSERT_EQ_INT(0, visible);
   ++ut_retries;
   return(ut_render_error);
}

int utm_ODDisplayConsoleReadKey(tODDisplayConsole *console, unsigned short *key,
   unsigned char *shift_status)
{
   UT_ASSERT_NULL(shift_status);
   UT_ASSERT_EQ_PTR(pLocalConsole, console);
   ++ut_reads;
   *key = 'x';
   if(ut_keys-- > 0)
      return(1);
   return(ut_result);
}

void utm_ODUnixDisplayStop(void)
{
   ++ut_stops;
   pLocalConsole = NULL;
   bDisplayAttempted = 0;
}

static void discards_remote_display_keys_and_handles_close(void)
{
   pLocalConsole = NULL;
   utt_ODUnixDisplayPoll();
   pLocalConsole = (tODDisplayConsole *)1;
   bInteractiveDisplay = 1;
   utt_ODUnixDisplayPoll();
   UT_ASSERT_EQ_UINT(0, ut_reads);
   bInteractiveDisplay = 0;
   ut_keys = 2;
   utt_ODUnixDisplayPoll();
   UT_ASSERT_EQ_UINT(3, ut_reads);
   UT_ASSERT_EQ_UINT(0, ut_stops);
   ut_result = -1;
   utt_ODUnixDisplayPoll();
   UT_ASSERT_EQ_UINT(1, ut_stops);
   UT_ASSERT_EQ_INT(1, bDisplayAttempted);
}

static void resumes_output_only_terminal_frames_while_waiting_for_remote_input(void)
{
   pLocalConsole = (tODDisplayConsole *)1;
   bInteractiveDisplay = 0;
   bOutputOnlyTerminal = 1;
   ut_result = 0;
   ut_reads = 0;
   ut_stops = 0;
   utt_ODUnixDisplayPoll();
   UT_ASSERT_EQ_UINT(1, ut_retries);
   UT_ASSERT_EQ_UINT(0, ut_reads);
   UT_ASSERT_EQ_UINT(0, ut_stops);
   ut_render_error = 1;
   utt_ODUnixDisplayPoll();
   UT_ASSERT_EQ_UINT(2, ut_retries);
   UT_ASSERT_EQ_UINT(1, ut_stops);
   UT_ASSERT_EQ_INT(1, bDisplayAttempted);
}

static const UTTestCase ut_cases[] = {
   {"output-only window polling", discards_remote_display_keys_and_handles_close},
   {"retrying a paused operator terminal", resumes_output_only_terminal_frames_while_waiting_for_remote_input}
};
