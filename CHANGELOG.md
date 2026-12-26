# Changelog

What changed, newest first. The reasons are in [docs/adr](docs/adr/README.md); what is still to come is in
[docs/ROADMAP.md](docs/ROADMAP.md). `git log` is the full history.

## 0.5.87

- The Android app has its picture in F-Droid's list too, the telephone it has on
  the phone.

## 0.5.86

**The Android app comes from the packager,** as the packages do: built from the version tag, signed and published, with an address the F-Droid app can follow, so a phone gets each new version by itself.

**The Android app has a new signing key.** A phone with an earlier one keeps it, without updates, until it is removed and the new one installed; write down the 33 words first. Restoring from them has not been tried on a phone yet.

Nothing else changed since 0.5.85. A release is a tag now, and `packaging/release.sh` and `packaging/android-release.sh` are gone.

## 0.5.85

Published: hibr-apps 5de62da, hibr-apt a52e2d0, hibr-rpm 44c8f5e, hibr-arch 94ce88f.

**A box finds its switchboard again when the switchboard's name was answered wrongly** (BUG-16, reported by the site): a node looked the name up only as it started, so a wrong answer during an outage (10.0.0.1) was dialled for good. While the switchboard is silent its name is now looked up again every 30 s, by a helper process without keys or capabilities, and a new answer is dialled at once (`switchboard-moved`; [ADR 0117](docs/adr/0117-a-silent-switchboards-name-is-looked-up-again.md)).

## 0.5.84

Published: hibr-apps 709ba13, hibr-apt f5ce2f3, hibr-rpm f2264cf, hibr-arch 2d84c9a.

**The rest of longwire uses hibr's own functions too** (LW-25): the Control Panel pane, the launcher and the root helpers (jack, site) no longer run grep, chmod, dirname, sleep or `id -u`; `id -un`/`id -nG`, `stat` (owner, type, size) and the network programs stay.

**Publishing is one command**: `packaging/release.sh VERSION` (catalogue, packages, app, CHANGELOG, tag, the app on the forge), `--dry-run` to check first.

**The Android app is published on the forge**: each release's signed APK on its release (`packaging/android-release.sh`), and only the newest kept.

## 0.5.83

Published: hibr-apps de34b10, hibr-apt 581c17e, hibr-rpm 417d70f, hibr-arch 1f34bdf. Verified by one timed run of the whole check (`tests/run.py`): 76 of 76, 35 min wall.

**A pair forms in seconds** ([ADR 0109](docs/adr/0109-two-boxes-named-to-each-other-pair-by-themselves.md)): with `--pair`, both boxes dialled each other, and only 30 s after start; now the one with the lower number dials as soon as it has its number. `pairauto` pairs in 4 s, not 34.

**`tests/run.py`**: the check one test at a time, timed (wall and CPU), going on past a failure, with a rerun of only what failed.

**A repeated line hello is answered** ([ADR 0113](docs/adr/0113-one-line-and-one-key-whatever-the-timing.md)): a member reconnecting on a peer record the other end kept could stay up but unlinked, taking no line key, eviction or admit; the other end now says its hello again, as a reply. `longwire status` shows each peer's `linked`. Found by `evictsync` (it now passes 8 of 8).

**A node waits for its switchboard's name** ([ADR 0116](docs/adr/0116-a-node-waits-for-its-switchboards-name.md)): a name that does not resolve at start is asked again every 2 s for up to 30 s, so a box started before its site's name servers no longer ends with "cannot resolve". Test `resolvewait`.

## 0.5.82

Published: hibr-apps 620e8e4, hibr-apt 64d3697, hibr-rpm 5fef0bd, hibr-arch 021e437.

**The scripts use hibr's own functions instead of outside programs** (LW-25; needs hibr 0.99.570): `grep`, `cat`, `head`, `tail`, `sed`, `tr`, `od`, `dirname`, `date`, `sleep`, `chmod` and `id -u` are gone from both scripts; `ip`, `resolvectl`, `pkexec`, `qrencode`, `nohup`, `hostname -f`, `stat` and `chown` stay. Tests that are root in their namespace run the installed hibr (root hibr loads modules only from its installed folder).

**The owner's home network is a test** (`tests/homenet.sh`, needs `nft`): a desktop on a Wi-Fi LAN and two paired boxes behind a second NAT on that LAN (br-2: masquerade out, nothing new in), both behind a router that does not hairpin, and the switchboard outside, with the kernel's own NAT. The desktop joins, meshes and, turned off and on, is back with both boxes in about 1 s: the layout alone neither slows nor stops a connect.

**`longwire natprobe`** ([ADR 0115](docs/adr/0115-a-nat-probe-needs-no-number.md)): this network's NAT, easy or strict, asked of the switchboard's two ports from one socket, with no identity, token or number; the switchboard answers an `ECHO` on its main port too (update the switchboard with this release). Test `natprobe`.

**The pane, menu bar item and strip module are tested on hibr's real desktop as it runs them from 0.99.560** (each in a process of its own, hibr ADR 0050): `tests/hosted.sh` installs them as the catalogue does and drives a desktop session through hibr's screen harness; the in-process checks it replaces in `tests/pane.sh` and `tests/bar.sh` sourced the files into the desktop, which 0.99.560 refuses. The rate check that used the desktop's own clock went with them; the pane test still checks the rates with a stub clock.

**Members retell their line key every 20 s** ([ADR 0113](docs/adr/0113-one-line-and-one-key-whatever-the-timing.md)): told only at a link, a newer key could be missed by a member still to link back, and the line stayed on two keys (found by `evictsync` in a run against hibr 0.99.560).

**A box says its role from the start** ([ADR 0114](docs/adr/0114-a-box-says-its-role-from-the-start.md)): the standby of a pair said nothing until it had once been active (the owner's vpn-1 on 0.5.81); now each box says active or standby once it has listened, and at every change.

## 0.5.81

Published: hibr-apps b117dad, hibr-apt 7b44b60, hibr-rpm 0b01317, hibr-arch 55e4a52.

**One line and one key, whatever the timing** ([ADR 0113](docs/adr/0113-one-line-and-one-key-whatever-the-timing.md)):
- **The newest line key wins**: an eviction's new key reached only the members in touch; the owner's two boxes, on one line, held different keys, so they could not hear each other on their segment and the Switchboard window drew no line between them. Members now tell each other their key (with when it was made) at every link, and pass a newer one on. `longwire peers` shows `key_fp`, a one-way fingerprint, equal on members that agree.
- **Two dials at once end on one line** (BUG-13): a node holds its other line handshakes until the first line has come. Test `linerace` (the first box behind a slow link; 0.5.80 ends on two lines).

**The repository is public**: the README names it (the site's forge, mirrored to <https://github.com/osakka/longwire>), the IANA notes give the specification's public addresses, and the polkit actions' vendor link points at the public mirror instead of the site-only forge.

**The Control Strip module's width is written out** (for hibr's ADR 0050: the desktop reads a module's registration as data): one cell, and the drawing asks for two with `cs_modwidth` where the glyph set draws the telephone in two, so a glyph-set change resizes it; needs hibr 0.99.555.

**The packages install on Debian 12 again** (BUG-14): the deb is built in Debian 12 (`packaging/deb/build-bookworm.sh`, rootless podman), so it needs glibc 2.34, not 2.38; the build refuses a binary that needs more than 2.36, and the libc dependency covers lw-dhcp as well as the module.

## 0.5.80

Published: hibr-apps 4eeb55b, hibr-apt 557280d, hibr-rpm 2d3be12, hibr-arch 53fb260.

Cleaning up after the owner's boxes moved to a new host:
- **A member on the line's own record is let in by itself, and its admit is repaired** ([ADR 0107](docs/adr/0107-a-member-on-the-record-is-let-in-and-its-admit-repaired.md)): the desktop's calls were refused with "the admit is for another node"; a member that has it on record now lets it in and makes it a new admit (`admit-repaired`, `by`). Test `admitheal` (it fails on 0.5.79 with the owner's message).
- **Everything through the line goes out by the lease's router** ([ADR 0108](docs/adr/0108-everything-through-the-line-goes-out-by-the-lease-router.md)): with `--everything --dhcp` and no `--via`, `lw-dhcp --table` points the jack's table at the lease's router (state `bound ADDR via ROUTER`; the Control Panel's Way out names it), and back to the member that shares when the lease is gone. Test `dhcpnet` extended.
- **`--pair NUMBER`: two headless boxes pair by themselves** ([ADR 0109](docs/adr/0109-two-boxes-named-to-each-other-pair-by-themselves.md)). Test `pairauto`.
- **An eviction reaches the members that were away** ([ADR 0110](docs/adr/0110-an-eviction-reaches-the-members-that-were-away.md)). Test `evictsync`.
- **A member sees a pair as one** ([ADR 0111](docs/adr/0111-a-member-sees-a-pair-as-one.md)): each box says whether it is active or standby; `longwire show` prints the pair in one line, the Control Panel shows each box's role. Dialling either box is enough.
- **A box whose card is gone ends** instead of spinning at 85% of a core (`port-lost`; its service starts it again: [ADR 0112](docs/adr/0112-a-box-whose-card-is-gone-ends.md)). Test `portlost`.
- **`longwire-switchboard release NUMBER`** ([ADR 0106](docs/adr/0106-the-operator-releases-a-number.md)). Test `sbrelease`.

## 0.5.79

Published: hibr-apps 2441fa4, hibr-apt f5fda67, hibr-rpm 61d2edc, hibr-arch 5a5a72a.

**A node follows its boxes to a new line** ([ADR 0105](docs/adr/0105-a-node-follows-its-boxes-to-a-new-line.md)): when the boxes move to a new host with a new line, a desktop or phone on the old line, with nobody of it in touch, joins the new line the first time a person dials a new box (`line-left`); with a member of its old line up it stays, as before. Test `moveline`; the desktop-that-asks test also runs behind a 0.5.69 switchboard (`SBROOT`).

**The reason for an admit that is for another node names both keys**: *the admit is for another node: it names XXXXXXXX, the caller is YYYYYYYY* (the first eight hex digits of each), so it can be seen whose admit it is.

**The battery saver keeps one lost keep-alive in hand** (BUG-11, [ADR 0104](docs/adr/0104-the-battery-saver-keeps-one-lost-keep-alive-in-hand.md)): its keep-alive is 35 s, not 55 s, so one lost packet no longer lets a box erase the session (a box waits 76 s).

## 0.5.78

**The jack's DHCP client works on a real root start** (ADR 0102): 0.5.77's `lw-dhcp` ended at once and silently on a real machine (it closed its system calls without first setting `no_new_privs`; the test ran only inside a user namespace, where that is not needed). Fixed, tested as real root, and the helper now waits for the client to say it is up and says plainly if it does not (`failed: ...`).

**A founder makes its own admit again** ([ADR 0103](docs/adr/0103-a-founder-makes-its-own-admit-again.md)): the owner's vpn-1, which founded the line, sent an admit made out for another node, so its calls were never let in by themselves (the new reason message said so) and a desktop waited about a minute for its own call to get through. A founder now checks its own admit at start and makes it again if it does not verify (`admit-repaired`); a member that cannot says `admit-bad`.

Published: hibr-apps fc7ba12, hibr-apt fc10054, hibr-rpm a698a1c, hibr-arch c73810e.

## 0.5.77

**One DHCP client for the phone and the desktop** ([ADR 0102](docs/adr/0102-one-dhcp-client-for-the-phone-and-the-desktop.md)): a jack no longer starts `dhclient`, `dhcpcd` or `udhcpc`, each with its own flags and retry and a hook; it runs `lw-dhcp`, the phone's client in a program of its own: asks until a server answers, renews, sends the machine's name, refuses a lease that is not a LAN's, and puts on the jack the address and nothing else. Its reading half is nobody under the engine's system-call filter; the half that has the privilege applies one checked message. Tests `dhcpnet` (a real interface), `jack`, `leaf`.

**A desktop keeps who may speak for the network** (BUG-12, [ADR 0101](docs/adr/0101-who-may-speak-for-the-network-is-kept-for-thirty-days.md)): after a restart a desktop refused every DHCP answer (it had asked for nobody) and stayed on a 169.254 address while static worked. The numbers dialled and the boxes vouched for, that are members of the line, are now kept in the state directory for thirty days, and the line's founder counts as chosen, so the other box of a pair is trusted at once. Also: the jack's helper no longer prints a pid-file error when a client of ours has just gone. Test `trust`.

Published: hibr-apps d1bbb72, hibr-apt 07d0686, hibr-rpm ded953d, hibr-arch 80595c9.

## 0.5.76

**A ring says why a member was not let in** ([ADR 0100](docs/adr/0100-a-ring-says-why-a-member-was-not-let-in.md)): a call from a member of the line that the node cannot let in by itself now says why (`why` in the ring event, and in `longwire watch`), where it only asked for `longwire pickup`; tests `admitwhy` and `meshask`.

**The jack's DHCP client asks again within half a minute** (ADR 0088): its configuration says `timeout 20; retry 10;`, so a jack that came up while the line carried nothing no longer waits five minutes on a 169.254 address.

Published: hibr-apps 3ed4c5b, hibr-apt 5fc7366, hibr-rpm 4703a10, hibr-arch df16355.

## 0.5.75

**A sleeping phone and a long keep-alive no longer lose the line** (BUG-10, [ADR 0099](docs/adr/0099-a-sleeping-phone-and-a-long-keep-alive-do-not-lose-the-line.md)): a node's heartbeat to its switchboard is at most 30 s apart, so presence there does not lapse with the battery saver (test `presence`); and the app holds a wake lock and a wifi lock while the line is on, with a switch to turn it off, so a phone with the screen off keeps sending its keep-alives; and the engine counts time with the clock that runs through suspend.

**The phone carries IPv6** (LW-9, [ADR 0098](docs/adr/0098-the-phone-carries-ipv6.md)): the adapter makes an address from the far LAN's router advertisement (SLAAC), answers neighbour solicitations, resolves neighbours, and carries IPv6 both ways; the app puts the address and its route in the tunnel. Checked against a stand-in IPv6 router, including what must not change the address; not tried on a phone.

Published: hibr-apps 95b7432, hibr-apt be57aae, hibr-rpm 07e4a9a, hibr-arch 2600bc6.

## 0.5.74

**A member that refuses the mesh is called every six hours** (LW-13, [ADR 0097](docs/adr/0097-a-member-that-refuses-the-mesh-is-called-every-six-hours.md)): a member that has refused three of the mesh's calls (a phone) is called less and less often, up to every six hours; the line's members show `declined`.

**A number is picked from the contacts** (LW-12, [ADR 0096](docs/adr/0096-a-number-is-picked-from-the-contacts.md)): *Add a number from your contacts* opens the system's picker and adds a contact's Longwire number (nine digits) to the numbers to dial, with no permission to read the contacts.

**The phone's failover decisions are tested** (LW-18): which number to call, how long to wait, when to give up, and that a dead first number with a survivor carrying the line is not a failure now live in `Failover` and are driven on a JVM (`tests/failover.sh`, 18 checks).

**The app opens the system's kill switch** (LW-11, [ADR 0095](docs/adr/0095-the-kill-switch-is-the-systems-and-the-app-opens-it.md)): a *Kill switch* card says what Android's Always-on VPN with *Block connections without VPN* does and opens the system's VPN settings, where the person turns it on for Longwire.

**The Switchboard window brackets a site's boxes** (LW-17, [ADR 0093](docs/adr/0093-a-site-is-one-bracket-in-the-switchboard-window.md)): the boxes of one site are one bracket down the left edge, so a pair is seen at a glance. The pair test now pins ADR 0092: the phone's lease in under 15 s and sessions with both boxes. A vouch resets the mesh's wait toward that box, so a leaf calls the other box of its pair at once (LW-19).

**A phone learns the other box of a pair** (LW-16, [ADR 0094](docs/adr/0094-a-phone-learns-the-other-box-of-a-pair.md)): the engine's `partners` word lists the boxes a dialled box vouched for, the app keeps them (shown as *learned* on the Line card, with **Forget learned numbers**, and dropped after thirty days unseen) and tries them when the box it dials is dead, so a restart with one box down still reaches the pair.

Published: hibr-apps c48d893, hibr-apt a4dc2f0, hibr-rpm 3542efd, hibr-arch 45e8846.

## 0.5.73

**A phone that dials one box of a pair gets its address again** ([ADR 0092](docs/adr/0092-a-leaf-keeps-the-other-box-of-a-pair-too.md)): the 0.5.71 leaf role kept a session with the box the phone dialled only, and when that was the standby box of a pair (which forwards nothing) the phone stayed at "asking its network for an address". The leaf now also keeps the other box of the pair, which the box it dialled vouches for. The pair test's phone is a leaf, as the app's is, so the test covers it.

Published: hibr-apps 9b78061, hibr-apt 437b82b, hibr-rpm 831e3b7, hibr-arch a07ba56.

## 0.5.72

**The phone's identity is kept in the Android Keystore, and its 33 words are shown** (LW-10, [ADR 0091](docs/adr/0091-the-phones-seed-lives-in-the-keystore.md)): the seed is encrypted by a key that cannot leave the keystore and goes to the engine in memory; no plaintext seed file is made (an install from before has its seed taken in once, keeping its number). An **Identity** card shows the 33 words and restores a phone from them. The retry and give-up settings are three dropdowns. Test `seedmem`. The keystore code has not been run on a phone.

Published: hibr-apps 6f55552, hibr-apt fc6a1a5, hibr-rpm d21854e, hibr-arch 7f588b3.

## 0.5.71

**The phone keeps only the sessions it asked for** (LW-3, [ADR 0087](docs/adr/0087-a-leaf-keeps-only-the-sessions-it-asked-for.md)): the phone's engine is a *leaf*: it does not dial the other members of its line, and it refuses a ring from any it did not ask for, so in a line of five it holds the sessions of the numbers in its list and no more. `longwire up --leaf on` does the same on a machine; test `leafline`.

**The jack tells the router the machine's name** (LW-5, [ADR 0088](docs/adr/0088-the-jack-tells-the-dhcp-server-the-machines-name.md)): the DHCP client started on a jack is told the machine's host name, whichever client it is, so the router lists the lease under it.

**The profile and the pane carry the DHCP guard** (LW-7): the profile keys `dhcp_guard` and `dhcp_server` (the command line's `--dhcp-guard` and `--dhcp-server`) are kept, passed to the node and to the site node, and shown in the Control Panel as *Who may answer DHCP* and *DHCP servers*.

**A member may not claim an address our LAN holds** (LW-6, [ADR 0090](docs/adr/0090-a-member-may-not-claim-an-address-our-lan-holds.md)): an ARP or neighbour-discovery message from a member that says it holds an address a host of the node's own LAN said it holds in the last two minutes is refused, counted (`drop_claim`) and reported (`address-claim`); test `claim`.

Published: hibr-apps 2c6c830, hibr-apt fb8d146, hibr-rpm f6e183e, hibr-arch 0426120.

## 0.5.70

**The app shows its version, and the mesh is calmer** (tickets LW-1 and LW-2 of the new [backlog](docs/BACKLOG.md); [ADR 0085](docs/adr/0085-the-mesh-calls-an-absent-member-less-and-less-often.md)): the main screen says `longwire 0.5.70 (5070)`. A member of a line called every member it had no session
with once a minute, for ever, and the switchboard saw each call; the wait now grows from 8 seconds to a quarter of an hour (four calls an hour to a member that is away, not sixty), and a change of network puts it back to nothing. Not run on a phone.

**The Switchboard window shows a pair as a pair** (LW-8, [ADR 0086](docs/adr/0086-the-switchboard-window-shows-a-pair-as-a-pair.md)), the owner's question about vpn-1 and vpn-2: a splice box in a site group tells its switchboard which it is (active or standby) and who it is paired with; the window lists the two together,
each row says its role and its partner (`active with 353-768-703`), and the heading counts the sites. Display only, in memory, and `--site-info off` on a box says nothing.

The window and the Control Panel pane change their kept settings with `dt_set` (hibr 0.99.554, ADR 0050), so those two entries now require hibr 0.99.554. The panel test now allows an entry's `site` and `with` (numbers only), still no address and no key. Docs audit: README status, roadmap, operating (pairs, phones), quickstart, troubleshooting, security, threat model, the backlog's bugs; [IANA](docs/IANA.md) is the application for the service name and port.

Published: hibr-apps f697954, hibr-apt cd1479a, hibr-rpm af914c8, hibr-arch 45e5bf4.

## 0.5.69

**The phone has backup numbers, and gives up by its own limits** ([ADR 0084](docs/adr/0084-the-phone-has-backup-numbers-and-gives-up-by-its-own-limits.md)), for using a second server: *Numbers to dial, in order* takes several (the first, then the next after two tries, the one that answers first next time; the screen says which),
every number in the list may answer the phone's DHCP (the new control word `asked`), an invitation can carry the list (`token invite --dial A,B`), and **Turn off by itself after** limits a line that does not come back by a number of failed tries or a time, with a notification when it does. Not run on a phone.

Published: hibr-apps 6b87ed0, hibr-apt 58110eb, hibr-rpm 9a0ba68, hibr-arch cf888ce.

## 0.5.68

**Two boxes on one segment are one site, and a bridge carries no control frames** ([ADR 0083](docs/adr/0083-a-pair-of-boxes-is-one-site-and-a-bridge-carries-no-control-frames.md)), from the owner's question about a second server beside vpn-1, checked against a real bridge.
Found and fixed: **spanning tree, LLDP, LACP and Cisco's CDP/PVST+ were tunnelled across the line** (they now cross in neither direction); **two boxes that both forward looped** (a frame that comes round is recognised by its bytes and dropped, and a member that does it
is a segment-mate that carries nothing to or from the LAN for a minute; the `loop-guard` event); and **the DHCP guard would have broken a client's lease through the other box of a pair** (a box now tells its members which boxes share its segment, `SITE`, and a member
that asked for it lets them answer). New counters `drop_ctrl` and `drop_echo`. New tests on a real kernel: `m2b` (both boxes forwarding), `m2c` (a second box joins through a switchboard while a host broadcasts, both key orders), `m2d` (a phone-style client gets and renews its lease through the pair, and after one box is stopped).

Published: hibr-apps 10368ab, hibr-apt c399f77, hibr-rpm 6db8140, hibr-arch d1f53b3.

## 0.5.67

**Dial by name** ([ADR 0082](docs/adr/0082-a-name-is-dialled-from-the-address-book.md)), the owner's option A: `longwire dial NAME` calls a person by the name in your address book (hibr's Contacts, 0.99.553 or later; it answers
from the local copy and never waits on the network). A card has a longwire number if it has a phone like `312-884-076`, or a note line `longwire lw1…` (the address wins). One person is dialled and named; nobody, or more than one, is said and listed.
`longwire contact find NAME` and `contact add NAME NUMBER|lw1…` read and write the cards, and a ring shows the name your book gives the caller beside the caller's own claim. Without `contacts` or a synced book it says so.

