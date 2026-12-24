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

/* the slicers' weights on the lower tone, above 1 for a weak lower tone (pre-
 * emphasised audio). The first three, level and +-3 dB, run without the filters:
 * there +-6 dB in their place lost clean frames (docs/reports/afsk-sens.md). All
 * nine run with them (docs/reports/aprs-better.md) */
static const float slicer_g[AFSK_SLICERS_MAX] = { 1.0f, 1.41421356f, 0.70710678f,
    1.18850223f, 0.84139514f, 1.67880402f, 0.59566214f, 2.0f, 0.5f };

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
    d->gain = 0.25f;
    d->n = 1;
    for (int k = 0; k < AFSK_SLICERS_MAX; k++) {
        d->s[k].g = slicer_g[k];
        d->s[k].hi = 1.0f; d->s[k].lo = -1.0f;
    }
    return true;
}

bool afsk_demod_slicers(struct afsk_demod *d, unsigned n)
{
    if (n < 1u || n > AFSK_SLICERS_MAX) return false;
    d->n = (uint8_t)n;
    return true;
}

/* the band-pass: both tones and BP_EDGE of the baud rate past each, cut off
 * square after BP_BITS bits. The tone low pass: a root-raised cosine. The best of
 * the values tried in bench_afsk.c (docs/reports/aprs-better.md) */
#define BP_BITS  8.0f
#define BP_EDGE  0.155f
#define RRC_BITS 2.4f
#define RRC_ROLL 0.5f

static float rrc_at(float t, float a)                   /* t in bits */
{
    float u = 4.0f * a * t;
    if (fabsf(t) < 1e-4f) return 1.0f - a + 4.0f * a / PK_PI;
    if (fabsf(fabsf(u) - 1.0f) < 1e-3f)
        return a * 0.70710678f * ((1.0f + 2.0f / PK_PI) * sinf(PK_PI / (4.0f * a)) +
                                  (1.0f - 2.0f / PK_PI) * cosf(PK_PI / (4.0f * a)));
    return (sinf(PK_PI * t * (1.0f - a)) + u * cosf(PK_PI * t * (1.0f + a))) / (PK_PI * t * (1.0f - u * u));
}

static bool fir_design(struct afsk_fir *f, const struct afsk_cfg *c)
{
    float sps = c->fs / c->baud;
    int nb = (int)(BP_BITS * sps + 0.01f) | 1, nr = (int)(RRC_BITS * sps + 0.01f) | 1;
    if (sps > 64.0f || nb > AFSK_BP_MAX || nr > AFSK_RRC_MAX) return false;
    memset(f, 0, sizeof *f);
    f->nbp = (uint8_t)nb; f->nrrc = (uint8_t)nr;
    float lo = fminf(c->mark_hz, c->space_hz) - BP_EDGE * c->baud, hi = fmaxf(c->mark_hz, c->space_hz) + BP_EDGE * c->baud;
    float mid = PK_PI * (lo + hi) / c->fs, half = PK_PI * (hi - lo) / c->fs, sum = 0.0f;
    for (int i = 0; i < nb; i++) {                      /* a low pass of half the width, moved up to mid */
        float k = (float)(i - nb / 2), v = i == nb / 2 ? half : sinf(half * k) / k;
        f->bp[i] = v * cosf(mid * k);
        sum += f->bp[i] * cosf(mid * k);
    }
    for (int i = 0; i < nb; i++) f->bp[i] /= sum;
    sum = 0.0f;
    for (int i = 0; i < nr; i++) sum += f->rrc[i] = rrc_at((float)(i - nr / 2) / sps, RRC_ROLL);
    for (int i = 0; i < nr; i++) f->rrc[i] /= sum;
    return true;
}

unsigned afsk_demod_packet(struct afsk_demod *d, struct afsk_fir *f, const struct afsk_cfg *c)
{
    if (!afsk_demod_init(d, c)) return 0;
    d->n = AFSK_SLICERS_PLAIN;
    if (f && fir_design(f, c)) { d->fir = f; d->n = AFSK_SLICERS_MAX; }
    return d->n;
}

