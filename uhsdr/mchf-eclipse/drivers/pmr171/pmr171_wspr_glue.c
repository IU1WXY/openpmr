/* PMR-171: WSPR receive (firmware/wspr), id 523's mode 7 (USB, the dial 1500 Hz below the
 * band's WSPR frequency). pmr171_ft8_glue.c opens it on the mode arena, so FT8, FT4 and JS8
 * wait while it holds it, and feeds it the tap's audio with UTC from fx_clock. The decode
 * runs a slice a main-loop pass (wspr_rx_step: the tables, a pass's peaks, or a candidate),
 * so the audio interrupt and the screen keep going; each slice is timed with the DWT cycle
 * counter into pmr171_wspr_time, read over SWD by its symbol. */
#include <stdio.h>
#include <string.h>
#include "uhsdr_board.h"
#ifndef PMR171_RX_ONLY   /* the sender's, UHSDR's own first: <stdbool.h> would change their bool */
#include "radio_management.h"
#include "audio_driver.h"
#include "txrefuse.h"
#include "pmr171_txrefuse_glue.h"
#include "pmr171_txprotect_glue.h"
#include "pmr171_txpolicy_glue.h"
#include "pmr171_meters_glue.h"
#include "pmr171_eepromcal_glue.h"
#endif
#include "arena.h"
#include "wspr.h"
#include "pmr171_wspr_glue.h"
#ifndef PMR171_RX_ONLY
#include "wspr_tx.h"
#include "sbflip.h"
#include "uikeys.h"
#include "pmr171_ft8_glue.h"
#include "pmr171_js8_glue.h"
#include "pmr171_keys_glue.h"
#include "pmr171_pttstop_glue.h"
#include "pmr171_crypt_clear.h"
#include "pmr171_wsprtx_glue.h"
#endif

#define WSPR_HITS 32u

volatile struct pmr171_wspr_time pmr171_wspr_time __attribute__((used));
static struct wspr_rx W;
static bool w_open, dec_on;
static uint32_t w_rate, w_div, w_acc_n;
static float w_acc;
static struct wspr_hit work[WSPR_HITS], shown[WSPR_HITS];
static int shown_n;
static uint32_t shown_gen, dec_t0, dec_end, slice_cyc;
static uint64_t dec_cyc;
static float heard[WSPR_MAX_CAND + WSPR_HITS];
static uint8_t heard_n;

bool Pmr171Wspr_Open(struct arena *a, uint32_t rate)
{
    if (w_open || rate < WSPR_FS || rate % WSPR_FS) return false;
    if (wspr_rx_open(&W, a) != WSPR_OK) return false;
    w_open = true;
    w_rate = rate;
    w_div = rate / WSPR_FS;
    w_acc = 0.0f;
    w_acc_n = 0;
    dec_on = false;
    shown_n = 0;
    heard_n = 0;
    pmr171_wspr_time.magic = PMR171_WSPR_MAGIC;
    pmr171_wspr_time.bytes = (uint32_t)wspr_rx_bytes();
    return true;
}

void Pmr171Wspr_Close(void)
{
    if (w_open) wspr_rx_close(&W);
    w_open = false;
    dec_on = false;
}

bool Pmr171Wspr_IsOpen(void) { return w_open; }

/* 12 kHz audio to the receiver. The window full, the decode has until half a second into the next slot, before
 * its stations start: counted from the audio's UTC, as sending over the window's end fills it late */
static void feed12(const float *x, uint32_t n, int64_t utc_ms)
{
    if (wspr_rx_feed(&W, x, n, utc_ms) != WSPR_EV_FULL) return;
    const int64_t late = utc_ms + n / (WSPR_FS / 1000u) - W.win_ms - WSPR_WIN_MS, left = WSPR_SLOT_MS - WSPR_WIN_MS + 500;
    dec_end = HAL_GetTick() + (uint32_t)(late <= 0 ? left : late < left ? left - late : 0);
}

