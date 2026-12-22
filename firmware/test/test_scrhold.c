/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host test of the probe's screen hold (scrhold/scrhold.c): set, the transfer in flight
 * finished before idle, drops while held, refresh, the probe's release, the 2 s release
 * and a request written as it expires. */
#include <stdio.h>
#include "scrhold.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

/* a fake panel bus: one transfer in flight until finish runs */
typedef struct { int inflight, finishes; scrhold_t *h; uint32_t idle_at_finish; } bus_t;

static void finish(void *c)
{
    bus_t *b = c;
    b->idle_at_finish = b->h->idle;
    b->inflight = 0;
    b->finishes++;
}

/* the screen drawn again whole as a hold ends */
static int redraws;
static void redraw(void *c)
{
    (void)c;
    redraws++;
}

/* the driver: starts a transfer unless held */
static int draw(scrhold_t *h, bus_t *b)
{
    if (scrhold_drop(h)) return 0;
    b->inflight = 1;
    return 1;
}

int main(void)
{
    scrhold_t h = { 0 };
    bus_t b = { 0 };
    b.h = &h;

    /* no request: nothing held, transfers start */
    CHECK(scrhold_tick(&h, 100, finish, redraw, &b) == 0);
    CHECK(draw(&h, &b) == 1 && b.inflight == 1);
    CHECK(h.idle == 0 && h.active == 0 && b.finishes == 0);

    /* the probe asks mid-pass: the transfer drawn this pass still starts (the hold
     * begins at the next tick, between passes) */
    h.hold = 7;
    CHECK(draw(&h, &b) == 1);
    CHECK(h.idle == 0);

    /* the tick: the transfer in flight finishes first, then idle echoes the request */
    CHECK(scrhold_tick(&h, 110, finish, redraw, &b) == 1);
    CHECK(b.finishes == 1 && b.inflight == 0);
    CHECK(b.idle_at_finish == 0);          /* idle set only after the finish */
    CHECK(h.idle == 7 && h.active == 1 && h.holds == 1);

    /* held: no new transfer starts, each counted */
    CHECK(draw(&h, &b) == 0 && draw(&h, &b) == 0);
    CHECK(b.inflight == 0 && h.dropped == 2);

    /* later ticks of the same hold don't finish again */
    CHECK(scrhold_tick(&h, 500, finish, redraw, &b) == 1);
    CHECK(b.finishes == 1 && h.holds == 1);

    /* the same value never extends it: 2 s after it was first seen, the firmware ends it */
    CHECK(scrhold_tick(&h, 2109, finish, redraw, &b) == 1);
    CHECK(scrhold_tick(&h, 2110, finish, redraw, &b) == 0);
    CHECK(h.hold == 0 && h.idle == 0 && h.active == 0 && h.expired == 1);
    CHECK(draw(&h, &b) == 1);              /* the screen draws again */
    CHECK(scrhold_tick(&h, 2200, finish, redraw, &b) == 0);

    /* a refresh (a new value) restarts the count */
    h.hold = 8;
    CHECK(scrhold_tick(&h, 3000, finish, redraw, &b) == 1);
    CHECK(b.finishes == 2 && h.idle == 8 && h.holds == 2);
    h.hold = 9;
    CHECK(scrhold_tick(&h, 4900, finish, redraw, &b) == 1 && h.idle == 9);
    CHECK(scrhold_tick(&h, 6000, finish, redraw, &b) == 1);    /* 3 s after 8, 1.1 s after 9 */
    CHECK(h.holds == 2 && b.finishes == 2);            /* one hold, refreshed */
    CHECK(scrhold_tick(&h, 6900, finish, redraw, &b) == 0 && h.expired == 2);

    /* the probe's release: 0 ends it at the next tick */
    h.hold = 10;
    CHECK(scrhold_tick(&h, 7000, finish, redraw, &b) == 1);
    h.hold = 0;
    CHECK(scrhold_tick(&h, 7001, finish, redraw, &b) == 0);
    CHECK(h.idle == 0 && h.active == 0 && h.expired == 2);
    CHECK(draw(&h, &b) == 1);

    /* the tick wraps: 2 s counted across the 32-bit wrap */
    h.hold = 11;
    CHECK(scrhold_tick(&h, 0xFFFFFF00u, finish, redraw, &b) == 1);
    CHECK(scrhold_tick(&h, 0x000005D0u, finish, redraw, &b) == 1);   /* 1744 ms on */
    h.hold = 0;
    CHECK(scrhold_tick(&h, 0x000005D1u, finish, redraw, &b) == 0);
    h.hold = 12;
    CHECK(scrhold_tick(&h, 0xFFFFFF00u, finish, redraw, &b) == 1);
    CHECK(scrhold_tick(&h, 0x000006CFu, finish, redraw, &b) == 1);   /* 1999 ms */
    CHECK(scrhold_tick(&h, 0x000006D0u, finish, redraw, &b) == 0);   /* 2000 ms */
    CHECK(h.expired == 3);

    /* a finish of NULL is allowed */
    h.hold = 13;
    CHECK(scrhold_tick(&h, 9000, 0, 0, 0) == 1 && h.idle == 13);
    h.hold = 0;
    CHECK(scrhold_tick(&h, 9001, 0, 0, 0) == 0);

    /* the release redraws the screen once, by the probe's 0 and by the 2 s; never when not held */
    {
        scrhold_t r = { 0 };
        redraws = 0;
        CHECK(scrhold_tick(&r, 100, 0, redraw, 0) == 0 && redraws == 0);
        r.hold = 21;
        CHECK(scrhold_tick(&r, 110, 0, redraw, 0) == 1 && redraws == 0);
        CHECK(scrhold_tick(&r, 120, 0, redraw, 0) == 1 && redraws == 0);
        r.hold = 0;
        CHECK(scrhold_tick(&r, 130, 0, redraw, 0) == 0 && redraws == 1);
        CHECK(scrhold_tick(&r, 140, 0, redraw, 0) == 0 && redraws == 1);
        r.hold = 22;
        CHECK(scrhold_tick(&r, 200, 0, redraw, 0) == 1 && redraws == 1);
        CHECK(scrhold_tick(&r, 2200, 0, redraw, 0) == 0 && redraws == 2 && r.expired == 1);
        CHECK(scrhold_tick(&r, 2300, 0, redraw, 0) == 0 && redraws == 2);
        r.hold = 23;                       /* a redraw of NULL is allowed */
        CHECK(scrhold_tick(&r, 2400, 0, 0, 0) == 1);
        r.hold = 0;
        CHECK(scrhold_tick(&r, 2500, 0, 0, 0) == 0 && redraws == 2);
    }

    if (fails) { printf("test_scrhold: %d failed\n", fails); return 1; }
    printf("test_scrhold: all passed\n");
    return 0;
}