Published: hibr-apps 64004e8, hibr-apt 23aa897, hibr-rpm 25f6a73, hibr-arch e44e3df.

## 0.5.66

**The phone tries again when the network comes back** ([ADR 0081](docs/adr/0081-the-phone-tries-again-when-the-network-comes-back.md)), the owner's question about the back-off: the app listens for the system's word that the network changed or came back,
forgets the wait it had earned and tells the engine (the new control word `road`: tell every peer, redo handshakes that were backing off, register again); and the **longest wait** between redials is a setting (30 s, 2 min, 10 min). The Switchboard window's two token
notices are if/else (no `dt_notep` status is tested). Not run on a phone.

Published: hibr-apps 766e3a9, hibr-apt c7d3fa6, hibr-rpm dcf8565, hibr-arch 2eb54b5.

## 0.5.65

**DHCP snooping for the line** ([ADR 0080](docs/adr/0080-only-a-member-we-asked-for-may-speak-for-the-network.md)), the owner's question: a DHCP reply, a DHCPv6 reply or a router advertisement from a member this node did not ask for is refused, before anything
is learned from it, through priority tags and extension headers; counted (`dhcp_guarded`) and said (`dhcp-blocked`). On for a splice, a jack and a phone; `--dhcp-guard auto|on|off`, and `--dhcp-server KEY` to name a member that may. **The phone**: the tunnel hand-over now
waits long enough for the engine's idle sleep and says whether it was taken (the app keeps the old tunnel if not, and closes it only after the engine has let go); an invitation link asks before replacing what is set and is refused while the line is up; redials back off. Not run on a phone.

Published: hibr-apps 465f9fa, hibr-apt 2e07bc6, hibr-rpm 365903d, hibr-arch c07255e.

## 0.5.64

**The phone says who it is joined to** ([ADR 0079](docs/adr/0079-the-phone-says-who-it-is-joined-to.md)), the owner's remarks on 0.5.63: a prettier logo (the rotary telephone with its handset on the cradle and the dial's finger holes); no more
"Home": the card is **Line** (the switchboard and the **number to dial**), and the invitation's option is `token invite --dial NUMBER` (it was `--home`; the link's parameter is `dial=`); the notification says
`Connected to 312-884-076 · sb.example.org:1877` instead of an address and a gateway. The phone's saved number is asked for once again. Not run on a phone.

Published: hibr-apps 3b88437, hibr-apt 3ec96b2, hibr-rpm f82d9ed, hibr-arch a61fbc5.

## 0.5.63

**A phone with a face, a logo and a battery** ([ADR 0078](docs/adr/0078-a-phone-with-a-face-a-logo-and-a-battery.md)), the owner's asks. The app has a logo (the classic rotary telephone with the wire hanging under it,
`brand/app-icon.svg`) and a new screen (a coloured status card, one big button, a Home card, light and dark). Always on: the engine sleeps a second at a time when idle instead of waking ten times a second, the app looks every five
seconds with the screen off, keys are renewed every five minutes, there is a **Battery saver** switch (keep-alive 55 s) and a card that asks Android to let it run in the background. In the desktop pane the **Address** is a choice,
**dhcp** or **fixed**. **`longwire-switchboard show`** prints the switchboard's address, port and the commands that name it; `token invite` takes the port by itself. The phone tells the DHCP server **its own name** (made into a host name) instead of "longwire" to every router. Not run on a phone.

Published: hibr-apps 907f236, hibr-apt 72e1509, hibr-rpm ea9a0fc, hibr-arch bb6bed8.

## 0.5.62

**A phone is enrolled by a link** ([ADR 0077](docs/adr/0077-a-phone-is-enrolled-by-a-link.md)), the owner's idea: `longwire-switchboard token invite --host HOST:PORT [--home NUMBER] [--name TEXT]` makes one token and prints a
`longwire://enroll?...` link (and a QR code in the terminal if `qrencode` is installed; the packages suggest it). The phone opens it from a message, an email or its camera, and the app fills in its form, turning nothing on, and
refuses anything that is not what such a link carries. The switchboard's key is read from its seed, never copied by hand. Not run on a phone.

Published: hibr-apps bcb6445, hibr-apt ad3eb8f, hibr-rpm 7e7c206, hibr-arch 415b4f3.

## 0.5.61

**The Android app** ([ADR 0076](docs/adr/0076-the-phone-is-a-member-with-an-adapter-and-an-app.md), [guide](docs/ANDROID.md)), the owner's request: a phone joins a line as a member through Android's own VPN. `engine/member.c` is the adapter
(a MAC of its own, a DHCPv4 client that asks the far LAN for the address, ARP, IPv4 wrapped and unwrapped), a node with the port `member`, run *embedded* on a thread of the app's process (`android/jni.c`); the app
(`android/app/`, Java) builds the tunnel from the lease, dials home, and builds it again when the address moves. `sh android/build-apk.sh` builds the APK, signed only with the owner's key. **Built and tested on Linux
(`tests/leaf.sh`, `tests/leafnet.sh`); not run on a phone.** IPv6, the one-session leaf role, the Keystore and a recovery phrase are planned (M6). Nothing changes for desktops and switchboards.

Published: hibr-apps ac1fc97, hibr-apt 12769be, hibr-rpm 3c98445, hibr-arch 42b2e99.

## 0.5.60

**The Switchboard window says what matters** ([ADR 0075](docs/adr/0075-the-switchboard-window-says-what-matters.md)), the owner's remarks: the heading was the switchboard's own key cut to 30 characters, which no one can read or use.
It now names the switchboard, its short code, uptime, policy and **version** (the switchboard's status carries it); one line in the warning colour says what is wrong (bans in force, handshakes refused as replays: a node
whose clock was set back; no short code) and nothing when nothing is; the whole address is one key away (`a`, Node > Copy Switchboard Address); and **Compact** (`m`, View > Compact, kept) leaves out the graphs.

- **The engine is built for Android by TCC** (`android/build-native.sh`, [ADR 0074](docs/adr/0074-tcc-builds-the-engine-for-android.md)): an arm64 library, its crypto and unit tests correct under emulation; not run on a phone yet. The
  two small changes in the engine (`getrandom` by system call below Android 9, `LINE_MAX`) do nothing elsewhere.

Published: hibr-apps 4d08dce, hibr-apt 06e48ab, hibr-rpm 822aa30, hibr-arch 9378922.

## 0.5.59

**Name servers say so when they cannot be asked** ([ADR 0073](docs/adr/0073-name-servers-say-so-when-they-cannot-be-asked.md)). On a machine without systemd-resolved a profile's name servers were set nowhere, and nothing said so
where a person looks: `longwire show` mentioned names only with everything through the line, and the helper's line scrolled by. Now `longwire show` says, whenever the node holds a jack and the profile has name
servers, whether names go through the line from them, or that they are not set on the jack (turn longwire off and on), or that systemd-resolved is not installed and names go to the machine's own server; and the pane
says it on the row below Name servers. **The deb and the rpm suggest systemd-resolved** (they do not depend on it: installing it changes how the whole machine resolves names, and a package must not do that by itself).

Published: hibr-apps 654c5d1, hibr-apt bb28bfd, hibr-rpm 95b5467, hibr-arch dc1a4ea.

## 0.5.58

**Every dropdown in the pane is one declared list** ([ADR 0072](docs/adr/0072-every-dropdown-in-the-pane-is-one-declared-list.md)), the owner's decision. The six dropdown rows (Profile, Attach, When a call rings, Phone Style, and the
Node row) declare their list once with hibr 0.99.534's `cp_choice`: a click or enter opens it on the value in force, ticked, and the arrows step through the same list. The pane's own `longwire_drop`, its `dt_droplist`
calls and the arrows' `cp_next` stepping are gone. **The pane needs hibr 0.99.534 or later.** Tested with stand-in panel functions; not seen on a real desktop.

Published: hibr-apps 205f697, hibr-apt 94d38bd, hibr-rpm deac85f, hibr-arch 95ba007.

## 0.5.57

**Nodes no longer lose their registration until the switchboard is restarted** ([ADR 0071](docs/adr/0071-a-switchboard-never-starts-a-handshake-to-a-node.md)). A switchboard whose session with a node was
still valid ten seconds after the node should have rekeyed it (a lost handshake datagram, a laptop that slept, a roam) began a handshake of its own that it could never finish, and then ignored the node's own
handshakes for good when its key id was the lower one: about half the nodes, always the same ones, until the service was restarted. **Update the switchboard** (the fault is in it; nodes are not changed in the
part that matters).

- **A switchboard never starts a handshake to a node, and always answers one.**
- **A registered node that was refused waits for its next session** (it asked again every 6 s, 2 strikes each, which is a ban in half a minute and then up to a day).
- **The status counts the silent drops**: `hs_replay` (a node whose clock was set back looks like this) and `hs_crossed`, on a node and on a switchboard.

Published: hibr-apps 5600dc5, hibr-apt 8833120, hibr-rpm c28f226, hibr-arch 9b29d7d.

## 0.5.56

**The classic phone is two cells under Blit's glyphs** ([ADR 0070](docs/adr/0070-the-classic-phone-is-two-cells-under-blits-glyphs.md)). With Phone Style: Classic the menu bar item and the Control Strip module draw
Blit 0.3.57's two-cell rotary telephone in each state (off, waiting, on, ringing), and the strip module is two cells wide. It reads `GL[phoneoffcw]` and the rest, which hibr's glyph table has to map; until it does, and
in every other glyph set, the one-cell classic phone is drawn as before. Tested with stand-in glyph tables; not seen on a real desktop.

Published: hibr-apps 65bda32, hibr-apt 4b74b6d, hibr-rpm 89641fd, hibr-arch 532c2db.

## 0.5.55

