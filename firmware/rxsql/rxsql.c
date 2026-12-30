/* SPDX-License-Identifier: GPL-3.0-or-later
 * rxsql: see rxsql.h. */
#include "rxsql.h"
#include <math.h>
#include <string.h>

#define FIRST_BLOCKS 5u       /* the first answer after a change: half a second */
#define RISE_BLOCKS  15u      /* a louder noise is believed after 1.5 s of it */
#define STEADY_X     4.0f     /* 6 dB between a window's loudest and quietest block: speech and keying have more */
#define SHAPE_LO     0.85f    /* E[x^4] / E[x^2]^2 over noise's own: below, a carrier */
#define SHAPE_HI     1.3f     /* above, speech or crashes */
#define DROP_X       0.63f    /* 2 dB under the noise learnt: it is lower now */
#define LEAK_X       1.0058f  /* 0.25 dB a second, up to the window's quietest block */

void rxsql_init(rxsql_t *s)
{
    memset(s, 0, sizeof *s);
    s->open = true;
    s->gain = 1.0f;
}

static void learn_again(rxsql_t *s)
{
    s->s2 = s->s4 = s->b2 = s->b4 = 0.0f;
    s->sn = 0;
    s->pi = s->pn = s->bn = s->bi = s->count = 0;
    s->known = s->open = false;
    s->hang = 0;
}

/* a block of 100 ms is complete */
static void block(rxsql_t *s, float x2, float x4)
{
    s->blk2[s->bi] = x2;
    s->blk4[s->bi] = x4;
    s->bi = (uint8_t)((s->bi + 1u) % RXSQL_BLOCKS);
    if (s->count < RXSQL_BLOCKS)
        s->count++;
    float lo = x2, hi = x2, m2 = 0.0f, m4 = 0.0f;
    for (unsigned k = 0; k < s->count; k++) {
        const float v = s->blk2[k];
        lo = v < lo ? v : lo;
        hi = v > hi ? v : hi;
        m2 += v;
        m4 += s->blk4[k];
    }
    m2 /= (float)s->count;
    m4 /= (float)s->count;
    const bool steady = hi <= lo * STEADY_X;
    const float shape = m2 > 0.0f ? m4 / (m2 * m2) : 1.0f;
    const bool carrier = steady && shape < SHAPE_LO;
    const bool noise = steady && !carrier && shape <= SHAPE_HI;
    if (!s->known) {
        if (s->count >= FIRST_BLOCKS && noise) {
            s->floor = m2;
            s->known = true;
        } else if (!steady && s->count >= 2u) {   /* a gap in what is there: the noise is no louder than that */
            s->floor = lo;
            s->known = true;
        }
        return;
    }
    if (noise && s->count >= RISE_BLOCKS)
        s->floor = m2;
    else if (x2 < s->floor * DROP_X)
        s->floor = x2;
    else if (!carrier && s->count >= RISE_BLOCKS && s->floor < lo)
        s->floor = s->floor * LEAK_X < lo ? s->floor * LEAK_X : lo;
}

/* a slice of 10 ms is complete */
static void slice(rxsql_t *s, float x2, float x4, uint32_t hang)
{
    s->p[s->pi] = x2;
    s->pi = (uint8_t)((s->pi + 1u) & 3u);
    if (s->pn < 4u)
        s->pn++;
    s->b2 += x2;
    s->b4 += x4;
    if (++s->bn == 10u) {
        block(s, s->b2 / 10.0f, s->b4 / 10.0f);
        s->b2 = s->b4 = 0.0f;
        s->bn = 0;
    }
    if (!s->known) {
        s->open = s->count >= FIRST_BLOCKS;   /* half a second heard and it isn't noise: a carrier or a voice already there */
        return;
    }
    float level = 0.0f;
    for (unsigned k = 0; k < s->pn; k++)
        level += s->p[k];
    level /= (float)s->pn;
    if (level > s->floor * (s->open ? s->shut_x : s->open_x)) {
        s->open = true;
        s->hang = hang;
    } else if (s->hang > 0u) {
        s->hang--;
    } else {
        s->open = false;
    }
}

void rxsql_feed(rxsql_t *s, uint32_t key, uint8_t setting, bool am, float fs, const float *i, const float *q, uint32_t n)
{
    if (setting > RXSQL_MAX)
        setting = RXSQL_MAX;
    if (setting == 0u) {
        s->setting = 0u;
        s->open = true;
        return;
    }
    if (setting != s->setting) {
        if (s->setting == 0u)
            learn_again(s);
        const float db = 2.0f + (float)setting;
        s->open_x = powf(10.0f, db / 10.0f);
        s->shut_x = powf(10.0f, (db > 6.0f ? db - 3.0f : db / 2.0f) / 10.0f);
        s->setting = setting;
    }
    if (key != s->key || fs != s->fs) {
        s->key = key;
        s->fs = fs;
        learn_again(s);
    }
    const uint32_t want = (uint32_t)(fs / 100.0f);
    const float noise_shape = q ? 2.0f : 3.0f;
    for (uint32_t k = 0; k < n; k++) {
        const float e = q ? i[k] * i[k] + q[k] * q[k] : i[k] * i[k];
        s->s2 += e;
        s->s4 += e * e;
        if (++s->sn >= want) {
            slice(s, s->s2 / (float)s->sn, s->s4 / ((float)s->sn * noise_shape), (am ? RXSQL_HANG_AM_MS : RXSQL_HANG_MS) / 10u);
            s->s2 = s->s4 = 0.0f;
            s->sn = 0;
        }
    }
}

bool rxsql_open(const rxsql_t *s) { return s->open; }

bool rxsql_cut(rxsql_t *s, const float *l, const float *r, float *cut_l, float *cut_r, uint32_t n, uint32_t ramp_n)
{
    const float to = s->open ? 1.0f : 0.0f, step = 1.0f / (float)(ramp_n ? ramp_n : 1u);
    if (s->gain == 1.0f && s->open)
        return false;
    for (uint32_t k = 0; k < n; k++) {
        if (s->gain < to)
            s->gain = s->gain + step < 1.0f ? s->gain + step : 1.0f;
        else if (s->gain > to)
            s->gain = s->gain - step > 0.0f ? s->gain - step : 0.0f;
        cut_l[k] = l[k] * (1.0f - s->gain);
        cut_r[k] = r[k] * (1.0f - s->gain);
    }
    return true;
}
