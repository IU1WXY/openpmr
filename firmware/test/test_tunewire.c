/* SPDX-License-Identifier: GPL-3.0-or-later
 * tune-wire: the tuner's search on the power stages (tuner.c with tunestage.c and the raw-count reading), against made-up
 * antennas and made-up outside tuners. The loop here is pmr171_tuner_glue.c's, without its radio.
 */
#include <complex.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "tunestage.h"

static int checks, fails;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define N(a) (sizeof (a) / sizeof (a)[0])

static const tun_layout_t *L;
static tun_t T;
static tsg_t G;
static double watt[TSG_STEPS + 2];       /* into 50 ohm, by step */
#define REST 60.0f

/* steps 5 to 25 on the owner's radio, 16 Dec 2026 (test_tunestage.c), x 0.72 to the bench's curve */
static const double owner20[21] = { 0.01, 0.02, 0.04, 0.08, 0.2, 0.5, 1.1, 2, 3.6, 5.4, 9.1, 12, 14, 16, 18, 19, 20, 20, 21, 21, 22 };
static const double owner160[21] = { 1.3, 2.1, 3.6, 5.2, 6.7, 8.3, 11, 12, 13, 14, 15, 15, 16, 16, 16, 16, 17, 17, 17, 18, 18 };
static void watts_of(const double *t)
{
    for (unsigned s = 5; s <= TSG_STEPS; s++) watt[s] = 0.72 * t[s - 5];
    for (unsigned s = 4; s >= 1; s--) watt[s] = watt[s + 1] / 1.6;
}

static double complex zin(double hz, double complex z, int side, double l_nh, double c_pf)
{
    const double w = 2 * 3.14159265358979 * hz;
    const double complex jl = I * w * l_nh * 1e-9, yc = I * w * c_pf * 1e-12;
    return side == 0 ? 1.0 / (1.0 / z + yc) + jl : 1.0 / (1.0 / (z + jl) + yc);
}
static double sum(const uint16_t *v, uint8_t n, uint8_t m) { double s = 0; for (uint8_t i = 0; i < n; i++) if (m & (1u << i)) s += v[i]; return s; }
static double gamma_of(double hz, double complex z, uint32_t relays)
{
    uint8_t sd, lm, cm;
    if (tun_decode(L, relays, &sd, &lm, &cm)) z = zin(hz, z, sd, sum(L->l_nh, L->n_l, lm), sum(L->c_pf, L->n_c, cm));
    const double g = cabs((z - 50.0) / (z + 50.0));
    return g < 0.9999 ? g : 0.9999;
}
static double swr(double g) { return (1 + g) / (1 - g); }
static double brute(double hz, double complex z)
{
    double b = gamma_of(hz, z, L->bypass ^ L->invert);
    for (unsigned s = 0; s < L->n_sides; s++) for (unsigned l = 0; l < 256; l++) for (unsigned c = 0; c < 256; c++) {
        const double g = gamma_of(hz, z, tun_pattern(L, (uint8_t)s, (uint8_t)l, (uint8_t)c));
        if (g < b) b = g;
    }
    return swr(b);
}
/* the counts a power gives: the bench curve turned round, nothing under its foot */
static float count(double w) { const double n = (sqrt(w) - 0.343) / 0.002125; return (float)(REST + (n > 0 ? n : 0)); }

static txp_result_t yes(void *c, uint32_t hz) { (void)c; (void)hz; return TXP_OK; }

typedef struct { unsigned keyed_ms; double most_bad, most, last_g; unsigned hot; } run_t;   /* most_bad: watts into an SWR over 3 for over 0.1 s */

/* One tune, 10 ms a pass, a meter result 50 ms after the average starts, 30 ms of relays between sets. staged: this branch's
 * loop; not: today's, at 5 W all the time */
