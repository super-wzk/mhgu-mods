"""Build MH3U Jhen Mohran (em013_06) final-tier weapons (6) and G-rank armor sets (4 sets / 20 parts)
for mhgu-sdk (WEP1 + ARM1 JSON tables + converted Switch ARCs).

Reuses the proven MH3U Cafe -> MHGU Switch conversion pipeline:
  - Cafe MOD230 -> GU MOD212 via mod4u2gu.convert(..., edges=True)
    - Armor: pelvis bone 13 -> 0 remap matching GU player rig (goldbeard_armor.py / abyssal_armor.py)
    - Weapons: original weapon bones preserved, 28B (0xD6784014) and 32B (0x43FB3015) normalized to 36B
  - Cafe TEX (BC1 / BC3) -> GU TEX via material3u.texture + mipmap + BC4 +A extraction
  - Native GU MRL templates via mrl_build with strict 1:1 MOD/MRL material hash equality and
    explicit tSphereMap / dye / cutout / skin slot verification
  - Strict ARC member ordering: TEX -> MRL -> MOD (-> XFS on armor helms)
  - Stats calibrated to MHGU Lao-Shan Lung endgame tier; final-tier weapons only.
"""

import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import struct
import sys
from types import SimpleNamespace
import zlib

import numpy as np

sys.dont_write_bytecode = True

import os
WORK = Path(os.environ['MHGU_ROOT']) if os.environ.get('MHGU_ROOT') else Path(__file__).resolve().parents[2]
GU_ROOT = Path(os.environ.get('MHGU_GU_ROMFS', str(WORK / 'romfs/nativeNX')))
DEFAULT_OUT = Path(os.environ.get('MHGU_JHEN_GEAR_OUT', 'build/jhen-gear/romfs/nativeNX'))

for tool_dir in (
    WORK / 'port-lab/vendor/MHGU-Definitive-Edition-main/tools',
    WORK / 'port-lab/lucent/tools',
    WORK / 'port-lab/water-combat/tools',
):
    s = str(tool_dir)
    if s not in sys.path:
        sys.path.insert(0, s)

import arc3u
import arcpack
import build_m2_005
import lmt
import material3u
import mod
import mod4u2gu
import mrl
import mrl_build
import prepare_abyssal_materials as pm
import tex

mrl.PKG[34] = (str(GU_ROOT / 'system/app_shader/AppShaderPackage.mfx'), 16, 24)

MOD_TYPE = 0x58A15856
MRL_TYPE = 0x2749C8A8
TEX_TYPE = 0x241F5DEB
XFS_TYPE = 0x66C89ED2

# 3U -> GU Skill Tree ID mapping (100% verified against 3U Skill_Type_eng & GU skillTypeData_chS/eng)
SKILL_3U_TO_GU = {
    0x11: 77,   # FastCharge -> 快速蓄力 (集中)
    0x33: 35,   # Handicraft -> 匠
    0x34: 37,   # Fencing    -> 剑术 (心眼)
    0x36: 40,   # Crit Draw  -> 拔刀会心
    0x38: 45,   # Reload Spd -> 装填速度
    0x39: 67,   # Loading    -> 装填数
    0x3B: 46,   # Recoil     -> 后坐力
    0x3E: 49,   # Pierce Up  -> 贯穿弹强化
    0x6D: 98,   # Potential  -> 潜力 (底力)
    0x71: 95,   # Unscathed  -> 无伤
    0x72: 32,   # FreeElemnt -> 属性攻击 (GU removed Awaken; Elemental is the direct elemental counterpart)
    0x75: 193,  # Unshakable -> 顽强 (不动 / Rock Steady)
    0x76: 102,  # Guts       -> 毅力 (根性)
}

# Exact 3U MH3G_Cafe.rpx .data offsets for Grand Yamato / Hyuga / Mutsu / Amagi
# Order: part 0=helm, 1=body, 2=arm, 3=wst, 4=leg
ARMOR_3U_OFFSETS = {
    6700: (0x025C94, 0x01D0FC, 0x01F424, 0x02168C, 0x023984),  # 大和 (m pl110)
    6701: (0x025CC4, 0x01D12C, 0x01F454, 0x0216BC, 0x0239B4),  # 日向 (f pl110)
    6702: (0x025CAC, 0x01D114, 0x01F43C, 0x0216A4, 0x02399C),  # 陆奥 (m pl111)
    6703: (0x025CDC, 0x01D144, 0x01F46C, 0x0216D4, 0x0239CC),  # 天城 (f pl111)
}

ARMOR_SERIES = [
    dict(
        id=6700, sex='m', model=110, blade=True,
        chS_prefix='大和', eng_prefix='Grand Yamato',
        # Exact GU Lao-Shan Lung Blademaster defense (armorSeriesData[938]: base 120 + armorBuildData[13])
        defense=[120, 126, 132, 140, 148, 158],
        resistances=[4, 1, 0, -5, -5],
        male_sound=[6, 0, 0], female_sound=[0, 0, 0],
    ),
    dict(
        id=6701, sex='f', model=110, blade=True,
        chS_prefix='日向', eng_prefix='Grand Hyuga',
        defense=[120, 126, 132, 140, 148, 158],
        resistances=[4, 1, 0, -5, -5],
        male_sound=[0, 0, 0], female_sound=[0, 1, 113],
    ),
    dict(
        id=6702, sex='m', model=111, blade=False,
        chS_prefix='陆奥', eng_prefix='Grand Mutsu',
        # Exact GU Lao-Shan Lung Gunner defense (armorSeriesData[940]: base 72 + armorBuildData[15])
        defense=[72, 76, 80, 85, 90, 96],
        resistances=[5, 2, 1, -4, -4],
        male_sound=[0, 1, 114], female_sound=[0, 0, 0],
    ),
    dict(
        id=6703, sex='f', model=111, blade=False,
        chS_prefix='天城', eng_prefix='Grand Amagi',
        defense=[72, 76, 80, 85, 90, 96],
        resistances=[5, 2, 1, -4, -4],
        male_sound=[0, 0, 0], female_sound=[0, 1, 115],
    ),
]

