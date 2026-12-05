#ifndef PARCEL_LOGO_H
#define PARCEL_LOGO_H

#include <stdint.h>

/* A carrier logo in the top-left corner of the detail header (rows 0-1).
   Logos are drawn from 32x16 pixel art in logos/; see README. */

/* Show slug's logo and colour rows 0-1 in its background colour. Returns
   the number of columns the logo covers (0: no logo for this slug, or none
   on this platform; the header is then drawn as plain reverse-video bars).
   Calling it again while shown is harmless. */
uint8_t logo_show(const char *slug);

/* Remove the logo and the header colours, and undo logo_spacing().
   Harmless when none is shown. */
void logo_hide(void);

/* Detail screen spacing. Rows 0-1 are the header, rows 2..sep-1 the status
   and details, row sep the divider, the events follow from row sep+1 (two
   rows each) and the help stays on the last row. Where the platform can
   space these with blank scanlines (Atari: its own display list) it does
   so and returns how many events fit; 0 means it cannot, and the caller
   uses blank text rows instead. */
uint8_t logo_spacing(uint8_t sep);

#endif
