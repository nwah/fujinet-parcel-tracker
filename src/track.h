#ifndef TRACK_H
#define TRACK_H

#include <stdint.h>

#define MAX_EVENTS 32

typedef struct {
    char when[13];      /* "Dec 04 22:00" */
    char status[40];
    char place[40];
} Event;

typedef struct {
    char number[32];
    char courier[24];      /* from .by-courier a, else the carrier table name */
    char service[16];      /* .extra "Service", cut to 15; empty if none */
    char state[40];        /* latest status, e.g. "Package delivered"; empty if none */
    char info_label[4][20];
    char info_value[4][40];
    uint8_t ninfo;
    char tz[10];           /* "UTC-5"; empty if FujiNet had no clock */
    uint8_t nevents;
    Event ev[MAX_EVENTS];
} Track;

enum { TRACK_OK = 0, TRACK_NOT_FOUND, TRACK_NET_ERR, TRACK_ABORTED };

/* Fetch and parse a tracking page. The number is normalised (blanks
   stripped, upper-cased). progress() is called with 0 once the page is
   loaded, then after each event; by its call for event 1 everything but
   the later events is filled in. If it returns nonzero the fetch stops
   with TRACK_ABORTED. */
uint8_t track_fetch(const char *slug, const char *number, Track *t,
                    uint8_t (*progress)(uint8_t events_so_far));

#endif
