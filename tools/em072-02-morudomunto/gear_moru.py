"""Add Morudomunto armor and the w18 model to a separate main-001 content tree."""
import argparse
import csv
import hashlib
import json
import math
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
from zipfile import ZipFile
import zlib

from overlay_moru import H, U, arc, arcpack, fmt, lab, lang, plugin, repo, work

sys.path.insert(0, str(lab / 'morudomunto/tools'))
import build_moru_weapons_and_mats as bm

MOD, MRL, TEX = 0x58A15856, 0x2749C8A8, 0x241F5DEB
CTC, CCL, HAIR = 0x535D969F, 0x26E7FF, 0x66C89ED2
PARTS = ('helm', 'body', 'arm', 'wst', 'leg')
XR_PARTS = ('head', 'body', 'arm', 'waist', 'leg')
XR_SUFFIX = ('Crown', 'Armor', 'Hand Guard', 'Sash', 'Leg')
SKILLS = ((3, 1, 2, 1, 2), (2, 3, 1, 1, 1), (2, 1, 2, 2, 2),
          (1, 3, 2, 1, 2), (2, 2, 3, 1, 1))
FORGE = (
    [(6046, 2), (6043, 4), (6045, 2)],
    [(6044, 4), (6043, 3), (6047, 2), (6048, 1)],
    [(6045, 3), (6044, 3), (6043, 2)],
    [(6047, 3), (6043, 4), (6044, 2)],
    [(6043, 5), (6044, 3), (6045, 2)],
)
ARMOR = 'table/equipment/armor/moru.json'
AXE = 'table/equipment/weapon/moru/w18.json'
AXE_ARC = r'arc\xr\moru\acaxe015'
AXE_MOD = r'weapon\xr\moru\acaxe015'
CONTENT = '9-' + plugin.name


def check(condition, why):
    if not condition:
        raise ValueError(why)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def dump(path, obj):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(obj, indent=2, ensure_ascii=False) + '\n', 'utf8')


def source_rows(fpk, member):
    count = H(fpk, 14)
    header = struct.iter_unpack('<64sIIII', fpk[16:16 + count * 80])
    (size, off), = [(size, off) for name, _, size, _, off in header
                    if name.rstrip(b'\0') == ('/arc_cmn/' + member + '.arc').encode()]
    raw = fpk[off:off+size]
    # Some resident members start between Blowfish blocks. Decode the full payload.
    if raw[:4] == b'ARCC':
        raw = raw[:8] + bm.mhxr_ex.decrypt_arcc(raw[8:])
    for name, kind, size, unpacked, off in struct.iter_unpack('<64sIIII', raw[8:8+80*H(raw, 6)]):
        data = zlib.decompress(raw[off:off+size])
        check(len(data) == unpacked & 0x1fffffff, name)
        yield name.rstrip(b'\0').decode(), kind, data


def verify_series(fpk):
    tables = {name.split('\\')[-1]: data for group in ('equip', 'weapon')
              for name, _, data in source_rows(fpk, 'resident/rsdnt_' + group)
              if '_series' in name}
    marker = struct.pack('<I', 1)

    def match(tag, definition, series, name, twice):
        definition, series = tables[definition], tables[series]
        key = tag.encode() + b'\0' + marker
        mid = U(definition, definition.index(key) + len(key))
        label = (name.encode() + b'\0' + marker) * (2 if twice else 1)
        pos = series.index(label + struct.pack('<I', mid)) + len(label) - 4
        check(series[:4] == b'XFS\0', tag)
        return mid, series[pos:pos+64]

    ids = {}
    for variant, color in enumerate(('Black', 'Dark')):
        for part, xr in enumerate(XR_PARTS):
            tag = 'AD_' + ('WST' if part == 3 else xr.upper()) + str(640+variant)
            mid, row = match(tag, f'equip_series_{xr}_define', f'equip_{xr}_series',
                             f"The Accursed's {color} {XR_SUFFIX[part]}", True)
            check(struct.unpack_from('<II', row, 40) == (1019+variant,)*2, tag)
            ids[variant, part] = (tag, f'{mid:08X}')
    mid, row = match('WD_ACAXE027', 'weapon_series_acaxe_define',
                     'weapon_acaxe_series', 'Accursed Rampage', False)
    check((mid, H(row, 36), row[62]) == (0xC9C12A2B, 15, 15), 'WD_ACAXE027')
    return ids


