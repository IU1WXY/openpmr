# release-12-prep: test.12 release checklist (20 Dec 2026)

Brief `release-12-prep`. Docs only: no build, no radio, no tag, no release, no upload. Written from `origin/master` at 3760ca18. Steps are `docs/release-checklist.md`'s (numbers in brackets) made from `RELEASE.md` §2 to §8 for a pre-release. Target (the owner, 20 Dec 2026): Monday or Tuesday, v1.0-beta1-test.12, with a manual.

## Done in this branch
- `docs/public/release-notes-test12.md`: the notes, in test.11's layout (why this build, where it runs, read this before you update, what it brings in, coming, tried, not tried, known issues, what to test, install, back to stock, report, thanks). Built from the 99 pull requests merged since the test.11 tag (6e0d073b). Parts that depend on release day carry `<!-- to confirm at release -->`: TX Lock default, the manual link, the "Coming" list, the SHA256SUMS lines, the candidate's own radio rows.
- `README.md`: test.12 as the latest, two radios (mine; a second PMR-171, board also marked V4.2, tested so far on the stock firmware), the 16 Dec power-per-step finding in the status, what doesn't work, the known bugs and the testing paragraph; "New in test.12" bullet; no names or serial numbers added.
- This report. Commits: notes, README, report (see the PR).

