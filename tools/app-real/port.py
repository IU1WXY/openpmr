#!/usr/bin/env python3
"""Opens the radio's USB port as the app does (app/link/src/serial.rs: DTR on, RTS off) and passes bytes both ways.

    port.py find          the USB serial ports of a radio, one a line: PATH VID PID (hex)
    port.py open PATH     bytes from stdin go to the radio, the radio's to stdout, until stdin ends or the port is lost
"""
import fcntl
import glob
import os
import select
import struct
import sys
import termios
import tty

RADIO = [("5680", "5740")]   # app/link/src/serial.rs, RADIO_IDS


def find():
    for d in sorted(glob.glob("/sys/class/tty/ttyACM*")):
        usb = os.path.dirname(os.path.realpath(d + "/device"))
        try:
            ids = tuple(open(usb + "/" + n).read().strip().lower() for n in ("idVendor", "idProduct"))
        except OSError:
            continue
        path = "/dev/" + os.path.basename(d)
        if ids in RADIO and os.path.exists(path):
            print(path, *ids)


def run(path):
    fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    fcntl.ioctl(fd, termios.TIOCEXCL)
    if not path.startswith("/dev/pts/"):   # a test's stand-in has no such lines
        # Linux raises RTS with DTR as it opens a port: low again at once, before a byte goes
        fcntl.ioctl(fd, termios.TIOCMBIC, struct.pack("I", termios.TIOCM_RTS))
        fcntl.ioctl(fd, termios.TIOCMBIS, struct.pack("I", termios.TIOCM_DTR))
    tty.setraw(fd)
    at = termios.tcgetattr(fd)
    at[2] = (at[2] | termios.CLOCAL | termios.CREAD) & ~termios.CRTSCTS
    at[4] = at[5] = termios.B115200
    termios.tcsetattr(fd, termios.TCSANOW, at)
    os.set_blocking(sys.stdout.fileno(), True)
    sys.stderr.write("open\n")
    sys.stderr.flush()
    waiting = b""
    while True:
        r, w, _ = select.select([fd] if waiting else [fd, 0], [fd] if waiting else [], [], 1.0)
        if fd in r:
            got = os.read(fd, 65536)
            if not got:
                return
            os.write(1, got)
        if 0 in r:
            waiting = os.read(0, 65536)
            if not waiting:
                return
        if fd in w:
            waiting = waiting[os.write(fd, waiting):]


if __name__ == "__main__":
    if sys.argv[1:] == ["find"]:
        find()
    elif len(sys.argv) == 3 and sys.argv[1] == "open":
        try:
            run(sys.argv[2])
        except OSError as e:
            sys.stderr.write("lost: " + (e.strerror or "error") + "\n")
            sys.exit(1)
    else:
        sys.exit(__doc__)
