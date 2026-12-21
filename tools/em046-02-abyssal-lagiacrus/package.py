"""Build the Abyssal Lagiacrus quest and stage overlay from the 002 resources."""
import argparse
import hashlib
import json
import math
import re
import struct
import zlib
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from custom_stage_ui import localized_ui
from frontier_quest import BOSS_SET, EXT, LINK, MESSAGE, archive, emit, members
from gear import build_gear

OLD_QUEST = "0011582"
QUEST = "10011582"
SPECIES = 0x022E
HOST = 0x002E
MAP = 52
AREAS = 4
ICON = 6003
ITEMS = dict(zip(range(3919, 3925), range(6025, 6031)))
LANGUAGES = ("eng", "fre", "ger", "ita", "spa", "chT", "chS")
QUEST_EXTENSIONS = {EXT: ".ext", LINK: ".qdl", MESSAGE: ".gmd"}
QUEST_SOURCE = {
    "loc/arc/quest/q0011582.arc": "1d5a3908152c9a72cedaabedbbe734c83a952121214a8c37b3df866662da67d1",
    "loc/quest/questData/questData_0011582.ext": "9a077d9d27e124fe9c35b35ed129815a1793b0e231a93b3304767924e9042e0e",
    "arc/enemy/em046_02.arc": "0aed4a4ea12aace0abdd0f8dfe887937a94d013d3792cd5ee5520d4b8282d984",
    "arc/stage/m62d/m62d.arc": "4845e5ee72efde3fa92ff1b816e2c8205cf38a5bdec1d8cbf8ee088b68e0bb72",
}

SPAWN_NAMES = {
    "b_wat046_00": "b_ab52_em046_02",
    "b_ab11582": "b_ab52_empty",
    "z_ab11582": "z_ab52_empty",
}


