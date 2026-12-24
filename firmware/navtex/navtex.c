/* SPDX-License-Identifier: GPL-3.0-or-later
 * PMR-171 open firmware: the NavTex receiver (see navtex.h).
 */
#include <math.h>
#include <string.h>
#include "navtex.h"

/* A-Z, CR, LF, letters, figures, space, blank, alpha, beta, RQ: ITU-R M.476-5
 * Tables 1 and 2 (M.625-4 Table 1), B = 1, the element sent first (bit
 * position 1) in bit 6. Checked against the texts (decoders-verify). */
const uint8_t navtex_code[NTX_NSYM] = {
    0x71, 0x27, 0x5C, 0x65, 0x35, 0x6C, 0x56, 0x4B, 0x59, 0x74, 0x3C, 0x53, 0x4E,
    0x4D, 0x47, 0x5A, 0x3A, 0x55, 0x69, 0x17, 0x39, 0x1E, 0x72, 0x2E, 0x6A, 0x63,
    0x0F, 0x1B, 0x2D, 0x36, 0x1D, 0x2B, 0x78, 0x66, 0x33,
};
/* the figures case of A-Z (M.476 Table 1); 0 where none: D is "who are you",
 * F, G and H are unassigned, J is the bell */
static const char figs_of[26] = {
    '-', '?', ':', 0, '3', 0, 0, 0, '8', 0, '(', ')', '.',
    ',', '9', '0', '1', '4', '\'', '5', '7', '=', '2', '/', '6', '+',
};

/* phasing (M.476 2.2 and 3.2.1.2): phasing signal 2 (RQ) in the DX slots,
 * phasing signal 1 (alpha) in the RX slots */
#define DX_PHASE NTX_RQ
#define RX_PHASE NTX_ALPHA
#define BAUD 100.0f
/* the lock: each place's fit averaged over about 16 characters; taken at this much over the mean of all 14 places, moved to
 * another when it is this much better, let go when this near the mean */
#define FIT_RATE 0.06f
#define LOCK_ON 0.15f
#define LOCK_MOVE 0.1f
#define LOCK_OFF 0.05f
#define FIT_TEXT 0.76f                 /* the last characters' fit for them to be printed */
#define SURE 0.005f                    /* the fourth strength over the fifth, of all fourteen: under it, a '*' */
#define CLOCK_AVG 0.01f                /* a bit: the clock's peak averaged over a second */
#define CLOCK_PULL 0.1f                /* a bit: how much of the clock's error is taken out */
enum { ST_IDLE, ST_HDR, ST_MSG };

int navtex_symbol(uint8_t word)
{
    for (int i = 0; i < NTX_NSYM; i++)
        if (navtex_code[i] == word) return i;
    return -1;
}

int navtex_text_words(char c, bool *figs, uint8_t out[2])
{
    int sym = -1, f = -1;
    if (c >= 'a' && c <= 'z') c = (char)(c - 32);
    if (c >= 'A' && c <= 'Z') { sym = c - 'A'; f = 0; }
    else if (c == '\r') sym = NTX_CR;
    else if (c == '\n') sym = NTX_LF;
    else if (c == ' ') sym = NTX_SP;
    else for (int i = 0; i < 26; i++) if (figs_of[i] && figs_of[i] == c) { sym = i; f = 1; }
    if (sym < 0) return 0;
    int n = 0;
    if (f >= 0 && f != (int)*figs) { out[n++] = navtex_code[f ? NTX_FIGS : NTX_LTRS]; *figs = f; }
    out[n++] = navtex_code[sym];
    return n;
}

void navtex_cfg_default(struct navtex_cfg *c, float fs)
{
    c->fs = fs; c->centre_hz = 1000.0f; c->invert = false; c->timeout_s = 10.0f;
}

bool navtex_init(struct navtex_rx *r, const struct navtex_cfg *c, navtex_cb cb, void *user)
{
    if (!cb || c->fs < 4000.0f || c->centre_hz < 300.0f || c->centre_hz > 0.4f * c->fs || c->timeout_s <= 0.0f) return false;
    memset(r, 0, sizeof *r);
    r->invert = c->invert;
    r->dec = (uint8_t)(c->fs / 1500.0f + 0.5f);
    if (c->fs > 96000.0f || r->dec < 1u) return false;
    const float rate = c->fs / (float)r->dec, w = 6.28318531f * c->centre_hz / c->fs, t = 6.28318531f * 85.0f / rate;
    r->nbox = (uint8_t)(rate / BAUD + 0.5f);
    if (r->nbox > NAVTEX_BOX) return false;
    r->step = BAUD / rate;
    r->osc[0] = r->tosc[0] = 1.0f;
    r->rot[0] = cosf(w); r->rot[1] = -sinf(w); r->trot[0] = cosf(t); r->trot[1] = -sinf(t);
    r->cb = cb; r->user = user;
    r->timeout = (uint32_t)(c->timeout_s * c->fs);
    r->phase = -1; r->gap = 4;
    return true;
}

