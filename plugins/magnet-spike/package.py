"""Build the Magnet Spike standalone weapon plugin and asset package."""

import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT.parents[1] / "tools"))
from frontier_package import CONVERTER, build_forge, encode_equipment_manifest, stage_overlay


def package(dat, romfs):
    assets = ROOT / "target/assets"
    assets.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as staging:
        stage = Path(staging)
        arc = stage / "magnet_spike.arc"
        icon = stage / "icon.tex"
        subprocess.run([
            "cargo", "run", "--release", "--manifest-path", CONVERTER / "Cargo.toml", "--",
            "magnet-spike-battle", dat,
            "--material-template", romfs / "nativeNX/arc/enemy/em030_00.arc",
            "--gu-weapon", romfs / "nativeNX/arc/player/quest/w00.arc",
            "-o", stage,
        ], check=True)
        subprocess.run([
            "cargo", "run", "--release", "--manifest-path", CONVERTER / "Cargo.toml", "--",
            "magnet-spike-icon", dat, "-o", icon,
        ], check=True)
        shutil.copy2(stage / "magnet_spike.fmsa", assets)
        shutil.copy2(stage / "frontier_ms_sound.flse", assets)
        shutil.copy2(stage / "effects/routes.bin", assets / "frontier_ms_routes.bin")
        shutil.copy2(stage / "effects/motion_fx.bin", assets / "frontier_ms_motion_fx.bin")
        shutil.copy2(stage / "effects/selectors.bin", assets / "frontier_ms_selectors.bin")
        build_forge(ROOT)

        def populate(nx):
            for src, dest in (
                (arc, nx / "arc/frontier"),
                (icon, nx / "GUI/frontier_magnet_spike"),
                (ROOT / "magnet_spike.nro", nx / "plugins"),
            ):
                dest.mkdir(parents=True, exist_ok=True)
                shutil.copy2(src, dest)
            loc = nx / "loc/frontier"
            loc.mkdir(parents=True, exist_ok=True)
            manifest = json.loads((ROOT / "equipment.json").read_text())
            (loc / "magnet_spike_equipment.bin").write_bytes(encode_equipment_manifest(manifest))

        return stage_overlay(ROOT / "dist/magnet-spike", populate) / "romfs/nativeNX"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dat", type=Path)
    parser.add_argument("romfs", type=Path)
    args = parser.parse_args()
    print(package(args.dat.resolve(), args.romfs.resolve()))
