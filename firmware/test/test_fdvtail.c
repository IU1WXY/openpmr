/* SPDX-License-Identifier: GPL-3.0-or-later
 * freedv-tail: the last words of a FreeDV over go out after a plain release, and nothing else holds TX.
 *
 * The code under test is the fork's own text, cut out by the Makefile: the requests and RadioManagement_HandlePttOnOff
 * (radio_management.c), FreeDv_HandleFreeDv (freedv_uhsdr.c), TxProcessor_FreeDV and the clears of a key-up
 * (tx_processor.c), CAT's PTT and its lost link (pmr171_cat_glue.c), the FT-817 driver's and RTS's (cat_driver.c), the
 * link's (pmr171_oproto_glue.c) over the real opctl.c, on the real ring buffer; the TX timer is txprotect.c's
 * (pttover_guard.c). The coder is a stand-in that passes the speech through, so what is on the air can be read back:
 * the microphone counts 1, 2, 3 at 8 kHz, and 0 is silence. A pass a ms, the PTT handler every 10 as in the main loop. */
#define PMR171_BOARD 1
#define PMR171_CAT 1
#define USE_FREEDV 1
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rb.h"
#include "pttpin.h"
#include "txrefuse.h"
#include "opctl.h"
#include "cat_dispatch.h"

int guard_refuses(int lock, int cw);
void guard_timer_start(void);
int guard_timer(int keyed, int asked);

typedef bool uhsdr_bool;
typedef float float32_t;
typedef float32_t *audio_block_t;
typedef struct { float32_t i_buffer[32], q_buffer[32]; } iq_buffer_t;
typedef struct { float real, imag; } COMP;
typedef struct { int16_t real, imag; } COMP_int16_t;
typedef COMP_int16_t fdv_iq_rb_item_t;
typedef int16_t fdv_audio_rb_item_t, fdv_demod_rb_item_t;
typedef int psk_modulator_t;
enum { TRX_MODE_RX, TRX_MODE_TX };
enum { DEMOD_USB, DEMOD_CW = 2, DEMOD_DIGI = 6 };
enum { DigitalMode_None, DigitalMode_FreeDV };
enum { TX_AUDIO_MIC, TX_AUDIO_DIGIQ = 4 };
enum { TXSW_BY_OTHER, TXSW_BY_LINE, TXSW_BY_CAT, TXSW_BY_VOX, TXSW_BY_PADDLE };
enum { PSK_MOD_OFF, PSK_MOD_ACTIVE, PSK_MOD_POSTAMBLE, PSK_MOD_INACTIVE, PSK_MOD_PREAMBLE };
enum { CWGEN_OVER_NONE, CWGEN_OVER_RUNS, CWGEN_OVER_ENDS, CWGEN_OVER_SWITCH };
enum { CW_KEYER_MODE_STRAIGHT = 2 };
enum { FT817_PTT_ON = 0x08, FT817_PTT_OFF = 0x88, FT817_READ_TX_STATE = 0xbd, FT817_PTT_STATE = 0xf7 };
#define IQ_SAMPLE_RATE 48000
#define AUDIO_SAMPLE_RATE 48000

static struct {
    volatile uint8_t txrx_mode; uint8_t dmod_mode, digital_mode, cw_keyer_mode, tx_audio_source;
    volatile bool ptt_req, tx_stop_req; bool cw_text_entry, tune, dvmode;
} ts;
static struct { uint32_t tune_new; } df = { 14236000u };
static struct { float fwd_pwr, vswr_dampened; } swrm = { 5.0f, 1.2f };
static struct { enum cat_iface active; } ctx;
static struct { bool cat_ptt_active; } cat_driver;
static struct { int tx_filter_adjusting; } ads;
static bool cat_ptt_active;
static enum cat_iface cat_ptt_iface, ft817_ptt_iface;
static uint32_t cat_ptt_at, rx_out;
static volatile uint8_t tx_by;
static volatile bool line_tx;

