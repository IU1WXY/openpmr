/* SPDX-License-Identifier: GPL-3.0-or-later
 * The FT8 and FT4 decoder over the kept audio: see fx_dec.h. */
#include "fx_dec.h"
#include <math.h>
#include <string.h>
#include "ft8/constants.h"
#include "ft8/encode.h"
#include "fft/kiss_fft.h"
#include "fx_code.h"

#ifdef FXD_TUNE
#include <stdlib.h>
static float par(int i, float v) { static float x[16]; static int n; if (!n) { n = 1; for (int k = 0; k < 16; k++) { char e[4] = { 'X', (char)('A' + k), 0 }; const char *g = getenv(e); x[k] = g ? (float)atof(g) : 1e9f; } } return x[i] == 1e9f ? v : x[i]; }
#include <stdio.h>
#define DBG(...) do { if (par(15, 0) > 0) fprintf(stderr, __VA_ARGS__); } while (0)
#else
#define DBG(...) do {} while (0)
#define par(i, v) (v)
#endif
#define PI_F  3.14159265358979f
#define FIR1  192                    /* 12 kHz to 3 kHz: flat to 1500 Hz off the middle, down from 1700 */
#define SPS   24                     /* samples a symbol of one candidate */
#define NNMAX 105
#define MARG  1                      /* symbols kept each side of the frame */
#define MIXN  (12 * 20)              /* kept samples mixed at a time */
#define TAPS2 5                      /* the second filter's length, in its own steps */
#define NEAR_HZ 60.0f                /* a subtraction changes what is this close */
#define AMP_W 5                      /* quarter symbols each side in the carrier's smoothing */

struct cf { float r, i; };
struct cand { int16_t lag, bin; float score; };

/* the working room of one candidate; the search's map lies in the same place, never at the same time */
struct work {
    struct cf cd[(NNMAX + 2 * MARG) * SPS];
    struct cf mix[TAPS2 * 20 + MIXN];
    struct cf cs[NNMAX][8];
    struct cf amp[NNMAX * 4 + 2];
    float llr[4][FXC_N], mixed[FXC_N], post[FXC_N], chan[FXC_N];
    struct cf mean[NNMAX];
    float sure[NNMAX];
    struct fx_code code;
    uint8_t cw[FXC_N];
    uint8_t tones[NNMAX];
};

enum { S_IDLE, S_MAP, S_SCAN, S_CAND, S_READ, S_SOFT, S_JOINT, S_OSD, S_WAIT, S_FIT, S_CUT };

struct fxd {
    struct fxd_cfg c;
    /* geometry: n samples a symbol, nn symbols, nt tones */
    int n, nn, nt, dec, blocks, rows, cols, b0, b1, lag0, lag1, len;
    /* 12 kHz to 3 kHz */
    float hist[2 * FIR1], tc[FIR1], ts[FIR1];
    int hpos, phase, sign;
    /* the ring: blocks of FXD_BLOCK samples, 8 bits a part */
    int8_t *ring;
    float *scale;
    struct cf fill[FXD_BLOCK];
    int64_t at;
    /* tables */
    struct cf *tw;                   /* a turn in 2 n steps */
    float *pul;                      /* the next symbol's share of the frequency, over a symbol */
    float fir2[TAPS2 * 20];
    struct cf ref[8][SPS];
    struct cf *in, *out;
    kiss_fft_cfg fft;
    uint8_t *map;
    struct work *w;
    struct cand *cand;
    /* the decode */
    int64_t s0;
    int state, pass, chunk, row, lag, nc, ci, set;
    int end0;                        /* how much audio the last pass had */
    float *best;                     /* per column of the map: two best scores and their lags */
    int16_t *blag;
    float cut_lo[64], cut_hi[64];    /* what was subtracted in the pass before and in this one, Hz */
    int ncut0, ncut;
    int a0;                          /* the candidate's start, in kept samples */
    float noise;                     /* a tone's noise power, one symbol */
    float m, df, dt;                 /* its fine place: samples at SPS, tones, symbols */
    struct fxd_hit hit;
    struct fxd_count cnt;
};

static inline struct cf mul(struct cf a, struct cf b) { return (struct cf){ a.r * b.r - a.i * b.i, a.r * b.i + a.i * b.r }; }
static inline float pw(struct cf a) { return a.r * a.r + a.i * a.i; }
static inline struct cf turn(float t) { return (struct cf){ cosf(2.0f * PI_F * t), sinf(2.0f * PI_F * t) }; }

#define TAKE(p, bytes, al) do { (p) = arena_take(a, owner, (size_t)(bytes), (al)); if (!(p)) return NULL; } while (0)

struct fxd *fxd_open(struct arena *a, uint8_t owner, const struct fxd_cfg *c)
{
    struct fxd *d;
    TAKE(d, sizeof *d, 8);
    memset(d, 0, sizeof *d);
    d->c = *c;
    d->n = c->ft4 ? 144 : 480;
    d->nn = c->ft4 ? FT4_NN : FT8_NN;
    d->nt = c->ft4 ? 4 : 8;
    d->dec = d->n / SPS;
    const float half = (float)FXD_RATE / (float)(2 * d->n);               /* half a tone, Hz */
    d->b0 = (int)ceilf(c->f_min / half);
    d->b1 = (int)(c->f_max / half) - 2 * (d->nt - 1);                       /* the last lowest tone, in half tones */
    d->rows = (c->ft4 ? 22500 : 45000) / (d->n / 4);
    d->len = (c->ft4 ? 22500 : 45000) - 2 * FXD_BLOCK;
    d->lag0 = c->ft4 ? -42 : -38;                                         /* 0.5 s before the slot; 1.5 s in FT8 */
    d->lag1 = c->ft4 ? 126 : 76;                                          /* 1.5 s into it; 3 s in FT8 */
    const int wide = d->b1 - d->b0 + 1, chunks = c->ft4 ? 2 : 4;
    d->cols = (wide + chunks - 1) / chunks + 2 * (d->nt - 1);
    d->phase = 0; d->sign = 1;

