/* PSK31 receive: see textrx.h */
#include <math.h>
#include <string.h>
#include "textrx.h"
/* a second and a half's averages, a symbol at a time */
#define Q_RATE 0.02f                    /* how clean the symbols are */
#define Q_PRINT 0.73f                   /* noise averages 0.64; a signal at the edge of reading 0.75 */
#define TIME_RATE 0.02f                 /* where the symbol's middle is */
#define TURN_RATE 0.02f                 /* what the signal is off frequency */
/* the end of an over: each symbol's turn (its part along none or a half) against its size, or the size of the symbols before
 * when that is more; summed as far as it runs under END_LEVEL of that share's own average; at END_RUN the signal has gone */
#define END_LEVEL 0.85f
#define END_RUN 2.0f
#define END_SIZE 0.5f                   /* this much of the size of the symbols before, where the turn is unclear: a fade is no end */
#define END_BITS 1u                     /* a character's last bits may come this long after it */
#define END_WAIT 40u                    /* symbols: longer than a character waits */
#define END_OPEN 0.76f
#define END_AGAIN 0.62f                 /* q then starts from here, under noise's own */
/* the best path: how late it is read, and what a rarer thing costs, in clear bits */
#define LOOK_BACK 32u                   /* bits: 1 s at PSK31 */
#define COST_PRINTED 0.4f               /* a capital, a figure or a sign against a small letter or a space */
#define COST_OTHER 2.5f                 /* a control character or one over 126 */
#define COST_IDLE 0.2f                  /* an idle bit */
#define COST_CARRIER 5.0f               /* the start of a steady carrier */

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
static float TURN[PSKRX_FFT / 2u][2];   /* the FFT's turns: cos and -sin of half a circle's 128 parts */
static uint8_t LEN[256];                /* each varicode's bits, 12 at most, and 16 times its cost: 0 none, 1 printed, 2 other */

static float rate(const struct pskrx *d) { return (float)TEXTRX_FS / (float)d->dec; }
static void tune(struct pskrx *d, float f)
{
    if (f > d->f0 + PSKRX_AFC_SPAN) f = d->f0 + PSKRX_AFC_SPAN;
    if (f < d->f0 - PSKRX_AFC_SPAN) f = d->f0 - PSKRX_AFC_SPAN;
    d->f = f;
    textrx_nco_set(&d->nco, f, (float)TEXTRX_FS);
    textrx_nco_set(&d->back, 2.0f * (f - d->f0), rate(d));
}

void pskrx_set_freq(struct pskrx *d, float hz)
{
    d->f0 = hz; d->zn = 0; d->work = 0; d->pwr = 0.0f; d->blocks = 0;
    tune(d, hz);
}

void pskrx_init(struct pskrx *d, float hz, textrx_char_cb out, void *user)
{
    memset(d, 0, sizeof *d);
    d->out = out; d->user = user;
    d->q = 0.64f;                       /* as in noise, so a short first over opens it in time */
    d->dec = PSKRX_DEC;
    pskrx_set_freq(d, hz);
    if (TAP[0] == 0.0f) for (unsigned c = 0; c < 256u; c++) {
        uint8_t l = (c >= 'a' && c <= 'z') || c == ' ' ? 0u : (c >= ' ' && c < 127) || c == '\n' || c == '\r' ? 16u : 32u;
        for (uint16_t v = pskrx_varicode[c]; v; v >>= 1) l++;
        LEN[c] = l;
    }
    if (TAP[0] == 0.0f) for (unsigned k = 0; k < PSKRX_FFT / 2u; k++) { const float a = 3.14159265f * 2.0f / (float)PSKRX_FFT * (float)k; TURN[k][0] = cosf(a); TURN[k][1] = -sinf(a); }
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
    pskrx_set_freq(d, d->f0);
}

float pskrx_freq(const struct pskrx *d) { return d->f; }
bool pskrx_dcd(const struct pskrx *d) { return d->q > Q_PRINT; }

/* What was sent. A bit is a symbol's turn: none a 1, a half turn a 0; a character is its varicode and "00". The path of
 * characters and idle bits that explains all the bits best is kept, as in RTTY: so a bit heard wrong is put right when
 * the character it makes does not exist, and a false "00" does not cut one in two. Characters come out LOOK_BACK bits late.
 * The work runs in the audio interrupt, so a bit's is spread over the six samples (at 8 a symbol) before the next bit can
 * come: first the sums of every pattern of six bits, so a character costs two of them; then the characters; then the look back. */
