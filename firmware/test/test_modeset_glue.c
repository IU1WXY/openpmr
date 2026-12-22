/* sideband-free round 6 (#72, the 16 Dec review): the real Pmr171ModeKey_Set (pmr171_modekey_glue.c) with the
 * real dial table (uimodes.c), and the channel list's set_mode (pmr171_chanui_glue.c), cut out by the Makefile.
 * Only the user's pick changes a sideband: never UHSDR's side by frequency. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "uikeys.h"
#include "uimodes.h"
#include "sbflip.h"
#include "cat_proto.h"   /* sb-digi: CAT_M_DIGI, a channel record's mode (set_cat_mode) */

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

#define PMR171_BOARD 1   /* the PMR-171 image's side of UHSDR's #ifdefs */
/* UHSDR's own values (uhsdr_board.h): the MODE key steps through them in this order */
enum { DEMOD_USB = 0, DEMOD_LSB, DEMOD_CW, DEMOD_AM, DEMOD_SAM, DEMOD_FM, DEMOD_DIGI, DEMOD_NUM_MODE };
#define DEMOD_MAX_MODE (DEMOD_NUM_MODE - 1)
#define DEMOD_AM_DISABLE 0x0001
#define DEMOD_CW_DISABLE 0x0002
#define DEMOD_DIGI_DISABLE 0x0004
#define FLAGS1_SAM_ENABLE 0x0001
#define FLAGS2_FM_MODE_ENABLE 0x0001
#define FREQ_IQ_CONV_MODE_OFF 0
#define BAND_MODE_10 9
#define VFO_MEM_MODE_VFO_B 0x80
#define MAX_BANDS 2
/* UHSDR's (ui_configuration.h, radio_management.h): its own LSB/USB auto-select, for the real one below */
#define AUTO_LSB_USB_ON 1
#define AUTO_LSB_USB_60M 2
#define USB_FREQ_THRESHOLD (10000000)
#define BAND_MODE_60 1
enum { VFO_A = 0, VFO_B = 1 };
enum { DigitalMode_None = 0, DigitalMode_RTTY = 1, DigitalMode_BPSK = 2 };
enum { TRX_MODE_RX = 0, TRX_MODE_TX = 1 };
typedef struct { uint8_t band_mode; } BandInfo;
static const BandInfo bands[2] = { { 0 }, { 1 } };
static struct { uint8_t dmod_mode, digi_lsb, digital_mode, tune, txrx_mode, lsb_usb_auto_select, iq_freq_mode, vfo_mem_mode;
                uint16_t demod_mode_disable; uint8_t cat_band_index; uint32_t flags1, flags2; bool cw_lsb; const BandInfo *band; } ts;
