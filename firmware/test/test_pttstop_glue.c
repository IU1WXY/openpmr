/* SPDX-License-Identifier: GPL-3.0-or-later
 * The operator's PTT stops what the radio sends by itself: pmr171_pttstop_glue.c and pmr171_pttpin_glue.c whole,
 * the PTT handler's gate cut out of radio_management.c (the Makefile), eight senders of one flag each. What each
 * real sender does with the stop is in its own glue's test. */
#include <stdio.h>
#include "uhsdr_board.h"
#include "radio_management.h"
#include "pmr171_pttpin_glue.h"
#include "pmr171_pttstop_glue.h"
#include "pmr171_rfpath_glue.h"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
struct stub_ts ts;
GPIO_TypeDef stub_gpio[9];
static uint32_t now_ms = 1000;
static int asks, presses, dahs, keyups, stops[8], cat, link_ptt;
static bool send[8];
static const char *const name[8] = { "FT8", "JS8", "APRS", "Olivia", "CW text", "voice keyer", "A-CALL", "SSTV" };
uint8_t pmr171_rfpath_model;
uint32_t HAL_GetTick(void) { return now_ms; }
void HAL_GPIO_EXTI_IRQHandler(uint16_t pin) { Pmr171PttPin_Exti(pin); }
bool is_demod_rtty(void) { return false; }
bool is_demod_psk(void) { return false; }
bool RadioManagement_IsTxDisabledBy(uint8_t by) { (void)by; return false; }
void RadioManagement_Request_TxOnLine(void) { asks++; ts.ptt_req = true; }
void RadioManagement_Request_TxOnPaddle(void) { asks++; ts.ptt_req = true; }
void RadioManagement_Request_TxOff(void) { ts.ptt_req = false; ts.txrx_mode = TRX_MODE_RX; }
bool CatDriver_CatPttActive(void) { return cat != 0; }
int Pmr171Oproto_PttActive(void) { return link_ptt; }
void CwGen_DahIRQ(void) { dahs++; }
void CwGen_PaddleTap(bool dah_line) { (void)dah_line; }
void CwGen_DitIRQ(void) { }
/* the mic's edge landing inside a press: at once if its interrupt may run, else when the mask goes */
uint32_t stub_irq_prio;
static uint32_t basepri;
static bool mic_in_press, mic_waits;
static int depth, nested;
static void mic_edge(void)
{
    if (basepri && (basepri >> (8 - __NVIC_PRIO_BITS)) <= stub_irq_prio) { mic_waits = true; return; }
    stub_gpio[6].IDR &= ~GPIO_PIN_10;
    Pmr171PttPin_Exti(GPIO_PIN_10);
}
uint32_t __get_BASEPRI(void) { return basepri; }
void __set_BASEPRI(uint32_t x)
{
    basepri = x;
    if (!x && mic_waits) { mic_waits = false; mic_edge(); }
}
static void inside(void)                /* somewhere inside a press's work */
{
    if (depth++) nested++;
    if (mic_in_press) { mic_in_press = false; mic_edge(); }
    depth--;
}
void Pmr171Ptt_Press(void) { presses++; inside(); }
void CwGen_KeyAsked(void) { }
int Pmr171Tuner_Busy(void);
int Pmr171Tuner_Busy(void) { return 0; }
int Pmr171SwrSweep_Running(void);
int Pmr171SwrSweep_Running(void) { return 0; }
bool RadioManagement_Tune(bool on) { return on; }
void RadioManagement_Request_TxOnCat(void) { asks++; ts.ptt_req = true; }
void CatDriver_DropPtt(void);
void CatDriver_DropPtt(void) { cat = 0; }
void Pmr171TxRefuse_Note(int why);
void Pmr171TxRefuse_Note(int why) { (void)why; }
bool Pmr171Tuner_CwHeld(void);
bool Pmr171Tuner_CwHeld(void) { return false; }
bool Pmr171SwrSweep_CwHeld(void);
bool Pmr171SwrSweep_CwHeld(void) { return false; }
_Bool Pmr171Ft8_Sending(void) { return send[0]; }
_Bool Pmr171Js8_Sending(void) { return send[1]; }
_Bool Pmr171Aprs_Sending(void) { return send[2]; }
_Bool Pmr171Olivia_Sending(void) { return send[3]; }
_Bool Pmr171CwText_Sending(void) { return send[4]; }
_Bool Pmr171Keyer_Sending(void) { return send[5]; }
_Bool Pmr171Acall_Sending(void) { return send[6]; }
_Bool Pmr171Sstv_Sending(void) { return send[7]; }
void Pmr171Olivia_PttStop(void) { stops[3]++; }
void Pmr171CwText_PttStop(void) { stops[4]++; inside(); }
void Pmr171Keyer_PttPress(void) { stops[5]++; }
void Pmr171Acall_PttStop(void) { stops[6]++; }
void Pmr171Sstv_PttStop(void) { stops[7]++; }

