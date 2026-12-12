"""MH3G Cafe v96 Abyss armor for the GU ARM1 directory scanner."""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys
from types import SimpleNamespace
import zlib

import numpy as np

MOD, MRL, TEX = 0x58a15856, 0x2749c8a8, 0x241f5deb
CTC, CCL, XFS = 0x535d969f, 0x26e7ff, 0x66c89ed2
PARTS = ('helm', 'body', 'arm', 'wst', 'leg')
OFFSETS = (0x259c4, 0x1ce2c, 0x1f154, 0x213bc, 0x236b4)
TREES = {0x1e: 80, 0x77: 187, 0x78: 188, 0x12: 70}
DEFENSE = ((128, 134, 140, 148, 156, 166), (76, 80, 84, 89, 94, 100))
# GU skill tree 5 (Hearing), not the triggered skill IDs 10/11.
HEARING = (5, 3)
CHS = (
    (
        ('深渊头盔', '穿戴上它，便宛如一头\r\n令人胆寒的凶猛海龙。'),
        ('深渊铠甲', '能让狂暴肆虐的大海\r\n变得仿佛风平浪静。'),
        ('深渊腕甲', '其威严之姿，据说连飞龙的\r\n吐息都能阻挡。'),
        ('深渊腰甲', '即便面对撕裂苍穹的雷霆\r\n也毫不动摇。'),
        ('深渊护腿', '柔韧灵活的构造，\r\n丝毫不会妨碍水下畅游。'),
    ),
    (
        ('深渊头饰', '蕴含着深海神祇般的无上威严。'),
        ('深渊轻甲', '任何海洋生物的攻击\r\n都无法将其贯穿。'),
        ('深渊护手', '神明的加护赋予手中武器\r\n更强的威力。'),
        ('深渊裙甲', '能让穿戴者在深海之中\r\n亦如履平地。'),
        ('深渊绑腿', '赋予猎人如同洄游鱼群般\r\n矫健迅捷的泳姿。'),
    ),
)
ENGLISH = (('Helm', 'Mail', 'Vambraces', 'Faulds', 'Greaves'),
           ('Cap', 'Vest', 'Guards', 'Coat', 'Leggings'))
# Whole-roster recipes. GU substitutes for Earth Dragongem and Ghostly Quartz.
RECIPES = (
    [(6028, 2), (6025, 4), (6029, 1), (890, 1)],
    [(6026, 4), (6028, 3), (884, 2), (1553, 1)],
    [(6025, 5), (887, 3), (6029, 1), (1257, 1)],
    [(6026, 4), (6027, 4), (884, 2), (6042, 1)],
    [(6025, 5), (6027, 2), (333, 1), (6005, 1)],
)
MANIFEST = 'table/equipment/armor/abyssal_lagiacrus.json'
NATIVE = Path('romfs/nativeNX')
PLUGIN = 'em046_02_abyssal_lagiacrus.nro'


def payload(rows, kind):
    data, = [d for _, k, d in rows if k == kind]
    return data