    float sum = 0.0f, h[FIR1];
    for (int i = 0; i < FIR1; i++) {
        const float x = (float)i - 0.5f * (FIR1 - 1), w = 0.54f - 0.46f * cosf(2.0f * PI_F * (float)i / (FIR1 - 1));
        h[i] = sinf(PI_F * x * (3200.0f / 12000.0f)) / (PI_F * x) * w;
        sum += h[i];
    }
    for (int i = 0; i < FIR1; i++) {                                      /* tap i meets the sample FIR1-1-i back */
        const struct cf z = turn((float)((FIR1 - 1 - i) & 7) / 8.0f);
        d->tc[i] = h[i] / sum * z.r;
        d->ts[i] = h[i] / sum * z.i;
    }
    /* tables and the FFT first is where the cache is not (pmr171_fdv700.c); the ring, read in order, goes there */
    d->blocks = c->ft4 ? 480 : 488;
    TAKE(d->ring, d->blocks * FXD_BLOCK * 2, 4);
    TAKE(d->scale, sizeof(float) * (size_t)d->blocks, 4);
    memset(d->scale, 0, sizeof(float) * (size_t)d->blocks);
    TAKE(d->tw, sizeof(struct cf) * (size_t)(2 * d->n), 8);
    for (int i = 0; i < 2 * d->n; i++) d->tw[i] = turn(-(float)i / (float)(2 * d->n));
    TAKE(d->pul, sizeof(float) * (size_t)d->n, 4);
    const float k = 2.0f * PI_F * (c->ft4 ? 1.0f : 2.0f) / sqrtf(logf(2.0f));
    for (int i = 0; i < d->n; i++) {
        const float u = (float)i / (float)d->n - 1.5f;
        d->pul[i] = 0.5f * (erff(k * (u + 0.5f) / 2.0f) - erff(k * (u - 0.5f) / 2.0f));
    }
    const int L = TAPS2 * d->dec;
    sum = 0.0f;
    for (int i = 0; i < L; i++) {
        const float x = (float)i - 0.5f * (float)(L - 1), w = 0.54f - 0.46f * cosf(2.0f * PI_F * (float)i / (float)(L - 1));
        d->fir2[i] = (x == 0.0f ? 1.0f / (float)d->dec : sinf(PI_F * x / (float)d->dec) / (PI_F * x)) * w;
        sum += d->fir2[i];
    }
    for (int i = 0; i < L; i++) d->fir2[i] /= sum;
    for (int t = 0; t < d->nt; t++)
        for (int i = 0; i < SPS; i++) d->ref[t][i] = turn(-((float)t - 0.5f * (float)(d->nt - 1)) * ((float)i + 0.5f) / SPS);
    TAKE(d->in, sizeof(struct cf) * (size_t)d->n, 8);
    TAKE(d->out, sizeof(struct cf) * (size_t)d->n, 8);
    size_t fl = 0;
    void *fw;
    kiss_fft_alloc(d->n, 0, NULL, &fl);
    TAKE(fw, fl, 8);
    d->fft = kiss_fft_alloc(d->n, 0, fw, &fl);
    TAKE(d->cand, sizeof(struct cand) * c->cands, 4);
    TAKE(d->best, sizeof(float) * 2u * (size_t)d->cols, 4);
    TAKE(d->blag, sizeof(int16_t) * 2u * (size_t)d->cols, 4);
    const size_t map = (size_t)d->rows * (size_t)d->cols;
    TAKE(d->map, map > sizeof(struct work) ? map : sizeof(struct work), 8);
    d->w = (struct work *)(void *)d->map;
    return d;
}

/* ---- the kept audio ---- */

int64_t fxd_now(const struct fxd *d) { return d->at; }
int fxd_kept(const struct fxd *d) { return (d->blocks - 1) * FXD_BLOCK; }
const struct fxd_hit *fxd_hit(const struct fxd *d) { return &d->hit; }
void fxd_counts(const struct fxd *d, struct fxd_count *c) { *c = d->cnt; }

static void store(struct fxd *d, int b, const struct cf *x)
{
    float m = 0.0f;
    for (int i = 0; i < FXD_BLOCK; i++) {
        const float p = fabsf(x[i].r), q = fabsf(x[i].i);
        if (p > m) m = p;
        if (q > m) m = q;
    }
    d->scale[b] = m / 127.0f;
    const float g = m > 0.0f ? 127.0f / m : 0.0f;
    int8_t *o = d->ring + (size_t)b * FXD_BLOCK * 2u;
    for (int i = 0; i < FXD_BLOCK; i++) {
        const float p = x[i].r * g, q = x[i].i * g;
        *o++ = (int8_t)(p + (p < 0.0f ? -0.5f : 0.5f));
        *o++ = (int8_t)(q + (q < 0.0f ? -0.5f : 0.5f));
    }
}

static void keep(struct fxd *d, struct cf y)
{
    d->fill[d->at % FXD_BLOCK] = y;
    if (++d->at % FXD_BLOCK == 0) store(d, (int)((d->at / FXD_BLOCK - 1) % d->blocks), d->fill);
}

void fxd_put(struct fxd *d, float x)
{
    d->hist[d->hpos] = d->hist[d->hpos + FIR1] = x;
    d->hpos = d->hpos + 1 == FIR1 ? 0 : d->hpos + 1;
    if (++d->phase < 4) return;
    d->phase = 0;
    d->sign = -d->sign;
    const float *h = d->hist + d->hpos;
    float r = 0.0f, i = 0.0f;
    for (int k = 0; k < FIR1; k++) { r += h[k] * d->tc[k]; i += h[k] * d->ts[k]; }
    keep(d, (struct cf){ r * (float)d->sign, i * (float)d->sign });
}

