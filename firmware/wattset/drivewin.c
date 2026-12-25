/* drivewin: the drive windows a steady carrier stays out of (drivewin.h). */
#include "drivewin.h"
#include <stddef.h>
#include "eepromcal.h"

static const dwin_row_t rows[] = {
    /* 17 m. At the unit's own 80 m bias (100 percent) this window was gone at 12.0 V; a weaker one from 0.069 or under to
     * 0.081 was left, whose lower end wasn't read: to read, and give a row, before 17 m gets any percentage */
    { EEPROMCAL_MODEL_PMR171, 2u, 1u, 18068000u, 18168000u, { 792u, 1089u, 1320u }, 100u, { 0u, 0u, 0u } },
    /* 12 m: never read with more bias */
    { EEPROMCAL_MODEL_PMR171, 2u, 1u, 24890000u, 24990000u, { 792u, 990u, 1380u }, 0u, { 0u, 0u, 0u } },
};

const dwin_row_t *dwin_row(uint8_t model, uint8_t variant, uint8_t range, uint32_t hz)
{
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++)
        if (rows[i].model == model && rows[i].variant == variant && rows[i].range == range
                && hz >= rows[i].from_hz && hz <= rows[i].to_hz)
            return &rows[i];
    return NULL;
}

float dwin_drive(const dwin_row_t *r, uint8_t bias_pct, uint16_t supply_10mv, float drive)
{
    if (r == NULL || !(drive > 0.0f && drive < 1.0f))
        return drive;
    const int read = supply_10mv >= DWIN_MIN_10MV;
    const dwin_win_t *w = read && r->bias_pct != 0u && bias_pct >= r->bias_pct ? &r->bias : &r->own;
    const uint16_t d = (uint16_t)(drive * 10000.0f + 0.5f);     /* a step's drive on an edge is the edge */
    if (d <= w->lo || d >= w->hi || (read && w->clear_10mv != 0u && supply_10mv > w->clear_10mv))
        return drive;
    const float lo = (float)w->lo / 10000.0f;
    return lo < drive ? lo : drive;
}

void dwin_note(dwin_key_t *k, int keyed, float set, float got, float now)
{
    if (!keyed)
        *k = (dwin_key_t){ 0 };
    if (!(got < set)) {
        k->put = 0.0f;
        return;
    }
    /* keyed, a call that may not raise the factor (a recall, a move) must not raise it later either */
    const float most = !keyed ? set : k->put > 0.0f ? k->from : now;
    k->from = most < set ? most : set;
    k->put = got;
}

void dwin_read(dwin_key_t *k, uint32_t v10mv)
{
    k->v[k->at] = v10mv > 0xFFFFu ? 0u : (uint16_t)v10mv;
    k->at = (uint8_t)((k->at + 1u) % DWIN_READS);
    if (k->n < DWIN_READS)
        k->n++;
}

uint16_t dwin_supply(const dwin_key_t *k)
{
    uint16_t v = k->v[0];
    if (k->n < DWIN_READS || k->fell)
        return 0u;
    for (unsigned i = 1; i < DWIN_READS; i++)
        if (k->v[i] < v)
            v = k->v[i];
    return v;
}

float dwin_after(dwin_key_t *k, float now, float got)
{
    if (got < now) {
        k->fell |= k->lifted;
        return got;
    }
    const float up = got < k->from ? got : k->from;
    if (k->fell || !(k->put > 0.0f) || now < k->put || now > k->put || !(up > now))
        return now;
    k->lifted = 1u;
    return up;
}
