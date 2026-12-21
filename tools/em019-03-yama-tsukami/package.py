"""Assemble Yama's SDK overlay from the 002 nativeNX directory."""
import argparse
import hashlib
import importlib.util
import json
import re
import subprocess
import zlib
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PLUGIN = ROOT / "plugins/em019-03-yama-tsukami"
SDK = "4d5c6fd817f4d7df901eed2369289f317af48d5c"
SDK_NRO = ROOT / "plugins/mhgu-sdk-runtime/mhgu_sdk_runtime.nro"
SPECIES, STAGE, AREAS, QUEST, ICON = 0x0313, 90, 8, 10011581, 6002
OLD_QUEST = 11581
ITEMS = dict(zip(range(3910, 3919), range(6016, 6025)))
CARRIER = "mhgu_002/yama_tsukami.bin"
LANGUAGES = ("eng", "fre", "ger", "ita", "spa", "chT", "chS")
EXT, QDL, GMD = 0x1BBFD18E, 0x00E0BB1C, 0x242BB29A
REM = 0x5B3C302D
STAGE_TOKEN = re.compile(r"(?<![A-Za-z0-9])m01(?=[dan\\_]|$)")
PATH_FIELD = re.compile(rb"[A-Za-z0-9_\\/+.\-]{4,}\x00")


def digest(data):
    return hashlib.sha256(data).hexdigest()


def u16(data, offset):
    return struct.unpack_from("<H", data, offset)[0]


def u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def field(value):
    raw = str(value).encode("ascii")
    assert len(raw) < 16, value
    return raw.ljust(16, b"\0")


class Overlay:
    def __init__(self, source, output, arcpack):
        self.source = source
        self.romfs = output / "romfs/nativeNX"
        self.arcpack = arcpack
        self.inputs = {}
        self.files = {}

    def read(self, path):
        data = path.read_bytes()
        self.inputs[str(path.resolve())] = digest(data)
        return data

    def source_arc(self, rel):
        return self.arcpack.read(self.read(self.source / rel))[1]

    def emit(self, rel, data):
        assert rel not in self.files, rel
        target = self.romfs / rel
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
        self.files[rel] = digest(data)

    def copy(self, rel):
        self.emit(rel, self.read(self.source / rel))

    def json(self, rel, value):
        self.emit(rel, (json.dumps(value, ensure_ascii=False, indent=2) + "\n").encode())

    def arc(self, rel, rows):
        assert len({(name, kind) for name, kind, _ in rows}) == len(rows), rel
        self.emit(rel, self.arcpack.build(rows))


def remap_reward(data):
    out = bytearray(data)
    assert len(out) == 184 and out[8] in (0, 1)
    for index in range(out[9]):
        offset = 24 + 4 * index
        item, amount, _ = struct.unpack_from("<HBB", out, offset)
        if item in ITEMS:
            assert amount == 1
            struct.pack_into("<H", out, offset, ITEMS[item])
    return bytes(out)


