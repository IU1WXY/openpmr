/* SPDX-License-Identifier: GPL-3.0-or-later
 * vu_made: MADE-UP bench numbers, for the tests of an open V/UHF alone (-include).  Nobody has read any of them; never in the firmware.
 * -DLEAVE_<name> leaves that one as vu_bench.h has it: test_vu_waits, whose build must then stop. */
#ifdef __arm__
#error "made-up bench numbers: for the host tests alone"
#endif
#ifndef LEAVE_VU2M_REV_LINE
#define VU2M_REV_LINE 47.0f
#endif
#ifndef LEAVE_VU2M_LEAST_W
#define VU2M_LEAST_W 2.1f
#endif
#ifndef LEAVE_VU70_CHIP_REV_LINE
#define VU70_CHIP_REV_LINE 27.0f
#endif
#ifndef LEAVE_VU70_CHIP_LEAST_W
#define VU70_CHIP_LEAST_W 2.9f
#endif
#ifndef LEAVE_VU70_HZ_CHIP
#define VU70_HZ_CHIP 433000000u
#endif
#ifndef LEAVE_VU70_HOLD
#define VU70_HOLD 1u
#endif
#ifndef LEAVE_VU70_REV_LINE
#define VU70_REV_LINE 28.0f
#endif
#ifndef LEAVE_VU70_LEAST_W
#define VU70_LEAST_W 2.9f
#endif
#ifndef LEAVE_VU70_LOW_READ
#define VU70_LOW_READ 1u
#endif
#ifndef LEAVE_VU70_MID_READ
#define VU70_MID_READ 1u
#endif
#ifndef LEAVE_VU70_SUPPLY_READ
#define VU70_SUPPLY_READ 1u
#endif
#ifndef LEAVE_VU70_SETTLE
#define VU70_SETTLE 200u
#endif
#ifndef LEAVE_VU2M_TONES_READ
#define VU2M_TONES_READ 1u
#endif
#ifndef LEAVE_VU70_TONES_READ
#define VU70_TONES_READ 1u
#endif
