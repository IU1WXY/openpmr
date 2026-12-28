"""tools/swd/usbshare.py: a program at the radio's port and readers of its memory beside it, against a stand-in radio on a
pseudo-terminal; the openocd of tools/swd/usb-bin; usbwhich.py. No USB device, serial port or probe is opened."""
import os
import random
import struct
import subprocess
import sys
import threading
import time

import pytest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from test_run import Rig, app, symbol_rig  # noqa: E402
from test_usbpeek import M, Radio, T, rx  # noqa: E402

import usbshare as S  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
SHIM = os.path.join(HERE, "usb-bin", "openocd")
CFG = ["-f", "interface/stlink.cfg", "-c", "set DUAL_BANK 1", "-f", "target/stm32h7x.cfg", "-c", "gdb_port disabled",
       "-c", "tcl_port disabled", "-c", "telnet_port disabled", "-c", "init"]


class Busy(Radio):
    """The stand-in radio with a program's own traffic: STATE_GET answered, a push (0x7E) all the time, bytes of CAT echoed."""
    push = True

    def answer(self, t, p):
        if t == T.STATE_GET:
            return T.STATE, b"\x11" * 14
        if t == M.PEEK and self.peek and any(struct.unpack_from("<H", p, i + 4)[0] % 4 or struct.unpack_from("<I", p, i)[0] % 4
                                             for i in range(0, len(p), 6)):
            out = b""
            for i in range(0, len(p), 6):
                a, n = struct.unpack_from("<IH", p, i)
                out += p[i:i + 6] + bytes(struct.pack("<I", self.word(x & ~3))[x & 3] for x in range(a, a + n))
            return M.PEEK_DATA, out
        return super().answer(t, p)

    def serve(self):
        import select
        cut, n = S.Splitter(), 0
        while not self.stop:
            got = select.select([self.master], [], [], 0.01)[0]
            if self.push and any(t == T.HELLO for t, _ in self.got):
                n += 1
                os.write(self.master, rx.frame(0x7E, n & 0xFF, struct.pack("<I", n) + b"\xC3\x5A" * 5))
            for b, f in cut.feed(os.read(self.master, 4096) if got else b"", time.monotonic()):
                if f is None:
                    self.got.append(("raw", b))
                    os.write(self.master, b)
                    continue
                self.got.append((f[0], f[2]))
                a, q = self.answer(f[0], f[2])
                if a == T.ERROR:
                    q = q[:2] + bytes((f[1],)) + q[3:]
                if a is not None:
                    data = rx.frame(a, f[1], q)
                    k = random.randrange(len(data))
                    os.write(self.master, data[:k])              # in two parts, as USB packets come
                    time.sleep(0.001)
                    os.write(self.master, data[k:])


class Loop(threading.Thread):
    """A Share turned in a thread of the test's own"""

    def __init__(self, share):
        super().__init__(daemon=True)
        self.s, self.end, self.err = share, False, None

    def run(self):
        try:
            while not self.end:
                self.s.serve(self.s.step(0.02))
        except S.Lost as e:
            self.err = e


@pytest.fixture
def shared(tmp_path, monkeypatch):
    rig, made = Rig(tmp_path), []
    rig.mem["words"].update({"0x%08x" % (0x24001000 + 4 * i): 0x01020304 * (i + 1) & 0xFFFFFFFF for i in range(600)})

    def make(kind=Busy, **kw):
        r = kind(rig, app(100), **kw)
        s = S.Share(r.path, str(tmp_path))
        t = Loop(s)
        made.append((r, s, t))
        t.start()
        monkeypatch.setenv("OPENPMR_TEST_SHARE", s.sock)
        return r, s, t
    make.rig = rig
    yield make
    for r, s, t in made:
        t.end = True
        t.join(5)
        s.close()
        r.close()


def ocd(share, *cmds, **kw):
    return subprocess.run([sys.executable, SHIM] + CFG + [x for c in cmds for x in ("-c", c)] + ["-c", "shutdown"],
                          env=dict(os.environ, OPENPMR_SHARE=share), capture_output=True, text=True, timeout=60, **kw)


def program(path):
    import io
    port = S.U.RadioPort(path)
    link = S.U.Link(port, io.StringIO())
    return port, link


