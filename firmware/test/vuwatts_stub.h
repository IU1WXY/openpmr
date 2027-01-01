/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host stand-in for the tx-carrier glue's power steps on 2 m and 70 cm (vu-steps), for the tests that cut the watts code out of the calibration
 * glue: narrow FM has four a band, sideband fifteen, as test_txc_glue finds them.  vu_keys 0, as it starts and as it ships: neither band is keyed,
 * so neither has steps.  vu_side: sideband now.  chan_on: a channel is applied. */
#ifndef VUWATTS_STUB_H
#define VUWATTS_STUB_H
#include <stdint.h>
#define VUW_FN __attribute__((unused)) static
static int vu_keys, chan_on, vu_side;
uint16_t pmr171_vu_w;
uint8_t pmr171_vu_chan;
uint8_t RadioManagement_PowerStepUse(uint8_t set);
VUW_FN int Pmr171ChanUi_Applied(void) { return chan_on; }
static int vu_is_under;     /* vu-watts-3: 1: the watt limit is under the least that goes out */
VUW_FN int Pmr171TxCarrier_VuUnder(uint32_t hz) { return hz < 118000000u ? 0 : vu_is_under; }
VUW_FN int Pmr171TxCarrier_VuBand(uint32_t hz) { return !vu_keys || hz < 118000000u ? -1 : hz > 300000000u; }
VUW_FN uint16_t vu_step_of(uint32_t hz, int narrow, unsigned k, unsigned *n)
{
    static const uint8_t side[2][15] = { { 1u, 5u, 10u, 15u, 20u, 25u, 30u, 40u, 50u, 60u, 70u, 80u, 90u, 100u, 110u }, { 1u, 5u, 10u, 15u, 20u, 25u, 30u, 35u, 40u, 45u, 50u, 55u, 60u, 65u, 70u } };
    static const uint16_t fm[3][4] = { { 1u, 33u, 86u, 104u }, { 21u, 39u, 57u, 69u }, { 55u, 58u, 62u, 66u } };     /* the last from 430 to 435 MHz */
    const int b = Pmr171TxCarrier_VuBand(hz), f = narrow < 0 ? !vu_side : narrow;
    *n = b < 0 ? 0u : f ? 4u : 15u;
    return k < 1u || k > *n ? 0u : f ? fm[b == 1 && hz < 435000000u ? 2 : b][k - 1u] : side[b][k - 1u];
}
VUW_FN uint8_t Pmr171TxCarrier_VuStep(uint32_t hz, int narrow, uint16_t dw, uint8_t *n)
{
    unsigned all, k = 1u;
    (void)vu_step_of(hz, narrow, 1u, &all);
    *n = (uint8_t)all;
    while (k < all && vu_step_of(hz, narrow, k + 1u, &all) <= dw) k++;
    return all ? (uint8_t)k : 0u;
}
VUW_FN uint16_t Pmr171TxCarrier_VuFit(uint32_t hz, int narrow, uint16_t dw)
{
    uint8_t n;
    unsigned all;
    return vu_step_of(hz, narrow, Pmr171TxCarrier_VuStep(hz, narrow, dw, &n), &all);
}
VUW_FN uint16_t Pmr171TxCarrier_VuStop(uint32_t hz, int narrow, uint16_t dw, int dir)
{
    unsigned all;
    uint16_t got = 0u;
    (void)vu_step_of(hz, narrow, 1u, &all);
    for (unsigned k = 1u; k <= all; k++) {
        const uint16_t s = vu_step_of(hz, narrow, k, &all);
        if (dir > 0 && s > dw) return s;
        if (dir < 0 && s < dw) got = s;
    }
    return got;
}
VUW_FN uint16_t Pmr171TxCarrier_VuTop(uint32_t hz) { return Pmr171TxCarrier_VuStop(hz, -1, 0xFFFFu, -1); }
#endif
