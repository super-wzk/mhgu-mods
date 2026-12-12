"""Build Helios/Selene Z from Cafe v96 and overlay a new HCM1 profile."""
import argparse
from collections import Counter
from hashlib import sha256
from pathlib import Path
import re
import shutil
import struct
import sys
from types import SimpleNamespace
from zipfile import ZipFile, ZIP_DEFLATED
import zlib

import numpy as np

from hcm_profile import NATIVE, ORDER, copy_game_data, hashes, read, write

MOD, MRL, TEX = 0x58a15856, 0x2749c8a8, 0x241f5deb
RVL, XFS = 0x254a0337, 0x66c89ed2
MANIFEST = 'table/equipment/armor/goldbeard_ceadeus.json'

# ARM1 uses (series id, part) as the stable identity, independent of localized text.
SERIES = {
    1436: ('m', '剑士', '赫利俄斯Z'),
    1437: ('f', '剑士', '塞勒涅Z'),
    1438: ('m', '射手', '赫利俄斯Z'),
    1439: ('f', '射手', '塞勒涅Z'),
}
PART_TEXT = {
    '剑士': (
        ('头盔', '讨伐了皇海龙的证明。连古龙的咆哮亦能隔绝。'),
        ('铠甲', '讨伐了皇海龙的证明。能保护猎人免受深海水压的侵袭。'),
        ('腕甲', '讨伐了皇海龙的证明。即便在水中也能自如挥舞任何武器。'),
        ('腰甲', '讨伐了皇海龙的证明。编入了无数神圣体毛打造而成。'),
        ('护腿', '讨伐了皇海龙的证明。强韧到足以正面承受古龙的冲撞。'),
    ),
    '射手': (
        ('帽', '讨伐了皇海龙的证明。双角造型宛如盘踞的古龙。'),
        ('轻甲', '讨伐了皇海龙的证明。层层叠叠的甲胄赋予其磐石般的防护。'),
        ('护手', '讨伐了皇海龙的证明。即便身处激流之中，也能稳稳扣动扳机。'),
        ('裙甲', '讨伐了皇海龙的证明。能够抵御水与冰属性的猛烈攻势。'),
        ('绑腿', '讨伐了皇海龙的证明。强韧到足以正面承受古龙的冲撞。'),
    ),
}


def chinese_text(sid, part):
    _, job, series = SERIES[sid]
    suffix, description = PART_TEXT[job][part]
    return series + suffix, description


def payload(rows, kind):
    data, = [data for _, k, data in rows if k == kind]
    return data


# Adapted from the Lucent port's Cafe normalization and RPX reader.
def fit_helios_mask(vertices, origin, scale):
    """Fit the closed pl197 visor around the 18 GU male faces, in bind space."""
    pos = vertices[:, :12].copy().view('<f4')
    x, y, z = (pos.astype(float)*scale + origin).T
    # Both sides of each seam receive the same displacement, including dye trim.
    # Fade into the unmodified temples, crown, neck and projecting brow ornament.
    inside = (abs(x) < 9) & (y > 38.3) & (y < 64) & (z > 0) & (z < 15)
    if not inside.any():
        return
    fade = (np.interp(abs(x), [6.6, 9], [1, 0])
            * np.interp(z, [0, 2.2, 11.1, 15], [0, 1, 1, 0]))
    # The recessed cheek panels need most clearance around the mouth.
    shift = np.interp(y, [38.3, 43.6, 49.7, 52, 56, 60, 64],
                      [0, 3.5, 3.5, 3.2, 2.65, 2.65, 0])
    # Face 012 extends beyond the original inner edge. Widen the existing
    # cheek trim symmetrically rather than translating the whole faceplate.
    trim = (y > 47.8) & (y < 52.1) & (z > 7.5) & (z < 8.1) & (abs(x) > 3.7) & (abs(x) < 5.2)
    inner = trim & (abs(x) < 4)
    x[inner] = np.sign(x[inner])*2.55
    shift[trim] = np.interp(y[trim], [47.9, 52], [4.55, 3.4])
    z += fade*shift
    pos[inside] = ((np.stack((x, y, z), axis=1)[inside]-origin)/scale)
    vertices[:, :12] = pos.view('u1')


