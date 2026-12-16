"""Retire em117's legacy tint bypass, using its existing standard model pairs."""
from frontier_quest import archive, members
import struct


def ignition(data, bank, pel, prefix):
    # Reuse the former 70% RGB response for luminous tracks only.
    # Native EFL track layout per hunter_fx/native.rs: time, RGBA, RGBA.
    updates = {}
    for route in (34,35,*range(38,57)):
        idx, count = struct.unpack_from('<HH',bank,4*route)
        assert (idx,count)==(route+180,1)
        name = prefix+'e'+str(idx)
        assert pel.count(name.encode()+b'\0')==1
        key = name,0x6d5ae854
        b = bytearray(data[key])
        m = 48+(struct.unpack_from('<I',b,52)[0]>>8)
        o = m+struct.unpack_from('<H',b,m+66)[0]
        flags, = struct.unpack_from('<I',b,o)
        assert flags==(0x204 if idx==236 else 0x201)
        original = bytes((255,255,192 if idx==214 else 255))
        dimmed = bytes((x*7+5)//10 for x in original)
        for sample in range(flags&255):
            for start in (o+8+12*sample,o+12+12*sample):
                assert b[start:start+3] in (original,dimmed)
                b[start:start+3]=dimmed
        updates[key] = bytes(b)
    assert len(updates)==21
    assert sum(data[k]!=v for k,v in updates.items()) in (0,21)
    print('em117 ignition, burst and flash RGB 70%, 21 EFL',flush=True)
    return updates


def warning_arc(source, plugin, nro):
    prefix = 'effect\\frontier_em117_00\\'
    legacy = prefix.replace('frontier_', 'gu_color_')
    data = {(p, k): read() for p, k, _, _, read in members(source.read_bytes())}
    assert len(data) == 474
    routes = (plugin/'src/generated/bindings.rs').read_text(encoding='utf8')
    bank = bytes(map(int, routes.split('Bank::new(')[-1].split('&[')[1].split(']')[0].split(',')))
    assert len(bank) == 384 and nro.read_bytes().count(bank) == 1
    pel = data[prefix+'particles', 0x5a525c16]
    warning = {}
    for route in range(25, 34):
        idx, count = struct.unpack_from('<HH', bank, route*4)
        assert (idx, count) == (180 + route, 1)
        name = prefix+f'e{idx}'
        assert pel.count(name.encode()+b'\0') == 1
        model = ('m7', 'm8', 'm32852')[(route-25)%3]
        for kind in (0x58a15856, 0x2749c8a8):
            assert data[legacy+model, kind] == data[prefix+model, kind]
        key = (name, 0x6d5ae854)
        raw = data[key]
        offset = 48 + (struct.unpack_from('<I', raw, 52)[0] >> 8) + 80
        before = raw[offset:offset+64].split(b'\0')[0]
        assert before in ((legacy+model).encode(), (prefix+model).encode())
        warning[key] = raw[:offset] + (prefix+model).encode() + raw[offset+len(before):]
    assert sum(data[k] != v for k, v in warning.items()) in (0, 9)
    warning.update(ignition(data,bank,pel,prefix))
    def replace(name, kind, read):
        if (name, kind) in warning:
            return name, warning[name, kind]
    packed = archive(source, replace)
    final = {(p, k): read() for p, k, _, _, read in members(packed)}
    assert final == data | warning
    count = 0
    for (_, kind), raw in final.items():
        if kind != 0x6d5ae854:
            continue
        offset = 48 + (struct.unpack_from('<I', raw, 52)[0] >> 8) + 80
        model = raw[offset:offset+64].split(b'\0')[0].decode('ascii')
        assert model.startswith(prefix)
        assert all((model, k) in final for k in (0x58a15856, 0x2749c8a8))
        count += 1
    assert count == 276
    print('em117 warning routes e205-213, verified model pairs', count, flush=True)

    return packed
