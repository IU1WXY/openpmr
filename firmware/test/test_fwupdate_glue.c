/* The serial update's glue (pmr171_fwupdate_glue.c, its includes cut off by the Makefile) with the power-off save
 * (UiDriver_SaveForRestart, cut from ui_driver.c), on a radio made of stubs: BEGIN's notice, its 5 s, the save, what
 * the screen and the link are told, the hand-off. Review of #341: a save that works on its second try is a saved one,
 * and a key-up during the notice stops the update before anything is saved or handed off. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "fwupdate.h"
#include "serupd.h"
#include "oproto.h"

static int fails;
#define CHECK(c, what) do { if (!(c)) { printf("FAIL: %s (log %s, told %d/%d)\n", what, lg, told_state, told_why); fails++; } } while (0)

/* what happened, in order: b the save's clear screen, s a full save, c the channel flush, k and f the save's result on
 * screen, H the hand-off, r the screen put back */
static char lg[32];
static unsigned ln;
static void put(char c) { if (ln < sizeof lg - 1) { lg[ln++] = c; lg[ln] = 0; } }

#define TRX_MODE_RX 0
#define TRX_MODE_TX 1
#define UK_LR 1u
#define PMR171_BOARD
#define PMR171_CAT
#define __IO volatile
static struct { uint8_t txrx_mode, cat_band_index; bool ptt_req; uint32_t low_power_config; } ts;
static struct { uint32_t voltage; } pwmt;
static uint32_t supply;   /* the supply by the saved calibration, 10 mV; pwmt.voltage, the one shown, may differ (CAT 0x63) */
static uint32_t Pmr171Meters_Supply10mv(void) { return supply; }
static uint8_t pmr171_rfpath_model = 6;
static uint32_t now, sram2;
#define SRAM2_BASE (&sram2)
static uint32_t HAL_GetTick(void) { return now; }
static int key_in_save, key_in_delay;   /* the mic's PTT pressed then: its interrupt only asks (ptt_req) */
static void HAL_Delay(uint32_t ms) { now += ms; if (key_in_delay) ts.ptt_req = true; }
static uint32_t low_at;   /* the low-battery warning level, 10 mV; 0 off */
static bool meters_low_battery(uint32_t v, uint32_t cfg) { (void)cfg; return v < low_at; }
static int link_ptt, writer = 1, told_state, told_why, told_port, tells;
static int Pmr171Oproto_PttActive(void) { return link_ptt; }
static void Pmr171Oproto_UpdateState(int port, uint8_t s, uint8_t w) { told_port = port; told_state = s; told_why = w; tells++; }
int Pmr171Update_HasWriter(void) { return writer; }
static int handed_tx = -1;
static uint32_t handed_mv;
static int handed_use = -1;
void Pmr171Update_Handoff(const fw_handoff_t *h) { handed_tx = ts.txrx_mode; handed_mv = h->battery_mv; handed_use = h->store_in_use; if (h->image_size == 4096u) put('H'); }
static void UiDriver_LcdBlankingStartTimer(void) { }
static void Pmr171UiApps_UpdateAsk(void) { }
static void Pmr171UiApps_UpdateNotice(void) { }
static void Pmr171UiApps_UpdateNoticeSerial(void) { }
static void Pmr171UiApps_UpdateGo(void) { }
static void Pmr171UiApps_UpdateSaving(void) { put('b'); }
static void Pmr171UiApps_UpdateSaved(int ok) { put(ok ? 'k' : 'f'); }
static void Pmr171UiApps_Restore(void) { put('r'); }
static void UiDriver_TellNotSaved(void) { }      /* page-roll: says on the screen that nothing was saved */
static void __DSB(void) { }
static void SCB_CleanDCache(void) { }
static void NVIC_SystemReset(void) { put('R'); }
static void Pmr171Fault_StartsClear(void) { }     /* boot-rescue: a restart asked for is no failed start */