void fxd_gap(struct fxd *d, int64_t n)
{
    const int64_t all = (int64_t)d->blocks * FXD_BLOCK;
    if (n > all) { d->at += (n - all) / FXD_BLOCK * FXD_BLOCK; n = all + (n - all) % FXD_BLOCK; }
    for (; n > 0; n--) keep(d, (struct cf){ 0.0f, 0.0f });
}

/* n samples from at (from the slot's start); what isn't there is silence */
static void get(const struct fxd *d, int at, int n, struct cf *o)
{
    int64_t s = d->s0 + at;
    const int64_t end = d->at / FXD_BLOCK * FXD_BLOCK, start = end - (int64_t)d->blocks * FXD_BLOCK;
    while (n > 0) {
        int k = FXD_BLOCK - (int)(((s % FXD_BLOCK) + FXD_BLOCK) % FXD_BLOCK);
        if (k > n) k = n;
        if (s < 0 || at < 0 || s < start || s >= end) {
            if (at < 0 && k > -at) k = -at;
            for (int i = 0; i < k; i++) o[i] = (struct cf){ 0.0f, 0.0f };
        } else {
            const int b = (int)((s / FXD_BLOCK) % d->blocks);
            const float g = d->scale[b];
            const int8_t *p = d->ring + ((size_t)b * FXD_BLOCK + (size_t)(s % FXD_BLOCK)) * 2u;
            for (int i = 0; i < k; i++) o[i] = (struct cf){ g * (float)p[2 * i], g * (float)p[2 * i + 1] };
        }
        o += k; s += k; at += k; n -= k;
    }
}

/* ---- the search ---- */

/* a power in a byte: 8 steps an octave, 32 octaves */
static inline uint8_t code_of(float p)
{
    union { float f; uint32_t u; } a = { .f = p };
    const int v = (int)(a.u >> 20) - (103 << 3);
    return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
}
static inline float power_of(uint8_t c)
{
    union { uint32_t u; float f; } a = { .u = ((uint32_t)c + (103u << 3)) << 20 | 1u << 19 };
    return a.f;
}

static int first_bin(const struct fxd *d) { return d->b0 + d->chunk * (d->cols - 2 * (d->nt - 1)); }

static void map_row(struct fxd *d, int row)
{
    const int n = d->n, two = 2 * n, bin = first_bin(d);
    uint8_t *o = d->map + (size_t)row * (size_t)d->cols;
    for (int odd = 0; odd < 2; odd++) {
        if (!odd) get(d, row * (n / 4), n, d->in);
        else for (int i = 0; i < n; i++) d->in[i] = mul(d->in[i], d->tw[i]);
        kiss_fft(d->fft, (const kiss_fft_cpx *)(const void *)d->in, (kiss_fft_cpx *)(void *)d->out);
        for (int j = 0; j < d->cols; j++) {
            const int k = (bin + j + n) % two;                           /* from the middle, 1500 Hz: n half tones */
            if ((k & 1) == odd) o[j] = code_of(pw(d->out[k >> 1]));
        }
    }
}

static int sync_tone(const struct fxd *d, int s)
{
    if (d->c.ft4) return s > 0 && (s - 1) % 33 < 4 && s < 104 ? kFT4_Costas_pattern[(s - 1) / 33][(s - 1) % 33] : -1;
    return s % 36 < 7 ? kFT8_Costas_pattern[s % 36] : -1;
}

/* one start time over the chunk: the Costas tones' power against the other tones' */
static void scan_lag(struct fxd *d, int lag)
{
    float *const t = (float *)(void *)d->in, *const all = (float *)(void *)d->out, line[340];
    const int nf = d->cols - 2 * (d->nt - 1);
    memset(t, 0, sizeof(float) * (size_t)nf);
    memset(all, 0, sizeof(float) * (size_t)d->cols);
    for (int s = 0; s < d->nn; s++) {
        const int w = sync_tone(d, s), r = lag + 4 * s;
        if (w < 0 || r < 0 || r >= d->rows) continue;
        const uint8_t *p = d->map + (size_t)r * (size_t)d->cols;
        for (int j = 0; j < d->cols; j++) { line[j] = power_of(p[j]); all[j] += line[j]; }
        for (int j = 0; j < nf; j++) t[j] += line[j + 2 * w];
    }
    for (int j = 0; j < nf; j++) {
        float o = 0.0f;
        for (int k = 0; k < d->nt; k++) o += all[j + 2 * k];
        o -= t[j];
        const float s = o > 0.0f ? t[j] * (float)(d->nt - 1) / o : 0.0f;
        float *const b = d->best + 2 * j;
        int16_t *const l = d->blag + 2 * j;
        if (b[0] > 0.0f && lag - l[0] <= 3) { if (s > b[0]) { b[0] = s; l[0] = (int16_t)lag; } }
        else if (s > b[0]) { b[1] = b[0]; l[1] = l[0]; b[0] = s; l[0] = (int16_t)lag; }
        else if (s > b[1]) { b[1] = s; l[1] = (int16_t)lag; }
    }
}

static bool changed(const struct fxd *d, float lo, float hi)
{
    for (int i = 0; i < d->ncut0; i++) if (hi > d->cut_lo[i] - NEAR_HZ && lo < d->cut_hi[i] + NEAR_HZ) return true;
    return false;
}

static void add_cand(struct fxd *d, int bin, int lag, float score)
{
    int i = d->nc;
    for (int j = 0; j < d->nc; j++) {
        const struct cand *c = &d->cand[j];
        if (c->bin - bin > 1 || bin - c->bin > 1 || c->lag - lag > 2 || lag - c->lag > 2) continue;
        if (c->score >= score) return;
        memmove(&d->cand[j], &d->cand[j + 1], sizeof(struct cand) * (size_t)(d->nc - j - 1));
        d->nc--; j--;
    }
    i = d->nc;
    if (i == d->c.cands) { if (d->cand[i - 1].score >= score) return; i--; d->nc--; }
    for (; i > 0 && d->cand[i - 1].score < score; i--) d->cand[i] = d->cand[i - 1];
    d->cand[i] = (struct cand){ (int16_t)lag, (int16_t)bin, score };
    d->nc++;
}

