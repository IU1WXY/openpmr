# vu-try: FM on 2 m and 70 cm behind a switch in Settings, off by default

30 Dec 2026, branch `vu-try`, cut from 562f33bfe. No radio and no probe were used: everything here is tested on a computer only.

## 1. What is built
- **The setting,** id 638, "V/UHF transmit" in Settings › Transmit: off or experimental, off as it comes, kept over a restart.
- **It goes on only at the radio.** Picking "experimental" opens a page that asks. The yes is ▶ on the radio's own keys, begun a second or more after the page came up. The knob does nothing, any other key is a no, and so are 30 seconds. A link, CAT, a backup, a file or a USB keyboard can turn it off, never on (c4a9792d5).
- **One writer:** `pmr171_vutry_glue.c` alone writes the word in force, `vu_try_on`, and only in receive. Turned off while keyed on either band, it ends the key-up first.
- **What it opens:** narrow FM from the microphone, 144 to 148 and 435 to 450 MHz. CTCSS goes out under the voice when it is set; the manual says so. Everything else is refused with its reason, and 87 names the setting's place.
- **2 m has one level and no power control:** the one row 48 read, 3.28 W at 146.520 MHz and 12.0 V.
- **A faster stop:** two readings in a row over 9 W end the key-up (397bd8cf4). In the first 320 ms a reading counts as half, since the meter reads high just after key-down.
- **"~" in front of the live watts and SWR** on these bands, and About's last row, "Last V/UHF transmission": one page to photograph (e7b356b15). It is kept in memory only, so switching the radio off clears it.
- **Words:** manual 03, 04, 05, 06, 10 and 12, known issues and the CHANGELOG, in a place of their own under test.17 (3f1fc578c). The README has no table row on these bands, so it is unchanged.

## 2. Numbers taken on trust, not read
| Number | Taken as | Row that reads it |
|---|---|---|
| Reflected's counts a watt on 70 cm, `VU70_CHIP_REV_LINE` | forward's line | 13 |
| The same on 2 m, `VU2M_CHIP_REV_LINE` | forward's line | 14 |

- So the SWR shown, and the SWR trip, rest on a number nobody has read. `VU_TRUST` names both, and forward's number typed in without that word stops the build.
- **Not known:** 2 m's watts and stray signals at 144 and 148 MHz, at 13.8 V, and on any second radio; whether 70 cm FM reads high just after key-down as 2 m does (the allowance is applied to both).

## 3. A radio that isn't like the one read (worked out by `test_vu_open`, not measured)
Antenna at SWR 1.1. The time is from key-down to the end of the key-up; in brackets, before the faster stop.

| | 3 dB hotter | 6 dB hotter |
|---|---|---|
| 144.010 MHz | 5.1 W, goes on | 10.2 W, 0.4 s |
| 146.520 MHz | 6.6 W, 1.1 s | 13.1 W, 0.4 s (0.6) |
| 147.990 MHz | 7.7 W, 0.95 s | 15.3 W, 0.4 s (0.5) |
| 435.000 MHz | 9.5 W, 0.4 s (0.8) | 19.0 W, 0.1 s (0.4) |
| 440.000 MHz | 7.0 W, 1.1 s | 13.9 W, 0.4 s (0.55) |
| 446.000 MHz | 4.3 W, goes on | 8.5 W, 0.9 s |
| 449.990 MHz | 2.9 W, goes on | 5.8 W, goes on |

- **A mistake in this report's first half, put right:** the 6 W stop isn't late because of the early reading. It adds up 1250 ms, weighted by how far over the limit the power is, so 6 to 9 W still takes about a second.
- A good radio at 3.3, 4.0 and 4.8 W goes through, with an early reading of 1, 1.4 and 1.98 times. One odd reading of 14 W ends nothing.
- With the trip at 3 and reflected as assumed, SWR 3.2 ends at 1.2 s or sooner.

