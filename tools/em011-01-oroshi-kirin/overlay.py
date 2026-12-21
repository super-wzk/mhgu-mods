"""Convert the accepted G-only Oroshi delta into SDK content; no 002 loader."""
from pathlib import Path
import hashlib,os,sys,json,struct,re,zlib,collections
repo=Path(__file__).resolve().parents[2]
work=repo.parent
lab=Path(os.environ.get('OROSHI_LAB',work.parent)).resolve()
src=lab/'oroshi-next'
source=src/'runtime/mods/10-MHGU-SevenMonsters/romfs/nativeNX'
out=work/'overlay/romfs/nativeNX'
plugin=repo/'plugins/em011-01-oroshi-kirin'
sys.path[:0]=[str(Path(os.environ.get('OROSHI_FORMATS',lab/'molten-sdk-20261212/mhgu-mods/plugins/molten-tigrex'))),str(repo/'tools'),str(lab/'vendor/MHGU-DE-upstream/tools')]
import oroshi_gear as gear
import package as fmt,tex
from package import U,H,arc,arcpack
def crc(name):return zlib.crc32(name.encode())^0xffffffff
def put(path,b):
    f=out/path
    f.parent.mkdir(parents=True,exist_ok=True)
    f.write_bytes(b)
def write(n,b):(plugin/n).write_text(b,encoding='utf8',newline='\n')
def readj(p):return json.loads(p.read_text('utf8'))
def jsonout(n,obj):put(n,json.dumps(obj,ensure_ascii=False,indent=2).encode())
ids={3952:6049,3953:6050,3955:6051}
fmt.ITEM_IDS={**ids,3915:6021,3912:6018}
fmt.BRUTE_IDS={}
raw=(source/'mhgu_002/oroshi_kirin.bin').read_bytes()
assert raw[:4]==b'MH4P' and H(raw,4)==1 and H(raw,8)==267
ss={k.decode():raw[i:i+n] for k,i,n in struct.iter_unpack('<4sII',raw[32:32+H(raw,6)*12])}
ts={n:(i,r) for n,i,r in fmt.tables(ss['TBLA'])}
tx={n:(i,r) for n,i,r in fmt.texts(ss['TXTA'])}
lang=fmt.LANGS
def quest():
    rows=arc(source/'loc/arc/quest/q0011587.arc')
    new=10011587
    names={'b_m17em011_00':'b_oroshi11587'}
    for n,k,d in rows:
        leaf=n.split('\\')[-1]
        if '0011587' in leaf:names[leaf]=leaf.replace('0011587',str(new))
        if k==0x5b3c302d and leaf!='rem_191587':names[leaf]='rem_oro'+str(len(names))
    final=[]
    for n,k,d in rows:
        head,leaf=n.rsplit('\\',1);n=head+'\\'+names.get(leaf,leaf)
        b=bytearray(d)
        if k==0x1bbfd18e:
            assert U(b,12)==11587 and b[20]==17 and H(b,32)==H(b,100)==267
            struct.pack_into('<I',b,12,new)
            for i in (32,100):struct.pack_into('<H',b,i,267)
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
    assert len(final)==19 and arc(out/path)==final and [k for _,k,_ in rows[-9:]]==[k for _,k,_ in final[-9:]]
    jsonout('table/quest/oroshi.json',[dict(quest_id=new,star=14,group=[0,0,1],category='hub',unlock={'kind':'always'},required_species=267,icons=[6007])])

def bindings():
    name,code=fmt.regs([('TXTA',ss['TXTA']),('BUI2',ss['BUI4']),('BUI4',ss['BUI4'])])
    write('src/names.rs',name)
    code=re.sub('static R2_.*\n|fn rank2.*\n','',code.replace('0x220','0x10b').replace('rank2() | ',''))
    assert 'condition:20' in code and 'item:6051' in code and '0x10b' in code
    # The legacy formatter emits pre-mainline Group literals. Keep the checked-in Group::new binding.

