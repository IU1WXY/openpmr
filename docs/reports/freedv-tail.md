# freedv-tail: the last words of a FreeDV over (25 Dec 2026)

Branch `freedv-tail` from `voice-limiter` (604bcb26a). Code at fe12859fd. No radio, no firmware build.

## What the radio did (read at 604bcb26a)
- Mic PTT: up for 30 ms in the 10 ms PTT handler (`RadioManagement_HandlePttOnOff`), then `RadioManagement_SwitchTxRx(TRX_MODE_RX)`. CAT, RTS, the app and VOX ask with `RadioManagement_Request_TxOff`, taken at the next main-loop pass, with no wait.
- The switch to receive mutes the audio, takes the PA bias off, waits two audio blocks, then switches. Nothing looked at FreeDV's buffers: two coded frames and the part frame were dropped at the next key-up.
- A lost link, a closed port and the app's PTT off all used the same request, so the handler could not tell a release from a stop.

## What it does now
- Whoever asks for TX off right after a plain release says so (`RadioManagement_Released`): the CAT and FT-817 PTT-off commands, RTS let go, the app's PTT off, the Bluetooth mic's release, VOX's 0.5 s of quiet. The mic's PTT line counts as one when the line keyed TX. Every request without that call ends TX at once, so a path I missed behaves as before.
- After a release the microphone is off, the part frame is filled with silence and coded, what waits goes out, then 8 blocks (5.3 ms) of silence empty the filters, then the unkey. The cap is three frames and 10 ms on SysTick, looked at every 10 ms: 490 ms in 700D, 130 in 1600.
- At once, also inside the tail: a trip and the TX timer (they switch to receive themselves, and TX counts as keyed until then), TX lock and the TX range (asked each pass), the PTT press that stops a send, ESC, another mode or codec, the link that keyed the over gone (USB or Bluetooth), the app's Stop once it sends its FT8, JS8, text or SSTV stop.
- Keying again inside the tail: receive first, then a new key-up through every check, at the next pass. The app can key in it too; it was refused as "another source".
- The screen and the links read TX from `ts.txrx_mode`, which stays TX until the switch.
- VOX no longer takes the tail for another path's TX (it would have locked for 3 s of quiet).

## What to know
- Mode, VFO, split and CAT frequency changes are refused while TX is on, as before, so for up to 0.5 s after a release in FreeDV too. A dial move the TX check refuses unkeys at once, as before.
- The app's PTT off is the same message for letting go and for its Stop: with nothing else sent after it, that Stop gets the last words too.
- VOX: sound that comes back inside the tail keys the next over after it, not inside it.
- The voice keyer's clip in FreeDV, and TAB on a USB keyboard, still end at once: the brief names mic, CAT, link and VOX.
- The coder's own time in 700D is not known. It adds to the delay, so where the part frame is nearly empty the cap could cut the end of the last frame. Timing it on the radio settles it.
- The Bluetooth mic's release has no test row of its own.

## Tests (at 3cb64b07e; `test_fdvtail` at fe12859fd, which changes only that test)
- `test_fdvtail`, new, on the fork's own text: fdvtail: 1600, the longest tail 126 ms; fdvtail: 700D, the longest tail 480 ms; fdvtail: 3953 checks, 0 failed.
- Each of 25 rules undone once in a copy (built, ran, exit 1): 24 caught at 3cb64b07e. The other, TX kept up to the cap though all is sent, passed; a new check, that TX ends within 18 ms of the frame's end, catches it at fe12859fd. The 24 were not run again.
- Also: `test_vox` ok; `test_vox_glue` ok; `test_vox_glue_rx` ok; `test_fdvframe` 226 checks; `test_pttrefuse` 2493 checks; `test_tuneoff` 1225 checks; `test_pttover` 1936 checks; `test_pttkey` 941 checks; `test_catptt_glue` ok; `test_usbrx_glue` 1192 checks; `test_usbq` 419 checks; `test_linkburst_glue` 1005 checks; `test_linktxoff_glue` 0 failed; `test_setstate_glue` ok; `test_opports` ok; `test_btmod` 0 failed; `test_btcat` 14431 checks; `test_cwkeep` 162208 checks; `test_cwstop` 78 checks; `test_stopkeys` 0 failed; `test_spur` ok; `test_pttwait` 0 failed; `test_aprs_glue` 295 checks; `test_send_glue` 4003 checks; `test_send_glue_fdv` 4020 checks; `test_fdv700` 419 checks; `test_digsend` 1324 checks; `test_voicelim` 862 checks; `test_txpeak` 540 checks; `test_fmdev` 540 checks.
- Failed: none. ARM syntax check: armsyn: 63 files, 0 with errors, fe12859fd.

## Next
The coordinator's build, queued: `fw freedv-tail test_fdvtail test_fdvframe test_vox test_vox_glue test_voicelim test_tuneoff`. Then a TX review of 604bcb26a..fe12859fd.
