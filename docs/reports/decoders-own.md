# decoders-own: CW, RTTY and PSK31 receive rewritten as ours (A2)

Branch `decoders-own` in both repositories; main 152d229e (decoders), c4d8cf00 (guard), 6c21518d (test); fork d1bb4bd88, 7cf2aa89f, facf65192. Base main 4762befe, fork 08566dd3 (merge 28). Opus high, budget 60.

- Old, from the code. All three ran per sample in the audio interrupt on the 12 kHz block, only when the decimated rate is 12 kHz (audio_driver.c:2505); text to `Pmr171KbdRx_Char` (the link) and `UiDriver_TextMsgPutChar` (the box). CW: a Goertzel at the sidetone pitch on blocks of `blocksize` (cw_decoder.c:72, :386), called in CW, AM and SAM (audio_driver.c:2518), text only with the decoder on in CW (cw_decoder.c:358), red LED (:324); settings thresh, blocksize, noise and spike cancel, 3 Goertzels, snap, LED. RTTY: mark 915 Hz, space 915 + shift (rtty.c:416-440), shift and speed from the menu, no polarity setting, so mark is the lower audio tone in USB as in LSB. PSK31: carrier fixed at 500 Hz (psk.h:17); the AFC's correction is set to 0 (psk.c:670); no symbol timing (psk.c:546 TODO). Why PSK31 from a client showed nothing: the code decodes only a signal within a few Hz of 500 Hz audio. Whether that was the cause on the radio is not known.
- Brief vs code: `uhsdr_digi_buffer.c` is the TX and keyboard buffer (cw_gen.c, psk.c TX, cwtext glue), not receive. It stays with the TX encoders.
- New: `firmware/decrx/textrx.h`, `cwrx.c`, `rttyrx.c`, `pskrx.c`, `varicode.inc`. A script checked the 128 varicode codes against UHSDR's table: all equal. Each decoder takes 12 kHz blocks: one oscillator and a sum each sample, the rest at 500, 1500 or 250 Hz.
  - CW: a 40 Hz envelope, a noise floor learned only in the gaps, a blanker for crashes (8 times the mean, 2 ms hold), and a quarter-dit debounce. The speed comes from dit and dah pairs, 5 to 50 WPM.
  - RTTY: each tone filtered on its own; ATC against each tone's level; a squelch on the stronger tone over the weaker; a start bit, then the middle half of each bit; FIGS, LTRS and unshift on space.
  - PSK31: a cos² matched filter, timing from the strongest of 8 phases, AFC from the squared signal (±50 Hz), and a DCD on symbol quality.
- Fork: `pmr171_textrx_glue.c` sits where the old code was called and puts text in the same two places. `cw_decoder.c` is out of the build (Makefile). The receive halves of `rtty.c` and `psk.c` are under `#ifndef PMR171_BOARD`. The CW names go to ours through two macros in `cw_decoder.h`, and the panelsim stub needed no change. Guard: `RttyDecoder_demodulator`, `CwDecode_Filter_Set`, `psk_varicode` (A2).
- Defaults I chose: RTTY polarity follows the sideband (`reverse = !ts.digi_lsb`: mark is the higher RF tone, which is the usual practice); USOS on. PSK31 stays at 500 Hz. The CW pitch is the sidetone. PSK63 and PSK125 are no longer decoded.
- For review: the PSK31 TX now reads our table, which covers characters 0-127. Characters 128-255 go as '?' (the old table had 256 entries). The old CW settings (thresh, blocksize, noise and spike cancel, 3 Goertzels, snap) now do nothing, so `development/hidden-settings.md` is out of date.
- Host test `test_textrx` (`make -C firmware run-textrx`), 0 failed on 6c21518d. Each column is the share of the text decoded, by SNR in 2500 Hz:

| SNR dB | +10 | +5 | 0 | -5 | -10 | -15 |
|---|---|---|---|---|---|---|
| CW 20 WPM | 1.00 | 1.00 | 1.00 | 0.50 | 0.17 | 0.08 |
| RTTY 45.45/170 | 1.00 | 1.00 | 1.00 | 0.92 | 0.08 | 0 |
| RTTY 50/450 | 1.00 | 1.00 | 1.00 | 0.88 | 0.04 | 0 |
| PSK31 (5 dB lower: +5 .. -20) | 1.00 | 1.00 | 1.00 | 0.71 | 0 | 0 |

  Also checked: CW at 5 and 50 WPM and from 15 to 35 WPM; CW in QRN (crashes 30 times the signal); 20 s of noise gives ≤10 characters for each decoder; CW pitch right and 300 Hz off; RTTY reversed with the setting on and off, USOS on and off, figures, and a mark 15 dB under space; PSK31 at ±30 Hz (the AFC lands within 3 Hz) and from each of the 8 symbol phases. Each test failed with its key line taken out (job script `mut.sh`): pair, floor, blank, figures, reverse, atc, afc, timing. Not caught: the slow speed update (`key: speed`) and the floor's clip (`key: qrn`). The pair rule and the blanker cover them in these tests. The old decoders were not run beside ours: they need UHSDR's DDS, filters and screen on the host.
- Run time: on the host, 35, 40 and 28 ns a sample (CW, RTTY, PSK31). Counted: about 8, 11 and 7 multiplies a sample. The old PSK31 used about 14 multiplies plus a 24-step search a sample (psk.c:615-690), so ours costs less. Old RTTY and CW were not counted. CW is probably dearer than a Goertzel by count. Not measured on the device.
