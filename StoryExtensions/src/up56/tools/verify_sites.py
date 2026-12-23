#!/usr/bin/env python3
"""Verify the GTA VI 1.0.2.1 dismemberment patch sites offline.

Usage:
    python tools/verify_sites.py "E:\\Games\\GTAVI\\game_scarlett_master.exe"

Exit code 0 when every site matches; 1 otherwise.
"""

from __future__ import annotations

import hashlib
import struct
import sys
from pathlib import Path

SITES = [
    ("bullet cooldown", 0x4AEF88E, bytes.fromhex("0F8226020000")),
    ("type-1 cooldown", 0x4AEFBCC, bytes.fromhex("0F828E000000")),
    ("explosion cooldown", 0x4AF0044, bytes.fromhex("0F8215020000")),
    ("secondary cooldown #1", 0x4AF0E50, bytes.fromhex("772D")),
    ("secondary cooldown #2", 0x4AF0EB8, bytes.fromhex("774B")),
    ("corpse window #1", 0x4AF0F3A, bytes.fromhex("10270000")),
    ("corpse window #2", 0x4AF0F7A, bytes.fromhex("10270000")),
    ("corpse window #3", 0x4AF0FA9, bytes.fromhex("10270000")),
    ("corpse window #4", 0x4AF0FCD, bytes.fromhex("10270000")),
]


def pe_sections(data: bytes):
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe : pe + 4] != b"PE\0\0":
        raise ValueError("not a PE image")
    count = struct.unpack_from("<H", data, pe + 6)[0]
    optional_size = struct.unpack_from("<H", data, pe + 20)[0]
    optional = pe + 24
    magic = struct.unpack_from("<H", data, optional)[0]
    if magic == 0x20B:
        image_size = struct.unpack_from("<I", data, optional + 56)[0]
    elif magic == 0x10B:
        image_size = struct.unpack_from("<I", data, optional + 56)[0]
    else:
        raise ValueError(f"unsupported PE magic 0x{magic:04X}")
    table = optional + optional_size
    sections = []
    for index in range(count):
        offset = table + index * 40
        name = data[offset : offset + 8].rstrip(b"\0").decode(errors="replace")
        virtual_size, virtual_address, raw_size, raw_pointer = struct.unpack_from(
            "<IIII", data, offset + 8
        )
        sections.append((name, virtual_address, virtual_size, raw_pointer, raw_size))
    return image_size, sections


def read_rva(data: bytes, sections, rva: int, size: int):
    for _name, virtual_address, virtual_size, raw_pointer, raw_size in sections:
        if virtual_address <= rva < virtual_address + max(virtual_size, raw_size):
            offset = raw_pointer + (rva - virtual_address)
            return data[offset : offset + size]
    return None


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__.strip())
        return 2
    path = Path(sys.argv[1])
    data = path.read_bytes()
    image_size, sections = pe_sections(data)
    print(f"file:  {path}")
    print(f"size:  {len(data):,} bytes")
    print(f"image: {image_size:,} bytes")
    print(f"sha256: {hashlib.sha256(data).hexdigest()}")
    print()

    failed = False
    for label, rva, expected in SITES:
        got = read_rva(data, sections, rva, len(expected))
        ok = got == expected
        failed |= not ok
        shown = got.hex().upper() if got is not None else "OUT OF IMAGE"
        print(f"{'OK' if ok else 'MISMATCH':8}  {label:22}  +0x{rva:08X}  {shown}")

    print()
    print("result:", "NOT PATCHABLE" if failed else "all sites match")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