/* the store: UiConfiguration_SaveEepromValues refuses in TX, as the real one; bad saves fail first */
static int bad;
static uint16_t UiConfiguration_SaveEepromValues(void)
{
    put('s');
    if (key_in_save) ts.ptt_req = true;
    if (ts.txrx_mode != TRX_MODE_RX) return 0xFF00;
    if (bad) { bad--; return 1; }
    return 0;
}
static bool UiDriver_SaveConfiguration(void) { return UiConfiguration_SaveEepromValues() == 0; }
static int Pmr171Chan_PowerOff(void) { put('c'); return 1; }
/* the save ends a tune and a recalled channel first once #358 is in */
__attribute__((unused)) static void Pmr171Tuner_PowerOff(void) { }
__attribute__((unused)) static void Pmr171ChanUi_PowerOff(void) { }
/* layout-11: sectors 10-13's first words, for an image that goes over 10-11 */
static int old_page, store, in_use, room_reads;
int Pmr171Chan_IsChs2(void) { return in_use; }
int Pmr171Flash_HashRead(uint32_t a, uint32_t w[8])
{
    static const uint32_t recv[8] = { 0x31373150u, 0x726F7473u, 0x76636572u, 1u, 0xCEC8CEAFu, 0x8D908B8Cu, 0x899C9A8Du, 0xFFFFFFFEu };
    room_reads++;
    memset(w, 0xFF, 32);
    if (a == 0x08160000u && old_page) memcpy(w, recv, 32);
    if (a == 0x08180000u && store) { uint8_t h[32] = "CHS1"; h[14] = 0x83; const uint32_t c = fw_crc32(0, h, 28); memcpy(h + 28, &c, 4); memcpy(w, h, 32); }
    return a % 32u == 0 && a >= 0x08140000u && a < 0x081C0000u;
}
#include UISAVE
#include GLUE

static fw_begin_t img;
/* a good BEGIN on `port`: the notice is up, nothing saved yet */
static void begin(int port)
{
    uint8_t why = 99;
    memset(&ts, 0, sizeof ts); lg[0] = 0; ln = 0; link_ptt = 0; writer = 1; bad = 0; key_in_save = key_in_delay = 0;
    tells = told_state = told_why = 0; told_port = -1; handed_tx = -1; pwmt.voltage = supply = 1500; low_at = 0; now += 100000u;
    CHECK(Pmr171Update_SerialBegin(&img, port, &why) == OPROTO_UPD_CONFIRM && why == FW_R_NONE && Pmr171Update_SerialUp(), "BEGIN: the notice goes up");
    now += FU_NOTICE_MS - 1u;
    Pmr171Update_Poll();
    CHECK(!lg[0] && Pmr171Update_Up(), "the notice: nothing before its 5 s");
}
static void end(void) { now += 1u; Pmr171Update_Poll(); }

