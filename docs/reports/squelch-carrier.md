# squelch-carrier: a strong station that fades no longer shuts the squelch

30 Dec 2026, branch `squelch-carrier`. "Squelch, not FM" at 6, on a radio, listening to a time station 25 to 30 dB over the noise: open 79 % of the time in USB, 14 % in CW and 38 % in digital; LSB and AM were right.

- **How it was found.** The squelch's own numbers were read twice to nine times a second for 20 s in each mode (the 20 blocks of 100 ms it judges by, the noise it has learnt, its answer).
- **Cause.** The noise is learnt in three ways. One of them takes the quietest tenth of a second of an uneven signal: in speech that is the gap between words. A station that fades by more than 6 dB in two seconds is uneven too, and its quietest tenth is still the station. So 34 to 44 dB was learnt as noise where the band had 20 to 27, and the squelch shut on the station itself. A second way, a slow rise of 0.25 dB a second, had the same fault: up to 9 dB in a minute.
- **CW was right.** The test had the dial 700 Hz beside the station, outside a 500 Hz filter. With the dial on the carrier it was open 182 of 182 looks. The test now tunes it so.
- **Mend** (`firmware/rxsql/rxsql.c`): the quietest tenth teaches the noise only when it sounds like noise itself. Its shape, E[x^4] / E[x^2]^2, must be 0.85 of noise's own or more; a carrier has 0.5, with a tone on it about 0.62. On AM's I/Q pair the test is the one that already tells a carrier there.
- **On what the radio recorded.** The blocks of those runs were put through the old and the new rule. Tuned to the station from the start: the old rule shuts for 44 of 209 blocks in USB, 9 of 213 in LSB, 7 of 204 in CW and 10 of 219 in digital; the new rule for none.
- **Tests** (`test_rxsql`, 96,019 checks, 0 failed): a station with a tone half the time, 12 dB down every 7 s and 25 dB for a moment every 23 s, from seven places in its fades, tuned to and come up after the noise, at 2700 and 300 Hz; also run by hand at 500 and 200 Hz. It is never cut, the noise learnt doesn't creep by 0.5 dB, and it shuts within 3 s after the station ends. Each half of the mend undone alone fails: 28 and 14 checks.
- **Not mended, as before:** in a filter about 100 Hz wide, plain noise can open it. A tenth of a second holds too few separate moments there to tell.
- **Left:** the same look on a radio with this in.
