"""Assemble a private Recomp profile from the Frontier and Abyssal overlays."""
import argparse
import json
import re
import shutil
import subprocess
from pathlib import Path

from package import sha256

UPSTREAM = "13f2b275217b69af12693659b4f3efc3786e2702"
NATIVE = Path("romfs/nativeNX")
FRONTIER = ("0-mhgu-sdk", "1-frontier-weapons", "2-frontier-monsters", "3-frontier-maps")


def hashes(root):
    return {
        path.relative_to(root).as_posix(): sha256(path)
        for path in sorted(root.rglob("*")) if path.is_file()
    }


def require_plugins(root, expected):
    plugins = {p.name for p in root.glob(f"*/{NATIVE}/plugins/*.nro")}
    missing = set(expected) - plugins
    if missing:
        raise ValueError(f"Missing plugins in {root}: {', '.join(sorted(missing))}")


def copy_game_data(profile, output):
    data = output / "data"
    data.mkdir()
    for name in ("exefs", "romfs"):
        source = (profile / "data" / name).resolve(strict=True)
        destination = data / name
        quote = lambda path: "'" + str(path).replace("'", "''") + "'"
        subprocess.run(
            ["powershell.exe", "-NoProfile", "-NonInteractive", "-Command",
             f"New-Item -ItemType Junction -Path {quote(destination)} "
             f"-Target {quote(source)} | Out-Null"],
            check=True,
        )


def assemble(args):
    archive = args.mainline.resolve(strict=True)
    frontier = args.extracted.resolve(strict=True)
    profile = args.runtime.resolve(strict=True)
    save = args.save.resolve(strict=True)
    output = args.output.resolve()
    if not (save / "save_0/system").is_file():
        raise ValueError("Supply a test save containing save_0/system")
    if any(p.is_junction() or p.is_symlink() for p in save.rglob("*")):
        raise ValueError("Test save contains linked paths")
    require_plugins(frontier, ("mhgu-sdk.nro", "em108_howling_zinogre.nro",
                               "em110_supremacy_doragyurosu.nro", "frontier_maps.nro"))
    mounts = [(name, frontier / name) for name in FRONTIER]
    mounts = [
        ("Forge Resources", profile / "mods/Forge Resources"),
        *mounts,
        ("4-em037-02-lucent-nargacuga", args.lucent.resolve(strict=True)),
        ("5-em019-02-shen-gaoren", args.shen.resolve(strict=True)),
        ("6-em019-03-yama-tsukami", args.yama.resolve(strict=True)),
    ]
    if args.abyssal:
        mounts.append(("7-em046-02-abyssal-lagiacrus", args.abyssal.resolve(strict=True)))
    sets = {}
    for name, mount in mounts:
        if not (mount / NATIVE).is_dir():
            raise ValueError(f"Missing RomFS in {mount}")
        for path in (mount / NATIVE).rglob("*"):
            if path.is_file():
                key = path.relative_to(mount / NATIVE).as_posix().casefold()
                if key in sets:
                    raise ValueError(f"{name} and {sets[key]} both provide {key}")
                sets[key] = name
    output.mkdir(parents=True, exist_ok=False)
    for file in profile.iterdir():
        if file.is_file() and file.suffix.lower() in {".exe", ".dll", ".otf", ".list"}:
            shutil.copy2(file, output / file.name)
    config = (profile / "mhgurecomp.ini").read_text(encoding="utf-8-sig")
    config, count = re.subn(r"(?m)^SaveLocation\s*=.*$", f"SaveLocation = {(output / 'save').as_posix()}", config)
    if count != 1:
        raise ValueError("Recomp config lacks a unique SaveLocation")
    (output / "mhgurecomp.ini").write_text(config, encoding="utf-8")
    shutil.copytree(save, output / "save")
    copy_game_data(profile, output)
    for folder in ("cache", "cheats", "engine_modules", "mods"):
        (output / folder).mkdir()
    mods = output / "mods"
    for name, mount in mounts:
        shutil.copytree(mount, mods / name)
    destination_sdk = mods / FRONTIER[0] / NATIVE / "plugins/mhgu-sdk.nro"
    shutil.copy2(args.sdk, destination_sdk)
    if len(list(mods.glob(f"*/{NATIVE}/plugins/mhgu-sdk.nro"))) != 1:
        raise ValueError("Expected one SDK plugin")

    order = [name for name, _ in mounts]
    reordered = [order[0], *order[2:], order[1]]
    (mods / "load_order.txt").write_text("\n".join(order) + "\n", encoding="utf-8")
    (output / "load_order.sdk-last.txt").write_text("\n".join(reordered) + "\n", encoding="utf-8")
    manifest = {
        "sdk_baseline": UPSTREAM,
        "frontier_archive_sha256": sha256(archive),
        "mods": order,
        "mod_files": {path: digest for path, digest in hashes(mods).items() if path != "load_order.txt"},
        "alternate_mods": reordered,
        "inputs": {name: str(mount) for name, mount in mounts},
        "save_seed_files": hashes(output / "save"),
        "nros": {path.relative_to(mods).as_posix(): sha256(path) for path in sorted(mods.glob(f"*/{NATIVE}/plugins/*.nro"))},
        "load_orders": {"sdk_first": "pending player launch", "sdk_last": "pending player launch"},
        "forge_tables": {name: {"count": None, "reason": "No runtime table dump"}
                         for name in ("target", "trampoline", "reserved_entry")},
    }
    (output / "test-manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    for launcher in ("launch.ps1", "launch.cmd"):
        shutil.copy2(Path(__file__).resolve().parent / launcher, output / launcher)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("mainline", "extracted", "runtime", "save", "lucent", "shen", "yama", "sdk", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--abyssal", type=Path)
    assemble(parser.parse_args())
