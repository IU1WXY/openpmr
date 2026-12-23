/* SPDX-License-Identifier: GPL-3.0-or-later
 * page-roll (review-366 H1, M1): what every key does when a flash erase holds the main loop for 2 s, over the fork's own
 * text cut out by the Makefile: radio_management.c's TxStale, requests and HandlePttOnOff, pmr171_pttpin_glue.c's lines
 * and interrupt, cw_gen.c's keyer and straight key, pmr171_keys_glue.c's scan rule. The audio interrupt runs 3 blocks
 * each 2 ms throughout; the main loop passes every 10 ms, but not in the stop. A key pressed or let go in it never
 * starts TX and leaves no element; the next press, made after it, keys and unkeys.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "pttpin.h"
#include "txrefuse.h"
#include "uitime.h"
#include "keys.h"

static int fails;
#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d  %s  [%s]\n", __FILE__, __LINE__, #x, what); fails++; } } while (0)
static const char *what = "";

enum { TRX_MODE_RX, TRX_MODE_TX };
enum { DEMOD_USB, DEMOD_CW };
enum { TXSW_BY_OTHER, TXSW_BY_LINE, TXSW_BY_CAT, TXSW_BY_VOX, TXSW_BY_PADDLE };
enum { CW_KEYER_MODE_IAM_B, CW_KEYER_MODE_IAM_A, CW_KEYER_MODE_STRAIGHT, CW_KEYER_MODE_ULTIMATE };
enum { TX_DISABLE_RXMODE = 1, PSK_MOD_ACTIVE, PSK_MOD_POSTAMBLE, CW };
typedef float float32_t;
static struct { uint8_t txrx_mode, dmod_mode, cw_keyer_mode, cw_rx_delay; volatile bool ptt_req, tx_stop_req; bool tune, cw_text_entry; } ts;
static struct { uint32_t tune_new; } df = { 14050000u };
static uint32_t now_ms, erases;
static bool in_irq, queue_empty = true;
static volatile uint8_t tx_by, keyup_by;
static int keyups, notes, cat_drops;
static uint8_t noted;

static uint32_t HAL_GetTick(void) { return now_ms; }
static uint32_t __get_IPSR(void) { return in_irq; }
static uint32_t __get_PRIMASK(void) { return 0; }
static void __set_PRIMASK(uint32_t v) { (void)v; }
static void __disable_irq(void) {}
static void __enable_irq(void) {}
static uint32_t Pmr171Flash_Erases(void) { return erases; }
static int Pmr171Cat_RxEmpty(void) { return queue_empty; }
static void CatDriver_DropPtt(void) { cat_drops++; }
static void Pmr171TxRefuse_Note(uint8_t r) { notes++; noted = r; }
static bool RadioManagement_FmRefuse(void) { return false; }
static bool RadioManagement_IsTxDisabledBy(int x) { (void)x; return false; }
static int Pmr171TxPolicy_Check(uint32_t f, uint8_t m) { (void)f; (void)m; return TXP_OK; }
static int Pmr171Tuner_CwHeld(void) { return 0; }
static int Pmr171SwrSweep_CwHeld(void) { return 0; }
static int Pmr171ChanUi_KeyUpWait(void) { return 0; }
static int Pmr171Tuner_KeyWaiting(void) { return 0; }
static bool CatDriver_CatPttActive(void) { return false; }
static bool CatDriver_CWKeyPressed(void) { return false; }
static bool Pmr171Vox_Holding(void) { return false; }
static bool Pmr171Ft8_Holding(void) { return false; }
static bool Pmr171Aprs_Holding(void) { return false; }
static int Pmr171Keyer_Holding(void) { return 0; }
static bool is_demod_psk(void) { return false; }
static bool is_demod_rtty(void) { return false; }
static int Psk_Modulator_GetState(void) { return 0; }
static void Psk_Modulator_SetState(int s) { (void)s; }
static void Pmr171Ptt_Press(void) {}
/* typed CW */
static char typed;
static bool DigiModes_TxBufferRemove(uint8_t *c, int m) { (void)m; *c = (uint8_t)typed; typed = 0; return *c != 0; }
static void DigiModes_TxBufferReset(void) { typed = 0; }
static void DigiModes_TxBufferPutChar(char c, int m) { (void)c; (void)m; }
static void DigiModes_TxBufferPutSign(const char *c, int m) { (void)c; (void)m; }

