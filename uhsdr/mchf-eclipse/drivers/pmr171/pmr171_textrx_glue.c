/*
 * CW, RTTY and PSK31 receive on the PMR-171: our decoders (firmware/decrx/textrx.h) in place of
 * UHSDR's cw_decoder.c and the receive halves of rtty.c and psk.c. They run where UHSDR's ran, in
 * the audio interrupt on the 12 kHz block, and each character goes to the same two places: the
 * link (Pmr171KbdRx_Char) and the text box (UiDriver_TextMsgPutChar). The TX encoders are UHSDR's.
 */
#include "uhsdr_board.h"
#include "audio_driver.h"
#include "cw_decoder.h"
#include "rtty.h"
#include "psk.h"
#include "ui_driver.h"
#include "radio_management.h"
#include "pmr171_kbdrx_glue.h"
/* UHSDR's screen showed the speed here (defined before textrx.h, whose <stdbool.h> bool is not UHSDR's); the PMR-171's CW screen reads cw_decoder_config.speed (pmr171_uimodes_glue.c) */
void CwDecoder_WpmDisplayClearOrPrepare(bool prepare) { (void)prepare; }
void CwDecoder_WpmDisplayUpdate(bool force_update) { (void)force_update; }

#include "textrx.h"

/* the old decoder's settings: kept for the menu, the link and the store; ours reads speed out only */
cw_config_t cw_decoder_config = { .sampling_freq = 12000.0f, .target_freq = 750.0f, .speed = 25, .thresh = 32000,
    .blocksize = CW_DECODER_BLOCKSIZE_DEFAULT, .noisecancel_enable = 1, .spikecancel = 0, .use_3_goertzels = false,
    .snap_enable = true, .show_CW_LED = true };

static struct cwrx cw;
static struct rttyrx rt;
static struct pskrx psk;
static float cw_pitch;
static bool cw_up, psk_up;
static float psk_baud;
static struct rttyrx_cfg rt_cfg;
static bool rt_up;
static enum { FED_NONE, FED_RTTY, FED_PSK, FED_CW } fed;   /* the decoder that had the last audio */

static void put(uint8_t src, char c) { Pmr171KbdRx_Char(src, c); UiDriver_TextMsgPutChar(c); }
static void cw_char(void *u, char c) { (void)u; if (ts.cw_decoder_enable && ts.dmod_mode == DEMOD_CW) put(KBDRX_CW, c); }
static void rt_char(void *u, char c) { (void)u; put(KBDRX_RTTY, c); }
static void psk_char(void *u, char c) { (void)u; put(KBDRX_PSK, c); }

/* the sidetone pitch is read again on the next block */
void Pmr171TextRx_CwSet(void) { cw_pitch = 0.0f; }

/* CW, AM and SAM, as UHSDR's: the key state for the carrier snap and the LED; text only in CW with the decoder on */
void Pmr171TextRx_Cw(float32_t * const src, int16_t blockSize)
{
    static uint32_t when;
    const float pitch = (float)ts.cw_sidetone_freq;
    if (cw_up && (uint32_t)(ts.sysclock - when) > 20u) cwrx_drop(&cw);          /* another mode or a transmission between: 10 ms each */
    when = ts.sysclock;
    if (!cw_up) { cwrx_init(&cw, pitch, cw_decoder_config.speed, cw_char, NULL); cw_up = true; cw_pitch = pitch; }
    else if (cw_pitch != pitch) { cwrx_set_pitch(&cw, pitch); cw_pitch = pitch; }
    cwrx_settings(&cw, cw_decoder_config.blocksize, cw_decoder_config.noisecancel_enable, cw_decoder_config.spikecancel);
    cwrx_feed(&cw, src, (size_t)blockSize);
    fed = FED_CW;
    ads.CW_signal = cw.mark;
    if (ts.cw_decoder_enable && ts.dmod_mode == DEMOD_CW) {
        cw_decoder_config.speed = cwrx_wpm(&cw);
        if (cw_decoder_config.show_CW_LED) Board_RedLed(cw.mark ? LED_STATE_ON : LED_STATE_OFF);
    }
}

