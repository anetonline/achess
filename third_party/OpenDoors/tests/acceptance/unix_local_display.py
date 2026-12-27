"""Exercise the optional operator display over a PTY and a caller socket."""

import fcntl
import os
from pathlib import Path
import pty
import select
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import termios
import time
import tty


def read_until(fd, expected, timeout=5):
    result = bytearray()
    end = time.monotonic() + timeout
    while expected not in result:
        ready, _, _ = select.select([fd], [], [], max(end - time.monotonic(), 0))
        if not ready:
            raise AssertionError(f"Missing {expected!r} in {result[-500:]!r}")
        data = os.read(fd, 8192)
        if not data:
            raise AssertionError(f"EOF before {expected!r}: {result[-500:]!r}")
        result += data
    return bytes(result)


def socket_session(door, helper, cwd, mode=None, crash_marker=None, silent=False,
                   pause=None):
    env = dict(os.environ, OPENDOORS_LOCAL_DISPLAY_HELPER=str(helper))
    if mode is None:
        env.pop("OPENDOORS_LOCAL_DISPLAY", None)
    else:
        env["OPENDOORS_LOCAL_DISPLAY"] = mode
    master, slave = pty.openpty()
    flags = fcntl.fcntl(slave, fcntl.F_GETFL)
    caller, door_end = socket.socketpair()
    try:
        arguments = [door, str(door_end.fileno())]
        if silent:
            arguments.append("-SILENT")
        if pause:
            arguments.append("backpressure")
        suppressed = mode == "off" or silent
        with subprocess.Popen(
            arguments, stdin=subprocess.DEVNULL,
            stdout=slave, stderr=subprocess.PIPE, pass_fds=(door_end.fileno(),),
            env=env, cwd=cwd,
        ) as process:
            door_end.close()
            try:
                wire = read_until(caller.fileno(), b"CALLER-READY")
                if crash_marker is not None:
                    deadline = time.monotonic() + 5
                    while not crash_marker.is_file() and time.monotonic() < deadline:
                        time.sleep(0.01)
                    assert crash_marker.is_file(), "Display helper never started"
                elif not suppressed:
                    read_until(master, "LOCAL-ONLY:\u2502".encode())
                if pause:
                    termios.tcflow(slave, termios.TCOOFF)
                caller.sendall(b"x")
                if pause:
                    wire += read_until(caller.fileno(), b"CALLER-PROGRESS")
                    assert wire.count(b"0123456789abcdefghijklmnopqrstuvwxyz") == 256
                    assert b"LATEST-OPERATOR" not in wire, wire
                    assert fcntl.fcntl(slave, fcntl.F_GETFL) == flags
                    if pause == "resume":
                        termios.tcflow(slave, termios.TCOON)
                        read_until(master, b"LATEST-OPERATOR")
                    caller.sendall(b"y")
                wire += read_until(caller.fileno(), b"CALLER-DONE")
                assert b"LOCAL-ONLY" not in wire, wire
                expected = b"CALLER-OTHER" if suppressed or crash_marker else b"CALLER-TTY"
                assert expected in wire, wire
                assert process.wait(timeout=5) == 0, process.stderr.read()
                if suppressed:
                    assert not select.select([master], [], [], 0)[0], "Suppressed operator terminal was written"
            finally:
                if process.poll() is None:
                    process.kill()
    finally:
        caller.close()
        door_end.close()
        os.close(master)
        os.close(slave)


def stdio_session(door, helper, cwd, crash_marker, mode="tty"):
    env = dict(os.environ, OPENDOORS_LOCAL_DISPLAY_HELPER=str(helper))
    if mode is None:
        for key in ("OPENDOORS_LOCAL_DISPLAY", "DISPLAY", "WAYLAND_DISPLAY",
                    "WAYLAND_SOCKET", "XDG_RUNTIME_DIR"):
            env.pop(key, None)
    else:
        env["OPENDOORS_LOCAL_DISPLAY"] = mode
    master, slave = pty.openpty()
    try:
        tty.setraw(slave)
        with subprocess.Popen(
            [door, "-"], stdin=slave, stdout=slave,
            stderr=subprocess.STDOUT, env=env, cwd=cwd,
        ) as process:
            try:
                wire = read_until(master, b"CALLER-READY")
                os.write(master, b"x")
                wire += read_until(master, b"CALLER-DONE")
                assert b"CALLER-OTHER" in wire, wire
                assert b"LOCAL-ONLY" not in wire, wire
                assert b"XDG_RUNTIME_DIR" not in wire, wire
                assert process.wait(timeout=5) == 0, wire
                assert not crash_marker.is_file(), "TTY helper shared the caller terminal"
            finally:
                if process.poll() is None:
                    process.kill()
    finally:
        os.close(master)
        os.close(slave)


