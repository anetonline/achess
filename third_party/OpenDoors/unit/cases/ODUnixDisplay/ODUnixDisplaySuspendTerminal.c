#define UT_CUSTOM_MOCK_ODUnixDisplayStop

static unsigned ut_stops;
static pid_t ut_child_after_stop;

void utm_ODUnixDisplayStop(void)
{
   ++ut_stops;
   DisplayChild = ut_child_after_stop;
}

static void releases_only_the_interactive_terminal(void)
{
   bRestoreDisplayTerminal = 0;
   DisplayChild = 19;
   UT_ASSERT_EQ_INT(0, utt_ODUnixDisplaySuspendTerminal());
   UT_ASSERT_EQ_UINT(0, ut_stops);

   bRestoreDisplayTerminal = 1;
   ut_child_after_stop = 0;
   UT_ASSERT_EQ_INT(1, utt_ODUnixDisplaySuspendTerminal());
   UT_ASSERT_EQ_UINT(1, ut_stops);

   ut_child_after_stop = 19;
   UT_ASSERT_EQ_INT(-1, utt_ODUnixDisplaySuspendTerminal());
   UT_ASSERT_EQ_UINT(2, ut_stops);
}

static const UTTestCase ut_cases[] = {
   {"terminal release", releases_only_the_interactive_terminal}
};