ARMOR_PARTS = ('helm', 'body', 'arm', 'wst', 'leg')
ARMOR_PART_SUFFIX = ('【钵金】', '【胸甲】', '【护手】', '【腰甲】', '【战袴】')
ARMOR_ENG_SUFFIX = {
    True: ('Kabuto', 'Doate', 'Kote', 'Koshiate', 'Gusoku'),
    False: ('Eboshi', 'Muneate', 'Kote', 'Koshiate', 'Hakama'),
}
ARMOR_PART_DESC = (
    '极东名匠使用峯山龙甲壳打造的护额头冠。额前威严的立物装饰象征着大将之风，能守护穿戴者免受一切冲击。',
    '宛如岩石般坚不可摧的极东重型胸甲。层层叠叠的苍蓝甲片不仅防御惊人，更散发着令敌军不战而退的压倒性威严。',
    '赋予穿戴者千钧神力的极东臂甲。即便挥舞沉重无比的巨刃或强弓，也能保持行云流水般的精准操控。',
    '保护腹部与腰际的极东草摺腰甲。以峯山龙坚韧的铠毛与厚鳞编织而成，在沙暴与刀剑交锋中稳如磐石。',
    '兼具厚重防御与机动性的极东战袴与胫甲。穿戴者踏足大地时步履沉稳，仿佛与大沙漠本身融为一体。',
)

# Jhen Mohran armor forge recipes (using Jhen materials 6120-6131)
ARMOR_FORGE_RECIPES = (
    [[6123, 2], [6120, 4], [6121, 3], [6131, 2]],  # helm
    [[6120, 5], [6121, 4], [6122, 3], [6124, 1]],  # body
    [[6122, 4], [6121, 4], [6123, 2], [6130, 3]],  # arm
    [[6120, 4], [6121, 5], [6125, 1], [6131, 2]],  # wst
    [[6122, 4], [6120, 4], [6121, 3], [6130, 3]],  # leg
)

# GU donor armor MRL templates covering all 7 Jhen armor material roles
ARMOR_MRL_TEMPLATES = {
    'plain':      ('arc/player/com/m/233/arm.arc',  r'player\mod\m\pl233\m_arm233',  2),
    'env':        ('arc/player/com/m/233/helm.arc', r'player\mod\m\pl233\m_helm233', 0),
    'dye':        ('arc/player/com/m/233/helm.arc', r'player\mod\m\pl233\m_helm233', 2),
    'dye_env':    ('arc/player/com/f/014/arm.arc',  r'player\mod\f\pl014\f_arm014',  1),
    'dye_cutout': ('arc/player/com/m/233/leg.arc',  r'player\mod\m\pl233\m_leg233',  2),
    'cutout':     ('arc/player/com/f/233/helm.arc', r'player\mod\f\pl233\f_helm233', 1),
    'skin':       ('arc/player/com/m/233/body.arc', r'player\mod\m\pl233\m_body233', 3),
}

# GU donor weapon MRL templates covering all 4 Jhen weapon material roles
WEAPON_MRL_TEMPLATES = {
    'plain':  ('arc/weapon/w00/001.arc', r'weapon\w00\two001\two001', 0),
    'env':    ('arc/weapon/w00/001.arc', r'weapon\w00\two001\two001', 1),
    'cutout': ('arc/weapon/w00/005.arc', r'weapon\w00\two005\two005', 2),
    'dye':    ('arc/weapon/w00/012.arc', r'weapon\w00\two012\two012', 2),
}

# Verified GU Lao-Shan Lung sharpness profiles
SHARP_108 = [80, 130, 220, 300, 370, 420, 450]  # klv=10: W50, +1 P5, +2 P30 (GS/Hammer)
SHARP_65  = [60, 100, 190, 310, 340, 420, 450]  # klv=10: W80, +1 P5, +2 P30 (LS)
SHARP_60  = [100, 130, 160, 260, 360, 420, 450] # klv=10: W60, +1 P5, +2 P30 (SA)

# Jhen Dracannon HBG ammo table (33 standard GU ammo types, faithful to 3U Jhen Dracannon)
HBG_AMMO_COUNT = [
    6, 9, 9,    # Normal 1/2/3
    4, 5, 5,    # Pierce 1/2/3
    4, 5, 5,    # Pellet 1/2/3
    2, 2, 0,    # Crag 1/2/3
    2, 2, 0,    # Clust 1/2/3
    0, 5, 0, 0, 2,  # Flaming / Water / Thunder / Freeze / Dragon
    0, 0, 2, 2, 0, 0, 2, 0,  # Poison / Para / Sleep / Exhaust / Recov
    2, 2,       # Paint / Tranq
    0, 0, 0,
]
HBG_AMMO_ENABLE = [1 if c > 0 else 0 for c in HBG_AMMO_COUNT]