**A third independent read is answered** ([ADR 0069](docs/adr/0069-the-member-a-newcomer-joined-through-is-held-to-an-admit-too.md)). It found no memory-safety bug in the splitting of control messages, and three
gaps in the admit gate on lines with an operator:

- **The member a newcomer joined through is held to an admit too**: it shows its admit to the newcomer, and nothing it sends counts until it holds (a hub that was no longer a member could keep a newcomer on a line of its own).
- **A revoked founder stays revoked after a roll**: the revocation of the founder is kept for good (a member that missed it could take the founder back once a roll made it too old to keep).
- **A line key from a member that has not shown its admit is not taken.**

Published: hibr-apps e2d9ed8, hibr-apt 41de460, hibr-rpm 52b8857, hibr-arch 144c8ba.

## 0.5.54

**A RING with an admit is sent in two parts to a node that says it can take two** ([ADR 0068](docs/adr/0068-a-ring-with-an-admit-is-sent-in-two-to-a-node-that-says-it-can-take-two.md)). A RING for a
call between line members was a datagram of 1.47 to 1.5 KB, which a 1500-byte path carries as two IP fragments and a path that drops fragments does not carry. A node now says in its `REGISTER` that it
can put two parts back together, and its switchboard splits to it from 1428 bytes; a node that has not been updated says nothing and gets the datagram it always got, so there is no order in which
nodes and switchboards must be updated.

Published: hibr-apps 311bc89, hibr-apt 2bce561, hibr-rpm 520447f, hibr-arch 0f46dcc.

## 0.5.53

**A line of 12 to 16 members works** ([ADR 0067](docs/adr/0067-a-control-message-too-big-for-one-session-message-is-sent-in-two.md)). The line message that tells a newcomer who is on the line was never sent
once the line had 12 members (it is more than one session message holds, and nothing said so): the 12th, 13th and 14th member were listed by the founder and held no line. A control message that
does not fit one session message is now sent in two parts, as a frame is, and put back together; one that fits is sent whole, as before. `tests/bigline.sh` makes a line of 14 (it fails on 0.5.52).

Published: hibr-apps 1d51c9f, hibr-apt 92dbf7e, hibr-rpm f0d92f9, hibr-arch f3fdfcc.

## 0.5.52

**A member shows its admit before anything it sends counts, and a second independent read is answered** ([ADR 0066](docs/adr/0066-a-member-shows-its-admit-before-anything-it-sends-counts.md)).
A fresh reviewer read 0.5.51 and reported seven findings; each fix has a test.

- **A member without a good admit is off the line**, not disconnected and called again: until its admit is shown and holds, nothing it sends counts (no frame, no relay, no exit), and after 20 s it is removed.
  Before, a copied key with an ended admit got the line in repeating windows.
