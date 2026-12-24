/* SPDX-License-Identifier: GPL-3.0-or-later
 * The FT8 and FT4 decoder's limits (firmware/ft8/fx_dec.c and fx_engine.c, taken in whole so their state can be read):
 * nothing outside its blocks, a full list, the ordered statistics' limits, the give-up before the kept audio is written over, a TX's cut.
 * Each block of the arena is a block of its own here, with a margin that is checked; the sanitizers' build
 * (test_fxdec_san) sees any access outside them. */
#include "fx.h"
#include "fx_code.h"
#include "ft8/message.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ZONE 16384                                    /* the margin each side of a block */
#define MOST 40
static struct { uint8_t *p; size_t n, at; } blk[MOST];    /* at: where the arena has it */
static int nblk;
static void *test_take(struct arena *a, uint8_t owner, size_t bytes, size_t align);
static bool test_osd(struct fx_code *c, const float llr[FXC_N], int most, uint8_t cw[FXC_N], int *hard, float *dist);
#define arena_take  test_take
#define fx_code_osd test_osd
#include "fx_dec.c"
#include "fx_engine.c"
#undef arena_take
#undef fx_code_osd

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void drop_blocks(void) { while (nblk) free(blk[--nblk].p); }
static void *test_take(struct arena *a, uint8_t owner, size_t bytes, size_t align)
{
    uint8_t *const own = arena_take(a, owner, bytes, align);  /* the radio's own room still counts */
    if (!own) return NULL;
#ifdef __SANITIZE_ADDRESS__
    const size_t zone = 0;                                    /* the sanitizer has its own */
#else
    const size_t zone = ZONE;
#endif
    if (nblk == MOST) abort();
    uint8_t *const p = malloc(bytes + 2 * zone);
    if (!p) abort();
    memset(p, 0xA5, bytes + 2 * zone);
    blk[nblk].at = (size_t)(own - a->base);
    blk[nblk].p = p; blk[nblk++].n = bytes;
    return p + zone;
}
static int outside(void)                              /* bytes of the margins written over */
{
    int bad = 0;
#ifndef __SANITIZE_ADDRESS__
    for (int b = 0; b < nblk; b++)
        for (size_t i = 0; i < ZONE; i++) bad += (blk[b].p[i] != 0xA5) + (blk[b].p[ZONE + blk[b].n + i] != 0xA5);
#endif
    return bad;
}

/* the ordered statistics: the real ones, or the answer a test wants */
static struct { bool on; int hard; float dist; uint8_t cw[FXC_N]; } osd_says;
static bool test_osd(struct fx_code *c, const float llr[FXC_N], int most, uint8_t cw[FXC_N], int *hard, float *dist)
{
    if (!osd_says.on) return fx_code_osd(c, llr, most, cw, hard, dist);
    memcpy(cw, osd_says.cw, FXC_N);
    *hard = osd_says.hard; *dist = osd_says.dist;
    return true;
}

static uint64_t mem[256 * 1024 / 8];
static struct arena A;
static uint64_t rs = 88172645463325252ull;
static double uni(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return ((double)(rs >> 11) + 0.5) / 9007199254740992.0; }
static double gauss(void) { return sqrt(-2.0 * log(uni())) * cos(6.283185307179586 * uni()); }

/* a slot at 12 kHz: noise, and the texts at snr dB */
static float air[15 * 12000], one[15 * 12000];
static uint32_t lead = 500;            /* ms into the slot */
static void clear_air(void) { for (int i = 0; i < 15 * 12000; i++) air[i] = (float)(0.02 * gauss()); }
static void add_air(enum fx_mode m, const char *text, float hz, double snr)
{
    static struct fx_tx t;
    const uint32_t n = fx_period_ms(m) * 12u;
    CHECK(fx_tx_prepare(&t, m, text, hz, 12000, lead) == 0, "%s encodes", text);
    memset(one, 0, sizeof one);
    fx_tx_fill(&t, one, n);
    const float amp = (float)(0.02 * sqrt(2.0 * pow(10.0, snr / 10.0) * 2500.0 / 6000.0));
    for (uint32_t i = 0; i < n; i++) air[i] += amp * one[i];
}