/* to 12 kHz by averaging w_div samples (the band's 1.4-1.6 kHz is far below the fold) */
void Pmr171Wspr_Feed(const float *x, uint32_t n, int64_t utc_ms)
{
    if (!w_open) return;
    if (w_div == 1u) { feed12(x, n, utc_ms); return; }
    static float b[256];
    uint32_t m = 0, first = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (w_acc_n == 0u && m == 0u) first = i;
        w_acc += x[i];
        if (++w_acc_n < w_div) continue;
        b[m++] = w_acc / (float)w_div;
        w_acc = 0.0f;
        w_acc_n = 0;
        if (m == sizeof b / sizeof b[0] || i + 1u == n) {
            feed12(b, m, utc_ms + (int64_t)first * 1000 / (int64_t)w_rate);
            m = 0;
        }
    }
    if (m) feed12(b, m, utc_ms + (int64_t)first * 1000 / (int64_t)w_rate);
}

static uint32_t cyc_to(uint64_t c, uint32_t per_s) { return (uint32_t)(c * per_s / (SystemCoreClock ? SystemCoreClock : 1u)); }

void Pmr171Wspr_Run(bool tx)
{
    if (!w_open || tx || W.state != WSPR_RX_FULL) return;
    if (!dec_on) { dec_on = true; dec_t0 = HAL_GetTick(); dec_cyc = 0; slice_cyc = 0; }
    /* out of time: the list ends with what is read, so a slow decode never costs the next slot */
    if ((int32_t)(HAL_GetTick() - dec_end) > 0) W.spent = W.slices;
    const uint32_t c0 = DWT->CYCCNT;
    const int r = wspr_rx_step(&W, work, (int)WSPR_HITS);
    const uint32_t dc = DWT->CYCCNT - c0;
    dec_cyc += dc;
    if (dc > slice_cyc) slice_cyc = dc;
    if (r < 0) return;
    volatile struct pmr171_wspr_time *t = &pmr171_wspr_time;
    t->last_ms = cyc_to(dec_cyc, 1000u);
    if (t->last_ms > t->worst_ms) t->worst_ms = t->last_ms;
    t->wall_ms = HAL_GetTick() - dec_t0;
    if (t->wall_ms > t->wall_worst_ms) t->wall_worst_ms = t->wall_ms;
    t->slice_us = cyc_to(slice_cyc, 1000000u);
    if (t->slice_us > t->slice_worst_us) t->slice_worst_us = t->slice_us;
    t->hits = (uint32_t)r;
    t->cand = W.cand;
    t->slots++;
    memcpy(shown, work, (size_t)r * sizeof shown[0]);
    shown_n = r;
    heard_n = 0;
    for (unsigned i = 0; i < W.npk; i++) heard[heard_n++] = W.pk[i];
    for (int i = 0; i < r; i++) heard[heard_n++] = work[i].hz;   /* a weak one under a strong one, read in a later pass */
    shown_gen++;
    dec_on = false;
}

const struct wspr_hit *Pmr171Wspr_Decodes(int *n, uint32_t *gen)
{
    *gen = shown_gen;
    *n = w_open ? shown_n : 0;
    return *n ? shown : NULL;
}

unsigned Pmr171Wspr_Heard(const float **hz) { *hz = heard; return w_open ? heard_n : 0u; }

void Pmr171Wspr_Skip(void)
{
    if (w_open && W.state == WSPR_RX_REC) W.state = WSPR_RX_IDLE;   /* the next even minute starts a new one */
}

void Pmr171Wspr_StatusText(char *out, size_t cap)
{
    const uint32_t ms = pmr171_wspr_time.last_ms;
    if (dec_on) snprintf(out, cap, "decoding");
    else if (pmr171_wspr_time.slots) snprintf(out, cap, "decode %lu.%lu s", (unsigned long)(ms / 1000u), (unsigned long)(ms % 1000u / 100u));
    else snprintf(out, cap, "listening");
}

#ifndef PMR171_RX_ONLY
/* Sending WSPR beacons (firmware/wspr/wspr_tx.c): one key-up of 110.6 s, its audio from one second into an
 * even minute, through the same TX request and TX check as an FT8 send, the samples in the FT8 glue's TX audio hook.
 * Only on the WSPR page's mode, USB or LSB with DIG audio, with the clock set by GPS or the app, a call sign and grid,
 * and the tone inside a WSPR window (uikeys.h's dials). Any key, PTT, turn of the dial, trip, refusal or another
 * source's TX turns it off for good; so does a restart. A receive-only image has none of it. */
