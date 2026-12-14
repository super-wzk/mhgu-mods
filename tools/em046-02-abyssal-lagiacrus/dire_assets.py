"""Install the 002 em075 payload into a private copy of the combined profile."""
import os, sys, json, struct, re, zlib, hashlib, csv
from pathlib import Path
import ceadeus as ce
from frontier_quest import members, archive, emit, EXT, LINK, MESSAGE
import gear, package as p
from package import u16, u32
lab,profile,main=[Path(os.environ[k]) for k in ('LAB','DIRE_DEST','GU_MAIN')]
src=lab/'mg006-independent-002/package/10-MHGU-SevenMonsters/romfs/nativeNX'
dest=profile/'mods/9-em046-02-abyssal-lagiacrus/romfs/nativeNX'
assert dest.is_dir() and 'All-Main-' not in profile.name
tools=lab/'vendor/MHGU-Definitive-Edition-main/tools'
sys.path.insert(0,str(tools))
import tex
fmt=gear.codecs(lab/'abyssal-water-sdk-20261211/build/port-formats.py')
sections=dict(fmt.sections((src/'mhgu_002/dire_miralis.bin').read_bytes()))
ts={k:(i,r) for k,i,r in fmt.tables(sections['TBLA'])}
tx={k:(i,r) for k,i,r in fmt.texts(sections['TXTA'])}
ids=dict(zip(range(3937,3946),range(6052,6061)))
p.OLD_QUEST='0011584'
p.QUEST='10011584'
p.ITEMS=ids
ICON=6008
def quest():
    def convert(n,k,get):
        new=n.replace(p.OLD_QUEST,p.QUEST)
        if k==EXT:
            data=bytearray(get())
            assert u32(data,12)==11584 and u16(data,32)==u16(data,100)==13 and data[107]==141
            struct.pack_into('<I',data,12,10011584)
            data[20]=65
            for off in (32,100):struct.pack_into('<H',data,off,1293)
            data[214:219]=bytes(5)
            for i,lang in enumerate(p.LANGUAGES):
                off=227+20*i
                assert data[off:off+16]==p.field(f'0011584_{lang}')
                data[off:off+16]=p.field(f'10011584_{lang}')
        elif k==MESSAGE:data=p.quest_text(get())
        elif k==LINK:data=p.quest_links(get())
        elif k==0x5b3c302d:data=p.quest_rewards(get())
        elif n!=new:data=get()
        else:return
        if k in p.QUEST_EXTENSIONS:emit(dest,new.replace('\\','/')+p.QUEST_EXTENSIONS[k],data)
        return new,data
    raw=archive(src/'loc/arc/quest/q0011584.arc',convert)
    rows=list(members(raw))
    assert [r[1] for r in rows[-9:]]==[LINK]+[MESSAGE]*7+[EXT]
    assets={(k,n.split('\\')[-1]):get for n,k,_,_,get in rows}
    for k,name in struct.iter_unpack('<I16s',rows[-9][-1]()[8:]):
        key=name.rstrip(b'\0').decode()
        if k==0x26bec21c:key='questPlus_'+key
        assert (k,key) in assets,key
    bank=assets[0x76820d81,'m_sw14']()
    for i,length in zip([7,13,8,51,52],[113,175,57,243,163]):
        assert u32(bank,u32(bank,8+4*i)+8)==length
    emit(dest,'loc/arc/quest/q10011584.arc',raw)
    gear.emit_json(dest,'table/quest/dire_miralis.json',[dict(quest_id=10011584,category='hub',
        star=14,prowler=False,group=[0,0,1],unlock=dict(kind='always'),required_species=1293,
        required_map=65,player_start_area=1,icons=[ICON])])
    atlas=tex.decode_gu(tex.parse((src/'mhgu_002/micon_hd.tex').read_bytes()))
    y,x=divmod(237-196,7)
    tile=atlas[y*144:(y+1)*144,x*144:(x+1)*144]
    assert tile.shape==(144,144,4) and tile[:,:,3].any()
    emit(dest,'GUI/abyssal/species/em013_05.tex',tex.encode_gu(tile,'rgba8',1))
