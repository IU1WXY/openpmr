/* SPDX-License-Identifier: GPL-3.0-or-later
 * recall-keyed (#260, review-251b R7): the channel glue's Tick, its key queue and a scan's stop path
 * (pmr171_chanui_glue.c, cut out by the Makefile) with the real chanui and channel store; UHSDR's setters
 * are counted stubs. Keyed (TX, or a key-up asked): a channel key or knob step changes no mode, frequency,
 * filter, tone, TX VFO, power or channel, and the refusal shows at RX; BAND held saves nothing; the list
 * close waits for RX and then acts once; CAT 0x42 waits for RX and acts once; a scan stop's retune that comes in
 * TX is applied once at RX, and one that comes with the key-up asked lands at once; a move in TX wins over it; a
 * real scan's priority look (scan.c, scan_step renamed scan_step_real) goes back to the scan's channel on a key-up
 * the PTT handler holds (review-260). Each case runs in a child process, from the glue's start-up state. */
#define _GNU_SOURCE
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "channel_manager.h"
#include "chanui.h"
#include "scan.h"
#include "keys.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("    line %d: %s\n", __LINE__, #c); fails++; } } while (0)
#define STUB static __attribute__((unused))

/* UHSDR's side, as much as the cut-out functions read */
enum { DEMOD_USB = 0, DEMOD_LSB, DEMOD_CW, DEMOD_AM, DEMOD_SAM, DEMOD_FM, DEMOD_DIGI };
enum { TRX_MODE_RX = 0, TRX_MODE_TX = 1 };
#define PMR171_POWER_STEPS 25u
typedef uint8_t power_level_t;
typedef struct { uint32_t tune, size; } BandInfo;
static BandInfo band0;
static struct { uint8_t txrx_mode, ptt_req, dmod_mode, menu_mode, power_level, fm_sql_threshold; bool cw_lsb, tune, cw_text_entry, tx_stop_req;
                uint32_t fm_subaudible_tone_gen_select, fm_subaudible_tone_det_select; uint16_t filter_path;
                const BandInfo *band; } ts = { .band = &band0 };
static struct { uint32_t tune_new, tuning_step; } df;
static struct { struct { bool squelched; } fm_conf; } ads;
static struct { uint32_t s_count; } sm;
struct vfo_s { uint32_t dial_value; };
static struct vfo_s vfo_other;                 /* the TX VFO in split */
static uint8_t pmr171_scan_range, pmr171_scan_slevel;
static uint16_t pmr171_scan_from, pmr171_scan_to;

/* what the glue asked of UHSDR */
static unsigned n_mode, n_filter, n_tones, n_split, n_power, n_read, n_draw, n_step;
static const char *shown;                      /* the note the last draw showed */
static uint32_t now_ms;
static struct scan_out next_out;               /* what scan_step gives next */
static struct scan_in last_in;
static bool split_on;                          /* set_split's last: split on */

STUB uint32_t HAL_GetTick(void) { return now_ms; }
STUB uint8_t mode_to_cat(uint8_t d) { return d; }
STUB void set_mode(uint8_t d, uint8_t cw_lsb) { ts.dmod_mode = d; ts.cw_lsb = cw_lsb; n_mode++; }
STUB void set_cat_mode(uint8_t m) { ts.dmod_mode = m; n_mode++; }
STUB void set_tones(uint32_t gen, uint32_t det) { ts.fm_subaudible_tone_gen_select = gen; ts.fm_subaudible_tone_det_select = det; n_tones++; }
STUB void set_split(uint32_t rx, uint32_t tx) { vfo_other.dial_value = tx; split_on = tx && tx != rx; n_split++; }
STUB void set_filter_path(uint16_t p) { ts.filter_path = p; n_filter++; }
STUB bool is_splitmode(void) { return false; }
STUB struct vfo_s *other_vfo(void) { return &vfo_other; }
STUB uint32_t Pmr171Tune_Clamp(uint32_t hz) { return hz; }
STUB uint32_t Pmr171BandPull_Recall(uint32_t hz) { return hz; }
STUB uint8_t Pmr171EepromCal_PowerSteps(void) { return 0; }
STUB void RadioManagement_SetPowerLevel(const BandInfo *b, power_level_t p) { (void)b; ts.power_level = p; n_power++; }
STUB uint8_t RadioManagement_PowerStepSet(void) { n_read++; return 0; }   /* read_vfo: a save from the radio */
STUB void UiDriver_UpdateDisplayAfterParamChange(void) {}
STUB void Pmr171UiKeys_UncoverClear(int x, int w) { (void)x; (void)w; }
static bool real_scan;                         /* scan.c's own step */
struct scan_out scan_step_real(struct scan *s, const struct scan_in *in);
struct scan_out scan_step(struct scan *s, const struct scan_in *in)
{
    last_in = *in; n_step++;
    if (real_scan) return scan_step_real(s, in);
    (void)s; return next_out;
}

