# mode-hidden-cat: CAT and the link set modes hidden from the Mode key

Brief: `mode-hidden-cat` (22 Dec 2026, the owner's yes to question 93). No radio, no key-up.

## Found
- Stock CAT 0x0A and the link's STATE_SET bit 2 both go through `Pmr171Cat_ModeApply` (`pmr171_cat_glue.c`), which passed UHSDR's enable (`RadioManagement_IsApplicableDemodMode`, the "CW on Mode" and "Digital on Mode" bits of `ts.demod_mode_disable`) to `cat_rsel_set`; `cat_mode_applies` (`firmware/cat/cat_dispatch.c`) refused CW and DIGI with it off.
- FT-817 CAT's mode set (`cat_driver.c`, `FT817_MODE_SET`) reads no hidden list: it already sets CW with "CW on Mode" off (by reading the code; no host test covers it). Its keyed rule is #311's.

## Done
- Test first (commit TBD): `test_cat` 2 checks and `test_catmode` failed with CW and DIGI hidden.

## Next
- The fix in `cat_dispatch.c` and the glue, then the docs.