def enemy():
    path='arc/enemy/em011_01.arc'
    rows=arc(source/path)
    assert len(rows)==638
    final=[(n,k,fmt.patch_hagi(d) if k==0x33a84e14 else d)for n,k,d in rows]
    put(path,arcpack.build(final))
    assert arc(out/path)==final
    elf=Path(os.environ.get('OROSHI_GU_ELF',repo/'mhgu/main.elf')).read_bytes()
    gu=bytearray(0x2000000)
    for i in range(H(elf,44)):
        typ,off,v,_,size=struct.unpack_from('<5I',elf,U(elf,28)+i*H(elf,42))
        if typ==1:gu[v:v+size]=elf[off:off+size]
    retail=dict(struct.iter_unpack('<II',gu[0x1597ea4:0x1597ea4+137*8]))
    assert 267 not in retail
    host=struct.unpack_from('<51I',gu,U(gu,0x1732a68+retail[11]*4))
    types=(repo/'plugins/mhgu-sdk-runtime/src/species/custom.rs').read_text().split('const TYPES: [u32; 51] = [')[1].split('];')[0]
    types=[int(v,0) for v in types.strip().rstrip(',').split(',')]
    enum=(repo/'crates/mhgu-sdk/src/monster/species/resources.rs').read_text().split('pub enum ResourceSlot {')[1].split('}')[0]
    # Preserve GU indices even when the SDK omits a native slot (35, 36).
    tags=[None]*51
    pos=0
    for tag,index in re.findall(r'^\s+(\w+)(?: = (\d+))?,',enum,re.M):
        if index:pos=int(index)
        assert tags[pos] is None
        tags[pos]=tag
        pos+=1
    assert len(tags)==51 and tags[46]=='Carve0'
    file=ss['FILE']
    actual={(crc(n),k):(n,b) for n,k,b in final}
    bindings=[];audit=[];slots={}
    for i,f in enumerate(struct.unpack_from('<51I',file,8)):
        if f==0xffffffff:
            assert host[i]==f,(i,host[i])
            audit.append(dict(slot=i,source='empty'));continue
        private=f>=U(file)
        if private:
            key=struct.unpack_from('<II',file,212+8*(f-U(file)))
        else:
            assert host[i]==f,(i,f,host[i])
            key=struct.unpack_from('<II',gu,0x15a0ce0+8*f)
        assert key[1]==types[i] and key in actual,(i,key,types[i])
        n,b=actual[key];slots[i]=b
        if private:
            assert tags[i]
            bindings.append('Resource { slot:ResourceSlot::%s, path:c%s },'%(tags[i],json.dumps(n)))
        audit.append(dict(slot=i,source='private' if private else 'GU row '+str(retail[11]),archive=path,member=n,type=hex(key[1]),bytes=len(b),sha256=hashlib.sha256(b).hexdigest()))
    shell=struct.unpack_from('<II',file,212+8*23)
    assert shell in actual and shell==(0x64d032b1,0x4aa69872)
    assert len(bindings)==29 and len(slots)==36 and slots[37][:3]==b'EMC'
    write('src/resources.rs','use mhgu_sdk::monster::species::{Resource,ResourceSlot};\npub const RESOURCES:&[Resource]=&[\n'+'\n'.join(bindings)+'\n];\n')
    (work/'FILES.json').write_text(json.dumps(dict(slots=audit,shell01=actual[shell][0],members=len(final),archive_sha256=hashlib.sha256((out/path).read_bytes()).hexdigest()),indent=2))
    print('FILES',len(slots),'of 51 verified, shell01',actual[shell][0])

def equipment():
    # Item 3954 is retired. Keep the two source blocks distinct on readback.
    material={i+j:v for n,i,rs in fmt.tables(ss['TBLA']) if n==r'table\itemData' for j,v in enumerate(rs)}
    local={i+j:{l:v[j] for l,v in rs.items()} for n,i,rs in fmt.texts(ss['TXTA']) if n=='itemData' for j in range(len(rs['eng']))}
    assert material.keys()==ids.keys()
    ts[r'table\itemData']=(3952,[material.get(i) for i in range(3952,3956)])
    tx['itemData']=(7904,{l:[local.get(i,{}).get(l)for i in range(7904,7912)] for l in lang})
    gear.items(out,fmt,ts,tx,ids,namespace='oroshi')
    weapons={0:(221,'two'),1:(220,'one','sld'),6:(218,'lbg'),8:(219,'axe'),11:(219,'sou_l','sou_r'),13:(216,'rod')}
    gear.equipment(source,out,fmt,lab/'vendor/MHGU-DE-upstream/tools/weapons4u.py',fmt.ROM/'loc/arc/resident.arc',ss,ts,tx,fmt.ITEM_IDS,namespace='oroshi',weapons=weapons,equipment_id=228,model_id=306)
    for n in weapons:
        rel=f'table/equipment/weapon/oroshi/w{n:02}.json'
        obj=readj(out/rel);e=obj['equipments'][0]
        if n in (1,6):
            assert e['id']==228
            e['id']=220
            jsonout(rel,obj)
        if n==11:
            assert e['creates'][0]['items']==[6051,6050,6021,6018] and e['creates'][0]['nums']==[7,3,3,6]
            assert (e['element'],e['element2'],e['levels'][0]['element_value2'])==(5,7,18)
        snd=f"arc/weapon/w{n:02}/snd/{e['sound_request']:03}.arc"
        if n==13:assert (fmt.ROM/snd).exists()
        else:put(snd,(source/snd).read_bytes())
    class Armor:
        def source(self,path):return path.read_bytes()
        def emit(self,name,b,_):put(name,b)
        def json(self,name,value):jsonout(name,value)
    fmt.T=source.parents[1]
    armor(Armor(),list(ss.items()),{n:d for n,_,d in arc(fmt.ROM/'loc/arc/resident.arc')})
    atlas=tex.decode_gu(tex.parse((source/'mhgu_002/micon_hd.tex').read_bytes()))
    y,x=divmod(239-196,7);tile=atlas[y*144:(y+1)*144,x*144:(x+1)*144]
    assert tile.shape==(144,144,4) and tile[:,:,3].any()
    put('GUI/oroshi/species/em011_01.tex',tex.encode_gu(tile,'rgba8',1))
    print('equipment 6 G weapons, 10 Z armor, 3 items')
