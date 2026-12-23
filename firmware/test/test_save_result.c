/* SPDX-License-Identifier: GPL-3.0-or-later
 * save-result: a settings save that failed never counts as saved. The radio's own code, cut out by
 * firmware/Makefile: the save (UiConfiguration_SaveEepromValues with its writers) and the settings hash
 * from ui_configuration.c, the autosave from ui_driver.c; under them the real store (uhsdr_flash.c) on
 * test_flash_store.c's model of the flash. The settings table here is a short one of every type. */
int flash_store_main(void);
#define main flash_store_main
#include "test_flash_store.c"
#undef main
#include "uitime.h"

/* ---- what the cut code uses ---- */
enum { ConfigEntry_Stop = 0, ConfigEntry_UInt8, ConfigEntry_UInt16, ConfigEntry_UInt32_16, ConfigEntry_Int32_16,
       ConfigEntry_Int16, ConfigEntry_Int32, ConfigEntry_UInt8x2, ConfigEntry_TypeMask = 0xFFFF };
typedef struct { int typeId; uint16_t id; volatile void *val_ptr; } ConfigEntryDescriptor;
typedef struct { uint32_t dial_value; uint8_t decod_mode, digital_mode; } VfoReg;
typedef struct { uint32_t band_mode; } BandInfo;
enum { TRX_MODE_RX, TRX_MODE_TX };
enum { VFO_A, VFO_B };
#define MAX_BANDS 3u
#define FILTER_MODE_MAX 2
#define FILTER_PATH_MEM_MAX 2
#define OWN_FMEM(m, i) (ts.filter_path_mem[(m)][(i)])
#define CONFIGSTORE_IN_USE_I2C 0x00
#define CONFIGSTORE_IN_USE_FLASH 0xFF
#undef MAX_VAR_ADDR
#define MAX_VAR_ADDR 994u   /* EEPROM_FIRST_UNUSED - 1 */
/* made-up ids, but for the region's */
#define EEPROM_BAND_MODE 1
#define EEPROM_FREQ_HIGH 2
#define EEPROM_FREQ_LOW 3
#define EEPROM_BAND0_MODE_A 10
#define EEPROM_BAND0_FREQ_HIGH_A 20
#define EEPROM_BAND0_FREQ_LOW_A 30
#define EEPROM_BAND0_MODE_B 40
#define EEPROM_BAND0_FREQ_HIGH_B 50
#define EEPROM_BAND0_FREQ_LOW_B 60
#define EEPROM_XVERTER_OFFSET_HIGH 146
#define EEPROM_XVERTER_OFFSET_LOW 148
#define EEPROM_XVERTER_OFFSET_TX_HIGH 428
#define EEPROM_XVERTER_OFFSET_TX_LOW 429
#define EEPROM_FILTER_PATH_MAP_BASE 200
#define ID_REGION 433
#define ID_LAST 436

static BandInfo bands[MAX_BANDS] = { { 0 }, { 1 }, { 2 } };
static struct
{
    uint8_t txrx_mode, dmod_mode, configstore_in_use, cat_band_index, ptt_req, powering_down;
    const BandInfo *band;
    uint32_t xverter_offset, xverter_offset_tx;
    uint16_t filter_path_mem[FILTER_MODE_MAX][FILTER_PATH_MEM_MAX];
} ts;
static struct { uint32_t tune_new; } df;
static struct { VfoReg band[MAX_BANDS]; } vfo[2];
static uint8_t region, s_u8;
static uint16_t s_u16, s_x2, s_last;
static int16_t s_i16;
static uint32_t s_u32;
static int32_t s_i32, s_wide;
static const ConfigEntryDescriptor ConfigEntryInfo[] =
{
    { ConfigEntry_UInt8, 100, &s_u8 }, { ConfigEntry_UInt16, 101, &s_u16 }, { ConfigEntry_UInt32_16, 102, &s_u32 },
    { ConfigEntry_Int32_16, 103, &s_i32 }, { ConfigEntry_Int16, 104, &s_i16 }, { ConfigEntry_UInt8x2, 105, &s_x2 },
    { ConfigEntry_Int32, 106, &s_wide }, { ConfigEntry_UInt8, ID_REGION, &region }, { ConfigEntry_UInt16, ID_LAST, &s_last },
    { ConfigEntry_Stop, 0, NULL },
};
static uint32_t now_ms;
static uint32_t HAL_GetTick(void) { return now_ms; }
static int get_active_vfo(void) { return VFO_A; }
static bool RadioManagement_IsGenericBand(const BandInfo *b) { (void)b; return false; }
void ConfigStorage_CopySerial2RAMCache() { }
static int Pmr171ModeKey_Now(void) { return 0; }

