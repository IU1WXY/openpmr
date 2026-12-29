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
Every test here passes with its guard. That each one **fails without it is not shown yet**: `broken.py` takes out 33 guards one at a time, each text checked to be there once, and hasn't run (a merge check held the computer).

| Row | Guard | Test |
|---|---|---|
| A stranger on the internet | `gate.rs` `judge`: only an address named by a sealed note reaches QUIC; nothing goes out to any other | `ten_thousand_packets_from_strangers_reach_nobody`, `only_the_address_counts_while_the_port_changes`, `sixteen_callers_and_nothing_goes_out_to_a_stranger` |
| Someone at a paired device's address without a key | `quic.rs` `Listed`: only this pair's certificate, ticked | `both_keys_are_pinned` |
| Pairing from away | `remote.rs` `Seat.away`: "pair" refused; never the door that a code opens; the inner key must be the outer one | `the_link_runs_inside_and_pairs_nobody` |
| A removed device, or one cut off | `Remotes::change` and `cut`, `Home::end`: line, question and secret are gone when the press returns; then a last word | `a_call_a_line_and_a_removal`, `a_pairing_hands_the_secret_and_remove_ends_everything`, `cut_off_it_has_to_be_paired_again_at_home` |
| Sharing off | `Home::stop` | `sharing_off_ends_the_line_and_keeps_the_tick` |
| A press that wrote one file of two | at the start, a device not on the list loses its secret | `a_device_that_is_not_on_the_list_loses_its_secret_at_the_start` |
| A device without the tick | it has no task and no socket at home | `without_the_tick_nothing_answers` |
| Whoever runs lookup nodes | sealed notes tied to their number; two nodes at least, three in four, for an address; two false alarms and a node is out | `a_note_opens_only_with_its_secret_its_side_and_its_number`, `one_node_can_not_lie_about_the_address`, `the_question_reads_three_marks_and_nothing_else` (200,000 broken answers), `a_node_with_two_false_alarms_is_out`, `a_node_that_rings_for_nothing_is_asked_no_more` |
| Someone who asks our lookup client | a filter that refuses all; a port the system picks | `it_answers_nobody` (as a server, where the library ends up by itself) |
| An old message again | numbers on disk before they count; no tickets, no early data; QUIC's own packet numbers | `numbers_only_rise_also_after_a_restart_and_a_backup`, `a_number_that_is_not_on_disk_does_not_count`, `the_opening_message_names_nobody_and_offers_nothing_old`, `a_packet_sent_again_brings_nothing` (each packet twice, then the whole line again; that guard is the library's and can't be taken out) |
| A flood | one look at a table a packet, 16 guests, 32 reads a turn | the 10,000 packets; `a_flood_lets_the_others_have_their_turn`; `a_call_gets_through_a_flood` (30,600 packets at the home's port, 100 echoes in 0.15 s) |
| A false home | the pin in QUIC and in the link inside | `both_keys_are_pinned` |
| A paired device that names somebody else's address | a note may name only the open internet, no port under 1024 | `a_note_names_only_the_open_internet` |
| Another program on the same computer | the pipe takes the one connection made here, then its port is shut | `the_pipe_takes_only_its_own_connection` |
| Several packets in one read | each is looked at alone | `a_buffer_of_many_packets_is_sorted` (20,000 made-up buffers) |

## Crates
Asked for: `quinn` 0.11.12, `mainline` 8.0.1, and `tokio` and `futures-core`, which were in the lock already. `Cargo.lock` gains 26 packages and its format goes from 3 to 4. Licences: MIT, Apache-2.0, BSD-3-Clause, or a choice with one of them; all fine in a GPLv3 program. No new library outside Rust: `js-sys`, now named in `connector/tests/needs.rs`, comes only into a build for a web browser. On the tree before `remote-link` was merged in, both crates passed `cargo check` with 1.88.0, the project's least, and for `x86_64-pc-windows-gnu` with stand-ins for the C compiler and cmake; **nothing was linked or run on Windows**. The crates' outside audits weren't looked up. The sizes of the two programs with and without the crates are **not known yet**.
## Checks
- On f40baee4d: the link's tests 237 passed, 0 failed, 5 ignored; the connector's 2 passed. The merge of `remote-link` first showed two failures, mended in bf9f04f43: `js-sys` wasn't on the list, and the pairing rule's own test wants `near` decided by `near.rs` alone, so the line from away is now refused beside it.
- The lab's rows: the test program of f40baee4d, with this commit's lab script. **Not compiled since the wiring: the app itself** (one more argument in `src/commands.rs`).
## Choices to look at
- **A socket for each device,** not one for all: another device's packets aren't let in at it, and a removed one's port goes with it.
- **Paired again, the tick is off,** though the device keeps its level. "Let in again" doesn't bring the line from away back.
- "Cut them off" reaches whom it reached before: devices connected now or in the last 10 minutes. A ticked device seen earlier keeps its secret, as it keeps its place on the home network.
- If this road's file can't be read or written at a pairing, the pairing stands without this road, and nothing says so yet.
- The short words set the socket's hop limit and put it back. Each end has one worker thread, so nothing of QUIC's goes out in between; a second thread would need another way.
- The question reads a fourth mark, `3:seqi`: some nodes send an old note though asked for a newer one. The library pings the home's outside address to see whether strangers get in; the recorder counts that as known.
- QUIC ends after 50 s of silence. "2 s without a packet means broken" belongs to taking the line over, in the second half.
## Next
1. **First,** with no merge check running: `~/.cache/tmp/far-road/after.sh` (itself untested): the app's `cargo check`, the tests, 20 `steady-open` rows on a quiet computer, the 33 broken copies, the sizes. Put the figures here, then delete that folder's `size2-*` and `target*`.
2. The device leaves its call again when no word has come.
3. far-road-2: the words and the page for the tick (`Remotes::away` refuses with "off", "cut" or "no such pair"; a device paired before this needs pairing again); `road.rs` and the connector (the local addresses first, then `device::call`); IPv6; the 2 s and taking the line over; the many ports and round a VPN once the owner has said yes.
4. The security review, with `cargo audit`. `FAR` stays false until then.
