"""Install HC84-Test-002 content with the branch-built BBG1 plugin. No saves or runtime binaries are copied."""
import argparse
from hc84_variant import migrate
import csv
import hashlib
import io
import json
from pathlib import Path
import re
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from frontier_quest import members, EXT, LINK, MESSAGE

SRC = "16-em024-03-hc84"
MOD = "20-em024-03-rusted-kushala"
PREFIX = MOD + "/romfs/nativeNX/"
PLUGIN = PREFIX + "plugins/rust_hc84.nro"
TABLE = PREFIX + "table/quest/hc84.json"
Q = 11024084
SID = 0x0418
SDK = "81e73ab85b45ec6fe15262bad39baac2017537d0d32ee0737d9612994f61c52c"
TYPES = set(range(15)) - {5}
ITEMS = set(range(20491, 20496))


def require(ok, why):
    if not ok:
        raise ValueError(why)


def sha(buf):
    return hashlib.sha256(buf).hexdigest()


def load(p):
    return json.loads(p.read_bytes())


def encode(obj):
    return (json.dumps(obj, ensure_ascii=False, indent=2) + "\n").encode()


def csv_append(path, row):
    text = io.StringIO()
    csv.writer(text).writerow(row)
    return path.read_bytes().rstrip(b"\r\n") + b"\r\n" + text.getvalue().encode()


def check_ids(root):
    for p in root.glob("*/romfs/nativeNX/table/**/*.json"):
        cat = p.relative_to(root).parts[4]
        d = load(p)
        if cat == "quest":
            for r in d:
                ids = r.get("required_species", [])
                require(SID not in (ids if isinstance(ids, list) else [ids]), p)
                require(r["quest_id"] != Q and 10060 not in r.get("icons", []), p)
        if cat == "item":
            require(not ITEMS.intersection(t["id"] for t in d["items"]), p)
        if cat == "monster_reward":
            require(all(t["species"] != SID for t in d["rewards"]), p)
        if cat == "equipment" and d.get("weapon") in TYPES:
            require(all(t["id"] != 233 for t in d["equipments"]), p)


def inspect(payload, slots, sdk):
    nro = payload[PLUGIN]
    services = set(re.findall(rb"mhgu::[a-zA-Z:0-9]+", nro))
    require(sha(sdk) == SDK and services and all(x+b"\0" in sdk for x in services), "SDK endpoints")
    require(struct.pack("<HHI", SID, 1, Q) in nro, "binding")
    def read(rel):
        return payload[PREFIX+rel]
    tab, = json.loads(payload[TABLE])
    require((tab["quest_id"], tab["required_species"], tab["category"], tab["star"], tab["icons"])
            == (Q, SID, "hub", 14, [10060]), TABLE)
    require({i["id"] for i in json.loads(read("table/item/hc84.json"))["items"]} == ITEMS, "items")
    reward, = json.loads(read("table/monster_reward/hc84.json"))["rewards"]
    require((reward["species"], reward["rank"]) == (SID, 4), "breaks")
    weapons = set()
    for key, raw in payload.items():
        if not key.startswith(PREFIX+"table/equipment/"):
            continue
        data = json.loads(raw)
        w, = data["equipments"]
        require(w["id"] == 233 and w["price"] == 140000, key)
        models = {name for name, typ, *_, unpack in members(read(w["archive"].replace("\\","/")+".arc"))
                  if typ == 0x58a15856 and unpack()[:3] == b"MOD"}
        require(w["model"] in models, key)
        weapons.add(data["weapon"])
    require(weapons == TYPES, "weapon types")
    files = {(n, t): sha(unpack()) for n, t, *_, unpack in members(read("arc/enemy/em024_04.arc"))}
    rows = list(csv.DictReader(slots.open(encoding="utf-8-sig")))
    require([int(r["slot"]) for r in rows] == list(range(51)), "FILES")
    for r in rows:
        # HC84-Test-002's FILES digest still applies to each unpacked member.
        r["carrier"] = r["carrier"].replace("em024_03", "em024_04")
        r["key"] = r["key"].replace("em024_03", "em024_04")
        if r["mode"] == "empty":
            require(not r["key"], r["slot"])
            continue
        require(r["carrier"] == "em024_04.arc" and files[r["key"],int(r["type"],16)] == r["sha256"], r["slot"])
        if r["mode"] == "private":
            require(r["key"].encode()+b"\0" in nro, r["name"])
    kinds = {EXT:".ext", LINK:".qdl", MESSAGE:".gmd"}
    matched = set()
    for name, typ, *_, unpack in members(read(f"loc/arc/quest/q{Q}.arc")):
        if typ in kinds:
            rel = name.replace("\\","/")+kinds[typ]
            buf = unpack()
            require(read(rel) == buf, rel)
            matched.add(rel)
            if typ == EXT:
                require(buf[20:22] == bytes([20,0]) and struct.unpack_from("<I",buf,12)[0] == Q, rel)
                require(all(struct.unpack_from("<H",buf,k)[0] == SID for k in (32,100)), "target")
            if typ == LINK:
                require(buf[12:28].rstrip(b"\0") == b"b_m20em024_04", rel)
    require(len(matched) == 9, "EXT/QDL/GMD")
    print(f"Checked {len(services)} SDK names, 51 FILES slots, 14 models and {len(matched)} quest mirrors")


