/* SPDX-License-Identifier: GPL-3.0-or-later
 * The end of an over and the PTT over a carrier (fix-368-3, review-368-2): RTTY's and PSK's over ends when its PTT, or a
 * resting paddle, ends it, and leaves nothing for the next; PTT inside a carrier's key-up; a program's PTT over a carrier;
 * a bouncing contact at every pass length. The real psk.c, rtty.c, cw_gen.c, digi buffer, pmr171_cwtext_glue.c, PTT stop
 * and PTT handler, with 1 ms interrupts. TUNE's watch (tx_watch) and the tuner's and the sweep's ends are short copies.
 * PO_BASE: built over the code before fix-368-3, to see the checks fail. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "uhsdr_board.h"
#define __IO volatile
#define CW_KEYER_MODE_IAM_B 0
#define CW_KEYER_MODE_IAM_A 1
#define CW_KEYER_MODE_STRAIGHT 2
#define CW_KEYER_MODE_ULTIMATE 3
#define PMR171_BOARD 1
#define PMR171_CAT 1
#ifdef CS_KEEP
#define CS_ASKED() CwGen_KeyAsked()
#define CS_TXENDS() (CwGen_TxOff(), CwGen_TxEnds())
void CwGen_KeyAsked(void);
void CwGen_TxEnds(void);
void CwGen_DropKept(void);
static bool is_vfo_b(void) { return false; }
bool CwGen_Keep(float *i, float *q, uint32_t n);
bool CwGen_ProcessTx(float *i, float *q, float *side, uint32_t n);
bool CwGen_KeysKept(void);
bool CwGen_KeptMoved(void);
#endif
#ifndef CS_TXENDS
#define CS_TXENDS() CwGen_TxOff()     /* RadioManagement_SwitchTxRx, at its switch to RX */
#endif
void CwGen_TxOff(void);
struct stub_ts ts;
struct stub_df df;
uint32_t stub_primask;
static uint32_t now_ms = 1000;
uint32_t HAL_GetTick(void) { return now_ms; }
uint32_t stub_get_primask(void) { return stub_primask; }
void stub_set_primask(uint32_t x) { stub_primask = x; }
#include "cat_driver.h"
#include "softdds.h"
#include "radio_management.h"
#include "uhsdr_digi_buffer.h"
#include "psk.h"
#include "rtty.h"
#include "oproto.h"
#include "pmr171_txpolicy_glue.h"
static bool line_ptt, line_dah, line_dit, cat_ptt;
_Bool Pmr171PttStop_Taken(void);
bool Board_PttDahLinePressed(void) { return (line_ptt && !Pmr171PttStop_Taken()) || line_dah; }
bool Board_DitLinePressed(void) { return line_dit; }
bool CatDriver_CatPttActive(void) { return cat_ptt; }
bool CatDriver_CWKeyPressed(void) { return false; }
bool is_demod_rtty(void) { return ts.dmod_mode == DEMOD_DIGI && ts.digital_mode == DigitalMode_RTTY; }
bool is_demod_psk(void) { return ts.dmod_mode == DEMOD_DIGI && ts.digital_mode == DigitalMode_BPSK; }
void softdds_configRunIQ(float *f, uint32_t r, uint8_t s) { (void)f; (void)r; (void)s; }
void softdds_runIQ(float *i, float *q, uint16_t n) { for (int k = 0; k < n; k++) i[k] = q[k] = 1.0f; }
static int m_chars;                     /* characters a modulator took */
void UiDriver_TextMsgPutChar(char c) { (void)c; m_chars++; }
void UiDriver_TextMsgClear(void) {}
static volatile bool line_tx; static int h_tx_by;
static bool pr_tune(bool on); static void pr_irq(void); static bool pr_keyer(void);
static bool c_tuner, c_sweep, c_held;   /* a tune and the sweep run; their CW mode is still set */
static bool deny, tx_off;               /* a check refuses the key-up; TX is disabled */
static void CatDriver_DropPtt(void) { cat_ptt = false; }
bool pttpin_line_tx(bool line, bool tx, bool asked);
void RadioManagement_Request_TxOn(void) { h_tx_by = 0; line_tx = pttpin_line_tx(line_tx, ts.txrx_mode == TRX_MODE_TX, ts.ptt_req); ts.ptt_req = true; }
static void TxOnLine(void) { RadioManagement_Request_TxOn(); h_tx_by = 1; line_tx = line_tx || ts.ptt_req; }
static void TxOnCat(void) { RadioManagement_Request_TxOn(); h_tx_by = 2; }
static void TxOnPaddle(void) { RadioManagement_Request_TxOn(); h_tx_by = 3; if (ts.cw_keyer_mode == 2) line_tx = line_tx || ts.ptt_req; }
void RadioManagement_Request_TxOff(void) { ts.ptt_req = false; ts.tx_stop_req = true; }
int Pmr171Oproto_InControl(int p) { (void)p; return 1; }
int Pmr171Oproto_MenuPort(void) { return 0; }
bool Pmr171Oproto_PttActive(void) { return false; }
void Pmr171Ft8_StationText(char *b, size_t n) { snprintf(b, n, "Q9ABC FN84"); }
int Pmr171TxPolicy_Check(uint32_t hz, uint8_t m) { (void)hz; (void)m; return TXP_OK; }
void Pmr171Olivia_PttPress(void) {}
int Pmr171Olivia_Poll(uint32_t n, struct oproto_msg *a) { (void)n; (void)a; return -1; }
void Pmr171Olivia_TextState(struct oproto_msg *a) { (void)a; }
int Pmr171Olivia_Send(int p, uint8_t f, const uint8_t *t, uint16_t l) { (void)p; (void)f; (void)t; (void)l; return 0; }
void Pmr171Olivia_PttStop(void) {}
void Pmr171Keyer_PttPress(void) {}
void Pmr171Acall_PttStop(void) {}
void Pmr171Sstv_PttStop(void) {}
#include CS_DIGI
#undef __IO
#define __IO volatile
#include CS_CWGEN
#undef PMR171_BOARD
#include CS_CWTEXT
#define PMR171_BOARD 1
#include "pttpin.c"
#define Pmr171Ft8_Sending() 0
#define Pmr171Js8_Sending() 0
#define Pmr171Aprs_Sending() 0
#define Pmr171Olivia_Sending() 0
#define Pmr171Keyer_Sending() 0
#define Pmr171Acall_Sending() 0
#define Pmr171Sstv_Sending() 0
#define Pmr171PttPin_Raw(l) line_ptt
#define Pmr171Tuner_Busy() c_tuner
#define Pmr171SwrSweep_Running() c_sweep
#define RadioManagement_Tune(x) pr_tune(x)
#define Pmr171Tuner_CwHeld() c_held
#define Pmr171SwrSweep_CwHeld() c_held
#define RadioManagement_Request_TxOnLine TxOnLine
#define RadioManagement_Request_TxOnPaddle TxOnPaddle
#define RadioManagement_Request_TxOnCat TxOnCat
#define Pmr171TxRefuse_Note(x) ((void)0)
#ifdef PO_BASE
#define Pmr171PttStop_TuneKeyUp(on) ((void)0)
#define Pmr171PttStop_ProgramWaits() false
#define Pmr171PttStop_Carrier() false
#else
void Pmr171PttStop_TuneKeyUp(_Bool on);
#endif
#define taken s_taken
#define up_ms s_up
#define sent_ms s_sentms
#define sent s_sent
#define held s_held
#define down_ms s_down
#define carrier s_carrier
#include KY_STOP
#undef carrier
#undef taken
#undef up_ms
#undef sent_ms
#undef sent
#undef held
#undef down_ms
#define PO_RATE 12000                    /* a quarter of the radio's 48000, for the run time: the times are the same */
/* the audio interrupt: the modulators' samples and a block each 2/3 ms, in TX only (tx_processor.c); the carrier's level */
static double lev, energy; static uint32_t blk_acc, on_ms;
static void ms1(void)
{
    now_ms++; pr_irq(); if (ts.txrx_mode == TRX_MODE_TX)
        for (int i = 0; i < PO_RATE / 1000; i++) (void)(is_demod_rtty() ? Rtty_Modulator_GenSample() : is_demod_psk() ? Psk_Modulator_GenSample() : 0);
    blk_acc += 3; lev = 0;
    while (blk_acc >= 2) {
        blk_acc -= 2;
        float i[32], q[32], side[32]; memset(i, 0, sizeof i); memset(side, 0, sizeof side);
#ifdef CS_KEEP                                  /* cw-key-memory's keyer runs in receive too, and keys the air later */
        if (ts.txrx_mode != TRX_MODE_TX) { (void)CwGen_Keep(i, q, 32); continue; }
        const bool on = CwGen_ProcessTx(i, q, side, 32);
#else
        if (ts.txrx_mode != TRX_MODE_TX || !pr_keyer()) continue;
        const bool on = CwGen_Process(i, q, 32);
#endif
        double m = 0; if (on) for (int k = 0; k < 32; k++) if (fabsf(i[k]) > m) m = fabsf(i[k]);
        if (m > lev) lev = m;
    }
    if (lev > 0.05) { on_ms++; }
    energy += lev;
}
static int ups; static uint32_t t_tx;
static void RadioManagement_SwitchTxRx(int m, bool tune)
{
    if (m == TRX_MODE_TX && !tune && deny) { ts.ptt_req = false; CatDriver_DropPtt(); return; }   /* as each refusal does */
    if (m == TRX_MODE_RX) CS_TXENDS();
    if (m == TRX_MODE_TX) { for (int i = 0; i < 16; i++) ms1(); ups++; t_tx = now_ms; if (is_demod_psk()) (void)Psk_Modulator_SetState(PSK_MOD_PREAMBLE); }
    else (void)Psk_Modulator_SetState(PSK_MOD_INACTIVE);
    ts.txrx_mode = (uint8_t)m;
    if (m == TRX_MODE_RX) CwGen_TxOff();
}
#define tx_by h_tx_by
#define TXSW_BY_LINE 1
#define TXSW_BY_PADDLE 3
#define RadioManagement_IsTxDisabled() tx_off
#define Pmr171ChanUi_KeyUpWait() false
#define Pmr171Tuner_KeyWaiting() false
#define Pmr171Vox_Holding() false
#define Pmr171Ft8_Holding() false
#define Pmr171Aprs_Holding() false
#define Pmr171Keyer_Holding() 0
#define Pmr171PttPin_Look() ((void)0)     /* page-roll's stop for an erase: test_stopkeys */
#define RadioManagement_TxStale() false
#include KY_HANDLER
#undef RadioManagement_TxStale
static uint32_t h10;
static void prun(uint32_t ms, int L);
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL pttover: "); printf(__VA_ARGS__); printf("\n"); } } while (0)
static void edge(int line)
{
    const pttpin_mode_t m = { .cw_type = ts.dmod_mode == DEMOD_CW || is_demod_rtty() || is_demod_psk(), .straight = ts.cw_keyer_mode == CW_KEYER_MODE_STRAIGHT, .rx_only = false };
    if (line == PTTPIN_LINE_PTT) line_ptt = true; else if (line == PTTPIN_LINE_DAH) line_dah = true; else line_dit = true;
    const unsigned act = pttpin_edge(line, true, &m);
    if (line == PTTPIN_LINE_PTT && Pmr171PttStop_Press()) return;
    if (act & PTTPIN_DO_PRESS) Pmr171Ptt_Press();
    if (act & PTTPIN_DO_TX) { if (line == PTTPIN_LINE_PTT) TxOnLine(); else TxOnPaddle(); }
    if (act & PTTPIN_DO_DAH) CwGen_DahIRQ();
    if (act & PTTPIN_DO_DIT) CwGen_DitIRQ();
}
static void setup(uint8_t keyer)
{
    memset(&ts, 0, sizeof ts); memset(&ps, 0, sizeof ps); text_k = -1; text_path = false;
    ts.dmod_mode = DEMOD_CW; ts.cw_keyer_speed = 20; ts.cw_keyer_weight = 100; ts.cw_rx_delay = 8; ts.cw_keyer_mode = keyer; ts.samp_rate = 48000; ts.cw_sidetone_freq = 700;
    line_ptt = line_dah = line_dit = cat_ptt = false;
    active_consumer = CW; DigiModes_TxBufferReset(); CwGen_Init(); prun(500, 1);
}
static bool pr_keyer(void)
{
    if (ts.tune) return false;
    if (ts.dmod_mode == DEMOD_CW) return true;
    return (is_demod_rtty() || is_demod_psk()) && ts.cw_keyer_mode != CW_KEYER_MODE_STRAIGHT;
}
static bool pr_tune(bool on)
{
    if (on) Pmr171PttStop_TuneKeyUp(1);
    RadioManagement_SwitchTxRx(on ? TRX_MODE_TX : TRX_MODE_RX, true);
    if (on) Pmr171PttStop_TuneKeyUp(0);
    return ts.txrx_mode == TRX_MODE_TX;
}
/* interrupts, by the millisecond */
static struct { uint32_t t; int line, lev; } evq[256]; static int evn;
static void ev(uint32_t at, int line, int l) { evq[evn].t = now_ms + at; evq[evn].line = line; evq[evn++].lev = l; }
static void pr_irq(void)
{
    for (int i = 0; i < evn; i++) if (evq[i].t == now_ms) {
        if (evq[i].lev) edge(evq[i].line);
        else if (evq[i].line == PTTPIN_LINE_PTT) line_ptt = false;
        else if (evq[i].line == PTTPIN_LINE_DAH) line_dah = false; else line_dit = false;
    }
}
/* pmr171_uikeys_glue.c: the DOT hold's carrier and tx_watch; the tuner's and the sweep's own ends */
static bool car_on; static uint32_t car_seen, car_t;
static void tune_on(void)
{
    ts.tune = pr_tune(true);
    if (ts.tune) { car_on = true; car_seen = Pmr171Ptt_Presses(); car_t = now_ms; }
}
static void watch(void)
{
    if (!car_on) return;
    if (!ts.tune) { car_on = false; return; }
    const int why = Pmr171Ptt_Presses() != car_seen ? 1 : now_ms - car_t >= 30000 ? 3 : 0;
    if (why) { car_on = false; ts.tune = pr_tune(false); if (why == 1) ts.ptt_req = false; }
}
static void own(void)
{
    if (!c_tuner && !c_sweep) return;
    if (ts.ptt_req || Pmr171PttStop_Taken() || cat_ptt || Board_PttDahLinePressed() || (c_tuner && Board_DitLinePressed())) {
        if (ts.tune) ts.tune = pr_tune(false);
        c_tuner = c_sweep = false; ts.ptt_req = false;
    }
}
static void carrier_on(int which)        /* TUNE, the tuner's tune, the sweep */
{
    if (which == 0) { tune_on(); return; }
    c_tuner = which == 1; c_sweep = which == 2; ts.tune = pr_tune(true);
}
/* what a link's PTT rule (opctl.c) is told: the open protocol's radio(), cut out of its glue */
struct opctl_radio { bool tx, tx_req, tx_disabled, split; uint32_t rx_hz, tx_hz; void *policy, *protect, *ctx; };
struct po_port { struct { bool ptt; } ctl; };
static void radio_of(bool ptt, bool *tx_on, bool *tx_req)
{
    static struct po_port port, *P;
    struct opctl_radio o, *const r = &o;
    P = &port; P->ctl.ptt = ptt;
#include PO_RADIO
    (void)P;
    *tx_on = o.tx; *tx_req = o.tx_req;
}
static void cat_on(void) { if (!cat_ptt) Pmr171Ptt_LinkPress(); TxOnCat(); cat_ptt = true; }
static void cat_off(void) { cat_ptt = false; RadioManagement_Request_TxOff(); }
static uint32_t cat_at_on, cat_at_off;
static int bad_tx; static bool watch_bad;
static void ppass(int L)
{
    struct oproto_msg a;
    if (cat_at_on && now_ms >= cat_at_on) { cat_at_on = 0; cat_on(); }
    if (cat_at_off && now_ms >= cat_at_off) { cat_at_off = 0; cat_off(); }
    if (ts.tx_stop_req || ts.ptt_req) RadioManagement_HandlePttOnOff();
    (void)Pmr171CwText_Poll(now_ms, &a);
    Pmr171PttStop_Tick(now_ms);
    if (now_ms - h10 >= 10) { h10 = now_ms; RadioManagement_HandlePttOnOff(); own(); }
    watch();
    for (int i = 0; i < L; i++) { ms1(); if (watch_bad && !ts.tune && ts.txrx_mode == TRX_MODE_TX) bad_tx++; }
}
static void prun(uint32_t ms, int L) { for (uint32_t t = now_ms; now_ms - t < ms;) ppass(L); }
enum { M_USB, M_CW, M_RTTY, M_PSK };
static const char *const mn[] = { "USB", "CW", "RTTY", "PSK" };
static void begin(int mode, uint8_t keyer)
{
    evn = 0; ts.tune = false; ts.txrx_mode = TRX_MODE_RX; car_on = c_tuner = c_sweep = false; cat_at_on = cat_at_off = 0; watch_bad = false; bad_tx = 0;
    setup(keyer);
    line_tx = false; m_chars = 0; c_held = deny = tx_off = false; (void)Psk_Modulator_SetState(PSK_MOD_INACTIVE);
    ts.dmod_mode = mode == M_USB ? DEMOD_USB : mode == M_CW ? DEMOD_CW : DEMOD_DIGI;
    ts.digital_mode = mode == M_RTTY ? DigitalMode_RTTY : mode == M_PSK ? DigitalMode_BPSK : DigitalMode_None;
    active_consumer = mode == M_RTTY ? RTTY : mode == M_PSK ? BPSK : CW;
    DigiModes_TxBufferReset();
    prun(400, 1);
}
static void button(void) { for (const char *p = "CQ CQ DE Q9ABC Q9ABC K"; *p; p++) DigiModes_TxBufferPutChar((uint8_t)*p, UI); RadioManagement_Request_TxOn(); }
static bool tx(void) { return ts.txrx_mode == TRX_MODE_TX; }

