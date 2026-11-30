"""Build the Extreme Gunlance Forge overlay from local game data."""

import argparse
import os
import shutil
import struct
import subprocess
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent
CONVERTER = ROOT.parents[1] / "tools" / "mhfz2mhgu"
MOTION = {0x76820D81: "lmt"}
SOUND = {0x358012E8: "vib", 0x1BCC4966: "srqr", 0x15D782FB: "sbkr", 0x79C47B59: "adpcm"}
EFFECT = {
    0x5A525C16: "pel",
    0x6D5AE854: "efl",
    0x58A15856: "mod",
    0x2749C8A8: "mrl",
    0x241F5DEB: "tex",
}


def unpack(archive, destination, prefix, kinds):
    data = archive.read_bytes()
    magic, version, count = struct.unpack_from("<4sHH", data)
    if (magic, version) != (b"ARC\0", 17):
        raise ValueError(f"Invalid ARC {archive.name}")
    paths = set()
    for i in range(count):
        name, kind, packed, size, start = struct.unpack_from(
            "<64s4I", data, 12 + 80 * i
        )
        name = name.rstrip(b"\0").decode().replace("\\", "/")
        if not name.startswith(prefix) or ".." in name.split("/"):
            raise ValueError(f"Unexpected resource path {name}")
        raw = zlib.decompress(data[start : start + packed])
        if len(raw) != (size & 0x1FFFFFFF):
            raise ValueError(f"Incorrect size for {name}")
        path = destination / f"{name}.{kinds[kind]}"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(raw)
        paths.add(path)
    return paths


def extract_shell_geometry(vita_elf, output):
    elf = vita_elf.read_bytes()
    header, = struct.unpack_from("<I", elf, 28)
    stride, count = struct.unpack_from("<HH", elf, 42)
    segments = [struct.unpack_from("<8I", elf, header + stride * i) for i in range(count)]

    def read(address, size):
        for kind, start, base, _, length, *_ in segments:
            if kind == 1 and base <= address and address + size <= base + length:
                offset = start + address - base
                return elf[offset:offset + size]
        raise ValueError(f"Vita shell address outside loaded segments: {address:08x}")

    # 81E482A0 indexes these type-38 attack and shape tables.
    attacks, = struct.unpack("<I", read(0x827409E4, 4))
    shapes = struct.unpack("<13I", read(0x82C7A470, 13 * 4))
    geometry = bytearray(read(attacks, 8 * 40))
    for pointer in shapes:
        row = read(pointer, 40)
        if row[:2] != b"\x7e\0":
            raise ValueError("Unexpected Vita shell shape anchor")
        geometry.extend(row[12:])
    output.write_bytes(geometry)


def package(dat, romfs):
    assets = ROOT / "target/assets"
    subprocess.run(
        [
            "cargo",
            "run",
            "--release",
            "--manifest-path",
            CONVERTER / "Cargo.toml",
            "--",
            "gunlance",
            dat,
            "--gu-weapon",
            romfs / "nativeNX/arc/player/quest/w00.arc",
            "-o",
            assets,
        ],
        check=True,
    )
    extract_shell_geometry(ROOT.parents[1] / "mhfz/eboot.bin.elf", assets / "shell_geometry.bin")
    motions = assets / "motions.arc"
    env = os.environ.copy()
    env.pop("RUSTUP_TOOLCHAIN", None)
    subprocess.run(
        ["cargo", "forge", "build", "--release"], cwd=ROOT, env=env, check=True
    )
    overlay = ROOT / "dist/gunlance-extreme"
    nx = overlay / "romfs/nativeNX"
    unpack(motions, nx, "player/mot/frontier_gl/", MOTION)
    for sex in "mf":
        (assets / f"{sex}.arc").unlink(missing_ok=True)
        for group in (0, 2, 4):
            (nx / f"player/mot/frontier_gl/{sex}_{group}.lmt").unlink(missing_ok=True)
    sounds = unpack(assets / "sound.arc", nx, "sound/se/pl/frontier_gl/", SOUND)
    for wave in (nx / "sound/se/pl/frontier_gl").glob("*/w[0-9]*.adpcm"):
        if wave not in sounds:
            wave.unlink()
    effects = unpack(assets / "effects/geometry.arc", nx, "effect/frontier_gl/", EFFECT)
    # GU retains one shape row for each submitted world contact.
    hit = nx / "player/hit/frontier_gl/shell.hts"
    hit.parent.mkdir(parents=True, exist_ok=True)
    hit.write_bytes(struct.pack("<4s5I", b"HTS\0", 0x20131015, 1, 0, 1, 24)
                    + struct.pack("<4H10f", 255, 0, 1, 0, *([0.] * 10)))
    for emitter in (nx / "effect/frontier_gl").glob("e*.efl"):
        if emitter.stem[1:].isdigit() and emitter not in effects:
            emitter.unlink()
    (nx / "GUI/frontier_gl/ignition.tex").unlink(missing_ok=True)
    (nx / "plugins").mkdir(parents=True, exist_ok=True)
    shutil.copy2(ROOT / "gunlance_extreme.nro", nx / "plugins")
    return overlay


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dat", type=Path)
    parser.add_argument("romfs", type=Path)
    arguments = parser.parse_args()
    print(package(arguments.dat, arguments.romfs))
