#!/usr/bin/env python3
"""Pathological inputs that once crashed Tinderbox (stack overflow or a
fixed-size table), plus one POSIX rule the reference shells disagree on.
Each must finish with the expected status and output, never with a signal. Reference shells are not compared: dash, for one,
crashes on several of these.

usage: python3 tests/robust.py build/tinderbox
"""
import os
import subprocess
import sys
import tempfile

N = 20000


def cases():
    deep = "syntax error: nesting too deep"
    # (name, script, expected status, text that stdout+stderr must contain)
    yield "deep-parens", "(" * N + ":" + ")" * N, 2, deep
    yield "deep-braces", "{ " * N + ":" + "; }" * N, 2, deep
    yield "deep-if", "if :; then " * N + ":" + "; fi" * N, 2, deep
    yield "deep-cmdsubst", "echo " + "$(echo " * N + "x" + ")" * N, 2, deep
    yield "deep-quoted-cmdsubst", "echo " + '"$(echo ' * N + "x" + ')"' * N, 2, deep
    yield "deep-param", "echo " + "${x:-" * N + "x" + "}" * N, 2, deep
    yield "deep-arith-lexer", "echo $((" + "$((" * N + "1" + "))" * N + "))", 2, deep
    yield "unterminated-cmdsubst", "$(" * N, 2, ""
    yield "long-elif-chain", "if false; then :; " + "elif false; then :; " * N + "else echo ok; fi", 2, deep
    yield "arith-parens", "echo $((" + "(" * N + "1" + ")" * N + "))", 2, "nested too deeply"
    yield "arith-unary", "echo $((" + "- " * N + "1))", 2, "nested too deeply"
    yield "arith-assign-chain", "echo $((" + "x=" * N + "1))", 2, "nested too deeply"
    yield "arith-ternary-chain", "echo $((1" + "?1:0" * N + "))", 2, "nested too deeply"
    yield "test-bang-chain", "test " + "! " * N + "x; echo $?", 0, "0"
    yield "test-paren-chain", "test " + "'(' " * N + "x" + " ')'" * N + "; echo $?", 0, "2"
    # The body is expanded in the child that runs cat, as in dash and bash,
    # so the error ends that child only.
    yield "heredoc-deep-param", "cat <<E\n" + "${x:-" * N + "1" + "}" * N + "\nE\necho after", 0, "nested too deeply"
    # Not pathological, but the references disagree, so the differential
    # suite cannot check it: ${x?} in the redirection of an external command
    # must end a non-interactive shell (XCU 2.6.2, 2.8.1). dash exits; bash
    # and older Tinderbox expanded the target in the child and carried on.
    yield "redirect-expansion-error-exits", "cat < ${x?boom}; echo after=$?", 2, "boom"
    # These are valid and must run.
    yield "long-sequence", ":;" * 100000 + " echo ok", 0, "ok"
    yield "long-and-chain", ": && " * 100000 + "echo ok", 0, "ok"
    yield "long-or-chain", "false || " * 100000 + "echo ok", 0, "ok"
    yield "nested-cmdsubst-100", "echo " + '"$(echo ' * 100 + "x" + ')"' * 100, 0, "x"
    yield "long-word", "x=" + "a" * 200000 + "; echo ${#x}", 0, "200000"
    yield "long-pipeline", "echo hi" + " | cat" * 600, 0, "hi"
    yield "pipeline-last-status", "true" + " | true" * 599 + " | (exit 3); echo st=$?", 0, "st=3"


def main():
    shell = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else "build/tinderbox")
    root = os.environ.get("TB_SCRATCH") or None
    failed = 0
    with tempfile.TemporaryDirectory(prefix="tinderbox-robust-", dir=root) as d:
        env = {"PATH": "/usr/bin:/bin", "HOME": d, "LC_ALL": "C"}
        for k in ("ASAN_OPTIONS", "UBSAN_OPTIONS"):
            if k in os.environ:
                env[k] = os.environ[k]
        for name, script, want_st, want_text in cases():
            path = os.path.join(d, "case.sh")
            with open(path, "w") as f:
                f.write(script + "\n")
            try:
                p = subprocess.run([shell, path], cwd=d, env=env, stdin=subprocess.DEVNULL,
                                   capture_output=True, timeout=120)
                out = (p.stdout + p.stderr).decode("latin-1")
                ok = (p.returncode == want_st and want_text in out and "Sanitizer" not in out
                      and "after=" not in out)
                why = f"exit {p.returncode}, output {out[-200:]!r}"
            except subprocess.TimeoutExpired:
                ok, why = False, "timeout"
            print(("PASS " if ok else "FAIL ") + name + ("" if ok else f": {why}"))
            failed += not ok
    print(f"robustness: {failed} failed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