/* the store's writes; bad_id[] fail with bad_res[], bad_all fails every one */
static uint16_t bad_id[2], bad_all;
static uint16_t bad_res[2] = { HAL_BUSY, HAL_TIMEOUT };
static unsigned sr_tries, sr_writes;     /* writes that would change the store; those that landed */
uint16_t ConfigStorage_WriteVariable(uint16_t addr, uint16_t value)
{
    uint16_t v;
    if ((Flash_ReadVariable(addr, &v) == 0 && v == value) || pmr171_count_only) return Flash_UpdateVariable(addr, value);
    sr_tries++;
    if (bad_all) return bad_all;
    for (int k = 0; k < 2; k++) if (bad_id[k] == addr) return bad_res[k];
    sr_writes++;
    return Flash_UpdateVariable(addr, value);
}

#include SR_SAVE_C                       /* ui_configuration.c's save and hash */

static uitime_note_t ui_note;
static unsigned notes;
__attribute__((unused)) static void UiDriver_ShowTxProtect(const char *txt) { (void)txt; (void)ui_note; notes++; }
#include SR_AUTO_C                       /* ui_driver.c's autosave */

/* Power off and the update's save (ui_driver.c), on the real save: the first off_bad runs lose a write */
enum { Black, White, Blue, Blue2, Red, Green };
struct sr_lay { struct { int x, y, w, h; } full; };
static const struct sr_lay sr_lay;
static struct { const struct sr_lay *Slayout; } sd = { &sr_lay };
static unsigned off_bad, off_saves, off_said;
static uint16_t off_save(void)
{
    off_saves++;
    bad_all = off_bad ? HAL_ERROR : 0;
    if (off_bad) off_bad--;
    const uint16_t r = UiConfiguration_SaveEepromValues();
    bad_all = 0;
    return r;
}
static void UiLcdHy28_PrintTextCentered(int x, int y, int w, const char *t, int fg, int bg, int font)
{
    (void)x; (void)y; (void)w; (void)fg; (void)bg; (void)font;
    if (strcmp(t, "Settings were not saved") == 0) off_said++;
}
static void UiSpectrum_Clear(void) { }
static void Codec_MuteDAC(bool on) { (void)on; }
static void Pmr171Tuner_PowerOff(void) { }
__attribute__((unused)) static void off_delay(uint32_t ms) { (void)ms; }
#define UiConfiguration_SaveEepromValues off_save
#define HAL_Delay off_delay
#include SR_OFF_C                        /* ui_driver.c's power off and SaveForRestart */
#undef HAL_Delay
#undef UiConfiguration_SaveEepromValues

/* ---- the cases ---- */
static void sr_values(uint16_t k)        /* every value a new one */
{
    df.tune_new = 0x70001u * k; ts.dmod_mode = (uint8_t)k;
    for (unsigned b = 0; b < MAX_BANDS; b++) for (int v = 0; v < 2; v++)
        vfo[v].band[b] = (VfoReg){ 0x30001u * k + 0x10000u * b, (uint8_t)k, (uint8_t)(k + 1u) };
    ts.xverter_offset = 0x20001u * k; ts.xverter_offset_tx = 0x50001u * k;
    for (int m = 0; m < FILTER_MODE_MAX; m++) for (int i = 0; i < FILTER_PATH_MEM_MAX; i++) ts.filter_path_mem[m][i] = k;
    s_u8 = (uint8_t)k; s_u16 = s_x2 = s_last = k; s_i16 = (int16_t)k; s_u32 = k; s_i32 = k; s_wide = 0x10001 * k;
    region = (uint8_t)k;
}
static bool sr_start(void)
{
    memset(&ts, 0, sizeof ts);
    ts.configstore_in_use = CONFIGSTORE_IN_USE_FLASH; ts.cat_band_index = 255; ts.band = &bands[1];
    flash_blank();
    if (Flash_Init() != HAL_OK) return false;
    sr_values(1);
    const bool ok = UiConfiguration_SaveEepromValues() == 0;
    sr_tries = sr_writes = 0;
    return ok;
}
static bool sr_region_is(uint16_t want) { uint16_t v = 0xFFFF; return Flash_ReadVariable(ID_REGION, &v) == 0 && v == want; }
static void sr_run(uint32_t ms) { for (uint32_t t = 0; t < ms; t += 500u) { now_ms += 500u; UiDriver_AutoSave(); } }

