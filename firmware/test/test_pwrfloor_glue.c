/* tuner-floor: the watts of the tuner's lowest step at a frequency, Pmr171EepromCal_PwrWFloor, and whether power in
 * watts runs there, Pmr171EepromCal_PwrWOn: cut out of the fork's pmr171_eepromcal_glue.c (WFLOOR_FNS) over the real
 * pwrtab, eepromcal, txprotect and txswitch. The points are made up: P (0.1 W) = 0.8 x step^2.
 * sweep-power-3: then the watts a key-up, a tune and an SWR sweep drive at, set under the tuner's lowest: the same
 * file's Pmr171EepromCal_TxFactor, radio_management.c's RadioManagement_SetPowerLevel (RMSTEPS) and the tuner glue's
 * floor, tune level and sweep step (TUNFNS), the points fitted to the owner's meter at the tuner's own steps. */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "eepromcal.h"
#include "pwrtab.h"
#include "rfp_board.h"
#include "tuner.h"
#include "txprotect.h"
#include "txswitch.h"
/* am-bench: AM's map is made after each change of the factor: counted, with the factor it was made for */
static int am_maps;
static float am_pf;
void Pmr171AmLin_Power(void);

static int failures, checks;
#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

enum { DEMOD_USB, DEMOD_LSB, DEMOD_CW, DEMOD_AM, DEMOD_SAM, DEMOD_FM, DEMOD_DIGI };   /* the names only: the glue compares them */
#define PMR171_BOARD 1
#define PMR171_POWER_STEPS 30u
typedef enum { PA_LEVEL_FULL = 0, PA_LEVEL_TUNE_KEEP_CURRENT = 30 } power_level_t;
typedef struct { power_level_t id; int32_t mW; } power_level_desc_t;
typedef struct { const power_level_desc_t *levels; uint32_t count; } pa_power_levels_info_t;
typedef struct { int band_mode; } BandInfo;
typedef float float32_t;
enum { TRX_MODE_RX = 0, TRX_MODE_TX = 1 };
static struct { uint8_t dmod_mode, power_level, txrx_mode, tune_power_level; int32_t power; bool power_modified;
                float32_t tx_power_factor; } ts;
static rfp_board_t pmr171_board;
static uint8_t pmr171_rfpath_model;
static uint16_t pmr171_pwr_w;
static uint8_t pmr171_watt_w;
static uint16_t pmr171_pwrtab[32][PWRTAB_POINTS];
#define EEPROM_PMR171_PWRTAB 880u   /* ui_configuration.h */
static bool tuning;
static bool RadioManagement_Tuning(void) { return tuning; }

#define HZ_40 7165000u
#define HZ_20 14200000u
#define HZ_2M 145000000u
#define SLOT_40 3u
static uint8_t Pmr171EepromCal_TxBandIndex(uint32_t hz, uint8_t *other)
{
    return eepromcal_band_index_tx(EEPROMCAL_MODEL_PMR171, EEPROMCAL_ANY_VARIANT, EEPROMCAL_PLAN_ITU2, hz, other);
}
static struct { int ok; uint8_t range; } pmr171_txcal = { 1, 0 };
static eepromcal_hfp_t pmr171_hfp;
static pwrtab_drive_t pmr171_pwr_last;
static uint16_t pmr171_pwr_last_set;
static uint16_t pwr_set_at(uint32_t hz);
int Pmr171EepromCal_PwrWOn(uint32_t hz);
uint16_t Pmr171EepromCal_PwrWFloor(uint32_t hz, uint8_t floor);
int Pmr171EepromCal_TxFactor(uint32_t hz, uint8_t step, uint8_t cap, float *pf);
uint8_t Pmr171Tuner_PowerFloor(void);
#include WFLOOR_FNS

