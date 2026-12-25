# The radio sends Hellschreiber (25 Dec 2026)

Branch `hell-send`, from `batch-12c` at 8e7682f23. Everything here was tested on a computer. Nothing has been keyed on a radio. NAVTEX, DSC and WeFax only listen, as before.

## What was built

| Item | What it does | Commit |
|---|---|---|
| Send | `pmr171_hell_glue.c`: Feld Hell from text, with three dots first and three dots and a space at the end, as fldigi does. The tone is 1000 Hz on USB and 2000 Hz on LSB, where the radio's own decoder listens | 5d65ddcd5 |
| Edges | A mark now rises over 2 ms on a near raised cosine (it was a 1 ms straight ramp). 2 ms is fldigi's default | 5d65ddcd5 |
| Link | TEXT_SEND target 5 with its TEXT_STATE, room for 255 characters, and bit 7 of the second capability word (`docs/protocol.md`) | 5d65ddcd5 |
| On the radio | A-CALL's mode setting gains HELL | 5d65ddcd5 |
| App | A send line on the Text modes page's Hell switch, shown only when the radio reports the bit. Stop clears target 5 too | 5d65ddcd5 |
| Manual, changelog | Chapters 3, 4, 5, 7 and 8, the tester guide, `tx-modes.md` | b9e37c449 |
| Tests | The level row in `test_digsend` and its own limits | 6fd9e7d1e, 35b7d77b3 |

## Where the brief and the code differ

The brief asks for "the same keys and text entry Olivia and PSK31 have" on the radio's own HELL page. Olivia has none on the radio: it sends only from the app. PSK31 has A-CALL and live typing on a USB keyboard. Hell got A-CALL's way in, where the text is typed on the keypad or a USB keyboard. There is no HELL page to send from, and live USB keyboard typing doesn't work in Hell.

## Level, heat and the window guard

- One fixed level, like the other own sends. A mark is 1.037 of CW's amplitude at the same step; the mean over a text is 0.439, because the letters are mostly gaps.
- Past 500 Hz from the tone the whole chain is 39.8 dB down. The sender alone is 38.8 dB down, so the chain adds nothing.
- The heat hold counts keyed time whole, so it treats Hell as a steady carrier. That is on the safe side and needed no change.
- The guard that keeps a steady tone out of the 17 m and 12 m window gets Hell's tone, as it does for the other own sends.

## Refusals and stops

These refuse or end a send as they do Olivia's: TX lock, the TX range, the SWR trip, the TX timer, PTT, a key, a panel key, the dial, TUNE, a mode, source or sideband change, a lost link and Crypt. The receive-only image has no send in it and refuses target 5. Hell holds off while FT8, JS8 or WSPR is sending, and they hold off while Hell is.

## Tests

| Check | Result |
|---|---|
| `test_hell_glue`: text through the send, read by our decoder on USB and LSB | 318 checks, 0 failed (35b7d77b3) |
| `test_digsend` whole; `--hell` alone | 4548, 0 failed (6fd9e7d1e); 168, 0 failed (35b7d77b3) |
| `test_dec_glue`, `test_acall_text`, `test_pttstop_glue`, `test_digitx`, `test_uikeys`, `test_hell`, `test_decrx`, `test_menuwalk` | 0 failed (6fd9e7d1e) |
| `test_cwtext_glue`, `test_send_glue`, `test_settings`, `test_oproto`, `test_cwstop`, `test_pttover`, `test_tuneoff`, `test_tune_glue`, `test_tuner_glue`, `test_unknown_board`, `test_usbkbd` | 0 failed (35b7d77b3) |
| Web tests, all | 914 passed, 1 failed (35b7d77b3): a radio update test, "after FAILED: leave the radio on", got no answer to UPDATE_BEGIN within 2000 ms, with the computer at a load of about 17. This branch doesn't touch that code. Its file run again alone: 56 passed, 0 failed. All 915 passed on the tree before the first commit |
| `armsyn.sh` plain, dev and rx | 176 files each, 0 with errors (6fd9e7d1e; only a test changed since) |
| fldigi, fed the sound of the whole chain | its screen shows the text clearly at 1000 Hz |
| Broken copies | 55 made, 55 caught by their tests. Four did not compile at first (a name left unused) and were made again so that they did |

Not run: panelsim, because a merge check was running; the app's cargo tests, where `hub_tests.rs` changed; a firmware build; anything on the radio.

Expected values changed because target 5 now exists: `test_oproto`, `vectors.json`, `oproto.test.js` and `hub_tests.rs` use 6 as the target nobody has, and `test_settings` allows A-CALL mode 3. In `test_digsend`, Hell skips the check against each sender's level from before the own-gain change, since Hell was never sent then. The other senders keep it. **A reviewer should look at these.**

## Known limits

- The signs `" # $ % & ; < > @` go out as blanks: the font has none.
- 255 characters take 1 min 45 s, longer than the TX timer's default of 60 s, which then ends the send.
- `tools/swd/mode_send.py` has no Hell row yet, as the brief says.

## Next

1. Panelsim, once no merge check runs: `cd ~/Work/pmr171-wt/hell-send && nice -n 15 ~/Work/pmr171-open-source/tools/capped.sh 2G ~/Work/.venv/bin/python -I tools/panelsim/check.py`. No scene opens A-CALL on HELL yet.
2. The app's cargo tests, in a checkout that already has a `target` folder.
3. A review of 8e7682f23 to this branch's head.
4. On the radio, at the lowest step, with the owner's OK: a short text on 40 m from the app and from A-CALL, read on another receiver.
