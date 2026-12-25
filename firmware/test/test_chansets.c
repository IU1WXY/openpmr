/* Host tests for chansets: the plans' anchors, the blocks, and loading through the
 * channel manager into a RAM backend. */
#include "chansets.h"
#include "cat_proto.h"
#include "txpolicy.h"
#include <stdio.h>
#include <string.h>

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

static chan_record_t store[CHAN_COUNT];
static int refuse_from = -1;
static unsigned stores;
static void b_load(uint16_t i, chan_record_t *r) { *r = store[i]; }
static int b_store(uint16_t i, const chan_record_t *r)
{
    if (refuse_from >= 0 && i >= refuse_from) return -1;
    store[i] = *r; stores++; return 0;
}
static uint8_t xt[CHAN_COUNT][CHAN_EXT_SIZE];                 /* the extensions, chanui.h's layout 1; byte 0 is 0: none */
static bool b_load_ext(uint16_t i, uint8_t x[CHAN_EXT_SIZE]) { memcpy(x, xt[i], CHAN_EXT_SIZE); return xt[i][0] != 0; }
static int b_store_ext(uint16_t i, const uint8_t x[CHAN_EXT_SIZE]) { memcpy(xt[i], x, CHAN_EXT_SIZE); return 0; }
static const struct chan_backend be = { b_load, b_store, NULL, b_load_ext, b_store_ext, NULL };

static int at(uint8_t reg, uint16_t slot, const char *name, uint32_t rx, uint32_t tx, uint8_t mode)
{
    struct chansets_entry e;
    if (!chansets_entry_at(reg, slot, &e)) { printf("no entry %u region %u\n", slot, reg); return 0; }
    int ok = strcmp(e.name, name) == 0 && e.rx_hz == rx && e.tx_hz == tx && e.mode == mode;
    if (!ok) printf("slot %u: %s %u %u %u\n", slot, e.name, (unsigned)e.rx_hz, (unsigned)e.tx_hz, e.mode);
    return ok;
}

static unsigned count(uint8_t reg, unsigned b)
{
    unsigned n = 0;
    struct chansets_entry e;
    for (unsigned s = chansets_blocks[b].first; s < chansets_blocks[b].first + chansets_blocks[b].slots; s++)
        n += (unsigned)chansets_entry_at(reg, (uint16_t)s, &e);
    return n;
}

/* Regional and the channel sets agree: every channel a region's sets transmit on
 * is allowed in its mode, weather and AIS are not, and each service row of the
 * policy starts and ends FM's span from a channel of the set (PMR446 and UHF CB have no set). */
static int txp_mode_of(uint8_t m)
{
    return m == CAT_M_AM ? TXP_MODE_AM : m == CAT_M_USB ? TXP_MODE_USB : TXP_MODE_FM;
}

static void t_regional_agrees(void)
{
    const uint32_t half = txp_mode_span[TXP_MODE_FM].above_hz;
    for (uint8_t r = 1; r < TXP_REGION_COUNT; r++) {
        txp_settings_t s;
        txp_settings_default(&s);
        CHECK(txp_set_region(&s, r) == TXP_OK && txp_set_tx_range(&s, TXP_RANGE_REGIONAL) == TXP_OK);
        const txp_plan_t *sv = &txp_services[r];
        unsigned edge_lo[16] = { 0 }, edge_hi[16] = { 0 };
        for (unsigned b = 0; b < CHANSETS_BLOCKS; b++) {
            if (chansets_blocks[b].first == CHANSETS_HAM_FIRST)
                continue;                                    /* ham: txp_plans, tested there */
            for (unsigned i = chansets_blocks[b].first; i < chansets_blocks[b].first + chansets_blocks[b].slots; i++) {
                struct chansets_entry e;
                if (!chansets_entry_at(r, (uint16_t)i, &e))
                    continue;
                const int rx_only = e.name[0] == 'W' || strstr(e.name, "87B") || strstr(e.name, "88B");
                const txp_result_t got = txp_check(&s, e.tx_hz, (txp_mode_t)txp_mode_of(e.mode));
                CHECK(rx_only ? got == TXP_REFUSED_REGION_BAND : got == TXP_OK);
                if (rx_only)
                    continue;
                CHECK(txp_check(&s, e.tx_hz, TXP_MODE_AM) == TXP_OK && txp_check(&s, e.tx_hz, TXP_MODE_FM) == TXP_OK);
                for (size_t k = 0; k < sv->count && k < 16; k++) {
                    edge_lo[k] += sv->ranges[k].lo_hz + half == e.tx_hz;
                    edge_hi[k] += sv->ranges[k].hi_hz - half == e.tx_hz;
                }
            }
        }
        CHECK(sv->count > 0 && sv->count <= 16);
        for (size_t k = 0; k < sv->count && k < 16; k++)
            if (strcmp(sv->ranges[k].name, "PMR446") != 0 && strcmp(sv->ranges[k].name, "UHF CB") != 0)
                CHECK(edge_lo[k] > 0 && edge_hi[k] > 0);
    }
    CHECK(txp_services[TXP_REGION_NONE].count == 0);
}

