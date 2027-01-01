"""Exercise utility skills in both release NROs using memory-only equipment and saves."""

import struct
from functools import cache
from math import isclose

from pack_source import affixes, test_equipment
from verify_newtype import ROOT, Replay, arm, enter_quest

JEWELS = (
    "item_prolonger",
    "free_meal",
    "speed_eating",
    "bombardier",
    "mushroomancer",
    "wide_range",
    "palico_rally",
    "botanist",
    "geologist",
    "entomologist",
    "stealth",
    "scenthound",
    "intimidator",
)
PASSIVES = (
    "dungmaster",
    "flash_pro",
    "master_fisher",
    "bbq_master",
    "pro_transporter",
    "master_gatherer",
    "honey_hunter",
    "carving_pro",
)

# Match Forge's two-word trampolines. Inline sites without a saved original
# are always hooked by StrictGame.
SHARING_HOOKS = {0x2AEEA0, 0x115D8DC, 0x54EBFC}
SHARING_INLINE = {
    0x19BA80,
    0x54EB10,
    0x2FABDC,
    0x2FB0A0,
    0x2FD7C8,
    0x2FB9FC,
    0x2FBAD8,
    0x2FBAEC,
    0x2FC314,
    0x2FC3E4,
    0x2FC468,
    0x2FC47C,
    0x2FCAE8,
    0x2FCC2C,
    0x2FCC60,
    0x2FCC94,
    0x2FCCC4,
    0x2FCDF4,
    0x2FCF70,
    0x2FCF84,
    0x2FD104,
    0x2FD118,
    0x2FD378,
}
HOOKS = SHARING_HOOKS | {
    0x2FD67C,
    0x2FD530,
    0x2A21D8,
    0x2D5A2C,
    0x2D4544,
    0x2F4EE0,
    0x2E04D4,
    0x31B228,
    0xC9604,
    0xC3144,
}
INLINE = SHARING_INLINE | {
    0x1942B0,
    0x45F654,
    0x764B4,
    0x2A368C,
    0x2FCA80,
    0x2D5414,
    0x45CEB0,
    0x45F608,
    0x47D0A4,
    0x45FE9C,
    0x460348,
    0x460B7C,
    0xE4D34,
    0xE5934,
    0x47D730,
    0x171918,
    0x172FCC,
    0x177400,
}


@cache
def socket_pack():
    # Only the empty helmet is synthetic. All skills and jewels come from skills.ntc.
    item = {
        "name": "utility",
        "group": "utility",
        "slot": "head",
        "model": {"kind": 1, "row": 1},
        "stats": {"sockets": {i + 1: 4 for i in range(len(JEWELS))}},
    }
    return test_equipment("utility-test", {"utility": item})


def armor(level, native_only):
    stats = {name: level - 1 for name in JEWELS if level > 1}
    stats.update({name: 1 for name in PASSIVES if level})
    if native_only:
        stats = {
            "item_prolonger": 3,
            "palico_rally": 2,
            "free_meal": 1,
            "wide_range": 5,
            "pro_transporter": 1,
            "honey_hunter": 1,
            "carving_pro": 1,
        }
    return {
        "id": 2,
        "equipment": "utility",
        "armor_level": 1,
        "modifiers": affixes([
            {"stat": {"skill": name}, "operations": [{"op": "Add", "value": n}]}
            for name, n in stats.items()
        ]),
        "sockets": {str(i + 1): name for i, name in enumerate(JEWELS) if level},
    }


