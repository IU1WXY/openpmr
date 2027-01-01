/* SPDX-License-Identifier: GPL-3.0-or-later
 * vu-modes: 2 m sideband and CW by the IF path: a made-up radio and antenna around the drive rule, the meter, the reads a dot gives
 * (meters_cw_read) and the protection (docs/reports/vu-modes.md).  Reads come 10 ms apart, five to a result, as in the radio.
 * NOT here: the glue's own lines, which test_meters_glue and test_txc_glue build */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "meters.h"
#include "txcarrier.h"
#include "txprotect.h"
#include "vu_bench.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define HZ 146520000u

static float count_of(const meters_vu_t *v, float w)
{
    float lo = METERS_VU_REST, hi = 4000.0f;
    for (int i = 0; i < 40; i++) { const float c = 0.5f * (lo + hi); if (meters_vu_fwd_w(v, c) < w) lo = c; else hi = c; }
    return lo;
}

typedef struct { uint32_t ms; txpr_reason_t why; float most, start, last; unsigned dark; } end_t;     /* why TXPR_OK: went on; dark: the longest time with no result told, ms; last: what a full key gives at the end, W */
static float aim_w = TXC_VU_TOP_W;     /* the step's watts at 12.0 V */
/* a key-up of 10 s: on and off in ms (off 0: a held key; on 0: speech), the radio db hotter, the antenna, forward high for 250 ms after each start */
static end_t run(uint32_t on, uint32_t off, float db, float swr, float high, uint8_t trip)
{
    const meters_vu_t *v = meters_vu_if(METERS_PMR171, 2u, HZ);
    const txc_vu_t *b = txc_vu_row(6u, 2u, HZ, 0);
    const float g = powf(10.0f, db / 10.0f), rho = (swr - 1.0f) / (swr + 1.0f), aim = txc_vuf_aim_w(b, aim_w, 1);
    txc_vuf_was_t was = { 0 };
    txc_vuf_t l;
    txc_vuf_start(&l, b, HZ, txc_vuf_first(b, &was, HZ, 0u, aim, 1), aim, 1);
    meters_t m;
    meters_init(&m, METERS_PMR171, 2u);
    m.vu = true; m.vu_row = v;
    meters_key(&m, true);
    m.vu_rest.ok = true; m.vu_rest.band = v->lo_hz; m.vu_rest.at[0] = m.vu_rest.at[1] = METERS_VU_REST;
    meters_cw_t cw = { 0 };
    txpr_t p;
    txpr_init(&p, 6u, 2u);
    txpr_in_t in = { .temp_known = 1, .temp_c = 30, .bat_known = 1, .bat_10mv = 1250u, .freq_hz = HZ, .swr_threshold = trip, .tot_s = 60u, .watt_w = txc_vu_on_stop_w(b, HZ),
                     .temp_limit_c = 70u, .throttle_c = TXPR_THROTTLE_OFF, .dt_ms = 10u, .vu_row = 1, .vu_full_w = txc_vu_on_stop_w(b, HZ), .fwd_w = 0.01f, .shown_w = 0.01f, .swr = 1.0f };
    txpr_out_t o;
    txpr_tick(&p, &in, &o);
    end_t e = { 0u, TXPR_OK, 0.0f, l.f, 0.0f, 0u };
    uint32_t rnd = 1u, told = 0u;
    bool gap = true, sig = false;
    uint32_t since = 0u;
    for (uint32_t t = 1u; t <= 10000u; t++) {
        const bool now = on == 0u || off == 0u || t % (on + off) < on;
        if (now && !sig) since = t;
        sig = now;
        gap = gap || !now;
        if (t % 10u != 0u) continue;
        rnd = rnd * 1103515245u + 12345u;
        const float env = on != 0u ? 1.0f : (float)((rnd >> 16) & 0xFFu) / 255.0f, w = sig ? txc_vuc_w(b, l.f) * g * env * env : 0.0f;
        const bool young = on != 0u && t - since < 310u, early = t < 250u;
        e.most = w > e.most ? w : e.most;
        const uint16_t fc = (uint16_t)(count_of(v, w * (high > 1.0f && t - since < 250u ? high : 1.0f)) + 0.5f), rc = (uint16_t)(METERS_VU_REST + v->rev_counts_w * w * rho * rho + 0.5f);
        in.keyed = 1; in.clock++; in.swr_new = 0; in.watt_early = 0;
        const int take = on != 0u ? meters_cw_read(&cw, v, fc, gap, sig) : METERS_CW_TAKE;
        gap = false;
        m.vu_early = early; m.vu_young = young;
        if (take == METERS_CW_NOTHING) {
            in.swr_new = 1; in.watt_early = 1; in.swr = 1.0f; in.fwd_w = in.shown_w = in.swr_fwd_w = 0.0f;
        } else if (take == METERS_CW_TAKE && meters_feed_pwr_trip(&m, fc, rc, 0u, 100u, 100u, 100u)) {
            in.swr_new = 1; in.watt_early = early; in.swr = m.trip_swr; in.fwd_w = m.trip_fwd_w; in.shown_w = m.pwr.fwd_x1_w * meters_vu_young_x(&m); in.swr_fwd_w = m.trip_fwd_x1_w;
            if (!early) (void)txc_vuf_next(&l, aim_w, m.loop_fwd_w, m.loop_fit_w, young);
        }
        CHECK(l.f <= e.start, "the drive climbed: %f", (double)l.f);
        told = in.swr_new ? 0u : told + 10u;
        e.dark = told > e.dark ? told : e.dark;
        in.vu_low = l.low, in.vu_over_w = l.over_w;
        txpr_tick(&p, &in, &o);
        if (o.unkey) { e.ms = t; e.why = p.latch; break; }
    }
    CHECK(e.why != TXPR_OK || (!(l.f < e.start) && !(l.f > e.start)), "vu-steps: what is read moved the step");
    e.last = txc_vuc_w(b, l.f) * g;
    return e;
}

