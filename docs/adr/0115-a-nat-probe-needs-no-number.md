# 0115 — A NAT probe needs no number

Status: accepted; built in 0.5.82. Before moving the owner's site to a new uplink (double NAT behind a Wi-Fi extender), the site's maintainer needed to know whether that path keeps one public port per socket. A node finds out only after it has registered (the switchboard's main port tells it its address in the registration's answer, the echo port in an `ECHO`), and the owner's switchboard asks for a token: a check meant to be cheap needed a token minted and a number released afterwards.

## Decision

1. **A switchboard answers an `ECHO` on its main port too**, exactly as on its echo port: the address and port it saw the asker at, shorter than the request, within the same echo budget per source and in all (ADR 0052). Nothing else changes on the main port.
2. **`longwire natprobe [HOST:PORT[/KEY]] [--profile NAME]`** sends an `ECHO` from one socket to both ports and compares the answers: the same mapped port is `easy` (one mapping per socket, whatever the destination: hole punching works), a different one `strict` (a new mapping per destination). It needs no identity, no session, no token and no number, and registers nothing. The switchboard is the default profile's unless named. Module: `lw natprobe HOST PORT`, JSON `{"main":…,"echo":…,"nat":…}`.

## Consequences

- An uplink can be checked from any machine on it, before and after a change, with nothing to mint or release.
- The switchboard must run 0.5.82 or later for the main port's answer; an older one leaves the probe saying it had no answer from both ports (no legacy path: the switchboard is updated with the release).
- Tested (`tests/natprobe.sh`): behind a cone NAT easy, behind a symmetric NAT strict with both ports, nothing registered, and no answer said plainly.
