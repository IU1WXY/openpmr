/* SPDX-License-Identifier: GPL-3.0-or-later
 * rxsql: see rxsql.h. */
#include "rxsql.h"
#include <math.h>
#include <string.h>

#define FIRST_BLOCKS 5u       /* the first answer after a change: half a second */
#define RISE_BLOCKS  15u      /* a louder noise is believed after 1.5 s of it */
#define STEADY_X     4.0f     /* 6 dB between a window's loudest and quietest block: speech and keying have more */
#define SHAPE_LO     0.85f    /* E[x^4] / E[x^2]^2 over noise's own: below, a carrier, in a window or in one block of it */
#define SHAPE_HI     1.3f     /* above, speech, crashes or a noise full of spikes (a supply, a fence): the band's own at 5 MHz had 4 in USB and 15 in AM */
#define SPIKY_BLOCKS 10u      /* so it is noise only when it is even for longer: a second, and the whole window once a noise is known */
#define EVEN_50     0.15f    /* the spread of the power over 50 ms, (sigma / mean)^2: noise 300 Hz wide has 0.07 */
#define EVEN_X      0.5f     /* or, narrower still, no more than this of the spread over 10 ms: noise's evens out, a voice's stays */
#define LINE_X      0.3f     /* I/Q: this much of the power still there 5 ms later: a carrier. Noise alone has 0.05 */
#define PART_LO     0.75f    /* the part of the power that is a carrier, from the shape or the line: from here, 5 dB over the rest, noise never looks like it */
#define PART_HI     0.94f    /* and to here, 12 dB: nearer to 1 the rest is a small difference of two large numbers */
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
    s->s2 = s->s4 = s->b2 = s->b4 = s->bv = s->bh = s->bg = s->ci = s->cq = 0.0f;
    memset(s->li, 0, sizeof s->li);
    memset(s->lq, 0, sizeof s->lq);
    s->ln = 0;
    s->sn = 0;
    s->pi = s->pn = s->bn = s->bi = s->count = 0;
    s->known = s->open = false;
    s->hang = 0;
}

/* a block of 100 ms is complete */
static void block(rxsql_t *s, float x2, float x4, bool iq)
{
    s->blk2[s->bi] = x2;
    s->blk4[s->bi] = x4;
    s->blkv[s->bi] = s->bv / 10.0f;
    s->blkh[s->bi] = s->bh / 2.0f;
    s->blkc[s->bi] = sqrtf(s->ci * s->ci + s->cq * s->cq) / 10.0f;
    s->bi = (uint8_t)((s->bi + 1u) % RXSQL_BLOCKS);
    if (s->count < RXSQL_BLOCKS)
        s->count++;
    float lo = x2, hi = x2, m2 = 0.0f, m4 = 0.0f, v10 = 0.0f, v50 = 0.0f, line = 0.0f;
    unsigned lk = (s->bi + RXSQL_BLOCKS - 1u) % RXSQL_BLOCKS;
    for (unsigned k = 0; k < s->count; k++) {
        const float v = s->blk2[k];
        if (v < lo) {
            lo = v;
            lk = k;
        }
        hi = v > hi ? v : hi;
        m2 += v;
        m4 += s->blk4[k];
        v10 += s->blkv[k];
        v50 += s->blkh[k];
        line += s->blkc[k];
    }
    m2 /= (float)s->count;
    m4 /= (float)s->count;
    v10 = v10 / (float)s->count - m2 * m2;
    v50 = v50 / (float)s->count - m2 * m2;
    line /= (float)s->count;
    const bool steady = hi <= lo * STEADY_X;
    const float shape = m2 > 0.0f ? m4 / (m2 * m2) : 1.0f;
    const bool even = v50 <= EVEN_50 * m2 * m2 || v50 <= EVEN_X * v10;
    const bool carrier = iq ? line > LINE_X * m2 : steady && shape < SHAPE_LO;
    const bool noise = steady && even && !carrier, spiky = shape > SHAPE_HI;
    const bool gap = lo > 0.0f ? (iq ? s->blkc[lk] <= LINE_X * lo : s->blk4[lk] >= SHAPE_LO * lo * lo) : true;   /* a gap holds the band's noise; a station that fades is still a carrier at its weakest */
    const float said = !carrier ? 0.0f : iq ? line / m2 : sqrtf(2.0f - 2.0f * (shape > 0.5f ? shape : 0.5f)), part = said < PART_HI ? said : PART_HI;
    if (!s->known) {
        if (s->count >= (spiky ? SPIKY_BLOCKS : FIRST_BLOCKS) && noise) {
            s->floor = m2;
            s->known = true;
        } else if (!steady && !carrier && gap && s->count >= 2u) {   /* a gap in what is there: the noise is no louder than that */
            s->floor = lo;
            s->known = true;
        }
        return;
    }
    if (noise && s->count >= (spiky ? RXSQL_BLOCKS : RISE_BLOCKS))
        s->floor = m2;
    else if (x2 < s->floor * DROP_X)
        s->floor = x2;
    else if (part > PART_LO && s->floor > m2 * (1.0f - part))   /* a carrier says itself how much of the power it is: the noise is no more than the rest */
        s->floor = m2 * (1.0f - part);
    else if (!carrier && gap && s->count >= RISE_BLOCKS && s->floor < lo)
        s->floor = s->floor * LEAK_X < lo ? s->floor * LEAK_X : lo;
}