# Shared conversion procedure from the Lucent port, kept local so that this
# branch builds without checking out a second monster plugin.
def model(cafe, mod, converter):
    """Normalize Cafe MOD230 for the existing skinned MOD230 -> 212 converter."""
    assert cafe[:6] == b'\0DOM\0\xe6'
    nb, nm, nt, nv = struct.unpack_from('>3HI', cafe, 6)
    ng, ns, ob, og, on, om, ov, oi = struct.unpack_from('>8I', cafe, 32)

    def little(fmt, off):
        return struct.pack('<'+fmt, *struct.unpack_from('>'+fmt, cafe, off))

    # GU's player rig attaches both legs to 0. Cafe's 13 is a second
    # coincident pelvis, sometimes the only root in waist/leg files.
    ids = [cafe[ob+24*i] for i in range(nb)]
    keep = [i for i, key in enumerate(ids) if key != 13 or 0 not in ids]
    indices = {i: j for j, i in enumerate(keep)}
    if len(keep) < nb:
        base = ob+88*nb
        bind = lambda key: struct.unpack_from('>16f', cafe, base+64*ids.index(key))
        assert np.allclose(bind(0), bind(13), atol=.0001)
        indices[ids.index(13)] = indices[ids.index(0)]
    indices[255] = 255
    bones = bytearray()
    remap = bytearray(256)
    for i in keep:
        key, parent, mirror, flags = cafe[ob+24*i:ob+24*i+4]
        key = 0 if key == 13 else key
        remap[key] = indices[i]
        bones += bytes((key, indices[parent], indices[mirror], flags))
        bones += little('5f', ob+24*i+4)
    for seg in (24, 88):
        for i in keep:
            bones += little('16f', ob+seg*nb+64*i)
    bones += remap
    for i in range(ns):
        at = ob+152*nb+256+28*i
        count, = struct.unpack_from('>I', cafe, at)
        assert 0 < count <= 24
        bones += struct.pack('<I24s', count, bytes(indices[k] for k in cafe[at+4:at+4+count]))
    groups = b''.join(little('4I4f', og+32*i) for i in range(ng))
    names = cafe[on:on+128*nt]
    meshes, vb, ib = bytearray(), bytearray(), bytearray()
    first = faces = 0
    for i in range(nm):
        dm, n, layout, flags, start, stream, fmt, at, size, base, _, pal, mi, *_ = \
            struct.unpack_from('>HH8IBBHHHI', cafe, om+48*i)
        stride = (flags >> 8) & 255
        assert (fmt, stride) in ((0x01b36016, 36), (0xd6784014, 28))
        assert base == 0 and dm in (0xefdf, 0xe4c0)
        v = np.frombuffer(cafe, 'u1', n*stride, ov+stream+start*stride).reshape(n, stride).copy()
        for lo, hi in ((0, 12), (16, 24)):
            v[:, lo:hi] = v[:, lo:hi].reshape(n, -1, 4)[:, :, ::-1].reshape(n, -1)
        if stride == 28:
            v = np.pad(v, ((0, 0), (0, 8)))
            stride, fmt = 36, 0x01b36016
        tri = np.frombuffer(cafe, '>u2', size, oi+2*at).astype(int).reshape(-1, 3)-start
        assert tri.min() >= 0 and tri.max() < n
        weights = v[:, [26, 27, 34, 35]]
        assert np.all(weights.sum(axis=1) == 255)
        strips = np.full((len(tri), 4), 65535, '<u2')
        strips[:, :3] = tri+first
        # Translate Cafe proxy flag to the converter's hidden-mesh code.
        d0 = (layout >> 20) | (((layout >> 8) & 4095) << 12) | (255 << 24)
        d1 = 1 | (((flags >> 16) & 255) << 8) | (stride << 16) | (4 << 24)
        meshes += struct.pack('<HH8IBBHHHI', 0xeeda if dm == 0xe4c0 else 0xedd7,
                              n, d0, d1, first, 0, fmt,
                              len(ib)//2, strips.size-1, 0, 0, pal, mi, first, first+n-1, 0)
        vb += v.tobytes()
        ib += strips.tobytes()[:-2]
        first += n
        faces += len(tri)
    assert first == nv
    sections = [bones, groups, names, meshes+bytes(4), vb, ib]
    offsets = np.cumsum([128]+list(map(len, sections[:-1])))
    header = struct.pack('<4s4H13I', b'MOD\0', 230, len(keep), nm, nt, nv, len(ib)//2,
                         faces, len(vb), 0, ng, ns, *offsets)
    header += little('12f3I', 64)+cafe[124:128]
    blob = converter.convert(header+b''.join(sections), edges=True)
    parsed = mod.parse(blob)
    assert parsed['remap'] == remap and parsed['version'] == 212
    assert sum(x['numVertices'] for x in parsed['mesh_list'] if x['fmt'] == converter.GU_FMT) == nv
    return blob, parsed


def armor_data(w):
    # The released Cafe RPX stores compressed ELF sections with size prefixes.
    rpx = w.read(next(p for p in w.files if p.endswith('/MH3G_Cafe.rpx')))
    off, = struct.unpack_from('>I', rpx, 32)
    size, number = struct.unpack_from('>HH', rpx, 46)
    sections = {}
    for i in range(number):
        flags, addr, start, length = struct.unpack_from('>4I', rpx, off+size*i+8)
        if addr in (0x10000000, 0x10164400) and start:
            block = rpx[start:start+length]
            sections[addr] = zlib.decompress(block[4:]) if flags & 0x8000000 else block
    return sections[0x10164400], sections[0x10000000][0xd910:]


def texture(data):
    """Keep the Cafe top mip intact, including the BC3 alpha blocks used by BM+A."""
    import material3u, tex
    base, image = material3u.texture(SimpleNamespace(read_bytes=lambda: data))
    fmt = {11: 'bc1', 12: 'bc3'}[data[13]]
    full = bytearray(tex.encode_gu(image, fmt))
    at = 20 + 4*(full[8] & 63)
    full[at:at+len(base)-24] = base[24:]
    assert np.array_equal(tex.decode_gu(tex.parse(full)), image)
    if fmt == 'bc1':
        return bytes(full)
    h = tex.parse(full)
    layout = tex.gu_layout(h['width'], h['height'], h['mips'], fmt)
    blocks, offsets = bytearray(), []
    for w, height, bpp, bh, off, size in layout:
        bc3 = tex.deswizzle(h['data'][off:off+size], w, height, bpp, bh)
        offsets.append(len(blocks))
        blocks += tex.swizzle(bc3[:, :, :8], 8, bh)
    mask = tex.gu_header(h['width'], h['height'], h['mips'], tex.GU_FMT['bc4'],
                         offsets, len(blocks)) + blocks
    assert np.array_equal(tex.decode_gu(tex.parse(mask))[:, :, 0], image[:, :, 3])
    return bytes(full), mask


def role(name):
    # Both plain and reflective female waist materials end in "wst147_".
    if name.startswith('XfB__E_') or name.endswith('_env_'):
        return 'sphere'
    if name.endswith(('_sym_', '_syma_')):
        return 'dye'
    if name.endswith('_skin_'):
        return 'skin'
    return 'cutout' if name.endswith('_bma_') else 'plain'


def materials(raw, host, path, sources, names):
    import mod, mrl, mrl_build
    templates = {}
    for key, rows in sources.items():
        # Same sex/part first. Only 532 arms lack a plain layer.
        labels = {mrl_build.name_hash(n): n for n in mod.parse(payload(rows, MOD))['material_names']}
        mrl_name, = [n for n, k, _ in rows if k == MRL]
        for i, mat in enumerate(mrl.read(payload(rows, MRL))['mats']):
            kind = role(labels[mat['name']])
            if kind in templates:
                continue
            tag = ('abyss', key, i)
            mrl_build.TEMPLATES[tag] = (key, mrl_name, i)
            templates[kind] = tag

    own, = [d for n, k, d in raw if k == TEX and '\\common\\' not in n]
    assert own[13] == 12
    bm, mask = texture(own)
    textures = {path+'_BM': bm, path+'_BM+A': mask}
    if any(role(n) == 'sphere' for n in names):
        env, = [d for n, k, d in raw if k == TEX and '\\env_p' in n]
        assert env[13] == 11
        textures[path+'_env'] = texture(env)
    if any(role(n) == 'skin' for n in names):
        skin, = [(n, d) for n, k, d in host if k == TEX and '_skin_BM' in n]
        textures[skin[0]] = skin[1]

    src = payload(raw, MRL)
    nm, nt, _, ot, om = struct.unpack_from('>5I', src, 8)
    maps = [src[ot+76*i+12:ot+76*i+76].partition(b'\0')[0].decode() for i in range(nt)]
    states = [struct.unpack_from('>15I', src, om+60*i) for i in range(nm)]
    parts = []
    for name in names:
        kind = role(name)
        # Cafe f_wst147 and f_leg147 have a second, unbound descriptor
        # with the same hash. Only the one that binds env_p is reflective.
        candidates = [r for r in states if r[1] == mrl_build.name_hash(name)]
        if kind == 'sphere':
            candidates = [r for r in candidates if struct.unpack_from('>I', src, r[13]+52)[0]]
        row, = candidates
        bias = {0x108cf0d4: 0, 0x5342a0e0: 12}[row[5]]
        state = 'RSMeshBias12' if bias else 'RSMesh'
        extra = dict(bias=bias)
        if row[7] & 8:
            extra['alpha_ref'] = (row[7] >> 16) & 255
        albedo = len(textures) if kind == 'skin' else 1
        original = maps[struct.unpack_from('>I', src, row[13]+28)[0]-1]
        assert original == (skin[0] if kind == 'skin' else next(n for n,k,d in raw if k == MOD)+'_BM')
        slots = dict(tAlbedoMap=albedo, tSpecularMap=2 if kind == 'sphere' else albedo)
        if kind == 'sphere':
            assert '\\env_p' in maps[struct.unpack_from('>I', src, row[13]+52)[0]-1]
            slots['tSphereMap'] = 3
        parts.append((name, templates[kind], slots, (state,), {}, extra))

    package = SimpleNamespace(read=Path.read_bytes)
    data = mrl_build.build(package, parts, list(textures))
    disk = mrl.read(data)
    assert disk['textures'] == [(TEX, name) for name in textures]
    for mat, (name, _, slots, *_) in zip(disk['mats'], parts, strict=True):
        assert mat['name'] == mrl_build.name_hash(name)
        assert {a: v for a, t, v in mat['params'] if t == 3} == slots
        if role(name) == 'dye':
            assert (mat['words'][6] >> 21) & 255 == 3
        if role(name) == 'sphere':
            assert not mat['words'][7] & mrl_build.W7_ALPHATEST
    return [(n, TEX, d) for n, d in textures.items()] + [(path, MRL, data)]


def head(sex, gunner, host, parsed, gu):
    import arcpack, mod
    bones = parsed['bone_list']
    keys = [b['index'] for b in bones]
    if gunner:
        assert keys == [2, 3, 4]
        return [(XFS, payload(host, XFS))]
    assert keys == [2, 3, 4, 20, 21] and bones[-1]['parent'] == 3
    if sex == 'f':
        host = arcpack.read((gu/'arc/player/com/f/039/helm.arc').read_bytes())[1]
    reference = mod.parse(payload(host, MOD))['bone_list']
    chain = bytearray(payload(host, CTC))
    collision = bytearray(payload(host, CCL))
    if sex == 'f':
        assert np.allclose([b['pos'] for b in bones[-2:]], [b['pos'] for b in reference[-2:]])
    else:
        # Keep the 531 helmet's constraint and terminal node, not its
        # intermediate segment. MOD carries the actual rest length.
        assert struct.unpack_from('<II', chain, 16) == (1, 3) and len(chain) == 428
        assert [struct.unpack_from('<H', chain, p)[0] for p in (140, 236, 332)] == [20, 21, 22]
        del chain[236:332]
        struct.pack_into('<I', chain, 20, 2)
        struct.pack_into('<I', chain, 60, 2)
        struct.pack_into('<H', chain, 236, 21)
        delta = np.array(bones[-1]['pos'])
        length = np.linalg.norm(delta)
        assert np.isclose(length, bones[-1]['pdist'])
        axis = delta/length
        side = np.array([1., 0., 0.])
        normal = np.cross(axis, side)
        normal /= np.linalg.norm(normal)
        frame = np.eye(4)
        frame[:3, :3] = (axis, np.cross(normal, axis), normal)
        frame[3, :3] = bones[-2]['pos']
        struct.pack_into('<16f', chain, 156, *frame.flat)
        # 531 capsule spans the plume root and shoulder. Translate only
        # its local bone-20 endpoint to keep the head-space contact fixed.
        assert struct.unpack_from('<HH', collision, 20) == (20, 5)
        anchor = next(b['pos'] for b in reference if b['index'] == 20)
        offset = np.array(anchor) - bones[-2]['pos']
        pivot = struct.unpack_from('<3f', collision, 32)
        struct.pack_into('<3f', collision, 32, *(pivot+offset))
    assert len(chain) == 332 and struct.unpack_from('<II', chain, 16) == (1, 2)
    assert [struct.unpack_from('<H', chain, p)[0] for p in (140, 236)] == [20, 21]
    return [(CTC, bytes(chain)), (CCL, bytes(collision)), (XFS, payload(host, XFS))]


def series_levels(gunner):
    levels = []
    for lv, defense in enumerate(DEFENSE[gunner], 1):
        level = dict(defense=defense, limit=lv > 4)
        if lv < 6:
            items = [(351 if lv == 1 else 352, 1)]
            if lv >= 3:
                items.append(((6025, 6026, 6027)[lv-3], (2, 2, 1)[lv-3]))
            level['upgrade_recipe'] = dict(materials=items)
        levels.append(level)
    return levels


def piece(gunner, part, row, color):
    series = 1440+gunner
    assert row[2] == row[3] == 147+gunner and row[5] == 39 and row[7] == 9
    # Replace Cafe Current Res on every piece, including the two arms.
    skills = [(TREES[k], v) for k, v in struct.iter_unpack('>Bb', row[14:]) if v and k != 0x6a]
    title, description = CHS[gunner][part]
    armor = dict(id=series, part=part, slots=row[13],
                 skills=skills + [HEARING],
                 name=dict(chS=title, default='Abyssal '+ENGLISH[gunner][part]),
                 details=dict(chS='讨伐了冥海龙的证明。\r\n'+description,
                              default='Armor made from Abyssal Lagiacrus materials.'),
                 archive={}, model={},
                 forge_recipe=dict(materials=RECIPES[part], keys=[2, 0, 0, 0]))
    if part == 0:
        armor.update(sort_id=series, rarity=row[7], price=12760, levels=series_levels(gunner),
                     blade_wearable=not gunner, gunner_wearable=bool(gunner),
                     male_wearable=True, female_wearable=True,
                     resistances=list(struct.unpack_from('5b', row, 8)),
                     symbol_color=1, male_color=[0, 0, color], female_color=[0, 0, color])
        if not gunner:
            armor['chain'] = {}
    return armor


def convert_part(w, gu, sex, gunner, slot):
    import arc3u, arcpack, mod, mod4u2gu
    number = 147+gunner
    src = (f'0005000010104d00_v96/content/nativeCafe/arc/player/mod/'
           f'{sex}/pl{number}/{sex}_{slot}{number}.arc')
    raw = [(e['name'], int(e['kind'], 16), arc3u.extract(w, src, e))
           for e in arc3u.entries(w, src)]
    path = f'player\\mod\\abyssal_lagiacrus\\{sex}_{slot}{number}'
    archive = f'arc\\abyssal_lagiacrus\\armor\\{sex}{number}\\{slot}'
    blob, parsed = model(payload(raw, MOD), mod, mod4u2gu)
    names = parsed['material_names']
    assert {mesh['material'] for mesh in parsed['mesh_list']
            if mesh['fmt'] == mod4u2gu.GU_FMT} == set(range(len(names)))
    sources = {}
    for n in ([532, 531] if gunner and slot == 'arm' else [531+gunner]):
        file = gu/f'arc/player/com/{sex}/{n}/{slot}.arc'
        sources[file] = arcpack.read(file.read_bytes())[1]
    host = next(iter(sources.values()))
    rows = materials(raw, host, path, sources, names)
    rows.append((path, MOD, blob))
    if slot == 'helm':
        rows.extend((path, k, d) for k, d in head(sex, gunner, host, parsed, gu))
    packed = arcpack.build(rows)
    assert arcpack.read(packed)[1] == rows
    return archive, path, packed


def build(dest, gu, lab):
    """Write the armor-only delta into a staged nativeNX before hashing it."""
    sys.path[:0] = [str(lab/'lucent/tools'), str(lab/'vendor/MHGU-Definitive-Edition-main/tools')]
    import arc3u, arcpack, mrl
    mrl.PKG[34] = (gu/'system/app_shader/AppShaderPackage.mfx', 16, 24)
    w = arc3u.Wua(lab.parent/'MH3G/MH3G HD Ver. (JP).wua')
    data, colors = armor_data(w)
    assert sha256(data).hexdigest() == '442e2d0aa8c9b1ab6f0aecd0960eb8332173063fe57da7620e7e449630620710'
    # Cafe .rodata 0x1000D910 + 39*3 and GU equipBaseColorData[39].
    palette = payload(arcpack.read((gu/'loc/arc/resident.arc').read_bytes())[1], 0x252bd342)
    color = data[OFFSETS[0]+5]
    assert palette[8+color*3:11+color*3] == colors[color*3:color*3+3] == bytes.fromhex('00fa52')
    records, arcs = [], {}
    for g in range(2):
        for part, slot in enumerate(PARTS):
            off = OFFSETS[part]+24*g
            armor = piece(g, part, data[off:off+24], color)
            for sex, gender in [('m','male'), ('f','female')]:
                key, path, packed = convert_part(w, gu, sex, g, slot)
                arcs[key.replace('\\', '/')+'.arc'] = packed
                armor['archive'][gender] = key
                armor['model'][gender] = path
                if part == 0 and not g:
                    armor['chain'][gender] = path
            records.append(armor)
    assert len(arcs) == 20 and len({(r['id'], r['part']) for r in records}) == 10
    arcs[MANIFEST] = (json.dumps(dict(equipments=records), ensure_ascii=False, indent=2)+'\n').encode()
    for rel, content in arcs.items():
        target = dest/rel
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(content)
    return dict(series=[1440, 1441], manifest=MANIFEST,
                substitutions={'Earth Dragongem': 1553, 'Ghostly Quartz': 333})


def read(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))


