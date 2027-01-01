#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
cd "$(dirname "$0")/../.."
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
"${CXX:-g++}" -std=c++20 -O2 -pthread -Wall -Wextra -Itests/direct -Iinclude \
    tests/direct/test.cc -o "$work/test"
timeout 20s "$work/test" >/dev/null
