# ci-pr: GitHub Actions checks on every pull request (issue #9)

Brief: `ci-pr` (22 Dec 2026). Branch `ci-pr`, worktree `~/Work/pmr171-wt/ci-pr`, from master 9dbee000.

## What it adds
- `.github/workflows/pr-checks.yml`, on `pull_request`, `permissions: contents: read`, four parallel jobs:
  host-tests, panelsim, firmware-image (Arch Linux container, every package from the Arch Linux Archive of
  2026/09/10, image `archlinux:base-20260906.0.587075`) and public-tree (the runner itself).
- `tools/ci-step.sh`: runs one step, full log in `build/ci/`, one summary line plus failing lines on the job page.
- `tools/capped.sh`: when `systemctl --user` doesn't answer, `ulimit -v` and no core files; otherwise unchanged.
- CODEOWNERS: `/.github/workflows/` and `/tools/ci-step.sh` for @picocryptfan only, as the brief says.

## Defaults chosen
- Archive day 2026/09/10: this machine installed arm-none-eabi-gcc 16.2.0-1 on 10 Sep 2026; the archive
  holds gcc, binutils 2.47-1 and newlib 4.6.0.20260123-1 on that day (HTTP 200 each, checked 22 Dec 2026).
- The toolchain check fails the panelsim and firmware-image jobs on any difference from the pin.
- Browser checks run under `timeout` only, through a `--no-sandbox` wrapper: Chromium as root in a container
  needs it, and a 4G `ulimit -v` stopped Chromium at its start here (it dumped core once, 22 Dec 2026).
- Not in CI: the cargo tests, the other images (both, boot, negtest, rx), the ELF lane's host checks,
  the app-size comparison: the brief's list is host tests, firmware-pmr171 and the public-tree check.

## Results on GitHub
Not yet run.

## Next
Push, open the draft PR, read the first run's results.
