/* PSK31 receive: see textrx.h */
#include <math.h>
#include <string.h>
#include "textrx.h"
/* a second and a half's averages, a symbol at a time */
#define Q_RATE 0.02f                    /* how clean the symbols are */
#define Q_PRINT 0.73f                   /* noise averages 0.64; a signal at the edge of reading 0.75 */
#define SURE 0.90f                      /* a strong signal's; and how well its last few turns agree, squared: a short over is through before q says it */
#define TIME_RATE 0.02f                 /* where the symbol's middle is */
#define TURN_RATE 0.02f                 /* what the signal is off frequency */
/* the end of an over: each symbol's turn (its part along none or a half) against its size, or the size of the symbols before
 * when that is more; summed as far as it runs under END_LEVEL of that share's own average; at END_RUN the signal has gone */
#define END_LEVEL 0.85f
#define END_RUN 2.0f
#define END_SIZE 0.5f                   /* this much of the size of the symbols before, where the turn is unclear: a fade is no end */
#define END_BITS 4u                     /* a character's last bits may come this long after it */
/* the dial turned, or a station that drifts: a quicker loop beside the slow one, over some 4 symbols, for a signal whose turns
 * agree with each other this well and that is this far off */
#define QUICK_RATE 0.25f
#define QUICK_SURE 0.8f
#define QUICK_FROM 0.15f                /* radians a symbol: 0.75 Hz at PSK31 */
#define QUICK_STEP 0.4f                 /* the part of it taken out a symbol */
#define QUICK_LOST 0.8f                 /* this far off it may be a half turn more: the search has to say */
#define QUICK_END 6u                    /* symbols: an end seen this lately was the step, not the signal's */
#define END_AGAIN 0.62f                 /* q then starts from here, under noise's own */
#define END_CLEAR 0.9f                  /* a character about the end is printed at once when its bits are this clean, */
#define END_GOOD 0.5f                   /* or this share of a full bit's size */
/* or was it a fade? What is read after the end waits; the turns' share of the size, summed as far as it runs over BACK_LEVEL,
 * says at BACK_RUN that the signal is back (or q does, for another station), and it is printed. If not it is dropped */
#define BACK_LEVEL 0.77f
#define BACK_RUN 2.0f
#define BACK_SIZE 0.15f                 /* a symbol under this share of the size before the end is no sign of it */
#define BACK_OPEN 0.76f
#define BACK_RATE 0.005f                /* its timing, a sample at a time: 25 symbols */
#define BACK_WAIT 64u                   /* symbols after the end: 2 s at PSK31 */
/* after a station this clean, shares under GAP_LEVEL on average until it is back are the wait for the next one, not a fade */
#define GAP_AFTER 0.95f
#define GAP_LEVEL 0.80f
#define START_IDLE 4                    /* a station idles first: a character that begins within this many bits of its start is noise's */
#define START_LEVEL 0.80f               /* where a signal started, by the same sum: a character from before it is noise's */
#define RELEASE 4u                      /* characters printed in one go: as many as four symbols can bring, and more */
/* the best path: how late it is read, and what a rarer thing costs, in clear bits */
#define LOOK_BACK 32u                   /* bits: 1 s at PSK31 */
#define COST_PRINTED 0.4f               /* a capital, a figure or a sign against a small letter or a space */
#define COST_OTHER 2.5f                 /* a control character or one over 126 */
#define COST_IDLE 0.2f                  /* an idle bit */
#define COST_CARRIER 5.0f               /* the start of a steady carrier */
#define COST_AFTER 1.0f                 /* a character straight out of one, with no 00 between: the carrier's end read as p */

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