/* ---- the lines: GPIO as the glue reads it */
static bool wire[3];              /* pressed */
static const pttpin_row_t *row;
typedef struct { uint32_t IDR; } GPIO_TypeDef;
static GPIO_TypeDef ports[9];
static GPIO_TypeDef *port_of(uint8_t p) { return p < 9u ? &ports[p] : NULL; }
static uint8_t up = 0xEu;         /* PTT, dah and dit set up */
static void wires(void)
{
    const pttpin_pin_t p[3] = { row->ptt, row->dah, row->dit };
    for (int i = 0; i < 9; i++) ports[i].IDR = 0xFFFFu;
    for (int i = 0; i < 3; i++) if (wire[i]) ports[p[i].port].IDR &= ~(1u << p[i].pin);
}

void RadioManagement_Request_TxOn(void);
void RadioManagement_Request_TxOnLine(void);
void RadioManagement_Request_TxOnPaddle(void);
void RadioManagement_Request_TxOff(void);
bool RadioManagement_TxStale(void);
static bool RadioManagement_IsTxDisabled(void) { return RadioManagement_TxStale(); }
void CwGen_DahIRQ(void);
void CwGen_DitIRQ(void);
void CwGen_DropKeys(void);
void CwGen_KeyUpBreak(void);
void Pmr171Keys_Drop(void);
void Pmr171PttPin_Drop(void);
void Pmr171PttPin_Look(void);
_Bool Pmr171PttPin_Held(pttpin_line_t line);
static bool Board_PttDahLinePressed(void) { return Pmr171PttPin_Held(PTTPIN_LINE_PTT) || Pmr171PttPin_Held(PTTPIN_LINE_DAH); }

#include SK_PIN_C
#define CwGen_DahRequested Board_PttDahLinePressed
static bool CwGen_DitRequested(void) { return Pmr171PttPin_Held(PTTPIN_LINE_DIT); }
static int text_k = -1;
#define CW_TEXT_DOWN (text_k > 0)
#define CW_TEXT_HOLD (text_k >= 0)
static void softdds_runIQ(float32_t *i, float32_t *q, uint32_t n) { (void)i; (void)q; (void)n; }
#include SK_CW_C
static void RadioManagement_SwitchTxRx(uint8_t mode, bool tune_mode);
#include SK_RM_C
static keys_state_t km_state;
static keys_dbl_t km_dbl;
static keys_tap_t km_tap;
static keys_tapscan_t km_tapscan;
static uint8_t km_enc_ready = 1;
static keys_quad_t km_enc;
static volatile uint32_t km_det_ms;
static uint32_t swd_key(uint16_t dt) { (void)dt; return 0; }
#include SK_KEYS_C
/* the dial's count, the radio's own half (a link's turns come from its queue) */
#define USE_DETENTED_VALUE 4
#define ENCODER_RANGE 0xFFFu
static struct { uint32_t dial_detents; } pmr171_linkdiag;
static uint32_t km_enc_count, km_dial_t0;
#undef PMR171_CAT
#include SK_ENC_C

