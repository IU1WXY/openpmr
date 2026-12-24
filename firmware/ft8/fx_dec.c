/* SPDX-License-Identifier: GPL-3.0-or-later
 * The FT8 and FT4 decoder over the kept audio: see fx_dec.h. */
#include "fx_dec.h"
#include <math.h>
#include <string.h>
#include "ft8/constants.h"
#include "ft8/encode.h"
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
#define BANDS 8                      /* parts of a piece of the map, for the noise */
#define AMP_W 5                      /* quarter symbols each side in the carrier's smoothing */

struct cf { float r, i; };
struct cand { int16_t bin; int8_t lag; uint8_t right; float score; };
struct wave { uint32_t ph, base; int k, i; };   /* a frame's wave at sample i of symbol k: its phase in turns of 2^32 */

/* the working room of one candidate; the search's map lies in the same place, never at the same time */
struct work {
    struct cf cd[(NNMAX + 2 * MARG) * SPS];
    struct cf mix[TAPS2 * 20 + MIXN];
    struct cf cs[NNMAX][8];
    struct cf amp[NNMAX * 4 + 2];
    float llr[4][FXC_N], mixed[FXC_N], post[FXC_N], chan[FXC_N];
    struct cf mean[NNMAX];
    struct cf part[21][4];
    float sure[NNMAX];
    struct fx_code code;
    uint8_t cw[FXC_N];
    uint8_t tones[NNMAX];
};

enum { S_IDLE, S_MAP, S_SCAN, S_CAND, S_READ, S_SOFT, S_JOINT, S_OSD, S_WAIT, S_FIT, S_CUT };