#include CKG_DECL
STUB void scan_begin(bool mem) { (void)mem; }
STUB void draw(void) { n_draw++; shown = cui_note; cui_note = NULL; }
#include CKG_FN

/* recall-keyed-7: radio_management.c's PTT request (cut out by the Makefile, as test_pttwait's) over the real
 * KeyUpWait, with the settings recorded at the TX switch */
enum { TXSW_BY_OTHER, TXSW_BY_LINE };
enum { TXP_OK, TXP_REFUSED_TX_LOCK };
enum { TXR_TX_LOCK = 1, TXR_TX_DISABLED };
static uint8_t tx_by = TXSW_BY_OTHER;
STUB bool RadioManagement_IsTxDisabled(void) { return false; }
STUB bool Board_PttDahLinePressed(void) { return true; }
STUB int Pmr171Tuner_KeyWaiting(void) { return 0; }
STUB int Pmr171TxPolicy_Check(uint32_t hz, uint8_t m) { (void)hz; (void)m; return TXP_OK; }
STUB void Pmr171TxRefuse_Note(int r) { (void)r; }
static struct { int n; uint32_t hz, tx_vfo, tone; uint8_t mode, power; bool split, txoff; } keyed_on;
STUB void RadioManagement_SwitchTxRx(uint8_t m, bool tune)
{
    (void)tune;
    if (m == TRX_MODE_TX) {
        keyed_on.n++; keyed_on.hz = df.tune_new; keyed_on.tx_vfo = vfo_other.dial_value;
        keyed_on.tone = ts.fm_subaudible_tone_gen_select; keyed_on.mode = ts.dmod_mode; keyed_on.power = ts.power_level;
        keyed_on.split = split_on; keyed_on.txoff = chanui_tx_off(&cui);
    }
    ts.txrx_mode = m;
}
static void ptt_pass(void)
{
#define PMR171_BOARD 1
#include CKG_REQ
#undef PMR171_BOARD
}

/* the channel store: 5 FM simplex, 9 a repeater pair in another mode */
static chan_record_t ROM[CHAN_COUNT];
static void ld(uint16_t i, chan_record_t *r) { *r = ROM[i]; }
static int st(uint16_t i, const chan_record_t *r) { ROM[i] = *r; return 0; }
static uint8_t bandof(uint32_t hz) { return hz >= 100000000u ? 2 : 1; }
static uint8_t EXT[CHAN_COUNT][CHAN_EXT_SIZE];   /* the channels' extension: a stored power */
static bool ldx(uint16_t i, uint8_t e[CHAN_EXT_SIZE]) { memcpy(e, EXT[i], CHAN_EXT_SIZE); return EXT[i][0] != 0; }
static int stx(uint16_t i, const uint8_t e[CHAN_EXT_SIZE]) { (void)i; (void)e; return 0; }
static const struct chan_backend BE = { ld, st, bandof, ldx, stx, NULL };
static void put(uint16_t i, uint32_t rx, uint32_t tx, uint8_t mode, uint32_t tone, uint16_t filt)
{
    memset(&ROM[i], 0, sizeof ROM[i]);
    ROM[i].rx_hz = rx; ROM[i].tx_hz = tx; ROM[i].rx_mode = ROM[i].tx_mode = mode;
    ROM[i].tx_ctcss = ROM[i].rx_ctcss = tone; ROM[i].filter_path = filt;
    strncpy(ROM[i].name, "TEST", CHAN_NAME_LEN);
}

static void rx(void)    { ts.txrx_mode = TRX_MODE_RX; ts.ptt_req = 0; }
static void tx(void)    { ts.txrx_mode = TRX_MODE_TX; ts.ptt_req = 0; }
static void asked(void) { ts.txrx_mode = TRX_MODE_RX; ts.ptt_req = 1; }   /* PTT asked, the switch not run */
static void tick(void)  { now_ms += 10; Pmr171ChanUi_Tick(); }
static void key(uint8_t kind, uint8_t code) { Pmr171ChanUi_KeyEvent(kind, code); }

