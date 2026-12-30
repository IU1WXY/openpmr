/* SPDX-License-Identifier: GPL-3.0-or-later
 * The key click: firmware/keys/keyclick.c, and the radio's glue around it, cut out of the fork by the Makefile
 * (pmr171_keyclick_glue.c, and AudioManagement_KeyBeepPrepare and _KeyBeep), over a stand-in tone table. */
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "keyclick.h"

static int checks, fails;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* ---- the rule ---- */
static void presses(void)
{
    CHECK(kclk_press(KEYS_EV_SHORT, 1, 1) && kclk_press(KEYS_EV_LONG, 1, 1) && kclk_press(KEYS_EV_DOUBLE, 1, 1), "a press, a hold and a double click");
    CHECK(!kclk_press(KEYS_EV_NONE, 1, 1) && !kclk_press(KEYS_EV_REPEAT, 1, 1), "no event, and a held key's repeats, don't");
    CHECK(!kclk_press(KEYS_EV_SHORT, 0, 1) && !kclk_press(KEYS_EV_LONG, 0, 1), "an app's key doesn't");
    CHECK(!kclk_press(KEYS_EV_SHORT, 1, 0), "a key no screen has doesn't");
}

/* samples played in the next `blocks` blocks of 32 (1,500 a second), from cs on */
static unsigned play(kclk_t *k, uint32_t *t, int blocks, int sending, unsigned level)
{
    unsigned n = 0;
    for (int b = 0; b < blocks; b++, ++*t)
        if (kclk_block(k, *t / 15u, sending, level) != KCLK_OFF)
            for (int i = 0; i < 32; i++) { n += k->left != 0u; (void)kclk_env(k); }
    return n;
}

static void life(void)
{
    kclk_t k; uint32_t t = 0;
    memset(&k, 0, sizeof k);
    CHECK(play(&k, &t, 100, 0, 10) == 0, "nothing asked: nothing");
    kclk_ask(&k, t / 15u, 0, 10);
    CHECK(play(&k, &t, 29, 0, 10) == 928 && play(&k, &t, 100, 0, 10) == 32, "one click is 960 samples, 20 ms");
    kclk_ask(&k, t / 15u, 0, 10); unsigned n = play(&k, &t, 10, 0, 10); kclk_ask(&k, t / 15u, 0, 10); n += play(&k, &t, 100, 0, 10);
    CHECK(n == 960, "one asked for while one plays adds nothing: %u", n);
    kclk_ask(&k, t / 15u, 0, 0);
    CHECK(play(&k, &t, 100, 0, 0) == 0 && play(&k, &t, 100, 0, 10) == 0, "never at 0, nor once it is turned up after");
    kclk_ask(&k, t / 15u, 0, 0);
    CHECK(play(&k, &t, 100, 0, 10) == 0, "a key at 0, turned up at once: nothing");
    kclk_ask(&k, t / 15u, 0, 5);
    CHECK(play(&k, &t, 100, 0, 0) == 0, "turned to 0 before it began: nothing");
    kclk_ask(&k, t / 15u, 1, 10);
    CHECK(play(&k, &t, 100, 1, 10) == 0 && play(&k, &t, 100, 0, 10) == 0, "never while sending, nor after it");
    kclk_ask(&k, t / 15u, 0, 10);
    CHECK(play(&k, &t, 5, 1, 10) == 0 && play(&k, &t, 100, 0, 10) == 0, "asked just before a send: nothing in it, nothing after it");
    kclk_ask(&k, t / 15u, 0, 10); n = play(&k, &t, 10, 0, 10);
    t += 15u * 4u;                                              /* a send: no receive block for 40 ms */
    CHECK(n == 320 && play(&k, &t, 100, 0, 10) == 0, "a click cut by a send doesn't go on after it");
    kclk_ask(&k, t / 15u, 0, 10); n = play(&k, &t, 10, 0, 10);
    CHECK(n == 320 && play(&k, &t, 5, 1, 10) == 0 && play(&k, &t, 100, 0, 10) == 0, "nor one a send meets in the block itself");
    kclk_ask(&k, t / 15u, 0, 10); t += 15u * (KCLK_LATE_CS + 1u);
    CHECK(play(&k, &t, 100, 0, 10) == 0, "one that comes late is dropped");
    kclk_ask(&k, t / 15u, 0, 10);
    CHECK(play(&k, &t, 100, 0, 10) == 960, "and the next one plays");
    k.last = k.at = 0xFFFFFFFFu; k.asked++;                     /* the clock turns over */
    CHECK(kclk_block(&k, 0u, 0, 10) == KCLK_START, "over the clock's wrap");
    for (int i = 0; i < 300; i++) { t += 15; kclk_ask(&k, t / 15u, 0, 1); n = play(&k, &t, 60, 0, 1); if (n != 960) break; }
    CHECK(n == 960, "300 in a row, over the counter's wrap: %u", n);
}

