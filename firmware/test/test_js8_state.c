/* SPDX-License-Identifier: GPL-3.0-or-later
 * JS8's decode from one slot into the next, seen from inside (js8_modem.c is included): what is left behind by the last
 * slot, a hurried decode's end, and what one slice may cost. Built with the overflow checks, and with a call at every
 * function's start, which counts the frames made again. */
#include "../js8/js8_modem.c"
#include <stdio.h>

static int fails, checks, encodes;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
void __cyg_profile_func_enter(void *fn, void *from) __attribute__((no_instrument_function));
void __cyg_profile_func_exit(void *fn, void *from) __attribute__((no_instrument_function));
void __cyg_profile_func_enter(void *fn, void *from) { (void)from; if (fn == (void *)js8_encode) encodes++; }
void __cyg_profile_func_exit(void *fn, void *from) { (void)fn; (void)from; }

static uint64_t rs = 0x9E3779B97F4A7C15ull;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (uint32_t)(rs >> 11); }
static float noise(void) { float v = 0.0f; for (int i = 0; i < 12; i++) v += (float)rnd() / 4294967296.0f; return v - 6.0f; }

static uint8_t mem[2][256 * 1024] __attribute__((aligned(8)));
static struct arena ar[2];
static float x[30000 * 12], t_buf[30000 * 12];
static struct js8 *open_at(int k, enum js8_sub s)
{
    struct js8_cfg c;
    enum arena_rc rc;
    js8_cfg_default(&c, s);
    c.ldpc_slice = 8;                    /* the radio's */
    arena_init(&ar[k], mem[k], sizeof mem[k]);
    struct js8 *e = js8_open(&ar[k], &c, &rc);
    if (!e) { printf("open %s: %d\n", js8_sub(s)->name, rc); exit(1); }
    return e;
}
static void fill(enum js8_sub s, float sigma) { for (uint32_t i = 0; i < js8_sub(s)->period_ms * 12u; i++) x[i] = sigma * noise(); }
static void add(enum js8_sub s, float db, float hz, char text[13])
{
    struct js8_tx t;
    for (int i = 0; i < 12; i++) text[i] = js8_a64[rnd() % 64];
    text[12] = 0;
    js8_tx_prepare(&t, s, text, 1, hz, 12000, js8_sub(s)->start_ms);
    const uint32_t n = js8_tx_fill(&t, t_buf, js8_sub(s)->period_ms * 12u);
    const float g = sqrtf(2.0f * powf(10.0f, db / 10.0f) * 2500.0f / 6000.0f);
    for (uint32_t i = 0; i < n; i++) x[i] += g * t_buf[i];
}
/* samples [i, n) of the slot in x */
static bool feed(struct js8 *e, int64_t slot, uint32_t i, uint32_t n)
{
    bool ev = false;
    for (; i < n; i += 120) {
        const int64_t t = slot * e->si->period_ms + i / 12;
        js8_feed(e, x + i, 120, t);
        ev |= (js8_poll(e, t, NULL) & JS8_EV_DECODE) != 0;
    }
    return ev;
}
static bool has(const struct js8 *e, const char *text) { for (int i = 0; i < e->nlist; i++) if (!strcmp(e->list[i].text, text)) return true; return false; }

/* the ring wraps, by as much as the late rule lets it, before the last slot's decode ends: the rows it lost are silence
 * in the next slot, not what the last one had there; every other row is that slot's own */
static void test_wrapped(enum js8_sub s)
{
    struct js8 *e = open_at(0, s), *own = open_at(1, s);
    const uint32_t N = js8_sub(s)->period_ms * 12u;
    fill(s, 1000.0f);
    feed(e, 10, 0, N);
    const uint32_t over = e->nsteps / 60u, upto = (e->npre + over) * e->step;
    fill(s, 1.0f);
    const bool ev = feed(e, 11, 0, 120) || e->state == ST_READY;
    feed(e, 11, 120, upto);
    feed(own, 11, 0, upto);
    CHECK(ev && e->aside && e->row > e->npre && e->row <= e->npre + over, "%s: the last slot waits, the ring wrapped: row %u of %u", js8_sub(s)->name, e->row, e->npre);
    const uint32_t z = e->row - e->npre;
    int n = 0;
    while (js8_decode_step(e, 4, 1) == JS8_DECODE_MORE && n < 1000) n++;
    CHECK(!e->aside && e->state == ST_FILL && e->row == own->row, "%s: it fills on from row %u", js8_sub(s)->name, e->row);
    uint32_t loud = 0, other = 0;
    for (uint32_t r = 0; r < z; r++) loud += e->scale[r] != 0.0f;
    for (uint32_t r = z; r < e->row; r++) other += e->scale[r] != own->scale[r] || memcmp(e->wf + (size_t)r * e->spb, own->wf + (size_t)r * e->spb, e->spb);
    CHECK(z && !loud && !other, "%s: of %u rows lost %u not silent, of %u others %u not the slot's own", js8_sub(s)->name, z, loud, e->row - z, other);
}

