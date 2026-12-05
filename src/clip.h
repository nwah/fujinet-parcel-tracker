#ifndef CLIP_H
#define CLIP_H

#include <stdint.h>

/* Copy the first line of the FujiNet clipboard into buf (at most max-1
   chars, NUL-terminated), leading and trailing blanks dropped. Returns its
   length; 0 if the clipboard is empty or could not be read. */
uint8_t clip_read(char *buf, uint8_t max);

#endif /* CLIP_H */
