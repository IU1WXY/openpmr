/* RTTY receive: see textrx.h */
#include <math.h>
#include <string.h>
#include "textrx.h"
/* the squelch: averages over 0.7 s, open over the first ratio, shut under the second (noise alone: about 1.8) */
#define SQ_RATE 0.003f
#define SQ_OPEN 2.2f
#define SQ_SHUT 1.98f
/* a character's own bits, the weaker tone over the stronger in 255ths: it needs the first with the squelch open, the
 * second where the squelch has only just opened or is about to shut */
#define REST_MAX 128u
#define REST_CLEAR 64u
#define ATC_LEAST 0.3f                  /* a tone's level is taken as this share of the other's at the least */

/* ITA2 by code, the first bit sent lowest; figures as US teleprinters print them */
static const char LTRS[33] = "\0E\nA SIU\rDRJNFCKTZLWHYPQOBG\0MXV\0";
static const char FIGS[33] = "\0" "3\n- \a87\r$4',!:(5\")2#6019?&\0./;\0";
enum { B_FIGS = 0x1B, B_LTRS = 0x1F, B_SPACE = 0x04 };

char rttyrx_baudot(uint8_t code, bool figs)
{
    code &= 0x1Fu;
    const char c = figs ? FIGS[code] : LTRS[code];
    return c == '\a' ? '\0' : c;
}

void rttyrx_init(struct rttyrx *d, const struct rttyrx_cfg *cfg, textrx_char_cb out, void *user)
{
    memset(d, 0, sizeof *d);
    d->out = out; d->user = user; d->cfg = *cfg;
    textrx_nco_set(&d->nco, cfg->mark_hz + 0.5f * cfg->shift, (float)TEXTRX_FS);
    textrx_nco_set(&d->tone, 0.5f * cfg->shift, (float)RTTYRX_RATE);
    const float spb = (float)RTTYRX_RATE / cfg->baud;             /* 1500 Hz samples a bit */
    d->dec = 1u;
    while (spb / (float)d->dec > (float)RTTYRX_TBIT + 0.4f) d->dec++;
    const float tb = spb / (float)d->dec;                         /* ticks a bit */
    d->tbit = (uint8_t)(tb + 0.5f);
    for (unsigned i = 0; i < 8u; i++) d->at[i] = (uint8_t)((float)i * tb + 0.5f);
}

static void character(struct rttyrx *d, uint8_t code)
{
    if (code == B_FIGS) { d->figs = true; return; }               /* key: figures */
    if (code == B_LTRS) { d->figs = false; return; }
    const char c = rttyrx_baudot(code, d->figs);
    if (code == B_SPACE && d->cfg.usos) d->figs = false;
    if (c) d->out(d->user, c);
}

/* Where the characters are. Every tick is the end of a character (a start bit, five bits, a stop bit) or of a stretch of
 * mark, and the path that explains the whole signal best is kept: its score at a tick is the better of the score a tick
 * ago with this tick as mark, and the score seven bits ago with a character since. So one bad start or stop bit does not
 * throw the characters after it, as it does when each start bit is hunted for alone. Characters come out once the path
 * is 2.5 characters old (0.4 s), when later ones hardly change it. */
#define HOW_CHAR 0x20u
#define HOW_OPEN 0x40u                  /* the squelch was open */
#define HOW_CLEAR 0x80u                 /* its seven bits are clear by themselves: the weaker tone little beside the stronger */
static void tick(struct rttyrx *d, float v, float rest)
{
    const uint32_t n = d->n++;
    #define V(back) d->v[(n - (back)) % RTTYRX_RING]
    #define S(back) d->s[(n - (back)) % RTTYRX_RING]
    d->v[n % RTTYRX_RING] = v; d->rest[n % RTTYRX_RING] = (uint8_t)(255.0f * rest);
    /* the bit in the middle of whose sum this tick lies ended half a bit ago: the score runs that far behind */
    const float mark = S(1) + V(0);
    const unsigned h = d->tbit / 2u;
    float c = V(h + d->at[0]) - V(h + d->at[6]);                  /* stop, start */
    uint8_t code = 0; unsigned r = 0;
    for (unsigned b = 0; b < 7u; b++) r += d->rest[(n - h - d->at[b]) % RTTYRX_RING];
    for (unsigned b = 1; b <= 5u; b++) {
        const float x = V(h + d->at[6u - b]);
        if (x > 0.0f) code |= (uint8_t)(1u << (b - 1u));
        c += fabsf(x);
    }
    const float chr = S(d->at[7]) + (float)d->tbit * c;
    const bool is = chr > mark && n >= 9u * d->tbit;
    d->s[n % RTTYRX_RING] = is ? chr : mark;
    d->how[n % RTTYRX_TRACE] = (uint8_t)((is ? HOW_CHAR | code : 0u) | (d->sq && r < 7u * REST_MAX ? HOW_OPEN : 0u) | (r < 7u * REST_CLEAR ? HOW_CLEAR : 0u));
    if (n % RTTYRX_RING == 0u) { const float g = d->s[0]; for (unsigned i = 0; i < RTTYRX_RING; i++) d->s[i] -= g; }
    /* once a bit: back along the path, and out with what is old enough */
    if (n % d->tbit || n < 6u * d->at[7]) return;
    const uint32_t old = n - (5u * d->at[7] / 2u);
    uint32_t p = n; uint8_t out[8]; unsigned k = 0;
    while ((int32_t)(p - d->done) > 0 && n - p < RTTYRX_TRACE - 1u) {
        const uint8_t w = d->how[p % RTTYRX_TRACE];
        if (!(w & HOW_CHAR)) { p--; continue; }
        /* the squelch then and now; at a signal's first and last characters it is open at one of them only */
        const bool then = (w & HOW_OPEN) != 0u;
        if (p <= old && k < sizeof out && ((then && d->sq) || ((then || d->sq) && (w & HOW_CLEAR)))) out[k++] = w & 0x1Fu;
        p -= d->at[7];
    }
    while (k) character(d, out[--k]);
    d->done = old;
    #undef V
    #undef S
}