static void chunk_cands(struct fxd *d)
{
    const int nf = d->cols - 2 * (d->nt - 1), b = first_bin(d);
    const float half = (float)FXD_RATE / (float)(2 * d->n);
    for (int j = 0; j < nf && b + j <= d->b1; j++)
        for (int k = 0; k < 2; k++) {
            if (d->best[2 * j + k] < d->c.min_score) continue;
            const int lag = d->blag[2 * j + k];
            const float hz = (float)(b + j) * half;
            /* a later pass: only where a subtraction or new audio can have changed what is heard */
            if (d->pass && lag * (d->n / 4) + d->nn * d->n <= d->end0 && !changed(d, hz, hz + 2.0f * (float)d->nt * half)) continue;
            add_cand(d, b + j, lag, d->best[2 * j + k]);
        }
}

/* ---- one candidate ---- */

/* samples m0 to m1 of the candidate, SPS a symbol, symbol 0 at MARG * SPS */
static void down(struct fxd *d, int bin, int m0, int m1)
{
    struct work *const w = d->w;
    const int D = d->dec, L = TAPS2 * D, two = 2 * d->n, step = MIXN / D;
    const int k = ((bin + d->nt - 1 - d->n) % two + two) % two;          /* the middle of the tones, half tones a turn of 2 n */
    int at = d->a0 + (m0 - MARG * SPS) * D - 2 * D;
    int ph = (int)((((int64_t)k * (int64_t)(at - d->a0)) % two + two) % two), have = 0;
    for (int m = m0; m < m1; ) {
        const int need = have ? MIXN : L - D + MIXN;
        struct cf *const p = w->mix + (have ? L - D : 0);
        get(d, at, need, p);
        for (int i = 0; i < need; i++) {
            p[i] = mul(p[i], d->tw[ph]);
            ph += k;
            if (ph >= two) ph -= two;
        }
        at += need;
        for (int o = 0; o < step && m < m1; o++, m++) {
            const struct cf *q = w->mix + o * D;
            float r = 0.0f, i = 0.0f;
            for (int j = 0; j < L; j++) { r += q[j].r * d->fir2[j]; i += q[j].i * d->fir2[j]; }
            w->cd[m] = (struct cf){ r, i };
        }
        memmove(w->mix, w->mix + MIXN, sizeof(struct cf) * (size_t)(L - D));
        have = 1;
    }
}

/* one symbol's tone t at sample m, turned back by df tones */
static struct cf tone(const struct fxd *d, int m, int t, const struct cf *rot)
{
    const struct cf *x = d->w->cd + m, *ref = d->ref[t];
    struct cf a = { 0.0f, 0.0f };
    if (m < 0 || m + SPS > (d->nn + 2 * MARG) * SPS) return a;
    for (int i = 0; i < SPS; i++) {
        const struct cf y = rot ? mul(x[i], rot[i]) : x[i];
        a.r += y.r * ref[i].r - y.i * ref[i].i;
        a.i += y.r * ref[i].i + y.i * ref[i].r;
    }
    return a;
}

static void rotor(struct cf rot[SPS], float df) { for (int i = 0; i < SPS; i++) rot[i] = turn(-df * ((float)i + 0.5f) / SPS); }

/* the Costas tones' power with the frame at sample m, df tones up; FT4's four are added as one long one */
static float sync_power(const struct fxd *d, int m, float df)
{
    struct cf rot[SPS], g = { 0.0f, 0.0f };
    if (df != 0.0f) rotor(rot, df);
    float s = 0.0f;
    for (int k = 0; k < d->nn; k++) {
        const int w = sync_tone(d, k);
        if (w < 0) continue;
        struct cf a = tone(d, m + k * SPS, w, df != 0.0f ? rot : NULL);
        if (!d->c.ft4) { s += pw(a); continue; }
        const struct cf b = mul(a, turn(-df * (float)k + ((k & 1) ? 0.5f : 0.0f)));
        g.r += b.r; g.i += b.i;
        if (sync_tone(d, k + 1) < 0) { s += pw(g); g = (struct cf){ 0.0f, 0.0f }; }
    }
    return s;
}

static float vertex(float a, float b, float c)        /* where a parabola through three points peaks, -0.5 to 0.5 */
{
    const float q = a - 2.0f * b + c;
    if (q >= 0.0f) return 0.0f;
    const float x = 0.5f * (a - c) / q;
    return x < -0.5f ? -0.5f : x > 0.5f ? 0.5f : x;
}

/* the fine place, from the Costas symbols alone. False when it isn't a frame */
static bool place(struct fxd *d)
{
    float v[11], best = -1.0f;
    int at = MARG * SPS, i0 = 0;
    for (int i = 0; i < 9; i++) { v[i] = sync_power(d, at + i - 4, 0.0f); if (v[i] > best) { best = v[i]; i0 = i; } }
    at += i0 - 4;
    const float st = d->c.ft4 ? 0.06f : 0.08f;
    best = -1.0f;
    for (int i = 0; i < 11; i++) { v[i] = sync_power(d, at, (float)(i - 5) * st); if (v[i] > best) { best = v[i]; i0 = i; } }
    d->df = ((float)(i0 - 5) + (i0 > 0 && i0 < 10 ? vertex(v[i0 - 1], v[i0], v[i0 + 1]) : 0.0f)) * st;
    best = -1.0f;
    for (int i = 0; i < 5; i++) { v[i] = sync_power(d, at + i - 2, d->df); if (v[i] > best) { best = v[i]; i0 = i; } }
    at += i0 - 2;
    d->m = (float)at;
    d->dt = i0 > 0 && i0 < 4 ? vertex(v[i0 - 1], v[i0], v[i0 + 1]) / SPS : 0.0f;
    struct cf rot[SPS];
    rotor(rot, d->df);
    int right = 0;
    for (int k = 0; k < d->nn; k++) {
        const int w = sync_tone(d, k);
        if (w < 0) continue;
        int top = 0;
        float p = -1.0f;
        for (int t = 0; t < d->nt; t++) { const float q = pw(tone(d, at + k * SPS, t, rot)); if (q > p) { p = q; top = t; } }
        right += top == w;
    }
    DBG("C\t%.2f\t%.3f\t%d\t%.2f\t%d\n", (double)(((float)d->cand[d->ci].bin * 0.5f + d->df) * FXD_RATE / (float)d->n), (double)(((float)d->a0 + (d->m - MARG * SPS + d->dt * SPS) * (float)d->dec) / FXD_RATE - 0.5f), right, (double)d->cand[d->ci].score, d->pass);
    return right >= par(3, d->c.ft4 ? 8 : 7);
}

