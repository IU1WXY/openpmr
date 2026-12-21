/* SPDX-License-Identifier: GPL-3.0-or-later
 * chan-txoff (review-251 F1): RadioManagement_ChangeFrequency's keyed move, cut from the fork's
 * radio_management.c (tools/txmove_cut.awk), with its calls stubbed. A channel step while keyed
 * onto a channel whose TX row is off must unkey; the step stands, so RX comes back on that channel.
 */
#define PMR171_CAT 1
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "txpolicy.h"
#include "txrefuse.h"

enum { TRX_MODE_RX, TRX_MODE_TX };
static struct { uint8_t dmod_mode, txrx_mode; bool ptt_req, tune, tx_stop_req; } ts;
static struct { uint32_t tune_new, tune_old; } df;
static txp_result_t pol;
static bool sw_ref, car_ref, chan_off, split, possible;
static int drops, refused, to_rx, fails;

static txp_result_t Pmr171TxPolicy_Check(uint32_t hz, uint8_t m) { (void)hz; (void)m; return pol; }
static bool Pmr171TxSwitch_MoveRefused(uint32_t hz) { (void)hz; return sw_ref; }
static bool Pmr171TxCarrier_MoveRefused(uint32_t hz) { (void)hz; return car_ref; }
static int Pmr171ChanUi_TxOff(void) { return chan_off; }
static void CatDriver_DropPtt(void) { drops++; }
static void Pmr171Oproto_TxRefused(uint8_t r) { (void)r; refused++; }
static int noted = -1;
static void Pmr171TxRefuse_Note(uint8_t r) { noted = r; }
static bool RadioManagement_Tune(bool t) { (void)t; return false; }
static bool RadioManagement_SwitchTxRx_Possible(void) { return possible; }
static void RadioManagement_SwitchTxRx(uint8_t m, bool t) { (void)t; ts.txrx_mode = m; to_rx++; }
static bool is_splitmode(void) { return split; }

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

/* true: the move was refused and TX ends; false: the keyed move goes on to the relay rule */
static bool keyed_move(uint32_t dial_freq)
{
    bool why_policy = false;
#include FRAG
    (void)why_policy;
    return false;
}

static void setup(void)
{
    ts.txrx_mode = TRX_MODE_TX; ts.ptt_req = true; ts.tune = false; ts.tx_stop_req = false; ts.dmod_mode = 0;
    df.tune_old = df.tune_new = 145500000u;
    pol = TXP_OK; sw_ref = car_ref = chan_off = split = false; possible = true;
    drops = refused = to_rx = 0;
}

int main(void)
{
    setup();                                    /* keyed onto a channel with TX on: the move goes on */
    CHECK(!keyed_move(146520000u) && ts.ptt_req && ts.txrx_mode == TRX_MODE_TX && to_rx == 0);
    setup(); chan_off = true;                   /* F1: onto a channel with TX off: unkeyed, the step stands */
    CHECK(keyed_move(146520000u));
    CHECK(!ts.ptt_req && drops == 1 && refused == 0 && to_rx == 1 && ts.txrx_mode == TRX_MODE_RX);
    CHECK(df.tune_new == 146520000u);
    setup(); chan_off = true; possible = false; /* can't switch this pass: the stop is asked for */
    CHECK(keyed_move(146520000u) && ts.tx_stop_req && !ts.ptt_req && to_rx == 0);
    setup(); chan_off = true; pol = TXP_REFUSED_TX_LOCK;   /* the policy's refusal first, its reason sent */
    CHECK(keyed_move(146520000u) && refused == 1 && !ts.ptt_req && df.tune_new == 145500000u);
    /* review-251b R4: the chan_off unkey says why: 63 to the links, the refusal's text on screen */
    setup(); chan_off = true; noted = -1;
    CHECK(keyed_move(146520000u) && noted == TXR_CHAN_TX_OFF && txr_wire((txr_reason_t)noted) == 63);
    setup(); noted = -1; pol = TXP_REFUSED_TX_LOCK;   /* the policy's refusal: sent as before, not noted here */
    CHECK(keyed_move(146520000u) && noted == -1);
    printf("test_txmove: %s (%d failed)\n", fails ? "FAIL" : "ok", fails);
    return fails != 0;
}
