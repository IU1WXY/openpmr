/* CW receive: see textrx.h */
#include <math.h>
#include <string.h>
#include "textrx.h"

void textrx_nco_set(struct textrx_nco *o, float hz, float fs)
{
    const float w = 6.28318531f * hz / fs;
    o->dc = cosf(w); o->ds = sinf(w);
    if (o->c == 0.0f && o->s == 0.0f) { o->c = 1.0f; o->s = 0.0f; }
}

/* a character's elements as bits: a 1, then 0 for '.', 1 for '-', the first sent the highest */
static const struct { uint8_t el; char txt[2]; } MORSE[] = {
    { 0x05, "A" }, { 0x18, "B" }, { 0x1A, "C" }, { 0x0C, "D" }, { 0x02, "E" }, { 0x12, "F" }, { 0x0E, "G" }, { 0x10, "H" }, { 0x04, "I" },
    { 0x17, "J" }, { 0x0D, "K" }, { 0x14, "L" }, { 0x07, "M" }, { 0x06, "N" }, { 0x0F, "O" }, { 0x16, "P" }, { 0x1D, "Q" }, { 0x0A, "R" },
    { 0x08, "S" }, { 0x03, "T" }, { 0x09, "U" }, { 0x11, "V" }, { 0x0B, "W" }, { 0x19, "X" }, { 0x1B, "Y" }, { 0x1C, "Z" }, { 0x3F, "0" },
    { 0x2F, "1" }, { 0x27, "2" }, { 0x23, "3" }, { 0x21, "4" }, { 0x20, "5" }, { 0x30, "6" }, { 0x38, "7" }, { 0x3C, "8" }, { 0x3E, "9" },
    { 0x55, "." }, { 0x73, "," }, { 0x4C, "?" }, { 0x32, "/" }, { 0x31, "=" }, { 0x2A, "+" }, { 0x61, "-" }, { 0x36, "(" }, { 0x6D, ")" },
    { 0x5E, "'" }, { 0x78, ":" }, { 0x6A, ";" }, { 0x52, "\"" }, { 0x5A, "@" }, { 0x6B, "!" },
};

__attribute__((noinline)) static const char *code_text(unsigned c)
{
    for (size_t i = 0; i < sizeof MORSE / sizeof MORSE[0]; i++) if (MORSE[i].el == c) return MORSE[i].txt;
    return c == 0x45u ? "<SK>" : c == 0x28u ? "<AS>" : NULL;
}
/* 0 a letter or a figure, the first 36; 1 a sign; 2 no character */
static int code_sort(unsigned c) { const char *t = code_text(c); return !t ? 2 : (t[0] >= 'A' && t[0] <= 'Z') || (t[0] >= '0' && t[0] <= '9') ? 0 : 1; }
const char *cwrx_lookup(const char *el)
{
    unsigned c = 1;
    for (; *el; el++) { if (c > 127u) return NULL; c = c << 1 | (*el == '-'); }
    return code_text(c);
}

__attribute__((noinline)) void textrx_nco_turn(struct textrx_nco *o) { textrx_nco_step(o); }

static void print(struct cwrx *d, const char *t) { while (*t) d->out(d->user, *t++); }
/* the old decoder's noise and spike settings are the threshold's: with either changed, it prints, else the best path */
static bool by_threshold(const struct cwrx *d) { return !d->noise || d->spike != CWRX_SPIKE_OFF; }

/* ---- the best path ----
 * Marks and gaps are not cut out of the sound one at a time: of all ways to fill the last seconds with dits, dahs and gaps, the
 * one that fits best is kept. Every tick (2 ms or a few, 8 to 20 a dit) has the best way that ends a mark there and the best that
 * ends a gap, each found from those before it: what the sound says for a mark or a gap over that stretch, less what a length that
 * far from a dit or three costs. What the sound says is weighed by the signal's size within 4 dits each way, so a fading is
 * followed, and by the noise. The filter follows the speed. A character is printed 8 dits after it (16 at first), or once the space
 * after it is a word's, if it fits well enough: noise and a wrong speed do not. */
