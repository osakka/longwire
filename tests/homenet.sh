#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The owner's home in namespaces (tests/homenet.py): the desktop on the Wi-Fi, the boxes behind br-2's NAT, both behind the Wi-Fi router. Needs unprivileged
# user and network namespaces and nft (NFT= an nft binary); skipped without nft.
set -e
cd "$(dirname "$0")/.."
unshare -Urn python3 -I tests/homenet.py