def model(cafe, mod, converter, *, fit_mask=False):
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
    labels = [names[i:i+128].split(b'\0')[0].decode() for i in range(0, len(names), 128)]
    meshes, vb, ib = bytearray(), bytearray(), bytearray()
    first = faces = 0
    for i in range(nm):
        dm, n, layout, flags, start, stream, fmt, at, size, base, _, pal, mi, *_ = \
            struct.unpack_from('>HH8IBBHHHI', cafe, om+48*i)
        stride = (flags >> 8) & 255
        assert (fmt, stride) in ((0x01b36016, 36), (0xd6784014, 28))
        assert base == 0 and dm in (0xefdf, 0xeedb, 0xe4c0)
        # Cafe EEDB is the visible dye layer on these sets. Only E4C0 skin is hidden.
        label = labels[(layout >> 8) & 4095]
        assert (dm == 0xeedb) == label.endswith(('_sym_', '_syme_'))
        assert dm != 0xe4c0 or label.endswith('_skin_')
        v = np.frombuffer(cafe, 'u1', n*stride, ov+stream+start*stride).reshape(n, stride).copy()
        for lo, hi in ((0, 12), (16, 24)):
            v[:, lo:hi] = v[:, lo:hi].reshape(n, -1, 4)[:, :, ::-1].reshape(n, -1)
        if fit_mask:
            origin = np.array(struct.unpack_from('>3f', cafe, 80))
            scale, = struct.unpack_from('>f', cafe, ob+88*nb)
            fit_helios_mask(v, origin, scale)
        if stride == 28:
            v = np.pad(v, ((0, 0), (0, 8)))
            stride, fmt = 36, 0x01b36016
        tri = np.frombuffer(cafe, '>u2', size, oi+2*at).astype(int).reshape(-1, 3)-start
        assert tri.min() >= 0 and tri.max() < n
        weights = v[:, [26,27,34,35]]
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
    for i in range(number):
        flags, addr, start, length = struct.unpack_from('>4I', rpx, off+size*i+8)
        if addr == 0x10164400:
            assert flags & 0x8000000
            return zlib.decompress(rpx[start+4:start+length])
    raise ValueError('MH3G Cafe v96 .data missing')


def role(name):
    if name.endswith(('_sym_', '_syme_')):
        return 'dye'
    # Cafe Z uses opaque reflection. GU X _enva_ tests the specular alpha
    # against a cutoff, punching holes through the faceplate and horn bases.
    if name.endswith('_enva_'):
        return 'env_cutout'
    if name.endswith('_env_'):
        return 'env'
    if name.endswith('_skin_'):
        return 'skin'
    return 'cutout' if name.startswith('XfBA') else 'plain'


def templates(inventory, gu):
    """Index all four X suits. Two of the X env descriptors lack a sphere slot."""
    import arcpack, mod, mrl, mrl_build
    mrl.PKG[34] = (gu/'system/app_shader/AppShaderPackage.mfx', 16, 24)
    files, library = {}, []
    for s in inventory['series']:
        for p in s['parts']:
            ref = p['GU_reference']
            key = ref['archive']
            files[key] = (gu/key).read_bytes()
            assert sha256(files[key]).hexdigest() == ref['sha256']
            rows = arcpack.read(files[key])[1]
            names = mod.parse(payload(rows, MOD))['material_names']
            labels = {mrl_build.name_hash(n): n for n in names}
            path, = [n for n, kind, _ in rows if kind == MRL]
            for i, mat in enumerate(mrl.read(payload(rows, MRL))['mats']):
                name = labels[mat['name']]
                kind = role(name)
                slots = {a for a, b, _ in mat['params'] if b == 3}
                if ('tSphereMap' in slots) != (kind == 'env'):
                    continue
                if kind == 'cutout' and not name.startswith('XfBA0__'):
                    continue
                assert (mat['words'][6] >> 21) & 255 == {'dye': 3, 'skin': 2}.get(kind, 0)
                tag = (key, i)
                mrl_build.TEMPLATES[tag] = (key, path, i)
                library.append((kind, tag))
    return files, library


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


