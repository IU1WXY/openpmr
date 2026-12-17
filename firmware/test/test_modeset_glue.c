/* sideband-free round 6 (#72, the 16 Dec review): the real Pmr171ModeKey_Set (pmr171_modekey_glue.c) with the
 * real dial table (uimodes.c), and the channel list's set_mode (pmr171_chanui_glue.c), cut out by the Makefile.
 * Only the user's pick changes a sideband: never UHSDR's side by frequency. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "uikeys.h"
#include "uimodes.h"
#include "sbflip.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

enum { DEMOD_USB = 1, DEMOD_LSB, DEMOD_CW, DEMOD_AM, DEMOD_FM, DEMOD_DIGI, DEMOD_SAM };
enum { DigitalMode_None = 0, DigitalMode_RTTY = 1, DigitalMode_BPSK = 2 };
enum { TRX_MODE_RX = 0, TRX_MODE_TX = 1 };
static struct { uint8_t dmod_mode, digi_lsb, digital_mode, tune, txrx_mode; bool cw_lsb; } ts;
static struct { uint32_t tune_new; } df;
static uint8_t sb_mem[UK_MODES];
static uint8_t last_ft = 1, last_js = 3;
static uint32_t dial_mem[UM_DIAL_ROWS];
static uint16_t pmr171_dial_keep[UM_DIAL_KEEP_IDS];
static uint8_t dial_restored;
static uint8_t pmr171_ft8_mode, pmr171_decoder, pmr171_region;
static uint32_t filter_hz;
static void set_filter(uint32_t hz) { filter_hz = hz; }
static void UiDriver_SetDemodMode(uint8_t d) { ts.dmod_mode = d; }
static void UiDriver_FrequencyUpdateLOandDisplay(bool full) { (void)full; }
static void Pmr171Ft8_SetMode(uint8_t v) { pmr171_ft8_mode = v; }
/* UHSDR's DIGI enable: under the LSB/USB auto-select it sets ts.digi_lsb by the frequency, LSB below 10 MHz */
static int RadioManagement_IsApplicableDemodMode(uint8_t d)
{
    if (d == DEMOD_DIGI) ts.digi_lsb = df.tune_new < 10000000u;
    return 1;
}
static void RadioManagement_SetDemodMode(uint8_t d) { ts.dmod_mode = d; }
static int sb_now(unsigned h);

#include MKG_FN
#include CHUIG_FN

static void reset(uint8_t region, uint32_t hz)
{
    for (unsigned i = 0; i < UK_MODES; i++) sb_mem[i] = 0;
    for (unsigned i = 0; i < UM_DIAL_ROWS; i++) dial_mem[i] = 0;
    for (unsigned i = 0; i < UM_DIAL_KEEP_IDS; i++) pmr171_dial_keep[i] = 0;
    dial_restored = 1;
    pmr171_ft8_mode = pmr171_decoder = 0;
    pmr171_region = region;
    ts.dmod_mode = DEMOD_USB; ts.digi_lsb = 0; ts.digital_mode = DigitalMode_None; ts.cw_lsb = false;
    ts.tune = 0; ts.txrx_mode = TRX_MODE_RX;
    df.tune_new = hz;
}

