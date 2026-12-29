# How a connector ends while the radio sends (connector-ends, 29 Dec 2026)
Branch `link-ends`, from `remote-link` at a600e0048. No radio, no key-up: everything ran on Hamlib's made-up radio and the simulated one.

## What changed
1. **The rules** (`tools/radio-connector/design.md`, Sending 5; d3db3e90b): a guard has a group of its own and ignores SIGTERM, SIGINT and SIGHUP while it waits. Nothing is left sending after the time the radio itself guarantees, or after 1 s where it guarantees none.
2. **`check.py --send`** (d3db3e90b, 4a3fcdcc4) tries two more endings, `logout` and `oom`. It starts the connector in a systemd unit of its own, as Dashboard does (`dashboard/apart.py` in picocryptfan/dashboard). `logout` stops that unit and the units of all it started; `oom` is SIGKILL to the connector's unit alone, since that is how the system ends things when memory runs out. A radio that sends on after either is a mistake. Where systemd gives out no units, `logout` is SIGTERM and `oom` SIGKILL to every program, and a radio that sends on after `oom` is "not checked", with the advice to set its transmit timer. `check.py` says how long the last program took to end; it doesn't hold a connector to the 1 s.
3. **The Hamlib connector's guard** did not survive a logout. It does now, also in its first moment: the three signals are blocked before it starts (d3db3e90b). It has a unit of its own too, so it lives on when memory runs out (4a3fcdcc4). It says when it is there, and the connector waits for that, 3 s at most. Without `systemd-run`, or when that fails or is too slow, the guard starts as before. No other guard of ours was found in `app/`, `tools/swd` or `tools/usbctl`; `tools/swd/usbshare.py` passes no PTT on.
4. **Our connector** (479ada89b) takes SIGTERM, SIGINT and SIGHUP like the end of its input: PTT off, BYE, the port let go, then it ends with 143 (128 and the signal), so Dashboard may start it again. If its loop hangs it ends after 4 s all the same. Linux only.
5. **The simulated radio** (479ada89b) lets go of a session when the last program closes the port with hang-up on, as Linux lowers DTR, and keeps a hand's key-up through that. Its 1 s and 5 s are held against `OPROTO_PTT_TIMEOUT_MS` and `RTSRULE_IDLE_MS` in the firmware by a test.
6. `port` in our `connector.json` carries `"suggest": "serial-ports"` (479ada89b).

## What ends a sending when every program is killed at once
The radio's rules, read in the firmware: a link's key-up ends 1 s after its last PTT frame, and at once when DTR falls. A CAT key-up has no such 1 s. It ends when DTR falls (not in CW, where DTR is the key), at the TX timer (60 s unless set otherwise, and it can be off), or 120 s after the last CAT byte if one came 10 s or more into the key-up. Linux lowers DTR when the last program lets go of the port, unless hang-up (HUPCL) is off. Hamlib turns it off, and it stays off for the next program.

| Program | What ends it |
|---|---|
| Our connector, and the home app keyed by its page | DTR falling, at once; after a Hamlib program used the port, the radio's 1 s |
| The home app's Hamlib server (`rigctld.rs`) | the same: it keys by the link's PTT |
| `tools/swd/link.py`, `steptable.py`, and `usbctl.py`'s link rows | the same |
| `usbctl.py`'s stock CAT rows | DTR falling; if a Hamlib program had the port before, the TX timer, which its keyed rows set to 40 to 60 s first |
| `usbctl.py`'s Hamlib rows, and `rigctl` by itself | the TX timer: a `rigctl` that is killed doesn't turn hang-up back on |
| The Hamlib connector | its guard, in a unit of its own. Without systemd nothing of ours is left: the TX timer. In a logout its guard ends the sending either way |
| `tools/swd/usbshare.py` | it passes no PTT on, so nothing is keyed through it. A program's port closing closes the radio's |

The brief's "sound sharer" was not found by that name in the repository, so what ends its sending is not known here.

