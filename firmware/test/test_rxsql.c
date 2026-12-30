/* SPDX-License-Identifier: GPL-3.0-or-later
 * rxsql: noise, a voice, keying and carriers made here, at levels far apart, through the squelch. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "rxsql.h"

static int checks, fails;
#define CHECK(x, ...) do { checks++; if (!(x)) { fails++; printf("FAIL %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)

static uint32_t seed = 1;
static double uni(void) { seed = seed * 1664525u + 1013904223u; return ((double)(seed >> 8) + 0.5) / 16777216.0; }
static double gauss(void) { return sqrt(-2.0 * log(uni())) * cos(6.283185307179586 * uni()); }

enum { FS = 12000, N = 8 };
enum what { NOISE, CARRIER, VOICE, KEYED, FADING, SPIKES, HELD, STATION };
static rxsql_t s;
static double t;             /* seconds */
static double bw = 2700;     /* the filter: a two-pole low pass on noise moved to the middle of the passband */
static double z[4];
static double spikes;        /* 120 spikes a second this many times the noise, as something on the mains makes them: 0 none */
static double hiss(void)
{
    static int k;
    return gauss() + (spikes > 0 && ++k % (2 * FS / 120) < 2 ? (uni() < 0.5 ? -spikes : spikes) : 0);   /* called twice a sample: both halves get it */
}
static double band_noise(void)   /* power 1 without spikes */
{
    const double a = 1.0 - exp(-3.14159265 * bw * 0.64 / FS);
    const double g = (2.0 - a) * (2.0 - a) * (2.0 - a) / (a * (2.0 - 2.0 * a + a * a));
    z[0] += a * (hiss() - z[0]); z[1] += a * (z[0] - z[1]);
    z[2] += a * (hiss() - z[2]); z[3] += a * (z[2] - z[3]);
    const double w = 6.283185307179586 * 1000.0 * t;
    return sqrt(g) * (z[1] * cos(w) + z[3] * sin(w));
}
static double sig(enum what k)
{
    const double w = 6.283185307179586;
    if (k == CARRIER) return sqrt(2.0) * sin(w * 700 * t);
    if (k == KEYED) return fmod(t, 0.24) < 0.06 || fmod(t, 1.2) > 0.9 ? 0.0 : sqrt(2.0) * sin(w * 700 * t);
    if (k == FADING) {   /* a time station by the ionosphere: 12 dB down every 7 s, 25 dB for a moment every 23 s, a tone on it half the time */
        const double db = -6 + 6 * cos(w * t / 7) - (fmod(t, 23) > 21.8 ? 13 * sin(w / 2 * (fmod(t, 23) - 21.8) / 1.2) : 0);
        return pow(10, db / 20) * sqrt(2.0) * (sin(w * 1000 * t) + (fmod(t, 20) < 10 ? 0.4 * sin(w * 1500 * t) : 0));
    }
    if (k == VOICE) {   /* syllables of 180 ms, a pause of 300 ms every 1.5 s: three formants */
        const double e = fmod(t, 1.5) > 1.2 ? 0.0 : fabs(sin(3.14159265 * t / 0.18));
        return e * (sin(w * 500 * t) + 0.7 * sin(w * 1130 * t) + 0.4 * sin(w * 2210 * t));
    }
    if (k == HELD) {   /* a held vowel: a pitch of 120 Hz with its formants, its level even */
        double v = 0; for (int h = 1; h <= 20; h++) v += (h == 4 || h == 9 || h == 18 ? 1.0 : 0.25) * cos(w * 120 * h * t);
        return 0.6 * v;
    }
    if (k == STATION) {   /* a broadcaster by night: its programme, noise to the eye, 10 dB under the carrier; for 3 s in 11 the carrier alone fades out, in a loud passage 3 dB under it */
        static double lp; lp += 0.5 * (gauss() - lp);
        const double f = fmod(t, 11);
        const int faded = f > 4 && f < 7;
        return (faded ? 0.05 : 1.0) * sqrt(2.0) * sin(w * 1000 * t) + (faded ? 0.7 : 0.32) / 0.577 * lp;
    }
    return 0.0;
}
static double shape(void)   /* of the last 2 s: 1 for plain noise */
{
    double a = 0, b = 0; for (unsigned k = 0; k < RXSQL_BLOCKS; k++) { a += s.blk2[k]; b += s.blk4[k]; }
    return b * RXSQL_BLOCKS / (a * a);
}
/* sec seconds of noise at n_db and k at s_db over it: the share of the time open */
static double play(uint8_t set, enum what k, double n_db, double s_db, double sec)
{
    const double a = 100.0 * pow(10, n_db / 20), b = a * pow(10, s_db / 20);
    uint32_t open = 0, all = 0;
    for (double end = t + sec; t < end;) {
        float x[N];
        for (int i = 0; i < N; i++) { x[i] = (float)(a * band_noise() + (k == NOISE ? 0.0 : b * sig(k))); t += 1.0 / FS; }
        rxsql_feed(&s, 1, set, false, FS, x, NULL, N);
        open += rxsql_open(&s); all++;
    }
    return (double)open / all;
}
static void fresh(void) { rxsql_init(&s); t = 0; }

