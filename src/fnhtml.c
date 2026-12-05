#include <stdint.h>
#include <string.h>

#include <fujinet-network.h>

#include "fnhtml.h"

#define DEVSPEC_LEN      256
/* The query command always transfers a fixed 256-byte block. */
#define SELECTOR_BUF_LEN 256

/* Not worth a retry: not found (404) and auth (401/403). Anything else is
   retried twice since first HTTPS requests can fail without a useful code. */
#define NERR_NOT_FOUND   170
#define NERR_AUTH        212

char fh_scratch[SELECTOR_BUF_LEN];
static char devspec[DEVSPEC_LEN];
static uint8_t nw_unit;
static uint8_t last_code;
static uint8_t is_open;

uint8_t fh_last_errcode(void)
{
    return last_code;
}

void fh_close(void)
{
    if (is_open) {
        is_open = 0;
        network_close(devspec);
    }
}

uint8_t fh_open(const char *url)
{
    uint8_t attempt, err, code;

    fh_close();
    last_code = 0;
    if (3 + strlen(url) >= DEVSPEC_LEN)
        return FN_ERR_BAD_CMD;

    strcpy(devspec, "N1:");
    strcat(devspec, url);
    nw_unit = network_unit(devspec);

    for (attempt = 0; ; attempt++) {
        err = network_open(devspec, OPEN_MODE_HTTP_GET, OPEN_TRANS_NONE);
        if (err == FN_ERR_OK) {
            /* Query flags live on the parser object, so ASCII mode must be
               set after set_parser. PARSE is when the request happens. */
            err = network_set_parser(devspec, PARSER_HTML);
            if (err == FN_ERR_OK)
                err = network_set_query_param(devspec, QUERY_OUTPUT_ASCII);
            if (err == FN_ERR_OK)
                err = NETCALL(NETCMD_PARSE, nw_unit) ? FN_ERR_OK
                                                     : FN_ERR_IO_ERROR;
            if (err == FN_ERR_OK) {
                is_open = 1;
                return FN_ERR_OK;
            }
        }

        /* Read the firmware's code while the channel is still open. */
        code = network_unit_status(nw_unit, &nw_status) ? 0 : nw_status.errcode;
        network_close(devspec);

        if (attempt >= 2 || code == NERR_NOT_FOUND || code == NERR_AUTH) {
            last_code = code;
            return err;
        }
    }
}

uint16_t fh_query(const char *selector, char *buf, uint16_t max)
{
    uint16_t avail, n, i, out = 0;
    int16_t got;
    uint8_t c, pending = 0;

    buf[0] = '\0';
    if (max < 2)
        return 0;

    memset(fh_scratch, 0, SELECTOR_BUF_LEN);
    strncpy(fh_scratch, selector, SELECTOR_BUF_LEN - 1);
    if (!NETCALL_D(NETCMD_QUERY, nw_unit, fh_scratch, SELECTOR_BUF_LEN))
        return 0;

    /* The selector has been sent, so its buffer is free as drain scratch.
       Never network_read() more than avail: it spins forever. Whitespace is
       normalised on the fly so leading blank runs cannot eat a small buf. */
    for (;;) {
        if (network_unit_status(nw_unit, &nw_status))
            break;
        avail = nw_status.avail;
        if (!avail)
            break;
        n = avail < SELECTOR_BUF_LEN ? avail : SELECTOR_BUF_LEN;
        got = network_read(devspec, (uint8_t *)fh_scratch, n);
        if (got <= 0)
            break;
        for (i = 0; i < (uint16_t)got; i++) {
            c = (uint8_t)fh_scratch[i];
            /* Line endings spelled as bytes: cc65 maps '\n' to 0x9b. */
            if (c <= 0x20 || c == 0x9b || c == 0x0a || c == 0x0d) {
                if (out)
                    pending = 1;
            } else {
                if (pending && out < max - 1)
                    buf[out++] = ' ';
                pending = 0;
                if (out < max - 1)
                    buf[out++] = (char)c;
            }
        }
    }

    buf[out] = '\0';
    return out;
}