/* the audio interrupt, 1500 blocks a second: as audio_driver.c calls CwGen_Process */
static unsigned carrier, elements;
static bool was_on;
static unsigned switch_ms = 4;     /* the TX switch's own time: 160 for the PMR-171's key-up (txcarrier.h) */
static uint32_t el_t0, el_down, el_gap;   /* a hand on a straight key: elements from el_t0 while el_down is set */
static void line(int l, bool on);
static uint32_t script_e[20];             /* or a text: down at the even ones, up at the odd ones */
static int script_n;
static void hand(void)
{
    if (script_n) {
        int i = 0;
        while (i < script_n && (int32_t)(now_ms - script_e[i]) >= 0) i++;
        if (((i & 1) != 0) != wire[1]) line(1, (i & 1) != 0);
        return;
    }
    if (el_down == 0u) return;
    const bool on = (now_ms - el_t0) % (el_down + el_gap) < el_down;
    if (on != wire[1]) line(1, on);
}
static void audio(unsigned ms)
{
    float32_t i[1], q[1];
    in_irq = true;
    for (unsigned b = 0; b < ms * 3u / 2u; b++) {
        const bool tx = ts.txrx_mode == TRX_MODE_TX;
        bool on = false;
        if (tx || ts.cw_keyer_mode != CW_KEYER_MODE_STRAIGHT)
            on = ts.cw_keyer_mode == CW_KEYER_MODE_STRAIGHT ? CwGen_ProcessStraightKey(i, q, 1) : CwGen_ProcessIambic(i, q, 1);
        on = on && tx;
        carrier += on;
        elements += on && !was_on;
        was_on = on;
    }
    in_irq = false;
}
static void RadioManagement_SwitchTxRx(uint8_t mode, bool tune_mode)
{
    (void)tune_mode;
    if (mode == TRX_MODE_TX) { keyups++; keyup_by = tx_by; tx_by = TXSW_BY_OTHER; }
    for (unsigned t = 4; mode == TRX_MODE_TX && t < switch_ms; t += 2u) { now_ms += 2u; hand(); audio(2); }   /* the switch takes time; the audio interrupt runs on */
    ts.txrx_mode = mode;
    for (unsigned t = 0; t < 4u; t += 2u) { now_ms += 2u; hand(); audio(2); }
}
static void line(int l, bool on)   /* a falling edge interrupts, a rising one doesn't */
{
    const bool fell = on && !wire[l];
    wire[l] = on;
    wires();
    if (fell) {
        const pttpin_pin_t p[3] = { row->ptt, row->dah, row->dit };
        in_irq = true;
        Pmr171PttPin_Exti((uint16_t)(1u << p[l].pin));
        in_irq = false;
    }
}
static void wait_ms(uint32_t ms, bool passes)
{
    for (uint32_t t = 0; t < ms; t += 2u) {
        now_ms += 2u;
        hand();
        audio(2);
        if (passes && t % 10u == 0) RadioManagement_HandlePttOnOff();
    }
}
static void ready(uint8_t mode, uint8_t keyer)
{
    memset(wire, 0, sizeof wire); wires();
    ts.dmod_mode = mode; ts.cw_keyer_mode = keyer; ts.cw_rx_delay = 8;   /* a break of 401 blocks, 267 ms */
    ts.ptt_req = ts.tx_stop_req = false; ts.txrx_mode = TRX_MODE_RX;
    CwGen_DropKeys();
    ps.dit_time = ps.pause_time = 90; ps.dah_time = 270; ps.space_time = 630; ps.space_timer = 0;   /* 20 words a minute */
    queue_empty = true;
    wait_ms(3000, true);
    keyups = notes = 0; carrier = elements = 0; was_on = false;
}

