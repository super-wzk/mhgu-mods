"""Build MH3U Hallowed Jhen Mohran (em013_07 / 0x070D) final-tier weapons (7)
and G-rank armor sets (4 sets / 20 parts) for mhgu-sdk (WEP1 + ARM1 JSON tables
+ converted Switch ARCs).

Reuses the proven MH3U Cafe -> MHGU Switch conversion pipeline from build_jhen_gear.py:
  - Armor (IDs 6704-6707): native 3U Hallowed Jhen models (pl145 / pl146), exact 3U
    MH3G_Cafe.rpx skills/slots/resistances, defense calibrated to Jhen/Lao-Shan Lung,
    names strictly without middle dot ('大和极', '日向极', '陆奥极', '天城极').
  - Weapons (IDs 239/241, model_id 321, sort_id 241): 7 final-tier weapons balanced on par
    with Jhen Mohran (differentiated strengths across raw, affinity, sharpness, phial,
    siege, and shot types):
      - w11 (双刀 灵山大太刀): authentic 3U Hallowed Jhen purple kodachi (w01_46 one046
        + one046_BM + env_w016_BM) mounted as paired sou_l321 / sou_r321 (180° Z aligned).
      - w00 / w07 / w02 / w08 / w04 / w10: converted from 3U Jhen weapon meshes with
        empirical 3U Hallowed Jhen royal-purple / amethyst crystal palette recolor
        matching one046_BM / pl145 / em085.
"""

import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys
from types import SimpleNamespace

import numpy as np

sys.dont_write_bytecode = True

THIS_DIR = Path(__file__).resolve().parent
if str(THIS_DIR) not in sys.path:
    sys.path.insert(0, str(THIS_DIR))

import build_jhen_gear as bjg

import os
DEFAULT_OUT = Path(os.environ.get('MHGU_HALLOWED_GEAR_OUT', str(bjg.WORK / 'port-lab/jhen-cl01/hallowed-gear-stage/romfs/nativeNX')))

# Exact 3U -> GU skill tree mapping verified against 3U Skill_Type_eng & GU skillTypeData_chS.gmd
HALLOWED_SKILL_3U_TO_GU = {
    **bjg.SKILL_3U_TO_GU,
    0x0B: 18,   # Attack     -> 攻击
    0x0D: 20,   # Health     -> 体力
    0x1D: 78,   # Stamina    -> 耐力
    0x32: 36,   # Sharpness  -> 锋利度 (业物)
    0x33: 35,   # Handicraft -> 匠
    0x3A: 65,   # Rapid Fire -> 速射 (连发数+1)
}

# Exact 3U MH3G_Cafe.rpx .data offsets for Yamato/Hyuga/Mutsu/Amagi Prime (Hallowed Jhen, Jhen + 0x60)
# Order: part 0=helm, 1=body, 2=arm, 3=wst, 4=leg
HALLOWED_ARMOR_3U_OFFSETS = {
    6704: (0x025CF4, 0x01D15C, 0x01F484, 0x0216EC, 0x0239E4),  # 大和极 (m pl145)
    6705: (0x025D24, 0x01D18C, 0x01F4B4, 0x02171C, 0x023A14),  # 日向极 (f pl145)
    6706: (0x025D0C, 0x01D174, 0x01F49C, 0x021704, 0x0239FC),  # 陆奥极 (m pl146)
    6707: (0x025D3C, 0x01D1A4, 0x01F4CC, 0x021734, 0x023A2C),  # 天城极 (f pl146)
}

# NO middle dot '・' in Chinese armor names (half-width ASCII space between series & 极)
HALLOWED_ARMOR_SERIES = [
    dict(
        id=6704, sex='m', model=145, blade=True,
        chS_prefix='大和 极', eng_prefix='Yamato Prime',
        defense=[122, 128, 134, 142, 150, 160],
        resistances=[-7, 3, -2, 3, -2],
        male_sound=[6, 0, 0], female_sound=[0, 0, 0],
    ),
    dict(
        id=6705, sex='f', model=145, blade=True,
        chS_prefix='日向 极', eng_prefix='Hyuga Prime',
        defense=[122, 128, 134, 142, 150, 160],
        resistances=[-7, 3, -2, 3, -2],
        male_sound=[0, 0, 0], female_sound=[0, 1, 113],
    ),
    dict(
        id=6706, sex='m', model=146, blade=False,
        chS_prefix='陆奥 极', eng_prefix='Mutsu Prime',
        defense=[74, 78, 82, 87, 92, 98],
        resistances=[-6, 4, -1, 4, -1],
        male_sound=[0, 1, 114], female_sound=[0, 0, 0],
    ),
    dict(
        id=6707, sex='f', model=146, blade=False,
        chS_prefix='天城 极', eng_prefix='Amagi Prime',
        defense=[74, 78, 82, 87, 92, 98],
        resistances=[-6, 4, -1, 4, -1],
        male_sound=[0, 0, 0], female_sound=[0, 1, 115],
    ),
]

HALLOWED_ARMOR_PART_DESC = (
    '镶嵌着神秘紫晶的极东至高头冠。在月光下闪烁的灵水晶能平息一切杂念，赋予穿戴者洞察战局的绝对冷静。',
    '历经极东秘传技法锻造的究极重甲。深紫色的灵山龙重壳犹如星辰铠甲般坚韧，能够弹开世间一切猛烈的攻势。',
    '蕴藏着灵山龙深邃龙力的至高护手。随着每一次拔刀与拉弓，紫晶甲片都会迸发出宛如流星般的璀璨光辉。',
    '集结了最顶级锻造工艺的极东腰甲。以灵山龙豪铠毛与紫晶鳞片编织而成，宛如大将军披挂的华丽战裙。',
    '踏破深层沙海的极东究极足具。穿戴者立于战场之上便如同不可撼动的灵山，散发着令万物臣服的王者之气。',
)

