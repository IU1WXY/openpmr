# tuner-gap: what the tuner still needs for 1.0 (17 Dec 2026)

Brief `tuner-gap`. Docs only, no code change, no radio, no build. Read from `origin/master` at 6adfefc0 and the open pull requests, about 10:50-11:10 UTC. G = `uhsdr/mchf-eclipse/drivers/pmr171/pmr171_tuner_glue.c`, T = `firmware/tuner/tuner.c`, TH = `firmware/tuner/tuner.h`. Brief vs repository: #103 is an issue (the SWR trip), not a pull request; the 1.0 roadmap is on `roadmap-1-0` (PR #59), not on master.

## 1. The 1.0 requirements (roadmap-1-0 lines 27, 35, 43)
| Requirement | Now |
|---|---|
| L27 a match memory per part of a band | in #83: 24 matches, ±0.5 % reach; merge check passed on 9e87e235 (09:23 UTC); the last approval was dismissed, so it needs approving again |
| L27 a review of how the storage is used | done: #60, 8751f8ee (`docs/reports/tuner-memory.md`) |
| L35 the tuner doing what the stock's does | row by row in §2 |
| L35 our search the default once shown reliable | the stock's search is the default (T:45, TH:71; #38, 244994ff). No radio row compares the two searches: missing (job J2) |
| L43 the relays tried on the radio | not yet: the relays are held off (G:62-73, `TUN_RELAYS_ON` 0). Rows 1-2 below, #26, #104, job J1 |
| L43 `tune-ui` | #74 |
| L43 `link-tune`, `tuner-auto` | no branch, no pull request, no brief. Only `docs/reports/stable-plan.md`:29 and :68 name them; their scope is written nowhere I found: not known (J3, J4) |

