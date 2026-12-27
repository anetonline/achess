#define OD_ACCEPTANCE_NO_LOCAL_CONFIG
#include "test_support.h"

#include <stdlib.h>
#include <string.h>

static unsigned f1_callbacks;
static unsigned f2_callbacks;
static unsigned hotkey_callbacks;

static void LocalInput(INT16 key)
{
   if(key == (OD_KEY_F1 << 8))
      ++f1_callbacks;
   if(key == (OD_KEY_F2 << 8))
      ++f2_callbacks;
}

static void LocalHotkey(void)
{
   ++hotkey_callbacks;
}

static int RunLocalSession(const char *scenario)
{
   tODInputEvent event;
   int callbacks = strcmp(scenario, "local-callbacks") == 0;
   int wide = strcmp(scenario, "local-wide") == 0;

   od_control.od_force_local = TRUE;
   od_control.od_disable &= ~(DIS_LOCAL_INPUT | DIS_SYSOP_KEYS);
   if(wide)
   {
      od_control.user_screenwidth = 100;
      od_control.user_screen_length = 30;
   }
   od_init();
   OD_TEST_CHECK(od_control.baud == 0);
   OD_TEST_CHECK(od_control.od_com_method == 0);
   if(strcmp(scenario, "local-off") == 0)
   {
      OD_TEST_CHECK(od_control.od_silent_mode);
      OD_TEST_CHECK(!od_local_display_is_tty());
      od_disp_str("LOCAL-OFF");
      od_exit(0, FALSE);
      return(0);
   }
   if(strcmp(scenario, "local-spawn") == 0)
   {
      const char *args[] = {"sh", "-c",
         "printf CHILD-READY; IFS= read -r line; test \"$line\" = child", NULL};
      OD_TEST_CHECK(od_spawnvpe(P_WAIT, "/bin/sh", args, NULL) == 0);
   }
   if(callbacks)
   {
      od_control.od_local_input = LocalInput;
      od_control.od_num_keys = 1;
      od_control.od_hot_key[0] = OD_KEY_F2 << 8;
      od_control.od_hot_function[0] = LocalHotkey;
   }
   od_disp_str(od_local_display_is_tty() ? "LOCAL-TTY" : "LOCAL-OTHER");
   od_disp_emu("\x1b[2;1H\x1b[5;31mLOCAL-ONLY:\xb3", FALSE);
   if(strcmp(scenario, "local-close") == 0)
   {
      OD_TEST_CHECK(!od_get_input(&event, 4000, GETIN_NORMAL));
      OD_TEST_CHECK(od_control_get() == NULL);
      return(0);
   }
   if(wide)
   {
      INT row, column;
      BYTE cells[2];
      unsigned char snapshot[48 + 100 * 30 * 2];

      od_set_cursor(30, 94);
      od_get_cursor(&row, &column);
      OD_TEST_CHECK(row == 30 && column == 94);
      od_disp_str("WIDEEND");
      OD_TEST_CHECK(od_gettext(100, 29, 100, 29, cells));
      OD_TEST_CHECK(cells[0] == 'D');
      OD_TEST_CHECK(od_save_screen_size() == sizeof(snapshot));
      OD_TEST_CHECK(od_save_screen_ex(snapshot, sizeof(snapshot)));
      cells[0] = ' ';
      OD_TEST_CHECK(od_puttext(100, 29, 100, 29, cells));
      OD_TEST_CHECK(od_restore_screen_ex(snapshot, sizeof(snapshot)));
      OD_TEST_CHECK(od_gettext(100, 29, 100, 29, cells));
      OD_TEST_CHECK(cells[0] == 'D');
   }
   if(callbacks)
   {
      OD_TEST_CHECK(od_get_input(&event, 4000, GETIN_NORMAL));
      OD_TEST_CHECK(event.EventType == EVENT_EXTENDED_KEY && event.chKeyPress == OD_KEY_F1);
      OD_TEST_CHECK(!event.bFromRemote && f1_callbacks == 1);
   }
   OD_TEST_CHECK(od_get_input(&event, 4000, GETIN_NORMAL));
   OD_TEST_CHECK(event.EventType == EVENT_CHARACTER && event.chKeyPress == 'x');
   OD_TEST_CHECK(!event.bFromRemote);
   if(callbacks)
   {
      OD_TEST_CHECK(f2_callbacks == 0 && hotkey_callbacks == 1);
      OD_TEST_CHECK(od_control.od_last_hot == (OD_KEY_F2 << 8));
   }
   OD_TEST_CHECK(od_get_input(&event, 4000, GETIN_NORMAL));
   OD_TEST_CHECK(event.EventType == EVENT_EXTENDED_KEY && event.chKeyPress == OD_KEY_UP);
   OD_TEST_CHECK(!event.bFromRemote);
   od_disp_str("LOCAL-KEYS-OK");
   od_sleep(100);
   od_exit(0, FALSE);
   OD_TEST_CHECK(!od_local_display_is_tty());
   return(0);
}

int main(int argc, char **argv)
{
   int backpressure = argc == 3 && strcmp(argv[2], "backpressure") == 0;
   unsigned i;

   OD_TEST_CHECK(argc == 2 || argc == 3);
   OD_TEST_CHECK(!od_local_display_is_tty());
   if(argc == 3 && !backpressure)
   {
      char *options[] = {argv[0], argv[2], NULL};
      OD_TEST_CHECK(strcmp(argv[2], "-SILENT") == 0);
      od_parse_cmd_line(2, options);
      OD_TEST_CHECK(od_control.od_silent_mode);
   }
   od_control.od_disable = DIS_INFOFILE | DIS_NAME_PROMPT | DIS_TIMEOUT |
      DIS_LOCAL_INPUT | DIS_SYSOP_KEYS;
   od_control.od_nocopyright = TRUE;
   od_control.od_noexit = TRUE;
   od_control.user_ansi = TRUE;
   if(strncmp(argv[1], "local", 5) == 0)
      return(RunLocalSession(argv[1]));
   od_control.baud = 38400;
   if(argv[1][0] != '-')
   {
      od_control.od_use_socket = TRUE;
      od_control.od_open_handle = strtoul(argv[1], NULL, 10);
   }
   else
   {
      od_control.od_disable |= DIS_CARRIERDETECT;
   }
   od_init();
   OD_TEST_CHECK(od_control.od_com_method
      == (argv[1][0] == '-' ? COM_STDIO : COM_SOCKET));
   od_disp_str("CALLER-READY");
   fflush(stdout);
   od_disp_emu("\x1b[2;1H\x1b[31mLOCAL-ONLY:\xb3", FALSE);
   od_disp_str(od_local_display_is_tty() ? "CALLER-TTY" : "CALLER-OTHER");
   OD_TEST_CHECK(od_get_key(TRUE) == 'x');
   if(backpressure)
   {
      for(i = 0; i < 256; ++i)
         od_disp_str("0123456789abcdefghijklmnopqrstuvwxyz"
            "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789\r\n");
      od_disp_emu("\x1b[2;1H\x1b[0mLATEST-OPERATOR", FALSE);
      od_disp_str("CALLER-PROGRESS");
      OD_TEST_CHECK(od_get_key(TRUE) == 'y');
   }
   od_disp_str("CALLER-DONE");
   od_exit(0, FALSE);
   return(0);
}