bool navtex_locked(const struct navtex_rx *r) { return r->phase >= 0; }

/* a phasor a step on, kept on the unit circle */
static inline void turn(float o[2], const float w[2])
{
    const float re = o[0] * w[0] - o[1] * w[1], im = o[0] * w[1] + o[1] * w[0], g = 1.5f - 0.5f * (re * re + im * im);
    o[0] = re * g; o[1] = im * g;
}

static void end_msg(struct navtex_rx *r, bool complete)
{
    r->msg.complete = complete;
    r->state = ST_IDLE;
    r->cb(r->user, NAVTEX_MSG_END, 0, &r->msg);
}

static int dig(char c) { return c >= '0' && c <= '9' ? c - '0' : -1; }

static void on_char(struct navtex_rx *r, char c)
{
    r->cb(r->user, NAVTEX_CHAR, c, NULL);
    memmove(r->win, r->win + 1, 3);
    r->win[3] = c;
    bool zczc = memcmp(r->win, "ZCZC", 4) == 0;
    if (r->state != ST_IDLE) r->idle = 0;
    if (zczc) {
        if (r->state == ST_MSG) end_msg(r, false);
        r->state = ST_HDR; r->hdr_n = 0; r->idle = 0;
        return;
    }
    if (r->state == ST_HDR) {
        if (c == ' ' && r->hdr_n == 0) return;
        r->hdr[r->hdr_n++] = c;
        if (r->hdr_n < 4) return;
        memset(&r->msg, 0, sizeof r->msg);
        r->msg.station = r->hdr[0]; r->msg.subject = r->hdr[1];
        int a = dig(r->hdr[2]), b = dig(r->hdr[3]);
        r->msg.number = a >= 0 && b >= 0 ? 10 * a + b : -1;
        r->state = ST_MSG;
        memset(r->win, 0, 4);
        r->cb(r->user, NAVTEX_MSG_START, 0, &r->msg);
    } else if (r->state == ST_MSG) {
        r->msg.chars++;
        if (c == '*') r->msg.errors++;
        if (memcmp(r->win, "NNNN", 4) == 0) {
            r->msg.chars -= 4;                 /* the NNNN is not text */
            end_msg(r, true);
        }
    }
}

/* the k-th last bit */
static inline float bit(const struct navtex_rx *r, unsigned k) { return r->soft[(r->nb - 1u - k) & 63u]; }

/* the best of the 35 words for seven strengths, a[0] the first sent: the four largest are the B's. *sure: how far the
 * fourth is above the fifth; returned: how much of the strength agrees with the word, 1 when all of it does, given all */
static float word(const float a[7], uint8_t *w, float *sure)
{
    float s[7];
    for (int i = 0; i < 7; i++) {
        int j = i;
        for (; j > 0 && s[j - 1] < a[i]; j--) s[j] = s[j - 1];
        s[j] = a[i];
    }
    uint8_t v = 0; int n = 0;
    for (int i = 0; i < 7; i++) { const bool b = a[i] >= s[3] && n < 4; n += b; v = (uint8_t)(v << 1 | (b ? 1u : 0u)); }
    *w = v; *sure = s[3] - s[4];
    return s[0] + s[1] + s[2] + s[3] - s[4] - s[5] - s[6];
}

/* an RX slot has ended: the character from both copies */
static void on_slot(struct navtex_rx *r, uint8_t w, bool sure)
{
    const int v = navtex_symbol(w);
    if (v == NTX_ALPHA || v == NTX_BETA || v == NTX_RQ || v == NTX_BLANK) return;
    if (sure && v == NTX_LTRS) { r->figs = 0; return; }
    if (sure && v == NTX_FIGS) { r->figs = 1; return; }
    const char c = !sure || v < 0 ? '*' : v == NTX_CR ? '\r' : v == NTX_LF ? '\n' : v == NTX_SP ? ' '
           : r->figs ? figs_of[v] : (char)('A' + v);
    if (c) on_char(r, c);
}