def build_part(raw, part, path, files, library):
    import arcpack, mod, mod4u2gu, mrl, mrl_build
    key = part['GU_reference']['archive']
    host = arcpack.read(files[key])[1]
    source = payload(raw, MOD)
    assert sha256(source).hexdigest() == part['source_mod_sha256']
    # Cafe RVL contains the MOD path hash and combined vertex/index buffer size.
    rvl = payload(raw, RVL)
    src_name, = [n for n, k, _ in raw if k == MOD]
    assert struct.unpack('>8I', rvl) == (0x6c7672, 4, 1, 0, MOD, mrl_build.name_hash(src_name),
        struct.unpack_from('>I', source, 24)[0] + 2*struct.unpack_from('>I', source, 16)[0], 0)
    fit_mask = src_name == r'player\mod\m\pl197\m_helm197'
    blob, parsed = model(source, mod, mod4u2gu, fit_mask=fit_mask)
    geom = part['source_geometry']
    assert [b['index'] for b in parsed['bone_list']] == list(dict.fromkeys(
        0 if n == 13 else n for n in geom['bones']))
    assert parsed['material_names'] == geom['materials']
    modes = Counter((x['material'], x['drawMode'], x['numVertices']) for x in parsed['mesh_list']
                    if x['fmt'] == mod4u2gu.GU_FMT and x['visible'])
    assert modes == Counter((mi, 0xe4c0 if dm == '0xe4c0' else 0xefff, n)
                            for dm, _, _, _, n, mi in geom['layout'])
    for mesh in parsed['mesh_list']:
        if mesh['fmt'] == mod4u2gu.EDGE_FMT:
            assert mesh['drawMode'] in (0, 0x20)
    own, = [d for n, k, d in raw if k == TEX and '\\common\\' not in n]
    assert sha256(own).hexdigest() == part['source_texture_sha256']
    bm, alpha = texture(own)
    env_name, env = [(n, d) for n, k, d in raw if k == TEX and '\\env_p' in n][0]
    # Keep the two Cafe reflection maps private. GU supplies character skin.
    textures = {path+'_BM': bm, path+'_BM+A': alpha, path+'_env': texture(env)}
    skin = [(n, d) for n, k, d in host if k == TEX and '_skin_BM' in n]
    textures.update(skin)
    src = payload(raw, MRL)
    nm, nt, _, ot, om = struct.unpack_from('>5I', src, 8)
    src_tex = [src[ot+76*i+12:ot+76*i+76].split(b'\0')[0].decode() for i in range(nt)]
    words = [struct.unpack_from('>15I', src, om+60*i) for i in range(nm)]
    states = {row[1]: row for row in words}
    materials, chosen = [], {}
    for name in geom['materials']:
        kind = role(name)
        row = states.pop(mrl_build.name_hash(name))
        assert row[3:5] == (0x62b2d095, 0xb81390c8)  # BSSolid / DSZTestWrite
        bias = {0x108cf0d4: 0, 0x5342a0e0: 12}[row[5]]
        rs = 'RSMeshBias12' if bias else 'RSMesh'
        # Prefer this part, then the same X suit for an opaque sphere map.
        tag = min((t for r, t in library if r == kind),
                  key=lambda t: (t[0] != key, kind == 'env' and Path(t[0]).parent != Path(key).parent))
        chosen[name] = tag
        alb = 4 if kind == 'skin' else 1
        slots = dict(tAlbedoMap=alb, tSpecularMap=2 if kind in ('env', 'dye') else alb)
        assert src_tex[struct.unpack_from('>I', src, row[13]+28)[0]-1] == (
            skin[0][0] if kind == 'skin' else src_name+'_BM')
        if kind == 'env':
            assert src_tex[struct.unpack_from('>I', src, row[13]+52)[0]-1] == env_name
            slots['tSphereMap'] = 3
        extra = dict(bias=bias)
        if kind == 'dye':
            extra['functions'] = {'FTransparency': 'FTransparency'}
        materials.append((name, tag, slots, (rs,), {}, extra))
    assert not states
    descriptors = mrl_build.build(SimpleNamespace(read=files.__getitem__), materials, list(textures))
    rows = [(n, TEX, d) for n, d in textures.items()] + [(path, MRL, descriptors), (path, MOD, blob)]
    if part['part'] == 0:
        rows.append((path, XFS, payload(host, XFS)))
    packed = arcpack.build(rows)
    result = arcpack.read(packed)[1]
    assert result == rows
    disk = mrl.read(payload(result, MRL))
    assert disk['textures'] == [(TEX, n) for n in textures]
    assert len(disk['mats']) == len(materials)
    for mat, (name, _, slots, _, _, _) in zip(disk['mats'], materials):
        assert mat['name'] == mrl_build.name_hash(name)
        assert {k: v for k, t, v in mat['params'] if t == 3} == slots
        if role(name) == 'env':
            assert [mrl.rec_name(34, v) for k, t, v in mat['params']
                    if k == 'FTransparency' and t == 0] == ['FTransparency']
            flags = mat['words'][7]
            assert not flags & mrl_build.W7_ALPHATEST or (flags >> mrl_build.W7_REF_SHIFT) & 255 == 0
    return packed, dict(model=path, env=env_name, templates=chosen, fitted_visor=fit_mask,
                        vertices=parsed['vertices'], meshes=len(parsed['mesh_list']))


