/* SPDX-License-Identifier: GPL-3.0-or-later
 * vu-open: transmit on 2 m and 70 cm with the one switch (PMR171_VU_OPEN) at each sum of its steps, on MADE-UP bench numbers (vu_made.inc), or on
 * the file's own once they are read (vu_waits.sh), and a made-up radio: what is refused and by which reason, then key-ups through the drive rule, the meter's row and the protection together: the
 * watts, the SWR trip, the watt protection, the 6 W stop and the TX timer.  It proves the code, never the radio.
 * An argument prints each key-up. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "bk4819.h"
#include "meters.h"
#include "txcarrier.h"
#include "txpolicy.h"
#include "txprotect.h"
#include "txrefuse.h"
#include "txswitch.h"
#include "vu_bench.h"

static int fails, say;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

enum { S_FM, S_USB, S_LSB, S_WIDE, S_FMPC, S_USBPC, S_CW, S_AM, S_DIGI, S_N };     /* the three that open first; PC: from the computer */
static const char *const sound[S_N] = { "narrow FM", "USB", "LSB", "wide FM", "computer's FM", "computer's USB", "CW", "AM", "data" };
#define HAS(bit) ((PMR171_VU_OPEN & (bit)) != 0)      /* the words are the image's */
#define ON(bit) (HAS(bit) && vu_try_on == 1u)         /* vu-try: and what keys is the user's switch's too: off, nothing at any sum */

/* what the steps say may key, said here a second time: nothing else, whatever the sum */
static int may(uint32_t hz, unsigned s)
{
    if (hz >= 144000000u && hz <= 148000000u) return s == S_FM ? ON(8) : (s == S_USB || s == S_LSB || s == S_CW) && ON(2);
    if (hz >= 430000000u && hz <= 450000000u) return s == S_FM ? hz >= VU70_HZ_CHIP && ON(1) : (s == S_USB || s == S_LSB || s == S_CW) && ON(4);
    return 0;
}

/* the reason a key-up there ends in, by the cores the glue asks and in its order; 0: it keys */
static unsigned no(uint32_t hz, unsigned s)
{
    const txsw_row_t *r = txsw_row(TXSW_PMR171, 2u);
    static const uint8_t pm[S_N] = { TXP_MODE_FM, TXP_MODE_USB, TXP_MODE_LSB, TXP_MODE_FM, TXP_MODE_FM, TXP_MODE_USB, TXP_MODE_CW, TXP_MODE_AM, TXP_MODE_DIGI };
    static const uint8_t cm[S_N] = { TXC_FM, TXC_SSB, TXC_SSB, TXC_FM, TXC_FM, TXC_SSB, TXC_CW, TXC_AM, TXC_DIGI };
    const uint8_t mode = pm[s];
    const int narrow = s == S_FM;
    const txc_vu_t *b = txc_vu_row(6u, 2u, hz, narrow);
    if (txsw_vu_mode_refused(r, hz, mode)) return 70u;
    if (txr_spur(hz)) return 76u;
    if (txsw_vu_unknown(r, hz)) return 57u;
    if (!txc_vu_ready(b)) return 57u;
    const txc_in_t in = { .mode = cm[s], .fm_5k = s == S_WIDE, .dsp_sound = s == S_FMPC || s == S_USBPC, .dial_hz = hz, .fm_hi_hz = 30000000u,
                          .vu_path = b->path, .tx_if_hz = 45000000u, .xtal_hz = 26000000u, .pa36_fm_hi = 0xFFB8, .bw43_fm_hi = TXC_FM_BW43 };
    const txc_refuse_t c = txc_refused(&in);
    if (c == TXC_NK_VU || c == TXC_NK_VU_MIC || c == TXC_NK_VU_NARROW) return c == TXC_NK_VU ? 70u : c == TXC_NK_VU_MIC ? 80u : 81u;
    if (!meters_vu_known(b->path == TXC_VU_IF ? meters_vu_if(METERS_PMR171, 2u, hz) : meters_vu_band(METERS_PMR171, 2u, hz))) return 59u;
    return 0u;
}