def launcher(path):
    s = path.read_text(encoding="utf-8-sig")
    for old, new, count in [
        ("Count -ne 28", "Count -ne 29", 1),
        ("Count -ne 21", "Count -ne 22", 2),
        ("questIds.Count -ne 32", "questIds.Count -ne 33", 1),
        ("28 NRO, 32 quests", "29 NRO, 33 quests", 2),
        ("                [int]$q.quest_id", """                if ($q.quest_id -eq 11024084 -and ($mod -ne '20-em024-03-rusted-kushala' -or $q.required_species -ne 1048 -or $q.star -ne 14 -or ($q.icons -join ',') -ne '10060')) {throw '锈钢龙任务依赖异常。'}
                [int]$q.quest_id""", 1),
        ("if ($CheckOnly -and $Quick) {", """foreach ($entry in $manifest.hc84_files.PSObject.Properties) {
    if ((Get-FileHash -LiteralPath (Join-Path $mods $entry.Name)).Hash -ne $entry.Value) {throw "锈钢龙文件变化 $($entry.Name)"}
}
if ($CheckOnly -and $Quick) {""", 1),
    ]:
        require(s.count(old) == count, old)
        s = s.replace(old,new)
    return s.replace("\n","\r\n").encode("utf-8-sig")


def plan(src, dest, plugin):
    mods = dest/"mods"
    old = load(src/"test-manifest.json")
    base = load(dest/"test-manifest.json")
    order = mods/"load_order.txt"
    require(base["sdk_sha256"] == SDK and len(base["nros"]) == 28, "All-02 SDK")
    require(len(base["quests"]) == 32 and Q not in base["quests"] and 11003127 in base["quests"], "quests")
    require(base["mods"] == order.read_text(encoding="utf-8-sig").splitlines()
            and len(base["mods"]) == 21 and base["mods"][-1] == "19-ashen-lao", "load order")
    require(not (mods/MOD).exists(), MOD)
    for k,v in base["nros"].items():
        require(sha((mods/k).read_bytes()) == v, k)
    check_ids(mods)
    payload = {}
    for k,v in old["hc84_files"].items():
        require(k.startswith(SRC+"/romfs/nativeNX/") and not set(Path(k).parts)&{"..","."}, k)
        rel = k.split("/",1)[1]
        require("\\" not in rel, rel)
        buf = (src/"mods"/k).read_bytes()
        require(sha(buf)==v, k)
        rel, buf = migrate(rel, buf)
        require(not any(mods.glob("*/"+rel)) and MOD+"/"+rel not in payload, rel)
        payload[MOD+"/"+rel] = buf
    require(len(payload)==44 and PLUGIN in payload, "payload")
    payload[PLUGIN] = plugin.read_bytes()
    slots = src/"HC84-FILES.csv"
    inspect(payload, slots, (mods/next(k for k in base["nros"] if k.endswith("/mhgu-sdk.nro"))).read_bytes())
    hashes = {k:sha(v) for k,v in payload.items()}
    files = {mods/k:v for k,v in payload.items()}
    files[order] = ("\n".join(base["mods"]+[MOD])+"\n").encode()
    for filename in ("launch-manifest.json","test-manifest.json"):
        path = dest/filename
        doc = load(path)
        for field in ("mods","quests","nros","sdk_sha256"):
            require(doc[field] == base[field],field)
        doc["mods"].append(MOD)
        doc["quests"] = sorted(doc["quests"]+[Q])
        doc["nros"][PLUGIN] = hashes[PLUGIN]
        doc["hc84_files"] = hashes
        doc["quest_files"].update({k:v for k,v in hashes.items() if "quest" in k})
        if "mod_files" in doc:
            doc["mod_files"].update(hashes)
        files[path] = encode(doc)
    path = dest/"Launcher.ps1"
    files[path] = launcher(path)
    path = dest/"核对/装载指纹.csv"
    files[path] = csv_append(path,[20,PLUGIN,hashes[PLUGIN],"锈钢龙 HC，All-02 SDK 重编",0,0])
    path = dest/"全部怪物与任务.csv"
    ext = PREFIX+f"loc/quest/questData/questData_{Q}.ext"
    link = PREFIX+f"loc/quest/questLink/questLink_{Q}.qdl"
    quest_arc = PREFIX+f"loc/arc/quest/q{Q}.arc"
    files[path] = csv_append(path,[Q,"不和谐音之风鸣响","锈钢龙","hub",14,SID,4,20,"","","新增",TABLE,ext,quest_arc,hashes[ext],hashes[link]])
    files[dest/"核对/锈钢龙/FILES.csv"] = slots.read_bytes()
    path = dest/"测试说明.md"
    text = path.read_text(encoding="utf-8-sig").replace("合包现有 21 个模组目录、28 个 NRO 和 32 个任务。","")
    files[path] = (text.rstrip()+"""

## 锈钢龙 HC

集会所 G★4《不和谐音之风鸣响》11024084，极圈 m20 昼。物种 1048（0x0418），图标 10060。
合包共 22 个模组目录、29 个 NRO 和 33 个任务。原存档和金手指设置保留。
五种新素材为 20491–20495，工房 14 类终阶各用 233。防具尚未加入工房。
[编号与验收](核对/锈钢龙/README.md) · [资源逐槽核对](核对/锈钢龙/FILES.csv)
""").encode()
    files[dest/"核对/锈钢龙/README.md"] = (Path(__file__).resolve().parents[2]/"plugins/em024-03-rusted-kushala/README.md").read_bytes()
    return files


