#if defined(OD_UNIX_LOCAL_DISPLAY) || defined(OD_WINDOWS_LOCAL_DISPLAY)
#define UT_CUSTOM_MOCK_ODDisplayConsoleBitmapDisplay
#define UT_CUSTOM_MOCK_ODBitmapOpenMode
static st_console_display_t *ut_display;
static int ut_result;

st_console_display_t *utm_ODDisplayConsoleBitmapDisplay(void)
{
   return(ut_display);
}

int utm_ODBitmapOpenMode(st_console_display_t *display, const tODBitmapMode *mode)
{
   UT_ASSERT_EQ_PTR(ut_display, display);
   UT_ASSERT_EQ_UINT(640, mode->width);
   UT_ASSERT_EQ_UINT(200, mode->height);
   return(ut_result);
}
#endif

static const tODBitmapMode ut_mode = {640, 200, 4, 3, OD_BITMAP_INDEX8, 16};

static void validates_the_mode_and_clears_failed_output(void)
{
   tODBitmapMode mode = ut_mode;
   tODBitmap *bitmap = (tODBitmap *)1;

   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_open(&mode, NULL));
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_open(NULL, &bitmap));
   UT_ASSERT_NULL(bitmap);
   mode.width = 0;
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_open(&mode, &bitmap));
   mode = ut_mode;
   mode.height = 0;
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_open(&mode, &bitmap));
   mode = ut_mode;
   mode.aspect_width = 0;
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_open(&mode, &bitmap));
   mode = ut_mode;
   mode.palette_size = 0;
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_open(&mode, &bitmap));

   mode = ut_mode;
   mode.pixel_format = (tODBitmapPixelFormat)0;
   UT_ASSERT_EQ_INT(OD_BITMAP_UNAVAILABLE, utt_od_local_bitmap_open(&mode, &bitmap));
   mode = ut_mode;
   mode.palette_size = 257;
   UT_ASSERT_EQ_INT(OD_BITMAP_UNAVAILABLE, utt_od_local_bitmap_open(&mode, &bitmap));
   UT_ASSERT_NULL(bitmap);
}

static void opens_on_an_available_operator_window(void)
{
   tODBitmap *bitmap = (tODBitmap *)1;

#if defined(OD_UNIX_LOCAL_DISPLAY) || defined(OD_WINDOWS_LOCAL_DISPLAY)
   bODInitialized = FALSE;
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_open(&ut_mode, &bitmap));
   bODInitialized = TRUE;
   LocalBitmap.console = (st_console_t *)1;
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_open(&ut_mode, &bitmap));
   LocalBitmap.console = NULL;
   od_control.od_silent_mode = TRUE;
   UT_ASSERT_EQ_INT(OD_BITMAP_UNAVAILABLE, utt_od_local_bitmap_open(&ut_mode, &bitmap));
   od_control.od_silent_mode = FALSE;
   UT_ASSERT_EQ_INT(OD_BITMAP_UNAVAILABLE, utt_od_local_bitmap_open(&ut_mode, &bitmap));
   ut_display = (st_console_display_t *)1;
   ut_result = OD_BITMAP_ERROR;
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_open(&ut_mode, &bitmap));
   UT_ASSERT_NULL(bitmap);
   ut_result = OD_BITMAP_OK;
   UT_ASSERT_EQ_INT(OD_BITMAP_OK, utt_od_local_bitmap_open(&ut_mode, &bitmap));
   UT_ASSERT_EQ_PTR(&LocalBitmap, bitmap);
   od_control.baud = 9600;
   UT_ASSERT_EQ_INT(OD_BITMAP_OK, utt_od_local_bitmap_open(&ut_mode, &bitmap));
   UT_ASSERT_EQ_PTR(&LocalBitmap, bitmap);

   od_control.od_silent_mode = TRUE;
   UT_ASSERT_EQ_INT(OD_BITMAP_UNAVAILABLE, utt_od_local_bitmap_open(&ut_mode, &bitmap));
   UT_ASSERT_NULL(bitmap);
#else
   UT_ASSERT_EQ_INT(OD_BITMAP_UNAVAILABLE, utt_od_local_bitmap_open(&ut_mode, &bitmap));
   UT_ASSERT_NULL(bitmap);
#endif
}

static const UTTestCase ut_cases[] = {
   {"mode validation", validates_the_mode_and_clears_failed_output},
   {"window availability", opens_on_an_available_operator_window}
};
