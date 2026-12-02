"""Replay GU wall movement, its command tables and shared knife actions."""
import json
import re
import struct
import sys
import zlib
from pathlib import Path

PLUGINS = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(PLUGINS / "great-sword-extreme/tests"))
from verify_style import (
    CHANGE_ACTION, COMMAND_BIND, COMMAND_UPDATE, DECODE, DISPATCH, ENCODE, MANAGER, STYLE_IDS,
    boot, character_save, hunters, load_registered_style, quest_entries, select_character,
)

WEAPONS = (
    (None, 0, 0x1749A88),
    ("magnet-spike", 0, 0x1749A88), ("tonfa", 0, 0x1749A88),
    ("great-sword-extreme", 0, 0x1749A88), ("sword-shield-extreme", 1, 0x174A354),
    ("long-sword-extreme", 7, 0x174CF64), ("switch-axe-extreme", 8, 0x174D838),
    ("gunlance-extreme", 9, 0x174E110), ("dual-blades-extreme", 11, 0x174F2B4),
)


def motion_lengths(weapon):
    clips = {}
    tag = f"w{weapon:02}"
    for arc, banks in (("com", {b"co_0": 0, b"co_2": 2}), (tag, {tag.encode(): 5})):
        for name, kind, raw in quest_entries(arc + ".arc"):
            bank = banks.get(name.rsplit(b"\\", 1)[-1])
            if kind != 0x76820D81 or bank is None:
                continue
            lmt = zlib.decompress(raw)
            count, = struct.unpack_from("<H", lmt, 6)
            for slot, offset in enumerate(struct.unpack_from(f"<{count}I", lmt, 8)):
                if offset:
                    clips[1000 * bank + slot] = struct.unpack_from("<Ii", lmt, offset + 8)
    return clips