static run_t tune(double hz, double complex z, const tun_cfg_t *cfg, _Bool staged, float most_w, _Bool keep)
{
    run_t r = { 0 };
    tun_port_t port = { yes, NULL, NULL };
    if (!keep) tun_init(&T, L, cfg, &port);
    CHECK(tun_start(&T, (uint32_t)hz) == TUN_RES_NONE, "start %g", hz);
    tsg_out_t so = { 0 };
    tun_out_t o = { 0 };
    o.relays = T.relays;
    if (staged) {
        tsg_init(&G, METERS_PMR171, 2);
        CHECK(tsg_start(&G, tun_band((uint32_t)hz), 1, 0, TSG_STEPS, 1300) == TSG_END_NONE, "stages at %g", hz);
        tsg_unit(&G, NULL, most_w);
        so.step = G.step;
    }
    unsigned avg = 0, busy = 0, bad_ms = 0;
    _Bool keyed = 0;
    for (unsigned ms = 0; ms < 90000 && T.state == TUN_TUNING; ms += 10) {
        if (o.relays_changed) busy = 3;
        const double g = gamma_of(hz, z, o.relays), w = staged ? watt[so.step ? so.step : 1] : 5.0;
        const _Bool res = keyed && ++avg >= 5;
        if (res) avg = 0;
        tun_in_t in = { .dt_ms = busy ? 0 : 10, .busy_ms = busy ? 10 : 0, .keyed = keyed, .power_is_lowest = 1, .step_known = 1, .reading = res, .tot_s = 61,
                        .fwd_w = (float)w, .rev_w = (float)(w * g * g) };
        if (keyed) {
            r.keyed_ms += 10;
            if (w > r.most) r.most = w;
            bad_ms = swr(g) > 3.0 ? bad_ms + 10 : 0;
            if (bad_ms > 110 && w > r.most_bad) r.most_bad = w;
            r.last_g = g;
        } else bad_ms = 0;
        if (staged) {
            tsg_in_t si = { .dt_ms = 10, .keyed = keyed, .searching = !o.finishing, .reading = res, .step = so.step };
            if (res) meters_raw_swr(METERS_PMR171, 2, count(w), count(w * g * g), REST, REST, &si.r);
            const uint8_t was = so.step;
            tsg_tick(&G, &si, &so);
            if (so.end != TSG_END_NONE) in.stage_end = tun_stage_result((tsg_end_t)so.end);
            else if (so.step != was) avg = 0;
            in.staged = 1; in.low_only = G.low;
            in.power_moving = !tsg_steady(&G) || so.step != was;
            in.final = G.stage == TSG_MATCH && G.top;
            in.fwd_w = si.r.fwd_w; in.rev_w = si.r.rev_w; in.swr_x100 = si.r.swr_x100;
        }
        tun_tick(&T, &in, &o);
        if (o.restart) avg = 0;
        if (o.relays_changed && o.key) r.hot++;
        const _Bool k = o.key && !busy && T.state == TUN_TUNING;
        if (busy) busy--;
        if (k != keyed) avg = 0;
        keyed = k;
    }
    if (staged) tsg_done(&G, T.state == TUN_MATCHED);
    return r;
}

static const double loads[][2] = { { 12.5, 0 }, { 25, -25 }, { 50, 60 }, { 100, 0 }, { 150, 75 }, { 300, -150 }, { 35, -120 }, { 600, 300 }, { 50, 0 },
                                   { 0.5, 0 }, { 3000, 3000 }, { 1, -800 } };   /* as test_tuner.c's */

