#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Offline smoke test for the standalone 3hs Direct package. No SDK required."""
import argparse
from hashlib import sha256
from pathlib import Path
import struct

NET = Path(__file__).resolve().parents[1] / "direct" / "net"


def require(ok, message):
    if not ok:
        raise ValueError(message)


def root_files(rom):
    # 3dsxtool embeds the level-3 RomFS directly. Walk the root's file list
    # rather than counting strings that might also occur in the executable.
    size, _, _, root, _, _, _, files, length, data = struct.unpack_from("<10I", rom)
    require(size == 40 and size <= root < files <= files + length <= data <= len(rom),
            "invalid RomFS table offsets")
    entry, = struct.unpack_from("<I", rom, root + 12)
    result = {}
    while entry != 0xFFFFFFFF:
        require(entry + 32 <= length, "bad RomFS file offset")
        pos = files + entry
        parent, entry, start, count, _, n = struct.unpack_from("<IIQQII", rom, pos)
        require(parent == 0 and pos + 32 + n <= files + length and data + start + count <= len(rom),
                "invalid RomFS file record")
        name = rom[pos + 32:pos + 32 + n].decode("utf-16le")
        require(name not in result, "duplicate or cyclic RomFS entry")
        result[name] = rom[data + start:data + start + count]
    return result


def check(image, combined=False):
    magic, header, reloc, _, _, code, ro, data, bss, icon, size, rom = struct.unpack_from(
        "<4sHH9I", image)
    require((magic, header, reloc) == (b"3DSX", 44, 8), "invalid extended 3DSX header")
    records = sum(struct.unpack_from("<6I", image, header))
    end = header + 3 * reloc + code + ro + data - bss + 4 * records
    require(code and data >= bss and end == icon and icon + size <= rom < len(image),
            "invalid segment or metadata offsets")
    require(size == 0x36C0 and image[icon:icon + 4] == b"SMDH", "missing SMDH")
    for lang in (0, 1):  # Japanese and English
        pos = icon + 8 + lang * 512
        title = image[pos:pos + 128].decode("utf-16le").split("\0", 1)[0]
        require(title == ("3hs O3DS" if combined else "3hs Direct"), "wrong SMDH title")

    files = root_files(image[rom:])
    if combined:
        require("supplemental_font.bcfnt" in files and "seeddb.bin" in files,
                "missing catalog assets")
        require(b"3hs DIRECT" in image and b"O3DS-fork/0.1" in image,
                "expected both modes")
    for name in ("cacert.pem", "MPL-2.0.txt"):
        require(files.get(name) == (NET / "romfs" / name).read_bytes(),
                f"missing or mismatched romfs:/{name}")
    digest = sha256(files["cacert.pem"]).hexdigest()
    require(digest + "  cacert.pem" in (NET / "CA.md").read_text(encoding="utf-8"),
            "CA bundle digest does not match direct/net/CA.md")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("package", type=Path)
    parser.add_argument("--combined", action="store_true")
    args = parser.parse_args()
    try:
        check(args.package.read_bytes(), args.combined)
    except (OSError, ValueError, struct.error) as exc:
        parser.exit(1, f"3DSX check failed: {exc}\n")
    print("OK: 3DSX, SMDH, RomFS CA bundle and MPL license")
