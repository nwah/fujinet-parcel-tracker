#ifndef CARRIERS_H
#define CARRIERS_H

#include <stdint.h>

uint8_t carrier_count(void);
const char *carrier_slug(uint8_t i);
const char *carrier_display(uint8_t i);
/* Display name for slug, or the slug itself if unknown. */
const char *carrier_name(const char *slug);

#endif
