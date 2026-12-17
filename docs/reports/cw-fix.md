# cw-fix: CW power at every pitch, and the carrier on the dial (17 Dec 2026)

Brief `~/.local/state/openpmr/briefs/cw-fix.md`. Base `0de59b68` (master). Design from `docs/reports/cw-pitch.md` (#110) section 3.

## Progress
- Tests first: the carrier-on-the-dial and the tone-level tests in `firmware/test/test_txcarrier.c`, with `txc_cw_envelope` as master's behaviour (no change): 7 checks fail.

## Next
The fix: CW off zero IF on the PMR, the envelope on FM's translate frequency, CLK2 offset as FM's, no BK4819 offset in modes 6-8.