struct snap { unsigned mode, filter, tones, split, power, read; uint32_t hz, tx_vfo; uint8_t state, list; uint16_t cur, on; };
static struct snap snap(void)
{
    const struct snap s = { n_mode, n_filter, n_tones, n_split, n_power, n_read, df.tune_new, vfo_other.dial_value,
                            cui.state, cui.list, cui.cur, cui.on };
    return s;
}
static bool same(struct snap a, struct snap b)
{
    return a.mode == b.mode && a.filter == b.filter && a.tones == b.tones && a.split == b.split && a.power == b.power &&
           a.read == b.read && a.hz == b.hz && a.tx_vfo == b.tx_vfo && a.state == b.state && a.list == b.list &&
           a.cur == b.cur && a.on == b.on;
}

/* the radio on 7.074 MHz USB in the VFO, the glue started; chan: then channel mode on 5 by CAT 0x42 at RX */
static void setup(bool chan)
{
    memset(ROM, 0, sizeof ROM);
    memset(EXT, 0, sizeof EXT);
    put(5, 146520000u, 146520000u, 5, 12, 40);
    put(9, 147000000u, 147600000u, 2, 20, 41);
    chan_init(&BE);
    df.tune_new = 7074000u; ts.dmod_mode = DEMOD_USB; ts.power_level = 2;
    rx();
    tick();
    if (!chan) return;
    Pmr171ChanUi_CatMode(1);
    tick();
    CHECK(cui.state == CUI_CHAN && cui.cur == 5 && df.tune_new == 146520000u);
}

static void c_keys(void)   /* channel keys and the knob keyed: dropped, the note at RX */
{
    setup(true);
    const struct snap a = snap();
    static const uint8_t codes[] = { KEY_UP, KEY_DOWN, KEY_RIGHT, KEY_LEFT, KEY_MENU, KEY_AB };
    asked();                                                        /* the key-up's order: asked, TX, RX */
    key(KEYS_EV_SHORT, KEY_UP); Pmr171ChanUi_Turn(-1); tick(); CHECK(same(a, snap()));
    tx();
    for (unsigned i = 0; i < sizeof codes; i++) { key(KEYS_EV_SHORT, codes[i]); tick(); CHECK(same(a, snap())); }
    Pmr171ChanUi_Turn(1); tick(); CHECK(same(a, snap()));
    shown = NULL;
    rx();
    tick();
    CHECK(same(a, snap()));                                         /* refused, not held */
    CHECK(shown && !strcmp(shown, "Channel keys do nothing in TX"));
    tick(); CHECK(same(a, snap()));
    key(KEYS_EV_SHORT, KEY_UP); tick();                             /* at RX the keys work */
    CHECK(cui.cur == 9 && df.tune_new == 147000000u && vfo_other.dial_value == 147600000u);
}

static void c_band_held(void)   /* BAND held keyed in the VFO: no save, no list */
{
    setup(false);
    const struct snap a = snap();
    tx();
    key(KEYS_EV_LONG, KEY_BAND); tick(); CHECK(same(a, snap()));
    tick(); CHECK(same(a, snap()));
    asked();
    key(KEYS_EV_LONG, KEY_BAND); tick(); CHECK(same(a, snap()));
    rx();
    tick(); CHECK(same(a, snap()) && cui.state == CUI_VFO && !chanui_in_list(&cui));
    key(KEYS_EV_LONG, KEY_BAND); tick();                            /* at RX it saves and opens the list */
    CHECK(n_read == a.read + 1 && chanui_in_list(&cui));
}

static void c_list_close(void)   /* the list up at key-up: closed, its recall once at RX */
{
    setup(true);
    key(KEYS_EV_LONG, KEY_BAND); tick();
    CHECK(chanui_in_list(&cui));
    const struct snap a = snap();
    tx();
    tick();
    CHECK(!chanui_in_list(&cui));
    CHECK(n_mode == a.mode && n_split == a.split && n_tones == a.tones && n_filter == a.filter && df.tune_new == a.hz);
    asked();
    tick();
    CHECK(n_mode == a.mode && n_split == a.split && n_tones == a.tones && n_filter == a.filter);
    rx();
    tick();
    CHECK(n_split == a.split + 1 && n_mode == a.mode + 1 && cui.state == CUI_CHAN && df.tune_new == 146520000u);
    const struct snap b = snap();
    tick(); tick(); CHECK(same(b, snap()));
}