/* radio_management.c's side: in steps, the hold and the step-down as the TX protection says */
static uint32_t dial = HZ_40;
static uint32_t RadioManagement_GetTXDialFrequency(void) { return dial; }
static bool radioManagement_SwitchTxRx_running;
static struct { bool high_vswr_detected; } swrm;
static int held, stepped;
static float32_t pmr171_pf_cap = -1;
static int Pmr171TxProtect_LevelHeld(void) { return held; }
static bool Pmr171TxProtect_Stepped(void) { return stepped != 0; }
static void Pmr171TxProtect_HoldStart(uint8_t asked) { (void)asked; }
static const struct { int32_t max_am_power, reference_power; } mchf_pa = { 2000, 5000 };
static const pa_power_levels_info_t mchf_power_levelsInfo;
static power_level_desc_t step_levels[PMR171_POWER_STEPS];
static const pa_power_levels_info_t pmr171_step_levelsInfo = { step_levels, PMR171_POWER_STEPS };
static const pa_power_levels_info_t *RadioManagement_PowerLevels(void) { return &pmr171_step_levelsInfo; }
static uint8_t RadioManagement_PowerLevelMin(void) { return PMR171_POWER_STEPS - 1u; }
static uint8_t pmr171_step_now, pmr171_cap_now;
static uint8_t Pmr171EepromCal_StepInEffect(uint8_t st, int fm) { return eepromcal_step_in_effect(st, EEPROMCAL_MODEL_PMR171, pmr171_txcal.range, pmr171_board.a, fm); }
static bool RadioManagement_SetBandPowerFactor(const BandInfo *b, int32_t p)   /* its PMR-171 HF line */
{
    float pf = 0;
    (void)b; (void)p;
    CHECK(Pmr171EepromCal_TxFactor(dial, pmr171_step_now, pmr171_cap_now, &pf) == 1);
    ts.tx_power_factor = pf;
    return true;
}
static bool RadioManagement_UsesTxSidetone(void) { return false; }
static void Codec_TxSidetoneSetgain(uint8_t m) { (void)m; }
uint8_t RadioManagement_PowerStepSet(void);
uint8_t RadioManagement_PowerStepUse(uint8_t set);
uint8_t RadioManagement_PowerStepDrive(uint8_t set);
bool RadioManagement_SetPowerLevel(const BandInfo *band, power_level_t power_level);
#include RMSTEPS

/* the tuner glue's side */
static struct { const tun_layout_t *lay; } tn;
static bool setup(void) { return tn.lay != NULL; }
static uint8_t pmr171_low_power;
static char over_text[40];
const char *Pmr171Tuner_LowPowerNote(void);
uint8_t Pmr171Tuner_SweepStep(uint32_t lo, uint32_t hi);
#include TUNFNS

#define SET_STEP 20u   /* the user's step, not used in watts on a measured band */
/* The factor in the last SetPowerLevel as a step (the drive goes with the step), and the watts the points give there:
 * the kind's drive ratio taken out (pwrtab.c: its watts are the table's at factor / ratio), as the points are FM's. */
static float drive_w(float *step)
{
    float f25 = 0;
    uint8_t other;
    const uint8_t slot = Pmr171EepromCal_TxBandIndex(dial, &other);
    const pwrtab_model_t *m = pwrtab_model(EEPROMCAL_MODEL_PMR171, 2);
    CHECK(eepromcal_hfp_factor(EEPROMCAL_MODEL_PMR171, 2, &pmr171_hfp, slot, 0, 25, &f25) == 1 && f25 > 0);
    *step = 25.0f * ts.tx_power_factor / f25;
    const float s = *step * 10000.0f / (float)m->drive_x10000[tx_kind()];
    const uint8_t b = tun_band(dial);
    return tn.lay->floor_dw[b] / 10.0f * s * s / (float)(tn.lay->floor_step[b] * tn.lay->floor_step[b]);
}
static const BandInfo band_any;
static float key_w(float *step)   /* a normal key-up */
{
    ts.txrx_mode = TRX_MODE_TX;
    RadioManagement_SetPowerLevel(&band_any, (power_level_t)(PMR171_POWER_STEPS - SET_STEP));
    const float w = drive_w(step);
    ts.txrx_mode = TRX_MODE_RX;
    ts.power_level = PMR171_POWER_STEPS - SET_STEP;
    return w;
}
static float tune_w(uint8_t level, float *step)   /* RadioManagement_Tune at level, or as the TX power */
{
    ts.tune_power_level = level;
    tuning = true;
    ts.txrx_mode = TRX_MODE_TX;
    RadioManagement_SetPowerLevel(&band_any, (power_level_t)(level == PA_LEVEL_TUNE_KEEP_CURRENT ? ts.power_level : level));
    const float w = drive_w(step);
    tuning = false;
    ts.txrx_mode = TRX_MODE_RX;
    ts.power_level = PMR171_POWER_STEPS - SET_STEP;
    ts.tune_power_level = PA_LEVEL_TUNE_KEEP_CURRENT;
    return w;
}
#define NEAR(a, b) ((a) > (b) * 0.97f && (a) < (b) * 1.05f)   /* the figure is 0.1 W rounded up, the points whole 0.1 W */

