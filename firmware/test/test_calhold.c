/* cat-cal-ram: a TX power calibration set over CAT (A5 0x56, cal id 1) lasts until power-off and is
 * never saved (the owner, 22 Dec 2026); the user's menu change saves as before. The save and the
 * settings hash below copy a made-up pwr_adj table as ui_configuration.c's WriteConfigEntries and
 * SettingsHash read it; the source checks hold the firmware to the same calls. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cal_hold.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

#define BANDS 18
static volatile uint8_t adj[2][BANDS];   /* the live table (ts.pwr_adj) */
static uint8_t store[2][BANDS];          /* the flash store */
static cal_hold h;

static void save(void)   /* autosave and power-off save: both through WriteConfigEntries */
{
    cal_hold_view(&h, true);
    for (int l = 0; l < 2; l++)
        for (int b = 0; b < BANDS; b++)
            store[l][b] = adj[l][b];
    cal_hold_view(&h, false);
}

static uint32_t hash(void)
{
    uint32_t x = 2166136261u;
    cal_hold_view(&h, true);
    for (int l = 0; l < 2; l++)
        for (int b = 0; b < BANDS; b++)
            x = (x ^ adj[l][b]) * 16777619u;
    cal_hold_view(&h, false);
    return x;
}

/* a settings load or "load defaults": ui_configuration.c's ReadConfigEntries sets each cell
 * through ReadConfigEntryData, which lets the cell go of the hold (Pmr171Cat_CalDrop) */
static void load(const uint8_t src[2][BANDS])
{
    for (int l = 0; l < 2; l++)
        for (int b = 0; b < BANDS; b++) {
            adj[l][b] = src[l][b];
            cal_hold_drop(&h, &adj[l][b]);
        }
}

