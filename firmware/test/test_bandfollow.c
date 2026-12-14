/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host self-tests for bandfollow (bandpath-fix): after each way into a frequency the band path is
 * applied for the LO's frequency, at start-up too; hop and transmit are left alone; a failed apply
 * is tried again; the key-up is refused when the band path is not the TX frequency's. */
#include <stdio.h>
#include <string.h>
#include "bandfollow.h"
#include "rfpath.h"

static int fails;
#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #x); fails++; } } while (0)

/* A model of the main-loop pass: the LO, the band path last applied, and an apply that may fail. */
typedef struct { int rx, hop; uint32_t lo, path; int tried; uint32_t last_try; int apply_ok; unsigned applies; } radio_t;

static void pass(radio_t *r, uint32_t now)
{
    if (bpf_follow_due(r->rx, r->hop, r->lo, r->path, r->tried, now, r->last_try))
    {
        r->applies++;
        r->tried = 1;
        r->last_try = now;
        if (r->apply_ok)
        {
            r->path = r->lo;
            r->tried = 0;
        }
    }
}

/* Every way in, as the state it can leave: the LO moved, the band path still where it was. */
static const struct { const char *way; uint32_t path_before, lo_after; } ways[] = {
    { "start-up (nothing applied yet, the loaded dial)", 0u,        3491000u },
    { "start-up, the 14 Dec reading (7.003 path, 3.503 dial)", 6991000u, 3491000u },
    { "knob",                       3491000u,  3492000u },
    { "keys and the band key",      3491000u,  6991000u },
    { "keypad entry",               6991000u, 14062000u },
    { "the band list",             14062000u, 21062000u },
    { "memory recall",             21062000u, 145488000u },
    { "scan",                     145488000u, 145500000u },
    { "VFO A/B and swap",           6991000u,  3491000u },
    { "split (RX side)",            3491000u,  6991000u },
    { "RIT",                        6991000u,  6992000u },
    { "the app STATE_SET",          6991000u,  3493000u },
    { "the app KEY",                3493000u,  6991000u },
    { "CAT 0x09 and VFO commands",  6991000u, 14062000u },
    { "a mode tile's tune (FT8)",  14062000u,  7062000u },
    { "hop's end",                 28000000u,  6991000u },
    { "satellite Doppler",        145800000u, 145803000u },
    { "the PLL retune at a gain change", 0u,   3491000u },
};

