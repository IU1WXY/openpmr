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

struct pk_to { pk_frame_cb cb; void *ctx; struct il2p_rx *il2p; };

static void from_hdlc(void *c, const uint8_t *f, size_t n)
{
    const struct pk_to *t = c;
    t->il2p->low = 0u;                          /* the mark is the last frame's: a plain one clears it */
    t->cb(t->ctx, f, n, 0u);
}

static void from_il2p(void *c, const uint8_t *f, size_t n)
{
    const struct pk_to *t = c;
    t->cb(t->ctx, f, n, t->il2p->low ? PK_RX_LOW_FEC : 0u);   /* set before the frame is handed on */
}

void pk_rx_bit(struct pk_rx *r, int bit, pk_frame_cb cb, void *ctx)
{
    struct pk_to t = { cb, ctx, &r->il2p };
    hdlc_rx_bit(&r->hdlc, bit, from_hdlc, &t);
    if (!bit) r->level ^= 1u;                   /* NRZI: a 0 was a change */
    il2p_rx_level(&r->il2p, r->level, from_il2p, &t);
}

size_t pk_tx_build(enum pk_tx_fmt fmt, const uint8_t *frame, size_t len, unsigned pre,
                   unsigned tail, uint8_t *levels, size_t max_bits)
{
    if (fmt == PK_TX_IL2P) return il2p_tx_build(frame, len, pre, tail, levels, max_bits);
    return hdlc_tx_build(frame, len, pre, tail, levels, max_bits);
}
