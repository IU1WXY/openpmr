/* filtsel: each filter mode with no remembered path starts on its own default, whatever mode came before */
#include <stdio.h>
#include "filtsel.h"

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

enum { CW = 0, SSB, AM, FM, SAM, NMODES };   /* as audio_filter.h's FILTER_MODE_* */
enum { W300 = 1, W500, W1K8, W3K2, W3K6, W5K, W6K };
#define M(x) (1u << (x))
/* a table shaped as UHSDR's: path 0 a 300 Hz path, FM paths low, 300 Hz SSB/CW paths before the wider ones */
static const filtsel_path_t T[] = {
    { W300, M(SSB) | M(CW), "500Hz" }, { W3K6, M(FM), "FM" }, { W5K, M(FM), "FM" }, { W6K, M(FM), "FM" },
    { W300, M(SSB) | M(CW), "500Hz" }, { W300, M(SSB) | M(CW), "550Hz" }, { W500, M(SSB) | M(CW), "750Hz" },
    { W1K8, M(SSB) | M(CW) | M(AM), "1k8" }, { W3K2, M(SSB) | M(AM), "LPF" }, { W3K2, M(SSB), "BPF" },
    { W6K, M(AM), "6k" }, { W3K6, M(AM), "3k6" },
};
#define N ((uint16_t)(sizeof T / sizeof T[0]))
static void get(uint16_t p, filtsel_path_t *o) { *o = T[p]; }
static const filtsel_dflt_t D[NMODES] = {
    [CW] = { W500, NULL }, [SSB] = { W3K2, "BPF" }, [AM] = { W6K, NULL }, [FM] = { W3K6, "FM" }, [SAM] = { W6K, NULL },
};
static const uint16_t WANT[NMODES] = { [CW] = 6, [SSB] = 9, [AM] = 10, [FM] = 1, [SAM] = 0 };   /* SAM: no path allows it */

/* bw-cycle: the BW key on the real table, mirrored from audio_filter.c's FilterPathInfo (PMR171_BOARD, 88
 * paths, Custom last); width ids in FilterInfo's order, narrow to wide */
enum { AUDIO_300HZ = 0, AUDIO_500HZ, AUDIO_1P4KHZ, AUDIO_1P6KHZ, AUDIO_1P8KHZ, AUDIO_2P1KHZ, AUDIO_2P3KHZ,
       AUDIO_2P5KHZ, AUDIO_2P7KHZ, AUDIO_2P9KHZ, AUDIO_3P2KHZ, AUDIO_3P4KHZ, AUDIO_3P6KHZ, AUDIO_3P8KHZ,
       AUDIO_4P0KHZ, AUDIO_4P2KHZ, AUDIO_4P4KHZ, AUDIO_4P6KHZ, AUDIO_4P8KHZ, AUDIO_5P0KHZ, AUDIO_5P5KHZ,
       AUDIO_6P0KHZ, AUDIO_6P5KHZ, AUDIO_7P0KHZ, AUDIO_7P5KHZ, AUDIO_8P0KHZ, AUDIO_8P5KHZ, AUDIO_9P0KHZ,
       AUDIO_9P5KHZ, AUDIO_10P0KHZ, AUDIO_OFF };
static const uint16_t HZ[] = { 300, 500, 1400, 1600, 1800, 2100, 2300, 2500, 2700, 2900, 3200, 3400, 3600, 3800,
                               4000, 4200, 4400, 4600, 4800, 5000, 5500, 6000, 6500, 7000, 7500, 8000, 8500, 9000,
                               9500, 10000 };
