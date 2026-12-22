# tune-swr-accum: repeated short TUNE presses into a bad load (22 Dec 2026)

Branch `tune-swr-accum` (#324), on #208's approved head 1155b5d1, which already holds #232's 26281db6. Then branch `tune-swr-accum-2`, on #324's head ae1678ed7, for the owner's yes to question 99. No radio, no key-up.

## Question
Known issue 12 (#320's list): "Short TUNE presses repeated in a row don't add up to an SWR trip while the 2 s TUNE hold is on (from a code read of #208, not run)."

## Answer (tune-swr-accum, test only)
- Above the tune limit (SWR 10), and with no SWR reading, a run of short presses trips: #208's tune-fix-2 (0fbebe652) carries the hold's high-SWR time across TUNE key-ups with #232's rule.
- Between the SWR threshold (3) and the tune limit (10), short presses never tripped: each press got a fresh 2 s hold, as #208's test "eight 1.5 s TUNE key-ups at SWR 8 ... no trip" pinned.
- b6b357caf adds `test_tune_taps`: TUNE pressed 0.3 s every 0.5 s at SWR 14, 11 and unknown (NaN) trips, in keyed time at most twice one long press's plus 0.3 s.

## The change (tune-swr-accum-2, the owner's yes to question 99)
The 2 s hold of plain TUNE at the lowest step is no longer the first 2 s of each key-up. It is 2 s of keyed time with SWR results over the threshold, added up across TUNE key-ups in `txprotect` (so front-panel, CAT and link tunes all get it), on #232's rule:
- each result over the threshold (or unknown) adds its share of keyed time, under the forward floor too (the safe side), capped at 2 s;
- unkeyed, the time fades at half speed (4 s unkeyed gives the full hold back); a result under the threshold with a reading (a match) takes off half its share;
- the time is taken before the hold is read, so the result that uses the hold up meets the normal trip.
Our own tuner's tune (`swr_tune`) keeps its own limit and counts, unchanged.

Known issue 12 in #320's list is fixed by this branch: a run of short presses into SWR 3 to 10 now trips. #320 is not edited here.

## Commits
- 464b2ee9b tests first. On it, test_txprotect failed 8 checks (the new behaviour) and passed the matched-press and 4 s reset checks, as expected.
- ea5dd0714 the fix. test_txprotect then failed 1: readings that come and go (SWR 8 and 1.3 by turns) held the hold time at its 2 s cap and never tripped, since the hold was read before the result's time was added.
- 2707e6a4f reads the hold after the result's time is added. test_txprotect: ok, 0 failed.

## Tests changed (the owner's yes to question 99 changes #208's behaviour)
- `test_tune_hold`: "a new key-up of the tune carrier: its own hold" becomes: a re-key at once after the hold gets no new hold (trips within 19 ticks), and 4 s unkeyed gives a full hold back.
- `test_tune_hold_keyups`: "eight 1.5 s TUNE key-ups at SWR 8, no trip" becomes: they trip at the 2nd key-up.
- New `test_tune_hold_accum`: at SWR 8 and 4, one long press trips after the hold (2200 and 2750 ms, printed on 464b2ee9b); 0.3 s taps every 0.5 s trip within twice that plus 0.3 s; 1.5 s presses 0.3 s apart trip within one long press plus 1.5 s. A press matched inside the hold never trips, and the next search gets its hold back; twenty presses each matched after 0.5 s never trip; 1.9 s at SWR 8, then 4 s unkeyed, then 1.9 s again: no trip, with 1 s unkeyed: the trip; 1.5 s presses with SWR 8 and 1.3 by turns trip by the 12th.
- Every other test unchanged, `test_tune_taps` included.

## Checks on 2707e6a4f
test_txprotect ok 0 failed; test_txpforce, test_rtsrule, test_meters_glue, test_tune_glue, test_banddrive, test_txchain (117 pairs), test_uikeys (11124 checks), test_hop (77), test_hopsync (56), test_hoprun (16): 0 failed. `txpr_t` gained `tune_hold_ms`; every test binary that includes txprotect.h built. Full host suite: not run (the merge-check queue runs it). Firmware build: queued in the coordinator's build queue after this report's commit, result not known here.

## Defaults chosen
- The hold's cap is the hold itself (2 s), so the fade back to a full hold is at most 4 s unkeyed, as the brief's reset rule asks.
- A result under the forward floor still uses up the hold (only the hold; it adds nothing to the SWR time).
- A matched result gives hold time back inside a key-up too (#232's rule). So one case trips later than before: a load that matches and then goes back over 3 in the same key-up gets more hold, where the old hold ended 2 s into the key-up. Readings over the tune limit trip as before. For review.

## Why a new branch
Aram approved #324 at ae1678ed7 (checked by the API before pushing). The brief does not say this change is worth that approval, so it went on `tune-swr-accum-2` (draft pull request based on `tune-swr-accum`), and #324's body and head are untouched. Folding it into #324 (a fast-forward of `tune-swr-accum` to this branch) dismisses Aram's approval: the coordinator's call.

## Next
The firmware build's result; the coordinator chooses between this draft and a push to #324; then #320's known issue 12 can be marked fixed. The change is tested on the host only; whether to try TUNE into a mismatched load on the radio is the owner's call.
