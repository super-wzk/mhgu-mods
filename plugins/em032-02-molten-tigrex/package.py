import json,struct,re,hashlib,sys,zlib,ast,types
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))
ROOT=Path(__file__).resolve().parent
SDK=ROOT.parents[1]
ITEM_IDS={3071+i:6400+i for i in range(12)}
LANGS=('eng','fre','ger','ita','spa','chT','chS')
U=lambda b,p=0:struct.unpack_from('<I',b,p)[0]
H=lambda b,p=0:struct.unpack_from('<H',b,p)[0]
SHA=lambda b:hashlib.sha256(b).hexdigest()
def arc(f):return arcpack.read(f.read_bytes())[1]

def cstr(b, p): return b[p:b.index(0,p)].decode('utf8')
def sections(b):
    assert b[:4] == b'MH4P' and H(b,4)==2
    return [(tag.decode(), b[p:p+n]) for tag,p,n in struct.iter_unpack('<4sII',b[32:32+12*H(b,6)])]
def tables(b):
    for i in range(U(b)):
        name,flags,alloc,free,ctor,parse,ms,fs,base,n,p=struct.unpack_from('<6I2H3I',b,4+40*i)
        yield cstr(b,name),base,[b[p+j*fs:p+(j+1)*fs] for j in range(n)]
def texts(b):
    for i in range(U(b)):
        name,base,n,p=struct.unpack_from('<4I',b,4+16*i)
        yield cstr(b,name),base,{lang:[cstr(b,U(b,p+4*(l*n+j))) for j in range(n)] for l,lang in enumerate(LANGS)}
def layouts(path):
    tree=ast.parse(path.read_text(encoding='utf8'))
    keep={'Layout','base_layout','level_layout','CREATE','PROCESS'}
    nodes=[x for x in tree.body if isinstance(x,(ast.FunctionDef,ast.ClassDef)) and x.name in keep
           or isinstance(x,ast.Assign) and any(isinstance(t,ast.Name) and t.id in keep for t in x.targets)]
    m=types.ModuleType('released_weapon_layouts');m.struct=struct
    exec(compile(ast.Module(body=nodes,type_ignores=[]),str(path),'exec'),m.__dict__)
    return m
BRUTE_IDS={3063+i:6420+i for i in range(8)}
def item(i): return BRUTE_IDS.get(i,ITEM_IDS.get(i,i))
def localized(text, index): return {l:v[index] for l,v in text.items()}
def signed(i): return i if i<128 else i-256

class Assembly:
    def __init__(self,args):
        self.args=args;self.nx=args.output/'romfs/nativeNX';self.files={};self.sources={};self.audit={}
    def emit(self,path,data,source=None):
        from custom_stage_ui import localized_ui
        data = localized_ui(path, data, 54)
        path=Path(path);assert not path.is_absolute() and '..' not in path.parts
        p=self.nx/path;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(data)
        self.files[path.as_posix()]=dict(bytes=len(data),sha256=SHA(data),source=source)
    def source(self,p):
        b=p.read_bytes();self.sources[str(p)]=dict(bytes=len(b),sha256=SHA(b));return b
    def json(self,path,value):self.emit(path,(json.dumps(value,ensure_ascii=False,indent=2)+'\n').encode())

def export_items(a,ss,ids=ITEM_IDS,stem='molten'):
    found={};tx=None
    for tag,b in ss:
        if tag=='TBLA':
            for name,base,rows in tables(b):
                if name=='table\\itemData':
                    found.update({base+i:r for i,r in enumerate(rows) if base+i in ids})
        if tag=='TXTA':
            for name,base,rows in texts(b):
                if name=='itemData':tx=(base,rows)
    assert len(found)==len(ids) and tx
    out=[]
    for old,new in ids.items():
        r=found[old];base,text=tx
        # Reuse the accepted 44-byte serialized rItemData layout, not runtime offsets.
        out.append(dict(id=new,name=localized(text,2*old-base),description=localized(text,2*old-base+1),
            rarity=r[5],max_carry=r[6],sort_id=H(r,7),icon_type=r[16],icon_color=r[17],se_type=r[18],
            sell_price=U(r,19),buy_price=U(r,23),category_value=r[27],category_types=list(struct.unpack_from('<8H',r,28)),
            item_type=r[4],account=bool(r[9]),supply=bool(r[10]),eatable=bool(r[11]),show_window=bool(r[12]),
            appraise=bool(r[13]),chougou=bool(r[14]),infinity=bool(r[15])))
    a.json(f'table/item/{stem}.json',dict(items=out));a.audit[stem+'_items']=[dict(old_id=i,new_id=n) for i,n in ids.items()]

def patch_hagi(b):
    b=bytearray(b)
    # Released hagi4u.py: 26-byte header, 80 packed BBH entries.
    assert len(b)==346 and b[:4]==bytes.fromhex('03011214')
    for at in range(26,346,4):
        if H(b,at)!=0xffff:struct.pack_into('<H',b,at+2,item(H(b,at+2)))
    return bytes(b)

