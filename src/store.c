#include <stdint.h>
#include <string.h>

/* The header's FNLIB_VERSION_FULL wins over the command-line one. */
#undef FNLIB_VERSION_FULL
#include <fujinet-fuji.h>

#include "store.h"

#define AK_CREATOR  0x4E42
#define AK_APP      0xAC
#define KEY_SIZE    64
#define TAB         0x09

uint8_t store_count;
Saved store[MAX_SAVED];

/* Key reads need a buffer 2 bytes larger than the 64-byte key. */
static uint8_t keybuf[KEY_SIZE + 2];

static void copy_trunc(char *dst, uint8_t size, const char *src)
{
    strncpy(dst, src, size - 1);
    dst[size - 1] = '\0';
}

void store_load(void)
{
    uint16_t count;
    uint8_t i, n;
    char *p, *q;

    store_count = 0;
    fuji_set_appkey_details(AK_CREATOR, AK_APP, DEFAULT);
    count = 0;
    if (!fuji_read_appkey(0, &count, keybuf) || !count)
        return;
    if (keybuf[0] < '0' || keybuf[0] > '0' + 10)
        return;
    n = keybuf[0] - '0';
    /* Newest first: a longer list from an older build keeps its newest. */
    if (n > MAX_SAVED)
        n = MAX_SAVED;

    for (i = 1; i <= n; i++) {
        count = 0;
        memset(keybuf, 0, sizeof(keybuf));
        if (!fuji_read_appkey(i, &count, keybuf) || !count)
            continue;
        if (count > KEY_SIZE)
            count = KEY_SIZE;
        keybuf[count] = '\0';
        p = strchr((char *)keybuf, TAB);
        if (!p)
            continue;
        *p++ = '\0';
        q = strchr(p, TAB);
        if (!q)
            continue;
        *q++ = '\0';
        copy_trunc(store[store_count].slug, sizeof(store[0].slug),
                   (char *)keybuf);
        copy_trunc(store[store_count].number, sizeof(store[0].number), p);
        copy_trunc(store[store_count].label, sizeof(store[0].label), q);
        store_count++;
    }
}

uint8_t store_save(void)
{
    uint8_t i, ok, len, room, llen;
    char *d;

    fuji_set_appkey_details(AK_CREATOR, AK_APP, DEFAULT);
    keybuf[0] = '0' + store_count;
    ok = fuji_write_appkey(0, 1, keybuf);
    for (i = 0; i < store_count; i++) {
        /* slug(23) + number(31) + 2 tabs leave 8 for the label; add the
           truncation here as well so an entry always fits in 64 bytes. */
        d = (char *)keybuf;
        strcpy(d, store[i].slug);
        len = strlen(d);
        d[len++] = TAB;
        strcpy(d + len, store[i].number);
        len += strlen(d + len);
        d[len++] = TAB;
        room = KEY_SIZE - len;
        llen = strlen(store[i].label);
        if (llen > room)
            llen = room;
        memcpy(d + len, store[i].label, llen);
        len += llen;
        if (!fuji_write_appkey(i + 1, len, keybuf))
            ok = 0;
    }
    return ok;
}

void store_add(const char *slug, const char *number, const char *label)
{
    uint8_t i;

    if (store_count < MAX_SAVED)
        store_count++;
    for (i = store_count - 1; i > 0; i--)
        store[i] = store[i - 1];
    copy_trunc(store[0].slug, sizeof(store[0].slug), slug);
    copy_trunc(store[0].number, sizeof(store[0].number), number);
    copy_trunc(store[0].label, sizeof(store[0].label), label);
}

void store_delete(uint8_t idx)
{
    uint8_t i;

    if (idx >= store_count)
        return;
    for (i = idx; i + 1 < store_count; i++)
        store[i] = store[i + 1];
    store_count--;
}