#define FILTER 1.5f                     /* the filter's cutoff, times a dit */
#define SPREAD 0.25f                    /* of a mark's length, as a share */
#define SPREAD_GAP 0.28f
#define SAYS 2.2f                       /* samples a dit that say something of their own */
#define SAYS_MOST 9.0f                  /* the most a dit's worth can say */
#define LEVEL_LEAST 3.6f                /* a signal's size over the noise's, at the least */
#define LEVEL_MOST 10.0f                /* and the most believed */
#define NO_CHAR 6.0f                    /* what elements that are no character cost; the signs 2 */
#define LOOK 4.0f                       /* dits looked at each way for the signal's size */
#define LATER 8.0f                      /* dits a character waits; and at a station's start, before the speed is known: */
#define LATER_NEW 16.0f
#define LATER_ASK 600.0f                /* or this many steps, 1.2 s, if that is more: enough marks to tell another speed by */
#define PAUSE 450.0f                    /* steps, .9 s: after a gap this long, and 10 dits, another station may be next */
#define FITS_NEW 3.5f                   /* and how well it must fit then */
#define FITS 3.0f                       /* how well a character fits, a dit: 4.5 at best; noise 2.3 in one of a hundred */
#define DAH 0x8000u                     /* bm: a dah; WORD and CHAR in bg: the gap after a word, or a character */
#define WORD 0x8000u
#define CHAR 0x4000u
#define SIGN 0x4000u                    /* bm: the elements so far are a sign; NONE: no character */
#define NONE 0x2000u
#define LONG 0x1FFFu
#define AT(k) ((k) % CWRX_RING)
#define NEVER -1e9f

static float dits(const struct cwrx *d) { return d->u * (float)d->m; }      /* a dit, in steps */
__attribute__((noinline)) static void path_speed(struct cwrx *d, float dit)
{
    d->u = dit / (float)d->m;
    /* as wide as the speed needs; a station off the pitch needs more, up to the threshold's 40 Hz */
    const float w = fmaxf(FILTER / dit, fminf(d->off, 40.0f) / (float)CWRX_STEP_HZ);
    d->fal = 1.0f - expf(-6.28318531f * w * 88.0f / (float)d->block);
}
__attribute__((noinline)) static void path_start(struct cwrx *d)
{
    for (unsigned k = 0; k < CWRX_RING; k++) d->mk[k] = d->gp[k] = NEVER;
    d->gp[0] = 0.0f; d->cg[0] = 1u; d->s[0] = 0.0f; d->wp = NEVER; d->wn = 0;
    d->rd = d->wr = 1u; d->done = 0; d->tr = 0;
}
static uint8_t ticks(float dit) { const uint8_t m = (uint8_t)(0.1f * dit + 0.5f); return m ? m : 1u; }

/* what a length costs, r times the right one: the square of its logarithm, near enough */
static inline float cost(float r, float spread) { return (r - 1.0f) * (r - 1.0f) / (r * 2.0f * spread * spread); }

/* how badly the last marks and gaps, as the threshold cut them, fit a dit of u steps, the marks longer by b than they should be */
static float misfit(const struct cwrx *d, float u, float b)
{
    float c = 0.0f;
    for (unsigned k = 0; k < d->nrun; k++) {
        const float l = d->len[k]; float x;
        if (l > 0.0f) { const float r = fmaxf(l - b, 1.0f) / u; x = fminf(cost(r, SPREAD), cost(r / 3.0f, SPREAD) + 0.3f); }
        else { const float r = fmaxf(b - l, 1.0f) / u; x = fminf(cost(r, SPREAD), cost(r / 3.0f, SPREAD) + 0.5f); if (r > 6.0f) x = fminf(x, 1.0f); }
        c += fminf(x, 4.0f);
    }
    return c;
}
static float misfits(const struct cwrx *d, float u) { return fminf(misfit(d, u, 0.0f), fminf(misfit(d, u, 0.3f * u), misfit(d, u, -0.3f * u)) + 1.0f); }

