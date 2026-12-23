/* Host tests for firmware/vox: VOX on USB audio, with a fake radio whose TX
 * check can refuse every key-up (TX lock, region lock, -DPMR171_RX_ONLY). */
#include <stdio.h>
#include "vox.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

struct radio { struct vox v; struct vox_in in; int refuse, keys, unkeys; };

static void reset(struct radio *r)
{
    vox_init(&r->v);
    r->in = (struct vox_in){ 1, 20, 1, 1, 0, 0, 0xFFFFFF00u };   /* the clock wraps early on */
    r->refuse = 0; r->keys = 0; r->unkeys = 0;
}

/* one 10 ms tick: 10 packets at level, then the main loop's TX check */
static void tick(struct radio *r, unsigned pk, uint8_t level)
{
    r->in.ms += 10;
    const enum vox_act a = vox_tick(&r->v, &r->in, pk, level);
    if (a == VOX_KEY) { r->keys++; r->in.pending = 1; }
    if (a == VOX_UNKEY) { r->unkeys++; r->in.tx_on = 0; r->in.pending = 0; }
    if (r->in.pending) { r->in.pending = 0; r->in.tx_on = !r->refuse; }
}

static void ticks(struct radio *r, int n, unsigned pk, uint8_t level)
{
    while (n--) tick(r, pk, level);
}

/* A stuck source after the lockout: gaps of 10 ms, 1 s and 10 s, as silence and
 * as a stopped stream, with loud audio between: never keys again. */
static void stuck(struct radio *r, int keys, const char *what)
{
    static const int gap[3] = { 1, 100, 1000 };
    for (int g = 0; g < 3; g++) {
        ticks(r, gap[g], 10, 0);
        ticks(r, 200, 10, 100);
        ticks(r, gap[g], 0, 0);
        ticks(r, 200, 10, 100);
    }
    CHECK(r->keys == keys && !r->in.tx_on && vox_locked(&r->v), "%s: locked through the gaps (%d keys)", what, r->keys);
}

/* The operator turns VOX off and on again: keys normally. */
static void off_on(struct radio *r, int keys, const char *what)
{
    r->in.enable = 0;
    tick(r, 10, 100);
    CHECK(!vox_locked(&r->v) && r->keys == keys - 1, "%s: VOX off clears the lock", what);
    r->in.enable = 1;
    ticks(r, 10, 10, 100);
    CHECK(r->keys == keys && r->in.tx_on && !vox_locked(&r->v), "%s: off and on again keys", what);
}

/* a start-up: the glue's vox_init and vox_start_lock, then ticks */
static void start(struct radio *r)
{
    reset(r);
    vox_start_lock(&r->v);
}

