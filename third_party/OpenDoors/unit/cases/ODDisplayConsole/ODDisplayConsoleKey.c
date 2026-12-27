#define UT_CUSTOM_MOCK_st_codepage_from_unicode

bool utm_st_codepage_from_unicode(uint8_t *output, enum st_codepage page, uint32_t codepoint)
{
   UT_ASSERT_EQ_INT(ST_CODEPAGE_CP437, page);
   if(codepoint != 0x2502)
      return(false);
   *output = 0xb3;
   return(true);
}

static void maps_console_events_to_dos_keys(void)
{
   struct st_console_event event = {.type = ST_CONSOLE_EVENT_KEY_CODE};
   event.data.key.code = '\t';
   UT_ASSERT_EQ_UINT('\t', utt_ODDisplayConsoleKey(&event));
   event.data.key.modifiers = ST_CONSOLE_MODIFIER_SHIFT;
   UT_ASSERT_EQ_UINT(OD_KEY_SHIFTTAB << 8, utt_ODDisplayConsoleKey(&event));
   event.data.key.code = ST_CONSOLE_KEY_UP;
   UT_ASSERT_EQ_UINT(OD_KEY_UP << 8, utt_ODDisplayConsoleKey(&event));
   event.data.key.code = ST_CONSOLE_KEY_UP - 1;
   UT_ASSERT_EQ_UINT(0, utt_ODDisplayConsoleKey(&event));
   event.data.key.code = ST_CONSOLE_KEY_F12 + 1;
   UT_ASSERT_EQ_UINT(0, utt_ODDisplayConsoleKey(&event));

   event.type = ST_CONSOLE_EVENT_TEXT;
   event.data.text.codepoint = 0x2502;
   UT_ASSERT_EQ_UINT(0xb3, utt_ODDisplayConsoleKey(&event));
   event.data.text.codepoint = 0x1f600;
   UT_ASSERT_EQ_UINT(0, utt_ODDisplayConsoleKey(&event));
   event.type = ST_CONSOLE_EVENT_DOORWAY_KEY;
   event.data.doorway_key.scan_code = OD_KEY_F12;
   UT_ASSERT_EQ_UINT(OD_KEY_F12 << 8, utt_ODDisplayConsoleKey(&event));
   event.type = ST_CONSOLE_EVENT_CODEPAGE_BYTE;
   event.data.codepage_byte = 0x82;
   UT_ASSERT_EQ_UINT(0x82, utt_ODDisplayConsoleKey(&event));
   event.type = ST_CONSOLE_EVENT_FOCUS;
   UT_ASSERT_EQ_UINT(0, utt_ODDisplayConsoleKey(&event));
}

static const UTTestCase ut_cases[] = {
   {"DOS key conversion", maps_console_events_to_dos_keys}
};
