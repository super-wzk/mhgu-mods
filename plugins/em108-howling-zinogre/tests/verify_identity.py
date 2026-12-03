"""Run the packaged NROs against the local GU ARM executable and the generated quest."""

import argparse
import json
import math
import re
import struct
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "plugins/mhgu-sdk-runtime/tests"))
from gu_replay import MANAGER, PLAYER, QUEST, SDK_NRO, Game

MOD = Path(__file__).resolve().parents[1] / "dist/em108-howling-zinogre/romfs/nativeNX"
ENEMY = MOD / "arc/enemy/em108_00.arc"
PLUGIN = MOD / "plugins/em108_howling_zinogre.nro"


def member(path, key, kind=None):
    raw = path.read_bytes()
    for row in range(struct.unpack_from("<H", raw, 6)[0]):
        name, asset_type, size, _, offset = struct.unpack_from("<64s4I", raw, 12 + 80 * row)
        if name.rstrip(b"\0").decode() == key and (kind is None or kind == asset_type):
            return zlib.decompress(raw[offset : offset + size])
    raise ValueError(key)


def verify_sound_assets(raw):
    waves, banks, requests = {}, {}, {}
    for i in range(struct.unpack_from("<H", raw, 6)[0]):
        name, kind, size, _, offset = struct.unpack_from("<64s4I", raw, 12 + i * 80)
        table = {0x79C47B59: waves, 0x15D782FB: banks, 0x1BCC4966: requests}.get(kind)
        if table is not None:
            table[name.rstrip(bytes(1))] = zlib.decompress(raw[offset:offset + size])
    assert len(waves) == 89 and len(banks) == 2 and banks.keys() == requests.keys()
    for name, sb in banks.items():
        sr = requests[name]
        assert sb[:4] == b"SBKR" and sr[:4] == b"SRQR"
        assert struct.unpack_from("<2I", sb, 8) == (1, 100)
        assert struct.unpack_from("<I", sr, 8)[0] == 100
        cursor, samples = 32, set()
        for cue in range(100):
            end = sb.index(0, cursor)
            path = sb[cursor:end]
            assert path in waves and struct.unpack_from("<H", sr, 52 + 132 * cue)[0] == 4096 + cue
            assert sr[54 + 132 * cue] == cue + 1
            samples.add(path)
            cursor = end + 81
        assert cursor == len(sb)
        assert len(samples) == {b"base": 55, b"plus": 34}[name.rsplit(b"\\", 1)[-1]]
    assert all(len(sample) > 120 and any(sample[120:]) for sample in waves.values())


def packaged(native):
    group = Path("loc/arc/village/common.arc")
    before = member(native / group, r"quest\quest_group")
    after = member(MOD / group, r"quest\quest_group")
    rows = dict(struct.iter_unpack("<I3s", before[8:]))
    added = dict(struct.iter_unpack("<I3s", after[-21:]))
    assert before[8:] == after[8:-21]
    assert struct.unpack_from("<I", after, 4)[0] == struct.unpack_from("<I", before, 4)[0] + 3
    assert added == {10337: rows[10334], 10775: rows[10701], 11491: rows[11408]}
    ext = "loc/quest/questData/questData_0010337.ext"
    quest = member(
        MOD / "loc/arc/quest/q0010337.arc", r"loc\quest\questData\questData_0010337"
    )
    assert quest == (MOD / ext).read_bytes()
    assert (
        member(ENEMY, r"enemy\cmd_tbl\em108_00_cmdtbl")
        == (MOD / "enemy/em108_00/main.emc").read_bytes()
    )
    raw = ENEMY.read_bytes()
    verify_sound_assets(raw)
    count = struct.unpack_from("<H", raw, 6)[0]
    materials = set()
    for name, kind, *_ in struct.iter_unpack("<64s4I", raw[12 : 12 + 80 * count]):
        if kind == 0x2749C8A8:
            materials.add(name)
        elif kind == 0x58A15856:
            assert name in materials, f"model precedes material: {name.rstrip(bytes(1))!r}"
    model = member(ENEMY, r"enemy\em108\em108_00\mod\em108_00", 0x58A15856)
    assert model[:4] == b"MOD\0" and struct.unpack_from("<H", model, 6)[0] == 51
    assert struct.unpack_from("<I", model, 32)[0] == 23
    mesh_count = struct.unpack_from("<H", model, 8)[0]
    mesh_table = struct.unpack_from("<I", model, 48)[0]
    bindings = [struct.unpack_from("<I", model, mesh_table + i * 48 + 4)[0] for i in range(mesh_count)]
    assert 8 not in {(b >> 12) & 0xfff for b in bindings}
    assert {37, 38, 39} <= {(b >> 12) & 0xfff for b in bindings if b & 0xfff == 15}
    lmt = member(ENEMY, r"enemy\em108\em108_00\mot\fz_pose")
    count = struct.unpack_from("<H", lmt, 6)[0]
    assert sum(bool(off) for off in struct.unpack_from(f"<{count}I", lmt, 8)) == 114
    directory = Path("loc/arc/quest")
    for source, target, stats in ((10334, 10337, [24,26,20]), (10701,10775,[47,69,62]), (11408,11491,[80,122,118])):
        old, new = f"{source:07d}", f"{target:07d}"
        retail, trial = native / directory / f"q{old}.arc", MOD / directory / f"q{new}.arc"
        data = member(trial, rf"loc\quest\questData\questData_{new}")
        assert data == (MOD / f"loc/quest/questData/questData_{new}.ext").read_bytes()
        assert data[20] == 16 and struct.unpack_from("<I", data, 12)[0] == target
        assert data[40:46] == bytes(6) and data[32] == data[100] == 108
        assert list(data[105:108]) == stats
        links = member(trial, rf"loc\quest\questLink\questLink_{new}")
        assert links == (MOD / f"loc/quest/questLink/questLink_{new}.qdl").read_bytes()
        assert b"b_m16em108_00" in links and b"em072" not in links
        assert member(trial, r"quest\boss\setEmMain\b_m16em108_00") == member(retail, r"quest\boss\setEmMain\b_m16em072_00")
        for lane in range(3):
            key = f"rem_{900000 + target + lane * 20000:06d}"
            assert key.encode() in links and member(trial, "quest\\rem\\" + key) == struct.pack("<fI",1,1) + bytes(176)
        for lang in ("eng","fre","ger","ita","spa","chS","chT"):
            text = member(trial, rf"{lang}\quest\questData\questData_{new}_{lang}")
            assert text == (MOD / lang / f"quest/questData/questData_{new}_{lang}.gmd").read_bytes()
        if target == 11491:
            ex = member(native / directory / "q0041016.arc", r"loc\quest\questData\questData_0041016")
            assert data[106:108] == ex[106:108]
    for clip in (126, 127, 199):
        slot = struct.unpack_from("<I", lmt, 8+4*clip)[0]
        table, n = struct.unpack_from("<II", lmt, slot)
        origin, = [struct.unpack_from("<3f",lmt,k+16) for k in range(table,table+n*36,36)
                    if lmt[k:k+4] == bytes((1,1,0,1))]
        assert origin == (0.,0.,0.), (clip, origin)
    # Root motion lives on GU's root, with one stationary reference for the local joint.
    slot = struct.unpack_from("<I", lmt, 8 + 4 * 151)[0]
    tab, tracks = struct.unpack_from("<II", lmt, slot)
    headers = [tuple(lmt[t : t + 4]) for t in range(tab, tab + 36 * tracks, 36)]
    assert (4, 4, 0, 255) in headers and (1, 1, 0, 1) in headers
    assert struct.unpack_from("<3f", lmt, slot + 16) == (0.0, 0.0, 824.75)
    hts = member(ENEMY, r"enemy\hit_data\em108_00_hitsize")
    bdd = member(ENEMY, r"enemy\hit_data\em108_00_bodydata")
    assert struct.unpack_from("<I", bdd, 8)[0] == 31 and len(bdd) == 16 + 32 * 44
    assert struct.unpack_from("<HH", bdd, len(bdd) - 44) == (65535, 65535)
    assert struct.unpack_from("<6H", bdd, 16) == (23, 65535, 0, 0, 0, 0)
    assert struct.unpack_from("<3f", bdd, 16 + 20) == (0, 15, 20)
    assert struct.unpack_from("<4H", bdd, 16 + 30 * 44 + 6) == (6, 7, 0, 1)
    for group, expected in enumerate((31, 2, 2, 32)):
        count, offset = struct.unpack_from("<II", hts, 16 + 8 * group)
        assert count == expected
        if group == 0:
            assert struct.unpack_from("<2H", hts, offset + 30 * 48 + 4) == (1, 0)
            assert struct.unpack_from("<H", hts, offset + 30 * 48 + 8) == (1,)
        if group == 3:
            last = offset + (count - 1) * 48
            assert struct.unpack_from("<H", hts, last)[0] == 4
            assert struct.unpack_from("<f", hts, last + 12)[0] == 800.0
    return quest


def boot(game, path, addr):
    mount = game.alloc(4)
    game.cpu.mem_write(mount, b"app\0")
    ex = game.load(path, addr, {"forge_fs_getRomFsMountPoint": lambda *_: mount})
    game.run(ex["forge_onLoad"], MANAGER)
    game.run(ex["forge_onInit"], MANAGER)

def bind_atan2(g):
    from unicorn import arm_const as arm

    def atan2(*_):
        values = (g.cpu.reg_read(reg) for reg in (arm.UC_ARM_REG_S0, arm.UC_ARM_REG_S1))
        y, x = (struct.unpack("<f", struct.pack("<I", value))[0] for value in values)
        g.cpu.reg_write(arm.UC_ARM_REG_S0, int.from_bytes(struct.pack("<f", math.atan2(y, x)), "little"))
    g.stub(0x13EFD70, atan2)


def decode(game, payload, number=10337):
    g = game

    def buffered(stream, source, *_):
        g.put(stream, 0x1787AD8)
        g.put(stream + 8, source)
        g.put(stream + 12, 0)
        g.put(stream + 16, len(payload))
        return stream

    g.stub(0x8260D4, buffered)
    g.stub(0x826130, lambda *_: 0)
    g.stub(0x370778, g.alloc)
    g.stub(0x13EFD7C, lambda p, n, *_: g.cpu.mem_write(p, bytes(n)))

    def message_ref(stream, *_):
        g.put(stream + 12, g.get(stream + 12) + 20)
        return 0

    g.stub(0x2321E8, message_ref)
    data = g.alloc(len(payload))
    res = g.alloc(128)
    g.cpu.mem_write(data, payload)
    assert g.run(0x39B658, res, data) == 1
    desc = g.run(0x39B848, res, 0)
    assert g.get(desc + 8) == number
    assert g.cpu.mem_read(desc + 16, 1)[0] == 16
    g.put(QUEST + 164, desc)
    spawn = g.alloc(128)
    placement = member(
        MOD / f"loc/arc/quest/q{number:07d}.arc", r"quest\boss\setEmMain\b_m16em108_00"
    )
    assert struct.unpack_from("<fI", placement) == (1.0, 1)
    g.cpu.mem_write(spawn + 4, placement[8:])
    g.put(QUEST + 5084, spawn)
    g.run(0x3AADCC, QUEST)
    assert g.half(QUEST + 4900) == 108
    assert g.cpu.mem_read(QUEST + 4905, 1)[0] == 1
    assert struct.unpack("<3f", g.cpu.mem_read(QUEST + 4912, 12)) == (
        343.0,
        16.0,
        -2087.0,
    )
    assert g.half(QUEST + 4928) == 0
    return g.half(QUEST + 4900)


def create(g, species):
    # Resolve the original DTI and execute its actual allocator, derived
    # constructor, factory, and initializer. Stub MT allocation and scene linkage.
    g.put(g.get(0x1731E2C + 44 * 4), 0x17324E8)
    heap, vt, alloc = g.alloc(8), g.alloc(36), g.alloc(4)
    g.put(heap, vt)
    g.put(vt + 32, alloc)
    g.stub(0x7AA47C, lambda *_: heap)
    g.stub(alloc, lambda _, n, *args: g.alloc(n))

    def base(actor, *_):
        g.put(actor + 5160, g.alloc(24576))
        g.put(actor + 12, 1)
        return actor

    g.stub(0xACC8C, base)
    g.stub(0xC067EC, lambda *_: 0)
    actor = g.run(0x4EBCC, species, 0, 0, 0, 0, 0)
    actor_table = g.get(actor)
    if species in (108, 109, 110):
        assert actor_table != 0x17D19BC
        descriptor = g.run(g.get(actor_table + 5 * 4), actor)
        assert g.string(g.get(descriptor + 4)) == f"uEm{species:03}_00"
        parent, size, template = (
            (0x18533F8, 51904, 0x1734D44)
            if species == 108
            else (0x1851318, 52000, 0x17D19BC)
        )
        assert g.get(descriptor + 16) == parent
        assert g.get(descriptor + 24) & 0x7FFFFF == size // 4
        assert descriptor == g.run(0x7AEF68, g.get(descriptor + 28))
        assert g.cpu.mem_read(actor_table - 8, 28) == g.cpu.mem_read(template - 8, 28)
        assert g.cpu.mem_read(actor_table + 24, 280 * 4) == g.cpu.mem_read(
            template + 24, 280 * 4
        )
    else:
        assert actor_table == 0x17D19BC
    assert g.get(actor + 46576) == species
    assert bytes(g.cpu.mem_read(actor + 46580, 3)) == bytes(
        (species, 0, g.run(0x50B64, species))
    )
    return actor


