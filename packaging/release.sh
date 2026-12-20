#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Publish a checked release, every step in order, from the release worktree (the commit the check ran on). The HOLD round with the other sessions
# that write the four shared repositories comes first and is not this script's: run it only once they have cleared.
#
#   packaging/release.sh [--dry-run] VERSION
#
# Steps: the four shared repositories brought up to date (stops if one has changes of its own or has diverged); the catalogue (the scripts, the
# pane, the bar item, the strip module, the bundle; the index re-signed against HIBR_TREE; only those files committed; pushed); the deb, rpm and
# pacman packages published by hibr's publish scripts; the Android app built, signed and verified, and with the deb copied to $HOME; the app on the
# forge's release of the tag, the only APK kept there (packaging/android-release.sh); the CHANGELOG's "Published:" line in the main tree,
# committed, the tag made on the release commit, both pushed. --dry-run checks everything it needs and changes nothing.
#
# Environment: HIBR_TREE (a built hibr tree for mkindex, default /home/osakka/hibr), HIBR_SRC_PUBLISH (hibr's tree with packaging/*/publish.sh,
# default /home/osakka/hibr), APPS/APT/RPM/ARCH (the four repositories, default ~/hibr-apps, ~/hibr-apt, ~/hibr-rpm, ~/hibr-arch), LW_KEYSTORE and
# LW_KEYPASS (the app's signing key and its password file, default ~/.config/longwire/android.keystore and .pass), FORGE_PASS (the forge login's
# password file, default ~/.config/cix/lab-forge.token, the lab account's; it goes into a 0600 netrc that is removed at the end, never onto a command line), COMMIT_TRAILER
# (trailer lines for the CHANGELOG commit, if the one who runs it signs commits so).
set -eu
DRY=0
[ "${1:-}" = --dry-run ] && { DRY=1; shift; }
VER=${1:?usage: packaging/release.sh [--dry-run] VERSION}
cd "$(dirname "$0")/.."
WT=$PWD
MAIN=$(cd "$(git rev-parse --git-common-dir)/.." && pwd)
HIBR_TREE=${HIBR_TREE:-/home/osakka/hibr}
HP=${HIBR_SRC_PUBLISH:-/home/osakka/hibr}
APPS=${APPS:-$HOME/hibr-apps}; APT=${APT:-$HOME/hibr-apt}; RPM=${RPM:-$HOME/hibr-rpm}; ARCH=${ARCH:-$HOME/hibr-arch}
KS=${LW_KEYSTORE:-$HOME/.config/longwire/android.keystore}
KP=${LW_KEYPASS:-$HOME/.config/longwire/android.keystore.pass}
FP=${FORGE_PASS:-$HOME/.config/cix/lab-forge.token}
SDK=$HOME/.cache/longwire-android
REL=$(git rev-parse --short HEAD)
say() { echo "release: $*"; }
die() { echo "release: $*" >&2; exit 1; }

# --- what must be true before anything is touched
[ "$(cat VERSION)" = "$VER" ] || die "this tree is $(cat VERSION), not $VER"
[ -z "$(git status --porcelain)" ] || die "the release tree has changes of its own"
[ "$WT" != "$MAIN" ] || die "run it from the release worktree (git worktree add ../my-vpn-NNNN <commit>), not the main tree"
grep -q "^## $VER\$" "$MAIN/CHANGELOG.md" || die "CHANGELOG.md in $MAIN has no '## $VER' section"
! git -C "$MAIN" rev-parse -q --verify "refs/tags/v$VER" > /dev/null || die "v$VER is tagged already"
P=build/pkg
for f in "$P/longwire_${VER}-1_amd64.deb" "$P/longwire-${VER}-1.x86_64.rpm" "$P/longwire-${VER}-1-x86_64.pkg.tar.zst"; do
	[ -r "$f" ] || die "no $f: run 'make packages' (the check's pkg test makes them)"
done
for r in "$APPS" "$APT" "$RPM" "$ARCH"; do
	[ -z "$(git -C "$r" status --porcelain)" ] || die "$r has changes of its own"
done
for f in "$KS" "$KP" "$FP" "$HIBR_TREE/build/hibr" "$HP/packaging/deb/publish.sh"; do
	[ -r "$f" ] || die "no $f"
