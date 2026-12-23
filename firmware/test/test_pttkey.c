/* SPDX-License-Identifier: GPL-3.0-or-later
 * The PTT handler and the PTT's stop together (pttkey.h), where no sender's own test has them: a picture (SSTV's real
 * step) on a held PTT whose contact opens for a moment, the same in plain voice, a stop asked in the key-up by anyone,
 * TUNE, and what the screen says. Each sender's own key-up is stepped in its own test. */
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include "sstv_send.h"
enum { TRX_MODE_RX, TRX_MODE_TX };
enum { DEMOD_USB, DEMOD_CW };
static struct { uint8_t dmod_mode, txrx_mode; bool ptt_req, tx_stop_req, tune, cw_text_entry; } ts;
static uint32_t now_ms = 5000;
static uint32_t HAL_GetTick(void) { return now_ms; }
static int fails, checks, ky_on;
static int stop_at = -1, stop_again;          /* another's stop this far into the next key-up, then a request */
#define KY_MOMENT(i) do { if ((i) == stop_at) { ts.ptt_req = false; ts.tx_stop_req = true; if (stop_again) ts.ptt_req = true; } } while (0)
static uint8_t t_state;                       /* pmr171_dec_glue.c's lines */
static bool t_keyed, t_gone;
static bool Pmr171Sstv_Sending(void) { return t_state == OPROTO_SSTV_SENDING; }
static void Pmr171Sstv_PttStop(void) { if (t_state == OPROTO_SSTV_SENDING) { t_gone = true; ts.ptt_req = false; ts.tx_stop_req = true; } }
#define KY_SSTV
#include "pttkey.h"
static void sstv_pass(void)
{
    const bool on = ts.txrx_mode == TRX_MODE_TX;
    if (on && (t_state == OPROTO_SSTV_ARMED || t_state == OPROTO_SSTV_SENDING)) t_keyed = true;
    t_state = sstv_send_step(t_state, t_keyed, false, on, t_gone, 1000);
    if (!on) t_keyed = false;
}
static void fresh(uint8_t state)
{
    ky_clean(sstv_pass);
    ts.tune = false;
    ts.txrx_mode = TRX_MODE_RX;
    t_state = state;
    t_keyed = t_gone = false;
}
int main(void)
{
    ky_on = 1;
    /* a held PTT opens for ms, twice in a row, at once and after 30 s: under 20 ms it's still held, in a picture and in voice */
    static const uint32_t after[] = { 60, 1000, 30000 };
    for (int pic = 0; pic < 2; pic++) for (unsigned a = 0; a < 3; a++) for (unsigned open = 1; open < 20; open++) {
        fresh(pic ? OPROTO_SSTV_ARMED : OPROTO_SSTV_IDLE);
        ky_edge();
        KY_CHECK(!ky_took, "nothing sent: the PTT keys");
        ky_run(after[a]);
        const int ups = ky_ups;
        for (int twice = 0; twice < 2; twice++) {
            ky_line = false;
            ky_run(open);
            ky_edge();
            KY_CHECK(!ky_took && !ky_taken(), "open %u ms: a stop", open);
            ky_run(40);
        }
        ky_run(500);
        KY_CHECK(ts.txrx_mode == TRX_MODE_TX && ky_ups == ups && (!pic || t_state == OPROTO_SSTV_SENDING), "open %u ms after %u: TX %d, picture %u", open, after[a], ts.txrx_mode, t_state);
        ky_line = false;
        ky_run(100);
        KY_CHECK(ts.txrx_mode == TRX_MODE_RX && !ky_taken(), "let go: RX");
    }
    /* the main loop stuck for 200 ms meanwhile (a flash write): still held */
    fresh(OPROTO_SSTV_ARMED);
    ky_edge();
    ky_run(5000);
    now_ms += 100; ky_line = false; now_ms++; ky_edge(); now_ms += 100;
    ky_run(300);
    KY_CHECK(ts.txrx_mode == TRX_MODE_TX && t_state == OPROTO_SSTV_SENDING, "a slow pass: the picture goes on");
    /* let go and pressed again: the picture ended with its TX, the press is a new one */
    fresh(OPROTO_SSTV_ARMED);
    ky_edge(); ky_run(2000); ky_line = false; ky_run(400); ky_edge(); ky_run(100);
    KY_CHECK(!ky_took && ts.txrx_mode == TRX_MODE_TX && t_state == OPROTO_SSTV_STOPPED, "let go for 400 ms: pressed again, it keys");
    /* a picture on CAT's PTT: the press ends the picture, and TX is CAT's */
    fresh(OPROTO_SSTV_ARMED);
    ky_cat = true; ts.ptt_req = true; ky_run(1000);
    KY_CHECK(t_state == OPROTO_SSTV_SENDING, "CAT's PTT sends it");
    ky_edge(); ky_run(300);
    KY_CHECK(ky_took && t_state == OPROTO_SSTV_STOPPED && ts.txrx_mode == TRX_MODE_TX, "the press ends the picture, CAT holds TX");
    KY_CHECK(ky_note() != NULL, "said while the press is held");
    ky_cat = false; ky_run(100);
    KY_CHECK(ts.txrx_mode == TRX_MODE_RX, "RX once CAT lets go, the press still held");
    ky_run(3000);
    KY_CHECK(ky_note() != NULL && !strcmp(ky_note(), "stopped: let go, then press to talk"), "said as long as it's held");
    ky_line = false; ky_run(100);
    KY_CHECK(ky_note() == NULL, "let go: not said");
    ky_edge(); ky_run(100);
    KY_CHECK(!ky_took && ky_note() == NULL && ts.txrx_mode == TRX_MODE_TX, "pressed again: it talks, and nothing is said");
    /* TUNE after a stop, the PTT let go: the next press is TUNE's own stop, not swallowed */
    fresh(OPROTO_SSTV_ARMED);
    ky_cat = true; ts.ptt_req = true; ky_run(500); ky_edge(); ky_run(50); ky_cat = false; ky_run(50);
    ts.tune = true; ts.txrx_mode = TRX_MODE_TX; ky_line = false; ky_run(200);
    KY_CHECK(!ky_taken(), "TUNE's carrier doesn't hold the press");
    /* a stop asked by anyone inside a key-up, by the request's end: held until TX is off; a request after it wins */
    for (int at = 0; at < KY_KEYUP_MS; at++) for (int again = 0; again < 2; again++) {
        fresh(OPROTO_SSTV_IDLE);
        ky_mode = 1;                             /* RTTY: nothing but a stop ends TX */
        stop_at = at; stop_again = again;
        ts.ptt_req = true;
        ky_run(200);
        KY_CHECK((ts.txrx_mode == TRX_MODE_TX) == (again == 1), "a stop %d ms into the key-up%s: %s", at, again ? ", then a request" : "", ts.txrx_mode == TRX_MODE_TX ? "TX" : "RX");
        stop_at = -1;
        ts.ptt_req = false; ts.tx_stop_req = true; ky_run(50);
        ky_mode = 0;
    }
    /* one asked before the request is cancelled by it, as before */
    fresh(OPROTO_SSTV_IDLE);
    ky_mode = 1; ts.tx_stop_req = true; ts.ptt_req = true; ky_run(200);
    KY_CHECK(ts.txrx_mode == TRX_MODE_TX, "a stop before the request: cancelled");
    printf("test_pttkey: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
