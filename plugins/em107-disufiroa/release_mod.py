"""Distribute the normal quest and only the installed romfs tree."""
import json
import os
from zipfile import ZipFile, ZIP_DEFLATED
from assemble import mod, native, out, sha, w
from package import members, EXT

def release_mod():
    release=w/'release/Disufiroa-23602'
    release.mkdir(parents=True,exist_ok=True)
    dest=release/'炽冻龙独立扩展-23602.zip'
    normal=out/'mods'/mod/'romfs/nativeNX'
    manifest=json.loads((out/'test-manifest.json').read_bytes())['mod_files']
    wanted={k:v for k,v in manifest.items() if k.startswith(mod+'/')}
    files={p.relative_to(out/'mods').as_posix():p for p in normal.rglob('*') if p.is_file()}
    assert files.keys()==wanted.keys()
    assert all(sha(p)==wanted[k]==sha(native/p.relative_to(normal)) for k,p in files.items())
    assert [p.name for p in files.values() if p.suffix=='.nro']==['em107_disufiroa.nro']
    assert not any(p.name=='resident.arc' or p.suffix.lower() in ('.cmd','.ps1','.exe','.bat') for p in files.values())
    q=(normal/'loc/arc/quest/q11023602.arc').read_bytes()
    ext,=[get()for n,k,_,_,get in members(q)if k==EXT]
    assert ext[105:108]==bytes([80,122,118])
    tmp=dest.with_suffix('.zip.new')
    with ZipFile(tmp,'w',compression=ZIP_DEFLATED,compresslevel=6) as z:
        for k in sorted(files):
            z.write(files[k],k)
    with ZipFile(tmp) as z:
        assert z.namelist()==sorted(wanted)
        for k,p in files.items():
            assert z.read(k)==p.read_bytes()
    os.replace(tmp,dest)
    digest=sha(dest)
    (release/'SHA256.txt').write_text(f'{digest}  {dest.name}\n',encoding='utf8')
    print(dest, len(files), dest.stat().st_size, digest)

if __name__=='__main__':
    release_mod()
