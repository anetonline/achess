static void reports_active_state(void)
{
   bConsoleActive = FALSE;
   UT_ASSERT(!utt_ODConsoleAvailable());
   bConsoleActive = TRUE;
   UT_ASSERT(utt_ODConsoleAvailable());
}
#ifdef OD_WINDOWS_LOCAL_DISPLAY

static void reports_gdi_as_available(void)
{
   bConsoleActive = FALSE;
   pWindowConsole = (tODDisplayConsole *)1;
   UT_ASSERT(utt_ODConsoleAvailable());
   pWindowConsole = NULL;
}
#endif

static const UTTestCase ut_cases[] = {
#ifdef OD_WINDOWS_LOCAL_DISPLAY
   {"GDI available", reports_gdi_as_available},
#endif
{"state", reports_active_state}};
