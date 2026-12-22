# tune-swr-accum: repeated short TUNE presses into a bad load (22 Dec 2026)

Branch `tune-swr-accum`, on #208's approved head 1155b5d1, which already holds #232's 26281db6 (an ancestor), so the brief's merge of #232 changed nothing. Test only; no firmware change. No radio, no key-up.

## Question
Known issue 12 (#320's list): "Short TUNE presses repeated in a row don't add up to an SWR trip while the 2 s TUNE hold is on (from a code read of #208, not run)."

## Answer
- Above the tune limit (SWR 10), and with no SWR reading, a run of short presses trips. #208's tune-fix-2 (0fbebe652) carries the hold's high-SWR time across TUNE key-ups with #232's rule. The known issue is wrong for this case.
- Between the SWR threshold (3) and the tune limit (10), short presses never trip: each press gets a fresh 2 s hold for the tuner to match. One long press at SWR 8 trips just after its hold. This is #208's design, pinned by its test "eight 1.5 s TUNE key-ups at SWR 8 ... no trip". Whether a run of short presses at SWR 3 to 10 should trip is a question for the owner (question 99).

## Test
b6b357caf adds `test_tune_taps` to `firmware/test/test_txprotect.c`: TUNE pressed 0.3 s every 0.5 s for 10 s at SWR 14, 11 and unknown (NaN); each run trips, and its keyed time to trip is at most twice one long press's plus 0.3 s. test_txprotect on b6b357caf: ok, 0 failed. The actual times were not printed.

## Next
Known issue 12 in #320 changes to say the SWR 3 to 10 case. A change to make a run of short presses at SWR 3 to 10 trip waits on the owner's answer.