class Hunt(Replay):
    grid_hooks = Replay.grid_hooks | HOOKS
    inline_hooks = Replay.inline_hooks | HOOKS

    def __init__(self, image, level, order, *, native_only=False):
        content = "plugin" in order
        super().__init__(
            image,
            order,
            fixtures=False,
            weapons=False,
            before_select=socket_pack() if content else None,
        )
        self.level = level
        if content:
            self.equip_file(
                "bherna_great_sword", armor={"head": 2}, extra=[armor(level, native_only)]
            )
            self.eq = enter_quest(self)
        else:
            self.eq = self.classic
        # Hooks are installed lazily for the equipped domain. A fresh empty
        # loadout exercises the original instructions with no forced activation.
        if level:
            assert HOOKS | INLINE <= self.hooks.keys(), (
                HOOKS | INLINE
            ) - self.hooks.keys()
            for pc in INLINE:
                self.put(pc + 4, 0xE7F000F0)
        else:
            assert not (HOOKS | INLINE) & self.hooks.keys()
        self.setup_hunters()

    def setup_hunters(self, *, companion=0):
        self.table = self.alloc(2400)
        noop = self.alloc(4)
        self.stub(noop, lambda *_: 0)
        for i in range(0, 2400, 4):
            self.put(self.table + i, noop)
        self.other = self.alloc(50000)
        self.put(self.other + 5060, self.classic)
        self.put(self.manager + 32, self.other)
        for actor in (self.actor, self.other):
            self.put(actor, self.table)
            self.put(actor + 12, 1)
            self.put(actor + 5068, 1)
            self.put(actor + 4180, 1)
        self.stub(0x258FFC, lambda _, index, *_args: companion if index == 0 else 0)
        for pc in (
            0x2864D4,
            0x2864E0,
            0x2FD3DC,
            0x4EF090,
            0x282FD8,
            0x283238,
            0x281998,
            0x281A70,
            0x2E9B7C,
        ):
            self.stub(pc, lambda *_: 0)

    def callback(self, offset, fn):
        pc = self.alloc(4)
        self.stub(pc, fn)
        self.put(self.table + offset, pc)

    def write(self, address, fmt, *values):
        self.cpu.mem_write(address, struct.pack("<" + fmt, *values))

    def number(self, address):
        return struct.unpack("<f", self.cpu.mem_read(address, 4))[0]

    def scalar(self, index, value=None):
        reg = arm.UC_ARM_REG_S0 + index
        if value is not None:
            self.cpu.reg_write(reg, struct.unpack("<I", struct.pack("<f", value))[0])
        return struct.unpack("<f", struct.pack("<I", self.cpu.reg_read(reg)))[0]


def load_items(g, items):
    # Only copy the fields the pouch and gathering read from GU's 56-byte
    # rItemData rows (185694). The icon starts at file offset 16.
    raw = (g.rom_root / "table/itemData.itm").read_bytes()
    width = (len(raw) - 8) // struct.unpack_from("<I", raw, 4)[0]
    records = g.get(g.get(g.get(0x18583A8) + 28) + 108)
    for item in items:
        start = 8 + width * item
        row = records + 56 * item
        g.cpu.mem_write(row + 8, raw[start : start + 7])
        g.cpu.mem_write(row + 18, raw[start + 9 : start + 13])
        g.cpu.mem_write(row + 24, raw[start + 16 : start + 19])


def check_pouch(g):
    # 275A30 still returns Classic even when the quest hunter has native 232.
    assert g.run(0x275A30, g.manager) == g.classic
    assert not g.skill(g.classic, 232)
    items = [9, *range(292, 302), 2054, 246]
    load_items(g, items)
    pouch, data = g.alloc(256), g.get(0x18583A8)
    # Toadstool and Exciteshroom are selectable even without the skill.
    visible = {9, 295, 297, 246}
    for level, extra in enumerate(({292}, {293, 294}, {296, 298}), 1):
        if g.level >= level:
            visible.update(extra)
    slots = []
    for slot, item in enumerate(items):
        g.write(pouch + 26 + 4 * slot, "HH", item, 1)
        if item in visible:
            slots.append(slot)
    assert g.run(0x19CEA4, pouch, 0) == len(slots), (g.level, slots)
    assert g.run(0x19CEA4, pouch, 1) == len(slots) - 1  # Exclude the Alchemy Barrel.
    for left, right in zip(slots, slots[1:]):
        assert g.run(0x19BFCC, pouch, left, 0) == right, (g.level, left, right)
        assert g.run(0x19BFCC, pouch, right, 1) == left, (g.level, left, right)
    assert g.run(0x194250, data, 299, 1) == 1  # GU's include-all flag.
    assert g.run(0x194250, data, 2991, 0) == 0


