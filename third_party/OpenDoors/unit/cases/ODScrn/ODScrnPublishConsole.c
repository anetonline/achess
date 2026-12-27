#define UT_CUSTOM_MOCK_ODConsoleAvailable
#define UT_CUSTOM_MOCK_ODConsoleSetSize
#define UT_CUSTOM_MOCK_ODConsoleWrite
#define UT_CUSTOM_MOCK_ODScrnConsoleCopyLocalRow
#define UT_CUSTOM_MOCK_free
#define UT_CUSTOM_MOCK_malloc

static BYTE ut_allocation[86 * 27 * 2];
static BYTE ut_screen[100 * 30 * 2];
static BYTE ut_remote[3 * 2 * 2];
static BOOL ut_console_available;
static BOOL ut_allocate;
static BOOL ut_write_result;
static unsigned ut_local_rows;
static unsigned ut_free_calls;
static INT ut_width;
static INT ut_height;
static INT ut_origin_column;
static INT ut_expected_cursor_column;
static INT ut_expected_cursor_row;
static BOOL ut_expected_cursor_on;

BOOL utm_ODConsoleAvailable(void) { return(ut_console_available); }

void utm_ODConsoleSetSize(INT requested_width, INT requested_height,
   INT *width, INT *height)
{
   UT_ASSERT_EQ_INT(nODScrnWidth, requested_width);
   UT_ASSERT_EQ_INT(nODScrnHeight, requested_height);
   *width = ut_width;
   *height = ut_height;
}

void *utm_malloc(size_t size)
{
   UT_ASSERT_EQ_UINT(ut_width * ut_height * 2, size);
   UT_ASSERT(size <= sizeof(ut_allocation));
   return(ut_allocate ? ut_allocation : NULL);
}

void utm_free(void *memory)
{
   UT_ASSERT_EQ_PTR(ut_allocation, memory);
   ++ut_free_calls;
}

void utm_ODScrnConsoleCopyLocalRow(BYTE *destination, INT width, INT source_row)
{
   INT column;

   UT_ASSERT_EQ_INT(ut_width, width);
   UT_ASSERT_EQ_INT(ut_local_rows, source_row);
   ++ut_local_rows;
   for(column = 0; column < width; ++column)
   {
      destination[column * 2] = (BYTE)(source_row == 1 ? 'L' : 'P');
      destination[column * 2 + 1] = 0x17;
   }
}

BOOL utm_ODConsoleWrite(const BYTE *cells, INT width, INT height,
   INT cursor_column, INT cursor_row, BOOL cursor_on)
{
   INT local_cell = (width + ut_origin_column) * 2;
   INT last_cell = (width * height - 1) * 2;

   UT_ASSERT_EQ_INT(ut_width, width);
   UT_ASSERT_EQ_INT(ut_height, height);
   UT_ASSERT_EQ_INT('P', cells[ut_origin_column * 2]);
   UT_ASSERT_EQ_INT('L', cells[local_cell]);
   UT_ASSERT_EQ_INT(0x17, cells[local_cell + 1]);
   if(height > nODScrnHeight)
   {
      UT_ASSERT_EQ_INT('P', cells[(OD_SCREEN_HEIGHT - 1) * width * 2]);
      UT_ASSERT_EQ_INT(' ', cells[OD_SCREEN_HEIGHT * width * 2]);
      UT_ASSERT_EQ_INT(' ', cells[last_cell]);
      UT_ASSERT_EQ_INT(0x07, cells[last_cell + 1]);
   }
   UT_ASSERT_EQ_INT(ut_expected_cursor_column, cursor_column);
   UT_ASSERT_EQ_INT(ut_expected_cursor_row, cursor_row);
   UT_ASSERT_EQ_INT(ut_expected_cursor_on, cursor_on);
   return(ut_write_result);
}

static void reset_fixture(void)
{
   memset(&od_control, 0, sizeof(od_control));
   memset(&SessionScreen, 0, sizeof(SessionScreen));
   memset(ut_allocation, 0, sizeof(ut_allocation));
   bSessionScreenAvailable = FALSE;
   ut_console_available = ut_allocate = ut_write_result = TRUE;
   ut_local_rows = ut_free_calls = 0;
   ut_width = nODScrnWidth = OD_SCREEN_WIDTH;
   ut_height = nODScrnHeight = OD_SCREEN_HEIGHT;
   memset(ut_screen, 0, sizeof(ut_screen));
   ut_screen[0] = 'P';
   ut_screen[OD_SCREEN_WIDTH * 2] = 'L';
   ut_screen[OD_SCREEN_WIDTH * 2 + 1] = 0x17;
   pScrnBuffer = ut_screen;
   ut_origin_column = 0;
   btCursorColumn = 2;
   btCursorRow = 3;
   btLeftBoundary = btTopBoundary = 0;
   ut_expected_cursor_column = 2;
   ut_expected_cursor_row = 3;
   bCaretOn = ut_expected_cursor_on = TRUE;
}