static void t_refusals(void)
{
    static const uint32_t hz[] = { 144010000u, 146520000u, 147990000u, 430010000u, 432900000u, 433000000u, 446000000u, 449990000u };
    unsigned open = 0;
    for (uint32_t h = 100000000u; h <= 530000000u; h += 5000u)
        for (unsigned s = 0; s < S_N; s++) {
            const int keys = no(h, s) == 0u;
            open += (unsigned)keys;
            if (keys != may(h, s)) { CHECK(0, "%u Hz, %s: %u", (unsigned)h, sound[s], no(h, s)); return; }
        }
    CHECK((open != 0u) == ON(15), "%u places open", open);
    for (unsigned i = 0; i < sizeof hz / sizeof hz[0]; i++)
        for (unsigned s = 0; s < S_N; s++) {
            const int two = hz[i] < 300000000u, fm = s == S_FM || s == S_WIDE || s == S_FMPC, high = hz[i] >= VU70_HZ_CHIP;
            const unsigned is = no(hz[i], s);
            CHECK((is == 0u) == may(hz[i], s), "%u Hz, %s: %u", (unsigned)hz[i], sound[s], is);
            if (is == 0u) continue;
            /* and the words are true.  A mode the band is shut in: 70.  FM on 2 m, or on 70 cm by the IF path: 70 too, or, where narrow FM keys, what
             * stands in the way (80, 81), the sound over all of 70 cm; 57 where the band has nothing ready for it.  Sideband from the computer: 80 where the microphone's keys */
            const unsigned says = !fm ? (s == S_USBPC && ON(two ? 2 : 4) ? 80u : 70u)
                : two ? (ON(8) ? (s == S_WIDE ? 81u : 80u) : ON(2) ? 70u : 76u)
                : s == S_FM ? (ON(4) && !high ? 70u : 57u)
                : ON(1) && high ? (s == S_WIDE ? 81u : 80u) : ON(4) ? (s == S_FMPC ? 80u : 70u) : 57u;
            CHECK(is == says, "%u Hz, %s: says %u, not %u", (unsigned)hz[i], sound[s], is, says);
        }
    /* each path has its own numbers, as the file has them */
    const txc_vu_t *chip = txc_vu_row(6u, 2u, 446000000u, 1);
    CHECK(chip->least_w == VU70_CHIP_LEAST_W && meters_vu_band(METERS_PMR171, 2u, 446000000u)->rev_counts_w == VU70_CHIP_REV_LINE
          && meters_vu_band(METERS_PMR171, 2u, 146520000u)->rev_counts_w == VU2M_CHIP_REV_LINE, "the BK4819's own on 70 cm and 2 m");
    CHECK(meters_vu_if(METERS_PMR171, 2u, 446000000u)->rev_counts_w == VU70_REV_LINE && meters_vu_if(METERS_PMR171, 2u, 146520000u)->rev_counts_w == VU2M_REV_LINE
          && meters_vu_if(METERS_PMR171, 2u, 446000000u)->settle_ms == VU70_SETTLE, "the IF path's meters");
    static const uint32_t ends[] = { 144000000u, 148000000u, 430000000u, 450000000u };
    for (unsigned i = 0; i < 4u; i++)
        CHECK(meters_vu_if(METERS_PMR171, 2u, ends[i])->settle_ms == txc_vuf_settle_ms(ends[i]) && txc_vuf_settle_ms(ends[i]) == (i < 2u ? VU2M_SETTLE : VU70_SETTLE),
              "%u Hz: the drive rule waits %u ms, the meter %u", (unsigned)ends[i], (unsigned)txc_vuf_settle_ms(ends[i]), meters_vu_if(METERS_PMR171, 2u, ends[i])->settle_ms);
    CHECK(txc_vu_row(6u, 2u, 146520000u, 0)->least_w == (ON(8) && !ON(2) ? VU2M_CHIP_LEAST_W : VU2M_LEAST_W) && (!ON(4) || txc_vu_row(6u, 2u, 446000000u, 0)->least_w == VU70_LEAST_W), "the IF path's least");
    const txsw_row_t *r = txsw_row(TXSW_PMR171, 2u);
    CHECK(txsw_vu_mode_refused(r, 143990000u, TXP_MODE_USB) && txsw_vu_mode_refused(r, 451000000u, TXP_MODE_CW), "beside the bands: 70 at every step");
    CHECK(no(143990000u, S_FM) == 57u && no(429990000u, S_FM) == 57u && no(451000000u, S_FM) == 57u, "FM beside the bands: 57");
    CHECK(txsw_vu_sweep_refused(r, 144000000u, 148000000u) && txsw_vu_sweep_refused(r, 430000000u, 450000000u), "the SWR sweep: shut at every step");
    CHECK(!strcmp(txr_text(TXR_VU_MODE), HAS(6) ? "TX off: mode not on this band" : "TX off: FM only on this band")
          && !strcmp(txr_text(TXR_VU_MIC), HAS(9) && PMR171_VU_CHIP_TONES && vu_try_on == 1u ? "TX off: mic or packet only here" : HAS(14) ? "TX off: needs mic audio here" : "TX off: 70 cm needs mic audio")
          && !strcmp(txr_text(TXR_SPUR), "TX off: stray signals, 10/6/2 m"), "70 says %s, 80 %s", txr_text(TXR_VU_MODE), txr_text(TXR_VU_MIC));
    for (int k = TXR_NONE + 1; k < TXR_COUNT; k++) CHECK(strlen(txr_text((txr_reason_t)k)) <= TXR_TEXT_MAX, "too long for its line: %s", txr_text((txr_reason_t)k));
    CHECK(txr_spur(28500000u) && txr_spur(50100000u) && !txr_spur_shut(28500000u) && txr_spur(146520000u) == !ON(10), "10 m and 6 m as before");
}

/* each lock by itself, whatever the others say: a key-up has to pass them all, so one gone would not show above */
static void t_locks(void)
{
    const txsw_row_t *r = txsw_row(TXSW_PMR171, 2u);
    CHECK(txc_vu_ready(txc_vu_row(6u, 2u, 146520000u, 0)) == ON(10) && txc_vu_ready(txc_vu_row(6u, 2u, 146520000u, 1)) == ON(10), "2 m's rows");
    CHECK((txc_vu_row(6u, 2u, 146520000u, 1)->path == TXC_VU_CHIP) == ON(8), "2 m's narrow FM: the BK4819's own row alone, and only once it is on");
    for (uint32_t h = 143995000u; h <= 451000000u; h += 5000u)
        if (txc_vu_try_off(6u, 2u, h, 1) != (vu_try_on != 1u && ((HAS(8) && h >= 144000000u && h <= 148000000u) || (HAS(1) && h >= VU70_HZ_CHIP && h <= 450000000u)))) { CHECK(0, "%u Hz: the switch is the reason: %d", (unsigned)h, txc_vu_try_off(6u, 2u, h, 1)); break; }
    for (uint32_t h = 143995000u; h <= 451000000u; h += 5000u)     /* vu-modes: and by the IF path, 2 m and 70 cm each by its own step */
        if (txc_vu_try_off(6u, 2u, h, 0) != (vu_try_on != 1u && ((HAS(2) && h >= 144000000u && h <= 148000000u) || (HAS(4) && h >= 430000000u && h <= 450000000u)))) { CHECK(0, "%u Hz: the switch, by the IF path", (unsigned)h); break; }
    for (uint8_t md = 0; md < TXP_MODE_COUNT; md++) {
        const int sb = md == TXP_MODE_LSB || md == TXP_MODE_USB || md == TXP_MODE_CW;
        CHECK(txsw_vu_try_mode(r, 146520000u, md) == (HAS(2) && sb) && txsw_vu_try_mode(r, 446000000u, md) == (HAS(4) && sb)
              && !txsw_vu_try_mode(r, 143990000u, md) && !txsw_vu_try_mode(NULL, 146520000u, md), "mode %u, whatever the switch", md);
        CHECK(txsw_vu_mode_refused(r, 146520000u, md) == !(md == TXP_MODE_FM || (ON(2) && sb))
              && txsw_vu_mode_refused(r, 446000000u, md) == !(md == TXP_MODE_FM || (ON(4) && sb)), "mode %u: CW with sideband, each band by its own step", md);
    }
    CHECK(!txc_vu_try_off(6u, 3u, 146520000u, 1) && !txc_vu_try_off(5u, 2u, 446000000u, 1) && !txc_vu_try_off(6u, 3u, 146520000u, 0), "another board: never the switch");
    /* 2 m keys at one word, whatever level is asked; 70 cm by its level; and the driver takes no other word but the stock's */
    for (int l = 0; ON(8) && l <= 7; l++)
        CHECK(txc_vu_pa36(txc_vu_row(6u, 2u, 146520000u, 1), l, 100u, 2u, 1) == (int32_t)VU2M_CHIP_PA36 && txc_vu_pa36(txc_vu_row(6u, 2u, 446000000u, 1), l, 100u, 2u, 1) == txc_fm_pa36(l, 100u, 2u, 1), "level %d", l);
    for (uint32_t w = 0; w <= 0xFFFFu; w++)
        if (bk4819_tx_value_is_stock(0x36, (uint16_t)w) != ((w & 0xFFF8u) == 0xFFB8u || (w & 0xFFF8u) == 0xFF90u || w == VU2M_CHIP_PA36 || w == VU2M_CHIP_LOW || w == VU2M_CHIP_MID)) { CHECK(0, "the driver and 0x36 %x", (unsigned)w); break; }
    CHECK(txc_vu_ready(txc_vu_row(6u, 2u, 446000000u, 1)) == ON(1) && txc_vu_ready(txc_vu_row(6u, 2u, VU70_HZ_CHIP, 1)) == ON(1), "the BK4819's own row on 70 cm");
    const int low_chip = 430010000u >= VU70_HZ_CHIP;      /* from the edge up the rest finds narrow FM's row, as at 446 MHz, and its path refuses it */
    CHECK(txc_vu_ready(txc_vu_row(6u, 2u, 430010000u, 0)) == (low_chip ? ON(5) : ON(4)) && txc_vu_ready(txc_vu_row(6u, 2u, 430010000u, 1)) == (low_chip ? ON(1) : ON(4)), "70 cm's IF rows");
    CHECK((txc_vu_row(6u, 2u, 446000000u, 0)->path == TXC_VU_IF) == ON(4), "and at 446 MHz");
    CHECK(txsw_vu_unknown(r, 146520000u) == !ON(10) && txsw_vu_unknown(r, 446000000u) == !ON(5), "the confirm switch, a bit a band");
    /* each band's values known by its own bits alone: at one shut nothing is ready to switch */
    for (uint32_t h = 144000000u; h <= 450000000u; h += h == 148000000u ? 282000000u : 1000000u)
        CHECK(((txsw_missing(r, h) & (1u << TXSW_K_DAC_VU)) == 0u) == (h < 300000000u ? ON(10) : ON(5)), "%u Hz: values missing %x", (unsigned)h, (unsigned)txsw_missing(r, h));
    CHECK(txr_spur_shut(146520000u) == !ON(10) && txr_spur_shut(144000000u) == !ON(10) && txr_spur_shut(148000000u) == !ON(10) && !txr_spur_shut(446000000u), "2 m's stray signals");
    for (uint8_t m = 0; m < TXP_MODE_COUNT; m++) {
        const int sb = m == TXP_MODE_USB || m == TXP_MODE_LSB || m == TXP_MODE_CW, fm = m == TXP_MODE_FM;
        CHECK(txsw_vu_mode_refused(r, 146520000u, m) == !(fm || (sb && ON(2))) && txsw_vu_mode_refused(r, 446000000u, m) == !(fm || (sb && ON(4))), "the mode table, mode %u", m);
    }
    /* the carrier's own, on a path that is open: FM by the IF in no step, and no sound but the microphone's in sideband */
    static const uint32_t at[] = { 146520000u, 430010000u, 446000000u };
    for (unsigned i = 0; i < 3u; i++)
        for (unsigned k = 0; k < 4u; k++) {
            txc_in_t in = { .mode = TXC_FM, .fm_5k = k & 1u, .dsp_sound = (uint8_t)(k >> 1), .dial_hz = at[i], .fm_hi_hz = 30000000u, .vu_path = TXC_VU_IF, .tx_if_hz = 45000000u, .xtal_hz = 26000000u };
            const txc_refuse_t f = txc_refused(&in);
            in.mode = TXC_SSB;
            const txc_refuse_t s = txc_refused(&in);
            CHECK((f == TXC_NK_VU || f == TXC_NK_VU_MIC || f == TXC_NK_VU_NARROW) && (f == TXC_NK_VU_MIC) == ((k >> 1) && (i > 0u || ON(8))) && (s == TXC_NK_VU_MIC) == (k >> 1), "%u Hz by the IF path, case %u: FM %d, sideband %d", (unsigned)at[i], k, (int)f, (int)s);
        }
    CHECK(!strcmp(txp_reason(TXP_REFUSED_VU_MODE), HAS(6) ? "V/UHF: mode shut" : "V/UHF: FM only"), "the policy's short text: %s", txp_reason(TXP_REFUSED_VU_MODE));
}

