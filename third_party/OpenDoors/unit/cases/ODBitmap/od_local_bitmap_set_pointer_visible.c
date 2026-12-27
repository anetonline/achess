#if defined(OD_UNIX_LOCAL_DISPLAY) || defined(OD_WINDOWS_LOCAL_DISPLAY)
#define UT_CUSTOM_MOCK_st_console_set_pointer_visible

static int ut_result;
static unsigned ut_calls;
static bool ut_visible;

int utm_st_console_set_pointer_visible(st_console_t *console, bool visible)
{
   UT_ASSERT_EQ_PTR(LocalBitmap.console, console);
   UT_ASSERT_EQ_INT(ut_visible, visible);
   ++ut_calls;
   return(ut_result);
}
#endif

static void changes_the_pointer_for_an_active_bitmap(void)
{
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_set_pointer_visible(NULL, FALSE));
#if defined(OD_UNIX_LOCAL_DISPLAY) || defined(OD_WINDOWS_LOCAL_DISPLAY)
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR,
      utt_od_local_bitmap_set_pointer_visible(&LocalBitmap, FALSE));
   LocalBitmap.console = (st_console_t *)1;
   LocalBitmap.close_requested = TRUE;
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR,
      utt_od_local_bitmap_set_pointer_visible(&LocalBitmap, FALSE));
   UT_ASSERT_EQ_UINT(0, ut_calls);
   LocalBitmap.close_requested = FALSE;

   ut_visible = false;
   UT_ASSERT_EQ_INT(OD_BITMAP_OK,
      utt_od_local_bitmap_set_pointer_visible(&LocalBitmap, FALSE));

   ut_visible = true;
   UT_ASSERT_EQ_INT(OD_BITMAP_OK,
      utt_od_local_bitmap_set_pointer_visible(&LocalBitmap, TRUE));

   ut_result = IO_ERROR_NOT_SUPPORTED;
   UT_ASSERT_EQ_INT(OD_BITMAP_UNAVAILABLE,
      utt_od_local_bitmap_set_pointer_visible(&LocalBitmap, TRUE));

   ut_result = IO_ERROR_IO;
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR,
      utt_od_local_bitmap_set_pointer_visible(&LocalBitmap, TRUE));
   UT_ASSERT_EQ_UINT(4, ut_calls);
#endif
}

static const UTTestCase ut_cases[] = {
   {"bitmap pointer visibility", changes_the_pointer_for_an_active_bitmap}
};
