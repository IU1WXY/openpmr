/* SPDX-License-Identifier: GPL-3.0-or-later
 * The radio's FT8, FT4 and WSPR decoders over the slots weak_gen.c made, back to back as on the air, fed as the radio's glue
 * feeds them: 12 kHz, the level stage, the 256 KiB arena, one decode slice a main-loop pass (pmr171_ft8_glue.c, pmr171_wspr_glue.c).
 *   weak_ours MODE SLICE_MS FILE.wav ...     (the files in slot order, each a whole slot)
 * SLICE_MS: how long each slice takes, so audio goes on arriving meanwhile; 0: no time at all.
 * A line a decode: slot, Hz, dt, SNR, text. On stderr: slots decoded, late, slots lost, slices, the most slices a slot. */
#include "arena.h"
#include "fx.h"
#include "fx_ring.h"
#include "wspr.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BLK 240                       /* 20 ms */
static uint8_t mem[256 * 1024] __attribute__((aligned(8)));

int main(int c, char **v)
{
    if (c < 4) return 2;
    const int wspr = v[1][0] == 'w', ft4 = !strcmp(v[1], "ft4");
    const double slice = atof(v[2]);
    const long N = wspr ? 1440000 : ft4 ? 90000 : 180000;
    struct arena a;
    arena_init(&a, mem, sizeof mem);
    struct fx *e = NULL;
    static struct wspr_rx w;
    static struct wspr_hit hits[64];
    if (wspr) { if (wspr_rx_open(&w, &a) != WSPR_OK) return 1; }
    else {
        struct fx_cfg k;
        enum arena_rc rc;
        fx_cfg_default(&k, ft4 ? FX_FT4 : FX_FT8, 12000);
        const char *set = getenv("FX_SET");                   /* fewer steps: symbols osd passes score*10 iterations candidates */
        unsigned q[6];
        if (set && sscanf(set, "%u %u %u %u %u %u", q, q + 1, q + 2, q + 3, q + 4, q + 5) == 6) {
            k.symbols = (uint8_t)q[0]; k.osd = (uint8_t)q[1]; k.passes = (uint8_t)q[2];
            k.min_score = (uint8_t)q[3]; k.ldpc_iters = (uint8_t)q[4]; k.max_candidates = (uint16_t)q[5];
        }
        e = fx_open(&a, &k, &rc);
        if (!e) return 1;
    }
    struct fx_level lv = { 0 };
    int16_t *pcm = malloc((size_t)N * 2);
    if (!pcm) return 1;
    float b[BLK];
    double credit = 0.0;
    int busy = 0, wslot = 0, lost = 0;
    long slices = 0, now = 0, most = 0, done = 0;
    for (int f = 3; f <= c; f++) {            /* one slot of silence after the last, for its decode to end in */
        memset(pcm, 0, (size_t)N * 2);
        if (f < c) {
            FILE *h = fopen(v[f], "rb");
            if (!h || fseek(h, 44, SEEK_SET)) return 1;
            const size_t got = fread(pcm, 2, (size_t)N, h);
            fclose(h);
            if (got < (size_t)N * 9 / 10) return 1;
        }
        for (long i = 0; i < N; i += BLK) {
            const int64_t at = (int64_t)(f - 3) * N + i, ms = at / 12;
            for (int j = 0; j < BLK; j++) b[j] = pcm[i + j] / 32768.0f;
            fx_level_apply(&lv, b, BLK, 12000);
            if (wspr) {
                if (!busy && wspr_rx_feed(&w, b, BLK, ms) == WSPR_EV_FULL) { busy = 1; wslot = f - 3; }
                else if (busy && i == 0) lost++;          /* a new even minute with the last one still decoding */
            } else {
                fx_feed(e, b, BLK, ms);
                if (fx_poll(e, ms, NULL) & FX_EV_DECODE) busy = 1;
            }
            credit = busy ? credit + 20.0 : 0.0;
            while (busy && (wspr || (fx_poll(e, ms, NULL) & FX_EV_DECODE)) && (slice <= 0.0 || credit >= slice)) {
                credit -= slice;
                now++; slices++;
                const int r = wspr ? wspr_rx_step(&w, hits, 64) : fx_decode_step(e, 1);
                if (wspr ? r < 0 : r == FX_DECODE_MORE) continue;
                busy = 0; done++;
                if (now > most) most = now;
                now = 0;
                if (wspr) {
                    for (int q = 0; q < r; q++)
                        printf("%d\t%.1f\t%.2f\t%d\t%s %s %d\n", wslot, hits[q].hz, hits[q].dt, hits[q].snr, hits[q].call, hits[q].grid, hits[q].dbm);
                    continue;
                }
                int n;
                const struct fx_decode *l = fx_list(e, &n);
                for (int q = 0; q < n; q++) printf("%lld\t%u\t%.2f\t%d\t%s\n", (long long)l[q].slot, l[q].hz, l[q].dt_cs / 100.0, l[q].snr, l[q].text);
            }
        }
    }
    struct fx_stats st = { 0 };
    if (e) fx_stats(e, &st);
    fprintf(stderr, "decoded %ld late %u lost %u slices %ld most %ld arena %zu\n", done, st.late_slots, wspr ? (unsigned)lost : st.lost_slots, slices, most, a.used);
    if (e) fprintf(stderr, "cands %u synced %u bp %u osd %u out %u\n", st.cands, st.synced, st.bp, st.osd, st.subtracted);
    free(pcm);
    return 0;
}
