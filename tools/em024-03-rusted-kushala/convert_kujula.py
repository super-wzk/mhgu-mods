"""Convert the 20 hunter armor ARCs from the local MH4U export using armor4u2gu."""
import argparse
import contextlib
import csv
import hashlib
import os
import pickle
import sys
from pathlib import Path


class MaterialIndex(pickle.Unpickler):
    def find_class(self, module, name):
        if (module, name) in {('numpy._core.multiarray', '_reconstruct'),
                               ('numpy', 'ndarray'), ('numpy', 'dtype')}:
            return super().find_class(module, name)
        raise ValueError((module, name))


def main():
    ap = argparse.ArgumentParser()
    for arg in ('converter_tools', 'romfs', 'mh4u', 'export', 'stage'):
        ap.add_argument(arg, type=Path)
    args = ap.parse_args()
    os.environ['GU_ROMFS'] = str(args.romfs.resolve())
    sys.path.insert(0, str(args.converter_tools.resolve()))
    import armor4u2gu as conv
    conv.mrl.PKG[0x20] = (args.mh4u/'romfs/system/ltshader/LtShaderPackage.lfx', 0x20, 0x2c)
    conv.mrl.PKG[0x22] = (args.romfs/'nativeNX/system/app_shader/AppShaderPackage.mfx', 0x10, 0x18)
    with (args.mh4u/'gear_src/armor/out/mrl_index.pkl').open('rb') as fp:
        index = MaterialIndex(fp).load()
    with (args.export/'档案.csv').open(encoding='utf-8-sig') as fp:
        hashes = {r['RAR内路径']: r['SHA256'] for r in csv.DictReader(fp)}
    batch = []
    common = set()
    for model in (448, 449):
        for sex in 'mf':
            for part in ('helm', 'body', 'arm', 'wst', 'leg'):
                rel = f'romfs/data/pl_{sex}_{part}{model}.arc'
                src = args.export/rel
                raw = src.read_bytes()
                if hashlib.sha256(raw).hexdigest() != hashes[rel]:
                    raise ValueError(rel)
                batch.append((model, sex, part, src))
                for _, typ, data in conv.entries(raw):
                    if typ == conv.T_MRL:
                        common.update(name for t, name in conv.mrl.read(data)['textures']
                                      if t and '\\common\\' in name)
    # Scan shared textures once. The converter falls back to the 4U copy when absent in GU.
    pool = conv.gu_common(common)
    conv.gu_common = lambda paths: {k: pool[k] for k in paths if k in pool}
    args.stage.mkdir(parents=True, exist_ok=True)
    with (args.stage/'convert.log').open('w', encoding='utf8') as fp, contextlib.redirect_stdout(fp):
        for model, sex, part, src in batch:
            print(src.name)
            dst = args.stage/f'arc/hc84/armor/{sex}{model}/{part}.arc'
            dst.parent.mkdir(parents=True, exist_ok=True)
            # Use the matching GU Kushala X head/face settings for each sex and class.
            data = conv.convert(str(src), index, xfs_from={448:362,449:363}[model],
                                ctc=True, opaque_tint=True, log=print)
            dst.write_bytes(data)
            if not conv.check(str(dst)):
                raise ValueError(dst)
    print(f'Converted and checked {len(batch)} armor archives')


if __name__ == '__main__':
    main()
