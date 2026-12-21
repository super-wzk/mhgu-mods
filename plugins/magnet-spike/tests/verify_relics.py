"""Replay the three native weapon trees against the packaged SDK and GU 1.4."""
import json
import os
from pathlib import Path
import struct
import sys

PLUGIN = Path(__file__).resolve().parents[1]
REPO = PLUGIN.parents[1]
sys.path.insert(0, str(REPO / "plugins/mhgu-sdk-runtime/tests"))
from gu_replay import Game, MANAGER, SDK_NRO
from verify_equipment_registry import (
    BASE_FNS, LEVEL_FNS, MSG_FNS, SHOP_FNS, PWL_FNS, EQUIPMENT_HOOKS,
    WEAPON_CREATE_FNS, WEAPON_PROCESS_FNS, install_fake_heap, make_table_obj,
)

BASE = {**BASE_FNS, 1: (40, 0xF80F0, 0xF812C, 0xF8158)}
LEVEL = {**LEVEL_FNS, 1: (20, 0xF9A6C, 0xF9AA8, 0xF9AD4)}
MSG = {**MSG_FNS, 1: (8, 0xFA640, 0xFA67C, 0xFA6A8)}
SHOP = {**SHOP_FNS, 1: (16, 0x4B14A4, 0x4B14E0, 0x4B150C)}
SLOTS = {0: 0, 1: 1, 11: 10}


def load_tables(g, se, table):
    empty = g.alloc(128)
    for i in range(20, 48):
        g.put(se + 4*i, empty)
    for kind, slot in SLOTS.items():
        for name, desc, index in (("Base", BASE[kind], 20+slot), ("Level", LEVEL[kind], 34+slot)):
            raw = (table / f"weapon{kind:02}{name}Data.w{kind:02}d").read_bytes()
            count, = struct.unpack_from("<I", raw, 4)
            width = (len(raw)-8)//count
            obj = make_table_obj(g, desc, count)
            g.put(se + 4*index, obj)
            if name == "Base":
                g.put(se + 4*(48+slot), make_table_obj(g, MSG[kind], count))
                g.put(se + 4*(97+kind), make_table_obj(g, PWL_FNS, 200))
            for i in range(count):
                row = raw[8+i*width:8+(i+1)*width]
                if name == "Base":
                    row = row[:-10] + row[-10::2] + row[-9::2]
                g.cpu.mem_write(g.get(obj+108) + i*desc[0] + 4, row)


def check_tree(g, se, kind, cat, items):
    def materials(ptr):
        return [[g.half(ptr+2*i), g.cpu.mem_read(ptr+8+i, 1)[0]]
                for i in range(4) if g.half(ptr+2*i)]

    expected = {}
    for item in items:
        wid = item["id"]
        head = g.run(0x13C208, se, cat, wid)
        assert head and g.get(head+4) == wid, (kind, wid, g.logs[-10:])
        if "derived_from" in item:
            edge = item["derived_from"]
            parent = g.run(0x13C208, se, cat, edge["from"])
            assert g.cpu.mem_read(parent+28, 1)[0] == edge["level"]
            assert g.cpu.mem_read(parent+33, 1)[0] == wid
            expected[wid, 1] = edge["recipe"]["materials"]
        for i, level in enumerate(item["levels"]):
            row = g.run(0x127070, head, i)
            assert (g.half(row+12), g.half(row+16)) == (level["attack"], level["element_value"])
            if "upgrade_recipe" in level:
                expected[wid, i+2] = level["upgrade_recipe"]["materials"]
            if wid == 200:
                assert [g.run(0xF4724, row, c) for c in range(7)] == level["sharpness"]
                for skill in range(3):
                    end = g.run(0xF4760, row, skill)
                    assert end == 400 + skill*25 and g.run(0xF4794, row, end) == 6
    create = make_table_obj(g, WEAPON_CREATE_FNS, 0, f"weaponCreateW{kind:02}".encode())
    process = make_table_obj(g, WEAPON_PROCESS_FNS, 1, f"weaponProcessW{kind:02}".encode())
    g.run(0x4CA0C4, create, g.alloc(16))
    g.run(0x4CA540, process, g.alloc(16))
    assert g.get(create+100) == 1 and g.get(process+100) == len(expected)+1
    row = g.get(create+108)
    assert g.half(row+6) == 201 and materials(row+10) == items[1]["forge_recipe"]["materials"]
    actual = {}
    for i in range(1, len(expected)+1):
        row = g.get(process+108) + 36*i
        actual[g.half(row+4), g.half(row+6)] = materials(row+8)
    assert actual == expected
    print(f"w{kind:02}: forge, {len(actual)} upgrades/derivations and sharpness passed")