def behavior(g, ordinary, howling, *, selection_only=False):
    from verify_monster_emc import directories

    emc = (MOD / "enemy/em108_00/main.emc").read_bytes()
    image = g.alloc(len(emc))
    g.cpu.mem_write(image, emc)
    resource = g.alloc(192)
    for t, rows in enumerate(directories(emc)):
        if rows:
            table = g.alloc(4 * (len(rows) + 1))
            g.put(resource + 104 + 4 * t, table)
            for i, (_, off) in enumerate(rows):
                g.put(table + 4 * i, image + off)
    g.put(0x1851318 + 4, g.alloc(16))
    g.cpu.mem_write(g.get(0x1851318 + 4), b"uEm" + b"057_00\0")
    g.io_mount = True
    g.files["app:/nativeNX/enemy/em108_00/main.emc"] = emc
    for actor in (ordinary, howling):
        g.put(actor + 30196, resource)
        g.cpu.mem_write(actor + 29728, b"\x01")
        tables = g.run(0x7109C, actor)
        assert (tables != resource + 104) == (actor == howling), g.logs
        for t, rows in enumerate(directories(emc)):
            for i, (size, off) in enumerate(rows):
                ptr = g.get(g.get(tables + 4 * t) + 4 * i)
                assert bytes(g.cpu.mem_read(ptr, size)) == emc[off : off + size]
    verify_defense(g, howling)
    g.run(0xA4C4C, howling, 0, until=0x9CE0C)
    assert g.get(g.get(howling + 5160) + 424) == 1
    verify_combat(g, howling, tables, selection_only=selection_only)
    g.io_mount = False


def verify_defense(g, actor, arc=ENEMY):
    from unicorn import arm_const as arm

    # Decode and bind both parameter resources before GU reads scale or HP.
    data = member(arc, r"enemy\data\em108_00_dttune")
    heap, methods, allocate = g.alloc(4), g.alloc(64), g.alloc(4)
    g.put(heap, methods)
    g.put(methods + 28, allocate)
    g.stub(allocate, lambda _, n, *args: g.alloc(n))

    def replace(pc, fn):
        if pc in g.traps:
            g.cpu.hook_del(g.traps.pop(pc))
        g.stub(pc, fn)

    # Preserve the allocator used by the rest of the species tests.
    old_heap = g.run(0x7AA47C, 0)
    replace(0x7AA47C, lambda *_: heap)
    reads = []

    def stream(buf, src, *_):
        g.put(buf + 8, src)
        g.put(buf + 12, 0)
        return buf

    def read(buf, out, n, *_):
        at = g.get(buf + 12)
        assert at + n <= len(data)
        g.cpu.mem_write(out, bytes(g.cpu.mem_read(g.get(buf + 8) + at, n)))
        g.put(buf + 12, at + n)
        reads.append(n)
        return n

    replace(0x8260D4, stream)
    replace(0x82710C, read)
    replace(
        0x13EFE30,
        lambda dst, src, n, *_: (
            g.cpu.mem_write(dst, bytes(g.cpu.mem_read(src, n))) or dst
        ),
    )
    tune, blob = g.alloc(296), g.alloc(len(data))
    g.cpu.mem_write(blob, data)
    assert g.run(0x57740, tune, blob) == 1 and sum(reads) == len(data)
    base_path = r"enemy\dt_base\em108_00_dtbase"
    tune_path = r"enemy\data\em108_00_dttune"
    data = member(arc, base_path)
    base, blob = g.alloc(208), g.alloc(len(data))
    g.put(base, 0x1732FEC)
    g.cpu.mem_write(blob, data)
    reads.clear()
    for pc in (0x7AF37C, 0x7AF3A0):
        replace(pc, lambda size, *_: g.alloc(max(1, size)))
    assert g.run(0x538BC, base, blob) == 1 and sum(reads) == len(data)
    for pc in (0x7AF37C, 0x7AF3A0):
        g.cpu.hook_del(g.traps.pop(pc))
    replace(0x7AA47C, lambda *_: old_heap)

    cache, methods, lookup = g.alloc(4), g.alloc(60), g.alloc(4)
    g.put(0x2126A64, cache)
    g.put(cache, methods)
    g.put(methods + 56, lookup)
    resident = {
        (zlib.crc32(base_path.encode()) ^ 0xFFFFFFFF, 0x59D9C3DA): base,
        (zlib.crc32(tune_path.encode()) ^ 0xFFFFFFFF, 0x48E8AC29): tune,
    }
    g.stub(lookup, lambda _, __, h, k: resident.get((h, k), 0))
    replace(0x887648, lambda *_: 0)
    replace(0x887660, lambda *_: 0)
    loader = actor + 30284
    g.cpu.mem_write(loader + 4, struct.pack("<H", 108))
    g.put(loader + 8, actor)
    g.put(loader + 148, 0x70A1C)
    assert g.run(0x4BD24, loader) == 1
    for pc in (0x887648, 0x887660):
        g.cpu.hook_del(g.traps.pop(pc))
    assert (g.get(actor + 30184), g.get(actor + 30188)) == (base, tune)
    status = g.get(actor + 5160)
    # Run the scale transfer in GU's spawn routine, then its model transform.
    g.cpu.reg_write(arm.UC_ARM_REG_R10, actor)
    g.cpu.reg_write(arm.UC_ARM_REG_R5, actor + 5160)
    g.run(0xB957C, until=0xB9590)
    assert g.get(status + 428) == 0x3F800000
    g.put(status + 432, 0x3F900000)  # example quest size multiplier, 1.125
    g.cpu.reg_write(arm.UC_ARM_REG_R4, actor)
    g.cpu.reg_write(arm.UC_ARM_REG_R5, 0)
    g.run(0xAD730, until=0xAD748)
    assert struct.unpack("<3f", g.cpu.mem_read(actor + 96, 12)) == (1.125,) * 3
    from verify_monster_emc import directories
    from verify_perception import check_perception

    emc = (MOD / "enemy/em108_00/main.emc").read_bytes()
    _, begin = next(directories(emc))[1]
    assert emc[begin:begin+2] == bytes((0x48, 1))
    sight = bytes(g.cpu.mem_read(g.run(0x71144, actor), 32))
    assert sight == struct.pack("<iI4fHHI", -1, 0, 0, 10000, 4000, 1200, 0x2AAB, 0, 0)
    assert g.run(0x71304, actor) == g.get(base + 140) != 0
    assert g.half(g.get(base + 140)) == 60
    check_perception((ROOT / "mhgu/main.elf").read_bytes(), sight, emc[begin + 2 : begin + 6])
    g.run(0xC04D8, actor, 0)
    assert g.get(status + 884) == 7200
    assert [g.half(g.get(tune + 104) + 10 * i) for i in range(8)] == [
        1300,
        1400,
        600,
        850,
        850,
        1150,
        1150,
        600,
    ]
    g.run(0xBABF4, actor)
    for zone, initial, alternate in (
        (0, (29, 34, 17), (27, 30, 15)),
        (2, (36, 32, 25), (31, 8, 20)),
        (6, (12, 10, 5), (10, 10, 5)),
    ):
        assert tuple(g.cpu.mem_read(g.run(0xBAB60, actor, zone), 3)) == initial
        g.run(0xBABB8, actor, zone, zone)
        assert tuple(g.cpu.mem_read(g.run(0xBAB60, actor, zone), 3)) == alternate
    g.run(0xBABF4, actor)


def load_attack_shapes(g, payload):
    res, raw = g.alloc(112), g.alloc(len(payload))
    g.put(res, 0x173EBB8)  # rHitSize vtable, getGroup at +68
    assert g.get(g.get(res) + 68) == 0x16A4E4
    g.put(res + 100, raw)
    g.cpu.mem_write(raw, payload)
    assert g.run(0x16A1D8, res) == 1
    return res