static void shape(void)
{
    kclk_t k; float g[KCLK_LEN], top = 0, step = 0;
    memset(&k, 0, sizeof k);
    k.left = KCLK_LEN;
    for (unsigned i = 0; i < KCLK_LEN; i++) g[i] = kclk_env(&k);
    CHECK(k.left == 0 && kclk_env(&k) == 0.0f && k.left == 0, "it ends, and stays ended");
    for (unsigned i = 0; i < KCLK_LEN; i++) {
        if (g[i] > top) top = g[i];
        if (i && fabsf(g[i] - g[i - 1]) > step) step = fabsf(g[i] - g[i - 1]);
        if (g[i] != g[KCLK_LEN - 1 - i]) { CHECK(0, "the fall isn't the rise turned round at %u", i); break; }
    }
    CHECK(g[0] == 0.0f && g[KCLK_LEN - 1] == 0.0f && top == 1.0f && step < 0.02f, "from 0 to 1 and back in small steps: %g, %g, %g, %g", g[0], g[KCLK_LEN - 1], top, step);
    CHECK(g[KCLK_RAMP] == 1.0f && g[KCLK_RAMP - 1] < 1.0f, "the rise takes 2 ms");
}

/* ---- the glue ---- */
#define PMR171_BOARD 1
#define PMR171_CAT 1
#define FLAGS2_KEY_BEEP_ENABLE 0x04
#define TRX_MODE_RX 0
#define TRX_MODE_TX 1
#define AUDIO_BIT_SHIFT 16
#define BEEP_DURATION 2
#define IQ_INTERRUPT_FREQ 1500
#define BANK2_CODE
typedef float float32_t;
typedef int32_t audio_data_t;
typedef struct { audio_data_t l, r; } AudioSample_t;
typedef struct { uint32_t acc, step; } soft_dds_t;
static struct { uint16_t flags2; uint8_t beep_loudness, txrx_mode; uint32_t sysclock, samp_rate, beep_frequency, beep_timing; } ts;
static struct { soft_dds_t beep; float beep_loudness_factor; } ads;
static int16_t softdds_nextSample(soft_dds_t *d)
{
    const double s = 32767.0 * sin(2.0 * 3.14159265358979 * (double)(d->acc >> 22) / 1024.0);
    d->acc += d->step;
    return (int16_t)s;
}
static void softdds_setFreqDDS(soft_dds_t *d, float f, uint32_t rate, uint8_t smooth)
{
    if (!smooth) d->acc = 0;
    d->step = (uint32_t)((double)f * 4294967296.0 / rate);
}
void Pmr171KeyClick_Ask(void);
#include KC_BEEP
#include KC_GLUE

static AudioSample_t out[3200];
static uint32_t tick;
static void run(int32_t l, int32_t r, int blocks)      /* blocks of 32 over a steady l, r; at most 100 */
{
    for (int b = 0; b < blocks; b++) {
        ts.sysclock = ++tick / 15u;
        for (int i = 0; i < 32; i++) out[b * 32 + i] = (AudioSample_t){ l * 65536, r * 65536 };
        if (ts.txrx_mode == TRX_MODE_RX)                /* AudioDriver_I2SCallback: the receive processor runs in receive only */
            Pmr171KeyClick_Mix(&out[b * 32], 32);
    }
}
static void level_is(unsigned v) { ts.beep_loudness = (uint8_t)v; ts.flags2 = v ? FLAGS2_KEY_BEEP_ENABLE : 0; AudioManagement_KeyBeepPrepare(); }
static bool same(int32_t l, int32_t r, int n)
{
    for (int i = 0; i < n; i++) if (out[i].l != l * 65536 || out[i].r != r * 65536) return false;
    return true;
}