static int fails, checks;
static char row[120];
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL fdvtail:%d [%s] %s: ", __LINE__, row, #c); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* ---- the radio round the handler ------------------------------------------- */
static uint32_t now_ms = 1000;
static bool mic, rts, tx_lock, off_range, stop_press;
static uint32_t HAL_GetTick(void) { return now_ms; }
static uint32_t __get_IPSR(void) { return 0; }
static uint32_t __get_PRIMASK(void) { return 0; }
static void __set_PRIMASK(uint32_t m) { (void)m; }
static void __disable_irq(void) {}
static void Pmr171TxRefuse_Note(uint8_t r) { (void)r; }
static bool Board_PttDahLinePressed(void) { return mic && !stop_press; }
static bool RadioManagement_IsTxDisabled(void) { return tx_lock; }
static bool RadioManagement_FmRefuse(void) { return false; }
static txp_result_t Pmr171TxPolicy_Check(uint32_t hz, uint8_t m) { (void)hz; (void)m; return tx_lock ? TXP_REFUSED_TX_LOCK : off_range ? TXP_REFUSED_HW_BOUND : TXP_OK; }
static bool CatDriver_PTTKeyPressed(void) { return rts; }
static uint8_t limit_4bits(float v) { return v > 15.0f ? 15 : (uint8_t)v; }
static bool is_splitmode(void) { return false; }
static bool is_demod_psk(void) { return false; }
static bool is_demod_rtty(void) { return false; }
static int Psk_Modulator_GetState(void) { return PSK_MOD_OFF; }
static void Psk_Modulator_SetState(int s) { (void)s; }
static bool app_ptt(void);
#define Pmr171Oproto_PttActive() app_ptt()
#define Pmr171Bt_PttActive() false
#define Pmr171Tuner_CwHeld() false
#define Pmr171SwrSweep_CwHeld() false
#define Pmr171ChanUi_KeyUpWait() false
#define Pmr171Tuner_KeyWaiting() false
#define Pmr171Vox_Holding() false
#define Pmr171Ft8_Holding() false
#define Pmr171Aprs_Holding() false
#define Pmr171Keyer_Holding() 0
#define Pmr171PttPin_Look() ((void)0)
#define Pmr171PttStop_ProgramWaits() false
#define Pmr171PttStop_Drops() stop_press
#define Pmr171PttStop_Carrier() false
#define Pmr171PttStop_OnAir() (ts.txrx_mode == TRX_MODE_TX)
#define Pmr171PttStop_ProgramOff() ((void)0)
#define RadioManagement_TxStale() false
#define Pmr171Bt_MicKeyed() false
#define Pmr171Vox_TxOffCmd() ((void)0)
#define Pmr171Ptt_LinkPress() ((void)0)
#define Pmr171Cat_PttLate(iface, ms, fell, on) false
#define Ft817Cat_PttLate(...) false
#define CwGen_TypedBusy() false
#define Rtty_Modulator_Sending() false
#define CwGen_Over(x) ((void)(x))
#define CwGen_AbortSending() ((void)0)
#define CwGen_TxOff() ((void)0)
#define CwGen_TypedNext(x) ((void)(x), false)
#define CwGen_KeysKept() false
#define CwGen_KeptMoved() false
#define CwGen_DropKept() ((void)0)

