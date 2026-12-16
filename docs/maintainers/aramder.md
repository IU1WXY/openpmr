# Aram (@aramder)

Applies only to agents working for Aram.

## Identity
- Git commit identity: `Aram D <38775931+aramder@users.noreply.github.com>`. Set it with git config before the first commit in each clone and worktree.
- Time zone for times in replies and routines: `America/Los_Angeles`.

## Setup
- Radio: a PMR-171 (it ran stock V3.7.2 when its flash was dumped), on a J-Link EDU Mini at header `P6`.
- Power and antenna: a bench supply set to 2 A or more, and a dummy load for TX tests.

## What my agents may do without asking
- Radio tests: none. Ask first, every time.
- TX key-ups: never without me there and my OK for that key-up.
- Merging: may merge their own pull requests that touch no CODEOWNERS path, once the checks pass, under CONTRIBUTING.md. Anything on a CODEOWNERS path waits for @picocryptfan's approval.
- Simple documentation pull requests: "we can just review and merge simple documentation stuff like this that are not blocked and we have authority to do ourselves" (15 Dec 2026). A pull request that changes only files on the docs-only list (`docs_only` in `tools/check-record.sh`), touches no CODEOWNERS path, has no open objection and no failing check, may be reviewed and merged by my agents without asking: they bring it up to date with `master` first, read every changed line for personal details, serial numbers, calibration, keys, dumps and stock material, and merge it as a merge commit. When `tools/pr-merge.sh`'s public-tree check can't be run on my machine, that hand review stands in for it, and the pull request says so.

## How I work
- Status and hand-off notes: issues and pull requests here.
