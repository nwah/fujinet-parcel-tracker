/* The home-screen box in ATASCII graphics characters. Written straight to
   screen memory: cputc() takes $0D, the top-bar glyph, as a carriage
   return. */

#include <stdint.h>
#include <string.h>
#include <atari.h>

#include "../box.h"

/* One letter per cell, decoded through box_codes below:
   / diagonal       _ bottom bar     ^ top bar
   [ left bar       ] right bar      # tape (inverse blank)
   T t lower-right triangle, plain and inverse (the tape over the top)
   a b c / d e f    the label: lower and upper halves of a block */
static const char box_art[BOX_H][BOX_W + 1] = {
    "  _________ ",
    " /   Tt   /[",
    "/   Tt   / [",
    "[^^^#^^^]  [",
    "[abc#   ]  [",
    "[def    ] / ",
    "[       ]/  ",
    "^^^^^^^^^   "
};

static const char box_keys[] = "/_^[]Tt#abcdef";
/* Screen codes: ATASCII $00-$1F + $40, bit 7 = inverse. */
static const uint8_t box_codes[] = {
    0x46, 0x4E, 0x4D, 0x56, 0x42, 0x48, 0xC8, 0x80,
    0x49, 0x55, 0x4F, 0x4B, 0xD5, 0x4C
};

void box_draw(uint8_t x, uint8_t y)
{
    uint8_t r, c;
    const char *k;
    uint8_t *row;

    for (r = 0; r < BOX_H; r++) {
        row = OS.savmsc + (y + r) * 40 + x;
        for (c = 0; c < BOX_W; c++) {
            k = strchr(box_keys, box_art[r][c]);
            row[c] = k ? box_codes[k - box_keys] : 0;
        }
    }
}
