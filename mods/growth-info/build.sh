#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds growth_info.dll with MinGW-w64 (Linux or MSYS2): bash mods/growth-info/build.sh [output folder, default mods/growth-info/out]
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$here/../.." && pwd)"
out="${1:-$here/out}"
cc="${CC:-x86_64-w64-mingw32-gcc}"
mkdir -p "$out/growth-info/exefs"
"$cc" -std=c11 -O2 -Wall -Wextra -shared -static-libgcc -s -o "$out/growth-info/exefs/growth_info.dll" "$here/growth_info.c" \
    -isystem "$repo/runtime/include" -isystem "$repo/recomp/include"
cp "$here/growth_info.sites" "$out/growth-info/exefs/growth_info.sites"
echo "built $out/growth-info/exefs/growth_info.dll (+ growth_info.sites)"