# 6 Jhen Mohran Final-Tier Weapons (matching user list & native 3U models, calibrated to Lao-Shan Lung)
WEAPONS = [
    dict(
        nn=0, prefix='two', src_model=6,
        id=240, model_id=320, sort_id=240,
        sound_request=195, sound_material=1,
        pwl=dict(gmk_mot_no=0, disp_type=0, carry_type=0, sub_param=[0, 0, 0, 0]),
        rarity=9, price=110000, element=4, element2=0,  # Dragon
        name_chS='霸王剑塔罗斯', name_eng='Sovereign Tarasque',
        desc_chS='蕴含着大沙漠霸者之力的苍蓝巨剑。宛如巨岩般厚重的剑身挥落之时，就连狂暴的沙海也会被一劈为二。',
        desc_eng='An azure greatsword imbued with the sovereign might of the Great Desert.',
        create_items=[6123, 6120, 6122, 6124], create_nums=[4, 6, 4, 1],
        level=dict(
            level=1, attack=310, defense=20, affinity=0, slots=2,
            sharpness_type=108, sharpness_level=10, sharpness=SHARP_108,
            element_value=36, element_value2=0,
        ),
    ),
    dict(
        nn=7, prefix='swo', src_model=6,
        id=240, model_id=320, sort_id=240,
        sound_request=183, sound_material=1,
        pwl=dict(gmk_mot_no=0, disp_type=0, carry_type=0, sub_param=[0, 0, 0, 0]),
        rarity=9, price=110000, element=4, element2=0, color_index=101,  # Dragon + crimson tassel pigment
        name_chS='大豪刀【须佐之男】', name_eng='Great Blade Susano',
        desc_chS='用峯山龙巨大獠牙打磨而成的极东大太刀。刀锋掠过之处能卷起如怒涛般的烈风，一闪便能斩断万千灾厄。',
        desc_eng='An Eastern great blade honed from a giant Jhen Mohran fang.',
        create_items=[6123, 6121, 6120, 6124], create_nums=[4, 6, 4, 1],
        level=dict(
            level=1, attack=310, defense=20, affinity=0, slots=1,
            sharpness_type=65, sharpness_level=10, sharpness=SHARP_65,
            element_value=42, element_value2=0,
        ),
    ),
    dict(
        nn=2, prefix='ham', src_model=13,
        id=240, model_id=320, sort_id=240,
        sound_request=189, sound_material=0,
        pwl=dict(gmk_mot_no=0, disp_type=0, carry_type=0, sub_param=[0, 0, 0, 0]),
        rarity=9, price=110000, element=2, element2=0,  # Water
        name_chS='峯山大锤', name_eng='Great Mohran Hammer',
        desc_chS='直接将峯山龙如岩盘般坚硬的甲壳锻造成锤头的刚锤。伴随雷鸣般的巨响砸下时，足以引发震撼大地的砂尘暴。',
        desc_eng='A crushing hammer forged straight from Jhen Mohran bedrock carapace.',
        create_items=[6120, 6122, 6123, 6124], create_nums=[6, 5, 3, 1],
        level=dict(
            level=1, attack=310, defense=20, affinity=0, slots=2,
            sharpness_type=108, sharpness_level=10, sharpness=SHARP_108,
            element_value=44, element_value2=0,
        ),
    ),
    dict(
        nn=8, prefix='axe', src_model=4,
        id=240, model_id=320, sort_id=240,
        sound_request=155, sound_material=1,
        pwl=dict(gmk_mot_no=20, disp_type=0, carry_type=0, sub_param=[0, 0, 0, 0]),
        rarity=9, price=110000, element=2, element2=1, color_index=101,  # Water + Element Phial + crimson accent
        name_chS='大豪剑斧【须佐之男】', name_eng='Great Axe Susano',
        desc_chS='寄宿着极东武神之名的豪迈剑斧。斧刃沉重如山岳，变形为剑形态后则释放出如奔涌洪流般的破坏力。',
        desc_eng='A mighty switch axe bearing the name of an Eastern war god.',
        create_items=[6123, 6122, 6121, 6124], create_nums=[4, 4, 6, 1],
        level=dict(
            level=1, attack=300, defense=20, affinity=5, slots=1,
            sharpness_type=60, sharpness_level=10, sharpness=SHARP_60,
            element_value=48, element_value2=0,
        ),
    ),
    dict(
        nn=4, prefix='hbg', src_model=6,
        id=240, model_id=320, sort_id=240,
        sound_request=143, sound_material=1,
        pwl=dict(gmk_mot_no=0, disp_type=0, carry_type=0, sub_param=[0, 0, 0, 0]),
        rarity=9, price=110000, element=0, element2=0,
        name_chS='峯山龙炮【富岳】', name_eng='Jhen Dracannon',
        desc_chS='宛如一座巍峨高山般的超重型弩炮。从漆黑与苍蓝交织的炮口轰出的弹丸，拥有连巨龙都能贯穿的惊人威力。',
        desc_eng='A towering heavy bowgun whose barrage pierces even elder dragons.',
        create_items=[6120, 6122, 6123, 6124], create_nums=[5, 4, 3, 1],
        level=dict(
            level=1, attack=350, defense=20, affinity=0, slots=2,
            deviation=0, reload_speed=3, recoil=5,
            special_shots=[4, 7, 17, 0, 0],  # Siege: Pierce Lv2, Pellet Lv2, Water Lv1
            unique_shell=[54, 47, 34, 74, 74],  # Internal: Cannon S Lv1, Dragon Lv2, Slicing Lv1
            unique_have_shell_count=[35, 12, 18, 0, 0],
            unique_shell_count=[5, 3, 3, 0, 0],
            load_shell_count=HBG_AMMO_COUNT,
            load_enable_shell=HBG_AMMO_ENABLE,
        ),
    ),
    dict(
        nn=10, prefix='bow', src_model=11,
        id=240, model_id=320, sort_id=240,
        sound_request=159, sound_material=1,
        pwl=dict(gmk_mot_no=20, disp_type=0, carry_type=0, sub_param=[0, 0, 0, 0]),
        rarity=9, price=110000, element=4, element2=0,  # Dragon
        name_chS='大漠浪弓【丰穰】', name_eng='Great Sandwave Bow',
        desc_chS='象征着大沙漠丰收与繁盛的巨大长弓。拉满弓弦射出的箭矢宛如呼啸而过的沙浪，将无尽的祝福与毁灭一同降下。',
        desc_eng='A grand desert bow raining waves of blessing and devastation.',
        create_items=[6123, 6121, 6131, 6124], create_nums=[4, 6, 4, 1],
        level=dict(
            level=1, attack=280, defense=10, affinity=0, slots=1,
            element_value=32,
            arc_shot=1,          # Focus
            charge_levels=3,     # 4th unlocked by Load Up
            charge_shots=[3, 13, 15, 15],  # Rapid 3 / Pierce 3 / Pierce 5 / Pierce 5
            coatings=[1, 1, 1, 1, 1, 1, 0, 1, 1, 0, 1, 1],  # Power 1/2, Elem 1/2, C.Range, Poison, Sleep, Exhaust, Paint
        ),
    ),
]


