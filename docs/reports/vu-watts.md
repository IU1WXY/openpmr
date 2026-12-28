# vu-watts: power in watts on 2 m and 70 cm, and five tests #469's second look asked for

28 Dec 2026, branch `vu-watts`, from `vu-70-side` (`a41dc7009`). No radio, no probe, no firmware build. Transmit on 2 m and 70 cm is shut by the same constants as before, and watts show there only where the radio already shows a power row (`Pmr171TxSwitch_VuLeastW` over 0), so as it ships a user sees no change.

## 1. The five tests, and the order of a keyed move (`65d811ce7`)
- On the IF path a keyed move now writes the lower factor, waits 2 ms (two sound blocks are 1.33 ms; a static assert holds it to the block rate), then writes the new frequency. HF, and moves that don't lower the factor, have no wait. The codec's own delay is still not known; about 0.67 ms is left for it.
- Tests in `test_txc_glue.c` and `test_txrxswitch.c` for the review's five broken copies. Each was undone in a copy of the tree, with two more for the wait: 7 of 7 caught. HF writing 0x36 was missed at first; its test now starts from a level over 0.

## 2. Watts on 2 m and 70 cm
**The rule** (`txcarrier.c`): `vu_tops`, one top a band, 5 W on both; `vu_chip_w`, the watts read at each BK4819 level; `txc_vu_stop` and `txc_vu_fit`.

| Band, sound | Least | Stops | Why |
|---|---|---|---|
| 2 m, all | 2 W | 2, 2.5, 3, 3.5 W | the drive rule aims at 3.5 W at most (`TXC_VUF_AIM_W`), under the 5 W top |
| 70 cm, narrow FM from the mic | 3 W | one: about 3.9 W near 446.000, else about 5 W | the BK4819 settles at its first level of 3 W or more; only 430.010, 446.000 and 449.990 were read |
| 70 cm, the rest | 3 W | 3 W, to 3.5 where the curve gives it | the IF path's curves (vu-70-side) |

- `vu-watts.md` names 2.2, 5.7 and 6.9 W for 70 cm too. 2.2 is under the least; 5.7 and 6.9 are over the 5 W top. All are in the table.
- **When the top goes up**, `TXC_VU_TOP_W`, `TXC_VUF_AIM_W`, `TXC_VUF_TOP_W` and `TXC_VU_CAP_W` must go up with it, and `txc_vu_next` needs the levels' own ratios: it climbs only when x1.85 still fits, so 5.7 W asked at 446.000 would give 3.9.

Code `a601cbed1`, app `04bb1df72`, protocol page `ec12fb384`.

**The setting** (`pmr171_eepromcal_glue.c`): store id 503 (from `codes.md`), 2 m in the low byte and 70 cm in the high.
- Watts set on a band are that band's alone. HF's figure and the step beside it stay, so an older build reads what it did.
- With none set there, the band takes HF's figure, held to what it can give ("about 4W MAX").
- A step set by hand, on any band, clears both. A channel with a power of its own uses that alone (`pmr171_vu_chan`).
- A figure under the least is kept, and the least goes out: "about 3W MIN".
- Watt protection, a heat or duty hold and a protection's cap each lower the target. They are asked for directly, as the step beside HF's watts says nothing about V/UHF.

**The app and the link**: no new message, field or capability bit. STATE's three watts fields are the band's own there, with "about". A figure over the top is held to it. The app's box stops at the band's most and says the least. The library reads the same fields and needed no change. An older radio sends 0 for the most, and the app shows what it did. CAT's percent goes through the same setter.

## 3. What waits on the bench
| Figure | Where | Bench row |
|---|---|---|
| 2 m narrow FM by the BK4819 (question 195) | `vu_chip_w`, the row at 0 W, and a `TXC_VU_NARROW` row in `vu_bands` | vu-bench-10, row 30 |
| Both tops (question 196: 15 and 8 W) | `vu_tops` | reflected's counts a watt, and the 12.0 to 15.0 V readings |
| Both leasts | `VU2M_LEAST_W`, 70 cm's `least_w` | reflected's counts a watt |
| 70 cm by the BK4819 away from 446.000 | `vu_chip_w` | no row asked for yet: levels 0 to 2 at 430, 435, 440 and 449.99 |

## 4. Tests
On `ec12fb384` (after it only this report changed):
- 63 host test programs that touch a changed file: 63 passed. The full suite was not run.
- App: `watts.test.js` and `power-step.test.js`, 18 passed. The library's tests, the browser checks and the panel simulator were not run; the simulator's stand-ins have the new functions, not compiled.
- ARM syntax: 67 files, 0 errors, on the same code before it was committed.
- Broken copies of section 2: 15, one line each, all caught. Two copies did not compile at first and were written again so they did.
- "Never more than asked" on 2 m: a made-up radio at 0.85, 1 and 1.23 times the bench's watts, at 144.010, 146.520 and 147.990, for each stop: it settles within a tenth over the figure by the meter, and never aims over it. The tenth is the drive rule's own margin (`TXC_VU_DOWN`), as before.
- On 70 cm by the BK4819 more than the figure can go out when the figure is under what its first level of 3 W gives. The panel says MIN then.
- No assertion was changed or dropped. New: `t_vuwatts` (`test_txc_glue.c`), `t_vu_watts` (`test_pwrfloor_glue.c`), cases in `test_pwrwords.c` and `watts.test.js`, and the stand-in `vuwatts_stub.h`.

## 5. Open, for the TX review
1. `vu_target_at` (`pmr171_txcarrier_glue.c`): the one place a figure becomes a drive target.
2. `vu_set_dw`, `SetPwrW` and `StepForm`: which figure counts, and what clears it.
3. On a channel with no power of its own, the knob sets the VFO's figure for the band, and it stays after the channel. On HF it goes back.
4. The red mark for a saved step over 25 (`step_red`, main screen) still looks at HF's figure, so it can show on V/UHF with watts set there. Display only.
5. Between the BK4819's readings "about 5 W" is the top, not a reading: the rule lands between 3 W and about 5.5 W there.

## Next
Done: the brief's four parts, switched off. Left: the firmware build (queued), the panel simulator's power scenes with watts on V/UHF (its stand-ins say V/UHF isn't keyed, so no scene shows them yet), the manual's transmitting chapter once a band opens, and the TX review. #469 is merged; `master` has moved on since this branch's base.
