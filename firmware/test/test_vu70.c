/* SPDX-License-Identifier: GPL-3.0-or-later
 * vu-70-side: 70 cm by the IF path: its rows (vu_bench.h) and the drive rule on a made-up radio, from the bench's row 26.
 * The radio needs a factor drawn straight in log between the frequencies read, which nothing on the bench has shown; it also needs
 * 20 % less or more drive, and gives the watts of three supplies.  Its meter is its row's (firmware/meters).
 * Built with 70 cm's IF rows ready (TXC_VU_70_IF_READY).  An argument prints the report's table. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "meters.h"
#include "txcarrier.h"

static unsigned fails;
#define CHECK(c, ...) do { if (!(c)) { if (fails++ < 20u) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)

/* the bench's, typed again */
static const struct { uint32_t hz; unsigned n; float f[6], w[6]; } read26[3] = {
    { 430010000u, 3, { 0.0921f, 0.1151f, 0.1438f }, { 1.351f, 2.571f, 4.107f } },
    { 446000000u, 4, { 0.1280f, 0.1600f, 0.2000f, 0.2500f }, { 0.658f, 1.46f, 2.72f, 4.16f } },
    { 449990000u, 5, { 0.0921f, 0.1151f, 0.1438f, 0.1797f, 0.2246f }, { 0.060f, 0.234f, 0.651f, 1.450f, 2.638f } },
};
static const txc_vu_t *row(uint32_t hz) { return txc_vu_row(6, 2, hz, 0); }

/* watts at one of the three for a factor; under what was read there, 449.990's own shape; over it as the square */
static float at_read(unsigned k, float f)
{
    const float *x = read26[k].f, *y = read26[k].w;
    const unsigned n = read26[k].n;
    if (!(f > 0.0f)) return 0.0f;
    if (f > x[n - 1u]) return y[n - 1u] * (f / x[n - 1u]) * (f / x[n - 1u]);
    if (f < x[0]) {
        if (k == 2u) return y[0] * powf(f / x[0], 6.1f);
        float lo = 0.05f, hi = 0.25f;                  /* 449.990's factor for this one's least watts */
        for (int i = 0; i < 40; i++) { const float m = 0.5f * (lo + hi); if (at_read(2u, m) < y[0]) lo = m; else hi = m; }
        return at_read(2u, f * lo / x[0]);
    }
    unsigned i = 1;
    while (i < n - 1u && f > x[i]) i++;
    return y[i - 1u] * powf(f / x[i - 1u], logf(y[i] / y[i - 1u]) / logf(x[i] / x[i - 1u]));
}
static float f_for(unsigned k, float w)
{
    float lo = 0.0f, hi = 2.0f;
    for (int i = 0; i < 40; i++) { const float m = 0.5f * (lo + hi); if (at_read(k, m) < w) lo = m; else hi = m; }
    return lo;
}
/* and between them: the factor for the same watts drawn straight in log */
static float radio(uint32_t hz, float f)
{
    if (hz <= read26[0].hz) return at_read(0, f);
    if (hz >= read26[2].hz) return at_read(2, f);
    const unsigned k = hz < read26[1].hz ? 0u : 1u;
    const float x = (float)(hz - read26[k].hz) / (float)(read26[k + 1u].hz - read26[k].hz);
    float lo = 0.0f, hi = 60.0f;
    if (!(f > 0.0f)) return 0.0f;
    for (int i = 0; i < 40; i++) {
        const float w = 0.5f * (lo + hi);
        if (f_for(k, w) * powf(f_for(k + 1u, w) / f_for(k, w), x) < f) lo = w; else hi = w;
    }
    return lo;
}

