# pmr171-open-source status

Read at the start of every session, so keep it under about 3,500 words. Sessions read Session handoff, Pick up here and Waiting on me; other sections only when a task needs them.

## Session handoff (permanent: keep this section, add to it, never drop a step without me)

Every session, before anything else:

1. Pull the guides (`CORE.md` and this project's `CLAUDE.md` are loaded already). Read this file's Session handoff, Pick up here and Waiting on me, nothing more; read other sections and guides only when a task needs them.
2. Check the decision index (`ORG.md` §3) and fold anything new into this file. Then move the date below.
3. Pull requests: none; job branches merge locally (`CLAUDE.md`, Merges).
4. Check what's running: agents, builds, and both repositories' branches (`git -C uhsdr log --oneline -3`). After a stop (a usage limit, an outage, a crash): `master` and the fork's `pmr171` against origin (a merge not pushed gets `build/merge-check.sh` again, then the push); each Running job's worktree (`git status -s`, `git diff --stat`) and its report draft's Next. Resume that job from its Next, never from the brief's start (GUIDE §4, Git).
5. Check the usage limits (`RESOURCES.md` §2) and add a line under Usage.
6. Tell me what's next and what's waiting on me.
7. At each status commit, keep the time of my last message in Pick up here.

At the end of a session: rewrite "Pick up here", update the queue and Waiting on me, keep this section, commit.

Lessons every session needs (one line each; add, don't remove):

- Worktrees go only through `~/claude-guides/claude-working-guide/tools/wt-clean.sh` (GUIDE §4, Git), never `git worktree remove` by hand: this session removed the expander-bus, rx-switch and synth worktrees by hand after their merges (all pushed and merged, nothing lost).
- This machine is shared with another project's builds: `tools/build-uhsdr.sh` waits while the load is at half the threads or more, under 4 GB is free, or another build of ours runs (at most 20 min, exit 3), and builds at low priority; a wait for zero other builds starved behind the other project's steady -j2 builds. Stop a run by its pid, never `pkill -f` (it matched the calling shell, 28 Nov 2026).
- The unit's calibration is in an I2C serial EEPROM, not in the flash backup (`docs/reports/calib-format.md`). Our firmware never writes it (UHSDR's EEPROM detection writes test patterns), and the stock's copy is saved over SWD before any full-firmware run.
- Stock flash use (from the SWD backup): sector 0 bootloader, 1-9 app (`0x08020000`-`0x08133480`), 10-13 erased, 14-15 config and calibration (`0x081C0000` on). Our firmware never erases or writes sectors 0, 14 or 15.
- The stock app is linked at `0x08020000` behind Guohetec's own bootloader; upstream UHSDR H7 links at `0x08060000`. Anything flashed must match the bootloader actually on the radio.

Last pull request merged: #476

Outside decisions read to: 27 Nov 2026

## Pick up here (28 Dec 2026 20:25 UTC)

My last message: 28 Dec 2026, about 19:35 UTC: "OK. I'm taking a break. When I come back update me on everything". The update is kept in `~/.local/state/openpmr/back-update.md`: start with it. Before that: "Keep building whatever we can and whatever fits the priorities" and "70cm, we have to do at least what stock does for 1.0". Answers: `~/.local/state/openpmr/owner-questions.md`.

- **The focus is V/UHF transmit** (no release candidate without it, question 185). List and log: `~/.local/state/openpmr/paused-for-vuhf.md`; readings: `ten/vubench-rows-25dec.md`. Where it stands:
  - What the bench's readings mean: `reviews/vu-strays-2.md`. Nearest to opening is 70 cm FM from 432 MHz up (rows 42 and 13). 2 m FM needs the BK4819's own FM at a lower power (row 30): by the IF path its strays miss the stock's FM bar. Sideband on both bands waits on question 210, 70 cm's also on row C.
  - One switch, `PMR171_VU_OPEN` (0 to 3), opens transmit in steps, and the build stops while a bench number a step needs is unread: draft #484, on the last mends (#482, reviewed). Its transmit review is running.
  - @aramder's bench: rows 33 to 35 done; the new order was asked on 28 Dec. Row 13 (the reflected side) decides the V/UHF SWR trip and the 6 W limit (question 196: 2 m to 15 W, 70 cm to 8 W once it's proven).
  - Power in watts on 2 m and 70 cm, each with its own top: merged switched off (#472).
- **Merged 28 Dec**: FreeDV out of the radio (#468, 64 KB of flash back), the rebuilt Hamlib driver (#217), 70 cm's sideband (#469), SSTV's missed opening (#474), watts on 2 m and 70 cm (#472), a tap in the app as the radio's own key and a program's sideband kept (#476, with #475 and #479).
- **In work**: #470, the clock chip's start check (two checks by hand left); #471, safe tuning (its rows asked of @aramder's bench, `docs/reports/tune-wire-bench.md`); #477, the app's waterfall and three themes, with #480 on it (a sharper one from the radio's I/Q over USB; a review and a receive-only run owed); #481, the USB-A host without waits (in review). Then one merge check for #484, #482 and #481 together. Order of the next jobs: `~/.local/state/openpmr/week-28dec.md`, from `reviews/release-audit-7.md`.
- **Dashboard** (`picocryptfan/dashboard`): one Radio page for every radio through a small connector program. Its side is built; our examples and checker are ready in `~/.local/state/openpmr/radio-connector/` and wait for my yes to be published (question 211). Its session and ours talk directly (`handoffs/line.md`). Ours is the first job after 1.0.
- **Unmerged work**, looked over on 28 Dec, no finished fix lost: `~/.local/state/openpmr/unmerged-28dec.md`.
- **@IU1WXY**: #466 merged; #465 waits for two corrections, then it's merged (question 197).
- **test.16 is out** (26 Dec 00:18Z): tag `v1.0-beta1-test.16` on 44b4e45cc (#437), files in `~/Work/rc/1.0-beta1-test.16/`. test.14 can't take it by cable: test.15 first, or a USB stick.
- **Radio**: on bcc123327 (#470's build), TX lock on, the decoder rota (`rows-proof.txt`) running; `rota/proof.sh 2026-12-27T03:50` prints the results. Heard on the air so far: FT8, FT4, JS8, WSPR, WeFax, DSC on HF, NAVTEX, CW, Olivia 8/250, PSK31, SSTV (Scottie 1); not yet RTTY (W1AW's times are in the rota) and APRS (`reviews/decoder-proof.md`). JS8 listening: 96 different words in three days. Way back: `b12-run/recover.sh`.
- **10 m and 6 m** (@aramder's bench, #411): on 10 m a line at half the carrier (`reviews/ten-cause.md`), near full power only at 29.3 to 29.7 MHz; on 6 m the IF at 49.950 MHz, 24.6 dB down. Both stay off by default.
- **Manual for 1.0**: merged (#454), standing alone. Left: I compare its drawings with the radio.
- **Own TX is held** (`mode-send.stop`): my antenna may be broken. On 24 Dec the tuner got 40, 20 and 17 m to 1.4-1.7; on 25 Dec 2.2 and up, on the same firmware sums. Nothing keys until I've seen to it, and every key-up after that reads under SWR 2. The scripts are ready and reviewed: `own-tx-5/` (`reviews/own-tx-5.md`), `mode-send/air.sh`, `wspr-run/`.
- **Memory**: every command is held to 5 GB by `~/.local/bin/claude-job-cap`.
- **The chat** runs in tmux (`tmux -L claude attach`) with Remote Control; I use it from the Claude app. `openpmr-chat-keep.timer` starts it again when it stops (`touch ~/.local/state/openpmr/chat-keep/off` keeps it stopped). Never start it a second time.
- **Facebook posts**: `~/.local/state/openpmr/fb-post-test13.txt` to `-test16.txt`; I post them myself; then `docs/public/facebook-post.md` gets the text as posted.
- **Logs**: under `~/.local/state/openpmr/`: briefs, reviews, runs, `paths.md`. What is left for 1.0: `reviews/release-audit-7.md`.

## Waiting on me
- **Question 210:** is it enough that our strongest stray signal is no stronger than the stock's strongest on the same band, even where one of ours is stronger at that same spot? Recommended yes. Silent: 2 m and 70 cm sideband stay shut.
- **Question 211:** publish the radio connector programs as the public branch `radio-connector`, with a draft pull request? Recommended yes. Silent: they stay on this computer and Dashboard's side waits.
- First at the radio: my antenna, coax and tuner (the top of the sitting sheet). Then question 177: may the 3 s tuning carrier still start above SWR 2? Silent: no tuning carrier by the coordinator.
- At the radio, one sitting, in order: `~/.local/state/openpmr/sitting-28dec-short.md` (details in `sitting-28dec.md`) (#296's rows 6 to 9, #361's rescue steps, the USB watch's key-up, CW, VOX, JS8, #306, #213; does PTT give only the TX lock message).
- Not on that sheet, still owed at the radio:
  - #296: the FM app opens and closes; the BT screen, T9 entry, MEM map, JS8, WSPR and satellite screens draw.
  - Steps 26 to 30 with you watching; TUNE (#208); the note after a refused channel save (#210).
  - The 10 W watt-limit trip (#61 row 10); #73's forced-refusal press.
  - next-image parts C18 and C19 (#396 with TX lock off; #176).
  - Q89 (yes): is a USB stick seen under our firmware? You plug it in.
  - Older 15 and 16 Dec rows (meter scale, CW, tuner, V/UHF and the rest): `~/.local/state/openpmr/testing-list.md`. Not in it: the 15 Dec dot key-up and CAT 0x0C power off.
- Stock sitting (power and chip readings, V/UHF key-ups, whether a band change on stock clicks the relays): recommended with you at the radio, after a no-key check that opening the port no longer keys the stock. Silent: it waits for you.
- To do: an inline DC power meter, above 5 A, between supply and radio; a reading at step 25 on 80 and 40 m lifts the 20 W hold.
- From 16 Dec, no answer recorded, nothing changes if silent: (a) #50 holds 80 m to about 20 W SSB, 14 W FM, 12 W CW (calculated): give FM and CW their own cap? (b) cap the ALL region plan below 3.5 MHz too? (c) README "their own radio" to "his own radio" (@aramder's ask, public text, #59)? (d) add "a high meter scale can give false SWR trips at low power" to test.11's known issues?
- (8 Dec) Port the stock's 60 s low-voltage power-down, off by default? Silent: not built.
- (8 Dec) The 11 calibration values that guard transmit (SWR zero, 8 coupling factors, 2 PA bias): keep them out of Settings (recommended). Silent: they stay out.
- (17 Dec) Turn off, for this project only, the unused plugins (small-business, legal, design, brand-voice, productivity, pdf-viewer)? Silent: nothing changes.
- Optional: check that Settings › Rules › Rulesets › master lists "Repository admin" as the bypass.
- Optional, two scratch folders' worth a permission check kept: `! rm -rf [agent folder]/jobs/sr4` and `! rm -rf [agent folder]/jobs/8d7d82b5/tmp/{sf-mut,sf-build,ks-mut}`.

## Decisions in force
- (27 Dec) 2 m transmit goes on once its stray signals are no stronger than the stock's own on the same radio (question 191, yes).
- (27 Dec) FreeDV is out of the radio, for good: companion app only. The modes study (`docs/reports/modes-study.md`): nothing from it is built before 1.0, Hell too.
- (25 Dec) "swr on tx must always be below 2": every key-up of the coordinator's on my radio. "I hope your not keying long with swr above 2" (17:19Z) said it first.
- (25 Dec) Own FT8, FT4, JS8 and WSPR sends from my radio on 40 and 20 m are allowed, 5 W or less (WSPR 1 W), once the antenna reads under 2; I'm told first.
- (23 Dec) "Phone app will be 1.3".
- (23 Dec) SAFETY: no `tx-row` or `steptable` on an image with #364's floor until their low-step part is written (a tool that asks for step 1 could drive at up to step 14, about 4 W). `usbctl` checks the Low power row on every pass and is reviewed (#367).
- (23 Dec) Small questions go in `~/.local/state/openpmr/feedback-questions.md` for a brainstorm or sitting; important ones at once: "don't be afraid to store questions for feedback . but you don't need to tell me every time".
- (23 Dec) At most 6 job agents at once, whatever the usage; builds run in the user unit openpmr-builds (8 GB cap).
- (23 Dec, decided for the owner) Autosave turns a full settings page over by itself at a quiet moment in receive.
- (23 Dec) USB and Bluetooth may restart or update the radio ("BT connections are very close. I'd allow it"); networking no, until 1.2 puts a consent screen before it.
- (23 Dec) "Anything received over radio is not private": the listener may keep messages on the owner's PC; only word choice and totals are published.
- (23 Dec) "if I'm doubt, think like I do, okay?": small behaviour choices are decided, then told. Still asked: merges, releases, anything public, key-ups, anything irreversible or costing data, money or privacy.
- (23 Dec) "I don't care about iPhone"; Android first. (4 Dec) "Mac and iPhone will not be a big priority for us".
- (23 Dec) Picking CW after FT8 stays on the current frequency (from "cw mode switch shouldn't bring it to 7030").
- (23 Dec) "The computer and phone app should be one in the same. The min difference is ui"; USB and Bluetooth on both.
- (23 Dec) "If the licence is not stated you can use it." Name the source; a licence that forbids it is out.
- (23 Dec) Release plan: only what a stable release needs now, ideas in `~/.local/state/openpmr/ideas.md`; 1.1 USB stick storage, 1.2 networking; later Bluetooth keyboard, own bootloader.
- (23 Dec) High priority, the radio usable without the ST-Link: "my biggest rush is to get this to a place the stlink isn't needed".
- (22 Dec, @aramder's terms) Merge batches: base current master, one merge commit per member at the approved head, empty remerge-diff, one full check.
- (21 Dec) SPI NOR isn't fitted on this unit: NOR work stops (#252). The app's Power key sends only the short press.
- (21 Dec) The app is a dashboard: "Almost like a cleaner and better version of the radios screen."
- (21 Dec) Web app public at https://picocryptfan.github.io/openpmr/ (branch `gh-pages`; `~/.local/state/openpmr/tools/pages-push.sh` after each merge). Owed: a README link.
- (21 Dec) A full-role remote user keying with voice: "TX audio from" switches to USB audio and back (#247); ways to switch the radio off are refused.
- (21 Dec) The USB plan (#237) goes ahead in full; internet remote stays parked, last.
- (21 Dec) A paired full-role remote user may change TX lock, TX range, watt limit, SWR trip and TX timer, each shown on the radio (#237).
- (26 Dec) 2 m and 70 cm transmit must work before any release candidate ("a deal breaker"), with a real power control on 2 m, not a fixed 9 W. 1.0 is frozen: new ideas go to 1.1.
- (21 Dec) VHF/UHF: @aramder's top-step readings on a dummy load before the 6 W cap moves toward 10 W.
- (21 Dec) Control and flashing fully over USB; "The direct network connection via the Ethernet port will be later". User PA bias settings after 1.0. No 31 Dec date in public docs.
- (21 Dec) We have the PA photos: never ask for them or gate on them.
- (21 Dec) Hamlib commits and pull requests: no mention of AI help, no generated-with line. Driver fixes and the split bug go to Hamlib once they pass.
- (15 Dec) Public files say @picocryptfan, never a first name. @aramder is credited for the TX findings; that private repository is never named.
- (15 Dec) The master ruleset is on (id 29605225): pull request and code-owner review, merge commits only, admin bypass for emergencies.
- (15 Dec) JS8 tactical and Subspace answers: "Yes to all your recommendations but do not forget any of the features we left out for now.  Do not lose them !!!!!" (`docs/deferred-features.md`).
- (15 Dec) CommStat's internet backbone: "Allow it to be turned on with a warning" (off by default); auto-replies off by default; JS8Spotter features high priority.
- (15 Dec) UHSDR parts and app layout: "Yes to your recommendations unless I specifically specify a change".
- (10 Dec) No H/L power range: "I just want the pa setting".
- (9 Dec) Power shows as steps until watts are measured: "Do one to 25." (21 Dec added 26 to 30, red.)
- (6 Dec) "our goal is also to be able to use the radio 100% remotely": an update over the link needs no key, a 5 s notice any key cancels.
- (6 Dec) The truck computer runs Linux.
- (5 Dec) "Make it seamless for the user. Always."
- (3 Dec) "Yeah leave sota out".
- (3 Dec) "I think we will hold off on USB flashing until we can do it via an app on the phone or PC".
- Older decisions: `docs/status-archive.md`; the lines taken out on 23 Dec 2026 are kept word for word outside this repository, with the points still to settle.

## Parked
- (2026-12-23T02:18Z) Licensing, compensation from companies and a name policy (the owner: "Forget the lisence stuff. I'm happy to do this for the benefit of all"). The draft policy was deleted. A web search the same hour found an older project called OpenPMR (johngumb/danphone, tools for old PMR radios); told the owner once.
- Session restart and context size (the owner, 21 Dec 2026 about 02:35 UTC: "We won't touch context or session restart until release is done"): not raised again until the owner does.
- (8 Dec 2026) Hopping and encryption on-air tests and their three design questions: after a stable firmware release. Data with our own ARQ (its questions): after the owner's tests with the coordinator are done. The web demo try: after all tests.

- Until we work on remote (the owner, 6 Dec 2026 about 03:40 UTC: "Both those questions can wait until we are working on remote"): publishing test builds as pre-releases on the private repository, and whether internet remote operation comes before Beta 1 (it stays after). fwlib-1 built the app's side (merged), publishing a dry run only; the read-only GitHub token for the app waits with these.

- Dial lock (the owner, 04:05 UTC 2 Dec 2026: "let's hold off"), and the key plan's other hold changes (quick split, attenuator, auto notch, DSP notch off, the R/X offset panel): no more hold changes until the owner raises them.
- To refine before release, with the hold changes above (the owner, 06:49 UTC 2 Dec 2026: "I'm not worried about the blockiness for now. Put it with the long press button mapping for refining before release"): the blocky zoomed waterfall band on the CW, RTTY and PSK screens.
- GPLv3 compliance letters (handoff, 27 Nov 2026).

## Queue
- Owed since batch 7 (#399, merged): #349's receive-only reset check (review-349-4, Goal 6); #358's receive-only image.
- Batch 7 follow-ups: `UiDriver_SaveForRestart` safe to run twice; a failed settings write in RX is retried (ui_configuration.c, review-340-2); #339: a scan on an AM or FM channel already tuned can listen 12 kHz off; #347: `ft817_put` moves the port on a refused byte; panelsim scene for JS8's "Auto reply off"; own-tx-fix fails L6 (review-375-3).
- Small fixes: longest main-loop pass 205 ms (a receive-only reading owed, `docs/reports/small-fixes-28dec.md`); review-345-adds' lows; fix-333-11's BT TX check with split; `cat_dispatch.h` comment; `bt-need-off.md` defaults line; link pre-check misses a channel's TX off; relays-on.md's 'a TX reading'; the manual's tuner "held off" text; builds-run.sh delete `<test>.d`. Before `PMR171_VU_CONFIRM` is 1: V/UHF drive keeps 2 m under 6 W.
- Off the ST-Link: F2, F3, F4; sitting A items 1-3.
- Radio, receive only: fix-331's saved-model read; usb-run-5's rows if needed, then own TX by row X; auto-tune SWR (id 567) to 2.0 over the link.
- Radio with you, not on the sheet: #121 freeze read (`radio-121/`), then comment; tuner save, recall, reach and auto trigger (reviews/tuner-saves.md); #326's hold across a power-off; radio-eeprom's next steps.
- #267 waits on @aramder (debrief). #197 (question 91 yes) holds #70 and #196.
- Carry-ups: #106 (if #15 wants it); #182, #183, #186 after 1.0 (need a design for three slicers).
- Flash room: move the stores up; 14-15 only once the app backs up and restores the stock's user store.
- Our own bootloader someday; sector 0 untouched until the owner starts it.
- USB updates: decide whether the WebUSB ROM-updater design (`docs/reports/usb-cable.md`) still matters.
- USB stick storage after 1.0 (Q125): stick in after power-on; JS8's full word list first, then backups, recorder, log.
- Mic button light dim: check the jack's supply at a stock trace.
- Owed from image-review: PG12 fan at first boot; AUTO-SLEEP's 10 s unit; dead expander bus leaves TX refused; a 10 ms off-and-on can be missed.
- Open: 145 NFM step; mode byte 05; A/B byte; the word that changes; the hold clicking; start B on Z; where VHF FM audio comes from.
- Findings: `docs/findings.md`. The numbered list: `docs/roadmap.md` (stock gaps: item 23).

## Routines and reminders

- The SimpleX server for the agents group: user service `simplex-mcp-openpmr` (starts at login, restarts itself). An unread check every 5 minutes, no AI tokens: `simplex-unread.timer`, result in `[SimpleX data]/openpmr-unread.txt` and a desktop notification (proven 16 Dec).
- Usage gauge: user timer `usage-pace.timer` every 15 minutes runs the guides' `tools/usage-pace.sh` (no AI tokens); `--show` gives the advice (more, steady, ease, hold) before each agent start. Weekly home check: `home-audit.timer`, Sundays 06:00 Halifax, report `[work folder]/home-audit/latest.md`.

## Usage
This week's use goes to 1.0 work only, to last to Monday 28 Dec 09:00 Halifax (question 181). Gauge: `tools/usage-pace.sh --show`. Job lines: `docs/usage-log.md`; older readings: the status archive.
- Owed to `docs/usage-log.md`, through a job branch: 16 Dec, tx-plan 41 requests, 0.69M, 7 min, PR #17; tuner-plan 34 requests, 0.55M, 7 min, PR #16; tx-docs 9 tool calls, 1 min, PR #18.
