#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <conio.h>

#include "ui.h"
#include "fnhtml.h"
#include "carriers.h"
#include "track.h"
#include "store.h"
#include "logo.h"
#include "box.h"
#include "version.h"

/* ~3.5 KB: kept out of the stack. */
static Track trk;
static uint8_t last_carrier;
static char line[84];

static void body_screen(const char *right, const char *help)
{
    logo_hide();
    ui_title(right);
    ui_clear_rows(1, ui_h - 1);
    ui_help(help);
}

/* One-line prompt; flags as for ui_input(). Returns 1 on RETURN, 0 on
   ESC. */
static uint8_t prompt_text(const char *caption, char *buf, uint8_t max,
                           uint8_t flags)
{
    body_screen(0, flags & UI_PASTE ? "RET=OK CTRL+V=Paste ESC=Cancel"
                                    : "RET=OK ESC=Cancel");
    ui_line(0, 2, caption, 0);
    return ui_input(0, 4, buf, max, flags);
}

static void notice(const char *msg)
{
    ui_line(0, ui_h - 3, msg, 0);
    ui_help("Press any key");
    cgetc();
}

static void lower(char *s)
{
    for (; *s; s++)
        if (*s >= 'A' && *s <= 'Z')
            *s += 32;
}

/* A menu row: the arrow (or a blank) in column 0, then the text. */
static void menu_row(uint8_t y, const char *text, uint8_t selected)
{
    line[0] = selected ? UI_ARROW : ' ';
    strncpy(line + 1, text, sizeof(line) - 2);
    line[sizeof(line) - 1] = '\0';
    ui_line(0, y, line, 0);
}

static void carrier_row(uint8_t k, uint8_t top, uint8_t n, uint8_t sel)
{
    menu_row(2 + k - top,
             k < n - 1 ? carrier_display(k) : "Other (type slug)...",
             k == sel);
}

/* Carrier list plus a final free-form entry. Returns 1 with slug filled.
   Moving the selection redraws only the two rows involved, unless the
   list scrolls. */
static uint8_t pick_carrier(char *slug)
{
    uint8_t n = carrier_count() + 1;
    uint8_t rows = ui_h - 3;
    uint8_t sel = last_carrier, top = 0, old = 0, otop = 0;
    uint8_t redraw = 1;
    uint8_t i, k;

    if (sel >= n)
        sel = 0;
    for (;;) {
        if (sel < top)
            top = sel;
        if (sel >= top + rows)
            top = sel - rows + 1;
        if (redraw) {
            body_screen(0, "RET=Pick ESC=Cancel");
            ui_line(0, 1, "Select carrier", 0);
        }
        if (redraw || top != otop) {
            for (i = 0; i < rows && top + i < n; i++)
                carrier_row(top + i, top, n, sel);
            redraw = 0;
        } else if (sel != old) {
            carrier_row(old, top, n, sel);
            carrier_row(sel, top, n, sel);
        }
        old = sel;
        otop = top;
        k = ui_key();
        if (k == K_UP && sel > 0)
            sel--;
        else if (k == K_DOWN && sel + 1 < n)
            sel++;
        else if (k == K_ESC)
            return 0;
        else if (k == K_ENTER) {
            if (sel < n - 1) {
                strcpy(slug, carrier_slug(sel));
                last_carrier = sel;
                return 1;
            }
            slug[0] = '\0';
            if (prompt_text("Courier slug (e.g. dpd-uk):", slug, 23, 0)
                && slug[0]) {
                lower(slug);
                last_carrier = sel;
                return 1;
            }
            redraw = 1;
        }
    }
}

/* Index of the saved entry, or NOT_SAVED. */
#define NOT_SAVED 0xFF
static uint8_t saved_index(const char *slug, const char *number)
{
    uint8_t i;

    for (i = 0; i < store_count; i++)
        if (!strcmp(store[i].slug, slug) && !strcmp(store[i].number, number))
            return i;
    return NOT_SAVED;
}

/* left at column x and right flush right on row y, right cut to fit,
   optionally in reverse video. */
static void line_lr(uint8_t x, uint8_t y, uint8_t rev, const char *left,
                    const char *right)
{
    uint8_t w = ui_w - 1 - x, ll = strlen(left), rl = strlen(right);

    if (ll > w)
        ll = w;
    if (rl > w - ll - 1)
        rl = ll + 1 < w ? w - ll - 1 : 0;
    memset(line, ' ', w);
    memcpy(line, left, ll);
    memcpy(line + w - rl, right, rl);
    line[w] = '\0';
    ui_line(x, y, line, rev);
}

