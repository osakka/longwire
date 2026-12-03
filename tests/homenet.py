# SPDX-License-Identifier: GPL-3.0-or-later
# The owner's home, in namespaces with the kernel's own NAT (nft): a Wi-Fi router (gw) NATs its LAN 192.168.14.0/24 to the internet and does not loop
# traffic for its own outside address back in (no hairpinning); br-2 sits on that LAN at .203, NATs the remote-access network 192.168.252.0/24 behind it and
# accepts nothing new from the LAN side; two paired boxes (V1, V2) are on remote-access; the desktop (D) is on the Wi-Fi LAN; the switchboard (S) is outside.
# It times what the owner does: the desktop, a member of the boxes' line, turned off and on, until it is in touch with both boxes (BUG-15), and says
# whether it can be at all (the desktop that could not connect after the uplink move).
import os, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lwtest as L
from lwtest import HIBR, MOD, T, check, sh, nsh, mkns, Node

NFT = os.environ.get("NFT") or "nft"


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


def link(a, aname, aip, b, bname, bip):
    sh(f"ip link add {aname} type veth peer name {bname}")
    sh(f"ip link set {aname} netns {a.pid}")
    sh(f"ip link set {bname} netns {b.pid}")
    nsh(a, f"ip addr add {aip} dev {aname}"); nsh(a, f"ip link set {aname} up")
    nsh(b, f"ip addr add {bip} dev {bname}"); nsh(b, f"ip link set {bname} up")


def nft(ns, rules):
    r = subprocess.run(["nsenter", "-t", str(ns.pid), "-n", NFT, "-f", "-"], input=rules, capture_output=True, text=True)
    if r.returncode:
        raise SystemExit("nft: " + r.stderr)


