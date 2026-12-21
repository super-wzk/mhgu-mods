"""Build Hallowed Jhen Mohran (em013_07 / 0x070D, 3U em085) monster archive, Night Great Desert (m57d, 3U m20),
G★4 quest 10011499《沙海的大游宴！！》, icon 6067, items 6132-6135, and C header jhen_hallowed_gen.h.

Reuses the proven Jhen Mohran (em013_10 / m56d) conversion pipeline.
"""

import copy
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import struct
import sys
import zlib

import numpy as np
from PIL import Image

sys.dont_write_bytecode = True

REPO = Path(__file__).resolve().parents[2]
WORK = Path(os.environ['MHGU_ROOT']) if os.environ.get('MHGU_ROOT') else REPO
JHEN_TOOLS = Path(os.environ.get('MHGU_JHEN_TOOLS', str(WORK / 'port-lab/jhen-mohran/tools')))
PLUGIN = REPO / 'plugins/em013-06-jhen-mohran'
WR06_JHEN = Path(os.environ.get('MHGU_JHEN_BASE_ROMFS', str(PLUGIN / 'romfs/nativeNX')))
OUT_STAGE = Path(os.environ.get('MHGU_HALLOWED_STAGE_OUT', str(WORK / 'port-lab/jhen-cl01/hallowed-stage/romfs/nativeNX')))
TEMP_DIR = Path(os.environ.get('MHGU_HALLOWED_TEMP_DIR', str(WORK / 'port-lab/jhen-cl01/hallowed-stage/work')))

sys.path.insert(0, str(JHEN_TOOLS))
from bridge import GU_ROMFS, MH3U_KIT, WATER
for _fb in (
    WORK / 'git-publish/mhgu/port-lab/tainted-sea/tools',
    WORK / 'git-publish/mhgu/port-lab/water-combat/tools',
):
    if _fb.exists() and str(_fb) not in sys.path:
        sys.path.append(str(_fb))
import arc3u
import arcpack
from sandship_audio import area_audio_rows, monster_audio
from sandship_resources import CARRY_BANK, bind_spawn, carry_bank
import common
import convert_map_assets as cv
import lmt
import mod
import mrl
import quest4u
import sdl
import tex

import build_monster_em025 as bm
import build_stage_m06 as bs
import assemble_stage_m26d as astg
import extract_3u_jhen_motion_and_tables as ex_mot
import prepare_jhen_actor_lights as pal
from assemble_stage import ordered, add_track
from audit_scene_r48 import std_layout
from prepare_dire_materials_and_rewards import cn_lines

QID = 10011499
SPECIES_ID = 0x070D  # 1805
ICON_ID = 6067

# Hallowed Jhen exclusive materials (6132-6135); shared G-rank mats use existing 6123/6124/6125/6130/6131
HALLOWED_ITEMS = [
    dict(
        id=6132,
        chS='灵山龙的重苍鳞',
        eng='H.Jhen Shard',
        desc_chS='覆盖着灵山龙躯体的深紫色厚重鳞片。\r\n在满月光辉的映照下，会折射出宛如星\r\n辰大海般的神秘光芒。',
        desc_eng='A Hallowed Jhen Mohran scale symbolizing mystical power.',
        donor_jhen_id=6121,
        icon_color=7,  # purple/violet
        sort_id=2901,
        sell_price=6800,
    ),
    dict(
        id=6133,
        chS='灵山龙的重岩壳',
        eng='H.Jhen Rockskin',
        desc_chS='潜行于大沙漠最深层、承受着惊人沙压\r\n而形成的超硬甲壳。表面附着着闪耀紫\r\n光的矿物质结晶。',
        desc_eng='Hallowed Jhen Mohran plate symbolizing mystical power.',
        donor_jhen_id=6120,
        icon_color=7,
        sort_id=2902,
        sell_price=5900,
    ),
    dict(
        id=6134,
        chS='灵山龙的重腕甲',
        eng='H.Jhen Allbrace',
        desc_chS='能够在深层沙海中自由穿梭的灵山龙前\r\n肢甲壳。其硬度远超普通钢铁，是打造\r\n顶级重装防具的绝佳素材。',
        desc_eng='A Hallowed Jhen Mohran brace symbolizing mystical power.',
        donor_jhen_id=6122,
        icon_color=7,
        sort_id=2903,
        sell_price=7200,
    ),
    dict(
        id=6135,
        chS='灵水晶',
        eng='Ghostly Quartz',
        desc_chS='仅在灵山龙背部析出的神秘紫色结晶。\r\n由深层沙砾中的石英质与灵山龙体液融\r\n合而成，具有极高的研究与收藏价值。',
        desc_eng='Legendary ore mined from a Hallowed Jhen Mohran.',
        donor_jhen_id=6130,
        icon_color=7,
        sort_id=2904,
        sell_price=8400,
    ),
]

QUEST_TEXT = {
    'chS': [
        '沙海的大游宴！！',
        '沙漠之民',
        '平时潜伏在深层沙海中的神秘紫色巨龙，\r\n唯有在满月之夜才会浮上沙面！\r\n当皎洁的月光洒满它背负的灵水晶时，\r\n整片大沙漠都会化作璀璨夺目的盛宴舞台……\r\n猎人们啊，快驾起击龙船，\r\n来参加这场一生难忘的沙海大游宴吧！',
        '无',
        '讨伐1头灵山龙',
        '报酬金为零、击龙船耐久度归零或时间到',
        '无',
    ],
    'chT': [
        '沙海的大遊宴！！',
        '沙漠之民',
        '平時潛伏在深層沙海中的神秘紫色巨龍，\r\n唯有在滿月之夜才會浮上沙面！\r\n當皎潔的月光灑滿它背負的靈水晶時，\r\n整片大沙漠都會化作璀璨奪目的盛宴舞台……\r\n獵人們啊，快駕起擊龍船，\r\n來參加這場一生難忘的沙海大遊宴吧！',
        '無',
        '討伐1頭靈山龍',
        '報酬金為零、擊龍船耐久度歸零或時間到',
        '無',
    ],
    'eng': [
        'The Floating Mountain',
        'Desert Folk',
        'A mysterious violet elder dragon rises only beneath\r\nthe full moon! When moonlight bathes its Ghostly\r\nQuartz, the Great Desert turns into a grand stage.\r\nBoard the Dragonship for an unforgettable feast!',
        'None',
        'Slay a Hallowed Jhen Mohran',
        'Reward hits 0, the Dragonship is destroyed,\r\nor time expires.',
        'None',
    ],
}


