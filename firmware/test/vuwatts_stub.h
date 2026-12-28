/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host stand-in for the tx-carrier glue's watts on 2 m and 70 cm (vu-watts), for the tests that cut the watts code out of
 * the calibration glue: 2 m 2 to 3.5 W by 0.5 W, 70 cm one power, 3.9 W, both bands' top 5 W, as test_txc_glue finds them.
 * vu_keys 0, as it starts and as it ships: neither band is keyed, so neither has watts. */
#ifndef VUWATTS_STUB_H
#define VUWATTS_STUB_H
#include <stdint.h>
#define VUW_FN __attribute__((unused)) static
static int vu_keys;
uint16_t pmr171_vu_w;
uint8_t pmr171_vu_chan;
uint8_t RadioManagement_PowerStepUse(uint8_t set);
VUW_FN int Pmr171TxCarrier_VuBand(uint32_t hz) { return !vu_keys || hz < 118000000u ? -1 : hz > 300000000u; }
VUW_FN uint16_t Pmr171TxCarrier_VuTop(uint32_t hz) { return Pmr171TxCarrier_VuBand(hz) < 0 ? 0u : 50u; }
VUW_FN uint16_t Pmr171TxCarrier_VuStop(uint32_t hz, int narrow, uint16_t dw, int dir)
{
    const int b = Pmr171TxCarrier_VuBand(hz);
    (void)narrow;
    if (b < 0) return 0u;
    if (b == 1) return (dir > 0 ? dw < 39u : dw > 39u) ? 39u : 0u;
    if (dir > 0) return dw >= 35u ? 0u : dw < 20u ? 20u : (uint16_t)(dw / 5u * 5u + 5u);
    return dw <= 20u ? 0u : dw > 35u ? 35u : (uint16_t)((dw - 1u) / 5u * 5u);
}
VUW_FN uint16_t Pmr171TxCarrier_VuFit(uint32_t hz, int narrow, uint16_t dw)
{
    const int b = Pmr171TxCarrier_VuBand(hz);
    (void)narrow;
    return b < 0 ? 0u : b == 1 ? 39u : dw < 20u ? 20u : dw > 35u ? 35u : dw;
}
VUW_FN float Pmr171TxCarrier_VuW(uint32_t hz, uint8_t step, int *raised)    /* 1 to 5 W over steps 1 to 25, 2 W at least */
{
    const float w = 1.0f + (float)(step - 1) / 6.0f;
    *raised = w < 2.0f;
    return Pmr171TxCarrier_VuBand(hz) < 0 ? 0.0f : w < 2.0f ? 2.0f : w > 5.0f ? 5.0f : w;
}
#endif
