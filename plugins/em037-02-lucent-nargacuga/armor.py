"""Port the two MH3U armor series via the SDK's armor directory manifest."""
import struct
import sys
import zlib
from types import SimpleNamespace

import numpy as np

MOD, MRL, TEX = 0x58a15856, 0x2749c8a8, 0x241f5deb
CTC, CCL, XFS = 0x535d969f, 0x26e7ff, 0x66c89ed2
PARTS = ('helm', 'body', 'arm', 'wst', 'leg')
# Cafe v96 .data offsets, head first. The gunner row follows the blade row.
OFFSETS = (0x25f04, 0x1d36c, 0x1f694, 0x218fc, 0x23bf4)
TREES = {0x70: 94, 0x60: 136, 0x33: 35, 0x39: 67, 0x74: 189, 0x5f: 135}
# Ghostly Quartz comes from Hallowed Jhen. Use GU Purecrystal until its port.
QUARTZ = 333
RECIPES = (
    [(6003, 3), (6001, 3), (6005, 1), (QUARTZ, 2)],
    [(6000, 4), (6002, 4), (6001, 3), (1135, 2)],
    [(6001, 6), (6004, 4), (6002, 4), (333, 4)],
    [(6000, 3), (6003, 3), (1124, 2), (1106, 1)],
    [(6000, 2), (6004, 4), (6005, 1), (402, 5)],
)
DEFENSE = ((128, 134, 140, 148, 156, 166), (76, 80, 84, 89, 94, 100))
# GU armor descriptions use three lines. Rows follow PARTS for each series.
ARMOR_DETAILS = (
    (  # 月光
        '在月光映照下\r\n泛着白银色泽的毛皮极为美丽。',
        '能完美融入漆黑的夜色之中，\r\n令猎物毫无察觉。',
        '配备着连月光都能斩断的\r\n锋利刀刃。',
        '轻盈而富有韧性，\r\n丝毫不会妨碍穿戴者的动作。',
        '能将脚步声彻底消弭，\r\n悄无声息地逼近猎物。',
    ),
    (  # 白影
        '赋予猎人即便在暗夜中也能\r\n精准锁定猎物的锐利目光。',
        '身形宛如迷雾般消散，\r\n可轻松闪避一切攻势。',
        '能够稳固双臂，\r\n实现毫无偏差的精密射击。',
        '宛如披着月夜薄雾一般，\r\n散发着梦幻般的气息。',
        '以疾风般轻快的步伐\r\n纵横驰骋于战场之上。',
    ),
)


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
        weights = v[:, [26,27] if stride == 28 else [26,27,34,35]]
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


def role(name, part):
    return name.split(part, 1)[1][3:].replace('_syma_', '_sym_')


def head_chain(data, count):
    # GU Narga X has a second hair strand on female helmets. Cafe only
    # supplies the first chain. Keep its matching bones and terminal record.
    chains, nodes = struct.unpack_from('<II', data, 16)
    assert chains in (1, 2) and nodes == count+2*(chains-1)
    assert len(data) == 60+80*chains+96*nodes
    start = 60+80*chains
    result = bytearray(data[:140]+data[start:start+96*count])
    struct.pack_into('<II', result, 16, 1, count)
    assert [struct.unpack_from('<I', result, 140+i*96)[0] & 0xffff
            for i in range(count)] == list(range(20, 20+count))
    return bytes(result)


def build_part(raw, host, part, path, mod, converter, material, tex):
    def get(rows, kind):
        return next(data for _, k, data in rows if k == kind)

    blob, parsed = model(get(raw, MOD), mod, converter)
    donor = mod.parse(get(host, MOD))
    # Rebind GU shader descriptors by function, never by array order.
    # Retain the Cafe mesh names, geometry, UVs, dye masks and skin weights.
    by_role = {role(n, part): n for n in parsed['material_names']}
    crc = lambda name: zlib.crc32(name.encode()) ^ 0xffffffff
    hashes = {crc(n): crc(by_role[role(n, part)]) for n in donor['material_names']}
    mrl = bytearray(get(host, MRL))
    nmat, ntex, _, ot, om = struct.unpack_from('<5I', mrl, 8)
    assert nmat == len(by_role) == len(hashes)
    for i in range(nmat):
        at = om+60*i+4
        struct.pack_into('<I', mrl, at, hashes.pop(struct.unpack_from('<I', mrl, at)[0]))
    own, = [d for n, k, d in raw if k == TEX and '\\common\\' not in n]
    base, image = material.texture(SimpleNamespace(read_bytes=lambda: own))
    assert own[13] == 12
    # Preserve original BC3 blocks at full resolution. Generate lower mips
    # with the GU texture tool and derive the separate specular mask.
    full = bytearray(tex.encode_gu(image, 'bc3'))
    top = lambda b: 20+4*(b[8] & 63)
    full[top(full):top(full)+len(base)-top(base)] = base[top(base):]
    assert np.array_equal(tex.decode_gu(tex.parse(full)), image)
    textures = {n: d for n, k, d in host if k == TEX and '\\common\\' in n}
    output = []
    for i in range(ntex):
        at = ot+76*i+12
        key = mrl[at:at+64].split(b'\0')[0].decode()
        if key in textures:
            data = textures[key]
        else:
            assert key.endswith(('_BM', '_BM+A'))
            mask = key.endswith('+A')
            key = path+('_BM+A' if mask else '_BM')
            mrl[at:at+64] = key.encode().ljust(64, b'\0')
            data = tex.encode_gu(image[:, :, 3:4].repeat(4, axis=2), 'bc4') if mask else bytes(full)
        output.append((key, TEX, data))
    output.extend([(path, MRL, bytes(mrl)), (path, MOD, blob)])
    if part == 'helm':
        extra = [b['index'] for b in parsed['bone_list'] if b['index'] >= 20]
        assert extra == list(range(20, 20+len(extra)))
        output.extend([(path, CTC, head_chain(get(host, CTC), len(extra))),
                       (path, CCL, get(host, CCL)), (path, XFS, get(host, XFS))])
    return output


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