int main(void)
{
    const uint32_t sp = FW_SP_LOW + 0x1000u, pc = FW_APP_BASE + 0x201u;
    for (unsigned i = 0; i < 32; i++) img.first[i] = (uint8_t)(i * 7u + 3u);
    memcpy(img.first, &sp, 4); memcpy(img.first + 4, &pc, 4);
    img.size = 4096; img.model = FW_NOT_STATED; img.variant = FW_NOT_STATED; img.chunk = 992;

    begin(0); end();
    CHECK(!strcmp(lg, "bssckHr") && handed_tx == TRX_MODE_RX, "the notice's end: saved, said, then the hand-off");
    begin(1); bad = 1; end();
    CHECK(!strcmp(lg, "bssckHr") && !(tells && told_why == FW_R_NOT_SAVED), "the first save fails, the second works: saved, no reason 9");
    begin(1); bad = 2;
    /* the hand-off returns here, so REFUSED follows on the link: look at what was told at the save's result */
    now += 1u;
    CHECK(go_save(NULL) == 1, "both saves fail: not saved");
    go_saved(NULL, 0);
    CHECK(told_port == 1 && told_state == OPROTO_UPD_CONFIRM && told_why == FW_R_NOT_SAVED && !strcmp(lg, "bsscf"), "both saves fail: said on screen, and to the link that asked, reason 9");
    bad = 2; lg[0] = 0; ln = 0; end();
    CHECK(!strcmp(lg, "bsscfHr"), "both saves fail: the update still goes");

    /* the radio keyed, or asked to, at any time in the notice: looked at again at its end */
    begin(0); ts.txrx_mode = TRX_MODE_TX; end();
    CHECK(!strcmp(lg, "r") && told_state == OPROTO_UPD_REFUSED && told_why == FW_R_TX, "keyed in the notice: refused, reason 1, no save, no hand-off");
    begin(0); ts.ptt_req = true; end();
    CHECK(!strcmp(lg, "r") && told_state == OPROTO_UPD_REFUSED && told_why == FW_R_TX_PENDING, "a key-up asked for in the notice: refused, reason 2");
    begin(0); link_ptt = 1; end();
    CHECK(!strcmp(lg, "r") && told_state == OPROTO_UPD_REFUSED && told_why == FW_R_TX_PENDING, "a link's PTT in the notice: refused, reason 2");
    /* past that look there is no main-loop pass, and only the main loop switches to TX: a press is only a request */
    begin(0); key_in_save = key_in_delay = 1; end();
    CHECK(!strcmp(lg, "bssckHr") && handed_tx == TRX_MODE_RX, "the PTT pressed in the save or the second after it: the radio is in RX at the hand-off");

    begin(0); writer = 0; end();
    CHECK(!strcmp(lg, "r") && told_state == OPROTO_UPD_REFUSED, "no writer: nothing saved");
    begin(0); supply = SU_FLOOR_MV / 10u - 1u; end();
    CHECK(!strcmp(lg, "r") && told_why == FW_R_FLOOR, "under the supply floor at the notice's end: refused, nothing saved");
    /* the voltage shown takes a calibration a program set over CAT (0x63): no check of the update's reads it */
    begin(0); pwmt.voltage = SU_FLOOR_MV / 10u - 1u; end();
    CHECK(!strcmp(lg, "bssckHr") && handed_mv == 15000u, "only the voltage shown is under the floor: goes, with the checked supply handed over");
    begin(0); (void)Pmr171Update_Key(99, 0, 0);
    uint8_t why = 99;
    supply = 1250; low_at = 1300;
    CHECK(Pmr171Update_SerialBegin(&img, 0, &why) == OPROTO_UPD_REFUSED && why == FU_W_BATTERY, "the supply under the warning level, the voltage shown over it: refused at BEGIN");
    supply = SU_FLOOR_MV / 10u - 1u; low_at = 0; why = 99;
    CHECK(Pmr171Update_SerialBegin(&img, 0, &why) == OPROTO_UPD_REFUSED && why == FW_R_FLOOR, "the supply under the floor, the voltage shown over it: refused at BEGIN");
    begin(0);
    CHECK(Pmr171Update_Key(99, 0, 0) && !strcmp(lg, "r") && told_state == OPROTO_UPD_IDLE, "a key in the notice: cancelled, nothing saved");
    /* layout-11 (review 2, 4): the writer is told whether the store is in use, whatever the image: this one ends in sector 9 */
    for (int k = 0; k < 4; k++) {
        in_use = k & 1; begin(k >> 1); end();
        CHECK(handed_use == in_use, "the hand-over says whether the store is in use");
    }
    in_use = 1; begin(0); in_use = 0; end();
    CHECK(handed_use == 0, "a store that shut in the notice: as it is at the hand-over");
    /* layout-11: settings in 10-11 that never moved to the new store: an image over them is refused before any notice */
    CHECK(room_reads == 0, "an image that ends in sector 9 asks nothing");
    for (int k = 0; k < 6; k++) {       /* 4 and 5: a good header over a store the firmware can't use (review 3) */
        uint8_t why = 99;
        old_page = k & 1; store = k >> 1 != 0; in_use = k >> 1 == 1; img.size = 9u * FW_SECTOR_SIZE + 32u; lg[0] = 0; ln = 0;
        const uint8_t st = Pmr171Update_SerialBegin(&img, 0, &why);
        if (k == 1 || k == 5) CHECK(st == OPROTO_UPD_REFUSED && why == FW_R_IMAGE && !Pmr171Update_Up() && !lg[0], "old settings, no new store: refused, reason 6");
        else { CHECK(st == OPROTO_UPD_CONFIRM && why == FW_R_NONE, "no old page, or a new store too: the notice"); Pmr171Update_Key(99, 0, 0); }
    }
    printf("test_fwupdate_glue: %s (%d failed)\n", fails ? "FAIL" : "ok", fails);
    return fails != 0;
}
