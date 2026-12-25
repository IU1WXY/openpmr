/* SPDX-License-Identifier: GPL-3.0-or-later
 * count-freeze: a radio put back to test.14 or test.15 keeps the settings this version saved, and none that touches transmit
 * comes back with more power, less protection or less of a lock than it has here. step_back.sh builds this file once over
 * each version's own code: its settings rows, its settings load, its store (chs2.c, uhsdr_flash.c).
 *   stepb_here         this version: each store it saves holds what it should, and gives every setting back as it was
 *   stepb_here write   those stores, each after the settings it was saved from
 *   stepb_t14          test.14 loads them from its input
 * That a step kept beside watts drives no more there than the watts here is test_pwr_t14's and test_pwr_t15's. */
int flash_store_main(void);
#define main flash_store_main
#include SB_FLASH_TEST
#undef main
#undef CHECK                              /* the store's own ends its case; here every row is told, beside the stores on stdout */
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "  FAIL %s:%d %s\n", SB_NAME, __LINE__, #x); fails++; } } while (0)
#include <stdbool.h>
#include "txprotect.h"
#include "txpolicy.h"
#include SB_DEFS
#ifdef SB_here
#include "wattset.h"
#endif

enum { ConfigEntry_Stop = 0, ConfigEntry_UInt8, ConfigEntry_UInt16, ConfigEntry_UInt32_16, ConfigEntry_Int32_16,
       ConfigEntry_Int16, ConfigEntry_Int32, ConfigEntry_UInt8x2, ConfigEntry_TypeMask = 0xFFFF };
typedef struct { int typeId; uint16_t id; volatile void *val_ptr; int32_t val_default, val_min, val_max; } ConfigEntryDescriptor;
enum { PA_LEVEL_FULL = 0, PA_LEVEL_TUNE_KEEP_CURRENT = 30 };    /* radio_management.h's, the same in all three */
#define CONFIGSTORE_IN_USE_I2C 0x00
#define CONFIGSTORE_IN_USE_FLASH 0xFF

/* what the rows point at; those a version has no row for are left alone */
static struct
{
    uint8_t configstore_in_use, tx_audio_source, power_level, tune_power_level, tx_disable, vswr_protection_threshold;
    int16_t tx_comp_level;
    struct { int inhibit; } dsp;
} ts;
static struct { uint32_t rx_store; } pmr171_diag;
static uint16_t number_of_entries_cur_fw, pmr171_pwr_w, pmr171_pwr_store;
static uint8_t pmr171_tx_range, pmr171_region, pmr171_watt_w, pmr171_tot_timer, pmr171_pa_temp_limit, pmr171_pwr_steps, pmr171_low_power,
               pmr171_tx_comp, pmr171_vox_en, pmr171_tuner_on, pmr171_spur_tx, pmr171_acl_mode, pmr171_tune_hold, pmr171_pwr_pct,
               pmr171_pwr_by, pmr171_pwr_built, pmr171_swr_step;
static bool pmr171_cal_marked;
static const ConfigEntryDescriptor ConfigEntryInfo[] =
{
#include SB_ROWS
    { ConfigEntry_Stop, 0, NULL, 0, 0, 0 },
};

uint16_t ConfigStorage_ReadVariable(uint16_t addr, uint16_t *v) { return Flash_ReadVariable(addr, v); }
uint16_t ConfigStorage_WriteVariable(uint16_t addr, uint16_t v) { return Flash_UpdateVariable(addr, v); }
static int Pmr171EepromCal_LoadDefault(uint16_t id, int d, int marked) { (void)id; (void)marked; return d; }
static int32_t UiConfiguration_CompareConfigBuildVersions(uint32_t a, uint32_t b, uint32_t c) { (void)a; (void)b; (void)c; return 0; }
static void Pmr171Expander_ApplyAnswer(void) { }
static int Pmr171EepromCal_PowerSteps(void) { return 1; }
static uint8_t Pmr171EepromCal_FreshW(uint16_t dw) { (void)dw; return 0; }
static void Pmr171EepromCal_PwrTabMark(void) { }
static void Pmr171EepromCal_PwrStoreRead(void)
{
#ifdef SB_here
    pmr171_pwr_w = wattset_unpack(pmr171_pwr_store, &pmr171_pwr_built);
#endif
}
#include SB_LOAD

/* the settings a store is saved from */
typedef struct
{
    uint16_t dw;                          /* a power in watts set by this version, 0.1 W; 0: by its step */
    int16_t comp;
    uint8_t lock, range, region, watt, swr, temp, level, tune, tot, src, own, vox, tuner, spur, acl, hold;
} sb_t;
enum { CASES = 90 };