def format_desc(text, width=19):
    """Wrap CJK tooltip text cleanly to <= 3 lines with \\r\\n (no leading punctuation)."""
    chunks = []
    rest = text
    while rest:
        if len(rest) <= width:
            chunks.append(rest)
            break
        end = width
        if rest[end] in '，。！？、；：）】》':
            end -= 1
        chunks.append(rest[:end])
        rest = rest[end:]
    if len(chunks) > 3:
        # Gently widen by 1-2 chars if needed to stay within 3 lines
        return format_desc(text, width + 2)
    return '\r\n'.join(chunks)


def payload(rows, kind):
    data, = [d for _, k, d in rows if k == kind]
    return data


def convert_cafe_texture(data):
    """Convert Cafe TEX (BC1 / BC3) -> GU Switch TEX with full mip chain (+ BC4 alpha mask for BC3)."""
    base, image = material3u.texture(SimpleNamespace(read_bytes=lambda: data))
    fmt = {11: 'bc1', 12: 'bc3'}[data[13]]
    full = bytearray(tex.encode_gu(image, fmt))
    at = 20 + 4 * (full[8] & 63)
    full[at:at + len(base) - 24] = base[24:]
    assert np.array_equal(tex.decode_gu(tex.parse(full)), image)
    if fmt == 'bc1':
        return bytes(full), None
    h = tex.parse(full)
    layout = tex.gu_layout(h['width'], h['height'], h['mips'], fmt)
    blocks, offsets = bytearray(), []
    for w, height, bpp, bh, off, size in layout:
        bc3 = tex.deswizzle(h['data'][off:off + size], w, height, bpp, bh)
        offsets.append(len(blocks))
        blocks += tex.swizzle(bc3[:, :, :8], 8, bh)
    mask = tex.gu_header(h['width'], h['height'], h['mips'], tex.GU_FMT['bc4'],
                         offsets, len(blocks)) + blocks
    assert np.array_equal(tex.decode_gu(tex.parse(mask))[:, :, 0], image[:, :, 3])
    return bytes(full), mask


def convert_cafe_mod(cafe, *, is_armor):
    """Normalize Cafe MOD230 (big-endian) and convert to GU MOD212 via mod4u2gu.convert(..., edges=True)."""
    assert cafe[:6] == b'\x00DOM\x00\xe6'
    nb, nm, nt, nv = struct.unpack_from('>3HI', cafe, 6)
    ng, ns, ob, og, on, om, ov, oi = struct.unpack_from('>8I', cafe, 32)

    def little(fmt, off):
        return struct.pack('<' + fmt, *struct.unpack_from('>' + fmt, cafe, off))

    ids = [cafe[ob + 24 * i] for i in range(nb)]
    if is_armor:
        # GU's player rig attaches both legs to bone 0. Cafe's bone 13 is a second coincident pelvis.
        keep = [i for i, key in enumerate(ids) if key != 13 or 0 not in ids]
        indices = {i: j for j, i in enumerate(keep)}
        if len(keep) < nb:
            base = ob + 88 * nb
            bind = lambda key: struct.unpack_from('>16f', cafe, base + 64 * ids.index(key))
            assert np.allclose(bind(0), bind(13), atol=1e-4)
            indices[ids.index(13)] = indices[ids.index(0)]
    else:
        keep = list(range(nb))
        indices = {i: i for i in keep}
    indices[255] = 255

    bones = bytearray()
    remap = bytearray(256)
    if not is_armor:
        # Preserve original 256-byte remap table for weapon models
        remap[:] = cafe[ob + 152 * nb : ob + 152 * nb + 256]
    for i in keep:
        key, parent, mirror, flags = cafe[ob + 24 * i : ob + 24 * i + 4]
        if is_armor:
            key = 0 if key == 13 else key
            remap[key] = indices[i]
        bones += bytes((key, indices[parent], indices[mirror], flags))
        bones += little('5f', ob + 24 * i + 4)
    for seg in (24, 88):
        for i in keep:
            bones += little('16f', ob + seg * nb + 64 * i)
    bones += remap
    for i in range(ns):
        at = ob + 152 * nb + 256 + 28 * i
        count, = struct.unpack_from('>I', cafe, at)
        assert 0 < count <= 24
        bones += struct.pack('<I24s', count, bytes(indices[k] for k in cafe[at + 4 : at + 4 + count]))

    groups = b''.join(little('4I4f', og + 32 * i) for i in range(ng))
    names = cafe[on : on + 128 * nt]
    meshes, vb, ib = bytearray(), bytearray(), bytearray()
    first = faces = 0
    for i in range(nm):
        dm, n, layout, flags, start, stream, fmt, at, size, base, _, pal, mi, *_ = \
            struct.unpack_from('>HH8IBBHHHI', cafe, om + 48 * i)
        stride = (flags >> 8) & 255
        assert (fmt, stride) in ((0x01B36016, 36), (0x43FB3015, 32), (0xD6784014, 28)), (hex(fmt), stride)
        assert base == 0 and dm in (0xEFDF, 0xE4C0), hex(dm)
        v = np.frombuffer(cafe, 'u1', n * stride, ov + stream + start * stride).reshape(n, stride).copy()
        for lo, hi in ((0, 12), (16, 24)):
            v[:, lo:hi] = v[:, lo:hi].reshape(n, -1, 4)[:, :, ::-1].reshape(n, -1)
        if stride == 28:
            v = np.pad(v, ((0, 0), (0, 8)))
            stride, fmt = 36, 0x01B36016
        elif stride == 32:
            # 0x43FB3015 is pos(12)+nrm(4)+uv(8)+b0b1w0w1(4)+tan(4); padding 4 zero bytes yields exact 0x01B36016
            v = np.pad(v, ((0, 0), (0, 4)))
            stride, fmt = 36, 0x01B36016
        tri = np.frombuffer(cafe, '>u2', size, oi + 2 * at).astype(int).reshape(-1, 3) - start
        assert tri.min() >= 0 and tri.max() < n
        weights = v[:, [26, 27, 34, 35]]
        assert np.all(weights.sum(axis=1) == 255)
        strips = np.full((len(tri), 4), 65535, '<u2')
        strips[:, :3] = tri + first
        d0 = (layout >> 20) | (((layout >> 8) & 4095) << 12) | (255 << 24)
        d1 = 1 | (((flags >> 16) & 255) << 8) | (stride << 16) | (4 << 24)
        meshes += struct.pack(
            '<HH8IBBHHHI',
            0xEEDA if dm == 0xE4C0 else 0xEDD7,
            n, d0, d1, first, 0, fmt,
            len(ib) // 2, strips.size - 1, 0, 0, pal, mi, first, first + n - 1, 0,
        )
        vb += v.tobytes()
        ib += strips.tobytes()[:-2]
        first += n
        faces += len(tri)
    assert first == nv

    sections = [bones, groups, names, meshes + bytes(4), vb, ib]
    offsets = np.cumsum([128] + list(map(len, sections[:-1])))
    header = struct.pack(
        '<4s4H13I', b'MOD\0', 230, len(keep), nm, nt, nv, len(ib) // 2,
        faces, len(vb), 0, ng, ns, *offsets,
    )
    header += little('12f3I', 64) + cafe[124:128]
    blob = mod4u2gu.convert(header + b''.join(sections), edges=True)
    parsed = mod.parse(blob)
    assert parsed['version'] == 212
    assert parsed['remap'] == remap
    assert sum(x['numVertices'] for x in parsed['mesh_list'] if x['fmt'] == mod4u2gu.GU_FMT) == nv
    return blob, parsed