static void case_all_ok(void)
{
    CHECK(sr_start());
    sr_values(2);
    CHECK(UiConfiguration_SaveEepromValues() == 0 && sr_writes == sr_tries && sr_writes > 30u && sr_region_is(2));
    sr_tries = 0;
    CHECK(UiConfiguration_SaveEepromValues() == 0 && sr_tries == 0);
}
/* each value the save writes, failing alone: the save says so, the rest is saved, and the next save finishes it */
static void case_each_fails(void)
{
    static const uint16_t ids[] = { 1, 2, 3, 10, 20, 30, 12, 32, 40, 50, 60, 42, 62, 100, 101, 102, 103, 104, 105, 106, 107,
                                    ID_REGION, ID_LAST, 146, 148, 428, 429, 200, 203 };
    unsigned total = 0;
    CHECK(sr_start());
    sr_values(2);
    CHECK(UiConfiguration_SaveEepromValues() == 0);
    total = sr_writes;
    for (unsigned k = 0; k < sizeof ids / sizeof ids[0]; k++)
    {
        CHECK(sr_start());
        sr_values(2);
        bad_id[0] = ids[k];
        const uint16_t r = UiConfiguration_SaveEepromValues();
        if (r != HAL_BUSY) printf("    id %u failed, the save said %u\n", (unsigned)ids[k], (unsigned)r);
        CHECK(r == HAL_BUSY);
        CHECK(sr_writes >= total - 4u && sr_writes < total);   /* its own value's other parts wait with it */
        CHECK(sr_region_is(ids[k] == ID_REGION ? 1 : 2));
        bad_id[0] = 0;
        CHECK(UiConfiguration_SaveEepromValues() == 0 && sr_writes == total && sr_region_is(2));
    }
}
static void case_first_kept(void)
{
    CHECK(sr_start());
    sr_values(2);
    bad_id[0] = 101; bad_id[1] = 104;    /* the first gives HAL_BUSY, the second HAL_TIMEOUT and ends the save */
    CHECK(UiConfiguration_SaveEepromValues() == HAL_BUSY && sr_region_is(1));
    bad_id[0] = bad_id[1] = 0;
    CHECK(sr_start());
    sr_values(2);
    bad_all = HAL_ERROR;
    CHECK(UiConfiguration_SaveEepromValues() == HAL_ERROR && sr_tries == 2u);   /* a dead store: two writes tried, not one a value */
}
static void case_keyed(void)
{
    CHECK(sr_start());
    sr_run(1000);
    region = 4; ts.txrx_mode = TRX_MODE_TX;
    CHECK(UiConfiguration_SaveEepromValues() != 0);
    sr_run(120000);
    ts.txrx_mode = TRX_MODE_RX; ts.ptt_req = 1;
    sr_run(120000);
    CHECK(sr_tries == 0 && sr_region_is(1));
    ts.ptt_req = 0;
    sr_run(1000);
    CHECK(sr_region_is(4));
}
/* 23 Dec 2026: the region set with the page as last read (3108 of 4094 slots used), the radio on for 13 more minutes in
 * RX, then its supply gone and a new start */
