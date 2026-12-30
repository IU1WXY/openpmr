/* SPDX-License-Identifier: GPL-3.0-or-later
 * PMR-171 open firmware: 1200 baud packets by the BK4819's own tone generator (vu-chip-sound).
 *
 * The packet's line levels (hdlc_tx_build: after NRZI, packed LSB first) become one register word at each change of
 * level: level 1 is 1200 Hz, level 0 is 2200 Hz (Bell 202). A hardware timer calls bktone_bit once a bit, so the clock
 * is the timer's, and a late call moves one edge and not the ones after it.
 * The tone generator and its frequency word are from public register notes and an open APRS firmware for the same
 * chip; the stock never uses them (docs/reports/vu-chip-sound.md § 2). No code from either.
 * Portable C11, no hardware.
 */
#ifndef BKTONE_H
#define BKTONE_H

#include <stddef.h>
#include <stdint.h>

#define BKTONE_BAUD 1200u
#define BKTONE_NONE (-1)    /* the tone stays as it is */
#define BKTONE_END  (-2)    /* the last bit has had its whole time: silence now; said once */

#define BKTONE_LATE_BITS 2u /* vu-aprs: this many bits over half a bit late, and the packet is given up: the rest of it is noise */

enum { BKTONE_IDLE = 0, BKTONE_RUN, BKTONE_DONE };

typedef struct {
    const uint8_t *lv;
    size_t n;
    volatile size_t pos;
    volatile uint8_t st;
    uint8_t last;       /* the level on the air; mark at the key-up */
    uint32_t due, bit;  /* the next bit's own time and a bit's length, on a counter that runs by itself */
    uint32_t late_max;  /* the latest bit, in the same counts */
    uint32_t late_n;    /* bits over half a bit late */
} bktone_t;

/* 0, or -1 with nothing to send */
int bktone_start(bktone_t *t, const uint8_t *lv, size_t nbits);
/* a bit starts now: 0x71's word when the tone changes, BKTONE_NONE, or BKTONE_END */
int32_t bktone_bit(bktone_t *t);
/* vu-aprs: the timer starts now, a bit is bit counts long: call right after bktone_start */
void bktone_clock(bktone_t *t, uint32_t now, uint32_t bit);
/* at each bit, before bktone_bit: how late it came. 1: give the packet up. A call the timer never made leaves every later bit a whole one
 * late, so it ends at the next */
int bktone_late(bktone_t *t, uint32_t now);
void bktone_stop(bktone_t *t);
/* the timer's reload + 1 for one bit at clk_hz, rounded; 0 when it doesn't fit 16 bits */
uint32_t bktone_ticks(uint32_t clk_hz);

#endif