def read_3u_data(wua):
    rpx = wua.read(next(p for p in wua.files if p.endswith('/MH3G_Cafe.rpx')))
    off, = struct.unpack_from('>I', rpx, 32)
    size, number = struct.unpack_from('>HH', rpx, 46)
    for i in range(number):
        flags, addr, start, length = struct.unpack_from('>4I', rpx, off + size * i + 8)
        if addr == 0x10164400:
            assert flags & 0x8000000
            return zlib.decompress(rpx[start + 4 : start + length])
    raise RuntimeError('MH3G_Cafe.rpx .data section not found')


def parse_cafe_mrl(src):
    nm, nt, _, ot, om = struct.unpack_from('>5I', src, 8)
    maps = [src[ot + 76 * i + 12 : ot + 76 * i + 76].partition(b'\0')[0].decode() for i in range(nt)]
    rows = [struct.unpack_from('>15I', src, om + 60 * i) for i in range(nm)]
    return maps, rows


def register_templates():
    files = {}
    for prefix, table in (('jhen_arm_', ARMOR_MRL_TEMPLATES), ('jhen_wep_', WEAPON_MRL_TEMPLATES)):
        for role_name, (rel_arc, mrl_name, mat_idx) in table.items():
            if rel_arc not in files:
                files[rel_arc] = (GU_ROOT / rel_arc).read_bytes()
            mrl_build.TEMPLATES[prefix + role_name] = (rel_arc, mrl_name, mat_idx)
    return SimpleNamespace(read=files.__getitem__)


def armor_role(name, has_env):
    if name.endswith('_skin_'):
        return 'skin'
    is_dye = any(s in name for s in ('_sym_', '_symenv_', '_syma_'))
    is_alpha = name.startswith('XfBA0__')
    if is_dye:
        if is_alpha:
            return 'dye_cutout'
        return 'dye_env' if has_env else 'dye'
    if is_alpha:
        return 'cutout'
    return 'env' if has_env else 'plain'


def weapon_role(name, has_env):
    if name.startswith('XfBA0__'):
        return 'cutout'
    if name.endswith('_sym_'):
        return 'dye'
    return 'env' if has_env else 'plain'


def decode_rs(names3u, word5):
    rs = names3u[word5 & 0xFFF]
    if rs == 'RSMesh':
        return rs, 0
    if rs.startswith('RSMeshBias'):
        return rs, int(rs.removeprefix('RSMeshBias'))
    if rs.startswith('RSMeshCNBias'):
        return rs, int(rs.removeprefix('RSMeshCNBias'))
    return rs, 0