def gu_skeleton(raw):
    """XR 13 is the pelvis pivot. GU armor uses bone 0 at the same transform."""
    b = bytearray(raw)
    nb, start = H(b, 6), U(b, 40)
    mapping = b[start+152*nb:start+152*nb+256]
    pivot = mapping[13]
    if pivot == 255:
        return raw
    mat = struct.unpack_from('<16f', b, start+24*nb+64*pivot)
    check(max(abs(v - int(i % 5 == 0)) for i, v in enumerate(mat)) < 1e-5, 'pelvis')
    if mapping[0] == 255:
        # Waist and legs have only the pivot. Preserve all local indices.
        b[start+24*pivot] = 0
        b[start+152*nb] = pivot
        b[start+152*nb+13] = 255
        return bytes(b)
    # Torso already has 0. Collapse the identity joint before the 002 converter
    # builds the GU envelopes and vertex weights from the local skin palettes.
    check(mapping[0] == 0 and b[start+24*pivot+1] == 0, 'body parent')

    def local(i):
        return i if i == 255 else 0 if i == pivot else i - int(i > pivot)

    block = bytearray()
    for stride in (24, 64, 64):
        for i in range(nb):
            record = b[start:start+stride]
            start += stride
            if i == pivot:
                continue
            if stride == 24:
                record[1:3] = bytes(map(local, record[1:3]))
            block.extend(record)
    mapping[13] = 255
    block.extend(map(local, mapping))
    for i in range(U(b, 36)):
        at = start + 256 + i*36
        count = U(b, at)
        block.extend(b[at:at+4])
        block.extend(map(local, b[at+4:at+4+count]))
        block.extend(b[at+4+count:at+36])
    # Leave padding before the group table. All original absolute offsets stay valid.
    start = U(b, 40)
    check(start + len(block) <= U(b, 48), 'bone block')
    b[start:start+len(block)] = block
    struct.pack_into('<H', b, 6, nb-1)
    return bytes(b)


class Rom:
    def read(self, path):
        return (fmt.ROM / path.removeprefix('/nativeNX/')).read_bytes()


def gu_materials():
    # Native armor templates preserve hunter skin tint, metal and alpha cutouts.
    folder = fmt.ROM / 'arc/player/com'
    for key, rel, index in [('skin', 'f/001/body', 0), ('plate', 'f/001/body', 1),
                            ('metal', 'm/354/helm', 2), ('fur', 'm/354/helm', 1)]:
        name, = [s for s, k, _ in arc(folder / (rel+'.arc')) if k == MRL]
        bm.mb.TEMPLATES[key] = ('/nativeNX/arc/player/com/'+rel+'.arc', name, index)
    env, = [d for s, k, d in arc(folder/'m/354/helm.arc') if k == TEX and s.endswith('env_p000_BM')]
    hair = {}
    for sex, num in [('m', '018'), ('f', '014')]:
        xfs, = [d for _, k, d in arc(folder/f'{sex}/{num}/helm.arc') if k == HAIR]
        check(len(xfs) == 1097 and all(H(xfs, i) == 0xfc00 for i in range(469, 1097, 20)), 'hair')
        hair[sex] = xfs
    return env, hair


def hunter_model(converted):
    # The shared 002 weapon converter retains XR mesh numbering and group
    # spheres. Match GU hunter flags and mhgu-resource's single-group bounds.
    mod = bytearray(converted)
    check(U(mod, 32) == 1 and U(mod, 0x78) == 0x80000000, 'XR armor header')
    struct.pack_into('<I', mod, 0x78, 0x80000001)
    groups, meshes = U(mod, 40), U(mod, 48)
    bounds = struct.unpack_from('<8f', mod, 0x50)
    lo, hi = bounds[:3], bounds[4:7]
    center = [(a + b) / 2 for a, b in zip(lo, hi)]
    struct.pack_into('<4f', mod, groups + 16, *center, math.dist(lo, hi) / 2)
    for i in range(H(mod, 8)):
        struct.pack_into('<H', mod, meshes + 48*i + 38, i+1)
    return bytes(mod)