def verify_overlaps(g, actor, contact):
    from unicorn import arm_const as arm

    status = g.get(actor + 5160)
    collision = g.alloc(10400)
    g.put(0x1857830, collision)
    # Stationary animated skeleton with one distinct world-space position per joint.
    bones, mapping = g.alloc(160 * 51), g.alloc(256)
    g.put(actor + 1172, bones)
    g.put(actor + 1176, mapping)
    g.cpu.mem_write(mapping, bytes(range(51)))
    for i in range(51):
        g.cpu.mem_write(
            bones + 160 * i + 16,
            struct.pack("<16f", 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 400 * i, 0, 0, 1),
        )
    g.cpu.mem_write(status + 428, struct.pack("<2f", 1, 1))
    g.put(0x18533F8 + 16, 0x1898670)  # uFestaEnemy inherits the animated model DTI
    body = member(ENEMY, r"enemy\hit_data\em108_00_bodydata")
    bdd = g.alloc(112)
    g.put(bdd, 0x1732D3C)
    stream, methods, length, read, heap, allocator, allocate = (
        g.alloc(n) for n in (4, 80, 4, 4, 4, 56, 4)
    )
    g.put(stream, methods)
    g.put(methods + 76, length)
    g.put(methods + 52, read)
    g.stub(length, lambda *_: len(body))
    g.stub(read, lambda _, buf, n, *args: g.cpu.mem_write(buf, body[:n]) or n)
    g.put(0x18A6308, heap)
    g.put(heap, allocator)
    g.put(allocator + 28, allocate)
    release = g.alloc(4)
    g.put(allocator + 52, release)
    g.stub(release, lambda *_: 0)
    g.put(g.get(g.run(0x7AA47C, 0)) + 28, allocate)
    g.stub(allocate, lambda _, n, *args: g.alloc(n))
    assert g.run(0x50EF4, bdd, stream) == 1
    raw = g.get(bdd + 100)
    assert g.get(bdd + 104) == raw + 16
    g.put(actor + 30156, bdd)
    g.cpu.mem_write(actor + 46585, b"\1")
    g.cpu.mem_write(actor + 30290, b"\1")
    for addr, fn in (
        (0x5CEB4, lambda _, i, *unused: actor if i == 0 else 0),
        (0x276748, lambda _, i, *x: (getattr(g, "airborne", 0), getattr(g, "second_hunter", 0), 0, 0)[i]),
        (0x258FFC, lambda *_: 0),
    ):
        g.stub(addr, fn)
    g.run(0x16ABAC, collision)
    assert g.get(collision + 8220) == 31
    kind, radius, x, y, z = struct.unpack("<B3x4f", g.cpu.mem_read(collision + 28, 20))
    assert kind == 1 and (x, y, z) == (23 * 400, 15, 20) and radius > 0, (
        kind,
        radius,
        x,
        y,
        z,
    )
    assert g.run(0x1696FC, contact) == 31
    assert g.get(collision + 10288) == 31
    tail_slot = collision + 8240 + 30 * 32
    assert g.cpu.mem_read(tail_slot, 1)[0] == 2
    g.cpu.mem_write(status + 948, b"\1\0")
    g.put(collision + 10288, 0)
    assert g.run(0x1696FC, contact) == 31 and g.cpu.mem_read(tail_slot, 1)[0] == 0
    g.cpu.mem_write(status + 948, b"\0\0")
    g.put(collision + 10288, 0)
    g.run(0x1696FC, contact)
    attack_shape = bytes(g.cpu.mem_read(collision + 8240, 32))
    kind, radius, ax, ay, az = struct.unpack_from("<B3x4f", attack_shape)
    assert kind == 1 and radius > 0, (kind, radius, ax, ay, az)
    hunter = g.alloc(16000)
    # Move a quest hunter capsule across the native monster contact. Stop at the
    # damage handler only after GU has tested the world-space geometry.
    g.put(hunter + 12896, 31)

    def player_capsule(delta):
        g.cpu.mem_write(
            collision + 28 + 32 * 31,
            struct.pack("<B3x7f", 2, 2, ax + delta, ay - 3, az, ax + delta, ay + 3, az),
        )

    player_capsule(50000)
    g.run(0x16BB38, collision, contact, hunter)
    assert g.cpu.mem_read(hunter + 12768, 1) == b"\0"
    player_capsule(0)
    g.run(0x16BB38, collision, contact, hunter, until=0x178B00)
    assert g.cpu.reg_read(arm.UC_ARM_REG_R1) == contact
    # GU chooses the overlapping BDD record for the hunter shot.
    hunter_hit = g.alloc(184)
    # An independent one-sphere HTS fixture for the hunter's shot.
    shot = struct.pack("<4s5I", b"HTS\0", 0x20131015, 1, 0, 1, 24) + struct.pack(
        "<HH8xf32x", 0, 0xFFFF, 1.0
    )
    g.put(hunter_hit + 132, load_attack_shapes(g, shot))
    g.put(hunter_hit + 28, 32)

    def weapon_sphere(delta):
        g.cpu.mem_write(
            collision + 8240 + 32 * 32, struct.pack("<B3x4f", 1, 1, x + delta, y, z)
        )

    weapon_sphere(50000)
    g.run(0x16C0C0, collision, hunter_hit, actor)
    assert not g.get(hunter_hit + 176) and not g.half(status + 1160)
    weapon_sphere(0)
    g.run(0x16C0C0, collision, hunter_hit, actor, until=0x170968)
    selected = g.get(g.cpu.reg_read(arm.UC_ARM_REG_SP) + 8)
    assert selected == raw + 16
    assert tuple(g.cpu.mem_read(g.run(0xBAB60, actor, g.half(selected + 6)), 3)) == (
        29,
        34,
        17,
    )
    # A power-100 shot uses the head hitzone value of 17.
    g.put(hunter_hit + 12, hunter)
    g.put(hunter_hit + 48, 1)
    g.cpu.mem_write(hunter_hit + 56, struct.pack("<H", 100))
    g.put(hunter_hit + 152, 0x3F800000)
    g.put(hunter + 5060, g.alloc(1024))
    g.put(hunter, g.alloc(2600))
    noop = g.alloc(4)
    g.stub(noop, lambda *_: 0)
    g.put(g.get(hunter) + 148, noop)
    g.put(status + 880, g.get(status + 884))
    g.put(status + 904, 0x3F800000)
    g.cpu.mem_write(status + 23856, struct.pack("<h", -1))
    g.cpu.mem_write(status + 23976, struct.pack("<H", 100))
    context = g.alloc(32)
    for pc in (
        0x1798CC,
        0x18015C,
        0x16DA88,
        0x67254,
        0x9DD40,
        0x16DB68,
        0xAAB9C,
        0xBCC04,
        0x8172C,
    ):
        g.stub(pc, lambda *_: 0)
    g.put(context + 12, 0x3F800000)
    g.stub(0xBAAAC, lambda *_: context)
    for part, threshold in enumerate((1300, 1400, 600, 850, 850, 1150, 1150, 600)):
        g.run(0x99DB8, actor, part, 0)
        assert g.half(status + 958 + 12 * part) == threshold

    g.run(0x16C0C0, collision, hunter_hit, actor)
    assert g.half(status + 1160) == 17, g.half(status + 1160)
    g.run(0x97DDC, actor)
    assert g.get(status + 880) == 7183, g.get(status + 880)
    assert g.half(status + 958) == 1283, g.half(status + 958)
    g.stub(0x13EFDAC, lambda dst, n, *_: g.cpu.mem_write(dst, bytes(n)) or dst)
    g.run(0x9D67C, actor)
    g.cpu.mem_write(hunter_hit + 56, struct.pack("<H", 7600))
    g.run(0x16C0C0, collision, hunter_hit, actor)
    g.run(0x97DDC, actor)
    assert g.half(status + 944) & 1 and g.half(status + 958) == 1300, (
        g.half(status + 944),
        g.half(status + 958),
    )

    # Neutral hunter, unguarded. GU calculates damage from the emitted contact
    # and the actual armor field, including the 80/(80+defense) reduction.
    g.put(status + 900, 0x3F800000)
    g.put(g.get(hunter) + 152, noop)
    for pc in (0x2F0B08, 0x2F2BA0, 0x2F0998, 0x17FC78):
        g.stub(pc, lambda *_: 0)
    for offset in (360, 432, 440, 520, 624, 1704):
        g.put(g.get(hunter) + offset, noop)
    for pc in (0x2F331C, 0x2864C4, 0x2864D4, 0x2864E0, 0x27C8F8, 0x5CF90):
        g.stub(pc, lambda *_: 0)
    g.put(g.get(hunter) + 1264, g.get(0x174A354 + 1264))
    g.put(hunter + 5068, 1)
    g.cpu.mem_write(hunter + 5078, struct.pack("<H", 150))
    g.cpu.mem_write(hunter + 5080, struct.pack("<2H", 150, 150))
    for defense, expected in ((0, 80), (80, 40)):
        g.cpu.mem_write(g.get(hunter + 5060) + 842, struct.pack("<h", defense))
        player_capsule(0)
        g.run(0x16BB38, collision, contact, hunter)
        assert g.half(hunter + 12828) == expected, (defense, g.half(hunter + 12828))
        hp = g.half(hunter + 5078)
        g.run(0x2F0F04, hunter, g.half(hunter + 12828), g.alloc(4))
        assert g.half(hunter + 5078) == hp - expected, (
            hp,
            g.half(hunter + 5078),
            expected,
        )

    # SDT 25 carries the elemental flag in its source row. Reuse the same
    # expanded body group and run GU's damage formula against thunder resistance.
    bolt = g.alloc(184)
    g.run(0x1687A8, bolt)
    row = g.run(0x70FFC, actor, 5)
    g.run(0x168BE8, bolt, 1, actor, row, g.get(contact + 132), 0, 7, 2)
    assert g.get(bolt + 64) & 0x40
    g.cpu.mem_write(g.get(hunter + 5060) + 848, struct.pack("<h", 25))
    g.run(0x16BB38, collision, bolt, hunter)
    assert g.half(hunter + 12828) == 30
    return hunter


