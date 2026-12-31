/* SPDX-License-Identifier: GPL-3.0-or-later
 * tuner-fit: the search that works the antenna out from its readings, against a made-up tuner whose parts aren't what the layout
 * says and a meter that isn't exact, on the power stages. The loop is pmr171_tuner_glue.c's, without its radio, with the time
 * a key-up and the relays take.
 *
 *   test_tunefit          the checks
 *   test_tunefit table    the three searches over every load, for docs/reports/tuner-fit.md
 *   test_tunefit R B S A N   one of them, set by set */
#include <complex.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tunestage.h"

static int checks, fails;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define N(a) (sizeof (a) / sizeof (a)[0])
#define REST 60.0f

static const tun_layout_t *L;
static tun_t T;
static tsg_t G;

static uint32_t seed = 1;
static double rnd(void) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0; }
static double pm(double a) { return a * (2.0 * rnd() - 1.0); }
static double bell(void) { return sqrt(-2.0 * log(1.0 - rnd())) * cos(6.283185307 * rnd()); }

/* the radio: watts by step into 50 ohm (test_tunewire.c's, steps 5 to 25), and its tuner as it really is */
static const double owner20[21] = { 0.01, 0.02, 0.04, 0.08, 0.2, 0.5, 1.1, 2, 3.6, 5.4, 9.1, 12, 14, 16, 18, 19, 20, 20, 21, 21, 22 };
static const double owner160[21] = { 1.3, 2.1, 3.6, 5.2, 6.7, 8.3, 11, 12, 13, 14, 15, 15, 16, 16, 16, 16, 17, 17, 17, 18, 18 };
static double watt[TSG_STEPS + 2], less = 1;     /* less: of the watts a step gives by the table */
static _Bool by_line;            /* detectors that follow the straight line the meter had before swr-law, not the bend */
static struct { double l[8], c[8], nh, pf, q; double complex meter; double counts; uint8_t open; } R;
static void radio(double off, double all_l, double all_c, uint8_t open)
{
    for (int i = 0; i < 8; i++) { R.l[i] = L->l_nh[i] * (1 + all_l + pm(off)); R.c[i] = L->c_pf[i] * (1 + all_c + pm(off)); }
    R.nh = 60 * rnd(); R.pf = 70 * rnd(); R.q = 50 + 100 * rnd();
    R.meter = 0.02 * cexp(I * 6.283185307 * rnd()); R.counts = 3; R.open = open;
}
static double complex refl(double hz, double complex g, uint32_t relays)
{
    uint8_t sd, lm, cm;
    double l = R.nh, c = R.pf;
    if (!tun_decode(L, relays, &sd, &lm, &cm)) return g;
    if (lm & R.open) return 0.999;
    for (int i = 0; i < 8; i++) { if (lm >> i & 1) l += R.l[i]; if (cm >> i & 1) c += R.c[i]; }
    const double w = 6.283185307 * hz;
    const double complex x = w * l * 1e-9 * (I + 1 / R.q), y = I * w * c * 1e-12, z = 50.0 * (1 + g) / (1 - g);
    const double complex in = sd == 0 ? z + x : sd == 1 ? 1 / (1 / (z + x) + y) : 1 / (1 / z + y) + x;
    return (in - 50) / (in + 50);
}
static double swr(double g) { return g > 0.998 ? 999 : (1 + g) / (1 - g); }
/* the lowest SWR any set of this radio gives */
static double brute(double hz, double complex g)
{
    double b = cabs(g);
    for (unsigned s = L->first; s < L->n_sides; s++) for (unsigned l = 0; l < 256; l++) if (!(l & R.open)) for (unsigned c = 0; c < 256; c++) {
        const double v = cabs(refl(hz, g, tun_pattern(L, (uint8_t)s, (uint8_t)l, (uint8_t)c)));
        if (v < b) b = v;
    }
    return swr(b);
}
static float count(double w)
{
    const double n = by_line ? (sqrt(w) - 0.343) / 0.002125 : sqrt(234.0 * 234.0 + 488.0 * 488.0 * w) - 234.0, m = REST + (n > 0 ? n : 0) + R.counts * bell();
    return (float)(m > 0 ? m : 0);
}

static txp_result_t yes(void *c, uint32_t hz) { (void)c; (void)hz; return TXP_OK; }
typedef struct { double end, byp, secs, keyed, most, most_new; unsigned sets; _Bool ok, trip, hot; unsigned foreseen, late, left, more; _Bool gave_up, stale; unsigned past; } run_t;
static _Bool talk;
static double complex moved;    /* the load becomes this after move_set sets, or move_fin finishes; 0 never */
static unsigned move_set, move_fin;
static double plain;            /* not 0: a radio without the power stages, this many watts forward */
static tfit_bank_t bank(void);
enum { IN_FIT = 5 };            /* tuner.c's ST_FIT */

