#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The OpenPMR firmware on an emulated PMR-171, with its front panel at http://localhost:1710.

    python3 tools/emulator/emu.py [firmware.elf] [--no-browser]     (on Windows: python, or double-click emu.cmd)

Without a file it takes build/uhsdr/fw-i40h7-pmr171.elf. On Linux it runs Renode directly, on Windows in WSL
(EMU_WSL names the distribution, else the default one; RENODE is passed on to it). README.md says what is emulated and what is not.
"""
import http.server, locale, os, pathlib, shutil, signal, subprocess, sys, threading, time, webbrowser

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
OUT = ROOT / "build/emulator"
PORT = 1710
WINDOWS = os.name == "nt"
ITALIAN = (locale.getlocale()[0] or "").lower().startswith("it")
LINUX = (["wsl"] + (["-d", os.environ["EMU_WSL"]] if "EMU_WSL" in os.environ else []) + ["-e"]) if WINDOWS else []


class Pipe:
    """One keep-alive HTTP connection to the emulator, through bridge.py."""

    def __init__(self, bridge):
        self.lock = threading.Lock()
        # Windows' own variables don't reach WSL by themselves
        env = ["env", "RENODE=" + os.environ["RENODE"]] if WINDOWS and os.environ.get("RENODE") else []
        self.p = subprocess.Popen(LINUX + env + ["python3", bridge], stdin=subprocess.PIPE, stdout=subprocess.PIPE)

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
    try:
        shutil.copyfile(elf, OUT / "fw.elf")
    except shutil.SameFileError:
        pass   # already in place
    (OUT / "emulator.log").write_bytes(b"")
    here = str(ROOT)
    if WINDOWS:
        try:
            here = subprocess.check_output(LINUX + ["wslpath", "-a", ROOT.as_posix()], text=True).strip()
            subprocess.check_call(LINUX + ["python3", "-c", ""])
        except (OSError, subprocess.CalledProcessError):
            sys.exit(say("This needs WSL, with a Linux distribution and python3 in it: see tools/emulator/README.md.",
                         "Serve WSL, con una distribuzione Linux e python3 al suo interno: vedi tools/emulator/README.it.md."))
    pipe = Pipe(f"{here}/tools/emulator/bridge.py")

    class Handler(http.server.BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"

        def do_GET(self):
            kind = "application/octet-stream"
            if self.path == "/":
                status, body, kind = 200, (HERE / "panel.html").read_bytes(), "text/html; charset=utf-8"
            elif self.path.split("?")[0] in ("/frame", "/key", "/turn", "/stat", "/restart"):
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
        while pipe.p.poll() is None:
            time.sleep(0.5)
        log = OUT / "emulator.log"
        last = "\n".join("  " + l for l in log.read_text("utf-8", "replace").replace("\0", "").splitlines()[-4:])
        sys.exit(say(f"The emulator stopped by itself. The end of {log}:\n{last}",
                     f"L'emulatore si è fermato da solo. Le ultime righe di {log}:\n{last}"))
    except KeyboardInterrupt:
        pass
    finally:
        try:
            pipe.p.stdin.close()      # bridge.py then stops Renode
            pipe.p.wait(5)
        except (OSError, subprocess.TimeoutExpired):
            pipe.p.kill()


if __name__ == "__main__":
    main()