# Hallowed Jhen armor forge recipes (6132 重苍鳞, 6133 重岩壳, 6134 重腕甲, 6135 灵水晶, 6123 神圣的龙牙, 6124 大地的龙神玉)
HALLOWED_ARMOR_FORGE_RECIPES = (
    [[6135, 2], [6133, 4], [6132, 3], [6123, 2]],  # helm
    [[6133, 5], [6132, 4], [6134, 3], [6124, 1]],  # body
    [[6134, 4], [6132, 4], [6135, 2], [6131, 2]],  # arm
    [[6133, 4], [6132, 5], [6135, 2], [6130, 3]],  # wst
    [[6134, 4], [6133, 4], [6132, 3], [6123, 2]],  # leg
)

# GU equipBaseColorData[120] = #8246A5 (deep royal amethyst purple)
HALLOWED_COLOR_INDEX = 120

# Sharpness profiles (total 450, klv=10 -> base 400, +1=425, +2=450)
# Balanced on par with Jhen Mohran / Lao-Shan Lung, differentiated in sharpness & raw/affinity trade-offs
SHARP_HJ_HIGH_W = [70, 120, 200, 280, 350, 410, 450]  # base W50, +1 P15, +2 P40 (GS / Hammer / SA)
SHARP_HJ_NAT_P  = [60, 110, 190, 270, 340, 390, 450]  # base W50+P10, +1 P35, +2 P60 (LS / DB)

# Hallowed Dracannon HBG ammo table (33 standard GU ammo types, high-capacity Normal/Pierce/Dragon focus)
HALLOWED_HBG_AMMO_COUNT = [
    6, 10, 12,  # Normal 1/2/3
    6, 6, 6,    # Pierce 1/2/3
    0, 4, 4,    # Pellet 1/2/3
    2, 2, 0,    # Crag 1/2/3
    2, 2, 0,    # Clust 1/2/3
    0, 0, 0, 4, 3,  # Flaming / Water / Thunder / Freeze / Dragon
    0, 0, 2, 2, 0, 0, 2, 0,  # Poison / Para / Sleep / Exhaust / Recov
    2, 2,       # Paint / Tranq
    0, 0, 0,
]
HALLOWED_HBG_AMMO_ENABLE = [1 if c > 0 else 0 for c in HALLOWED_HBG_AMMO_COUNT]

