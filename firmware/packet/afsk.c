/* SPDX-License-Identifier: GPL-3.0-or-later
 * PMR-171 open firmware: the packet modem (afsk.h has the design).
 */
#include <math.h>
#include <string.h>
#include "afsk.h"

#define PK_PI 3.14159265358979f

/* the tone low pass's cut-off as a fraction of the baud rate: the best of
 * 0.35 to 0.8, one section or two, in bench_afsk.c (docs/reports/afsk-sens.md) */
#ifndef AFSK_TBW
#define AFSK_TBW 0.4f
#endif

void afsk_cfg_bell202(struct afsk_cfg *c, float fs)
{
    c->fs = fs; c->baud = 1200.0f; c->mark_hz = 1200.0f; c->space_hz = 2200.0f;
}

void afsk_cfg_hf300(struct afsk_cfg *c, float fs)
{
    c->fs = fs; c->baud = 300.0f; c->mark_hz = 1600.0f; c->space_hz = 1800.0f;
}

/* a Butterworth section by the bilinear transform: b0 b1 b2 a1 a2 */
static void lp_design(float *co, float fc, float fs, float q)
{
    float k = tanf(PK_PI * fc / fs);
    float n = 1.0f / (1.0f + k / q + k * k);
    co[0] = k * k * n;
    co[1] = 2.0f * co[0];
    co[2] = co[0];
    co[3] = 2.0f * (k * k - 1.0f) * n;
    co[4] = (1.0f - k / q + k * k) * n;
}

static inline float bq(const float *co, float *z, float x)
{
    float y = co[0] * x + z[0];
    z[0] = co[1] * x - co[3] * y + z[1];
    z[1] = co[2] * x - co[4] * y;
    return y;
}

static bool cfg_ok(const struct afsk_cfg *c)
{
    float top = c->mark_hz > c->space_hz ? c->mark_hz : c->space_hz;
    return c->fs > 0.0f && c->baud > 0.0f && c->baud * 4.0f <= c->fs &&
           c->mark_hz > 0.0f && c->space_hz > 0.0f && c->mark_hz != c->space_hz &&
           top < 0.45f * c->fs;
}

bool afsk_demod_init(struct afsk_demod *d, const struct afsk_cfg *c)
{
    if (!cfg_ok(c)) return false;
    memset(d, 0, sizeof *d);
    float f[2] = { c->mark_hz < c->space_hz ? c->mark_hz : c->space_hz,
                   c->mark_hz < c->space_hz ? c->space_hz : c->mark_hz };
    for (int t = 0; t < 2; t++) {
        float w = -2.0f * PK_PI * f[t] / c->fs;
        d->rot_re[t] = cosf(w); d->rot_im[t] = sinf(w);
        d->osc_re[t] = 1.0f;
    }
    lp_design(d->lp, AFSK_TBW * c->baud, c->fs, 0.70710678f);
    d->step = c->baud / c->fs;
    d->hi = 1.0f; d->lo = -1.0f;
    d->gain = 0.25f;
    return true;
}

/* one tone's amplitude: mixed to 0 Hz, low-passed, |I + jQ| */
static inline float tone(struct afsk_demod *d, int t, float x)
{
    float i = x * d->osc_re[t], q = x * d->osc_im[t];
    float re = d->osc_re[t] * d->rot_re[t] - d->osc_im[t] * d->rot_im[t];
    float im = d->osc_re[t] * d->rot_im[t] + d->osc_im[t] * d->rot_re[t];
    float g = 1.5f - 0.5f * (re * re + im * im);      /* keeps the phasor on the unit circle */
    d->osc_re[t] = re * g; d->osc_im[t] = im * g;
    i = bq(d->lp, d->z[t][0], i);
    q = bq(d->lp, d->z[t][1], q);
    return sqrtf(i * i + q * q);
}

