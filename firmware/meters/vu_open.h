/* SPDX-License-Identifier: GPL-3.0-or-later
 * vu_open: the one switch for transmit on 2 m and 70 cm, and what each step of it still waits on (docs/reports/vu-open.md).
 *
 * PMR171_VU_OPEN is a sum, a bit a step; no bit waits on another.  0: neither band keys (as it ships).
 * 1: 70 cm, narrow FM from the microphone, by the BK4819's own FM, from VU70_HZ_CHIP up.
 * 2: 2 m, LSB and USB from the microphone, and CW (vu-modes), by the IF path.
 * 4: 70 cm, the same.
 * 8: 2 m, narrow FM from the microphone, by the BK4819's own FM at the one level read (vu-try).
 * vu-try: whatever the sum, nothing keys on either band until the user turns setting 638 on (vu_try_on); it ships off.
 * In no step, each with a lock of its own below: FM by the IF path, and sideband from another sound than the microphone's.  AM and data
 * are in no step either (txswitch.c, VU_MODES), nor is the SWR sweep (TXSW_VU_SWEEP_OPEN). */
#ifndef VU_OPEN_H
#define VU_OPEN_H

#define VU_70_FM 1
#define VU_2M_SB 2
#define VU_70_SB 4
#define VU_2M_FM 8
#ifndef PMR171_VU_OPEN
#define PMR171_VU_OPEN (VU_70_FM | VU_2M_SB | VU_70_SB | VU_2M_FM)
#endif
_Static_assert(PMR171_VU_OPEN >= 0 && PMR171_VU_OPEN <= 15, "PMR171_VU_OPEN: 0 to 15");

/* vu-try: the user's own switch, setting 638 as it is in force now: 1 opens the steps above, 0 leaves both bands as they were before any step.
 * Written in one place, pmr171_vutry_glue.c, and never while a key-up on either band is out: turning it off ends that first.  Weak, so that
 * each program that has any of the files that ask it has the one word.  Its start: 0 in every image; the tests that look behind it say 1 */
#ifndef PMR171_VU_TRY_AT_START
#define PMR171_VU_TRY_AT_START 0
#endif
/* vu-chip-sound: 1, as it ships since vu-aprs: 1200 baud packets and beacons in narrow FM go out by the BK4819's own tones where the
 * microphone's narrow FM is open, so only with setting 638 on; 0: refused there (80), as any sound but the microphone's */
#ifndef PMR171_VU_CHIP_TONES
#define PMR171_VU_CHIP_TONES 1
#endif
_Static_assert(PMR171_VU_CHIP_TONES == 0 || PMR171_VU_CHIP_TONES == 1, "PMR171_VU_CHIP_TONES: 0 or 1");
#include <stdint.h>
extern uint8_t vu_try_on;
__attribute__((weak)) uint8_t vu_try_on = PMR171_VU_TRY_AT_START;
/* vu-full: and its third choice, "Full power": 1 lets narrow FM from the microphone out at the highest level the bench has read (txc_vu_full).
 * It counts only with vu_try_on at 1, is never stored, and has the same one writer: on in receive alone, off at once */
extern uint8_t vu_full_on;
__attribute__((weak)) uint8_t vu_full_on = 0u;
#define VU_FULL_NOW (vu_try_on == 1u && vu_full_on == 1u)
#define VU_OPEN_NOW(bits) ((PMR171_VU_OPEN & (bits)) != 0 && vu_try_on == 1u)

/* FM by the IF path: with the 5 kHz deviation, from the computer, APRS and packets, all FM on 2 m, and 430 MHz to VU70_HZ_CHIP.  Its
 * stray signals are 6 to 8 dB over the stock's in FM on 2 m, at 2 to 3.5 W, and 17 dB or more on 70 cm (rows 26 and 27, and the stock's of 28 Dec 2026) */
#ifndef PMR171_VU_FM_IF
#define PMR171_VU_FM_IF 0
#endif
/* Sideband from the computer, a program or the radio's own tones: data by another name, which nobody has read there */
#ifndef PMR171_VU_SB_SOUND
#define PMR171_VU_SB_SOUND 0
#endif

/* Every number a step waits on: the bit, its name (vu_bench.h), what it holds while nobody has read it, the bench row that gives it, and
 * 1 once the bench has confirmed it as it stands.  With that bit the build stops while one still holds the old number and has no 1.
 * VU_TRUST in that place: NOT read, taken on trust: reflected's as forward's own line (two detectors alike); vu-19: 70 cm by the IF path between and
 * under the watts that were read, at other supplies, and with 2 m's settle time, since the drive rule goes by the watts it reads.  Forward's number typed in for reflected
 * without that word stops the build too (VU_PAIRS), so each such number is named here, by itself, until a row reads it.
 * test_vu_waits has the names and bits a second time and tries each; docs/reports/vu-open.md names each. */
