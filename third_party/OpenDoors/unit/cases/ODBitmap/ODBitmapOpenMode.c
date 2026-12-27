#define UT_CUSTOM_MOCK_st_console_create_on_display
#define UT_CUSTOM_MOCK_st_console_set_cursor
#define UT_CUSTOM_MOCK_st_console_set_title
#define UT_CUSTOM_MOCK_st_console_display_activate
#define UT_CUSTOM_MOCK_st_console_destroy

static st_console_display_t *const ut_display = (st_console_display_t *)1;
static st_console_t *const ut_console = (st_console_t *)2;
static int ut_failure, ut_error;
static unsigned ut_destroys;

int utm_st_console_create_on_display(st_console_t **console,
   st_console_display_t *display, const struct st_console_config *config)
{
   UT_ASSERT_EQ_PTR(ut_display, display);
   UT_ASSERT_EQ_UINT(640, config->pixel_width);
   UT_ASSERT_EQ_UINT(200, config->pixel_height);
   UT_ASSERT_EQ_UINT(4, config->aspect_width);
   UT_ASSERT_EQ_UINT(3, config->aspect_height);
   UT_ASSERT(config->preserve_window_size);
   if(ut_failure == 1)
      return(ut_error);
   *console = ut_console;
   return(0);
}

int utm_st_console_set_cursor(st_console_t *console, bool visible,
   enum st_console_cursor_shape shape)
{
   UT_ASSERT_EQ_PTR(ut_console, console);
   UT_ASSERT(!visible);
   UT_ASSERT_EQ_INT(ST_CONSOLE_CURSOR_UNDERLINE, shape);
   return(ut_failure == 2 ? ut_error : 0);
}

int utm_st_console_set_title(st_console_t *console, const char *title)
{
   UT_ASSERT_EQ_PTR(ut_console, console);
   UT_ASSERT(title[0] == 'O');
   return(ut_failure == 3 ? ut_error : 0);
}

int utm_st_console_display_activate(st_console_display_t *display, st_console_t *console)
{
   UT_ASSERT_EQ_PTR(ut_display, display);
   UT_ASSERT_EQ_PTR(ut_console, console);
   return(ut_failure == 4 ? ut_error : 0);
}

void utm_st_console_destroy(st_console_t *console)
{
   UT_ASSERT_EQ_PTR(ut_console, console);
   ++ut_destroys;
}

static void opens_on_the_existing_display_and_unwinds_each_failure(void)
{
   const tODBitmapMode mode = {640, 200, 4, 3, OD_BITMAP_INDEX8, 16};
   for(ut_failure = 1; ut_failure <= 4; ++ut_failure)
   {
      ut_error = IO_ERROR_IO;
      UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_ODBitmapOpenMode(ut_display, &mode));
      UT_ASSERT_NULL(LocalBitmap.console);
      UT_ASSERT_EQ_UINT(ut_failure - 1, ut_destroys);
   }
   ut_failure = 1;
   ut_error = IO_ERROR_NOT_SUPPORTED;
   UT_ASSERT_EQ_INT(OD_BITMAP_UNAVAILABLE, utt_ODBitmapOpenMode(ut_display, &mode));
   ut_error = IO_ERROR_OUT_OF_RANGE;
   UT_ASSERT_EQ_INT(OD_BITMAP_UNAVAILABLE, utt_ODBitmapOpenMode(ut_display, &mode));

   ut_failure = 0;
   LocalBitmap.close_requested = TRUE;
   UT_ASSERT_EQ_INT(OD_BITMAP_OK, utt_ODBitmapOpenMode(ut_display, &mode));
   UT_ASSERT_EQ_PTR(ut_console, LocalBitmap.console);
   UT_ASSERT_EQ_UINT(16, LocalBitmap.palette_size);
   UT_ASSERT(!LocalBitmap.close_requested);
}

static const UTTestCase ut_cases[] = {
   {"same-display activation and failure cleanup", opens_on_the_existing_display_and_unwinds_each_failure}
};
