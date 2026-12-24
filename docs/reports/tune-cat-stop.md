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

Rule, in `firmware/swrsweep`: the first point starts at the lowest step. A point whose averaged forward power is under 0.25 W is settled and averaged again one step up, keyed, until it reads or the cap is reached; the step stays for the rest of the sweep (live: from sweep to sweep). A failed reading (NaN), or a level held for a hot PA, never raises it. `Pmr171Tuner_SweepStep` gives the cap: the lower of the band's tune step and the operator's own step, and step 1 where a tune would go over the Watt protection, where no tune step is measured, or not in steps.

The most a sweep then transmits, by the step table (`firmware/tuner/tuner.c`; watts by the owner's meter, board variant 2, power range 0):

160 m step 8, 5.2 W; 80 m step 9, 5.0 W; 40 m step 14, 4.3 W; 20 m step 14, 5.4 W; 17 m step 13, 6.3 W; every other band step 1, its watts not in the table.
On power range 1 (Aram's radio) the watts at these steps are not known; a sweep there settles it. On the bands with step 1 as the cap, his sweep still can't read: that needs tune steps measured on range 1.
Choice to confirm: "never above the operator's own power setting" is taken as the step they set, also when Low power is off and the radio would transmit at the tuner's floor. A step set under the tune step then ends in "no SWR read at step 5, 40 m".
Time: a raise costs a settle and one averaged result, about 70 ms at 10 ms passes, so at most 13 raises, about 0.9 s, on a sweep of about 4.7 s (from the figures in `sweep-settle.md`, not measured). TOT counts it.
The SWR trip is off while the sweep is keyed, as before, now at up to the tune step's power.
Texts: "Sweeping, up to step 14: MENU stops", "sweeping, step 6, 40 m", "no SWR read at step 14, 40 m", "no SWR at lowest power, 30 m", and "Power changed" for "Power not lowest". How they fit the strip beside the clock isn't checked: the simulator wasn't run.

## Tests

- `test_tuneoff` (new, 789 checks): the three glue files whole, the program's paths and the PTT handler cut from the fork's text. Part 1: 11 moments by 8 paths, 3 s after each, the user's mode, dial and tune level back, the next tune still starts; 276 of 716 checks failed on the base. Part 2: seven sweeps through the glue.
- `test_swrsweep` (910): 25 checks fail with the rule taken out.
- `test_tuner_glue` (2922): the cap for every own step and Watt protection limit.

Commits: part 1 `2f69fc689` (code, tests) and `bbf468840` (docs), usable without part 2 (`16855c43a`, `79be2bc0d`).

Checks on `79be2bc0d`: 59 of 59 host tests that use the changed files, the brief's among them; `touched.sh` 30 of 31 (`test_vfoctl_glue` has no rule in the Makefile, nor on the base); `armsyn.sh` normal, dev and rx, 162 files each, 0 errors. Part 1 alone (`bbf468840`): `armsyn.sh` normal, 161 files, 0 errors; its host tests ran on the same text before the commit.

## For the radio

1. 40 m, own step 25: a sweep; read the step it settles at and the watts. Then own step 5: the end text.
2. During a tune and a sweep: `rigctl` PTT off (`T 0`); no key-up for 3 s.

Not done: a firmware build, the simulator, any radio run.
