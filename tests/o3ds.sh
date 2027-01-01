#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Run on the host. No 3DS SDK or network access required.
set -euo pipefail
cd "$(dirname "$0")/.."
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
for test in o3ds_pipe o3ds_range; do
    "${CXX:-c++}" -std=c++17 -O2 -Wall -Wextra -Werror -pedantic -pthread \
        -Iinclude "tests/$test.cc" -o "$work/$test"
    if command -v timeout >/dev/null; then
        timeout 20 "$work/$test"
    else
        "$work/$test"
    fi
done
echo 'O3DS tests passed'
