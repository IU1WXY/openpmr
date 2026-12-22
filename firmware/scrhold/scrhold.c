/* SPDX-License-Identifier: GPL-3.0-or-later
 * screen-hold: see scrhold.h. */
#include "scrhold.h"

static void scrhold_end(scrhold_t *h)
{
    h->active = 0u;
    h->idle = 0u;
    h->seen = 0u;
}

int scrhold_tick(scrhold_t *h, uint32_t now_ms, scrhold_finish_fn finish, void *ctx)
{
    const uint32_t w = h->hold;
    if (w == 0u)
    {
        scrhold_end(h);
        return 0;
    }
    if (w != h->seen)
    {
        h->seen = w;          /* a new request or a refresh: the 2 s count starts again */
        h->since_ms = now_ms;
    }
    if (now_ms - h->since_ms >= SCRHOLD_MAX_MS)
    {
        if (h->hold == w)
        {
            h->hold = 0u;     /* a value written since is a new request, kept for the next pass */
        }
        scrhold_end(h);
        h->expired++;
        return 0;
    }
    if (!h->active)
    {
        if (finish != 0)
        {
            finish(ctx);      /* the transfer in flight ends before the idle word is set */
        }
        h->active = 1u;
        h->holds++;
    }
    h->idle = w;
    return 1;
}

int scrhold_drop(scrhold_t *h)
{
    if (!h->active)
    {
        return 0;
    }
    h->dropped++;
    return 1;
}
