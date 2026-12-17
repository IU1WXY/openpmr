"""Host tests for link.py and steptable.py: a fake radio on a pseudo-terminal answers the link, no radio needed.
LINK_PY in the environment runs the link tests against another copy of link.py (to check an old one fails)."""

import importlib.util
import os
import subprocess
import sys
import threading
import time
import tty

import pytest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "pmr171"))
from pmr171 import oproto as o  # noqa: E402

LINK_PY = os.environ.get("LINK_PY", os.path.join(HERE, "link.py"))
spec = importlib.util.spec_from_file_location("pmr171_steptable", os.path.join(HERE, "steptable.py"))
st = importlib.util.module_from_spec(spec)
spec.loader.exec_module(st)


class FakeRadio:
    """Answers HELLO with HELLO_ACK; each PTT on goes to on_ptt(n, seconds since the first, reply);
    a PTT off gets PTT_STATE off, reason 0. at(seconds, frames) sends frames that long after the first PTT on."""

    def __init__(self, on_ptt=None):
        self.master, self.slave = os.openpty()
        tty.setraw(self.slave)
        self.port = os.ttyname(self.slave)
        self.on_ptt, self.seq, self.got, self.timed = on_ptt, 0, [], []
        self.t_first = None
        self.stop = threading.Event()
        self.th = threading.Thread(target=self.loop, daemon=True)
        self.th.start()

    def frame(self, t, fields=None):
        self.seq = (self.seq + 1) & 0xFF
        return o.encode(t, self.seq, fields)

    def ptt_state(self, on, reason=0, txcheck=0):
        return self.frame(o.T.PTT_STATE, {"on": on, "reason": reason, "txcheck": txcheck})

    def reply(self, *frames):
        os.write(self.master, b"".join(frames))     # one write: the frames reach the link in one read

    def at(self, secs, *frames):
        self.timed.append((secs, b"".join(frames)))

    def loop(self):
        import select
        dec = o.Decoder()
        while not self.stop.is_set():
            if self.t_first is not None:
                for item in [x for x in self.timed if time.monotonic() - self.t_first >= x[0]]:
                    self.timed.remove(item)
                    os.write(self.master, item[1])
            r, _, _ = select.select([self.master], [], [], 0.01)
            if not r:
                continue
            try:
                data = os.read(self.master, 4096)
            except OSError:
                continue
            for t, _, p in dec.feed(data, int(time.monotonic() * 1000)):
                f = o.decode_payload(t, p)
                self.got.append((time.monotonic(), t, f))
                if t == o.T.HELLO:
                    self.reply(self.frame(o.T.HELLO_ACK, {"major": 1, "minor": 6, "max_payload": 1024, "model": 1,
                                                          "variant": 0, "caps": 0, "access": 0}))
                elif t == o.T.PTT and f["on"]:
                    if self.t_first is None:
                        self.t_first = time.monotonic()
                    n = sum(1 for g in self.got if g[1] == o.T.PTT and g[2]["on"])
                    if self.on_ptt:
                        self.on_ptt(n, time.monotonic() - self.t_first, self)
                elif t == o.T.PTT:
                    self.reply(self.ptt_state(0, 0, 0))

    def ptt_ons(self):
        return sum(1 for g in self.got if g[1] == o.T.PTT and g[2]["on"])

    def close(self):
        self.stop.set()
        self.th.join(2)
        os.close(self.master)
        os.close(self.slave)


@pytest.fixture
def radio():
    made = []

    def make(on_ptt=None):
        made.append(FakeRadio(on_ptt))
        return made[-1]
    yield make
    for r in made:
        r.close()


def run_link(port, *args, timeout=20):
    env = dict(os.environ, LINK_PORT=port)
    t = time.monotonic()
    r = subprocess.run([sys.executable, LINK_PY] + [str(a) for a in args], env=env, capture_output=True, text=True,
                       timeout=timeout, stdin=subprocess.DEVNULL)
    return r.returncode, r.stdout + r.stderr, time.monotonic() - t


def keyed_first(n, dt, rd):
    if n == 1:
        rd.reply(rd.ptt_state(1))


def test_hold_keyed_prints_every_state(radio):
    rd = radio(keyed_first)
    code, out, took = run_link(rd.port, "ptt", 1.0)
    assert code == 0, out
    assert "PTT_STATE on reason 0 (as asked) txcheck 0 at +0." in out
    assert "PTT off after 1." in out
    assert "PTT_STATE off reason 0 (as asked)" in out          # the answer to the closing PTT off is printed
    assert rd.ptt_ons() >= 4                                    # repeats every 250 ms


def test_refusal_at_once_ends_hold(radio):
    rd = radio(lambda n, dt, r: r.reply(r.ptt_state(0, 1, 51)) if n == 1 else None)
    code, out, took = run_link(rd.port, "ptt", 5.0)
    assert code == 3, out
    assert "PTT_STATE off reason 1 (refused by the TX check) txcheck 51 at +0." in out
    assert "radio reports PTT off: reason 1 (refused by the TX check) txcheck 51" in out
    assert "no key-up" in out
    assert took < 2.5 and rd.ptt_ons() == 1


def test_off_inside_first_half_second_after_on(radio):
    def f(n, dt, rd):
        if n == 1:
            rd.reply(rd.ptt_state(1))
            rd.at(0.3, rd.ptt_state(0, 1, 17))
    rd = radio(f)
    code, out, took = run_link(rd.port, "ptt", 5.0)
    assert code == 3, out
    assert "radio reports PTT off: reason 1 (refused by the TX check) txcheck 17 at 0." in out
    assert took < 2.5