def check_pouch_release(g):
    data = g.get(0x18583A8)

    def check(bound):
        # Neither Classic skill can unlock extra mushrooms for a private hunter.
        assert g.run(0x194250, data, 292, 0) == bound
        for skill in (232, 304):
            word = g.get(g.classic + 396) + 988 + 4 * (skill // 32)
            old = g.get(word)
            g.put(word, old | (1 << (skill % 32)))
            assert g.run(0x194250, data, 292, 0) == 1
            assert g.run(0x194250, data, 2054, 0) == (not bound)
            g.put(word, old)

    if g.level:
        check(True)
        g.run(0x27A858, g.actor)
        g.put(g.actor + 5060, g.classic)
    check(False)


def check_items(g):
    level = g.level
    selected = {230, 244, 257, 207, 219 if level == 5 else 220} if level else set()
    if level == 2:
        selected.add(195)
    if level >= 3:
        selected.update((217, 232))
    skills = (25, 178, 195, 206, 207, 217, 219, 220, 227, 228, 230, 232, 244, 257)
    assert {i for i in skills if g.skill(g.eq, i)} == selected
    for actor, n in ((g.actor, level), (g.other, 0)):
        duration = (100, 110, 125, 150)[min(n, 3)]
        g.scalar(0, 100)
        g.run(0x2FD67C, actor)
        assert g.scalar(0) == duration
        g.run(0x2FD530, actor)
        assert g.number(actor + 10456) == duration * 36
        g.write(actor + 5100, "f", 0)
        g.scalar(0, 18000)
        g.run(0x2A3660, actor, 1, int(n >= 3), 0)
        assert g.number(actor + 5100) == duration * 180
        g.write(actor + 5100, "f", 0)
        g.scalar(0, 18000)
        g.run(0x2A3660, actor, 0, 0, 0)
        assert g.number(actor + 5100) == 18000
        g.cpu.reg_write(arm.UC_ARM_REG_R7, actor)
        g.scalar(0, 150 if n >= 3 else 100)
        g.run(0x2FCA80, until=0x2FCA88)
        assert g.scalar(0) == duration
        rate = 100 / (100 - min(n, 3) * 10)
        for action in (0, 1, 2):
            g.write(actor + 5296, "f", 1)
            for _ in range(2):
                g.run(0x2A21D8, actor, action)
                assert isclose(
                    g.number(actor + 5296), rate if action < 2 else 1, rel_tol=1e-6
                )
        g.write(actor + 9478, "H2xH", 1, 0x56)
        g.put(actor + 4, 0)
        g.run(0x2D5A2C, actor, 1)
        assert isclose(g.number(actor + 5296), rate, rel_tol=1e-6)

        row = g.alloc(56)
        for item, minimum in (
            (292, 1),
            (295, 1),
            (293, 2),
            (294, 2),
            (296, 3),
            (297, 3),
            (298, 3),
            (299, 99),
            (2054, 99),
        ):
            assert g.run(0x54EBFC, item, actor) == (n >= minimum), (item, n)
            usable = n >= minimum or item in (295, 297)
            assert g.run(0x2F9238, actor, item, 0) == usable, (item, n)
            g.write(actor + 9504, "H", item)
            g.put(row + 4, item)
            g.put(row + 8, item)
            for pc in (0x19BA80, 0x54EB10, 0x2FB0A0, 0x2FD7C8):
                g.cpu.reg_write(arm.UC_ARM_REG_R5, row)
                g.cpu.reg_write(arm.UC_ARM_REG_R7, row)
                assert g.run(pc, actor, 232, until=pc + 8) == (n >= minimum), (
                    hex(pc),
                    item,
                    n,
                )

        for pc in (0x2D5414, 0x45CEB0, 0x45F608):
            assert g.run(pc, actor, 206, until=pc + 8) == bool(n)
        for i in (16, 18, 20):
            g.scalar(i, 100)
        g.run(0xE4D34, actor, 195, until=0xE4D4C)
        g.run(0xE5934, actor, 195, until=0xE5948)
        assert all(
            isclose(g.scalar(i), 100 + 5 * n, rel_tol=1e-6) for i in (16, 18, 20)
        )


def check_transport(g, enabled):
    # Carry walk/run call the skill through vtable +1500 and add displacement
    # only on success. For landings, observe GU's choice of threshold rows.
    g.put(g.table + 1500, 0x30013C)
    g.stub(0x27E608, lambda *_: 1)
    g.stub(0x27F678, lambda *_: 0)
    g.stub(0x2A83FC, lambda *_: 0)
    g.stub(0x2A60EC, lambda *_: 0)
    movement, rows = [], []
    g.stub(0x28015C, lambda *_: movement.append(g.scalar(0)))

    def value(_, row, *_args):
        rows.append(row)
        g.scalar(0, {18: 10, 19: 20, 20: 30, 21: 40}.get(row, 0))

    g.stub(0x282828, value)
    for actor, active in ((g.actor, enabled), (g.other, False)):
        g.write(actor + 12960, "H", 2)
        g.write(actor + 5088, "f", 1)
        g.put(actor + 4, 0x100)
        movement.clear()
        g.run(0x2C3DE8, actor)
        g.run(0x2C3F0C, actor)
        assert movement == ([1, 2.5] if active else [])
        rows.clear()
        g.write(actor + 9512, "f", 15)
        g.run(0x2C4D50, actor, until=0x2831E0)
        assert rows == ([21, 19] if active else [20, 18])
        assert g.cpu.reg_read(arm.UC_ARM_REG_R2) == (8 if active else 7)


def check_sharing(g):
    # GU handles the whole transaction. Observe only the pouch, notice and
    # recovery endpoints, including the 24/25 boundary of the native roll.
    used, notices, received = [], [], []
    g.callback(864, lambda _, item, count, _flags: used.append((item, count)))
    g.callback(940, lambda _, kind, msg, _arg: notices.append((kind, msg)))
    g.stub(0x2A4804, lambda target, count, *_: received.append((target, count)))
    amount = (0, 10, 10, 20, 20, 30)[g.level]
    radius = (0, 1500, 2500, 2500, 9999, 9999)[g.level]
    for roll, distance, area in ((24, 1, 1), (25, 1501, 1), (124, 2501, 1), (25, 1, 2)):
        used.clear()
        notices.clear()
        received.clear()
        g.put(g.other + 4180, area)
        g.write(g.other + 64, "f", distance)
        g.write(g.actor + 9504, "HH", 9, roll)
        g.run(0x2FAFC4, g.actor)
        free = bool(g.level and roll % 100 < 25)
        assert used == ([] if free else [(9, 0xFFFFFFFF)]), used
        assert notices == ([(1, 92)] if free else []), notices
        expected = [(g.actor, 30)]
        if area == 1 and distance <= radius:
            expected.append((g.other, amount))
        assert received == expected, (received, expected)
    g.put(g.other + 4180, 1)
    g.write(g.other + 64, "f", 4000)
    received.clear()
    g.run(0x2AEEA0, g.other, 10, 50, g.actor)
    g.run(0x2AEEA0, g.actor, 5, 15, g.other)
    assert received == [(g.other, 50), (g.actor, 15)]
    # Blue Mushroom follows the original consumption and sharing code.
    if g.level:
        received.clear()
        g.write(g.other + 64, "f", 1)
        g.write(g.actor + 9504, "HH", 292, 25)
        g.run(0x2FAFC4, g.actor)
        assert received == [(g.actor, 30), (g.other, amount)]
    if g.level >= 3:
        received.clear()
        used.clear()
        g.write(g.actor + 9504, "HH", 298, 25)
        g.run(0x2FAFC4, g.actor)
        assert used == [(298, 0xFFFFFFFF)]
        assert received == [(g.actor, 150)]
    cat = g.alloc(16000)
    g.put(cat, g.table)
    g.put(cat + 13096, g.alloc(1100))
    g.callback(1264, lambda target, count, *_: received.append((target, count)))
    for distance in (1, 1501, 2501):
        g.write(cat + 64, "f", distance)
        received.clear()
        g.run(0x115D8DC, cat, 5, 30 if g.level == 5 else 15, g.actor)
        expected = [(cat, amount or 15)] if not g.level or distance <= radius else []
        assert received == expected, (received, expected)


def check_field(g):
    received = []
    g.callback(868, lambda _, item, kind, count: received.append((item, count)) or 3)
    samples = {
        272: 1,
        302: 2,
        303: 2,
        98: 2,
        99: 99,
        386: 3,
        292: 4,
        271: 1,
        2053: 1,
        2054: 4,
        2105: 99,
        320: 99,
    }
    load_items(g, samples)
    for actor, n in ((g.actor, g.level), (g.other, 0)):
        for mode in (0, 1, 2):
            g.put(actor + 4, 0)
            g.run(0x2D4544, actor, mode, 0, 0)
            assert isclose(g.number(actor + 5296), 1.375 if n else 1.1, rel_tol=1e-6)
        g.write(actor + 9478, "H2xH", 1, 0x4D)
        for item, minimum in samples.items():
            g.run(0x2E04D4, actor, item, 2, 0, 0)
            assert received.pop() == (item, 2 + (n >= minimum)), (item, n)
        g.run(0x2E04D4, actor, 272, 2, 0, 1)
        assert received.pop() == (272, 2)
        for action in (0x4D, 0x51, 0xD1, 0x53, 0xD6, 0x56):
            g.write(actor + 9482, "H", action)
            assert g.run(0x2F4EE0, actor) == bool(n and action != 0x56)
            if action == 0x53:
                g.run(0x2E04D4, actor, 272, 1, 0, 0)
                assert received.pop() == (272, 1)

    manager, node, table, out = (g.alloc(256) for _ in range(4))
    g.put(manager + 92, node)
    g.put(node + 56, table)
    g.stub(0x3F8344, lambda *_: 0)
    for source, mode, icon, item, minimum in (
        (1, 0, 7, 99, 1),
        (2, 0, 8, 99, 1),
        (1, 0, 1, 2054, 2),
        (1, 2, 9, 320, 3),
        (2, 18, 10, 320, 3),
        (1, 0, 1, 2105, 99),
        (1, 0, 1, 292, 99),
        (3, 0, 7, 99, 99),
        (1, 1, 7, 99, 99),
    ):
        g.write(node + 96, "III", source, mode, icon)
        g.write(table, "BBHB", 100, 1, item, 0xFF)
        for initial in (1, 5):
            # A zero depletion roll ends this node even when the maximum is 5.
            g.write(node + 76, "HHH", 7, initial, 1)
            sequence = [g.run(0x31B228, manager, 7, out) for _ in range(3)]
            expected = [1, 2, 0] if g.level >= minimum else [2, 0, 0]
            assert sequence == expected, (g.level, icon, item, sequence, expected)
            assert g.get(node + 78) == 0
    g.write(node + 76, "HHH", 7, 0xFFFF, 1)
    assert g.run(0x31B228, manager, 7, out) == 1
    assert g.half(node + 78) == 0xFFFF


def check_projectiles(g):
    shell, desc, hit = g.alloc(6000), g.alloc(128), g.alloc(512)
    monster, status = g.alloc(52000), g.alloc(25000)
    g.put(monster + 5160, status)
    g.put(shell + 4972, desc)
    for owner, n in ((g.actor, g.level), (g.other, 0)):
        for pc in (0x45FE9C, 0x460348, 0x460B7C):
            g.cpu.reg_write(arm.UC_ARM_REG_R4, shell)
            g.put(shell + 5088, 100)
            assert g.run(pc, owner, 178, until=pc + 8) == 0
            assert g.get(shell + 5088) == 100 + 10 * min(n, 3)
        g.write(desc + 4, "III", 20, 12, owner)
        g.cpu.reg_write(arm.UC_ARM_REG_R4, shell)
        assert g.run(0x47D0A4, owner, 25, until=0x47D0AC) == bool(n)
        g.put(desc + 8, 2)
        assert g.run(0x47D0A4, owner, 25, until=0x47D0AC) == 0
        assert g.run(0x45F64C, shell) == bool(n)
        g.put(owner + 13000, shell)
        g.write(shell + 5610, "B", 1)
        assert g.run(0x45F5F8, shell) == bool(n)
        g.cpu.reg_write(arm.UC_ARM_REG_R9, shell)
        g.run(0x47D730, 17, 1, until=0x47D738)
        assert g.scalar(0) == (2600 if n else 2000)
        assert g.cpu.reg_read(arm.UC_ARM_REG_R3) == 54
        assert g.cpu.reg_read(arm.UC_ARM_REG_R0) == 17
        g.write(hit + 12, "II", shell, 2)
        for pc in (0x171918, 0x172FCC, 0x177400):
            for kind, immune in ((1, 0), (1, 0), (2, 0), (1, 4)):
                g.put(desc + 8, kind)
                g.write(monster + 5609, "B", immune)
                g.cpu.reg_write(arm.UC_ARM_REG_R6, hit)
                reg = arm.UC_ARM_REG_R9 if pc == 0x177400 else arm.UC_ARM_REG_R4
                g.cpu.reg_write(reg, monster)
                g.run(pc, 0, 0xC0908, until=pc + 8)
                assert g.number(status + 452) == (
                    54000 if kind == 1 and n and not immune else 36000
                )


def check_perception(g):
    monster, status = g.alloc(52000), g.alloc(25000)
    g.put(monster + 5160, status)
    g.write(monster + 28, "f", 7)
    g.put(monster + 4180, 1)
    g.put(monster + 29728, 1)
    # Real C3144 hunter loop with two visible targets. A negative bone
    # reference chooses the body position and flag 0x80 forces visibility.
    g.put(0x1851FE0, g.alloc(11000))
    data, sight, retention = g.alloc(256), g.alloc(32), g.alloc(4)
    g.put(monster + 30184, data)
    g.put(monster + 30188, data)
    g.put(data + 120, sight)
    g.put(data + 140, retention)
    g.write(data + 199, "B", 1)
    g.put(sight, 0xFFFFFFFF)
    g.put(retention, 120)
    g.write(status + 425, "B", 0x80)
    g.write(status + 586, "B", 1)
    g.write(g.other + 4177, "B", 1)
    g.callback(136, lambda *_: 1)
    g.put(monster + 46576, 0x1006)
    chance = (0, 30, 60, 100)[min(g.level, 3)]
    for seed in (0, 29, 30, 59, 60, 99):
        g.write(monster + 29672, "H", seed)
        for lost, before, ai in ((0, 0, 1), (1, 0, 1), (0, 1, 1), (0, 0, 0)):
            g.put(monster + 29728, ai)
            g.write(status + 880, "II", 100 - lost, 100)
            g.write(status + 589, "B", before)
            g.run(0xC3144, monster)
            hidden = ai and not lost and not before and seed < chance
            mask = 2 if hidden else 3
            assert g.half(status + 588) == mask * 0x101, (seed, lost, before, ai)
            assert g.number(status + 712) == (0 if hidden else 120)
            assert g.number(status + 716) == 120

    for kind, visible, ai in ((57, 0, 1), (57, 1, 1), (0x1006, 0, 1), (57, 0, 0)):
        g.put(monster + 46576, kind)
        g.put(monster + 29728, ai)
        g.write(status + 588, "BB", visible, 3)
        g.write(status + 712, "ff", 100, 100)
        g.run(0xC9604, monster)
        cut = 10 * min(g.level, 3) if kind == 57 and not visible and ai else 0
        assert isclose(g.number(status + 712), 100 - 700 / (100 - cut), rel_tol=1e-6)
        assert g.number(status + 716) == 93
        g.write(status + 712, "f", 3)
        g.run(0xC9604, monster)
        assert g.half(status + 589) == 2


def check_insects(g):
    monster, status, args = g.alloc(52000), g.alloc(25000), g.alloc(4)
    g.put(monster + 5160, status)
    g.put(monster + 29728, 1)
    for kind, selector in (
        (5, 0x10D4B10),
        (6, 0x10D6844),
        (26, 0x10F4D88),
        (27, 0x10F8E60),
    ):
        g.put(monster + 46576, 0x1000 | kind)
        for seed, minimum in ((1, 1), (30001, 2), (65535, 3)):
            g.write(monster + 29672, "H", seed)
            for group, action, owner in (
                (11, 0, 0),
                (11, 1, 0),
                (11, 0, 1),
                (11, 0, 255),
                (10, 0, 0),
                (11, 19, 0),
            ):
                g.write(args, "BB", group, action)
                g.write(status + 1252, "B", owner)
                g.cpu.reg_write(arm.UC_ARM_REG_R9, monster)
                g.run(0x764B4, 0, args, args + 1, selector, until=0x764BC)
                intact = (
                    group == 11
                    and action <= 1
                    and owner == 0
                    and g.level >= minimum
                    and (kind != 27 or action == 0)
                )
                assert g.half(args) == group + 256 * (action + 19 * intact), (
                    kind,
                    seed,
                    owner,
                )
        if kind != 27:
            # Native success remains intact for any owner, even with no skill.
            g.write(monster + 29672, "H", 0)
            g.write(status + 1252, "B", 1)
            g.write(args, "BB", 11, 1)
            g.cpu.reg_write(arm.UC_ARM_REG_R9, monster)
            g.run(0x764B4, 0, args, args + 1, selector, until=0x764BC)
            assert g.half(args) == 11 + 256 * 20


def verify(image):
    native = Hunt(image, 0, ["sdk", "plugin"], native_only=True)
    assert all(native.skill(native.eq, i) for i in (195, 207, 217, 219, 230, 244, 257))
    check_transport(native, True)
    native.scalar(0, 100)
    native.run(0x2FD67C, native.actor)
    assert native.scalar(0) == 150
    print("utility native-only loadout passed")
    cases = [(n, ["sdk", "plugin"] if n % 2 else ["plugin", "sdk"]) for n in range(6)]
    for level, order in [*cases, (0, ["sdk"])]:
        g = Hunt(image, level, order)
        check_pouch(g)
        check_items(g)
        check_transport(g, bool(level))
        check_sharing(g)
        check_field(g)
        check_projectiles(g)
        check_perception(g)
        check_insects(g)
        check_pouch_release(g)
        print("utility", level, order, "passed")


if __name__ == "__main__":
    verify((ROOT / "research/mhgu/main.elf").read_bytes())
