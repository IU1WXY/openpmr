/* SPDX-License-Identifier: GPL-3.0-or-later
 * wspr-send: WSPR beacons through the real pmr171_wspr_glue.c, FT8 glue and receiver, over the test's clock. Included by
 * test_send_glue.c, last, and run by its --wspr. The beacon's own samples, out of the TX audio hook, go through our decoder. */
#include "pmr171_wsprtx_glue.h"
#include "pmr171_wspr_glue.h"
#include "wspr_tx.h"
#include "uikeys.h"
#include "../sbflip/sbflip.h"
SWRMeter swrm;
uint16_t pmr171_pwr_w;
#include "../wattset/wattset.h"
wattset_show_t Pmr171EepromCal_PwrShow(uint32_t hz, uint16_t *dw, uint16_t *asked);   /* pmr171_eepromcal_glue.h: its switch names are pttkey.h numbers */
const char *Pmr171EepromCal_PwrText(char *out, size_t n);
static wattset_show_t ws_kind = WATTSET_SHOW_SET;   /* watts from bench readings */
static uint16_t ws_dw;                 /* the watts a key-up sends, held or a step's; 0: pmr171_pwr_w's */
uint32_t RadioManagement_GetTXDialFrequency(void) { return df.tune_new; }
wattset_show_t Pmr171EepromCal_PwrShow(uint32_t hz, uint16_t *dw, uint16_t *asked)
{
    CHECK(hz == df.tune_new, "the watts of the TX dial");
    *asked = 0; *dw = ws_dw ? ws_dw : pmr171_pwr_w;
    return *dw ? ws_kind : WATTSET_SHOW_STEP;
}
const char *Pmr171EepromCal_PwrText(char *out, size_t n)
{
    if (ws_kind == WATTSET_SHOW_STEP) return NULL;
    snprintf(out, n, "%sW", ws_dw == 50 ? "5" : "0.5");
    return out;
}
int Pmr171Meters_VuUncal(void) { return 0; }
static uint32_t limit_ms, limits, limit_at;
static bool limit_no;                  /* the TX protection refuses the ask */
int Pmr171TxProtect_SendLimit(uint32_t ms)
{
    if (ms) { limits++; limit_at = requests; }
    limit_ms = limit_no ? 0u : ms;
    return ms != 0u && !limit_no;
}
static float ws_air[114 * 12000];      /* one slot at 12 kHz */
static uint32_t ws_first, ws_off;      /* ms into the slot: the first sample that isn't silence, TX off */
static bool ws_pc;                     /* the PC's audio went out while keyed */
static uint32_t ws_into(void) { return (uint32_t)(Pmr171Ft8_Utc() % WSPR_SLOT_MS); }
/* ms on, the TX audio kept by its place in the slot */
static void ws_pass(uint32_t ms)
{
    for (uint32_t k = 0; k < ms; k += 10) {
        if (ts.ptt_req && !ts.tx_disable) { ts.txrx_mode = TRX_MODE_TX; ts.ptt_req = false; }
        const bool was = ts.txrx_mode == TRX_MODE_TX;
        float rx[120];
        for (int i = 0; i < 120; i++) rx[i] = 0.001f * (float)((i * 7919) % 13 - 6);
        if (!was) Pmr171Ft8_AudioTap(rx, 120, 12000);
        Pmr171Ft8_Tick();
        AudioSample_t a[480];
        for (int i = 0; i < 480; i++) a[i].l = a[i].r = 7;
        Pmr171Ft8_TxAudio(a, 480);
        const uint32_t into = ws_into();
        if (ts.txrx_mode == TRX_MODE_TX && into < 114000u) for (int i = 0; i < 120; i++) {
            ws_pc |= a[4 * i].l == 7;
            ws_air[into * 12u + (uint32_t)i] = (float)a[4 * i].l / (16384.0f * AUDIO_BIT_SCALE_UP);
            if (!ws_first && a[4 * i].l) ws_first = into;
        }
        if (was && ts.txrx_mode == TRX_MODE_RX) ws_off = into;
        now_ms += 10;
        if (now_ms < 10u) tick_hi += (uint64_t)1 << 32;
    }
}
static void ws_ready(void)
{
    static const uint8_t st[] = "K1ABC FN42";
    const char *w;
    ts.tx_disable = 0; ts.ptt_req = false; ts.txrx_mode = TRX_MODE_RX; keys = 0; mic = 0; ts.tune = 0;
    ts.dmod_mode = DEMOD_USB; ts.tx_audio_source = TX_AUDIO_DIG; ts.power_level = 20;
    df.tune_new = 14095600;
    pmr171_ft8_mode = 7;
    pmr171_pwr_w = 5;                  /* 0.5 W */
    ws_kind = WATTSET_SHOW_SET; ws_dw = 0;
    CHECK(Pmr171Ft8_SetStation(st, sizeof st - 1) == 0, "station");
    Pmr171WsprTx_Every(0);
    Pmr171Ft8_SetUtc(43200000u - 3000u);   /* 3 s before noon, an even minute */
    ws_pass(500);
    (void)Pmr171WsprTx_Ended(&w);
    memset(ws_air, 0, sizeof ws_air);
    ws_first = ws_off = 0; ws_pc = false;
}
static bool ws_says(const char *w, const char *want) { return w && strstr(w, want); }

