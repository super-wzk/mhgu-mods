"""Build the Supremacy Doragyurosu overlay from local Vita and GU data."""

import argparse
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
REPO = ROOT.parents[1]
sys.path.insert(0, str(REPO / "tools"))

from frontier_package import build_forge, stage_overlay
from frontier_quest import build_slay_quests, emit, members

TAG = "em110_09"
SPECIES = (9 << 8) | 110
# Sanctuary templates use the same per-tier difficulty indices as Howling Zinogre.
DIFFICULTY = {10334: (4, 24), 10701: (5, 47), 11408: (None, 80)}
ICON = 10095
# Original 21985d0 reward group 0x8001. The first field is the GU ID
# (20000 + the original Frontier item ID).
MAIN_REWARDS = [
    (26114, 1, 22), (25423, 1, 20), (21338, 1, 18),
    (21339, 1, 11), (21314, 1, 18), (21315, 1, 11),
]
TITLES = {
    "chS": ("霸种冥雷龙", "讨伐一头霸种冥雷龙"),
    "chT": ("霸種冥雷龍", "討伐一頭霸種冥雷龍"),
    "eng": ("Supremacy Doragyurosu", "Slay a Supremacy Doragyurosu"),
    "fre": ("Doragyurosu suprême", "Terrasser un Doragyurosu suprême"),
    "ger": ("Suprematie-Doragyurosu", "Erlege einen Suprematie-Doragyurosu"),
    "ita": ("Doragyurosu supremo", "Uccidi un Doragyurosu supremo"),
    "spa": ("Doragyurosu supremo", "Abate a un Doragyurosu supremo"),
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("romfs", type=Path)
    parser.add_argument("--dat", type=Path, default=os.environ.get("MHFZ_DAT"))
    parser.add_argument("--vita", type=Path, default=REPO / "mhfz/eboot.bin.elf")
    parser.add_argument("--output", type=Path, default=ROOT / "dist" / ROOT.name)
    args = parser.parse_args()
    if not args.dat:
        parser.error("supply --dat or MHFZ_DAT")

    cargo = [
        "cargo", "run", "--quiet", "--release", "--manifest-path",
        str(REPO / "tools/mhfz-monster-port/Cargo.toml"),
    ]
    romfs, dat, vita = (path.resolve() for path in (args.romfs, args.dat, args.vita))

    def build(native):
        manifest = (ROOT / "quest.json").read_bytes()
        quests = []
        for entry in json.loads(manifest):
            if (entry["unlock"]["kind"], entry["required_species"], entry["icons"]) != ("mirror", SPECIES, [ICON]):
                raise ValueError("quest manifest does not match the packaged encounter")
            source = entry["unlock"]["quest_id"]
            quests.append((source, entry["quest_id"], *DIFFICULTY[source]))
        build_slay_quests(
            romfs / "nativeNX", native, quests,
            SPECIES, TAG, 16, None, TITLES, main_rewards=MAIN_REWARDS,
        )
        materials = json.loads((ROOT / "materials.json").read_bytes())
        item_ids = [item["id"] for item in materials["items"]]
        source_ids = [str(item - 20000) for item in item_ids]
        if not set(item_ids).issuperset(item for item, _, _ in MAIN_REWARDS):
            raise ValueError("quest rewards require registered material IDs")
        raw_descriptions = subprocess.check_output(
            [*cargo, "--bin", "item-descriptions", "--", "--dat", str(dat), *source_ids],
            cwd=REPO,
        ).removesuffix(b"\0").split(b"\0")
        for item, raw in zip(materials["items"], raw_descriptions, strict=True):
            description = raw.decode("cp932").replace("~C05", "")
            if not description:
                raise ValueError(f"empty source description for material {item['id']}")
            item["description"] = {"jpn": description, **item["description"]}
        emit(native, "table/item/supremacy_doragyurosu.json",
             (json.dumps(materials, ensure_ascii=False, indent=2) + "\n").encode())

        icon = native / f"GUI/frontier/species/{TAG}.tex"
        icon.parent.mkdir(parents=True)
        subprocess.run(
            [*cargo, "--bin", "quest-icon", "--", "--dat", str(dat), "--species", "95",
             "--output", str(icon)], cwd=REPO, check=True,
        )
        enemy = native / f"arc/enemy/{TAG}.arc"
        enemy.parent.mkdir(parents=True)
        subprocess.run(
            [*cargo, "--bin", "mhfz-monster-port", "--", "--profile", str(ROOT / "port.toml"),
             "--dat", str(dat), "--romfs", str(romfs), "--vita", str(vita),
             "--output", str(enemy)], cwd=REPO, check=True,
        )
        [commands] = [
            unpack() for name, kind, _, _, unpack in members(enemy.read_bytes())
            if name == rf"enemy\cmd_tbl\{TAG}_cmdtbl" and kind == 0x3AABBA02
        ]
        emit(native, f"enemy/{TAG}/main.emc", commands)
        bindings = ROOT / "target/assets/bindings.rs"
        bindings.parent.mkdir(parents=True, exist_ok=True)
        shutil.move(enemy.with_suffix(".bindings.rs"), bindings)
        build_forge(ROOT)
        emit(native, "plugins/em110_supremacy_doragyurosu.nro",
             (ROOT / "em110_supremacy_doragyurosu.nro").read_bytes())
        emit(native, "table/quest/supremacy_doragyurosu.json", manifest)

    print(stage_overlay(args.output.resolve(), build))


if __name__ == "__main__":
    main()
