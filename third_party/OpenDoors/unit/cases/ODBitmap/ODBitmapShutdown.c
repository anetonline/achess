#define UT_CUSTOM_MOCK_od_local_bitmap_close
static unsigned ut_closes;
ODAPIDEF void ODCALL utm_od_local_bitmap_close(tODBitmap *bitmap)
{
   UT_ASSERT_EQ_PTR(&LocalBitmap, bitmap);
   ++ut_closes;
}

static void closes_the_only_session_bitmap(void)
{
   utt_ODBitmapShutdown();
   UT_ASSERT_EQ_UINT(1, ut_closes);
}

static const UTTestCase ut_cases[] = {
   {"bitmap shutdown", closes_the_only_session_bitmap}
};
