"""run.py screen: read the ST7789V panel back over SWD (docs/reports/screen-read.md).

The core is halted and SPI2's registers are left as they are: SCK (PI1), MOSI (PI3) and
data/command (PI8) become GPIO outputs clocked by register writes, the panel select (PD7) goes
through its BSRR, and the reply is sampled from GPIOI's IDR. One read gives both candidate data
lines: PI2 (SPI2's MISO, the panel's SDO if it is wired) and PI3 (the panel's SDA, made an input
for the reply, in case the panel's serial interface returns data on SDA). Every saved register
goes back, is read back and compared, and the core resumes, whatever happened in between.

Guards: no transfer in flight, keyed on what marks one (the fork's Pmr171Dma_Busy and
UiLcdHy28_SpiFinishTransfer): the panel DMA stream (DMA1 stream 4) not enabled, and SPI2 either
off (CR1 SPE clear) or idle (CSTART clear, SR TXC set); the other SPI2 devices deselected; PD7
and PI8 GPIO outputs and PI1, PI3 in their alternate mode, as the firmware sets them. PD7 is not
a guard: the fork takes it low for a whole draw and lets it go only at the draw's end
(UiLcdHy28_LcdSpiFinishTransfer), DMA runs and waits between, so a halt mostly finds it low
(radio-check-16). Found low, it is held low as the firmware left it and never written: the
ST7789V takes a new command (D/C low) with its select held low. Found high, each frame takes it
low and lets it go. A
failed guard resumes the core, waits and halts again, GUARD_TRIES times, then refuses with
nothing written. Every write goes through check_ops: GPIOI BSRR for PI1, PI3, PI8, GPIOD BSRR
for PD7, GPIOI MODER for those three pins only; nothing else is ever written.

Bit-banged over SWD, so slow: RDDID is about 130 register accesses, a pixel about 75. The pixel
read is for small regions (MAX_PIXELS); a whole frame needs another path (the report's Next).
"""

import os
import socket
import struct
import subprocess
import time
import zlib

M32 = 0xFFFFFFFF
DHCSR, S_HALT = 0xE000EDF0, 1 << 17
GPIOB, GPIOD, GPIOG, GPIOI = 0x58020400, 0x58020C00, 0x58021800, 0x58022000
MODER, IDR, ODR, BSRR = 0x00, 0x10, 0x14, 0x18
SPI2, SPI_CR1, SPI_SR, CSTART = 0x40003800, 0x00, 0x14, 1 << 9
SPE, TXC = 1 << 0, 1 << 12                      # CR1 SPE; SR TXC (RM0433 SPI registers)
DMA1, S4CR, S4NDTR, DMA_EN = 0x40020000, 0x70, 0x74, 1   # the panel stream 4 (Pmr171Dma_Init)
SCK, MISO, MOSI, DC, CS = 1, 2, 3, 8, 7          # PI1, PI2, PI3, PI8; PD7
OUR_PINS = (SCK, MOSI, DC)                        # the GPIOI pins this row drives
OTHER_SELECTS = ((GPIOB, 13, "PB13 (BK4819)"), (GPIOG, 3, "PG3 (flash)"),
                 (GPIOD, 6, "PD6"), (GPIOG, 7, "PG7 (touch)"))
STATE_READS = ((GPIOI, MODER), (GPIOI, ODR), (GPIOD, MODER), (GPIOD, ODR), (GPIOB, ODR),
               (GPIOG, ODR), (SPI2, SPI_CR1), (SPI2, SPI_SR), (DMA1, S4CR),
               (DMA1, S4NDTR))
