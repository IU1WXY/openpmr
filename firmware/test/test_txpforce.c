/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host test of firmware/txprotect/txpforce.h, the forced readings of the test-only image
 * firmware-pmr171-protect (tx-plan section 3 F): each forced value refuses with its text on
 * a press, and no press reaches TX. The harness does what pmr171_txprotect_glue.c does under
 * PMR171_PROTECT_FORCED: the model through txpf_model, the readings through txpf_apply, each
 * shown refusal through txpf_shown; a press switches to TX only on TXPR_OK, as
 * RadioManagement_SwitchTxRx does with Pmr171TxProtect_KeyUp.
 */
#include <stdio.h>
#include <string.h>
#include "txpforce.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

#define MODEL_UNSET 0xFFu   /* PMR171_RFPATH_MODEL_UNSET (pmr171_rfpath_glue.h) */

static txpr_t p;
static txpf_t f;
static txpr_in_t real;          /* the radio's own readings */
static uint8_t model_set;
static unsigned switched;       /* presses that would have switched to TX */
static uint32_t clk;

static void fresh(void)
{
    txpf_init(&f);
    model_set = 0xFEu;          /* not set up yet */
    switched = 0;
    real = (txpr_in_t){
        .temp_known = 1, .temp_c = 30, .bat_known = 1, .bat_10mv = 1200,
        .freq_hz = 7165000u, .swr_threshold = 3, .tot_s = 60, .dt_ms = 10,
        .fwd_w = 0.0f, .watt_on = 1, .watt_w = { TXPR_WATT_HF_DEFAULT, TXPR_WATT_VU_DEFAULT },
        .temp_limit_c = TXPR_TEMP_DEFAULT,
    };
}

static txpr_reason_t tick(_Bool forced)
{
    const uint8_t m = forced ? txpf_model(&f, TXPR_PMR171, MODEL_UNSET) : TXPR_PMR171;
    if (m != model_set) {
        txpr_init(&p, m, TXPR_ANY_VARIANT);
        model_set = m;
    }
    txpr_in_t in = real;
    in.clock = ++clk;
    if (forced)
        txpf_apply(&f, &in);
    txpr_out_t out;
    txpr_tick(&p, &in, &out);
    CHECK(!out.unkey && !out.pa_off && !out.power_min && out.tripped == TXPR_OK,
          "unkeyed: no trip action (case %u)", f.c);
    return txpr_keyup(&p);
}

/* one press: the key request's tick, the gate, the text shown, the release */
static txpr_reason_t press(void)
{
    real.key_req = 1;
    tick(1);
    const txpr_reason_t r = txpr_keyup(&p);
    if (r == TXPR_OK)
        switched++;
    else
        txpf_shown(&f, r);
    real.key_req = 0;
    tick(1);
    return r;
}

static void test_baseline(void)
{
    fresh();
    tick(0); tick(0);
    CHECK(tick(0) == TXPR_OK, "the real readings alone allow a key-up: each refusal below is its forced value's");
}

static void test_five_presses(uint32_t hz, const char *band)
{
    static const char *const text[TXPF_COUNT] = {
        "HIGH_TEMP", "HIGH_TEMP", "LOW_VOLTAGE", "HIGH_VOLTAGE", "NO TX: MODEL" };
    fresh();
    real.freq_hz = hz;
    tick(1);
    for (unsigned c = 0; c < TXPF_COUNT; c++) {
        CHECK(f.c == c, "%s: press %u runs case %u", band, c + 1, f.c);
        const txpr_reason_t r = press();
        CHECK(r == txpf_expect(c), "%s: case %u refuses with %d, not %d", band, c, (int)txpf_expect(c), (int)r);
        CHECK(strcmp(txpr_text(r), text[c]) == 0, "%s: case %u shows \"%s\", not \"%s\"", band, c, text[c], txpr_text(r));
        CHECK(f.seen[c] == (uint8_t)txpf_expect(c), "%s: case %u recorded %u", band, c, f.seen[c]);
    }
    CHECK(switched == 0, "%s: no press switches to TX (%u did)", band, switched);
    CHECK(f.c == TXPF_PA_71 && f.shown == TXPF_COUNT, "%s: five refusals, back to the first case", band);
    CHECK(press() == TXPR_HIGH_TEMP && switched == 0, "%s: the sixth press starts again at PA 71 degC", band);
}

static void test_user_limit(void)
{
    fresh();
    real.temp_limit_c = 50;     /* PA TEMP LIMIT set to 50 degC */
    real.temp_c = 44;           /* 6 under it: the next case clears the hot state */
    CHECK(tick(0) == TXPR_OK, "44 degC under a 50 degC limit allows a key-up");
    f.c = TXPF_PA_LIMIT;
    CHECK(press() == TXPR_HIGH_TEMP, "PA at the user's 50 degC refuses");
    CHECK(press() == TXPR_LOW_VOLTAGE, "then 5.50 V refuses as itself: 44 degC clears the hot state");
    CHECK(switched == 0, "no press switches to TX");
}

static void test_limits_of_the_row(void)
{
    /* the real PA within 6 degC of the limit keeps the hot state: the battery case then shows HIGH_TEMP */
    fresh();
    real.temp_c = 66;
    tick(1);
    press(); press();
    CHECK(press() == TXPR_HIGH_TEMP && f.seen[TXPF_BAT_LOW] == TXPR_HIGH_TEMP,
          "66 degC under a 70 degC limit: the battery case is hidden, so the device row needs the PA at 64 degC or below");
    CHECK(switched == 0, "no press switches to TX");
    /* a case never makes a reading better: an unknown PA temperature still refuses in the battery cases */
    fresh();
    real.temp_known = 0;
    f.c = TXPF_BAT_LOW;
    CHECK(press() == TXPR_NO_TEMP, "no PA reading: refused as before");
    CHECK(press() == TXPR_NO_TEMP, "no PA reading: refused as before (18.01 V)");
    CHECK(switched == 0, "no press switches to TX");
}

int main(void)
{
    test_baseline();
    test_five_presses(7165000u, "40 m");
    test_five_presses(145500000u, "2 m");
    test_user_limit();
    test_limits_of_the_row();
    printf("txpforce: %s (%d failed)\n", fails ? "FAIL" : "ok", fails);
    return fails != 0;
}