#if PMR171_VU_OPEN >= 1
typedef struct { float most, end, swr; unsigned ms, why; } run_t;

static float count_of(const meters_vu_t *m, float w)
{
    float lo = 60.0f, hi = 2000.0f;
    for (int i = 0; i < 40; i++) { const float c = 0.5f * (lo + hi); if (meters_vu_fwd_w(m, c) < w) lo = c; else hi = c; }
    return w > 0.0f ? lo : 60.0f;
}

/* watts of the BK4819's own FM: straight in log watts between those read (rows 12, 42, 45 and 46), at level 0 and in what each level adds.
 * MADE UP: level 1 under 442 MHz as there, levels 2 and 3 under 446 as there, and every level over the unit's own */
static float along(const uint32_t *at, const float *w, unsigned n, uint32_t hz)
{
    unsigned i = 1;
    if (hz <= at[0]) return w[0];
    while (i < n - 1u && hz > at[i]) i++;
    return hz >= at[i] ? w[i] : w[i - 1u] * powf(w[i] / w[i - 1u], (float)(hz - at[i - 1u]) / (float)(at[i] - at[i - 1u]));
}
/* vu-try: 2 m has one level, read at 146.520 alone.  MADE UP: its two ends as by the IF path */
static float chip_w(uint32_t hz, unsigned level)
{
    if (hz < 300000000u) {
        static const uint32_t e[3] = { 144010000u, 146520000u, 147990000u };
        static const float g[3] = { VU2M_LO_G, 1.0f, VU2M_HI_G };
        return VU2M_CHIP_W * along(e, g, 3u, hz);
    }
    static const uint32_t at[7] = { 430010000u, 432010000u, 433000000u, 435000000u, 440000000u, 446000000u, 449990000u }, up[3] = { 442000000u, 446000000u, 449990000u };
    static const float low[7] = { 5.45f, 5.27f, 5.12f, 4.763f, 3.50f, 2.13f, 1.45f };
    static const float add[8][3] = { { 1.0f, 1.0f, 1.0f }, { 1.58f, 1.81f, 2.014f }, { 2.68f, 2.68f, 3.462f }, { 3.24f, 3.24f, 4.503f },
                                     { 3.7f, 3.7f, 5.1f }, { 4.0f, 4.0f, 5.5f }, { 4.2f, 4.2f, 5.8f }, { 4.3f, 4.3f, 5.9f } };
    const float w = along(at, low, 7u, hz) * along(up, add[level], 3u, hz);
    /* levels 1 to 3 are never over the unit's own, at which the stock gave 6.5 to 6.9 W at 430.1, 446.0 and 449.9, 12.0 V (docs/reports/vu-rows-29dec.md) */
    return level >= 1u && level <= 3u && w > 6.9f ? 6.9f : w;
}

/* the reflected detector's own counts a watt: 0 as the number in the file has it, else this many times forward's, whatever the number says */
static float rev_true;

/* vu-try: how high forward reads for its first settle time, held so to its end (the worst for a good radio), 1 not at all: row 30, 2 m, x1.98.
 * Whether 70 cm does by the BK4819's own FM isn't known: it is tried there too, where the meter's row gives no settle time */
