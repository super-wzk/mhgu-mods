"""Assemble the SPC7 overlay using the accepted 002 and SDK codecs."""
from pathlib import Path
import os,sys,zlib,json,struct,re,ast,types,csv,collections
repo=Path(__file__).resolve().parents[2]
lab=Path(os.environ.get('MHGU_PORT_LAB',repo.parents[1]))
plugin=repo/'plugins/em072-02-morudomunto'
work=Path.home()/'MHGU-Moru-Main-0f44c0a'
out=work/'overlay/romfs/nativeNX'
source=lab/'mg006-independent-002/package/10-MHGU-SevenMonsters/romfs/nativeNX'
sys.path[:0]=[str(lab/'molten-sdk-20261212/mhgu-mods/plugins/molten-tigrex'),str(repo/'tools'),str(lab/'ceadeus-sdk-20261212/mhgu-mods/tools/abyssal-water'),str(lab/'vendor/MHGU-DE-upstream/tools')]
import package as fmt,gear,tex
from frontier_quest import emit
from package import U,H,arc,arcpack
def crc(name):return zlib.crc32(name.encode())^0xffffffff
def put(n,b):emit(out,n,b)
def write(n,b):(plugin/n).write_text(b,encoding='utf8')
def readj(p):return json.loads(p.read_text('utf8'))
def jsonout(n,obj):put(n,json.dumps(obj,ensure_ascii=False,indent=2).encode())
ids={3946+i:6043+i for i in range(6)}
fmt.ITEM_IDS=ids
fmt.BRUTE_IDS={}
ss=dict(fmt.sections((source/'mhgu_002/morudomunto.bin').read_bytes()))
ts={n:(i,r) for n,i,r in fmt.tables(ss['TBLA'])}
tx={n:(i,r) for n,i,r in fmt.texts(ss['TXTA'])}
lang=fmt.LANGS
def bindings():
    name,_=fmt.regs([('TXTA',ss['TXTA']),('BUI2',ss['BUI ']),('BUI4',ss['BUI '])])
    write('src/names.rs',name)
    _,code=fmt.regs([('TXTA',ss['TXTA']),('BUI2',ss['BUI ']),('BUI4',ss['BUI '])])
    code=re.sub('static R2_.*\n|fn rank2.*\n','',code.replace('0x220','0x248').replace('rank2() | ',''))
    write('src/rewards.rs',code)
    write('src/resources.rs','// All 51 slots use the same keys as GU row 60 inside em072_02.arc.\npub const RESOURCES:&[mhgu_sdk::monster::species::Resource]=&[];\n')
    row=(source/'mhgu_002/core_extras.bin').read_bytes()[48:95]
    assert len(row)==47 and U(row)==32 and U(row,9)==33
    assert tx['insectData'][0]==32
    c=lambda a:','.join(json.dumps(x,ensure_ascii=False) for x in a)
    write('native/insect.h','static const unsigned char insect[111]={'+','.join(map(str,row))+'};\nstatic const char *const langs[]={'+c(lang)+'};\nstatic const char *const names[]={'+c([tx['insectData'][1][l][0] for l in lang])+'};\n')
def spike_exit_pel(data):
    # XR uShell053 timeout creates em152_004 with group bit 1 only.
    import efl4u2gu as ef
    count,body=ef.pel_lists(data)[2]
    pos=0
    extra=None
    for _ in range(count):
        size=body[pos]
        st=pos+3+size
        pid=H(body,st+0x30)
        assert pid!=2303
        if pid==91:
            assert extra is None and body[pos+1:st-2]==rb'effect\efl\em\em152\em152_003'
            # Keep the world placement and colour flags from the standing spike.
            record=bytearray(body[st:st+160])
            struct.pack_into('<3f',record,0x20,1.,1.,1.)
            struct.pack_into('<H',record,0x30,2303)
            struct.pack_into('<I',record,0x48,2)
            extra=bytes([size])+rb'effect\efl\em\em152\em152_004'+body[st-2:st]+record
        pos=st+160
    assert pos==len(body) and extra and data.endswith(struct.pack('<I',count)+body)
    result=data[:-len(body)-4]+struct.pack('<I',count+1)+body+extra
    assert ef.pel_lists(result)[2]==(count+1,body+extra)
    return result

