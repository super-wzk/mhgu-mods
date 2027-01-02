"""Start GU's first quest update from a saved Newtype Magnet Spike without visiting the box."""

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "plugins/equipment-newtype/tests"))
sys.path.insert(0, str(ROOT / "tools/tests"))
from verify_newtype import FILE, Replay, enter_quest, find_service, stub_hunter_factory, unpack
from gu_replay import motion_loader, stub_hunter_loading
from verify_packed_release import KINDS, LOAD, assets
from verify_style import ENCODE, INIT_HUNTER

READY = 0x27C664
ARC = r"arc\frontier\magnet_spike"
MOTIONS = [rf"player\mot\frontier_ms\{i}" for i in (0, 2, 4)]


class Start(Replay):
    grid_hooks = Replay.grid_hooks | {INIT_HUNTER}
    inline_hooks = Replay.inline_hooks | grid_hooks

    def open_menu(self):
        pass  # Replay normally opens the equipment box after selecting a character.


def before_spawn(g):
    # At cold LOAD the village actor does not yet exist to refresh its equipment.
    g.put(g.manager + 28, 0)
    g.put(g.classic + 1292, 0)


def verify(image, files, resources, order, *, warm):
    g = Start(image, order, files, fixtures=False, weapons=False, before_select=before_spawn)
    actor = g.actor
    stub_hunter_factory(g, actor)
    assert g.run(0x275A68, g.manager, 0, 1, g.classic) == actor
    assert g.get(actor + 5060) != g.classic
    eq = enter_quest(g)
    registry = find_service(g, b"mhgu::StyleRegistryV4", b"SRG4")
    assert g.run(g.get(registry + 4), 0x10010) == 16
    assert g.run(0xDB7E0, eq + 24) == 320
    vt = 0x1749A88
    assert g.get(vt + 136) == READY and READY not in g.hooks
    g.put(actor, vt)
    g.put(g.run(g.get(vt + 20)) + 16, 0x1886BB8)
    g.put(actor + 5068, 1)
    g.put(actor + 5072, 0)
    g.put(actor + 5076, 1 | 100 << 16)
    g.put(actor + 5104, 1)
    g.put(actor + 9478, 1)

    # Parse the shipped LMTs with GU, but expose them only after the ARC completes.
    load = motion_loader(g)
    banks = {name: load(resources[name, 0x76820D81]) for name in MOTIONS}
    shapes = {name: g.alloc(176) for name, kind in resources if kind == KINDS[".hts"]}
    assert len(shapes) == 10
    for shape in shapes.values():
        g.put(shape + 80, int(warm))
    g.put(banks[MOTIONS[-1]] + 80, int(warm))
    manager, methods, archive = (g.alloc(n) for n in (128, 64, 176))
    g.put(0x2126A64, manager)
    g.put(manager, methods)
    g.put(methods + 48, g.hooks[LOAD])
    g.put(archive + 80, int(warm))
    requests, bound = [], []
    updates = stub_hunter_loading(g, vt)

    def request(_, kind, path, mode):
        name = g.string(path)
        requests.append((name, mode))
        if kind == 0x2124DF0:
            assert name == ARC
            return archive
        assert g.get(archive + 80) == 1, requests
        if kind in (0x2125210, 0x1857810):
            assert mode == (1 if "init" in updates else 2)
            return (banks if kind == 0x2125210 else shapes)[name]
        assert "init" in updates and mode == 2
        return 0

    def bind(owner, resource, slot, _):
        assert owner == actor and 8 <= slot < 16
        bound.append(resource)
        g.put(owner + 3844 + slot * 4, resource)

    def action(*_):
        assert bound == list(banks.values())
        updates.append("action")

    g.stub(LOAD, request)
    g.stub(0x957400, bind)
    g.stub(g.trampolines[INIT_HUNTER], lambda *_: updates.append("init"))
    g.stub(0x29B8E8, action)

    def waiting():
        # Execute the whole GU loading loop and the early exit through 27C638.
        g.run(0x29B65C, actor)
        assert g.get(actor + 5072) == 1 and g.run(READY, actor) == 0
        assert updates == ["start"] and not bound
        assert g.cpu.mem_read(actor + 4, 1) == b"\0"

    ticket = g.alloc(176)
    g.put(actor + 9796 + 34 * 4, ticket)  # Last of GU's 35 native tickets.
    g.put(actor + 9472, 0)
    waiting()
    waiting()
    assert not requests
    g.put(ticket + 80, 1)
    if not warm:
        for _ in range(3):
            waiting()
        assert requests == [(ARC, 2)], requests
        g.put(archive + 80, 1)
        waiting()
        count = len(requests)
        g.put(banks[MOTIONS[-1]] + 80, 1)
        waiting()
        assert len(requests) == count
        for shape in shapes.values():
            g.put(shape + 80, 1)
    # GU can still be waiting for parts after completing the resource phase.
    g.run(0x29B65C, actor)
    assert g.get(actor + 5072) == 3 and g.run(READY, actor) == 0
    assert updates == ["start", "finish"] and not bound
    g.put(actor + 9472, 0x200)
    assert g.run(READY, actor) == 1
    g.run(0x29B65C, actor, until=0x29B6C0)
    assert updates == ["start", "finish", "init", "action"]
    assert g.get(actor + 5072) == 3 and g.run(READY, actor) == 1
    # The model request and the frontier_ms route share the same native ARC.
    assert requests[:3] == [(ARC, 2), (ARC, 2), (MOTIONS[0], 2)], requests
    for mode in (2, 1):
        assert [name for name, m in requests if m == mode and name in banks] == MOTIONS
        assert {name for name, m in requests if m == mode and name in shapes} == shapes.keys()
    assert g.run(g.hooks[ENCODE], actor, 5002) == 0xF02
    assert g.run(g.hooks[ENCODE], actor, 0x10000 | 1440) == 0xD28
    assert g.run(g.hooks[ENCODE], actor, 0x10000 | 1023) == 0xF17
    count = len(requests)
    g.put(archive + 80, 0)  # Late changes cannot re-enter the initial wait.
    g.run(0x29B65C, actor, until=0x29B6C0)
    assert updates == ["start", "finish", "init", "action", "action"]
    assert len(requests) == count and g.files[FILE] == files[FILE]
    print("Newtype Magnet Spike reload, first draw and both forms passed", order, "warm" if warm else "cold")


if __name__ == "__main__":
    image = (ROOT / "research/mhgu/main.elf").read_bytes()
    resources = assets(ROOT / "plugins/magnet-spike/dist/magnet-spike/romfs/nativeNX/arc/frontier/magnet_spike.arc")
    order = ("sdk", "magnet-spike", "plugin")
    writer = Start(image, order, fixtures=False, weapons=False)
    writer.equip_file("magnet_spike_trial_8", style=16)
    writer.save()
    assert unpack(writer.files[FILE])["style"] == 16
    verify(image, writer.files, resources, order, warm=False)
    verify(image, writer.files, resources, order[::-1], warm=True)
