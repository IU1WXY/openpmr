/* SPDX-License-Identifier: GPL-3.0-or-later
 * PMR-171 open firmware: one packet receive path. See pktrx.h.
 */
#include "pktrx.h"

#include <string.h>

void pk_rx_init(struct pk_rx *r)
{
    memset(r, 0, sizeof *r);
    hdlc_rx_init(&r->hdlc);
    il2p_rx_init(&r->il2p);
}

void pk_rx_bit(struct pk_rx *r, int bit, hdlc_frame_cb cb, void *ctx)
{
    hdlc_rx_bit(&r->hdlc, bit, cb, ctx);
    if (!bit) r->level ^= 1u;                   /* NRZI: a 0 was a change */
    il2p_rx_level(&r->il2p, r->level, cb, ctx);
}

size_t pk_tx_build(enum pk_tx_fmt fmt, const uint8_t *frame, size_t len, unsigned pre,
                   unsigned tail, uint8_t *levels, size_t max_bits)
{
    if (fmt == PK_TX_IL2P) return il2p_tx_build(frame, len, pre, tail, levels, max_bits);
    return hdlc_tx_build(frame, len, pre, tail, levels, max_bits);
}
