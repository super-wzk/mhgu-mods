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

    print("GU quest/lobby weapon parts: missing fallback, late load, equipment change, late peer identity and retail paths passed")


if __name__ == "__main__":
    replay()
