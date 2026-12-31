/* SPDX-License-Identifier: GPL-3.0-or-later
 * vu-chip-sound: a packet by the BK4819's own tones. The register words bktone gives, one bit at a time, are turned
 * into the sound a tone generator would make of them, and our own packet receiver reads it back. What isn't known of
 * the chip is tried both ways: the phase running on through a change of tone or starting again, with and without its
 * pre-emphasis; and each change late by a random part of what an audio block can hold the interrupt off.
 * With -DPMR171_VU_CHIP_TONES=1 -DPMR171_VU_TRY_AT_START=1: the key-up's and the unkey's registers in order.
 */
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../bk4819/bk4819.h"
#include "../bktone/bktone.h"
#include "../packet/afsk.h"
#include "../packet/ax25.h"
#include "txcarrier.h"
#include "vu_open.h"

static unsigned checks, bad;
#define CHECK(c, ...) do { checks++; if (!(c)) { bad++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

#define PRE 45u
#define TAIL 3u
static uint8_t frame[260], lv[1024];
static size_t flen = sizeof frame;
static unsigned got;
static void on_frame(void *ctx, const uint8_t *f, size_t n)
{
    (void)ctx;
    got += n == flen && memcmp(f, frame, n) == 0;
}

static uint32_t rs = 1u;
static double rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs / 4294967296.0; }

/* 1 when the packet reads back. late_us: each bit's call is late by 0 to this; restart: the phase starts at 0 at each change */
static int air(double late_us, int restart, double space_gain, double baud_ppm)
{
    enum { FS = 12000, OVER = 16 };       /* the sound made at 192 kHz, so an edge stands within 5 us of its time */
    static struct afsk_demod d;
    static struct afsk_fir fir;
    static struct hdlc_multi m;
    struct afsk_cfg c;
    bktone_t t;
    afsk_cfg_bell202(&c, (float)FS);
    const unsigned n = afsk_demod_packet(&d, &fir, &c);
    hdlc_multi_init(&m, n, FS / 100, on_frame, NULL);
    got = 0;
    const size_t nb = hdlc_tx_build(frame, flen, PRE, TAIL, lv, sizeof lv * 8u);
    if (nb == 0u || bktone_start(&t, lv, nb) != 0) return 0;
    const double bit = 1.0 / 1200.0 * (1.0 + baud_ppm * 1e-6);
    double hz = BK4819_TONE_MARK / 10.32444, ph = 0, next = 0, due = rnd() * late_us * 1e-6;
    int on = 1;
    unsigned k = 0;
    for (unsigned s = 0; s < (nb + 40u) * FS / 1200u; s++) {
        double y = 0;
        for (unsigned o = 0; o < OVER; o++) {
            const double now = ((double)s + (double)o / OVER) / FS;
            while (now >= due) {
                const int32_t w = bktone_bit(&t);
                if (w == BKTONE_END) on = 0;
                if (w >= 0) { hz = w / 10.32444; if (restart) ph = 0; }
                next = ++k * bit;
                due = next + rnd() * late_us * 1e-6;
            }
            ph += 2.0 * 3.14159265358979 * hz / (FS * OVER);
            if (on) y += 0.3 / OVER * (hz > 1700.0 ? space_gain : 1.0) * sin(ph);
        }
        const float x = (float)y;
        int bits[AFSK_SLICERS_MAX];
        (void)afsk_demod_feed_n(&d, x, bits);
        hdlc_multi_feed(&m, bits);
    }
    return got == 1u && t.st == BKTONE_DONE;
}

#if PMR171_VU_CHIP_TONES && PMR171_VU_TRY_AT_START
static unsigned regs(const txc_seq_t *s, uint32_t *out)   /* register << 16 | value, the BK4819's alone */
{
    unsigned n = 0;
    for (unsigned i = 0; i < s->n; i++)
        if (s->op[i].kind == TXC_OP_BK) out[n++] = (uint32_t)s->op[i].a << 16 | s->op[i].v;
    return n;
}