/* the next value of a tone's mixer */
static inline void osc_step(struct afsk_demod *d, int t)
{
    float re = d->osc_re[t] * d->rot_re[t] - d->osc_im[t] * d->rot_im[t];
    float im = d->osc_re[t] * d->rot_im[t] + d->osc_im[t] * d->rot_re[t];
    float g = 1.5f - 0.5f * (re * re + im * im);      /* keeps the phasor on the unit circle */
    d->osc_re[t] = re * g; d->osc_im[t] = im * g;
}

/* both tones' amplitudes through the filters */
static void tones_fir(struct afsk_demod *d, float x, float *a)
{
    struct afsk_fir *f = d->fir;
    const int nb = f->nbp, nr = f->nrrc, at = f->at;
    f->x[at + nb - 1] = x;
    const float *h = f->x + at;
    /* four sums side by side: a multiply-add's result is not ready for the next one's sum */
    float y0 = 0.0f, y1 = 0.0f, y2 = 0.0f, y3 = 0.0f;
    int j = 0;
    for (; j + 4 <= nb; j += 4) {
        y0 += f->bp[j] * h[j];         y1 += f->bp[j + 1] * h[j + 1];
        y2 += f->bp[j + 2] * h[j + 2]; y3 += f->bp[j + 3] * h[j + 3];
    }
    for (; j < nb; j++) y0 += f->bp[j] * h[j];
    const float y = (y0 + y1) + (y2 + y3);
    float (*z)[4] = f->iq + at, s0 = 0.0f, s1 = 0.0f, s2 = 0.0f, s3 = 0.0f;
    z[nr - 1][0] = y * d->osc_re[0]; z[nr - 1][1] = y * d->osc_im[0];
    z[nr - 1][2] = y * d->osc_re[1]; z[nr - 1][3] = y * d->osc_im[1];
    osc_step(d, 0); osc_step(d, 1);
    for (int k = 0; k < nr; k++) {
        const float c = f->rrc[k];
        s0 += c * z[k][0]; s1 += c * z[k][1]; s2 += c * z[k][2]; s3 += c * z[k][3];
    }
    a[0] = sqrtf(s0 * s0 + s1 * s1);
    a[1] = sqrtf(s2 * s2 + s3 * s3);
    if (++f->at == AFSK_FIR_RUN) {
        memmove(f->x, f->x + AFSK_FIR_RUN, (size_t)(nb - 1) * sizeof f->x[0]);
        memmove(f->iq, f->iq + AFSK_FIR_RUN, (size_t)(nr - 1) * sizeof f->iq[0]);
        f->at = 0;
    }
}

/* one tone's amplitude: mixed to 0 Hz, low-passed, |I + jQ| */
static inline float tone(struct afsk_demod *d, int t, float x)
{
    float i = x * d->osc_re[t], q = x * d->osc_im[t];
    osc_step(d, t);
    i = bq(d->lp, d->z[t][0], i);
    q = bq(d->lp, d->z[t][1], q);
    return sqrtf(i * i + q * q);
}

static inline void tones(struct afsk_demod *d, float x, float *a)
{
    if (d->fir) { tones_fir(d, x, a); return; }
    a[0] = tone(d, 0, x); a[1] = tone(d, 1, x);
}

/* a level change, ago of a bit before this sample: the clock follows it */
static inline void edge(const struct afsk_demod *d, struct afsk_slicer *s, float ago)
{
    float t = s->phase - ago;
    float err = t - floorf(t + 0.5f);                   /* transitions belong at phase 0 */
    s->phase -= d->gain * err;
    s->dcd += ((fabsf(err) < 0.2f ? 1.0f : 0.0f) - s->dcd) * (1.0f / 16.0f);
}

/* behind the filters, with a slicer for every 1.5 dB of twist, the threshold can stay
 * at equal tones: no levels to track and no divide a sample. The bit is read at
 * mid-bit, between this sample and the last (a sample is a tenth of a bit) */
