"""Translate the Abyssal MH4P equipment and material rows into SDK manifests."""
import importlib.util
import hashlib
import json
import struct
import sys

from frontier_quest import archive, emit, members



def abyssal_lance_materials(path, gu):
    """Match GU w03/028 solid eye pass. Preserve names, textures and the separate tip overlay."""
    donor, = (unpack() for name, typ, _, _, unpack in members(
        (gu / "arc/weapon/w03/028.arc").read_bytes())
        if typ == 0x2749C8A8 and name.endswith(r"\lan028"))
    if hashlib.sha256(donor).hexdigest() != "5c7352cf38c1cecb4776e63bac86af6a36c4bc4472a2bfb0978df31ed28fea66":
        raise ValueError("Unexpected GU lance donor")
    def offsets(raw):
        return range(struct.unpack_from("<I", raw, 24)[0],
                     struct.unpack_from("<I", raw, 24)[0] + 60 * struct.unpack_from("<I", raw, 8)[0], 60)
    tmpl, = (list(struct.unpack_from("<15I", donor, pos)) for pos in offsets(donor)
             if struct.unpack_from("<I", donor, pos + 4)[0] == 2090713254)
    block = donor[tmpl[13]:tmpl[13] + tmpl[2]]
    seen = set()
    def transform(name, typ, unpack):
        if typ != 0x2749C8A8:
            return None
        data = bytearray(unpack())
        if hashlib.sha256(data).hexdigest() not in (
            "35c6491699d66de6e416a31e7bf8412d3b8d0ab383b6b2bb1a6535847acc5511",
            "4292f1e572f5c81cc26687e34152a2e8a924651c1191f1d606353474aaa2d723",
        ):
            raise ValueError("Unexpected Abyssal lance material")
        rows = [(pos, list(struct.unpack_from("<15I", data, pos))) for pos in offsets(data)]
        pos, old = next((pos, r) for pos, r in rows if r[1] == 0x3348CEBE)
        start = old[13]
        delta = len(block) - old[2]
        data[start:start + old[2]] = block
        for off, row in rows:
            if off == pos:
                row = tmpl.copy()
                row[1], row[13] = old[1], start
            elif row[13] > start:
                row[13] += delta
            struct.pack_into("<15I", data, off, *row)
        seen.add(name.rsplit("\\", 1)[-1])
        return name, bytes(data)
    result = archive(path, transform)
    if seen != {"lan199", "sld199"}:
        raise ValueError("Missing Abyssal lance or shield")
    return result


def greatsword_display(entry):
    """Route the two group-1 charge meshes through GU's pl_w00_g01."""
    if (entry["id"], entry["model_id"], entry["model"]) != (218, 303, r"weapon\w00\two124\two124"):
        raise ValueError("Unexpected Abyssal greatsword model")
    pwl = entry["pwl"]
    if pwl["gmk_mot_no"] != 1 or pwl["disp_type"] not in (0, 1):
        raise ValueError("Unexpected Abyssal greatsword PWL")
    # PWLF supplies only the motion number. The unused GU row 124 has
    # display 0, which never clears group 1. Display 1 hides it on channels
    # 0/1/2/3/9 and shows it on 10/11/12, leaving group 0 intact.
    pwl["disp_type"] = 1