static const char *line_name(int l) { return l == PTTPIN_LINE_PTT ? "PTT" : l == PTTPIN_LINE_DAH ? "dah or straight key" : "dit"; }
/* the next press of the mic's PTT, held 1 s, keys and ends; the queue is empty in receive */
struct after { int left, eaten, stays; };
static void next_press(struct after *a, int L)
{
    prun(3000, L);
    a->left += DigiModes_TxBufferHasData() != 0;
    const int u = ups;
    ev(1, PTTPIN_LINE_PTT, 1); ev(1001, PTTPIN_LINE_PTT, 0);
    prun(900, L);
    a->eaten += ups == u || !tx();
    prun(4000, L);
    a->stays += tx();
}
static int off_after(uint32_t max, int L)
{
    const uint32_t t = now_ms;
    while (tx() && now_ms - t < max) ppass(L);
    return tx() ? -1 : (int)(now_ms - t);
}
#define OVER_CHECK(n, stuck, a, ...) do { char w[160]; snprintf(w, sizeof w, __VA_ARGS__); \
    CHECK(!(stuck), "%s: TX left on after %d of %d overs", w, stuck, n); \
    CHECK(!(a).left, "%s: text left in the queue in receive after %d of %d", w, (a).left, n); \
    CHECK(!(a).eaten, "%s: the next press keyed nothing after %d of %d", w, (a).eaten, n); \
    CHECK(!(a).stays, "%s: the next press's TX left on after %d of %d", w, (a).stays, n); } while (0)

