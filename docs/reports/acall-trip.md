# acall-trip: does ACALL see every TX protection trip?

Brief: `~/.local/state/openpmr/briefs/acall-trip.md`. Branch `acall-trip`, from origin/master 3c85c3cc. No radio.

## Findings

1. Trips that can fire while keyed (`firmware/txprotect/txprotect.c` :130-177, `out->tripped`): TXPR_NO_CLOCK,
   TXPR_HIGH_TEMP, TXPR_NO_TEMP, TXPR_NO_SWR, TXPR_VSWR_HIGH, TXPR_WATT_HIGH, TXPR_TOT (the TX timer). The other
   reasons (voltage, model, band, setting, TX switching values) only refuse a key-up. `out->unkey` with no model row
   (`!b`) unkeys without a trip reason. Confidence: high (read the tick).
2. Only TXPR_WATT_HIGH moves `pmr171_txr_count` at the trip (`pmr171_txprotect_glue.c` :204-208, `Pmr171TxRefuse_Note`).
   The six others move it only if a key-up is asked and refused while the trip's latch holds (`radio_management.c` :1556).
   Confidence: high (every `Pmr171TxRefuse_Note` caller grepped).
3. So during an ACALL run, a TX timer, SWR, temperature, clock or SWR-watchdog trip takes TX down under the TEXT sender,
   whose tick notes a drop (`pmr171_cwtext_glue.c` :105-109), and ACALL ends as ACL_E_DROP with no reason shown,
   not as ACL_E_TXTIMER or ACL_E_TRIP. Whether a refused key-up can come first on the radio (it would then report the trip)
   is not known: it would need ACALL's poll to see the send as done before the drop, a timing only the radio shows.
4. Other users of `pmr171_txr_count`: `pmr171_txrefuse_glue.c` (counts, for SWD), `pmr171_acall_glue.c`, and the
   stubs in `tools/panelsim/main/stubs.c` and `firmware/test/test_acall_glue.c`. Nothing else reads it.

## Tests before any fix

`firmware/test/test_acall_glue.c`, new block "acall-trip": one run per keyed trip, the trip modelled as the glue takes it
(TX down, the sender's drop; the watt trip's refusal note). Run on the test commit: 127 checks, 12 failed.
Pass: TXPR_WATT_HIGH (ends ACL_E_TRIP, its text). Fail: TOT, VSWR_HIGH, HIGH_TEMP, NO_TEMP, NO_CLOCK, NO_SWR, each ended
as ACL_E_DROP (9) with no note (two checks each). TX ends in every case (the sender's queue cleared once).

## Next
Fix: a per-trip counter in the protection glue that ACALL reads beside `pmr171_txr_count`.