static void start_up(void)
{
    struct radio r;

    start(&r);                                   /* audio already playing: a crash with the PC still sending */
    ticks(&r, 6000, 10, 100);
    CHECK(r.keys == 0 && !r.in.tx_on && vox_locked(&r.v), "start: audio playing never keys (%d)", r.keys);
    ticks(&r, 10, 10, 0);                        /* a gap shorter than the wait, as silence and as no stream */
    ticks(&r, 200, 10, 100);
    ticks(&r, VOX_START_QUIET - 1, 0, 0);
    ticks(&r, 200, 10, 100);
    ticks(&r, VOX_START_QUIET - 1, 10, 0);
    ticks(&r, 200, 10, 100);
    CHECK(r.keys == 0 && vox_locked(&r.v), "start: short gaps don't open it, nor add up (%d)", r.keys);
    ticks(&r, VOX_START_QUIET + VOX_WINDOW, 10, 0);
    CHECK(!vox_locked(&r.v), "start: silence opens it");
    ticks(&r, 20, 10, 100);
    CHECK(r.keys == 1 && r.in.tx_on, "start: keys after the silence (%d)", r.keys);

    start(&r);                                   /* a normal start: no stream yet, then the operator talks */
    ticks(&r, VOX_START_QUIET - 1, 0, 0);
    CHECK(vox_locked(&r.v), "start: waits the whole time");
    ticks(&r, 1, 0, 0);
    CHECK(!vox_locked(&r.v) && r.keys == 0, "start: no stream is quiet");
    ticks(&r, 20, 10, 100);
    CHECK(r.keys == 1 && r.in.tx_on, "start: quiet first, then audio keys");
    r.in.tx_on = 0;                              /* a trip after it: the lock that only off clears */
    ticks(&r, 10, 10, 100);
    stuck(&r, 1, "start, then a trip");
    ticks(&r, 2 * VOX_START_QUIET, 10, 0);
    CHECK(vox_locked(&r.v), "start, then a trip: quiet doesn't open that lock");
    off_on(&r, 2, "start, then a trip");

    start(&r);                                   /* audio at the threshold is quiet, as it is for keying */
    ticks(&r, VOX_START_QUIET, 10, 20);
    CHECK(!vox_locked(&r.v) && r.keys == 0, "start: at the threshold is quiet");

    start(&r);                                   /* USB not up yet: the PC hasn't had its chance to play */
    r.in.usb_up = 0;
    ticks(&r, 10 * VOX_START_QUIET, 0, 0);
    r.in.usb_up = 1;
    ticks(&r, 200, 10, 100);
    CHECK(r.keys == 0 && vox_locked(&r.v), "start: the time before USB is up doesn't count (%d)", r.keys);

    start(&r);                                   /* USB drops part-way: the count starts again */
    ticks(&r, VOX_START_QUIET - 1, 0, 0);
    r.in.usb_up = 0;
    tick(&r, 0, 0);
    r.in.usb_up = 1;
    ticks(&r, VOX_START_QUIET - 1, 0, 0);
    ticks(&r, 200, 10, 100);
    CHECK(r.keys == 0 && vox_locked(&r.v), "start: a USB drop starts the count again (%d)", r.keys);

    start(&r);                                   /* another source at the start, then USB with audio playing */
    r.in.usb_source = 0;
    ticks(&r, 200, 10, 100);
    r.in.usb_source = 1;
    ticks(&r, 200, 10, 100);
    CHECK(r.keys == 0 && vox_locked(&r.v), "start: a source change doesn't open it (%d)", r.keys);

    start(&r);                                   /* VOX off at the start: turned on later keys as before */
    r.in.enable = 0;
    ticks(&r, 20, 10, 100);
    CHECK(r.keys == 0 && !vox_locked(&r.v), "start: VOX off has no lock");
    r.in.enable = 1;
    ticks(&r, 10, 10, 100);
    CHECK(r.keys == 1 && r.in.tx_on, "start: VOX turned on in the menu keys, as before");

    start(&r);                                   /* level 0 is VOX off too */
    r.in.threshold = 0;
    ticks(&r, 20, 10, 100);
    r.in.threshold = 20;
    ticks(&r, 10, 10, 100);
    CHECK(r.keys == 1 && r.in.tx_on, "start: VOX level raised from 0 keys, as before");

    start(&r);                                   /* the operator's off and on opens it, as after a trip */
    ticks(&r, 200, 10, 100);
    off_on(&r, 1, "start");

    start(&r);                                   /* another path's TX while waiting: left alone */
    r.in.tx_on = 1;
    ticks(&r, 200, 10, 100);
    r.in.tx_on = 0;
    ticks(&r, 200, 10, 100);
    CHECK(r.keys == 0 && r.unkeys == 0, "start: PTT meanwhile doesn't open it");

    reset(&r);                                   /* after a reset in TX: the lock a trip leaves */
    vox_off_lock(&r.v);
    ticks(&r, 2 * VOX_START_QUIET, 0, 0);
    ticks(&r, 2 * VOX_START_QUIET, 10, 0);
    stuck(&r, 0, "reset in TX");
    off_on(&r, 1, "reset in TX");
}