def water_surface_sdl(data):
    """Use GU's transparent depth clamp for the m14 water model only."""
    if data[:4] != b'SDL\0' or u16(data, 4) != 0x16:
        raise ValueError('Unexpected Dire water scheduler version')
    strings = u32(data, 20)
    entries = list(struct.iter_unpack('<8I', data[24:24 + u16(data, 6) * 32]))
    def name(row):
        return data[strings + row[2]:].split(b'\0', 1)[0]
    owner, = [i for i, row in enumerate(entries)
              if row[0] == 2 and name(row) == b'm14a01d_suimen']
    fields = {name(row): row for row in entries if row[1] == owner}
    model = strings + u32(data, fields[b'mpModel'][7])
    bias = fields[b'mPriorityBias']
    if (u32(data, model) != 0x58a15856 or
            data[model+4:].split(b'\0', 1)[0] != rb'stage\m65d\m65a01d\m65a01d-suimen' or
            bias[0] != 0x10006 or u32(data, bias[7]) != 2048):
        raise ValueError('Unexpected Dire water model or depth bias')
    # 893588 reads signed bias. Both transparent paths (893638, 893A50)
    # use 0x07FFF000 for nonpositive depth, retaining native mesh order.
    # INT32_MIN selects that endpoint for the entire scene. 893AA4 can
    # skip BD2ADC, so the material callback cannot impose this order.
    out = bytearray(data)
    struct.pack_into('<i', out, bias[7], -(1 << 31))
    return bytes(out)

def dire_surface_fog(data):
    """Restore the D044 area 1 above-water row on GU's native linear fog path."""
    import sdl
    env = sdl.parse(data)
    fog, = (i for i, e in enumerate(env['ents'])
            if e['kind'] == 2 and e['name'] == 'ColorFog')
    tracks = {e['name']: e for e in env['ents'] if e['parent'] == fog}
    # The old host replaced this marker before GU selected the particle
    # shader. Type 0 leaves FDistanceFog unbound inside FFogVTFDistanceEst.
    # The authored end distance, density, colour and curve are already here.
    for key, fmt, before, after in (('mDistanceType', '<I', 0, 1),
                                    ('mStart', '<f', -72033.0, 0.0)):
        track = tracks[key]
        if track['times'] != [0] or track['values'] != struct.pack(fmt, before):
            raise ValueError(f'Unexpected Dire area 1 fog track {key}')
        track['values'] = struct.pack(fmt, after)
    return sdl.build(env)


def bind_water_to_area_environment(environment, props):
    """The main SDK resolves -f but not the two areas' -aNN slots."""
    import sdl
    target = sdl.parse(environment)
    if target['ver'] != 0x16 or len(target['ents']) != 118:
        raise ValueError('Unexpected Dire environment')
    # Preserve the environment root and every existing light index. The camp
    # StageSet scale keys share a seven-frame schedule. Static props have no
    # nonzero time keys, their texture and particle clocks are autonomous.
    for data in props:
        source = sdl.parse(data)
        if source['ver'] != 0x16 or source['ents'][0]['kind'] != 1:
            raise ValueError('Unexpected Dire prop scheduler')
        remap = {}
        for i, e in enumerate(source['ents'][1:], 1):
            out = dict(e)
            if e['kind'] not in (2, 5, 6, 8, 9, 11, 13):
                raise ValueError('Unsupported Dire prop track')
            if e['kind'] != 2:
                out['parent'] = remap[e['parent']]
            if any(t & 0xffffff for t in e['times'] or ()):
                if target['frames'] not in (0, source['frames']):
                    raise ValueError('Conflicting Dire prop schedules')
                target['frames'] = source['frames']
            out['name_off'] = sdl.add_string(target, e['name'].encode('ascii') + b'\0')
            if e['kind'] == 13:
                offsets = []
                strings = source['strings']
                for (off,) in struct.iter_unpack('<I', e['values']):
                    if not off or u32(strings, off) not in (0x58a15856, 0x241f5deb, 0x6d5ae854):
                        raise ValueError('Unknown Dire prop resource')
                    end = strings.index(b'\0', off + 4) + 1
                    offsets.append(sdl.add_string(target, strings[off:end]))
                out['values'] = struct.pack(f'<{len(offsets)}I', *offsets)
            remap[i] = len(target['ents'])
            target['ents'].append(out)
    if len(target['ents']) != {4: 288, 3: 197}[len(props)]:
        raise ValueError('Incomplete Dire area')
    return sdl.build(target)