static void line(bool down)             /* the mic PTT, PG10, and its falling edge's interrupt */
{
    if (down) { stub_gpio[6].IDR &= ~GPIO_PIN_10; Pmr171PttPin_Exti(GPIO_PIN_10); }
    else stub_gpio[6].IDR |= GPIO_PIN_10;
}
static bool panel;                      /* the front panel's PTT key (#213), read by the key scan every 10 ms */
static bool held(void) { return Pmr171PttPin_Held(PTTPIN_LINE_PTT); }
static void gate(void)
{
#include GATE
}
static int sender = -1;                 /* the sender under test: its tick ends it once the press is taken */
static void pass(int ms)
{
    for (int k = 0; k < ms; k += 10) {
        Pmr171PttPin_Panel(panel, 10);
        gate();
        if (ts.ptt_req) { ts.ptt_req = false; if (ts.txrx_mode == TRX_MODE_RX) keyups++; ts.txrx_mode = TRX_MODE_TX; }
        else if (!held() && !cat && !link_ptt && !(sender >= 0 && send[sender])) ts.txrx_mode = TRX_MODE_RX;
        if (sender >= 0 && send[sender] && Pmr171PttStop_Taken()) { send[sender] = false; RadioManagement_Request_TxOff(); }
        Pmr171PttStop_Tick(now_ms);
        now_ms += 10;
    }
}
static void fresh(int s, bool on, bool tx)
{
    line(false);
    panel = false;
    sender = s;
    if (s >= 0) send[s] = false;
    cat = link_ptt = 0;
    pass(400);
    asks = presses = dahs = keyups = 0;
    ts.txrx_mode = tx ? TRX_MODE_TX : TRX_MODE_RX;
    ts.ptt_req = false;
    if (s >= 0) send[s] = on;
    pass(20);
    asks = keyups = 0;
}

/* a send that any panel key ends (FT8, JS8, Olivia, APRS, a KEYER clip: Pmr171Keys_Physical, seen a debounce before the PTT
 * key's press), with a switch to receive of sw ms, no key scan in it: the PTT key's press is still that send's stop */
#include "keys.h"
static uint32_t km_phys;
uint32_t Pmr171Keys_Physical(void);
#include PHYS
static void key_ends_send(int s, uint32_t sw)
{
    fresh(s, true, true);
    uint32_t last = now_ms - 10;
    for (int k = 0; k < 80; k++, now_ms += 10) {
        const bool down = k < 60;
        km_phys = down ? 1ul << KEY_PTT : 0u;
        Pmr171PttPin_Panel(down, (uint16_t)(now_ms - last));
        last = now_ms;
        if (send[s] && (Pmr171PttStop_Taken() || Pmr171Keys_Physical() != 0u)) { send[s] = false; RadioManagement_Request_TxOff(); now_ms += sw; }
        gate();
        if (ts.ptt_req) { ts.ptt_req = false; keyups++; ts.txrx_mode = TRX_MODE_TX; }
        Pmr171PttStop_Tick(now_ms);
    }
    CHECK(!send[s] && asks == 0 && keyups == 0 && ts.txrx_mode == TRX_MODE_RX, "panel, %s, %u ms to receive: the press that ended it keys nothing (asks %d, key-ups %d)", name[s], (unsigned)sw, asks, keyups);
    km_phys = 1ul << KEY_BAND;
    CHECK(Pmr171Keys_Physical() != 0u, "another panel key still ends it");
    km_phys = 0;
}

