# freedv-tail: the last words of a FreeDV over (25 Dec 2026)

Branch `freedv-tail` from `voice-limiter` (604bcb26a). Code at fe12859fd. No radio, no firmware build.

## What the radio did (read at 604bcb26a)
- Mic PTT: up for 30 ms in the 10 ms PTT handler (`RadioManagement_HandlePttOnOff`), then `RadioManagement_SwitchTxRx(TRX_MODE_RX)`. CAT, RTS, the app and VOX ask with `RadioManagement_Request_TxOff`, taken at the next main-loop pass, with no wait.
- The switch to receive mutes the audio, takes the PA bias off, waits two audio blocks, then switches. Nothing looked at FreeDV's buffers: two coded frames and the part frame were dropped at the next key-up.
- A lost link, a closed port and the app's PTT off all used the same request, so the handler could not tell a release from a stop.

## What it does now
- Whoever asks for TX off right after a plain release says so (`RadioManagement_Released`): the CAT and FT-817 PTT-off commands, RTS let go, the app's PTT off, VOX's (the Bluetooth mic's release was meant to, and doesn't: After the review, Found 1) 0.5 s of quiet. The mic's PTT line counts as one when the line keyed TX. Every request without that call ends TX at once, so a path I missed behaves as before.
- After a release the microphone is off, the part frame is filled with silence and coded, what waits goes out, then 8 blocks (5.3 ms) of silence empty the filters, then the unkey. The cap is three frames and 10 ms on SysTick, looked at every 10 ms: 490 ms in 700D, 130 in 1600.
- At once, also inside the tail: a trip and the TX timer (they switch to receive themselves, and TX counts as keyed until then), TX lock and the TX range (asked each pass), the PTT press that stops a send, ESC, another mode or codec, the link that keyed the over gone (USB or Bluetooth), the app's Stop once it sends its FT8, JS8, text or SSTV stop.
- Keying again inside the tail: receive first, then a new key-up through every check, at the next pass. The app can key in it too; it was refused as "another source".
- The screen and the links read TX from `ts.txrx_mode`, which stays TX until the switch.
- VOX no longer takes the tail for another path's TX (it would have locked for 3 s of quiet).

## What to know
- Mode, VFO, split and CAT frequency changes are refused while TX is on, as before, so for up to 0.5 s after a release in FreeDV too. A dial move the TX check refuses: After the review, 1 and Found 2.
- The app's PTT off is the same message for letting go and for its Stop: with nothing else sent after it, that Stop gets the last words too.
- VOX: sound that comes back inside the tail keys the next over after it, not inside it.
- The voice keyer's clip in FreeDV, and TAB on a USB keyboard, still end at once: the brief names mic, CAT, link and VOX.
- The coder's own time in 700D is not known. It adds to the delay, so where the part frame is nearly empty the cap could cut the end of the last frame. Timing it on the radio settles it.

## Tests (at 3cb64b07e; `test_fdvtail` at fe12859fd, which changes only that test)
- `test_fdvtail`, new, on the fork's own text: fdvtail: 1600, the longest tail 126 ms; fdvtail: 700D, the longest tail 480 ms; fdvtail: 3953 checks, 0 failed.
- Each of 25 rules undone once in a copy (built, ran, exit 1): 24 caught at 3cb64b07e. The other, TX kept up to the cap though all is sent, passed; a new check, that TX ends within 18 ms of the frame's end, catches it at fe12859fd. The 24 were not run again.
- Also: `test_vox` ok; `test_vox_glue` ok; `test_vox_glue_rx` ok; `test_fdvframe` 226 checks; `test_pttrefuse` 2493 checks; `test_tuneoff` 1225 checks; `test_pttover` 1936 checks; `test_pttkey` 941 checks; `test_catptt_glue` ok; `test_usbrx_glue` 1192 checks; `test_usbq` 419 checks; `test_linkburst_glue` 1005 checks; `test_linktxoff_glue` 0 failed; `test_setstate_glue` ok; `test_opports` ok; `test_btmod` 0 failed; `test_btcat` 14431 checks; `test_cwkeep` 162208 checks; `test_cwstop` 78 checks; `test_stopkeys` 0 failed; `test_spur` ok; `test_pttwait` 0 failed; `test_aprs_glue` 295 checks; `test_send_glue` 4003 checks; `test_send_glue_fdv` 4020 checks; `test_fdv700` 419 checks; `test_digsend` 1324 checks; `test_voicelim` 862 checks; `test_txpeak` 540 checks; `test_fmdev` 540 checks.
- Failed: none. ARM syntax check: armsyn: 63 files, 0 with errors, fe12859fd.