def greatsword_charge(data, table, gu, lab):
    """Bind Cafe add00/add01 to the same GU charge stages as Shen Gaoren."""
    sys.path.insert(0, str(lab / "vendor/MHGU-Definitive-Edition-main/tools"))
    import mrl_anim

    donor = (gu / "arc/weapon/w00/028.arc").read_bytes()
    mrl, = (unpack() for _, kind, _, _, unpack in members(donor) if kind == 0x2749C8A8)
    stages, = mrl_anim.material_anims(mrl)[1].values()
    if len(stages) != 3:
        raise ValueError("Expected the three GU w00/028 charge stages")

    # Only these two materials animate. Their blocks occupy the tail of the
    # pinned MRL. Keep the MOD name hashes, shader parameters and texture slots.
    animations = mrl_anim.material_anims(data)[1]
    del data[struct.unpack_from("<I", data, table + 56)[0]:]
    for index in (0, 2):
        offset = table + 60 * index
        words = struct.unpack_from("<15I", data, offset)
        source, = animations[words[1]]
        uv, *pulse = source["tracks"]
        entries = []
        for stage in stages:
            color, = stage["tracks"]
            # GU 028 has constant RGB per stage. Keep the Cafe UV period
            # and add01 alpha pulse, with looping but no auto-start.
            rgb = color["keys"][0][1:4]
            alpha = ([(k[0], k[4]) for k in pulse[0]["keys"]] if pulse else
                     [(0, 1.), (source["frames"], 1.)])
            keys = [(frame, *rgb, a) for frame, a in alpha]
            entries.append(dict(name=stage["name"], frames=source["frames"],
                                flags=(2 << 2) | 1, tracks=[uv, dict(color, keys=keys)]))
        block = mrl_anim.build(entries)
        data.extend(bytes(-len(data) % 16))
        # GU 6030A5D8 -> 603090CC selects slots 0/1/2 only on type 8.
        struct.pack_into("<I", data, offset + 24, (words[6] & ~(255 << 21)) | (8 << 21))
        struct.pack_into("<I", data, offset + 48, len(block))
        struct.pack_into("<I", data, offset + 56, len(data))
        data.extend(block)


def greatsword_materials(path, gu, lab=None):
    """Accept the 002 original or the reflection-corrected Dev05 archive."""
    if lab is None:
        lab = next(p for p in path.resolve().parents if (p / "vendor/MHGU-Definitive-Edition-main/tools/mrl_anim.py").is_file())

    def transform(name, kind, unpack):
        if kind != 0x2749C8A8:
            return None
        data = bytearray(unpack())
        if hashlib.sha256(data).hexdigest() not in (
            "9593f6a34cf35f4df929e8c9c1f0afda8836d5725edeb4c367712fdbc19266a9",
            "7f50e488cafe1500c21c9c8c0c1afbe2c3996d58fe7379c325c5dc936f8263bd",
        ):
            raise ValueError("Unexpected Abyssal greatsword MRL")
        # The standard blade has bMaterialStdEnvMap=0. The other three
        # materials use CBMaterialConstant. None supplies an environment
        # reflection gain. Preserve the sphere/BC4 bindings and charge tracks.
        table = struct.unpack_from("<I", data, 24)[0]
        for i in range(4):
            words = struct.unpack_from("<15I", data, table + 60*i)
            block = words[13]
            params = (struct.unpack_from("<3I", data, block + 12*j)
                      for j in range(words[6] & 4095))
            cb, = (value for tag, value, key in params if tag & 15 == 1 and key == 0x6C801214)
            struct.pack_into("<3f", data, block + cb + 16, 0., 0., 0.)
        greatsword_charge(data, table, gu, lab)
        return name, bytes(data)
    return archive(path, transform)

WEAPONS = {
    0: (218, "two"), 1: (215, "one", "sld"), 2: (215, "ham"),
    3: (215, "lan", "sld"), 4: (219, "hbg"), 6: (215, "lbg"),
    7: (217, "ken", "saya"), 8: (215, "axe"), 9: (216, "gun", "sld"),
    10: (216, "bow", "ya"), 11: (215, "sou_l", "sou_r"), 12: (219, "hue"),
}


def emit_json(output, path, value):
    emit(output, path, (json.dumps(value, ensure_ascii=False, indent=2) + "\n").encode())


def codecs(format_tool):
    spec = importlib.util.spec_from_file_location("mh4p_formats", format_tool)
    formats = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(formats)
    return formats


def items(dest, formats, tables, texts, item_ids, namespace="abyssal-water"):
    base, rows = tables[r"table\itemData"]
    text_base, localized = texts["itemData"]
    entries = []
    for old, new in item_ids.items():
        row = rows[old - base]
        if len(row) != 44:
            raise ValueError("Unexpected item row size")
        item = dict(
            id=new,
            name=formats.localized(localized, 2 * old - text_base),
            description=formats.localized(localized, 2 * old - text_base + 1),
            item_type=row[4], rarity=row[5], max_carry=row[6],
            sort_id=struct.unpack_from("<H", row, 7)[0],
            icon_type=row[16], icon_color=row[17], se_type=row[18],
            sell_price=struct.unpack_from("<I", row, 19)[0],
            buy_price=struct.unpack_from("<I", row, 23)[0],
            category_value=row[27], category_types=list(struct.unpack_from("<8H", row, 28)),
        )
        for i, field in enumerate(("account", "supply", "eatable", "show_window", "appraise",
                                   "chougou", "infinity"), 9):
            item[field] = bool(row[i])
        entries.append(item)
    emit_json(dest, f"table/item/{namespace}.json", {"items": entries})