# 7 Hallowed Jhen Final-Tier Weapons (ID=239/241, model_id=321, sort_id=241)
HALLOWED_WEAPONS = [
    dict(
        nn=0, prefix='two', src_nn=0, src_model=6, recolor=True,
        id=241, model_id=321, sort_id=241,
        sound_request=195, sound_material=1,
        pwl=dict(gmk_mot_no=0, disp_type=0, carry_type=0, sub_param=[0, 0, 0, 0]),
        rarity=10, price=120000, element=4, element2=0,  # Dragon
        name_chS='灵断剑塔罗斯', name_eng='Blade of Tartarus',
        desc_chS='缠绕着深层沙海神秘紫光的巨剑。在满月之夜觉醒的古老龙力寄宿于剑刃之中，一击便能粉碎世间一切邪祟。',
        desc_eng='A greatsword wreathed in the mystic violet light of the deep sand sea.',
        create_items=[6135, 6133, 6134, 6124], create_nums=[3, 6, 4, 1],
        level=dict(
            level=1, attack=330, defense=10, affinity=0, slots=2,
            sharpness_type=108, sharpness_level=10, sharpness=SHARP_HJ_HIGH_W,
            element_value=20, element_value2=0,
        ),
    ),
    dict(
        nn=7, prefix='swo', src_nn=7, src_model=6, recolor=True,
        id=239, model_id=321, sort_id=241,
        sound_request=183, sound_material=1,
        pwl=dict(gmk_mot_no=0, disp_type=0, carry_type=0, sub_param=[0, 0, 0, 0]),
        rarity=10, price=120000, element=4, element2=0, color_index=HALLOWED_COLOR_INDEX,  # Dragon + violet tassel
        name_chS='大灵刀【须佐之男】', name_eng='Great Spirit Susano',
        desc_chS='镶嵌着璀璨灵水晶的神秘大太刀。刀身流转着宛如夜空星河般的幽紫光辉，挥舞间能将猎物的灵魂一并斩断。',
        desc_eng='A mystic Eastern great blade inlaid with gleaming Ghostly Quartz.',
        create_items=[6135, 6132, 6133, 6124], create_nums=[3, 6, 4, 1],
        level=dict(
            level=1, attack=300, defense=10, affinity=15, slots=2,
            sharpness_type=65, sharpness_level=10, sharpness=SHARP_HJ_NAT_P,
            element_value=28, element_value2=0,
        ),
    ),
    dict(
        nn=11, prefix='sou', src_nn=1, src_model=46, recolor=False, dual_from_sns=True,
        id=241, model_id=321, sort_id=241,
        sound_request=156, sound_material=1,
        pwl=dict(gmk_mot_no=0, disp_type=0, carry_type=0, sub_param=[0, 0, 0, 0]),
        rarity=10, price=120000, element=4, element2=0,  # Dragon (native 3U w01_46 purple kodachi pair!)
        name_chS='灵山大太刀', name_eng='Hallowed Twinblades',
        desc_chS='蕴藏着灵山龙深邃之力的成对宝刀。紫晶般的刀刃在月光下闪烁着妖异光芒，以神鬼莫测的连击将敌人吞没。',
        desc_eng='Paired amethyst blades imbued with the abyssal might of Hallowed Jhen Mohran.',
        create_items=[6135, 6132, 6134, 6124], create_nums=[3, 6, 4, 1],
        level=dict(
            level=1, attack=300, defense=15, affinity=10, slots=2,
            sharpness_type=164, sharpness_level=10, sharpness=SHARP_HJ_NAT_P,
            element_value=38, element_value2=0,
        ),
    ),
    dict(
        nn=2, prefix='ham', src_nn=2, src_model=13, recolor=True,
        id=241, model_id=321, sort_id=241,
        sound_request=189, sound_material=0,
        pwl=dict(gmk_mot_no=0, disp_type=0, carry_type=0, sub_param=[0, 0, 0, 0]),
        rarity=10, price=120000, element=4, element2=0,  # Dragon
        name_chS='灵山大锤', name_eng='Hallowed Mohran Hammer',
        desc_chS='覆盖着紫色灵水晶的灵山龙刚锤。承受过深层沙海重压的甲壳重逾千钧，砸落之时能令整片大地为之战栗。',
        desc_eng='A crushing hammer encrusted with violet Ghostly Quartz.',
        create_items=[6133, 6134, 6135, 6124], create_nums=[6, 5, 3, 1],
        level=dict(
            level=1, attack=320, defense=15, affinity=10, slots=1,
            sharpness_type=108, sharpness_level=10, sharpness=SHARP_HJ_HIGH_W,
            element_value=30, element_value2=0,
        ),
    ),
    dict(
        nn=8, prefix='axe', src_nn=8, src_model=4, recolor=True,
        id=241, model_id=321, sort_id=241,
        sound_request=155, sound_material=1,
        pwl=dict(gmk_mot_no=20, disp_type=0, carry_type=0, sub_param=[0, 0, 0, 0]),
        rarity=10, price=120000, element=4, element2=0, color_index=HALLOWED_COLOR_INDEX,  # Dragon + Power Phial!
        name_chS='大灵剑斧【须佐之男】', name_eng='Celestial Demonbind',
        desc_chS='寄宿着深渊沙海神力的紫晶剑斧。释放出的龙属性能量化作紫色烈焰缠绕刃身，将眼前的一切阻隔尽数焚毁。',
        desc_eng='An amethyst switch axe radiating draconic violet flame from the abyssal sands.',
        create_items=[6135, 6134, 6132, 6124], create_nums=[3, 4, 6, 1],
        level=dict(
            level=1, attack=310, defense=10, affinity=10, slots=2,
            sharpness_type=60, sharpness_level=10, sharpness=SHARP_HJ_HIGH_W,
            element_value=32, element_value2=0,
        ),
    ),
    dict(
        nn=4, prefix='hbg', src_nn=4, src_model=6, recolor=True,
        id=239, model_id=321, sort_id=241,
        sound_request=143, sound_material=1,
        pwl=dict(gmk_mot_no=0, disp_type=0, carry_type=0, sub_param=[0, 0, 0, 0]),
        rarity=10, price=120000, element=0, element2=0,
        name_chS='灵山龙炮【黑曜】', name_eng='Hallowed Dracannon',
        desc_chS='泛着黑曜石般深邃紫光的灵山龙重弩。炮身内铭刻着古代沙海的秘纹，轰出的炮火宛如流星坠地般摧枯拉朽。',
        desc_eng='An obsidian-violet heavy bowgun inscribed with ancient sand-sea runes.',
        create_items=[6133, 6134, 6135, 6124], create_nums=[5, 4, 3, 1],
        level=dict(
            level=1, attack=340, defense=15, affinity=15, slots=2,
            deviation=0, reload_speed=3, recoil=5,
            special_shots=[2, 3, 5, 20, 0],     # Siege: Normal Lv2, Pierce Lv1, Pierce Lv3, Dragon Lv1
            unique_shell=[47, 54, 34, 74, 74],  # Internal: Dragon Lv2, Cannon S Lv1, Slicing Lv1
            unique_have_shell_count=[15, 35, 18, 0, 0],
            unique_shell_count=[3, 5, 3, 0, 0],
            load_shell_count=HALLOWED_HBG_AMMO_COUNT,
            load_enable_shell=HALLOWED_HBG_AMMO_ENABLE,
        ),
    ),
    dict(
        nn=10, prefix='bow', src_nn=10, src_model=11, recolor=True,
        id=239, model_id=321, sort_id=241,
        sound_request=159, sound_material=1,
        pwl=dict(gmk_mot_no=20, disp_type=0, carry_type=0, sub_param=[0, 0, 0, 0]),
        rarity=10, price=120000, element=4, element2=0,  # Dragon
        name_chS='灵山弓【富岳】', name_eng="Worldseer's Bounty",
        desc_chS='宛如灵山般庄严神圣的紫晶重弓。随着弓弦震响，凝聚着满月光辉的破魔之矢便会划破长空，精准贯穿猎物心脏。',
        desc_eng='A sacred amethyst bow loosing moonlit dragon arrows through the night sky.',
        create_items=[6135, 6132, 6123, 6124], create_nums=[3, 6, 4, 1],
        level=dict(
            level=1, attack=290, defense=15, affinity=10, slots=2,
            element_value=26,
            arc_shot=2,          # Blast
            charge_levels=3,     # 4th unlocked by Load Up
            charge_shots=[3, 4, 5, 10],  # Rapid 3 / Rapid 4 / Rapid 5 / Spread 5
            coatings=[1, 1, 1, 1, 1, 1, 0, 1, 1, 0, 1, 1],
        ),
    ),
]