int main(void)
{
    for (unsigned i = 0; i < sizeof ways / sizeof ways[0]; i++)
    {
        radio_t r = { 1, 0, ways[i].lo_after, ways[i].path_before, 0, 0, 1, 0 };
        pass(&r, 1000u);
        if (r.path != r.lo || r.applies != 1u)
        {
            printf("FAIL way in: %s\n", ways[i].way);
            fails++;
        }
        pass(&r, 1001u);
        CHECK(r.applies == 1u); /* matched: no more writes */
    }

    /* the start-up order: the loaded dial's LO first, then the band path for it, before any key-up */
    radio_t s = { 1, 0, 0u, 0u, 0, 0, 1, 0 };
    pass(&s, 0u);
    CHECK(s.applies == 0u);           /* no LO set yet: nothing to follow */
    s.lo = 3491000u;                  /* the first frequency set, from the loaded dial */
    pass(&s, 5u);
    CHECK(s.path == 3491000u && !bpf_tx_mismatch(3491000u, s.path));

    /* hop holds the LO on its cells, and transmit's path is the key-up's: both left alone */
    CHECK(!bpf_follow_due(1, 1, 3491000u, 28000000u, 0, 0u, 0u));
    CHECK(!bpf_follow_due(0, 0, 3491000u, 6991000u, 0, 0u, 0u));

    /* a failed apply is tried again after BPF_RETRY_MS, not every pass */
    radio_t f = { 1, 0, 3491000u, 6991000u, 0, 0, 0, 0 };
    pass(&f, 100u);
    pass(&f, 100u + BPF_RETRY_MS - 1u);
    CHECK(f.applies == 1u);
    f.apply_ok = 1;
    pass(&f, 100u + BPF_RETRY_MS);
    CHECK(f.applies == 2u && f.path == 3491000u);
    CHECK(bpf_follow_due(1, 0, 3491000u, 6991000u, 1, 5u, 0xFFFFFF00u)); /* the clock wrapped: 261 ms since */

    /* the key-up: refused when the band path is not the TX frequency's, or none was applied */
    CHECK(bpf_tx_mismatch(3503000u, 6991000u));
    CHECK(bpf_tx_mismatch(3503000u, 0u));
    CHECK(!bpf_tx_mismatch(3503000u, 3503000u));

    /* part 2: the signal's frequency. RIT counts in receive only; the TX dial already holds XIT */
    CHECK(bpf_signal_hz(7074000u, 1, 0) == 7074000u);
    CHECK(bpf_signal_hz(7074000u, 1, -400) == 7073600u && bpf_signal_hz(7074000u, 1, 1000) == 7075000u);
    CHECK(bpf_signal_hz(7074000u, 0, 1000) == 7074000u);

    /* part 2: every filter edge of every model's table, found by scan, each side, RX and TX: the
     * choice by the signal is the dial's own; the LO (12 kHz below) would pick the other filter */
    unsigned edges = 0, lo_wrong = 0;
    for (uint8_t a = 1; a <= 3; a++)
        for (uint8_t b = 0; b <= 7; b++)
        {
            const rfp_variant_t v = { a, b, 0 };
            rfp_target_t p, q;
            uint32_t prev = 0;
            int prev_ok = rfp_target(100000u, &v, 0, &p) == RFP_OK;
            if (rfp_target(14000000u, &v, 0, &q) != RFP_OK)
                continue; /* not a variant the tables know */
            for (uint32_t hz = 101000u; hz <= 470000000u; hz += 1000u)
            {
                const int ok = rfp_target(hz, &v, 0, &q) == RFP_OK;
                const int differ = ok != prev_ok || (ok && (q.bpf_entry != p.bpf_entry || q.lpf != p.lpf));
                if (differ && ok && prev_ok)
                {
                    uint32_t lo = hz - 1000u, hi = hz; /* the edge: the first Hz of the new filter */
                    while (hi - lo > 1u)
                    {
                        const uint32_t mid = lo + (hi - lo) / 2u;
                        rfp_target_t m;
                        (void)rfp_target(mid, &v, 0, &m);
                        if (m.bpf_entry == p.bpf_entry && m.lpf == p.lpf) lo = mid; else hi = mid;
                    }
                    for (int rx = 0; rx <= 1; rx++)
                    {
                        rfp_target_t below, at, by_lo;
                        CHECK(rfp_target(bpf_signal_hz(hi - 1u, rx, 0), &v, 0, &below) == RFP_OK
                              && below.bpf_entry == p.bpf_entry && below.lpf == p.lpf);
                        CHECK(rfp_target(bpf_signal_hz(hi, rx, 0), &v, 0, &at) == RFP_OK
                              && at.bpf_entry == q.bpf_entry && at.lpf == q.lpf);
                        /* a dial 5 kHz above the edge: its LO is 7 kHz below it */
                        if (rfp_target(hi + 5000u - 12000u, &v, 0, &by_lo) == RFP_OK && hi - prev > 12000u
                            && (by_lo.bpf_entry != at.bpf_entry || by_lo.lpf != at.lpf))
                            lo_wrong++;
                    }
                    edges++;
                    prev = hi;
                }
                p = q;
                prev_ok = ok;
            }
        }
    CHECK(edges > 0u && lo_wrong > 0u);
    printf("test_bandfollow: %u filter edges checked each side, RX and TX\n", edges);

    printf("test_bandfollow: %s\n", fails ? "FAIL" : "ok");
    return fails != 0;
}
