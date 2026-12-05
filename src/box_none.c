/* The home-screen box in plain ASCII, for platforms without a version in
   src/<platform>/. */

#if !defined(__ATARI__) && !defined(__APPLE2__)

#include <stdint.h>
#include <conio.h>

#include "box.h"

static const char box_art[BOX_H][BOX_W + 1] = {
    "  _________ ",
    " /__ //__ /|",
    "/   //   / |",
    "|---#---|  |",
    "|## #   |  |",
    "|##     | / ",
    "|       |/  ",
    "+-------+   "
};

void box_draw(uint8_t x, uint8_t y)
{
    uint8_t r;

    for (r = 0; r < BOX_H; r++) {
        gotoxy(x, y + r);
        cputs(box_art[r]);
    }
}

#endif
