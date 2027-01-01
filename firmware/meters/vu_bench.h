/* SPDX-License-Identifier: GPL-3.0-or-later
 * vu_bench: 2 m's and 70 cm's numbers by the IF path, read on the bench, in this one file (docs/reports/vu-2m-next.md,
 * docs/reports/vu-70-side.md).  70 cm is at the end.
 *
 * One block per level of the BK4819's oscillator (the gain bits of its register 0x36), as each level has its own curve and its own
 * most.  VU2M_GAIN picks the block; the drive rule (firmware/txcarrier), the meter (firmware/meters) and the word written to 0x36
 * at the key-up all follow it.  A bench row at another level adds a block and changes VU2M_GAIN, nothing else, except that a
 * word under 0xFFB8 is one more the BK4819 driver must let through (bk4819_tx_value_is_stock): it refuses it today.
 * A level nobody has read has no block, and the build stops.
 *
 * Read on one PMR-171 of variant 2, into 50 ohms, at 12.0 V.  How far another radio is from it is not known. */
#ifndef VU_BENCH_H
#define VU_BENCH_H
#include "vu_open.h"

#ifndef VU2M_GAIN
#define VU2M_GAIN 7u
#endif

#if VU2M_GAIN == 7u
/* 0x36, as the stock has it on the IF path */
#define VU2M_PA36     0xFFB8u
/* the drive: the I/Q factor in FM, and the analyzer's watts at 146.520 (rows 24 and 25, 26 Dec 2026).
 * vu-full: the last four are WORKED OUT, not read: the slope goes on falling as it does in the readings, up to what the same amplifier gives in
 * the stock's FM at 12.0 V, 11 W.  So the steps over 5 W are there to be measured, and their watts aren't known yet */
#define VU2M_DRIVE    { 0.0125f, 0.002f }, { 0.0156f, 0.049f }, { 0.0195f, 0.318f }, { 0.0243f, 1.16f }, { 0.0303f, 2.93f }, { 0.0378f, 4.94f }, \
                      /* worked out: */ { 0.0472f, 7.0f }, { 0.0590f, 9.0f }, { 0.0737f, 10.2f }, { 0.0921f, 11.0f }
/* where a steady carrier starts, and the curve's last factor */
#define VU2M_F_START  0.0195f
#define VU2M_IF_BIAS  2u       /* channel 1 of step 10 shifted right by this: rows 24, 25, 44 and G were read so. Row 47, 144.010: the
                                * whole of it gives 4.0 W at the start's factor, not 0.25 W, and the oscillator +8 to +10 dBm */
#define VU2M_F_LAST   0.0921f
/* the watts at one factor at 144.010 and at 147.990, over those at 146.520, read at 1.16 W there (row 25; txc_vuf_ratio) */
#define VU2M_LO_G     0.78f
#define VU2M_HI_G     1.17f
/* the least watts a steady carrier may settle at: worked out from reflected's counts a watt on trust, 63 over them and a tenth (vu-modes; was 2.0) */
#ifndef VU2M_LEAST_W
#define VU2M_LEAST_W 1.36f
#endif
/* the meter: the forward detector's count, resting at 60, and the analyzer's watts (0.3 to 4.9 W: row 24, 27 Dec 2026; the rest:
 * row 2, 25 Dec 2026).  Straight lines between them */
#define VU2M_FWD      { 81.0f, 0.318f }, { 134.0f, 1.161f }, { 241.0f, 2.925f }, { 348.0f, 4.944f }, { 599.0f, 10.44f }, { 618.0f, 10.79f }, { 646.0f, 11.41f }
/* and the straight line, counts a watt, fitted from 10.4 to 11.5 W alone.  Under that it reads high, so the 6 W stop keeps it */
#define VU2M_FWD_LINE 51.0f
#ifndef VU2M_REV_LINE
#define VU2M_REV_LINE 51.0f     /* reflected's counts a watt: NOT READ (row 14), taken as forward's line (vu-modes, VU_TRUST) */
#endif
/* vu-try: 2 m's narrow FM from the microphone by the BK4819 itself, at one level and never another: row 48 (29 Dec 2026, 12.0 V, 146.520) gave
 * 3.281 W there, next to nothing one level under it and 8.56 W, past the 6 W stop, one over.  So there is no power control: the word and the
 * driver's bias are written as they were read.  Read on one radio at one frequency: the band's two ends and another radio's watts are not known */
