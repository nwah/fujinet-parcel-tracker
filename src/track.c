#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <fujinet-network.h>
#include <fujinet-clock.h>

#include "fnhtml.h"
#include "carriers.h"
#include "track.h"
#include "status.h"

#define NERR_NOT_FOUND 170

#define SEL_STATUS "ul.checkpoints > li:nth-child("

static char url[200];
static char tmp[192];
static char sel[72];

static const char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";

static void copy_trunc(char *dst, uint8_t size, const char *src)
{
    strncpy(dst, src, size - 1);
    dst[size - 1] = '\0';
}

static uint8_t isdig(char c)
{
    return c >= '0' && c <= '9';
}

/* FujiNet's UTC offset in minutes, read once per fetch. */
static int16_t local_off;
static uint8_t have_off;

static uint8_t d2(const char *s)
{
    return (s[0] - '0') * 10 + (s[1] - '0');
}

static uint8_t mdays(uint8_t m, uint16_t y)
{
    if (m == 2)
        return (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0)) ? 29 : 28;
    return (m == 4 || m == 6 || m == 9 || m == 11) ? 30 : 31;
}

/* "+HHMM" or "+HH:MM" -> minutes; returns 0 if s is not an offset. */
static uint8_t parse_off(const char *s, int16_t *off)
{
    uint8_t mm;

    if ((s[0] != '+' && s[0] != '-') || !isdig(s[1]) || !isdig(s[2]))
        return 0;
    mm = s[3] == ':' ? 4 : 3;
    if (!isdig(s[mm]) || !isdig(s[mm + 1]))
        return 0;
    *off = d2(s + 1) * 60 + d2(s + mm);
    if (s[0] == '-')
        *off = -*off;
    return 1;
}

/* Ask FujiNet for local time as "YYYY-MM-DDTHH:MM:SS+HHMM" and keep the
   offset. FujiNet's timezone is set in its web UI (default UTC). */
static void read_local_off(Track *t)
{
    int16_t o;
    uint8_t n;

    have_off = 0;
    memset(tmp, 0, 32);
    if (clock_get_time((uint8_t *)tmp, TZ_ISO_STRING) != FN_ERR_OK
        || strlen(tmp) < 24 || !parse_off(tmp + 19, &o))
        return;
    local_off = o;
    have_off = 1;
    /* "UTC", "UTC-5", "UTC+5:30" */
    strcpy(t->tz, "UTC");
    if (o) {
        t->tz[3] = o < 0 ? '-' : '+';
        if (o < 0)
            o = -o;
        utoa(o / 60, t->tz + 4, 10);
        o %= 60;
        if (o) {
            n = strlen(t->tz);
            t->tz[n] = ':';
            t->tz[n + 1] = '0' + o / 10;
            t->tz[n + 2] = '0' + o % 10;
            t->tz[n + 3] = '\0';
        }
    }
}

/* "YYYY-MM-DDTHH:MM[:SS]+HH:MM" -> "Mon DD HH:MM" in FujiNet's timezone;
   without an offset the site's own time is kept; anything else is copied. */
static void fmt_when(char *dst, const char *s)
{
    uint8_t m, d, n;
    uint16_t y;
    int16_t mins, site;

    if (strlen(s) >= 16 && isdig(s[0]) && isdig(s[1]) && isdig(s[2])
        && isdig(s[3]) && s[4] == '-' && isdig(s[5]) && isdig(s[6])
        && s[7] == '-' && isdig(s[8]) && isdig(s[9]) && s[10] == 'T'
        && isdig(s[11]) && isdig(s[12]) && s[13] == ':' && isdig(s[14])
        && isdig(s[15])) {
        y = d2(s) * 100 + d2(s + 2);
        m = d2(s + 5);
        d = d2(s + 8);
        mins = d2(s + 11) * 60 + d2(s + 14);
        n = s[16] == ':' ? 19 : 16;
        if (have_off && strlen(s) > n && parse_off(s + n, &site)) {
            mins += local_off - site;
            if (mins < 0) {
                mins += 1440;
                if (--d == 0) {
                    if (--m == 0) {
                        m = 12;
                        y--;
                    }
                    d = mdays(m, y);
                }
            } else if (mins >= 1440) {
                mins -= 1440;
                if (++d > mdays(m, y)) {
                    d = 1;
                    if (++m > 12) {
                        m = 1;
                        y++;
                    }
                }
            }
        }
        if (m >= 1 && m <= 12) {
            memcpy(dst, months + (m - 1) * 3, 3);
            dst[3] = ' ';
            dst[4] = '0' + d / 10;
            dst[5] = '0' + d % 10;
            dst[6] = ' ';
            dst[7] = '0' + mins / 600;
            dst[8] = '0' + mins / 60 % 10;
            dst[9] = ':';
            dst[10] = '0' + mins % 60 / 10;
            dst[11] = '0' + mins % 10;
            dst[12] = '\0';
            return;
        }
    }
    copy_trunc(dst, 13, s);
}

static void make_sel(const char *suffix, uint8_t i)
{
    strcpy(sel, SEL_STATUS);
    utoa(i, sel + strlen(sel), 10);
    strcat(sel, ") ");
    strcat(sel, suffix);
}

#ifdef LOGO_DEMO
/* Fake data for testing the logos without a network. */
static const char *const demo_place[4] = {
    "Louisville, KY", "Columbus, OH", "Pittsburgh, PA", "Newark, NJ"
};
static const char *const demo_status[4] = {
    "Departed facility", "Arrived at facility", "Picked up", "Label created"
};