static float peak = 1.0f;
static unsigned spike_ms;   /* one reading of 14 W at this time; 0: none */
/* vu-full: key_up at full power; the watts at 0xFF90 on 2 m; down to On at down_ms, 0 never.  Forward falls to On's watts over its settle time, held
 * as before to the end of it, the worst; keep: the full stop kept meanwhile, as the glue does (0: a broken copy) */
static int at_full, keep = 1;
static unsigned down_ms;
static float volts = 1.0f;  /* the supply's part, on the watts */
static float ask_w;         /* vu-full: a tune at a power step over 5 W asks for this; 0: what step says */

/* one steady key-up of at most ms: a tick each 10 ms, a meter result each 50.  unit: the watts of this radio over the bench's */
static run_t key_up(uint32_t hz, unsigned s, uint8_t step, float unit, float swr, uint8_t threshold, uint8_t limit_w, uint8_t tot_s, unsigned ms)
{
    const txc_vu_t *b = txc_vu_row(6u, 2u, hz, s == S_FM);
    const int chip = b->path == TXC_VU_CHIP;
    const meters_vu_t *m = chip ? meters_vu_band(METERS_PMR171, 2u, hz) : meters_vu_if(METERS_PMR171, 2u, hz);
    const float ask = ask_w > 0.0f ? ask_w : txc_vu_target_w(step), rho = (swr - 1.0f) / (swr + 1.0f);
    txc_vu_loop_t lv;
    txc_vuf_t f = { 0 };
    txc_vuf_was_t was = { 0 };
    txpr_t p;
    txpr_out_t out = { 0 };
    txpr_in_t in = { .temp_known = 1, .temp_c = 30, .bat_known = 1, .bat_10mv = 1200, .freq_hz = hz, .swr_threshold = threshold, .tot_s = tot_s,
                     .temp_limit_c = 70, .dt_ms = 10, .watt_w = limit_w, .vu_row = 1, .swr_fwd_w = 1.0f, .vu_chip = chip != 0 };
    run_t r = { 0 };
    unsigned since = 0;
    txpr_init(&p, TXPR_PMR171, 2u);
    for (unsigned t = 0; t < 10u; t++) { in.clock++; txpr_tick(&p, &in, &out); }
    CHECK(out.keyup == TXPR_OK, "%u Hz: refused by the protection, %d", (unsigned)hz, (int)out.keyup);
    txc_vu_start(&lv, b->pa36 != 0u ? 0 : 7, b->least_w);      /* as the glue: one level has nowhere to climb */
    if (!chip) {
        const float aim = txc_vuf_aim_w(b, ask, 0);
        txc_vuf_start(&f, b, hz, txc_vuf_first(b, &was, hz, 0u, aim, 0), aim, 0);
    }
    const txc_vu_full_t *fp = at_full ? txc_vu_full(b, hz, 99.0f) : NULL;
    const float full_w = fp == NULL ? 0.0f : fp->pa36 != 0u ? fp->w : chip_w(hz, fp->level);
    unsigned fell = 0;
    CHECK(!at_full || fp != NULL, "%u Hz: no full power there", (unsigned)hz);
    in.keyed = in.key_req = 1;
    for (r.ms = 10; r.ms <= ms; r.ms += 10u) {
        if (fp != NULL && down_ms != 0u && r.ms == down_ms) { fp = NULL; fell = r.ms; txc_vu_restart(&lv); }
        const int old = fell != 0u && r.ms - fell < txc_vuf_settle_ms(hz) + 60u;
        in.vu_full_w = fp != NULL ? fp->stop_w : old && keep ? (hz < 300000000u ? 25u : 14u) : txc_vu_on_stop_w(b, hz);     /* as Pmr171TxCarrier_VuStopW */
        const float w = unit * volts * (fp != NULL ? full_w : chip ? chip_w(hz, lv.level) : txc_vuc_w(b, f.f) * txc_vuf_gain(b, hz));
        if (w > r.most) r.most = w;
        r.end = w;
        in.clock++;
        in.swr_new = r.ms % 50u == 0u;
        if (in.swr_new) {
            const int first = r.ms - 50u < VU2M_SETTLE;
            in.watt_early = first && m->settle_ms != 0u && peak > 1.0f;
            const float cf = count_of(m, first ? w * peak : old ? unit * volts * full_w : w), cr = 60.0f + w * rho * rho * (rev_true > 0.0f ? rev_true * (hz < 300000000u ? VU2M_FWD_LINE : VU70_FWD_LINE) : m->rev_counts_w);
            meters_power_t pw = { 0 };
            meters_power_vu(m, 10.0f, cf, cr, &pw);
            const float stop = r.ms == spike_ms ? 40.0f : meters_vu_stop_w(m, cf);
            in.swr = r.swr = pw.swr, in.fwd_w = stop, in.shown_w = meters_vu_fwd_w(m, cf), in.swr_fwd_w = in.shown_w;
            since += 50u;
            if (fp != NULL) txc_vu_full_next(&lv, fp, in.shown_w);
            else if (chip && old) ;
            else if (chip) (void)txc_vu_next(&lv, ask, in.shown_w);
            else {
                const float had = f.f;
                if (txc_vuf_next(&f, ask, in.shown_w, stop, since < txc_vuf_settle_ms(hz)) != had) since = 0;
            }
            in.vu_low = chip ? lv.low : f.low, in.vu_over_w = chip ? 0.0f : f.over_w;
        }
        txpr_tick(&p, &in, &out);
        if (out.unkey) { r.why = (unsigned)out.keyup; break; }
    }
    if (say) printf("%9u %-9s step %2u unit %.2f SWR %.1f/%u limit %2u: most %.2f, end %.2f W, SWR %.2f, %u ms, %u\n",
                    (unsigned)hz, sound[s], step, (double)unit, (double)swr, threshold, limit_w, (double)r.most, (double)r.end, (double)r.swr, r.ms, r.why);
    return r;
}

/* the most a key-up at On goes on with at hz: the 6 W cap, or the row's own stop (the BK4819's own FM) */
static float stop_on(uint32_t hz, int narrow)
{
    const uint8_t w = txc_vu_on_stop_w(txc_vu_row(6u, 2u, hz, narrow), hz);
    return w != 0u ? (float)w : TXC_VU_CAP_W;
}

