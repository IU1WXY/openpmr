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
- Mode, VFO, split and CAT frequency changes are refused while TX is on, as before, so for up to 0.5 s after a release in FreeDV too. A dial move the TX check refuses ends TX: The two findings mended, 1.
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

### Found in that job, mended in the next: below

### Tests
- At 2cce74897: `test_fdvtail` 4227 checks (longest tail 126 ms in 1600, 480 ms in 700D); `test_acall_glue` 305; `test_chanui_keyed`, `test_digsend` 1324, `test_send_glue_fdv` 4020: 0 failed. `test_acall_glue` and `test_chanui_keyed` had not built: the first from this job's change, the second since the tail's own commits, which count `tx_offs`. Both have their stand-in now.
- On 976197977's code, 0 failed: `test_fdvframe`, `test_vox`, `test_vox_glue`, `test_vox_glue_rx`, `test_btmod`, `test_btmod_rx`, `test_btcat`, `test_tuneoff`, `test_txmove`, `test_pttover`, `test_pttrefuse`, `test_pttkey`, `test_pttwait`, `test_catptt_glue`, `test_usbrx_glue`, `test_usbq`, `test_linkburst_glue`, `test_linktxoff_glue`, `test_opports`, `test_cwkeep`, `test_cwstop`, `test_stopkeys`, `test_kbdask`, `test_refusal_send`, `test_fdv700`, `test_spur`, and 27 more. Most ran just before that commit, on the same text.
- 15 rules undone once each in a copy, built and run: 14 caught (exit 1) at 976197977. The other, the app's PTT off taken for its Stop, passed; a new row at 2cce74897 catches it.
- `test_pttover`'s stand-in for the recheck's last branch now asks as the code does. No assertion was dropped. The rows named "ESC or a sender's end" are "a sender's end", and ESC has its own, through the keyboard's code.
- ARM syntax check since fe12859fd: 61 files, 0 with errors. No firmware build, no radio.

## The two findings mended (code at bf428f436)
### 1. A refused retune with the app's PTT or the Bluetooth mic held (TX safety; the same text is in test.14)
The main loop retunes with TX/RX switching held off: the dial's turn, and `STATE_UPDATE_FREQUENCY`, which takes any other change of the dial frequency (`ui_driver.c`, read). A refusal there can't switch in its own pass: it always asks. So this was the usual case, not a rare one. Not every other caller was read.

| Pass | Before | Now |
|---|---|---|
| N, the retune refused | TX off asked; CAT's PTT dropped, the app's and the mic's not | the same, and the request is marked as a refusal's (`PTTPIN_STOP_REFUSED` in `tx_offs`) |
| N+1, the PTT handler | `CatDriver_CatPttActive()` is true: the request isn't looked at. TX stays on at the old frequency | the mark is looked at first: switch to receive, the request taken |
| N+1 or N+2, the app's and the mic's poll | TX still on: nothing | they see TX gone: the app is told, the mic is blocked until its release |
| Later | the same until the PTT is let go, the keep-alive lapses or the TX timer trips | receive; a new press goes through every check |

- Mended in `RadioManagement_HandlePttOnOff`, where the request was passed over. The TX recheck (TX lock, the TX range) marks its request too.
- A PTT on asked for between the refusal and the handler used to cancel the refusal. Now TX ends first, then that key-up meets every check.
- A refusal ends an RTTY or PSK over with no closing tone, as a switch in the same pass always did.
- Another sender's TX off while the app or the mic holds TX still leaves it on, as before.
- The radio's own mic after a refusal (`test_pttrefuse`): it keys by its edge, so a held one keys nothing. The app and the Bluetooth mic now do the same.
- `ts.tune` (a carrier) goes its own way in the refusal and is not touched.

### 2. The Bluetooth mic's last words
`rel_scan` leaves the release to `mic_frame` when it is the mic's own frame; that unkeys on the same byte with `let_go` set. A release inside another frame, the time-out, a trip, a lost link and a broken line are still no release, and end TX at once.

### Tests
- `test_fdvtail` has 6039 checks: 8 ways to key by 5 refusals by 3 modes (FreeDV, USB, CW), each with the PTT held 2 s after, let go and pressed again; the Bluetooth mic in every row the other ways have. `test_pttover`: RTTY, PSK and CW at 60 points of an over. `test_btmod`: what each unkey says it is.
- Undone once each in a copy: 14 broken copies, 9 rules and 2 made-up misreadings of a mic's end. 13 caught (exit 1): 12 at 5ab7d9527; the request left standing after the switch passed there, and a new row catches it at bf428f436. The other, `mic_n == 2` taken out of `rel_scan`'s test, changes nothing: with 04 00 just read and a mic frame open, `mic_n` is always 2. With the marks or the handler's look taken out, or `rel_scan` as it was, the new rows fail: that is the code before the fix.
- `test_txmove` and `test_refusal_send` have a stand-in for `tx_offs`; `test_pttover`'s for the recheck's last branch sets the mark, as the code does. No assertion dropped or weakened.
- 47 test binaries built and run at 5ab7d9527 with `test_fdvtail`'s last row, 0 failed: the seven the brief names (`test_fdvtail`, `test_btmod`, `test_pttrefuse`, `test_vox_glue`, `test_txmove`, `test_chanui_keyed`, `test_tuneoff`) and 40 more that use the handler, the requests, the mic or CAT's PTT. `test_fdvtail` again at bf428f436, which adds only that row: 0 failed.
- ARM syntax check since dabe6fb60 at bf428f436: 11 files, 0 with errors; the receive-only image: 11 files, 0 with errors. No firmware build, no radio.

## Next
The coordinator merges the head into `batch-12`, then the firmware build: `fw freedv-tail test_fdvtail test_btmod test_pttrefuse test_pttover test_txmove test_tuneoff`. Then a TX review of 8f818ae8f..bf428f436. On a radio, with the owner there: hold the app's PTT, turn the dial to another band, and see TX end.
