# decoder-noise: the text decoders stay quiet when there is no signal

Running record. The brief names `rtty.c` and `psk.c`; the receive decoders are `firmware/decrx/rttyrx.c`, `pskrx.c` and `cwrx.c`.

## RTTY: what opened it, and the mend
- The squelch asks only whether one tone is over the other on average. Any carrier, FT8 signal or crash on one tone does that.
- The mend: each character is laid beside the waveform a clean one has, its edges too (tones change only where bits do). What is left over is about 0.03 clean, 0.25 at the weakest that is read, 0.45 of band sound. Characters wait until a run of them fits (`station()`), then all of that run are printed.

## Next
PSK31, CW, Olivia and NAVTEX beside fldigi; then ARM syntax, CHANGELOG, hidden-settings, draft pull request.