#define VU2M_CHIP_PA36  0xFF82u
/* vu-steps: the level over it, row 48 again: 8.560 W in one sweep, second harmonic -9.2 dBm, the strongest other line -19.2: under the stock's -6.3 */
#define VU2M_CHIP_LOW   0xFF81u     /* next to nothing at 12.0 V: the same row */
#define VU2M_CHIP_LOW_W 0.0002f
#define VU2M_CHIP_MID   0xFF83u
#define VU2M_CHIP_MID_W 8.56f
#define VU2M_CHIP_BIAS  2u      /* channel 1 of step 10 is the unit's own shifted right by this */
#ifndef VU2M_CHIP_W
#define VU2M_CHIP_W 3.281f
#endif
/* NOT READ (row 14): reflected's counts a watt, taken as forward's line (VU_TRUST); the least worked out from it as 70 cm's is, 63 over it and a tenth */
#ifndef VU2M_CHIP_REV_LINE
#define VU2M_CHIP_REV_LINE 51.0f
#endif
#ifndef VU2M_CHIP_LEAST_W
#define VU2M_CHIP_LEAST_W 1.36f
#endif
#define VU2M_SETTLE   250u     /* ms that forward reads high after the drive goes on: the meter and the drive rule both wait it */
#else
#error "no bench row at this oscillator level: add its block"
#endif

/* vu-70-side: 70 cm by the IF path: everything but narrow FM from the microphone.  Row 26, 26 and 28 Dec 2026, the same radio, at
 * 12.0 V and the oscillator level of the word below: a curve at each of three frequencies, the I/Q factor in FM and the analyzer's
 * watts.  The band's gain falls by a factor of 1.9 in drive from the first to the last.  Between two of them nothing was read:
 * there it goes from one to the other in a straight line (VU70_END_G_A).
 * WORKED OUT, not read: the rows marked so, under the least watts read at the first two: 449.990's own curve, moved to meet theirs;
 * and 449.990's fourth factor, a step of 1.25 as the others.  A row read at another frequency adds a curve here and a row to vu_bands */
#define VU70_PA36     0xFFB8u
#define VU70_HZ_A     430000000u    /* the curve read at 430.010, up to the next */
#define VU70_HZ_B     446000000u    /* 446.000 */
#define VU70_HZ_C     449990000u    /* 449.990 */
#define VU70_HZ_END   450000000u
/* Narrow FM from the microphone keys by the BK4819's own FM from here up, by the IF path under it.  Its lowest level falls up the band, at
 * 12.0 V: 5.45 W at 430.010 (row 12, 26 Dec 2026), 5.27 at 432.010, 5.12 at 433.000, 4.763 at 435.000, 3.50 at 440.000 (row 42, 28 Dec 2026).
 * gps-find: it began at 435.000, where that level at 13.8 V stays under the 6 W stop.  Under it the stock sends 6.6 W at 12.0 V to 9.5 at
 * 14.8 (vu-rows-29dec.md), so what stood in the way was our own stop: a key-up at On has Full power's, VU70_ON_STOP_W */
