# SPDX-License-Identifier: GPL-3.0-or-later
"""`pmr171 diag` and `pmr171 restart` against a stand-in radio on a fake clock."""
import struct

import pytest

from pmr171 import cli, diag, fwupdate as fu
from pmr171.oproto import CAP2_DIAG, Decoder, Err, T, decode_payload, encode, frame


class FakeClock:
    def __init__(self):
        self.t = 100.0

    def now(self):
        return self.t

    def sleep(self, s):
        self.t += s


class Radio:
    def __init__(self, clock, caps2=CAP2_DIAG, old=False, keyed=False, usb=True, save_ok=True, restarts=True):
        self.clock, self.caps2, self.old, self.keyed, self.usb = clock, caps2, old, keyed, usb
        self.save_ok, self.restarts = save_ok, restarts
        self.boot, self.away_till, self.out, self.dec, self.log = clock.now() - 500, 0.0, bytearray(), Decoder(), []
        self.control = False

    def words(self, section):
        if section == 0:
            fault = [0xFA17FA17, 0x08031234, 0x08035678, 0x400, 0x40000000, 0x24000010, 3]
            return [0x01000000, int((self.clock.now() - self.boot) * 1000), 2] + fault + [0x44494147] + list(range(22))
        if section == 1:
            return [0x54584C34, 7, 14250000, 3000, 5200, 90, 130, 9, 0x07D007D0, 900, 100, 0x0500, 0x0028001E] + [0] * 9
        return [3 << 16, 4 << 16, 0, 0, 4 | 0 << 8, 1200 | 4094 << 16, 0, 5, 0, 1]

    def open(self):
        if self.clock.now() < self.away_till:
            raise OSError("no such port")
        self.out.clear()
        self.dec = Decoder()
        self.control = False
        return self

    def close(self):
        pass

    def write(self, data):
        for t, seq, p in self.dec.feed(data, int(self.clock.now() * 1000)):
            f = decode_payload(t, p)
            self.log.append((t, f))
            if t == T.HELLO:
                ack = struct.pack("<BBHBBIB", 1, 6, 1024, 6, 0, 0, 0) + b"\x03dev"
                self.out += frame(T.HELLO_ACK, seq, ack + (struct.pack("<I", self.caps2) if self.caps2 else b""))
            elif t == T.CONTROL:
                self.control = bool(f["want"])
                self.out += encode(T.ACCESS, 0, {"access": 2 if self.control else 0, "reason": 1})
            elif t == T.DIAG_GET and not self.old:
                if f["section"] == 3 and self.keyed:
                    self.error(Err.BUSY, t, seq)
                    continue
                data = bytes(range(32)) if f["section"] == 3 else struct.pack(f"<{len(self.words(f['section']))}I", *self.words(f["section"]))
                self.out += encode(T.DIAG, seq, {"section": f["section"], "arg": f["arg"], "data": data})
            elif t == T.RESTART and not self.old:
                if not self.control:
                    self.error(Err.LISTEN_ONLY, t, seq)
                elif not self.usb:
                    self.error(Err.LINK_REFUSED, t, seq)
                elif self.keyed:
                    self.error(Err.BUSY, t, seq)
                else:
                    how = 2 if f["how"] == 0 and not self.save_ok else f["how"]
                    self.out += encode(T.RESTART, seq, {"how": how})
                    if how != 2 and self.restarts:
                        self.boot = self.away_till = self.clock.now() + 3
            else:
                self.error(Err.UNKNOWN_TYPE, t, seq)

    def error(self, code, t, seq):
        self.out += encode(T.ERROR, 0, {"code": code, "about_type": t, "about_seq": seq, "detail": 0})

    def read(self, timeout):
        if self.clock.now() < self.away_till and not self.out:
            raise OSError("port gone")
        if not self.out:
            self.clock.sleep(timeout)
        d = bytes(self.out)
        self.out.clear()
        return d


def make(**k):
    clock = FakeClock()
    r = Radio(clock, **k)
    said = []
    return r, fu.Updater(r.open, said.append, clock), said


def test_diag_reads_with_no_control():
    r, u, _ = make()
    d = diag.read(u)
    assert T.CONTROL not in [t for t, _ in r.log]
    assert d[0]["uptime_ms"] == 500000 and d[0]["faulted_starts"] == 2 and d[0]["fault_pc"] == 0x08031234
    assert d[1]["keyups"] == 7 and d[1]["tx_hz"] == 14250000 and d[2]["slots_used"] == 1200 and d[2]["slots_total"] == 4094
    text = "\n".join(diag.lines(d))
    assert "HardFault" in text and "page 10: valid" in text and "page 11: erased" in text


def test_diag_words_a_newer_radio_adds_are_kept():
    d = diag.name_words(2, struct.pack("<12I", *range(12)))
    assert d["more"] == [10, 11]
    assert "more" not in diag.name_words(2, struct.pack("<10I", *range(10)))
    assert diag.name_words(2, struct.pack("<4I", 1, 2, 3, 4))["init"] == 1     # an older radio's shorter section


def test_sector_hash_and_its_refusal():
    r, u, _ = make()
    assert diag.sector_hash(u, 14) == bytes(range(32)).hex()
    r.keyed = True
    with pytest.raises(fu.UpdateError, match="transmitting"):
        diag.sector_hash(u, 14)


@pytest.mark.parametrize("k", [{"caps2": 0, "old": True}, {"caps2": 0}])
def test_an_old_radio_is_named_not_asked(k):
    r, u, _ = make(**k)
    with pytest.raises(fu.UpdateError, match="doesn't have"):
        diag.read(u)
    assert T.DIAG_GET not in [t for t, _ in r.log]


def test_restart_sees_the_radio_come_back():
    r, u, said = make()
    up = diag.restart(u)
    assert up < 60000 and (T.RESTART, {"how": 0}) in r.log
    assert any("saved" in s for s in said)


def test_restart_without_the_save():
    r, u, said = make()
    diag.restart(u, save=False)
    assert (T.RESTART, {"how": 1}) in r.log and any("not saved" in s for s in said)


def test_restart_that_never_happens_is_not_called_done():
    r, u, _ = make(restarts=False)
    with pytest.raises(fu.UpdateError, match="didn't restart"):
        diag.restart(u)


@pytest.mark.parametrize("k, words", [({"keyed": True}, "transmitting"), ({"usb": False}, "USB cable"), ({"save_ok": False}, "not saved")])
def test_restart_refused(k, words):
    r, u, _ = make(**k)
    boot = r.boot
    with pytest.raises(fu.UpdateError, match=words):
        diag.restart(u)
    assert r.boot == boot


def test_the_commands(monkeypatch, capsys):
    r, u, _ = make()
    monkeypatch.setattr(cli, "_fw_updater", lambda a: u)
    assert cli.main(["diag"]) == 0
    assert "uptime" in capsys.readouterr().out
    assert cli.main(["diag", "--sector", "14", "--sector", "0"]) == 0
    out = capsys.readouterr().out
    assert "sector 14: " + bytes(range(32)).hex() in out and "sector 0: " in out
    assert cli.main(["restart", "--no-save"]) == 0
    r.keyed = True
    assert cli.main(["restart"]) == 1