def replay(elf, rows, plugin, weapon, vtable):
    equipment_id = {"magnet-spike": 0x1001, "tonfa": 0x1101}.get(plugin)
    saved = json.loads(character_save({weapon: STYLE_IDS[plugin]} if plugin and not equipment_id else {}))
    if equipment_id:
        saved["data"]["inventory"] = {
            "instances": {"1": {"equipment": equipment_id, "upgrade": 0}}, "equipped": 1, "sets": {},
        }
    g = boot(elf, json.dumps(saved).encode(), ("registry",))
    if plugin:
        nro = PLUGINS / plugin / "dist" / plugin / "romfs/nativeNX/plugins" / (plugin.replace("-", "_") + ".nro")
        if equipment_id:
            exports = g.load(nro, 0x9200000)
            for callback in ("forge_onLoad", "forge_onInit"):
                g.run(exports[callback], MANAGER)
        else:
            load_registered_style(g, nro)
    select_character(g, 0)
    actor, eq, _ = hunters(g)
    if equipment_id:
        eq = g.get(0x1885B58) + 124
        g.put(actor + 5060, eq)
    g.cpu.mem_write(eq + 1236, bytes([weapon]))
    g.put(actor, vtable)
    g.put(actor + 5068, 1)
    g.put(actor + 240, g.alloc(128))
    g.put(actor + 1188, 1)
    g.cpu.mem_write(actor + 28, struct.pack("<f", 2))
    g.cpu.mem_write(actor + 5078, struct.pack("<h", 100))

    def state():
        return g.half(actor + 9478), g.half(actor + 9482)

    def set_action(group, slot):
        g.cpu.mem_write(actor + 9478, struct.pack("<H2xH", group, slot))
        g.put(actor + 4, 0)

    # Leave binding, condition evaluation, action routing, and dispatch live.
    # Supply scene probes, playback and the final write of a successful change.
    g.stub(g.originals[CHANGE_ACTION], lambda _, group, slot, flags: set_action(group, slot) or 1)
    motions = []
    for address in (0x281998, 0x281C30, 0x281D08, 0x281A70):
        g.stub(address, lambda _, clip, *__: motions.append(clip))
    g.stub(0x53A058, lambda *_: motions[-1] if motions else 0)
    for address in (0x13EFD70, 0x2A0624, 0x2B72D4, g.get(vtable + 1992), 0x2E08D0, 0x27D5C4,
                    0x3A5ED0, 0x5584A0):
        g.stub(address, lambda *_: 0)
    if weapon == 9:
        g.put(0x1897F78, g.alloc(17600))
    for offset in (752, 756, 808, 812):
        g.stub(g.get(vtable + offset), lambda *_: 0)
    g.put(0x2126504, g.alloc(128))  # Neutral quest camera.
    lengths = motion_lengths(weapon)

    def sample(frame):
        clip = motions[-1]
        length, loop = lengths[clip]
        packed = g.run(ENCODE, actor, clip)
        assert g.run(DECODE, actor, packed) == clip, (plugin, clip, packed)
        assert packed == (clip // 1000) * 256 + clip % 1000, (plugin, clip, packed)
        end = length - 1
        g.cpu.mem_write(actor + 1204, struct.pack("<HB", packed, 4 * (loop < 0 and frame >= end)))
        g.cpu.mem_write(actor + 1276, struct.pack("<3f", max(0, frame - 2), min(frame, end), end))
        g.cpu.mem_write(actor + 5328, struct.pack("<2f", frame, 2))

    top = False
    g.stub(0x2A8384, lambda *_: int(top))

    for slot in (8, 9, 10, 11):
        for contact, top in ((True, False), (True, True), (False, False)):
            set_action(1, slot)
            motions.clear()
            g.put(actor + 10096, 64 if contact else 0)
            g.cpu.mem_write(actor + 68, struct.pack("<f", 100))
            g.cpu.mem_write(actor + 10057, b"\1")
            g.put(actor + 5116, 0x40)
            g.put(actor + 5140, 0x80000001)
            g.run(DISPATCH, actor)
            shoulder = g.get(actor + 5140)
            sample(lengths[motions[-1]][0] - 1)
            g.run(DISPATCH, actor)
            assert shoulder == 0x80000001, (plugin, slot, hex(shoulder))
            if slot == 8:
                assert state() == (1, 9) and motions == [36], (plugin, state(), motions)
            else:
                if not contact or (slot == 9 and top):
                    expected = (4, 5)
                elif slot == 10 and top:
                    expected = (1, 140)
                else:
                    expected = (1, slot)
                assert state() == expected, (plugin, slot, contact, top, state())
                assert motions == {9: [95, 113], 10: [34], 11: [35]}[slot], (plugin, slot, motions)

    top = True
    g.stub(0x2E8C24, lambda _, out, *__: g.put(out, g.get(actor + 68)) or 1)
    # Drive the native height-interpolation phases to the top, then let the
    # original action choose its own grounded exit from the stick sample.
    for slot, height, clips, walk in (
        (4, 70, [70], 12), (5, 170, [71], 18), (29, 250, [72, 71], 18),
        (137, 70, [5061], 30), (138, 170, [121], 30), (139, 250, [122, 121], 30),
        (140, 170, [73, 71], 18),
    ):
        for moving in (False, True):
            set_action(1, slot)
            motions.clear()
            g.cpu.mem_write(actor + 10057, bytes([137 <= slot <= 139]))
            g.cpu.mem_write(actor + 5136, struct.pack("<h", 120 if moving else 0))
            g.put(actor + 5140, 0)
            g.put(actor + 68, 0)
            g.cpu.mem_write(actor + 11972, struct.pack("<f", height))
            g.run(DISPATCH, actor)
            start = 0
            for frame in range(0, 240, 2):
                sample(frame - start)
                count = len(motions)
                g.run(DISPATCH, actor)
                if len(motions) != count:
                    start = frame
                if state() != (1, slot):
                    break
            assert state() == ((2, walk) if moving else (1, 0)), (plugin, slot, moving, state())
            assert motions == clips, (plugin, slot, motions)

    # Materialize the complete retail tables so GU evaluates competing rows in order.
    directory, tables = g.alloc(120), g.alloc(51 * 4)
    g.put(directory + 104, 51)
    g.put(directory + 116, tables)
    g.stub(0x285F1C, lambda *_: directory)
    for table_id, commands in rows.items():
        table, entries = g.alloc(24), g.alloc(4 * len(commands))
        g.cpu.mem_write(table, struct.pack("<6I", 0, 0, len(commands), len(commands), 0, entries))
        g.put(tables + (table_id - 1000) * 4, table)
        for index, (row, times) in enumerate(commands):
            entry, resource = g.alloc(24), g.alloc(124)
            g.put(entries + index * 4, entry)
            g.cpu.mem_write(entry, struct.pack("<3I3f", 0, 1, resource, *times))
            fields = [struct.unpack_from("<H", row, i)[0] for i in (504, 510, 516, 522)]
            args = [struct.unpack_from("<I", row, i)[0] for i in (528, 536, 544, 552)]
            g.cpu.mem_write(resource + 100, struct.pack("<4H4I", *fields, *args))

    def bind(table_id, frame):
        g.run(COMMAND_BIND, actor, table_id, 0)
        g.cpu.mem_write(actor + 5328, struct.pack("<2f", frame, 2))
        g.cpu.mem_write(actor + 1276, struct.pack("<3f", frame, frame, 100))

    # Retail left-stick directions on the wall, with camera and hunter aligned.
    for slot, yaw in ((10, 0x4000), (11, 0xC000), (32, 0), (33, 0x8000)):
        set_action(1, 9)
        g.put(actor + 5140, 0)
        g.put(actor + 5280, 0)
        g.cpu.mem_write(actor + 5132, struct.pack("<2Hh", yaw, 0, 120))
        bind(1015, 0)
        g.run(COMMAND_UPDATE, actor)
        assert state() == (1, slot), (plugin, slot, hex(yaw), state())

    for table_id, frame, source, slot, clip in (
        (1015, 0, (1, 9), 801, 2170), (1018, 42, (1, 34), 809, 2170),
        (1030, 18, (16, 801), 802, 2178), (1031, 26, (16, 802), 806, 2179),
        (1050, 0, (1, 115), 807, 2180),
    ):
        set_action(*source)
        bind(table_id, frame)
        g.cpu.mem_write(actor + 5136, bytes(2))
        g.put(actor + 5140, 1 << 30)
        motions.clear()
        g.run(COMMAND_UPDATE, actor)
        assert state() == (16, slot), (plugin, table_id, state(), slot)
        g.put(actor + 5140, 0)
        g.put(actor + 10096, 64)
        g.run(DISPATCH, actor)
        assert motions == [clip], (plugin, slot, motions)
        sample(lengths[clip][0] - 1)
        g.run(DISPATCH, actor)
        assert state() == ((1, 115) if slot == 807 else (1, 9)), (plugin, slot, state())

    print(f"{plugin or 'SDK only'}: wall replay passed", flush=True)


if __name__ == "__main__":
    elf = (PLUGINS.parent / "mhgu/main.elf").read_bytes()
    resources = {name: zlib.decompress(raw) for name, kind, raw in quest_entries("com_m0.arc")
                 if kind in (0x4B4C2BD3, 0x5139901D)}
    guild = next(raw for name, raw in resources.items() if name.endswith(b"_guild"))
    refs = list(re.finditer(rb"rPlBaseCmd\0(player[\\a-zA-Z\d_]+)\0", guild))
    rows = {}
    for table_id, first in ((1015, 106), (1018, 131), (1030, 194), (1031, 199), (1050, 255)):
        count, = struct.unpack_from("<I", guild, refs[first].start() - 22)
        rows[table_id] = [
            (resources[ref[1]], struct.unpack_from("<IfIfIf", guild, ref.end())[1::2])
            for ref in refs[first:first + count]
        ]
    for selection in WEAPONS:
        replay(elf, rows, *selection)