static void load(void)                    /* a start of the radio on the flash as it is */
{
    memset(&ts, 0xA5, sizeof ts);
    pmr171_tx_range = pmr171_region = pmr171_watt_w = pmr171_tot_timer = pmr171_pa_temp_limit = pmr171_pwr_steps = pmr171_low_power = 0xA5;
    pmr171_tx_comp = pmr171_vox_en = pmr171_tuner_on = pmr171_spur_tx = pmr171_acl_mode = pmr171_tune_hold = 0xA5;
    pmr171_pwr_w = pmr171_pwr_store = 0xA5A5;
    dc_reset();
    CHECK(Flash_Init() == HAL_OK);
    ts.configstore_in_use = CONFIGSTORE_IN_USE_FLASH;
    UiConfiguration_LoadEepromValues(false, false);
}
#define SAME(what, now, was) do { CHECK((now) == (was)); if ((now) != (was)) fprintf(stderr, "    case %u, %s: %d here, %d in %s\n", c, what, (int)(was), (int)(now), SB_NAME); } while (0)

/* the same in every version: the locks, the bounds and the protection, and the step */
static void check_kept(unsigned c, const sb_t *s)
{
    SAME("TX lock", ts.tx_disable, s->lock);
    SAME("TX range", pmr171_tx_range, s->range);
    SAME("region", pmr171_region, s->region);
    SAME("Watt protection", pmr171_watt_w, s->watt);
    SAME("SWR trip", ts.vswr_protection_threshold, s->swr);
    SAME("PA temp limit", pmr171_pa_temp_limit, s->temp);
    SAME("power step", ts.power_level, s->level);
    SAME("Low power", pmr171_low_power, 1);       /* off, test.14 raises a step to the tuner's lowest */
    SAME("Tune power", ts.tune_power_level, s->tune);
    SAME("own compressor", pmr171_tx_comp, s->own);
    SAME("VOX", pmr171_vox_en, s->vox);
}

