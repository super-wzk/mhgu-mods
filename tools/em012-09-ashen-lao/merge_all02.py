"""Add the local Ashen Lao payload to the original BBG1 All-02 without replacing other mods."""
import argparse
import csv
import hashlib
import io
import json
import struct
from pathlib import Path

MOD = "19-ashen-lao"
ROOT = MOD + "/romfs/nativeNX/"
FORT = "15-em019-02-shen-gaoren/romfs/nativeNX/"
NRO = FORT + "plugins/em019_02_shen_gaoren.nro"
STAGE = FORT + "arc/stage/m51d/m51d.arc"
ORIGINAL = {
    NRO: "b2e04d01dde81731b7854133a74282392358f1b6d4087091ce40f534c67e33f4",
    STAGE: "4c74c7cfe4a4e17b686b8a4696c79573d03e2683ddfba35abe48168d5e1a30f0",
}
QUEST = 11003127


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def load(path):
    return json.loads(path.read_bytes())


def sequences(path):
    data = path.read_bytes()
    magic, version, _, count = struct.unpack_from("<4sIII", data)
    require((magic, version) == (b"STQR", 8), path)
    start, = struct.unpack_from("<I", data, 36)
    return {struct.unpack_from("<I", data, start + i * 140)[0] for i in range(count)}


def check_ids(mods):
    count = 0
    for table in mods.glob("*/romfs/nativeNX/table/**/*.json"):
        cat = table.relative_to(mods).parts[4]
        if cat not in ("quest", "item", "equipment", "monster_reward"):
            continue
        count += 1
        data = load(table)
        if cat == "quest":
            for row in data:
                species = row.get("required_species", [])
                require(row["quest_id"] != QUEST and 10050 not in row.get("icons", []), table)
                require(2316 not in (species if isinstance(species, list) else [species]), table)
        elif cat == "item":
            require(not any(x["id"] in (20489, 20490) for x in data["items"]), table)
        elif cat == "monster_reward":
            require(not any(x["species"] == 2316 for x in data["rewards"]), table)
        elif data.get("weapon") in (1, 2, 4):
            require(not any(x.get("id") == 232 for x in data.get("equipments", [])), table)
    banks = list(mods.glob("*/romfs/nativeNX/sound/bgm/battle/*.stqr"))
    for bank in banks:
        require(not sequences(bank).intersection({0x9F8, 0x9F9, 0x9FA}), bank)
    print(f"IDs clear in {count} tables and {len(banks)} battle banks")


def launcher(source):
    text = source.decode("utf-8-sig").replace("\r\n", "\n")
    edits = [
        ("Count -ne 20", "Count -ne 21", 2),
        ("questIds.Count -ne 31", "questIds.Count -ne 32", 1),
        ("31 quests", "32 quests", 2),
        ("                [int]$q.quest_id", """                if ($q.quest_id -eq 11003127 -and ($mod -ne '19-ashen-lao' -or $q.required_species -ne 2316 -or $q.required_map -ne 51 -or $q.star -ne 14)) {throw '岩山龙任务依赖异常。'}
                [int]$q.quest_id""", 1),
        ("if ($CheckOnly -and $Quick) {", """foreach ($entry in $manifest.ashen_files.PSObject.Properties) {
    if ((Get-FileHash -LiteralPath (Join-Path $mods $entry.Name)).Hash -ne $entry.Value) {throw "岩山龙文件变化 $($entry.Name)"}
}
if ($CheckOnly -and $Quick) {""", 1),
    ]
    for old, new, n in edits:
        require(text.count(old) == n, old)
        text = text.replace(old, new)
    return text.encode("utf-8-sig")


