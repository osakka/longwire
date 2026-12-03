#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# `longwire natprobe` behind a cone and a symmetric NAT (tests/natprobe.py). Needs unprivileged user and network namespaces (see docs/BUILD.md).
set -e
cd "$(dirname "$0")/.."
unshare -Urn python3 -I tests/natprobe.py