def main():
    if subprocess.run([NFT, "--version"], capture_output=True).returncode:
        print("skip: no nft (set NFT to an nft binary)")
        return
    print(f"-- the owner's home: desktop on the Wi-Fi, boxes behind br-2's NAT, both behind the Wi-Fi router's  (workdir {T})", flush=True)
    sh("ip link set lo up")
    inet, gw, lan, br2, ra, sbn, dsk, v1, v2 = (mkns() for _ in range(9))
    for x in (inet, gw, lan, br2, ra, sbn, dsk, v1, v2):
        nsh(x, "ip link set lo up")
    # the internet: a router with the switchboard and the Wi-Fi router's outside address on it
    link(inet, "i0", "198.51.100.1/24", sbn, "s0", "198.51.100.10/24")
    nsh(sbn, "ip route add default via 198.51.100.1")
    link(inet, "i1", "203.0.113.1/24", gw, "g0", "203.0.113.2/24")
    nsh(gw, "ip route add default via 203.0.113.1")
    # the Wi-Fi LAN, a bridge in its own namespace: the router, the desktop and br-2's Wi-Fi side
    nsh(lan, "ip link add brx type bridge"); nsh(lan, "ip link set brx up")
    for x, n, ip in ((gw, "g1", "192.168.14.1/24"), (dsk, "d0", "192.168.14.50/24"), (br2, "b0", "192.168.14.203/24")):
        sh(f"ip link add {n} type veth peer name {n}p")
        sh(f"ip link set {n} netns {x.pid}"); sh(f"ip link set {n}p netns {lan.pid}")
        nsh(x, f"ip addr add {ip} dev {n}"); nsh(x, f"ip link set {n} up")
        nsh(lan, f"ip link set {n}p master brx"); nsh(lan, f"ip link set {n}p up")
    nsh(dsk, "ip route add default via 192.168.14.1")
    nsh(br2, "ip route add default via 192.168.14.1")
    # remote-access, a bridge too: br-2's inside and the two boxes
    nsh(ra, "ip link add brx type bridge"); nsh(ra, "ip link set brx up")
    for x, n, ip in ((br2, "b1", "192.168.252.254/24"), (v1, "v0", "192.168.252.2/24"), (v2, "w0", "192.168.252.3/24")):
        sh(f"ip link add {n} type veth peer name {n}p")
        sh(f"ip link set {n} netns {x.pid}"); sh(f"ip link set {n}p netns {ra.pid}")
        nsh(x, f"ip addr add {ip} dev {n}"); nsh(x, f"ip link set {n} up")
        nsh(ra, f"ip link set {n}p master brx"); nsh(ra, f"ip link set {n}p up")
    for x in (v1, v2):
        nsh(x, "ip route add default via 192.168.252.254")
    for x in (gw, br2, inet):
        subprocess.run(["nsenter", "-t", str(x.pid), "-n", "sh", "-c", "echo 1 > /proc/sys/net/ipv4/ip_forward"], check=True)
    # the Wi-Fi router: NAT out, nothing in but answers; no route to remote-access, no hairpin
    nft(gw, "table ip t {\n chain post {\n  type nat hook postrouting priority 100;\n  oifname \"g0\" masquerade\n }\n"
            " chain forw {\n  type filter hook forward priority 0; policy drop;\n  iifname \"g1\" accept\n  ct state established,related accept\n }\n}\n")
    # br-2 as deployed: masquerade out of its Wi-Fi side, and from that side only established and related
    nft(br2, "table ip t {\n chain post {\n  type nat hook postrouting priority 100;\n  oifname \"b0\" masquerade\n }\n"
            " chain forw {\n  type filter hook forward priority 0; policy drop;\n  iifname \"b1\" accept\n  ct state established,related accept\n }\n}\n")

    S = Node("S", sbn, "longwire-switchboard.hibr", ["--registry", "none", "--listen", "198.51.100.10:1877"])
    until(lambda: os.path.exists(S.home + "/sb/seed") and os.path.exists(S.sock), 15)
    addr = subprocess.run([HIBR, "-c", f"mod load {MOD}; lw key address {S.home}/sb/seed"], capture_output=True, text=True).stdout.strip()

    def node(name, ns, ip, policy):
        os.makedirs(f"{T}/{name}/lw", exist_ok=True)
        return Node(name, ns, "longwire.hibr", ["up", "--switchboard", f"198.51.100.10:1877/{addr}", "--sock-port", f"{T}/{name}/p:{T}/{name}/h",
                                                 "--listen", f"{ip}:4000", "--answer", policy])

    def up(x):
        return sorted(p["number"] for p in x.status()["peers"] if p["state"] == "up")

    V1 = node("V1", v1, "192.168.252.2", "known"); n1 = until(lambda: V1.status()["number"], 30)
    V2 = node("V2", v2, "192.168.252.3", "known"); n2 = until(lambda: V2.status()["number"], 30)
    D = node("D", dsk, "192.168.14.50", "ask"); nd = until(lambda: D.status()["number"], 30)
    check(bool(n1 and n2 and nd), f"the boxes and the desktop register through two and one NATs: {n1} {n2} {nd}")
    mk = V1.w.mark()
    V2.cmd("dial", n1)
    V1.w.wait("ring", 30, after=mk); V1.cmd("pickup")
    check(until(lambda: n2 in up(V1), 60) is not None, "the two boxes connect, on their own network")
    mk = V1.w.mark()
    t0 = time.time()
    D.cmd("dial", n1)
    r = V1.w.wait("ring", 30, after=mk)
    V1.cmd("pickup")
    first = until(lambda: n1 in up(D), 120, 0.5)
    check(first is not None, f"the desktop on the Wi-Fi joins the boxes' line by dialling a box ({time.time() - t0:.0f} s): {up(D)}")
    both = until(lambda: len(up(D)) == 2, 180, 0.5)
    check(both is not None, f"and is in touch with both boxes ({time.time() - t0:.0f} s): {up(D)}")
    # what the owner does: off and on, as a member
    D.stop(); until(lambda: D.proc.poll() is not None, 20)
    until(lambda: nd not in up(V1) and nd not in up(V2), 120)
    t0 = time.time()
    D = node("D", dsk, "192.168.14.50", "ask")
    back = until(lambda: len(up(D)) == 2, 240, 0.5)
    took = time.time() - t0
    check(back is not None, f"turned off and on, the desktop is in touch with both boxes again: {up(D)} after {took:.0f} s")
    check(back is not None and took <= 20, f"...within 20 s of starting (BUG-15): {took:.0f} s")
    L.finish("homenet")


main()