uint8_t track_fetch(const char *slug, const char *number, Track *t,
                    uint8_t (*progress)(uint8_t))
{
    uint8_t i, n;
    char c;

    memset(t, 0, sizeof(Track));
    n = 0;
    for (i = 0; number[i] && n < sizeof(t->number) - 1; i++) {
        c = number[i];
        if (c == ' ')
            continue;
        if (c >= 'a' && c <= 'z')
            c -= 32;
        t->number[n++] = c;
    }
    t->number[n] = '\0';
    copy_trunc(t->courier, sizeof(t->courier), carrier_name(slug));
    strcpy(t->service, "Ground");
    strcpy(t->tz, "UTC");
    if (progress && progress(0))
        return TRACK_ABORTED;
    for (i = 0; i < 4; i++) {
        strcpy(t->ev[i].when, "Dec 0");
        t->ev[i].when[5] = '5' - i;
        strcpy(t->ev[i].when + 6, " 10:15");
        copy_trunc(t->ev[i].place, sizeof(t->ev[i].place), demo_place[i]);
        copy_trunc(t->ev[i].status, sizeof(t->ev[i].status), demo_status[i]);
        t->nevents = i + 1;
        if (!i)
            strcpy(t->state, "In transit");
        if (progress && progress(t->nevents))
            return TRACK_ABORTED;
    }
    return TRACK_OK;
}
#else
uint8_t track_fetch(const char *slug, const char *number, Track *t,
                    uint8_t (*progress)(uint8_t))
{
    uint8_t err, i, j, n, len;
    char c;
    const char *lbl;

    memset(t, 0, sizeof(Track));

    n = 0;
    for (i = 0; number[i] && n < sizeof(t->number) - 1; i++) {
        c = number[i];
        if (c == ' ')
            continue;
        if (c >= 'a' && c <= 'z')
            c -= 32;
        t->number[n++] = c;
    }
    t->number[n] = '\0';

    strcpy(url, "https://packageradar.com/courier/");
    strncat(url, slug, 40);
    strcat(url, "/tracking/");
    strncat(url, t->number, 40);

    err = fh_open(url);
    if (err != FN_ERR_OK) {
        fh_close();
        return fh_last_errcode() == NERR_NOT_FOUND ? TRACK_NOT_FOUND
                                                   : TRACK_NET_ERR;
    }

    if (!fh_query("h1 strong", tmp, sizeof(tmp))) {
        fh_close();
        return TRACK_NOT_FOUND;
    }

    if (fh_query(".by-courier a", tmp, sizeof(tmp)))
        copy_trunc(t->courier, sizeof(t->courier), tmp);
    else
        copy_trunc(t->courier, sizeof(t->courier), carrier_name(slug));

    for (i = 0; i < 4; i++) {
        if (!fh_query(".extra dt", tmp, sizeof(tmp)))
            break;
        copy_trunc(t->info_label[i], sizeof(t->info_label[0]), tmp);
        t->ninfo++;
    }
    for (i = 0; i < t->ninfo; i++) {
        if (!fh_query(".extra dd", tmp, sizeof(tmp)))
            break;
        copy_trunc(t->info_value[i], sizeof(t->info_value[0]), tmp);
    }
    /* Service goes in the title bar; dimensions and the two locations are
       dropped. */
    for (i = j = 0; i < t->ninfo; i++) {
        if (!strcmp(t->info_label[i], "Service")) {
            copy_trunc(t->service, sizeof(t->service), t->info_value[i]);
            continue;
        }
        if (!strncmp(t->info_label[i], "Dimension", 9)
            || !strcmp(t->info_label[i], "Sender location")
            || !strcmp(t->info_label[i], "Recipient location"))
            continue;
        if (i != j) {
            strcpy(t->info_label[j], t->info_label[i]);
            strcpy(t->info_value[j], t->info_value[i]);
        }
        j++;
    }
    t->ninfo = j;

    read_local_off(t);
    if (progress && progress(0)) {
        fh_close();
        return TRACK_ABORTED;
    }
    for (i = 0; i < MAX_EVENTS; i++) {
        Event *e = &t->ev[i];

        make_sel("time@datetime", i + 1);
        len = fh_query(sel, tmp, sizeof(tmp)) ? 1 : 0;
        fmt_when(e->when, tmp);
        make_sel("strong", i + 1);
        if (fh_query(sel, tmp, sizeof(tmp)))
            len = 1;
        copy_trunc(e->status, sizeof(e->status), tmp);
        make_sel("i@class", i + 1);
        if (fh_query(sel, tmp, sizeof(tmp)) && (lbl = status_label(tmp)) != 0)
            copy_trunc(e->status, sizeof(e->status), lbl);
        if (!len) {
            e->when[0] = e->status[0] = '\0';
            break;
        }
        make_sel("em", i + 1);
        fh_query(sel, tmp, sizeof(tmp));
        copy_trunc(e->place, sizeof(e->place), tmp);
        t->nevents = i + 1;
        if (!i)
            strcpy(t->state, e->status);
        if (progress && progress(t->nevents)) {
            fh_close();
            return TRACK_ABORTED;
        }
    }

    if (!t->nevents && fh_query("#tracking-waiting", tmp, sizeof(tmp)))
        strcpy(t->state, "Tracking started, check back later");

    fh_close();
    return TRACK_OK;
}
#endif /* LOGO_DEMO */
