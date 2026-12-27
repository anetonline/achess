#define UT_CUSTOM_MOCK_st_console_event_try
#define UT_CUSTOM_MOCK_ODDisplayConsoleKey

static tODDisplayConsole ut_display = {.console = (st_console_t *)1};
static unsigned ut_index;
static enum st_console_event_type ut_events[] = {
   ST_CONSOLE_EVENT_FOCUS, ST_CONSOLE_EVENT_KEY_CODE, ST_CONSOLE_EVENT_TEXT,
   ST_CONSOLE_EVENT_CODEPAGE_BYTE, ST_CONSOLE_EVENT_KEY_CODE, ST_CONSOLE_EVENT_CLOSE
};

int utm_st_console_event_try(st_console_t *console, struct st_console_event *event)
{
   UT_ASSERT_EQ_PTR(ut_display.console, console);
   if(ut_index == sizeof(ut_events) / sizeof(ut_events[0]))
      return(1);
   event->type = ut_events[ut_index++];
   if(event->type == ST_CONSOLE_EVENT_KEY_CODE)
      event->data.key.modifiers = ST_CONSOLE_MODIFIER_SHIFT | ST_CONSOLE_MODIFIER_CONTROL;
   if(event->type == ST_CONSOLE_EVENT_TEXT)
      event->data.text.modifiers = ST_CONSOLE_MODIFIER_ALT | ST_CONSOLE_MODIFIER_CAPS_LOCK
         | ST_CONSOLE_MODIFIER_NUM_LOCK;
   return(0);
}

uint16_t utm_ODDisplayConsoleKey(const struct st_console_event *event)
{
   return(event->type == ST_CONSOLE_EVENT_FOCUS ? 0 : 'x');
}

static void skips_non_key_events_and_reports_close(void)
{
   unsigned short key = 0;
   unsigned char shift = 0;
   UT_ASSERT_EQ_INT(1, utt_ODDisplayConsoleReadKey(&ut_display, &key, &shift));
   UT_ASSERT_EQ_UINT(0x06, shift);
   UT_ASSERT_EQ_UINT('x', key);
   UT_ASSERT_EQ_UINT(2, ut_index);
   UT_ASSERT_EQ_INT(1, utt_ODDisplayConsoleReadKey(&ut_display, &key, &shift));
   UT_ASSERT_EQ_UINT(0x68, shift);
   UT_ASSERT_EQ_INT(1, utt_ODDisplayConsoleReadKey(&ut_display, &key, &shift));
   UT_ASSERT_EQ_UINT(0, shift);
   UT_ASSERT_EQ_INT(1, utt_ODDisplayConsoleReadKey(&ut_display, &key, NULL));
   UT_ASSERT_EQ_INT(-1, utt_ODDisplayConsoleReadKey(&ut_display, &key, NULL));
   UT_ASSERT_EQ_INT(0, utt_ODDisplayConsoleReadKey(&ut_display, &key, NULL));
}

static const UTTestCase ut_cases[] = {
   {"input polling", skips_non_key_events_and_reports_close}
};