static void lines_in_stop(void)
{
    static const char *const kn[] = { "iambic B", "iambic A", "straight", "ultimatic", "SSB" };
    static const char *const ln[] = { "PTT", "dah or straight key", "dit" };
    static const char *const hn[] = { "tapped", "held past the end", "bounces as let go", "held to the end" };
    for (int k = 0; k < 5; k++) for (int l = 0; l < 3; l++) for (int h = 0; h < 4; h++) {
        char s[80];
        snprintf(s, sizeof s, "%s, %s, %s", kn[k], ln[l], hn[h]);
        what = s;
        ready(k == 4 ? DEMOD_USB : DEMOD_CW, k == 4 ? CW_KEYER_MODE_IAM_B : (uint8_t)k);
        wait_ms(700, false);                               /* the stop */
        line(l, true);
        wait_ms(h == 3 ? 1300 : 60, false);
        if (h == 0) line(l, false);
        if (h == 1 || h == 2) wait_ms(1240, false);
        else if (h == 0) wait_ms(1240, false);
        erases++;
        if (h == 3) { RadioManagement_HandlePttOnOff(); line(l, false); }
        wait_ms(1000, true);
        CHECK(keyups == 0 && carrier == 0 && ts.txrx_mode == TRX_MODE_RX && !ts.ptt_req);
        if (h == 2) for (int b = 0; b < 5; b++) { line(l, false); wait_ms(4, true); line(l, true); wait_ms(4, true); }
        line(l, false);
        wait_ms(1000, true);
        CHECK(keyups == 0 && carrier == 0 && ts.txrx_mode == TRX_MODE_RX && !ts.ptt_req);
        CHECK(ps.cw_state == CW_IDLE && !(ps.port_state & (CW_DIT_L | CW_DAH_L)) && ps.break_timer == 0);   /* nothing latched for later */
        /* a fresh press keys, sends one element and unkeys */
        if (k == 2 && l == 2) continue;                    /* no dit in straight key mode */
        if (k == 4 && l != 0) continue;                    /* the paddle keys CW only */
        line(l, true); wait_ms(50, true); line(l, false);
        CHECK(keyups == 1 && ts.txrx_mode == TRX_MODE_TX);
        wait_ms(1000, true);
        CHECK(keyups == 1 && ts.txrx_mode == TRX_MODE_RX);
        CHECK(k == 4 || elements == 1);
    }
}

static void tap_short(void)   /* H1, with no stop at all: a tap over before TX is up; TX ends by itself */
{
    static const char *const kn[] = { "short tap, iambic B", "short tap, iambic A", "short tap, straight", "short tap, ultimatic" };
    for (int k = 0; k < 4; k++) {
        what = kn[k];
        ready(DEMOD_CW, (uint8_t)k);
        line(1, true);
        line(1, false);                                    /* no audio block and no pass saw it down */
        wait_ms(20, true);
        CHECK(keyups == 1);
        wait_ms(1000, true);
        CHECK(ts.txrx_mode == TRX_MODE_RX);
    }
}

/* review-366-2 M3: a straight key at CW delay 0 with the radio's own key-up time: an element shorter than it is lost,
 * as before, but the one after it is heard, if it comes within the delay (160 ms at the least) of TX coming up; so three of
 * six, not none. fix-366-3: later ones are lost each time, as TX no longer waits 1.1 s for them. The last ends by itself. */
static void straight_short(void)
{
    static const uint16_t el[][2] = { { 120, 120 }, { 60, 60 }, { 100, 300 }, { 150, 1050 } };   /* the last: words of one dit, 8 a minute */
    for (unsigned d = 0; d < 9; d += 8) for (unsigned k = 0; k < 4; k++) {
        char s[80];
        snprintf(s, sizeof s, "straight key, delay %u, %u ms down, %u up", d, el[k][0], el[k][1]);
        what = s;
        ready(DEMOD_CW, CW_KEYER_MODE_STRAIGHT);
        ts.cw_rx_delay = (uint8_t)d;
        switch_ms = 160;
        el_t0 = now_ms + 2u; el_down = el[k][0]; el_gap = el[k][1];
        wait_ms(6u * (el_down + el_gap) - el_gap / 2u, true);
        el_down = 0; line(1, false);
        CHECK(elements >= (el[k][0] + el[k][1] <= 160u + (d ? 267u : 160u) ? 3u : 0u));
        wait_ms(2000, true);
        CHECK(ts.txrx_mode == TRX_MODE_RX);
        const int n = keyups;
        wait_ms(3000, true);
        CHECK(ts.txrx_mode == TRX_MODE_RX && keyups == n);
        switch_ms = 4;
    }
}

