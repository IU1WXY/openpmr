/* SPDX-License-Identifier: GPL-3.0-or-later */
/* fwrescue: see fwrescue.h. */
#include <stddef.h>
#include "fwrescue.h"
#include "fwwriter.h"

static const char *const rows[FWR_ROWS] = {
    "OPENPMR RESCUE",
    "3 STARTS DID NOT FINISH",
    "CONNECT USB AND THE APP,",
    "OR RUN PMR171 FW UPDATE",
    "TO TRY A NORMAL START:",
    "HOLD POWER 3 S, THEN ON",
    "TX IS OFF",
};

const char *fwr_row(unsigned row, uint32_t fault_pc, char buf[FWR_COLS + 1u])
{
    static const char at[] = ". FAULT ";
    size_t n = 0;
    if (row >= FWR_ROWS) return "";
    if (row != FWR_ROWS - 1u || fault_pc == 0) return rows[row];
    for (const char *s = rows[row]; *s; s++) buf[n++] = *s;
    for (const char *s = at; *s; s++) buf[n++] = *s;
    for (int i = 28; i >= 0; i -= 4) buf[n++] = "0123456789ABCDEF"[(fault_pc >> i) & 15u];
    buf[n] = 0;
    return buf;
}

uint16_t fwr_supply_mv(uint32_t count)
{
    return count > 4095u ? 0u : (uint16_t)(count * 52500u / 4096u);
}

int fwr_may_switch_off(uint8_t state) { return state == FW_S_IDLE; }