static void t_keyups(void)
{
    static const uint32_t hz[] = { 144010000u, 146520000u, 147990000u, 430010000u, 432900000u, 433000000u, 435000000u, 438000000u, 440000000u, 442000000u, 443500000u, 445000000u, 446000000u, 448000000u, 449990000u };
    unsigned walked = 0;
    for (unsigned i = 0; i < sizeof hz / sizeof hz[0]; i++)
        for (unsigned s = 0; s <= S_USB; s++) {     /* USB: a steady tone, as a tune or a whistle */
            if (no(hz[i], s) != 0u) continue;
            const txc_vu_t *b = txc_vu_row(6u, 2u, hz[i], s == S_FM);
            const int chip = b->path == TXC_VU_CHIP;
            /* a level under the least is held where the next would pass 5 W (VU70_HOLD): 2.70 W */
            const float least = chip && VU70_HOLD && b->pa36 == 0u ? TXC_VU_TOP_W / TXC_VU_UP : b->least_w, can = b->pa36 != 0u ? chip_w(hz[i], 0u) : chip ? 9.0f : txc_vuc_w(b, txc_vuf_top(b, hz[i])) * txc_vuf_gain(b, hz[i]);
            const float low = chip ? chip_w(hz[i], 0u) : 0.0f;      /* the BK4819's lowest level: nothing goes under it, so near the edge a strong radio is a little over 5 W, never at 6 */
            const float stop = stop_on(hz[i], s == S_FM);
            walked++;
            for (uint8_t step = 1; step <= 25u; step += 12u)
                for (float unit = 0.9f; unit < 1.15f; unit += 0.1f) {
                    run_t r = key_up(hz[i], s, step, unit, 1.1f, 2u, 20u, 60u, 8000u);
                    if (unit * can < least) {   /* the last factor read doesn't give the least there: ended for it, 79 */
                        CHECK(r.why == (unsigned)TXPR_VU_LOW && r.most < TXC_VU_CAP_W, "%u Hz, %s, x%.1f: %.2f W is all there is: ended by %u", (unsigned)hz[i], sound[s], (double)unit, (double)(unit * can), r.why);
                        continue;
                    }
                    CHECK(r.why == 0u && r.most < stop, "%u Hz, %s, step %u, x%.1f: ended by %u, most %.2f W", (unsigned)hz[i], sound[s], step, (double)unit, r.why, (double)r.most);
                    /* by the IF path within a tenth of what was asked, or of the least: here a place in the band has its own watts at one factor,
                     * where the rule goes by its own factor at one power, so the two differ a little away from 1.16 W */
                    const float want_w = txc_vu_target_w(step) > least ? txc_vu_target_w(step) : least;
                    CHECK(r.end >= least * (chip ? 0.99f : 0.98f) && (r.end <= (chip ? 5.1f : 1.1f * want_w) || r.end <= unit * low * 1.001f) && r.swr < 1.4f, "%u Hz, %s, step %u, x%.1f: settles at %.2f W, SWR %.2f", (unsigned)hz[i], sound[s], step, (double)unit, (double)r.end, (double)r.swr);
                }
            if (can < least) continue;
            /* vu-full: a tune at the top step, on weak and strong radios and a full pack: up to the top and never near the stop; a bad load ends it */
            if (!chip && can >= least) {
                const float top = txc_vuf_top_w(b), pack = hz[i] < 300000000u ? VU2M_PACK_X : VU70_PACK_X;
                ask_w = top;
                for (float unit = 0.8f; unit < 1.25f; unit += 0.2f)
                    for (volts = 1.0f; volts <= pack; volts += pack - 1.0f) {
                        const run_t r = key_up(hz[i], s, 25u, unit, 1.1f, 2u, 50u, 60u, 8000u), a = key_up(hz[i], s, 25u, unit, 3.0f, 2u, 50u, 60u, 8000u);
                        const float most = unit * volts * can < top ? unit * volts * can : top;
                        CHECK(r.why == 0u && r.most < 0.7f * stop && r.end <= 1.12f * top && r.end >= 0.85f * most, "%u Hz, %s, a tune at the top, x%.1f, supply x%.2f: %.2f W, most %.2f, of %.2f, ended by %u", (unsigned)hz[i], sound[s], (double)unit, (double)volts, (double)r.end, (double)r.most, (double)most, r.why);
                        CHECK(a.why == (unsigned)TXPR_VSWR_HIGH && a.ms < 5000u, "%u Hz, %s, a tune at the top, x%.1f: SWR 3 ends by %u at %u ms", (unsigned)hz[i], sound[s], (double)unit, a.why, a.ms);
                    }
                ask_w = 0.0f, volts = 1.0f;
            }
            /* a bad load: the SWR trip at 2 ends it soon, at each step; without a load (SWR 10) too */
            for (uint8_t step = 1; step <= 25u; step += 12u) {
                const run_t a = key_up(hz[i], s, step, 1.0f, 3.0f, 2u, 20u, 60u, 8000u), o = key_up(hz[i], s, step, 1.0f, 10.0f, 2u, 20u, 60u, 8000u);
                CHECK(a.why == (unsigned)TXPR_VSWR_HIGH && a.ms < 3000u && o.why == (unsigned)TXPR_VSWR_HIGH && o.ms <= a.ms, "%u Hz, %s, step %u: SWR 3 ends by %u at %u ms, 10 by %u at %u", (unsigned)hz[i], sound[s], step, a.why, a.ms, o.why, o.ms);
            }
            /* and on a radio whose reflected detector reads as its forward one does, whatever the number in the file is */
            rev_true = 1.0f;
            for (uint8_t step = 1; step <= 25u; step += 12u) {
                const run_t a = key_up(hz[i], s, step, 1.0f, 3.0f, 2u, 20u, 60u, 8000u);
                CHECK(a.why == (unsigned)TXPR_VSWR_HIGH && a.ms < 5000u, "%u Hz, %s, step %u: a detector as forward's: SWR 3 ends by %u at %u ms, read as %.2f", (unsigned)hz[i], sound[s], step, a.why, a.ms, (double)a.swr);
            }
            rev_true = 0.0f;
            /* a limit under what goes out; and a radio that gives three times the watts: the protection ends both */
            const run_t l = key_up(hz[i], s, 25u, 1.0f, 1.1f, 2u, 1u, 60u, 8000u), h = key_up(hz[i], s, 25u, 3.0f, 1.1f, 2u, 20u, 60u, 8000u);
            CHECK(l.why == (unsigned)TXPR_WATT_HIGH, "%u Hz, %s: 1 W limit, ended by %u, %.2f W", (unsigned)hz[i], sound[s], l.why, (double)l.end);
            CHECK(h.why != 0u || h.end < stop, "%u Hz, %s: three times the watts: %.2f W goes on", (unsigned)hz[i], sound[s], (double)h.end);
            /* the TX timer, at its shortest */
            const run_t t = key_up(hz[i], s, 13u, 1.0f, 1.1f, 2u, 20u, 40u, 60000u);
            CHECK(t.why == (unsigned)TXPR_TOT && t.ms >= 39900u && t.ms <= 40100u, "%u Hz, %s: the timer: %u at %u ms", (unsigned)hz[i], sound[s], t.why, t.ms);
        }
    unsigned want = 0;
    for (unsigned i = 0; i < sizeof hz / sizeof hz[0]; i++) want += (unsigned)(may(hz[i], S_FM) + may(hz[i], S_USB));
    CHECK(walked == want && want >= 3u - (HAS(7) == 0), "%u kinds of key-up walked, of %u", walked, want);
}

