/* SPDX-License-Identifier: GPL-3.0-or-later
 * screen-hold: a probe over SWD asks the firmware to stop starting panel transfers, so
 * it can read the panel back with SPI2 idle (tools/swd/screen.py). The probe writes a new
 * nonzero value to `hold` (a new one for each refresh); the main loop's tick sees it,
 * waits out the transfer in flight (finish), drops every later panel transfer, and echoes
 * the value in `idle`. The hold ends when the probe writes 0, or by itself SCRHOLD_MAX_MS
 * after the main loop last saw a new value, so a stuck probe can't freeze the screen.
 * Nothing else waits on it: dropped transfers return at once. The panel keeps the last
 * picture drawn before the hold; parts drawn while held stay stale until redrawn. */
#ifndef SCRHOLD_H
#define SCRHOLD_H

#include <stdint.h>

#define SCRHOLD_MAX_MS 2000u

/* word offsets are what the probe reads and writes: keep `hold` and `idle` first */
typedef struct {
    volatile uint32_t hold;   /* 0: the probe's request, a new nonzero value each time; 0 none */
    volatile uint32_t idle;   /* 1: the request the firmware has stopped for, 0 when not held */
    uint32_t active;          /* 2: 1 while panel transfers are dropped */
    uint32_t seen;            /* 3: the request last stamped */
    uint32_t since_ms;        /* 4: the main loop's tick at that stamp */
    uint32_t holds;           /* 5: holds begun */
    uint32_t expired;         /* 6: holds the firmware ended itself after SCRHOLD_MAX_MS */
    uint32_t dropped;         /* 7: panel calls not started while held */
} scrhold_t;

typedef void (*scrhold_finish_fn)(void *ctx);

/* The main loop, once a pass, with no panel transfer open. finish (may be NULL) waits out
 * the transfer in flight and leaves the bus off; it runs once as a hold begins. Returns 1
 * while held. */
int scrhold_tick(scrhold_t *h, uint32_t now_ms, scrhold_finish_fn finish, void *ctx);

/* The panel driver, before it starts a transfer: 1 = held, don't start it (counted). */
int scrhold_drop(scrhold_t *h);

#endif