static run_t tune(double hz, double complex g, const tun_cfg_t *cfg, _Bool keep)
{
    run_t r = { 0 };
    tun_port_t port = { yes, NULL, NULL };
    tsg_out_t so = { 0 };
    tun_out_t o = { 0 };
    static uint32_t seen[1024];
    uint32_t nothing[64];           /* sets that showed nothing at 1 W, and whether the finishing power read them */
    _Bool done[64];
    unsigned n_none = 0, n_seen = 0, avg = 0, busy = 0, wait = 0, over = 0, ms;
    _Bool keyed = 0;
    uint32_t last_set = 0;          /* the last set read, and what it read */
    uint16_t last_swr = 0;
    const double *w20 = tun_band((uint32_t)hz) <= 2 ? owner160 : owner20;
    for (unsigned s = 5; s <= TSG_TOP; s++) watt[s] = less * 0.72 * w20[s - 5];
    for (unsigned s = 4; s >= 1; s--) watt[s] = watt[s + 1] / 1.6;
    if (!keep) tun_init(&T, L, cfg, &port);
    CHECK(tun_start(&T, (uint32_t)hz) == TUN_RES_NONE, "start %g", hz);
    o.relays = T.relays;
    tsg_init(&G, METERS_PMR171, 2);
    CHECK(tsg_start(&G, tun_band((uint32_t)hz), 1, 0, TSG_TOP, 1300) == TSG_END_NONE, "stages at %g", hz);
    tsg_unit(&G, NULL, 0);
    so.step = G.step;
    for (ms = 0; ms < 60000 && T.state == TUN_TUNING; ms += 10) {
        if ((move_set && T.reads >= move_set) || (move_fin && T.fit_fins >= move_fin)) g = moved;
        if (o.relays_changed) busy = 3;
        const double complex gm = refl(hz, g, o.relays) + R.meter;
        const double a = cabs(gm) < 0.9999 ? cabs(gm) : 0.9999, w = plain > 0 ? plain : watt[so.step ? so.step : 1];
        const _Bool res = keyed && ++avg >= 5;
        if (res) avg = 0;
        tun_in_t in = { .dt_ms = busy ? 0 : 10, .busy_ms = busy ? 10 : 0, .keyed = keyed, .power_is_lowest = 1, .step_known = 1, .reading = res, .tot_s = 61, .staged = !(plain > 0) };
        if (keyed) {
            unsigned i = 0;
            r.keyed += 0.01;
            while (i < n_seen && seen[i] != o.relays) i++;
            if (i == n_seen && w > r.most_new) r.most_new = w;
            if (i == n_seen && res && n_seen < N(seen)) seen[n_seen++] = o.relays;
            if (w > r.most) r.most = w;
        }
        tsg_in_t si = { .dt_ms = 10, .keyed = keyed, .searching = !o.finishing, .reading = res, .step = so.step };
        if (res) {
            meters_raw_swr(METERS_PMR171, 2, count(w), count(w * a * a), REST, REST, &si.r);
            over = si.r.kind == METERS_RAW_SWR && si.r.swr_x100 > 1000 ? over + 1 : 0;     /* txprotect.c's: 25 such in a row, over the tune's key-ups */
            if (over >= 25) { in.tripped = TXPR_VSWR_HIGH; r.trip = 1; }
        }
        const uint8_t was = so.step;
        tsg_tick(&G, &si, &so);
        if (so.end != TSG_END_NONE) in.stage_end = tun_stage_result((tsg_end_t)so.end);
        else if (so.step != was) avg = 0;
        in.low_only = G.low;
        in.power_moving = !tsg_steady(&G) || so.step != was;
        in.final = G.stage == TSG_MATCH && G.top;
        if (plain > 0) in.power_moving = in.final = 0;
        in.fwd_w = si.r.fwd_w; in.rev_w = si.r.rev_w; in.swr_x100 = si.r.swr_x100;
        if (plain > 0 && in.rev_w <= 0.0f && in.swr_x100) in.swr_x100 = 100;     /* known issue 5: 1.00 where nothing shows */
        const unsigned reads = T.reads, fins = T.fit_fins;
        const _Bool fine = T.stage == IN_FIT && T.byp_fin && T.byp_swr <= 200u && T.byp_swr <= cfg->accept_x100;
        const uint32_t set = o.relays;
        const _Bool fin = T.fin;
        const _Bool sure = T.stage == IN_FIT && T.fit_sure && !T.fin && !G.low, none = res && in.rev_w <= 0.0f && in.fwd_w > 0.0f;
        tun_tick(&T, &in, &o);
        uint8_t sd15, lm15, cm15;       /* a set read at 1.5 or under with the search's own power, and it goes on */
        r.past += T.stage == IN_FIT && T.reads != reads && !fin && in.swr_x100 && in.swr_x100 <= TUN_FIT_GOOD && tun_decode(L, set, &sd15, &lm15, &cm15) && T.state == TUN_TUNING;
        r.more += T.reads != reads && fine;         /* the bypass is good at the finishing power, and it reads on */
        if (in.reading && (T.reads != reads || T.fit_fins != fins)) { last_set = set; last_swr = in.swr_x100; }
        if (T.reads != reads && none && !in.final && n_none < N(nothing)) { nothing[n_none] = set; done[n_none++] = 0; }
        if (in.final) for (unsigned i = 0; i < n_none; i++) if (nothing[i] == set) done[i] = 1;
        if (T.reads != reads && sure && none) { r.foreseen++; r.late += !T.fin && T.state == TUN_TUNING; }
        if (talk && T.reads != reads) {
            uint8_t sd, lm, cm;
            const _Bool net = tun_decode(L, set, &sd, &lm, &cm);
            printf("  %5.2f s %s %u L %02x C %02x  true %.2f, read %s%.2f at %.2f W%s\n", ms / 1000.0, net ? "side" : "bypass", sd, lm, cm, swr(cabs(refl(hz, g, set))),
                   in.rev_w > 0 ? "" : "under ", in.swr_x100 / 100.0, (double)in.fwd_w, in.final ? ", finish" : "");
        }
        if (o.restart) avg = 0;
        r.hot |= o.relays_changed && o.key;
        const _Bool k = o.key && !busy && T.state == TUN_TUNING;
        if (busy) busy--;
        wait = k ? wait + 1 : 0;
        if ((k && wait > 9) != keyed) avg = 0;
        keyed = k && wait > 9;          /* a key-up takes about 0.1 s: 0.28 s a set, as on a radio */
    }
    tsg_done(&G, T.state == TUN_MATCHED);
    r.secs = ms / 1000.0; r.sets = T.reads; r.byp = swr(cabs(g));
    r.end = swr(cabs(refl(hz, g, T.relays)));
    r.ok = T.state != TUN_TUNING;
    r.stale = T.state == TUN_MATCHED && T.relays == last_set && last_swr > T.best_swr + T.best_swr / 4u;    /* what it says isn't the set's last reading */
    const _Bool none_found = T.result == TUN_RES_NO_MATCH && T.stage == IN_FIT && T.reads < T.cfg.step_limit;
    r.gave_up = none_found && T.d_rho > 0.0f && !tfit_fits(&T.fit);
    uint8_t sd, lm, cm;
    if (r.ok && T.stage == IN_FIT && T.reads < T.cfg.step_limit && T.d_rho > 0.0f && T.d_rho < 2.0f && T.fit_fins < TUN_FIT_FINS && tun_decode(L, T.relays, &sd, &lm, &cm)) {
        const tfit_bank_t b = bank();       /* it stays on a set that isn't good with another left that shows nothing at 1 W and is foreseen to be better */
        const float g_end = tfit_foresee(&T.fit, &b, sd, lm, cm);
        for (unsigned i = 0; i < n_none; i++) if (!done[i] && tun_decode(L, nothing[i], &sd, &lm, &cm)) r.left += tfit_foresee(&T.fit, &b, sd, lm, cm) < g_end - 0.01f;
    }
    if (talk) printf("  ends %d in %.2f s, %u sets: true SWR %.2f, said %u, bypass %.2f, cost %.1f of %u, load %.2f %.2f (true %.2f %.2f), stage %u\n", T.result, r.secs, r.sets, r.end, T.best_swr, r.byp,
                     (double)T.fit.load[0].cost, T.fit.n, (double)T.fit.load[0].u, (double)T.fit.load[0].v, creal(g), cimag(g), T.stage);
    return r;
}