def equipment(s, part, row, archive, model_path):
    gender = {'m': 'male', 'f': 'female'}[s['gender']]
    blade = s['type'] == '剑士'
    sid = s['proposed_id']
    assert SERIES[sid][:2] == (s['gender'], s['type'])
    name, description = chinese_text(sid, part['part'])
    item = dict(id=sid, part=part['part'], slots=part['slots'], skills=part['skills'],
                name=dict(chS=name, eng=part['eng'], default=part['eng']),
                details=dict(chS=description,
                             default='Armor crafted from Goldbeard Ceadeus materials.'),
                forge_recipe=dict(materials=part['materials'], keys=[2, 0, 0, 0]),
                archive={gender: archive}, model={gender: model_path})
    if part['part'] == 0:
        levels = []
        # X armorProcessA00: one sphere each, one additional material at levels 4–6.
        extras = [None, None, 6038, 6040, 6041]
        regular, limit = s['GU_reference_regular_limit']
        for lv, defense in enumerate(s['GU_reference_defense'], 1):
            level = dict(defense=defense, limit=lv > regular)
            if lv < regular+limit:
                mats = [[351 if lv == 1 else 352, 1]]
                if extras[lv-1]:
                    mats.append([extras[lv-1], 1])
                level['upgrade_recipe'] = dict(materials=mats)
            levels.append(level)
        ref = bytes.fromhex(s['GU_reference_row_hex'])
        # v96 0x1000d910[3] and GU equipBaseColorData[3] both contain FF EC 3B.
        assert row[5] == 3
        item.update(sort_id=item['id'], rarity=s['GU_reference_raw_rarity'],
                    price=s['GU_reference_price'], levels=levels, resistances=part['resistances'],
                    male_wearable=gender == 'male', female_wearable=gender == 'female',
                    blade_wearable=blade, gunner_wearable=not blade, symbol_color=ref[113],
                    male_color=[0, 0, row[5]], female_color=[0, 0, row[5]],
                    male_sound=list(ref[120:123]), female_sound=list(ref[123:126]))
    return item


def convert(inventory, gu):
    import arc3u
    w = arc3u.Wua(Path(inventory['wua']))
    data = armor_data(w)
    assert sha256(data).hexdigest() == inventory['cafe_data_sha256']
    files, library = templates(inventory, gu)
    trees = {int(k, 16): v[0] for k, v in inventory['skill_tree_map'].items()}
    records, arcs, audit = [], {}, []
    for s in inventory['series']:
        label = s['gender']+str(s['cafe_model'])
        for p in s['parts']:
            pos = int(p['offset'], 16)
            row = data[pos:pos+24]
            assert row.hex() == p['raw'] and row[2+(s['gender'] == 'f')] == s['cafe_model']
            assert row[5] == 3 and row[13] == p['slots']
            assert list(struct.unpack_from('5b', row, 8)) == p['resistances']
            assert [[trees[k], v] for k, v in struct.iter_unpack('>Bb', row[14:]) if v] == p['skills']
            assert p['materials'] == inventory['recipes_head_to_legs'][p['part']]
            src = p['source']
            raw = [(e['name'], int(e['kind'], 16), arc3u.extract(w, src, e))
                   for e in arc3u.entries(w, src)]
            archive = f"arc\\goldbeard_ceadeus\\armor\\{label}\\{p['slot']}"
            model_path = f"player\\mod\\goldbeard_ceadeus\\{label}_{p['slot']}"
            path = archive.replace('\\', '/')+'.arc'
            arcs[path], meta = build_part(raw, p, model_path, files, library)
            audit.append(dict(id=s['proposed_id'], part=p['part'], archive=path, source=src, **meta))
            records.append(equipment(s, p, row, archive, model_path))
    return records, arcs, audit


