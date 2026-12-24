/* what pmr171_textrx_glue.c needs of UHSDR's headers, for test_textglue */
#ifndef TEXTGLUE_STUB_H
#define TEXTGLUE_STUB_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef float float32_t;
enum { DEMOD_CW = 2, LED_STATE_OFF = 0, LED_STATE_ON = 1, PSK_SPEED_31 = 0, PSK_SPEED_NUM = 3, PSK_OFFSET = 500, CW_DECODER_BLOCKSIZE_DEFAULT = 88 };
typedef struct { float sampling_freq, target_freq; uint8_t speed; int thresh; uint8_t blocksize, noisecancel_enable, spikecancel; bool use_3_goertzels, snap_enable, show_CW_LED; } cw_config_t;
struct stub_ts { uint32_t sysclock, cw_sidetone_freq; bool digi_lsb, cw_decoder_enable; int dmod_mode; };
struct stub_num { float value; };
extern struct stub_ts ts;
extern struct { uint32_t tune_new; } df;
extern struct { bool CW_signal; } ads;
extern struct stub_num rtty_speeds[], rtty_shifts[], psk_speeds[];
extern struct { int speed_idx, shift_idx; } rtty_ctrl_config, psk_ctrl_config;
void Board_RedLed(int s);
void UiDriver_TextMsgPutChar(char c);
#endif
