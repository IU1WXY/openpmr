# ci-pr: GitHub Actions checks on every pull request (issue #9)

Brief: `ci-pr` (22 Dec 2026). Branch `ci-pr`, worktree `~/Work/pmr171-wt/ci-pr`, from master 9dbee000. Draft PR #303.

## What it adds
- `.github/workflows/pr-checks.yml` (a6db2fb84; panelsim fix in the commit after it), on `pull_request`,
  `permissions: contents: read`, four parallel jobs: host-tests, panelsim, firmware-image (Arch Linux container,
  every package from the Arch Linux Archive of 2026/09/10, image `archlinux:base-20260906.0.587075`) and
  public-tree (the runner itself).
- `tools/ci-step.sh`: runs one step, full log in `build/ci/`, one summary line plus failing lines on the job page.
- `tools/capped.sh`: when `systemctl --user` doesn't answer, `ulimit -v` and no core files; otherwise unchanged
  (checked here: the systemd path still runs; with the bus hidden, the fallback set v=1536000 c=0 for 1500M).
- CODEOWNERS (f54b81568): `/.github/workflows/` and `/tools/ci-step.sh` for @picocryptfan only, as the brief says.

## Defaults chosen
- Archive day 2026/09/10: this machine installed arm-none-eabi-gcc 16.2.0-1 on 10 Sep 2026; the archive
  holds gcc, binutils 2.47-1 and newlib 4.6.0.20260123-1 on that day (HTTP 200 each, checked 22 Dec 2026).
- The toolchain check fails the panelsim and firmware-image jobs on any difference from the pin.
- Browser checks and panelsim run under `timeout` only: a 4G `ulimit -v` stops Chromium at its start (it dumped
  core once on this machine, 22 Dec 2026) and stops qemu-arm-static ("Unable to find a guest_base", run 1).
  Chromium runs as root in the container through a `--no-sandbox` wrapper.
- Not in CI: the cargo tests, the other images (both, boot, negtest, rx), the ELF lane's host checks and the
  app-size comparison: the brief's list is host tests, firmware-pmr171 and the public-tree check.

## Results on GitHub, run 1 (51012882699, on 8d5aa0eae merged with master)
- firmware-image: green. `toolchain: ok (19 entries)`: a clean install from the archive matches every hash in
  tools/toolchain.txt. `firmware-pmr171 rc=0`, bool order 208 files 0 failing; warnings 36 (baseline 37).
- public-tree: green.
- panelsim: failed, 0 of 10 main scenes: qemu under the capped.sh address-space cap (fixed in the next commit).
- host-tests: step "firmware check and test" failed; its cause was not read (the job was still running).

## Next
Read run 2's results (`gh run list --branch ci-pr`), above all host-tests' "firmware check and test" log
(`gh api --allow-escape-sequences repos/picocryptfan/openpmr/actions/jobs/<id>/logs`, grep " rc=").
