/* SPDX-License-Identifier: GPL-3.0-or-later
 * cw-live: a station on the dial is heard, and decoded, at the CW pitch (400-2000 Hz). Every filter path CW offers must pass it:
 * the 300 and 500 Hz paths sit at 500 to 950 Hz, so at a pitch of 1500 Hz nothing of the station reached the decoder. The path
 * list is audio_filter.c's own (the Makefile cuts it), and so are the lines of pmr171_afx.c that move the filter. */
#include "audiofx.h"
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef float float32_t;
#define NUM_AUDIO_CHANNELS 1
#define IQ_SAMPLE_RATE 48000
#define RX_DECIMATION_RATE_12KHZ 4
#define EDGE_FS ((float)IQ_SAMPLE_RATE / (float)RX_DECIMATION_RATE_12KHZ)
#define EDGE_BLOCK_MAX 32u
#define PMR171_PATH_CUSTOM 87
#define PMR171_EDGE_MIN_WIDTH 200
#define __DMB() ((void)0)
typedef struct { uint16_t numTaps; float *pState; const float *pCoeffs; } arm_fir_instance_f32;
typedef struct { uint8_t id; uint16_t offset; } FilterPathDescriptor;
static struct { uint16_t filter_path; uint32_t cw_sidetone_freq; } ts;
static uint16_t pmr171_rx_edge[4] = { 300, 2700, 500, 1000 };
static const uint16_t pmr171_edge_max[4] = { 1000, 5000, 1500, 2000 };
static const struct { int width, offset; } PATHS[] = {
#include "cwfilt_paths.c"
};
#define NPATHS (sizeof PATHS / sizeof PATHS[0])
static FilterPathDescriptor FilterPathInfo[88];
static struct { uint16_t width; } FilterInfo[88];

static void arm_fir_init_f32(arm_fir_instance_f32 *f, uint16_t n, float *h, float *st, uint32_t block)
{
    f->numTaps = n; f->pCoeffs = h; f->pState = st; memset(st, 0, (n + block - 1u) * sizeof *st);
}
static void arm_fir_f32(arm_fir_instance_f32 *f, const float *in, float *out, uint32_t n)
{
    float *x = f->pState; const unsigned t = f->numTaps;
    memcpy(x + t - 1u, in, n * sizeof *x);
    for (uint32_t i = 0; i < n; i++) { float s = 0; for (unsigned k = 0; k < t; k++) s += f->pCoeffs[k] * x[i + k]; out[i] = s; }
    memmove(x, x + n, (t - 1u) * sizeof *x);
}
#include "cwfilt_cut.c"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; if (fails < 12) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)

/* what is left of a tone, dB: through the FIR when it runs, else through the path's own filter, taken as flat inside and shut outside */
static double left_db(unsigned path, double hz)
{
    if (!Pmr171Afx_EdgesOn()) {
        const double from = PATHS[path].offset ? PATHS[path].offset - PATHS[path].width / 2.0 : 0;
        return hz >= from && hz <= from + PATHS[path].width ? 0 : -60;
    }
    double e = 0; unsigned n = 0;
    for (unsigned b = 0; b < 60; b++) {
        float x[32];
        for (unsigned i = 0; i < 32; i++) x[i] = (float)sin(6.283185307179586 * hz * (b * 32 + i) / 12000);
        Pmr171Afx_RxEdges(x, 0, 32);
        if (b >= 12) for (unsigned i = 0; i < 32; i++, n++) e += 2.0 * x[i] * x[i];
    }
    return 10 * log10(e / n + 1e-12);
}

int main(void)
{
    CHECK(NPATHS >= 25, "%u CW paths found", (unsigned)NPATHS);
    unsigned at750 = 0, moved = 0, p500 = 0;
    for (unsigned p = 0; p < NPATHS; p++) {
        FilterPathInfo[p] = (FilterPathDescriptor){ (uint8_t)p, (uint16_t)PATHS[p].offset }; FilterInfo[p].width = (uint16_t)PATHS[p].width;
        if (PATHS[p].width == 500 && PATHS[p].offset == 750) p500 = p;
        for (unsigned hz = 400; hz <= 2000; hz += 50) {
            ts.filter_path = (uint16_t)p; ts.cw_sidetone_freq = hz;
            Pmr171Afx_SetEdges(true);
            const double a = left_db(p, hz);
            CHECK(a > -1, "path %d Hz at %d, pitch %u: %.0f dB of the station left", PATHS[p].width, PATHS[p].offset, hz, a);
            const int mid = Pmr171Afx_PathOffset((uint16_t)PATHS[p].offset);
            if (Pmr171Afx_EdgesOn()) {
                moved++;
                const int half = PATHS[p].width / 2, want = (int)hz > half ? (int)hz : half;      /* no lower than from 0 Hz up */
                CHECK(mid >= want - 25 && mid <= want + 25, "the drawn middle %d for %d, pitch %u", mid, want, hz);
                const double off = left_db(p, want + half + 325);
                CHECK(off < -40, "path %d Hz moved to %u: %.0f dB left 325 Hz outside it", PATHS[p].width, hz, off);
                if (hz == 750) at750++;
            } else CHECK(mid == PATHS[p].offset, "the drawn middle moved to %d", mid);
        }
    }
    /* the default, 500 Hz at 750 with the pitch at 750, is the path's own filter as before; so is every path out of CW, at once */
    ts.filter_path = (uint16_t)p500; ts.cw_sidetone_freq = 750; Pmr171Afx_SetEdges(true);
    CHECK(PATHS[p500].width == 500 && !Pmr171Afx_EdgesOn(), "the default filter is left alone");
    ts.cw_sidetone_freq = 1500; Pmr171Afx_SetEdges(true); CHECK(Pmr171Afx_EdgesOn(), "moved at 1500");
    Pmr171Afx_SetEdges(false); CHECK(!Pmr171Afx_EdgesOn() && Pmr171Afx_PathOffset(750) == 750, "SSB on the same path: its own filter");
    /* "Custom" keeps the rows' edges, whatever the pitch */
    ts.filter_path = PMR171_PATH_CUSTOM; Pmr171Afx_SetEdges(true);
    CHECK(Pmr171Afx_EdgesOn() && bp.moved == 0 && left_db(0, 750) > -1 && left_db(0, 1500) < -40, "Custom: 500 to 1000 Hz as set");
    printf("cwfilt: %d checks, %d failed; %u paths, %u of %u path and pitch pairs moved, %u of them at 750 Hz\n", checks, fails,
           (unsigned)NPATHS, moved, (unsigned)NPATHS * 33u, at750);
    return fails != 0;
}