def patch_rewards(b,resolve=item):
    b=bytearray(b);assert len(b)>=24
    pos=24
    for k in range(8):
        count=b[9+2*k]
        if not count:continue
        for j in range(count):
            at=pos+4*j;struct.pack_into('<H',b,at,resolve(H(b,at)))
        pos+=4*(count+1)
    assert pos<=len(b)
    return bytes(b)

def source_fingerprint():
    files=[ROOT/'build.rs',*(ROOT/'src').rglob('*'),*(ROOT/'native').rglob('*')]
    h=0xcbf29ce484222325
    for path in sorted((p for p in files if p.is_file()),key=lambda p:p.relative_to(ROOT).as_posix()):
        for b in path.relative_to(ROOT).as_posix().encode()+b'\0'+path.read_bytes()+b'\0':
            h=((h^b)*0x100000001b3)&0xffffffffffffffff
    return f'{h:016x}'

def bindings(a,ss,rows):
    # Resolve the same 51 fields used by GU. Only native overrides are registered.
    elf=a.args.gu_elf.read_bytes()
    mem=bytearray(0x2000000);end=0
    for i in range(H(elf,44)):
        typ,off,v,_,size=struct.unpack_from('<5I',elf,U(elf,28)+i*H(elf,42))
        if typ==1:
            mem[v:v+size]=elf[off:off+size]
            end=max(end,v+size)
    image=mem[:end]
    assert SHA(image)=='24c208c395c65727b21b5fa91af8381396e70cf421b0fcfee0345d8743298110'
    retail=dict(struct.unpack_from('<II',mem,0x1597ea4+8*i) for i in range(137))
    row=retail[0x20]
    assert row==27 and retail[0x25]==31 and U(mem,0x17bf818+75*4)==0x70028
    host=struct.unpack_from('<51i',mem,U(mem,U(mem,0x1839618)+row*4))
    a.audit['gu_main_sha256']=SHA(image)
    f=dict(ss)['FILE'];first=U(f);extras=list(struct.iter_unpack('<II',f[212:]))
    assert len(extras)==U(f,4)==23
    names={((zlib.crc32(n.encode())^0xffffffff),h):n for n,h,b in rows}
    donor={(n,h) for n,h,b in arc(ROM/'arc/enemy/em032_00.arc')}
    types=(SDK/'plugins/mhgu-sdk-runtime/src/species/custom.rs').read_text().split('const TYPES: [u32; 51] = [')[1].split('];')[0]
    types=[int(v,0) for v in types.strip().rstrip(',').split(',')]
    labels=(SDK/'crates/mhgu-sdk/src/monster/species/resources.rs').read_text().split('enum ResourceSlot {')[1].split('}')[0]
    ids={};j=0
    for n,index in re.findall(r'^\s*(\w+)\s*(?:=\s*(\d+))?,',labels,re.M):
        if index:j=int(index)
        ids[j]=n;j+=1
    out=['use mhgu_sdk::monster::species::{Resource,ResourceSlot};','pub static RESOURCES:&[Resource]=&[']
    audit=[]
    for i,x in enumerate(struct.unpack_from('<51i',f,8)):
        if x<first:assert x==host[i]
        if x<0:
            audit.append(dict(slot=i,source='empty'));continue
        key=extras[x-first] if x>=first else struct.unpack_from('<II',mem,0x15a0ce0+x*8)
        n=names[key];assert types[i]==key[1],(i,n)
        if x>=first:out.append('    Resource { slot:ResourceSlot::%s, path:c%s },'%(ids[i],json.dumps(n)))
        else:assert (n,key[1]) in donor
        audit.append(dict(slot=i,path=n,kind=hex(key[1]),source='override' if x>=first else 'host'))
    out.append('];')
    for slot in audit:
        if slot['source']=='empty':continue
        slot['archive']='arc/enemy/em032_02.arc'
        slot['bytes']=next(len(b) for n,k,b in rows if n==slot['path'] and k==int(slot['kind'],16))
        assert slot['bytes']>0
    a.audit['resources']=audit
    a.audit['shells']=[names[k] for k in extras[20:]]
    assert extras[20:]==[(h,0x4aa69872) for h in (0xa4e3035f,0xe72ea4c,0x2ab1d738)]
    return '\n'.join(out)+'\n'

