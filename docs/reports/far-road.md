# The direct line from away, first half, switched off (far-road)
29 Dec 2026. Branch `far-road` from `remote-link` at 8f7e08a6c. The design is `docs/reports/own-road.md` on the branch `own-road`. No radio, no firmware build, no packet to the real lookup network: tests on loopback and in a sealed lab only.
## What stands
- `app/link/src/far/`: the notes and their keys (`record.rs`), what is kept on disk (`book.rs`), the lookup client (`lookup.rs`), the question to one node (`question.rs`), the wrapper in front of QUIC (`gate.rs`), QUIC with both keys pinned (`quic.rs`), the pipe into the link as it is (`pipe.rs`), one socket (`port.rs`), the home's end (`home.rs`) and the device's (`device.rs`).
- **Off.** `FAR` is false; a test fails if it is true. Every socket of the road needs an `Allowed`, which only `allowed()` makes, and it gives none while `FAR` is false; a test counts the places that open a socket. Switched off, no file of this road is read or written (`switched_off_the_book_stays_shut`). The recorder: with sharing on and a device ticked for away, the home sent 0 packets and 0 bytes in 20 s (row `off`); a stray packet sent on purpose was counted (row `stray`).
- **The wiring (f40baee4d), all of it dead while `FAR` is false.** A pairing hands the device a secret of its own and up to 16 lookup nodes, in the session the code has just proven, and only where `near` holds. The tick "May connect from away" is kept per device and is off (`Remotes::away`; `Status` tells it). Remove and "Cut them off" end the device's line, question and secret before the press returns. Sharing off ends the line and the question and keeps the secret and the tick, as the design says. A device that was cut off or removed has to be paired again at home to come back this way.
- **In the lab** (`app/link/lab/far-lab.sh`; both ends our own program, 40 lookup nodes of the library's own, 20 ms and 0.5 % loss each way at each home's router, and now two providers' routers between the homes). Four rows at a time, beside a merge check and other jobs, load 40 to 56 on 8 CPUs, so the seconds are worse than on a quiet computer:

| Row | A line, 25 of 25 echoes back, no stray | Seconds |
|---|---|---|
| `steady`, `away-open` | 1 of 1 each | 9.0, 8.6 |
| `again`, `again-open`: three calls in a row | 3 of 3 each | first 6.0, 18.3 |
| `both-open`: both routers let strangers' packets into their own system | **10 of 10** | 10.9 to 30.3 |
| `steady-open`: the home's router does | **9 of 10** | 8.6 to 18.3 |
| `steady-open-late`: the same, the device silent for 9 s | 10 of 10 | 9.9 to 29.3 |

- **`both-open`: why, and the mend.** The program before the mend: 0 of 3 with one provider's router, 0 of 1 with two. The routers' own tables show it: a packet that reached such a router before its own end had spoken to that address held the port there, and the router then sent its own end's packets out by another port (in one run the device's 46897 became 21266), which the other side doesn't expect. Now the home's words from its second port may pass three routers only. They open the home's router and end in a provider's network, so the device speaks first through its own. Once the device is heard, or 20 s into the call, the words go all the way.
- **Where the mend doesn't help:** with only one provider's router between the homes the short words still arrive, and `both-open` failed 10 of 10 there. Two instead of three would mend that, and lose a home with two routers of its own, which today's second port covers. How common either is isn't known.
- **Open: a call that isn't heard.** `steady-open` failed 1 of 10 here, and 1 of 10 and 4 of 10 (`-late`) in the lab with one provider's router. In all six the home never heard the call, and the device's search had found only 1 to 17 of the 40 nodes. The device leaves its call once and never again. The loaded computer is the likely reason for the poor search; a quiet run would settle that. Leaving the call again, after a new search, when no word has come would help in either case.
## The security table: guard and test
Brought up to date by far-road-5. That each test fails without its guard: "After the security review", below.