/* hurried after it has read a frame, when another search would be due: its next slice is its last */
static void test_hurried(enum js8_sub s)
{
    struct js8 *e = open_at(0, s);
    const uint32_t N = js8_sub(s)->period_ms * 12u;
    char a[13], b[13];
    fill(s, 1.0f);
    add(s, 0.0f, 900.0f, a);
    add(s, 0.0f, 1700.0f, b);
    feed(e, 10, 0, N);
    fill(s, 1.0f);
    feed(e, 11, 0, 120);
    int n = 0;
    while (e->nlist < 1 && n < 5000) { js8_decode_step(e, 4, 1); n++; }
    CHECK(e->nlist == 1 && e->dec_on, "%s: a frame read, the decode goes on", js8_sub(s)->name);
    feed(e, 11, 120, (e->npre + 1u) * e->step);
    CHECK(e->hurry, "%s: hurried", js8_sub(s)->name);
    const int r = js8_decode_step(e, 4, 1);
    CHECK(r == 1 && !e->dec_on && e->st.hurried_slots == 1 && e->pass == 0, "%s: a hurried decode ends at its next slice: %d, search %u", js8_sub(s)->name, r, e->pass);
}

/* slot after slot on one engine gives what a new one gives: nothing counted in the last slot is left. A weak frame under a
 * strong one's tones needs the strong one taken out, in each slot */
static void test_slots_alike(enum js8_sub s)
{
    struct js8 *e = open_at(0, s);
    const uint32_t N = js8_sub(s)->period_ms * 12u;
    const float tone = 12000.0f / (float)js8_sub(s)->nsps, weak = s == JS8_SLOW ? -14.0f : s == JS8_NORMAL ? -11.0f : s == JS8_FAST ? -9.0f : -6.0f;
    int both = 0, differ = 0;
    for (int k = 0; k < 4; k++) {
        char a[13], b[13];
        fill(s, 1.0f);
        add(s, 0.0f, 1000.0f, a);
        add(s, weak, 1000.0f + 3.0f * tone, b);
        struct js8 *own = open_at(1, s);
        feed(e, 10 + k, 0, N);
        feed(own, 10 + k, 0, N);
        /* the slot is whole: a sample of the next would start another */
        CHECK(js8_decode_step(e, 4, 1) == JS8_DECODE_MORE && !e->taken && !e->was && !e->pass && !e->nlist && !e->di, "%s, slot %d: a decode starts with %u steps taken out, search %u", js8_sub(s)->name, k, e->taken, e->pass);
        while (js8_decode_step(e, 4, 1) == JS8_DECODE_MORE) {}
        while (js8_decode_step(own, 4, 1) == JS8_DECODE_MORE) {}
        both += has(e, a) && has(e, b);
        differ += e->nlist != own->nlist || memcmp(e->list, own->list, (size_t)e->nlist * sizeof *e->list) != 0;
    }
    CHECK(both >= 3 && !differ, "%s: both frames in %d of 4 slots, %d lists not a new engine's", js8_sub(s)->name, both, differ);
}

