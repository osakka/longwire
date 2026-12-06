# 0117 — A silent switchboard's name is looked up again

Status: accepted; built after 0.5.84 (BUG-16). On 2026-12-06 the site lost its way out for about 12 minutes, name lookups included. Its two boxes were restarted during it: the switchboard's name first did not resolve (the node ended, [ADR 0116](0116-a-node-waits-for-its-switchboards-name.md), and was started again), then resolved to 10.0.0.1, a wrong answer from the broken chain of name servers, where it is 178.23.161.47. The node looked the name up once, as it started, and dialled 10.0.0.1 until a person restarted it, 45 minutes after the network was back.

## Decision

While the switchboard has been silent for 15 s (no session), the node looks its name up again, and again every 30 s, and at once when its road changes ([ADR 0061](0061-a-changed-road-is-found-at-once-and-a-lost-one-is-waited-out-quietly.md)). An answer that differs from the address it dials moves it there: the handshake starts at once, without the back-off the old address earned, the `switchboard-moved` event says from where to where, and `switchboard-silent` is said again if the new address is silent too. A lookup that fails keeps the address the node has. A node with a session never looks again: the address that works is not second-guessed.

The worker cannot look a name up itself. Its sandbox ([ADR 0062](0062-the-node-can-make-only-the-system-calls-it-needs.md)) makes no new local socket (a name service's daemon is reached over one) and loads no library (a name service module is one), and a lookup that waits on a dead name server blocks for seconds, which the loop that carries the line must not. So a small process does it, forked by `lw start` before the node loads any key: it drops every capability, closes everything but its end of a socket pair (its standard streams go to /dev/null, in a session of its own), answers one HOST:PORT at a time, and ends when the worker's end closes. An embedded node (the app) has no sandbox and no process of its own: there it is a thread.

The same applies to a switchboard worker's registry (`--registry`): the same peer, the same timer.

## Consequences

- A node whose switchboard's name was answered wrongly, or that moved, finds it again within about 45 s of the right answer being served, without a restart.
- A node whose jack takes everything (ADR 0045) and has lost its switchboard may not reach a name server at all (the lookups go into the line, which is down): it keeps the address it has, as before.
- One more process per node, holding no key and no capability, idle but for a lookup every 30 s while the switchboard is silent.
- Tested (`tests/sbmoved.sh`): the switchboard's name, in a hosts file of the test's own mount namespace, points at an address where nothing answers when the node starts, and at the switchboard 20 s later; the node registers without a restart (0.5.84 never does).
