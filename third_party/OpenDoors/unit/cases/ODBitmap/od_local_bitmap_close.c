#if defined(OD_UNIX_LOCAL_DISPLAY) || defined(OD_WINDOWS_LOCAL_DISPLAY)
#define UT_CUSTOM_MOCK_st_console_destroy
static unsigned ut_destroys;
void utm_st_console_destroy(st_console_t *console)
{
   UT_ASSERT_EQ_PTR((st_console_t *)1, console);
   ++ut_destroys;
}
#endif

static void destroys_only_the_active_bitmap_console(void)
{
   utt_od_local_bitmap_close(NULL);
#if defined(OD_UNIX_LOCAL_DISPLAY) || defined(OD_WINDOWS_LOCAL_DISPLAY)
   utt_od_local_bitmap_close(&LocalBitmap);
   UT_ASSERT_EQ_UINT(0, ut_destroys);
   LocalBitmap.console = (st_console_t *)1;
   utt_od_local_bitmap_close(&LocalBitmap);
   UT_ASSERT_EQ_UINT(1, ut_destroys);
   UT_ASSERT_NULL(LocalBitmap.console);
#endif
}

static const UTTestCase ut_cases[] = {
   {"close lifetime", destroys_only_the_active_bitmap_console}
};