#ifndef VU70_HZ_CHIP
#define VU70_HZ_CHIP 430000000u
#endif
#ifndef VU70_ON_W
#define VU70_ON_W 4.763f            /* level 0 at 435.000 at 12.0 V; at 13.8 V 5.36, read there (row 42) */
#endif
/* The stop of the BK4819's own FM, at On and at Full power: just over the most the stock gives from a full pack, 16.8 V.  Read are 17.4 W on 2 m
 * and 9.5 W on 70 cm at 14.8 V (vu-rows-29dec.md); at 16.8 V about 21.8 and 11.5 W, WORKED OUT from the rise between 12.0 and 14.8.  They were
 * 20 and 11 W, and On had the 6 W cap: a user's radio on a full pack read 9.9 W at On on 146.650 and was stopped (31 Dec 2026), where the bench's
 * read 3.3 at 12.0 V.  *_PACK_X: the same rise, from 12.0 to 16.8 V */
#define VU2M_ON_STOP_W 25u
#define VU70_ON_STOP_W 14u
#define VU2M_PACK_X    1.96f
#define VU70_PACK_X    1.73f
/* The BK4819's own narrow FM (chip) there.  Reflected's counts a watt: not read, taken on trust as forward's (vu-try, VU_TRUST); the least watts, worked out from it.
 * VU70_HOLD 1: txc_vu_next stays on a level under the least when the next would pass the band's 5 W top.  0, confirmed by row 46 (28 Dec 2026):
 * at 442.000, about where level 0 falls under 3 W, level 1 gives 4.695 W (r46/r46_pa01_ramp.csv, one key-up), and 1.23 times that is under 6 W */
/* the analyzer's watts at level 0 at VU70_HZ_CHIP: the least the radio can send there, and the frequency it was read at, in digits: the build
 * stops unless that is within 10 kHz of VU70_HZ_CHIP, so the edge doesn't move alone.  VU70_PACK_X times it must stay under the stop.  Row 12 */
#ifndef VU70_EDGE_W
#define VU70_EDGE_W 5.45f
#endif
#ifndef VU70_EDGE_HZ
#define VU70_EDGE_HZ 430010000u
#endif
/* These two are what bit 1 still waits on, row 13, and stand on trust until then.  The least is 63 over the counts a watt, and a tenth more: 30 counts give 2.31 W.  Over 2.92 W
 * (under 23.7 counts) level 0 and level 1 are both too little at 449.990: then VU70_FM_449_DBM is level 2's (-15.9 dBm, 5.02 W in vu_open.h) */
#ifndef VU70_CHIP_REV_LINE
#define VU70_CHIP_REV_LINE 30.0f
#endif
#ifndef VU70_CHIP_LEAST_W
#define VU70_CHIP_LEAST_W 2.31f
#endif
#ifndef VU70_HOLD
#define VU70_HOLD 0u
#endif
/* 1 once the bench has read them: the rows worked out below, the drive between 430.010 and 446.000, the watts at 13.8 V, and two tones
 * on each band.  They change no number here by themselves (vu_open.h) */
#ifndef VU70_LOW_READ
#define VU70_LOW_READ 0u     /* the low end of each curve is worked out, not read: on trust, as the drive rule goes by the watts it reads */
#endif
#ifndef VU70_MID_READ
#define VU70_MID_READ 0u     /* between the three frequencies nothing was read: on trust, the same */
#endif
#ifndef VU70_SUPPLY_READ
#define VU70_SUPPLY_READ 0u     /* the drive at other supplies than 12.0 V: on trust, the same */
#endif
#ifndef VU2M_TONES_READ
#define VU2M_TONES_READ 1u     /* row G, 29 Dec 2026, 144.200: 0.469 and 2.196 W at the peaks, third order 26.7 and 32.1 dB under a tone */
#endif
#ifndef VU70_TONES_READ
#define VU70_TONES_READ 1u     /* row G: third order 26.6 and 28.3 dB down, strays to +8.4 dBm */
#endif
#define VU70_DRIVE_A  /* worked out: */ { 0.0481f, 0.060f }, { 0.0602f, 0.234f }, { 0.0752f, 0.651f }, /* read: */ { 0.0921f, 1.351f }, { 0.1151f, 2.571f }, { 0.1438f, 4.107f }, \
                      /* worked out: */ { 0.1798f, 5.6f }, { 0.2247f, 6.6f }, { 0.2809f, 7.0f }
