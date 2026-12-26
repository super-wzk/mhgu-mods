"""Exercise the packaged w100 overlay, actual trait bindings and GU ARM32 dispatcher."""
import argparse
import itertools
import math
import json
import struct
import sys
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch

from unicorn import UC_HOOK_CODE, arm_const as arm

ROOT = Path(__file__).resolve().parents[1]
REPO = ROOT.parents[1]
NX = ROOT / "dist/tarnished/romfs/nativeNX"
PLUGIN = NX / "plugins/tarnished.nro"
MANIFEST = NX / "table/equipment/weapon/w100/tarnished.json"
CATALOG = json.loads(MANIFEST.read_bytes())
ITEM, RUINS, RIVERS = CATALOG["equipments"]
sys.path[:0] = [str(REPO / subdir) for subdir in (
    "tools/tests", "plugins/mhgu-sdk-runtime/tests", "plugins/great-sword-extreme/tests",
    "plugins/magnet-spike/tests",
)]
from verify_packed_release import KINDS, assets, material_refs, sound_refs, sound_requests
from verify_style import (
    CHANGE_ACTION, DECODE, ENCODE, INIT_HUNTER, MANAGER, PROVIDER, PROVIDER_BASE,
    WEAPON_DISPATCH, api_for, boot, character_save, pause_and_resume, select_character,
    setup_controller,
)
import hit_lifecycle as hits_api
from verify_inputs import NativePad
from verify_native_fx import binding_stack
from weapon_ids import check_weapons, weapon_sources

BANK = r"player\mot\tarnished\starscourge"
SHAPE = r"er\tarnished\starscourge"
SOUND = r"sound\se\pl\tarnished\starscourge"
PEL = r"effect\pel\tarnished\starscourge"
RUINS_BANK = r"player\mot\tarnished\ruins"
RUINS_SHAPE = r"er\tarnished\ruins"
RUINS_SOUND = r"sound\se\pl\tarnished\ruins"
RUINS_PEL = r"effect\pel\tarnished\ruins"
RIVERS_BANK = r"player\mot\tarnished\rivers"
RIVERS_SHAPE = r"er\tarnished\rivers"
RIVERS_SOUND = r"sound\se\pl\tarnished\rivers"
RIVERS_PEL = r"effect\pel\tarnished\rivers"
X, A, R, B, Y, ZL = 0x20, 0x100, 0x40, 0x80, 0x10, 0x200
ZR = 0x800
BLADE_RADIUS = 20.8
PULL_RADIUS, SHOCK_RADIUS = 876.928, 438.464
RUINS_HEAVY_WAVE_RADIUS, RUINS_SKILL_WAVE_RADIUS = 87.692825, 175.38565
BLOOD_ARC_RADIUS = 144.69316
DRAW_CUTS, DRAW_DASH, DRAW_CRY, LIONS_CLAW, DRAW_LIONS_CLAW = 15, 16, 17, 18, 19
RUINS_DRAW_POKE, RUINS_DRAW_DASH, RUINS_DRAW_WAVE, RUINS_LIONS_CLAW, RUINS_DRAW_LIONS_CLAW = 12, 13, 14, 15, 16
RIVERS_DRAW_POKE, RIVERS_DRAW_DASH, RIVERS_DRAW_CORPSE, RIVERS_LIONS_CLAW, RIVERS_DRAW_LIONS_CLAW = 14, 15, 16, 17, 18
SUPER_ARMOR = 10288
CS_MAIN = [
    (337360267, 48000), (494448665, 48000), (961144889, 48000), (526556379, 44100),
    (890051266, 44100), (972366766, 44100), (778193425, 44100),
    (187768499, 44100), (348036303, 44100), (522904447, 44100), (657220531, 44100),
    (940890873, 44100), (52829672, 48000), (709866910, 48000), (87829957, 48000),
    (422034569, 48000), (481993628, 48000), (734404455, 48000),
]
RUINS_CS_MAIN = [
    (337360267, 48000), (494448665, 48000), (961144889, 48000), (283153297, 48000),
    (775910358, 48000), (526556379, 44100), (52829672, 48000), (709866910, 48000),
    (940890873, 44100), (278157976, 44100), (972366766, 44100), (187768499, 44100),
    (348036303, 44100), (381079827, 44100), (307106572, 44100), (495537731, 44100),
    (87829957, 48000), (422034569, 48000), (481993628, 48000), (734404455, 48000),
]
RIVERS_CS_MAIN = [
    (438616690, 44100), (459798257, 44100), (795079689, 44100), (703634606, 48000),
    (822301750, 48000), (1020796187, 48000), (961144889, 48000), (54686143, 48000),
    (964533699, 48000), (422034569, 48000), (526556379, 44100), (628327532, 44100),
    (10618033, 44100), (197165142, 44100), (318151573, 44100), (65935255, 44100),
    (940890873, 44100), (52829672, 48000), (709866910, 48000), (481993628, 48000),
    (734404455, 48000),
]


def verify_cry(sounds):
    ids = [cue - 4096 for cue in sounds]
    assert len(ids) == 8 and {ids[0], ids[-1]} == {0, 1}, ids
    assert sorted(ids[1:5]) == [2, 5, 6, 12] and sorted(ids[5:7]) == [2, 7], ids


def check_gravity_hit(g, actor, group, power, duration=6., *, expected_stun=None):
    hit = g.gravity_hits[actor, group]
    if group == 3:
        assert hit == actor + 12320
    else:
        assert hit not in (actor + 12320, actor + 12504)
    assert g.cpu.mem_read(hit + 5, 1)[0] and g.get(hit + 12) == actor
    assert g.get(hit + 136) == group and g.half(hit + 56) == power, (group, g.half(hit + 56))
    if duration is not None:
        assert struct.unpack("<ff", g.cpu.mem_read(hit + 92, 8)) == (0., duration)
    assert g.get(hit + 48) == 0x02000000 and g.half(hit + 80) == 0
    default_meta = {1: (15, 24), 2: (25, 48), 3: (5, 20), 4: (25, 48)}[group]
    assert (g.cpu.mem_read(hit + 86, 1)[0], g.half(hit + 156)) == (expected_stun or default_meta)
    return g.half(hit + 52)


def set_attack(g, actor, attack):
    # GU's live attack setter, also used when receiving another hunter's stats.
    g.run(0xE174C, g.get(actor + 5060) + 4, 0, attack)


def check_super_armor(g, actor, frames, *, impact=0.):
    timer, = struct.unpack("<f", g.cpu.mem_read(actor + SUPER_ARMOR, 4))
    assert timer == frames, (timer, frames)
    assert g.run(0x2F4EE0, actor) == bool(frames)
    heavy, = struct.unpack("<f", g.cpu.mem_read(actor + 10296, 4))
    assert heavy == impact, (heavy, impact)
    assert g.run(0x2F147C, actor, 2) == bool(impact)
    assert g.run(0x2F147C, actor, 7) == 0
    assert g.get(actor + 11072) == 0


def face_counts(verts, indices):
    front = back = 0
    for a, b, c, restart in struct.iter_unpack("<4H", indices):
        assert restart == 0xffff
        p, q, r = verts[a], verts[b], verts[c]
        ax, ay, az = (q[i] - p[i] for i in range(3))
        bx, by, bz = (r[i] - p[i] for i in range(3))
        normal = (ay*bz - az*by, az*bx - ax*bz, ax*by - ay*bx)
        dot = sum(n * (p[i] + q[i] + r[i]) for i, n in enumerate(normal, 3))
        front += dot > 0
        back += dot < 0
    return front, back


def verify_fx_faces(mod, name, triangles):
    vb, ib = struct.unpack_from("<2I", mod, 52)
    # GU particle vertices store XYZ normals as unsigned 10:10:10.
    verts = [(x, y, z, *((packed >> shift & 1023) - 511.5 for shift in (0, 10, 20)))
             for x, y, z, packed in struct.iter_unpack("<3fI8x", mod[vb:ib])]
    front, back = face_counts(verts, mod[ib:])
    assert (front, back) == (triangles, 0), (name, front, back)


