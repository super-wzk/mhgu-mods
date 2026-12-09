"""Replay GU weapon-part updates on returning from a quest to the lobby."""

import json
import struct

from verify_magnet_spike import PLUGIN, REPO
from verify_style import MANAGER, SAVE, boot, character_save, select_character


class Lobby:
    def __init__(self, content=True):
        g = self.g = boot((REPO / "mhgu/main.elf").read_bytes(), None, ("registry",))
        if content:
            exports = g.load(PLUGIN, 0x9200000)
            for hook in ("forge_onLoad", "forge_onInit"):
                g.run(exports[hook], MANAGER)

        self.manager = g.alloc(40100)
        self.equipment = self.manager + 124
        g.put(0x1885B58, self.manager)
        g.cpu.mem_write(self.equipment + 28, struct.pack("<HH", 7, 1))
        self.select(0x1001 if content else None)

        self.archive, self.trial, self.phantom, self.stock = (g.alloc(560) for _ in range(4))
        for resource in (self.archive, self.trial, self.phantom, self.stock):
            g.put(resource + 80, 1)
        manager, vtable, loader = (g.alloc(n) for n in (4, 64, 4))
        g.put(0x2126A64, manager)
        g.put(manager, vtable)
        g.put(vtable + 48, loader)
        self.requests = []
        g.stub(loader, self.load)
        self.native_mesh = 0
        self.binds = []

        # Supply resource results and skip unrelated visual and sound work.
        # Keep GU's part state machine, resource fields and bind entry live.
        for address in (0x3F8398, 0x287128, 0x13F554, 0x13F594, 0x13F5D4, 0x286C2C, 0x286E28,
                        0x287024, 0x28799C, 0x53A7F4, 0x957480, 0x957400, 0x887648, 0x887660):
            self.stub(address, lambda *_: 0)
        self.stub(0x13EFF20, lambda dst, n, byte, *_:
                  g.cpu.mem_write(dst, bytes([byte & 255]) * n))
        self.stub(0x152960, lambda owner, resource, *_: self.native_mesh if resource == 20415 else 0)
        self.stub(0x286AC0, lambda _, category, slot, number: 20414 + number)

    def stub(self, address, callback):
        g = self.g
        if address in g.traps:
            g.cpu.hook_del(g.traps.pop(address))
        g.stub(address, callback)

    def select(self, equipment):
        saved = json.loads(character_save({}))
        saved["data"]["inventory"] = {
            "instances": {} if equipment is None else {"1": {"equipment": equipment, "upgrade": 0}},
            "equipped": None if equipment is None else 1,
            "sets": {},
        }
        self.g.files[SAVE] = json.dumps(saved).encode()
        select_character(self.g, 0)

    def load(self, manager, kind, name, flags):
        path = self.g.string(name)
        self.requests.append(path)
        return {
            r"arc\frontier\magnet_spike": self.archive,
            r"weapon\frontier\magnet_spike\wk400": self.trial,
            r"weapon\frontier\magnet_spike\wk451": self.phantom,
        }[path]

    def hunter(self, role, member=0):
        g = self.g
        actor, part, hunter_vt, part_vt, dti, dti_entry, bind, noop, body = (
            g.alloc(n) for n in (14000, 5152, 1008, 96, 32, 4, 4, 4, 5152)
        )
        native_vt = 0x1748974 if role else 0x1749A88
        g.cpu.mem_write(hunter_vt, bytes(g.cpu.mem_read(native_vt, 1008)))
        g.stub(noop, lambda *_: 0)
        for offset in (200, 700, 704):
            g.put(hunter_vt + offset, noop)
        g.put(actor, hunter_vt)
        equipment = self.manager + 7004 + 1376 * member if member else self.equipment
        g.put(actor + 5060, equipment)
        g.put(actor + 5064, role)
        g.put(self.manager + 28 + 4 * member, actor)
        g.put(actor + 9092, body)
        g.put(body + 4984, 1)
        g.put(actor + 9120, part)
        g.put(part, part_vt)
        g.put(part_vt + 20, dti_entry)
        g.put(part_vt + 88, bind)
        g.put(dti + 28, g.get(0x1887CE4))
        g.stub(dti_entry, lambda *_: dti)
        g.stub(bind, self.bind)
        g.put(part + 48, actor)
        g.put(part + 4984, 3)
        g.put(part + 4988, 1)
        g.put(part + 4992, 0xffffffff)
        return actor, part

    def bind(self, part, mesh, *_):
        if mesh:
            self.binds.append((part, mesh))
        self.g.put(part + 240, mesh)

    def update(self, actor, frames=8):
        for _ in range(frames):
            self.g.run(0x288954, actor)

    def mesh(self, part):
        return self.g.get(part + 240)

    def receive_peer_equipment(self):
        g = self.g
        packet = g.alloc(1472)
        g.put(0x18843F0, g.alloc(0x16280))
        g.cpu.mem_write(packet + 8, bytes(g.cpu.mem_read(self.equipment, 1376)))
        g.put(packet + 1400, 0x98000000 | (0x1001 << 1))
        for address in (0x26E580, 0x4D31E8, 0x4D399C, 0x26FC24, 0xE174C, 0x561F44, 0x2861C4):
            self.stub(address, lambda *_: 0)
        self.stub(0x22D8B4, lambda manager, member, *_: int(member == 1))
        self.stub(g.originals[0x26E600],
                  lambda dst, src, *_: g.cpu.mem_write(dst, bytes(g.cpu.mem_read(src, 1376))))
        self.stub(0x26FDE8, lambda eq, ready, *_: g.put(eq + 1288, ready))
        self.stub(0x26FDDC, lambda eq, *_: g.get(eq + 1288))
        self.stub(0x13EFE3C, lambda dst, src, n, *_: g.cpu.mem_write(dst, bytes(g.cpu.mem_read(src, n))))
        g.run(0x202894, 0, packet, 1)


