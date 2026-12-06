#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# A switchboard's name that pointed at the wrong address when the node started (tests/sbmoved.py). Needs unprivileged user, network and mount namespaces.
set -e
cd "$(dirname "$0")/.."
unshare -Urnm python3 -I tests/sbmoved.py