# Bonus Jhen Mohran Final-Tier Dual Blades (w11, id=240, model_id=320) using native 3U w01_14 azure kodachi!
JHEN_DUAL_BLADES_SPEC = dict(
    nn=11, prefix='sou', src_nn=1, src_model=14, recolor=False, dual_from_sns=True,
    id=240, model_id=320, sort_id=240,
    sound_request=156, sound_material=1,
    pwl=dict(gmk_mot_no=0, disp_type=0, carry_type=0, sub_param=[0, 0, 0, 0]),
    rarity=9, price=110000, element=2, element2=0,  # Water
    name_chS='峯山大太刀', name_eng='Great Mohran Twinblades',
    desc_chS='仿照极东名刀打造的苍蓝双刃。双刀交错舞动时宛如在沙海中破浪前行的击龙船，将挡路之敌尽数撕裂。',
    desc_eng='Paired azure blades modeled after famed Eastern katanas.',
    create_items=[6123, 6121, 6122, 6124], create_nums=[4, 6, 4, 1],
    level=dict(
        level=1, attack=310, defense=20, affinity=0, slots=1,
        sharpness_type=65, sharpness_level=10, sharpness=bjg.SHARP_65,
        element_value=40, element_value2=0,
    ),
)


def rgb_to_hsv(rgb):
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    mx = np.maximum(np.maximum(r, g), b)
    mn = np.minimum(np.minimum(r, g), b)
    df = mx - mn
    h = np.zeros_like(mx)
    mask = df > 1e-6
    rm = mask & (mx == r)
    gm = mask & (mx == g)
    bm = mask & (mx == b)
    h[rm] = ((g[rm] - b[rm]) / df[rm]) % 6.0
    h[gm] = ((b[gm] - r[gm]) / df[gm]) + 2.0
    h[bm] = ((r[bm] - g[bm]) / df[bm]) + 4.0
    h = h * 60.0
    s = np.where(mx > 1e-6, df / np.maximum(mx, 1e-6), 0.0)
    return h, s, mx


def hsv_to_rgb(h, s, v):
    h6 = (h % 360.0) / 60.0
    i = np.floor(h6).astype(np.int32) % 6
    f = h6 - np.floor(h6)
    p = v * (1.0 - s)
    q = v * (1.0 - f * s)
    t = v * (1.0 - (1.0 - f) * s)
    r = np.choose(i, [v, q, p, p, t, v])
    g = np.choose(i, [t, v, v, q, p, p])
    b = np.choose(i, [p, p, t, v, v, q])
    return np.stack([r, g, b], axis=-1)


def recolor_hallowed_rgba(img):
    """Apply empirical 3U Jhen -> Hallowed Jhen royal amethyst & moonlit platinum palette shift.
    Preserves alpha channel intact for BC3/BC4 +A masks.
    """
    out = img.copy()
    rgb = img[..., :3].astype(np.float32) / 255.0
    h, s, v = rgb_to_hsv(rgb)
    nh, ns, nv = h.copy(), s.copy(), v.copy()

    # 1. Azure/Cyan/Blue Jhen scales (135..255 deg) -> Royal Amethyst Purple (~278 deg)
    m_blue = (s > 0.14) & (h >= 135.0) & (h <= 255.0)
    nh[m_blue] = 278.0 + (h[m_blue] - 210.0) * 0.25
    ns[m_blue] = np.clip(s[m_blue] * 1.08 + 0.05, 0.0, 0.92)
    nv[m_blue] = np.clip(v[m_blue] * 1.06, 0.0, 1.0)

    # 2. Crimson/Red lacquer (320..360 or 0..18 deg) -> Deep Hallowed Plum-Violet (~292 deg)
    m_red = (s > 0.18) & ((h >= 320.0) | (h <= 18.0))
    nh[m_red] = 292.0
    ns[m_red] = np.clip(s[m_red] * 0.90, 0.0, 0.85)
    nv[m_red] = np.clip(v[m_red] * 0.96, 0.0, 1.0)

    # 3. Sandy-brown carapace & warm bronze (18..62 deg):
    #    - Darker/mid carapace (v < 0.62) -> deep Hallowed plum-violet carapace (matching em085/one046)
    #    - Bright gold/ivory trim (v >= 0.62) -> cool moonlit pale silver-gold
    m_warm_dark = (s > 0.18) & (h > 18.0) & (h <= 62.0) & (v < 0.62)
    nh[m_warm_dark] = 276.0
    ns[m_warm_dark] = np.clip(s[m_warm_dark] * 0.62 + 0.06, 0.0, 0.68)
    nv[m_warm_dark] = np.clip(v[m_warm_dark] * 0.96, 0.0, 1.0)

    m_warm_hi = (s > 0.18) & (h > 18.0) & (h <= 62.0) & (v >= 0.62)
    nh[m_warm_hi] = 265.0
    ns[m_warm_hi] = np.clip(s[m_warm_hi] * 0.32, 0.0, 0.35)
    nv[m_warm_hi] = np.clip(v[m_warm_hi] * 1.04, 0.0, 1.0)

    new_rgb = np.clip(hsv_to_rgb(nh, ns, nv) * 255.0 + 0.5, 0, 255).astype(np.uint8)
    out[..., :3] = new_rgb
    return out


