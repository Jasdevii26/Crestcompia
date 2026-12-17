#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Packs the Eshmel Weave mods into one zip a player extracts next to EshmelWeave-launcher.exe:
#   bash tools/release/make_mods_package.sh <version> [output folder, default work/mods-package]
#   -> EshmelWeave-mods-<version>.zip
# Holds only files written in this repo: the .pchtxt code patches (addresses and our own instructions), the gift-info and
# growth-info DLLs built here from mods/gift-info and mods/growth-info, and the recruitment patch's generator script. No game data: the recruitment
# .ips is built on the player's PC from their own Reliance.bin (make_ips.cmd), never shipped.
# Needs MinGW-w64 (x86_64-w64-mingw32-gcc, or CC) and zip.
set -euo pipefail
ver="${1:?usage: make_mods_package.sh <version> [output folder]}"
repo="$(cd "$(dirname "$0")/../.." && pwd)"
out="${2:-$repo/work/mods-package}"
mkdir -p "$out"
out="$(cd "$out" && pwd)"   # absolute: the zip is written from inside the stage folder
stage="$out/stage"
rm -rf "$stage"
mkdir -p "$stage/mods"

modjson() { # folder, name, category, description
    printf '{\n  "name": "%s",\n  "version": "%s",\n  "author": "Eshmel Weave",\n  "description": "%s",\n  "category": "%s"\n}\n' \
        "$2" "$ver" "$4" "$3" > "$stage/mods/$1/mod.json"
}

# code patches: mods\<name>\exefs\<file>.pchtxt, applied at Set up
for m in levelup_min_stats exam_no_level_penalty; do
    mkdir -p "$stage/mods/$m/exefs"
    cp "$repo/patches/$m/$m.pchtxt" "$stage/mods/$m/exefs/"
done
modjson levelup_min_stats "Level-up: at least 5 stats" gameplay "At least 5 stats rise on every level-up. Needs Set up."
modjson exam_no_level_penalty "Class exams ignore level" gameplay "The exam pass rate no longer drops for a unit below the ideal level. Needs Set up."

# gift info: a DLL code mod, needs the Eshmel Weave runtime (crest.hud)
bash "$repo/mods/gift-info/build.sh" "$stage/build" >/dev/null
mkdir -p "$stage/mods/gift-info/exefs"
cp "$stage/build/gift-info/exefs/gift_info.dll" "$stage/mods/gift-info/exefs/"
cp "$repo/mods/gift-info/README.md" "$stage/mods/gift-info/README.md"
rm -rf "$stage/build"
modjson gift-info "Gift info" interface "Favourite gifts and support gain for the character you talk to, on an on-screen card."

# growth info: a DLL code mod with hook sites (the stat colours, applied at Set up); the card needs the Eshmel Weave runtime (crest.hud)
bash "$repo/mods/growth-info/build.sh" "$stage/build" >/dev/null
mkdir -p "$stage/mods/growth-info/exefs"
cp "$stage/build/growth-info/exefs/growth_info.dll" "$stage/build/growth-info/exefs/growth_info.sites" "$stage/mods/growth-info/exefs/"
cp "$repo/mods/growth-info/README.md" "$stage/mods/growth-info/README.md"
rm -rf "$stage/build"
modjson growth-info "Growth info" interface "Growth rates by class on the class change and class exam screens (on-screen card), and stat colours by class in the character window. Needs Set up for the colours."

# recruitment -80%: the generator only; make_ips.py writes romfs_ext\GameData\Reliance.bin.ips into this folder
s="$stage/mods/scout_requirements_80"
mkdir -p "$s"
cp "$repo/patches/scout_requirements_80/make_ips.py" "$repo/patches/scout_requirements_80/README.md" "$s/"
cp "$repo/tools/release/mods-package/make_ips.cmd" "$repo/tools/release/mods-package/build_patch.py" "$s/"
modjson scout_requirements_80 "Recruitment requirements -80%" gameplay "Support, fame, gold and item requirements cut by 80%. Run make_ips.cmd once to build it from your own game file."

# own names, so extracting next to EshmelWeave-launcher.exe doesn't replace the game package's README.txt
cp "$repo/tools/release/mods-package/README.txt" "$stage/EshmelWeave-mods-README.txt"
cp "$repo/LICENSE" "$stage/EshmelWeave-mods-LICENSE.txt"

# CRLF for the files players open in Notepad or run in cmd
for f in "$stage/EshmelWeave-mods-README.txt" "$s/make_ips.cmd"; do sed -i 's/\r\?$/\r/' "$f"; done

zipf="$out/EshmelWeave-mods-$ver.zip"
rm -f "$zipf"
(cd "$stage" && zip -qr -X "$zipf" .)
echo "$zipf"
(cd "$stage" && find . -type f | sort)