/* USB going away sets the start-up lock again (review-353 M1) */
static void usb_gone(void)
{
    struct radio r;

    reset(&r);                                   /* while VOX holds TX */
    ticks(&r, 10, 10, 100);
    r.in.usb_up = 0;
    tick(&r, 0, 0);
    CHECK(!r.in.tx_on && r.unkeys == 1 && vox_locked(&r.v) == VOX_LOCK_START, "USB gone in TX: released, locked");
    ticks(&r, 2 * VOX_START_QUIET, 0, 0);
    r.in.usb_up = 1;
    ticks(&r, 1000, 10, 100);
    CHECK(r.keys == 1, "USB back with audio: never keys (%d)", r.keys);
    ticks(&r, VOX_START_QUIET + VOX_WINDOW, 10, 0);
    ticks(&r, 10, 10, 100);
    CHECK(r.keys == 2 && r.in.tx_on, "USB back, quiet, then audio: keys");

    reset(&r);                                   /* in receive, for one tick, VOX open */
    r.in.usb_up = 0;
    tick(&r, 0, 0);
    r.in.usb_up = 1;
    ticks(&r, 1000, 10, 100);
    CHECK(r.keys == 0 && vox_locked(&r.v), "USB gone in receive: locked (%d)", r.keys);
    off_on(&r, 1, "USB gone");

    reset(&r);                                   /* a trip in the same tick: its own lock, not the one quiet opens */
    ticks(&r, 10, 10, 100);
    r.in.usb_up = 0; r.in.tx_on = 0;
    tick(&r, 0, 0);
    CHECK(vox_locked(&r.v) == VOX_LOCK_ENDED && r.unkeys == 0, "a trip and USB gone: the trip's lock");
    ticks(&r, 1000, 0, 0);
    r.in.usb_up = 1;
    stuck(&r, 1, "a trip and USB gone");
    off_on(&r, 2, "a trip and USB gone");

    reset(&r);                                   /* VOX off or at level 0: no lock */
    r.in.enable = 0; r.in.usb_up = 0;
    ticks(&r, 10, 0, 0);
    CHECK(!vox_locked(&r.v), "USB gone, VOX off: no lock");
    r.in.enable = 1; r.in.threshold = 0;
    ticks(&r, 10, 0, 0);
    CHECK(!vox_locked(&r.v), "USB gone, level 0: no lock");
}

/* another path's TX with the PC playing (CAT), then quiet: what played during it never keys */
static void after_other(void)
{
    struct radio r;
    for (int n = 1; n < 20; n++) {
        reset(&r);
        r.in.tx_on = 1; ticks(&r, n, 10, 100);
        r.in.tx_on = 0;
        tick(&r, 10, 100);                       /* the packets up to its end */
        ticks(&r, 100, 10, 0);
        CHECK(r.keys == 0 && !vox_locked(&r.v), "after %d ticks of CAT's TX: old audio never keys (%d)", n, r.keys);
        ticks(&r, 10, 10, 100);
        CHECK(r.keys == 1, "after it, new audio keys");
    }
}

