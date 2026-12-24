/* SPDX-License-Identifier: GPL-3.0-or-later */
/* audiostall: the receiver comes back by itself when the audio clock stops (tune-cat-stop's review, finding 1).
 *
 * The processor makes the codec's clock (pmr171_sai.c) and starts its DMA once, at the start: stopped, nothing
 * started it again, and the radio stayed silent until it was switched off and on. With the clock still for 1 s in
 * receive the DMA is stopped and started. Still for 1 s more, or the clock stopping again after AUS_DMA_MAX such
 * starts: one restart of the radio, when the caller says it may (Pmr171Fault_AudioMayRestart: not after a start that
 * followed a crash), else AUS_DEAD, once, for the screen.
 *
 * Never a loop (its second review, 1): a clock that comes back for a moment doesn't start the count over, only one
 * that has run AUS_GOOD_MS with no stop does. Until then: AUS_DMA_MAX starts of the DMA and as many AUS_DEAD at most,
 * and no restart of the radio in a start that itself followed one (held, set by the caller).
 *
 * While keyed it does nothing and its time starts over: the TX protection ends the transmission at 100 ms.
 * count is uitime_stall's (ts.sysclock). Armed once it has moved, or by the caller after such a restart. One pass
 * adds AUS_PASS_MS at most: a main loop held up with the interrupts off (a flash erase) is no stopped clock. */
#ifndef AUDIOSTALL_H
#define AUDIOSTALL_H
#include <stdint.h>

#define AUS_STILL_MS 1000u
#define AUS_PASS_MS  50u
#define AUS_DMA_MAX  3u
#define AUS_GOOD_MS  600000u    /* 10 minutes, as a finished start's (startcount.h) */

typedef enum { AUS_NONE, AUS_DMA, AUS_RESTART, AUS_DEAD } aus_do_t;
/* good_ms: how long the clock has run with no stop; dmas: the DMA's starts since it last ran AUS_GOOD_MS; moved: it has
 * moved since the last one; done: restart or AUS_DEAD given, nothing more for this stop */
typedef struct { uint32_t count, last_ms, still_ms, good_ms; uint8_t dmas; _Bool seen, armed, moved, done, held; } aus_t;

static inline aus_do_t aus_step(aus_t *a, uint32_t now_ms, uint32_t count, _Bool rx, _Bool may_restart)
{
    const uint32_t dt = now_ms - a->last_ms, by = dt < AUS_PASS_MS ? dt : AUS_PASS_MS;
    a->last_ms = now_ms;
    if (!a->seen || count != a->count)
    {
        if (a->seen)
        {
            a->armed = 1;
            a->good_ms += a->still_ms + by;
        }
        a->seen = 1;
        a->count = count;
        a->still_ms = 0;
        a->moved = 1;
        if (a->good_ms >= AUS_GOOD_MS)
        {
            a->good_ms = AUS_GOOD_MS;
            a->dmas = 0;
            a->held = 0;
        }
        if (a->dmas < AUS_DMA_MAX)
            a->done = 0;
        return AUS_NONE;
    }
    if (!rx || !a->armed)
    {
        a->still_ms = 0;
        return AUS_NONE;
    }
    a->still_ms += by;
    if (a->still_ms < AUS_STILL_MS)
        return AUS_NONE;
    a->still_ms = 0;
    a->good_ms = 0;
    if (a->done)
        return AUS_NONE;
    if (a->moved && a->dmas < AUS_DMA_MAX)
    {
        a->moved = 0;
        a->dmas++;
        return AUS_DMA;
    }
    a->done = 1;
    return may_restart && !a->held ? AUS_RESTART : AUS_DEAD;
}
#endif
