/* SPDX-License-Identifier: GPL-3.0-or-later
 * tuner-fit: the search that works the antenna out from its readings, against a made-up tuner whose parts aren't what the layout
 * says and a meter that isn't exact, on the power stages. The loop is pmr171_tuner_glue.c's, without its radio, with the time
 * a key-up and the relays take.
 *
 *   test_tunefit          the checks
 *   test_tunefit table    the three searches over every load, for docs/reports/tuner-fit.md */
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
static double watt[TSG_STEPS + 2];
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
    const double n = (sqrt(w) - 0.343) / 0.002125, m = REST + (n > 0 ? n : 0) + R.counts * bell();
    return (float)(m > 0 ? m : 0);
}

static txp_result_t yes(void *c, uint32_t hz) { (void)c; (void)hz; return TXP_OK; }
typedef struct { double end, byp, secs, keyed, most, most_new; unsigned sets; _Bool ok, trip, hot; } run_t;
static _Bool talk;

static run_t tune(double hz, double complex g, const tun_cfg_t *cfg, _Bool keep)
{
    run_t r = { 0 };
    tun_port_t port = { yes, NULL, NULL };
    tsg_out_t so = { 0 };
    tun_out_t o = { 0 };
    static uint32_t seen[1024];
    unsigned n_seen = 0, avg = 0, busy = 0, wait = 0, over = 0, ms;
    _Bool keyed = 0;
    const double *w20 = tun_band((uint32_t)hz) <= 2 ? owner160 : owner20;
    for (unsigned s = 5; s <= TSG_TOP; s++) watt[s] = 0.72 * w20[s - 5];
    for (unsigned s = 4; s >= 1; s--) watt[s] = watt[s + 1] / 1.6;
    if (!keep) tun_init(&T, L, cfg, &port);
    CHECK(tun_start(&T, (uint32_t)hz) == TUN_RES_NONE, "start %g", hz);
    o.relays = T.relays;
    tsg_init(&G, METERS_PMR171, 2);
    CHECK(tsg_start(&G, tun_band((uint32_t)hz), 1, 0, TSG_TOP, 1300) == TSG_END_NONE, "stages at %g", hz);
    tsg_unit(&G, NULL, 0);
    so.step = G.step;
    for (ms = 0; ms < 60000 && T.state == TUN_TUNING; ms += 10) {
        if (o.relays_changed) busy = 3;
        const double complex gm = refl(hz, g, o.relays) + R.meter;
        const double a = cabs(gm) < 0.9999 ? cabs(gm) : 0.9999, w = watt[so.step ? so.step : 1];
        const _Bool res = keyed && ++avg >= 5;
        if (res) avg = 0;
        tun_in_t in = { .dt_ms = busy ? 0 : 10, .busy_ms = busy ? 10 : 0, .keyed = keyed, .power_is_lowest = 1, .step_known = 1, .reading = res, .tot_s = 61, .staged = 1 };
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
        in.fwd_w = si.r.fwd_w; in.rev_w = si.r.rev_w; in.swr_x100 = si.r.swr_x100;
        const unsigned reads = T.reads;
        const uint32_t set = o.relays;
        tun_tick(&T, &in, &o);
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
    if (talk) printf("  ends %d in %.2f s, %u sets: true SWR %.2f, said %u, bypass %.2f, cost %.1f of %u, load %.2f %.2f (true %.2f %.2f), stage %u\n", T.result, r.secs, r.sets, r.end, T.best_swr, r.byp,
                     (double)T.fit.load[0].cost, T.fit.n, (double)T.fit.load[0].u, (double)T.fit.load[0].v, creal(g), cimag(g), T.stage);
    return r;
}

static const struct { const char *name; double hz; } bands[] = { { "160", 1.9e6 }, { "80", 3.6e6 }, { "60", 5.35e6 }, { "40", 7.1e6 }, { "30", 10.12e6 }, { "20", 14.2e6 },
                                                             { "17", 18.1e6 }, { "15", 21.2e6 }, { "12", 24.94e6 }, { "10", 28.5e6 } };
static const double swrs[] = { 1.5, 2, 3, 5, 7, 10 };
enum { ANG = 12 };

static void table(void)
{
    static const char *names[] = { "stock", "long", "fit" };
    static const struct { const char *name; double l, c; unsigned open; } radios[] = { { "none open", 0, 0, 0 }, { "one open", 0, 0, 1 }, { "two open", 0, 0, 2 }, { "all parts 20 % over", 0.2, 0.15, 0 } };
    for (size_t q = 0; q < N(radios); q++) for (size_t b = 0; b < N(bands); b++) {
        unsigned n = 0, can15 = 0, can2 = 0, u15[3] = { 0 }, u2[3] = { 0 }, sets[3] = { 0 }, trips[3] = { 0 }, near[3] = { 0 }, fell = 0, mx = 0;
        double secs[3] = { 0 }, slow = 0;
        for (size_t s = 0; s < N(swrs); s++) for (int a = 0; a < ANG; a++) {
            seed = (uint32_t)(7919u * (q * 1000 + b * 100 + s * 12 + (unsigned)a) + 5u);
            uint8_t open = 0;
            for (unsigned i = 0; i < radios[q].open; i++) open |= (uint8_t)(1u << (unsigned)(rnd() * 8));
            radio(0.15, radios[q].l, radios[q].c, open);
            const double complex g = (swrs[s] - 1) / (swrs[s] + 1) * cexp(I * 6.283185307 * (a + rnd()) / ANG);
            const double best = brute(bands[b].hz, g);
            const uint32_t from = seed;
            n++; can15 += best <= 1.5; can2 += best <= 2;
            for (uint8_t k = getenv("ALL") ? 0 : 2; k < 3; k++) {
                tun_cfg_t c;
                tun_cfg_default(&c);
                c.search = k;
                seed = from;
                const run_t r = tune(bands[b].hz, g, &c, 0);
                u15[k] += r.end <= 1.5; u2[k] += r.end <= 2; sets[k] += r.sets; secs[k] += r.secs; trips[k] += r.trip; near[k] += r.end <= best * 1.25 + 0.05;
                if (k == 2 && getenv("BAD") && ((r.end > 2 && best <= 1.8) || r.trip)) printf("BAD %zu %zu %zu %d end %.2f best %.2f sets %u trip %d stage %u\n", q, b, s, a, r.end, best, r.sets, r.trip, T.stage);
                if (k == 2) { fell += T.stage != 5 && T.fit.n > 1; if (r.secs > slow) slow = r.secs; if (r.sets > mx) mx = r.sets; }
            }
        }
        if (b == 0) printf("%s (of %u loads a band: under 1.5, under 2, sets, seconds)\n%4s %9s", radios[q].name, n, "m", "can");
        if (b == 0) for (int k = 0; k < 3; k++) printf(" | %-22s", names[k]);
        if (b == 0) printf("\n");
        printf("%4s %4u %4u", bands[b].name, can15, can2);
        for (int k = 0; k < 3; k++) printf(" | %3u %3u %5.1f %5.1f t%u n%u", u15[k], u2[k], (double)sets[k] / n, secs[k] / n, trips[k], near[k]);
        printf(" long after %u, most %u sets %.1f s\n", fell, mx, slow);
    }
}

int main(int argc, char **argv)
{
    L = tun_layout(TUN_PMR171, 2);
    if (argc > 1 && !strcmp(argv[1], "table")) { table(); return 0; }
    if (argc > 4) {
        tun_cfg_t c;
        tun_cfg_default(&c);
        c.search = (uint8_t)atoi(argv[5]);
        const size_t q = (size_t)atoi(argv[1]), b = (size_t)atoi(argv[2]), s = (size_t)atoi(argv[3]); const int a = atoi(argv[4]);
        seed = (uint32_t)(7919u * (q * 1000 + b * 100 + s * 12 + (unsigned)a) + 5u);
        uint8_t open = 0;
        for (unsigned i = 0; i < (q == 1 ? 1u : q == 2 ? 2u : 0u); i++) open |= (uint8_t)(1u << (unsigned)(rnd() * 8));
        radio(0.15, q == 3 ? 0.2 : 0, q == 3 ? 0.15 : 0, open);
        const double complex g = (swrs[s] - 1) / (swrs[s] + 1) * cexp(I * 6.283185307 * (a + rnd()) / ANG);
        printf("best there is %.2f, open %02x\n", brute(bands[b].hz, g), open);
        talk = 1;
        (void)tune(bands[b].hz, g, &c, 0);
        return 0;
    }
    printf("test_tunefit: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