int main(void)
{
    /* point 1, the 80 m and 40 m SSTV dials (3845, 3735, 7171 kHz; the table says LSB): what the branch does now,
     * USB until the user's first pick. Master gives LSB. Which one is right waits on the owner (#72). */
    const struct { uint8_t rg; uint32_t from, dial; } lo[] = {
        { UM_RG_ITU2, 3800000u, 3845000u }, { UM_RG_ITU1, 3700000u, 3735000u }, { UM_RG_ITU2, 7100000u, 7171000u } };
    for (unsigned i = 0; i < sizeof lo / sizeof lo[0]; i++) {
        reset(lo[i].rg, lo[i].from);
        CHECK(Pmr171ModeKey_Set(UK_MD_SSTV) == 1);
        CHECK(df.tune_new == lo[i].dial && ts.dmod_mode == DEMOD_USB);
        CHECK(Pmr171ModeKey_Now() == UK_MD_SSTV);
    }

    /* point 1, 20 m SSTV after an LSB pick: SSTV isn't mirrored, so its table dial stays put (no 3 kHz move) */
    reset(UM_RG_ITU2, 3800000u);
    CHECK(Pmr171ModeKey_Set(UK_MD_SSTV) == 1);
    CHECK(Pmr171ModeKey_Set(UK_MD_LSB) == 1 && ts.dmod_mode == DEMOD_LSB && df.tune_new == 3845000u);   /* the pick */
    CHECK(Pmr171ModeKey_Set(UK_MD_FM) == 1 && ts.dmod_mode == DEMOD_FM);
    df.tune_new = 14100000u;
    CHECK(Pmr171ModeKey_Set(UK_MD_SSTV) == 1);
    CHECK(df.tune_new == 14230000u && ts.dmod_mode == DEMOD_LSB);
    /* and on 80 m the pick holds too, at the table's dial */
    CHECK(Pmr171ModeKey_Set(UK_MD_FM) == 1);
    df.tune_new = 3600000u;
    CHECK(Pmr171ModeKey_Set(UK_MD_SSTV) == 1 && ts.dmod_mode == DEMOD_LSB && df.tune_new == 3845000u);

    /* a mirrored mode (FT8) still moves up 3 kHz on LSB, so the passband holds the same signals (sbflip.h) */
    reset(UM_RG_ITU2, 14000000u);
    const um_dial_t ft = um_dial_start(UK_MD_FT8, UM_RG_ITU2, 14000000u, NULL);
    CHECK(ft.hz != 0 && ft.sb == UM_SB_USB);
    CHECK(Pmr171ModeKey_Set(UK_MD_FT8) == 1 && df.tune_new == ft.hz && ts.dmod_mode == DEMOD_USB);
    CHECK(Pmr171ModeKey_Set(UK_MD_LSB) == 1 && ts.dmod_mode == DEMOD_LSB);
    CHECK(Pmr171ModeKey_Set(UK_MD_FM) == 1);
    df.tune_new = 14000000u;
    for (unsigned i = 0; i < UM_DIAL_ROWS; i++) dial_mem[i] = 0;
    CHECK(Pmr171ModeKey_Set(UK_MD_FT8) == 1 && df.tune_new == ft.hz + SBF_SPAN_HZ && ts.dmod_mode == DEMOD_LSB);

    /* RTTY through the real Set at 7.085 MHz: USB until a pick, never the side by frequency */
    reset(UM_RG_ITU2, 7085000u);
    ts.digi_lsb = 1;
    CHECK(Pmr171ModeKey_Set(UK_MD_RTTY) == 1 && ts.dmod_mode == DEMOD_DIGI && ts.digital_mode == DigitalMode_RTTY);
    CHECK(ts.digi_lsb == 0 && Pmr171ModeKey_Now() == UK_MD_RTTY);

    /* point 2: leaving the channel list (set_mode) with RTTY on USB at 7.085 MHz under the auto-select keeps USB,
     * and the user's pick stays USB */
    CHECK(Pmr171ModeKey_Now() == UK_MD_RTTY && sb_mem[UK_MD_RTTY] == 1u);
    set_mode(DEMOD_DIGI, false);
    CHECK(ts.digi_lsb == 0 && ts.dmod_mode == DEMOD_DIGI);
    CHECK(Pmr171ModeKey_Now() == UK_MD_RTTY && sb_mem[UK_MD_RTTY] == 1u);
    /* a user's LSB pick survives it too (the auto side would be USB above 10 MHz) */
    CHECK(Pmr171ModeKey_Set(UK_MD_LSB) == 1 && ts.digi_lsb == 1);
    df.tune_new = 14085000u;
    set_mode(DEMOD_DIGI, false);
    CHECK(ts.digi_lsb == 1 && Pmr171ModeKey_Now() == UK_MD_RTTY && sb_mem[UK_MD_RTTY] == 2u);
    /* PSK the same */
    ts.digital_mode = DigitalMode_BPSK; ts.digi_lsb = 0; df.tune_new = 7040000u;
    set_mode(DEMOD_DIGI, false);
    CHECK(ts.digi_lsb == 0);
    /* set_mode from DIGI to USB: the mode changes, the DIGI side is left alone */
    ts.digi_lsb = 0; df.tune_new = 7040000u;
    set_mode(DEMOD_USB, false);
    CHECK(ts.dmod_mode == DEMOD_USB && ts.digi_lsb == 0);

    /* refused while sending or tuning */
    reset(UM_RG_ITU2, 14100000u);
    ts.txrx_mode = TRX_MODE_TX; CHECK(Pmr171ModeKey_Set(UK_MD_SSTV) == 0 && df.tune_new == 14100000u);
    ts.txrx_mode = TRX_MODE_RX; ts.tune = 1; CHECK(Pmr171ModeKey_Set(UK_MD_SSTV) == 0 && df.tune_new == 14100000u);

    printf("test_modeset_glue: %s (%d failed)\n", fails ? "FAIL" : "ok", fails);
    return fails != 0;
}