/* ---- FreeDV: the ring buffers, the coder's stand-in, the interrupt ---------- */
#define FRAME 1280
static fdv_iq_rb_item_t iq_mem[FRAME * 2 + 32];
static fdv_audio_rb_item_t audio_mem[FRAME * 2 + 32];
static fdv_demod_rb_item_t demod_mem[FRAME * 3 + 32];
static RingBuffer_DefineExtMem(fdv_demod_rb, FRAME * 3 + 32, demod_mem)
static RingBuffer_DefineExtMem(fdv_iq_rb, FRAME * 2 + 32, iq_mem)
static RingBuffer_DefineExtMem(fdv_audio_rb, FRAME * 2 + 32, audio_mem)
#include FT_ENUM
static int ns, frames;
static bool ready = true;
static void *f_FREEDV;
static int Pmr171Fdv_Ready(void) { return ready; }
static int FreeDV_Iq_Get_FrameLen(void) { return ns; }
static int FreeDV_Audio_Get_FrameLen(void) { return ns; }
static void shim_tx(COMP *o, const int16_t *in) { frames++; for (int i = 0; i < ns; i++) o[i] = (COMP){ in[i], in[i] }; }
#define freedv_get_n_speech_samples(f) (ns)
#define freedv_get_n_nom_modem_samples(f) (ns)
#define freedv_get_n_max_modem_samples(f) (ns)
#define freedv_nin(f) (ns)
#define freedv_comptx(f, o, i) shim_tx(o, i)
#define freedv_rx(f, o, i) (memset(o, 0, sizeof(int16_t)), (void)(i), 0)
#define freedv_get_sync(f) (0)
#define freedv_set_total_bit_errors(f, v) ((void)0)
#define freedv_set_total_bits(f, v) ((void)0)
#define profileTimedEventStart(n) ((void)0)
#define profileTimedEventStop(n) ((void)0)
#define profileEvent(n) ((void)0)
typedef struct { int numTaps; float32_t *pState; } arm_fir_instance_f32;
static float32_t fir_i[2], fir_q[2];
static arm_fir_instance_f32 Fir_TxFreeDV_Interpolate_I = { 2, fir_i }, Fir_TxFreeDV_Interpolate_Q = { 2, fir_q };
static void arm_fir_f32(arm_fir_instance_f32 *f, const float32_t *a, float32_t *b, uint32_t n) { (void)f; (void)a; (void)b; (void)n; }
static bool RadioManagement_LSBActive(uint16_t m) { (void)m; return true; }
#include FT_HANDLE
#include FT_TX
static void sound_clear(void)       /* a key-up's (TxProcessor_PrepareRun) */
{
#include FT_CLEAR
}

/* ---- the switch, and what goes out ------------------------------------------ */
static uint32_t off_ms, on_ms;
static int keyups, unkeys, air_n, air_first, air_last, air_gaps, air_after, mic_n, mic_from;
static bool coder_dead, clock_dead;
static uint32_t tail_at;            /* the release, as the handler took it */
static uint32_t air_ms;             /* the last sample of the over went out */
static int lost;                    /* samples before the over's first pass, which starts its buffer empty (test_fdvframe) */
#include FT_RMH
uhsdr_bool CatDriver_CatPttActive(void);
void CatDriver_DropPtt(void);
static void RadioManagement_SwitchTxRx(uint8_t m, bool tune)
{
    (void)tune;
    if (m == TRX_MODE_RX) {
        if (ts.txrx_mode == TRX_MODE_TX) { unkeys++; off_ms = now_ms; }
        ts.txrx_mode = TRX_MODE_RX;
        return;
    }
    if (tx_lock || off_range) return;
    keyups++;
    on_ms = now_ms;
    sound_clear();
    air_n = air_first = air_last = air_gaps = 0;
    mic_n = 0;
    lost = -1;
    tail_at = 0;
    ts.txrx_mode = TRX_MODE_TX;
}
#include FT_RM
#define CatDriver_CatPttActive Ft817Cat_CatPttActive
void Pmr171Cat_Ft817Released(void);
#define CAT_PTT_RELEASED() Pmr171Cat_Ft817Released()
#include FT_DRV
#undef CatDriver_CatPttActive
#include FT_CAT

