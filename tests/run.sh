#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
cd "$(dirname "$0")/.."
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
bash tests/pipe.sh
"${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror -Iinclude tests/range.cc -o "$work/range"
"$work/range"
echo "Content-Range tests passed"
"${CXX:-g++}" -std=c++20 -Wall -Wextra -Werror -Itests/session -Iinclude tests/session/test.cc -o "$work/session"
"$work/session"
echo "Session validation passed"
bash tests/direct/run.sh
bash tests/qr/run.sh
python3 -B tests/https/run.py