READ_OK = set(b + o for b, o in STATE_READS) | {GPIOI + IDR, DHCSR}
GUARD_TRIES, GUARD_WAIT_S = 5, 0.05
RDDID, CASET, RASET, RAMRD = 0x04, 0x2A, 0x2B, 0x2E
ST7789V_ID = (0x85, 0x85, 0x52)                   # the fork's decoder (run.py lcdlog_lines)
ID_BITS = 32                                      # a dummy clock, 24 bits, 7 spare
PIXEL_BITS, DUMMY_MAX = 24, 8                     # the 18-bit read format: 3 bytes a pixel
MAX_PIXELS = 1024
WIDTH, HEIGHT = 320, 240
CHUNK = 256                                       # register accesses per Tcl script


class Refused(Exception):
    pass


class RunError(Exception):
    pass


def W(a, v):
    return ("w", a, v & M32)


def R(a):
    return ("r", a)


def set_(p):
    return 1 << p


def rst(p):
    return 1 << (p + 16)


def field(moder, pin, mode):
    return moder & ~(3 << 2 * pin) | mode << 2 * pin


def mode_of(moder, pin):
    return moder >> 2 * pin & 3


def read_state(bus):
    v = bus.exec([R(b + o) for b, o in STATE_READS])
    return dict(((b, o), x) for (b, o), x in zip(STATE_READS, v))


def guard(st):
    """None when the bus is free and the pins are the firmware's; else the reason."""
    if st[(DMA1, S4CR)] & DMA_EN:
        return "the panel DMA has a run in flight (DMA1 stream 4 enabled, NDTR %d)" % (
            st[(DMA1, S4NDTR)] & 0xFFFF)
    for port, pin, name in OTHER_SELECTS:
        if not st[(port, ODR)] >> pin & 1:
            return "another SPI2 device is selected (%s low)" % name
    if st[(SPI2, SPI_CR1)] & SPE and st[(SPI2, SPI_CR1)] & CSTART:
        return "SPI2 has a transfer in flight (CR1 CSTART set)"
    if st[(SPI2, SPI_CR1)] & SPE and not st[(SPI2, SPI_SR)] & TXC:
        return "SPI2 is still sending (SR TXC clear)"
    if mode_of(st[(GPIOD, MODER)], CS) != 1 or mode_of(st[(GPIOI, MODER)], DC) != 1:
        return "PD7 or PI8 is not a GPIO output: not the firmware's set-up"
    if mode_of(st[(GPIOI, MODER)], SCK) != 2 or mode_of(st[(GPIOI, MODER)], MOSI) != 2:
        return "PI1 or PI3 is not in its alternate mode: not the firmware's set-up"
    return None


def check_ops(st, ops):
    """Refuse any write but our pins' BSRR bits and MODER fields, any read outside READ_OK."""
    moder = st[(GPIOI, MODER)]
    keep = M32
    for p in OUR_PINS:
        keep &= ~(3 << 2 * p)
    ours = 0
    for p in OUR_PINS:
        ours |= set_(p) | rst(p)
    for op in ops:
        if op[0] == "r" and op[1] in READ_OK:
            continue
        if op[0] == "w":
            a, v = op[1], op[2]
            if a == GPIOI + BSRR and not v & ~ours:
                continue
            if a == GPIOD + BSRR and not v & ~(set_(CS) | rst(CS)):
                continue
            if a == GPIOI + MODER and v & keep == moder & keep:
                continue
        raise Refused("internal: %r: screen writes only PI1, PI3, PI8 and PD7" % (op,))


def byte_ops(b):
    ops = []
    for i in range(7, -1, -1):
        ops += [W(GPIOI + BSRR, (set_(MOSI) if b >> i & 1 else rst(MOSI)) | rst(SCK)),
                W(GPIOI + BSRR, set_(SCK))]
    return ops + [W(GPIOI + BSRR, rst(SCK))]


def held(st):
    """True when the firmware left the panel selected (PD7 low): the frames then never write PD7."""
    return not st[(GPIOD, ODR)] >> CS & 1


