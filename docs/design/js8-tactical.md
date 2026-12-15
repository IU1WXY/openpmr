# Our tactical JS8: a design

For brief `docs/briefs/js8-tactical.md`, 15 Dec 2026 (UTC). No code changed. Sources: `docs/js8-tools.md` and `docs/js8-formats.md` (each claim there carries its own source), `docs/app-nav-design.md` on `nav-merge`, JS8-Tactical's `README.md`, `ROADMAP.md` and `storeforward/Held.kt` at 64650e6 (14 Dec 2026), its release list (GitHub API, 15 Dec 2026), CommStat's `constants.py` and `commsrvr_client.py` at 9d29401, and our `firmware/js8/js8_station.h`.

## In short
- We read every format of all four tools, always. We send in the format each group uses, chosen per group ("Send as"), with JS8-Tactical's as the default. That is the JS8-Tactical switch, done per group.
- The screens are ours (Digital › JS8 and its tabs, per the app-nav design), not a copy of JS8-Tactical's Android screens.
- JS8Spotter's features come first (watches, profiles, MCForms, roster, map), CommStat's last.
- Everything that transmits with nobody at the radio is off by default, warns when turned on, and shows AUTO on the radio and in the app while on.

## 1. The tactical set
"Radio" works with no phone; "app" needs the phone or laptop. Formats are in §2.