/* A status line: corner, then the text. */
static void status_row(uint8_t y, const char *status)
{
    line[0] = UI_CORNER;
    strcpy(line + 1, status);
    ui_line(0, y, line, 0);
}

/* The two header rows: logo (if any), carrier and service, then the
   number and the saved label. */
static void draw_bars(const char *slug, const char *courier,
                      const char *service, const char *number)
{
    uint8_t saved = saved_index(slug, number), lw;
    char nbuf[24];
    const char *label = saved != NOT_SAVED ? store[saved].label : "";

    lw = logo_show(slug);

    /* Carrier left (23 max), service right (15 max). */
    strncpy(nbuf, courier, 23);
    nbuf[23] = '\0';
    if (lw) {
        /* Beside the logo: plain text after a blank column. */
        gotoxy(lw, 0);
        cputc(' ');
        gotoxy(lw, 1);
        cputc(' ');
        line_lr(lw + 1, 0, 0, nbuf, service);
        line_lr(lw + 1, 1, 0, number, label);
    } else {
        ui_bar(nbuf, service);
        line_lr(0, 1, 1, number, label);
    }
}

/* Carrier and number bars, the status, and any other details. Returns
   the first row below them. */
static uint8_t draw_header(const char *slug)
{
    uint8_t row, i;

    draw_bars(slug, trk.courier, trk.service, trk.number);
    row = 2;
    if (trk.state[0])
        status_row(row++, trk.state);
    for (i = 0; i < trk.ninfo; i++) {
        strcpy(line, trk.info_label[i]);
        strcat(line, ": ");
        strcat(line, trk.info_value[i]);
        ui_line(0, row++, line, 0);
    }
    return row;
}

/* Event k at row y: place, then the time flush right (the place is cut
   to leave a blank before it), status below. */
static void draw_event(uint8_t k, uint8_t y)
{
    uint8_t tl, pl, w = ui_w - 1;
    Event *e = &trk.ev[k];

    tl = strlen(e->when);
    pl = strlen(e->place);
    if (pl > w - 1 - tl)
        pl = w - 1 - tl;
    memset(line, ' ', w);
    memcpy(line, e->place, pl);
    memcpy(line + w - tl, e->when, tl);
    line[w] = '\0';
    ui_line(0, y, line, 0);
    status_row(y + 1, e->status);
}

/* Detail layout, set by detail_layout(): divider row, first event row,
   events per page. */
static uint8_t d_row, d_evrow, d_epp;

static void draw_events(uint8_t top)
{
    uint8_t i, y, k;

    for (i = 0; i < d_epp; i++) {
        y = d_evrow + i * 2;
        k = top + i;
        if (k < trk.nevents)
            draw_event(k, y);
        else {
            ui_line(0, y, "", 0);
            ui_line(0, y + 1, "", 0);
        }
    }
}

/* Header, cleared body and help; then the divider and event rows are
   placed: spaced with blank scanlines where the platform can, otherwise
   with a blank text row before and after the divider. */
static void detail_layout(const char *slug, const char *help)
{
    uint8_t row = draw_header(slug);

    ui_clear_rows(row, ui_h - 1);
    ui_help(help);
    d_epp = logo_spacing(row);
    if (d_epp)
        d_evrow = row + 1;
    else {
        row++;
        d_evrow = row + 2;
        d_epp = (ui_h - 3 - row) / 2;
    }
    d_row = row;
}

/* The divider, carrying "first-last/total" for the page from top and the
   zone the times are shown in, when there are events. */
static void draw_divider(uint8_t top)
{
    uint8_t last, i;
    char nbuf[24];

    memset(line, UI_HLINE, ui_w - 1);
    line[ui_w - 1] = '\0';
    if (trk.nevents) {
        last = top + d_epp;
        if (last > trk.nevents)
            last = trk.nevents;
        utoa(top + 1, nbuf, 10);
        strcat(nbuf, "-");
        utoa(last, nbuf + strlen(nbuf), 10);
        strcat(nbuf, "/");
        utoa(trk.nevents, nbuf + strlen(nbuf), 10);
        memcpy(line + 2, nbuf, strlen(nbuf));
        if (trk.tz[0]) {
            i = strlen(trk.tz);
            memcpy(line + ui_w - 3 - i, trk.tz, i);
        }
    }
    ui_line(0, d_row, line, 0);
}

