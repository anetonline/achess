#if defined(ODPLAT_WIN32) || defined(OD_UNIX_LOCAL_DISPLAY)
#define UT_CUSTOM_MOCK_ODScrnPublish
static unsigned ut_publishes;
void utm_ODScrnPublish(void) { ++ut_publishes; }
#endif

static void releases_and_returns_the_complete_nesting_depth(void)
{
   nAPILevel = 3;
#if defined(ODPLAT_WIN32) || defined(OD_UNIX_LOCAL_DISPLAY)
   ut_publishes = 0;
#endif
   UT_ASSERT_EQ_UINT(3, utt_ODSyncAPIRelease());
   UT_ASSERT_EQ_UINT(0, nAPILevel);
#if defined(ODPLAT_WIN32) || defined(OD_UNIX_LOCAL_DISPLAY)
   UT_ASSERT_EQ_UINT(1, ut_publishes);
#endif
}

static const UTTestCase ut_cases[] = {
   {"release depth", releases_and_returns_the_complete_nesting_depth}
};
