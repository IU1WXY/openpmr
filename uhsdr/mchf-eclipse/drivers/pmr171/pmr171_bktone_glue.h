/* SPDX-License-Identifier: GPL-3.0-or-later
 * vu-chip-sound: a packet's tones made by the BK4819 on 2 m and 70 cm (pmr171_bktone_glue.c). Nothing of it is in an
 * image with PMR171_VU_CHIP_TONES 0.
 */
#ifndef PMR171_BKTONE_GLUE_H
#define PMR171_BKTONE_GLUE_H

#include <stddef.h>
#include <stdint.h>
#include "vu_open.h"      /* PMR171_VU_CHIP_TONES */

/* Main loop only. Keyed, with the tone on by the key-up's list: the packet's levels go out, one a bit. SPI2 is its own
 * until the stop: the screen's draws are dropped meanwhile and made again after. 0, or 1 with nothing started */
int  Pmr171BkTone_Start(const uint8_t *lv, size_t nbits);
int  Pmr171BkTone_Done(void);       /* the last bit has gone out */
int  Pmr171BkTone_Failed(void);     /* a write didn't go out: the packet is spoiled */
void Pmr171BkTone_Stop(void);       /* silence, and SPI2 given back; nothing to do when none runs */

/* vu-aprs: the last packet by the chip's tones, for the bench: read by symbol (`pmr171_pktlast`), over the probe or, on a development image,
 * over its own cable. Written at the packet's start and end, in the main loop */
#define PKTLAST_MAGIC 0x504B4C31u    /* "PKL1" once one was sent */
enum { PKTLAST_RUNS = 0, PKTLAST_WHOLE = 1, PKTLAST_LATE = 2, PKTLAST_LOST = 3, PKTLAST_CUT = 4 };
typedef struct {
    uint32_t magic;
    uint32_t n;         /* packets since the start */
    uint32_t bits;      /* gone out | in the packet << 16 */
    uint32_t late_ns;   /* its latest bit, ns after the bit's own time (a bit is 833,333) */
    uint32_t late_n;    /* its bits over half a bit late; the second ends it */
    uint32_t us;        /* the timer's start to the last bit's end */
    uint32_t end;       /* PKTLAST_*: 0 runs now, 1 whole, 2 given up as late, 3 a write lost, 4 cut short by something else */
} pmr171_pktlast_t;
extern volatile pmr171_pktlast_t pmr171_pktlast;

/* For pmr171_bk4819_glue.c: 1 inside the bit timer's interrupt; the main loop's own writes hold it off */
int  Pmr171BkTone_InIrq(void);
int  Pmr171BkTone_Hold(void);       /* returns what Pmr171BkTone_Release takes */
void Pmr171BkTone_Release(int was);
/* For the NOR glue: SPI2 is taken */
int  Pmr171BkTone_Owns(void);

#endif
