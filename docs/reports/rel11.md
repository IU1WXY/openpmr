# rel11: test.11's public text (15 Dec 2026)

- Written: `CHANGELOG.md` § test.11 (599af4d9), `docs/public/release-notes-test11.md` (984d7cf2), `README.md` status, works, doesn't, not tested, known bugs, testing (4fc208af), `docs/public/facebook-post.md` test.11 post at the top (02f21942); "10 m from 28 MHz" wording in the last commit.
- Rows named: radio-check-2, -5, -7, -10 to -14 row numbers; "15 Dec" is the owner's test session in STATUS.md's Pick up here (merge 30 build), not a test-record or check-report row.
- Placeholders for the coordinator: the SHA256SUMS block in the notes (`<sha256 of FW-NEW.bin>`, `<sha256 of the archive>  <archive>`, two archive lines); the post's download link assumes tag `v1.0-beta1-test.11` (test.10's pattern).
- Left out, not traceable to a user-visible change or not in this build: ft2-core (FT2 waits on ft2-radio), dial-own (what changed for the knob not traced), js8-formats, js8-tactical, subspace-study, cat-unknown, cat25-regionx, osc-own, bank1-room, bank2-code, screen-read, vu-exp2 (V/UHF still refused), cw-drive (no code change).
- Not stated: the HF watt limit's default (settings.c's default column not decoded), whether the tester's current with no power out is fixed (written as not known).
- Way back to stock: no row this release found; the notes say it was tried on 7 Dec 2026 and not repeated on test.11 (checklist 6.4 is still owed).
- Checks: `grep -n "TODO\|XXX"` on the four files: none; each "Tried on the radio" in the test.11 entry names a check or 15 Dec (11 lines).
- Next: none; the coordinator fills the placeholders after the build.
