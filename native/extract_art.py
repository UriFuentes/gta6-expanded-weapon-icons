#!/usr/bin/env python3
"""Takes gun_art.bin out of a released ExpandedWeaponIcons.asi. Usage: extract_art.py <asi> <gun_art.bin>"""
import struct
import sys


def resource(pe: bytes, name: str) -> bytes:
    u16 = lambda at: struct.unpack_from("<H", pe, at)[0]
    u32 = lambda at: struct.unpack_from("<I", pe, at)[0]
    head = u32(0x3C)
    if pe[:2] != b"MZ" or pe[head:head + 4] != b"PE\0\0" or u16(head + 24) != 0x20B:
        sys.exit("not a 64-bit Windows library")
    sections = head + 24 + u16(head + 20)

    def offset(rva: int) -> int:
        for s in range(sections, sections + 40 * u16(head + 6), 40):
            if u32(s + 12) <= rva < u32(s + 12) + u32(s + 16):
                return rva - u32(s + 12) + u32(s + 20)
        sys.exit("damaged file")

    root = offset(u32(head + 24 + 112 + 16))

    def walk(folder: int, named: bool):
        for e in range(folder + 16, folder + 16 + 8 * (u16(folder + 12) + u16(folder + 14)), 8):
            key, to = u32(e), u32(e + 4)
            is_it = named
            if key >> 31:
                at = root + (key & 0x7FFFFFFF)
                is_it = pe[at + 2:at + 2 + 2 * u16(at)].decode("utf-16-le") == name
            if to >> 31:
                yield from walk(root + (to & 0x7FFFFFFF), is_it)
            elif is_it:
                start = offset(u32(root + to))
                yield pe[start:start + u32(root + to + 4)]

    found = next(walk(root, False), None)
    return found or sys.exit(f"no {name} in this file")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    with open(sys.argv[1], "rb") as f:
        art = resource(f.read(), "GUN_ART")
    with open(sys.argv[2], "wb") as f:
        f.write(art)
    print(f"{sys.argv[2]}: {len(art)} bytes")