def indexed(row, key, count):
    return [row[f"{key}[{i}]"] for i in range(count)]


def forge_recipe(row, ids):
    def materials(key, count):
        return [ids.get(item, item) for item in indexed(row, key, count)]

    return dict(
        level=row["mLv"], items=materials("mItem", 4), nums=indexed(row, "mNum", 4),
        category=row["mCategory"], rank=row["mRank"], pieces=materials("mPiece", 3),
        piece_nums=indexed(row, "mPieceNum", 3), display_flag=row["mDispFlag"],
        keys=materials("mKey", 4),
    )


def level_fields(kind, level, sharpness):
    value = dict(
        level=level["mLevel"], attack=level["mAttack"], defense=level["mDefense"],
        affinity=struct.unpack("<b", bytes([level["mAffinity"]]))[0], slots=level["mSlotCount"],
    )
    if kind in (4, 6):
        value.update(deviation=level["mBure"], reload_speed=level["mReloadSpeed"], recoil=level["mRecoil"])
        for key, field, count in (
            ("special_shots", "mDownShot" if kind == 4 else "mQuickShot", 5),
            ("unique_shell", "mUniqueShell", 5),
            ("unique_have_shell_count", "mUniqueHaveShellCount", 5),
            ("unique_shell_count", "mUniqueShellCount", 5),
            ("load_shell_count", "mLoadShellCount", 33),
            ("load_enable_shell", "mLoadEnableShell", 33),
        ):
            value[key] = indexed(level, field, count)
    elif kind == 10:
        value.update(
            element_value=level["mElementValue"], arc_shot=level["mKyoku"],
            charge_levels=level["mTameDankai"], charge_shots=indexed(level, "mCShotKind", 4),
            coatings=indexed(level, "mLoadEnableBottle", 12),
        )
    else:
        curve, bounds = sharpness
        if curve != level["mKireType"]:
            raise ValueError("Sharpness curve does not match weapon level")
        value.update(
            sharpness_type=curve, sharpness_level=level["mKireLevel"], sharpness=bounds,
            element_value=level.get("mElementValue", level.get("mElementValue1", 0)),
            element_value2=level.get(
                "mElementValue2", level.get("mBinElementValue", level.get("mShootLevel", level.get("mFueMusicType", 0))),
            ),
        )
    return value


