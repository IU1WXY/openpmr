/* SPDX-License-Identifier: GPL-3.0-or-later
 * sbflip (sideband-free): the mirror moves each tone to 3000 - f at its level; FT8 heard on LSB
 * (tones turned over below the dial) decodes to the same text through it and not without it;
 * the FT8 encoder on LSB puts its tones at 3000 - f, in reverse order. */
#include "sbflip.h"
#include "fx.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int fails, checks;
#define CHECK(x) do { checks++; if (!(x)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #x); fails++; } } while (0)

static uint64_t mem[256 * 1024 / 8];
static struct arena A;
static struct sbflip S;
static float buf[12000 * 15], sig[12000 * 15];

static double level(const float *x, uint32_t n, uint32_t rate, double hz)   /* a tone's amplitude */
{
    double re = 0, im = 0;
    for (uint32_t i = 0; i < n; i++) { const double p = 2.0 * 3.14159265358979323846 * hz * i / rate; re += x[i] * cos(p); im += x[i] * sin(p); }
    return 2.0 * sqrt(re * re + im * im) / n;
}

static void test_tones(void)
{
    static const uint32_t rates[2] = { 12000, 24000 };
    static const double f[5] = { 300, 1000, 1100, 1200, 2600 };
    CHECK(!sbflip_init(&S, 48000) && !sbflip_init(&S, 8000));
    for (int r = 0; r < 2; r++)
        for (int k = 0; k < 5; k++) {
            const uint32_t rate = rates[r], n = rate;   /* 1 s; the last half measured */
            CHECK(sbflip_init(&S, rate));
            for (uint32_t i = 0; i < n; i++) buf[i] = (float)sin(2.0 * 3.14159265358979323846 * f[k] * i / rate);
            sbflip_run(&S, buf, n / 3);   /* in pieces, as the feed comes */
            sbflip_run(&S, buf + n / 3, n - n / 3);
            const double want = sbflip_hz(true, (float)f[k]);
            CHECK(fabs(level(buf + n / 2, n / 2, rate, want) - 1.0) < 0.03);
            CHECK(level(buf + n / 2, n / 2, rate, f[k]) < 0.01);
            CHECK(level(buf + n / 2, n / 2, rate, 3000.0 + f[k]) < 0.01);
        }
    CHECK(sbflip_hz(false, 1200.0f) == 1200.0f && sbflip_hz(true, 1200.0f) == 1800.0f);
}

static uint64_t rs = 88172645463325252ull;
static double urand(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return ((rs >> 11) + 0.5) * (1.0 / 9007199254740992.0); }
static double gauss(void) { return sqrt(-2.0 * log(urand())) * cos(6.283185307179586 * urand()); }

/* FT8 of text at hz (USB at the dial D - 3000) as LSB at D hears it: the tones at 3000 - f, in reverse */
static uint32_t lsb_slot(const char *text, float hz)
{
    const uint32_t rate = 12000, len = 15u * rate;
    for (uint32_t i = 0; i < len; i++) buf[i] = (float)(0.01 * gauss());
    struct fx_tx t;
    CHECK(fx_tx_prepare(&t, FX_FT8, text, hz, rate, 500) == 0);
    t.f0 = (float)SBF_SPAN_HZ - t.f0;   /* the channel: LSB turns the spectrum over */
    t.spacing = -t.spacing;
    const uint32_t got = fx_tx_fill(&t, sig, len);
    for (uint32_t i = 0; i < got; i++) buf[i] += 0.05f * sig[i];
    return len;
}

static int decode(uint32_t len, int mirror, const char *text, int *hz)
{
    struct fx_cfg cfg;
    fx_cfg_default(&cfg, FX_FT8, 12000);
    enum arena_rc rc;
    struct fx *e = fx_open(&A, &cfg, &rc);
    CHECK(e != NULL);
    if (!e) return 0;
    if (mirror) { CHECK(sbflip_init(&S, 12000)); sbflip_run(&S, buf, len); }
    const int64_t slot = 1000, per = 15000;
    for (uint32_t i = 0; i < len; i += 240) fx_feed(e, buf + i, len - i < 240 ? len - i : 240, slot * per + (int64_t)i / 12);
    CHECK(fx_poll(e, slot * per + per - 1, NULL) & FX_EV_DECODE);
    int n = fx_decode(e), found = 0;
    const struct fx_decode *L = fx_list(e, &n);
    for (int i = 0; i < n; i++) if (!strcmp(L[i].text, text)) { found = 1; *hz = L[i].hz; }
    fx_close(e);
    return found;
}

static void test_ft8_lsb(void)
{
    const char *text = "CQ VE1ABC FN74";
    int hz = 0;
    uint32_t len = lsb_slot(text, 1200.0f);
    CHECK(!decode(len, 0, text, &hz));   /* turned over, FT8 doesn't decode */
    len = lsb_slot(text, 1200.0f);
    CHECK(decode(len, 1, text, &hz));
    CHECK(abs(hz - 1200) < 8);
}

/* the encoder on LSB: tone k of symbol s at 3000 - (hz + 6.25 tone), so the RF order is USB's */
static void test_encoder_lsb(void)
{
    struct fx_tx t;
    const float hz = 1000.0f;
    CHECK(fx_tx_prepare(&t, FX_FT8, "CQ VE1ABC FN74", hz, 12000, 0) == 0);
    fx_tx_sideband(&t, true);
    const uint32_t got = fx_tx_fill(&t, sig, 15u * 12000u);
    const uint32_t spb = 1920;   /* 0.16 s at 12 kHz */
    int bad = 0;
    for (int s = 1; s < 78; s++) {   /* the middle of each symbol, away from the shaping */
        const float *p = sig + (uint32_t)s * spb + spb / 4;
        const double want = 3000.0 - (hz + 6.25 * t.tones[s]);
        double best = 0; int bk = -1;
        for (int k = 0; k < 8; k++) { const double l = level(p, spb / 2, 12000, 3000.0 - (hz + 6.25 * k)); if (l > best) { best = l; bk = k; } }
        if (bk != t.tones[s] || level(p, spb / 2, 12000, want) < 0.8) bad++;
    }
    CHECK(got == t.total && bad == 0);
}

int main(void)
{
    CHECK(arena_init(&A, mem, sizeof mem) == ARENA_OK);
    test_tones();
    test_ft8_lsb();
    test_encoder_lsb();
    printf("test_sbflip: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
