# 0116 — A node waits for its switchboard's name

Status: accepted; built after 0.5.82. The owner's boxes are containers that start with their host; twice after a cold start the box's longwire ended with "cannot resolve srv-uk-01.itdlabs.net:1877", because the site's name servers (containers too) were not up yet. Its supervisor started it again and the next start connected, but a node should not end for a name the network has not served yet.

## Decision

When the switchboard's name does not resolve at start, the node asks again every 2 s, for up to 30 s, before it says it cannot resolve it ("tried for 30 s") and ends. A name that resolves at once costs nothing; a typo costs 30 s before the plain message.

## Consequences

- A node started with its machine waits for the name servers.
- Beyond 30 s it still ends and says why; its service starts it again (`Restart=always`, a container's supervisor).
- Tested (`tests/resolvewait.sh`): the switchboard's name, absent from a hosts file of the test's own mount namespace, is added 6 s after the node starts; the node registers (0.5.82 ends at once).
