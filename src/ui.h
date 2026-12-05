#ifndef UI_H
#define UI_H

#include <stdint.h>

/* Logical keys returned by ui_key(); everything else comes back as the
   upper-cased character. */
#define K_UP      1
#define K_DOWN    2
#define K_LEFT    3
#define K_RIGHT   4
#define K_ENTER   5
#define K_ESC     6

extern uint8_t ui_w, ui_h;

/* Box-drawing characters: horizontal line, bottom-left corner; and the
   right arrow that marks the selected menu row. */
#ifdef __ATARI__
#define UI_HLINE '\x12'
#define UI_CORNER '\x1A'
#define UI_ARROW '\x1F'
#elif defined(__APPLE2__)
/* MouseText's middle line (for both) where the machine has it, '-' and
   '+' otherwise; set by ui_init(). */
extern uint8_t ui_mousetext;
extern char ui_hline, ui_corner;
#define UI_HLINE ui_hline
#define UI_CORNER ui_corner
#define UI_ARROW '>'
#else
#define UI_HLINE '-'
#define UI_CORNER '+'
#define UI_ARROW '>'
#endif      /* screen size, set by ui_init() */

void ui_init(void);
/* Reverse-video bar on row 0: "PARCEL" left, right (if any) at the right. */
void ui_title(const char *right);
/* The same bar with any left text. The caller keeps left and right short
   enough to fit side by side. */
void ui_bar(const char *left, const char *right);
/* Key help ("RET=Track A=Add") on the last row, all in reverse video. */
void ui_help(const char *text);
/* Print s at x,y, truncated to the screen width - 1, padded with blanks to
   there (so it also clears the old text). rev = reverse video. */
void ui_line(uint8_t x, uint8_t y, const char *s, uint8_t rev);
/* Clear rows y0..y1-1. */
void ui_clear_rows(uint8_t y0, uint8_t y1);
/* Wait for a key and map it (arrows, I/K/J/L, N/P, Enter, Esc). */
uint8_t ui_key(void);
/* Apply key c to the text in buf (room for max chars). */
void ui_edit_key(char *buf, uint8_t max, uint8_t c);
void ui_message(uint8_t y, const char *msg);
/* Show a FujiNet error at row y (two lines). */
void ui_error(uint8_t y, uint8_t err);
/* Word-wrap s over up to maxlines rows starting at row y, width ui_w-1.
   Returns the number of rows used (at least 1). */
uint8_t ui_wrap(uint8_t y, const char *s, uint8_t maxlines);
/* ui_input() flags: upper-case what is typed; Ctrl+V pastes the first
   line of the FujiNet clipboard. */
#define UI_UPPER  1
#define UI_PASTE  2
/* Ctrl+V. */
#define CH_PASTE  0x16
/* Edit buf in place on row y from column x. RETURN -> 1, ESC -> 0. */
uint8_t ui_input(uint8_t x, uint8_t y, char *buf, uint8_t max, uint8_t flags);

#endif