def armor_arc(rows, base, part, sex, env, hair):
    model, = [d for s, k, d in rows if k == MOD and s == base.replace('mod\\moru\\', 'mod\\')]
    converted, names = bm.convert_mhxr_mod_v5(gu_skeleton(model))
    output = []
    maps = {}
    for path, kind, data in rows:
        if kind != TEX or not path.endswith(('_BM', '_MM')):
            continue
        role = ('skin_' if '_skin_' in path else '') + path[-2:]
        if role == 'skin_MM':
            continue
        rgba, _ = bm.moru_ca.decode_mhxr_tex_v9(data)
        output.append((base+'_'+role, TEX, bm.gu_tex.encode_gu(rgba, 'rgba8', mips=1)))
        maps[role] = len(maps)+1
    output.append((base+'_env', TEX, env))
    maps['env'] = len(maps)+1
    requests = []
    for name in names:
        key = 'plate'
        slots = dict(tAlbedoMap=maps['BM'], tSpecularMap=maps['MM'], tSphereMap=maps['env'])
        if name.endswith('_skin_'):
            key = 'skin'
            slots = dict(tAlbedoMap=maps['skin_BM'])
        elif name.endswith(('_bma_', '_enva_')):
            key = 'fur'
        elif name.endswith('_env_'):
            key = 'metal'
        elif name.endswith('_emi_'):
            key = 'unlit'
        requests.append((name, key, slots, [], {}, dict(mtype=2 if key == 'skin' else 0)))
    output.append((base, MRL, bm.mb.build(Rom(), requests, [s for s, k, d in output if k == TEX])))
    # GU reads registered archives sequentially. The MRL must exist when the
    # MOD binds its materials, and all of the MRL's textures must precede it.
    output.append((base, MOD, hunter_model(converted)))
    for resource in (CTC, CCL):
        output.extend((base, kind, data) for _, kind, data in rows if kind == resource)
    if part == 0:
        output.append((base, HAIR, hair[sex]))
    return arcpack.build(output)


TEXT = json.loads((plugin/'gear-text.json').read_text('utf8'))


def strings(index):
    def local(values):
        return {l: values[0 if l == 'chS' else 1 if l == 'chT' else 2].replace('\n', '\r\n')
                for l in lang}
    return dict(name=local(TEXT[index][:3]), details=local(TEXT[index][3:]))


def armor_row(variant, part):
    equip = 6600+variant
    defense = ([126,134,142,150,158,164], [75,80,85,90,95,99])[variant]
    upgrades = [[351], [352], [352], [352, 505], [352, 6045]]
    levels = [dict(defense=d) for d in defense]
    for level, items in zip(levels, upgrades):
        level['upgrade_recipe'] = dict(materials=[[item, 1] for item in items])
    skills = list(zip([72,30,17,69 if variant else 36], SKILLS[part][:4]))
    row = dict(id=equip, part=part, sort_id=equip, rarity=9, price=30000,
               blade_wearable=not variant, gunner_wearable=bool(variant),
               male_wearable=True, female_wearable=True, resistances=[-3,0,0,3,-1],
               skills=skills, slots=SKILLS[part][4], levels=levels,
               forge_recipe=dict(materials=FORGE[part], keys=[2,0,0,0]),
               archive={}, model={}, **strings(variant*5+part))
    for sex, gender in [('m','male'), ('f','female')]:
        model = 1019+variant
        row['archive'][gender] = rf'arc\player\moru\{sex}\{equip}\{PARTS[part]}'
        row['model'][gender] = rf'player\mod\moru\{sex}\pl{model}\{sex}_{PARTS[part]}{model}'
    if part == 0:
        row['chain'] = row['model'].copy()
    elif part == 1:
        # Only the male chest archives have a CTC (KIND_CHN 0x535D969F).
        row['chain'] = {'male': row['model']['male']}
    return row


def axe_manifest():
    text = strings(10)
    axe = dict(id=4612, rarity=11, element=5, model=AXE_MOD, price=120000, shop=False,
               name=text['name']['chS'], details=text['details'],
               forge_recipe=dict(materials=[[6044,5],[6045,4],[6047,2],[6048,1]]),
               levels=[dict(attack=330, element_value=40, affinity=10, slots=2,
                            sharpness_type=108, sharpness_level=10)])
    return dict(weapon=18, archive=AXE_ARC, equipments=[axe])


