"""Observe the native camera request and the pad wave loaded by weapon actions."""
import math
import os
import struct
import zlib
from functools import lru_cache
from pathlib import Path

from unicorn import UC_HOOK_CODE, arm_const as arm


@lru_cache(None)
def camera_rows():
    from verify_style import quest_entries
    arc = Path(os.environ["MHGU_ROMFS"]) / "nativeNX/loc/arc/resident.arc"
    fup = next(zlib.decompress(raw) for name, _, raw in quest_entries(arc)
               if name == b"camera\\param\\commoncamera")
    assert fup[:4] == b"FUP\0" and struct.unpack_from("<I", fup, 16)[0] == 30
    return fup[20:]


def load_pad_bank(g, name):
    name = g.string(name).replace("\\", "/")
    namespace = name.split("/")[-2]
    plugin = {"frontier_gs": "great-sword-extreme", "frontier_ls": "long-sword-extreme",
              "frontier_db": "dual-blades-extreme", "frontier_sa": "switch-axe-extreme",
              "frontier_sns": "sword-shield-extreme",
              "frontier_gl": "gunlance-extreme"}[namespace]
    nx = Path(__file__).resolve().parents[2] / plugin / "dist" / plugin / "romfs/nativeNX"
    return pad_resource(g, (nx / (name + ".vib")).read_bytes())


def pad_resource(g, vib):
    sig, version, size, fps, count = struct.unpack_from("<4sIIHH", vib)
    assert (sig, version, size) == (b"VIB\0", 0x20160307, len(vib) - 16)
    resource, data = g.alloc(120), g.alloc(size)
    g.cpu.mem_write(data, vib[16:])
    g.put(resource + 80, 1)
    g.put(resource + 100, data)
    g.cpu.mem_write(resource + 104, struct.pack("<IfI", size, fps, count))
    return resource