- **A DHCP lease must be a private address with a mask of 8 to 30 bits.** A mask of 128.0.0.0, or an address like 8.8.8.8, let a DHCP server on the line capture the machine's traffic.
- **A full revocation list refuses newcomers only**, and a member's eviction of a key that is not on the line is not recorded.
- **An old eviction does not put a re-admitted key off the line** again, and on a line with an operator a key is in or out by the admit it shows.
- **A clock that jumps forward stops the pruning of evictions** instead of forgetting them all.
- **No new local socket once the node is up** (the way to a user's session bus is closed).
- **A node keeps the admit it was given**: a `LINE` carrying a different one is not taken.

Published: hibr-apps 779009d, hibr-apt f63bdeb, hibr-rpm cf521f5, hibr-arch e39b473.

## 0.5.51

**An admit has an end, and a revocation does not outlive it** ([ADR 0065](docs/adr/0065-an-admit-has-an-end-and-a-revocation-does-not-outlive-it.md)), the second half of what the 0.5.48 read left open.
*Behaviour change: every operator's admit made before 0.5.51 is void (the layout changed, and no older one is read): sign new ones once.*

- **An operator's admit ends**: `longwire operator admit FILE LINEID NODE [DAYS]` (1 to 400, default 90). A member is held to the end of the admit it showed; one that has ended, or
  was never shown within 20 s of the session, is off the line (`member-expired`). A node is told at 14, 3 and 1 day before its own admit ends (`admit-expiring`, the pane, the status),
  and when it has ended it is quiet (`admit-ended`) until `longwire renew ADMIT` gives it a new one.
- **Revocations are kept exactly as long as they can matter**, never dropped to make room (it was the oldest of 32, which let that key's old admit back). The list is 256; a full one
  refuses new admits and says so (`revocations-full`, the status, the pane).
- **`longwire operator roll FILE LINEID`** and **`longwire roll ROLL`**: no admit made before the roll is good any more, and every older eviction can go. The tool for a full list.
- The founder's own admit (the root of a line) and the admits of lines without an operator are held to no end.

**Update the switchboard first:** since 0.5.50 a node will not get a bundle from a switchboard older than 0.5.50 (its HELLO request is padded; ADR 0064), so a node on 0.5.50 or later has no dial tone against one on 0.5.49 or older.

Published: hibr-apps f1c9a24, hibr-apt 08b04d0, hibr-rpm 80c3891, hibr-arch 1a06af3.

## 0.5.50

**A member's record is a claim, and the way out is never "the lowest number"** ([ADR 0064](docs/adr/0064-a-members-record-is-a-claim-and-the-way-out-is-never-the-lowest-number.md)),
the first half of what the 0.5.48 read left open. Each fix has a test that fails without it.

Published: hibr-apps 3e91df6, hibr-apt 0630067, hibr-rpm d8ee8b5, hibr-arch b9748e4.

- **A signing key we hold the bundle of is the bundle's.** A record made by another member can no longer put its own key in place of a member's (which could lock out a later member or make a forged
  eviction count); evictions are checked against the session's bundle.
- **A number is one key's.** A mesh call answered under a number by another key than its record's is dropped (`member-mismatch`).
- **The exit is not chosen by number order** (any member can offer itself with a low number). The one named in Through, if its number is pinned to its key here, or the only one that offers; with
  several and none named, none is used and the pane says why. *Behaviour change.*
- **HELLO answers no more than it is sent**: a request is as long as the bundle it asks for, a short one is unanswered.

## 0.5.49

**The node is closed to what it does not need, and an independent read of every input boundary is answered** ([ADR 0062](docs/adr/0062-the-node-can-make-only-the-system-calls-it-needs.md),
[ADR 0063](docs/adr/0063-inputs-are-bounded-by-the-way-they-are-written.md)). The reviewer was given the code, not the author's conclusions. Each fix below has a test that fails without it.

- **A sandbox.** After the node has opened everything it needs and dropped its capabilities, a seccomp filter limits it to the system calls its loop makes: it cannot start a program, make a
  process, trace, mount, make memory executable, open a raw socket or lift the filter (the first such call ends it). It is not an option and has no switch; the status, `longwire show` and
  the pane (*Containment*) report what is in force, asked of the kernel. Confining the files it can reach (Landlock) is not built: this machine's kernel has none, so it could not be tried.
- **The status could be written past its buffer** by a node with 13 or more peers (a member can add members): every JSON writer is now bounded, the buffer holds the worst case (32 peers, 32 calls,
  a line of 16: under 18 KB of 32 KB), and the control socket never writes more than it holds. A test under the bounds checker fails on the old engine.
- **A DHCP server on the line could install a default route** through the vendor's script (option 121 reached its exit hook): the script now runs from an allowlist environment, and dhcpcd is told
  not to ask for or believe routes, name servers, host name or MTU. No list of what to remove.
- **A member could put the site's other box in standby** with a valid probe over the line: the site boxes' own EtherType is dropped from the line. **A member could take a local host's address**
  by claiming it: a host that spoke in the last 10 s keeps it. **An eviction dated years ahead** is refused. **A switchboard's refusal text** shows no control character. **As root, the launcher**
  uses only the machine's copy of the script. **`lw07` and `lw7`** can no longer share a table, and the site helper refuses `.` and `..`. **Forwarding for the exit's way out** no longer opens
  it to whoever is on its far side.
- The pane has a *Containment* section; none of it is a control. The setting is not offered because containment that can be turned off is not containment.
- Not done, and written in SECURITY: line member records are claims from whichever member sent them (a forged number can win the exit's choice); admits never expire and revocations are a bounded list;
  a handshake's time is not checked against the clock; HELLO answers 125 times what it is asked; Landlock.

*Published:* the catalogue (`hibr-apps` `4650297`) and the packages (`hibr-apt` `28b8e34`, `hibr-rpm` `43b1467`, `hibr-arch` `a09cf55`). `make check` passed (999 checks).

## 0.5.48 (never published on its own: folded into 0.5.49)

**A changed network is found again in seconds, and a lost one costs nothing** ([ADR 0061](docs/adr/0061-a-changed-road-is-found-at-once-and-a-lost-one-is-waited-out-quietly.md)).
Before, a node that moved to another network or lost its network learned it only when its sessions died of silence (three keepalives, 76 s by default), and only noticed it
with everything through the line on and only while packets flowed; and after an outage every member retried in step.

- **The node watches its network always**, once a second, with or without everything through the line. A change is said to everyone at once (the switchboard, every live session,
  from the new address, so the far end follows it), and every handshake and redial that was backing off tries now. Measured on the real kernel in namespaces: an idle node that
  changes address is reached again in about 1 s (it was up to three keepalives).
- **No network, no noise**: when the network is gone (no default route and no address on a device that is up) the node sends nothing and retries nothing (1 datagram in
  half a minute, where it was a handshake every few seconds), and reconnects the moment one is back: the line was back in 1.5 to 2.3 s in eight runs in a row.
- **Retries are cheap and spread**: 2, 4, 8, 16 s, then every 30 s, each by 75 to 125 %, so members that lost the same network do not retry in step.
- **A call that waits for the switchboard lives and dies with its session**, and a mesh call (a member dialling a member) waits 12 s, not 65: a member that dialled a node during
  its outage was stuck "dialing" it for a minute after it was back (found by the network test, one run in four).
- It is said: `road-changed` (`changed`, `down`, `back`) in the terminal, `road` in the status, a *Network* row in the pane while there is none, and `show`.
- Not changed: a peer gone silent is still found after three keepalives; with everything through the line a lost network still lets the machine's own traffic out (a kill switch
  is a separate decision). Tested in `tests/road.sh` (about four minutes).

## 0.5.47

**The pane shows whose password connecting asks, and where to change it** ([ADR 0060](docs/adr/0060-the-pane-shows-the-password-setting-and-never-writes-it.md)). Whether
connecting prompts is a polkit setting kept by Administrative Access, and nothing in longwire showed it. The pane now reads that setting (read-only) and shows
*Password to connect* (and *Password for everything* when it applies): *an administrator's password*, *your own password*, *none (group G)* when you are in G, or *not
allowed*; its row opens Administrative Access, the one place to change it. Longwire never writes it. To connect and disconnect with no prompt: choose no password for your
*No Password, Just Me* (hibr 0.99.444 or newer; its `ACTION user NAME -` line is read too) there, for both permissions. Tested in `tests/pane.sh`.

*Published:* the catalogue (`hibr-apps` `8ee00a8`) and the packages (`hibr-apt` `5231d9e`, `hibr-rpm` `e822517`, `hibr-arch` `012fea3`). `make check` passed (943 checks).

## 0.5.46

**Name servers work with routes, not only with Send everything** ([ADR 0059](docs/adr/0059-name-servers-without-everything.md)). The `dns` in a profile was set on the
jack only while everything went through the line, so routes to a far network with its own name servers (`routes = 192.168.15.0/24`, `dns = 192.168.15.200,...`)
had no effect on names. Now `dns` applies either way; without everything each server must be one the line reaches (the jack's network or a route), which `longwire
jack` and Turn on say before any password and the root helper refuses otherwise. The pane's *Name servers* row is always there for a jack, and `longwire show` names
the servers in use. Tested in `tests/jack.sh` and `tests/pane.sh`.

*Published:* the catalogue (`hibr-apps` `caa6577`) and the packages (`hibr-apt` `70901c3`, `hibr-rpm` `48dea45`, `hibr-arch` `c4b11ae`). `make check` passed (936 checks).

## 0.5.45

**Connecting and disconnecting can need no password, without that also letting anyone reroute the machine** ([ADR 0058](docs/adr/0058-the-device-and-the-whole-machine-are-two-permissions.md)).
Everything the jack needs root for went through one polkit action, so allowing it with no password also allowed sending the whole machine's traffic through the line
and sharing its internet. Now there are two: *Set up the network device longwire uses on this computer (its address and routes)* (`org.longwire.jack`,
`/usr/lib/longwire/jack`) and *Send all of this computer's traffic through longwire, or share its internet* (`org.longwire.everything`, the same helper installed as
`/usr/lib/longwire/jack-everything`). Run as `jack`, the helper refuses everything through the line and sharing, and still takes them away again. Set the first to no
password in Control Panel > Administrative Access to connect and disconnect, routes or not and with `keep_jack = no`, without being asked. Update the package: it
carries the new helper and action. Tested in `tests/jack.sh` and `tests/pkg.sh`.

Also: the pane's Turn on with routes but no Gateway no longer starts quietly without them (it found nothing to do, so the helper never said what was missing); it
now asks `longwire jack`, which says routes need a gateway, before any password. The safety phrase's two failure messages say "the other end" (the end that commits
is the lower key id, not whoever dialled). The documentation and the manual pages are brought up to date with everything from 0.5.39 on.

*Published:* the catalogue (`hibr-apps` `5df81d6`) and the packages (`hibr-apt` `9b90610`, `hibr-rpm` `2ca6d51`, `hibr-arch` `21222a5`). `make check` passed (933 checks).

## 0.5.44

**Prompts say whose password, and every dialog fits.** The pane's password dialog always said "the administrator's (root) password", even when polkit was
asking for the person's own (Control Panel > Administrative Access decides which), so the right password was easy to get wrong. It now reads the account polkit
names on its own "Authenticating as:" line and says it in the title: *Password for Omar Sakka (osakka)*, or *Root's password*; the Switchboard window's token
prompt does the same. hibr's dialogs are one line and cut what does not fit; every question's hint and every confirmation in the pane, the menu bar and the
Switchboard window is now short enough for one (the ring: "447-120-933 (Alice) rings. Pick up? It joins your network."), with the detail kept in the docs.
Tested: the dialog's title from polkit's line, for one's own account and for root, and the ring in one short line (`tests/pane.sh`).

*Published:* the catalogue (`hibr-apps` `2ec6afa`) and the packages (`hibr-apt` `19549c0`, `hibr-rpm` `67a46eb`, `hibr-arch` `72111f0`). `make check` passed (922 checks).

## 0.5.43

**A refused password is said as one.** When polkit did not accept the password for the jack or site helper, the pane said "Could not make the jack" and the terminal
showed pkexec's "This incident has been reported". Now both say that the password was not accepted (or the step was cancelled) and that nothing changed, and point to
Control Panel > Administrative Access and a new TROUBLESHOOTING entry: polkit 126 checks passwords in a sandboxed service with its PAM file in `/usr/lib/pam.d`, where
an LDAP account can be refused that sudo accepts; `pkexec true` asks for an administrator and is no test of it; and how to make the jack as root meanwhile. Run as root,
the `longwire` launcher says why it does not use a script installed for a user (that user could change it) and names the jack helper to run instead.

*Published:* the catalogue (`hibr-apps` `806b0ce`) and the packages (`hibr-apt` `60d4420`, `hibr-rpm` `deef449`, `hibr-arch` `82ebd36`). `make check` passed (920 checks).

## 0.5.42

**Routes and name servers are lists you can type as you like, and a wrong one is named before any password.**

- The pane's Routes and Name server fields deleted every space, so `192.168.150.0/24 10.20.0.0/16` became one run-together "network"; the profile check only looked at
  the characters, let it through, and the root helper refused it after the password: "Could not make the jack". Now `longwire profile set`, which the pane uses too, is
  the one place these are checked: entries are split on commas, spaces or semicolons, each is checked as a real network (its first address, a prefix of 8 to 32, never the
  default route) or address, a wrong one is named, and the list is kept with commas. The pane passes what was typed and shows lists with a space after each comma.
- **Several name servers**: `dns` takes up to three (`dns = 1.1.1.1,9.9.9.9`, or with spaces), given to systemd-resolved on the jack together and in order; the pane's
  row is *Name servers*.
- Routes with no gateway were dropped quietly, and routes with a DHCP address were refused only after the password. Both are now said by `longwire jack` (and Turn on)
  before anything is asked: routes need a gateway on the line and a fixed address.
- Tested: the profile check and the pane with spaces, commas, semicolons and a run-together entry (`tests/pane.sh`), several name servers on the jack and the refusals
  (`tests/jack.sh`).

*Published:* the catalogue (`hibr-apps` `5e46bb5`) and the packages (`hibr-apt` `8ffc84a`, `hibr-rpm` `4c15770`, `hibr-arch` `8c37d9c`). `make check` passed (918 checks).

## 0.5.41

**Send everything through the line no longer stops a node from starting.** With *Send everything through the line* on, `longwire on` failed with "cannot resolve"
the switchboard's name: the engine attached the jack first, and a jack that takes everything takes the name lookup too, with no call up yet to carry it. The
switchboard's name is now looked up before the jack is attached (`tests/exit.sh` checks the order: a name that cannot be looked up fails with the port never
opened). The script read the status twice where it checks a node that is starting, and a node that was failing could be gone between the two reads ("hibr: json:
malformed input"); it reads it once.

**The safety phrase belongs to the session: calls no longer end themselves** ([ADR 0057](docs/adr/0057-the-safety-phrase-belongs-to-the-session.md)). The exchange was
started per call, with the call's direction as the roles and its kind deciding whether a phrase was wanted. Two members that dialled each other at once, or a person's call
to a member whose session had dropped (admitted by the line at the other end), left one end waiting for a phrase the other was not giving, and since 0.5.38 that ended the
call after five seconds. Now one exchange per peer starts in one place when its session is up; the end with the lower key id commits, which both ends decide alike; every
session reached through a switchboard has a phrase, a fellow member's and a relayed one included (status `sas`: `agreed`, `pending`, or `none` for a peer named by its
bundle); an end gets 10 s of retries, and is judged as refusing only if it is still talking in the second half of them (one that went silent
is reported lost, as before). The `sas` event and each peer carry `mesh`, and the desktop interrupts only for calls a person made or answered. Tested: the roles,
the one start and crossed calls (`tests/sas.sh`), a relayed session agreeing at both ends (`tests/m3b.sh`), `tests/m1.sh`, where it showed, run repeatedly.

**A token is spent only once its node has a number, and a slow policy no longer bans anyone.** The switchboard's script took a token out of its file and then answered
the engine, which waited 2 s for it. A script slower than that (a busy machine) had its answer dropped: the token was gone, the node had no number, and each retry was
refused for want of a token and struck until the node was banned. Now an accept answers with what happened (`{"registered":"NUMBER"}` or `{"refused":"WHY"}`), and the
script looks a token up, answers, and spends it only on `registered`; the engine waits 10 s for a verdict, and refusing because none came earns no strike.

*Published:* the catalogue (`hibr-apps` `d6412ac`) and the packages (`hibr-apt` `39d011a`, `hibr-rpm` `7cf64bb`, `hibr-arch` `ff897aa`). `make check` passed (910 checks).

## 0.5.40

**Built for hibr's module ABI 17.** hibr 0.99.430 refuses a module built for ABI 16 ("abi 16, shell expects 17"), which the engine of 0.5.39 and earlier is: after
updating hibr, longwire would not start. The engine is rebuilt against 0.99.430, which the packages now require (`HIBR_MIN`); nothing else changed. Update hibr and longwire
together.

*Published:* the catalogue (`hibr-apps` `4b1efd7`) and the packages (`hibr-apt` `358f61e`, `hibr-rpm` `c8d03bd`, `hibr-arch` `bfc7aab`). `make check` passed (898 checks).

## 0.5.39

**A member can share its internet, and sending everything through the line needs no gateway typed in** ([ADR 0056](docs/adr/0056-a-member-can-share-its-internet.md)).
Update every node together.

- **Share this machine's internet**: `longwire exit on` (profile key `exit = yes`, the pane's *Share this machine's internet*). The jack helper turns forwarding on for the jack and
  the machine's own way out, and adds an nftables table of the jack's own that masquerades the line's network out, lets only answers back, and keeps the line off the machine's other
  networks; it is undone exactly when sharing stops. It needs a fixed address on the jack and `nft` (packages now suggest nftables). The node tells every member, inside the session,
  every 10 s (`M_EXIT`).
- **Send everything with no gateway**: `everything = yes` with no `gateway` goes out through the member that shares its internet: the only one, the lowest number, or the one named
  in `exit_through`. The jack's table points at a gateway no machine has (169.254.77.1, its MAC fixed by the helper), and the node hands those frames to the chosen exit's session with
  the exit's MAC: the gateway is a member's key, so no other member can take it over by claiming an address. With no exit, nothing goes out through the line, and `show`, `watch`, the
  pane (*Way out*) and the `exit` event say so. A fixed address or a DHCP lease on the jack both work. `gateway` still works as before, for a router on the line.
- **Name server**: the pane's row appears as soon as everything goes through the line, and says plainly that, left empty, this machine's own name server sees every name looked up.
  Any resolver works (`dns = 1.1.1.1`): it is asked through the exit.
- **Picking up says what it means**: the ring, in the pane and in the terminal, says that picking up adds the caller to your network, where it stays and reconnects by itself until
  evicted.
- Tested: the exit in the engine with real nodes (`tests/exit.sh`: frames reach only the chosen exit, with its MAC; two exits; the exit going; refusals), on the real kernel in
  namespaces (`tests/exitnet.sh`: the client's table and fixed neighbour, fail-open; the exit's forwarding and masquerade, the line kept off its LAN, nothing let in, undone
  exactly; needs `nft`), the helper's refusals (`tests/jack.sh`), the pane (`tests/pane.sh`). Not tried: a real tap under a real node end to end, a real exit on the internet.

*Published:* the catalogue (`hibr-apps` `b250788`) and the packages (`hibr-apt` `846e622`, `hibr-rpm` `03bb702`, `hibr-arch` `3523a14`). `make check` passed (898 checks).

## 0.5.38

**No legacy and no backwards compatibility** ([ADR 0055](docs/adr/0055-no-legacy.md)). Update every node and switchboard together.

- **One safety phrase**: the committed eight words. The old six-word phrase is gone, and with it `--allow-legacy-phrase`, the `legacy_phrase` profile key and `--require-sas` (each is now an
  unknown option or key). A direct call whose other end does not do the exchange is ended. A mesh call to a fellow member, and a relayed call between members, are admitted by the line and
  show no phrase; the pane says *not needed: admitted by your line*, and each peer in the status has `sas`: `agreed`, `pending` or `line`.
- **One echo port**: the switchboard's own + 2747. The answer on the port + 1, `--echo-legacy`, and the node's second probe are gone. A switchboard on `--listen 1877` answers ECHO on 4624
  only: open it in its firewall.
- **Fields kept only for old readers are gone**: `phrase` in the `ring` and `connected` events and in each call of the status, `legacy` in the `sas` event, the peers and `who`.
- **The release bump touches only version strings** (`packaging/bump.sh`): it had been rewriting versions mentioned in prose, in comments and manual pages, at every release.
- Tested: the phrase without a fallback (`tests/sas.sh`), a relayed call with no phrase (`tests/m3b.sh`), the events and status without the old fields (`tests/m1.sh`, `tests/pane.sh`), the echo port alone.

*Published:* the catalogue (`hibr-apps` `44a6062`) and the packages (`hibr-apt` `75ba507`, `hibr-rpm` `5d04298`, `hibr-arch` `2701a0f`). `make check` passed (843 checks).

## 0.5.37

*Published:* the catalogue (`hibr-apps` `eaabcb8`) and the packages (`hibr-apt` `13782e1`, `hibr-rpm` `3f9f44e`, `hibr-arch` `eec06db`). `make check` passed (843 checks).

- **`longwire verify`: check a call's safety phrase by typing the other end's words** ([ADR 0054](docs/adr/0054-a-phrase-is-checked-by-typing-the-other-ends-words.md)). `longwire verify` lists each call, its phrase,
  and whether it is verified; `longwire verify NUMBER word word …` compares the words the other end shows with this end's (any case, any spacing): **a match is recorded** with the number's key
  (`show` and the pane say *verified*), **a difference ends the call and forgets the key**. On a server you cannot see, like a site node in a container, that one command in its console, with the
  words read off your own screen, is the whole check. The pane has a **Verify…** row under each call's phrase until it is verified.
- Tested on two real nodes (`tests/bar.sh`): the list, a match typed in capitals with commas, `show` and the pane marking it, a mismatch ending the call and dropping the record.

## 0.5.36

*Published:* the catalogue (`hibr-apps` `e8ca543`) and the packages (`hibr-apt` `22b86fb`, `hibr-rpm` `24d2991`, `hibr-arch` `5f66876`). `make check` passed (836 checks).

- **The switchboard has ports of its own** ([ADR 0053](docs/adr/0053-the-switchboard-has-ports-of-its-own.md)). The default listen port is **6741** (was 1877) and the echo port is the listen port + 2747: **9488** by default (was
  the port above). 1877 and 1878 are assigned by IANA to other services, and two adjacent ports were an easy fingerprint; 6741 and 9488 were unassigned for TCP and UDP. This is housekeeping, not
  security: a scanner finds a UDP service on any port, and the handshake is what guards it.
- **Nothing moves by itself.** A switchboard started with `--listen 1877` (as yours is) keeps 1877; its echo port becomes 4624, and it still answers on 1878 for nodes before 0.5.36 until
  `--echo-legacy off`. A node asks both echo ports, so it measures against a switchboard of any version. **To do:** open the new echo port in the switchboard's firewall (4624 for a switchboard on 1877,
  9488 for one on 6741), or nodes on 0.5.36 fall back to the old one.
- An application to register `longwire` (6741/udp) and `longwire-echo` (9488/udp) with IANA is drafted for the owner to submit; until then they are simply unassigned ports.
- Tested on a real switchboard: ECHO answered on the listen port + 2747 and on + 1 (`tests/ban2.sh`).

## 0.5.35

*Published:* the catalogue (`hibr-apps` `1f08600`) and the packages (`hibr-apt` `5620c18`, `hibr-rpm` `affcad8`, `hibr-arch` `fa73943`). `make check` passed (835 checks).

Hardening after a security review ([ADR 0052](docs/adr/0052-the-strong-phrase-is-the-default-the-echo-has-a-budget-tokens-are-128-bits.md)).

- **The committed safety phrase is required by default.** A direct call whose other end does not do the eight-word exchange (a node older than 0.5.21, or a switchboard in the middle that strips
  the exchange) is now **ended**, with a reason that names the way out, instead of showing the old six words. `--allow-legacy-phrase`, or `legacy_phrase = yes` in a profile, lets an old node through
  with the old phrase. Mesh calls to fellow members and relayed calls between members are exempt, as before. `--require-sas` is still accepted. **Cost:** a call to a node older than 0.5.21 ends
  unless the profile allows it: update such nodes.
- **The echo port has a budget**: 8 answers at once and then 2 a second per source address, 1000 a second in all; what is refused is counted (`echo_shed` in a switchboard's status). It was the one
  part of a switchboard that answered anyone without limit. A node asks it at most six times when it starts. Many nodes behind one address starting together may show `nat unknown` until they measure again.
- **New tokens are 128 bits** (32 hex digits), from `longwire-switchboard token new` and the Switchboard window. Tokens already given out keep working. This is for peace of mind: a token can only be
  guessed online, a full handshake per guess, against strikes and bans, so 80 bits was never the weak point.
- Tested: the echo budget on a real switchboard (`tests/ban2.sh`: a burst of 20 gets 8, the rest counted, answers again a moment later), tokens (`tests/tokens.sh`, `tests/sw.sh`), the profile key (`tests/jack.sh`).

## 0.5.34

*Published:* the catalogue (`hibr-apps` `9a4b173`) and the packages (`hibr-apt` `a3cd5b6`, `hibr-rpm` `4c8e704`, `hibr-arch` `c444e5f`). `make check` passed (832 checks).

- **`longwire show` no longer calls a peer with no session "connected".** A peer the node knows but has no session with (`idle`, `handshaking`, `waiting`: the other end went away, or is coming
  back) was listed as `connected … idle direct, -1s`, as vpn-1's first report after its update showed. It is now `not connected … (idle: no session now; it comes back by itself when the other end does)`,
  with what it carried before. Tested (`tests/profile.sh`).

## 0.5.33

*Published:* the catalogue (`hibr-apps` `5fd581f`) and the packages (`hibr-apt` `6a4cb11`, `hibr-rpm` `5f6afc8`, `hibr-arch` `a3485ed`). `make check` passed (830 checks).

- **longwire's datagrams may be split on the way** ([ADR 0051](docs/adr/0051-longwires-datagrams-may-be-split-on-the-way.md)). Every IPv4 socket of the engine now sends without "don't fragment". On a path narrower than a
  line's datagrams (up to about 1490 bytes) behind a router that sends no ICMP "fragmentation needed" (a path-MTU black hole, like the one found on the owner's home network), large datagrams were
  dropped in silence: a call connected and small traffic flowed, but bulk transfers over the line stalled. Now that router splits them and the far end puts them together. The line's sizes are
  unchanged; probing the real path MTU stays *(planned: M7)*. IPv6 is unchanged (its routers never split). Update the package on every node; nothing changes on the wire.
- Tested: the option on the node's socket (`tests/jacknet.sh`). Not tried: a real path with a black hole.

## 0.5.32

*Published:* the catalogue (`hibr-apps` `5986e8a`) and the packages (`hibr-apt` `4b124c7`, `hibr-rpm` `8d08ce9`, `hibr-arch` `bd17ecb`). `make check` passed (829 checks).

- **Tokens in the Switchboard window** ([ADR 0050](docs/adr/0050-a-switchboards-tokens-are-made-in-its-window.md)). View > Tokens (`t`) shows the unspent tokens; **New Token** (`n`) makes one and says it in a note,
  **Remove Token…** (`x`) asks first, **Copy Token** (`c`) takes one to hand to a machine, **Read Again** (`r`). It finds the file the switchboard uses (the service's `--tokens`, or the one beside a
  switchboard run by hand; File > Tokens File… names another). A service's file goes through `please`, and is read only when you ask, so the view never asks for a password by surprise.
- **`longwire-switchboard token` run as root keeps the file the service's**: it leaves the file owned by the owner of its folder, so the `chown` after making tokens for the service is no longer needed.
- **Colour in the terminal.** The sign at the start of a sentence takes its status colour: ✓ green, ✗ red, ⚠ amber, ☎ green for your number and amber for someone calling. Never into a pipe, with
  `NO_COLOR`, or on a dumb terminal; `LONGWIRE_COLOR=always` or `never` decides it.
- Tested: the window against the real token command and a real switchboard (`tests/sw.sh`), the colours in `show` (`tests/profile.sh`). Not tried: `please` behind the desktop's pseudo-terminal with a real polkit agent.

## 0.5.31

*Published:* the catalogue (`hibr-apps` `a1bc47e`) and the packages (`hibr-apt` `c2cc1d3`, `hibr-rpm` `4e784fe`, `hibr-arch` `96732bf`). `make check` passed (821 checks).

- **A node also checks the size a handshake needs** ([ADR 0048](docs/adr/0048-a-silent-switchboard-is-said-so.md)). When the switchboard is silent and the small probe of its host comes back, the node sends a second one
  as large as a handshake datagram (1276 bytes on the wire). If only the small one comes back, it says so: *small packets come back from its host, but one as large as a handshake's does not:
  something on the way loses large or fragmented UDP*, and what to look at (an MTU under 1280 on a tunnel, container or VPN interface, a firewall dropping fragments): the new `large-lost` in the
  `switchboard-silent` event and `sb_host`. `answers` now means both came back, so it points at the switchboard (a ban, the wrong key). Nothing changes on the switchboard or on the wire.
- Tested on a real switchboard and a stand-in host whose echo port answers small packets only (`tests/ban2.sh`). Only the way there is tested: a handshake's answer is as large on the way back, and the probe's reply is small.

## 0.5.30

*Published:* the catalogue (`hibr-apps` `a328fa5`) and the packages (`hibr-apt` `0b5b7d5`, `hibr-rpm` `db35dc8`, `hibr-arch` `bd73019`). `make check` passed (819 checks).

- **A comprehensive documentation update.** Every document and manual page was audited against the code and brought up to date with 0.5.9 to 0.5.29: the status and event fields, every option and
  profile key, the jack helper's real reach, everything through the line, roaming and names, strikes and bans and how to lift them on a service, a node that gets no number (a new section in
  [OPERATING](docs/OPERATING.md#when-a-node-gets-no-number)), the switchboard's log, upgrading (what comes from the package and what from the catalogue, and what to restart), the safety phrase's
  derivation ([CRYPTO §4.1](docs/CRYPTO.md#41-the-safety-phrase)) and its messages ([PROTOCOL §6](docs/PROTOCOL.md#6-control-messages-and-lines)), the security documents' account of what fails open,
  the test inventory ([BUILD](docs/BUILD.md#the-tests)), and the roadmap's statuses.
- **The desktop shows the safety phrase.** Since 0.5.21 the eight words come a moment after a call connects, and only the command line showed them. Now the pane has a **safety phrase** row under each
  connected call, the menu bar telephone lists it under the call, and a note tells it once, the moment it is agreed; the old, weaker kind is marked. Tested against real nodes (`tests/bar.sh`).
- **The jack helper changes only the user's own jack.** It applied an address, routes and rules to an existing `lwN` without looking at its owner, as `--remove` always did; now another user's is
  refused before anything changes (`tests/jack.sh`). It also says plainly when IPv6 cannot be sent into the line, instead of leaving it out in silence.
- **The site helper checks what it reads.** It looked at the options file and then opened it, so the file could be swapped in between; now it opens it once and checks the opened file.
- **`longwire off` honours the profile the node was turned on with** (`keep_jack`), not only the default one.
- **A network ban is logged as the network** (`192.0.2.0/24`), never a node's address, as ADR 0048 says.

## 0.5.29

*Published:* the catalogue (`hibr-apps` `b7a7c40`) and the packages (`hibr-apt` `0ee1a2a`, `hibr-rpm` `b490557`, `hibr-arch` `1497cdc`). `make check` passed (813 checks). The counters come with the package: update the switchboard's machine for the window to show traffic.

- **The Switchboard window rocks** ([ADR 0049](docs/adr/0049-the-switchboard-window-shows-traffic-and-names-every-key.md)). Traffic **in and out**, as rates with a sparkline each; online and the handshake load; a line of what it
  has done since it started (registered, rings, put through, ended, struck) and the **bans**, warm when there are any. **Search** the nodes with `/` by a part of a name or of a number (dashes or
  not); **Online Only** with `o`; **Bans** with `b`, each banned key with its time left, and **Lift Ban** with `x` (it asks; the switchboard's owner only). **Every key is in a menu**: File
  (Switchboard Socket…), Edit (Copy, Find), View (Online Only, Bans, Search), Node (Copy Number, Lift Ban).
- **The switchboard counts what it carries**: `rx_pkts`, `rx_bytes`, `tx_pkts`, `tx_bytes`, `registrations`, `rings`, `put_through`, `ended`, `bans_active` in its status. Counters only, nothing about who.
- Tested against a real switchboard and real nodes with the desktop's calls recorded (`tests/sw.sh`): the counters and rates, the search by name and by number, Online Only, the bans view, Copy, the menus,
  and the app under hibr's real desktop code. Not tested: how it looks.

## 0.5.28

*Published:* the catalogue (`hibr-apps` `f981596`) and the packages (`hibr-apt` `d45bb78`, `hibr-rpm` `4c2e6db`, `hibr-arch` `5172503`). `make check` passed (801 checks).

- **A silent switchboard is said so** ([ADR 0048](docs/adr/0048-a-silent-switchboard-is-said-so.md)). A node whose switchboard never answered retried in silence, which is exactly what a banned key gets; a site node sat at
  "waiting for a number" with nothing in its log. Now, after 12 s with no session, the node asks the echo port of the switchboard's host (answered for anyone, no handshake), and at 15 s says which it is:
  *its host answers, so the switchboard itself is ignoring this node* (a ban there, or the wrong switchboard key), or *nothing comes back from its host* (a firewall, or no switchboard). In the log, in
  `longwire watch` (the `switchboard-silent` event) and in `longwire show` for as long as it lasts.
- **The switchboard writes each ban to its log**, with the key's first digits, how long, why, and the `bans clear` command that lifts it; and `longwire-switchboard bans` finds the service's socket by itself.
- **A patient node no longer strikes itself.** A node repeated an unanswered registration every 2 s, and the switchboard struck a second registration within 5 s: a slow or lost answer earned a good node
  strikes, the first ban in the tests came from exactly that. The switchboard now ignores such a repeat, per session, without a strike, and the node waits 6 s. **Update switchboards**: this is a switchboard fix.
- Tested on a real switchboard (`tests/ban2.sh`): a wrong switchboard key is told *host answers*, an address with nothing is told *nothing comes back*, `show` and the log say so, each ban is in the switchboard's log, and two wrong-token refusals (not the retries) earn the ban.

## 0.5.27

*Published:* the catalogue (`hibr-apps` `1e94422`) and the packages (`hibr-apt` `b2429d9`, `hibr-rpm` `4e2a793`, `hibr-arch` `1e6b134`). `make check` passed (799 checks).

- **Moving to another network while everything goes through the line** ([ADR 0046](docs/adr/0046-a-node-that-takes-everything-lets-go-when-the-road-changes.md)). The engine looks at the road once a second; when the device its sockets are tied to stops being it (Wi-Fi to a
  cable, or no network at all), it **lets go of the jack at once**, so the kernel's safety net puts the machine on its own road whatever happens next, and tells the new `roamed` event. The node script then
  starts the node again on the new road, waiting for one if there is none. Without everything through the line, the underlay socket follows the road the same way. And a node started by hand on a jack whose
  table takes everything gets `--everything` added, so it never sends its own packets into the line. Tested on the engine with a route file that changes under it (`tests/jacknet.sh`). Not tried: a laptop really moving.
- **Names through the line** ([ADR 0047](docs/adr/0047-names-through-the-line-are-set-on-the-jack.md)). With everything through the line, a profile may name a **Name server** (`dns = 192.168.152.254`, a row in the pane): the helper sets it on the jack in
  systemd-resolved for every name, in the same password step. Nothing in `/etc` is written, and it fails like the routes: resolved passes over a jack with no carrier, so names come back to the machine's own
  server when the node is gone. Without systemd-resolved it says so, and the rest goes ahead; `longwire show` has a `names` line. Tested against a stand-in `resolvectl` (`tests/jack.sh`) and in the pane. Not tried: a real systemd-resolved.

## 0.5.26

*Published:* the catalogue (`hibr-apps` `4404f4c`) and the packages (`hibr-apt` `b6ac2d5`, `hibr-rpm` `f4c2fd8`, `hibr-arch` `1939fe6`). `make check` passed (777 checks). Update both: the switch needs the new package (engine and helper) and the new scripts.

- **Send everything through the line** ([ADR 0045](docs/adr/0045-everything-through-the-line-is-a-table-of-the-jacks-own.md)). One switch in the pane, or `everything = yes` in a profile with a Gateway: all of this machine's traffic leaves by the router at the far end, as if plugged in there.
  Done properly, not with the `0.0.0.0/1` + `128.0.0.0/1` trick: the default route through the line lives in a **table of the jack's own** (7700 + N), behind two rules, and the machine's own default route is
  never touched; its own networks (the printer) stay its own. Every socket of the engine is **tied to the real device**, so the line's own packets cannot be caught by it, with one socket per family as always (the punch keeps
  its one NAT mapping), and no privilege. **The safety net is the kernel's**: the jack's routes are skipped whenever it has no carrier, which is whenever no node holds it, so when longwire is off, stops or crashes the machine is
  back on its own road at once, with nothing left to clean up; the helper checks the carrier before it adds anything, and refuses otherwise. IPv6 goes into the line too, so it does not leak past it. Switched off, the next
  Turn on takes it all away; `longwire show` says `everything  through the line (lw0); the line itself goes by eth0`. Tested on the real kernel in a namespace of its own, with the real helper (`tests/tunnel.sh`), and
  against stand-ins (`tests/jack.sh`, `tests/jacknet.sh`, `tests/pane.py`). Not done: a kill switch (it fails open, as "off" does), name servers through the line, moving from Wi-Fi to a cable while on (turn off and on). Not tried: a
  real tap with real traffic to the internet across a real line.

## 0.5.25

*Published:* the catalogue (`hibr-apps` `3e5dc7d`) and the packages (`hibr-apt` `445ae11`, `hibr-rpm` `8ec059b`, `hibr-arch` `e61ccc5`). `make check` passed (736 checks).

- **Routes to networks beyond the line** ([ADR 0044](docs/adr/0044-routes-beyond-the-line-go-through-a-gateway-on-it.md)). A jack profile may name a **Gateway** (a router on the line) and **Routes** (the networks behind it, separated by commas); `longwire profile set home gateway=192.168.152.254 routes=192.168.150.0/24`, or the pane's two new rows. They
  go on in the same password step as the jack and its address (`longwire jack --address A/N --via GW --routes NET,...`), and `on` asks for the step only when one is missing. The helper checks everything before it changes anything: the gateway on the jack's own network, each route a real network of /8 to /32, not loopback, link-local,
  multicast or the jack's own network, at most 16, and a static address. **Never the default route**: a route for everything is a different promise, and the ADR says what it still needs.
- **The engine keeps its own traffic off routed networks.** The networks the underlay socket ([ADR 0037](docs/adr/0037-traffic-to-the-other-end-never-goes-into-our-own-jack.md)) avoids now include every route the kernel sends through the jack, so a switchboard or a peer inside a routed network is still reached the real way; the echo
  probe and the port-spray probes go the same way. Tested against a stand-in `ip` (`tests/jack.sh`), a route table (`tests/jacknet.sh`) and the pane (`tests/pane.py`). Not tried: routes on a real tap.

## 0.5.24

*Published:* the catalogue (`hibr-apps` `d9bf1e7`) and the packages (`hibr-apt` `b31a1a6`, `hibr-rpm` `7b217a2`, `hibr-arch` `dac2582`). `make check` passed (709 checks). A switchboard that is updated gets the bans with their defaults on; `--strikes 0` turns them off.

- **Strikes and bans on a switchboard** ([ADR 0043](docs/adr/0043-strikes-and-bans-count-only-what-cannot-be-faked.md)). A session that has passed the handshake and keeps failing (a wrong token counts two, a number that does not exist one, a message over the session's budget a fraction) earns strikes, which leak away with time; at
  `--strikes` (default 10 in `--strike-window` 600 s) its **key** is banned for `--ban-for` (900 s, doubling at each repeat up to `--ban-max`, 86400 s), its session ends, and its handshake is refused like any unknown key's. Several different banned keys from one network (`--net-ban-keys`, default 5 per /24 or /64) refuse *new*
  identities from it; the nodes already registered behind it are unaffected. The rule that keeps it from being a weapon: **nothing before the handshake is ever counted**, so a spoofed address cannot get anyone banned. Fixed tables that never grow, everything expiring, a ceiling on bans an hour (`--ban-ceiling`), and `--never-ban KEY|ADDR/PREFIX`
  (empty by default: nobody is exempt unless you say so). All of it settable, `--strikes 0` turns it off. `longwire-switchboard bans list` and `bans clear [KEY|all]`; the `ban` and `net-ban` events; counters in the status. Tested at the level of the tables under TCC's bounds checker (thresholds, leak, doubling, the cap, never-ban, networks, the ceiling, a
  flood of 200,000 identities that cannot push out a live ban: `tests/ban.sh`) and on a real switchboard (a wrong token earns a ban, a good node is untouched, 800 garbage and wrong-key packets earn nothing, the ban ends, the operator lifts it: `tests/ban2.sh`). Bans live in memory, so a restart forgets them. Not tried: a long real attack.

## 0.5.23

*Published:* the catalogue (`hibr-apps` `75ebf5f`) and the packages (`hibr-apt` `c6e9415`, `hibr-rpm` `e6d5988`, `hibr-arch` `ca356c6`). `make check` passed (674 checks).

- **`please`, not `sudo`; no password asked for twice.** hibr now runs commands as root with `please` (polkit's `pkexec` underneath; `sudo` on macOS), and `catalogue --system` asks for the password itself through the polkit action `org.hibr.catalogue`. Every command in the guides, the
  messages the launcher and `longwire doctor` print, the units' comments and the helper's hints now say `please`, and `sudo catalogue --system …` is simply `catalogue --system …`. The two longwire polkit actions (`org.longwire.jack`, `org.longwire.site`) are listed in **Control Panel > Administrative Access**, where
  who is asked, with whose password, whether it is remembered and whether a group gets it with no password are set; longwire ships no rule of its own. Documentation and messages only.

## 0.5.22

*Published:* the catalogue (`hibr-apps` `eceb4d8`) and the packages (`hibr-apt` `7f3346d`, `hibr-rpm` `67ed3da`, `hibr-arch` `f183448`). `make check` passed (674 checks).

- **The Phone Icon Size setting is gone.** Regular size is all longwire needs (the owner's decision): the **Phone Icon Size** row, `DT_LWSIZE`, and the reads of the large two-column glyphs (`GL[phoneoff2]` … `GL[phoneringc2]`) are removed from the pane, the menu bar and the Control Strip, with their tests.
  **Phone Style** (modern or classic) stays. A saved `DT_LWSIZE` in the desktop's settings is simply ignored.

## 0.5.21

*Published:* the catalogue (`hibr-apps` `3c51b1b`) and the packages (`hibr-apt` `864c12e`, `hibr-rpm` `28114be`, `hibr-arch` `8299be8`). `make check` passed (685 checks). Not tried: a call between 0.5.21 and an older node on a real network, and installing from the repositories on a clean machine.

- **The committed safety phrase** ([ADR 0040](docs/adr/0040-the-safety-phrase-is-committed-before-it-is-shown.md)). The phrase is now eight words (64 bits) made from a number the caller commits to before the callee speaks, a number the callee adds, both key ids and a value only the two ends of
  the session share, so a switchboard that puts itself between two nodes has no offline search (it was about 2^24 pairs) and one try per call at about 2^-64. It appears a moment after the call connects, on both ends, as the `sas` event (`longwire watch`, `show`, the pane);
  **the ring no longer shows a phrase**, and the pane's and the bar's dialogs say it comes once connected. The exchange is four small messages inside the direct session; the switchboard is not involved and is unchanged. A node that does not answer within five
  seconds is taken to be older and gets the old six-word phrase, marked as the weaker kind; `--require-sas` refuses such a call. **Both ends need 0.5.21 for the new phrase.** Not built: holding an unconfirmed call off the line until the words are confirmed *(planned: M8)*.
  Tested one end at a time under TCC's bounds checker (`tests/sas.sh`) and end to end in the call tests; not model-checked.

## 0.5.20

*Published:* the catalogue (`hibr-apps` `2fbab21`) and the packages (`hibr-apt` `f6d3882`, `hibr-rpm` `9336a37`, `hibr-arch` `17d7fa0`). `make check` passed (669 checks). Not tried: removing a real jack, and installing from the repositories on a clean machine.

- **Take the jack away when you turn off, if you want.** The network device (the jack) stays after Turn off by default, so that the next Turn on needs no password; that is a choice now ([ADR 0042](docs/adr/0042-the-jack-stays-unless-asked.md)). A profile with `keep_jack = no`
  (the pane's **Keep the jack when turned off** row) makes `longwire off` and the pane's Turn off remove it, with its DHCP client, through the same helper (`longwire jack --remove`; only a jack that is the user's own). Tested against stand-ins
  (`tests/jack.sh`, `tests/events.py`, `tests/pane.py`); not on a real device.

## 0.5.19

*Published:* the catalogue (`hibr-apps` `06c4429`) and the packages (`hibr-apt` `2105e6b`, `hibr-rpm` `e9d6c28`, `hibr-arch` `5b91cd5`). `make check` passed (656 checks). Not tried: the root helpers as hibr scripts under a real `pkexec` (the owner ran the earlier `sh` helper through `pkexec` with success), and installing from the repositories on a clean machine.

- **The helpers and the launcher are hibr scripts.** `/usr/lib/longwire/jack`, `/usr/lib/longwire/site` and `/usr/bin/longwire` (the launcher) were `sh`; they are now native hibr, with strict variables and regular
  expressions for what they check ([ADR 0041](docs/adr/0041-the-helpers-and-the-launcher-are-hibr-scripts.md)). As root, hibr consults only its install directory for modules, and `pkexec` cleans the environment. The DHCP hook is a hibr script too, run
  by the hibr that made it (`$HIBR`). A site node's token is now checked against a short whitelist of characters (letters, digits and `. _ ~ + = , : @ / -`); another character is refused with a plain message.
- **The packages recommend what the jack step needs.** `pkexec` (polkit) and `ip` (iproute2) are recommended, a DHCP client and the ACL tools suggested. A machine without `pkexec` said "there is no pkexec to ask for the password with"; install it
  (Debian: `sudo apt install pkexec`, older Ubuntu: `policykit-1`; Fedora: `polkit`; Arch: `polkit`) or make the jack by hand with the two commands that message prints.

## 0.5.18

*Published:* the catalogue (`hibr-apps` `97f8f0b`) and the packages (`hibr-apt` `992109e`, `hibr-rpm` `fac116a`, `hibr-arch` `b1e95d2`). `make check` passed (656 checks).

- **A security contact and a disclosure policy.** [SECURITY](docs/SECURITY.md#reporting-a-problem) and `man longwire-security` now say where to report a flaw (the maintainer's address, for now), what to send, that details stay private for
  90 days or until a fix, and that a reply is best effort. Documentation only; the design of the committed safety phrase is [ADR 0040](docs/adr/0040-the-safety-phrase-is-committed-before-it-is-shown.md).

## 0.5.17

*Published:* the catalogue (`hibr-apps` `80abc69`) and the packages (`hibr-apt` `695134e`, `hibr-rpm` `7ed4b32`, `hibr-arch` `48df562`). `make check` passed (656 checks). Not tried: a real service, a real card, polkit's dialog, and installing from the repositories on a clean machine.

- **A site node from the pane.** A profile with Attach = splice no longer ends in a note about a terminal command. **Turn on** asks for your administrator password once and a second root helper
  (`/usr/lib/longwire/site`, polkit action `org.longwire.site`) writes `/etc/longwire/CARD.conf` and starts the service `longwire@CARD` with the profile's switchboard, token, name, answer policy and `listed`; the
  pane then follows the service through its **Node** row, and **Stop the service** stops it. From a terminal: `longwire site CARD [PROFILE]` and `longwire site --stop CARD`. The options reach the helper in a file only the
  user can read (the token never shows in the process list), and the helper lets through five options only, each checked ([ADR 0039](docs/adr/0039-a-site-node-from-the-pane.md)). Tested against stand-ins for
  `systemctl` and `setfacl` (`tests/site.sh`), the script and the pane against a stand-in helper, and the packages (`tests/pkg.sh`). Not tried: a real service, a real card, polkit's dialog.

## 0.5.16

*Published:* the catalogue (`hibr-apps` `ec37821`) and the packages (`hibr-apt` `9897f6c`, `hibr-rpm` `63a6f81`, `hibr-arch` `0677460`). `make check` passed (620 checks). Not tried: a real DHCP lease, and installing from the repositories on a clean machine.

- **The jack may ask a DHCP server.** `address = dhcp` in a profile (the pane's **Address** row, or `longwire jack --address dhcp`): the root helper that makes the jack also starts a DHCP client on it in the same
  password step (`dhclient`, else `dhcpcd`, else `udhcpc`), which keeps asking until the line answers. It takes the address and the network route only: a hook removes the default route, the name servers and the rest,
  so a line cannot take over where the machine's traffic goes. A client of ours from before is stopped first; `on` and the pane ask without privilege whether one runs, so there is no second password
  ([ADR 0038](docs/adr/0038-the-jack-may-ask-a-dhcp-server.md)). Tested against stand-in clients (`tests/jack.sh`); not tried against a real lease.

## 0.5.15

*Published:* the catalogue (`hibr-apps` `87eff9e`) and the packages (`hibr-apt` `55c2ce0`, `hibr-rpm` `aa18fe8`, `hibr-arch` `3ece90d`). `make check` passed (606 checks). Not tried: the Out of step rows on a real desktop, and installing from the repositories on a clean machine.

- **Out-of-step warnings.** The scripts come from the catalogue and the engine from the package, and a running node keeps the engine it started with, so a fix could sit in one of the three and look as
  if it did nothing (it did, for hours). `longwire doctor` now says whether the scripts, the installed engine and the running node agree, and what to do if not (update the package; refresh the catalogue; turn the node
  off and on). `longwire show` and `longwire on` print the same warnings, and the Control Panel has an **Out of step** heading at the top with the same words. The engine answers `lw version` for this; an
  engine older than 0.5.15 does not know it, which is itself read as "older". Tested by `tests/doctor.sh`, a stand-in control socket in `tests/events.py`, and the pane tests.

## 0.5.14

*Published:* the catalogue (`hibr-apps` `2388745`) and the packages (`hibr-apt` `065ffbb`, `hibr-rpm` `ed55a3e`, `hibr-arch` `4c9e9dc`). `make check` passed (597 checks). The row appears once hibr 0.99.374 (which maps the large glyphs) and Blit 0.3.0 are installed. Not tried: installing from the repositories on a clean machine.

- **Phone Icon Size.** The menu bar telephone can be one cell (**small**, the default) or **large**, two cells wide, written as two codepoints side by side as Blit 0.3.0 draws them (modern U+100023 to U+10002A, classic
  U+10002B to U+100032). The pane has a **Phone Icon Size** row, shown only where the glyph set has the large icons (`GL[phoneoff2]` and the rest, `GL[phoneoffc2]` for the classic ones: hibr's glyph table has to map them);
  what is asked for is used when it exists, otherwise the same style in one cell, then the modern one; the Control Strip has one cell and always uses the small icon. Tested with stand-in glyph tables; not seen on a real desktop.

## 0.5.13

*Published:* the catalogue (`hibr-apps` `2fe101a`) and the packages (`hibr-apt` `adc3425`, `hibr-rpm` `e071002`, `hibr-arch` `8fa0f84`). `make check` passed (586 checks). Not tried: the Node row on a real desktop with two real nodes, and installing from the repositories on a clean machine.

- **Choosing among several nodes in the pane.** When more than one node answers on a machine (your own, and a service such as `longwire@eth0`), the pane has a **Node** row that picks which it shows and
  controls (the menu bar and the Control Strip follow it); a node that has gone gives way to the first that answers. The setting is kept with the other desktop settings.
- **Tokens without `openssl`.** `longwire-switchboard token new [N]`, `token list` and `token remove TOKEN` make, show and take out registration tokens in the tokens file (mode 0600, rewritten whole beside itself),
  with no switchboard running. Tested by `tests/tokens.sh`. Not built: tokens in the switchboard application on the desktop (a switchboard is usually on another machine, and its file belongs to the service).
- The pane's rate test no longer fails when the clock ticks over a second between two of its lines.

## 0.5.12

*Published:* the catalogue (`hibr-apps` `420417f`) and the packages (`hibr-apt` `94b098d`, `hibr-rpm` `b236b39`, `hibr-arch` `62b9be3`). `make check` passed (571 checks). Not tried: installing from the repositories on a clean machine.

- **Fixed: events torn in two, in `longwire up`, `watch` and `find`.** The scripts read events with `read -t 1`, whose deadline covers the whole read: an event that began just before the second ran out was
  cut, the first half was thrown away, and the second half was read as an event of its own (`hibr: json: malformed input near ,"phrase":"…`). In `longwire up` that could lose a ring, which
  is the event the answer policy acts on. The first half is now kept and joined by the rest. A test (`tests/events.sh`) sends an event in two halves with a pause longer than the deadline through a stand-in control socket; it fails on the old script
  and passes on the new. `watch` also prints the raw text of an event it still cannot read, so a bad one can be looked at.

## 0.5.11

*Published:* the catalogue (`hibr-apps` `71bd2c5`) and the packages (`hibr-apt` `b4f65d2`, `hibr-rpm` `273190d`, `hibr-arch` `fcedaec`). `make check` passed (567 checks). Not tried: installing from the repositories on a clean machine.

- **`longwire show` names the engine and the underlay.** The scripts (from the catalogue) and the engine (from the package) are updated separately, and a stale engine under new scripts had made a fix
  look as if it did not work. `show` now has an `engine` line with the version that is running (an engine older than 0.5.10 shows as "unknown"), and, when your jack has an address, an `underlay` line saying which
  device the traffic to peers in the jack's network leaves by, or that none could be had ([ADR 0037](docs/adr/0037-traffic-to-the-other-end-never-goes-into-our-own-jack.md)). The same are in `status` as
  `version`, `underlay`, `underlay_state` and `jack_nets`. The upgrade note: the package carries the engine (`sudo apt install --only-upgrade longwire`, then turn the node off and on, because a running
  worker keeps the old engine); the catalogue carries the scripts.

## 0.5.10

*Published:* the catalogue (`hibr-apps` `3dc4353`) and the packages (`hibr-apt` `0973b4e`, `hibr-rpm` `a27a28f`, `hibr-arch` `a6f85a3`). `make check` passed (563 checks). Not tried: installing from the repositories on a clean machine.

- **Turn on with a slow switchboard is no longer "did not turn on".** If the node runs but the switchboard has not given it a number within the wait (now 15 s, not 8), `longwire on` says
  "on, waiting for the switchboard to give a number" and succeeds; only a switchboard that says no (a refused token) or a node that does not start is a failure. The pane's note shows every line of what
  the command said, not only the last one: a note reading ". on line d7c39a with 2 members" had hidden both the reason and the fact that the node was running.

## 0.5.9

*Published:* the catalogue (`hibr-apps` `8dfdcd8`) and the packages (`hibr-apt` `0917c54`, `hibr-rpm` `ec7ce3b`, `hibr-arch` `86854bd`). `make check` passed (562 checks). Not tried: the real loop on the owner's desktop, and installing from the repositories on a clean machine.

- **Traffic to the other end never goes into our own jack.** Found with the first real site node: a desktop whose jack had been given an address in the same network as the site node's card
  sent the packets that bring the tunnel up into the tunnel itself (`ip route get` said `dev lw0`), and the call kept starting and never connected. A node now sends everything for an address inside
  its jack's network through a second UDP socket tied to its real network device (the default route's, or `--underlay DEV`), which the jack's route cannot capture, and does not offer the address it
  has on its own jack. Without a device to tie it to (before Linux 5.7, or no default route) the address is left out and said so (`longwire watch`, `longwire show`, `cand_skipped` in `status`).
  See [ADR 0037](docs/adr/0037-traffic-to-the-other-end-never-goes-into-our-own-jack.md) for the two ways it can still fail (strict reverse-path filtering, old kernels). Tested without privilege with the loopback
  interface standing in for the jack and the device (`tests/jacknet.sh`); not tried with a real tap and the real loop, which the owner's desktop and the site node will show. The registration wait in `tests/m1.py` is now 45 s, not 20: it failed twice on a loaded machine and passed alone.

## 0.5.8

*Published:* the catalogue (`hibr-apps` `3238f6b`) and the packages (`hibr-apt` `779774f`, `hibr-rpm` `7244241`, `hibr-arch` `657ce48`). `make check` passed (547 checks). Not tried: a real device getting its address, and installing from the repositories on a clean machine.

- **An address for the jack, so nobody runs `ip addr`.** A profile can carry `address = 10.77.0.2/24` (the pane's new **Address** row, or `longwire profile set home address=…`). The root helper that
  makes the jack puts the address on it (`longwire jack --address A.B.C.D/N`), after checking it, and **Turn on** / `longwire on` ask for the password only when the device does not already have it
  ([ADR 0036](docs/adr/0036-the-jack-gets-its-address-from-the-profile.md)). The helper is tested against a stand-in `ip` (`tests/jack.sh`), as an ordinary user; not tried on a real device. An address from a
  DHCP server on the line is still `dhclient lw0` by hand.

## 0.5.7

*Published:* the catalogue (`hibr-apps` `e791bd8`) and the packages (`hibr-apt` `7da4c5c`, `hibr-rpm` `ab77048`, `hibr-arch` `d2fab86`). `make check` passed (509 checks). `make lint` also passes under TCC 0.9.28rc (the Cix packaging ran it). Not tried: installing from the repositories on a clean machine.

- **`make lint` under newer TCC, the rest of it.** TCC 0.9.28rc gives `strchr`/`strrchr` a `const` result when the argument is `const`; 0.5.6 fixed one such assignment and the Cix packaging
  found a second (`engine/call.c`: `lw_resolve` and `sb_connect`). Every `strchr`, `strrchr`, `strstr`, `memchr` and `strpbrk` in `engine/` and `module/` was then read: the others take
  buffers the code owns and may write, so they stay as they are. Only 0.9.27 is installed here; the Cix packaging confirmed it under 0.9.28rc.

## 0.5.6

*Published:* the catalogue (`hibr-apps` `ddf965a`) and the packages (`hibr-apt` `978c18c`, `hibr-rpm` `d36557c`, `hibr-arch` `9a8d58f`). `make check` passed (509 checks). Not tried: `make lint` under TCC 0.9.28rc (only 0.9.27 is installed here), and installing from the repositories on a clean machine.

- **`make lint` passes under newer TCC.** `engine/port.c` held the result of `strchr` on a `const char *` in a plain `char *`; TCC 0.9.28rc (the one Cix pins) rejects that
  ("assignment discards qualifiers"). It is now `const char *`. Found by the Cix packaging.

## 0.5.5

*Published:* the catalogue (`hibr-apps` `35da11f`) and the packages (`hibr-apt` `0715712`, `hibr-rpm` `ce39aef`, `hibr-arch` `cc71523`). `make check` passed (509 checks). Not tried: installing from those repositories on a clean machine.

- **Rename a profile.** `longwire profile rename OLD NEW`, and a **Rename profile** row in the Control Panel pane. The settings, the token, the place in the list and being the default all stay; a name
  already taken, a name that is not letters, digits, `.` `_` `-`, and a profile that is not there are refused plainly.

## 0.5.4

*Published:* the catalogue (`hibr-apps` `dc5a595`) and the packages (`hibr-apt` `3dd9915`, `hibr-rpm` `71e33b1`, `hibr-arch` `a04dff8`). `make check` passed (498 checks). Not tried: installing from those repositories on a clean machine.

- **Fixed: Turn on said `lw start: need --splice NIC, --jack TAPNAME …`.** The pane shows a profile that never set **Attach** as "jack", but the node read an unset Attach as no attach mode at all. An unset
  Attach now means jack everywhere, as the pane shows it. A new test starts a profile with no Attach and checks that it tries the tap.

## 0.5.3

*Published:* the catalogue (`hibr-apps` `a256da7`) and the packages (`hibr-apt` `e8027f7`, `hibr-rpm` `744fbb0`, `hibr-arch` `e0579d6`). `make check` passed (497 checks). Not tried: installing from those repositories on a clean machine.

- **Fixed: Turn on in the Control Panel showed an empty note titled "Desktop" and Longwire stayed off.** The callback that reports the result of `longwire on` used a variable it had
  not declared, which hibr's strict mode refuses, so it stopped before it could say anything, whether the node had started or not. It now shows your number, or "Longwire did not turn on:" and
  the reason the command gave. The earlier tests replaced the job runner, so they never ran this callback; a new test runs it as the desktop does, once with a switchboard that works and once
  with a key that does not.

## 0.5.2

*Published:* the catalogue (`hibr-apps` `10d9b0b`) and the packages (`hibr-apt` `8ddc209`, `hibr-rpm` `2561f2e`, `hibr-arch` `bbf7215`). `make check` passed on the tree before the last
documentation-only edits (494 checks, `4c581fe`); the package test was run again on the exact packages published. Not tried: installing from those repositories on a clean machine, and the
units under a live systemd.

- **Documentation, properly.** Four manual pages (`man longwire`, `longwire-switchboard`, `longwire-profiles`, `longwire-security`) installed with the package, and five guides:
  [QUICKSTART](docs/QUICKSTART.md) (two machines on one line, on the desktop or the command line), [DESKTOP](docs/DESKTOP.md) (the pane, the menu bar telephone, the strip, the Switchboard window),
  [OPERATING](docs/OPERATING.md) (run a switchboard or a site, identity and backups, upgrades), [TROUBLESHOOTING](docs/TROUBLESHOOTING.md) (a message or a symptom, its cause, the fix) and
  [SECURITY](docs/SECURITY.md): the plain-language account of what longwire protects, which parts of "quantum-safe" are true (the key exchange, the cipher, the handshake's authentication)
  and which are not (the Ed25519 signatures that vouch for line membership), what has been checked and what has not. It deliberately does not say "ultra safe". The manual pages are
  linted and checked against the scripts by `tests/man.sh`, so they cannot fall behind the commands. The README no longer says "quantum-safe" without saying which part, nor "audited" of
  code whose audits are not ours.
- **Phone Style.** Blit has two sets of telephone icons (a modern handset, and a classic rotary phone from Blit 0.2.45); a **Phone Style** row in the pane (modern / classic, shown only where the
  glyph set draws telephones) picks one for both the menu bar telephone and the Control Strip, falling back to the modern set and then to characters. The icon names are agreed with the
  `hibr` session (`GL[phoneoffc]` and the rest); Blit 0.2.45 and hibr 0.99.366, which maps them, are out; without them classic simply shows the modern phone.
- **Fixes found while writing them.** The bundle `longwire` left out the command the pane runs, so the pane could not have turned anything on from a bundle install; the pane now `# needs:`
  `cli/longwire`, the bar item and the strip module need the pane, and the bundle lists all four. The switchboard script printed its address on standard output, which hibr holds back when it is
  redirected, so under a service it might not reach the journal; it is on standard error now. A stale comment in the Switchboard window said a service switchboard cannot be reached.

## 0.5.1

*Published:* the catalogue (`hibr-apps` `11a949f`) and the packages (`hibr-apt` `bb26450`, `hibr-rpm` `27c0f38`, `hibr-arch` `bb804c3`), each of the last three in one commit
that also removed the 0.6.0 file. `make check` passed on the exact tree (`e2623ca`). Not tried: installing from those repositories on a clean machine, and the units
under a live systemd.

*Renumbered:* this content was first published as 0.6.0 and withdrawn a few hours later, because the project stays on 0.5.x (the middle number moves
only when the user says so). It is the same menu bar item, strip module and bundle, plus the three commands below. The 0.6.0 files are gone from the
catalogue and the three package repositories (the git history of those repositories still holds them).

- **Longwire on the menu bar and the Control Strip** ([ADR 0035](docs/adr/0035-longwire-on-the-menu-bar.md)). A telephone on the bar that says whether the line
  is off (`☎ ○`), waiting for the switchboard (`☎ ◌`), on (`☎ ●`, with the number of people connected) or ringing (`☎ ◉ 447-120-933`), a **ring that
  interrupts** (a note, and the dialog with the caller and the six-word safety phrase, once per call), and a menu that follows the state: Turn
  On / Turn Off, Pick up, Dial, who is connected with their rates, and Settings. A Control Strip telephone coloured by the theme (dim, info, good or warning). One switch for
  it in the pane (and in Menu Bar Items). All three are one catalogue bundle, `longwire`. Where a glyph set has telephones that carry the state (Blit's, from Blit
  0.2.44: outline, dashed, filled, and with ring waves), the item uses them; otherwise it uses characters. Tested against real nodes with the desktop's functions
  stubbed (`tests/bar.sh`), and the files load under hibr's own desktop code. Not tested: how it is drawn.

- **`longwire`, `longwire show` and `longwire watch`.** The three roadmap items that answer "shouldn't it just work?" now that a connection is a profile. `longwire` alone turns the
  node on from the default profile if it is off and then says how it is (and with no profile yet says how to make one, and that Control Panel > Longwire does it too);
  `show` is the readable status (your number, the switchboard and NAT, who is connected with what they have carried, the line, any ring with its safety phrase); `watch`
  narrates the node's events as sentences as they happen, and leaves the node alone when you Ctrl-C. Tested against real nodes (`tests/profile.sh`: 30 checks).

## 0.5.0

*Published:* the catalogue (`hibr-apps` `288c876`) and the packages (`hibr-apt` `c6e32da`, `hibr-rpm` `eab116d`, `hibr-arch` `784d551`). `make check` passed on the exact tree
(`3a1187b`). Not tried: installing from those repositories on a clean machine, and the units under a live systemd.

- **A connection is a saved profile, and the Control Panel turns it on** ([ADR 0034](docs/adr/0034-a-connection-is-a-profile.md)). 0.4.0
  left you typing the switchboard and token each time, in a command that sat in the foreground, with a pane that had no token field and
  a tap device you made by hand as root. Now: `longwire profile set home switchboard=… token=… attach=jack` (one 0600 file the command, the
  pane and the menu bar share; the token can be kept off a command line), `longwire on` / `off` (in the background, saying the number it got),
  `longwire up` with nothing said using the default profile, `longwire jack` (a small root helper through polkit makes the tap after one
  password; `on` does it for you), and in the pane a profile picker, a token field, the rest of the form, and **Turn on / Turn off**, which
  makes the jack and asks for the password in the desktop. Tested: the commands against a real switchboard that wants a token
  (`tests/profile.sh`), the pane's rows and actions (stubs and hibr's own desktop code), the helper and policy in all three packages.
  Not tested: the form drawn on a real desktop, `pkexec` behind the desktop's pty job, a real tap. Not built: the menu bar item and control
  strip switch (next), picking the attach mode automatically, an address for the jack.

## 0.4.0

*Published:* the catalogue (`hibr-apps` `b44d5e8`: `cli/longwire`, `cli/longwire-switchboard`, the switchboard application and the pane) and the
packages (`hibr-apt` `393b065`, `hibr-rpm` `109d744`, `hibr-arch` `211d968`). `make check` passed on the exact tree before publishing (`2c59160`).
Not tried: installing from those repositories on a clean machine, and the units under a live systemd.

- **A switchboard built for strangers** ([ADR 0033](docs/adr/0033-a-switchboard-is-built-for-strangers.md)). Before putting one online
  we attacked it: every parser a stranger's bytes reach was read by three readers, and the engine now runs under TCC's own bounds
  checker against raw datagrams, a real handshake bent byte by byte, and a stranger's encrypted session (`tests/fuzz.sh`; a planted
  bug is found in half a second, and 4 seeds of 150,000 iterations per stage were clean before the fixes). It found real problems,
  three of them reproduced by a test that fails on the old code: **strangers could fill a switchboard's places for good** (a handshake
  and then silence; 24 filled 24 and the next honest node was refused), **a registration token could write into the event the policy
  script reads** (replacing the address its limit counted), and **a switchboard could connect a call nobody answered**. Fixed, with
  the smaller ones: unconfirmed sessions lapse and unregistered ones give way when the table is full; numbers and refusal text from
  a switchboard are checked and escaped; one registration pending per asker and at most a line's worth of dials and calls; a 1,024-place hashed table for introductions and a
  512-slot one for handshake fragments; a keyed per-source limit; IPv6 cookie replies; a one-step session lookup; a budget per
  session (messages, registrations, dials); `--max-numbers` and an indexed registry; the script counts an IPv6 /64, empties its
  counters, and refuses an option with its value missing; stricter names; pins written whole. The units are sandboxed (a system-call
  filter checked against a trace of the node and switchboard, no namespaces, a memory limit, ...) and say **`Restart=always`**
  (decided for the owner, one word to reverse: a group member's `stop` is now only a bounce). **Not verified, and said so in the
  record:** the handshake has had no formal analysis or outside review, the vendored crypto no published known-answer vectors (X25519, BLAKE2b, ChaCha20-Poly1305 and Ed25519 agree with independent implementations on 2,100 cases; ML-KEM was not cross-checked), the units no live
  systemd, and open registration can be used up to `--max-numbers` by anyone with enough addresses (use `--tokens`).
- **The services share their control socket with the group `longwire`** ([ADR 0032](docs/adr/0032-the-services-share-their-control-socket-with-a-group.md),
  amends 0004). `--group NAME|GID` gives a worker's control socket to a group at mode 0660, and then the file mode is the check; the
  two units run in the group with a runtime directory under `/run`, and the package makes the group (a `sysusers.d` file). The control
  panel pane drives a service node, and the switchboard application a service switchboard, when the person is in the group. Tested with
  three real users (`tests/group.sh`: owner, a user in the group only by a supplementary group, and a user in neither), the start
  refusing an unknown group, the pane and the application reading a socket under another `/run`, and the units and group in all
  three packages. Not tested: a running systemd, the group being made on a clean install, a desktop after `usermod`. This widens who
  may control a service node, so it should be a minor version.

## 0.3.1

- **The counters, published.** 0.3.0 went out without them; 0.3.1 has the byte counters and the rates in the pane
  ([ADR 0031](docs/adr/0031-a-connection-counts-the-frames-it-carries.md)), in the packages and in the four catalogue entries (`hibr-apps` `5ed137e`, `hibr-apt` `2435444`, `hibr-rpm` `814b4b9`,
  `hibr-arch` `6d7f182`). 0.3.0 stays in the repositories, so it can still be named. The whole suite passed before publishing, on the
  third full run: two earlier runs each failed `tests/m1.sh` once (a direct connection through a strict NAT, 80 s), under heavy
  load from other work on the machine; it has passed alone 16 times, and its cause is not found.

## M4: what a connection carried

- **Bytes and bit rates next to each connection** ([ADR 0031](docs/adr/0031-a-connection-counts-the-frames-it-carries.md)). `status` carries
  `rx_bytes` and `tx_bytes` for each peer (`longwire status`; `longwire peers` is the line's members and has none), now counted at the frame in both directions (`tx_bytes` used to include
  keepalives and control messages, so the two ends could not agree); the pane shows `rx` and `tx` in Mbit/s and the totals in MB,
  with the rate made from two reads. Tested: the two ends agree exactly after 600 frames each way and after frames split in two;
  the formatting and the rate arithmetic are tested against known numbers. Not tested: the rows drawn on a desktop, and a rate on real links.
  The switchboard shows no rates, by design.

## M4: published

- **longwire 0.3.0 is published.** The deb, the rpm and the pacman package are in hibr's apt, dnf and pacman repositories
  (`hibr-apt` `6db9f39`, `hibr-rpm` `d8e386f`, `hibr-arch` `917d8ac`), and hibr's catalogue has `cli/longwire`,
  `cli/longwire-switchboard`, `apps/switchboard` and `control-panel/longwire` (`hibr-apps` `3312e50`). `HIBR_MIN` is 0.99.315,
  the first hibr with the `cli` kind ([ADR 0029](docs/adr/0029-commands-are-their-own-catalogue-kind.md)). The whole suite
  passed against hibr 0.99.336 before publishing. Not tried: installing from the repositories on a clean machine.
- **A test that failed one run in 256 is fixed.** `tests/operator.py` mangled an eviction by setting its first byte to `00`,
  which is the line id's first byte and so changed nothing when it already was. It flips the byte now. One full run also failed
  `tests/m1.sh` ("the easy end dials" through a strict NAT, 80 s) while another session was running its own tests; it passed on
  the next eight runs, and a cause was not found.

## M4: the switchboard application

- **`apps/switchboard.hibr`** ([ADR 0030](docs/adr/0030-three-surfaces-one-engine.md)): the switchboard as a board: gauges and sparklines, the nodes
  with the names they gave, and the calls being set up as they happen, forgotten a few seconds after. Read-only.
  `/dev/longwire/events@PATH` opens another worker's event stream (a switchboard's, beside your node). `tests/sw.sh`. Drawing it
  on a real desktop is untested; no token management, and a switchboard run as a service is named, not reached.

## M4: the control panel pane

- **`control-panel/longwire.hibr`** ([ADR 0030](docs/adr/0030-three-surfaces-one-engine.md)): the node's number, name,
  switchboard and NAT; calls, with a ring shown as a row that carries the caller, the name as a claim and the safety phrase, and
  asks before picking up; peers to hang up on; the line and its members, with eviction; the answer policy; Dial; and Start for a
  jack node. A ringing call's `name` and `phrase` are now in `status`, which is what lets the pane (or anything polling) show them.
  `tests/pane.sh`. Its drawing is untested; there is no ring pop-up or menu-bar ☎ yet, because the desktop has no hook for them.

## M4: what the desktop reads

- **The data for the control panel and the switchboard app** ([ADR 0030](docs/adr/0030-three-surfaces-one-engine.md)): a node's
  `status` carries its `name` and `listed`; a switchboard lists its registry a page at a time (`lw sb nodes`, no addresses and
  no keys), reports its handshake gauges, and emits `call-ring`, `call-go` and `call-end` events that hold numbers only.
  The screens themselves are not built yet. `tests/panel.sh`.

## M4: a catalogue kind for commands

- **The scripts are commands, not desktop apps, so the catalogue has a tenth kind, `cli`** ([ADR 0029](docs/adr/0029-commands-are-their-own-catalogue-kind.md)).
  It was added in hibr (`catalogue install cli/NAME` files a script under `$XDG_DATA_HOME/hibr/cli`, which the desktop never
  scans; the Catalogue window calls it Commands) and in hibr-apps (`addapp --kind cli`, the licence a script declares, a dash in
  a name). The launchers look there first. The bundles are published.

## M4: packages

- **The module as a deb, an rpm and a pacman package** (`make packages`; [ADR 0028](docs/adr/0028-one-deb-and-the-others-from-it.md)).
  The deb is built first and the other two are made from its files, so they hold the same bytes; each depends on hibr 0.99.315 or
  newer (0.99.265 before the `cli` kind existed). They carry the module, two launchers that find the scripts the catalogue installed, two systemd
  services (`longwire-switchboard`, and `longwire@NIC` for a spliced site, with `CAP_NET_RAW` only), and the
  documentation; the scripts come from the catalogue and declare their `app` and `# modules:` headers. `make install`
  installs the same layout; `VERSION` is the one version. `tests/pkg.sh` builds all three and checks their contents,
  dependencies, that the module in them loads and that the launcher runs a script. Not done then: signed repositories to install
  from, publishing the scripts to the catalogue (both done: see above), Homebrew (it waits for macOS), and a package tried on a machine that is not
  this one.

## M3: the documentation review, and a limit on guessing numbers

- **A fresh read of the documentation against the code** found about twenty places where the prose was stale or wrong
  (an admit described as an untagged trailer, `ECHO` described as authenticated, a default of 16 peers that is 32,
  "planned" marks on things that are built, and so on); all are corrected, and what is left of M3 is named.
- **A node gets ten answers a minute to dials that find no one.** A dial to a number that is unknown or not online is
  answered as such ten times a minute per node; after that the answer is "refused by the switchboard" whichever it was, so
  guessing numbers to find who exists is slow and, past the budget, tells nothing. Tested in `tests/names.sh`.

## M3: IPv6

- **Nodes and switchboards speak IPv6** ([ADR 0027](docs/adr/0027-ipv6-is-a-second-socket.md)): a second socket beside the
  IPv4 one, global IPv6 addresses as host candidates, `--listen` as a list (`[::1]:4001`, a bare port for both), a
  switchboard that may be reached over either, and a global IPv6 address counted as public for relaying. The switch answers
  IPv6 neighbour solicitations for hosts across the line, as it does ARP. Tested (`tests/ipv6.sh`): everything over IPv6
  only, and two nodes that reach the switchboard over IPv4 but each other only over IPv6, with 100 frames each way;
  `tests/m2.sh` pings across two LANs by IPv6 and sees the local answer. Not tested: a real IPv6 network.

## M3: crossed handshakes settled by a tie-break

- **Two nodes that start handshakes at the same moment now always end on one session.** The one whose initiator has
  the lower key id stands; the other end forgets its own handshake and answers. Before, each end finished its own and
  discarded the session it had made for the other's, so about one start in three (two statically configured peers that
  both dial) left each end on a session the other had forgotten, and frames were dropped until the next rekey. Found
  through the DHCP test, which failed intermittently for that reason; `tests/start.sh` starts twelve pairs together
  (about a third fail on the old code). Two related changes: the end that is not the session's initiator rekeys after
  `rekey + min(10 s, rekey/4)`, which at a short interval is inside the hard limit (it used to be after it), and an end
  that is answering the other's handshake does not start one of its own meanwhile.

