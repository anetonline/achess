#if defined(OD_UNIX_LOCAL_DISPLAY) || defined(OD_WINDOWS_LOCAL_DISPLAY)
#define UT_CUSTOM_MOCK_ODTimerStart
#define UT_CUSTOM_MOCK_ODTimerLeft
#define UT_CUSTOM_MOCK_st_console_event_try
#define UT_CUSTOM_MOCK_st_console_event_timedwait
#define UT_CUSTOM_MOCK_st_time_utc_deadline_after_ms
#define UT_CUSTOM_MOCK_ODBitmapTranslateEvent
#define UT_CUSTOM_MOCK_ODInQueueResetLastActivity
#define UT_CUSTOM_MOCK_od_kernel

static int ut_try, ut_wait, ut_clock_error;
static tODMilliSec ut_timeout, ut_remaining, ut_slice;
static enum st_console_event_type ut_event;
static unsigned ut_kernel, ut_activity, ut_timer_starts;
static BOOL ut_shutdown;

void utm_ODTimerStart(tODTimer *timer, tODMilliSec timeout)
{
   (void)timer;
   UT_ASSERT_EQ_UINT(ut_timeout, timeout);
   ++ut_timer_starts;
}

tODMilliSec utm_ODTimerLeft(tODTimer *timer)
{
   (void)timer;
   return(ut_remaining);
}

int utm_st_console_event_try(st_console_t *console, struct st_console_event *event)
{
   int result = ut_try;
   UT_ASSERT_EQ_PTR(LocalBitmap.console, console);
   event->type = ut_event;
   if(ut_try == 0)
      ut_try = IO_ERROR_WOULD_BLOCK;
   return(result);
}

int utm_st_console_event_timedwait(st_console_t *console, struct st_console_event *event,
   const struct timespec *deadline)
{
   UT_ASSERT_EQ_PTR(LocalBitmap.console, console);
   UT_ASSERT_EQ_INT(123, deadline->tv_sec);
   event->type = ut_wait == 0 ? ST_CONSOLE_EVENT_TEXT : ut_event;
   return(ut_wait);
}

int utm_st_time_utc_deadline_after_ms(struct timespec *deadline, int64_t timeout)
{
   UT_ASSERT_EQ_UINT(ut_slice, timeout);
   deadline->tv_sec = 123;
   return(ut_clock_error);
}

BOOL utm_ODBitmapTranslateEvent(const struct st_console_event *input, tODBitmapEvent *event)
{
   if(input->type == ST_CONSOLE_EVENT_FOCUS)
      return(FALSE);
   event->type = input->type == ST_CONSOLE_EVENT_CLOSE ? OD_BITMAP_CLOSE : OD_BITMAP_CHARACTER;
   event->data.key = 'a';
   return(TRUE);
}

void utm_ODInQueueResetLastActivity(tODInQueueHandle queue)
{
   UT_ASSERT_EQ_PTR(hODInputQueue, queue);
   ++ut_activity;
}

ODAPIDEF void ODCALL utm_od_kernel(void)
{
   ++ut_kernel;
   ut_remaining = 0;
   if(ut_shutdown)
      LocalBitmap.console = NULL;
   else if(ut_timeout == OD_NO_TIMEOUT)
   {
      ut_try = 0;
      ut_event = ST_CONSOLE_EVENT_CLOSE;
   }
}

static void resets_wait_fixture(void)
{
   LocalBitmap.console = (st_console_t *)1;
   LocalBitmap.close_requested = FALSE;
   od_control.baud = 0;
   ut_try = IO_ERROR_WOULD_BLOCK;
   ut_wait = IO_ERROR_TIMED_OUT;
   ut_timeout = 100;
   ut_remaining = 100;
   ut_slice = 50;
   ut_event = ST_CONSOLE_EVENT_FOCUS;
   ut_kernel = ut_activity = ut_timer_starts = 0;
   ut_shutdown = FALSE;
   ut_clock_error = 0;
}

