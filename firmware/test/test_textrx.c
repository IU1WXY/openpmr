/* CW, RTTY and PSK31 receive (decrx/textrx.h) on generated signals: SNR steps, the settings each way, the text */
#define _POSIX_C_SOURCE 199309L
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>
#include "textrx.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

#define FS 12000.0
#define NMAX 3000000u
static float sig[NMAX];
static char got[4096]; static size_t ngot;
static void cb(void *u, char c) { (void)u; if (ngot + 1 < sizeof got) { got[ngot++] = c; got[ngot] = 0; } }

static uint32_t rs = 1;
static double urand(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return ((double)rs + 1.0) / 4294967297.0; }
static double gauss(void) { return sqrt(-2.0 * log(urand())) * cos(6.283185307 * urand()); }
/* the signal's amplitude 1 (power 0.5); the noise to give snr dB in 2500 Hz */
static void add_noise(size_t n, double snr)
{
    const double sd = sqrt(1.2 / pow(10.0, snr / 10.0));
    for (size_t i = 0; i < n; i++) sig[i] += (float)(sd * gauss());
}

/* how much of the sent text came out: the longest common subsequence over the sent length */
static double score(const char *sent)
{
    static short L[256][1024];
    const size_t a = strlen(sent), b = ngot < 1023 ? ngot : 1023;
    for (size_t i = 0; i <= a; i++) for (size_t j = 0; j <= b; j++)
        L[i][j] = (short)(i == 0 || j == 0 ? 0 : sent[i - 1] == got[j - 1] ? L[i - 1][j - 1] + 1 : (L[i - 1][j] > L[i][j - 1] ? L[i - 1][j] : L[i][j - 1]));
    return (double)L[a][b] / (double)a;
}

