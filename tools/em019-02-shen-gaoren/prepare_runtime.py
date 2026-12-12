"""Assemble the private Frontier + Lucent + Shen Recomp profile."""
import argparse
import importlib.util
import json
import re
import shutil
from pathlib import Path

SCRIPT = Path(__file__).resolve()
spec = importlib.util.spec_from_file_location("lucent_runtime", SCRIPT.parents[1] / "em037-02-lucent-nargacuga/prepare_runtime.py")
lucent = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lucent)


def prepare(args):
    assembly = json.loads((args.shen / "assembly.json").read_text(encoding="utf8"))
    args.sdk_baseline = assembly["sdk_commit"]
    args.sdk = args.shen / "sdk/romfs/nativeNX/plugins/mhgu-sdk.nro"
    assert lucent.digest(args.sdk) == assembly["sdk_sha256"], args.sdk
    args.seed = None
    moon_nro = args.lucent_nro.read_bytes()
    marker = re.search(rb"LUCENT_SRC_[0-9a-f]{16}_END", moon_nro)
    assert marker and b"mhgu::MonsterWorldAttack::Sweep" in moon_nro, args.lucent_nro
    shen_nx = args.shen / "romfs/nativeNX"
    for rel, expected in assembly["files"].items():
        assert lucent.digest(shen_nx / rel) == expected, rel
    # Compare paths before creating the profile.
    roots = [args.overlay / "romfs/nativeNX"]
    roots.extend(args.frontier / f"{mod}/romfs/nativeNX"
                 for mod in ("1-frontier-weapons", "2-frontier-monsters"))
    for root in roots:
        for rel in assembly["files"]:
            assert not (root / rel).exists(), (root, rel)

    lucent.prepare(args)
    shutil.copy2(SCRIPT.with_name("launch.cmd"), args.output / "launch.cmd")
    out = args.output.resolve()
    hp = args.runtime / "cheats/HP.txt"
    if hp.is_file():
        shutil.copy2(hp, out / "cheats/HP.txt")
    shutil.copy2(SCRIPT.with_name("README.md"), out / "README.md")
    moon = out / "mods/3-em037-02-lucent-nargacuga"
    moon_path = "plugins/em037_02_lucent_nargacuga.nro"
    installed_moon = moon / "romfs/nativeNX" / moon_path
    moon_manifest = moon / "assembly.json"
    moon_data = json.loads(moon_manifest.read_text(encoding="utf8"))
    old_path = "plugins/lucent_nargacuga.nro"
    if old_path in moon_data["files"]:
        assert moon_path not in moon_data["files"]
        (moon / "romfs/nativeNX" / old_path).rename(installed_moon)
        del moon_data["files"][old_path]
    installed_moon.write_bytes(moon_nro)
    moon_data["files"][moon_path] = {
        "bytes": len(moon_nro), "sha256": lucent.digest(installed_moon),
        "source": str(args.lucent_nro.resolve()),
    }
    moon_data["sdk_baseline"] = args.sdk_baseline
    moon_data["content_commit"] = args.lucent_commit
    moon_manifest.write_text(json.dumps(moon_data, ensure_ascii=False, indent=2) + "\n", encoding="utf8")
    mod = "4-em019-02-shen-gaoren"
    target = out / "mods" / mod
    shutil.copytree(args.shen / "romfs", target / "romfs")
    shutil.copy2(args.shen / "assembly.json", target / "assembly.json")
    manifest_path = out / "test-manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf8"))
    manifest["mods"].append(mod)
    manifest["lucent_commit"] = args.lucent_commit
    manifest["lucent_fingerprint"] = marker[0].decode("ascii")
    manifest["mod_files"] = lucent.hashes(out / "mods")
    manifest["shen"] = {key: assembly[key] for key in ("species", "host", "map", "quest", "areas", "icon", "item_ids")}
    (out / "mods/load_order.txt").write_text("\n".join(manifest["mods"]) + "\n", encoding="utf8")
    manifest["mod_files"]["load_order.txt"] = lucent.digest(out / "mods/load_order.txt")
    manifest_path.write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf8")
    nros = list((out / "mods").rglob("*.nro"))
    assert len(nros) == 12 and sum(p.name == "mhgu-sdk.nro" for p in nros) == 1
    print(f"Prepared {out} with {len(nros)} NROs and a private save")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("runtime", "save", "frontier", "overlay", "lucent_nro", "shen", "output"):
        parser.add_argument("--" + key.replace("_", "-"), type=Path, required=True)
    parser.add_argument("--lucent-commit", required=True)
    parser.add_argument("--frontier-label", required=True)
    prepare(parser.parse_args())
