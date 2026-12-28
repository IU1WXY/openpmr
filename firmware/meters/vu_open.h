/* SPDX-License-Identifier: GPL-3.0-or-later
 * vu_open: the one switch for transmit on 2 m and 70 cm, and what each step of it still waits on (docs/reports/vu-open.md).
 *
 * 0: neither band keys (as it ships).
 * 1: FM on 2 m.
 * 2: and narrow FM from the microphone on 70 cm, by the BK4819's own FM, from VU70_HZ_CHIP up.
 * 3: and everything else on both: 70 cm by the IF path (wide FM, the computer's sound, FM under VU70_HZ_CHIP), CW, SSB, AM and data.
 * The higher limits and the SWR sweep are no step of it: the 6 W stop is one number for both bands today, and the sweep has its own
 * switch (TXSW_VU_SWEEP_OPEN). */
#ifndef VU_OPEN_H
#define VU_OPEN_H

#ifndef PMR171_VU_OPEN
#define PMR171_VU_OPEN 0
#endif
_Static_assert(PMR171_VU_OPEN >= 0 && PMR171_VU_OPEN <= 3, "PMR171_VU_OPEN: 0 to 3");

/* Every number a step waits on: the step, its name (vu_bench.h), what it holds while nobody has read it, and the bench row that
 * gives it.  From that step on the build stops while one still holds that.  A number the bench confirms as it stands leaves the
 * list, with its row and date written beside it in vu_bench.h.  test_vu_waits tries each, and docs/reports/vu-open.md names each. */
#define VU_WAITS(X) \
    X(1, VU2M_REV_LINE, 0.0f, "row 14") \
    X(1, VU2M_LEAST_W, 2.0f, "row 14, worked out") \
    X(2, VU70_CHIP_REV_LINE, 0.0f, "row 13") \
    X(2, VU70_CHIP_LEAST_W, 3.0f, "row 13, worked out") \
    X(2, VU70_HZ_CHIP, 432000000u, "row 42") \
    X(2, VU70_HOLD, 0u, "row 42") \
    X(3, VU70_REV_LINE, 0.0f, "row 39") \
    X(3, VU70_LEAST_W, 3.0f, "row 39, worked out") \
    X(3, VU70_LOW_READ, 0u, "row 36") \
    X(3, VU70_MID_READ, 0u, "row 37") \
    X(3, VU70_SUPPLY_READ, 0u, "row 40") \
    X(3, VU70_SETTLE, 250u, "row 41") \
    X(3, VU2M_TONES_READ, 0u, "two tones on 2 m") \
    X(3, VU70_TONES_READ, 0u, "row G")

#endif
