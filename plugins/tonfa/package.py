"""Build the Extreme Tonfa equipment, motions, collision tables and plugin."""

import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parent
CONVERTER = ROOT.parents[1] / "tools/mhfz2mhgu"


def package(dat, romfs):
    nx = ROOT / "dist/tonfa/romfs/nativeNX"
    with tempfile.TemporaryDirectory() as temp:
        stage = Path(temp)
        subprocess.run(
            [
                "cargo",
                "run",
                "--locked",
                "--release",
                "--",
                "tonfa",
                dat,
                "--material-template",
                romfs / "nativeNX/arc/enemy/em030_00.arc",
                "--gu-weapon",
                romfs / "nativeNX/arc/player/quest/w00.arc",
                "-o",
                stage,
            ],
            cwd=CONVERTER,
            check=True,
        )
        assets = ROOT / "target/assets"
        assets.mkdir(parents=True, exist_ok=True)
        for table in ("tonfa.ftfa", "frontier_tf_sound.flse", "dragon.bin"):
            shutil.copy2(stage / table, assets)
        for table in ("routes.bin", "motion_fx.bin", "trail_spans.bin", "pierce_offsets.bin"):
            shutil.copy2(stage / "effects" / table, assets)
        subprocess.run(["cargo", "forge", "build", "--release"], cwd=ROOT, check=True)
        for source, dest in [
            (stage / "tonfa.arc", "arc/frontier"),
            (stage / "icon.tex", "GUI/frontier_tonfa"),
            (ROOT / "tonfa.nro", "plugins"),
        ]:
            (nx / dest).mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, nx / dest)
    return nx


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dat", type=Path)
    parser.add_argument("romfs", type=Path)
    args = parser.parse_args()
    print(package(args.dat.resolve(), args.romfs.resolve()))
