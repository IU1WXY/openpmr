/* SPDX-License-Identifier: GPL-3.0-or-later */
/* fwrescue: the update writer opened by the start-up code after SC_LIMIT starts that didn't finish
 * (startcount.h): its screen's words, the supply's scale and when the power key may switch off.
 * Portable; the registers are the fork's (drivers/pmr171/fwprog/fwprog_rescue.c). */
#ifndef FWRESCUE_H
#define FWRESCUE_H
#include <stdint.h>

#define FWR_ROWS 7u
#define FWR_COLS 26u           /* the writer's screen: 26 characters a row (fpl_line) */

/* Row 0-6 of the rescue screen. fault_pc: where the last fault was, 0 when no fault was recorded. */
const char *fwr_row(unsigned row, uint32_t fault_pc, char buf[FWR_COLS + 1u]);
/* The supply in mV from a 12-bit count on PA6: 2.5 V reference, 21:1 divider (firmware/meters, VOLTMETER
 * at its default). 0 for no reading, which refuses an update as a low battery does. */
uint16_t fwr_supply_mv(uint32_t count);
/* The power key switches off only while no update has begun: enum fw_state. */
int fwr_may_switch_off(uint8_t state);

#endif