def stage():
    paths=['arc/stage/m65d/m65d.arc','loc/arc/stage/map_com/m65.arc']
    paths += [f'arc/stage/m65d/a0{i}.arc' for i in range(2)]
    for lang in p.LANGUAGES:
        paths += [f'{lang}/arc/stage/map_com/m65_{lang}.arc']
        paths += [f'{lang}/arc/stage/mapUI/m65d/a0{i}_ui_{lang}.arc' for i in range(2)]
    def rename(s):return p.stage_path(s).replace(b'm62',b'm65').replace(b'map62',b'map65').replace(b'map_62',b'map_65').replace(b'ase62',b'ase65')
    def convert(n,k,get):
        raw=get()
        data=p.PATH_FIELD.sub(lambda m:rename(m[0]),raw)
        # MOD material names are CRC keys in the matching MRL. m01_ in
        # these fixed records is not a stage path (notably the sea mesh).
        if k==0x58a15856 and raw[:4]==b'MOD\x00' and data!=raw:
            start=u32(raw,44)
            end=start+128*u16(raw,10)
            assert len(data)==len(raw) and end<=len(raw)
            data=data[:start]+raw[start:end]+data[end:]
        new=rename(n.encode()).decode()
        if k == 0x4c0db839 and new == r'stage\m65d\m65a01d\sdl\m65a01d-a00':
            data = water_surface_sdl(data)
        elif k == 0x4c0db839 and new in (r'stage\m65d\m65a00d\sdl\m65a00d-f',
                                         r'stage\m65d\m65a01d\sdl\m65a01d-f'):
            index = 0 if new.endswith('a00d-f') else 1
            if index == 1:
                data = dire_surface_fog(data)
            area = (src / f'arc/stage/m65d/a{index:02}.arc').read_bytes()
            prefix = rf'stage\m01d\m01a{index:02}d\sdl\m01a{index:02}d-a'
            props = {name: convert(name, kind, unpack)[1]
                     for name, kind, _, _, unpack in members(area)
                     if kind == k and name.startswith(prefix)}
            data = bind_water_to_area_environment(
                data, [props[prefix + f'{i:02}'] for i in range(4 - index)])
        if data!=get() or new!=n:return new,data
    for f in paths:emit(dest,f,archive(src/f,convert))
    for folder,pattern in [('miralis','*.opus'),('water','m14*.opus')]:
        for f in (src/'sound/bgm'/folder).glob(pattern):emit(dest,f.relative_to(src),f.read_bytes())
def music(raw):
    data=(src/'mhgu_002/bgm_002.stqr').read_bytes()
    start,seq=struct.unpack_from('<II',data,32)
    out=bytearray(data[:start]+data[start+4*36:start+6*36])
    struct.pack_into('<II',out,8,2,2)
    struct.pack_into('<I',out,36,len(out))
    for i in range(2):
        off=seq+(4+i)*140
        assert u32(data,off)==0x9e7+i and u32(data,off+92)==4+i
        out+=data[off:off+140]
        struct.pack_into('<I',out,len(out)-48,i)
    out+=bytes(-len(out)%16)
    for i in range(40,56,4):struct.pack_into('<I',out,i,len(out))
    for i in range(2):
        pos=start+36*i
        path=data[u32(out,pos):].split(b'\0',1)[0]
        assert (dest/(path.decode()+'.opus')).is_file()
        struct.pack_into('<I',out,pos,len(out))
        out+=path+b'\0'
    count=u16(raw,6)
    assert 12+80*(count+1)<=u32(raw,88)
    result=bytearray(raw)
    packed=zlib.compress(out)
    struct.pack_into('<H',result,6,count+1)
    struct.pack_into('<64s4I',result,12+80*count,rb'sound\bgm\battle\bgm_miralis',0x167dbbff,len(packed),len(out)|0x40000000,len(raw))
    return result+packed
def rename(b):
    return b.replace(b'em013_00',b'em013_05').replace(rb'sound\call\em\em013',rb'sound\call\em\dm013')