static struct fx *open_mode(enum fx_mode m, uint16_t f_min, uint16_t f_max)
{
    struct fx_cfg k;
    enum arena_rc rc;
    fx_cfg_default(&k, m, 12000);
    k.parts = true;
    if (f_max) { k.f_min = f_min; k.f_max = f_max; }
    struct fx *const e = fx_open(&A, &k, &rc);
    CHECK(e != NULL, "open");
    if (!e) exit(1);
    return e;
}
static void shut(struct fx *e)
{
    CHECK(outside() == 0, "%d bytes outside the decoder's blocks", outside());
    CHECK(fx_close(e) == ARENA_OK, "the arena's guards");
    drop_blocks();
}

/* the slot's audio from a ms on, each decode run as far as it goes. The lines of the decodes that ended */
static int run_slot(struct fx *e, enum fx_mode m, int64_t slot, uint32_t from, uint32_t to)
{
    int got = -1;
    for (uint32_t t = from; t < to; t += 20) {
        const int64_t ms = slot * (int64_t)fx_period_ms(m) + t;
        fx_feed(e, air + t * 12u, 240, ms);
        while (fx_poll(e, ms, NULL) & FX_EV_DECODE) { const int r = fx_decode_step(e, 1); if (r >= 0) { got = r; break; } }
    }
    return got;
}

/* the mode turned on inside a slot, its station heard and taken out of the audio: what the station sent before that isn't
 * there, and the subtraction writes nothing for it */
static void test_open_late(void)
{
    static const int range[2][2] = { { 600, 1450 }, { 700, 1400 } };
    for (int m = 0; m < 2; m++)
        for (int at = range[m][0]; at <= range[m][1]; at += 50) {
            clear_air();
            add_air((enum fx_mode)m, "CQ K1ABC FN42", 1200.0f, 0.0);
            struct fx *const e = open_mode((enum fx_mode)m, 0, 0);
            const int early = run_slot(e, (enum fx_mode)m, 1000, (uint32_t)at / 20u * 20u, fx_period_ms((enum fx_mode)m));
            clear_air();
            const int late = run_slot(e, (enum fx_mode)m, 1001, 0, 3000);
            struct fx_stats st;
            fx_stats(e, &st);
            int n;
            const struct fx_decode *const l = fx_list(e, &n);
            CHECK((early > late ? early : late) == 1 && n == 1 && !strcmp(l[0].text, "CQ K1ABC FN42"), "%s on at %d ms: %d lines", m ? "FT4" : "FT8", at, n);
            CHECK(st.subtracted >= 1, "%s on at %d ms: subtracted", m ? "FT4" : "FT8", at);
            CHECK(outside() == 0, "%s on at %d ms: %d bytes outside", m ? "FT4" : "FT8", at, outside());
            shut(e);
        }
}

static struct fxd *decoder(bool ft4)
{
    const struct fxd_cfg c = { .ft4 = ft4, .f_min = 200, .f_max = 3000, .cands = 160, .min_score = 1.7f, .iters = 20, .osd = 1, .passes = 4 };
    CHECK(arena_claim(&A, ft4 ? ARENA_FT4 : ARENA_FT8) == ARENA_OK, "claim");
    struct fxd *const d = fxd_open(&A, ft4 ? ARENA_FT4 : ARENA_FT8, &c);
    CHECK(d != NULL, "the decoder opens");
    if (!d) exit(1);
    return d;
}
static void decoder_off(bool ft4)
{
    CHECK(outside() == 0, "%d bytes outside the decoder's blocks", outside());
    CHECK(arena_release(&A, ft4 ? ARENA_FT4 : ARENA_FT8) == ARENA_OK, "the arena's guards");
    drop_blocks();
}

/* a word from the ordered statistics is a decode only when few of its bits differ from what was heard, and little of
 * the weight; a wrong word meets the CRC one time in 16384, so without these limits noise gives lines */
