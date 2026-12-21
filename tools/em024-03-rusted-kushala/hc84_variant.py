"""Import an HC84-Test-002 nativeNX payload into the XR-compatible 0x0418 slot."""
import json
import struct
import zlib

OLD = b"em024_03"
NEW = b"em024_04"


def convert(name, raw):
    if name.endswith(("questData_11024084", "questData_11024084.ext")):
        data = bytearray(raw)
        if struct.unpack_from("<I", data, 12)[0] != 11024084:
            raise ValueError(name)
        for off in (32, 100):
            if struct.unpack_from("<H", data, off)[0] != 792:
                raise ValueError((name, off))
            struct.pack_into("<H", data, off, 1048)
        return bytes(data)
    if name.endswith(("questLink_11024084", "questLink_11024084.qdl")):
        if raw.count(b"b_m20em024_03") != 1:
            raise ValueError(name)
        return raw.replace(b"b_m20em024_03", b"b_m20em024_04")
    return raw


def rekey_arc(raw):
    if raw[:4] != b"ARC\0":
        raise ValueError("expected GU ARC")
    out = bytearray(raw[:struct.unpack_from("<I", raw, 88)[0]])
    seen = set()
    for i in range(struct.unpack_from("<H", raw, 6)[0]):
        entry = 12 + 80 * i
        name, kind, length, size, pos = struct.unpack_from("<64sIIII", raw, entry)
        name = name.replace(OLD, NEW)
        if (name, kind) in seen:
            raise ValueError(name)
        seen.add((name, kind))
        packed = raw[pos:pos + length]
        if kind in (0x1BBFD18E, 0x00E0BB1C):
            payload = convert(name.rstrip(b"\0").decode("ascii"), zlib.decompress(packed))
            if len(payload) != (size & 0x3FFFFFFF):
                raise ValueError(name)
            packed = zlib.compress(payload, 6)
        struct.pack_into("<64sIIII", out, entry, name, kind, len(packed), size, len(out))
        out.extend(packed)
    return bytes(out)


def migrate(path, data):
    if path.endswith(("/em024_03.arc", "/q11024084.arc")):
        data = rekey_arc(data)
    elif path.endswith(("/quest/hc84.json", "/monster_reward/hc84.json")):
        table = json.loads(data)
        entries, field = (table, "required_species") if isinstance(table, list) else (table["rewards"], "species")
        if len(entries) != 1 or entries[0][field] != 792:
            raise ValueError(path)
        entries[0][field] = 1048
        data = (json.dumps(table, ensure_ascii=False, indent=2) + "\n").encode()
    else:
        data = convert(path, data)
    return path.replace("em024_03", "em024_04"), data