static void sound(void)
{
    ts.samp_rate = 48000; ts.beep_frequency = 1500;
    level_is(10); run(100, -7, 100);
    CHECK(same(100, -7, 3200), "no key: the block is left alone");
    float was = 0;
    for (unsigned v = 1; v <= 20; v++) {
        level_is(v); AudioManagement_KeyBeep(); run(0, 55, 100);
        int32_t peak = 0, step = 0, up = 0, first = -1, last = 0; bool r = true;
        for (int i = 0; i < 3200; i++) {
            const int32_t s = out[i].l / 65536, p = i ? out[i - 1].l / 65536 : 0;
            if (abs(s) > peak) peak = abs(s);
            if (abs(s - p) > step) step = abs(s - p);
            up += p <= 0 && s > 0;
            if (s) { if (first < 0) first = i; last = i; }
            r = r && out[i].r == 55 * 65536;
        }
        const float want = 32767.0f * (((float)(v - 1) / 2) * ((float)(v - 1) / 2) + 3) / 400;
        CHECK(fabsf((float)peak / want - 1) < 0.02f && (float)peak > was, "KEY-VOLUME %u: peak %d, should be %.0f", v, (int)peak, (double)want);
        CHECK(step <= (int32_t)(want * 0.197f) + 2, "KEY-VOLUME %u: no pop, the largest step %d of %d", v, (int)step, (int)peak);
        CHECK(r, "KEY-VOLUME %u: the handset's side is left alone", v);
        if (v == 10) CHECK(up == 30 && last - first > 940 && last < 960, "20 ms of 1500 Hz: %d cycles, samples %d to %d", (int)up, (int)first, (int)last);
        was = (float)peak;
    }
    level_is(20); AudioManagement_KeyBeep(); run(32767, 0, 100);
    bool ok = true; int32_t low = 32767;
    for (int i = 0; i < 960; i++) { const int32_t s = out[i].l / 65536; ok = ok && s <= 32767 && s > 0; if (s < low) low = s; }
    CHECK(ok && low < 27000, "over the loudest sound it holds at the top and never wraps: lowest %d", (int)low);
    level_is(20); AudioManagement_KeyBeep(); run(-32768, 0, 100);
    for (int i = 0; i < 960; i++) ok = ok && out[i].l < 0;
    CHECK(ok, "nor at the bottom");
    level_is(0); AudioManagement_KeyBeep(); run(9, 9, 100);
    CHECK(same(9, 9, 3200), "nothing at all at 0");
    ts.flags2 = 0; ts.beep_loudness = 10; AudioManagement_KeyBeep(); run(9, 9, 100);
    CHECK(same(9, 9, 3200), "nor with the flag off");
    level_is(20); ts.txrx_mode = TRX_MODE_TX; AudioManagement_KeyBeep(); run(9, 9, 100);
    bool quiet = same(9, 9, 3200); ts.txrx_mode = TRX_MODE_RX; run(9, 9, 100);
    CHECK(quiet && same(9, 9, 3200), "a key while sending: nothing then, nothing after");
    ts.txrx_mode = TRX_MODE_TX; run(9, 9, 100); AudioManagement_KeyBeep(); run(9, 9, 2); ts.txrx_mode = TRX_MODE_RX; run(9, 9, 100);
    CHECK(same(9, 9, 3200), "a key in a send's last moment: nothing once it is over");
    ts.flags2 = 0; Pmr171KeyClick_Ask(); run(9, 9, 100);
    CHECK(same(9, 9, 3200), "the sound itself looks at the flag too");
    level_is(20);
    AudioManagement_KeyBeep(); run(9, 9, 10); ts.txrx_mode = TRX_MODE_TX; run(9, 9, 100); quiet = same(9, 9, 3200);
    ts.txrx_mode = TRX_MODE_RX; run(9, 9, 100);
    CHECK(quiet && same(9, 9, 3200), "a send in the middle of a click: nothing in it, nothing after");
    level_is(20); AudioManagement_KeyBeep(); run(0, 0, 5); level_is(1); ts.beep_frequency = 700; AudioManagement_KeyBeepPrepare();
    run(0, 0, 20); int32_t peak = 0;
    for (int i = 0; i < 640; i++) if (abs(out[i].l / 65536) > peak) peak = abs(out[i].l / 65536);
    CHECK(peak > 7000, "a new level or pitch waits for the next click: %d", (int)peak);
}

/* ---- where it is called: after the last reader of the received sound, and from the row ---- */
static char *text(const char *path)
{
    FILE *f = fopen(path, "rb"); static char b[400000];
    if (!f) { printf("no %s\n", path); exit(2); }
    b[fread(b, 1, sizeof b - 1, f)] = 0; fclose(f);
    return b;
}
static void places(void)
{
    const char *t = text(AUDIO_DRIVER), *mix = strstr(t, "Pmr171KeyClick_Mix(dst");
    static const char *const readers[] = { "Pmr171Dec_AudioTap(", "Pmr171Ft8_AudioTap(", "Pmr171Keyer_RxAudio(", "Pmr171Oproto_RxAudioTap(", "UsbdAudio_PutSample(" };
    CHECK(mix && !strstr(mix + 1, "Pmr171KeyClick_Mix("), "mixed in one place");
    for (unsigned i = 0; mix && i < sizeof readers / sizeof *readers; i++) {
        const char *end = strstr(mix, "\n}\n"), *next = strstr(mix, readers[i]);
        CHECK(strstr(t, readers[i]) && strstr(t, readers[i]) < mix && end && (!next || next > end), "%s has the sound before the click is in it", readers[i]);
    }
    t = text(UIAPPS);
    const char *row = strstr(t, "case ST_R_BEEP:      /*"), *prep = row ? strstr(row, "AudioManagement_KeyBeepPrepare();") : NULL, *beep = row ? strstr(row, "AudioManagement_KeyBeep();") : NULL;
    const char *end = row ? strstr(row, "break;") : NULL;
    CHECK(prep && beep && end && prep < beep && beep < end, "the Key beep row makes the new level, then plays it");
}

int main(void)
{
    presses(); life(); shape(); sound(); places();
    printf("keyclick: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