def archive_path(nx, name):
    return nx / (name.replace('\\', '/') + '.arc')


def inspect_arc(path, model, helmet=False):
    rows = arc(path)
    table = {(name, kind): data for name, kind, data in rows}
    check(len(table) == len(rows), path)
    order = [k for _, k, _ in rows]
    check(order == sorted(order, key=(TEX, MRL, MOD, CTC, CCL, HAIR).index), 'ARC order '+model)
    geom = bm.mod.parse(table[model, MOD])
    mat = bm.mrl.read(table[model, MRL])
    check(geom['version'] == 0xd4 and mat['version'] == 34, model)
    check({bm.mrl.name_hash(n) for n in geom['material_names']} ==
          {m['name'] for m in mat['mats']}, model)
    check(all((s, k) in table for k, s in mat['textures']), 'texture '+model)
    for m in mat['mats']:
        check(all(1 <= v <= len(mat['textures']) for _, typ, v in m['params'] if typ == 3), model)
    if model != AXE_MOD:
        check(geom['metadata'][2] == 0x80000001, 'hunter flags '+model)
        check(all(x['meshIndex'] == i+1 and x['visible'] and x['group'] == 0
                  for i, x in enumerate(geom['mesh_list'])), 'hunter meshes '+model)
        _, x, y, z, radius = geom['group_list'][0]
        check(all(math.dist((x, y, z), geom['aabb'][i:i+3]) <= radius + 1e-4
                  for i in (0, 4)), 'hunter bounds '+model)
        check(geom['remap'][13] == 255 and ((model, HAIR) in table) == helmet, model)
        for i, bone in enumerate(geom['bone_list']):
            check(geom['remap'][bone['index']] == i and bone['parent'] in (*range(i), 255), model)
    if (model, CTC) in table:
        ctc = table[model, CTC]
        check(ctc[:8] == b'CTC\0\x16\0\0\0' and U(ctc, 16) == 1
              and len(ctc) == 140 + U(ctc, 20)*96, model)
        check(all(geom['remap'][ctc[i]] != 255 for i in range(140, len(ctc), 96)), model)
    if (model, CCL) in table:
        ccl = table[model, CCL]
        check(ccl[:8] == b'CCL\0\x18\x06\x08\0' and len(ccl) == 16+U(ccl, 8)*64, model)
    return geom['bones'], geom['vertices'], int((model, CTC) in table), int((model, CCL) in table)


def generate(nx, converter, scratch):
    env, hair = gu_materials()
    audit = []
    armor = [armor_row(v, i) for v in range(2) for i in range(5)]
    # The SDK compares the entire upgrade table when merging parts of a series.
    for series in (6600, 6601):
        members = [r for r in armor if r['id'] == series]
        check(len(members) == 5 and all(m['levels'] == members[0]['levels'] for m in members), series)
        check(sum(m['slots'] for m in members) == 8, series)
        check([sum(r['skills'][i][1] for r in members) for i in range(4)] == [10,10,10,6], series)
    dump(nx/ARMOR, dict(equipments=armor))
    dump(nx/AXE, axe_manifest())
    with ZipFile(bm.mhxr_ex.ZIP_PATH) as z:
        def pack(name):
            return z.read('04_resource_packs/stdDL/cmn/'+name+'.fpk')

        ids = verify_series(pack('resident.00'))
        for sex, gender in [('m','male'), ('f','female')]:
            current = None
            for row in json.loads((nx/ARMOR).read_text('utf8'))['equipments']:
                variant, part = row['id']-6600, row['part']
                mid = 1019+variant
                fpk = 'player.21' if sex == 'm' else 'player.05' if variant and part >= 3 else 'player.04'
                if current != fpk:
                    payload, current = pack(fpk), fpk
                source = 'waist' if part == 3 else PARTS[part]
                src = f'player/mod/{sex}/pl{mid}/{sex}_{source}{mid}'
                rows = list(source_rows(payload, src))
                path = archive_path(nx, row['archive'][gender])
                base = row['model'][gender]
                check(base.endswith(rf'\{sex}_{PARTS[part]}{mid}'), base)
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(armor_arc(rows, base, part, sex, env, hair))
                info = inspect_arc(path, base, part == 0)
                audit.append([*ids[variant, part], mid, fpk, src, row['id'], part, sex,
                              path.relative_to(nx).as_posix(), base, *info, sha(path)])
        del payload
        src = 'weapon/mod/w15/w15_15'
        rows = list(source_rows(pack('weapon.12'), src))
        for key, name, kind in [('acaxe015.mod','acaxe015',MOD), ('acaxe015.tex','acaxe015_BM',TEX)]:
            data, = [d for s,k,d in rows if k == kind and s == 'weapon\\acaxe\\acaxe015\\'+name]
            (scratch/key).write_bytes(data)
        manifest = json.loads((nx/AXE).read_text('utf8'))
        path = archive_path(nx, manifest['archive'])
        path.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run([converter, scratch/'acaxe015.mod', scratch/'acaxe015.tex',
                        fmt.ROM/'arc/enemy/em030_00.arc', path], check=True)
        axe, = manifest['equipments']
        info = inspect_arc(path, axe['model'])
        audit.append(['WD_ACAXE027', 'C9C12A2B', 15, 'weapon.12', src, axe['id'], 18, 'mf',
                      path.relative_to(nx).as_posix(), axe['model'], *info, sha(path)])
    check(len(audit) == 21 and sum(r[-3] for r in audit) == 6 and sum(r[-2] for r in audit) == 3, 'physics')
    return audit


