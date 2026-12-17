#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Builds this folder's romfs_ext/GameData/Reliance.bin.ips (recruitment requirements -80%) from the player's own game file.

Usage: build_patch.py [path to Reliance.bin]  (Windows: double-click make_ips.cmd, or drag Reliance.bin onto it)
Without a path it uses the RomFS the game reads: [fs] romfs in EshmelWeave.ini, two folders up (the folder with EshmelWeave-launcher.exe and
mods/), absolute or relative to that folder; else nup_dump/updates/131072/romfs, else nup_dump/base/romfs. Then it runs
make_ips.py, which checks the table and writes the patch next to itself. No game data is shipped with this mod.
"""
import configparser
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.normpath(os.path.join(HERE, "..", ".."))


def ini_romfs():
    ini = os.path.join(GAME, "EshmelWeave.ini")
    if not os.path.isfile(ini):   # a folder the Eshmel Weave launcher has not opened yet still has Crest.ini
        ini = os.path.join(GAME, "Crest.ini")
    if not os.path.isfile(ini):
        return None
    cp = configparser.ConfigParser(strict=False, interpolation=None, inline_comment_prefixes=(";", "#"))
    try:
        with open(ini, encoding="utf-8-sig", errors="replace") as f:
            cp.read_file(f)
        v = cp.get("fs", "romfs", fallback="").strip().strip('"')
    except configparser.Error:
        return None
    return os.path.normpath(os.path.join(GAME, v)) if v else None


def main():
    if len(sys.argv) > 1:
        candidates = [sys.argv[1]]
    else:
        romfs = [ini_romfs(), os.path.join(GAME, "nup_dump", "updates", "131072", "romfs"),
                 os.path.join(GAME, "nup_dump", "base", "romfs")]
        candidates = [os.path.join(r, "GameData", "Reliance.bin") for r in romfs if r]
    src = next((c for c in candidates if os.path.isfile(c)), None)
    if not src:
        print("Reliance.bin was not found. Looked at:")
        for c in candidates:
            print("  " + c)
        print("Give the path of your game's romfs/GameData/Reliance.bin (the RomFS set in EshmelWeave.ini, [fs] romfs).")
        return 1
    print("Reading " + src)
    return subprocess.call([sys.executable, os.path.join(HERE, "make_ips.py"), src])


if __name__ == "__main__":
    sys.exit(main())