#define VU_TRUST 2
#define VU_WAITS(X) \
    X(VU_70_FM, VU70_CHIP_REV_LINE, 0.0f, "row 13", VU_TRUST) \
    X(VU_70_FM, VU70_CHIP_LEAST_W, 3.0f, "row 13, worked out", 0) \
    X(VU_70_FM, VU70_HZ_CHIP, 432000000u, "row 42", 0) \
    X(VU_70_FM, VU70_HOLD, 0u, "row 46", 1) \
    X(VU_70_FM, VU70_EDGE_W, 0.0f, "row 12, level 0 at VU70_HZ_CHIP", 0) \
    X(VU_70_FM, VU70_EDGE_HZ, 0u, "row 12, the frequency of VU70_EDGE_W", 0) \
    X(VU_2M_FM, VU2M_CHIP_REV_LINE, 0.0f, "row 14", VU_TRUST) \
    X(VU_2M_FM, VU2M_CHIP_LEAST_W, 0.0f, "row 14, worked out", 0) \
    X(VU_2M_FM, VU2M_CHIP_W, 0.0f, "row 48", 0) \
    X(VU_2M_FM, VU2M_LOW_READ, 0u, "asked 1 Jan 2027, 0xFF81 at 13.8 V", VU_TRUST) \
    X(VU_2M_SB, VU2M_REV_LINE, 0.0f, "row 14", VU_TRUST) \
    X(VU_2M_SB, VU2M_LEAST_W, 2.0f, "row 14, worked out", 0) \
    X(VU_2M_SB, VU2M_TONES_READ, 0u, "row G", 0) \
    X(VU_70_SB, VU70_REV_LINE, 0.0f, "row 39", VU_TRUST) \
    X(VU_70_SB, VU70_LEAST_W, 3.0f, "row 39, worked out", 0) \
    X(VU_70_SB, VU70_LOW_READ, 0u, "row 36", VU_TRUST) \
    X(VU_70_SB, VU70_MID_READ, 0u, "row 37", VU_TRUST) \
    X(VU_70_SB, VU70_SUPPLY_READ, 0u, "row 40", VU_TRUST) \
    X(VU_70_SB, VU70_SETTLE, 250u, "row 41", VU_TRUST) \
    X(VU_70_SB, VU70_TONES_READ, 0u, "row G", 0)

/* The reflected and the forward detector's counts a watt, and the least watts, of each step's path (vu_bench.h).  The build stops when
 * reflected isn't 0.7 to 1.35 times forward's (two detectors alike give 1.3 at most: 66 counts a watt at 0.3 W on 2 m, over the line's 51), or
 * SWR 2 at the least watts gives under 7 counts (a ninth comes back, and the meter reads 6 as none), or the least is 4 W or more, which the
 * 6 W stop leaves no room for */
#define VU_PAIRS(X) \
    X(VU_70_FM, VU70_CHIP_REV_LINE, VU70_FWD_LINE, VU70_CHIP_LEAST_W) \
    X(VU_2M_FM, VU2M_CHIP_REV_LINE, VU2M_FWD_LINE, VU2M_CHIP_LEAST_W) \
    X(VU_2M_SB, VU2M_REV_LINE, VU2M_FWD_LINE, VU2M_LEAST_W) \
    X(VU_70_SB, VU70_REV_LINE, VU70_FWD_LINE, VU70_LEAST_W)

/* What each step rests on: our strongest stray signal and the stock's strongest on the same band in the same mode, dBm at the port of one
 * radio on one bench (vu_bench.h), with the row and about the watts it was read at, or will be.  The owner's bar (28 Dec 2026): ours no
 * stronger.  Each figure is the analyzer's with its 40 dB attenuator added back, and the sweep's file is named beside it in vu_bench.h, so a
 * reviewer can open it.  With that bit the build stops where one is stronger, where either isn't read, or where ours is more than 20 dB
 * under the stock's: that is the 40 dB forgotten, or dBc for dBm, before it is a clean radio.  A wrong sign can still pass: the review opens
 * the sweeps.  The watts count too: 2 m and 70 cm in sideband each need a row at the most a key-up aims at (TXC_VUF_2M_W, TXC_VUF_AIM_W) or over, and no
 * row of narrow FM is under its least.
 * vu-modes: the last two of each: the dB it may be over the stock's, 0 but where the owner said yes to that figure (VU2M_SB_OVER_DB): a worse one
 * read later still stops the build; and VU_TRUST: nobody has read it, and the step opens without it, named here until a row reads it.  Then it
 * must hold VU_NOT_READ: a figure typed in stops the build until the word is taken out, so none is ever left unjudged */