def enemy():
    path='arc/enemy/em072_02.arc'
    rows=arc(source/path)
    assert len(rows)==795
    shell_pel=r'effect\pel\em\em072_00u'
    assert sum(n==shell_pel and k==0x5a525c16 for n,k,_ in rows)==1
    final=[]
    for n,k,b in rows:
        if k==0x5a525c16 and n==shell_pel:
            b=spike_exit_pel(b)
        if k==0x33a84e14:
            b=bytearray(b)
            for off in range(28,346,4):struct.pack_into('<H',b,off,fmt.item(H(b,off)))
        final.append((n,k,bytes(b)))
    put(path,arcpack.build(final))
    loaded=arc(out/path)
    assert final==loaded
    elf=(lab/'abyssal-water-sdk-20261211/mhgu-mods/mhgu/main.elf').read_bytes()
    gu=bytearray(0x2000000)
    for i in range(H(elf,44)):
        typ,off,v,_,size=struct.unpack_from('<5I',elf,U(elf,28)+i*H(elf,42))
        if typ==1:gu[v:v+size]=elf[off:off+size]
    retail=dict(struct.iter_unpack('<II',gu[0x1597ea4:0x1597ea4+137*8]))
    assert retail[72]==60 and 584 not in retail
    host=struct.unpack_from('<51i',gu,U(gu,0x1732a68+60*4))
    types=(repo/'plugins/mhgu-sdk-runtime/src/species/custom.rs').read_text().split('const TYPES: [u32; 51] = [')[1].split('];')[0]
    types=[int(v,0) for v in types.strip().rstrip(',').split(',')]
    actual={(crc(n),k):(n,b) for n,k,b in loaded}
    audit=[];slots={}
    for i,f in enumerate(host):
        if f<0:audit.append(dict(slot=i,source='empty'));continue
        key=struct.unpack_from('<II',gu,0x15a0ce0+8*f)
        assert key[1]==types[i] and key in actual,(i,key)
        n,b=actual[key];slots[i]=b
        audit.append(dict(slot=i,source='GU 60',archive=path,member=n,type=hex(key[1]),bytes=len(b)))
    assert H(slots[0],6)==62 and slots[28][:3]==b'HTS' and slots[37][:3]==b'EMC'
    (work/'FILES.json').write_text(json.dumps(audit,indent=2))
    for i in [28,34,37]: (work/f'slot{i}.bin').write_bytes(slots[i])
    print('FILES',len(slots),'of',len(host),'nonempty, verified',len(loaded),'members')
    actions=list(csv.DictReader((lab.parent/'项目文档/黑冠龙/Moru-002-动作底表.csv').open(encoding='utf-8-sig')))
    assert len(actions)==len(set((a['cat'],a['act']) for a in actions))==70
    for a in actions:
        for field in ['mot0','mot1','mot2']:
            m=int(a[field].rstrip('u'),0)
            if not m and field!='mot0':continue
            lmt=slots[4+(m>>8)]
            assert (m&255)<H(lmt,6) and U(lmt,8+4*(m&255)),(a['cat'],a['act'],m)
    print('LMT',collections.Counter(a['kind'] for a in actions))