def prepare(src, dest):
    source, mods = src / "mods", dest / "mods"
    test = load(dest / "test-manifest.json")
    old = load(src / "test-manifest.json")
    payload = old["ashen_files"]
    require(dest.name == test["name"] == "Frontier-1130-BBG1-All-02", dest)
    require(test["sdk_sha256"] == old["sdk_sha256"], "SDK mismatch")
    require((src / "hooks.csv").read_bytes() == (dest / "hooks.csv").read_bytes(), "Hook mismatch")
    require(test["mods"] + [MOD] == old["mods"] and not (mods / MOD).exists(), "Load order")
    require(len(test["quests"]) == 31 and QUEST not in test["quests"], "Unexpected quest list")
    require({k: test["mod_files"][k] for k in ORIGINAL} == ORIGINAL, "Unexpected fortress version")
    require(set(payload) & test["mod_files"].keys() == ORIGINAL.keys(), "Unexpected overlap")
    require(test["nros"].keys() == old["nros"].keys(), "Different plugin set")
    for key, value in test["nros"].items():
        require(digest((mods / key).read_bytes()) == value, key)
    check_ids(mods)
    files = {}
    for key, value in payload.items():
        target = mods / key
        require(target.resolve().is_relative_to(mods.resolve()), target)
        if key in ORIGINAL:
            require(digest(target.read_bytes()) == ORIGINAL[key], key)
        else:
            require(key.startswith(ROOT) and target.resolve().is_relative_to(mods / MOD), key)
            require(not any(mods.glob("*/" + key[len(MOD) + 1:])), key)
        files[target] = (source / key).read_bytes()
        require(digest(files[target]) == value, key)
    table = ROOT + "table/quest/ashen-lao.json"
    row, = json.loads(files[mods / table])
    require([row[k] for k in ("quest_id", "required_species", "star", "required_map", "icons")]
            == [QUEST, 2316, 14, 51, [10050]], table)
    require(sequences(source / ROOT / "sound/bgm/battle/bgm_ashen_lao.stqr")
            == {0x9F8, 0x9F9, 0x9FA}, "Missing music")
    order = mods / "load_order.txt"
    require(order.read_text("utf-8-sig").splitlines() == test["mods"], order)
    files[order] = ("\n".join(test["mods"] + [MOD]) + "\n").encode()
    for name in ("launch-manifest.json", "test-manifest.json"):
        path = dest / name
        doc = load(path)
        for field in ("nros", "mods", "quests", "sdk_sha256"):
            require(doc[field] == test[field], field)
        doc.update({k: v for k, v in old.items() if k.startswith("ashen_")})
        doc["ashen_base"] = dest.name
        doc["mods"].append(MOD)
        doc["quests"] = sorted(doc["quests"] + [QUEST])
        doc["nros"][NRO] = payload[NRO]
        doc["quest_files"].update({k: v for k, v in payload.items() if k in old["quest_files"]})
        if "mod_files" in doc:
            doc["mod_files"].update(payload)
        files[path] = (json.dumps(doc, indent=2, ensure_ascii=False) + "\n").encode()
    script = dest / "Launcher.ps1"
    files[script] = launcher(script.read_bytes())
    inventory = dest / "核对/装载指纹.csv"
    rows = list(csv.reader(io.StringIO(inventory.read_text("utf-8-sig"))))
    plugin, = [r for r in rows if r[1] == NRO]
    require(plugin[2] == ORIGINAL[NRO], inventory)
    plugin[2:5] = [payload[NRO], "砦蟹与岩山龙共用", "1"]
    output = io.StringIO()
    csv.writer(output).writerows(rows)
    files[inventory] = output.getvalue().encode("utf-8-sig")
    quests = dest / "全部怪物与任务.csv"
    ext = ROOT + f"loc/quest/questData/questData_{QUEST}.ext"
    arc = ROOT + f"loc/arc/quest/q{QUEST}.arc"
    link = ROOT + f"loc/quest/questLink/questLink_{QUEST}.qdl"
    files[quests] = (quests.read_bytes().rstrip(b"\r\n") +
                     f"\r\n{QUEST},接近！岩山龙,岩山龙,hub,14,2316,61,51,51,0,新增,{table},{ext},{arc},{payload[ext]},{payload[link]}\r\n".encode())
    notes = dest / "测试说明.md"
    files[notes] = notes.read_bytes() + """
## 岩山龙

集会所 G★4《接近！岩山龙》使用旧砦 m51，与砦蟹共用一个插件。第二区起可以提前讨伐。
工房增加三把终阶武器。两种苍色素材来自任务、破坏与剥取。音乐随任务阶段变化。
合包现有 21 个模组目录、28 个 NRO 和 32 个任务。原恢复脚本仅恢复合入岩山龙之前的版本。
""".encode()
    print(f"Verified {len(payload)} files, replacing only two shared payload files")
    return files


def install(files, dest, backup):
    backup.mkdir(parents=True, exist_ok=False)
    previous = {}
    for target in files:
        if target.exists():
            saved = backup / target.relative_to(dest)
            saved.parent.mkdir(parents=True, exist_ok=True)
            previous[target] = target.read_bytes()
            saved.write_bytes(previous[target])
    changed = []
    try:
        for target, data in files.items():
            require((target.read_bytes() if target.exists() else None) == previous.get(target), target)
            target.parent.mkdir(parents=True, exist_ok=True)
            tmp = target.with_suffix(target.suffix + ".assembling")
            with tmp.open("xb") as stream:
                stream.write(data)
            tmp.replace(target)
            changed.append(target)
    except BaseException:
        for target in reversed(changed):
            if target in previous:
                target.write_bytes(previous[target])
            else:
                target.unlink()
        raise
    print(f"Installed {len(changed)} files. Backup of {len(previous)} original files at {backup}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("all02", type=Path)
    parser.add_argument("--install-with-backup", type=Path)
    args = parser.parse_args()
    dest = args.all02.resolve()
    files = prepare(args.source.resolve(), dest)
    if args.install_with_backup:
        install(files, dest, args.install_with_backup.resolve())
