"""Build the Shen Gaoren content overlay from the formal 002 resources."""
import argparse
import hashlib
import importlib.util
import json
import re
import struct
import sys
import zlib
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))

ROOT = Path(__file__).resolve().parents[2]
PLUGIN = ROOT / "plugins/em019-02-shen-gaoren"
SDK = "4d5c6fd817f4d7df901eed2369289f317af48d5c"
SDK_SHA256 = "81e73ab85b45ec6fe15262bad39baac2017537d0d32ee0737d9612994f61c52c"
ICON = 6001
SOURCE = "e9b480b321928d18a80a2eca81f3fb261d0c3a64"
SPECIES = 0x0213
MAP = 51
AREAS = 7
CARRIER = "mhgu_002/shen_gaoren.bin"
OLD_QUEST = 11580
QUEST = 10011580
LANGUAGES = ("eng", "fre", "ger", "ita", "spa", "chT", "chS")
QUEST_ARC = "loc/arc/quest/q0011580.arc"
MONSTER_ARC = "arc/enemy/em019_02.arc"
STAGE_ARC = "arc/stage/m51d/m51d.arc"
PINNED = {
    QUEST_ARC: "fb328a92bce4dfe005c4eff82a64ccf89f51c50bccd73dc436dda35773583943",
    MONSTER_ARC: "adf406872cb49c9bcb0308eab90f236a3c06e490ec3ef2cfa538155c9c6439c6",
    "arc/stage/m61d/m61d.arc": "233322b13a807786dd0de6cc129f5636e7fa8f62f6daee4fa13475fc0d4833de",
    CARRIER: "6a57b6ecbab5b42ec18d7bda75fae4c82289f3029720e0c0813f647e28973085",
}
EXT, QDL, GMD = 0x1BBFD18E, 0x00E0BB1C, 0x242BB29A
BOSS, ZAKO, REM, SUPPLY, PLUS = 0x2553701D, 0x32CA92F8, 0x5B3C302D, 0x54539AEE, 0x26BEC21C
ITEMS = {old: 6006 + index for index, old in enumerate(range(3900, 3910))}
STAGE_TOKEN = re.compile(r"(?<![A-Za-z0-9])m01(?=[dan\\_]|$)")
PATH_FIELD = re.compile(rb"[A-Za-z0-9_\\/.-]{4,}\x00")


def digest(data):
    return hashlib.sha256(data).hexdigest()


def u16(data, offset):
    return struct.unpack_from("<H", data, offset)[0]


def u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def field(value):
    raw = str(value).encode("ascii")
    assert len(raw) < 16
    return raw.ljust(16, b"\0")


class Overlay:
    def __init__(self, source, output, arcpack):
        self.source = source
        self.output = output
        self.romfs = output / "romfs/nativeNX"
        self.arcpack = arcpack
        self.inputs = {}
        self.files = {}

    def read(self, source):
        data = source.read_bytes()
        self.inputs[str(source.resolve())] = digest(data)
        return data

    def source_arc(self, rel):
        raw = self.read(self.source / rel)
        if rel in PINNED:
            assert digest(raw) == PINNED[rel], f"Unexpected 002 input: {rel}"
        return self.arcpack.read(raw)[1]

    def emit(self, rel, data):
        from custom_stage_ui import localized_ui
        data = localized_ui(rel, data, 51)
        assert rel not in self.files, rel
        dest = self.romfs / rel
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)
        self.files[rel] = digest(data)

    def json(self, rel, value):
        self.emit(rel, (json.dumps(value, ensure_ascii=False, indent=2) + "\n").encode("utf8"))

    def arc(self, rel, rows):
        assert len({(name, kind) for name, kind, _ in rows}) == len(rows), rel
        self.emit(rel, self.arcpack.build(rows))


