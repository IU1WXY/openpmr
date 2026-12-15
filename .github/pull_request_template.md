## What this changes

<!-- One or two sentences. -->

Fixes #
<!-- or "Part of #", or "No issue: <what the work is>" -->

## Checks

<!-- Paste the summary from build/job-checks.txt, run once on the branch after bringing it up to date with master. If this changes anything under uhsdr/, add tools/merge-check.sh's result (a maintainer runs it in their main checkout; agents never do). For app or web changes, say what you ran and on which system. -->

```
```

## Tried on a radio

- [ ] Not tried on a radio
- [ ] Receive only
- [ ] TX: radio owner, band, mode, power step, and what the meters read:

## Safety

- [ ] This touches TX switching, TX policy or protections, PTT, the RF path, flash, EEPROM or NOR writes, firmware update, calibration, the bootloader, the hardware guard checks, or the rules files. It needs another maintainer's approval (see CONTRIBUTING.md).

<!-- If ticked: what changes for TX or for what gets written to the radio? -->

## Before merging

- [ ] Up to date with `master` by merging it in (never a rebase), and the checks above were run once on that result
- [ ] Merging as a merge commit (never squash or rebase)