/* every tone of every symbol, phases as from the frame's start */
static void read_all(struct fxd *d)
{
    struct cf rot[SPS];
    rotor(rot, d->df);
    for (int k = 0; k < d->nn; k++) {
        const struct cf z = turn(-d->df * (float)k + ((k & 1) ? 0.5f : 0.0f));
        for (int t = 0; t < d->nt; t++) d->w->cs[k][t] = mul(tone(d, (int)d->m + k * SPS, t, rot), z);
    }
}

static int data_symbol(const struct fxd *d, int k) { return d->c.ft4 ? k + (k < 29 ? 5 : k < 58 ? 9 : 13) : k + (k < 29 ? 7 : 14); }

/* soft bits over g symbols together: the strongest reading with the bit a one less the strongest with it a zero */
static void soft(const struct fxd *d, int g, float llr[FXC_N])
{
    const int bits = d->c.ft4 ? 2 : 3, data = d->c.ft4 ? 87 : 58, nt = d->nt;
    const uint8_t *gray = d->c.ft4 ? kFT4_Gray_map : kFT8_Gray_map;
    float sum = 0.0f, sq = 0.0f;
    for (int k = 0; k < data; ) {
        int n = (k / 29 + 1) * 29 - k;
        if (n > g) n = g;
        struct cf z[4][8];
        float top[4][8];
        for (int s = 0; s < n; s++) {
            const struct cf *c = d->w->cs[data_symbol(d, k + s)];
            for (int v = 0; v < nt; v++) { z[s][v] = c[gray[v]]; top[s][v] = 0.0f; }
        }
        int outer = 1;
        for (int s = 1; s < n; s++) outer *= nt;
        for (int o = 0; o < outer; o++) {
            struct cf a = { 0.0f, 0.0f };
            for (int s = 0, x = o; s < n - 1; s++, x /= nt) { a.r += z[s][x % nt].r; a.i += z[s][x % nt].i; }
            float m = 0.0f;
            for (int v = 0; v < nt; v++) {
                const float r = a.r + z[n - 1][v].r, i = a.i + z[n - 1][v].i, p = r * r + i * i;
                if (p > top[n - 1][v]) top[n - 1][v] = p;
                if (p > m) m = p;
            }
            for (int s = 0, x = o; s < n - 1; s++, x /= nt) if (m > top[s][x % nt]) top[s][x % nt] = m;
        }
        for (int s = 0; s < n; s++)
            for (int b = 0; b < bits; b++) {
                float one = 0.0f, zero = 0.0f;
                for (int v = 0; v < nt; v++) {
                    float *const w = v >> (bits - 1 - b) & 1 ? &one : &zero;
                    if (top[s][v] > *w) *w = top[s][v];
                }
                const float l = sqrtf(one) - sqrtf(zero);
                llr[(k + s) * bits + b] = l;
                sum += l; sq += l * l;
            }
        k += n;
    }
    const float var = (sq - sum * sum / FXC_N) / FXC_N, f = var > 0.0f ? 2.83f / sqrtf(var) : 0.0f;
    for (int i = 0; i < FXC_N; i++) llr[i] *= f;
}

/* a tone's noise power, from the quieter tones of each symbol: no neighbour, no spill */
static float noise_of(const struct fxd *d)
{
    float n = 0.0f;
    const int low = d->nt / 2;
    for (int k = 0; k < d->nn; k++) {
        float p[4] = { 1e30f, 1e30f, 1e30f, 1e30f };
        for (int t = 0; t < d->nt; t++) {
            float x = pw(d->w->cs[k][t]);
            for (int j = 0; j < low; j++) if (x < p[j]) { const float y = p[j]; p[j] = x; x = y; }
        }
        for (int j = 0; j < low; j++) n += p[j];
    }
    return n / ((float)(d->nn * low) * (d->nt == 8 ? 0.4304f : 0.5833f));
}

static inline float ex(float x)                 /* e to the x, 2 % */
{
    if (x < -80.0f) x = -80.0f;
    if (x > 80.0f) x = 80.0f;
    union { int32_t i; float f; } a = { .i = (int32_t)(12102203.0f * x) + 1064986823 };
    return a.f;
}

/* The bits again, each symbol read against the carrier the others show: what the code says of the others gives their
 * tones' likely share, the Costas tones are known, and the carrier near a symbol is the mean of those tones. As sure as
 * that carrier is, the symbol is read coherently; with nothing known it is the plain power reading. */