def regs(ss):
    names=next(rows for k,b in ss if k=='TXTA' for n,base,rows in texts(b) if n=='monsterName')
    text=[names[l][0] for l in LANGS]
    slots=[text[0],*text[:5],text[0],*text[5:]]
    name='use mhgu_sdk::monster::species::SpeciesName;\npub const NAME:SpeciesName=SpeciesName::Localized(['+','.join('Some(c'+json.dumps(x,ensure_ascii=False)+')' for x in slots)+']);\n'
    out=['use mhgu_sdk::monster::{MonsterKind,rewards::{self,Entry,Group}};']
    for rank in [2,4]:
        b=dict(ss)['BUI'+str(rank)]
        count=U(b);p=8+((2*count+3)&~3)
        groups=[]
        for i in range(count):
            entries=[]
            for j in range(b[8+count+i]):
                chance,num,key=struct.unpack_from('<BBH',b,p);p+=4
                entries.append('Entry{chance:%d,count:%d,item:%d}'%(chance,num,item(key)))
            assert b[p]==255;p+=4
            out.append('static R%d_%d:&[Entry]=&[%s];'%(rank,i,','.join(entries)))
            groups.append('Group::new(%d, R%d_%d)'%(b[8+i],rank,i))
        out.append('fn rank%d()->i32{rewards::register(MonsterKind(0x220),%d,&[%s]).map_or(-1, |_| 0)}'%(rank,rank,','.join(groups)))
    out.append('pub fn register()->i32{rank2() | rank4()}')
    return name,'\n'.join(out)+'\n'

def dual_item(i):
    # Lucent SDK items 6000..6005. The second reward group uses Molten IDs.
    return 6000+i-3600 if 3600<=i<3606 else item(i)

def quests(a,arcpack):
    manifests=[]
    for old,board,stars in [(1065,'village',10),(10793,'hub',7),(10794,'hub',7),(11375,'hub',14),(11502,'hub',14)]:
        dual=old==11502
        new=10000000+old
        src=V/f'loc/arc/quest/q{old:07}.arc';rows=arcpack.read(a.source(src))[1]
        oldid=f'{old:07}';newid=str(new);renames={}
        for name,kind,b in rows:
            leaf=name.rsplit('\\',1)[-1]
            if oldid in leaf:renames[leaf]=leaf.replace(oldid,newid)

            elif kind==0x2553701d and leaf!='b_m00em000_00':
                if dual:renames[leaf]={'b_du021_037':'b_11502_037','b_du021_032':'b_11502_032'}[leaf]
                else:renames[leaf]=f'b_mt{new}'
            elif kind==0x5b3c302d and leaf!='rem_000000':renames[leaf]=f'rem_t{new%100000:05}{len([v for v in renames.values() if v.startswith("rem_")])}'
        newrows=[]
        for name,kind,data in rows:
            leaf=name.rsplit('\\',1)[-1];name=name.rsplit('\\',1)[0]+'\\'+renames.get(leaf,leaf)
            b=bytearray(data)
            if kind==0x1bbfd18e:
                assert U(b,12)==old and b[20]==(17 if dual else 18)
                # EXT has five packed 13-byte main-monster records (GU
                # 37539C -> 3AADCC). Preserve all non-species fields.
                targets=(0x225,0x220) if dual else (0x220,)
                if dual:assert b[29]==1 and b[31]==b[36]==1
                for i,species in enumerate(targets):
                    at=100+13*i
                    assert H(b,32+5*i)==species and H(b,at)==(species&255)
                    struct.pack_into('<H',b,at,species)
                assert all(H(b,100+13*i)==0 for i in range(len(targets),5))
                struct.pack_into('<I',b,12,new);b[20]=50 if dual else 54;b[214:219]=bytes(5)
                for i,lang in enumerate(LANGS):
                    off=0xdf+20*i;assert U(b,off)==0x242bb29a
                    raw=f'{new}_{lang}'.encode();b[off+4:off+20]=raw.ljust(16,b'\0')
            elif kind==0x00e0bb1c:
                for off in range(8,len(b),20):
                    oldleaf=cstr(b,off+4);newleaf=renames.get(oldleaf,oldleaf)
                    assert len(newleaf)<16;b[off+4:off+20]=newleaf.encode().ljust(16,b'\0')
            elif kind==0x242bb29a:
                count,length,nlen=struct.unpack_from('<I4xII',b,24);start=41+nlen
                assert count==7 and len(b)==start+length
                label=f'questData_{new}'.encode();b=bytearray(b[:40])+label+b'\0'+data[start:]
                struct.pack_into('<I',b,36,len(label))
            elif kind==0x5b3c302d:b=bytearray(patch_rewards(b,dual_item if dual else item))
            newrows.append((name,kind,bytes(b)))
            extension={0x1bbfd18e:'ext',0x00e0bb1c:'qdl',0x242bb29a:'gmd'}.get(kind)
            if extension:a.emit(name.replace('\\','/')+'.'+extension,b,str(src))
        a.emit(f'loc/arc/quest/q{new}.arc',arcpack.build(newrows),str(src))
        manifests.append(dict(quest_id=new,category=board,star=stars,group=[0,0,int(stars==14)],required_map=50 if dual else 54,
                              unlock={'kind':'always'},required_species=list(targets) if dual else 0x220,
                              icons=[6000,6400] if dual else [6400]))
    a.json('table/quest/molten.json',manifests)