int main(void)
{
    static const struct { uint32_t on, off; const char *nm; } key[] = { { 60u, 60u, "dots, 20 wpm" }, { 180u, 60u, "dashes, 20 wpm" }, { 25u, 25u, "dots, 48 wpm" },
        { 12u, 12u, "dots, 100 wpm" }, { 5000u, 0u, "key held" }, { 0u, 0u, "voice" } };
    static const float hot[] = { -6.0f, -3.0f, 0.0f, 3.0f, 6.0f, 9.0f }, ant[] = { 1.1f, 2.0f, 3.2f, 10.0f };
    for (unsigned k = 0; k < sizeof key / sizeof key[0]; k++)
        for (unsigned h = 0; h < 2u; h++)
            for (unsigned r = 0; r < 6u; r++) {
                printf("%-15s %s %+3.0f dB:", key[k].nm, h ? "x1.5" : "true", (double)hot[r]);
                for (unsigned a = 0; a < 4u; a++) {
                    const end_t e = run(key[k].on, key[k].off, hot[r], ant[a], h ? 1.5f : 1.0f, 3u);
                    printf("  SWR %4.1f %4.1f to %4.1f W %5u ms (%d)", (double)ant[a], (double)e.most, (double)e.last, (unsigned)e.ms, (int)e.why);
                    const int cw = key[k].on != 0u;
                    CHECK(e.why != TXPR_NO_SWR && e.dark < TXPR_SWR_STALL_MS, "the watchdog: %u ms with no result", e.dark);
                    if (hot[r] <= (h && !cw ? 3.0f : 6.0f) && ant[a] < 2.1f) CHECK(e.why == TXPR_OK, "a good antenna ends it: %d", (int)e.why);
                    if (cw && hot[r] >= -3.0f && ant[a] > 9.0f) CHECK(e.why != TXPR_OK && e.ms <= (key[k].on == 12u ? 6000u : 1500u), "SWR 10 goes on");
                    if (cw && key[k].on != 12u && hot[r] >= -3.0f && ant[a] > 3.1f) CHECK(e.why != TXPR_OK && e.ms <= 3300u, "SWR 3.2 goes on");
                    /* vu-steps: the top step on a radio up to 3 dB hotter goes on as it is, whatever is read; 6 dB, 20 W, too, in
                     * dots as well, where forward reads half as much again; one 9 dB hotter gives over it and a carrier of it is ended */
                    if (cw && e.why == TXPR_OK && ant[a] < 2.1f) CHECK(e.last <= 25.0f, "%.1f W stay", (double)e.last);
                    if (cw && hot[r] >= 9.0f) CHECK(e.why != TXPR_OK && e.ms <= (key[k].on == 12u ? 6000u : 3000u), "9 dB hotter goes on");
                }
                printf("\n");
            }
    /* vu-full: the top step, 11 W at 12.0 V, on a full pack: 21.6 W, under the 25 W stop, in dots, dashes and a held key; a bad antenna still ends it */
    aim_w = TXC_VUF_2M_W;
    for (unsigned k = 0; k < 5u; k++)
        for (unsigned h = 0; h < 2u; h++) {
            const float pack = 10.0f * log10f(VU2M_PACK_X), high = h ? 1.5f : 1.0f;
            const end_t e = run(key[k].on, key[k].off, pack, 1.1f, high, 3u), bad = run(key[k].on, key[k].off, pack, 10.0f, high, 3u), over = run(key[k].on, key[k].off, pack + 3.0f, 1.1f, high, 3u);
            CHECK(e.why == TXPR_OK && e.last > 20.0f, "%s, full power on a full pack: ended by %d at %u ms, %.1f W", key[k].nm, (int)e.why, (unsigned)e.ms, (double)e.last);
            CHECK(bad.why != TXPR_OK && bad.ms <= 6000u, "%s, full power, SWR 10 goes on", key[k].nm);
            CHECK(over.why == TXPR_WATT_HIGH, "%s: 43 W goes on, %d", key[k].nm, (int)over.why);
        }
    aim_w = TXC_VU_TOP_W;
    /* vu-17: a radio 9 dB hotter is ended for too much power, never told it has too little */
    CHECK(run(180u, 60u, 9.0f, 1.1f, 1.0f, 3u).why == TXPR_WATT_HIGH && run(60u, 60u, 9.0f, 1.1f, 1.5f, 3u).why == TXPR_WATT_HIGH, "hot, the reason: %d, %d",
          (int)run(180u, 60u, 9.0f, 1.1f, 1.0f, 3u).why, (int)run(60u, 60u, 9.0f, 1.1f, 1.5f, 3u).why);
    CHECK(run(60u, 60u, 0.0f, 2.2f, 1.5f, 2u).why == TXPR_VSWR_HIGH, "trip at 2: SWR 2.2 goes on in dots");
    /* a carrier out while the keyer says none is judged all the same; one stray read at an edge is not */
    const meters_vu_t *v = meters_vu_if(METERS_PMR171, 2u, HZ);
    meters_cw_t c = { 0 };
    const float two = count_of(v, 2.0f);
    CHECK(meters_cw_read(&c, v, two, true, false) == METERS_CW_SKIP && meters_cw_read(&c, v, two, true, false) == METERS_CW_TAKE, "a carrier in the gap");
    CHECK(meters_cw_read(&c, v, 60.0f, true, false) == METERS_CW_SKIP && meters_cw_read(&c, v, two, true, true) == METERS_CW_SKIP
          && meters_cw_read(&c, v, two, false, true) == METERS_CW_TAKE, "the edges left out");
    /* five left out since the last result told, whatever was taken between; and dots that never hold a whole read are read in part from the 20th on */
    c = (meters_cw_t){ 0 };
    int left = 0;
    for (int i = 0; i < 4; i++) left += meters_cw_read(&c, v, 60.0f, true, false) == METERS_CW_SKIP;
    CHECK(left == 4 && meters_cw_read(&c, v, two, false, true) == METERS_CW_TAKE && meters_cw_read(&c, v, 60.0f, true, false) == METERS_CW_NOTHING, "the reads left out: %d", left);
    c = (meters_cw_t){ 0 };
    unsigned at = 0u;
    while (at < 100u && meters_cw_read(&c, v, 60.0f, true, true) != METERS_CW_TAKE) at++;
    CHECK(at == METERS_CW_PART - 1u && meters_cw_read(&c, v, 60.0f, true, true) == METERS_CW_TAKE && meters_cw_read(&c, v, 60.0f, true, false) != METERS_CW_TAKE, "short dots: read %u", at);
    CHECK(fabsf(meters_vu_young_swr(3.0f, 25.0f) - 4.16f) < 0.02f && meters_vu_young_swr(1.0f, 25.0f) <= 1.0f && meters_vu_young_swr(25.0f, 25.0f) >= 25.0f, "SWR with x1.5 taken off forward");
    printf("vu modes: %d failed\n", fails);
    return fails != 0;
}
