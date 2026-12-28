# SPDX-License-Identifier: GPL-3.0-or-later
"""Runs Renode and passes requests from stdin to its front panel, and the answers to stdout. emu.py starts it, on
Windows inside WSL: with WSL's mirrored networking Windows' firewall blocks the port, a pipe always works.
However emu.py ends, stdin closes, and Renode is killed with it."""
import os, pathlib, socket, subprocess, sys, threading, time

here = pathlib.Path(__file__).resolve().parent
log = here.parent.parent / "build/emulator/emulator.log"
with socket.socket() as s:      # a free port, so that nothing left running can answer in our place
    s.bind(("127.0.0.1", 0))
    port = s.getsockname()[1]
renode = subprocess.Popen(["sh", str(here / "run.sh"), "pmr171.resc", str(port)],
                          stdin=subprocess.PIPE, stdout=open(log, "wb"), stderr=subprocess.STDOUT)


def stop(code):
    renode.kill()
    renode.wait()
    os._exit(code)


requests, more = [], threading.Condition()


def read():
    while data := os.read(0, 4096):
        with more:
            requests.append(data)
            more.notify()
    stop(0)


threading.Thread(target=read, daemon=True).start()
give_up = time.monotonic() + 120      # it takes about 20 s
while True:
    try:
        panel = socket.create_connection(("127.0.0.1", port))
        break
    except OSError:
        # Renode stays at its prompt after an error, so look for one
        if renode.poll() is not None or any(e in log.read_bytes() for e in (b"Errors during", b"There was an error")):
            stop(1)
        if time.monotonic() > give_up:
            renode.kill()
            renode.wait()
            with open(log, "ab") as f:
                f.write(b"\nRenode did not start the radio within two minutes, so it was stopped.\n")
            stop(1)
        time.sleep(.3)


def send():
    while True:
        with more:
            while not requests:
                more.wait()
            data = requests.pop(0)
        panel.sendall(data)


threading.Thread(target=send, daemon=True).start()
while data := panel.recv(65536):
    while data:
        data = data[os.write(1, data):]
stop(1)
