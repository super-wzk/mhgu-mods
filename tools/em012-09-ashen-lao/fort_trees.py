"""Remove only the two ancient-forest tree spawners from the private m51 payload."""
from package import *
import hashlib
relative='15-em019-02-shen-gaoren/romfs/nativeNX/arc/stage/m51d/m51d.arc'
archive_path=mods/relative
host=nx/'arc/stage/m01d/m01d.arc'
prefix=r'stage\m51d\m51a04d'
omit={prefix+'\\sdl\\m51a04d-k01',prefix+'\\sdl\\m51a04d-k02'}
def corrected():
    src=base/'mods'/relative
    assert sha(src)=='4c74c7cfe4a4e17b686b8a4696c79573d03e2683ddfba35abe48168d5e1a30f0'
    raw=decoded(src)
    old=decoded(host)
    for key in omit:
        data=raw[key,0x4c0db839]
        model=prefix+'\\'+key.split('\\')[-1]+('-off' if key.endswith('1') else '-off1')
        assert model.encode() in data and b'KowareObj' in data
        for name,kind in [(key,0x4c0db839),(model,0x58a15856)]:
            source=old[name.replace('m51','m01'),kind]
            assert raw[name,kind]==source.replace(b'm01d',b'm51d').replace(b'm01a',b'm51a')
    result=archive(src,lambda *args:None,omit=omit)
    before=[x[:4] for x in members(src.read_bytes())]
    after=[x[:4] for x in members(result)]
    assert len(after)==len(before)-2 and after==[x for x in before if x[0] not in omit]
    return result
def install():
    blob=corrected()
    digest=hashlib.sha256(blob).hexdigest()
    assert out==live and archive_path.resolve().is_relative_to(live.resolve()/'mods')
    updates={archive_path:blob}
    for short in ('launch','test'):
        path=out/(short+'-manifest.json')
        doc=read(path)
        assert doc['ashen_map']==51 and doc['name']==live.name
        if short=='test':
            assert sha(archive_path)==doc['mod_files'][relative]
            doc['mod_files'][relative]=digest
        doc['ashen_files'][relative]=digest
        updates[path]=dump(doc)
    saved={f:f.read_bytes() for f in updates}
    changed=[]
    try:
        for f,content in updates.items():
            if content==saved[f]:continue
            tmp=f.with_suffix(f.suffix+'.assembling')
            tmp.write_bytes(content)
            tmp.replace(f)
            changed.append(f)
    except:
        for f in reversed(changed):f.write_bytes(saved[f])
        raise
    print('m51',digest,'changed',len(changed))
if __name__=='__main__':install()
