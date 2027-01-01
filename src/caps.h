/* ANetCHESS -- what the caller's terminal can do, and the player's color
 * setting.  Queries are sent only to terminals that answer the first one:
 *
 *   any terminal answering Device Attributes   asked its name (XTVERSION)
 *                                              and Secondary DA
 *   SyncTERM (CTerm)                           feature list, version, cell
 *                                              size, MIDI, JPEG XL; bright
 *                                              backgrounds on
 *   SyncTERM 1.10 up, RGTerm: pixel graphics   HD: battles are pictures
 *                                              (each is sent once, into
 *                                              SyncTERM's cache)
 *
 * A plain ANSI terminal that answers nothing is sent nothing else. */
#ifndef AC_CAPS_H
#define AC_CAPS_H

enum { COLOR_AUTO, COLOR_16, COLOR_256, COLOR_24BIT, COLOR_HD, NCOLOR_PREFS };

void caps_detect(void);          /* after term_init */
void caps_start(void);           /* switch on what's there (bright backgrounds, sync) */
void caps_stop(void);            /* put the caller's terminal back */
int  caps_can_256(void);
int  caps_can_24bit(void);
int  caps_can_hd(void);          /* pixel graphics (SyncTERM 1.10 up, RGTerm), a working cache */
const char *caps_hd_why_not(void); /* SyncTERM without HD: what to change, else NULL */
int  caps_hd_on(void);
int  caps_cache_ok(void);        /* SyncTERM's cache answers: its APCs (audio too) work */
void caps_set_color(int pref);   /* COLOR_*: the output depth (HD may send the sheet first) */
const char *caps_describe(void); /* one line for the Options screen */
const char *caps_color_name(int pref);
const char *caps_display_name(void);   /* what is on screen now: "HD", "24-bit", ... */
int  caps_cached(const char *name);    /* a file in this BBS's cache: 1 yes, 0 no, -1 no answer */
int  caps_store(const char *name, const unsigned char *data, unsigned size);
int  caps_next_color(int pref);         /* the next setting this terminal can show */
int  caps_picture_ready(int id);           /* PIC_* (hd.h): in the terminal's cache now? 0: HD went off */
void caps_draw_picture(int id, int row, int rows);   /* with the next flush, its top at this text row */

#endif