/* review-353-2 H1: another path's TX-off with the PC still playing is a TX-off */
static void other_goes_on(void)
{
    struct radio r;
    for (int n = 1; n < 400; n += 57) {
        reset(&r);
        r.in.tx_on = 1; ticks(&r, n, 10, 100);
        r.in.tx_on = 0; ticks(&r, 6000, 10, 100);
        CHECK(r.keys == 0 && vox_locked(&r.v) == VOX_LOCK_QUIET, "TX-off after %d ticks, sound goes on: never keys (%d)", n, r.keys);
        for (int g = 0; g < 20; g++) {           /* gaps under the release time, as silence and as no stream */
            ticks(&r, VOX_HANG - VOX_WINDOW / 10 - 1, 10, 0);
            ticks(&r, 20, 10, 100);
            ticks(&r, VOX_HANG - 1, 0, 0);
            ticks(&r, 20, 10, 100);
        }
        CHECK(r.keys == 0 && vox_locked(&r.v), "short gaps don't open it, nor add up (%d)", r.keys);
        ticks(&r, VOX_HANG + VOX_WINDOW / 10, 10, 0);
        CHECK(!vox_locked(&r.v), "quiet once opens it");
        ticks(&r, 10, 10, 100);
        CHECK(r.keys == 1 && r.in.tx_on, "then the next sound keys (%d)", r.keys);
    }
    reset(&r);                                   /* the stream stops: quiet too */
    r.in.tx_on = 1; ticks(&r, 100, 10, 100);
    r.in.tx_on = 0; ticks(&r, 100, 10, 100);
    ticks(&r, VOX_STALL + VOX_HANG, 0, 0);
    CHECK(!vox_locked(&r.v), "the stream stopping opens it");
    reset(&r);                                   /* VOX off, then on */
    r.in.tx_on = 1; ticks(&r, 100, 10, 100);
    r.in.tx_on = 0; ticks(&r, 100, 10, 100);
    off_on(&r, 1, "after another path's TX");
    reset(&r);                                   /* USB gone meanwhile: the start's longer wait */
    r.in.tx_on = 1; ticks(&r, 100, 10, 100);
    r.in.tx_on = 0; ticks(&r, 100, 10, 100);
    r.in.usb_up = 0; tick(&r, 0, 0); r.in.usb_up = 1;
    CHECK(vox_locked(&r.v) == VOX_LOCK_START, "USB gone while it waits: the start's wait");
    reset(&r);                                   /* TX with VOX off: the operator's later "on" keys, as before */
    r.in.enable = 0; r.in.tx_on = 1; ticks(&r, 100, 10, 100);
    r.in.tx_on = 0; ticks(&r, 100, 10, 100);
    r.in.enable = 1; ticks(&r, 10, 10, 100);
    CHECK(r.keys == 1, "TX with VOX off sets no wait");

    /* VOX's own unkey takes some ticks: sound that starts again meanwhile keys, it isn't another path's TX */
    for (int late = 0; late < (int)VOX_TAIL; late++) {
        reset(&r);
        ticks(&r, 10, 10, 100);
        while (r.unkeys == 0) tick(&r, 10, 0);
        r.in.tx_on = 1; ticks(&r, late, 10, 100);
        r.in.tx_on = 0; ticks(&r, 10, 10, 100);
        CHECK(r.keys == 2, "own unkey %d ticks late: the next send keys (%d)", late, r.keys);
    }
    reset(&r);                                   /* a trip, VOX off and on, a short CAT over: not VOX's own unkey */
    ticks(&r, 10, 10, 100);
    r.in.tx_on = 0; tick(&r, 10, 100);
    r.in.enable = 0; tick(&r, 10, 0); r.in.enable = 1;
    r.in.tx_on = 1; ticks(&r, 5, 10, 100);
    r.in.tx_on = 0; ticks(&r, 300, 10, 100);
    CHECK(r.keys == 1 && vox_locked(&r.v) == VOX_LOCK_QUIET, "a short over after a trip: its TX-off holds too (%d)", r.keys);
    reset(&r);                                   /* but a CAT key-up that takes over from VOX is */
    ticks(&r, 10, 10, 100);
    while (r.unkeys == 0) tick(&r, 10, 0);
    r.in.tx_on = 1; ticks(&r, 300, 10, 100);
    r.in.tx_on = 0; ticks(&r, 300, 10, 100);
    CHECK(r.keys == 1 && vox_locked(&r.v), "CAT held TX past VOX's release: its TX-off holds (%d)", r.keys);
}

/* review-353-2 M3: the sound must last; a click never keys, whatever its level, alone in a stream or opening one */
static void click(void)
{
    struct radio r;
    for (unsigned pk = 1; pk <= VOX_WINDOW; pk++)
        for (int open = 0; open < 2; open++) {
            reset(&r); r.in.threshold = 1;
            if (open) ticks(&r, 100, 10, 0);
            tick(&r, pk, 100);
            ticks(&r, 200, open ? 10 : 0, 0);
            CHECK(r.keys == 0, "one loud tick of %u packets, stream %s: never keys", pk, open ? "open" : "new");
        }
    for (int n = 1; n < 12; n++) {
        reset(&r); ticks(&r, 100, 10, 0);
        ticks(&r, n, 10, 100); ticks(&r, 100, 10, 0);
        CHECK(r.keys == (n >= (int)VOX_ATTACK), "%d ms of sound: keyed %d", 10 * n, r.keys);
    }
    reset(&r); ticks(&r, 100, 10, 0);            /* as long for a sound just over the level, average and all */
    ticks(&r, VOX_ATTACK, 10, 21);
    CHECK(r.keys == 1, "a sound just over the level takes no longer");
    CHECK(VOX_ATTACK >= 5 && VOX_ATTACK <= 10, "50 to 100 ms");
    reset(&r); ticks(&r, 100, 10, 0);            /* a low tone: every other packet falls under the level */
    for (int i = 0; i < 20 && !r.keys; i++) { tick(&r, 10, 60); tick(&r, 10, 5); }
    CHECK(r.keys == 1, "a low tone, its packets' peaks up and down: keys");
}

