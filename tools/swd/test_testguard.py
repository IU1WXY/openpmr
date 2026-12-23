"""A test never reaches a real radio (tools/testguard.py): with the stand-in openocd gone, its folder gone or
PATH empty, every row refuses, and no other openocd is ever run (a tripwire on PATH records any call)."""

import importlib.util
import os
import shlex
import shutil
import subprocess
import sys
import types

import pytest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from test_run import HERE, VT, Rig, app, load_run, make_elf, record_hash  # noqa: E402

ROWS = [["probe"], ["save-poll"], ["watch", "--set", "encoder"], ["screen", "--write"], ["restore-app", "--write"],
        ["restore-store", "--write"], ["restore-all", "--write"], ["flash-boot-test", "ELF", "--write"]]


@pytest.fixture
def rig(tmp_path):
    """The rig with a tripwire openocd after the stand-in on PATH, where the real one was."""
    r = Rig(tmp_path)
    trip = tmp_path / "trip"
    trip.mkdir()
    r.tripped = tmp_path / "tripped"
    for name in ("openocd", "JLinkExe", "rigctl"):
        (trip / name).write_text("#!/bin/sh\necho \"$0 $*\" >>%s\nexit 1\n" % shlex.quote(str(r.tripped)))
        (trip / name).chmod(0o755)
    r.env["PATH"] = "%s:%s:%s" % (r.bindir, r.path, trip)
    r.trip = trip
    return r


def gone(rig, how):
    if how == "stand-in gone":
        (rig.bindir / "openocd").unlink()
    elif how == "folder gone":
        shutil.rmtree(rig.bindir)
    elif how == "PATH empty":
        shutil.rmtree(rig.bindir)
        rig.env["PATH"] = ""
    elif how == "not named":
        rig.env["OPENPMR_TEST_OPENOCD"] = ""
        (rig.bindir / "openocd").unlink()
    else:                                  # named, but it isn't the stand-in
        rig.env["OPENPMR_TEST_OPENOCD"] = str(rig.trip / "openocd")
        (rig.bindir / "openocd").unlink()


@pytest.mark.parametrize("how", ["stand-in gone", "folder gone", "PATH empty", "not named", "not the stand-in"])
@pytest.mark.parametrize("row", ROWS, ids=lambda r: r[0])
def test_no_standin_refuses_and_runs_nothing(rig, row, how):
    record_hash(rig)
    before = rig.flash.read_bytes()
    elf = make_elf(rig.tmp / "boot.elf", [(0x08020000, app(100))])
    gone(rig, how)
    p = rig.run(*[str(elf) if a == "ELF" else a for a in row])
    assert not rig.tripped.exists(), rig.tripped.read_text()
    assert p.returncode == 2 and "refused: in a test, and " in p.stdout, p.stdout + p.stderr
    assert rig.calls() == [] and rig.flash.read_bytes() == before


def test_standin_gone_between_sessions(rig):
    """The guards' session runs, then the stand-in goes: the write session refuses."""
    record_hash(rig)
    before = rig.flash.read_bytes()
    oc = rig.bindir / "openocd"
    oc.write_text(oc.read_text().replace("exec ", "/bin/rm -f %s\nexec " % shlex.quote(str(oc)), 1))
    p = rig.run("restore-app", "--write")
    assert not rig.tripped.exists(), rig.tripped.read_text()
    assert p.returncode == 2 and "is not there" in p.stdout, p.stdout + p.stderr
    assert len(rig.calls()) == 1 and rig.flash.read_bytes() == before


def test_rig_path_holds_no_real_probe_program(tmp_path):
    env = Rig(tmp_path).environ()
    assert shutil.which("openocd", path=env["PATH"]) == env["OPENPMR_TEST_OPENOCD"]
    for name in ("JLinkExe", "JLinkGDBServer", "st-flash", "dfu-util", "rigctl", "adb"):
        assert shutil.which(name, path=env["PATH"]) is None, name


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


@pytest.mark.parametrize("name", ["openocd", "JLinkExe", "adb"])
def test_any_probe_program_is_only_a_named_script(monkeypatch, tmp_path, name):
    """In pytest's own process; PATH unset too, where shutil.which falls back to the system's folders."""
    run = load_run()
    var = "OPENPMR_TEST_" + name.upper()
    monkeypatch.delenv(var, raising=False)
    monkeypatch.delenv("PATH")
    binary = tmp_path / name
    binary.write_bytes(b"\x7fELF" + b"\0" * 60)
    binary.chmod(0o755)
    for v in (None, name, str(tmp_path / "none"), str(binary)):
        if v is not None:
            monkeypatch.setenv(var, v)
        with pytest.raises(run.Refused, match="in a test"):
            run.probe_exe(name)


