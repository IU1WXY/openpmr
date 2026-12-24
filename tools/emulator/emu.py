#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The openpmr firmware on an emulated PMR-171, with its front panel at http://localhost:1710.

    python3 tools/emulator/emu.py [firmware.elf] [--no-browser]     (on Windows: python, or double-click emu.cmd)

Without a file it takes build/uhsdr/fw-i40h7-pmr171.elf. On Linux it runs Renode directly, on Windows in WSL
(EMU_WSL names the distribution, else the default one). README.md says what is emulated and what is not.
"""
import http.server, locale, os, pathlib, shutil, signal, subprocess, sys, threading, time, webbrowser

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
OUT = ROOT / "build/emulator"
PORT = 1710
WINDOWS = os.name == "nt"
ITALIAN = (locale.getlocale()[0] or "").lower().startswith("it")
LINUX = (["wsl"] + (["-d", os.environ["EMU_WSL"]] if "EMU_WSL" in os.environ else []) + ["-e"]) if WINDOWS else []
# Requests reach the emulator through this pipe and not over its port: with WSL's mirrored networking
# Windows' firewall blocks the port. Waits for the port, then stdin -> socket and socket -> stdout.
RELAY = """
import os,socket,threading,time
while 1:
    try: s=socket.create_connection(('127.0.0.1',17110)); break
    except OSError: time.sleep(.3)
def up():
    while 1:
        d=os.read(0,4096)
        if not d: os._exit(0)
        s.sendall(d)
threading.Thread(target=up,daemon=True).start()
while 1:
    d=s.recv(65536)
    if not d: break
    while d: d=d[os.write(1,d):]
"""


class Pipe:
    """One keep-alive HTTP connection to the emulator."""

    def __init__(self):
        self.lock = threading.Lock()
        self.p = subprocess.Popen(LINUX + ["python3", "-c", RELAY], stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def get(self, path):
        with self.lock:
            self.p.stdin.write(f"GET {path} HTTP/1.1\r\n\r\n".encode("ascii"))
            self.p.stdin.flush()
            status = int(self.p.stdout.readline().split()[1])
            size = 0
            while line := self.p.stdout.readline().strip():
                name, _, value = line.partition(b":")
                if name.lower() == b"content-length":
                    size = int(value)
            return status, self.p.stdout.read(size)


class Server(http.server.ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = not WINDOWS   # on Windows, True lets a second copy take the port silently


def say(english, italian):
    return italian if ITALIAN else english


def main(then=None):
    """Run until the emulator stops or Ctrl+C; with THEN, until that function returns."""
    signal.signal(signal.SIGTERM, lambda *a: sys.exit())   # so that the finally below runs
    if hasattr(signal, "SIGHUP"):
        signal.signal(signal.SIGHUP, lambda *a: sys.exit())
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    elf = pathlib.Path(args[0] if args else ROOT / "build/uhsdr/fw-i40h7-pmr171.elf")
    if elf.suffix.lower() != ".elf" or not elf.is_file():
        sys.exit(say(f"There is no firmware .elf at {elf}. Build one with tools/build-uhsdr.sh firmware-pmr171.",
                     f"Non trovo un firmware .elf in {elf}. Si compila con tools/build-uhsdr.sh firmware-pmr171."))
    try:
        server = Server(("127.0.0.1", PORT), http.server.BaseHTTPRequestHandler)
    except OSError:
        sys.exit(say(f"Port {PORT} is already in use. Is the emulator open in another window?",
                     f"La porta {PORT} è occupata. L'emulatore è già aperto in un'altra finestra?"))
    OUT.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(elf, OUT / "fw.elf")
    here = (subprocess.check_output(LINUX + ["wslpath", "-a", ROOT.as_posix()], text=True).strip() if WINDOWS else str(ROOT))
    log = open(OUT / "emulator.log", "wb")
    emu = subprocess.Popen(LINUX + ["sh", f"{here}/tools/emulator/run.sh"],
                           stdin=subprocess.PIPE, stdout=log, stderr=subprocess.STDOUT)
    pipe = Pipe()

    class Handler(http.server.BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"

        def do_GET(self):
            kind = "application/octet-stream"
            if self.path == "/":
                status, body, kind = 200, (HERE / "panel.html").read_bytes(), "text/html; charset=utf-8"
            elif self.path.split("?")[0] in ("/frame", "/key", "/turn", "/stat"):
                try:
                    status, body = pipe.get(self.path)
                except (OSError, ValueError, IndexError):
                    status, body = 503, b""
            else:
                status, body = 404, b""
            self.send_response(status)
            self.send_header("Content-Type", kind)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

        def log_message(self, *a):
            pass

    server.RequestHandlerClass = Handler
    threading.Thread(target=server.serve_forever, daemon=True).start()
    try:
        if then:
            return then()
        print(say(f"The radio is at http://localhost:{PORT}. Close this window, or press Ctrl+C, to switch it off.",
                  f"La radio è su http://localhost:{PORT}. Per spegnerla chiudi questa finestra o premi Ctrl+C."), flush=True)
        if "--no-browser" not in sys.argv:
            webbrowser.open(f"http://localhost:{PORT}")
        while emu.poll() is None:
            time.sleep(0.5)
        sys.exit(say(f"The emulator stopped by itself. The reason should be at the end of {log.name}",
                     f"L'emulatore si è fermato da solo. Il motivo dovrebbe essere in fondo a {log.name}"))
    except KeyboardInterrupt:
        pass
    finally:
        for p in (emu, pipe.p):
            p.kill()


if __name__ == "__main__":
    main()
