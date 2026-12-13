"""Compile only the per-species EMC predicates, shell tables and PEL bank from the accepted archive."""
import sys, hashlib, struct
from pathlib import Path
import arcpack, emc
def compile_tables(arc,p,out,gu,host):
    raw=arc.read_bytes()
    assert hashlib.sha256(raw).hexdigest()=='b7bd6c1a8d14e941e76548714ebbaacade22a553cfbfa0f8bbce9b60f9af75a6'
    _,entries=arcpack.read(raw)
    cmd=next(d for n,t,d in entries if t==0x3aabba02)
    compile_scripts(cmd,p,gu)
    compile_resources(entries,p,out,host)

def compile_scripts(cmd,p,gu):
    # A native state jump stays inside GU 82F80. Every nested condition
    # must also be decodable by 50CE0 and the 8E044 skip scanner.
    assert gu[0x1732c8c+0x5b]==gu[0x1732c8c+0x6f]==0x81
    results=[]
    counts={2:0,3:0}
    # Read the original script boundaries from the pinned archive directly.
    _,groups=emc.parse(cmd)
    assert len(groups)==21 and sum(map(len,groups))==141
    for table,scripts in enumerate(groups):
        for index,script in enumerate(scripts):
            i=0
            end=len(script)
            data=bytearray()
            changed=False
            while i<end:
                op=script[i]
                x=gu[0x1732c8c+op]
                s=script[i+1] if i+1<end else 255
                ln=1 if op==255 else 1+(x if x<128 else ((x+1)&15 if s==0 else ({9:3,10:4,11:5}.get(x>>4,2) if s==1 else 1)))
                assert op not in (0x5a,0x5b), 'script variables already in use'
                data.extend(script[i:i+ln])
                if op==0x6f:
                    data[-ln]=0x5b
                    if s==0:
                        assert script[i+3:i+6]==bytes([0x6f,1,1])
                        selector=script[i+2]
                        counts[selector]+=1
                        data[-1]=selector-2
                        changed=True
                    else:
                        assert changed and s in (1,2,255)
                i+=ln
            assert i==end
            if changed:
                results.append('EmcScriptEntry{table:%s,index:%s,len:%d,bytes:[%s].as_ptr()},'%(table,index,len(data),','.join(str(x)+'u8' for x in data)))
    assert counts=={2:8,3:1} and len(results)==8
    (p/'src/scripts.rs').write_text('use mhgu_sdk::monster::emc::{EmcScriptEntry,EmcOverlay};\npub static OVERLAY:EmcOverlay=EmcOverlay::new(super::KIND,&[\n'+'\n'.join(results)+'\n]);\n',encoding='utf8')
    print('native script overlays',len(results),'conditions',counts)

