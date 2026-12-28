#!/usr/bin/env python3
"""The radio's USB port shared: a program that holds the link, and reads of the radio's memory beside it, as the ST-Link
gave them. A development image alone answers such reads (PEEK, docs/protocol.md; PMR171_DEV_PEEK=1).

usbshare.py run [--port /dev/ttyACM0] -- CMD ARGS...
  CMD runs with PORT and OPENPMR_PORT set to a pseudo-terminal that stands for the radio's port, OPENPMR_SHARE to the
  socket the readers use, and tools/swd/usb-bin first on its PATH: the openocd there answers mdw and mdb through the
  socket and refuses everything else, so a script written for the probe's reads needs no change. run.py's --usb rows use
  the socket too. Ends with CMD, with its exit code; 4 when the radio's port is lost.

What CMD's program writes goes to the radio whole and unchanged, and so does what the radio sends back, but for the
answers to the readers. The readers' asks go in between two whole frames, one at a time. A program that closes its port
closes the radio's too (it is opened again at once), so an unkey on a closed port happens as without the share. The
readers can only read: DIAG_GET, PEEK and SCREEN_GET, by usbctl.py's own allowlist.
"""
import argparse
import errno
import json
import os
import pty
import select
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import time
import tty

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import usbpeek as P  # noqa: E402

U = P.usbctl()
rx, T = U.rx, U.T
SYNC, CAT = rx.SYNC, U.CAT_SYNC
REPLY = {T.HELLO: T.HELLO_ACK, P.DIAG_GET: P.DIAG, P.PEEK: P.PEEK_DATA, U.SCREEN_GET: 0xD6}
QUIET = 0.02            # raw bytes (CAT) may go on: no ask of ours sooner after them
STALE = 0.5             # a frame's start that never ends is passed on as it is (the decoder's own IDLE_MS)
OWN = 3.0               # our own session is said again after this long: the radio closes one silent for 5 s
WAIT = 5.0


class Lost(Exception):
    """The radio's port is gone."""


class Splitter:
    """A stream cut into whole link frames and the rest, nothing changed: [(bytes, (type, seq, payload) or None)]."""

    def __init__(self):
        self.buf, self.at = bytearray(), 0.0

    def feed(self, data, now):
        if data:
            self.buf += data
            self.at = now
        out, raw = [], bytearray()

        def cut(n, frame=None):
            nonlocal raw
            if frame is None:
                raw += self.buf[:n]
            else:
                if raw:
                    out.append((bytes(raw), None))
                    raw = bytearray()
                out.append((bytes(self.buf[:n]), frame))
            del self.buf[:n]
        b = self.buf
        while b:
            if b[:4] == CAT and (len(b) < 5 or len(b) < 5 + b[4]):
                break
            if b[:4] == CAT:
                cut(5 + b[4])
                continue
            if b[0] not in (SYNC[0], CAT[0]) or b[0] == SYNC[0] and len(b) > 1 and b[1] != SYNC[1] \
                    or b[0] == CAT[0] and not CAT.startswith(bytes(b[:4])):
                cut(1)
                continue
            if b[0] == CAT[0] or len(b) < 4:
                break
            n = b[2] | b[3] << 8
            if n > 1024:
                cut(1)
                continue
            if len(b) < n + 8:
                break
            got = rx.Decoder().feed(bytes(b[:n + 8]), 0)
            if len(got) == 1 and len(got[0][2]) == n:
                cut(n + 8, got[0])
            else:
                cut(1)
        if b and now - self.at >= (QUIET if len(b) < 2 else STALE):
            cut(len(b))
        if raw:
            out.append((bytes(raw), None))
        return out