static void polls_and_discards_events_without_a_bitmap_representation(void)
{
   tODBitmapEvent event;

   resets_wait_fixture();
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_wait(&LocalBitmap, NULL, 0));
   ut_try = 0;
   UT_ASSERT_EQ_INT(OD_BITMAP_TIMEOUT, utt_od_local_bitmap_wait(&LocalBitmap, &event, 0));
   ut_try = 0;
   ut_event = ST_CONSOLE_EVENT_TEXT;
   UT_ASSERT_EQ_INT(OD_BITMAP_OK, utt_od_local_bitmap_wait(&LocalBitmap, &event, 0));
   UT_ASSERT_EQ_INT(OD_BITMAP_CHARACTER, event.type);
   UT_ASSERT_EQ_UINT(1, ut_activity);
   ut_try = IO_ERROR_IO;
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_wait(&LocalBitmap, &event, 0));
   UT_ASSERT_EQ_UINT(0, ut_timer_starts);
}

static void operator_input_keeps_the_callers_inactivity_timer(void)
{
   tODBitmapEvent event;

   resets_wait_fixture();
   od_control.baud = 9600;
   ut_try = 0;
   ut_event = ST_CONSOLE_EVENT_TEXT;
   UT_ASSERT_EQ_INT(OD_BITMAP_OK, utt_od_local_bitmap_wait(&LocalBitmap, &event, 0));
   UT_ASSERT_EQ_INT(OD_BITMAP_CHARACTER, event.type);
   UT_ASSERT_EQ_UINT(0, ut_activity);
}

static void bounds_a_finite_wait_and_reports_clock_failure(void)
{
   tODBitmapEvent event;
   resets_wait_fixture();
   UT_ASSERT_EQ_INT(OD_BITMAP_TIMEOUT, utt_od_local_bitmap_wait(&LocalBitmap, &event, ut_timeout));
   UT_ASSERT_EQ_UINT(1, ut_kernel);
   UT_ASSERT_EQ_UINT(1, ut_timer_starts);

   resets_wait_fixture();
   ut_remaining = 0;
   UT_ASSERT_EQ_INT(OD_BITMAP_TIMEOUT, utt_od_local_bitmap_wait(&LocalBitmap, &event, ut_timeout));
   UT_ASSERT_EQ_UINT(0, ut_kernel);

   resets_wait_fixture();
   ut_remaining = ut_slice = 25;
   ut_clock_error = 1;
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_wait(&LocalBitmap, &event, ut_timeout));
   ut_clock_error = 0;
   ut_try = 0;
   ut_remaining = 0;
   UT_ASSERT_EQ_INT(OD_BITMAP_TIMEOUT, utt_od_local_bitmap_wait(&LocalBitmap, &event, ut_timeout));
   ut_remaining = ut_slice = 25;
   ut_try = 0;
   ut_wait = 0;
   UT_ASSERT_EQ_INT(OD_BITMAP_OK, utt_od_local_bitmap_wait(&LocalBitmap, &event, ut_timeout));
}

static void waits_indefinitely_until_close_or_door_shutdown(void)
{
   tODBitmapEvent event;
   resets_wait_fixture();
   ut_timeout = OD_NO_TIMEOUT;
   ut_try = 0;
   UT_ASSERT_EQ_INT(OD_BITMAP_OK, utt_od_local_bitmap_wait(&LocalBitmap, &event, ut_timeout));
   UT_ASSERT_EQ_INT(OD_BITMAP_CLOSE, event.type);
   UT_ASSERT_EQ_UINT(0, ut_activity);
   UT_ASSERT_EQ_UINT(1, ut_kernel);
   UT_ASSERT_EQ_UINT(0, ut_timer_starts);
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_wait(&LocalBitmap, &event, 0));

   resets_wait_fixture();
   ut_shutdown = TRUE;
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_wait(&LocalBitmap, &event, ut_timeout));
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_wait(&LocalBitmap, &event, 0));
}
#endif

static void rejects_a_missing_bitmap(void)
{
   tODBitmapEvent event;
   UT_ASSERT_EQ_INT(OD_BITMAP_ERROR, utt_od_local_bitmap_wait(NULL, &event, 0));
}

static const UTTestCase ut_cases[] = {
   {"missing handle", rejects_a_missing_bitmap},
#if defined(OD_UNIX_LOCAL_DISPLAY) || defined(OD_WINDOWS_LOCAL_DISPLAY)
   {"polling", polls_and_discards_events_without_a_bitmap_representation},
   {"caller inactivity", operator_input_keeps_the_callers_inactivity_timer},
   {"finite waits", bounds_a_finite_wait_and_reports_clock_failure},
   {"window and door shutdown", waits_indefinitely_until_close_or_door_shutdown}
#endif
};
