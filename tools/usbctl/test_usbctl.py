"""Host tests for tools/usbctl: every row type against a fake radio (CAT and link on one fake port, a fake probe,
a fake clock), the refusals, the failed-unkey path, and CAT rows against tools/catsim (firmware/build/catsim)."""
import io
import os
import struct
import subprocess
import sys

import pytest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import usbctl as U  # noqa: E402

T = U.T
REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
CATSIM = os.path.join(REPO, "firmware", "build", "catsim")


class Clock:
    def __init__(self):
        self.now = 1000.0

    def __call__(self):
        return self.now

    def sleep(self, s):
        self.now += max(0.0, s)


class FakeRadio:
    """CAT and the link on one port, as the firmware glue: a HELLO claims the port until it closes."""

    def __init__(self, clock):
        self.clock = clock
        self.fa, self.fb, self.ma, self.mb, self.vfo_b, self.split, self.step = 7074000, 14074000, 1, 1, 0, 0, 1
        self.settings = {169: [1, 0, 1], 437: [40, 40, 61], 490: [0, 0, 2], 433: [0, 0, 5], 426: [3, 2, 10], 673: [50, 1, 50],
                         878: [50, 40, 70], 313: [1, 1, 25], 567: [0, 0, 10]}
        self.tx, self.src, self.since, self.last_ptt, self.meters, self.next_ts = False, None, 0, 0, False, 0
        self.keyups, self.txl_hz, self.keyed_ms, self.reason, self.trip_at = 0, 0, 0, 0, 0
        self.stuck, self.cat_close_unkeys, self.dial_off, self.cat_last = set(), True, 0, 0.0
        self.out, self.cat_buf, self.link_mode, self.dec = bytearray(), b"", False, U.rx.Decoder()
        self.sent, self.cw_side, self.refuse = [], False, set()
        self.subs, self.gap, self.next_push = {}, None, {}

    # --- TX
    def key(self, src):
        if self.settings[169][0] or self.tx or (self.reason == 2 and self.clock() - self.trip_at < 10):
            return False
        self.tx, self.src, self.since, self.last_ptt = True, src, self.clock(), self.clock()
        self.keyups, self.txl_hz, self.reason = self.keyups + 1, self.fa, 0
        return True

    def unkey(self, src, reason=0):
        if not self.tx or src in self.stuck:
            return False
        self.tx, self.keyed_ms = False, int(round((self.clock() - self.since) * 1000))
        self.reason, self.trip_at = reason, self.clock()
        return True

    def tick(self):
        now = self.clock()
        if self.tx and self.src == "link" and now - self.last_ptt > 1.0 and self.unkey("lapse"):
            self.push(T.PTT_STATE, bytes([0, 3, 0]))
        t = self.settings[437][0]
        if self.tx and t <= 60 and now - self.since >= t and self.unkey("timer", reason=2):
            self.push(T.PTT_STATE, bytes([0, 1, 34]))
        if self.tx and self.meters and self.link_mode and now >= self.next_ts:
            self.next_ts = now + 0.2
            self.push(U.TX_STATE, struct.pack("<BBHHHHHHhHIBB", 0, 3, 0, 0, 0, 5, 0, 110, 300, 13000, self.fa, 5, 0))
        for st, mt in ((U.Stream.METERS, T.METERS), (U.Stream.SPECTRUM, T.SPECTRUM)):   # R9's streams
            quiet = self.gap and self.gap[0] <= now < self.gap[1]
            if self.subs.get(U.Stream.SPECTRUM) and self.subs.get(st) and now >= self.next_push.get(st, 0) and not quiet:
                self.next_push[st] = now + 0.5
                self.push(mt, bytes(32))

    # --- frames
    def push(self, mtype, p, seq=0):
        if self.link_mode:
            self.out += U.frame(mtype, seq, p)

    def cat_reply(self, cmd, d):
        self.out += U.cat_frame(cmd, d)

    def status(self):
        s = bytearray(27)
        s[0], s[1], s[2] = int(self.tx), self.ma, self.mb
        s[3:11] = struct.pack(">II", self.fa, self.fb)
        s[11] = self.vfo_b
        return bytes(s)

    def write(self, data):
        self.clock.now += 0.002
        if self.link_mode or data[:2] == U.rx.SYNC:
            for m, seq, p in self.dec.feed(data, int(self.clock() * 1000)):
                self.sent.append(("link", m, p))
                self.on_link(m, seq, p)
            return
        if self.clock() - self.cat_last >= 0.5:
            self.cat_buf = b""    # a partial frame dropped after 500 ms idle
        self.cat_last = self.clock()
        self.cat_buf += data
        while True:
            i = self.cat_buf.find(U.CAT_SYNC)
            if i < 0 or len(self.cat_buf) < i + 6:
                return
            n = self.cat_buf[i + 4] + 5
            if n < 7:
                self.cat_buf = self.cat_buf[i + 4:]
                continue
            if len(self.cat_buf) < i + n:
                return
            f, self.cat_buf = self.cat_buf[i:i + n], self.cat_buf[i + n:]
            if U.cat_crc(f[4:-2]) == struct.unpack(">H", f[-2:])[0]:
                self.sent.append(("cat", f[5], f[6:-2]))
                self.on_cat(f[5], f[6:-2])

    def on_cat(self, cmd, d):
        if cmd == 0x0B:
            return self.cat_reply(0x0B, self.status())
        if cmd == 0x09:
            self.fa, self.fb = struct.unpack(">II", d)
        elif cmd == 0x0A:
            reads = {d[0]: d[0]} if self.cw_side else U.CAT_READS   # cw_side: a fault, CW-L kept as 3
            self.ma = reads.get(d[0], self.ma)
            self.mb = reads.get(d[1], self.mb)
        elif cmd == 0x1B:
            if d[0] == 2:
                self.fb = self.fa
            else:
                self.vfo_b = d[0]
        elif cmd == 0x1C:
            self.split = int(d[0] != 0)
        elif cmd == 0x28:
            self.step = 1 + d[0] * 24 // 100
        elif cmd in (0x00, 0x07):
            if cmd == 0x00 or d[0] == 0:
                self.key("cat")
            else:
                self.unkey("cat")
            return self.cat_reply(0x07, bytes([0 if cmd == 0 else d[0]]))
        elif cmd == 0x21 and d[0] == 2:
            self.key("tune")
        self.cat_reply(cmd, d)

    def state(self):
        return struct.pack("<IIBBHHB", self.fa, self.fa, U.CAT_TO_LINK.get(self.ma, 6), 0, 2400, 0, self.step)

    def on_link(self, m, seq, p):
        r = lambda mt, pl: self.push(mt, pl, seq)   # noqa: E731
        if m == T.HELLO:
            self.link_mode = True
            r(T.HELLO_ACK, struct.pack("<BBHBBIB", 1, 6, 1024, 1, 0, 0xFFFFFFFF, 0))
        elif m == T.CONTROL:
            r(T.ACCESS, bytes([2, 0]))
        elif m == T.STATE_GET:
            r(T.STATE, self.state())
        elif m == T.STATE_SET:
            off = 1
            for bit, name, fmt in ((1, "rx", "<I"), (2, "tx", "<I"), (4, "mode", "<B"), (8, "f", "<H"), (16, "p", "<H"),
                                   (32, "step", "<B")):
                if p[0] & bit:
                    v = struct.unpack_from(fmt, p, off)[0]
                    off += struct.calcsize(fmt)
                    if name == "rx":
                        self.fa = v
                    elif name == "mode":
                        self.ma = U.CAT_READS.get(U.LINK_TO_CAT.get(v), self.ma)
                    elif name == "step":
                        self.step = min(25, max(1, v))
            r(T.STATE, self.state())
        elif m in (T.SET_GET, T.SET_VALUE):
            store = struct.unpack_from("<H", p)[0] - U.ITEM
            s = self.settings.get(store)
            if s is None:
                return r(T.ERROR, bytes([3, m, seq, 0]))
            if m == T.SET_VALUE:
                if self.tx:
                    return r(T.ERROR, bytes([7, m, seq, 0]))
                v = struct.unpack_from("<i", p, 2)[0]
                if (store, v) in self.refuse or store == 490 and v == 1 and self.settings[433][0] == 0:
                    return r(T.ERROR, bytes([3, m, seq, 0]))   # the TX policy's refusal (txpolicy.c:27-29)
                s[0] = min(s[2], max(s[1], v))
            r(T.SETTING, struct.pack("<HBiiiB", store + U.ITEM, 1, s[0], s[1], s[2], 0))
        elif m == T.SUBSCRIBE:
            self.meters = self.meters or p[0] == U.Stream.METERS
            self.subs[p[0]] = p[1]
            r(T.SUBSCRIBED, p)
        elif m == T.PTT:
            if p[0]:
                was = self.tx
                if self.tx and self.src == "link":
                    self.last_ptt = self.clock()
                elif self.key("link"):
                    r(T.PTT_STATE, bytes([1, 0, 0]))
                elif not was:
                    r(T.PTT_STATE, bytes([0, 1, 50 if self.settings[169][0] else 51]))
            elif self.unkey("link"):
                r(T.PTT_STATE, bytes([0, 0, 0]))
        elif m == T.BYE:
            self.unkey("link")

    def close(self):
        if self.link_mode:
            self.unkey("link")
        elif self.cat_close_unkeys:
            self.unkey("cat")
        self.link_mode, self.meters, self.out, self.cat_buf = False, False, bytearray(), b""
        self.subs = {}
        self.dec = U.rx.Decoder()


