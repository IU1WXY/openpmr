# vu-factor: V/UHF drive from each radio's own stored values

30 Dec 2026, branch `vu-factor`, cut from `vu-try` at 052b73243. No radio, no probe and no firmware build were used.

**In short:** the radio's own two values are read and used by the stock's rule, but a value higher than the bench radio's does not raise our drive. The brief asked for both directions. On 2 m, raising it isn't safe on what we know (section 2), so it is held by one number until it's decided.

## 1. The stock's rule, checked in its code
- `0x08045978`, board variant A 2: factor = stored value / 100 x `ts+0x5d6` / 100. The value is `ts+0x5d0` on 2 m, `ts+0x5d1` on its other V/UHF bands up to band 13. Then x S / 20 on power range 0 or x S / 10 on range 1, and 0.55 at most. As `vu-trace.md` and `stock-cmp-a.md` mistake 5 have it.
- The settings table (`0x080e860c`, `0x080e8624`): ids 486 and 487, default 100, range 0 to 250. V3.7.7's default of 45 is from `stock-377.md`; I didn't read that image. That `ts+0x5d6` is always 100 is from `stock-cmp-a.md`, not checked again.
- The rule doesn't look at the mode. Boards with another variant A take other branches; ours has no V/UHF drive row for them in `txcarrier.c`.

## 2. Why a higher value doesn't raise our drive
- The stock's own top factor on the bench radio on 2 m was 0.0100 (`vuhf-stock-readings.md`). The lowest row of the drive curve read on that radio is 0.0125, at 0.002 W, and 5 W takes 0.0378. So on 2 m its stored value doesn't say what drive it needs.
- Used as a ratio, the default of 45 would put the first moment of a 2 m key-up at the 0.55 cap, where the bench started at 0.0195. The start is meant to read under 0.5 W, and the 6 W stop can take up to a second (`vu-try.md` section 3).
- So `EEPROMCAL_VUD_RAISE` (`firmware/eepromcal/eepromcal.h`) is 1: never over the bench radio's drive. A lower value lowers ours with it. The tests of the rule pass at 1, 2 and 1000 as well.
- What would settle it: on a radio with a higher 2 m value, the watts at the bench's start, 0.0195, and one or two steps up. If they match the bench's, the value has no place in the 2 m ladder.

## 3. What is built
- `eepromcal_vu_drive` reads ids 486 and 487 in the same read as the other transmit calibration. Nothing writes the chip. Never written, 0 or over 250 gives 45, the lower default. The stock allows 0, which is no drive at all; I took it as out of reason.
- `eepromcal_vup_factor`, the BK4819's own FM: the stock's rule in place of the table.
- The IF path's ladder (2 m sideband first): the rule still counts in the bench radio's factor, and `vuf_out` in `pmr171_txcarrier_glue.c` turns it into this radio's as it leaves. Its four uses are the start, each step, a keyed move and the factor asked for. The 6 W stop, the climb and the SWR trip are untouched.
- About, Calibration: "all but the 2 m drive value", "all but the 70 cm drive value" or "all but the V/UHF drive values".

## 4. Half and twice the bench radio's value
IF path, factor in FM's terms: a steady carrier's start / the top / speech at the most it aims at. Before, every radio got the middle row.

| Stored value | 146.520 | 440.000 | 446.000 |
|---|---|---|---|
| half, now | 0.0098 / 0.0176 / 0.0139 | 0.0301 / 0.0719 / 0.0606 | 0.0510 / 0.1123 / 0.1021 |
| the bench's, before and now | 0.0195 / 0.0352 / 0.0278 | 0.0602 / 0.1438 / 0.1212 | 0.1021 / 0.2246 / 0.2042 |
| twice, now | as the bench's | as the bench's | as the bench's |

Watts of speech by the bench's curve, worked out, not measured. "Gain follows": a radio with half the value needs half the drive.

| Stored value | If the gain follows, before / now | If its gain is the bench's, before / now |
|---|---|---|
| half, 146.520 | 10.7 / 2.0 | 2.0 / 0.01 |
| half, 446.000 | 11.1 / 2.8 | 2.8 / 0.23 |
| twice, 146.520 | 0.01 / 0.01 | 2.0 / 2.0 |
| twice, 446.000 | 0.23 / 0.23 | 2.8 / 2.8 |

- The PA gave about 11 W at most on 2 m; the curve's figures above its last row are only a square law.
- The BK4819's own FM, range 0, step 25: 70 cm 0.400 before; now 0.200 at half, 0.400 at twice. 2 m 0.0005 at every step before; here up to 0.0100. **Not so any more:** `vu-17.md` holds both bands at what they were measured with, 0.0005 on 2 m. The stock's FM watts didn't change over that range on 2 m.

## 5. Tests
On 3238d7dd3, each host test run by itself.
- **Passed:** `test_eepromcal`, `test_vufactor`, `test_cplload_glue`, `test_txcarrier`, `test_uiapps`, `test_txc_glue`, `test_vu2m`, `test_vu70`, `test_vu70g` and `g2`, `test_vu_open_own`, `test_vu_ways_own`.
- **Passed on the working copy just before the first commit, 734de1fc1; since then only a comment and one test line changed:** `test_ambench` and 14 more that build these files.
- **New cases:** the bench radio gets, to the last bit, each factor the ladder gave before; a radio at half goes through the same key-up, climb and keyed move at half the drive (FM, USB and CW, 2 m and 70 cm); the other band's value never enters.
- **Fails, and did before this branch:** `test_spur`, 6 failures at 052b73243 as here, FM at 144 and 146.52 MHz.
- **21 broken copies,** one change each: all caught.
- `newstatics.py`: every new static has its line.
- `armsyn.sh`: 172 files, plain and `dev`, 0 with errors, on 42753823e (this report's first commit, the same code).

## Next
1. Decide whether a higher value may raise the drive, band by band, after the reading in section 2.
2. Merge with `vu-try` and `vu-modes`: a trial merge with each, one at a time, had no conflict on 30 Dec. The merged code wasn't built.
3. A firmware build, the full suite and panelsim have not been run.
