#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifdef __APPLE2__
/* CH_DEL and the up/down arrows. The //e has those keys; on a ][+,
   I/K/J/L move and the left arrow deletes. */
#define APPLE2_INCLUDE_IIE_CHARS
#endif
#include <conio.h>
#ifdef __ATARI__
#include <atari.h>
#endif

#include "fnhtml.h"
#include "clip.h"
#include "ui.h"

#define MAX_W 80

uint8_t ui_w, ui_h;
#ifdef __APPLE2__
uint8_t ui_mousetext;
char ui_hline = '-', ui_corner = '+';
#endif

void ui_init(void)
{
    screensize(&ui_w, &ui_h);
    if (ui_w > MAX_W)
        ui_w = MAX_W;
    cursor(0);
    /* White text on black. */
#ifdef __ATARI__
    /* GRAPHICS 0 takes the text's luminance from COLOR1 and its hue from
       the background, COLOR2; COLOR4 is the border. The logo DLI puts
       these shadows back below the header. */
    OS.color1 = 0x0E;
    OS.color2 = 0x00;
    OS.color4 = 0x00;
    /* No SIO beeps during FujiNet I/O. */
    OS.soundr = 0;
#elif defined(__APPLE2__)
    /* Text is always white on black. cc65 upper-cases everything for
       the ][+; the //e and later show lower case (and, with the
       alternate character set cc65 switches in, inverse lower case and
       MouseText). */
    if (get_ostype() >= APPLE_IIE)
        allow_lowercase(1);
    /* MouseText came with the enhanced //e (and is on every later
       machine). cc65 switches in the alternate character set there, so
       cputc() codes $C0-$DF print as MouseText $40-$5F. */
    if (get_ostype() >= APPLE_IIEENH) {
        ui_mousetext = 1;
        ui_hline = '\xD3';
        /* The L corner sits on the cell's bottom edge, below the text it
           leads into; the middle line lines up with it. */
        ui_corner = '\xD3';
    }
#else
    textcolor(COLOR_WHITE);
    bgcolor(COLOR_BLACK);
    bordercolor(COLOR_BLACK);
#endif
}

void ui_title(const char *right)
{
    ui_bar("PARCEL TRACKER", right);
}

void ui_bar(const char *left, const char *right)
{
    uint8_t n;
    uint8_t rlen = 0;

    if (right && right[0])
        rlen = strlen(right);
    revers(1);
    gotoxy(0, 0);
    cputs(left);
    n = strlen(left);
    /* Pad by hand: cputc(' ') honours reverse video. Stop one short of the
       last column so the cursor does not wrap. */
    while (n < ui_w - 1) {
        if (rlen && n == ui_w - 1 - rlen) {
            cputs(right);
            n += rlen;
        } else {
            cputc(' ');
            n++;
        }
    }
    revers(0);
}

void ui_line(uint8_t x, uint8_t y, const char *s, uint8_t rev)
{
    uint8_t n = x;
    uint8_t lim = ui_w - 1;

    gotoxy(x, y);
    revers(rev);
    while (n < lim && *s) {
        cputc(*s++);
        n++;
    }
    while (n < lim) {
        cputc(' ');
        n++;
    }
    revers(0);
}

void ui_help(const char *text)
{
    ui_line(0, ui_h - 1, text, 1);
}

void ui_clear_rows(uint8_t y0, uint8_t y1)
{
    while (y0 < y1)
        ui_line(0, y0++, "", 0);
}

uint8_t ui_key(void)
{
    uint8_t c = cgetc();

    if (c >= 'a' && c <= 'z')
        c -= 32;
    if (c == CH_CURS_UP || c == 'I')
        return K_UP;
    if (c == CH_CURS_DOWN || c == 'K')
        return K_DOWN;
    if (c == CH_CURS_LEFT || c == 'J' || c == 'P')
        return K_LEFT;
    if (c == CH_CURS_RIGHT || c == 'L' || c == 'N')
        return K_RIGHT;
#ifdef __ATARI__
    /* The unshifted arrow keys type these. */
    if (c == '-')
        return K_UP;
    if (c == '=')
        return K_DOWN;
    if (c == '+')
        return K_LEFT;
    if (c == '*')
        return K_RIGHT;
#endif
    if (c == CH_ENTER)
        return K_ENTER;
    if (c == CH_ESC)
        return K_ESC;
    return c;
}

void ui_edit_key(char *buf, uint8_t max, uint8_t c)
{
    uint8_t len = strlen(buf);

    /* Checked before the printable test: on Atari CH_DEL is 0x7E ('~'). */
#ifdef __APPLE2__
    /* The left arrow is the usual backspace; a ][+ has no DELETE key. */
    if (c == CH_DEL || c == CH_CURS_LEFT) {
#else
    if (c == CH_DEL) {
#endif
        if (len)
            buf[len - 1] = '\0';
    } else if (c >= 0x20 && c < 0x7F && len < max) {
        buf[len] = c;
        buf[len + 1] = '\0';
    }
}

void ui_message(uint8_t y, const char *msg)
{
    ui_line(0, y, msg, 0);
}

void ui_error(uint8_t y, uint8_t err)
{
    uint8_t code = fh_last_errcode();
    char buf[24];

    if (code <= 1)
        code = err;
    /* 212 is the firmware's HTTP 401/403, 170 its 404. */
    if (code == 212)
        ui_line(0, y, "Access denied by the site", 0);
    else if (code == 170)
        ui_line(0, y, "Not found", 0);
    else
        ui_line(0, y, "Request failed", 0);
    strcpy(buf, "FujiNet error ");
    utoa(code, buf + strlen(buf), 10);
    ui_line(0, y + 1, buf, 0);
}

uint8_t ui_wrap(uint8_t y, const char *s, uint8_t maxlines)
{
    char line[MAX_W + 1];
    uint8_t width = ui_w - 1;
    uint8_t used = 0;
    uint8_t len, brk;

    while (used < maxlines) {
        while (*s == ' ')
            s++;
        if (!*s && used)
            break;
        len = 0;
        while (s[len] && len < width)
            len++;
        brk = len;
        if (s[len]) {
            /* Line is full: back up to the last space if there is one. */
            while (brk > 0 && s[brk] != ' ')
                brk--;
            if (brk)
                len = brk;
        }
        memcpy(line, s, len);
        line[len] = '\0';
        ui_line(0, y + used, line, 0);
        used++;
        s += len;
    }
    return used;
}

uint8_t ui_input(uint8_t x, uint8_t y, char *buf, uint8_t max, uint8_t flags)
{
    char clip[MAX_W + 1];
    const char *p;
    uint8_t c, n;

    for (;;) {
        gotoxy(x, y);
        cputs(buf);
        revers(1);
        cputc(' ');
        revers(0);
        n = x + strlen(buf) + 1;
        while (n < ui_w - 1) {
            cputc(' ');
            n++;
        }
        c = cgetc();
        if (c == CH_ENTER)
            return 1;
        if (c == CH_ESC)
            return 0;
        if ((flags & UI_PASTE) && c == CH_PASTE) {
            /* Typed in as if by hand, so the same case and length rules
               apply. */
            clip_read(clip, sizeof(clip));
            for (p = clip; *p; p++) {
                c = *p;
                if ((flags & UI_UPPER) && c >= 'a' && c <= 'z')
                    c -= 32;
                ui_edit_key(buf, max, c);
            }
            continue;
        }
        if ((flags & UI_UPPER) && c >= 'a' && c <= 'z')
            c -= 32;
        ui_edit_key(buf, max, c);
    }
}