def verify_combat(g, actor, tables, *, selection_only=False):
    from unicorn import arm_const as arm
    from verify_monster_emc import directories
    from verify_selection import BANDS, gu_weight_cases

    status = g.get(actor + 5160)
    g.put(actor + 29428, tables)
    g.cpu.mem_write(status + 560, b"\x07")
    start = g.get(g.get(tables) + 4)
    saved_actor = bytes(g.cpu.mem_read(actor, 51904))
    saved_status = bytes(g.cpu.mem_read(status, 24576))

    # Supply the player-target query; GU executes the entry condition, state
    # switch, selector, macro call and action instruction from the packaged EMC.
    bind_atan2(g)
    def target(a, *_):
        g.cpu.mem_write(g.get(a + 5160) + 564, b"\0")
        return 0

    g.stub(0x862CC, target)
    roll = 0
    draws = iter(())
    g.stub(0x496F0, lambda *_: next(draws, roll))
    for addr in (0xC46C8, g.trampolines[0xADB3C]):
        g.stub(addr, lambda *_: 0)
    # After spawning while the hunter is in camp, finishing the idle clip must
    # return to a fresh target query. Exercise GU's actual block/script endings.
    emc = (MOD / "enemy/em108_00/main.emc").read_bytes()
    entry_size, _ = next(directories(emc))[1]
    assert bytes(g.cpu.mem_read(start + entry_size - 5, 5)) == bytes((0x11,255,0x20,1,255))
    g.put(actor + 29432, start + entry_size - 5)
    g.run(0x82F80, actor, 0, g.alloc(64), until=0x862CC)
    assert g.cpu.reg_read(arm.UC_ARM_REG_PC) == 0x862CC
    g.put(actor + 29432, start)
    observed = []
    blends = []

    def playback(_, clip, *args):
        first_frame = struct.unpack(
            "<f", struct.pack("<I", g.cpu.reg_read(arm.UC_ARM_REG_S1))
        )[0]
        blends.append(struct.unpack("<f", struct.pack("<I", g.cpu.reg_read(arm.UC_ARM_REG_S0)))[0])
        observed.append((clip, first_frame))

    g.stub(0xAFF40, playback)
    # Run the unit's actual per-frame virtual, including GU's simulation gate.
    unit_frame = g.get(g.get(actor) + 36)
    enemy_manager = g.alloc(11000)
    previous_manager = g.get(0x1851FE0)
    g.put(0x1851FE0, enemy_manager)
    g.put(enemy_manager + 28, actor)
    g.put(0x18977A0, g.alloc(1024))  # empty terrain bounds for native alert checks
    g.stub(0x88F524, lambda *_: 0)
    g.stub(0xC4354, lambda *_: 0)
    resumes = []
    g.stub(g.get(g.get(actor) + 988), lambda a, *_: resumes.append(a))
    # GU words 0 and 1 select the first close-range branch, 2 starts the next.
    cases = [
        # distance, roll, GU macro, first FZ pose
        (0, 1, 0, 168),
        (600, 0, 0, 168),
        (600, 2, 1, 132),
        (601, 0, 13, 8),
        (1000, 0, 13, 8),
        (1001, 0, 13, 8),
        (1600, 0, 13, 8),
        (1601, 0, 18, 8),
        (2400, 0, 18, 8),
        (2401, 0, 7, 8),
    ]
    for distance, height, roll, macro, clip in [
        *((d, 0, r, m, c) for d, r, m, c in cases),
        (500, 400, 0, 13, 8),
    ]:
        g.cpu.mem_write(actor, saved_actor)
        g.cpu.mem_write(status, saved_status)
        g.put(actor + 29432, start)
        g.cpu.mem_write(actor + 29436, b"\0\0")
        g.cpu.mem_write(actor + 0x7414, struct.pack("<H", 99))
        g.cpu.mem_write(status + 64, bytes(12))
        g.cpu.mem_write(status + 464, struct.pack("<3f", distance, height, 0))
        g.put(status + 84, 0x6000)
        g.run(0x82F80, actor, 0, g.alloc(64), until=0x75574)
        # The state first requests the Vita 3:15 decision. At full HP the
        # plugin finishes it without playback; the native selector resumes.
        phase_slot = g.cpu.reg_read(arm.UC_ARM_REG_R2)
        g.cpu.mem_write(actor + 29664, bytes((3, phase_slot)))
        g.cpu.mem_write(status + 417, bytes(1))
        seen = len(observed)
        g.cpu.mem_write(status + 416, b"\x01")
        g.cpu.mem_write(enemy_manager + 10796, b"\x02")
        g.run(unit_frame, actor)
        assert len(observed) == seen
        g.put(actor + 29432, g.get(g.get(tables) + 12) + 3)
        g.run(0x82F80, actor, 0, g.alloc(64), until=0x75574)
        assert bytes(g.cpu.mem_read(actor + 29436, 2)) == bytes((1, macro))
        group = g.cpu.reg_read(arm.UC_ARM_REG_R1)
        slot = g.cpu.reg_read(arm.UC_ARM_REG_R2)
        assert group == 3 and 128 <= slot <= 255, (distance, roll, group, slot)
        g.cpu.mem_write(actor + 29664, bytes((group, slot)))
        g.cpu.mem_write(status + 417, b"\0")
        g.cpu.mem_write(actor + 1206, b"\0")
        previous = len(resumes)
        g.cpu.mem_write(enemy_manager + 10796, b"\x00")
        g.run(unit_frame, actor)
        assert len(observed) == seen
        g.cpu.mem_write(enemy_manager + 10796, b"\x02")
        g.run(unit_frame, actor)
        assert observed[-1] == (clip, 0.0), (distance, roll, observed)
        g.run(unit_frame, actor)
        assert len(resumes) == previous
        g.cpu.mem_write(actor + 1206, b"\x04")
        g.run(unit_frame, actor)
        g.run(unit_frame, actor)
        assert len(resumes) == previous + 1 and resumes[-1] == actor
    # Keep the pursuit roll at 99. Feed fresh RNG sequences to the native
    # interpreter and observe each word used by 02, excluding its prefetch.
    from unicorn import UC_HOOK_CODE
    macro_order = list(dict.fromkeys(slot for band in BANDS for slot, _ in band))
    state3 = g.get(g.get(tables) + 12)
    scratch = g.alloc(64)
    size, off = next(directories(emc))[3]
    cases = gu_weight_cases(emc[off+3:off+size])
    used = []
    watch = g.cpu.hook_add(UC_HOOK_CODE,
                           lambda cpu, *_: used.append(g.get(cpu.reg_read(arm.UC_ARM_REG_SP) + 0x180)),
                           begin=0x85814, end=0x85814)
    for distance, words, wanted in cases:
        used.clear()
        draws = iter(words)
        g.put(actor + 29432, state3 + 3)
        g.cpu.mem_write(actor + 29436, bytes((0, 3)))
        g.cpu.mem_write(status + 464, struct.pack("<3f", distance, 0, 0))
        g.run(0x82F80, actor, 0, scratch, until=0x75574)
        assert bytes(g.cpu.mem_read(actor + 29436, 2)) == bytes((1, wanted)), (distance, words, wanted)
        assert tuple(used) == words, (distance, words, used)
    g.cpu.hook_del(watch)
    roll = 0
    # FZ leaf 41 measures horizontal distance again after the turn request.
    macro41 = macro_order.index(41)
    after_turn = g.get(g.get(tables + 4) + 4 * macro41) + 3
    for horizontal, expected in [(1000, 67), (1001, 173)]:
        g.put(actor + 29432, after_turn)
        g.cpu.mem_write(actor + 29436, bytes((1, macro41)))
        g.cpu.mem_write(status + 464, struct.pack("<3f", horizontal, 800, 0))
        g.run(0x82F80, actor, 0, scratch, until=0x75574)
        g.cpu.mem_write(actor + 29664, bytes((3, g.cpu.reg_read(arm.UC_ARM_REG_R2))))
        g.cpu.mem_write(status + 417, bytes(1))
        g.run(g.hooks[0xADB3C], actor)
        assert observed[-1] == (expected, 0.)
    # The positive-bearing branch of the full-charge combo opens with 131 and 130.
    macro = g.get(g.get(tables + 4) + 4 * 1)
    # Let GU advance its own PC after the first request. Keep the endpoint
    # until GU schedules the distinct next action; the neutral virtual is not called.
    requests = []
    def request(a, group, slot, *_):
        requests.append((group, slot))
        g.cpu.mem_write(a + 29664, bytes((group, slot)))
        g.cpu.mem_write(status + 417, bytes(1))
        return 1
    g.stub(0x75574, request)
    g.put(status + 84, 0)
    g.cpu.mem_write(status + 464, struct.pack("<3f", 1000, 0, 0))
    g.put(actor + 29432, macro)
    g.cpu.mem_write(actor + 29436, bytes((1, 1)))
    g.cpu.mem_write(actor + 29424, bytes([1]))
    g.run(0x82DDC, actor)
    assert g.get(actor + 29432) == macro + 6
    g.cpu.mem_write(actor + 1206, bytes(1))
    g.run(g.hooks[0xADB3C], actor)
    assert observed[-1] == (131, 0.)
    old = len(resumes)
    g.cpu.mem_write(actor + 1206, bytes([4]))
    g.run(g.hooks[0xADB3C], actor)
    assert len(resumes) == old and g.cpu.mem_read(actor + 29424, 1)[0] == 1
    g.run(0x82DDC, actor)
    g.run(g.hooks[0xADB3C], actor)
    assert len(requests) == 2 and all(group == 3 for group, _ in requests)
    assert observed[-1] == (130, 0.) and blends[-1] == 0.0
    g.cpu.hook_del(g.traps.pop(0x75574))
    g.put(actor + 29432, 0)
    # Supply the resource manager and particle renderer. The NRO selects the
    # actual route and writes attachment, offset and selector to the GU unit.
    hits, effects, closes = [], [], []
    resource = g.alloc(128)
    hde = member(ENEMY, r"enemy\hit_data\em108_00_attackdata")
    blob = g.alloc(len(hde))
    g.cpu.mem_write(blob, hde)
    g.put(resource + 100, blob)
    g.put(resource + 104, blob + 16)
    g.put(actor + 30164, resource)
    for row, (power, length, group) in enumerate(
        (
            (80, 20, 0),
            (80, 26, 0),
            (80, 24, 0),
            (15, 10, 1),
            (15, 10, 2),
            (80, 40, 0),
            (100, 8, 3),
        )
    ):
        data = g.run(0x70FFC, actor, row)
        assert (
            g.half(data + 2),
            g.half(data + 4),
            g.cpu.mem_read(data + 25, 1)[0],
        ) == (length, power, group)
    # Observe native GU contact allocation / close without replacing either entry.
    from unicorn import UC_HOOK_CODE

    def opened(cpu, pc, size, unused):
        hits.append(
            tuple(
                cpu.reg_read(r)
                for r in (
                    arm.UC_ARM_REG_R0,
                    arm.UC_ARM_REG_R1,
                    arm.UC_ARM_REG_R2,
                    arm.UC_ARM_REG_R3,
                )
            )
        )

    g.cpu.hook_add(UC_HOOK_CODE, opened, begin=0x7DC2C, end=0x7DC2C)
    g.cpu.hook_add(
        UC_HOOK_CODE, lambda *args: closes.append(actor), begin=0x7E048, end=0x7E048
    )
    for pc in (0x7AF3A0, 0x7AF37C):
        g.stub(pc, g.alloc)
    shapes = load_attack_shapes(g, member(ENEMY, r"enemy\hit_data\em108_00_hitsize"))
    g.put(actor + 30172, shapes)
    g.stub(0x887648, lambda *_: 0)
    g.stub(0x887660, lambda *_: 0)
    renderer, dispatcher, parent = (g.alloc(128) for _ in range(3))
    g.put(0x188A0D4, renderer)
    g.put(0x2126F48, dispatcher)
    cache, methods, load, pel, handle = (g.alloc(256) for _ in range(5))
    old_cache = g.get(0x2126A64)
    g.put(0x2126A64, cache)
    g.put(cache, methods)
    g.put(methods + 48, load)
    g.put(pel + 80, 1)

    plus, base = g.alloc(128), g.alloc(128)
    g.put(plus + 80, 1)
    g.put(base + 80, 1)
    def request(_, kind, path, mode):
        if kind == 0x2125BEC and g.string(path) == r"sound\se\em\em108\base":
            return base
        if kind == 0x2125BEC and g.string(path) == r"sound\se\em\em108\plus":
            return plus
        assert g.string(path) == r"effect\frontier_em108\particles"
        return pel

    g.stub(load, request)
    g.stub(0x3268D8, lambda _, p, *rest: handle if p == pel else 0)
    units, stopped = {}, []
    from itertools import count
    pool = 0xD000000
    g.cpu.mem_map(pool, 0x400000)
    addresses = count(pool, 416)
    g.stub(0x3288C4, lambda size, *_: next(addresses) if size == 416 else 0)
    g.stub(0x32A104, lambda *_: 0)  # native pool retirement, after the release observer
    g.stub(0x328900, lambda *_: 0)
    g.stub(0x32A400, lambda unit, mode, *_: stopped.append(unit) if mode == 1 else 0)
    g.stub(0x326C78, lambda *_: 0)

    def emit(_, unit, *unused):
        selector = g.get(g.cpu.reg_read(arm.UC_ARM_REG_SP))
        units[unit] = selector
        proof = unit + 128
        offset = 176 if g.cpu.mem_read(proof + 70, 1) == b"\x03" else 16
        effects.append(
            (
                selector,
                g.get(proof + 192),
                g.half(proof + 66),
                struct.unpack("<3f", g.cpu.mem_read(proof + offset, 12)),
            )
        )
        return 1

    g.stub(0x3267D0, emit)
    g.stub(g.get(g.get(actor) + 304), lambda *_: parent)
    g.put(actor + 1172, 1)
    g.put(actor + 1176, 1)

    def begin(slot):
        g.cpu.mem_write(actor + 29664, bytes((3, slot)))
        g.cpu.mem_write(status + 417, b"\0")
        g.cpu.mem_write(actor + 1206, b"\0")
        g.run(g.hooks[0xADB3C], actor)

    def sample(frame):
        g.cpu.mem_write(actor + 1280, struct.pack("<f", frame))
        g.run(g.hooks[0xADB3C], actor)

    g.stub(0x13EFDC4, lambda dst, n, *_: g.cpu.mem_write(dst, bytes(n)) or dst)
    # GU's enemy status constructor initializes both embedded hit objects.
    for offset in (2456, 2640):
        g.run(0x1687A8, status + offset)
    begin(131)
    sample(44)  # FZ 44 is a foot effect, not this move's damage window.
    sample(45)
    sample(71)
    assert not hits
    sample(72)
    sample(72)
    assert hits == [(actor, 0, 0, 1)]
    contact = status + 2456
    assert g.cpu.mem_read(contact + 5, 1)[0] and g.half(contact + 56) == 80
    assert g.get(contact + 132) == shapes and g.get(contact + 136) == 0
    assert g.get(contact + 64) & 0x40
    hunter = verify_overlaps(g, actor, contact)
    sample(92)
    assert closes == [actor] and not g.cpu.mem_read(contact + 5, 1)[0]
    begin(132)
    sample(64)
    assert len(hits) == 1
    sample(74)
    assert hits[-1] == (actor, 0, 1, 1)
    sample(100)
    sample(110)
    assert observed[-2:] == [(156, 0.0), (164, 0.0)]
    assert blends[-2:] == [6., 0.]
    sample(43)
    assert len(hits) == 2
    sample(44)
    sample(44)
    assert hits[-1] == (actor, 0, 2, 1) and len(hits) == 3
    sample(68)
    prior = len(resumes)
    g.cpu.mem_write(actor + 1206, b"\x04")
    sample(202)
    sample(202)
    assert len(resumes) == prior + 1
    begin(131)
    sample(93)
    assert len(hits) == 3
    g.cpu.mem_write(actor + 29728, b"\0")
    begin(131)
    sample(72)
    assert len(hits) == 3
    g.cpu.mem_write(actor + 29728, b"\1")
    # Vita 1:0 locks its bearing at entry. Check all four rows, the quiet cone,
    # a target crossing the monster during the turn, and a repeated sample.
    g.cpu.mem_write(status + 64, bytes(12))
    g.cpu.mem_write(status + 564, bytes(1))
    g.cpu.mem_write(status + 464, struct.pack("<3f", 0, 0, 1000))
    for yaw, expect_clip in ((0x2000, 8), (0xe000, 9), (0x6000, 37), (0xa000, 38)):
        g.put(status + 84, yaw)
        begin(129)
        assert observed[-1] == (expect_clip, 0.)
        sample(9)
        assert g.get(status + 84) == yaw
        sample(15)
        progress = g.get(status + 84)
        assert progress == ((yaw + (8192 if yaw >= 0x8000 else -8192)) & 0xffff)
        g.cpu.mem_write(status + 464, struct.pack("<3f", 1000, 0, 0))
        sample(15)
        assert g.get(status + 84) == progress
        sample(30)
        assert g.get(status + 84) == 0
        g.cpu.mem_write(status + 464, struct.pack("<3f", 0, 0, 1000))
    for yaw, clip, first_stamp, rows in (
        (0xe000, 9, 8, (4, 3)), (0x6000, 37, 12, (3, 4)), (0xa000, 38, 12, (4, 3)),
    ):
        g.put(status + 84, yaw)
        begin(129)
        assert observed[-1] == (clip, 0.)
        for stamp, row in zip((first_stamp, first_stamp + 18), rows):
            before = len(hits)
            sample(stamp)
            sample(stamp)
            assert hits[before:] == [(actor, 0, row, 1)]
            sample(stamp + 10)
            assert not g.cpu.mem_read(contact + 5, 1)[0]
    for yaw in (0, 0xaab, 0xf555):
        g.put(status + 84, yaw)
        n = len(observed)
        begin(129)
        assert len(observed) == n
    g.put(status + 84, 0x2000)
    # Native EMC motion bindings for clip 8 and both clip 193 entry points.
    for slot, clip, first, windows in (
        (129, 8, 0, ((8, 18, 3), (26, 36, 4))),
        (154, 193, 0, ((60, 100, 5),)),
        (159, 193, 26, ((60, 100, 5),)),
    ):
        begin(slot)
        assert observed[-1] == (clip, float(first))
        for opening, closing, row in windows:
            count = len(hits)
            sample(opening - 1)
            assert len(hits) == count
            sample(opening)
            sample(opening)
            assert hits[count:] == [(actor, 0, row, 1)]
            sample(closing)
            assert not g.cpu.mem_read(contact + 5, 1)[0]
    begin(131)
    sample(72)
    assert g.cpu.mem_read(contact + 5, 1)[0]
    g.stub(0xB2D2C, lambda *_: 0)  # no live render controller in this fixture
    g.run(0x75574, actor, 10, 7, 1, until=0x7661C)
    assert not g.cpu.mem_read(contact + 5, 1)[0]
    if not selection_only:
        from verify_body_callbacks import check_gu
        check_gu(g, actor, begin, sample, hits, observed,
                 member(ENEMY, r"enemy\em108\em108_00\mot\fz_pose"),
                 member(ENEMY, r"enemy\hit_data\em108_00_hitsize"))
    verify_lightning(g, actor, begin, sample, observed, effects, parent, tables, hunter, units, stopped, plus, base,
                     selection_only=selection_only)
    g.put(0x2126A64, old_cache)
    g.put(0x1851FE0, previous_manager)
    g.cpu.mem_write(actor, saved_actor)
    g.cpu.mem_write(status, saved_status)


