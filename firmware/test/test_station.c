/* station-grid: the station's grid of 4, 6 or 8 characters (drivers/pmr171/pmr171_station.h) against the GPS's own grid,
 * and the store's functions, cut out of pmr171_ft8_glue.c: a store of an older firmware, one changed by an older firmware or
 * backup, the row's text and the link's FT8_STATION. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pmr171_station.h"
#include "gps.h"
#include "aprsapp.h"

static int checks, failed;
#define CHECK(c, ...) do { checks++; if (!(c)) { if (failed++ < 20) { printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)

/* what the cut functions need of the FT8 glue */
enum { OPE_BAD_VALUE = 4, FXR_IDLE = 0, FXR_S_LINK = 1 };
static struct { int run; } RUN;
static int stops;
static void stop_run(void) { stops++; RUN.run = FXR_IDLE; }
#define fx_run_stop(r, why) stop_run()
static bool fx_run_call_ok(const char *c) { return strlen(c) >= 3 && strpbrk(c, "0123456789") && strspn(c, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/") == strlen(c); }
static uint16_t pmr171_ft8_station[8], pmr171_station_ext[3];
void Pmr171Ft8_StationText(char *out, size_t cap);
void Pmr171Ft8_StationGrid(char *g);
void Pmr171Ft8_StationFull(char *out, size_t cap);
int  Pmr171Ft8_SetStation(const uint8_t *t, uint16_t n, int whole);
static const char *gps_says;     /* the GPS position's grid; NULL: no fix, or "Grid from GPS" off */
static int saves;
static int Pmr171Gps_Grid(char *out, int chars) { if (!gps_says) return 0; memcpy(out, gps_says, (size_t)chars); out[chars] = 0; return chars; }
static void UiDriver_SaveAsk(void) { saves++; }
#include STATION_FN

static int set(const char *t, int whole) { return Pmr171Ft8_SetStation((const uint8_t *)t, (uint16_t)strlen(t), whole); }
static const char *full(void) { static char t[33]; Pmr171Ft8_StationFull(t, sizeof t); return t; }
static const char *text(void) { static char t[17]; Pmr171Ft8_StationText(t, sizeof t); return t; }
static const char *grid(void) { static char g[9]; Pmr171Ft8_StationGrid(g); return g; }

static void name(char *g, unsigned x, unsigned y, unsigned n)      /* the grid of a place in tenths of subsquares: 0-43199 */
{
    g[0] = (char)('A' + x / 2400u); g[1] = (char)('A' + y / 2400u);
    g[2] = (char)('0' + x / 240u % 10u); g[3] = (char)('0' + y / 240u % 10u);
    g[4] = (char)('a' + x / 10u % 24u); g[5] = (char)('a' + y / 10u % 24u);
    g[6] = (char)('0' + x % 10u); g[7] = (char)('0' + y % 10u);
    g[n] = 0;
}

static void test_grid(void)
{
    int32_t la, lo;
    char g[9], b[9];
    for (unsigned i = 0; i < 43200u; i++) {         /* every field, square, subsquare and tenth, each way */
        const unsigned x = i, y = 43199u - i;
        for (unsigned n = 4; n <= 8; n += 2) {
            name(g, x, y, n);
            CHECK(stn_grid_mid(g, &la, &lo) == n, "%s read", g);
            CHECK(gps_grid(la, lo, b, (int)n) == (int)n && !strcmp(b, g), "%s: its middle is in %s", g, b);
            if (n == 6u) { char a[8]; CHECK(aa_grid(la / 10, lo / 10, a, sizeof a) == 6 && !strcmp(a, g), "%s: the page says %s", g, a); }
        }
        /* its south-west edge: that place is in the square, the unit before it in the one beside it */
        const int32_t e = (int32_t)(((int64_t)y * 10000000 + 239) / 240 - 900000000), w = (int32_t)(((int64_t)x * 10000000 + 119) / 120 - 1800000000);
        name(g, x, y, 8);
        CHECK(gps_grid(e, w, b, 8) == 8 && !strcmp(b, g), "%s: its edge is in %s", g, b);
        if (x && y) { name(g, x - 1u, y - 1u, 8); CHECK(gps_grid(e - 1, w - 1, b, 8) == 8 && !strcmp(b, g), "%s: before the edge, %s", g, b); }
    }
    CHECK(stn_grid_mid("FN44", &la, &lo) == 4 && la == 445000000 && lo == -710000000, "FN44: %d %d", (int)la, (int)lo);
    CHECK(stn_grid_mid("FN44aa", &la, &lo) == 6 && la == 440208333 && lo == -719583333, "FN44aa: %d %d", (int)la, (int)lo);
    int32_t l2, o2;
    CHECK(stn_grid_mid("fn44AA", &l2, &o2) == 6 && l2 == la && o2 == lo, "either case");
    static const char *const bad[] = { "", "F", "FN", "FN4", "FN44a", "FN44aa0", "FN44aa000", "SN44", "FS44", "FNA4", "FN4A", "FN44ya", "FN44ay",
        "FN44aaA0", "FN44aa0A", "FN 4", "F-44", "44FN", "FN44 a", "FN44a1", "@N44", "FN:4", "FN4/", "FN44`a", "FN44a{" };
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; i++) {
        l2 = o2 = 7;
        CHECK(stn_grid_len(bad[i]) == 0 && stn_grid_mid(bad[i], &l2, &o2) == 0 && l2 == 7 && o2 == 7, "'%s' is no grid", bad[i]);
    }
    strcpy(g, "fN44Aa09"); stn_grid_norm(g); CHECK(!strcmp(g, "FN44aa09"), "written %s", g);
    CHECK(stn_beacon_amb(0) == 0 && stn_beacon_amb(4) == 0 && stn_beacon_amb(6) == 3 && stn_beacon_amb(8) == 2, "a grid of 4 is no place for a beacon");
}

static void old_store(const char *call, const char *g)              /* as an older firmware writes it: ids 525-532 alone */
{
    uint8_t st[16] = { 0 };
    memcpy(st, call, strlen(call)); memcpy(st + 12, g, strlen(g));
    for (int j = 0; j < 8; j++) pmr171_ft8_station[j] = (uint16_t)(st[2 * j] | (st[2 * j + 1] << 8));
}

static void test_store(void)
{
    CHECK(!strcmp(full(), "") && !strcmp(grid(), ""), "nothing stored");
    old_store("N0CALL", "FN44");
    CHECK(!strcmp(full(), "N0CALL FN44") && !strcmp(grid(), "FN44"), "an old station: '%s'", full());
    memset(pmr171_station_ext, 0xFF, sizeof pmr171_station_ext);
    CHECK(!strcmp(full(), "N0CALL FN44"), "ids never written: '%s'", full());
    memset(pmr171_station_ext, 0, sizeof pmr171_station_ext);
    pmr171_station_ext[0] = 'a' | 'a' << 8;
    CHECK(!strcmp(full(), "N0CALL FN44"), "characters with no check: '%s'", full());

    CHECK(set("N0CALL FN44AA", 1) == 0 && !strcmp(full(), "N0CALL FN44aa") && !strcmp(grid(), "FN44aa"), "6 characters: '%s'", full());
    CHECK(!strcmp(text(), "N0CALL FN44"), "the modes read 4: '%s'", text());
    CHECK(set("N0CALL FN44", 0) == 0 && !strcmp(full(), "N0CALL FN44aa"), "the app sends back what FT8_STATION showed: kept, '%s'", full());
    CHECK(set("N0CALL FN44", 1) == 0 && !strcmp(full(), "N0CALL FN44"), "4 characters in the row: 4, '%s'", full());
    CHECK(set("N0CALL fn44bx37", 1) == 0 && !strcmp(full(), "N0CALL FN44bx37"), "8 characters: '%s'", full());
    CHECK(set("N0CALL FN45", 0) == 0 && !strcmp(full(), "N0CALL FN45"), "another square by the link: '%s'", full());
    CHECK(set("N0CALL FN44aa", 1) == 0 && set("N1CALL FN44", 0) == 0 && !strcmp(full(), "N1CALL FN44"), "another call by the link: '%s'", full());
    CHECK(set("N0CALL/QRPP FN44aa09", 1) == 0 && !strcmp(full(), "N0CALL/QRPP FN44aa09") && strlen(full()) == STN_TEXT_MAX, "the longest: '%s'", full());
    char t[16];
    Pmr171Ft8_StationFull(t, sizeof t); CHECK(strlen(t) < sizeof t && !strncmp(t, "N0CALL/QRPP", 11), "a short buffer: '%s'", t);

    static const char *const no[] = { "N0CALL FN4", "N0CALL FN44a", "N0CALL FN44aa0", "N0CALL FN44aa099", "N0CALL SN44aa", "N0CALL FN44yy", " FN44aa", "NOCALL FN44aa", "N0CALL-9 FN44aa" };
    for (unsigned i = 0; i < sizeof no / sizeof *no; i++)
        for (int w = 0; w < 2; w++) CHECK(set(no[i], w) == OPE_BAD_VALUE && !strcmp(full(), "N0CALL/QRPP FN44aa09"), "'%s' refused, nothing changed", no[i]);

    /* an older firmware, or a backup of its ids, changed the call or the square under the new ids */
    CHECK(set("N0CALL FN44aa", 1) == 0, "6 again");
    uint16_t keep[3]; memcpy(keep, pmr171_station_ext, sizeof keep);
    old_store("N0CALL", "FN45");
    CHECK(!strcmp(full(), "N0CALL FN45"), "the old square's end is not put on another: '%s'", full());
    old_store("N1CALL", "FN44");
    CHECK(!strcmp(full(), "N1CALL FN44"), "nor on another call's: '%s'", full());
    old_store("N0CALL", "FN44");
    CHECK(!strcmp(full(), "N0CALL FN44aa"), "the same station keeps it: '%s'", full());
    for (int j = 0; j < 3; j++) { pmr171_station_ext[j] ^= 1u; CHECK(!strcmp(full(), "N0CALL FN44"), "id %d changed alone: '%s'", j, full()); memcpy(pmr171_station_ext, keep, sizeof keep); }
    CHECK(set("", 0) == 0 && !strcmp(full(), "") && pmr171_station_ext[0] == 0 && pmr171_station_ext[2] == 0, "cleared");
    CHECK(set("N0CALL", 1) == 0 && !strcmp(full(), "N0CALL") && !strcmp(grid(), ""), "a call alone: '%s'", full());
    RUN.run = 2; stops = 0;
    CHECK(set("N0CALL SN44", 1) == OPE_BAD_VALUE && stops == 0, "a refused one stops nothing");
    CHECK(set("N0CALL FN44aa", 1) == 0 && stops == 1, "a new station stops what runs");
}

static void two(uint32_t *t) { station_tick(*t += 1000); station_tick(*t += 1000); }
/* aprs-page-beacon: a fix fills the row's grid */
static void test_from_gps(void)
{
    uint32_t t = 10000;
    RUN.run = FXR_IDLE; stops = 0; saves = 0;
    CHECK(set("N0CALL EM12", 1) == 0, "a grid of 4 typed");
    gps_says = NULL; station_tick(t += 1000);
    CHECK(!strcmp(full(), "N0CALL EM12") && saves == 0, "no fix: as typed, '%s'", full());
    gps_says = "EM12aa09"; station_tick(t += 999);
    CHECK(!strcmp(full(), "N0CALL EM12"), "once a second");
    station_tick(t += 1);
    CHECK(!strcmp(full(), "N0CALL EM12"), "told once: not yet");
    gps_says = "EM02aa09"; station_tick(t += 1000);
    CHECK(!strcmp(full(), "N0CALL EM12"), "another one: not yet either");
    gps_says = "EM12aa09"; station_tick(t += 1000); station_tick(t += 1000);
    CHECK(!strcmp(full(), "N0CALL EM12aa") && !strcmp(text(), "N0CALL EM12") && saves == 1, "a fix: 6 characters, saved, '%s'", full());
    gps_says = NULL; for (int i = 0; i < 5; i++) station_tick(t += 1000);
    CHECK(!strcmp(full(), "N0CALL EM12aa") && saves == 1, "the fix lost: it stays, '%s'", full());
    gps_says = "EM12AB"; two(&t);
    CHECK(!strcmp(full(), "N0CALL EM12ab") && saves == 1, "on the road: the new one, no save of its own, '%s'", full());
    gps_says = "EM13xx"; two(&t);
    CHECK(!strcmp(full(), "N0CALL EM13xx"), "another square, '%s'", full());
    CHECK(set("N0CALL EM13xx37", 1) == 0, "8 typed"); two(&t);
    CHECK(!strcmp(full(), "N0CALL EM13xx37"), "8 characters in the same 6 stay, '%s'", full());
    CHECK(set("N0CALL/QRPP", 1) == 0, "a call alone"); two(&t);
    CHECK(!strcmp(full(), "N0CALL/QRPP EM13xx"), "a call with no grid gets one, '%s'", full());
    CHECK(set("", 1) == 0, "cleared"); two(&t);
    CHECK(!strcmp(full(), "") && !strcmp(grid(), ""), "no call: no grid alone, '%s'", full());
    CHECK(set("N0CALL EM12aa", 1) == 0, "typed"); RUN.run = 2; stops = 0; two(&t);
    CHECK(!strcmp(full(), "N0CALL EM12aa") && stops == 0 && RUN.run == 2, "FT8 runs: not under it, and it goes on, '%s'", full());
    RUN.run = FXR_IDLE; two(&t);
    CHECK(!strcmp(full(), "N0CALL EM13xx"), "after it, '%s'", full());
    gps_says = "EM1"; CHECK(!station_from_gps("EM1\0\0\0"), "no grid at all");
    CHECK(!strcmp(full(), "N0CALL EM13xx"), "nothing changed, '%s'", full());
    gps_says = NULL;
}

/* when the grid may stand in for a missing GPS fix */
static void test_waits(void)
{
    const uint32_t t = STN_GPS_FIRST_MS;
    CHECK(!stn_gps_waits(0, 1, 1, 0) && !stn_gps_waits(0, 1, 1, t), "GPS off in Settings: nothing to wait for");
    CHECK(!stn_gps_waits(1, 0, 0, 0) && !stn_gps_waits(1, 0, 0, t), "no GPS part heard: the grid at once");
    CHECK(stn_gps_waits(1, 0, 1, 0) && stn_gps_waits(1, 0, 1, t - 1u), "heard, no fix yet: ten minutes for the first");
    CHECK(!stn_gps_waits(1, 0, 1, t) && !stn_gps_waits(1, 0, 1, UINT32_MAX), "none in that time (indoors): the grid");
    CHECK(stn_gps_waits(1, 1, 1, t) && stn_gps_waits(1, 1, 0, UINT32_MAX), "had one: waits, however long, heard or not");
}

int main(void)
{
    test_waits();
    test_grid();
    test_store();
    test_from_gps();
    printf("test_station: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