/* Right-aligned on the help row, after ui_help(). */
static void help_right(const char *s)
{
    gotoxy(ui_w - 1 - strlen(s), ui_h - 1);
    revers(1);
    cputs(s);
    revers(0);
}

#define FETCHING "Fetching events..."

/* Set by show_track() for progress(). */
static const char *fetch_slug;
/* progress() has drawn the detail layout. */
static uint8_t laid_out;

/* Draws the first page as events arrive, with the counts in the divider;
   ESC stops the fetch. */
static uint8_t progress(uint8_t n)
{
    /* The header is known once the first event is in: lay out now. */
    if (n == 1) {
        detail_layout(fetch_slug, "ESC=Back");
        help_right(FETCHING);
        laid_out = 1;
    }
    if (n) {
        if (n <= d_epp)
            draw_event(n - 1, d_evrow + (n - 1) * 2);
        draw_divider(0);
    }
    return kbhit() && ui_key() == K_ESC;
}

static void save_current(const char *slug, const char *number)
{
    char label[21];

    label[0] = '\0';
    if (!prompt_text("Label (optional):", label, 20, 0))
        return;
    store_add(slug, number, label);
    if (!store_save())
        notice("Could not write to FujiNet.");
}

static void show_track(const char *slug, const char *number)
{
    uint8_t res, k, top, saved, redraw;
    const char *help;

    for (;;) {
        /* The header from what is known before the fetch; the notice sits
           where the status goes and the layout replaces it. */
        draw_bars(slug, carrier_name(slug), "", number);
        ui_clear_rows(2, ui_h - 1);
        status_row(2, "Checking packageradar.com...");
        ui_help("ESC=Back");
        help_right(FETCHING);
        logo_spacing(3);
        fetch_slug = slug;
        laid_out = 0;
        res = track_fetch(slug, number, &trk, progress);
        if (res == TRACK_ABORTED)
            return;

        if (res != TRACK_OK) {
            /* progress() may have put the header up. */
            logo_hide();
            ui_title(0);
            ui_clear_rows(1, ui_h - 1);
            if (res == TRACK_NOT_FOUND)
                ui_line(0, 2, "Not found. Check the number and carrier.", 0);
            else {
                ui_error(2, 0);
                /* A wrong carrier lands here too: the site answers it with a
                   relative redirect that current firmware cannot follow. */
                ui_line(0, 5, "Check the number and carrier,", 0);
                ui_line(0, 6, "then try again.", 0);
            }
            ui_help("Press any key");
            cgetc();
            return;
        }

        top = 0;
        /* progress() has drawn the layout if any event came in. */
        redraw = !laid_out;
        for (;;) {
            saved = saved_index(slug, trk.number);
            help = saved != NOT_SAVED ? "ESC=Back R=Refresh"
                                      : "ESC=Back R=Refresh S=Save";
            if (redraw) {
                detail_layout(slug, help);
                if (trk.nevents == 0) {
                    draw_divider(0);
                    ui_line(0, d_evrow, "No tracking events yet.", 0);
                }
                redraw = 0;
            } else if (laid_out) {
                /* Replaces the fetching notice. */
                ui_help(help);
                laid_out = 0;
            }
            if (trk.nevents) {
                draw_divider(top);
                draw_events(top);
            }

            k = ui_key();
            if (k == K_ESC)
                return;
            if (k == 'R')
                break;
            if (k == 'S' && saved == NOT_SAVED) {
                save_current(slug, trk.number);
                redraw = 1;
            } else if (k == K_DOWN && top + 1 < trk.nevents
                       && top + d_epp < trk.nevents) {
                top++;
            } else if (k == K_UP && top > 0) {
                top--;
            } else if (k == K_RIGHT && top + d_epp < trk.nevents) {
                top += d_epp;
                if (top + d_epp > trk.nevents)
                    top = trk.nevents - d_epp;
            } else if (k == K_LEFT && top > 0) {
                top = top > d_epp ? top - d_epp : 0;
            }
        }
    }
}

/* Home screen rows: the box, the name, the divider, then the list. */
#define HOME_NAME  (BOX_H + 1)
#define HOME_DIV   (HOME_NAME + 3)
#define HOME_LIST  (HOME_DIV + 2)

