/* SPDX-License-Identifier: GPL-3.0-or-later
 * Seeded test audio for the weak-signal modes, for tools/decoder-compare/weak.py: one 12 kHz 16-bit WAV a slot, named by its time as
 * WSJT-X's decoders want it, and truth.txt, a line a frame sent: slot, Hz, dt, SNR, W (wanted) or I (interferer), text.
 *   weak_gen MODE DIR SLOTS SIGNALS SNR SEED [name=value ...]
 * MODE: ft8, ft4, wspr. SNR: dB in 2500 Hz of white noise. SIGNALS a slot, each in a stretch of the band of its own.
 *   spread=HZ delay=MS  two equal Watterson paths, Gaussian Doppler spectrum of that spread (2 sigma)
 *   ppm=E               the receiver's sample clock is E parts in a million off
 *   drift=HZ            the frequency moves by up to this over the frame, either way
 *   lo=DB               a crowded band: SNRs even between lo and SNR, frequencies anywhere, on top of each other too
 *   near=DB             each wanted frame has another one 200 Hz away (WSPR: 20 Hz), DB stronger
 * For WSPR also hashtable.txt, the calls sent, as wsprd keeps the ones it has decoded before.
 * The tones come from our encoders (the README says how they were checked against WSJT-X's), the waveform is made here. */
#include "fx.h"
#include "wspr.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PI2 6.283185307179586
#define RATE 12000.0
#define NOISE 500.0
#define OSC 24

static uint64_t rs;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (uint32_t)(rs >> 11); }
static double uni(void) { return rnd() / 4294967296.0; }
static double gauss(void) { return sqrt(-2.0 * log((rnd() + 1.0) / 4294967297.0)) * cos(PI2 * uni()); }
static int pick(int n) { return (int)(uni() * n); }

static double arg_of(int c, char **v, const char *name, double def)
{
    const size_t n = strlen(name);
    for (int i = 7; i < c; i++) if (!strncmp(v[i], name, n) && v[i][n] == '=') return atof(v[i] + n + 1);
    return def;
}

static void call_of(char *s)
{
    static const char pre[] = "KNWGFIVJ";
    int n = 0;
    s[n++] = pre[pick(8)];
    if (pick(2)) s[n++] = (char)('A' + pick(12));
    s[n++] = (char)('0' + pick(10));
    for (int k = 2 + pick(2); k > 0; k--) s[n++] = (char)('A' + pick(26));
    s[n] = 0;
}

static void grid_of(char *s) { sprintf(s, "%c%c%d%d", 'A' + pick(18), 'A' + pick(18), pick(10), pick(10)); if (!strcmp(s, "RR73")) s[0] = 'A'; }

/* a frame's text and tones; the mix of a band: a third CQs, the rest the steps of a contact */
static int frame(const char *mode, char *text, uint8_t *tones)
{
    char a[8], b[8], g[8];
    for (;;) {
        call_of(a); call_of(b); grid_of(g);
        if (mode[0] == 'w') {
            static const int dbm[] = { 0, 3, 7, 10, 13, 17, 20, 23, 27, 30, 33, 37 };
            const int p = dbm[pick(12)];
            if (wspr_encode(a, g, p, tones) != WSPR_OK) continue;
            sprintf(text, "%s %s %d", a, g, p);
            return WSPR_SYMS;
        }
        const int k = pick(9), r = pick(40) - 24;
        if (k < 3) sprintf(text, "CQ %s %s", a, g);
        else if (k < 5) sprintf(text, "%s %s %s", a, b, g);
        else if (k == 5) sprintf(text, "%s %s %+03d", a, b, r);
        else if (k == 6) sprintf(text, "%s %s R%+03d", a, b, r);
        else sprintf(text, "%s %s %s", a, b, k == 7 ? "RR73" : "73");
        struct fx_tx t;
        struct fx_decode d;
        if (fx_tx_prepare(&t, mode[2] == '4' ? FX_FT4 : FX_FT8, text, 1000.0f, 12000, 0)) continue;
        if (fx_parse(text, &d) || strcmp(d.text, text)) continue;
        memcpy(tones, t.tones, t.nn);
        return (int)t.nn;
    }
}

