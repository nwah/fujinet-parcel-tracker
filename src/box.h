#ifndef PARCEL_BOX_H
#define PARCEL_BOX_H

#include <stdint.h>

/* The cardboard box on the home screen, BOX_W x BOX_H characters with its
   top-left corner at x,y. */
#define BOX_W 12
#define BOX_H 8

void box_draw(uint8_t x, uint8_t y);

#endif