static const struct { const char *name; double hz; } bands[] = { { "160", 1.9e6 }, { "80", 3.6e6 }, { "60", 5.35e6 }, { "40", 7.1e6 }, { "30", 10.12e6 }, { "20", 14.2e6 },
                                                             { "17", 18.1e6 }, { "15", 21.2e6 }, { "12", 24.94e6 }, { "10", 28.5e6 } };
static const double swrs[] = { 1.5, 2, 3, 5, 7, 10 };
static const struct { const char *name; double l, c; unsigned open; } radios[] = {
    { "no coil open", 0, 0, 0 }, { "one coil open", 0, 0, 1 }, { "two coils open", 0, 0, 2 }, { "every part high by 15 to 20 % more", 0.2, 0.15, 0 } };
enum { ANG = 12 };

/* load a of ANG round the circle, at swrs[s], on band b, and radio kind q: always the same one */
static double complex load_of(size_t q, size_t b, size_t s, int a)
{
    uint8_t open = 0;
    seed = (uint32_t)(7919u * (q * 1000 + b * 100 + s * 12 + (unsigned)a) + 5u);
    for (unsigned i = 0; i < radios[q].open; i++) open |= (uint8_t)(1u << (unsigned)(rnd() * 8));
    radio(0.15, radios[q].l, radios[q].c, open);
    return (swrs[s] - 1) / (swrs[s] + 1) * cexp(I * 6.283185307 * (a + rnd()) / ANG);
}

/* [search]: ends at 1.5 or under, at 2 or under, sets, seconds, ended by the SWR trip, the most watts, into a set not read before */
typedef struct { unsigned n, can15, can2, u15[3], u2[3], sets[3], trip[3], wrong_coil, hot, worse, fell; double secs[3], slow[3], most, most_new; unsigned foreseen, late, left, gave_up, low; double low_most, worst; unsigned past; } sum_t;
static sum_t sums(size_t q, size_t b, unsigned searches, int step)
{
    sum_t t = { 0 };
    for (size_t s = 0; s < N(swrs); s++) for (int a = (int)(s + b) % step; a < ANG; a += step) {
        const double complex g = load_of(q, b, s, a);
        const double best = brute(bands[b].hz, g);
        const uint32_t from = seed;
        t.n++; t.can15 += best <= 1.5; t.can2 += best <= 2;
        for (uint8_t k = 0; k < 3; k++) if (searches >> k & 1) {
            tun_cfg_t c;
            tun_cfg_default(&c);
            c.search = k;
            seed = from;
            const run_t r = tune(bands[b].hz, g, &c, 0);
            t.u15[k] += r.end <= 1.5; t.u2[k] += r.end <= 2.005; t.sets[k] += r.sets; t.secs[k] += r.secs; t.trip[k] += r.trip;
            if (r.secs > t.slow[k]) t.slow[k] = r.secs;
            CHECK(r.ok, "%s m load %zu %d: ends", bands[b].name, s, a);
            if (k != TUN_SEARCH_FIT) continue;
            t.foreseen += r.foreseen; t.late += r.late; t.left += r.left; t.gave_up += r.gave_up;
            if (G.low && T.result == TUN_RES_MATCHED) { t.low++; t.low_most = r.most > t.low_most ? r.most : t.low_most; }
            t.wrong_coil += (T.l_out & ~R.open) != 0;
            if (T.state == TUN_MATCHED && !T.over && r.end > t.worst) t.worst = r.end;
            t.past += r.past;
            t.hot += r.hot; t.worse += r.end > r.byp * 1.1; t.fell += T.reads > TUN_FIT_SETS + 6u;
            if (r.most > t.most) t.most = r.most;
            if (r.most_new > t.most_new) t.most_new = r.most_new;
        }
    }
    return t;
}

