#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Offline test with simulated libctru and the real quirc decoder.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
qr="$here/../../direct/qr"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
cd "$work"
"${CC:-cc}" -std=gnu11 -O2 -c "$qr"/quirc/*.c
"${CXX:-c++}" -std=c++17 -O2 -Wall -Wextra -Werror -I"$here" -I"$qr" \
    "$here/test.cc" ./*.o -lm -o test
timeout 10s ./test