static void publishes_the_fixed_local_screen(void)
{
   reset_fixture();
   od_control.user_screenwidth = 100;
   od_control.user_screen_length = 30;
   UT_ASSERT(utt_ODScrnPublishConsole());
   UT_ASSERT_EQ_UINT(0, ut_local_rows);
   UT_ASSERT_EQ_UINT(0, ut_free_calls);
}

static void publishes_local_rows_when_a_remote_screen_exists(void)
{
   reset_fixture();
   memset(ut_remote, 'R', sizeof(ut_remote));
   bSessionScreenAvailable = TRUE;
   SessionScreen.pCells = ut_remote;
   SessionScreen.nWidth = 3;
   SessionScreen.nHeight = 2;
   btLeftBoundary = 4;
   btTopBoundary = 5;
   ut_expected_cursor_column = 6;
   ut_expected_cursor_row = 8;
   UT_ASSERT(utt_ODScrnPublishConsole());
   UT_ASSERT_EQ_UINT(0, ut_local_rows);
   UT_ASSERT_EQ_UINT(0, ut_free_calls);
}

static void publishes_expanded_cells_and_cursor(void)
{
   reset_fixture();
   ut_width = nODScrnWidth = 100;
   ut_height = nODScrnHeight = 30;
   ut_screen[100 * 2] = 'L';
   ut_screen[100 * 2 + 1] = 0x17;
   btCursorColumn = ut_expected_cursor_column = 99;
   btCursorRow = ut_expected_cursor_row = 29;
   UT_ASSERT(utt_ODScrnPublishConsole());
   UT_ASSERT_EQ_UINT(0, ut_local_rows);
   UT_ASSERT_EQ_UINT(0, ut_free_calls);
}

static void pads_a_larger_host_console(void)
{
   reset_fixture();
   ut_width = OD_SCREEN_WIDTH + 5;
   ut_height = OD_SCREEN_HEIGHT + 2;
   ut_origin_column = 2;
   ut_expected_cursor_column += ut_origin_column;
   bCaretOn = ut_expected_cursor_on = FALSE;
   UT_ASSERT(utt_ODScrnPublishConsole());
   UT_ASSERT_EQ_UINT(OD_SCREEN_HEIGHT, ut_local_rows);
   UT_ASSERT_EQ_UINT(1, ut_free_calls);

   reset_fixture();
   ut_height = OD_SCREEN_HEIGHT + 2;
   UT_ASSERT(utt_ODScrnPublishConsole());
   UT_ASSERT_EQ_UINT(OD_SCREEN_HEIGHT, ut_local_rows);
   UT_ASSERT_EQ_UINT(1, ut_free_calls);
}

static void clips_to_a_smaller_host_console(void)
{
   reset_fixture();
   ut_width = OD_SCREEN_WIDTH - 1;
   ut_height = OD_SCREEN_HEIGHT - 1;
   UT_ASSERT(utt_ODScrnPublishConsole());
   UT_ASSERT_EQ_UINT(OD_SCREEN_HEIGHT - 1, ut_local_rows);
   UT_ASSERT_EQ_UINT(1, ut_free_calls);
}

static void unavailable_or_silent_console_needs_no_write(void)
{
   reset_fixture(); ut_console_available = FALSE;
   UT_ASSERT(utt_ODScrnPublishConsole()); UT_ASSERT_EQ_UINT(0, ut_free_calls);
   reset_fixture(); od_control.od_silent_mode = TRUE;
   UT_ASSERT(utt_ODScrnPublishConsole()); UT_ASSERT_EQ_UINT(0, ut_free_calls);
}

static void reports_allocation_and_write_failures(void)
{
   reset_fixture(); ut_width -= 1; ut_allocate = FALSE;
   UT_ASSERT(!utt_ODScrnPublishConsole()); UT_ASSERT_EQ_UINT(0, ut_free_calls);
   reset_fixture(); ut_width -= 1; ut_write_result = FALSE;
   UT_ASSERT(!utt_ODScrnPublishConsole()); UT_ASSERT_EQ_UINT(1, ut_free_calls);
}

static const UTTestCase ut_cases[] = {
   {"inactive presentation", unavailable_or_silent_console_needs_no_write},
   {"local screen", publishes_the_fixed_local_screen},
   {"remote session local rows", publishes_local_rows_when_a_remote_screen_exists},
   {"expanded local screen", publishes_expanded_cells_and_cursor},
   {"larger console", pads_a_larger_host_console},
   {"smaller console", clips_to_a_smaller_host_console},
   {"failures", reports_allocation_and_write_failures}
};