static void table(void)
{
    for (size_t q = 0; q < N(radios); q++) {
        printf("%s\n   m | can 1.5, 2 | stock | long | quick: ends at 1.5 or under, 2 or under, sets, seconds, tripped\n", radios[q].name);
        for (size_t b = 0; b < N(bands); b++) {
            const sum_t t = sums(q, b, 7, 1);
            printf("%4s | %2u %2u", bands[b].name, t.can15, t.can2);
            for (int k = 0; k < 3; k++) printf(" | %2u %2u %4.1f %4.1f %2u", t.u15[k], t.u2[k], (double)t.sets[k] / t.n, t.secs[k] / t.n, t.trip[k]);
            printf(" | slowest %.1f, over 20 sets %u, a good coil left out %u\n", t.slow[2], t.fell, t.wrong_coil);
        }
    }
}

/* the whole search, on every band, a third of the table's loads */
static void test_all(void)
{
    static const unsigned least[] = { 99, 97, 97, 97 };        /* per cent of the loads some set brings to 2 or under */
    for (size_t q = 0; q < N(radios); q++) {
        unsigned n = 0, can = 0, got = 0, sets = 0, wrong = 0, trip = 0, worse = 0, foreseen = 0, late = 0, left = 0, gave = 0, low = 0;
        double secs = 0;
        for (size_t b = 0; b < N(bands); b++) {
            const sum_t t = sums(q, b, 1u << TUN_SEARCH_FIT, 3);
            n += t.n; can += t.can2; got += t.u2[2]; sets += t.sets[2]; secs += t.secs[2]; wrong += t.wrong_coil; trip += t.trip[2]; worse += t.worse;
            foreseen += t.foreseen; late += t.late; left += t.left; gave += t.gave_up; low += t.low;
            CHECK(t.low_most <= 2.21, "%s m: %.1f W on a band not measured", bands[b].name, t.low_most);
            CHECK(t.past == 0, "%s m, %s: it goes on %u times from a set that reads 1.5 or under", bands[b].name, radios[q].name, t.past);
            CHECK(!t.hot, "%s: relays moved with the carrier on", bands[b].name);
            CHECK(t.most <= 2.5 && t.most_new <= 2.21, "%s m: %.1f W, %.1f W into a set not read before", bands[b].name, t.most, t.most_new);
        }
        printf("%s: %u of the %u loads that can be matched end at 2.0 or under, %.1f sets and %.1f s each; %u ended by the SWR trip, %u worse than without the tuner, %u with a good coil left out\n",
               radios[q].name, got, can, (double)sets / n, secs / n, trip, worse, wrong);
        printf("   foreseen and nothing shown %u, not finished at once %u; gave up with candidates left %u, with no load that fits %u; low band %u\n", foreseen, late, left, gave, low);
        CHECK(late == 0 && foreseen > 0, "%s: %u sets foreseen that show nothing not finished at once", radios[q].name, late);
        CHECK(low > 0, "%s: no match on the low band", radios[q].name);
        CHECK(got * 100u >= can * least[q], "%s: %u of %u", radios[q].name, got, can);
        CHECK(sets < 9u * n && secs < 3.2 * n, "%s: %.1f sets, %.1f s", radios[q].name, (double)sets / n, secs / n);
        CHECK(worse == 0 && trip * 50u <= n && wrong * 50u <= n, "%s: %u worse, %u trips, %u coils", radios[q].name, worse, trip, wrong);
    }
}

static tfit_bank_t bank(void)
{
    return (tfit_bank_t){ &L->net, L->l_nh, L->c_pf, L->n_l, L->n_c, L->first, L->n_sides, T.l_sort, T.c_sort, T.nl, 256u };
}
/* an exact tuner: the layout's own values, no noise */
static void exact(void)
{
    radio(0, 0, 0, 0);
    R.nh = L->net.stray_nh; R.pf = L->net.stray_pf; R.q = L->net.q; R.meter = 0; R.counts = 0;
}

