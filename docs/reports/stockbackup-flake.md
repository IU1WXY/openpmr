# Stock backup test that failed under load (21 Dec 2026)

Branch `fix-stockbackup-flake`, from master a299ea5f. Brief: `stockbackup-flake`.

## Cause
- The link's reply wait is a real-clock timer: `web/stockbackup.js:109`, `setTimeout(..., this.timeout)`; when it runs
  out, `read()` asks again (`web/stockbackup.js:117-119`, up to `tries`).
- The test gave that wait 20 ms (`linked()`, now `web/test/stockbackup.test.js:80`), and the stand-in radio answers on
  `setImmediate`. When the host stalls 20 ms or more between the request and the next turn of the event loop, the
  timers phase runs before the check phase, so the wait runs out first and the channel is asked again. The merge
  check (check-206) saw channel 38 asked twice, in a test that took 1155 ms.
- Shown on a299ea5f's code: a script whose stand-in stalls 25 ms once, at channel 38, gets "channel 38 asked 2 times".
- Product code unchanged: the wait is 500 ms with 3 tries by default, a read changes nothing on the radio, so asking
  again after a slow answer is the intended behaviour. Only the test's 20 ms real-clock wait was wrong.

## Fix (commit 12515f68, test only)
- Each stand-in radio turns on node:test's mock timers (`setTimeout` only) for its test, so the wait moves only on a
  fake clock. The stand-in moves that clock past the wait when it doesn't answer (`silent`), when its answer is not
  taken (a bad checksum), or before a late answer (new mode `late`). On a loaded host the wait can't run out early.
- What the tests check is unchanged: each of the 1000 channels read once when the radio answers; the silent radio
  still asked twice; one bad checksum still read again; two still reported.
- New test: an answer that comes after the wait. Channel 38 is asked again, once, the late answer is dropped, and the
  backup goes on (40 channels, 0x41 sent for 0-38, 38, 39).
- The Web Serial and page tests build the same stand-in, so their waits (20 ms and the page's 500 ms) are on the
  fake clock too.

## The same pattern elsewhere (not changed)
- `web/serial-update.js:264`, `nextAck()`: a real-clock wait; the test sets `ackMs: 100`
  (`web/test/serial-update.test.js:168, 352`), and on a timeout the chunks in flight are sent again. The test's
  assertions found by search check the flash contents and the saved images, not a count of chunks, so a resend under
  load may still pass; not run under a stall, so not known.
- `web/link.js:104`, the session's reply wait: 1000 ms by default, 2000 ms in `serial-update.test.js`; a timeout
  rejects, it doesn't ask again. A stall that long would fail the test, not double-count it.
- `web/test/demo-caps.test.js:17`, `demo-gps.test.js:15`: 20 ms sleeps waiting on the demo radio; not analysed.

## Loop runs (20 runs each, `node --test web/test/stockbackup.test.js`, commit 12515f68)
- Not run: a merge check was running at 07:50 and 07:55 UTC, and heavy runs wait on it. One
  single run on 12515f68: 16 tests, 16 passed, 0 failed.
- Runner kept for the next job: `loops.sh` in this job's scratch folder (not committed): waits for no merge check,
  then 20 runs idle and 20 beside one `yes` per CPU, stopped after.

## Next
- Run the two 20-run loops once no merge check is running, and put the counts here and in the pull request.
