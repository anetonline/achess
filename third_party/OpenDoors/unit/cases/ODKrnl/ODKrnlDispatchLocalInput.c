#define UT_CUSTOM_MOCK_ODKrnlHandleLocalKey

#ifdef ODPLAT_DOS32
#define UT_CALLBACK ODCALL
#else
#define UT_CALLBACK
#endif

static unsigned ut_calls;
static char ut_sequence[3];
static WORD ut_expected_key;
static int ut_end_session;

static void UT_CALLBACK ut_local_input(INT16 key)
{
   UT_ASSERT_EQ_UINT(ut_expected_key, (WORD)key);
   UT_ASSERT(ut_calls < sizeof(ut_sequence));
   ut_sequence[ut_calls++] = 'L';
   if(ut_end_session == 1)
      bODInitialized = FALSE;
   if(ut_end_session == 2)
      eODLifecycleState = kODLifecycleExitPending;
}

static void UT_CALLBACK ut_personality(BYTE operation)
{
   UT_ASSERT_EQ_INT(PEROP_CUSTOMKEY, operation);
   UT_ASSERT_EQ_UINT(ut_expected_key, (WORD)od_control.od_last_hot);
   UT_ASSERT(ut_calls < sizeof(ut_sequence));
   ut_sequence[ut_calls++] = 'P';
   od_control.od_last_hot = 0;
}

static void UT_CALLBACK ut_hot_function(void)
{
   UT_ASSERT(ut_calls < sizeof(ut_sequence));
   ut_sequence[ut_calls++] = 'H';
}

void utm_ODKrnlHandleLocalKey(WORD key)
{
   UT_ASSERT_EQ_UINT(ut_expected_key, key);
   UT_ASSERT(ut_calls < sizeof(ut_sequence));
   ut_sequence[ut_calls++] = 'Q';
}

static void reset_dispatch(void)
{
   bODInitialized = TRUE;
   eODLifecycleState = kODLifecycleActive;
   od_control.od_local_input = ut_local_input;
   od_control.od_last_hot = 0;
   od_control.od_num_keys = 2;
   od_control.od_hot_key[0] = OD_KEY_UP << 8;
   od_control.od_hot_function[0] = NULL;
   od_control.od_hot_key[1] = OD_KEY_F2 << 8;
   od_control.od_hot_function[1] = ut_hot_function;
   pfCurrentPersonality = NULL;
   ut_calls = 0;
   ut_end_session = 0;
}

static void invokes_the_local_callback_before_queueing_an_unmatched_key(void)
{
   reset_dispatch();
   ut_expected_key = OD_KEY_F1 << 8;
   utt_ODKrnlDispatchLocalInput(ut_expected_key, TRUE);
   UT_ASSERT_EQ_UINT(2, ut_calls);
   UT_ASSERT_EQ_INT('L', ut_sequence[0]);
   UT_ASSERT_EQ_INT('Q', ut_sequence[1]);

   reset_dispatch();
   od_control.od_local_input = NULL;
   utt_ODKrnlDispatchLocalInput(ut_expected_key, TRUE);
   UT_ASSERT_EQ_UINT(1, ut_calls);
   UT_ASSERT_EQ_INT('Q', ut_sequence[0]);
}

static void consumes_registered_hotkeys_with_or_without_callbacks(void)
{
   reset_dispatch();
   ut_expected_key = OD_KEY_F2 << 8;
   utt_ODKrnlDispatchLocalInput(ut_expected_key, TRUE);
   UT_ASSERT_EQ_UINT(1, ut_calls);
   UT_ASSERT_EQ_INT('H', ut_sequence[0]);
   UT_ASSERT_EQ_UINT(ut_expected_key, (WORD)od_control.od_last_hot);

   reset_dispatch();
   pfCurrentPersonality = ut_personality;
   utt_ODKrnlDispatchLocalInput(ut_expected_key, TRUE);
   UT_ASSERT_EQ_UINT(2, ut_calls);
   UT_ASSERT_EQ_INT('P', ut_sequence[0]);
   UT_ASSERT_EQ_INT('H', ut_sequence[1]);
   UT_ASSERT_EQ_INT(0, od_control.od_last_hot);

   reset_dispatch();
   ut_expected_key = OD_KEY_UP << 8;
   utt_ODKrnlDispatchLocalInput(ut_expected_key, TRUE);
   UT_ASSERT_EQ_UINT(0, ut_calls);
   UT_ASSERT_EQ_UINT(ut_expected_key, (WORD)od_control.od_last_hot);
}

static void dispatches_a_reserved_arrow_as_ordinary_input(void)
{
   reset_dispatch();
   ut_expected_key = OD_KEY_UP << 8;
   utt_ODKrnlDispatchLocalInput(ut_expected_key, FALSE);
   UT_ASSERT_EQ_UINT(2, ut_calls);
   UT_ASSERT_EQ_INT('L', ut_sequence[0]);
   UT_ASSERT_EQ_INT('Q', ut_sequence[1]);
   UT_ASSERT_EQ_INT(0, od_control.od_last_hot);
}

static void skips_the_queue_when_the_callback_ends_the_session(void)
{
   reset_dispatch();
   ut_expected_key = 'A';
   ut_end_session = 1;
   utt_ODKrnlDispatchLocalInput(ut_expected_key, TRUE);
   UT_ASSERT_EQ_UINT(1, ut_calls);
   UT_ASSERT_EQ_INT('L', ut_sequence[0]);

   reset_dispatch();
   ut_end_session = 2;
   utt_ODKrnlDispatchLocalInput(ut_expected_key, TRUE);
   UT_ASSERT_EQ_UINT(1, ut_calls);
   UT_ASSERT_EQ_INT('L', ut_sequence[0]);
}

static const UTTestCase ut_cases[] = {
   {"local callback and queue order", invokes_the_local_callback_before_queueing_an_unmatched_key},
   {"registered hotkeys", consumes_registered_hotkeys_with_or_without_callbacks},
   {"reserved arrow", dispatches_a_reserved_arrow_as_ordinary_input},
   {"callback exit", skips_the_queue_when_the_callback_ends_the_session}
};
