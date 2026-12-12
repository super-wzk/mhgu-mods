"""FU Indra / Steadfast Shin armor for the existing GU armor registry."""
import hashlib
import json
import struct
import sys
import zlib

import numpy as np

MOD, MRL, TEX = 0x58a15856, 0x2749c8a8, 0x241f5deb
CTC, CCL, XFS = 0x535d969f, 0x26e7ff, 0x66c89ed2
PARTS = ('helm', 'body', 'arm', 'wst', 'leg')
DEFENSE = ((130, 136, 142, 150, 158, 168), (78, 82, 86, 91, 96, 102))
# FU PAC bone ordinal -> GU player joint. Collapse coincident helper roots.
# The arm and head models start at the spine. The two waist plates follow
# thighs 14/17, and FU leg bone 9 is the spine root, not another thigh.
JOINTS = (
    (1, 2, 3, 4, 20, 21, 22, 23, 24, 25),
    (0, 0, 1, 2, 5, 6, 9, 10, 3, 4),
    (1, 2, 5, 6, 7, 8, 9, 10, 11, 12),
    (0, 0, 1, 14, 15, 17, 18),
    (0, 0, 0, 14, 15, 16, 17, 18, 19, 1, 2, 5, 6, 7, 8, 9, 10, 11, 12, 3, 4),
)