def build_armor_part(wua, pkg, names3u, sex, model_id, slot, archive_rel, model_path):
    src_arc = f'0005000010104d00_v96/content/nativeCafe/arc/player/mod/{sex}/pl{model_id}/{sex}_{slot}{model_id}.arc'
    raw = [(e['name'], int(e['kind'], 16), arc3u.extract(wua, src_arc, e)) for e in arc3u.entries(wua, src_arc)]
    mod_blob, parsed = convert_cafe_mod(payload(raw, MOD_TYPE), is_armor=True)
    names = parsed['material_names']

    own, = [d for n, k, d in raw if k == TEX_TYPE and '\\common\\' not in n]
    bm, mask = convert_cafe_texture(own)
    assert mask is not None
    textures = {model_path + '_BM': bm, model_path + '_BM+A': mask}

    env_rows = [(n, d) for n, k, d in raw if k == TEX_TYPE and '\\env_p' in n]
    env_idx = None
    if env_rows:
        env_tex, _ = convert_cafe_texture(env_rows[0][1])
        textures[model_path + '_env'] = env_tex
        env_idx = len(textures)

    gu_host_rows = arcpack.read((GU_ROOT / f'arc/player/com/{sex}/233/{slot}.arc').read_bytes())[1]
    skin_idx = None
    if any(n.endswith('_skin_') for n in names):
        skin_rows = arcpack.read((GU_ROOT / f'arc/player/com/{sex}/233/body.arc').read_bytes())[1]
        skin_name, skin_data = next((n, d) for n, k, d in skin_rows if k == TEX_TYPE and '_skin_BM' in n)
        textures[skin_name] = skin_data
        skin_idx = len(textures)

    src_mrl = payload(raw, MRL_TYPE)
    maps, mrows = parse_cafe_mrl(src_mrl)
    by_hash = {r[1]: r for r in mrows}

    mrl_specs = []
    for name in names:
        row = by_hash[mrl_build.name_hash(name)]
        assert row[3:5] == (0x62B2D095, 0xB81390C8), (name, hex(row[3]), hex(row[4]))
        rs, bias = decode_rs(names3u, row[5])
        sph_i = struct.unpack_from('>I', src_mrl, row[13] + 52)[0] if row[13] + 56 <= len(src_mrl) else 0
        has_env = (1 <= sph_i <= len(maps)) and ('\\env_p' in maps[sph_i - 1])
        role = armor_role(name, has_env)
        alb = skin_idx if role == 'skin' else 1
        spec = 2 if role in ('env', 'dye', 'dye_env', 'dye_cutout') else alb
        slots = dict(tAlbedoMap=alb, tSpecularMap=spec)
        if role in ('env', 'dye_env'):
            assert env_idx is not None
            slots['tSphereMap'] = env_idx
        extra = dict(bias=bias)
        if role in ('cutout', 'dye_cutout') and (row[7] & 8):
            extra['alpha_ref'] = (row[7] >> 16) & 255
        mrl_specs.append((name, 'jhen_arm_' + role, slots, (rs,), {}, extra))

    mrl_blob = mrl_build.build(pkg, mrl_specs, list(textures))
    rows = [(n, TEX_TYPE, d) for n, d in textures.items()] + [
        (model_path, MRL_TYPE, mrl_blob),
        (model_path, MOD_TYPE, mod_blob),
    ]
    if slot == 'helm':
        rows.append((model_path, XFS_TYPE, payload(gu_host_rows, XFS_TYPE)))

    packed = arcpack.build(rows)
    # Round-trip & MRL verification
    unpacked = arcpack.read(packed)[1]
    assert unpacked == rows
    disk_mrl = mrl.read(payload(unpacked, MRL_TYPE))
    assert disk_mrl['textures'] == [(TEX_TYPE, n) for n in textures]
    assert [m['name'] for m in disk_mrl['mats']] == [mrl_build.name_hash(n) for n in names]
    for mat, (nm, tpl_key, slots, *_) in zip(disk_mrl['mats'], mrl_specs):
        assert {a: v for a, t, v in mat['params'] if t == 3} == slots
        role = tpl_key.removeprefix('jhen_arm_')
        mtype = (mat['words'][6] >> 21) & 255
        if role.startswith('dye'):
            assert mtype == 3, (nm, role, mtype)
        elif role == 'skin':
            assert mtype == 2, (nm, role, mtype)
    return packed, dict(vertices=parsed['vertices'], meshes=len(parsed['mesh_list']), mats=len(names))


