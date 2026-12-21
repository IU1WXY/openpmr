/* SPDX-License-Identifier: GPL-3.0-or-later
 * The USB port's queue for the open protocol: usbq.h. */
#include "usbq.h"
#include <string.h>

#define BIT(i)        ((uint8_t)(1u << ((i) & 7u)))
#define HAS(map, i)   (((map)[(i) >> 3] & BIT(i)) != 0)

void usbq_init(struct usbq *q)
{
    memset((void *)q, 0, sizeof *q);
}

int usbq_put(struct usbq *q, const struct usbq_io *io, const uint8_t *p, uint32_t n, bool claimed, uint32_t now_ms)
{
    if (n == 0)
        return 0;
    /* While nothing of ours is queued the main loop doesn't touch the decoder or the KISS port,
     * so their idle state is safe to read here. A HELLO's claim holds until DTR falls or a BYE. */
    if (!q->open && !(claimed && !q->byed) && !io->wants(io->ctx, p, n, now_ms))
        return 0;
    q->open = true;
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t h = q->head, next = (h + 1u) % USBQ_RING;
        if (next == q->tail) {              /* full: our decoder's CRC drops its frame; KISS has none, */
            q->gap[h >> 3] |= BIT(h);       /* so its frame is cut at the gap */
            q->overflows++;
            break;
        }
        q->buf[h] = p[i];
        if (i == 0) q->start[h >> 3] |= BIT(h);
        else        q->start[h >> 3] &= (uint8_t)~BIT(h);
        q->head = next;
    }
    return 1;
}

/* the gap mark at slot t, cleared (the interrupt sets marks at its free slot) */
static bool take_gap(struct usbq *q, const struct usbq_io *io, uint32_t t)
{
    if (!HAS(q->gap, t))
        return false;
    const uint32_t pm = io->lock();
    q->gap[t >> 3] &= (uint8_t)~BIT(t);
    io->unlock(pm);
    return true;
}

uint32_t usbq_pass(struct usbq *q, const struct usbq_io *io, const volatile uint32_t *rx_at)
{
    const uint32_t pm = io->lock();
    const uint32_t head = q->head, rx_ms = *rx_at;
    io->unlock(pm);
    while (q->tail != head && !io->hold(io->ctx)) {
        const uint32_t t = q->tail;
        if (q->byed) {                      /* behind a BYE: each packet through the gate, as fresh */
            const bool fresh = q->cut || HAS(q->start, t);
            if (fresh || q->to_cat) {
                uint8_t p[USBQ_PKT];
                size_t n = 0;
                uint32_t i = t;
                do {
                    p[n++] = q->buf[i];
                    i = (i + 1u) % USBQ_RING;
                } while (i != head && n < sizeof p && !HAS(q->start, i));
                if (fresh) {
                    q->cut = false;
                    q->to_cat = !io->wants(io->ctx, p, n, rx_ms);
                }
                if (q->to_cat) {
                    for (uint32_t j = t; j != i; j = (j + 1u) % USBQ_RING)
                        (void)take_gap(q, io, j);
                    q->tail = i;
                    io->cat(io->ctx, p, n);
                    continue;
                }
            }
        }
        const bool gap = take_gap(q, io, t);
        const uint8_t b = q->buf[t];
        q->tail = (t + 1u) % USBQ_RING;
        io->link(io->ctx, b, gap, rx_ms);   /* a BYE here sets cut: the next byte is a packet's first */
    }
    return rx_ms;
}

void usbq_settle(struct usbq *q, const struct usbq_io *io, bool busy)
{
    if (!q->open || busy)
        return;
    const uint32_t pm = io->lock();
    if (q->tail == q->head) {
        q->open = false;                    /* and the drain with it: the interrupt routes again */
        q->to_cat = false;
    }
    io->unlock(pm);
}

void usbq_bye(struct usbq *q, const struct usbq_io *io)
{
    const uint32_t pm = io->lock();
    q->byed = true;
    q->cut = true;
    io->unlock(pm);
}

void usbq_hello(struct usbq *q, const struct usbq_io *io)
{
    const uint32_t pm = io->lock();
    q->byed = false;
    q->cut = false;
    q->to_cat = false;
    io->unlock(pm);
}

void usbq_reset(struct usbq *q, const struct usbq_io *io)
{
    const uint32_t pm = io->lock();
    q->tail = q->head;
    memset((void *)q->gap, 0, sizeof q->gap);
    q->open = false;
    q->byed = false;
    q->cut = false;
    q->to_cat = false;
    io->unlock(pm);
}
