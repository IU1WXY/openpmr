/* drivewin: the drive windows a steady carrier stays out of (window-guard, #411).
 *
 * At some drives the HF amplifier sends a signal at half the carrier's frequency. On 17 and 12 m one window of drive has
 * it, across the whole band and from the start of a key-up to its end, whatever the heat. A steady carrier whose drive is
 * inside goes to the window's lower edge, never up. SSB and AM swing through every level, so the guard does nothing for
 * them (a steady tone in USB gave the same line as CW); there only the supply helps: at 13.8 V every point read passed.
 *
 * A drive is the amplifier's, x 10000 of full: the factor (eepromcal_hfp_factor) times the kind's level against CW's
 * (wattstab_level), as the windows were read in CW. The rows are @aramder's readings of 24 and 25 Dec 2026 on one PMR-171,
 * board variant 2, power range 1, 12.0 V. No reading, no row: another model, variant, range or band drives as before.
 *   17 m: over 0.0792 (-55 dBc, 0.34 W) and under 0.1089 (-62 or lower, about 4 W). Between them 0.0891 gave -26 to -33,
 *         and 0.0990 -35 to -58 over seven key-ups, three of them worse than -46, so it is inside. Clear at 13.2 V.
 *   12 m: over 0.0792 (0.30 W; not read by itself, the ramp's worst was at 0.0891) and under 0.0990 (clean). 0.0891 gave
 *         -34 to -37. Clear at 13.8 V; nothing was read between 12.0 and 13.8 V.
 * 15 m passes but for 0.02 W, and the windows of 10 m move with the frequency: no rows.
 * Under the windows, at 10 to 20 mW, the line is over the limit too (read on 15 and 10 m). The guard moves no drive there
 * and makes none there better. Nothing was read under 12.0 V, so there a row always holds in full.
 *
 * Portable C11, no hardware. */
#ifndef DRIVEWIN_H
#define DRIVEWIN_H

#include <stdint.h>

#define DWIN_READS     4u       /* the supply counts once read this many times in a row in a key-up, the lowest of them */
#define DWIN_MIN_10MV  1200u    /* 12.0 V, the lowest supply any reading was made at */

typedef struct {
    uint16_t lo, hi;            /* drive x 10000: inside is over lo and under hi; both 0: no window */
    uint16_t clear_10mv;        /* the supply read keyed over which it is gone, 0 never */
} dwin_win_t;
typedef struct {
    uint8_t model, variant, range;
    uint32_t from_hz, to_hz;    /* both in */
    dwin_win_t own;             /* at the stock's bias */
    uint8_t bias_pct;           /* bias-offset: from this percent up the window is the next one; 0 never read */
    dwin_win_t bias;
} dwin_row_t;

/* The row for hz, NULL for none. */
const dwin_row_t *dwin_row(uint8_t model, uint8_t variant, uint8_t range, uint32_t hz);

/* The drive (1 full) a steady carrier gets for drive: the lower edge inside r's window, else drive itself, to the bit.
 * bias_pct: the band's percentage now. supply_10mv: read in this key-up, 0 not known. At 0, or under DWIN_MIN_10MV, the
 * window at the stock's bias holds in full, so it holds from a key-up's first drive. */
float dwin_drive(const dwin_row_t *r, uint8_t bias_pct, uint16_t supply_10mv, float drive);

/* One key-up: the supply read in it, and what the guard took off, so that it alone is given back when the supply clears
 * the window. Given back once; if the supply then falls, the edge holds to the unkey. Main loop only. */
typedef struct {
    uint16_t v[DWIN_READS];
    uint8_t n, at, lifted, fell;
    float put, from;            /* the factor the guard left, and the most it may go back to; put 0: it took nothing */
} dwin_key_t;
/* A factor was worked out: set as asked, got what the guard leaves of it, now the one in use. keyed 0: a new key-up. */
void dwin_note(dwin_key_t *k, int keyed, float set, float got, float now);
void dwin_read(dwin_key_t *k, uint32_t v10mv);          /* one supply read, keyed */
uint16_t dwin_supply(const dwin_key_t *k);              /* the lowest of the last DWIN_READS, 0 not known or fallen since */
/* After a read: the factor to use, from now and got, what the guard leaves with this supply. Lower at once; higher only
 * from the very factor the guard put there, and never over what was set. */
float dwin_after(dwin_key_t *k, float now, float got);

#endif