/* review-353-2 M4: the TX timer off and sound that never stops */
static void run_out(void)
{
    struct radio r;
    reset(&r);
    ticks(&r, 10, 10, 100);
    const uint32_t t0 = r.in.ms;
    ticks(&r, 17900, 10, 100);
    CHECK(r.in.tx_on && r.unkeys == 0, "179 s: still on");
    while (r.unkeys == 0 && r.in.ms - t0 < 400000u) tick(&r, 10, 100);
    CHECK(r.in.ms - t0 <= VOX_RUN_MS && VOX_RUN_MS == 180000u && !r.in.tx_on, "ended by 180 s (%u ms)", (unsigned)(r.in.ms - t0));
    CHECK(vox_locked(&r.v) == VOX_LOCK_QUIET, "and locked until quiet");
    ticks(&r, 360000, 10, 100);
    CHECK(r.keys == 1 && !r.in.tx_on, "an hour more of it: never keys again (%d)", r.keys);
    ticks(&r, VOX_HANG + VOX_WINDOW / 10, 10, 0);
    ticks(&r, 10, 10, 100);
    CHECK(r.keys == 2 && r.in.tx_on, "quiet once, then sound: keys");
    ticks(&r, 17900, 10, 100);
    CHECK(r.in.tx_on && r.unkeys == 1, "the 3 min start again at each key-up");

    reset(&r);                                   /* sends with a gap between: never cut */
    for (int i = 0; i < 40; i++) { ticks(&r, 1300, 10, 100); ticks(&r, 200, 10, 0); }
    CHECK(r.keys == 40 && r.unkeys == 40, "40 sends of 13 s: each whole (%d, %d)", r.keys, r.unkeys);

    reset(&r);                                   /* ticks that come late, 25 ms apart: still 3 min by the clock */
    ticks(&r, 10, 10, 100);
    const uint32_t t1 = r.in.ms;
    while (r.unkeys == 0 && r.in.ms - t1 < 400000u) { r.in.ms += 15; tick(&r, 25, 100); }
    CHECK(r.in.ms - t1 <= VOX_RUN_MS + 25u, "late ticks: ended by the clock (%u ms)", (unsigned)(r.in.ms - t1));
}

/* review-353-2 L3: the level is what the peak must pass, at both ends of the setting */
static void levels(void)
{
    struct radio r;
    for (int th = 1; th <= 100; th++) {
        const int16_t at = (int16_t)(th * 32768 / 100 > 32767 ? 32767 : th * 32768 / 100);
        const int16_t up = (int16_t)(at > 32767 - 330 ? 32767 : at + 330);
        reset(&r); r.in.threshold = (uint8_t)th;
        ticks(&r, 50, 10, vox_peak_level(&at, 1));
        CHECK(r.keys == 0, "level %d: a peak at it doesn't key", th);
        ticks(&r, 50, 10, vox_peak_level(&up, 1));
        CHECK(r.keys == (th < 100), "level %d: a peak 1 %% over it %s", th, th < 100 ? "keys" : "doesn't exist");
    }
}