int32_t Pmr171UiKeys_XitHz(void);   /* pmr171_uikeys_glue.c */

#define TONE_LO   (WSPR_CENTER_HZ - WSPR_HALF_BW + WSPRT_EDGE_HZ)
#define TONE_HI   (WSPR_CENTER_HZ + WSPR_HALF_BW - WSPRT_EDGE_HZ)
#define MEAS_MS   5000u     /* the power is read from this long into a beacon */
#define MEAS_W    0.3f      /* under this the meter's watts say nothing (meters.h) */
#define KEY_EVENT_MS 300u   /* after a key's release: its event has come by then */

enum no { N_OK = 0, N_MODE, N_CLOCK, N_CALL, N_FIT, N_POWER, N_WINDOW };
static const char *const no_text[] = { NULL, "Needs USB or LSB with DIG audio", "Clock not set: GPS or the app sets it",
    "No call sign and grid: Settings, FT8 station", "WSPR can't send this call sign or grid", "Power not known: set it below",
    "Outside the WSPR windows" };

static struct wspr_run RUN;
static struct wspr_syn syn;
static volatile uint8_t tx_audio, tx_done;   /* as the JS8 glue's */
static bool asked;                           /* a key-up's own limit asked for, not keyed yet */
static bool run_lsb, live, once, key_ate;    /* live: on, its end not yet told; once: a "next" was sent */
static uint32_t txr0, trip0, key_ms, air_ms, msg_n;
static uint32_t dial0;
static uint16_t user_tone, air_hz;
static int8_t user_dbm = -1;
static struct { float sum; uint32_t n; } meas;
static struct { float mw; uint32_t mhz; uint16_t pwr_w; uint8_t level; } was;   /* the last beacon's watts, and at what setting */

/* the dial a key-up would use, XIT in it (the JS8 glue's tx_dial) */
static uint32_t tx_hz(void)
{
    const uint32_t d = is_splitmode() ? vfo[is_vfo_b() ? VFO_A : VFO_B].band[ts.band->band_mode].dial_value : df.tune_new;
    return txp_tx_hz(d, Pmr171UiKeys_XitHz());
}

/* the audio Hz (the receiver's, USB's) that land in the band's WSPR window from this dial; false: none do */
static bool window(uint16_t *lo, uint16_t *hi)
{
    const int32_t dial = (int32_t)tx_hz() - (ts.dmod_mode == DEMOD_LSB ? (int32_t)SBF_SPAN_HZ : 0);
    const uint32_t at = uk_wspr_dial((uint32_t)dial);
    const int32_t d = dial - (int32_t)at;
    if (at == 0u || d > 2 * WSPR_HALF_BW || d < -2 * WSPR_HALF_BW) return false;
    *lo = (uint16_t)(TONE_LO - (d < 0 ? d : 0));
    *hi = (uint16_t)(TONE_HI - (d > 0 ? d : 0));
    return *lo <= *hi;
}

/* the message's power: the user's figure, else the watts a key-up sends here (PwrShow: the figure set, held by the
 * band's most and the protections), from bench readings. Where those are only near ("about", a step), the last
 * beacon's by the meter at this setting and band goes first. by: where it comes from, for the panel. -1: not known */
static int dbm_now(char *by, size_t n)
{
    uint16_t dw, asked_dw;
    if (by) snprintf(by, n, "yours");
    if (user_dbm >= 0) return user_dbm;
    const wattset_show_t k = Pmr171EepromCal_PwrShow(RadioManagement_GetTXDialFrequency(), &dw, &asked_dw);
    const bool read = k == WATTSET_SHOW_SET || k == WATTSET_SHOW_MOST;
    if (!read && was.mw > 0.0f && was.mhz == tx_hz() / 1000000u && was.pwr_w == pmr171_pwr_w && was.level == ts.power_level) {
        if (by) snprintf(by, n, "by the meter");
        return wspr_dbm_near(was.mw);
    }
    if (by && !Pmr171EepromCal_PwrText(by, n)) snprintf(by, n, "by the step");
    return dw ? wspr_dbm_near((float)dw * 100.0f) : -1;   /* 0.1 W */
}