## Not done here (by design) and findings
- No version or CHANGELOG commit (step 1.2 is the coordinator's). `CHANGELOG.md` "Not released yet" has two bullets only, for 99 merged pull requests: `tools/release-version.sh` lists merge subjects, which include many "Merge remote-tracking branch" lines to delete by hand. The notes file is the better source for the entry.
- `pmr171_release.h` still says test.11, and so do `docs/public/facebook-post.md` and the README's older test.11 lines (kept on purpose as history).
- The test.11 body on GitHub is the full notes file with relative links, while `tools/publish-firmware.sh` creates a release with a one-line `--notes`. How test.11's body was set afterwards is not recorded here: use `gh release edit` (below).
- Not known: whether OpenPMR has run on the second radio at all; I wrote "tested so far on the stock firmware" from #40 and #172. The owner confirms that sentence. Also not checked: how test.11's `.deb`, AppImage and zip were built beyond `cargo tauri build` (`docs/reports/appshell.md`); the app code is unchanged since test.11 (`git diff --stat v1.0-beta1-test.11..origin/master -- app` is empty), the web app is not.
- The notes claim nothing as tried on the radio for the new protections, the tuner or the apps: the only radio evidence since test.11 on master is the 16 Dec power-per-step run and two trips seen that day.

## RELEASE.md steps for a pre-release
1. Planning (§1): done (this work). Decide the "Coming" list: merge #133, #135, #196/#197, #198, #200, #65 before the build, or delete that section. Whatever merges after the build is not in test.12.
2. Notes under STYLE.md (§2.2, §8): drafted; searched for TX outside the ham bands (none), legal commentary (none), names (only the existing thanks to Aram), serial numbers or calibration values (none).
3. Version commit (§2.1, checklist 1.2): left. `tools/release-version.sh 1.0-beta1-test.12 v1.0-beta1-test.11`, edit the CHANGELOG entry, and set `PMR171_TX_LOCK_DEFAULT` to 1 for a tester build (1.3 in the checklist; the owner's 4 Dec rule). Commit that alone.
4. Full test suite (§2.3, §5): left. One merge check on the version commit (queue `tools/merge-check.sh`; `build/merge-check.txt` ends `result pass`, 2.4's page load line present). Copy the counts to the notes.
5. Candidate (1.3 to 1.5): `tools/release-tag-check.sh v1.0-beta1-test.12` (clean, pushed, annotated tag); the tag itself needs the owner's word.
6. Build twice (§3, checklist 3): `R=~/Work/rc/test12; tools/build-twice.sh $R`, then `cp $R/FW-NEW.1.bin $R/FW-NEW.bin` if the hashes match and the size is under 1,703,936 bytes (`make-update.py` refuses past 1,179,648). Nothing committed during the build.
7. Source (§3.4): `tools/source-archive.sh v1.0-beta1-test.12 $R/source` (the one archive holds `uhsdr/` now), then `tools/release-files.sh $R`. The notes' old link to picocryptfan/pmr171-uhsdr is gone on purpose: check that repository's state before it is mentioned.
8. Must-pass rows on that file (§5, checklist 4): groups A and B of `docs/test-record.md` on `$R/FW-NEW.bin` by hash, each flash with the owner's OK, any key-up with the owner there. Not done for test.12. Without them the notes say "the exact image hasn't run": fill that line from the rows' results, or send it as it is.
9. App packages and zip (§3): `cargo tauri build` in `app/` (through `tools/capped.sh`, the build lock) for the `.deb` and AppImage into `$R/app/`; ``$R/out/manifest.json` (name, version, file, size, sha256, model, variant) is needed by `publish-firmware.sh`; no tool that writes it was found in `tools/` (`tester-zip.sh` writes one inside the zip), so how it was made for test.11 is not known: look in test.11's `$R` under `~/Work/rc/`. Then `tools/tester-zip.sh $R`.
10. Publish (§7, checklist 7.1): `tools/publish-firmware.sh $R testing --dry-run`, then without `--dry-run` (pre-release, not latest, uploads FW-NEW.bin, manifest, archives, SHA256SUMS, the app packages and the zip). Then `gh release edit v1.0-beta1-test.12 -R picocryptfan/openpmr --notes-file docs/public/release-notes-test12.md`, with the SHA256SUMS lines pasted in first.
11. Check as a stranger (§7.3): download each file, `sha256sum -c SHA256SUMS`, sizes match, the tag points at the version commit, the pre-release is not latest.
12. Around the release (§8, checklist 8): `docs/public/facebook-post.md` (short, ends with the SimpleX, GitHub and Facebook links); README's older lines read once more for "latest" or "test.11" wording (`grep -rn 'test\.11' README.md docs/*.md`); the user guide and `docs/tester-guide.md`; test record moved to this build; the hand-off file for the site and listings (say so even if nothing changes); backups (push every branch, bundle); STATUS "Pick up here" and a Usage line; tell the owner what's new and what to test. No minor-release clean (§8, x.y.0 only).

## What needs the owner's word
- The release itself, and the tag (CORE §5.4; checklist 1.4 and 7.1): go, and which testers.
- Each flash for the must-pass rows, and every key-up (the coordinator may key at the lowest power after telling the owner; with the owner watching, any step).
- That #65 (the manual) and the "Coming" pull requests may merge first, each with its own approval.
- The README's second-radio wording, and that TX Lock stays on by default in the tester build.
- Whether the build waits for the must-pass rows or goes out saying the image hasn't run.

## Public-text checks run on my files
`grep -n -i 'outside the ham\|out of band'` on the notes and README diff: none. Tx-lock and sideband wording match CLAUDE.md. "Outside meter" means a separate wattmeter, not a band.

## Next
Coordinator: merge decisions for the "Coming" list, then step 3 onward. Docs here must be re-read the day of the build for each `to confirm at release` comment (`grep -n 'to confirm at release' docs/public/release-notes-test12.md README.md`) and the comments removed or resolved before it is published.

## CHANGELOG "Not released yet" for test.12 (job changelog-12, 20 Dec 2026)
- Commit: see the branch's `CHANGELOG: not released yet` commit (CHANGELOG.md and the notes). 99 pull requests merged since the tag (220 merges in all; the other 121 are not pull requests, 94 of them "Merge remote-tracking"); they give 27 lines in 6 sections (Keys 1, Transmit 12, Tuner 4, Digital 2, App 4, Tools and build 4).
- Lines come from the diffs and reports. "Tried on the radio" appears only for: the 16 Dec power run, the false NO_SWR seen on 16 Dec (fixed, not tried since), the stock backup on a stock radio on Windows (19 Dec), and the J-Link path (15 Dec). Everything else says not tried.
- Left out, no user meets them: docs and STATUS merges (39 branches named docs-*, among them docs-status-*, docs-report-*, docs-maintainer-*, docs-agent-*, docs-contributing, docs-only-list, docs-aramder-*, plans and reviews: tx-plan, tuner-plan, stable-plan, thermal-review, tuner-gap, store-assess, store-review, cw-pitch, tuner-memory, tune-swr-low, space-study, hf-tx-plan); research reports with no code change (stock-meter, vu-trace, cw-drive-2, cw-band, power-watts, pa-safety, tuner-stock-read, tuner-sim-check, stock-376-pins, stock-protocol-bench, power-steps); merge-check, record and release tooling (merge-keep, record-docs-delta, mcq-speed, mcq-speed-3, mcq-logs, chore-3-changeover, wt-new).
- Changed in an existing line (the brief said keep them): the watt protection line's sentence "It acts on real watts only once Power meter scale is set; until then it can act above the limit you set" is gone. Since #30 and #67 the limit is the larger of 14.12 times the stock's watts and the shown watts (`firmware/meters/meters.c`, `trip_fwd_w`), so the scale can only make it act sooner. Its meaning against the outside meter at scale 100 is not known; not measured. The notes' same sentence (read before updating, known issues) is changed to match. The "Power meter scale" line in test.11 (scale before the watt limit and the SWR trip) is out of date: the new line says what it does now.
- Notes changes: watt limit and scale wording above; the 2 m and 70 cm pass conditions (`firmware/txprotect/txprotect.c`: lowest step, 5 s, SWR trip live, TX timer on); the tuner's 95 % cap; a Power meter scale bullet; a Tools bullet.
- For the coordinator: the intro sentence under the heading is mine; the heading and version are yours at release. Not checked: the second-radio sentence (the owner), the notes' "Coming" list.
- Next: coordinator reviews the lines and merges; nothing else owed here.
