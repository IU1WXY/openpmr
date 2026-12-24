# aprs-better: 1200 baud packet against Dire Wolf (24 Dec 2026)

Running record. Branch `aprs-better`.
- Done: band-pass, root-raised-cosine tone filters and 9 slicers in `firmware/packet/afsk.c`, used by `decrx`; `test_packet` has weak-signal cases (new 90, 63, 73 of 100; without the change 65, 8, 16).
- Next: benches of variants (`make afsk-bench`, wait for no merge check), the Dire Wolf table (`~/Work/decoder-refs/jobs-aprs-better/t`), 30 minutes of noise, M7 cost, changelog.