static void c_cat(void)   /* CAT 0x42 keyed: waits, acts once at RX; with the menu up refused */
{
    setup(false);
    const struct snap a = snap();
    asked();
    Pmr171ChanUi_CatMode(1); tick(); CHECK(same(a, snap()));
    tx();
    Pmr171ChanUi_CatMode(1); tick(); CHECK(same(a, snap()));
    tick(); CHECK(same(a, snap()) && cui.state == CUI_VFO);
    rx();
    tick();                                                         /* at RX it acts, once */
    CHECK(cui.state == CUI_CHAN && df.tune_new == 146520000u);
    const struct snap b = snap();
    tick(); tick(); CHECK(same(b, snap()));
    ts.menu_mode = 1;
    Pmr171ChanUi_CatMode(0); tick(); CHECK(same(b, snap()));
    ts.menu_mode = 0;
    tick(); CHECK(same(b, snap()) && cui.state == CUI_CHAN);      /* refused, not held */
}

static void c_scan_stop(void)   /* a PTT stop's retune to the scan's channel in TX: held, applied once at RX */
{
    setup(true);
    sc_mem = 1;
    chanui_scan_state(&cui, true, SCAN_STOP_NONE, SCAN_NO_MEM);
    CHECK(cui.scanning);
    next_out = (struct scan_out){ .active = true, .mem = 5, .hz = 146520000u };
    tick();
    const struct snap a = snap();
    const unsigned steps = n_step;
    tx();
    next_out = (struct scan_out){ .active = false, .retune = true, .hz = 147000000u, .mode = 2, .mem = 9, .stop = SCAN_STOP_PTT };
    tick();
    CHECK(n_step == steps + 1 && last_in.ptt && !cui.scanning);
    CHECK(n_mode == a.mode && df.tune_new == a.hz && cui.on == a.on && n_split == a.split);
    tick();
    asked();
    tick();
    CHECK(n_mode == a.mode && df.tune_new == a.hz && cui.on == a.on);
    rx();
    tick();
    CHECK(n_mode == a.mode + 1 && ts.dmod_mode == 2 && df.tune_new == 147000000u && cui.on == 9);
    CHECK(n_split == a.split && n_tones == a.tones);                /* a PTT stop recalls nothing more */
    const struct snap b = snap();
    tick(); tick(); CHECK(same(b, snap()));
}

