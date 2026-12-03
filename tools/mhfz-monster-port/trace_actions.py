"""Resolve FZ action requests with the Vita handlers in a bounded offline actor fixture."""

import argparse
import struct
import sys
from pathlib import Path

from unicorn import (
    UC_ARCH_ARM,
    UC_HOOK_CODE,
    UC_MODE_ARM,
    Uc,
    UcError,
)
from unicorn import (
    arm_const as arm,
)


def machine(elf):
    cpu = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    cpu.ctl_set_cpu_model(arm.UC_CPU_ARM_MAX)
    ph = struct.unpack_from("<I", elf, 28)[0]
    stride, count = struct.unpack_from("<HH", elf, 42)
    for i in range(count):
        kind, off, addr, _, size, memory, *_ = struct.unpack_from(
            "<8I", elf, ph + i * stride
        )
        if kind == 1:
            cpu.mem_map(addr, (memory + 4095) & ~4095)
            cpu.mem_write(addr, elf[off : off + size])
    cpu.reg_write(
        arm.UC_ARM_REG_C1_C0_2, cpu.reg_read(arm.UC_ARM_REG_C1_C0_2) | 0xF00000
    )
    cpu.reg_write(arm.UC_ARM_REG_FPEXC, 0x40000000)
    return cpu


def trace(elf, emd, args, group, slot, yaw=0):
    cpu = machine(elf)
    base = 0x1000000
    actor, obj, stack, stop = (
        base + 4096,
        base + 0x32000,
        base + 0x60000,
        base + 0x68000,
    )
    cpu.mem_map(base, 0x90000)

    def put(addr, value):
        cpu.mem_write(addr, struct.pack("<I", value))

    def word(addr):
        return struct.unpack("<I", cpu.mem_read(addr, 4))[0]

    for offset, value in [(0, args.vtable), (4, actor), (48, actor), (52, actor + 5)]:
        put(obj + offset, value)
    put(actor + 3452, obj)
    cpu.mem_write(actor + 3, bytes([args.species]))
    cpu.mem_write(actor + 16, b"\x01")
    cpu.mem_write(actor + 20, bytes([slot, group]))
    cpu.mem_write(actor + 834, struct.pack("<H", 1))
    # 81699568 chooses zero displacement for a negative motion layer. The
    # offline scene has no animated world transform.
    put(actor + 516, 0xFFFFFFFF)
    for field in args.actor_byte:
        offset, value = map(int, field.split("="))
        if not 0 <= offset < 4096:
            raise ValueError(f"initial field outside traced actor: {offset}")
        cpu.mem_write(actor + offset, bytes([value]))
    put(actor + 164, yaw)
    clips = []
    frame_gate = None

    def hook(address, fn):
        cpu.hook_add(UC_HOOK_CODE, lambda *_: fn(), begin=address, end=address)

    def ret(value):
        cpu.reg_write(arm.UC_ARM_REG_R0, value)
        cpu.reg_write(arm.UC_ARM_REG_PC, cpu.reg_read(arm.UC_ARM_REG_LR))

    # Call before each actor's tick. No game scheduler or render object is present.
    def run(address):
        cpu.reg_write(arm.UC_ARM_REG_R0, obj)
        cpu.reg_write(arm.UC_ARM_REG_SP, stack)
        cpu.reg_write(arm.UC_ARM_REG_LR, stop | 1)
        cpu.emu_start(address | 1, stop, count=8000)

    # Resolve motions through the profile's source species table. Vita 81695980
    # addresses 12-byte records; 817315F8 selects the PAC clip on channel 0.
    motion_table = args.motion_table
    put(0x82C3B324, base + 0x38000)
    put(base + 0x38000 + 80, base + 0x3A000)
    put(0x82C3B320, base + 0x40000)

    # 818960BA reads root[10][difficulty] + 90 * row from the relocated EMD.
    data = 0x5000000
    cpu.mem_map(data, (len(emd) + 4095) & ~4095)
    cpu.mem_write(data, emd)
    header = base + 0x3C000
    put(0x82BB48DC, header)

    def pointer(offset):
        relative = struct.unpack_from("<I", emd, offset)[0]
        if not 0 < relative < len(emd):
            raise ValueError(f"bad EMD pointer {relative:#x} at {offset:#x}")
        return data + relative

    put(header, pointer(0))
    put(header + 40, base + 0x3D000)
    table = pointer(40) - data
    for difficulty in range(5):
        put(base + 0x3D000 + 4 * difficulty, pointer(table + 4 * difficulty))

    # 8189604A -> EMD root[3], 192-byte species descriptors. Relocate only
    # the descriptor read by the retail 81D935DC parameter lookup.
    descriptors = pointer(12)
    descriptor = descriptors - data + args.species * 192
    put(header + 12, descriptors)
    if struct.unpack_from("<I", emd, descriptor + 176)[0]:
        put(data + descriptor + 176, pointer(descriptor + 176))

    def capture():
        nonlocal frame_gate
        row = cpu.reg_read(arm.UC_ARM_REG_R1)
        rec = bytes(cpu.mem_read(motion_table + row * 12, 12))
        if rec[1] not in (0, 255, 0x10, 0x11):
            raise ValueError(f"unhandled channel mask {rec[1]} at row {row}")
        start = cpu.reg_read(arm.UC_ARM_REG_R3) or struct.unpack_from("<H", rec, 4)[0]
        cpu.mem_write(actor + 812, struct.pack("<H", 1000 + rec[0]))
        requested = cpu.reg_read(arm.UC_ARM_REG_R2)
        incoming = requested or int.from_bytes(rec[6:7], "little", signed=True)
        outgoing = int.from_bytes(rec[7:8], "little", signed=True)
        if not (0 <= incoming <= 127 and 0 <= outgoing <= 127):
            raise ValueError(f"unsupported signed motion transition at row {row}")
        if frame_gate is not None:
            if not clips or clips[-1][1] >= frame_gate:
                raise ValueError(
                    f"invalid continuation at {frame_gate} after {clips[-1:]}"
                )
            clips[-1] = (*clips[-1][:4], frame_gate)
        frame_gate = None
        clips.append((rec[0], start, incoming, outgoing, 0))
        ret(1)

    ended = False

    def finish():
        nonlocal ended
        ended = True
        cpu.emu_stop()

    hook(0x81695980, capture)
    hook(word(args.vtable + 2664) & ~1, finish)
    # A quest fixture supplies one source species/variant pair to the retail predicates.
    hook(
        0x816B0A9E,
        lambda: ret(
            int(
                (cpu.reg_read(arm.UC_ARM_REG_R0), cpu.reg_read(arm.UC_ARM_REG_R1))
                == (args.species, args.variant)
            )
        ),
    )

    def pass_frame_gate():
        nonlocal frame_gate
        # 8173331C tests primary motion time >= s0. Preserve the gate if the
        # successful branch requests another motion in this handler tick.
        (frame,) = struct.unpack(
            "<f", struct.pack("<I", cpu.reg_read(arm.UC_ARM_REG_S0))
        )
        if cpu.reg_read(arm.UC_ARM_REG_R1) != 0 or not frame.is_integer() or frame <= 0:
            raise ValueError(f"unsupported Vita motion threshold {frame}")
        frame_gate = int(frame)
        ret(1)

    def pass_motion_end():
        nonlocal frame_gate
        frame_gate = None
        ret(1)

    hook(0x81D96FA0, pass_motion_end)
    hook(0x8173331C, pass_frame_gate)
    reason = "tick limit"
    seen = set()
    for tick in range(32):
        frame_gate = None
        phase = (bytes(cpu.mem_read(obj, 256)), bytes(cpu.mem_read(actor, 4096)))
        if phase in seen:
            reason = "repeating actor state"
            break
        seen.add(phase)
        try:
            run(0x81D96FD4)
        except UcError as error:
            reason = f"{error} at {cpu.reg_read(arm.UC_ARM_REG_PC):08x}"
            break
        if ended:
            reason = "end"
            break
        if cpu.reg_read(arm.UC_ARM_REG_PC) != stop:
            reason = "instruction limit"
            break
    if not clips:
        raise ValueError(f"no motion for {group}:{slot} ({reason})")
    if reason != "end" and not args.allow_partial:
        raise ValueError(f"unresolved {group}:{slot}: {reason}")
    return clips, reason


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("elf", type=Path)
    for field in ("species", "variant", "vtable", "motion_table"):
        p.add_argument(field, type=int)
    p.add_argument("actions", nargs="+")
    p.add_argument("--allow-partial", action="store_true")
    p.add_argument("--actor-byte", action="append", default=[])
    p.add_argument("--directional", action="append", default=[])
    args = p.parse_args()
    elf = args.elf.read_bytes()
    emd = sys.stdin.buffer.read()
    for action in args.actions:
        group, slot = map(int, action.split(":"))
        clips, reason = trace(elf, emd, args, group, slot)
        print(action, *(":".join(map(str, motion)) for motion in clips))
        print(f"FZ {action}: {clips} ({reason})", file=sys.stderr)
        if action in args.directional:
            # The fixture has a fixed bearing of -0x4000. Turn the actor half
            # a revolution so the same native request sees the opposite side.
            other, reason = trace(elf, emd, args, group, slot, 0x8000)
            print("right/" + action, *(":".join(map(str, m)) for m in other))
            print(f"FZ {action} opposite side: {other} ({reason})", file=sys.stderr)


if __name__ == "__main__":
    main()