def quests(overlay):
    rows = overlay.source_arc("loc/arc/quest/q0011581.arc")
    assert len(rows) == 17 and rows[-9][1] == QDL and rows[-1][1] == EXT
    renames = {
        "b_yama_11581": "b_yama_10011581",
        "z_m01d_034": "z_m90d_034",
        "z_yama_11581": "z_yama_10011581",
        "rem_yama_11581a": "rem_yama90_a",
        "rem_yama_11581b": "rem_yama90_b",
        "rem_yama_11581e": "rem_yama90_e",
        "supp_0011581": "supp_10011581",
        "questPlus_11581": "questPlus_10011581",
        "questLink_0011581": "questLink_10011581",
        "questData_0011581": "questData_10011581",
    }
    for lang in LANGUAGES:
        renames[f"questData_0011581_{lang}"] = f"questData_{QUEST}_{lang}"
    qdl_refs = {**renames, str(OLD_QUEST): str(QUEST)}
    output = []
    for path, kind, data in rows:
        prefix, leaf = path.rsplit("\\", 1)
        path = prefix + "\\" + renames[leaf]
        if kind == EXT:
            data = bytearray(data)
            assert (u32(data, 12), data[20], u16(data, 32), u16(data, 100)) == (OLD_QUEST, 1, SPECIES, 0x13)
            assert all(u16(data, offset) == 0 for offset in (114, 128, 142, 156))
            struct.pack_into("<I", data, 12, QUEST)
            data[20] = STAGE
            struct.pack_into("<H", data, 100, SPECIES)
            # Preserve HP, other difficulty and the original variance profile.
            data[106] = 100  # GU attack row 100 = 6.50
            data[214:219] = bytes(5)
            for index, lang in enumerate(LANGUAGES):
                offset = 223 + 20 * index
                assert u32(data, offset) == GMD
                data[offset + 4:offset + 20] = field(f"{QUEST}_{lang}")
        elif kind == QDL:
            data = bytearray(data)
            for offset in range(8, len(data), 20):
                old = data[offset + 4:offset + 20].split(b"\0", 1)[0].decode("ascii")
                data[offset + 4:offset + 20] = field(qdl_refs.get(old, old))
        elif kind == GMD:
            label = b"questData_0011581"
            size = u32(data, 36)
            assert data[40:41 + size] == label + b"\0"
            replacement = f"questData_{QUEST}".encode("ascii")
            header = bytearray(data[:40])
            struct.pack_into("<I", header, 36, len(replacement))
            data = header + replacement + b"\0" + data[41 + size:]
        elif kind == REM:
            data = remap_reward(data)
        ext = {EXT: "ext", QDL: "qdl", GMD: "gmd"}.get(kind)
        if ext:
            overlay.emit(path.replace("\\", "/") + "." + ext, data)
        output.append((path, kind, bytes(data)))
    overlay.arc(f"loc/arc/quest/q{QUEST}.arc", output)
    overlay.json("table/quest/yama-tsukami.json", [{
        "quest_id": QUEST, "category": "hub", "star": 14, "group": [0, 0, 1],
        "unlock": {"kind": "always"}, "required_species": SPECIES, "required_map": STAGE, "icons": [ICON],
    }])


def stage_name(name):
    name = STAGE_TOKEN.sub("m90", name)
    for old, new in (
        ("map01", "map90"), ("map_01dn", "map_90dn"), ("pec_m01", "pec_m90"),
        ("snd_m01", "snd_m90"), ("bgm_m01", "bgm_m90"),
        ("snd_fs_ase01", "snd_fs_ase90"), ("HD_m01a", "HD_m90a"),
    ):
        name = name.replace(old, new)
    return name


def rename_paths(data, rename):
    return PATH_FIELD.sub(lambda m: rename(m[0].decode("ascii")).encode("ascii"), data)


def stage(overlay):
    rels = ["arc/stage/m90d/m90d.arc", "loc/arc/stage/map_com/m90.arc"]
    rels += [f"arc/stage/m90d/a{area:02}.arc" for area in range(AREAS)]
    rels += [f"{lang}/arc/stage/map_com/m90_{lang}.arc" for lang in LANGUAGES]
    rels += [f"{lang}/arc/stage/mapUI/m90d/a{area:02}_ui_{lang}.arc"
             for lang in LANGUAGES for area in range(AREAS)]
    for rel in rels:
        rows = []
        for name, kind, data in overlay.source_arc(rel):
            # The old Tower suppressed the host's breakable prop loader.
            # SDK resolves these SDLs by private map key and returns no asset
            # when absent. The map's breakable placement table is already empty.
            if kind == 0x4C0DB839 and re.search(r"-k\d\d$", name):
                continue
            if kind == 0x6FF78212 and name == r"stage\m01d\m01d":
                assert u32(data, 4) == 12 and len(data) == 8 + 20 * 12
                data = data[:4] + struct.pack("<I", AREAS) + data[8:8 + 20 * AREAS]
            rows.append((stage_name(name), kind, rename_paths(data, stage_name)))
        overlay.arc(rel, rows)


def sdk_particle_bank(data):
    assert struct.unpack_from("<4s4I", data) == (b"PEL\0", 15, 0, 0, 2)
    offset = 20
    for selector in range(2):
        end = offset + 1 + data[offset]
        assert data[offset + 1:end].startswith(b"effect\\efl\\yama\\")
        record = end + 2
        assert u16(data, record + 0x30) == selector
        offset = record + 160
    assert offset == len(data)
    return data[:12] + struct.pack("<I", 2) + data[20:] + bytes(4)


HOST_TUNE = r"enemy\action_tune\em019_00_actiontune"
PRIVATE_TUNE = r"enemy\action_tune\em019_03_actiontune"
FUP = 0x496F8F22
TUNE_SHA256 = "7f7b39e8a7315a4cba48db29c7a6bdd8e1cacf8c2ae15cadc4f89b6e3ac23169"


