# How a connector ends while the radio sends (connector-ends, 29 Dec 2026)
Branch `link-ends`, from `remote-link` at a600e0048. No radio, no key-up: everything ran on Hamlib's made-up radio and the simulated one.

## What changed
1. **The rules** (`tools/radio-connector/design.md`, Sending 5; d3db3e90b): a guard has a group of its own and ignores SIGTERM, SIGINT and SIGHUP while it waits. Nothing is left sending after the time the radio itself guarantees, or after 1 s where it guarantees none.
2. **`check.py --send`** (d3db3e90b) tries two more endings: `logout`, SIGTERM to the connector and all it started, and `oom`, SIGKILL to all of them. A radio that sends on after `oom` is reported as "not checked", with the advice to set its transmit timer, and not as a mistake: no connector could pass there with a radio that has no rule of its own. On such a radio that ending holds the key-up until `check.py` has started the connector again and sent Stop, a few seconds. `check.py` says how long the last program took to end; it doesn't hold a connector to the 1 s.
3. **The Hamlib connector's guard** (d3db3e90b) did not survive a logout. It does now, also in its first moment: the three signals are blocked before it starts.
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
| The Hamlib connector | nothing of ours is left: the TX timer. In a logout its guard ends the sending |
| `tools/swd/usbshare.py` | it passes no PTT on, so nothing is keyed through it. A program's port closing closes the radio's |

The brief's "sound sharer" was not found by that name in the repository, so what ends its sending is not known here.

## Tests
- `check.py --send` on the Hamlib connector with a made-up radio that stays keyed: 42 right, 0 wrong, 1 not checked (`oom`, as above). Two broken copies are found: the guard isn't told, and a logout ends the guard too (that is the state before d3db3e90b).
- The guard gets all three signals at once after its start: 20 of 20 live on; without the block, 0 of 20.
- The simulated radio's rules (`run.py --only rules`): 11 right, 0 failed. Repeats stop: off after 1.00 s, though pings go on. Killed: off after 0.01 s, or 1.00 s with hang-up off. Silence: the session is over after 5.01 s.
- `cargo test -p openpmr-link -p openpmr-connector` on 479ada89b: 206 passed, 0 failed, 4 ignored.
- **Not run yet**: `run.py --only ends` (the four endings of our connector and of the home app, item by item), the whole `run.py --check`, and `tools/radio-connector/tests/all.sh`, whose `results.txt` is from before this change. They wait for a merge check to end.

## Not covered
- The home app is tested without its window (`road::tests::home_end`): the web view's own processes are not in it. It has no handling of SIGTERM of its own.
- A real USB port: that DTR falls on it when a program is killed was read in the kernel's source (`docs/reports/cat-unkey.md`), not tried here.

## Next
Run the three commands above and write their counts here; then a review.
