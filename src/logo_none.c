/* No logos on platforms without an implementation in src/<platform>/. */

#ifndef __ATARI__

#include <stdint.h>

#include "logo.h"

uint8_t logo_show(const char *slug)
{
    (void)slug;
    return 0;
}

void logo_hide(void)
{
}

uint8_t logo_spacing(uint8_t sep)
{
    (void)sep;
    return 0;
}

#endif