static void joint(struct fxd *d)
{
    struct work *const w = d->w;
    const int bits = d->c.ft4 ? 2 : 3, data = d->c.ft4 ? 87 : 58, nt = d->nt, W = (int)par(11, d->c.ft4 ? 8 : 4);
    const uint8_t *gray = d->c.ft4 ? kFT4_Gray_map : kFT8_Gray_map;
    const float n0 = d->noise > 1e-20f ? d->noise : 1e-20f;
    for (int k = 0; k < d->nn; k++) {
        const int c = sync_tone(d, k);
        w->mean[k] = c >= 0 ? w->cs[k][c] : (struct cf){ 0.0f, 0.0f };
        w->sure[k] = c >= 0 ? 1.0f : 0.0f;
    }
    for (int k = 0; k < data; k++) {
        const int s = data_symbol(d, k);
        const float *l = w->code.l + k * bits;
        float p[8], sum = 0.0f;
        for (int v = 0; v < nt; v++) {
            float e = 0.0f;
            for (int b = 0; b < bits; b++) if (v >> (bits - 1 - b) & 1) e += l[b];
            p[v] = ex(e > 60.0f ? 60.0f : e);
            sum += p[v];
        }
        struct cf a = { 0.0f, 0.0f };
        float q = 0.0f;
        for (int v = 0; v < nt; v++) {
            const float x = p[v] / sum;
            a.r += x * w->cs[s][gray[v]].r; a.i += x * w->cs[s][gray[v]].i;
            q += x * x;
        }
        w->mean[s] = a; w->sure[s] = q;
    }
    for (int k = 0; k < data; k++) {
        const int s = data_symbol(d, k);
        struct cf a = { 0.0f, 0.0f };
        float q = 0.0f, q2 = 0.0f;
        for (int j = -W; j <= W; j++) {
            if (!j || s + j < 0 || s + j >= d->nn) continue;
            const float c = 1.0f - (float)(j < 0 ? -j : j) / (float)(W + 1);
            a.r += c * w->mean[s + j].r; a.i += c * w->mean[s + j].i;
            q += c * w->sure[s + j]; q2 += c * c * w->sure[s + j];
        }
        if (q < 1e-6f) q = 1e-6f;
        a.r /= q; a.i /= q;
        const float v0 = n0 * q2 / (q * q) + par(12, 0.0f) * n0, g = 1.0f / (n0 + v0);
        float *l = w->chan + k * bits, e[3], m[8], top = -1e30f;
        for (int b = 0; b < bits; b++) e[b] = w->code.l[k * bits + b] - l[b];     /* what the code alone says of it */
        for (int v = 0; v < nt; v++) {
            const struct cf z = w->cs[s][gray[v]], y = { z.r - a.r, z.i - a.i };
            m[v] = pw(z) / n0 - pw(y) * g;
            for (int b = 0; b < bits; b++) if (v >> (bits - 1 - b) & 1) m[v] += par(13, 1) * e[b];
            if (m[v] > top) top = m[v];
        }
        for (int v = 0; v < nt; v++) m[v] = ex(m[v] - top);
        for (int b = 0; b < bits; b++) {
            float one = 1e-9f, zero = 1e-9f;
            for (int v = 0; v < nt; v++) if (v >> (bits - 1 - b) & 1) one += m[v]; else zero += m[v];
            l[b] = par(14, 1) * logf(one / zero) - par(13, 1) * e[b];
        }
    }
}

/* the message is known: its tones, SNR, and the start and frequency to a small part of a symbol, from the phases */
static bool settle(struct fxd *d, bool osd)
{
    struct work *const w = d->w;
    if (!fx_code_payload(w->cw, d->hit.payload)) return false;
    if (d->c.ft4) {
        for (int i = 0; i < 10; i++) d->hit.payload[i] ^= kFT4_XOR_sequence[i];
        ft4_encode(d->hit.payload, w->tones);
    } else ft8_encode(d->hit.payload, w->tones);
    float s = 0.0f, n = 0.0f;
    for (int k = 0; k < d->nn; k++) {
        float lo[3] = { 1e30f, 1e30f, 1e30f };                           /* the quietest others: no neighbour, no spill */
        for (int t = 0; t < d->nt; t++) {
            const float p = pw(w->cs[k][t]);
            if (t == w->tones[k]) { s += p; continue; }
            if (p < lo[0]) { lo[2] = lo[1]; lo[1] = lo[0]; lo[0] = p; }
            else if (p < lo[1]) { lo[2] = lo[1]; lo[1] = p; }
            else if (p < lo[2]) lo[2] = p;
        }
        n += d->nt == 8 ? (lo[0] + lo[1] + lo[2]) / (3.0f * 0.3206f) : lo[0] * 3.0f;
    }
    float best = -1.0f, bt = d->dt, bf = 0.0f;
    for (int half = 0; half < 2; half++) {
        const float t0 = bt, f0 = bf, dt = half ? 0.0009f : 0.006f, df = half ? 0.002f : 0.012f;
        for (int a = -6; a <= 6; a++)
            for (int b = -4; b <= 4; b++) {
                const float tt = t0 + (float)a * dt, ff = f0 + (float)b * df;
                struct cf slope[8], st = turn(-ff), z = { 1.0f, 0.0f }, g = { 0.0f, 0.0f };
                for (int t = 0; t < d->nt; t++) slope[t] = turn(((float)t - 0.5f * (float)(d->nt - 1)) * tt);
                float p = 0.0f;
                for (int k = 0; k < d->nn; k++) {
                    const struct cf y = mul(mul(w->cs[k][w->tones[k]], slope[w->tones[k]]), z);
                    g.r += y.r; g.i += y.i;
                    z = mul(z, st);
                    if (k % 8 == 7 || k == d->nn - 1) { p += pw(g); g = (struct cf){ 0.0f, 0.0f }; }
                }
                if (p > best) { best = p; bt = tt; bf = ff; }
            }
    }
    d->dt = bt;
    d->df += bf;
    const float tone_hz = (float)FXD_RATE / (float)d->n, r = n > 0.0f ? (s - n) / n : 0.0f;
    d->hit.hz = ((float)d->cand[d->ci].bin * 0.5f + d->df) * tone_hz;
    d->hit.t = ((float)d->a0 + (d->m - MARG * SPS + d->dt * SPS) * (float)d->dec) / FXD_RATE;
    d->hit.snr = r > 0.0001f ? 10.0f * log10f(r * tone_hz / 2500.0f) : -30.0f;
    d->hit.osd = osd;
    return true;
}

