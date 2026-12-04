#!/usr/bin/env python3
"""Differential conformance runner.

Every snippet runs under Tinderbox and under each reference POSIX shell
found on this machine (/bin/sh, dash, bash --posix). A snippet's expected
result is what the reference shells agree on: stdout, whether stderr is
empty, and the exit status. Snippets where the references disagree are
excluded; hand-written ones must name the reason in
tests/conformance/unspecified.txt.

Every snippet runs in its own fresh directory under $TB_SCRATCH, $TMPDIR
or /tmp (the first that exists), with a small fixture of files for
pathname expansion. Nothing outside that directory is touched.
"""
import argparse
import concurrent.futures as cf
import json
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen  # noqa: E402

TIMEOUT = 20


def scratch_root():
    for cand in (os.environ.get("TB_SCRATCH"), os.environ.get("TMPDIR"), "/tmp"):
        if cand and os.path.isdir(cand):
            return cand
    return tempfile.gettempdir()


def find_refs():
    refs = []
    if os.path.exists("/bin/sh"):
        refs.append(("sh", ["/bin/sh"]))
    dash = shutil.which("dash")
    if dash:
        refs.append(("dash", [dash]))
    bash = shutil.which("bash")
    if bash:
        refs.append(("bash-posix", [bash, "--posix"]))
    return refs


def load_cases(directory):
    """Case files: '## name' starts a case; lines until the next header are the script."""
    cases = []
    for fn in sorted(os.listdir(directory)):
        if not fn.endswith(".t"):
            continue
        section = fn[:-2]
        name, lines = None, []
        with open(os.path.join(directory, fn), encoding="utf-8") as f:
            for line in f:
                if line.startswith("## "):
                    if name:
                        cases.append((section, name, "".join(lines)))
                    name, lines = line[3:].strip(), []
                elif name is not None:
                    lines.append(line)
        if name:
            cases.append((section, name, "".join(lines)))
    return cases


def load_unspecified(path):
    reasons = {}
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            for line in f:
                line = line.strip()
                if not line or line.startswith("#"):
                    continue
                key, _, reason = line.partition(":")
                reasons[key.strip()] = reason.strip()
    return reasons


FIXTURE = ["a1", "a2", "b1", "b10", "c.txt", ".hidden", "dir/x", "dir/y.txt", "sp ace"]


def make_dir(root):
    d = tempfile.mkdtemp(prefix="case-", dir=root)
    for rel in FIXTURE:
        p = os.path.join(d, rel)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w") as f:
            f.write(rel + "\n")
    return d


def run_one(argv, script, root):
    d = make_dir(root)
    try:
        path = os.path.join(d, "case.sh")
        with open(path, "w") as f:
            f.write(script)
        env = {"PATH": "/usr/bin:/bin", "HOME": d, "LC_ALL": "C", "TMPDIR": d}
        for k in ("ASAN_OPTIONS", "UBSAN_OPTIONS"):
            if k in os.environ:
                env[k] = os.environ[k]
        try:
            p = subprocess.run(argv + ["case.sh"], cwd=d, env=env, stdin=subprocess.DEVNULL,
                               capture_output=True, timeout=TIMEOUT)
            return (p.stdout.decode("latin-1"), bool(p.stderr), p.returncode,
                    p.stderr.decode("latin-1"))
        except subprocess.TimeoutExpired:
            return ("<timeout>", True, -999, "timeout")
    finally:
        shutil.rmtree(d, ignore_errors=True)


