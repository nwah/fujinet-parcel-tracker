/**
 * parcel - FujiNet HTML channel (CSS selector queries).
 *
 * One channel (N1) is open at a time. Query strings are CSS selectors,
 * optionally suffixed "@attr"; repeating the exact same selector returns the
 * next match, any different selector restarts at the first.
 */
#ifndef FNHTML_H
#define FNHTML_H

#include <stdint.h>

/* GET url (without "N1:"), parse as HTML. Returns FN_ERR_OK with the channel
   open, or an error with it closed. */
uint8_t fh_open(const char *url);

/* Firmware error code of the last failed fh_open() (0 if none). */
uint8_t fh_last_errcode(void);

/* Run a selector. Writes the text into buf with the line ending stripped,
   outer blanks trimmed and inner blank runs collapsed to one space,
   truncated to max-1. Returns its length (0 = no match). */
uint16_t fh_query(const char *selector, char *buf, uint16_t max);

/* Idempotent. */
void fh_close(void);

/* 256-byte scratch used by fh_query() as selector/drain buffer. Clobbered
   by every fh_query(); never keep data in it. */
extern char fh_scratch[256];

#endif
