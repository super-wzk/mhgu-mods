"""Build the GU 1.4 Forge overlay for Sword & Shield Extreme Style."""

import argparse
from pathlib import Path
import shutil
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT.parents[1] / "tools"))
from frontier_package import CONVERTER, EFFECT, MOTION, SOUND, build_forge, stage_overlay, unpack_arc


def package(dat, romfs):
    assets = ROOT / "target/assets"
    subprocess.run(
        [
            "cargo", "run", "--release", "--manifest-path", CONVERTER / "Cargo.toml",
            "--", "sword-shield", dat,
            "--gu-weapon", romfs / "nativeNX/arc/player/quest/w00.arc",
            "-o", assets,
        ],
        check=True,
    )
    for sex in "mf":
        (assets / f"{sex}.arc").unlink(missing_ok=True)
    motions = assets / "motions.arc"
    build_forge(ROOT)

    def populate(nx):
        unpack_arc(motions, nx, "player/mot/frontier_sns/", MOTION)
        unpack_arc(assets / "sound.arc", nx, "sound/se/pl/frontier_sns/", SOUND)
        unpack_arc(assets / "effects/geometry.arc", nx, "effect/frontier_sns/", EFFECT)
        hit = nx / "player/hit/frontier_sns"
        hit.mkdir(parents=True, exist_ok=True)
        for selector in (6, 7, 23, 28, 29):
            shutil.copy2(assets / f"blade_{selector}.hts", hit)
        # One contact serial for the eight connected world-space ring segments.
        blade = (hit / "blade_6.hts").read_bytes()
        count, offset = struct.unpack_from("<2I", blade, 16)
        assert count == 1 and len(blade[offset:]) == 48
        (hit / "round_force.hts").write_bytes(
            blade[:16] + struct.pack("<2I", 8, 24) + blade[offset:] * 8
        )
        (nx / "plugins").mkdir(parents=True, exist_ok=True)
        shutil.copy2(ROOT / "sword_shield_extreme.nro", nx / "plugins")

    return stage_overlay(ROOT / "dist/sword-shield-extreme", populate)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dat", type=Path)
    parser.add_argument("romfs", type=Path)
    arguments = parser.parse_args()
    print(package(arguments.dat, arguments.romfs))