def extract(scan, iso, rows):
    disc = scan.pycdlib.PyCdlib()
    disc.open(str(iso))
    try:
        paths = scan._files(disc)
        with disc.open_file_from_iso(iso_path=paths['UMD_DATA.BIN']) as f:
            assert f.read().partition(b'|')[0] == b'ULUS-10391'
        cipher = scan.psp.DataCipher(scan.psp.MHP2G_NA)
        with disc.open_file_from_iso(iso_path=paths['PSP_GAME/USRDIR/DATA.BIN']) as f:
            size = f.seek(0, 2)
            f.seek(0)
            n = int.from_bytes(cipher.decrypt(f.read(4), 0), 'little')
            f.seek(0)
            words = struct.unpack(f'<{512*n}I', cipher.decrypt(f.read(2048*n), 0))
            toc = scan._starts(list(words), size // 2048)
            for row in rows:
                for gender in ('male', 'female'):
                    src = row['assets'][gender]
                    i = src['data_bin_index']
                    start, end = toc[i:i+2]
                    f.seek(start*2048)
                    raw = f.read((end-start)*2048)
                    yield row, gender, src, raw if i in cipher._exceptions else cipher.decrypt(raw, start)
    finally:
        disc.close()


def bind(c, pac, part, body, name):
    pmo, skel, tmh = pac.entries
    skeleton = c.Skeleton.from_bytes(skel)
    notes = []
    textures = c._textures(tmh, notes)
    assert len(textures) == 1 and textures[0].index == 0 and not notes
    groups = c._fu_groups(c.Pmo.from_bytes(pmo), len(skeleton.bones), {0: 0})
    assert {g.material for g in groups} <= {0, 1}
    source = c.Model(name, c.MHFU, skeleton, groups, textures, [])
    keys = JOINTS[part][:source.rig.n]
    native = {b['index']: b for b in body['bone_list']}
    # Retain the same ancestors as the GU per-part skeletons. Keep spine
    # root 1 on legs because FU weights the upper seam to it.
    keep = (keys[1:], keys[1:], keys[1:], keys[1:], keys[2:10])[part]
    remap = {key: i for i, key in enumerate(keep)}
    bones = []
    mirrors = []
    for key in keep:
        if key >= 20:
            b = skeleton.bones[keys.index(key)]
            parent, offset = keys[b.parent], b.position
            mirror = key + (3 if key < 23 else -3) if 25 in keep else key
        else:
            b = native[key]
            parent = body['bone_list'][b['parent']]['index'] if b['parent'] != 255 else None
            mirror = body['bone_list'][b['mirror']]['index']
            offset = b['pos']
        bones.append(type(skeleton.bones[0])(parent=remap.get(parent, -1), position=offset))
        mirrors.append(remap[mirror])
    model = c.Model(name, c.MHFU, c.Skeleton(bones), groups, textures, [])
    ix = np.array([remap.get(key, -1) for key in keys])
    delta = model.rig.bind_joints[ix] - source.rig.bind_joints
    for g in groups:
        sk = g.skin
        assert np.all(ix[sk.joints[sk.weights > 0]] >= 0)
        # Weighted rest-pose correction keeps neck, shoulders and wrists together.
        g.positions[:] += (delta[sk.joints]*sk.weights[:, :, None]).sum(1)
        sk.joints[:] = np.maximum(ix[sk.joints], 0)
    return model, keep, mirrors


def model_bytes(c, model, keys, mirrors, names):
    # Reuse the FU converter's geometry, normal/edge streams and weight recovery.
    data = bytearray(c.intermediate(model))
    ob, og, on, om, ov, oi = struct.unpack_from('<6I', data, 40)
    lut = bytearray([255]*256)
    for i, key in enumerate(keys):
        data[ob+24*i] = key
        data[ob+24*i+2] = mirrors[i]
        lut[key] = i
    data[og-256:og] = lut
    struct.pack_into('<3I', data, 112, 1000, 3000, 1)
    for i, g in enumerate(model.groups):
        struct.pack_into('<I', data, om+48*i+4, i | (g.material << 12) | (255 << 24))
    data[on:om] = b''.join(n.encode().ljust(128, b'\0') for n in names)
    extra = 128*(len(names)-1)
    struct.pack_into('<H', data, 10, len(names))
    struct.pack_into('<3I', data, 52, om+extra, ov+extra, oi+extra)
    normal = bytes(data)
    output = c.preserve_weights(model, normal, c.cv.convert(normal, edges=True))
    check = c.verify(model, normal, output)
    parsed = c.mod.parse(output)
    assert parsed['remap'] == lut and parsed['material_names'] == names
    assert [b['index'] for b in parsed['bone_list']] == list(keys)
    assert all(m['material'] == model.groups[m['group']].material for m in parsed['mesh_list'])
    # GU armor normally shows group 0. Source PMO group numbers are mesh
    # partitions, not visibility toggles. Preserve separate mesh records.
    out = bytearray(output)
    for i, mesh in enumerate(parsed['mesh_list']):
        at = parsed['offsets']['meshes']+48*i+4
        struct.pack_into('<I', out, at, mesh['material'] << 12 | mesh['lod'] << 24)
    old = parsed['offsets']
    drop = (parsed['groups']-1)*32
    del out[old['groups']+32:old['materials']]
    struct.pack_into('<I', out, 32, 1)
    struct.pack_into('<5I', out, 44, *(old[k]-drop for k in ('materials','meshes','vb','ib')), len(out))
    assert c.mod.parse(out)['groups'] == 1
    return bytes(out), {k: check[k] for k in ('vertices','triangles','bind_position_max_error',
                                              'uv_max_error','weight_max_error')}


def get(arc, kind):
    return next(d for _, k, d in arc if k == kind)


def materials(c, model, path, host, skin_host):
    # Only take plain alpha-tested armor and (where the PMO requests its
    # external texture 1) the hunter's skin. No donor armor pixels or dye.
    crc = lambda n: zlib.crc32(n.encode()) ^ 0xffffffff
    names, records, blocks, images = [], [], [], []
    own = c.tex.encode_gu(model.textures[0].rgba, 'rgba8')
    assert np.array_equal(c.tex.decode_gu(c.tex.parse(own)), model.textures[0].rgba)
    count = 1 + max(g.material for g in model.groups)
    om = 28+76*count
    off = (om+60*count+15) & ~15
    for i, arc in enumerate((host, skin_host)[:count]):
        original = c.mod.parse(get(arc, MOD))['material_names']
        role = next(n for n in original if ('_skin' in n if i else
                    n.startswith('XfBA0') and not any(x in n for x in ('sym','skin','env'))))
        name = role.split('_m00_')[0]+'_m00_'+model.name+('_skin_' if i else '_')
        names.append(name)
        d = get(arc, MRL)
        nm, nt, pkg, ot, base = struct.unpack_from('<5I', d, 8)
        mats = [list(struct.unpack_from('<15I', d, base+60*j)) for j in range(nm)]
        w = next(r for r in mats if r[1] == crc(role))
        buf = bytearray(d[w[13]:w[13]+w[2]])
        slots = [j+4 for j in range(0, 12*(w[6]&4095), 12) if buf[j]&15 == 3]
        ids = {struct.unpack_from('<I', buf, j)[0] for j in slots}
        idx, = ids
        assert 1 <= idx <= nt and w[14] == 0
        at = ot+76*(idx-1)+12
        key = d[at:at+64].split(b'\0')[0].decode()
        if i:
            assert key.endswith('_skin_BM')
            images.append((key, TEX, next(b for n,k,b in arc if n == key and k == TEX)))
        else:
            images.append((path+'_BM', TEX, own))
        for j in slots:
            struct.pack_into('<I', buf, j, i+1)
        w[1], w[13] = crc(name), off
        records.append(struct.pack('<15I', *w))
        blocks.append(buf)
        off += len(buf)
    mrl = struct.pack('<4s6I', b'MRL\0', 34, count, count, pkg, 28, om)
    mrl += b''.join(struct.pack('<3I64s', TEX, 0, 0, n.encode()) for n,_,_ in images)
    mrl += b''.join(records)
    mrl += bytes(-len(mrl)%16)+b''.join(blocks)
    return names, images+[(path, MRL, mrl)]


def helmet(host, path, keys):
    # GU 534 provides a closed helmet display mask and one three-node
    # strand for each sex. FU's female ornaments have two mirrored strands.
    result = [(path, XFS, get(host, XFS))]
    count = sum(k >= 20 for k in keys)
    if not count:
        return result
    d = get(host, CTC)
    chains, nodes = struct.unpack_from('<II', d, 16)
    assert len(d) == 60+80*chains+96*nodes and count in (3, 6)
    assert struct.unpack_from('<I', d, 60)[0] == 3
    first = 60+80*chains
    out = bytearray(d[:60]+d[60:140]*(count//3))
    struct.pack_into('<II', out, 16, count//3, count)
    for i in range(count):
        start = first+96*(i%3)
        node = bytearray(d[start:start+96])
        assert struct.unpack_from('<H', node)[0] == 20+i%3
        struct.pack_into('<H', node, 0, 20+i)
        out += node
    return result+[(path, CTC, bytes(out)), (path, CCL, get(host, CCL))]


def record(r):
    series, part = r['series_suggested'], r['part']
    gun = series-1432
    assert gun in (0, 1) and PARTS[part] == r['slot']
    assert r['slots'] == (1, 1, 2, 3, 2)[part]
    label = ('头盔','胸甲','腕甲','腰甲','护腿')[part]
    value = dict(id=series, part=part, name=r['name'].replace('·', ' ')+'【'+label+'】',
                 details='以砦蟹素材制成的'+('剑士','射手')[gun]+'防具。',
                 archive={}, model={}, slots=r['slots'],
                 skills=[[s['gu_tree'],s['points']] for s in r['skills']],
                 forge_recipe=dict(materials=[[v['gu_suggested'],v['qty']] for v in r['recipe']],
                                   keys=[2,0,0,0]))
    if not part:
        levels = []
        for lv, defense in enumerate(DEFENSE[gun], 1):
            level = dict(defense=defense, limit=lv>4)
            if lv < 6:
                recipe = [[351 if lv == 1 else 352, 1]]
                if lv >= 3:
                    recipe.append([[6008,2],[6012,2],[6015,1]][lv-3])
                level['upgrade_recipe'] = dict(materials=recipe)
            levels.append(level)
        value.update(sort_id=series, rarity=9, price=12980, levels=levels,
                     blade_wearable=not gun, gunner_wearable=bool(gun),
                     male_wearable=True, female_wearable=True,
                     resistances=[r['fu_resist_raw'][i] for i in (0,1,2,4,3)])
    return value


def assemble(overlay, root, romfs, iso, survey):
    sys.path.insert(0, str(root/'port-lab/fortress/weapons'))
    import convert_models as c
    import scan

    rows = json.loads(overlay.read(survey).decode('utf8'))['equipment']
    records = {(r['series_suggested'], r['part']): record(r) for r in rows}
    assert len(rows) == len(records) == 10
    cache, audit = {}, []

    def host(sex, slot, number):
        file = romfs/f'arc/player/com/{sex}/{number:03}/{slot}.arc'
        if file not in cache:
            cache[file] = overlay.arcpack.read(overlay.read(file))[1]
        return cache[file]

    for r, gender, src, raw in extract(scan, iso, rows):
        series, part, slot = r['series_suggested'], r['part'], r['slot']
        item = records[series, part]
        sex = gender[0]
        pac = c.Pac.from_bytes(raw)
        assert hashlib.sha256(pac.entries[0]).hexdigest() == src['pmo_sha256']
        name = f'{sex}_{slot}_{series}'
        path = f'player\\mod\\shen\\{name}'
        arc = f'arc\\shen\\armor\\{sex}{series}\\{slot}'
        body = c.mod.parse(get(host(sex, 'body', 533), MOD))
        model, keys, mirrors = bind(c, pac, part, body, name)
        assert len(model.groups) == src['groups']
        template = 10 if part == 2 else 7 if part == 3 and sex == 'f' else 64
        donor = host(sex, slot, template)
        skin = host(sex, slot, 533) if any(g.material == 1 for g in model.groups) else None
        names, result = materials(c, model, path, donor, skin)
        blob, errors = model_bytes(c, model, keys, mirrors, names)
        result.append((path, MOD, blob))
        if part == 0:
            result.extend(helmet(host(sex, slot, 534), path, keys))
            if 20 in keys:
                item.setdefault('chain', {})[gender] = path
        rel = arc.replace('\\','/')+'.arc'
        overlay.arc(rel, result)
        assert overlay.arcpack.read((overlay.romfs/rel).read_bytes())[1] == result
        item['archive'][gender], item['model'][gender] = arc, path
        audit.append(dict(series=series, part=part, gender=gender, file=rel,
                          pac_sha256=hashlib.sha256(raw).hexdigest(), joints=keys,
                          template=template, **src, **errors))
    overlay.json('table/equipment/armor/shen-gaoren.json', dict(equipments=list(records.values())))
    return audit