| Row | Guard | Test |
|---|---|---|
| A stranger on the internet | `gate.rs` `judge`: only an address named by a sealed note reaches QUIC; nothing goes out to any other | `ten_thousand_packets_from_strangers_reach_nobody`, `only_the_address_counts_while_the_port_changes`, `sixteen_callers_and_nothing_goes_out_to_a_stranger` |
| Someone at a paired device's address without a key | `quic.rs` `Listed`: only this pair's certificate, ticked | `both_keys_are_pinned` |
| Pairing from away | `remote.rs` `Seat.away`: "pair" refused; never the door that a code opens; the inner key must be the outer one | `the_link_runs_inside_and_pairs_nobody` |
| A removed device, or one cut off | `Remotes::change` and `cut`, `Home::end`: line, question and secret are gone when the press returns; then a last word | `a_call_a_line_and_a_removal`, `a_pairing_hands_the_secret_and_remove_ends_everything`, `cut_off_it_has_to_be_paired_again_at_home` |
| Sharing off | `Home::stop` | `sharing_off_ends_the_line_and_keeps_the_tick` |
| A press that wrote one file of two | at the start, a device not on the list loses its secret | `a_device_that_is_not_on_the_list_loses_its_secret_at_the_start` |
| The person presses "Cut them off" | besides those cut off, every other device loses the tick | `cutting_off_takes_the_tick_off_every_device` |
| A forgotten home, or a secret that was replaced | each change begins with what is on disk, and never touches a pair that was paired anew | `a_forgotten_homes_secret_stays_forgotten`, `a_new_secret_survives_a_running_call` |
| Somebody at the device's address who begins and keeps silent | the home takes handshakes side by side | `silent_strangers_at_the_devices_address_dont_hold_the_door` |
| Somebody who forges the device's address | a packet counts as "heard" only when it is the pair's word, or QUIC could open it | `a_packet_with_quics_bit_is_not_the_other_end_heard` |
| A backup that comes back | the file is its owner's alone again at the next start | `a_file_from_a_backup_is_its_owners_alone_again` |
| A device with another device's secret | the key it shows must be this pair's | `another_devices_secret_opens_nothing` |
| A device without the tick | it has no task and no socket at home | `without_the_tick_nothing_answers` |
| Whoever runs lookup nodes, day after day | another place, seal, name and question number every day; the last call's number is shown on its own day only; the old nodes are asked nothing about the new place | `nothing_of_one_day_is_seen_on_the_next`, `over_midnight_the_line_stands_and_the_old_nodes_hear_nothing_of_the_new_place` |
| A lookup node that names other people's addresses | the library's copy asks only addresses on the open internet, and 200 a walk at most | `an_address_that_may_not_be_asked_gets_no_packet`, `a_walk_that_is_led_on_ends`, `a_node_names_the_homes_own_network` (sealed network) |
| Lookup nodes that lie about the home's address | 6 notes an hour at once, then one every 90 s | `two_nodes_that_name_another_address_dont_keep_the_home_writing` |
| A lookup node that keeps the newer note back | a last word counts only when neither the whole walk nor the next day's place has a newer note | `an_old_last_word_beside_the_newer_note_doesnt_count` |
| Whoever runs lookup nodes | sealed notes tied to their number; two nodes at least, three in four, for an address; two false alarms and a node is out for an hour, also when nodes are chosen anew | `a_node_that_rang_falsely_stays_out_when_nodes_are_chosen_anew`, `a_note_opens_only_with_its_secret_its_side_and_its_number`, `one_node_can_not_lie_about_the_address`, `the_question_reads_three_marks_and_nothing_else` (200,000 broken answers), `a_node_with_two_false_alarms_is_out`, `a_node_that_rings_for_nothing_is_asked_no_more` |
| Someone who asks our lookup client | a filter that refuses all; a port the system picks | `it_answers_nobody` (as a server, where the library ends up by itself) |
| An old message again | numbers on disk before they count; no tickets, no early data; QUIC's own packet numbers | `numbers_only_rise_also_after_a_restart_and_a_backup`, `a_number_that_is_not_on_disk_does_not_count`, `the_opening_message_names_nobody_and_offers_nothing_old`, `a_packet_sent_again_brings_nothing` (each packet twice, then the whole line again; that guard is the library's and can't be taken out) |
| A flood | one look at a table a packet, 16 guests, 32 reads a turn | the 10,000 packets; `a_flood_lets_the_others_have_their_turn`; `a_call_gets_through_a_flood` (30,600 packets at the home's port, 100 echoes in 0.15 s) |
| A false home | the pin in QUIC and in the link inside | `both_keys_are_pinned` |
| A paired device that names somebody else's address | a note may name only the open internet, no port under 1024; eight ports in all, each once | `a_note_names_only_the_open_internet`, `a_call_that_names_one_address_three_times_gets_no_more_words` |
| Another program on the same computer | the pipe takes the one connection made here, then its port is shut | `the_pipe_takes_only_its_own_connection` |
| Several packets in one read | each is looked at alone | `a_buffer_of_many_packets_is_sorted` (20,000 made-up buffers) |

## Crates
Asked for: `quinn` 0.11.12, `mainline` 8.0.1, and `tokio` and `futures-core`, which were in the lock already. `Cargo.lock` gains 26 packages and its format goes from 3 to 4. Licences: MIT, Apache-2.0, BSD-3-Clause, or a choice with one of them; all fine in a GPLv3 program. No new library outside Rust: `js-sys`, now named in `connector/tests/needs.rs`, comes only into a build for a web browser. On the tree before `remote-link` was merged in, both crates passed `cargo check` with 1.88.0, the project's least, and for `x86_64-pc-windows-gnu` with stand-ins for the C compiler and cmake; **nothing was linked or run on Windows**. The crates' outside audits weren't looked up. The sizes of the two programs with and without the crates are **not known yet**.
## Checks
- On f40baee4d: the link's tests 237 passed, 0 failed, 5 ignored; the connector's 2 passed. The merge of `remote-link` first showed two failures, mended in bf9f04f43: `js-sys` wasn't on the list, and the pairing rule's own test wants `near` decided by `near.rs` alone, so the line from away is now refused beside it.
- The lab's rows: the test program of f40baee4d, with this commit's lab script.
## Choices to look at
- **A socket for each device,** not one for all: another device's packets aren't let in at it, and a removed one's port goes with it.
- **Paired again, the tick is off,** though the device keeps its level. "Let in again" doesn't bring the line from away back.
- "Cut them off" cuts off whom it reached before: devices connected now or in the last 10 minutes. A device seen earlier keeps its place on the home network, and since far-road-5 loses the tick.
- If this road's file can't be read or written at a pairing, the pairing stands without this road, and both ends say so.
- The short words set the socket's hop limit and put it back. Each end has one worker thread, so nothing of QUIC's goes out in between; a second thread would need another way.
- The question reads a fourth mark, `3:seqi`: some nodes send an old note though asked for a newer one. The library pings the home's outside address to see whether strangers get in; the recorder counts that as known.
- QUIC ends after 50 s of silence. "2 s without a packet means broken" belongs to taking the line over, in the second half.
## From a hotspot, round a VPN and on the move (far-road-2, 29 Dec 2026)
Branch `far-road-2` from `far-road` at fae229c34. `FAR` stays false, and what follows has two switches more, both off.
- **Many ports (`many.rs`), behind `MANY`, a line of its own, false** (Q223; a test holds it). When the device's port changes, it opens 256 sockets towards the home's one port once its note is out. The home, if its own port is steady, says a word to ports of that one address: 100 a second, 3,500 and 35 s at most, near the named ones first, one search at a time for the whole home, and the same address again only after 60 s. The socket that hears the home goes to QUIC; the others close when the line is there or the call ends. A search ends with a line, a new address, Remove, Cut them off, the tick and sharing off.
- **Round a VPN, behind a tick at home, off** (`Home::go_round`, Q222; its tick is on the page since far-road-3). Only when the lookup nodes see the ordinary way out change its port: a second socket, held to the real network card (`near.rs`), asks them too, and takes over when its port is steady. Only this line's own socket goes that way; the lookup library's stays in the VPN. `Home::round` says what came of it: past the VPN, blocked, no help, no card. Blocked is left alone and looked at again after a minute. `SO_BINDTODEVICE` ran in the lab; **`IP_UNICAST_IF` for Windows was only read: the Windows target isn't on this computer, so it hasn't even been compiled.**
- **A call goes out again** after 12 s without a word from the home, after a new search for its place, under a new number. For the home a second call from the same address is the same call.
- **A line in use is over 2 s after something was sent and no packet came back,** at both ends; a silent line isn't. Then both ends ask for their outside address anew. The home hands a new line to the link only when nothing of the old one is left. `device::call` makes one line: calling again after a break is the caller's loop (the lab's `hold`, the connector, the app's page).

**The lab's rows** (afe5b4265; the hotspot of `tools/road-try/lab2.sh`; the many ports on; 63 rows, no stray in any). **Not on a quiet computer:** up to three at a time, most of them beside a merge check, load up to 53 on 8 CPUs, so the seconds are to be measured again. Seconds and kB (sent and got, IP and UDP headers in) are middle and worst, up to the line.

| Row | A line | Seconds | kB |
|---|---|---|---|
| **`vpn-hotspot`, the case that decides:** a first call from the hotspot, home behind a VPN, the tick on | 5 of 5 | 14.1, 25.4 | 276, 348 |
| A first call from the hotspot (`hotspot`, and the first of `hotspot-again`) | 10 of 10 | 8.9, 24.8 | 198, 309 |
| The second and third call (`hotspot-again`) | 10 of 10 | 6.4, 15.2 | 202, 276 |
| `hotspot-half`: half of the port numbers | 5 of 5 | 10.7, 19.7 | 200, 262 |
| `vpn`: the device's port steady, home behind a VPN, the tick on | 5 of 5 | 18.2, 22.5 | 214, 234 |
| `hotspot-open`: the home's router lets strangers into its own system | **1 of 5** | 16.4 | 246 |
| `hotspot-off`, `vpn-off`, `vpn-blocks` | none, as it must be; nothing searched; `vpn-blocks` says "Blocked" | 40 | |
| `hotspot-moves`: the address changes in a line in use | 15 of 15 moves | 14.2, 46.0 | |
| `hotspot-home`: the home's address changes | 10 of 10 | 11.5, 19.4 | |
| `hotspot-reopen`: the app killed and opened again | 15 of 15 | 6.6, 13.2 | |
| `hotspot-gap`, `-tunnel`: 20 s without network, a new address or the same | **back late:** 18 of 20 before the next one (2 more never broke) | 33 to 34, 65.7 | |
| `vpn-moves`: as `hotspot-moves`, home behind a VPN | 15 of 15 | 8.7, 24.8 | |

- **`hotspot-open`, open:** the device's 256 words reach such a router before the home has spoken to those ports, and it then sends the home's words out by another port. It is the fault of `both-open`; short words from the device would have to pass its own two routers first. Not tried.
- **After a gap, open, cause seen in one row:** the call that begins inside the gap starts the lookup library with nobody to answer, and runs its whole 40 s (one lasted 40.6 s) before the next one works. The mend is in Next.
- **The cost is more than the try's** 84 kB for a first call and 33 kB for a return. A return is no cheaper than a first call here. Which part of it is the library's walks isn't measured.
### New rows for the security table
| Row | Guard | Test |
|---|---|---|
| A paired device that names somebody else's address, with many ports | one address a search, 60 s of rest for each address, also when its search was dropped (`two_addresses_in_turn_each_get_their_rest`), 3,500 words of 48 bytes, 35 s, one search at a time, none on a port under 1024 | `a_search_has_one_address_and_an_end`, `one_search_at_a_time`, `a_search_keeps_to_one_address_and_ends_with_every_press` |
| The switch and the tick | `MANY` false; the tick off until set, kept on disk | `off_until_the_owner_says_yes`, `switched_off_nothing_is_searched`, `the_tick_round_the_vpn_is_off_until_set_and_stays` |
| Somebody else speaks to one of the 256 sockets | only the pair's word, from the home's one address and port | `only_a_word_of_the_homes_hits_and_the_others_close` |
| Others behind the device's mobile address, whom a word reaches by chance | they learn the home's address and port, and get as far as TLS there, which wants a listed key | `both_keys_are_pinned` (as before) |
| An old line beside a new one | the link gets the new one when the old one is gone | `the_old_line_is_gone_before_the_new_one_carries_anything` |

Broken copies (`broken2.py`, on 2a5517b02): of 18 guards taken out one at a time, 15 were caught by their test, and `MANY` set to true no longer compiles its own test. **Two are not shown:** without the wait for the old line, `the_old_line_is_gone_before_the_new_one_carries_anything` passes too, as the old line happened to end first; without the halt in `go_round` the line ends all the same, as starting the pair anew ends the old one. The first run compiled nothing: the copy lacked `firmware/`, which the link tests read. `broken.py` of far-road has the same fault.
Tests on afe5b4265: the link 248 passed, 0 failed, 5 ignored; the connector 2 passed. The app: `cargo check` passes on 2a5517b02. The idle hour (`hotspot-idle`) began at 09:13 UTC and ends about 10:15; its line comes in `idle.log`. `a_call_a_line_and_a_removal` failed once: it gave the home 0.5 s to choose the meeting nodes, which takes about 5 s after its start. It now waits up to 12 s for the same thing.
## The page, the words and the device's end (far-road-3, 29 Dec 2026)
Branch `far-road-3` from `far-road-2` at ae3859002, with `master` 2ed3b7d9f merged in (no conflict). `FAR` and `MANY` stay false. No radio and no real network.
- **The home's page** (`web/remote-ui.js`), only when the app says it has this road: the tick "May connect from away" for each device, off at first; what it lets a device do, that strangers' computers of the lookup network can see both internet addresses, and that sharing must be on and the computer awake. A device paired before: "pair it again at home to use this", no tick. Each refusal ("off", "cut", "no such pair", a full disk) has a sentence that says what to do; it stays beside the tick, which goes back. A road that couldn't start says so.
- **Round a VPN:** the tick is offered when the system sends from a card that isn't a real one while a real one leads out (`near::vpn`). It says what goes round (the connection, and the questions that find the way for it) and that strangers then see the home's own address. For each device the page says what came of it. The many ports have no switch.
- **The device's end** (`app/link/src/reach.rs`, for the connector and the app): the addresses at home first, 1.5 s ahead or until they have all failed. A wrong pin goes on to the next address and doesn't end the attempt. The first computer that shows the pin gets the hello and the other way ends before it has said one, since a second hello ends the first line at home. A stop ends every phase; a call stopped has closed its sockets when it returns.
- **Again by itself:** at once after a line from away that stood for 10 s, else after 3, 5, 10, 30, then every 60 s. After five tries without a line the lookup network is asked every 5 minutes only, since each time costs about 0.2 MB of perhaps mobile data; the home addresses are tried every time. A person's Connect asks at once.
- **What it says:** while it looks, that it does and that it takes about a minute at the most. When it gives up, that from here nobody can tell a computer that is off from sharing off or the tick off. The connector's new message `road` (way, state, most, again, text) is in `tools/radio-connector/design.md`; `radio` with name null carries the same words, so a program without it loses nothing.
- **A pairing whose secret couldn't be kept** says so at both ends. When it was the device's disk, the home forgets the secret too.

**The lab** (`far-lab.sh`, rows `con-*`: the finished connector as the device, the app without its window at home on the pretend radio, paired by a code; a copy with both switches true, built for the lab alone). Two at a time, with another job's idle hour beside them, load about 10 to 16 on 8 CPUs. No stray in any row.

| Row | Result |
|---|---|
| `con-steady`, `con-hotspot` | a line after 5.6 and 18.6 s; tunes, never sends; no packet in the 10 s after its end |
| `con-steady-stop`, 2 runs with the last script | ended 0.7, 4 and 9 s in: over within 0.4 s, no packet in the 10 s after. The next line after 4.1 s, both times |
| `con-hotspot-stop`, 2 runs | the stops as above. **The next line didn't come within 100 s, both times** (below) |
| `con-hotspot-moves` | 3 of 3: noticed after 3.5 s, back after 11.4 to 13.9 s |
| `con-steady-closed`, `con-hotspot-closed`: the app at home closed for 60 s | back by itself 2.5 and 2.8 s after it opened. The rows count as failed: the device heard "The line to the other computer broke", not "The app on the computer at home was closed" |

- The first `con-steady-stop` and `con-hotspot-stop` failed on 1 to 15 packets after the end. The later runs leave out the system's own ICMP answers ("nobody listens here"), and then there are none. That those packets were ICMP is concluded from this, not seen one by one.
- **Open, stopped and called again at a hotspot:** the home's log shows its search, 35 s long and at most one a minute for one address, running for the stopped call while the new ones come and go. The limits are a guard of far-road-2, so nothing was changed here.
- **Open, the home closing:** the server says "closing" and drops the line in the same moment, so the word doesn't get out. The device tries on, as it should. Sharing switched off by hand is told all the same, by the note.
- Seen once in a test: a home that shares again and removes a device in the same second doesn't get the word to it; the device then says that nobody can tell why.

**Tests.** On 090b1cbb9: the link 259 passed, 0 failed, 5 ignored; the connector 2 passed. The page's own tests (remote-ui, home-ui, relink, link): 51 passed, 0 failed. Later commits change only the lab's scripts. The connector's run on the pretend radio, both roads, with the road switched off: **107 right, 2 failed, both in `sound`** ("paired by the code", and no beep heard at 120 ms). A merge check began at 09:56 UTC in the middle of that run; whether that is the cause isn't known until it is run again, and the rows after `sound` haven't run. The whole web folder hasn't been run.
**Broken copies** (`broken.py` of this job, on 70cf56e56): the page's 6 guards were each caught by a test. **The 15 in Rust haven't run,** as a merge check held the computer: `~/.cache/tmp/far-road-3/rest.sh` runs them and the connector's run, about 20 minutes. It needs the build folder of far-road.
**Not covered:** the app's window was compiled (`cargo check`), not opened; Windows was neither compiled nor run; the page wasn't looked at in a browser.
**Choices to look at:** the VPN tick is also shown while it is on and no VPN is seen, so that it can be taken off again; a sentence, not a disabled tick, for a device paired before; the five minutes.
**What will meet `pair-near-2`:** in `remote.rs` the choice of the two doors in `serve` (now written so that master's rule test holds beside the line from away), `address()` (its first half is now `sent_from()`), the `name` step and the end of `pair()`; in `near.rs` the new `vpn` beside `way_out`; in `remote-ui.js` `codeText`; in `remote-ui.test.js` the list of ids.

## After a gap, open routers, a stopped call (far-road-4, 29 Dec 2026)
Branch `far-road-4` from `far-road-3` at dac0bbe7c. `FAR` and `MANY` stay false. No radio and no real network. The rows ran one at a time, most of them beside a merge check (load 8 to 29 on 8 CPUs), on 756203d12 unless a line says otherwise; no stray in any. The last commit of the code, 8622f2884, moves one question from `many.rs` to `device.rs` and mends new tests; its own rows are in Next 1.

| What | Before | Now |
|---|---|---|
| `hotspot-gap`, `-tunnel`: 20 s without network | 33 to 34 s in the middle, 65.7 at worst | 6 of 6 back, 8.1 to 26.3 s, 12.2 in the middle (`hotspot-moves` before: 14.2, 46.0) |
| `hotspot-open` | 1 of 5 | 4 of 4, after 7.4 to 11.0 s |
| `con-hotspot-stop`: stopped three times, then a call | no line in 100 s, twice | a line after 7.2 s, 1 row |
| `con-hotspot-closed`: the app at home closes | "The line to the other computer broke" | "The app on the computer at home was closed", back 5.0 s after it opened, 1 row |
| `hotspot-idle` (afe5b4265): an hour on which nobody says anything | not known | the line held; the device sent 123 kB and got 162 kB, the call included |

- **After a gap** (`device.rs`): when nodes that were asked kept silent for 4 s and then one answers, the lookup library starts anew, once a call, and the call's time counts from there. So such a call may last up to twice as long as a plain one. An empty walk no longer replaces the nodes known before.
- **A stopped call, the real cause:** the home's search was not it. The stopped call had read the home's note and kept its number, but not the address in it; the next one asked only for a newer note, found none, and never opened its many ports. The same would have met any device whose first call failed, until the home's next note, up to an hour later. Now the first question of a call takes the same note again (`Lookup::latest`), for its address only: a last word ("off", "cut") is still taken once. The takeover asked for is in too: a call that names none of the ports named before gets what is left of the running search, with no word and no second more (`Search::take_over`).
- **`hotspot-open`, the cause:** one full word from the device to such a router takes the home's port. The router then gives the home another port, and gives that same one to every later word of the home's, so the whole search is lost (1,109 words in one row, all from one wrong port). Now the device's first words end after three routers, and one more socket asks the home's port for a second: a router that answers "nobody listens here" gets short words only; else full ones follow. **Not known:** how many routers a real phone network has before it changes the port. With more than three, the search works from the second second on, except where the home's router is an open one.
- **What a call costs** (`WALKS=1`, `app/link/lab/walks.py`): on the old code a call made three walks (the library's own, the home's place, the call's place) and left its note, 158.8 kB out and 337.5 in for three calls. With 16 first nodes in place of all known and the watch over the home's place only for a call that lasts, 135.4 and 308.7 for three calls that took longer (one 17.4 s). The library sends a ping with every question: 16 of the 59 kB out and 16 of the 119 kB in of a first call. The 84 kB of the earlier try isn't reached. What would save most is a call that reads the home's note only when its last address stays silent, at the price of some 12 s more when the home's address has changed: not done, a choice to make.
- **The app closing** (`Home::stop`): lines have up to 0.7 s to get the link's last word out. Sharing off waits for nothing.
- **Windows:** the workflow `windows-app` built the app at ae3859002 and dac0bbe7c with success, so the Windows half of `near.rs`, unchanged here, compiles. It has not run.

### New rows for the security table
| Row | Guard | Test |
|---|---|---|
| An old note played again | the same number gives an address only, never a last word; a lower one nothing | `a_note_read_by_a_call_that_ended_still_counts` (the lookup's half) |
| A paired device that calls again and again to be searched for longer | the words and the 35 s stay those of the first search | `another_call_takes_the_search_over_and_gets_no_word_more` |
| The tick round a VPN goes off and the disk is full | the lines past the VPN end all the same | `the_tick_round_goes_off_on_a_full_disk_too` |
| A link that never ends holds the closing app | 0.7 s at most | `a_link_that_never_ends_doesnt_hold_the_app_open` |

The wait for the old line has its test: `the_old_line_is_gone_before_the_new_one_carries_anything` now counts the lines when the new one is handed over. That each new test fails without its guard is not shown yet (`broken.py`, Next 1).
**Tests** on 8622f2884's code, the parts of `far::` this job touched: 28 passed, **1 failed: `nothing_else_opens_a_socket`**. It lists every place that may open or connect a socket, and `many.rs` now has one `.connect(`, on a socket that `gate::socket` made with its `Allowed`: only a connected socket hears "nobody listens here". The test is left as it is. If the reviewer agrees, `"many.rs .connect("` goes into its list, after `"lookup.rs lookup_host"`.

## After the security review's first half (far-road-5, 29 Dec 2026)
Branch `far-road-5` from `far-road-4` at a88d60626. `FAR` and `MANY` stay false. No radio and no real network. The code: dc7a461ef (the library), 1fc981960 (the rest), f174ec5a2 (a race, below).

**The review's mends, read again.** Nine tests came with them. On the code as it was, 7 failed as they should. Two passed: the one with another device's secret, which was meant to, and "paired again while a line stands". The fault behind that second one is real, but only while a call still searches; the test is now written for that, and shown by taking the guard out. The held door's test failed for a reason of its own (the stream was opened and nothing was said on it); mended, it still failed on the old code: 55 s, and no line. One mend was changed: with 40 notes an hour as the limit, a home whose notes fail for 7 minutes would have been silent for most of an hour. Now 6 go out at once, then one every 90 s.

**A new place every day** (UTC; `record.rs`, `Keys::of`). The day's number goes into the keys for the place, the seal and the name in a question. The number of a question is a new random one each time.
- **At midnight** the home leaves its note at the new place, chooses new nodes, and asks the old ones about the old place for 10 more minutes. A line stands on. The lookup library starts anew each day, as it puts a name of its own in every question: first it asks the known nodes for a place that means nothing, then it goes on with nodes that these name. Where they name fewer than 8, the known ones have to do.
- **How wrong a clock may be:** any error under a day is found. The device looks at its own day's place first; within 65 minutes of midnight also at the neighbour's; and at both neighbours when it finds nothing, or a note that is older than 65 minutes or more than 5 minutes ahead of its clock. It then calls at the home's day. Worse than a day, no line: the words for "not found" now end with "And the date and time must be about right on both."
- **What it costs** in the lab (one row each, up to the line): right clock 65 kB out and 143 in, 5.4 s; the device 5 h slow 106 and 209 kB, 8.9 s; 5 h fast 82 and 145 kB, 5.4 s. At home a day costs one more start of the library, one search and one note, and 180 or so more questions after midnight; that wasn't measured in kB.
- **Pairs made before** keep their secret and work once both ends have this version. An old end and a new one don't find each other.
- **What still ties two days:** the home's internet address, to whoever sees it on both (the page says so); a node known from before that happens to lie on the way to the new place; and a home whose clock was ahead and was set back, as its numbers then go on from the last one until the clock has caught up.

**The lookup library** (`app/third-party/mainline/`, MIT): `mainline` 8.0.1 as published, with three changes, 7 lines of code and 4 of comment; `OPENPMR.md` there lists them and gives the `diff`. With the library as published, a node's answer brought 76 packets to 19 addresses in the home's own network, at port 53. Now 0. `Cargo.lock` loses that crate's checksum, as it no longer comes from outside.

**The rest.** "Cut them off" also takes the tick off every device, and the page says so. A backup of the app's files that comes back brings back devices removed since; the manual now says to look at the list. The page tells what strangers can learn, and that round a VPN they see the home's own address beside the VPN's.

**The lab**, one row at a time, load 1 to 7 on 8 CPUs, no stray in any. On 1fc981960 unless it says otherwise.

| Row | Result |
|---|---|
| `steady`, 3 rows; `again`, 1 row of three calls | a line after 5.3 to 5.4 s; `again` 2.8 and 2.5 s for the first two, all three there |
| `hotspot`, 2 rows | 6.2 and 9.6 s |
| `hotspot-moves`, 2 rows | 6 of 6 back: 5.3 to 11.5 s, and once 36.0 (46.0 was the worst before) |
| `hotspot-gap`, 3 rows, one of them on f174ec5a2 | 9 of 9 back after 4.1 to 10.6 s (before: 8.1 to 26.3) |
| `midnight`, `hotspot-midnight`, 1 row each: a line in use over midnight, the app killed 20 s later | the line stood; a new one after 4.2 and 8.1 s |
| `clock-slow`, `clock-fast`, 1 row each: 5 h wrong | 8.9 and 5.4 s |
| `both-open`, 3 rows | **1 of 3** |
| `both-open` on f174ec5a2, 4 rows | 4 of 4, after 5.4 to 10.2 s |
| `hotspot-open` on f174ec5a2, 2 rows | 9.4 and 16.8 s |

- **The race behind `both-open`,** made by the library's fresh start, which takes the home about 2 s more: a device that calls right after the home's start had the home open its second port just before the meeting nodes were chosen. That port then asked one node every 3.3 s instead of all at once, and its note came too late. Now a socket that was opened before there were nodes asks them all as soon as there are.
- Most rows here call at once after the home's start, the harder case. Few rows each: enough to see that nothing broke, not to compare seconds.

**Guards taken out one at a time.** The review's 52 runs and 17 new ones, on a copy of f174ec5a2 with a switch round each guard: `~/.cache/tmp/far-road-5/guards5.py`. 54 of 61 were caught by their test; 8 more were still running at this writing (`all.out` there). Not caught, each with a second wall behind it by reading: 30 to 33 (TLS outside, the link's own key check inside; with both out, 31 with 32 and 15 with 33, the tests fail) and 64 (a note is also tied to its place's key, which is another every day). **Two are open:** 49, "a number that isn't on disk counts": its test takes the whole folder away, so that since the review's mend the reading fails before the writing; it needs a folder that can be read and not written. And 52, "sharing off, the search goes on": why the search ended without that guard isn't known.

**Tests** on f174ec5a2: the road's own (`far::`, `remote::tests::away`, `near::`, the sealed network's one too) 90 passed, 0 failed. The page's: 13 passed. **Not run yet:** the link's other tests, the connector's, and `cargo check` of the app; `after.sh` in the same folder runs them behind the guards and writes `after.out`.

**For the next look, not changed:** when the last tick goes off, the lookup library runs on until sharing goes off or the app closes. It asks no place then, but it still greets its nodes every few minutes, so they see the address.

## Next
1. The two open guards above (49, 52), and the lines of `after.out`.
2. The review's second half: the one-time text of `away-test`, the app's own end, the connector. `FAR` stays false until then, `MANY` until the owner's yes to Q223.
3. `away-test` and this branch change the same files: `home.rs`, `device.rs`, `book.rs`, `remote.rs`, `lookup.rs`.
4. far-road-4's own runs: `~/.cache/tmp/far-road-4/r5.log`, `broken.log` and `rest.log` hold its figures.
5. `reach.rs`: after five tries without a line the lookup network is asked every 5 minutes only. A try in which no node answered (`No::Lookup`) should not count. Not changed.
6. The choice about the cost, above. The Windows half of `near.rs` run on a real VPN. IPv6. The manual, once `FAR` may be true. `cargo audit`.
