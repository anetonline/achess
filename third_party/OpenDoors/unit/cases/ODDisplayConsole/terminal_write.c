#define UT_CUSTOM_MOCK_memcpy

void *utm_memcpy(void *destination, const void *source, size_t size)
{
   return(memcpy(destination, source, size));
}

static void appends_output_within_the_fixed_buffer(void)
{
   static tODTerminalOutput terminal;
   const unsigned char first[] = {27, '['};
   const unsigned char second[] = {'0', 'm'};

   UT_ASSERT_EQ_INT(0, utt_terminal_write(&terminal, first, sizeof(first)));
   UT_ASSERT_EQ_INT(0, utt_terminal_write(&terminal, second, sizeof(second)));
   UT_ASSERT_EQ_UINT(4, terminal.length);
   UT_ASSERT_EQ_INT(27, terminal.bytes[0]);
   UT_ASSERT_EQ_INT('[', terminal.bytes[1]);
   UT_ASSERT_EQ_INT('0', terminal.bytes[2]);
   UT_ASSERT_EQ_INT('m', terminal.bytes[3]);

   terminal.length = sizeof(terminal.bytes) - sizeof(first);
   UT_ASSERT_EQ_INT(0, utt_terminal_write(&terminal, first, sizeof(first)));
   UT_ASSERT_EQ_UINT(sizeof(terminal.bytes), terminal.length);
   UT_ASSERT_EQ_INT(ENOBUFS, utt_terminal_write(&terminal, second, sizeof(second)));
   UT_ASSERT_EQ_UINT(sizeof(terminal.bytes), terminal.length);
}

static const UTTestCase ut_cases[] = {
   {"bounded ANSI output buffer", appends_output_within_the_fixed_buffer}
};
