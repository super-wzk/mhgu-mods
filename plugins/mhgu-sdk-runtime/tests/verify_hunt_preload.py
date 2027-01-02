"""Delay archive, motion and hit-shape completion independently at GU's hunter-ready check."""

from gu_replay import stub_hunter_loading
from verify_weapon_styles import CASES, REPO
from verify_style import (
    INIT_HUNTER, MANAGER, PROVIDER, PROVIDER_BASE, api_for, boot, character_save,
    hunters, select_character, service, style_descriptor,
)

TICK, INITIAL, READY, LOAD = 0x27B9C8, 0x27BB2C, 0x27C664, 0xBCAD18
ARC, MOTION, SHAPE = 0x2124DF0, 0x2125210, 0x1857810


def legacy(elf):
    g = boot(elf, character_save({0: 60}), ("registry",))
    assert READY not in g.hooks and INITIAL not in g.hooks
    register, _ = service(g)
    assert g.run(register, style_descriptor(g, 60, 0), 0, 0) == 0
    prepare = g.alloc(4)
    seen = []
    g.stub(prepare, lambda hunter, *_: seen.append(hunter))
    bind = g.get(api_for(g, b"mhgu::StylePreloadV1", b"SPL1"))
    assert g.run(bind, 60, prepare) and INITIAL not in g.hooks
    actor, _, peer = hunters(g)
    g.stub(g.originals[INIT_HUNTER], lambda *_: 7)
    for hunter in (peer, actor):
        assert g.run(g.hooks[INIT_HUNTER], hunter) == 7
    assert seen == [actor]
    print("SDK only and V1 callback without resource declarations passed")


