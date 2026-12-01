"""Replay Extreme SnS and Gunlance through GU's native packets and monster HP."""
import struct
import zlib

from verify_gs_db_multiplayer import network_scene
from verify_style import quest_entries


def half(g, address, value):
    g.cpu.mem_write(address, struct.pack("<H", value))


def number(g, address, value):
    g.cpu.mem_write(address, struct.pack("<f", value))


def action(g, actor, slot):
    g.cpu.mem_write(actor + 9478, struct.pack("<H2xH", 16, slot))


def replay_frame(g, actor, frame):
    number(g, actor + 1280, frame)
    g.run(0x282DA8, actor)


def configure_target(g, target):
    # Supply a stationary overlap for the native monster contact dispatcher.
    # GU still expands the hit shapes, deduplicates serials and commits HP.
    monster, status, _, _ = target
    g.stub(0x5CEB4, lambda _, index, *__: monster if index == 0 else 0)
    for pc in (0x70824, 0x81A14, 0x169878, 0x2A67F4):
        g.stub(pc, lambda *_: 1)
    for pc in (0x258FFC, 0x17260C, 0x169350, 0x16938C):
        g.stub(pc, lambda *_: 0)
    g.cpu.mem_write(status + 416, b"\1")
    g.cpu.mem_write(monster + 46585, b"\1")


def settle(g, target, hit, player):
    monster, status, collision, credit = target
    g.put(collision + 10288, 0)
    assert g.run(g.hooks[0x1696FC], hit) > 0
    xyz = g.cpu.mem_read(collision + 8248, 12)
    g.cpu.mem_write(collision + 28, struct.pack("<B3xf", 1, 2) + bytes(xyz))
    before = g.get(status + 880)
    g.put(collision + 8224, hit)
    g.run(0x16B15C, collision)
    damage = g.half(status + 1160)
    assert damage > 0 and credit[-1] == (0, player, damage), (damage, credit)
    g.run(0x97DDC, monster)
    assert g.get(status + 880) == before - damage
    g.run(0x9D67C, monster)
    previous_credit = len(credit)
    g.run(0x16B15C, collision)
    g.run(0x97DDC, monster)
    assert g.get(status + 880) == before - damage and len(credit) == previous_credit
    return damage