def sha(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


def crc32_raw(s: str) -> int:
    return zlib.crc32(s.encode('ascii')) ^ 0xFFFFFFFF


def emit(rel: str, blob: bytes):
    p = OUT_STAGE / rel
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_bytes(blob)
    return p


def build_hallowed_items():
    jhen_items = json.loads((WR06_JHEN / 'table/item/jhen.json').read_text('utf-8'))['items']
    by_id = {it['id']: it for it in jhen_items}
    out_items = []
    for spec in HALLOWED_ITEMS:
        base = copy.deepcopy(by_id[spec['donor_jhen_id']])
        base['id'] = spec['id']
        base['sort_id'] = spec['sort_id']
        base['icon_color'] = spec['icon_color']
        base['sell_price'] = spec['sell_price']
        base['buy_price'] = spec['sell_price'] * 10
        base['name'] = {
            'eng': spec['eng'], 'fre': spec['eng'], 'ger': spec['eng'],
            'ita': spec['eng'], 'spa': spec['eng'],
            'chT': spec['chS'], 'chS': spec['chS'],
        }
        base['description'] = {
            'eng': spec['desc_eng'], 'fre': spec['desc_eng'], 'ger': spec['desc_eng'],
            'ita': spec['desc_eng'], 'spa': spec['desc_eng'],
            'chT': spec['desc_chS'], 'chS': spec['desc_chS'],
        }
        out_items.append(base)
    emit('table/item/hallowed_jhen.json', (json.dumps({'items': out_items}, ensure_ascii=False, indent=2) + '\n').encode('utf-8'))
    print(f'[ITEMS] table/item/hallowed_jhen.json ({len(out_items)} items: {[x["id"] for x in out_items]})')


def build_icon():
    src = WORK / 'icons/灵山龙.png'
    assert src.exists(), f'Missing icon {src}'
    tile = np.array(Image.open(src).convert('RGBA').resize((144, 144), Image.Resampling.LANCZOS))
    blob = tex.encode_gu(tile, 'rgba8', 1)
    emit('GUI/jhen/species/em013_07.tex', blob)
    print(f'[ICON]  GUI/jhen/species/em013_07.tex ({len(blob)} B)')


def extract_root_curve_gu_lmt(gu_lmt: bytes, slot: int):
    """Extract frame count, loop_frame, and bone-255 3D root-motion keys (sampled every 4 frames) from GU LMT v67."""
    anims = lmt.anims(gu_lmt)
    off = anims[slot] if slot < len(anims) else 0
    if not off:
        return 0, -1, []
    tr, tc, n_frames, loop_u32 = struct.unpack_from('<4I', gu_lmt, off)
    loop_frame = -1 if loop_u32 == 0xFFFFFFFF else int(loop_u32)
    root_samples = []
    for ti in range(tc):
        to = tr + 36 * ti
        codec, use, jtype, bone_id = gu_lmt[to : to + 4]
        if bone_id == 255 and use == 4:
            sampled, has_motion = ex_mot.decode_lmt_track_xyz(gu_lmt, to, n_frames)
            if has_motion:
                for f in range(0, n_frames, 4):
                    root_samples.append((f, sampled[f]))
                if n_frames > 0 and (n_frames - 1) % 4 != 0:
                    root_samples.append((n_frames - 1, sampled[n_frames - 1]))
            break
    return n_frames, loop_frame, root_samples


def build_hallowed_enemy(wua):
    raw_dir = TEMP_DIR / 'em085_raw'
    raw_dir.mkdir(parents=True, exist_ok=True)
    e85 = next(p for p in wua.files if p.endswith('/em085.arc'))
    ents = list(arc3u.entries(wua, e85))

    by_name_type = {}
    raw_tex_by_name = {}
    lmt_entries = []
    for r in ents:
        typ = int(r['kind'], 16)
        raw = arc3u.extract(wua, e85, r)
        local = raw_dir / f"{r['name'].replace('\\', '__')}.{r['kind']}"
        local.write_bytes(raw)
        by_name_type[(r['name'], typ)] = (local, raw)
        if typ == common.TEX_HASH:
            raw_tex_by_name[r['name']] = raw
        elif typ == common.LMT_HASH:
            lmt_entries.append((r['name'], local, raw))

    # 1. Convert main em085 MOD (44 bones, 41 meshes, 4 materials, hiding 0xE4C0 / group>=100 collision proxy meshes)
    main_mod_local, _ = by_name_type[(r'enemy\em085\mod\em085', common.MOD_HASH)]
    gu_mod, parsed_mod, main_bone_ids, mod_stat = bm.convert_enemy_mod_3u(main_mod_local)
    gu_mod_buf = bytearray(gu_mod)
    omesh = parsed_mod['offsets']['meshes']
    hidden_proxy = 0
    for idx, m in enumerate(parsed_mod['mesh_list']):
        if m['group'] >= 100 or m['drawMode'] == 0xE4C0:
            d1_off = omesh + 48 * idx + 8
            d1 = struct.unpack_from('<I', gu_mod_buf, d1_off)[0]
            struct.pack_into('<I', gu_mod_buf, d1_off, d1 & ~1)
            hidden_proxy += 1
    gu_mod = bytes(gu_mod_buf)
    parsed_mod = mod.parse(gu_mod)
    assert hidden_proxy >= 9 and all(m['visible'] == 0 for m in parsed_mod['mesh_list'] if m['group'] >= 100)
    print(f'[EM085] MOD converted: bones={parsed_mod["bones"]}, meshes={len(parsed_mod["mesh_list"])}, mats={len(parsed_mod["material_names"])}, hidden_proxy={hidden_proxy}')

    # 2. Convert main em085 MRL + 5 textures (with BC2-safe decode + specular mask audit)
    _, main_mrl_raw = by_name_type[(r'enemy\em085\mod\em085', common.MRL_HASH)]
    tex_tmp = TEMP_DIR / 'em085_tex'
    tex_tmp.mkdir(parents=True, exist_ok=True)
    gu_mrl, main_tex_rows, spec_audit, _ = bm.convert_enemy_mrl(main_mrl_raw, gu_mod, raw_tex_by_name, tex_tmp)
    # Rename texture paths inside gu_mrl & main_tex_rows from em013_00 -> em013_07 (isolated species textures!)
    mrl_renamed = gu_mrl.replace(b'enemy\\em013\\em013_00\\mod\\em013_00', b'enemy\\em013\\em013_07\\mod\\em013_07')
    assert len(mrl_renamed) == len(gu_mrl)
    gu_mrl = mrl_renamed
    renamed_tex_rows = [
        (n.replace(r'enemy\em013\em013_00\mod\em013_00', r'enemy\em013\em013_07\mod\em013_07'), t, d)
        for n, t, d in main_tex_rows
    ]
    print(f'[EM085] MRL+TEX converted: {len(renamed_tex_rows)} textures, {len(mrl.read(gu_mrl)["mats"])} mats')

    # 3. Convert 3 LMT banks (mot_em085_000 / 100 / 200) cleanly WITHOUT letting bank 100 overwrite bank 000 clips 50/51/52!
    lmt_converted = []
    max_slot = 0
    for lname, local, raw in sorted(lmt_entries):
        gu_lmt, _ = bm.convert_3u_lmt_to_gu(raw, main_bone_ids)
        m_base = re.search(r'_(\d{3})$', lname)
        base = int(m_base.group(1)) if m_base else 0
        anims = lmt.anims(gu_lmt)
        non_empty = [i for i, a in enumerate(anims) if a]
        if non_empty:
            max_slot = max(max_slot, base + max(non_empty))
        lmt_converted.append((lname, base, gu_lmt, non_empty))

    logical_count = max_slot + 1
    merged_lmt = struct.pack('<4sHH', b'LMT\0', 67, logical_count) + bytes(4 * logical_count)
    for lname, base, gu_lmt, non_empty in lmt_converted:
        pairs = [(s, base + s) for s in non_empty]
        if pairs:
            merged_lmt = lmt.splice(merged_lmt, gu_lmt, pairs)

    # Extract exact clip metadata & root motion for Hallowed-new clips 50, 51, 52, 120, 121!
    hallowed_clips = {}
    for cid in (50, 51, 52, 120, 121):
        nf, lf, keys = extract_root_curve_gu_lmt(merged_lmt, cid)
        hallowed_clips[cid] = (nf, lf, keys)
        print(f'[EM085] LMT clip {cid:3d}: frames={nf}, loop={lf}, root_keys={len(keys)}')
    assert hallowed_clips[50][0] == 61 and hallowed_clips[51][0] == 1099 and hallowed_clips[52][0] == 59
    assert hallowed_clips[120][0] == 209 and hallowed_clips[121][0] == 471

    # 4. Patch em013_10_dttune -> em013_07_dttune with exact 3U em085 hitzones + 19500 base HP (+5.4% over Jhen 18500)
    _, st85 = by_name_type[(r'enemy\em085\em_status00', int('4dee8265', 16))]
    em06_rows = arcpack.read((WR06_JHEN / 'arc/enemy/em013_10.arc').read_bytes())[1]
    dtt_orig = next(b for n, t, b in em06_rows if n.endswith('em013_10_dttune'))
    dtt_new = bytearray(dtt_orig)
    assert struct.unpack_from('<H', dtt_new, 56)[0] == 18500
    struct.pack_into('<H', dtt_new, 56, 19500)  # G4 slightly stronger than Jhen's 18500
    # Copy exact 7x10 hitzone rows from 3U em085 em_status00[224..294] into GU dttune[142..212]
    assert dtt_new[142:150] == bytes([18, 18, 18, 0, 5, 15, 5, 15])
    dtt_new[142:212] = st85[224:294]
    print(f'[EM085] dttune patched: base_hp=19500 (vs 18500), 7 hitzone rows copied from 3U em085')

    # 5. Patch hagi_s4_em013_10 -> hagi_s4_em013_07 (replace Jhen carve items with Hallowed Jhen items)
    hagi_orig = next(b for n, t, b in em06_rows if n.endswith('hagi_s4_em013_10'))
    hagi_new = bytearray(hagi_orig)
    # Map Jhen items -> Hallowed Jhen items in carve table:
    # 6120 (岩壳)->6133, 6121 (苍鳞)->6132, 6122 (腕甲)->6134, 6126/6127/6128->6132/6133/6134, 6130->6135
    hagi_map = {6120: 6133, 6121: 6132, 6122: 6134, 6126: 6132, 6127: 6133, 6128: 6134, 6130: 6135}
    for off in range(26, len(hagi_new), 4):
        iid = struct.unpack_from('<H', hagi_new, off + 2)[0]
        if iid in hagi_map:
            struct.pack_into('<H', hagi_new, off + 2, hagi_map[iid])

    # 6. Assemble em013_07.arc starting from proven em013_10.arc!
    # Drop old em013_00 model textures (em013_00_01..05) and replace with renamed_tex_rows (em013_07_*)
    final_rows = []
    # First insert our new em013_07 textures (respecting TEX -> MRL -> MOD order!)
    for tn, tt, td in renamed_tex_rows:
        final_rows.append((tn, tt, td))

    old_bank = b'sound\\se\\em\\em013_10\\snd_em013_10'
    new_bank = b'sound\\se\\em\\em013_07\\snd_em013_07'
    for n, t, b in em06_rows:
        # Skip old em013_00 body textures (replaced by em013_07_* above)
        if t == common.TEX_HASH and n.startswith(r'enemy\em013\em013_00\mod\em013_00_'):
            continue
        # Replace model, MRL, motion0, dttune, hagi
        if n == r'enemy\em013\em013_10\mod\em013_10' and t == common.MOD_HASH:
            final_rows.append((r'enemy\em013\em013_07\mod\em013_07', t, gu_mod))
            continue
        if n == r'enemy\em013\em013_10\mod\em013_10' and t == common.MRL_HASH:
            final_rows.append((r'enemy\em013\em013_07\mod\em013_07', t, gu_mrl))
            continue
        if n == r'enemy\em013\em013_10\mot\em013_10_0' and t == common.LMT_HASH:
            final_rows.append((r'enemy\em013\em013_07\mot\em013_07_0', t, merged_lmt))
            continue
        if n == r'enemy\dt_tune\em013_10_dttune':
            final_rows.append((r'enemy\dt_tune\em013_07_dttune', t, bytes(dtt_new)))
            continue
        if n == r'enemy\hagi\hagi_s4_em013_10':
            final_rows.append((r'enemy\hagi\hagi_s4_em013_07', t, bytes(hagi_new)))
            continue
        # Rename all remaining em013_10 species-owned slots to em013_07
        new_n = n.replace('em013_10', 'em013_07')
        new_b = b.replace(old_bank, new_bank) if old_bank in b else b
        final_rows.append((new_n, t, new_b))

    final_rows = monster_audio(final_rows, 7)
    arc_bytes = arcpack.build(final_rows)
    assert arcpack.read(arc_bytes)[1] == final_rows

    # Strict Rule 1.8 verification: verify every MRL texture exists in ARC & all 16 SDK ResourceSlots exist!
    paired = {(n, t): d for n, t, d in final_rows}
    dmrl = mrl.read(paired[(r'enemy\em013\em013_07\mod\em013_07', common.MRL_HASH)])
    for ttype, tname in dmrl['textures']:
        assert (tname, common.TEX_HASH) in paired, f'Missing MRL tex in em013_07.arc: {tname}'
    expected_16 = [
        (r'enemy\em013\em013_07\mod\em013_07', common.MOD_HASH),
        (r'enemy\em013\em013_07\mod\em013_07', 0x7CD0E77E),
        (r'enemy\em013\em013_07\mot\em013_07_0', common.LMT_HASH),
        (r'enemy\em013\em013_07\mot\em013_07_1', common.LMT_HASH),
        (r'enemy\em013\em013_07\mot\em013_07_2', common.LMT_HASH),
        (r'enemy\em013\em013_07\mot\em013_07_3', common.LMT_HASH),
        (r'sound\call\em\em013_07', 0x10EBE843),
        (r'sound\se\em\em013_07\snd_em013_07', 0x1BCC4966),
        (r'sound\se\em\em013_07\snd_em013_07', 0x15D782FB),
        (r'enemy\hit_data\em013_07_attackdata', 0x70BB64BA),
        (r'enemy\hit_data\em013_07_hitsize', 0x5653C1B0),
        (r'enemy\body_data\em013_07_bodydata', 0x1AC7B52D),
        (r'enemy\cam_body_data\em013_07_cambodydata', 0x1AC7B52D),
        (r'enemy\dt_base\em013_07_dtbase', 0x59D9C3DA),
        (r'enemy\dt_tune\em013_07_dttune', 0x48E8AC29),
        (r'enemy\dt_base\em013_07_dtbparts', 0x1BBC291E),
        (r'enemy\hagi\hagi_s4_em013_07', 0x33A84E14),
    ]
    for key in expected_16:
        assert key in paired, f'Missing slot in em013_07.arc: {key}'

    emit('arc/enemy/em013_07.arc', arc_bytes)
    print(f'[EM085] arc/enemy/em013_07.arc OK ({len(final_rows)} entries, {len(arc_bytes)} B, sha256={sha(arc_bytes)[:12]})')
    return hallowed_clips


def m20_resource_name(path: str) -> str:
    """Map 3U m06n / m20 resource paths into dedicated custom MapId 57 (m57d) namespace.
    mhgu-sdk 1559 strips the +100 night flag in quest_map_id (0x3a30f4), so a dedicated
    custom map ID (57) guarantees GU loads authentic 3U m20 Night Great Desert natively."""
    p = path.replace('/', '\\')
    p = p.replace('stage\\m06n\\', 'stage\\m57d\\')
    p = p.replace('stage\\m06d\\', 'stage\\m57d\\')
    p = p.replace('stage\\m20\\', 'stage\\m57d\\')
    p = re.sub(r'm06a(\d\d)[dn]', r'm57a\1d', p)
    p = p.replace('m06n-set', 'm57d-set').replace('m06d-set', 'm57d-set')
    p = p.replace('m06n-s', 'm57d-s').replace('m06d-s', 'm57d-s')
    p = p.replace('m06-item', 'm57-item').replace('m06-ana', 'm57-ana')
    p = re.sub(r'^effect\\', r'jhen\\effect\\', p)
    return p


def build_night_desert_environment(host_f_bytes: bytes, src_f_bytes: bytes, light_witness_doc):
    """Build exact 3U m20 Night Great Desert environment SDL.
    Fixes the stale-`go` bug in assemble_stage_m26d.build_desert_environment (where
    jhen_corrector.restore replaced g['ents'] after `go` was captured, discarding all
    subsequent light/fog/bloom edits!) AND translates 3U m20 SunFilter into GU's native
    MhFilter_top + MhFilter_bottom two-band cool moonlight screen gradient."""
    from jhen_corrector import restore as restore_corrector
    from assemble_stage import source_copy, set_constant, append_object

    g = sdl.parse(host_f_bytes)
    u = sdl.parse(src_f_bytes)

    # Keep ALLOWED_ENV_CLASSES plus MhFilter_top / MhFilter_bottom (0x60a943fd) for 3U SunFilter!
    # Remove Forest Grass2, GrassWindDirection, GodRaysFilter, StageDataSet, and middle MhFilter (lens flare).
    def keep_obj(cls, name):
        if cls in astg.ALLOWED_ENV_CLASSES:
            return True
        if cls == 0x60A943FD and name in ('MhFilter_top', 'MhFilter_bottom'):
            return True
        return False

    sdl.remove_objects(g, lambda c, n: not keep_obj(c, n))

    if not any(c == 0x5982031D and n.startswith(('DEF01', 'EM01')) for _, n, c, _ in sdl.objects(g)):
        for name in ('DEF01-InfiniteLight', 'DEF02-InfiniteLight'):
            append_object(g, light_witness_doc, next(i for i, n, _, _ in sdl.objects(light_witness_doc) if n == name))

    # Restore ColorCorrectFilter FIRST (it rebuilds g['ents'] with new dict copies!)
    restore_corrector(g, u)

    # Rebuild `go` AFTER restore_corrector so every track dict reference points into live g['ents']!
    go = {n: (i, c, tr) for i, n, c, tr in sdl.objects(g)}
    uo = {n: (i, c, tr) for i, n, c, tr in sdl.objects(u)}

    def write_track(oi, tr, k, kind, val):
        if k in tr:
            sdl.set_values(g, tr[k], [val], times=[0])
        else:
            add_track(g, oi, k, kind, val)

    # 1. AmbientLight
    if 'AmbientLight' in go and 'AmbientLight' in uo:
        ai, _, gt = go['AmbientLight']
        _, _, ut = uo['AmbientLight']
        source_copy(g, gt, u, ut, 'mColor')
        for k, kind, val in (('Draw', sdl.BOOL_KIND[g['ver']], 1), ('mGroup', 6, 1), ('mLightMapAtten', 10, 1.0)):
            write_track(ai, gt, k, kind, val)

    # 2. HemiSphereLight -> mGroup=0xffffffff, mAttr=2, mMode=3, Draw=1 (lights stage + actors!)
    hemi_name = next((n for n in go if n.startswith(('EM03-', 'DEF03-'))), None)
    assert hemi_name and 'HemiSphereLight' in uo
    hi, _, gt = go[hemi_name]
    _, _, ut = uo['HemiSphereLight']
    src_col = sdl.values(u, ut['mColor'])[0]
    src_rev = sdl.values(u, ut['mRevColor'])[0]
    for k, kind, val in (
        ('mGroup', 6, 0xFFFFFFFF),
        ('mAttr', 6, 2),
        ('mMode', 6, 3),
        ('mBalance', 9, 0.0),
        ('Draw', sdl.BOOL_KIND[g['ver']], 1),
        ('mColor', sdl.VEC_KIND[g['ver']], src_col),
        ('mRevColor', sdl.VEC_KIND[g['ver']], src_rev),
        ('mDir', sdl.VEC_KIND[g['ver']], (0.0, 1.0, 0.0, 0.0)),
    ):
        write_track(hi, gt, k, kind, val)

    # Disable extra GU PL03-HemiSphereLight (prevents double dark-green player hemisphere light)
    for n, (oi, oc, tr) in go.items():
        if oc == 0x0A09838D:
            write_track(oi, tr, 'Draw', sdl.BOOL_KIND[g['ver']], 0)

    # 3. MainLight & SubLight -> PL01/EM01/s2-InfiniteLight (group 4 moonlight!) & PL02/EM02
    main_col = sdl.values(u, uo['MainLight'][2]['mColor'])[0]
    main_dir = sdl.values(u, uo['MainLight'][2]['mPos'])[0]
    sub_col = sdl.values(u, uo['SubLight'][2]['mColor'])[0]
    sub_dir = sdl.values(u, uo['SubLight'][2]['mPos'])[0]

    for prefixes, col, dvec in (
        (('DEF01-', 'EM01-', 'PL01-'), main_col, main_dir),
        (('DEF02-', 'EM02-', 'PL02-'), sub_col, sub_dir),
    ):
        for n, (oi, oc, tr) in go.items():
            if oc in (0x5982031D, 0x225FE30D) and n.startswith(prefixes):
                write_track(oi, tr, 'mColor', sdl.VEC_KIND[g['ver']], col)
                write_track(oi, tr, 'mDir', sdl.VEC_KIND[g['ver']], dvec)
                write_track(oi, tr, 'mBalance', 9, 0.0)
                write_track(oi, tr, 'Draw', sdl.BOOL_KIND[g['ver']], 1)

    has_s2 = False
    for n, (oi, oc, tr) in go.items():
        if oc == 0x5982031D and not n.startswith(('DEF01-', 'DEF02-', 'EM01-', 'EM02-')):
            if n == 's2-InfiniteLight':
                has_s2 = True
                write_track(oi, tr, 'mColor', sdl.VEC_KIND[g['ver']], main_col)
                write_track(oi, tr, 'mDir', sdl.VEC_KIND[g['ver']], main_dir)
                write_track(oi, tr, 'mBalance', 9, 0.0)
                write_track(oi, tr, 'mGroup', 6, 4)
                write_track(oi, tr, 'Draw', sdl.BOOL_KIND[g['ver']], 1)
            else:
                set_constant(g, tr, 'Draw', 0)
    assert has_s2, 'Missing s2-InfiniteLight in host SDL'

    # 4. BloomFilter & ColorFog from 3U m20 AppBloomFilter & AppColorFog
    if 'BloomFilter' in go and 'AppBloomFilter' in uo:
        bi, _, gt = go['BloomFilter']
        _, _, ut = uo['AppBloomFilter']
        for k in ('mThrethold', 'mBlurCount', 'mBloomColor'):
            source_copy(g, gt, u, ut, k)
        write_track(bi, gt, 'Draw', sdl.BOOL_KIND[g['ver']], 1)
    if 'ColorFog' in go and 'AppColorFog' in uo:
        fi, _, gt = go['ColorFog']
        _, _, ut = uo['AppColorFog']
        for k in ('mColor', 'mStart', 'mEnd', 'mDensity'):
            source_copy(g, gt, u, ut, k)
        write_track(fi, gt, 'Draw', sdl.BOOL_KIND[g['ver']], 1)

    # 5. Translate 3U m20 SunFilter (3-stop moonlight blue/silver tint) -> GU MhFilter_top + MhFilter_bottom
    if 'SunFilter' in uo and 'MhFilter_top' in go and 'MhFilter_bottom' in go:
        _, _, ut = uo['SunFilter']
        mid_rate = float(sdl.values(u, ut['mMiddleRate'])[0])
        mid_pos = max(1, min(255, int(round(256.0 * mid_rate))))
        sun_pos = sdl.values(u, ut['mSunPos'])[0]
        for band_name, top_pos, btm_pos, top_pfx, btm_pfx in (
            ('MhFilter_top', 0, mid_pos, 'mTop', 'mMid'),
            ('MhFilter_bottom', mid_pos, 256, 'mMid', 'mBtm'),
        ):
            mi, _, gt = go[band_name]
            write_track(mi, gt, 'Draw', sdl.BOOL_KIND[g['ver']], 1)
            write_track(mi, gt, 'mBreandState', 6, 15)
            write_track(mi, gt, 'mLensFlare', sdl.BOOL_KIND[g['ver']], 0)
            write_track(mi, gt, 'mSunPos', sdl.VEC_KIND[g['ver']], sun_pos)
            write_track(mi, gt, 'mTopPos', 6, top_pos)
            write_track(mi, gt, 'mBottomPos', 6, btm_pos)
            for dir_suf in ('Front', 'Back', 'Near', 'Far'):
                write_track(mi, gt, f'Top {dir_suf}', sdl.VEC_KIND[g['ver']], sdl.values(u, ut[f'{top_pfx}{dir_suf}'])[0])
                write_track(mi, gt, f'Btm {dir_suf}', sdl.VEC_KIND[g['ver']], sdl.values(u, ut[f'{btm_pfx}{dir_suf}'])[0])

    # 6. Append 3U CameraLight (bright front moonlight fill)
    _, camera = pal.source_lights(u)
    pal.append_camera(g, camera)

    out_bytes = sdl.build(g)
    # Self-verify that every light/fog edit actually landed in the serialized SDL!
    chk = sdl.parse(out_bytes)
    co = {n: tr for _, n, _, tr in sdl.objects(chk)}
    assert sdl.values(chk, co[hemi_name]['mGroup'])[0] == 0xFFFFFFFF
    assert sdl.values(chk, co['ColorFog']['mEnd'])[0] == sdl.values(u, uo['AppColorFog'][2]['mEnd'])[0]
    assert abs(sdl.values(chk, co['s2-InfiniteLight']['mColor'])[0][0] - main_col[0]) < 1e-4
    assert abs(sdl.values(chk, co['BloomFilter']['mThrethold'])[0] - 0.0) < 1e-4
    return out_bytes


def night_deck_scheduler(raw):
    """Match m56's static deck. The s01 parts atlas includes a miniature ship."""
    doc = sdl.parse(raw)
    models = {sdl.values(doc, tr['mpModel'])[0]: tr
              for _, _, _, tr in sdl.objects(doc) if 'mpModel' in tr}
    main = models[r'stage\m57d\m57a01d\m57a01d-s00']
    parts = models[r'stage\m57d\m57a01d\m57a01d-s01']
    assert sdl.values(doc, main['Draw']) == [1]
    # The live facilities use their own models. Don't draw the entire atlas at (0,0,0).
    sdl.set_values(doc, parts['Draw'], [0])
    return sdl.build(doc)


def build_night_stage_m56n(wua):
    """Convert 3U m20 (Night Great Desert) into GU arc/stage/m57d/{m57d,a00,a01,a02}.arc
    plus map_com/m57.arc, <lang>/map_com/m57_<lang>.arc, and <lang>/mapUI/m57d/*."""
    # Patch bs & cv resource mapper to map m06n -> m56n directly!
    orig_bs_rn = bs.jhen_resource_name
    orig_cv_rn = cv.resource_name
    orig_cv_ma = cv.material_animation
    orig_cv_nc = cv.native_configs
    orig_m3u_enc = cv.model3u.encode

    def safe_model3u_encode(path):
        raw = Path(path).read_bytes()
        nb, nm, nt, nv = struct.unpack_from('>3HI', raw, 6)
        if nm == 0 and nv == 0:
            # Valid empty GU MOD v212 placeholder (e.g. m06a02n-a00 0-mesh empty root!)
            hdr = struct.pack('<4s4H13I', b'MOD\0', 212, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                              128, 128, 128, 128, 128, 128) + bytes(132 - 64)
            return hdr, dict(meshes=0, vertices=0, empty_placeholder=True)
        return orig_m3u_enc(path)

    bs.jhen_resource_name = m20_resource_name
    cv.resource_name = m20_resource_name
    cv.material_animation = bs.convert_uv_animation
    cv.native_configs = bs.jhen_native_configs
    cv.model3u.encode = safe_model3u_encode
    try:
        converter = cv.Materials(lit_std=True)
        _, fields = std_layout((WATER / 'source' / 'LtUserShaderPackage.lfx').read_bytes())

        converted = {}
        for tag, suffix in [
            ('m20', 'arc/stage/m20/m20.arc'),
            ('m20a00', 'arc/stage/m20/m20a00.arc'),
            ('m20a01', 'arc/stage/m20/m20a01.arc'),
            ('m20a02', 'arc/stage/m20/m20a02.arc'),
        ]:
            rows, summary = bs.convert_3u_archive(wua, suffix, tag, converter, fields)
            converted[tag] = rows
            print(f'[M20]   Converted {tag}: {summary["converted_count"]} members, uv_anims={len(summary["uv_animations"])}')
    finally:
        bs.jhen_resource_name = orig_bs_rn
        cv.resource_name = orig_cv_rn
        cv.material_animation = orig_cv_ma
        cv.native_configs = orig_cv_nc
        cv.model3u.encode = orig_m3u_enc

    # Deduplicate (n, t) preferring authentic 3U m06n night entries (later in archive) over
    # leftover m06d references, and sync m57a01d-{03,26,27,28,29}_BM with their m57d-set night twins!
    all_src_map = {}
    for tag, rows in converted.items():
        dedup = {}
        order = []
        for n, t, d in rows:
            if (n, t) not in dedup:
                order.append((n, t))
            dedup[(n, t)] = d
        # In m20a01, 3U ships 5 leftover m06d/m06a01d-{03,26,27,28,29}_BM textures alongside
        # authentic night m06n/m06n-set/m06a01n-{03,26,27,28,29}_BM twins: never let DAY overwrite NIGHT!
        if tag == 'm20a01':
            for num in ('03', '26', '27', '28', '29'):
                night_twin = (f'stage\\m57d\\m57d-set\\m57a01d-{num}_BM', cv.TEX)
                main_key = (f'stage\\m57d\\m57a01d\\m57a01d-{num}_BM', cv.TEX)
                if night_twin in dedup and main_key in dedup:
                    dedup[main_key] = dedup[night_twin]
        converted[tag] = [(n, t, dedup[(n, t)]) for n, t in order]
        for n, t, d in converted[tag]:
            all_src_map[(n, t)] = d

    # Witness SDL docs from GU m01n/a00.arc
    _, camp_host_n = arcpack.read((GU_ROMFS / 'arc/stage/m01n/a00.arc').read_bytes())
    light_witness_doc = sdl.parse(next(d for n, t, d in camp_host_n if t == cv.SDL and n.endswith('-f')))
    prop_witness_doc = sdl.parse(next(d for n, t, d in camp_host_n if t == cv.SDL and n.endswith('-a00')))

    # Rename helper for GU m01n host audio/sound paths -> m57d (leaving sound\bgm\map\m01n\wav\* external streams intact!)
    pat_m01n = re.compile(rb'(?:stage\\m01n\\|sound\\(?:se|bgm|call)\\map\\m01n\\|table\\snd_fs_ase01)[A-Za-z0-9_\\.\-]*')
    def rename_m01n(k: str) -> str:
        if k.startswith('sound\\bgm\\map\\m01n\\wav\\'):
            return k
        if k == 'table\\snd_fs_ase01':
            return 'table\\snd_fs_ase57'
        return re.sub(r'm01a(\d\d)n', r'm57a\1d', k.replace('m01n', 'm57d'))

    # 1. Global m57d.arc (strip Ancient Forest visuals + pec_m01n, inject m20 visuals + neutral_white)
    _, host_g = arcpack.read((GU_ROMFS / 'arc/stage/m01n/m01n.arc').read_bytes())
    g_rows = []
    for n, t, d in host_g:
        if t in (cv.TEX, cv.MRL, cv.MOD, cv.SDL, 0x6FCC7AD4):
            continue
        nb = pat_m01n.sub(lambda m: rename_m01n(m[0].decode()).encode(), d)
        assert len(nb) == len(d)
        g_rows.append((rename_m01n(n), t, nb))
    for n, t, d in converted['m20']:
        if t in (cv.TEX, cv.MRL, cv.MOD):
            g_rows.append((n, t, d))
    g_rows.append(('water\\neutral_white', cv.TEX, tex.encode_gu(np.full((4, 4, 4), 255, 'u1'), 'rgba8')))
    g_rows = ordered(g_rows)
    g_blob = arcpack.build(g_rows)
    assert arcpack.read(g_blob)[1] == g_rows
    emit('arc/stage/m57d/m57d.arc', g_blob)
    print(f'[M57D]  arc/stage/m57d/m57d.arc ({len(g_rows)} entries, {len(g_blob)} B)')

    # 2. Area ARCs a00, a01, a02 + extract 3U m20 night actor lights & prop CRCs!
    night_prop_crc = [[0] * 5 for _ in range(3)]
    night_actor_lights = []
    for area_num in range(3):
        _, host_rows = arcpack.read((GU_ROMFS / f'arc/stage/m01n/a{area_num:02d}.arc').read_bytes())
        src_rows = converted[f'm20a{area_num:02d}']

        # Keep only GU audio members from m01n/aXX.arc (renamed m01n -> m56n)
        out_rows = []
        for n, t, d in host_rows:
            if t in astg.KEEP_AUDIO_TYPES:
                nb = pat_m01n.sub(lambda m: rename_m01n(m[0].decode()).encode(), d)
                assert len(nb) == len(d)
                out_rows.append((rename_m01n(n), t, nb))

        # Add all 3U m20 area visual assets (TEX, MRL, MOD, MRA/UV anims)
        visual_rows = [(n, t, d) for n, t, d in src_rows if t in (cv.TEX, cv.MRL, cv.MOD, 0x4E397417)]
        out_rows.extend(visual_rows)

        # Ensure all MRL-referenced textures exist in area or global m56n.arc
        existing = {(n, t) for n, t, _ in out_rows} | {(n, t) for n, t, _ in g_rows}
        # Area 0 (Cabin): alias m57a00d-a04 (main Cabin interior at origin) to stage\m57d\m57a00d\m57a00d!
        if area_num == 0:
            for typ in (cv.MRL, cv.MOD):
                src_cabin = next((d for n, t, d in visual_rows if t == typ and n.lower().endswith('m57a00d-a04')), None)
                assert src_cabin is not None, f'Missing cabin m57a00d-a04 {hex(typ)}'
                base_key = (r'stage\m57d\m57a00d\m57a00d', typ)
                if base_key not in existing:
                    out_rows.append((base_key[0], typ, src_cabin))
                    existing.add(base_key)
                    all_src_map[base_key] = src_cabin
        if ('water\\neutral_white', cv.TEX) not in {(n, t) for n, t, _ in out_rows}:
            nw = tex.encode_gu(np.full((4, 4, 4), 255, 'u1'), 'rgba8')
            out_rows.append(('water\\neutral_white', cv.TEX, nw))
            existing.add(('water\\neutral_white', cv.TEX))
        for n, t, d in list(visual_rows):
            if t != cv.MRL:
                continue
            parsed = mrl.read(d)
            for _, tp in parsed['textures']:
                if (tp, cv.TEX) not in existing and (tp, cv.TEX) in all_src_map:
                    out_rows.append((tp, cv.TEX, all_src_map[(tp, cv.TEX)]))
                    existing.add((tp, cv.TEX))

        # Environment SDL (-f): build verified 3U m20 night environment (lights + fog + bloom + SunFilter + CameraLight)!
        host_f_bytes = next(d for n, t, d in host_rows if t == cv.SDL and n.endswith('-f'))
        src_f_bytes = next(d for n, t, d in src_rows if t == cv.SDL and n.endswith('-f'))
        env_sdl = build_night_desert_environment(host_f_bytes, src_f_bytes, light_witness_doc)

        # Extract 3U m20 night actor lights (same exact algorithm as prepare_jhen_actor_lights.py!)
        src_f_doc = sdl.parse(src_f_bytes)
        lights, _ = pal.source_lights(src_f_doc)
        night_actor_lights.append([
            [[*(round(v * 255) / 255 for v in lights[role][kind]['mColor'][:3]),
              *lights[role][0]['mPos'][:3]] for kind in range(3)]
            for role in range(2)
        ])

        g_prefix = f'stage\\m57d\\m57a{area_num:02d}d\\'
        out_rows.append((g_prefix + f'sdl\\m57a{area_num:02d}d-f', cv.SDL, env_sdl))

        # Scene prop schedulers (-(?:a|s|c)\d\d$), identical to assemble_stage_m26d.py!
        src_scheds = sorted(
            [(n, d) for n, t, d in src_rows if t == cv.SDL and re.search(r'-(?:a|s|c)\d\d$', n.lower())],
            key=lambda x: x[0],
        )
        slot = 0
        for sn, sd in src_scheds:
            assert slot < 5, f'Exceeded 5 native scheduler slots in area {area_num}'
            if area_num == 0:
                sdoc = sdl.parse(sd)
                sdl.remove_objects(sdoc, lambda c, on: on in ('m06a00n-a04', 'm56a00n-a04', 'm57a00d-a04'))
                sd = sdl.build(sdoc)
            converted_sdl, detail = astg.set_scheduler(sd, all_src_map)
            if detail.get('objects', 0) > 0:
                target_sdl = g_prefix + f'sdl\\m57a{area_num:02d}d-a{slot:02d}'
                out_rows.append((target_sdl, cv.SDL, converted_sdl))
                night_prop_crc[area_num][slot] = crc32_raw(target_sdl)
                slot += 1

        # Extra ship/wake models (exact 3U 0x02316e74 layout from assemble_stage_m26d.py!)
        extra_models = []
        if area_num == 1:
            extra_models = [
                (r'stage\m57d\m57a01d\m57a01d-s00', (0.0, 0.0, 0.0, 0.0)),
                (r'stage\m57d\m57a01d\m57a01d-s01', (0.0, 0.0, 0.0, 0.0)),
            ]
        elif area_num == 2:
            extra_models = [
                (r'stage\m57d\m57a02d\m57a02d-s00', (9750.0, 120.0, 735.0, 0.0)),
            ]
        if extra_models:
            for mp, _ in extra_models:
                assert (mp, cv.MOD) in existing, f'Missing extra night model {mp} in area {area_num}'
            assert slot < 5
            target_sdl = g_prefix + f'sdl\\m57a{area_num:02d}d-a{slot:02d}'
            extra_sdl = astg.make_explicit_models_sdl(prop_witness_doc, extra_models)
            if area_num == 1:
                extra_sdl = night_deck_scheduler(extra_sdl)
            out_rows.append((target_sdl, cv.SDL, extra_sdl))
            night_prop_crc[area_num][slot] = crc32_raw(target_sdl)
            slot += 1

        # Copy Jhen ship facility & ballista/cannon/gong/dragonator sound assets from verified m56d/a01.arc!
        if area_num in (1, 2):
            _, day_a01_rows = arcpack.read((WR06_JHEN / 'arc/stage/m56d/a01.arc').read_bytes())
        if area_num == 1:
            for dn, dt, dd in day_a01_rows:
                dl = dn.lower()
                if dl.startswith('jhen\\facility\\') or dl.startswith('sound\\se\\map\\m25d\\') or dl.startswith('sound\\se\\map\\m26d\\'):
                    out_rows.append((dn, dt, dd))

        out_rows = ordered(out_rows)
        if area_num in (1, 2):
            out_rows = area_audio_rows(out_rows, 57, area_num, day_a01_rows)
        arc_bytes = arcpack.build(out_rows)
        assert arcpack.read(arc_bytes)[1] == out_rows
        emit(f'arc/stage/m57d/a{area_num:02d}.arc', arc_bytes)
        print(f'[M57D]  arc/stage/m57d/a{area_num:02d}.arc ({len(out_rows)} entries, {len(arc_bytes)} B, prop_slots={slot})')

    # 3. Clone map_com/m56.arc -> map_com/m57.arc, <lang>/map_com/m57_<lang>.arc, <lang>/mapUI/m57d/*
    def clone_m56_arc_to_m57(src_rel: str, dst_rel: str, replace_payload: bool = True, use_night_tex: bool = False):
        _, rows = arcpack.read((WR06_JHEN / src_rel).read_bytes())
        out = []
        night_tex_swaps = 0
        for n, t, d in rows:
            nn = n.replace('m56', 'm57').replace('map56', 'map57').replace('56dn', '57dn').replace('j56', 'j57')
            nd = d
            if use_night_tex and t == cv.TEX and (nn, cv.TEX) in all_src_map:
                nd = all_src_map[(nn, cv.TEX)]
                night_tex_swaps += 1
            elif replace_payload and t != cv.TEX:
                nd = d.replace(b'm56', b'm57').replace(b'map56', b'map57').replace(b'56dn', b'57dn').replace(b'j56', b'j57')
                assert len(nd) == len(d)
            out.append((nn, t, nd))
        if dst_rel == 'loc/arc/stage/map_com/m57.arc':
            i, = (j for j, row in enumerate(out) if row[:2] == CARRY_BANK)
            out[i] = (*CARRY_BANK, carry_bank(GU_ROMFS))
        blob = arcpack.build(out)
        assert arcpack.read(blob)[1] == out
        emit(dst_rel, blob)
        return night_tex_swaps

    swapped = clone_m56_arc_to_m57('loc/arc/stage/map_com/m56.arc', 'loc/arc/stage/map_com/m57.arc', replace_payload=True, use_night_tex=True)
    assert swapped >= 20, f'Expected >=20 night texture swaps in map_com/m57.arc, got {swapped}'
    for lang in quest4u.QLANGS:
        clone_m56_arc_to_m57(f'{lang}/arc/stage/map_com/m56_{lang}.arc', f'{lang}/arc/stage/map_com/m57_{lang}.arc', replace_payload=True)
        for a in range(3):
            clone_m56_arc_to_m57(
                f'{lang}/arc/stage/mapUI/m56d/a{a:02d}_ui_{lang}.arc',
                f'{lang}/arc/stage/mapUI/m57d/a{a:02d}_ui_{lang}.arc',
                replace_payload=True,
            )
    print(f'[M57D]  Cloned map_com/m57.arc ({swapped} night textures swapped!) + 7x map_com_<lang>.arc + 21x mapUI/m57d/a0X_ui_<lang>.arc')

    # Verify all 4 m57d ARCs using mh3u-kit/verify.py!
    spec = importlib.util.spec_from_file_location('mh3u_kit_verify', str(MH3U_KIT / 'verify.py'))
    kit_verify = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(kit_verify)
    for fn in ('m57d.arc', 'a00.arc', 'a01.arc', 'a02.arc'):
        v = kit_verify.verify_arc(str(OUT_STAGE / 'arc/stage/m57d' / fn))
        assert v.get('status') == 'PASS', (fn, v)
        print(f'[VERIF] m57d/{fn}: PASS (0 issues)')

    return night_prop_crc, night_actor_lights


def build_hallowed_quest():
    """Clone verified q10011498.arc -> q10011499.arc with species=0x070D, time_of_day=1 (Night m56n),
    Hallowed Jhen rewards, and user's《沙海的大游宴！！》localization."""
    src_arc = arcpack.read((WR06_JHEN / 'loc/arc/quest/q10011498.arc').read_bytes())[1]
    rem_item_map = {
        6120: 6133,  # 重岩壳 -> 灵山龙的重岩壳
        6121: 6132,  # 重苍鳞 -> 灵山龙的重苍鳞
        6122: 6134,  # 重腕甲 -> 灵山龙的重腕甲
        6126: 6132,
        6127: 6133,
        6128: 6134,
        6130: 6135,  # 深海矿石 -> 灵水晶
    }
    final = []
    for n, k, d in src_arc:
        new_n = n.replace('10011498', str(QID)).replace('11498', str(QID - 10000000)).replace('m56em013_10', 'm57em013_07').replace('em013_10', 'em013_07')
        b = bytearray(d)
        if k == quest4u.T_QD:
            # Verify base offsets from questData_10011498.ext
            assert struct.unpack_from('<I', b, 12)[0] == 10011498
            assert b[20] == 56 and b[21] == 0
            assert struct.unpack_from('<H', b, 32)[0] == 2573 and struct.unpack_from('<H', b, 100)[0] == 2573
            struct.pack_into('<I', b, 12, QID)
            b[20] = 57  # Dedicated Night Great Desert custom MapId 57 (arc/stage/m57d/*)!
            b[21] = 0   # start type (0 = base camp / cabin)
            for off in (32, 100):
                struct.pack_into('<H', b, off, SPECIES_ID)
            for i, lang in enumerate(quest4u.QLANGS):
                o = 223 + 20 * i
                assert struct.unpack_from('<I', b, o)[0] == quest4u.T_GMD
                b[o + 4 : o + 20] = f'{QID}_{lang}'.encode().ljust(16, b'\0')
        elif k == quest4u.T_LINK:
            for i in range(12, len(b), 20):
                key = d[i : i + 16].split(b'\0')[0].decode()
                nk = key.replace('10011498', str(QID)).replace('11498', str(QID - 10000000)).replace('m56em013_10', 'm57em013_07').replace('em013_10', 'em013_07')
                assert len(nk) < 16, nk
                b[i : i + 16] = nk.encode().ljust(16, b'\0')
        elif k == quest4u.T_GMD:
            lang = new_n.split('\\', 1)[0]
            label, ss, u = quest4u.gmd_unpack(d)
            texts = QUEST_TEXT.get(lang, QUEST_TEXT['eng'])
            b = bytearray(quest4u.gmd(f'questData_{QID}', texts, u))
        elif k == quest4u.T_REM:
            pos = 24
            for count in b[9:24:2]:
                if count:
                    for i in range(count):
                        iid = struct.unpack_from('<H', b, pos + 4 * i)[0]
                        if iid in rem_item_map:
                            struct.pack_into('<H', b, pos + 4 * i, rem_item_map[iid])
                    pos += 4 * (count + 1)
            assert pos <= len(b)
        ext = {quest4u.T_QD: 'ext', quest4u.T_GMD: 'gmd'}.get(k)
        if ext:
            emit(new_n.replace('\\', '/') + '.' + ext, bytes(b))
        final.append((new_n, k, bytes(b)))

    bind_spawn(final, emit)
    qarc = arcpack.build(final)
    assert arcpack.read(qarc)[1] == final
    emit(f'loc/arc/quest/q{QID}.arc', qarc)

    qjson = [dict(
        quest_id=QID,
        star=14,
        group=[0, 0, 1],
        category='hub',
        unlock={'kind': 'always'},
        required_species=SPECIES_ID,
        required_map=57,
        player_start_area=0,
        icons=[ICON_ID],
    )]
    emit('table/quest/hallowed_jhen.json', (json.dumps(qjson, ensure_ascii=False, indent=2) + '\n').encode('utf-8'))
    print(f'[QUEST] loc/arc/quest/q{QID}.arc + questData/questLink + table/quest/hallowed_jhen.json (species={SPECIES_ID}, map=57 Night)')


def write_hallowed_header(night_prop_crc, night_actor_lights, hallowed_clips):
    def fmt_arr(x):
        if isinstance(x, list):
            return '{' + ','.join(fmt_arr(y) for y in x) + '}'
        if isinstance(x, float):
            return f'{x:.9e}f'
        return f'0x{x:08x}u'

    # Pack Hallowed Jhen live back mining & mouth carve loot (same format as jhen_g_loot.h: <BBH weight,qty,item + 0xFF,0,0,0)
    def pack_loot(entries):
        raw = b''.join(struct.pack('<BBH', w, q, iid) for iid, q, w in entries) + b'\xff\x00\x00\x00'
        return ', '.join(str(x) for x in raw)

    ore_loot = [
        (6135, 1, 35),  # 灵水晶 35%
        (6130, 1, 25),  # 深海矿石 25%
        (6133, 1, 20),  # 灵山龙的重岩壳 20%
        (6125, 1, 12),  # 大地的龙玉 12%
        (6124, 1, 8),   # 大地的龙神玉 8%
    ]
    mouth_loot = [
        (6132, 1, 35),  # 灵山龙的重苍鳞 35%
        (6133, 1, 25),  # 灵山龙的重岩壳 25%
        (6123, 1, 20),  # 神圣的龙牙 20%
        (6125, 1, 12),  # 大地的龙玉 12%
        (6124, 1, 8),   # 大地的龙神玉 8%
    ]

    # Build root key array for clips 50, 51, 52, 120, 121
    all_keys = []
    meta_lines = []
    for cid in (50, 51, 52, 120, 121):
        nf, lf, keys = hallowed_clips[cid]
        off = len(all_keys)
        all_keys.extend(keys)
        meta_lines.append(f'    {{{cid}u, {nf}u, {lf}, {off}u, {len(keys)}u}},')

    key_lines = [
        f'    {{{f}u, {{{x:.6f}f, {y:.6f}f, {z:.6f}f}}}},'
        for f, (x, y, z) in all_keys
    ] or ['    {0u, {0.0f, 0.0f, 0.0f}},']

    header = f"""/* Auto-generated by tools/em013-06-jhen-mohran/build_hallowed_jhen.py from MH3U v96 em085 + m20. */
#pragma once
#include <stdint.h>

/* Night Great Desert (m56n) SDL prop CRCs (CRC32 without final xor over stage\\m56n\\m56aXXn\\sdl\\...). */
static const uint32_t jhen_prop_crc_night[3][5] = {fmt_arr(night_prop_crc)};

/* 3U m20 Night Great Desert actor lights: [area][main/sub][ground class 0..2][RGB + dir]. */
static const float jhen_actor_lights_night[3][2][3][6] = {fmt_arr(night_actor_lights)};

/* Hallowed Jhen Mohran G-rank back mining & downed mouth carve tables (6132-6135 + 6123-6125/6130). */
static const uint8_t hallowed_ore_loot[] = {{{pack_loot(ore_loot)}}};
static const uint8_t hallowed_mouth_loot[] = {{{pack_loot(mouth_loot)}}};

/* Exact mot_em085_000 (50/51/52) & mot_em085_100 (120/121) clip metadata & bone-255 root curves. */
typedef struct HallowedClipOverride {{
    uint16_t clip_id;
    uint16_t frames;
    int16_t  loop_frame;
    uint16_t sample_off;
    uint16_t sample_cnt;
}} HallowedClipOverride;

static const HallowedClipOverride hallowed_clip_overrides[] = {{
{chr(10).join(meta_lines)}
}};

static const JhenRootKey hallowed_root_keys[] = {{
{chr(10).join(key_lines)}
}};
"""
    dst = PLUGIN / 'native/jhen_hallowed_gen.h'
    dst.write_text(header, 'utf-8')
    print(f'[HDR]   {dst} ({len(header)} B, {len(all_keys)} root keys)')


def main():
    OUT_STAGE.mkdir(parents=True, exist_ok=True)
    TEMP_DIR.mkdir(parents=True, exist_ok=True)
    wua = common.get_wua()

    build_hallowed_items()
    build_icon()
    hallowed_clips = build_hallowed_enemy(wua)
    night_prop_crc, night_actor_lights = build_night_stage_m56n(wua)
    build_hallowed_quest()
    write_hallowed_header(night_prop_crc, night_actor_lights, hallowed_clips)
    print('\nALL HALLOWED JHEN ASSETS & HEADER GENERATED SUCCESSFULLY!')


if __name__ == '__main__':
    main()