/* the sum by itself */
static void test_sum(void)
{
    static const uint8_t set[][3] = { { 1, 0x08, 0 }, { 1, 0x20, 0x20 }, { 2, 0x10, 0x10 }, { 2, 0x04, 0x40 }, { 1, 0, 0x30 }, { 2, 0x18, 0x22 } };
    tun_init(&T, L, NULL, NULL);
    const tfit_bank_t b = bank();
    unsigned sures = 0, hones = 0;
    exact();
    CHECK(L->net.c_at[0] == TFIT_C_UNKNOWN && L->net.c_at[1] == TFIT_C_RADIO && L->net.c_at[2] == TFIT_C_ANTENNA, "the PMR-171's sides");
    for (size_t f = 1; f < 6; f++) for (int a = 0; a < 16; a++) {
        const double complex g = 0.2 * (1 + a % 4) * cexp(I * 6.283185307 * a / 16);
        tfit_t F;
        float d = 0, worst = 0;
        tfit_start(&F, (uint32_t)bands[f].hz);
        tfit_add(&F, TFIT_BYPASS, 0, 0, (uint16_t)(100 * swr(cabs(g)) + 0.5), 0, 4.0f, 1);
        for (size_t i = 0; i < N(set); i++) {
            const double v = cabs(refl(bands[f].hz, g, tun_pattern(L, set[i][0], set[i][1], set[i][2])));
            tfit_add(&F, set[i][0], set[i][1], set[i][2], (uint16_t)(100 * swr(v) + 0.5), 0, 4.0f, 0);
        }
        tfit_solve(&F, &b);
        CHECK(F.n == 7 && tfit_fits(&F) && fabs((double)F.load[0].u - creal(g)) < 0.03 && fabs((double)F.load[0].v - cimag(g)) < 0.03,
              "%s m load %d: %.3f %.3f, found %.3f %.3f, cost %.1f", bands[f].name, a, creal(g), cimag(g), (double)F.load[0].u, (double)F.load[0].v, (double)F.load[0].cost);
        for (unsigned i = 1; i < 200; i++) {            /* and with it every other set */
            const uint8_t sd = (uint8_t)(1 + i % 2), lm = (uint8_t)(i * 37), cm = (uint8_t)(i * 101);
            d = fabsf(tfit_foresee(&F, &b, sd, lm, cm) - (float)cabs(refl(bands[f].hz, g, tun_pattern(L, sd, lm, cm))));
            if (d > worst) worst = d;
        }
        CHECK(worst < 0.08f, "%s m load %d: a set foreseen %.3f off", bands[f].name, a, (double)worst);
        tfit_set_t s;
        _Bool sure;
        if (tfit_hone(&F, &b, &s)) {                    /* the set that tells the load best: one the meter shows at 1 W, one coil and one capacitor at most */
            const double v = cabs(refl(bands[f].hz, g, tun_pattern(L, s.side, s.lm, s.cm)));
            hones++;
            CHECK(v > 0.37 && v < 0.88 && !(s.lm & (s.lm - 1u)) && !(s.cm & (s.cm - 1u)), "%s m load %d: a set to hone on that reads %.2f", bands[f].name, a, v);
        }
        CHECK(tfit_next(&F, &b, &s, &sure), "%s m load %d: a set", bands[f].name, a);
        for (size_t i = 0; i < N(set); i++) CHECK(s.side != set[i][0] || s.lm != set[i][1] || s.cm != set[i][2], "a set read before");
        if (!sure) { CHECK(F.n_load > 1, "%s m load %d: not sure, with one load", bands[f].name, a); continue; }     /* another load with parts a little off fits too */
        sures++;
        const double end = swr(cabs(refl(bands[f].hz, g, tun_pattern(L, s.side, s.lm, s.cm)))), best = brute(bands[f].hz, g);
        CHECK(end < best + 0.25, "%s m load %d: the set gives %.2f, the best there is %.2f", bands[f].name, a, end, best);
    }
    CHECK(hones >= 72, "a set to hone on for %u of 80 loads", hones);
    CHECK(sures >= 72, "sure of the set for %u of 80 loads", sures);
}