/* fix-366-3: how long TX stays up after keying, against master's own code run in this harness (29b681573): the CW delay
 * after the last element heard, to the ms, and as many elements heard. Master never ends a TX whose last element was over
 * before it came up; here that one ends after the CW delay as well, 160 ms (the key-up's own time) at the least. */
static void tails(void)
{
    static const uint8_t wpm[] = { 5, 20, 40 }, dl[] = { 0, 1, 4, 8, 50 };
    static const struct { const char *n; uint8_t u[12]; int8_t heard[2][3]; } T[] = {   /* dits down, up, down; heard at delay 0 and 8 */
        { "E", { 1 }, { { 1, 0, 0 }, { 1, 0, 0 } } },
        { "T", { 3 }, { { 1, 1, 0 }, { 1, 1, 0 } } },
        { "5", { 1, 1, 1, 1, 1, 1, 1, 1, 1 }, { { 5, 2, 1 }, { 5, 4, 2 } } },
        { "EEE", { 1, 3, 1, 3, 1 }, { { 3, 1, 1 }, { 3, 2, 1 } } },
        { "TEST", { 3, 3, 1, 3, 1, 1, 1, 1, 1, 3, 3 }, { { 6, 4, 2 }, { 6, 6, 5 } } },
    };
    for (int k = 0; k < 2; k++) for (unsigned d = 0; d < 5; d++) for (unsigned w = 0; w < 3; w++) for (unsigned t = 0; t < (k ? 2u : 5u); t++) {
        char s[80];
        snprintf(s, sizeof s, "%s, delay %u, %u wpm, %s", k ? "paddle" : "straight key", dl[d], wpm[w], T[t].n);
        what = s;
        const uint32_t dit = 1200u / wpm[w];
        ready(DEMOD_CW, k ? CW_KEYER_MODE_IAM_B : CW_KEYER_MODE_STRAIGHT);
        ts.cw_rx_delay = dl[d];
        ps.dit_time = ps.pause_time = dit * 3u / 2u; ps.dah_time = 3u * ps.dit_time; ps.space_time = 7u * ps.dit_time;
        switch_ms = 160;
        if (k) { line(t ? 1 : 2, true); wait_ms(20, true); line(t ? 1 : 2, false); }
        else {
            uint32_t a = now_ms + 2u;
            int n = 0;
            for (; n < 12 && T[t].u[n]; n++) { script_e[n] = a; a += T[t].u[n] * dit; }
            script_e[n] = a;
            script_n = n + 1;
        }
        uint32_t last = 0, up = 0, off = 0;
        for (unsigned ms = 0; ms < 8000u; ms += 2u) {
            const unsigned c = carrier;
            wait_ms(2, true);
            if (carrier != c) last = now_ms;
            if (ts.txrx_mode == TRX_MODE_TX) { if (!up || now_ms - off > 2u) up = now_ms; off = now_ms; }   /* the last TX */
        }
        script_n = 0;
        switch_ms = 4;
        const int blocks = ts.cw_rx_delay * 50 + 1;
        const bool lost = last < up;          /* nothing heard in it */
        const int want = lost ? (blocks < 240 ? 240 : blocks) * 2 / 3 : blocks * 2 / 3 + (k ? (int)dit : 0);
        const int got = (int)(off - (lost ? up : last));
        CHECK(ts.txrx_mode == TRX_MODE_RX && up != 0);
        if (!(got <= want && got >= want - 3)) { printf("    %s: TX %d ms after, not %d\n", s, got, want); CHECK(!"the tail"); }
        if (k) CHECK(elements == 1);
        else if (dl[d] == 0 || dl[d] == 8) CHECK((int)elements == T[t].heard[dl[d] != 0][w]);
    }
}