def compile_resources(entries,p,out,host):
    shells={}
    for n,t,d in entries:
        if 'shell11' in n and '_sh0' in n:
            assert len(d)==128 and d[:3]==b'FUP'
            shells[int(n[-3:])]=d
        if 'shell01' in n and t==0x4eb68cee:
            assert len(d)==408
            (p/'src/pillars.hds').write_bytes(d[16:])
    assert len(shells)==34
    rows=[]
    for k in range(34):
        d=shells[k]
        num,b,c=struct.unpack_from('<3i',d,20)
        assert 0<num<=6 and b in (0,-1)
        vals=struct.unpack_from('<24f',d,32)
        rows.append('{%d,%d,%d,{%s},{%s}}, /* %02d */'%(num,b!=-1,c!=-1,','.join(map(str,vals[:6])),','.join('{%s}'%','.join(map(str,vals[i:i+3])) for i in range(6,24,3)),k))
    (p/'native/Shell11.inc').write_text('\n'.join(rows)+'\n',encoding='ascii')
    pel=next(d for n,t,d in entries if n.endswith('em011_01u') and t==0x5a525c16)
    j=8
    lists=[]
    while j<len(pel):
        size=struct.unpack_from('<I',pel,j)[0]
        j+=4
        layer={}
        for k in range(size):
            head=pel[j]+3
            rid=struct.unpack_from('<H',pel,j+head+48)[0]
            layer[rid]=pel[j:j+head+160]
            j+=head+160
        lists.append(layer)
    assert j==len(pel)
    # SDK Bank selects list 1 by unique ID. Keep the original list 2 and PSL callers intact.
    ids=[3203,3204,3208,3209,3223,3230]
    # GU 31C778 -> 32009C: resampling ground uses the base emitter's
    # 329394 (constant zero). Keep the world Y already sampled by ice_floor.
    bank_rows=[]
    for k in ids:
        row=bytearray(lists[2][k])
        ground=row[0]+3+0x52
        assert row[ground]==int(k!=3223), (k,row[ground])
        if k!=3223:  # 3223 is joint-bound
            row[ground]=0
        bank_rows.append(row)
    bank=pel[:8]+struct.pack('<II',0,len(ids))+b''.join(bank_rows)+bytes((len(lists)-2)*4)
    entries.append((r'effect\pel\oroshi\ice',0x5a525c16,bank))
    # Only move authored one-frame PSL type-4 qe006 edges. Preserve other bits
    # in simultaneous events, the original durations, IDs and type arrays.
    dust_ids={350,4097,4098,4099,4101,4102,4103,4105,4106,4107,4109,4110,4111,4112,4113,4114,4117,4118}
    dust=[]
    for index,(n,t,original) in enumerate(entries):
        if t!=0x254309c9 or not n.startswith('effect\\psl\\enemy\\em011\\em011_01\\mot\\'):continue
        d=bytearray(original)
        for i,o in enumerate(struct.unpack_from('<%dI'%d[6],d,8)):
            if not o:continue
            frames,flags,ptr=struct.unpack_from('<3I',d,o)
            assert flags==0x200000
            ids=struct.unpack_from('<32H',d,ptr+4)
            types=struct.unpack_from('<32I',d,ptr+68)
            ts,offs=struct.unpack_from('<2I',d,ptr+324)
            frame=0
            for j in range(ts):
                m,v=struct.unpack_from('<2I',d,offs+8*j)
                for k in range(32):
                    if (m>>k)&1 and types[k]==4 and ids[k] in dust_ids:
                        assert v==1
                        dust.append((int(n[-1])*256+i,frame,ids[k]))
                        m&=~(1<<k)
                struct.pack_into('<I',d,offs+8*j,m)
                frame+=v
        entries[index]=(n,t,bytes(d))
    (p/'native/Dust.inc').write_text(''.join('{%d,%d,%d},\n'%e for e in dust),encoding='ascii')
    print('qe006 edges',len(dust))
    # No 7E/7F native consumers remain. FILES 25 must still load the
    # unmodified GU index when normal Kirin and Oroshi share the cache.
    normal={(n,t):d for n,t,d in arcpack.read(host.read_bytes())[1]}
    key=(r'arc\shell\em\em011_00_shell',0x73850d05)
    assert hashlib.sha256(normal[key]).hexdigest()=='51da07613e6006bdc2505174d677406b5d583a5ad47aae9232764107ef55506c'
    entries=[(n,t,normal[key] if (n,t)==key else d) for n,t,d in entries]
    assert all((n,t) not in normal or normal[n,t]==d for n,t,d in entries)
    out.write_bytes(arcpack.build(entries))
    assert arcpack.read(out.read_bytes())[1]==entries
    print('banks',len(lists),'shell sets',len(rows),'members',len(entries))
if __name__=='__main__':
    # Older calls passed the handoff CSV directory after the source ARC.
    args=sys.argv[1:]
    if len(args)==5:
        del args[1]
    if len(args)!=4:
        raise SystemExit('usage: commonlarge.py SOURCE_ARC OUTPUT_ARC GU_MAIN_FLAT HOST_ARC')
    arc,out,gu,host=map(Path,args)
    if out.resolve() in (arc.resolve(),gu.resolve(),host.resolve()):
        raise SystemExit('Choose a separate output archive')
    compile_tables(arc,Path(__file__).resolve().parents[2]/'plugins/em011-01-oroshi-kirin',out,gu.read_bytes(),host)
