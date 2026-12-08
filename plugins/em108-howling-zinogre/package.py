"""Convert Howling Zinogre, build its species plugin, and package the Hub encounter."""

import argparse
import json
import os
import shutil
import struct
import subprocess
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent
# Hub Shagaru quests in the Sanctuary. Each row keeps its tier and access conditions.
# Frontier quests use 11xxxxxx IDs declared in quest.json (copied to table/quest/howling_zinogre.json).
QUESTS = (
    (10334, 11000001, 4, 24),
    (10701, 11000002, 5, 47),
    (11408, 11000003, None, 80),
)
QUEST_MANIFEST_SRC = ROOT / "quest.json"
EX_QUEST = 41016
HOWLING = (11 << 8) | 57  # em057_11 (0x0B39), matching MHF-Z species 146 variant 11
HOWLING_TAG = "em057_11"
ANCIENT_RUINS_MAP = 70
ANCIENT_RUINS_SPAWN = (0.0, 0.0, -800.0)
EXT, LINK, MESSAGE = 0x1BBFD18E, 0x00E0BB1C, 0x242BB29A
TITLES = {
    "chS": ("极吼雷狼龙", "讨伐一头极吼雷狼龙"),
    "chT": ("極吼雷狼龍", "討伐一頭極吼雷狼龍"),
    "eng": ("Howling Zinogre", "Slay a Howling Zinogre"),
    "fre": ("Zinogre hurlant", "Terrasser un Zinogre hurlant"),
    "ger": ("Heulender Zinogre", "Erlege einen Heulenden Zinogre"),
    "ita": ("Zinogre ululante", "Uccidi uno Zinogre ululante"),
    "spa": ("Zinogre aullador", "Abate a un Zinogre aullador"),
}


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


