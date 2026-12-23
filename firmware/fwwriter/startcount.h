/* SPDX-License-Identifier: GPL-3.0-or-later */
/* startcount: the starts in a row that didn't finish (boot-rescue), and what the next start does.
 *
 * Three words in the DTCM beside the fault count, past the writer's stack (fwwriter's fwprog.ld ends
 * below them), so a reset, the bootloader, the app and the writer all leave them alone. A power-off
 * normally loses them; words that don't check read as 0, a normal start.
 *
 * Every start stores one more before it does anything else. The count goes back to 0 once the main loop
 * has run for SC_RUN_MS, and before each restart or power-off the user or an app asks for and each
 * update. A start that finds SC_LIMIT opens the update writer instead and stores SC_RETRY: the next
 * start tries the firmware once more, and only another crash comes back to the writer. */
#ifndef STARTCOUNT_H
#define STARTCOUNT_H
#include <stdint.h>

#define SC_ADDR       0x2001FF10u    /* magic, value, ~value */
#define SC_FAULT_ADDR 0x2001FF00u    /* pmr171_fault.c's count of faults, the same three words */
#define SC_MAGIC      0x31545253u    /* "SRT1" in memory order */
#define SC_LIMIT      3u             /* unfinished starts in a row: the next one opens the writer */
#define SC_RETRY      4u             /* the writer was open: one normal start, then as after SC_LIMIT */
#define SC_RUN_MS     30000u         /* the main loop's run that finishes a start */

/* The words as a value: 0 unless all three agree. */
static inline uint32_t sc_value(uint32_t magic, uint32_t v, uint32_t inv)
{
    return magic == SC_MAGIC && v == ~inv && v <= SC_RETRY ? v : 0u;
}

/* A start that found v; power_on: the supply came on (RCC_RSR's POR or BOR flag), so the start before
 * ended with the power, not in a crash. Returns the value to store; *open 1: open the writer. */
static inline uint32_t sc_start(uint32_t v, int power_on, int *open)
{
    *open = 0;
    if (v == SC_RETRY) return SC_LIMIT;
    if (power_on) return 1u;
    if (v >= SC_LIMIT) { *open = 1; return SC_RETRY; }
    return v + 1u;
}

#endif