#define VU70_DRIVE_B  /* worked out: */ { 0.0817f, 0.060f }, { 0.1021f, 0.234f }, /* read: */ { 0.1280f, 0.658f }, { 0.1600f, 1.46f }, { 0.2000f, 2.72f }, { 0.2500f, 4.16f }, \
                      /* worked out: */ { 0.3125f, 5.56f }, { 0.3906f, 6.6f }, { 0.4883f, 7.0f }
#define VU70_DRIVE_C  { 0.0921f, 0.060f }, { 0.1151f, 0.234f }, { 0.1438f, 0.651f }, { 0.1797f, 1.450f }, { 0.2246f, 2.638f }, \
                      /* worked out: */ { 0.2808f, 4.0f }, { 0.3510f, 5.4f }, { 0.4388f, 6.6f }, { 0.5485f, 7.0f }
/* where a steady carrier starts at the least, and the curve's last factor.  vu-full: the worked out ends go on from the last readings as 2 m's do, up
 * to what the same amplifier gives there in the BK4819's own FM, 6.5 to 6.9 W (row 12 and 45).
 * *_END_G: the watts at one factor at the stretch's upper end over those at its lower one, at 1.16 W: from the next curve, so that one stretch
 * ends where the next begins.  In between it is a straight line in dB, which nobody has read */
#define VU70_END_G_A  0.266f
#define VU70_END_G_B  0.683f
#define VU70_START_A  0.0602f
#define VU70_LAST_A   0.2809f
#define VU70_START_B  0.1021f
#define VU70_LAST_B   0.4883f
#define VU70_START_C  0.1151f
#define VU70_LAST_C   0.5485f
#ifndef VU70_LEAST_W
#define VU70_LEAST_W 2.31f     /* as the BK4819's own FM there: worked out from reflected's line */
#endif
/* the meter: read while the BK4819 made the FM (row 12, 26 Dec 2026: 449.990, 446.000, 430.010), so whether the IF path's stray
 * lines add to the count is not known; forward's line as that path's, and the wait 2 m's, not looked at on 70 cm */
#define VU70_FWD      { 101.0f, 1.45f }, { 122.0f, 2.13f }, { 226.0f, 5.45f }
#define VU70_FWD_LINE 30.0f     /* and the BK4819's own FM's */
#ifndef VU70_REV_LINE
#define VU70_REV_LINE 30.0f     /* reflected's: not read, taken on trust as forward's (VU_TRUST), as the BK4819's own FM's */
#endif
#ifndef VU70_SETTLE
#define VU70_SETTLE 250u
#endif

/* vu-open: the strongest stray signal of each path and of the stock beside it, dBm at the port, 12.0 V, the 40 dB attenuator taken off (VU_STRAYS
 * in vu_open.h has the rows and the watts).  Read as single sweeps or max hold; two runs of one line differ by about 0.5 dB.  A figure typed in here: the analyzer's with the 40 dB added
 * back, never dBc, and beside it the name of the sweep's file */