def verify_lightning(
    g, actor, begin, sample, observed, effects, parent, tables, hunter, units, stopped, plus, base,
    *, selection_only=False
):
    from unicorn import arm_const as arm

    status, manager = g.get(actor + 5160), g.get(0x1857830)
    old_roster = g.get(0x1851FE0)
    roster = g.alloc(128)
    g.put(0x1851FE0, roster)
    g.put(roster + 28, actor)
    g.put(status + 884, 8000)
    g.put(status + 880, 8000)
    clock = g.alloc(128)
    g.put(0x2126764, clock)
    terrain = g.alloc(64)
    g.put(0x21270E0, terrain)

    floor_y = 0.

    def floor(*_):
        sp = g.cpu.reg_read(arm.UC_ARM_REG_SP)
        g.cpu.mem_write(g.get(sp + 4), struct.pack("<f", floor_y))
        return int(floor_found)

    g.stub(0x18192C, floor)
    g.stub(0x16ABAC, lambda *_: 0)

    def contacts(clear=False):
        g.put(manager + 8224, 0)
        g.run(g.hooks[0x16ABAC], manager)
        hit = g.get(manager + 8224)
        found = []
        while hit:
            assert hit not in found
            found.append(hit)
            if clear:
                g.cpu.mem_write(hit + 5, bytes(1))
            hit = g.get(hit + 44)
        return found

    def geometry(hit):
        g.put(manager + 10288, 0)
        count = g.run(g.hooks[0x1696FC], hit)
        return [
            struct.unpack("<B3x7f", g.cpu.mem_read(manager + 8240 + i * 32, 32))
            for i in range(count)
        ]

    def check_side_hit(hit):
        shape, = geometry(hit)
        x, y, z = shape[2:5]
        capsule = manager + 28 + 32 * g.get(hunter + 12896)
        g.cpu.mem_write(capsule, struct.pack("<B3x7f", 2, 2, x, y - 3, z, x, y + 3, z))
        saved = bytes(g.cpu.mem_read(hunter + 12768, 128))
        facing = bytes(g.cpu.mem_read(hunter + 5280, 2))
        g.cpu.hook_del(g.traps.pop(0x16DA88))
        hook = g.cpu.hook_add(
            UC_HOOK_CODE,
            lambda c, *_: c.reg_write(arm.UC_ARM_REG_PC, g.hooks[0x16DA88]),
            begin=0x16DA88,
            end=0x16DA88,
        )
        try:
            for yaw in (0, 0xF000):
                g.cpu.mem_write(hunter + 12828, bytes(2))
                g.cpu.mem_write(hunter + 5280, struct.pack("<H", yaw))
                g.run(g.hooks[0x16BB38], manager, hit, hunter)
                assert g.half(hunter + 12828) > 0
                assert g.half(hunter + 12824) == (yaw + 0x4000) & 0xffff, (
                    hex(hit), hex(yaw), hex(g.half(hunter + 12824))
                )
        finally:
            g.cpu.hook_del(hook)
            g.stub(0x16DA88, lambda *_: 0)
            g.cpu.mem_write(hunter + 12768, saved)
            g.cpu.mem_write(hunter + 5280, facing)

    # Source 3:43 snapshots its target before the hidden reposition. A blocked
    # path uses the current target, while a failed floor query leaves GU in place.
    saved_pose = bytes(g.cpu.mem_read(actor + 64, 12))
    saved_sim = bytes(g.cpu.mem_read(status + 64, 24))
    saved_target = bytes(g.cpu.mem_read(status + 464, 12))
    endpoint = []
    blocked = False
    floor_found = True
    def path(a, begin_ptr, end_ptr, area):
        endpoint.append(struct.unpack("<3f", g.cpu.mem_read(end_ptr, 12)))
        return int(blocked)
    g.stub(0x49C68, path)
    from verify_selection import check_gu_claws
    check_gu_claws(g, actor, tables, sample, observed, contacts, geometry)
    if selection_only:
        return
    def coords(z):
        return struct.pack("<3f", 0, 0, z)
    g.cpu.mem_write(status + 564, bytes(1))
    for lead, blocked, floor_found, expected in (
        (168, False, True, 1500.), (164, True, True, 4500.), (168, False, False, 0.)
    ):
        g.cpu.mem_write(actor + 64, coords(0))
        g.cpu.mem_write(status + 64, coords(0))
        g.put(status + 84, 0)
        g.cpu.mem_write(status + 464, coords(3000))
        begin(lead)
        g.cpu.mem_write(status + 464, coords(4500))
        begin(162)
        assert endpoint[-1] == (0., 0., 1500.)
        assert bytes(g.cpu.mem_read(status + 64, 12)) == coords(expected)
        g.cpu.mem_write(actor + 1206, bytes([4]))
        g.cpu.mem_write(clock + 104, struct.pack("<f", 19.))
        sample(1)
        assert g.cpu.mem_read(status + 417, 1)[0] != 255
        g.cpu.mem_write(clock + 104, struct.pack("<f", 1.))
        sample(1)
        assert g.cpu.mem_read(status + 417, 1)[0] == 255
    floor_found = True
    old = len(endpoint)
    begin(168)
    begin(133)
    begin(162)
    assert len(endpoint) == old
    g.cpu.mem_write(actor + 64, coords(0))
    g.cpu.mem_write(status + 64, coords(0))
    g.put(status + 84, 0)
    g.cpu.mem_write(status + 464, struct.pack("<3f", 1000, 0, 0))
    begin(160)
    sample(2)
    assert g.get(status + 84) == 128
    sample(2)
    assert g.get(status + 84) == 128
    g.cpu.mem_write(actor + 29728, bytes(1))
    sample(4)
    assert g.get(status + 84) == 128
    g.cpu.mem_write(actor + 29728, bytes([1]))
    g.cpu.mem_write(actor + 64, saved_pose)
    g.cpu.mem_write(status + 64, saved_sim)
    g.cpu.mem_write(status + 464, saved_target)
    blocked = False

    # Finish the preceding jumps' independent bug timers before the next attack fixture.
    assert any(g.half(h + 56) == 65 for h in contacts())
    contacts(True)
    g.cpu.mem_write(clock + 104, struct.pack("<f", 500.))
    sample(4)
    assert not contacts()
    from verify_body_callbacks import check_ground_burst, check_timed_contacts
    g.put(clock + 104, 0)
    check_timed_contacts(g, actor, begin, sample, observed, contacts, geometry, hunter, clock)
    check_ground_burst(g, actor, begin, sample, observed, contacts, geometry)
    # 168 uses the simulation root, not the rendered model origin. Both
    # rows hit from the same point, but only the wave follows the clip lifetime.
    landing = struct.pack("<3f", 1000., 15., 2000.)
    g.cpu.mem_write(status + 64, landing)
    g.cpu.mem_write(actor + 64, coords(500))
    g.put(status + 84, 0)
    old_ground = g.get(status + 1460)
    g.cpu.mem_write(status + 1460, struct.pack("<f", 456.))
    begin(133)  # 168
    assert observed[-1] == (168, 0.)
    sample(75)
    assert not contacts()
    before = len(effects)
    sample(76)
    wave, flash = sorted(contacts(), key=lambda hit: g.half(hit + 56))
    assert [g.half(hit + 56) for hit in (wave, flash)] == [0, 90]
    for hit, radius in ((wave, 600.), (flash, 340.)):
        shape, = geometry(hit)
        assert abs(shape[1] - radius) < 0.01 and shape[2:5] == (1000., 456., 2400.), shape
        assert g.half(hit + 54) & 0x10
    assert {row[3] for row in effects[before:] if 242 <= row[0] < 248} == {(1000., 456., 2400.)}
    center, hunter_center = g.alloc(12), g.alloc(12)
    g.cpu.mem_write(center, struct.pack("<3f", 1000., 456., 2400.))
    g.cpu.hook_del(g.traps.pop(0x16DA88))
    for x, direction in ((1100., 0x4000), (900., 0xC000)):
        g.cpu.mem_write(hunter_center, struct.pack("<3f", x, 456., 2400.))
        yaw = g.run(g.hooks[0x16DA88], manager, flash, center, hunter_center)
        assert abs(yaw - direction) <= 1, (x, yaw, direction)
    g.stub(0x16DA88, lambda *_: 0)
    begin(128)
    assert contacts() == [flash]
    contacts(True)
    g.cpu.mem_write(actor + 64, saved_pose)
    g.cpu.mem_write(status + 64, saved_sim)
    g.put(status + 1460, old_ground)

    # Two steps have independent serials. Moving the paw between them leaves the
    # first burst in place; repeating the same pose must not reopen either hit.
    g.cpu.mem_write(clock + 104, struct.pack("<f", 30.0))
    begin(147)
    assert (0, parent, 4, (0.0, 100.0, 50.0)) in effects
    g.put(clock + 104, 0)
    begin(147)
    sample(36)
    saved_ground = g.get(status + 1460)
    g.cpu.mem_write(status + 1460, struct.pack("<f", 8.))  # floor probe at the paw returns zero
    g.put(status + 84, 0x1200)
    sample(50)
    g.put(status + 1460, saved_ground)
    (first,) = contacts()
    (first_shape,) = geometry(first)
    assert first_shape[3] == 8., first_shape
    assert first_shape[:2] == (1, 450.0) and g.half(first + 56) == 120, (
        first_shape,
        g.half(first + 56),
    )
    # Force a full GU shape buffer. The hunter-resolution hook resolves the
    # world hit without overwriting any of the other 64 scene entries.
    g.put(manager + 10288, 64)
    prior = bytes(g.cpu.mem_read(manager + 8240, 2048))
    assert g.run(g.hooks[0x1696FC], first) == 0 and g.get(first + 28) == 64
    x, y, z = first_shape[2:5]
    capsule = manager + 28 + 32 * g.get(hunter + 12896)
    g.cpu.mem_write(capsule, struct.pack("<B3x7f", 2, 2, x, y - 3, z, x, y + 3, z))
    g.cpu.mem_write(hunter + 12828, bytes(2))
    g.run(g.hooks[0x16BB38], manager, first, hunter)
    assert g.half(hunter + 12828) > 0
    assert g.get(manager + 10288) == 64 and g.get(first + 28) == 64
    assert bytes(g.cpu.mem_read(manager + 8240, 2048)) == prior
    bones = g.get(actor + 1172)
    for i in range(51):
        g.cpu.mem_write(bones + 160 * i + 16 + 48, struct.pack("<f", 50000 + i))
    g.put(status + 84, 0x6500)
    sample(52)
    sample(52)
    second, previous = contacts()
    assert previous == first and g.half(second + 52) != g.half(first + 52)
    assert geometry(first) == [first_shape] and geometry(second)[0][2] != first_shape[2]
    g.put(status + 84, 0xA500)
    for hit, yaw in ((first, 0x1200), (second, 0x6500)):
        actual = g.run(g.hooks[0x16DA88], manager, hit, 0, 0)
        assert actual == yaw, (hex(hit), hex(actual), hex(yaw), g.logs[-5:])
    serial = g.half(first + 52)
    g.cpu.mem_write(first + 52, struct.pack("<H", (serial + 1) & 0xffff))
    assert g.run(g.hooks[0x16DA88], manager, first, 0, 0) == 0  # native stub after reuse
    g.cpu.mem_write(first + 52, struct.pack("<H", serial))
    # A new SDT 14 already spent one of its four Vita ticks. GU updates
    # the equivalent six frames of life before testing the contact.
    assert struct.unpack("<f", g.cpu.mem_read(second + 96, 4))[0] == 6.
    g.cpu.mem_write(clock + 104, struct.pack("<f", 1.))
    for age in range(7):
        g.run(0x16919C, second)
        assert bool(g.run(0x169328, second)) == (age < 6), age
    g.put(clock + 104, 0)
    contacts(True)

    g.cpu.mem_write(status + 1460, struct.pack("<f", 8.))
    sample(146)
    g.put(status + 1460, saved_ground)
    sample(154)
    aftershocks = [
        shape for hit in contacts() for shape in geometry(hit)
        if abs(shape[1] - 575.) < 0.1
    ]
    assert len(aftershocks) == 1 and aftershocks[0][3] == 8., aftershocks
    contacts(True)

    begin(160)
    sample(110)
    hits = contacts()
    assert len(hits) == 4 and all(geometry(h)[0][1] == 300 for h in hits)
    g.cpu.mem_write(clock + 104, struct.pack("<f", 4.0))
    sample(112)
    assert len(contacts()) == 8
    assert len({geometry(h)[0][2:5] for h in contacts()}) == 5
    g.cpu.mem_write(clock + 104, struct.pack("<f", 100.0))
    sample(112)
    contacts(True)
    g.put(clock + 104, 0)

    # Replay every wave of the second fan. Isolate each pulse and measure
    # its radius from the captured origin, including the final wave.
    sample(206)
    center = geometry(contacts()[0])[0][2:5]
    assert len(contacts(True)) == 4
    g.cpu.mem_write(clock + 104, struct.pack("<f", 4.0))
    for wave in range(1, 25):
        sample(206 + wave * 4)
        hits = contacts()
        assert len(hits) == 4
        for hit in hits:
            (shape,) = geometry(hit)
            assert shape[1] == 500 and g.half(hit + 56) == 80
            dist = ((shape[2] - center[0]) ** 2 + (shape[4] - center[2]) ** 2) ** 0.5
            assert abs(dist - 700 * wave) < 3, (wave, dist)
        contacts(True)
    sample(306)
    assert not contacts()
    g.put(clock + 104, 0)

    begin(152)
    before_dome = set(units)
    sample(70)
    dome = set(units) - before_dome
    assert {units[u] for u in dome} == set(range(101, 126)), sorted(units[u] for u in dome)
    released = min(dome)
    g.run(g.hooks[0x32A104], released)
    wall = contacts()
    assert len(wall) == 36
    assert all(len(geometry(h)) == 2 and geometry(h)[0][:2] == (2, 200.0) for h in wall)
    assert len({geometry(h)[0][2:5] for h in wall}) == 36
    begin(153)
    assert len(contacts()) == 36
    sample(80)
    assert len(contacts()) == 56 and dome.isdisjoint(stopped)
    begin(147)
    assert set(stopped) & dome == dome - {released}
    assert len(contacts()) == 20
    # With a ten-tick delay the first bolt is 15 units above the floor
    # after 45 ticks. One more tick replaces it with a new ground impact.
    g.cpu.mem_write(clock + 104, struct.pack("<f", 90.0))
    sample(0)
    (falling,) = [h for h in contacts() if geometry(h)[0][3] == 15.0]
    serial = g.half(falling + 52)
    g.cpu.mem_write(clock + 104, struct.pack("<f", 2.0))
    sample(0)
    (landed,) = [h for h in contacts() if geometry(h)[0][3] == 0.0]
    assert g.half(landed + 52) != serial and g.half(landed + 56) == 80
    g.cpu.mem_write(clock + 104, struct.pack("<f", 200.0))
    sample(0)
    g.run(0x16919C, landed)
    g.run(0x16919C, landed)
    assert not contacts()  # all landings and their impact windows have elapsed
    g.put(clock + 104, 0)

    # Strict HP boundaries, interruption before the latch, then conversion to
    # the alternate DTT bank on exactly sample 628 of the second performance.
    from unicorn import UC_HOOK_CODE

    stop = g.cpu.hook_add(
        UC_HOOK_CODE, lambda cpu, *_: cpu.emu_stop(), begin=0x75574, end=0x75574
    )

    def choose():
        entry = g.get(g.get(tables) + 12)
        g.put(actor + 29432, entry)
        g.cpu.mem_write(actor + 29436, bytes((0, 3)))
        g.run(0x82F80, actor, 0, g.alloc(4), until=0x75574)
        slot = g.cpu.reg_read(arm.UC_ARM_REG_R2)
        seen = len(observed)
        begin(slot)
        phase_played = observed[seen:] == [(177, 0.)]
        if len(observed) == seen:
            g.put(actor + 29432, entry + 3)
            g.run(0x82F80, actor, 0, g.alloc(4), until=0x75574)
            begin(g.cpu.reg_read(arm.UC_ARM_REG_R2))
        return phase_played

    g.put(status + 880, 6400)
    assert not choose()
    g.put(status + 880, 6399)
    assert choose()
    initial = bytes(g.cpu.mem_read(g.run(0xBAB60, actor, 2), 3))
    sample(314)
    assert bytes(g.cpu.mem_read(g.run(0xBAB60, actor, 2), 3)) == initial
    g.put(status + 880, 4000)
    assert not choose()
    g.put(status + 880, 3999)
    assert choose()
    sample(313)
    assert choose()
    sample(314)
    assert tuple(g.cpu.mem_read(g.run(0xBAB60, actor, 2), 3)) == (31, 8, 20)
    begin(157)
    sample(58)
    assert any(geometry(h)[0][1] == 800 for h in contacts())
    contacts(True)
    # The charged controller ignores grounded, out-of-area and invulnerable
    # hunters; accepted occupants produce a vertical capsule, then a cooldown.
    target = g.alloc(15000)
    vt = g.alloc(636)
    active = g.alloc(4)
    g.put(target, vt)
    g.put(vt + 136, active)
    g.stub(active, lambda *_: 1)
    no_override = g.alloc(4)
    g.put(vt + 632, no_override)
    g.stub(no_override, lambda *_: 0)
    g.stub(0x2A67F4, lambda *_: 0)
    g.airborne = target
    g.put(0x1885B58, g.alloc(64))
    g.cpu.mem_write(target + 64, struct.pack("<3f", 50004.0, 0.0, 0.0))
    same = bytes(g.cpu.mem_read(actor + 4180, 1))
    g.cpu.mem_write(target + 4180, same)
    sample(58)
    assert not contacts()
    g.cpu.mem_write(target + 10057, b"\x40")
    g.cpu.mem_write(target + 4180, bytes((same[0] ^ 1,)))
    sample(58)
    assert not contacts()
    g.cpu.mem_write(target + 4180, same)
    g.cpu.mem_write(target + 11072, struct.pack("<f", 2.0))
    sample(58)
    assert not contacts()
    g.put(target + 11072, 0)
    sample(58)
    (strike,) = contacts()
    assert geometry(strike) == [(2, 100.0, 50004.0, 0.0, 0.0, 50004.0, 1000.0, 0.0)]
    assert g.half(strike + 56) == 120 and g.get(strike + 64) & 0x40
    g.cpu.mem_write(clock + 104, struct.pack("<f", 59.0))
    sample(58)
    assert contacts() == [strike]
    g.cpu.mem_write(clock + 104, struct.pack("<f", 1.0))
    sample(58)
    assert len(contacts()) == 2
    g.put(status + 880, 1600)
    assert not choose()
    g.put(status + 880, 1599)
    assert choose()
    sample(314)
    g.put(clock + 104, 0)
    contacts(True)
    sample(314)
    (new,) = contacts()
    assert geometry(new)[0][0:2] == (2, 100.0)
    check_side_hit(new)
    assert not choose()
    # Run the one-shot opening chosen by the packaged state zero.
    g.stub(0x49240, lambda *_: 0)

    def alert(hunter=target):
        return g.run(0x66F5C, g.get(0x1851FE0), hunter)

    current = g.get(g.get(tables))
    assert bytes(g.cpu.mem_read(current, 2)) == bytes((0, 3))
    intro = g.cpu.mem_read(current + 2, 1)[0]
    g.cpu.hook_del(g.traps.pop(0xC46C8))
    g.stub(0xC46C8, lambda *_: g.cpu.mem_write(status + 464, bytes(g.cpu.mem_read(target + 64, 12))))
    g.cpu.mem_write(status + 64, coords(0))
    g.put(status + 84, 0)
    g.cpu.mem_write(status + 464, coords(1000))
    g.cpu.mem_write(target + 4180, bytes((same[0] ^ 1,)))
    g.cpu.mem_write(target + 64, coords(1000))
    g.put(actor + 29432, 0)
    begin(intro)
    assert observed[-1] == (182, 0.) and bytes(g.cpu.mem_read(status+64,12)) == coords(-2000)
    assert alert() == 0
    size = len(observed)
    sample(1)
    assert len(observed) == size
    g.cpu.mem_write(target + 4180, same)
    g.cpu.mem_write(target + 64, coords(1501))
    sample(1)
    assert bytes(g.cpu.mem_read(status+64,12)) == coords(-2000)
    assert alert() == 0
    g.cpu.mem_write(target + 64, coords(1000))
    sample(1)
    assert bytes(g.cpu.mem_read(status+64,12)) == coords(-1000)
    assert alert() == 1 and struct.unpack("<f", g.cpu.mem_read(status + 712, 4)) == (60.,)
    g.run(0xC9604, actor)  # GU's normal recognition countdown
    assert alert() == 1
    g.put(target + 4076, 0)  # run away from the monster along +Z
    assert g.run(0x2A641C, target) == 1
    g.put(target + 4076, 0x8000)  # face the monster along -Z
    assert g.run(0x2A641C, target) == 0
    g.cpu.mem_write(clock + 104, struct.pack("<f",39.))
    before_fx = len(effects)
    sample(1)
    assert len(observed) == size and len(effects) > before_fx
    g.cpu.mem_write(target + 64, coords(1200))
    g.cpu.mem_write(clock + 104, struct.pack("<f",1.))
    sample(1)
    assert observed[-1] == (195, 20.)
    # Landing stays fixed. The hunter moved during the delay, so the captured
    # travel distance is 3200. The first contact is emitted before stepping.
    # At the next marker the model matrix still holds its previous origin.
    paw = g.get(actor + 1172) + 9 * 160 + 64
    previous_paw = bytes(g.cpu.mem_read(paw, 12))
    previous_model = bytes(g.cpu.mem_read(actor + 64, 12))
    g.cpu.mem_write(actor + 64, coords(-1000))
    g.cpu.mem_write(paw, coords(-700))
    sample(24)
    assert bytes(g.cpu.mem_read(status + 64, 12)) == coords(-840)
    sample(26)
    assert bytes(g.cpu.mem_read(status + 64, 12)) == coords(-680)
    bursts = {geometry(hit)[0][4]: hit for hit in contacts()
              if g.half(hit + 56) == 120 and geometry(hit)[0][1] == 450.}
    assert {-700., -540.} <= set(bursts), bursts
    for position in (-700., -540.):
        assert g.run(g.hooks[0x16DA88], manager, bursts[position], 0, 0) == 0
    sample(44)
    assert bytes(g.cpu.mem_read(status+64,12)) == coords(600)
    sample(44)
    assert bytes(g.cpu.mem_read(status+64,12)) == coords(600)
    g.cpu.mem_write(paw, previous_paw)
    g.cpu.mem_write(actor + 64, previous_model)
    sample(123)
    assert observed[-1] == (195, 20.)
    sample(124)
    assert observed[-1] == (177, 0.)
    g.put(clock + 104, 0)
    g.put(status + 84, 0)
    pivot = (1000., 15., 2000.)
    g.cpu.mem_write(status + 64, struct.pack("<3f", *pivot))
    g.cpu.mem_write(actor + 64, coords(-1000))
    sample(72)
    assert g.get(status + 84) == 0
    sample(82)
    assert g.get(status + 84) == 8625
    sample(110)
    assert g.get(status + 84) == 32775
    sample(168)
    angle = 8625 * math.tau / 65536
    center = struct.unpack("<3f", g.cpu.mem_read(status + 64, 12))
    expected = (pivot[0] - 750. * math.sin(angle), 15., pivot[2] - 750. * math.cos(angle))
    assert math.dist(center, expected) < 0.02, center
    contacts(True)
    sample(313)
    assert not contacts()
    before = len(effects)
    sample(314)
    shock, = contacts()
    assert g.half(shock + 56) == 0 and g.half(shock + 54) & 0x10
    assert geometry(shock)[0][:5] == (1, 2000., *center)
    assert struct.unpack("<2f", g.cpu.mem_read(shock + 92, 8)) == (8., 40.)
    assert {row[3] for row in effects[before:] if 43 <= row[0] < 79} == {center}
    contacts(True)
    g.cpu.mem_write(actor + 64, previous_model)
    g.cpu.mem_write(actor + 1206, bytes([4]))
    sample(532)
    size = len(observed)
    begin(intro)
    assert len(observed) == size
    g.cpu.hook_del(g.traps.pop(0xC46C8))
    g.stub(0xC46C8, lambda *_: 0)
    # GU macro 10 releases 199 at 136 and 190 at 92, before clip end.
    macro10 = g.get(g.get(tables + 4) + 4 * 10)
    for slot, pc, cut in ((160,macro10+6,136), (163,macro10+15,92)):
        g.put(actor + 29432, pc)
        g.cpu.mem_write(actor + 29424, bytes(1))
        begin(slot)
        sample(cut - 1)
        assert g.cpu.mem_read(actor + 29424, 1)[0] == 0
        sample(cut)
        assert g.cpu.mem_read(actor + 29424, 1)[0] == 1
    # Even if GU cleared both target fields at a macro boundary, the owner's
    # idle tick can restore the engaged hunter on its flank and resume in pose.
    g.cpu.mem_write(status + 560, bytes([255]))
    g.cpu.mem_write(status + 564, bytes([255]))
    g.cpu.mem_write(status + 589, bytes(1))
    g.cpu.mem_write(target + 64, struct.pack("<3f", 1200, 0, 0))
    g.put(status + 84, 0)
    g.put(actor + 29432, 0)
    g.cpu.mem_write(actor + 29424, bytes(1))
    size = len(observed)
    begin(128)
    assert len(observed) == size and g.cpu.mem_read(status + 564, 1)[0] == 0
    assert g.cpu.mem_read(actor + 29424, 1)[0] == 1
    assert alert() == 1
    g.cpu.mem_write(target + 4180, bytes((same[0] ^ 1,)))
    g.cpu.mem_write(status + 564, bytes([255]))
    begin(128)
    assert observed[-1] == (1, 0.) and g.cpu.mem_read(status + 564, 1)[0] == 255
    assert alert() == 0
    g.cpu.mem_write(target + 4180, same)
    # GU may already have retargeted to hunter 1 at the end of a macro.
    # Keep that choice while both are present, and restore it across a clear.
    other = g.alloc(15000)
    g.put(other, vt)
    g.cpu.mem_write(other + 4177, b"\1")
    g.cpu.mem_write(other + 4180, same)
    g.second_hunter = other
    g.cpu.mem_write(status + 560, bytes([1]))
    g.cpu.mem_write(status + 562, bytes([0]))
    g.cpu.mem_write(status + 564, bytes([1]))
    begin(128)
    assert g.cpu.mem_read(status + 564, 1)[0] == 1
    g.cpu.mem_write(status + 564, bytes([255]))
    begin(128)
    assert g.cpu.mem_read(status + 564, 1)[0] == 1
    assert alert(other) == 1
    g.second_hunter = 0
    g.cpu.mem_write(status + 564, bytes(1))
    # 180's frame 102 uses the right paw in program 243. Run the native
    # queue, including its area filter; repeat the pose to check one request.
    engine = g.alloc(2600)
    previous_engine = g.get(0x1896F5C)
    g.put(0x1896F5C, engine)
    g.stub(0x4DF890, lambda _, area, *__: int(area == same[0]))
    allowed = lambda resource, cue: resource == plus and cue == 4112
    g.stub(0xB68280, lambda resource, cue, *_: int(allowed(resource, cue)))
    g.put(clock + 104, 0)
    begin(140)
    sample(101)
    assert g.get(engine + 236) == 0
    sample(102)
    sample(102)
    queue = engine + 236
    assert bytes(g.cpu.mem_read(queue, 4)) == bytes((1, 0, 8, 1))
    assert g.get(queue + 16) == 4112 and g.get(queue + 20) == actor and g.get(queue + 36) == 0
    assert g.get(queue + 32) == plus
    g.cpu.mem_write(queue, bytes(72))
    allowed = lambda resource, cue: resource == plus and cue in (4100, 4118)
    # Exactly 24 full level-3 cycles of cue 22, 23 of cue 4 at 30 Hz.
    # This crosses the original visual-only clock wrap repeatedly.
    heard = {}
    g.cpu.mem_write(clock + 104, struct.pack("<f", 2.))
    for _ in range(23 * 24):
        sample(102)
        for row in range(queue, queue + 108, 36):
            if not g.cpu.mem_read(row, 1)[0]:
                break
            cue = g.get(row + 16)
            heard[cue] = heard.get(cue, 0) + 1
        g.cpu.mem_write(queue, bytes(108))
    assert heard == {4118: 24, 4100: 23}, heard
    g.put(clock + 104, 0)
    allowed = lambda resource, cue: resource in (base, plus)
    begin(165)  # 195 starts at frame 20, skipping the request at 8
    sample(30)
    sample(30)
    actual = [(g.get(queue + 36*i + 32), g.get(queue + 36*i + 16) - 4096)
              for i in range(6) if g.cpu.mem_read(queue + 36*i, 1)[0]]
    assert actual == [(base,20), (base,4), (plus,35), (base,12), (plus,3)], actual
    g.put(0x1896F5C, previous_engine)
    # Exactly one SDT 9 insect on a 300-unit path. Launch uses the owner's
    # ground height. SDT 8 keeps that XZ and resamples the current owner's floor.
    g.put(actor + 29432, 0)
    g.cpu.mem_write(clock + 104, struct.pack("<f", 500.))
    begin(128)
    contacts(True)
    g.put(clock + 104, 0)
    g.put(status + 84, 0)
    g.cpu.mem_write(status + 64, coords(0))
    g.cpu.mem_write(status + 464, coords(1800))
    begin(168)
    before_bug = set(units)
    saved_ground = g.get(status + 1460)
    g.cpu.mem_write(status + 1460, struct.pack("<f", 20.))
    begin(162)
    insects = {u for u in set(units) - before_bug if 281 <= units[u] < 290}
    assert len(insects) == 9
    bug, = contacts()
    assert g.half(bug + 56) == 65 and g.get(bug + 64) & 0x40
    assert struct.unpack("<2f", g.cpu.mem_read(bug + 92, 8)) == (0., 8.)
    original = geometry(bug)[0][2:5]
    assert original == (0., 20., 0.)
    contacts(True)
    g.cpu.mem_write(status + 64, coords(2400))
    g.cpu.mem_write(status + 464, coords(3200))
    g.cpu.mem_write(clock + 104, struct.pack("<f", 149.))
    begin(128)
    assert not contacts()
    g.cpu.mem_write(clock + 104, struct.pack("<f", 1.))
    floor_y = 50.
    sample(2)
    bolt, = contacts()
    assert insects <= set(stopped)
    assert g.half(bolt + 56) == 120 and g.get(bolt + 64) & 0x40
    assert struct.unpack("<2f", g.cpu.mem_read(bolt + 92, 8)) == (10., 16.)
    assert geometry(bolt)[0][2:5] == (original[0], 50., original[2])
    check_side_hit(bolt)
    floor_y = 0.
    g.put(status + 1460, saved_ground)
    contacts(True)

    # Clip 195 turns by 1820 units after each source tick before 36.
    # Advancing from 20 to 26 in one pass must still give the two blasts
    # their frame-24 and frame-26 headings, before each corresponding turn.
    g.put(clock + 104, 0)
    g.put(status + 84, 0)
    g.cpu.mem_write(status + 64, coords(0))
    g.cpu.mem_write(status + 464, struct.pack("<3f", 100000., 0., 0.))
    begin(165)
    assert observed[-1] == (195, 20.) and g.get(status + 84) == 1820
    sample(26)
    assert g.get(status + 84) == 7280
    assert sorted(g.run(g.hooks[0x16DA88], manager, hit, 0, 0)
                  for hit in contacts() if g.half(hit + 56) == 120) == [3640, 5460]
    contacts(True)
    g.cpu.hook_del(g.traps.pop(0x49C68))
    g.airborne = 0
    g.put(roster + 28, 0)
    assert not contacts()
    g.cpu.hook_del(stop)
    g.put(0x1851FE0, old_roster)