#define X(back) d->x[(n - (back)) & 15u]
#define S(back) d->s[(n - (back)) % PSKRX_BACK]
static void bit(struct pskrx *d, float x)
{
    const uint32_t n = d->n;
    X(0) = x;
    float top = S(1) - x - COST_IDLE; uint8_t how = 0;                /* an idle bit */
    /* a steady carrier, as at the end of a sending: dear to start, cheap to stay in */
    if (d->crun && d->crun < 250u && d->carr > S(1) - COST_CARRIER) { d->carr += x - 0.1f; d->crun++; } else { d->carr = S(1) - COST_CARRIER + x; d->crun = 1; }
    d->run[n % PSKRX_BACK] = d->crun;
    if (d->carr > top) { top = d->carr; how = 1; }
    d->top = top; d->best = how; d->step = 1;
}

/* the sums of every pattern of the six bits from X(from) back, a 1 (+) or a 0 (-), the last bit the pattern's lowest: all[w]
 * with the zeros above the pattern's highest 1, high[w] without them */
static void sums(const struct pskrx *d, uint32_t n, unsigned from, float all[64], float high[64])
{
    all[0] = high[0] = 0.0f;
    for (unsigned k = 0; k < 6u; k++) {
        const float x = X(from + k); const unsigned m = 1u << k;
        for (unsigned w = 0; w < m; w++) { const float v = all[w]; high[m + w] = all[m + w] = v + x; all[w] = v - x; }
    }
}

/* back along the path from bit n, and out with the characters up to bit old */
static void print(struct pskrx *d, uint32_t n, uint32_t old)
{
    uint32_t p = n; char out[12]; unsigned k = 0;
    while ((int32_t)(p - d->done) > 0 && n - p < PSKRX_BACK - 16u) {
        const uint8_t c = d->how[p % PSKRX_BACK];
        if (c < 2u) { p -= c ? d->run[p % PSKRX_BACK] : 1u; continue; }
        if (p <= old && k < sizeof out && (d->over ? (int32_t)(p - d->end) <= (int32_t)END_BITS : pskrx_dcd(d))) out[k++] = (char)c;
        p -= (LEN[c] & 15u) + 2u;
    }
    d->done = old;
    while (k) d->out(d->user, out[--k]);
}

static void bit_step(struct pskrx *d)
{
    const uint32_t n = d->n;
    const unsigned st = d->step++;
    if (st == 1u) { float all[64]; sums(d, n, 2, d->lo, d->low); sums(d, n, 8, all, d->hi6); return; }
    if (st < 6u) {
        static const float cost[3] = { 0.0f, COST_PRINTED, COST_OTHER };
        const unsigned a = 64u * (st - 2u) + (st == 2u ? 2u : 0u), b = 64u * (st - 1u);
        if (n < 16u) return;
        /* what a character starts from, by its length and cost: LEN's index */
        const float last = X(0) + X(1); float start[48];
        for (unsigned l = 0; l < 13u; l++) for (unsigned k = 0; k < 3u; k++) start[l + 16u * k] = S(l + 2u) - last - cost[k];
        float top = d->top; uint8_t how = d->best;
        for (unsigned c = a; c < b; c++) {
            const unsigned w = pskrx_varicode[c];
            const float v = start[LEN[c]] + (w < 64u ? d->low[w] : d->lo[w & 63u] + d->hi6[w >> 6]);
            if (v > top) { top = v; how = (uint8_t)c; }
        }
        d->top = top; d->best = how;
        return;
    }
    const float top = d->top;
    S(0) = top; d->how[n % PSKRX_BACK] = d->best;
    d->n++; d->step = 0;
    if (n % PSKRX_BACK == 0u) { for (unsigned i = 0; i < PSKRX_BACK; i++) d->s[i] -= top; d->carr -= top; return; }
    if ((n & 3u) == 2u && n >= 16u + LOOK_BACK) print(d, n, n - LOOK_BACK);
}
#undef X
#undef S

