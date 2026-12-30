# key-click: the stock's key click, in ours too

Base bb0c37ced, code e7b99afb6. Read from the stock V3.7.2 image without running it (`tools/stock-ana.sh`); nothing was heard on a radio.

## The stock
- **Which presses.** One place handles every key taken (`0x08057038`), and it plays the beep (`0x08034c74`) before the key acts, whatever the key does there, nothing included. A short press counts as the key is let go, a hold once at its long time while still held. That covers the panel's keys, the knob's press, POWER, the hand mic's keys (they join the same key map) and a USB keyboard's or mouse's. The knob's turns and the PTT don't pass it: no click. It has no double press and no repeats there. A dialog that reads the keys in a loop of its own (`0x08056378`) is silent.
- **Sound.** 30 ticks of the sound interrupt, which are 20 ms at 32 samples a tick and 48 kHz. The pitch is a setting: 1500 Hz as it comes, 500 to 3000. The strength is ((KEY-VOLUME - 1)² / 4 + 3) / 400 of full scale, and 0 turns it off. It starts at the tone's zero and stops wherever it is, with no fall.
- **Where.** Added to the left side only (the speaker), after the volume in the samples and after a mute or closed squelch has cleared them: it is heard then too. The right side (handset, headphones) and the copy passed on in receive don't have it. Which of that copy's two readers is USB and which Bluetooth was not traced. The codec's speaker volume acts on it, so SVOL 0 silences it.
- **While sending, CW too.** Only the receive sound's last stage plays it, and its time runs on regardless: a key pressed while sending makes no sound, then or after.
- **CAT.** The only command found that plays it is 0x51, when it writes a KEY-VOLUME above 0. No command found presses a key.
- A second beep of 3,000 ticks (2 s) belongs to a timed exchange at `0x0803b73c`, not to a key. What it is for was not traced.
- The same tick counts the key's hold: 1,500 are 1.0 s, where `docs/hardware-reference.md` has "likely 1 ms" a tick and the stock's manual about 2 s. A radio with the stock would settle it.

## Ours
- `firmware/keys/keyclick.[ch]` is the rule, `pmr171_keyclick_glue.c` the sound; asked for in `Pmr171Keys_Scan`, where every key passes. Same length, strengths and side as the stock; one click for a short press, a hold or a double press.
- Different on purpose: a 2 ms rise and fall, so no pop; no click for a key no screen takes, nor for a held key's repeats; a click cut by a send is dropped. An app's key makes none (the stock's CAT presses no key); a USB keyboard's front keys do, its typed letters don't.
- It is added to the codec's own copy at the very end, after the decoders, the recorder, the app's sound and USB have had theirs. UHSDR's beep was mixed before the app and USB, on both sides, and was lost under a mute.
- Key beep: a new value makes its gain and is heard at once. The default was 10 already; the pitch's was 1000 Hz and is now the stock's 1500. A stored pitch stays, and the range stays 200 to 3000.
- The mix is in the one receive processor both images and every mode use (not the convolution one, which isn't built). It counts samples, 960 at 48 kHz; UHSDR's timer was right too, 30 ticks at 1500 a second.
- The Koch and CW practice tones play at the key beep's strength, so a new value now reaches them at once too.

## Tests
On e7b99afb6: `test_keyclick` (new) 99 checks, `test_kbdask` (the real key scan) 121, none failed. The flash cost is not known until the build; it and later runs go in the pull request.

## What a radio must show
1. Key beep 10: one click for each key, tapped and held, from the speaker; none at 0 or while sending. 2. No pop at 20. 3. With FM's squelch closed it is still heard. 4. None in the app's sound or a USB recording.