/* the app's link */
#define OP_PORTS 2
struct op_port { struct opctl ctl; struct oproto_link link; };
static struct op_port ports[OP_PORTS], *P = &ports[0];
static bool app_ptt(void) { return ports[0].ctl.ptt || ports[1].ctl.ptt; }
static bool lapse;
void oproto_link_ptt_result(struct oproto_link *l, int seq, bool on, uint8_t reason, uint8_t check, uint32_t now) { (void)l; (void)seq; (void)on; (void)reason; (void)check; (void)now; }
bool oproto_link_send(struct oproto_link *l, const struct oproto_msg *m, int seq) { (void)l; (void)m; (void)seq; return 1; }
void oproto_link_set_access(struct oproto_link *l, uint8_t access, uint8_t reason) {}
void oproto_link_close(struct oproto_link *l) { (void)l; }
void oproto_link_tick(struct oproto_link *l, uint32_t now) { (void)l; (void)now; }
bool oproto_needs_control(const struct oproto_msg *m) { (void)m; return false; }
struct vfo { uint32_t dial_value; };
static struct vfo other = { 14236000u };
static struct vfo *other_vfo(void) { return &other; }
static uint32_t keyup_hz(uint32_t hz) { return hz; }
static uint8_t tx_policy(void *c, uint32_t hz) { (void)c; (void)hz; return 0; }
static uint8_t tx_protect(void *c) { (void)c; return 0; }
#include FT_APP
static void app_send(int port, uint8_t type, bool on)
{
    struct oproto_msg m;
    memset(&m, 0, sizeof m);
    m.type = type;
    if (type == OP_PTT) m.u.ptt.on = on;
    P = &ports[port];
    vox_stop(&m);
    ctl_msg(&P->link, 1, &m, now_ms);
}
static void app_poll(void)
{
    for (int i = 0; i < OP_PORTS; i++) {
        struct opctl_radio r;
        P = &ports[i];
        radio(&r);
        run(opctl_poll(&P->ctl, &P->link, &r, now_ms));
    }
}

/* ---- a ms of the radio ------------------------------------------------------- */
static void block(void)
{
    static float32_t a[32];
    static iq_buffer_t iq;
    static int at8;
    for (int k = 0; k < 32; k++, at8++) a[k] = 4.0f * (float)(mic_from + at8 / 6 % 30000);
    if (ts.txrx_mode != TRX_MODE_TX) { at8 = 0; return; }
    if (at8 <= 32) { at8 = 0; for (int k = 0; k < 32; k++, at8++) a[k] = 4.0f * (float)(mic_from + at8 / 6); }
    memset(&iq, 0, sizeof iq);
    const uint16_t before = fdv_audio_rb.buffer_head;
    const bool sent = TxProcessor_FreeDV(a, &iq, 32);
    mic_n += (fdv_audio_rb.buffer_head - before + fdv_audio_rb.conf.size) % fdv_audio_rb.conf.size;
    for (int k = 0; sent && k < 32; k++) {
        const int v = (int)iq.i_buffer[k];
        if (v == 0) continue;
        if (air_n == 0) air_first = v;
        else if (v != air_last + 1) air_gaps++;
        air_last = v;
        air_ms = now_ms;
        air_n++;
    }
    if (ts.txrx_mode != TRX_MODE_TX) air_after++;
}
static void ms(int n)
{
    static int thirds;
    for (; n > 0; n--) {
        now_ms++;
        for (thirds += 3; !clock_dead && thirds >= 2; thirds -= 2) block();
        if (clock_dead) thirds = 0;
        if (!coder_dead) FreeDv_HandleFreeDv();
        if (lost < 0 && ts.txrx_mode == TRX_MODE_TX) lost = mic_n;
        rts_poll();
        app_poll();
        if (ts.tx_stop_req || ts.ptt_req) RadioManagement_HandlePttOnOff();
        if (now_ms % 10u == 0u) {
            RadioManagement_HandlePttOnOff();
            if (guard_timer(ts.txrx_mode == TRX_MODE_TX, mic) == 1) { CatDriver_DropPtt(); RadioManagement_SwitchTxRx(TRX_MODE_RX, false); }   /* Pmr171TxProtect_Unkey */
        }
        if (!tail_at && RadioManagement_TailOn()) tail_at = now_ms;
    }
}

