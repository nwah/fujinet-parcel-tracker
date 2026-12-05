#ifndef STORE_H
#define STORE_H

#include <stdint.h>

/* Newest first; adding to a full list drops the oldest. */
#define MAX_SAVED 8

typedef struct {
    char slug[24];
    char number[32];
    char label[21];
} Saved;

extern uint8_t store_count;
extern Saved store[MAX_SAVED];

void store_load(void);
/* Returns non-zero when every key was written. */
uint8_t store_save(void);
/* Puts the entry first, dropping the last one if the list is full. Does
   not write to the FujiNet. */
void store_add(const char *slug, const char *number, const char *label);
void store_delete(uint8_t idx);

#endif