static void symbol(struct pskrx *d, float yi, float yq)
{
    const float di = yi * d->pi + yq * d->pq, dq = yq * d->pi - yi * d->pq, mag = sqrtf(di * di + dq * dq) + 1e-30f;
    d->pi = yi; d->pq = yq;
    d->q += Q_RATE * (fabsf(di) / mag - d->q);
    /* has the signal gone? q takes 2 s to say so; this takes less than a character waits, so noise's are not printed */
    if (!pskrx_dcd(d)) { if (d->gone > 0.0f) d->over = true; d->gone = 0.0f; d->part = 0.85f; if (!d->over) d->end = d->n; }
    /* q wavers about its limit after a short over: what came after the end stays unprinted until a signal is sure */
    else if (d->over && (d->n - d->end < END_WAIT || d->q < END_OPEN)) d->gone = 0.0f;
    else {
        const float is = fabsf(di), part = is / (is > 0.9f * mag ? mag : fmaxf(mag, END_SIZE * d->lev + 1e-30f));
        d->over = false;
        d->gone += END_LEVEL * d->part - part;
        d->part += Q_RATE * (part - d->part);
        if (d->gone <= 0.0f) { d->gone = 0.0f; d->end = d->n; }
        else if (d->gone > END_RUN) { d->over = true; d->q = END_AGAIN; d->gone = 0.0f; }
    }
    d->lev += (d->n < 20u ? 0.2f : 0.05f) * (fminf(mag, 4.0f * d->lev + (d->n ? 0.0f : mag)) - d->lev);
    /* what the signal still turns a symbol, the data's half turns doubled away: a slow loop takes it out */
    d->ri += TURN_RATE * ((di * di - dq * dq) / mag - d->ri); d->rq += TURN_RATE * (2.0f * di * dq / mag - d->rq);
    if ((d->n & 7u) == 0u) {
        const float off = 0.5f * atan2f(d->rq, d->ri), by = TURN_RATE * 4.0f * off;   /* radians a symbol; a part of it now */
        tune(d, d->f + by * rate(d) / (float)PSKRX_SPS / 6.28318531f);
        const float c = cosf(2.0f * by), s = sinf(2.0f * by), ri = d->ri;
        d->ri = ri * c + d->rq * s; d->rq = d->rq * c - ri * s;
    }
    bit(d, fmaxf(-1.5f, fminf(1.5f, di / (d->lev + 1e-30f))));
}

/* the squared signal has a line at twice the offset: BPSK's half turns go. While one block of it fills, the one before
 * goes through an FFT, a part of a stage a call, then its lines, averaged over about 3 blocks; a line that stands out moves
 * the tuning, unless what is being read is it */
#define PART 32u                        /* butterflies a call */
#define LINES 16u                       /* lines a call */
static uint8_t rev(uint8_t b)
{
    b = (uint8_t)(b >> 4 | b << 4); b = (uint8_t)((b & 0xCCu) >> 2 | (b & 0x33u) << 2);
    return (uint8_t)((b & 0xAAu) >> 1 | (b & 0x55u) << 1);
}
/* a part of the FFT, decimation in frequency: spans 128, 64 .. 1 */
static void fft_part(float (*z)[2], unsigned part)
{
    const unsigned st = part / (128u / PART), h = 128u >> st, each = 1u << st, at = part % (128u / PART) * PART;
    unsigned j = at >> st, g = at & (each - 1u);
    for (unsigned k = 0; k < PART; k++) {
        const float c = TURN[j << st][0], w = TURN[j << st][1];
        float *u = z[j + 2u * h * g], *v = u + 2u * h; const float r = u[0] - v[0], t = u[1] - v[1];
        u[0] += v[0]; u[1] += v[1]; v[0] = r * c - t * w; v[1] = r * w + t * c;
        if (++g == each) { g = 0; j++; }
    }
}
static void search(struct pskrx *d, float i, float q)
{
    const float a = i * i - q * q, b = 2.0f * i * q;
    float *in = d->z[d->fill][d->zn];
    in[0] = a * d->back.c - b * d->back.s; in[1] = a * d->back.s + b * d->back.c;
    d->pwr += a * a + b * b;
    if (++d->zn >= PSKRX_FFT) { d->zn = 0; d->fill ^= 1u; d->all = d->pwr * (float)PSKRX_FFT + 1e-30f; d->pwr = 0.0f; d->work = 1; return; }
    if (!d->work || d->step) return;                              /* a step of the characters is enough for one call */
    float (*z)[2] = d->z[d->fill ^ 1u];
    const unsigned part = d->work++ - 1u, ffts = 8u * 128u / PART;
    if (part < ffts) { fft_part(z, part); return; }
    const float hz = 0.5f * rate(d) / (float)PSKRX_FFT;           /* a bin, of the signal's own offset */
    int half = (int)(PSKRX_AFC_SPAN / hz + 0.5f);
    if (half > (int)PSKRX_BINS / 2 - 1) half = (int)PSKRX_BINS / 2 - 1;
    if (part == ffts) { if (d->blocks < 3u) d->blocks++; d->sum = 0.0f; d->most = 0; }
    const float g = 1.0f / (float)d->blocks;
    #define Z(m) z[rev((uint8_t)(m))]
    int m = (int)((part - ffts) * LINES) - half, to = m + (int)LINES;
    float mean = d->sum; int top = d->most;
    for (; m < to && m <= half; m++) {                            /* a Hann window, as sums of neighbours */
        const float *z0 = Z(m), *z1 = Z(m - 1), *z2 = Z(m + 1);
        const float r = z0[0] - 0.5f * (z1[0] + z2[0]), t = z0[1] - 0.5f * (z1[1] + z2[1]);
        float *p = &d->pw[m + half];
        *p += g * ((r * r + t * t) * (float)PSKRX_FFT / d->all - *p);
        mean += *p;
        if (*p > d->pw[top + half]) top = m;
    }
    #undef Z
    d->sum = mean; d->most = (int16_t)top;
    if (m <= half) return;
    d->work = 0;
    mean /= (float)(2 * half + 1);
    static const float over[4] = { 0, 10.0f, 6.0f, 4.5f };
    const float pk = d->pw[top + half];
    if (pk < over[d->blocks] * mean) return;
    float f = (float)top;
    if (top > -half && top < half) { const float l = d->pw[top + half - 1], u = d->pw[top + half + 1]; f += 0.5f * (l - u) / (l - 2.0f * pk + u - 1e-30f); }
    f = d->f0 + f * hz;
    if (fabsf(f - d->f) < 5.0f * hz) return;                      /* the loop in symbol() has it */
    int at = (int)lrintf((d->f - d->f0) / hz);
    if (at > half) at = half;
    if (at < -half) at = -half;
    if (pskrx_dcd(d) && d->pw[at + half] > 0.5f * pk) return;
    tune(d, f); d->ri = d->rq = 0.0f;                             /* key: afc */
}