static const float C8[8] = { 1.0f, 0.70710678f, 0.0f, -0.70710678f, -1.0f, -0.70710678f, 0.0f, 0.70710678f };   /* an eighth of a turn a step */
static float rate(const struct pskrx *d) { return (float)TEXTRX_FS / (float)d->dec; }
static void tune(struct pskrx *d, float f)
{
    if (f > d->f0 + PSKRX_AFC_SPAN) f = d->f0 + PSKRX_AFC_SPAN;
    if (f < d->f0 - PSKRX_AFC_SPAN) f = d->f0 - PSKRX_AFC_SPAN;
    d->f = f;
    textrx_nco_set(&d->nco, f, (float)TEXTRX_FS);
    textrx_nco_set(&d->back, f - d->f0, rate(d));
    textrx_nco_set(&d->fwd, d->f0 - f, rate(d));
}

#define GO_BACK 640u                    /* samples the decoder goes back, at most: two of the search's blocks and half a second. More is only noise, and costs letters */
#define TIME_NEAR 0.17f                 /* the cosine of 1.8 samples of 8: at 1.5 a block's noise passed for another station once in 800 short overs at 0 dB */
#define TIME_CLEAR 0.12f                /* a block's own timing counts from this share of its power */
#define SURE_TIME 0.85f                 /* symbols cleaner than this are read at the right place */
#define FAR(from) (d->wr - (from) > GO_BACK ? d->wr - GO_BACK : (from))
/* a timing, its share of the power e over least, that is not the one read at */
static bool other(const struct pskrx *d, float i, float q, float e, float least)
{
    const float m = sqrtf(i * i + q * q);
    return m > least * e && i * C8[d->slot] + q * C8[(d->slot + 6u) & 7u] < TIME_NEAR * m;
}

/* the decoder starts afresh at sample at of the ring: what it held of the signal before is forgotten */
static void afresh(struct pskrx *d, uint32_t at)
{
    d->rd = at; d->ph = (uint8_t)(at & 7u); d->since = 0; d->step = 0;
    d->ti = d->tq = d->pi = d->pq = d->lev = d->ri = d->rq = d->ui = d->uq = d->ue = 0.0f;
    memset(d->hi, 0, sizeof d->hi); memset(d->hq, 0, sizeof d->hq);
    d->q = 0.64f;                       /* as in noise, so a short first over opens it in time */
    d->gone = d->seen = 0.0f; d->live = d->over = d->held = d->tone = false; d->wn = 0;
    d->born = d->from = d->done = d->end = d->sure = d->n;
}

void pskrx_set_freq(struct pskrx *d, float hz)
{
    d->f0 = hz; d->zn = 0; d->work = 0; d->blocks = 0;
    tune(d, hz);
    d->old = d->zat = d->wr; afresh(d, d->wr);
}

void pskrx_init(struct pskrx *d, float hz, textrx_char_cb out, void *user)
{
    memset(d, 0, sizeof *d);
    d->out = out; d->user = user;
    d->dec = PSKRX_DEC;
    pskrx_set_freq(d, hz);
    if (TAP[0] != 0.0f) return;                                   /* the tables, once */
    for (unsigned c = 0; c < 256u; c++) {
        uint8_t l = (c >= 'a' && c <= 'z') || c == ' ' ? 0u : (c >= ' ' && c < 127) || c == '\n' || c == '\r' ? 16u : 32u;
        for (uint16_t v = pskrx_varicode[c]; v; v >>= 1) l++;
        LEN[c] = l;
    }
    for (unsigned k = 0; k < PSKRX_FFT / 2u; k++) { const float a = 3.14159265f * 2.0f / (float)PSKRX_FFT * (float)k; TURN[k][0] = cosf(a); TURN[k][1] = -sinf(a); }
    for (unsigned n = 0; n < PSKRX_TAPS; n++) { const float s = sinf(3.14159265f * ((float)n + 0.5f) / (float)PSKRX_TAPS); TAP[n] = s * s; }
}