#define FILTER_MODE_CW CW
#define FILTER_MODE_SSB SSB
#define FILTER_MASK_NONE 0
#define FILTER_MASK_FM M(FM)
#define FILTER_MASK_SSB M(SSB)
#define FILTER_MASK_SSBCW (M(SSB) | M(CW))
#define FILTER_MASK_AMSAM (M(AM) | M(SAM))
#define FILTER_MASK_SAM M(SAM)
static const filtsel_path_t R[] = {
    { AUDIO_OFF, FILTER_MASK_NONE, "" },
    { AUDIO_3P6KHZ, FILTER_MASK_FM, "FM" },
    { AUDIO_5P0KHZ, FILTER_MASK_FM, "FM" },
    { AUDIO_6P0KHZ, FILTER_MASK_FM, "FM" },
    { AUDIO_300HZ, FILTER_MASK_SSBCW, "500Hz" },
    { AUDIO_300HZ, FILTER_MASK_SSBCW, "550Hz" },
    { AUDIO_300HZ, FILTER_MASK_SSBCW, "600Hz" },
    { AUDIO_300HZ, FILTER_MASK_SSBCW, "650Hz" },
    { AUDIO_300HZ, FILTER_MASK_SSBCW, "700Hz" },
    { AUDIO_300HZ, FILTER_MASK_SSBCW, "750Hz" },
    { AUDIO_300HZ, FILTER_MASK_SSBCW, "800Hz" },
    { AUDIO_300HZ, FILTER_MASK_SSBCW, "850Hz" },
    { AUDIO_300HZ, FILTER_MASK_SSBCW, "900Hz" },
    { AUDIO_300HZ, FILTER_MASK_SSBCW, "950Hz" },
    { AUDIO_500HZ, FILTER_MASK_SSBCW, "550Hz" },
    { AUDIO_500HZ, FILTER_MASK_SSBCW, "650Hz" },
    { AUDIO_500HZ, FILTER_MASK_SSBCW, "750Hz" },
    { AUDIO_500HZ, FILTER_MASK_SSBCW, "850Hz" },
    { AUDIO_500HZ, FILTER_MASK_SSBCW, "950Hz" },
    { AUDIO_1P4KHZ, FILTER_MASK_SSBCW, "LPF" },
    { AUDIO_1P4KHZ, FILTER_MASK_SSBCW, "BPF" },
    { AUDIO_1P6KHZ, FILTER_MASK_SSBCW, "LPF" },
    { AUDIO_1P6KHZ, FILTER_MASK_SSBCW, "BPF" },
    { AUDIO_1P8KHZ, FILTER_MASK_SSBCW, "1.1k" },
    { AUDIO_1P8KHZ, FILTER_MASK_SSBCW, "1.3k" },
    { AUDIO_1P8KHZ, FILTER_MASK_SSBCW, "1.4k" },
    { AUDIO_1P8KHZ, FILTER_MASK_SSBCW, "1.6k" },
    { AUDIO_1P8KHZ, FILTER_MASK_SSBCW, "1.7k" },
    { AUDIO_1P8KHZ, FILTER_MASK_SSBCW, "LPF" },
    { AUDIO_2P1KHZ, FILTER_MASK_SSBCW, "LPF" },
    { AUDIO_2P1KHZ, FILTER_MASK_SSBCW, "BPF" },
    { AUDIO_2P3KHZ, FILTER_MASK_SSBCW, "1.3k" },
    { AUDIO_2P3KHZ, FILTER_MASK_SSBCW, "1.4k" },
    { AUDIO_2P3KHZ, FILTER_MASK_SSBCW, "1.6k" },
    { AUDIO_2P3KHZ, FILTER_MASK_SSBCW, "1.7k" },
    { AUDIO_2P3KHZ, FILTER_MASK_SSBCW, "LPF" },
    { AUDIO_2P5KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_2P5KHZ, FILTER_MASK_SSB, "BPF" },
    { AUDIO_2P7KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_2P7KHZ, FILTER_MASK_SSB, "BPF" },
    { AUDIO_2P9KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_2P9KHZ, FILTER_MASK_SSB, "BPF" },
    { AUDIO_3P2KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_3P2KHZ, FILTER_MASK_SSB, "BPF" },
    { AUDIO_3P4KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_3P4KHZ, FILTER_MASK_SSB, "BPF" },
    { AUDIO_3P6KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_3P6KHZ, FILTER_MASK_SSB, "BPF" },
    { AUDIO_3P8KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_3P8KHZ, FILTER_MASK_SSB, "BPF" },
    { AUDIO_4P0KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_4P2KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_4P4KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_4P6KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_4P8KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_5P0KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_5P5KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_6P0KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_6P5KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_7P0KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_7P5KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_8P0KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_8P5KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_9P0KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_9P5KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_10P0KHZ, FILTER_MASK_SSB, "LPF" },
    { AUDIO_1P4KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_1P6KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_1P8KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_2P1KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_2P3KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_2P5KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_2P7KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_2P9KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_3P2KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_3P4KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_3P6KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_3P8KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_4P0KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_4P2KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_4P4KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_4P6KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_4P8KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_5P0KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_6P0KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_7P5KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_10P0KHZ, FILTER_MASK_AMSAM, "AM/SAM" },
    { AUDIO_4P8KHZ, (1 << FILTER_MODE_SSB) | (1 << FILTER_MODE_CW), "Custom" },
};
#define RN ((uint16_t)(sizeof R / sizeof R[0]))
#define CUSTOM 87   /* PMR171_PATH_CUSTOM */
static void rget(uint16_t p, filtsel_path_t *o) { *o = R[p]; }
static const filtsel_dflt_t RD[NMODES] = {   /* audio_filter.c's fs_dflt */
    [CW] = { AUDIO_500HZ, NULL }, [SSB] = { AUDIO_3P2KHZ, "BPF" }, [AM] = { AUDIO_6P0KHZ, NULL },
    [FM] = { AUDIO_3P6KHZ, "FM" }, [SAM] = { AUDIO_6P0KHZ, NULL },
};
/* UHSDR's PATH_USE_RULES as the BW key ran it: the next path after cur in the mode's path memory (slots 1-4:
 * FM's 1, 2, 3 from AudioFilter_SetDefaultMemories, the others empty) or Custom; none found, cur */
