/* SPDX-License-Identifier: GPL-3.0-or-later
 * The key click (KEY-VOLUME, the Key beep row): which key event clicks, and the click's life in the sound interrupt.
 * As the stock: one tone of 20 ms for each press taken, at its let-go for a short press and at its long time for a
 * held one; none for the knob's turns or the PTT, none while sending. Ours besides: no click on a held key's
 * repeats, none from an app's key, a rise and a fall of 2 ms so it has no pop, and a click that a send cut off or
 * that comes late is dropped, never played after it. Portable C11, no libm. */
#ifndef PMR171_KEYCLICK_H
#define PMR171_KEYCLICK_H

#include <stdint.h>
#include "keys.h"

#define KCLK_RATE     48000u                    /* samples a second */
#define KCLK_LEN      (KCLK_RATE / 50u)         /* 20 ms, the stock's */
#define KCLK_RAMP     (KCLK_RATE / 500u)        /* 2 ms each end */
#define KCLK_LATE_CS  5u                        /* a click asked for longer ago than this is dropped */
#define KCLK_GAP_CS   2u                        /* no receive sound for longer than this: what was left is dropped */

/* 1 when a key event clicks. panel: the radio's own key, the hand mic's or a USB keyboard's, not an app's;
 * taken: a screen has it, or it stopped something. */
static inline int kclk_press(keys_ev_kind_t kind, int panel, int taken)
{
    return panel && taken && (kind == KEYS_EV_SHORT || kind == KEYS_EV_LONG || kind == KEYS_EV_DOUBLE);
}

typedef struct {
    volatile uint32_t at;       /* when the last click was asked for, 10 ms units: written by the main loop */
    volatile uint8_t asked;     /* one more for each click: written by the main loop */
    uint8_t seen;               /* the rest: the sound interrupt's */
    uint16_t left;              /* samples of the click still to play */
    uint32_t last;              /* the last block's time */
} kclk_t;

typedef enum { KCLK_OFF = 0, KCLK_START, KCLK_ON } kclk_run_t;   /* START: a click begins in this block */

/* The main loop asks for a click: nothing while sending, nothing at level 0. */
void kclk_ask(kclk_t *k, uint32_t cs, int sending, unsigned level);
/* The sound interrupt, once a block of received sound: whether a click plays in it. One asked for while another
 * still plays adds nothing. */
kclk_run_t kclk_block(kclk_t *k, uint32_t cs, int sending, unsigned level);
/* The next sample's gain, 0 to 1, and one sample less to play. */
float kclk_env(kclk_t *k);

#endif