## After the review (code at 976197977, two more test changes at 2cce74897)
1. High, done: a refused retune and the TX recheck ask with `RadioManagement_Request_TxOff()`. Rows run the fork's own text of both; `test_txmove` checks the call too.
   Every other place that sets `ts.tx_stop_req` true itself (the whole of `uhsdr/` searched):
   - `Request_TxOff`: the one request; a stop unless `Released` follows it.
   - `TailLinkGone`: a stop; it sets the count itself.
   - `TailStarts` and `TailRuns`: they only take or keep a request.
   - The handler, a PTT press that stops a send: a stop; `TailMay` refuses the tail while it lasts.
   - The handler, `over_end` (three places) and `psk.c`'s modulator off: the end of an RTTY or PSK over. Neither a release nor a stop by name; the tail is only for FreeDV, so they never get one.
2. Medium, done: `RadioManagement_LettingGo` is true from the release asked for to the switch, and `RadioManagement_TailStop` ends TX then. The app's Stop uses it, and `TailLinkGone` counts a release not yet taken too. The app's PTT off sent twice, with no stop message, keeps the last words.
3. Medium, done: rows for the Bluetooth mic's time-out, lost link, broken line and trip, over the real `btmod.c` and the glue's own `ptt`. After a trip TX is already off, so that row checks that the request reads as a stop.
4. Lows, all four done: a port closed by a program that keyed by RTS (DTR down) is a stop; the take-back key and the keyboard's ESC end the tail; CAT's power off after a PTT off waits for receive, then powers off once, in any mode; the comment names the PendSV interrupt.
   A power off sent while the PTT is held is still dropped, and one asked in receive never outlives a key-up.
5. Done: a row for `line_up && line_tx` (CAT's flag dropped with no stop asked).

### Found, not changed: for the next review
1. **The Bluetooth mic never gets its last words.** `rel_scan` (`btmod.c`) sees the release's third byte before `mic_frame` does and unkeys first, with `let_go` still 0, so every release reads as a stop. TX ends at once, as before this branch. Probe in a copy: with `&& !(b->split == SP_MIC && b->mic_n == 2)` added to `rel_scan`'s test, the mic passes every row the other ways do (4483 checks, 0 failed). Not put in: no review has looked at it, and it adds TX time.
2. **A refused retune doesn't end TX while the app's PTT or the Bluetooth mic is held** and this pass can't switch. The handler takes no stop while `CatDriver_CatPttActive()` is true, and that counts both; `CatDriver_DropPtt` clears neither. Probe: TX still on 1 s later, on the old frequency, for a move off the TX switch band. By the code (read) it is the same for a channel with TX off and the spur guard; the TX policy's own refusal drops the app's PTT, not the mic's. The TX recheck asked once does the same, but it is asked again each main-loop pass; whether one of those can switch was not checked. The handler's condition is the same text at 604bcb26a, so it is older than this branch.

### Tests
- At 2cce74897: `test_fdvtail` 4227 checks (longest tail 126 ms in 1600, 480 ms in 700D); `test_acall_glue` 305; `test_chanui_keyed`, `test_digsend` 1324, `test_send_glue_fdv` 4020: 0 failed. `test_acall_glue` and `test_chanui_keyed` had not built: the first from this job's change, the second since the tail's own commits, which count `tx_offs`. Both have their stand-in now.
- On 976197977's code, 0 failed: `test_fdvframe`, `test_vox`, `test_vox_glue`, `test_vox_glue_rx`, `test_btmod`, `test_btmod_rx`, `test_btcat`, `test_tuneoff`, `test_txmove`, `test_pttover`, `test_pttrefuse`, `test_pttkey`, `test_pttwait`, `test_catptt_glue`, `test_usbrx_glue`, `test_usbq`, `test_linkburst_glue`, `test_linktxoff_glue`, `test_opports`, `test_cwkeep`, `test_cwstop`, `test_stopkeys`, `test_kbdask`, `test_refusal_send`, `test_fdv700`, `test_spur`, and 25 more that cut the same files. Most ran just before that commit, on the same text.
- 15 rules undone once each in a copy, built and run: 14 caught (exit 1) at 976197977. The other, the app's PTT off taken for its Stop, passed; a new row at 2cce74897 catches it.
- `test_pttover`'s stand-in for the recheck's last branch now asks as the code does. No assertion was dropped. The rows named "ESC or a sender's end" are "a sender's end", and ESC has its own, through the keyboard's code.
- ARM syntax check since fe12859fd: 61 files, 0 with errors. No firmware build, no radio.

## Next
The coordinator merges the new head into `batch-12`, then the firmware build: `fw freedv-tail test_fdvtail test_fdvframe test_vox_glue test_btmod test_tuneoff test_txmove`. Then a TX review of 8f818ae8f..2cce74897 and the two findings.
