#!/usr/bin/env python3
"""Robustness fuzzer: random input must never crash or hang Tinderbox.

Two generators:
  parse   random bytes and shell-token soup, run with `-n` (parse only, so
          nothing is executed)
  expand  well-formed but deeply nested words (${...}, quotes, $((...)),
          $(printf ...), globs, IFS changes) passed to printf, run with an
          empty PATH so only builtins can run, inside a fresh scratch dir

A run fails if the shell is killed by a signal, exceeds the time limit, or
prints a sanitizer report ("AddressSanitizer", "runtime error:"). Build with
-fsanitize=address,undefined to catch memory errors. Failing inputs are
saved in the scratch directory.

usage: python3 tools/fuzz.py --shell build/tinderbox [--mode parse|expand|both]
                             [--count N] [--seed S] [--jobs J]
"""
import argparse
import concurrent.futures as cf
import os
import random
import shutil
import subprocess
import sys
import tempfile

TOKENS = ["if", "then", "else", "elif", "fi", "while", "until", "do", "done", "for", "in",
          "case", "esac", "{", "}", "!", "(", ")", ";;", ";", "&", "&&", "||", "|", "\n",
          "<", ">", ">>", "<&", ">&", "<>", ">|", "<<", "<<-", "2>", "3<", "$(", "$((", "`",
          "${", "}", "'", '"', "\\", "$", "#", "~", "*", "?", "[", "]", "[!", "=", "x=", "f()",
          "EOF", ":", "echo", "a", "b", "$x", "$@", '"$@"', "$*", "$#", "${x:-", "${#x}",
          "${x%%", "${x##", "))", ")", "))) ", " ", "\t", "$((1+", "<<'E'", "<<E", "E\n"]


def soup(r):
    if r.random() < 0.25:
        n = r.randrange(1, 400)
        return bytes(r.randrange(1, 256) for _ in range(n))
    parts = [r.choice(TOKENS) for _ in range(r.randrange(1, 120))]
    if r.random() < 0.1:
        # a long run of one opener: deep nesting, unterminated or not
        t = r.choice(["$(", "(", "{ ", "$((", "${x:-", '"$(', "if :; then ", "`", "! "])
        parts.append(t * r.randrange(50, 3000))
    if r.random() < 0.05:
        parts.append("a" * r.randrange(10000, 100000))
    sep = r.choice(["", " ", " ", "\n"])
    return sep.join(parts).encode("latin-1", "replace")


def word(r, d=0):
    k = r.randrange(14 if d < 6 else 4)
    v = r.choice("xyz")
    if k == 0:
        return "$" + v
    if k == 1:
        return "'" + r.choice(["", "a b", "*", "\\", "$x"]) + "'"
    if k == 2:
        return r.choice(["lit", "a*", "[!a]*", "\\*", "~", "~/x", "x=~", "\\\\", "?"])
    if k == 3:
        return '"$@"' if r.random() < 0.5 else "$*"
    if k == 4:
        return '"' + word(r, d + 1).replace('"', "") + '"'
    if k == 5:
        op = r.choice([":-", "-", ":=", "=", ":+", "+", "#", "##", "%", "%%", ":?"])
        return "${" + v + op + word(r, d + 1) + "}"
    if k == 6:
        return "${#" + v + "}"
    if k == 7:
        return "$((" + arith(r, d + 1) + "))"
    if k == 8:
        return "$(printf '%s' " + word(r, d + 1) + ")"
    if k == 9:
        return "`printf x" + v + "`"
    if k == 10:
        return word(r, d + 1) + word(r, d + 1)
    if k == 11:
        return '"${' + v + ':-' + word(r, d + 1) + '}"'
    if k == 12:
        n = r.randrange(1, 30)
        return "$(" * n + "printf y" + ")" * n
    return "$(printf '%s' \"" + word(r, d + 1).replace('"', "'") + "\")"


