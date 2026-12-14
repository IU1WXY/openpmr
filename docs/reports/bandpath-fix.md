# bandpath-fix report (running record)

Brief: `docs/briefs/bandpath-fix.md`. Started 14 Dec 2026 22:38 UTC.

## Done
- firmware: `firmware/rfpath/bandfollow.h` (follow and key-up checks), `test_bandfollow`, TXR_PATH_MISMATCH (wire 61, "TX off: band filter not set").

## Next
Fork glue: applied_hz and LO in `pmr171_rfpath_diag`, the follower each main-loop pass, the key-up check before `Pmr171TxCarrier_Key`; then `diag`; then the checks.