static void case_region(void)
{
    CHECK(sr_start());
    fill_to(2u + 3108u);
    CHECK(Pmr171Flash_FreeSlots() == 986u);
    sr_run(5000);
    region = 4;
    sr_run(20000);
    printf("    region, 986 slots free: autosave %u saved, %u failed, %u skipped after 20 s\n",
           (unsigned)pmr171_autosave[0], (unsigned)pmr171_autosave[1], (unsigned)pmr171_autosave[2]);
    sr_run(13u * 60000u);
    printf("    and %u saved, %u failed, %u skipped after 13 minutes\n",
           (unsigned)pmr171_autosave[0], (unsigned)pmr171_autosave[1], (unsigned)pmr171_autosave[2]);
    CHECK(Flash_Init() == HAL_OK && sr_region_is(4));
}
/* a store that fails, then works: tried again 60 s apart, told once, one a day after 5; a new change doesn't hurry it */
static void case_retry(void)
{
    CHECK(sr_start());
    sr_run(1000);
    bad_all = HAL_ERROR;
    region = 4;
    sr_run(20000);
    CHECK(pmr171_autosave[1] == 1 && pmr171_autosave[0] == 0 && notes == 0);
    s_u16 = 77;
    sr_run(30000);
    CHECK(pmr171_autosave[1] == 1);      /* a change 20 s after the failure: still 60 s apart */
    bad_all = 0;
    sr_run(60000);
    CHECK(pmr171_autosave[0] == 1 && sr_region_is(4) && notes == 0);
    bad_all = HAL_ERROR;
    region = 5;
    sr_run(600000);
    CHECK(pmr171_autosave[1] == 6 && notes == 1);
    const unsigned t = sr_tries;
    for (unsigned d = 0; d < 365u; d++)  /* a year with a dead store and a change a minute for an hour each day */
    {
        for (unsigned m = 0; m < 60u; m++) { s_u16++; sr_run(60000); }
        now_ms += 23u * 3600000u;
    }
    printf("    a dead store for a year: %u tries, %u writes tried, told %u times\n",
           (unsigned)pmr171_autosave[1], sr_tries, notes);
    CHECK(pmr171_autosave[1] <= 6u + 366u && sr_tries - t <= 2u * 366u && notes == 1);
    bad_all = 0;
    now_ms += 86400000u;
    sr_run(20000);
    CHECK(sr_region_is(5) && pmr171_autosave[0] == 2);
}
/* part of a failed save lands, then the user sets the value back: the store must follow */
static void case_set_back(void)
{
    CHECK(sr_start());
    sr_run(1000);
    s_u16 = 9; s_last = 9; bad_id[0] = ID_LAST;
    uint16_t v = 0;
    sr_run(11000);
    CHECK(pmr171_autosave[1] == 1 && Flash_ReadVariable(101, &v) == 0 && v == 9);
    s_u16 = 1; s_last = 1; bad_id[0] = 0;
    sr_run(90000);
    CHECK(Flash_ReadVariable(101, &v) == 0 && v == 1);
}
/* no room for the autosave (a page with fewer than 16 free): nothing written, told once after 5 looks; the power-off save works */
static void case_no_room(void)
{
    CHECK(sr_start());
    fill_to(PMR171_SLOTS - 10u);
    sr_run(1000);
    region = 4;
    sr_run(200000);
    CHECK(notes == 0 && sr_writes == 0);
    sr_run(3600000);
    CHECK(notes == 1 && sr_writes == 0 && sr_region_is(1) && pmr171_autosave[2] > 50u);
    CHECK(UiConfiguration_SaveEepromValues() == 0 && sr_region_is(4));
}
/* a year with nothing wrong: 40 changes a day and a power-off save each evening; the erases are the page fills, no more */
static void case_year(void)
{
    CHECK(sr_start());
    sr_run(1000);
    const long e0 = erases_all();
    for (unsigned d = 0; d < 365u; d++)
    {
        for (unsigned c = 0; c < 40u; c++)
        {
            df.tune_new += 1000u + 65536u * (c % 3u == 0u); s_u16++;
            sr_run(12000);
            now_ms += 600000u;
        }
        CHECK(UiConfiguration_SaveEepromValues() == 0);
    }
    const long e = erases_all() - e0;
    printf("    a year: %u values written, %ld erases, autosave %u saved, %u failed, %u skipped, told %u times\n", sr_writes, e,
           (unsigned)pmr171_autosave[0], (unsigned)pmr171_autosave[1], (unsigned)pmr171_autosave[2], notes);
    /* a transfer carries the store's live values: under 100 ids here */
    CHECK(e >= 1 && e <= (long)(sr_writes / (4094u - 100u - 16u)) + 1 && pmr171_autosave[1] == 0);
    CHECK((long)notes <= e);   /* only at a page's end, where the autosave has no room until a power-off save */
}

