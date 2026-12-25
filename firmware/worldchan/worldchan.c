/* SPDX-License-Identifier: GPL-3.0-or-later
 * The world's channel lists as the radio reads them (worldchan.h). In flash bank 2 with its table: main loop only, and
 * nothing the TX check calls may come here (tools/check-pmr171-layout.sh check 5). */
#include "worldchan.h"
#include <stdio.h>
#include <string.h>
#include "cat_proto.h"
#include "memmap.h"

uint16_t wc_last[WC_LAST_WORDS];

static const uint8_t cat_of[] = { CAT_M_NFM, CAT_M_WFM, CAT_M_AM, CAT_M_USB, CAT_M_LSB, CAT_M_CWR };   /* by wc_mode_t, as the app's copy */

/* The run a built-in address is in, and its place in that run; NULL: no such channel */
static const wc_run_t *run_of(uint16_t idx, unsigned *at)
{
    const unsigned s = (idx >> 8) & 0x7Fu;
    unsigned n = idx & 0xFFu;
    if (!wc_is(idx) || s >= wc_nsets || n >= wc_sets[s].channels) return NULL;
    const wc_run_t *r = &wc_runs[wc_sets[s].first_run];
    while (n >= r->count) n -= r++->count;
    *at = n;
    return r;
}

/* A run's text with the channel's number in it; returns the string after it */
static const char *say(char *out, size_t size, const char *p, unsigned no)
{
    size_t n = 0;
    out[0] = 0;
    for (; *p; p++) {
        if (n + 1u >= size) continue;
        const int w = *p <= 4 ? snprintf(out + n, size - n, "%0*u", (int)*p, no) : snprintf(out + n, size - n, "%c", *p);
        n = w > 0 && n + (size_t)w < size ? n + (size_t)w : size - 1u;
    }
    return p + 1;
}

static uint32_t mix(uint32_t h, const void *p, size_t n)   /* FNV-1a */
{
    for (const uint8_t *b = p; n--; b++) h = (h ^ *b) * 16777619u;
    return h;
}

/* wc_last's third word: the mode in bits 0-2, over it 13 bits that tell two channels on one frequency and mode apart:
 * the list's name and areas, the number, the place, the name, the second frequency and the tone */
static uint16_t check_of(uint16_t idx, const wc_run_t *r, unsigned at)
{
    char no[WC_NO_LEN + 1], name[CHAN_NAME_LEN + 1];
    const char *place = say(name, sizeof name, say(no, sizeof no, &wc_text[r->text], r->first_no + at), r->first_no + at);
    const char *title = wc_title(idx);
    const uint8_t v[6] = { wc_sets[(idx >> 8) & 0x7Fu].areas, (uint8_t)r->split_hz, (uint8_t)(r->split_hz >> 8), (uint8_t)(r->split_hz >> 16), (uint8_t)(r->split_hz >> 24), (uint8_t)WC_TONE(r->bits) };
    uint32_t h = mix(2166136261u, title, strlen(title) + 1u);
    h = mix(mix(mix(h, no, strlen(no) + 1u), name, strlen(name) + 1u), place, strlen(place) + 1u);
    h = mix(h, v, sizeof v);
    return (uint16_t)(((h ^ (h >> 13) ^ (h >> 26)) & 0x1FFFu) << 3 | WC_MODE(r->bits));
}

static uint32_t last_hz(void) { return (uint32_t)wc_last[1] << 16 | wc_last[0]; }

bool wc_has(uint16_t idx)
{
    unsigned at;
    if (idx == WC_KEPT) return last_hz() >= 100000u && last_hz() <= 2000000000u && (wc_last[2] & 7u) < sizeof cat_of;
    return run_of(idx, &at) != NULL;
}

const chan_record_t *wc_get(uint16_t idx)
{
    static chan_record_t c;
    if (idx < CHAN_COUNT) return chan_get(idx);
    memset(&c, 0, sizeof c);                          /* no such channel: a record not in use, never channel 1000's */
    unsigned at = 0;
    const wc_run_t *r = run_of(idx, &at);
    if (idx == WC_KEPT && wc_has(idx)) {
        c.rx_hz = c.tx_hz = last_hz();
        c.rx_mode = c.tx_mode = cat_of[wc_last[2] & 7u];
    } else if (r) {
        char no[WC_NO_LEN + 1], name[CHAN_NAME_LEN + 1];
        (void)say(name, sizeof name, say(no, sizeof no, &wc_text[r->text], r->first_no + at), r->first_no + at);
        memcpy(c.name, name, strlen(name));
        c.rx_hz = r->rx_hz + at * r->step_hz;
        c.tx_hz = c.rx_hz + (uint32_t)r->split_hz;    /* one frequency: TX on the RX's */
        c.rx_mode = c.tx_mode = cat_of[WC_MODE(r->bits)];
        c.flags = (r->split_hz ? CHAN_FLAG_SPLIT : 0u) | ((r->bits & WC_DATA) ? CHAN_FLAG_SKIP : 0u);
        const uint16_t dhz = wc_tones[WC_TONE(r->bits)];
        for (uint32_t i = 1; dhz && i <= MEMMAP_TONES; i++) if (memmap_tone_dhz(i) == dhz) c.tx_ctcss = i;
    }
    return &c;
}

void wc_number(uint16_t idx, char out[WC_NO_LEN + 1])
{
    unsigned at = 0;
    const wc_run_t *r = run_of(idx, &at);
    out[0] = 0;
    if (r) (void)say(out, WC_NO_LEN + 1u, &wc_text[r->text], r->first_no + at);
}

const char *wc_title(uint16_t idx)
{
    unsigned at;
    return run_of(idx, &at) ? &wc_text[wc_sets[(idx >> 8) & 0x7Fu].name] : "";
}

uint16_t wc_step(uint16_t idx, int delta)
{
    unsigned at;
    if (!run_of(idx, &at)) return idx;
    const int n = wc_sets[(idx >> 8) & 0x7Fu].channels;
    return (uint16_t)((idx & 0xFF00u) | (unsigned)((((idx & 0xFF) + delta) % n + n) % n));
}

void wc_last_set(uint16_t idx)
{
    unsigned at = 0;
    if (idx == WC_KEPT) return;                       /* already what the words hold */
    const wc_run_t *r = run_of(idx, &at);
    const uint32_t hz = r ? r->rx_hz + at * r->step_hz : 0u;
    wc_last[0] = (uint16_t)hz;
    wc_last[1] = (uint16_t)(hz >> 16);
    wc_last[2] = r ? check_of(idx, r, at) : 0u;
}

uint16_t wc_last_find(void)
{
    if (!wc_has(WC_KEPT)) return WC_NONE;
    const uint32_t hz = last_hz();
    for (unsigned s = 0; s < wc_nsets; s++) {
        unsigned n = 0;
        for (unsigned k = 0; k < wc_sets[s].runs; k++) {
            const wc_run_t *r = &wc_runs[wc_sets[s].first_run + k];
            for (unsigned i = 0; i < r->count; i++, n++)
                if (r->rx_hz + i * r->step_hz == hz && WC_MODE(r->bits) == (wc_last[2] & 7u)
                    && check_of(WC_ADDR(s, n), r, i) == wc_last[2]) return WC_ADDR(s, n);
        }
    }
    return WC_KEPT;
}