def frame_ops(moder, cmd, params=(), nread=0, hold=False):
    """One select-low frame: the command with D/C low, parameters and reply clocks with it high.
    hold: PD7 is already low and stays as the firmware left it, not written."""
    out = moder
    for p in OUR_PINS:
        out = field(out, p, 1)
    ops = [W(GPIOI + BSRR, rst(SCK) | rst(MOSI) | rst(DC)), W(GPIOI + MODER, out)]
    if not hold:
        ops.append(W(GPIOD + BSRR, rst(CS)))
    ops += byte_ops(cmd)
    if params or nread:
        ops.append(W(GPIOI + BSRR, set_(DC)))
    for b in params:
        ops += byte_ops(b)
    if nread:
        ops.append(W(GPIOI + MODER, field(out, MOSI, 0)))     # PI3 an input for the reply
        for _ in range(nread):
            ops += [W(GPIOI + BSRR, set_(SCK)), R(GPIOI + IDR), W(GPIOI + BSRR, rst(SCK))]
    return ops if hold else ops + [W(GPIOD + BSRR, set_(CS))]


def restore_ops(st):
    """The saved levels of PI1, PI3, PI8 and PD7, then GPIOI MODER, then the read-back."""
    odr, bs = st[(GPIOI, ODR)], 0
    for p in OUR_PINS:
        bs |= set_(p) if odr >> p & 1 else rst(p)
    cs = set_(CS) if st[(GPIOD, ODR)] >> CS & 1 else rst(CS)
    return [W(GPIOI + BSRR, bs), W(GPIOD + BSRR, cs), W(GPIOI + MODER, st[(GPIOI, MODER)]),
            R(GPIOI + MODER), R(GPIOI + ODR), R(GPIOD + ODR), R(GPIOD + MODER)]


def restored(st, back):
    mask = 0
    for p in OUR_PINS:
        mask |= 1 << p
    return (back[0] == st[(GPIOI, MODER)] and back[1] & mask == st[(GPIOI, ODR)] & mask
            and back[2] >> CS & 1 == st[(GPIOD, ODR)] >> CS & 1 and back[3] == st[(GPIOD, MODER)])


def window(x0, x1, y0, y1):
    return [(CASET, (x0 >> 8, x0 & 0xFF, x1 >> 8, x1 & 0xFF)),
            (RASET, (y0 >> 8, y0 & 0xFF, y1 >> 8, y1 & 0xFF))]


def plan(kind, region=None):
    """The frames: (command, parameters, reply clocks)."""
    if kind == "probe":
        return [(RDDID, (), ID_BITS)]
    x, y, w, h = region
    fr = [(c, p, 0) for c, p in window(x, x + w - 1, y, y + h - 1)]
    fr.append((RAMRD, (), DUMMY_MAX + PIXEL_BITS * w * h))
    # the whole screen back: the fork sets its window before every draw (ui_lcd_hy28.c,
    # UiLcdHy28_SetActiveWindow then SetCursorA), so this is a tidy end, not a dependency
    return fr + [(c, p, 0) for c, p in window(0, WIDTH - 1, 0, HEIGHT - 1)]


def parse_region(s):
    try:
        x, y, w, h = (int(v, 0) for v in s.split(","))
    except ValueError:
        raise Refused("--region wants x,y,w,h")
    if w < 1 or h < 1 or x < 0 or y < 0 or x + w > WIDTH or y + h > HEIGHT:
        raise Refused("--region %s is not inside the %dx%d screen" % (s, WIDTH, HEIGHT))
    if w * h > MAX_PIXELS:
        raise Refused("--region is %d pixels; this bit-banged read takes at most %d a call"
                      % (w * h, MAX_PIXELS))
    return x, y, w, h