/* a full band: a slice makes a few frames again at most (8 for echoes, 2 to take out), however many candidates in a row are echoes of frames read */
static void test_echoes(void)
{
    static const enum js8_sub s = JS8_NORMAL;
    int most = 0, heard = 0;
    for (int k = 0; k < 2; k++) {
        struct js8 *e = open_at(0, s);
        char t[28][13];
        fill(s, 1.0f);
        for (int i = 0; i < 28; i++) add(s, 3.0f + (float)(rnd() % 15), 350.0f + 84.0f * (float)i + (float)(rnd() % 40), t[i]);
        feed(e, 10, 0, js8_sub(s)->period_ms * 12u);
        int r;
        do { encodes = 0; r = js8_decode_step(e, 4, 1); if (encodes > most) most = encodes; } while (r == JS8_DECODE_MORE);
        for (int i = 0; i < 28; i++) heard += has(e, t[i]);
    }
    printf("js8 state, full band: %d of 56 frames, %d frames made again in a slice at most\n", heard, most);
    CHECK(most <= 10 && heard >= 50, "a slice of a full band: %d frames made again, %d of 56 heard", most, heard);
}

/* a candidate at the place of a frame already read is held against all of them, over as many slices as that takes, and the
 * next one starts at the first of them again; so does a new slot, though the last one's decode was cut short in the middle */
static void test_echo_starts(void)
{
    struct js8 *e = open_at(0, JS8_NORMAL);
    const int L = (int)e->si->chan;
    char t[28][13];
    fill(JS8_NORMAL, 1.0f);
    for (int i = 0; i < 28; i++) add(JS8_NORMAL, 8.0f, 350.0f + 47.0f * (float)i, t[i]);   /* each within reach of the next */
    feed(e, 10, 0, js8_sub(JS8_NORMAL)->period_ms * 12u);
    e->echo_i = 25;                      /* as a decode that never came to its end leaves it */
    int r = js8_decode_step(e, 4, 1);
    CHECK(r == JS8_DECODE_MORE && e->echo_i == 0, "a new slot starts at the first frame: %d", e->echo_i);
    while (e->nlist < 20 && (r = js8_decode_step(e, 4, 1)) == JS8_DECODE_MORE) {}
    CHECK(e->nlist == 20 && !e->taken, "%d read, the slot as it came", e->nlist);
    int places = 0, sliced = 0, missed = 0, stale = 0;
    for (int i = 0; i < e->di; i++) {
        const struct cand *d = &e->cands[i];
        if (d->score != INT16_MIN) continue;
        for (int far = 0; far < 2; far++) {       /* at its place, and where its middle Costas tones lie on the first ones */
            struct cand c = { 0 };
            c.t = (int16_t)((((int)d->t - (int)BB_REACH(L)) * 2 + L / 2) / L + (far ? 72 : 0));
            c.b = (int16_t)(((int)d->b - 8 + 2) / 4);
            e->echo_i = 0;
            int turns = 0, got;
            do { e->echo_n = turns ? 0 : ECHO_MAX; got = bb_echo(e, &c); turns++; } while (got == JS8_DECODE_MORE && turns < 20);   /* the first slice has none left */
            places++; sliced += turns > 1; missed += got != 1; stale += e->echo_i != 0;
        }
    }
    printf("js8 state, held against the frames read: %d places, %d of them over more than one slice\n", places, sliced);
    CHECK(places >= 40 && sliced >= 20 && !missed && !stale, "%d places, %d over more slices: %d not known, %d left the next candidate a late start", places, sliced, missed, stale);
}

/* digital silence inside a frame (a gap in the audio): its rows' scale is next to nothing, and the frame taken out of them
 * is far over 8 bits. The overflow checks stop the test */
static void test_gap(void)
{
    for (int s = JS8_NORMAL; s <= JS8_SLOW; s++) {
        struct js8 *e = open_at(0, (enum js8_sub)s);
        const uint32_t N = js8_sub((enum js8_sub)s)->period_ms * 12u;
        char a[13];
        fill((enum js8_sub)s, 1.0f);
        add((enum js8_sub)s, 10.0f, 1200.0f, a);
        for (uint32_t i = N * 2u / 5u; i < N * 9u / 20u; i++) x[i] = 0.0f;
        feed(e, 10, 0, N);
        while (js8_decode_step(e, 4, 1) == JS8_DECODE_MORE) {}
        CHECK(has(e, a) && e->nlist == 1, "%s: a frame with a gap: %d read", js8_sub((enum js8_sub)s)->name, e->nlist);
    }
}

int main(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    for (int s = JS8_NORMAL; s <= JS8_SLOW; s++) {
        test_wrapped((enum js8_sub)s);
        test_hurried((enum js8_sub)s);
        test_slots_alike((enum js8_sub)s);
    }
    test_echoes();
    test_echo_starts();
    test_gap();
    printf("test_js8_state: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