def test_outside_a_test_the_lookup_is_path(tmp_path):
    """A real run is as it was: the first on PATH, no variable read."""
    f = tmp_path / "openocd"
    f.write_text("#!/bin/sh\nexit 9\n")
    f.chmod(0o755)
    code = ("import sys; sys.path.insert(0, %r); import testguard as t; "
            "print(t.exe('openocd'), t.port('/dev/ttyACM0'), t.rigctl('/dev/ttyACM0'))" % str(HERE.parent))
    p = subprocess.run([sys.executable, "-I", "-c", code], env={"PATH": str(tmp_path)}, capture_output=True, text=True,
                       timeout=60)
    assert p.stdout.split() == [str(f), "/dev/ttyACM0", "rigctl"], p.stderr


def test_screen_link_takes_only_the_standin(monkeypatch, tmp_path):
    sc = load("pmr171_screen_guard", str(HERE / "screen.py"))
    monkeypatch.setattr(sc.subprocess, "Popen", lambda *a, **k: pytest.fail("started %r" % (a,)))
    monkeypatch.setenv("OPENPMR_TEST_OPENOCD", str(Rig(tmp_path).bindir / "openocd"))
    with pytest.raises(sc.Refused, match="not the stand-in"):
        sc.OcdTcl("/usr/bin/openocd", ["-c", "tcl_port disabled"], str(tmp_path / "log"))


def test_link_opens_only_a_pty(tmp_path):
    """link.py on a path that is no pty, and on a link to one: refused before the open."""
    fake = tmp_path / "ttyACM0"
    fake.write_bytes(b"")
    (tmp_path / "link").symlink_to(fake)
    for port in ("/dev/ttyACM0", str(fake), str(tmp_path / "link")):
        p = subprocess.run([sys.executable, str(HERE / "link.py"), "state"], env=dict(os.environ, LINK_PORT=port),
                           capture_output=True, text=True, stdin=subprocess.DEVNULL, timeout=60)
        assert p.returncode == 1 and "is not a pty" in p.stderr, p.stderr


def words(sp, rv, n=100):
    return sp.to_bytes(4, "little") + rv.to_bytes(4, "little") + b"\x01" * (n - 8)


@pytest.mark.parametrize("img,why", [
    (b"\x01" * 100, "stack pointer 0x01010101"),
    (b"\xff" * 100, "stack pointer 0xffffffff"),
    (VT[:4], "stack pointer 0x00000000"),
    (words(0x23FFFFF8, 0x08020021), "stack pointer 0x23fffff8"),
    (words(0x24100000, 0x08020021), "stack pointer 0x24100000"),
    (words(0x2407FFF8, 0x08020020), "reset vector 0x08020020"),      # not Thumb
    (words(0x2407FFF8, 0x08020005), "reset vector 0x08020005"),      # in the table's first two words
    (words(0x2407FFF8, 0x08020065), "reset vector 0x08020065"),      # just past the image
    (words(0x2407FFF8, 0x08000021), "reset vector 0x08000021"),      # the bootloader's sector
])
def test_elf_without_a_vector_table_is_refused(rig, img, why):
    record_hash(rig)
    before = rig.flash.read_bytes()
    elf = make_elf(rig.tmp / "bad.elf", [(0x08020000, img)])
    for extra in ([], ["--dry-run"]):
        p = rig.run("flash-boot-test", str(elf), "--write", *extra)
        assert p.returncode == 2 and "no valid vector table: " + why in p.stdout, p.stdout
    assert rig.calls() == [] and rig.flash.read_bytes() == before


@pytest.mark.parametrize("row", ["restore-app", "restore-all"])
def test_backup_without_a_vector_table_is_refused(rig, row):
    d = bytearray(rig.backup.read_bytes())
    d[0x20000:0x20008] = b"\x11" * 8
    rig.backup.write_bytes(bytes(d))
    rig.runs.mkdir()
    (rig.runs / "backup.sha256").write_text(__import__("hashlib").sha256(d).hexdigest() + "\n")
    p = rig.run(row, "--write")
    assert p.returncode == 2 and "the backup's app has no valid vector table" in p.stdout, p.stdout
    assert rig.calls() == []


def test_vector_table_edges_pass():
    run = load_run()
    for sp, rv in ((0x24000000, 0x08020009), (0x240FFFFC, 0x08020063), (0x2407FFF8, 0x08020021)):
        run.check_vectors(0x08020000, words(sp, rv), "x")
    assert isinstance(run, types.ModuleType)