def map_name(name):
    return re.sub(r'(?<![A-Za-z0-9])m18(?=[dan\\_]|$)','m54',name).replace('map18','map54').replace('pec_m18','pec_m54').replace('snd_m18','snd_m54').replace('bgm_m18','bgm_m54').replace('snd_fs_ase18','snd_fs_ase54')
def map_payload(b):
    # Only zero-terminated printable resource path fields. Geometry, fog and
    # lighting numerics are not searched or rewritten.
    def change(m):
        s=m.group().decode('ascii');return map_name(s).encode('ascii')
    return re.sub(rb'[A-Za-z0-9_\\/.-]{4,}\x00',change,b)
def hide_highlight(gui, size):
    # Same native template and Vec4 layout as mhfz-stage-port::hide_sanctuary_gui_highlight.
    out = bytearray(gui)
    start, end = U(gui, 0x114), U(gui, 0x104)
    pattern = struct.pack('<8f', *size, 0, 0, 255, 255, 100, 150)
    matches = [i for i in range(start, end - 31, 16) if out[i:i+32] == pattern]
    assert len(matches) == 1
    i = matches[0]
    out[i:i+16] = bytes(16)
    out[i+28:i+32] = bytes(4)
    return bytes(out)


def attach_tower_sky(rows):
    # STG2 suppresses the extra -a00 scheduler. Keep its model and animated
    # light together in the area filter, preserving their original 1200 cycle.
    import sdl
    fi,= [i for i,(n,k,b) in enumerate(rows) if k==0x4c0db839 and n.endswith('-f')]
    ai,= [i for i,(n,k,b) in enumerate(rows) if k==0x4c0db839 and n.endswith('-a00')]
    f=sdl.parse(rows[fi][2]); sky=sdl.parse(rows[ai][2])
    classes=[0x45a468ee,0x49a43f8e]
    assert [o[2] for o in sdl.objects(sky)]==classes
    assert f['ver']==sky['ver']==22 and f['frames']==5*sky['frames']
    path,=sdl.values(sky,sky['ents'][2])
    assert all((path,t) in {(n,k) for n,k,b in rows} for t in (0x58a15856,0x2749c8a8))
    delta=len(f['ents'])-1
    strings=sdl.add_string(f,sky['strings'])
    for old in sky['ents'][1:]:
        e=old.copy()
        e['name_off']+=strings
        if e['kind']!=2:
            e['parent']+=delta
            if e['kind']==13:e['values']=struct.pack('<I',U(e['values'])+strings)
            if e['kind']==12:assert e['values']==bytes(4)
            if len(e['times'])>1:
                e['times']=[t+loop*sky['frames'] for loop in range(5) for t in e['times']]
                e['values']*=5
        f['ents'].append(e)
    raw=sdl.build(f)
    check=sdl.parse(raw)
    assert sdl.values(check,check['ents'][2+delta])==[path]
    assert [o[2] for o in sdl.objects(check)[-2:]]==classes
    rows[fi]=(rows[fi][0],0x4c0db839,raw)
    rows.pop(ai)
    return path

