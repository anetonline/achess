static BYTE ut_screen[OD_SCREEN_WIDTH * OD_SCREEN_HEIGHT * 2];

static void checks_attribute_bytes_through_the_end_of_the_screen(void)
{
   ut_screen[0] = 0x80;
   ut_screen[1] = 0x7f;
   UT_ASSERT_EQ_INT(FALSE, utt_ODScrnHasBlink(ut_screen));

   ut_screen[sizeof(ut_screen) - 1] = 0x91;
   UT_ASSERT_EQ_INT(TRUE, utt_ODScrnHasBlink(ut_screen));
}

static const UTTestCase ut_cases[] = {
   {"blink attributes", checks_attribute_bytes_through_the_end_of_the_screen}
};
