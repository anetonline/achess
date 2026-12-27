#define UT_CUSTOM_MOCK_ODDisplayConsoleKey
unsigned short utm_ODDisplayConsoleKey(const struct st_console_event *event)
{
   if(event->type == ST_CONSOLE_EVENT_KEY_CODE)
      return(OD_KEY_F12 << 8);
   return(event->type == ST_CONSOLE_EVENT_TEXT ? 0xb3 : 0);
}

static void keeps_mouse_coordinates_and_translates_keys_and_close(void)
{
   struct st_console_event input = {0};
   tODBitmapEvent event = {0};

   input.type = ST_CONSOLE_EVENT_FOCUS;
   UT_ASSERT(!utt_ODBitmapTranslateEvent(&input, &event));
   input.type = ST_CONSOLE_EVENT_KEY_CODE;
   UT_ASSERT(utt_ODBitmapTranslateEvent(&input, &event));
   UT_ASSERT_EQ_INT(OD_BITMAP_EXTENDED_KEY, event.type);
   UT_ASSERT_EQ_UINT(OD_KEY_F12, event.data.key);
   input.type = ST_CONSOLE_EVENT_TEXT;
   UT_ASSERT(utt_ODBitmapTranslateEvent(&input, &event));
   UT_ASSERT_EQ_INT(OD_BITMAP_CHARACTER, event.type);
   UT_ASSERT_EQ_UINT(0xb3, event.data.key);

   input.type = ST_CONSOLE_EVENT_MOUSE;
   input.data.mouse.action = ST_CONSOLE_MOUSE_BUTTON;
   input.data.mouse.pixel_x = 319;
   input.data.mouse.pixel_y = 199;
   input.data.mouse.buttons = ST_CONSOLE_MOUSE_BUTTON_LEFT | ST_CONSOLE_MOUSE_BUTTON_RIGHT;
   UT_ASSERT(utt_ODBitmapTranslateEvent(&input, &event));
   UT_ASSERT_EQ_INT(OD_BITMAP_MOUSE_BUTTON, event.type);
   UT_ASSERT_EQ_INT(319, event.data.mouse.x);
   UT_ASSERT_EQ_INT(199, event.data.mouse.y);
   UT_ASSERT_EQ_UINT(OD_BITMAP_MOUSE_LEFT | OD_BITMAP_MOUSE_RIGHT, event.data.mouse.buttons);

   input.data.mouse.action = ST_CONSOLE_MOUSE_WHEEL;
   input.data.mouse.pixel_x = input.data.mouse.pixel_y = -1;
   input.data.mouse.wheel_y = -2;
   UT_ASSERT(utt_ODBitmapTranslateEvent(&input, &event));
   UT_ASSERT_EQ_INT(OD_BITMAP_MOUSE_WHEEL, event.type);
   UT_ASSERT_EQ_INT(-1, event.data.mouse.x);
   UT_ASSERT_EQ_INT(-2, event.data.mouse.wheel_y);

   input.type = ST_CONSOLE_EVENT_CLOSE;
   UT_ASSERT(utt_ODBitmapTranslateEvent(&input, &event));
   UT_ASSERT_EQ_INT(OD_BITMAP_CLOSE, event.type);
}

static const UTTestCase ut_cases[] = {
   {"logical bitmap events", keeps_mouse_coordinates_and_translates_keys_and_close}
};
