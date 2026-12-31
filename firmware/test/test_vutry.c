/* SPDX-License-Identifier: GPL-3.0-or-later
 * vu-try: setting 638 "V/UHF transmit" goes on by a second press on the radio's own key and by nothing else; every way may turn it off.
 * The Settings page's keys (firmware/uiapps), the row's set, its question and the links' sets are pmr171_uiapps_glue.c's own text, cut by
 * the Makefile, over the real table (firmware/settings) and the links' own rules (firmware/menuwalk). */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "settings.h"
#include "menuwalk.h"
#include "uiapps.h"
#include "uikeys.h"

static unsigned checks, fails;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; if (fails < 25) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)

/* ---- the radio around it ---- */
enum { TRX_MODE_RX, TRX_MODE_TX, KEY_RIGHT = 9, FU_LEFT_Y = 208, W = 320, F11 = 0, F17B = 1, FU_TIMEOUT_MS = 30000 };
#define FU_LEFT_FMT "%u"
#define PMR171_KBD_NO_TX "a keyboard doesn't"
typedef struct { int bg, fg, red, dim, strip; } mv_colours_t;
static struct { int txrx_mode; bool ptt_req; } ts;
static uint8_t pmr171_vox_en, pmr171_vox_threshold;
static const char busy[] = "Not while transmitting", bad_acl_text[] = "text", bad_station[] = "station", fu_no[] = "No";
static const char *refused, *link_note, *q10_note = "";
static uint8_t link_why;
static ua_state_t s;
static uint32_t now, began;
static bool on_panel, on_record, from_kbd;
static int asks, drawn, sets, other;
static uint8_t pmr171_vu_try, pmr171_vu_full;
static unsigned fulls;      /* vu-full: times full power was set */
static bool rs_up, vt_up;
static uint32_t HAL_GetTick(void) { return now; }
static const mv_colours_t *C(void) { return NULL; }     /* no main view yet: what is drawn is the panel's own test's */
static int col(int c) { return c; }
static void rect(int x, int y, int w, int h, int c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
static void fu_centre(int y, const char *t, int fg, int bg, int f) { (void)y; (void)t; (void)fg; (void)bg; (void)f; }
static void fu_key_box(int y, const char *t, bool a, int fg, int bg) { (void)y; (void)t; (void)a; (void)fg; (void)bg; }
static void banded(int y, int h, void (*f)(void)) { (void)y; (void)h; (void)f; }
static void UiDriver_LcdBlankingStartTimer(void) { asks++; }
static void draw(void) { drawn++; }
static int Pmr171Keys_FromPanel(uint8_t k) { return k == KEY_RIGHT && on_panel; }
static int Pmr171Keys_Began(uint8_t k, uint32_t *ms) { if (k != KEY_RIGHT || !on_record) return 0; *ms = began; return 1; }
static bool Pmr171UiKeys_KbdNoTx(void) { return from_kbd; }
static int Pmr171Acall_RowOn(unsigned r) { (void)r; return -1; }
static void Pmr171Acall_Set(unsigned r, int32_t v) { (void)r; (void)v; other++; }
static int Pmr171Acall_RowSetText(unsigned r, const char *t) { (void)r; (void)t; return -1; }
static bool Pmr171CwBeacon_Running(void) { return false; }
static int Pmr171Ft8_SetStation(const uint8_t *t, uint16_t n, int whole) { (void)t; (void)n; (void)whole; other++; return 0; }
static int Pmr171Js8_SetInfo(const char *t) { (void)t; other++; return 0; }
static void Pmr171VuTry_Set(int v) { pmr171_vu_try = v ? 1u : 0u; pmr171_vu_full = v == 2; fulls += v == 2; sets++; }
static int32_t row_get(void *ctx, unsigned row) { (void)ctx; return row == ST_R_VU_TRY ? pmr171_vu_try + pmr171_vu_full : st_table[row].lo; }

#include SETS       /* vt_yes, row_set up to its switch, V/UHF transmit's own case, page_set, the links' sets, text_set and the page's io */
#include ASK        /* the question */

/* Pmr171UiApps_Key and _Poll, their lines for the question */
static bool key(unsigned key, bool is_long, int arg)
{
#include KEY1
    const ua_out_t o = ua_press(&s, key, is_long, arg, &io);
    if (o.act == UA_A_MSG)
    {
#include KEY2
        if (refused) s.msg = refused;
    }
    return false;
}
static void poll(void)
{
#include POLL
}

/* the radio's own RIGHT, begun at t */
static void right(uint32_t t, bool is_long) { on_panel = on_record = true; began = t; (void)key(UK_LR, is_long, 1); }

static void start(int on)
{
    static uint16_t r[ST_ROWS];
    const unsigned n = st_rows(2, ST_M_PMR171, r, ST_ROWS);
    ua_init(&s);
    s.model = ST_M_PMR171;
    s.view = UA_V_SETPAGE;
    s.group = 2;
    for (unsigned i = 0; i < n; i++) if (r[i] == ST_R_VU_TRY) s.row = (uint8_t)i;
    now += 100000u;
    pmr171_vu_try = on != 0; pmr171_vu_full = on == 2;
    ts.txrx_mode = TRX_MODE_RX; ts.ptt_req = false;
    from_kbd = vt_up = on_panel = on_record = false;
    refused = NULL; sets = asks = drawn = other = 0;
}
/* the row stepped up from off: the question */
static void ask(void)
{
    static unsigned way;
    start(0);
    right(now, false);                  /* the row opens */
    CHECK(!vt_up && s.edit, "the row's edit");
    if (way++ % 2u) right(now, false); else (void)key(UK_TURN, false, 1);     /* and steps up, by the arrow or the knob */
    CHECK(vt_up && !vt_want && pmr171_vu_try == 0u && sets == 0, "the first press: the question is up %d, on %u", vt_up, pmr171_vu_try);
}

static void screen(void)
{
    ask();
    CHECK(Pmr171UiApps_OwnKeysOnly(), "a link's keys and a keyboard's are dropped while it is up");
    now += 1500; right(now, false);
    CHECK(pmr171_vu_try == 1u && !vt_up && !vt_yes && drawn == 1, "a RIGHT begun 1.5 s after: on (%u)", pmr171_vu_try);
    /* the knob: any number of clicks, both ways, at any time */
    ask();
    for (int i = 0; i < 400; i++) {   /* looked at after each: closed, the next click would ask again */
        now += 50;
        (void)key(UK_TURN, false, i % 7 - 3);
        const bool a = vt_up;
        (void)key(UK_TURN, true, 1);
        CHECK(a && vt_up && pmr171_vu_try == 0u, "the knob neither answers nor closes it, turn %d", i);
    }
    /* what is not that press: too early, held, not the panel's, not on record: it stays, unanswered */
    for (int k = 0; k < 6; k++) {
        ask();
        const uint32_t t0 = now;
        now += k == 0 ? 999u : 5000u;
        if (k == 0) right(now, false);
        else if (k == 1) right(t0 - 10u, false);        /* down since before the page */
        else if (k == 2) right(t0 + 999u, false);
        else if (k == 3) right(now, true);
        else if (k == 4) { on_panel = false; on_record = true; began = now; (void)key(UK_LR, false, 1); }
        else { on_panel = true; on_record = false; (void)key(UK_LR, false, 1); }
        CHECK(vt_up && pmr171_vu_try == 0u && sets == 0, "press %d counts as the answer: up %d, on %u", k, vt_up, pmr171_vu_try);
    }
    ask(); now += 1000; right(now, false);
    CHECK(pmr171_vu_try == 1u, "begun 1 s after: on");
    /* any other key is a no */
    static const struct { unsigned k; int a; } no[] = { { UK_LR, -1 }, { UK_ENC, 0 }, { UK_MENU, 0 }, { UK_UD, 1 }, { UK_UD, -1 }, { UK_NUM, 1 }, { UK_DOT, 0 } };
    for (unsigned i = 0; i < sizeof no / sizeof no[0]; i++) for (int l = 0; l < 2; l++) {
        ask(); now += 5000; on_panel = on_record = true; began = now;
        (void)key(no[i].k, l != 0, no[i].a);
        CHECK(!vt_up && pmr171_vu_try == 0u && sets == 0, "key %u, held %d: not a no", no[i].k, l);
    }
    ask(); now += 29999; poll();
    CHECK(vt_up, "29.999 s: still asked");
    now += 1; poll();
    CHECK(!vt_up && pmr171_vu_try == 0u, "30 s: a no by itself");
    /* on the air or asked for: refused, and told */
    for (int k = 0; k < 2; k++) {
        ask(); now += 2000; if (k) ts.ptt_req = true; else ts.txrx_mode = TRX_MODE_TX;
        right(now, false);
        CHECK(!vt_up && pmr171_vu_try == 0u && s.msg == ua_vt_refused, "while transmitting: on %u", pmr171_vu_try);
    }
    /* off needs one step, also while transmitting */
    for (int k = 0; k < 3; k++) {
        start(1); ts.ptt_req = k == 1; ts.txrx_mode = k == 2 ? TRX_MODE_TX : TRX_MODE_RX;
        on_panel = on_record = true; began = now;
        (void)key(UK_ENC, false, 0); (void)key(UK_TURN, false, -1);
        CHECK(pmr171_vu_try == 0u && !vt_up && sets == 1, "off by one step, case %d: %u", k, pmr171_vu_try);
    }
}

/* every way in that isn't the screen */
static void others(void)
{
    const uint16_t id = st_table[ST_R_VU_TRY].key;
    CHECK(id == 638u && mw_row_kind(ST_R_VU_TRY) != MW_K_TEXT, "row %u", id);
    for (int up = 0; up < 2; up++) for (int kbd = 0; kbd < 2; kbd++) {      /* with the question on the screen too */
        for (int32_t v = -3; v <= 70000; v = v < 300 ? v + 1 : v * 3) {
            start(0); from_kbd = kbd != 0; vt_up = up != 0;
            int32_t x = v;
            const int r = mw_row_value(ST_R_VU_TRY, false, &x);
            CHECK(r == 0, "SET_VALUE %d", (int)v);
            const int e = Pmr171UiApps_RowSetLink(ST_R_VU_TRY, x);
            const char *say = NULL;
            const uint8_t why = Pmr171UiApps_LinkWhy(&say);
            CHECK(why == (v > 0 ? 3u : 0u), "ERROR 3 detail %u", why);
            CHECK(pmr171_vu_try == 0u && (v <= 0 ? e == 0 : e == 3 && say == ua_vt_here), "SET_VALUE %d: on %u, answer %d", (int)v, pmr171_vu_try, e);
            Pmr171UiApps_RowSet(ST_R_VU_TRY, v);
            CHECK(pmr171_vu_try == 0u, "the menu's set, %d", (int)v);
            for (int g = 0; g < 2; g++) (void)mw_ee_write(ST_M_PMR171, id, (uint16_t)v, false, g != 0, Pmr171UiApps_RowSetLink);
            CHECK(pmr171_vu_try == 0u, "the FT-817's EEPROM write, %d", (int)v);
        }
        for (int st = -3; st <= 3; st++) {
            start(0); from_kbd = kbd != 0; vt_up = up != 0;
            int32_t x = row_get(NULL, ST_R_VU_TRY);
            if (mw_row_steps(ST_R_VU_TRY, false, st, &x) == 0) (void)Pmr171UiApps_RowSetLink(ST_R_VU_TRY, x);
            CHECK(pmr171_vu_try == 0u, "SET_STEP %d", st);
        }
        static const char *const t[] = { "1", "on", "experimental", "" };
        for (unsigned i = 0; i < 4u; i++) { start(0); CHECK(text_set(NULL, ST_R_VU_TRY, t[i]) != 0 && pmr171_vu_try == 0u, "SET_TEXT '%s'", t[i]); }
    }
    /* off, by a link, on the air as well; on where it is on already changes nothing */
    for (int tx = 0; tx < 2; tx++) {
        start(1); ts.txrx_mode = tx ? TRX_MODE_TX : TRX_MODE_RX;
        int32_t x = 0;
        CHECK(mw_row_value(ST_R_VU_TRY, tx != 0, &x) == 0 && Pmr171UiApps_RowSetLink(ST_R_VU_TRY, x) == 0 && pmr171_vu_try == 0u, "a link turns it off, transmitting %d", tx);
        x = 1;
        CHECK(!tx || mw_row_value(ST_R_VU_TRY, true, &x) != 0, "and not on while transmitting");
    }
    start(1); CHECK(Pmr171UiApps_RowSetLink(ST_R_VU_TRY, 1) == 0 && pmr171_vu_try == 1u, "a backup with it on, where it is on: nothing to refuse");
    /* no other TX row is let through on the air by this one's exception */
    for (unsigned r = 0; r < ST_ROWS; r++) {
        int32_t x = 0;
        if (r != ST_R_VU_TRY && (st_table[r].flags & ST_F_TX) != 0u && r != ST_R_VOX && r != ST_R_VOX_LEVEL && mw_row_kind(r) != MW_K_TEXT)
            CHECK(mw_row_value(r, true, &x) != 0, "row %u '%s' set while transmitting", r, st_table[r].label);
    }
}

/* vu-full: the third choice has a question of its own, whatever was said to the first; no other way goes up to it, and every way comes down */
static void full(void)
{
    const unsigned f0 = fulls;
    /* from "experimental", by the arrow or the knob: the second page, a yes and each kind of no */
    for (int way = 0; way < 6; way++) {
        start(1); right(now, false);
        if (way & 1) right(now, false); else (void)key(UK_TURN, false, 1);
        CHECK(vt_up && vt_page == 2u && pmr171_vu_full == 0u && sets == 0, "stepped up from on: page %u, full %u", vt_page, pmr171_vu_full);
        now += way < 2 ? 999u : 1500u;
        if (way < 4) right(now, false); else (void)key(UK_MENU, false, 0);
        if (way < 2) CHECK(vt_up && pmr171_vu_full == 0u, "too early: full %u", pmr171_vu_full);
        else CHECK(!vt_up && pmr171_vu_try == 1u && pmr171_vu_full == (way < 4), "way %d: full %u", way, pmr171_vu_full);
    }
    start(1); right(now, false); (void)key(UK_TURN, false, 1); now += 30000; poll();
    CHECK(!vt_up && pmr171_vu_full == 0u && pmr171_vu_try == 1u, "30 s: a no, and still on");
    /* from off straight to it: the first page, then the second, each with its own second before a press counts */
    for (int no = 0; no < 3; no++) {
        start(0);
        CHECK(io.set(NULL, ST_R_VU_TRY, 2) != 0 && vt_want == 2u, "asked for");
        vt_want = 0; vt_ask(2);
        CHECK(vt_up && vt_page == 1u && sets == 0, "the first page first: %u", vt_page);
        now += 2000;
        if (no == 1) { (void)key(UK_MENU, false, 0); CHECK(!vt_up && pmr171_vu_try == 0u, "a no to the first is off"); continue; }
        right(now, false);
        CHECK(vt_up && vt_page == 2u && pmr171_vu_try == 1u && pmr171_vu_full == 0u, "a yes to the first is on, and the second asks: page %u, full %u", vt_page, pmr171_vu_full);
        right(now, false);
        CHECK(vt_up && pmr171_vu_full == 0u, "the first page's press doesn't answer the second");
        now += 1000;
        if (no == 2) (void)key(UK_LR, false, -1); else right(now, false);
        CHECK(!vt_up && pmr171_vu_try == 1u && pmr171_vu_full == (no == 0) && vt_yes == 0u, "no %d: full %u", no, pmr171_vu_full);
    }
    /* on the air: refused, still on */
    start(1); right(now, false); (void)key(UK_TURN, false, 1); now += 2000; ts.txrx_mode = TRX_MODE_TX; right(now, false);
    CHECK(!vt_up && pmr171_vu_full == 0u && pmr171_vu_try == 1u && s.msg == ua_vt_refused, "while transmitting: full %u", pmr171_vu_full);
    CHECK(fulls - f0 == 3u, "full power by its page's yes alone: %u", fulls - f0);
    /* every other way, from on and from off, with a page up or not: never up */
    const unsigned f1 = fulls;
    const uint16_t id = st_table[ST_R_VU_TRY].key;
    for (int from = 0; from < 2; from++) for (int up = 0; up < 3; up++) for (int32_t v = 1; v <= 70000; v = v < 300 ? v + 1 : v * 3) {
        start(from); vt_up = up != 0; vt_page = (uint8_t)up; vt_to = 2u;
        int32_t x = v;
        const char *say = NULL;
        CHECK(mw_row_value(ST_R_VU_TRY, false, &x) == 0, "SET_VALUE %d", (int)v);
        const int e = Pmr171UiApps_RowSetLink(ST_R_VU_TRY, x);
        const uint8_t why = Pmr171UiApps_LinkWhy(&say);
        CHECK(x <= from ? e == 0 : e == 3 && why == 3u && say == ua_vt_here, "from %d, SET_VALUE %d: answer %d, %u", from, (int)v, e, why);
        Pmr171UiApps_RowSet(ST_R_VU_TRY, v);
        for (int g = 0; g < 2; g++) (void)mw_ee_write(ST_M_PMR171, id, (uint16_t)v, false, g != 0, Pmr171UiApps_RowSetLink);
        x = row_get(NULL, ST_R_VU_TRY);
        if (mw_row_steps(ST_R_VU_TRY, false, 1, &x) == 0)     /* two from on go round to off */
            (void)Pmr171UiApps_RowSetLink(ST_R_VU_TRY, x);
        CHECK(pmr171_vu_try == from && pmr171_vu_full == 0u, "from %d, %d: on %u, full %u", from, (int)v, pmr171_vu_try, pmr171_vu_full);
    }
    CHECK(fulls == f1, "nothing else sets it: %u times", fulls - f1);
    /* turned off by the app while the second question is up: a yes to that one alone turns nothing on, the first is asked again */
    start(1); right(now, false); (void)key(UK_TURN, false, 1); now += 2000;
    CHECK(vt_up && vt_page == 2u && Pmr171UiApps_RowSetLink(ST_R_VU_TRY, 0) == 0, "the second question up, then off");
    right(now, false);
    CHECK(vt_up && vt_page == 1u && pmr171_vu_try == 0u && pmr171_vu_full == 0u, "off meanwhile: page %u, on %u, full %u", vt_page, pmr171_vu_try, pmr171_vu_full);
    now += 1500; (void)key(UK_MENU, false, 0);
    CHECK(!vt_up && pmr171_vu_try == 0u, "and a no leaves it off");
    start(1); CHECK(text_set(NULL, ST_R_VU_TRY, "full power") != 0 && pmr171_vu_full == 0u, "SET_TEXT");
    /* down: a link's 1 and 0, the page's one step, at once and with no question */
    start(2); CHECK(Pmr171UiApps_RowSetLink(ST_R_VU_TRY, 1) == 0 && pmr171_vu_try == 1u && pmr171_vu_full == 0u, "a link takes it down to on");
    start(2); CHECK(Pmr171UiApps_RowSetLink(ST_R_VU_TRY, 0) == 0 && pmr171_vu_try == 0u && pmr171_vu_full == 0u, "and off");
    start(2); right(now, false); (void)key(UK_TURN, false, -1);
    CHECK(!vt_up && pmr171_vu_try == 1u && pmr171_vu_full == 0u, "down by one step at the radio");
    for (unsigned i = 0; i < UA_VT_LINES; i++) CHECK(strlen(ua_vf_lines[i]) <= 33u && strlen(ua_vt_lines[i]) <= 33u, "line %u is too long", i);
}

int main(void)
{
    now = 0xFFFFFFFFu - 1500000u;       /* the tick wraps on the way */
    screen();
    others();
    CHECK(fulls == 0u, "full power set on the way: %u", fulls);
    full();
    printf("vutry: %u checks, %u failed\n", checks, fails);
    return fails != 0u;
}
