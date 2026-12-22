"""Build GU slay quest overlays from the verified GU Sanctuary template."""

import struct
import zlib
from pathlib import Path

BOSS_SET = 0x2553701D
EX_QUEST = 41016
EXT, LINK, MESSAGE = 0x1BBFD18E, 0x00E0BB1C, 0x242BB29A


def members(raw):
    magic, version, entries = struct.unpack_from("<4sHH", raw)
    if (magic, version) != (b"ARC\0", 17) or 12 + 80 * entries > len(raw):
        raise ValueError("unexpected ARC directory")
    for i in range(entries):
        row = 12 + 80 * i
        name, kind, length, flags, start = struct.unpack_from("<64s4I", raw, row)
        name = name.split(b"\0", 1)[0].decode("ascii")
        if start + length > len(raw):
            raise ValueError(f"invalid ARC entry {name}")

        def unpack(start=start, length=length, flags=flags, name=name):
            packed = bytes(raw[start : start + length])
            size = flags & 0x1FFFFFFF
            data = (
                zlib.decompress(packed)
                if len(packed) != size or packed.startswith(b"\x78")
                else packed
            )
            if len(data) != size:
                raise ValueError(f"invalid unpacked size for {name}")
            return data

        yield name, kind, flags, memoryview(raw)[start : start + length], unpack


def archive(source, transform, *, omit=()):
    """Keep untouched ARC records and compressed payloads byte-for-byte."""
    raw = source.read_bytes()
    records = []
    for name, kind, flags, packed, unpack in members(raw):
        if name in omit:
            continue
        replacement = transform(name, kind, unpack)
        if replacement is not None:
            if isinstance(replacement, list):
                for item_name, item_kind, data in replacement:
                    item_flags = flags & 0xE0000000 | len(data)
                    records.append((item_name, item_kind, item_flags, zlib.compress(data)))
                continue
            name, data = replacement
            packed = zlib.compress(data)
            flags = flags & 0xE0000000 | len(data)
        records.append((name, kind, flags, packed))
    # Rebuild the directory so superseded monster data is absent from the package.
    out = bytearray(raw[:12])
    struct.pack_into("<H", out, 6, len(records))
    out.extend(bytes(80 * len(records)))
    out.extend(bytes(-len(out) % 0x8000))
    for i, (name, kind, flags, packed) in enumerate(records):
        struct.pack_into(
            "<64s4I",
            out,
            12 + 80 * i,
            name.encode("ascii"),
            kind,
            len(packed),
            flags,
            len(out),
        )
        out.extend(packed)
    return out
