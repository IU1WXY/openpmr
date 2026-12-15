# JS8 on-air formats for OpenPMR's JS8 app

Read 14 Dec 2026 from the sources' default branches, shallow clones, read only. Line numbers are those files as read. Brief: `docs/briefs/js8-formats.md`. Sample lines marked (built) are put together by us from the code, not copied from a capture; nothing here was seen on air. Not covered (not read): the JS8Spotter manual PDF, sitrepnet.com and kf7mix.com pages (the code and its HELP.txt were read instead), the MCForms repository now at SitRepNet.

Licences (from each repository's licence file or file header): JS8Spotter `DanDawson/js8spotter` is MIT (header of `js8spotter.py`; LICENSE.txt is its text, not re-read in full). JS8Call-improved, JS8-Tactical and CommStat are GPLv3. We copy formats, not code: a format is ours to implement; copying code from the GPL ones would bind our app to GPLv3.

## 1. JS8Spotter (`js8spotter.py`, v1.09b in this copy; maintainer change in 2026 per the project page, not checked in code)

Data in: JS8Call's TCP API, JSON lines. Only `RX.ACTIVITY`, `RX.DIRECTED`, `RX.SPOT` are read (l.170). Fields used: params CALL or FROM, DIAL, FREQ, OFFSET, SPEED, SNR, GRID, and `value` (l.176-197).

Keyword search (l.322-345):
- Keywords are upper-cased when added (l.570, 612).
- A hit is plain substring: `term in msg_call` or `term in value`. Case-sensitive against the received text, so keywords must be upper case; no word boundary, so `CAT` hits `CATHY`. No regex, no wildcard.
- A hit updates the keyword's `last_seen` and stores the whole message (type, value, dial, snr, call, freq, offset, speed) under the profile.
- Two sets are checked on every message: the open profile's terms, and the terms of every profile with Background Scan on. A background hit is stored under that term's own profile.
- The display filters (l.1180, 1213, 1252) use SQL `LIKE %term%` per type, which is case-insensitive; only the capture is case-sensitive.
- Every message with a GRID param is also saved as a grid sighting, and every one with call, offset, speed and freq as a signal row (l.186-205; for its map and waterfall view).

Expect (auto-reply, l.259-322; HELP.txt l.41-61):
- Trigger text on air: `<from>: <to> E? <expect>` (regex l.266: from, to optional `@group`, then `E?`, then `[A-Z0-9!]+`). Relayed: `<relay>: <to>> E? <expect> *DE* <from>` (l.273).
- Stored per entry: expect (at most 6 characters of `A-Z0-9!`, l.1821, 1975), reply (upper-cased), allowed list, max count (99 = unlimited, l.298), a sent-to list.
- Allowed list, comma separated: a callsign matches only if the request was addressed to our own callsign; an `@GROUP` matches if the request was addressed to that group; `*` allows any station that addressed us directly (l.285-292). Nothing happens while the callsign setting is still `FILL`.
- Count is the number of entries in the sent-to list; once it reaches max the entry stops answering (l.296-298). Sent-to gets `CALL date time,` each time.
- Reply on air, sent with `TX.SEND_MESSAGE`: `<ourcall>: <requester> <reply>`. Relayed request: `<ourcall>: <relay>> <requester> <reply>` after a fixed 120 s sleep "to work around relay ACK delays" (l.299-303). After a normal send it waits 0.25 s (l.308). No other timing exists in the code: no randomised delay, no cool-down, no check that the channel is free; JS8Call does the actual transmit timing.
- Import/export is tab-delimited `EXPECT<TAB>RESPONSE<TAB>ALLOWED<TAB>COUNT` (l.1818).
- Manual "Send now": `TO <reply>` or `TO MSG <reply>`; relay version `TO> ...` (l.2092-2102, 2260-2275).
- (built) Request `N6CYB: KF7MIX E? CMDS`; reply `KF7MIX: N6CYB <stored reply>`. HELP.txt l.46 gives the same request example.

MCForms (micro forms, l.222-258, 2719-2743, 3142-3191; `forms/MCFnnn.txt`):
- On air: `F!<3 chars> <responses> <comment> #<datecode>`. Responses = one character per question, in question order, each the character after `@` of the chosen option. Comment is free text, upper-cased (l.2730).
- A form is sent by posting it as an Expect entry named with its form id (`F!100`), reply = `F!100 <responses> <comment> <datecode>`, allowed `*`, max 99 (l.2735-2740). A station asks for it with `<from>: <to> E? F!100`. So a form travels as an ordinary expect reply.
- Receiver regex (l.225): `FROM: TO [anything] F!xxx RESPONSES COMMENT #DATECODE`, where FROM `[A-Z0-9]+` (portable suffix `/x` or `-x` tolerated), TO `@?[A-Z0-9]+`, RESPONSES `[A-Z0-9]+`, datecode `#[A-Z0-9]+` (the manual-import regex at l.2469 takes `#[A-Z]+`). Relayed form (l.242): same, then `*DE* <origin>`; the origin becomes the sender, the part before `>` is the TO. Any form seen is stored, whoever it was addressed to. Optional POST of the fields to a user-set gateway URL (l.226-233).
- Datecode, 4 characters after `#`, local time of the sender, no year (l.3182-3191): month `A`-`L` (chr(month+64)); day 1-26 = `A`-`Z`, 27-31 = `0`-`4` (chr(day+47)); hour = chr(hour+64), so 1 = `A`, 23 = `W` and hour 0 gives `@`, which the decoder rejects (l.3166; the code comment says A = 0, the code does not). Minute: `chr(int(min/2)+65)`, then minus 43 above `Z`, so `A` = 0 min, `Z` = 50, `0`-`3` = 52-58 (2-minute steps). Decoder (l.3143-3178) accepts 3-character codes (no minute: `:00`).
- (built) `#KXDP` = 11/24 04:30 local. `KF7MIX: N6CYB F!103 N1 NO TRAFFIC #KXDP` would be a Net Checkin (answers `N`, `1`).
- Form file layout (read in `form_items`, l.2776): line 1 `Title|F!nnn`; `#` comment; `?` question; `@<c> option text` where `<c>` is the one-character response code; `!`, `!!`, `!!!` headers and `.` explanatory text (display only). A leading `*` in an option text appears in MCF103 (`@N *No`); what the code does with it was not read. Response `<c>` characters: digits, letters, `Y`/`N` (MCF103).
- Forms in this copy: F!100 Amateur Operator Information, 10 questions (GMT offset, licence level, years, voice/digital/electronics comfort, three interests, local time on air); F!101 Station and Equipment Details, 9 (power, antenna, height, location, extra antennas, radio brand, bands/modes, digital modes, grid-down capability); F!102 JS8Call Operation Details, 6; F!103 Net Checkin, 4 (traffic Y/N, status 1 or 5, then weather and other items); F!300 Situation Report, 12; F!301 Field Situation Report, 9; F!302 Hospital Bed Report, 8; F!303 Hospital Status Report, 10. Question counts are counts of `?` lines, `forms/MCF*.txt`. Per-question answer lists were read in full only for F!100 and F!101 and the start of F!300 and F!103; to write the rest, read the files again (they are small).
- Stored receive table: fromcall, tocall, typeid, responses, msgtxt, timesig, time, gateway reply. Report view prints question text and chosen option for each response position (l.2399).

APRS commands (l.2849-3016), sent as an ordinary JS8 message to the `@APRSIS` pseudo-group:
- SMS: `@APRSIS CMD :SMS      :@<digits> <text>{01}` (phone digits only; the older `SMSGTE` form is commented out; target number must be registered on the APRS SMS service per HELP.txt).
- Email: `@APRSIS CMD :EMAIL-2  :<address> <text>{01}`.
- Grid report: `@APRSIS GRID <grid>`.
- POTA: `@APRSIS CMD :POTAGW   :<ourcall> <park> <freq> <mode> <comment>`.
- The addressee field in `CMD :` messages is padded to 9 characters (`SMS` plus 6 spaces, `EMAIL-2` plus 2, `POTAGW` plus 3), the APRS message format. `{01}` is the APRS message number.

## 2. JS8Call's own store-and-forward (JS8Call-improved, GPLv3)

Command table `JS8_Main/Varicode.cpp` l.60-110 (the command's number on air): ` MSG` 9, ` MSG TO:` 10, ` QUERY` 11, ` QUERY MSGS` 12, ` QUERY CALL` 13, ` ACK` 14, ` AGN?` 30 (per `Js8Commands.kt:57` of JS8-Tactical), ` NO` 26, ` YES` 27, ` NACK` 2. Parser rules `JS8_Main/DirectedMessageParser.cpp` l.125-136: `MSG TO:` needs a target callsign; `QUERY MSG` needs an all-digit id (`^[0-9]+$`, l.28).

Lines (typed form, `JS8_Mainwindow/processCommandActivity.cpp`):
- Store at a station: `<STATION> MSG TO:<CALL> <text>`. Receiver (l.520-570): first word after `MSG TO:` is the target, the rest the text; ignored if its relay setting is off; stored with the sender; it replies `<sender> ACK` (the whole relay path if more than one call).
- Ask for waiting mail: `<STATION> QUERY MSGS` (l.1003-1075, only with auto-reply on). Reply `<requester> YES MSG ID <n>` or `... YES MSG ID <n> +<more>` where `+k` counts the others; `<requester> NO` if none (not sent for an allcall). A group query also finds group messages.
- Fetch: `<STATION> QUERY MSG <n>` (l.885-1001). Only answered if the message is addressed to the asker or to an `@group`. Reply `<requester> MSG <text> FROM <author>`, with ` NEXT MSG ID <m>` and ` +<k>` appended when more wait. The message is marked delivered only after that reply has gone out.
- Push notice: free text `RETRIEVE MSG <n>` (not a real command; JS8Call only raises a local alert, l.835-860).
- Relayed: `<relay>> <target> ...` and `*DE*` style paths follow the same rules; the reply path is the relay path (l.1003 onward). From `@APRSIS`, `MSG TO:<call> <text> DE <sender>` is stored from "APRS" and de-duplicated for 60 s (l.534-585).
- Not read: the frame (bit) layout beyond the table numbers, the JS8 character set and the SNR/ACK timing rules; both belong in the modem document, not this one.

## 3. JS8-Tactical reports (`android/.../reports/Reports.kt`, GPLv3, forked from JS8Android in Nov 2026 per its README)

Wire form, one line (Reports.kt l.6, 149-154): `#TAG KEY:value KEY:value ...`, upper case, empty fields left out, values cleaned to printable ASCII with `#` and `:` replaced by space and runs of space collapsed (l.146). Sent as plain directed text or, if "as message" is on, after `MSG ` (ReportDrafts.kt l.35, 46).
- (built) `#SALUTE S:4 A:LINE AT FUEL STATION L:18S UJ 1234 5678 U:CIVILIANS T:181320Z E:CARS` (this one is the sample in the source, l.6).
- Tags and keys (l.36-133): CHECKIN S (GOOD/NEED/EMERG) L N; SPOT S A L T; SALUTE S A L U T E; SITREP S (GREEN/AMBER/RED) L R N; POSREP L S T; SWX F K T (solar flux, K index, observed); WX L T C TEMP W P R V; JAM F (kHz, 7078 or 14078.5) Y (NOISE/CARRIER/SWEEP/PULSE/VOICE/OTHER) S E (DEGRADED/DENIED) L T N. Keys `L` = location (4/6/8-character grid, MGRS, or `lat,lon`; Geo.kt l.24, 195, 250), `T` = time, `181320Z` = day, hour, minute UTC (l.177-209; impossible times refused; a day later than now rolls back one month).
- Parse (l.160-175): find `(^|\s)#([A-Z]+)\b` anywhere in the text, so a relay prefix is fine; unknown tag = not a report; then split the rest at each ` KEY:` of that type's keys; the value runs to the next key. Order is free, unknown text before a key is dropped.
- Status levels in the Digest (DigestBuilder.kt l.118-127): S starting EMERG or RED = red, NEED or AMBER = amber, GOOD or GREEN = green; only CHECKIN and SITREP count, the latest per sender decides, a later green resolves an earlier red or amber. Distress words (l.109): MAYDAY, SOS, EMERGENCY, EMERG, INJURED, CASUALTY, MEDEVAC (in long bulletins only if within the first six words after addressing).
- #tags: besides the report tags, any `#TAG` or `@group` can be watched in the app (TrafficViewModel.kt l.1008, 1122: "every message that carries the tag"). No wire format beyond the `#` word.
- Resend request: the "resend" button sends `<STATION> AGN?` (TrafficFragment.kt l.726-731); JS8Call answers by repeating its last transmission (processCommandActivity.cpp, ` AGN?` branch, l.622: reply = last sent message; not for allcalls or groups). Incomplete messages are marked; there is no JS8-Tactical-only on-air command for it.
- Digest is a local roll-up of received traffic (`digest/DigestBuilder.kt`); it sends nothing on air. Not read: the team roster's reach estimate, nets schedule format (`nets/NetSchedule.kt`) and the held-message store (`storeforward/`), which may carry their own lines.

## 4. CommStat (github.com/CommStat/CommStat, GPLv3; code by its listed authors)

StatRep (`statrep.py` l.1009-1046, receive `little_gucci.py` l.11196-11290):
- Send: `CALL: @GROUP ,GRID,SCOPE,ID,STATUSES,REMARKS,{&%}` (the callsign form `CALL: TARGETCALL ,...` also works; `{&%3}` when sent over the internet backbone).
- Forwarded: `ORIGCALL: @GROUP ,GRID,SCOPE,ID,STATUSES,REMARKS,{F%}` (sender is the original; the code line shows the sender field as the original call; the `ORIG_CALL` field its docstring names was not seen in the builder).
- (built from the code's own example, l.6702) `N0DDK: @MAGNET ,EM83CV,3,T31,321311111331,GA,{&%}`.
- SCOPE one digit: 1 My QTH, 2 Community, 3 County, 4 Region, 5 retired but still decoded (constants.py l.215-260). ID = hour letter plus two-digit minute, UTC (id_utils.py l.18-28, e.g. `Q47`).
- STATUSES = twelve digits in this order: map pin, power, water, medical, comms, travel, internet, fuel, food, crime, civil, weather (field name `political` in code) (statrep.py l.69-82). Digit values: 1 green, 2 yellow, 3 red, 4 unknown (statrep.py l.53-56).
- All twelve green is sent as `+` (l.1032-1034); receivers expand `+` to `111111111111` (little_gucci.py l.464).
- Receiver: marker is `{F%}` if present, else `{&%}`; regex `,(.+?)<marker>`; split on commas: grid, scope, id, status string, then everything else rejoined as remarks; needs at least 4 fields and 12 leading digits after expansion or the report is dropped (l.11218-11250). Remarks are limited to the character set `[A-Za-z0-9*\-\s|.?!'/:()#@+=&]` with newline sent as `||` (statrep.py l.288, 1086).
- Map colour for the F!304/F!301 forms: sum the digits counting 4 as 1; above 12 red, above 10 yellow, else green if a grid was found, else unknown (l.469-487). F!304 (8 digits) and F!301 (scope digit plus 8) are CommStat's own digit forms; their layouts are at l.494-560 (not read further here).
- The brief's "AmRRON 5.1" label comes from the project description (search result); no 5.1 string was seen in the code.

Alerts (alert.py l.110-115; little_gucci.py l.11585-11650): `CALL: @GROUP ,ALERTID,COLOR,TITLE,MESSAGE,{%%}` (internet: `{%%3}`). Colour digit: 1 Yellow, 2 Orange, 3 Red, 4 Black. Old format without ID: `@GROUP ,COLOR,TITLE,MESSAGE,{%%}`; legacy `LRT ,COLOR,TITLE,MESSAGE,{%%}`. Receiver: new if first field is not all digits and the second is; old if the first is a digit (message may then contain commas). Target without `@` is accepted only if it matches one of our callsigns (base callsign compared).

Group messages: `CALL: @GROUP MSG ,MSGID,TEXT,{^%}` (`{^%3}` internet); direct: `CALL: TARGET MSG ,MSGID,TEXT,{^%}`, relayed `RELAY> TARGET MSG ,...` (group_message.py l.585; js8_direct_message.py l.820-822).

Check-ins: no StatRep-style check-in line was found in CommStat's main Python files; its RFI Watch Floor saves check-ins and check-outs as `rfi=3` records (group_message.py l.458, rfi.py l.443) with the `{^%3}` message marker. The exact check-in text was not read (not known; read `rfi.py` around l.400-460 to settle it). Net check-ins in our app should use the JS8Spotter F!103 form or JS8-Tactical `#CHECKIN`.

## For our app (priority: Spotter first, per the owner, 15 Dec 2026)
- Receive and send all five families; they are plain text lines, so no extra modem work.
- Stock JS8Call sees all of them as ordinary text; case: send upper case.
- Open questions: F!100-103, F!300-303 full answer lists; `*` default marker meaning; CommStat check-in line.