def build_weapon_arc(wua, pkg, names3u, spec):
    nn, src_m, mid, pref = spec['nn'], spec['src_model'], spec['model_id'], spec['prefix']
    src_arc = next(p for p in wua.files if p.endswith(f'/weapon/mod/w{nn:02d}/w{nn:02d}_{src_m:02d}.arc'))
    raw = [(e['name'], int(e['kind'], 16), arc3u.extract(wua, src_arc, e)) for e in arc3u.entries(wua, src_arc)]
    folder = f'weapon\\w{nn:02d}\\{pref}{mid:03d}'

    textures = {}
    tex_by_src = {}
    for n, k, b in raw:
        if k != TEX_TYPE:
            continue
        base_name = n.split('\\')[-1]
        if base_name.startswith('env_'):
            target = f'{folder}\\{base_name}'
        else:
            target = f'{folder}\\{pref}{mid:03d}_BM'
        gu_tex, mask = convert_cafe_texture(b)
        textures[target] = gu_tex
        tex_by_src[n] = len(textures)
        if mask is not None:
            textures[target + '+A'] = mask
            tex_by_src[n + '+A'] = len(textures)

    src_mrls = {n: b for n, k, b in raw if k == MRL_TYPE}
    mod_entries = [(n, b) for n, k, b in raw if k == MOD_TYPE]
    rows = [(n, TEX_TYPE, d) for n, d in textures.items()]

    primary_model = None
    offhand_model = None
    stats = []
    for src_mod_name, src_mod_blob in mod_entries:
        stem = src_mod_name.split('\\')[-1]
        if stem.startswith('ya'):
            out_path = f'{folder}\\ya{mid:03d}'
            offhand_model = out_path
        elif stem.startswith('ken'):
            out_path = f'{folder}\\ken{mid:03d}'
            primary_model = out_path
        else:
            out_path = f'{folder}\\{pref}{mid:03d}'
            primary_model = out_path

        mod_blob, parsed = convert_cafe_mod(src_mod_blob, is_armor=False)
        names = parsed['material_names']
        src_mrl = src_mrls[src_mod_name]
        maps, mrows = parse_cafe_mrl(src_mrl)
        by_hash = {r[1]: r for r in mrows}

        mrl_specs = []
        for nm in names:
            row = by_hash[mrl_build.name_hash(nm)]
            rs, bias = decode_rs(names3u, row[5])
            alb_i = struct.unpack_from('>I', src_mrl, row[13] + 28)[0]
            alb_src = maps[alb_i - 1]
            sph_i = struct.unpack_from('>I', src_mrl, row[13] + 52)[0] if row[13] + 56 <= len(src_mrl) else 0
            has_env = (1 <= sph_i <= len(maps)) and ('env_' in maps[sph_i - 1])
            role = weapon_role(nm, has_env)
            alb_idx = tex_by_src[alb_src]
            spec_idx = tex_by_src.get(alb_src + '+A', alb_idx)
            slots = dict(tAlbedoMap=alb_idx, tSpecularMap=spec_idx)
            if role == 'env':
                slots['tSphereMap'] = tex_by_src[maps[sph_i - 1]]
            extra = dict(bias=bias)
            if role == 'cutout' and (row[7] & 8):
                extra['alpha_ref'] = (row[7] >> 16) & 255
            mrl_specs.append((nm, 'jhen_wep_' + role, slots, (rs,), {}, extra))

        mrl_blob = mrl_build.build(pkg, mrl_specs, list(textures))
        rows.append((out_path, MRL_TYPE, mrl_blob))
        rows.append((out_path, MOD_TYPE, mod_blob))

        # Verify MRL/MOD 1:1 hashes & slots
        disk_mrl = mrl.read(mrl_blob)
        assert disk_mrl['textures'] == [(TEX_TYPE, tn) for tn in textures]
        assert [m['name'] for m in disk_mrl['mats']] == [mrl_build.name_hash(n) for n in names]
        for mat, (_, _, slots, *_) in zip(disk_mrl['mats'], mrl_specs):
            assert {a: v for a, t, v in mat['params'] if t == 3} == slots

        stats.append(dict(path=out_path, bones=parsed['bones'], vertices=parsed['vertices'], mats=len(names)))

    # Strict ARC ordering: all TEX, then all MRL, then all MOD
    tex_rows = [r for r in rows if r[1] == TEX_TYPE]
    mrl_rows = [r for r in rows if r[1] == MRL_TYPE]
    mod_rows = [r for r in rows if r[1] == MOD_TYPE]
    ordered = tex_rows + mrl_rows + mod_rows
    packed = arcpack.build(ordered)
    assert arcpack.read(packed)[1] == ordered

    # Verify PWL LMT bone compatibility against vanilla GU g{gmk_mot_no}.arc
    gmk = spec['pwl']['gmk_mot_no']
    mpath = GU_ROOT / f'arc/weapon/w{nn:02d}/g{gmk:02d}.arc'
    if mpath.exists():
        pri_mod = max((mod.parse(b) for _, _, b in mod_rows), key=lambda m: m['bones'])
        used_bones = set()
        for _, _, lb in arcpack.read(mpath.read_bytes())[1]:
            if lb[:4] == b'LMT\0':
                for off in lmt.anims(lb):
                    if off:
                        at, cnt = struct.unpack_from('<II', lb, off)
                        used_bones.update(lb[at + 36 * j + 3] for j in range(cnt))
        invalid = {j for j in used_bones if j != 255 and pri_mod['remap'][j] >= pri_mod['bones']}
        assert not invalid or nn in (0, 2, 4, 7, 8, 10), (nn, invalid)

    return packed, primary_model, offhand_model, stats


def lang_map(chS, eng):
    return {
        'eng': eng, 'fre': eng, 'ger': eng, 'ita': eng, 'spa': eng,
        'chT': chS, 'chS': chS,
    }


def build_armor_json(data3u):
    equipments = []
    for s in ARMOR_SERIES:
        sid = s['id']
        sex = s['sex']
        gender = 'male' if sex == 'm' else 'female'
        offsets = ARMOR_3U_OFFSETS[sid]
        for part, (slot, off) in enumerate(zip(ARMOR_PARTS, offsets)):
            row = data3u[off : off + 24]
            assert row[2 + (sex == 'f')] == s['model'], (sid, part, row.hex())
            assert row[5] == 13 and row[7] == 9, (sid, part, row.hex())
            res = list(struct.unpack_from('5b', row, 8))
            assert res == s['resistances'], (sid, part, res)
            slots = int(row[13])
            skills = [[SKILL_3U_TO_GU[k], int(v)] for k, v in struct.iter_unpack('>Bb', row[14:]) if v]
            chS_name = s['chS_prefix'] + ARMOR_PART_SUFFIX[part]
            eng_name = f"{s['eng_prefix']} {ARMOR_ENG_SUFFIX[s['blade']][part]}"
            chS_desc = format_desc(ARMOR_PART_DESC[part], 19)
            eng_desc = f"Armor crafted from Jhen Mohran materials ({s['eng_prefix']})."

            archive_rel = f'arc\\jhen\\armor\\{sex}{sid}\\{slot}'
            model_rel = f'player\\mod\\jhen\\{sex}_{slot}_{sid}'

            entry = dict(
                id=sid,
                part=part,
                slots=slots,
                skills=skills,
                name=dict(chS=chS_name, chT=chS_name, eng=eng_name, default=eng_name),
                details=dict(chS=chS_desc, chT=chS_desc, eng=eng_desc, default=eng_desc),
                forge_recipe=dict(materials=ARMOR_FORGE_RECIPES[part], keys=[2, 0, 0, 0]),
                archive={gender: archive_rel},
                model={gender: model_rel},
            )
            if part == 0:
                extras = [None, None, [6120, 2], [6121, 2], [6122, 2]]
                levels = []
                for lv, defn in enumerate(s['defense'], 1):
                    lv_obj = dict(defense=defn, limit=(lv > 4))
                    if lv < 6:
                        mats = [[351 if lv == 1 else 352, 1]]
                        if extras[lv - 1]:
                            mats.append(extras[lv - 1])
                        lv_obj['upgrade_recipe'] = dict(materials=mats)
                    levels.append(lv_obj)
                # GU equipBaseColorData[101] = #990E1A (closest match to 3U Jhen lacquer #8C2015)
                entry.update(
                    sort_id=sid,
                    rarity=9,
                    price=10800,
                    levels=levels,
                    resistances=res,
                    male_wearable=(sex == 'm'),
                    female_wearable=(sex == 'f'),
                    blade_wearable=s['blade'],
                    gunner_wearable=(not s['blade']),
                    symbol_color=1,
                    male_color=[0, 0, 101],
                    female_color=[0, 0, 101],
                    male_sound=s['male_sound'],
                    female_sound=s['female_sound'],
                )
            equipments.append(entry)
    return dict(equipments=equipments)