static void test_wspr_send(void)
{
    static uint8_t mem[256u * 1024u] __attribute__((aligned(32)));
    static struct wspr_rx rx;
    struct pmr171_wsprtx_view v;
    struct wspr_hit h[4];
    struct arena a;
    const char *w;
    /* what stands in the way, asked for one at a time: nothing keys, and it says why */
    ws_ready();
    now_ms += FT8_CLOCK_KEEP_MS; ws_pass(20);
    CHECK(ws_says(Pmr171WsprTx_Next(), "Clock not set") && ws_says(Pmr171WsprTx_Every(5), "Clock not set"), "a clock set 12 h ago");
#define WS_NOT(set, want) do { ws_ready(); set; const uint32_t r0 = requests; const char *w_ = Pmr171WsprTx_Next(), *e_ = Pmr171WsprTx_Every(2); \
        CHECK(ws_says(w_, want) && ws_says(e_, want), "%s: '%s'", want, w_ ? w_ : "taken"); ws_pass(6000); CHECK(requests == r0 && !Pmr171WsprTx_Sending(), "%s: nothing keys", want); } while (0)
    WS_NOT(memset(pmr171_ft8_station, 0, 16), "No call sign");
    WS_NOT(pmr171_pwr_w = 0, "Power not known");
    WS_NOT(df.tune_new = 14074000, "Outside the WSPR windows");
    WS_NOT(df.tune_new = 5287200, "Outside the WSPR windows");   /* no 60 m window in the band list */
    WS_NOT(df.tune_new = 14095600 + 185, "Outside the WSPR windows");
    WS_NOT(ts.dmod_mode = DEMOD_CW, "Needs USB or LSB");
    WS_NOT(ts.tx_audio_source = TX_AUDIO_MIC, "Needs USB or LSB");
    WS_NOT(ts.tx_disable = 1, "TX");
    /* one beacon, on USB (the watts set) and on LSB (3 kHz up, the watts only near: the first one's by the meter): one key-up, its place in the slot, our decoder on its samples */
    for (int lsb = 0; lsb < 2; lsb++) {
        ws_ready();
        if (lsb) { ws_kind = WATTSET_SHOW_SET_NEAR; ts.dmod_mode = DEMOD_LSB; df.tune_new += 3000; ws_pass(200); }
        const uint32_t r0 = requests, l0 = limits;
        const int o0 = offs;
        swrm.fwd_pwr = 1.02f;
        CHECK(Pmr171WsprTx_Next() == NULL, "taken");
        Pmr171WsprTx_View(&v);
        CHECK(v.next && !v.every && v.dbm == (lsb ? 30 : 27) && !v.no && v.until_s >= 2 && v.until_s <= 4, "3 s to go: %d s, %d dBm", (int)v.until_s, v.dbm);
        ws_pass(60000);
        CHECK(requests == r0 + 1 && ts.txrx_mode == TRX_MODE_TX && Pmr171Ft8_Holding() && limits == l0 + 1 && limit_at == r0 && limit_ms <= 115000u, "keyed once, its limit asked first");
        ws_pass(60000);
        CHECK(requests == r0 + 1 && offs == o0 + 1 && ts.txrx_mode == TRX_MODE_RX && !Pmr171WsprTx_Sending(), "one key-up, off after it");
        CHECK(ws_first >= 1000 && ws_first <= 1020 && ws_off >= 111590 && ws_off <= 111640, "on the air %u to %u ms", (unsigned)ws_first, (unsigned)ws_off);
        CHECK(!ws_pc && Pmr171WsprTx_Ended(&w) && w == NULL && !Pmr171WsprTx_Ended(&w), "no PC audio; sent, told once");
        if (lsb) {                     /* LSB's audio as the receiver turns it: 3000 - f */
            static struct sbflip F;
            sbflip_init(&F, 12000);
            sbflip_run(&F, ws_air, sizeof ws_air / sizeof ws_air[0]);
        }
        arena_init(&a, mem, sizeof mem);
        wspr_rx_open(&rx, &a);
        CHECK(wspr_rx_feed(&rx, ws_air, sizeof ws_air / sizeof ws_air[0], 0) == WSPR_EV_FULL, "a slot");
        const int n = wspr_rx_decode(&rx, h, 4);
        wspr_rx_close(&rx);
        Pmr171WsprTx_View(&v);
        CHECK(n == 1 && !strcmp(h[0].call, "K1ABC") && !strcmp(h[0].grid, "FN42") && h[0].dbm == (lsb ? 30 : 27) && fabsf(h[0].hz - (float)v.air_hz) < 1.0f && fabsf(h[0].dt) < 0.1f,
              "%s: %d decodes, %s %s %d at %.1f (%u), dt %.2f", lsb ? "LSB" : "USB", n, h[0].call, h[0].grid, h[0].dbm, h[0].hz, v.air_hz, h[0].dt);
        CHECK(v.air_hz >= 1410 && v.air_hz <= 1590 && v.dbm == (lsb ? 30 : 27) && !v.dbm_user && !strcmp(v.by, lsb ? "by the meter" : "0.5W"),
              "the next one: %d dBm, %s", v.dbm, v.by);
        ws_kind = WATTSET_SHOW_SET_NEAR; Pmr171WsprTx_View(&v); CHECK(v.dbm == 30 && !strcmp(v.by, "by the meter"), "about: what the meter read, %d dBm, %s", v.dbm, v.by);
        ws_kind = WATTSET_SHOW_STEP; Pmr171WsprTx_View(&v); CHECK(v.dbm == 30, "a step: what the meter read, %d dBm", v.dbm);
        ts.power_level = 21; Pmr171WsprTx_View(&v); CHECK(v.dbm == 27, "another power: the watts set again, %d", v.dbm);
    }
    /* the watts a key-up really sends: held under the figure set, or a step's */
    ws_ready(); ws_dw = 50; pmr171_pwr_w = 100; Pmr171WsprTx_View(&v); CHECK(v.dbm == 37 && !strcmp(v.by, "5W") && !v.no, "10 W held to 5: %d dBm, %s", v.dbm, v.by);
    pmr171_pwr_w = 0; ws_kind = WATTSET_SHOW_STEP; Pmr171WsprTx_View(&v); CHECK(v.dbm == 37 && !strcmp(v.by, "by the step") && !v.no, "a step's: %d dBm, %s", v.dbm, v.by);
    /* the user's own figure and tone; a dial 60 Hz high leaves a narrower part of the window */
    ws_ready();
    Pmr171WsprTx_PowerStep(9); Pmr171WsprTx_ToneStep(19); Pmr171WsprTx_View(&v);
    CHECK(v.dbm == 27 && v.dbm_user && v.tone == 1500, "%d dBm, %u Hz", v.dbm, v.tone);
    Pmr171WsprTx_ToneStep(100); Pmr171WsprTx_View(&v); CHECK(v.tone == 1590 && !v.no, "the top");
    df.tune_new += 60; CHECK(ws_says(Pmr171WsprTx_Next(), "Outside"), "past the window's edge");
    Pmr171WsprTx_ToneStep(-100); Pmr171WsprTx_PowerStep(-100);
    for (int i = 0; i < 20; i++) { ws_ready(); df.tune_new += 60; Pmr171WsprTx_Next(); ws_pass(5000); Pmr171WsprTx_View(&v); CHECK(v.run == WSPRT_SENDING && v.air_hz >= 1410 && v.air_hz <= 1530, "%u Hz", v.air_hz); }
    /* every stop, waiting, keying and on the air: off in the next pass, for good */
    for (int st = 0; st < 3; st++) for (int i = 0; i < 9; i++) {
        static const char *const what[] = { "PTT", "a key", "the dial", "a trip", "CAT's TX", "another mode", "LSB", "the row", "the knob on the page" };
        ws_ready();
        CHECK(Pmr171WsprTx_Every(2) == NULL && Pmr171WsprTx_Next() == NULL, "on");
        ws_pass(st == 0 ? 500 : 2000);
        if (st) for (int k = 0; k < 2000 && !ts.ptt_req; k += 10) ws_pass(10);
        if (st == 2) ws_pass(30000);
        Pmr171WsprTx_View(&v);
        CHECK(v.run == (st == 0 ? WSPRT_WAIT : st == 1 ? WSPRT_KEYING : WSPRT_SENDING), "%s: state %u", what[i], v.run);
        if ((st == 0 && (i == 1 || i == 2 || i == 3 || i == 6 || i == 8)) || (st == 1 && (i == 2 || i == 3))) continue;
        const uint32_t r0 = requests;
        CHECK(Pmr171Ft8_Sending() == (st != 0), "PTT is a beacon's stop only from its key-up on (state %d)", st);
        if (st == 0 && i == 0) {               /* waiting: the press is the operator's own key-up, and the beacon goes off */
            const uint32_t l0 = limits;
            ts.ptt_req = true;
            ws_pass(300);
            CHECK(ts.txrx_mode == TRX_MODE_TX && !Pmr171WsprTx_Sending() && Pmr171WsprTx_Audio() == 0u && limits == l0, "PTT in the wait: on the air at once, its own audio and limit");
            ws_pass(130000);
            CHECK(ts.txrx_mode == TRX_MODE_TX && !Pmr171WsprTx_Sending(), "PTT held past the slot: the beacon does nothing to it");
            ts.txrx_mode = TRX_MODE_RX;
            CHECK(Pmr171WsprTx_Ended(&w) && w && w[0], "PTT in the wait: says why");
            ws_pass(130000);
            CHECK(requests == r0 && !Pmr171WsprTx_Sending(), "PTT in the wait: stays off");
            continue;
        }
        switch (i) {
        case 0: mic = 1; break;
        case 1: keys = 1; break;
        case 2: df.tune_new += 10; break;
        case 3: ts.txrx_mode = TRX_MODE_RX; break;
        case 4: cat_ptt = 1; break;
        case 5: pmr171_ft8_mode = 1; break;
        case 6: ts.dmod_mode = DEMOD_LSB; break;
        case 7: Pmr171WsprTx_Every(0); break;
        default: CHECK(Pmr171WsprTx_PanelKey(UK_TURN, 0, 1), "the turn is only the stop"); break;
        }
        const bool pend = ts.ptt_req;
        if (pend) ts.tx_disable = 1;           /* not up yet when the stop comes */
        ws_pass(20);
        ts.tx_disable = 0;
        CHECK(!Pmr171WsprTx_Sending() && !Pmr171WsprTx_Keyed() && !ts.ptt_req && ts.txrx_mode == TRX_MODE_RX, "%s, state %d: ended at once", what[i], st);
        if (st == 1) CHECK(limit_ms == 0u, "%s: the ask for a long key-up taken back", what[i]);
        if (i == 1) { CHECK(Pmr171WsprTx_PanelKey(UK_MENU, 0, 1) && !Pmr171WsprTx_PanelKey(UK_MENU, 0, 1), "the press was the stop; the next is its own"); }
        CHECK(Pmr171WsprTx_Ended(&w) && w && w[0], "%s: says '%s'", what[i], w ? w : "");
        mic = 0; keys = 0; cat_ptt = 0;
        pmr171_ft8_mode = 7; ts.dmod_mode = DEMOD_USB;
        ws_pass(130000);   /* past the next even minute */
        CHECK(requests == r0 && !Pmr171WsprTx_Sending(), "%s: stays off", what[i]);
    }
    /* the TX protection refuses the long key-up: nothing keys, and it is off */
    ws_ready(); limit_no = true;
    { const uint32_t q0 = requests; CHECK(Pmr171WsprTx_Next() == NULL, "taken"); ws_pass(8000);
      CHECK(requests == q0 && !Pmr171WsprTx_Sending() && Pmr171WsprTx_Ended(&w) && ws_says(w, "refused"), "no limit, no key-up: '%s'", w ? w : ""); }
    limit_no = false;
    /* one slot in 2 for 40 minutes: half of them sent, the receiver has the rest */
    ws_ready();
    const uint32_t r0 = requests, s0 = pmr171_wspr_time.slots;
    CHECK(Pmr171WsprTx_Every(2) == NULL, "on");
    ws_pass(2400000u + 2400u);
    Pmr171WsprTx_View(&v);
    const uint32_t tx = requests - r0, got = pmr171_wspr_time.slots - s0;
    CHECK(tx >= 9 && tx <= 11 && got >= 9 && tx + got >= 19 && tx + got <= 21, "%u sent, %u heard slots of 20", (unsigned)tx, (unsigned)got);
    printf("  WSPR: 40 minutes at one slot in 2: %u sent, %u received\n", (unsigned)tx, (unsigned)got);
    Pmr171WsprTx_Every(0); ws_pass(100);
    CHECK(ts.txrx_mode == TRX_MODE_RX && !Pmr171WsprTx_Sending(), "off");
    pmr171_ft8_mode = 0; ws_pass(20);
}
