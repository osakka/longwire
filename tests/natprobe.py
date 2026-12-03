# SPDX-License-Identifier: GPL-3.0-or-later
# `longwire natprobe` (ADR 0115): from behind a cone NAT it says "easy", from behind a symmetric one "strict", with no identity, no session, no token
# and no number; against nothing it says it had no answer. The network is m1's: two sites behind userspace NATs and a public switchboard host.
import json, os, subprocess, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lwtest as L
from lwtest import ROOT, HIBR, MOD, T, check, sh, nsh, mac_of, mkns, Node
from lwnat import Site, Router


def build_net(mode_a, mode_b):
    """site A (mode_a) and site B (mode_b) behind NATs, a public net with the switchboard host"""
    sh("ip link set lo up")
    open("/proc/sys/net/ipv4/ip_forward", "w").write("0")	# only the userspace NAT may move packets
    nsA, nsB, nsS = mkns(), mkns(), mkns()
    sites = []
    for key, ns, rif, vif, rip, vip, pub, mode in [("A", nsA, "rA", "vA", "10.0.1.1", "10.0.1.2", "192.0.2.101", mode_a),
                                                   ("B", nsB, "rB", "vB", "10.0.2.1", "10.0.2.2", "192.0.2.102", mode_b)]:
        sh(f"ip link add {rif} type veth peer name {vif}"); sh(f"ip link set {vif} netns {ns.pid}")
        sh(f"ip addr add {rip}/24 dev {rif}"); sh(f"ip link set {rif} up")
        nsh(ns, "ip link set lo up"); nsh(ns, f"ip addr add {vip}/24 dev {vif}"); nsh(ns, f"ip link set {vif} up")
        nsh(ns, f"ip route add default via {rip}")
        nsh(ns, f"ip neigh replace {rip} lladdr {mac_of(rif)} dev {vif} nud permanent")
        sites.append(Site(key, rif, rip, vip, mac_of(vif, ns), mac_of(rif), pub, mode))
    sh("ip link add rS type veth peer name vS"); sh(f"ip link set vS netns {nsS.pid}")
    sh("ip addr add 192.0.2.1/24 dev rS"); sh("ip link set rS up")
    nsh(nsS, "ip link set lo up"); nsh(nsS, "ip addr add 192.0.2.10/24 dev vS"); nsh(nsS, "ip link set vS up")
    nsh(nsS, "ip route add default via 192.0.2.1")
    for ip in ("192.0.2.1", "192.0.2.101", "192.0.2.102"):
        nsh(nsS, f"ip neigh replace {ip} lladdr {mac_of('rS')} dev vS nud permanent")
    router = Router(sites, "rS", mac_of("rS"), {"192.0.2.10": mac_of("vS", nsS)})
    router.start()
    return nsA, nsB, nsS, router


def probe(ns, *args):
    env = dict(os.environ, HOME=f"{T}/p", LW_DIR=f"{T}/p/lw", LONGWIRE_MOD=MOD)
    os.makedirs(f"{T}/p/lw", exist_ok=True)
    r = subprocess.run(["nsenter", "-t", str(ns.pid), "-n", HIBR, ROOT + "/scripts/longwire.hibr", "natprobe", *args], env=env, capture_output=True, text=True, timeout=30)
    return r.returncode, (r.stdout + r.stderr).strip()


def main():
    print(f"-- longwire natprobe behind a cone and a symmetric NAT  (workdir {T})", flush=True)
    nsA, nsB, nsS, router = build_net("cone", "sym")
    sb = Node("S", nsS, "longwire-switchboard.hibr", ["--registry", "none", "--listen", "192.0.2.10:1877"])
    import time
    for _ in range(100):
        if os.path.exists(sb.sock): break
        time.sleep(0.1)
    rc, out = probe(nsA, "192.0.2.10:1877")
    check(rc == 0 and "is easy" in out and "192.0.2.101:" in out, f"behind a cone NAT: easy, with the public address: {out}")
    rc, out = probe(nsB, "192.0.2.10:1877")
    check(rc == 0 and "is strict" in out and out.count("192.0.2.102:") == 2, f"behind a symmetric NAT: strict, with both mapped ports: {out}")
    n = len(os.listdir(sb.home + "/sb")) if os.path.isdir(sb.home + "/sb") else 0
    st = json.loads(subprocess.run([HIBR, "-c", f"mod load {MOD}; lw status --sock {sb.sock}"], capture_output=True, text=True).stdout or "{}")
    check(st.get("registrations", 0) == 0, f"and the switchboard registered nobody: {st.get('registrations')}")
    rc, out = probe(nsA, "192.0.2.99:1877")
    check(rc != 0 and "no answer" in out, f"against no switchboard it says it had no answer: {out}")
    router.stop = True
    L.finish("natprobe")


main()