def convert_cafe_texture_recolor(data, *, recolor=False):
    """Convert Cafe TEX -> GU Switch TEX, optionally applying Hallowed Jhen purple recolor."""
    if not recolor:
        return bjg.convert_cafe_texture(data)
    _, image = bjg.material3u.texture(SimpleNamespace(read_bytes=lambda: data))
    image = recolor_hallowed_rgba(image)
    fmt = {11: 'bc1', 12: 'bc3'}[data[13]]
    full = bytearray(bjg.tex.encode_gu(image, fmt))
    if fmt == 'bc1':
        return bytes(full), None
    h = bjg.tex.parse(full)
    layout = bjg.tex.gu_layout(h['width'], h['height'], h['mips'], fmt)
    blocks, offsets = bytearray(), []
    for w, height, bpp, bh, off, size in layout:
        bc3 = bjg.tex.deswizzle(h['data'][off:off + size], w, height, bpp, bh)
        offsets.append(len(blocks))
        blocks += bjg.tex.swizzle(bc3[:, :, :8], 8, bh)
    mask = bjg.tex.gu_header(h['width'], h['height'], h['mips'], bjg.tex.GU_FMT['bc4'],
                             offsets, len(blocks)) + blocks
    return bytes(full), mask


def rotate_cafe_mod_z180(cafe):
    """Proper 180-degree rotation around Z ((x,y,z)->(-x,-y,z), det=+1) on a 1-bone Cafe MOD230
    so 3U SnS kodachi (one046 / one014) aligns its curved cutting edge to GU Dual Blades (+X).
    Note: Cafe MOD230 stores vertex positions as normalized [0,1] fractions u = (world - aabb_min) / L,
    so rotating world -> -world with aabb_min' = -aabb_max maps u -> (aabb_max - aabb_min) / L - u.
    """
    buf = bytearray(cafe)
    nb, nm, nt, nv = struct.unpack_from('>3HI', buf, 6)
    ng, ns, ob, og, on, om, ov, oi = struct.unpack_from('>8I', buf, 32)
    assert nb == 1
    cx, cy, cz, cr, x0, y0, z0, w0, x1, y1, z1, w1 = struct.unpack_from('>12f', buf, 64)
    L = struct.unpack_from('>f', buf, ob + 88 * nb)[0]
    span_x = (x1 - x0) / L
    span_y = (y1 - y0) / L
    # Rotate sphere center & AABB X/Y in header[64..112]
    struct.pack_into('>12f', buf, 64, -cx, -cy, cz, cr, -x1, -y1, z0, w0, -x0, -y0, z1, w1)
    # Keep bone 0 invbind quantization offset (ob + 88*nb + 48) in sync with rotated AABB min!
    struct.pack_into('>3f', buf, ob + 88 * nb + 48, -x1, -y1, z0)
    # Rotate normalized vertex positions u_x/u_y, signed normals, and signed tangents
    for i in range(nm):
        dm, n, layout, flags, start, stream, fmt, at, size, base, *_ = \
            struct.unpack_from('>HH8IBBHHHI', buf, om + 48 * i)
        stride = (flags >> 8) & 255
        vbase = ov + stream + start * stride
        for vi in range(n):
            p = vbase + vi * stride
            ux, uy = struct.unpack_from('>2f', buf, p)
            struct.pack_into('>2f', buf, p, span_x - ux, span_y - uy)
            # Signed byte normal at p+12..p+14
            nx, ny = struct.unpack_from('>2b', buf, p + 12)
            struct.pack_into('>2b', buf, p + 12, max(-127, -nx), max(-127, -ny))
            # Signed byte tangent at p+28..p+30 when stride >= 32
            if stride >= 32:
                tx, ty = struct.unpack_from('>2b', buf, p + 28)
                struct.pack_into('>2b', buf, p + 28, max(-127, -tx), max(-127, -ty))
    return bytes(buf)