struct fxd {
    struct fxd_cfg c;
    /* geometry: n samples a symbol, nn symbols, nt tones */
    int n, nn, nt, dec, blocks, rows, cols, b0, b1, lag0, lag1, len, hop;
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
    int32_t *pul;                    /* the next symbol's share of the frequency, over a symbol: a tone in turns of 2^32 a sample */
    float fir2[TAPS2 * 20];
    struct cf ref[8][SPS];
    struct cf *in, *out;
    uint8_t *map;
    struct work *w;
    struct cand *cand;
    /* the decode */
    int64_t s0;
    int state, pass, chunk, row, lag, nc, ci, set;
    int end0;                        /* how much audio the last pass had */
    float *best;                     /* per column of the map: two best scores and their lags */
    int16_t *blag;
    float *line;
    float cut_lo[64], cut_hi[64];    /* what was subtracted in the pass before and in this one, Hz */
    int ncut0, ncut;
    float floor[2 * BANDS];          /* the noise of a tone and symbol, along the band */
    int a0;                          /* the candidate's start, in kept samples */
    float noise;                     /* a tone's noise power, one symbol */
    int right, from;
    struct wave wv;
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
    d->hop = d->n / 2;
    d->rows = (c->ft4 ? 22500 : 45000) / d->hop;
    d->len = (c->ft4 ? 22500 : 45000) - 2 * FXD_BLOCK;
    d->lag0 = c->ft4 ? -21 : -19;                                         /* 0.5 s before the slot; 1.5 s in FT8 */
    d->lag1 = c->ft4 ? 63 : 38;                                           /* 1.5 s into it; 3 s in FT8 */
    const int wide = d->b1 - d->b0 + 1, chunks = c->ft4 ? 1 : 2;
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
    TAKE(d->pul, sizeof(int32_t) * (size_t)d->n, 4);
    const float k = 2.0f * PI_F * (c->ft4 ? 1.0f : 2.0f) * sqrtf(2.0f / logf(2.0f));
    for (int i = 0; i < d->n; i++) {
        const float u = (float)i / (float)d->n - 1.5f;
        d->pul[i] = (int32_t)(0.5f * (erff(k * (u + 0.5f) / 2.0f) - erff(k * (u - 0.5f) / 2.0f)) * 4294967296.0f / (float)d->n);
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
    TAKE(d->cand, sizeof(struct cand) * c->cands, 4);
    TAKE(d->best, sizeof(float) * 2u * (size_t)d->cols, 4);
    TAKE(d->line, sizeof(float) * (size_t)(d->cols + 16), 4);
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
        *o++ = (int8_t)((int)(p + 128.5f) - 128);
        *o++ = (int8_t)((int)(q + 128.5f) - 128);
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

/* n samples from at (from the slot's start); what isn't there is silence. k: turned as they come, k half tones down,
 * the first by ph (both below 2 n) */
static void get(const struct fxd *d, int at, int n, struct cf *o, uint32_t ph, uint32_t k)
{
    const uint32_t two = 2u * (uint32_t)d->n;
    int64_t s = d->s0 + at;
    const int64_t end = d->at / FXD_BLOCK * FXD_BLOCK, start = end - (int64_t)d->blocks * FXD_BLOCK;
    while (n > 0) {
        int m = FXD_BLOCK - (int)(((s % FXD_BLOCK) + FXD_BLOCK) % FXD_BLOCK);
        if (m > n) m = n;
        if (s < 0 || at < 0 || s < start || s >= end) {
            if (at < 0 && m > -at) m = -at;
            for (int i = 0; i < m; i++) o[i] = (struct cf){ 0.0f, 0.0f };
        } else {
            const int b = (int)((s / FXD_BLOCK) % d->blocks);
            const float g = d->scale[b];
            const int8_t *p = d->ring + ((size_t)b * FXD_BLOCK + (size_t)(s % FXD_BLOCK)) * 2u;
            uint32_t j = ph;
            if (!k) for (int i = 0; i < m; i++) o[i] = (struct cf){ g * (float)p[2 * i], g * (float)p[2 * i + 1] };
            else for (int i = 0; i < m; i++) {
                const float a = g * (float)p[2 * i], b = g * (float)p[2 * i + 1];
                const struct cf t = d->tw[j];
                o[i] = (struct cf){ a * t.r - b * t.i, a * t.i + b * t.r };
                j += k;
                if (j >= two) j -= two;
            }
        }
        if (k) ph = (ph + (uint32_t)m * k) % two;
        o += m; s += m; at += m; n -= m;
    }
}

/* ---- the search ---- */

/* a power in a byte: 8 steps an octave from 2^-16 to 2^16; a full tone is 2^16 */
static inline uint8_t code_of(float p)
{
    union { float f; uint32_t u; } a = { .f = p };
    const int v = (int)(a.u >> 20) - (111 << 3);
    return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
}
static inline float power_of(uint8_t c)
{
    union { uint32_t u; float f; } a = { .u = ((uint32_t)c + (111u << 3)) << 20 | 1u << 19 };
    return a.f;
}

static int first_bin(const struct fxd *d) { return d->b0 + d->chunk * (d->cols - 2 * (d->nt - 1)); }

static inline struct cf add(struct cf a, struct cf b) { return (struct cf){ a.r + b.r, a.i + b.i }; }
static inline struct cf sub(struct cf a, struct cf b) { return (struct cf){ a.r - b.r, a.i - b.i }; }

/* one pass of a self-sorting transform: len points left to do in s interleaved ones, by radix r */
static inline __attribute__((always_inline)) void pass(const struct cf *tw, int s, int len, int r, const struct cf *restrict x, struct cf *restrict y)
{
    const int m = len / r, st = 2 * s;                                   /* tw turns once in 2 n */
    for (int p = 0; p < m; p++) {
        const struct cf w1 = tw[p * st], w2 = tw[2 * p * st], w3 = r > 3 ? tw[3 * p * st] : w1, w4 = r > 4 ? tw[4 * p * st] : w1;
        const struct cf *a = x + s * p;
        struct cf *o = y + s * r * p;
        const int h = s * m;
        for (int q = 0; q < s; q++, a++, o++) {
            if (r == 4) {
                const struct cf e = add(a[0], a[2 * h]), f = sub(a[0], a[2 * h]), g = add(a[h], a[3 * h]), k = sub(a[h], a[3 * h]);
                o[0] = add(e, g);
                o[s] = mul((struct cf){ f.r + k.i, f.i - k.r }, w1);
                o[2 * s] = mul(sub(e, g), w2);
                o[3 * s] = mul((struct cf){ f.r - k.i, f.i + k.r }, w3);
            } else if (r == 2) {
                o[0] = add(a[0], a[h]);
                o[s] = mul(sub(a[0], a[h]), w1);
            } else if (r == 3) {
                const struct cf e = add(a[h], a[2 * h]), k = sub(a[h], a[2 * h]), f = { a[0].r - 0.5f * e.r, a[0].i - 0.5f * e.i };
                const struct cf g = { 0.8660254f * k.i, -0.8660254f * k.r };
                o[0] = add(a[0], e);
                o[s] = mul(add(f, g), w1);
                o[2 * s] = mul(sub(f, g), w2);
            } else {
                const struct cf e = add(a[h], a[4 * h]), f = add(a[2 * h], a[3 * h]), g = sub(a[h], a[4 * h]), k = sub(a[2 * h], a[3 * h]);
                const struct cf u = { a[0].r + 0.309017f * e.r - 0.809017f * f.r, a[0].i + 0.309017f * e.i - 0.809017f * f.i };
                const struct cf v = { a[0].r - 0.809017f * e.r + 0.309017f * f.r, a[0].i - 0.809017f * e.i + 0.309017f * f.i };
                const struct cf c = { 0.9510565f * g.i + 0.5877853f * k.i, -0.9510565f * g.r - 0.5877853f * k.r };
                const struct cf z = { 0.5877853f * g.i - 0.9510565f * k.i, -0.5877853f * g.r + 0.9510565f * k.r };
                o[0] = add(a[0], add(e, f));
                o[s] = mul(add(u, c), w1);
                o[2 * s] = mul(add(v, z), w2);
                o[3 * s] = mul(sub(v, z), w3);
                o[4 * s] = mul(sub(u, c), w4);
            }
        }
    }
}

/* the spectrum of x's n samples, in x or y, whichever it says */
static struct cf *transform(const struct fxd *d, struct cf *x, struct cf *y)
{
    const uint8_t *f = (const uint8_t *)(d->n == 480 ? "\5\3\2\4\4" : "\3\3\4\4");
    for (int s = 1, len = d->n; *f; f++) {
        if (*f == 4) pass(d->tw, s, len, 4, x, y);
        else if (*f == 5) pass(d->tw, s, len, 5, x, y);
        else if (*f == 3) pass(d->tw, s, len, 3, x, y);
        else pass(d->tw, s, len, 2, x, y);
        s *= *f; len /= *f;
        struct cf *const t = x; x = y; y = t;
    }
    return x;
}

/* a row: the tones' powers over one symbol from row half symbols on. A place half way between two tones is read from the
 * two beside it, which stand opposite there: 0.9 dB under a transform of its own, for none of its time */
static void map_row(struct fxd *d, int row)
{
    const int n = d->n, bin = first_bin(d);
    uint8_t *o = d->map + (size_t)row * (size_t)d->cols;
    get(d, row * d->hop, n, d->in, 0u, 0u);
    const struct cf *const f = transform(d, d->in, d->out);
    for (int j = 0; j < d->cols; j++) {
        const int k = (bin + j + n) % (2 * n), i = k >> 1;               /* from the middle, 1500 Hz: n half tones */
        struct cf a = f[i];
        if (k & 1) {
            const struct cf b = f[i + 1 == n ? 0 : i + 1];
            a = (struct cf){ 0.70711f * (a.r - b.r), 0.70711f * (a.i - b.i) };
        }
        o[j] = code_of(pw(a));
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
    float *const all = (float *)(void *)d->out, *const line = d->line, *const t = d->line + 16;
    const int nf = d->cols - 2 * (d->nt - 1);
    memset(line, 0, sizeof(float) * (size_t)(d->cols + 16));
    memset(all, 0, sizeof(float) * (size_t)d->cols);
    for (int s = 0; s < d->nn; s++) {
        const int w = sync_tone(d, s), r = lag + 2 * s;
        if (w < 0 || r < 0 || r >= d->rows) continue;
        const uint8_t *p = d->map + (size_t)r * (size_t)d->cols;
        float *const to = line + 16 - 2 * w;                             /* so the wanted tone's power lands on its lowest tone */
        for (int j = 0; j < d->cols; j++) { const float v = power_of(p[j]); all[j] += v; to[j] += v; }
    }
    for (int j = 0; j < nf; j++) {
        float o = 0.0f;
        for (int k = 0; k < d->nt; k++) o += all[j + 2 * k];
        o -= t[j];
        const float s = o > 0.0f ? t[j] * (float)(d->nt - 1) / o : 0.0f;
        float *const b = d->best + 2 * j;
        int16_t *const l = d->blag + 2 * j;
        if (b[0] > 0.0f && lag - l[0] <= 1) { if (s > b[0]) { b[0] = s; l[0] = (int16_t)lag; } }
        else if (s > b[0]) { b[1] = b[0]; l[1] = l[0]; b[0] = s; l[0] = (int16_t)lag; }
        else if (s > b[1]) { b[1] = s; l[1] = (int16_t)lag; }
    }
}

/* a subtraction from i0 on reached lo to hi, or came as near as room */
static bool changed(const struct fxd *d, int i0, int i1, float lo, float hi, float room)
{
    for (int i = i0; i < i1; i++) if (hi > d->cut_lo[i] - room && lo < d->cut_hi[i] + room) return true;
    return false;
}

/* how many Costas tones are the strongest of their symbol in the map: a frame shows most, noise two or three */
static int map_right(const struct fxd *d, int j, int lag)
{
    int right = 0;
    for (int s = 0; s < d->nn; s++) {
        const int w = sync_tone(d, s), r = lag + 2 * s;
        if (w < 0 || r < 0 || r >= d->rows) continue;
        const uint8_t *p = d->map + (size_t)r * (size_t)d->cols + j;
        int k = 0;
        while (k < d->nt && (k == w || p[2 * k] < p[2 * w])) k++;
        right += k == d->nt;
    }
    return right;
}

static void add_cand(struct fxd *d, int bin, int lag, int right, float score)
{
    int i = d->nc;
    for (int j = 0; j < d->nc; j++) {
        const struct cand *c = &d->cand[j];
        if (c->bin - bin > 1 || bin - c->bin > 1 || c->lag - lag > 1 || lag - c->lag > 1) continue;
        if (c->score >= score) return;
        memmove(&d->cand[j], &d->cand[j + 1], sizeof(struct cand) * (size_t)(d->nc - j - 1));
        d->nc--; j--;
    }
    i = d->nc;
    if (i == d->c.cands) { if (d->cand[i - 1].score >= score) return; i--; d->nc--; }
    for (; i > 0 && d->cand[i - 1].score < score; i--) d->cand[i] = d->cand[i - 1];
    d->cand[i] = (struct cand){ (int16_t)bin, (int8_t)lag, (uint8_t)right, score };
    d->nc++;
}

/* the noise along the band: a tenth of the map's powers lie under 0.105 of its mean, a crowded band's too */
static void noise_floor(struct fxd *d)
{
    const int wide = d->cols / BANDS;
    for (int b = 0; b < BANDS; b++) {
        uint16_t *const n = (uint16_t *)(void *)d->out;
        memset(n, 0, 256 * sizeof *n);
        int all = 0, at = 0, sum = 0;
        for (int r = 0; r < d->rows; r++) {
            const uint8_t *p = d->map + (size_t)r * (size_t)d->cols + b * wide;
            for (int j = 0; j < wide; j += 2) n[p[j]]++;
        }
        n[0] = 0;                                                        /* silence isn't noise */
        for (int i = 0; i < 256; i++) all += n[i];
        while (at < 255 && (sum += n[at]) * 10 < all) at++;
        d->floor[d->chunk * BANDS + b] = power_of((uint8_t)at) / (0.10536f * (float)(d->dec * d->dec));
    }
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
            if (d->pass && lag * d->hop + d->nn * d->n <= d->end0 && !changed(d, 0, d->ncut0, hz, hz + 2.0f * (float)d->nt * half, NEAR_HZ)) continue;
            const int right = map_right(d, j, lag);
            if (d->best[2 * j + k] + 0.25f * (float)right < par(11, d->c.ft4 ? 3.8f : 4.0f)) continue;
            add_cand(d, b + j, lag, right, d->best[2 * j + k]);
        }
}

/* ---- one candidate ---- */

/* samples m0 to m1 of the candidate, SPS a symbol, symbol 0 at MARG * SPS */
static void down(struct fxd *d, int bin, int m0, int m1)
{
    struct work *const w = d->w;
    const int D = d->dec, L = TAPS2 * D, two = 2 * d->n, step = MIXN / D;
    const int k = ((bin + d->nt - 1 - d->n) % two + two) % two;          /* the middle of the tones, half tones a turn of 2 n */
    int at = d->a0 + (m0 - MARG * SPS) * D - (TAPS2 - 1) * D / 2;
    int ph = (int)((((int64_t)k * (int64_t)(at - d->a0)) % two + two) % two), have = 0;
    for (int m = m0; m < m1; ) {
        const int need = have ? MIXN : L - D + MIXN;
        struct cf *const p = w->mix + (have ? L - D : 0);
        get(d, at, need, p, (uint32_t)ph, (uint32_t)k);
        ph = (int)((uint32_t)(ph + need * k) % (uint32_t)two);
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

/* tone t of the symbol in x */
static struct cf tone(const struct fxd *d, const struct cf *x, int t)
{
    const struct cf *ref = d->ref[t];
    struct cf a = { 0.0f, 0.0f };
    for (int i = 0; i < SPS; i++) {
        a.r += x[i].r * ref[i].r - x[i].i * ref[i].i;
        a.i += x[i].r * ref[i].i + x[i].i * ref[i].r;
    }
    return a;
}

static void rotor(struct cf rot[SPS], float df) { for (int i = 0; i < SPS; i++) rot[i] = turn(-df * ((float)i + 0.5f) / SPS); }

/* the Costas tones' power with the frame at sample m; FT4's four are added as one long one. part, when given, gets the
 * sums over each quarter of each of them, for another frequency without the samples */
static float sync_power(const struct fxd *d, int m, struct cf (*part)[4])
{
    struct cf g = { 0.0f, 0.0f };
    float s = 0.0f;
    int c = 0;
    for (int k = 0; k < d->nn; k++) {
        const int w = sync_tone(d, k);
        if (w < 0) continue;
        const struct cf *x = d->w->cd + m + k * SPS, *ref = d->ref[w];
        struct cf a = { 0.0f, 0.0f };
        for (int q = 0; q < 4; q++) {
            struct cf b = { 0.0f, 0.0f };
            for (int i = 0; i < SPS / 4; i++, x++, ref++) {
                b.r += x->r * ref->r - x->i * ref->i;
                b.i += x->r * ref->i + x->i * ref->r;
            }
            if (part) part[c][q] = b;
            a.r += b.r; a.i += b.i;
        }
        c++;
        if (!d->c.ft4) { s += pw(a); continue; }
        if (k & 1) { g.r -= a.r; g.i -= a.i; } else { g.r += a.r; g.i += a.i; }
        if (sync_tone(d, k + 1) < 0) { s += pw(g); g = (struct cf){ 0.0f, 0.0f }; }
    }
    return s;
}

/* the same power df tones up, from the quarters */
static float sync_moved(const struct fxd *d, struct cf (*part)[4], float df)
{
    struct cf rot[4], g = { 0.0f, 0.0f };
    for (int q = 0; q < 4; q++) rot[q] = turn(-df * ((float)q + 0.5f) * 0.25f);
    const struct cf sym = turn(-df);
    float s = 0.0f;
    const int each = d->c.ft4 ? 4 : 7, all = d->c.ft4 ? 16 : 21;
    struct cf z = { 1.0f, 0.0f };
    for (int c = 0; c < all; c++) {
        struct cf a = { 0.0f, 0.0f };
        for (int q = 0; q < 4; q++) { const struct cf b = mul(part[c][q], rot[q]); a.r += b.r; a.i += b.i; }
        if (!d->c.ft4) { s += pw(a); continue; }
        a = mul(a, z);
        z = mul(z, sym);
        if (c & 1) { g.r -= a.r; g.i -= a.i; } else { g.r += a.r; g.i += a.i; }
        if (c % each == each - 1) { s += pw(g); g = (struct cf){ 0.0f, 0.0f }; z = (struct cf){ 1.0f, 0.0f }; }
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
    struct work *const w = d->w;
    float v[11], best = -1.0f;
    int at = MARG * SPS, i0 = 0;
    const float st = d->c.ft4 ? 0.06f : 0.08f;
    for (int i = 0; i < 7; i++) {                                        /* time and frequency at once: FT4's four long tones lose all by one alone */
        (void)sync_power(d, at + 2 * i - 6, w->part);
        for (int j = -2; j <= 2; j++) { const float p = sync_moved(d, w->part, (float)(2 * j) * st); if (p > best) { best = p; i0 = i; } }
    }
    at += 2 * i0 - 6;
    for (int half = 0; half < 2; half++) {                               /* the frequency, then the time again, then both finer */
        (void)sync_power(d, at, w->part);
        best = -1.0f;
        for (int i = 0; i < 11; i++) { v[i] = sync_moved(d, w->part, (float)(i - 5) * st); if (v[i] > best) { best = v[i]; i0 = i; } }
        d->df = ((float)(i0 - 5) + (i0 > 0 && i0 < 10 ? vertex(v[i0 - 1], v[i0], v[i0 + 1]) : 0.0f)) * st;
        if (half) break;
        best = -1.0f;
        for (int i = 0; i < 3; i++) {
            (void)sync_power(d, at + i - 1, w->part);
            v[i] = sync_moved(d, w->part, d->df);
            if (v[i] > best) { best = v[i]; i0 = i; }
        }
        at += i0 - 1;
        d->dt = vertex(v[0], v[1], v[2]);
        d->dt = i0 == 1 ? d->dt / SPS : 0.0f;
    }
    d->m = (float)at;
    struct cf rot[SPS];
    rotor(rot, d->df);
    int right = 0;
    for (int k = 0; k < d->nn; k++) {
        const int c = sync_tone(d, k);
        if (c < 0) continue;
        struct cf y[SPS];
        for (int i = 0; i < SPS; i++) y[i] = mul(w->cd[at + k * SPS + i], rot[i]);
        const float p = pw(tone(d, y, c));
        int t = 0;
        while (t < d->nt && (t == c || pw(tone(d, y, t)) < p)) t++;
        right += t == d->nt;
    }
    DBG("C\t%.2f\t%.3f\t%d\t%.2f\t%d\n", (double)(((float)d->cand[d->ci].bin * 0.5f + d->df) * FXD_RATE / (float)d->n), (double)(((float)d->a0 + (d->m - MARG * SPS + d->dt * SPS) * (float)d->dec) / FXD_RATE - 0.5f), right, (double)d->cand[d->ci].score, d->cand[d->ci].right);
    d->right = right;
    return right >= par(3, d->c.ft4 ? 8 : 9);
}

/* every tone of every symbol, phases as from the frame's start */
static void read_all(struct fxd *d)
{
    struct cf rot[SPS], y[SPS];
    rotor(rot, d->df);
    for (int k = 0; k < d->nn; k++) {
        const struct cf z = turn(-d->df * (float)k + ((k & 1) ? 0.5f : 0.0f)), *x = d->w->cd + (int)d->m + k * SPS;
        for (int i = 0; i < SPS; i++) y[i] = mul(x[i], rot[i]);
        for (int t = 0; t < d->nt; t++) d->w->cs[k][t] = mul(tone(d, y, t), z);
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

/* the known tones' power, eight symbols added at a time, were the frame tt symbols later and ff tones higher */
static float lined_up(const struct fxd *d, float tt, float ff)
{
    struct cf slope[8], z = { 1.0f, 0.0f }, g = { 0.0f, 0.0f };
    const struct cf st = turn(-ff);
    float p = 0.0f;
    for (int t = 0; t < d->nt; t++) slope[t] = turn(((float)t - 0.5f * (float)(d->nt - 1)) * tt);
    for (int k = 0; k < d->nn; k++) {
        const int t = d->w->tones[k];
        const struct cf y = mul(mul(d->w->cs[k][t], slope[t]), z);
        g.r += y.r; g.i += y.i;
        z = mul(z, st);
        if (k % 8 == 7 || k == d->nn - 1) { p += pw(g); g = (struct cf){ 0.0f, 0.0f }; }
    }
    return p;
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
    const int bits = d->c.ft4 ? 2 : 3, data = d->c.ft4 ? 87 : 58, nt = d->nt, W = d->c.ft4 ? 8 : 4;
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
        const float v0 = n0 * q2 / (q * q) + par(12, 0.2f) * n0, g = 1.0f / (n0 + v0);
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
    float bt = d->dt, bf = 0.0f;
    static const float step[] = { 0.012f, 0.006f, 0.004f, 0.0015f };     /* frequency, time, and both again finer */
    for (int q = 0; q < 4; q++) {
        float best = -1.0f, at = 0.0f;
        for (int a = -6; a <= 6; a++) {
            const float p = lined_up(d, bt + (q & 1 ? (float)a * step[q] : 0.0f), bf + (q & 1 ? 0.0f : (float)a * step[q]));
            if (p > best) { best = p; at = (float)a * step[q]; }
        }
        if (q & 1) bt += at; else bf += at;
    }
    d->dt = bt;
    d->df += bf;
    const int nf = d->cols - 2 * (d->nt - 1), from = d->cand[d->ci].bin - d->b0;
    const float fl = d->floor[from / nf * BANDS + (from % nf) * BANDS / d->cols] * (float)d->nn;
    if (n > fl && fl > 0.0f) n = fl;                                     /* a strong frame's own spill isn't noise */
    const float tone_hz = (float)FXD_RATE / (float)d->n, r = n > 0.0f ? (s - n) / n : 0.0f;
    d->hit.hz = ((float)d->cand[d->ci].bin * 0.5f + d->df) * tone_hz;
    d->hit.t = ((float)d->a0 + (d->m - MARG * SPS + d->dt * SPS) * (float)d->dec) / FXD_RATE;
    d->hit.snr = r > 0.0001f ? 10.0f * log10f(r * tone_hz / 2500.0f) : -30.0f;
    d->hit.osd = osd;
    return true;
}

/* ---- taking a decode out of the audio ---- */

/* the wave's next n samples */
static void wave(const struct fxd *d, struct wave *v, struct cf *o, int n)
{
    const uint8_t *tn = d->w->tones;
    const uint32_t two = 2u * (uint32_t)d->n, tone_step = (uint32_t)(4294967296.0f / (float)d->n);
    uint32_t ph = v->ph;
    while (n > 0) {
        const int k = v->k, i0 = v->i, m = d->n - i0 < n ? d->n - i0 : n;
        const int32_t up = k + 1 < d->nn ? tn[k + 1] - tn[k] : 0, was = k ? tn[k - 1] - tn[k] : 0;
        const uint32_t st = v->base + tone_step * tn[k];
        const int32_t *a = d->pul + i0, *b = d->pul + d->n - 1 - i0;
        for (int i = 0; i < m; i++) {
            const struct cf *t = d->tw + ((ph >> 16) * two >> 16);
            o->r = t->r; o->i = -t->i; o++;
            ph += st + (uint32_t)(up * *a++) + (uint32_t)(was * *b--);
        }
        n -= m;
        v->i += m;
        if (v->i == d->n) { v->i = 0; v->k++; }
    }
    v->ph = ph;
}

static struct wave wave_start(const struct fxd *d)
{
    const float turns = ((float)(d->cand[d->ci].bin - d->n) + 2.0f * d->df) / (float)(2 * d->n);   /* a sample, from 1500 Hz */
    return (struct wave){ .ph = 0u, .base = (uint32_t)(int32_t)(turns * 4294967296.0f) };
}

static int frame_at(const struct fxd *d) { return d->a0 + (int)lrintf((d->m - MARG * SPS + d->dt * SPS) * (float)d->dec); }

/* the carrier's size and phase, a quarter symbol at a time, smoothed */
static void fit(struct fxd *d)
{
    struct work *const w = d->w;
    struct wave v = wave_start(d);
    const int q = d->n / 4, blocks = d->nn * 4, at = frame_at(d);
    struct cf *const x = w->mix, *const y = w->mix + FXD_BLOCK, *const raw = w->cd;
    for (int b = 0; b < blocks; b++) {
        get(d, at + b * q, q, x, 0u, 0u);
        wave(d, &v, y, q);
        struct cf a = { 0.0f, 0.0f };
        for (int i = 0; i < q; i++) {
            a.r += x[i].r * y[i].r + x[i].i * y[i].i;
            a.i += x[i].i * y[i].r - x[i].r * y[i].i;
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
    d->from = 0;
    d->wv = wave_start(d);
}

/* the wave taken out of the audio, a third of the frame a call. True when it's all out */
static bool cut(struct fxd *d)
{
    struct work *const w = d->w;
    const int q = d->n / 4, len = d->nn * d->n, stop = d->from + len / 3 + 1;
    const int64_t s0 = d->s0 + frame_at(d), end = d->at / FXD_BLOCK * FXD_BLOCK, start = end - (int64_t)(d->blocks - 1) * FXD_BLOCK;
    struct cf *const x = w->mix, *const y = w->mix + FXD_BLOCK;
    int i = d->from;
    while (i < len && i < stop) {
        const int64_t s = s0 + i, b = (s < 0 ? s - FXD_BLOCK + 1 : s) / FXD_BLOCK;
        const int o = (int)(s - b * FXD_BLOCK);
        int n = FXD_BLOCK - o;
        if (n > len - i) n = len - i;
        wave(d, &d->wv, y, n);
        if (b * FXD_BLOCK >= d->s0 && b * FXD_BLOCK >= start && s < end) {
            get(d, (int)(b * FXD_BLOCK - d->s0), FXD_BLOCK, x, 0u, 0u);
            for (int j = 0; j < n; ) {
                const int h = i + j + q / 2, p = h / q, r = h - p * q, m = q - r < n - j ? q - r : n - j;
                const struct cf st = { (w->amp[p + 1].r - w->amp[p].r) / (float)q, (w->amp[p + 1].i - w->amp[p].i) / (float)q };
                struct cf a = { w->amp[p].r + (float)r * st.r, w->amp[p].i + (float)r * st.i };
                for (int k = j; k < j + m; k++) {
                    x[o + k].r -= a.r * y[k].r - a.i * y[k].i;
                    x[o + k].i -= a.r * y[k].i + a.i * y[k].r;
                    a.r += st.r; a.i += st.i;
                }
                j += m;
            }
            store(d, (int)(b % d->blocks), x);
        }
        i += n;
    }
    d->from = i;
    if (i < len) return false;
    d->cnt.subtracted++;
    if (d->ncut < 64) { d->cut_lo[d->ncut] = d->hit.hz; d->cut_hi[d->ncut] = d->hit.hz + (float)(d->nt * FXD_RATE) / (float)d->n; d->ncut++; }
    return true;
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
    if (subtract && d->pass + 1 < d->c.passes && d->hit.snr > par(5, -17.0f)) { d->state = S_FIT; return; }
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

#ifdef FXD_TUNE
int fxd_dbg_state;
static enum fxd_rc step(struct fxd *d);
enum fxd_rc fxd_step(struct fxd *d) { const enum fxd_rc r = step(d); fxd_dbg_state = d->state; return r; }
static enum fxd_rc step(struct fxd *d)
#else
enum fxd_rc fxd_step(struct fxd *d)
#endif
{
    if (d->state == S_IDLE) return FXD_DONE;
    if (d->at - d->s0 > (int64_t)(d->blocks - 4) * FXD_BLOCK) { d->state = S_IDLE; return FXD_DONE; }
    struct work *const w = d->w;
    switch (d->state) {
    case S_MAP:
        for (int k = 0; k < (d->c.ft4 ? 64 : 16) && d->row < d->rows; k++) map_row(d, d->row++);
        if (d->row < d->rows) return FXD_MORE;
        d->state = S_SCAN;
        d->lag = d->lag0;
        memset(d->best, 0, sizeof(float) * 2u * (size_t)d->cols);
        return FXD_MORE;
    case S_SCAN:
        for (int k = 0; k < 20 && d->lag <= d->lag1; k++) scan_lag(d, d->lag++);
        if (d->lag <= d->lag1) return FXD_MORE;
        chunk_cands(d);
        noise_floor(d);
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
        const float tone_hz = (float)FXD_RATE / (float)d->n, lo = 0.5f * (float)c->bin * tone_hz;
        /* the audio here is not what the search saw any more: the next pass looks again */
        if (d->pass + 1 < d->c.passes && changed(d, 0, d->ncut, lo, lo + (float)d->nt * tone_hz, 0.0f)) return next_cand(d);
        d->cnt.cands++;
        d->a0 = c->lag * d->hop;
        const int g = d->c.ft4 ? 33 : 36, f = d->c.ft4 ? 1 : 0, len = d->c.ft4 ? 4 : 7;
        for (int s = f; s < d->nn; s += g)                               /* the Costas symbols and half of one each side */
            if (s + len <= d->nn) down(d, c->bin, (s + MARG) * SPS - SPS / 2, (s + len + MARG) * SPS + SPS / 2);
        if (!place(d)) return next_cand(d);
        d->cnt.synced++;
        d->set = 0;
        d->state = S_READ;
        return FXD_MORE;
    }
    case S_READ: {                                                       /* the symbols between, a group a call */
        const int g = d->c.ft4 ? 33 : 36, f = d->c.ft4 ? 1 : 0, len = d->c.ft4 ? 4 : 7, s = f + g * d->set;
        if (s + g < d->nn) {
            down(d, d->cand[d->ci].bin, (s + len + MARG) * SPS + SPS / 2, (s + g + MARG) * SPS - SPS / 2);
            d->set++;
            if (d->c.ft4 && d->set == 1) { memset(w->cd, 0, sizeof(struct cf) * (SPS + SPS / 2)); memset(w->cd + (d->nn + MARG) * SPS - SPS / 2, 0, sizeof(struct cf) * (SPS + SPS / 2)); }
            return FXD_MORE;
        }
        read_all(d);
        d->set = 0;
        d->state = S_SOFT;
        return FXD_MORE;
    }
    case S_SOFT: {
        /* one symbol, then three (FT4: four), then two */
        if (d->set < 3) {
            const int g = d->set == 0 ? 1 : d->set == 1 ? (d->c.ft4 ? 4 : 3) : 2;
            soft(d, g, w->llr[d->set]);
            if (!d->set) { memset(w->mixed, 0, sizeof w->mixed); memset(w->post, 0, sizeof w->post); }
            const float k = d->set == 0 ? 1.0f : d->set == 1 ? 1.0f : 1.0f;
            for (int i = 0; i < FXC_N; i++) w->mixed[i] += k * w->llr[d->set][i];
        } else memcpy(w->llr[3], w->mixed, sizeof w->mixed);
        if (d->set == 3) for (int i = 0; i < FXC_N; i++) w->llr[3][i] /= 1.0f + 1.0f + 1.0f;
        const bool ok = (d->set == 0 || par(7, 0) > 0) && fx_code_bp(&w->code, w->llr[d->set], d->c.iters, w->cw, false);
        if (ok && found(d, false) == FXD_HIT) return FXD_HIT;
        if (++d->set < (d->c.symbols < 3 ? d->c.symbols : 3)) return FXD_MORE;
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
                if (!d->c.osd || d->right < par(8, d->c.ft4 ? 10 : 9)) return next_cand(d);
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
        const int src = (int)par(0, 9);
        const float *l = d->c.symbols == 1 ? w->llr[0] : src == 0 ? w->mixed : src == 1 ? w->post : src == 5 ? w->llr[d->set] : src == 6 ? w->chan : src == 9 ? (d->set == 0 ? w->chan : d->set == 1 ? w->code.l : w->mixed) : src == 7 ? w->code.sum : src == 8 ? w->code.l : w->llr[src - 2];
#ifdef FXD_TUNE
        if (par(15, 0) > 0) { uint8_t pl[10]; fx_code_osd(&w->code, l, d->c.osd, (int)par(4, 4000), w->cw, &hard, &dist); DBG("O\t%d\t%.4f\t%d\t%d\n", hard, (double)dist, fx_code_payload(w->cw, pl), w->code.bad); }
#endif
        if (fx_code_osd(&w->code, l, d->c.osd, (int)par(4, 4000), w->cw, &hard, &dist) && hard <= par(2, 36) && dist < par(1, 0.055f) && found(d, true) == FXD_HIT) return FXD_HIT;
        if ((src == 5 || src == 9) && ++d->set < 3) return FXD_MORE;
        return next_cand(d);
    }
    case S_FIT:
        fit(d);
        d->state = S_CUT;
        return FXD_MORE;
    case S_CUT:
        return cut(d) ? next_cand(d) : FXD_MORE;
    default:
        return FXD_MORE;
    }
}