enum { MIC, CAT, CAT_BT, FT817, RTS, APP, APP_BT, WAYS };
static const char *const way_name[] = { "mic", "CAT", "CAT on Bluetooth", "FT-817 CAT", "RTS", "app", "app on Bluetooth" };
static void key(int way, bool on)
{
    uint8_t resp[8];
    switch (way) {
    case MIC: mic = on; if (on) RadioManagement_Request_TxOnLine(); break;
    case CAT: case CAT_BT: ctx.active = way == CAT ? CAT_IF_USB : CAT_IF_BT; glue_ptt_cmd(on); break;
    case FT817: ft817_ptt_iface = CAT_IF_USB; ft817_cmd(on ? FT817_PTT_ON : FT817_PTT_OFF, resp); break;
    case RTS: ft817_ptt_iface = CAT_IF_USB; rts = on; break;
    default: app_send(way == APP ? 0 : 1, OP_PTT, on); break;
    }
}
static void rest(void)              /* everything let go, 1 s in receive */
{
    coder_dead = clock_dead = tx_lock = off_range = stop_press = mic = rts = lapse = false;
    ready = true;
    ts.dmod_mode = DEMOD_DIGI; ts.digital_mode = DigitalMode_FreeDV; ts.dvmode = true; ts.tx_audio_source = TX_AUDIO_MIC; ts.tune = false;
    if (ts.txrx_mode == TRX_MODE_TX) RadioManagement_SwitchTxRx(TRX_MODE_RX, false);
    CatDriver_DropPtt();
    for (int i = 0; i < OP_PORTS; i++) { memset(&ports[i], 0, sizeof ports[i]); ports[i].ctl.access = OPA_CONTROL; }
    guard_timer_start();
    mic_from = 1;
    ms(1000);
    keyups = unkeys = frames = 0;
    air_after = 0;
}
static uint32_t let_go;             /* the release, as the handler takes it */
static void talk(int way, int len)  /* keyed by way for len ms, then let go; let_go: 30 ms later for the mic's contact */
{
    rest();
    key(way, true);
    ms(len);
    CHECK(ts.txrx_mode == TRX_MODE_TX && keyups == 1, "not keyed: %d key-ups", keyups);
    key(way, false);
    let_go = now_ms + (way == MIC ? 30u : 0u);
}
#define LIMIT() ((uint32_t)(ns == FRAME ? 500 : 140))
#define NAME(...) snprintf(row, sizeof row, __VA_ARGS__)

static uint32_t longest;
static void plain(int way, int len)
{
    NAME("%s, %d ms by %s", ns == FRAME ? "700D" : "1600", len, way_name[way]);
    talk(way, len);
    for (int i = 0; i < 900 && ts.txrx_mode == TRX_MODE_TX; i++) ms(1);
    CHECK(ts.txrx_mode == TRX_MODE_RX && unkeys == 1, "still TX");
    CHECK(tail_at && off_ms - tail_at <= LIMIT(), "TX %u ms after the release", off_ms - tail_at);
    CHECK(air_n == mic_n - lost && air_n > 0 && lost <= 12 && air_first == 1 + lost && air_last == mic_n && air_gaps == 0,
          "%d samples said, %d on the air, %d to %d, %d gaps", mic_n, air_n, air_first, air_last, air_gaps);
    CHECK(frames == (mic_n - lost + ns - 1) / ns, "%d frames coded for %d samples", frames, mic_n);
    CHECK(off_ms - air_ms <= (uint32_t)(ns - (mic_n - lost) % ns) % (uint32_t)ns / 8u + 18u, "TX %u ms after the last sample", off_ms - air_ms);   /* the silence that fills the frame, 8 blocks, a tick */
    if (off_ms - tail_at > longest) longest = off_ms - tail_at;
    const int k = keyups;
    ms(700);
    CHECK(keyups == k && ts.txrx_mode == TRX_MODE_RX, "keyed again by itself");
}

