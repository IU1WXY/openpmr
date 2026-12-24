# tune-cat-stop: a program's PTT off ends a tune, and the SWR sweep reads

24 Dec 2026. Branch `tune-cat-stop` from `f2f74356c`. From @aramder's bench notes (#407). Built and tested on a computer; no radio.

## 1. A PTT off from a program ends a carrier

What each path did before, with a tune, the sweep or TUNE running (`test_tuneoff`, 276 of 716 checks failing on the base):

| Path | Before |
|---|---|
| Stock CAT PTT off (`glue_set_ptt`), FT-817 0x88 (`CatDriver_CatEnableTX`), an 88 in a packet the full USB ring dropped (`usb_dropped`) | asked for TX off, which the PTT handler doesn't look at while `ts.tune` is set; between key-ups it was used up in receive. The tune went on and keyed again |
| RTS dropping | nothing, unless RTS had a key-up of its own |
| The app's PTT off (open protocol) | nothing: `opctl` had no key-up to let go of |

Now one flag in `pmr171_pttstop_glue.c` (`Pmr171PttStop_ProgramOff`), set by `RadioManagement_Request_TxOffCmd`, by RTS dropping and by the app's PTT off, only when a carrier runs or is due. It stands until that carrier has ended, so one that lands in the USB interrupt or in the middle of a pass isn't lost. The tuner's tick takes it as a TUNE press ("Tune stopped"), the sweep's as MENU, and TUNE ends in the stop's own tick. The tuner and the sweep look once more just before a key-up. A tune asked for and not begun, and an auto tune due at the unkey, go too.
With no carrier it changes nothing, now or later. PTT off then on over a tune: the tune ends and the program is on the air.

Programs that send PTT off by themselves:
- Hamlib (`ed834ba85`), PTT by CAT: none found in `rig_open`, `rig_close` or the PMR-171 and FT-817 drivers' own open, close and reads. It sends one after a PTT on that the radio refused (`rigs/guohetec/pmr171.c:788`), and on a band change while it holds PTT (`src/rig.c:2742`). With PTT by RTS it lowers the line at open and close; that counts here only when RTS had been up as PTT.
- JS8Call (`TransceiverBase.cpp:150`, `shutdown`): PTT off at each disconnect. It ends an operator's tune. The manual says so. WSJT-X's own source isn't on this computer: not known.

## 2. The sweep reads an SWR

Each point starts from the step the sweep is on, first the lowest. A point whose averaged forward power is too low for an SWR is read again a step up, keyed, until it reads or the cap is reached; the step stays for the rest of the sweep. The reading limit, 0.25 on the stock's own scale, is about 3.5 W on the air. After its review (24 Dec) this changed, each with its test failing first:

| Review | Now | Commit |
|---|---|---|
| P2-1 | Over step 1 the SWR trip acts by the tune's rule: over 10:1, 25 results in a row. The sweep's points stay; the bottom line says "SWR over 10 at 7.180: sweep ended". At step 1 no trip, as before. `txprotect.c` is unchanged: its inputs name a raised sweep as a tune | `f7cd9abca` |
| P2-2, P2-3 | The cap is the step a key-up would use now on the sweep's band, never over the tune step: the tuner's floor, Low power, power in watts (the highest step not over them), a level held for a hot PA or the duty cap | `8981808e9` |
| P2-6 | A sweep is refused while a tune runs or is asked for: "A tune is running: TUNE stops it" | `9b42bf378` |
| P1-1 | TUNE or a sweep asked for in the pass that ended the carrier before it runs; a PTT off after that still ends it | `f294beae6` |
| P2-4 | The start says "Up to 4 W, SWR trip 10: MENU stops", or "To step 6, SWR trip 10: ..." where the watts aren't known. Changelog and manual give the watts and the trip | `d761429e6`, `c7f5baf2f` |

**P1-2 is left as it is.** The radio can't tell a routine PTT off from one that means "off the air": a guard program that sees a bad SWR in the operator's over sends the same one, and the auto tune due after that over would key. So the PTT off still drops it.

The strip has room for 16 characters beside the clock (14 px font, 8.375 px each), so it holds the short form ("step 14, 40 m", "no SWR, step 14") and the bottom line (37 characters) the full one, the step named.

