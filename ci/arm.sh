#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
cd "$(dirname "$0")/.."
: "${DEVKITPRO:?Set DEVKITPRO}"
export DEVKITARM="${DEVKITARM:-$DEVKITPRO/devkitARM}"
export PATH="$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH"
backend=${1:-httpc}
case "$backend" in httpc|curl) ;; *) echo 'expected httpc or curl' >&2; exit 2 ;; esac
target="review-$backend"
config="release,targets=elf,http_backend=$backend,update_base=https://example.invalid/update,nb_base=https://example.invalid/api,cdn_base=https://example.invalid/content,site_url=https://example.invalid"
perl build.pl --init --target "$target" --configure "$config"
build() {
    make -j"${JOBS:-3}" -f ".build-stage/$target.target.mk" -f ci/objects.mk \
        -o data/dark.hstx -o data/light.hstx "$@"
}
build prep
build objects
for obj in httpclient install; do
    arm-none-eabi-readelf -h ".build-stage/$target/source/$obj.o" | grep 'Machine:.*ARM'
done