## 2. tuner-plan §1, from the code on master
| # | Row | Code now | Verdict |
|---|---|---|---|
| 1 | On/off | `tun_key` T:760-771, G:225-241 (added 2034d001) | done, same |
| 2 | Icon | four states, T:783-790 | done, different as asked; the keyed colour is in #74 |
| 3 | Long TUNE | recall first, else a tune (T:767-770); the tune is refused while the relays are held | missing on the radio: #104, J1, rows 1-2 |
| 4 | Auto tune | row 567, kept (16 Dec 04:45 UTC); trigger G:370-373 also held (`auto_pend = TUN_RELAYS_ON`) | done in code, held |
| 5 | Accept limit | stock search keeps up to 105 % (TH:73, T:79-85; c29b26a8), never over 95 % of the trip (TH:74; #68, 20b3c065) | done, same, plus the cap |
| 6 | The search | stock's by default, ours a setting (G:181) | done (#38); ours as default: J2 |
| 7 | Tune carrier | the user's mode; the lowest step forced (G:297-298) | CW in #27, which #74 holds; power the lowest by tuner-plan question 3 and the owner's gate |
| 8 | Tune length | rows 569-570, 3 s backstop (G:310) | different; question 4's default keeps rows 569-570 |
| 9 | Each reading | 30 ms settle (TH:65), 20 ms dwell averaged, first reading dropped (T:581-594) | different averaging; whether it matters at the lowest step: row 5 |
| 10 | Relay set | 12 bands (TH:49) | #83 makes 24 parts |
| 11 | Memory | written after the unkey, never in TX (G:462-480; 56c20eee), read once at start (G:482-500) | done, different (question 2's default keeps them); never run on the radio: row 7 |
| 12 | Bypass | T:464-468 | done, same |
| 13 | Start-up | G:199-203 | done, same |
| 14 | Band change | recall on a new band (G:342-355) | ours done; the stock's: not known (never read) |
| 15 | Trip in a tune | held while tuning (T:792-795), TOT still ends it (G:315) | done, same plus TOT |
| 16 | Failed tune | bypass, grey T, no trim (T:470-504) | different; question 5's default keeps it |
| 17 | Trim gate | meter only, when matched and keyed (T:666-669, G:250-255) | different: the trip untrimmed; no job holds it |
| 18 | A match's trim | none written | different; where the stock's write goes: not known |
| 19 | Remote | TUNER_STATE pushed (G:377-387) | app panel in #35; the list and clear of saved matches: missing (J3) |
| 20 | The trip itself | default 3, lowest 2 (`ui_configuration.c`:383) | issue #103, open |

## 3. Open pull requests
- #74 `tune-ui`: approved at 16328a1c (08:27 UTC); holds #27; 19 commits behind master; no merge-check result. Conflicts (`git merge-tree`): with #83 in `test_tuner.c`, with #104 in `test_tuner.c` and G. Its firmware at 14796bf5 failed the layout floor by 380 B; the figure at its head is not known.
- #83 `tuner-memory-build`: above. #104 `tuner-relay-safe` (base #83): changes requested 08:29 UTC; fix e0d68d06 posted 08:43 UTC, its build and Aram's re-review owed; it lacks #83's current head.
- #26 `tuner-relay-image` (row 2's image): approved 16 Dec 06:53 UTC, 258 behind master; its body says the byte compare, its build and the host tests waited on the build lock; whether they ran later: not known.
- #69 `tune-dit-guard` (base #27): approved; not in #74 but merges with it clean; retarget once #74 is in. #35 `tuner-app`: approved at 52ad9503, 60 behind master, no merge-check result.

## 4. Missing jobs
- J1 relays-on: after rows 1-2 pass and #104 merges, build `firmware-pmr171` with `PMR171_TUNER_RELAYS` (`tools/build-uhsdr.sh`, or drop the hold at G:62-73); host tests of the key texts and auto trigger. Opus high, about 25 calls and one build. No branch defines the flag today (checked master, #83, #104, #74).
- J2 search-compare: a `run.py` row for each search on one band and load (readings, time, SWR, the owner's meter); the default changes only on the owner's word. Sonnet, about 20 calls, then a device run.
- J3 link list and clear of saved matches (`docs/reports/tuner-memory.md`:42-43): oproto, G, `web/tuner.js`, `docs/protocol.md`. Opus high, about 40 calls. Whether this is `link-tune`: not known.
- J4 `tuner-auto`: row 567 and its trigger are in code; what the job adds is not known. The coordinator names its scope or drops it.
- Rows 14, 17 and 18: add SWD reads of a band change and of the trim's target to tuner-plan row 4. Sonnet, about 8 calls, docs only.

## 5. Shortest path to the owner's gate
The gate: "the internal tuner saves tunes and the tune is set below 2 swr". In order:
1. Row 1 (stock, SWD reads, no key-up): can run now.
2. #26 brought up to date and built; row 2 (no key-up; the owner there to hear the clicks).
3. #83 approved again and merged; then #104 (its build, Aram's re-review, #83 merged in, check) merged.
4. J1 relays-on, built and merged. #74 (with #27) and then #69 are not needed for the gate itself; without #27 the tune keys in the user's mode (in USB a 750 Hz tone, `tune-swr-low.md` §1). Whichever of #74 and #104 goes second takes the conflict.
5. Row 5 on 40 m at the lowest step with VSWR-TUNER at 1.9: the stock search then keeps up to 1.99 (190 x 105 / 100, rounded down, T:79-85). With the defaults (accept 3.0, trip 3) a match is kept up to 2.85. An SWR trip of 2 caps every match at 1.90.
6. Row 6 (recall after a band change; a 3 s key-up reads about the stored SWR), then row 7 (power off and on, saved matches).

## Not known, and what would settle it
- "Set below 2 swr": the VSWR-TUNER setting under 2, or a tune that reads under 2:1? Step 5 meets both if it matches; the owner settles the wording.
- Whether row 5 saves anything with the outside ATU left in (tuner-plan question 6): a bypass that reads under the limit ends as `TUN_RES_BYPASS_OK` and leaves the band with no match (T:516, G:264). The owner says how the ATU is set for rows 5-7.
- Our SWR at the lowest step: ours read 1.0-2.6 on the antenna where the owner's meter showed a match (`tune-swr-low.md` §2), so "under 2:1" on ours is not known to be under 2:1. The owner's meter at rows 5-6 and Aram's rest-level and dummy-load counts settle it.
- Whether the lowest step gives a counted reading in each dwell (T:594, an unread dwell ends the tune, T:607): row 5.
- Flash room with #74, #83 and #104 together: the merge checks settle it.

## Next
The coordinator: J1-J4 briefs, the owner's two answers above (the wording, the ATU), then step 1.
