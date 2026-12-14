"""Migrate validated EMC conditions to CommonLarge variables."""
import hashlib
import struct

# Selector, else and end offsets in the source EMC.
CONDITIONS = (
    (0x65d2, 0x65de, 0x65e6),
    (0x65a2, 0x65ab, 0x65b0),
    (0x60a2, 0x60ab, 0x60ad),
    (0x4db0, 0x4dbb, 0x4dbd),
    (0x4b41, 0x4b4c, 0x4b4e),
    (0x4b10, 0x4b19, 0x4b1e),
    (0x4ad4, 0x4add, 0x4adf),
    (0x47d0, 0x47d9, 0x47db),
    (0x45f0, 0x45f9, 0x45fb),
    (0x4250, 0x4259, 0x425b),
)

MEMBERS = {
    (r'enemy\cmd_tbl\em032_02_cmdtbl', 0x3aabba02): (
        '6bb50c09ef13e9737bc265df2ef71a2d6102e8cbb9fae1f7e3a532e6b5dee2c0',
        'a3bb993d0bccc3aa61150ddf8498d689c78c284974129cdd526f4257ef742217'),
    (r'effect\psl\enemy\em032\em032_02\mot\em032_02_2', 0x254309c9): (
        'ee3afbf49ddb864586820dceb9387acae37ccfc87d7ba7897cfdb438e14074b8',
        '733aaf718e397bcb29cf566083c493d89b60666542aa0bba6bee12b0b705ee7a'),
}


def adapt(rows):
    result = []
    seen = set()
    for name, kind, data in rows:
        key = (name, kind)
        if key in MEMBERS:
            source, final = MEMBERS[key]
            if key in seen or hashlib.sha256(data).hexdigest() != source:
                raise ValueError('Unexpected CommonLarge input: ' + name)
            seen.add(key)
            if kind == 0x3aabba02:
                data = commands(data)
            else:
                # Keep 111 claw events in GU. Only the seven non-claw events
                # in Steam.inc are posted manually by the controller.
                buf = bytearray(data)
                for offset, bit in ((1356, 0), (1788, 0), (3436, 0), (8956, 0),
                                    (9356, 0), (9756, 1), (9772, 0)):
                    buf[offset] &= ~(1 << bit)
                data = bytes(buf)
            if hashlib.sha256(data).hexdigest() != final:
                raise ValueError('Unexpected CommonLarge output: ' + name)
        result.append((name, kind, data))
    if seen != MEMBERS.keys():
        raise ValueError('Missing CommonLarge members')
    return result


def commands(data):
    out = bytearray(data)
    for start, other, end in CONDITIONS:
        yes, no = data[start+6:other], data[other+2:end]
        variable, values = {0: (0, [1-data[start+5]]), 3: (1, [1]), 6: (1, [2])}[data[start+2]]
        code = bytes([91, 0, variable])
        for v in values:
            code += bytes([91, 1, v]) + yes
        code += bytes([91, 2]) + no + bytes([91, 255])
        out[start:end+2] = code
    return bytes(out)