static void scan_on(void)   /* a channel scan on 5, as scan_begin leaves it, steps faked */
{
    setup(true);
    sc_mem = 1;
    chanui_scan_state(&cui, true, SCAN_STOP_NONE, SCAN_NO_MEM);
    next_out = (struct scan_out){ .active = true, .mem = 5, .hz = 146520000u };
    tick();
}
static void c_scan_asked(void)   /* the scan's return arrives with the key-up asked: it lands at once, before the switch */
{
    scan_on();
    const struct snap a = snap();
    asked();
    next_out = (struct scan_out){ .active = false, .retune = true, .hz = 147000000u, .mode = 2, .mem = 9, .stop = SCAN_STOP_PTT };
    tick();
    CHECK(last_in.ptt && !cui.scanning);
    CHECK(n_mode == a.mode + 1 && ts.dmod_mode == 2 && df.tune_new == 147000000u && cui.on == 9 && ts.ptt_req);
    const struct snap b = snap();
    tx(); tick(); CHECK(same(b, snap()));
    rx(); tick(); tick(); CHECK(same(b, snap()));                  /* not again at RX */
}
static void c_scan_moved(void)   /* a move made in TX wins over the scan's held return */
{
    scan_on();
    const struct snap a = snap();
    tx();
    next_out = (struct scan_out){ .active = false, .retune = true, .hz = 147000000u, .mode = 2, .mem = 9, .stop = SCAN_STOP_PTT };
    tick();
    CHECK(!cui.scanning && df.tune_new == a.hz);
    df.tune_new = 7100000u;                                         /* the dial, CAT or an app, in TX */
    Pmr171ChanUi_FreqMoved(146520000u, 7100000u);
    tick();
    rx(); tick(); tick();
    CHECK(df.tune_new == 7100000u && n_mode == a.mode && cui.state == CUI_VFO);
}
static void c_scan_ptt_full(void)   /* review-260b 2: a PTT stop of a memory scan at RX recalls the channel in full */
{
    scan_on();
    CHECK(Pmr171ChanUi_KeyUpWait());                                /* a key-up waits for the stop */
    const struct snap a = snap();
    asked();
    next_out = (struct scan_out){ .active = false, .mem = 9, .stop = SCAN_STOP_PTT };   /* outside a look: no retune */
    tick();
    CHECK(!cui.scanning && !Pmr171ChanUi_KeyUpWait() && ts.ptt_req);
    CHECK(cui.on == 9 && df.tune_new == 147000000u && ts.dmod_mode == 2 && n_mode == a.mode + 1);
    CHECK(n_tones == a.tones + 1 && ts.fm_subaudible_tone_gen_select == 20 && n_split == a.split + 1
          && vfo_other.dial_value == 147600000u);                 /* tones and split: channel 9's */
    rx();                                                           /* a look's return: recalled once, not retuned too */
    chanui_scan_state(&cui, true, SCAN_STOP_NONE, SCAN_NO_MEM);
    next_out = (struct scan_out){ .active = true, .mem = 5, .hz = 146520000u };
    tick();
    const struct snap b = snap();
    asked();
    next_out = (struct scan_out){ .active = false, .retune = true, .hz = 147000000u, .mode = 2, .mem = 9, .stop = SCAN_STOP_PTT };
    tick();
    CHECK(cui.on == 9 && n_mode == b.mode + 1 && n_tones == b.tones + 1 && n_split == b.split + 1);
    setup(false);                                                   /* recall-keyed-7: a band scan holds every key-up */
    sc_mem = 0;
    chanui_scan_state(&cui, true, SCAN_STOP_NONE, SCAN_NO_MEM);
    CHECK(Pmr171ChanUi_KeyUpWait());
    chanui_scan_state(&cui, false, SCAN_STOP_NONE, SCAN_NO_MEM);
}
static void c_scan_vfo_txoff(void)   /* review-260c 1: a memory scan from the VFO, a PTT stop: 9's TX row and power */
{
    for (int off = 1; off >= 0; off--) {                            /* 9 with its TX off, then on */
        setup(false);
        if (off) ROM[9].flags |= CHAN_FLAG_TX_OFF;
        EXT[9][0] = CHANUI_EXT_VERSION; EXT[9][CHANUI_EXT_POWER] = 4u;  /* stored power 4 of 5 */
        sc_mem = 1;
        chanui_scan_state(&cui, true, SCAN_STOP_NONE, SCAN_NO_MEM);
        next_out = (struct scan_out){ .active = true, .retune = true, .mem = 9, .hz = 147000000u, .mode = 2 };
        tick();
        CHECK(cui.state == CUI_VFO && cui.on == 9 && chanui_tx_off(&cui) == off);
        CHECK(Pmr171ChanUi_KeyUpWait());
        asked();
        next_out = (struct scan_out){ .active = false, .mem = 9, .stop = SCAN_STOP_PTT };
        tick();
        CHECK(!cui.scanning && !Pmr171ChanUi_KeyUpWait() && ts.ptt_req && cui.state == CUI_VFO);
        CHECK(cui.on == 9 && df.tune_new == 147000000u && ts.dmod_mode == 2 && vfo_other.dial_value == 147600000u);
        CHECK(chanui_tx_off(&cui) == off);                         /* the handler refuses on it (rm:1569), or keys */
        CHECK(ts.power_level == CHANUI_POWERS - 4u);                /* at 9's stored power */
    }
}
static void c_look_gone(void)   /* review-260c 2: a look return to a channel emptied in the look: the scan's own */
{
    scan_on();                                                      /* channel mode on 5 */
    ROM[9].flags |= CHAN_FLAG_TX_OFF;
    EXT[9][0] = CHANUI_EXT_VERSION; EXT[9][CHANUI_EXT_POWER] = 1u;
    const uint8_t pw = ts.power_level;
    next_out = (struct scan_out){ .active = true, .retune = true, .mem = 9, .hz = 147000000u, .mode = 2 };
    tick();                                                         /* the look on the priority channel 9 */
    CHECK(df.tune_new == 147000000u && ts.dmod_mode == 2 && chanui_tx_off(&cui));
    ROM[5].rx_hz = 0;                                               /* 5 cleared during the look */
    asked();
    next_out = (struct scan_out){ .active = false, .retune = true, .hz = 146520000u, .mode = 5, .mem = 5, .stop = SCAN_STOP_PTT };
    tick();
    CHECK(!cui.scanning && ts.ptt_req);
    CHECK(df.tune_new == 146520000u && ts.dmod_mode == 5);          /* not the priority channel's */
    CHECK(!chanui_tx_off(&cui) && ts.power_level == pw);           /* nor its TX row or power */
}
static void c_cat_sweep(void)   /* review-260c 3: a CAT 0x42 held in TX, the SWR sweep's own step: still acts at RX */
{
    setup(false);
    tx(); ts.tune = true;
    Pmr171ChanUi_CatMode(1); tick();
    df.tune_new = 7100000u;
    Pmr171ChanUi_FreqMoved(7074000u, 7100000u);                     /* swrsweep_glue's step */
    tick();
    ts.tune = false; rx(); tick();
    CHECK(cui.state == CUI_CHAN && df.tune_new == 146520000u);
}
static void c_cat_moved(void)   /* review-260b 3: a CAT 0x42 held in TX from the VFO, then a move in TX: dropped */
{
    setup(false);
    tx();
    Pmr171ChanUi_CatMode(1); tick();
    df.tune_new = 7100000u;                                         /* CAT, the dial or an app, in TX */
    Pmr171ChanUi_FreqMoved(7074000u, 7100000u);
    tick();
    rx(); tick(); tick();
    CHECK(cui.state == CUI_VFO && df.tune_new == 7100000u);
    asked();                                                        /* the same with the key-up only asked */
    Pmr171ChanUi_CatMode(1); tick();
    df.tune_new = 7120000u;
    Pmr171ChanUi_FreqMoved(7100000u, 7120000u);
    rx(); tick(); tick();
    CHECK(cui.state == CUI_VFO && df.tune_new == 7120000u);
    Pmr171ChanUi_CatMode(1); tick();                                /* at RX it still acts */
    CHECK(cui.state == CUI_CHAN && df.tune_new == 146520000u);
}
static void c_scan_moved_vfo(void)   /* review-260b 4: a band scan's held return, then a move in TX: the move wins */
{
    setup(false);
    sc_mem = 0;
    chanui_scan_state(&cui, true, SCAN_STOP_NONE, SCAN_NO_MEM);
    next_out = (struct scan_out){ .active = true, .mem = SCAN_NO_MEM, .hz = 7080000u };
    tick();
    tx();
    next_out = (struct scan_out){ .active = false, .retune = true, .hz = 7074000u, .mode = DEMOD_USB, .mem = SCAN_NO_MEM, .stop = SCAN_STOP_PTT };
    tick();
    CHECK(!cui.scanning);
    df.tune_new = 7100000u;
    Pmr171ChanUi_FreqMoved(7080000u, 7100000u);
    rx(); tick(); tick();
    CHECK(df.tune_new == 7100000u && cui.state == CUI_VFO);
}
static bool only5(void *ctx, uint16_t i, struct scan_target *t)
{
    (void)ctx;
    if (i != 5) return false;
    t->hz = 146520000u; t->mode = 5;
    return true;
}
static void c_prio_look(void)   /* scan.c's own step: a key-up asked in the priority look goes back to 5, TX row on */
{
    setup(true);
    ROM[9].flags |= CHAN_FLAG_TX_OFF;                               /* the priority channel has its TX off */
    real_scan = true;
    ts.fm_sql_threshold = 5; ads.fm_conf.squelched = true;          /* nothing heard */
    struct scan_cfg c;
    scan_defaults(&c);
    CHECK(scan_start_memory(&cui_scan, &c, only5, NULL, CHAN_COUNT, 5, now_ms) == 0);
    const struct scan_target pt = { 147000000u, 2 };
    scan_set_priority(&cui_scan, &pt);
    scan_set_priority_mem(&cui_scan, 9);
    sc_mem = 1; sc_last = SCAN_NO_MEM;
    chanui_scan_state(&cui, true, SCAN_STOP_NONE, SCAN_NO_MEM);
    for (int i = 0; i < 1000 && !cui_scan.on_prio; i++) { CHECK(Pmr171ChanUi_KeyUpWait()); tick(); }
    CHECK(cui_scan.on_prio && Pmr171ChanUi_KeyUpWait());
    CHECK(df.tune_new == 147000000u && cui.on == 9 && chanui_tx_off(&cui));   /* a key-up now: the priority row */
    asked();                                                        /* the PTT handler holds it (test_pttwait) */
    tick();
    CHECK(!cui.scanning && !Pmr171ChanUi_KeyUpWait() && ts.ptt_req);  /* the hold ends: the handler keys */
    CHECK(df.tune_new == 146520000u && ts.dmod_mode == 5 && cui.on == 5 && !chanui_tx_off(&cui));
    const struct snap b = snap();
    tx(); tick(); rx(); tick(); tick();
    CHECK(same(b, snap()));
}
static void c_keys_asked(void)   /* a key in the asked window only: its note waits for RX, drawn once */
{
    setup(true);
    const struct snap a = snap();
    shown = NULL;
    asked();
    key(KEYS_EV_SHORT, KEY_UP); tick(); CHECK(same(a, snap()));
    CHECK(shown == NULL);                                           /* not before the TX screen */
    tx(); tick(); CHECK(shown == NULL);
    const unsigned d = n_draw;
    rx(); tick();
    CHECK(same(a, snap()));
    CHECK(shown && !strcmp(shown, "Channel keys do nothing in TX"));
    CHECK(n_draw == d + 1u);
    shown = NULL; tick(); CHECK(shown == NULL && n_draw == d + 1u);   /* once */
    asked(); key(KEYS_EV_SHORT, KEY_UP); tick();                    /* a key-up asked and refused: back to RX */
    CHECK(shown == NULL);
    rx(); tick();
    CHECK(same(a, snap()));
    CHECK(shown && !strcmp(shown, "Channel keys do nothing in TX"));
}