static uint32_t sr_u32(uint16_t hi, uint16_t lo)
{
    uint16_t h = 0, l = 0;
    return Flash_ReadVariable(hi, &h) == 0 && Flash_ReadVariable(lo, &l) == 0 ? (uint32_t)h << 16 | l : 0xFFFFFFFFu;
}
/* review-next-image M3: a save ends a CAT band, and power off and the update save two or three times: the CAT frequency
 * must never be stored as the VFO's own, nor as the one the radio starts on */
static void case_cat_band(void)
{
    const uint32_t own = 7100000u, cat = 7074000u;
    for (int off = 0; off < 2; off++) for (unsigned bad = 0; bad <= 2; bad++)
    {
        CHECK(sr_start());
        const uint32_t start = sr_u32(EEPROM_FREQ_HIGH, EEPROM_FREQ_LOW);
        vfo[VFO_A].band[1] = (VfoReg){ own, 2, 0 };
        df.tune_new = cat; ts.dmod_mode = 4; ts.cat_band_index = 1;
        off_bad = bad; off_saves = off_said = 0;
        if (off) UiDriver_PowerDownCleanup(true); else UiDriver_SaveForRestart();
        CHECK(off_saves == (bad ? 3u : 2u) && off_said == 0);
        CHECK(vfo[VFO_A].band[1].dial_value == own && vfo[VFO_A].band[1].decod_mode == 2);
        CHECK(sr_u32(EEPROM_BAND0_FREQ_HIGH_A + 1, EEPROM_BAND0_FREQ_LOW_A + 1) == own);
        CHECK(sr_u32(EEPROM_FREQ_HIGH, EEPROM_FREQ_LOW) == start);

        /* no CAT band: the dial is the VFO's own, and is stored */
        CHECK(sr_start());
        df.tune_new = cat; off_bad = bad;
        if (off) UiDriver_PowerDownCleanup(true); else UiDriver_SaveForRestart();
        CHECK(sr_u32(EEPROM_BAND0_FREQ_HIGH_A + 1, EEPROM_BAND0_FREQ_LOW_A + 1) == cat);
        CHECK(sr_u32(EEPROM_FREQ_HIGH, EEPROM_FREQ_LOW) == cat && ts.cat_band_index == 255);
    }
    CHECK(sr_start());
    ts.cat_band_index = 1; s_u16 = 77; off_bad = 3; off_said = 0;
    UiDriver_PowerDownCleanup(true);
    CHECK(off_said == 1);                /* every try failed: said */
}

static const struct { const char *name; void (*fn)(void); } sr_cases[] =
{
    { "a save that works says so, and writes nothing twice", case_all_ok },
    { "each value failing alone: said, the rest saved, the next save finishes", case_each_fails },
    { "the first failure is the one reported; a second ends the save", case_first_kept },
    { "keyed or a key-up asked for: nothing written; saved after", case_keyed },
    { "the region set with 986 slots free is saved (23 Dec 2026)", case_region },
    { "a failing store: tries 60 s apart, told once, then one a day until it works", case_retry },
    { "a value set back after a save that half landed is saved", case_set_back },
    { "no room for the autosave: told once, the power-off save works", case_no_room },
    { "a year with nothing wrong: no erase but the page fills", case_year },
    { "power off and the update on a CAT band: the VFO keeps its own frequency", case_cat_band },
};
int main(void)
{
    flash = mmap((void*)(uintptr_t)WIN_BASE, WIN_SIZE, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (flash != (uint8_t*)(uintptr_t)WIN_BASE) { printf("save result: can't map the flash\n"); return 2; }
    int passed = 0, n = (int)(sizeof sr_cases / sizeof sr_cases[0]);
    for (int i = 0; i < n; i++)
    {
        fflush(stdout);
        const pid_t pid = fork();
        if (pid == 0) { alarm(120); sr_cases[i].fn(); fflush(stdout); _exit(fails ? 1 : 0); }
        int st = 0;
        waitpid(pid, &st, 0);
        if (WIFEXITED(st) && WEXITSTATUS(st) == 0) passed++;
        else printf("  FAIL %s (%s %d)\n", sr_cases[i].name, WIFSIGNALED(st) ? "signal" : "exit",
                    WIFSIGNALED(st) ? WTERMSIG(st) : WEXITSTATUS(st));
    }
    printf("save result: %d/%d cases passed\n", passed, n);
    return passed == n ? 0 : 1;
}
