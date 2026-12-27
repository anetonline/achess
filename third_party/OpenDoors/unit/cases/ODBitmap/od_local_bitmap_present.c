#if defined(OD_UNIX_LOCAL_DISPLAY) || defined(OD_WINDOWS_LOCAL_DISPLAY)
#define UT_CUSTOM_MOCK_st_console_modify_pixels
#define UT_CUSTOM_MOCK_st_console_present
#define UT_CUSTOM_MOCK_ODBitmapCopyFrame

static int ut_edit_error, ut_present_error;
static unsigned ut_presents;
static const BYTE ut_pixels[] = {0};
static const tODBitmapColor ut_palette[] = {{0, 0, 0}};
static tODBitmapFrame ut_frame = {ut_pixels, 1, 1, ut_palette};

int utm_ODBitmapCopyFrame(void *context, const struct st_pixel_buffer *pixels,
   struct st_console_rect *changed)
{
   (void)context; (void)pixels; (void)changed;
   return(0);
}

int utm_st_console_modify_pixels(st_console_t *console,
   int (*edit)(void *, const struct st_pixel_buffer *, struct st_console_rect *), void *context)
{
   UT_ASSERT_EQ_PTR(LocalBitmap.console, console);
   UT_ASSERT(edit == utm_ODBitmapCopyFrame);
   UT_ASSERT_EQ_PTR(&ut_frame, context);
   return(ut_edit_error);
}

int utm_st_console_present(st_console_t *console)
{
   UT_ASSERT_EQ_PTR(LocalBitmap.console, console);
   ++ut_presents;
   return(ut_present_error);
}
#endif

static void validates_lifetime_and_presents_the_frame(void)
{
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_present(NULL, NULL));
#if defined(OD_UNIX_LOCAL_DISPLAY) || defined(OD_WINDOWS_LOCAL_DISPLAY)
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_present(&LocalBitmap, &ut_frame));
   LocalBitmap.console = (st_console_t *)1;
   LocalBitmap.close_requested = TRUE;
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_present(&LocalBitmap, &ut_frame));
   LocalBitmap.close_requested = FALSE;
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_present(&LocalBitmap, NULL));
   ut_frame.pixels = NULL;
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_present(&LocalBitmap, &ut_frame));
   ut_frame.pixels = ut_pixels;
   ut_frame.palette = NULL;
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_present(&LocalBitmap, &ut_frame));
   ut_frame.palette = ut_palette;

   ut_edit_error = 1;
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_present(&LocalBitmap, &ut_frame));
   UT_ASSERT_EQ_UINT(0, ut_presents);
   ut_edit_error = 0;
   ut_present_error = 1;
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_present(&LocalBitmap, &ut_frame));
   ut_present_error = 0;
   UT_ASSERT_EQ_INT(OD_BITMAP_OK, utt_od_local_bitmap_present(&LocalBitmap, &ut_frame));
   UT_ASSERT_EQ_UINT(2, ut_presents);
#endif
}

static const UTTestCase ut_cases[] = {
   {"whole-frame presentation", validates_lifetime_and_presents_the_frame}
};
