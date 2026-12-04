#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Publish the signed Android app on the forge's release of its tag, and keep only the newest: the release vVERSION gets the APK (and that version's
# CHANGELOG section as its notes), and every other release's APK is deleted, so the forge holds one app at a time.
#
#   NETRC=FILE packaging/android-release.sh VERSION APK
#
# NETRC is a netrc file (mode 0600) with the forge account's login: the password is read from it by curl and never appears on a command line.
# FORGE (default https://git.uk.home.arpa/api/v1/repos/itdlabs/longwire) and CA (default ~/.site-ca.pem) name the forge and its certificate authority.
set -eu
VER=${1:?version}
APK=${2:?apk}
NETRC=${NETRC:?a netrc file with the forge login}
FORGE=${FORGE:-https://git.uk.home.arpa/api/v1/repos/itdlabs/longwire}
CA=${CA:-$HOME/.site-ca.pem}
TAG=v$VER
NAME=longwire-$VER.apk
cd "$(dirname "$0")/.."
[ -r "$APK" ] || { echo "android-release: no $APK" >&2; exit 1; }
api() { curl -sS --fail-with-body --netrc-file "$NETRC" --cacert "$CA" "$@"; }

# the release of the tag, made if there is none, with the version's CHANGELOG section as its notes
notes=$(awk -v h="## $VER" '$0 == h { on = 1; next } on && /^## / { exit } on { print }' CHANGELOG.md)
id=$(api "$FORGE/releases/tags/$TAG" 2> /dev/null | python3 -c 'import json,sys; print(json.load(sys.stdin)["id"])' 2> /dev/null || true)
if [ -z "$id" ]; then
	body=$(python3 -c 'import json,sys; print(json.dumps({"tag_name": sys.argv[1], "name": "longwire " + sys.argv[2], "body": sys.argv[3]}))' "$TAG" "$VER" "$notes")
	id=$(api -X POST -H 'Content-Type: application/json' -d "$body" "$FORGE/releases" | python3 -c 'import json,sys; print(json.load(sys.stdin)["id"])')
fi

# the APK on it, in place of any older upload of the same name
for a in $(api "$FORGE/releases/$id/assets" | python3 -c 'import json,sys; [print(x["id"]) for x in json.load(sys.stdin) if x["name"] == sys.argv[1]]' "$NAME"); do
	api -X DELETE "$FORGE/releases/$id/assets/$a" > /dev/null
done
api -X POST -F "attachment=@$APK;filename=$NAME" "$FORGE/releases/$id/assets?name=$NAME" > /dev/null

# and no APK on any other release: one app on the forge
api "$FORGE/releases?limit=100" | python3 -c '
import json, sys
for r in json.load(sys.stdin):
    if r["id"] != int(sys.argv[1]):
        for a in r.get("assets", []):
            if a["name"].endswith(".apk"):
                print(r["id"], a["id"])' "$id" | while read -r rid aid; do
	api -X DELETE "$FORGE/releases/$rid/assets/$aid" > /dev/null
done
url=$(api "$FORGE/releases/$id/assets" | python3 -c 'import json,sys; [print(x["browser_download_url"]) for x in json.load(sys.stdin) if x["name"] == sys.argv[1]]' "$NAME")
echo "android-release: $TAG has $NAME: $url"
