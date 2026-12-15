/* PSK31 receive: see textrx.h */
#include <math.h>
#include <string.h>
#include "textrx.h"

const uint16_t pskrx_varicode[256] = {
#include "varicode.inc"
};

char pskrx_varichar(uint16_t code)
{
    for (unsigned i = 0; i < 256u; i++) if (pskrx_varicode[i] == code) return (char)i;
    return '\0';
}

/* the matched filter: PSK31's pulse, a cos² two symbols long */
static float TAP[PSKRX_TAPS];

void pskrx_set_freq(struct pskrx *d, float hz)
{
    d->f0 = d->f = hz;
    textrx_nco_set(&d->nco, hz, (float)TEXTRX_FS);
}

void pskrx_init(struct pskrx *d, float hz, textrx_char_cb out, void *user)
{
    memset(d, 0, sizeof *d);
    d->out = out; d->user = user;
    pskrx_set_freq(d, hz);
    d->dec = PSKRX_DEC;
    if (TAP[0] == 0.0f)
        for (unsigned n = 0; n < PSKRX_TAPS; n++) { const float s = sinf(3.14159265f * ((float)n + 0.5f) / (float)PSKRX_TAPS); TAP[n] = s * s; }
}

void pskrx_set_baud(struct pskrx *d, float baud)
{
    float k = (float)TEXTRX_FS / ((float)PSKRX_SPS * baud) + 0.5f;
    if (k < 1.0f) k = 1.0f;
    if (k > 240.0f) k = 240.0f;
    d->dec = (uint8_t)k;                                          /* key: baud */
    d->ai = d->aq = 0.0f; d->k = 0;
}

float pskrx_freq(const struct pskrx *d) { return d->f; }
bool pskrx_dcd(const struct pskrx *d) { return d->q > 0.8f; }

static void symbol(struct pskrx *d, float yi, float yq)
{
    const float di = yi * d->pi + yq * d->pq, dq = yq * d->pi - yi * d->pq;
    d->pi = yi; d->pq = yq;
    const float mag = sqrtf(di * di + dq * dq);
    if (mag > 0.0f) d->q += 0.1f * (fabsf(di) / mag - d->q);
    const uint8_t bit = di > 0.0f;                                /* no turn: 1, a turn: 0 */
    if (!bit && !d->last && d->word) {                            /* "00": the character's end */
        const char c = pskrx_varichar((uint16_t)(d->word >> 1));
        if (c && pskrx_dcd(d)) d->out(d->user, c);
        d->word = 0;
    } else {
        d->word = (uint16_t)((d->word << 1) | bit);
        if (d->word & 0x8000u) d->word = 0;                       /* longer than any code: noise */
    }
    d->last = bit;
}

/* one sample at 250 Hz */
static void slow(struct pskrx *d, float i, float q)
{
    /* AFC: squared, BPSK's turns go; the lag product's angle is twice the offset's step */
    const float s2i = i * i - q * q, s2q = 2.0f * i * q;
    d->ri += 0.02f * ((s2i * d->s2i + s2q * d->s2q) - d->ri);
    d->rq += 0.02f * ((s2q * d->s2i - s2i * d->s2q) - d->rq);
    d->pw += 0.02f * ((s2i * s2i + s2q * s2q) - d->pw);
    d->s2i = s2i; d->s2q = s2q;
    if (d->pw > 0.0f && d->ri * d->ri + d->rq * d->rq > 0.04f * d->pw * d->pw) {
        const float off = atan2f(d->rq, d->ri) * ((float)TEXTRX_FS / (float)d->dec / 12.5663706f);
        float f = d->f + 0.01f * off;                             /* key: afc */
        if (f > d->f0 + PSKRX_AFC_SPAN) f = d->f0 + PSKRX_AFC_SPAN;
        if (f < d->f0 - PSKRX_AFC_SPAN) f = d->f0 - PSKRX_AFC_SPAN;
        if (fabsf(f - d->f) > 0.01f) { d->f = f; textrx_nco_set(&d->nco, f, (float)TEXTRX_FS); }
    }
    /* the matched filter */
    d->hi[d->hp] = i; d->hq[d->hp] = q;
    d->hp = (uint8_t)((d->hp + 1u) % PSKRX_TAPS);
    float yi = 0.0f, yq = 0.0f;
    for (unsigned n = 0; n < PSKRX_TAPS; n++) {
        const unsigned k = (d->hp + n) % PSKRX_TAPS;
        yi += TAP[n] * d->hi[k]; yq += TAP[n] * d->hq[k];
    }
    /* timing: the symbol's middle is the phase with the most energy (PSK31 dips to nothing at a turn) */
    const float e = yi * yi + yq * yq;
    d->en[d->ph] += 0.05f * (e - d->en[d->ph]);
    if (d->since < 255u) d->since++;
    if (d->ph == d->slot && d->since >= 6u) {
        symbol(d, yi, yq);
        d->since = 0;
        /* the decision moves a phase toward the strongest when that is clearly stronger: a symbol every 7 to 9 samples */
        uint8_t best = 0;
        for (uint8_t n = 1; n < PSKRX_SPS; n++) if (d->en[n] > d->en[best]) best = n;
        if (d->en[best] > 1.05f * d->en[d->slot]) {
            const uint8_t ahead = (uint8_t)((best - d->slot + PSKRX_SPS) % PSKRX_SPS);
            d->slot = (uint8_t)((d->slot + (ahead <= PSKRX_SPS / 2u ? 1u : PSKRX_SPS - 1u)) % PSKRX_SPS);   /* key: timing */
        }
    }
    d->ph = (uint8_t)((d->ph + 1u) % PSKRX_SPS);
}

void pskrx_feed(struct pskrx *d, const float *x, size_t n)
{
    for (size_t j = 0; j < n; j++) {
        d->ai += x[j] * d->nco.c; d->aq -= x[j] * d->nco.s;
        textrx_nco_step(&d->nco);
        if (++d->k >= d->dec) { slow(d, d->ai, d->aq); d->ai = d->aq = 0.0f; d->k = 0; }
    }
}
