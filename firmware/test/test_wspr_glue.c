/* SPDX-License-Identifier: GPL-3.0-or-later
 * test_wspr_glue: the time limit in the fork's pmr171_wspr_glue.c, UHSDR stubbed: a main loop so slow that the
 * decode runs over, or a send over the window's end, must still leave the next slot whole. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "uhsdr_board.h"
#include "wspr.h"
#include "pmr171_wspr_glue.h"
#define SLOW 60u            /* ms a pass: the slot of four below takes well over 6.5 s of them */
struct stub_dwt stub_dwt;
uint32_t SystemCoreClock = 400000000u;
static uint32_t now;
uint32_t HAL_GetTick(void) { return now; }
static uint8_t mem[256u * 1024u] __attribute__((aligned(32)));
static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)
/* 20 ms of a slot of four stations in noise, from sample n of the slot at t0; ph runs on */
static uint32_t rnd = 1;
static void audio(int64_t t0, uint32_t n, double ph[4])
{
    static const char *call[4] = { "K1ABC", "VE1XYZ", "G4ABC", "JA1AB" };
    static uint8_t sym[4][WSPR_SYMS];
    static bool made;
    float b[240];
    for (int i = 0; i < 4 && !made; i++) wspr_encode(call[i], "FN42", 30, sym[i]);
    made = true;
    for (uint32_t j = 0; j < 240u; j++) {
        const double t = (n + j) / 12000.0 - 1.0;
        double x = 0;
        for (int q = 0; q < 8; q++) { rnd = rnd * 1664525u + 1013904223u; x += (rnd >> 8) / 16777216.0 - 0.5; }
        x *= 0.02;
        const int k = (int)(t * 12000.0 / 8192.0);
        for (int i = 0; t >= 0 && k < WSPR_SYMS && i < 4; i++) { ph[i] += 6.283185307179586 * (1440.0 + 40.0 * i + (sym[i][k] - 1.5) * 12000.0 / 8192.0) / 12000.0; x += (i ? 0.0016 : 0.02) * cos(ph[i]); }
        b[j] = (float)x;
    }
    Pmr171Wspr_Feed(b, 240u, t0 + n / 12u);
}
/* a slot of it, then passes of ms each until the list is out or 60 s are gone; the first pass's tick returned */
static uint32_t slot(int64_t t0, uint32_t ms, uint32_t tx_ms)
{
    double ph[4] = { 0 };
    const uint32_t n0 = (int64_t)now > t0 ? (uint32_t)(((int64_t)now - t0 + 19) / 20 * 240) : 0;   /* the slot before ran over: late */
    for (uint32_t n = n0; n < 114u * 12000u; n += 240u) { now = (uint32_t)(t0 + (n + 240u) / 12u); audio(t0, n, ph); }
    const uint32_t was = pmr171_wspr_time.slots, from = now;
    while (pmr171_wspr_time.slots == was && now - from < 60000u) {
        const bool tx = tx_ms && now - from >= 200u && now - from < 200u + tx_ms;
        Pmr171Wspr_Run(tx);
        now += ms;
    }
    CHECK(pmr171_wspr_time.slots == was + 1u);
    return from;
}
int main(void)
{
    struct arena a;
    int n;
    uint32_t gen;
    arena_init(&a, mem, sizeof mem);
    CHECK(Pmr171Wspr_Open(&a, 12000u));
    (void)slot(120000, 1u, 0);                              /* a quick loop: every station */
    (void)Pmr171Wspr_Decodes(&n, &gen);
    printf("quick: %d lines in %u ms\n", n, (unsigned)pmr171_wspr_time.wall_ms);
    CHECK(n == 4 && pmr171_wspr_time.wall_ms < 6000u);
    (void)slot(360000, SLOW, 0);                            /* a slow one: cut half a second into the next slot */
    const struct wspr_hit *h = Pmr171Wspr_Decodes(&n, &gen);
    int k1 = 0;
    for (int i = 0; i < n; i++) k1 |= !strcmp(h[i].call, "K1ABC");
    printf("slow: %d lines in %u ms\n", n, (unsigned)pmr171_wspr_time.wall_ms);
    CHECK(pmr171_wspr_time.wall_ms >= 6000u && pmr171_wspr_time.wall_ms <= 6600u && k1);
    (void)slot(480000, 1u, 0);                              /* and the very next slot is whole */
    (void)Pmr171Wspr_Decodes(&n, &gen);
    CHECK(n == 4);
    (void)slot(720000, 1u, 9000u);                          /* sending from 0.2 s into the decode, for 9 s: it ends at once after */
    (void)Pmr171Wspr_Decodes(&n, &gen);
    printf("sent over: %d lines in %u ms\n", n, (unsigned)pmr171_wspr_time.wall_ms);
    CHECK(pmr171_wspr_time.wall_ms < 9300u);
    /* sending from 100 s into a slot to 0.8 s into the next, a pass every 20 ms: the window of the first fills late,
     * so its decode gets no time, and the next slot is read whole */
    double ph[4] = { 0 };
    const uint32_t s0 = pmr171_wspr_time.slots;
    for (uint32_t n = 0; n < 234u * 12000u; n += 240u) {
        const uint32_t ms = n / 12u;
        if (ms == 120000u) memset(ph, 0, sizeof ph);
        now = 960000u + ms + 20u;
        const bool tx = ms >= 100000u && ms < 120800u;
        if (!tx) audio(ms < 120000u ? 960000 : 1080000, ms < 120000u ? n : n - 120u * 12000u, ph);
        Pmr171Wspr_Run(tx);
    }
    CHECK(pmr171_wspr_time.slots == s0 + 1u);
    for (int i = 0; i < 60000 && pmr171_wspr_time.slots == s0 + 1u; i++, now++) Pmr171Wspr_Run(false);
    (void)Pmr171Wspr_Decodes(&n, &gen);
    printf("after a send over the window's end: %d lines\n", n);
    CHECK(pmr171_wspr_time.slots == s0 + 2u && n == 4);
    printf("test_wspr_glue: %d passed, %d failed\n", checks - fails, fails);
    return fails != 0;
}