def local_session(door, helper, cwd, scenario="local"):
    env = dict(os.environ, TERM="xterm")
    if helper is None:
        env.pop("OPENDOORS_LOCAL_DISPLAY", None)
        env.pop("OPENDOORS_LOCAL_DISPLAY_HELPER", None)
    else:
        env.update(OPENDOORS_LOCAL_DISPLAY="tty", OPENDOORS_LOCAL_DISPLAY_HELPER=str(helper))
    master, slave = pty.openpty()
    try:
        rows, columns = (30, 100) if scenario == "local-wide" else (24, 80)
        fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", rows, columns, 0, 0))
        original = termios.tcgetattr(slave)
        with subprocess.Popen(
            [door, scenario], stdin=slave, stdout=slave, stderr=subprocess.PIPE,
            env=env, cwd=cwd,
        ) as process:
            try:
                if scenario == "local-spawn":
                    read_until(master, b"CHILD-READY")
                    assert termios.tcgetattr(slave) == original, "Spawn inherited the door's terminal settings"
                    os.write(master, b"child\n")
                display = read_until(master, "LOCAL-ONLY:\u2502".encode())
                assert b"LOCAL-TTY" in display, display
                assert b"\x1b[5m" in display, display
                if scenario == "local-wide" and b"WIDEEND" not in display:
                    read_until(master, b"WIDEEND")
                if scenario == "local-callbacks":
                    os.write(master, b"\x1bOP\x1bOQ")
                os.write(master, b"x\x1b[A")
                read_until(master, b"LOCAL-KEYS-OK")
                assert process.wait(timeout=5) == 0, process.stderr.read()
                assert termios.tcgetattr(slave) == original, "Terminal settings changed"
            finally:
                if process.poll() is None:
                    process.kill()
    finally:
        os.close(master)
        os.close(slave)


def main():
    door = str(Path(sys.argv[1]).resolve())
    with tempfile.TemporaryDirectory() as temp:
        bundle = Path(temp) / "door bundle"
        bundle.mkdir()
        bundled_door = bundle / "door"
        shutil.copy2(door, bundled_door)
        launcher = Path(temp) / "launch-door"
        launcher.symlink_to(bundled_door)
        local_session(launcher, None, temp, "local-callbacks")
        local_session(launcher, None, temp, "local-wide")
        env = dict(os.environ, OPENDOORS_LOCAL_DISPLAY="off")
        headless = subprocess.run([launcher, "local-off"], input=b"", capture_output=True,
                                  env=env, cwd=temp, timeout=5)
        assert headless.returncode == 0, headless.stderr
        assert not headless.stdout, headless.stdout
        marker = Path(temp) / "helper-started"
        crashing = Path(temp) / "crashing-helper"
        crashing.write_text("#!/bin/sh\nprintf started > helper-started\nkill -KILL $$\n")
        crashing.chmod(0o700)
        local_session(door, crashing, temp, "local-spawn")
        stdio_session(door, crashing, temp, marker)
        stdio_session(door, Path(temp) / "missing-helper", temp, marker, mode=None)
        socket_session(door, crashing, temp)
        socket_session(door, crashing, temp, "tty", pause="resume")
        socket_session(door, crashing, temp, "tty", pause="shutdown")
        socket_session(door, crashing, temp, "off")
        socket_session(door, crashing, temp, silent=True)
        assert not marker.is_file(), "A terminal backend started the helper"
        socket_session(door, crashing, temp, "sdl", marker)


if __name__ == "__main__":
    main()