class FakePort:
    def __init__(self, radio):
        self.r = radio

    def write(self, data):
        self.r.write(bytes(data))

    def read(self, timeout):
        self.r.tick()
        if not self.r.out:
            self.r.clock.now += max(timeout, 0.001)
            self.r.tick()
        out, self.r.out = bytes(self.r.out), bytearray()
        return out

    def close(self):
        self.r.close()


class FakeProbe:
    def __init__(self, radio):
        self.r = radio

    def read(self, name):
        return {"txrx": int(self.r.tx), "step": 25 - self.r.step, "dial": self.r.fa + self.r.dial_off,
                "split": 0x80 if self.r.split else 0, "mode": 0}[name]

    def txlast(self):
        r = self.r
        w = [0x54584C32, r.keyups, r.txl_hz, r.keyed_ms] + [0] * 11
        w[11] = int(r.tx) | r.reason << 8
        return w


@pytest.fixture
def rig(tmp_path):
    clock = Clock()
    radio = FakeRadio(clock)

    def run(*argv, probe=True):
        out = io.StringIO()
        code = U.main(list(argv) + ["--run", str(tmp_path / "run"), "--port", "fake"],
                      opener=lambda path: FakePort(radio), clock=clock, sleep=clock.sleep, out=out,
                      probe=FakeProbe(radio) if probe else None)
        return code, out.getvalue()
    return radio, run


