"""Generate independent zero-Daimyo EMCs, repack em019_02/em019_03 ARCs, and export Yama BGM1 STQR."""
import argparse
import hashlib
import os
import pathlib
import struct
import zlib


def _parse_paths():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--shen-arc", type=pathlib.Path, default=pathlib.Path(os.environ.get("MHGU_SHEN_ARC", "em019_02.arc")))
    p.add_argument("--yama-arc", type=pathlib.Path, default=pathlib.Path(os.environ.get("MHGU_YAMA_ARC", "em019_03.arc")))
    p.add_argument("--out-dir", type=pathlib.Path, default=pathlib.Path(os.environ.get("MHGU_CL01_ASSETS_OUT", "build/shen-yama-cl01/assets")))
    a, _ = p.parse_known_args()
    return a.shen_arc, a.yama_arc, a.out_dir


SRC_SHEN_ARC, SRC_YAMA_ARC, OUT_DIR = _parse_paths()

EXPECTED_STQR_SHA = "98a6583a0d3d2e06d6568f125b89afd73907d19bf841ba7b87a077a1ad0c8c3e"
DAIMYO_EMC_SHA = "f9d0a9fbe776ee5acb098b998d092a03990285df3359c25056620241567dbc35"


def align16(n: int) -> int:
    return (n + 15) & ~15


def build_emc(table0_scripts: list[bytes]) -> bytes:
    """Build a valid GU 1.4 rEnemyCmd (EMC) image with 21 tables and zero Daimyo actions."""
    tables: list[list[bytes]] = [[] for _ in range(21)]
    tables[0] = list(table0_scripts)

    # Header: 16 bytes + 21 * 16 = 352 bytes (0x160)
    header_size = 16 + 21 * 16
    buf = bytearray(header_size)
    buf[0:8] = b"EMC\x00\x04\x08\x12\x20"
    struct.pack_into("<II", buf, 8, 21, 0)

    cursor = align16(header_size)
    if len(buf) < cursor:
        buf.extend(b"\x00" * (cursor - len(buf)))

    for t_idx, scripts in enumerate(tables):
        dir_off = cursor
        struct.pack_into("<IIII", buf, 16 + t_idx * 16, len(scripts), dir_off, 0, 0)
        if not scripts:
            continue
        dir_size = len(scripts) * 16
        buf.extend(b"\x00" * dir_size)
        cursor += dir_size
        for s_idx, script in enumerate(scripts):
            data_off = cursor
            struct.pack_into("<IIII", buf, dir_off + s_idx * 16, len(script), data_off, 0, 0)
            buf.extend(script)
            cursor += len(script)
            pad = align16(cursor) - cursor
            if pad:
                buf.extend(b"\x00" * pad)
                cursor += pad
    return bytes(buf)


def verify_emc(raw: bytes) -> None:
    assert raw[:8] == b"EMC\x00\x04\x08\x12\x20", "bad EMC magic"
    assert struct.unpack_from("<I", raw, 8)[0] == 21, "bad EMC table count"
    action_ops = 0
    for t in range(21):
        cnt, toff, _, _ = struct.unpack_from("<IIII", raw, 16 + t * 16)
        for i in range(cnt):
            slen, soff, _, _ = struct.unpack_from("<IIII", raw, toff + i * 16)
            script = raw[soff : soff + slen]
            assert script and script[-1] == 0xFF, f"unterminated script {t}:{i}"
            assert 0x00 not in script, f"unexpected action request in {t}:{i}"
            action_ops += script.count(0x00)
    assert action_ops == 0
    assert hashlib.sha256(raw).hexdigest() != DAIMYO_EMC_SHA


def read_arc(path: pathlib.Path):
    data = path.read_bytes()
    magic, ver, count = struct.unpack_from("<4sHH", data, 0)
    assert magic == b"ARC\x00" and ver == 17
    pad4 = data[8:12]
    entries = []
    for i in range(count):
        off = 12 + i * 80
        name_raw = data[off : off + 64]
        name = name_raw.split(b"\x00", 1)[0].decode("ascii")
        thash, csize, usize_flags, doff = struct.unpack_from("<IIII", data, off + 64)
        blob = data[doff : doff + csize]
        entries.append((name, thash, usize_flags, blob))
    return ver, pad4, entries


def write_arc(path: pathlib.Path, ver: int, pad4: bytes, entries: list) -> None:
    count = len(entries)
    header_size = 12 + count * 80
    data_start = (header_size + 0x7FFF) & ~0x7FFF
    out = bytearray(data_start)
    struct.pack_into("<4sHH", out, 0, b"ARC\x00", ver, count)
    out[8:12] = pad4

    cursor = data_start
    for idx, (name, thash, usize_flags, blob) in enumerate(entries):
        name_bytes = name.encode("ascii")
        assert len(name_bytes) < 64
        off = 12 + idx * 80
        out[off : off + len(name_bytes)] = name_bytes
        struct.pack_into("<IIII", out, off + 64, thash, len(blob), usize_flags, cursor)
        out.extend(blob)
        cursor += len(blob)

    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(out)