static void lists(uint32_t hz)
{
    static txc_in_t in;
    static txc_seq_t s;
    uint32_t r[TXC_MAX_OPS], mic[TXC_MAX_OPS];
    memset(&in, 0, sizeof in);
    in.dial_hz = hz; in.fm_hi_hz = 28000000u; in.mode = TXC_FM; in.vu_path = TXC_VU_CHIP;
    in.pa36_fm_hi = 0xFF90; in.bw43_fm_hi = 0x3028; in.tx_if_hz = 49950000u; in.xtal_hz = 26000000u;
    in.iq_path = TXC_IQ_PLAIN;
    CHECK(txc_tones_here(hz) == 1, "%u: shut", (unsigned)hz);
    CHECK(txc_key(&in, &s) == TXC_MAY, "%u: the microphone refused, %d", (unsigned)hz, (int)txc_refused(&in));
    const unsigned nm = regs(&s, mic);
    CHECK(nm > 4u && mic[0] == 0x700000u && mic[1] == 0x503B20u, "the microphone's: tones off first, %06x %06x", (unsigned)mic[0], (unsigned)mic[1]);
    in.chip_tones = 1u;
    CHECK(txc_key(&in, &s) == TXC_MAY, "%u: a packet refused", (unsigned)hz);
    const unsigned n = regs(&s, r);
    CHECK(n == nm + 2u && r[0] == 0x50BB20u && r[1] == 0x70A200u && r[2] == (0x710000u | 12389u) && r[n - 1u] == 0x503B20u
          && r[n - 2u] == 0x30C1FEu, "the packet's order: %06x %06x %06x .. %06x %06x", (unsigned)r[0], (unsigned)r[1], (unsigned)r[2],
          (unsigned)r[n - 2u], (unsigned)r[n - 1u]);
    CHECK(memcmp(r + 3, mic + 2, (nm - 2u) * sizeof r[0]) == 0, "between them the microphone's own list, word for word");
    CHECK(txc_unkey(&in, &s) == 0, "unkey");
    const unsigned u = regs(&s, r);
    CHECK(u >= 5u && r[0] == 0x50BB20u && r[1] == 0x700000u && r[2] == 0x371F0Fu, "the unkey shuts the sound, then the tone: %06x %06x", (unsigned)r[0], (unsigned)r[1]);
    in.fm_5k = 1u;
    CHECK(txc_key(&in, &s) != TXC_MAY && s.n == 0u, "wide FM by the chip's tones");
    in.fm_5k = 0u; in.dsp_sound = 1u;
    CHECK(txc_key(&in, &s) != TXC_MAY && s.n == 0u, "another sound with the tones");
    in.dsp_sound = 0u; in.vu_path = TXC_VU_NONE; in.dial_hz = 28500000u;
    CHECK(txc_key(&in, &s) == TXC_NK_VU_MIC && s.n == 0u, "tones on 10 m");
    in.dial_hz = hz; in.vu_path = TXC_VU_CHIP;
    vu_try_on = 0u;
    CHECK(txc_tones_here(hz) == 0 && txc_key(&in, &s) != TXC_MAY && s.n == 0u, "the user's switch off");
    vu_try_on = 1u;
}
#endif

/* vu-aprs: with setting 638 off: every answer and every write of the key-up's and the unkey's lists, over the bands, the modes, the widths,
 * the sounds and the paths, as one number.  The build with its switch at 0 must give the same (firmware/Makefile, run-bktone) */