def replay():
    native = Lobby(content=False)
    native.native_mesh = native.stock
    actor, part = native.hunter(1)
    native.update(actor)
    assert native.mesh(part) == native.stock and not native.requests

    game = Lobby()
    quest, quest_part = game.hunter(0)
    game.update(quest)
    assert game.mesh(quest_part) == game.trial

    # The new lobby part has a valid weapon request and no retail mesh.
    actor, part = game.hunter(1)
    assert part != quest_part
    game.g.thread += 4  # A worker may finish the native part request first.
    game.update(actor)
    assert game.mesh(part) == 0
    game.g.thread -= 4
    game.update(actor)
    assert game.mesh(part) == game.trial
    assert game.binds.count((part, game.trial)) == 1

    # Both archive and model can finish after GU has settled on the fallback.
    game = Lobby()
    game.native_mesh = game.stock
    game.g.put(game.archive + 80, 0)
    game.g.put(game.trial + 80, 0)
    actor, part = game.hunter(1)
    game.update(actor)
    assert game.mesh(part) == game.stock
    game.g.put(game.archive + 80, 1)
    game.update(actor)
    assert game.mesh(part) == game.stock
    game.g.put(game.trial + 80, 1)
    game.update(actor)
    assert game.mesh(part) == game.trial
    assert game.binds.count((part, game.trial)) == 1

    # While the initial model is loading, a different equipped weapon wins.
    game = Lobby()
    game.native_mesh = game.stock
    game.g.put(game.trial + 80, 0)
    actor, part = game.hunter(1)
    game.update(actor)
    assert game.mesh(part) == game.stock
    game.select(0x1002)
    game.g.put(game.trial + 80, 1)
    game.g.put(actor + 9344, 1)  # Wait for a queued native weapon refresh.
    game.update(actor)
    assert game.mesh(part) == game.stock
    game.g.put(actor + 9344, 0)
    game.update(actor)
    assert game.mesh(part) == game.phantom
    assert (part, game.trial) not in game.binds

    game = Lobby()
    game.native_mesh = game.stock
    game.g.put(game.trial + 80, 0x10)  # The registered model failed to load.
    actor, part = game.hunter(1)
    game.update(actor)
    assert game.mesh(part) == game.stock and game.binds == [(part, game.stock)]

    game = Lobby()
    game.native_mesh = game.stock
    peer, part = game.hunter(1, member=1)
    game.update(peer)
    assert game.mesh(part) == game.stock and not game.requests
    game.receive_peer_equipment()
    game.update(peer)
    assert game.mesh(part) == game.trial and game.binds.count((part, game.trial)) == 1

    # Retail armor parts that completed 288954 without a mesh (state=1, mesh=0,
    # pending!=MAX, installed=MAX) recover either by re-entering state 3 once
    # 152960 returns the model, or by releasing the stale ARC via 152F6C and
    # re-requesting via 2899FC.
    game = Lobby()
    res_mgr, stale_arc, arm_part, leg_part = (game.g.alloc(n) for n in (128, 128, 5152, 5152))
    game.g.put(0x18571E8, res_mgr)
    actor, weapon_part = game.hunter(1)
    part_vt = game.g.get(weapon_part)
    game.g.put(actor + 9120, 0)
    gender_fn = game.g.alloc(4)
    game.g.stub(gender_fn, lambda *_: 1)
    game.g.put(game.g.get(actor) + 356, gender_fn)
    released, rerequested = [], []
    game.stub(0x152F6C, lambda mgr, arc, who, *_: (released.append((mgr, arc, who)), 0)[1])
    game.stub(0x2899FC, lambda who, slot, num, *_: (rerequested.append((who, slot, num)), 1)[1])
    arm_key = game.g.run(0x286658, actor, 1, 1, 0x288)
    arm_mesh = game.g.alloc(128)
    game.stub(0x152960, lambda _, key, *__: arm_mesh if key == arm_key else 0)
    for slot, p, ticket in ((1, arm_part, 17), (3, leg_part, 19)):
        game.g.put(p, part_vt)
        game.g.put(actor + 9092 + 4 * slot, p)
        game.g.put(p + 48, actor)
        game.g.put(p + 4984, 1)
        game.g.put(p + 4988, 0x288)
        game.g.put(p + 4992, 0xFFFFFFFF)
        game.g.put(actor + 9796 + 4 * ticket, stale_arc)
    # 3 frames trigger the probe: slot 1 finds arm_mesh -> state 3; slot 3 gets 0 -> release ticket 19.
    game.update(actor, frames=3)
    assert game.g.get(arm_part + 4984) == 3
    assert released == [(res_mgr, stale_arc, actor)] and game.g.get(actor + 9796 + 4 * 19) == 0
    assert not rerequested
    # 3 more frames finish the 2-frame unload wait and re-request slot 3 via 2899FC,
    # while slot 1 completes native 288D10 -> 289670 and binds arm_mesh.
    game.update(actor, frames=3)
    assert game.mesh(arm_part) == arm_mesh
    assert rerequested == [(actor, 3, 0x288)]

    # Quest hunters (role=0), roaming peer actors outside manager+28..44,
    # face/hair slots (5/6), failed equipment swaps (installed != MAX), and
    # custom model_ids (>= 800, must not index native 0x286658) also recover.
    game = Lobby()
    res_mgr, stale_arc, face_part, custom_helm = (game.g.alloc(n) for n in (128, 128, 5152, 5152))
    game.g.put(0x18571E8, res_mgr)
    # Spawn a roaming peer (role=1) NOT registered in manager+28..44.
    roaming, wpart = game.hunter(1, member=1)
    game.g.put(game.manager + 28 + 4, 0)
    part_vt = game.g.get(wpart)
    game.g.put(roaming + 9120, 0)
    gender_fn = game.g.alloc(4)
    game.g.stub(gender_fn, lambda *_: 1)
    game.g.put(game.g.get(roaming) + 356, gender_fn)
    released, rerequested = [], []
    game.stub(0x152F6C, lambda mgr, arc, who, *_: (released.append((mgr, arc, who)), 0)[1])
    game.stub(0x2899FC, lambda who, slot, num, *_: (rerequested.append((who, slot, num)), 1)[1])
    game.stub(0x152960, lambda *_: 0)
    # Slot 5 (face, ticket 21) and slot 4 (custom helm id 850, installed=0, ticket 20).
    for slot, p, ticket, pending, installed in (
        (5, face_part, 21, 3, 0xFFFFFFFF),
        (4, custom_helm, 20, 850, 0),
    ):
        game.g.put(p, part_vt)
        game.g.put(roaming + 9092 + 4 * slot, p)
        game.g.put(p + 48, roaming)
        game.g.put(p + 4984, 1)
        game.g.put(p + 4988, pending)
        game.g.put(p + 4992, installed)
        game.g.put(roaming + 9796 + 4 * ticket, stale_arc)
    game.update(roaming, frames=3)
    assert len(released) == 2
    assert game.g.get(roaming + 9796 + 4 * 20) == 0
    assert game.g.get(roaming + 9796 + 4 * 21) == 0
    game.update(roaming, frames=3)
    assert (roaming, 4, 850) in rerequested
    assert (roaming, 5, 3) in rerequested

    # Quest hunter (role=0) also recovers failed armor slot 0 (body).
    quest_body = game.g.alloc(5152)
    qactor, qwpart = game.hunter(0, member=2)
    game.g.put(qactor + 9120, 0)
    game.g.put(game.g.get(qactor) + 356, gender_fn)
    game.g.put(quest_body, part_vt)
    game.g.put(qactor + 9092, quest_body)
    game.g.put(quest_body + 48, qactor)
    game.g.put(quest_body + 4984, 1)
    game.g.put(quest_body + 4988, 0x10)
    game.g.put(quest_body + 4992, 0xFFFFFFFF)
    game.g.put(qactor + 9796 + 4 * 16, stale_arc)
    released.clear()
    rerequested.clear()
    game.update(qactor, frames=3)
    assert released == [(res_mgr, stale_arc, qactor)]
    game.update(qactor, frames=3)
    assert rerequested == [(qactor, 0, 0x10)]

    print("GU quest/lobby weapon parts: missing fallback, late load, equipment change, late peer identity, retail recovery and retail paths passed")


if __name__ == "__main__":
    replay()
