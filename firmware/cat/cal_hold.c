/* cat-cal-ram: calibration set over CAT held in RAM only (cal_hold.h). */
#include "cal_hold.h"

static int32_t cell_get(const volatile void *cell, bool wide)
{
    return wide ? *(const volatile int32_t *)cell : *(const volatile uint8_t *)cell;
}

static void cell_put(volatile void *cell, bool wide, int32_t v)
{
    if (wide)
        *(volatile int32_t *)cell = v;
    else
        *(volatile uint8_t *)cell = (uint8_t)v;
}

static void hold_remove(cal_hold *h, uint8_t i)
{
    h->e[i] = h->e[h->n - 1u];
    h->n--;
}

static bool hold_set(cal_hold *h, volatile void *cell, bool wide, int32_t v)
{
    if (!h || !cell || h->viewing)
        return false;
    uint8_t i = 0;
    while (i < h->n && h->e[i].cell != cell)
        i++;
    if (i < h->n && cell_get(cell, wide) != h->e[i].host) {
        hold_remove(h, i);   /* changed by another path since: its value is the saved one now */
        i = h->n;
    }
    if (i == h->n) {
        if (h->n >= CAL_HOLD_MAX)
            return false;
        h->e[i].cell = cell;
        h->e[i].wide = wide;
        h->e[i].saved = cell_get(cell, wide);
        h->n++;
    }
    h->e[i].host = v;
    cell_put(cell, wide, v);
    return true;
}

bool cal_hold_set(cal_hold *h, volatile uint8_t *cell, uint8_t v)
{
    return hold_set(h, cell, false, v);
}

bool cal_hold_keep32(cal_hold *h, volatile void *cell, int32_t saved)
{
    const int32_t v = cell_get(cell, true);
    cell_put(cell, true, saved);
    return hold_set(h, cell, true, v);
}

int32_t cal_hold_saved(const cal_hold *h, const volatile void *cell)
{
    const int32_t v = cell_get(cell, true);
    for (uint8_t i = 0; i < h->n; i++)
        if (h->e[i].cell == cell && h->e[i].host == v)
            return h->e[i].saved;
    return v;
}

void cal_hold_view(cal_hold *h, bool saving)
{
    if (!h || saving == h->viewing)
        return;
    for (uint8_t i = h->n; i-- > 0; ) {
        cal_hold_ent *e = &h->e[i];
        if (saving && cell_get(e->cell, e->wide) != e->host)
            hold_remove(h, i);
        else
            cell_put(e->cell, e->wide, saving ? e->saved : e->host);
    }
    h->viewing = saving;
}

void cal_hold_drop(cal_hold *h, const volatile void *cell)
{
    if (!h || h->viewing)
        return;
    for (uint8_t i = 0; i < h->n; i++)
        if (h->e[i].cell == cell) {
            hold_remove(h, i);
            return;
        }
}
