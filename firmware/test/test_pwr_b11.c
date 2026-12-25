/* watts-power-3: batch 11's own code (commit B11 in the Makefile, unpacked from git, not copied here) on the settings and
 * the channels this build stores: it never drives more than this build does for the same setting. B11_TEST is its own
 * test_pwrfloor_glue.c, for its stubs over its real drive code; B11_READ and B11_ROW its settings read and the power's
 * row; its chanui.c is linked. The figures are test_pwrfloor_glue's: range, Hz, mode, store, level, a channel's bytes 5
 * and 2, this build's drive. Low power is on: off, both builds raise a step to the tuner's lowest (the report). */
#define main b11_main
#include B11_TEST
#undef main
#include "chanui.h"

static uint16_t stored;
static int ConfigStorage_ReadVariable(uint16_t addr, uint16_t *v) { (void)addr; *v = stored; return 0; }
#include B11_READ
enum { ConfigEntry_UInt16 };
#define EEPROM_PMR171_PWR_W 989
static const struct { int type, id; uint16_t *val; uint16_t def, min, max; } row =
#include B11_ROW
;

static chan_record_t rec;
static uint8_t ext[CHAN_EXT_SIZE] = { CHANUI_EXT_VERSION };
static void ld(uint16_t i, chan_record_t *r) { (void)i; *r = rec; }
static int st(uint16_t i, const chan_record_t *r) { (void)i; rec = *r; return 0; }
static uint8_t bandof(uint32_t hz) { (void)hz; return 1; }
static bool ldx(uint16_t i, uint8_t e[CHAN_EXT_SIZE]) { (void)i; memcpy(e, ext, CHAN_EXT_SIZE); return true; }
static int stx(uint16_t i, const uint8_t e[CHAN_EXT_SIZE]) { (void)i; memcpy(ext, e, CHAN_EXT_SIZE); return 0; }
static const struct chan_backend BE = { ld, st, bandof, ldx, stx, NULL };

static float drive(uint8_t level)   /* a key-up at level */
{
    ts.power_level = level;
    radioManagement_SwitchTxRx_running = true;
    RadioManagement_SetPowerLevel(&band_any, (power_level_t)level);
    radioManagement_SwitchTxRx_running = false;
    return ts.tx_power_factor;
}

int main(int argc, char **argv)
{
    FILE *in = argc > 1 ? fopen(argv[1], "r") : NULL;
    if (!in) { printf("pwr b11: no figures\n"); return 1; }
    unsigned range, hz, mode, store, level, b, e2, n = 0, step_more = 0, chan_more = 0, chan_step = 0, on = 0, none = 0;
    float f;
    tn.lay = tun_layout(EEPROMCAL_MODEL_PMR171, 2);
    pmr171_board.model = pmr171_rfpath_model = EEPROMCAL_MODEL_PMR171;
    pmr171_board.a = 2;
    pmr171_hfp.row_ok = pmr171_hfp.b_ok = 1u;
    pmr171_watt_w = 20; pmr171_low_power = 1;
    ts.tune_power_level = PA_LEVEL_TUNE_KEEP_CURRENT;
    memset(pmr171_pwrtab, 0xFF, sizeof pmr171_pwrtab);
    for (unsigned i = 0; i < sizeof pmr171_hfp.row / sizeof pmr171_hfp.row[0]; i++) pmr171_hfp.row[i] = 100u;
    chan_init(&BE);
    chanui_power_steps(true);
    while (fscanf(in, "%u %u %u %u %u %u %u %f", &range, &hz, &mode, &store, &level, &b, &e2, &f) == 8) {
        n++;
        pmr171_txcal.range = (uint8_t)range; dial = hz; ts.dmod_mode = (uint8_t)mode;
        stored = (uint16_t)store;
        pmr171_pwr_w = 77;
        UiReadSettingEEPROM_UInt16(row.id, row.val, row.def, row.min, row.max, false);
        on += pmr171_pwr_w != 0u;                       /* the figure read as a step: its mark is out of the row's range */
        const float d = drive((uint8_t)level);
        step_more += d > f;
        none += !(d > 0);                               /* it does drive: nothing refused */
        pmr171_pwr_w = 0;
        ext[CHANUI_EXT_STEP] = (uint8_t)b; ext[CHANUI_EXT_POWER] = (uint8_t)e2;
        const uint8_t s = chanui_ext_step(0);
        chan_step += s < 1u || s > PMR171_POWER_STEPS;
        if (s) chan_more += drive((uint8_t)(PMR171_POWER_STEPS - s)) > f;
    }
    fclose(in);
    const bool bad = n < 9000u || on || none || step_more || chan_more || chan_step || failures;
    printf("pwr b11: %u settings; read as watts %u, more drive %u, no drive %u, a channel's %u, a channel with no step %u%s\n",
           n, on, step_more, none, chan_more, chan_step, bad ? " FAILED" : "");
    return bad;
}