static bool mode_ok(void)
{
    return Pmr171Wspr_IsOpen() && (ts.dmod_mode == DEMOD_USB || ts.dmod_mode == DEMOD_LSB) && ts.tx_audio_source == TX_AUDIO_DIG;
}

static uint8_t not_now(struct wspr_bmsg *m)
{
    char call[12], grid[5];
    uint16_t lo, hi;
    if (!mode_ok()) return N_MODE;
    if (!Pmr171Ft8_ClockGood()) return N_CLOCK;
    Pmr171Js8_Me(call, grid);
    if (!call[0] || !grid[0]) return N_CALL;
    const int dbm = dbm_now(NULL, 0);
    memset(m, 0, sizeof *m);
    if (wspr_bmsg_set(m, call, grid, dbm < 0 ? 0 : dbm) != WSPR_OK || !m->n) return N_FIT;
    if (dbm < 0) return N_POWER;
    if (!window(&lo, &hi) || (user_tone && (user_tone < lo || user_tone > hi))) return N_WINDOW;
    return N_OK;
}

static uint16_t pick_tone(uint32_t rnd)
{
    uint16_t lo, hi;
    const float *h;
    if (user_tone) return user_tone;
    const unsigned n = Pmr171Wspr_Heard(&h);
    return window(&lo, &hi) ? wspr_free_tone(h, n, lo, hi, rnd) : 0u;
}

/* why a beacon can't be turned on now, asked again at each key-up; NULL when it can */
static const char *refused(void)
{
    struct wspr_bmsg m;
    const uint8_t no = not_now(&m);
    if (no) return no_text[no];
    if (Pmr171Crypt_ClearRefuse(PMR171_CRYPT_NO_WSPR)) return "Not with Crypt on";
    const txp_result_t p = Pmr171TxPolicy_Check(tx_hz(), ts.dmod_mode);
    if (RadioManagement_IsTxDisabled()) return txr_text(p == TXP_REFUSED_TX_LOCK ? TXR_TX_LOCK : TXR_TX_DISABLED);
    if (p != TXP_OK) return txr_text(txr_from_txp(p));
    const txpr_reason_t held = (txpr_reason_t)Pmr171TxProtect_KeyUpAnswer();
    return held != TXPR_OK ? txr_text(txr_from_txpr(held)) : NULL;
}

static void on(void)
{
    if (live) return;
    live = true;
    txr0 = pmr171_txr_count;
    trip0 = pmr171_txpr_trip_count;
}

const char *Pmr171WsprTx_Every(uint8_t every)
{
    if (every && !RUN.every) {
        const char *w = refused();
        if (w) return w;
    }
    if (!wspr_every_ok(every)) return "Not a choice";
    /* the seed: the press, to the clock cycle, so two radios turned on together part ways */
    wspr_run_set(&RUN, every, DWT->CYCCNT ^ (uint32_t)Pmr171Ft8_Utc());
    if (every) on();
    return NULL;
}

const char *Pmr171WsprTx_Next(void)
{
    if (wspr_run_keyed(&RUN)) return "Sending one now";
    const char *w = refused();
    if (w) return w;
    wspr_run_next(&RUN);
    on();
    return NULL;
}

void Pmr171WsprTx_ToneStep(int d)
{
    int t = user_tone ? (user_tone - TONE_LO) / 5 + 1 : 0;
    t += d;
    const int top = (TONE_HI - TONE_LO) / 5 + 1;
    user_tone = t <= 0 ? 0u : (uint16_t)(TONE_LO + 5 * ((t > top ? top : t) - 1));
}

void Pmr171WsprTx_PowerStep(int d)
{
    static const int8_t p[] = { -1, 0, 3, 7, 10, 13, 17, 20, 23, 27, 30, 33, 37, 40, 43 };
    int i = 0;
    while (p[i] != user_dbm) i++;
    i += d;
    user_dbm = p[i < 0 ? 0 : i >= (int)sizeof p ? (int)sizeof p - 1 : i];
}

