# The direct line from away, first half, switched off (far-road)
29 Dec 2026. Branch `far-road` from `remote-link` at 8f7e08a6c. The design is `docs/reports/own-road.md` on the branch `own-road`. No radio, no firmware build, no packet to the real lookup network: tests on loopback and in a sealed lab only.
## What stands
- `app/link/src/far/`: the notes and their keys (`record.rs`), what is kept on disk (`book.rs`), the lookup client (`lookup.rs`), the question to one node (`question.rs`), the wrapper in front of QUIC (`gate.rs`), QUIC with both keys pinned (`quic.rs`), the pipe into the link as it is (`pipe.rs`), one socket (`port.rs`), the home's end (`home.rs`) and the device's (`device.rs`).
- **Off.** `FAR` is false; a test fails if it is true. Every socket of the road needs an `Allowed`, which only `allowed()` makes, and it gives none while `FAR` is false; a test counts the places that open a socket. In the lab the home's part as everybody gets it, sharing on and a device ticked for away, sent 0 packets and 0 bytes in 20 s (row `off`). A stray packet sent on purpose was counted (row `stray`).
- **In the lab** (`app/link/lab/far-lab.sh`; both ends our own program, 40 lookup nodes of the library's own, 20 ms and 0.5 % loss each way at each router):

| Row | A line, 25 of 25 echoes back, no stray | Seconds |
|---|---|---|
| `steady`: both routers keep a port and drop strangers | 1 of 1 | 5.4 |
| `again`: three calls in a row | 3 of 3 | 5.4, 3.5, 3.4 |
| `steady-open`: the home's router lets strangers' packets into its own system, the device speaks first | **20 of 20** | 7.0 to 10.7, middle 10.5 |
| `steady-open-late`: the same, the device silent for 9 s, so the home speaks first | **20 of 20** | 9.1 to 14.4 |
| `again-open`: three calls behind that router | 3 of 3 | 10.4, 7.4, 8.9 |
| `away-open`: the device's router is the open one | 1 of 1 | 5.4 |
| `both-open`: both are | **0 of 1** | none in 40 |

- **The open fault is settled** as the brief proposed: after 4 s without a line the home takes a second socket, speaks from it first, and its note names the new port. The device asks the nodes that hold the home's note every half second, so it hears of it. `both-open` still fails, with the reason reasoned and not measured: whichever end speaks first, the other's router gives its port away. How many routers do this isn't known.
## The security table: guard and test
That each test fails without its guard is **not shown yet**: the run that takes out 19 guards one at a time is written and hasn't run.

| Row | Guard | Test |
|---|---|---|
| A stranger on the internet | `gate.rs` `judge`: only an address named by a sealed note reaches QUIC; nothing goes out to any other | `ten_thousand_packets_from_strangers_reach_nobody`, `only_the_address_counts_while_the_port_changes`, `sixteen_callers_and_nothing_goes_out_to_a_stranger` |
| Someone at a paired device's address without a key | `quic.rs` `Listed`: only this pair's certificate, not cut, ticked | `both_keys_are_pinned` |
| Pairing from away | `remote.rs` `Seat.away`: "pair" refused; the inner key must be the outer one | `the_link_runs_inside_and_pairs_nobody` |
| A removed device | `Home::end`: line, socket, question and secret are gone when it returns; then a last word | `a_call_a_line_and_a_removal` |
| A device without the tick | it has no task and no socket at home | `without_the_tick_nothing_answers` |
| Whoever runs lookup nodes | sealed notes tied to their number; two nodes at least, three in four, for an address; two false alarms and a node is out | `a_note_opens_only_with_its_secret_its_side_and_its_number`, `one_node_can_not_lie_about_the_address`, `the_question_reads_three_marks_and_nothing_else` (200,000 broken answers); **the false alarms have no test yet** |
| Someone who asks our lookup client | a filter that refuses all; a port the system picks | `it_answers_nobody` (as a server, where the library ends up by itself) |
| An old message again | numbers on disk before they count; no tickets, no early data | `numbers_only_rise_also_after_a_restart_and_a_backup`, `a_number_that_is_not_on_disk_does_not_count`, `the_opening_message_names_nobody_and_offers_nothing_old` |
| A flood | one look at a table a packet, 16 guests, 32 reads a turn | the 10,000 packets, the friend's let through in every round; **a flood during a call isn't tested** |
| A false home | the pin in QUIC and in the link inside | `both_keys_are_pinned` |
| A paired device that names somebody else's address | a note may name only the open internet, no port under 1024 | `a_note_names_only_the_open_internet` |
| Another program on the same computer | the pipe takes the one connection made here, then its port is shut | `the_pipe_takes_only_its_own_connection` |
| Several packets in one read | each is looked at alone | `a_buffer_of_many_packets_is_sorted` (20,000 made-up buffers) |

## Crates
Asked for: `quinn` 0.11.12, `mainline` 8.0.1, and `tokio` and `futures-core`, which were in the lock already. `Cargo.lock` gains 26 packages and its format goes from 3 to 4. Licences: MIT, Apache-2.0, BSD-3-Clause, or a choice with one of them; all fine in a GPLv3 program. No new library outside Rust. The highest Rust any new one asks for is 1.85; both crates pass `cargo check` with 1.88.0, the project's least. Windows: `cargo check` for `x86_64-pc-windows-gnu` passes for the link and the connector with stand-ins for the C compiler and cmake, so the types are right; **nothing was linked or run on Windows**. The crates' outside audits weren't looked up.

The sizes of the two programs with and without the crates are **not known yet**: the builds were stopped for a merge check.
## Checks
- The crate's tests of this road: 23 passed, 0 failed, 1 ignored (the lab's program), on the working tree before the lab's trace, the slower walks and the device's watch on the home's note went in. **They have not run on a commit**, nor have the link's other tests or the connector's since the change in `remote.rs`.
- The lab's runs above are from the tree that became 2a5fe4630, but for `off`, `stray` and `steady`, which ran just before its last change (the watch on the home's note).
- `cargo check` with 1.88.0 and for Windows: on the tree before `remote-link` was merged in.
- **The merge of `remote-link` at 7b7af60b8 has not been compiled.** 3 files in conflict (`Cargo.lock`, `link/Cargo.toml`, `remote.rs`), both sides kept. A line from away is never "near" (`serve`), and takes the door that no code opens.
## Choices to look at
- **A socket for each device,** not one for all: another device's packets aren't let in at it, and a removed one's port goes with it. The cost is one more port in use for each ticked device.
- The question reads a fourth mark, `3:seqi`: some nodes send an old note though asked for a newer one, and would ring every time.
- QUIC ends after 50 s of silence, with a word every 15 s. "2 s without a packet means broken" belongs to taking the line over, so it is left for the second half.
- Notes go out and are found by the library alone. That is one more walk than the design's own `put`; how long it takes in the real network is not known, the lab's nodes all answer at once.
- `remote.rs`: `provider`, `Pin`, `Own::parts` and `unhex` opened to the crate, `Server::from_away`, `Seat.away` and its two checks, and the start of the home's end, which does nothing while `FAR` is false. If saving the key's file or the book fails there, sharing goes on without this road, and nothing says so yet.
- The library sends its own node a ping at the home's outside address, to see whether strangers get in. The recorder counts that as known.
## Next (far-road-2, and what this half leaves)
1. **First:** compile the head, run the tests of the link and the connector, a few lab rows, the 19 broken copies, and the two sizes; mend what they find and put the figures here. Then hand each device its secret at pairing (`book::Pair::new`), the tick "May connect from away" (`Home::away`), Remove and "Cut them off" (`Home::end`), sharing off (`Home::stop`). Until then nothing fills `remote-far.json`.
2. `road.rs`: the local addresses first, then `device::call`; the words. The connector too.
3. Tests for two false alarms, a flood in a call, a QUIC packet sent again.
4. `both-open`; IPv6; the 2 s and taking the line over; the many ports and round a VPN once the owner has said yes.
5. The security review, with `cargo audit`. `FAR` stays false until then.