static void test_loads(uint8_t search, uint16_t accept)
{
    static const double freqs[] = { 1.9e6, 3.6e6, 5.3e6, 7.1e6, 14.2e6, 21.2e6, 28.5e6, 50.2e6 };
    tun_cfg_t cfg;
    tun_cfg_default(&cfg);
    cfg.search = search; cfg.accept_x100 = accept; cfg.time_limit_ms = 40000;
    const uint16_t acc = tun_accept_x100(&cfg);
    unsigned n = 0, got = 0, now_ms = 0, was_ms = 0, was_n = 0, lost = 0;
    double worst = 0;
    for (size_t f = 0; f < N(freqs); f++) for (size_t k = 0; k < N(loads); k++) {
        const double complex z = loads[k][0] + I * loads[k][1];
        const uint8_t band = tun_band((uint32_t)freqs[f]);
        const _Bool low = band == 2 || band >= 10;
        const double b = brute(freqs[f], z);
        watts_of(band <= 1 || low ? owner160 : owner20);
        const run_t was = tune(freqs[f], z, &cfg, 0, 0, 0);
        const _Bool was_ok = T.state == TUN_MATCHED || T.result == TUN_RES_BYPASS_OK;
        const run_t r = tune(freqs[f], z, &cfg, 1, 0, 0);
        const _Bool ok = T.state == TUN_MATCHED || T.result == TUN_RES_BYPASS_OK;
        const double end = swr(gamma_of(freqs[f], z, T.relays));
        CHECK(T.state != TUN_TUNING && !r.hot, "%.1f MHz load %zu: ends, relays unkeyed", freqs[f] / 1e6, k);
        CHECK(!ok || end <= acc / 100.0 + 0.02, "%.1f MHz load %zu: kept at SWR %.2f", freqs[f] / 1e6, k, end);
        CHECK(r.most_bad <= 2.21, "%.1f MHz load %zu: %.1f W into an SWR over 3", freqs[f] / 1e6, k, r.most_bad);
        CHECK(!low || r.most <= 2.21, "%.1f MHz load %zu: %.1f W on a band not measured", freqs[f] / 1e6, k, r.most);
        CHECK(!T.slot || T.slot < (int)TUN_MEM_N, "slot");
        if (was_ok) { was_n++; was_ms += was.keyed_ms; now_ms += r.keyed_ms; got += ok; lost += !ok && !low; if (ok && end > worst) worst = end; }
        if (accept == 300 && (search == TUN_SEARCH_LONG ? b <= 2.5 : was_ok)) { n++; CHECK(ok, "%.1f MHz load %zu: brute %.2f, result %d, SWR x100 %u", freqs[f] / 1e6, k, b, T.result, T.best_swr); }
        CHECK(b <= acc / 100.0 || !ok || end <= acc / 100.0 + 0.02, "%.1f MHz load %zu: no match there", freqs[f] / 1e6, k);
    }
    printf("search %u, SWR limit %.1f: %u matched as today, %u of them now (%u lost on measured bands), worst end SWR %.2f; keyed %.2f s each, today %.2f s at 5 W\n",
           search, accept / 100.0, was_n, got, lost, worst, now_ms / 1000.0 / (was_n ? was_n : 1), was_ms / 1000.0 / (was_n ? was_n : 1));
    CHECK(accept != 300 || n > 30, "%u loads", n);
}

/* the finish: a match that reads "under 2" at 1 W is read again with power before it is kept or refused */
static void test_finish(void)
{
    tun_cfg_t cfg;
    tun_cfg_default(&cfg);
    watts_of(owner20);
    run_t r = tune(14.2e6, 100, &cfg, 1, 0, 0);      /* 2:1 by itself: bypass is good, about 1 W is enough to say so */
    CHECK(T.result == TUN_RES_BYPASS_OK && r.most <= 2.21, "a good antenna: %d, %.1f W", T.result, r.most);
    r = tune(14.2e6, 12.5, &cfg, 1, 0, 0);
    CHECK(T.state == TUN_MATCHED && r.most > 2.21 && r.most <= 5.0, "a match is finished with more power: %d, %.1f W", T.result, r.most);
    CHECK(T.best_swr < 300 && T.best_swr + 1 >= 100 * swr(gamma_of(14.2e6, 12.5, T.relays)), "its SWR isn't said lower than it is: %u", T.best_swr);
    const unsigned first = T.reads;
    r = tune(14.34e6, 12.5, &cfg, 1, 0, 1);          /* a miss: the nearest match, tried and finished, no search */
    CHECK(T.state == TUN_MATCHED && T.kept && T.reads <= 4 && first > 4 && r.most > 2.21, "a stored match near: kept %u in %u readings", T.kept, T.reads);
    r = tune(14.2e6, 12.5, &cfg, 1, 1.5f, 0);        /* Watt protection */
    CHECK(r.most <= 1.5 && T.state == TUN_MATCHED, "Watt protection 1.5 W: %.2f W, %d", r.most, T.result);
    r = tune(14.2e6, 12.5, &cfg, 1, 1.0f, 0);        /* too little for an SWR on this radio: it ends, and never goes over */
    CHECK(r.most <= 1.0 && T.state == TUN_BYPASSED && T.result == TUN_RES_NO_MATCH, "Watt protection 1 W: %.2f W, %d", r.most, T.result);
    cfg.accept_x100 = 150;                           /* under what 1 W can show: the finish decides */
    (void)tune(14.2e6, 25 - 25 * I, &cfg, 1, 0, 0);
    CHECK(T.state != TUN_MATCHED || swr(gamma_of(14.2e6, 25 - 25 * I, T.relays)) <= 1.51, "a limit of 1.5 is kept to");
}