void rttyrx_feed(struct rttyrx *d, const float *x, size_t n)
{
    for (size_t j = 0; j < n; j++) {
        d->ai += x[j] * d->nco.c; d->aq -= x[j] * d->nco.s;
        textrx_nco_step(&d->nco);
        if (++d->k < RTTYRX_DEC) continue;
        d->k = 0;
        const float i = d->ai, q = d->aq, c = d->tone.c, s = d->tone.s;
        d->ai = d->aq = 0.0f;
        textrx_nco_step(&d->tone);
        d->t[0] += i * c - q * s; d->t[1] += i * s + q * c;       /* mark: up from -shift/2 */
        d->t[2] += i * c + q * s; d->t[3] += q * c - i * s;       /* space: down from +shift/2 */
        if (++d->dk < d->dec) continue;
        d->dk = 0;
        /* each tone over the last bit, the matched filter; the sum is taken fresh once a bit, so no rounding builds up */
        for (unsigned e = 0; e < 4u; e++) {
            d->sum[e] += d->t[e] - d->box[d->bp][e]; d->fresh[e] += d->t[e];
            d->box[d->bp][e] = d->t[e]; d->t[e] = 0.0f;
        }
        if (++d->bp >= d->tbit) { d->bp = 0; for (unsigned e = 0; e < 4u; e++) { d->sum[e] = d->fresh[e]; d->fresh[e] = 0.0f; } }
        float m = sqrtf(d->sum[0] * d->sum[0] + d->sum[1] * d->sum[1]), sp = sqrtf(d->sum[2] * d->sum[2] + d->sum[3] * d->sum[3]);
        if (d->cfg.reverse) { const float t = m; m = sp; sp = t; }   /* key: reverse */
        if (d->n < d->tbit) { tick(d, 0.0f, 1.0f); continue; }          /* the first bit: the sums are still filling */
        if (d->nf <= 0.0f) d->nf = fminf(m, sp) + 1e-30f;
        /* each tone's level: up at once, down over about two characters; the floor from the tone that is off */
        const float dk = 1.0f / (16.0f * (float)d->tbit);
        d->mpk += (m > d->mpk ? 0.25f : dk) * (m - d->mpk);
        d->spk += (sp > d->spk ? 0.25f : dk) * (sp - d->spk);
        if (d->n < 12u * d->tbit) d->nf += (fminf(m, sp) - d->nf) / (float)(d->n - d->tbit + 1u);   /* at first the plain mean */
        else d->nf += 0.006f * (fminf(fminf(m, sp), 2.0f * d->nf) - d->nf);
        /* squelch: the stronger tone well over the weaker, on average (noise alone: about 1.8 times) */
        d->hav += SQ_RATE * (fmaxf(m, sp) - d->hav);
        d->lav += SQ_RATE * (fminf(m, sp) - d->lav);
        d->sq = d->hav > (d->sq ? SQ_SHUT : SQ_OPEN) * d->lav;            /* key: squelch */
        /* each tone against its own level, so a fade of one tone moves no threshold */
        const float f = 2.0f * d->nf + 1e-30f;                    /* a tone with nothing on it is not blown up to the other's level */
        tick(d, m / fmaxf(d->mpk, fmaxf(f, ATC_LEAST * d->spk)) - sp / fmaxf(d->spk, fmaxf(f, ATC_LEAST * d->mpk)), fminf(m, sp) / (fmaxf(m, sp) + 1e-30f));   /* key: atc */
    }
}

bool rttyrx_sideband_reverse(bool lsb) { return !lsb; }
bool rttytx_high(bool mark, bool lsb) { return mark == rttyrx_sideband_reverse(lsb); }