static uint32_t th = 2166136261u;
static void mix(uint32_t v) { for (unsigned i = 0; i < 4u; i++) th = (th ^ (v >> (8u * i) & 0xFFu)) * 16777619u; }
static int trace(void)
{
    static const uint32_t at[] = { 1900000u, 7100000u, 14200000u, 27555000u, 28500000u, 29600000u, 40000000u, 50200000u, 100000000u, 144010000u, 144390000u, 146520000u,
        147990000u, 430010000u, 433000000u, 435000000u, 440000000u, 446000000u, 449990000u };
    static txc_in_t in;
    static txc_seq_t s;
    unsigned n = 0, may = 0;
    vu_try_on = 0u;
    for (unsigned a = 0; a < sizeof at / sizeof at[0]; a++)
        for (unsigned c = 0; c < 6u * 3u * 16u; c++) {
            memset(&in, 0, sizeof in);
            in.dial_hz = at[a], in.fm_hi_hz = 28000000u, in.mode = (uint8_t)(c % 6u), in.vu_path = (uint8_t)(c / 6u % 3u);
            in.fm_5k = c / 18u & 1u, in.dsp_sound = c / 36u & 1u, in.tune = c / 72u & 1u, in.tone_dhz = c / 144u & 1u ? 885u : 0u;
            in.pa36_fm_hi = 0xFF90, in.bw43_fm_hi = 0x3028, in.tx_if_hz = 49950000u, in.xtal_hz = 26000000u, in.iq_path = TXC_IQ_PLAIN;
            mix((uint32_t)txc_tones_here(at[a]));
            for (unsigned un = 0; un < 2u; un++) {
                memset(&s, 0, sizeof s);
                const uint32_t r = un ? (uint32_t)txc_unkey(&in, &s) : (uint32_t)txc_key(&in, &s);
                mix(r), mix(s.n), n++, may += !un && r == (uint32_t)TXC_MAY;
                for (unsigned i = 0; i < s.n; i++) mix(s.op[i].kind), mix(s.op[i].a), mix(s.op[i].v);
            }
        }
    printf("setting 638 off: %u lists, %u key-ups, %08x\n", n, may, (unsigned)th);
    return may < 100u;
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "trace")) return trace();
    for (unsigned i = 0; i < sizeof frame; i++) frame[i] = (uint8_t)(i * 73u + 5u);
    CHECK(fabs(BK4819_TONE_MARK / 10.32444 - 1200.0) < 0.1 && fabs(BK4819_TONE_SPACE / 10.32444 - 2200.0) < 0.1, "the words");
    CHECK(bktone_ticks(20000000u) == 16667u && bktone_ticks(1000u) == 0u && bktone_ticks(200000000u) == 0u, "the timer's reload");

    /* the bits one by one: a word at a change only, one end, then nothing; a stop at once */
    {
        static const uint8_t five[] = { 0x0D };     /* 1 0 1 1 0 */
        static const int32_t want[] = { BKTONE_NONE, BK4819_TONE_SPACE, BK4819_TONE_MARK, BKTONE_NONE, BK4819_TONE_SPACE, BKTONE_END, BKTONE_NONE, BKTONE_NONE };
        bktone_t t = { 0 };
        CHECK(bktone_start(&t, NULL, 5) != 0 && bktone_start(&t, five, 0) != 0 && bktone_bit(&t) == BKTONE_NONE, "nothing to send");
        CHECK(bktone_start(&t, five, 5) == 0, "start");
        for (unsigned i = 0; i < 8u; i++) {
            const int32_t w = bktone_bit(&t);
            CHECK(w == want[i], "bit %u: %d", i, (int)w);
        }
        CHECK(t.st == BKTONE_DONE, "done");
        (void)bktone_start(&t, five, 5);
        (void)bktone_bit(&t);
        bktone_stop(&t);
        CHECK(bktone_bit(&t) == BKTONE_NONE && t.st == BKTONE_IDLE, "stopped");
    }

    /* 40 packets each. The phase running on: every one must read, 300 us late too. Starting again at each change: said, not held to
     * anything, for our receiver loses most of them; which of the two the chip does is not known (docs/reports/vu-chip-sound.md) */
    for (int restart = 0; restart < 2; restart++)
        for (int pre = 0; pre < 2; pre++)
            for (flen = 60u; flen <= sizeof frame; flen += 200u) {
                printf("phase %s, pre-emphasis %s, %3u bytes, 0 to 300 us late:", restart ? "starts again" : "runs on     ", pre ? "on " : "off", (unsigned)flen);
                for (unsigned us = 0; us <= 300u; us += 100u) {
                    unsigned ok = 0;
                    for (unsigned i = 0; i < 40u; i++) {
                        rs = 1u + us * 100u + i;
                        for (size_t j = 0; j < flen; j++) frame[j] = (uint8_t)(rnd() * 256.0);
                        ok += (unsigned)air(us, restart, pre ? 2200.0 / 1200.0 : 1.0, i & 1u ? 300.0 : -300.0);
                    }
                    printf(" %u", ok);
                    CHECK(restart || ok == 40u, "%u of 40 at %u us", ok, us);
                }
                printf("\n");
            }

#if PMR171_VU_CHIP_TONES && PMR171_VU_TRY_AT_START
    lists(146520000u);
    lists(430000000u);
    lists(446000000u);
    CHECK(!txc_tones_here(143999999u) && !txc_tones_here(148000001u) && !txc_tones_here(429999999u) && !txc_tones_here(450000001u)
          && !txc_tones_here(28500000u), "outside the two bands");
#else
    CHECK(txc_tones_here(146520000u) == 0 && txc_tones_here(446000000u) == 0, "open with a switch off");
#endif
    printf("bktone: %u checks, %u failed\n", checks, bad);
    return bad != 0;
}
