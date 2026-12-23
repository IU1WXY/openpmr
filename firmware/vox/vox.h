/* SPDX-License-Identifier: GPL-3.0-or-later
 * PMR-171 open firmware: VOX on USB audio, as the stock's VOX_EN and
 * VOX_THRESHOLD.  Portable C11, no hardware.  The glue polls it every 10 ms
 * from the main loop with the USB audio packets that came in since the last
 * tick and their level; a VOX_KEY goes through the same TX request and TX
 * check as CAT TX, so the hardware bound, TX lock and region lock all apply.
 *
 * Level: a packet's peak as 0-100 % of full scale, rounded up (vox_peak_level).
 * VOX keys at the VOX_ATTACK'th tick whose packet is over the threshold (1-100; 0 is
 * off, 100 is never passed), with the average over the last VOX_WINDOW packets over it
 * too; a quieter tick starts the count again unless the average is still over.  So a
 * click doesn't key, and a send loses that long at its start.  It releases VOX_HANG ticks after the average is back at or under it.
 * Only while the TX source is USB audio and USB is up.  A key-up that did not
 * happen (refused, or TX ended by a trip, the TX timer or anything else) clears
 * the request and locks VOX: it stays locked, however the audio comes and goes,
 * until the operator turns VOX off and on again (a tick with enable 0), so the
 * TX timer, when it is on, bounds a stuck source.  With it off, VOX ends its own
 * key-up after VOX_RUN_MS and waits for quiet.
 *
 * After another path's TX (CAT, the app, the mic, TUNE), however it ended, VOX waits
 * for quiet too: VOX_HANG ticks in a row at or under the threshold, or with no audio
 * sent, as for its own release.  So a TX-off is a TX-off while the PC still plays.
 * VOX off or level 0 ends that wait.
 *
 * Start-up: VOX is a saved setting, so after a crash or a supply dip a PC that is
 * still playing would key the radio by itself.  With vox_start_lock VOX starts
 * locked, and this lock also opens by itself, once USB has been up and the level at
 * or under the threshold (or no audio sent at all) for VOX_START_QUIET ticks in a
 * row.  USB going away sets it again, VOX's own TX at that moment ended first.  VOX
 * off or level 0 clears it as well, so turning VOX on later works as it does without
 * it.  After a reset that cut any TX short the glue takes vox_off_lock instead: the
 * lock a trip leaves, which quiet doesn't open.
 */
#ifndef VOX_H
#define VOX_H
#include <stdint.h>

#define VOX_WINDOW            50u   /* packets averaged, as the stock */
#define VOX_HANG              50u   /* ticks under the threshold before release */
#define VOX_STALL             5u    /* ticks with no packet: the stream stopped */
#define VOX_ATTACK            6u    /* loud ticks (60 ms) before keying; a choice, not measured */
#define VOX_TAIL              20u   /* ticks for VOX's own unkey to finish; TX after that is another path's */
#define VOX_RUN_MS            180000u  /* VOX's longest key-up; the TX timer's longest is 60 s, so this ends one only with it off */
#define VOX_START_QUIET       300u  /* ticks (3 s) of quiet that open the start-up lock; a choice, not measured */
#define VOX_THRESHOLD_MAX     100u
#define VOX_THRESHOLD_DEFAULT 10u   /* about -20 dBFS peak; settings-trace-5 found no stock default */
#define VOX_ENABLE_DEFAULT    0u    /* off */

struct vox {
    uint8_t ring[VOX_WINDOW];
    uint16_t sum;
    uint8_t idx, count;
    uint8_t idle;      /* ticks since the last packet */
    uint8_t hang;
    uint8_t keyed;     /* VOX asked for TX and holds it */
    uint8_t locked;    /* enum vox_lock */
    uint8_t rise;      /* loud ticks so far, up to VOX_ATTACK */
    uint8_t tail;      /* ticks left for VOX's own unkey to finish */
    uint16_t quiet;    /* the locks quiet opens: ticks of quiet so far */
    uint32_t since;    /* ms at VOX's key-up */
};

enum vox_lock {
    VOX_OPEN = 0,
    VOX_LOCK_ENDED,    /* a key-up failed or TX was ended: wait for VOX off */
    VOX_LOCK_START,    /* start-up, or USB went away: wait for quiet, or VOX off */
    VOX_LOCK_QUIET     /* another path's TX, or VOX_RUN_MS up: wait for a short quiet, or VOX off */
};

struct vox_in {
    uint8_t enable;     /* VOX on */
    uint8_t threshold;  /* 0-100, 0 off */
    uint8_t usb_source; /* the TX audio source is USB audio */
    uint8_t usb_up;     /* the USB device is configured */
    uint8_t tx_on;      /* the radio is transmitting */
    uint8_t pending;    /* a TX request is waiting to be checked */
    uint32_t ms;        /* a running ms clock */
};

enum vox_act { VOX_NONE = 0, VOX_KEY, VOX_UNKEY };

void vox_init(struct vox *v);
/* After vox_init, at start-up: locked until the audio has been quiet. */
void vox_start_lock(struct vox *v);
/* After vox_init, at a start-up after a reset in TX: locked until VOX is turned off. */
void vox_off_lock(struct vox *v);
uint8_t vox_peak_level(const int16_t *s, unsigned n);
uint8_t vox_level(const struct vox *v);
/* Not 0 while locked (enum vox_lock): after a failed or ended key-up until VOX is
 * turned off, or since start-up, USB's return or another path's TX until the audio has
 * been quiet. */
uint8_t vox_locked(const struct vox *v);
/* packets: USB audio packets since the last tick, each taken at level. */
enum vox_act vox_tick(struct vox *v, const struct vox_in *in, unsigned packets, uint8_t level);

#endif /* VOX_H */
