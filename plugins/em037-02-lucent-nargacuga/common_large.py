"""Migrate validated EMC conditions to CommonLarge variables."""
import hashlib
import struct

# Selector, else and end offsets in the source EMC.
CONDITIONS = (
    (0x5ef0, 0x5f09, 0x5f61),
    (0x5cd0, 0x5ce6, 0x5cee),
    (0x54c0, 0x54d6, 0x5508),
    (0x5480, 0x5496, 0x549b),
    (0x5150, 0x5159, 0x515e),
    (0x5130, 0x5139, 0x513e),
    (0x5110, 0x5116, 0x511b),
    (0x50f0, 0x50f6, 0x50fb),
    (0x50d0, 0x50e6, 0x50eb),
    (0x4380, 0x4396, 0x43cb),
    (0x4330, 0x4346, 0x434e),
    (0x4050, 0x4066, 0x406e),
    (0x3fa0, 0x3fb6, 0x4044),
    (0x3dc0, 0x3dd6, 0x3de7),
)

MEMBERS = {
    (r'enemy\cmd_tbl\em037_02_cmdtbl', 0x3aabba02): (
        '9e8445b0bbb30bc851305d59018173ffb6bf0330d989dadacb104bf7e7c969ee',
        'd5396696d4045708c4664d71d17d8e0b950de9c1a773f8ac737e01160253ce52'),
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
            if hashlib.sha256(data).hexdigest() != final:
                raise ValueError('Unexpected CommonLarge output: ' + name)
        result.append((name, kind, data))
    if seen != MEMBERS.keys():
        raise ValueError('Missing CommonLarge members')
    return result


def commands(data):
    # Macro 188 consumes the per-instance timer.
    data = data[:0x5f0b] + bytes.fromhex('5a0001') + data[0x5f0e:]
    scripts = {}
    for group in range(21):
        count, table = struct.unpack_from('<II', data, 16 + 16*group)
        for i in range(count):
            line = table + 16*i
            size, pos = struct.unpack_from('<II', data, line)
            scripts[line] = (pos, size)
    edits = {}
    for start, other, end in CONDITIONS:
        yes, no = data[start+6:other], data[other+2:end]
        selector = data[start+2]
        if selector == 2:
            variable, values = 0, [0]
            yes, no = no, yes
        else:
            variable, values = 1, ([1, 3] if selector == 0 else [2, 3])
        code = bytes([91, 0, variable])
        for v in values:
            code += bytes([91, 1, v]) + yes
        code += bytes([91, 2]) + no + bytes([91, 255])
        (base, size), = [(p, n) for p, n in scripts.values() if p <= start and end+2 <= p+n]
        body = edits.setdefault(base, bytearray(data[base:base+size]))
        body[start-base:end+2-base] = code

    # Relocate aligned scripts and the tables following expanded conditions.
    def align(n):
        return (n + 15) & ~15

    cuts = [(p, align(p+n), edits[p]) for p, n in sorted(scripts.values()) if p in edits]

    def relocated(pos):
        return pos + sum(align(len(body)) - (stop-start) for start, stop, body in cuts if stop <= pos)

    out = bytearray()
    last = 0
    for start, stop, body in cuts:
        out.extend(data[last:start])
        out.extend(body)
        out.extend(bytes(align(len(out))-len(out)))
        last = stop
    out.extend(data[last:])
    for group in range(21):
        line = 20 + 16*group
        table, = struct.unpack_from('<I', data, line)
        struct.pack_into('<I', out, line, relocated(table))
    for line, (pos, size) in scripts.items():
        length = len(edits[pos]) if pos in edits else size
        struct.pack_into('<II', out, relocated(line), length, relocated(pos))
    return bytes(out)
