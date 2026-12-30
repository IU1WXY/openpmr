/* SPDX-License-Identifier: GPL-3.0-or-later
 * PMR-171 open firmware: packets by the BK4819's own tones (see bktone.h).
 */
#include "bktone.h"
#include "../bk4819/bk4819.h"   /* the two words */

int bktone_start(bktone_t *t, const uint8_t *lv, size_t nbits)
{
    t->st = BKTONE_IDLE;
    if (lv == NULL || nbits == 0u)
    {
        return -1;
    }
    t->lv = lv;
    t->n = nbits;
    t->pos = 0;
    t->last = 1u;       /* the key-up's list put the mark there (txc_key) */
    t->st = BKTONE_RUN;
    return 0;
}

int32_t bktone_bit(bktone_t *t)
{
    if (t->st != BKTONE_RUN)
    {
        return BKTONE_NONE;
    }
    const size_t i = t->pos;
    if (i >= t->n)
    {
        t->st = BKTONE_DONE;
        return BKTONE_END;
    }
    const uint8_t v = (uint8_t)(t->lv[i >> 3] >> (i & 7u) & 1u);
    t->pos = i + 1u;
    if (v == t->last)
    {
        return BKTONE_NONE;
    }
    t->last = v;
    return v ? BK4819_TONE_MARK : BK4819_TONE_SPACE;
}

void bktone_clock(bktone_t *t, uint32_t now, uint32_t bit)
{
    t->due = now + bit;
    t->bit = bit;
    t->late_max = 0;
    t->late_n = 0;
}

int bktone_late(bktone_t *t, uint32_t now)
{
    if (t->st != BKTONE_RUN)
    {
        return 0;
    }
    const int32_t d = (int32_t)(now - t->due);
    const uint32_t late = d > 0 ? (uint32_t)d : 0u;
    t->due += t->bit;
    if (late > t->late_max)
    {
        t->late_max = late;
    }
    if (late > t->bit / 2u)
    {
        t->late_n++;
    }
    return t->late_n >= BKTONE_LATE_BITS;
}

void bktone_stop(bktone_t *t)
{
    t->st = BKTONE_IDLE;
}

uint32_t bktone_ticks(uint32_t clk_hz)
{
    const uint32_t n = (clk_hz + BKTONE_BAUD / 2u) / BKTONE_BAUD;
    return n >= 2u && n <= 65536u ? n : 0u;
}