def build_hallowed_armor_json(data3u):
    equipments = []
    for s in HALLOWED_ARMOR_SERIES:
        sid = s['id']
        sex = s['sex']
        gender = 'male' if sex == 'm' else 'female'
        offsets = HALLOWED_ARMOR_3U_OFFSETS[sid]
        for part, (slot, off) in enumerate(zip(bjg.ARMOR_PARTS, offsets)):
            row = data3u[off : off + 24]
            assert row[2 + (sex == 'f')] == s['model'], (sid, part, row.hex())
            res = list(struct.unpack_from('5b', row, 8))
            assert res == s['resistances'], (sid, part, res)
            slots = int(row[13])
            skills = [[HALLOWED_SKILL_3U_TO_GU[k], int(v)] for k, v in struct.iter_unpack('>Bb', row[14:]) if v]
            chS_name = s['chS_prefix'] + bjg.ARMOR_PART_SUFFIX[part]
            assert '・' not in chS_name and '·' not in chS_name, chS_name
            eng_name = f"{s['eng_prefix']} {bjg.ARMOR_ENG_SUFFIX[s['blade']][part]}"
            chS_desc = bjg.format_desc(HALLOWED_ARMOR_PART_DESC[part], 19)
            eng_desc = f"Armor crafted from Hallowed Jhen Mohran materials ({s['eng_prefix']})."

            archive_rel = f'arc\\jhen\\armor\\{sex}{sid}\\{slot}'
            model_rel = f'player\\mod\\jhen\\{sex}_{slot}_{sid}'

            entry = dict(
                id=sid,
                part=part,
                slots=slots,
                skills=skills,
                name=dict(chS=chS_name, chT=chS_name, eng=eng_name, default=eng_name),
                details=dict(chS=chS_desc, chT=chS_desc, eng=eng_desc, default=eng_desc),
                forge_recipe=dict(materials=HALLOWED_ARMOR_FORGE_RECIPES[part], keys=[2, 0, 0, 0]),
                archive={gender: archive_rel},
                model={gender: model_rel},
            )
            if part == 0:
                extras = [None, None, [6133, 2], [6132, 2], [6134, 2]]
                levels = []
                for lv, defn in enumerate(s['defense'], 1):
                    lv_obj = dict(defense=defn, limit=(lv > 4))
                    if lv < 6:
                        mats = [[351 if lv == 1 else 352, 1]]
                        if extras[lv - 1]:
                            mats.append(extras[lv - 1])
                        lv_obj['upgrade_recipe'] = dict(materials=mats)
                    levels.append(lv_obj)
                entry.update(
                    sort_id=sid,
                    rarity=10,
                    price=12000,
                    levels=levels,
                    resistances=res,
                    male_wearable=(sex == 'm'),
                    female_wearable=(sex == 'f'),
                    blade_wearable=s['blade'],
                    gunner_wearable=(not s['blade']),
                    symbol_color=1,
                    male_color=[0, 0, HALLOWED_COLOR_INDEX],
                    female_color=[0, 0, HALLOWED_COLOR_INDEX],
                    male_sound=s['male_sound'],
                    female_sound=s['female_sound'],
                )
            equipments.append(entry)
    return dict(equipments=equipments)


