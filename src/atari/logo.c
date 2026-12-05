/* Carrier logo in the top-left corner of the detail header.

   The logo is 32x16 pixels (one colour clock by one scanline each) over
   text rows 0-1, columns 0-7. Its pixels come from three layers: GRAPHICS 0
   characters redefined in a RAM character set (foreground), up to four
   players, and up to four missiles. The two header rows also get their own
   background colour from a display list interrupt (logo_dli.s). */

#include <stdint.h>
#include <string.h>
#include <atari.h>

#include "../logo.h"
#include "../ui.h"
#include "logo_data.h"

extern void logo_dli(void);
extern uint8_t logo_bg, logo_fg;

/* Player/missile memory, the RAM character set and the detail screen's
   display list, found inside this one buffer: the PM area needs 2K
   alignment (single line), the character set 1K, the display list must
   not cross a 1K boundary, and the cc65 runtime guarantees none of it.
   base+0x000-0x2FF may lie before the buffer; base+0x300-0x7FF is PM
   memory, base+0x800-0xBFF the character set, base+0xC00-0xCFF the
   display list. */
static uint8_t pmbuf[0x1200];

static uint8_t *base;           /* 2K aligned; 0 until first use */
static uint8_t shown;

/* First internal screen code of the logo cells (ATASCII $00-$0F). */
#define LOGO_CODE 0x40
/* Text row 0 starts at this scanline (counting from the PM area's top). */
#define TOP_LINE 32
/* Colour clock of the left edge of text column 0. */
#define LEFT_CLOCK 48

static uint8_t *chars;          /* RAM character set */
static uint8_t *spaced_dl;      /* detail screen display list */
static uint8_t *os_dl;          /* the OS's, while spaced_dl is in use */

static void setup_memory(void)
{
    uint16_t a;

    if (base)
        return;
    a = ((uint16_t)pmbuf - 0x300 + 0x7FF) & 0xF800;
    base = (uint8_t *)a;
    chars = base + 0x800;
    spaced_dl = base + 0xC00;
    /* The whole set stays in RAM for the rest of the run: it matches the
       ROM set except for the logo cells. */
    memcpy(chars, (const void *)0xE000, 1024);
}

static uint8_t hpos(uint8_t p)
{
    return p == LOGO_UNUSED ? 0 : (uint8_t)(LEFT_CLOCK + p);
}

uint8_t logo_show(const char *slug)
{
    const LogoArt *art;
    uint8_t *dl, *pm, *scr;
    uint8_t i, n;

    for (i = 0; i < logo_nslugs; i++)
        if (!strcmp(logo_slugs[i].slug, slug))
            break;
    if (i == logo_nslugs) {
        logo_hide();
        return 0;
    }
    art = &logo_art[logo_slugs[i].art];

    /* Only touch the OS's GRAPHICS 0 display list: 3 blank lines, the LMS
       line for row 0, then the plain text rows. */
    dl = (uint8_t *)OS.sdlst;
    if ((dl[2] & 0x7F) != 0x70 || dl[3] != 0x42 || (dl[6] & 0x7F) != 0x02) {
        logo_hide();
        return 0;
    }

    setup_memory();

    /* Characters. */
    if (art->glyphs)
        memcpy(chars + LOGO_CODE * 8, art->glyphs, 128);
    else
        memset(chars + LOGO_CODE * 8, 0, 128);
    OS.chbas = (uint8_t)((uint16_t)chars >> 8);

    scr = OS.savmsc;
    for (i = 0; i < LOGO_COLS; i++) {
        scr[i] = LOGO_CODE + i;
        scr[ui_w + i] = LOGO_CODE + LOGO_COLS + i;
    }

    /* Players and missiles. */
    memset(base + 0x300, 0, 0x500);
    pm = base + 0x300;
    memcpy(pm + TOP_LINE, art->missile, LOGO_H);
    for (n = 0; n < 4; n++) {
        pm = base + 0x400 + n * 0x100;
        memcpy(pm + TOP_LINE, art->player[n], LOGO_H);
    }
    OS.pcolr0 = art->pcolor[0];
    OS.pcolr1 = art->pcolor[1];
    OS.pcolr2 = art->pcolor[2];
    OS.pcolr3 = art->pcolor[3];
    GTIA_WRITE.hposp0 = hpos(art->phpos[0]);
    GTIA_WRITE.hposp1 = hpos(art->phpos[1]);
    GTIA_WRITE.hposp2 = hpos(art->phpos[2]);
    GTIA_WRITE.hposp3 = hpos(art->phpos[3]);
    GTIA_WRITE.hposm0 = hpos(art->mhpos[0]);
    GTIA_WRITE.hposm1 = hpos(art->mhpos[1]);
    GTIA_WRITE.hposm2 = hpos(art->mhpos[2]);
    GTIA_WRITE.hposm3 = hpos(art->mhpos[3]);
    GTIA_WRITE.sizep0 = 0;
    GTIA_WRITE.sizep1 = 0;
    GTIA_WRITE.sizep2 = 0;
    GTIA_WRITE.sizep3 = 0;
    GTIA_WRITE.sizem = 0;
    OS.gprior = 1;
    ANTIC.pmbase = (uint8_t)((uint16_t)base >> 8);
    GTIA_WRITE.gractl = 3;
    OS.sdmctl = 0x3E;

    /* Header colours: a DLI on the last blank line and on text row 1. */
    logo_bg = art->bg;
    logo_fg = art->fg;
    OS.vdslst = logo_dli;
    dl[2] |= 0x80;
    dl[6] |= 0x80;
    ANTIC.nmien = 0xC0;

    shown = 1;
    return LOGO_COLS;
}