## M3: port spray

- **A strict NAT against an easy one now connects directly.** The candidate list carries a marker saying the sender
  is strict; the strict end opens 256 sockets and sends from each to the other end, the easy end probes random ports of
  the strict end's address at 100 a second, and the socket a probe lands on becomes that peer's own. Two strict
  NATs still go through a relay. Tested with a cone and a symmetric NAT model, calling from each end in turn, with 100
  frames each way after (`tests/m1.sh`, `sym` mode, which used to expect the call to fail).

## M3: operator-managed lines

- **A line may have an operator** ([ADR 0026](docs/adr/0026-a-line-may-have-an-operator.md)). The founder names an
  authority key (`up --authority`); from then on only that key's admits and evictions count. A newcomer brings the
  operator's admit (`up --admit`), `longwire revoke` carries an eviction, and `longwire operator` signs both on a
  machine that runs no node. Members keep the operator's evictions and tell each member they link to, so a node that
  was offline still hears. Status gains `managed`, `authority` and `id_full`. Tested in `tests/operator.sh`: join with
  an admit, refused without one or with another key's, a member's own evict refused, an eviction carried by a member,
  and a founder that was offline hearing of it on its return.

## M3: `longwire answer`

- **Change the answer policy while the node runs.** `longwire answer known` (or `ask`, `auto`, `never`); with no
  argument it shows the current one. The running `up` reads it at each ring. Tested in `tests/names.sh`.

