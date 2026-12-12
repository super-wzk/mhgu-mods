"""Copy the verified Frontier/Lucent/Shen profile and add the Yama overlay."""
import argparse
import hashlib
import json
import re
import shutil
import subprocess
from pathlib import Path


MOD = "5-em019-03-yama-tsukami"


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def hashes(root):
    return {p.relative_to(root).as_posix(): digest(p) for p in root.rglob("*") if p.is_file()}


def prepare(base, save, overlay, output):
    base, save, overlay, output = (p.resolve() for p in (base, save, overlay, output))
    manifest = json.loads((base / "test-manifest.json").read_text(encoding="utf8"))
    yama = json.loads((overlay / "assembly.json").read_text(encoding="utf8"))
    assert manifest["sdk_baseline"] == yama["sdk_commit"]
    assert (save / "save_0/system").is_file()
    assert all(not (p.is_symlink() or p.is_junction()) for p in save.rglob("*"))
    save_hashes = hashes(save)

    sdk = list((base / "mods").glob("*/romfs/nativeNX/plugins/mhgu-sdk.nro"))
    assert len(sdk) == 1 and digest(sdk[0]) == yama["sdk_sha256"]
    assert hashes(overlay / "romfs/nativeNX") == yama["files"]
    previous = [mod for mod in manifest["mods"] if mod.endswith("-yama-tsukami")]
    assert len(previous) <= 1, previous
    mod_name = previous[0].split("-", 1)[0] + "-em019-03-yama-tsukami" if previous else MOD
    base_mods = [mod for mod in manifest["mods"] if mod not in previous]
    for mod in base_mods:
        nx = base / "mods" / mod / "romfs/nativeNX"
        collisions = [rel for rel in yama["files"] if (nx / rel).exists()]
        assert not collisions, (mod, collisions[:5])
        for path in nx.glob("table/quest/**/*.json"):
            entries = json.loads(path.read_text(encoding="utf-8-sig"))
            if isinstance(entries, dict):
                entries = entries.get("quests", [])
            assert all(entry["quest_id"] != yama["quest"] for entry in entries), path
        for path in nx.glob("table/item/**/*.json"):
            entries = json.loads(path.read_text(encoding="utf-8-sig"))
            if isinstance(entries, dict):
                entries = entries.get("items", [])
            assert set(map(int, yama["item_ids"].values())).isdisjoint(
                entry["id"] for entry in entries), path
        for path in nx.glob("table/equipment/**/*.json"):
            candidate = json.loads(path.read_text(encoding="utf-8-sig"))
            if not isinstance(candidate, dict) or not isinstance(candidate.get("weapon"), int):
                continue
            spec = yama["weapons"].get(f'{candidate["weapon"]:02}')
            if spec:
                assert set(spec["ids"]).isdisjoint(row["id"] for row in candidate.get("equipments", [])), path
                assert all(row.get("model_id") != spec["model"] for row in candidate.get("equipments", [])), path

    output.mkdir(parents=True, exist_ok=False)
    for path in base.iterdir():
        if path.is_file() and path.suffix in (".exe", ".dll", ".otf", ".list") and "updater" not in path.name:
            shutil.copy2(path, output / path.name)
    config = (base / "mhgurecomp.ini").read_text(encoding="utf-8-sig")
    config, changes = re.subn(r"(?m)^SaveLocation\s*=.*$", lambda _: f"SaveLocation = {output.joinpath('save').as_posix()}", config)
    assert changes == 1
    (output / "mhgurecomp.ini").write_text(config, encoding="utf8")
    shutil.copytree(save, output / "save")
    assert hashes(output / "save") == save_hashes

    for folder in ("data", "cache", "cheats", "engine_modules", "mods"):
        (output / folder).mkdir()
    for name in ("exefs", "romfs"):
        source = (base / "data" / name).resolve(strict=True)
        target = output / "data" / name
        quote = lambda p: "'" + str(p).replace("'", "''") + "'"
        subprocess.run(["powershell.exe", "-NoProfile", "-NonInteractive", "-Command",
                        f"New-Item -ItemType Junction -Path {quote(target)} -Target {quote(source)} | Out-Null"], check=True)
    for mod in base_mods:
        shutil.copytree(base / "mods" / mod, output / "mods" / mod)
    content = output / "mods" / mod_name
    shutil.copytree(overlay / "romfs", content / "romfs")
    shutil.copy2(overlay / "assembly.json", content / "assembly.json")

    order = [mod_name if m in previous else m for m in manifest["mods"]] if previous else [*base_mods, mod_name]
    (output / "mods/load_order.txt").write_text("\n".join(order) + "\n", encoding="utf8")
    new_manifest = dict(
        sdk_baseline=manifest["sdk_baseline"], mods=order, mod_files=hashes(output / "mods"),
        source_save=str(save), source_save_hashes=save_hashes,
        base_profile=str(base), yama={k: yama[k] for k in ("species", "map", "quest", "areas", "item_ids", "weapons")},
    )
    (output / "test-manifest.json").write_text(json.dumps(new_manifest, indent=2) + "\n", encoding="utf8")
    for name in ("launch.ps1", "launch.cmd"):
        shutil.copy2(Path(__file__).with_name(name), output / name)
    assert hashes(save) == save_hashes
    print(f"Prepared {output} with {len(order)} mods and a private save")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("base", "save", "overlay", "output"):
        parser.add_argument("--" + arg, type=Path, required=True)
    prepare(**vars(parser.parse_args()))
