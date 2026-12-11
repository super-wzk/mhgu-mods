"""Convert Howling Zinogre, build its species plugin, and package the Hub encounter."""

import argparse
import json
import os
import shutil
import sys
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT.parents[1] / "tools"))
from frontier_quest import archive, build_slay_quests, emit

# Hub Shagaru quests in the Sanctuary. Each row keeps its tier and access conditions.
# Frontier quests use 11xxxxxx IDs declared in quest.json (copied to table/quest/howling_zinogre.json).
QUESTS = (
    (10334, 11000001, 4, 24),
    (10701, 11000002, 5, 47),
    (11408, 11000003, None, 80),
)
QUEST_MANIFEST_SRC = ROOT / "quest.json"
HOWLING = (11 << 8) | 57  # em057_11 (0x0B39), matching MHF-Z species 146 variant 11
HOWLING_TAG = "em057_11"
ANCIENT_RUINS_MAP = 70
ANCIENT_RUINS_SPAWN = (0.0, 0.0, -800.0)
TITLES = {
    "chS": ("极吼雷狼龙", "讨伐一头极吼雷狼龙"),
    "chT": ("極吼雷狼龍", "討伐一頭極吼雷狼龍"),
    "eng": ("Howling Zinogre", "Slay a Howling Zinogre"),
    "fre": ("Zinogre hurlant", "Terrasser un Zinogre hurlant"),
    "ger": ("Heulender Zinogre", "Erlege einen Heulenden Zinogre"),
    "ita": ("Zinogre ululante", "Uccidi uno Zinogre ululante"),
    "spa": ("Zinogre aullador", "Abate a un Zinogre aullador"),
}


def build_data(native, dest):
    build_slay_quests(
        native, dest, QUESTS, HOWLING, HOWLING_TAG, ANCIENT_RUINS_MAP, ANCIENT_RUINS_SPAWN, TITLES
    )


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
        if any(entry.get("required_map") != ANCIENT_RUINS_MAP for entry in manifest):
            raise ValueError(f"quest.json required_map must match map {ANCIENT_RUINS_MAP}")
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