def write(path, obj):
    path.write_text(json.dumps(obj, ensure_ascii=False, indent=2)+'\n', encoding='utf8')


def check_recipes(records, roots, gu):
    """Check the selected roster, without adding duplicate item definitions."""
    import arcpack
    items = Counter()
    for root in roots:
        for file in (root/'table/item').rglob('*.json'):
            items.update(entry['id'] for entry in read(file)['items'])
    resident = arcpack.read((gu/'loc/arc/resident.arc').read_bytes())[1]
    native, = [data for name, _, data in resident if name == r'table\itemData']
    count, = struct.unpack_from('<I', native, 4)
    for entry in records:
        recipes = [entry['forge_recipe']]
        recipes.extend(lv['upgrade_recipe'] for lv in entry.get('levels', [])[:-1])
        for recipe in recipes:
            for item, quantity in recipe['materials']:
                if not (quantity > 0 and (0 < item < count or items[item] == 1)):
                    raise ValueError(f'Unresolved or duplicate armor material {item}')


def combined(base, output, lab):
    """Produce an overlay for an assembled roster. No game files or saves are copied."""
    from assemble import hashes, sha256 as file_hash
    mods = base/'mods'
    manifest = read(base/'test-manifest.json')
    order = (mods/'load_order.txt').read_text('utf-8-sig').splitlines()
    assert order == manifest['mods'] and len(order) == len(set(order))
    roots = [mods/name/NATIVE for name in order]
    water, = [root for root in roots if (root/'plugins'/PLUGIN).is_file()]
    nros = {p.relative_to(mods).as_posix(): file_hash(p)
            for root in roots for p in (root/'plugins').rglob('*.nro')}
    assert nros == manifest['nros']
    assert sum(Path(p).name == 'mhgu-sdk.nro' for p in nros) == 1
    for root in roots:
        for file in (root/'table/equipment/armor').rglob('*.json'):
            if any(r['id'] in (1440, 1441) for r in read(file)['equipments']):
                raise ValueError(f'Abyss armor series already occupied in {file}')
    assembly = water.parent.parent/'assembly.json'
    info = read(assembly)
    installed = manifest['mod_files']
    prefix = water.relative_to(mods).as_posix()+'/'
    assert all(installed[prefix+k] == v for k, v in info['files'].items())
    assert installed[assembly.relative_to(mods).as_posix()] == file_hash(assembly)
    gu = base/'data/romfs/nativeNX'
    output.mkdir(parents=True, exist_ok=False)
    dest = output/water.relative_to(base)
    info['abyssal_armor'] = build(dest, gu, lab)
    records = read(dest/MANIFEST)['equipments']
    check_recipes(records, roots, gu)
    delta = hashes(dest)
    assert len(delta) == 21
    for rel, digest in delta.items():
        if any((root/rel).exists() for root in roots):
            raise ValueError(f'Armor path already occupied: {rel}')
        info['files'][rel] = digest
        installed[prefix+rel] = digest
    new_assembly = output/assembly.relative_to(base)
    info['sdk_sha256'], = [v for p, v in nros.items() if Path(p).name == 'mhgu-sdk.nro']
    write(new_assembly, info)
    installed[assembly.relative_to(mods).as_posix()] = file_hash(new_assembly)
    write(output/'test-manifest.json', manifest)
    print(f'{output}: {len(records)} armor pieces, {len(delta)-1} archives, {len(nros)} unchanged NROs')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ('combined', 'output', 'lab'):
        parser.add_argument('--'+arg, type=Path, required=True)
    args = parser.parse_args()
    combined(args.combined.resolve(), args.output.resolve(), args.lab.resolve())