def stage(a, arcpack):
    # MH4U 0x656fe0 and the map-com payload use a 30000-unit overview.
    # The two 4U detail transforms are read from the actual stage-7 table.
    import numpy as np
    from PIL import Image
    sys.path.insert(0,str(a.args.tex_tools))
    import tex
    rom=a.args.mh4u_memory.read_bytes()
    rec=U(rom,0xeebe0c+24*7+12-0x100000)-0x100000
    detail=[struct.unpack_from('<fhh',rom,rec+i*8) for i in range(2)]
    old_centers=[(128+2*x,128+2*y) for _,x,y in detail]
    old_scales=[z for z,x,y in detail]
    ratio=1.0
    shift_z=0
    new_centers = [(148, 144), (132, 136)]
    old_scales = [1.5, 1.2]
    new_scales = [2.8, 1.9]
    art_scales = [new_scales[i]/old_scales[i] for i in range(2)]
    map_scales = [round(10000 * n / (o * r)) for n, o, r in zip(new_scales, old_scales, art_scales)]


    for rel in ['arc/stage/m54d/a00.arc','arc/stage/m54d/a01.arc','arc/stage/m54d/m54d.arc','loc/arc/stage/map_com/m54.arc']:
        src=MP/rel.replace("m54","m31");rows=arcpack.read(a.source(src))[1]
        out=[]
        for name,kind,data in rows:
            data = map_payload(data)
            if kind == 0x167dbbff:
                # STQR v8 stream rows contain source m31 names. Use the emitted loose paths.
                stream, = struct.unpack_from('<I', data, 32)
                out_bank=bytearray(data)
                for index in range(2):
                    at, = struct.unpack_from('<I',data,stream+36*index)
                    raw=data[at:data.index(b'\0',at)]
                    assert raw.endswith(f'm31a0{index}d'.encode())
                    out_bank[at:at+len(raw)]=f'sound\\bgm\\m54a0{index}d'.encode().ljust(len(raw),b'\0')
                data=bytes(out_bank)
            if kind==0x0947f3c8 and name==r'enemy\area_patrol\_map18':
                # The archive key uses 54. GU 5B70C/5B760 and 69E6F0
                # compare the actor map (two-area carrier 16), area and index.
                import xfs
                obj=xfs.parse(data)
                patrol=[e for e in xfs.walk(obj) if 'mMapNo' in e]
                assert [(e['mMapNo'],e['mAreaNo'],e['mIndex']) for e in patrol]==[(18,1,i) for i in (0,1,51)]
                for e in patrol:e['mMapNo']=16
                patched=xfs.build(data,obj)
                assert len(patched)==len(data) and [(i,j) for i,j in zip(data,patched) if i!=j]==[(18,16)]*3
                data=patched
            if kind == 0x6ff78212:
                assert len(data) == 48 and U(data,4) == 2
                data = bytearray(data)
                for area in range(2):
                    pos = 8+20*area
                    x,z,scale = struct.unpack_from('<iih',data,pos)
                    assert scale == 10000
                    struct.pack_into('<iih',data,pos,x,z+shift_z,map_scales[area])
                data = bytes(data)
            out.append((map_name(name),kind,data))
        assert len({(n,t)for n,t,b in out})==len(out)
        if rel=='arc/stage/m54d/a01.arc':
            a.audit['sky_in_area_filter']=attach_tower_sky(out)
        packed=arcpack.build(out)
        if rel=='loc/arc/stage/map_com/m54.arc':
            import xfs
            blob,=[b for n,k,b in arcpack.read(packed)[1] if k==0x0947f3c8 and n==r'enemy\area_patrol\_map54']
            keys=[(e['mMapNo'],e['mAreaNo'],e['mIndex']) for e in xfs.walk(xfs.parse(blob)) if 'mMapNo' in e]
            assert keys==[(16,1,i) for i in (0,1,51)]
            a.audit['patrol_map_area_index']=keys
        a.emit(rel,packed,str(src))

    def transform(data, source_center, dest_center, scale):
        decoded = tex.decode(data)
        assert decoded.shape == (256,256,4)
        # Pillow samples target coordinates in the source texture.
        image = Image.fromarray(decoded).convert('RGBa')
        inv = 1/scale
        coeff = (inv,0,source_center[0]-dest_center[0]*inv,
                 0,inv,source_center[1]-dest_center[1]*inv)
        image = image.transform((256,256),Image.Transform.AFFINE,coeff,
                                resample=Image.Resampling.BICUBIC).convert('RGBA')
        return tex.encode_gu(np.asarray(image),fmt='rgba8',mips=1)

    count = 0
    for lang in LANGS:
        for area in (None,0,1):
            if area is None:
                orig = MP/lang/f'arc/stage/map_com/m31_{lang}.arc'
                template = ROM/lang/f'arc/stage/map_com/m16_{lang}.arc'
                src_tag,template_tag,target_tag = 'map_18dn','map_16dn','map_54dn'
                image_center, dest_center, scale = (128,128),(128,128),ratio
                target = f'{lang}/arc/stage/map_com/m54_{lang}.arc'
                highlight = (116,88)
            else:
                orig = MP/lang/f'arc/stage/mapUI/m31d/a{area:02}_ui_{lang}.arc'
                template = ROM/lang/f'arc/stage/mapUI/m16d/a00_ui_{lang}.arc'
                src_tag,template_tag,target_tag = f'm18a{area:02}dn','m16a00dn',f'm54a{area:02}dn'
                image_center,dest_center = old_centers[area],new_centers[area]
                scale = new_scales[area]*10000/(old_scales[area]*map_scales[area])
                target = f'{lang}/arc/stage/mapUI/m54d/a{area:02}_ui_{lang}.arc'
                highlight = (46,46)
            original=arcpack.read(a.source(orig))[1]
            art=[data for name,kind,data in original if kind==0x241f5deb and src_tag in name]
            assert len(art)==1
            pixels=transform(art[0],image_center,dest_center,scale)
            result=[]
            for name,kind,data in arcpack.read(a.source(template))[1]:
                if kind==0x241f5deb and template_tag in name:
                    data=pixels
                if kind==0x22948394 and '\\m16\\' in name:
                    data=hide_highlight(data,highlight)
                def rename(value):
                    return value.replace(template_tag,target_tag).replace('map16dn','map54dn').replace('m16','m54')
                name=rename(name)
                if kind==0x22948394:
                    # All replacements are fixed width for GUI string offsets.
                    data=data.replace(template_tag.encode(),target_tag.encode()).replace(b'map16dn',b'map54dn').replace(b'm16',b'm54')
                result.append((name,kind,data))
            assert sum(kind==0x22948394 and '\\m54\\' in name for name,kind,_ in result)==1
            a.emit(target,arcpack.build(result),str(template));count+=1
    for sound in (MP/'sound/bgm').glob('m31*.opus'):
        a.emit('sound/bgm/'+sound.name.replace('m31','m54'),a.source(sound),str(sound))
    a.audit['stage_ui_archives']=count
    a.audit['stage_ui_projection']={'carrier':16,'source':18,'overview_scale':ratio,
        'overview_offset_z':shift_z,'detail_map_scales':map_scales,
        'detail_source_centers':old_centers,'detail_target_centers':new_centers}


