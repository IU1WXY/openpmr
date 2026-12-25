/* SPDX-License-Identifier: GPL-3.0-or-later
 * usbkbd: what each key of a USB keyboard does, as the stock has them (docs/stock-firmware.md, USB
 * keyboard): F1-F10, ENTER and the arrows are front keys, TAB is the text modes' PTT, ALT+F1-F5 are
 * A-CALL 1-5, the rest is text. Portable C11 with no hardware deps; pmr171_usbkbd_glue.c applies it.
 */
#ifndef USBKBD_H
#define USBKBD_H

#include <stdint.h>

#define UKB_KEYS 6u              /* the keys a boot report holds */
enum { UKB_NONE = 0, UKB_KEY,    /* a front key's event: code (keys.h), is_long; row: the panel row it goes to, 0 the first */
       UKB_ACALL,                /* code: the slot, 1-5 */
       UKB_TX, UKB_ESC, UKB_BACK, UKB_TEXT };   /* TEXT: its letter, if it has one */
typedef struct { uint8_t kind, code, is_long, row; } ukb_act_t;
#define UKB_IFG_ROW 2u           /* IF gain's row in the RF and IF panel (test_usbkbd holds it to uikeys.c) */

/* What a key does as it goes down (a HID usage). The arrows give UKB_NONE: they are held keys (ukb_t.held). */
ukb_act_t ukb_key(uint8_t usage, int alt);

/* The letter ST's decoder gave for a key: 0 for anything the radio's texts can't hold (HOME gave a carriage return). */
char ukb_letter(uint8_t c);

#define UKB_Q    8u
#define UKB_TEXT_MAX 100u
typedef struct {
    uint8_t prev[UKB_KEYS];      /* the last report */
    uint8_t qh, qt, n;
    uint8_t esc;                 /* ESC is down in a report that counts no press (the first ones): a stop all the same */
    uint8_t seen;                /* 0 no report since the reset; 1 the first ones: what they have down was held already; 2 presses count */
    uint32_t since;              /* the first report's time, ms */
    uint32_t held;               /* the arrows held down, as front key bits */
    uint32_t old;                /* arrows down since those first reports: none until they are let go */
    ukb_act_t q[UKB_Q];          /* front keys and A-CALLs for the key scan */
    char text[UKB_TEXT_MAX];     /* CW letters that wait for TAB */
} ukb_t;

#define UKB_SETTLE_MS 500u       /* some keyboards answer the driver's first question with an empty report and name the held key in
                                  * the next one: how long after it a report still says what was held. The time is our choice */
void ukb_reset(ukb_t *k);        /* the keyboard is gone: nothing it did waits */
/* A report: the indexes of the keys that went down since the last one into fresh; returns how many. A
 * keyboard with too many keys down reports 1 in every place: that says nothing, and the last one stands.
 * What the first report after a reset has down (plugged in, or the radio switched on, with a key held), or one up to
 * UKB_SETTLE_MS after it, is no press until it is let go. now: a clock in ms that stands still while the
 * main loop does: a report read late then is not taken for a late one. */
unsigned ukb_report(ukb_t *k, const uint8_t keys[UKB_KEYS], uint8_t fresh[UKB_KEYS], uint32_t now);
int ukb_put(ukb_t *k, ukb_act_t a);    /* 0: full, the key is dropped */
int ukb_take(ukb_t *k, ukb_act_t *a);  /* 0: none */
int ukb_wait(ukb_t *k, char c);        /* 0: full */
char ukb_next(ukb_t *k);               /* the oldest waiting letter, taken; 0 none */
#endif