int main(void)
{
    struct radio r;
    const int16_t pcm[4] = { 100, -32768, 16384, 0 };
    CHECK(vox_peak_level(pcm, 4) == 100, "peak level %u", vox_peak_level(pcm, 4));
    CHECK(vox_peak_level(pcm + 2, 1) == 50, "half scale");

    reset(&r);                                   /* under the threshold: no key */
    ticks(&r, 20, 10, 20);
    CHECK(r.keys == 0 && !r.in.tx_on, "at the threshold: no key");
    ticks(&r, 20, 10, 40);                       /* over it: keys once */
    CHECK(r.keys == 1 && r.in.tx_on, "over the threshold: keyed");
    ticks(&r, 49, 10, 0);                        /* the hang */
    CHECK(r.in.tx_on && r.unkeys == 0, "held through the hang");
    ticks(&r, 10, 10, 0);
    CHECK(!r.in.tx_on && r.unkeys == 1, "released after the hang");
    CHECK(r.v.keyed == 0, "request cleared");

    reset(&r);                                   /* threshold the other way */
    r.in.threshold = 90;
    ticks(&r, 20, 10, 60);
    CHECK(r.keys == 0, "under a high threshold: no key");

    reset(&r);                                   /* another TX source */
    r.in.usb_source = 0;
    ticks(&r, 20, 10, 100);
    CHECK(r.keys == 0, "line or mic source: no key");

    reset(&r);                                   /* threshold 0 is off */
    r.in.threshold = 0;
    ticks(&r, 20, 10, 100);
    CHECK(r.keys == 0, "threshold 0: no key");

    reset(&r);                                   /* VOX off */
    r.in.enable = 0;
    ticks(&r, 20, 10, 100);
    CHECK(r.keys == 0, "VOX off: no key");

    reset(&r);                                   /* turned off while keyed */
    ticks(&r, 10, 10, 100);
    CHECK(r.in.tx_on, "keyed");
    r.in.enable = 0;
    tick(&r, 10, 100);
    CHECK(!r.in.tx_on && r.unkeys == 1, "VOX off while keyed: released at once");

    reset(&r);                                   /* source leaves USB while keyed */
    ticks(&r, 10, 10, 100);
    r.in.usb_source = 0;
    tick(&r, 10, 100);
    CHECK(!r.in.tx_on && r.unkeys == 1, "source changed: released");

    reset(&r);                                   /* USB drops while keyed */
    ticks(&r, 10, 10, 100);
    r.in.usb_up = 0;
    tick(&r, 0, 0);
    CHECK(!r.in.tx_on && r.unkeys == 1, "USB down: released");

    reset(&r);                                   /* the stream stops while keyed */
    ticks(&r, 10, 10, 100);
    ticks(&r, VOX_STALL + VOX_HANG + 1, 0, 0);
    CHECK(!r.in.tx_on && r.unkeys == 1, "stream stopped: released after the hang");

    reset(&r);                                   /* TX check refuses (RX-only, TX lock) */
    r.refuse = 1;
    ticks(&r, 200, 10, 100);
    CHECK(r.keys == 1 && !r.in.tx_on, "refused: asked once, not retried (%d)", r.keys);
    CHECK(r.v.keyed == 0, "refused: request cleared");
    r.refuse = 0;
    stuck(&r, 1, "refused");                     /* the level falling no longer unlocks it */
    off_on(&r, 2, "refused");

    reset(&r);                                   /* a trip or the TX timer ends TX */
    ticks(&r, 10, 10, 100);
    r.in.tx_on = 0;
    ticks(&r, 100, 10, 100);
    CHECK(r.keys == 1 && !r.in.tx_on && r.v.keyed == 0, "trip: cleared, no re-key while audio stays");
    stuck(&r, 1, "trip");
    off_on(&r, 2, "trip");

    reset(&r);                                   /* a stuck source keyed into the TX timer */
    ticks(&r, 10, 10, 100);
    ticks(&r, 3000, 10, 100);                    /* 30 s keyed, then the TOT ends TX */
    r.in.tx_on = 0;
    stuck(&r, 1, "TOT");
    off_on(&r, 2, "TOT");
    ticks(&r, 60, 10, 0);
    CHECK(!r.in.tx_on && r.unkeys == 1 && !vox_locked(&r.v), "TOT: own release after off and on does not lock");

    reset(&r);                                   /* PTT or CAT already transmitting */
    r.in.tx_on = 1;
    ticks(&r, 20, 10, 100);
    CHECK(r.keys == 0 && r.unkeys == 0, "another path's TX: left alone");

    start_up();
    usb_gone();
    after_other();
    other_goes_on();
    click();
    run_out();
    levels();

    printf("test_vox: %s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