static void run_ended(struct cwrx *d, float l)
{
    if (l < 0.0f && !d->nrun) return;    /* the first of a station is a mark */
    d->len[d->prun] = l; d->prun = (uint8_t)((d->prun + 1u) % CWRX_RUNS);
    if (d->nrun < CWRX_RUNS) d->nrun++;
    if (d->nrun >= 6u) d->due = true;
}

/* another speed: what is kept of the sound, and not printed yet, is read again at it */
static void path_again(struct cwrx *d, float dit)
{
    uint32_t have = d->wr - d->done, from = d->done;
    if (have > CWRX_RING - 4u) { have = CWRX_RING - 4u; from = d->wr - have; }
    const uint32_t was = d->m, m = d->m = ticks(dit);
    uint32_t n = have * was / m;
    if (n > CWRX_RING - 80u) { from += (n - (CWRX_RING - 80u)) * m / was; n = CWRX_RING - 80u; }
    float *const t = d->mk;              /* put to use until the path starts */
    for (uint32_t k = 0; k < n; k++) {
        const uint32_t a = k * m / was; uint32_t e = (k + 1u) * m / was; float v = 0.0f;
        if (e <= a) e = a + 1u;
        for (uint32_t i = a; i < e; i++) v += d->a[AT(from + i)];
        t[k] = v / (float)(e - a);
    }
    memcpy(d->a + 1, t, n * sizeof t[0]);
    path_start(d); d->wr = n + 1u; d->mt = 0; d->sum = 0.0f;
    path_speed(d, dit); d->longer = 0.0f; d->lock = 0.0f;
}
/* one speed of the 36 from 50 to 5 WPM tried against the last marks and gaps, one of three weights a call. One that fits far
 * better than the path's is taken; before a station's first character one that fits better, if it fits well (noise fits none);
 * while characters come out well, only when it is hard to believe otherwise */
static void speed_try(struct cwrx *d)
{
    /* the speed has moved with the characters: ticks of another length, or a long character is longer than what is kept */
    if ((d->u > 15.0f || d->u < 7.0f) && ticks(dits(d)) != d->m) {
        const float l = d->longer * (float)d->m, k = d->lock;
        path_again(d, dits(d)); d->longer = l / (float)d->m; d->lock = k;
        return;
    }
    if (!d->scan) { if (!d->due) return; d->due = false; d->scan = 1u; d->tried = 12.0f; d->fit = 1e9f; d->fitu = dits(d); }
    const unsigned w = (d->scan - 1u) % 3u;
    const float c = misfit(d, d->tried, w ? (w == 1u ? 0.3f : -0.3f) * d->tried : 0.0f) + (w ? 1.0f : 0.0f);
    if (c < d->fit) { d->fit = c; d->fitu = d->tried; }
    if (w == 2u) d->tried *= 1.07f;
    if (++d->scan <= 108u) return;
    d->scan = 0;
    const float now = dits(d), r = d->fitu / now;
    if ((r > 0.85f && r < 1.18f) || d->fit > (d->lock < 0.5f ? 1.0f : 1.3f) * (float)d->nrun) return;
    const float fits = misfits(d, d->fitu), more = misfits(d, now) - fits;
    if (more > (d->lock > 2.5f ? 12.0f : d->lock < 0.5f && fits < 0.5f * (float)d->nrun ? 4.0f : 8.0f)) path_again(d, d->fitu);
}

/* back along the best path from tick t: the characters that can be printed are, and the speed and the weight follow their marks and
 * gaps. all: the last one too, at once */