def verify():
    table = Path(os.environ["MHGU_ROMFS"]) / "nativeNX/table"
    nx = PLUGIN / "dist/magnet-spike/romfs/nativeNX"
    g = Game((REPO / "mhgu/main.elf").read_bytes())
    install_fake_heap(g)
    g.inline_hooks = g.inline_hooks | EQUIPMENT_HOOKS | {0xF4724}
    trees = {}
    for kind in SLOTS:
        path = f"table/equipment/weapon/w{kind:02}/frontier_relics.json"
        data = (nx / path).read_bytes()
        g.romfs["app:/nativeNX/" + path] = data
        trees[kind] = json.loads(data)["equipments"]
    lang = g.alloc(512)
    g.put(0x188CA48, lang)
    g.cpu.mem_write(lang+165, b"\x08")
    g.put(0x188C76C, MANAGER)
    sdk = g.load(SDK_NRO, 0x6000000)
    for callback in ("forge_onLoad", "forge_onInit"):
        g.run(sdk[callback], MANAGER)
    se = g.alloc(600)
    g.put(0x1856B18, se)
    load_tables(g, se, table)
    for addr in (0x13CC80, 0x13C630, 0x4CA0C4, 0x4CA540, 0x6E7E08):
        g.stub(g.trampolines[addr], lambda *_: 1)
    for _ in range(2):
        g.run(0x13CC80, se)
    g.run(0x13DDB0, se, count=50000000)
    g.run(0x13C630, se)
    cats = {g.run(0xDAEA4, i): i for i in range(7, 21)}
    manager = g.alloc(2200)
    for kind, slot in SLOTS.items():
        g.put(manager + 4*(505+slot), make_table_obj(g, SHOP[kind], 1))
    g.run(0x6E7E08, manager)
    for kind, slot in SLOTS.items():
        shop = g.get(manager + 4*(505+slot))
        assert g.get(shop+100) == 2 and g.half(g.get(shop+108)+20) == 200
        check_tree(g, se, kind, cats[kind], trees[kind])


def verify_hammer():
    sys.path.insert(0, str(REPO / "plugins/great-sword-extreme/tests"))
    from verify_style import boot, api_for, character_save, select_character, PROVIDER, PROVIDER_BASE

    nx = PLUGIN / "dist/magnet-spike/romfs/nativeNX"
    table = json.loads((nx / "table/equipment/weapon/w16/magnet_spike.json").read_bytes())
    saved = character_save({}, equipment=4129, upgrade=2)
    g = boot((REPO / "mhgu/main.elf").read_bytes(), saved, order=())
    for path, addr in ((PROVIDER, PROVIDER_BASE), (nx / "plugins/magnet_spike.nro", 0x9200000)):
        plugin = g.load(path, addr)
        for callback in ("forge_onLoad", "forge_onInit"):
            g.run(plugin[callback], MANAGER)
    manager = g.alloc(40032)
    g.put(0x1885B58, manager)
    eq, actor = manager + 124, g.alloc(16000)
    g.cpu.mem_write(eq + 28, struct.pack("<3H", 14, 1, 0))
    select_character(g, 0)
    api = api_for(g, b"mhgu::WeaponRegistryV9", b"WPN9")
    model = g.get(api + 32)
    for row in table["equipments"]:
        assert g.string(g.run(model, row["id"], 0)) == row["model"]
        assert g.string(g.run(model, row["id"], 1)) == row.get("archive", table["archive"])
    level = g.run(g.get(api + 28), 4129, 2)
    assert struct.unpack("<hhhBbBBB", g.cpu.mem_read(level, 11)) == (330, 40, 0, 0, 0, 3, 149, 10)
    g.put(actor + 5060, eq)
    g.put(actor + 5068, 1)
    g.put(manager + 28, actor)
    for remaining, colour in ((450, 6), (411, 6), (410, 5), (400, 5), (331, 5), (330, 4)):
        assert g.run(0x29CDFC, actor, remaining) == colour, remaining
    print("Saved 4129 Lv.3, blast, slots, sharpness and all Magnet Spike archive bindings passed")


if __name__ == "__main__":
    verify()
    verify_hammer()