def install_files(files, dest, backup):
    backup.mkdir(parents=True,exist_ok=False)
    before = {p:p.read_bytes() for p in files if p.exists()}
    for path,buf in before.items():
        copy = backup/path.relative_to(dest)
        copy.parent.mkdir(parents=True,exist_ok=True)
        copy.write_bytes(buf)
    for path,buf in files.items():
        require(path.resolve().is_relative_to(dest.resolve()),path)
        if path in before:
            require(path.read_bytes()==before[path] and path.stat().st_nlink==1,path)
        else:
            require(not path.exists(),path)
    written = []
    try:
        for path,buf in files.items():
            path.parent.mkdir(parents=True,exist_ok=True)
            written.append(path)
            path.write_bytes(buf)
            require(path.read_bytes()==buf,path)
    except Exception:
        for path in reversed(written):
            if path in before:
                path.write_bytes(before[path])
            else:
                path.unlink(missing_ok=True)
        raise


def main():
    p = argparse.ArgumentParser()
    p.add_argument("test002",type=Path)
    p.add_argument("all02",type=Path)
    p.add_argument("nro",type=Path)
    p.add_argument("--backup",type=Path,help="Apply and save replaced metadata to a new directory. Default is check only.")
    a = p.parse_args()
    files = plan(a.test002,a.all02,a.nro)
    if not a.backup:
        return
    install_files(files, a.all02, a.backup)
    print("Installed",MOD,sha(a.nro.read_bytes()))


if __name__ == "__main__":
    main()
