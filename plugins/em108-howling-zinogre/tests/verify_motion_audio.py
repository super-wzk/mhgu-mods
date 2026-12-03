"""Compare em108's generated motion cues to the Vita dispatcher and its frame gate."""
import argparse
import ast
import re
import struct
import sys
from pathlib import Path

from unicorn import UC_HOOK_CODE, arm_const as arm

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools/mhfz-monster-port"))
from trace_actions import machine


def verify(dat, bindings):
    timeline = bindings.split("pub fn motion_sounds(", 1)[1]
    expected = {
        int(clip): ast.literal_eval(rows.replace("true", "True").replace("false", "False"))
        for clip, rows in re.findall(r"^ +(\d+) => &(\[.*\]),$", timeline, re.M)
    }
    cpu = machine((ROOT / "mhfz/eboot.bin.elf").read_bytes())
    cpu.mem_map(0x1000000, 0x50000)
    actor, header, species, clips, data = (0x1001000, 0x1003000, 0x1004000, 0x1005000, 0x1006000)
    stack, stop = 0x1047000, 0x1048000
    write = cpu.mem_write
    reg = cpu.reg_read

    def put(address, value):
        write(address, struct.pack("<I", value))

    put(0x82BB48C0, header)
    put(header + 0x900, species)
    put(species + 146 * 4, clips)
    write(actor + 3, bytes([146]))
    write(actor + 16, bytes([1]))
    put(0x82C3B320, 0x1040000)
    put(actor + 2848, 0x3F800000)
    directory = struct.unpack_from("<I", dat, 0x8FC)[0]
    source = struct.unpack_from("<I", dat, directory + 4 * 146)[0]
    for clip in range(200):
        offset, count = struct.unpack_from("<II", dat, source + 8 * clip)
        write(clips + 8 * clip, struct.pack("<II", data if count else 0, count))
        if count:
            write(data, dat[offset:offset + count * 16])
            data += count * 16

    heard = []
    joint = 0
    def observe(_, pc, *__):
        nonlocal joint
        result = 0
        if pc in (0x81733142, 0x8183B51C):
            result = 1
        elif pc == 0x816A141A:
            result = 6
        elif pc == 0x8168CAEE:
            joint = reg(arm.UC_ARM_REG_R1)
        elif pc == 0x816A1844:
            frame, cue, bone = (reg(r) for r in (arm.UC_ARM_REG_R1, arm.UC_ARM_REG_R2, arm.UC_ARM_REG_R3))
            heard.append((frame, False, cue, bone))
        elif pc == 0x818DCBC2:
            assert (reg(arm.UC_ARM_REG_R0), reg(arm.UC_ARM_REG_R2)) == (6, 243)
            frame = struct.unpack("<H", cpu.mem_read(reg(arm.UC_ARM_REG_SP) + 0x270, 2))[0]
            heard.append((frame, True, reg(arm.UC_ARM_REG_R1), joint))
        cpu.reg_write(arm.UC_ARM_REG_R0, result)
        cpu.reg_write(arm.UC_ARM_REG_PC, reg(arm.UC_ARM_REG_LR))

    for pc in (0x8183B51C, 0x816A141A, 0x8168CAEE, 0x816A1844, 0x818DCBC2):
        cpu.hook_add(UC_HOOK_CODE, observe, begin=pc, end=pc)

    def dispatch(clip):
        heard.clear()
        write(actor + 812, struct.pack("<H", 1000 + clip))
        for register, value in ((arm.UC_ARM_REG_R0, actor), (arm.UC_ARM_REG_R1, 0),
                                (arm.UC_ARM_REG_SP, stack), (arm.UC_ARM_REG_LR, stop | 1)):
            cpu.reg_write(register, value)
        cpu.emu_start(0x81D93B1D, stop, count=750000)
        assert reg(arm.UC_ARM_REG_PC) == stop
        return sorted(heard, key=lambda event: event[0])

    # Admit all events once to compare the bank, cue and bone of every row.
    gate = cpu.hook_add(UC_HOOK_CODE, observe, begin=0x81733142, end=0x81733142)
    for clip in range(200):
        assert dispatch(clip) == expected.get(clip, []), clip
    cpu.hook_del(gate)
    for clip, start, end in ((195, 20, 124), (8, 0, 48), (151, 0, 240), (177, 0, 518)):
        for frame in range(start, end, 2):
            write(actor + 476, struct.pack("<4f", frame, 2, 0, 1000))
            assert dispatch(clip) == [e for e in expected[clip] if frame <= e[0] < frame + 2], (clip, frame)
    print(f"Vita matched {sum(map(len, expected.values()))} motion sounds across {len(expected)} clips")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("decoded_mhfdat", type=Path)
    parser.add_argument("bindings", type=Path, help="bindings.rs from the same monster build")
    args = parser.parse_args()
    verify(args.decoded_mhfdat.read_bytes(), args.bindings.read_text())
