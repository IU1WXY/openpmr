/* the text decoders' glue (pmr171_textrx_glue.c) over stubs: a transmission and back, another mode and back, the dial moved:
 * nothing comes twice, and nothing of the last station before the next one's; the dial turned a step at a time to centre a station:
 * no letter is lost, or no more than the decoders before these lost */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "uhsdr_board.h"
#include "textrx.h"
struct stub_ts ts; __typeof__(df) df; __typeof__(ads) ads;
struct stub_num rtty_speeds[] = { { 45.45f }, { 50 } }, rtty_shifts[] = { { 170 }, { 200 } }, psk_speeds[] = { { 31.25f }, { 62.5f }, { 125 } };
__typeof__(rtty_ctrl_config) rtty_ctrl_config, psk_ctrl_config;
static char got[4096]; static size_t ngot; static int fails;
void Board_RedLed(int s) { (void)s; }
void UiDriver_TextMsgPutChar(char c) { (void)c; }
void Pmr171KbdRx_Char(uint8_t src, char c) { (void)src; if (ngot + 1 < sizeof got) { got[ngot++] = c; got[ngot] = 0; } }
void Pmr171TextRx_Rtty(float32_t *src, int16_t n); void Pmr171TextRx_Psk(float32_t *src, int16_t n); void Pmr171TextRx_End(void);
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %d ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint32_t rs = 7, at;
static float noise(void) { float v = 0; for (int i = 0; i < 12; i++) { rs = rs * 1664525u + 1013904223u; v += (float)rs / 4294967296.0f; } return 0.1f * (v - 6.0f); }
static float buf[600000]; static size_t len;
static float off; static size_t turn[64]; static float by[64]; static unsigned nt;   /* the station's Hz off the middle; the dial's steps: where, and how far */
static float hz(float f) { f += off; for (unsigned i = 0; i < nt; i++) if (len >= turn[i]) f -= by[i]; return f; }
static void quiet(size_t n) { while (n--) buf[len++] = 0; }
static void psk(const char *t)
{
    static float ph; float a = 1;
    #define BIT(b) do { const float was = a; if (!(b)) a = -a; for (int i = 0; i < 384; i++) { buf[len++] = (was == a ? a : was * cosf(3.14159265f * (float)i / 384)) * cosf(ph); ph += 6.28318531f * hz(500) / 12000; if (ph > 6.28318531f) ph -= 6.28318531f; } } while (0)
    for (int i = 0; i < 48; i++) BIT(0);
    for (; *t; t++) { int k = 15; const unsigned v = pskrx_varicode[(uint8_t)*t]; while (!(v >> k & 1)) k--; for (; k >= 0; k--) BIT(v >> k & 1); BIT(0); BIT(0); }
}
static void rtty(const char *t)
{
    static const char L[] = "\1E\1A SIU\1DRJNFCKTZLWHYPQOBG\1MXV\1"; float ph = 0;
    #define TONE(m, n) for (int i = 0; i < (n); i++) { buf[len++] = cosf(ph); ph += 6.28318531f * hz((m) ? 1085 : 915) / 12000; if (ph > 6.28318531f) ph -= 6.28318531f; }   /* USB: mark the higher */
    TONE(1, 12000)
    for (; *t; t++) { const unsigned c = (unsigned)(strchr(L, *t) - L); TONE(0, 264) for (int b = 0; b < 5; b++) { TONE(c >> b & 1, 264) } TONE(1, 396) }
}
static bool told = true; static unsigned t0;
static void hear(int k, size_t from, size_t to) { for (size_t i = from; i + 8 <= to; i += 8) { float x[8]; while (t0 < nt && i >= turn[t0]) { if (told) df.tune_new += (uint32_t)(int32_t)by[t0]; t0++; } for (int j = 0; j < 8; j++) x[j] = buf[i + (size_t)j] + noise(); if (++at % 15u == 0u) ts.sysclock++; if (k) Pmr171TextRx_Psk(x, 8); else Pmr171TextRx_Rtty(x, 8); } }
/* the letters of t that did not come out, and *extra those that are not its */
static int lost(const char *t, int *extra)
{
    static int L[256][512]; const size_t a = strlen(t), b = ngot < 511 ? ngot : 511;
    for (size_t i = 0; i <= a; i++) for (size_t j = 0; j <= b; j++) L[i][j] = !i || !j ? 0 : t[i - 1] == got[j - 1] ? L[i - 1][j - 1] + 1 : L[i - 1][j] > L[i][j - 1] ? L[i - 1][j] : L[i][j - 1];
    *extra = (int)b - L[a][b]; return (int)a - L[a][b];
}
/* the dial turned while a station sends: from off Hz to its middle, n steps, secs apart; the letters lost a run, 12 runs */
static void dial(int k, float hz_off, int n, float secs, bool tell, double most, double more)
{
    static const char *const T[2] = { "NOW IS THE TIME FOR ALL GOOD OPERATORS TO COME TO THE AID OF THE NET AND LOG IT", "now is the time for all good operators to come to the aid of the net and log it" };
    double l = 0, x = 0;
    for (uint32_t r = 0; r < 12; r++) {
        rs = 77u + 1009u * r; len = 0; off = hz_off; nt = t0 = 0; told = tell; const size_t lead = 24000 + 1009 * r, first = lead + 96000 + 1777 * r;
        for (int i = 0; i < n; i++) { turn[nt] = first + (size_t)((float)i * secs * 12000); by[nt++] = hz_off / (float)n; }
        quiet(lead); if (k) psk(T[k]); else rtty(T[k]);
        quiet(48000); ngot = 0; got[0] = 0; ts.sysclock += 3000; hear(k, 0, len); int e; l += lost(T[k], &e) / 12.0; x += e / 12.0;
    }
    printf("%s, %d steps of %g Hz, %g s apart%s: %.2f letters lost, %.2f extra\n", k ? "PSK31" : "RTTY", n, (double)(hz_off / (float)n), (double)secs, tell ? "" : ", not told", l, x);
    CHECK(l <= most && x <= more, "the dial: %.2f letters lost, %.2f extra", l, x);
    off = 0; nt = t0 = 0; told = true;
}
int main(void)
{
    static const char *const T[2] = { "THE QUICK BROWN FOX JUMPS OVER", "the quick brown fox jumps over" }, *const U[2] = { "PACK MY BOX", "pack my box" };
    for (int k = 0; k < 2; k++) for (int how = 0; how < 3; how++) for (int o = 0; o < 2; o++) {
        len = 0; off = 0; quiet(12000); if (k) psk(T[k]); else rtty(T[k]);
        const size_t cut = len - (how ? 0 : 30000); if (how) quiet(9600); const size_t a = len;   /* 0.8 s of noise: some of it waits */
        off = o ? k ? 20 : 5 : 0; quiet(12000); if (k) psk(U[k]); else rtty(U[k]);
        quiet(48000);
        ngot = 0; got[0] = 0; hear(k, 0, how ? a : cut);
        if (how == 0) { Pmr171TextRx_End(); ts.sysclock += 500; }                                 /* a transmission of 5 s */
        if (how == 1) ts.sysclock += 3000;                        /* a voice mode for 30 s */
        if (how == 2) df.tune_new += 1000;
        const size_t was = ngot; printf("%s, the next %g Hz off, %s: <%s>", k ? "PSK31" : "RTTY", (double)off, how == 0 ? "TX" : how == 1 ? "another mode" : "the dial", got);
        hear(k, a, len); printf(" then <%s>\n", got + was);
        const char *u = strstr(got + was, U[k]);
        CHECK(u != NULL, "the next station is not read"); CHECK(u && u - (got + was) <= (how == 2 ? 4 : 1), "%d characters before it", u ? (int)(u - (got + was)) : -1);
        CHECK(how == 2 ? strstr(got, T[k]) != NULL : strstr(got, k ? "the quick brow" : "THE QUICK BRO") != NULL, "the first station's text");   /* the last second's, when the mode is left, is lost */
    }
    /* a step of 100 Hz, past the AFC's reach, in the middle of a text: its last letters come at once, then the next station's */
    for (int o = 0; o < 2; o++) {
        len = 0; off = 0; quiet(12000); psk(T[1]); const size_t a = len & ~(size_t)7; off = o ? 20 : 0; quiet(12000); psk(U[1]); quiet(48000);
        ts.sysclock += 3000; ngot = 0; got[0] = 0; hear(1, 0, a); df.tune_new += 100; hear(1, a, a + 8); const size_t was = ngot;
        printf("PSK31, 100 Hz by the dial, the next %g Hz off: <%s>", (double)off, got); CHECK(strstr(got, "fox jumps ov") != NULL, "the last letters do not come at the step");
        hear(1, a + 8, len); printf(" then <%s>\n", got + was); const char *u = strstr(got + was, U[1]);
        CHECK(u && u - (got + was) <= 2, "%d characters before the next station", u ? (int)(u - (got + was)) : -1);
    }
    /* the speed changed, or RTTY's shift or sideband: the last letters come at once; after 5 s in another mode they are old, and don't */
    for (int c = 0; c < 4; c++) for (int old = 0; old < 2; old++) {
        const int k = c == 0; len = 0; off = 0; nt = t0 = 0; quiet(12000); if (k) psk(T[1]); else rtty(T[0]);
        const size_t a = len & ~(size_t)7; quiet(1200); ts.sysclock += 3000; ngot = 0; got[0] = 0; hear(k, 0, a); const size_t was = ngot;
        if (c == 0) psk_ctrl_config.speed_idx = 1; else if (c == 1) rtty_ctrl_config.speed_idx = 1; else if (c == 2) rtty_ctrl_config.shift_idx = 1; else ts.digi_lsb = !ts.digi_lsb;
        if (old) ts.sysclock += 500;
        hear(k, a, a + 8);
        printf("%s, %s changed%s: %zu letters, then <%s>\n", k ? "PSK31" : "RTTY", c < 2 ? "the speed" : c == 2 ? "the shift" : "the sideband", old ? " in another mode" : "", was, got + was);
        if (old) CHECK(ngot == was, "%zu old letters", ngot - was); else CHECK(ngot > was && strstr(got, k ? "fox jumps ov" : "FOX JUMPS OV") != NULL, "the last letters do not come: <%s>", got);
        if (c == 0) psk_ctrl_config.speed_idx = 0; else if (c == 1) rtty_ctrl_config.speed_idx = 0; else if (c == 2) rtty_ctrl_config.shift_idx = 0; else ts.digi_lsb = !ts.digi_lsb;
    }
    /* a station heard for a moment, too short for the search to have it, then at once another: none of the first's letters after that */
    for (int o = 0; o < 2; o++) for (int how = 1; how < 3; how++) {
        size_t before = 0, unread = 0;
        for (uint32_t r = 0; r < 16; r++) {
            rs = 5u + 77u * r; len = 0; off = 0; quiet(12000 + 700 * r); psk(T[1]); len = 12000 + 700 * r + 48u * 384u + 15000u; const size_t a = len; off = o ? 20 : 0; quiet(1200 + 300 * r); psk(U[1]); quiet(24000);
            ts.sysclock += 3000; hear(1, 0, a & ~(size_t)7); if (how == 1) ts.sysclock += 3000; else df.tune_new += 1000;
            const size_t b = (a & ~(size_t)7) + 8; hear(1, b - 8, b); ngot = 0; got[0] = 0; hear(1, b, len);   /* the first's own last letters may come at the step */
            const char *u = strstr(got, U[1]); if (u) before += (size_t)(u - got); else unread++;
        }
        printf("PSK31, a moment of one, %s, then one %g Hz off: %zu characters before it in 16 runs, %zu not read whole\n", how == 1 ? "another mode" : "the dial", (double)off, before, unread);
        CHECK(before <= 16 && unread <= 1, "%zu characters before the next, %zu not read", before, unread);
    }
    off = 0;
    dial(1, 20, 20, 0.3f, true, 0.3, 1.5); dial(1, 8, 8, 1, true, 0.3, 1.5); dial(1, -8, 8, 1, true, 0.3, 1.5); dial(1, 5, 1, 1, true, 1, 1.5); dial(1, 10, 1, 1, true, 5, 2); dial(1, 10, 1, 1, false, 3, 2); dial(1, 20, 1, 1, false, 4, 2); dial(0, 10, 10, 0.5f, true, 0.1, 1.5);
    printf("test_textglue: %d failed\n", fails);
    return fails != 0;
}
