/* RTTY for ears.py: makes a noisy signal, and reads one with the radio's own decoder (firmware/decrx/rttyrx.c).
 *   ears make DB SEED    raw 12 kHz 16-bit sound of TEXT, DB the signal over the noise in 2500 Hz
 *   ears read            the text in such a sound */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "textrx.h"

#define FS 12000
#define MARK 915.0
#define SHIFT 170.0
#define BAUD 45.45

static double phase, left;
static double amp = 3000, noise;
static double unit(void) { return (rand() + 1.0) / (RAND_MAX + 2.0); }
static void bit(int mark, double bits)
{
    for (left += bits * FS / BAUD; left >= 1; left--) {
        phase += 2 * M_PI * (mark ? MARK : MARK + SHIFT) / FS;
        const double n = sqrt(-2 * log(unit())) * cos(2 * M_PI * unit());
        const int16_t v = (int16_t)lrint(amp * sin(phase) + noise * n);
        fwrite(&v, 2, 1, stdout);
    }
}
static void code(int c)
{
    bit(0, 1);
    for (int i = 0; i < 5; i++) bit(c >> i & 1, 1);
    bit(1, 1.5);
}
static void heard(void *user, char c) { (void)user; putchar(c); }

int main(int argc, char **argv)
{
    if (argc == 4 && !strcmp(argv[1], "make")) {
        /* the noise's share of 2500 Hz in the 6000 that 12 kHz holds */
        noise = sqrt(amp * amp / 2 / pow(10, atof(argv[2]) / 10) * (FS / 2) / 2500);
        srand((unsigned)atoi(argv[3]));
        bit(1, 60);
        for (int line = 0; line < 12; line++)
            for (const char *t = "THE QUICK BROWN FOX JUMPS OVER THE LAZY DOG "; *t; t++)
                for (int c = 0; c < 32; c++)
                    if (rttyrx_baudot((uint8_t)c, false) == *t) { code(c); break; }
        bit(1, 60);
        return 0;
    }
    if (argc != 2 || strcmp(argv[1], "read")) return 2;
    static struct rttyrx rx;
    const struct rttyrx_cfg c = { .baud = 45.45f, .shift = 170, .mark_hz = 915, .reverse = false, .usos = true };
    rttyrx_init(&rx, &c, heard, 0);
    int16_t v;
    while (fread(&v, 2, 1, stdin) == 1) { const float x = v / 32768.0f; rttyrx_feed(&rx, &x, 1); }
    rttyrx_flush(&rx);
    return 0;
}
