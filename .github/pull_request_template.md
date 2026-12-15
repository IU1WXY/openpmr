## What this changes

<!-- One or two sentences. -->

Fixes #
<!-- or "Part of #", or "No issue: <what the work is>" -->

## Checks

<!-- Paste the summary from build/job-checks.txt. Add tools/merge-check.sh's result if this changes anything under uhsdr/. For app or web changes, say what you ran and on which system. -->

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

- [ ] Up to date with `master`, and the checks above were run on that result
- [ ] Merging as a merge commit (never squash or rebase)
