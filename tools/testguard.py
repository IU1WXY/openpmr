"""A test never reaches a real radio: the one place the radio tools ask which program or port to use.

On 23 Dec 2026 a test wrote the flash of a real radio: its stand-in openocd's folder had gone, and the
next openocd on PATH was the real one. So in a test (in_test) nothing is looked up on PATH. A probe
program is only a stand-in, named by its full path in OPENPMR_TEST_<NAME> (OPENPMR_TEST_OPENOCD), and a
serial port is only a pty. Anything else is Refused, before anything starts. Outside a test the lookups
are as they were.
"""

import os
import re
import shutil
import sys

# What a stand-in's script must hold; any other program's stand-in is a script ("#!"), never a binary.
STANDIN_MARK = {"openocd": b"standin_openocd.py"}


class Refused(Exception):
    """In a test, and what it asked for could reach a real device."""


def in_test():
    """pytest runs this process or started it, or the test's environment says so (OPENPMR_TEST)."""
    return bool("PYTEST_CURRENT_TEST" in os.environ or os.environ.get("OPENPMR_TEST") or "pytest" in sys.modules)


def _named(name):
    var = "OPENPMR_TEST_" + re.sub(r"\W", "_", name).upper()
    path = os.environ.get(var, "")
    if not path:
        raise Refused("in a test, and %s names no stand-in: the real %s is never run" % (var, name))
    if not os.path.isabs(path) or not os.path.isfile(path) or not os.access(path, os.X_OK):
        raise Refused("in a test, and the stand-in %s (%s) is not there: the real %s is never run" % (path, var, name))
    return path


def exe(name):
    """The full path of a probe program (openocd, a J-Link tool, adb), or None when it isn't installed."""
    if not in_test():
        return shutil.which(name)
    path = _named(name)
    try:
        with open(path, "rb") as f:
            head = f.read(4096)
    except OSError as e:
        raise Refused("in a test, and the stand-in %s can't be read (%s)" % (path, e.strerror))
    if not head.startswith(b"#!") or STANDIN_MARK.get(name, b"#!") not in head:
        raise Refused("in a test, and %s is not a stand-in for %s" % (path, name))
    return path


def port(path):
    """The serial port's path; in a test only a pty (/dev/pts/N), links followed."""
    if in_test() and not re.fullmatch(r"/dev/pts/\d+", os.path.realpath(path)):
        raise Refused("in a test, and %s is not a pty: a real port is never opened" % path)
    return path


def rigctl(path):
    """The rigctl to run on the port `path`; in a test only the one OPENPMR_TEST_RIGCTL names, on a pty."""
    port(path)
    return _named("rigctl") if in_test() else "rigctl"