## M3: self-describing candidates

- **Each candidate carries its length** (`len type port address`), so a reader can skip an address family it does
  not know. This is the one IPv6 change that had to come before a public switchboard exists
  ([ADR 0025](docs/adr/0025-every-candidate-carries-its-own-length.md)). IPv6 itself stays last in M3.

## M3: NAT-PMP

- **A mapped address as a candidate.** A node asks its default gateway for a mapping of its UDP port (NAT-PMP, RFC 6886),
  shows it as `mapped` in status, and offers it to the other side. `--nat-pmp off` turns it off. Tested against a fake
  gateway in `tests/pmp.sh`; no real router has been tried.

## M3: NAT-type detection

- **`ECHO`.** A switchboard answers on its port plus one with the address it sees; a node compares the two and reports
  `nat` as `easy`, `strict` or `unknown` in its status, and says so when a call fails because of it. Tested through
  the cone and symmetric NAT models in `tests/m1.sh`.

## M3: number release

- **A number unheard for a year is released, then held back for another** (`--release-after`, default `365d`): the
  registry stores when each number was last heard, nobody else can be given a held number, and its own key coming home
  gets it back. Tested with a release time of 8 seconds by `tests/release.sh`, across a restart of the switchboard.

## M3: smaller things

- **A longer rekey for switchboard sessions** (`--sb-rekey`, 600 s), the same on the node and the switchboard.
- **A warning when two DHCP servers share a line:** the switch reads the offers that pass and emits `dhcp-conflict`
  once, with both addresses. Tested by `tests/dhcp.sh`.