static void path_print(struct cwrx *d, uint32_t t, bool all)
{
    uint8_t out[40]; unsigned no = 0;
    const bool new = !all && d->lock < 0.5f; const int32_t half = (int32_t)(0.5f * d->u);
    /* a new station's wait, all of it, is no longer than leaves room for its first character, 19 dits at most, in what is kept */
    const float room = fmaxf(0.0f, (float)(CWRX_RING - 80u) - 21.0f * d->u), ask = fminf(fmaxf(LATER_NEW * d->u, LATER_ASK / (float)d->m), room);
    const uint32_t wait = all ? 0u : (uint32_t)(new ? ask : LATER * d->u), least = t > CWRX_RING - 80u ? t - (CWRX_RING - 80u) : 0u;
    uint32_t at = t, end = 0, good = 0;  /* end: the character's last mark's, 0 when none is under way; good: the last one printed */
    uint8_t code = 0; bool gap = d->gp[AT(t)] > d->mk[AT(t)];
    float du = 0.0f, db = 0.0f, su = 0.0f, sb = 0.0f; unsigned n = 0, sn = 0;
    if (all && !gap) { end = t; code = d->cm[AT(t)]; }
    for (;;) {
        const uint16_t g = d->bg[AT(at)];
        if (at == 0u || (gap && (g & (CHAR | WORD)))) {                       /* a character begins here */
            if (end && (int32_t)(at - d->done) > -half) {
                const float fits = (d->mk[AT(end)] - d->gp[AT(at)]) / (float)(end - at) * d->u;
                if (fits > (new ? FITS_NEW : FITS) && code_text(code & 0x7Fu)) {
                    if (!good) good = end;
                    if (no < sizeof out) out[no++] = code;
                    du += su; db += sb; n += sn; d->lock += 0.3f * (fits - d->lock);
                } else d->lock *= 0.8f;
            }
            end = 0; su = sb = 0.0f; sn = 0;
        }
        if ((int32_t)(at - d->done) <= 0 || at <= least) break;
        const uint16_t len = gap ? g & 0x3FFFu : d->bm[AT(at)] & LONG;
        if (!len || len >= at - least) break;
        if (gap) {
            const uint32_t e = at - len;
            if (d->done && (int32_t)(e - d->done) <= half) break;           /* printed, though the path now ends it a tick or two later */
            if (g & (CHAR | WORD) ? (!new && (g & WORD)) || (int32_t)(t - wait - e) >= 0 : all && at == t) { end = e; code = d->cm[AT(e)] | (g & WORD ? 0x80u : 0u); }
            if (!(g & (CHAR | WORD))) { const float x = (float)len + d->longer - d->u; su += x; sb -= x; }
        } else {
            const float k = d->bm[AT(at)] & DAH ? 3.0f : 1.0f, x = (float)len - d->longer - k * d->u;
            su += x / k; sb += x; sn++;
        }
        at -= len; gap = !gap;
    }
    if (!good) return;
    d->done = good;
    while (no) { no--; if (!by_threshold(d)) { print(d, code_text(out[no] & 0x7Fu)); if (out[no] & 0x80u) d->out(d->user, ' '); } }
    float u = d->u + 0.12f * du / (1.0f + 0.24f * (float)n);
    u = fmaxf(5.0f, fminf(24.0f, u));
    d->longer = fmaxf(-0.4f * u, fminf(0.4f * u, d->longer + 0.1f * db / (1.0f + 0.2f * (float)n)));
    path_speed(d, u * (float)d->m);
}

/* what it costs that the elements up to tick t are a sign, or no character */
static inline float ending(const struct cwrx *d, uint32_t t) { const unsigned f = d->bm[AT(t)]; return f & NONE ? NO_CHAR : f & SIGN ? 2.0f : 0.0f; }
/* the best way to end a mark (from: gp) or a gap (mk) at tick t that is lo to hi dits long and should be n; ends: a character
 * ended before it. *how: its ticks */
