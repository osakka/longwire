# SPDX-License-Identifier: GPL-3.0-or-later
# A switchboard's name that does not resolve yet (ADR 0116): a node started before the name servers (a service at boot, a container) waits for the
# name, up to 30 s, instead of ending. The name is given in a hosts file of this mount namespace, added 6 s after the node starts.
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
    print(f"-- a switchboard name that resolves only later  (workdir {T})", flush=True)
    hosts = f"{T}/hosts"
    open(hosts, "w").write("127.0.0.1 localhost\n")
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
        time.sleep(6)
        with open(hosts, "a") as f:
            f.write("127.0.0.1 lwtest-switchboard.invalid\n")
    threading.Thread(target=later, daemon=True).start()
    t0 = time.time()
    os.makedirs(f"{T}/A/lw", exist_ok=True)
    A = Node("A", ns, "longwire.hibr", ["up", "--switchboard", f"lwtest-switchboard.invalid:1877/{addr}", "--sock-port", f"{T}/A/p:{T}/A/h",
                                       "--listen", "127.0.0.1:4001", "--cand-loopback"])
    num = until(lambda: A.status()["number"], 40)
    check(num is not None and time.time() - t0 >= 5, f"the node waits for the name and registers once it resolves ({time.time() - t0:.0f} s): {num}")
    check(A.proc.poll() is None, "and it is still running")
    L.finish("resolvewait")


main()