static void under_floor(void)
{
    static const uint32_t hz[] = { 1900000u, 3700000u, 7165000u, 14200000u, 18100000u };
    static const uint8_t s[5] = { 5, 10, 15, 20, 25 };
    tn.lay = tun_layout(EEPROMCAL_MODEL_PMR171, 2);
    CHECK(tn.lay != NULL);
    pmr171_board.model = pmr171_rfpath_model = EEPROMCAL_MODEL_PMR171;
    pmr171_board.a = 2;
    pmr171_hfp.row_ok = pmr171_hfp.b_ok = 1u;
    pmr171_watt_w = 20;
    ts.dmod_mode = DEMOD_USB;
    ts.power_level = PMR171_POWER_STEPS - SET_STEP;
    ts.tune_power_level = PA_LEVEL_TUNE_KEEP_CURRENT;
    const pwrtab_model_t *m = pwrtab_model(EEPROMCAL_MODEL_PMR171, 2);
    for (unsigned i = 0; i < sizeof hz / sizeof hz[0]; i++) {
        uint8_t other;
        dial = hz[i];
        const uint8_t b = tun_band(dial), slot = Pmr171EepromCal_TxBandIndex(dial, &other), fl = tn.lay->floor_step[b],
                      ts0 = tun_tune_step(tn.lay, 2, 0, dial);   /* tune-range-2: the tune's own step, CW's */
        const float fw = tn.lay->floor_dw[b] / 10.0f;
        CHECK(fl > 1u && pwrtab_row(m, slot) >= 0);
        pmr171_hfp.row[slot] = 100u;
        for (unsigned k = 0; k < PWRTAB_POINTS; k++)
            pmr171_pwrtab[pwrtab_row(m, slot)][k] =
                k < 5u ? pwrtab_pack(s[k], (uint16_t)(fw * 10.0f * s[k] * s[k] / (float)(fl * fl) + 0.5f)) : 0xFFFFu;
        for (unsigned low = 0; low < 2u; low++) {
            float ks, ts_, ss, w;
            pmr171_low_power = (uint8_t)low;
            pmr171_pwr_w = 10;                                     /* 1 W, under the tuner's lowest on every band */
            const uint8_t cap = Pmr171Tuner_SweepStep(dial, dial);
            const float kw = key_w(&ks), tw = tune_w(level_for(dial), &ts_),
                        sw = tune_w((uint8_t)(PMR171_POWER_STEPS - cap), &ss);
            printf("%8u Hz, set 1.0 W, Low power %s: key-up %.1f W, tune %.1f W, sweep to step %u %.1f W (drive as step %.1f, %.1f, %.1f)\n",
                   (unsigned)dial, low ? "on " : "off", (double)kw, (double)tw, cap, (double)sw, (double)ks, (double)ts_, (double)ss);
            if (low) {
                CHECK(kw < 1.1f && tw < 1.1f && sw < 1.1f && cap < fl);
            } else {
                CHECK(NEAR(kw, fw));                               /* a normal key-up is raised to the tuner's lowest */
                CHECK(cap == (ts0 < fl ? ts0 : fl) && ts_ < (float)ts0 + 0.01f && ss < (float)ts0 + 0.01f);
                CHECK(NEAR(tw, fw) && NEAR(sw, fw));               /* and the tuner's tune and a sweep to the same figure */
                CHECK(NEAR(tune_w(PA_LEVEL_TUNE_KEEP_CURRENT, &w), fw));   /* TUNE as the TX power */
            }
            /* a tune's own step under the lowest is never raised past that step */
            CHECK(tune_w(PMR171_POWER_STEPS - 1u, &w) < 1.1f && w < 1.01f);
            /* nor a protection's: a hold at step 2, and the step-down after it, in a key-up and in a tune */
            held = (int)PMR171_POWER_STEPS - 2;
            stepped = 1;
            CHECK(key_w(&w) < 1.1f && w < 2.01f);
            CHECK(tune_w(level_for(dial), &w) < 1.1f && w < 2.01f);
            held = 0;
            CHECK(key_w(&w) < 1.1f);                               /* a protection's lower step keeps the set watts */
            CHECK(tune_w(PA_LEVEL_TUNE_KEEP_CURRENT, &w) < 1.1f);  /* in a TUNE as the TX power too */
            stepped = 0;
            CHECK(pmr171_pwr_w == 10u);                            /* the set figure is kept */
            /* over the lowest nothing is raised: 8 W runs at 8 W, a tune at the lower of it and its own step */
            pmr171_pwr_w = 80;
            CHECK(NEAR(key_w(&w), 8.0f));
            const float t8 = tune_w(level_for(dial), &w);
            CHECK(t8 < 8.4f && w < (float)ts0 + 0.01f);
        }
    }
    /* a Watt protection under the tuner's lowest: no floor, the set 1 W stands everywhere, and no tune starts there */
    float w;
    dial = 7165000u;
    pmr171_low_power = 0;
    pmr171_pwr_w = 10;
    pmr171_watt_w = 3;   /* 40 m's tune step gives 4.0 W, the floor's 4.3 in FM */
    CHECK(Pmr171Tuner_PowerFloor() == 0u && tune_over(dial) != NULL && Pmr171Tuner_SweepStep(dial, dial) == 1u);
    CHECK(key_w(&w) < 1.1f && tune_w(level_for(dial), &w) < 1.1f);
    /* another power range than the one the steps were read on: no floor, as in steps */
    pmr171_watt_w = 20;
    pmr171_txcal.range = 1;
    CHECK(Pmr171Tuner_PowerFloor() == 0u && tune_w(level_for(dial), &w) < 1.1f);
    pmr171_txcal.range = 0;
}