__attribute__((noinline)) static float reach(const struct cwrx *d, const float *from, uint32_t t, float lo, float hi, float n, bool ends, unsigned *how)
{
    const bool mark = from == d->gp; const float u = d->u, b = mark ? d->longer : -d->longer, s = d->s[t % CWRX_SUMS], per = 1.0f / (n * u), spread = mark ? SPREAD : SPREAD_GAP;
    const unsigned by = u > 16.0f ? 2u : 1u; unsigned to = (unsigned)(hi * u + b); float best = NEVER;
    if (to > t) to = t;
    *how = 0;
    for (unsigned k = (unsigned)fmaxf(0.0f, lo * u + b) + 1u; k <= to; k += by) {
        const float says = s - d->s[(t - k) % CWRX_SUMS]; float x = from[AT(t - k)] - cost(((float)k - b) * per, spread);
        x = mark ? x + says : x - says;
        if (ends) x -= ending(d, t - k);
        if (x > best) { best = x; *how = k; }
    }
    return best;
}

/* the next tick, if what comes after it has been heard */
static bool path_tick(struct cwrx *d)
{
    const uint32_t t = d->rd; const int32_t look = (int32_t)(LOOK * d->u);
    if ((int32_t)(d->wr - t) <= look) return false;
    d->rd++;
    const unsigned T = AT(t); const float u = d->u;
    float top = 0.0f;
    for (int32_t k = (int32_t)t > look ? -look : 1 - (int32_t)t; k <= look; k += 2) top = fmaxf(top, d->a[AT(t + (uint32_t)k)] * (1.0f - 0.2f * fabsf((float)k) / u));
    const float noise = fmaxf(d->q, top / LEVEL_MOST), r = fmaxf(top / noise, LEVEL_LEAST), y = r * d->a[T] / noise;
    float v = (y - 0.5f * logf(1.0f + 4.0f * y) - 0.5f * r * r) * SAYS / u;  /* a mark or noise: ln I0(y) - r r / 2 */
    v = 0.5f * fmaxf(-SAYS_MOST / u, fminf(SAYS_MOST / u, v));
    const float s = d->s[t % CWRX_SUMS] = d->s[(t - 1u) % CWRX_SUMS] + v;
    /* a mark ends here */
    unsigned how = 0, k = 0; float best = reach(d, d->gp, t, 0.4f, 1.9f, 1.0f, false, &how);
    float x = reach(d, d->gp, t, 1.6f, 5.0f, 3.0f, false, &k);
    if (x > best) { best = x; how = k | DAH; }
    const uint8_t c = d->cg[AT(t - (how & LONG))]; const uint8_t code = c == 0u || c >= 64u ? 0u : (uint8_t)(c << 1 | (how & DAH ? 1u : 0u));
    const int sort = code_sort(code);
    d->mk[T] = best; d->cm[T] = code; d->bm[T] = (uint16_t)(how | (sort == 0 ? 0u : sort == 1 ? SIGN : NONE));
    /* a gap ends here: in a character, after one, or after a word, that one as long as it likes */
    best = reach(d, d->mk, t, 0.3f, 2.0f, 1.0f, false, &how);
    uint8_t next = d->cm[AT(t - how)];
    x = reach(d, d->mk, t, 1.5f, 5.0f, 3.0f, true, &k) - 0.7f;
    if (x > best) { best = x; how = k | CHAR; next = 1u; }
    const unsigned w = (unsigned)(5.0f * u);
    d->wp -= v; if (d->wn < 0x3000u) d->wn++;
    if (w <= t) { x = d->mk[AT(t - w)] - s + d->s[(t - w) % CWRX_SUMS] - 1.5f - ending(d, t - w); if (x > d->wp) { d->wp = x; d->wn = (uint16_t)w; } }
    if (d->wp > best) { best = d->wp; how = d->wn | WORD; next = 1u; }
    d->gp[T] = best; d->bg[T] = (uint16_t)how; d->cg[T] = next;
    if (T == 0u) {                       /* the sums start again near 0 */
        for (unsigned k = 0; k < CWRX_SUMS; k++) d->s[k] -= s;
        for (unsigned k = 0; k < CWRX_RING; k++) { d->mk[k] -= best; d->gp[k] -= best; }
        d->wp -= best;
    }
    if (++d->tr >= (unsigned)u) { d->tr = 0; path_print(d, t, false); }
    return true;
}
/* a step's sound, 2 ms */
static void path_in(struct cwrx *d, float i, float q)
{
    d->f1i += d->fal * (i - d->f1i); d->f1q += d->fal * (q - d->f1q);
    d->f2i += d->fal * (d->f1i - d->f2i); d->f2q += d->fal * (d->f1q - d->f2q);
    d->sum += sqrtf(d->f2i * d->f2i + d->f2q * d->f2q);
    if (++d->mt < d->m) return;
    const float a = d->sum / (float)d->m; d->mt = 0; d->sum = 0.0f;
    d->a[AT(d->wr)] = a; d->wr++;
    /* the noise: the size a quarter of the ticks stay under, which marks do not move */
    if (d->nq == 0u) d->q = a;
    if (d->nq < 20u) d->q += 0.1f * (0.8f * a - d->q); else d->q *= 1.0f + (d->nq < 100u ? 0.06f : 0.02f) * (a > d->q ? 0.25f : -0.75f);
    d->q += 1e-20f;
    if (d->nq < 100u) d->nq++;
}
void cwrx_flush(struct cwrx *d) { if (d->rd > 1u) path_print(d, d->rd - 1u, true); cwrx_drop(d); }
/* the next station may be another, at another speed: this one's marks are forgotten, as after a pause */
static void next_station(struct cwrx *d) { d->nrun = d->prun = d->scan = 0; d->due = false; d->lock = 0.0f; }
void cwrx_drop(struct cwrx *d) { path_start(d); d->mt = 0; d->sum = 0.0f; d->nel = 0; d->word = false; next_station(d); }