def verify_stqr(raw: bytes) -> None:
    sha = hashlib.sha256(raw).hexdigest()
    assert len(raw) == 479, f"expected 479-byte STQR, got {len(raw)}"
    assert sha == EXPECTED_STQR_SHA, f"STQR SHA mismatch: {sha}"
    assert raw[:4] == b"STQR"
    count = struct.unpack_from("<I", raw, 8)[0]
    assert count == 2
    # Check both internal sequence IDs 0x09E0 and 0x09E1 exist in entry table
    # and both stream paths exist
    assert b"sound\\bgm\\battle\\wav\\bgm_fu_yama\x00" in raw
    assert b"sound\\bgm\\battle\\wav\\fu_tower\x00" in raw
    assert struct.pack("<H", 0x09E0) in raw
    assert struct.pack("<H", 0x09E1) in raw


def main():
    OUT_DIR.mkdir(parents=True, exist_ok=True)

    # 1. Shen Gaoren independent EMC + ARC
    shen_emc = build_emc([b"\x39\xff"] * 4)  # 4 neutral (nop; end) slots
    verify_emc(shen_emc)
    shen_emc_blob = zlib.compress(shen_emc, 9)
    ver, pad4, entries = read_arc(SRC_SHEN_ARC)
    replaced = 0
    new_entries = []
    for name, thash, usize_flags, blob in entries:
        if name == r"enemy\cmd_tbl\em019_02_cmdtbl" and thash == 0x3AABBA02:
            flags = usize_flags & ~0x1FFFFFFF
            new_entries.append((name, thash, flags | len(shen_emc), shen_emc_blob))
            replaced += 1
        else:
            new_entries.append((name, thash, usize_flags, blob))
    assert replaced == 1
    out_shen = OUT_DIR / "em019_02.arc"
    write_arc(out_shen, ver, pad4, new_entries)
    print(f"Shen EMC: {len(shen_emc)} bytes, sha256={hashlib.sha256(shen_emc).hexdigest()}")
    print(f"Shen ARC: {out_shen} ({len(new_entries)} entries, {out_shen.stat().st_size} bytes, sha256={hashlib.sha256(out_shen.read_bytes()).hexdigest()})")

    # 2. Yama Tsukami independent EMC + exported STQR + ARC
    yama_emc = build_emc([b"\xff"] * 3)  # 3 neutral (end) slots
    verify_emc(yama_emc)
    assert hashlib.sha256(yama_emc).hexdigest() != hashlib.sha256(shen_emc).hexdigest()
    yama_emc_blob = zlib.compress(yama_emc, 9)
    ver, pad4, entries = read_arc(SRC_YAMA_ARC)
    replaced = 0
    stqr_raw = None
    new_entries = []
    for name, thash, usize_flags, blob in entries:
        if name == r"enemy\cmd_tbl\em019_03_cmdtbl" and thash == 0x3AABBA02:
            flags = usize_flags & ~0x1FFFFFFF
            new_entries.append((name, thash, flags | len(yama_emc), yama_emc_blob))
            replaced += 1
        elif name == r"sound\bgm\battle\bgm_fu_yama" and thash == 0x167DBBFF:
            stqr_raw = zlib.decompress(blob)
            # Remove embedded STQR from em019_03.arc so standalone bgm_fu_yama.stqr is canonical for SDK BGM1
        else:
            new_entries.append((name, thash, usize_flags, blob))
    assert replaced == 1
    assert stqr_raw is not None
    verify_stqr(stqr_raw)

    out_stqr = OUT_DIR / "bgm_fu_yama.stqr"
    out_stqr.write_bytes(stqr_raw)
    out_yama = OUT_DIR / "em019_03.arc"
    write_arc(out_yama, ver, pad4, new_entries)
    print(f"Yama EMC: {len(yama_emc)} bytes, sha256={hashlib.sha256(yama_emc).hexdigest()}")
    print(f"Yama STQR: {out_stqr} ({len(stqr_raw)} bytes, sha256={hashlib.sha256(stqr_raw).hexdigest()})")
    print(f"Yama ARC: {out_yama} ({len(new_entries)} entries, {out_yama.stat().st_size} bytes, sha256={hashlib.sha256(out_yama.read_bytes()).hexdigest()})")


if __name__ == "__main__":
    main()