def quest():
    rows=arc(source/'loc/arc/quest/q0011585.arc')
    new=10011585
    names={'b_m20em072_00':'b_moru11585'}
    for n,k,d in rows:
        leaf=n.split('\\')[-1]
        if '0011585' in leaf:names[leaf]=leaf.replace('0011585',str(new))
        if k==0x5b3c302d:names[leaf]='rem_moru'+str(len(names))
    final=[]
    for n,k,d in rows:
        head,leaf=n.rsplit('\\',1);n=head+'\\'+names.get(leaf,leaf)
        b=bytearray(d)
        if k==0x1bbfd18e:
            assert U(b,12)==11585 and b[20]==20 and H(b,32)==H(b,100)==72
            struct.pack_into('<I',b,12,new)
            for i in (32,100):struct.pack_into('<H',b,i,584)
            b[214:219]=bytes(5)
            for i,l in enumerate(lang):
                o=223+20*i;assert U(b,o)==0x242bb29a
                b[o+4:o+20]=f'{new}_{l}'.encode().ljust(16,b'\0')
        elif k==0xe0bb1c:
            for i in range(12,len(b),20):
                q=fmt.cstr(b,i);newleaf=names.get(q,q)
                assert len(newleaf)<16
                b[i:i+16]=newleaf.encode().ljust(16,b'\0')
        elif k==0x242bb29a:
            start=41+U(d,36);assert U(d,24)==7 and len(d)==start+U(d,32)
            label=f'questData_{new}'.encode()
            b=bytearray(d[:40])+label+b'\0'+d[start:]
            struct.pack_into('<I',b,36,len(label))
        elif k==0x5b3c302d:b=fmt.patch_rewards(b)
        ext={0x1bbfd18e:'ext',0xe0bb1c:'qdl',0x242bb29a:'gmd'}.get(k)
        if ext:put(n.replace('\\','/')+'.'+ext,bytes(b))
        final.append((n,k,bytes(b)))
    path=f'loc/arc/quest/q{new}.arc'
    put(path,arcpack.build(final))
    assert len(final)==18 and arc(out/path)==final and [k for _,k,_ in rows[-9:]]==[k for _,k,_ in final[-9:]]
    jsonout('table/quest/moru.json',[dict(quest_id=new,star=14,group=[0,0,1],category='hub',unlock={'kind':'always'},required_species=584,icons=[6006])])
def equipment():
    gear.items(out,fmt,ts,tx,ids,namespace='moru')
    weapons={1:(219,'one','sld'),3:(219,'lan','sld'),6:(217,'lbg'),7:(220,'ken'),8:(218,'axe'),13:(215,'rod')}
    gear.equipment(source,out,fmt,fmt.M/'merged/tools/weapons4u.py',fmt.ROM/'loc/arc/resident.arc',ss,ts,tx,ids,namespace='moru',weapons=weapons,equipment_id=227,model_id=305)
    rel='table/equipment/weapon/moru/w13.json';j=readj(out/rel)
    insect=fmt.layouts(fmt.M/'merged/tools/weapons4u.py').base_layout(13).dec(ts[r'table\weapon13BaseData'][1][0])['mInsectType']
    assert insect==32
    j['equipments'][0]['element2']=insect
    jsonout(rel,j)
    path='arc/weapon/bug/033.arc';put(path,(source/path).read_bytes())
def av():
    atlas=tex.decode_gu(tex.parse((source/'mhgu_002/micon_hd.tex').read_bytes()))
    y,x=divmod(238-196,7);tile=atlas[y*144:(y+1)*144,x*144:(x+1)*144]
    assert tile.shape==(144,144,4) and tile[:,:,3].any()
    put('GUI/moru/species/em072_02.tex',tex.encode_gu(tile,'rgba8',1))
    path=lab/'vendor/MHGU-DE-upstream/tools/snd_bgm.py'
    tree=ast.parse(path.read_text('utf8'))
    ctx={'struct':struct,'zlib':zlib}
    exec(compile(ast.Module(body=[n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name in ('stqr_parse','stqr_build')],type_ignores=[]),str(path),'exec'),ctx)
    st=ctx['stqr_parse']((source/'mhgu_002/bgm_002.stqr').read_bytes())
    seq=bytearray(next(q for q in st['seqs'] if U(q)==0x9e9))
    stream=st['streams'][U(seq,92)];struct.pack_into('<I',seq,92,0)
    # Match Shen battle level without changing the encoded stream or loop.
    struct.pack_into('<f',seq,36,struct.unpack_from('<f',seq,36)[0]+6.0)
    data=ctx['stqr_build'](dict(head=st['head'],streams=[stream],seqs=[bytes(seq)]))
    assert b'bgm_em072_moru' in data
    put('sound/bgm/battle/bgm_moru.stqr',data)
    path='sound/bgm/battle/wav/bgm_em072_moru.opus';put(path,(source/path).read_bytes())
if __name__=='__main__':
    bindings();quest();enemy();equipment();av()