static char *slurp(const char *p)
{
    FILE *f = fopen(p, "rb");
    if (!f) { printf("FAIL cannot read %s\n", p); fails++; return calloc(1, 1); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *s = calloc(1, (size_t)n + 1);
    if (fread(s, 1, (size_t)n, f) != (size_t)n) fails++;
    fclose(f);
    return s;
}

/* the text from `from` to the next "\n}\n" holds every needle, in order */
static bool body_has(const char *src, const char *from, const char *const *needles, int n)
{
    const char *p = strstr(src, from);
    if (!p) return false;
    const char *end = strstr(p, "\n}\n");
    for (int i = 0; i < n; i++) {
        p = strstr(p, needles[i]);
        if (!p || (end && p > end)) return false;
        p += strlen(needles[i]);
    }
    return true;
}

/* review-n9-a L3: no way out of the function between its two CalSaveView calls, or the live table stays on the stored values */
static bool view_closed(const char *src, const char *from)
{
    const char *p = strstr(src, from), *end = p ? strstr(p, "\n}\n") : NULL;
    const char *a = p ? strstr(p, "Pmr171Cat_CalSaveView(true)") : NULL, *b = a ? strstr(a, "Pmr171Cat_CalSaveView(false)") : NULL;
    if (!a || !b || !end || b > end) return false;
    for (const char *q = a; q < b; q++)
        if (!strncmp(q, "return", 6) || !strncmp(q, "goto ", 5)) return false;
    return true;
}

int main(void)
{
    CHECK(view_closed("f()\n{ Pmr171Cat_CalSaveView(true); x(); Pmr171Cat_CalSaveView(false);\n return go;\n}\n", "f()"));
    CHECK(!view_closed("f()\n{ Pmr171Cat_CalSaveView(true); if (!go) { return false; } Pmr171Cat_CalSaveView(false);\n}\n", "f()"));
    for (int l = 0; l < 2; l++)
        for (int b = 0; b < BANDS; b++)
            adj[l][b] = store[l][b] = 50;
    const uint32_t h0 = hash();

    /* a host's write: live (read back, and the power used) is the host's; no save starts; a save keeps 50 */
    CHECK(cal_hold_set(&h, &adj[0][5], 80) && adj[0][5] == 80);
    CHECK(hash() == h0);
    save();
    CHECK(store[0][5] == 50 && adj[0][5] == 80);
    CHECK(cal_hold_set(&h, &adj[0][5], 90) && adj[0][5] == 90);   /* a second write keeps the first stored value */
    save();
    CHECK(store[0][5] == 50 && adj[0][5] == 90);

    /* the user's menu (or a settings load) changes it: its value saves, as before */
    adj[0][5] = 70;
    CHECK(hash() != h0);
    save();
    CHECK(store[0][5] == 70 && adj[0][5] == 70);
    CHECK(cal_hold_set(&h, &adj[0][5], 30));   /* a new host write after that holds 70 */
    save();
    CHECK(store[0][5] == 70 && adj[0][5] == 30);

    /* the menu lands on the host's own value: Pmr171Cat_CalDrop lets it save */
    CHECK(cal_hold_set(&h, &adj[1][2], 66));
    adj[1][2] = 66;
    cal_hold_drop(&h, &adj[1][2]);
    save();
    CHECK(store[1][2] == 66);

    /* #326: a load sets a held cell to exactly the host's value: the next save writes what the load
     * set, not the value stored before the host's write; a host write after the load holds again */
    static uint8_t defaults[2][BANDS], other[2][BANDS];
    memset(defaults, 80, sizeof defaults);
    memset(other, 44, sizeof other);
    save();
    CHECK(cal_hold_set(&h, &adj[0][7], 80) && store[0][7] == 50);
    load(defaults);                                    /* "load defaults" lands on the host's 80 */
    save();
    CHECK(store[0][7] == 80 && adj[0][7] == 80);
    CHECK(cal_hold_set(&h, &adj[0][7], 90));
    save();
    CHECK(store[0][7] == 80 && adj[0][7] == 90);
    CHECK(cal_hold_set(&h, &adj[1][9], 44) && store[1][9] == 80);
    load(other);                                       /* a settings load lands on the host's 44 */
    CHECK(hash() != h0);
    save();
    CHECK(store[1][9] == 44 && store[0][7] == 44 && adj[1][9] == 44);
    CHECK(cal_hold_set(&h, &adj[1][9], 60));
    save();
    CHECK(store[1][9] == 44 && adj[1][9] == 60);

    /* every cell of the table fits; past CAL_HOLD_MAX a write is refused, the cell unchanged */
    CHECK(sizeof adj <= CAL_HOLD_MAX);
    static volatile uint8_t extra[CAL_HOLD_MAX + 1];
    cal_hold big = { .n = 0 };
    for (unsigned i = 0; i < CAL_HOLD_MAX; i++) CHECK(cal_hold_set(&big, &extra[i], 9));
    CHECK(!cal_hold_set(&big, &extra[CAL_HOLD_MAX], 9) && extra[CAL_HOLD_MAX] == 0);
    cal_hold_view(&big, true);
    CHECK(extra[0] == 0 && !cal_hold_set(&big, &extra[0], 7));   /* no write inside a view */
    cal_hold_view(&big, false);
    CHECK(extra[0] == 9);

    /* cat-cal-fields: CAT 0x61-0x63's fields are 32-bit, and set through their Settings row, which lets go of the
     * hold as the user's own set does; then cal_hold_keep32 holds the new value over the one a save would write */
    static volatile int32_t w = -1499;
    static volatile uint32_t volt = 100;
    cal_hold g = { .n = 0 };
    CHECK(cal_hold_saved(&g, &w) == -1499);
#define ROW_SET(c, v) (*(c) = (v), cal_hold_drop(&g, (c)))
#define HOST_SET(c, v) do { const int32_t s_ = cal_hold_saved(&g, (c)); ROW_SET(c, v); CHECK(cal_hold_keep32(&g, (c), s_)); } while (0)
    HOST_SET(&w, 155);
    CHECK(w == 155 && cal_hold_saved(&g, &w) == -1499);
    HOST_SET(&w, -100);                                /* a second one keeps the first stored value, all 32 bits */
    HOST_SET(&volt, 200);
    CHECK(w == -100 && cal_hold_saved(&g, &w) == -1499 && cal_hold_saved(&g, &volt) == 100);
    cal_hold_view(&g, true);
    CHECK(w == -1499 && volt == 100 && cal_hold_saved(&g, &volt) == 100);
    cal_hold_view(&g, false);
    CHECK(w == -100 && volt == 200);
    ROW_SET(&volt, 200);                               /* the user sets the host's own value: it saves now */
    CHECK(cal_hold_saved(&g, &volt) == 200);
    cal_hold_view(&g, true);
    CHECK(volt == 200 && w == -1499);
    cal_hold_view(&g, false);
    HOST_SET(&volt, 0);
    volt = 120;                                        /* changed by a path that doesn't let go */
    CHECK(cal_hold_saved(&g, &volt) == 120);
    static volatile int32_t late = 7;
    late = 9;
    CHECK(!cal_hold_keep32(&big, &late, 7) && late == 7);   /* full: the saved value stays */

    /* the firmware's wiring */
    const char *U = "../uhsdr/mchf-eclipse/drivers/";
    char p[256];
    snprintf(p, sizeof p, "%sui/ui_configuration.c", U);
    char *cfg = slurp(p);
    static const char *const wr[] = { "Pmr171Cat_CalSaveView(true)", "UiConfiguration_WriteOwn(",
                                      "UiConfiguration_WriteConfigEntryData(",
                                      "Pmr171Cat_CalSaveView(false)", "return go;" };
    CHECK(body_has(cfg, "static bool UiConfiguration_WriteConfigEntries(void)", wr, 5));
    CHECK(view_closed(cfg, "static bool UiConfiguration_WriteConfigEntries(void)"));
    static const char *const hs[] = { "Pmr171Cat_CalSaveView(true)", "uitime_hash(h, (const void*)ConfigEntryInfo",
                                      "Pmr171Cat_CalSaveView(false)" };
    CHECK(body_has(cfg, "uint32_t UiConfiguration_SettingsHash(void)", hs, 3));
    CHECK(view_closed(cfg, "uint32_t UiConfiguration_SettingsHash(void)"));
    static const char *const off[] = { "UiConfiguration_WriteConfigEntries()" };
    CHECK(body_has(cfg, "uint16_t UiConfiguration_SaveEepromValues(", off, 1));   /* power-off save */
    /* #326: every load and "load defaults" sets pwr_adj through ReadConfigEntryData (its table's two
     * rows are the only pwr_adj in the file), and that lets the cell go of the hold; after the switch, so
     * for every type (cat-cal-fields: the 32-bit ones too) */
    static const char *const rd[] = { "case ConfigEntry_UInt8:", "UiReadSettingEEPROM_UInt8(ced_ptr->id,ced_ptr->val_ptr,",
                                      "case ConfigEntry_UInt32_16:", "case ConfigEntry_Int32_16:", "\n    }\n",
                                      "Pmr171Cat_CalDrop(ced_ptr->val_ptr)" };
    CHECK(body_has(cfg, "void UiConfiguration_ReadConfigEntryData(const ConfigEntryDescriptor* ced_ptr, bool load_default)", rd, 6));
    static const char *const re[] = { "UiConfiguration_ReadConfigEntryData(&ConfigEntryInfo[idx], d)" };
    CHECK(body_has(cfg, "static void __attribute__ ((noinline)) UiConfiguration_ReadConfigEntries(bool load_default", re, 1));
    int npwr = 0;
    for (const char *q = cfg; (q = strstr(q, "pwr_adj")) != NULL; q++) npwr++;
    CHECK(npwr == 2);
    snprintf(p, sizeof p, "%spmr171/pmr171_cat_glue.c", U);
    char *glue = slurp(p);
    static const char *const cs[] = { "if (id == 1)", "cal_hold_set(&pmr171_cal_hold,", "&ts.pwr_adj[" };
    CHECK(body_has(glue, "static void glue_cal_set(uint8_t id, int32_t v)", cs, 3));
    static const char *const c3[] = { "cal_hold_saved(&pmr171_cal_hold, cell)", "if (Pmr171UiApps_RowSetLink(cal_row(id), v) == 0)",
                                      "cal_hold_keep32(&pmr171_cal_hold, cell, saved)" };
    CHECK(body_has(glue, "static void glue_cal_set(uint8_t id, int32_t v)", c3, 3));
    CHECK(strstr(glue, "ts.pwr_adj[ts.power_level == PA_LEVEL_FULL ? ADJ_FULL_POWER : ADJ_REF_PWR][cal_band()] =") == NULL);
    /* the supply check, the update's battery check and the last key-up's supply take this one: the saved value, never the live one */
    CHECK(strstr(glue, "uint16_t Pmr171Cat_VoltCalSaved(void) { return (uint16_t)cal_hold_saved(&pmr171_cal_hold, &ts.voltmeter_calibrate); }") != NULL);
    static const char *const cc[] = { "id == 5 ? (volatile void *)&ts.dbm_constant", "id == 6 ? (volatile void *)&ts.voltmeter_calibrate",
                                      ": (volatile void *)&ts.freq_cal;" };
    CHECK(body_has(glue, "static volatile void *cal_cell(uint8_t id)", cc, 3));
    snprintf(p, sizeof p, "%sui/menu/ui_menu.c", U);
    char *menu = slurp(p);
    static const char *const mn[] = { "if(tchange)", "Pmr171Cat_CalDrop(adj_ptr)", "RadioManagement_SetPowerLevel(band, pa_level)" };
    CHECK(body_has(menu, "bool __attribute__ ((noinline)) UiDriverMenuBandPowerAdjust(", mn, 3));
    CHECK(strstr(menu, "Pmr171Cat_CalDrop(&ts.dbm_constant)") && strstr(menu, "Pmr171Cat_CalDrop(&ts.voltmeter_calibrate)")
          && strstr(menu, "Pmr171Cat_CalDrop(&ts.freq_cal)"));
    snprintf(p, sizeof p, "%spmr171/pmr171_uiapps_glue.c", U);
    char *ua = slurp(p);
    static const char *const us[] = { "case ST_R_FREQ_CAL:", "ts.freq_cal = v;", "Pmr171Cat_CalDrop(&ts.freq_cal)",
                                      "case ST_R_DBM_CAL:   ts.dbm_constant = v; Pmr171Cat_CalDrop(&ts.dbm_constant)",
                                      "case ST_R_VOLT_CAL:  ts.voltmeter_calibrate = (uint32_t)v; Pmr171Cat_CalDrop(&ts.voltmeter_calibrate)" };
    CHECK(body_has(ua, "static int row_set(void *ctx, unsigned row, int32_t v)", us, 5));
    free(cfg); free(glue); free(menu); free(ua);

    printf("calhold: %s (%d failed)\n", fails ? "FAIL" : "ok", fails);
    return fails ? 1 : 0;
}