def assemble(a, arcpack):
    lab = a.args.source_repo/'port-lab'
    sys.path[:0] = [str(lab/'lucent/tools'), str(lab/'vendor/MHGU-Definitive-Edition-main/tools')]
    import arc3u
    import material3u
    import mod
    import mod4u2gu
    import tex

    w = arc3u.Wua()
    data = armor_data(w)
    root = '0005000010104d00_v96/content/nativeCafe/arc/player/mod'
    records, audit = [], []
    for g, title in enumerate(('月光', '白影')):
        model_no = 143+g
        series = 1430+g
        levels = []
        for lv, defense in enumerate(DEFENSE[g], 1):
            level = dict(defense=defense, limit=lv > 4)
            if lv < 6:
                # GU metal-rath armor sphere progression, with Lucent parts
                # instead of a material category that does not include Lucent.
                materials = [(351 if lv == 1 else 352, 1)]
                if lv >= 3:
                    materials.append(((6000, 6001, 6002)[lv-3], (2, 2, 1)[lv-3]))
                level['upgrade_recipe'] = dict(materials=materials)
            levels.append(level)
        for part, slot in enumerate(PARTS):
            off = OFFSETS[part]+24*g
            row = data[off:off+24]
            assert row[2] == row[3] == model_no and row[7] == 9 and row[5] == 13
            skills = [(TREES[k], v) for k, v in struct.iter_unpack('>Bb', row[14:]) if v]
            name = title+'【'+('额当', '帷子', '手甲', '带', '具足')[part]+'】'
            armor = dict(id=series, part=part, name=name, slots=row[13], skills=skills,
                         details='使用月迅龙素材打造而成。\r\n'+ARMOR_DETAILS[g][part],
                         archive={}, model={}, forge_recipe=dict(materials=RECIPES[part], keys=[2,0,0,0]))
            if part == 0:
                # The SDK writes raw GU rarity directly to the series (+115).
                # Dye 101 is GU's nearest swatch to Cafe palette 13 (8c2015).
                armor.update(sort_id=series, rarity=row[7], price=12760, levels=levels,
                             blade_wearable=not g, gunner_wearable=bool(g),
                             male_wearable=True, female_wearable=True,
                             resistances=list(struct.unpack_from('5b', row, 8)),
                             symbol_color=1, male_color=[0,0,101], female_color=[0,0,101],
                             chain={})
            for sex, gender in [('m','male'), ('f','female')]:
                src = f'{root}/{sex}/pl{model_no}/{sex}_{slot}{model_no}.arc'
                raw = [(e['name'], int(e['kind'],16), arc3u.extract(w, src, e))
                       for e in arc3u.entries(w, src)]
                hostfile = a.args.romfs/f'arc/player/com/{sex}/{533+g}/{slot}.arc'
                host = arcpack.read(a.source(hostfile))[1]
                path = f'player\\mod\\lucent\\{sex}_{slot}{model_no}'
                arc = f'arc\\lucent\\armor\\{sex}{model_no}\\{slot}'
                result = build_part(raw, host, slot, path, mod, mod4u2gu, material3u, tex)
                packed = arcpack.build(result)
                assert arcpack.read(packed)[1] == result
                a.emit(arc.replace('\\','/')+'.arc', packed, src)
                armor['model'][gender] = path
                armor['archive'][gender] = arc
                if part == 0:
                    armor['chain'][gender] = path
                audit.append(dict(source=src, template=str(hostfile), model=path))
            records.append(armor)
    a.json('table/equipment/armor/lucent.json', dict(equipments=records))
    a.audit['armor'] = audit