static void links(void)   /* CAT, a link, an app, the tune: refused till their queues are empty, then taken */
{
    what = "a link's PTT queued in the stop";
    ready(DEMOD_USB, CW_KEYER_MODE_IAM_B);
    RadioManagement_Request_TxOn();                        /* asked just before it */
    CHECK(ts.ptt_req);
    wait_ms(2000, false);
    erases++;
    queue_empty = false;
    CHECK(RadioManagement_IsTxDisabled() && !ts.ptt_req && cat_drops > 0);
    wait_ms(300, true);
    RadioManagement_Request_TxOn();
    CHECK(!ts.ptt_req && notes == 1 && noted == TXR_BUSY);
    queue_empty = true;
    wait_ms(20, true);
    CHECK(!RadioManagement_IsTxDisabled() && keyups == 0);
    RadioManagement_Request_TxOn();
    wait_ms(20, true);
    CHECK(keyups == 1);
    what = "half a CAT command left in the queue";
    ready(DEMOD_USB, CW_KEYER_MODE_IAM_B);
    erases++;
    queue_empty = false;
    wait_ms(1900, true);
    CHECK(RadioManagement_IsTxDisabled());
    wait_ms(200, true);
    CHECK(!RadioManagement_IsTxDisabled());
    what = "a stop while keyed: nothing dropped";
    ready(DEMOD_USB, CW_KEYER_MODE_IAM_B);
    line(0, true); wait_ms(100, true);
    erases++;
    wait_ms(500, true);
    CHECK(keyups == 1 && ts.txrx_mode == TRX_MODE_TX);
    line(0, false); wait_ms(100, true);
    CHECK(ts.txrx_mode == TRX_MODE_RX);
}

static void waits(void)   /* fix-366-3: what a sender with a time of its own looks at: 1 until the stop is over, and once for a stop missed */
{
    what = "a sender's look";
    ready(DEMOD_USB, CW_KEYER_MODE_IAM_B);
    uint32_t seen = erases;
    CHECK(!RadioManagement_TxWait(&seen));
    RadioManagement_Request_TxOn();
    now_ms += 700u; erases++;
    CHECK(RadioManagement_TxWait(&seen) && !ts.ptt_req);   /* its request dropped */
    CHECK(RadioManagement_TxWait(&seen));
    wait_ms(100, true);
    CHECK(!RadioManagement_TxWait(&seen) && notes == 0 && keyups == 0);
    erases++;
    wait_ms(100, true);                                    /* over before this sender looked */
    CHECK(RadioManagement_TxWait(&seen) && !RadioManagement_TxWait(&seen));
}

static void sender(void)   /* the keyer's memory: a character half sent and the rest typed */
{
    what = "typed CW";
    ready(DEMOD_CW, CW_KEYER_MODE_IAM_A);
    typed = 'E';
    ps.sending_char = 14;
    wait_ms(2000, false);
    erases++;
    wait_ms(1500, true);
    CHECK(keyups == 0 && ps.sending_char == 0 && typed == 0);
}