void cwrx_set_pitch(struct cwrx *d, float pitch_hz) { textrx_nco_set(&d->nco, pitch_hz, (float)TEXTRX_FS); }

void cwrx_init(struct cwrx *d, float pitch_hz, uint8_t wpm, textrx_char_cb out, void *user)
{
    memset(d, 0, sizeof *d);
    d->out = out; d->user = user;
    cwrx_set_pitch(d, pitch_hz);
    d->alpha = d->wide = 1.0f - expf(-6.28318531f * 40.0f / (float)CWRX_STEP_HZ);
    if (wpm < CWRX_WPM_MIN) wpm = CWRX_WPM_MIN;
    if (wpm > CWRX_WPM_MAX) wpm = CWRX_WPM_MAX;
    d->dit = 1.2f * (float)CWRX_STEP_HZ / (float)wpm;
    d->block = 88u; d->noise = true; d->spike = CWRX_SPIKE_OFF;
    d->m = ticks(d->dit); path_speed(d, d->dit); path_start(d);
}

void cwrx_settings(struct cwrx *d, uint8_t block, bool noise, uint8_t spike)
{
    if (block < 8u) block = 8u;
    if (block > 128u) block = 128u;
    if (block != d->block) {
        d->block = block;
        d->alpha = d->wide = 1.0f - expf(-6.28318531f * 40.0f * 88.0f / (float)block / (float)CWRX_STEP_HZ);   /* key: block */
        path_speed(d, dits(d));
    }
    d->noise = noise; d->spike = spike;
}

uint8_t cwrx_wpm(const struct cwrx *d) { return (uint8_t)(1.2f * (float)CWRX_STEP_HZ / (by_threshold(d) ? d->dit : dits(d)) + 0.5f); }

