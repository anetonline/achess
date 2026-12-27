static void recognizes_only_an_active_terminal_presenter(void)
{
   pLocalConsole = NULL;
   bRestoreDisplayTerminal = 1;
   UT_ASSERT_EQ_INT(0, utt_ODUnixDisplayIsTTY());

   pLocalConsole = (tODDisplayConsole *)1;
   bRestoreDisplayTerminal = 0;
   bOutputOnlyTerminal = 0;
   UT_ASSERT_EQ_INT(0, utt_ODUnixDisplayIsTTY());

   bRestoreDisplayTerminal = 1;
   UT_ASSERT_EQ_INT(1, utt_ODUnixDisplayIsTTY());
   bRestoreDisplayTerminal = 0;
   bOutputOnlyTerminal = 1;
   UT_ASSERT_EQ_INT(1, utt_ODUnixDisplayIsTTY());

   pLocalConsole = NULL;
   UT_ASSERT_EQ_INT(0, utt_ODUnixDisplayIsTTY());
}

static const UTTestCase ut_cases[] = {
   {"active interactive or operator TTY", recognizes_only_an_active_terminal_presenter}
};
