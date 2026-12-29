/* SPDX-License-Identifier: GPL-3.0-or-later
 * The hardware bound by model id and board variant (txp_bounds): the PMR-171's row picked for the
 * PMR-171 alone, a made-up second model's row picked by its own id, and any other board refused.
 * The policy (txpolicy.c) is the real one over a table made here: the real table's row, then the
 * made-up one, whose figures are no radio's. */
#include <stdio.h>
#include <string.h>
#include "txpolicy.h"
#include "rfp_board.h"
#include "rfpath.h"

/* the real tables, their board table under another name */
#define txp_bounds      real_bounds
#define txp_bound_count real_bound_count
#include "../txpolicy/txpolicy_plans.c"
#undef txp_bounds
#undef txp_bound_count

enum { FAKE_MODEL = 3, FAKE_A = 1 };
static const txp_range_t fake_ranges[] = { { 20000000u, 25000000u, "made up A" }, { 100000000u, 101000000u, "made up B" } };
static const txp_path_t fake_paths[] = { { 1u << 1, 1u << 7, TXP_PA_VU }, { 1u << 2, 0, TXP_PA_HF } };
const txp_bound_t txp_bounds[] = {
    { 6u, 2u, txp_hw_bound, txp_hw_path, N(txp_hw_bound) },
    { FAKE_MODEL, FAKE_A, fake_ranges, fake_paths, N(fake_ranges) },
};
const size_t txp_bound_count = N(txp_bounds);

static int fails, checks;
#define CHECK(x) do { checks++; if (!(x)) { if (fails++ < 20) printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #x); } } while (0)

static txp_settings_t on(unsigned model, unsigned a, uint8_t range)
{
    txp_settings_t s;
    txp_settings_default(&s);
    s.model = (uint8_t)model;
    s.a = (uint8_t)a;
    CHECK(txp_set_region(&s, TXP_REGION_CANADA) == TXP_OK && txp_set_tx_range(&s, range) == TXP_OK);
    return s;
}

/* the entries a row was made from, the lowest of each */
static txp_sel_t sel_of(const txp_path_t *p)
{
    txp_sel_t sel = { 0, p->lpf ? 0 : TXP_LPF_NONE };
    while (!((p->bpf >> sel.bpf_entry) & 1u)) sel.bpf_entry++;
    if (p->lpf) while (!((p->lpf >> sel.lpf) & 1u)) sel.lpf++;
    return sel;
}

/* the shipped table: every board start-up can find has one bound, the PMR-171's holds the values the other tests
 * pin, and no row is a second board's with the first one's figures */
static void t_real_table(void)
{
    CHECK(real_bound_count == rfp_board_row_count);
    for (size_t i = 0; i < rfp_board_row_count; i++) {
        unsigned hits = 0;
        for (size_t k = 0; k < real_bound_count; k++)
            hits += real_bounds[k].model == rfp_board_rows[i].model && real_bounds[k].a == rfp_board_rows[i].a;
        CHECK(hits == 1);
    }
    CHECK(real_bounds[0].model == 6 && real_bounds[0].a == 2 && real_bounds[0].ranges == txp_hw_bound
          && real_bounds[0].paths == txp_hw_path && real_bounds[0].count == txp_hw_bound_count);
    for (size_t i = 1; i < real_bound_count; i++) CHECK(real_bounds[i].ranges != txp_hw_bound && real_bounds[i].paths != txp_hw_path);
}

/* the row for exactly the model and the variant asked, over every pair a byte each can name */
static void t_picked(void)
{
    for (unsigned m = 0; m < 256; m++)
        for (unsigned a = 0; a < 256; a++) {
            const txp_bound_t *b = txp_bound_for((uint8_t)m, (uint8_t)a);
            const txp_bound_t *want = m == 6 && a == 2 ? &txp_bounds[0] : m == FAKE_MODEL && a == FAKE_A ? &txp_bounds[1] : NULL;
            CHECK(b == want);
        }
}