def sword_shield():
    vtable = 0x174A354
    g, _, _, manager, session, packet, local, peer, _, sender, target = network_scene(
        1, "sword-shield-extreme", vtable
    )
    configure_target(g, target)
    g.cpu.hook_del(g.traps.pop(0x2B76CC))
    g.stub(g.get(vtable + 440), lambda *_: 0)
    g.stub(g.originals[0x16ABAC], lambda *_: 0)

    def submit_waves():
        g.put(target[2] + 8224, 0)
        g.run(g.hooks[0x16ABAC], target[2])

    def update_status():
        # The per-frame hunter update clears these words before collecting
        # each weapon's active condition bits.
        g.put(sender + 10336, 0)
        g.put(sender + 10340, 0)
        g.run(0x1168EEC, sender)

    def oil(item, chaos):
        g.put(sender + 13096, item)
        number(g, sender + 13104, 100 if item else 0)
        g.put(sender + 13100, chaos)
        number(g, sender + 13108, 100 if chaos else 0)
        update_status()

    condition = g.alloc(32)
    g.stub(0x9FBA6C, lambda *_: 0)
    g.stub(g.originals[0x9FC3D8], lambda _, __, payload, ___:
           g.cpu.mem_write(condition, bytes(g.cpu.mem_read(payload, 32))) or 1)
    # Populate the packet RTTI identity normally registered at game startup.
    dti_getter = g.get(0x17431D8 + 20)
    dti = g.run(dti_getter, condition)
    g.put(0x185B154, 0x4160)
    g.put(dti + 28, 0x4160)

    def condition_update():
        g.run(0x201084, session, sender)
        assert g.run(0x20A9D0, session, condition, 1, 1) == 1

    shot = {}
    for item, chaos, expire, power in (
        (0, 0, None, 0), (4, 0, None, 8), (0, 5, None, 8),
        (3, 6, None, 8), (4, 7, None, 16),
        (4, 7, 13104, 8), (4, 7, 13108, 8), (4, 0, 13104, 0),
    ):
        oil(item, chaos)
        g.put(manager + 28, sender)
        action(g, sender, 0x8037)
        g.run(g.hooks[0x1FED90], packet, sender, 0)
        assert g.get(packet + 136) == (1 << (item - 1) if item else 0)
        assert g.get(packet + 140) == (1 << (chaos - 4) if chaos else 0)
        g.put(manager + 28, local)
        g.run(g.hooks[0x1FF308], packet, peer)
        assert g.half(peer + 9482) == 0x8037
        assert (g.get(peer + 10336), g.get(peer + 10340)) == (
            g.get(packet + 136), g.get(packet + 140)
        )
        replay_frame(g, peer, 0)
        if expire is not None:
            g.put(sender + expire, 0)
            update_status()
            condition_update()
            assert (g.get(peer + 10336), g.get(peer + 10340)) == (
                g.get(sender + 10336), g.get(sender + 10340)
            )
        replay_frame(g, peer, 30)
        replay_frame(g, peer, 30)
        submit_waves()
        hit = g.get(target[2] + 8224)
        assert bool(hit) == bool(power), (item, chaos, expire)
        if power:
            assert g.get(hit + 12) == peer and g.get(hit + 44) == 0
            assert g.half(hit + 56) == power
            damage = settle(g, target, hit, 1)
            assert shot.setdefault(power, damage) == damage
        # Let the previous independent wave expire before taking the next sample.
        for _ in range(20):
            submit_waves()
    assert shot == {8: 8, 16: 16}

    # Run GU's equipment modifier on the peer as well. Both the fire value
    # and a successful status roll must stay at 50% with the two oils active.
    g.cpu.hook_del(g.traps.pop(g.get(vtable + 348)))
    eq = g.get(peer + 5060)
    half(g, eq + 804, 21)
    g.stub(0x302208, lambda *_: 1)
    for kind, attack_type in ((1, 16), (6, 2)):
        half(g, eq + 834, kind)
        oil(4, 7)
        g.put(manager + 28, sender)
        g.run(g.hooks[0x1FED90], packet, sender, 0)
        g.put(manager + 28, local)
        g.run(g.hooks[0x1FF308], packet, peer)
        replay_frame(g, peer, 0)
        replay_frame(g, peer, 30)
        submit_waves()
        hit = g.get(target[2] + 8224)
        assert hit and g.get(hit + 44) == 0 and g.half(hit + 56) == 16
        assert g.get(hit + 72) == attack_type and g.half(hit + 80) == 10, (kind, g.get(hit + 72), g.half(hit + 80))
        for _ in range(20):
            submit_waves()
    half(g, eq + 804, 0)
    half(g, eq + 834, 0)
    # Round Force I uses a stock action slot; its marker must survive the
    # same native action packet before the retail PMA spawns an extra wave.
    raw = next(zlib.decompress(raw) for name, kind, raw in quest_entries("w01.arc")
               if kind == 0x18A9225C and name.endswith(b"015"))
    cues = list(struct.iter_unpack("<fhBB", raw[8:]))
    clock, obj, cue_data = (g.alloc(n) for n in (18 * 4, 112, len(cues) * 12))
    g.put(peer + 12704, clock)
    g.put(clock + 15 * 4, obj)
    g.put(obj + 100, len(cues))
    g.put(obj + 108, cue_data)
    for i, cue in enumerate(cues):
        g.cpu.mem_write(cue_data + 12 * i + 4, struct.pack("<fhBB", *cue))
    for pc in (0x2A8D10, 0x2B72D4):
        g.stub(pc, lambda *_: 0)
    for marked in (False, True):
        action(g, sender, 43)
        g.put(manager + 28, sender)
        g.run(g.hooks[0x1FED90], packet, sender, 0x40)
        flags = g.get(packet + 16)
        assert flags >> 16 & 15 == 9
        if not marked:
            g.put(packet + 16, flags & ~(15 << 16))
        g.put(manager + 28, local)
        g.run(g.hooks[0x1FF308], packet, peer)
        number(g, peer + 5328, 0)
        g.run(0x1169A7C, peer)
        number(g, peer + 5328, cues[0][0])
        g.run(0x1169A7C, peer)
        g.run(0x1169A7C, peer)
        submit_waves()
        ring = g.get(target[2] + 8224)
        assert bool(ring) == marked
        if marked:
            assert g.get(ring + 44) == 0 and g.half(ring + 56) == 16
            assert settle(g, target, ring, 1) == 16
    print("SnS: native oil packets, independent expiration, forward and Round Force HP, 50% element/status passed")


