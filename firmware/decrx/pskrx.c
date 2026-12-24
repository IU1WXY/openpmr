/* PSK31 receive: see textrx.h */
#include <math.h>
#include <string.h>
#include "textrx.h"
/* a second and a half's averages, a symbol at a time */
#define Q_RATE 0.02f                    /* how clean the symbols are */
#define Q_PRINT 0.73f                   /* noise averages 0.64; a signal at the edge of reading 0.75 */
#define TIME_RATE 0.02f                 /* where the symbol's middle is */
#define TURN_RATE 0.02f                 /* what the signal is off frequency */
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
static uint8_t LEN[256];                /* each varicode's bits */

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
    d->f0 = hz; d->zn = 0; d->blocks = 0;
    tune(d, hz);
}

void pskrx_init(struct pskrx *d, float hz, textrx_char_cb out, void *user)
{
    memset(d, 0, sizeof *d);
    d->out = out; d->user = user;
    d->dec = PSKRX_DEC;
    pskrx_set_freq(d, hz);
    if (TAP[0] == 0.0f) for (unsigned c = 0; c < 256u; c++) { uint8_t l = 0; for (uint16_t v = pskrx_varicode[c]; v; v >>= 1) l++; LEN[c] = l; }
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
 * the character it makes does not exist, and a false "00" does not cut one in two. Characters come out LOOK_BACK bits late. */
static void bits(struct pskrx *d, float x)
{
    const uint32_t n = d->n++;
    #define X(back) d->x[(n - (back)) & 15u]
    #define S(back) d->s[(n - (back)) % PSKRX_BACK]
    X(0) = x;
    float top = S(1) - x - COST_IDLE; uint8_t how = 0;                /* an idle bit */
    /* a steady carrier, as at the end of a sending: dear to start, cheap to stay in */
    if (d->crun && d->crun < 250u && d->carr > S(1) - COST_CARRIER) { d->carr += x - 0.1f; d->crun++; } else { d->carr = S(1) - COST_CARRIER + x; d->crun = 1; }
    d->run[n % PSKRX_BACK] = d->crun;
    if (d->carr > top) { top = d->carr; how = 1; }
    if (n >= 16u) for (unsigned c = 2; c < 256u; c++) {
        const unsigned l = LEN[c];
        float v = S(l + 2u) - X(0) - X(1);
        uint16_t w = pskrx_varicode[c];
        for (unsigned i = 2; i < l + 2u; i++, w >>= 1) v += w & 1u ? X(i) : -X(i);
        v -= (c >= 'a' && c <= 'z') || c == ' ' ? 0.0f : (c >= ' ' && c < 127) || c == '\n' || c == '\r' ? COST_PRINTED : COST_OTHER;
        if (v > top) { top = v; how = (uint8_t)c; }
    }
    S(0) = top; d->how[n % PSKRX_BACK] = how;
    if (n % PSKRX_BACK == 0u) { for (unsigned i = 0; i < PSKRX_BACK; i++) d->s[i] -= top; d->carr -= top; }
    if ((n & 3u) || n < 16u + LOOK_BACK) return;
    const uint32_t old = n - LOOK_BACK;
    uint32_t p = n; char out[12]; unsigned k = 0;
    while ((int32_t)(p - d->done) > 0 && n - p < PSKRX_BACK - 16u) {
        const uint8_t c = d->how[p % PSKRX_BACK];
        if (c < 2u) { p -= c ? d->run[p % PSKRX_BACK] : 1u; continue; }
        if (p <= old && k < sizeof out) out[k++] = (char)c;
        p -= LEN[c] + 2u;
    }
    d->done = old;
    if (pskrx_dcd(d)) while (k) d->out(d->user, out[--k]);
    #undef X
    #undef S
}

static void symbol(struct pskrx *d, float yi, float yq)
{
    const float di = yi * d->pi + yq * d->pq, dq = yq * d->pi - yi * d->pq, mag = sqrtf(di * di + dq * dq) + 1e-30f;
    d->pi = yi; d->pq = yq;
    d->q += Q_RATE * (fabsf(di) / mag - d->q);
    d->lev += (d->n < 20u ? 0.2f : 0.05f) * (fminf(mag, 4.0f * d->lev + (d->n ? 0.0f : mag)) - d->lev);
    /* what the signal still turns a symbol, the data's half turns doubled away: a slow loop takes it out */
    d->ri += TURN_RATE * ((di * di - dq * dq) / mag - d->ri); d->rq += TURN_RATE * (2.0f * di * dq / mag - d->rq);
    if ((d->n & 7u) == 0u) {
        const float off = 0.5f * atan2f(d->rq, d->ri), by = TURN_RATE * 4.0f * off;   /* radians a symbol; a part of it now */
        tune(d, d->f + by * rate(d) / (float)PSKRX_SPS / 6.28318531f);
        const float c = cosf(2.0f * by), s = sinf(2.0f * by), ri = d->ri;
        d->ri = ri * c + d->rq * s; d->rq = d->rq * c - ri * s;
    }
    bits(d, fmaxf(-1.5f, fminf(1.5f, di / (d->lev + 1e-30f))));
}

/* the squared signal has a line at twice the offset: BPSK's half turns go. One stage of the block's FFT a call, then its
 * lines, averaged over about 3 blocks; a line that stands out moves the tuning, unless what is being read is it */
static uint8_t rev(uint8_t b)
{
    b = (uint8_t)(b >> 4 | b << 4); b = (uint8_t)((b & 0xCCu) >> 2 | (b & 0x33u) << 2);
    return (uint8_t)((b & 0xAAu) >> 1 | (b & 0x55u) << 1);
}
static void search(struct pskrx *d, float i, float q)
{
    const float a = i * i - q * q, b = 2.0f * i * q;
    if (d->zn < PSKRX_FFT) {
        d->z[d->zn][0] = a * d->back.c - b * d->back.s; d->z[d->zn][1] = a * d->back.s + b * d->back.c;
        d->zn++;
        return;
    }
    const unsigned st = d->zn++ - PSKRX_FFT;
    if (st < 8u) {                      /* decimation in frequency: spans 128, 64 .. 1 */
        const unsigned h = 128u >> st; const float w = -3.14159265f / (float)h, wc = cosf(w), ws = sinf(w);
        float c = 1.0f, s = 0.0f;
        for (unsigned j = 0; j < h; j++) {
            for (unsigned m = j; m < PSKRX_FFT; m += 2u * h) {
                float *u = d->z[m], *v = d->z[m + h]; const float r = u[0] - v[0], t = u[1] - v[1];
                u[0] += v[0]; u[1] += v[1]; v[0] = r * c - t * s; v[1] = r * s + t * c;
            }
            const float n = c * wc - s * ws; s = s * wc + c * ws; c = n;
        }
        return;
    }
    d->zn = 0;
    const float hz = 0.5f * rate(d) / (float)PSKRX_FFT;           /* a bin, of the signal's own offset */
    int half = (int)(PSKRX_AFC_SPAN / hz + 0.5f);
    if (half > (int)PSKRX_BINS / 2 - 1) half = (int)PSKRX_BINS / 2 - 1;
    if (d->blocks < 3u) d->blocks++;
    const float g = 1.0f / (float)d->blocks;
    float all = 1e-30f;
    for (unsigned m = 0; m < PSKRX_FFT; m++) all += d->z[m][0] * d->z[m][0] + d->z[m][1] * d->z[m][1];
    #define Z(m) d->z[rev((uint8_t)(m))]
    int top = 0; float mean = 0.0f;
    for (int m = -half; m <= half; m++) {                         /* a Hann window, as sums of neighbours */
        const float *z0 = Z(m), *z1 = Z(m - 1), *z2 = Z(m + 1);
        const float r = z0[0] - 0.5f * (z1[0] + z2[0]), t = z0[1] - 0.5f * (z1[1] + z2[1]);
        float *p = &d->pw[m + half];
        *p += g * ((r * r + t * t) * (float)PSKRX_FFT / all - *p);
        mean += *p;
        if (*p > d->pw[top + half]) top = m;
    }
    #undef Z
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

void pskrx_feed(struct pskrx *d, const float *x, size_t n)
{
    for (size_t j = 0; j < n; j++) {
        d->ai += x[j] * d->nco.c; d->aq -= x[j] * d->nco.s;
        textrx_nco_step(&d->nco);
        if (++d->k >= d->dec) { slow(d, d->ai, d->aq); d->ai = d->aq = 0.0f; d->k = 0; }
    }
}