def describe(r):
    return f"exit={r[2]} stderr={'yes' if r[1] else 'no'} stdout={r[0]!r}"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--shell", required=True, help="path to the tinderbox binary")
    ap.add_argument("--random", type=int, default=1500, help="number of generated snippets")
    ap.add_argument("--seed", type=int, default=20261204)
    ap.add_argument("--jobs", type=int, default=3)
    ap.add_argument("--only", help="run only sections whose name contains one of these comma-separated strings")
    ap.add_argument("--json", help="write a summary to this file")
    ap.add_argument("--verbose", "-v", action="store_true")
    ap.add_argument("--show-excluded", action="store_true",
                    help="print every excluded snippet with each reference shell's result")
    args = ap.parse_args()

    shell = os.path.abspath(args.shell)
    refs = find_refs()
    if not refs:
        print("no reference shells found", file=sys.stderr)
        return 2
    root = tempfile.mkdtemp(prefix="tinderbox-difftest-", dir=scratch_root())
    cdir = os.path.join(HERE, "conformance")
    cases = load_cases(cdir)
    unspecified = load_unspecified(os.path.join(cdir, "unspecified.txt"))
    if args.only:
        wanted = args.only.split(",")
        cases = [c for c in cases if any(w in c[0] for w in wanted)]
    if args.random:
        for i, script in enumerate(gen.generate(args.seed, args.random)):
            cases.append(("random-" + script[0], f"r{i}", script[1]))

    def job(case):
        section, name, script = case
        results = {label: run_one(argv, script, root) for label, argv in refs}
        mine = run_one([shell], script, root)
        return case, results, mine

    stats = {}
    failures, undocumented, excluded = [], [], []
    try:
        with cf.ThreadPoolExecutor(max_workers=args.jobs) as ex:
            for case, results, mine in ex.map(job, cases):
                section, name, script = case
                key = f"{section}/{name}"
                st = stats.setdefault(section, {"pass": 0, "fail": 0, "excluded": 0})
                outcomes = {(r[0], r[1], r[2]) for r in results.values()}
                if len(outcomes) > 1:
                    st["excluded"] += 1
                    if not section.startswith("random") and key not in unspecified:
                        undocumented.append((key, results))
                    excluded.append((key, script, results))
                    continue
                want = next(iter(outcomes))
                if (mine[0], mine[1], mine[2]) == want:
                    st["pass"] += 1
                else:
                    st["fail"] += 1
                    failures.append((key, script, want, mine))
    finally:
        shutil.rmtree(root, ignore_errors=True)

    for key, script, want, mine in failures:
        print(f"FAIL {key}")
        if args.verbose:
            print("  script: " + script.strip().replace("\n", "\n          "))
            print(f"  want:   {describe(want)}")
            print(f"  got:    {describe(mine)}")
            if mine[3]:
                print(f"  stderr: {mine[3].strip()[:300]!r}")
    if args.show_excluded:
        for key, script, results in excluded:
            print(f"EXCLUDED {key}")
            print("  script: " + script.strip().replace("\n", "\n          "))
            for label, r in results.items():
                print(f"  {label:10s} {describe(r)}")
    for key, results in undocumented:
        # Reference shells of other versions (for example bash 5 on Linux
        # against bash 3.2 on macOS) can disagree where these did not. Such a
        # case fails the run until its reason is written down.
        print(f"UNDOCUMENTED-DISAGREEMENT {key}")
        for label, r in results.items():
            print(f"  {label:10s} {describe(r)}")
        print(f"  to exclude it, add to tests/conformance/unspecified.txt:  {key}: <reason>")
    total = {"pass": 0, "fail": 0, "excluded": 0}
    print(f"{'section':32s} {'pass':>6s} {'fail':>6s} {'excl':>6s}")
    for section in sorted(stats):
        s = stats[section]
        for k in total:
            total[k] += s[k]
        print(f"{section:32s} {s['pass']:6d} {s['fail']:6d} {s['excluded']:6d}")
    print(f"{'TOTAL':32s} {total['pass']:6d} {total['fail']:6d} {total['excluded']:6d}")
    print("reference shells: " + ", ".join(" ".join(a) for _, a in refs))
    if args.json:
        with open(args.json, "w") as f:
            json.dump({"refs": [l for l, _ in refs], "sections": stats, "total": total,
                       "failures": [k for k, *_ in failures],
                       "excluded": [k for k, *_ in excluded]}, f, indent=1)
    return 1 if failures or undocumented else 0


if __name__ == "__main__":
    sys.exit(main())
