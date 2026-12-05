/* The home-screen box on the Apple II: just its front face, drawn with
   MouseText on the enhanced //e and later, plain characters before that.

   Every line lies on a cell edge, as in cc65's own MouseText frames: the
   top is underscores in the row above the face, both sides are MouseText's
   left-edge bar (so the right side sits in the column after the face),
   and the bottom row is the L corner followed by underscores. */

#include <stdint.h>
#include <string.h>
#include <conio.h>

#include "../box.h"
#include "../ui.h"

/* The face is FACE_W x FACE_H, bottom-aligned and centred in the
   BOX_W x BOX_H area so the home screen keeps its layout. */
#define FACE_W 10
#define FACE_H 6

/* One letter per cell, decoded through box_keys below:
   _ top/bottom edge   | side   L bottom-left corner
   # tape and label (inverse blank) */
static const char box_art[FACE_H][FACE_W + 1] = {
    "_________ ",
    "|   #    |",
    "|   #    |",
    "|##      |",
    "|        |",
    "L________|"
};

static const char box_keys[] = "_|L";
/* cputc() codes, MouseText or plain (see ui_init()): $DF prints as
   MouseText $5F, the left-edge bar; $D4 as $54, the L corner. */
static const uint8_t box_mouse[] = { '_', 0xDF, 0xD4 };
static const uint8_t box_plain[] = { '_', '!', '!' };

void box_draw(uint8_t x, uint8_t y)
{
    uint8_t r, c, ch;
    const char *k;
    const uint8_t *codes;

    codes = ui_mousetext ? box_mouse : box_plain;
    x += (BOX_W - FACE_W) / 2;
    y += BOX_H - FACE_H;
    for (r = 0; r < FACE_H; r++) {
        gotoxy(x, y + r);
        for (c = 0; c < FACE_W; c++) {
            ch = box_art[r][c];
            if (ch == '#') {
                revers(1);
                cputc(' ');
                revers(0);
                continue;
            }
            k = strchr(box_keys, ch);
            cputc(k ? codes[k - box_keys] : ' ');
        }
    }
}