def sha256(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def u16(data, offset):
    return struct.unpack_from("<H", data, offset)[0]


def u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def field(value):
    data = value.encode("ascii")
    if len(data) >= 16:
        raise ValueError(f"Quest reference exceeds 15 bytes: {value}")
    return data.ljust(16, b"\0")


def quest_name(name):
    if name in SPAWN_NAMES:
        return SPAWN_NAMES[name]
    if name.startswith("rem_ab11582"):
        return name.replace("rem_ab11582", "rem_ab52_")
    return name.replace(OLD_QUEST, QUEST)


def quest_ext(data):
    out = bytearray(data)
    if (u32(out, 12), out[20], u16(out, 32), u16(out, 100)) != (11582, 1, SPECIES, HOST):
        raise ValueError("Unexpected 002 quest, target or spawn record")
    if any(u16(out, offset) for offset in (114, 128, 142, 156)):
        raise ValueError("Abyssal quest must contain one monster")
    struct.pack_into("<I", out, 12, int(QUEST))
    out[20] = MAP
    struct.pack_into("<H", out, 100, SPECIES)
    out[214:219] = bytes(5)
    for i, language in enumerate(LANGUAGES):
        offset = 223 + 20 * i
        if u32(out, offset) != MESSAGE or out[offset + 4:offset + 20] != field(f"{OLD_QUEST}_{language}"):
            raise ValueError(f"Unexpected QD reference for {language}")
        out[offset + 4:offset + 20] = field(f"{QUEST}_{language}")
    return bytes(out)


def quest_links(data):
    out = bytearray(data)
    for offset in range(8, len(out), 20):
        name = out[offset + 4:offset + 20].split(b"\0", 1)[0].decode("ascii")
        new = QUEST if name == "11582" else quest_name(name)
        out[offset + 4:offset + 20] = field(new)
    return bytes(out)


def quest_text(data):
    old = f"questData_{OLD_QUEST}".encode("ascii")
    new = f"questData_{QUEST}".encode("ascii")
    size = u32(data, 36)
    if data[40:41 + size] != old + b"\0":
        raise ValueError("Unexpected GMD label")
    header = bytearray(data[:40])
    struct.pack_into("<I", header, 36, len(new))
    return bytes(header) + new + b"\0" + data[41 + size:]


def quest_rewards(data):
    if len(data) != 184 or data[9] > 40:
        raise ValueError("Unexpected REM format")
    out = bytearray(data)
    for offset in range(24, 24 + 4 * out[9], 4):
        item = u16(out, offset)
        if item in ITEMS:
            struct.pack_into("<H", out, offset, ITEMS[item])
    return bytes(out)


def face_camp(entry):
    # Map 52, area 3 daytime SIS hunter start. SET yaw is measured from +Z.
    version, count, flags, area, yaw, x, y, z = struct.unpack("<f3I4f", entry)
    if (version, count, flags, area, yaw, x, y, z) != (1, 1, 0, 3, 0, -128, -28000, 225):
        raise ValueError("Unexpected Abyssal Lagiacrus SET")
    angle = math.degrees(math.atan2(3450 - x, 3600 - z)) % 360
    return entry[:16] + struct.pack("<f", angle) + entry[20:]


def build_quest(source, dest):
    path = source / f"loc/arc/quest/q{OLD_QUEST}.arc"
    original = list(members(path.read_bytes()))
    if [row[1] for row in original[-9:]] != [LINK, *([MESSAGE] * 7), EXT]:
        raise ValueError("Unexpected 002 quest ARC tail")
    renames = {f"questPlus_11582": f"questPlus_{QUEST}"}
    transforms = {EXT: quest_ext, LINK: quest_links, MESSAGE: quest_text, 0x5B3C302D: quest_rewards}

    def transform(name, kind, unpack):
        prefix, _, leaf = name.rpartition("\\")
        new_leaf = renames.get(leaf, quest_name(leaf))
        convert = transforms.get(kind)
        if new_leaf == leaf and convert is None:
            return None
        data = unpack()
        new_name = prefix + "\\" + new_leaf
        if kind in QUEST_EXTENSIONS:
            ext = QUEST_EXTENSIONS[kind]
            loose = Path(name.replace("\\", "/") + ext)
            if (source / loose).read_bytes() != data:
                raise ValueError(f"002 ARC and loose resource disagree: {loose}")
        if kind == BOSS_SET and new_leaf == "b_ab52_em046_02":
            data = face_camp(data)
        if convert is not None:
            data = convert(data)
        if kind in QUEST_EXTENSIONS:
            emit(dest, new_name.replace("\\", "/") + ext, data)
        return new_name, data

    packed = archive(path, transform)
    new_rows = list(members(packed))
    keys = {(kind, name.rsplit("\\", 1)[-1]) for name, kind, *_ in new_rows}
    for kind, name in struct.iter_unpack("<I16s", new_rows[-9][-1]()[8:]):
        reference = name.rstrip(b"\0").decode("ascii")
        leaf = f"questPlus_{reference}" if kind == 0x26BEC21C else reference
        if (kind, leaf) not in keys:
            raise ValueError(f"QDL refers to an absent ARC resource: {reference}")
    emit(dest, f"loc/arc/quest/q{QUEST}.arc", packed)
    manifest = [{
        "quest_id": int(QUEST), "category": "hub", "star": 14, "prowler": False,
        "group": [0, 0, 1], "unlock": {"kind": "always"}, "required_species": SPECIES,
        "required_map": MAP, "player_start_area": 3, "icons": [ICON],
    }]
    emit(dest, "table/quest/abyssal-water.json", (json.dumps(manifest, indent=2) + "\n").encode())


STAGE_TOKEN = re.compile(rb"(?<![A-Za-z0-9])m01(?=[dan\\_]|$)")
STAGE_ALIASES = {
    b"map01": b"map52", b"map_01dn": b"map_52dn", b"pec_m01": b"pec_m52",
    b"snd_m01": b"snd_m52", b"bgm_m01": b"bgm_m52", b"snd_fs_ase01": b"snd_fs_ase52",
    b"HD_m01a": b"HD_m52a",
}
PATH_FIELD = re.compile(rb"[A-Za-z0-9_\\/+.\-]{4,}\x00")


def stage_path(path):
    path = STAGE_TOKEN.sub(b"m52", path)
    for old, new in STAGE_ALIASES.items():
        path = path.replace(old, new)
    return path


def build_stage(source, dest):
    rels = ["arc/stage/m52d/m52d.arc", "loc/arc/stage/map_com/m52.arc"]
    rels += [f"arc/stage/m52d/a{area:02}.arc" for area in range(AREAS)]
    rels += [f"{lang}/arc/stage/map_com/m52_{lang}.arc" for lang in LANGUAGES]
    rels += [f"{lang}/arc/stage/mapUI/m52d/a{area:02}_ui_{lang}.arc"
             for lang in LANGUAGES for area in range(AREAS)]

    def transform(name, kind, unpack):
        original = unpack()
        data = original if kind == 0x167dbbff else PATH_FIELD.sub(lambda match: stage_path(match[0]), original)
        new_name = stage_path(name.encode("ascii")).decode("ascii")
        if new_name == name and data == original:
            return None
        return new_name, data

    for rel in rels:
        data = archive(source / rel.replace("m52","m62"), transform)
        emit(dest, rel, localized_ui(rel, data, 52))


def water_encounter(data):
    # JP v96 em069 group 5 slot 1. The longer GU slot calls host-only
    # subroutines including 1/62 and 1/29. These opcodes need no translation.
    slot = u32(data, 20 + 5*16) + 16
    length, start = struct.unpack_from("<II", data, slot)
    encounter = bytes.fromhex("0c00 0c0102 4200 000513 42ff 000509 0c02 000100 0cff ff")
    if length != 204 or data[start:start+7] != encounter[:7] or start+length > len(data):
        raise ValueError("Unexpected Lagiacrus encounter slot 5/1")
    out = bytearray(data)
    struct.pack_into("<I", out, slot, len(encounter))
    out[start:start+length] = encounter.ljust(length, b"\0")
    return bytes(out)


def build_monster(source, dest):
    rel = "arc/enemy/em046_02.arc"

    def transform(name, kind, unpack):
        if name == r"enemy\action_tune\em046_00_actiontune":
            # GU slot 35 is inherited. The locked 002 payload is the original
            # Lagiacrus FUP; preserve the resource key consumed by GU.
            if kind != 0x496F8F22 or hashlib.sha256(unpack()).hexdigest() != "639ae96ca5e30b23b38df9be60a9bbe667da6c691994e342099a8d44a5156006":
                raise ValueError("Unexpected inherited Lagiacrus FUP")
            return None
        if "em046_00" not in name:
            return None
        data = unpack()
        if kind == 0x3AABBA02 and name == r"enemy\cmd_tbl\em046_00_cmdtbl":
            # GU opcode 0x92 reads actor+0xB5F5, the registered species high
            # byte. The legacy DLL used 0 to select the private water root.
            if data[:4] != b"EMC\0" or u32(data, 16) == 0:
                raise ValueError("Missing Abyssal EMC group 0")
            root_entry = u32(data, 20)
            root_offset = u32(data, root_entry + 4)
            root_prefix = bytes((0x92, 0, 0x92, 1, 0, 0x20, 14))
            if data[root_offset:root_offset + len(root_prefix)] != root_prefix:
                raise ValueError("Unexpected Abyssal EMC water root selector")
            out = bytearray(data)
            out[root_offset + 4] = SPECIES >> 8
            data = water_encounter(out)
        elif kind == 0x33A84E14:
            if len(data) != 346:
                raise ValueError(f"Unexpected carve table: {name}")
            out = bytearray(data)
            for offset in range(26, len(out), 4):
                item = u16(out, offset + 2)
                if u16(out, offset) != 0xFFFF and item in ITEMS:
                    struct.pack_into("<H", out, offset + 2, ITEMS[item])
            data = bytes(out)
        data = PATH_FIELD.sub(lambda match: match[0].replace(b"em046_00", b"em046_02"), data)
        return name.replace("em046_00", "em046_02"), data

    packed = archive(source / rel, transform)
    keys = [(name, kind) for name, kind, *_ in members(packed)]
    if len(keys) != len(set(keys)):
        raise ValueError("Duplicate resource after remapping Abyssal keys")
    emit(dest, rel, packed)


def audit_flight_rows(archive_path):
    prefix = r"shell\em\em046_02_shell00\em046_02_00"
    assets = {(name, kind): unpack for name, kind, *_, unpack in members(archive_path.read_bytes())}
    hds = assets[prefix + "_hitdata", 0x4EB68CEE]()
    hts = assets[prefix + "_hitsize", 0x5653C1B0]()
    if hds[:4] != b"HDS\0" or hts[:4] != b"HTS\0" or u32(hds, 8) < 9:
        raise ValueError("Missing flight contacts in the private shell archive")
    result = []
    for row in range(3, 9):
        hit = 16 + row * 56
        group = hds[hit + 25]
        mouth = row in (3, 4)
        expected = [(1001, 270., 0.)] if mouth else [(255, 300., 0.), (255, 400., 400.)]
        if group >= u32(hts, 8) or struct.unpack_from("<3h", hds, hit) != (0, 99, 70 if mouth else 40):
            raise ValueError(f"Unexpected flight HDS row {row}")
        count, start = struct.unpack_from("<II", hts, 16 + group * 8)
        if count != len(expected):
            raise ValueError(f"Unexpected shape count for flight group {group}")
        for index, (anchor, radius, height) in enumerate(expected):
            shape = struct.unpack_from("<4HI9f", hts, start + index * 48)
            if shape != (anchor, 0, 0, 0, 0, radius, 0., height, 0., 0., 0., 0., 0., 0.):
                raise ValueError(f"Flight group {group} shape {index} differs from the controller")
        result.append({"row": row, "group": group, "shapes": count})
    return result


def audit_files_row(main, archive_path):
    """Expand the actual GU row and SDK overrides against the loaded ARC."""
    image = main.read_bytes()
    if hashlib.sha256(image).hexdigest() != "24c208c395c65727b21b5fa91af8381396e70cf421b0fcfee0345d8743298110":
        raise ValueError("Unexpected GU 1.4 main image")
    retail = dict(struct.unpack_from("<II", image, 0x1597EA4 + 8 * i) for i in range(137))
    row = u32(image, u32(image, 0x1839618) + 4 * retail[HOST])
    file_ids = 0x152984 + u32(image, 0x1529A0)
    repo = Path(__file__).resolve().parents[2]
    enum_source = (repo / "crates/mhgu-sdk/src/monster/species/resources.rs").read_text(encoding="utf-8")
    variants = re.search(r"pub enum ResourceSlot \{(.*?)\}", enum_source, re.S)[1]
    slots = {}
    index = 0
    for variant in variants.split(","):
        name, _, value = variant.strip().partition("=")
        if not name:
            continue
        if value:
            index = int(value)
        slots[name.strip()] = index
        index += 1
    runtime = (repo / "plugins/mhgu-sdk-runtime/src/species/custom.rs").read_text(encoding="utf-8")
    type_source = runtime.split("const TYPES:", 1)[1].split("= [", 1)[1].split("];", 1)[0]
    types = [int(value.strip(), 0) for value in type_source.split(",") if value.strip()]
    if len(types) != 51:
        raise ValueError("Unexpected SDK FILES layout")
    bindings = (repo / "plugins/em046-02-abyssal-lagiacrus/src/resources.rs").read_text(encoding="utf-8")
    overrides = {slots[slot]: path.replace("\\\\", "\\") for slot, path in re.findall(
        r'slot: ResourceSlot::(\w+), path: c"([^"]+)"', bindings)}
    def key(path, kind):
        return zlib.crc32(path.encode("ascii")) ^ 0xffffffff, kind
    actual = {key(path, kind): (path, unpack) for path, kind, *_, unpack in members(archive_path.read_bytes())}
    result = []
    for slot, kind in enumerate(types):
        file_id = u32(image, row + 4 * slot)
        if slot in overrides:
            path = overrides[slot]
            lookup = key(path, kind)
            origin = "override"
        elif file_id == 0xffffffff:
            result.append({"slot": slot, "source": "empty"})
            continue
        else:
            lookup = struct.unpack_from("<II", image, file_ids + 8 * file_id)
            origin = "inherited"
        if lookup not in actual or lookup[1] != kind:
            raise ValueError(f"Missing FILES slot {slot}: {origin} {lookup}")
        path, unpack = actual[lookup]
        result.append({"slot": slot, "source": origin, "path": path, "type": kind,
                       "carrier": "arc/enemy/em046_02.arc", "sha256": hashlib.sha256(unpack()).hexdigest()})
    return result


def copy_water_audio(source, dest):
    # The 002 repair externalizes these weapon banks and waves. Preserve
    # each package's resource path for GU's on-demand bank loader.
    for weapon in ("bow", "db", "hbg", "hh", "hm", "lance", "lbg", "ls", "sa", "sns"):
        bank = source / "water" / weapon
        samples = sorted(p for p in bank.rglob("*") if p.suffix in {".adpcm", ".srqr", ".sbkr"})
        if not samples:
            raise ValueError(f"No loose audio for {weapon}")
        for path in samples:
            emit(dest, path.relative_to(source), path.read_bytes())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--native", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--main", required=True, type=Path)
    for name in ("format-tool", "weapons-tool", "resident", "icon", "nro"):
        parser.add_argument("--" + name, required=True, type=Path)
    args = parser.parse_args()
    for rel, digest in QUEST_SOURCE.items():
        if sha256(args.native / rel) != digest:
            raise ValueError(f"Unexpected 002 resource: {rel}")
    args.output.mkdir(parents=True, exist_ok=False)
    dest = args.output / "romfs/nativeNX"
    build_quest(args.native, dest)
    build_stage(args.native, dest)
    build_monster(args.native, dest)
    files_row = audit_files_row(args.main, dest / "arc/enemy/em046_02.arc")
    flight_rows = audit_flight_rows(dest / "arc/enemy/em046_02.arc")
    copy_water_audio(args.native, dest)
    build_gear(args.native, dest, args.format_tool, args.weapons_tool, args.resident, ITEMS)
    emit(dest, "GUI/abyssal/species/em046_02.tex", args.icon.read_bytes())
    emit(dest, "plugins/em046_02_abyssal_lagiacrus.nro", args.nro.read_bytes())
    for track in ("MQ_FIGHT13", "MQ_MAPST07", "m07_a00d", "m01_a07d_in1", "m01_a07d_in2"):
        rel = f"sound/bgm/water/{track}.opus"
        emit(dest, rel, (args.native / rel).read_bytes())
    outputs = {
        path.relative_to(dest).as_posix(): sha256(path)
        for path in sorted(dest.rglob("*")) if path.is_file()
    }
    manifest = {
        "002_inputs": QUEST_SOURCE,
        "quest": int(QUEST), "map": MAP, "start_area": 3, "species": SPECIES, "host": HOST,
        "items": ITEMS, "icon": ICON, "equipment": 218, "equipment_model": 303,
        "files": outputs, "species_files_row": files_row, "flight_rows": flight_rows,
    }
    (args.output / "assembly.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