/* vu-full: a good radio at 12.0 and 14.8 V goes on, with forward's early peak and without; a fault ends at its band's own stop; the step down to On
 * ends nothing; and what the SWR trip makes of a true SWR of 3, 5 and 10 */
static void t_full(void)
{
    static const uint32_t hz[] = { 144010000u, 146520000u, 147990000u, 430010000u, 432500000u, 434800000u, 435000000u, 440000000u, 442000000u, 446000000u, 449990000u };
    static const float x[3] = { 1.0f, 1.4f, 1.98f }, rev[2] = { 1.0f, 0.5f }, swr[3] = { 3.0f, 5.0f, 10.0f };
    vu_try_on = 0u;
    CHECK(txc_vu_full(txc_vu_row(6u, 2u, 146520000u, 1), 146520000u, 99.0f) == NULL && txc_vu_full(txc_vu_row(6u, 2u, 446000000u, 1), 446000000u, 99.0f) == NULL
          && txc_vu_steps(txc_vu_row(6u, 2u, 146520000u, 1), 146520000u) == 0u && txc_vu_steps(txc_vu_row(6u, 2u, 146520000u, 0), 146520000u) == 0u, "no steps with the switch off");
    vu_try_on = 1u;
    for (uint32_t h = 144000000u; h <= 450000000u; h += 250000u) {      /* the BK4819's own FM alone, no level over the 3 that was read */
        const txc_vu_full_t *f = txc_vu_full(txc_vu_row(6u, 2u, h, 1), h, 99.0f);
        const txc_vu_t *other = txc_vu_row(6u, 2u, h, 0);
        CHECK((other == NULL || other->path == TXC_VU_CHIP || txc_vu_full(other, h, 99.0f) == NULL) && (f != NULL) == may(h, S_FM), "%u Hz: full power", (unsigned)h);
        if (f != NULL) CHECK(f->stop_w == (h < 300000000u ? 25u : 14u) && f->level <= 3u && txc_vu_steps(txc_vu_row(6u, 2u, h, 1), h) == 4u && f->w * (h < 300000000u ? 1.96f : 1.73f) < (float)f->stop_w && (f->pa36 == 0xFF90u) == (h < 300000000u), "%u Hz: %u", (unsigned)h, f->level);
    }
    /* vu-steps: under any watts the highest level read there that gave them or less, and only of that stretch; the one under it a lower one of the same */
    for (uint32_t h = 144000000u; h <= 450000000u; h += 250000u)
        for (float w = 0.5f; w < 12.0f; w += 0.35f) {
            const txc_vu_t *r = txc_vu_row(6u, 2u, h, 1);
            const txc_vu_full_t *top = txc_vu_full(r, h, 99.0f), *f = txc_vu_full(r, h, w), *u = txc_vu_full_under(top), *best = NULL;
            for (const txc_vu_full_t *g = top; g != NULL && best == NULL; g = txc_vu_full_under(g)) best = g->w <= w ? g : NULL;
            CHECK(f == best && (u == NULL || (u->w < top->w && u->lo_hz == top->lo_hz && u->band == top->band)), "%u Hz, %.2f W: %.2f", (unsigned)h, (double)w, f ? (double)f->w : 0.0);
        }
    /* and by the supply: as read at 12.0 V, the rise to a full pack, and that where the supply isn't known */
    for (unsigned b = 0; b < 2u; b++) {
        const txc_vu_t *r = txc_vu_row(6u, 2u, b ? 446000000u : 146520000u, 1);
        const float most = b ? VU70_PACK_X : VU2M_PACK_X;
        if (r == NULL) continue;
        CHECK(txc_vu_supply_x(r, 12.0f) == 1.0f && fabsf(txc_vu_supply_x(r, 16.8f) - most) < 1e-3f && txc_vu_supply_x(r, 14.4f) > 1.3f && txc_vu_supply_x(r, 14.4f) < most
              && txc_vu_supply_x(r, 10.0f) < 0.8f && txc_vu_supply_x(r, 10.0f) >= 0.5f, "band %u: the supply", b);
        CHECK(txc_vu_supply_x(r, 0.0f) == most && txc_vu_supply_x(r, 5.0f) == most && txc_vu_supply_x(r, 17.5f) == most && txc_vu_supply_x(r, NAN) == most, "band %u: not known", b);
    }
    at_full = 1;
    for (unsigned i = 0; i < sizeof hz / sizeof hz[0]; i++) for (unsigned pk = 0; pk < 3u && may(hz[i], S_FM); pk++) {
        const float w0 = hz[i] < 300000000u ? 10.44f : chip_w(hz[i], txc_vu_full(txc_vu_row(6u, 2u, hz[i], 1), hz[i], 99.0f)->level);
        peak = x[pk];
        for (unsigned v = 0; v < 4u; v++) {
            volts = v == 0u ? 1.0f : v == 1u ? 1.33f : v == 2u ? 1.42f : hz[i] < 300000000u ? 1.96f : 1.73f;       /* 12.0, 13.8 (read, 2 m), 14.8 and, worked out, 16.8 V */
            const run_t g = key_up(hz[i], S_FM, 1u, 1.0f, 1.1f, 3u, 30u, 60u, 8000u);
            CHECK(g.why == 0u && fabsf(g.end - w0 * volts) < 0.01f, "%u Hz at full, %.2f W, a peak of x%.2f: ended by %u after %u ms", (unsigned)hz[i], (double)g.end, (double)peak, g.why, g.ms);
            at_full = 0;
            const run_t on = key_up(hz[i], S_FM, 1u, 1.0f, 1.1f, 3u, 30u, 60u, 8000u);     /* On by itself at that supply */
            at_full = 1;
            for (unsigned d = 300u; d <= 3100u; d += 700u) {
                down_ms = d;
                const run_t t = key_up(hz[i], S_FM, 1u, 1.0f, 1.1f, 3u, 30u, 60u, 8000u);
                CHECK(on.why == 0u ? t.why == 0u && t.end <= stop_on(hz[i], 1) : t.why == on.why && t.ms >= d + on.ms, "%u Hz, %.2f W down to On at %u ms: %.2f W, ended by %u after %u ms", (unsigned)hz[i], (double)(w0 * volts), d, (double)t.end, t.why, t.ms);
                down_ms = 0u;
            }
        }
        volts = 1.0f;
        static const float over[3] = { 1.05f, 1.5f, 3.0f };
        for (unsigned k = 0; k < 3u; k++) {
            const float stop = hz[i] < 300000000u ? 25.0f : 14.0f;
            const run_t h = key_up(hz[i], S_FM, 1u, stop * over[k] / w0, 1.1f, 3u, 20u, 60u, 8000u);
            CHECK(h.why == (unsigned)TXPR_WATT_HIGH && h.ms <= 450u, "%u Hz, %.1f W at full, a peak of x%.2f: %u after %u ms", (unsigned)hz[i], (double)(stop * over[k]), (double)peak, h.why, h.ms);
        }
        const run_t u = key_up(hz[i], S_FM, 1u, 1.0f, 1.1f, 3u, 20u, 40u, 41000u);
        CHECK(u.why == (unsigned)TXPR_TOT && u.ms <= 40100u, "%u Hz: the TX timer: %u after %u ms", (unsigned)hz[i], u.why, u.ms);
        peak = 1.0f;
    }
    /* and just over it, it goes on: the limit takes the watts the meter shows, as under the 6 W cap (own_w) */
    for (unsigned i = 0; i < sizeof hz / sizeof hz[0]; i++) if (may(hz[i], S_FM)) {
        const float w0 = hz[i] < 300000000u ? 10.44f : chip_w(hz[i], txc_vu_full(txc_vu_row(6u, 2u, hz[i], 1), hz[i], 99.0f)->level);
        const run_t j = key_up(hz[i], S_FM, 1u, 1.0f, 1.1f, 3u, (uint8_t)(w0 + 1.0f), 60u, 8000u);
        CHECK(j.why == 0u, "%u Hz, %.2f W, a limit of %u W: %u after %u ms", (unsigned)hz[i], (double)w0, (unsigned)(w0 + 1.0f), j.why, j.ms);
    }
    /* the user's own Watt protection under what goes out (set lower since) still ends it, by its time */
    if (may(146520000u, S_FM)) { const run_t l = key_up(146520000u, S_FM, 1u, 1.0f, 1.1f, 3u, 8u, 60u, 8000u); CHECK(l.why == (unsigned)TXPR_WATT_HIGH && l.ms <= 2000u, "a limit of 8 W: %u after %u ms", l.why, l.ms); }
    for (unsigned i = 0; i < sizeof hz / sizeof hz[0]; i++) for (unsigned v = 0; v < 2u && may(hz[i], S_FM); v++) {
        const float line = hz[i] < 300000000u ? VU2M_FWD_LINE : VU70_FWD_LINE;     /* rev_true is in its parts */
        rev_true = rev[v] * meters_vu_band(METERS_PMR171, 2u, hz[i])->rev_counts_w / line;     /* of the number the SWR is worked out by, a made-up row's too (vu_waits.sh) */
        if (say || hz[i] == 146520000u || hz[i] == 446000000u) printf("full, %u Hz, reflected's counts a watt x%.1f, trip at 3:", (unsigned)hz[i], (double)rev[v]);
        for (unsigned k = 0; k < 3u; k++) {
            const run_t r = key_up(hz[i], S_FM, 1u, 1.0f, swr[k], 3u, 20u, 60u, 8000u);
            if (say || hz[i] == 146520000u || hz[i] == 446000000u) printf("  true %.0f reads %.2f, %s %u ms", (double)swr[k], (double)r.swr, r.why == (unsigned)TXPR_VSWR_HIGH ? "ended after" : r.why ? "ended otherwise after" : "goes on,", r.ms);
            if (v == 0u && k > 0u) CHECK(r.why == (unsigned)TXPR_VSWR_HIGH && r.ms <= 1200u, "%u Hz, SWR %.0f at full: %u after %u ms", (unsigned)hz[i], (double)swr[k], r.why, r.ms);
            if (v == 1u && k == 2u) CHECK(r.why == (unsigned)TXPR_VSWR_HIGH, "%u Hz, SWR 10, half the counts: %u", (unsigned)hz[i], r.why);
        }
        if (say || hz[i] == 146520000u || hz[i] == 446000000u) printf("\n");
        rev_true = 0.0f;
    }
    at_full = 0;
}