def select_save(g, slot):
    g.put(MANAGER + 56, 1)
    g.put(MANAGER + 60, 14)
    g.put(MANAGER + 64, slot)
    g.run(g.hooks[0x3E6434], MANAGER)


def availability(g, enabled):
    script, cache, answer = g.alloc(2304), g.alloc(4), g.alloc(4)
    g.put(script + 567 * 4, 1)
    g.put(script + 568 * 4, cache)
    g.put(script + 569 * 4, 1)
    for base, quest, opened in ((b, q, o) for b, q in ((10334,10337),(10701,10775),(11408,11491)) for o in (0,1)):
        g.put(cache, base | (opened << 31))
        g.cpu.mem_write(answer, b"\xff")
        g.run(0x3D7E90, script, answer, quest)
        assert g.cpu.mem_read(answer, 1)[0] == (opened if enabled else 0)
        g.run(0x3D7E90, script, answer, base)
        assert g.cpu.mem_read(answer, 1)[0] == opened


def check_custom(g, service):
    parent = 0x18533F8
    custom = g.get(g.get(service + 36) + 4)
    keys = g.alloc(53 * 4)
    hashes = [
        (0, r"enemy\em108\em108_00\mod\em108_00", 0x58A15856),
        (4, r"enemy\em108\em108_00\mot\fz_pose", 0x76820D81),
    ]
    for slot, path, _ in hashes:
        g.put(keys + 4 * slot, zlib.crc32(path.encode()) ^ 0xFFFFFFFF)
    g.put(keys + 51 * 4, 17)
    label = g.alloc(32)
    g.cpu.mem_write(label, b"Custom species\0")
    before = bytes(g.cpu.mem_read(0x1732A68, 137 * 4))
    path = g.alloc(32)
    g.cpu.mem_write(path, b"GUI\\test_monster_icon\0")
    assert g.run(custom, 111, 0, keys, label, 196, 25, path, 0) == 1  # em108 owns byte 197
    assert g.run(custom, 111, 0, keys, label, 33, 25, path, 0) == 2   # GU atlas tile
    assert g.run(custom, 111, 0, keys, label, 196, 25, 0, 0) == 2    # private tile requires TEX
    assert g.run(custom, 108, 0, keys, label, 33, 25, 0, 0) == 1
    assert g.run(custom, 111, 0, keys, label, 33, 25, 0, 0) == 0
    assert g.run(custom, 111, 0, keys, label, 33, 25, 0, 0) == 0
    assert g.run(custom, 111, 0, keys, label, 33, 25, 0, 1) == 1
    assert g.run(custom, 111, 0, keys, label, 22, 25, 0, 0) == 1
    row = g.run(0x50B64, 111)
    assert row == 138 and g.run(0x50B64, 57) == 44
    assert g.run(0x6B3FC, 0, 111) == 0
    assert g.run(0x560CA4, 0, 111) == 33
    assert g.string(g.run(0x55BC4C, 0, 3, row)) == "Custom species"
    # Construct through GU's normal entry, query its actual DTI and cached row.
    actor = g.run(0x4EBCC, 111, 0, 0, 0, 0, 0)
    assert (
        actor
        and g.get(actor + 46576) == 111
        and g.cpu.mem_read(actor + 46582, 1)[0] == row
    )
    table = g.get(actor)
    desc = g.run(g.get(table + 20), actor)
    assert g.get(desc + 16) == parent and g.string(g.get(desc + 4)) == "uEm111_00"
    assert g.get(table + 4) == g.get(0x1734D44 + 4)
    assert g.run(0x4ED48, 111) == 1 and g.run(0x264240, 0, row) == 25
    directory = g.get(0x1839618)
    assert bytes(g.cpu.mem_read(directory, 137 * 4)) == before
    assert bytes(g.cpu.mem_read(0x1732A68, 137 * 4)) == before
    bank = g.get(directory + 4 * row)
    loader = g.alloc(256)
    g.cpu.mem_write(loader + 4, struct.pack("<H", 111))
    manager, methods, lookup = g.alloc(4), g.alloc(64), g.alloc(4)
    g.put(0x2126A64, manager)
    g.put(manager, methods)
    g.put(methods + 56, lookup)
    # Represent cache handles with the headers from the actual converted ARC.
    image = ENEMY.read_bytes()
    resources = {}
    for i in range(struct.unpack_from("<H", image, 6)[0]):
        path, kind, size, _, offset = struct.unpack_from("<64s4I", image, 12 + 80 * i)
        path = path.rstrip(b"\0")
        data = zlib.decompress(image[offset : offset + size])
        resource = g.alloc(32)
        g.cpu.mem_write(resource, data[:32])
        resources[zlib.crc32(path) ^ 0xFFFFFFFF, kind] = resource
    requests, bound = [], []

    def request(_, __, checksum, kind):
        requests.append((checksum, kind))
        return resources.get((checksum, kind), 0)

    g.stub(lookup, request)
    # Resolve every slot registered by the packaged species against the ARC's
    # real (path hash, type) pairs, including commands, attacks, hit volumes and particles.
    howling_bank = g.get(directory + 4 * g.run(0x50B64, 108))
    occupied = [i for i in range(51) if g.get(howling_bank + 4 * i) != 0xFFFFFFFF]
    assert occupied == [0, 1, 4, 17, 26, 28, 30, 32, 33, 34, 37, 45, 46, 47, 48, 49, 50], occupied
    for i in occupied:
        assert g.run(0x152960, 0, g.get(howling_bank + 4 * i)) != 0, (i, requests[-1])
    requests.clear()
    # GU performs both binds. The MT cache, release and render objects are fixtures.
    g.stub(0x887660, lambda *_: 0)
    receiver = g.alloc(4)
    g.put(loader + 8, receiver)
    model_cb, motions_cb = g.alloc(4), g.alloc(4)
    g.put(loader + 12, model_cb)
    g.put(loader + 44, motions_cb)
    g.stub(
        model_cb,
        lambda obj, res, *_: bound.append((obj, bytes(g.cpu.mem_read(res, 4)))),
    )
    g.stub(
        motions_cb,
        lambda obj, res, *_: bound.append((obj, bytes(g.cpu.mem_read(g.get(res), 4)))),
    )
    assert g.run(0x4A858, loader) == 1
    assert requests == [
        (zlib.crc32(path.encode()) ^ 0xFFFFFFFF, kind) for _, path, kind in hashes
    ], requests
    assert bound == [(receiver, b"MOD\0"), (receiver, b"LMT\0")], bound
    # GU marks the loader complete at +6. Start a fresh load for em108.
    g.cpu.mem_write(loader + 4, struct.pack("<HB", 108, 0))
    received = {}

    def capture(field):
        def callback(_, resource, *_args):
            if field == 196:
                received[field] = [g.get(resource + i * 4) for i in range(5)]
            else:
                received[field] = resource
        return callback

    for field in (20, 156, 188, 196):
        callback = g.alloc(4)
        g.put(loader + field, callback)
        g.stub(callback, capture(field))
    assert g.run(0x4A858, loader) == 1

    def resolved(path, kind):
        return resources[zlib.crc32(path.encode()) ^ 0xFFFFFFFF, kind]

    assert received[20] == resolved(r"enemy\em108\em108_00\mod\em108_00_tail", 0x58A15856)
    assert received[156] == resolved(r"enemy\dt_base\em108_00_dtbparts", 0x1BBC291E)
    assert received[188] == resolved(r"enemy\em_option\mot\em108_00_option", 0x76820D81)
    assert received[196] == [
        resolved(rf"enemy\hagi\hagi_s{i}_em108_00", 0x33A84E14) for i in range(5)
    ]
    assert all(g.get(bank + 4 * i) == 0xFFFFFFFF for i in (1, 5, 37))
    assert bytes(g.cpu.mem_read(0x1732A68, 137 * 4)) == before
    # A second custom definition has another row and points to a different model.
    ordinary_key = g.get(g.get(directory + 44 * 4))
    ordinary_hash = g.get(0x15A0CE0 + ordinary_key * 8)
    g.put(keys, ordinary_hash)
    assert g.run(custom, 112, 0, keys, label, 0, 0, 0) == 0
    other_row = g.run(0x50B64, 112)
    assert other_row == row + 1
    other_bank = g.get(directory + 4 * other_row)
    g.run(0x152960, 0, g.get(other_bank))
    g.run(0x152960, 0, g.get(bank))
    g.run(0x152960, 0, ordinary_key)
    assert requests[-3:] == [
        (ordinary_hash, 0x58A15856),
        (zlib.crc32(hashes[0][1].encode()) ^ 0xFFFFFFFF, 0x58A15856),
        (ordinary_hash, 0x58A15856),
    ]
    assert create(g, 57)