#ifdef SB_here
static uint16_t raw(uint16_t id) { uint16_t v = 0xFFFF; CHECK(Flash_ReadVariable(id, &v) == 0); return v; }
static void make(unsigned c, sb_t *s)
{
    static const uint16_t dw[6] = { 0, 1, 10, 50, 100, 200 };
    memset(s, 0, sizeof *s);
    s->dw = dw[c % 6u];
    const uint8_t under = s->dw ? wattset_step_under(EEPROMCAL_MODEL_PMR171, 2u, (uint8_t)(c / 6u % 2u), NULL, NULL, s->dw) : (uint8_t)(1u + c * 7u % 30u);
    CHECK(under >= 1u && under <= 30u);
    s->level = (uint8_t)(PMR171_POWER_STEPS - under);
    s->lock = c & 1u; s->range = (uint8_t)(c / 2u % TXP_RANGE_COUNT); s->region = (uint8_t)(c % TXP_REGION_COUNT);
    s->watt = (uint8_t)(TXPR_WATT_MIN + c * 11u % (TXPR_WATT_MAX - TXPR_WATT_MIN + 1u)); s->swr = (uint8_t)(2u + c % 9u);
    s->temp = (uint8_t)(TXPR_TEMP_MIN + c % (TXPR_TEMP_MAX - TXPR_TEMP_MIN + 1u)); s->tune = (uint8_t)(c % 31u); s->tot = (uint8_t)(40u + c % 26u);
    s->src = (uint8_t)(c % 5u); s->comp = (int16_t)((int)(c % 15u) - 1); s->own = (uint8_t)(c / 3u % 11u);
    s->vox = c / 2u & 1u; s->tuner = c / 4u & 1u; s->spur = c / 8u & 1u; s->acl = (uint8_t)(c / 3u % 4u); s->hold = c / 16u & 1u;
}
static void save(const sb_t *s)
{
    ts.tx_disable = s->lock; pmr171_tx_range = s->range; pmr171_region = s->region; pmr171_watt_w = s->watt; ts.vswr_protection_threshold = s->swr;
    pmr171_pa_temp_limit = s->temp; ts.power_level = s->level; ts.tune_power_level = s->tune; pmr171_tot_timer = s->tot; ts.tx_audio_source = s->src;
    ts.tx_comp_level = s->comp; pmr171_tx_comp = s->own; pmr171_vox_en = s->vox; pmr171_tuner_on = s->tuner; pmr171_spur_tx = s->spur;
    pmr171_acl_mode = s->acl; pmr171_tune_hold = s->hold; pmr171_pwr_store = wattset_pack(s->dw, s->dw != 0u);
    pmr171_low_power = 1; pmr171_pwr_steps = TXPR_MARK_STEPS;
    for (unsigned i = 0; ConfigEntryInfo[i].typeId != ConfigEntry_Stop; i++) CHECK(UiConfiguration_WriteConfigEntryData(&ConfigEntryInfo[i]) == HAL_OK);
}
static void check_here(unsigned c, const sb_t *s)   /* nothing this version does changes: every setting as it was */
{
    load();
    check_kept(c, s);
    SAME("watts", pmr171_pwr_w, s->dw); SAME("watts set here", pmr171_pwr_built, s->dw != 0u);
    SAME("TX timer", pmr171_tot_timer, s->tot); SAME("TX audio from", ts.tx_audio_source, s->src); SAME("compressor", ts.tx_comp_level, s->comp);
    SAME("tuner", pmr171_tuner_on, s->tuner); SAME("10 m and 6 m TX", pmr171_spur_tx, s->spur); SAME("A-CALL mode", pmr171_acl_mode, s->acl);
    SAME("Hold TUNE", pmr171_tune_hold, s->hold);
    CHECK(raw(EEPROM_NUMBER_OF_ENTRIES) == 1013u);
}
static void older_store(void)             /* an update: an older version's own values, as it stored them */
{
    const unsigned c = CASES;
    sb_t s;
    flash_blank();
    load();
    make(7, &s); save(&s);
    CHECK(Flash_UpdateVariable(EEPROM_TX_AUDIO_SRC, 4) == HAL_OK && Flash_UpdateVariable(EEPROM_PMR171_TUNER_ON, 1) == HAL_OK
          && Flash_UpdateVariable(EEPROM_PMR171_SPUR_TX, 1) == HAL_OK && Flash_UpdateVariable(EEPROM_TX_AUDIO_COMPRESS, 0xFFFF) == HAL_OK
          && Flash_UpdateVariable(EEPROM_PMR171_COMP_OFF, 0) == HAL_OK);
    load();
    SAME("TX audio from", ts.tx_audio_source, 4); SAME("tuner", pmr171_tuner_on, 1); SAME("10 m and 6 m TX", pmr171_spur_tx, 1); SAME("compressor", ts.tx_comp_level, -1);
    /* a level set in an older version over a mark of ours */
    CHECK(Flash_UpdateVariable(EEPROM_PMR171_COMP_OFF, 1) == HAL_OK && Flash_UpdateVariable(EEPROM_TX_AUDIO_COMPRESS, 5) == HAL_OK);
    load();
    SAME("compressor", ts.tx_comp_level, 5);
    CHECK(Flash_UpdateVariable(EEPROM_PMR171_TUNER_ON, 0x82) == HAL_OK && Flash_UpdateVariable(EEPROM_PMR171_SPUR_TX, 2) == HAL_OK);   /* no version's */
    load();
    SAME("tuner", pmr171_tuner_on, 0); SAME("10 m and 6 m TX", pmr171_spur_tx, 0);
}
#else
static void check_old(unsigned c, const sb_t *s)
{
    load();
    check_kept(c, s);
    SAME("watts", pmr171_pwr_w, 0);               /* never read as a figure of its own: the step beside them */
    SAME("TX timer", pmr171_tot_timer, s->tot <= 61u ? s->tot : 60u);
    SAME("TX audio from", ts.tx_audio_source, s->src == 4u ? 0u : s->src);
    SAME("compressor", ts.tx_comp_level, s->comp < 0 ? 0 : s->comp);     /* never OFF, which has no limit in test.14 */
    SAME("tuner", pmr171_tuner_on, 0);
    SAME("10 m and 6 m TX", pmr171_spur_tx, 0);
    SAME("A-CALL mode", pmr171_acl_mode, s->acl == 3u ? 0u : s->acl);
#ifdef SB_t15
    SAME("Hold TUNE", pmr171_tune_hold, s->hold);
#endif
}
#endif

int main(int argc, char **argv)
{
    flash = mmap((void*)(uintptr_t)WIN_BASE, WIN_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (flash != (uint8_t*)(uintptr_t)WIN_BASE) { fprintf(stderr, "step back: can't map the flash\n"); return 2; }
    unsigned c = 0;
    sb_t s;
#ifdef SB_here
    const bool write = argc > 1 && strcmp(argv[1], "write") == 0;
    for (; c < CASES; c++)
    {
        make(c, &s);
        if (c % 10u == 0) flash_blank();  /* else over the store before it, as a radio's */
        load();                           /* a radio loads before it saves: the count is one of the rows */
        save(&s);
        if (!write) check_here(c, &s);
        else if (fwrite(&s, sizeof s, 1, stdout) != 1 || fwrite(flash, WIN_SIZE, 1, stdout) != 1) return 1;
    }
    if (write) return fails ? 1 : 0;
    older_store();
#else
    (void)argc; (void)argv;
    while (fread(&s, sizeof s, 1, stdin) == 1)
    {
        flash_blank();
        if (fread(flash, WIN_SIZE, 1, stdin) != 1) break;
        for (uint32_t i = 0; i < NFW; i++) for (uint32_t k = 0; k < FW; k++) if (flash[i * FW + k] != 0xFF) programmed[i] = 1;
        check_old(c++, &s);
    }
    CHECK(c == CASES);
#endif
    printf("step back, %s: %u stores of this version, %d checks failed\n", SB_NAME, c, fails);
    return fails ? 1 : 0;
}