def export_equipment(a,ss,lay,resident,kinds,standalone):
    tbl={name:(base,rows) for tag,b in ss if tag=='TBLA' for name,base,rows in tables(b)}
    txt={name:(base,rows) for tag,b in ss if tag=='TXTA' for name,base,rows in texts(b)}
    kb=next(b for tag,b in ss if tag=='KIRX')
    kirx={(nn,no,lv):(kt,list(bounds)) for nn,no,lv,kt,*data in
          [struct.unpack_from('<4B8H',kb,4+20*i) for i in range(U(kb))] for bounds in [data[:7]]}
    audit=[]
    for kind in kinds:
        base,records=tbl[f'table\\weapon{kind:02}BaseData'];ids=range(base,base+len(records))
        bases=[lay.base_layout(kind).dec(r) for r in records]
        levels=[lay.level_layout(kind).dec(r) for r in tbl[f'table\\weapon{kind:02}LevelData'][1]]
        creates=[lay.CREATE.dec(r) for r in tbl[f'table\\weaponCreateW{kind:02}'][1]]
        processes=[lay.PROCESS.dec(r) for r in tbl[f'table\\weaponProcessW{kind:02}'][1]]
        textbase,text=txt[f'weapon{kind:02}MsgData'];out=[]
        mapping={old:186+i for i,old in enumerate(ids)}
        def ingredient(n):
            if standalone and 3055<=n<=3062:n+=8
            return item(n)
        def recipe(r,create=False):
            d=dict(level=r['mLv'],items=[ingredient(r[f'mItem[{k}]']) for k in range(4)],
                   nums=[r[f'mNum[{k}]'] for k in range(4)],category=r['mCategory'],rank=r['mRank'],
                   pieces=[ingredient(r[f'mPiece[{k}]']) for k in range(3)],piece_nums=[r[f'mPieceNum[{k}]'] for k in range(3)])
            if create:d.update(display_flag=r['mDispFlag'],keys=[r[f'mKey[{k}]'] for k in range(4)])
            return d
        for i,(old,b) in enumerate(zip(ids,bases)):
            assert b['mIndex']==old and b['mMaxLv']==1
            oldmodel=b['mModelID']
            source=V/f'arc/weapon/w{kind:02}/{oldmodel:03}.arc'
            rows=arcpack.read(a.source(source))[1]
            # Keep accepted model names and internal MRL hashes; SDK resolves them by
            # explicit archive/model overrides. Equipment ID and model key are distinct.
            archive=f'arc/weapon/molten/w{kind:02}/{oldmodel:03}.arc'
            if archive not in a.files:a.emit(archive,source.read_bytes(),str(source))
            models=[n for n,t,b in rows if t==0x58a15856]
            # Use GU's original primary/offhand naming, not ARC directory order.
            prefixes={0:('two',''),1:('one','sld'),2:('ham',''),3:('lan','sld'),4:('hbg',''),6:('lbg',''),
                      7:('ken','saya'),8:('axe',''),9:('gun','sld'),10:('bow','ya'),11:('sou_l','sou_r'),12:('hue','')}
            def model(prefix):
                if not prefix:return None
                found=[n for n in models if n.rsplit('\\',1)[-1]==f'{prefix}{oldmodel:03}']
                assert len(found)==1,(kind,prefix,len(found));return found[0]
            primary,offhand=map(model,prefixes[kind])
            pwlkey=f'weapon\\w{kind:02}\\pwl\\pl_w{kind:02}'
            if pwlkey in tbl:
                pb,pr=tbl[pwlkey];assert pb==oldmodel and len(pr)==1
                mot,disp,carry,*params=struct.unpack('<3I4B',pr[0])
            else:
                pw=resident[pwlkey]
                assert oldmodel<U(pw,4),(kind,oldmodel,U(pw,4))
                mot,disp,carry,*params=struct.unpack_from('<3I4B',pw,8+16*oldmodel)
            d=dict(id=mapping[old],model_id=310+(oldmodel!=bases[0]["mModelID"]),sound_request=b['mSrqrNo'],sound_material=b['mSndMaterial'],
                   limit_level=b['mMaxLvForLimit'],rarity=b['mRare'],price=b['mPrice'],price_change_level=b['mPriceChangeLv'],
                   element=b.get('mElement',b.get('mElement1',0)),element2=b.get('mElement2',b.get('mBinType',b.get('mShootType',0))),
                   color_index=b['mColorIndex'],sort_id=b['mSortID'],named=b['mNamed'],special_skill=b['mSpecialSkill'],
                   archive=archive[:-4].replace('/','\\'),model=primary,
                   pwl=dict(gmk_mot_no=mot,disp_type=disp,carry_type=carry,sub_param=params))
            if offhand:d['offhand_model']=offhand
            for key,index in [('name',0),('details',1),('final_name',2),('final_details',3),('limit_name',4),('limit_details',5)]:
                d[key]=localized(text,old*6-textbase+index)
            d['levels']=[]
            for r in levels:
                if r['mNo']!=old:continue
                lv=dict(level=r['mLevel'],attack=r['mAttack'],defense=r['mDefense'],affinity=signed(r['mAffinity']),slots=r['mSlotCount'])
                if kind in (4,6):
                    lv.update(deviation=r['mBure'],reload_speed=r['mReloadSpeed'],recoil=r['mRecoil'],
                        special_shots=[r[f'{"mDownShot" if kind==4 else "mQuickShot"}[{j}]'] for j in range(5)])
                    for key,oldkey,n in [('unique_shell','mUniqueShell',5),('unique_have_shell_count','mUniqueHaveShellCount',5),
                        ('unique_shell_count','mUniqueShellCount',5),('load_shell_count','mLoadShellCount',33),('load_enable_shell','mLoadEnableShell',33)]:
                        lv[key]=[r[f'{oldkey}[{j}]'] for j in range(n)]
                elif kind==10:
                    lv.update(element_value=r['mElementValue'],arc_shot=r['mKyoku'],charge_levels=r['mTameDankai'],
                        charge_shots=[r[f'mCShotKind[{j}]'] for j in range(4)],coatings=[r[f'mLoadEnableBottle[{j}]'] for j in range(12)])
                else:
                    kt=r['mKireType'];override=kirx.get((kind,old,r['mLevel']))
                    lv.update(sharpness_type=kt,sharpness_level=r['mKireLevel'],
                        element_value=r.get('mElementValue',r.get('mElementValue1',0)),
                        element_value2=r.get('mElementValue2',r.get('mBinElementValue',r.get('mShootLevel',r.get('mFueMusicType',0)))))
                    if override:
                        assert kt==override[0];lv['sharpness']=override[1]
                d['levels'].append(lv)
            assert len(d['levels'])==1
            d['creates']=[recipe(r,True) for r in creates if r['mNo']==old]
            d['processes']=[recipe(r) for r in processes if r['mNo']==old]
            d['derive_level']=[b[f'mDeriveLv[{j}]'] for j in range(5)]
            d['derive_id']=[mapping[b[f'mDeriveID[{j}]']] if b[f'mDeriveID[{j}]'] else 0 for j in range(5)]
            out.append(d);audit.append(dict(kind=kind,old_id=old,new_id=mapping[old],old_model=oldmodel,new_model=d['model_id']))
        a.json(f'table/equipment/molten/w{kind:02}.json',dict(weapon=kind,equipments=out))
    a.audit.setdefault('weapons',[]).extend(audit)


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
        old=U(b);model=H(b,11);key=6400+index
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
            d=dict(id=key,part=part,sort_id=key,rarity=b[103]+1,price=U(b,17),
                   male_wearable=bool(b[13]),female_wearable=bool(b[14]),blade_wearable=bool(b[15]),gunner_wearable=bool(b[16]),
                   unique_resist=b[21],unique_resist_id=b[22],resistances=list(struct.unpack_from('<5b',b,23)),
                   symbol_color=b[113],male_color=list(b[114:117]),female_color=list(b[117:120]),
                   male_sound=list(b[120:123]),female_sound=list(b[123:126]),gimmick_display_type=b[126],
                   name=localized(text,base),details=localized(text,base+5),skills=skills,slots=b[108+part],
                   levels=levels,forge_recipe=recipe(record,True),archive={},model={})
            for letter,gender in [('m','male'),('f','female')]:
                path=T/f'romfs/nativeNX/arc/player/com/{letter}/{model:03}/{partname}.arc'
                data=a.source(path);entries=arcpack.read(data)[1]
                archive=f'arc/player/molten/{letter}/{key}/{partname}'
                a.emit(archive+'.arc',data,str(path))
                d['archive'][gender]=archive.replace('/','\\')
                for field,kind in [('model',0x58a15856),('chain',0x66c89ed2)]:
                    found=[n for n,h,x in entries if h==kind]
                    if not found and field=='chain':continue
                    assert len(found)==1,(path,field,found)
                    d.setdefault(field,{})[gender]=found[0]
            out.append(d)
    a.json('table/equipment/armor/molten.json',dict(equipments=out))

