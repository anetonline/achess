#define UT_CUSTOM_MOCK_st_console_size
#define UT_CUSTOM_MOCK_st_console_begin_update
#define UT_CUSTOM_MOCK_st_console_write_complete_cells
#define UT_CUSTOM_MOCK_st_console_set_position
#define UT_CUSTOM_MOCK_st_console_set_cursor
#define UT_CUSTOM_MOCK_st_console_end_update
#define UT_CUSTOM_MOCK_st_console_present
#define UT_CUSTOM_MOCK_terminal_flush
#define UT_CUSTOM_MOCK_memcpy

static st_console_t *const ut_console = (st_console_t *)1;
static struct st_console_cell ut_render_cells[100 * 30];
static tODDisplayConsole ut_display = {
   .console = (st_console_t *)1, .cells = ut_render_cells, .width = 80, .height = 25
};
#ifdef ODPLAT_NIX
static tODTerminalOutput ut_terminal;
#endif
static unsigned char ut_cells[100 * 30 * 2] = {'A', 0x41, 0, 0xc8};
static uint32_t ut_columns, ut_rows;
static int ut_failure;
static int ut_first_flush, ut_second_flush;
static unsigned ut_flushes;
static unsigned char ut_expected_glyph = 'A';
static bool ut_expected_cursor;
static unsigned ut_positions, ut_ends, ut_presents;
static unsigned ut_cursor_column = 4, ut_cursor_row = 3;

#ifdef ODPLAT_NIX
int utm_terminal_flush(tODTerminalOutput *terminal)
{
   UT_ASSERT_EQ_PTR(&ut_terminal, terminal);
   return(ut_flushes++ == 0 ? ut_first_flush : ut_second_flush);
}

void *utm_memcpy(void *destination, const void *source, size_t size)
{
   return(memcpy(destination, source, size));
}

#endif

int utm_st_console_size(st_console_t *console, uint32_t *columns, uint32_t *rows)
{
   UT_ASSERT_EQ_PTR(ut_console, console);
   *columns = ut_columns;
   *rows = ut_rows;
   return(ut_failure == 1);
}

int utm_st_console_begin_update(st_console_t *console)
{
   UT_ASSERT_EQ_PTR(ut_console, console);
   return(ut_failure == 2);
}

int utm_st_console_write_complete_cells(st_console_t *console,
   const struct st_console_rect *rect, const struct st_console_cell *cells, size_t stride)
{
   UT_ASSERT_EQ_PTR(ut_console, console);
   UT_ASSERT_EQ_UINT(ut_columns < ut_display.width ? ut_columns : ut_display.width, rect->width);
   UT_ASSERT_EQ_UINT(ut_rows < ut_display.height ? ut_rows : ut_display.height, rect->height);
   UT_ASSERT_EQ_UINT(ut_display.width, stride);
   UT_ASSERT_EQ_UINT(ut_expected_glyph, cells[0].glyph);
   UT_ASSERT_EQ_UINT(4, cells[0].foreground);
   UT_ASSERT_EQ_UINT(1, cells[0].background);
   UT_ASSERT_EQ_UINT(0, cells[0].flags);
   UT_ASSERT_EQ_UINT(' ', cells[1].glyph);
   UT_ASSERT_EQ_UINT(8, cells[1].foreground);
   UT_ASSERT_EQ_UINT(1, cells[1].background);
   UT_ASSERT_EQ_UINT(ST_CONSOLE_CELL_BLINK, cells[1].flags);
   return(ut_failure == 3);
}

int utm_st_console_set_position(st_console_t *console, uint32_t column, uint32_t row)
{
   UT_ASSERT_EQ_PTR(ut_console, console);
   UT_ASSERT_EQ_UINT(ut_cursor_column, column);
   UT_ASSERT_EQ_UINT(ut_cursor_row, row);
   ++ut_positions;
   return(ut_failure == 4);
}

int utm_st_console_set_cursor(st_console_t *console, bool visible, enum st_console_cursor_shape shape)
{
   UT_ASSERT_EQ_PTR(ut_console, console);
   UT_ASSERT_EQ_INT(ut_expected_cursor, visible);
   UT_ASSERT_EQ_INT(ST_CONSOLE_CURSOR_UNDERLINE, shape);
   return(ut_failure == 5);
}

int utm_st_console_end_update(st_console_t *console)
{
   UT_ASSERT_EQ_PTR(ut_console, console);
   ++ut_ends;
   return(ut_failure == 6);
}

int utm_st_console_present(st_console_t *console)
{
   UT_ASSERT_EQ_PTR(ut_console, console);
   ++ut_presents;
   return(ut_failure == 7);
}

