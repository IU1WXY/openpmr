#!/usr/bin/env python3
"""What digital signals lose in the line's sound: FT8 recordings and noisy RTTY, read before and after sound.rs's Opus.

    python3 ears.py HOME-TEST WORK [--bits 24000,16000,...] [--kinds 0,1,2,0n,0h10] [--lost 0,1,...] [--files N]

HOME-TEST is the app's test program (its ignored test `sound::tests::through` is the codec, no line). FT8 is read by
ft8_lib's decode_ft8 in ft8_lib's own recordings, RTTY by the radio's decoder (ears.c); both are built in WORK. FT8 "kept" is the
share of the messages read in the recording itself that are still read; RTTY is the share of characters that are right.
A kind is sound.rs's own (0), Opus's audio (1), voip (2) or low delay (3), with n for at most 4 kHz and hN for its effort.
"""
import argparse
import os
import pathlib
import re
import subprocess
import wave

HERE = pathlib.Path(__file__).resolve().parent
FW = HERE.parents[2] / "firmware"
LIB = FW / "third_party/ft8_lib"
FOX = "THE QUICK BROWN FOX JUMPS OVER THE LAZY DOG " * 12
KINDS = ["as the app", "audio", "voip", "low delay"]


def build(work):
    src = [*LIB.glob("ft8/*.c"), *LIB.glob("common/*.c"), *LIB.glob("fft/*.c"), LIB / "demo/decode_ft8.c"]
    src = [s for s in src if s.name != "audio.c"]
    subprocess.run(["cc", "-O2", "-w", "-DHAVE_STPCPY", f"-I{LIB}", *src, *LIB.glob("common/audio.c"), "-lm", "-o", work / "ft8"], check=True)
    subprocess.run(["cc", "-O2", f"-I{FW}/decrx", HERE / "ears.c", FW / "decrx/rttyrx.c", FW / "decrx/cwrx.c", "-lm", "-o", work / "ears"], check=True)


def ft8(work, pcm):
    with wave.open(str(work / "x.wav"), "wb") as w:
        w.setparams((1, 2, 12000, 0, "NONE", ""))
        w.writeframes(pcm)
    out = subprocess.run([work / "ft8", work / "x.wav"], capture_output=True, text=True).stdout
    return {re.split(r"~\s+", x, maxsplit=1)[1].strip() for x in out.splitlines() if "~ " in x}


def rtty(work, pcm):
    out = subprocess.run([work / "ears", "read"], input=pcm, capture_output=True).stdout.decode("latin1")
    row = list(range(len(out) + 1))             # the fewest characters to change, add or drop
    for i, x in enumerate(FOX, 1):
        up, row[0] = row[0], i
        for j, y in enumerate(out, 1):
            up, row[j] = row[j], min(up + (x != y), row[j] + 1, row[j - 1] + 1)
    return max(0.0, 1 - row[-1] / len(FOX))


def main():
    p = argparse.ArgumentParser()
    p.add_argument("test")
    p.add_argument("work", type=pathlib.Path)
    p.add_argument("--bits", default="24000,16000,12000,8000,6000")
    p.add_argument("--kinds", default="0")
    p.add_argument("--lost", default="0")
    p.add_argument("--files", type=int, default=99, help="this many of the FT8 recordings")
    a = p.parse_args()
    a.work.mkdir(exist_ok=True)
    build(a.work)
    airs = []
    for f in sorted([*LIB.glob("test/wav/*.wav"), *LIB.glob("test/wav/20m_busy/*.wav")])[:a.files]:
        with wave.open(str(f)) as w:
            if w.getframerate() == 12000 and w.getnchannels() == 1:
                airs.append(w.readframes(w.getnframes()))
    read = [ft8(a.work, x) for x in airs]
    noisy = {db: [subprocess.run([a.work / "ears", "make", str(db), str(s)], capture_output=True).stdout for s in range(5)] for db in (10, -4, -6)}
    share = {db: sum(rtty(a.work, x) for x in l) / len(l) for db, l in noisy.items()}
    print(f"as it was: FT8 {sum(map(len, read))} messages in {len(airs)} recordings, RTTY " + ", ".join(f"{db} dB {s:.1%}" for db, s in share.items()), flush=True)

    def far(pcm, kind, bits, lost):
        hard = re.search(r"h(\d+)", kind)
        (a.work / "in.raw").write_bytes(pcm)
        r = subprocess.run([a.test, "sound::tests::through", "--exact", "--ignored", "--nocapture"], capture_output=True, text=True,
                           env={**os.environ, "SOUND_IN": str(a.work / "in.raw"), "SOUND_OUT": str(a.work / "out.raw"), "SOUND_BITS": str(bits), "SOUND_KIND": kind[0], "SOUND_BAND": "4" if "n" in kind else "0", "SOUND_HARD": hard[1] if hard else "0", "SOUND_LOST": str(lost)})
        rate = re.search(r"through: (\d+)", r.stderr)
        assert r.returncode == 0 and rate, r.stderr[-300:]
        return (a.work / "out.raw").read_bytes(), int(rate[1])

    for kind in a.kinds.split(","):
        for bits in map(int, a.bits.split(",")):
            for lost in map(int, a.lost.split(",")):
                kept, new, rates = 0, 0, []
                for x, was in zip(airs, read):
                    y, rate = far(x, kind, bits, lost)
                    now = ft8(a.work, y)
                    kept, new = kept + len(now & was), new + len(now - was)
                    rates.append(rate)
                s = {db: sum(rtty(a.work, far(x, kind, bits, lost)[0]) for x in l) / len(l) for db, l in noisy.items()}
                print(f"{KINDS[int(kind[0])] + kind[1:]:12} {bits:6} bit/s asked, {sum(rates) // len(rates):6} used, {lost:2} % lost: FT8 kept {kept} ({kept / max(1, sum(map(len, read))):.1%}), "
                      f"{new} others; RTTY " + ", ".join(f"{db} dB {v:.1%}" for db, v in s.items()), flush=True)


if __name__ == "__main__":
    main()