def host_tuning(overlay, game):
    path = game / "romfs/nativeNX/arc/enemy/em019_00.arc"
    rows = overlay.arcpack.read(overlay.read(path))[1]
    (kind, data), = [(k, d) for n, k, d in rows if n == HOST_TUNE]
    if (kind != FUP or len(data) != 304 or not data.startswith(b"FUP\0")
            or digest(data) != TUNE_SHA256):
        raise ValueError(f"Unexpected GU 1.4 action tuning in {path}")
    return data


def audit_files_row(overlay, game, rel, tuning):
    # Same GU 1.4 FILES directory and file-ID lookup used by the water port.
    import nso
    image = nso.flat(overlay.read(game / "exefs/main"))[0]
    if digest(image) != "24c208c395c65727b21b5fa91af8381396e70cf421b0fcfee0345d8743298110":
        raise ValueError("Unexpected GU 1.4 main image")
    retail = dict(struct.iter_unpack("<II", image[0x1597EA4:0x1597EA4 + 137*8]))
    row = u32(image, u32(image, 0x1839618) + 4 * retail[0x0013])
    file_ids = 0x152984 + u32(image, 0x1529A0)
    enum = (ROOT / "crates/mhgu-sdk/src/monster/species/resources.rs").read_text("utf8")
    slots = {}
    index = 0
    for variant in enum.split("pub enum ResourceSlot {", 1)[1].split("}", 1)[0].split(","):
        name, _, value = variant.strip().partition("=")
        if name:
            index = int(value) if value else index
            slots[name.strip()] = index
            index += 1
    runtime = (ROOT / "plugins/mhgu-sdk-runtime/src/species/custom.rs").read_text("utf8")
    types = runtime.split("const TYPES:", 1)[1].split("= [", 1)[1].split("];", 1)[0]
    kinds = [int(v, 0) for v in types.split(",") if v.strip()]
    source = (PLUGIN / "src/resources.rs").read_text("utf8")
    overrides = {slots[slot]: path.replace("\\\\", "\\") for slot, path in re.findall(
        r'slot: ResourceSlot::(\w+), path: c"([^"]+)"', source)}
    if len(kinds) != 51 or len(overrides) != 36 or 35 in overrides:
        raise ValueError("Unexpected SDK layout or Yama overrides")

    def key(path, kind):
        return zlib.crc32(path.encode("ascii")) ^ 0xffffffff, kind

    rows = overlay.arcpack.read((overlay.romfs / rel).read_bytes())[1]
    actual = {key(n, k): (n, d) for n, k, d in rows}
    if len(actual) != len(rows) or [n for n, _, _ in rows if n in (HOST_TUNE, PRIVATE_TUNE)] != [HOST_TUNE]:
        raise ValueError("Duplicate ARC keys or unexpected action tuning name")
    result = []
    for slot, kind in enumerate(kinds):
        file_id = u32(image, row + 4 * slot)
        if slot in overrides:
            lookup = key(overrides[slot], kind)
            origin = "override"
        elif file_id == 0xffffffff:
            result.append(dict(slot=slot, source="empty"))
            continue
        else:
            lookup = struct.unpack_from("<II", image, file_ids + 8 * file_id)
            origin = "inherited"
        if lookup not in actual or lookup[1] != kind:
            raise ValueError(f"Unresolved FILES slot {slot} in {rel}: {lookup}")
        path, data = actual[lookup]
        result.append(dict(slot=slot, source=origin, path=path, type=kind, carrier=rel,
                           host_file_id=file_id, size=len(data), sha256=digest(data)))
    if result[35].get("path") != HOST_TUNE or actual[key(HOST_TUNE, FUP)][1] != tuning:
        raise ValueError("FILES slot 35 failed the GU host FUP comparison")
    return result