static struct { uint32_t tune_new, tune_old; } df;
static struct { struct { uint32_t dial_value; uint16_t decod_mode, digital_mode; } band[2]; } vfo[2];
static struct { uint8_t first_time; } nr_params;
static uint8_t sb_mem[UK_MODES];
static uint8_t sb_auto = UK_MODES, sb_auto_lsb;   /* #72: SSTV's start side, not a pick */
static uint16_t pmr171_sb_keep[UK_SB_KEEP_IDS];   /* sb-poweroff: the picks saved with the settings */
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
/* UHSDR's side by frequency, which its DIGI enable used under the LSB/USB auto-select: LSB below 10 MHz */
/* sideband-auto-2: the band list for band_to and UHSDR's auto-select: below 10 MHz band 0, else band 1 */
static const BandInfo *RadioManagement_GetBand(uint32_t hz) { return &bands[hz < 10000000u ? 0 : 1]; }
static const BandInfo *band_file(uint32_t hz) { return RadioManagement_GetBand(hz); }
static bool RadioManagement_IsGenericBand(const BandInfo *b) { (void)b; return false; }
static uint8_t Pmr171UiKeys_BandMode(uint32_t hz) { (void)hz; return DEMOD_USB; }
static void tune_to(uint64_t hz) { df.tune_new = (uint32_t)hz; }
static uk_state_t st = { .lo = 100000u, .hi = 500000000u };
static bool ready = true;
uint32_t Pmr171ModeKey_SsbSide(uint32_t hz);
uint16_t Pmr171ModeKey_SideAt(unsigned h, uint16_t dm, uint32_t hz);
uint16_t Pmr171ModeKey_BandDemod(uint16_t dm, uint32_t hz);
uint16_t Pmr171ModeKey_BandSide(unsigned h, uint16_t dm, uint32_t hz);   /* ssb-band-side */
uint16_t Pmr171ModeKey_BandNew(uint16_t dm, uint32_t hz);
static void RadioManagement_SetDemodMode(uint8_t d) { ts.dmod_mode = d; }
static bool is_vfo_b(void) { return (ts.vfo_mem_mode & VFO_MEM_MODE_VFO_B) != 0; }
typedef uint8_t vfo_name_t;
static vfo_name_t get_active_vfo(void) { return is_vfo_b() ? VFO_B : VFO_A; }
/* the next three: UHSDR's digital mode box uses them off the PMR-171 only (the side it came from) */
__attribute__((unused)) static bool is_ssb(uint8_t d) { return d == DEMOD_LSB || d == DEMOD_USB; }
__attribute__((unused)) static bool RadioManagement_LSBActive(uint8_t d) { return d == DEMOD_LSB; }
static uint32_t RadioManagement_NextAlternativeDemodMode(uint32_t d) { return d; }
static void RadioManagement_MuteTemporarilyRxAudio(void) { }
static const BandInfo *RadioManagement_GetBandInfo(uint8_t i) { return &bands[i]; }
static void UiDriver_UpdateDisplayAfterParamChange(void) { }
__attribute__((unused)) static void UiDriver_UpdateDemodSpecificDisplayAfterParamChange(void) { }
static void UiVk_Redraw(void) { }
static int sb_now(unsigned h);
void Pmr171ModeKey_DigiStart(void);
int Pmr171ModeKey_CwLsb(void);
bool RadioManagement_IsApplicableDemodMode(uint32_t demod_mode);

#include RM_FN
#include MKG_FN
#include CHUIG_FN
#include UID_FN
#include UKG_FN

static void reset(uint8_t region, uint32_t hz)
{
    for (unsigned i = 0; i < UK_MODES; i++) sb_mem[i] = 0;
    sb_auto = UK_MODES;
    for (unsigned i = 0; i < UM_DIAL_ROWS; i++) dial_mem[i] = 0;
    for (unsigned i = 0; i < UM_DIAL_KEEP_IDS; i++) pmr171_dial_keep[i] = 0;
    dial_restored = 1;
    pmr171_ft8_mode = pmr171_decoder = 0;
    pmr171_region = region;
    ts.dmod_mode = DEMOD_USB; ts.digi_lsb = 0; ts.digital_mode = DigitalMode_None; ts.cw_lsb = false;
    ts.tune = 0; ts.txrx_mode = TRX_MODE_RX;
    ts.lsb_usb_auto_select = 1; ts.demod_mode_disable = 0; ts.flags1 = ts.flags2 = 0; ts.iq_freq_mode = 1;
    ts.vfo_mem_mode = 0; ts.band = &bands[0]; ts.cat_band_index = 255;
    df.tune_new = df.tune_old = hz;
}