done
APKS=$(ls -d "$SDK"/sdk/build-tools/*/apksigner 2> /dev/null | tail -1)
[ -x "$APKS" ] || die "no apksigner under $SDK"
say "v$VER from $REL in $WT: everything is in place"
[ $DRY = 0 ] || { say "dry run: nothing changed"; exit 0; }

# --- the four repositories, up to date
for r in "$APPS" "$APT" "$RPM" "$ARCH"; do
	git -C "$r" fetch -q origin
	git -C "$r" merge -q --ff-only "origin/$(git -C "$r" rev-parse --abbrev-ref HEAD)" || die "$r has diverged from its origin"
done

# --- the catalogue
(
	cd "$APPS"
	./addapp --kind cli "$WT/scripts/longwire.hibr" > /dev/null
	./addapp --kind cli "$WT/scripts/longwire-switchboard.hibr" > /dev/null
	for f in apps/switchboard.hibr control-panel/longwire.hibr menubar/longwire.hibr control-strip/longwire.hibr bundles/longwire.json; do
		./addapp "$WT/$f" > /dev/null
	done
	HIBR_TREE=$HIBR_TREE ./mkindex > /dev/null
	files=$(git status --porcelain | awk '{print $2}')
	for f in $files; do
		case $f in bundles/*longwire*|bundles/apps/switchboard.hibr|index.html|index.json|index.json.asc) ;; *) die "the catalogue changed a file that is not longwire's: $f" ;; esac
	done
	git commit -q -m "longwire $VER" -- $files
	git push -q
)
A=$(git -C "$APPS" rev-parse --short HEAD)
say "catalogue $A"

# --- the packages
( cd "$HP" && sh packaging/deb/publish.sh "$WT/$P/longwire_${VER}-1_amd64.deb" > /dev/null && \
	sh packaging/rpm/publish.sh "$WT/$P/longwire-${VER}-1.x86_64.rpm" > /dev/null && \
	sh packaging/arch/publish.sh "$WT/$P/longwire-${VER}-1-x86_64.pkg.tar.zst" > /dev/null )
for r in "$APT" "$RPM" "$ARCH"; do
	[ -z "$(git -C "$r" status --porcelain)" ] && [ "$(git -C "$r" rev-list --count '@{u}..HEAD')" = 0 ] || die "$r is not clean and pushed after its publish"
done
D=$(git -C "$APT" rev-parse --short HEAD); R=$(git -C "$RPM" rev-parse --short HEAD); K=$(git -C "$ARCH" rev-parse --short HEAD)
say "packages hibr-apt $D, hibr-rpm $R, hibr-arch $K"

# --- the app, and the owner's copies
sh android/build-apk.sh > /dev/null 2>&1 || die "the app did not build"
PATH=$SDK/jdk/bin:$PATH "$APKS" sign --ks "$KS" --ks-pass "file:$KP" --out "$HOME/longwire-$VER.apk" "build/android/longwire-$VER.apk.unsigned"
PATH=$SDK/jdk/bin:$PATH "$APKS" verify "$HOME/longwire-$VER.apk" || die "the signed app does not verify"
cp "$P/longwire_${VER}-1_amd64.deb" "$HOME/"
say "copies in $HOME: longwire-$VER.apk, longwire_${VER}-1_amd64.deb"

# --- the record and the tag
(
	cd "$MAIN"
	python3 - "$VER" "$A" "$D" "$R" "$K" << 'EOF'
import sys
ver, a, d, r, k = sys.argv[1:]
c = open("CHANGELOG.md").read()
h = "## " + ver + "\n\n"
assert c.count(h) == 1
c = c.replace(h, h + f"Published: hibr-apps {a}, hibr-apt {d}, hibr-rpm {r}, hibr-arch {k}.\n\n", 1)
open("CHANGELOG.md", "w").write(c)
EOF
	git commit -q -m "CHANGELOG: $VER published (hibr-apps $A, hibr-apt $D, hibr-rpm $R, hibr-arch $K)" ${COMMIT_TRAILER:+-m "$COMMIT_TRAILER"} -- CHANGELOG.md
	git tag "v$VER" "$REL"
	git push -q origin HEAD "v$VER"
)
say "tagged v$VER on $REL and pushed"

# --- the app on the forge, the only one kept there
N=$(mktemp)
chmod 600 "$N"
trap 'rm -f "$N"' EXIT
printf 'machine git.uk.home.arpa login lab password %s\n' "$(cat "$FP")" > "$N"
( cd "$MAIN" && NETRC=$N sh packaging/android-release.sh "$VER" "$HOME/longwire-$VER.apk" )
say "done: v$VER is published; tell the sessions \"done\", and remove this worktree (git worktree remove $WT)"