def main():
    cli = argparse.ArgumentParser()
    cli.add_argument('--source', type=Path, default=repo.parent/'delivery-0f44c0a')
    cli.add_argument('--dest', type=Path, default=repo.parent/'delivery-gear-002-0f44c0a')
    cli.add_argument('--converter', type=Path, default=work/'equipment-tools/release/moru-axe-model.exe')
    args = cli.parse_args()
    src, dest = args.source.resolve(), args.dest.resolve()
    check(not dest.exists() and not dest.is_relative_to(src), 'choose a new destination')
    meta = json.loads((src/'manifest.json').read_text('utf8'))
    check(meta['content'] == CONTENT and meta['main'].startswith('0f44c0a'), src)
    with tempfile.TemporaryDirectory(dir=dest.parent) as tmp:
        scratch = Path(tmp)
        stage = scratch/'delivery'
        root = stage/CONTENT
        nx = root/'romfs/nativeNX'
        shutil.copytree(src/CONTENT, root)
        for name in [meta['hook_table'], meta['private_slots'], 'FILES.json', 'cross-check.csv']:
            shutil.copyfile(src/name, stage/name)
        audit = generate(nx, args.converter, scratch)
        old = {p.relative_to(src/CONTENT):sha(p) for p in (src/CONTENT).rglob('*') if p.is_file()}
        files = {p.relative_to(root):sha(p) for p in sorted(root.rglob('*')) if p.is_file()}
        check(old.items() <= files.items() and len(files) == len(old)+23, 'base content changed')
        with (stage/'resources.csv').open('w', encoding='utf8', newline='') as f:
            writer = csv.writer(f)
            writer.writerow(['相对路径','字节数','SHA256'])
            for p, digest in files.items():
                writer.writerow([p.as_posix(), (root/p).stat().st_size, digest])
        with (stage/'gear.csv').open('w', encoding='utf-8-sig', newline='') as f:
            writer = csv.writer(f)
            writer.writerow('XR定义,mID,mModelID,FPK,源ARC,装备ID,部位或武器种,性别,GU档案,GU模型,骨骼,顶点,CTC,CCL,SHA256'.split(','))
            writer.writerows(audit)
        meta['weapons'].append([18, None, 4612])
        meta.update(version='Moru-Gear-002', armor=[6600,6601], w18_requires='accel-axe')
        dump(stage/'manifest.json', meta)
        guide = (plugin/'README.md').read_text('utf8').split('## 装备增量安装')[1].split('## 原独立包')[0]
        ids = (repo/'docs/morudomunto-ids.md').read_text('utf8').split('### 6600 ')[1].split('## 怪物内部资源与挂钩')[0]
        (stage/'README.md').write_text('# 黑冠龙 Moru-Gear-002 · 官方 main 0f44c0a' + guide + '## 6600 ' + ids, 'utf8')
        stage.rename(dest)
        print(f'{dest}: {len(old)} unchanged + 23 new files, {len(audit)} verified models')


if __name__ == '__main__':
    main()