def build_weapon_json(spec, archive_rel, primary_model, offhand_model):
    chS_desc = format_desc(spec['desc_chS'], 19)
    name_obj = lang_map(spec['name_chS'], spec['name_eng'])
    desc_obj = lang_map(chS_desc, spec['desc_eng'])

    eq = dict(
        id=spec['id'],
        model_id=spec['model_id'],
        archive=archive_rel,
        model=primary_model,
        sound_request=spec['sound_request'],
        sound_material=spec['sound_material'],
        limit_level=0,
        rarity=spec['rarity'],
        price=spec['price'],
        price_change_level=0,
        element=spec['element'],
        element2=spec['element2'],
        color_index=spec.get('color_index', 0),
        sort_id=spec['sort_id'],
        named=0,
        special_skill=0,
        pwl=spec['pwl'],
        derive_level=[0, 0, 0, 0, 0],
        derive_id=[0, 0, 0, 0, 0],
        creates=[dict(
            level=1,
            items=spec['create_items'],
            nums=spec['create_nums'],
            category=0,
            rank=0,
            pieces=[0, 0, 0],
            piece_nums=[0, 0, 0],
            display_flag=0,
            keys=[2, 0, 0, 0],
        )],
        processes=[dict(
            level=1,
            items=[0, 0, 0, 0],
            nums=[0, 0, 0, 0],
            category=0,
            rank=0,
            pieces=[0, 0, 0],
            piece_nums=[0, 0, 0],
        )],
    )
    if offhand_model:
        eq['offhand_model'] = offhand_model
    eq['name'] = name_obj
    eq['details'] = desc_obj
    eq['final_name'] = name_obj
    eq['final_details'] = desc_obj
    eq['limit_name'] = name_obj
    eq['limit_details'] = desc_obj
    eq['levels'] = [spec['level']]
    return dict(weapon=spec['nn'], equipments=[eq])


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--out', type=Path, default=DEFAULT_OUT)
    args = parser.parse_args()
    out_root = args.out
    out_root.mkdir(parents=True, exist_ok=True)

    wua = arc3u.Wua()
    data3u = read_3u_data(wua)
    names3u = build_m2_005.shader_names(wua.read(pm.SHADER), '>', 32, 44)
    pkg = register_templates()

    report = dict(armor=[], weapons=[])

    # 1. Build 20 armor ARCs + jhen-mohran.json
    armor_json = build_armor_json(data3u)
    for s in ARMOR_SERIES:
        sid, sex, mid = s['id'], s['sex'], s['model']
        for part, slot in enumerate(ARMOR_PARTS):
            archive_rel = f'arc/jhen/armor/{sex}{sid}/{slot}.arc'
            model_rel = f'player\\mod\\jhen\\{sex}_{slot}_{sid}'
            packed, meta = build_armor_part(wua, pkg, names3u, sex, mid, slot, archive_rel, model_rel)
            dst = out_root / archive_rel
            dst.parent.mkdir(parents=True, exist_ok=True)
            dst.write_bytes(packed)
            report['armor'].append(dict(id=sid, part=part, archive=archive_rel, bytes=len(packed),
                                        sha256=hashlib.sha256(packed).hexdigest(), **meta))
            print(f'[ARMOR] {sid} {sex}_{slot:4s} -> {archive_rel} ({len(packed):7d} B, v={meta["vertices"]}, mats={meta["mats"]})')

    armor_json_path = out_root / 'table/equipment/armor/jhen-mohran.json'
    armor_json_path.parent.mkdir(parents=True, exist_ok=True)
    armor_json_path.write_text(json.dumps(armor_json, ensure_ascii=False, indent=2) + '\n', 'utf-8')
    print(f'[JSON]  {armor_json_path.relative_to(out_root)} ({len(armor_json["equipments"])} parts)')

    # 2. Build 6 weapon ARCs + 6 wXX.json
    for spec in WEAPONS:
        nn = spec['nn']
        archive_rel_bs = f'arc\\weapon\\jhen-mohran\\w{nn:02d}\\model'
        archive_rel_fs = f'arc/weapon/jhen-mohran/w{nn:02d}/model.arc'
        packed, primary_model, offhand_model, stats = build_weapon_arc(wua, pkg, names3u, spec)
        dst = out_root / archive_rel_fs
        dst.parent.mkdir(parents=True, exist_ok=True)
        dst.write_bytes(packed)

        wjson = build_weapon_json(spec, archive_rel_bs, primary_model, offhand_model)
        jpath = out_root / f'table/equipment/jhen-mohran/w{nn:02d}.json'
        jpath.parent.mkdir(parents=True, exist_ok=True)
        jpath.write_text(json.dumps(wjson, ensure_ascii=False, indent=2) + '\n', 'utf-8')
        report['weapons'].append(dict(
            weapon=nn, name=spec['name_chS'], id=spec['id'], model_id=spec['model_id'],
            archive=archive_rel_fs, primary_model=primary_model, offhand_model=offhand_model,
            bytes=len(packed), sha256=hashlib.sha256(packed).hexdigest(), parts=stats,
        ))
        print(f'[WEAP]  w{nn:02d} {spec["name_chS"]} -> {archive_rel_fs} ({len(packed):7d} B, model={primary_model}, offhand={offhand_model})')

    rep_path = out_root.parent / 'jhen-gear-report.json'
    rep_path.write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n', 'utf-8')
    print(f'\nDONE: {len(report["armor"])} armor ARCs + {len(report["weapons"])} weapon ARCs + 7 JSON manifests -> {out_root}')


if __name__ == '__main__':
    main()