/* a made-up outside tuner: with its least power it steps for 1.5 s and then matches; under it nothing happens */
static void outside(uint8_t band, uint8_t need_set, double needs_w, const uint16_t *own, tsg_end_t want, double most_w)
{
    tsg_init(&G, METERS_PMR171, 2);
    CHECK(tsg_start(&G, band, 0, need_set, TSG_STEPS, 1300) == TSG_END_NONE, "outside, band %u", band);
    tsg_unit(&G, own, 0);
    tsg_out_t o = { .key = 1, .step = G.step };
    double most = 0;
    unsigned worked = 0, avg = 0, ms = 0;
    for (; ms < 12000 && o.key; ms += 10) {
        const double g = worked >= 1500 ? 0.1 : 0.8, w = watt[o.step];
        if (w >= needs_w) worked += 10;
        if (w > most) most = w;
        tsg_in_t in = { .dt_ms = 10, .keyed = 1, .step = o.step, .reading = ++avg >= 5 };
        if (in.reading) { avg = 0; meters_raw_swr(METERS_PMR171, 2, count(w), count(w * g * g), REST, REST, &in.r); }
        const uint8_t was = o.step;
        tsg_tick(&G, &in, &o);
        if (o.step != was) avg = 0;
    }
    CHECK(o.end == want && most <= most_w, "outside, band %u, set %u, needs %.1f W: end %u after %u ms, %.2f W at most", band, need_set, needs_w, o.end, ms, most);
}
static void test_outside(void)
{
    uint16_t own[TSG_STEPS + 1] = { 0 };
    watts_of(owner20);
    for (unsigned s = 1; s <= TSG_STEPS; s++) own[s] = (uint16_t)(watt[s] * 10 + 0.5);
    outside(5, TSG_NEED_2W5, 0.5, NULL, TSG_END_MATCHED, 5.0);
    outside(5, TSG_NEED_1W, 2.0, own, TSG_END_TIME, 2.5);
    outside(5, TSG_NEED_5W, 3.5, own, TSG_END_MATCHED, 5.0);
    outside(10, TSG_NEED_5W, 0.5, NULL, TSG_END_NO_POWER, 0.05);   /* 6 m, no power read by 160 m's step 6: it ends there */
    watts_of(owner160);
    outside(10, TSG_NEED_5W, 0.5, NULL, TSG_END_MATCHED, 2.2);     /* read there: about 1 W, and a tuner content with it matches */
    outside(10, TSG_NEED_5W, 3.5, NULL, TSG_END_TIME, 2.2);
    /* the radio's own watts: a step that may give 2.1 times by the row gives 1.7 by its table, so it is taken */
    for (unsigned s = 1; s <= TSG_STEPS; s++) { watt[s] = 0.09 * pow(1.38, s); own[s] = (uint16_t)(watt[s] * 10 + 0.5); }
    outside(5, TSG_NEED_2W5, 1.5, NULL, TSG_END_TIME, 2.5);
    outside(5, TSG_NEED_2W5, 1.5, own, TSG_END_MATCHED, 5.0);
}

/* own tuner's ends and the pause */
static void test_ends(void)
{
    static const struct { tsg_end_t e; tun_result_t r; } m[] = { { TSG_END_NO_POWER, TUN_RES_LOW_POWER }, { TSG_END_NO_READING, TUN_RES_NO_READING },
        { TSG_END_TIME, TUN_RES_TIME }, { TSG_END_TOO_MUCH, TUN_RES_POWER }, { TSG_END_SUPPLY, TUN_RES_POWER }, { TSG_END_UNKEYED, TUN_RES_UNKEYED } };
    for (size_t i = 0; i < N(m); i++) CHECK(tun_stage_result(m[i].e) == m[i].r, "end %u", m[i].e);
    tun_cfg_t cfg;
    tun_cfg_default(&cfg);
    for (unsigned s = 0; s < N(watt); s++) watt[s] = 0.001;     /* nothing for the meter to see */
    const run_t r = tune(14.2e6, 12.5, &cfg, 1, 0, 0);
    CHECK(T.result == TUN_RES_LOW_POWER && T.state == TUN_BYPASSED && G.tries == 1 && r.keyed_ms < 1500, "no power read: %d after %u ms, %u tries", T.result, r.keyed_ms, G.tries);
    CHECK(tsg_wait_ms(&G) == 2000 && tsg_start(&G, 5, 0, TSG_NEED_1W, 25, 1300) == TSG_END_WAIT, "2 s before another");
    tsg_done(&G, 0);
    CHECK(G.tries == 1, "an ended try isn't counted twice");
}

int main(void)
{
    L = tun_layout(TUN_PMR171, 2);
    test_loads(TUN_SEARCH_STOCK, 300);
    test_loads(TUN_SEARCH_LONG, 300);
    test_loads(TUN_SEARCH_STOCK, 150);
    test_finish();
    test_outside();
    test_ends();
    printf("tune wire: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