def equipment(a,ss):
    bt=sections(a.source(MERGED/'monsters/brute_tigrex/gen/brute_tigrex.bin'))
    lay=layouts(MERGED/'tools/weapons4u.py')
    resident={n:data for n,h,data in arc(ROM/'loc/arc/resident.arc') if 'pwl' in n or 'armorBuildData' in n}
    export_items(a,bt,BRUTE_IDS,'molten_materials')
    # Standalone scripts used 3055..3062 for Black Tigrex. The merged package
    # stores those same eight materials at 3063..3070.
    export_equipment(a,ss,lay,resident,(1,2,3,4,8,9,10,11,12),True)
    export_equipment(a,bt,lay,resident,(0,7),False)
    armor(a,ss,resident)


def tower_dust(a, rows):
    # The four 4U qe006 ground effects contain separate dry, water and lava
    # variants. GU loads our variant PEL without a ground-specific selector.
    # Keep the original shared paths intact for other actors and stage objects.
    import efl4u2gu
    aliases={}; stats={}; out=[]
    pel=r'effect\pel\em\em032_02u'
    for name,kind,raw in rows:
        if name==pel and kind==0x5a525c16:
            assert len(aliases)==4
            for src,dst in aliases.items():
                count=raw.count(src.encode())
                assert count and len(src)==len(dst)
                raw=raw.replace(src.encode(),dst.encode())
                stats[dst]['references']=count
        out.append((name,kind,raw))
        if kind!=0x6d5ae854 or not name.startswith('effect\\efl\\qe\\qe006\\'): continue
        if name[-3:] not in ('001','004','005','007'): continue
        alias=name.replace('qe006_', 'mt220_')
        aliases[name]=alias
        # As in Nef Garmat, select the native dry dust layers for this dry
        # arena. The first mask is the element selector: never revive a
        # disabled mesh. Entries may share headers, so edit each header once.
        blob=bytearray(raw)
        heads=[0x30+(x[0]>>8) for x in efl4u2gu.efl_parse(raw)['ents']]
        assert all(U(raw,o+4) in (0x22,0x14,0x54,8) for o in heads)
        for off in set(heads):
            if U(raw,off+4)==0x22:
                struct.pack_into('<I',blob,off+4,0xffffffff)
            else:
                struct.pack_into('<I',blob,off,0)
        keep=sum(bool(U(blob,o)) for o in heads)
        assert keep and all(not U(blob,o) or U(raw,o+4)==0x22 for o in heads)
        stats[alias]=dict(dry=keep,lava=sum(U(raw,o+4)==8 for o in heads))
        out.append((alias,kind,bytes(blob)))
    assert len(stats)==4 and sum(s['references'] for s in stats.values())==15
    a.audit['tower_dust']=stats
    return out

