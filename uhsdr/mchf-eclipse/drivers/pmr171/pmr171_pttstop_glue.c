/* SPDX-License-Identifier: GPL-3.0-or-later
 * The operator's PTT stops what the radio sends by itself: pmr171_pttstop_glue.h.
 *
 * The PTT's interrupt used to set only ts.ptt_req, which the PTT handler clears while TX is on, before any
 * sender's tick could see it: a frame on the air went on, and between frames the press keyed the radio itself.
 * Now the interrupt asks here first. While any sender has a send in hand the press is its stop: the whole send
 * ends, its TX request goes, and this press keys nothing. "Taken" lasts until the PTT has been up for
 * PTTSTOP_UP_MS and no send is left; meanwhile the PTT reads as up everywhere (Pmr171PttPin_Held), so the CW key
 * and the release poll don't see it, and the PTT handler drops any TX request but CAT's and a link's, and asks TX
 * off each pass until it is: a press inside the send's own key-up comes before TX is on.
 *
 * A carrier (TUNE, the tuner's tune, the SWR sweep) ends the same way: the press that stops it is taken, so the
 * contact's bounce, or letting go, can't key the mic after it. The tuner and the sweep end at their own next tick, TUNE
 * here, whoever started it.
 *
 * A held PTT whose contact opens for less than the PTT's release time is still the same press, not a stop: a picture
 * goes out on a held PTT.
 *
 * CAT's and a link's PTT don't come here: they stop a send and take TX over, as before. So does a paddle in the
 * CW modes.
 */
#include "uhsdr_board.h"
#include "radio_management.h"
#include "pmr171_pttstop_glue.h"

#if defined(PMR171_RX_ONLY) || !defined(PMR171_CAT)   /* no automatic sender in these images */
_Bool Pmr171PttStop_Press(void) { return 0; }
void  Pmr171PttStop_OtherKey(void) {}
_Bool Pmr171PttStop_Taken(void) { return 0; }
_Bool Pmr171PttStop_Drops(void) { return 0; }
const char *Pmr171PttStop_Note(void) { return 0; }
void  Pmr171PttStop_Tick(uint32_t ms) { (void)ms; }
#else
#include "cat_driver.h"
#include "pmr171_oproto_glue.h"
#include "pmr171_keyer_glue.h"
#include "pmr171_pttpin_glue.h"
#include "pmr171_tuner_glue.h"
#include "pmr171_swrsweep_glue.h"

static volatile uint8_t taken;
static volatile uint32_t up_ms;          /* the PTT was last down, or pressed */
static volatile uint32_t sent_ms;        /* a send was last in hand */
static volatile uint8_t sent;            /* sent_ms holds one */
static volatile uint8_t held;            /* the wired PTT, until the main loop has seen it up for its release time */
static volatile uint32_t down_ms;        /* it was last seen down */
static volatile uint32_t open_ms;        /* the pass that first saw it up since */
static volatile uint8_t open;

static _Bool carrier(void) { return ts.tune || Pmr171Tuner_Busy() || Pmr171SwrSweep_Running(); }

static _Bool sending(void)
{
    return carrier() || Pmr171Ft8_Sending() || Pmr171Js8_Sending() || Pmr171Aprs_Sending() || Pmr171Olivia_Sending()
        || Pmr171CwText_Sending() || Pmr171Keyer_Sending() || Pmr171Acall_Sending() || Pmr171Sstv_Sending();
}

static _Bool link_tx(void) { return CatDriver_CatPttActive() || Pmr171Oproto_PttActive(); }

void Pmr171PttStop_OtherKey(void) { held = 0; }

_Bool Pmr171PttStop_Press(void)
{
    const uint32_t now = HAL_GetTick();
    const _Bool down = Pmr171PttPin_Raw(PTTPIN_LINE_PTT);
    const _Bool same = held && down;     /* the contact opened and closed: the press it was */
    if (down) {
        held = 1;
        down_ms = now;
        open = 0;
    }
    if (!taken && (same || (!sending() && !(sent && now - sent_ms < PTTSTOP_AFTER_MS))))
        return 0;
    up_ms = now;
    taken = 1;                           /* FT8, FT4, JS8 and APRS end at their next tick */
    Pmr171CwText_PttStop();
    Pmr171Olivia_PttStop();
    Pmr171Keyer_PttPress();
    Pmr171Acall_PttStop();
    Pmr171Sstv_PttStop();
    if (ts.txrx_mode != TRX_MODE_TX && !link_tx())
        ts.ptt_req = 0;                  /* the send's own TX request, not yet taken or held for the tuner */
    return 1;
}

_Bool Pmr171PttStop_Taken(void) { return taken != 0; }
_Bool Pmr171PttStop_Drops(void) { return taken != 0 && !link_tx(); }
const char *Pmr171PttStop_Note(void) { return taken ? "stopped: let go, then press to talk" : 0; }

void Pmr171PttStop_Tick(uint32_t ms)
{
    if (taken && ts.tune && !Pmr171Tuner_Busy() && !Pmr171SwrSweep_Running())
        ts.tune = RadioManagement_Tune(false);   /* TUNE: the panel's DOT hold, or UHSDR's own */
    const _Bool on = sending();
    if (on) {
        sent_ms = ms;
        sent = 1;
    } else if (sent && ms - sent_ms >= PTTSTOP_AFTER_MS)
        sent = 0;
    const _Bool off = ts.txrx_mode != TRX_MODE_TX || link_tx();
    const uint32_t primask = __get_PRIMASK();
    __disable_irq();                     /* a press between the check and the end is a new one */
    if (Pmr171PttPin_Raw(PTTPIN_LINE_PTT)) {
        down_ms = ms;
        up_ms = ms;
        open = 0;
    } else {
        if (!open) {                     /* one sight of it up can be a flicker, however long the pass before */
            open = 1;
            open_ms = ms;
        }
        if (ms - open_ms >= PTTSTOP_HELD_MS && (int32_t)(ms - down_ms) >= (int32_t)PTTSTOP_HELD_MS)
            held = 0;
        if ((int32_t)(ms - up_ms) >= (int32_t)PTTSTOP_UP_MS && !on && off)
            taken = 0;
    }
    __set_PRIMASK(primask);
}
#endif