def build_data(native, dest):
    quest_dir = Path("loc/arc/quest")
    if (native / f"arc/enemy/{HOWLING_TAG}.arc").exists():
        raise ValueError(f"species {HOWLING_TAG} is already present")

    def quest_file(number):
        return quest_dir / f"q{number:07d}.arc"

    reference = list(members((native / quest_file(EX_QUEST)).read_bytes()))
    ex = next(unpack() for _, kind, _, _, unpack in reference if kind == EXT)
    no_sub = {name.split("\\")[0]: quest_messages(unpack())[1][6]
              for name, kind, _, _, unpack in reference if kind == MESSAGE}
    extensions = {EXT: ".ext", LINK: ".qdl", MESSAGE: ".gmd"}
    for source, target, increase, hp_rank in QUESTS:
        old, new = f"{source:07d}", f"{target:07d}"
        if (native / quest_file(target)).exists():
            raise ValueError(f"quest ID {target} already occupied")
        original = native / quest_file(source)
        links = next(unpack() for _, k, _, _, unpack in members(original.read_bytes()) if k == LINK)
        # First two reward lines and the side-objective reward. Keep the template supplies.
        rewards = {links[8 + 20 * i + 4:8 + 20 * i + 20].split(b"\0")[0].decode():
                   f"rem_{7 + lane}{target % 100000:05d}" for lane, i in enumerate((8, 9, 10))}
        overrides = {"b_m16em072_00": f"b_m{ANCIENT_RUINS_MAP:02d}{HOWLING_TAG}", **rewards}
        seen = set()
        def patch_fixed_slot(buf, offset, new_text):
            raw = new_text.encode("ascii")
            if len(raw) >= 16:
                raise ValueError(f"slot string too long: {new_text}")
            buf[offset:offset + 16] = raw.ljust(16, b"\0")
        def encounter(name, kind, unpack):
            leaf = name.rsplit("\\", 1)[-1]
            if leaf in overrides:
                seen.add(leaf)
                if leaf in rewards:
                    data = struct.pack("<fI", 1., 1) + bytes(176)
                else:
                    data = bytearray(unpack())
                    struct.pack_into("<3f", data, 0x14, *ANCIENT_RUINS_SPAWN)
                    data = bytes(data)
                return name.replace(leaf, overrides[leaf]), data
            if old not in name:
                return None
            name = name.replace(old, new)
            data = bytearray(unpack())
            if kind == EXT:
                if (struct.unpack_from("<fI", data) != (203., 1) or data[20] != 16
                    or struct.unpack_from("<I", data, 12)[0] != source or data[32] != 72 or data[100] != 72):
                    raise ValueError(f"unexpected Shagaru template {source}")
                struct.pack_into("<I", data, 12, target)
                data[20] = ANCIENT_RUINS_MAP
                for field in (32, 100):
                    struct.pack_into("<H", data, field, HOWLING)
                if data[214:219] != bytes((61, 0, 0, 0, 0)):
                    raise ValueError(f"unexpected Shagaru quest icons {source}")
                data[214] = 197  # First one-based icon beyond GU's two 98-tile sheets.
                data[40:46] = ex[40:46]  # no optional Shagaru break or mount objective
                data[105:108] = (ex[105:108] if increase is None
                                 else bytes(value + increase for value in data[105:108]))
                data[105] = hp_rank
                # Patch the 7 fixed 16-byte `<quest_id>_<lang>` slots in-place to preserve EXT length.
                for lang in TITLES:
                    needle = f"{old}_{lang}".encode("ascii")
                    pos = data.find(needle)
                    if pos < 0:
                        raise ValueError(f"missing EXT message link {old}_{lang}")
                    patch_fixed_slot(data, pos, f"{new}_{lang}")
            elif kind == LINK:
                link_map = {f"supp_{old}": f"supp_{new}", **overrides}
                matched = set()
                for off in range(8, len(data), 20):
                    slot = data[off + 4:off + 20].split(b"\0", 1)[0].decode("ascii")
                    if slot in link_map:
                        patch_fixed_slot(data, off + 4, link_map[slot])
                        matched.add(slot)
                missing = set(overrides) - matched
                if missing:
                    raise ValueError(f"missing link(s) {sorted(missing)}")
            elif kind == MESSAGE:
                lang = name.split("\\", 1)[0]
                start, fields = quest_messages(data)
                fields[0], fields[4] = TITLES[lang]
                fields[1], fields[2], fields[6] = "MHF-Z", fields[4], no_sub[lang]
                new_label = f"questData_{new}".encode("ascii")
                payload = "\0".join(fields).encode()
                data = bytearray(data[:40]) + new_label + b"\0" + payload
                struct.pack_into("<I", data, 32, len(payload))
                struct.pack_into("<I", data, 36, len(new_label))
            else:
                data = data.replace(old.encode(), new.encode())
            if kind in extensions:
                emit(dest, Path(*name.split("\\")).with_suffix(extensions[kind]), data)
            return name, data
        emit(dest, quest_file(target), archive(original, encounter))
        if seen != set(overrides):
            raise ValueError(f"incomplete quest template {source}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("romfs", type=Path)
    parser.add_argument("--dat", type=Path, default=os.environ.get("MHFZ_DAT"))
    parser.add_argument("--python", default=os.environ.get("MHFZ_PYTHON", "python3"))
    args = parser.parse_args()
    if not args.dat:
        parser.error("supply --dat or MHFZ_DAT")
    env = dict(os.environ)
    env.pop("RUSTUP_TOOLCHAIN", None)
    output = ROOT / "dist/em108-howling-zinogre"
    output.parent.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        package = Path(tmp) / "new"
        native = package / "romfs/nativeNX"
        build_data(args.romfs / "nativeNX", native)
        repo = ROOT.parents[1]
        icon = native / f"GUI/frontier/species/{HOWLING_TAG}.tex"
        icon.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(
            ["cargo", "run", "--quiet", "--release", "--manifest-path",
             str(repo / "tools/mhfz-monster-port/Cargo.toml"), "--bin", "quest-icon", "--",
             "--dat", str(args.dat.resolve()), "--species", "146", "--output", str(icon)],
            cwd=repo, env=env, check=True,
        )
        enemy = native / f"arc/enemy/{HOWLING_TAG}.arc"
        enemy.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(
            [
                "cargo",
                "run",
                "--quiet",
                "--release",
                "--manifest-path",
                str(repo / "tools/mhfz-monster-port/Cargo.toml"),
                "--",
                "--profile",
                str(ROOT / "port.toml"),
                "--dat",
                str(args.dat.resolve()),
                "--romfs",
                str(args.romfs.resolve()),
                "--vita",
                str(repo / "mhfz/eboot.bin.elf"),
                "--python",
                args.python,
                "--output",
                str(enemy),
            ],
            cwd=repo,
            env=env,
            check=True,
        )
        assets = ROOT / "target/assets"
        assets.mkdir(parents=True, exist_ok=True)
        shutil.move(str(enemy.with_suffix(".bindings.rs")), assets / "bindings.rs")
        subprocess.run(
            [
                "cargo",
                "run",
                "--quiet",
                "--release",
                "--manifest-path",
                str(repo / "tools/mhfz-stage-port/Cargo.toml"),
                "--",
                "--dat",
                str(args.dat.resolve()),
                "--romfs",
                str(args.romfs.resolve()),
                "--output",
                str(native),
                "--map-id",
                str(ANCIENT_RUINS_MAP),
            ],
            cwd=repo,
            env=env,
            check=True,
        )
        subprocess.run(
            ["cargo", "forge", "build", "--release"], cwd=ROOT, env=env, check=True
        )

        def commands(name, kind, unpack):
            if (name, kind) == (rf"enemy\cmd_tbl\{HOWLING_TAG}_cmdtbl", 0x3AABBA02):
                emit(native, Path(f"enemy/{HOWLING_TAG}/main.emc"), unpack())

        archive(enemy, commands)
        emit(
            native,
            "plugins/em108_howling_zinogre.nro",
            (ROOT / "em108_howling_zinogre.nro").read_bytes(),
        )
        manifest_bytes = QUEST_MANIFEST_SRC.read_bytes()
        manifest = json.loads(manifest_bytes)
        expected_ids = [target for _, target, _, _ in QUESTS]
        actual_ids = [entry["quest_id"] for entry in manifest]
        if actual_ids != expected_ids:
            raise ValueError(f"quest.json IDs {actual_ids} do not match QUESTS {expected_ids}")
        if any(entry.get("required_species") != HOWLING for entry in manifest):
            raise ValueError(f"quest.json required_species must match HOWLING ({HOWLING})")
        emit(native, "table/quest/howling_zinogre.json", manifest_bytes)
        backup = Path(tmp) / "previous"
        if output.exists():
            output.rename(backup)
        try:
            package.rename(output)
        except OSError:
            if backup.exists():
                backup.rename(output)
            raise
    print(output)


if __name__ == "__main__":
    main()
