"""ARC and quest record helpers for the fortress overlay."""

import struct
import zlib
from pathlib import Path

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


def emit(root, relative, contents):
    path = root / relative
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(contents)


def quest_messages(data):
    count, length, label = struct.unpack_from("<I4xII", data, 24)
    start = 41 + label
    fields = data[start:].decode().split("\0")
    if count != 7 or len(data) != start + length or len(fields) != 8 or fields[-1]:
        raise ValueError("unexpected quest GMD layout")
    return start, fields


def reward_table(rows, material_ids):
    """Encode a GU REM lane, reserving the last of the 40 rows for its terminator."""
    data = bytearray(struct.pack("<fI", 1., 1) + bytes(176))
    if not isinstance(rows, list) or len(rows) > 39:
        raise ValueError("a reward lane must be a list of at most 39 rows")
    if not rows:
        return data
    data[8:10] = bytes((1, len(rows)))
    total = 0
    for index, row in enumerate(rows):
        if (not isinstance(row, dict) or set(row) != {"item", "quantity", "weight"}
                or any(type(v) is not int for v in row.values())):
            raise ValueError(f"invalid reward row {row}")
        item, quantity, weight = row["item"], row["quantity"], row["weight"]
        if not (1 <= item <= 2990 or item in material_ids):
            raise ValueError(f"unregistered reward item {item}")
        if not (1 <= quantity <= 99 and 1 <= weight <= 100):
            raise ValueError(f"invalid quantity or weight for reward item {item}")
        total += weight
        struct.pack_into("<HBB", data, 24 + 4 * index, item, quantity, weight)
    if total != 100:
        raise ValueError(f"reward weights sum to {total}, expected 100")
    struct.pack_into("<I", data, 24 + 4 * len(rows), 0xFF000000)
    return data