## M3: the identity as words

- **`longwire key export` and `longwire key import`.** The seed as 33 words from the safety-phrase list (one per byte, then a
  checksum word); import checks it and refuses to overwrite an identity, and the words come back as the same key and number.
  Tested by `tests/key.sh`.

## M3: the registry of switchboard codes

- **A switchboard is given its short code the way a node is given a number** ([ADR 0024](docs/adr/0024-a-full-number-is-a-switchboard-code-and-a-local-number.md)):
  `longwire-switchboard --registry HOST:PORT/KEY` registers with a registry (any switchboard started with `--issue-codes`) over the normal
  handshake and is told its code in `NUMBER`; its nodes then show `+20 312-884-076`. The plan is prefix-free: `+1` goes to the
  switchboard named by `--public-switchboard`, then `20`..`49`, `500`..`649` (without `555`), `6500`.. and so on, each length keeping the
  upper half of its free prefixes to open the next. The derived `+0…` code keeps working beside the short one.
- `--registry` is required (`none` for a private switchboard, which keeps its derived code). A registry limits askers (`--codes-per-ip-day`,
  default 2), refuses when it is not a registry, and remembers its book in `codes.log`. New: event `code-assigned`, `lw plan`, status
  fields `switchboard_codes` (nodes) and `code` / `code_refused` / `codes_issued` (switchboards).
