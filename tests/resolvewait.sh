#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A switchboard name that resolves only after the node starts (tests/resolvewait.py). Needs unprivileged user, network and mount namespaces.
set -e
cd "$(dirname "$0")/.."
unshare -Urnm python3 -I tests/resolvewait.py
