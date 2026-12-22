"""Disufiroa's two evcam0007 shots, encoded for GU's world-space LCM player."""
import math
import struct
import subprocess
import tempfile
import zipfile
from pathlib import Path
from prepare import e, w

NAME = r'enemy\em107\em107_00\mot\em107_00_cam'
KIND = 0x39c52040
TRACKS = ((70, 1, (63, 290)), (71, 2, (70, 138)))


def source():
    path = w/'dat/motion/evcam0007.bin'
    if not path.exists():
        with zipfile.ZipFile(w.parents[1]/'Monster Hunter Frontier Online_JP.zip') as z:
            data = z.read('Monster Hunter Frontier Online/dat/motion/evcam0007.bin')
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    with tempfile.TemporaryDirectory(dir=w) as tmp:
        raw = Path(tmp)/'evcam.bin'
        subprocess.run([e/'target/debug/read107.exe', path, raw], check=True)
        return raw.read_bytes()


def samples(data, index, cuts):
    start, length = struct.unpack_from('<II', data, 4+index*8)
    b = data[start:start+length]
    n, fov, eye, roll, aim = struct.unpack_from('<5I', b, 12)
    assert n == 401
    def point(pos, j):
        x, y, z = struct.unpack_from('<3f', b, pos+12*j)
        return x-12000, y, z-10000
    keys = []
    for j in range(n):
        r, = struct.unpack_from('<f', b, roll+4*j)
        f, = struct.unpack_from('<f', b, fov+4*j)
        assert abs(r) < 1e-7 and 0 < f < math.pi
        keys.append((point(eye, j), point(aim, j), (0., 0., 0., 1.), math.degrees(f)))
    assert tuple(j for j in range(1, n) if math.dist(keys[j-1][0], keys[j][0]) > 350) == cuts
    return keys


def encode():
    # Same 256-slot LCM v5 directory and key layout as the ashen-lao
    # intro_lcm writer. This species has no host tracks to inherit.
    data = source()
    out = bytearray(struct.pack('<4sHH', b'LCM\0', 5, 256)+bytes(256*4))
    for slot, index, cuts in TRACKS:
        keys = samples(data, index, cuts)
        n = len(keys)
        head = len(out)
        struct.pack_into('<I', out, 8+4*slot, head)
        out += bytes(172)
        struct.pack_into('<I', out, head+32, n)
        for lane in range(3):
            first = keys[0][lane] + ((0.,) if lane != 2 else ())
            struct.pack_into('<4I4fI', out, head+44+36*lane, 9 if lane == 2 else 3,
                             0, 16*n, len(out), *first, 0)
            for j, key in enumerate(keys):
                if lane == 2:
                    out += struct.pack('<4f', *key[lane])
                else:
                    out += struct.pack('<3fI', *key[lane], int(j < n-1))
        struct.pack_into('<IIffI', out, head+152, 3, 8*n, keys[0][3], keys[-1][3], len(out))
        for j, key in enumerate(keys):
            out += struct.pack('<fI', key[3], int(j < n-1))
    return bytes(out)


def install(bindings):
    from package import archive, members
    path = w/'em107_00.arc'
    lcm = encode()
    old = [read() for name, kind, _, _, read in members(path.read_bytes()) if (name, kind) == (NAME, KIND)]
    if old != [lcm]:
        def add(name, kind, read):
            if name.endswith(r'\mot\fz_pose') and kind == 0x76820d81:
                return [(name, kind, read()), (NAME, KIND, lcm)]
        packed = archive(path, add, omit=(NAME,))
        assert [read() for name, kind, _, _, read in members(packed) if kind == KIND] == [lcm]
        temp = path.with_suffix('.arc.new')
        temp.write_bytes(packed)
        temp.replace(path)
    pos = bindings.index('    Resource { slot: ResourceSlot::OptionalMotion,')
    assert 'ResourceSlot::CameraMotion' not in bindings
    row = '    Resource { slot: ResourceSlot::CameraMotion, path: c"' + NAME.replace('\\', '\\\\') + '" },\n'
    return bindings[:pos]+row+bindings[pos:]