- **Tests:** `tests/registry.sh` (the plan, +1, +20, the per-address limit, a non-registry refusing, restarts keeping the book).
  `LW_KEEP=1` keeps a test's logs and state for a look.

## M3: full numbers

- **A full number is a switchboard code and a local number** ([ADR 0024](docs/adr/0024-a-full-number-is-a-switchboard-code-and-a-local-number.md)):
  `+0731042 312-884-076`. Every switchboard has a code derived from its key (a `0` and six digits; assigned codes never begin with `0`), with no registry and nothing to configure;
  your own switchboard's numbers are still dialed without it. `registered` events and `status` carry the full number; `dial`, `who`,
  `unpin`, `hangup` and `evict` take either form; another switchboard's code is refused plainly (federation is M9). Separators are optional: the plan is prefix-free.
- **Pins and line members name their switchboard by key id**, on the wire and in `known` and the saved line, so nothing
  collides the day there are two switchboards. Older files are read as belonging to your own switchboard. Members are 32
  bytes larger on the wire. Not yet built: the registry that assigns short codes.

## M3: caller ID and the directory

- **Names are opt-in claims** ([ADR 0023](docs/adr/0023-names-are-opt-in-claims.md)): `up --name TEXT` announces a name when
  you ring someone, `--listed` puts it in the switchboard's directory. Both default to off. A switchboard carries names and
  answers lookups unless started with `--caller-id off` / `--directory off`, and tells each node what it offers.
- **Directory:** `longwire who NAME` (3+ characters, up to 8 results) and `who lw1…`, and `longwire dial lw1…` to call a
  full address. Only listed nodes are found; a node may look up once a second (burst 5) and is told when it is too fast.
- **A listed name is unique, like a number:** bound to the first key that lists it (`names.log`, so it survives a restart),
  refused to anyone else whether they list it or only announce it, compared without regard to ASCII case, released when
  its owner drops it. The `register` event the switchboard script sees now carries the name and whether it is listed.
- **Behind it:** `DIAL`, `RING` and `REGISTER` carry optional parts as tagged trailers (the admit moved into one); names are
  validated (UTF-8, no control characters, 32 bytes) and escaped wherever they reach JSON. New messages `LOOKUP`, `FOUND`. `ring` events gain `name`; new event `found`; status gains `switchboard_offers`.
- **Tests:** `tests/names.sh` (two switchboards, quotes and backslashes in a name, unlisted nodes not found, rate limit).

## M3, stage 2: relaying and path upgrade

- **Relay** ([ADR 0008](docs/adr/0008-hard-nats-are-relayed-by-line-members.md), [PROTOCOL §5](docs/PROTOCOL.md#5-relay-built-m3-stage-2)):
  when two direct tries to a line member fail, a node asks a connected member to carry the pair's packets. The pair
  runs its own handshake and session through the relay, which sees only sizes and timing; a relay is a member with a
  public address (`--relay auto`), forwards by 24-bit route id after checking the sender's address, and holds 64 routes
  that expire after 60 s idle. The switchboard still never relays.
- **Path upgrade:** a relayed peer calls its member again through the switchboard (`--direct-retry`, 60 s doubling to
  10 min); when the punch lands, session traffic goes to the punched address as well, and the first authenticated datagram
  straight from the other end drops the relay. Event `path`; `connected` has `path` `relay` and `via`.
- **Behind it:** every datagram to a peer now goes through one function that knows the peer's path; a datagram that came
  out of a relay never moves a peer's address; `NODE_STATUS` gains `relay` and each peer's `path`; the packet dispatcher
  became a function of its own. `FRAME_SINGLE` went from 1432 to 1428 so a wrapped full frame still fits a PPPoE link.
- **Per-source `HELLO` limit:** 2 a second (burst 4) from any one address, on top of the global 20 a second.
- **Crossed handshakes:** `tests/crossed.sh` starts both ends at once behind a delaying proxy; the link comes up and keeps
  rekeying. A lower-key-id tie-break was tried and dropped: it made that case worse, and no stall could be reproduced.
- **`longwire who NUMBER`:** what the node knows of a number (full address, pin, line membership, path, safety phrase). It is
  local and asks the switchboard nothing; `LOOKUP` and dialing a full address stay planned.
- **Tests:** `tests/m3b.sh`: two members behind symmetric NATs and a public third; frames (and full-size, fragmented ones)
  cross the relay, the NATs are loosened, the pair goes direct, then the relay is shut down and the pair carries on. The
  NAT simulator moved to `tests/lwnat.py`.

## M3, stage 1: lines of more than two nodes

- **Lines** ([ADR 0022](docs/adr/0022-lines-form-by-vouching.md)): up to 16 nodes on one L2 segment, joined by number.
  A node joins by calling any member, which vouches for it with a signed (Ed25519) admit and hands it the line; the
  newcomer then calls every other member, presenting the admit, and a member that holds a valid admit lets it through
  without a prompt under every answer policy but `never`. The founder admits itself. An admit is valid if its signer is in
  the *persisted* member list and it is newer than any eviction of that key.
- **Eviction:** `longwire evict NUMBER` signs and sends an eviction, drops the member everywhere, rotates the line key and
  bars the key from ringing back in. Lines persist (`~/.longwire/lines`, the key sealed under the seed), so a restarted member
  rejoins on the admit it kept, with nobody asked. A node that finds itself on no complete mesh says so (`line-partial`).
- **Behind it:** the single call became a call table (a line is many calls at once); a call that creates a mesh edge is
  quiet when it fails and retried with a back-off; two members dialing each other at once are resolved by key id;
  `DIAL` and `RING` carry the admit as an opaque blob, and `REJECTED` now names the number so a caller with several dials
  open knows which one failed; the switchboard knows nothing of lines.
- **The site secret** for two boxes on one segment is derived from the line key (a rotated key is accepted alongside the
  old one for 30 seconds); `--site-key` still overrides it.
- **New commands and verbs:** `peers`, `evict`, `pickup ID`, `reject ID`, `hangup NUMBER`; new events `line-joined`,
  `member-joined`, `member-left`, `member-evicted`, `evicted`, `line-partial`, `line-complete`; `ring` gains `admit`.
- **Also:** handshake ids are unique among a node's concurrent handshakes (a line starts many at once); a node holds 32
  peers by default.
- **Tests:** `tests/m3.sh` builds four LANs as one subnet, joined by number: the mesh builds with no prompt on any member,
  all twelve host pairs ping, a broadcast reaches every site, a fourth site joins through a different member, a member is
  evicted and cannot dial back in while the rest are untouched, a killed member restarts and the mesh heals from its
  persisted state, and a member leaves.

## M2: splice, and the documentation made to match the code

- **TCC only, no exceptions** ([ADR 0021](docs/adr/0021-tcc-is-the-compiler-without-exception.md)): the gcc option and the
  gcc cross-check runs are gone, the Makefile says `override CC = tcc` (a compiler named on the command line changes
  nothing), `make lint` is TCC's own `-Wall -Werror`, the Android plan no longer names the NDK (whether TCC can build
  that library is an open item, ROADMAP M6), and `tests/docs.py` fails if another compiler is named.
- **Fixed after an independent review of the docs against the code:**
  - a switchboard started with the *node's* handshake budget (50, not 2000) because the role was read before it was set;
  - a token's reserved number, if taken, was silently replaced by a random one; now the registration is refused;
  - expired and superseded session keys, and a finished handshake's secrets, are erased, not just marked unused;
  - a registration finishing in milliseconds could complete before the node script subscribed to events, so the user saw
    nothing; a new subscriber is now told the registration state (`registered` or `register-refused`) on connecting;
  - the node narrated on stdout, which hibr holds back when redirected, so a service's log lines appeared late; it now
    narrates on stderr;
  - `longwire up` ignored SIGTERM while waiting for an event (hibr runs traps between commands); it now wakes every
    second, so a service manager's stop is prompt and stops the worker;
  - a restarted `longwire up` failed because a worker was already running; it now attaches to it;
  - `longwire setup splice` now prints `Environment=LONGWIRE_MOD=` so the privileged moment names the module by path;
  - the switchboard script's control socket now follows `--state`; the Makefile's `HIBR` is `HIBR_SRC` so it no longer
    clashes with the `HIBR` the tests use; the `site` event is narrated.
  - Documentation: the example number `312-884-071` fails its own check digit (now `312-884-076`); the symmetric-NAT test
    covered symmetric-against-cone only (a symmetric-against-symmetric run was added); the order of the capability drop and
    the fork, the seed's brief life in the module process, the MTU wording, the probe-replay window, the endianness
    list, what the tests assert (`at least two rekeys`), and a dozen smaller points were corrected.

- **Splice:** an `AF_PACKET` port on a NIC in promiscuous mode, with no interface created. Frames the box injects are not
  read back (`PACKET_IGNORE_OUTGOING` and a direction filter); unfinished TCP/UDP checksums from virtual NICs are
  completed; coalesced TCP frames of up to 64 KB are cut into line-sized segments instead of being dropped.
- **The switch:** frames over 1432 bytes travel as two datagrams and are rejoined; TCP MSS is clamped on SYN and SYN-ACK;
  flooded frames have a budget per peer; ARP requests for hosts across the line are answered locally; a dropped peer's
  learned MACs are flushed and traffic for them is flooded again.
- **Site groups:** boxes sharing one LAN segment and a secret announce themselves with authenticated probes, the lowest
  key id forwards, the others stand by and keep a list of the remote hosts, and on takeover re-announce them so the LAN's
  switches move at once. Tested: kill the active box, traffic resumes in about 4 seconds (the test allows up to 14).
- **`call-lost`:** a call that was up notices when its other end dies, reports it, and goes idle; the script decides
  whether to dial again.
- **Handshake cookies:** past half the handshake budget a node answers an `HS_INIT` fragment without a valid cookie with a
  59-byte `COOKIE` and does no work. A legitimate handshake completes during a sustained flood (tested).
- **`longwire setup splice NIC` / `setup jack`** print the one-time privileged step; `up --splice NIC --site-key FILE`.
- **Documentation:** the single `DECISIONS.md` became `docs/adr/`, one record per decision (20 of them); the architecture,
  protocol, switchboard, CLI, crypto, threat-model and build documents were rewritten to say what the code does, with
  one marker, `*(planned: M3)*`, for what it does not yet do; `tests/docs.py` compares them with the code on every
  `make check`; the roadmap is status only.
- **Tests:** `tests/m2.sh` builds two LANs as one subnet from unprivileged namespaces and bridges, and runs real ping, ARP,
  a 3 MB TCP transfer, broadcasts, a broadcast storm, the capability drop, and the failover. The helpers shared by the
  suites moved to `tests/lwtest.py`.
- **Fixed on the way:** a coalesced-frame drop that cost 10% TCP retransmissions (4 Mbit/s became about 50); a 16-byte
  cookie hashed as if it were 32; a frame-size limit that split every clamped segment; a failover that left the LAN
  pointing at the dead box.

## M1: dial tone

- **The switchboard** (`longwire-switchboard`, a hibr script over the module's `lw sb` worker): 9-digit numbers with a
  Damm check digit, bound to keys; token registration, a token that reserves a number, limits per source address and per
  callee; the engine mechanism with the script's policy in `register` and `dial` events.
- **Calls:** `dial`, `pickup`, `reject`, `hangup` between two nodes, with the answer policies `ask`, `known`, `auto` and
  `never`, a six-word safety phrase on both screens, and key pinning (written once the call is up; `unpin` forgets one).
- **NAT hole punching:** host and reflexive candidates, simultaneous authenticated `PUNCH`, verified through a userspace
  cone NAT; two strict NATs fail cleanly with a plain message.
- **Bootstrapping:** `HELLO` fetches a bundle from a key id and lets a stranger introduce itself to a switchboard.
- **Fixed on the way:** `registered` was announced again at every rekey; a refused node asked again every 2 seconds;
  pins were written before the safety phrase could be compared; the caller gave up on a ring at 30 s while the callee rang
  for 60.

## M0: first frame

- **The engine** (`engine/`): identity from one 32-byte seed; a hybrid X25519 + ML-KEM-768 Noise-IK handshake in two
  fragments; ChaCha20-Poly1305 data packets with a 4096-packet replay window; rekeying, keepalive and dead-peer
  detection; the learning switch with split horizon.
- **The hibr module** (`module/longwire.c`): the `lw` builtin and the `/dev/longwire/events` scheme; a forked worker
  that closes inherited descriptors, locks its key memory and clears every capability.
- **The node script** (`scripts/longwire.hibr`), the Makefile (`make`, `make check`), and the vendored Monocypher and
  PQClean ML-KEM-768, built with TCC unchanged apart from a five-line shim.
- **Tests:** `tests/m0.sh`: three nodes across a proxy that duplicates and bit-flips datagrams.