int afsk_demod_feed(struct afsk_demod *d, float x)
{
    float a0 = tone(d, 0, x), a1 = tone(d, 1, x), den = a0 + a1;
    /* the difference over the sum: -1 to 1 whatever the level; twist only
     * moves the centre, which the slicer's tracked levels follow */
    float v = den > 1e-6f ? (a1 - a0) / den : 0.0f;

    float thr = 0.5f * (d->hi + d->lo);
    uint8_t lvl = v > thr;                              /* 1 on the higher tone */
    int out = -1;
    d->phase += d->step;
    if (lvl != d->level) {
        /* where between the last sample and this one the crossing was */
        float dv = v - d->prev, frac = 0.5f;
        if (dv != 0.0f) frac = (thr - d->prev) / dv;
        if (frac < 0.0f) frac = 0.0f;
        if (frac > 1.0f) frac = 1.0f;
        float t = d->phase - (1.0f - frac) * d->step;
        float err = t - floorf(t + 0.5f);               /* transitions belong at phase 0 */
        d->phase -= d->gain * err;
        d->dcd += ((fabsf(err) < 0.2f ? 1.0f : 0.0f) - d->dcd) * (1.0f / 16.0f);
        d->level = lvl;
    }
    d->prev = v;
    if (!d->sampled && d->phase >= 0.5f) {
        d->sampled = 1;
        /* the levels learn only from the second bit of a run: a lone bit
         * never reaches full deviation, and the preamble's flags are mostly
         * lone bits of one tone, which would pull the threshold over */
        bool locked = d->dcd > 0.6f;
        if (locked && lvl == d->bit_level && fabsf(v - thr) > 0.3f && fabsf(v) < 2.0f) {
            if (lvl) d->hi += (v - d->hi) * (1.0f / 16.0f);
            else     d->lo += (v - d->lo) * (1.0f / 16.0f);
        } else if (!locked) {                           /* no signal: back to the nominal levels */
            d->hi += (1.0f - d->hi) * (1.0f / 32.0f);
            d->lo += (-1.0f - d->lo) * (1.0f / 32.0f);
        }
        if (d->hi > 3.0f) d->hi = 3.0f;
        if (d->hi < -0.6f) d->hi = -0.6f;
        if (d->lo < -3.0f) d->lo = -3.0f;
        if (d->lo > 0.6f) d->lo = 0.6f;
        if (d->hi - d->lo < 0.8f) {
            float mid = 0.5f * (d->hi + d->lo);
            d->hi = mid + 0.4f; d->lo = mid - 0.4f;
        }
        d->dcd -= d->dcd * (1.0f / 256.0f);
        out = lvl == d->bit_level;                      /* NRZI: no change is a 1 */
        d->bit_level = lvl;
    }
    if (d->phase >= 1.0f) { d->phase -= 1.0f; d->sampled = 0; }
    return out;
}

bool afsk_demod_dcd(const struct afsk_demod *d)
{
    return d->dcd > 0.6f;
}

bool afsk_mod_init(struct afsk_mod *m, const struct afsk_cfg *c, float amplitude)
{
    if (!cfg_ok(c)) return false;
    memset(m, 0, sizeof *m);
    float wm = 2.0f * PK_PI * c->mark_hz / c->fs, ws = 2.0f * PK_PI * c->space_hz / c->fs;
    m->wm_re = cosf(wm); m->wm_im = sinf(wm);
    m->ws_re = cosf(ws); m->ws_im = sinf(ws);
    m->re = 1.0f;
    m->gm = m->gs = 1.0f;
    m->amp = amplitude;
    m->step = c->baud / c->fs;
    return true;
}

void afsk_mod_twist(struct afsk_mod *m, float mark_gain, float space_gain)
{
    m->gm = mark_gain; m->gs = space_gain;
}

void afsk_mod_start(struct afsk_mod *m, const uint8_t *levels, size_t nbits)
{
    m->lv = levels; m->n = nbits; m->pos = 0; m->phase = 0.0f;
}

size_t afsk_mod_render(struct afsk_mod *m, float *out, size_t max)
{
    size_t k = 0;
    while (k < max && m->pos < m->n) {
        int bit = (m->lv[m->pos >> 3] >> (m->pos & 7u)) & 1;
        float wr = bit ? m->wm_re : m->ws_re, wi = bit ? m->wm_im : m->ws_im;
        float re = m->re * wr - m->im * wi, im = m->re * wi + m->im * wr;
        float g = 1.5f - 0.5f * (re * re + im * im);
        m->re = re * g; m->im = im * g;
        out[k++] = m->amp * (bit ? m->gm : m->gs) * m->im;
        m->phase += m->step;
        if (m->phase >= 1.0f) { m->phase -= 1.0f; m->pos++; }
    }
    return k;
}