def verify(dest, inventory, arcs):
    records = read(dest/MANIFEST)['equipments']
    ids = {(i, p) for i in SERIES for p in range(5)}
    parts = {(r['id'], r['part']): r for r in records}
    assert len(records) == len(parts) == len(arcs) == 20 and set(parts) == ids
    need, refs = Counter(), set()
    for s in inventory['series']:
        sid = s['proposed_id']
        first = parts[sid, 0]
        blade, male = sid < 1438, sid % 2 == 0
        gender = 'male' if male else 'female'
        assert (first['male_wearable'], first['female_wearable']) == (male, not male)
        assert (first['blade_wearable'], first['gunner_wearable']) == (blade, not blade)
        assert (first['rarity'], first['price']) == (8, 11200)
        assert [v['defense'] for v in first['levels']] == s['GU_reference_defense']
        assert [v['limit'] for v in first['levels']] == [False]*4+[True]*2
        totals = Counter()
        for p in s['parts']:
            r = parts[sid, p['part']]
            assert (r['name']['chS'], r['details']['chS']) == chinese_text(sid, p['part'])
            assert r['slots'] == [3, 0, 1, 3, 1][p['part']]
            assert r['skills'] == p['skills'] and first['resistances'] == p['resistances']
            for tree, points in r['skills']:
                totals[tree] += points
            assert r['forge_recipe']['materials'] == p['materials']
            assert set(r['archive']) == set(r['model']) == {gender} and 'model_id' not in r
            path = r['archive'][gender].replace('\\', '/')+'.arc'
            refs.add(path)
            assert (dest/path).read_bytes() == arcs[path]
            for rec in [r['forge_recipe']] + [v['upgrade_recipe'] for v in first['levels'][:-1]]:
                for item, n in rec['materials']:
                    need[item] += n
        assert dict(totals) == {5: 15, 28: 10, (35 if blade else 67): 10, (36 if blade else 46): -10}
    assert refs == set(arcs)
    actual = {e['id'] for key in ('goldbeard_ceadeus', 'ceadeus')
              for e in read(dest/f'table/item/{key}.json')['items']}
    assert {k for k in need if k >= 6000} <= actual
    return need


def seed(save, need):
    """Top up existing stacks in the cloned HCM1 character only."""
    import modsave as ms
    system, sidecar = save/'system', save/'mhgu-sdk-0.json'
    raw = bytearray(system.read_bytes())
    (slot, base), = ms.slots(raw)
    assert slot == 0 and ms.link_of(raw[base:base+ms.SLOT_SIZE]) is None
    custom = read(sidecar)['data']['custom_items']
    reserved = {item['slot'] for item in custom}
    box = base+ms.BOX
    report = {}
    for item, count in need.items():
        if item >= 6000:
            stock = sum(i['count'] for i in custom if i['item_id'] == item)
            assert stock >= count
            assert all(ms.getbits(raw, box, 19*i['slot'], 19) == 0 for i in custom if i['item_id'] == item)
        else:
            owned = [i for i in range(ms.BOX_N) if ms.getbits(raw, box, 19*i, 12) == item]
            stock = sum(ms.getbits(raw, box, 19*i+12, 7) for i in owned)
            if stock < count:
                i, = owned
                assert i not in reserved and count <= 99
                ms.setbits(raw, box, 19*i+12, 7, 99)
                stock = ms.getbits(raw, box, 19*i+12, 7)
            assert stock >= count and ms.getbits(raw, base+ms.OBTAINED, item, 1)
        report[item] = dict(required=count, stock=stock)
    system.write_bytes(raw)
    assert system.read_bytes() == raw
    return report