def load_formats(path):
    spec = importlib.util.spec_from_file_location("lucent_formats", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def items(overlay, formats):
    source = overlay.read(overlay.source / CARRIER)
    assert digest(source) == PINNED[CARRIER]
    sections = dict(formats.sections(source))
    base, records = next((base, rows) for name, base, rows in formats.tables(sections["TBLA"])
                         if name == r"table\itemData")
    text_base, text = next((base, rows) for name, base, rows in formats.texts(sections["TXTA"])
                           if name == "itemData")
    assert base == min(ITEMS) and len(records) == len(ITEMS)
    entries = []
    for old, new in ITEMS.items():
        data = records[old - base]
        assert len(data) == 44
        entries.append(dict(
            id=new, name=formats.localized(text, 2 * old - text_base),
            description=formats.localized(text, 2 * old - text_base + 1),
            rarity=data[5], max_carry=data[6], sort_id=u16(data, 7),
            icon_type=data[16], icon_color=data[17], se_type=data[18],
            sell_price=u32(data, 19), buy_price=u32(data, 23), category_value=data[27],
            category_types=list(struct.unpack_from("<8H", data, 28)),
            item_type=data[4], account=bool(data[9]), supply=bool(data[10]),
            eatable=bool(data[11]), show_window=bool(data[12]), appraise=bool(data[13]),
            chougou=bool(data[14]), infinity=bool(data[15]),
        ))
    overlay.json("table/item/shen-gaoren.json", {"items": entries})



def equipment(overlay, formats, tools, args):
    import armor
    sections = dict(formats.sections(overlay.read(overlay.source / CARRIER)))
    layouts = formats.layouts(tools / "weapons4u.py")
    tables = {name: (base, rows) for name, base, rows in formats.tables(sections["TBLA"])}
    text = {name: (base, rows) for name, base, rows in formats.texts(sections["TXTA"])}
    edge = sections["KIRX"]
    sharpness = {(kind, old, level): (curve, bounds[:7])
                 for kind, old, level, curve, *bounds in
                 struct.iter_unpack("<4B8H", edge[4:])}
    assigned = {}
    for kind, old_model, prefixes in ((0, 125, ("two",)), (4, 199, ("hbg",)),
                                      (7, 199, ("ken", "saya")), (12, 199, ("hue",))):
        tag = f"{kind:02}"
        base, raw_bases = tables[f"table\\weapon{tag}BaseData"]
        rows = [layouts.base_layout(kind).dec(row) for row in raw_bases]
        levels = [layouts.level_layout(kind).dec(row)
                  for row in tables[f"table\\weapon{tag}LevelData"][1]]
        creates = [layouts.CREATE.dec(row) for row in tables[f"table\\weaponCreateW{tag}"][1]]
        processes = [layouts.PROCESS.dec(row) for row in tables[f"table\\weaponProcessW{tag}"][1]]
        text_base, localized = text[f"weapon{tag}MsgData"]
        ids = {base + i: (212 if i == 0 and kind in (0, 7, 12) else 215 + i) for i in range(len(rows))}
        archive = f"arc/weapon/shen-gaoren/w{tag}/model"
        model_data = overlay.read(overlay.source / f"arc/weapon/w{tag}/{old_model:03}.arc")
        members = overlay.arcpack.read(model_data)[1]
        models = {name.rsplit("\\", 1)[-1]: name for name, typ, _ in members if typ == 0x58A15856}
        primary, *offhand = [models[f"{prefix}{old_model:03}"] for prefix in prefixes]
        overlay.emit(archive + ".arc", model_data)
        if kind == 0:
            # MG002's authored charge material uses native display type 1.
            pwl = (0, 1, 0, 0, 0, 0, 0)
        else:
            _, pwl_rows = tables[f"weapon\\w{tag}\\pwl\\pl_w{tag}"]
            pwl = struct.unpack("<3I4B", pwl_rows[0])

        def recipe(row, create=False):
            def materials(field, count):
                return [ITEMS.get(row[f"{field}[{i}]"], row[f"{field}[{i}]"]) for i in range(count)]
            result = dict(level=row["mLv"], items=materials("mItem", 4), nums=materials("mNum", 4),
                          category=row["mCategory"], rank=row["mRank"], pieces=materials("mPiece", 3),
                          piece_nums=materials("mPieceNum", 3))
            if create:
                result.update(display_flag=row["mDispFlag"], keys=materials("mKey", 4))
            return result

        result = []
        for old, row in zip(ids, rows):
            assert row["mIndex"] == old and row["mModelID"] == old_model
            entry = dict(
                id=ids[old], model_id=301, archive=archive.replace("/", "\\"), model=primary,
                sound_request=row["mSrqrNo"], sound_material=row["mSndMaterial"],
                limit_level=row["mMaxLvForLimit"], rarity=row["mRare"], price=row["mPrice"],
                price_change_level=row["mPriceChangeLv"], element=row.get("mElement", 0),
                element2=row.get("mElement2", row.get("mShootType", 0)), color_index=row["mColorIndex"],
                sort_id=row["mSortID"], named=row["mNamed"], special_skill=row["mSpecialSkill"],
                pwl=dict(gmk_mot_no=pwl[0], disp_type=pwl[1], carry_type=pwl[2], sub_param=pwl[3:]),
                derive_level=[row[f"mDeriveLv[{i}]"] for i in range(5)],
                derive_id=[ids.get(row[f"mDeriveID[{i}]"], row[f"mDeriveID[{i}]"]) for i in range(5)],
                creates=[recipe(r, True) for r in creates if r["mNo"] == old],
                processes=[recipe(r) for r in processes if r["mNo"] == old],
            )
            if offhand:
                entry["offhand_model"] = offhand[0]
            for i, key in enumerate(("name", "details", "final_name", "final_details", "limit_name", "limit_details")):
                entry[key] = formats.localized(localized, 6 * old - text_base + i)
            entry["levels"] = []
            for level in levels:
                if level["mNo"] != old:
                    continue
                number = level["mLevel"]
                value = dict(level=number, attack=level["mAttack"], defense=level["mDefense"],
                             affinity=formats.signed(level["mAffinity"]), slots=level["mSlotCount"])
                if kind == 4:
                    value.update(deviation=level["mBure"], reload_speed=level["mReloadSpeed"], recoil=level["mRecoil"])
                    for key, source, count in (
                        ("special_shots", "mDownShot", 5), ("unique_shell", "mUniqueShell", 5),
                        ("unique_have_shell_count", "mUniqueHaveShellCount", 5),
                        ("unique_shell_count", "mUniqueShellCount", 5), ("load_shell_count", "mLoadShellCount", 33),
                        ("load_enable_shell", "mLoadEnableShell", 33),
                    ):
                        value[key] = [level[f"{source}[{i}]"] for i in range(count)]
                else:
                    curve, bounds = sharpness[kind, old, number]
                    assert curve == level["mKireType"]
                    value.update(sharpness_type=curve, sharpness_level=level["mKireLevel"], sharpness=bounds,
                                 element_value=level.get("mElementValue", level.get("mElementValue1", 0)),
                                 element_value2=level.get("mElementValue2", level.get("mFueMusicType", 0)))
                entry["levels"].append(value)
            assert len(entry["levels"]) == row["mMaxLv"]
            result.append(entry)
        overlay.json(f"table/equipment/shen-gaoren/w{tag}.json", dict(weapon=kind, equipments=result))
        assigned[tag] = dict(ids=list(ids.values()), model=301, source_model=old_model)
    root = args.source_repo
    audit = armor.assemble(overlay, root, args.romfs or root / "MHGU-apkvision/romfs/nativeNX",
                           args.fu_iso or root / "Monster_Hunter_Freedom_Unite_USA_PSP-BAHAMUT.iso",
                           args.armor_survey or Path(__file__).with_name("armor-sources.json"))
    return assigned, audit

def patch_rem(data):
    # Two fixed-size rReward entries per task. Each pool ends with rate FF.
    out = bytearray(data)
    for offset in range(24, len(out), 4):
        old, _, rate = struct.unpack_from("<HBB", out, offset)
        if rate == 0xFF:
            break
        if old in ITEMS:
            struct.pack_into("<H", out, offset, ITEMS[old])
    else:
        raise ValueError("Missing rReward pool terminator")
    return bytes(out)


def quests(overlay):
    rows = overlay.source_arc(QUEST_ARC)
    rename = {
        f"b_shen_{OLD_QUEST}": f"b_shen_{QUEST}",
        "z_m01d_034": "z_m51d_034",
        f"rem_s{OLD_QUEST}_0": "rem_shen61_0",
        f"rem_s{OLD_QUEST}_1": "rem_shen61_1",
        "supp_0011580": f"supp_{QUEST}",
        f"questPlus_{OLD_QUEST}": f"questPlus_{QUEST}",
        "questLink_0011580": f"questLink_{QUEST}",
        "questData_0011580": f"questData_{QUEST}",
    }
    rename.update({f"questData_0011580_{lang}": f"questData_{QUEST}_{lang}" for lang in LANGUAGES})
    # QDL's PLUS reference stores only the decimal suffix.
    link_names = {**rename, str(OLD_QUEST): str(QUEST)}
    result = []
    assert len(rows) == 16
    for name, kind, data in rows:
        prefix, leaf = name.rsplit("\\", 1)
        name = prefix + "\\" + rename.get(leaf, leaf)
        if kind == EXT:
            data = bytearray(data)
            assert (u32(data, 12), data[20], u16(data, 32), u16(data, 100)) == (OLD_QUEST, 1, SPECIES, 0x13)
            assert all(u16(data, offset) == 0 for offset in (114, 128, 142, 156))
            struct.pack_into("<I", data, 12, QUEST)
            data[20] = MAP
            struct.pack_into("<H", data, 100, SPECIES)
            data[214:219] = bytes(5)
            for index, lang in enumerate(LANGUAGES):
                offset = 223 + 20 * index
                assert u32(data, offset) == GMD
                data[offset + 4:offset + 20] = field(f"{QUEST}_{lang}")
        elif kind == QDL:
            data = bytearray(data)
            for offset in range(8, len(data), 20):
                old = data[offset + 4:offset + 20].split(b"\0", 1)[0].decode("ascii")
                data[offset + 4:offset + 20] = field(link_names.get(old, old))
        elif kind == GMD:
            old_label = b"questData_0011580"
            label = f"questData_{QUEST}".encode("ascii")
            size = u32(data, 36)
            assert data[40:41 + size] == old_label + b"\0"
            header = bytearray(data[:40])
            struct.pack_into("<I", header, 36, len(label))
            data = header + label + b"\0" + data[41 + size:]
        elif kind == REM:
            data = patch_rem(data)
        elif kind == PLUS:
            assert struct.unpack_from("<HH", data, 21) == (100, 100)
        ext = {EXT: "ext", QDL: "qdl", GMD: "gmd"}.get(kind)
        if ext:
            overlay.emit(name.replace("\\", "/") + "." + ext, data)
        result.append((name, kind, bytes(data)))
    overlay.arc(f"loc/arc/quest/q{QUEST}.arc", result)
    overlay.json("table/quest/shen-gaoren.json", [{
        "quest_id": QUEST, "category": "hub", "star": 14, "group": [0, 0, 1],
        "unlock": {"kind": "always"}, "required_species": SPECIES, "icons": [ICON],
    }])


def stage_name(name):
    name = STAGE_TOKEN.sub("m51", name)
    for old, new in (
        ("map01", "map51"), ("map_01dn", "map_51dn"), ("pec_m01", "pec_m51"),
        ("snd_m01", "snd_m51"), ("bgm_m01", "bgm_m51"), ("snd_fs_ase01", "snd_fs_ase51"),
        ("HD_m01a", "HD_m51a"),
    ):
        name = name.replace(old, new)
    return name


def stage_payload(data):
    # ARC paths are fixed-width substitutions. Search typed pathname strings
    # so numeric geometry, projection records and lighting values are retained.
    return PATH_FIELD.sub(lambda match: stage_name(match[0].decode("ascii")).encode("ascii"), data)


def stage(overlay):
    rels = [STAGE_ARC, "loc/arc/stage/map_com/m51.arc"]
    rels.extend(f"arc/stage/m51d/a{area:02}.arc" for area in range(AREAS))
    rels.extend(f"{lang}/arc/stage/map_com/m51_{lang}.arc" for lang in LANGUAGES)
    rels.extend(f"{lang}/arc/stage/mapUI/m51d/a{area:02}_ui_{lang}.arc"
                for lang in LANGUAGES for area in range(AREAS))
    for rel in rels:
        rows = []
        for name, kind, data in overlay.source_arc(rel.replace("m51","m61")):
            # The old carrier descriptor lists 12 areas. Preserve the first
            # seven authored per-area records and publish the registered count.
            if kind == 0x6FF78212 and name == r"stage\m01d\m01d":
                assert u32(data, 4) == 12 and len(data) == 8 + 20 * 12
                data = data[:4] + struct.pack("<I", AREAS) + data[8:8 + 20 * AREAS]
            rows.append((stage_name(name), kind, data if kind == 0x167dbbff else stage_payload(data)))
        overlay.arc(rel, rows)


def monster(overlay):
    rows = overlay.source_arc(MONSTER_ARC)
    assert len(rows) == 494
    source_tune = r"enemy\action_tune\em019_02_actiontune"
    host_tune = r"enemy\action_tune\em019_00_actiontune"
    action_tune_type = 0x496F8F22
    tunes = [(kind, data) for name, kind, data in rows if name == source_tune]
    assert len(tunes) == 1, source_tune
    kind, data = tunes[0]
    assert kind == action_tune_type and data.startswith(b"FUP\0"), source_tune
    # The old 002 FUP is byte-identical to GU 1.4's Daimyo Hermitaur FUP.
    assert digest(data) == "7f7b39e8a7315a4cba48db29c7a6bdd8e1cacf8c2ae15cadc4f89b6e3ac23169", source_tune
    # GU requires slot 35 for collision readiness. As with Lucent's ARC, publish
    # the FUP under the inherited host key used by the species resource table.
    rows = [(host_tune if name == source_tune else name, kind, data)
            for name, kind, data in rows]
    hagi = 0x33A84E14
    # GU can satisfy a Bank lookup from the monster ARC before reading loose files.
    banks = {r"effect\pel\shen\projectile": 3, r"effect\pel\shen\secondary": 6}
    updated = []
    for name, kind, data in rows:
        if (name, kind) == (r"sound\bgm\battle\bgm_fu_shen", 0x167DBBFF):
            continue
        if name in banks and kind == 0x5A525C16:
            rel = name.replace("\\", "/") + ".pel"
            assert overlay.read(overlay.source / rel) == data, rel
            data = particle_bank(data, banks.pop(name))
            overlay.emit(rel, data)
        if kind == hagi and name.endswith("_em019_02"):
            assert len(data) == 346 and data[:4] == bytes.fromhex("03011214")
            data = bytearray(data)
            for offset in range(26, len(data), 4):
                if u16(data, offset) != 0xFFFF:
                    old = u16(data, offset + 2)
                    struct.pack_into("<H", data, offset + 2, ITEMS.get(old, old))
        updated.append((name, kind, bytes(data)))
    assert not banks, banks
    overlay.arc(MONSTER_ARC, updated)


def files_audit(overlay, retail, gu):
    """Resolve each official SDK override and inherited GU FILES key in the emitted ARC."""
    sdk_slots = ROOT / "crates/mhgu-sdk/src/monster/species/resources.rs"
    enum = re.search(r"pub enum ResourceSlot \{([^}]+)\}", sdk_slots.read_text(encoding="utf8"))[1]
    slots = {}
    index = 0
    for variant in enum.strip().rstrip(",").split(","):
        name, _, value = variant.strip().partition(" = ")
        if value:
            index = int(value)
        slots[name] = index
        index += 1
    sdk_files = ROOT / "plugins/mhgu-sdk-runtime/src/species/custom.rs"
    types = re.search(r"const TYPES: \[u32; 51\] = \[([^\]]+)\];", sdk_files.read_text(encoding="utf8"))[1]
    types = [int(value, 0) for value in types.replace(",", " ").split()]
    overrides = re.findall(r'ResourceSlot::(\w+), path: c"([^"]+)"',
                           (PLUGIN / "src/resources.rs").read_text(encoding="utf8"))
    overrides = {slots[name]: path.replace(r"\\", "\\") for name, path in overrides}
    assert len(types) == 51 and len(overrides) == 36

    def paths(rows):
        return {(zlib.crc32(name.encode("ascii")) ^ 0xFFFFFFFF, kind): name for name, kind, _ in rows}

    host_arc = "arc/enemy/em019_00.arc"
    host = paths(overlay.arcpack.read(overlay.read(retail / host_arc))[1])
    members = overlay.arcpack.read((overlay.romfs / MONSTER_ARC).read_bytes())[1]
    final_keys = paths(members)
    final_members = {(name, kind): data for name, kind, data in members}
    directory = gu.u32(0x1839618)
    row = gu.u32(directory + 17 * 4)  # GU dense row for species 0x0013.

    def native_key(slot):
        key = gu.u32(row + 4 * slot)
        if key == 0xFFFFFFFF:
            return None
        pair = 0x15A0CE0 + key * 8
        return key, (gu.u32(pair), gu.u32(pair + 4))

    assert host[native_key(0)[1]] == r"enemy\em019\em019_00\mod\em019_00"
    result = []
    for slot, kind in enumerate(types):
        if slot in overrides:
            path = overrides[slot]
            assert (path, kind) in final_members, (slot, path, hex(kind))
            result.append(dict(slot=slot, source="override", path=path, type=f"{kind:08x}", arc=MONSTER_ARC))
        elif inherited := native_key(slot):
            key, pair = inherited
            assert pair[1] == kind and pair in host and pair in final_keys, (slot, pair)
            path = final_keys[pair]
            assert path == host[pair], (slot, path)
            result.append(dict(slot=slot, source="inherited", key=key, path=path, type=f"{kind:08x}", arc=MONSTER_ARC))
        else:
            result.append(dict(slot=slot, source="empty"))
    tune = result[35]
    assert tune["source"] == "inherited" and final_members[(tune["path"], types[35])].startswith(b"FUP\0")
    return result


def particle_bank(data, count):
    # The 002 actor emitter used PEL group 2. Bank::emit_tracked uses group 1.
    assert struct.unpack_from("<4s4I", data) == (b"PEL\0", 15, 0, 0, count)
    offset = 20
    for selector in range(count):
        name_end = offset + 1 + data[offset]
        assert data[offset + 1:name_end].startswith(b"effect\\efl\\shen\\")
        record = name_end + 2
        assert u16(data, record + 0x30) == selector
        offset = record + 160
    assert offset == len(data)
    return data[:12] + struct.pack("<I", count) + data[20:] + bytes(4)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("source-repo", "native", "output", "icon", "icon-tex", "lucent-formats"):
        parser.add_argument("--" + name, required=True, type=Path)
    for name in ("romfs", "fu-iso", "armor-survey", "sdk-nro"):
        parser.add_argument("--" + name, type=Path)
    args = parser.parse_args()
    tools = args.source_repo / "port-lab/lucent/integration/MOLTEN-2026-11-24/merged/tools"
    sys.path.insert(0, str(tools))
    import arcpack
    sys.path.insert(0, str(args.source_repo / "reverse/tools"))
    from gu_nso import NSO
    nro = PLUGIN / "em019_02_shen_gaoren.nro"
    sdk = args.sdk_nro or ROOT / "plugins/mhgu-sdk-runtime/mhgu_sdk_runtime.nro"
    assert nro.is_file() and sdk.is_file(), "Build both plugins before assembly"
    sdk_data = sdk.read_bytes()
    assert digest(sdk_data) == SDK_SHA256, f"Expected official SDK {SDK} ({SDK_SHA256}): {sdk}"
    formats = load_formats(args.lucent_formats)
    args.output.mkdir(parents=True, exist_ok=False)
    overlay = Overlay(args.native, args.output, arcpack)
    overlay.read(args.icon)
    tex = overlay.read(args.icon_tex)
    assert tex.startswith(b"TEX\0")
    overlay.emit("GUI/shen/species/em019_02.tex", tex)
    items(overlay, formats)
    weapons, armor = equipment(overlay, formats, tools, args)
    quests(overlay)
    monster(overlay)
    overlay.read(args.source_repo / "MHGU反编译/main")
    files = files_audit(overlay, args.romfs or args.source_repo / "MHGU-apkvision/romfs/nativeNX", NSO())
    stage(overlay)
    for group in ("mod", "efl"):
        for asset in sorted((overlay.source / f"effect/{group}/shen").iterdir()):
            if asset.is_file():
                data = overlay.read(asset)
                overlay.emit(asset.relative_to(overlay.source).as_posix(), data)
    overlay.emit("plugins/em019_02_shen_gaoren.nro", overlay.read(nro))
    sdk_out = args.output / "sdk/romfs/nativeNX/plugins/mhgu-sdk.nro"
    sdk_out.parent.mkdir(parents=True)
    overlay.inputs[str(sdk.resolve())] = digest(sdk_data)
    sdk_out.write_bytes(sdk_data)
    manifest = {
        "status": "ASSEMBLED", "sdk_commit": SDK, "sdk_sha256": digest(sdk_data),
        "legacy_source_commit": SOURCE, "icon": ICON, "species": SPECIES, "host": 0x13,
        "map": MAP, "stage_carrier": 2, "areas": AREAS, "quest": QUEST, "item_ids": ITEMS,
        "sources": overlay.inputs, "files": overlay.files, "weapons": weapons, "armor": armor,
        "monster_files_slots": files,
    }
    (args.output / "assembly.json").write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf8")
    print(f"Assembled {len(overlay.files)} content files and one SDK NRO")


if __name__ == "__main__":
    main()