def attach_shoulder_flare(bank):
    """Use the GU target mode for the single actor-owned clip 52 burst."""
    data=bytearray(bank)
    if struct.unpack_from('<4s4I',data)[:4]!=(b'PEL\0',15,0,0):
        raise ValueError('unexpected Miralis PEL layout')
    at=20
    found=0
    for _ in range(struct.unpack_from('<I',data,16)[0]):
        end=at+1+data[at]
        pos=end+2
        if struct.unpack_from('<H',data,pos+0x30)[0]==57:
            if (data[at+1:end]!=rb'miralis\fx\e_fe20f522c36762f3' or
                data[pos+0x32:pos+0x3b]!=bytes.fromhex('ffff01000304010100') or
                struct.unpack_from('<I',data,pos+0x48)[0]!=8):
                raise ValueError('unexpected clip 52 group')
            # 32A548 maps 4 to mode 0. Retain one-shot lifetime, joint -1
            # at the parent and all twelve EFL joints and local offsets.
            data[pos+0x36]=4
            data[pos+0x39]=0
            found+=1
        at=pos+160
    if at!=len(data) or found!=1:
        raise ValueError('expected exactly one shoulder flare')
    return bytes(data)

def intro_shoulder_records(bank):
    """Keep the combat records intact. Only the movie uses PEL 68 and 69."""
    if struct.unpack_from('<4s4I',bank)!=(b'PEL\0',15,0,0,67):
        raise ValueError('unexpected Miralis effect count')
    movie={
        14:(68,rb'miralis\fx\e_7ef46172600d1f00',1,3),
        57:(69,rb'miralis\fx\e_fe20f522c36762f3',8,4),
    }
    at=20
    copies=bytearray()
    for rid in range(1,68):
        end=at+1+bank[at]
        pos=end+2
        if struct.unpack_from('<H',bank,pos+0x30)[0]!=rid:
            raise ValueError('unexpected Miralis PEL order')
        if rid in movie:
            target,path,group,kind=movie[rid]
            if (bank[at+1:end]!=path or struct.unpack_from('<h',bank,pos+0x32)[0]!=-1 or
                struct.unpack_from('<I',bank,pos+0x48)[0]!=group or bank[pos+0x36]!=kind or
                bank[pos+0x3a]!=0):
                raise ValueError('unexpected opening shoulder group')
            record=bytearray(bank[at:pos+160])
            base=pos-at
            struct.pack_into('<H',record,base+0x30,target)
            # 32A548 resolves (kind 0, +38 zero) to target mode 0. Kind 4
            # would additionally invoke 32955C before 329908 creates a child.
            record[base+0x36]=0
            record[base+0x38:base+0x3a]=b'\0\0'
            copies.extend(record)
        at=pos+160
    if at!=len(bank):
        raise ValueError('incomplete Miralis PEL')
    return bank[:16]+struct.pack('<I',69)+bank[20:]+bytes(copies)