/* recall-keyed-7: the main loop's order: the PTT handler, the Tick, the handler again */
static void key_up(void) { keyed_on.n = 0; asked(); ptt_pass(); tick(); ptt_pass(); }
/* recall-keyed-7: scan.c's own steps through the PTT handler; 5 and 9 while stored */
static bool rom_mem(void *ctx, uint16_t i, struct scan_target *t)
{
    (void)ctx;
    if ((i != 5 && i != 9) || !ROM[i].rx_hz) return false;
    t->hz = ROM[i].rx_hz; t->mode = ROM[i].rx_mode;
    return true;
}
static void quiet(void) { ts.fm_sql_threshold = 5; ads.fm_conf.squelched = true; sm.s_count = 0; pmr171_scan_slevel = 9; }
static void row9(void)   /* 9: TX off, stored power 4 of 5 */
{
    ROM[9].flags |= CHAN_FLAG_TX_OFF;
    EXT[9][0] = CHANUI_EXT_VERSION; EXT[9][CHANUI_EXT_POWER] = 4u;
}
static void band_to_prio(void)   /* a band scan on 40 m USB from the VFO, priority 9, up to its look */
{
    setup(false);
    row9();
    act(CUI_A_SCAN_BAND);
    real_scan = true;
    quiet();
    struct scan_cfg c;
    scan_defaults(&c);
    CHECK(scan_start_band(&cui_scan, &c, 7000000u, 7300000u, 1000u, DEMOD_USB, 7074000u, now_ms) == 0);
    const struct scan_target pt = { 147000000u, 2 };
    scan_set_priority(&cui_scan, &pt);
    scan_set_priority_mem(&cui_scan, 9);
    sc_mem = 0; sc_last = SCAN_NO_MEM;
    chanui_scan_state(&cui, true, SCAN_STOP_NONE, SCAN_NO_MEM);
    for (int i = 0; i < 1000 && !cui_scan.on_prio; i++) tick();
    CHECK(cui_scan.on_prio && df.tune_new == 147000000u && Pmr171ChanUi_KeyUpWait());
}
static bool on9(void)   /* the key-up went out on 9 in full */
{
    return keyed_on.n == 1 && keyed_on.hz == 147000000u && keyed_on.mode == 2 && keyed_on.tone == 20 && keyed_on.split
           && keyed_on.tx_vfo == 147600000u && keyed_on.txoff && keyed_on.power == CHANUI_POWERS - 4u && cui.on == 9;
}
static void k_band_prio(void)   /* review-260d 1: a band scan held on its priority channel: 9 recalled in full */
{
    band_to_prio();
    ads.fm_conf.squelched = false; sm.s_count = 40;                 /* 9 heard */
    for (int i = 0; i < 1000 && cui_scan.phase != SCAN_HOLD; i++) tick();
    CHECK(cui_scan.phase == SCAN_HOLD && cui_scan.on_prio);
    key_up();
    CHECK(!cui.scanning);
    CHECK(on9());
}
static void k_band_look(void)   /* a key-up in a band scan's look: the band's frequency, the VFO's settings */
{
    band_to_prio();
    const uint32_t back = cui_scan.ret.hz;
    key_up();
    CHECK(!cui.scanning && keyed_on.n == 1 && keyed_on.hz == back && keyed_on.mode == DEMOD_USB);
    CHECK(keyed_on.tone == 0 && !keyed_on.split && !keyed_on.txoff && keyed_on.power == 2 && cui.on == CHANUI_ON_NONE);
}
static void mem_to(bool chan, uint16_t from, uint16_t to)   /* a memory scan of 5 and 9 from from, up to to */
{
    act(CUI_A_SCAN_MEM);
    CHECK(cui.state == (chan ? CUI_CHAN : CUI_VFO));
    real_scan = true;
    quiet();
    struct scan_cfg c;
    scan_defaults(&c);
    CHECK(scan_start_memory(&cui_scan, &c, rom_mem, NULL, CHAN_COUNT, from, now_ms) == 0);
    sc_mem = 1; sc_last = SCAN_NO_MEM;
    chanui_scan_state(&cui, true, SCAN_STOP_NONE, SCAN_NO_MEM);
    for (int i = 0; i < 1000 && !(cui_scan.idx == to && df.tune_new == ROM[to].rx_hz); i++) tick();
    CHECK(cui_scan.idx == to && df.tune_new == ROM[to].rx_hz && Pmr171ChanUi_KeyUpWait());
}
static void k_mem_vfo(void)   /* a memory scan from the VFO stopped on 9: 9 in full */
{
    setup(false);
    row9();
    mem_to(false, 5, 9);
    key_up();
    CHECK(!cui.scanning && on9() && cui.state == CUI_VFO);
}
static void k_mem_chan(void)   /* a memory scan from channel mode stopped on 9: 9 in full */
{
    setup(true);
    row9();
    mem_to(true, 5, 9);
    key_up();
    CHECK(!cui.scanning && on9() && cui.state == CUI_CHAN);
}
static void k_mem_gone(void)   /* review-260d 2: from repeater 9, a stop on 5 emptied in the scan: the VFO's settings */
{
    setup(true);                                                    /* the VFO saved: USB, power 2, no tone */
    row9();
    recall(9); cui.cur = 9;
    CHECK(split_on && ts.fm_subaudible_tone_gen_select == 20 && ts.power_level == CHANUI_POWERS - 4u);
    mem_to(true, 9, 5);
    ROM[5].rx_hz = 0;                                               /* 5 cleared during the scan (USB, the link) */
    key_up();
    CHECK(!cui.scanning && keyed_on.n == 1 && keyed_on.hz == 146520000u && keyed_on.mode == 5);
    CHECK(!keyed_on.split && keyed_on.tone == 0 && keyed_on.power == 2);   /* not 9's split, tone or power */
    CHECK(!keyed_on.txoff && cui.on == CHANUI_ON_NONE);
}