int main(void)
{
    const uint8_t US = TXP_REGION_US, CA = TXP_REGION_CANADA, R1 = TXP_REGION_ITU1, R2 = TXP_REGION_ITU2,
                  R3 = TXP_REGION_ITU3, NO = TXP_REGION_NONE;
    /* CB */
    CHECK(at(US, 800, "CB 01", 26965000, 26965000, CAT_M_AM));
    CHECK(at(US, 818, "CB 19", 27185000, 27185000, CAT_M_AM));
    CHECK(at(US, 822, "CB 23", 27255000, 27255000, CAT_M_AM));
    CHECK(at(US, 823, "CB 24", 27235000, 27235000, CAT_M_AM));
    CHECK(at(US, 839, "CB 40", 27405000, 27405000, CAT_M_AM));
    CHECK(at(R1, 818, "CB 19", 27185000, 27185000, CAT_M_NFM));
    CHECK(at(R3, 800, "CB 01", 26965000, 26965000, CAT_M_AM) && at(NO, 800, "CB 01", 26965000, 26965000, CAT_M_AM));
    /* marine */
    CHECK(at(R1, 865, "MARINE 16", 156800000, 156800000, CAT_M_WFM));
    CHECK(at(US, 855, "MARINE 06", 156300000, 156300000, CAT_M_WFM));
    CHECK(at(R2, 875, "MARINE 26", 161900000, 157300000, CAT_M_WFM));
    CHECK(at(US, 875, "MARINE 26", 161900000, 157300000, CAT_M_WFM));
    CHECK(at(US, 871, "MARINE 22A", 157100000, 157100000, CAT_M_WFM));
    CHECK(at(CA, 871, "MARINE 22A", 157100000, 157100000, CAT_M_WFM));
    CHECK(at(R1, 871, "MARINE 22", 161700000, 157100000, CAT_M_WFM));
    CHECK(at(R1, 878, "MARINE 60", 160625000, 156025000, CAT_M_WFM));
    CHECK(at(R1, 888, "MARINE 70", 156525000, 156525000, CAT_M_WFM));
    CHECK(at(R1, 906, "MARINE 88", 157425000, 157425000, CAT_M_WFM));
    CHECK(at(US, 906, "MARINE 88A", 157425000, 157425000, CAT_M_WFM));
    CHECK(at(R1, 907, "MARINE 87B", 161975000, 161975000, CAT_M_WFM));
    CHECK(at(US, 909, "WX1", 162550000, 162550000, CAT_M_WFM));
    CHECK(at(CA, 915, "WX7", 162525000, 162525000, CAT_M_WFM));
    struct chansets_entry e;
    CHECK(!chansets_entry_at(R1, 909, &e) && !chansets_entry_at(R2, 909, &e) && chansets_entry_at(NO, 909, &e));
    /* 2 m and 70 cm */
    CHECK(at(US, 940, "146.520 CALL", 146520000, 146520000, CAT_M_WFM));
    CHECK(at(CA, 943, "446.000 CALL", 446000000, 446000000, CAT_M_WFM));
    CHECK(at(R2, 945, "144.200 SSB", 144200000, 144200000, CAT_M_USB));
    CHECK(at(US, 947, "144.390 APRS", 144390000, 144390000, CAT_M_WFM));
    CHECK(at(R1, 948, "145.500 CALL", 145500000, 145500000, CAT_M_WFM));
    CHECK(at(R1, 955, "144.800 APRS", 144800000, 144800000, CAT_M_WFM));
    CHECK(at(R1, 956, "145.800 ISS", 145800000, 145800000, CAT_M_WFM));
    CHECK(!chansets_entry_at(R1, 940, &e) && !chansets_entry_at(US, 948, &e));
    CHECK(chansets_entry_at(NO, 940, &e) && chansets_entry_at(NO, 948, &e));
    /* MURS, FRS, GMRS */
    CHECK(at(US, 960, "MURS 1", 151820000, 151820000, CAT_M_NFM));
    CHECK(at(R2, 964, "MURS 5", 154600000, 154600000, CAT_M_WFM));
    CHECK(!chansets_entry_at(CA, 960, &e) && !chansets_entry_at(R1, 960, &e));
    CHECK(at(CA, 970, "FRS 01", 462562500, 462562500, CAT_M_NFM));
    CHECK(at(US, 977, "FRS 08", 467562500, 467562500, CAT_M_NFM));
    CHECK(at(US, 991, "FRS 22", 462725000, 462725000, CAT_M_NFM));
    CHECK(at(US, 992, "GMRS 15R", 462550000, 467550000, CAT_M_WFM));
    CHECK(at(NO, 999, "GMRS 22R", 462725000, 467725000, CAT_M_WFM));
    /* region-plans: no GMRS repeater inputs in the Canadian set, no marine channel 60 in the US one */
    CHECK(at(CA, 991, "FRS 22", 462725000, 462725000, CAT_M_NFM) && at(CA, 983, "FRS 14", 467712500, 467712500, CAT_M_NFM));
    for (uint16_t k = 992; k <= 999; k++)
        CHECK(!chansets_entry_at(CA, k, &e) && chansets_entry_at(US, k, &e) && chansets_entry_at(R2, k, &e));
    CHECK(!chansets_entry_at(US, 878, &e) && at(US, 850, "MARINE 01A", 156050000, 156050000, CAT_M_WFM));
    CHECK(at(CA, 878, "MARINE 60", 160625000, 156025000, CAT_M_WFM) && at(R2, 878, "MARINE 60", 160625000, 156025000, CAT_M_WFM));
    CHECK(!chansets_entry_at(R1, 970, &e) && !chansets_entry_at(R3, 970, &e));
    /* Canada's marine channels that aren't the US ones; ITU 27 and 28 on one frequency, not in North America */
    CHECK(at(CA, 850, "MARINE 01", 160650000, 156050000, CAT_M_WFM) && at(CA, 852, "MARINE 03", 160750000, 156150000, CAT_M_WFM));
    CHECK(at(CA, 853, "MARINE 04A", 156200000, 156200000, CAT_M_WFM) && at(CA, 872, "MARINE 23", 161750000, 157150000, CAT_M_WFM));
    CHECK(at(CA, 880, "MARINE 62A", 156125000, 156125000, CAT_M_WFM) && at(US, 880, "MARINE 62", 160725000, 156125000, CAT_M_WFM));
    CHECK(at(US, 852, "MARINE 03A", 156150000, 156150000, CAT_M_WFM) && at(US, 872, "MARINE 23A", 157150000, 157150000, CAT_M_WFM));
    CHECK(at(R1, 876, "MARINE 1027", 157350000, 157350000, CAT_M_WFM) && at(R2, 877, "MARINE 1028", 157400000, 157400000, CAT_M_WFM));
    CHECK(at(CA, 876, "MARINE 27", 161950000, 157350000, CAT_M_WFM) && at(US, 877, "MARINE 28", 162000000, 157400000, CAT_M_WFM));
    /* counts per region: CB, marine, ham, MURS, FRS */
    static const unsigned want[TXP_REGION_COUNT][5] = {
        [TXP_REGION_NONE] = { 40, 66, 17, 5, 30 }, [TXP_REGION_ITU1] = { 40, 59, 9, 0, 0 },
        [TXP_REGION_ITU2] = { 40, 59, 9, 5, 30 }, [TXP_REGION_ITU3] = { 40, 59, 17, 0, 0 },
        [TXP_REGION_CANADA] = { 40, 66, 9, 0, 22 }, [TXP_REGION_US] = { 40, 65, 9, 5, 30 } };
    for (uint8_t r = 0; r < TXP_REGION_COUNT; r++)
        for (unsigned b = 0; b < CHANSETS_BLOCKS; b++)
            if (count(r, b) != want[r][b]) { printf("region %u block %u: %u\n", r, b, count(r, b)); CHECK(0); }
    /* the blocks: inside the 1000, apart; every entry's name fits, frequency in range */
    for (unsigned b = 0; b < CHANSETS_BLOCKS; b++) {
        CHECK(chansets_blocks[b].first + chansets_blocks[b].slots <= CHAN_COUNT);
        for (unsigned c = b + 1; c < CHANSETS_BLOCKS; c++)
            CHECK(chansets_blocks[b].first + chansets_blocks[b].slots <= chansets_blocks[c].first
                  || chansets_blocks[c].first + chansets_blocks[c].slots <= chansets_blocks[b].first);
    }
    for (uint8_t r = 0; r <= TXP_REGION_COUNT; r++)          /* COUNT: an unknown one, as none */
        for (unsigned s = 0; s < CHAN_COUNT; s++) {
            int in = 0;
            for (unsigned b = 0; b < CHANSETS_BLOCKS; b++)
                in |= s >= chansets_blocks[b].first && s < chansets_blocks[b].first + chansets_blocks[b].slots;
            memset(&e, 0x55, sizeof e);
            if (!chansets_entry_at(r, (uint16_t)s, &e)) continue;
            int ok = in && memchr(e.name, 0, sizeof e.name) && strlen(e.name) >= 2 && strlen(e.name) <= CHAN_NAME_LEN
                  && e.rx_hz >= 100000u && e.rx_hz <= 2000000000u && e.tx_hz >= 100000u && e.tx_hz <= 2000000000u
                  && e.mode <= CAT_M_DMR;
            for (const char *p = e.name; *p; p++) ok &= *p >= ' ' && *p <= '~';
            if (!ok) { printf("slot %u region %u bad\n", s, r); CHECK(0); }
        }
    CHECK(count(TXP_REGION_COUNT, 2) == count(NO, 2));
    /* loading: first start keeps a slot in use; the menu replaces and clears */
    chan_init(&be);
    store[800].rx_hz = 7100000; memcpy(store[800].name, "MINE", 4);
    store[799].rx_hz = 1000000; store[1].rx_hz = 2000000;
    static const uint8_t own[CHAN_EXT_SIZE] = { 1, 0, 5, 7, 1, 25 };   /* each saved at step 25 with a DCS code, but for 802 */
    for (unsigned i = 0; i < CHAN_COUNT; i++) if (i != 802) memcpy(xt[i], own, sizeof own);
    struct chansets_count c;
    CHECK(chansets_load(US, 0, &c) == 0);
    CHECK(c.kept == 1 && c.written == 40 + 65 + 9 + 5 + 30 - 1 && c.cleared == 0 && c.failed == 0);
    CHECK(store[800].rx_hz == 7100000 && store[801].rx_hz == 26975000 && strncmp(store[801].name, "CB 02", 12) == 0);
    CHECK(store[875].rx_hz == 161900000 && store[875].tx_hz == 157300000 && (store[875].flags & CHAN_FLAG_SPLIT));
    CHECK(store[801].rx_mode == CAT_M_AM && store[801].tx_mode == CAT_M_AM && !(store[801].flags & CHAN_FLAG_SPLIT));
    CHECK(store[799].rx_hz == 1000000 && store[1].rx_hz == 2000000 && store[948].rx_hz == 0);
    static const uint8_t none[CHAN_EXT_SIZE], vfo[CHAN_EXT_SIZE] = { 1 };   /* a set's channel sends as the VFO, never as the old channel */
    CHECK(memcmp(xt[801], vfo, sizeof vfo) == 0 && memcmp(xt[999], vfo, sizeof vfo) == 0);
    CHECK(memcmp(xt[802], none, sizeof none) == 0);           /* had none: none is written, it would cost space */
    CHECK(xt[800][5] == 25 && xt[799][5] == 25 && xt[1][5] == 25);   /* a kept channel's stays */
    stores = 0;
    CHECK(chansets_load(R1, 1, &c) == 0);                     /* region now ITU 1 */
    CHECK(c.kept == 0 && c.written == 40 + 59 + 9 && c.cleared == 7 + 8 + 5 + 30 && c.failed == 0);
    CHECK(stores == c.written + c.cleared);
    CHECK(store[800].rx_hz == 26965000 && store[800].rx_mode == CAT_M_NFM && store[909].rx_hz == 0);
    CHECK(memcmp(xt[800], vfo, sizeof vfo) == 0 && memcmp(xt[909], vfo, sizeof vfo) == 0 && xt[799][5] == 25);
    CHECK(store[940].rx_hz == 0 && store[948].rx_hz == 145500000 && store[970].rx_hz == 0);
    CHECK(store[799].rx_hz == 1000000 && store[1].rx_hz == 2000000);
    refuse_from = 990;                                        /* the store refuses: counted, -1 */
    CHECK(chansets_load(US, 1, &c) == -1 && c.failed == 10 && c.written == 40 + 65 + 9 + 5 + 20);
    /* channels an earlier build's set put on the radio: the first-start load writes nothing where a set has
     * no channel, so they stay as they are; only the menu's load, asked for, clears them */
    refuse_from = CHAN_COUNT;
    for (unsigned r = 0; r < 2; r++) {
        const uint8_t reg = r ? US : CA;
        const uint16_t slot = r ? 878 : 992;
        chan_record_t old;
        store[slot].rx_hz = r ? 160625000 : 462550000; store[slot].tx_hz = r ? 156025000 : 467550000;
        memcpy(&old, &store[slot], sizeof old);
        CHECK(chansets_load(reg, 0, &c) == 0 && c.cleared == 0 && memcmp(&old, &store[slot], sizeof old) == 0);
        CHECK(chansets_load(reg, 1, &c) == 0 && store[slot].rx_hz == 0);
    }
    t_regional_agrees();
    printf("chansets: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