/* one path's fading, sampled every 5 ms: a sum of oscillators, their frequencies Gaussian */
static void tap(double *re, double *im, int n, double spread)
{
    double f[OSC], p[OSC];
    for (int m = 0; m < OSC; m++) { f[m] = 0.5 * spread * gauss(); p[m] = PI2 * uni(); }
    for (int i = 0; i < n; i++) {
        re[i] = im[i] = 0.0;
        for (int m = 0; m < OSC; m++) { const double a = PI2 * f[m] * i * 0.005 + p[m]; re[i] += cos(a); im[i] += sin(a); }
        re[i] /= sqrt(2.0 * OSC); im[i] /= sqrt(2.0 * OSC);
    }
}

struct par { double T, bt, spacing, ppm, drift, spread, delay; };

/* adds a frame that starts at sample at; phase-continuous tones, the frequency smoothed as the mode's own transmit has it */
static void add(float *x, long N, const struct par *q, const uint8_t *tones, int nn, double hz, double at, double snr)
{
    const double amp = NOISE * sqrt(2.0 * pow(10.0, snr / 10.0) * 2500.0 / 6000.0), dur = nn * q->T;
    const double e = 1.0 + q->ppm * 1e-6, dr = q->drift * (2.0 * uni() - 1.0), k = PI2 * q->bt * sqrt(2.0 / log(2.0));
    const long n = (long)(dur / e * RATE), d = lrint(q->delay * RATE / 1000.0);
    const int two = q->spread > 0.0;
    double *pr = malloc(sizeof(double) * (size_t)(n + 1)), ph = PI2 * uni();
    double pul[3][512];
    for (int s = 0; s < 3 && q->bt > 0.0; s++)
        for (int i = 0; i < 512; i++) {
            const double u = s + i / 512.0 - 1.5;
            pul[s][i] = 0.5 * (erf(k * (u + 0.5) / 2.0 * 1.0) - erf(k * (u - 0.5) / 2.0 * 1.0));
        }
    for (long i = 0; i <= n; i++) {
        const double tau = i / RATE * e, u = tau / q->T;
        int s = (int)u;
        if (s >= nn) s = nn - 1;
        double f;
        if (q->bt > 0.0) {
            const int w = (int)((u - s) * 512.0) & 511;
            f = tones[s] * pul[1][w] + tones[s ? s - 1 : 0] * pul[2][w] + tones[s + 1 < nn ? s + 1 : nn - 1] * pul[0][w];
        } else f = tones[s];
        pr[i] = ph;
        ph += PI2 * (hz + q->spacing * f + dr * (tau / dur - 0.5)) * e / RATE;
    }
    const int nt = (int)(n / 60) + 3;
    double *t[4] = { 0 };
    if (two) for (int i = 0; i < 4; i++) t[i] = malloc(sizeof(double) * (size_t)nt);
    if (two) { tap(t[0], t[1], nt, q->spread); tap(t[2], t[3], nt, q->spread); }
    const long s0 = lrint(at);
    for (long i = 0; i <= n + d; i++) {
        if (s0 + i < 0 || s0 + i >= N) continue;
        const double edge = 0.125 * q->T * RATE, r = i < edge ? 0.5 - 0.5 * cos(PI2 * 0.5 * i / edge) : n - i < edge && n >= i ? 0.5 - 0.5 * cos(PI2 * 0.5 * (n - i) / edge) : 1.0;
        if (!two) { if (i <= n) x[s0 + i] += (float)(amp * r * cos(pr[i])); continue; }
        const int j = (int)(i / 60);
        const double w = i / 60.0 - j;
        double y = 0.0;
        for (int p = 0; p < 2; p++) {
            const long m = i - (p ? d : 0);
            if (m < 0 || m > n) continue;
            const double re = t[2 * p][j] + w * (t[2 * p][j + 1] - t[2 * p][j]), im = t[2 * p + 1][j] + w * (t[2 * p + 1][j + 1] - t[2 * p + 1][j]);
            y += re * cos(pr[m]) - im * sin(pr[m]);
        }
        x[s0 + i] += (float)(amp * y);
    }
    if (two) for (int i = 0; i < 4; i++) free(t[i]);
    free(pr);
}

static void put(FILE *f, uint32_t v, int n) { for (; n > 0; n--, v >>= 8) fputc((int)(v & 255u), f); }