def enemy():
    rel='arc/enemy/em013_05.arc'
    def convert(n,k,get):
        new=rename(n.encode()).decode()
        data=rename(get())
        if k==0x5a525c16 and n==r'miralis\fx\bank':
            data=intro_shoulder_records(attach_shoulder_flare(data))
        if k==0x33a84e14:
            data=bytearray(data)
            for j in range(26,len(data),4):
                old=u16(data,j+2)
                if u16(data,j)!=65535 and old in ids:struct.pack_into('<H',data,j+2,ids[old])
            assert list(struct.iter_unpack('<BBH',data[26:46]))==list(zip([41,30,18,9,2],[1]*5,[6052,6053,6054,6058,6060]))
        if new!=n or data!=get():return new,data
    raw=music(archive(src/rel,convert))
    emit(dest,rel,raw)
    assets={(n,k):get for n,k,_,_,get in members((dest/rel).read_bytes())}
    assert len(assets)==u16(raw,6)
    im=main.read_bytes()
    row=next(r for k,r in struct.iter_unpack('<II',im[0x1597ea4:0x1597ea4+137*8]) if k==13)
    assert row==117
    table=u32(im,u32(im,0x1839618)+row*4)
    fid=0x152984+u32(im,0x1529a0)
    runtime=(ce.REPO/'plugins/mhgu-sdk-runtime/src/species/custom.rs').read_text('utf8')
    types=[int(x,0) for x in runtime.split('const TYPES:')[1].split('= [')[1].split('];')[0].split(',') if x.strip()]
    original={(zlib.crc32(n.encode())^0xffffffff,k):n for n,k,*_ in members((src/rel).read_bytes())}
    lines=['use mhgu_sdk::monster::{rewards::{Entry,Group},species::{Resource,ResourceSlot}};',
           'pub(super) const FILES: &[Resource] = &[']
    audit=[]
    slots=list(csv.reader(open(next(Path(os.environ['DIRE_DOC']).glob('03-*csv')),encoding='utf-8-sig')))[1:]
    assert len(types)==len(slots)==51
    for i,k in enumerate(types):
        file=u32(im,table+4*i)
        if file==0xffffffff:
            assert slots[i][2]=='-'
            audit.append(dict(slot=i,origin='empty'))
            continue
        key=struct.unpack_from('<II',im,fid+file*8)
        assert k==key[1] and original[key]==slots[i][8]
        name=rename(original[key].encode()).decode()
        data=assets[name,k]()
        assert data and len(name)<64 and name!=original[key]
        if i==0:assert u16(data,6)==49
        if i==4:assert u16(data,4)==67 and u16(data,6)==220
        if i==37:assert hashlib.sha256(data).hexdigest()=='8c35cb5ca1256d75a04b5227d3cfc78a53ca57470a34be73fd35e66757abe2b9'
        lines.append('    Resource { slot: ResourceSlot::'+slots[i][1]+', path: c'+json.dumps(name)+' },')
        audit.append(dict(slot=i,path=name,type=k,carrier=rel,origin='override',sha256=hashlib.sha256(data).hexdigest()))
    lines.append('];')
    body=sections['BUI ']
    j=16
    groups=[]
    for i,cond in enumerate(body[8:12]):
        entries=[]
        for _ in range(body[12+i]):
            chance,num,item=struct.unpack_from('<BBH',body,j)
            j+=4
            entries.append(f'Entry {{chance:{chance},count:{num},item:{ids.get(item,item)}}}')
        assert body[j]==255
        j+=4
        lines.append(f'static PART{i}: [Entry;{len(entries)}]=['+','.join(entries)+'];')
        groups.append(f'Group {{condition:{cond},count:{len(entries)},entries:PART{i}.as_ptr()}}')
    lines.append('pub(super) static BREAKS: [Group;4]=['+','.join(groups)+'];')
    (ce.PLUGIN/'src/dire_resources.rs').write_text('\n'.join(lines)+'\n','utf8')
    gear.emit_json(profile,'dire-files.json',audit)
    print('em013_05',len(assets),'members,',sum('path'in a for a in audit),'private slots')
def equipment():
    gear.items(dest,fmt,ts,tx,ids,namespace='dire_miralis')
    layout=fmt.layouts(tools/'weapons4u.py')
    for kind,(_, *pref) in gear.WEAPONS.items():
        tag=f'{kind:02}'
        key=f'table\\weapon{tag}BaseData'
        base,records=ts[key]
        out=[]
        for i,record in enumerate(records):
            old=base+i
            single=dict(ts)
            single[key]=(old,[record])
            gear.equipment(src,dest,fmt,tools/'weapons4u.py',profile/'data/romfs/nativeNX/loc/arc/resident.arc',
                sections,single,tx,ids,namespace='dire_miralis',weapons={kind:(old,*pref)},equipment_id=229+i,model_id=307)
            path=f'table/equipment/weapon/dire_miralis/w{tag}.json'
            entry=json.loads((dest/path).read_text('utf8'))['equipments'][0]
            entry['derive_id']=[n-base+229 if n else 0 for n in entry['derive_id']]
            entry['processes']=[]
            for row in ts.get(f'table\\weaponProcessW{tag}',(0,[]))[1]:
                r=layout.PROCESS.dec(row)
                if r['mNo']!=old:continue
                recipe=gear.forge_recipe(dict(r,mDispFlag=0,**{f'mKey[{i}]':0 for i in range(4)}),ids)
                del recipe['keys'],recipe['display_flag']
                entry['processes'].append(recipe)
            assert entry['creates'] or entry['processes']
            out.append(entry)
        gear.emit_json(dest,path,dict(weapon=kind,equipments=out))
if __name__=='__main__':
    quest()
    stage()
    enemy()
    equipment()
    print('Quest, stage and 12 weapon families assembled')
