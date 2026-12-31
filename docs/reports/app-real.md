# The app's settings, channels and update, on its own page

30 Dec 2026, branch `app-real`. `tools/app-real/run.js` works the app's page in a headless browser, with its own buttons and file boxes, and a radio behind it over USB by the page's own app link. **Seen on the pretend radio and, 30 Dec 19:09 to 20:11 UTC, on a real PMR-171 over USB (development image 10f34101d, TX lock on).**

| What a user does | On the pretend radio | On the real radio |
|---|---|---|
| Save all settings to a file, change ten, restore | works, every value back | right in all three full runs: 264 settings the same after |
| Restore the same file again | sets nothing (mended: it set the clock back) | right |
| Save all 1000 channels, write ten, read them back | works | right, after the script's own link was mended (below) |
| Edit, move, copy, delete, sort, filter | works | right |
| Export and import our CSV and CHIRP's | works (mended: every channel counted as changed) | right |
| Restore the channels | all 1000 as at first | right |
| Add a ready channel list and take it out | works | right |
| Cable out in the middle of a write | the page says how many arrived, and doing it again finishes it (mended) | right (the link was cut by the script; the cable itself was not pulled) |
| Update: backup, write, check, restart | works, settings and channels as before, backup in the list | backup 12 to 21 s, update 28 s. First three of five: twice the picked file was dropped and nothing was written (mended, below). Since then three of three, with settings and channels as before and the backup in the list |

## Mended, each with a test in `web/test/app-real.test.js` that fails without it
- Settings, Restore set the radio's clock to the hour, minute and second in the file (9eee27323).
- A lost link was told as "the radio refused 7". Now: how many were written, how many may not be, and what to press. Back on, the Channels page says how many changes are still to write; before, that line was written over (9eee27323).
- A CSV exported and imported unchanged counted as a change to all 80 channels, as the file has no word for the radio's own bytes. CHIRP's too, for its tuning step, which this radio doesn't keep (9eee27323, 928cd142a, 5ec676a51).
- The channel table filled about 60 choices in each of 1000 rows at every redraw. They are now filled when pressed. Edit, move, copy, delete and sort took 121 s before and 30 s after; other jobs ran beside both, so the ratio is rough. A redraw still took 2.8 to 3.4 s (928cd142a).

## Found on the real radio, and mended
- The page's own line ("Set 10.", "Saved") was wiped within a second: the radio sends its clock every second, and the Settings page took each as a change to tell of (087db9723).
- Update: with the next button pressed while a picked file was still being read, the file was dropped, and the page said "No firmware came with this copy of the app". The buttons now wait until the file is read (692be7d2a; tests in `app-real.test.js` and `reconnect-dfu-guards.test.js`).
- The script's own link sent nothing while the page worked, so the radio closed the session after 5 s and refused the channel writes. The app's hub pings every 2 s; the script now does too, and the pretend radio closes a silent session as the real one does (f1bbcc77c).

## The pretend radio
`firmware/memmap` and `channel_manager` compiled for the computer keep its channels (`build/chan_store`), so the answers are the firmware's own. Settings are `web/demo.js`'s, the update `web/test/fake-updater.js` (moved out of `serial-update.test.js`, unchanged). USB speed, the flash and the radio's own screen are not in it.

## What the script does to the real radio
- TX lock must read on before the first write, and is read again at the end; it is never written.
- A guard between page and radio lets through reads, ten named settings, Channel levels (with it on, also the volume, gain and squelch rows, back to their own values), 14 free places plus those of the ready list, and an update without the stock flag. Everything else is dropped and counted. The page's JS8_TABLE question is dropped each time, with no effect seen.
- It stops for good, exit 3, when the link goes by itself, the radio transmits, or its frequency or mode changes. It then puts nothing back and prints the `--put-back` command (tried on the pretend radio).
- The update is written only when the backup just read starts with the given image, byte for byte.
- All settings and all 1000 channels are compared at the end. The log has counts and hashes; backups and the page's words stay in `~/.local/state/openpmr/app-real/`, readable by the owner only.

## Words that are unclear for a user, left as they are
- "Set 10." after a restore: of what? Better "Set 10 settings." (`settings.test.js` checks the old words.)
- "This radio's firmware has no channel messages (protocol 1.1, capability bit 9)": better "The firmware on this radio is too old for this page: update it."
- "Set on the radio" for a restore, but "Write to the radio" for channels; "Clear" where a user looks for "Delete".
- CHIRP's export lists one line per channel ("the radio's own bytes") for something the user can't act on: 80 lines for 80 channels.
- "Tick the other TX settings too", with no word on why they aren't ticked.

## Not covered, or different from the brief
- A channel holds no category: only the ready lists have them. Left out.
- "Insert empty" moves every later channel by one, so it would rewrite the user's own: not pressed.
- The browser is Chromium, not the app's window. WebKitGTK, the window's engine on Linux, saved a page's file to Downloads in a small test of its own; the app itself was not tried. That test crashed once first (no OpenGL off the screen), which may have put a crash notice on the screen.
- In the first run the page did not come back within 40 s of the cut in the channel write. It has in every run since the mends. The cause of that first one is not known.

## Tests
- Pretend radio, every row: exit 0, all 30 steps right, on b9ec69015. A knob turned during a write: exit 3, nothing more sent (b9ec69015). TX lock off: exit 3 before any write (5ec676a51). `--put-back`: exit 0 (6be043081).
- `web/test`: 1117 of 1117 (692be7d2a); `tools/page-load.js` passes (6be043081).
- `port.py` carried every real run above.

## Next
1. The same steps in the app's own window (WebKitGTK), on more systems and with the cable pulled by hand: `app-everywhere`.
2. The unclear words above.