def monster(overlay, game):
    rel = "arc/enemy/em019_03.arc"
    source = overlay.source_arc(rel)
    tuning = host_tuning(overlay, game)
    entries = [(k, d) for n, k, d in source if n in (HOST_TUNE, PRIVATE_TUNE)]
    if not entries or any(k != FUP or data != tuning for k, data in entries):
        raise ValueError("Yama and Daimyo action tuning differ or are missing")
    assert len(source) - len(entries) == 505
    rename = lambda name: name.replace("em019_00", "em019_03")
    rows = []
    emitted_tune = False
    suction_rows = 0
    for name, kind, data in source:
        if name in (HOST_TUNE, PRIVATE_TUNE):
            if not emitted_tune:
                rows.append((HOST_TUNE, FUP, tuning))
                emitted_tune = True
            continue
        if kind == 0x33A84E14 and "em019_00" in name:
            assert len(data) == 346
            data = bytearray(data)
            for offset in range(26, len(data), 4):
                old = u16(data, offset + 2)
                if u16(data, offset) != 0xFFFF and old in ITEMS:
                    struct.pack_into("<H", data, offset + 2, ITEMS[old])
        if kind == 0x70BB64BA and rename(name) == r"enemy\hit_data\em019_03_attackdata":
            # ID 16 carries damage. ID 100 only captures living targets.
            pos = 16 + 68 * 32
            if (len(data) != 2480 or data[:4] != b"HDE\0"
                    or data[pos+6] != 2 or data[pos+25] != 41
                    or u16(data, pos+4) not in (1, 200)
                    or u16(data, pos+36) != 0 or data[pos+38] != 31):
                raise ValueError("Unexpected Yama suction profile")
            data = bytearray(data)
            struct.pack_into("<H", data, pos+4, 200)
            suction_rows += 1
        if kind == 0x5653C1B0 and name.endswith("em019_00_hitsize"):
            # HDE row 71 selects HTS group 44. The original FU object fixes its
            # center in world space when emitted. SDK world shapes use 0xffff.
            data = bytearray(data)
            count, offset = struct.unpack_from("<II", data, 16 + 8 * 44)
            assert count == 1 and struct.unpack_from("<4HIf", data, offset) == (0, 0, 0, 0, 0, 2300.)
            struct.pack_into("<H", data, offset, 0xFFFF)
        # Motion 0 carries the original dense source poses in an appended bank.
        if kind == 0x76820D81 and name.endswith("em019_00_0"):
            assert data[0x108FB0:0x108FB4] == b"YMR1"
        if kind == 0x5A525C16 and name == r"effect\pel\yama\storm":
            data = sdk_particle_bank(data)
        rows.append((rename(name), kind, rename_paths(bytes(data), rename)))
    if suction_rows != 1:
        raise ValueError("Expected one Yama attack table")
    bug_keys = {
        0x70BB64BA: ("attackdata", 112),
        0x5653C1B0: ("hitsize", 128),
    }
    for name, kind, data in overlay.source_arc("arc/enemy/ems017_01.arc"):
        asset = bug_keys.get(kind)
        if asset and name.endswith(f"ems017_00_{asset[0]}"):
            assert len(data) == asset[1], name
            rows.append((fr"enemy\hit_data\yama_bug_{asset[0]}", kind, data))
    assert sum("yama_bug_" in name for name, _, _ in rows) == 2
    overlay.arc(rel, rows)
    return audit_files_row(overlay, game, rel, tuning)


