/* SPDX-License-Identifier: GPL-3.0-or-later
 * vu-try: setting 638 "V/UHF transmit" as it is stored, and the one place that puts it in force (vu_try_on, firmware/meters/vu_open.h). */
#ifndef PMR171_VUTRY_GLUE_H
#define PMR171_VUTRY_GLUE_H
#include <stdint.h>

extern uint8_t pmr171_vu_try;      /* EEPROM_PMR171_VU_TRY: 0 off, 1 experimental; written by the store's load and Pmr171VuTry_Set alone */
extern uint8_t pmr171_vu_full;     /* vu-full: 1: its third choice, "full power".  In memory alone, so a restart gives "experimental" */
void Pmr171VuTry_Set(int v);       /* the setting's new value, 0 to 2.  Off while either band is on the air ends that key-up at once */
void Pmr171VuTry_Poll(void);       /* the main loop, each pass: the setting in force, changed in receive only */

#endif
