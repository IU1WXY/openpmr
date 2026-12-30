# A stop from the computer ends what the computer started

Branch `link-stops` from `master` 4769d5bcc, code in 7fc727120. No radio, nothing keyed, no firmware build. It touches transmit, so a transmit reader follows.

Both findings of the page's transmit review (M2 and L1) hold in the source, with one limit the review doesn't give: no KEYER clip can go on the air today. Every clip recorded on the radio is received audio, which SEND and LOOP refuse, and nothing in the firmware calls `Pmr171Keyer_Fill`. So M2 and the KEYER's half of L1 close a hole before it opens; FT8's and JS8's half is a fault today. The two patches were rewritten, not applied: see "Against the patches".

## What changed
- **KEYER, a stop.** The app's PTT off, and the stop in FT8_SEND, JS8_SEND, TEXT_SEND, SSTV_SEND or WSPR_CTL, end a clip or its loop, whoever started it, as they already end a WSPR beacon (`vox_stop`, `Pmr171Keyer_LinkStop`). The radio's own keys and PTT stop it as before.
- **Runs a front-panel KEY started.** FT8, FT4, JS8 and a KEYER clip or loop now note the port of that KEY. They end when the port closes, goes silent (5 s, which closes it) or loses control. A run started by hand notes no port and goes on.
- **A new session in the same pass.** `runs_gone` ends the runs at HELLO, BYE, control given or taken back, and a closed port, beside WSPR's own call. Without it a client back in control before the next tick would keep the old run. This also covers runs started by FT8_SEND and JS8_SEND.
- The KEYER screen says "stopped by the app" for these ends (new reason `KEYER_WHY_LINK`). It would have said "stopped by a key".
- `docs/protocol.md` (PTT, KEY) and `CHANGELOG.md`, in the docs commit.

## Against the patches
- The KEYER patch called `Pmr171Keyer_Stop`, which asks for TX off even when another source took the key-up earlier in the same pass. Here that source keeps its TX.
- The FT8 and JS8 patch added a second port variable. One is enough: `run_port` is now the KEY's port, or -1 for a hand.

## Tests, on 7fc727120
| Test | Checks | What it adds |
|---|---|---|
| `test_keyer_glue` | 658, 0 failed | by KEY and by hand; asked for, on the air, in the gap; five ends each |
| `test_send_glue` | 4434, 0 failed | FT8 and JS8 by message, KEY and hand; waiting and on the air; five ends each, FT8's lost link among them |
| `test_pttend`, `test_tuneoff`, `test_linkburst_glue` | 12947, 4302, 1113, 0 failed | each stop reaches the KEYER; a PTT on doesn't |
| `test_usbq`, `test_wspr_page` | 2679, 286, 0 failed | DTR down and 5 s of silence end the runs; every place a session ends asks |

Also passed: `test_keyer`, `test_keyerapp`, `test_vox_glue`, `test_usbrx_glue`, `test_send_glue_rx`, `test_btcat`, `test_fwupdate_glue`, `test_linkkeys_glue`, `test_linktxoff_glue`, `test_pttover`, `test_restart_glue`, `test_stopkeys`, `test_streams_glue`, `test_undercover`.

Fifteen parts of the change were undone one at a time in a throwaway copy, and a test failed each time. For the closed port that was `test_wspr_page`; `test_usbq` didn't build there (its stand-in went unused), so it isn't counted.

`armsyn.sh` since 4769d5bcc: 29 files, 0 errors, run just before the commit; only a check in `test_pttend.c` changed after it. The full host suite was not run. No line was needed in `tools/devpeek-secrets.txt` (it doesn't list the KEYER's, FT8's or JS8's file) or `stubs.c` (no drawn screen calls the new functions).

## Where the brief and the code differ
PTT off alone does not end FT8 or JS8, before or after this change. Their own stop message does, whoever started them, and that is what the tests hold. The brief's list of tests reads as if PTT off ended them too. Left as it is, for the coordinator to decide.

## Seen, not changed
- A PTT off from any client also ends a KEYER loop started by hand, as it ends a hand's WSPR beacon. A program's unkey through the app's `rigctl` server sends one too (`web/app.js:595`).
- CAT's PTT off ends a WSPR beacon but not a KEYER clip.
- A CW beacon, an automatic call or an SWR sweep that a front-panel KEY starts isn't tied to the link. The review counts the beacon as a setting that stays.
- JS8's automatic replies stay on when a client leaves and is in control again within one pass (`auto_link` looks only at the tick).

## On the radio, later
Under the TX rules of the day.
1. Start FT8 CQ with the app's front-panel keys and kill the connector while it sends: RX within about 5 s, no further call.
2. The same with a JS8 message.
3. Start FT8 CQ by hand at the radio and kill the connector: it goes on to its five calls.
4. Once the radio can send a clip: a KEYER loop from the app's keys, Stop on the air and again between two sends, then a killed connector.

## Next
The transmit reader, then a firmware build and the merge check.
