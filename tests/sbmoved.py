# SPDX-License-Identifier: GPL-3.0-or-later
# A silent switchboard's name is looked up again (ADR 0117, BUG-16): the name points at an address where nothing answers when the node starts (as a
# broken chain of name servers answered 10.0.0.1 during an outage), and at the switchboard 20 s later. The node finds it without a restart.
import os, subprocess, sys, threading, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lwtest as L
from lwtest import HIBR, MOD, T, check, sh, Node


def until(fn, timeout=20, step=0.5):
    end = time.time() + timeout
    while time.time() < end:
        try:
            v = fn()
            if v: return v
        except Exception:
            pass
        time.sleep(step)
    return None


def main():
    print(f"-- a switchboard name that pointed at the wrong address  (workdir {T})", flush=True)
    hosts = f"{T}/hosts"
    open(hosts, "w").write("127.0.0.1 localhost\n127.0.0.2 lwtest-switchboard.invalid\n")
    sh(f"mount --bind {hosts} /etc/hosts")
    for d in ("/run/nscd", "/var/run/nscd"):	# a name cache running outside this namespace would read the machine's own hosts file: out of the way
        if os.path.isdir(d):
            os.makedirs(f"{T}/nonscd", exist_ok=True)
            sh(f"mount --bind {T}/nonscd {d}")
    sh("ip link set lo up")
    ns = L.mkns()
    subprocess.run(["nsenter", "-t", str(ns.pid), "-n", "ip", "link", "set", "lo", "up"])
    S = Node("S", ns, "longwire-switchboard.hibr", ["--registry", "none", "--listen", "127.0.0.1:1877"])
    until(lambda: os.path.exists(S.home + "/sb/seed") and os.path.exists(S.sock), 15)
    addr = subprocess.run([HIBR, "-c", f"mod load {MOD}; lw key address {S.home}/sb/seed"], capture_output=True, text=True).stdout.strip()

    def later():
        time.sleep(20)
        open(hosts + ".new", "w").write("127.0.0.1 localhost\n127.0.0.1 lwtest-switchboard.invalid\n")
        with open(hosts, "w") as f:		# written in place: the bind mount follows the file, not its name
            f.write(open(hosts + ".new").read())
    threading.Thread(target=later, daemon=True).start()
    t0 = time.time()
    os.makedirs(f"{T}/A/lw", exist_ok=True)
    A = Node("A", ns, "longwire.hibr", ["up", "--switchboard", f"lwtest-switchboard.invalid:1877/{addr}", "--sock-port", f"{T}/A/p:{T}/A/h",
                                       "--listen", "127.0.0.1:4001", "--cand-loopback"])
    num = until(lambda: A.status()["number"], 80)
    took = time.time() - t0
    check(num is not None and took >= 19, f"the node finds the switchboard at its new address without a restart ({took:.0f} s after it started; the name moved at 20 s): {num}")
    check(took < 70, f"within a lookup round of the name moving ({took:.0f} s)")
    log = open(f"{T}/A.log").read()
    check("now points at 127.0.0.1" in log and "was 127.0.0.2" in log, "and says the switchboard moved: " + next((l for l in log.splitlines() if "points at" in l), "(no line)"))
    check(A.proc.poll() is None, "and it is still running")
    L.finish("sbmoved")


main()