def equipment(source, dest, formats, weapons_tool, resident, sections, tables, texts, item_ids, *, namespace="abyssal-water", weapons=WEAPONS, equipment_id=225, model_id=303):
    layout = formats.layouts(weapons_tool)
    sharpness = {(kind, old, level): (curve, bounds[:7]) for kind, old, level, curve, *bounds
                 in struct.iter_unpack("<4B8H", sections.get("KIRX", b"")[4:])}
    pwl_rows = {name: unpack() for name, _, _, _, unpack in members(resident.read_bytes())
                if "\\pwl\\" in name or name==r"table\kireajiData"}
    pwl_fix = sections.get("PWLF", bytes(4))
    fixes = {(formats.cstr(pwl_fix, offset), model): (before, after)
             for offset, model, before, after in struct.iter_unpack(
                 "<IHBB", pwl_fix[4:4 + 8 * struct.unpack_from("<I", pwl_fix)[0]])}
    for kind, (old, *prefixes) in weapons.items():
        tag = f"{kind:02}"
        base, rows = tables[f"table\\weapon{tag}BaseData"]
        if (base, len(rows)) != (old, 1):
            raise ValueError(f"Unexpected source weapon row for w{tag}")
        row = layout.base_layout(kind).dec(rows[0])
        model = row["mModelID"]
        model_path = source / f"arc/weapon/w{tag}/{model:03}.arc"
        model_arc = greatsword_materials(model_path, resident.parents[2]) if kind == 0 and namespace=="abyssal-water" else model_path.read_bytes()
        if kind == 3 and namespace == "abyssal-water":
            model_arc = abyssal_lance_materials(model_path, resident.parents[2])
        models = {name.rsplit("\\", 1)[-1]: name for name, kind, *_ in members(model_arc)
                  if kind == 0x58A15856}
        primary, *offhand = [models[f"{prefix}{model:03}"] for prefix in prefixes]
        archive = f"arc/weapon/{namespace}/w{tag}/model"
        emit(dest, archive + ".arc", model_arc)
        pwl_key = f"weapon\\w{tag}\\pwl\\pl_w{tag}"
        pwl_data = pwl_rows[pwl_key]
        pwl_offset = 8 + 16 * model
        # The source appends no PWL row for models beyond the GU table.
        # Carry the existing row where present, including the GS motion override.
        pwl = None
        if pwl_offset + 16 <= len(pwl_data):
            motion, display, carry, *params = struct.unpack_from("<3I4B", pwl_data, pwl_offset)
            pwl = dict(gmk_mot_no=motion, disp_type=display, carry_type=carry, sub_param=params)
        if (pwl_key, model) in fixes:
            before, after = fixes[pwl_key, model]
            if pwl is None or pwl["gmk_mot_no"] not in (before, after):
                raise ValueError(f"Unexpected weapon-list motion for w{tag}")
            pwl["gmk_mot_no"] = after
        text_base, localized = texts[f"weapon{tag}MsgData"]
        creates = [layout.CREATE.dec(raw) for raw in tables[f"table\\weaponCreateW{tag}"][1]]
        levels = [layout.level_layout(kind).dec(raw) for raw in tables[f"table\\weapon{tag}LevelData"][1]]
        if "KIRX" not in sections and kind not in (4,6,10):
            curves = pwl_rows[r"table\kireajiData"]
            for level in levels:
                curve = level["mKireType"]
                if curve >= struct.unpack_from("<I", curves, 4)[0]:
                    raise ValueError("missing GU sharpness curve")
                sharpness[kind,old,level["mLevel"]] = curve,struct.unpack_from("<7H", curves, 8+14*curve)
        entry = dict(
            id=218 if namespace=="abyssal-water" and equipment_id==225 and kind in (0,1,2,3,4,6,7,8,9,10,11,12) else equipment_id, model_id=model_id, archive=archive.replace("/", "\\"), model=primary,
            sound_request=row["mSrqrNo"], sound_material=row["mSndMaterial"],
            limit_level=row["mMaxLvForLimit"], rarity=row["mRare"],
            price=row["mPrice"], price_change_level=row["mPriceChangeLv"],
            element=row["mElement1"] if kind == 11 else row.get("mElement", 0),
            element2=row.get("mElement2", row.get("mBinType", row.get("mShootType", 0))),
            color_index=row["mColorIndex"], sort_id=row["mSortID"], named=row["mNamed"],
            special_skill=row["mSpecialSkill"],
            derive_level=indexed(row, "mDeriveLv", 5), derive_id=indexed(row, "mDeriveID", 5),
            creates=[forge_recipe(recipe, item_ids) for recipe in creates if recipe["mNo"] == old],
            levels=[level_fields(kind, level, sharpness.get((kind, old, level["mLevel"])))
                    for level in levels if level["mNo"] == old],
        )
        if offhand:
            entry["offhand_model"] = offhand[0]
        if pwl is not None:
            entry["pwl"] = pwl
        if kind == 0 and namespace == "abyssal-water":
            greatsword_display(entry)
        if len(entry["levels"]) != row["mMaxLv"] or (not entry["creates"] and namespace!="dire_miralis"):
            raise ValueError(f"Incomplete recipe or level data for w{tag}")
        for i, key in enumerate(("name", "details", "final_name", "final_details", "limit_name", "limit_details")):
            entry[key] = formats.localized(localized, 6 * old - text_base + i)
        emit_json(dest, f"table/equipment/weapon/{namespace}/w{tag}.json", {"weapon": kind, "equipments": [entry]})


def build_gear(source, dest, format_tool, weapons_tool, resident, item_ids):
    formats = codecs(format_tool)
    carrier = source / "mhgu_002/abyssal_lagiacrus.bin"
    sections = dict(formats.sections(carrier.read_bytes()))
    tables = {name: (base, rows) for name, base, rows in formats.tables(sections["TBLA"])}
    texts = {name: (base, rows) for name, base, rows in formats.texts(sections["TXTA"])}
    items(dest, formats, tables, texts, item_ids)
    equipment(source, dest, formats, weapons_tool, resident, sections, tables, texts, item_ids)