static void end_char(struct cwrx *d)
{
    if (d->nel && d->nel <= CWRX_EL_MAX) {
        d->el[d->nel] = '\0';
        const char *t = cwrx_lookup(d->el);
        if (t) { if (by_threshold(d)) print(d, t); d->word = true; }
    }
    d->nel = 0;
}

/* a mark of len steps ended: a dit or a dah, and the speed moved toward it */
static void element(struct cwrx *d, float len)
{
    const float lo = 1.2f * (float)CWRX_STEP_HZ / (float)CWRX_WPM_MAX, hi = 1.2f * (float)CWRX_STEP_HZ / (float)CWRX_WPM_MIN;
    if (len > 6.0f * hi) { d->nel = CWRX_EL_MAX + 1u; return; }   /* over twice a dah at 5 WPM: a carrier */
    /* a dit next to a dah (a ratio of 2 to 4.5) gives the speed at once: from a wrong guess in two or three elements */
    const float s = fminf(len, d->plen), l = fmaxf(len, d->plen);
    d->plen = len;
    if (s > 0.0f && l > 2.0f * s && l < 4.5f * s) d->dit += 0.7f * (0.5f * (s + l / 3.0f) - d->dit);   /* key: pair */
    const bool dah = len >= 2.0f * d->dit;
    d->dit += 0.25f * ((dah ? len / 3.0f : len) - d->dit);              /* key: speed */
    if (d->dit < lo) d->dit = lo;
    if (d->dit > hi) d->dit = hi;
    if (d->nel < CWRX_EL_MAX) d->el[d->nel] = dah ? '-' : '.';
    if (d->nel <= CWRX_EL_MAX) d->nel++;
}

static void step(struct cwrx *d, float i, float q)
{
    path_in(d, i, q);
    if (!by_threshold(d)) d->alpha = fminf(d->wide, 1.5f * d->fal);            /* no wider than the speed needs */
    else d->alpha = d->wide;
    d->l1i += d->alpha * (i - d->l1i); d->l1q += d->alpha * (q - d->l1q);
    d->l2i += d->alpha * (d->l1i - d->l2i); d->l2q += d->alpha * (d->l1q - d->l2q);
    const float a = sqrtf(d->l2i * d->l2i + d->l2q * d->l2q);
    if (d->mark) { d->ti += d->l2i * d->zi + d->l2q * d->zq; d->tq += d->l2q * d->zi - d->l2i * d->zq; }   /* the turn a step in a mark */
    d->zi = d->l2i; d->zq = d->l2q;
    if (d->warm < 50u) {                /* the first 100 ms: the floor only, from whatever is there */
        d->warm++;
        d->nf += (d->warm < 50u ? 0.1f : 0.0f) * (a - d->nf) + 1e-30f;
        d->peak = d->nf;
        return;
    }
    /* on at half way from the floor to the signal, never under 3 times the floor; off at 60 % of that */
    const float hi = d->nf + fmaxf(0.5f * (d->peak - d->nf), 2.0f * d->nf);   /* key: floor */
    const float lo = d->nf + 0.6f * (hi - d->nf);
    d->raw = a > (d->raw ? lo : hi);
    if (d->raw) d->peak += 0.05f * (fminf(a, 2.0f * d->peak) - d->peak);      /* a crash moves it 5 % a step at most */
    else {
        d->nf += 0.01f * (fminf(a, 2.0f * d->nf) - d->nf);                    /* key: qrn */
        d->peak += 0.0005f * (d->nf - d->peak);
    }
    /* a change counts once it has held for a quarter dit (2 to 6 steps): shorter crashes and drop-outs are lost */
    float deb = 0.25f * d->dit;
    if (deb < 2.0f) deb = 2.0f;
    if (deb > 6.0f) deb = 6.0f;
    if (!d->noise) deb = 1.0f;                                                 /* key: noise */
    if (d->spike == CWRX_SPIKE_SPIKE) deb = fmaxf(deb, (float)((8u * d->block) / CWRX_DEC) + 1.0f);   /* key: spike */
    else if (d->spike == CWRX_SPIKE_SHORT) deb = fmaxf(deb, d->dit / 3.0f);   /* key: short */
    d->run++;
    if (d->raw != d->mark) d->pend++; else d->pend = 0;
    if ((float)d->pend >= deb) {
        const uint32_t len = d->run - d->pend;
        if (d->mark) {
            element(d, (float)len);
            d->off += 0.3f * (fabsf(atan2f(d->tq, d->ti + 1e-30f)) * (float)CWRX_STEP_HZ / 6.28318531f - d->off); d->ti = d->tq = 0.0f;
            path_speed(d, dits(d));
        }
        run_ended(d, d->mark ? (float)len : -(float)len);
        d->mark = d->raw; d->run = d->pend; d->pend = 0;
    }
    if (!d->mark && (float)d->run > fmaxf(10.0f * dits(d), PAUSE)) next_station(d);
    if (!d->mark) {
        if (d->nel && (float)d->run >= 2.0f * d->dit) end_char(d);
        if (d->word && (float)d->run >= 5.0f * d->dit) { if (by_threshold(d)) d->out(d->user, ' '); d->word = false; }
    }
}