static void t_rows(void)
{
    CHECK(txc_vu_row(6, 2, 446000000u, 1) == txc_vu_band(6, 2, 446000000u) && txc_vu_band(6, 2, 446000000u)->path == TXC_VU_CHIP, "narrow FM stays the BK4819's");
    CHECK(row(429999999u) == NULL && row(450000001u) == NULL && txc_vu_row(6, 1, 446000000u, 0) == NULL && txc_vu_row(5, 2, 446000000u, 0) == NULL, "off the band, or another radio");
    CHECK(txc_vu_row(6, 2, 146520000u, 0) == txc_vu_row(6, 2, 146520000u, 1), "2 m has one row");
    for (uint32_t hz = 430000000u; hz <= 450000000u; hz += 10000u)
        CHECK(row(hz) && row(hz)->path == TXC_VU_IF && row(hz)->band == TXC_VU_70 && txc_vu_ready(row(hz)) && row(hz)->least_w == 3.0f && txc_vuf_gain(row(hz), hz) == 1.0f, "%u Hz: its row", (unsigned)hz);
    CHECK(row(445999999u) == row(430000000u) && row(446000000u) != row(445999999u) && row(449989999u) == row(446000000u) && row(449990000u) == row(450000000u), "the three stretches");
    for (unsigned k = 0; k < 3u; k++)
        for (unsigned i = 0; i < read26[k].n; i++)
            CHECK(fabsf(txc_vuc_w(row(read26[k].hz), read26[k].f[i]) / read26[k].w[i] - 1.0f) < 1e-3f, "%u, factor %f", (unsigned)read26[k].hz, (double)read26[k].f[i]);
    /* anywhere: the curve never says less than this radio gives, and the top is never over the last factor read on either side */
    for (uint32_t hz = 430010000u; hz <= 450000000u; hz += 190000u) {
        const txc_vu_t *b = row(hz);
        const float top = txc_vuf_top(b, hz);
        for (unsigned k = 0; k < 3u; k++) {
            const int beside = hz == read26[k].hz || (hz < read26[k].hz && (k == 0u || hz > read26[k - 1u].hz)) || (hz > read26[k].hz && (k == 2u || hz < read26[k + 1u].hz));
            CHECK(!beside || top <= read26[k].f[read26[k].n - 1u] + 1e-6f, "%u Hz: top %f", (unsigned)hz, (double)top);
        }
        for (float f = b->f_start; f <= top; f *= 1.04f)
            CHECK(radio(hz, f) <= txc_vuc_w(b, f) * 1.02f, "%u Hz, factor %f: %f W, the curve %f", (unsigned)hz, (double)f, (double)radio(hz, f), (double)txc_vuc_w(b, f));
        CHECK(txc_vuc_w(b, b->f_start) < TXC_VU_SEEN_W && txc_vuc_w(b, txc_vuf_held_top(b, hz)) < 3.05f, "%u Hz: the start, speech's top", (unsigned)hz);
    }
    /* the meter's row: read as itself where it was read, never under the line at the stop */
    const meters_vu_t *m = meters_vu_if(METERS_PMR171, 2u, 446000000u), *c = meters_vu_band(METERS_PMR171, 2u, 446000000u);
    CHECK(m && c && m != c && c->fwd == NULL && c->settle_ms == 0u && m->settle_ms == 250u && !meters_vu_known(m) && meters_vu_if(METERS_PMR171, 2u, 146520000u) == meters_vu_band(METERS_PMR171, 2u, 146520000u)
          && meters_vu_if(METERS_PMR171, 2u, 429999999u) == NULL && meters_vu_if(METERS_PMR171, 1u, 446000000u) == NULL, "the meter's rows");
    if (m && c) {
        CHECK(fabsf(meters_vu_fwd_w(m, 101.0f) - 1.45f) < 1e-3f && fabsf(meters_vu_fwd_w(m, 122.0f) - 2.13f) < 1e-3f && fabsf(meters_vu_fwd_w(m, 226.0f) - 5.45f) < 1e-3f, "the counts read");
        for (float n = 50.0f; n < 400.0f; n += 1.0f)
            CHECK(meters_vu_stop_w(m, n) >= meters_vu_stop_w(c, n) && meters_vu_fwd_w(m, n + 1.0f) >= meters_vu_fwd_w(m, n), "%f counts", (double)n);
    }
}

/* the count a true watt gives, by the row's own table */
static float count_of(const meters_vu_t *m, float w)
{
    float lo = 60.0f, hi = 1000.0f;
    for (int i = 0; i < 40; i++) { const float c = 0.5f * (lo + hi); if (meters_vu_fwd_w(m, c) < w) lo = c; else hi = c; }
    return lo;
}