/* "at most", "at least", not read, a coil that is open */
static void test_kinds(void)
{
    const double hz = 7.1e6;
    const double complex g = 0.6 * cexp(I * 2.0);
    tfit_t F, H;
    tfit_set_t s;
    _Bool sure;
    tun_init(&T, L, NULL, NULL);
    const tfit_bank_t b = bank();
    exact();
    tfit_start(&F, 7100000u);
    tfit_add(&F, TFIT_BYPASS, 0, 0, 400, 0, 1.0f, 0);
    tfit_solve(&F, &b);
    CHECK(F.n_load > 1 && tfit_next(&F, &b, &s, &sure) && !sure, "the bypass alone tells no angle: %u loads", F.n_load);
    static const uint8_t set[][3] = { { 1, 0x08, 0 }, { 2, 0x10, 0x10 }, { 1, 0x20, 0x20 }, { 2, 0x04, 0x40 }, { 1, 0x10, 0x08 } };
    for (size_t i = 0; i < N(set); i++)
        tfit_add(&F, set[i][0], set[i][1], set[i][2], (uint16_t)(100 * swr(cabs(refl(hz, g, tun_pattern(L, set[i][0], set[i][1], set[i][2]))))), 0, 1.0f, 0);
    tfit_solve(&F, &b);
    const float cost = F.load[0].cost;
    CHECK(tfit_best(&F, &b, &s) && s.g < 0.15f, "foreseen %.2f", (double)s.g);
    H = F;
    tfit_add(&H, s.side, s.lm, s.cm, 280, 1, 1.0f, 0);       /* the match shows nothing at 1 W: under 2.8, and never 2.8 */
    tfit_solve(&H, &b);
    CHECK(H.load[0].cost <= cost + 0.05f && fabs((double)H.load[0].u - creal(g)) < 0.05 && fabs((double)H.load[0].v - cimag(g)) < 0.05, "\"at most 2.8\" costs %.2f, %.2f before", (double)H.load[0].cost, (double)cost);
    float at;
    CHECK(tfit_pick(&H, &b, &at) == (int)H.n - 1 && at < 0.15f && H.r[H.n - 1].kind == TFIT_UNDER, "the best read: by what is foreseen of it, %.2f", (double)at);
    H = F;
    tfit_add(&H, s.side, s.lm, s.cm, 280, 0, 1.0f, 0);       /* read as 2.8, it doesn't fit */
    tfit_solve(&H, &b);
    CHECK(H.load[0].cost > cost + 4.0f, "a reading of 2.8 there costs %.2f", (double)H.load[0].cost);
    H = F;
    tfit_none(&H, s.side, s.lm, s.cm);
    const tfit_set_t was = s;
    tfit_solve(&H, &b);
    CHECK(H.load[0].cost <= cost + 0.05f && tfit_best(&H, &b, &s) && (s.side != was.side || s.lm != was.lm || s.cm != was.cm), "a set with no reading says nothing and isn't asked for again");
    H = F;                                                  /* 2100 nH reads open, with 620 nH, which read well */
    uint8_t cm = 0;
    for (unsigned i = 0; i < 256; i++) if (tfit_foresee(&F, &b, 2, 0x50, (uint8_t)i) < tfit_foresee(&F, &b, 2, 0x50, cm)) cm = (uint8_t)i;
    CHECK(tfit_foresee(&F, &b, 2, 0x50, cm) < 0.7f, "%.2f", (double)tfit_foresee(&F, &b, 2, 0x50, cm));
    tfit_add(&H, 2, 0x50, cm, 9900, 0, 1.0f, 0);
    tfit_solve(&H, &b);
    CHECK(H.open == 0x40 && H.avoid == 0x40 && fabs((double)H.load[0].u - creal(g)) < 0.05, "the open coil is named: %02x, %02x", H.open, H.avoid);
    CHECK(tfit_best(&H, &b, &s) && !(s.lm & 0x40), "and kept out");
    tfit_add(&H, 2, 0x40, 0x01, 500, 0, 1.0f, 0);
    CHECK(H.good & 0x40, "it reads well after all");
    tfit_start(&H, 7100000u);                               /* every set all back, the bypass good: not a coil */
    tfit_add(&H, TFIT_BYPASS, 0, 0, 300, 0, 1.0f, 0);
    for (unsigned i = 0; i < 8; i++) { tfit_add(&H, 1, (uint8_t)(1u << i), 0, 9900, 0, 1.0f, 0); tfit_solve(&H, &b); CHECK(!H.open, "no set read well: %02x", H.open); }
    for (unsigned i = 0; i < 40; i++) tfit_add(&H, 2, (uint8_t)i, 1, 300, 0, 1.0f, 0);
    CHECK(H.n == TFIT_READS, "%u readings kept", H.n);
}