from package import tables,texts,item,localized
def armor(a,ss,resident):
    tbl={n:rs for k,b in ss if k=='TBLA' for n,i,rs in tables(b)}
    textbase,text=next((base,rs) for k,b in ss if k=='TXTA' for n,base,rs in texts(b) if n=='armorSeriesData')
    series=tbl[r'table\armorSeriesData']
    growth=resident[r'table\armorBuildData']
    out=[]
    def recipe(row,create):
        step=4 if create else 3
        d=dict(items=[item(H(row,10+step*k)) for k in range(4)],nums=[row[12+step*k] for k in range(4)],
               category=H(row,10+4*step),rank=H(row,12+4*step),
               pieces=[item(H(row,14+4*step+4*k)) for k in range(3)],
               piece_nums=[H(row,16+4*step+4*k) for k in range(3)])
        if create:d.update(display_flag=H(row,8),keys=[row[13+4*k] for k in range(4)])
        return d
    for index,b in enumerate(series):
        old=U(b);model=H(b,11);key=6500+index
        def member(row):return old in struct.unpack_from('<4H',row)
        defense=b[106];levels=[]
        procs={H(row,8):row for row in tbl[r'table\armorProcessA00'] if member(row)}
        for lv in range(1,b[104]+b[105]+1):
            d=dict(defense=defense,limit=lv>b[104])
            if lv<b[104]+b[105]:
                d['upgrade_recipe']=recipe(procs[lv+1],False)
                defense+=growth[8+20*b[107]+lv-1]
            levels.append(d)
        for part,partname in enumerate(('helm','body','arm','wst','leg')):
            assert b[6+part]
            skills=[list(struct.unpack_from('<Hb',b,28+15*part+3*k)) for k in range(5) if H(b,28+15*part+3*k)]
            base=10*old-textbase+part
            record=next(row for row in tbl[f'table\\armorCreateA{part:02}'] if member(row))
            d=dict(id=key,part=part,sort_id=key,rarity=b[103],price=U(b,17),
                   male_wearable=bool(b[13]),female_wearable=bool(b[14]),blade_wearable=bool(b[15]),gunner_wearable=bool(b[16]),
                   unique_resist=b[21],unique_resist_id=b[22],resistances=list(struct.unpack_from('<5b',b,23)),
                   symbol_color=b[113],male_color=list(b[114:117]),female_color=list(b[117:120]),
                   male_sound=list(b[120:123]),female_sound=list(b[123:126]),gimmick_display_type=b[126],
                   name=localized(text,base),details=localized(text,base+5),skills=skills,slots=b[108+part],
                   levels=levels,forge_recipe=recipe(record,True),archive={},model={})
            for letter,gender in [('m','male'),('f','female')]:
                path=fmt.T/f'romfs/nativeNX/arc/player/com/{letter}/{model:03}/{partname}.arc'
                data=a.source(path);entries=arcpack.read(data)[1]
                archive=f'arc/player/oroshi/{letter}/{key}/{partname}'
                a.emit(archive+'.arc',data,str(path))
                d['archive'][gender]=archive.replace('/','\\')
                for field,kind in [('model',0x58a15856),('chain',0x66c89ed2)]:
                    found=[n for n,h,x in entries if h==kind]
                    if not found and field=='chain':continue
                    assert len(found)==1,(path,field,found)
                    d.setdefault(field,{})[gender]=found[0]
            out.append(d)
    a.json('table/equipment/armor/oroshi.json',dict(equipments=out))

if __name__=='__main__':
    bindings();enemy();quest();equipment()