/* One more blanked sample. After 8 ms in a row, longer than most crashes, the blanker looks at what it holds back: if a
 * quarter of that energy lies within about 100 Hz of the pitch (a tone gives half, noise about a twentieth) it is a station
 * coming up after a quiet spell, and the blanker lets go; if not, it goes on, 104 ms at most. Letting go sets the mean
 * size to what the input is now. */
static void blanked(struct cwrx *d, float v)
{
    d->bi += v * d->nco.c; d->bq -= v * d->nco.s; d->be += v * v;
    d->blank--; d->bn++;
    if (d->bn % (CWRX_BLANK_RUN / 2u) == 0u) { d->bt += d->bi * d->bi + d->bq * d->bq; d->bi = d->bq = 0.0f; }
    if (d->bn % CWRX_BLANK_RUN == 0u) {
        if (d->bt > 0.25f * (float)(CWRX_BLANK_RUN / 2u) * d->be || d->bn >= 13u * CWRX_BLANK_RUN) {   /* key: station */
            const float now = 0.8f * sqrtf(d->be / (float)CWRX_BLANK_RUN);
            if (now > 100.0f * d->lvl) d->warm = 0;               /* up from silence, not from noise: the floor is learned again */
            d->lvl = fmaxf(d->lvl, now);
            d->blank = 0;
        }
        d->bt = d->be = 0.0f;
    }
    if (!d->blank) { d->bn = 0; d->bi = d->bq = d->bt = d->be = 0.0f; }
}

void cwrx_feed(struct cwrx *d, const float *x, size_t n)
{
    for (size_t j = 0; j < n; j++) {
        /* a blanker: a sample over 8 times the input's mean size is a crash, blanked with the 2 ms after it;
         * the mean rises fast and falls slowly, so a keyed signal keeps it */
        const float ax = fabsf(x[j]);
        if (d->lvl <= 0.0f) d->lvl = ax + 1e-30f;
        if (ax > 8.0f * d->lvl) d->blank = 24u;                   /* key: blank */
        float v = x[j];
        if (d->blank) { blanked(d, v); v = 0.0f; }
        else d->lvl += (ax > d->lvl ? 1e-3f : 1e-4f) * (fminf(ax, 4.0f * d->lvl) - d->lvl);
        d->ai += v * d->nco.c; d->aq -= v * d->nco.s;
        textrx_nco_step(&d->nco);
        if (++d->k >= CWRX_DEC) { step(d, d->ai, d->aq); d->ai = d->aq = 0.0f; d->k = 0; }
        else if ((d->k & 7u) == 0u && !path_tick(d)) speed_try(d);     /* a tick, or a try, every 8 samples: it catches up in a moment */
    }
}