def main():
    import argparse
    parser=argparse.ArgumentParser()
    parser.add_argument('output',type=Path)
    parser.add_argument('--prepare',action='store_true')
    for option in ('merged','native','romfs','gu-elf','mh4u-memory','tex-tools','icon'):
        parser.add_argument('--'+option,type=Path,required=True)
    args=parser.parse_args()
    global MERGED,T,MP,V,ROM,arcpack
    MERGED=args.merged.resolve()
    T=MERGED/'monsters/molten_tigrex'
    MP=MERGED/'maps/molten_tower/romfs/nativeNX'
    V=args.native.resolve()
    ROM=args.romfs.resolve()
    sys.path.insert(0,str(MERGED/'tools'))
    import arcpack
    a=Assembly(args)
    raw=a.source(T/'gen/molten_tigrex.bin')
    assert SHA(raw)=='681ab9ad10bce66fe7f014a8b0a0d61098e276a92b864ffa7444042b44064210'
    ss=sections(raw)
    source=V/'arc/enemy/em032_02.arc'
    assert source.read_bytes()==(T/'romfs/nativeNX/arc/enemy/em032_02.arc').read_bytes()
    rows=[(n,h,patch_hagi(b) if h==0x33a84e14 else b) for n,h,b in arc(source)]
    rows=tower_dust(a,rows)
    from common_large import adapt
    packed=arcpack.build(adapt(rows))
    paths=bindings(a,ss,arcpack.read(packed)[1])
    name,rewards=regs(ss)
    for rel,data in [('names',name),('rewards',rewards),('resources',paths)]:
        f=ROOT/f'src/{rel}.rs'
        if args.prepare:f.write_text(data,encoding='utf8',newline='\n')
        else:assert f.read_text(encoding='utf8')==data
    if args.prepare:return
    assert not args.output.exists()
    nro=ROOT/'em032_02_molten_tigrex.nro'
    assert ('MOLTEN_SRC_'+source_fingerprint()+'_END').encode() in nro.read_bytes()
    a.emit('arc/enemy/em032_02.arc',packed,str(source))
    a.emit('plugins/em032_02_molten_tigrex.nro',nro.read_bytes(),str(nro))
    a.emit('GUI/molten/species/em032_02.tex',a.source(args.icon))
    export_items(a,ss)
    quests(a,arcpack)
    stage(a,arcpack)
    equipment(a,ss)
    a.audit.update(files=a.files,sources=a.sources)
    (args.output/'assembly.json').write_text(json.dumps(a.audit,ensure_ascii=False,indent=2),encoding='utf8')
    print(len(a.files),'files')
if __name__=='__main__':main()