int main(int c, char **v)
{
    if (c < 7) return 2;
    const char *mode = v[1];
    const int slots = atoi(v[3]), nsig = atoi(v[4]), wspr = mode[0] == 'w', ft4 = !strcmp(mode, "ft4");
    const double snr = atof(v[5]), lo = arg_of(c, v, "lo", 99), near = arg_of(c, v, "near", 0);
    rs = 0x9E3779B97F4A7C15ull ^ ((uint64_t)atoi(v[6]) * 0x2545F4914F6CDD1Dull);
    struct par q = { wspr ? 8192 / RATE : ft4 ? 0.048 : 0.16, wspr ? 0 : ft4 ? 1 : 2, 0, arg_of(c, v, "ppm", 0), arg_of(c, v, "drift", 0),
                     arg_of(c, v, "spread", 0), arg_of(c, v, "delay", 0) };
    q.spacing = 1.0 / q.T;
    const double period = wspr ? 120 : ft4 ? 7.5 : 15, f0 = wspr ? 1410 : 300, f1 = wspr ? 1590 : 2700, width = (wspr ? 4 : ft4 ? 4 : 8) * q.spacing;
    const double gap = wspr ? 20 : 200;
    const long N = lrint(period * RATE);
    float *x = malloc(sizeof(float) * (size_t)N);
    char path[512];
    snprintf(path, sizeof path, "%s/truth.txt", v[2]);
    FILE *tr = fopen(path, "w");
    if (!x || !tr) return 1;
    FILE *hf = NULL;
    if (wspr) { snprintf(path, sizeof path, "%s/hashtable.txt", v[2]); if (!(hf = fopen(path, "w"))) return 1; }
    for (int s = 0; s < slots; s++) {
        for (long i = 0; i < N; i++) x[i] = (float)(NOISE * gauss());
        const double w = (f1 - f0) / (nsig ? nsig : 1);
        for (int k = 0; k < nsig; k++) {
            char text[40];
            uint8_t tones[WSPR_SYMS];
            const int nn = frame(mode, text, tones);
            const double room = (near > 0 ? w - gap : w) - 1.5 * width;
            const double hz = lo < 99 ? f0 + uni() * (f1 - f0 - width) : f0 + w * k + uni() * (room > 1 ? room : 1);
            const double z = lo < 99 ? lo + uni() * (snr - lo) : snr;
            const double start = wspr ? 1.0 : 0.5, dt = wspr ? -0.5 + 1.5 * uni() : -0.2 + 0.6 * uni();
            add(x, N, &q, tones, nn, hz, (start + dt) * RATE, z);
            fprintf(tr, "%d\t%.1f\t%.2f\t%.1f\tW\t%s\n", s, hz, dt, z, text);
            if (wspr) {                              /* the calls as wsprd keeps those it has heard */
                char call[12], grid[8];
                if (sscanf(text, "%11s %7s", call, grid) == 2) fprintf(hf, "%5d %s %s\n", wspr_hash(call), call, grid);
            }
            if (near > 0) {
                const int n2 = frame(mode, text, tones);
                add(x, N, &q, tones, n2, hz + gap, (start + dt - 0.1 + 0.2 * uni()) * RATE, z + near);
                fprintf(tr, "%d\t%.1f\t%.2f\t%.1f\tI\t%s\n", s, hz + gap, dt, z + near, text);
            }
        }
        const int at = (int)(s * period);
        if (wspr) snprintf(path, sizeof path, "%s/261223_%02d%02d.wav", v[2], at / 3600, at / 60 % 60);
        else snprintf(path, sizeof path, "%s/261223_%02d%02d%02d.wav", v[2], at / 3600, at / 60 % 60, at % 60);
        FILE *f = fopen(path, "wb");
        if (!f) return 1;
        fwrite("RIFF", 1, 4, f); put(f, 36u + (uint32_t)N * 2u, 4); fwrite("WAVEfmt ", 1, 8, f); put(f, 16, 4); put(f, 1, 2); put(f, 1, 2);
        put(f, 12000, 4); put(f, 24000, 4); put(f, 2, 2); put(f, 16, 2); fwrite("data", 1, 4, f); put(f, (uint32_t)N * 2u, 4);
        for (long i = 0; i < N; i++) { const int16_t y = (int16_t)lrintf(fmaxf(-32767.0f, fminf(32767.0f, x[i]))); fwrite(&y, 2, 1, f); }
        if (fclose(f)) return 1;
    }
    free(x);
    if (hf) fclose(hf);
    return fclose(tr) != 0;
}
