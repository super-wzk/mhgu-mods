"""Build the GU 1.4 Forge overlay from the user's Frontier data."""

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
    assets.mkdir(parents=True, exist_ok=True)
    subprocess.run(
        ["cargo", "build", "--release", "--manifest-path", CONVERTER / "Cargo.toml"],
        check=True,
    )
    tool = CONVERTER / "target/release" / CONVERTER.name
    motions = assets / "motions.arc"
    subprocess.run([tool, "great-sword-motions", dat, "-o", motions], check=True)
    subprocess.run(
        [tool, "great-sword-actions", dat, "-o", assets / "great_sword.fgsa"],
        check=True,
    )
    sound = assets / "frontier_gs_sound.arc"
    subprocess.run([tool, "great-sword-sound", dat, "-o", sound], check=True)
    effects = assets / "effects"
    subprocess.run(
        [
            tool, "great-sword-effects", dat,
            "--gu-weapon", romfs / "nativeNX/arc/player/quest/w00.arc",
            "-o", effects,
        ],
        check=True,
    )
    for sex in "mf":
        (assets / f"frontier_gs_{sex}.arc").unlink(missing_ok=True)
    build_forge(ROOT)

    # Install private LMTs as loose resources: the game loads them by resource
    # class and path. No overlay of player/quest/w00.arc is necessary.
    def populate(nx):
        unpack_arc(motions, nx, "player/mot/frontier_gs/", MOTION)
        unpack_arc(sound, nx, "sound/se/pl/frontier_gs/", SOUND)
        unpack_arc(effects / "geometry.arc", nx, "effect/frontier_gs/", EFFECT)
        footer = (assets / "great_sword.fgsa").read_bytes()[-128:]
        assert footer[:4] == b"CTR0" and footer[44:48] == b"FX08"
        hit = nx / "player/hit/frontier_gs"
        hit.mkdir(parents=True, exist_ok=True)
        for name, offset in (("guard_counter", 4), ("radiance", 88)):
            radius, *ends = struct.unpack_from("<7f", footer, offset + 12)
            assert radius > 0
            (hit / f"{name}.hts").write_bytes(
                struct.pack(
                    "<4s5I4H10f", b"HTS\0", 0x20131015, 1, 0, 1, 24,
                    255, 0, 1, 0, 0.0, radius, *ends[:3], 0.0, *ends[3:], 0.0,
                )
            )
        (nx / "plugins").mkdir(parents=True, exist_ok=True)
        shutil.copy2(ROOT / "great_sword_extreme.nro", nx / "plugins/great_sword_extreme.nro")

    return stage_overlay(ROOT / "dist/great-sword-extreme", populate)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dat", type=Path)
    parser.add_argument("romfs", type=Path)
    arguments = parser.parse_args()
    print(package(arguments.dat, arguments.romfs))
