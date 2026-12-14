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
    printf("test_filtsel: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