/* a slice of 10 ms is complete */
static float mean(const rxsql_t *s, unsigned n)
{
    float v = 0.0f;
    n = n < s->pn ? n : s->pn;
    for (unsigned k = 1; k <= n; k++)
        v += s->p[(s->pi + 8u - k) & 7u];
    return v / (float)n;
}

static void slice(rxsql_t *s, float x2, float x4, bool iq, uint32_t hang)
{
    s->p[s->pi] = x2;
    s->pi = (uint8_t)((s->pi + 1u) & 7u);
    if (s->pn < 8u)
        s->pn++;
    s->b2 += x2;
    s->b4 += x4;
    s->bv += x2 * x2;
    s->bg += x2 / 5.0f;
    if (++s->bn % 5u == 0u) {
        s->bh += s->bg * s->bg;
        s->bg = 0.0f;
    }
    if (s->bn == 10u) {
        block(s, s->b2 / 10.0f, s->b4 / 10.0f, iq);
        s->b2 = s->b4 = s->bv = s->bh = s->ci = s->cq = 0.0f;
        s->bn = 0;
    }
    if (!s->known) {
        s->hang = hang;
        s->open = s->count >= FIRST_BLOCKS;   /* half a second heard and it isn't noise: a carrier or a voice already there */
        return;
    }
    if (s->open ? mean(s, 8u) > s->floor * s->shut_x : mean(s, 4u) > s->floor * s->open_x) {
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
    const uint32_t lag = fs / 200.0f < (float)RXSQL_LAG ? (uint32_t)(fs / 200.0f) : RXSQL_LAG;
    for (uint32_t k = 0; k < n; k++) {
        const float e = q ? i[k] * i[k] + q[k] * q[k] : i[k] * i[k];
        s->s2 += e;
        s->s4 += e * e;
        if (q) {
            const float oi = s->li[s->ln], oq = s->lq[s->ln];
            s->ci += (i[k] * oi + q[k] * oq) / (float)want;
            s->cq += (q[k] * oi - i[k] * oq) / (float)want;
            s->li[s->ln] = i[k];
            s->lq[s->ln] = q[k];
            s->ln = (uint16_t)(s->ln + 1u < lag ? s->ln + 1u : 0u);
        }
        if (++s->sn >= want) {
            slice(s, s->s2 / (float)s->sn, s->s4 / ((float)s->sn * noise_shape), q != NULL, (am ? RXSQL_HANG_AM_MS : RXSQL_HANG_MS) / 10u);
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