/* The owner's yes, 30 Dec 2026, for 2 m behind the switch: "up to 1.8 dB over the stock's strays at the bottom of the band".  vu-17: it covers two
 * figures by name, VU_OVER_YES_: 144.010 at 1.33 W and two tones at 144.200, 2.20 W.  The build stops for any other over the stock's, for either at
 * other watts, and for more dB than that */
#define VU2M_SB_OVER_DB 1.8f
#define VU_OVER_YES_VU2M_SB_LO_1W_DBM 0, VU2M_SB_OVER_DB, 1.33f
#define VU_OVER_YES_VU2M_SB_TONES_DBM 0, VU2M_SB_OVER_DB, 2.20f
#define VU_OVER_2(a, b, ...) b
#define VU_OVER_3(a, b, c, ...) c
#define VU_OVER_AT(n, ...) n(__VA_ARGS__)
/* VU_OVER_AT(VU_OVER_2 or _3, VU_OVER_YES_##ours, 0.0f, 0.0f, 0): the dB and the watts of that yes, 0 for every other figure (txcarrier.c, VU_STRAY) */
#define VU_STRAYS(X) \
    X(VU_70_FM, VU70_FM_430_DBM, VU70_EDGE_W, VU70_FM_STOCK_DBM, "asked 31 Dec 2026, 430.010, level 0", 0.0f, VU_TRUST) \
    X(VU_70_FM, VU70_FM_EDGE_DBM, VU70_ON_W, VU70_FM_STOCK_DBM, "row 42, 435.000", 0.0f, 0) \
    X(VU_70_FM, VU70_FM_LOW_DBM, 3.50f, VU70_FM_STOCK_DBM, "row 42, 440.000", 0.0f, 0) \
    X(VU_70_FM, VU70_FM_446_DBM, 3.95f, VU70_FM_STOCK_DBM, "row 3, 446.000", 0.0f, 0) \
    X(VU_70_FM, VU70_FM_449_DBM, 2.92f, VU70_FM_STOCK_DBM, "row 45, 449.990", 0.0f, 0) \
    X(VU_2M_FM, VU2M_FM_146_DBM, VU2M_CHIP_W, VU2M_FM_STOCK_DBM, "row 48, 146.520", 0.0f, 0) \
    X(VU_2M_SB, VU2M_SB_WEAK_DBM, 0.32f, VU2M_SB_STOCK_DBM, "the three key-ups asked after row 42, 146.520", 0.0f, VU_TRUST) \
    X(VU_2M_SB, VU2M_SB_1W_DBM, 1.18f, VU2M_SB_STOCK_DBM, "row 27, 146.520", 0.0f, 0) \
    X(VU_2M_SB, VU2M_SB_3W_DBM, 2.99f, VU2M_SB_STOCK_DBM, "28 Dec 2026, 146.520", 0.0f, 0) \
    X(VU_2M_SB, VU2M_SB_5W_DBM, 5.03f, VU2M_SB_STOCK_DBM, "28 Dec 2026, 146.520", 0.0f, 0) \
    X(VU_2M_SB, VU2M_SB_LO_1W_DBM, 1.33f, VU2M_SB_STOCK_DBM, "row 44, 144.010", VU2M_SB_OVER_DB, 0) \
    X(VU_2M_SB, VU2M_SB_LO_3W_DBM, 3.66f, VU2M_SB_STOCK_DBM, "row 44, 144.010", 0.0f, 0) \
    X(VU_2M_SB, VU2M_SB_HI_1W_DBM, 1.2f, VU2M_SB_STOCK_DBM, "row 44, 147.990", 0.0f, 0) \
    X(VU_2M_SB, VU2M_SB_HI_3W_DBM, 3.0f, VU2M_SB_STOCK_DBM, "row 44, 147.990", 0.0f, 0) \
    X(VU_2M_SB, VU2M_SB_TONES_DBM, 2.20f, VU2M_SB_STOCK_DBM, "row G, two tones, 144.200", VU2M_SB_OVER_DB, 0) \
    X(VU_70_SB, VU70_SB_430_DBM, 2.57f, VU70_SB_STOCK_DBM, "row 26, 430.010", 0.0f, 0) \
    X(VU_70_SB, VU70_SB_430_4W_DBM, 4.11f, VU70_SB_STOCK_DBM, "row 26, 430.010", 0.0f, 0) \
    X(VU_70_SB, VU70_SB_446_DBM, 2.72f, VU70_SB_STOCK_DBM, "row 26, 446.000", 0.0f, 0) \
    X(VU_70_SB, VU70_SB_446_4W_DBM, 4.16f, VU70_SB_STOCK_DBM, "row 26, 446.000", 0.0f, 0) \
    X(VU_70_SB, VU70_SB_449_DBM, 2.64f, VU70_SB_STOCK_DBM, "row 26, 449.990", 0.0f, 0)

#endif
