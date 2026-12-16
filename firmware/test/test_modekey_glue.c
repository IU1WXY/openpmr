/* sideband-free part 3: the MODE key glue's side functions (sb_now, sb_start, sb_set; pmr171_modekey_glue.c,
 * cut out by the Makefile). RTTY, PSK and CW start on USB until the user first picks a side (CLAUDE.md: "USB is
 * their default"), then on the last pick; a flip writes the side where UHSDR keeps it and sets the demod. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "uikeys.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

enum { DEMOD_USB = 1, DEMOD_LSB, DEMOD_CW, DEMOD_AM, DEMOD_FM, DEMOD_DIGI };
static struct { uint8_t dmod_mode, digi_lsb; bool cw_lsb; } ts;
static uint8_t sb_mem[UK_MODES];

#include MKG_FN

int main(void)
{
    /* the default: UHSDR's side by frequency was LSB (7 MHz); no pick yet: USB */
    ts.digi_lsb = 1; sb_start(UK_MD_RTTY); CHECK(ts.digi_lsb == 0);
    ts.digi_lsb = 1; sb_start(UK_MD_PSK);  CHECK(ts.digi_lsb == 0);
    ts.cw_lsb = true; sb_start(UK_MD_CW);  CHECK(!ts.cw_lsb);
    /* after a pick of LSB, LSB; a pick of USB, USB */
    uk_sb_note(sb_mem, UK_MD_RTTY, 1); ts.digi_lsb = 0; sb_start(UK_MD_RTTY); CHECK(ts.digi_lsb == 1);
    ts.digi_lsb = 1; sb_start(UK_MD_PSK); CHECK(ts.digi_lsb == 0);   /* PSK's own pick, not RTTY's */
    uk_sb_note(sb_mem, UK_MD_CW, 1); ts.cw_lsb = false; sb_start(UK_MD_CW); CHECK(ts.cw_lsb);
    uk_sb_note(sb_mem, UK_MD_CW, 0); ts.cw_lsb = true; sb_start(UK_MD_CW); CHECK(!ts.cw_lsb);
    /* modes with no side, or kept in the demod, leave both flags */
    const unsigned other[] = { UK_MD_FM, UK_MD_AM, UK_MD_USB, UK_MD_FT8, UK_MD_APRS };
    for (unsigned i = 0; i < sizeof other / sizeof other[0]; i++) {
        ts.digi_lsb = 1; ts.cw_lsb = true; sb_start(other[i]); CHECK(ts.digi_lsb == 1 && ts.cw_lsb);
    }
    /* sb_now: the side each mode keeps, read where it lives; -1 when the demod isn't that mode's */
    ts.dmod_mode = DEMOD_DIGI; ts.digi_lsb = 1; CHECK(sb_now(UK_MD_RTTY) == 1 && sb_now(UK_MD_PSK) == 1);
    ts.digi_lsb = 0; CHECK(sb_now(UK_MD_RTTY) == 0);
    ts.dmod_mode = DEMOD_USB; CHECK(sb_now(UK_MD_RTTY) == -1 && sb_now(UK_MD_CW) == -1 && sb_now(UK_MD_FT8) == 0);
    ts.dmod_mode = DEMOD_LSB; CHECK(sb_now(UK_MD_FT8) == 1 && sb_now(UK_MD_SSTV) == 1 && sb_now(UK_MD_NAVTEX) == 1);
    ts.dmod_mode = DEMOD_CW; ts.cw_lsb = true; CHECK(sb_now(UK_MD_CW) == 1); ts.cw_lsb = false; CHECK(sb_now(UK_MD_CW) == 0);
    ts.dmod_mode = DEMOD_FM; CHECK(sb_now(UK_MD_FT8) == -1 && sb_now(UK_MD_FM) == -1 && sb_now(UK_MD_APRS) == -1);
    /* sb_set: the flag written, the demod returned; the other flag untouched */
    ts.digi_lsb = 0; ts.cw_lsb = false; CHECK(sb_set(UK_MD_RTTY, 1) == DEMOD_DIGI && ts.digi_lsb == 1 && !ts.cw_lsb);
    CHECK(sb_set(UK_MD_PSK, 0) == DEMOD_DIGI && ts.digi_lsb == 0);
    CHECK(sb_set(UK_MD_CW, 1) == DEMOD_CW && ts.cw_lsb && ts.digi_lsb == 0);
    CHECK(sb_set(UK_MD_CW, 0) == DEMOD_CW && !ts.cw_lsb);
    ts.digi_lsb = 1; ts.cw_lsb = true;
    CHECK(sb_set(UK_MD_FT8, 1) == DEMOD_LSB && sb_set(UK_MD_SSTV, 0) == DEMOD_USB && ts.digi_lsb == 1 && ts.cw_lsb);
    printf("test_modekey_glue: %s (%d failed)\n", fails ? "FAIL" : "ok", fails);
    return fails != 0;
}
