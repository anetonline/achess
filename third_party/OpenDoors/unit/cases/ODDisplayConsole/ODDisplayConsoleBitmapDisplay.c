static void reports_the_interactive_graphical_display(void)
{
   UT_ASSERT_NULL(utt_ODDisplayConsoleBitmapDisplay());
   bitmap_display = (st_console_display_t *)1;
   UT_ASSERT_EQ_PTR(bitmap_display, utt_ODDisplayConsoleBitmapDisplay());
}

static const UTTestCase ut_cases[] = {
   {"interactive bitmap display", reports_the_interactive_graphical_display}
};
