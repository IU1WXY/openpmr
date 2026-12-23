/* SPDX-License-Identifier: GPL-3.0-or-later
 * PMR-171 open firmware: the alert line of a page that covers the main screen (chan-draw-2).
 * A protection's trip, a refused key-up and "TX is on" are seen at once, whatever list, panel,
 * question or page is open. This says which text shows; the glue (pmr171_uikeys_glue.c) puts it in
 * the open page's line and gives the line back after it.
 *  - A trip or a refusal stays until a key pressed after it was up UK_ALERT_SEEN_MS, or the next
 *    key-up. The press that was refused, or that came as it tripped, doesn't take it away.
 *  - A warning given while keyed (the watt protection's V/UHF pass) goes with the key-up's end.
 *  - With neither, "TX is on" while keyed, unless the page shows its own TX mark.
 * _Bool, not stdbool.h: the fork has a bool of its own.
 * Header only, no hardware: built into the firmware and the host tests. */
#ifndef UK_ALERTLINE_H
#define UK_ALERTLINE_H
#include <stdint.h>
#include <string.h>

#define UK_ALERT_SEEN_MS 300u
#define UK_ALERT_MAX 47u          /* the longest text */
#define UK_ALERT_TX "TX is on"

typedef struct {
    char text[UK_ALERT_MAX + 1];
    uint32_t at;                  /* when it came */
    _Bool on, warn, tx;            /* text is up; it is the keyed warning; keyed as last told */
} uk_alert_t;

/* true: a new text; false: the same one again, or a warning under a trip's or a refusal's text */
static inline _Bool uk_alert_note(uk_alert_t *a, const char *txt, _Bool warn, uint32_t now)
{
    if (a->on && warn && !a->warn)
        return 0;
    if (a->on && a->warn == warn && strncmp(a->text, txt, UK_ALERT_MAX) == 0)
        return 0;
    strncpy(a->text, txt, UK_ALERT_MAX);
    a->text[UK_ALERT_MAX] = 0;
    a->at = now;
    a->on = 1;
    a->warn = warn;
    return 1;
}

/* a key went down */
static inline void uk_alert_key(uk_alert_t *a, uint32_t now)
{
    if (a->on && !a->warn && (uint32_t)(now - a->at) >= UK_ALERT_SEEN_MS)
        a->on = 0;
}

/* each pass: keyed or not */
static inline void uk_alert_tx(uk_alert_t *a, _Bool tx)
{
    if (tx && !a->tx && !a->warn)
        a->on = 0;            /* the next key-up */
    if (!tx && a->warn)
        a->on = a->warn = 0;
    a->tx = tx;
}

/* the text to show, NULL for none. own_tx: the page shows its own TX mark */
static inline const char *uk_alert_text(const uk_alert_t *a, _Bool own_tx)
{
    return a->on ? a->text : a->tx && !own_tx ? UK_ALERT_TX : NULL;
}

/* the page closed under a trip's or a refusal's text: taken once, for the main screen; NULL for none */
static inline const char *uk_alert_take(uk_alert_t *a)
{
    const _Bool had = a->on && !a->warn;
    a->on = a->warn = 0;
    return had ? a->text : NULL;
}
#endif
