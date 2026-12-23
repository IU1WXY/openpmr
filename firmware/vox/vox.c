/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "vox.h"
#include <string.h>

void vox_init(struct vox *v)
{
    memset(v, 0, sizeof *v);
}

void vox_start_lock(struct vox *v)
{
    v->locked = VOX_LOCK_START;
    v->quiet = 0;
}

void vox_off_lock(struct vox *v)
{
    v->locked = VOX_LOCK_ENDED;
}

uint8_t vox_peak_level(const int16_t *s, unsigned n)
{
    uint32_t peak = 0;
    for (unsigned i = 0; i < n; i++) {
        const int32_t x = s[i];
        const uint32_t a = (uint32_t)(x < 0 ? -x : x);
        if (a > peak) peak = a;
    }
    return (uint8_t)((peak * 100u + 32767u) >> 15);   /* rounded up: any peak over 98 % reads 99 or more */
}

uint8_t vox_level(const struct vox *v)
{
    return v->count ? (uint8_t)(v->sum / v->count) : 0u;
}

uint8_t vox_locked(const struct vox *v)
{
    return v->locked;
}

static void put(struct vox *v, uint8_t level)
{
    if (level > 100u) level = 100u;
    if (v->count == VOX_WINDOW)
        v->sum = (uint16_t)(v->sum - v->ring[v->idx]);
    else
        v->count++;
    v->ring[v->idx] = level;
    v->sum = (uint16_t)(v->sum + level);
    v->idx = (uint8_t)((v->idx + 1u) % VOX_WINDOW);
}

static void clear_window(struct vox *v)
{
    v->sum = 0; v->idx = 0; v->count = 0;
}

enum vox_act vox_tick(struct vox *v, const struct vox_in *in, unsigned packets, uint8_t level)
{
    if (packets) {
        v->idle = 0;
        for (unsigned i = packets < VOX_WINDOW ? packets : VOX_WINDOW; i; i--)
            put(v, level);
    } else if (v->idle < VOX_STALL) {
        v->idle++;
    }
    if (v->idle >= VOX_STALL)
        clear_window(v);   /* stream stopped: its old level must not hold TX */

    const int on = in->enable && in->threshold;
    const int active = on && in->usb_source && in->usb_up && v->idle < VOX_STALL;
    const int over = active && vox_level(v) > in->threshold;
    /* a click lifts the average for up to VOX_WINDOW packets, but is one loud tick: count those */
    if (active && packets && level > in->threshold)
        v->rise = v->rise < VOX_ATTACK ? (uint8_t)(v->rise + 1u) : v->rise;
    else if (!over)
        v->rise = 0;

    if (v->keyed) {
        v->tail = VOX_TAIL;                /* the unkey below is VOX's own, not another path's TX */
        if (!on || !in->usb_source) {      /* VOX off, another source */
            v->keyed = 0; v->locked = VOX_OPEN; v->hang = 0;
            return in->tx_on || in->pending ? VOX_UNKEY : VOX_NONE;
        }
        if (!in->tx_on && !in->pending) {  /* refused, tripped, timed out: drop, lock until VOX off */
            v->keyed = 0; v->locked = VOX_LOCK_ENDED; v->hang = 0;
            return VOX_NONE;
        }
        if (!in->usb_up) {                 /* USB gone: released, and quiet first once it is back */
            v->keyed = 0; v->hang = 0;
            vox_start_lock(v);
            return VOX_UNKEY;
        }
        if (over) {
            v->hang = 0;
        } else if (++v->hang >= VOX_HANG) {
            v->keyed = 0; v->hang = 0;
            return VOX_UNKEY;
        }
        if (in->ms - v->since >= VOX_RUN_MS) {   /* sound that doesn't stop, and no TX timer ended it */
            v->keyed = 0; v->hang = 0;
            v->locked = VOX_LOCK_QUIET; v->quiet = 0;
            return VOX_UNKEY;
        }
        return VOX_NONE;
    }
    if (!in->tx_on)
        v->tail = 0;
    if (!on && v->locked == VOX_LOCK_QUIET)
        v->locked = VOX_OPEN;
    if (on && !in->usb_up && (v->locked == VOX_OPEN || v->locked == VOX_LOCK_QUIET))
        vox_start_lock(v);
    if (v->locked == VOX_LOCK_START) {
        if (!in->usb_up || vox_level(v) > in->threshold)
            v->quiet = 0;
        else if (v->quiet < VOX_START_QUIET)
            v->quiet++;
        if (!on || v->quiet >= VOX_START_QUIET)
            v->locked = VOX_OPEN;
        return VOX_NONE;
    }
    if (v->locked == VOX_LOCK_ENDED) {
        if (!in->enable) v->locked = VOX_OPEN;   /* only the operator's off clears it */
        return VOX_NONE;
    }
    if (in->tx_on) {               /* another path's TX: nothing until the sound has been quiet after it */
        if (v->tail) v->tail--;    /* VOX's own unkey, still under way */
        else if (on) { v->locked = VOX_LOCK_QUIET; v->quiet = 0; }
        return VOX_NONE;
    }
    if (v->locked == VOX_LOCK_QUIET) {
        v->quiet = vox_level(v) > in->threshold ? 0u : (uint16_t)(v->quiet + 1u);
        if (v->quiet >= VOX_HANG)
            v->locked = VOX_OPEN;
        return VOX_NONE;
    }
    if (over && v->rise >= VOX_ATTACK && !in->pending) {
        v->keyed = 1; v->hang = 0; v->since = in->ms;
        return VOX_KEY;
    }
    return VOX_NONE;
}