static void on_bit(struct navtex_rx *r, float x)
{
    r->soft[r->nb++ & 63u] = x;
    if (r->nb < 42u) return;
    const unsigned q = r->nb % 14u;
    /* were this bit the end of an RX slot: its word and the DX copy 35 bits before, added */
    float a[7], all = 1e-30f, ph = 0.0f, pall = 1e-30f, sure; uint8_t w;
    for (unsigned i = 0; i < 7u; i++) {
        const float rx = bit(r, 6u - i), dx = bit(r, 41u - i), pr = bit(r, 13u - i);
        a[i] = rx + dx; all += fabsf(rx) + fabsf(dx);
        /* phasing: RX_PHASE in this slot, DX_PHASE in the one before */
        ph += (navtex_code[RX_PHASE] >> (6u - i) & 1u ? rx : -rx) + (navtex_code[DX_PHASE] >> (6u - i) & 1u ? pr : -pr);
        pall += fabsf(rx) + fabsf(pr);
    }
    const float fit = fmaxf(word(a, &w, &sure) / all, ph / pall);
    r->right[q] += (r->nb < 14u * 12u ? 1.0f / (float)(r->nb / 14u) : FIT_RATE) * (fit - r->right[q]);
    /* the best place takes over when it is clearly better than the one held; none is held when it no longer stands out */
    unsigned best = 0; float mean = 0.0f;
    for (unsigned i = 0; i < 14u; i++) { mean += r->right[i] / 14.0f; if (r->right[i] > r->right[best]) best = i; }
    if (r->phase < 0 ? r->right[best] > mean + LOCK_ON : best != (unsigned)r->phase && r->right[best] > r->right[r->phase] + LOCK_MOVE) r->phase = (int8_t)best;
    else if (r->phase >= 0 && r->right[r->phase] < mean + LOCK_OFF) r->phase = -1;
    if (r->phase != (int)q) return;
    /* the last few characters' fit: text gives 0.88 and more down to where half of it is lost, noise 0.63. Under 0.76 the
     * station has gone or faded: three '*' stand for the gap, then nothing until it is back */
    r->now += 0.3f * (fit - r->now);
    if (r->now > FIT_TEXT) r->gap = 0; else if (r->gap < 4u) r->gap++;
    if (r->gap < 4u && ph / pall < fit) on_slot(r, w, r->gap == 0u && sure > SURE * all);   /* not the phasing signals */
}

static void feed1(struct navtex_rx *r, float x)
{
    if (r->state != ST_IDLE && ++r->idle > r->timeout) {
        if (r->state == ST_MSG) end_msg(r, false);
        else r->state = ST_IDLE;
    }
    if (!(fabsf(x) < 1e7f)) x = 0.0f;   /* not a number, infinite or too large: it would stay in the sums for good */
    r->ai += x * r->osc[0]; r->aq += x * r->osc[1];
    turn(r->osc, r->rot);
    if (++r->k < r->dec) return;
    r->k = 0;
    const float i = r->ai, q = r->aq, c = r->tosc[0], s = r->tosc[1];
    r->ai = r->aq = 0.0f;
    turn(r->tosc, r->trot);
    const float t[4] = { i * c - q * s, i * s + q * c, i * c + q * s, q * c - i * s };   /* the upper tone, the lower */
    for (unsigned e = 0; e < 4u; e++) { r->sum[e] += t[e] - r->box[r->bp][e]; r->fresh[e] += t[e]; r->box[r->bp][e] = t[e]; }
    if (++r->bp >= r->nbox) { r->bp = 0; memcpy(r->sum, r->fresh, sizeof r->sum); memset(r->fresh, 0, sizeof r->fresh); }   /* fresh once a bit: no rounding builds up */
    float v = sqrtf(r->sum[0] * r->sum[0] + r->sum[1] * r->sum[1]) - sqrtf(r->sum[2] * r->sum[2] + r->sum[3] * r->sum[3]);
    if (r->invert) v = -v;
    /* the bit clock: the size of v peaks at the bits' ends; the place of the peak, over about a second, steers the clock */
    const float th = 6.28318531f * r->phase_b, g = r->step * CLOCK_AVG;
    r->zi += g * (fabsf(v) * cosf(th) - r->zi); r->zq += g * (fabsf(v) * sinf(th) - r->zq);
    r->phase_b += r->step;
    if (r->phase_b < 1.0f) return;
    r->phase_b -= 1.0f;
    on_bit(r, v);
    const float err = atan2f(r->zq, r->zi) * (CLOCK_PULL / 6.28318531f);
    r->phase_b -= err;
    const float ec = cosf(6.28318531f * err), es = sinf(6.28318531f * err), zi = r->zi;
    r->zi = zi * ec + r->zq * es; r->zq = r->zq * ec - zi * es;
}

void navtex_feed(struct navtex_rx *r, const float *x, size_t n)
{
    for (size_t i = 0; i < n; i++) feed1(r, x[i]);
}

void navtex_feed_s16(struct navtex_rx *r, const int16_t *x, size_t n)
{
    for (size_t i = 0; i < n; i++) feed1(r, (float)x[i] * (1.0f / 32768.0f));
}
