"""Build an isolated profile with Forge resources, official SDK and Yama."""
import argparse
import package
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
    yama = json.loads((overlay / "assembly.json").read_text(encoding="utf8"))
    assert yama["sdk_commit"] == package.SDK
    assert (save / "save_0/system").is_file()
    assert all(not (p.is_symlink() or p.is_junction()) for p in save.rglob("*"))
    save_hashes = hashes(save)

    sdk_rel = "romfs/nativeNX/plugins/mhgu-sdk.nro"
    sdk = overlay / "sdk" / sdk_rel
    assert digest(sdk) == yama["sdk_sha256"] == digest(package.SDK_NRO)
    assert hashes(overlay / "romfs/nativeNX") == yama["files"]
    assert yama["species_files_row"][35]["sha256"] == package.TUNE_SHA256
    for name in ("exefs/main", "romfs/nativeNX/arc/enemy/em019_00.arc"):
        source = (base / "data" / name).resolve(strict=True)
        assert digest(source) == yama["sources"][str(source)], source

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
    order = ["Forge Resources", "0-mhgu-sdk", MOD]
    mods = output / "mods"
    shutil.copytree(base / "mods/Forge Resources", mods / "Forge Resources")
    runtime = mods / "0-mhgu-sdk" / sdk_rel
    runtime.parent.mkdir(parents=True)
    shutil.copy2(sdk, runtime)
    content = mods / MOD
    shutil.copytree(overlay / "romfs", content / "romfs")
    shutil.copy2(overlay / "assembly.json", content / "assembly.json")
    plugin = content / "romfs/nativeNX/plugins/em019_03_yama_tsukami.nro"
    assert set(mods.rglob("*.nro")) == {runtime, plugin}
    assert digest(runtime) == yama["sdk_sha256"]
    assert hashes(content / "romfs/nativeNX") == yama["files"]

    (output / "mods/load_order.txt").write_text("\n".join(order) + "\n", encoding="utf8")
    new_manifest = dict(
        sdk_baseline=package.SDK, sdk_sha256=digest(runtime), plugin_sha256=digest(plugin), mods=order, mod_files=hashes(output / "mods"),
        source_save=str(save), source_save_hashes=save_hashes,
        base_profile=str(base), yama={k: yama[k] for k in ("species", "map", "quest", "areas", "item_ids", "weapons", "armor_models")},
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