## 4. Tests
- **Host, on 4c32bc1dd,** 52 programs, each by itself: 50 passed. `test_undercover` didn't build and `test_usbkbd` failed; both were mended in 02ef81e56, where they, `test_vutry` (6773 checks) and `test_uiapps` (98812) pass. `test_vu_waits` passed on e7b356b15's firmware code.
- **Web,** the protocol and settings tests: 89 passed on 4c32bc1dd.
- **New statics check:** none missing. The full host suite and a firmware build weren't run: they are the queue's.
- **Broken copies:** 14, one guard undone in each, in a throwaway copy. A test caught every one: the row's refusal, the page's question, the ▶ rules (3), the knob, the link's keys, the off's unkey, the word cleared while keyed, off in transmit, the hot stop, one reading being enough, the early allowance, 2 m's bias. The knob and the one reading weren't caught at first, so `test_vutry` and `test_vu_open` were sharpened.
- **Tests changed because they held an old answer:** `test_spur` (narrow FM on 2 m is 87 now, not 76), `test_meters_glue` (446 MHz's SWR is known in the shipped numbers; it failed on 397bd8cf4, mended in e7b356b15), `test_settings` (one row more), `test_usbkbd` (its distance from the keyboard's guard, in lines, grew with `row_set`).

## 5. For the reviewer, in this order
1. `pmr171_vutry_glue.c`, whole, and `Pmr171TxSwitch_VuOut`.
2. `row_set`, `page_set` and `vt_*` in `pmr171_uiapps_glue.c`.
3. `TXPR_VU_HOT_*` in `txprotect.c`: is 9 W, twice in a row, right with reflected on trust?
4. `Pmr171TxSwitch_DriveOps`: 2 m's lower bias. `VU2M_CHIP_PA36` is the one word let through the BK4819 driver that isn't the stock's.

## Next
1. **The panel simulator hasn't passed.** Its build stopped four times on this branch's code; each stop is mended, the last (a helper used before it was declared, in `sim_main.c`) with this report's push. So the ten `vt` scenes have never run, and one may still fail. Run `python -I tools/panelsim/check.py` and read the `vt` and `about` scenes first.
2. **ARM syntax:** the plain check on 3be282a5f read 80 files and found one error, a missing header in `pmr171_vutry_glue.c`. It is mended in 69bb4ca9f, and that file and `pmr171_uiapps_glue.c` then passed by themselves, plain and `dev`. The whole `armsyn.sh` run, plain and `dev`, `since=562f33bfe`, is still to run on the last commit.
3. The firmware build, after the radio's rows 13 and 14 have read the two numbers taken on trust.

## 6. Joined for test.17, and Full power (30 Dec 2026, branch `test17`)
Cut from `vu-17` at da3a093d8. No radio, nothing keyed.

- **Joined:** the batch of 30 Dec in c2499d7f9, APRS and packets in c55865486, the mends of both in 5359cb78a.
- **The beacon keeps both:** its place comes from the GPS or the grid, and on 2 m and 70 cm it goes out by the chip's tones.
- **The warning page** has one set of words, five lines: what opens on each band in one line, three on SWR, one on APRS. **The APRS line as it came was too wide for the screen** and seven scenes failed on it; it is shorter since 7ab817fc7. Panel simulator on 414ae7693: 297 of 297 scenes, and I looked at the page and at the last-transmission page.
- **Code no build compiles:** I looked for conditions on a name nothing defines, in the 289 C files that differ from test.16. None is left in what this release adds. A name that is defined, but in a header the file doesn't include, wouldn't show.
- **Flash room,** built on c55865486: 71,012 B free in bank 1, 5,476 over the least.
- **That build failed its layout check, by a false alarm.** The check follows calls by name, and two files had a function called `apply`: the settings pages' own, in the second bank, and the keys', which writes the store. The settings pages' is `set_value` now. In the built image it calls `st_clamp` and the page's setter through a pointer, nothing else. **The pointer is real:** through it the second bank's code does start a store write, in the batch's image too, and the check doesn't follow pointers. Whether that is allowed is for the review.
- **Tests:** the 54 host tests whose source differs from `master`: 50 passed on c55865486, and `test_aprs_glue` and `test_vutry` after their mend. The other two, `test_vu_open` and `test_vu_ways`, pass at the 13 sums of steps they are built for and as shipped, on 5359cb78a, as does `test_vu_waits`. Web 89, `usbctl` 229 on the refusals. ARM syntax, 191 files, plain and development: 0 errors. New statics: none missing.
- **Full power:** built, section 7.