/* H3, M1: the mic's PTT held and let go, with and without a button's text going out */
static void over_ptt(int mode, uint8_t keyer, bool text, int L)
{
    struct after a = { 0, 0, 0 };
    int n = 0, stuck = 0, most = 0, tone = 99999;
    for (int h = 400; h < 8000; h += h < 1500 ? 31 : 233, n++) {
        begin(mode, keyer);
        ev(1, PTTPIN_LINE_PTT, 1);
        if (text) { prun(300, L); button(); ev((uint32_t)h - 300, PTTPIN_LINE_PTT, 0); prun((uint32_t)h - 300, L); }
        else { ev(1 + (uint32_t)h, PTTPIN_LINE_PTT, 0); prun((uint32_t)h + 1, L); }
        if (text && !tx()) { next_press(&a, L); continue; }       /* the text's own end came first */
        const int off = off_after(20000, L);
        if (off < 0) stuck++; else if (off > most) most = off;
        if (off >= 0 && h > 1500 && off < tone) tone = off;
        next_press(&a, L);
    }
    OVER_CHECK(n, stuck, a, "%s, keyer %d, passes of %d ms, the PTT%s", mn[mode], keyer, L, text ? " over a button's text" : "");
    CHECK(most <= (mode == M_PSK ? 2500 : 60 + 3 * L), "%s, keyer %d, passes of %d ms: TX off %d ms after the PTT is let go", mn[mode], keyer, L, most);
    printf("  %s keyer %d passes %d ms%s: %d overs, TX off within %d ms, from a hold of 1.5 s at least %d\n", mn[mode], keyer, L, text ? " with text" : "", n, most, tone);
}
/* a paddle's own over, and a straight key's; a straight key tapped over a button's text */
static void over_key(int mode, uint8_t keyer, int line, bool text)
{
    struct after a = { 0, 0, 0 };
    int n = 0, stuck = 0;
    for (int h = text ? 400 : 30; h < (text ? 7000 : 2500); h += text ? 197 : h < 900 ? 13 : 67, n++) {
        begin(mode, keyer);
        if (text) { button(); prun((uint32_t)h, 1); ev(1, line, 1); ev(150, line, 0); prun(200, 1); }
        else { ev(1, line, 1); ev(1 + (uint32_t)h, line, 0); prun((uint32_t)h + 200, 1); }
        stuck += off_after(40000, 1) < 0;
        next_press(&a, 1);
    }
    OVER_CHECK(n, stuck, a, "%s, keyer %d, the %s%s", mn[mode], keyer, line_name(line), text ? " over a button's text" : "");
}
/* pressed again, or a program's PTT, in PSK's closing tone: that over ends, then the new one keys, and ends */
static void over_again(uint8_t keyer, int who)
{
    int n = 0, air = 0, stays = 0, ended = 0, tapped = 0;
    for (int at = 50; at < 1000; at += 47, n++) {
        begin(M_PSK, keyer);
        ev(1, PTTPIN_LINE_PTT, 1); ev(3001, PTTPIN_LINE_PTT, 0);
        prun(3001 + (uint32_t)at, 1);
        if (!tx()) { ended++; continue; }                          /* the closing tone was over */
        const int u = ups;
        if (who == 0) { ev(1, PTTPIN_LINE_PTT, 1); ev(4001, PTTPIN_LINE_PTT, 0); }
        else if (who == 1) cat_on();
        else { ev(1, PTTPIN_LINE_PTT, 1); ev(41, PTTPIN_LINE_PTT, 0); }
        prun(3500, 1);
        if (who == 2) { tapped += ups != u || tx(); continue; }
        air += ups != u + 1 || !tx();
        if (who == 1) cat_off();
        prun(4000, 1);
        stays += tx();
    }
    CHECK(ended < n && !air && !stays && !tapped, "PSK, keyer %d, %s in the closing tone: %d, %d after it; not on the air %d, TX left on %d, a tap keyed %d",
          keyer, who == 1 ? "a program's PTT" : who ? "a tap" : "the PTT", n, ended, air, stays, tapped);
}
/* text typed in receive waits for the operator's PTT: no send, and it goes out on that press */
static void typed_ahead(int mode)
{
    begin(mode, 0);
    for (const char *p = "RYRYRY"; *p; p++) DigiModes_TxBufferPutChar((uint8_t)*p, KeyBoard);
    CHECK(!Pmr171CwText_Sending(), "%s: text typed in receive is no send", mn[mode]);
    m_chars = 0;
    ev(1, PTTPIN_LINE_PTT, 1); ev(6001, PTTPIN_LINE_PTT, 0);
    prun(5000, 1);
    CHECK(tx() && m_chars >= 6, "%s: it goes out on the next press (%d characters)", mn[mode], m_chars);
    begin(mode, 0);
    button();
    CHECK(Pmr171CwText_Sending(), "%s: a button's text with its TX asked for is a send", mn[mode]);
}
/* L1: PTT pressed at each ms of the carrier's own key-up, held or let go at once */
static void keyup_press(int L)
{
    int on = 0, mic = 0, n = 0;
    for (int which = 0; which < 3; which++) for (int tap = 0; tap < 2; tap++) for (int at = 1; at <= 24; at++, n++) {
        begin(M_USB, 0);
        ev((uint32_t)at, PTTPIN_LINE_PTT, 1); ev((uint32_t)at + (tap ? 3 : 1500), PTTPIN_LINE_PTT, 0);
        carrier_on(which);
        watch_bad = true;
        prun(1000, L);
        on += ts.tune || tx();
        prun(1000, L);
        mic += bad_tx > 0 || tx();
    }
    CHECK(!on && !mic, "passes of %d ms, PTT in a carrier's key-up: %d presses, the carrier still on after %d, the mic keyed %d", L, n, on, mic);
}
/* M2: a program's PTT over a carrier */
static const char *const cn[] = { "TUNE", "a tune", "the sweep" };
static bool mic_over(int L)                                        /* the mic's over: keys, and ends */
{
    const int u = ups;
    ev(1, PTTPIN_LINE_PTT, 1); ev(1001, PTTPIN_LINE_PTT, 0);
    prun(800, L);
    const bool on = tx() && ups == u + 1;
    prun(1500, L);
    return on && !tx();
}
static void program(int which, int L)
{
    struct { bool tx, tx_req; } r;
    begin(M_USB, 0); carrier_on(which); prun(500, L);
    radio_of(false, &r.tx, &r.tx_req);
    CHECK(tx() && !r.tx && !r.tx_req, "%s, passes of %d ms: no other source to a link's PTT", cn[which], L);
    const int u = ups;
    cat_on(); radio_of(true, &r.tx, &r.tx_req);
    CHECK(!r.tx, "%s: the carrier's TX isn't the link's", cn[which]);
    prun(500, L); radio_of(true, &r.tx, &r.tx_req);
    CHECK(!ts.tune && tx() && ups == u + 1 && cat_ptt && r.tx, "%s, passes of %d ms: a program's PTT stops it and is on the air (carrier %d, TX %d)", cn[which], L, ts.tune, tx());
    ev(1, PTTPIN_LINE_PTT, 1); ev(301, PTTPIN_LINE_PTT, 0); prun(500, L);
    CHECK(tx(), "%s: the mic's press leaves the program on the air", cn[which]);
    cat_off(); prun(300, L);
    CHECK(!tx(), "%s: TX off when the program lets go", cn[which]);
    CHECK(mic_over(L), "%s, passes of %d ms: then the mic keys, and ends TX when let go", cn[which], L);

    begin(M_USB, 0); carrier_on(which); prun(500, L);
    deny = true; cat_on(); prun(1300, L);
    CHECK(!ts.tune && !tx() && !cat_ptt && !ts.ptt_req, "%s, passes of %d ms: refused by a check, the program's request and PTT both go (PTT %d)", cn[which], L, cat_ptt);
    deny = false; prun(1000, L);
    CHECK(!tx() && mic_over(L), "%s, passes of %d ms: after the refusal the mic keys, and ends TX when let go", cn[which], L);

    begin(M_USB, 0); carrier_on(which); prun(500, L);
    c_held = true; cat_on(); prun(1300, L);
    CHECK(!tx() && !cat_ptt && !ts.ptt_req, "%s, passes of %d ms: not on the air in 1 s, both go (PTT %d)", cn[which], L, cat_ptt);
    c_held = false; prun(1000, L);
    CHECK(!tx() && mic_over(L), "%s, passes of %d ms: after the 1 s the mic keys, and ends TX when let go", cn[which], L);

    begin(M_USB, 0); carrier_on(which); prun(500, L);
    cat_on(); prun(1, L); cat_off(); prun(1300, L);
    CHECK(!ts.tune && !tx() && mic_over(L), "%s, passes of %d ms: a program that lets go a pass later leaves nothing on", cn[which], L);
}
/* the PTT handler's own two refusals: the CW mode of a tune or the sweep still set, and TX disabled since the request */
static void handler_refuses(int L)
{
    for (int why = 0; why < 2; why++) {
        begin(M_USB, 0);
        cat_on(); if (why) tx_off = true; else c_held = true;
        prun(200, L);
        CHECK(!tx() && !cat_ptt && !ts.ptt_req, "passes of %d ms, %s: the program's request and PTT both go (PTT %d)", L, why ? "TX disabled" : "the tune's CW mode held", cat_ptt);
        c_held = tx_off = false; prun(300, L);
        CHECK(!tx() && mic_over(L), "passes of %d ms, %s: then the mic keys, and ends TX when let go", L, why ? "TX disabled" : "the tune's CW mode held");
    }
}
/* H1, L2: the PTT stops a carrier, its contact bouncing on press and release, at every pass length */
static void bounce(int mode, const int *Ls, int nl)
{
    int n = 0, bad = 0, stay = 0, next = 0, after = 0;
    for (int which = 0; which < 3; which++) for (int l = 0; l < nl; l++) for (int b = 0; b <= 20; b += 4) for (int off = 0; off < Ls[l] + 10; off += 1 + (Ls[l] + 10) / 7, n++) {
        const int L = Ls[l];
        begin(mode, 0); carrier_on(which); prun(1000, L);
        const uint32_t p = 1 + (uint32_t)off, r = p + 700;
        for (int k = 0; k < b; k += 2) { ev(p + (uint32_t)k, PTTPIN_LINE_PTT, 1); ev(p + (uint32_t)k + 1, PTTPIN_LINE_PTT, 0); }
        ev(p + (uint32_t)b, PTTPIN_LINE_PTT, 1); ev(r, PTTPIN_LINE_PTT, 0);
        for (int k = 1; k < b; k += 2) { ev(r + (uint32_t)k, PTTPIN_LINE_PTT, 1); ev(r + (uint32_t)k + 1, PTTPIN_LINE_PTT, 0); }
        watch_bad = true;
        prun(1500, L);
        bad += bad_tx > 0; stay += ts.tune || tx();
        watch_bad = false;
        const int u = ups;
        ev(1, PTTPIN_LINE_PTT, 1); ev(601, PTTPIN_LINE_PTT, 0);
        prun(600, L);
        next += ups == u;
        prun(6000, L);
        after += tx();
    }
    CHECK(!bad && !stay && !next && !after, "%s: %d stops of a carrier: the mic keyed %d, TX left on %d, the next press keyed nothing %d, its TX left on %d", mn[mode], n, bad, stay, next, after);
}
/* H2: the mic's press and a program's PTT within 12 ms of each other, over typed CW */
static void both(int L)
{
    int n = 0, noair = 0, end = 0;
    for (int d = -12; d <= 12; d += 3) for (int at = 200; at < 1000; at += 53, n++) {
        begin(M_CW, 0);
        (void)Pmr171CwText_Send(0, 1, OPROTO_TS_NOW, (const uint8_t *)"TEST TEST TEST", 14);
        prun((uint32_t)at, L);
        cat_at_on = now_ms + 20; ev((uint32_t)(20 + d), PTTPIN_LINE_PTT, 1); ev(1500, PTTPIN_LINE_PTT, 0);
        prun(400, L); noair += !tx();
        cat_at_off = now_ms + 1;
        prun(400, L); end += tx();
        prun(2000, L); end += tx() || Pmr171CwText_Sending();
    }
    CHECK(!noair && !end, "passes of %d ms, mic and program over typed CW: %d: the program not on the air %d, TX or a send left %d", L, n, noair, end);
}
int main(void)
{
    static const uint8_t keyers[] = { CW_KEYER_MODE_IAM_B, CW_KEYER_MODE_IAM_A, CW_KEYER_MODE_ULTIMATE, CW_KEYER_MODE_STRAIGHT };
    static const int all[] = { 1, 5, 10, 29, 46, 63, 80, 131, 199 }, some[] = { 10, 63 };
    Rtty_Modem_Init(PO_RATE); Psk_Modem_Init(PO_RATE);
    for (int m = M_RTTY; m <= M_PSK; m++) {
        for (int k = 0; k < 4; k++) { over_ptt(m, keyers[k], false, k ? 5 : 1); over_ptt(m, keyers[k], true, 5); }
        over_ptt(m, 0, false, 20);
        for (int k = 0; k < 4; k++) { over_key(m, keyers[k], PTTPIN_LINE_DAH, false); if (k < 3) over_key(m, keyers[k], PTTPIN_LINE_DIT, false); }
        over_key(m, CW_KEYER_MODE_STRAIGHT, PTTPIN_LINE_DAH, true);
        typed_ahead(m);
    }
    for (int w = 0; w < 3; w++) { over_again(0, w); over_again(CW_KEYER_MODE_STRAIGHT, w); }
    keyup_press(1); keyup_press(10); keyup_press(63);
    for (int w = 0; w < 3; w++) { program(w, 1); program(w, 10); program(w, 63); }
    handler_refuses(1); handler_refuses(10); handler_refuses(63);
    bounce(M_USB, all, 9);
    for (int m = M_CW; m <= M_PSK; m++) bounce(m, some, 2);
    both(1); both(10); both(40);
    printf("pttover: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
