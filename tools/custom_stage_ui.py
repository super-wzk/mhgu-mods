"""Keep a localized map texture available under the same map's English GUI key."""
import struct
import zlib
from pathlib import Path

from frontier_quest import members


def localized_ui(path, data, map_id):
    parts = Path(path).parts
    if not parts or parts[0] not in ("fre", "ger", "ita", "spa"):
        return data
    if parts[1:4] not in (("arc", "stage", "map_com"), ("arc", "stage", "mapUI")):
        return data
    entries = list(members(data))
    key = f"\\map\\m{map_id}\\"
    name, kind, flags, _, unpack = next(
        entry for entry in entries if entry[1] == 0x22948394 and key in entry[0]
    )
    english = "eng" + name[3:]
    if any(row[0] == english for row in entries):
        return data
    offset = 12 + 80 * len(entries)
    if offset + 80 > min(struct.unpack_from("<I", data, pos + 76)[0]
                         for pos in range(12, offset, 80)):
        raise ValueError(f"No room in ARC directory for {english}")
    packed = zlib.compress(unpack().replace(name.encode(), english.encode()), 6)
    result = bytearray(data)
    struct.pack_into("<H", result, 6, len(entries) + 1)
    struct.pack_into("<64s4I", result, offset, english.encode(), kind,
                     len(packed), flags, len(data))
    result.extend(packed)
    return bytes(result)