# --- the allowlists
@pytest.mark.parametrize("cmd,data", [(0x0C, b"\x00"), (0x67, b"\x01"), (0x40, b"\x01"), (0x34, b"\x01"),
                                      (0x54, b"\x01"), (0x55, b"\x01"), (0x64, b"\x02"), (0x2C, b"\x00"),
                                      (0x07, b"\x00"), (0x00, b""), (0x21, b"\x02")])
def test_cat_guard_refuses(cmd, data):
    with pytest.raises(U.Refused):
        U.cat_guard(U.cat_frame(cmd, data), tx=False)


def test_cat_guard_tx_and_unkey():
    assert U.cat_guard(U.cat_frame(0x07, b"\x01"), tx=False) == 0x07
    assert U.cat_guard(U.cat_frame(0x07, b"\x00"), tx=True) == 0x07
    for cmd, data in ((0x0C, b"\x00"), (0x67, b"\x01"), (0x55, b"\x01")):
        with pytest.raises(U.Refused):
            U.cat_guard(U.cat_frame(cmd, data), tx=True)


def test_link_and_rig_guards():
    for m, p in ((T.KEY_SET, b"\x00" * 4), (T.UPDATE_BEGIN, b"\x00" * 8), (T.SET_VALUE, struct.pack("<Hi", U.ITEM + 433, 1)),
                 (T.SET_VALUE, struct.pack("<Hi", U.ITEM + 506, 1)), (T.SET_STEP, b"\x00\x00\x01"), (T.KEY, b"\x00\x00\x00")):
        with pytest.raises(U.Refused):
            U.link_guard(U.frame(m, 1, p), tx=True)
    with pytest.raises(U.Refused):
        U.link_guard(U.frame(T.PTT, 1, b"\x01"), tx=False)
    assert U.link_guard(U.frame(T.PTT, 1, b"\x00"), tx=False) == T.PTT
    with pytest.raises(U.Refused):
        U.rig_guard(["set_powerstat", "0"], tx=True)
    with pytest.raises(U.Refused):
        U.rig_guard(["T", "1"], tx=False)
    with pytest.raises(U.Refused):
        U.raw_guard(U.cat_frame(0x0C, b"\x00")[:-1])
    U.rig_guard(["F", "7074000", "M", "USB", "0", "T", "0"], tx=False)


# --- receive rows on the fake radio
@pytest.mark.parametrize("argv", [["R1", "--points", "4"], ["R2"], ["R3", "--count", "2"], ["R4"], ["R7"], ["R8"],
                                  ["L1", "--count", "6"], ["L2"], ["L3", "--count", "6"], ["L6"],
                                  ["L7", "--count", "20"], ["L8", "--secs", "5"]])