static uint16_t old_next(unsigned m, uint16_t cur)
{
    for (uint16_t i = (uint16_t)((cur + 1) % RN); i != cur; i = (uint16_t)((i + 1) % RN))
        if (filtsel_allows(rget, RN, m, i) && ((m == FM && i >= 1 && i <= 3) || i == CUSTOM))
            return i;
    return cur;
}
static uint16_t new_next(unsigned m, uint16_t cur) { return filtsel_bw_next(rget, RN, m, cur, RD[m], CUSTOM); }
#ifdef BW_OLD_RULE   /* the fix taken out: make CFLAGS=-DBW_OLD_RULE must fail */
#define BW_NEXT old_next
#else
#define BW_NEXT new_next
#endif
/* from the mode's default, BW until it comes round: each width once, narrow to wide, Custom after the
 * widest when the mode has it, one wrap; writes the widths in order (Custom 0) and returns the presses */
static int bw_round(unsigned m, uint16_t (*next)(unsigned, uint16_t), uint16_t *hz_out)
{
    _Bool has[32] = { 0 }, seen[32] = { 0 };
    int widths = 0, custom_seen = 0, wraps = 0, presses = 0;
    for (uint16_t p = 1; p < RN; p++)
        if (p != CUSTOM && filtsel_allows(rget, RN, m, p) && !has[R[p].id]) { has[R[p].id] = 1; widths++; }
    const _Bool has_custom = filtsel_allows(rget, RN, m, CUSTOM);
    const uint16_t start = filtsel_default(rget, RN, m, RD[m]);
    uint16_t p = start;
    int rank = R[p].id;
    do {
        const uint16_t q = next(m, p);
        if (!filtsel_allows(rget, RN, m, q))
            return -1;
        const int r = q == CUSTOM ? 99 : R[q].id;
        if (q == CUSTOM) custom_seen++; else if (seen[R[q].id]) return -2; else seen[R[q].id] = 1;   /* a width twice */
        if (r <= rank) wraps++;
        if (hz_out) hz_out[presses] = q == CUSTOM ? 0 : HZ[R[q].id];
        rank = r;
        p = q;
    } while (++presses < 64 && p != start);
    if (p != start || wraps != 1 || custom_seen != has_custom || presses != widths + has_custom)
        return -3;
    return presses;
}
static void bw_tests(void)
{
    CHECK(RN == 88 && R[CUSTOM].name && strcmp(R[CUSTOM].name, "Custom") == 0);
    /* LSB, USB and DIGI are FILTER_MODE_SSB (AudioFilter_GetFilterModeFromDemodMode) */
    const int want[NMODES] = { [CW] = 8, [SSB] = 31, [AM] = 21, [FM] = 3, [SAM] = 0 };
    for (unsigned m = CW; m <= FM; m++) {
        const int n = bw_round(m, BW_NEXT, NULL);
        if (n != want[m]) printf("mode %u: %d presses\n", m, n);
        CHECK(n == want[m]);
    }
    uint16_t hz[64];
    CHECK(bw_round(FM, BW_NEXT, hz) == 3 && hz[0] == 5000 && hz[1] == 6000 && hz[2] == 3600);
    CHECK(bw_round(CW, BW_NEXT, hz) == 8 && hz[0] == 1400 && hz[5] == 0 && hz[6] == 300 && hz[7] == 500);
    CHECK(bw_round(SSB, BW_NEXT, hz) == 31 && hz[0] == 3400 && hz[19] == 0 && hz[20] == 300 && hz[30] == 3200);
    CHECK(bw_round(AM, BW_NEXT, hz) == 21 && hz[0] == 7500 && hz[1] == 10000 && hz[2] == 1400 && hz[20] == 6000);
    /* SSB keeps the BPF where a width has one; CW takes each width's first path */
    CHECK(strcmp(R[BW_NEXT(SSB, 43)].name, "BPF") == 0 && R[BW_NEXT(SSB, 43)].id == AUDIO_3P4KHZ);
    CHECK(BW_NEXT(CW, 5) == 14 && BW_NEXT(CW, 14) == 19);   /* 300 Hz at a 550 Hz centre, then 500 Hz, 1.4k */
    /* a path the mode doesn't allow: the step after the mode's default */
    CHECK(BW_NEXT(SSB, 1) == BW_NEXT(SSB, 43) && BW_NEXT(FM, 43) == 2 && BW_NEXT(AM, 0) == 85);
    /* the cause: UHSDR's rule took SSB and CW to Custom and kept them there, and left AM where it was */
    CHECK(old_next(SSB, 43) == CUSTOM && old_next(SSB, CUSTOM) == CUSTOM && old_next(CW, 14) == CUSTOM);
    CHECK(old_next(AM, 84) == 84 && old_next(FM, 1) == 2 && old_next(FM, 3) == 1);
    /* part 2, the knob: one width narrower per detent, the same order backwards, wrapping at both ends */
    for (unsigned m = CW; m <= FM; m++) {
        uint16_t p = filtsel_default(rget, RN, m, RD[m]);
        int k = 0, back = 1;
        do {
            const uint16_t q = filtsel_bw_step(rget, RN, m, p, RD[m], CUSTOM, -1);
            back &= filtsel_bw_step(rget, RN, m, q, RD[m], CUSTOM, 1) == p;   /* down then up: where it was */
            p = q;
        } while (++k < 64 && p != filtsel_default(rget, RN, m, RD[m]));
        CHECK(k == want[m] && back);
    }
    CHECK(filtsel_bw_step(rget, RN, CW, 14, RD[CW], CUSTOM, -1) == 4);              /* 500 down: 300 */
    CHECK(filtsel_bw_step(rget, RN, CW, 4, RD[CW], CUSTOM, -1) == CUSTOM);          /* the narrowest down: Custom */
    CHECK(R[filtsel_bw_step(rget, RN, CW, CUSTOM, RD[CW], CUSTOM, -1)].id == AUDIO_2P3KHZ);   /* Custom down: the widest */
    CHECK(filtsel_bw_step(rget, RN, FM, 1, RD[FM], CUSTOM, -1) == 3 && filtsel_bw_step(rget, RN, FM, 3, RD[FM], CUSTOM, -1) == 2);
    CHECK(filtsel_bw_step(rget, RN, AM, 66, RD[AM], CUSTOM, -1) == 86);             /* AM: 1.4k down wraps to 10k */
    CHECK(R[filtsel_bw_step(rget, RN, SSB, 43, RD[SSB], CUSTOM, -1)].id == AUDIO_2P9KHZ
          && strcmp(R[filtsel_bw_step(rget, RN, SSB, 43, RD[SSB], CUSTOM, -1)].name, "BPF") == 0);
    /* the mini table: no custom path (0), a mode with one width stays */
    CHECK(filtsel_bw_next(get, N, FM, 1, D[FM], 0) == 2 && filtsel_bw_next(get, N, FM, 3, D[FM], 0) == 1);
    CHECK(filtsel_bw_next(get, N, SAM, 0, D[SAM], 0) == 0);
}

