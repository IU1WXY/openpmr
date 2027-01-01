/* SPDX-License-Identifier: GPL-3.0-or-later
 * vu-try: the switch for transmit on 2 m and 70 cm.  vu_try_on is what the drive rows, the confirm bits, the refusals and the
 * protection's own V/UHF rules ask, all the way through a key-up: cleared while one is out, it would take those rules away from a
 * carrier that is still there.  So it changes in receive only, and turned off during such a key-up it ends that first.
 * Nothing else writes it. */
#include "uhsdr_board.h"
#include "radio_management.h"
#include "vu_open.h"
#include "pmr171_txswitch_glue.h"
#include "pmr171_vutry_glue.h"
#ifdef PMR171_CAT
#include "cat_driver.h"
#include "pmr171_cat_glue.h"

extern uint16_t pmr171_vu_w;     /* pmr171_eepromcal_glue.h */
#endif

uint8_t pmr171_vu_try, pmr171_vu_full;

/* as the protection's own unkey (pmr171_txprotect_glue.c); one that can't go now is tried again at the next pass */
static void end_key_up(void)
{
    ts.ptt_req = false;
#ifdef PMR171_CAT
    CatDriver_DropPtt();
#endif
    if (ts.tune)
    {
        ts.tune = RadioManagement_Tune(false);
    }
    else if (RadioManagement_SwitchTxRx_Possible())
    {
        RadioManagement_SwitchTxRx(TRX_MODE_RX, false);
    }
}

void Pmr171VuTry_Poll(void)
{
    const uint8_t on = pmr171_vu_try == 1u;
    if (!on)
    {
        pmr171_vu_full = 0u;
    }
    if (pmr171_vu_full == 0u)
    {
        vu_full_on = 0u;        /* vu-full: at once: a key-up at full goes on at On from its next reading (vu_full_at), the stop with it */
    }
    if (vu_try_on == on && vu_full_on == pmr171_vu_full)
    {
        return;
    }
    if (!on && Pmr171TxSwitch_VuOut())
    {
        end_key_up();
    }
    if (ts.txrx_mode == TRX_MODE_RX && !Pmr171TxSwitch_Keyed())
    {
        vu_try_on = on;
        vu_full_on = pmr171_vu_full;
    }
}

void Pmr171VuTry_Set(int v)
{
    pmr171_vu_try = v != 0 ? 1u : 0u;
    if (v == 2 && pmr171_vu_full == 0u)
    {
        pmr171_vu_w = 0u;       /* vu-steps: turned on it means all there is: a figure set for On would hold it to that.  The power control goes down from there */
    }
    pmr171_vu_full = v == 2 ? 1u : 0u;
    Pmr171VuTry_Poll();
}
