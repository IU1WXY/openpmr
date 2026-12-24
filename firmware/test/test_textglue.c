/* the text decoders' glue (pmr171_textrx_glue.c) over stubs: a transmission and back, another mode and back, the dial moved:
 * nothing comes twice, and nothing of the last station before the next one's */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "uhsdr_board.h"
#include "textrx.h"
struct stub_ts ts; __typeof__(df) df; __typeof__(ads) ads;
struct stub_num rtty_speeds[] = { { 45.45f } }, rtty_shifts[] = { { 170 } }, psk_speeds[] = { { 31.25f }, { 62.5f }, { 125 } };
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
static void quiet(size_t n) { while (n--) buf[len++] = 0; }
static void psk(const char *t)
{
    static float ph; float a = 1;
    #define BIT(b) do { const float was = a; if (!(b)) a = -a; for (int i = 0; i < 384; i++) { buf[len++] = (was == a ? a : was * cosf(3.14159265f * (float)i / 384)) * cosf(ph); ph += 6.28318531f * 500 / 12000; if (ph > 6.28318531f) ph -= 6.28318531f; } } while (0)
    for (int i = 0; i < 48; i++) BIT(0);
    for (; *t; t++) { int k = 15; const unsigned v = pskrx_varicode[(uint8_t)*t]; while (!(v >> k & 1)) k--; for (; k >= 0; k--) BIT(v >> k & 1); BIT(0); BIT(0); }
}
static void rtty(const char *t)
{
    static const char L[] = "\1E\1A SIU\1DRJNFCKTZLWHYPQOBG\1MXV\1"; float ph = 0;
    #define TONE(m, n) for (int i = 0; i < (n); i++) { buf[len++] = cosf(ph); ph += 6.28318531f * ((m) ? 1085 : 915) / 12000; if (ph > 6.28318531f) ph -= 6.28318531f; }   /* USB: mark the higher */
    TONE(1, 12000)
    for (; *t; t++) { const unsigned c = (unsigned)(strchr(L, *t) - L); TONE(0, 264) for (int b = 0; b < 5; b++) { TONE(c >> b & 1, 264) } TONE(1, 396) }
}
static void hear(int k, size_t from, size_t to) { for (size_t i = from; i + 8 <= to; i += 8) { float x[8]; for (int j = 0; j < 8; j++) x[j] = buf[i + (size_t)j] + noise(); if (++at % 15u == 0u) ts.sysclock++; if (k) Pmr171TextRx_Psk(x, 8); else Pmr171TextRx_Rtty(x, 8); } }
int main(void)
{
    static const char *const T[2] = { "THE QUICK BROWN FOX JUMPS OVER", "the quick brown fox jumps over" }, *const U[2] = { "PACK MY BOX", "pack my box" };
    for (int k = 0; k < 2; k++) for (int how = 0; how < 3; how++) {
        len = 0; quiet(12000); if (k) psk(T[k]); else rtty(T[k]);
        const size_t cut = len - (how ? 0 : 30000); if (how) quiet(9600); const size_t a = len;   /* 0.8 s of noise: some of it waits */
        quiet(12000); if (k) psk(U[k]); else rtty(U[k]);
        quiet(48000);
        ngot = 0; got[0] = 0; hear(k, 0, how ? a : cut);
        if (how == 0) { Pmr171TextRx_End(); ts.sysclock += 500; }                                 /* a transmission of 5 s */
        if (how == 1) ts.sysclock += 3000;                        /* a voice mode for 30 s */
        if (how == 2) df.tune_new += 1000;
        const size_t was = ngot; printf("%s, %s: <%s>", k ? "PSK31" : "RTTY", how == 0 ? "TX" : how == 1 ? "another mode" : "the dial", got);
        hear(k, a, len); printf(" then <%s>\n", got + was);
        const char *u = strstr(got + was, U[k]);
        CHECK(u != NULL, "the next station is not read"); CHECK(u && u - (got + was) <= (how == 2 ? 4 : 1), "%d characters before it", u ? (int)(u - (got + was)) : -1);
        CHECK(how == 2 ? strstr(got, T[k]) != NULL : strstr(got, k ? "the quick brow" : "THE QUICK BRO") != NULL, "the first station's text");   /* the last second's, when the mode is left, is lost */
    }
    printf("test_textglue: %d failed\n", fails);
    return fails != 0;
}