int main(void)
{
    for (unsigned m = 0; m < NMODES; m++)
        CHECK(filtsel_default(get, N, m, D[m]) == WANT[m]);
    /* each mode entered from each other mode, on each path that mode allows, no memory: its own default */
    for (unsigned from = 0; from < NMODES; from++)
        for (uint16_t p = 0; p < N; p++) {
            if (p && !filtsel_allows(get, N, from, p))
                continue;
            for (unsigned to = 0; to < NMODES; to++) {
                uint16_t mem[NMODES] = { 0 };
                mem[from] = p;   /* the mode before, on its path */
                CHECK(filtsel_start(get, N, to, mem[to], D[to]) == (to == from && p ? p : WANT[to]));
            }
        }
    /* CW at 300 Hz, then LSB with no memory: the BPF, not 300 Hz */
    CHECK(filtsel_start(get, N, SSB, 0, D[SSB]) == 9 && T[filtsel_start(get, N, SSB, 0, D[SSB])].id == W3K2);
    /* a remembered path the mode allows is kept, 300 Hz on SSB too */
    for (uint16_t p = 1; p < N; p++)
        for (unsigned m = 0; m < NMODES; m++)
            if (filtsel_allows(get, N, m, p))
                CHECK(filtsel_start(get, N, m, p, D[m]) == p);
    CHECK(filtsel_start(get, N, SSB, 4, D[SSB]) == 4);
    /* one the mode doesn't allow, or past the table, gets the default */
    CHECK(filtsel_start(get, N, SSB, 1, D[SSB]) == 9);   /* an FM path remembered for SSB */
    CHECK(filtsel_start(get, N, FM, 9, D[FM]) == 1);
    CHECK(filtsel_start(get, N, CW, N, D[CW]) == 6 && filtsel_start(get, N, AM, 0xFFFF, D[AM]) == 10);
    /* a default no path matches: the first the mode allows */
    CHECK(filtsel_default(get, N, AM, (filtsel_dflt_t){ W5K, NULL }) == 7);
    bw_tests();
    printf("test_filtsel: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