#define VU_NOT_READ (-999.0f)
#ifndef VU70_FM_STOCK_DBM
#define VU70_FM_STOCK_DBM (-11.0f)     /* 2nd harmonic, 446.000, 6.8 W: -11 to -14 */
#endif
#ifndef VU70_FM_446_DBM
#define VU70_FM_446_DBM (-17.1f)     /* 2nd harmonic, level 1 */
#endif
#ifndef VU70_FM_430_DBM
#define VU70_FM_430_DBM VU_NOT_READ     /* 430.010, level 0: asked for, on trust until then: the watts are 0.6 dB over 435.000's */
#endif
#ifndef VU70_FM_EDGE_DBM
#define VU70_FM_EDGE_DBM (-15.4f)     /* 2nd harmonic, 435.000, level 0; the sweep's file isn't named in the bench's message */
#endif
#ifndef VU70_FM_LOW_DBM
#define VU70_FM_LOW_DBM (-20.1f)     /* 2nd harmonic, 440.000, level 0; nor is this one's */
#endif
#ifndef VU70_FM_449_DBM
#define VU70_FM_449_DBM (-19.6f)     /* 2nd harmonic, 449.990, level 1, where a least of 1.5 to 2.92 W settles: r45/r45_pa01_ramp.csv */
#endif
#ifndef VU2M_FM_STOCK_DBM
#define VU2M_FM_STOCK_DBM (-5.0f)     /* 2nd harmonic, 146.520, the stock's narrow FM: vu-rows-28dec.md section 2 */
#endif
#ifndef VU2M_FM_146_DBM
#define VU2M_FM_146_DBM (-17.0f)     /* 2nd harmonic, 146.520: r48/r48_s2_l2_ramp.csv */
#endif
#ifndef VU2M_SB_STOCK_DBM
#define VU2M_SB_STOCK_DBM 4.8f     /* dial less twice the IF, 146.520 USB: the highest of 16 sweeps */
#endif
#ifndef VU2M_SB_WEAK_DBM
#define VU2M_SB_WEAK_DBM VU_NOT_READ
#endif
#ifndef VU2M_SB_1W_DBM
#define VU2M_SB_1W_DBM 4.5f     /* the oscillator, as the next two */
#endif
#ifndef VU2M_SB_3W_DBM
#define VU2M_SB_3W_DBM 2.5f
#endif
#ifndef VU2M_SB_5W_DBM
#define VU2M_SB_5W_DBM (-2.5f)
#endif
#ifndef VU2M_SB_LO_1W_DBM
#define VU2M_SB_LO_1W_DBM 6.6f     /* 144.010, 1.33 W: 1.8 dB over the stock's at 146.520 (VU2M_SB_OVER_DB) */
#endif
#ifndef VU2M_SB_LO_3W_DBM
#define VU2M_SB_LO_3W_DBM 3.4f     /* 144.010, 3.66 W */
#endif
#ifndef VU2M_SB_HI_1W_DBM
#define VU2M_SB_HI_1W_DBM 3.3f     /* 147.990 */
#endif
#ifndef VU2M_SB_HI_3W_DBM
#define VU2M_SB_HI_3W_DBM 1.1f     /* 147.990, the stronger of the two */
#endif
#ifndef VU2M_SB_TONES_DBM
#define VU2M_SB_TONES_DBM 6.3f     /* two tones at 144.200, step 25, wide max hold: 193.8 MHz; +4.9 at step 1.  g/g_144200k_s25_wide_ramp.csv */
#endif
#ifndef VU70_SB_STOCK_DBM
#define VU70_SB_STOCK_DBM 13.4f     /* V3.7.2, 446.000 USB, one tone, 346.1 MHz, 1 MHz RBW, 3 s key-ups, 30 Dec 2026: the median of the strongest; its peak was +14.1.  The
                                     * stock's carrier doesn't hold there, and the line reaches this in some key-ups only.  Row C's four sweeps gave +6.8 to +18.1 */
#endif
#ifndef VU70_SB_430_DBM
#define VU70_SB_430_DBM 9.0f     /* dial less twice the IF */
#endif
#ifndef VU70_SB_430_4W_DBM
#define VU70_SB_430_4W_DBM 12.7f     /* dial less twice the IF, as the next at 4 W: between 2.6 and 4.1 W nothing was read */
#endif
#ifndef VU70_SB_446_4W_DBM
#define VU70_SB_446_4W_DBM 12.7f
#endif
#ifndef VU70_SB_446_DBM
#define VU70_SB_446_DBM 8.4f     /* the image */
#endif
#ifndef VU70_SB_449_DBM
#define VU70_SB_449_DBM 8.7f     /* the image */
#endif

#endif