/* each board on its own rows, to the hertz, with its own filters and PA */
static void t_own_edges(void)
{
    for (size_t t = 0; t < txp_bound_count; t++) {
        const txp_bound_t *b = &txp_bounds[t];
        const txp_settings_t s = on(b->model, b->a, TXP_RANGE_FILTERS);
        for (size_t i = 0; i < b->count; i++) {
            const uint32_t lo = b->ranges[i].lo_hz + txp_mode_span[TXP_MODE_CW].below_hz,
                           hi = b->ranges[i].hi_hz - txp_mode_span[TXP_MODE_CW].above_hz;
            const txp_sel_t sel = sel_of(&b->paths[i]);
            const uint32_t in[] = { lo, lo + (hi - lo) / 2u, hi }, out[] = { lo - 1u, hi + 1u };
            for (unsigned k = 0; k < 3; k++) {
                uint8_t pa = 0x5A;
                CHECK(txp_check(&s, in[k], TXP_MODE_CW) == TXP_OK);
                CHECK(txp_check_tx_cal(1, 1, &s, in[k], TXP_MODE_CW, &sel, &pa) == TXP_OK && pa == b->paths[i].pa);
            }
            for (unsigned k = 0; k < 2; k++) {
                uint8_t pa = 0x5A;
                CHECK(txp_check_tx_cal(1, 1, &s, out[k], TXP_MODE_CW, &sel, &pa) == TXP_REFUSED_HW_BOUND && pa == TXP_PA_NONE);
            }
        }
    }
    /* one board's stretch is not the other's, nor its filters */
    const txp_settings_t p = on(6, 2, TXP_RANGE_FILTERS), f = on(FAKE_MODEL, FAKE_A, TXP_RANGE_FILTERS);
    const txp_sel_t psel = { 5, 4 }, fsel = { 1, 7 };
    CHECK(txp_check(&p, 14100000u, TXP_MODE_CW) == TXP_OK && txp_check(&f, 14100000u, TXP_MODE_CW) == TXP_REFUSED_HW_BOUND);
    CHECK(txp_check(&p, 100500000u, TXP_MODE_CW) == TXP_REFUSED_HW_BOUND && txp_check(&f, 100500000u, TXP_MODE_CW) == TXP_OK);
    CHECK(txp_check_tx(&p, 21100000u, TXP_MODE_CW, &psel, NULL) == TXP_OK
          && txp_check_tx(&p, 21100000u, TXP_MODE_CW, &fsel, NULL) == TXP_REFUSED_FILTER_MISMATCH);
    CHECK(txp_check_tx(&f, 21100000u, TXP_MODE_CW, &fsel, NULL) == TXP_OK
          && txp_check_tx(&f, 21100000u, TXP_MODE_CW, &psel, NULL) == TXP_REFUSED_FILTER_MISMATCH);
}

/* a board with no row: refused in every TX range and mode, by every check, even when the caller says it is known */
static void t_no_row(void)
{
    static const uint8_t ids[][2] = { { 6, 1 }, { 6, 3 }, { 6, 0 }, { 0, 2 }, { 5, 2 }, { 7, 2 }, { FAKE_MODEL, 2 }, { 0, 0 },
                                      { RFP_BOARD_UNKNOWN, RFP_BOARD_UNKNOWN }, { 6, RFP_BOARD_UNKNOWN }, { RFP_BOARD_UNKNOWN, 2 } };
    static const uint32_t f[] = { 0u, 1900000u, 14100000u, 21100000u, 50100000u, 100500000u, 146000000u, 435000000u, 0xFFFFFFFFu };
    for (size_t i = 0; i < N(ids); i++)
        for (uint8_t r = 0; r < TXP_RANGE_COUNT; r++) {
            const txp_settings_t s = on(ids[i][0], ids[i][1], r);
            for (size_t k = 0; k < N(f); k++)
                for (unsigned m = 0; m < TXP_MODE_COUNT; m++)
                    for (uint8_t e = 0; e < TXP_BPF_ENTRIES; e++) {
                        const txp_sel_t sel = { e, f[k] < 108000000u ? (uint8_t)(e % 8u) : TXP_LPF_NONE };
                        uint8_t pa = 0x5A;
                        CHECK(txp_check(&s, f[k], (txp_mode_t)m) == TXP_REFUSED_BOARD_UNKNOWN);
                        CHECK(txp_check_tx(&s, f[k], (txp_mode_t)m, &sel, &pa) == TXP_REFUSED_BOARD_UNKNOWN && pa == TXP_PA_NONE);
                        pa = 0x5A;
                        CHECK(txp_check_tx_board(1, &s, f[k], (txp_mode_t)m, &sel, &pa) == TXP_REFUSED_BOARD_UNKNOWN && pa == 0x5A);
                        CHECK(txp_check_tx_cal(1, 1, &s, f[k], (txp_mode_t)m, &sel, &pa) == TXP_REFUSED_BOARD_UNKNOWN && pa == 0x5A);
                        CHECK(txp_check_tx_cal(1, 0, &s, f[k], (txp_mode_t)m, &sel, &pa) == TXP_REFUSED_BOARD_UNKNOWN && pa == 0x5A);
                    }
        }
    CHECK(txp_check_tx_cal(1, 1, NULL, 14100000u, TXP_MODE_CW, NULL, NULL) == TXP_REFUSED_BOARD_UNKNOWN);
    /* the board named while keyed counts as a change, so the check is asked again */
    const txp_settings_t a = on(6, 2, 0), b = on(6, 1, 0), c = on(5, 2, 0);
    CHECK(txp_settings_same(&a, &a) && !txp_settings_same(&a, &b) && !txp_settings_same(&a, &c));
}

int main(void)
{
    t_real_table();
    t_picked();
    t_own_edges();
    t_no_row();
    printf("txbound: %d checks, %d failures\n", checks, fails);
    return fails != 0;
}
