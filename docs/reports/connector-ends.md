# How a connector ends while the radio sends (connector-ends, 29 Dec 2026)
Branch `link-ends`, from `remote-link` at a600e0048; `origin/master` 2fa63aa48 merged in (5e7dbbdbe). No radio, no key-up: everything ran on Hamlib's made-up radio and the simulated one.

## What changed
1. **The rules** (`tools/radio-connector/design.md`, Sending 5; d3db3e90b): a guard has a group of its own and ignores SIGTERM, SIGINT and SIGHUP while it waits. Nothing is left sending after the time the radio itself guarantees, or after 1 s where it guarantees none.
2. **`check.py --send`** (d3db3e90b, 4a3fcdcc4) tries two more endings, `logout` and `oom`. It starts the connector in a systemd unit of its own, as Dashboard does (`dashboard/apart.py` in picocryptfan/dashboard). `logout` stops that unit and the units of all it started; `oom` is SIGKILL to the connector's unit alone, since that is how the system ends things when memory runs out. A radio that sends on after either is a mistake. Where systemd gives out no units, `logout` is SIGTERM and `oom` SIGKILL to every program, and a radio that sends on after `oom` is "not checked", with the advice to set its transmit timer.
3. **The Hamlib connector's guard** did not survive a logout. It does now, also in its first moment: the three signals are blocked before it starts (d3db3e90b). It has a unit of its own too, so it lives on when memory runs out (4a3fcdcc4). It says when it is there, and the connector waits for that, 3 s at most. Without `systemd-run`, or when that fails or is too slow, the guard starts as before.
   Since systemd 254 `systemd-run` can fill in `${NAME}` and turn `$$` into `$` in the program's words. The guard and `check.py` now tell it not to; one that doesn't know that option is asked again without it (1bb402fd0).
   **A rigctl left behind** (633762521): when the radio's port has gone, Hamlib 4.7.2's `rigctl` goes round and round at a full core, and heeds neither the end of its input nor SIGTERM. After a logout (SIGTERM to each program) 1, 2, 3.5 and 6 s after the port went, it stayed in 4 of 4 tries. So a user could get this too. The connector ends such a `rigctl` itself while it runs. Now each `rigctl` also has a keeper, a small program that ends it 12 s after the connector has gone (the guard may need it for 10). With Hamlib 5.0.0~git none stayed, in 10 tries. Linux only. A `rigctld` that a user started is theirs and is left alone.
4. **Our connector** (479ada89b) takes SIGTERM, SIGINT and SIGHUP like the end of its input: PTT off, BYE, the port let go, then it ends with 143 (128 and the signal), so Dashboard may start it again. If its loop hangs it ends after 4 s all the same. Linux only.
   **The press that keyed nothing** (91c9fed5b): the connector asked the radio for its state first and for control last. The radio answers in turn, so for a moment the connector had named the radio and still refused a press: "The radio has not given this program control." A press at once, as in the test, fell in there about one time in five. It asks for control first now. While that isn't answered, the refusal says so. A press that comes too early is still refused, never kept and keyed late.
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
- `tests/units.py` (new), with the real `systemd-run` and no radio: 100 of 100 guards had a unit of their own, there after 61 ms (73 at worst); 100 of 100 outlived the three signals; 0 units left behind. With `systemd-run` missing, failing, never answering or older than 254 there is a guard all the same; `a$HOME ${HOME} $$ $HOME` in a setting comes as it is.
- `tests/gone.py` (new): a `rigctl` that hangs, the connector killed, logged out, out of memory or told to end, sending or only listening, and a test of ours killed in the middle: nothing left, after 12.3 s at the latest. 3 of 3 runs with the real `systemd-run`. The real 4.7.2 with its port gone: 0 left in 4 endings.
- Eight of those tests at once, on a busy computer, went wrong once: after about 40 guards each, `systemd-run` took over 3 s in all eight, and the guard started without it was not over within 5 s. Why is not known. It did not come back in 120 more (8 at once), and 60 of 60 guards without a unit lived and ended with 0.
- Broken copies (`tests/broken.py`), new ones: the guard in the connector's unit; no guard, or no unit, where `systemd-run` is missing, fails or is old; waiting for ever for it; a `$` not kept; a guard that never ends; no keeper, or one that ends `rigctl` at once; a `check.py` that kills the guard's unit too.
- The guard gets all three signals at once after its start: 20 of 20 live on; without the block, 0 of 20.
- The simulated radio's rules (`run.py --only rules`): 11 right, 0 failed. Repeats stop: off after 1.00 s, though pings go on. Killed: off after 0.01 s, or 1.00 s with hang-up off. Silence: the session is over after 5.01 s.
- On 91c9fed5b: `cargo test -p openpmr-link -p openpmr-connector` 208 passed, 0 failed, 4 ignored. `run.py --only ends` five times: 38 right, 0 failed each, so 25 of 25 presses started a sending.
- `run.py --only first_press` (new, on a simulated radio that takes 60 ms over each frame): 3 right; on the connector before the mend 0 right, 3 failed, twice.
- "The page is gone, the app isn't" failed now and then: the app and the radio both end a key-up 1 s after its last repeat, and the test wanted the app to be first. In that row the simulated radio now waits 3 s, so the app must do it: off after 0.98 s, 5 of 5. The radio's own second is in `rules`.
- **Late sound at a load of 30**: the computer, not a fault found in the program. The same connector and home app, at a load of about 30: run with `nice`, 26 right, 10 failed; without it, 34 right, 2 failed (404 and 915 ms late); the second at a load of 26, falling to 15. The runs before were all under `nice`. The bounds of the test are as they were, and it now says how late its own line was (up to 636 ms). A run on a quiet computer is in `sound.log` (see Next); until that is read, this is not proven.
- `listen.py` on the simulated radio failed every time with Hamlib 4.7.2, on master's copy too: a `rigctl` was still ending after its 1 s. The results before were made with Hamlib 5.0.0~git; with that it is right. It names what is left now. Six runs of it, stopped by a time limit, left the `rigctl` that ran on for 33 minutes on 29 Dec. The programs that the tests start end with them now, also when a test is killed.

## Not covered
- The home app is tested without its window (`road::tests::home_end`): the web view's own processes are not in it. It has no handling of SIGTERM of its own.
- A real USB port: that DTR falls on it when a program is killed was read in the kernel's source (`docs/reports/cat-unkey.md`), not tried here.

- A guard whose `rigctl` was killed too (a logout, or memory running out) starts another. On the made-up radio the last program was gone after 0.5 s. On a real radio that Hamlib opens slowly it takes longer; how long is not known.
- `nodev.sh`'s stand-in for `systemd-run` takes `--slice=app.slice` now, but it stays as the parent of the program, and refuses `--expand-environment=no`. The tests look at the program they started, so inside `nodev.sh` they still need the stand-in on the PATH (`~/.cache/tmp/link-ends/three/bin`): without it 3 rows of `units.py` go wrong. It asks nodev's own for a scope in words that are allowed. On a busy computer it gave none in 2 of 5 runs; it waits longer now.

## Next
1. `~/.cache/tmp/link-ends/three/job6.sh` runs by itself, each step when no merge check does: `rules`, `sound`, `all` (`run.py --check`), then `tools` (`all.sh` with Hamlib 5.0.0~git); then it deletes `app/target`. `job6.log` has a line for each, and "over" at the end.
2. Then `bash ~/.cache/tmp/link-ends/three/finish.sh`: it makes `results.txt` from `tools.log`, only if that ends with "0 failed", and pushes it. Until then `results.txt` is of the code before this branch.
3. A review.