def session(bus, kind, region=None, tries=GUARD_TRIES, wait=time.sleep):
    """Halt, guard, frames, restore, resume. Returns (state, [IDR words per frame], restore ok)."""
    why = None
    for _ in range(tries):
        bus.halt()
        st = read_state(bus)
        why = guard(st)
        if why is None:
            break
        bus.resume()
        wait(GUARD_WAIT_S)
    else:
        raise Refused("%s (%d tries)" % (why, tries))
    out, ok = [], False
    try:
        for cmd, params, nread in plan(kind, region):
            ops = frame_ops(st[(GPIOI, MODER)], cmd, params, nread, held(st))
            check_ops(st, ops)
            out.append(bus.exec(ops))
    finally:
        try:
            rops = restore_ops(st)
            check_ops(st, rops)
            ok = restored(st, bus.exec(rops))
        finally:
            bus.resume()
    return st, out, ok


def bits(words, pin):
    return [w >> pin & 1 for w in words]


def pack(bs, off, n):
    out = []
    for i in range(n):
        v = 0
        for b in bs[off + 8 * i:off + 8 * i + 8]:
            v = v << 1 | b
        out.append(v)
    return out


def id_line(name, bs):
    raw = "".join(str(b) for b in bs)
    if len(set(bs)) == 1:
        return "RDDID on %s: %s, all %d: the line's idle level, the panel does not drive it" % (
            name, raw, bs[0])
    for off in range(3):
        if tuple(pack(bs, off, 3)) == ST7789V_ID:
            return "RDDID on %s: 85 85 52 after %d dummy clock(s): ST7789V, this line reads" % (name, off)
    return "RDDID on %s: %s, no 85 85 52 at offsets 0-2 (%s at 1)" % (
        name, raw, " ".join("%02x" % v for v in pack(bs, 1, 3)))


def low2_score(bs, off, n):
    vals = pack(bs, off, n)
    return sum(1 for v in vals if not v & 3) / float(n) if n else 0.0


def pixels(bs, off, w, h):
    """The 18-bit read format: R, G, B a byte each, six bits at the top; to 8-bit RGB rows."""
    vals, rows = pack(bs, off, 3 * w * h), []
    for r in range(h):
        row = []
        for c in range(w):
            px = vals[3 * (r * w + c):3 * (r * w + c) + 3]
            row.append(tuple(v & 0xFC | v >> 6 for v in px))
        rows.append(row)
    return rows


def png_bytes(w, h, rows):
    raw = b"".join(b"\x00" + bytes(c for px in row for c in px) for row in rows)

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & M32)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))


def tcl_script(ops):
    parts = ["set _r {}"]
    for op in ops:
        if op[0] == "w":
            parts.append("write_memory 0x%08x 32 {0x%08x}" % (op[1], op[2]))
        else:
            parts.append("lappend _r [lindex [read_memory 0x%08x 32 1] 0]" % op[1])
    return "; ".join(parts + ["set _r"])


def parse_tcl(out, want):
    try:
        vals = [int(t, 0) for t in out.split()]
    except ValueError:
        vals = None
    if vals is None or len(vals) != want:
        raise RunError("openocd: %s" % (out.strip()[:120] or "no reply"))
    return vals