int main(void)
{
    for (int w = 0; w < 2; w++) {
        bw = w ? 300 : 2700;
        for (int lev = -30; lev <= 40; lev += 35) {   /* a quiet band and a noisy one: the same setting does for both */
            fresh();
            (void)play(6, NOISE, lev, 0, 1);
            CHECK(play(6, NOISE, lev, 0, 60) == 0.0, "noise at %d dB, %g Hz wide, opened it", lev, bw);
            CHECK(play(6, VOICE, lev, 20, 30) > 0.97, "a voice 20 dB over noise at %d dB is cut, %g Hz", lev, bw);
            CHECK(play(6, KEYED, lev, 15, 30) > 0.97, "keying 15 dB over noise at %d dB is cut, %g Hz", lev, bw);
            CHECK(play(6, NOISE, lev, 0, 2) < 0.6, "shut within 1.2 s of the end, %d dB", lev);
            CHECK(play(6, NOISE, lev, 0, 20) == 0.0, "and it stays so, %d dB", lev);
            CHECK(play(6, CARRIER, lev, 15, 120) > 0.999, "a steady carrier for two minutes, %d dB, %g Hz", lev, bw);
            (void)play(6, NOISE, lev, 0, 2);
            CHECK(play(6, NOISE, lev, 0, 5) == 0.0, "shut after the carrier, %d dB", lev);
        }
        /* the noise gets 15 dB louder (the preamp, dusk): shut again in 3 s; and quieter: a weak voice opens it again */
        fresh(); (void)play(6, NOISE, 0, 0, 5);
        (void)play(6, NOISE, 15, 0, 3);
        CHECK(play(6, NOISE, 15, 0, 20) == 0.0, "louder noise left it open, %g Hz", bw);
        (void)play(6, NOISE, -10, 0, 1);
        CHECK(play(6, VOICE, -10, 20, 10) > 0.95, "after a quieter band the old noise still counted, %g Hz", bw);
        /* the noise rises 15 dB under a voice that goes on: it shuts once the voice ends */
        fresh(); (void)play(6, NOISE, 0, 0, 3); (void)play(6, VOICE, 0, 25, 5); (void)play(6, VOICE, 15, 10, 20); (void)play(6, NOISE, 15, 0, 3);
        CHECK(play(6, NOISE, 15, 0, 10) == 0.0, "noise risen under a voice left it open, %g Hz", bw);
        /* on to a carrier or a voice already there: open after half a second */
        fresh(); (void)play(6, CARRIER, 0, 20, 0.6);
        CHECK(play(6, CARRIER, 0, 20, 60) == 1.0, "tuned to a steady carrier, %g Hz", bw);
        /* a strong station that fades never teaches its own level: tuned to, or come up after the noise was learnt (WWV on a
         * radio, 30 Dec 2026: 25 dB over the noise, and shut a quarter of the time) */
        for (int first = 0; first < 2; first++) for (double at = 0; at < 23; at += 3.3) {
            fresh(); t = at;
            if (first) (void)play(6, NOISE, 0, 0, 3);
            (void)play(6, FADING, 0, 36, 0.6);
            CHECK(play(6, FADING, 0, 36, 60) == 1.0, "a fading station is cut, %s, from %.1f s, %g Hz", first ? "after noise" : "tuned to", at, bw);
            CHECK(!s.known || s.floor < 100.0 * 100.0 * 1.12, "the noise learnt crept up %.1f dB under the station, from %.1f s, %g Hz", 10 * log10(s.floor / 1e4), at, bw);
            (void)play(6, NOISE, 0, 0, 3);
            CHECK(play(6, NOISE, 0, 0, 5) == 0.0, "open after the fading station, from %.1f s, %g Hz", at, bw);
        }
        /* a broadcaster whose carrier alone fades for some seconds has the look of noise meanwhile: once the carrier is back it is heard again
         * within two seconds (7.435 MHz on a radio, 30 Dec 2026: shut for 6 and 7 s at a time, four fifths of 20 s) */
        const uint32_t was = seed;   /* put back below: the other rows keep the noise they were set with */
        for (double at = 0; at < 11; at += 2.7) {
            fresh(); t = at; (void)play(6, STATION, 0, 36, 0.6);
            const double o = play(6, STATION, 0, 36, 66);
            CHECK(o > 0.72, "a station whose carrier fades is open %.0f %% of the time, from %.1f s, %g Hz", 100 * o, at, bw);
            (void)play(6, STATION, 0, 36, 11 * ceil(t / 11) + 9 - t);
            CHECK(play(6, STATION, 0, 36, 5.9) == 1.0, "2 s after the carrier is back it is still cut, from %.1f s, %g Hz", at, bw);
            (void)play(6, NOISE, 0, 0, 3);
            CHECK(play(6, NOISE, 0, 0, 5) == 0.0, "open after that station, from %.1f s, %g Hz", at, bw);
        }
        /* and a carrier never teaches a noise lower than there is, which would hold it open after */
        for (int over = 12; over <= 30; over += 3) {
            fresh(); (void)play(6, NOISE, 0, 0, 3); (void)play(6, CARRIER, 0, over, 30);
            CHECK(s.floor > 0.5 * 1e4, "a carrier %d dB over the noise taught %.1f dB, %g Hz", over, 10 * log10(s.floor / 1e4), bw);
        }
        seed = was;
        fresh(); (void)play(6, VOICE, 0, 20, 0.7);
        CHECK(play(6, VOICE, 0, 20, 20) > 0.97, "tuned into a voice, %g Hz", bw);
        fresh(); (void)play(6, VOICE, 0, 20, 0.6);
        CHECK(play(6, VOICE, 0, 20, 2) == 1.0, "a gap as its first pause teaches the noise, %g Hz", bw);
        /* the setting: a carrier of about 10 dB opens 4, not 14 */
        fresh(); (void)play(4, NOISE, 0, 0, 3);
        CHECK(play(4, CARRIER, 0, 10, 5) > 0.95, "10 dB doesn't open 4");
        fresh(); (void)play(14, NOISE, 0, 0, 3);
        CHECK(play(14, CARRIER, 0, 10, 5) == 0.0, "10 dB opens 14");
    }
    /* a noise full of spikes, as at 5.120 MHz on a radio by day (30 Dec 2026: 4 in USB, 15 in AM, and open up to 11 s after each tuning): shut
     * in 2 s, and it stays so but for a crash; a voice over it opens it; louder, it is learnt again */
    for (int w = 0; w < 2; w++) {
        bw = w ? 500 : 2700; spikes = w ? 30 : 15;
        fresh(); (void)play(6, NOISE, 0, 0, 2.2);
        CHECK(shape() > 1.4, "the test's spikes are none: %.2f, %g Hz", shape(), bw);
        CHECK(play(6, NOISE, 0, 0, 60) < 0.02, "spiky noise opened it, %g Hz", bw);
        CHECK(play(6, VOICE, 0, 25, 20) > 0.97, "a voice over spiky noise is cut, %g Hz", bw);
        (void)play(6, NOISE, 0, 0, 1.5);
        CHECK(play(6, NOISE, 0, 0, 20) < 0.02, "open after the voice over spiky noise, %g Hz", bw);
        (void)play(6, NOISE, 15, 0, 4);
        CHECK(play(6, NOISE, 15, 0, 20) < 0.02, "louder spiky noise left it open, %g Hz", bw);
    }
    /* a held vowel for a second and a half has the same look: if it was taken for noise, the first pause puts it right */
    bw = 2700; spikes = 0;
    fresh(); (void)play(6, HELD, 0, 25, 1.5); (void)play(6, NOISE, 0, 0, 0.3);
    CHECK(play(6, VOICE, 0, 20, 20) > 0.97, "a voice after a held vowel is cut");
    fresh(); (void)play(6, NOISE, 0, 0, 3);
    CHECK(play(6, HELD, 0, 25, 1.5) > 0.96, "a held vowel is cut");
    fresh(); (void)play(6, HELD, 0, 25, 0.6);
    CHECK(play(6, HELD, 0, 25, 1.1) == 1.0, "tuned into a held vowel: cut before 1.7 s");
    /* off: open, whatever comes; on again it learns afresh */
    fresh(); (void)play(6, NOISE, 0, 0, 3);
    CHECK(play(0, NOISE, 0, 0, 1) == 1.0, "0 isn't open");
    (void)play(6, NOISE, 30, 0, 1);
    CHECK(play(6, NOISE, 30, 0, 5) == 0.0, "turned on at another level");
    /* AM: the carrier's own power, on the I/Q pair; silence between words doesn't shut it, 250 ms after it ends it is shut */
    fresh();
    double late = 0;
    for (int part = 0; part < 3; part++) for (double e = t + (part == 1 ? 60 : 5); t < e;) {
        float i[N], q[N];
        for (int k = 0; k < N; k++) {
            const double m = part == 1 ? 60 * (1 + 0.8 * sin(6.283185307 * 400 * t) * (fmod(t, 20) < 5)) : 0;
            i[k] = (float)(10 * gauss() + m * cos(6.283185307 * 30 * t)); q[k] = (float)(10 * gauss() + m * sin(6.283185307 * 30 * t)); t += 1.0 / FS;
        }
        rxsql_feed(&s, 1, 6, true, FS, i, q, N);
        if (part == 0 && t > 1) CHECK(!rxsql_open(&s), "AM noise at %.2f s", t);
        if (part == 1 && t > 5.1) CHECK(rxsql_open(&s), "AM carrier at %.2f s", t);
        if (part == 2 && rxsql_open(&s)) late = t - 65;
    }
    CHECK(late > 0.2 && late < 0.4, "AM shut %.2f s after the carrier", late);
    /* the cut: nothing while open; a ramp, no step; all of it when shut; the caller's own sounds stay */
    float l[32], r[32], cl[32], cr[32], was = 1;
    for (int k = 0; k < 32; k++) { l[k] = 1; r[k] = 2; }
    rxsql_init(&s);
    CHECK(!rxsql_cut(&s, l, r, cl, cr, 32, 384), "open: nothing to take off");
    s.open = false;
    int steps = 0;
    for (int b = 0; b < 20; b++) {
        CHECK(rxsql_cut(&s, l, r, cl, cr, 32, 384), "shut");
        for (int k = 0; k < 32; k++) { const float g = l[k] - cl[k]; steps += fabsf(g - was) > 0.003f || fabsf(r[k] - cr[k] - 2 * g) > 1e-5f; was = g; }
    }
    CHECK(steps == 0 && was == 0.0f, "ramp to nothing: %d steps, ends at %g", steps, (double)was);
    s.open = true;
    for (int b = 0; b < 12; b++) (void)rxsql_cut(&s, l, r, cl, cr, 32, 384);
    CHECK(!rxsql_cut(&s, l, r, cl, cr, 32, 384), "open again after 8 ms");
    printf("rxsql: %d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
