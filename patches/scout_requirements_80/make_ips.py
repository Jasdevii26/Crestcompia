#!/usr/bin/env python3
"""Builds romfs_ext/GameData/Reliance.bin.ips: recruitment (scout) requirements cut by a percentage.

Reads the player's own GameData/Reliance.bin (never shipped in this repo) and writes an IPS patch that lowers, in every
row of the scout table (sheet "スカウト"), the three numbers a recruitment asks for:
  - 支援レベル  required support level with the leader (1 = no support needed)
  - 名声レベル  required fame level
  - 必要数      required amount: gold for money recruitments, item count for item recruitments
Each is multiplied by (100 - percent) / 100 and rounded up, and a requirement that was not 0 stays at least 1 (support
level 1 is the starting level, 0 support points). Negotiation difficulty (交渉難易度), the required story flags
and which item is asked for are not touched.

Usage: python make_ips.py <RomFS the game uses ([fs] romfs in EshmelWeave.ini)>/GameData/Reliance.bin [--percent 80] [--out FILE]
(default output: romfs_ext/GameData/Reliance.bin.ips next to this script)

Table format (GameData/*.bin): string and array pointers are stored as file offset - 0x20; each field descriptor is
32 bytes: name ptr, type-name ptr, min/max (2 x f32), element size (u32), offset in row (u32). Rows follow the field
list; each row is 0xa0 bytes here, its key pointer at +8 (set on a character's first row only) and its index (u16) at
+0x10.
"""
import argparse
import os
import struct
import sys

FIELDS = ("支援レベル", "名声レベル", "必要数")
EXPECTED_ROWS = 214  # update 131072


def cstr_at(d, off):
    end = d.index(b"\0", off)
    return d[off:end]


def find_string(d, text):
    needle = b"\0" + text.encode("utf-8") + b"\0"
    pos = d.find(needle)
    if pos < 0:
        sys.exit("string %s not found: not a Reliance.bin from this game?" % text)
    return pos + 1


def find_descriptor(d, name):
    """Offset of the 32-byte field descriptor whose name pointer points at `name`."""
    ptr = struct.pack("<Q", find_string(d, name) - 0x20)
    hits = []
    start = 0
    while True:
        i = d.find(ptr, start)
        if i < 0:
            break
        if i % 8 == 0:
            hits.append(i)
        start = i + 1
    if len(hits) != 1:
        sys.exit("expected one field descriptor for %s, found %d" % (name, len(hits)))
    return hits[0]


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("reliance", help="the game's romfs/GameData/Reliance.bin")
    ap.add_argument("--percent", type=int, default=80, help="how much to cut, 0-100 (default 80)")
    ap.add_argument("--out", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "romfs_ext", "GameData",
                                                  "Reliance.bin.ips"))
    ap.add_argument("--force", action="store_true", help="allow a row count other than update 131072's")
    a = ap.parse_args()
    if not 0 <= a.percent <= 100:
        sys.exit("--percent must be 0-100")
    keep = 100 - a.percent

    d = open(a.reliance, "rb").read()
    if len(d) >= 0x454F46:
        sys.exit("file too large for an IPS patch")
    desc = {}
    for name in FIELDS:
        at = find_descriptor(d, name)
        type_name = cstr_at(d, struct.unpack_from("<Q", d, at + 8)[0] + 0x20).decode()
        size, off = struct.unpack_from("<II", d, at + 24)
        desc[name] = (at, type_name, size, off)
    want = {"支援レベル": ("u8", 1), "名声レベル": ("u16", 2), "必要数": ("u16", 2)}
    for name, (t, s) in want.items():
        if desc[name][1:3] != (t, s):
            sys.exit("field %s is %s/%d, expected %s/%d" % (name, desc[name][1], desc[name][2], t, s))

    # Field list: descriptors are contiguous; the row data starts right after the last one.
    first = desc["支援レベル"][0] - 0x20  # ルート comes first
    if struct.unpack_from("<Q", d, first)[0] != find_string(d, "ルート") - 0x20:
        sys.exit("unexpected field order: ルート is not the field before 支援レベル")
    nfields = 0
    while struct.unpack_from("<Q", d, first + nfields * 32)[0] != 0:
        nfields += 1
    rows_at = first + nfields * 32
    row_size = 0xa0
    rows = 0
    while rows_at + (rows + 1) * row_size <= len(d) and \
            struct.unpack_from("<H", d, rows_at + rows * row_size + 0x10)[0] == rows:
        rows += 1
    if rows != EXPECTED_ROWS and not a.force:
        sys.exit("found %d scout rows, expected %d (update 131072). Use --force to build anyway." % (rows, EXPECTED_ROWS))

    def cut(v):
        return max(1, -(-v * keep // 100)) if v else 0

    records = []
    changed = 0
    for r in range(rows):
        base = rows_at + r * row_size
        for name in FIELDS:
            _, t, size, off = desc[name]
            fmt = "<B" if size == 1 else "<H"
            old = struct.unpack_from(fmt, d, base + off)[0]
            new = cut(old)
            if new != old:
                records.append((base + off, struct.pack(fmt, new)))
                changed += 1

    # Merge adjacent records (support level and fame level sit next to each other).
    merged = []
    for off, data in sorted(records):
        if merged and merged[-1][0] + len(merged[-1][1]) == off:
            merged[-1] = (merged[-1][0], merged[-1][1] + data)
        else:
            merged.append((off, data))
    out = bytearray(b"PATCH")
    for off, data in merged:
        out += off.to_bytes(3, "big") + len(data).to_bytes(2, "big") + data
    out += b"EOF"
    os.makedirs(os.path.dirname(a.out) or ".", exist_ok=True)
    open(a.out, "wb").write(out)
    print("%d scout rows, %d values lowered by %d%%, %d IPS records -> %s" % (rows, changed, a.percent, len(merged), a.out))


if __name__ == "__main__":
    main()