The most a sweep can use, board variant 2, power range 0 (the owner's meter): 160 m step 8, 5.2 W; 80 m step 9, 5.0 W; 40 m step 14, 4.3 W; 20 m step 14, 5.4 W; 17 m step 13, 6.3 W; every other band the lowest step only, its watts not in the table. Less with Low power on and a lower step or watts set, a hot PA, or the duty cap. On another variant or range: the same steps at most, never over the operator's own; the watts aren't known.

Still open:
- **@aramder's radio is power range 1**, where the tuner's floor doesn't apply: his sweep goes up to his own step only, so it needs a step at or over the tune step.

## 3. Power in watts under the tuner's lowest

Low power off, 1.0 W set, by `test_pwrfloor_glue`: the fork's own `Pmr171EepromCal_TxFactor`, `RadioManagement_SetPowerLevel` and the tuner's floor, tune level and sweep step, cut out and run together. The power points are made up to pass through the owner's meter at each tune step, so the watts are the code's, not a measurement.

| Band | Key-up | Tune before | Tune now | Sweep before | Sweep now |
|---|---|---|---|---|---|
| 160 m | 5.2 W | 1.0 W | 5.2 W | 1.0 W | 5.2 W |
| 80 m | 5.1 W | 1.0 W | 5.1 W | 1.0 W | 5.1 W |
| 40 m | 4.3 W | 1.0 W | 4.3 W | 1.0 W | 4.3 W |
| 20 m | 5.5 W | 1.0 W | 5.5 W | 1.0 W | 5.5 W |
| 17 m | 6.3 W | 1.0 W | 6.3 W | 1.0 W | 6.3 W |

- A normal key-up already did as the steps do: raised, "Power 4.3 W: tuner's lowest" said once a band, the set figure kept. A tune and a sweep did not: `tx_factor` raised only with no lower step asked for, and both ask for one. Fixed in `fa31c1c34`; five checks failed before it, one a band.
- Low power on: 1.0 W in all three, before and after. Watt protection under the tuner's lowest, or another power range: no raise, as before.
- A protection's lower step is not raised over, in a key-up, a tune or TUNE as the TX power. TUNE on your own Tune power step never goes over that step, but one over your watts now runs at up to the tuner's lowest, not at your watts.
- Three wrong versions of the line are caught (`a944018d2` adds the check for the third).

Not known: whether 4.3 W set this way reads an SWR on the radio. For a tune the watts code uses 0.844 of the drive the points name (its figure for TUNE's stronger tone, from `tx-power-b.md`, not measured on air), so on 40 m the drive is step 11.8's, where power in steps uses step 14's. Test 3 below settles it.

Seen, not changed: with power in watts and Low power on, the tuner's own tune also stays at the set watts, where in steps it uses its tune step (now in the manual). With Watt protection under the tuner's lowest and power in watts, the note "Low power: no SWR, no auto tune" doesn't show, though it does in steps.

## Tests
- **On `a944018d2` (24 Dec, 07:46 UTC): 15 host tests that use the changed files, 0 failed**, `test_meters_glue` among them: `test_pwrfloor_glue` 376 checks, `test_tuneoff` 1032, `test_swrsweep` 920, `test_tuner_glue` 11881, `test_tuner` 362077, `test_cplload_glue` 5558, and `test_tune_glue`, `test_pwrtab`, `test_rmsteps_glue`, `test_banddrive`, `test_txc_glue`, `test_txprotect`, `test_txcarrier`, `test_eepromcal`.
- `armsyn.sh` on `fa31c1c34`, the last commit that changes firmware code: 0 errors.

- Part 1: 276 of 716 checks of `test_tuneoff` failed on the base.
- On `9ca46f7c9`: `test_tuneoff` 1032, `test_swrsweep` 920, `test_tuner_glue` 11881, `test_tune_glue` and `test_meters_glue`, 0 failed. The trip runs over the real `txprotect.c` in `test_tune_glue`: SWR 99 or 10.1 trips at the 25th result, 10.0 never, step 1 never.
- 39 host tests that use part 2's files: 38 passed on `c7f5baf2f`. The 39th, `test_meters_glue`, didn't link there (a stub was missing); it passes since `9ca46f7c9` and on `a944018d2`.
- The review's nine uncaught mutations: eight now caught. The ninth (raising past level 0) can't be reached. Eleven new ones, on the new rules, all caught.
- `armsyn.sh` normal, dev and rx on `c7f5baf2f`: 162 files each, 0 errors.
- Panel simulator on `9ca46f7c9`: 219 of 219 scenes pass. **The new scenes `vswrup`, `vswrtrip` and `vswrnone` don't show the new texts yet:** the simulator refuses their sweep ("Crosses a filter edge"). The new texts are not seen on a screen; that they fit is worked out from the font's width.

## Next
1. `dad953bde` (24 Dec): the sweep's two lines could disagree. A refused first point (TX lock on) left "Up to 5 W, SWR trip 10: MENU stops" at the bottom for 5 s under "TX refused, 20m". Now every end gives its own line (`Pmr171SwrSweep_EndText`), a refusal its reason. `test_tuneoff`, `sweep_ends`: 8 ends. Pictures seen: `vswrup` ("TX refused, 20m" over "TX lock is on"), `vswrtrip`, `vswrnone`.
2. `ac388d3f4`: why a sweep stepping up hung the simulator. `RadioManagement_SwitchTxRx` waited, with no limit, for the audio interrupt to count `ts.audio_dac_muting_buffer_count` down (`radio_management.c:1930` to transmit, `:2023` to receive, on `3c96c82c6`). The simulator has no audio interrupt; a radio whose audio clock stops has none either. There the protection takes PB1 and PA9 low after 100 ms, but its unkey went into the same wait, and the stall guard restarted the radio at 1 s (from the code, not tried on a radio). Now 20 ms with no block sent end the wait: to transmit, refused as `TXR_NO_CLOCK`; to receive, the unkey's steps run. `test_mutewait`, 9 checks; without the fix it doesn't build (a wait without the limit). Scenes: `vswrstep`, `txnoaudio`. Compiled with the fix, not run with it: a merge check was running. Left: `~/Work/.venv/bin/python tools/panelsim/check.py` and the firmware build. Run on `ac388d3f4`: `armsyn.sh` normal, rx and dev 17 files each, 0 errors; on `ca0e2ab91`: web 684, usbctl 793, 0 failed.
3. On the radio: 40 m, own step 5, Low power off: a sweep reads, the start says 4 W. The same with power in watts at 1 W, and a tune: both read. Low power on: "No SWR read at step 5, 40 m". During a tune and a sweep: `rigctl` PTT off (`T 0`), no key-up for 3 s.
4. The transmit review's findings (24 Dec), tests on `39c1d3ba4`: 34 host tests with the changed files, 0 failed; `armsyn.sh` normal, dev and rx, 0 errors; panel simulator 221 of 221. `0983c2873`: (1) the audio clock stopped in receive: at 1 s the SAI's DMA is stopped and started, at 2 s one restart by the fault path, counted as a crash, so none again until the start has run 10 minutes; said on the screen after it (`test_audiostall` 17 checks, `test_fault` t_audio_restart). (2) `test_txrxswitch`, 710 checks: the TX switch as built, every pin, DAC, expander, tuner, codec and carrier step both ways. (3) A refused key-up puts the codec and the volume back (90 of its checks failed before). `1239e51f6`: (4) a live sweep that reads nothing in a whole pass ends (`test_swrsweep` 939, `test_tuneoff` 1090); (5) the SWR trip at step 2. Eighteen mutations, the review's 1, 2, 3, 4 and 6 among them, all caught. Left for a radio: whether the DMA's restart brings a stopped stream back; the restart's note; the speaker after a refusal. Not saved before that restart: a setting changed in the last 10 s. Seen, not changed: in a sweep's first pass the screen says "best SWR: none read" beside a curve that has readings (the best is worked out at the end of a pass).
5. The second review's four follow-ups (24 Dec), tests on `fca9acd4f`. In 4 above, "none again until the start has run 10 minutes" and "Not saved before that restart" are out of date: `fca9acd4f`: three starts of the DMA at most until the clock has run 10 minutes with no stop, then one restart of the radio, then the message. A start that followed such a restart makes no other until those 10 minutes. `test_audiostall`, 39 checks. One check changed with the rule: a clock that ran for a second after a finished start no longer gets a second restart. The same commit: one save before the restart, by the app's Restart's own `UiDriver_SaveForReset`; a tune or a sweep between two key-ups ends first. No save at 5.50 V or less, or under the Low voltage cutoff with that on; a closed store writes nothing (`test_restart_save`). A cut at each step of a save is `test_flash_store`'s, not run again here. `7ba219c19`: `test_txrxswitch`, 815 checks: the mute's wait over before the unkey's pins, the Si5351 before the frequency change, a TX lock refusal that writes nothing to the codec. The 50 ms a pass may count is in `test_audiostall`. The review's four missed mutations and nine new ones: 13 of 13 caught. `armsyn.sh` normal, dev and rx: 16 files each, 0 errors. Not run: the firmware build and the panel simulator.