/* the dial has moved a little (1), a turn to centre a station: only what is in doubt is dropped. It has moved further than the AFC
 * reaches (3), to another station: the last letters come out, and the decoder starts afresh, as when the speed is changed. No audio has come for a while, in
 * another mode or a transmission (2): what waits is of another station, and is dropped */
#define DIAL_NEAR 50u                    /* Hz, PSKRX_AFC_SPAN */
static int elsewhere(void)
{
    static uint32_t dial, when;
    const int e = (uint32_t)(ts.sysclock - when) > 20u ? 2 : dial == df.tune_new ? 0 : (uint32_t)(df.tune_new - dial + DIAL_NEAR) > 2u * DIAL_NEAR ? 3 : 1;   /* 10 ms each */
    dial = df.tune_new; when = ts.sysclock;
    return e;
}

/* RTTY: the menu's speed and shift; mark is the higher RF tone, so the higher audio tone in USB and the lower in LSB */
void Pmr171TextRx_Rtty(float32_t * const src, int16_t blockSize)
{
    const struct rttyrx_cfg c = { .baud = rtty_speeds[rtty_ctrl_config.speed_idx].value,
        .shift = (float)rtty_shifts[rtty_ctrl_config.shift_idx].value, .mark_hz = 915.0f,
        .reverse = rttyrx_sideband_reverse(ts.digi_lsb), .usos = true };
    const int e = elsewhere();
    const bool anew = !rt_up || c.baud != rt_cfg.baud || c.shift != rt_cfg.shift || c.reverse != rt_cfg.reverse;
    if ((e == 3 || (anew && e != 2)) && fed == FED_RTTY) rttyrx_flush(&rt);    /* before the init: the last letters are the old speed's */
    if (anew) { rttyrx_init(&rt, &c, rt_char, NULL); rt_cfg = c; rt_up = true; }
    if (e > 1 || fed == FED_PSK || fed == FED_CW) rttyrx_drop(&rt);
    else if (e) rttyrx_moved(&rt);
    rttyrx_feed(&rt, src, (size_t)blockSize);
    fed = FED_RTTY;
}

/* PSK31, PSK63 and PSK125 (the menu's speed) at UHSDR's 500 Hz, the AFC within 50 Hz of it */
void Pmr171TextRx_Psk(float32_t * const src, int16_t blockSize)
{
    const float baud = (float)psk_speeds[psk_ctrl_config.speed_idx < PSK_SPEED_NUM ? psk_ctrl_config.speed_idx : PSK_SPEED_31].value;
    const int e = elsewhere();
    const bool anew = !psk_up || baud != psk_baud;
    if ((e == 3 || (anew && e != 2)) && fed == FED_PSK) pskrx_flush(&psk);
    if (anew) { pskrx_init(&psk, (float)PSK_OFFSET, psk_char, NULL); pskrx_set_baud(&psk, baud); psk_baud = baud; psk_up = true; }
    if (e > 1 || fed == FED_RTTY || fed == FED_CW) pskrx_drop(&psk);
    else if (e) pskrx_moved(&psk);
    pskrx_feed(&psk, src, (size_t)blockSize);
    fed = FED_PSK;
}

/* receive has stopped for a transmission (the audio interrupt, its first block): CW's, RTTY's and PSK31's last characters wait up to
 * a second in the decoder, and are printed now, not after the transmission */
void Pmr171TextRx_End(void)
{
    if (fed == FED_RTTY) rttyrx_flush(&rt);
    if (fed == FED_PSK) pskrx_flush(&psk);
    if (fed == FED_CW) cwrx_flush(&cw);
    fed = FED_NONE;
}
