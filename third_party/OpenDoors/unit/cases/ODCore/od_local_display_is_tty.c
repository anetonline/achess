#define UT_CUSTOM_MOCK_ODSyncPublicCallAllowed
#ifdef OD_UNIX_LOCAL_DISPLAY
#define UT_CUSTOM_MOCK_ODUnixDisplayIsTTY
#endif

static BOOL ut_call_allowed;

BOOL utm_ODSyncPublicCallAllowed(void)
{
   return(ut_call_allowed);
}

#ifdef OD_UNIX_LOCAL_DISPLAY
static int ut_tty;
static unsigned ut_queries;

int utm_ODUnixDisplayIsTTY(void)
{
   ++ut_queries;
   return(ut_tty);
}
#endif

static void reports_an_active_local_tty_only_when_the_query_is_allowed(void)
{
   ut_call_allowed = FALSE;
   UT_ASSERT_EQ_INT(FALSE, utt_od_local_display_is_tty());
   ut_call_allowed = TRUE;
   UT_ASSERT_EQ_INT(FALSE, utt_od_local_display_is_tty());
#ifdef OD_UNIX_LOCAL_DISPLAY
   UT_ASSERT_EQ_UINT(1, ut_queries);
   ut_tty = 1;
   UT_ASSERT_EQ_INT(TRUE, utt_od_local_display_is_tty());
   UT_ASSERT_EQ_UINT(2, ut_queries);
#endif
}

static const UTTestCase ut_cases[] = {
   {"local TTY query", reports_an_active_local_tty_only_when_the_query_is_allowed}
};
