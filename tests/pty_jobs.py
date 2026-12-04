#!/usr/bin/env python3
"""Interactive tests on a pseudo-terminal: job control (process groups,
jobs, fg, bg, wait, kill %n, Ctrl-Z, Ctrl-C) and the line editor.

Synchronisation is by waiting for output markers that only the shell's
evaluation can produce (for example `echo M$((40+2))` prints M42, which
the echoed input line does not contain), with generous timeouts. Only the
shell started here (and its children, through `kill %n`) are signalled.
"""
import os
import pty
import select
import signal
import sys
import tempfile
import time

TIMEOUT = 20.0


class Session:
    def __init__(self, shell, cwd):
        self.pid, self.fd = pty.fork()
        if self.pid == 0:
            os.chdir(cwd)
            env = {"PATH": "/usr/bin:/bin", "HOME": cwd, "LC_ALL": "C", "PS1": "tb$ ", "TERM": "dumb"}
            for k in ("ASAN_OPTIONS", "UBSAN_OPTIONS"):
                if k in os.environ:
                    env[k] = os.environ[k]
            os.execve(shell, [shell, "-i"], env)
        self.buf = b""

    def send(self, s):
        os.write(self.fd, s.encode())

    def expect(self, marker, timeout=TIMEOUT):
        deadline = time.monotonic() + timeout
        m = marker.encode()
        while m not in self.buf:
            left = deadline - time.monotonic()
            if left <= 0:
                raise AssertionError(f"timeout waiting for {marker!r}; output tail: {self.buf[-400:]!r}")
            r, _, _ = select.select([self.fd], [], [], left)
            if r:
                try:
                    data = os.read(self.fd, 4096)
                except OSError:
                    data = b""
                if not data:
                    raise AssertionError(f"eof waiting for {marker!r}; tail: {self.buf[-400:]!r}")
                self.buf += data
        idx = self.buf.index(m) + len(m)
        before = self.buf[:idx].decode("latin-1")
        self.buf = self.buf[idx:]
        return before

    def close(self):
        try:
            self.send("exit\r")
        except OSError:
            pass
        deadline = time.monotonic() + 10
        while time.monotonic() < deadline:
            pid, _ = os.waitpid(self.pid, os.WNOHANG)
            if pid:
                return
            try:
                os.read(self.fd, 4096)
            except OSError:
                pass
            time.sleep(0.05)
        os.kill(self.pid, signal.SIGKILL)
        os.waitpid(self.pid, 0)


def run(shell):
    results = []
    root = os.environ.get("TB_SCRATCH") or os.environ.get("TMPDIR") or "/tmp"
    cwd = tempfile.mkdtemp(prefix="tinderbox-pty-", dir=root)
    open(os.path.join(cwd, "afile"), "w").close()

    def check(name, fn):
        s = Session(shell, cwd)
        try:
            s.expect("tb$ ")
            fn(s)
            results.append((name, None))
        except AssertionError as e:
            results.append((name, str(e)))
        finally:
            s.close()

    def t_basic(s):
        s.send("echo M$((40+2))\r")
        s.expect("M42")

    def t_jobs_kill(s):
        s.send("sleep 30 &\r")
        s.expect("tb$ ")
        s.send("jobs; echo J$((1+1))\r")
        out = s.expect("J2")
        assert "Running" in out and "sleep 30" in out, out
        s.send("kill %1; wait %1; echo K=$((0+$?))\r")
        s.expect("K=143")

    def t_stop_fg(s):
        # The job reads with the shell's `read`, which retries after the
        # stop; macOS cat(1) gives up on the EINTR that a stop leaves behind.
        s.send("sh -c 'echo RDY$((1*7)); read l; echo L=$l'\r")
        s.expect("RDY7")
        s.send("\x1a")
        out = s.expect("tb$ ")
        assert "Stopped" in out, out
        s.send("jobs; echo S$((2+2))\r")
        out = s.expect("S4")
        assert "Stopped" in out and "read l" in out, out
        s.send("fg\r")
        s.expect("read l")
        s.send("two\r")
        s.expect("L=two")
        s.expect("tb$ ")
        s.send("echo FG=$((0+$?))\r")
        s.expect("FG=0")

    def t_bg_wait(s):
        s.send("sh -c 'echo RDY$((2*3)); exec sleep 2'\r")
        s.expect("RDY6")
        s.send("\x1a")
        out = s.expect("tb$ ")
        assert "Stopped" in out, out
        s.send("bg; wait; echo W$((3+3))=$?\r")
        s.expect("W6=0")

    def t_ctrl_c(s):
        s.send("sh -c 'echo RDY$((3*3)); exec cat'\r")
        s.expect("RDY9")
        s.send("\x03")
        s.expect("tb$ ")
        s.send("echo C=$((0+$?))\r")
        s.expect("C=130")

    def t_terminal_owner(s):
        # A foreground job owns the terminal: its process group is the tty's.
        s.send("sh -c 'ps -o pgid= -p $$; ps -o tpgid= -p $$' | tr -d ' ' | uniq | wc -l | tr -d ' '; echo O$((5+5))\r")
        out = s.expect("O10")
        assert "\r\n1\r\n" in out, out

    def t_line_editing(s):
        s.send("cho E$((7*6))\x01e\r")
        s.expect("E42")
        s.send("\x1b[A\r")
        s.expect("E42")
        s.send("ech\t A$((1+2))\r")
        s.expect("A3")
        s.send("cat af\t\r")
        s.send("echo F$((4+4))\r")
        s.expect("F8")

    def t_signal_trap(s):
        s.send("trap 'echo GOT$((9+9))' USR1; kill -s USR1 $$\r")
        s.expect("GOT18")

    for name, fn in [("basic", t_basic), ("jobs and kill %1", t_jobs_kill),
                     ("Ctrl-Z, jobs, fg", t_stop_fg), ("Ctrl-Z, bg, wait", t_bg_wait),
                     ("Ctrl-C", t_ctrl_c), ("terminal ownership", t_terminal_owner),
                     ("line editing, history, completion", t_line_editing), ("trap", t_signal_trap)]:
        check(name, fn)
    failed = 0
    for name, err in results:
        print(("PASS " if err is None else "FAIL ") + name + ("" if err is None else ": " + err))
        failed += err is not None
    try:
        os.remove(os.path.join(cwd, "afile"))
        os.rmdir(cwd)
    except OSError:
        pass
    print(f"pty tests: {len(results) - failed} passed, {failed} failed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(run(os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else "build/tinderbox")))