def test_receive_rows_pass(rig, argv):
    radio, run = rig
    code, out = run(*argv, "--paths", "cat,link")
    assert code == 0, out
    assert out.startswith(argv[0] + " pass"), out
    assert radio.keyups == 0
    assert not any(k == "cat" and m in (0x00, 0x0C) or k == "link" and m == T.PTT for k, m, _ in radio.sent)


def test_r2_cw_side_kept_fails(rig):
    radio, run = rig
    radio.cw_side = True
    code, out = run("R2", "--paths", "cat")
    assert code == 1 and "FAIL" in out


@pytest.mark.parametrize("region", [0, 2])
def test_r7_regional_needs_region(rig, region, tmp_path):
    radio, run = rig
    radio.settings[433][0] = region
    code, out = run("R7", "--paths", "link")
    assert code == 0, out
    csv = next((tmp_path / "run").glob("R7-*.csv")).read_text()
    assert ("refused: no region set" in csv) == (region == 0)
    assert radio.settings[490][0] == 0 and radio.settings[433][0] == region
    assert not any(k == "link" and m == T.SET_VALUE and p[:2] == bytes([0xB1, 0x41]) for k, m, p in radio.sent)


def test_r7_refusal_recorded_and_row_goes_on(rig, tmp_path):
    radio, run = rig
    radio.refuse = {(426, 4)}
    code, out = run("R7", "--paths", "link")
    assert code == 1 and "FAIL" in out
    csv = next((tmp_path / "run").glob("R7-*.csv")).read_text()
    assert "auto_tune 567 restored" in csv and radio.settings[426][0] == 3


@pytest.mark.parametrize("gap,code", [(None, 0), ((5.0, 8.0), 1)])
def test_r9_streams(rig, gap, code):
    radio, run = rig
    radio.gap = gap and (radio.clock() + gap[0], radio.clock() + gap[1])
    got, out = run("R9", "--secs", "20", "--paths", "link")
    assert got == code, out
    assert sum(k == "link" and m == T.SUBSCRIBE and p[1] == 0 for k, m, p in radio.sent) == 3   # each unsubscribed


def test_receive_row_mismatch_fails(rig):
    radio, run = rig
    radio.dial_off = 10
    code, out = run("R1", "--points", "2", "--paths", "cat")
    assert code == 1 and "FAIL" in out


def test_not_yet_and_t5(rig):
    _, run = rig
    assert run("R5")[0] == 3
    code, out = run("T5", "--tx")
    assert code == 3 and "refused" in out


# --- TX rows: the refusals
def test_tx_row_needs_tx_flag(rig):
    radio, run = rig
    radio.settings[169][0] = 0
    code, out = run("T2", "--paths", "link")
    assert code == 3 and "--tx" in out
    assert radio.keyups == 0 and not any(m == T.PTT for _, m, _ in radio.sent)


def test_tx_row_needs_probe(rig):
    radio, run = rig
    radio.settings[169][0] = 0
    code, out = run("T2", "--paths", "link", "--tx", probe=False)
    assert code == 3 and "--elf" in out and radio.keyups == 0


def test_tx_row_refuses_timer_off(rig):
    radio, run = rig
    radio.settings[169][0], radio.settings[437][0] = 0, 61
    code, out = run("T2", "--paths", "link", "--tx")
    assert code == 3 and "TX timer" in out and radio.keyups == 0


def test_tx_row_refuses_readback_mismatch(rig):
    radio, run = rig
    radio.settings[169][0], radio.dial_off = 0, 500
    code, out = run("T2", "--paths", "cat", "--tx")
    assert code == 3 and "probe dial" in out and radio.keyups == 0


def test_tx_row_refuses_short_gap(rig):
    radio, run = rig
    assert run("T2", "--paths", "cat", "--tx", "--gap", "5")[0] == 3


# --- TX rows on the fake radio
@pytest.mark.parametrize("path", ["link", "cat"])
def test_t2_keys_and_unkeys(rig, path):
    radio, run = rig
    radio.settings[169][0] = 0
    code, out = run("T2", "--paths", path, "--tx", "--count", "2")
    assert code == 0, out
    assert radio.keyups == 2 and not radio.tx and radio.txl_hz == 7165000


def test_t1_lock_on_nothing_keys(rig):
    radio, run = rig
    code, out = run("T1", "--paths", "cat,link", "--tx", "--count", "2")
    assert code == 0, out
    assert radio.keyups == 0


def test_t1_lock_failed_stops(rig):
    radio, run = rig
    real = radio.key
    radio.settings[169][0] = 1
    radio.key = lambda src: (radio.settings.__setitem__(169, [0, 0, 1]), real(src))[1] if src == "cat" else False
    code, out = run("T1", "--paths", "cat,link", "--tx", "--count", "1")
    assert code == 2 and not radio.tx


