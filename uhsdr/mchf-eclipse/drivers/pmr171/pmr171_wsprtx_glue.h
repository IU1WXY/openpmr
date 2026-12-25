/* PMR-171: sending WSPR beacons from the radio (firmware/wspr/wspr_tx.c), in pmr171_wspr_glue.c. The FT8 glue ticks it and its TX audio
 * hook takes its samples; the WSPR page sets it. Off at each power-up: nothing here is saved. */
#ifndef PMR171_WSPRTX_GLUE_H
#define PMR171_WSPRTX_GLUE_H
#include <stdint.h>

struct pmr171_wsprtx_view {
    char     call[12], grid[5];
    uint8_t  every, next;        /* one slot in every, 0 off; one beacon asked for */
    uint8_t  run;                /* enum wsprt_run */
    uint8_t  dbm_user;           /* the power figure is the user's */
    int8_t   dbm;                /* the message's, -1 not known */
    char     by[20];             /* where it comes from: "5W", "by the meter", "yours" */
    uint16_t tone;               /* the user's, 0 a free one */
    uint16_t air_hz;             /* this beacon's or the last one's, 0 none yet */
    uint16_t sent;
    int32_t  until_s, left_s;    /* to the next beacon's audio, -1 none; of the one on the air */
    const char *no;              /* why it can't send now, NULL when it can */
};
#ifdef PMR171_RX_ONLY
#define Pmr171WsprTx_Keyed()   ((_Bool)0)
#define Pmr171WsprTx_Sending() ((_Bool)0)
#else
_Bool Pmr171WsprTx_Keyed(void);                  /* from the key-up asked for until its unkey */
_Bool Pmr171WsprTx_Sending(void);                /* on: a beacon under way, or slots to come. A PTT press in the wait
                                                  * is no stop but the operator's own key-up: Pmr171Ft8_Sending asks Keyed */
uint8_t  Pmr171WsprTx_Audio(void);               /* the audio interrupt: 0 none, 1 silence, 2 its samples */
uint32_t Pmr171WsprTx_Fill(float *out, uint32_t n);
void Pmr171WsprTx_Tick(uint32_t now, int64_t off);   /* each main-loop pass, off to UTC */
const char *Pmr171WsprTx_Every(uint8_t every);   /* 0 (off), 2, 3, 5 or 10: NULL, or why not */
const char *Pmr171WsprTx_Next(void);             /* one beacon in the next slot: NULL, or why not */
void Pmr171WsprTx_ToneStep(int d);               /* a free one, then 1410 to 1590 Hz by 5 */
void Pmr171WsprTx_PowerStep(int d);              /* the radio's, then 0 to 43 dBm */
void Pmr171WsprTx_View(struct pmr171_wsprtx_view *v);
/* a key's event: 1 when it only stopped a beacon. on_screen: the WSPR page is up with nothing over it */
int  Pmr171WsprTx_PanelKey(unsigned key, int is_long, int on_screen);
_Bool Pmr171WsprTx_Ended(const char **why);      /* it went off, or a "next" was sent (*why NULL): once */
#endif
#endif
