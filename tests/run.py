# SPDX-License-Identifier: GPL-3.0-or-later
"""The check, one test at a time, timed. The list is the Makefile's `check:` target (one list for `make check` and this).

    python3 tests/run.py                # every test; goes on past a failure; writes build/check-times.tsv
    python3 tests/run.py --failed       # only the tests that failed in the last build/check-times.tsv
    python3 tests/run.py NAME...        # only these (by name: m1, tests/m1.sh, ...)

Each line of build/check-times.tsv: test, result (ok/FAIL), seconds of wall clock, seconds of the machine's CPU spent while it ran (all of it: the
nodes a test starts are not its children once they detach, so the machine's busy time is the measure; read it on a quiet machine), FAIL lines.
Each test's output is in build/check-logs/NAME.log. The exit status is 0 only when every test run passed.
"""
import os, re, subprocess, sys, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TSV = os.path.join(ROOT, "build", "check-times.tsv")
LOGS = os.path.join(ROOT, "build", "check-logs")


def tests():
    out, inside = [], False
    for line in open(os.path.join(ROOT, "Makefile")):
        if line.startswith("check:"):
            inside = True
            continue
        if inside:
            if not line.startswith("\t"):
                break
            m = re.search(r"(tests/[a-z0-9_]+\.(sh|py))", line)
            if m:
                out.append(m.group(1))
    return out


def busy():
    """The machine's busy CPU seconds so far (/proc/stat: everything but idle and iowait)."""
    f = open("/proc/stat").readline().split()[1:]
    v = [int(x) for x in f]
    return (sum(v) - v[3] - v[4]) / os.sysconf("SC_CLK_TCK")


def name(t):
    return os.path.splitext(os.path.basename(t))[0]


def main():
    args = sys.argv[1:]
    todo = tests()
    if args == ["--failed"]:
        bad = [l.split("\t")[0] for l in open(TSV) if "\tFAIL\t" in l] if os.path.exists(TSV) else []
        todo = [t for t in todo if name(t) in bad]
    elif args:
        want = {name(a) for a in args}
        todo = [t for t in todo if name(t) in want]
    os.makedirs(LOGS, exist_ok=True)
    rows, failed = [], 0
    t_all, c_all = time.time(), busy()
    for t in todo:
        n = name(t)
        t0, c0 = time.time(), busy()
        with open(os.path.join(LOGS, n + ".log"), "w") as log:
            cmd = [sys.executable, "-I", t] if t.endswith(".py") else ["sh", t]
            rc = subprocess.call(cmd, cwd=ROOT, stdout=log, stderr=subprocess.STDOUT)
        wall, cpu = time.time() - t0, busy() - c0
        fails = [l.rstrip() for l in open(os.path.join(LOGS, n + ".log"), errors="replace") if l.startswith("FAIL")]
        res = "ok" if rc == 0 and not fails else "FAIL"
        failed += res != "ok"
        rows.append((n, res, wall, cpu, fails))
        print(f"{res:4} {n:14} {wall:7.1f} s wall {cpu:7.1f} s cpu" + (f"   {fails[0][:100]}" if fails else ""), flush=True)
    with open(TSV, "w") as f:
        for n, res, wall, cpu, fails in rows:
            f.write(f"{n}\t{res}\t{wall:.1f}\t{cpu:.1f}\t{' | '.join(fails)}\n")
    print(f"{len(rows)} tests, {failed} failed, {time.time() - t_all:.0f} s wall, {busy() - c_all:.0f} s cpu; times in {os.path.relpath(TSV, ROOT)}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