class OcdTcl:
    """One openocd with its Tcl port on localhost; closed (and its log recorded) by close()."""

    def __init__(self, exe, cfg, log_path, connect_s=15):
        s = socket.socket()
        s.bind(("127.0.0.1", 0))
        port = s.getsockname()[1]
        s.close()
        if "tcl_port disabled" not in cfg:
            raise RunError("internal: the openocd configuration has no tcl_port line")
        self.argv = [exe] + [("tcl_port %d" % port if c == "tcl_port disabled" else c) for c in cfg] \
            + ["-c", "init"]
        self.log_path, self.sock = log_path, None
        with open(log_path, "w") as log:
            self.p = subprocess.Popen(self.argv, stdin=subprocess.DEVNULL, stdout=log,
                                      stderr=subprocess.STDOUT)
        end = time.monotonic() + connect_s
        while self.sock is None:
            try:
                self.sock = socket.create_connection(("127.0.0.1", port), timeout=1)
            except OSError:
                if self.p.poll() is not None:
                    raise RunError("openocd ended (%d) before its Tcl port opened" % self.p.returncode)
                if time.monotonic() > end:
                    raise RunError("openocd's Tcl port did not open in %d s" % connect_s)
                time.sleep(0.2)
        self.sock.settimeout(30)

    def cmd(self, script):
        self.sock.sendall(script.encode() + b"\x1a")
        buf = b""
        while not buf.endswith(b"\x1a"):
            d = self.sock.recv(65536)
            if not d:
                raise RunError("openocd closed its Tcl link")
            buf += d
        return buf[:-1].decode(errors="replace")

    def exec(self, ops):
        vals = []
        for i in range(0, len(ops), CHUNK):
            part = ops[i:i + CHUNK]
            vals += parse_tcl(self.cmd(tcl_script(part)), sum(1 for o in part if o[0] == "r"))
        return vals

    def halted(self):
        return bool(self.exec([R(DHCSR)])[0] & S_HALT)

    def halt(self):
        self.cmd("halt")
        if not self.halted():
            raise RunError("the core did not halt")

    def resume(self):
        self.cmd("resume")
        if self.halted():
            raise RunError("the core did not resume")

    def close(self):
        """Returns (return code, log text)."""
        try:
            if self.sock:
                try:
                    self.cmd("shutdown")
                except (OSError, RunError):
                    pass
                self.sock.close()
        finally:
            try:
                self.p.wait(10)
            except subprocess.TimeoutExpired:
                self.p.terminate()
                try:
                    self.p.wait(5)
                except subprocess.TimeoutExpired:
                    self.p.kill()
                    self.p.wait(5)
        with open(self.log_path, errors="replace") as f:
            return self.p.returncode, f.read()


def summary(kind, st, out, ok, region=None, dummy=None, png_path=None):
    """The row's lines; writes the PNG for a pixel read."""
    lines = ["state: GPIOI MODER %08x ODR %08x, GPIOD ODR %08x, SPI2 CR1 %08x SR %08x, "
             "DMA1 S4 CR %08x NDTR %d; PD7 %s"
             % (st[(GPIOI, MODER)], st[(GPIOI, ODR)], st[(GPIOD, ODR)], st[(SPI2, SPI_CR1)],
                st[(SPI2, SPI_SR)], st[(DMA1, S4CR)], st[(DMA1, S4NDTR)] & 0xFFFF,
                "low as the firmware left it, held low, not written" if held(st)
                else "high, taken low for each frame")]
    if kind == "probe":
        lines += [id_line("PI2 (MISO)", bits(out[0], MISO)), id_line("PI3 (SDA)", bits(out[0], MOSI))]
    else:
        x, y, w, h = region
        n = 3 * w * h
        for name, pin in (("PI2", MISO), ("PI3", MOSI)):
            bs = bits(out[2], pin)
            if len(set(bs)) == 1:
                lines.append("RAMRD on %s: all %d, the line's idle level" % (name, bs[0]))
                continue
            scores = [low2_score(bs, o, n) for o in range(DUMMY_MAX + 1)]
            off = dummy if dummy is not None else max(range(DUMMY_MAX + 1), key=lambda o: scores[o])
            lines.append("RAMRD on %s: %d dummy clock(s) (%s); bytes with the low two bits 0: %s"
                         % (name, off, "--dummy" if dummy is not None else
                            "the best score; assumes the read's low two bits are 0, not known",
                            " ".join("%d:%.2f" % (o, s) for o, s in enumerate(scores))))
            if png_path:
                p = png_path if name == "PI2" else png_path[:-4] + "-pi3.png"
                with open(p, "wb") as f:
                    f.write(png_bytes(w, h, pixels(bs, off, w, h)))
                lines.append("%dx%d at %d,%d from %s: %s" % (w, h, x, y, name, p))
    lines.append("restore: %s; core resumed" % ("read back as saved" if ok else "DIFFERS from the saved state"))
    return lines
