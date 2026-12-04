"""Build the mhfz-quest plugin NRO and pack MFZQ quest manifests."""

from pathlib import Path
import shutil
import struct
import sys

ROOT = Path(__file__).resolve().parent
REPO = ROOT.parents[1]
sys.path.insert(0, str(REPO / "tools"))
from frontier_package import build_forge, stage_overlay

MANIFEST_RELATIVE = Path("loc/frontier/quests.bin")
MAGIC = b"MFZQ"
VERSION = 1


def encode_manifest(entries):
    out = bytearray(struct.pack("<4sHH", MAGIC, VERSION, len(entries)))
    for entry in entries:
        group = entry["group"]
        if len(group) != 3:
            raise ValueError(f"Invalid quest group bytes: {group!r}")
        unlock = entry.get("unlock", {"kind": "unlocked"})
        kind = unlock["kind"]
        if kind == "unlocked":
            unlock_kind, unlock_arg = 0, 0
        elif kind == "mirror":
            unlock_kind, unlock_arg = 1, int(unlock["quest_id"])
        elif kind == "locked":
            unlock_kind, unlock_arg = 2, 0
        else:
            raise ValueError(f"Unknown unlock kind: {kind!r}")
        out.extend(
            struct.pack(
                "<I3sBIHH",
                int(entry["quest_id"]),
                bytes(group),
                unlock_kind,
                unlock_arg,
                int(entry.get("required_species", 0)),
                0,
            )
        )
    return bytes(out)


def main():
    build_forge(ROOT)
    overlay = ROOT / "dist/mhfz-quest"

    def populate(nx):
        plugins = nx / "plugins"
        plugins.mkdir(parents=True, exist_ok=True)
        shutil.copy2(ROOT / "mhfz_quest.nro", plugins / "mhfz_quest.nro")

    print(stage_overlay(overlay, populate) / "romfs/nativeNX/plugins/mhfz_quest.nro")


if __name__ == "__main__":
    main()