def verify_fx_assets(arc):
    def word(data, offset):
        return struct.unpack_from("<I", data, offset)[0]

    for (path, kind), mrl in arc.items():
        if kind == KINDS[".mrl"] and "_fx_" in path:
            assert word(mrl, 8) == 1 and word(mrl, word(mrl, 24) + 20) == 0x923331D0, path

    def check_bank(pel_path, prefix, rings, blade_end):
        pel = arc[pel_path, KINDS[".pel"]]
        assert word(pel, 12) == (21 if pel_path == RUINS_PEL else 19)
        for i in range(20 if pel_path == RUINS_PEL else 19):
            efl_name = rf"{prefix}\e{i}"
            name = rf"{prefix}\fx{i}"
            assert efl_name.encode() in pel
            efl = arc[efl_name, KINDS[".efl"]]
            model = 48 + (word(efl, 52) >> 8)
            joint = 48 + word(efl, 64)
            mod = arc[name, KINDS[".mod"]]
            assert mod.startswith(b"MOD\0")
            count, vb = word(mod, 12), word(mod, 52)
            maps = list(material_refs(arc[name, KINDS[".mrl"]]))
            assert maps and all((key, KINDS[".tex"]) in arc for key in maps)
            dims = word(arc[maps[0], KINDS[".tex"]], 8)
            size = (dims >> 6) & 8191, dims >> 19

            def track(field):
                return model + struct.unpack_from("<H", efl, model + field)[0]

            if i < 3:
                assert word(efl, 48 + (word(efl, 56) >> 8) + 4) == blade_end
                if i == 2:  # Additive violet pass over the dark blade layer.
                    assert efl[model + 3] == 0 and size == (1024, 1024)
                    color = track(66) + 8 + 18 * 12
                    r, g, b, a = efl[color:color + 4]
                    assert b > r > g and a > 0
            if i in rings:
                assert word(efl, model + 256) == 0x60 and count == 4
                assert struct.unpack_from("<f", efl, joint + 36)[0] == 0.
                assert all(struct.unpack_from("<f", mod, vb + 24*j + 4)[0] == 0. for j in range(4))
                rot, scale = track(304), track(306)
                widths = []
                for j in range(word(efl, scale)):
                    x, _, z = struct.unpack_from("<f4xf4xf", efl, rot + 8 + j * 28)
                    assert x == z == 0.
                    sx, _, sz = struct.unpack_from("<f4xf4xf", efl, scale + 8 + j * 28)
                    assert sx > 0. and sz > 0.
                    widths.append(sx)
                if pel_path == PEL and i in (6, 8, 14):
                    radius = SHOCK_RADIUS if i == 14 else PULL_RADIUS
                    assert abs(max(widths) - 2 * radius) < .01
                    assert (widths[-1] > widths[0]) == (i == 14)
            if pel_path == PEL and 12 <= i <= 18:
                assert word(efl, joint + 100) == 0, efl_name  # No extra emitter delay.
            if pel_path == PEL and i in (15, 16):
                verify_fx_faces(mod, name, 2304)
                assert count == 1287 and size == (1024, 512)  # s83041 uses s34031_a.
            if pel_path == RUINS_PEL:
                if i in (3, 10, 11):
                    assert count == 8 and size == (256, 1024)
                    uv = [struct.unpack_from("<ee", mod, vb + 24*j + 16) for j in range(8)]
                    assert set(uv) == {(u, v) for u in (0., 1.) for v in (0., 1/16)}
                if i == 11:  # Ground lightning points back along the wave.
                    assert abs(struct.unpack_from("<f", efl, track(304) + 8)[0] + 1.5708) < .001
                    assert struct.unpack_from("<f", efl, track(306) + 16 + 28*4)[0] == 158.
                if i in (13, 19):  # Dust and impact bloom dissolve.
                    color = track(66)
                    end = (word(efl, color) & 255) - 1
                    assert efl[color + 11] > 0 and efl[color + 11 + end*12] == 0
                if i in (6, 7, 14, 15):
                    verify_fx_faces(mod, name, 44 if i in (6, 14) else 18)
                    assert count in (70, 34) and word(efl, 60) & 255 == 1  # Moving rubble.
                if i in (8, 9, 16, 17):
                    verify_fx_faces(mod, name, 112)
                    assert count == 336 and size == (256, 256)
                    assert struct.unpack_from("<f", efl, track(306) + 16 + 28*12)[0] > 50.

    check_bank(PEL, r"er\tarnished_fx_sc", (3, 4, 6, 8, 14), 64)
    check_bank(RUINS_PEL, r"er\tarnished_fx_ruins", (4, 12, 18), 46)

    def rubble_height(index):
        efl = arc[rf"er\tarnished_fx_ruins\e{index}", KINDS[".efl"]]
        movement = 48 + (word(efl, 60) >> 8)
        angles, speeds = (movement + off for off in struct.unpack_from("<HH", efl, movement + 56))
        assert word(efl, angles) == word(efl, speeds)
        height, = struct.unpack_from("<f", efl, 48 + word(efl, 64) + 36)
        heights = [height]
        for i in range(word(efl, speeds)):
            angle, = struct.unpack_from("<f", efl, angles + 24 + i*28)
            speed, = struct.unpack_from("<f", efl, speeds + 8 + i*12)
            heights.append(heights[-1] + math.sin(angle)*speed)
        assert max(heights) > 100 and abs(heights[-1]) < .01
        return heights

    for left, right in ((6, 7), (14, 15)):
        pair = zip(rubble_height(left), rubble_height(right), strict=True)
        assert all(abs(a - b) < .001 for a, b in pair), (left, right)

    blade = r"er\tarnished_fx_ruins\blade"
    pel = arc[RUINS_PEL, KINDS[".pel"]]
    assert pel.index(rb"ruins\e2") < pel.index(blade.encode()) < pel.index(rb"ruins\e3")
    efl = arc[blade, KINDS[".efl"]]
    assert word(efl, 48 + (word(efl, 56) >> 8) + 4) == 46
    assert word(efl, 48 + (word(efl, 52) >> 8) + 256) == 0x60
    assert material_refs(arc[blade, KINDS[".mrl"]]) == material_refs(
        arc[r"er\tarnished_fx_ruins\fx10", KINDS[".mrl"]])
    mesh = arc[blade, KINDS[".mod"]]
    assert word(mesh, 12) == 72
    vb = word(mesh, 52)
    for start in range(0, 72, 18):
        a, b = [struct.unpack_from("<3f", mesh, vb + 24*j) for j in (start, start + 16)]
        assert 160 < sum((u - v)**2 for u, v in zip(a, b))**.5 < 163
    rivers_pel = arc[RIVERS_PEL, KINDS[".pel"]]
    assert word(rivers_pel, 12) == 65
    sweeps = [[] for _ in range(6)]
    for i in range(65):
        efl_name = rf"er\tarnished_fx_rivers\e{i}"
        name = rf"er\tarnished_fx_rivers\fx{i}"
        assert efl_name.encode() in rivers_pel
        assert (efl_name, KINDS[".efl"]) in arc
        assert arc[name, KINDS[".mod"]].startswith(b"MOD\0")
        maps = list(material_refs(arc[name, KINDS[".mrl"]]))
        assert maps and all((key, KINDS[".tex"]) in arc for key in maps)
        efl = arc[efl_name, KINDS[".efl"]]
        model = 48 + (word(efl, 52) >> 8)
        if i < 3:
            # Only small animated splatter sheets, no enlarged round s50001 drops.
            scale = model + struct.unpack_from("<H", efl, model + 306)[0]
            assert word(efl, scale) == 9
            assert all(0 < struct.unpack_from("<f", efl, scale + 8 + 28*j)[0] <= 44 for j in range(9))
            assert struct.unpack_from("<H", efl, model + 308)[0]
        if i >= 11:
            cut, layer = divmod(i - 11, 9)
            assert word(efl, model + 256) == 0x60
            assert maps[0].endswith(("trail26001", "trail26051", "trail26021")[layer % 3])
            joint = 48 + word(efl, 64)
            assert word(efl, joint + 100) == ((0, 3, 6) if cut in (0, 1, 3) else (0, 2, 5))[layer // 3]
            mod = arc[name, KINDS[".mod"]]
            count, vb = word(mod, 12), word(mod, 52)
            assert count >= 6 and count % 2 == 0
            if layer % 3 == 0:
                edge = [struct.unpack_from("<3f", mod, vb + 24*j) for j in range(0, count, 2)]
                assert all(.99 <= y and z <= 290.01 for _, y, z in edge)
                if sweeps[cut]:
                    assert sweeps[cut][-1] == edge[0]
                sweeps[cut].extend(edge)
    for edge, side in zip(sweeps, (1, -1, -1, 1, -1, 0)):
        assert max(p[2] for p in edge) > 240.
        if side:
            assert side * (edge[-1][0] - edge[0][0]) > 200.
        else:
            assert max(p[1] for p in edge) > 260. and edge[-1][1] < 10.
    assert sum(k == KINDS[".efl"] for _, k in arc) == 105


def verify_weapon_faces(arc, path):
    # GU w00/176: for layout 14D40022 the triangle cross product points
    # along the packed normals. Z reflection already converts FLVER winding.
    mod = arc[path, KINDS[".mod"]]
    mesh, vb, ib = struct.unpack_from("<3I", mod, 48)
    assert struct.unpack_from("<I", mod, mesh + 20)[0] == 0x14D40022
    verts = list(struct.iter_unpack("<3h2x3b17x", mod[vb:ib]))
    front, back = face_counts(verts, mod[ib:])
    # Smooth normals on bevels can disagree with individual tiny faces.
    assert front > 0 and front > 99 * back, (path, front, back)
    mrl = arc[path, KINDS[".mrl"]]
    count, = struct.unpack_from("<I", mrl, 8)
    table, = struct.unpack_from("<I", mrl, 24)
    assert count > 0
    for i in range(count):
        states = struct.unpack_from("<3I", mrl, table + 60*i + 12)
        assert states == (0x62B2D186, 0xB81391B9, 0x108CF1C2), (path, states)


def verify_assets():
    assert MANIFEST.read_bytes() == (ROOT / "equipment.json").read_bytes()
    assert CATALOG["weapon"] == 100 and ITEM["id"] == 40000 and RUINS["id"] == 40001 and RIVERS["id"] == 40002
    assert "offhand_model" not in RUINS and RIVERS["offhand_model"].endswith("scabbard")
    assert check_weapons([("tarnished", ROOT / "equipment.json")], sources=weapon_sources()) == 3
    for weapon in (ITEM, RUINS, RIVERS):
        assert [row["attack"] for row in weapon["levels"]] == [100, 115, 145, 180, 220, 260, 300, 340]
        assert [row["slots"] for row in weapon["levels"]] == [0, 0, 1, 1, 1, 2, 2, 2]
        assert [row["sharpness_level"] for row in weapon["levels"]] == [0, 4, 6, 8, 8, 8, 9, 9]
    icon = (NX / "GUI/er_tarnished/icon.tex").read_bytes()
    assert len(icon) == 16408 and icon.startswith(b"TEX\0")
    arc = assets(NX / "arc/er/tarnished.arc")
    assert all(any(seg.startswith("tarnished") for seg in name.split("\\")) for name, _ in arc)
    for path in (ITEM["model"], ITEM["offhand_model"], RUINS["model"], RIVERS["model"], RIVERS["offhand_model"]):
        verify_weapon_faces(arc, path)
    for path in (ITEM["model"], ITEM["offhand_model"]):
        model = arc[path, KINDS[".mod"]]
        assert model.startswith(b"MOD\0")
        assert struct.unpack_from("<II", model, 12) == (1959, 3328 * 4)
        maps = material_refs(arc[path, KINDS[".mrl"]])
        assert len(maps) >= 3 and all((key, KINDS[".tex"]) in arc for key in maps)
        dims = [struct.unpack_from("<I", arc[key, KINDS[".tex"]], 8)[0] for key in maps]
        assert {(1024, 2048), (512, 1024)} <= {((d >> 6) & 8191, d >> 19) for d in dims}
    assert arc[ITEM["model"], KINDS[".mod"]] == arc[ITEM["offhand_model"], KINDS[".mod"]]
    ruins_model = arc[RUINS["model"], KINDS[".mod"]]
    assert ruins_model.startswith(b"MOD\0")
    assert struct.unpack_from("<II", ruins_model, 12) == (2208, 3612 * 4)
    ruins_maps = material_refs(arc[RUINS["model"], KINDS[".mrl"]])
    assert len(ruins_maps) >= 3 and all((key, KINDS[".tex"]) in arc for key in ruins_maps)
    ruins_dims = [struct.unpack_from("<I", arc[key, KINDS[".tex"]], 8)[0] for key in ruins_maps]
    assert (1024, 1024) in {((d >> 6) & 8191, d >> 19) for d in ruins_dims}
    rivers_model = arc[RIVERS["model"], KINDS[".mod"]]
    assert rivers_model.startswith(b"MOD\0")
    assert struct.unpack_from("<II", rivers_model, 12) == (3098, 3258 * 4)
    rivers_maps = material_refs(arc[RIVERS["model"], KINDS[".mrl"]])
    assert len(rivers_maps) >= 3 and all((key, KINDS[".tex"]) in arc for key in rivers_maps)

    sheath = arc[RIVERS["offhand_model"], KINDS[".mod"]]
    assert struct.unpack_from("<II", sheath, 12) == (6037, 5188 * 4)
    assert material_refs(arc[RIVERS["offhand_model"], KINDS[".mrl"]]) == rivers_maps
    motion = arc[BANK, KINDS[".lmt"]]
    assert motion[:6] == b"LMT\0C\0"
    count, = struct.unpack_from("<H", motion, 6)
    slots = struct.unpack_from(f"<{count}I", motion, 8)
    frames = [181, 45, 135, 139, 150, 111, 140, 131, 191, 203, 169, 0, 0, 45, 61, 140, 131, 191, 154, 154, 61]
    assert [i for i, offset in enumerate(slots) if offset] == [
        i + body for body in (0, 128) for i, length in enumerate(frames) if length
    ]
    for body in (0, 128):
        for i, length in enumerate(frames):
            if not length:
                continue
            n, ticks, repeat = struct.unpack_from("<3I", motion, slots[body + i] + 4)
            assert n == 21 and ticks == length and repeat == (0 if i < 2 else 0xFFFFFFFF)
        def travel(i):
            return struct.unpack_from("<3f", motion, slots[body + i] + 16)

        assert travel(14) == (0., 0., 0.) and 340 < travel(20)[2] < 365, travel(20)
        x, y, z = travel(1)
        assert x == y == 0 and 351 < z * 60 / (frames[1] - 1) < 353
        # Faster attacks keep the full step and the draw variants use the same root.
        for slot, distance in enumerate((156.16, 159.40, 159.40, 186.07, 314.07, 334.44, 41.51, 37.90, 141.03), 2):
            assert abs(travel(slot)[2] - distance) < .01
        for slot, variant in ((6, DRAW_CUTS), (7, DRAW_DASH), (8, DRAW_CRY), (LIONS_CLAW, DRAW_LIONS_CLAW)):
            assert travel(slot) == travel(variant)
        assert travel(LIONS_CLAW)[2] > 350.

    ruins_motion = arc[RUINS_BANK, KINDS[".lmt"]]
    assert ruins_motion[:6] == b"LMT\0C\0"
    rcount, = struct.unpack_from("<H", ruins_motion, 6)
    rslots = struct.unpack_from(f"<{rcount}I", ruins_motion, 8)
    rframes = [181, 45, 123, 124, 139, 126, 111, 124, 161, 171, 45, 61, 111, 124, 161, 154, 154, 61]
    assert [i for i, offset in enumerate(rslots) if offset] == [
        i + body for body in (0, 128) for i, length in enumerate(rframes) if length
    ]
    for body in (0, 128):
        for i, length in enumerate(rframes):
            n, ticks, repeat = struct.unpack_from("<3I", ruins_motion, rslots[body + i] + 4)
            assert n == 21 and ticks == length and repeat == (0 if i < 2 else 0xFFFFFFFF)
        def rtravel(i):
            return struct.unpack_from("<3f", ruins_motion, rslots[body + i] + 16)

        assert rtravel(11) == (0., 0., 0.) and 340 < rtravel(17)[2] < 365, rtravel(17)
        x, y, z = rtravel(1)
        assert x == y == 0 and 351 < z * 60 / (rframes[1] - 1) < 353
        for slot, variant in (
            (6, RUINS_DRAW_POKE), (7, RUINS_DRAW_DASH),
            (8, RUINS_DRAW_WAVE), (RUINS_LIONS_CLAW, RUINS_DRAW_LIONS_CLAW),
        ):
            assert rtravel(slot) == rtravel(variant)
        assert rtravel(RUINS_LIONS_CLAW)[2] > 350.

    rivers_motion = arc[RIVERS_BANK, KINDS[".lmt"]]
    assert rivers_motion[:6] == b"LMT\0C\0"
    bcount, = struct.unpack_from("<H", rivers_motion, 6)
    bslots = struct.unpack_from(f"<{bcount}I", rivers_motion, 8)
    assert [i for i, offset in enumerate(bslots) if offset] == [
        i + body for body in (0, 128) for i in range(20)
    ]
    for body in (0, 128):
        for i in range(20):
            n, ticks, repeat = struct.unpack_from("<3I", rivers_motion, bslots[body + i] + 4)
            assert n == 21 and ticks > 0 and repeat == (0 if i < 2 else 0xFFFFFFFF)
        # 1.0x speed: Lion's Claw is unaccelerated (> 154 frames from 1.25x colossal swords).
        lc_ticks = struct.unpack_from("<I", rivers_motion, bslots[body + RIVERS_LIONS_CLAW] + 8)[0]
        assert lc_ticks > 180, lc_ticks
        def btravel(i):
            return struct.unpack_from("<3f", rivers_motion, bslots[body + i] + 16)
        assert btravel(13) == (0., 0., 0.) and 375 < btravel(19)[2] < 400, btravel(19)
        for slot in (13, 19):
            assert struct.unpack_from("<I", rivers_motion, bslots[body + slot] + 8)[0] == 61
        x, y, z = btravel(1)
        assert struct.unpack_from("<I", rivers_motion, bslots[body + 1] + 8)[0] == 41
        assert x == y == 0 and 386 < z * 60 / 40 < 388
        for slot, variant in (
            (6, RIVERS_DRAW_POKE), (7, RIVERS_DRAW_DASH),
            (8, RIVERS_DRAW_CORPSE), (RIVERS_LIONS_CLAW, RIVERS_DRAW_LIONS_CLAW),
        ):
            assert btravel(slot) == btravel(variant)
        assert btravel(RIVERS_LIONS_CLAW)[2] > 350.

    shapes = arc[SHAPE, KINDS[".hts"]]
    groups = [struct.unpack_from("<II", shapes, 16 + 8 * i) for i in range(5)]
    assert [n for n, _ in groups] == [9, 9, 18, 1, 1]
    for (n, offset), joints in zip(groups, [[12]*9, [8]*9, [12]*9+[8]*9, [0], [0]]):
        assert [struct.unpack_from("<H", shapes, offset + 48*i)[0] for i in range(n)] == joints
    for group, expected in ((3, PULL_RADIUS), (4, SHOCK_RADIUS)):
        radius, = struct.unpack_from("<f", shapes, groups[group][1] + 12)
        assert abs(radius - expected) < .001

    ruins_shapes = arc[RUINS_SHAPE, KINDS[".hts"]]
    rgroups = [struct.unpack_from("<II", ruins_shapes, 16 + 8 * i) for i in range(3)]
    assert [n for n, _ in rgroups] == [9, 1, 1]
    for (n, offset), joints in zip(rgroups, [[12]*9, [0], [0]]):
        assert [struct.unpack_from("<H", ruins_shapes, offset + 48*i)[0] for i in range(n)] == joints
    for group, expected in ((1, RUINS_HEAVY_WAVE_RADIUS), (2, RUINS_SKILL_WAVE_RADIUS)):
        radius, = struct.unpack_from("<f", ruins_shapes, rgroups[group][1] + 12)
        assert abs(radius - expected) < .001

    rivers_shapes = arc[RIVERS_SHAPE, KINDS[".hts"]]
    bgroups = [struct.unpack_from("<II", rivers_shapes, 16 + 8 * i) for i in range(2)]
    assert [n for n, _ in bgroups] == [9, 1]
    for (n, offset), joints in zip(bgroups, [[12]*9, [0]]):
        assert [struct.unpack_from("<H", rivers_shapes, offset + 48*i)[0] for i in range(n)] == joints
    arc_radius, = struct.unpack_from("<f", rivers_shapes, bgroups[1][1] + 12)
    assert abs(arc_radius - BLOOD_ARC_RADIUS) < .001

    verify_fx_assets(arc)

    def check_sound_bank(bank_path, expected_waves, expected_cues):
        requests = sound_requests(arc[bank_path, KINDS[".srqr"]])
        assert set(requests) == expected_cues
        bank = arc[bank_path, KINDS[".sbkr"]]
        waves = list(sound_refs(bank))
        assert len(waves) == len(expected_waves)
        for i, (cue, (media, rate)) in enumerate(zip(sorted(requests), expected_waves, strict=True)):
            name, params = waves[i]
            assert name == rf"sound\se\pl\tarnished\{media}"
            assert params[75:78] == bytes([60]*3) and params[16:18] == bytes(2)
            assert struct.unpack_from("<H", requests[cue], 30)[0] == cue
            assert struct.unpack_from("<II", bank, 20 + 12 * i) == (cue | (1 << 17), i)
            assert struct.unpack_from("<I", arc[name, KINDS[".adpcm"]], 100)[0] == rate

    check_sound_bank(SOUND, CS_MAIN, set(range(19)) - {4})
    check_sound_bank(RUINS_SOUND, RUINS_CS_MAIN, set(range(20)))
    check_sound_bank(RIVERS_SOUND, RIVERS_CS_MAIN, set(range(21)))
    assert (r"sound\se\pl\tarnished\556509778", KINDS[".adpcm"]) not in arc
    assert sum(k == KINDS[".adpcm"] for _, k in arc) == len(
        {m for m, _ in (*CS_MAIN, *RUINS_CS_MAIN, *RIVERS_CS_MAIN)}
    )
    print("Verified Starscourge, Ruins & Rivers meshes, HTS groups, 38+36+40 LMT slots, 105 GU effect layers and cs_main waves")
    return arc


def load(elf, order, *, extra=(), equipment=None):
    g = boot(elf, character_save({}, equipment=ITEM["id"] if equipment is None else equipment), ())
    if extra:
        manifest = dict(CATALOG, equipments=[ITEM, RUINS, RIVERS, *extra])
        g.romfs["app:/nativeNX/table/equipment/weapon/w100/tarnished.json"] = json.dumps(manifest).encode()
    callbacks = {}
    for path in order:
        if path == PLUGIN and order[0] == PROVIDER:
            api = api_for(g, b"mhgu::WeaponRegistryV9", b"WPN9")
            assert not g.run(g.get(api + 24), 40000)  # SDK only.
            assert not g.run(g.get(api + 24), 40001)  # SDK only.
            assert not g.run(g.get(api + 24), 40002)  # SDK only.
            for name, magic in (("WeaponRegistryV9", b"WPN9"), ("WeaponPartMotion", b"WPMT"),
                                ("WeaponOffhandTemplate", b"WOFT"),
                                ("StylePlaybackV1", b"SPB1"),
                                ("StyleRulesV4", b"SRL4"),
                                ("StyleMonsterState", b"SMST")):
                addr = g.get(api_for(g, b"mhgu::" + name.encode(), magic))
                g.cpu.hook_add(UC_HOOK_CODE, lambda cpu, *_, key=name: callbacks.setdefault(
                    key, []).append(cpu.reg_read(arm.UC_ARM_REG_R1)), begin=addr, end=addr)
            def capture(_, hooks):
                for key, fn in hooks.items():
                    callbacks.setdefault(key, []).append(fn)

            hits_api.capture(g, capture)
        exports = g.load(path, PROVIDER_BASE if path == PROVIDER else 0x9200000)
        for event in ("forge_onLoad", "forge_onInit"):
            g.run(exports[event], MANAGER)
    assert not any("failed" in msg.lower() for _, msg in g.logs), g.logs
    select_character(g, 0)
    api = api_for(g, b"mhgu::WeaponRegistryV9", b"WPN9")
    for weapon in (ITEM, RUINS, RIVERS):
        ident = weapon["id"]
        base = g.run(g.get(api + 24), ident)
        assert base and g.half(base + 2) == 100, (ident, base, g.logs)
        assert g.string(g.run(g.get(api + 32), ident, 0)) == weapon["model"]
        for i, level in enumerate(weapon["levels"]):
            row = g.run(g.get(api + 28), ident, i)
            assert struct.unpack("<3hBb3Bx", g.cpu.mem_read(row, 12)) == (
                level["attack"], 0, 0, 0, 0, level["slots"], level["sharpness_type"], level["sharpness_level"])
        assert not g.run(g.get(api + 28), ident, 8)
    assert all(len(values) == 1 for values in callbacks.values())
    return g, {k: v[0] for k, v in callbacks.items()}


def bind_skeleton(g, actor):
    g.put(actor + 1172, g.alloc(160))
    g.put(actor + 1176, g.alloc(256))
    g.run(0x887958, actor + 4048)  # GU's embedded particle parent, returned by 6BE88.


def setup_hunt(g, arc, callbacks, *, equipment=None):
    desc = callbacks["WeaponRegistryV9"]
    expected_actions = 0xffc | (1 << RUINS_LIONS_CLAW) | (1 << RIVERS_LIONS_CLAW) | (1 << LIONS_CLAW)
    assert (g.get(desc), g.get(desc + 4), g.get(desc + 28)) == (100, 0x10064, expected_actions)
    controls = g.get(desc + 20)
    assert bytes(g.cpu.mem_read(g.get(controls + 8), 4)) == b"ELDR"
    manager, actor, vt = (g.alloc(n) for n in (40032, 14000, 2224))
    g.put(0x1885B58, manager)
    g.put(manager + 28, actor)
    g.cpu.mem_write(vt, bytes(g.cpu.mem_read(0x1749A88, 2224)))
    g.put(actor, vt)
    bind_skeleton(g, actor)
    g.put(actor + 240, g.alloc(128))
    g.put(actor + 5060, manager + 124)
    g.put(actor + 5068, 1)
    g.put(actor + 5078, 100)
    g.put(actor + 5104, 1)
    g.put(actor + 10068, 3)
    g.cpu.mem_write(actor + 5088, struct.pack("<ff", 900., 900.))
    g.stub(0x65FA04, lambda *_: 0x800)
    set_action = setup_controller(g, actor)
    # Draw entries must update GU's actual drawn bit before a follow-up R.
    g.cpu.hook_del(g.traps.pop(0x2A2560))
    for addr in (0x3F8398, 0x2A8B34, 0x27D5C4, 0x3A5ED0, 0x5584A0, 0x27FE18,
                 0x27DB78, 0x887648, 0x887660, 0x2864D4, 0x2864E0):
        g.stub(addr, lambda *_: 0)
    idle = g.alloc(4)
    g.put(vt + 792, idle)
    g.stub(idle, lambda *_: 0)
    g.put(0x188C670, g.alloc(27704))
    clock = g.alloc(128)
    g.put(0x2126764, clock)
    g.cpu.mem_write(clock + 104, struct.pack("<f", 2.))
    events = dict(hits=[], tags=[], sounds=[], costs=[], fx=[], world=[], poses=[], anchors=[], stopped=[], changes=[], paths=[], owners=[])

    def change(_, group, slot, flags):
        events["changes"].append((group, slot, flags))
        set_action(group, slot)
        return 1

    def cost(owner, *_):
        value, = struct.unpack("<f", struct.pack("<I", g.cpu.reg_read(arm.UC_ARM_REG_S0)))
        events["costs"].append((owner, value))

    def motion(owner, _, request, __):
        g.cpu.mem_write(owner + 1204, struct.pack("<HH", request & 0xffff, 0))
        g.cpu.mem_write(owner + 1280, struct.pack("<If", g.cpu.reg_read(arm.UC_ARM_REG_S1), 300.))
        return 1

    g.cpu.hook_del(g.traps.pop(0x53A06C))
    g.stub(0x53A06C, motion)
    g.stub(0x2A5EBC, cost)
    g.stub(g.originals[CHANGE_ACTION], change)
    g.stub(0x2B6E94, lambda *_: set_action(1, 0))
    g.stub(0x2B6E5C, lambda *_: set_action(1, 0))
    g.stub(0x13EFD7C, lambda dst, size, *_: g.cpu.mem_write(dst, bytes(size)))
    g.stub(g.originals[INIT_HUNTER], lambda *_: 7)
    set_action(1, 0)
    # Parse both HTS archives through GU and bind their native shape group getters.
    for addr in (0x7AF37C, 0x7AF3A0):
        g.stub(addr, g.alloc)
    shapes = {}
    for shape_name in (SHAPE, RUINS_SHAPE, RIVERS_SHAPE):
        data = arc[shape_name, KINDS[".hts"]]
        shape_obj, raw, svt, getter = (g.alloc(n) for n in (112, len(data), 72, 4))
        g.stub(getter, lambda obj, index, *_: g.get(g.get(obj + 104) + 4 * index))
        g.cpu.mem_write(raw, data)
        g.put(shape_obj, svt)
        g.put(svt + 68, getter)
        g.put(shape_obj + 80, 1)
        g.put(shape_obj + 100, raw)
        assert g.run(0x16A1D8, shape_obj) == 1
        shapes[shape_name] = shape_obj
    loader, vt, load_file, release = (g.alloc(n) for n in (128, 64, 4, 4))
    g.put(loader, vt)
    g.put(vt + 48, load_file)
    g.put(vt + 60, release)
    g.stub(release, lambda *_: 0)
    g.put(0x2126A64, loader)

    def resource(_, kind, path, flags):
        name = g.string(path)
        events["paths"].append(name)
        if kind == 0x1857810:
            assert name in shapes, name
            return shapes[name]
        obj = g.alloc(228)
        g.put(obj + 80, 1)
        if kind == 0x2124DF0:
            assert name == CATALOG["archive"]
        elif kind == 0x2125210:
            data = arc[name, KINDS[".lmt"]]
            count, = struct.unpack_from("<H", data, 6)
            header = g.alloc(8 + 4 * count)
            g.cpu.mem_write(header, data[:8 + 4 * count])
            g.put(obj + 100, header)
        elif kind == 0x2125BEC:
            data = arc[name, KINDS[".srqr"]]
            count, = struct.unpack_from("<I", data, 8)
            rows = g.alloc(132 * count)
            g.cpu.mem_write(rows, data[52:52 + 132 * count])
            g.put(obj + 104, count)
            g.put(obj + 108, rows)
        else:
            assert kind == 0x1889FDC and name in (PEL, RUINS_PEL, RIVERS_PEL), (kind, name)
        return obj

    g.stub(load_file, resource)
    g.put(0x1896F5C, g.alloc(512))
    is_ruins = equipment == RUINS["id"]
    is_rivers = equipment == RIVERS["id"]

    def play_sound(_, group, bank, cue):
        if not is_ruins and not is_rivers:
            assert cue != 4100, "unexpected sword return sound"
        events["sounds"].append(cue)
        return 1

    g.stub(0x4EEAA4, play_sound)
    def emit(_, unit, *_args):
        events["fx"].append(g.get(g.cpu.reg_read(arm.UC_ARM_REG_SP)))
        if g.get(unit + 140) == 2:
            events["anchors"].append((g.get(unit + 320), g.half(unit + 194)))
        else:
            assert g.get(unit + 140) == 1
            events["world"].append(struct.unpack("<3f", g.cpu.mem_read(unit + 304, 12)))
            angles = struct.unpack("<3f", g.cpu.mem_read(unit + 160, 12))
            events["poses"].append((events["fx"][-1], angles, g.cpu.mem_read(unit + 199, 1)[0]))
            if is_rivers and events["fx"][-1] >= 11:
                yaw, = struct.unpack("<f", g.cpu.mem_read(unit + 164, 4))
                assert yaw == g.half(actor + 4076) * 360 / 65536
        return 1

    handle = g.alloc(8)
    g.put(0x188A0D4, g.alloc(128))
    g.put(0x2126F48, g.alloc(128))
    g.stub(0x3268D8, lambda *_: handle)
    g.stub(0x3288C4, g.alloc)
    g.stub(0x328900, lambda *_: 0)
    g.stub(0x3267D0, emit)
    g.stub(0x326C78, lambda *_: 0)
    g.stub(0x32A400, lambda unit, *_: events["stopped"].append(unit))

    def strike(cpu, *_):
        who, ptr, hts, policy = [cpu.reg_read(reg) for reg in (
            arm.UC_ARM_REG_R0, arm.UC_ARM_REG_R1, arm.UC_ARM_REG_R2, arm.UC_ARM_REG_R3)]
        delay, duration, power = struct.unpack("<ffH", g.cpu.mem_read(ptr, 10))
        assert hts in shapes.values() and delay == 0.
        events["owners"].append(who)
        group, tag, targeted = hits_api.group_tag(g, policy)
        assert not targeted and g.get(policy) == hits_api.NATIVE
        events["hits"].append((group, power, duration))
        events["tags"].append((group, tag))

    g.gravity_hits = {}
    g.world_strikes = []

    def fixed(cpu, *_):
        who = cpu.reg_read(arm.UC_ARM_REG_R0)
        contact = cpu.reg_read(arm.UC_ARM_REG_R1)
        policy = cpu.reg_read(arm.UC_ARM_REG_R2)
        power_ptr = cpu.reg_read(arm.UC_ARM_REG_R3)
        group, tag, targeted = hits_api.group_tag(g, policy)
        assert not targeted and group in (1, 2, 3, 4)
        if power_ptr:
            motion, _ = struct.unpack("<HB", g.cpu.mem_read(power_ptr, 3))
            assert g.get(policy) == hits_api.BEST_CUT
            g.world_strikes.append((who, contact, group, tag, motion))
        else:
            g.gravity_hits[who, group] = contact
            assert g.get(policy) == (hits_api.BEST_STUN if group in (1, 2, 4) else hits_api.NATIVE)

    record = g.get(hits_api.service(g) + 12)
    g.cpu.hook_add(UC_HOOK_CODE, fixed, begin=record, end=record)
    submit = hits_api.strike(g)
    g.cpu.hook_add(UC_HOOK_CODE, strike, begin=submit, end=submit)
    serial = itertools.count(1)
    g.stub(0x16B920, lambda *_: next(serial))
    g.stub(0x13EFDC4, lambda dst, size, *_: g.cpu.mem_write(dst, bytes(size)))
    for offset in (12320, 12504):
        g.run(0x1687A8, actor + offset)
    expected_paths = (
        {CATALOG["archive"], RIVERS_SHAPE, RIVERS_BANK, RIVERS_SOUND, RIVERS_PEL} if is_rivers else
        {CATALOG["archive"], RUINS_SHAPE, RUINS_BANK, RUINS_SOUND, RUINS_PEL} if is_ruins else
        {CATALOG["archive"], SHAPE, BANK, SOUND, PEL}
    )
    common = (
        {0: 5001, 1: 5004, 12: 5002, 13: 5003, 19: 5009} if is_rivers else
        {0: 5001, 1: 5004, 10: 5002, 11: 5003, 17: 5009} if is_ruins else
        {0: 5001, 1: 5004, 13: 5002, 14: 5003, 20: 5009}
    )
    slot_list = (
        tuple(range(20)) if is_rivers else
        tuple(range(18)) if is_ruins else
        (*range(11), *range(13, 21))
    )
    for female in (1, 0):
        g.cpu.mem_write(g.get(actor + 5060) + 1240, bytes([female]))
        assert g.run(g.hooks[INIT_HUNTER], actor) == 7
        assert set(events["paths"]) == expected_paths, (events, g.logs)
        for slot in slot_list:
            request = common.get(slot, 0x10000 | slot)
            packed = g.run(ENCODE, actor, request)
            assert packed < 0xFFFF and packed & 255 == slot + 128 * female, (slot, packed)
            assert g.run(DECODE, actor, packed) == request
    assert len(events["paths"]) == 5
    set_attack(g, actor, 100)
    return actor, NativePad(g, actor), set_action, events


def verify_sheathe(elf, arc):
    for weapon, still, walking in ((ITEM, 14, 20), (RUINS, 11, 17), (RIVERS, 13, 19)):
        g, callbacks = load(elf, (PROVIDER, PLUGIN), equipment=weapon["id"])
        actor, pad, set_action, _ = setup_hunt(g, arc, callbacks, equipment=weapon["id"])
        for action, request, slot in ((2, 5003, still), (3, 5009, walking)):
            g.put(actor + 10057, 1)
            set_action(1, action)
            g.run(0x2CBFCC, actor, until=0x281998)
            assert g.cpu.reg_read(arm.UC_ARM_REG_R1) == request
            assert not g.get(actor + 10057) & 1
            packed = g.run(ENCODE, actor, request)
            assert packed & 255 == slot and g.run(DECODE, actor, packed) == request
            # The native dispatcher waits until the final sample has stopped.
            for previous in (58., 60.):
                g.cpu.mem_write(actor + 1204, struct.pack("<HB", packed, 2))
                g.cpu.mem_write(actor + 1276, struct.pack("<3f", previous, 60., 60.))
                pad.poll(0, elapsed=2.)
                pad.dispatch()
                assert bool(g.cpu.mem_read(actor + 1206, 1)[0] & 4) == (previous == 60.)
    print("Verified GU stationary and moving sheathe dispatch for all three weapons")


def verify_stamina_recovery(elf, arc):
    for weapon, moves in (
        (ITEM, ((8,150,152), (9,120,182), (LIONS_CLAW,150,116))),
        (RUINS, ((8,150,138), (RUINS_LIONS_CLAW,150,118))),
        (RIVERS, ((8,90,104), (9,110,100), (10,80,104), (RIVERS_LIONS_CLAW,150,155))),
    ):
        g, callbacks = load(elf, (PROVIDER, PLUGIN), equipment=weapon["id"])
        actor, pad, set_action, events = setup_hunt(g, arc, callbacks, equipment=weapon["id"])
        g.stub(0x2B99D4, lambda *_: 0)  # Skip GU's unrelated damage animation dispatcher.

        def tick(frame):
            g.cpu.mem_write(actor + 1280, struct.pack("<ff", frame, 300.))
            pad.poll(0, elapsed=dt)
            pad.dispatch()

        def recover():
            # GU's natural recovery block, including the countdown at +10092.
            g.cpu.reg_write(arm.UC_ARM_REG_R4, actor)
            g.cpu.reg_write(arm.UC_ARM_REG_R7, actor + 9478)
            g.cpu.reg_write(arm.UC_ARM_REG_R8, actor + 10057)
            g.run(0x29DBDC, until=0x29DE64)
            return struct.unpack("<f", g.cpu.mem_read(actor + 5088, 4))[0]

        for dt in (1, 2):
            for slot, cost, end in moves:
                set_action(1, 0)
                tick(0)
                events["costs"].clear()
                g.put(actor + 10057, 1)
                g.put(actor + 10092, 0)
                g.cpu.mem_write(actor + 5088, struct.pack("<ff", 600., 900.))
                set_action(16, 0x8000 + slot)
                g.run(WEAPON_DISPATCH, actor)
                # The fixture records GU's cost request. Check the reserve after paying it.
                reserve = 600. - cost
                g.cpu.mem_write(actor + 5088, struct.pack("<f", reserve))
                for frame in (0, 0, dt, 20, 40, end - 2, end - 1):
                    tick(frame)
                    assert recover() == reserve, (weapon["name"], slot, frame, dt)
                assert events["costs"] == [(actor, -cost)]
                tick(end)
                assert g.half(actor + 9478) == 1
                for _ in range(4):
                    restored = recover()
                assert restored > reserve, (weapon["name"], slot, dt, restored)

            # A free attack must allow recovery even while it is still playing.
            set_action(16, 0x8002)
            g.run(WEAPON_DISPATCH, actor)
            tick(10)
            assert recover() > restored

            # An interruption stops refreshing GU's timer even before recovery.
            set_action(16, 0x8008)
            g.run(WEAPON_DISPATCH, actor)
            tick(12)
            before = recover()
            set_action(64, 0)
            for _ in range(4):
                tick(0)
                after = recover()
            assert after > before
    print("Verified passive stamina recovery and single costs for all nine paid moves at 30/60 Hz")


def verify_combat(g, arc, callbacks):
    actor, pad, set_action, events = setup_hunt(g, arc, callbacks)
    verify_sockets(g, actor, callbacks, arc)
    print("Verified the weapon trait, both motion variants and wrist sockets against HTS")
    hits, sounds, costs = events["hits"], events["sounds"], events["costs"]

    def current():
        return g.half(actor + 9478), g.half(actor + 9482)

    def tick(frame, buttons=0, strength=0, *, elapsed=2., stick=0):
        g.cpu.mem_write(actor + 1280, struct.pack("<ff", frame, 300.))
        pad.poll(buttons, strength=strength, elapsed=elapsed, stick=stick)
        pad.dispatch()
        return current()

    def start(slot, previous=None, blend=None, variant=None):
        assert current() == (16, 0x8000 + slot), (slot, current(), events)
        if previous is not None:
            request = 5001 if previous == 0 else 0x10000 | previous
            packed = g.run(ENCODE, actor, request)
            g.cpu.mem_write(actor + 1204, struct.pack("<H", packed))
        g.run(WEAPON_DISPATCH, actor)
        assert g.half(actor + 1204) == (slot if variant is None else variant)
        assert current() == (16, 0x8000 + slot)
        if blend is not None:
            actual, = struct.unpack("<f", g.cpu.mem_read(actor + 4340, 4))
            assert actual == blend, (previous, slot, actual, blend)

    def reset(drawn=True, stamina=900.):
        set_action(1, 0)
        g.put(actor + 10057, int(drawn))
        g.put(actor + SUPER_ARMOR, 0)
        g.put(actor + 10296, 0)
        g.cpu.mem_write(actor + 5088, struct.pack("<f", stamina))
        tick(0)
        for key in ("changes", "costs", "hits", "sounds", "fx", "world", "anchors", "stopped", "owners"):
            events[key].clear()
        for offset in (12320, 12504):
            g.run(0x1687A8, actor + offset)

    reset(False)
    assert tick(0, A) == (1, 0)
    assert tick(0, R) == (1, 0)
    assert tick(0, X) == (1, 1)
    reset(False)
    tick(0, X | A)
    start(6, variant=DRAW_CUTS)
    tick(34)
    tick(48)
    assert hits == [(0, 24, 4.), (1, 24, 5.)]
    reset(False)
    tick(0, X, 96)
    start(7, variant=DRAW_DASH)
    assert events["changes"][-1][2] & 0x80
    for frame in (34, 35, 38, 42):
        tick(frame)
    assert hits == [(0, 31, 8.), (1, 39, 8.)], hits
    reset()
    tick(0, X)
    start(2, previous=0, blend=3)
    for frame in (32, 34, 34, 38, 40, 43):
        tick(frame)
    assert hits == [(1, 16, 4.), (0, 18, 3.)], events
    assert sounds[0] == 4098 and {sounds[1], sounds[3]} == {4096, 4097}
    assert sounds[2] == sounds[5] == 4099 and sounds[1] == sounds[4] and len(sounds) == 6
    assert tick(56, X) == (16, 0x8002)
    assert tick(65) == (16, 0x8002)
    tick(66)
    start(3, previous=2, blend=5)
    tick(40)
    tick(62, X)
    start(4, previous=3, blend=5)
    tick(51)
    tick(54)
    assert hits[2:] == [(0, 19, 6.), (1, 19, 5.), (1, 34, 9.), (0, 34, 6.)], hits
    tick(59)
    assert sounds[-1] == 4099  # Landing still plays.
    before = len(sounds)
    assert tick(98, X) == (16, 0x8004)
    tick(106)
    assert tick(107) == (1, 0)
    assert len(sounds) == before  # No return cue during recovery or on the last tick.
    reset()
    tick(0, A)
    start(10, previous=0, blend=0)
    assert tick(3) == (16, 0x8005)
    start(5, previous=10, blend=8)
    tick(25)
    tick(25)
    tick(29)
    assert hits == [(0, 60, 6.)] and sounds[1:] == [4111, 4099], events
    tick(56, X)
    assert tick(58) == (16, 0x8005)
    tick(59)
    start(4, previous=5, blend=13)
    tick(98, X | A)
    start(6)
    tick(34)
    tick(48)
    assert hits[-2:] == [(0, 24, 4.), (1, 24, 5.)], hits
    tick(83, X)
    start(7)
    tick(78, B)
    assert current() == (1, 6)
    reset()
    tick(0, X | A)
    start(6)
    tick(38)
    assert not hits
    tick(83, Y)
    assert current() == (1, 2)
    reset()
    assert tick(0, ZL | X) == (1, 0)
    for gesture, menu in ((ZL | A, 0), (0, 1)):
        reset()
        tick(0, X)
        start(2)
        tick(34)
        tick(58, X)
        g.put(actor + 10096, menu)  # GU commits the item selector to bit 0.
        tick(64, gesture)
        g.put(actor + 10096, 0)
        assert tick(66) == (16, 0x8002), (gesture, menu, current())
    reset(stamina=149.)
    assert tick(0, R) == (1, 0) and not costs
    reset()
    tick(0, R)
    start(8, previous=0, blend=3)
    assert costs == [(actor, -150.)], costs
    for frame in (34, 35, 37, 66, 69, 72, 72, 78, 99, 112):
        assert tick(frame, R) == (16, 0x8008)
    assert not hits
    check_gravity_hit(g, actor, 3, 15)
    verify_cry(sounds)
    assert events["fx"] == list(range(3, 12)) + [0, 1, 2] * 2, events
    assert events["world"] == [(0., 1., 0.)] * 9
    tick(114)
    tick(115, R)
    start(9, previous=8, blend=3)
    assert costs[-1] == (actor, -120.)
    assert sounds[8:] == [4102]
    for frame in (0, 23, 53, 54, 58):
        tick(frame)
    assert not hits and (actor, 4) not in g.gravity_hits
    assert len(events["world"]) == 9 and len(sounds[8:]) == 5
    tick(59)
    assert hits == [(0, 43, 7.), (1, 43, 7.)], hits
    tick(61)
    assert len(sounds[8:]) == 5
    tick(62)
    assert len(sounds[8:]) == 9
    tick(63)
    assert (actor, 4) not in g.gravity_hits and len(events["world"]) == 9
    tick(64)
    pulse = check_gravity_hit(g, actor, 4, 60)
    assert events["fx"][-7:] == list(range(12, 19))
    for frame in (64, 67, 68):
        tick(frame)
    assert check_gravity_hit(g, actor, 4, 60) == pulse
    assert len(hits) == 2 and len(events["world"]) == 16
    assert events["fx"][-13:] == [0, 1, 2] * 2 + list(range(12, 19))
    assert events["world"][-7:] == [(0., 1., 0.)] * 7
    ids = [cue - 4096 for cue in sounds[8:]]
    assert len(ids) == 9 and ids[0] == 6 and ids[4] == 12, ids
    assert sorted(ids[1:4]) in ([0, 2, 7], [1, 2, 7])
    assert sorted(ids[5:]) in ([3, 7, i, 11] for i in range(8, 11))
    reset(False)
    tick(0, R | X | A)
    start(8, blend=10, variant=DRAW_CRY)
    tick(37)
    assert not events["anchors"]
    tick(72)
    assert events["anchors"] == [(actor + 4048, joint) for joint in (12, 12, 12, 8, 8, 8)]
    tick(88, X)
    tick(99)
    start(4)
    reset(False)
    tick(0, R | X | A)
    start(8, variant=DRAW_CRY)
    assert g.cpu.mem_read(actor + 10057, 1)[0] & 1
    tick(72)
    tick(98, R)
    tick(99)
    start(9, previous=DRAW_CRY, blend=3)
    for when, blend in ((118, 3), (121, 6), (138, 9)):
        reset()
        tick(0, R)
        start(8)
        tick(99)
        tick(when, R)
        start(9, previous=8, blend=blend)
    reset()
    tick(0, R)
    start(8)
    tick(72)
    assert len(events["fx"]) == 15
    g.stub(0x2B99D4, lambda *_: 0)  # Native damage reaction owns the next tick.
    set_action(64, 0)
    assert tick(74, R) == (64, 0) and not g.cpu.mem_read(actor + 12325, 1)[0]
    assert len(events["stopped"]) == 15
    reset()
    tick(0, X)
    start(2)
    tick(58, A)
    pause_and_resume(g, actor)
    tick(66)
    assert current() == (1, 0)
    print("Verified draw, all branch families, native roll/sheathe, press edges, hit windows, FX and interruption")
    verify_recovery(g, actor, tick, start, reset, set_action, sounds)
    verify_super_armor(g, actor, tick, start, reset, set_action)
    verify_charge(tick, start, reset, events)
    verify_opening_guard(g, actor, tick, start, reset, events)
    verify_turns(g, actor, tick, start, reset)
    verify_gravity(g, actor, callbacks["observe_hurt"], tick, start, reset, events)
    verify_contacts(g, actor, callbacks, tick, start, reset)


def verify_recovery(g, actor, tick, start, reset, set_action, sounds):
    windows = [(66, 106, 6), (62, 90, 4), (98, 107, 4), (59, 72, 3), (83, 101, 4),
               (78, 96, 5), (99, 152, 8), (128, 182, 9), (107, 131, 3)]
    for slot, (chain, recover, sound_count) in enumerate(windows, start=2):
        active = (16, 0x8000 + slot)
        for early in (16, 17):
            reset()
            if slot == 10:
                tick(0, A)
            else:
                set_action(*active)
            g.put(actor + SUPER_ARMOR, 0)
            start(slot)
            check_super_armor(g, actor, 4)
            assert tick(chain - early, B) == active
            g.put(actor + SUPER_ARMOR, 0)
            assert tick(chain - 1) == active
            check_super_armor(g, actor, 4)
            if early == 16:
                g.put(actor + SUPER_ARMOR, 0)
                assert tick(chain) == (1, 6), slot
            else:
                assert tick(chain) == active
                g.put(actor + SUPER_ARMOR, 0)
                assert tick(recover - 1) == active
                check_super_armor(g, actor, 4)
                g.put(actor + SUPER_ARMOR, 0)
                assert tick(recover) == (1, 0), slot
                assert len(sounds) == sound_count, (slot, sounds)
            check_super_armor(g, actor, 0)
    print("Verified the 16-frame buffer, earliest roll, retained sounds and return to idle for all nine attacks")


def verify_super_armor(g, actor, tick, start, reset, set_action):
    timer = actor + SUPER_ARMOR
    for delta in (1, 2):
        reset(False)
        g.put(timer, 0)
        assert tick(0, X) == (1, 1)
        check_super_armor(g, actor, 0)
        reset(False)
        tick(0, R | X | A, elapsed=delta)
        check_super_armor(g, actor, 4)  # Already active on acceptance.
        start(8, variant=DRAW_CRY)
        g.cpu.mem_write(timer, struct.pack("<f", 18.))
        tick(0, elapsed=delta)
        check_super_armor(g, actor, 18)  # A longer existing effect wins.
        g.put(timer, 0)
        tick(72, elapsed=delta)
        check_super_armor(g, actor, 4)
        set_action(64, 0)
        for remaining in range(4 - delta, -1, -delta):
            g.cpu.reg_write(arm.UC_ARM_REG_S0, 0x3f800000)
            g.run(0x53AA84, actor, timer)
            tick(74, elapsed=delta)
            check_super_armor(g, actor, remaining)
    print("Verified native super armor, longer effects, interruption and expiry at 30/60 Hz")


def verify_charge(tick, start, reset, events):
    for release in (1, 16, 35):
        reset()
        tick(0, A)
        start(10, previous=0, blend=0)
        tick(release - 1, A)
        assert tick(release) == (16, 0x8005)
        assert not events["hits"] and not events["sounds"]
        start(5, previous=10, blend=max(4, 11 - release))
        tick(24, A)
        assert events["hits"] == [(0, 60, 7.)]
    for held in (0, A):
        reset()
        tick(0, A)
        start(10)
        for frame in (12, 30, 35):
            assert tick(frame, A) == (16, 0x800A)
        assert not events["hits"] and not events["sounds"]
        for frame in (36, 64, 66, 69):
            assert tick(frame, held) == (16, 0x800A)
        assert not events["hits"]
        for frame in (70, 70, 74, 75):
            tick(frame, held)
        assert events["hits"] == [(0, 79, 7.)] and not events["costs"]
        assert events["sounds"][0] in (4096, 4097) and events["sounds"][1:] == [4098, 4099]
        tick(96, X)
        tick(107)
        start(4)
    for source, chain in ((2, 66), (3, 62), (7, 78)):
        reset()
        if source == 7:
            tick(0, X | A)
            start(6)
            tick(60)
            tick(83, X)
        else:
            tick(0, X)
            if source == 3:
                start(2)
                tick(58)
                tick(66, X)
        start(source)
        tick(chain - 12, A)
        tick(chain, A)
        start(10)
        tick(37, A)
        tick(72)
        assert events["hits"] == [(0, 79, 5.)]
    print("Verified tap, release before full charge, automatic charged hit, original cues and all A entries")


def verify_opening_guard(g, actor, tick, start, reset, events):
    from verify_hunter_party import replace

    block, settle = 0x2F2BA0, 0x2F0670
    for address in (block, settle):
        replace(g, g.originals[address], lambda *_: 0)
    damage, special = g.alloc(4), g.alloc(4)
    skills = set()
    replace(g, 0x2864C4, lambda owner, skill, *_: int(skill in skills))

    def probe(angle=0, flags=0):
        g.cpu.mem_write(actor + 12820, struct.pack("<H2xH", flags, angle))
        return g.run(g.hooks[block], actor, angle)

    g.cpu.mem_write(actor + 12820, bytes(12))
    for drawn, button, blend in ((True, R, 3), (False, R | X | A, 10)):
        for delta in (1, 2):
            reset(drawn)
            g.put(actor + 4076, 0)
            g.put(actor + 5280, 0)
            tick(0, button, elapsed=delta)
            assert probe() == 1  # Accepted, before the first private dispatch.
            assert probe(0x4000) == probe(0xC000) == 1
            assert probe(0x4001) == probe(0x8000) == probe(flags=0x100) == 0
            assert probe(flags=0x20) == 0
            skills.add(171)
            assert probe(flags=0x20) == 1
            skills.clear()
            start(8, previous=0 if drawn else None, blend=blend, variant=None if drawn else DRAW_CRY)
            assert probe() == 1
            for age in range(delta * 2, 31, delta):
                tick(max(0, age - delta - blend), elapsed=delta)
                assert probe() == (age < 28), (age, delta, drawn)
                if age == 12:
                    g.put(damage, 65)
                    g.put(special, 1)
                    assert g.run(g.hooks[settle], actor, 0, damage, special) == 1
                    assert g.get(damage) == g.get(special) == 0
            for frame in (66, 72, 86, 88):
                tick(frame, elapsed=delta)
                assert probe() == 0
            verify_cry(events["sounds"])
            check_gravity_hit(g, actor, 3, 15)
            assert events["costs"] == [(actor, -150.)]
            tick(99, R)
            start(9)
            assert probe() == 0
    reset()
    tick(0, X)
    start(2)
    tick(58, R)
    assert probe() == 0
    tick(66)
    assert probe() == 1
    start(8)
    assert probe() == 1
    g.cpu.mem_write(actor + 9478, struct.pack("<H2xH", 64, 0))
    assert probe() == 0
    print("Verified opening guard [0,28) at 30/60 Hz, angle, Guard Up, settlement, pull, follow-up and interruption")


def native_stick(g):
    from monster_replay import bind_atan2

    # Exercise GU 27E608 and 27F5D0 against the physical stick and a moving camera.
    for addr in (0x27E608, 0x27F5D0):
        g.cpu.hook_del(g.traps.pop(addr))
    bind_atan2(g)
    prior = g.get(0x2126504)
    manager, camera = g.alloc(120), g.alloc(120)
    g.put(0x2126504, manager)
    g.put(manager + 84, camera)
    return prior, camera, g.get(0x188CA48) + 107


def verify_attack_headings(elf, arc):
    from verify_style import SAVE

    for weapon, charge, ash, chain in (
        (ITEM, 10, LIONS_CLAW, 66),
        (RUINS, 9, RUINS_LIONS_CLAW, 49),
        (RIVERS, 11, RIVERS_LIONS_CLAW, 34),
    ):
        g, callbacks = load(elf, (PROVIDER, PLUGIN), equipment=weapon["id"])
        data = json.loads(character_save({}, equipment=weapon["id"]))
        data["version"] = 3
        data["data"]["equipment_box"]["instances"]["1"]["parameters"] = {"custom": [1]}
        g.files[SAVE] = json.dumps(data).encode()
        select_character(g, 0)
        actor, pad, set_action, _ = setup_hunt(g, arc, callbacks, equipment=weapon["id"])
        _, camera, setting = native_stick(g)

        def view(x, z):
            g.cpu.mem_write(camera + 96, struct.pack("<3f", x, 0., z))

        def reset(drawn, facing):
            view(0, 100)
            set_action(1, 0)
            g.put(actor + 10057, int(drawn))
            g.cpu.mem_write(actor + 5088, struct.pack("<f", 900.))
            pad.poll(0)
            pad.dispatch()
            g.put(actor + 4076, facing)
            g.put(actor + 5280, facing)

        def check(slot, expected):
            actual = (g.half(actor + 9478), g.half(actor + 9482), g.half(actor + 4076), g.half(actor + 5280))
            assert actual == (16, 0x8000 + slot, expected, expected), (weapon["name"], fixed, slot, actual)

        for fixed in (0, 1):
            g.cpu.mem_write(setting, bytes([fixed]))
            for drawn, buttons, slot in (
                (True, X, 2), (True, A, charge), (True, X | A, 6), (True, R, 8), (True, ZR, ash),
                (False, X, 7), (False, X | A, 6), (False, R | X | A, 8), (False, ZR, ash),
            ):
                # Already facing back, release before dispatch, and a diagonal
                # press under a rotated camera while the hunter is mid-turn.
                for walking, release, facing, stick, expected in (
                    (True, False, 0x8000, 0xc000, 0x8000),
                    (False, True, 0, 0xc000, 0x8000),
                    (True, True, 0x2000, 0xa000, 0xa000),
                ):
                    reset(drawn, facing)
                    if walking:
                        set_action(2, 30 if drawn else 0)
                        pad.poll(0, stick=stick, strength=120)
                    if stick == 0xa000:
                        view(100, 0)
                    pad.poll(buttons, stick=stick, strength=120)
                    if release:
                        view(-100, 0)
                        pad.poll(0)
                    pad.dispatch()
                    check(slot, expected)
                    g.run(WEAPON_DISPATCH, actor)
                    check(5 if buttons == A and release else slot, expected)

            # A second button completes the chord; a lower-priority one
            # cannot retarget an already accepted ZR.
            for first, second, slot, expected in ((X, A, 6, 0x8000), (ZR, X, ash, 0)):
                reset(True, 0x2000)
                pad.poll(first, stick=0x4000, strength=120)
                pad.poll(first | second, stick=0xc000, strength=120)
                pad.dispatch()
                check(slot, expected)
            reset(False, 0x2000)
            pad.poll(X)
            pad.dispatch()
            assert (g.half(actor + 9478), g.half(actor + 9482)) == (1, 1)
            reset(True, 0x2000)
            pad.poll(X, strength=20, stick=0xc000)
            pad.dispatch()
            check(2, 0x2000)

            # Constant input through Light 1 -> 2 must not cause a second turn.
            reset(True, 0)
            pad.poll(X, stick=0xc000, strength=120)
            pad.dispatch()
            check(2, 0x8000)
            g.run(WEAPON_DISPATCH, actor)
            for frame, held in ((chain - 4, 0), (chain, X)):
                g.cpu.mem_write(actor + 1280, struct.pack("<ff", frame, 300.))
                pad.poll(held, stick=0xc000, strength=120)
                pad.dispatch()
            check(3, 0x8000)
    print("Verified camera-relative openings, draw, ash, button priority and held chains on all three weapons")


def verify_turns(g, actor, tick, start, reset):
    from verify_hunter_party import replace

    replace(g, 0x27E608, lambda *_: 1)
    replace(g, 0x27F5D0, lambda *_: aim)
    for drawn, key, slot in ((False, X, 7), (True, X, 2), (True, A, 10),
                             (True, X | A, 6), (True, R, 8)):
        for aim in (0x4000, 0x8000, 0xC000, 0xF800):
            reset(drawn)
            g.put(actor + 4076, 0)
            g.put(actor + 5280, 0)
            tick(0, key, 96)
            start(slot, variant=None if drawn else DRAW_DASH)
            assert (g.half(actor + 4076), g.half(actor + 5280)) == (aim, aim)
    for aim, expected in ((0x4000, 0x3000), (0xC000, 0xD000), (0x0900, 0x0900)):
        reset()
        g.put(actor + 4076, 0)
        g.put(actor + 5280, 0)
        target, aim = aim, 0
        tick(0, X)
        start(2)
        tick(34)
        tick(56, X)
        aim = target
        tick(66, 0, 96)
        start(3)
        assert (g.half(actor + 4076), g.half(actor + 5280)) == (expected, expected)
    prior, camera, setting = native_stick(g)
    for female, fixed in itertools.product((0, 1), repeat=2):
        g.cpu.mem_write(setting, bytes([fixed]))
        g.cpu.mem_write(g.get(actor + 5060) + 1240, bytes([female]))
        for camera_yaw, view in ((0, (0., 0., 100.)), (0x4000, (100., 0., 0.))):
            sticks = (None, 0, 0x1379, 0x4000, 0x8000, 0xa000, 0xc000, 0xe752)
            for direct, stick in itertools.product((False, True), sticks):
                reset()
                facing = 0x2000
                g.put(actor + 4076, facing)
                g.put(actor + 5280, facing)
                g.cpu.mem_write(camera + 96, struct.pack("<3f", *view))
                tick(0, X)
                start(2)
                expected = facing if stick is None else (camera_yaw + stick - 0x4000) & 0xffff
                tick(66 if direct else 56, B, 0 if stick is None else 120, stick=stick or 0)
                if not direct:
                    assert g.half(actor + 4076) == facing
                    # Recenter the pad and move both the camera and the hunter during the buffer.
                    g.cpu.mem_write(camera + 96, struct.pack("<3f", -100., 0., 0.))
                    g.put(actor + 4076, 0x7000)
                    tick(64)
                    tick(66)
                assert (g.half(actor + 9478), g.half(actor + 9482)) == (1, 6)
                assert g.half(actor + 4076) == g.half(actor + 5280) == expected, (
                    fixed, direct, camera_yaw, stick, expected, g.half(actor + 4076))
                assert g.run(ENCODE, actor, 28) == g.run(DECODE, actor, 28) == 28
        # Let the native roll actually reach the motion starter. It must not
        # turn back to the previous heading or pick a lateral clip.
        g.run(0x2CF8A4, actor, 0, until=0x281998)
        assert g.cpu.reg_read(arm.UC_ARM_REG_R1) == 28
        assert g.half(actor + 4076) == g.half(actor + 5280) == expected
        assert g.get(actor + SUPER_ARMOR) == 0
        g.put(actor + 11072, 0)
    g.cpu.mem_write(setting, bytes([0]))
    g.cpu.mem_write(g.get(actor + 5060) + 1240, bytes([0]))
    reset(stamina=149.)
    tick(0, X)
    start(2)
    facing = g.half(actor + 4076)
    assert tick(66, B, 96) == (16, 0x8002)
    assert g.half(actor + 4076) == facing
    g.put(0x2126504, prior)
    replace(g, 0x27E608, lambda *_: 0)
    replace(g, 0x27F5D0, lambda *_: 0)
    g.put(actor + 4076, 0)
    g.put(actor + 5280, 0)
    print("Verified attack turns, camera-relative 360-degree rolls, buffered headings and stamina gate")


def verify_contacts(g, actor, callbacks, tick, start, reset):
    from damage_target import damage_target
    from verify_hunter_party import replace
    from verify_style import SAVE

    monster, status, _, part, collision, credit = damage_target(g, 0x174D838)
    set_attack(g, actor, 100)
    g.cpu.mem_write(actor + 96, struct.pack("<3f", 1., 1., 1.))
    # Resolve both blade sockets against widely separated wrists.
    mapping, matrices = g.alloc(256), g.alloc(480)
    g.put(actor + 1172, matrices)
    g.put(actor + 1176, mapping)
    g.cpu.mem_write(mapping, bytes([255]) * 256)
    for i, (joint, x) in enumerate(((0, 0.), (12, -400.), (8, 400.))):
        g.cpu.mem_write(mapping + joint, bytes([i]))
        g.cpu.mem_write(matrices + 16 + 160*i, struct.pack(
            "<16f", 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, 90, 0, 1))
    blade, other = actor + 12320, actor + 12504

    def expand(hit):
        g.put(collision + 10288, 0)
        count = g.run(g.hooks[0x1696FC], hit)
        assert count == [9, 9, 18, 1, 1][g.get(hit + 136)], (count, g.get(hit + 136))
        return struct.unpack("<B3x7f", g.cpu.mem_read(collision + 8240, 32))

    def damage(hit, point, ko=0, radius=5.):
        g.run(0x9D67C, monster)
        before = g.get(status + 880)
        expand(hit)
        g.cpu.mem_write(collision + 28, struct.pack("<B3x4f", 1, radius, *point))
        g.run(0x16C0C0, collision, hit, monster)
        assert g.half(status + 1234) == ko, (hit, ko, g.half(status + 1234))
        g.run(0x97DDC, monster)
        return before - g.get(status + 880)

    for slot, first, side, power in ((2, 34, 1, 16), (3, 40, -1, 19), (4, 51, 1, 34)):
        reset()
        g.cpu.mem_write(actor + 9478, struct.pack("<H2xH", 16, 0x8000 + slot))
        g.cpu.mem_write(actor + 5, b"\0")
        start(slot)
        tick(first)
        volume = expand(blade)
        assert volume[0] == 2 and abs(volume[1] - BLADE_RADIUS) < .001 and volume[2] * side > 300, volume
        point = volume[2:5]
        assert damage(blade, (0, 90, 0)) == 0
        assert damage(blade, point) == power, (slot, point, power)
        if slot == 3:
            # The second paired swing opens two contacts on the same tick.
            assert g.half(blade + 52) != g.half(other + 52)
            left = expand(other)
            assert left[0] == 2 and left[2] > 300., left
            assert damage(other, point) == 0
            assert damage(other, left[2:5]) == 19
    for charged, frame, power in ((False, 24, 60), (True, 70, 79)):
        reset()
        tick(0, A)
        start(10)
        if not charged:
            tick(3)
            start(5)
        tick(frame, A if charged else 0)
        point = expand(blade)[2:5]
        assert point[0] < -300. and damage(blade, point) == power
        assert not g.cpu.mem_read(other + 5, 1)[0]
    reset()
    tick(0, R)
    start(8)
    tick(72)
    kind, radius, *points = expand(blade)
    assert kind == 1 and abs(radius - PULL_RADIUS) < .001 and points[:3] == [0., 90., 0.]
    # This target has its own five-unit radius.
    assert damage(blade, (883., 90., 0.)) == 0
    assert damage(blade, (876., 90., 0.)) == 15

    def followup():
        reset()
        g.cpu.mem_write(actor + 9478, struct.pack("<H2xH", 16, 0x8009))
        g.cpu.mem_write(actor + 5, b"\0")
        start(9)
        tick(59)

    followup()
    right, left = (expand(hit)[2:5] for hit in (blade, other))
    assert right[0] < -300 and left[0] > 300
    assert damage(blade, right) == damage(other, left) == 43
    assert damage(blade, left) == damage(other, right) == 0
    tick(64)
    wave = g.gravity_hits[actor, 4]
    serial = check_gravity_hit(g, actor, 4, 60)
    assert len({g.half(h + 52) for h in (blade, other, wave)}) == 3
    tick(64)
    assert check_gravity_hit(g, actor, 4, 60) == serial
    kind, radius, *points = expand(wave)
    assert kind == 1 and abs(radius - SHOCK_RADIUS) < .001 and points[:3] == [0., 90., 0.]
    # Moving the root after impact cannot move the already released sphere.
    g.cpu.mem_write(matrices + 64, struct.pack("<f", 1000.))
    assert expand(wave)[2:5] == (0., 90., 0.)
    assert damage(wave, (0., 90., 445.)) == 0
    assert damage(wave, (0., 90., 438.)) == 60
    g.put(matrices + 64, 0)
    for reuse in (False, True):
        followup()
        tick(64)
        assert all(g.cpu.mem_read(h + 5, 1)[0] for h in (blade, other))
        if reuse:
            g.cpu.mem_write(other + 52, struct.pack("<H", g.half(other + 52) + 1))
        g.cpu.mem_write(actor + 9478, struct.pack("<H2xH", 64, 6))
        tick(65)
        assert not g.cpu.mem_read(blade + 5, 1)[0]
        assert bool(g.cpu.mem_read(other + 5, 1)[0]) == reuse
        # Interrupting the swing closes the original blades, not the scene pulse.
        g.cpu.mem_write(matrices + 64, struct.pack("<f", 1000.))
        delta = 2 if reuse else 1
        g.cpu.mem_write(g.get(0x2126764) + 104, struct.pack("<f", delta))
        for remaining in range(6, 0, -delta):
            g.put(collision + 8224, 0)
            g.run(callbacks["enqueue"], collision)
            assert g.get(collision + 8224) == wave
            g.run(0x16919C, wave)
            check_gravity_hit(g, actor, 4, 60, remaining - delta)
            assert expand(wave)[2:5] == (0., 90., 0.)
        g.put(collision + 8224, 0)
        g.run(callbacks["enqueue"], collision)
        assert not g.get(collision + 8224) and not g.cpu.mem_read(wave + 5, 1)[0]
        g.put(matrices + 64, 0)
    print("Verified independent 43-point cuts and a stationary 6-frame scene shock at 30/60 Hz")

    # One large hurt sphere covers both wrists and the shock. Exercise GU's
    # per-target gate and serial cache with the three actual expanded contacts.
    g.cpu.mem_write(monster + 46585, b"\1")
    g.cpu.mem_write(status + 416, b"\1")
    for pc in (0x17260C, 0x276748, 0x258FFC):
        replace(g, pc, lambda *_: 0)
    for pc in (0x70824, 0x81A14):
        replace(g, pc, lambda *_: 1)
    replace(g, 0x5CEB4, lambda _, i, *__: monster if i == 0 else 0)
    g.cpu.mem_write(collision + 28, struct.pack("<B3x7f", 1, 500., 0., 90., 0., 0., 0., 0.))
    for wave_first in (True, False):
        followup()
        tick(64)
        g.put(collision + 10288, 0)
        g.put(collision + 8224, 0)
        contacts = (wave, blade, other) if wave_first else (other, blade, wave)
        for hit in reversed(contacts):
            if hit == wave:
                g.run(callbacks["enqueue"], collision)
            else:
                g.run(0x1696E4, hit)
            g.run(g.hooks[0x1696FC], hit)
        assert g.get(collision + 10288) == 19
        expected_passes = [60 if hit == wave else 43 for hit in contacts] + [0]
        for index, expected in enumerate(expected_passes):
            g.run(0x9D67C, monster)
            g.run(0x16B15C, collision)
            assert g.half(status + 1160) == expected, (index, expected, g.half(status + 1160))
            seen = [g.run(0x16BA4C, status, status + 1096, g.half(h + 52)) for h in contacts]
            assert seen == [int(i <= index) for i in range(3)], seen
        g.put(collision + 8224, 0)
        g.run(callbacks["begin_hunt"])
        assert not g.cpu.mem_read(wave + 5, 1)[0]
    print("Verified three distinct serials in both queue orders and no duplicate damage")

    # Packaged Starscourge landing poses relative to the hunter. Start at
    # the sampled frame to also cover a late first expansion without history.
    landings = (
        (4, 58, 34, (
            (-.216,.976,.029,0, -.972,-.217,.094,0, .098,-.007,.995,0, 16,38,92,1),
            (.484,-.798,.358,0, .848,.529,.032,0, -.214,.288,.933,0, 70,26,42,1))),
        (5, 29, 60, (
            (-.308,.950,.052,0, -.922,-.312,.230,0, .234,.023,.972,0, 15,27,95,1),)),
        (9, 64, 43, (
            (-.276,.956,-.102,0, -.951,-.287,-.114,0, -.139,.066,.988,0, -21,26,103,1),
            (.081,-.939,.334,0, .980,.136,.145,0, -.181,.316,.931,0, 44,33,91,1))),
        (10, 75, 79, (
            (-.324,.946,.014,0, -.924,-.320,.207,0, .201,.054,.978,0, 15,32,96,1),)),
        (18, 70, 115, (
            (-.312,.783,-.538,0, -.947,-.209,.245,0, .079,.586,.807,0, 25,49,71,1),)),
    )
    for slot, frame, power, wrists in landings:
        for yaw in (0, 0x4000):
            def rotate(x, y, z):
                return (z, y, -x) if yaw else (x, y, z)

            reset()
            g.run(callbacks["begin_hunt"])
            g.put(status + 880, 5000)
            g.put(actor + 4076, yaw)
            g.put(actor + 5280, yaw)
            for hand, wrist in enumerate(wrists, 1):
                for i in range(0, 16, 4):
                    g.cpu.mem_write(matrices + 16 + 160*hand + 4*i,
                                    struct.pack("<4f", *rotate(*wrist[i:i+3]), wrist[i+3]))
            if slot == 10:
                tick(0, A)
            else:
                g.cpu.mem_write(actor + 9478, struct.pack("<H2xH", 16, 0x8000 + slot))
                g.cpu.mem_write(actor + 5, b"\0")
            start(slot)
            tick(frame, A if slot == 10 else 0)
            # Light 3 starts left first, unlike Starcaller Cry. GU assigns
            # the first available contact irrespective of wrist.
            active = {g.get(h + 136): h for h in (blade, other) if g.cpu.mem_read(h + 5, 1)[0]}
            assert set(active) == set(range(len(wrists))), (slot, yaw, active)
            for hand, hit in active.items():
                for point in ((0, 35, -40), (120, 35, 45), (0, 35, 320)):
                    assert damage(hit, rotate(*point), radius=10.) == 0
                if slot == 9:
                    # The far side of the other sword must stay isolated.
                    assert damage(hit, rotate(35 if hand == 0 else -35, 35, 140), radius=10.) == 0
                assert damage(hit, rotate(0, 35, 86), radius=10.) == power, (slot, yaw, hand)
            if slot == 9:
                assert damage(g.gravity_hits[actor, 4], rotate(0, 35, 86), radius=10.) == 60
    g.put(actor + 4076, 0)
    g.put(actor + 5280, 0)
    # At 30 Hz the left blade rolls from frame 57 to 59. The inside of
    # the curve at 58 passes below the straight wrist-to-tip segments.
    reset()
    g.cpu.mem_write(actor + 9478, struct.pack("<H2xH", 16, 0x8004))
    g.cpu.mem_write(actor + 5, b"\0")
    start(4)
    for frame, z, wrist in (
        (57, 139, (.457,-.636,.622,0, .810,.586,.004,0, -.367,.502,.783,0, 56,49,204,1)),
        (59, 149, (.403,-.858,.318,0, .913,.398,-.083,0, -.055,.324,.944,0, 74,33,166,1)),
    ):
        g.cpu.mem_write(actor + 64, struct.pack("<3f", 0., 0., z))
        g.cpu.mem_write(matrices + 336, struct.pack("<16f", *wrist))
        tick(frame, elapsed=2.)
        left = next(h for h in (blade, other) if g.get(h + 136) == 1)
        assert damage(left, (68.67, 39.18, 334.22), radius=10.) == (34 if frame == 59 else 0)
    g.cpu.mem_write(actor + 64, struct.pack("<3f", 0., 0., 0.))
    print("Verified five Starscourge slams, rotated near contacts, hand isolation and impact timing")

    # Restore GU's sharpness and affinity routines. Neither fixed contact
    # should depend on the crit roll, sharpness or physical zone.
    for pc in (0x178030, g.originals.get(0x17885C, 0x17885C)):
        g.cpu.hook_del(g.traps.pop(pc))
    zone = g.run(0xBAB60, monster, 0)
    for upgrade, (pull, shock) in enumerate(((15, 60), (17, 69), (21, 87), (27, 108),
                                             (33, 132), (39, 156), (45, 180), (51, 204))):
        g.files[SAVE] = character_save({}, equipment=40000, upgrade=upgrade)
        select_character(g, 0)
        for defense, zones, stun in ((1., (15, 80, 45), 100), (1., (90, 5, 0), 0),
                                      (.5, (0, 0, 0), 100)):
            reset()
            set_attack(g, actor, ITEM["levels"][upgrade]["attack"])
            g.cpu.mem_write(status + 904, struct.pack("<f", defense))
            g.cpu.mem_write(zone, bytes([*zones, 0, 0, 0, 0, 0, stun]))
            g.put(status + 880, 1000)
            tick(0, R)
            start(8)
            tick(72)
            serial = check_gravity_hit(g, actor, 3, pull)
            tick(72)
            assert check_gravity_hit(g, actor, 3, pull) == serial
            assert damage(blade, (0., 90., 0.), 5 if stun else 0) == int(pull * defense)
            assert credit[-1][2] == pull
            tick(99, R)
            start(9)
            tick(59)
            tick(63)
            tick(65)  # A 30 Hz update crosses the shockwave frame.
            check_gravity_hit(g, actor, 4, shock, 5.)
            assert all(g.half(h + 56) == 43 and g.get(h + 64) & 3 == 2 for h in (blade, other))
            assert damage(wave, (0., 90., 0.), 25 if stun else 0) == int(shock * defense)
            assert credit[-1][2] == shock
    # Snapshot each pulse separately, including buffs that start or expire mid-combo.
    for opening, followup, pull, shock in ((320, 360, 48, 216), (360, 320, 54, 192)):
        reset()
        tick(0, R)
        start(8)
        set_attack(g, actor, opening)
        tick(72)
        set_attack(g, actor, followup)
        tick(74)
        check_gravity_hit(g, actor, 3, pull)
        tick(99, R)
        start(9)
        tick(59)
        tick(64)
        check_gravity_hit(g, actor, 4, shock)
    print("Verified all eight attack values, mid-combo buffs, physical zones, KO, defense and damage credit")

    # Place a body row first, then the head (em001_00 uses joint 3,
    # zone 0 and stagger part 6). Only the shock can override row order.
    head = g.alloc(16)
    replace(g, 0xBAB60, lambda target, index, *_: (head, zone, head)[index])
    g.cpu.mem_write(head + 8, bytes([100]))
    g.cpu.mem_write(zone + 8, bytes([20]))
    g.cpu.mem_write(status + 904, struct.pack("<f", 1.))
    # 97DDC skips HP settlement for parts without a stagger threshold.
    breaks = g.get(g.get(monster + 30188) + 104)
    g.cpu.mem_write(breaks + 10 * 6, struct.pack("<H", 1000))
    g.cpu.mem_write(status + 958 + 12 * 6, struct.pack("<H", 1000))
    g.cpu.mem_write(part, struct.pack("<3HBBHHH", 2, 65535, 0, 1, 0, 0, 0, 0))
    g.cpu.mem_write(part + 44, struct.pack("<3HBBHHH", 3, 65535, 0, 0, 0, 6, 0, 1))
    g.cpu.mem_write(part + 88, b"\xff\xff")

    def head_shape(distance, kind=1):
        return struct.pack("<B3x7f", kind, 5., 0., 90., distance, 0., 90., distance + 50.)

    second, state = g.alloc(48000), g.alloc(26000)
    g.cpu.mem_write(second, bytes(g.cpu.mem_read(monster, 48000)))
    g.cpu.mem_write(state, bytes(g.cpu.mem_read(status, 26000)))
    g.put(second + 5160, state)
    g.put(state + 1280, 2)
    g.put(state + 880, 1000)
    g.cpu.mem_write(collision + 92, head_shape(100.) + head_shape(444.))

    # Give row two a distinct non-head hitzone in the last case. A KO
    # immune head loses to any positive coefficient. Ties keep row order.
    for distance, kind, flags, first_ko, next_ko, expected_row, expected in (
        (444., 1, 0, 20, 100, 0, 5),
        (250., 2, 0, 20, 100, 1, 25),
        (250., 3, 0, 20, 100, 1, 25),
        (100., 1, 0x10, 20, 100, 0, 5),
        (100., 1, 0x8000, 20, 100, 0, 5),
        (100., 1, 0, 20, 0, 0, 5),
        (100., 1, 0, 20, 20, 0, 5),
        (100., 1, 0, 0, 0, 0, 0),
        (443., 1, 0, 20, 150, 1, 37),
    ):
        reset()
        set_attack(g, actor, 320)
        g.put(status + 880, 1000)
        g.cpu.mem_write(zone + 8, bytes([first_ko]))
        g.cpu.mem_write(head + 8, bytes([next_ko]))
        g.cpu.mem_write(part + 44 + 6, bytes([2 if next_ko == 150 else 0]))
        g.cpu.mem_write(part + 44 + 10, struct.pack("<H", flags))
        shape = head_shape(distance, kind)
        g.cpu.mem_write(collision + 60, shape)
        tick(0, R)
        start(8)
        tick(72)
        assert damage(blade, (0., 90., 20.), first_ko // 20) == 48
        assert g.get(blade + 172) == part
        tick(99, R)
        start(9)
        tick(59)
        tick(64)
        count = len(credit)
        assert damage(wave, (0., 90., 20.), expected) == 192
        assert len(credit) == count + 1
        assert g.get(wave + 172) == part + 44 * expected_row
        assert g.cpu.mem_read(collision + 28, 1)[0] == 1 and g.cpu.mem_read(collision + 60, 32) == shape

    # The same expanded shock also reaches another monster's body but misses
    # its head. GU keeps a separate contact history for each monster.
    g.run(0x9D67C, second)
    g.run(0x16C0C0, collision, wave, second)
    assert g.half(state + 1234) == 5 and g.get(wave + 172) == part
    g.run(0x97DDC, second)
    assert g.get(state + 880) == 808 and g.get(status + 880) == 760
    assert len(credit) == count + 2
    # Changing the serial hands the slot back to GU even with the same shape.
    g.cpu.mem_write(wave + 52, struct.pack("<H", g.half(wave + 52) + 1))
    assert damage(wave, (0., 90., 20.), 5) == 192
    assert g.get(wave + 172) == part
    print("Verified per-monster shock KO priority, boundary, disabled rows, KO immunity and native pull order")


def gravity_targets(g, actor, *, slope=None):
    from verify_hunter_party import replace

    scene, roster = g.alloc(4), g.alloc(96)
    g.put(scene, actor)
    g.put(0x1851FE0, roster)
    g.put(0x21270E0, g.alloc(64))
    replace(g, 0x7E11C, lambda *_: 0)
    wall = False
    floor = slope or 0.

    def ray(owner, start_ptr, end_ptr, area):
        if slope is None:
            return int(wall)
        x0, y0, z0 = struct.unpack("<3f", g.cpu.mem_read(start_ptr, 12))
        x1, y1, z1 = struct.unpack("<3f", g.cpu.mem_read(end_ptr, 12))
        if wall is not False and min(x0, x1) <= wall <= max(x0, x1):
            return 1
        for t in (0., .5, 1.):
            h = slope(x0 + t*(x1 - x0), z0 + t*(z1 - z0))
            if h is not None and y0 + t*(y1 - y0) <= h:
                return 1
        return 0

    replace(g, 0x49C0C, ray)

    def terrain(_, owner, position, __):
        x, _, z = struct.unpack("<3f", g.cpu.mem_read(position, 12))
        height = slope(x, z) if slope else (floor(x) if callable(floor) else floor)
        if height is None:
            return 0
        stack = g.cpu.reg_read(arm.UC_ARM_REG_SP)
        g.cpu.mem_write(g.get(stack + 4), struct.pack("<f", height))
        g.cpu.mem_write(g.get(stack + 8) + 20, struct.pack("<f", -100000.))
        return 1

    replace(g, 0x18192C, terrain)

    def target(slot, x, *, small=True, owned=True, area=0, hp=100, height=0.):
        # Reuse the ten actors between terrain scenarios in the fixed ARM heap.
        if not hasattr(g, "gravity_actors"):
            g.gravity_actors = {}
        if slot not in g.gravity_actors:
            g.gravity_actors[slot] = tuple(g.alloc(n) for n in (48000, 26000, 48, 4, 16, 24))
        enemy, status, vt, fn, dti, name = g.gravity_actors[slot]
        g.put(roster + 28 + slot * 4, enemy)
        g.put(enemy, vt)
        g.put(vt + 20, fn)
        replace(g, fn, lambda *_: dti)
        g.put(dti + 4, name)
        g.cpu.mem_write(name, b"uEmsTest\0" if small else b"uEmTest\0")
        g.put(enemy + 5160, status)
        for address, value in ((enemy+46585, 1), (enemy+30290, 1), (enemy+29728, owned),
                               (enemy+4180, area), (status+416, 1)):
            g.cpu.mem_write(address, bytes([value]))
        g.put(status + 880, hp)
        ground = slope(x, 0.) if slope else 0.
        g.cpu.mem_write(status + 1460, struct.pack("<f", ground))
        g.cpu.mem_write(status + 64, struct.pack("<fff", x, ground + height, 0.))

        def position():
            px, py, pz = struct.unpack("<3f", g.cpu.mem_read(status + 64, 12))
            if slope and not height:
                h = slope(px, pz)
                assert abs(py - h) < .001, (px, py, h)
                # GU refreshes the ground record before the next scene pass.
                g.cpu.mem_write(status + 1460, struct.pack("<f", h))
            return px
        return position

    small = target(0, 250.)
    large = target(1, 250., small=False)
    others = [target(2, 250., owned=False), target(3, 250., area=1), target(4, 250., hp=0),
              target(5, 878., small=False), target(6, 80., small=False),
              target(8, 250., small=False, owned=False), target(9, 250., small=False, height=40.)]
    far = target(7, 876., small=False)

    def obstruct(blocked, depth):
        nonlocal wall, floor
        wall, floor = blocked, depth

    return scene, small, large, far, others, obstruct


def verify_gravity(g, actor, hurt, tick, start, reset, events):
    scene, small, large, far, others, obstruct = gravity_targets(g, actor)
    for height, expected in ((12., 13.), (-12., -11.), (None, 1.), (-150., 1.)):
        reset()
        obstruct(False, height)
        tick(0, R)
        start(8)
        tick(72)
        assert events["world"] == [(0., expected, 0.)] * 9
        tick(98, R)
        tick(99)
        start(9)
        tick(64)
        assert events["world"][9:] == [(0., expected, 0.)] * 7
        assert len(events["anchors"]) == 12 and len(events["stopped"]) == 15
    obstruct(False, 0.)
    reset()
    tick(0, R)
    start(8)

    def apply(frame):
        tick(frame)
        g.run(hurt, scene, 1)
        assert small() == large()
        assert [p() for p in others] == [250., 250., 250., 878., 80., 250., 250.]
        return large()

    assert apply(72) == 250. and far() == 876.
    assert apply(74) == 229.5 and far() == 777.25
    g.run(hurt, scene, 1)
    assert small() == large() == 229.5 and far() == 777.25
    obstruct(True, 0.)
    assert apply(76) == 229.5 and far() == 777.25
    obstruct(False, -50.)
    assert apply(78) == 229.5 and far() == 777.25
    # The endpoint is clear but the segment crosses a hole.
    obstruct(False, lambda x: None if 715. < x < 740. else 0.)
    apply(80)
    assert far() == 777.25
    obstruct(False, 0.)
    assert abs(apply(88) - 86.) < .001
    assert 320. < far() < SHOCK_RADIUS
    assert abs(apply(90) - 86.) < .001
    for step in (1, 2, 16):
        scene, small, large, far, others, obstruct = gravity_targets(g, actor)
        reset()
        tick(0, R)
        start(8)
        for frame in range(72, 89, step):
            apply(frame)
            assert abs(far() - (876. - (frame - 72) * (876. - 86.) / 16)) < .001
        assert abs(large() - 86.) < .001 and abs(far() - 86.) < .001
    # A 250-unit pull begins 125 above/below the hunter. Also cross a crest
    # that would obstruct a single ray between the endpoints.
    for slope, step in ((lambda x, z: .5*x, 1), (lambda x, z: -.5*x, 2),
                        (lambda x, z: .6*min(x, 250.-x), 16)):
        scene, small, large, far, others, obstruct = gravity_targets(g, actor, slope=slope)
        reset()
        tick(0, R)
        start(8)
        for frame in range(72, 89, step):
            assert abs(apply(frame) - (250. - 164.*(frame-72)/16)) < .001
            assert abs(far() - (876. - 790.*(frame-72)/16)) < .001

    # A wall, missing floor or abrupt step beyond this tick's displacement
    # must still block the entire attraction.
    for wall, slope in ((115., lambda x, z: .5*x),
                        (False, lambda x, z: None if 100. < x < 140. else 0.),
                        (False, lambda x, z: 35. if x > 120. else 0.)):
        scene, small, large, far, others, obstruct = gravity_targets(g, actor, slope=slope)
        obstruct(wall, slope)
        reset()
        tick(0, R)
        start(8)
        assert apply(74) == 250. and far() == 876.

    # Reconstruct the submitted Ry * Rx * Rz normal for all five ring
    # selectors. The other world layers (including the dome) stay upright.
    for yaw in (0, 0x4000, 0xB000):
        gravity_targets(g, actor, slope=lambda x, z: .5*x - .25*z)
        reset()
        g.put(actor + 4076, yaw)
        g.put(actor + 5280, yaw)
        events["poses"].clear()
        tick(0, R)
        start(8)
        tick(72)
        tick(98, R)
        tick(99)
        start(9)
        tick(64)
        assert sorted(i for i, _, _ in events["poses"]) == list(range(3, 19))
        for i, angles, order in events["poses"]:
            pitch, heading, roll = map(math.radians, angles)
            assert angles[1] == yaw * 360 / 65536
            if i not in (3, 4, 6, 8, 14):
                assert pitch == roll == 0.
                continue
            assert order == 4
            nx = -math.sin(roll)
            ny = math.cos(roll) * math.cos(pitch)
            nz = math.cos(roll) * math.sin(pitch)
            assert abs((nx*math.cos(heading) + nz*math.sin(heading))/ny + .5) < .0003
            assert abs((nz*math.cos(heading) - nx*math.sin(heading))/ny - .25) < .0003
        assert len(events["stopped"]) == 15
    g.put(actor + 4076, 0)
    g.put(actor + 5280, 0)
    print("Verified ground pulls, slope and crest traversal, walls, drops, ownership and tilted rings")


def verify_trade(elf, smith):
    from verify_trade import A, B, DOWN, UP, Facility, preview_meshes, setup_items, verify_save

    g, _ = load(elf, (PROVIDER, PLUGIN))
    api = api_for(g, b"mhgu::WeaponRegistryV9", b"WPN9")
    instance = g.get(api + 16)
    wallet = g.get(0x1897F78)
    g.put(wallet + 36, 10000)
    g.put(0x188C670, g.alloc(27704))
    pouch, _, _ = setup_items(g)
    records = g.get(g.get(g.get(0x18583A8) + 28) + 108)
    g.cpu.mem_write(records + 56 * 9 + 14, b"\x0a")
    g.put(pouch + 26, 9 | 10 << 16)
    g.stub(0xB84114, lambda *_: 0)
    facility = Facility(g, smith)
    facility.connect()
    if smith:
        g.put(facility.owner + 12816, g.alloc(160))
        g.stub(0x4AD0E8, lambda *_: 0)
    facility.open("褪色者", 252)
    assert facility.rows == {0: "碎星大剑", 1: "遗迹大剑", 2: "尸山血海"}, facility.rows
    if smith:
        with preview_meshes(g, g.alloc(40032)) as preview:
            preview(ITEM["model"], ITEM["offhand_model"])
            facility.press(DOWN)
            preview(RUINS["model"])
            facility.press(DOWN)
            preview(RIVERS["model"], RIVERS["offhand_model"])
            facility.press(UP)
            facility.press(UP)
    facility.press(A)
    facility.press(A)
    facility.answer_equip(False)
    result = g.alloc(8)
    assert g.run(instance, 2, result)
    assert g.half(result + 4) == 40000
    assert g.get(wallet + 36) == 10000 - (150 if smith else 300)
    assert g.half(pouch + 28) == (9 if smith else 10)
    if not smith:
        return
    facility.press(B)
    facility.press(B)
    facility.open_upgrades()
    smith_sections(facility, (1, 1, 1))
    for _ in range(3):
        facility.press(A)
    facility.press()
    assert g.run(instance, 1, result) and (g.half(result + 4), g.half(result + 6)) == (40000, 1)
    assert g.half(pouch + 28) == 8
    # GU polls the local preview hunter before rebuilding the next recipe.
    g.stub(0x276278, lambda *_: 0)
    for _ in range(2):
        facility.press()
    assert g.cpu.mem_read(facility.owner + 5, 1)[0] == 25
    assert g.half(facility.owner + 100) == 1  # The next level still uses the weapon-only list.
    verify_save(g, instance, result, last_instance=2)
    assert g.half(result + 4) == 40000
    print("Verified shop, forge, paired model preview, upgrade, material costs and save reload")


def verify_selection(elf, arc):
    from verify_style import SAVE

    # Fixtures are confined to this replay. A duplicate mesh/weapon class must
    # not select this moveset unless its actual equipment binds the trait.
    other = dict(ITEM, id=40004, name="No trait", traits=[])
    shared = dict(ITEM, id=40005, name="Shared set")
    g, callbacks = load(elf, (PROVIDER, PLUGIN), extra=(other, shared))
    actor, pad, set_action, events = setup_hunt(g, arc, callbacks)
    api = api_for(g, b"mhgu::WeaponRegistryV9", b"WPN9")

    def choose(ident):
        g.files[SAVE] = character_save({}, equipment=ident)
        select_character(g, 0)
        assert g.run(g.get(api + 24), ident)

    def begin():
        set_action(1, 0)
        g.put(actor + 10057, 1)
        pad.poll(0)
        pad.dispatch()
        pad.poll(X)
        pad.dispatch()
        assert g.half(actor + 9482) == 0x8002
        g.run(WEAPON_DISPATCH, actor)
        g.cpu.mem_write(actor + 1280, struct.pack("<2f", 58., 135.))
        pad.poll(A)
        pad.dispatch()

    for ident in (40005, 40004, 40001):
        begin()
        choose(ident)
        g.cpu.mem_write(actor + 1280, struct.pack("<2f", 66., 135.))
        pad.poll(0)
        pad.dispatch()
        assert (g.half(actor + 9478), g.half(actor + 9482)) == (1, 0)
        if ident == 40001:
            # Hot-swapped to Ruins: preload and verify Ruins bank encodes slot 2.
            assert g.run(g.hooks[INIT_HUNTER], actor) == 7
            assert (g.run(ENCODE, actor, 0x10002) & 255) == 2
        if ident == 40004:
            assert g.run(ENCODE, actor, 0x10002) == 0xffff
            g.put(actor + SUPER_ARMOR, 0)
            pad.poll(X)
            pad.dispatch()
            check_super_armor(g, actor, 0)
            assert (g.half(actor + 9478), g.half(actor + 9482)) != (16, 0x8002)
        choose(40000)
    begin()
    g.cpu.mem_write(actor + 1280, struct.pack("<2f", 66., 135.))
    pad.poll(0)
    pad.dispatch()
    assert g.half(actor + 9482) == 0x8005
    print("Verified same-class swap (including Starscourge<->Ruins), shared moveset, missing trait and stale input cleanup")


def verify_peer(elf, arc):
    from verify_hunter_party import Hunt, action, replace

    g, callbacks = load(elf, (PROVIDER, PLUGIN))
    _, _, _, events = setup_hunt(g, arc, callbacks)
    h = Hunt(g)
    h.occupied.add(3)
    g.put(0x18843F0, g.alloc(0x16280))
    for address in (0x4D31E8, 0x4D399C, 0x561F44, 0x2861C4):
        replace(g, address, lambda *_: 0)
    replace(g, 0x13EFE3C, lambda dst, src, n, _: g.cpu.mem_write(dst, bytes(g.cpu.mem_read(src, n))))
    packet = g.alloc(1472)
    g.cpu.mem_write(packet + 8, bytes(g.cpu.mem_read(h.record(3), 1376)))
    # The sender has a fully upgraded sword, the receiving hunter has level one.
    g.put(packet + 1400, 0x98000000 | (7 << 17) | (40000 << 1))
    g.run(0x202894, g.alloc(128), packet, 3)
    loader = g.get(0x2126A64)
    g.put(0x2126A64, 0)
    local = h.spawn(0, h.record(0))
    peer = h.spawn(3, h.record(3))
    set_attack(g, local, 100)
    # GU receives a buffed attack value independently of the weapon ID and level.
    stats = g.alloc(24)
    g.put(stats + 16, 360)
    g.run(0x203C68, 0, stats, 3)
    assert g.half(g.get(peer + 5060) + 800) == 360
    assert g.half(g.get(local + 5060) + 800) == 100
    bind_skeleton(g, peer)
    g.put(0x2126A64, loader)
    assert h.party.style_id(peer) == 100 and h.party.identity(peer)[3] == 0
    assert g.run(ENCODE, peer, 0x10008) & 255 == 8
    for offset in (12320, 12504):
        g.run(0x1687A8, peer + offset)
    g.put(peer + 10057, 0)
    action(g, peer, 16, 0x8008)
    g.run(WEAPON_DISPATCH, peer)
    assert g.half(peer + 1204) == DRAW_CRY
    for frame in (34, 37, 69, 72, 72):
        g.cpu.mem_write(peer + 1280, struct.pack("<ff", frame, 191.))
        g.run(WEAPON_DISPATCH, peer)
    verify_cry(events["sounds"])
    assert events["costs"] == []
    assert events["anchors"] == [(peer + 4048, joint) for joint in (12, 12, 12, 8, 8, 8)]
    serial = check_gravity_hit(g, peer, 3, 54)
    assert g.half(local + 1204) not in (8, DRAW_CRY)
    scene, small, large, _, others, _ = gravity_targets(g, local)
    g.cpu.mem_write(peer + 64, struct.pack("<3f", 430., 0., 0.))
    g.cpu.mem_write(peer + 1280, struct.pack("<ff", 74., 191.))
    g.run(WEAPON_DISPATCH, peer)
    observe = callbacks["observe_hurt"]
    g.run(observe, scene, 0)
    assert small() == large() == 261.75  # Peer at 430 pulls in the opposite direction.
    assert others[0]() == others[-2]() == 250.  # Neither remote-owned monster moves here.
    g.put(peer + 1204, 5001)
    g.run(WEAPON_DISPATCH, peer)
    assert g.half(peer + 1204) == DRAW_CRY
    verify_cry(events["sounds"])
    assert check_gravity_hit(g, peer, 3, 54) == serial
    action(g, peer, 64, 1)
    g.run(observe, scene, 0)
    assert len(events["stopped"]) == 15 and not g.cpu.mem_read(peer + 12325, 1)[0]
    action(g, peer, 16, 0x8009)
    g.run(WEAPON_DISPATCH, peer)
    for frame in (59, 63, 64):
        g.cpu.mem_write(peer + 1280, struct.pack("<f", frame))
        g.run(WEAPON_DISPATCH, peer)
        if frame < 64:
            assert (peer, 4) not in g.gravity_hits
    assert events["hits"] == [(0, 43, 7.), (1, 43, 7.)] and events["owners"] == [peer, peer]
    assert events["world"][-7:] == [(430., 1., 0.)] * 7
    check_gravity_hit(g, peer, 4, 216)
    wave = g.gravity_hits[peer, 4]
    manager = g.alloc(10400)
    g.put(0x1857830, manager)
    g.run(callbacks["enqueue"], manager)
    assert g.get(manager + 8224) == wave
    g.put(manager + 8224, 0)
    g.cpu.mem_write(peer + 4180, b"\1")
    g.run(callbacks["enqueue"], manager)
    assert not g.get(manager + 8224) and not g.cpu.mem_read(wave + 5, 1)[0]
    g.cpu.mem_write(peer + 4180, b"\0")
    # The receiving hunter never supplies a held A. Only an action change
    # from the owner can choose the ordinary release.
    for slot, frame, power in ((10, 70, 79), (5, 24, 60)):
        action(g, peer, 16, 0x800A)
        g.run(WEAPON_DISPATCH, peer)
        for when in (1, 24):
            g.cpu.mem_write(peer + 1280, struct.pack("<f", when))
            g.run(WEAPON_DISPATCH, peer)
            assert g.half(peer + 1204) == 10
        if slot == 5:
            action(g, peer, 16, 0x8005)
            g.run(WEAPON_DISPATCH, peer)
        g.cpu.mem_write(peer + 1280, struct.pack("<f", frame))
        g.run(WEAPON_DISPATCH, peer)
        assert events["hits"][-1] == (0, power, 7.) and events["owners"][-1] == peer
    assert not events["costs"] and len(events["hits"]) == 4
    # Remote peer playback of Lion's Claw (drawn and sheathed draw-variant).
    for drawn_flag, expected_slot in ((1, LIONS_CLAW), (0, DRAW_LIONS_CLAW)):
        g.put(peer + 10057, drawn_flag)
        action(g, peer, 16, 0x8000 + LIONS_CLAW)
        g.run(WEAPON_DISPATCH, peer)
        assert g.half(peer + 1204) == expected_slot
        g.cpu.mem_write(peer + 1280, struct.pack("<f", 68.))
        g.run(WEAPON_DISPATCH, peer)
        assert events["hits"][-1] == (0, 115, 5.) and events["owners"][-1] == peer
    assert not events["costs"] and len(events["hits"]) == 6
    assert g.get(peer + 10092) == g.get(local + 10092) == 0
    assert g.get(peer + SUPER_ARMOR) == g.get(local + SUPER_ARMOR) == 0
    assert g.get(peer + 10296) == g.get(local + 10296) == 0
    print("Verified full-width equipment reception, remote cast, strike ownership and local stamina isolation")


def verify_blade_mesh(model, shapes, group, pose, radius, rotate):
    low = struct.unpack_from("<3f", model, 80)
    high = struct.unpack_from("<3f", model, 96)
    axis = max(range(3), key=lambda j: high[j] - low[j])
    count, offset = struct.unpack_from("<2I", shapes, 16 + group*8)
    assert count == 9
    # Map all three spans back onto the rigid MOD. The pommel stays inactive.
    spans = []
    for segment in range(count):
        r, *ends = struct.unpack_from("<f3f4x3f", shapes, offset + 48*segment + 12)
        assert abs(r - radius) < 1e-4
        if segment % 3:
            assert a_end == ends[:3]
        a_end = ends[3:]
        points = []
        for point in (ends[:3], a_end):
            delta = [point[j]-pose[j] for j in range(3)]
            points.append(rotate([-v for v in pose[3:6]] + [pose[6]], delta))
        spans.append(points)

    def distance(point, a, b):
        d = [y-x for x,y in zip(a,b)]
        u = sum((x-y)*z for x,y,z in zip(point,a,d)) / sum(z*z for z in d)
        return math.dist(point, [x + max(0., min(1., u))*z for x,z in zip(a,d)])

    vertex_data, = struct.unpack_from("<I", model, 52)
    for i in range(struct.unpack_from("<I", model, 12)[0]):
        xyz = struct.unpack_from("<3H", model, vertex_data + 28*i)
        local = [(low[j]+v*(high[axis]-low[axis])/32767)*pose[7] for j,v in enumerate(xyz)]
        gap = min(distance(local, *pair) for pair in spans) - radius
        if -local[1] >= 10.:
            assert gap <= 0, (local, gap)
        elif local[1] > 0.:
            assert gap > 0, (local, gap)


def verify_sockets(g, actor, callbacks, arc):
    main = callbacks["WeaponPartMotion"]
    off = g.get(callbacks["WeaponOffhandTemplate"])
    out = g.alloc(40)
    shapes = arc[SHAPE, KINDS[".hts"]]
    def rotate(q, v):
        x, y, z = v
        a, b, c, w = q
        u, v, t = 2*(b*z-c*y), 2*(c*x-a*z), 2*(a*y-b*x)
        return (x + w*u + b*t-c*v, y + w*v + c*u-a*t, z + w*t + a*v-b*u)

    for i, (motions, wrist) in enumerate(((main, 12), (off, 8))):
        model = arc[ITEM[("model", "offhand_model")[i]], KINDS[".mod"]]
        low = struct.unpack_from("<3f", model, 80)
        high = struct.unpack_from("<3f", model, 96)
        axis = max(range(3), key=lambda j: high[j] - low[j])
        tip = max((high[axis], low[axis]), key=abs)
        socket = g.get(motions + 12)
        g.run(socket, out, actor, 0, 0, 0, 0)
        joint, *back = struct.unpack("<I8f", g.cpu.mem_read(out, 36))
        assert joint == 2 and back[:3] == [27. if i else -27., 47., -22. - 7.5*i]
        direction = rotate(back[3:7], [tip if j == axis else 0. for j in range(3)])
        assert direction[0] * (1-2*i) > 0 and direction[1] < 0 and direction[2] < 0, direction
        curve = rotate(back[3:7], [1., 0., 0.])
        assert direction[0] * curve[0] < 0 and curve[1] < 0, curve
        g.run(socket, out, actor, 0x10002, 1, 0, 0)
        joint, *pose = struct.unpack("<I8f", g.cpu.mem_read(out, 36))
        assert joint == wrist and abs(back[7] / pose[7] - .73) < 1e-4
        assert abs((high[axis] - low[axis]) * pose[7] - 201.) < 0.01
        # GU changes the drawn flag on entry. Allow the hand to reach the
        # grip before changing joints, then grow around that point.
        for request, frames in (
            (5002, (9., 10., 17., 23.)), *((req, (44., 43., 32., 22.) if i else (34., 33., 23., 14.)) for req in (5003, 5009)),
            *((0x10000 | slot, (1., 2., 5.5, 9.)) for slot in (DRAW_CUTS, DRAW_DASH, DRAW_CRY, DRAW_LIONS_CLAW)),
        ):
            for frame, parent, scale in zip(
                frames, (2, wrist, wrist, wrist), (back[7], back[7], (pose[7] + back[7]) / 2, pose[7])
            ):
                bits, = struct.unpack("<I", struct.pack("<f", frame))
                g.run(socket, out, actor, request, int(request not in (5003, 5009)), bits, 0)
                joint, *actual = struct.unpack("<I8f", g.cpu.mem_read(out, 36))
                assert joint == parent and actual[:7] == (back if joint == 2 else pose)[:7]
                assert abs(actual[7] - scale) < .01, (request, frame, actual[7], scale)
        verify_blade_mesh(model, shapes, i, pose, BLADE_RADIUS, rotate)


def verify_manual(g):
    from verify_manual import expand

    pages = [expand(p) for p in (ROOT / "src/manual.txt").read_text().strip().split("\n\n")]
    panel, cursor, vt, arrows, current = (g.alloc(n) for n in (1520, 100, 80, 140, 4))
    g.put(panel + 84, arrows)
    g.put(cursor, vt)
    g.put(vt + 36, current)
    g.stub(current, lambda *_: page)
    g.cpu.mem_write(panel + 81, bytes((15, 0, 255)))
    for addr in (0x54533C, 0x56E538, 0x56E6A8, 0x65EB68, 0x54EDEC, 0x600DE4, 0x54EE34,
                 0x56E528, 0x56E530, 0x550354, 0x56E6FC, 0x65D424, 0x65D464):
        g.stub(addr, lambda *_: 0)
    texts = []
    g.stub(0x56E808, lambda _, group, field, ptr: texts.append(g.string(ptr)) or 0)
    g.run(g.hooks[0x646A3C], panel, cursor)
    assert g.cpu.mem_read(panel + 80, 1)[0] == len(pages)
    for page, expected in enumerate(pages):
        texts.clear()
        g.run(g.hooks[0x646AD0], panel)
        if "\t" in expected:
            assert all(part in texts for line in expected.splitlines() for part in line.split("\t"))
        else:
            assert expected.replace("\n", "\r\n") in texts
    panel, dialog, pad = g.alloc(1520), g.alloc(128), g.alloc(27704)
    g.put(0x188C670, pad)
    g.stub(0x65E580, lambda *_: 0)
    g.stub(0x65EFD0, lambda *_: dialog)
    g.stub(0x65F190, lambda _, body, *_args: texts.append(g.string(body)) or 1)
    g.put(pad + 27644, 0x2000)
    for page in pages:
        g.run(g.hooks[0x5CB780], panel)
        assert page.replace("\t", "　").replace("\n", "\r\n") in texts[-1]
        g.put(pad + 27644, 0x20)
    print(f"Verified all {len(pages)} pages in the hunter notes and pause menu")


def smith_picker(f):
    g, owner = f.g, f.owner
    panel = g.alloc(112)
    g.put(g.get(owner + 52) + 25*4, panel)
    g.put(panel + 84, owner + 8036)
    return panel


def smith_sections(f, enabled):
    from verify_trade import A
    from verify_hunter_party import replace

    g, owner = f.g, f.owner
    panel = smith_picker(f)
    labels = {}
    replace(g, 0x56EA08, lambda p, row, part, label: labels.update({row: g.string(label)}))
    replace(g, 0x560E90, lambda *_: 0)
    f.press(A)
    assert bytes(g.cpu.mem_read(owner + 4, 3)) == bytes([7, 26, 0])
    assert g.cpu.mem_read(panel + 90, 4) == bytes([*enabled, 0])
    assert [labels[i] for i in (16, 18, 19, 20)] == ["装备强化", "强化武器", "战灰", "质变"], labels
    assert [f.icons[i, 2] for i in (18, 19, 20)] == [252] * 3
    assert g.cpu.mem_read(owner + 8050, 1)[0] == 3


def enter_section(f, index):
    from verify_trade import A, DOWN
    for _ in range(index):
        f.press(DOWN)
    f.press(A)
    assert bytes(f.g.cpu.mem_read(f.owner + 4, 3)) == bytes([7, 25, 0])
    assert f.g.half(f.owner + 8052) == 0


def verify_smith_pages(elf):
    from verify_style import SAVE
    from verify_trade import A, B, LEFT, RIGHT, Facility, setup_items
    from verify_weapon_views import presentation

    g, _ = load(elf, (PROVIDER, PLUGIN))
    doc = json.loads(character_save({}, equipment=ITEM["id"], upgrade=3))
    box = doc["data"]["equipment_box"]
    box.update(next_id=4, positions={"1": 157, "2": 158, "3": 159})
    box["instances"]["2"] = {"equipment": RUINS["id"]}
    box["instances"]["3"] = {"equipment": RIVERS["id"]}
    g.files[SAVE] = json.dumps(doc).encode()
    select_character(g, 0)
    g.put(0x188C670, g.alloc(27704))
    g.put(0x1899220, g.alloc(64))
    g.put(0x1899458, g.alloc(64))
    setup_items(g)
    f = Facility(g, True)
    f.connect()
    f.press(B)
    f.open_upgrades()
    owner = f.owner
    cursor = owner + 8072
    panel, _, _, labels, numbers, _ = presentation(g)
    g.put(g.get(owner + 52) + 5*4, panel)
    g.put(panel + 76, cursor)

    def check(page, mode=7):
        assert g.half(owner + 8384) == 1  # The storage grid stays on page two.
        state = (g.half(cursor + 20), g.cpu.mem_read(cursor + 13, 1)[0],
                 g.cpu.mem_read(cursor + 14, 1)[0], g.get(cursor + 24), g.get(panel + 248))
        assert state == (2, page, 2, mode, (1, 5)[page]), state

    # Simulate the footer left by an empty slot, a four-page weapon or a gun.
    for old_count, old_index in ((1, 0), (4, 3), (6, 1)):
        g.run(0x54EDEC, cursor, old_count, 7, 0)
        g.cpu.mem_write(cursor + 13, bytes([old_index]))
        f.press(RIGHT)
        check(0)
        assert labels[17, 3] == RUINS["name"]
        f.press(0x20000)
        check(1)
        assert labels[6, 1].startswith(RUINS["details"])
        f.press(0x80000)
        check(0)
        f.press(0x20000)
        check(1)
        f.press(LEFT)
        check(0)
        assert labels[17, 3] == ITEM["name"] and numbers[17, 7] == 4
        f.press(0x20000)
        check(1)
        assert labels[6, 1].startswith(ITEM["details"])
    f.press(RIGHT)
    f.press(0x20000)
    f.press(RIGHT)
    check(0)
    assert labels[17, 3] == RIVERS["name"]
    smith_picker(f)
    f.press(A)
    check(0, 5)
    assert g.get(panel + 88) == 1
    f.press(0x200)
    check(1, 5)
    assert labels[6, 1].startswith(RIVERS["details"])
    f.press(B)
    check(0)
    assert g.get(panel + 88) == 2
    print("Verified independent smithy pages across grid moves, detail paging and submenu return")


def verify_ash_of_war(elf, arc):
    from verify_style import SAVE, save_character
    from verify_trade import A, B, DOWN, RIGHT, Facility, setup_items
    from verify_weapon_catalogue import stub
    from verify_weapon_views import presentation, special_tables

    spear = dict(
        ITEM,
        id=40003,
        name="Test Spear",
        traits=[{"template": "tarnished:moveset", "params": {"set": "starscourge", "category": "spear"}}],
    )
    g, callbacks = load(elf, (PROVIDER, PLUGIN), extra=(spear,))
    wcm = api_for(g, b"mhgu::WeaponCustomizationV2", b"WCM2")
    params_for_instance = g.get(wcm + 8)
    buf = g.alloc(8)
    assert g.run(params_for_instance, 0, buf) == 1
    assert bytes(g.cpu.mem_read(buf, 8)) == bytes(8)

    def open_smithy():
        f = Facility(g, True)
        f.connect()
        f.press(B)
        f.open_upgrades()
        return f, f.owner

    def check_panel(expected_cat, expected_ash):
        p, cur, cat, lbls, _, sh = presentation(g)
        special_tables(g, cat)
        stub(g, 0x13C208, lambda *_: 0)
        for pg, ep in ((0, 1), (1, 5)):
            g.cpu.mem_write(cur + 13, bytes([pg]))
            lbls.clear()
            sh.clear()
            g.run(0x57F468, p, record, 0, 0, 0, 0x10048, 0, 0)
            assert g.get(p + 248) == ep
            if ep == 1:
                assert sh[2, 39] == 1 and lbls[2, 40] == expected_cat, (sh, lbls)
                assert sh[2, 50] == 1 and lbls[2, 51] == expected_ash, (sh, lbls)
                assert sh[2, 52] == 0
            else:
                assert expected_cat in lbls[6, 1] and expected_ash in lbls[6, 1], lbls

    # 1. Detail panel before binding: category + unbound Ash of War + page 5 suffix.
    g.put(0x1899220, g.alloc(64))
    g.put(0x1899458, g.alloc(64))
    if g.get(0x1885B58) == 0:
        mgr = g.alloc(40032)
        g.put(0x1885B58, mgr)
    local_eq = g.get(0x1885B58) + 124
    g.stub(0x276278, lambda *_: 0)
    g.stub(0x275A30, lambda *_: local_eq)
    record = local_eq + 24
    g.put(record + 4, 7 | (1 << 16))
    check_panel("武器类型：特大剑", "战灰：无")

    # 2. Smithy Equipment Upgrade: bind Lion's Claw, save V3, reload, unbind back to V2.
    wallet = g.get(0x1897F78)
    g.put(wallet + 36, 10000)
    g.put(0x188C670, g.alloc(27704))
    setup_items(g)
    facility, owner = open_smithy()
    assert g.get(owner + 11808) & 4, "customization flag missing in smithy box_details"
    smith_sections(facility, (1, 1, 1))
    enter_section(facility, 0)
    assert g.half(owner + 100) == 1 and g.half(owner + 10464) == 1
    facility.press(B)
    assert g.cpu.mem_read(owner + 5, 1)[0] == 26
    enter_section(facility, 1)
    assert g.half(owner + 100) == 1 and g.half(owner + 10464) == 0x4000
    assert g.half(owner + 10452) == 0
    assert g.string(g.get(owner + 11616 + 16)) == "战灰：狮子斩"
    for key in (A, A, 0):
        facility.press(key)
    assert g.get(wallet + 36) == 10000  # Free Ash of War binding.
    assert g.run(params_for_instance, 0, buf) == 1
    assert bytes(g.cpu.mem_read(buf, 8)) == bytes([1, 0, 0, 0, 0, 0, 0, 0])

    # Detail panel after binding Lion's Claw.
    check_panel("武器类型：特大剑", "战灰：狮子斩")

    # Save V3 round-trip and reload.
    old_save = g.files[SAVE]
    backup = SAVE.replace(".json", ".v2.bak")
    save_character(g)
    saved = json.loads(g.files[SAVE])
    assert saved["version"] == 3 and g.files[backup] == old_save
    assert saved["data"]["equipment_box"]["instances"]["1"]["parameters"] == {"custom": [1]}
    select_character(g, 0)
    assert g.run(params_for_instance, 0, buf) == 1
    assert bytes(g.cpu.mem_read(buf, 8)) == bytes([1, 0, 0, 0, 0, 0, 0, 0])

    # Re-open upgrade menu: Lion's Claw is dimmed (active) and 卸下战灰 is selectable.
    facility, owner = open_smithy()
    smith_sections(facility, (1, 1, 1))
    enter_section(facility, 1)
    assert g.half(owner + 100) == 2
    assert g.half(owner + 10452) == 0x200 and g.half(owner + 10452 + 48) == 0
    assert g.string(g.get(owner + 11616 + 24 + 16)) == "卸下战灰"
    for key in (DOWN, A, A, 0):
        facility.press(key)
    assert g.run(params_for_instance, 0, buf) == 1
    assert bytes(g.cpu.mem_read(buf, 8)) == bytes(8)
    save_character(g)
    assert json.loads(g.files[SAVE])["version"] == 2

    # Max level (Lv.8) still allows opening customization menu via flags |= 4.
    g.files[SAVE] = character_save({}, equipment=40000, upgrade=7)
    select_character(g, 0)
    facility, owner = open_smithy()
    assert g.get(owner + 11808) & 4
    smith_sections(facility, (0, 1, 1))
    facility.press(A)
    assert g.cpu.mem_read(owner + 5, 1)[0] == 26
    enter_section(facility, 1)
    assert g.half(owner + 100) == 1 and g.string(g.get(owner + 11616 + 16)) == "战灰：狮子斩"
    facility.press(B)
    assert g.cpu.mem_read(owner + 8049, 1)[0] == 1
    facility.press(B)
    assert g.cpu.mem_read(owner + 5, 1)[0] == 1

    # Incompatible weapon category (spear) shows its category, omits Lion's Claw, and still allows infusions.
    g.files[SAVE] = character_save({}, equipment=40003, upgrade=7)
    select_character(g, 0)
    check_panel("武器类型：枪", "战灰：无")
    facility, owner = open_smithy()
    assert g.get(owner + 11808) & 4
    smith_sections(facility, (0, 0, 1))
    enter_section(facility, 2)
    assert g.half(owner + 100) == 8 and g.string(g.get(owner + 11616 + 16)) == "质变：厚重"

    # 3. Combat: unbound passthrough vs bound Lion's Claw via ZR.
    g, callbacks = load(elf, (PROVIDER, PLUGIN))
    actor, pad, set_action, events = setup_hunt(g, arc, callbacks)
    settings = g.get(0x1897F78)

    def current():
        return g.half(actor + 9478), g.half(actor + 9482)

    def tick(frame, buttons=0, *, elapsed=2.):
        g.cpu.mem_write(actor + 1280, struct.pack("<ff", frame, 300.))
        pad.poll(buttons, elapsed=elapsed)
        pad.dispatch()
        return current()

    def reset(drawn=True, stamina=900.):
        set_action(1, 0)
        g.put(actor + 10057, int(drawn))
        g.put(actor + SUPER_ARMOR, 0)
        g.put(actor + 10296, 0)
        g.cpu.mem_write(actor + 5088, struct.pack("<f", stamina))
        tick(0)
        for key in ("changes", "costs", "hits", "sounds", "fx", "world", "anchors", "stopped", "owners"):
            events[key].clear()
        for offset in (12320, 12504):
            g.run(0x1687A8, actor + offset)

    # ZR passes through until an eligible Ash of War is bound.
    reset(True)
    assert tick(0, ZR) == (1, 0)
    assert g.half(actor + 5112) & ZR

    # Bind Lion's Claw via V3 save reload.
    data = json.loads(character_save({}, equipment=40000))
    data["version"] = 3
    data["data"]["equipment_box"]["instances"]["1"]["parameters"] = {"custom": [1]}
    g.files[SAVE] = json.dumps(data).encode()
    select_character(g, 0)

    # Rejected inputs must not interfere with stamina recovery.
    reset(True, stamina=149.)
    g.put(actor + 10092, 0)
    assert tick(0, ZR) == (1, 0) and not events["costs"]
    assert g.get(actor + 10092) == 0
    reset(True)
    assert tick(0, ZL | ZR) == (1, 0)
    assert tick(0, ZR) == (1, 0)

    # Drawn neutral + ZR triggers Lion's Claw (slot 18), blend 3 from idle.
    reset(True)
    assert tick(0, ZR) == (16, 0x8000 + LIONS_CLAW)
    assert g.get(actor + 10092) != 0
    check_super_armor(g, actor, 4., impact=4.)
    # Longer existing impact resistance is preserved without truncation.
    g.cpu.mem_write(actor + 10296, struct.pack("<f", 18.))
    packed_idle = g.run(ENCODE, actor, 5001)
    g.cpu.mem_write(actor + 1204, struct.pack("<H", packed_idle))
    g.run(WEAPON_DISPATCH, actor)
    assert g.half(actor + 1204) == LIONS_CLAW
    blend, = struct.unpack("<f", g.cpu.mem_read(actor + 4340, 4))
    assert blend == 3.
    assert events["costs"] == [(actor, -150.)], events["costs"]
    tick(10)
    check_super_armor(g, actor, 4., impact=18.)
    g.put(actor + 10296, 0)
    for frame in (26, 34, 35, 38, 62, 68, 71, 73):
        tick(frame)
    assert events["hits"] == [(0, 115, 5.)], events["hits"]
    assert len(events["sounds"]) == 6
    check_super_armor(g, actor, 4., impact=4.)
    # Heavy armor tapers to the exact end of the flip/slam window (frame 77) and stops during recovery.
    for frame, expected_impact in ((75, 2.), (76, 1.), (77, 0.), (90, 0.)):
        g.put(actor + 10296, 0)
        tick(frame)
        check_super_armor(g, actor, 4., impact=expected_impact)
    # Cancel at frame 111 via X into LIGHT_3 (slot 4); ordinary attacks never grant +10296.
    assert tick(100, X) == (16, 0x8000 + LIONS_CLAW)
    check_super_armor(g, actor, 4., impact=0.)
    g.put(actor + 10092, 0)
    assert tick(111) == (16, 0x8004)
    assert g.get(actor + 10092) == 0
    check_super_armor(g, actor, 4., impact=0.)

    # Neither Special Attack layout nor its virtual key can cast the ash.
    for flag, key in ((0, 0x4000), (1, 0x2000)):
        g.cpu.mem_write(settings + 17517, bytes([flag]))
        reset(True)
        assert tick(0, key) == (1, 0)
        assert g.half(actor + 5112) & key
        assert tick(0, 0x1000) == (1, 0)
        assert tick(0, ZR) == (16, 0x8000 + LIONS_CLAW)
        assert not g.half(actor + 5112) & ZR

    # Sheathed neutral + ZR enters the draw variant.
    g.cpu.mem_write(settings + 17517, bytes(1))
    reset(False)
    assert tick(0, ZR) == (16, 0x8000 + LIONS_CLAW)
    check_super_armor(g, actor, 4., impact=4.)
    g.run(WEAPON_DISPATCH, actor)
    assert g.half(actor + 1204) == DRAW_LIONS_CLAW

    # Chain from LIGHT_1 via ZR into Lion's Claw.
    reset(True)
    assert tick(0, X) == (16, 0x8002)
    g.run(WEAPON_DISPATCH, actor)
    assert tick(58, ZR) == (16, 0x8002)
    assert tick(66) == (16, 0x8000 + LIONS_CLAW)

    # Recovery to idle at frame 116.
    g.run(WEAPON_DISPATCH, actor)
    assert tick(113) == (16, 0x8000 + LIONS_CLAW)
    assert tick(116) == (1, 0)
    print("Verified weapon categories, panel display, smithy Ash of War binding/unbinding, V3 save, ZR, Special Attack passthrough and Lion's Claw combat")


def verify_infusions(elf, arc):
    from verify_trade import A, B, DOWN, RIGHT, Facility, setup_items
    from verify_weapon_catalogue import stub
    from verify_weapon_ids import SAVE, save_character
    from verify_weapon_views import presentation, special_tables
    from verify_hunter_party import Hunt, replace

    g, callbacks = load(elf, (PROVIDER, PLUGIN))
    wcm2 = api_for(g, b"mhgu::WeaponCustomizationV2", b"WCM2")
    assert wcm2
    params_for_actor = g.get(wcm2 + 4)
    params_for_instance = g.get(wcm2 + 8)
    buf = g.alloc(8)

    g.put(0x1899220, g.alloc(64))
    g.put(0x1899458, g.alloc(64))
    if g.get(0x1885B58) == 0:
        g.put(0x1885B58, g.alloc(40032))
    local_eq = g.get(0x1885B58) + 124
    g.stub(0x276278, lambda *_: 0)
    g.stub(0x275A30, lambda *_: local_eq)
    record = local_eq + 24
    g.put(record + 4, 7 | (1 << 16))

    def save_with(equipment_id, upgrade, custom=None, decorations=None):
        data = json.loads(character_save({}, equipment=equipment_id, upgrade=upgrade))
        inst = data["data"]["equipment_box"]["instances"]["1"]
        if custom:
            data["version"] = 3
            inst["parameters"] = {"custom": list(custom)}
        if decorations:
            inst["decorations"] = list(decorations)
        g.files[SAVE] = json.dumps(data).encode()
        select_character(g, 0)

    def read_stats():
        atk = g.run(0xDB7E0, record)
        aff = g.run(0xDB88C, record)
        if aff >= 0x80000000:
            aff -= 0x100000000
        sharp = g.run(0xDB900, record)
        elem = g.run(0xDB984, record, 0)
        mag = g.run(0xDBA5C, record, 0)
        slots = g.run(0xDB66C, record)
        return (atk, aff, sharp, slots, elem, mag)

    # 1. Verify all 14 infusions at Lv.8 on Colossal Sword (40000) and Katana (40002).
    # (infusion_id, atk, aff, sharp, slots, elem, colossal_mag, katana_mag)
    lv8_table = [
        (0, 340, 0, 9, 2, 0, 0, 0),       # 标准
        (1, 390, -10, 7, 0, 0, 0, 0),     # 厚重
        (2, 300, 30, 11, 2, 0, 0, 0),     # 锋利
        (3, 315, 10, 10, 3, 0, 0, 0),     # 优质
        (4, 330, 5, 9, 0, 0, 0, 0),       # 魔力
        (5, 305, 0, 9, 2, 1, 75, 54),     # 火
        (6, 305, 0, 9, 2, 2, 75, 54),     # 水
        (7, 305, 0, 9, 2, 3, 75, 54),     # 雷
        (8, 305, 0, 9, 2, 5, 75, 54),     # 冰
        (9, 305, 0, 9, 2, 4, 75, 54),     # 龙
        (10, 305, 0, 9, 2, 6, 44, 34),    # 毒
        (11, 290, 0, 8, 1, 7, 34, 27),    # 麻痹
        (12, 290, 0, 8, 1, 8, 34, 27),    # 睡眠
        (13, 305, 0, 9, 2, 9, 44, 34),    # 爆破
    ]
    for inf_id, atk, aff, sharp, slots, elem, c_mag, k_mag in lv8_table:
        custom = [0, 0, inf_id] if inf_id else None
        save_with(ITEM["id"], 7, custom=custom)
        assert read_stats() == (atk, aff, sharp, slots, elem, c_mag), (inf_id, "colossal", read_stats())
        save_with(RIVERS["id"], 7, custom=custom)
        assert read_stats() == (atk, aff, sharp, slots, elem, k_mag), (inf_id, "katana", read_stats())

    # Spot-check Lv.1 scaling (base attack 100, slots 0, sharpness 0).
    for inf_id, expected in (
        (1, (115, -10, 0, 0, 0, 0)),   # 厚重 Lv.1
        (2, (90, 30, 2, 0, 0, 0)),     # 锋利 Lv.1
        (3, (95, 10, 1, 1, 0, 0)),     # 优质 Lv.1 (+1 slot -> 1)
        (4, (95, 5, 0, 0, 0, 0)),      # 魔力 Lv.1
        (5, (90, 0, 0, 0, 1, 22)),     # 火 Lv.1 (colossal 22)
    ):
        save_with(ITEM["id"], 0, custom=[0, 0, inf_id])
        assert read_stats() == expected, (inf_id, "lv1", read_stats())

    # 2. Rivers of Blood keeps inherent bleed (base=34) when Fire-infused.
    save_with(RIVERS["id"], 7, custom=[0, 0, 5])
    p, cur, cat, lbls, _, sh = presentation(g)
    special_tables(g, cat)
    stub(g, 0x13C208, lambda *_: 0)
    for pg, ep in ((0, 1), (1, 5)):
        g.cpu.mem_write(cur + 13, bytes([pg]))
        lbls.clear(); sh.clear()
        g.run(0x57F468, p, record, 0, 0, 0, 0x10048, 0, 0)
        assert g.get(p + 248) == ep
        if ep == 1:
            assert sh[2, 39] == 1 and lbls[2, 40] == "刀｜质变：火", (sh, lbls)
            assert sh[2, 50] == 1 and lbls[2, 51] == "战灰：无", (sh, lbls)
        else:
            assert "质变：火" in lbls[6, 1] and "出血基础值：34" in lbls[6, 1], lbls[6, 1]

    # 3. Orthogonal Ash of War + Infusion switching in smithy, plus slot-shrink jewel return & full-box block.
    wallet = g.get(0x1897F78)
    g.put(wallet + 36, 10000)
    g.put(0x188C670, g.alloc(27704))
    setup_items(g)
    jewel_id = 2638
    item_table = g.get(0x18583A8)
    g.put(item_table + 44, 1)
    jewel_row = g.alloc(16)
    g.put(jewel_row + 4, 1)  # 1-slot jewel
    stub(g, 0x194230, lambda _tbl, item, *_: jewel_row if item == jewel_id else 0)
    item_box = g.get(0x1858438)
    box_free = [0]
    returned = []
    stub(g, 0x1999B4, lambda *_: 1)
    stub(g, 0x199934, lambda *_: box_free[0])
    stub(g, 0x1990DC, lambda _box, item, count, *_: (returned.append((item, count)), 1)[1])

    # Equip Lv.8 Starscourge with Lion's Claw + Quality infusion (3 slots) and 3x 1-slot jewels installed.
    save_with(ITEM["id"], 7, custom=[1, 0, 3], decorations=[jewel_id, jewel_id, jewel_id])
    assert read_stats() == (315, 10, 10, 0, 0, 0)  # 3 slots, 3 used -> 0 free

    def open_smithy():
        f = Facility(g, True)
        f.connect()
        f.press(B)
        f.open_upgrades()
        return f, f.owner

    # Only infusions appear in this list. Full box blocks reducing slots.
    facility, owner = open_smithy()
    smith_sections(facility, (0, 1, 1))
    enter_section(facility, 2)
    assert g.string(g.get(owner + 11616 + 16)) == "质变：厚重"
    assert g.half(owner + 10452) == 2
    assert g.half(owner + 10452 + 2*48) == 0x200  # Quality already active.
    box_free[0] = 4
    facility, owner = open_smithy()
    smith_sections(facility, (0, 1, 1))
    enter_section(facility, 2)
    assert g.half(owner + 10452) == 0
    for key in (A, A, 0):
        facility.press(key)
    assert g.run(params_for_instance, 0, buf) == 1
    assert bytes(g.cpu.mem_read(buf, 8)) == bytes([1, 0, 1, 0, 0, 0, 0, 0])
    assert returned == [(jewel_id, 1), (jewel_id, 1), (jewel_id, 1)], returned
    assert read_stats() == (390, -10, 7, 0, 0, 0)

    # Unbinding Ash of War preserves Heavy infusion ([0, 0, 1]).
    facility, owner = open_smithy()
    smith_sections(facility, (0, 1, 1))
    enter_section(facility, 1)
    for key in (DOWN, A, A, 0):
        facility.press(key)
    assert g.run(params_for_instance, 0, buf) == 1
    assert bytes(g.cpu.mem_read(buf, 8)) == bytes([0, 0, 1, 0, 0, 0, 0, 0])

    # Page 2 in smithy: select "解除质变（标准）" to clear Heavy infusion and return to V2 save cleanly.
    facility, owner = open_smithy()
    smith_sections(facility, (0, 1, 1))
    enter_section(facility, 2)
    facility.press(RIGHT)
    assert g.half(owner + 100) == 6
    assert g.string(g.get(owner + 11616 + 5 * 24 + 16)) == "解除质变（标准）"
    facility.press(B)
    assert g.cpu.mem_read(owner + 8049, 1)[0] == 2 and g.half(owner + 8052) == 0
    facility.press(A)
    assert g.half(owner + 100) == 8 and g.half(owner + 8052) == 0
    facility.press(RIGHT)
    for key in (DOWN, DOWN, DOWN, DOWN, DOWN, A, A, 0):
        facility.press(key)
    assert g.run(params_for_instance, 0, buf) == 1
    assert bytes(g.cpu.mem_read(buf, 8)) == bytes(8)
    assert read_stats() == (340, 0, 9, 2, 0, 0)
    save_character(g)
    assert json.loads(g.files[SAVE])["version"] == 2

    # 4. Magic infusion grants Deviant-style 1.2x Hunter Art and Alchemy gauge accumulation.
    g_art, cb_art = load(elf, (PROVIDER, PLUGIN))
    actor_art, _, _, _ = setup_hunt(g_art, arc, cb_art)
    art_received = []
    alchemy_received = []
    assert 0x1722C0 in g_art.hooks and 0x2A2720 in g_art.hooks and 0x11E3690 in g_art.hooks
    g_art.stub(0x2A2720, lambda player, amt, *_: (art_received.append((player, amt)), 0)[1])
    g_art.stub(
        0x11E3690,
        lambda player, amt, kind, *_: (alchemy_received.append((player, amt, kind)), 0)[1],
    )

    def hit_art_body(c, _pc, _size, _):
        player = g_art.get(c.reg_read(arm.UC_ARM_REG_SP))
        c.reg_write(arm.UC_ARM_REG_R0, player)
        c.reg_write(arm.UC_ARM_REG_R1, 100)
        c.reg_write(arm.UC_ARM_REG_PC, g_art.hooks[0x2A2720])

    g_art.cpu.hook_add(UC_HOOK_CODE, hit_art_body, begin=0x1722C0, end=0x1722C0)

    def check_art_gauge(inf_id, expected_hit, expected_alch):
        data = json.loads(character_save({}, equipment=ITEM["id"], upgrade=7))
        if inf_id:
            data["version"] = 3
            data["data"]["equipment_box"]["instances"]["1"]["parameters"] = {"custom": [0, 0, inf_id]}
        g_art.files[SAVE] = json.dumps(data).encode()
        select_character(g_art, 0)
        mgr = g_art.get(0x1885B58)
        g_art.put(actor_art + 5060, mgr + 124)
        art_received.clear(); alchemy_received.clear()
        g_art.run(g_art.hooks[0x1722C0], 0, 0, 0, 0, actor_art)
        g_art.run(g_art.hooks[0x11E3690], actor_art, 100, 1)
        g_art.run(g_art.hooks[0x11E3690], actor_art, 100, 6)  # Alchemy kind >= 6 is not scaled.
        assert art_received == [(actor_art, expected_hit)], (inf_id, art_received)
        assert alchemy_received == [(actor_art, expected_alch, 1), (actor_art, 100, 6)], (inf_id, alchemy_received)

    check_art_gauge(0, 100, 100)  # Standard
    check_art_gauge(1, 100, 100)  # Heavy
    check_art_gauge(4, 120, 120)  # Magic -> 1.2x Hunter Art & Alchemy gauge
    check_art_gauge(5, 100, 100)  # Fire

    # 5. Multiplayer WCM2 CustomParams sync: send_equipment (0x202640) -> receive (0x202894).
    g_net, cb_net = load(elf, (PROVIDER, PLUGIN))
    _, _, _, _ = setup_hunt(g_net, arc, cb_net)
    h = Hunt(g_net)
    h.occupied.add(2)
    g_net.put(0x18843F0, g_net.alloc(0x16280))
    for address in (0x4D31E8, 0x4D399C, 0x561F44, 0x2861C4):
        replace(g_net, address, lambda *_: 0)
    replace(g_net, 0x13EFE3C, lambda dst, src, n, _: g_net.cpu.mem_write(dst, bytes(g_net.cpu.mem_read(src, n))))

    # Equip local player with Lv.8 Starscourge + Lion's Claw + Fire infusion ([1, 0, 5]).
    data = json.loads(character_save({}, equipment=ITEM["id"], upgrade=7))
    data["version"] = 3
    data["data"]["equipment_box"]["instances"]["1"]["parameters"] = {"custom": [1, 0, 5]}
    g_net.files[SAVE] = json.dumps(data).encode()
    select_character(g_net, 0)
    mgr_net = g_net.get(0x1885B58)
    local_net_eq = mgr_net + 124

    # Capture the exact outgoing cEquip buffer and flags passed by hooked 0x202640 to original!(process, eq, attr).
    captured = []
    g_net.stub(
        g_net.trampolines.get(0x202640, 0x202640),
        lambda _proc, eq, attr, *_: (
            captured.append((bytes(g_net.cpu.mem_read(eq, 1376)), attr)),
            0,
        )[1],
    )
    g_net.run(g_net.hooks[0x202640], g_net.alloc(128), local_net_eq, 0)
    assert len(captured) == 1
    sent_eq, sent_attr = captured[0]
    assert sent_attr == (0x98000000 | (7 << 17) | (ITEM["id"] << 1)), hex(sent_attr)
    assert sent_eq[40:44] == b"WCM2", sent_eq[40:64]
    assert sent_eq[44:52] == bytes([1, 0, 5, 0, 0, 0, 0, 0]), sent_eq[44:52]

    # Deliver the captured packet to peer slot 2 via 0x202894.
    pkt = g_net.alloc(1472)
    g_net.cpu.mem_write(pkt + 8, sent_eq)
    g_net.put(pkt + 1400, sent_attr)
    g_net.run(0x202894, g_net.alloc(128), pkt, 2)
    # Receiving side strips the WCM2 payload before GU consumes packet + 48.
    assert bytes(g_net.cpu.mem_read(pkt + 48, 24)) == bytes(24)
    room_rec = mgr_net + 7004 + 1376 * 2 + 24
    assert g_net.run(0xDB7E0, room_rec) == 305
    assert g_net.run(0xDB984, room_rec, 0) == 1
    assert g_net.run(0xDBA5C, room_rec, 0) == 75
    assert g_net.run(0xDB66C, room_rec) == 2

    # Spawning the peer into quest preserves CustomParams for live combat queries (params_for_actor).
    loader_net = g_net.get(0x2126A64)
    g_net.put(0x2126A64, 0)
    peer_actor = h.spawn(2, h.record(2))
    g_net.put(0x2126A64, loader_net)
    wcm2_net = api_for(g_net, b"mhgu::WeaponCustomizationV2", b"WCM2")
    pfa_net = g_net.get(wcm2_net + 4)
    pbuf_net = g_net.alloc(8)
    assert g_net.run(pfa_net, peer_actor, pbuf_net) == 1
    assert bytes(g_net.cpu.mem_read(pbuf_net, 8)) == bytes([1, 0, 5, 0, 0, 0, 0, 0])

    # Tampered checksum safely falls back to Standard stats (340 atk, no element) without crashing.
    bad_eq = bytearray(sent_eq)
    bad_eq[52] ^= 0xFF
    g_net.cpu.mem_write(pkt + 8, bytes(bad_eq))
    g_net.put(pkt + 1400, sent_attr)
    g_net.run(0x202894, g_net.alloc(128), pkt, 2)
    assert bytes(g_net.cpu.mem_read(pkt + 48, 24)) == bytes(24)
    assert g_net.run(0xDB7E0, room_rec) == 340
    assert g_net.run(0xDB984, room_rec, 0) == 0
    assert g_net.run(0xDBA5C, room_rec, 0) == 0
    print("Verified WCM2 all 14 infusions, Rivers inherent bleed preservation, slot-shrink jewel return/full-box block, and multiplayer WCM2 CustomParams sync")


def verify_ruins_sockets(g, actor, callbacks, arc):
    main = callbacks["WeaponPartMotion"]
    out = g.alloc(40)
    shapes = arc[RUINS_SHAPE, KINDS[".hts"]]

    def rotate(q, v):
        x, y, z = v
        a, b, c, w = q
        u, v, t = 2*(b*z-c*y), 2*(c*x-a*z), 2*(a*y-b*x)
        return (x + w*u + b*t-c*v, y + w*v + c*u-a*t, z + w*t + a*v-b*u)

    model = arc[RUINS["model"], KINDS[".mod"]]
    low = struct.unpack_from("<3f", model, 80)
    high = struct.unpack_from("<3f", model, 96)
    axis = max(range(3), key=lambda j: high[j] - low[j])
    tip = max((high[axis], low[axis]), key=abs)
    socket = g.get(main + 12)
    g.run(socket, out, actor, 0, 0, 0, 0)
    joint, *back = struct.unpack("<I8f", g.cpu.mem_read(out, 36))
    assert joint == 2 and back[:3] == [-26., 48., -23.], (joint, back[:3])
    g.run(socket, out, actor, 0x10002, 1, 0, 0)
    joint, *pose = struct.unpack("<I8f", g.cpu.mem_read(out, 36))
    assert joint == 12 and abs(back[7] / pose[7] - .78) < 1e-4
    assert abs((high[axis] - low[axis]) * pose[7] - 210.) < 0.05
    for request, frames in (
        (5002, (9., 10., 17., 23.)), *((req, (41., 40., 29., 19.)) for req in (5003, 5009)),
        *((0x10000 | slot, (1., 2., 5.5, 9.)) for slot in (
            RUINS_DRAW_POKE, RUINS_DRAW_DASH, RUINS_DRAW_WAVE, RUINS_DRAW_LIONS_CLAW)),
    ):
        for frame, parent, scale in zip(
            frames, (2, 12, 12, 12), (back[7], back[7], (pose[7] + back[7]) / 2, pose[7])
        ):
            bits, = struct.unpack("<I", struct.pack("<f", frame))
            g.run(socket, out, actor, request, int(request not in (5003, 5009)), bits, 0)
            joint, *actual = struct.unpack("<I8f", g.cpu.mem_read(out, 36))
            assert joint == parent and actual[:7] == (back if joint == 2 else pose)[:7]
            assert abs(actual[7] - scale) < .01, (request, frame, actual[7], scale)
    verify_blade_mesh(model, shapes, 0, pose, 22., rotate)


def verify_sweeps(elf, arc, weapon, cases, charge, radius):
    from damage_target import damage_target
    from verify_hunter_party import replace

    g, callbacks = load(elf, (PROVIDER, PLUGIN), equipment=weapon["id"])
    actor, pad, set_action, events = setup_hunt(g, arc, callbacks, equipment=weapon["id"])
    monster, status, _, _, collision, _ = damage_target(g, 0x174D838)
    set_attack(g, actor, 100)
    g.cpu.mem_write(actor + 96, struct.pack("<3f", 1., 1., 1.))
    g.put(status + 880, 5000)
    g.put(status + 884, 5000)
    g.cpu.mem_write(monster + 46585, b"\1")
    g.cpu.mem_write(status + 416, b"\1")
    for pc in (0x17260C, 0x276748, 0x258FFC):
        replace(g, pc, lambda *_: 0)
    for pc in (0x70824, 0x81A14):
        replace(g, pc, lambda *_: 1)
    replace(g, 0x5CEB4, lambda _, i, *__: monster if i == 0 else 0)
    matrices = g.alloc(320)
    g.put(actor + 1172, matrices)
    g.cpu.mem_write(g.get(actor + 1176) + 8, b"\1")
    contacts = (actor + 12320, actor + 12504)

    def probe(group):
        x = 300. if group else -300.
        if weapon is ITEM:
            return (x + (20. if group else 38.), 101., 141.)
        return (x, 94., 115. if weapon is RIVERS else 145.)

    def sample(frame, angle):
        for hand, x in enumerate((-300., 300.)):
            s, c = math.sin(angle), math.cos(angle)
            g.cpu.mem_write(matrices + 16 + 160*hand, struct.pack(
                "<16f", c,0,-s,0, 0,1,0,0, s,0,c,0, x,90,0,1))
        g.cpu.mem_write(actor + 1280, struct.pack("<ff", frame, 300.))
        pad.poll(A if slot == charge else 0, elapsed=dt)
        pad.dispatch()
        g.put(collision + 10288, 0)
        active = {}
        for hit in contacts:
            if not g.cpu.mem_read(hit + 5, 1)[0]:
                continue
            group = g.get(hit + 136)
            assert g.run(g.hooks[0x1696FC], hit) == 9
            active[group] = hit
        assert active.keys() == expected.keys(), (slot, frame, events["hits"], active)
        return active

    def damage(hit, point):
        g.run(0x9D67C, monster)
        before = g.get(status + 880)
        g.cpu.mem_write(collision + 28, struct.pack("<B3x4f", 1, 3., *point))
        g.put(collision + 8224, 0)
        g.run(0x1696E4, hit)
        g.run(0x16B15C, collision)
        g.put(collision + 8224, 0)
        g.run(0x97DDC, monster)
        return before - g.get(status + 880)

    for dt in (1, 2):
        for slot, first, expected in cases:
            set_action(1, 0)
            pad.poll(0, elapsed=dt)
            pad.dispatch()
            for contact in contacts:
                g.run(0x1687A8, contact)
            g.put(actor + 10057, 1)
            g.cpu.mem_write(actor + 5088, struct.pack("<f", 900.))
            if slot == charge:
                pad.poll(A, elapsed=dt)
            set_action(16, 0x8000 + slot)
            g.run(WEAPON_DISPATCH, actor)
            angle = 0.52 * dt
            active = sample(first, -angle)
            serials = {group: g.half(hit + 52) for group, hit in active.items()}
            assert len(set(serials.values())) == len(expected)
            for group, hit in active.items():
                assert not damage(hit, probe(group)), (slot, dt, group)
            assert sample(first + dt, angle) == active
            for group, power in expected.items():
                hit = active[group]
                at = collision + 8240 + 32*g.get(hit + 28)
                shapes = [struct.unpack("<B3x7f", g.cpu.mem_read(at + 32*i, 32)) for i in range(9)]
                assert all(r[0] == 2 and abs(r[1] - radius) < .001 for r in shapes)
                assert not damage(hit, probe(1 - group))
                assert not damage(hit, (probe(group)[0], 97., 220.))
                assert damage(hit, probe(group)) == power, (slot, dt, group, shapes)
                assert g.half(hit + 52) == serials[group]
                assert g.run(0x16BA4C, status, status + 1096, serials[group])
                assert not damage(hit, probe(group))
            sample(first + dt, angle)
            for hit in active.values():
                at = collision + 8240 + 32*g.get(hit + 28)
                static = struct.unpack("<B3x7f", g.cpu.mem_read(at, 32))
                assert math.dist(static[2:5], static[5:]) < 50.  # No old arc on hitstop.
    print("Verified blade sweep, contact isolation, duplicate frames and reach at 30/60 Hz", weapon["name"])


def verify_blade_sweeps(elf, arc):
    # Start at each blade window, including overlapping paired strikes. The left sword can be
    # GU's first contact or the second one, independently of its HTS group.
    verify_sweeps(elf, arc, ITEM, (
        (2,34,{1:16}), (2,40,{0:18}), (3,40,{0:19,1:19}),
        (4,51,{1:34}), (4,54,{0:34,1:34}), (5,24,{0:60}),
        (6,34,{0:24}), (6,48,{1:24}), (7,35,{0:31}), (7,38,{0:31,1:39}),
        (9,59,{0:43,1:43}), (10,70,{0:79}),
        (18,68,{0:115})), 10, BLADE_RADIUS)
    verify_sweeps(elf, arc, RUINS, (
        (2,26,{0:55}), (3,34,{0:56}), (4,35,{0:60}), (5,26,{0:61}),
        (6,26,{0:50}), (7,30,{0:53}), (8,65,{0:41}), (9,76,{0:66}),
        (15,68,{0:115})), 9, 22.)
    verify_sweeps(elf, arc, RIVERS, (
        (2,28,{0:32}), (3,30,{0:33}), (4,26,{0:36}), (5,26,{0:46}),
        (6,24,{0:34}), (7,32,{0:36}), (8,38,{0:24}), (8,52,{0:24}),
        (9,24,{0:21}), (9,40,{0:21}), (9,58,{0:21}),
        (10,42,{0:40}), (11,80,{0:68}), (17,85,{0:95})), 11, 17.5)


def verify_ruins(elf, arc):
    from damage_target import damage_target
    from verify_hunter_party import Hunt, action, replace
    from verify_style import SAVE

    g, callbacks = load(elf, (PROVIDER, PLUGIN), equipment=RUINS["id"])
    actor, pad, set_action, events = setup_hunt(g, arc, callbacks, equipment=RUINS["id"])
    verify_ruins_sockets(g, actor, callbacks, arc)
    # Run GU's ground movement setup and flag clear. Only the virtual reset
    # needs a stand-in, since the replay owns the hunter's movement state.
    g.cpu.hook_del(g.traps.pop(0x282FD8))
    movement_reset = g.get(g.get(actor) + 768)
    replace(g, movement_reset, lambda *_: 0)

    def check_slope_flags(hunter, slot):
        flags = g.get(hunter + 9488)
        assert flags & 0x80000003 == 0x80000003, (slot, hex(flags))
        assert bool(flags & 0x100000) == (slot != 8), (slot, hex(flags))

    hits, sounds, costs = events["hits"], events["sounds"], events["costs"]

    def current():
        return g.half(actor + 9478), g.half(actor + 9482)

    def tick(frame, buttons=0, strength=0, *, elapsed=2., stick=0):
        g.cpu.mem_write(actor + 1280, struct.pack("<ff", frame, 300.))
        pad.poll(buttons, strength=strength, elapsed=elapsed, stick=stick)
        pad.dispatch()
        return current()

    def start(slot, previous=None, blend=None, variant=None):
        assert current() == (16, 0x8000 + slot), (slot, current(), events)
        if previous is not None:
            request = 5001 if previous == 0 else 0x10000 | previous
            packed = g.run(ENCODE, actor, request)
            g.cpu.mem_write(actor + 1204, struct.pack("<H", packed))
        g.run(WEAPON_DISPATCH, actor)
        assert g.half(actor + 1204) == (slot if variant is None else variant)
        assert current() == (16, 0x8000 + slot)
        check_slope_flags(actor, slot)
        if blend is not None:
            actual, = struct.unpack("<f", g.cpu.mem_read(actor + 4340, 4))
            assert actual == blend, (previous, slot, actual, blend)

    def reset(drawn=True, stamina=900.):
        set_action(1, 0)
        g.put(actor + 10057, int(drawn))
        g.put(actor + SUPER_ARMOR, 0)
        g.put(actor + 10296, 0)
        g.cpu.mem_write(actor + 5088, struct.pack("<f", stamina))
        g.cpu.mem_write(actor + 64, struct.pack("<3f", 0., 0., 0.))
        g.put(actor + 4076, 0)
        g.put(actor + 5280, 0)
        g.run(callbacks["begin_hunt"])
        tick(0)
        for key in ("changes", "costs", "hits", "sounds", "fx", "world", "anchors", "stopped", "owners"):
            events[key].clear()
        g.gravity_hits.clear()
        for offset in (12320, 12504):
            g.run(0x1687A8, actor + offset)

    # Sheathed draw variants: X -> draw, X+stick -> Dash (53), X+A -> Crouch Poke (50), R+X+A -> Wave.
    reset(False)
    assert tick(0, X) == (1, 1)
    reset(False)
    tick(0, X, 96)
    start(7, variant=RUINS_DRAW_DASH)
    tick(30)
    assert hits == [(0, 53, 8.)], hits
    reset(False)
    tick(0, X | A)
    start(6, variant=RUINS_DRAW_POKE)
    tick(26)
    assert hits == [(0, 50, 4.)], hits

    reset(False)
    tick(0, R | X | A)
    start(8, variant=RUINS_DRAW_WAVE)
    tick(25)
    assert events["fx"] == [0, 1, 2, 3]
    set_action(1, 0)
    tick(26)
    assert len(events["stopped"]) == 4 and not g.gravity_hits

    # Drawn Light 1 -> Light 2 -> Light 3 (55 -> 56 -> 60) & Crouch Poke -> Light 2.
    reset()
    tick(0, X)
    start(2, previous=0, blend=3)
    tick(26)
    assert hits == [(0, 55, 7.)], hits
    tick(40, X)
    assert tick(48) == (16, 0x8002)
    tick(49)
    start(3, previous=2, blend=5)
    tick(34)
    assert hits[-1] == (0, 56, 6.), hits
    tick(50, X)
    tick(58)
    start(4, previous=3, blend=5)
    tick(35)
    assert hits[-1] == (0, 60, 7.), hits
    tick(82, X | A)
    start(6)
    tick(26)
    assert hits[-1] == (0, 50, 4.), hits
    tick(49, X)
    start(3, previous=6, blend=5)

    # Tap A (release before HEAVY_CHARGE_END=43) -> HEAVY (61 MV, no wave).
    reset()
    tick(0, A)
    start(9, previous=0, blend=0)
    assert tick(10) == (16, 0x8005)
    start(5, previous=9)
    tick(26)
    assert hits == [(0, 61, 3.)] and not g.gravity_hits, (hits, g.gravity_hits)

    # Terrain & damage target setup for Charged Heavy (3-step) and Wave of Destruction (7-step).
    monster, status, _, part, collision, credit = damage_target(g, 0x174D838)
    scene = g.alloc(4)
    g.put(scene, actor)
    g.put(0x21270E0, g.alloc(64))
    g.put(0x1851FE0, g.alloc(96))
    replace(g, 0x7E11C, lambda *_: 0)
    wall_at = None
    floor_fn = lambda x, z: 0.

    def terrain_ray(owner, start_ptr, end_ptr, area):
        assert owner == actor
        x0, y0, z0 = struct.unpack("<3f", g.cpu.mem_read(start_ptr, 12))
        x1, y1, z1 = struct.unpack("<3f", g.cpu.mem_read(end_ptr, 12))
        if wall_at is not None and min(z0, z1) <= wall_at <= max(z0, z1):
            return 1
        # A horizontal background ray can run into the uphill ground itself.
        for i in range(1, 17):
            t = i / 16
            floor = floor_fn(x0 + (x1 - x0)*t, z0 + (z1 - z0)*t)
            if floor is not None and y0 + (y1 - y0)*t <= floor:
                return 1
        return 0

    def surface_height(_, owner, position, __):
        x, _, z = struct.unpack("<3f", g.cpu.mem_read(position, 12))
        height = floor_fn(x, z)
        if height is None:
            return 0
        stack = g.cpu.reg_read(arm.UC_ARM_REG_SP)
        g.cpu.mem_write(g.get(stack + 4), struct.pack("<f", height))
        g.cpu.mem_write(g.get(stack + 8) + 20, struct.pack("<f", -100000.))
        return 1

    replace(g, 0x49C0C, terrain_ray)
    replace(g, 0x18192C, surface_height)

    def expand_wave(wave_hit):
        g.put(collision + 10288, 0)
        count = g.run(g.hooks[0x1696FC], wave_hit)
        assert count == 1, count
        return struct.unpack("<B3x7f", g.cpu.mem_read(collision + 8240, 32))

    # Charged Heavy: hold A past 43 -> blade 66 MV + 3-step GroundWave (20% fixed, 15 stun).
    reset()
    set_attack(g, actor, 100)
    tick(0, A)
    start(9)
    for frame in (20, 42, 43, 76, 79):
        tick(frame, A)
    assert hits == [(0, 66, 5.)], hits
    wave = g.gravity_hits[actor, 1]
    check_gravity_hit(g, actor, 1, 20, duration=12.)
    g.cpu.mem_write(g.get(0x2126764) + 104, struct.pack("<f", 1.))
    floor_fn = lambda x, z: z * 0.35
    seen_z = []
    for step_tick in range(10):
        g.run(callbacks["observe_hurt"], scene, 1)
        g.put(collision + 8224, 0)
        g.run(callbacks["enqueue"], collision)
        if g.get(collision + 8224) == wave:
            kind, radius, cx, cy, cz, *_ = expand_wave(wave)
            assert kind == 1 and abs(radius - RUINS_HEAVY_WAVE_RADIUS) < .01
            assert abs(cy - floor_fn(cx, cz)) < .01
            if not seen_z or abs(seen_z[-1] - cz) > 1.:
                seen_z.append(cz)
            g.run(0x16919C, wave)
    assert [round(z) for z in seen_z] == [120, 225, 330], seen_z
    assert events["fx"] == list(range(4, 11)) * 3, events["fx"]
    assert all(abs(y - floor_fn(x, z) - 1.) < .01 for x, y, z in events["world"])
    assert len([s for s in sounds if s in (4096 + 11, 4096 + 12)]) == 3, sounds

    # Wave of Destruction: R, 150 stamina, NO heavy armor (+10296==0), NO opening guard.
    replace(g, g.originals[0x2F2BA0], lambda *_: 0)
    reset(stamina=149.)
    assert tick(0, R) == (1, 0) and not costs
    reset()
    floor_fn = lambda x, z: z * 0.30
    set_attack(g, actor, 100)
    tick(0, R)
    assert g.run(g.hooks[0x2F2BA0], actor, 0) == 0  # No opening guard.
    start(8, previous=0, blend=3)
    assert costs == [(actor, -150.)]
    check_super_armor(g, actor, 4., impact=0.)  # Super armor only, no heavy armor.
    tick(23)
    assert not events["fx"]
    tick(24)
    tick(24)  # Duplicate sample must not restart the charge.
    assert events["fx"] == [0, 1, 2, 3] and events["anchors"] == [(actor + 4048, 12)] * 4
    tick(64)
    assert not hits
    tick(65)
    assert hits == [(0, 41, 10.)], hits
    blade = actor + 12320
    blade_serial = g.half(blade + 52)
    tick(69)
    assert not g.gravity_hits and 4101 not in sounds
    tick(70)
    assert sounds.count(4101) == 1
    check_slope_flags(actor, 8)
    check_super_armor(g, actor, 4., impact=0.)
    assert hits == [(0, 41, 10.)] and g.half(blade + 52) == blade_serial
    wave = g.gravity_hits[actor, 2]
    wave_serial = check_gravity_hit(g, actor, 2, 60, duration=31.)
    assert wave_serial != blade_serial
    # Interrupt the hunter immediately after release: blade FX stops, detached wave keeps going!
    g.stub(0x2B99D4, lambda *_: 0)  # Native damage reaction owns the next tick.
    set_action(64, 0)
    tick(72)
    assert len(events["stopped"]) == 4
    assert g.cpu.mem_read(wave + 5, 1)[0] == 1
    events["fx"].clear()
    events["sounds"].clear()
    g.cpu.mem_write(g.get(0x2126764) + 104, struct.pack("<f", 2.))
    # Verify all 7 terrain-following steps, GU's real serial deduplication (0x16B15C -> max 1 hit),
    # and 60% fixed damage + 25 stun independent of physical hitzones.
    zone = g.run(0xBAB60, monster, 0)
    g.cpu.mem_write(zone, bytes([0, 0, 0, 0, 0, 0, 0, 0, 100]))
    g.cpu.mem_write(monster + 46585, b"\1")
    g.cpu.mem_write(status + 416, b"\1")
    for pc in (0x17260C, 0x276748, 0x258FFC):
        replace(g, pc, lambda *_: 0)
    for pc in (0x70824, 0x81A14):
        replace(g, pc, lambda *_: 1)
    replace(g, 0x5CEB4, lambda _, i, *__: monster if i == 0 else 0)
    g.put(status + 880, 1000)
    g.cpu.mem_write(status + 904, struct.pack("<f", 1.))
    seen_steps = []
    hits_landed = 0
    # Stationary target uphill, inside the overlap of eruptions 4 and 5.
    target_z = 840.
    target_y = floor_fn(0., target_z)
    for _ in range(18):
        g.run(callbacks["observe_hurt"], scene, 1)
        g.put(collision + 8224, 0)
        g.run(callbacks["enqueue"], collision)
        if g.get(collision + 8224) == wave:
            kind, radius, cx, cy, cz, *_ = expand_wave(wave)
            assert kind == 1 and abs(radius - RUINS_SKILL_WAVE_RADIUS) < .01
            assert abs(cy - floor_fn(cx, cz)) < .01
            assert g.half(wave + 52) == wave_serial
            if not seen_steps or abs(seen_steps[-1] - cz) > 1.:
                seen_steps.append(cz)
            g.cpu.mem_write(collision + 28, struct.pack("<B3x7f", 1, 5., 0., target_y, target_z, 0., 0., 0.))
            before = g.get(status + 880)
            g.run(0x9D67C, monster)
            g.run(0x16B15C, collision)
            pending_ko = g.half(status + 1234)
            g.run(0x97DDC, monster)
            if before != g.get(status + 880):
                hits_landed += 1
                assert round(cz) == 737, cz
                assert before - g.get(status + 880) == 60, before - g.get(status + 880)
                assert pending_ko == 25, pending_ko
            g.run(0x16919C, wave)
    assert [round(z) for z in seen_steps] == [158 + 193 * k for k in range(7)], seen_steps
    assert hits_landed == 1, hits_landed
    assert g.run(0x16BA4C, status, status + 1096, wave_serial) == 1
    assert events["fx"] == list(range(11, 21)) * 7, len(events["fx"])
    assert all(abs(y - floor_fn(x, z) - 1.) < .01 for x, y, z in events["world"])
    assert len([s for s in events["sounds"] if s in (4096 + 13, 4096 + 14, 4096 + 15)]) == 7

    # Losing the action during the downswing closes the sword without
    # firing the wave or the impact sound.
    reset()
    tick(0, R)
    start(8)
    tick(67)
    assert hits == [(0, 41, 8.)] and g.cpu.mem_read(blade + 5, 1)[0]
    set_action(64, 0)
    tick(70)
    assert not g.cpu.mem_read(blade + 5, 1)[0]
    assert not g.gravity_hits and 4101 not in sounds

    # Wrist samples from the packaged downswing. At 30 Hz the target at
    # the middle of the blade on frame 67 is between two sampled poses.
    floor_fn = lambda x, z: 0.
    g.cpu.mem_write(actor + 96, struct.pack("<3f", 1., 1., 1.))
    g.cpu.mem_write(zone, bytes([100, 0, 0, 0, 0, 0, 0, 0, 100]))
    g.cpu.mem_write(collision + 28, struct.pack("<B3x4f", 1, 10., 6., 131., 228.))

    def contact_damage(contact):
        g.run(0x9D67C, monster)
        before = g.get(status + 880)
        g.put(collision + 8224, 0)
        g.put(collision + 10288, 0)
        if contact == blade:
            g.run(0x1696E4, contact)
        else:
            g.run(callbacks["enqueue"], collision)
        assert g.run(g.hooks[0x1696FC], contact) == (9 if contact == blade else 1)
        g.run(0x16B15C, collision)
        g.put(collision + 8224, 0)
        g.run(0x97DDC, monster)
        return before - g.get(status + 880)

    for drawn in (True, False):
        reset(drawn)
        tick(0, R if drawn else R | X | A)
        start(8, variant=8 if drawn else RUINS_DRAW_WAVE)
        for frame, wrist, damage in (
            (66, (-.397,-.092,-.913,0, -.916,.095,.389,0, .051,.991,-.122,0, -2,97,157,1), 0),
            (68, (-.386,.890,-.242,0, -.918,-.345,.197,0, .092,.298,.950,0, 3,31,150,1), 41),
        ):
            g.cpu.mem_write(g.get(actor + 1172) + 16, struct.pack("<16f", *wrist))
            tick(frame)
            assert hits == [(0, 41, 9.)] and not g.gravity_hits
            assert contact_damage(blade) == damage
        assert contact_damage(blade) == 0
        tick(70)
        g.run(callbacks["observe_hurt"], scene, 1)
        assert contact_damage(g.gravity_hits[actor, 2]) == 60
        assert contact_damage(g.gravity_hits[actor, 2]) == 0
        assert hits == [(0, 41, 9.)]

    # Keep the hurt sphere stationary while the root advances. At impact
    # the hilt is at z=152 and the old blade caps stopped around z=160.
    downswing = {
        65: (60, (-.393,-.670,-.630,0, -.919,.311,.242,0, .034,.674,-.738,0, 0,135,125,1)),
        66: (66, (-.397,-.092,-.913,0, -.916,.095,.389,0, .051,.991,-.122,0, -2,97,157,1)),
        67: (72, (-.420,.572,-.704,0, -.905,-.203,.375,0, .072,.795,.603,0, 1,56,166,1)),
        68: (79, (-.386,.890,-.242,0, -.918,-.345,.197,0, .092,.298,.950,0, 3,31,150,1)),
        69: (86, (-.331,.931,-.152,0, -.942,-.317,.111,0, .056,.180,.982,0, 0,27,147,1)),
        70: (94, (-.312,.938,-.149,0, -.949,-.299,.103,0, .052,.173,.984,0, -1,26,152,1)),
        71: (100, (-.313,.941,-.127,0, -.948,-.302,.100,0, .055,.152,.987,0, -1,27,160,1)),
    }
    g.put(status + 880, 10000)
    for drawn, (first, dt) in itertools.product((True, False), ((65, 1), (65, 2), (66, 2))):
        # Face +X for the draw variant, +Z for the drawn variant.
        def rotate(x, y, z):
            return (x, y, z) if drawn else (z, y, -x)

        for point, expected in (
            ((0, 35, 135), 41), ((0, 85, 137), 41), ((0, 28, 310), 41),
            ((60, 45, 130), 0), ((0, 25, 65), 0), ((0, 40, 375), 0),
        ):
            reset(drawn)
            g.put(actor + 4076, 0 if drawn else 0x4000)
            g.put(actor + 5280, 0 if drawn else 0x4000)
            tick(0, R if drawn else R | X | A, elapsed=dt)
            start(8, variant=8 if drawn else RUINS_DRAW_WAVE)
            g.cpu.mem_write(collision + 28, struct.pack("<B3x4f", 1, 10., *rotate(*point)))
            total = 0
            for frame in range(first, 72, dt):
                z, wrist = downswing[frame]
                g.cpu.mem_write(actor + 64, struct.pack("<3f", *rotate(0, 0, z)))
                for i in range(0, 16, 4):
                    g.cpu.mem_write(g.get(actor + 1172) + 16 + 4*i,
                                    struct.pack("<4f", *rotate(*wrist[i:i+3]), wrist[i+3]))
                tick(frame, elapsed=dt)
                total += contact_damage(blade)
                if frame == 65:
                    assert total == 0
            assert total == expected, (drawn, first, dt, point, total)
            assert contact_damage(blade) == 0
            g.run(callbacks["observe_hurt"], scene, 1)
            wave = g.gravity_hits[actor, 2]
            assert contact_damage(wave) == (0 if point[2] == 65 else 60)
            assert contact_damage(wave) == 0
    print("Verified point-blank Ruins slam, root travel, facing, reach and independent wave at 30/60 Hz")

    # Charged heavy travels farther than Wave. Use its own packaged wrist
    # and root samples, with fixed targets measured from frame 79 (z=121).
    charged_swing = {
        76: (106, (-.164,-.823,-.544,0, -.975,.052,.215,0, -.149,.565,-.811,0, 11,158,159,1)),
        77: (111, (-.272,-.415,-.868,0, -.945,-.055,.323,0, -.182,.908,-.377,0, 9,132,190,1)),
        78: (116, (-.386,.262,-.884,0, -.912,-.252,.324,0, -.138,.932,.336,0, 12,95,213,1)),
        79: (121, (-.328,.909,-.259,0, -.944,-.308,.115,0, .024,.282,.959,0, 14,54,222,1)),
        80: (125, (-.268,.963,.027,0, -.959,-.270,.090,0, .094,-.002,.996,0, 16,37,224,1)),
    }
    for first, dt in ((76, 1), (76, 2), (77, 2)):
        for point, cut, burst in (
            ((0, 35, 141), 66, 0),  # Inside the sword but short of the first eruption.
            *(((0, 35, 121 + d), 66, 20) for d in (40, 60, 80, 100, 120, 160)),
            ((0, 35, 85), 0, 0), ((80, 35, 180), 0, 0), ((20, 35, 440), 0, 0),
        ):
            reset()
            tick(0, A, elapsed=dt)
            start(9)
            tick(43, A, elapsed=dt)
            g.cpu.mem_write(collision + 28, struct.pack("<B3x4f", 1, 10., *point))
            total = 0
            for frame in range(first, 81, dt):
                z, wrist = charged_swing[frame]
                g.cpu.mem_write(actor + 64, struct.pack("<3f", 0., 0., z))
                g.cpu.mem_write(g.get(actor + 1172) + 16, struct.pack("<16f", *wrist))
                tick(frame, A, elapsed=dt)
                total += contact_damage(blade)
                if frame < 78:
                    assert total == 0
                if frame < 79:
                    assert not g.gravity_hits
            assert total == cut and contact_damage(blade) == 0, (first, dt, point, total)
            g.run(callbacks["observe_hurt"], scene, 1)
            wave = g.gravity_hits[actor, 1]
            assert contact_damage(wave) == burst and contact_damage(wave) == 0, (first, dt, point)
    print("Verified Ruins charged heavy at seven distances, side/back/tip limits and separate burst at 30/60 Hz")

    # Both entries hand back control on the same frames after the slam.
    for drawn in (True, False):
        reset(drawn)
        tick(0, R if drawn else R | X | A)
        start(8, variant=8 if drawn else RUINS_DRAW_WAVE)
        tick(70)
        assert tick(124, X if drawn else 0) == (16, 0x8008)
        if drawn:
            tick(125)
            start(2)
        else:
            assert tick(137) == (16, 0x8008)
            assert tick(138) == (1, 0)

    # Climb >80 per eruption, cross a convex crest between nodes, then descend.
    # A single straight ray between the two nodes would cut through the crest.
    reset()
    floor_fn = lambda x, z: 0.65 * min(z, 1280. - z)
    tick(0, R)
    start(8)
    tick(70)
    wave = g.gravity_hits[actor, 2]
    events["world"].clear()
    for _ in range(30):
        g.run(callbacks["observe_hurt"], scene, 1)
    assert len(events["world"]) == 70
    for i, (x, y, z) in enumerate(events["world"]):
        assert abs(z - (158 + 193 * (i // 10))) < .01
        assert abs(y - floor_fn(x, z) - 1.) < .01

    # A gap or a ledge inside a step must not be skipped even if both
    # eruption sites are at the same height.
    for obstacle in (None, 100., -100.):
        reset()
        floor_fn = lambda x, z: obstacle if 210. < z < 290. else 0.
        tick(0, R)
        start(8)
        tick(70)
        wave = g.gravity_hits[actor, 2]
        events["world"].clear()
        for _ in range(10):
            g.run(callbacks["observe_hurt"], scene, 1)
        assert not g.cpu.mem_read(wave + 5, 1)[0]
        assert len(events["world"]) == 10

    # A wall on an uphill slope still blocks the wave at step 2.
    reset()
    wall_at = 450.
    floor_fn = lambda x, z: z * 0.30
    tick(0, R)
    start(8)
    tick(70)
    wave = g.gravity_hits[actor, 2]
    events["fx"].clear()
    for _ in range(10):
        g.run(callbacks["observe_hurt"], scene, 1)
    assert not g.cpu.mem_read(wave + 5, 1)[0]
    assert len(events["fx"]) == 10 * 2  # Steps at 158 and 351 only; 544 blocked by wall at 450.

    # Cliff drop (>80 height change) stops wave cleanly at step 1.
    reset()
    wall_at = None
    floor_fn = lambda x, z: -120. if z > 300. else 0.
    tick(0, R)
    start(8)
    tick(70)
    wave = g.gravity_hits[actor, 2]
    events["fx"].clear()
    for _ in range(10):
        g.run(callbacks["observe_hurt"], scene, 1)
    assert not g.cpu.mem_read(wave + 5, 1)[0]
    assert len(events["fx"]) == 10  # Step 0 at 158 only; step 1 at 351 drops -120.

    # All 8 attack levels scale Charged Heavy wave (20%) and Wave of Destruction (60%).
    wall_at = None
    floor_fn = lambda x, z: 0.
    for upgrade, row in enumerate(RUINS["levels"]):
        atk = row["attack"]
        reset()
        set_attack(g, actor, atk)
        tick(0, A)
        start(9)
        tick(43, A)
        tick(79, A)
        check_gravity_hit(g, actor, 1, atk * 20 // 100, duration=12.)
        reset()
        set_attack(g, actor, atk)
        tick(0, R)
        start(8)
        tick(70)
        check_gravity_hit(g, actor, 2, atk * 60 // 100, duration=31.)

    # Ash of War (Lion's Claw) on Ruins Greatsword via V3 save -> slot 15/16, 115 MV, heavy armor [0,77).
    data = json.loads(character_save({}, equipment=RUINS["id"]))
    data["version"] = 3
    data["data"]["equipment_box"]["instances"]["1"]["parameters"] = {"custom": [1]}
    g.files[SAVE] = json.dumps(data).encode()
    select_character(g, 0)
    reset(True)
    assert tick(0, ZR) == (16, 0x8000 + RUINS_LIONS_CLAW)
    check_super_armor(g, actor, 4., impact=4.)
    start(RUINS_LIONS_CLAW, previous=0, blend=3)
    assert costs == [(actor, -150.)]
    tick(68)
    assert hits == [(0, 115, 5.)], hits
    check_super_armor(g, actor, 4., impact=4.)
    g.put(actor + 10296, 0)
    tick(77)
    check_super_armor(g, actor, 4., impact=0.)
    reset(False)
    assert tick(0, ZR) == (16, 0x8000 + RUINS_LIONS_CLAW)
    start(RUINS_LIONS_CLAW, variant=RUINS_DRAW_LIONS_CLAW)

    # Packaged right-wrist poses relative to the hunter. Lion's Claw
    # lands to one side, while the poke stays well above ground level.
    set_attack(g, actor, 100)
    g.put(status + 880, 10000)
    for slot, frame, power, height, distances, wrist in (
        (5, 27, 61, 35, (20, 100),
         (-.301,.944,-.133,0, -.951,-.289,.108,0, .063,.159,.985,0, 15,49,101,1)),
        (6, 27, 50, 105, (20, 40, 60),
         (.421,.902,-.096,0, -.907,.420,-.025,0, .018,.098,.995,0, -8,112,68,1)),
        (RUINS_LIONS_CLAW, 71, 115, 35, (20, 86, 120, 160),
         (-.538,.831,-.138,0, -.812,-.469,.347,0, .224,.299,.928,0, 32,25,55,1)),
    ):
        for drawn, distance in itertools.product((True,) if slot == 5 else (True, False), distances):
            reset(drawn)
            yaw = 0 if drawn else 0x4000
            g.put(actor + 4076, yaw)
            g.put(actor + 5280, yaw)
            if slot == 5:
                tick(0, A)
                start(9)
                tick(3)
                start(5)
            else:
                tick(0, X | A if slot == 6 else ZR)
                variant = RUINS_DRAW_POKE if slot == 6 else RUINS_DRAW_LIONS_CLAW
                start(slot, variant=slot if drawn else variant)

            def rotate(x, y, z):
                return (z, y, -x) if yaw else (x, y, z)

            for i in range(0, 16, 4):
                g.cpu.mem_write(g.get(actor + 1172) + 16 + 4*i,
                                struct.pack("<4f", *rotate(*wrist[i:i+3]), wrist[i+3]))
            tick(frame)
            assert not g.gravity_hits
            for point in ((0, height, -45), (110, height, 35), (0, height, 330),
                          (0, 35 if slot == 6 else 130, 40)):
                g.cpu.mem_write(collision + 28, struct.pack("<B3x4f", 1, 10., *rotate(*point)))
                assert contact_damage(blade) == 0, (slot, drawn, point)
            g.cpu.mem_write(collision + 28, struct.pack("<B3x4f", 1, 10., *rotate(0, height, distance)))
            assert contact_damage(blade) == power, (slot, drawn, distance)
            assert contact_damage(blade) == 0
    # At 30 Hz the outside corner of the female Lion's Claw blade passes
    # this point on frame 69. The near rows must not displace the tip sweep.
    reset()
    tick(0, ZR)
    start(RUINS_LIONS_CLAW)
    g.cpu.mem_write(collision + 28, struct.pack("<B3x4f", 1, 10., -22.22, 255.72, 460.30))
    for frame, z, wrist in (
        (68, 343.76, (-.2533,-.3752,-.8917,0, -.9465,-.0943,.3085,0, -.1998,.9221,-.3313,0, .62,137.93,383.30,1)),
        (70, 351.64, (-.4558,.7156,-.5293,0, -.8863,-.3097,.3444,0, .0825,.626,.7754,0, 26.01,50.72,424.20,1)),
    ):
        g.cpu.mem_write(actor + 64, struct.pack("<3f", 0., 0., z))
        g.cpu.mem_write(g.get(actor + 1172) + 16, struct.pack("<16f", *wrist))
        tick(frame, elapsed=2.)
        assert contact_damage(blade) == (115 if frame == 70 else 0)
    reset()
    print("Verified Ruins tap heavy, poke and Lion's Claw close hits, height, rotation, tip and single damage")

    # Remote peer playback of Ruins Greatsword Wave of Destruction (slot 14, buffed attack 360 -> 216).
    h = Hunt(g)
    h.occupied.add(3)
    g.put(0x18843F0, g.alloc(0x16280))
    for address in (0x4D31E8, 0x4D399C, 0x561F44, 0x2861C4):
        replace(g, address, lambda *_: 0)
    replace(g, 0x13EFE3C, lambda dst, src, n, _: g.cpu.mem_write(dst, bytes(g.cpu.mem_read(src, n))))
    packet = g.alloc(1472)
    g.cpu.mem_write(packet + 8, bytes(g.cpu.mem_read(h.record(3), 1376)))
    g.put(packet + 1400, 0x98000000 | (7 << 17) | (RUINS["id"] << 1))
    g.run(0x202894, g.alloc(128), packet, 3)
    loader = g.get(0x2126A64)
    g.put(0x2126A64, 0)
    local = h.spawn(0, h.record(0))
    peer = h.spawn(3, h.record(3))
    set_attack(g, local, 100)
    stats = g.alloc(24)
    g.put(stats + 16, 360)
    g.run(0x203C68, 0, stats, 3)
    bind_skeleton(g, peer)
    g.put(0x2126A64, loader)
    for offset in (12320, 12504):
        g.run(0x1687A8, peer + offset)
    events["costs"].clear()
    events["hits"].clear()
    g.put(peer + 10057, 0)
    action(g, peer, 16, 0x8008)
    replace(g, g.get(g.get(peer) + 768), lambda *_: 0)
    g.run(WEAPON_DISPATCH, peer)
    assert g.half(peer + 1204) == RUINS_DRAW_WAVE
    check_slope_flags(peer, 8)
    events["anchors"].clear()
    g.cpu.mem_write(peer + 1280, struct.pack("<ff", 66., 161.))
    g.run(WEAPON_DISPATCH, peer)
    assert events["hits"] == [(0, 41, 9.)] and (peer, 2) not in g.gravity_hits
    g.cpu.mem_write(peer + 1280, struct.pack("<ff", 70., 161.))
    g.run(WEAPON_DISPATCH, peer)
    assert events["hits"] == [(0, 41, 9.)] and events["owners"][-1] == peer
    assert not events["costs"]
    assert events["anchors"] == [(peer + 4048, 12)] * 4
    check_gravity_hit(g, peer, 2, 216, duration=31.)
    print("Verified Ruins Greatsword sockets, moveset, Crouch Poke, Charged Heavy & Wave of Destruction terrain waves, Lion's Claw and peer playback")


def verify_rivers_sockets(g, actor, callbacks, arc):
    main = callbacks["WeaponPartMotion"]
    out = g.alloc(40)
    shapes = arc[RIVERS_SHAPE, KINDS[".hts"]]

    def rotate(q, v):
        x, y, z = v
        a, b, c, w = q
        u, v, t = 2*(b*z-c*y), 2*(c*x-a*z), 2*(a*y-b*x)
        return (x + w*u + b*t-c*v, y + w*v + c*u-a*t, z + w*t + a*v-b*u)

    model = arc[RIVERS["model"], KINDS[".mod"]]
    low = struct.unpack_from("<3f", model, 80)
    high = struct.unpack_from("<3f", model, 96)
    axis = max(range(3), key=lambda j: high[j] - low[j])
    tip = max((high[axis], low[axis]), key=abs)
    socket = g.get(main + 12)
    g.run(socket, out, actor, 0, 0, 0, 0)
    joint, *back = struct.unpack("<I8f", g.cpu.mem_read(out, 36))
    assert joint == 0 and 18 < back[0] < 19 and 4 < back[1] < 5 and 10 < back[2] < 11, back
    assert back[7] == 1.
    axis_dir = rotate(back[3:7], (0., -1., 0.))
    assert axis_dir[1] < -.5 and axis_dir[2] < -.8, axis_dir
    scabbard = g.get(g.get(callbacks["WeaponOffhandTemplate"]) + 12)
    for request, drawn in ((0, 0), (5002, 1), (5003, 0), (5009, 0), (0x10008, 1)):
        g.run(scabbard, out, actor, request, drawn, 0x41C00000, 0)
        assert struct.unpack("<I8f", g.cpu.mem_read(out, 36)) == (0, *back)
    g.run(socket, out, actor, 0x10002, 1, 0, 0)
    joint, *pose = struct.unpack("<I8f", g.cpu.mem_read(out, 36))
    assert joint == 12 and pose[7] > back[7]
    assert abs((high[axis] - low[axis]) * pose[7] - 162.) < 0.05
    for request, frames in (
        (5002, (9., 10., 17., 23.)), *((req, (44., 43., 18., 10.)) for req in (5003, 5009)),
        *((0x10000 | slot, (1., 2., 5.5, 9.)) for slot in (
            RIVERS_DRAW_POKE, RIVERS_DRAW_DASH, RIVERS_DRAW_CORPSE, RIVERS_DRAW_LIONS_CLAW)),
    ):
        for frame, parent, scale in zip(
            frames, (0, 12, 12, 12), (back[7], back[7], (pose[7] + back[7]) / 2, pose[7])
        ):
            bits, = struct.unpack("<I", struct.pack("<f", frame))
            g.run(socket, out, actor, request, int(request not in (5003, 5009)), bits, 0)
            joint, *actual = struct.unpack("<I8f", g.cpu.mem_read(out, 36))
            assert joint == parent and actual[:7] == (back if joint == 0 else pose)[:7]
            assert abs(actual[7] - scale) < .01, (request, frame, actual[7], scale)
    verify_blade_mesh(model, shapes, 0, pose, 17.5, rotate)


def verify_rivers(elf, arc):
    from damage_target import damage_target
    from verify_hunter_party import replace
    from verify_style import SAVE
    from verify_weapon_catalogue import stub
    from verify_weapon_views import presentation, special_tables

    g, callbacks = load(elf, (PROVIDER, PLUGIN), equipment=RIVERS["id"])
    # Verify skill_applicable rule marks Status Atk +2/+1/-1, Crit Status and compound Status+2.
    rules = callbacks["StyleRulesV4"]
    skill_fn = g.get(rules + 12)
    assert skill_fn != 0
    for skill in (78, 79, 80, 148, 270, 288):
        assert g.run(skill_fn, skill) == 1, skill
    for skill in (0, 1, 50, 99, 200):
        assert (g.run(skill_fn, skill) & 0xFF) == 0xFF, skill  # i8(-1)

    # Verify panel details show weapon category Katana and level-scaled bleed base (Lv.1 -> 10, Lv.8 -> 32).
    g.put(0x1899220, g.alloc(64))
    g.put(0x1899458, g.alloc(64))
    mgr = g.get(0x1885B58) or g.alloc(40032)
    g.put(0x1885B58, mgr)
    local_eq = mgr + 124
    g.stub(0x276278, lambda *_: 0)
    g.stub(0x275A30, lambda *_: local_eq)
    record = local_eq + 24
    g.put(record + 4, 7 | (1 << 16))
    for upgrade, expected_bleed in ((0, "出血基础值：10"), (7, "出血基础值：34")):
        g.files[SAVE] = character_save({}, equipment=RIVERS["id"], upgrade=upgrade)
        select_character(g, 0)
        p, cur, cat, lbls, _, sh = presentation(g)
        special_tables(g, cat)
        stub(g, 0x13C208, lambda *_: 0)
        for pg, ep in ((0, 1), (1, 5)):
            g.cpu.mem_write(cur + 13, bytes([pg]))
            lbls.clear()
            sh.clear()
            g.run(0x57F468, p, record, 0, 0, 0, 0x10048, 0, 0)
            assert g.get(p + 248) == ep
            if ep == 1:
                assert sh[2, 39] == 1 and lbls[2, 40] == "武器类型：刀", (sh, lbls)
                assert sh[2, 50] == 1 and lbls[2, 51] == "战灰：无", (sh, lbls)
            else:
                assert "武器类型：刀" in lbls[6, 1] and expected_bleed in lbls[6, 1], lbls[6, 1]

    # Reload at Lv.8 (attack = 320 -> bleed base = 32) for full combat & hemorrhage verification.
    g, callbacks = load(elf, (PROVIDER, PLUGIN), equipment=RIVERS["id"])
    g.files[SAVE] = character_save({}, equipment=RIVERS["id"], upgrade=7)
    select_character(g, 0)
    actor, pad, set_action, events = setup_hunt(g, arc, callbacks, equipment=RIVERS["id"])
    verify_rivers_sockets(g, actor, callbacks, arc)
    hits, tags, sounds, costs = events["hits"], events["tags"], events["sounds"], events["costs"]

    def current():
        return g.half(actor + 9478), g.half(actor + 9482)

    def tick(frame, buttons=0, strength=0, *, elapsed=2., stick=0):
        g.cpu.mem_write(actor + 1280, struct.pack("<ff", frame, 300.))
        pad.poll(buttons, strength=strength, elapsed=elapsed, stick=stick)
        pad.dispatch()
        return current()

    def start(slot, previous=None, blend=None, variant=None):
        assert current() == (16, 0x8000 + slot), (slot, current(), events)
        if previous is not None:
            request = 5001 if previous == 0 else 0x10000 | previous
            packed = g.run(ENCODE, actor, request)
            g.cpu.mem_write(actor + 1204, struct.pack("<H", packed))
        g.run(WEAPON_DISPATCH, actor)
        assert g.half(actor + 1204) == (slot if variant is None else variant)
        assert current() == (16, 0x8000 + slot)
        if blend is not None:
            actual, = struct.unpack("<f", g.cpu.mem_read(actor + 4340, 4))
            assert actual == blend, (previous, slot, actual, blend)

    def reset(drawn=True, stamina=900.):
        set_action(1, 0)
        g.put(actor + 10057, int(drawn))
        g.put(actor + SUPER_ARMOR, 0)
        g.put(actor + 10296, 0)
        g.cpu.mem_write(actor + 5088, struct.pack("<f", stamina))
        g.cpu.mem_write(actor + 64, struct.pack("<3f", 0., 0., 0.))
        g.put(actor + 4076, 0)
        g.put(actor + 5280, 0)
        g.run(callbacks["begin_hunt"])
        tick(0)
        for key in ("changes", "costs", "hits", "tags", "sounds", "fx", "world", "anchors", "stopped", "owners"):
            events[key].clear()
        g.gravity_hits.clear()
        g.world_strikes.clear()
        for offset in (12320, 12504):
            g.run(0x1687A8, actor + offset)

    # Sheathed draw variants: X -> draw, stick+X -> Dash (36/100), X+A -> Crouch Poke (34/100), R+X+A -> Corpse 1.
    reset(False)
    assert tick(0, X) == (1, 1)
    reset(False)
    tick(0, X, 96)
    start(7, variant=RIVERS_DRAW_DASH)
    tick(32)
    assert hits == [(0, 36, 6.)] and tags == [(0, 100)], (hits, tags)
    reset(False)
    tick(0, X | A)
    start(6, variant=RIVERS_DRAW_POKE)
    tick(24)
    assert hits == [(0, 34, 6.)] and tags == [(0, 100)], (hits, tags)
    reset(False)
    tick(0, R | X | A)
    start(8, variant=RIVERS_DRAW_CORPSE)
    g.put(actor + 4076, 0x4000)
    g.cpu.mem_write(actor + 64, struct.pack("<3f", 60., 20., -30.))
    tick(41)
    tick(41)
    assert events["world"] == [(60., 20., -30.)] * 9
    assert events["anchors"] == [(actor + 4048, 12)] * 2
    set_action(1, 0)
    tick(42)
    assert len(events["stopped"]) == 11

    # Drawn Light 1 -> Light 2 -> Light 3 (32/100 -> 33/100 -> 36/110) & Crouch Poke -> Light 2.
    reset()
    tick(0, X)
    start(2, previous=0, blend=3)
    tick(28)
    assert hits == [(0, 32, 6.)] and tags == [(0, 100)], (hits, tags)
    tick(30, X)
    assert tick(33) == (16, 0x8002)
    tick(34)
    start(3, previous=2, blend=5)
    tick(30)
    assert hits[-1] == (0, 33, 8.) and tags[-1] == (0, 100), (hits, tags)
    tick(36, X)
    tick(40)
    start(4, previous=3, blend=5)
    tick(26)
    assert hits[-1] == (0, 36, 8.) and tags[-1] == (0, 110), (hits, tags)
    tick(50, X | A)
    start(6)
    tick(24)
    assert hits[-1] == (0, 34, 6.) and tags[-1] == (0, 100), (hits, tags)
    tick(48, X)
    start(3, previous=6, blend=5)

    # Tap A (release before HEAVY_CHARGE_END=58) -> HEAVY (46/120); hold A past 58 -> CHARGED_HEAVY (68/140).
    reset()
    tick(0, A)
    start(11, previous=0, blend=0)
    assert tick(10) == (16, 0x8005)
    start(5, previous=11)
    tick(26)
    assert hits == [(0, 46, 6.)] and tags == [(0, 120)], (hits, tags)
    reset()
    tick(0, A)
    start(11, previous=0, blend=0)
    for frame in (20, 57, 58, 80):
        tick(frame, A)
    assert hits == [(0, 68, 6.)] and tags == [(0, 140)], (hits, tags)

    # Corpse Piler 3-stage combo (R -> R -> R): stamina 90 + 110 + 80 = 280.
    reset(stamina=89.)
    assert tick(0, R) == (1, 0) and not costs
    reset(stamina=280.)
    tick(0, R)
    start(8, previous=0, blend=3)
    assert costs == [(actor, -90.)], costs
    g.cpu.mem_write(actor + 5088, struct.pack("<f", 190.))
    for frame in (38, 40, 52, 58):
        tick(frame)
    assert hits == [(0, 24, 8.), (0, 24, 8.)] and tags == [(0, 85), (0, 85)], (hits, tags)
    assert [(g_, t_, m_) for _, _, g_, t_, m_ in g.world_strikes] == [(1, 50, 16), (1, 50, 16)], g.world_strikes
    # Verify blood arc world_strike expands at forward=145, y=85 with BLOOD_ARC_RADIUS.
    monster, status, _, part, collision, credit = damage_target(g, 0x174D838)

    def check_arc(yaw):
        arc_hit = g.world_strikes[-1][1]
        g.put(collision + 8224, 0)
        g.run(callbacks["enqueue"], collision)
        assert g.get(collision + 8224) == arc_hit
        g.put(collision + 10288, 0)
        assert g.run(g.hooks[0x1696FC], arc_hit) == 1
        kind, radius, cx, cy, cz, *_ = struct.unpack("<B3x7f", g.cpu.mem_read(collision + 8240, 32))
        angle = yaw * math.tau / 65536
        assert kind == 1 and abs(radius - BLOOD_ARC_RADIUS) < .01
        assert math.dist((cx, cy, cz), (145 * math.sin(angle), 85., 145 * math.cos(angle))) < .01, (yaw, cx, cy, cz)

    check_arc(0)
    # Two distinct world sweeps. Only the short splatter follows the weapon wrist.
    assert events["fx"] == [*range(11, 20), 0, 1, *range(20, 29), 0, 1, 2], events["fx"]
    assert events["anchors"] == [(actor + 4048, 12)] * 5
    assert events["world"] == [(0., 0., 0.)] * 18
    # Chain to CORPSE_2 (cost 110, 3 swings: blade 21/85 + arc 14/50).
    tick(65, R)
    tick(74)
    start(9, previous=8, blend=4)
    assert costs[-1] == (actor, -110.)
    g.cpu.mem_write(actor + 5088, struct.pack("<f", 80.))
    hits.clear(); tags.clear(); g.world_strikes.clear()
    for frame in (24, 40, 58):
        tick(frame)
    assert hits == [(0, 21, 6.), (0, 21, 8.), (0, 21, 6.)] and tags == [(0, 85)] * 3, (hits, tags)
    assert [(g_, t_, m_) for _, _, g_, t_, m_ in g.world_strikes] == [(1, 50, 14)] * 3, g.world_strikes
    # Chain to CORPSE_3 (cost 80, 1 finisher: blade 40/100 + arc 26/70).
    tick(70, R)
    tick(78)
    start(10, previous=9, blend=4)
    assert costs[-1] == (actor, -80.) and sum(c for _, c in costs) == -280.
    hits.clear(); tags.clear(); g.world_strikes.clear()
    tick(42)
    assert hits == [(0, 40, 6.)] and tags == [(0, 100)], (hits, tags)
    assert [(g_, t_, m_) for _, _, g_, t_, m_ in g.world_strikes] == [(1, 70, 26)], g.world_strikes

    tick(48)
    tick(48)
    assert [i for i in events["fx"] if i >= 11] == list(range(11, 65))
    assert events["anchors"] == [(actor + 4048, 12)] * 15

    # Walking may already have turned the hunter around before R. A second
    # poll can also recenter the stick before the dispatcher sees the press.
    prior, camera, setting = native_stick(g)
    for fixed, drawn, release in itertools.product((0, 1), (True, False), (False, True)):
        g.cpu.mem_write(setting, bytes([fixed]))
        for state, facing, strength, expected in (
            ((1, 0), 0, 120, 0x8000),
            ((2, 30 if drawn else 0), 0x8000, 120, 0x8000),
            ((2, 1), 0x4000, 120, 0x8000),
            ((1, 0), 0x4000, 0, 0x4000),
        ):
            reset(drawn)
            set_action(*state)
            g.put(actor + 4076, facing)
            g.put(actor + 5280, facing)
            g.cpu.mem_write(camera + 96, struct.pack("<3f", 0., 0., 100.))
            pad.poll(R if drawn else R | X | A, stick=0xc000, strength=strength)
            if release:
                g.cpu.mem_write(camera + 96, struct.pack("<3f", 100., 0., 0.))
                pad.poll(0)
            pad.dispatch()
            start(8, variant=None if drawn else RIVERS_DRAW_CORPSE)
            assert g.half(actor + 4076) == g.half(actor + 5280) == expected, (fixed, drawn, release, state)
            events["poses"].clear()
            tick(38)
            assert hits == [(0, 24, 8.)]
            assert [angles[1] for _, angles, _ in events["poses"]] == [expected * 360 / 65536] * 9
            check_arc(expected)
    # A rotated camera changes the opening. A buffered follow-up still
    # uses the stick at execution and the original 67.5-degree limit.
    for fixed in (0, 1):
        g.cpu.mem_write(setting, bytes([fixed]))
        reset()
        g.cpu.mem_write(camera + 96, struct.pack("<3f", 100., 0., 0.))
        tick(0, R, 120, stick=0xc000)
        start(8)
        assert g.half(actor + 4076) == g.half(actor + 5280) == 0xc000
        tick(38)
        check_arc(0xc000)
        tick(65, R, 120, stick=0xc000)
        tick(74, 0, 120, stick=0x8000)
        start(9)
        assert g.half(actor + 4076) == g.half(actor + 5280) == 0x9000
    g.cpu.mem_write(setting, bytes([0]))
    g.put(0x2126504, prior)
    replace(g, 0x27E608, lambda *_: 0)
    replace(g, 0x27F5D0, lambda *_: 0)
    print("Verified Corpse Piler free/draw headings, release before dispatch, frame 38 blade, trail and arc")

    # Bound Ash of War (Lion's Claw) on Rivers of Blood: slot 17/18, 95 MV, bleed 130, 1.0x heavy armor [0,97).
    data = json.loads(character_save({}, equipment=RIVERS["id"], upgrade=7))
    data["version"] = 3
    data["data"]["equipment_box"]["instances"]["1"]["parameters"] = {"custom": [1]}
    g.files[SAVE] = json.dumps(data).encode()
    select_character(g, 0)
    reset(True)
    assert tick(0, ZR) == (16, 0x8000 + RIVERS_LIONS_CLAW)
    check_super_armor(g, actor, 4., impact=4.)
    start(RIVERS_LIONS_CLAW, previous=0, blend=3)
    assert costs == [(actor, -150.)]
    tick(85)
    assert hits == [(0, 95, 6.)] and tags == [(0, 130)], (hits, tags)
    check_super_armor(g, actor, 4., impact=4.)
    g.put(actor + 10296, 0)
    tick(97)
    check_super_armor(g, actor, 4., impact=0.)
    reset(False)
    assert tick(0, ZR) == (16, 0x8000 + RIVERS_LIONS_CLAW)
    start(RIVERS_LIONS_CLAW, variant=RIVERS_DRAW_LIONS_CLAW)

    # --- Hemorrhage (出血) system verification ---
    # Register a HunterDamageV2 observer to verify exact DamageSource(ELDR, 1) and amounts.
    dmg_events = []
    obs_fn = g.alloc(4)
    def on_hunter_dmg(hit_ptr, *_):
        px, py, pz, aff, amt, mkind, mpart, hslot, is_loc, hz, ec, sc, ns, sk = struct.unpack(
            "<4fIHBBBBBBII", g.cpu.mem_read(hit_ptr, 36)
        )
        dmg_events.append(dict(pos=(px, py, pz), affinity=aff, amount=amt, part=mpart,
                               slot=hslot, local=bool(is_loc), source=(ns, sk)))
    g.stub(obs_fn, on_hunter_dmg)
    hdm2 = api_for(g, b"mhgu::HunterDamageV2", b"HDM2")
    assert g.run(g.get(hdm2), obs_fn) == 1

    # Also verify mhgu::DamageNumbersV1 registration by publishing a mock DMN1 and draining DNS1.
    registered_styles = []
    reg_fn = g.alloc(4)
    def on_reg_style(raw_ptr, *_):
        sz, ns, sk, fl, r, gr, b, scale, lbl = struct.unpack("<IIII3BBI", g.cpu.mem_read(raw_ptr, 24))
        registered_styles.append((sz, ns, sk, fl, (r, gr, b), scale, g.string(lbl) if lbl else None))
        return 1
    g.stub(reg_fn, on_reg_style)
    dmn_api = g.alloc(4)
    g.put(dmn_api, reg_fn)
    dmn_name = g.alloc(32)
    g.cpu.mem_write(dmn_name, b"mhgu::DamageNumbersV1\0")
    g.run(0x7CBDB4, dmn_name, 0xFFFFFFFF)
    # Publish mock DMN1 via GU's native MtDti constructor (0x7AEDCC) and drain DNS1.
    dns1 = api_for(g, b"mhgu::DamageNumbersStartupV1", b"DNS1")
    assert dns1 != 0, "tarnished did not enqueue into mhgu::DamageNumbersStartupV1"
    node = g.alloc(44)
    g.put(node + 32, struct.unpack("<I", b"DMN1")[0])
    g.put(node + 36, dmn_api)
    g.run(0x7AEDCC, node, dmn_name, 0, 0, 0, 0, 0)
    g.run(g.get(dns1 + 4))  # drain()
    ELDR = struct.unpack("<I", b"ELDR")[0]
    assert registered_styles == [(24, ELDR, 1, 0x5, (220, 32, 52), 120, "出血")], registered_styles

    # Setup live monster in scene roster for direct Hemorrhage settlement tests.
    scene = g.alloc(4)
    g.put(scene, actor)
    roster = g.alloc(128)
    g.put(0x1851FE0, roster)
    g.put(roster + 28, monster)
    replace(g, 0x7E11C, lambda *_: 0)
    # Monster fields from entity/roster.rs: area(+4180=0), owned(+29728=1), initialized(+46585=1, +30290=1),
    # spawn(kind @ monster+46576, set_id @ status+438, revision @ status+23744).
    g.cpu.mem_write(monster + 4180, b"\0")
    g.cpu.mem_write(monster + 29728, b"\1")
    g.cpu.mem_write(monster + 30290, b"\1")
    g.cpu.mem_write(monster + 46585, b"\1")
    g.cpu.mem_write(monster + 46576, struct.pack("<H", 1))       # kind = 1 (Large monster)
    g.cpu.mem_write(status + 438, struct.pack("<H", 7))          # set_id = 7
    g.cpu.mem_write(status + 23744, b"\1")                       # revision = 1
    g.cpu.mem_write(status + 880, struct.pack("<ii", 8000, 8000))  # hp=8000, max_hp=8000
    g.cpu.mem_write(status + 904, struct.pack("<f", 0.85))       # defense_rate = 0.85
    g.cpu.mem_write(status + 416, b"\1")
    g.cpu.mem_write(status + 958 + 12 * 2, struct.pack("<H", 1000))  # part 2 stagger
    g.cpu.mem_write(g.get(g.get(monster + 30188) + 104) + 10 * 2, struct.pack("<H", 1000))
    for pc in (0x17260C, 0x276748, 0x258FFC):
        replace(g, pc, lambda *_: 0)
    for pc in (0x70824, 0x81A14):
        replace(g, pc, lambda *_: 1)
    replace(g, 0x5CEB4, lambda _, i, *__: monster if i == 0 else 0)

    active_skills = set()
    active_food = set()
    replace(g, 0x2864C4, lambda _, sid, *__: int(sid in active_skills))
    replace(g, 0x2864D4, lambda _, fid, *__: int(fid in active_food))

    contact_buf = g.alloc(64)
    def send_part(tag, *, affinity=1.0, kind=1, set_id=7, rev=1, part_idx=2, joint=5, owned=1, pos=(10., 80., 120.)):
        g.cpu.mem_write(
            contact_buf,
            struct.pack("<HHBxBBH24sHB3xfHBB3f",
                        kind, set_id, rev, 0, part_idx, tag,
                        bytes(24), 32, 0, affinity, joint, 1, owned, *pos),
        )
        g.run(callbacks["on_part"], actor, contact_buf)

    def finish(frames=1.):
        g.run(0x9D67C, monster)
        g.cpu.mem_write(g.get(0x2126764) + 104, struct.pack("<f", frames))
        g.run(callbacks["finish_pass"], scene, 1)

    # 1. Basic buildup (Lv.8 base=34, tag=100 -> 34/hit): 8 hits = 272 (<300), 9th hit = 306 (>=300) -> proc!
    reset()
    set_attack(g, actor, 340)
    g.cpu.mem_write(status + 880, struct.pack("<ii", 8000, 8000))
    g.cpu.mem_write(status + 904, struct.pack("<f", 0.85))
    dmg_events.clear()
    for _ in range(8):
        send_part(100)
        finish(1.)
    assert g.get(status + 880) == 8000 and not dmg_events
    send_part(100)
    events["fx"].clear(); events["sounds"].clear()
    finish(1.)
    # raw = floor(340*0.55) = 187, hp = min(floor(8000*0.025), 350) = 200 -> pre_def = 387 -> floor(387*0.85) = 328
    g.run(0x97DDC, monster)
    assert g.get(status + 880) == 8000 - 328, g.get(status + 880)
    assert len(dmg_events) == 1 and dmg_events[0]["source"] == (ELDR, 1) and dmg_events[0]["amount"] == 328, dmg_events
    assert events["fx"] == list(range(3, 11)), events["fx"]  # Route 2 = f000004080.fxr (8 layers)
    assert (4096 + 15) in events["sounds"], events["sounds"]

    # 2. 0.5s lockout (30 frames): hits during lockout add 0 buildup; buildup resumes after 30 frames.
    # Remember finish(1.) above consumed 1 frame of lockout, leaving 29 frames!
    dmg_events.clear()
    for _ in range(29):
        send_part(100)  # ignored during lockout
        finish(1.)
    assert not dmg_events
    # Next threshold is 450 (2nd proc). 13 hits * 34 = 442 (<450), 14th = 476 (>=450)!
    for _ in range(13):
        send_part(100)
        finish(1.)
    assert not dmg_events
    send_part(100)
    finish(1.)
    assert len(dmg_events) == 1 and dmg_events[0]["amount"] == 328

    # 3. 4.5s grace (270 frames) + 10/sec decay.
    reset()
    dmg_events.clear()
    for _ in range(8):  # 272 buildup
        send_part(100)
        finish(1.)
    finish(270.)  # Exactly at grace end: 0 decay yet, still 272.
    send_part(100)  # 272 + 34 = 306 >= 300 -> proc!
    finish(1.)
    assert len(dmg_events) == 1
    # Now test actual decay: 272 buildup -> wait 270 grace + 180 decay (3s = -30 -> 242) -> +34 = 276 (<300), +34 = 310 (>=300).
    reset()
    dmg_events.clear()
    for _ in range(8):
        send_part(100)
        finish(1.)
    finish(270.)
    finish(180.)  # -30 -> 242
    send_part(100)  # 242 + 34 = 276 < 300
    finish(1.)
    assert not dmg_events
    send_part(100)  # 276 + 34 = 310 >= 300
    finish(1.)
    assert len(dmg_events) == 1

    # 4. MHGU skills: Status Atk +1/+2/-1, Felyne Specialist (cap 1.25), Critical Status (1.20 independent).
    def hits_to_proc(skills=(), food=(), affinity=1.0):
        reset()
        active_skills.clear(); active_skills.update(skills)
        active_food.clear(); active_food.update(food)
        dmg_events.clear()
        for n in range(1, 20):
            send_part(100, affinity=affinity)
            finish(1.)
            if dmg_events:
                return n
        raise AssertionError("failed to proc")

    assert hits_to_proc() == 9                       # 34/hit -> 9 hits (306)
    assert hits_to_proc(skills=(79,)) == 9           # Status+1 (1.1x): 37/hit -> 9 hits (333; 8*37=296<300)
    assert hits_to_proc(skills=(78,)) == 8           # Status+2 (1.2x): 40/hit -> 8 hits (320)
    assert hits_to_proc(skills=(270,)) == 8          # Compound Status+2: 40/hit -> 8 hits
    assert hits_to_proc(skills=(288,)) == 8          # Compound Status+2: 40/hit -> 8 hits
    assert hits_to_proc(skills=(80,)) == 10          # Status-1 (0.9x): 30/hit -> 10 hits (300)
    assert hits_to_proc(food=(6,)) == 8              # Specialist (1.125x): 38/hit -> 8 hits (304)
    assert hits_to_proc(skills=(78,), food=(6,)) == 8  # Cap 1.25x: 42/hit -> 8 hits (336; 7*42=294<300)
    assert hits_to_proc(skills=(78, 148), food=(6,), affinity=1.0) == 8   # No crit -> still 42/hit
    assert hits_to_proc(skills=(78, 148), food=(6,), affinity=1.25) == 6  # Crit Status 1.2x -> 51/hit -> 6 hits (306)
    active_skills.clear(); active_food.clear()

    # 5. HP burst cap at 350 (max_hp=20000 -> 2.5%=500 capped to 350; raw=187 -> 537 * 1.0 = 537).
    reset()
    set_attack(g, actor, 340)
    g.cpu.mem_write(status + 880, struct.pack("<ii", 20000, 20000))
    g.cpu.mem_write(status + 904, struct.pack("<f", 1.0))
    dmg_events.clear()
    for _ in range(9):
        send_part(100)
        finish(1.)
    assert len(dmg_events) == 1 and dmg_events[0]["amount"] == 187 + 350, dmg_events

    # 6. Small monster (kind & 0x1000 != 0): halved threshold (150 -> 5 hits of 34 = 170).
    reset()
    g.cpu.mem_write(monster + 46576, struct.pack("<H", 0x1005))
    g.cpu.mem_write(status + 880, struct.pack("<ii", 400, 400))
    g.cpu.mem_write(status + 904, struct.pack("<f", 1.0))
    dmg_events.clear()
    for _ in range(4):
        send_part(100, kind=0x1005)
        finish(1.)
    assert not dmg_events
    send_part(100, kind=0x1005)
    finish(1.)
    assert len(dmg_events) == 1 and dmg_events[0]["amount"] == 187 + 10, dmg_events

    # 7. Tag == 0 (Starscourge / Ruins) never triggers bleed.
    reset()
    dmg_events.clear()
    for _ in range(20):
        send_part(0, kind=0x1005)
        finish(1.)
    assert not dmg_events

    # 8. Non-owner multiplayer SMST receive: emits FX + sound + defense-scaled preview, never deducts HP.
    reset()
    g.cpu.mem_write(monster + 46576, struct.pack("<H", 1))
    g.cpu.mem_write(monster + 29728, b"\0")  # Not locally owned!
    g.cpu.mem_write(status + 880, struct.pack("<ii", 8000, 8000))
    g.cpu.mem_write(status + 904, struct.pack("<f", 0.85))
    dmg_events.clear(); events["fx"].clear(); events["sounds"].clear()
    smst = g.alloc(32)
    value = (1 << 24) | (1 << 16) | (2 << 8) | 2  # proc #1, hunter_slot=2, part=2
    detail0 = 387 | (5 << 16)  # amount=387, joint=5
    g.cpu.mem_write(smst, struct.pack("<IHHBxBxH2xIII", actor, 1, 7, 1, 1, 1, value, detail0, 0))
    g.run(callbacks["StyleMonsterState"], smst)
    assert g.get(status + 880) == 8000  # Non-owner never modifies HP!
    assert len(dmg_events) == 1 and dmg_events[0]["source"] == (ELDR, 1) and dmg_events[0]["amount"] == 328, dmg_events
    assert events["fx"] == list(range(3, 11)) and (4096 + 15) in events["sounds"]
    # Duplicate serial is ignored cleanly.
    dmg_events.clear()
    g.run(callbacks["StyleMonsterState"], smst)
    assert not dmg_events
    print("Verified Rivers of Blood sockets, 1.0x moveset, Corpse Piler 3-stage blood arcs, Lion's Claw, Hemorrhage skills/decay/lockout/burst/sync and DamageNumbersV1 style")


def replay():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--all-weapons", action="store_true", help="Also exercise the other weapon plugins and a temporary release")
    args = parser.parse_args()
    arc = verify_assets()
    elf = (REPO / "research/mhgu/main.elf").read_bytes()
    first, _ = load(elf, (PLUGIN, PROVIDER))
    models = [(4, name.encode()) for name, kind in arc
              if kind == KINDS[".mod"] and ("_fx_" in name or name.startswith("effect\\tarnished\\"))]
    assert len(models) == 105
    binding_stack(first, models)
    verify_manual(first)
    g, callbacks = load(elf, (PROVIDER, PLUGIN))
    assert set(callbacks) == {
        "WeaponRegistryV9", "WeaponPartMotion", "WeaponOffhandTemplate",
        "StylePlaybackV1", "StyleRulesV4", "StyleMonsterState",
        "observe_hurt", "begin_hunt", "enqueue", "expand", "on_part", "finish_pass",
    }
    print("Verified w100 registration in both load orders and all eight equipment levels")
    verify_sheathe(elf, arc)
    verify_attack_headings(elf, arc)
    verify_stamina_recovery(elf, arc)
    verify_combat(g, arc, callbacks)
    verify_blade_sweeps(elf, arc)
    verify_ruins(elf, arc)
    verify_rivers(elf, arc)
    verify_smith_pages(elf)
    verify_ash_of_war(elf, arc)
    verify_infusions(elf, arc)
    for smith in (False, True):
        verify_trade(elf, smith)
    verify_selection(elf, arc)
    verify_peer(elf, arc)
    if args.all_weapons:
        from verify_weapon_styles import replay_load_order
        from verify_packed_release import verify_hooks, verify_native_directory, verify_payloads
        import package_release as release

        replay_load_order(REPO, elf, include_accel_axe=True, extra=[("tarnished", 100, b"ELDR")])
        enabled = dict(include_magnet_spike=True, include_tonfa=True, include_accel_axe=True, include_tarnished=True)
        with TemporaryDirectory() as tmp, patch.object(release, "RELEASE_DIR", Path(tmp) / "mods"):
            package = release.package(**enabled)
            verify_payloads(package, **enabled)
            verify_hooks(package)
            verify_native_directory(package, **enabled)


if __name__ == "__main__":
    replay()
