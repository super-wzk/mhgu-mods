"""Second Test-004 entry. Lower HP and attack for the phase preview."""
import _winapi
from hashlib import sha256
from pathlib import Path
import struct

from package import archive, members, EXT


def install_low_hp(out, mod):
    normal = out / 'mods'
    quick = out / 'mods-lowhp'
    rel = Path(mod) / 'romfs/nativeNX/arc/enemy/em107_00.arc'
    source = normal / rel
    tune = (r'enemy\data\em107_00_dttune', 0x48e8ac29)

    def lower(name, kind, read):
        if (name, kind) == tune:
            data = bytearray(read())
            assert struct.unpack_from('<I', data, 56)[0] == 7200
            struct.pack_into('<I', data, 56, 800)
            return name, data

    raw = source.read_bytes()
    low = archive(source, lower)
    changed = []
    for old, new in zip(members(raw), members(low), strict=True):
        assert old[:3] == new[:3]
        if old[3] != new[3]:
            changed.append(old[:2])
            a, b = old[4](), new[4]()
            assert b == a[:56] + struct.pack('<I', 800) + a[60:]
    assert changed == [tune]

    # A periodic hunter refill cannot undo a lethal hit in the same
    # simulation step. Use the low GU quest attack rank in this entry only.
    loc = Path(mod) / 'romfs/nativeNX/loc'
    ext = loc / 'quest/questData/questData_11023602.ext'
    quest = loc / 'arc/quest/q11023602.arc'
    full = (normal / ext).read_bytes()
    assert int.from_bytes(full[12:16], 'little') == 11023602 and full[105:108] == bytes([80,122,118])
    preview = full[:106] + b'\x01' + full[107:]
    def tune_quest(name, kind, read):
        if kind == EXT:
            assert read() == full
            return name, preview
    packed = archive(normal / quest, tune_quest)
    assert [read() for _, k, _, _, read in members(packed) if k == EXT] == [preview]
    replacements = {rel: low, ext: preview, quest: packed}
    parents = {parent for item in replacements for parent in item.parents}

    # Share sibling directories (including the plugin and map), never
    # overwrite an original resource, even if a profile path was redirected.
    for parent in sorted(parents, key=lambda p: len(p.parts)):
        folder = quick / parent
        # First low-HP builds linked the entire loc directory. Detach
        # that specific junction only, preserving all regular quest files.
        if parent == loc and folder.is_junction():
            assert folder.samefile(normal / loc)
            folder.rmdir()
        folder.mkdir(exist_ok=True)
        assert folder.resolve() == normal.parent.resolve() / 'mods-lowhp' / parent
        for src in (normal / parent).iterdir():
            item = src.relative_to(normal)
            if item in replacements or item in parents:
                continue
            dest = quick / item
            if src.is_dir():
                if not dest.exists():
                    _winapi.CreateJunction(str(src), str(dest))
                assert dest.samefile(src)
            else:
                assert item == Path('load_order.txt')
                assert not dest.exists() or not dest.samefile(src)
                dest.write_bytes(src.read_bytes())
    # Use the stock checks against the selected root.
    script = (out / 'Launcher.ps1').read_text(encoding='utf-8-sig')
    marker = "$mods = Join-Path $base 'mods'"
    assert script.count(marker) == 1
    profile = "$mods = Join-Path $base 'mods-lowhp'\n"
    for item, payload in replacements.items():
        target = quick / item
        assert not target.exists() or not target.samefile(normal / item)
        target.write_bytes(payload)
        profile += f"""$arc = '{item.as_posix()}'
if ($manifest.quest_files.$arc -ne '{sha256((normal/item).read_bytes()).hexdigest()}') {{throw '请同步更新炽冻龙低血量入口。'}}
$manifest.quest_files.$arc = '{sha256(payload).hexdigest()}'
if ($manifest.mod_files) {{$manifest.mod_files.$arc = $manifest.quest_files.$arc}}
"""
    profile += """$env:MHGU_MODS_DIR = $mods
Write-Host '炽冻龙演出测试，基准 2000 HP，低攻击倍率。'"""
    (out / 'Launcher-lowhp.ps1').write_text(script.replace(marker, profile), encoding='utf-8-sig')
    cmd = (out / 'launch.cmd').read_text(encoding='ascii')
    assert cmd.count('Launcher.ps1') == 1
    (out / 'launch-lowhp.cmd').write_text(cmd.replace('Launcher.ps1', 'Launcher-lowhp.ps1'), encoding='ascii')
    print('low HP', quick / rel, sha256(low).hexdigest(), 'attack rank', preview[106])


if __name__ == '__main__':
    from assemble import out, mod
    install_low_hp(out, mod)