void Pmr171WsprTx_View(struct pmr171_wsprtx_view *v)
{
    struct wspr_bmsg m;
    memset(v, 0, sizeof *v);
    Pmr171Js8_Me(v->call, v->grid);
    v->every = RUN.every;
    v->next = RUN.next;
    v->run = RUN.run;
    v->dbm_user = user_dbm >= 0;
    v->dbm = (int8_t)dbm_now(v->by, sizeof v->by);
    v->tone = user_tone;
    v->air_hz = air_hz;
    v->sent = RUN.sent;
    v->no = no_text[not_now(&m)];
    v->until_s = wspr_run_until(&RUN, Pmr171Ft8_Utc());
    if (RUN.run == WSPRT_SENDING) {
        const uint32_t gone = HAL_GetTick() - air_ms;
        v->left_s = gone < WSPRT_AIR_MS ? (int32_t)((WSPRT_AIR_MS - gone + 999u) / 1000u) : 0;
    }
}

_Bool Pmr171WsprTx_Keyed(void) { return wspr_run_keyed(&RUN); }
_Bool Pmr171WsprTx_Sending(void) { return RUN.run != WSPRT_IDLE; }
uint8_t Pmr171WsprTx_Audio(void) { return tx_audio == 2u && tx_done ? 1u : tx_audio; }
uint32_t Pmr171WsprTx_Fill(float *out, uint32_t n)
{
    const uint32_t got = wspr_syn_fill(&syn, out, n);
    if (got < n) tx_done = 1;
    return got;
}

int Pmr171WsprTx_PanelKey(unsigned key, int is_long, int on_screen)
{
    if (key_ate && key != UK_TURN) {            /* the press ended the beacon already: its own event does nothing else */
        if (!is_long) key_ate = false;
        return key != UK_PWR;
    }
    if (!wspr_run_keyed(&RUN) || (key == UK_TURN && !on_screen)) return false;   /* off the page a turn may be a list's: the dial's ends it */
    wspr_run_stop(&RUN, WSPRT_S_OTHER);
    return key != UK_PWR;
}

_Bool Pmr171WsprTx_Ended(const char **why)
{
    if (once && RUN.run == WSPRT_IDLE && RUN.stop == WSPRT_S_DONE) {
        once = live = false;
        *why = NULL;
        return true;
    }
    if (!live || RUN.run != WSPRT_IDLE) return false;
    live = once = false;
    const char *t = NULL;
    if (pmr171_txpr_trip_count != trip0) t = txr_text(txr_from_txpr((txpr_reason_t)pmr171_txpr_trip_last));
    else if (pmr171_txr_count != txr0) t = txr_text((txr_reason_t)pmr171_txr_last);
    switch (RUN.stop) {
    case WSPRT_S_USER:    *why = "Beacon off"; break;
    case WSPRT_S_REFUSED: *why = t && t[0] ? t : "Beacon off: TX refused"; break;
    case WSPRT_S_ENDED:   *why = t && t[0] ? t : "Beacon off: TX dropped"; break;
    case WSPRT_S_PTT:     *why = "Beacon off: PTT"; break;
    case WSPRT_S_OTHER:   *why = "Beacon off: a key or other TX"; break;
    case WSPRT_S_DIAL:    *why = "Beacon off: the dial moved"; break;
    case WSPRT_S_LATE:    *why = "Beacon off: missed its slot"; break;
    case WSPRT_S_NOT:     *why = no_text[RUN.no]; break;
    default:              *why = "Beacon off"; break;
    }
    return true;
}

/* the forward watts while the tone goes out: the next message's figure */
static void measure(uint32_t now)
{
    if (RUN.run != WSPRT_SENDING || now - air_ms < MEAS_MS || now - air_ms > WSPRT_AIR_MS || Pmr171Meters_VuUncal()) return;
    const float w = swrm.fwd_pwr;
    if (w >= 0.0f && w < 100.0f) { meas.sum += w; meas.n++; }
}
static void measured(void)
{
    const float w = meas.n ? meas.sum / (float)meas.n : 0.0f;
    if (w < MEAS_W) return;
    was.mw = w * 1000.0f;
    was.mhz = tx_hz() / 1000000u;
    was.pwr_w = pmr171_pwr_w;
    was.level = ts.power_level;
}