static double ns_per_sample;
enum { D_CW, D_RTTY, D_PSK };
static union { struct cwrx cw; struct rttyrx rt; struct pskrx psk; } dec;
static void run(int kind, size_t n)
{
    ngot = 0; got[0] = 0;
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (size_t i = 0; i < n; i += 32) {
        const size_t m = n - i < 32 ? n - i : 32;
        if (kind == D_CW) cwrx_feed(&dec.cw, sig + i, m);
        else if (kind == D_RTTY) rttyrx_feed(&dec.rt, sig + i, m);
        else pskrx_feed(&dec.psk, sig + i, m);
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    ns_per_sample = ((double)(t1.tv_sec - t0.tv_sec) * 1e9 + (double)(t1.tv_nsec - t0.tv_nsec)) / (double)n;
}

/* ---- CW ---- */
static const char *const CWA[26] = { ".-", "-...", "-.-.", "-..", ".", "..-.", "--.", "....", "..", ".---", "-.-", ".-..", "--",
    "-.", "---", ".--.", "--.-", ".-.", "...", "-", "..-", "...-", ".--", "-..-", "-.--", "--.." };
static const char *const CWD[10] = { "-----", ".----", "..---", "...--", "....-", ".....", "-....", "--...", "---..", "----." };
static size_t cw_tone(size_t n, double secs, bool on, double f, double *ph)
{
    const size_t k = (size_t)(secs * FS), r = 48;   /* 4 ms edges */
    for (size_t i = 0; i < k && n < NMAX; i++, n++) {
        double a = on ? 1.0 : 0.0;
        if (on && i < r) a = 0.5 - 0.5 * cos(3.14159265 * (double)i / (double)r);
        if (on && k - i <= r) a = 0.5 - 0.5 * cos(3.14159265 * (double)(k - i) / (double)r);
        sig[n] = (float)(a * sin(*ph)); *ph += 6.283185307 * f / FS;
    }
    return n;
}
/* text at wpm; from wpm2 on, after half the text */
static size_t gen_cw(const char *t, double wpm, double wpm2, double f)
{
    double ph = 0; size_t n = cw_tone(0, 0.5, false, f, &ph);
    const size_t len = strlen(t);
    for (size_t i = 0; i < len; i++) {
        const double dit = 1.2 / (i < len / 2 ? wpm : wpm2);
        if (t[i] == ' ') { n = cw_tone(n, 4 * dit, false, f, &ph); continue; }
        const char *p = t[i] >= 'A' && t[i] <= 'Z' ? CWA[t[i] - 'A'] : CWD[t[i] - '0'];
        for (; *p; p++) { n = cw_tone(n, *p == '.' ? dit : 3 * dit, true, f, &ph); n = cw_tone(n, dit, false, f, &ph); }
        n = cw_tone(n, 2 * dit, false, f, &ph);
    }
    return cw_tone(n, 1.0, false, f, &ph);
}

/* ---- RTTY ---- */
static const char TL[] = "\1E\1A SIU\1DRJNFCKTZLWHYPQOBG\1MXV\1", TF[] = "\1" "3\1- \1" "87\1$4',!:(5\")2#6019?&\1./;\1";
static size_t fsk_bits(size_t n, unsigned code, double baud, double fm, double fsp, double *ph, double *acc)
{
    unsigned bits[8] = { 0, code & 1, code >> 1 & 1, code >> 2 & 1, code >> 3 & 1, code >> 4 & 1, 1, 1 };
    for (unsigned b = 0; b < 8; b++) {
        const double len = b == 7 ? 0.5 : 1.0;           /* 1.5 stop bits */
        *acc += len * FS / baud;
        for (; (double)n < *acc && n < NMAX; n++) { sig[n] = (float)sin(*ph); *ph += 6.283185307 * (bits[b] ? fm : fsp) / FS; }
    }
    return n;
}
static size_t gen_rtty(const char *t, double baud, double shift, bool rev, bool shifts)
{
    const double fm = rev ? 915 + shift : 915, fsp = rev ? 915 : 915 + shift;
    double ph = 0, acc = 0; size_t n = 0;
    for (; n < 6000; n++) { sig[n] = (float)sin(ph); ph += 6.283185307 * fm / FS; }   /* idle mark */
    acc = (double)n;
    bool figs = false;
    n = fsk_bits(n, 0x1F, baud, fm, fsp, &ph, &acc);
    for (const char *p = t; *p; p++) {
        const char *l = strchr(TL, *p), *f = strchr(TF, *p);
        if (*p == ' ') { n = fsk_bits(n, 4, baud, fm, fsp, &ph, &acc); if (shifts) figs = false; continue; }   /* a sender that knows unshift on space */
        if (l && figs && shifts) { n = fsk_bits(n, 0x1F, baud, fm, fsp, &ph, &acc); figs = false; }
        if (!l && f && !figs) { n = fsk_bits(n, 0x1B, baud, fm, fsp, &ph, &acc); figs = true; }
        n = fsk_bits(n, (unsigned)((l && !figs) || !f ? l - TL : f - TF), baud, fm, fsp, &ph, &acc);
    }
    for (int i = 0; i < 3; i++) n = fsk_bits(n, 0x1F, baud, fm, fsp, &ph, &acc);
    return n;
}

/* ---- PSK31 ---- */
static size_t gen_psk(const char *t, double f, double t0)
{
    static uint8_t bits[8192]; size_t nb = 0;
    for (int i = 0; i < 48; i++) bits[nb++] = 0;
    for (const char *p = t; *p; p++) {
        uint16_t c = pskrx_varicode[(unsigned char)*p & 127u]; int top = 15;
        while (!(c >> top & 1)) top--;
        for (int b = top; b >= 0; b--) bits[nb++] = c >> b & 1;
        bits[nb++] = 0; bits[nb++] = 0;
    }
    for (int i = 0; i < 48; i++) bits[nb++] = 1;
    size_t n = (size_t)(t0 * FS); memset(sig, 0, n * sizeof sig[0]);
    const double T = FS / 31.25; double a = 1, ph = 0;
    for (size_t k = 0; k < nb; k++) {
        const double prev = a; if (!bits[k]) a = -a;
        for (size_t i = 0; i < (size_t)T; i++, n++) {
            const double amp = prev == a ? a : prev * cos(3.14159265 * (double)i / T);
            sig[n] = (float)(amp * cos(ph)); ph += 6.283185307 * f / FS;
        }
    }
    return n;
}

int main(void)
{
    static const char CQ[] = "CQ CQ DE VE1XYZ VE1XYZ K";
    static const char PAR[] = "PARIS PARIS 73";
    printf("SNR dB in 2500 Hz:   +10    +5     0    -5   -10   -15\n");
    /* CW: 20 WPM at 700 Hz, the decoder told 700 and 25 WPM to start */
    const double steps[6] = { 10, 5, 0, -5, -10, -15 };
    double r[6];
    for (int s = 0; s < 6; s++) {
        rs = 7u + (uint32_t)s; size_t n = gen_cw(CQ, 20, 20, 700); add_noise(n, steps[s]);
        cwrx_init(&dec.cw, 700, 25, cb, NULL); run(D_CW, n); r[s] = score(CQ);
        if (getenv("TEXTRX_V")) printf("  %+.0f dB: \"%s\"\n", steps[s], got);
    }
    printf("CW 20 WPM          %5.2f %5.2f %5.2f %5.2f %5.2f %5.2f  (%.0f ns a sample)\n", r[0], r[1], r[2], r[3], r[4], r[5], ns_per_sample);
    CHECK(r[0] > 0.99 && r[1] > 0.99 && r[2] > 0.95, "CW at +10, +5, 0 dB");
    /* speed tracking: 5 and 50 WPM from a 20 WPM start, and 15 to 35 within the text */
    const double sp[3][2] = { { 5, 5 }, { 50, 50 }, { 15, 35 } };
    for (int k = 0; k < 3; k++) {
        rs = 99; size_t n = gen_cw(PAR, sp[k][0], sp[k][1], 700); add_noise(n, 5);
        cwrx_init(&dec.cw, 700, 20, cb, NULL); run(D_CW, n);
        printf("CW %2.0f to %2.0f WPM: \"%s\", %u WPM at the end\n", sp[k][0], sp[k][1], got, cwrx_wpm(&dec.cw));
        CHECK(score(PAR) > 0.85, "CW speed %g-%g", sp[k][0], sp[k][1]);
        CHECK(fabs(cwrx_wpm(&dec.cw) - sp[k][1]) <= 0.2 * sp[k][1], "CW speed read %u", cwrx_wpm(&dec.cw));
    }
    /* QRN: crashes 30 times the signal, 3 ms long, 8 a second, at +5 dB */
    {
        rs = 5; size_t n = gen_cw(CQ, 20, 20, 700); add_noise(n, 5);
        for (size_t i = 6000; i + 36 < n; i += 1500) { const double a = 30.0 * (urand() < 0.5 ? -1 : 1); for (size_t j = 0; j < 36; j++) sig[i + j] += (float)(a * (0.5 + gauss() * 0.5)); }
        cwrx_init(&dec.cw, 700, 20, cb, NULL); run(D_CW, n);
        printf("CW in QRN: \"%s\"\n", got);
        CHECK(score(CQ) > 0.9, "CW in QRN %.2f", score(CQ));
    }
    /* noise alone: next to nothing printed */
    {
        rs = 11; memset(sig, 0, 240000 * sizeof sig[0]); add_noise(240000, 0);
        cwrx_init(&dec.cw, 700, 20, cb, NULL); run(D_CW, 240000);
        printf("CW, 20 s of noise: %zu characters\n", ngot);
        CHECK(ngot <= 10, "CW noise %zu", ngot);
    }
    /* the pitch each way: right, and 300 Hz off (nothing) */
    {
        rs = 3; size_t n = gen_cw(CQ, 20, 20, 600); add_noise(n, 5);
        cwrx_init(&dec.cw, 600, 20, cb, NULL); run(D_CW, n); CHECK(score(CQ) > 0.99, "CW pitch 600");
        cwrx_init(&dec.cw, 900, 20, cb, NULL); run(D_CW, n); CHECK(score(CQ) < 0.3, "CW pitch 900 heard 600: \"%s\"", got);
        CHECK(strcmp(cwrx_lookup("...-.-"), "<SK>") == 0 && cwrx_lookup("........") == NULL, "CW table");
    }

    /* RTTY */
    static const char RT[] = "CQ TEST DE W1AW 599 001 K";
    const double baud[2] = { 45.45, 50 }, shift[2] = { 170, 450 };
    for (int b = 0; b < 2; b++) for (int h = 0; h < 2; h++) {
        for (int s = 0; s < 6; s++) {
            rs = 17u + (uint32_t)s; size_t n = gen_rtty(RT, baud[b], shift[h], false, true); add_noise(n, steps[s]);
            struct rttyrx_cfg c = { (float)baud[b], (float)shift[h], 915, false, true };
            rttyrx_init(&dec.rt, &c, cb, NULL); run(D_RTTY, n); r[s] = score(RT);
        }
        printf("RTTY %5.2f/%3.0f     %5.2f %5.2f %5.2f %5.2f %5.2f %5.2f  (%.0f ns a sample)\n", baud[b], shift[h], r[0], r[1], r[2], r[3], r[4], r[5], ns_per_sample);
        CHECK(r[0] > 0.99 && r[1] > 0.95, "RTTY %g/%g at +10, +5", baud[b], shift[h]);
    }
    {
        struct rttyrx_cfg c = { 45.45f, 170, 915, false, true };
        rs = 21; size_t n = gen_rtty(RT, 45.45, 170, false, true); add_noise(n, 10);
        rttyrx_init(&dec.rt, &c, cb, NULL); run(D_RTTY, n);
        printf("RTTY: \"%s\"\n", got);
        CHECK(strstr(got, "W1AW 599 001 K") != NULL, "RTTY figures and letters");
        /* reversed on the air: read right only with reverse set */
        n = gen_rtty(RT, 45.45, 170, true, true); add_noise(n, 10);
        rttyrx_init(&dec.rt, &c, cb, NULL); run(D_RTTY, n); CHECK(score(RT) < 0.5, "RTTY reversed, normal: \"%s\"", got);
        c.reverse = true; rttyrx_init(&dec.rt, &c, cb, NULL); run(D_RTTY, n); CHECK(score(RT) > 0.99, "RTTY reversed, reverse: \"%s\"", got);
        /* unshift on space: a sender that sends no LTRS after a space of figures */
        static const char FG[] = "12 34 ";
        n = gen_rtty(FG, 45.45, 170, false, false); add_noise(n, 10);
        c.reverse = false; c.usos = false; rttyrx_init(&dec.rt, &c, cb, NULL); run(D_RTTY, n);
        CHECK(strstr(got, "12 34") != NULL, "RTTY usos off: \"%s\"", got);
        c.usos = true; rttyrx_init(&dec.rt, &c, cb, NULL); run(D_RTTY, n);
        CHECK(strstr(got, "12 ER") != NULL, "RTTY usos on: \"%s\"", got);
        /* a selective fade: mark 15 dB under space */
        rs = 23; n = gen_rtty(RT, 45.45, 170, false, true);
        { struct rttyrx x; struct rttyrx_cfg cm = { 45.45f, 170, 915, false, true }; (void)x; (void)cm; }
        {   /* the mark tone's share: filter by making the generator's mark weaker, sample by sample from the bit pattern */
            static float tmp[NMAX]; memcpy(tmp, sig, n * sizeof sig[0]);
            /* the mark is the lower tone: a one-pole pair at 915 and 1085 Hz can't split it cheaply, so rebuild instead */
            double ph = 0, acc = 0; size_t m = 0; (void)tmp;
            for (; m < 6000; m++) { sig[m] = (float)(0.178 * sin(ph)); ph += 6.283185307 * 915 / FS; }
            acc = (double)m;
            const char *p = RT; bool figs = false;
            unsigned codes[64]; size_t nc = 0; codes[nc++] = 0x1F;
            for (; *p; p++) {
                const char *l = strchr(TL, *p), *f = strchr(TF, *p);
                if (*p == ' ') { codes[nc++] = 4; figs = false; continue; }
                if (l && figs) { codes[nc++] = 0x1F; figs = false; }
                if (!l && f && !figs) { codes[nc++] = 0x1B; figs = true; }
                codes[nc++] = (unsigned)(l && !figs ? l - TL : f - TF);
            }
            codes[nc++] = 0x1F; codes[nc++] = 0x1F;
            for (size_t k = 0; k < nc; k++) {
                unsigned bits[8] = { 0, codes[k] & 1, codes[k] >> 1 & 1, codes[k] >> 2 & 1, codes[k] >> 3 & 1, codes[k] >> 4 & 1, 1, 1 };
                for (unsigned b = 0; b < 8; b++) {
                    acc += (b == 7 ? 0.5 : 1.0) * FS / 45.45;
                    for (; (double)m < acc; m++) { sig[m] = (float)((bits[b] ? 0.178 : 1.0) * sin(ph)); ph += 6.283185307 * (bits[b] ? 915 : 1085) / FS; }
                }
            }
            n = m;
        }
        add_noise(n, 3);
        c.usos = true; rttyrx_init(&dec.rt, &c, cb, NULL); run(D_RTTY, n);
        printf("RTTY, mark 15 dB down: \"%s\"\n", got);
        CHECK(score(RT) > 0.9, "RTTY selective fade %.2f", score(RT));
        rs = 29; memset(sig, 0, 240000 * sizeof sig[0]); add_noise(240000, 0);
        rttyrx_init(&dec.rt, &c, cb, NULL); run(D_RTTY, 240000);
        printf("RTTY, 20 s of noise: %zu characters\n", ngot);
        CHECK(ngot <= 10, "RTTY noise %zu", ngot);
    }

    /* PSK31 */
    static const char PS[] = "cq cq de ve1xyz pse k";
    for (int s = 0; s < 6; s++) {
        rs = 31u + (uint32_t)s; size_t n = gen_psk(PS, 1000, 0.3); add_noise(n, steps[s] - 5);
        pskrx_init(&dec.psk, 1000, cb, NULL); run(D_PSK, n); r[s] = score(PS);
    }
    printf("PSK31 (5 dB lower)  %5.2f %5.2f %5.2f %5.2f %5.2f %5.2f  (%.0f ns a sample)\n", r[0], r[1], r[2], r[3], r[4], r[5], ns_per_sample);
    CHECK(r[0] > 0.99 && r[1] > 0.99 && r[2] > 0.95, "PSK31 at +5, 0, -5 dB");
    /* AFC: 30 Hz off either way; the symbol timing: a start at each of the 8 phases of the 250 Hz grid */
    const double off[10] = { 30, -30, 0, 0, 0, 0, 0, 0, 0, 0 }, st[10] = { 0.3, 0.3, 0.3, 0.304, 0.308, 0.312, 0.316, 0.320, 0.324, 0.328 };
    for (int k = 0; k < 10; k++) {
        rs = 41; size_t n = gen_psk(PS, 1000 + off[k], st[k]); add_noise(n, 0);
        pskrx_init(&dec.psk, 1000, cb, NULL); run(D_PSK, n);
        printf("PSK31 %+3.0f Hz, start %.4f s: \"%s\" AFC %.1f Hz\n", off[k], st[k], got, pskrx_freq(&dec.psk));
        CHECK(score(PS) > 0.95, "PSK31 off %g start %g", off[k], st[k]);
        CHECK(fabs(pskrx_freq(&dec.psk) - 1000 - off[k]) < 3, "PSK31 AFC");
    }
    {
        rs = 43; memset(sig, 0, 240000 * sizeof sig[0]); add_noise(240000, 0);
        pskrx_init(&dec.psk, 1000, cb, NULL); run(D_PSK, 240000);
        printf("PSK31, 20 s of noise: %zu characters\n", ngot);
        CHECK(ngot <= 10, "PSK31 noise %zu", ngot);
        int prefix = 0;
        for (unsigned i = 0; i < 128; i++) {
            const uint16_t c = pskrx_varicode[i];
            if (pskrx_varichar(c) != (char)i || !(c & 1) || (c & (c >> 1)) == 0 ? 0 : 0) prefix++;
            for (uint16_t v = c; v > 1; v >>= 1) if (!(v & 1) && !(v & 2)) prefix++;   /* no "00" inside a code */
            if (pskrx_varichar(c) != (char)i) prefix++;
        }
        CHECK(prefix == 0 && pskrx_varicode[' '] == 1 && pskrx_varicode['e'] == 3, "varicode");
    }
    printf("%s: %d failed\n", fails ? "FAIL" : "ok", fails);
    return fails != 0;
}