static void test_osd_limits(void)
{
    static const struct { int hard; float dist; bool hit; } T[] = {
        { 36, 0.054f, true }, { 0, 0.0f, true }, { 37, 0.010f, false }, { 10, 0.056f, false }, { 60, 0.200f, false } };
    for (int ft4 = 0; ft4 < 2; ft4++) {
        struct fxd *const d = decoder(ft4);
        ftx_message_t msg;
        CHECK(ftx_message_encode(&msg, NULL, "CQ K1ABC FN42") == FTX_MESSAGE_RC_OK, "encodes");
        uint8_t tones[NNMAX];                           /* the word's bits, from its tones; FT4's payload stays scrambled */
        if (ft4) ft4_encode(msg.payload, tones); else ft8_encode(msg.payload, tones);
        const int bits = ft4 ? 2 : 3;
        const uint8_t *const gray = ft4 ? kFT4_Gray_map : kFT8_Gray_map;
        for (int i = 0; i < FXC_N; i++) {
            int v = 0;
            while (gray[v] != tones[data_symbol(d, i / bits)]) v++;
            osd_says.cw[i] = (uint8_t)(v >> (bits - 1 - i % bits) & 1);
        }
        for (unsigned i = 0; i < sizeof T / sizeof *T; i++) {
            fxd_start(d, 0);
            memset(d->w, 0, sizeof *d->w);
            d->cand[0] = (struct cand){ (int16_t)(d->b0 + 10), 0, 16, 5.0f };
            d->nc = 1; d->ci = 0; d->set = 0; d->m = MARG * SPS; d->state = S_OSD;
            osd_says.on = true; osd_says.hard = T[i].hard; osd_says.dist = T[i].dist;
            bool hit = false;
            for (int k = 0; k < 3 && d->state == S_OSD; k++) hit |= fxd_step(d) == FXD_HIT;
            CHECK(hit == T[i].hit, "%s: %d bits and %.3f of the weight wrong: %s", ft4 ? "FT4" : "FT8", T[i].hard, (double)T[i].dist, hit ? "listed" : "refused");
            if (hit) CHECK(!memcmp(d->hit.payload, msg.payload, 9), "its message");
            osd_says.on = false;
        }
        decoder_off(ft4);
    }
}

/* a decode that takes too long ends before the audio under it is written over */
static void test_give_up(void)
{
    for (int ft4 = 0; ft4 < 2; ft4++) {
        struct fxd *const d = decoder(ft4);
        const int in = ft4 ? 6000 : 13700, all = d->blocks * FXD_BLOCK;
        clear_air();
        for (int i = 0; i < in * 12; i++) fxd_put(d, air[i]);
        fxd_start(d, in * 3);
        for (int i = 0; i < 30; i++) CHECK(fxd_step(d) == FXD_MORE, "under way");
        while (d->at - d->s0 < all - 4 * FXD_BLOCK) fxd_put(d, 0.0f);
        CHECK(fxd_step(d) == FXD_MORE, "its audio is all there: it goes on");
        while (d->at - d->s0 < all - 2 * FXD_BLOCK) fxd_put(d, 0.0f);
        CHECK(fxd_step(d) == FXD_DONE, "%s: the first of its audio is about to go: given up", ft4 ? "FT4" : "FT8");
        CHECK(fxd_step(d) == FXD_DONE, "and stays so");
        decoder_off(ft4);
    }
}

/* TX comes while a slot is decoded: the next step gives the list as far as it got, and does no more */
static void test_hurry(void)
{
    for (int m = 0; m < 2; m++) {
        struct fx *const e = open_mode((enum fx_mode)m, 0, 0);
        const int64_t per = fx_period_ms((enum fx_mode)m), end = 1001 * per;
        clear_air();
        add_air((enum fx_mode)m, "CQ K1ABC FN42", 1200.0f, 0.0);
        for (uint32_t t = 0; t < per; t += 20) fx_feed(e, air + t * 12u, 240, 1000 * per + t);
        CHECK(fx_poll(e, end, NULL) & FX_EV_DECODE, "a slot waits");
        for (int i = 0; i < 3; i++) CHECK(fx_decode_step(e, 1) == FX_DECODE_MORE, "under way");
        fx_cut(e, end);
        CHECK(fx_poll(e, end + 10, NULL) & FX_EV_DECODE, "its list is asked for");
        CHECK(fx_decode_step(e, 1) >= 0, "%s: TX: the list at once", m ? "FT4" : "FT8");
        CHECK(!(fx_poll(e, end + 20, NULL) & FX_EV_DECODE) && fx_decode_step(e, 1) == -1, "nothing left of it");
        shut(e);
    }
}