/* the panel's keys and a link's: as Pmr171Keys_Scan runs them, each 10 ms */
static unsigned events;
static void scan(uint32_t bits, uint32_t link, uint16_t dt)
{
    int rose;
    const keys_event_t ev = km_step(bits, &link, dt, &rose);
    events += ev.kind != KEYS_EV_NONE;
}
static void scans(uint32_t bits, uint32_t link, unsigned ms) { for (unsigned t = 0; t < ms; t += 10u) { now_ms += 10u; scan(bits, link, 10); } }
static void panel(void)
{
    for (int src = 0; src < 2; src++) for (int h = 0; h < 2; h++) {
        what = src ? "a link's panel key" : "a panel key";
        const uint32_t k = 1ul << 3, b = src ? 0 : k, l = src ? k : 0;
        ready(DEMOD_USB, CW_KEYER_MODE_IAM_B);
        keys_init(&km_state); keys_dbl_init(&km_dbl);
        events = 0;
        if (h) scans(b, l, 100);                           /* down before the stop, let go in it */
        now_ms += 2000u; erases++;
        if (h) (void)RadioManagement_TxStale();            /* a settings save looks at once; after a channel save the scan does */
        scan(h ? 0 : b, h ? 0 : l, 1000);
        scans(h ? 0 : b, h ? 0 : l, 3000);                 /* pressed in it, held on */
        scans(0, 0, 500);
        CHECK(events == 0);
        for (unsigned n = 1; n <= 3; n++) {
            scans(b, l, 100); scans(0, 0, 500);
            CHECK(events == n);
        }
    }
}

/* the knob: its press from the 1 kHz poll, which runs on in the stop (review-366-2 H1), and its turns (L3) */
static bool knob_down;
static void knob_ms(unsigned ms, unsigned period)   /* period 0: the main loop stands still */
{
    static unsigned since;
    for (; ms; ms--) {
        now_ms++;
        keys_tap_poll(&km_tap, knob_down, keys_default_timing.debounce_ms);
        if (period && ++since >= period) { since = 0; scan(0, 0, (uint16_t)period); }
    }
}
static void turn(int detents)
{
    static const uint8_t cw[4][2] = { { 0, 1 }, { 0, 0 }, { 1, 0 }, { 1, 1 } };
    for (; detents; detents--) for (int k = 0; k < 4; k++) keys_quad_feed(&km_enc, cw[k][0], cw[k][1]);
    km_det_ms = now_ms | 1u;
}
static void knob(void)
{
    static const char *const hn[] = { "tapped in it", "twice in it", "held past its end", "down before it, up in it",
                                      "held through it", "tapped as it settles", "tapped, and at once again after it",
                                      "held past its end, let go and pressed again between two passes" };
    for (int save = 0; save < 2; save++) for (unsigned period = 10; period <= 95; period += 85) for (int h = 0; h < 8; h++) {
        char s[96];
        snprintf(s, sizeof s, "the knob, %s, a pass of %u ms, %s", save ? "a channel save" : "a settings save", period, hn[h]);
        what = s;
        ready(DEMOD_USB, CW_KEYER_MODE_IAM_B);
        keys_init(&km_state); keys_dbl_init(&km_dbl); keys_tap_init(&km_tap, 0); km_tapscan = (keys_tapscan_t){ 0 };
        knob_down = false; events = 0;
        knob_ms(300, period);
        if (h == 3 || h == 4) { knob_down = true; knob_ms(200, period); }
        knob_ms(500, 0);                                   /* the stop */
        if (h <= 2 || h >= 6) { knob_down = true; knob_ms(120, 0); }
        if (h <= 1 || h == 3 || h == 6) { knob_down = false; knob_ms(120, 0); }
        if (h == 1) { knob_down = true; knob_ms(120, 0); knob_down = false; }
        knob_ms(500, 0);
        erases++;
        if (!save) (void)RadioManagement_TxStale();
        if (h == 5) { knob_ms(2, period); knob_down = true; knob_ms(25, period); knob_down = false; }
        if (h == 6) knob_ms(200, period);
        else knob_ms(3000, period);
        CHECK(events == 0);
        knob_down = false;
        if (h == 7) { knob_ms(25, period); knob_down = true; knob_ms(70, period); knob_down = false; }   /* fresh: it counts */
        if (h != 6) knob_ms(1000, period);
        CHECK(events == (h == 7));
        events = 0;
        for (unsigned n = 1; n <= 3; n++) {
            knob_down = true; knob_ms(period == 10 ? 60 : 200, period);
            knob_down = false; knob_ms(500, period);
            CHECK(events == n);
        }
        CHECK(km_tapscan.taken == km_tap.seen && km_stale == 0);
    }
    for (int save = 0; save < 2; save++) {
        what = "the knob's turns";
        ready(DEMOD_USB, CW_KEYER_MODE_IAM_B);
        keys_quad_init(&km_enc, 1, 1, 1);
        uint32_t c = Pmr171Keys_EncoderCount();
        turn(3);
        now_ms += 2000u; erases++;
        if (!save) (void)RadioManagement_TxStale();
        CHECK(Pmr171Keys_EncoderCount() == c && km_det_ms == 0);   /* the dial doesn't jump */
        turn(1);
        CHECK(((Pmr171Keys_EncoderCount() - c) & ENCODER_RANGE) == USE_DETENTED_VALUE);
        wait_ms(500, true);
        c = Pmr171Keys_EncoderCount();
        turn(2);
        CHECK(((Pmr171Keys_EncoderCount() - c) & ENCODER_RANGE) == 2u * USE_DETENTED_VALUE);
    }
}

