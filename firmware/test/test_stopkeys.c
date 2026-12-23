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
#include SK_KEYS_C

/* the audio interrupt, 1500 blocks a second: as audio_driver.c calls CwGen_Process */
static unsigned carrier, elements;
static bool was_on;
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
    ts.txrx_mode = mode;
    now_ms += 4u; audio(4);        /* the switch takes time; the audio interrupt runs on */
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
    if (km_stopped && !RadioManagement_TxStale()) km_stopped = 2;
    bits = fresh(bits, &km_stale);
    link = fresh(link, &km_link_stale);
    if (km_stopped == 2) km_stopped = 0;
    const keys_event_t ev = keys_step_src(&km_state, &keys_default_timing, bits, link, 0, dt);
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
        (void)RadioManagement_TxStale();
        scan(h ? 0 : b, h ? 0 : l, 1000);
        scans(h ? 0 : b, h ? 0 : l, 3000);                 /* pressed in it, held on */
        scans(0, 0, 500);
        CHECK(events == 0);
        scans(b, l, 100); scans(0, 0, 500);
        CHECK(events == 1);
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
    links();
    sender();
    panel();
    rolls();
    printf("stop keys: %d failed\n", fails);
    return fails != 0;
}
