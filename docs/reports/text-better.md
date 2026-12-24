# text-better: the text decoders' gaps to fldigi closed

Briefs `cw-psk-fix` and `text-better-2` to `-5`, 24 Dec 2026; the gaps are measured in `decoder-compare-text.md` (branch `dec-cmp-text`). Computer only: nothing here ran on the radio. SNR in 2500 Hz. Older tables are in this file's history (e619a483f, e953fb496).

## CW: a strong signal was blanked
- Cause: the crash blanker's mean level stood still while it blanked. Now, after 8 ms in a row, it looks at what it holds back: a quarter of the energy within about 100 Hz of the pitch is a station, and it lets go; anything else stays blanked, 104 ms at most.
- Share right at 5, 10, 15, 20, 25, 30, 40 dB: before .980 .983 1.000 .974 .159 .146 .215; now .980 .983 1.000 .990 1.000 1.000 1.000. Noise as before.

## The other three: before, now, fldigi
50 % / 90 % of characters right, dB. fldigi's are the comparison report's, taken with other text and noise, so good to about 0.5 dB beside ours. They may also be too low: see Next.

| mode | before | now | fldigi, squelch off | fldigi as installed |
|---|---|---|---|---|
| RTTY 45 | -8.1 / -4.6 | -11.1 / -7.7 | -10.5 / -6.8 | -7.0 / -6.1 |
| NAVTEX | -7.1 / -5.3 | -9.5 / -7.3 | -7.8 / -5.8 | -8.0 / -6.6 |
| PSK31 | -9.7 / -6.2 | -16.4 / -13.3 | -15.1 / -12.4 | -12.7 / -11.3 |

Characters on noise, two runs of 10 minutes, before and now: CW 144+131, 144+131; RTTY 0+0, 0+0; PSK31 5+16, 1+0; NAVTEX 0+3, 0+0.

(The PSK31 and RTTY figures of this table are from before the changes below; not run again.)

## Round 5 (brief `text-better-5`): the last review's findings
Figures on 203622a41, the final code, two seeds a cell, the review's own scenes; "master" is 996497c34, "round 4" is b839831ce.

1. **Words read twice.** Cause: the search measures where the symbols fall, and its correction for the decoder's filter was turned the wrong way, 45 degrees out. A station read at the right place could look like another one, and was read again from the start. Put right in 710620d55. An over that has ended is also not gone back to past its end (cacd35e4f), and the margin is wider (ab899b1a6). Now 0 words twice or out of order in 14,960 overs (PSK31, 63 and 125, 0 to 15 Hz off, +10 and 0 dB, alone and in pairs .1 to 3 s apart) and in 6,605 words with transmissions, modes, dial and speeds at random. Round 4: 2 to 9 in 120 overs.
2. **The dial.** The quick turn's loss came with 59e2d7797, the slow tuning loop (master's follows in .4 s, that one in about 3 s): 0 letters lost on the commit before it, 22 on it. Later the search also pulled the tuning back to where the line had been. Now a second, quick loop follows a clear signal, the search leaves a station alone that the loops hold, and a small step neither flushes nor drops (cacd35e4f). A step of over 50 Hz, past the AFC's reach, is another station: its last letters come out and the decoder starts afresh (ab899b1a6).