/* what the search does round it */
static void test_round(void)
{
    tun_cfg_t c;
    tun_cfg_default(&c);
    CHECK(c.search == TUN_SEARCH_FIT, "the default");
    /* a match stored near by is tried first, and kept */
    double complex g = load_of(0, 3, 3, 1);
    run_t r = tune(7.1e6, g, &c, 0);
    CHECK(T.result == TUN_RES_MATCHED && r.end <= 2, "a first tune: %.2f", r.end);
    const uint32_t kept = T.relays;
    r = tune(7.2e6, g, &c, 1);
    CHECK(T.kept && T.relays == kept && r.sets <= 3, "the stored match first: %u sets", r.sets);
    /* that one no good any more: its reading and the bypass's count, and the search goes on from them */
    g = load_of(0, 3, 4, 7);
    r = tune(7.28e6, g, &c, 1);
    CHECK(!T.kept && r.end <= 2 && r.sets <= 12, "rejected, then searched: %.2f, %u sets", r.end, r.sets);
    uint8_t sd, lm, cm;
    unsigned at = 0;
    CHECK(tun_decode(L, kept, &sd, &lm, &cm), "the stored match is a set");
    while (at < T.fit.n && (T.fit.r[at].side != sd || T.fit.r[at].lm != lm || T.fit.r[at].cm != cm)) at++;
    CHECK(at < T.fit.n, "the stored match's reading counts for the sum");
    /* a radio without the power stages, under 1 W forward: a low SWR read there isn't trusted (known issue 5) */
    unsigned under = 0;
    for (int a = 0; a < ANG; a++) {
        plain = a % 2 ? 0.3 : 0.6;
        g = load_of(0, 5, 2, a);
        (void)tune(14.2e6, g, &c, 0);
        for (unsigned i = 0; i < T.fit.n; i++) {
            under += T.fit.r[i].kind == TFIT_UNDER;
            CHECK(T.fit.r[i].kind != TFIT_UNDER || T.fit.r[i].swr_x100 >= TUN_FIT_FLOOR, "%.1f W: at most %u", plain, T.fit.r[i].swr_x100);
            CHECK(T.fit.r[i].kind != TFIT_SWR || T.fit.r[i].g > 0.41f, "%.1f W: a reflection of %.2f taken as it is", plain, (double)T.fit.r[i].g);
        }
    }
    plain = 0;
    printf("low power: %u readings under the floor\n", under);
    CHECK(under > 0, "low power: no reading under the floor");
    /* parts far off what the sum allows for: it doesn't give up while no load explains the readings */
    unsigned gave = 0, went = 0;
    for (unsigned i = 0; i < 120; i++) {
        seed = 77u + 31u * i;
        radio(0.45, i & 1 ? 0.3 : -0.3, i & 2 ? 0.3 : -0.3, 0);
        g = (0.2 + 0.6 * rnd()) * cexp(I * 6.283185307 * rnd());
        r = tune(bands[1 + i % 9].hz, g, &c, 0);
        gave += r.gave_up; went += T.stage != IN_FIT;
    }
    printf("parts far off: %u of 120 went over to the long search, %u gave up with no load that fits\n", went, gave);
    CHECK(!gave && went, "parts far off: %u gave up", gave);
    /* a layout that doesn't say where the capacitors are: the long search */
    tun_layout_t was = *L, e = *L;
    memset(&e.net, 0, sizeof e.net);
    L = &e;
    g = load_of(0, 3, 3, 1);
    (void)tune(7.1e6, g, &c, 0);
    CHECK(T.fit.n == 0 && T.reads > 20u && T.state != TUN_TUNING, "sides not known: %u sets", T.reads);
    /* one that says it wrong: no load explains the readings, and the long search finds a match or the bypass stays */
    unsigned ok = 0, n = 0, worse = 0;
    double secs = 0;
    e = was; e.net.c_at[1] = TFIT_C_ANTENNA; e.net.c_at[2] = TFIT_C_RADIO;
    for (size_t b = 1; b < 6; b++) for (size_t s = 2; s < 5; s++) for (int a = 0; a < ANG; a += 4) {
        g = load_of(0, b, s, a);
        r = tune(bands[b].hz, g, &c, 0);
        n++; ok += r.end <= 3; worse += r.end > r.byp * 1.1; secs += r.secs;
        CHECK(r.ok && r.secs <= 23, "sides the wrong way round: %.1f s", r.secs);
    }
    printf("sides the wrong way round: %u of %u at 3.0 or under, %u worse than without the tuner, %.1f s each\n", ok, n, worse, secs / n);
    CHECK(!worse && ok * 10u >= n * 9u, "sides the wrong way round: %u of %u, %u worse", ok, n, worse);
    L = tun_layout(TUN_PMR171, 2);
    /* the user's limits hold: readings and time */
    c.step_limit = TUN_STEPS_MIN; c.time_limit_ms = TUN_TIME_MIN_MS;
    for (int a = 0; a < ANG; a++) {
        g = load_of(2, 5, 5, a);
        r = tune(14.2e6, g, &c, 0);
        CHECK(r.sets <= TUN_STEPS_MIN + TUN_TIES && r.secs <= 2.1, "limits: %u sets, %.1f s", r.sets, r.secs);
    }
}