def gunlance():
    vtable = 0x174E110
    g, _, _, manager, _, packet, local, peer, other, sender, target = network_scene(
        9, "gunlance-extreme", vtable
    )
    configure_target(g, target)
    collision = target[2]
    g.put(target[1] + 880, 10000)
    g.put(target[1] + 884, 10000)
    matrix = g.alloc(64)
    g.cpu.mem_write(matrix, struct.pack("<16f", 1, 0, 0, 0, 0, 1, 0, 0,
                                       0, 0, 1, 0, 0, 0, 0, 1))
    g.stub(0xC1628, lambda *_: matrix)
    g.stub(0x53A058, lambda *_: 5001)
    g.stub(g.get(vtable + 440), lambda *_: 0)
    g.cpu.hook_del(g.traps.pop(g.get(vtable + 508)))
    g.cpu.hook_del(g.traps.pop(0x27C708))
    grade = 4
    skilled = False
    g.stub(g.get(vtable + 508), lambda *_: grade)
    g.cpu.hook_del(g.traps.pop(0x2864C4))
    g.stub(0x2864C4, lambda _, skill, *__: int(skilled and skill == 175))
    for actor in (sender, peer, other):
        half(g, g.get(actor + 5060) + 800 + 2 * 28, 1)
        g.cpu.mem_write(actor + 11140, b"\x06")
        g.put(actor + 12, 1)
        g.put(actor + 1172, matrix)
        g.put(actor + 1176, matrix)
        half(g, g.get(actor + 5060) + 336, 100)
        half(g, g.get(actor + 5060) + 800, 180)
        g.put(actor + 11120, 0x5152)
        g.cpu.mem_write(actor + 13100, b"\x01\x01\x01")

    def reject_stock(*_):
        raise AssertionError("Frontier shell entered the GU projectile path")

    for pc in (0x11B0544, 0x11B086C, 0x11A9A54, 0x11B0C38):
        g.stub(pc, reject_stock)
    clock = g.alloc(108)
    g.put(0x2126764, clock)
    number(g, clock + 104, 2)
    g.stub(g.originals[0x16ABAC], lambda *_: 0)

    def send(actor, slot, ammo, chambers=None, marked=True):
        action(g, sender, 0x8000 + slot)
        g.cpu.mem_write(sender + 11138, bytes([ammo]))
        g.put(manager + 28, sender)
        g.run(g.hooks[0x1FED90], packet, sender, 0)
        flags = g.get(packet + 16)
        if chambers is not None:
            flags = (flags & ~(15 << 16)) | ((7 + chambers) << 16)
        elif not marked:
            flags &= ~(15 << 16)
        else:
            assert flags >> 16 & 15 == 8 + ammo
        g.put(packet + 16, flags)
        g.put(manager + 28, local)
        g.run(g.hooks[0x1FF308], packet, actor)
        assert g.half(actor + 9482) == 0x8000 + slot
        g.cpu.mem_write(actor + 13100, b"\x01\x01\x01")
        replay_frame(g, actor, 0)

    def ammo(actor):
        return g.cpu.mem_read(actor + 11138, 1)[0]

    def contacts():
        g.put(collision + 8224, 0)
        g.run(g.hooks[0x16ABAC], collision)
        hits, hit = [], g.get(collision + 8224)
        while hit:
            hits.append(hit)
            hit = g.get(hit + 44)
        return hits

    def clear():
        for _ in range(15):
            contacts()
        assert not contacts()

    def damage(hit):
        return g.half(hit + 56), g.half(hit + 80)

    def discharge(hit, player, count, step):
        serials = []
        damage_dealt = []
        for i in range(count):
            if i:
                shot, = contacts()
                assert shot == hit
            serials.append(g.half(hit + 52))
            damage_dealt.append(settle(g, target, hit, player))
            assert damage_dealt[-1] >= damage(hit)[0]
            if step == 1 and i + 1 < count:
                assert not contacts()
        assert len(set(serials)) == count and not contacts(), serials
        number(g, clock + 104, 2)
        return damage_dealt

    def shape(hit):
        g.put(collision + 10288, 0)
        assert g.run(g.hooks[0x1696FC], hit) == 1
        return struct.unpack("<B3x7f", g.cpu.mem_read(collision + 8240, 32))

    send(peer, 1, 1, marked=False)
    assert not contacts()
    send(peer, 1, 1)
    normal, = contacts()
    assert g.get(normal + 12) == peer and ammo(peer) == 0
    assert g.cpu.mem_read(peer + 13100, 3) == b"\x01\x01\x01"
    assert damage(normal) == (27, 5), damage(normal)
    assert shape(normal) == (1, 120, 0, 0, 150, 0, 0, 0)
    assert settle(g, target, normal, 1) >= 27
    for _ in range(3):
        assert contacts() == [normal]
        assert shape(normal) == (1, 120, 0, 0, 150, 0, 0, 0)
    assert contacts() == [normal]
    assert shape(normal) == (2, 45, 0, 0, 150, 0, 0, 400)
    for _ in range(3):
        assert contacts() == [normal]
    assert not contacts()

    # Same shell, armor-skill attack and action flags. Only the weapon's base raw changes.
    equipment = g.get(peer + 5060)
    half(g, equipment + 336, 200)
    send(peer, 1, 1)
    stronger, = contacts()
    assert damage(stronger) == (38, 5), damage(stronger)
    clear()
    half(g, equipment + 336, 100)
    half(g, equipment + 800, 360)
    for family, expected in enumerate(((27, 5), (40, 15), (34, 11))):
        half(g, equipment + 800 + 2 * 27, family)
        send(peer, 1, 1)
        shell, = contacts()
        assert damage(shell) == expected, (family, damage(shell))
        clear()
    half(g, equipment + 800 + 2 * 27, 0)

    # Charged shots share the explosion contact, then use either the native
    # impact/KO field or the weapon's damaging element (including channel two).
    for element, expected in ((0, (14, 0, 0, 3)), (2, (1, 60, 0x20, 0))):
        half(g, equipment + 800 + 2 * 17, 6)  # Ailment is not a damaging element.
        half(g, equipment + 800 + 2 * 18, element)
        half(g, equipment + 800 + 2 * 3, 20)
        send(peer, 33, 1)
        replay_frame(g, peer, 68)
        second, explosion = contacts()
        assert damage(explosion) == (21, 0)
        assert (*damage(second), g.get(second + 72), g.cpu.mem_read(second + 86, 1)[0]) == expected
        assert not g.cpu.mem_read(second + 89, 1)[0]
        g.put(second + 44, 0)
        assert settle(g, target, second, 1) >= expected[0]
        assert settle(g, target, explosion, 1) == 21
        clear()
    half(g, equipment + 800 + 2 * 17, 0)
    half(g, equipment + 800 + 2 * 18, 0)

    send(peer, 66, 1)
    replay_frame(g, peer, 7)
    assert not contacts()
    replay_frame(g, peer, 8)
    replay_frame(g, peer, 8)
    vent, = contacts()
    assert ammo(peer) == 1 and damage(vent) == (1, 0)
    assert shape(vent) == (1, 120, 0, 0, 180, 0, 0, 0)
    assert settle(g, target, vent, 1) == 1
    clear()

    grade = 1
    skilled = True
    send(peer, 1, 1)
    low_grade, = contacts()
    assert damage(low_grade) == (26, 3)
    clear()
    grade = 4
    skilled = False

    send(peer, 34, 2)
    replay_frame(g, peer, 49)
    assert not contacts()
    replay_frame(g, peer, 50)
    charged = contacts()
    assert len(charged) == 2 and ammo(peer) == 1
    assert sorted(map(damage, charged)) == [(14, 0), (21, 0)]
    assert all(g.get(hit + 12) == peer for hit in charged)
    clear()

    send(peer, 34, 2)
    equipment = g.get(peer + 5060)
    half(g, equipment + 800 + 2 * 17, 1)
    half(g, equipment + 800 + 2 * 2, 20)
    values = g.run(0x27C708, peer, 17), g.run(0x27C708, peer, 2)
    assert values == (1, 20), values
    replay_frame(g, peer, 50)
    charged = contacts()
    assert sorted(map(damage, charged)) == [(1, 60), (21, 0)], list(map(damage, charged))
    clear()
    half(g, equipment + 800 + 2 * 17, 0)

    send(other, 30, 6)
    replay_frame(g, other, 49)
    assert not contacts()
    replay_frame(g, other, 50)
    burst = contacts()
    assert len(burst) == 6 and ammo(other) == 0
    assert all(g.get(hit + 12) == other and damage(hit) == (24, 4) for hit in burst)
    g.put(burst[0] + 44, 0)
    assert settle(g, target, burst[0], 2) >= 24
    clear()

    send(peer, 39, 1)
    assert ammo(peer) == 2
    g.cpu.mem_write(peer + 1206, b"\x04")
    replay_frame(g, peer, 30)
    g.cpu.mem_write(peer + 1206, b"\0")
    replay_frame(g, peer, 14)
    send(peer, 1, 2)
    quick, = contacts()
    assert ammo(peer) == 1 and damage(quick) == (40, 7)
    clear()

    send(peer, 48, 0, chambers=2)
    replay_frame(g, peer, 1)
    assert not contacts()
    replay_frame(g, peer, 2)
    short, = contacts()
    assert damage(short) == (190, 40), damage(short)
    assert shape(short) == (2, 150, 0, 0, 0, 0, 0, 750)
    discharge(short, 1, 2, 2)
    clear()

    send(peer, 73, 0, chambers=2)
    g.cpu.mem_write(peer + 1206, b"\x04")
    replay_frame(g, peer, 58)
    g.cpu.mem_write(peer + 1206, b"\0")
    replay_frame(g, peer, 29)
    assert not contacts()
    replay_frame(g, peer, 30)
    overcharged, = contacts()
    assert damage(overcharged) == (244, 52)
    assert shape(overcharged) == (2, 300, 0, 0, 0, 0, 0, 1400)
    discharge(overcharged, 1, 2, 2)
    clear()

    other_equipment = g.get(other + 5060)
    half(g, other_equipment + 800 + 2 * 17, 3)
    half(g, other_equipment + 800 + 2 * 2, 24)
    g.cpu.hook_del(g.traps.pop(0x173944))
    fire_zone = g.run(0xBAB60, target[0], 0)
    g.cpu.mem_write(fire_zone + 3, b"\x64")
    send(other, 59, 3)
    replay_frame(g, other, 1)
    assert not contacts()
    replay_frame(g, other, 2)
    number(g, clock + 104, 1)
    wyvern, = contacts()
    assert ammo(other) == 3 and damage(wyvern) == (56, 12)
    attribute = g.get(wyvern + 72)
    assert attribute & 0x2f0 == 0x10, hex(attribute)  # Fire even on a thunder weapon.
    # Missing the first two collision passes must leave all five hits available.
    before_contact = g.half(wyvern + 52)
    assert contacts() == [wyvern] and contacts() == [wyvern]
    assert g.half(wyvern + 52) == before_contact
    assert discharge(wyvern, 2, 5, 1) == [68] * 5
    clear()
    for aimed_state, clip in ((88, 1220), (104, 1236)):
        send(peer, aimed_state, 3)
        assert g.half(peer + 1204) == clip
        replay_frame(g, peer, 1)
        assert not contacts()
        replay_frame(g, peer, 2)
        aimed, = contacts()
        assert ammo(peer) == 3 and damage(aimed) == (56, 12)
        assert shape(aimed) == (2, 140, 0, 0, 140, 0, 0, 640), shape(aimed)
        discharge(aimed, 1, 5, 2)
        clear()
    print("GL: weapon base attack, three shell types, and 5/2/2 Wyvern Fire HP hits with hunter credit passed")


if __name__ == "__main__":
    sword_shield()
    gunlance()
