"""Prepare or build a Fix53 plugin from source and local conversion inputs."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
MANIFEST = json.loads((HERE / "inputs.json").read_text(encoding="utf8"))


def copy_tree(src, dst):
    shutil.copytree(src, dst, dirs_exist_ok=True,
                    ignore=shutil.ignore_patterns("target", "local-mhfz-sdk", "dist",
                                                  "__pycache__", "*.nro", "*.bin", "*.log"))


def patch(destination, name):
    path = HERE / name
    for line in path.read_text(encoding="utf8").splitlines():
        if line.startswith("--- a/"):
            src = destination / line[6:]
            src.write_bytes((src.read_text(encoding="utf-8-sig").rstrip("\n") + "\n").encode())
    subprocess.run(["git", "apply", "--no-index", "--whitespace=nowarn",
                    "--directory=" + destination.relative_to(ROOT).as_posix(), str(path)],
                   cwd=ROOT, check=True)


def prepare(species, inputs):
    info = MANIFEST["monsters"][species]
    sub = "plugins/em" + species
    stage = ROOT / "target" / "frontier-trio" / species
    plugin = stage / sub
    deps = stage / "crates/mhgu-sdk"
    local = plugin / "local-mhfz-sdk"
    required = {k: v for k, v in MANIFEST["inputs"].items()
                if k.startswith(sub + "/") or (species == "242" and k.startswith("plugins/field/"))}
    for key, digest in required.items():
        if hashlib.sha256((inputs / key).read_bytes()).hexdigest() != digest:
            raise ValueError("Wrong conversion input " + key)
    copy_tree(ROOT / "plugins" / info["crate"], plugin)
    copy_tree(ROOT / "crates/mhgu-sdk", deps)
    copy_tree(ROOT / "crates/mhfz-sdk", local)
    patch(deps, "gu.patch")
    if species == "240":
        patch(deps, "release.patch")
    patch(local, "fz.patch")
    for key in required:
        dst = stage / key
        dst.parent.mkdir(exist_ok=True, parents=True)
        shutil.copyfile(inputs / key, dst)
    return plugin


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("species", choices=MANIFEST["monsters"])
    parser.add_argument("inputs", type=Path)
    parser.add_argument("--prepare-only", action="store_true")
    args = parser.parse_args()
    path = prepare(args.species, args.inputs)
    if not args.prepare_only:
        subprocess.run(["cargo", "forge", "build", "--release"], cwd=path,
                       env=dict(os.environ, CARGO_TARGET_DIR=str(path / "target")), check=True)
    print(path)