static int slice_fir(const struct afsk_demod *d, struct afsk_slicer *s, float a0, float a1)
{
    const float v = a1 - s->g * a0, was = s->prev;
    const uint8_t lvl = v > 0.0f;                       /* 1 on the higher tone */
    int out = -1;
    s->prev = v;
    s->phase += d->step;
    if (lvl != s->level) {                              /* v and was differ in sign, so v / (v - was) is 0 to 1 */
        edge(d, s, v != was ? d->step * v / (v - was) : 0.0f);
        s->level = lvl;
    }
    if (!s->sampled && s->phase >= 0.5f) {
        float back = (s->phase - 0.5f) / d->step;       /* over 1 when the clock was just moved on */
        if (back > 1.0f) back = 1.0f;
        const uint8_t bit = v - back * (v - was) > 0.0f;
        s->sampled = 1;
        s->dcd -= s->dcd * (1.0f / 256.0f);
        out = bit == s->bit_level;                      /* NRZI: no change is a 1 */
        s->bit_level = bit;
    }
    if (s->phase >= 1.0f) { s->phase -= 1.0f; s->sampled = 0; }
    return out;
}

static int slice(const struct afsk_demod *d, struct afsk_slicer *s, float a0, float a1)
{
    if (d->fir) return slice_fir(d, s, a0, a1);
    a0 *= s->g;
    float den = a0 + a1;
    /* the difference over the sum: -1 to 1 whatever the level; twist only
     * moves the centre, which the slicer's tracked levels follow */
    float v = den > 1e-6f ? (a1 - a0) / den : 0.0f;

    float thr = 0.5f * (s->hi + s->lo);
    uint8_t lvl = v > thr;                              /* 1 on the higher tone */
    int out = -1;
    s->phase += d->step;
    if (lvl != s->level) {
        /* where between the last sample and this one the crossing was */
        float dv = v - s->prev, frac = 0.5f;
        if (dv != 0.0f) frac = (thr - s->prev) / dv;
        if (frac < 0.0f) frac = 0.0f;
        if (frac > 1.0f) frac = 1.0f;
        edge(d, s, (1.0f - frac) * d->step);
        s->level = lvl;
    }
    s->prev = v;
    if (!s->sampled && s->phase >= 0.5f) {
        s->sampled = 1;
        /* the levels learn only from the second bit of a run: a lone bit
         * never reaches full deviation, and the preamble's flags are mostly
         * lone bits of one tone, which would pull the threshold over */
        bool locked = s->dcd > 0.6f;
        if (locked && lvl == s->bit_level && fabsf(v - thr) > 0.3f && fabsf(v) < 2.0f) {
            if (lvl) s->hi += (v - s->hi) * (1.0f / 16.0f);
            else     s->lo += (v - s->lo) * (1.0f / 16.0f);
        } else if (!locked) {                           /* no signal: back to the nominal levels */
            s->hi += (1.0f - s->hi) * (1.0f / 32.0f);
            s->lo += (-1.0f - s->lo) * (1.0f / 32.0f);
        }
        if (s->hi > 3.0f) s->hi = 3.0f;
        if (s->hi < -0.6f) s->hi = -0.6f;
        if (s->lo < -3.0f) s->lo = -3.0f;
        if (s->lo > 0.6f) s->lo = 0.6f;
        if (s->hi - s->lo < 0.8f) {
            float mid = 0.5f * (s->hi + s->lo);
            s->hi = mid + 0.4f; s->lo = mid - 0.4f;
        }
        s->dcd -= s->dcd * (1.0f / 256.0f);
        out = lvl == s->bit_level;                      /* NRZI: no change is a 1 */
        s->bit_level = lvl;
    }
    if (s->phase >= 1.0f) { s->phase -= 1.0f; s->sampled = 0; }
    return out;
}

int afsk_demod_feed(struct afsk_demod *d, float x)
{
    float a[2];
    tones(d, x, a);
    return slice(d, &d->s[0], a[0], a[1]);
}

unsigned afsk_demod_feed_n(struct afsk_demod *d, float x, int *bits)
{
    float a[2];
    tones(d, x, a);
    for (unsigned k = 0; k < d->n; k++) bits[k] = slice(d, &d->s[k], a[0], a[1]);
    return d->n;
}

bool afsk_demod_dcd(const struct afsk_demod *d)
{
    for (unsigned k = 0; k < d->n; k++)
        if (d->s[k].dcd > 0.6f) return true;
    return false;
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