int main(void)
{
    for (int i = 0; i < 9; i++) stub_gpio[i].IDR = 0xFFFFu;
    pmr171_rfpath_model = PTTPIN_PMR171;
    Pmr171PttPin_Init();
    line(true);
    CHECK(held() && asks == 1 && presses == 1, "nothing sent: the PTT keys (asks %d, presses %d); model row found", asks, presses);
    for (int s = 0; s < 8; s++) {
        for (int st = 0; st < 3; st++) {            /* on the air, between frames or waiting, its key-up asked */
            fresh(s, true, st == 0);
            if (st == 2) ts.ptt_req = true;
            line(true);
            CHECK(!ts.ptt_req && asks == 0 && presses == 0 && !held(), "%s %d: the press is taken, no request left", name[s], st);
            pass(10);
            CHECK(!send[s] && ts.txrx_mode == TRX_MODE_RX && keyups == 0, "%s %d: stopped at once, in RX", name[s], st);
            line(true); line(true);                 /* the contact bounces */
            pass(3000);
            CHECK(asks == 0 && keyups == 0 && !held() && Pmr171PttStop_Taken(), "%s %d: held 3 s, keys nothing", name[s], st);
            line(false); pass(20); line(true); line(false);    /* and at the release */
            pass(30);
            CHECK(asks == 0 && Pmr171PttStop_Taken(), "%s %d: the release's bounce keys nothing", name[s], st);
            pass(60);
            CHECK(!Pmr171PttStop_Taken(), "%s %d: let go", name[s], st);
            pass(200);
            line(true); pass(10);
            CHECK(asks == 1 && keyups == 1 && held() && ts.txrx_mode == TRX_MODE_TX, "%s %d: pressed again, it keys", name[s], st);
        }
    }
    /* a send started while the PTT is still held after a stop, or asked for by VOX: dropped by the handler's gate */
    fresh(0, true, true);
    line(true); pass(50);
    ts.ptt_req = true; pass(10);
    CHECK(keyups == 0 && ts.txrx_mode == TRX_MODE_RX, "a TX request while the stopping press is held keys nothing");
    /* CAT's and a link's own PTT still key then */
    cat = 1; ts.ptt_req = true; pass(10);
    CHECK(keyups == 1 && ts.txrx_mode == TRX_MODE_TX, "CAT's PTT keys");
    fresh(0, true, true);
    line(true); pass(50);
    link_ptt = 1; ts.ptt_req = true; pass(10);
    CHECK(keyups == 1, "a link's PTT keys");
    /* a press just after a send's last frame was its stop; one later keys */
    fresh(1, true, true); send[1] = false; ts.txrx_mode = TRX_MODE_RX; pass(100); line(true); pass(10);
    CHECK(asks == 0 && keyups == 0, "100 ms after the end: taken");
    fresh(1, true, true); send[1] = false; ts.txrx_mode = TRX_MODE_RX; pass(200); line(true); pass(10);
    CHECK(asks == 1 && keyups == 1, "200 ms after: keys");
    /* a sender that a press can't end (none is known) never costs the operator the stop itself */
    fresh(3, true, true); sender = -1; line(true); pass(500); line(false); pass(500);
    const int s0 = stops[3];
    line(true);
    CHECK(stops[3] == s0 + 1, "each press asks for the stop again");
    send[3] = false;
    /* a long press-and-release inside one main-loop pass (a flash write): stopped, and it keys nothing after */
    fresh(1, true, true); line(true); now_ms += 300; line(false); now_ms += 300; pass(10);
    CHECK(!send[1] && keyups == 0 && ts.txrx_mode == TRX_MODE_RX, "a press the loop never saw held still stops the send");
    /* CW: the PTT line is the straight key too; the press that stops the text keys no element. A paddle takes over */
    fresh(4, true, true); ts.dmod_mode = DEMOD_CW; line(true);
    CHECK(dahs == 0 && !held(), "CW: no element from the press");
    fresh(4, true, true);
    stub_gpio[2].IDR &= ~GPIO_PIN_2; Pmr171PttPin_Exti(GPIO_PIN_2);
    CHECK(asks == 1 && presses == 1 && dahs == 1, "a paddle in CW takes over as before");
    stub_gpio[2].IDR |= GPIO_PIN_2;
    stub_gpio[2].IDR |= GPIO_PIN_2;
    /* the front panel's PTT key: the same stop */
    ts.dmod_mode = DEMOD_USB; send[4] = false;
    for (int s = 0; s < 8; s++) {
        for (int st = 0; st < 3; st++) {
            fresh(s, true, st == 0);
            if (st == 2) ts.ptt_req = true;
            panel = true;
            if (st == 2) { Pmr171PttPin_Panel(true, 10); now_ms += 10; Pmr171PttPin_Panel(true, 10); now_ms += 10; Pmr171PttPin_Panel(true, 10); }
            else pass(40);
            CHECK(!ts.ptt_req && asks == 0 && presses == 0 && !held() && Pmr171PttStop_Taken(), "panel, %s %d: the press is taken", name[s], st);
            pass(20);
            CHECK(!send[s] && ts.txrx_mode == TRX_MODE_RX, "panel, %s %d: stopped", name[s], st);
            pass(3000);
            CHECK(asks == 0 && keyups == 0 && !held() && Pmr171PttStop_Taken(), "panel, %s %d: held 3 s, keys nothing", name[s], st);
            panel = false; pass(200);
            CHECK(!Pmr171PttStop_Taken(), "panel, %s %d: let go", name[s], st);
            panel = true; pass(40);
            CHECK(asks == 1 && keyups == 1 && held() && ts.txrx_mode == TRX_MODE_TX, "panel, %s %d: pressed again, it keys", name[s], st);
        }
    }
    for (int s = 0; s < 8; s++) for (uint32_t sw = 0; sw < 290; sw += 35) key_ends_send(s, sw);
    /* both held after a stop: letting one go isn't letting go */
    fresh(1, true, true); panel = true; pass(40); line(true); pass(20); panel = false; pass(500);
    CHECK(asks == 0 && Pmr171PttStop_Taken(), "panel up, mic still down: still the stopping press");
    line(false); pass(200);
    CHECK(!Pmr171PttStop_Taken(), "both up");
    /* the mic's edge in the middle of the panel key's press, for a talk press and for a stop: it waits, then runs
     * whole, and TX stays while either is held */
    fresh(-1, false, false); nested = 0; mic_in_press = true; panel = true; pass(40);
    CHECK(!mic_in_press && nested == 0 && presses == 2 && asks == 2 && keyups == 1, "panel and mic at once: one after the other (nested %d, presses %d, asks %d, key-ups %d)", nested, presses, asks, keyups);
    panel = false; pass(500);
    CHECK(held() && ts.txrx_mode == TRX_MODE_TX, "the panel key let go: the mic still holds TX");
    line(false); pass(20);
    CHECK(!held() && ts.txrx_mode == TRX_MODE_RX, "the mic let go too: RX, no release lost");
    fresh(4, true, true); nested = 0; mic_in_press = true; panel = true; pass(60);
    CHECK(!mic_in_press && nested == 0 && asks == 0 && keyups == 0 && !send[4] && Pmr171PttStop_Taken(), "a stop from both at once: stopped, nothing keyed (nested %d, asks %d)", nested, asks);
    CHECK(basepri == 0, "the interrupts are let in again");
    printf("test_pttstop_glue: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
