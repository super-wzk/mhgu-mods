"""Build the Extreme Dual Blades Forge overlay from local game data."""

import argparse
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT.parents[1] / "tools"))
from frontier_package import CONVERTER, EFFECT, MOTION, SOUND, build_forge, stage_overlay, unpack_arc


def package_peer_trails(directory):
    # Each render callback is keyed by model path. Give each peer its own
    # five strip models and redirect just those EFL entries in its PEL.
    prefix = rb"effect\\frontier_db\\"
    strips = re.compile(prefix + rb"m50([1-5])(?=\x00)")
    pel = (directory / "particles.pel").read_bytes()
    layers = [(p, p.read_bytes()) for p in directory.glob("e*.efl")]
    for slot, letter in enumerate("abcd", 1):
        output = pel
        for path, layer in layers:
            if not strips.search(layer):
                continue
            old_name = path.stem
            new_name = letter + old_name[1:]
            old = ("effect\\frontier_db\\" + old_name).encode() + b"\0"
            new = ("effect\\frontier_db\\" + new_name).encode() + b"\0"
            if old not in output:
                raise ValueError(f"Missing particle layer {old_name}")
            output = output.replace(old, new)
            renamed = strips.sub(lambda m: m[0][:-2] + str(slot).encode() + m[1], layer)
            (directory / (new_name + ".efl")).write_bytes(renamed)
        (directory / f"peer{slot}.pel").write_bytes(output)
        for channel in range(1, 6):
            for ext in ("mod", "mrl"):
                shutil.copyfile(directory / f"m50{channel}.{ext}", directory / f"m5{slot}{channel}.{ext}")


def package(dat, romfs):
    assets = ROOT / "target/assets"
    assets.mkdir(parents=True, exist_ok=True)
    subprocess.run(
        ["cargo", "build", "--release", "--manifest-path", CONVERTER / "Cargo.toml"],
        check=True,
    )
    tool = CONVERTER / "target/release" / CONVERTER.name
    motions = assets / "motions.arc"
    subprocess.run(
        [tool, "dual-blades-motions", dat, "-o", motions],
        check=True,
    )
    subprocess.run(
        [tool, "dual-blades-actions", dat, "-o", assets / "dual_blades.fdba"],
        check=True,
    )
    sound = assets / "frontier_db_sound.arc"
    subprocess.run([tool, "dual-blades-sound", dat, "-o", sound], check=True)
    effects = assets / "effects"
    subprocess.run(
        [
            tool, "dual-blades-effects", dat,
            "--gu-weapon", romfs / "nativeNX/arc/player/quest/w00.arc",
            "-o", effects,
        ],
        check=True,
    )
    for sex in "mf":
        (assets / f"{sex}.arc").unlink(missing_ok=True)
    build_forge(ROOT)

    def populate(nx):
        hud = nx / "GUI/frontier_db/gauge.tex"
        hud.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run([tool, "dual-blades-hud", "-o", hud], check=True)
        unpack_arc(motions, nx, "player/mot/frontier_db/", MOTION)
        unpack_arc(sound, nx, "sound/se/pl/frontier_db/", SOUND)
        unpack_arc(effects / "geometry.arc", nx, "effect/frontier_db/", EFFECT)
        package_peer_trails(nx / "effect/frontier_db")
        (nx / "plugins").mkdir(parents=True, exist_ok=True)
        shutil.copy2(ROOT / "dual_blades_extreme.nro", nx / "plugins/dual_blades_extreme.nro")

    return stage_overlay(ROOT / "dist/dual-blades-extreme", populate)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dat", type=Path)
    parser.add_argument("romfs", type=Path)
    arguments = parser.parse_args()
    print(package(arguments.dat, arguments.romfs))
