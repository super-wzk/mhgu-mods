"""Build the Extreme Switch Axe F Forge overlay from local game data."""

import argparse
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT.parents[1] / "tools"))
from frontier_package import CONVERTER, EFFECT, MOTION, SOUND, build_forge, stage_overlay, unpack_arc


def package(dat, romfs):
    assets = ROOT / "target/assets"
    subprocess.run([
        "cargo", "run", "--release", "--manifest-path", CONVERTER / "Cargo.toml",
        "--", "switch-axe", dat, "--gu-weapon", romfs / "nativeNX/arc/player/quest/w00.arc",
        "-o", assets,
    ], check=True)
    for sex in "mf":
        (assets / f"{sex}.arc").unlink(missing_ok=True)
    build_forge(ROOT)

    def populate(nx):
        unpack_arc(assets / "motions.arc", nx, "player/mot/frontier_sa/", MOTION)
        unpack_arc(assets / "sound.arc", nx, "sound/se/pl/frontier_sa/", SOUND)
        unpack_arc(assets / "effects/geometry.arc", nx, "effect/frontier_sa/", EFFECT)
        hud = nx / "GUI/frontier_sa"
        hud.mkdir(parents=True, exist_ok=True)
        shutil.copy2(assets / "gauge.tex", hud)
        hit = nx / "player/hit/frontier_sa"
        hit.mkdir(parents=True, exist_ok=True)
        for family, count in [(106, 7), (107, 4)]:
            for selector in range(count):
                shutil.copy2(assets / f"hit_{family}_{selector}.hts", hit)
        (nx / "plugins").mkdir(parents=True, exist_ok=True)
        shutil.copy2(ROOT / "switch_axe_extreme.nro", nx / "plugins")

    return stage_overlay(ROOT / "dist/switch-axe-extreme", populate)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dat", type=Path)
    parser.add_argument("romfs", type=Path)
    arguments = parser.parse_args()
    print(package(arguments.dat, arguments.romfs))
