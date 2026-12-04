"""Shared staging, ARC unpacking, and Forge build helpers for plugin packages."""

import os
import shutil
import struct
import subprocess
import tempfile
import zlib
from pathlib import Path

REPO = Path(__file__).resolve().parents[1]
CONVERTER = REPO / "tools/mhfz2mhgu"

MOTION = {0x76820D81: "lmt"}
SOUND = {
    0x358012E8: "vib",
    0x1BCC4966: "srqr",
    0x15D782FB: "sbkr",
    0x79C47B59: "adpcm",
}
EFFECT = {
    0x5A525C16: "pel",
    0x6D5AE854: "efl",
    0x58A15856: "mod",
    0x2749C8A8: "mrl",
    0x241F5DEB: "tex",
}


def build_forge(plugin_root: Path) -> None:
    """Build a Forge plugin NRO in release mode without toolchain overrides."""
    env = os.environ.copy()
    env.pop("RUSTUP_TOOLCHAIN", None)
    subprocess.run(["cargo", "forge", "build", "--release"], cwd=plugin_root, env=env, check=True)


def unpack_arc(archive: Path, destination: Path, prefix: str, kinds: dict[int, str]) -> set[Path]:
    """Extract ARC members under `prefix` into `destination`, validating paths and sizes."""
    data = archive.read_bytes()
    magic, version, count = struct.unpack_from("<4sHH", data)
    if (magic, version) != (b"ARC\0", 17):
        raise ValueError(f"Invalid ARC {archive.name}")
    paths: set[Path] = set()
    for i in range(count):
        name, kind, packed, size, start = struct.unpack_from("<64s4I", data, 12 + 80 * i)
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


def stage_overlay(output: Path, build_fn) -> Path:
    """Populate a clean `romfs/nativeNX` staging tree and atomically replace `output`."""
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        tmp_path = Path(tmp)
        package = tmp_path / "new"
        nx = package / "romfs/nativeNX"
        nx.mkdir(parents=True, exist_ok=True)
        build_fn(nx)
        backup = tmp_path / "previous"
        if output.exists():
            output.rename(backup)
        try:
            package.rename(output)
        except OSError:
            if backup.exists():
                backup.rename(output)
            raise
    return output


def _pack_recipe(recipe):
    zenny = int(recipe.get("zenny", 0)) if recipe else 0
    materials = list(recipe.get("materials", [])) if recipe else []
    if len(materials) > 4:
        raise ValueError(f"Recipe has more than 4 materials: {materials!r}")
    out = bytearray(struct.pack("<I", zenny))
    for i in range(4):
        item, qty = materials[i] if i < len(materials) else (0, 0)
        out.extend(struct.pack("<HH", int(item), int(qty)))
    return bytes(out)


def encode_equipment_manifest(items):
    """Encode an equipment catalogue JSON list into an `MFZE` v1 binary manifest."""
    out = bytearray(struct.pack("<4sHH", b"MFZE", 1, len(items)))
    for item in items:
        name = item["name"].encode("utf-8")
        details = item["details"].encode("utf-8")
        model = item.get("model")
        model_bytes = model.encode("utf-8") if model else b""
        purchase = item.get("purchase_price")
        forge = item.get("forge_recipe")
        flags = (
            (1 if purchase is not None else 0)
            | (2 if forge is not None else 0)
            | (4 if model else 0)
        )
        elements = item.get("elements", [0, 0])
        levels = item["levels"]
        out.extend(
            struct.pack(
                "<HBB2B3HI",
                int(item["id"]),
                int(item["rarity"]),
                flags,
                int(elements[0]),
                int(elements[1]),
                int(item.get("special_skill", 0)),
                int(item.get("sound_material", 0)),
                int(item.get("sound_request", 0)),
                int(purchase or 0),
            )
        )
        out.extend(_pack_recipe(forge))
        out.extend(
            struct.pack(
                "<4H",
                len(levels),
                len(name),
                len(details),
                len(model_bytes),
            )
        )
        out.extend(name)
        out.extend(details)
        out.extend(model_bytes)
        for lvl in levels:
            upgrade = lvl.get("upgrade_recipe")
            sale = lvl.get("sale_price")
            native = lvl.get("native_row")
            elem_vals = lvl.get("element_values", [0, 0])
            nk, ns, nl = native if native is not None else (0, 0, 0)
            out.extend(
                struct.pack(
                    "<hBBBBbB2BBBI4B",
                    int(lvl["attack"]),
                    int(lvl["sharpness_type"]),
                    int(lvl["sharpness_level"]),
                    int(lvl.get("slots", 0)),
                    int(lvl.get("defense", 0)),
                    int(lvl.get("affinity", 0)),
                    1 if upgrade is not None else 0,
                    int(elem_vals[0]),
                    int(elem_vals[1]),
                    1 if sale is not None else 0,
                    1 if native is not None else 0,
                    int(sale or 0),
                    int(nk),
                    int(ns),
                    int(nl),
                    0,
                )
            )
            out.extend(_pack_recipe(upgrade))
    return bytes(out)