static bool in_tail(void) { return ts.txrx_mode == TRX_MODE_TX && RadioManagement_TailOn(); }
static void to_tail(int at) { for (int i = 0; i < 60 && !in_tail(); i++) ms(1); ms(at); }   /* the mic: its contact up for 3 ticks */
/* let go, and at ms into the tail something ends it: off within 10 ms */
#define CUT(way, what, at, act) do { \
    NAME("%s, %s %d ms into the tail, keyed by %s", ns == FRAME ? "700D" : "1600", what, at, way_name[way]); \
    talk(way, 700); to_tail(at); \
    CHECK(in_tail(), "no tail to end"); \
    { const uint32_t t0 = now_ms; act; ms(11); CHECK(ts.txrx_mode == TRX_MODE_RX && off_ms - t0 <= 10u, "TX goes on"); } \
    { const int k = keyups; ms(600); CHECK(keyups == k, "keyed again"); } } while (0)
/* keyed, and an end that is no release: no tail at all */
#define END(way, what, act) do { \
    NAME("%s, %s, keyed by %s", ns == FRAME ? "700D" : "1600", what, way_name[way]); \
    rest(); key(way, true); ms(700); CHECK(ts.txrx_mode == TRX_MODE_TX, "not keyed"); \
    { const uint32_t t0 = now_ms; act; ms(11); CHECK(ts.txrx_mode == TRX_MODE_RX && off_ms - t0 <= 10u, "TX goes on"); } } while (0)

static void ends(void)
{
    static const int at[] = { 0, 20, 60 };
    for (unsigned i = 0; i < sizeof at / sizeof at[0]; i++) {
        const int a = at[i];
        CUT(MIC, "a trip", a, RadioManagement_SwitchTxRx(TRX_MODE_RX, false));
        CUT(MIC, "TX lock", a, tx_lock = true);
        CUT(MIC, "the TX range", a, off_range = true);
        CUT(MIC, "a PTT press that stops", a, stop_press = true);
        CUT(MIC, "ESC or a sender's end", a, RadioManagement_Request_TxOff());
        CUT(CAT, "ESC or a sender's end", a, RadioManagement_Request_TxOff());
        CUT(APP, "the app's Stop", a, app_send(0, OP_FT8_SEND, false));
        CUT(MIC, "another mode", a, ts.dmod_mode = DEMOD_USB);
        CUT(MIC, "another codec", a, ts.digital_mode = DigitalMode_None);
        CUT(CAT, "USB gone", a, cat_link_gone(CAT_IF_USB));
        CUT(FT817, "USB gone", a, cat_link_gone(CAT_IF_USB));
        CUT(RTS, "USB gone", a, cat_link_gone(CAT_IF_USB));
        CUT(APP, "USB gone", a, cat_link_gone(CAT_IF_USB));
        CUT(CAT_BT, "Bluetooth gone", a, cat_link_gone(CAT_IF_BT));
        CUT(APP_BT, "Bluetooth gone", a, cat_link_gone(CAT_IF_BT));
        CUT(MIC, "700D's tables shut", a, ready = false);
    }
    END(MIC, "a stop", RadioManagement_Request_TxOff());
    END(MIC, "a PTT press that stops", stop_press = true);
    END(CAT, "no command in 10 s, or the port closed", glue_set_ptt(false));
    END(CAT, "USB gone", cat_link_gone(CAT_IF_USB));
    END(CAT_BT, "Bluetooth gone", cat_link_gone(CAT_IF_BT));
    END(FT817, "USB gone", cat_link_gone(CAT_IF_USB));
    END(APP, "the link lapsed", (P = &ports[0], run(opctl_drop(&P->ctl, OPP_LAPSED))));
    END(APP, "control given back", app_send(0, OP_BYE, false));
    END(CAT, "a release, and a stop right after it", (key(CAT, false), RadioManagement_Request_TxOff()));
    END(CAT, "a stop, and a release right after it", (RadioManagement_Request_TxOff(), key(CAT, false)));
    END(CAT, "a release in USB", (ts.dmod_mode = DEMOD_USB, key(CAT, false)));
    END(CAT, "a release with USB I/Q", (ts.tx_audio_source = TX_AUDIO_DIGIQ, key(CAT, false)));

    /* a stop asked for in receive isn't left to spoil the next release */
    NAME("a stop in receive"); rest(); RadioManagement_Request_TxOff(); RadioManagement_Request_TxOff();
    key(CAT, true); ms(700); key(CAT, false); ms(12); CHECK(in_tail(), "no last words");
    /* a release sent twice */
    key(CAT, false); ms(12); CHECK(in_tail(), "a second PTT off cuts the last words");
    /* no USB cable: its lost link is seen at every pass, and is not the mic's or Bluetooth's */
    NAME("mic, no USB cable"); talk(MIC, 700); ms(40); cat_link_gone(CAT_IF_USB); ms(12); CHECK(in_tail(), "no last words");
    NAME("CAT on Bluetooth, no USB cable"); talk(CAT_BT, 700); ms(12); cat_link_gone(CAT_IF_USB); ms(12); CHECK(in_tail(), "no last words");
}

