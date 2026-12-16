/* Receive audio over the open protocol (oprxaudio.h). */
#include "oprxaudio.h"
#include <string.h>

#if defined(__GNUC__)
#define OPRXA_BARRIER() __asm__ __volatile__("" ::: "memory")
#else
#define OPRXA_BARRIER() do { } while (0)
#endif

void oprxa_set(struct oprxa *a, bool on)
{
    a->on = 0;                          /* the tap stops before the ring is reset */
    OPRXA_BARRIER();
    a->tail = a->head;
    a->fill = 0;
    a->phase = 0;
    a->acc = 0.0f;
    OPRXA_BARRIER();
    a->on = on ? 1u : 0u;
}

/* Per 48 kHz sample: one add; per 12 kHz sample: a multiply, two compares, a convert and two byte
 * stores; per 20 ms frame: a check of the ring and an index store. */
void oprxa_tap(struct oprxa *a, const float *x, unsigned n)
{
    if (!a->on)
        return;
    for (unsigned i = 0; i < n; i++) {
        a->acc += x[i];
        if (++a->phase < OPRXA_DECIM)
            continue;
        float v = a->acc * (1.0f / OPRXA_DECIM);
        a->acc = 0.0f;
        a->phase = 0;
        const int16_t s = v > 32767.0f ? 32767 : (v < -32768.0f ? -32768 : (int16_t)v);
        uint8_t *const p = &a->buf[a->head % OPRXA_SLOTS][a->fill * 2u];
        p[0] = (uint8_t)((uint16_t)s & 0xFFu);
        p[1] = (uint8_t)((uint16_t)s >> 8);
        if (++a->fill < OPRXA_FRAME)
            continue;
        a->fill = 0;
        const uint16_t c = a->counter++;
        if ((uint8_t)(a->head - a->tail) >= OPRXA_SLOTS - 1u) {
            a->full++;                  /* refilled in place: this frame is lost, its number skipped */
            continue;
        }
        a->num[a->head % OPRXA_SLOTS] = c;
        OPRXA_BARRIER();
        a->head++;
    }
}

unsigned oprxa_pump(struct oprxa *a, struct oproto_link *l, size_t room, size_t keep, unsigned max)
{
    unsigned sent = 0;
    while (max-- && a->tail != a->head) {
        OPRXA_BARRIER();
        const uint8_t slot = a->tail % OPRXA_SLOTS;
        if (room >= OPRXA_WIRE + keep) {
            struct oproto_msg m;
            memset(&m, 0, sizeof m);
            m.type = OP_AUDIO;
            m.u.audio.counter = a->num[slot];
            m.u.audio.format = OPRXA_FORMAT;
            m.u.audio.len = OPRXA_FRAME_BYTES;
            m.u.audio.samples = a->buf[slot];
            if (oproto_link_offer(l, &m, -1) == OPL_SENT) {
                sent++;
                room -= OPRXA_WIRE;
            } else {
                a->busy++;
                room = 0;
            }
        } else {
            a->busy++;                  /* skipped, never queued: the next frame is newer */
        }
        OPRXA_BARRIER();
        a->tail++;
    }
    a->sent += sent;
    return sent;
}

uint32_t oprxa_caps(uint8_t kind)
{
    return kind == OPL_BT ? 0u : OPROTO_CAP_AUDIO;
}

uint8_t oprxa_sub_rate(uint8_t kind, uint8_t rate)
{
    return rate && oprxa_caps(kind) ? (uint8_t)OPRXA_RATE : 0u;
}
