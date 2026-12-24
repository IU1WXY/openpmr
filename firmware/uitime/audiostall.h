/* SPDX-License-Identifier: GPL-3.0-or-later */
/* audiostall: the receiver comes back by itself when the audio clock stops (tune-cat-stop's review, finding 1).
 *
 * The processor makes the codec's clock (pmr171_sai.c) and starts its DMA once, at the start: stopped, nothing
 * started it again, and the radio stayed silent until it was switched off and on. With the clock still for 1 s in
 * receive: the DMA stopped and started; still for 1 s more: one restart of the radio, when the caller says it may
 * (Pmr171Fault_AudioMayRestart: not after a start that followed a crash, so never in a loop), else AUS_DEAD, once,
 * for the screen. Nothing more until the clock has moved again.
 *
 * While keyed it does nothing and its time starts over: the TX protection ends the transmission at 100 ms.
 * count is uitime_stall's (ts.sysclock). Armed once it has moved, or by the caller after such a restart. One pass
 * adds AUS_PASS_MS at most: a main loop held up with the interrupts off (a flash erase) is no stopped clock. */
#ifndef AUDIOSTALL_H
#define AUDIOSTALL_H
#include <stdint.h>

#define AUS_STILL_MS 1000u
#define AUS_PASS_MS  50u

typedef enum { AUS_NONE, AUS_DMA, AUS_RESTART, AUS_DEAD } aus_do_t;
typedef struct { uint32_t count, last_ms, still_ms; uint8_t step; _Bool seen, armed; } aus_t;

static inline aus_do_t aus_step(aus_t *a, uint32_t now_ms, uint32_t count, _Bool rx, _Bool may_restart)
{
    const uint32_t dt = now_ms - a->last_ms;
    a->last_ms = now_ms;
    if (!a->seen || count != a->count)
    {
        a->armed = a->armed || a->seen;
        a->seen = 1;
        a->count = count;
        a->still_ms = 0;
        a->step = 0;
        return AUS_NONE;
    }
    if (!rx || !a->armed)
    {
        a->still_ms = 0;
        return AUS_NONE;
    }
    a->still_ms += dt < AUS_PASS_MS ? dt : AUS_PASS_MS;
    if (a->step >= 2u || a->still_ms < AUS_STILL_MS)
        return AUS_NONE;
    a->still_ms = 0;
    if (a->step++ == 0u)
        return AUS_DMA;
    return may_restart ? AUS_RESTART : AUS_DEAD;
}
#endif
