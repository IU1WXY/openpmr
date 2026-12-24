/* cat-cal-ram: a calibration value a host sets over CAT lasts until power-off and is never saved
 * (the owner, 22 Dec 2026). The live cell holds the host's value, so reads and the radio use it;
 * the hold keeps the value the store has, and a save (or the settings hash, so a host's change
 * starts no save) sees that one between cal_hold_view(h, true) and cal_hold_view(h, false).
 * A cell another path changed since the host's write (the user's menu, a settings load) is let go
 * at the next view, and its own value saves as before; cal_hold_drop lets one go at once (the
 * menu's own write, and each cell a settings load or "load defaults" sets, either of which may land
 * on the host's value). Cells are bytes of any table, or 32-bit values (cat-cal-fields): nothing
 * here knows the model or the band plan. */
#ifndef CAL_HOLD_H
#define CAL_HOLD_H

#include <stdbool.h>
#include <stdint.h>

#ifndef CAL_HOLD_MAX
#define CAL_HOLD_MAX 40u
#endif

typedef struct {
    volatile void *cell;
    int32_t saved;   /* the value before the first host write: what a save writes */
    int32_t host;    /* the host's last value: what the cell holds */
    bool wide;       /* a 32-bit cell; else a byte */
} cal_hold_ent;

typedef struct {
    cal_hold_ent e[CAL_HOLD_MAX];
    uint8_t n;
    bool viewing;
} cal_hold;

/* Sets *cell to v and holds it. False, with the cell unchanged, when the hold is full or in a view. */
bool cal_hold_set(cal_hold *h, volatile uint8_t *cell, uint8_t v);
/* A 32-bit cell a host's set has just changed through the setting's own path, which was `saved` before
 * (cal_hold_saved, asked first): holds it. False, with `saved` back in the cell, when it can't. */
bool cal_hold_keep32(cal_hold *h, volatile void *cell, int32_t saved);
/* What a save would write for a 32-bit cell: the value before the host's, else the cell's own. */
int32_t cal_hold_saved(const cal_hold *h, const volatile void *cell);
/* true: each held cell shows its saved value (cells changed by another path are let go first);
 * false: each held cell shows the host's value again. */
void cal_hold_view(cal_hold *h, bool saving);
void cal_hold_drop(cal_hold *h, const volatile void *cell);

#endif
