#!/usr/bin/env bash
# 3hs O3DS, GPL-3.0-or-later. No SDK or network access needed.
set -euo pipefail
cd "$(dirname "$0")/.."
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
"${CXX:-g++}" -std=c++20 -O2 -Wall -Wextra -Werror -pedantic -pthread \
    -Iinclude tests/pipe.cc -o "$work/pipe"
timeout 20s "$work/pipe"