/* any range the engine takes: FT4's search has room for 3000 Hz of it, and holds the range to that */
static void test_range(void)
{
    static const uint16_t R[][2] = { { 0, 3000 }, { 200, 5000 }, { 0, 5000 }, { 1000, 5000 }, { 200, 3000 } };
    for (int m = 0; m < 2; m++)
        for (unsigned i = 0; i < sizeof R / sizeof *R; i++) {
            if (m == FX_FT8 && R[i][1] > 3000) {       /* its map of the band has no room: refused, and the arena free again */
                struct fx_cfg k;
                enum arena_rc rc;
                fx_cfg_default(&k, FX_FT8, 12000);
                k.f_min = R[i][0]; k.f_max = R[i][1];
                CHECK(!fx_open(&A, &k, &rc) && rc == ARENA_TOO_SMALL && A.owner == ARENA_FREE, "FT8 to %u Hz: refused", R[i][1]);
                CHECK(outside() == 0, "nothing outside");
                drop_blocks();
                continue;
            }
            struct fx *const e = open_mode((enum fx_mode)m, R[i][0], R[i][1]);
            clear_air();
            add_air((enum fx_mode)m, "CQ K1ABC FN42", 1200.0f, 0.0);
            add_air((enum fx_mode)m, "CQ W9XYZ EN37", 2800.0f, 0.0);
            const int a = run_slot(e, (enum fx_mode)m, 1000, 0, fx_period_ms((enum fx_mode)m));
            clear_air();
            const int b = run_slot(e, (enum fx_mode)m, 1001, 0, 3000);
            int n;
            const struct fx_decode *const l = fx_list(e, &n);
            int right = 0;
            for (int k = 0; k < n; k++) right += (!strcmp(l[k].text, "CQ K1ABC FN42") && abs(l[k].hz - 1200) < 4) || (!strcmp(l[k].text, "CQ W9XYZ EN37") && abs(l[k].hz - 2800) < 4);
            CHECK((a > b ? a : b) == 2 && right == 2, "%s, %u to %u Hz: %d lines, %d right", m ? "FT4" : "FT8", R[i][0], R[i][1], n, right);
            shut(e);
        }
}

/* the first 96 KB of the arena have no data cache (the radio's DMA memory, pmr171_fdv700.c): what a candidate's steps
 * read over and over lies after them */
static void test_places(void)
{
    for (int m = 0; m < 2; m++) {
        struct fx *const e = open_mode((enum fx_mode)m, 0, 0);
        int seen = 0;
        for (int b = 0; b < nblk; b++) {
            if (blk[b].n != sizeof(struct fxd)) continue;
            seen++;
            CHECK(blk[b].at >= 96u * 1024u, "%s: the filter and tone tables at %zu", m ? "FT4" : "FT8", blk[b].at);
        }
        CHECK(seen == 1, "found");
        shut(e);
    }
}