def verify_templates(g):
    # GU 1.4's large encounter rows share 61 concrete types. Check every
    # getDTI on the original ELF as well as the bounds used to inherit methods.
    source = ROOT / "plugins/mhgu-sdk-runtime/src/species/templates.rs"
    rows = [
        (int(a, 16), int(b, 16), int(n))
        for a, b, n in re.findall(
            r"\((0x[0-9a-f]+), (0x[0-9a-f]+), (\d+)\)", source.read_text()
        )
    ]
    descriptors = {
        g.get(0x1731E2C + g.get(row + 4) * 4)
        for row in range(0x1597EA4, 0x1597EA4 + 137 * 8, 8)
        if g.get(row) < 0x1000
    }
    assert len(rows) == len(descriptors) and {d for d, _, _ in rows} == descriptors
    relocation_data = g.cpu.mem_read(0x13F206C, 0x150BF0)
    relocated = {
        addr for addr, kind in struct.iter_unpack("<2I", relocation_data) if kind == 23
    }
    for descriptor, table, count in rows:
        assert g.run(g.get(table + 20), 0) == descriptor

        def method(slot, table=table):
            addr = table + 4 * slot
            return addr in relocated and 0x288 <= g.get(addr) < 0x13EFD44

        assert all(method(i) for i in range(count)) and not method(count)