def test_splitter_gives_back_every_byte_and_every_frame():
    rnd = random.Random(7)
    for _ in range(200):
        want, stream = [], b""
        for _ in range(rnd.randrange(1, 12)):
            k = rnd.randrange(4)
            if k == 0:
                p = bytes(rnd.randrange(256) for _ in range(rnd.randrange(60)))
                stream += rx.frame(T.STATE, 5, p)
                want.append(p)
            elif k == 1:                                          # a CAT frame with a link frame's start in it
                d = b"\xC3\x5A\x04\x00" + bytes(rnd.randrange(256) for _ in range(rnd.randrange(20)))
                stream += b"\xA5" * 4 + bytes([len(d)]) + d
            elif k == 2:
                stream += rnd.choice((b"\xC3", b"\xA5", b"\x00\xA5\xA5", b"\xC3\x5A\xFF\xFF", b"abc"))
            else:
                bad = bytearray(rx.frame(T.STATE, 1, b"1234"))
                bad[-1] ^= 1
                stream += bad
        cut, out, i = S.Splitter(), [], 0
        while i < len(stream):
            n = rnd.randrange(1, 9)
            out += cut.feed(stream[i:i + n], 1.0)
            i += n
        out += cut.feed(b"", 9.0) + cut.feed(b"", 9.0)
        assert b"".join(b for b, _ in out) == stream
        frames = [f[2] for _, f in out if f]
        assert all(p in frames for p in want) or b"\xA5\xA5" in stream    # a stray sync byte may take a frame into the raw part


def test_reads_beside_a_program_disturb_nothing(shared):
    r, s, _ = shared()
    port, link = program(s.tty)
    ack = rx.hello(link, control=False)
    assert ack["max_payload"] == 1024
    outs, stop = [], threading.Event()

    def read():
        while not stop.is_set():
            outs.append(ocd(s.sock, "mdw 0x24001000 600", "mdb 0x24001003 5"))
    th = threading.Thread(target=read)
    th.start()
    for _ in range(60):
        assert link.request(T.STATE_GET, b"", {T.STATE}, 2.0)
        link.pump(0.02)
    stop.set()
    th.join(60)
    seen = [struct.unpack_from("<I", p)[0] for t, _, p in link.inbox if t == 0x7E and p[4:] == b"\xC3\x5A" * 5]
    assert seen == list(range(seen[0], seen[0] + len(seen))) and len(seen) > 50      # not one push lost or out of order
    assert not [t for t, _, _ in link.inbox if t in (M.PEEK_DATA, M.DIAG, T.ERROR)]  # and nothing of the reader's
    assert len(outs) > 1
    for p in outs:
        assert p.returncode == 0, p.stdout + p.stderr
        got = p.stdout.splitlines()
        assert len(got) == 76 and got[0].startswith("0x24001000: 01020304 02040608 ") and got[74].startswith("0x24001940: ")
        assert got[75] == "0x24001003: 01 08 06 04 02 "
    assert [t for t, _ in r.got].count(T.HELLO) == 1                                 # the readers used the program's session
    port.close()


def test_a_program_that_closes_its_port_closes_the_radios(shared):
    r, s, _ = shared()
    port, link = program(s.tty)
    rx.hello(link, control=False)
    first = s.radio
    port.close()
    end = time.monotonic() + 5
    while s.radio is first and time.monotonic() < end:
        time.sleep(0.02)
    assert s.radio is not first and s.ack is None
    assert ocd(s.sock, "mdw 0x24001000").stdout == "0x24001000: 01020304 \n"        # the readers' own session now
    assert [t for t, _ in r.got].count(T.HELLO) == 2
    port, link = program(s.tty)                                                      # and the program can come again
    assert rx.hello(link, control=False)["max_payload"] == 1024
    port.close()


def test_cat_bytes_pass_unchanged(shared):
    r, s, _ = shared()
    r.push = False
    port, _ = program(s.tty)
    frame = b"\xA5" * 4 + bytes([9]) + b"\xC3\x5A\x04\x00\x01\x02\x03\x04\x05"
    port.write(frame)
    back, end = b"", time.monotonic() + 3
    while len(back) < len(frame) and time.monotonic() < end:
        back += port.read(0.1)
    assert back == frame
    port.close()


@pytest.mark.parametrize("cmd", ["halt", "mww 0x24001000 1", "reset run", "flash erase_sector 0 1 1", "mdw 0x24001001", "reset",
                                 "echo [mww 0x24001000 1]", "for {set i 0} {$i < 3} {incr i} {mdw 0x24001000; halt}", "exit",
                                 "dump_image x 0x24001000 4"])
def test_the_shim_reads_nothing_when_one_command_is_no_read(shared, cmd):
    r, s, _ = shared()
    p = ocd(s.sock, "mdw 0x24001000", cmd)
    assert p.returncode == 1 and "over USB" in p.stdout and "0x24001000: " not in p.stdout
    assert M.PEEK not in [t for t, _ in r.got]


