"""Assemble the private Frontier + Lucent + Shen Recomp profile."""
import argparse
import importlib.util
import json
import shutil
from pathlib import Path

SCRIPT = Path(__file__).resolve()
spec = importlib.util.spec_from_file_location("lucent_runtime", SCRIPT.parents[1] / "lucent/prepare_runtime.py")
lucent = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lucent)


def prepare(args):
    assembly = json.loads((args.shen / "assembly.json").read_text(encoding="utf8"))
    args.sdk_baseline = assembly["sdk_commit"]
    args.sdk = args.shen / "sdk/romfs/nativeNX/plugins/mhgu-sdk.nro"
    assert lucent.digest(args.sdk) == assembly["sdk_sha256"], args.sdk
    args.seed = None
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
    mod = "4-shen-gaoren"
    target = out / "mods" / mod
    shutil.copytree(args.shen / "romfs", target / "romfs")
    shutil.copy2(args.shen / "assembly.json", target / "assembly.json")
    manifest_path = out / "test-manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf8"))
    manifest["mods"].append(mod)
    manifest["mod_files"] = lucent.hashes(out / "mods")
    manifest["shen"] = {key: assembly[key] for key in ("species", "host", "map", "quest", "areas", "item_ids")}
    (out / "mods/load_order.txt").write_text("\n".join(manifest["mods"]) + "\n", encoding="utf8")
    manifest["mod_files"]["load_order.txt"] = lucent.digest(out / "mods/load_order.txt")
    manifest_path.write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf8")
    nros = list((out / "mods").rglob("*.nro"))
    assert len(nros) == 12 and sum(p.name == "mhgu-sdk.nro" for p in nros) == 1
    print(f"Prepared {out} with {len(nros)} NROs and a private save")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("runtime", "save", "frontier", "overlay", "shen", "output"):
        parser.add_argument("--" + key, type=Path, required=True)
    parser.add_argument("--frontier-label", required=True)
    prepare(parser.parse_args())
