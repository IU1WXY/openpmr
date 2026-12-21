/* SPDX-License-Identifier: GPL-3.0-or-later
 * recall-keyed (#260, review-251b R7): the channel glue's Tick, its key queue and a scan's stop path
 * (pmr171_chanui_glue.c, cut out by the Makefile) with the real chanui and channel store; UHSDR's setters
 * are counted stubs. Keyed (TX, or a key-up asked): a channel key or knob step changes no mode, frequency,
 * filter, tone, TX VFO, power or channel, and the refusal shows at RX; BAND held saves nothing; the list
 * close waits for RX and then acts once; CAT 0x42 is refused; a scan stop's retune that comes in TX is
 * applied once at RX. Each case runs in a child process, from the glue's start-up state. */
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
static struct { uint8_t txrx_mode, ptt_req, dmod_mode, menu_mode, power_level, fm_sql_threshold; bool cw_lsb;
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

STUB uint32_t HAL_GetTick(void) { return now_ms; }
STUB uint8_t mode_to_cat(uint8_t d) { return d; }
STUB void set_mode(uint8_t d, uint8_t cw_lsb) { ts.dmod_mode = d; ts.cw_lsb = cw_lsb; n_mode++; }
STUB void set_cat_mode(uint8_t m) { ts.dmod_mode = m; n_mode++; }
STUB void set_tones(uint32_t gen, uint32_t det) { ts.fm_subaudible_tone_gen_select = gen; ts.fm_subaudible_tone_det_select = det; n_tones++; }
STUB void set_split(uint32_t rx, uint32_t tx) { (void)rx; vfo_other.dial_value = tx; n_split++; }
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
struct scan_out scan_step(struct scan *s, const struct scan_in *in) { (void)s; last_in = *in; n_step++; return next_out; }

#include CKG_DECL
STUB void scan_begin(bool mem) { (void)mem; }
STUB void draw(void) { n_draw++; shown = cui_note; cui_note = NULL; }
#include CKG_FN

/* the channel store: 5 FM simplex, 9 a repeater pair in another mode */
static chan_record_t ROM[CHAN_COUNT];
static void ld(uint16_t i, chan_record_t *r) { *r = ROM[i]; }
static int st(uint16_t i, const chan_record_t *r) { ROM[i] = *r; return 0; }
static uint8_t bandof(uint32_t hz) { return hz >= 100000000u ? 2 : 1; }
static bool ldx(uint16_t i, uint8_t e[CHAN_EXT_SIZE]) { (void)i; (void)e; return false; }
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

static void c_cat(void)   /* CAT 0x42 keyed: refused, nothing at RX */
{
    setup(false);
    const struct snap a = snap();
    asked();
    Pmr171ChanUi_CatMode(1); tick(); CHECK(same(a, snap()));
    tx();
    Pmr171ChanUi_CatMode(1); tick(); CHECK(same(a, snap()));
    rx();
    tick(); tick(); CHECK(same(a, snap()) && cui.state == CUI_VFO);
    Pmr171ChanUi_CatMode(1); tick();                               /* at RX it acts */
    CHECK(cui.state == CUI_CHAN && df.tune_new == 146520000u);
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
    printf("test_chanui_keyed: %d failed\n", total);
    return total != 0;
}