def verify(elf, plugin, archive, motions, shapes, *, equipment=None, style=None, reverse=False):
    weapon, ident, vt = style or (0, 0, 0x1749A88)
    save = character_save({weapon: ident} if style else {}, equipment=equipment)
    g = boot(elf, save, ())
    path = REPO / f"plugins/{plugin}/dist/{plugin}/romfs/nativeNX/plugins/{plugin.replace('-', '_')}.nro"
    order = [(PROVIDER, PROVIDER_BASE), (path, 0x9200000)]
    for nro, base in order[::-1] if reverse else order:
        assert INITIAL not in g.hooks
        exports = g.load(nro, base)
        for callback in ("forge_onLoad", "forge_onInit"):
            g.run(exports[callback], MANAGER)
    select_character(g, 0)
    assert INITIAL in g.hooks and READY not in g.hooks and g.get(vt + 136) == READY, g.logs
    events = stub_hunter_loading(g, vt)
    manager, actor, peer = (g.alloc(n) for n in (40032, 14000, 14000))
    g.put(0x1885B58, manager)
    g.put(manager + 28, actor)
    equip = manager + 124
    g.cpu.mem_write(equip + 1236, bytes([weapon]))
    for hunter in (actor, peer):
        g.put(hunter, vt)
        g.put(hunter + 5060, equip)
        g.put(hunter + 5068, int(hunter == actor))
        g.put(hunter + 5072, 1)
        g.put(hunter + 5076, 1 | 100 << 16)
        g.put(hunter + 9472, 0x200)
    g.stub(0x3F8398, lambda *_: 0)
    loader, table = g.alloc(128), g.alloc(64)
    g.put(0x2126A64, loader)
    g.put(loader, table)
    g.put(table + 48, g.hooks[LOAD])
    calls, handles = [], {}

    def request(_, kind, path, flags):
        name = g.string(path)
        assert flags == 2 and kind in (ARC, MOTION, SHAPE), (name, flags)
        if kind != ARC:
            assert g.get(handles[archive] + 80) == 1, name
            assert name not in handles, name
        calls.append((name, kind))
        if name not in handles:
            handles[name] = g.alloc(176)
        return handles[name]

    g.stub(g.originals[LOAD], request)

    def ready(who=actor):
        g.run(TICK, who)
        return g.run(READY, who)

    assert ready(peer) == 1 and not calls
    assert events == ["finish"]
    if style:
        g.cpu.mem_write(equip + 1236, bytes([weapon ^ 1]))
        assert ready() == 1 and not calls
        # GU has finished loading but +4 remains zero until 29B65C dispatches.
        # A late style resolution must not turn a published 1 back into 0.
        g.cpu.mem_write(equip + 1236, bytes([weapon]))
        assert ready() == 1 and not calls
        assert g.get(actor + 4) == 0 and g.get(actor + 5072) == 3
        g.put(actor + 5072, 1)  # Fresh spawn with the style already selected.
        common = r"arc\frontier\common"
        assert ready() == ready() == 0 and calls == [(common, ARC)], calls
        g.put(handles[common] + 80, 1)
    assert ready() == ready() == 0 and calls[-1] == (archive, ARC), calls
    assert len(calls) == (2 if style else 1), calls
    if style:
        # Switching away must immediately release the old style's wait.
        g.cpu.mem_write(equip + 1236, bytes([weapon ^ 1]))
        assert ready() == 1
        g.cpu.mem_write(equip + 1236, bytes([weapon]))
        assert ready() == 1
        g.put(actor + 5072, 1)
        assert ready() == 0
    g.put(handles[archive] + 80, 1)
    assert ready() == 0, (plugin, calls, g.logs)
    assert {name for name, kind in calls if kind == MOTION} == motions, calls
    actual = {name for name, kind in calls if kind == SHAPE}
    if isinstance(shapes, int):
        assert len(actual) == shapes, calls
    else:
        assert actual == shapes, calls
    queued = list(calls)
    for name in sorted(motions):
        assert ready() == 0
        g.put(handles[name] + 80, 1)
    for name in sorted(actual):
        assert ready() == 0
        g.put(handles[name] + 80, 1)
    events.clear()
    assert ready() == ready() == 1 and calls == queued and events == ["finish"]
    # A pending resource after spawn cannot gate GU's separate refresh path.
    failed = handles[next(iter(motions))]
    g.put(failed + 80, 0)
    assert ready() == 1 and calls == queued
    g.put(actor + 4, 1)
    g.put(actor + 5072, 2)
    assert ready() == 1 and events == ["finish", "refresh"] and calls == queued
    # Terminal flags must not keep a new hunter waiting.
    g.put(actor + 4, 0)
    for status in (0x10, 0x40):
        g.put(actor + 5072, 1)
        g.put(failed + 80, status)
        assert ready() == 1
    print(plugin, equipment or ident, len(motions), "motion banks and", len(actual), "hit shapes passed")


def replay():
    elf = (REPO / "research/mhgu/main.elf").read_bytes()
    legacy(elf)
    for i, (name, weapon, ident, vt, _, tag, _, shapes, _) in enumerate(CASES):
        files = [0, 2, 4, "reload"] if tag == "gl" else [0, 2, 4]
        verify(elf, name + "-extreme", rf"arc\frontier\{tag}",
               {rf"player\mot\frontier_{tag}\{n}" for n in files},
               {rf"player\hit\frontier_{tag}\{n}" for n in shapes},
               style=(weapon, ident, vt), reverse=bool(i % 2))
    for name, archive, ident, tag, shapes in (
        ("magnet-spike", r"arc\frontier\magnet_spike", 0x1001, "frontier_ms", 10),
        ("tonfa", r"arc\frontier\tonfa", 0x1101, "frontier_tf", 11),
        ("accel-axe", r"arc\xr\accel_axe", 0x1201, "xr_ax", 16),
    ):
        verify(elf, name, archive, {rf"player\mot\{tag}\{n}" for n in (0, 2, 4)},
               shapes, equipment=ident, reverse=True)
    for ident, moves in enumerate(("starscourge", "ruins", "rivers"), 40000):
        verify(elf, "tarnished", r"arc\er\tarnished", {rf"player\mot\tarnished\{moves}"},
               {rf"er\tarnished\{moves}"}, equipment=ident)


if __name__ == "__main__":
    replay()