class Share:
    def __init__(self, path, folder, opener=None):
        self.path, self.opener = path, opener or U.RadioPort
        self.master, slave = pty.openpty()
        tty.setraw(slave)
        self.tty = os.ttyname(slave)
        os.close(slave)
        os.set_blocking(self.master, False)
        self.sock = os.path.join(folder, "share.sock")
        self.srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.srv.bind(self.sock)
        self.srv.listen(8)
        self.conns = {}                        # a reader's socket: what it has sent so far
        self.radio, self.open, self.seq, self.want, self.got = None, False, 0, None, None
        self.connect()

    # --- the radio's port and the program's
    def connect(self):
        if self.radio:
            self.radio.close()
        self.radio = None
        end = time.monotonic() + WAIT
        while self.radio is None:
            try:
                self.radio = self.opener(self.path)
                if hasattr(self.radio, "excl"):
                    self.radio.excl()
            except OSError as e:
                if time.monotonic() > end:
                    raise Lost("%s can't be opened: %s" % (self.path, e))
                time.sleep(0.1)
        self.down, self.up = Splitter(), Splitter()      # from the program, from the radio
        self.raw_at = self.own_at = 0.0
        self.ack = self.own = None                       # the program's HELLO_ACK with its own most, and ours
        self.most = 1024

    def to_radio(self, data):
        try:
            self.radio.write(data)
        except (OSError, U.LinkLost) as e:
            raise Lost("the radio's port: %s" % e)

    def from_program(self, now):
        try:
            data = os.read(self.master, 4096)
        except BlockingIOError:
            self.open, data = True, b""
        except OSError as e:
            if e.errno != errno.EIO:
                raise
            if self.open:                                # closed: the radio sees it closed too
                self.open = False
                self.connect()
            return
        if data:
            self.open = True
        for b, f in self.down.feed(data, now):
            self.to_radio(b)
            if f is None:
                self.raw_at = now
            elif f[0] == T.HELLO:
                self.ack = self.own = None
                self.most = struct.unpack_from("<H", f[2], 2)[0] if len(f[2]) >= 4 else 1024
            elif f[0] == T.BYE:
                self.ack = None

    def to_program(self, b):
        end = time.monotonic() + 1.0
        while b and self.open and time.monotonic() < end:
            try:
                b = b[os.write(self.master, b):]
            except BlockingIOError:
                time.sleep(0.002)                        # it doesn't read: after 1 s the rest is lost, as in a full port
            except OSError:
                return

    def ours(self, f):
        """Whether a frame of the radio answers the reader's ask under way."""
        if not self.want:
            return False
        t, seq, p = self.want
        if f[0] == T.ERROR and len(f[2]) >= 4 and f[2][1] == t and f[2][2] == seq:
            self.got = {"err": [f[2][0], f[2][3]]}
        elif f[0] == REPLY[t] and f[1] == seq and f[2][:len(p) if t != P.PEEK and t != T.HELLO else 6 * (t == P.PEEK)] == (
                b"" if t == T.HELLO else p[:6] if t == P.PEEK else p):
            self.got = {"p": f[2].hex()}
        else:
            return False
        self.want = None
        return True

    def step(self, timeout):
        """What came from either side passed on. The program's port is looked at here too when it is closed: no select then."""
        fds = [self.radio.fd, self.srv, *self.conns] + ([self.master] if self.open else [])
        r = select.select(fds, [], [], timeout if self.open else min(timeout, 0.02))[0]
        now = time.monotonic()
        data = b""
        if self.radio.fd in r:
            try:
                data = self.radio.read(0)
            except (OSError, U.LinkLost) as e:
                raise Lost("the radio's port: %s" % e)
        for b, f in self.up.feed(data, now):
            if f and self.ours(f):
                continue
            if f and f[0] == T.PING and self.own:
                self.to_radio(rx.frame(T.PONG, f[1], f[2][:4]))
                continue
            if f and f[0] == T.HELLO_ACK:
                self.ack = f[2]
            self.to_program(b)
        self.from_program(now)
        return r

    # --- the readers
    def ask(self, t, p):
        end = time.monotonic() + WAIT
        while self.down.buf or time.monotonic() - self.raw_at < QUIET:       # between two whole frames of the program's
            if time.monotonic() > end:
                return {"lost": "the program at the port stopped inside a frame"}
            self.step(QUIET)
        self.seq = (self.seq + 1) & 0xFF
        data = rx.frame(t, self.seq, p)
        if t != T.HELLO:
            U.link_guard(data, False)
        self.want, self.got = (t, self.seq, p), None
        self.to_radio(data)
        while self.got is None and time.monotonic() < end:
            self.step(0.05)
        self.want, got = None, self.got
        return got or {"lost": "no answer to 0x%02X in %.0f s" % (t, WAIT)}

    def session(self, again=False):
        """The HELLO_ACK in force, its largest payload no more than the program's own: the program's session, or one of ours."""
        if self.ack and not again:
            ack, most = self.ack, self.most
        else:
            if again or not self.own or time.monotonic() - self.own_at > OWN:
                self.ack, self.own = None, None
                a = self.ask(T.HELLO, struct.pack("<BBHB", 1, 6, 1024, 8) + b"usbshare")
                if "p" not in a:
                    return a
                self.own = bytes.fromhex(a["p"])
            ack, most, self.own_at = self.own, 1024, time.monotonic()
        return {"p": (ack[:2] + struct.pack("<H", min(most, struct.unpack_from("<H", ack, 2)[0])) + ack[4:]).hex()}

    def answer(self, line):
        try:
            q = json.loads(line)
            t, p = int(q["t"]), bytes.fromhex(q["p"])
        except (ValueError, KeyError, TypeError):
            return {"lost": "not an ask"}
        if t not in REPLY:
            return {"lost": "0x%02X isn't a read" % t}
        a = self.session()
        if t == T.HELLO or "p" not in a:
            return a
        try:
            a = self.ask(t, p)
            if a.get("err", [0])[0] == 5:                # hello first: the session had ended
                a = self.session(again=True)
                a = self.ask(t, p) if "p" in a else a
        except U.Refused as e:
            return {"lost": str(e)}
        return a

    def serve(self, r):
        for c in r:
            if c is self.srv:
                n, _ = self.srv.accept()
                self.conns[n] = b""
            elif c in self.conns:
                try:
                    data = c.recv(65536)
                except OSError:
                    data = b""
                if not data:
                    del self.conns[c]
                    c.close()
                    continue
                self.conns[c] += data
                while b"\n" in self.conns[c]:
                    line, self.conns[c] = self.conns[c].split(b"\n", 1)
                    try:
                        c.sendall(json.dumps(self.answer(line)).encode() + b"\n")
                    except OSError:
                        del self.conns[c]
                        c.close()
                        break

    def close(self):
        for c in [self.srv, *self.conns]:
            c.close()
        os.close(self.master)
        if self.radio:
            self.radio.close()