/* gps-find: On at 12.0, 13.8, 14.8 and 16.8 V: it goes on at each, with forward's early peak and without, and over the row's own stop it ends
 * soon.  A user's radio read 9.9 W at 146.650 from a full pack and the 6 W cap stopped it (31 Dec 2026) */
static void t_edge(void)
{
    static const uint32_t hz[] = { 430000000u, 430010000u, 431000000u, 432500000u, 433500000u, 434800000u, 434999999u, 435000000u, 435500000u, 440000000u, 446000000u, 446500000u, 449990000u, 144010000u, 146520000u, 146650000u, 147990000u };
    static const float x[3] = { 1.0f, 1.4f, 1.98f };
    for (uint32_t h = 144000000u; h <= 450000000u; h += 250000u) {      /* vu-19: the IF path's sounds have narrow FM's stop too */
        const txc_vu_t *b = txc_vu_row(6u, 2u, h, 0);
        CHECK(b == NULL || b->path == TXC_VU_CHIP || txc_vu_on_stop_w(b, h) == (!b->ready || vu_try_on != 1u ? 0u : h < 300000000u ? 25u : 14u), "%u Hz: the stop by the IF path", (unsigned)h);
    }
    CHECK(txc_vu_on_stop_w(NULL, 432000000u) == 0u, "no row: the cap");
    if (may(146650000u, S_FM)) for (unsigned pk = 0; pk < 3u; pk++) {
        peak = x[pk];
        const run_t u = key_up(146650000u, S_FM, 1u, 9.9f / chip_w(146650000u, 0u), 1.1f, 3u, 20u, 60u, 30000u);
        CHECK(u.why == 0u && fabsf(u.end - 9.9f) < 0.01f, "9.9 W at On on 146.650, a peak of x%.2f: %.2f W, ended by %u after %u ms", (double)peak, (double)u.end, u.why, u.ms);
        peak = 1.0f;
    }
    for (unsigned i = 0; i < sizeof hz / sizeof hz[0]; i++) {
        if (!may(hz[i], S_FM)) continue;
        const float stop = hz[i] < 300000000u ? 25.0f : 14.0f;
        CHECK(stop_on(hz[i], 1) == stop, "%u Hz: stops over %.0f W", (unsigned)hz[i], (double)stop_on(hz[i], 1));
        for (unsigned pk = 0; pk < 3u; pk++) {
            peak = x[pk];
            for (unsigned v = 0; v < 4u; v++) {
                volts = v == 0u ? 1.0f : v == 1u ? 1.23f : v == 2u ? 1.43f : hz[i] < 300000000u ? 1.96f : 1.73f;
                const run_t g = key_up(hz[i], S_FM, 1u, 1.0f, 1.1f, 3u, 20u, 60u, 8000u);
                CHECK(g.why == 0u && g.end > chip_w(hz[i], 0u) * volts - 0.01f && g.end < stop, "%u Hz at On, x%.2f, a peak of x%.2f: %.2f W, ended by %u after %u ms", (unsigned)hz[i], (double)volts, (double)peak, (double)g.end, g.why, g.ms);
            }
            volts = 1.0f;
            const run_t h = key_up(hz[i], S_FM, 1u, 1.05f * stop / chip_w(hz[i], 0u), 1.1f, 3u, 30u, 60u, 8000u);
            CHECK(h.why == (unsigned)TXPR_WATT_HIGH && h.ms <= 450u, "%u Hz, %.1f W at On: %u after %u ms", (unsigned)hz[i], (double)(1.05f * stop), h.why, h.ms);
        }
        peak = 1.0f;
        const run_t l = key_up(hz[i], S_FM, 1u, 1.0f, 1.1f, 3u, 2u, 60u, 8000u);
        CHECK(l.why == (unsigned)TXPR_WATT_HIGH || txc_vu_need_w(txc_vu_row(6u, 2u, hz[i], 1), hz[i]) > 2.0f, "%u Hz, the user's own limit of 2 W: %u, %.2f W", (unsigned)hz[i], l.why, (double)l.end);
    }
}