int main(void)
{
    /* point 1, the 80 m and 40 m SSTV dials (3845, 3735, 7171 kHz; the table says LSB): the owner's rule (#72,
     * 17 Dec 2026): SSTV starts there on the table's LSB until the user's first pick, USB everywhere else. The
     * table's LSB isn't a pick: back on 20 m SSTV starts on USB, and on the low dial on LSB again */
    const struct { uint8_t rg; uint32_t from, dial; } lo[] = {
        { UM_RG_ITU2, 3800000u, 3845000u }, { UM_RG_ITU1, 3700000u, 3735000u }, { UM_RG_ITU2, 7100000u, 7171000u } };
    for (unsigned i = 0; i < sizeof lo / sizeof lo[0]; i++) {
        reset(lo[i].rg, lo[i].from);
        CHECK(Pmr171ModeKey_Set(UK_MD_SSTV) == 1);
        CHECK(df.tune_new == lo[i].dial && ts.dmod_mode == DEMOD_LSB);
        CHECK(Pmr171ModeKey_Now() == UK_MD_SSTV && sb_mem[UK_MD_SSTV] == 0);
        CHECK(Pmr171ModeKey_Set(UK_MD_FM) == 1 && ts.dmod_mode == DEMOD_FM && sb_mem[UK_MD_SSTV] == 0);
        df.tune_new = 14100000u;
        CHECK(Pmr171ModeKey_Set(UK_MD_SSTV) == 1 && ts.dmod_mode == DEMOD_USB && df.tune_new != lo[i].dial);
        CHECK(Pmr171ModeKey_Set(UK_MD_FM) == 1);
        df.tune_new = lo[i].from;
        CHECK(Pmr171ModeKey_Set(UK_MD_SSTV) == 1 && ts.dmod_mode == DEMOD_LSB && df.tune_new == lo[i].dial);
    }

    /* the user's later USB pick at those dials is kept: the flip, then leaving and coming back to the same dial */
    for (unsigned i = 0; i < sizeof lo / sizeof lo[0]; i++) {
        reset(lo[i].rg, lo[i].from);
        CHECK(Pmr171ModeKey_Set(UK_MD_SSTV) == 1 && ts.dmod_mode == DEMOD_LSB);
        CHECK(Pmr171ModeKey_Set(UK_MD_USB) == 1 && ts.dmod_mode == DEMOD_USB && df.tune_new == lo[i].dial);
        CHECK(Pmr171ModeKey_Now() == UK_MD_SSTV && ts.dmod_mode == DEMOD_USB);
        CHECK(Pmr171ModeKey_Set(UK_MD_FM) == 1);
        df.tune_new = lo[i].from;
        CHECK(Pmr171ModeKey_Set(UK_MD_SSTV) == 1 && ts.dmod_mode == DEMOD_USB && df.tune_new == lo[i].dial);
    }
    /* and a USB flip by another way in (CAT, UHSDR's menu: the demod changed under it) is a pick too */
    reset(UM_RG_ITU2, 3800000u);
    CHECK(Pmr171ModeKey_Set(UK_MD_SSTV) == 1 && ts.dmod_mode == DEMOD_LSB);
    ts.dmod_mode = DEMOD_USB;
    CHECK(Pmr171ModeKey_Set(UK_MD_FM) == 1);
    df.tune_new = 3800000u;
    CHECK(Pmr171ModeKey_Set(UK_MD_SSTV) == 1 && ts.dmod_mode == DEMOD_USB && df.tune_new == 3845000u);

    /* point 1, 20 m SSTV after an LSB pick: SSTV isn't mirrored, so its table dial stays put (no 3 kHz move) */
    reset(UM_RG_ITU2, 14100000u);
    CHECK(Pmr171ModeKey_Set(UK_MD_SSTV) == 1 && ts.dmod_mode == DEMOD_USB && df.tune_new == 14230000u);
    CHECK(Pmr171ModeKey_Set(UK_MD_LSB) == 1 && ts.dmod_mode == DEMOD_LSB && df.tune_new == 14230000u);   /* the pick */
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
     * and no pick is noted (sideband-auto: USB is the table's start side, not a pick) */
    CHECK(Pmr171ModeKey_Now() == UK_MD_RTTY && sb_mem[UK_MD_RTTY] == 0);
    set_mode(DEMOD_DIGI, false);
    CHECK(ts.digi_lsb == 0 && ts.dmod_mode == DEMOD_DIGI);
    CHECK(Pmr171ModeKey_Now() == UK_MD_RTTY && sb_mem[UK_MD_RTTY] == 0);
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
    /* (the auto-select off: under it UHSDR's real enable refuses USB below 10 MHz, its own setting's rule) */
    ts.digi_lsb = 0; df.tune_new = 7040000u; ts.lsb_usb_auto_select = 0;
    set_mode(DEMOD_USB, false);
    CHECK(ts.dmod_mode == DEMOD_USB && ts.digi_lsb == 0);

    /* round 7 (Aram's review of 109daec1, point 1): the MODE key's next mode, UHSDR's real one, stepping from FM
     * into RTTY at 7.085 MHz under the LSB/USB auto-select: USB until a pick, and that stays the pick */
    reset(UM_RG_ITU2, 7085000u);
    ts.dmod_mode = DEMOD_FM; ts.digital_mode = DigitalMode_RTTY;
    UiDriver_ChangeToNextDemodMode(0);
    CHECK(ts.dmod_mode == DEMOD_DIGI && ts.digi_lsb == 0);
    CHECK(Pmr171ModeKey_Now() == UK_MD_RTTY && sb_mem[UK_MD_RTTY] == 1u);
    /* the user's LSB pick above 10 MHz holds too (the side by frequency would be USB) */
    CHECK(Pmr171ModeKey_Set(UK_MD_LSB) == 1 && ts.digi_lsb == 1);
    df.tune_new = 14085000u; ts.dmod_mode = DEMOD_FM;
    UiDriver_ChangeToNextDemodMode(0);
    CHECK(ts.dmod_mode == DEMOD_DIGI && ts.digi_lsb == 1 && sb_mem[UK_MD_RTTY] == 2u);
    /* and the DIGI enable itself never moves the side, either way */
    ts.digi_lsb = 0; df.tune_new = 7085000u; CHECK(RadioManagement_IsApplicableDemodMode(DEMOD_DIGI) && ts.digi_lsb == 0);
    ts.digi_lsb = 1; df.tune_new = 14085000u; CHECK(RadioManagement_IsApplicableDemodMode(DEMOD_DIGI) && ts.digi_lsb == 1);

    /* point 3: RTTY on LSB (the user's pick) on A, PSK with no pick on B: the A/B swap gives PSK its own USB, and
     * back on A RTTY's LSB */
    reset(UM_RG_ITU2, 7085000u);
    CHECK(Pmr171ModeKey_Set(UK_MD_RTTY) == 1 && Pmr171ModeKey_Set(UK_MD_LSB) == 1 && ts.digi_lsb == 1);
    vfo[VFO_B].band[0].dial_value = 7040000u; vfo[VFO_B].band[0].decod_mode = DEMOD_DIGI;
    vfo[VFO_B].band[0].digital_mode = DigitalMode_BPSK;
    RadioManagement_ToggleVfoAB();
    CHECK(ts.dmod_mode == DEMOD_DIGI && ts.digital_mode == DigitalMode_BPSK && ts.digi_lsb == 0);
    CHECK(Pmr171ModeKey_Now() == UK_MD_PSK && sb_mem[UK_MD_PSK] == 0 && sb_mem[UK_MD_RTTY] == 2u);   /* sideband-auto: PSK's start isn't a pick */
    RadioManagement_ToggleVfoAB();
    CHECK(ts.digital_mode == DigitalMode_RTTY && ts.digi_lsb == 1 && Pmr171ModeKey_Now() == UK_MD_RTTY);
    /* a band change from RTTY on LSB to a band last left in PSK: PSK's own side */
    vfo[VFO_A].band[1].dial_value = 14070000u; vfo[VFO_A].band[1].decod_mode = DEMOD_DIGI;
    vfo[VFO_A].band[1].digital_mode = DigitalMode_BPSK;
    UiDriver_SelectBandMemory(VFO_A, 1);
    CHECK(ts.digital_mode == DigitalMode_BPSK && ts.digi_lsb == 0 && ts.band == &bands[1]);
    CHECK(Pmr171ModeKey_Now() == UK_MD_PSK && sb_mem[UK_MD_RTTY] == 2u);
    /* UHSDR's digital mode box from LSB voice into RTTY: RTTY's pick (LSB), and into PSK from LSB: PSK's (USB) */
    ts.dmod_mode = DEMOD_LSB; ts.digital_mode = DigitalMode_RTTY; ts.digi_lsb = 0;
    UiDriver_ToggleDigitalMode();
    CHECK(ts.dmod_mode == DEMOD_DIGI && ts.digi_lsb == 1);
    ts.dmod_mode = DEMOD_LSB; ts.digital_mode = DigitalMode_BPSK; ts.digi_lsb = 1;
    UiDriver_ToggleDigitalMode();
    CHECK(ts.dmod_mode == DEMOD_DIGI && ts.digi_lsb == 0);

    /* refused while sending or tuning */
    reset(UM_RG_ITU2, 14100000u);
    ts.txrx_mode = TRX_MODE_TX; CHECK(Pmr171ModeKey_Set(UK_MD_SSTV) == 0 && df.tune_new == 14100000u);
    ts.txrx_mode = TRX_MODE_RX; ts.tune = 1; CHECK(Pmr171ModeKey_Set(UK_MD_SSTV) == 0 && df.tune_new == 14100000u);

    /* sb-digi round 2: a band move (band_to) that keeps plain DIGI starts it on DIGI's own pick, not the side the new
     * band's memory left (RTTY's LSB here, or a stale one), and notes no new pick */
    reset(UM_RG_ITU2, 7085000u);
    CHECK(Pmr171ModeKey_Set(UK_MD_RTTY) == 1 && Pmr171ModeKey_Set(UK_MD_LSB) == 1 && ts.digi_lsb == 1);   /* RTTY on LSB */
    ts.dmod_mode = DEMOD_DIGI; ts.digital_mode = DigitalMode_None; ts.digi_lsb = 0;
    CHECK(Pmr171ModeKey_Now() == UK_MD_DIGI && sb_mem[UK_MD_DIGI] == 1u);                     /* plain DIGI on USB */
    {
        vfo[VFO_A].band[1].dial_value = 14080000u; vfo[VFO_A].band[1].decod_mode = DEMOD_DIGI;
        vfo[VFO_A].band[1].digital_mode = DigitalMode_RTTY;                                    /* left in RTTY */
        const uk_modes_t now = { ts.dmod_mode, ts.digital_mode };
        UiDriver_SelectBandMemory(VFO_A, 1);
        CHECK(ts.digital_mode == DigitalMode_RTTY && ts.digi_lsb == 1);                        /* RTTY's own LSB */
        band_modes(uk_move_modes(1, now, (uk_modes_t){ ts.dmod_mode, ts.digital_mode }), true, false);   /* a jump */
        CHECK(ts.dmod_mode == DEMOD_DIGI && ts.digital_mode == DigitalMode_None && ts.digi_lsb == 0);
        CHECK(sb_mem[UK_MD_DIGI] == 1u && sb_mem[UK_MD_RTTY] == 2u && Pmr171ModeKey_Now() == UK_MD_DIGI);
        ts.digi_lsb = 1; CHECK(Pmr171ModeKey_Now() == UK_MD_DIGI && sb_mem[UK_MD_DIGI] == 2u);   /* DIGI on LSB */
        vfo[VFO_A].band[0].dial_value = 7074000u; vfo[VFO_A].band[0].decod_mode = DEMOD_USB;
        vfo[VFO_A].band[0].digital_mode = DigitalMode_None;                                    /* left in USB */
        const uk_modes_t now2 = { ts.dmod_mode, ts.digital_mode };
        UiDriver_SelectBandMemory(VFO_A, 0);
        CHECK(ts.dmod_mode == DEMOD_LSB);   /* ssb-band-side: the band memory's voice USB on 40 m's side, LSB */
        ts.digi_lsb = 0;                                                                       /* a stale USB */
        band_modes(uk_move_modes(1, now2, (uk_modes_t){ ts.dmod_mode, ts.digital_mode }), true, false);
        CHECK(ts.dmod_mode == DEMOD_DIGI && ts.digi_lsb == 1 && sb_mem[UK_MD_DIGI] == 2u);     /* DIGI's LSB kept */
    }
    /* sb-digi round 3 (Aram's review of #206): recalling a channel stored as DIGI (set_cat_mode) starts plain DIGI on
     * its own pick, not the side RTTY left in ts.digi_lsb, and the next look saves no pick the user never made */
    reset(UM_RG_ITU2, 7085000u);
    CHECK(Pmr171ModeKey_Set(UK_MD_RTTY) == 1 && Pmr171ModeKey_Set(UK_MD_LSB) == 1 && ts.digi_lsb == 1);   /* RTTY on LSB */
    ts.dmod_mode = DEMOD_USB; ts.digital_mode = DigitalMode_None;                                 /* then USB; the flag stays 1 */
    set_cat_mode(CAT_M_DIGI);
    CHECK(ts.dmod_mode == DEMOD_DIGI && ts.digital_mode == DigitalMode_None && ts.digi_lsb == 0);   /* DIGI's own USB */
    CHECK(Pmr171ModeKey_Now() == UK_MD_DIGI && sb_mem[UK_MD_DIGI] != 2u && sb_mem[UK_MD_RTTY] == 2u);
    sb_mem[UK_MD_DIGI] = 2u; ts.dmod_mode = DEMOD_USB; ts.digi_lsb = 0;                          /* DIGI's own LSB */
    set_cat_mode(CAT_M_DIGI); CHECK(ts.dmod_mode == DEMOD_DIGI && ts.digi_lsb == 1);
    ts.digital_mode = DigitalMode_RTTY; ts.digi_lsb = 0;                                         /* in RTTY already: kept */
    set_cat_mode(CAT_M_DIGI); CHECK(ts.digital_mode == DigitalMode_RTTY && ts.digi_lsb == 0);
    /* sideband-auto: a band change in SSTV or FT8 lands on the mode's side for the new band (uk_sb_rows), not the
     * band memory's SSB side, and that start isn't a pick; the user's pick wins; plain SSB keeps the band memory's */
    reset(UM_RG_ITU2, 14100000u);
    CHECK(Pmr171ModeKey_Set(UK_MD_SSTV) == 1 && ts.dmod_mode == DEMOD_USB);
    CHECK(Pmr171ModeKey_BandDemod(DEMOD_USB, 3845000u) == DEMOD_LSB && sb_mem[UK_MD_SSTV] == 0);
    ts.dmod_mode = DEMOD_LSB; df.tune_new = 3845000u;
    CHECK(Pmr171ModeKey_Now() == UK_MD_SSTV && sb_mem[UK_MD_SSTV] == 0);
    CHECK(Pmr171ModeKey_BandDemod(DEMOD_LSB, 14230000u) == DEMOD_USB && sb_mem[UK_MD_SSTV] == 0);
    ts.dmod_mode = DEMOD_USB; df.tune_new = 14230000u;
    CHECK(Pmr171ModeKey_Set(UK_MD_LSB) == 1 && ts.dmod_mode == DEMOD_LSB && sb_mem[UK_MD_SSTV] == 2u);   /* the user's flip */
    CHECK(Pmr171ModeKey_BandDemod(DEMOD_USB, 21340000u) == DEMOD_LSB);   /* kept on 15 m */
    reset(UM_RG_ITU2, 14074000u);
    CHECK(Pmr171ModeKey_Set(UK_MD_FT8) == 1 && ts.dmod_mode == DEMOD_USB);
    CHECK(Pmr171ModeKey_BandDemod(DEMOD_LSB, 7074000u) == DEMOD_USB && sb_mem[UK_MD_FT8] == 0);
    CHECK(Pmr171ModeKey_BandDemod(DEMOD_AM, 7074000u) == DEMOD_AM);
    reset(UM_RG_ITU2, 14200000u);
    CHECK(Pmr171ModeKey_Set(UK_MD_USB) == 1 && Pmr171ModeKey_BandDemod(DEMOD_LSB, 7150000u) == DEMOD_LSB);

    /* sideband-auto-2 (review-239, finding 1): a frequency jump in SSTV across 10 MHz (keypad entry: band_to; CAT's
     * frequency set and the link's STATE_SET: Pmr171UiKeys_TuneBand) lands on the table's side for the new band, the
     * band memory's SSB side or not, and notes no pick; the user's pick then holds across jumps */
    reset(UM_RG_ITU2, 14100000u);
    ts.band = &bands[1];
    CHECK(Pmr171ModeKey_Set(UK_MD_SSTV) == 1 && ts.dmod_mode == DEMOD_USB && df.tune_new == 14230000u);
    vfo[VFO_A].band[0].dial_value = 7150000u; vfo[VFO_A].band[0].decod_mode = DEMOD_USB;
    vfo[VFO_A].band[0].digital_mode = DigitalMode_None;
    Pmr171UiKeys_TuneBand(3845000u);                                                            /* CAT, STATE_SET */
    CHECK(df.tune_new == 3845000u && ts.band == &bands[0] && ts.dmod_mode == DEMOD_LSB);
    CHECK(Pmr171ModeKey_Now() == UK_MD_SSTV && sb_mem[UK_MD_SSTV] == 0);
    vfo[VFO_A].band[1].decod_mode = DEMOD_LSB;                                                  /* 20 m left in LSB */
    band_to(14230000u, true);                                                                   /* keypad entry */
    CHECK(df.tune_new == 14230000u && ts.band == &bands[1] && ts.dmod_mode == DEMOD_USB);
    CHECK(Pmr171ModeKey_Now() == UK_MD_SSTV && sb_mem[UK_MD_SSTV] == 0);
    vfo[VFO_A].band[0].decod_mode = DEMOD_FM;                                                   /* 80 m left in FM */
    Pmr171UiKeys_TuneBand(3735000u);
    CHECK(df.tune_new == 3735000u && ts.dmod_mode == DEMOD_LSB);
    CHECK(Pmr171ModeKey_Now() == UK_MD_SSTV && sb_mem[UK_MD_SSTV] == 0);
    CHECK(Pmr171ModeKey_Set(UK_MD_USB) == 1 && ts.dmod_mode == DEMOD_USB && sb_mem[UK_MD_SSTV] == 1u);   /* the pick */
    Pmr171UiKeys_TuneBand(14230000u);
    CHECK(ts.dmod_mode == DEMOD_USB && Pmr171ModeKey_Now() == UK_MD_SSTV);
    Pmr171UiKeys_TuneBand(3845000u);
    CHECK(ts.dmod_mode == DEMOD_USB && Pmr171ModeKey_Now() == UK_MD_SSTV && sb_mem[UK_MD_SSTV] == 1u);
    /* ssb-band-side (the owner's yes to #239's question 2, 22 Dec 2026): voice SSB lands on the band's recommended
     * side (uk_sb_rows) on a band change and on a jump into another band (keypad, CAT, the link's STATE_SET), whatever
     * side it left or the band memory holds; a hand pick holds within its band until the band changes */
    reset(UM_RG_ITU2, 14200000u);
    ts.band = &bands[1];
    CHECK(Pmr171ModeKey_Set(UK_MD_USB) == 1);
    vfo[VFO_A].band[0].decod_mode = DEMOD_USB;                                                  /* 40 m left in USB */
    Pmr171UiKeys_TuneBand(7150000u);                                                            /* CAT, STATE_SET */
    CHECK(ts.band == &bands[0] && ts.dmod_mode == DEMOD_LSB && Pmr171ModeKey_Now() == UK_MD_LSB);
    CHECK(Pmr171ModeKey_Set(UK_MD_USB) == 1 && ts.dmod_mode == DEMOD_USB);                     /* the hand pick */
    band_to(7074000u, true);                                                                    /* keypad, same band */
    CHECK(df.tune_new == 7074000u && ts.dmod_mode == DEMOD_USB);
    Pmr171UiKeys_TuneBand(7200000u);
    CHECK(df.tune_new == 7200000u && ts.dmod_mode == DEMOD_USB && Pmr171ModeKey_Now() == UK_MD_USB);
    vfo[VFO_A].band[1].decod_mode = DEMOD_LSB;                                                  /* 20 m left in LSB */
    band_to(14200000u, true);                                                                   /* keypad, into 20 m */
    CHECK(ts.band == &bands[1] && ts.dmod_mode == DEMOD_USB && Pmr171ModeKey_Now() == UK_MD_USB);
    CHECK(Pmr171ModeKey_Set(UK_MD_LSB) == 1 && ts.dmod_mode == DEMOD_LSB);                     /* LSB picked on 20 m */
    band_to(7150000u, false);                                                                   /* the band list */
    CHECK(ts.band == &bands[0] && ts.dmod_mode == DEMOD_LSB);
    CHECK(vfo[VFO_A].band[1].decod_mode == DEMOD_LSB);                                          /* 20 m's memory: the pick */
    UiDriver_SelectBandMemory(VFO_A, 1);                                                        /* a band key */
    CHECK(ts.band == &bands[1] && ts.dmod_mode == DEMOD_USB);
    ts.dmod_mode = DEMOD_LSB; vfo[VFO_A].band[1].decod_mode = DEMOD_LSB;                        /* picked again */
    UiDriver_SelectBandMemory(VFO_A, 1);                                                        /* the band in use */
    CHECK(ts.dmod_mode == DEMOD_LSB);
    vfo[VFO_B].band[1].dial_value = 14250000u; vfo[VFO_B].band[1].decod_mode = DEMOD_LSB;
    vfo[VFO_B].band[1].digital_mode = DigitalMode_None;
    df.tune_old = df.tune_new;
    RadioManagement_ToggleVfoAB();                                                              /* A/B: same band */
    CHECK(df.tune_new == 14250000u && ts.dmod_mode == DEMOD_LSB);
    /* digital modes keep #239's rule: FT8's LSB pick across a band change; CW stays CW */
    reset(UM_RG_ITU2, 14074000u);
    ts.band = &bands[1];
    CHECK(Pmr171ModeKey_Set(UK_MD_FT8) == 1 && Pmr171ModeKey_Set(UK_MD_LSB) == 1 && ts.dmod_mode == DEMOD_LSB);
    vfo[VFO_A].band[0].dial_value = 7074000u; vfo[VFO_A].band[0].decod_mode = DEMOD_USB;
    vfo[VFO_A].band[0].digital_mode = DigitalMode_None;
    UiDriver_SelectBandMemory(VFO_A, 0);
    CHECK(ts.dmod_mode == DEMOD_LSB && Pmr171ModeKey_Now() == UK_MD_FT8 && sb_mem[UK_MD_FT8] == 2u);
    reset(UM_RG_ITU2, 14200000u);
    ts.band = &bands[1];
    CHECK(Pmr171ModeKey_Set(UK_MD_CW) == 1 && ts.dmod_mode == DEMOD_CW);
    band_to(7030000u, true);
    CHECK(ts.dmod_mode == DEMOD_CW && !ts.cw_lsb);

    /* finding 2: the A/B swap in FT8 to a VFO B last left in LSB: FT8's own USB, no pick; the user's LSB pick holds;
     * SSTV from 20 m to a VFO B dial on 80 m left in USB: the table's LSB, no pick */
    reset(UM_RG_ITU2, 14074000u);
    CHECK(Pmr171ModeKey_Set(UK_MD_FT8) == 1 && ts.dmod_mode == DEMOD_USB);
    vfo[VFO_B].band[0].dial_value = 14200000u; vfo[VFO_B].band[0].decod_mode = DEMOD_LSB;
    vfo[VFO_B].band[0].digital_mode = DigitalMode_None;
    df.tune_old = df.tune_new;
    RadioManagement_ToggleVfoAB();
    CHECK(df.tune_new == 14200000u && ts.dmod_mode == DEMOD_USB);
    CHECK(Pmr171ModeKey_Now() == UK_MD_FT8 && sb_mem[UK_MD_FT8] == 0);
    CHECK(Pmr171ModeKey_Set(UK_MD_LSB) == 1 && ts.dmod_mode == DEMOD_LSB && sb_mem[UK_MD_FT8] == 2u);   /* the pick */
    vfo[VFO_A].band[0].decod_mode = DEMOD_USB;
    df.tune_old = df.tune_new;
    RadioManagement_ToggleVfoAB();
    CHECK(ts.dmod_mode == DEMOD_LSB && Pmr171ModeKey_Now() == UK_MD_FT8 && sb_mem[UK_MD_FT8] == 2u);
    reset(UM_RG_ITU2, 14100000u);
    CHECK(Pmr171ModeKey_Set(UK_MD_SSTV) == 1 && ts.dmod_mode == DEMOD_USB);
    vfo[VFO_B].band[0].dial_value = 3845000u; vfo[VFO_B].band[0].decod_mode = DEMOD_USB;
    df.tune_old = df.tune_new;
    RadioManagement_ToggleVfoAB();
    CHECK(df.tune_new == 3845000u && ts.dmod_mode == DEMOD_LSB);
    CHECK(Pmr171ModeKey_Now() == UK_MD_SSTV && sb_mem[UK_MD_SSTV] == 0);

    /* finding 3: UHSDR's LSB/USB auto-select takes the table's side, 60 m USB under "ON" and "60M" alike, and a
     * channel's stored side (set_mode) stands against it */
    reset(UM_RG_ITU2, 5357000u);
    for (uint8_t a = AUTO_LSB_USB_ON; a <= AUTO_LSB_USB_60M; a++) {
        ts.lsb_usb_auto_select = a;
        CHECK(RadioManagement_SSB_AutoSideBand(5357000u) == DEMOD_USB);
        CHECK(RadioManagement_SSB_AutoSideBand(7150000u) == DEMOD_LSB);
        CHECK(RadioManagement_SSB_AutoSideBand(14200000u) == DEMOD_USB);
    }
    ts.lsb_usb_auto_select = AUTO_LSB_USB_60M; ts.dmod_mode = DEMOD_LSB; df.tune_new = 7150000u;
    set_mode(DEMOD_USB, false);
    CHECK(ts.dmod_mode == DEMOD_USB);
    df.tune_new = 14200000u;
    set_mode(DEMOD_LSB, false);
    CHECK(ts.dmod_mode == DEMOD_LSB);

    printf("test_modeset_glue: %s (%d failed)\n", fails ? "FAIL" : "ok", fails);
    return fails != 0;
}