/* Point the OS shadow at dl just after a vertical blank, so the VBI never
   copies half an address to ANTIC. */
static void set_dlist(uint8_t *dl)
{
    uint8_t t = OS.rtclok[2];

    while (OS.rtclok[2] == t)
        ;
    OS.sdlst = dl;
}

/* Text rows, 2 blank scanlines and LMS in ANTIC's encoding. */
#define SP_TEXT 0x02
#define SP_BLANK2 0x10
#define SP_LMS 0x40
#define SP_JVB 0x41

uint8_t logo_spacing(uint8_t sep)
{
    uint8_t *cur = (uint8_t *)OS.sdlst, *d;
    uint8_t *help;
    uint8_t info, epp, i;

    setup_memory();
    if (cur != spaced_dl) {
        /* The OS's GRAPHICS 0 list (logo_show() checks the same). */
        if ((cur[2] & 0x7F) != 0x70 || cur[3] != 0x42
            || (cur[6] & 0x7F) != 0x02)
            return 0;
        os_dl = cur;
    }

    /* 192 scanlines: rows 0-1, the info rows, the divider, the events and
       the help are 8 each; 2 above the info, 2 either side of the divider
       and 2 between events. 8*(4+info) + 6 + 18*epp - 2 <= 192. */
    info = sep - 2;
    epp = (156 - 8 * info) / 18;
    if (epp > (ui_h - 2 - sep) / 2)
        epp = (ui_h - 2 - sep) / 2;
    if (!epp)
        epp = 1;

    /* Blank lines, row 0 (with the screen address) and row 1, kept with
       their DLI bits so the logo colours carry over. */
    memcpy(spaced_dl, os_dl, 7);
    if (cur == spaced_dl) {
        spaced_dl[2] = cur[2];
        spaced_dl[6] = cur[6];
    }
    d = spaced_dl + 7;
    *d++ = SP_BLANK2;
    for (i = 0; i < info; i++)
        *d++ = SP_TEXT;
    *d++ = SP_BLANK2;
    *d++ = SP_TEXT;
    *d++ = SP_BLANK2;
    for (i = 0; i < epp; i++) {
        if (i)
            *d++ = SP_BLANK2;
        *d++ = SP_TEXT;
        *d++ = SP_TEXT;
    }
    /* Skip the unused rows: the help row is the screen's last. */
    help = OS.savmsc + (uint16_t)(ui_h - 1) * ui_w;
    *d++ = SP_LMS | SP_TEXT;
    *d++ = (uint8_t)(uint16_t)help;
    *d++ = (uint8_t)((uint16_t)help >> 8);
    *d++ = SP_JVB;
    *d++ = (uint8_t)(uint16_t)spaced_dl;
    *d = (uint8_t)((uint16_t)spaced_dl >> 8);

    if (cur != spaced_dl)
        set_dlist(spaced_dl);
    return epp;
}

void logo_hide(void)
{
    uint8_t *dl;

    if (os_dl) {
        /* Back to the OS's list, without the DLI bits logo_show() may
           have set on it before logo_spacing() copied it. */
        os_dl[2] &= 0x7F;
        os_dl[6] &= 0x7F;
        set_dlist(os_dl);
        os_dl = 0;
    }
    if (!shown)
        return;
    shown = 0;
    /* The logo cells are ordinary ATASCII graphics characters elsewhere
       (the home screen's box). */
    memcpy(chars + LOGO_CODE * 8, (const void *)(0xE000 + LOGO_CODE * 8), 128);
    ANTIC.nmien = 0x40;
    dl = (uint8_t *)OS.sdlst;
    dl[2] &= 0x7F;
    dl[6] &= 0x7F;
    OS.sdmctl = 0x22;
    GTIA_WRITE.gractl = 0;
    GTIA_WRITE.hposp0 = 0;
    GTIA_WRITE.hposp1 = 0;
    GTIA_WRITE.hposp2 = 0;
    GTIA_WRITE.hposp3 = 0;
    GTIA_WRITE.hposm0 = 0;
    GTIA_WRITE.hposm1 = 0;
    GTIA_WRITE.hposm2 = 0;
    GTIA_WRITE.hposm3 = 0;
    GTIA_WRITE.grafp0 = 0;
    GTIA_WRITE.grafp1 = 0;
    GTIA_WRITE.grafp2 = 0;
    GTIA_WRITE.grafp3 = 0;
    GTIA_WRITE.grafm = 0;
}