def test_the_shim_takes_the_rotas_loop(shared):
    _, s, _ = shared()
    p = ocd(s.sock, "for {set i 0} {$i < 3} {incr i} {echo [mdw 0x24001000 2]; echo [mdw 0x24001008 1]; sleep 5}")
    assert p.returncode == 0 and p.stdout == "0x24001000: 01020304 02040608 \n0x24001008: 0306090c \n" * 3


def test_a_refused_place_is_said(shared):
    _, s, _ = shared(refuse={0x24001000: 2})
    p = ocd(s.sock, "mdw 0x24001000")
    assert p.returncode == 1 and "never read over USB" in p.stdout


def test_an_image_without_peek_is_said(shared):
    _, s, _ = shared(peek=False, caps2=1)
    p = ocd(s.sock, "mdw 0x24001000")
    assert p.returncode == 1 and "not in this build" in p.stdout


def test_a_reader_can_only_read(shared):
    r, s, _ = shared()
    link = M.ShareLink(M.usbctl(), s.sock)
    for t in (T.PTT, T.CONTROL, T.SET_VALUE, T.KEY, 0xD2, 0xB8):
        with pytest.raises(S.U.LinkLost, match="isn't a read"):
            link.request(t, b"\x01", {t})
    link.close()
    assert not [x for x in r.got if x[0] in (T.PTT, T.CONTROL, T.SET_VALUE, T.KEY, 0xD2, 0xB8)]


def test_a_test_reads_no_other_share(shared, monkeypatch):
    _, s, _ = shared()
    monkeypatch.setenv("OPENPMR_TEST_SHARE", "/another")
    with pytest.raises(rx.Refused):
        M.Session(s.sock)


def test_the_radio_gone_ends_the_share(shared):
    r, s, t = shared()
    port, link = program(s.tty)
    rx.hello(link, control=False)
    r.stop = True
    r.th.join(2)
    os.close(r.master)
    t.join(5)
    assert isinstance(t.err, S.Lost)
    r.master = os.open("/dev/null", os.O_RDWR)                                       # the fixture closes it again
    port.close()


def test_run_row_by_the_share_prints_the_probes_lines(shared):
    rig = shared.rig
    elf = symbol_rig(rig)
    args = ("symbol", elf, "--sym", "ts", "--words", "200")
    probe = rig.run(*args)
    _, s, _ = shared()
    rig.env["OPENPMR_TEST_SHARE"] = s.sock
    usb = rig.run(*args, "--usb", "--port", s.sock)
    assert probe.returncode == usb.returncode == 0, probe.stdout + usb.stdout
    keep = lambda p: [x for x in p.stdout.splitlines()[1:] if not x.startswith("record: ")]  # noqa: E731
    assert keep(usb) == keep(probe)


def test_run_gives_the_program_its_port_and_the_readers_the_socket(shared, tmp_path):
    r = Busy(shared.rig, app(100))
    prog = tmp_path / "prog.sh"
    prog.write_text('test "$PORT" = "$OPENPMR_PORT" && test -c "$PORT" && test -S "$OPENPMR_SHARE" || exit 9\n'
                    'export OPENPMR_TEST_SHARE="$OPENPMR_SHARE"\nopenocd -c init -c "mdw 0x24001000" -c shutdown || exit 8\nexit 5\n')
    try:
        p = subprocess.run([sys.executable, os.path.join(HERE, "usbshare.py"), "run", "--port", r.path, "--", "bash", str(prog)],
                           capture_output=True, text=True, timeout=60)
        assert (p.returncode, p.stdout) == (5, "0x24001000: 01020304 \n"), p.stderr
        p = subprocess.run([sys.executable, os.path.join(HERE, "usbshare.py"), "run", "--port", r.path, "--", "/nothing/here"],
                           capture_output=True, text=True, timeout=60)
        assert p.returncode == 2
        p = subprocess.run([sys.executable, os.path.join(HERE, "usbshare.py"), "run", "--port", r.path, "true"],
                           capture_output=True, text=True, timeout=60)
        assert p.returncode == 2 and "--" in p.stderr                                # never the default port by a slip
    finally:
        r.close()


def test_which_names_the_radios_image(shared, tmp_path):
    rig = shared.rig
    elf = symbol_rig(rig)
    r = Radio(rig, app(100), peek=False, caps2=1)
    other = Radio(rig, app(100, b"\x02"), peek=False, caps2=1)
    try:
        cmd = [sys.executable, os.path.join(HERE, "usbwhich.py"), "--port"]
        p = subprocess.run(cmd + [r.path, elf], capture_output=True, text=True, timeout=60)
        assert (p.returncode, p.stdout.strip()) == (0, elf), p.stderr
        p = subprocess.run(cmd + [other.path, elf], capture_output=True, text=True, timeout=60)
        assert p.returncode == 3 and "none of the 1" in p.stdout
    finally:
        r.close()
        other.close()