static void rolls(void)   /* the wait for a moment (review-366 M3, M4) */
{
    what = "the wait";
    uitime_roll_t r = { 0 };
    uitime_roll_want(&r, 1000u);
    const uint32_t day = 1000u + UITIME_ROLL_WAIT_MS;
    CHECK(!uitime_roll_due(&r, 1000u, 0, 1, 0, UITIME_MOMENT_QUIET));
    CHECK(uitime_roll_due(&r, 31000u, 0, 1, 0, UITIME_MOMENT_QUIET));
    CHECK(!uitime_roll_due(&r, day - 1u, 0, 1, 0, UITIME_MOMENT_SAFE));
    CHECK(!uitime_roll_due(&r, day, 0, 1, day - 29999u, UITIME_MOMENT_SAFE));   /* a day, and just after an unkey */
    CHECK(!uitime_roll_due(&r, day, 0, 1, 0, UITIME_MOMENT_NEVER));
    CHECK(uitime_roll_due(&r, day, 0, 1, 0, UITIME_MOMENT_SAFE));
    /* a program that only polls CAT: an hour, with no key-up in the last minute (review-366-2 M4) */
    const uint32_t hour = 1000u + 3600000u;
    CHECK(!uitime_roll_due(&r, hour - 1u, 0, 1, 0, UITIME_MOMENT_POLLED) && uitime_roll_due(&r, hour, 0, 1, 0, UITIME_MOMENT_POLLED));
    CHECK(!uitime_roll_due(&r, hour, 0, 1, hour - 29999u, UITIME_MOMENT_POLLED));
    CHECK(uitime_roll_moment(UITIME_MOMENT_POLLED, 59999u) == UITIME_MOMENT_SAFE && uitime_roll_moment(UITIME_MOMENT_POLLED, 60000u) == UITIME_MOMENT_POLLED);
    CHECK(uitime_roll_moment(UITIME_MOMENT_QUIET, 0) == UITIME_MOMENT_QUIET && uitime_roll_moment(UITIME_MOMENT_NEVER, 60000u) == UITIME_MOMENT_NEVER);
    CHECK(!uitime_roll_tell(&r, 600999u, 1) && !uitime_roll_tell(&r, 601000u, 0) && uitime_roll_tell(&r, 601000u, 1));
    CHECK(!uitime_roll_tell(&r, day, 1));                  /* once */
    uitime_roll_done(&r, 1);
    CHECK(!r.waits && !r.told);
}

int main(void)
{
    row = pttpin_row(PTTPIN_PMR171, PTTPIN_ANY_VARIANT);
    if (row == NULL) { printf("stop keys: no row\n"); return 1; }
    wires();
    lines_in_stop();
    tap_short();
    straight_short();
    tails();
    waits();
    links();
    sender();
    panel();
    knob();
    rolls();
    printf("stop keys: %d failed\n", fails);
    return fails != 0;
}
