/* SPDX-License-Identifier: GPL-3.0-or-later
 * test_pttover's TX lock and TX timer: the radio's own checks (txpolicy.c, txprotect.c), built apart from its stand-ins. */
#include "txpolicy.h"
#include "txprotect.h"
#include "txp_pmr171.h"
int guard_refuses(int lock, int cw);
void guard_timer_start(void);
int guard_timer(int keyed, int asked);

/* a key-up on 7.030 MHz: 0 allowed, 1 the TX lock's refusal, 2 another */
int guard_refuses(int lock, int cw)
{
    const uint32_t hz = 7030000u;
    txp_settings_t s;
    txp_sel_t sel = { 0, 0 };
    uint8_t pa = 0;
    txp_pmr171_default(&s);
    (void)txp_set_tx_lock(&s, lock != 0);
    for (size_t i = 0; i < txp_hw_bound_count; i++)
        if (hz >= txp_hw_bound[i].lo_hz && hz <= txp_hw_bound[i].hi_hz) {
            while (!(txp_hw_path[i].bpf >> sel.bpf_entry & 1u)) sel.bpf_entry++;
            while (!(txp_hw_path[i].lpf >> sel.lpf & 1u)) sel.lpf++;
            break;
        }
    const txp_result_t r = txp_check_tx_cal(1, 1, &s, hz, cw ? TXP_MODE_CW : TXP_MODE_DIGI, &sel, &pa);
    return r == TXP_OK ? 0 : r == TXP_REFUSED_TX_LOCK ? 1 : 2;
}

static txpr_t p;
static uint32_t clk;
void guard_timer_start(void) { txpr_init(&p, TXPR_PMR171, TXPR_ANY_VARIANT); }
/* 10 ms with the timer at its shortest, 40 s, and every reading good: 0 goes on, 1 the timer ends TX, 2 something else does */
int guard_timer(int keyed, int asked)
{
    const txpr_in_t in = { .keyed = keyed != 0, .key_req = asked != 0, .temp_known = 1, .temp_c = 30, .bat_known = 1, .bat_10mv = 1380,
                           .freq_hz = 7030000u, .swr_threshold = 3, .tot_s = TXPR_TOT_MIN, .temp_limit_c = 70, .dt_ms = 10,
                           .watt_w = TXPR_WATT_HF_DEFAULT, .swr_fwd_w = 1.0f, .clock = ++clk, .swr_new = clk % 5u == 0u, .swr = 1.0f };
    txpr_out_t out;
    txpr_tick(&p, &in, &out);
    return !out.unkey ? 0 : p.latch == TXPR_TOT ? 1 : 2;
}