typedef struct { float most, end, top; unsigned over_ms; uint8_t low, capped; } run_t;
/* one key-up of 8 s, a result each 50 ms; meter: the forward reading over the true watts */
static run_t run(uint32_t hz, uint8_t step, float drive, float volts_w, float meter, int held, txc_vuf_was_t *was)
{
    const txc_vu_t *b = row(hz);
    const meters_vu_t *m = meters_vu_if(METERS_PMR171, 2u, hz);
    txc_vuf_t l;
    const float t = txc_vu_target_w(step), aim = txc_vuf_aim_w(b, hz, t, held);
    txc_vuf_start(&l, b, hz, txc_vuf_first(b, was, hz, 1000u, aim, held), aim, held);
    run_t r = { 0 };
    float settled = 0.0f;
    uint32_t since = 0;
    for (unsigned i = 0; i < 160u; i++) {
        const float f = l.f, w = volts_w * radio(hz, f * drive), c = count_of(m, w * meter);
        r.top = f > r.top ? f : r.top;
        r.most = w > r.most ? w : r.most;
        r.over_ms += w > 6.0f ? 50u : 0u;
        settled = w;
        if (l.low) break;
        (void)txc_vuf_next(&l, t, meters_vu_fwd_w(m, c), meters_vu_stop_w(m, c), since < TXC_VUF_SETTLE_MS);
        since = l.f != f ? 0u : since + 50u;
        CHECK(l.f <= txc_vuf_top(b, hz) + 1e-6f, "%u Hz: over the top", (unsigned)hz);
    }
    r.end = settled, r.low = l.low, r.capped = l.capped;
    *was = (txc_vuf_was_t){ hz, 1000u, l.capped ? b->f_start : l.f, l.capped ? aim : settled, l.capped };
    return r;
}

static void t_radio(int show)
{
    static const uint32_t at[] = { 430010000u, 431000000u, 433000000u, 435000000u, 440000000u, 445900000u, 446000000u, 447000000u, 448000000u, 449000000u, 449990000u };
    static const float drive[3] = { 0.8f, 1.0f, 1.2f }, volts[3] = { 0.85f, 1.0f, 1.23f };   /* watts over 12.0 V's: 13.8 V's by the stock's FM (8.43 of 6.87 W); a low one, made up */
    unsigned ends = 0, runs = 0;
    float most = 0.0f, speech = 0.0f;
    for (unsigned a = 0; a < sizeof at / sizeof at[0]; a++) {
        if (show) printf("| %.3f |", (double)at[a] / 1e6);
        for (unsigned d = 0; d < 3u; d++)
            for (unsigned v = 0; v < 3u; v++) {
                for (unsigned step = 1; step <= 25u; step += 12u) {
                    txc_vuf_was_t was = { 0 };
                    const float t = txc_vuf_aim_w(row(at[a]), at[a], txc_vu_target_w((uint8_t)step), 0), can = volts[v] * radio(at[a], txc_vuf_top(row(at[a]), at[a]) * drive[d]);
                    const run_t r = run(at[a], (uint8_t)step, drive[d], volts[v], 1.0f, 0, &was);
                    runs++, ends += r.low;
                    most = r.most > most ? r.most : most;
                    /* it settles from 3 W to a tenth over the aim, or ends with too little power, and that only where the top doesn't give 3 W */
                    CHECK(r.over_ms == 0u && !(r.capped && !r.low), "%u Hz, drive %f, supply %f: %f W", (unsigned)at[a], (double)drive[d], (double)volts[v], (double)r.most);
                    CHECK(r.low ? can < 3.02f && r.end == 0.0f : r.end >= 2.97f && r.end <= t * 1.12f + 0.1f, "%u Hz, drive %f, supply %f, step %u: %f W for %f, low %u, the top gives %f", (unsigned)at[a], (double)drive[d], (double)volts[v], step, (double)r.end, (double)t, r.low, (double)can);
                    if (step == 25u && !r.low) {        /* and the next one, from this one's */
                        const run_t n = run(at[a], 25u, drive[d], volts[v], 1.0f, 0, &was);
                        CHECK(n.most <= t * 1.1f && !n.low, "%u Hz: the next, %f W after %f", (unsigned)at[a], (double)n.most, (double)r.most);
                    }
                    if (show && step == 25u && v == 1u) { if (r.low) printf(" 79 (%.1f) |", (double)can); else printf(" %.1f |", (double)r.end); }
                }
                txc_vuf_was_t none = { 0 };
                const txc_vu_t *b = row(at[a]);
                const float w = volts[v] * radio(at[a], drive[d] * txc_vuf_first(b, &none, at[a], 0u, txc_vuf_aim_w(b, at[a], 5.0f, 1), 1));
                speech = w > speech ? w : speech;
                CHECK(w < 6.0f, "%u Hz: speech's peak %f W", (unsigned)at[a], (double)w);
                if (show && v == 1u) printf(" %.1f |", (double)w);
            }
        if (show) printf("\n");
    }
    CHECK(ends > 0u && ends < runs, "%u of %u end with 79", ends, runs);
    /* 3 dB more watts, and a meter that reads 1.5 dB low: the 6 W stop comes late, never the climb past the top */
    float worst = 0.0f; unsigned worst_ms = 0;
    for (unsigned a = 0; a < sizeof at / sizeof at[0]; a++) {
        txc_vuf_was_t was = { 0 };
        const run_t r = run(at[a], 25u, 1.0f, 1.9953f, 0.708f, 0, &was), g = run(at[a], 25u, 1.0f, 1.9953f, 1.0f, 0, &(txc_vuf_was_t){ 0 });
        worst = r.most > worst ? r.most : worst;
        worst_ms = r.over_ms > worst_ms ? r.over_ms : worst_ms;
        CHECK(g.over_ms == 0u, "%u Hz, 3 dB more, a true meter: %f W", (unsigned)at[a], (double)g.most);
    }
    CHECK(worst < 6.0f, "3 dB more, the meter 1.5 dB low: %f W for %u ms", (double)worst, worst_ms);
    /* a dead detector: no climb past where any radio like this one reads, and the end */
    for (unsigned a = 0; a < sizeof at / sizeof at[0]; a++) {
        txc_vuf_was_t was = { 0 };
        const run_t r = run(at[a], 25u, 1.2f, 1.0f, 0.0f, 0, &was);
        CHECK(r.low && r.end == 0.0f && r.top <= 1.0001f * fmaxf(txc_vuf_blind(row(at[a])), txc_vuc_f(row(at[a]), 0.5f * TXC_VUF_AIM_W)) && r.most < 3.5f, "%u Hz: no reading, %f W at %f", (unsigned)at[a], (double)r.most, (double)r.top);
    }
    if (show) printf("%u runs, %u end with 79, most %.2f W, speech %.2f W; 3 dB more with a low meter %.2f W\n", runs, ends, (double)most, (double)speech, (double)worst);
}