## Tests
- `check.py --send` on the Hamlib connector with a made-up radio that stays keyed: 43 right, 0 wrong, 0 not checked with units; 42, 0 and 1 (`oom`) without.
- `tests/units.py` (new), with the real `systemd-run` and no radio: 100 of 100 guards had a unit of their own, there after 61 ms (73 at worst); 100 of 100 outlived the three signals; 0 units left behind. With `systemd-run` missing, failing or never answering there is a guard all the same.
- Eight of those tests at once, on a busy computer, went wrong once: after about 40 guards each, `systemd-run` took over 3 s in all eight, and the guard started without it was not over within 5 s. Why is not known. It did not come back in 120 more (8 at once), and 60 of 60 guards without a unit lived and ended with 0.
- Broken copies (`tests/broken.py`): the guard in the connector's unit; no guard without `systemd-run`, or when it fails; waiting for ever for it; a setting with a `$`, which `systemd-run` would fill in; a guard that never ends; a `check.py` that kills the guard's unit too.
- The guard gets all three signals at once after its start: 20 of 20 live on; without the block, 0 of 20.
- The simulated radio's rules (`run.py --only rules`): 11 right, 0 failed. Repeats stop: off after 1.00 s, though pings go on. Killed: off after 0.01 s, or 1.00 s with hang-up off. Silence: the session is over after 5.01 s.
- `cargo test -p openpmr-link -p openpmr-connector` on 479ada89b: 206 passed, 0 failed, 4 ignored.
- `run.py --only ends` on c55fba2a5 (load average about 25): **35 right, 3 failed**.
  - Our connector: killed, logout, out of memory, and killed on a port Hamlib had used: right (off after 0.02 s, 0.00 s, 0.02 s and 1.01 s). In the first ending, "its input ends", the radio was never keyed, which makes two of the failures. In the whole run the same happened at "killed", and "its input ends" was right (0.02 s). So one press in five didn't start a sending, not always the same one. Why is not known: the test didn't show the connector's answer. It does now (a change of its words, not of what it checks).
  - The home app: the window closes, killed, logout, out of memory: right. "The page is gone, the app isn't" failed: the radio's own 1 s ended the sending after 0.96 s, before the app did. The test wants the app to be first. The radio was quiet in time either way; whether the test should take both is for the review.
- The whole `run.py --check` on c55fba2a5 (load average up to 34): **170 right, 5 failed**: the two above, and three about how late the sound comes over the line. This change doesn't touch the sound. Whether the load made them fail is not known; a run on a quiet computer would settle it. All four `check.py` runs in it were right: 39, 31, 52 and 31, 0 wrong, 0 not checked.
- **Not finished**: `tools/radio-connector/tests/all.sh` with all broken copies, and `results.txt` from it (see Next). The rows for the guard, its unit and `check.py` ran on their own, 14 of them on the code of 4a3fcdcc4 and 6 again on c55fba2a5: every broken copy is found, and the unchanged ones pass. The 6 were run again because the test's stand-in for `systemd-run` had given no unit within its 100 tries on a busy computer; it now has 400.

## Not covered
- The home app is tested without its window (`road::tests::home_end`): the web view's own processes are not in it. It has no handling of SIGTERM of its own.
- A real USB port: that DTR falls on it when a program is killed was read in the kernel's source (`docs/reports/cat-unkey.md`), not tried here.

- A guard whose `rigctl` was killed too (a logout, or memory running out) starts another. On the made-up radio the last program was gone after 0.5 s. On a real radio that Hamlib opens slowly it takes longer; how long is not known.
- `nodev.sh` refuses `--slice=app.slice`, so inside it the guard starts without a unit. The runs here used a stand-in on the PATH that asks `nodev.sh` for a unit in words it allows. Without that, the new rows for units are left out and say so.

## Next
1. `~/.cache/tmp/link-ends/two/job5.sh` runs by itself when no merge check does: `ends` twice (`ends-1.log`, `ends-2.log`), then `app/target` is deleted, then `all.sh` (`tools.log`). `job5.log` says when each ended; the counts are in the logs.
2. Read in `ends-*.log` why the press was refused, if it was, and mend the test or the connector.
3. When `tools.log` ends with "0 failed", it becomes `tools/radio-connector/tests/results.txt`; keep that file's last part, the first-press test.
4. A review.