/* a decode of text at snr put into the list; what came of the line: 1 listed, 0 not */
static int listed(const struct fx *e, const char *text) { int k = 0; for (int i = 0; i < e->nlist; i++) k += !strcmp(e->list[i].text, text); return k; }
static void hit(struct fx *e, const char *text, float snr)
{
    struct fxd_hit h = { .hz = 1000.0f, .t = 0.5f, .snr = snr };
    ftx_message_t m;
    CHECK(ftx_message_encode(&m, NULL, text) == FTX_MESSAGE_RC_OK, "%s encodes", text);
    memcpy(h.payload, m.payload, sizeof h.payload);
    e->gone = -1;
    CHECK(list_hit(e, &h) || listed(e, text), "%s: taken out of the audio", text);
}
static const char *caller(int i) { static char t[FX_TEXT_LEN]; snprintf(t, sizeof t, "CQ K%dA%c%c FN42", i / 260 % 10, 'A' + i / 26 % 26, 'A' + i % 26); return t; }
/* a full list: the weakest line goes for a stronger one, never one to us or the picked one */
static void test_full(void)
{
    struct fx *const e = open_mode(FX_FT8, 0, 0);
    fx_keep(e, "VE1ABC", caller(3));
    for (int i = 0; i < FX_MAX_DECODES; i++) hit(e, i == 7 ? "VE1ABC K1XYZ -20" : caller(i), i == 3 ? -23.0f : i == 7 ? -22.0f : i == 20 || i == 30 ? -15.0f : (float)(i % 20 - 10));
    CHECK(e->nlist == FX_MAX_DECODES && e->gone == -1, "full: %d", e->nlist);
    hit(e, caller(60), -16.0f);
    CHECK(e->nlist == FX_MAX_DECODES && e->gone == -1 && !listed(e, caller(60)), "a weaker one stays out");
    hit(e, caller(61), 5.0f);
    CHECK(e->nlist == FX_MAX_DECODES && e->gone == 30 && !listed(e, caller(30)) && !strcmp(e->list[49].text, caller(61)) && !strcmp(e->list[30].text, caller(31)), "the weakest went, the last of two: place %d", e->gone);
    hit(e, "VE1ABC K2XYZ -24", -24.0f);
    CHECK(e->gone == 20 && listed(e, "VE1ABC K2XYZ -24") && !listed(e, caller(20)), "one to us goes in, however weak: place %d", e->gone);
    hit(e, "VE1ABC K2XYZ -24", -24.0f);
    CHECK(e->gone == -1 && listed(e, "VE1ABC K2XYZ -24") == 1, "once");
    CHECK(listed(e, caller(3)) && listed(e, "VE1ABC K1XYZ -20"), "the picked one and the first to us are still there");
    for (int i = 0; i < 60; i++) hit(e, caller(100 + i), 20.0f + (float)i * 0.4f);
    CHECK(e->nlist == FX_MAX_DECODES && listed(e, caller(3)) && listed(e, "VE1ABC K1XYZ -20") && listed(e, "VE1ABC K2XYZ -24"), "and after 60 strong ones");
    for (int i = 0; i < 60; i++) { char t[FX_TEXT_LEN]; snprintf(t, sizeof t, "VE1ABC K3A%c%c -10", 'A' + i / 26, 'A' + i % 26); hit(e, t, -10.0f); }
    CHECK(e->nlist == FX_MAX_DECODES && listed(e, caller(3)) && listed(e, "VE1ABC K1XYZ -20"), "a list all to us: the ones there stay");
    fx_keep(e, NULL, NULL);
    hit(e, caller(200), 0.0f);
    CHECK(e->nlist == FX_MAX_DECODES && e->gone >= 0 && listed(e, caller(200)), "no callsign set: the weakest goes");
    int same = 0;
    for (int i = 0; i < e->nlist; i++) { ftx_message_t m; struct fx_decode d; m = e->seen[i]; same += !fill_fields(&m, &d) && !strcmp(d.text, e->list[i].text); }
    CHECK(same == FX_MAX_DECODES, "each line still beside its message: %d", same);
    shut(e);
}

/* a slot's first pass, all a reply can wait for: the lines in it, and the candidates it read */
static int first_pass_of(struct fx *e, enum fx_mode m, int64_t slot, uint32_t *cands)
{
    const uint32_t per = fx_period_ms(m);
    for (uint32_t t = 0; t < per; t += 20) {
        fx_feed(e, air + t * 12u, 240, slot * (int64_t)per + t);
        while (fx_poll(e, slot * (int64_t)per + t, NULL) & FX_EV_DECODE)
            if (fx_decode_step(e, 1) == FX_DECODE_PART) {
                struct fx_stats s;
                int n;
                fx_stats(e, &s);
                *cands = s.cands;
                (void)fx_list(e, &n);
                return n;
            }
    }
    return -1;
}
static int first_pass(struct fx *e, enum fx_mode m, uint32_t *cands) { return first_pass_of(e, m, 1000, cands); }
static void crowd(enum fx_mode m)
{
    clear_air();
    for (int i = 0; i < 24; i++) {
        char t[FX_TEXT_LEN];
        snprintf(t, sizeof t, "CQ K1A%c%c FN42", 'A' + i / 26, 'A' + i % 26);
        add_air(m, t, 300.0f + 95.0f * (float)i, (double)(i * 7 % 13));
    }
}
/* the few candidates with a poor look that the first pass reads are counted for each slot: two that overlap are both there
 * after crowded slots too, as in an engine just opened */
