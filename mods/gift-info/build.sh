#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds gift_info.dll with MinGW-w64 (Linux or MSYS2): bash mods/gift-info/build.sh [output folder, default mods/gift-info/out]
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$here/../.." && pwd)"
out="${1:-$here/out}"
cc="${CC:-x86_64-w64-mingw32-gcc}"
mkdir -p "$out/gift-info/exefs"
"$cc" -std=c11 -O2 -Wall -Wextra -shared -static-libgcc -s -o "$out/gift-info/exefs/gift_info.dll" "$here/gift_info.c" \
    -isystem "$repo/runtime/include" -isystem "$repo/recomp/include"
echo "built $out/gift-info/exefs/gift_info.dll"
