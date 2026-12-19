/* SPDX-License-Identifier: GPL-3.0-or-later
 * PMR-171 open firmware: a refused key-up says why (pmr171_txrefuse_glue.h). */
#include "uhsdr_board.h"
#include "pmr171_txrefuse_glue.h"
#ifdef PMR171_CAT
#include "pmr171_oproto_glue.h"
#endif

volatile uint32_t pmr171_txr_count;
volatile uint8_t  pmr171_txr_last;
static volatile uint8_t pending;   /* txr_reason_t, TXR_NONE for none */
static volatile uint8_t fresh;     /* the pending reason is a trip: told even within the quiet time */
static uint8_t  told;              /* the last reason shown and told */
static uint32_t told_ms;

void Pmr171TxRefuse_Note(uint8_t reason)
{
    if (reason == TXR_NONE || reason >= TXR_COUNT)
        return;
    pending = reason;
    pmr171_txr_last = reason;
    pmr171_txr_count++;
}

void Pmr171TxRefuse_Trip(uint8_t txpr_reason)
{
    const txr_reason_t r = txr_from_txpr((txpr_reason_t)txpr_reason);
    if (r == TXR_NONE)
        return;
    if (r == TXR_WATT_HIGH)
        Pmr171TxRefuse_Note(r);        /* power-limit: noted and counted, as before */
    else
        pending = r;                   /* told, not counted */
    fresh = 1;
}

const char *Pmr171TxRefuse_Tick(void)
{
    __disable_irq();
    const uint8_t r = pending;
    pending = TXR_NONE;
    const uint8_t trip = fresh;
    fresh = 0;
    __enable_irq();
    if (r == TXR_NONE)
        return NULL;
    const uint32_t now = HAL_GetTick();
    const int again = !trip && r == told && (uint32_t)(now - told_ms) < PMR171_TXREFUSE_QUIET_MS;
    if (!again)
    {
        told = r;
        told_ms = now;
    }
#ifdef PMR171_CAT
    Pmr171Oproto_TxRefusedAll(txr_wire((txr_reason_t)r), !again);
#endif
    return (!again && txr_screen((txr_reason_t)r)) ? txr_text((txr_reason_t)r) : NULL;
}