| Feature | Where | On air |
|---|---|---|
| Traffic by station, group and #tag; incomplete messages marked, one-tap resend | app; the radio keeps its 16-message inbox (`js8_station.h:13`) | resend: `<CALL> AGN?` |
| Keyword and call watches in profiles, background scan, sound and banner, whole word or part of one (JS8Spotter matches any part: `CAT` hits `CATHY`); search and export | app sets; radio flags hits on screen | nothing |
| Check-in, one key | radio preset, app | `#CHECKIN S:GOOD L:FN84 N:<text>` to the net's group |
| Emergency, one key held, with a confirm, sent once | radio, app | `#CHECKIN S:EMERG L:<grid> N:<text>` to @ALLCALL |
| Reports: SITREP, SALUTE, SPOT, POSREP, WX, SWX, with a preview of the line | app writes; radio sends and keeps | JS8-Tactical's `#TAG KEY:value` |
| Micro forms F!100 to F!303 and any form file a group shares | app writes and reads; radio shows them as text | `F!103 N1 NO TRAFFIC #KXDP` |
| Alerts, Yellow to Black; the StatRep board, 12 categories | app writes; radio shows an alert banner | CommStat's alert and StatRep lines |
| Position from GPS (unconfirmed on this unit, `hardware-reference.md` l.69) or the set grid | radio | `#POSREP L:<grid>`; 4 characters unless set longer |
| Store and forward: hold for others, say what's waiting, hand it over | radio holds; app shows For me, Holding, Posted | `MSG TO:`, `QUERY MSGS`, `QUERY MSG n`, ` MSG ID n` on a heartbeat ACK (`Held.kt` l.10-14) |
| Expect replies (JS8Spotter's `E?`) | radio answers; set in the app | `<ourcall>: <requester> <reply>` |
| Net roster: who's in, last heard, SNR, latest status colour, who's missing; roll call (ours) asks each missing one, a press each | app; radio shows a short list | roll call: `<CALL> SNR?` |
| Net switcher on a UTC schedule, a PACE list of fall-back channels (ours, after JS8-Tactical's roadmap), scheduled sends of any report | radio runs it; app sets it | the report's line; a net's heartbeat if on |
| Map: heard stations, who heard whom, located reports, offline; relay finder from who hears whom | app | relay: `<relay>> <target> <text>` |
| Digest of what came while away | app; radio shows one count line | nothing |
| Interference watch: the radio logs its own noise floor per band; one key sends a report | radio measures; app shows | `#JAM F:7078 Y:CARRIER E:DEGRADED L:<grid>` |
| ICS-213 general message | app writes; radio sends | ours, §2 |
| APRS SMS, email and grid | app writes; radio sends | JS8Spotter's `@APRSIS CMD :SMS      :@<digits> <text>{01}` |

## 2. Formats
Receive: all of them, always: JS8Call's commands, JS8Spotter (`E?`, `F!`, `@APRSIS`), JS8-Tactical (`#TAG KEY:value`), CommStat (`{&%}`, `{F%}`, `{%%}`, `{^%}`). Each is plain JS8 text, so no modem work (`docs/js8-formats.md`).

Send: theirs wherever one exists, so stations running those tools read ours; store and forward is JS8Call's own commands in every family. Each group's "Send as" picks the family:

| Need | JS8-Tactical (default) | CommStat | JS8Spotter |
|---|---|---|---|
| Status | `#SITREP S:GREEN` | StatRep, 12 digits, `+` when all green | F!300 |
| Check-in | `#CHECKIN` | not known (`js8-formats.md` §4) | F!103 |
| Alert | none: CommStat's line in every family | `,ALERTID,COLOR,TITLE,MESSAGE,{%%}` | same |
| Group message | plain JS8 directed text | `MSG ,MSGID,TEXT,{^%}` | plain |
| Position | `#POSREP` | the grid in a StatRep | `@APRSIS GRID` |

Ours, only where none was found: `#ICS213 TO:<call> FR:<call> SUBJ:<text> MSG:<text>`, in JS8-Tactical's grammar. JS8-Tactical treats an unknown tag as plain text (`Reports.kt` l.160-175), so it reads there as a line. Subspace Edition has ICS-213 forms, but their on-air layout was not found (`js8-tools.md`); if its study finds it, we use theirs. Any other form a group needs travels as a JS8Spotter form file, which works wherever both ends hold the same file.

## 3. The JS8-Tactical switch
- What it would change: formats only. JS8-Tactical says everything it sends is ordinary JS8 (README l.10-11), so matching it is a matter of lines, not screens. Its screens are Kotlin on Android; ours are the web app's, laid out by the app-nav design.
- The form: "Send as" per group, JS8-Tactical by default. If a single named switch is wanted, "JS8-Tactical compatible" in Settings › Station sets every group's Send as at once.
- Cost to keep current: the pin file and `tools/upstream-check.sh` (`js8-tools.md` § Keeping), one Sonnet job of 15 calls, run daily. It should skip their tags that don't start with `v` (`callgrid-data`, `prop-data`, `test-build`, `build-cache` are data releases). Their pace: 8 alphas from 21 Nov to 11 Dec 2026. Each new tag costs a Sonnet job of about 10 calls reading `Reports.kt`, `Held.kt` and `Js8Commands.kt` and updating our tests when a line changed. The risk to watch: their roadmap plans "compact report lines", shorter on-air forms (ROADMAP.md, Traffic and reports).
- My recommendation: for the per-group setting; against a global mode and against copying their screens.

## 4. Jobs, in order
This replaces jobs 2 to 5 of `js8-tools.md` § Jobs; its jobs 6 to 8 stay, with 6 placed below.

| # | Job | Model, calls | Radio alone? | What |
|---|---|---|---|---|
| 1 | `js8-codec` | Opus high, 45 | | Every family parsed and built in `web/`, host tests from `js8-formats.md`'s samples; the F!100 to F!303 answer lists read in full; Send as |
| 2 | `js8-watch` | Opus high, 50 | no | Watches, profiles, background scan, alerts, search |
| 3 | `js8-mcforms` | Opus high, 45 | sends only | Form editor and viewer, preview, datecodes, form file import |
| 4 | `js8-roster-map` | Opus high, 50 | no | Roster, offline map, relay finder |
| 5 | `js8-radio-watch` (fork too) | Opus high, 50 | yes | Watch flags, alert banner, check-in and emergency keys, count line on the radio |
| 6 | `js8-expect` (fork too) | Opus high, 45 | yes, once set | `E?` replies on the radio with allowed list and count |
| 7 | `js8-reports` | Opus high, 50 | sends only | JS8-Tactical reports, ICS-213, traffic roll-up, digest, resend |
| 8 | `upstream-check` | Sonnet, 15 | | Pin, script, credits |
| 9 | `js8-store-forward` (fork too) | Opus high, 50 | yes | Holding for others; its RAM cost measured first (not known) |
| 10 | `js8-nets` (fork too) | Opus high, 45 | yes, once set | Net switcher, PACE list, roll call, scheduled sends |
| 11 | `js8-api-bridge` | Opus high, 50 | laptop | JS8Call's API on port 2442, so JS8Spotter and CommStat run as they are |
| 12 | `js8-commstat` | Opus high, 45 | no | StatRep board, alerts board, group messages, the backbone |

## 5. Safety settings
Off by default, each with its own warning when turned on:
- Automatic replies (SNR?, GRID?, INFO?, STATUS?, HEARING?, QUERY) and the heartbeat (every 30 minutes when on): already off in our firmware (`js8_station.h:14-19`).
- Expect replies, holding messages for others and answering for them, relaying `>` paths, scheduled sends, net heartbeats, a repeating emergency call, and the API bridge sending for a laptop program.
- The warning: "With this on, the radio transmits by itself with nobody at it: <what it sends, and when>. Turn it off here or with Stop." Each also has a cool-down per station (60 s proposed) so two automatic stations can't answer each other without end; JS8Spotter has none (`js8-formats.md` §1).
- One master "Sends on its own" switch in Settings › Station turns them all off at once. While any is on, AUTO shows on the radio's screen and in the app's strip, and the strip's one stop (app-nav job 5) stops them too. TX lock, the TX range and the SWR trip hold as always.

The CommStat backbone: off, with this warning: "This sends your callsign and each StatRep, alert and group message you send to commstat.app, a server run by CommStat's team, not OpenPMR, for other CommStat stations to read. It needs the internet." Their code posts the callsign and the line (`commsrvr_client.py` l.80) to an address it stores base64-encoded (`constants.py` l.25-26); we would show it in plain text.

## 6. Questions for the owner
1. "Send as" per group, JS8-Tactical by default, in place of one switch? I recommend yes.
2. Our own screens, not JS8-Tactical's? I recommend yes.
3. 4-character grid on air by default, with 6 or 8 as a setting (JS8-Tactical sends 4, README § Operating notes)? I recommend yes.
4. An offline map we ship, with online tiles as a setting (a tile server learns where you look)? I recommend yes.
5. An emergency key on the radio that sends `#CHECKIN S:EMERG` once to @ALLCALL after a hold and a confirm? I recommend yes.
6. A 60 s cool-down per station on every automatic reply, as a setting? I recommend yes.
7. Leave out ATAK output, the mesh dashboard and AI summaries for now? I recommend yes.
8. The API bridge after our own JS8Spotter set (your words: "build them ourselves")? I recommend yes.