/* one sample at 250 Hz */
static void slow(struct pskrx *d, float i, float q)
{
    if (d->step) bit_step(d);           /* done by the sixth sample after its bit: the next is not earlier */
    textrx_nco_step(&d->back);
    search(d, i, q);
    /* the matched filter */
    d->hi[d->hp] = i; d->hq[d->hp] = q;
    d->hp = (uint8_t)((d->hp + 1u) % PSKRX_TAPS);
    float yi = 0.0f, yq = 0.0f;
    for (unsigned n = 0; n < PSKRX_TAPS; n++) {
        const unsigned k = (d->hp + n) % PSKRX_TAPS;
        yi += TAP[n] * d->hi[k]; yq += TAP[n] * d->hq[k];
    }
    /* timing: the symbol's middle is where the energy peaks (PSK31 dips to nothing at a turn), averaged over about a second */
    static const float C8[8] = { 1.0f, 0.70710678f, 0.0f, -0.70710678f, -1.0f, -0.70710678f, 0.0f, 0.70710678f };
    const float e = yi * yi + yq * yq;
    d->ti += TIME_RATE / 8.0f * (e * C8[d->ph] - d->ti); d->tq += TIME_RATE / 8.0f * (e * C8[(d->ph + 6u) & 7u] - d->tq);
    if (d->since < 255u) d->since++;
    if (d->ph == d->slot && d->since >= 6u) {
        symbol(d, yi, yq);
        d->since = 0;
        /* the decision moves a phase toward the peak when it is over 0.7 of a phase away: a symbol every 7 to 9 samples */
        const float to = d->ti * C8[d->slot] + d->tq * C8[(d->slot + 6u) & 7u], side = d->tq * C8[d->slot] - d->ti * C8[(d->slot + 6u) & 7u];
        if (fabsf(side) > 0.61f * to) d->slot = (uint8_t)((d->slot + (side > 0.0f ? 1u : 7u)) & 7u);   /* key: timing */
    }
    d->ph = (uint8_t)((d->ph + 1u) % PSKRX_SPS);
}

/* what still waits, printed at once: before a transmission */
void pskrx_flush(struct pskrx *d)
{
    if (d->n > 16u + LOOK_BACK) print(d, d->n - 1u, d->n - 1u);
}

void pskrx_feed(struct pskrx *d, const float *x, size_t n)
{
    for (size_t j = 0; j < n; j++) {
        const float a = textrx_sane(x[j]);
        d->ai += a * d->nco.c; d->aq -= a * d->nco.s;
        textrx_nco_step(&d->nco);
        if (++d->k >= d->dec) { slow(d, d->ai, d->aq); d->ai = d->aq = 0.0f; d->k = 0; }
    }
}