static int total;
static void run(const char *name, void (*fn)(void))
{
    fflush(stdout);
    const pid_t p = fork();
    if (p == 0) { fails = 0; fn(); fflush(stdout); _exit(fails > 250 ? 250 : fails); }
    int status = 0;
    waitpid(p, &status, 0);
    const int f = WIFEXITED(status) ? WEXITSTATUS(status) : 1;
    printf("  %s: %s (%d)\n", name, f ? "FAIL" : "ok", f);
    total += f;
}

int main(void)
{
    run("keys and knob keyed", c_keys);
    run("key in the asked window", c_keys_asked);
    run("BAND held keyed", c_band_held);
    run("list close at key-up", c_list_close);
    run("CAT 0x42 keyed", c_cat);
    run("scan PTT stop in TX", c_scan_stop);
    run("scan return with the key-up asked", c_scan_asked);
    run("move in TX over the scan return", c_scan_moved);
    run("priority look, real scan step", c_prio_look);
    run("memory scan PTT stop: full recall", c_scan_ptt_full);
    run("CAT 0x42 keyed, then a move", c_cat_moved);
    run("band scan return, then a move in TX", c_scan_moved_vfo);
    run("memory scan from the VFO, PTT stop: TX row, power", c_scan_vfo_txoff);
    run("look return, the scan's channel emptied", c_look_gone);
    run("CAT 0x42 keyed, the sweep's step", c_cat_sweep);
    run("handler: band scan held on its priority channel", k_band_prio);
    run("handler: band scan's look", k_band_look);
    run("handler: memory scan from the VFO", k_mem_vfo);
    run("handler: memory scan from channel mode", k_mem_chan);
    run("handler: memory scan, a channel emptied", k_mem_gone);
    printf("test_chanui_keyed: %d failed\n", total);
    return total != 0;
}