static void caps(void)              /* whatever the coder or the audio clock does */
{
    for (int c = 0; c < 2; c++)
        for (int way = MIC; way <= CAT; way++) {
            NAME("%s, %s, %s", ns == FRAME ? "700D" : "1600", c ? "the audio clock stopped" : "the coder stopped", way_name[way]);
            talk(way, 700);
            if (c) clock_dead = true; else coder_dead = true;
            ms(LIMIT() + 60);
            CHECK(ts.txrx_mode == TRX_MODE_RX && tail_at && off_ms - tail_at <= LIMIT(), "TX %u ms after the release", ts.txrx_mode == TRX_MODE_TX ? now_ms - tail_at : off_ms - tail_at);
        }
}

static void again(int first, int way, int at)
{
    NAME("%s, %s again %d ms into the tail of %s", ns == FRAME ? "700D" : "1600", way_name[way], at, way_name[first]);
    talk(first, 700);
    to_tail(at);
    CHECK(in_tail(), "no tail");
    const uint32_t t0 = now_ms;
    mic_from = 15001;                /* the new over's speech */
    key(way, true);
    ms(1000);
    CHECK(unkeys == 1 && keyups == 2 && on_ms - t0 <= 20u, "%d unkeys, %d key-ups, the second after %u ms", unkeys, keyups, on_ms - t0);
    CHECK(ts.txrx_mode == TRX_MODE_TX, "the new over ended by itself");
    CHECK(air_n > 0 && air_first == 15001 + lost && air_gaps == 0, "the new over starts with %d, %d gaps", air_first, air_gaps);
    key(way, false);
    ms(LIMIT() + 60);
    CHECK(ts.txrx_mode == TRX_MODE_RX && air_n == mic_n - lost && air_last == 15000 + mic_n, "%d said, %d sent, the last %d", mic_n, air_n, air_last);
}

static void timer(void)             /* the TX timer, 40 s: it runs on through the tail and ends it */
{
    NAME("%s, the TX timer", ns == FRAME ? "700D" : "1600");
    rest();
    key(CAT, true);
    ms(39950);
    CHECK(ts.txrx_mode == TRX_MODE_TX, "off before its time");
    key(CAT, false);
    ms(20);
    CHECK(in_tail(), "no tail");
    ms(45);
    CHECK(ts.txrx_mode == TRX_MODE_RX && off_ms - on_ms <= 40010u, "%u ms of TX", off_ms - on_ms);
}

int main(void)
{
    for (int m = 0; m < 2; m++) {
        ns = m ? FRAME : 320;
        longest = 0;
        for (int way = 0; way < WAYS; way++)
            for (int len = way == MIC ? 1 : 13; len < 900; len += way == MIC ? 7 : 83) plain(way, len);
        printf("fdvtail: %s, the longest tail %u ms\n", m ? "700D" : "1600", longest);
        ends();
        caps();
        static const int at[] = { 0, 15, 50 };
        for (unsigned i = 0; i < 3; i++)
            for (int way = 0; way < WAYS; way++) { again(MIC, way, at[i]); again(way, way, at[i]); again(way, MIC, at[i]); }
        timer();
    }
    CHECK(air_after == 0, "%d blocks after the unkey", air_after);
    printf("fdvtail: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