def build_hallowed_weapon_arc(wua, pkg, names3u, spec, env_w016_raw):
    nn, src_nn, src_m, mid, pref = spec['nn'], spec['src_nn'], spec['src_model'], spec['model_id'], spec['prefix']
    recolor = spec.get('recolor', False)
    dual_from_sns = spec.get('dual_from_sns', False)

    src_arc = next(p for p in wua.files if p.endswith(f'/weapon/mod/w{src_nn:02d}/w{src_nn:02d}_{src_m:02d}.arc'))
    raw = [(e['name'], int(e['kind'], 16), bjg.arc3u.extract(wua, src_arc, e)) for e in bjg.arc3u.entries(wua, src_arc)]
    folder = f'weapon\\w{nn:02d}\\{pref}{mid:03d}'

    textures = {}
    tex_by_src = {}
    for n, k, b in raw:
        if k != bjg.TEX_TYPE:
            continue
        base_name = n.split('\\')[-1]
        if base_name.startswith('env_'):
            # Use authentic 3U Hallowed Jhen violet env_w016_BM on recolored weapons for crystal sheen
            src_env = env_w016_raw if (recolor and env_w016_raw is not None) else b
            target = f'{folder}\\{base_name}'
            gu_tex, mask = convert_cafe_texture_recolor(src_env, recolor=False)
        else:
            target = f'{folder}\\{pref}{mid:03d}_BM'
            gu_tex, mask = convert_cafe_texture_recolor(b, recolor=recolor)
        textures[target] = gu_tex
        tex_by_src[n] = len(textures)
        if mask is not None:
            textures[target + '+A'] = mask
            tex_by_src[n + '+A'] = len(textures)

    src_mrls = {n: b for n, k, b in raw if k == bjg.MRL_TYPE}
    mod_entries = [(n, b) for n, k, b in raw if k == bjg.MOD_TYPE]
    rows = [(n, bjg.TEX_TYPE, d) for n, d in textures.items()]

    primary_model = None
    offhand_model = None
    stats = []

    if dual_from_sns:
        # Take authentic 3U Hallowed Jhen kodachi blade (one046), skip shield (sld046),
        # rotate 180 deg around Z to align with GU Dual Blades (+X edge), emit sou_l & sou_r
        blade_name, blade_blob = next((n, b) for n, b in mod_entries if 'one' in n.split('\\')[-1])
        rot_blob = rotate_cafe_mod_z180(blade_blob)
        mod_blob, parsed = bjg.convert_cafe_mod(rot_blob, is_armor=False)
        names = parsed['material_names']
        src_mrl = src_mrls[blade_name]
        maps, mrows = bjg.parse_cafe_mrl(src_mrl)
        by_hash = {r[1]: r for r in mrows}

        mrl_specs = []
        for nm in names:
            row = by_hash[bjg.mrl_build.name_hash(nm)]
            rs, bias = bjg.decode_rs(names3u, row[5])
            alb_i = struct.unpack_from('>I', src_mrl, row[13] + 28)[0]
            alb_src = maps[alb_i - 1]
            sph_i = struct.unpack_from('>I', src_mrl, row[13] + 52)[0] if row[13] + 56 <= len(src_mrl) else 0
            has_env = (1 <= sph_i <= len(maps)) and ('env_' in maps[sph_i - 1])
            role = bjg.weapon_role(nm, has_env)
            alb_idx = tex_by_src[alb_src]
            spec_idx = tex_by_src.get(alb_src + '+A', alb_idx)
            slots = dict(tAlbedoMap=alb_idx, tSpecularMap=spec_idx)
            if role == 'env':
                slots['tSphereMap'] = tex_by_src[maps[sph_i - 1]]
            extra = dict(bias=bias)
            if role == 'cutout' and (row[7] & 8):
                extra['alpha_ref'] = (row[7] >> 16) & 255
            mrl_specs.append((nm, 'jhen_wep_' + role, slots, (rs,), {}, extra))

        mrl_blob = bjg.mrl_build.build(pkg, mrl_specs, list(textures))
        disk_mrl = bjg.mrl.read(mrl_blob)
        assert disk_mrl['textures'] == [(bjg.TEX_TYPE, tn) for tn in textures]
        assert [m['name'] for m in disk_mrl['mats']] == [bjg.mrl_build.name_hash(n) for n in names]

        # Sanity-check decoded 3D vertex extents so rotated mesh can never collapse
        L = parsed['invbind'][0][0]
        mn = parsed['invbind'][0][12:15]
        pts = []
        for x in parsed['mesh_list']:
            if x['fmt'] == 0x14D40022:
                vo = parsed['offsets']['vb'] + x['streamOff'] + x['vertexStart'] * 28
                for vi in range(x['numVertices']):
                    vx, vy, vz = struct.unpack_from('<3h', mod_blob, vo + vi * 28)
                    pts.append((vx / 32767.0 * L + mn[0], vy / 32767.0 * L + mn[1], vz / 32767.0 * L + mn[2]))
        arr = np.array(pts)
        span = arr.max(0) - arr.min(0)
        assert span[0] > 20.0 and span[1] > 15.0 and span[2] > 100.0, f'Collapsed dual-blade geometry: {span}'

        primary_model = f'{folder}\\sou_l{mid:03d}'
        offhand_model = f'{folder}\\sou_r{mid:03d}'
        # Match GU/Lucent/Abyssal w11 ARC order: TEX..., MRL_L, MOD_L, MRL_R, MOD_R
        for out_path in (primary_model, offhand_model):
            rows.append((out_path, bjg.MRL_TYPE, mrl_blob))
            rows.append((out_path, bjg.MOD_TYPE, mod_blob))
            stats.append(dict(path=out_path, bones=parsed['bones'], vertices=parsed['vertices'], mats=len(names)))
        packed = bjg.arcpack.build(rows)
        assert bjg.arcpack.read(packed)[1] == rows
        return packed, primary_model, offhand_model, stats
    else:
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

            mod_blob, parsed = bjg.convert_cafe_mod(src_mod_blob, is_armor=False)
            names = parsed['material_names']
            src_mrl = src_mrls[src_mod_name]
            maps, mrows = bjg.parse_cafe_mrl(src_mrl)
            by_hash = {r[1]: r for r in mrows}

            mrl_specs = []
            for nm in names:
                row = by_hash[bjg.mrl_build.name_hash(nm)]
                rs, bias = bjg.decode_rs(names3u, row[5])
                alb_i = struct.unpack_from('>I', src_mrl, row[13] + 28)[0]
                alb_src = maps[alb_i - 1]
                sph_i = struct.unpack_from('>I', src_mrl, row[13] + 52)[0] if row[13] + 56 <= len(src_mrl) else 0
                has_env = (1 <= sph_i <= len(maps)) and ('env_' in maps[sph_i - 1])
                role = bjg.weapon_role(nm, has_env)
                alb_idx = tex_by_src[alb_src]
                spec_idx = tex_by_src.get(alb_src + '+A', alb_idx)
                slots = dict(tAlbedoMap=alb_idx, tSpecularMap=spec_idx)
                if role == 'env':
                    slots['tSphereMap'] = tex_by_src[maps[sph_i - 1]]
                extra = dict(bias=bias)
                if role == 'cutout' and (row[7] & 8):
                    extra['alpha_ref'] = (row[7] >> 16) & 255
                mrl_specs.append((nm, 'jhen_wep_' + role, slots, (rs,), {}, extra))

            mrl_blob = bjg.mrl_build.build(pkg, mrl_specs, list(textures))
            rows.append((out_path, bjg.MRL_TYPE, mrl_blob))
            rows.append((out_path, bjg.MOD_TYPE, mod_blob))

            disk_mrl = bjg.mrl.read(mrl_blob)
            assert disk_mrl['textures'] == [(bjg.TEX_TYPE, tn) for tn in textures]
            assert [m['name'] for m in disk_mrl['mats']] == [bjg.mrl_build.name_hash(n) for n in names]
            for mat, (_, _, slots, *_) in zip(disk_mrl['mats'], mrl_specs):
                assert {a: v for a, t, v in mat['params'] if t == 3} == slots

            stats.append(dict(path=out_path, bones=parsed['bones'], vertices=parsed['vertices'], mats=len(names)))

    # Strict ARC ordering: all TEX, then all MRL, then all MOD
    tex_rows = [r for r in rows if r[1] == bjg.TEX_TYPE]
    mrl_rows = [r for r in rows if r[1] == bjg.MRL_TYPE]
    mod_rows = [r for r in rows if r[1] == bjg.MOD_TYPE]
    ordered = tex_rows + mrl_rows + mod_rows
    packed = bjg.arcpack.build(ordered)
    assert bjg.arcpack.read(packed)[1] == ordered

    return packed, primary_model, offhand_model, stats


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--out', type=Path, default=DEFAULT_OUT)
    args = parser.parse_args()
    out_root = args.out
    out_root.mkdir(parents=True, exist_ok=True)

    wua = bjg.arc3u.Wua()
    data3u = bjg.read_3u_data(wua)
    names3u = bjg.build_m2_005.shader_names(wua.read(bjg.pm.SHADER), '>', 32, 44)
    pkg = bjg.register_templates()

    # Extract authentic 3U Hallowed Jhen purple env map (env_w016_BM) from w01_46.arc
    w01_46 = next(p for p in wua.files if p.endswith('/weapon/mod/w01/w01_46.arc'))
    env_w016_raw = next(
        bjg.arc3u.extract(wua, w01_46, e)
        for e in bjg.arc3u.entries(wua, w01_46)
        if int(e['kind'], 16) == bjg.TEX_TYPE and 'env_w016' in e['name']
    )

    report = dict(armor=[], weapons=[])

    # 1. Build 20 Hallowed Jhen armor ARCs + hallowed-jhen.json
    armor_json = build_hallowed_armor_json(data3u)
    for s in HALLOWED_ARMOR_SERIES:
        sid, sex, mid = s['id'], s['sex'], s['model']
        for part, slot in enumerate(bjg.ARMOR_PARTS):
            archive_rel = f'arc/jhen/armor/{sex}{sid}/{slot}.arc'
            model_rel = f'player\\mod\\jhen\\{sex}_{slot}_{sid}'
            packed, meta = bjg.build_armor_part(wua, pkg, names3u, sex, mid, slot, archive_rel, model_rel)
            dst = out_root / archive_rel
            dst.parent.mkdir(parents=True, exist_ok=True)
            dst.write_bytes(packed)
            report['armor'].append(dict(
                id=sid, part=part, name=s['chS_prefix'] + bjg.ARMOR_PART_SUFFIX[part],
                archive=archive_rel, bytes=len(packed),
                sha256=hashlib.sha256(packed).hexdigest(), **meta,
            ))
            print(f'[ARMOR] {sid} {sex}_{slot:4s} -> {archive_rel} ({len(packed):7d} B, v={meta["vertices"]}, mats={meta["mats"]})')

    armor_json_path = out_root / 'table/equipment/armor/hallowed-jhen.json'
    armor_json_path.parent.mkdir(parents=True, exist_ok=True)
    armor_json_path.write_text(json.dumps(armor_json, ensure_ascii=False, indent=2) + '\n', 'utf-8')
    print(f'[JSON]  {armor_json_path.relative_to(out_root)} ({len(armor_json["equipments"])} parts)')

    # 2. Build 7 Hallowed Jhen weapon ARCs + 7 wXX.json
    for spec in HALLOWED_WEAPONS:
        nn = spec['nn']
        archive_rel_bs = f'arc\\weapon\\hallowed-jhen\\w{nn:02d}\\model'
        archive_rel_fs = f'arc/weapon/hallowed-jhen/w{nn:02d}/model.arc'
        packed, primary_model, offhand_model, stats = build_hallowed_weapon_arc(wua, pkg, names3u, spec, env_w016_raw)
        dst = out_root / archive_rel_fs
        dst.parent.mkdir(parents=True, exist_ok=True)
        dst.write_bytes(packed)

        wjson = bjg.build_weapon_json(spec, archive_rel_bs, primary_model, offhand_model)
        jpath = out_root / f'table/equipment/hallowed-jhen/w{nn:02d}.json'
        jpath.parent.mkdir(parents=True, exist_ok=True)
        jpath.write_text(json.dumps(wjson, ensure_ascii=False, indent=2) + '\n', 'utf-8')
        report['weapons'].append(dict(
            weapon=nn, name=spec['name_chS'], id=spec['id'], model_id=spec['model_id'],
            archive=archive_rel_fs, primary_model=primary_model, offhand_model=offhand_model,
            bytes=len(packed), sha256=hashlib.sha256(packed).hexdigest(), parts=stats,
        ))
        print(f'[WEAP]  w{nn:02d} {spec["name_chS"]} -> {archive_rel_fs} ({len(packed):7d} B, model={primary_model}, offhand={offhand_model})')

    # 3. Also build Jhen Mohran Dual Blades (w11, id=240, model_id=320, 峯山大太刀)
    jspec = JHEN_DUAL_BLADES_SPEC
    j_arc_bs = 'arc\\weapon\\jhen-mohran\\w11\\model'
    j_arc_fs = 'arc/weapon/jhen-mohran/w11/model.arc'
    packed, p_mod, o_mod, j_stats = build_hallowed_weapon_arc(wua, pkg, names3u, jspec, env_w016_raw)
    dst = out_root / j_arc_fs
    dst.parent.mkdir(parents=True, exist_ok=True)
    dst.write_bytes(packed)
    jwjson = bjg.build_weapon_json(jspec, j_arc_bs, p_mod, o_mod)
    jjpath = out_root / 'table/equipment/jhen-mohran/w11.json'
    jjpath.parent.mkdir(parents=True, exist_ok=True)
    jjpath.write_text(json.dumps(jwjson, ensure_ascii=False, indent=2) + '\n', 'utf-8')
    report['weapons'].append(dict(
        weapon=11, name=jspec['name_chS'], id=jspec['id'], model_id=jspec['model_id'],
        archive=j_arc_fs, primary_model=p_mod, offhand_model=o_mod,
        bytes=len(packed), sha256=hashlib.sha256(packed).hexdigest(), parts=j_stats,
    ))
    print(f'[WEAP]  w11 {jspec["name_chS"]} -> {j_arc_fs} ({len(packed):7d} B, model={p_mod}, offhand={o_mod})')

    rep_path = out_root.parent / 'hallowed-gear-report.json'
    rep_path.write_text(json.dumps(report, ensure_ascii=False, indent=2) + '\n', 'utf-8')
    print(f'\nDONE: {len(report["armor"])} armor ARCs + {len(report["weapons"])} weapon ARCs + 8 JSON manifests -> {out_root}')


if __name__ == '__main__':
    main()