def check(reverse, quest, *, selection_only=False):
    g = Game((ROOT / "mhgu/main.elf").read_bytes())
    if not reverse:
        verify_templates(g)
    # Initialize the parent DTI as GU does during static class registration.
    parent = g.get(0x1731E2C + 44 * 4)
    parent_name = g.alloc(32)
    g.cpu.mem_write(parent_name, b"uEm057_00\0")
    g.run(0x7AEDCC, parent, parent_name, 0, 52000, 0, 0, 0)
    g.put(parent, 0x17324E8)
    # Initialize the common (abstract) actor DTI. Its own Create returns null.
    common_parent = 0x18533F8
    name = g.alloc(32)
    g.cpu.mem_write(name, b"uFestaEnemy\0")
    g.run(0x7AEDCC, common_parent, name, 0, 51904, 0, 1, 0)
    g.put(common_parent, 0x17351C4)
    assert g.run(g.get(0x17351C4 + 8), common_parent) == 0
    # Test the two ARM instructions replaced by Forge in the actual entry paths.
    g.grid_hooks |= {
        0xADB3C,
        0x50B64,
        0x6FB14,
        0x3A3930,
        0x526DD4,
        0x526E44,
        0x523104,
        0x526F48,
        0x526D94,
        0x526E00,
        0x526EB0,
        0x526EF8,
        0x39F2B0,
        0x38D990,
        0x3D7E90,
        0x7109C,
        0x152960,
        0x4ED10,
        0x4ED48,
        0x4ED9C,
        0x4EDEC,
        0x560CA4,
        0x6B3FC,
        0x264240,
        0x55BC4C,
        0x55BAC0,
        0x551E1C,
    }
    g.inline_hooks |= g.grid_hooks
    native_flags = g.run(0x6B3FC, 0, 57)
    if reverse:
        boot(g, PLUGIN, 0x5000000)
        availability(g, False)
    boot(g, SDK_NRO, 0x9000000)
    if not reverse:
        assert (
            g.run(0x50B64, 108) == 0xFFFFFFFF
            and g.run(0x4EBCC, 108, 0, 0, 0, 0, 0) == 0
        )
        assert (
            0x3A75FC not in g.hooks
            and 0x4EBFC not in g.hooks
            and 0x6FB14 not in g.hooks
        )
        from verify_body_callbacks import check_sdk_default
        check_sdk_default(g)
        assert g.run(0x6B3FC, 0, 57) == native_flags
        boot(g, PLUGIN, 0x5000000)
    assert g.run(0x50B64, 108) == 137 and g.run(0x50B64, 57) == 44
    assert g.run(0x50B64, 109) == 0xFFFFFFFF
    assert g.run(0x6B3FC, 0, 57) == native_flags
    assert g.run(0x6B3FC, 0, 108) == 1
    availability(g, True)
    select_save(g, 0)
    species = decode(g, quest)
    normal = create(g, 57)
    extra = create(g, species)
    if selection_only:
        behavior(g, normal, extra, selection_only=True)
        print("verified exact GU selection weights and eight complete claw branches", "content first" if reverse else "SDK first")
        return
    assert g.get(create(g, species)) == g.get(extra)
    label = g.alloc(32)
    g.cpu.mem_write(label, b"mhgu::Species\0")
    service = g.run(0x7AEF68, g.run(0x7CBDB4, label, 0xFFFFFFFF) & 0x7FFFFFFF)
    assert g.get(service + 32) == int.from_bytes(b"SPC6", "little")
    register = g.get(g.get(service + 36))
    assert g.run(register, 108, 57, 0) == 1
    assert g.run(register, 108, 56, 0) == 1
    assert g.run(register, 57, 57, 0) == 1
    assert g.run(register, 109, 108, 0) == 2
    assert g.run(register, 0, 57, 0) == 2 and g.run(register, 256, 57, 0) == 2
    callback = g.alloc(4)
    calls = []
    g.stub(callback, lambda ctx, *_: calls.append(ctx))
    assert 0x6FB14 in g.hooks  # em108 registers a per-spawn initializer
    assert g.run(register, 109, 57, callback) == 0
    assert g.run(register, 109, 57, callback) == 0
    assert g.run(register, 109, 57, 0) == 1
    other = create(g, 109)
    assert len(calls) == 1 and calls[0]
    assert g.get(other) != g.get(extra)
    assert g.run(register, 110, 57, 0) == 0
    assert create(g, 110) and create(g, 57) and len(calls) == 1
    # Native construction failure precedes lifecycle and scene registration.
    original_table = g.get(parent)
    null_table = g.alloc(12)
    g.cpu.mem_write(null_table, bytes(g.cpu.mem_read(original_table, 12)))
    null_factory = g.alloc(4)
    g.stub(null_factory, lambda *_: 0)
    g.put(null_table + 8, null_factory)
    g.put(parent, null_table)
    assert g.run(0x4EBCC, 109, 0, 0, 0, 0, 0) == 0 and len(calls) == 1
    g.put(parent, original_table)
    check_custom(g, service)
    assert normal != extra
    behavior(g, normal, extra)
    g.cpu.mem_write(QUEST + 236, struct.pack("<IHH", 9, species, 1))
    records = bytes(g.cpu.mem_read(QUEST + 272, 137 * 8))
    captured = int(reverse)
    assert g.run(0x3A75C8, QUEST, species, captured, 123, 1) == 1
    assert g.get(QUEST + 236) & 32 and g.half(QUEST + 242) == 0
    assert g.run(0x3A3930, QUEST, 108) == 1 and g.run(0x3A3930, QUEST, 57) == 0
    assert bytes(g.cpu.mem_read(QUEST + 272, 137 * 8)) == records
    g.run(0x38D990, 0x7031000)
    g.run(0x38D990, 0x7031000)
    player = PLAYER + 1836
    assert g.run(0x523104, player, 108) == 1 and g.run(0x523104, player, 57) == 0
    assert g.run(0x526E44, player, 108) == captured
    assert g.run(0x526F48, player, 108, 1) == 123
    g.run(0x526D94, player, 109, 3)
    assert g.run(0x523104, player, 109) == 3 and g.run(0x523104, player, 108) == 1
    for kind, kills in [(111, 2), (112, 4)]:
        g.run(0x526D94, player, kind, kills)
        assert g.run(0x523104, player, kind) == kills
    buffer = g.alloc(16)
    g.put(MANAGER + 40, buffer)
    g.put(MANAGER + 56, 2)
    g.put(MANAGER + 60, 20)
    g.run(g.hooks[0x3E6434], MANAGER)
    g.run(g.hooks[0x3E6434], MANAGER)
    data = json.loads(g.files["savedata:/mhgu-sdk-0.json"])
    assert data["data"]["species_records"]["108"] == [
        123,
        123,
        1 - captured,
        captured,
    ]
    assert data["data"]["species_records"]["109"] == [0, 0, 3, 0]
    assert data["data"]["species_records"]["111"] == [0, 0, 2, 0]
    assert data["data"]["species_records"]["112"] == [0, 0, 4, 0]
    assert set(data["data"]["species_records"]) == {"108", "109", "111", "112"}
    select_save(g, 1)
    assert g.run(0x523104, player, 108) == g.run(0x523104, player, 109) == 0
    select_save(g, 0)
    assert g.run(0x523104, player, 109) == 3
    assert g.run(0x523104, player, 108) == 1
    # A regular kill still follows GU's own bookkeeping in the same quest.
    g.cpu.mem_write(QUEST + 236, struct.pack("<IHH", 9, 57, 1))
    assert g.run(0x3A75C8, QUEST, 57, 0, 80, 1) == 1
    assert g.half(QUEST + 276 + 44 * 8) == 1
    g.cpu.mem_write(QUEST + 236, struct.pack("<IHH", 9, 111, 1))
    records = bytes(g.cpu.mem_read(QUEST + 272, 137 * 8))
    assert g.run(0x3A75C8, QUEST, 111, 0, 95, 1) == 1
    assert g.run(0x3A3930, QUEST, 111) == 1
    assert bytes(g.cpu.mem_read(QUEST + 272, 137 * 8)) == records
    print(
        "verified",
        "content first" if reverse else "SDK first",
        "native quest, custom species, ARC bindings, EMC selection, pose windows, two-way collision, detached strikes, fan waves, storm, HP gates, airborne pursuit and records",
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("romfs", type=Path)
    p.add_argument("--selection-only", action="store_true", help="replay selection and paw continuations")
    args = p.parse_args()
    payload = packaged(args.romfs / "nativeNX")
    for number in (10775, 11491):
        new = f"{number:07d}"
        ext = member(MOD / f"loc/arc/quest/q{new}.arc", rf"loc\quest\questData\questData_{new}")
        assert decode(Game((ROOT / "mhgu/main.elf").read_bytes()), ext, number) == 108
    for reverse in (False, True):
        check(reverse, payload, selection_only=args.selection_only)