def test_failed_unkey_sends_every_path(rig):
    radio, run = rig
    radio.settings[169][0] = 0
    radio.stuck = {"cat"}
    code, out = run("T2", "--paths", "cat", "--tx", "--count", "1")
    assert code == 2 and "STOPPED" in out and "OFF" in out
    assert not radio.tx
    assert any(k == "link" and m == T.PTT and p == b"\x00" for k, m, p in radio.sent)


def test_failed_unkey_everywhere_is_loud(rig, capsys):
    radio, run = rig
    radio.settings[169][0] = 0
    radio.stuck = {"cat", "link", "lapse", "timer"}
    code, out = run("T2", "--paths", "cat", "--tx", "--count", "1")
    assert code == 2 and "CHECK THE RADIO NOW" in out
    assert "!!! STOP" in capsys.readouterr().err


@pytest.mark.parametrize("case,code", [("repeats", 0), ("close", 0), ("cat", 0)])
def test_t3_link_loss(rig, case, code):
    radio, run = rig
    radio.settings[169][0] = 0
    got, out = run("T3", "--paths", "cat,link", "--tx", "--case", case, "--hold", "3")
    assert got == code, out
    assert not radio.tx


def test_t3_cat_close_not_unkeyed_is_recorded(rig):
    radio, run = rig
    radio.settings[169][0], radio.cat_close_unkeys = 0, False
    code, out = run("T3", "--paths", "cat,link", "--tx", "--case", "cat", "--hold", "3")
    assert "NOT by itself" in out and not radio.tx


def test_t4_tx_timer(rig):
    radio, run = rig
    radio.settings[169][0] = 0
    code, out = run("T4", "--paths", "link", "--tx")
    assert code == 0, out
    assert not radio.tx and radio.reason == 2


# --- CAT rows against tools/catsim (the firmware's own CAT code on a pty)
@pytest.fixture
def catsim(tmp_path):
    if not os.access(CATSIM, os.X_OK):
        pytest.skip("firmware/build/catsim not built (make -C firmware build/catsim)")
    p = subprocess.Popen([CATSIM, "60"], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                         stderr=open(tmp_path / "sim.log", "w"), text=True)
    line = p.stdout.readline().split()
    assert line[0] == "PTY"
    yield line[1]
    p.terminate()
    p.wait(timeout=5)


@pytest.mark.parametrize("argv", [["R2"], ["R3", "--count", "2"], ["L2"], ["L6"], ["L7", "--count", "20"],
                                  ["R1", "--points", "3"]])
def test_catsim_cat_rows(catsim, tmp_path, argv):
    out = io.StringIO()
    code = U.main(argv + ["--run", str(tmp_path / "run"), "--port", catsim, "--paths", "cat"], out=out)
    assert code == 0, out.getvalue()


def test_catsim_rig_path(catsim, tmp_path):
    if not U.shutil.which("rigctl"):
        pytest.skip("no rigctl")
    out = io.StringIO()
    code = U.main(["R1", "--points", "2", "--run", str(tmp_path / "run"), "--port", catsim, "--paths", "cat,rig"],
                  out=out)
    assert code == 0, out.getvalue()


# --- the probe: run.py symbol's lines to a field's value, and a failed read stops the row
class _Swd:
    @staticmethod
    def nm_symbol(elf, sym):
        return {"ts": 0x24009000, "df": 0x2400BD00}[sym], 0x800, 0


def _probe(stdout, code=0):
    calls = []

    def run(argv, **kw):
        calls.append(argv)
        return subprocess.CompletedProcess(argv, code, stdout=stdout)
    p = U.Probe.__new__(U.Probe)
    p.elf, p.run, p.swd, p.base = "x.elf", run, _Swd, {}
    p.addr = {"txrx": (0x2400938A, 1), "dial": (0x2400BD38, 4), "step": (0x2400940C, 1)}
    return p, calls


def test_probe_field_from_symbol_lines():
    p, calls = _probe("symbol: ts+0x388 at 0x24009388, 1 words\n+388: 00010000\n")
    assert p.read("txrx") == 1                       # byte 2 of the word at ts+0x388
    assert calls[0][calls[0].index("--offset") + 1] == "0x388" and calls[0][-1] == "1"
    p, _ = _probe("+038: 006d5390\n")
    assert p.read("dial") == 7164816


def test_probe_failed_read_stops():
    p, _ = _probe("openocd: no device\n", code=1)
    with pytest.raises(U.Stop):
        p.read("txrx")
