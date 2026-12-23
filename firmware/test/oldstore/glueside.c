/* SPDX-License-Identifier: GPL-3.0-or-later
 * oldstore: a build's own pmr171_chan_glue.c over its own uhsdr_flash.c (flashside.c), with the stubs test_chan_glue.c uses. */
#include <string.h>
#include "uhsdr_board.h"
#include "uhsdr_flash.h"
#include "oldstore.h"
/* the mock flash covers sectors 10-13; sector 14 is blank memory here and always reads */
static int gs_readable(uint32_t addr, uint32_t len) { return addr >= 0x081C0000u ? 1 : Pmr171Flash_Readable(addr, len); }
#define Pmr171Flash_Readable gs_readable
#include GLUE_SRC

struct stub_ts ts;
uint32_t HAL_GetTick(void) { return 0; }
void NVIC_SystemReset(void);
void NVIC_SystemReset(void) {}
uint32_t Pmr171Fault_BootFaults(void) { return 0; }
void Pmr171Fault_BootDone(void) {}
#ifdef OS_NEW
uint32_t Pmr171Fault_Count(void) { return 0; }
uint32_t Pmr171Fault_StoreFaults(void) { return 0; }
void Pmr171Fault_StoreBegin(void) {}
void Pmr171Fault_StoreEnd(void) {}
void Pmr171Fault_StoreClear(void) {}
int gs_reset(void) { return Pmr171Chan_ResetStore(); }
#endif

int gs_start(void)
{
    Pmr171Chan_Init();
    return cs_open ? 0 : -1;
}

int gs_put(uint32_t ch, uint32_t salt, int ext)
{
    chan_record_t r;
    uint8_t *p = (uint8_t *)&r, e[CHAN_EXT_SIZE];
    for (unsigned i = 0; i < sizeof r; i++) p[i] = (uint8_t)(ch * 7u + i * 13u + salt * 31u + (ch >> 8));
    for (unsigned i = 0; i < sizeof e; i++) e[i] = (uint8_t)(ch * 5u + i * 3u + salt + 1u);
    if (ext == 1) { e[0] = 1; e[1] = 0; memset(e + 6, 0, sizeof e - 6u); }   /* chanui's form, kept inside the channel's entry */
    const struct chan_backend *b = Pmr171Chan_Backend();
    return ext ? b->store_both((uint16_t)ch, &r, e) : b->store((uint16_t)ch, &r);
}

void gs_dump(struct os_dump *d)
{
    const struct chan_backend *b = Pmr171Chan_Backend();
    for (uint32_t c = 0; c < OS_CHANS; c++) {
        chan_record_t x, y;
        memset(&x, 0xA5, sizeof x); memset(&y, 0x5A, sizeof y);
        b->load((uint16_t)c, &x); b->load((uint16_t)c, &y);
        d->chas[c] = memcmp(&x, &y, sizeof x) == 0;      /* a channel not there leaves the record as it was */
        if (d->chas[c]) memcpy(d->chan[c], &x, sizeof x);
        d->ehas[c] = b->load_ext((uint16_t)c, d->ext[c]);
        if (!d->ehas[c]) memset(d->ext[c], 0, sizeof d->ext[c]);
    }
    const char *n = Pmr171Chan_Note();
    strncpy(d->note, n ? n : "", sizeof d->note - 1);
}