static void draws_vga_cells_and_clips_the_cursor(void)
{
   ut_columns = 100;
   ut_rows = 50;
   ut_expected_cursor = true;
   UT_ASSERT_EQ_INT(0, utt_ODDisplayConsoleRender(&ut_display, ut_cells, 4, 3, 1));
   ut_columns = 70;
   ut_rows = 24;
   ut_expected_cursor = false;
   UT_ASSERT_EQ_INT(0, utt_ODDisplayConsoleRender(&ut_display, ut_cells, 4, 3, 0));
   UT_ASSERT_EQ_INT(0, utt_ODDisplayConsoleRender(&ut_display, ut_cells, 70, 3, 1));
   UT_ASSERT_EQ_INT(0, utt_ODDisplayConsoleRender(&ut_display, ut_cells, 4, 24, 1));
   UT_ASSERT_EQ_UINT(1, ut_positions);
   UT_ASSERT_EQ_UINT(4, ut_presents);
}

static void finishes_failed_updates(void)
{
   ut_expected_cursor = true;
   ut_ends = ut_presents = 0;
   for(ut_failure = 1; ut_failure <= 7; ++ut_failure)
      UT_ASSERT_EQ_INT(1, utt_ODDisplayConsoleRender(&ut_display, ut_cells, 4, 3, 1));
   UT_ASSERT_EQ_UINT(5, ut_ends);
   UT_ASSERT_EQ_UINT(1, ut_presents);
}

#ifdef ODPLAT_NIX
static void keeps_only_the_newest_terminal_frame_while_an_update_drains(void)
{
   ut_failure = 0;
   ut_display.terminal = &ut_terminal;
   ut_expected_cursor = true;
   ut_presents = 0;

   UT_ASSERT_EQ_INT(0, utt_ODDisplayConsoleRender(&ut_display, NULL, 0, 0, 0));
   UT_ASSERT_EQ_UINT(0, ut_presents);
   ut_flushes = 0;
   ut_first_flush = 1;
   ut_second_flush = 1;
   UT_ASSERT_EQ_INT(0, utt_ODDisplayConsoleRender(&ut_display, ut_cells, 2, 1, 0));
   UT_ASSERT_EQ_INT(0, utt_ODDisplayConsoleRender(&ut_display, NULL, 0, 0, 0));
   UT_ASSERT_EQ_INT('A', ut_terminal.cells[0]);
   UT_ASSERT_EQ_UINT(0, ut_presents);
   ut_cells[0] = 'B';
   UT_ASSERT_EQ_INT(0, utt_ODDisplayConsoleRender(&ut_display, ut_cells, 4, 3, 1));
   ut_cells[0] = 'C';

   ut_expected_glyph = 'B';
   ut_first_flush = 0;
   ut_flushes = 0;
   UT_ASSERT_EQ_INT(0, utt_ODDisplayConsoleRender(&ut_display, NULL, 0, 0, 0));
   UT_ASSERT_EQ_UINT(1, ut_presents);
   UT_ASSERT_EQ_UINT(2, ut_flushes);
   UT_ASSERT(!ut_terminal.pending);
}

static void reports_terminal_write_failures_before_or_after_rendering(void)
{
   ut_display.terminal = &ut_terminal;
   ut_failure = 0;
   ut_flushes = 0;
   ut_presents = 0;
   ut_first_flush = -1;
   UT_ASSERT_EQ_INT(1, utt_ODDisplayConsoleRender(&ut_display, ut_cells, 4, 3, 1));
   UT_ASSERT_EQ_UINT(0, ut_presents);

   ut_flushes = 0;
   ut_first_flush = 0;
   ut_expected_glyph = ut_cells[0];
   ut_second_flush = -1;
   UT_ASSERT_EQ_INT(1, utt_ODDisplayConsoleRender(&ut_display, ut_cells, 4, 3, 1));
   UT_ASSERT_EQ_UINT(1, ut_presents);
}

#endif

static void renders_the_cell_at_the_edge_of_an_expanded_frame(void)
{
#ifdef ODPLAT_NIX
   ut_display.terminal = NULL;
#endif
   ut_expected_glyph = ut_cells[0];
   ut_failure = 0;
   ut_display.width = ut_columns = 100;
   ut_display.height = ut_rows = 30;
   ut_cursor_column = 99;
   ut_cursor_row = 29;
   ut_expected_cursor = true;
   ut_cells[sizeof(ut_cells) - 2] = 'Z';
   UT_ASSERT_EQ_INT(0, utt_ODDisplayConsoleRender(&ut_display, ut_cells, 99, 29, 1));
   UT_ASSERT_EQ_UINT('Z', ut_render_cells[100 * 30 - 1].glyph);
}

static const UTTestCase ut_cases[] = {
   {"VGA cells and cursor", draws_vga_cells_and_clips_the_cursor},
   {"update errors", finishes_failed_updates},
#ifdef ODPLAT_NIX
   {"coalescing pending terminal frames", keeps_only_the_newest_terminal_frame_while_an_update_drains},
   {"terminal write errors", reports_terminal_write_failures_before_or_after_rendering},
#endif
   {"expanded frame", renders_the_cell_at_the_edge_of_an_expanded_frame}
};