class Feedback:
    def __init__(self, g, actor):
        self.g = g
        self.actor = actor
        self.requests = []
        self.waves = []
        self.plays = []
        self.motors = []
        self.saved = {addr: g.get(addr) for addr in (0x184D750, 0x1896F5C, 0x2126888, 0x2126F74, actor + 5068)}
        self.manager, self.camera, self.audio, pad = (g.alloc(n) for n in (128, 560, 7240, 27520))
        self.traps = []
        g.put(0x184D750, self.manager)
        g.put(self.manager + 84, self.camera)
        self.set_eye_distance(0)
        g.put(0x1896F5C, self.audio)
        g.put(0x2126888, pad)
        g.put(actor + 5068, self.saved[actor + 5068] | 1)
        self.enable(True)

        # Run GU 2A063C -> 19148 -> 1CE9C. Supply the native resource rows
        # and the camera class as if the scene's resource loader had run.
        vt, dti, param, row_vt, type_fn, row_fn = (g.alloc(n) for n in (96, 24, 16, 88, 4, 4))
        rows = camera_rows()
        data = g.alloc(len(rows))
        g.cpu.mem_write(data, rows)
        g.put(self.camera, vt)
        g.put(vt + 20, type_fn)
        g.put(dti + 4, g.get(0x184D7C4))
        g.stub(type_fn, lambda *_: dti)
        g.put(self.camera + 144, param)
        g.put(param, row_vt)
        g.put(row_vt + 84, row_fn)
        g.stub(row_fn, lambda _, kind, *__: data + kind * 12)
        self.traps.extend((type_fn, row_fn))
        scene_global = g.get(0x53A03C + g.get(0x53A050))
        self.saved[scene_global] = g.get(scene_global)
        self.scene = g.alloc(128)
        g.put(self.scene + 28, 5)  # Quest scenes read the displayed area at +73, not +77.
        g.put(scene_global, self.scene)
        self.follow_area()

        def request(cpu, *_):
            self.requests.append(tuple(cpu.reg_read(r) for r in
                (arm.UC_ARM_REG_R3, arm.UC_ARM_REG_R1, arm.UC_ARM_REG_R2)))
        self.observers = [g.cpu.hook_add(UC_HOOK_CODE, request, begin=0x1CE9C, end=0x1CE9C)]

        self.pad = pad
        self.vibration = g.alloc(2432)
        g.put(0x2126F74, self.vibration)
        self.clock = 1
        timer, vt = g.alloc(4), g.alloc(56)
        g.put(self.vibration, vt)
        g.put(vt + 52, timer)
        def now(*_):
            g.cpu.reg_write(arm.UC_ARM_REG_R1, 0)
            return self.clock
        g.stub(timer, now)
        self.traps.append(timer)
        g.put(self.vibration + 1680, self.clock)
        g.put(self.vibration + 1692, 0x3f800000)
        g.cpu.mem_write(self.vibration + 124, b"\1")
        self.engine = g.alloc(128)
        g.put(self.engine + 56, 0x476a6000)  # 60000 clock units per second.
        g.put(self.engine + 96, 1)

        def observe(address, fn):
            def observer(cpu, *_):
                fn(*(cpu.reg_read(reg) for reg in (arm.UC_ARM_REG_R0, arm.UC_ARM_REG_R1,
                                                    arm.UC_ARM_REG_R2, arm.UC_ARM_REG_R3)))
            self.observers.append(g.cpu.hook_add(UC_HOOK_CODE, observer, begin=address, end=address))

        def submit(manager, slot, priority, targets):
            resource = g.get(g.cpu.reg_read(arm.UC_ARM_REG_SP))
            assert manager == self.vibration and g.get(targets + 4) == 1
            assert g.get(resource + 112) == 3
            data = g.get(resource + 100)
            row = g.get(data + slot * 16)
            assert row & 255 == 2
            wave = data + (row >> 8) + 24
            length, = struct.unpack("<I", g.cpu.mem_read(wave + 8, 4))
            samples = list(struct.iter_unpack("4B", g.cpu.mem_read(wave + 12, length)))
            gain = (.25, .375, .375)[slot]
            ticks = (10, 10, 15)[slot]
            peak = int(65535 * gain)
            assert len(samples) == (ticks * 200 + 29) // 30
            for i, (low, lf, high, hf) in enumerate(samples):
                level = peak - (peak // (ticks * 2)) * (i * 60 // 200)
                assert low == high and abs(low / 255 - level / 65535) <= .5 / 255
                assert (lf, hf) == (0x8a, 0xaa)
            self.waves.append((len(samples), gain))
            self.plays.append((manager, slot))
        observe(0xC0AB50, submit)
        g.put(pad + 26232, 3)
        g.cpu.mem_write(pad + 72, b"\2")
        pad_vt, clear = g.alloc(20), g.alloc(4)
        for offset in (2352, 2564):
            g.put(pad + offset, pad_vt)
        g.put(pad_vt + 16, clear)
        self.active = set()

        def load_device(player, wave, size, _):
            assert player in (pad + 2392, pad + 2604)
            assert struct.unpack("<3I", g.cpu.mem_read(wave, 12)) == (4, 200 << 16 | 3, size - 12)

        def play_device(player, *_):
            self.active.add(player)
            self.motors.append(player - pad)

        for address, callback in ((clear, lambda obj, *_: self.active.discard(obj + 40)),
                                  (0x13F0CA0, lambda *_: 0), (0x13F0CE8, load_device),
                                  (0x13F0CF4, lambda *_: 0), (0x13F0D00, lambda p, *_: int(p in self.active)),
                                  (0x13F0D0C, play_device)):
            assert address not in g.traps
            g.stub(address, callback)
            self.traps.append(address)
        for address in (0x887648, 0x887660):
            if address not in g.traps:
                g.stub(address, lambda *_: 0)
                self.traps.append(address)

    def update_pad(self, elapsed=1000):
        g = self.g
        old_engine = g.get(0x2126764)
        self.clock += elapsed
        g.put(0x2126764, self.engine)
        try:
            g.run(0xC0940C, self.vibration)
            g.run(0xBAB460, self.pad, self.pad + 64, 0)
        finally:
            g.put(0x2126764, old_engine)

    def check_pad_lifetime(self, samples, fps):
        # One manager publication per game frame. The GU update must hold the
        # selected wave across frames without restarting either hardware player.
        elapsed = 60000 // fps
        self.motors.clear()
        for _ in range((samples * fps + 199) // 200):
            self.update_pad(elapsed)
            assert self.motors == [2392, 2604] and len(self.active) == 2
        for _ in range(3):
            self.update_pad(elapsed)
        assert not self.active and self.motors == [2392, 2604]

    def follow_area(self):
        self.g.cpu.mem_write(self.scene + 73, bytes(self.g.cpu.mem_read(self.actor + 4180, 1)))

    def enable(self, value):
        self.g.cpu.mem_write(self.audio + 7200, bytes([value]))

    def duration(self):
        return struct.unpack("<2f", self.g.cpu.mem_read(self.camera + 472, 8))

    def set_eye_distance(self, distance):
        x, y, z = struct.unpack("<3f", self.g.cpu.mem_read(self.actor + 64, 12))
        self.g.cpu.mem_write(self.camera + 64, struct.pack("<3f", x, y, z + distance))

    def check_camera_peak(self, frames, expected):
        g = self.g
        if 0x13EFDE8 not in g.traps:
            def sine(*_):
                reg = arm.UC_ARM_REG_S0
                angle, = struct.unpack("<f", struct.pack("<I", g.cpu.reg_read(reg)))
                g.cpu.reg_write(reg, int.from_bytes(struct.pack("<f", math.sin(angle)), "little"))
            g.stub(0x13EFDE8, sine)
            self.traps.append(0x13EFDE8)
        g.cpu.mem_write(self.camera + 28, struct.pack("<f", 1.))
        peak = 0.
        for _ in range(frames):
            g.run(0x1D1AC, self.camera, self.camera + 432)
            x, y = struct.unpack("<2f", g.cpu.mem_read(self.camera + 464, 8))
            assert x == 0., x
            peak = max(peak, abs(y))
        assert abs(peak - expected) < .012 * expected, (
            peak, expected, struct.unpack("<3f", g.cpu.mem_read(self.camera + 64, 12)),
            struct.unpack("<3f", g.cpu.mem_read(self.camera + 448, 12)))
        assert self.duration()[0] == 0 and y == 0.

    def close(self):
        for handle in self.observers:
            self.g.cpu.hook_del(handle)
        for address in self.traps:
            self.g.cpu.hook_del(self.g.traps.pop(address))
        for addr, value in self.saved.items():
            self.g.put(addr, value)