| letters lost a run of 24 words (extra ones) | master | round 4 | now |
|---|---|---|---|
| PSK31 +10 dB, 20 steps of 1 Hz, .3 s apart | 0 (.8) | 25 (2.4) | 0 (.3) |
| 8 steps of 1 Hz, 1 s apart, +10 dB; 0 dB | 0 (.6); 0 (.5) | 4.4 (4.2); 4.8 (4.4) | 0 (.4); 0 (.4) |
| one step of 5 Hz | 1.1 (.9) | 1.8 (1.4) | 0 (.3) |
| 3 steps of 10 Hz, .7 s apart | 10.3 (1.3) | 7.8 (1.2) | 8.4 (.6) |
| RIT, 20 Hz at once (the glue doesn't see it) | 4.1 (1.9) | 1.9 (1.3) | 1.8 (.6) |
| RTTY, 10 steps of 1 Hz, .5 s apart, +10 dB; 0 dB | 0 (.2); .5 (.5) | .8 (1.9); 1.0 (2.6) | 0 (.4); 0 (.9) |

3. **The weak answer.** The strong station's size was kept, so the weak one's idling read as blanks. Size and timing are forgotten when the wait is over. A character that begins within 4 bits of a signal's start is noise's. The tests' noise limit is back at 1.5.

Characters that are nobody's (letters lost), two overs of 40 letters, 1.0, 1.5, 2.2, 2.7 s apart:

| first, second | master | now |
|---|---|---|
| PSK31 +30, +30 dB | 1.0 1.1 1.0 1.1 | .2 .1 .1 .2 |
| PSK31 0, 0 dB | 1.0 1.0 .9 1.1 | 1.0 1.0 1.1 1.0 |
| PSK31 +20, 0 dB | 1.1 .9 .9 1.1 (.35 .03 0 0) | .7 .7 .7 .6 (.04 .01 0 0) |
| PSK31 +20, -5 dB | .9 .9 .9 .8 (5.6 4.5 5.3 5.1) | 1.0 .9 1.1 .9 (.3 .03 0 0) |
| PSK63, PSK125 +30, +30 dB | 1.3 1.3 1.3 1.5 | .4 .4 .6 .3 |
| RTTY +30, +30 dB | 0 0 0 0 | .4 .4 .7 .6 |
| RTTY 0, 0 dB | 1.1 1.0 1.0 1.1 (.4 .3 .4 .4) | 1.1 1.2 1.1 1.1 (.1 .1 .1 .1) |
| RTTY +20, 0 dB | .6 .4 .5 .6 (.3 .2 .3 .3) | .8 .8 .8 .8 (0 .1 0 0) |

RTTY on strong signals still prints about half a character a gap more than master.
## First letters
- Lost an over with 16, 32 and 64 idle bits, the worst of 0, 8 and 15 Hz off. PSK31 at +10 dB .01 0 0 (master .53 0 0), at 0 dB .01 0 0 (.65 .03 0), at -8 dB .32 .15 .04 (15.7 15.1 13.9).
- PSK63 at +13, +3, -5 dB: .03 .01 0, .04 0 0, .24 .10 .10. PSK125 at +16, +6, -2 dB: .01 0 0, .06 0 0, .27 .18 .08. Master at the weakest: 13.6 to 14.3.
- The decoder goes back 2.6 s, not 3.6 (ab447537d): the more noise it read first, the more letters it lost.
## Share of 160 letters right
| | master | round 3 | now |
|---|---|---|---|
| PSK31 deep fading -4, -2 dB | .261 .380 | .696 .755 | .696 .756 |
| PSK31 steady -16, -14, -11 dB | .013 .049 .266 | .263 .739 .958 | .210 .713 .964 |
| RTTY 45 fading -4, 0 dB | .230 .422 | .489 .649 | .476 .649 |
| RTTY 45 steady -10, -8 dB | .151 .542 | .698 .904 | .698 .904 |
| PSK63 fading -1, +1; steady -13, -11 dB | .260 .404; .009 .042 | not run | .612 .722; .195 .680 |
| PSK125 fading +2, +4; steady -10, -8 dB | .285 .413; .016 .054 | not run | .550 .623; .201 .691 |
| RTTY 50 fading -3, +1; 75 -2, +2; 100 0, +4 dB | .271 .456; .327 .498; .418 .566 | not run | .539 .675; .578 .704; .647 .770 |
| RTTY 50 steady -10, -8; 75 -8, -6; 100 -7, -5 dB | .151 .536; .536 .814; .706 .885 | not run | .707 .907; .907 .983; .961 .993 |

- PSK31 at -16 dB has gone from .263 to .210 over two rounds (spread .02 a seed): too weak to read either way.
- An hour of noise: PSK31, 63, 125 28, 63, 105 characters (master 72, 125, 307); RTTY 45, 75, 100 none (master none).
- With transmissions, modes, dial and speeds at random, 2,949 of 6,605 words right, master 3,209: text that waits a second is dropped when the mode is left.
## Tests, on 203622a41
- `test_textrx`, `test_textglue`, `test_decrx`: 0 failures. ARM syntax check 0 errors. Fuzz: 1,200 PSK and 600 RTTY rounds, none out of order or twice. New: words twice or out of order in every pair of overs and in 300 single ones; the dial, 8 ways; a station heard for a moment before the dial or the mode moved; dips.
- Mutations, 26, by a count that works (`~/.cache/tmp/text-better-5/mut.py`; `mut2.py` is not used any more): 17 caught.
- Nine not caught, no scene tried gets worse: an unclear character at an over's end (.03 an over); RTTY's back level at 2.2; the drop leaving the old place; the search's timing turned back (the wider margin covers it); an ended over gone back to; `held` after a big step; a small dial step that keeps what is in doubt (PSK, RTTY) or the place to go back to.
- RTTY's back level at 2.2 for 2.6 reads better: .493 for .474 in fading at -4 dB, the same between overs except +20 then -5 dB (.35 letters lost for .60, 1.8 nobody's for 1.3). Not changed: no review asked for it.
## Cost
- State: PSK31 13,212 bytes, RTTY 2,096. Longest block, counted by emulation on the review's files: PSK125 7,135 instructions (round 4: 4,994 at the most), PSK31 4,994, RTTY 4,883: 9 to 26 us of the block's 667. A flush while the decoder catches up, at a transmission or a dial step of over 50 Hz: 56,614, 71 to 202 us. Not measured on the radio.
## Next
1. One more short review: the quick loop, the far dial step, the drop that starts afresh.
2. The firmware build (queued), then try all four decoders on the radio.
3. fldigi on the same files (brief `text-cmp-fldigi`): `~/.cache/tmp/text-cmp-fldigi/all.sh` still runs, on e246ea5be; `ours.sh 203622a41` there gives this code's side.
4. RTTY has no AFC: 20 Hz off, .53 right at -8 dB against .89 on frequency.
