/* SPDX-License-Identifier: GPL-3.0-or-later
 * oldstore: flash written by an older build's own code, opened by this build's (run.sh says how).
 * A record is one state of sectors 10-14 and what the older build itself reads from it after a restart. */
#ifndef OLDSTORE_H
#define OLDSTORE_H
#include <stdint.h>

#define OS_SETS   1023u                     /* NB_OF_VAR on the H7 */
#define OS_CHANS  1000u
#define OS_BYTES  (5u * 0x20000u)           /* sectors 10-14 */
#define OS_WORDS  (4u * 0x20000u / 32u)     /* flash words of sectors 10-13 */
#define OS_MAGIC  0x3152534Fu
#define OS_NONE   0xFFFFFFFFu

struct os_dump {
    int32_t  rc;                            /* the settings store's init: 0 good */
    uint8_t  has[OS_SETS];
    uint16_t val[OS_SETS];
    int32_t  keyst[4];
    uint8_t  key[4][48];
    uint8_t  chas[OS_CHANS], ehas[OS_CHANS];
    uint8_t  chan[OS_CHANS][116], ext[OS_CHANS][16];
    char     note[64];
};
struct os_rec {
    uint32_t magic;
    char     name[60];
    uint32_t base;                          /* 1: a whole state; the cut ones after it start from it */
    uint32_t set, chan;                     /* what was being written at the cut, OS_NONE nothing */
    struct os_dump d;
    uint8_t  prog[OS_WORDS];                /* flash words that can't be programmed again */
    uint8_t  flash[OS_BYTES];
};

/* glueside.c: the build's own channel glue */
int  gs_start(void);                        /* 0: the channel store is open */
int  gs_put(uint32_t ch, uint32_t salt, int ext);   /* ext 0 none, 1 the inline form, 2 all 16 bytes */
void gs_dump(struct os_dump *d);
int  gs_reset(void);                        /* this tree's Reset store: 1 done */
#endif