void pskrx_set_baud(struct pskrx *d, float baud)
{
    float k = (float)TEXTRX_FS / ((float)PSKRX_SPS * baud) + 0.5f;
    if (k < 1.0f) k = 1.0f;
    if (k > 240.0f) k = 240.0f;
    d->dec = (uint8_t)k;                                          /* key: baud */
    d->ai = d->aq = d->ni = d->nq = 0.0f; d->k = 0;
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

/* back along the path from bit n: the characters up to bit old join those that wait; out with the ones the signal was there for */
static void print(struct pskrx *d, uint32_t n, uint32_t old)
{
    uint32_t p = n; uint8_t c[12]; uint32_t at[12]; unsigned k = 0;
    while ((int32_t)(p - d->done) > 0 && n - p < PSKRX_BACK - 16u) {
        const uint8_t h = d->how[p % PSKRX_BACK];
        if (h < 2u) { p -= h ? d->run[p % PSKRX_BACK] : 1u; continue; }
        if (p <= old && k < sizeof c) { at[k] = p; c[k++] = h; }
        p -= (LEN[h] & 15u) + 2u;
    }
    if ((int32_t)(old - d->done) > 0) d->done = old;              /* a flush has printed further than this already */
    if (!d->over) d->sure = d->end + END_BITS;
    while (k) {
        const uint32_t e = at[--k], l = (LEN[c[k]] & 15u) + 2u; const bool in = (int32_t)(e - d->end) <= (int32_t)END_BITS;
        if ((!d->live && !in) || (int32_t)(e + 2u - l - d->from) <= START_IDLE) continue;
        if (d->over && in) {
            unsigned clean = 0; for (uint32_t b = e - l + 1u; b != e + 1u; b++) clean += d->clean[b % PSKRX_CLEAN];
            if ((float)clean > 255.0f * END_CLEAR * (float)l || d->s[e % PSKRX_BACK] - d->s[(e - l) % PSKRX_BACK] > END_GOOD * (float)l) d->sure = e;
        }
        if (d->wn >= PSKRX_WAIT) continue;
        const unsigned w = (d->w0 + d->wn++) % PSKRX_WAIT; d->wait[w] = c[k]; d->wat[w] = (uint16_t)e;
    }
    for (unsigned i = 0; i < RELEASE && d->wn && (int16_t)(d->wat[d->w0] - (uint16_t)d->sure) <= 0; i++) {
        const char o = (char)d->wait[d->w0]; d->w0 = (uint8_t)((d->w0 + 1u) % PSKRX_WAIT); d->wn--;
        d->out(d->user, o);
    }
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
        for (unsigned l = 0; l < 13u; l++) for (unsigned k = 0; k < 3u; k++) start[l + 16u * k] = S(l + 2u) - last - cost[k] - (d->how[(n - l - 2u) % PSKRX_BACK] == 1u ? COST_AFTER : 0.0f);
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

/* the characters the signal was there for, up to bit old, printed now */
static void out_with(struct pskrx *d, uint32_t old)
{
    if (d->n <= 16u + LOOK_BACK) return;
    if ((int32_t)(old - d->n) >= 0) old = d->n - 1u;
    do print(d, d->n - 1u, old); while (d->wn && (int16_t)(d->wat[d->w0] - (uint16_t)d->sure) <= 0);
}

/* from where a station may be read: what an over's end has passed was printed, and is not read again */
static uint32_t unread(const struct pskrx *d)
{
    const uint32_t end = d->rd - PSKRX_SPS * (d->n - d->end);
    return d->live && d->over && (int32_t)(end - d->old) > 0 ? end : d->old;
}
/* the turns of the last few symbols agree with each other: a signal, near enough to the tuning (or a half turn from it) */
static bool steady(const struct pskrx *d) { return d->live && d->ui * d->ui + d->uq * d->uq > QUICK_SURE * QUICK_SURE * d->ue * d->ue; }

#define CARRIER 64u                     /* bits of one, 2 s at PSK31, more than an over ends with: a steady carrier is read, no station */
static void symbol(struct pskrx *d, float yi, float yq)
{
    const float di = yi * d->pi + yq * d->pq, dq = yq * d->pi - yi * d->pq, mag = sqrtf(di * di + dq * dq) + 1e-30f;
    d->pi = yi; d->pq = yq;
    d->q += Q_RATE * (fabsf(di) / mag - d->q);
    /* has the signal gone? q takes 2 s to say so; this takes less than a character waits, so noise's are not printed */
    const float is = fabsf(di), share = is / mag;
    d->clean[d->n % PSKRX_CLEAN] = (uint8_t)(255.0f * share);
    if (d->live && !d->over && d->gone <= 0.0f) { if (d->crun >= CARRIER) d->tone = true; if (d->held && !d->tone) d->old = d->rd; }   /* what came while a steady carrier was read is gone back to */
    if (!d->live) {
        d->seen = fmaxf(0.0f, d->seen + share - START_LEVEL);
        if (d->seen <= 0.0f) d->from = d->n;
        if (pskrx_dcd(d)) { d->live = true; d->end = d->n; d->gone = 0.0f; d->part = 0.85f; }
    } else if (!d->over) {
        const float part = share > 0.9f ? share : is / fmaxf(mag, END_SIZE * d->lev + 1e-30f);
        d->gone += END_LEVEL * d->part - part;
        d->part += Q_RATE * (part - d->part);
        if (d->gone <= 0.0f) { d->gone = 0.0f; d->end = d->n; d->qend = d->q; }
        else if (d->gone > END_RUN || !pskrx_dcd(d)) { d->over = true; d->q0 = d->qend; d->q = fminf(d->q, END_AGAIN); d->was = BACK_SIZE * d->lev; d->seen = d->sum = d->sum0 = d->fi = d->fq = d->fe = 0.0f; d->back0 = d->zone = d->n; }
    } else {
        d->seen = fmaxf(0.0f, d->seen + (mag > d->was ? share : 0.0f) - BACK_LEVEL);
        d->sum += share;
        if (d->n - d->zone < 4u) d->fi = d->fq = d->fe = 0.0f;    /* the filter still holds the last one */
        if (d->seen <= 0.0f) { d->back0 = d->n; d->sum0 = d->sum; }
        if (d->seen > BACK_RUN || d->q > BACK_OPEN) {
            /* a clean station does not come back half clear, or with its symbols elsewhere: this is another, read from the end on */
            if ((d->q0 > GAP_AFTER && d->seen <= BACK_RUN) || (d->held && other(d, d->fi, d->fq, d->fe, TIME_CLEAR))) {
                const uint32_t at = d->rd - PSKRX_SPS * (d->n - d->end);
                out_with(d, d->end + END_BITS); afresh(d, FAR(at));
                return;
            }
            if (d->q0 > GAP_AFTER && d->sum0 < GAP_LEVEL * (float)(d->back0 - d->zone)) {   /* the last letters of the one before, then the next one's from its start */
                out_with(d, d->end + END_BITS); d->wn = 0; d->from = d->back0;
            }
            d->over = false; d->gone = 0.0f; d->end = d->n; d->q = fmaxf(d->q, 0.8f); }
        else if (d->n - d->end > BACK_WAIT) { if (d->q0 > SURE_TIME) d->old = unread(d); d->over = d->live = d->held = false; d->wn = 0; d->from = d->back0; d->ti = d->tq = 0.0f; d->lev = fminf(d->lev, d->ue); }   /* its timing and size are not the next one's */
    }
    /* far under a symbol's size, as after silence or at the very first, the steps below would take many seconds */
    if (mag > 1e6f * d->lev) d->lev = 0.25f * mag;
    /* a strong signal that fades fast is followed down, or its last characters are too small beside the costs; faster in a short over, which q does not call strong yet */
    d->lev += (d->n - d->born < 20u || (mag < d->lev && (d->q > SURE || d->ui * d->ui + d->uq * d->uq > SURE * d->ue * d->ue)) ? (d->q > SURE ? 0.4f : 0.8f) : 0.05f) * (fminf(mag, 4.0f * d->lev + (d->n != d->born ? 0.0f : mag)) - d->lev);
    /* what the signal still turns a symbol, the data's half turns doubled away: a slow loop takes it out */
    d->ri += TURN_RATE * ((di * di - dq * dq) / mag - d->ri); d->rq += TURN_RATE * (2.0f * di * dq / mag - d->rq);
    d->ui += QUICK_RATE * ((di * di - dq * dq) / mag - d->ui); d->uq += QUICK_RATE * (2.0f * di * dq / mag - d->uq); d->ue += QUICK_RATE * (mag - d->ue);
    float by = 0.0f;                                              /* radians a symbol, to take out now */
    if (steady(d)) {
        const float off = 0.5f * atan2f(d->uq, d->ui);
        if (fabsf(off) > QUICK_FROM) by = QUICK_STEP * off;
        if (fabsf(off) > QUICK_LOST) d->held = false;
        if (d->over && by != 0.0f && d->n - d->zone < QUICK_END) { d->over = false; d->gone = 0.0f; d->end = d->n; d->q = fmaxf(d->q, 0.8f); }
    }
    if (by == 0.0f && (d->n & 7u) == 0u) by = TURN_RATE * 2.0f * atan2f(d->rq, d->ri);
    if (by != 0.0f) {
        tune(d, d->f + by * rate(d) / (float)PSKRX_SPS / 6.28318531f);
        const float c = cosf(2.0f * by), s = sinf(2.0f * by), ri = d->ri, ui = d->ui;
        d->ri = ri * c + d->rq * s; d->rq = d->rq * c - ri * s;
        d->ui = ui * c + d->uq * s; d->uq = d->uq * c - ui * s;
    }
    bit(d, fmaxf(-1.5f, fminf(1.5f, di / (d->lev + 1e-30f))));
}

/* the squared signal has a line at twice the offset: BPSK's half turns go. While one block of it fills, the one before
 * goes through an FFT, a part of a stage a call, then its lines, averaged over about 3 blocks; a line that stands out moves
 * the tuning, unless what is being read is it */
#define PART 32u                        /* butterflies a call */
#define LINES 16u                       /* lines a call */
#define NEAR 1.5f                       /* bins from the line at which a signal not read yet is tuned to afresh */
#define HERE 3.0f                       /* a block's own line, over the mean */
#define LOADS 64u                       /* samples a call */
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
/* a line's power, through a Hann window, as sums of neighbours */
__attribute__((noinline)) static float line(float (*z)[2], int m)
{
    const float *z0 = z[rev((uint8_t)m)], *z1 = z[rev((uint8_t)(m - 1))], *z2 = z[rev((uint8_t)(m + 1))];
    const float r = z0[0] - 0.5f * (z1[0] + z2[0]), t = z0[1] - 0.5f * (z1[1] + z2[1]);
    return r * r + t * t;
}
static void search(struct pskrx *d)
{
    float (*z)[2] = d->z;
    if (d->work <= PSKRX_FFT / LOADS) {                           /* the block out of the ring, squared, and its timing */
        if (d->work == 1u) d->all = d->bi = d->bq = d->be = 0.0f;
        const uint32_t at = (d->work++ - 1u) * LOADS;
        for (uint32_t k = at; k < at + LOADS; k++) {
            const uint32_t n = d->zat + k; const float i = d->r[n % PSKRX_RING][0], q = d->r[n % PSKRX_RING][1];
            const float a = i * i - q * q, b = 2.0f * i * q, e = i * i + q * q;
            z[k][0] = a; z[k][1] = b; d->all += (float)PSKRX_FFT * e * e; d->be += e; d->bi += e * C8[n & 7u]; d->bq += e * C8[(n + 6u) & 7u];
        }
        return;
    }
    const unsigned part = d->work++ - 1u - PSKRX_FFT / LOADS, ffts = 8u * 128u / PART;
    if (part < ffts) { fft_part(z, part); return; }
    const float hz = 0.5f * rate(d) / (float)PSKRX_FFT;           /* a bin, of the signal's own offset */
    int half = (int)(PSKRX_AFC_SPAN / hz + 0.5f);
    if (half > (int)PSKRX_BINS / 2 - 1) half = (int)PSKRX_BINS / 2 - 1;
    /* from a steady carrier to a station at once: this block alone, not the carrier's lines in those before it */
    if (part == ffts) { if (d->live && !d->over && d->tone) d->blocks = 0; if (d->blocks < 3u) d->blocks++; d->bins = 0.0f; d->most = 0; }
    const float g = 1.0f / (float)d->blocks;
    int m = (int)((part - ffts) * LINES) - half, to = m + (int)LINES;
    float mean = d->bins; int top = d->most;
    for (; m < to && m <= half; m++) {
        float *p = &d->pw[m + half];
        *p += g * (line(z, m) * (float)PSKRX_FFT / (d->all + 1e-30f) - *p);
        mean += *p;
        if (*p > d->pw[top + half]) top = m;
    }
    d->bins = mean; d->most = (int16_t)top;
    if (m <= half) return;
    d->work = 0;
    mean /= (float)(2 * half + 1);
    static const float over[4] = { 0, 10.0f, 6.0f, 4.5f };
    const float pk = d->pw[top + half];
    if (pk < over[d->blocks] * mean) return;
    float f = (float)top;
    if (top > -half && top < half) { const float l = d->pw[top + half - 1], u = d->pw[top + half + 1]; f += 0.5f * (l - u) / (l - 2.0f * pk + u - 1e-30f); }
    f = d->f0 + f * hz;
    const bool reads = d->live && !d->over;
    /* the line is in this block too, not only in those before it */
    const bool here = line(z, top) * (float)PSKRX_FFT > HERE * mean * (d->all + 1e-30f);
    if (fabsf(f - d->f) < (d->live || !here ? 5.0f : NEAR) * hz) {                            /* the loop in symbol() has it */
        /* unless another station's symbols fall between the last one's: this block's timing against the decoder's, whose filter
         * is 7.5 samples late: half a sample early, of 8 */
        const float c = 0.92387953f, g = 0.38268343f;
        if (other(d, d->bi * c + d->bq * g, d->bq * c - d->bi * g, d->be, TIME_CLEAR)) { if (here && (!reads || (d->q < SURE_TIME && d->n - d->born > PSKRX_BACK))) { d->old = unread(d); out_with(d, d->n - 1u); afresh(d, FAR(d->old)); } }
        else if (reads) { d->held = true; if (d->crun < 32u) d->tone = false; }    /* it sends now */
        return;
    }
    int at = (int)lrintf((d->f - d->f0) / hz);
    if (at > half) at = half;
    if (at < -half) at = -half;
    if (pskrx_dcd(d) && d->pw[at + half] > 0.5f * pk) return;
    /* it reads well: a stronger one beside it, farther from the dial, is not followed; from a steady carrier it goes to any */
    if (reads && d->held && d->crun < 32u && d->q > SURE_TIME && fabsf(f - d->f) > 0.75f * rate(d) / (float)PSKRX_SPS && fabsf(f - d->f0) > fabsf(d->f - d->f0)) return;
    /* a signal 15.6 Hz off reads as a clean one, its bits the other way, until the search has seen it: gone back over whole */
    const bool near = fabsf(f - d->f) < 0.25f * rate(d) / (float)PSKRX_SPS;       /* under a quarter turn a symbol: its bits were read right */
    /* the averages still have the line where the dial had it: the loops are closer. Only one in this block, a half turn off, is right */
    if (steady(d) && (near || !here)) return;
    if (reads && d->held && near) { tune(d, f); d->ri = d->rq = d->ui = d->uq = 0.0f; return; }
    if (near) d->old = unread(d);
    if (d->held && here) out_with(d, d->n - 1u);                                  /* the last letters of the station before */
    tune(d, f);
    if (here) afresh(d, FAR(d->old)); else d->ri = d->rq = d->ui = d->uq = 0.0f;                    /* key: afc */
}

/* the next sample of the ring, 250 a second */
static void slow(struct pskrx *d)
{
    if (d->step) bit_step(d);           /* done by the sixth sample after its bit: the next is not earlier */
    const float ri = d->r[d->rd % PSKRX_RING][0], rq = d->r[d->rd % PSKRX_RING][1], i = ri * d->fwd.c - rq * d->fwd.s, q = ri * d->fwd.s + rq * d->fwd.c;
    d->rd++;
    textrx_nco_turn(&d->fwd);
    /* the matched filter */
    d->hi[d->hp] = i; d->hq[d->hp] = q;
    d->hp = (uint8_t)((d->hp + 1u) % PSKRX_TAPS);
    float yi = 0.0f, yq = 0.0f;
    for (unsigned n = 0; n < PSKRX_TAPS; n++) {
        const unsigned k = (d->hp + n) % PSKRX_TAPS;
        yi += TAP[n] * d->hi[k]; yq += TAP[n] * d->hq[k];
    }
    /* timing: the symbol's middle is where the energy peaks (PSK31 dips to nothing at a turn), averaged over about a second */
    const float e = yi * yi + yq * yq;
    d->ti += TIME_RATE / 8.0f * (e * C8[d->ph] - d->ti); d->tq += TIME_RATE / 8.0f * (e * C8[(d->ph + 6u) & 7u] - d->tq);
    if (d->over) { d->fi += BACK_RATE * (e * C8[d->ph] - d->fi); d->fq += BACK_RATE * (e * C8[(d->ph + 6u) & 7u] - d->fq); d->fe += BACK_RATE * (e - d->fe); }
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

/* a turn of the work, every 8 samples of 12 kHz: a part of the search, and the decoder's next samples. One is due every sixth
 * turn at PSK31; one a turn when it has gone back, so it catches up in under a second */
static void turn(struct pskrx *d)
{
    if (d->work) search(d);
    for (unsigned k = 0; k < 1u + 12u / d->dec && d->rd != d->wr; k++) slow(d);
}

/* what still waits, printed at once: before a transmission */
void pskrx_flush(struct pskrx *d)
{
    for (unsigned k = 0; k < 5u * PSKRX_SPS && d->rd != d->wr; k++) slow(d);
    out_with(d, d->n - 1u);
    d->wn = 0;
}

/* what still waits is dropped, and what was heard is not gone back to: another frequency, or a pause */
void pskrx_drop(struct pskrx *d) { d->old = d->wr; afresh(d, d->wr); d->zn = 0; d->work = 0; d->blocks = 0; }

/* the dial has moved: what is in doubt is dropped, and nothing before this is gone back to. A station being read is read on */
void pskrx_moved(struct pskrx *d) { if (d->over) d->wn = 0; d->old = d->wr; }

/* 12 kHz down to 8 samples a symbol: each is a triangle's sum, two of them long. A plain one lets 200 to 300 Hz off, which folds
 * back onto the 50 Hz listened to, through only 12 to 16 dB down */
void pskrx_feed(struct pskrx *d, const float *x, size_t n)
{
    const float each = 1.0f / (float)d->dec;
    for (size_t j = 0; j < n; j++) {
        const float a = textrx_sane(x[j]);
        const float up = (0.5f + (float)d->k) * each, vi = a * d->nco.c, vq = a * d->nco.s, ui = vi * up, uq = vq * up;
        d->ai += vi - ui; d->aq -= vq - uq; d->ni += ui; d->nq -= uq;
        textrx_nco_step(&d->nco);
        if (++d->k >= d->dec) {
            float *r = d->r[d->wr++ % PSKRX_RING];
            r[0] = d->ai * d->back.c - d->aq * d->back.s; r[1] = d->ai * d->back.s + d->aq * d->back.c;
            textrx_nco_turn(&d->back);
            d->ai = d->ni; d->aq = d->nq; d->ni = d->nq = 0.0f; d->k = 0;
            if (++d->zn >= PSKRX_FFT) { d->zn = 0; d->zat = d->wr - PSKRX_FFT; d->work = 1; }
        }
        if (++d->tk >= 8u) { d->tk = 0; turn(d); }
    }
}