/* ---- taking a decode out of the audio ---- */

struct wave { float ph, base; int k, i; };

static inline struct cf wave_next(const struct fxd *d, struct wave *v)
{
    const uint8_t *tn = d->w->tones;
    const int two = 2 * d->n, k = v->k, i = v->i;
    int j = (int)(v->ph + 0.5f);
    if (j >= two) j -= two;
    const float g = tn[k], up = k + 1 < d->nn ? (float)tn[k + 1] - g : 0.0f, was = k ? (float)tn[k - 1] - g : 0.0f;
    v->ph += v->base + 2.0f * (g + up * d->pul[i] + was * d->pul[d->n - 1 - i]);
    if (v->ph >= (float)two) v->ph -= (float)two;
    else if (v->ph < 0.0f) v->ph += (float)two;
    if (++v->i == d->n) { v->i = 0; v->k++; }
    return (struct cf){ d->tw[j].r, -d->tw[j].i };
}

static struct wave wave_start(const struct fxd *d)
{
    struct wave v = { .ph = 0.0f, .base = (float)(d->cand[d->ci].bin - d->n) + 2.0f * d->df };
    return v;
}

static int frame_at(const struct fxd *d) { return d->a0 + (int)lrintf((d->m - MARG * SPS + d->dt * SPS) * (float)d->dec); }

/* the carrier's size and phase, a quarter symbol at a time, smoothed */
static void fit(struct fxd *d)
{
    struct work *const w = d->w;
    struct wave v = wave_start(d);
    const int q = d->n / 4, blocks = d->nn * 4, at = frame_at(d);
    struct cf *const x = w->mix, *const raw = w->cd;
    for (int b = 0; b < blocks; b++) {
        get(d, at + b * q, q, x);
        struct cf a = { 0.0f, 0.0f };
        for (int i = 0; i < q; i++) {
            const struct cf y = wave_next(d, &v);
            a.r += x[i].r * y.r + x[i].i * y.i;
            a.i += x[i].i * y.r - x[i].r * y.i;
        }
        raw[b] = a;
    }
    for (int b = 0; b < blocks; b++) {
        struct cf a = { 0.0f, 0.0f };
        float n = 0.0f;
        for (int j = -AMP_W; j <= AMP_W; j++) {
            if (b + j < 0 || b + j >= blocks) continue;
            const float c = (float)(AMP_W + 1 - (j < 0 ? -j : j));
            a.r += raw[b + j].r * c; a.i += raw[b + j].i * c; n += c;
        }
        w->amp[b + 1] = (struct cf){ a.r / (n * (float)q), a.i / (n * (float)q) };
    }
    w->amp[0] = w->amp[1];
    w->amp[blocks + 1] = w->amp[blocks];
}

static void cut(struct fxd *d)
{
    struct work *const w = d->w;
    struct wave v = wave_start(d);
    const int q = d->n / 4, len = d->nn * d->n;
    const int64_t s0 = d->s0 + frame_at(d), end = d->at / FXD_BLOCK * FXD_BLOCK, start = end - (int64_t)(d->blocks - 1) * FXD_BLOCK;
    struct cf *const x = w->mix;
    int64_t loaded = -1;
    for (int i = 0; i < len; i++) {
        const struct cf y = wave_next(d, &v);
        const int64_t s = s0 + i, b = s / FXD_BLOCK;
        if (s < d->s0 || s < start || s >= end) continue;
        if (b != loaded) {
            if (loaded >= 0) store(d, (int)(loaded % d->blocks), x);
            loaded = b;
            get(d, (int)(b * FXD_BLOCK - d->s0), FXD_BLOCK, x);
        }
        const int h = i + q / 2, p = h / q;
        const float f = (float)(h - p * q) / (float)q;
        const struct cf a = { w->amp[p].r + f * (w->amp[p + 1].r - w->amp[p].r), w->amp[p].i + f * (w->amp[p + 1].i - w->amp[p].i) };
        struct cf *const o = x + (int)(s % FXD_BLOCK);
        o->r -= a.r * y.r - a.i * y.i;
        o->i -= a.r * y.i + a.i * y.r;
    }
    if (loaded >= 0) store(d, (int)(loaded % d->blocks), x);
    d->cnt.subtracted++;
    if (d->ncut < 64) { d->cut_lo[d->ncut] = d->hit.hz; d->cut_hi[d->ncut] = d->hit.hz + (float)(d->nt * FXD_RATE) / (float)d->n; d->ncut++; }
}

/* ---- the steps ---- */

static void search_from(struct fxd *d) { d->state = S_MAP; d->chunk = 0; d->row = 0; d->nc = 0; }

void fxd_start(struct fxd *d, int64_t s0)
{
    DBG("S\n");
    d->s0 = s0;
    d->pass = 0;
    d->ncut = d->ncut0 = 0;
    d->end0 = 0;
    search_from(d);
}

void fxd_take(struct fxd *d, bool subtract)
{
    if (d->state != S_WAIT) return;
    if (subtract && d->c.passes > 1) { d->state = S_FIT; return; }
    d->state = S_CAND;
    d->ci++;
}

static enum fxd_rc next_cand(struct fxd *d) { d->ci++; d->state = S_CAND; return FXD_MORE; }

static enum fxd_rc found(struct fxd *d, bool osd)
{
    if (!settle(d, osd)) return FXD_MORE;
    if (osd) d->cnt.osd++; else d->cnt.bp++;
    d->state = S_WAIT;
    return FXD_HIT;
}