def load_formats(path):
    spec = importlib.util.spec_from_file_location("port_formats", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def items(overlay, formats):
    source = overlay.read(overlay.source / CARRIER)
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
    overlay.json("table/item/yama-tsukami.json", {"items": entries})



def equipment(overlay, formats, tools):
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
    for kind, old_model, prefixes in ((4, 2, ("hbg",)), (7, 6, ("ken",)),
                                      (9, 5, ("gun", "sld")), (10, 2, ("bow", "ya")),
                                      (12, 15, ("hue",))):
        tag = f"{kind:02}"
        base, raw_bases = tables[f"table\\weapon{tag}BaseData"]
        rows = [layouts.base_layout(kind).dec(row) for row in raw_bases]
        levels = [layouts.level_layout(kind).dec(row)
                  for row in tables[f"table\\weapon{tag}LevelData"][1]]
        creates = [layouts.CREATE.dec(row) for row in tables[f"table\\weaponCreateW{tag}"][1]]
        processes = [layouts.PROCESS.dec(row) for row in tables[f"table\\weaponProcessW{tag}"][1]]
        text_base, localized = text[f"weapon{tag}MsgData"]
        ids = {base + i: 224 + i for i in range(len(rows))}
        archive = f"arc/weapon/yama-tsukami/w{tag}/model"
        model_data = overlay.read(overlay.source / f"arc/weapon/w{tag}/{old_model:03}.arc")
        members = overlay.arcpack.read(model_data)[1]
        models = {name.rsplit("\\", 1)[-1]: name for name, typ, _ in members if typ == 0x58A15856}
        primary, *offhand = [models[f"{prefix}{old_model:03}"] for prefix in prefixes]
        overlay.emit(archive + ".arc", model_data)
        # The 002 carrier has no PWL extensions. These models use the source
        # GU model slot's default motion, display and carry parameters.
        pwl = (0, 0, 0, 0, 0, 0, 0)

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
                id=ids[old], model_id=302, archive=archive.replace("/", "\\"), model=primary,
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
                elif kind == 10:
                    value.update(
                        element_value=level["mElementValue"],
                        arc_shot=level["mKyoku"], charge_levels=level["mTameDankai"],
                        charge_shots=[level[f"mCShotKind[{i}]"] for i in range(4)],
                        coatings=[level[f"mLoadEnableBottle[{i}]"] for i in range(12)],
                    )
                else:
                    curve, bounds = sharpness[kind, old, number]
                    assert curve == level["mKireType"]
                    value.update(sharpness_type=curve, sharpness_level=level["mKireLevel"], sharpness=bounds,
                                 element_value=level.get("mElementValue", level.get("mElementValue1", 0)),
                                 element_value2=level.get("mElementValue2", level.get("mFueMusicType", 0)))
                if kind == 9:
                    value["element_value2"] = level["mShootLevel"]
                entry["levels"].append(value)
            assert len(entry["levels"]) == row["mMaxLv"]
            result.append(entry)
        overlay.json(f"table/equipment/yama-tsukami/w{tag}.json", dict(weapon=kind, equipments=result))
        assigned[tag] = dict(ids=list(ids.values()), model=302, source_model=old_model)
    return assigned, armor.assemble(overlay)



def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("native", "legacy-tools", "format-tool", "icon-tex", "nro", "game", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    args = parser.parse_args()
    sys.path.insert(0, str(args.legacy_tools))
    import arcpack

    subprocess.run(["git", "diff", "--quiet", SDK, "--", "crates", "plugins/mhgu-sdk-runtime"],
                   cwd=ROOT, check=True)
    args.output.mkdir(parents=True, exist_ok=False)
    overlay = Overlay(args.native, args.output, arcpack)
    formats = load_formats(args.format_tool)
    tex = overlay.read(args.icon_tex)
    assert tex.startswith(b"TEX\0")
    overlay.emit("GUI/yama/species/em019_03.tex", tex)
    items(overlay, formats)
    weapons, armor_models = equipment(overlay, formats, args.legacy_tools)
    quests(overlay)
    files_row = monster(overlay, args.game)
    stage(overlay)
    for group in ("mod", "efl", "pel"):
        for asset in sorted((args.native / f"effect/{group}/yama").iterdir()):
            if asset.is_file():
                rel = asset.relative_to(args.native).as_posix()
                data = overlay.read(asset)
                overlay.emit(rel, sdk_particle_bank(data) if group == "pel" else data)
    for track in ("bgm_fu_yama", "fu_tower"):
        overlay.copy(f"sound/bgm/battle/wav/{track}.opus")
    for track in ("cp121", "intwr", "kaze1", "st122", "st130"):
        rel = f"sound/bgm/map/m01d/wav/fu_mt_{track}.opus"
        overlay.emit(rel.replace("m01d", "m90d"), overlay.read(args.native / rel))
    overlay.emit("plugins/em019_03_yama_tsukami.nro", overlay.read(args.nro))
    sdk_data = overlay.read(SDK_NRO)
    sdk_path = args.output / "sdk/romfs/nativeNX/plugins/mhgu-sdk.nro"
    sdk_path.parent.mkdir(parents=True)
    sdk_path.write_bytes(sdk_data)
    manifest = dict(
        sdk_commit=SDK, sdk_sha256=digest(sdk_data), species=SPECIES, host=0x13,
        map=STAGE, stage_carrier=2, areas=AREAS, quest=QUEST, item_ids=ITEMS, icon=ICON,
        species_files_row=files_row, weapons=weapons, armor_models=armor_models, sources=overlay.inputs, files=overlay.files,
    )
    (args.output / "assembly.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf8")
    print(f"Assembled {len(overlay.files)} content files and one SDK NRO")


if __name__ == "__main__":
    main()