/* vu-try: a radio 3 and 6 dB colder and hotter than the one read, and a bad antenna, with reflected as forward's line has it: narrow FM */
static void t_radios(void)
{
    static const uint32_t hz[] = { 144010000u, 146520000u, 147990000u, 430010000u, 434800000u, 435000000u, 440000000u, 446000000u, 449990000u };
    static const float unit[] = { 0.251f, 0.501f, 1.0f, 1.995f, 3.981f };
    for (unsigned i = 0; i < sizeof hz / sizeof hz[0]; i++)
        for (unsigned u = 0; u < 5u && may(hz[i], S_FM); u++) {
            const txc_vu_t *b = txc_vu_row(6u, 2u, hz[i], 1);
            const run_t r = key_up(hz[i], S_FM, 1u, unit[u], 1.1f, 3u, 20u, 60u, 8000u);
            const float w = unit[u] * chip_w(hz[i], 0u), stop = stop_on(hz[i], 1);
            CHECK(r.end <= stop || r.why == (unsigned)TXPR_WATT_HIGH, "%u Hz, x%.2f: %.2f W goes on, %u", (unsigned)hz[i], (double)unit[u], (double)r.end, r.why);
            if (w >= stop) CHECK(r.why == (unsigned)TXPR_WATT_HIGH && r.ms <= 400u, "%u Hz, x%.2f: %.2f W ends after %u ms", (unsigned)hz[i], (double)unit[u], (double)w, r.ms);
            if (b->pa36 != 0u && w < b->least_w) CHECK(r.why == (unsigned)TXPR_VU_LOW && r.ms <= 1000u, "%u Hz, x%.2f: too weak to see a bad antenna: %u after %u ms", (unsigned)hz[i], (double)unit[u], r.why, r.ms);
            for (unsigned k = 0; k < 2u && w >= b->least_w; k++) {
                const run_t a = key_up(hz[i], S_FM, 1u, unit[u], k ? 10.0f : 3.2f, 3u, 20u, 60u, 8000u);
                CHECK((a.why == (unsigned)TXPR_VSWR_HIGH || a.why == (unsigned)TXPR_WATT_HIGH) && a.ms <= 1200u, "%u Hz, x%.2f, SWR %s: %u after %u ms", (unsigned)hz[i], (double)unit[u], k ? "10" : "3.2", a.why, a.ms);
            }
        }
}

/* vu-try: a good radio at 3.3 and 4.8 W goes through with the early peak and without; one over the stop ends soon either way */
static void t_peak(void)
{
    static const uint32_t hz[] = { 144010000u, 146520000u, 147990000u, 430010000u, 434800000u, 435000000u, 440000000u, 446000000u, 449990000u };
    for (unsigned i = 0; i < sizeof hz / sizeof hz[0]; i++) {   /* one odd reading ends nothing: it takes two in a row */
        if (!may(hz[i], S_FM)) continue;
        spike_ms = 1000u;
        const run_t o = key_up(hz[i], S_FM, 1u, 3.3f / chip_w(hz[i], 0u), 1.1f, 3u, 20u, 60u, 8000u);
        CHECK(o.why == 0u, "%u Hz: one reading of 40 W: ended by %u after %u ms", (unsigned)hz[i], o.why, o.ms);
        spike_ms = 0u;
    }
    for (unsigned i = 0; i < sizeof hz / sizeof hz[0]; i++)
        for (unsigned pk = 0; pk < 3u && may(hz[i], S_FM); pk++) {
            static const float x[3] = { 1.0f, 1.4f, 1.98f }, ok[] = { 3.3f, 4.0f, 4.8f }, m2[] = { 26.0f, 30.0f, 40.0f }, cm70[] = { 14.6f, 19.0f, 30.0f };
            const float *hot = hz[i] < 300000000u ? m2 : cm70;
            for (unsigned k = 0; k < 3u; k++) {
                peak = x[pk];
                const run_t g = key_up(hz[i], S_FM, 1u, ok[k] / chip_w(hz[i], 0u), 1.1f, 3u, 20u, 60u, 8000u);
                CHECK(g.why == 0u, "%u Hz, %.1f W, a peak of x%.2f: ended by %u after %u ms", (unsigned)hz[i], (double)ok[k], (double)peak, g.why, g.ms);
                const run_t h = key_up(hz[i], S_FM, 1u, hot[k] / chip_w(hz[i], 0u), 1.1f, 3u, 20u, 60u, 8000u);
                CHECK(h.why == (unsigned)TXPR_WATT_HIGH && h.ms <= 450u, "%u Hz, %.1f W, a peak of x%.2f: %u after %u ms", (unsigned)hz[i], (double)hot[k], (double)peak, h.why, h.ms);
                peak = 1.0f;
            }
        }
}
#endif

int main(int argc, char **argv)
{
    (void)argv;
    say = argc > 1;
    /* the 6 W cap is set in two places, the drive rule's and the protection's row: one number */
    CHECK((float)txpr_board(TXPR_PMR171, TXPR_ANY_VARIANT)->vu_watt_cap_w >= TXC_VU_CAP_W && (float)txpr_board(TXPR_PMR171, TXPR_ANY_VARIANT)->vu_watt_cap_w <= TXC_VU_CAP_W, "the V/UHF cap, twice");
    /* the user's switch off: every answer is step 0's, at any sum; then on */
    vu_try_on = 0u;
    t_refusals();
    t_locks();
    vu_try_on = 2u;             /* no value but 1 is on */
    t_locks();
    vu_try_on = 1u;
    t_refusals();
    t_locks();
#if PMR171_VU_OPEN >= 1
    t_keyups();
    t_radios();
    t_peak();
    t_full();
    t_edge();
#endif
    printf("vu open, step %d: %d failed\n", (int)PMR171_VU_OPEN, fails);
    return fails != 0;
}