def run(path, cmd, opener=None):
    with tempfile.TemporaryDirectory(prefix="usbshare-") as d:      # 0700: only this user's programs can read
        try:
            s = Share(path, d, opener)
        except (Lost, rx.Refused) as e:
            print("usbshare: %s" % e, file=sys.stderr)
            return 4
        env = dict(os.environ, PORT=s.tty, OPENPMR_PORT=s.tty, OPENPMR_SHARE=s.sock,
                   PATH=os.path.join(HERE, "usb-bin") + os.pathsep + os.environ.get("PATH", ""))
        child, rc = None, 4
        try:
            child = subprocess.Popen(cmd, env=env)
            for sig in (signal.SIGTERM, signal.SIGINT):
                signal.signal(sig, lambda *_: child.terminate())
            while child.poll() is None:
                s.serve(s.step(0.05))
            rc = child.returncode if child.returncode >= 0 else 128 - child.returncode
        except Lost as e:
            print("usbshare: %s: over" % e, file=sys.stderr)
        except OSError as e:
            print("usbshare: %s" % e, file=sys.stderr)
            rc = 2
        finally:
            s.close()                                    # the program's port ends too: it sees its own lost
            if child and child.poll() is None:
                child.terminate()
                try:
                    child.wait(10)
                except subprocess.TimeoutExpired:
                    child.kill()
        return rc


def main(argv=None):
    ap = argparse.ArgumentParser(prog="usbshare.py")
    ap.add_argument("what", choices=("run",))
    ap.add_argument("--port", default="/dev/ttyACM0")
    argv = sys.argv[1:] if argv is None else argv
    k = argv.index("--") if "--" in argv else len(argv)
    a, cmd = ap.parse_args(argv[:k]), argv[k + 1:]
    if not cmd:
        ap.error("the command goes after --")
    return run(a.port, cmd)


if __name__ == "__main__":
    sys.exit(main())
