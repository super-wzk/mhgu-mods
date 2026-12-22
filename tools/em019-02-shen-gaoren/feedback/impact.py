"""Rebuild the tested Fix53 overlay and its matched undo archive from the unmodified daily profile."""
from pathlib import Path
import hashlib, struct, zlib, sys, zipfile, json
import os
sys.path.insert(0,os.environ["SHEN_AUDIO_TOOLS"])
import snd4u2gu as snd
base=Path(os.environ["SHEN_FIX53_ARC"])
out=Path(__file__).resolve().parents[3]/"target/shen-feedback"
sha=lambda data:hashlib.sha256(data).hexdigest()
files={
'enemy/em019_02.arc':'da1f61810cfdb0460837ad2b4737a9068bb035e2d0bdd59a44b11388298c1482',
'stage/m51d/a01.arc':'4e54f54dae8295019db2b91afd7e0e3ea32ed5b14a0e112bdabe68318a2eac78',
'stage/m51d/a05.arc':'39cf34cac91a02f0260f1e89e7d3465bf381c6959b1c598ddfc75f2fa08f896f'}
def entries(buf):
    magic,ver,num,pad=struct.unpack_from('<4sHHI',buf)
    assert (magic,ver,pad)==(b'ARC\0',17,0)
    data={}
    end=struct.unpack_from('<I',buf,88)[0]
    for i in range(num):
        head=12+i*80
        name,t,size,ulen,o=struct.unpack_from('<64sIIII',buf,head)
        key=(name.rstrip(b'\0').decode(),t)
        assert o==end and key not in data
        end=o+size
        payload=buf[o:end]
        assert len(zlib.decompress(payload))|0x40000000==ulen
        data[key]=(head,o,payload)
    assert end==len(buf)
    return data
def repair(name,old):
    data=entries(old)
    if name.startswith('enemy/'):
        key=(r'enemy\fu_fortress\shen\march_foot_data',0x70bb64ba)
        raw=zlib.decompress(data[key][2])
        assert sha(raw)=='98d829d8d0890230977ca97151a920cb0b8916f9d25aeeaf3821f9e9d48f5798'
        changed=bytearray(raw)
        # FU source kind 2, tag 30. Use the verified 18..21 GU knockdown category.
        for idx,power in ((24,30),(25,70)):
            row=16+32*idx
            assert struct.unpack_from('<HB',raw,row+4)==(power,1)
            assert raw[row+11]==30 and raw[row+25]==13
            changed[row+6]=2
    else:
        area=Path(name).stem
        bank=rf'sound\se\map\m51d\m51{area}d\snd_m51{area}d'
        key=(bank,0x15d782fb)
        raw=zlib.decompress(data[key][2])
        wave={'a01':'waterfall','a05':'tent_break'}[area]
        ref=(bank.rsplit('\\',1)[0]+'\\wav\\'+wave+'_m01').encode()+b'\0'
        correct=ref[:-3]+b'51\0'
        assert raw.count(ref)==1 and (correct[:-1].decode(),0x79c47b59) in data
        changed=raw.replace(ref,correct)
    head,o,original=data[key]
    payload=zlib.compress(changed,9)
    out=bytearray(old[:o])+payload+old[o+len(original):]
    struct.pack_into('<I',out,head+68,len(payload))
    for h,start,_ in data.values():
        if start>o:struct.pack_into('<I',out,h+76,start+len(payload)-len(original))
    check=entries(out)
    assert list(check)==list(data)
    assert [k for k in data if data[k][2]!=check[k][2]]==[key]
    assert zlib.decompress(check[key][2])==changed
    if name.startswith('stage/'):
        req=(bank,0x1bcc4966)
        assert check[key][0]<check[req][0]
        g=snd.bank_parse(bytes(changed))
        assert all(check[n,t][0]<check[key][0] for n,t,_ in g['ents'])
        r=zlib.decompress(check[req][2])
        q=struct.unpack_from('<I',r,struct.unpack_from('<I',r,32)[0])[0]
        assert r[q:r.index(b'\0',q)].decode()==bank
        print(area,len(g['ents']),'wave references OK')
    return bytes(out)
for key,expected in files.items():
    original=(base/key).read_bytes()
    assert sha(original)==expected,key
    dest=out/key
    dest.parent.mkdir(parents=True,exist_ok=True)
    dest.write_bytes(repair(key,original))
