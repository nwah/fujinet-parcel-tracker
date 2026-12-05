#include <stdint.h>
#include <string.h>

#include <fujinet-network.h>

#include "clip.h"

/* The firmware's CLIPBOARD: protocol; index 0 (the bare path) is the
   current snippet. N2, so the HTML channel on N1 is never disturbed.
   Read the same way as fujireader's src/clip.c. */
#define CLIP_SPEC   "N2:CLIPBOARD:///"

uint8_t clip_read(char *buf, uint8_t max)
{
    NetworkStatus st;
    uint16_t n;
    uint8_t i, len;
    char c;

    buf[0] = '\0';
    if (network_open(CLIP_SPEC, OPEN_MODE_READ, OPEN_TRANS_NONE) != FN_ERR_OK)
        return 0;

    /* network_read() waits for as many bytes as it is asked for, so ask for
       no more than STATUS says are there. */
    n = 0;
    if (network_unit_status(network_unit(CLIP_SPEC), &st) == 0) {
        n = st.avail;
        if (n > (uint16_t)(max - 1))
            n = max - 1;
        if (n != 0 && network_read(CLIP_SPEC, (uint8_t *)buf, n) != (int16_t)n)
            n = 0;
    }
    network_close(CLIP_SPEC);

    /* Keep the first line, without surrounding blanks. Control bytes are
       spelled out: cc65 maps '\n' and '\t' to ATASCII on the Atari. */
    len = 0;
    for (i = 0; i < (uint8_t)n; i++) {
        c = buf[i];
        if (c == '\x0a' || c == '\x0d' || c == '\x9b')
            break;
        if (c == ' ' || c == '\x09') {
            if (len == 0)
                continue;
        } else if ((uint8_t)c < ' ' || (uint8_t)c >= 0x7F) {
            continue;
        }
        buf[len++] = c;
    }
    while (len != 0 && (buf[len - 1] == ' ' || buf[len - 1] == '\x09'))
        len--;
    buf[len] = '\0';
    return len;
}