def build(base, output, inventory, lab):
    sys.path[:0] = [str(lab/'lucent/tools'), str(lab/'vendor/MHGU-Definitive-Edition-main/tools')]
    delta = output.with_name(output.name+'-ArmorOnly.zip')
    assert not output.exists() and not delta.exists()
    test = read(base/'test-manifest.json')
    assert test['version'] == 'Sea-Dragons-HCM1' and test['mods'] == ORDER
    assert {Path(k).name: v for k, v in test['nros'].items()} == inventory['runtime_files']
    for file in (base/'mods').glob('*/romfs/nativeNX/table/equipment/armor/**/*.json'):
        assert all(e['id'] not in SERIES for e in read(file)['equipments']), file
    records, arcs, audit = convert(inventory, base/'data/romfs/nativeNX')
    config, n = re.subn(r'(?m)^SaveLocation\s*=.*$', f"SaveLocation = {(output/'save').as_posix()}",
                        (base/'mhgurecomp.ini').read_text('utf-8-sig'))
    assert n == 1
    output.mkdir(parents=True)
    for file in base.iterdir():
        if file.is_file() and (file.suffix.lower() in ('.exe', '.dll', '.otf', '.list', '.md')
                               or file.name in ('launch.cmd', 'launch.ps1', 'FILES.json',
                                                'hooks.csv', 'load_order.sdk-last.txt')):
            shutil.copy2(file, output/file.name)
    readme = (Path(__file__).resolve().parents[2]/'plugins/em046-02-abyssal-lagiacrus/README.md').read_text('utf8')
    section = readme[readme.index('## 皇海龙 Z 防具测试'):readme.index('### 从 HCM1 装配防具')]
    guide = output/'README.md'
    guide.write_text(guide.read_text('utf8').replace('## 启动与操作', section+'## 启动与操作'), 'utf8')
    for name in ('cache', 'engine_modules'):
        (output/name).mkdir()
    copy_game_data(base, output)
    (output/'mhgurecomp.ini').write_text(config, 'utf8')
    for name in ('cheats', 'save', 'mods'):
        shutil.copytree(base/name, output/name)
    mods = output/'mods'
    dest = mods/ORDER[2]/NATIVE
    info_path = mods/ORDER[2]/'assembly.json'
    info = read(info_path)
    added = set(arcs) | {MANIFEST}
    assert not any((dest/f).exists() for f in added)
    for path, packed in arcs.items():
        (dest/path).parent.mkdir(parents=True, exist_ok=True)
        (dest/path).write_bytes(packed)
    (dest/MANIFEST).parent.mkdir(parents=True, exist_ok=True)
    write(dest/MANIFEST, dict(equipments=records))
    need = verify(dest, inventory, arcs)
    stock = seed(output/'save/save_0', need)
    files = hashes(dest)
    assert {k: v for k, v in files.items() if k not in added} == info['files']
    info.update(files=files, version=output.name, goldbeard_armor=audit)
    write(info_path, info)
    (mods/'load_order.txt').write_text('\n'.join(ORDER)+'\n', 'utf8')
    manifest = hashes(mods)
    expected = {(dest/f).relative_to(mods).as_posix() for f in added}
    assert set(manifest)-set(test['mod_files']) == expected | {'load_order.txt'}
    assert {k for k, v in test['mod_files'].items() if manifest[k] != v} == {ORDER[2]+'/assembly.json'}
    assert {k: v for k, v in manifest.items() if k.endswith('.nro')} == test['nros']
    # The launcher may reverse the order. Do not hash its mutable selection file.
    del manifest['load_order.txt']
    test.update(version=output.name, mod_files=manifest, save_seed_files=hashes(output/'save'),
                goldbeard_armor=dict(series=list(SERIES), stock=stock))
    write(output/'test-manifest.json', test)
    with ZipFile(delta, 'x', ZIP_DEFLATED) as archive:
        for rel in sorted(expected):
            archive.write(mods/rel, 'mods/'+rel)
    with ZipFile(delta) as archive:
        assert len(archive.namelist()) == 21 and archive.testzip() is None
        assert all(sha256(archive.read('mods/'+p)).hexdigest() == manifest[p] for p in expected)
    print(output, delta, len(manifest), 'files, 4 series, 20 armor parts, 2 unchanged NROs')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('base', 'output', 'inventory', 'lab'):
        parser.add_argument('--'+name, type=Path, required=True)
    args = parser.parse_args()
    build(args.base.resolve(), args.output.resolve(), read(args.inventory), args.lab.resolve())
