"""Create a private Recomp profile with the official SDK and the numbered Shen plugin."""
import argparse
import hashlib
import json
import re
import shutil
import subprocess
from pathlib import Path

from package import SDK, SDK_SHA256

SCRIPT = Path(__file__).resolve()
MOD = "4-em019-02-shen-gaoren"
SDK_MOD = "0-mhgu-sdk"
SDK_PATH = "romfs/nativeNX/plugins/mhgu-sdk.nro"
SHEN_PATH = "plugins/em019_02_shen_gaoren.nro"
LOAD_ORDER = ["Forge Resources", SDK_MOD, MOD]


def digest(path):
    with path.open("rb") as file:
        return hashlib.file_digest(file, "sha256").hexdigest()


def hashes(root):
    return {p.relative_to(root).as_posix(): digest(p) for p in root.rglob("*") if p.is_file()}


def prepare(args):
    out = args.output.resolve()
    base = args.runtime.resolve()
    save = args.save.resolve()
    assert not out.exists(), "Use a fresh profile directory"
    assert all(not p.is_symlink() and not p.is_junction() for p in [save, *save.rglob("*")]), save
    original = hashes(save)
    assert "save_0/system" in original, save
    assembly = json.loads((args.shen / "assembly.json").read_text(encoding="utf8"))
    sdk = args.shen / "sdk" / SDK_PATH
    assert assembly["sdk_commit"] == SDK and assembly["sdk_sha256"] == SDK_SHA256 == digest(sdk)
    shen = args.shen / "romfs/nativeNX"
    assert hashes(shen) == assembly["files"], shen
    assert {rel for rel in assembly["files"] if rel.lower().endswith(".nro")} == {SHEN_PATH}
    forge = base / "mods/Forge Resources"
    assert forge.is_dir() and not any(forge.rglob("*.nro")), forge
    assert not any((base / "data/romfs/nativeNX/plugins").rglob("*.nro"))
    game_main = next(value for path, value in assembly["sources"].items()
                     if Path(path).name == "main")
    assert digest(base / "data/exefs/main") == game_main, "Recomp main differs from the audited GU FILES source"

    config = (base / "mhgurecomp.ini").read_text(encoding="utf-8-sig")
    config, count = re.subn(r"(?m)^SaveLocation\s*=.*$", lambda _: "SaveLocation = " + (out / "save").as_posix(), config)
    assert count == 1
    config = re.sub(r"(?m)^BackgroundInput\s*=.*$", "BackgroundInput = Off", config)
    out.mkdir(parents=True)
    for file in base.iterdir():
        if file.is_file() and file.suffix in (".exe", ".dll", ".otf", ".list") and "updater" not in file.name:
            shutil.copy2(file, out / file.name)
    (out / "mhgurecomp.ini").write_text(config, encoding="utf8")
    shutil.copytree(save, out / "save")
    assert hashes(save) == original == hashes(out / "save")
    for name in ("data", "cache", "cheats", "engine_modules", "mods"):
        (out / name).mkdir()
    for name in ("exefs", "romfs"):
        source = (base / "data" / name).resolve(strict=True)
        target = out / "data" / name
        # The read-only game data use junctions. Mods and saves are private copies.
        def quote(path):
            return "'" + str(path).replace("'", "''") + "'"

        subprocess.run(["powershell.exe", "-NoProfile", "-NonInteractive", "-Command",
                        f"New-Item -ItemType Junction -Path {quote(target)} -Target {quote(source)} | Out-Null"],
                       check=True)
    mods = out / "mods"
    shutil.copytree(forge, mods / forge.name)
    target = mods / MOD
    shutil.copytree(args.shen / "romfs", target / "romfs")
    shutil.copy2(args.shen / "assembly.json", target / "assembly.json")
    sdk_out = mods / SDK_MOD / SDK_PATH
    sdk_out.parent.mkdir(parents=True)
    shutil.copy2(sdk, sdk_out)
    (mods / "load_order.txt").write_text("\n".join(LOAD_ORDER) + "\n", encoding="utf8")
    for name in ("launch.cmd", "launch.ps1", "README.md"):
        shutil.copy2(SCRIPT.with_name(name), out / name)
    manifest = dict(sdk_commit=SDK, sdk_sha256=SDK_SHA256, plugin_sha256=assembly["files"][SHEN_PATH],
                    mods=LOAD_ORDER, mod_files=hashes(mods), game_main_sha256=game_main,
                    source_save=str(save), source_save_hashes=original, private_save=True,
                    species=assembly["species"], map=assembly["map"], quest=assembly["quest"],
                    game_started=False)
    nros = {rel for rel in manifest["mod_files"] if rel.lower().endswith(".nro")}
    assert nros == {f"{SDK_MOD}/{SDK_PATH}", f"{MOD}/romfs/nativeNX/{SHEN_PATH}"}
    (out / "test-manifest.json").write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf8")
    print(f"Prepared {out} with {len(nros)} NROs and a private save")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("runtime", "save", "shen", "output"):
        parser.add_argument(f"--{name}", type=Path, required=True)
    prepare(parser.parse_args())
