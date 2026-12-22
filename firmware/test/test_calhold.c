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

int main(void)
{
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

    /* the firmware's wiring */
    const char *U = "../uhsdr/mchf-eclipse/drivers/";
    char p[256];
    snprintf(p, sizeof p, "%sui/ui_configuration.c", U);
    char *cfg = slurp(p);
    static const char *const wr[] = { "Pmr171Cat_CalSaveView(true)", "UiConfiguration_WriteConfigEntryData(",
                                      "Pmr171Cat_CalSaveView(false)", "return retval;" };
    CHECK(body_has(cfg, "uint16_t UiConfiguration_WriteConfigEntries()", wr, 4));
    static const char *const hs[] = { "Pmr171Cat_CalSaveView(true)", "uitime_hash(h, (const void*)ConfigEntryInfo",
                                      "Pmr171Cat_CalSaveView(false)" };
    CHECK(body_has(cfg, "uint32_t UiConfiguration_SettingsHash(void)", hs, 3));
    static const char *const off[] = { "UiConfiguration_WriteConfigEntries()" };
    CHECK(body_has(cfg, "uint16_t UiConfiguration_SaveEepromValues(", off, 1));   /* power-off save */
    snprintf(p, sizeof p, "%spmr171/pmr171_cat_glue.c", U);
    char *glue = slurp(p);
    static const char *const cs[] = { "if (id == 1)", "cal_hold_set(&pmr171_cal_hold,", "&ts.pwr_adj[" };
    CHECK(body_has(glue, "static void glue_cal_set(uint8_t id, int32_t v)", cs, 3));
    CHECK(strstr(glue, "ts.pwr_adj[ts.power_level == PA_LEVEL_FULL ? ADJ_FULL_POWER : ADJ_REF_PWR][cal_band()] =") == NULL);
    snprintf(p, sizeof p, "%sui/menu/ui_menu.c", U);
    char *menu = slurp(p);
    static const char *const mn[] = { "if(tchange)", "Pmr171Cat_CalDrop(adj_ptr)", "RadioManagement_SetPowerLevel(band, pa_level)" };
    CHECK(body_has(menu, "bool __attribute__ ((noinline)) UiDriverMenuBandPowerAdjust(", mn, 3));
    free(cfg); free(glue); free(menu);

    printf("calhold: %s (%d failed)\n", fails ? "FAIL" : "ok", fails);
    return fails ? 1 : 0;
}