def test_on_and_off_in_one_read_no_hang(radio):
    rd = radio(lambda n, dt, r: r.reply(r.ptt_state(1), r.ptt_state(0, 1, 51)) if n == 1 else None)
    code, out, took = run_link(rd.port, "ptt", 6.0)
    assert code == 3, out
    assert out.index("PTT_STATE on") < out.index("PTT_STATE off reason 1")
    assert took < 3.0                                           # not the whole 6 s hold


def test_trip_later_ends_hold(radio):
    def f(n, dt, rd):
        if n == 1:
            rd.reply(rd.ptt_state(1))
            rd.at(1.5, rd.ptt_state(0, 1, 47))
    rd = radio(f)
    code, out, took = run_link(rd.port, "ptt", 10.0)
    assert code == 3, out
    assert "radio reports PTT off: reason 1 (refused by the TX check) txcheck 47 at 1." in out
    assert "no key-up" not in out
    assert took < 4.5


def test_no_reply_says_so(radio):
    rd = radio(None)
    code, out, took = run_link(rd.port, "ptt", 1.0)
    assert code == 4, out
    assert "no PTT_STATE answered the PTT request" in out


# steptable.py


def setup_table(monkeypatch, tmp_path, ptt_result, keyups_after):
    monkeypatch.setenv("GAP_S", "0")
    monkeypatch.setenv("STEPTABLE_LOG", str(tmp_path / "steptable.log"))
    reads = iter([dict(keyups=41, t_un=30), dict(keyups=keyups_after, tx_hz=7165000, keyed_ms=4900, fwd=1.0,
                                                 rev=0.1, swr=1.5, step=19, flags=0, t_key=30, t_peak=33, t_un=31)])
    monkeypatch.setattr(st, "txlast", lambda elf: next(reads))

    def link(*args):
        if args[0] == "step":
            return 0, "hello ack: model 1 variant 0 access 1\nstate: {'rx_hz': 7165000, 'tx_hz': 7165000, " \
                      "'mode': 5, 'power_step': 19}\n"
        return ptt_result
    monkeypatch.setattr(st, "link", link)


def test_table_refusal_logged_whole(monkeypatch, tmp_path):
    out = ("hello ack: model 1 variant 0 access 1\nPTT on 5.0 s at 16:59:05.100 UTC\n"
           "PTT_STATE off reason 1 (refused by the TX check) txcheck 51 at +0.010 s, 16:59:05.110 UTC\n"
           "radio reports PTT off: reason 1 (refused by the TX check) txcheck 51 at 0.011 s: hold ended, no key-up\n")
    setup_table(monkeypatch, tmp_path, (3, out), 41)
    with pytest.raises(SystemExit) as e:
        st.main(["steptable.py", "7165000", "19"])
    assert e.value.code == 3
    log = (tmp_path / "steptable.log").read_text()
    for line in out.splitlines():
        assert "  | " + line in log
    assert "step 19: link.py ptt exit 3, its output:" in log
    assert "step 19: the PTT request got NO key-up (radio reports PTT off: reason 1" in log
    assert "no new key-up read" in log


def test_table_keyed_record(monkeypatch, tmp_path):
    out = ("PTT on 5.0 s at 17:00:00.000 UTC\nPTT_STATE on reason 0 (as asked) txcheck 0 at +0.012 s, 17:00:00.012 UTC\n"
           "PTT off after 5.0 s (keyed at 0.012 s)\n")
    setup_table(monkeypatch, tmp_path, (0, out), 42)
    st.main(["steptable.py", "7165000", "19"])
    log = (tmp_path / "steptable.log").read_text()
    assert "  | PTT_STATE on reason 0 (as asked)" in log and "NO key-up" not in log
    assert "step 19: keyed 4900 ms" in log and log.rstrip().endswith("band done")


def test_table_link_hang_logged(monkeypatch, tmp_path):
    def hang(*a, **k):
        raise subprocess.TimeoutExpired(a[0], 60, output=b"PTT on 5.0 s at 17:00:00.000 UTC\n", stderr=None)
    monkeypatch.setattr(st.subprocess, "run", hang)
    code, out = st.link("ptt", 5)
    assert code is None and "PTT on 5.0 s" in out and "did not end within 60 s" in out
    st.log = open(tmp_path / "l.log", "a")
    monkeypatch.setattr(st, "link", lambda *a: (code, out))
    assert st.ptt_record(19, 5) is False
    st.log.close()
    log = (tmp_path / "l.log").read_text()
    assert "link.py ptt stopped" in log and "got NO key-up (link.py did not end within 60 s" in log


def test_table_with_real_link(radio, monkeypatch, tmp_path):
    rd = radio(lambda n, dt, r: r.reply(r.ptt_state(1), r.ptt_state(0, 1, 51)) if n == 1 else None)
    monkeypatch.setenv("LINK_PORT", rd.port)
    st.log = open(tmp_path / "r.log", "a")
    assert st.ptt_record(19, 3) is True                         # keyed, then tripped: a key-up was reported
    st.log.close()
    log = (tmp_path / "r.log").read_text()
    assert "link.py ptt exit 3" in log and "  | radio reports PTT off: reason 1" in log