static void test_beside_later(void)
{
    uint32_t cands = 0;
    for (int m = 0; m < 2; m++) {
        struct fx *const e = open_mode((enum fx_mode)m, 0, 0);
        int both = 0;
        for (int i = 0; i < 24; i++) {
            if (i < 4) crowd((enum fx_mode)m);
            else {                                     /* pairs whose weaker one only those few find: without them 1 in 3 or fewer */
                clear_air();
                lead = 380;
                add_air((enum fx_mode)m, "VE1ABC K1ABC FN42", 600.0f + 90.0f * (float)i, -6.0);
                lead = 500;
                add_air((enum fx_mode)m, "CQ N0XYZ EN37", 600.0f + 90.0f * (float)i + (m ? 15.0f : -20.0f), m ? -3.0 : 4.0);
            }
            const int n = first_pass_of(e, (enum fx_mode)m, 1000 + i, &cands);
            both += i >= 4 && n == 2;
        }
        CHECK(both >= 15, "%s: after crowded slots, two that overlap both in the first pass: %d of 20", m ? "FT4" : "FT8", both);
        shut(e);
    }
}
/* two stations that overlap are both in the first pass, and it doesn't read all that a line taken out leaves behind */
static void test_beside(void)
{
    uint32_t cands = 0;
    for (int m = 0; m < 2; m++) {
        int both = 0, n;
        for (int i = 0; i < 8; i++) {
            struct fx *const e = open_mode((enum fx_mode)m, 0, 0);
            clear_air();
            lead = 380;
            add_air((enum fx_mode)m, "VE1ABC K1ABC FN42", 700.0f + 200.0f * (float)i, 0.0);
            lead = 500;
            add_air((enum fx_mode)m, "CQ N0XYZ EN37", 700.0f + 200.0f * (float)i + (i & 1 ? 30.0f : 20.0f), i & 1 ? 3.0 : 0.0);
            both += first_pass(e, (enum fx_mode)m, &cands) == 2;
            shut(e);
        }
        CHECK(both >= 7, "%s: two that overlap, both in the first pass: %d of 8", m ? "FT4" : "FT8", both);
        struct fx *const e = open_mode((enum fx_mode)m, 0, 0);
        clear_air();
        for (int i = 0; i < 24; i++) {
            char t[FX_TEXT_LEN];
            snprintf(t, sizeof t, "CQ K1A%c%c FN42", 'A' + i / 26, 'A' + i % 26);
            add_air((enum fx_mode)m, t, 300.0f + 95.0f * (float)i, (double)(i * 7 % 13));
        }
        n = first_pass(e, (enum fx_mode)m, &cands);
        CHECK(n == 24 && cands <= 60, "%s, 24 stations: %d in the first pass, %u candidates read", m ? "FT4" : "FT8", n, (unsigned)cands);
        shut(e);
    }
}

/* a radio short of time in a crowded band: what the first pass has found is given while a reply still goes out in time, half
 * of fx_run_late_ms into the next slot, and the rest of the list still comes */
static void test_in_time(void)
{
    for (int m = 0; m < 2; m++) {
        const uint32_t per = fx_period_ms((enum fx_mode)m);
        struct fx *const e = open_mode((enum fx_mode)m, 0, 0);
        clear_air();
        for (int i = 0; i < 24; i++) {
            char t[FX_TEXT_LEN];
            snprintf(t, sizeof t, "CQ K1A%c%c FN42", 'A' + i / 26, 'A' + i % 26);
            add_air((enum fx_mode)m, t, 300.0f + 95.0f * (float)i, (double)(i * 7 % 13));
        }
        int first = -1, when = -1, parts = 0, all = -1;
        for (uint32_t t = 0; t < 2 * per - 2000 && all < 0; t += 20) {
            static const float quiet[240];
            const int64_t ms = 1000 * (int64_t)per + t;
            fx_feed(e, t < per ? air + t * 12u : quiet, 240, ms);
            for (int k = 0; k < (parts ? 8 : 3) && all < 0 && (fx_poll(e, ms, NULL) & FX_EV_DECODE); k++) {
                const int r = fx_decode_step(e, 1);
                if (r == FX_DECODE_PART) { parts++; when = (int)t - (int)per; (void)fx_list(e, &first); }
                else if (r >= 0) all = r;
            }
        }
        CHECK(parts == 1 && when > 0 && when < (int)per / 20, "%s: told once, in time for a reply: %d times, %d ms into the next slot", m ? "FT4" : "FT8", parts, when);
        CHECK(first >= 8 && first < 24 && all == 24, "%s: part of the list (%d), and all of it later (%d)", m ? "FT4" : "FT8", first, all);
        shut(e);
    }
}

int main(void)
{
    CHECK(arena_init(&A, mem, sizeof mem) == ARENA_OK, "arena");
    test_open_late();
    test_osd_limits();
    test_give_up();
    test_hurry();
    test_range();
    test_places();
    test_full();
    test_beside();
    test_beside_later();
    test_in_time();
    printf("test_fxdec: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