static uint16_t at(uint8_t mode, uint8_t watt, uint8_t floor)
{
    ts.dmod_mode = mode;
    pmr171_watt_w = watt;
    return Pmr171EepromCal_PwrWFloor(HZ_40, floor);
}

void Pmr171AmLin_Power(void) { am_maps++; am_pf = (float)ts.tx_power_factor; }
int main(void)
{
    const pwrtab_model_t *m = pwrtab_model(EEPROMCAL_MODEL_PMR171, 2);
    const int r = pwrtab_row(m, SLOT_40);
    CHECK(m != NULL && r >= 0 && m->store_first == EEPROM_PMR171_PWRTAB);
    if (failures) return 1;
    memset(pmr171_pwrtab, 0xFF, sizeof pmr171_pwrtab);
    static const uint8_t s[5] = { 5, 10, 15, 20, 25 };
    static const uint16_t w[5] = { 20, 80, 180, 320, 500 };
    for (unsigned i = 0; i < 5u; i++) pmr171_pwrtab[r][i] = pwrtab_pack(s[i], w[i]);
    memset(&pmr171_board, 0, sizeof pmr171_board);
    pmr171_board.model = EEPROMCAL_MODEL_PMR171;
    pmr171_board.a = 2;
    pmr171_rfpath_model = EEPROMCAL_MODEL_PMR171;

    pmr171_pwr_w = 0;                        /* in steps: no watts, no floor in watts */
    CHECK(!Pmr171EepromCal_PwrWOn(HZ_40) && at(DEMOD_CW, 20, 14) == 0u);
    pmr171_pwr_w = 39;                       /* 3.9 W */
    CHECK(Pmr171EepromCal_PwrWOn(HZ_40));
    CHECK(at(DEMOD_CW, 20, 14) == 157u);     /* 0.8 x 14 x 14 = 156.8, up */
    CHECK(at(DEMOD_FM, 20, 10) == 80u);
    CHECK(at(DEMOD_USB, 20, 4) == 13u && at(DEMOD_LSB, 20, 4) == 13u);
    CHECK(at(DEMOD_AM, 20, 5) == 80u);       /* AM: the peak, 4 x the carrier's 2.0 W */
    tuning = true;
    CHECK(at(DEMOD_FM, 20, 10) == 80u && at(DEMOD_USB, 20, 10) == 80u);
    tuning = false;
    CHECK(at(DEMOD_CW, 20, 0) == 0u);        /* no floor: Low power on, or a band not measured */

    CHECK(at(DEMOD_CW, 16, 14) == 157u);     /* not where the watt protection refuses that figure as a setting */
    CHECK(at(DEMOD_CW, 15, 14) == 0u);
    CHECK(at(DEMOD_CW, 50, 15) == 180u);     /* nor where the 20 W hold does */
    CHECK(at(DEMOD_CW, 50, 16) == 0u);

    CHECK(Pmr171EepromCal_PwrWFloor(HZ_20, 14) == 0u);                                        /* no points there */
    CHECK(!Pmr171EepromCal_PwrWOn(HZ_2M) && Pmr171EepromCal_PwrWFloor(HZ_2M, 14) == 0u);      /* V/UHF: steps */
    pmr171_board.model = pmr171_rfpath_model = 0;                                             /* another model */
    CHECK(!Pmr171EepromCal_PwrWOn(HZ_40) && at(DEMOD_CW, 20, 14) == 0u);
    under_floor();
    printf("pwrfloor glue: %d checks, %d failed\n", checks, failures);
    return failures != 0;
}