/* what one row learned says nothing on another; a key-up that was cut starts the next low, by that row's own start */
static void t_memory(void)
{
    static txc_vul_t u;
    const txc_vu_t *a = row(431000000u), *b = row(446000000u), *c = row(449995000u);
    float drive = 0.0f;
    for (float f = b->f_start; f < b->f_top; f *= 1.05f) txc_vul_add(&u, b, 446000000u, f, txc_vuc_w(b, 1.2f * f));
    CHECK(txc_vul_fit(&u, b, &drive) == 1 && fabsf(drive - 1.2f) < 0.02f, "446.000's: %f", (double)drive);
    CHECK(txc_vul_fit(&u, a, &drive) == 0 && drive == 1.0f && txc_vul_fit(&u, b, &drive) == 1, "431's has none, 446.000's stays");
    txc_vul_add(&u, a, 431000000u, 0.1f, txc_vuc_w(a, 0.1f));
    CHECK(u.b == a && txc_vul_fit(&u, b, &drive) == 0 && txc_vul_fit(&u, a, &drive) == 1 && fabsf(drive - 1.0f) < 0.02f, "a reading at 431 drops them");
    const txc_vuf_was_t cut = { 446500000u, 1000u, b->f_start, 3.0f, 1u };
    const txc_vu_t *all[3] = { a, b, c };
    const uint32_t hz[3] = { 431000000u, 446000000u, 449995000u };
    for (unsigned k = 0; k < 3u; k++) {
        CHECK(fabsf(txc_vuf_first(all[k], &cut, hz[k], 2000u, 3.0f, 0) - all[k]->f_start) < 1e-6f, "cut at 446.5: row %u starts at %f", k, (double)txc_vuf_first(all[k], &cut, hz[k], 2000u, 3.0f, 0));
        CHECK(txc_vuf_first(all[k], &cut, hz[k], 2000u, 3.0f, 1) < all[k]->f_start, "speech too, row %u", k);
    }
    /* the curve undone: on the radio read, the watts follow the square of the sound at each of the three */
    for (unsigned k = 0; k < 3u; k++) {
        txc_vue_t t;
        const txc_vu_t *r = row(read26[k].hz);
        const float f = txc_vuf_held_top(r, read26[k].hz);
        CHECK(txc_vue_set(&t, r, 1.0f, f, 1.037f) == 1, "a table");
        for (float e = 0.2f; e < 1.0f; e += 0.1f) {
            float i = e * 1.037f, q = 0.0f;
            txc_vue_apply(&t, &i, &q, 1u, 1.0f);
            const float w = at_read(k, f * i / 1.037f) / at_read(k, f);
            CHECK(fabsf(w / (e * e) - 1.0f) < 0.06f, "%u Hz, %f of the peak: %f", (unsigned)read26[k].hz, (double)e, (double)w);
        }
    }
}

int main(int argc, char **argv)
{
    (void)argv;
    t_rows();
    t_radio(argc > 1);
    t_memory();
    printf("vu 70: %u failed\n", fails);
    return fails != 0u;
}
