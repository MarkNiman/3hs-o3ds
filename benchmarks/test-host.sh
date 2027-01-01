#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
"${HOST_CC:-cc}" -std=c11 -D_POSIX_C_SOURCE=200809L -DBENCH_HOST -Wall -Wextra -Werror -O2 \
    -pthread -Iinclude source/rxengine.c tests/test_rxengine.c -o "$work/rxengine"
"$work/rxengine"
python3 -B -m unittest discover -s tests -p 'test_*.py' -v