enum fxd_rc fxd_step(struct fxd *d)
{
    if (d->state == S_IDLE) return FXD_DONE;
    if (d->at - d->s0 > (int64_t)(d->blocks - 4) * FXD_BLOCK) { d->state = S_IDLE; return FXD_DONE; }
    struct work *const w = d->w;
    switch (d->state) {
    case S_MAP:
        for (int k = 0; k < (d->c.ft4 ? 60 : 24) && d->row < d->rows; k++) map_row(d, d->row++);
        if (d->row < d->rows) return FXD_MORE;
        d->state = S_SCAN;
        d->lag = d->lag0;
        memset(d->best, 0, sizeof(float) * 2u * (size_t)d->cols);
        return FXD_MORE;
    case S_SCAN:
        for (int k = 0; k < 40 && d->lag <= d->lag1; k++) scan_lag(d, d->lag++);
        if (d->lag <= d->lag1) return FXD_MORE;
        chunk_cands(d);
        d->row = 0;
        d->state = S_MAP;
        d->chunk++;
        if (first_bin(d) <= d->b1) return FXD_MORE;
        d->state = S_CAND;
        d->ci = 0;
        d->end0 = (int)(d->at / FXD_BLOCK * FXD_BLOCK - d->s0);          /* the next pass looks at what this one lacked */
        d->ncut0 = d->ncut = 0;
        return FXD_MORE;
    case S_CAND: {
        if (d->ci >= d->nc) {
            if (++d->pass >= d->c.passes || (!d->ncut && d->end0 >= d->len)) { d->state = S_IDLE; return FXD_DONE; }
            d->ncut0 = d->ncut;
            search_from(d);
            return FXD_PASS;
        }
        const struct cand *c = &d->cand[d->ci];
        d->cnt.cands++;
        d->a0 = c->lag * (d->n / 4);
        const int g = d->c.ft4 ? 33 : 36, f = d->c.ft4 ? 1 : 0, len = d->c.ft4 ? 4 : 7;
        for (int s = f; s < d->nn; s += g)                               /* the Costas symbols and one each side */
            if (s + len <= d->nn) down(d, c->bin, (s - 1 + MARG) * SPS, (s + len + 1 + MARG) * SPS);
        if (!place(d)) return next_cand(d);
        d->cnt.synced++;
        d->state = S_READ;
        return FXD_MORE;
    }
    case S_READ:
        down(d, d->cand[d->ci].bin, 0, (d->nn + 2 * MARG) * SPS);
        read_all(d);
        d->set = 0;
        d->state = S_SOFT;
        return FXD_MORE;
    case S_SOFT: {
        /* one symbol, then three (FT4: four), then two */
        if (d->set < 3) {
            const int g = d->set == 0 ? 1 : d->set == 1 ? (d->c.ft4 ? 4 : 3) : 2;
            soft(d, g, w->llr[d->set]);
            if (!d->set) { memset(w->mixed, 0, sizeof w->mixed); memset(w->post, 0, sizeof w->post); }
            const float k = d->set == 0 ? par(8, 1) : d->set == 1 ? par(9, 1) : par(10, 1);
            for (int i = 0; i < FXC_N; i++) w->mixed[i] += k * w->llr[d->set][i];
        } else memcpy(w->llr[3], w->mixed, sizeof w->mixed);
        if (d->set == 3) for (int i = 0; i < FXC_N; i++) w->llr[3][i] /= par(8, 1) + par(9, 1) + par(10, 1);
        if (par(5, 1) != 1) for (int i = 0; i < FXC_N; i++) w->llr[d->set][i] *= par(5, 1);
        const bool ok = fx_code_bp(&w->code, w->llr[d->set], d->c.iters, w->cw, false);
        for (int i = 0; i < FXC_N; i++) w->post[i] += w->code.sum[i];
        if (ok && found(d, false) == FXD_HIT) return FXD_HIT;
        if (++d->set < (d->c.symbols < 3 ? d->c.symbols : par(7, 3))) return FXD_MORE;
        d->state = S_JOINT;
        d->set = 0;
        if (par(6, 6) > 0) return FXD_MORE;
        if (!d->c.osd) return next_cand(d);
        d->state = S_OSD;
        return FXD_MORE;
    }
    case S_JOINT: {
        if (!d->set) {
            for (int i = 0; i < FXC_N; i++) w->chan[i] = w->mixed[i] / (float)(d->c.symbols > 3 ? 3 : d->c.symbols);
            d->noise = noise_of(d);
            (void)fx_code_bp(&w->code, w->chan, 3, w->cw, false);
        }
        for (int k = 0; k < 3; k++) {
            joint(d);
            if (fx_code_bp(&w->code, w->chan, 3, w->cw, true) && found(d, false) == FXD_HIT) return FXD_HIT;
            if (++d->set >= par(6, 6)) {
                if (!d->c.osd) return next_cand(d);
                d->state = S_OSD;
                d->set = 0;
                return FXD_MORE;
            }
        }
        return FXD_MORE;
    }
    case S_OSD: {
        int hard;
        float dist;
        const int src = (int)par(0, 0);
        const float *l = d->c.symbols == 1 ? w->llr[0] : src == 0 ? w->mixed : src == 1 ? w->post : src == 5 ? w->llr[d->set] : src == 6 ? w->chan : src == 7 ? w->code.sum : src == 8 ? w->code.l : w->llr[src - 2];
#ifdef FXD_TUNE
        if (par(15, 0) > 0) { uint8_t pl[10]; fx_code_osd(&w->code, l, d->c.osd, (int)par(4, 4000), w->cw, &hard, &dist); DBG("O\t%d\t%.4f\t%d\n", hard, (double)dist, fx_code_payload(w->cw, pl)); }
#endif
        if (fx_code_osd(&w->code, l, d->c.osd, (int)par(4, 4000), w->cw, &hard, &dist) && hard <= par(2, 36) && dist < par(1, 0.09f) && found(d, true) == FXD_HIT) return FXD_HIT;
        if (src == 5 && ++d->set < 3) return FXD_MORE;
        return next_cand(d);
    }
    case S_FIT:
        fit(d);
        d->state = S_CUT;
        return FXD_MORE;
    case S_CUT:
        cut(d);
        return next_cand(d);
    default:
        return FXD_MORE;
    }
}