/* the finish: what it reads counts, once, and as it is now */
static void test_finish(void)
{
    tun_cfg_t c;
    tun_cfg_default(&c);
    /* a stored match on the side with no capacitors, tried first and turned down at the finishing power: its reading is no use to the sum */
    const tun_port_t port = { yes, NULL, NULL };
    unsigned in = 0, down = 0;
    for (unsigned i = 0; i < 96; i++) {
        const double complex g = load_of(0, 3, i % 4u, (int)(i / 4u % ANG));
        c.accept_x100 = i & 1 ? 150 : 200;
        tun_init(&T, L, &c, &port);
        CHECK(tun_mem_store(&T, 7100000u, 0, (uint8_t)(1u << (i % 5u)), 0, 140) >= 0, "stored");
        (void)tune(7.28e6, g, &c, 1);
        down += !T.kept;
        for (unsigned k = 0; k < T.fit.n; k++) in += T.fit.r[k].side == 0;
    }
    CHECK(down > 0 && in == 0, "a side with no known capacitors: %u of its readings in the sum, %u turned down", in, down);
    /* the bypass turns out good at the finishing power: that is the end, and no set is read again */
    unsigned more = 0, n = 0, stale = 0, moves = 0;
    less = 0.9; c.accept_x100 = 150;            /* swr-law: 0.7 W shows 1.54 at the least, so a limit of 1.5 has a finish */
    for (size_t b = 1; b < N(bands); b++) if (b != 2) for (int a = 0; a < ANG; a++) {
        const run_t r = tune(bands[b].hz, load_of(0, b, 0, a), &c, 0);
        more += r.more; n += T.byp_fin;
    }
    CHECK(n > 0 && more == 0, "the bypass good at the finishing power %u times, and %u readings after it", n, more);
    /* the antenna, or an outside tuner, moves after the first finish: a set read again counts as it reads now */
    move_fin = 1;
    for (size_t b = 1; b < N(bands); b++) if (b != 2) for (size_t s = 1; s < 5; s++) for (int a = 0; a < ANG; a += 2) {
        moved = 0.75 * cexp(I * (1.7 * a + (double)s));
        const run_t r = tune(bands[b].hz, load_of(0, b, s, a), &c, 0);
        stale += r.stale; moves += T.fit_fins > 1u;
    }
    move_fin = 0; less = 1;
    CHECK(moves > 0 && stale == 0, "the load moved after the first finish: %u of %u say what the set read before", stale, moves);
    /* another set that shows nothing at 1 W and is foreseen to be better gets its finish too (band, SWR, angle, accept) */
    static const unsigned others[][4] = { { 5, 2, 4, 150 }, { 7, 2, 4, 150 }, { 9, 3, 7, 150 }, { 5, 2, 4, 200 }, { 7, 2, 4, 200 }, { 9, 3, 7, 200 } };
    for (size_t i = 0; i < N(others); i++) {
        c.accept_x100 = (uint16_t)others[i][3];
        const run_t r = tune(bands[others[i][0]].hz, load_of(0, others[i][0], others[i][1], (int)others[i][2]), &c, 0);
        CHECK(r.left == 0, "%s m load %u %u: %u sets left that are foreseen to be better", bands[others[i][0]].name, others[i][1], others[i][2], r.left);
    }
    /* the load moves in the middle, nothing explains the readings and there is nothing left to ask: the long search */
    static const unsigned mixed[][4] = { { 7, 2, 1, 150 }, { 7, 4, 5, 150 }, { 8, 3, 0, 150 }, { 9, 3, 11, 150 }, { 7, 1, 4, 200 }, { 7, 2, 1, 200 } };
    for (size_t i = 0; i < N(mixed); i++) {
        c.accept_x100 = (uint16_t)mixed[i][3];
        move_set = 3u + mixed[i][2] % 6u; moved = 0.7 * cexp(I * (1.3 * mixed[i][2] + mixed[i][1]));
        const run_t r = tune(bands[mixed[i][0]].hz, load_of(0, mixed[i][0], mixed[i][1], (int)mixed[i][2]), &c, 0);
        CHECK(T.state != TUN_MATCHED || r.end <= T.best_swr / 80.0, "%s m load %u %u: says %u, and it is %.2f", bands[mixed[i][0]].name, mixed[i][1], mixed[i][2], T.best_swr, r.end);
        CHECK(T.stage != IN_FIT || tfit_fits(&T.fit), "%s m load %u %u: it gave up with no load that fits", bands[mixed[i][0]].name, mixed[i][1], mixed[i][2]);
    }
    /* and with every search: a set that read good before the load moved, with others read since, isn't a match before it is read again */
    unsigned lies = 0, kept = 0, late = 0;
    for (uint8_t k = 0; k < 3u; k++) for (size_t b = 1; b < N(bands); b++) for (unsigned s = 1; s < 6; s++) for (int a = 0; a < ANG; a += 3) {
        c.search = k; c.accept_x100 = a & 1 ? 150 : 200;
        move_set = 2u + (unsigned)(a + (int)s) % 7u; moved = 0.6 * cexp(I * (1.1 * a + s));
        const run_t r = tune(bands[b].hz, load_of(0, b, s, a), &c, 0);
        late += r.secs > 18.9;
        if (T.best_swr > TUN_FIN_SWR) continue;      /* not read again: over 3.0 it isn't called a match */
        kept += T.state == TUN_MATCHED; lies += T.state == TUN_MATCHED && r.end > T.best_swr / 80.0;
    }
    move_set = 0;
    CHECK(late > 0, "none ended by the time limit");
    CHECK(kept > 200 && lies == 0, "the load moved in the middle: %u of %u matches are not what they say", lies, kept);
}

/* a radio whose detectors follow the straight line and not the bend (another board, or the law wrong): a few counts back stand for
 * more than the meter takes them for, so a match may be worse than it says. How bad, and that it is still better than no tuner */
static void test_line_law(void)
{
    by_line = 1;
    unsigned n = 0, can = 0, got = 0, worse = 0, trip = 0;
    double worst = 0;
    for (size_t q = 0; q < N(radios); q++) for (size_t b = 0; b < N(bands); b++) {
        const sum_t t = sums(q, b, 1u << TUN_SEARCH_FIT, 3);
        n += t.n; can += t.can2; got += t.u2[2]; worse += t.worse; trip += t.trip[2];
        if (t.worst > worst) worst = t.worst;
        CHECK(t.most <= 2.5 * 1.1, "by the line, %s m: %.1f W", bands[b].name, t.most);
    }
    by_line = 0;
    printf("detectors by the straight line: %u of %u end at 2.0 or under, the worst match %.2f, %u worse than without the tuner, %u trips of %u\n", got, can, worst, worse, trip, n);
    CHECK(worse == 0 && worst <= 3.6 && got * 100u >= can * 85u && trip * 50u <= n, "by the line: %u of %u, worst %.2f, %u worse, %u trips", got, can, worst, worse, trip);
}

int main(int argc, char **argv)
{
    L = tun_layout(TUN_PMR171, 2);
    if (argc > 1 && !strcmp(argv[1], "table")) { table(); return fails != 0; }
    if (argc > 5) {         /* one tune, set by set: radio kind, band, SWR, angle, search */
        tun_cfg_t c;
        tun_cfg_default(&c);
        c.search = (uint8_t)atoi(argv[5]);
        const size_t b = (size_t)atoi(argv[2]) % N(bands);
        const double complex g = load_of((size_t)atoi(argv[1]) % N(radios), b, (size_t)atoi(argv[3]) % N(swrs), atoi(argv[4]));
        printf("the best there is %.2f; open coils %02x\n", brute(bands[b].hz, g), R.open);
        talk = 1;
        (void)tune(bands[b].hz, g, &c, 0);
        return 0;
    }
    test_sum();
    test_kinds();
    test_round();
    test_finish();
    test_line_law();
    test_all();
    printf("test_tunefit: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
