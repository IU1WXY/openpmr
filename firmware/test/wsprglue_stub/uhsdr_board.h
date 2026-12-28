/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host stub of UHSDR's board header for test_wspr_glue: what the WSPR glue reads, nothing else. */
#ifndef WSPRGLUE_STUB_BOARD_H
#define WSPRGLUE_STUB_BOARD_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
uint32_t HAL_GetTick(void);
extern uint32_t SystemCoreClock;
struct stub_dwt { uint32_t CYCCNT; };
extern struct stub_dwt stub_dwt;
#define DWT (&stub_dwt)
#endif
