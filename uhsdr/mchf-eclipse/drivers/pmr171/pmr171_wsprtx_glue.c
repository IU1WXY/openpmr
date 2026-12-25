/* PMR-171: sending WSPR beacons (firmware/wspr/wspr_tx.c): one key-up of 110.6 s, its audio from one second into an
 * even minute, through the same TX request and TX check as an FT8 send, the samples in the FT8 glue's TX audio hook.
 * Only on the WSPR page's mode, USB or LSB with DIG audio, with the clock set by GPS or the app, a call sign and grid,
 * and the tone inside a WSPR window (uikeys.h's dials). Any key, PTT, turn of the dial, trip, refusal or another
 * source's TX turns it off for good; so does a restart. A receive-only image has none of it. */
#ifndef PMR171_RX_ONLY
#include <stdio.h>
#include <string.h>
#include "uhsdr_board.h"
#include "radio_management.h"
#include "audio_driver.h"
#include "wspr_tx.h"
#include "sbflip.h"
#include "uikeys.h"
#include "txrefuse.h"
#include "pmr171_txrefuse_glue.h"
#include "pmr171_txprotect_glue.h"
#include "pmr171_txpolicy_glue.h"
#include "pmr171_meters_glue.h"
#include "pmr171_eepromcal_glue.h"
#include "pmr171_ft8_glue.h"
#include "pmr171_js8_glue.h"
#include "pmr171_keys_glue.h"
#include "pmr171_pttstop_glue.h"
#include "pmr171_crypt_clear.h"
#include "pmr171_wspr_glue.h"
#include "pmr171_wsprtx_glue.h"

int32_t Pmr171UiKeys_XitHz(void);   /* pmr171_uikeys_glue.c */
__attribute__((weak)) void Pmr171TxProtect_SendLimit(uint32_t ms) { (void)ms; }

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

/* the message's power: the user's figure, the last beacon's by the meter at this setting and band, or the watts set */
static int dbm_now(void)
{
    if (user_dbm >= 0) return user_dbm;
    if (was.mw > 0.0f && was.mhz == tx_hz() / 1000000u && was.pwr_w == pmr171_pwr_w && was.level == ts.power_level) return wspr_dbm_near(was.mw);
    return pmr171_pwr_w ? wspr_dbm_near((float)pmr171_pwr_w * 100.0f) : -1;   /* 0.1 W */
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
    const int dbm = dbm_now();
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
    v->dbm = (int8_t)dbm_now();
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
            Pmr171TxProtect_SendLimit(WSPRT_LIMIT_MS);
            RadioManagement_Request_TxOn();         /* the TX check again in RadioManagement_SwitchTxRx */
        }
        break;
    case WSPRT_AUDIO:
        syn.lead = AUDIO_SAMPLE_RATE / 1000u * lead;
        air_ms = now + lead;
        dial0 = df.tune_new;
        meas.sum = 0.0f;
        meas.n = 0;
        __DSB();
        tx_audio = 2;
        break;
    case WSPRT_UNKEY:
        tx_audio = 1;                               /* silence until TX is off */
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