void Pmr171WsprTx_Tick(uint32_t now, int64_t off)
{
    static struct wspr_bmsg m;
    static uint8_t no_c;                            /* waiting: asked every 100 ms */
    static uint32_t no_ms, erases;
    const bool keyed = wspr_run_keyed(&RUN), run = RUN.run != WSPRT_IDLE;
    const bool wait = RadioManagement_TxWait(&erases);   /* first: it drops a request from before an erase's end */
    const uint8_t o = Pmr171Ft8_Others();
    if (!run && !tx_audio && !RUN.unkey && !RUN.off_wait) { key_ate = key_ate && (Pmr171Keys_Physical() != 0u || now - key_ms < KEY_EVENT_MS); return; }
    uint8_t no = N_OK;
    if (keyed) no = mode_ok() && (ts.dmod_mode == DEMOD_LSB) == run_lsb ? N_OK : N_MODE;   /* on the air: the dial has its own check */
    else if (run) {
        if (now - no_ms >= 100u) { no_ms = now; no_c = not_now(&m); }
        no = no_c;
    } else no_ms = now - 100u;
    measure(now);
    const uint8_t was_run = RUN.run;
    const struct wspr_run_in in = {
        .utc_ms = (int64_t)now + off, .tx_on = ts.txrx_mode == TRX_MODE_TX, .pending = ts.ptt_req, .audio_done = tx_done,
        .ptt = Pmr171PttStop_Taken(), .other = (o & 1u) != 0u, .other_tx = (o & 2u) != 0u,
        .dial = was_run == WSPRT_SENDING && df.tune_new != dial0, .wait = wait, .no = no,
    };
    uint32_t lead = 0;
    switch (wspr_run_tick(&RUN, &in, &lead)) {
    case WSPRT_KEY:
        tx_done = 0;
        tx_audio = 1;                               /* silence, not the PC's audio, while keyed for a beacon */
        run_lsb = ts.dmod_mode == DEMOD_LSB;
        txr0 = pmr171_txr_count;
        trip0 = pmr171_txpr_trip_count;
        no_c = not_now(&m);
        air_hz = no_c ? 0u : pick_tone(DWT->CYCCNT);
        /* built here, before the key-up: 162 symbols once, nothing on the air yet */
        if (air_hz && wspr_syn_prepare(&syn, m.data[msg_n % m.n], (float)air_hz, AUDIO_SAMPLE_RATE, 0, run_lsb) == 0
            && !RadioManagement_IsTxDisabled() && !Pmr171Crypt_ClearRefuse(PMR171_CRYPT_NO_WSPR)) {
            Pmr171Wspr_Skip();                      /* this slot is ours: its half-heard window isn't decoded */
            asked = Pmr171TxProtect_SendLimit(WSPRT_LIMIT_MS) != 0;
            if (asked)                              /* this key-up's own limit, over the user's TX timer; 0: no key-up */
                RadioManagement_Request_TxOn();     /* the TX check again in RadioManagement_SwitchTxRx */
        }
        break;
    case WSPRT_AUDIO:
        syn.lead = AUDIO_SAMPLE_RATE / 1000u * lead;
        asked = false;                              /* keyed: the limit is this key-up's */
        air_ms = now + lead;
        dial0 = df.tune_new;
        meas.sum = 0.0f;
        meas.n = 0;
        __DSB();
        tx_audio = 2;
        break;
    case WSPRT_UNKEY:
        tx_audio = 1;                               /* silence until TX is off */
        if (asked) (void)Pmr171TxProtect_SendLimit(0);   /* dropped before it keyed, by a key too: the ask taken back */
        asked = false;
        if (RUN.stop == WSPRT_S_DONE) { msg_n++; measured(); once = RUN.run == WSPRT_IDLE; }
        RadioManagement_Request_TxOff();
        break;
    default:
        break;
    }
    if (wspr_run_audio_free(&RUN, &in)) tx_audio = 0;
    const bool down = Pmr171Keys_Physical() != 0u;
    if (keyed && RUN.run == WSPRT_IDLE && (RUN.stop == WSPRT_S_OTHER || RUN.stop == WSPRT_S_PTT) && down) key_ate = true;
    if (down) key_ms = now;
    else if (key_ate && now - key_ms >= KEY_EVENT_MS) key_ate = false;
}
#endif