static void home_row(uint8_t i, uint8_t sel)
{
    uint8_t w = ui_w - 2, nl, cl;
    const char *left, *cn;
    char *p = line + 1;

    left = store[i].label[0] ? store[i].label : store[i].number;
    cn = carrier_name(store[i].slug);
    cl = strlen(cn);
    if (cl > w / 2)
        cl = w / 2;
    nl = strlen(left);
    if (nl > w - 1 - cl)
        nl = w - 1 - cl;
    line[0] = i == sel ? UI_ARROW : ' ';
    memset(p, ' ', w);
    memcpy(p, left, nl);
    memcpy(p + w - cl, cn, cl);
    p[w] = '\0';
    ui_line(0, HOME_LIST + i, line, 0);
}

/* s centred on row y. */
static void centre_row(uint8_t y, const char *s)
{
    uint8_t l = strlen(s);

    ui_line(0, y, "", 0);
    ui_line(l < ui_w - 1 ? (ui_w - 1 - l) / 2 : 0, y, s, 0);
}

static void draw_home(uint8_t sel)
{
    uint8_t i;

    logo_hide();
    ui_clear_rows(0, ui_h - 1);
    ui_help("RET=Track A=Add D=Del T=Quick Track");
    box_draw((ui_w - 1 - BOX_W) / 2 + 1, 0);
    /* Flush right up to ui_w - 2, the last column the other screens
       draw (and so clear). */
    cputsxy(ui_w - sizeof(PARCEL_VERSION), 0, PARCEL_VERSION);
    centre_row(HOME_NAME, "PARCEL TRACKER");
    memset(line, UI_HLINE, ui_w - 1);
    line[ui_w - 1] = '\0';
    memcpy(line + (ui_w - 1 - 16) / 2, " Saved Packages ", 16);
    ui_line(0, HOME_DIV, line, 0);
    if (!store_count) {
        ui_line(0, HOME_LIST, "No packages yet. Press A to add one.", 0);
        return;
    }
    for (i = 0; i < store_count; i++)
        home_row(i, sel);
}

static void add_flow(uint8_t save)
{
    char number[32], slug[24], label[21];

    number[0] = '\0';
    if (!prompt_text("Tracking number:", number, 30,
                     UI_UPPER | UI_PASTE) || !number[0])
        return;
    if (!pick_carrier(slug))
        return;
    if (save) {
        label[0] = '\0';
        if (!prompt_text("Label (optional):", label, 20, 0))
            label[0] = '\0';
        store_add(slug, number, label);
        if (!store_save())
            notice("Could not write to FujiNet.");
    }
    show_track(slug, number);
}

static uint8_t confirm_delete(void)
{
    uint8_t c;

    ui_line(0, ui_h - 3, "Delete this package? Y/N", 0);
    c = cgetc();
    return c == 'y' || c == 'Y';
}

void main(void)
{
    uint8_t sel = 0, old = 0, redraw, k;
    char slug[24], number[32];

    ui_init();
    clrscr();
#ifdef LOGO_DEMO
    /* Every carrier's detail screen with fake data, no network: ESC moves
       to the next. */
    for (;;)
        for (sel = 0; sel < carrier_count(); sel++)
            show_track(carrier_slug(sel), "1Z999AA10123456784");
#endif
    store_load();

    redraw = 1;
    for (;;) {
        if (sel >= store_count)
            sel = store_count ? store_count - 1 : 0;
        if (redraw) {
            draw_home(sel);
            redraw = 0;
        } else if (sel != old) {
            /* Only the rows that changed. */
            home_row(old, sel);
            home_row(sel, sel);
        }
        old = sel;
        k = ui_key();
        if (k == K_UP && sel > 0)
            sel--;
        else if (k == K_DOWN && sel + 1 < store_count)
            sel++;
        else if (k == K_ENTER && store_count) {
            strcpy(slug, store[sel].slug);
            strcpy(number, store[sel].number);
            show_track(slug, number);
            redraw = 1;
        } else if (k == 'A') {
            add_flow(1);
            redraw = 1;
        } else if (k == 'T') {
            add_flow(0);
            redraw = 1;
        } else if (k == 'D' && store_count) {
            if (confirm_delete()) {
                store_delete(sel);
                if (!store_save())
                    notice("Could not write to FujiNet.");
            }
            redraw = 1;
        }
    }
}