## 7. Full power (30 Dec 2026, branch `test17`)
Nothing keyed, no radio. Narrow FM from the microphone alone, by the BK4819's own FM.

| Dial | Level (0x36) | Watts read at 12.0 V | Stop | Under the stock |
|---|---|---|---|---|
| 144 to 148 MHz | 0xFF90, the driver's bias as at On | 10.44 (rows 2, 4) | 20 W | 0.3 dB |
| 435 to 442 | 0, as On | 4.76 at 435, 3.50 at 440 (row 42) | 11 W | 1.5 to 2.8 dB |
| 442 to 446 | 1 | 4.70 at 442 (row 46) | 11 W | about 1.5 dB |
| 446 to 450 | 3, never over the unit's own | 6.86 at 446, 6.53 at 449.990 (rows 3, 45) | 11 W | level |

- **Starts at full only** with the setting at 2, an ITU region, no heat or long-sending hold, Watt protection at or over the table's watts, and the PA's heat known and at 45 °C or under. Else it goes out at On.
- **Goes down to On,** for the rest of the key-up: any hold, 50 °C, the setting turned down, Watt protection set under the watts, or a keyed move over 500 kHz or to another level. The word goes out before the carrier moves; if that write fails the key-up stays at full with its stop, and a move is refused. The stop stays 310 ms after the step down, while old watts still come in.
- **Ends it:** two results over the stop (the first 320 ms halved), Watt protection's time, the SWR trip, 8 results under the least watts, 70 °C, supply, TX timer, TX lock, the setting turned off. No time limit of its own.
- **A hold can end it, as it does at On today.** After 150 s keyed in 300 s the hold is step 10, 2.5 W. On's least is 3.3 W on 2 m, 3.5 at 440, 3.9 at 446, so the key-up goes down and then ends. The PA's heat, with PA throttle from at 50: step 20 (4.2 W) at 50 °C ends it near 435 MHz (4.8 W), step 15 (3.3 W) at 55 °C near 440 and 446, step 10 at 60 °C on 2 m. From the code, not timed on a radio.
- **Who may set it:** `Pmr171VuTry_Set(2)`, only from the second question's yes on the radio's own key. A link's, CAT's, a backup's or a reset's 2 is refused with "Turn it on at the radio". The store holds 1. A backup made at full holds 2, and restoring it is refused where the radio is at off or on.
- **SWR trip at 3, at 10.4 and 6.9 W (model):** with reflected as trusted, a true SWR of 5 ends after 450 ms and 10 after 200. With half its counts, 3, 5 and 10 read 2.09, 2.78 and 3.75, and only 10 ends, after 850 ms.
- **Model, 12.0 to 14.8 V:** a good radio goes through at every frequency read, with forward reading up to 1.98 times high at first. 5 % over a stop ends within 450 ms.
- **Not known:** the V/UHF final's heating rate, and where the sensor sits beside it. The first long key-up at full is a bench row: a load, the PA's heat every 5 s, up to 150 s.
- **Tests:** TESTLINE

**For the reviewer, first:** `vu_full_at`, `vu_full_down` and `Pmr171TxCarrier_Reading` in `pmr171_txcarrier_glue.c`; then `txpr_watt_limit_full` and the fast stop in `txprotect.c`; then the gate in `row_set` and `vt_answer` in `pmr171_uiapps_glue.c`.

**Next:** the transmit review, then `tests-needed.md` test 1.