def arith(r, d):
    if d > 8 or r.random() < 0.3:
        return r.choice(["1", "x", "0x10", "010", "-3", "y", "(2)"])
    op = r.choice(["+", "-", "*", "/", "%", "<<", ">>", "&", "|", "^", "&&", "||", "<", "==", "=", "+="])
    a, b = arith(r, d + 1), arith(r, d + 1)
    if op in ("/", "%"):
        return "(" + a + ")" + op + str(r.randrange(1, 9))
    if op in ("=", "+="):
        return "x" + op + "(" + a + ")"
    if op in ("<<", ">>"):
        return "(" + a + ")" + op + str(r.randrange(0, 8))
    return "(" + a + ")" + op + "(" + b + ")"


def expansion_script(r):
    lines = []
    for v in "xyz":
        lines.append(v + "='" + r.choice(["", "a b", "*", "1", "x::y", "  "]) + "'")
    lines.append("set -- " + " ".join(r.choice(["a", "'b c'", "''", "*"]) for _ in range(r.randrange(4))))
    if r.random() < 0.5:
        lines.append("IFS='" + r.choice(["", ":", " :", "x"]) + "'")
    for _ in range(r.randrange(1, 5)):
        lines.append("printf '<%s>' " + " ".join(word(r) for _ in range(r.randrange(1, 4))) + "; printf '\\n'")
    if r.random() < 0.2:
        lines.append("cat <<EOF\n" + word(r) + " " + word(r) + "\nEOF")
    return ("\n".join(lines) + "\n").encode()


def run(shell, mode, data, scratch, timeout):
    d = tempfile.mkdtemp(prefix="fz-", dir=scratch)
    try:
        for f in ("a1", "b2", "c.txt"):
            open(os.path.join(d, f), "w").close()
        env = {"PATH": os.path.join(d, "no-such-dir"), "HOME": d, "LC_ALL": "C"}
        for k in ("ASAN_OPTIONS", "UBSAN_OPTIONS"):
            if k in os.environ:
                env[k] = os.environ[k]
        path = os.path.join(d, "in.sh")
        with open(path, "wb") as f:
            f.write(data)
        argv = [shell, "-n", path] if mode == "parse" else [shell, path]
        try:
            p = subprocess.run(argv, cwd=d, env=env, stdin=subprocess.DEVNULL,
                               capture_output=True, timeout=timeout)
        except subprocess.TimeoutExpired:
            return "timeout"
        err = p.stderr.decode("latin-1")
        if p.returncode < 0:
            return f"signal {-p.returncode}"
        if "AddressSanitizer" in err or "runtime error:" in err or "LeakSanitizer" in err:
            return "sanitizer: " + next(l for l in err.splitlines()
                                        if "Sanitizer" in l or "runtime error" in l)
        return None
    finally:
        shutil.rmtree(d, ignore_errors=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--shell", required=True)
    ap.add_argument("--mode", default="both", choices=["parse", "expand", "both"])
    ap.add_argument("--count", type=int, default=2000)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--jobs", type=int, default=3)
    ap.add_argument("--timeout", type=float, default=20)
    args = ap.parse_args()
    shell = os.path.abspath(args.shell)
    scratch = tempfile.mkdtemp(prefix="tinderbox-fuzz-", dir=os.environ.get("TB_SCRATCH") or None)
    modes = ["parse", "expand"] if args.mode == "both" else [args.mode]
    cases = []
    for i in range(args.count):
        r = random.Random(args.seed * 7919 + i)
        mode = modes[i % len(modes)]
        cases.append((i, mode, soup(r) if mode == "parse" else expansion_script(r)))
    bad = 0
    with cf.ThreadPoolExecutor(args.jobs) as ex:
        futs = {ex.submit(run, shell, m, data, scratch, args.timeout): (i, m, data) for i, m, data in cases}
        for fu in cf.as_completed(futs):
            i, m, data = futs[fu]
            res = fu.result()
            if res:
                bad += 1
                keep = os.path.join(scratch, f"fail-{m}-{i}.sh")
                with open(keep, "wb") as f:
                    f.write(data)
                print(f"FAIL {m} #{i}: {res} (input saved as {keep})")
    print(f"{args.count} inputs, {bad} failures")
    if not bad:
        shutil.rmtree(scratch, ignore_errors=True)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
