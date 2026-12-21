"""Assemble J001 from the shipped GU overlay and the migration tables."""
from pathlib import Path
import sys,os,hashlib,json,csv,struct,re,collections,ast,zlib,shutil
base=Path(os.environ['MHGU_ROOT']) if os.environ.get('MHGU_ROOT') else Path(__file__).resolve().parents[2]
lab=base/'port-lab'
sys.path.insert(0,str(lab/'jhen-mohran/tools'))
from bridge import RUNTIME,VENDOR_TOOLS
import arcpack,quest4u
from sandship_audio import area_audio_rows, monster_audio
from sandship_resources import CARRY_BANK, bind_spawn, carry_bank
import numpy as np
from PIL import Image
import tex
tables=base/'项目文档/冥晶龙与峯山龙-main迁移-20261212'
root=Path(__file__).resolve().parents[2]
plugin=root/'plugins/em013-06-jhen-mohran'
nx=RUNTIME/'mods/Jhen-Mohran-Phase1/romfs/nativeNX'
work=Path.home()/'MHGU-Jhen-SDK-001'
out=work/'overlay-main/romfs/nativeNX'
def rows(i):
    with next(tables.glob(f'{i:02}-*')).open(encoding='utf-8-sig') as f:
        return [a for a in list(csv.reader(f))[1:] if i==6 or a[0]=='峯山龙']
ids={int(a[1]):int(a[3])for a in rows(7)}
assert list(ids.values())==list(range(6120,6132))
H=lambda b,i=0:struct.unpack_from('<H',b,i)[0]
U=lambda b,i=0:struct.unpack_from('<I',b,i)[0]
sha=lambda b:hashlib.sha256(b).hexdigest()
def arc(p):return arcpack.read(p.read_bytes())[1]
def put(n,d):
    p=out/n;p.parent.mkdir(exist_ok=True,parents=True);p.write_bytes(d)
def save(n,d):put(n,json.dumps(d,ensure_ascii=False,indent=2).encode())
def mapped(b,i):struct.pack_into('<H',b,i,ids.get(H(b,i),H(b,i)))
def pack(n,r):
    put(n,arcpack.build(r))
    assert arc(out/n)==r,n
def quest():
    q=10011498
    names={'b_m01em013_05':'b_m56em013_10','11498':str(q),'questPlus_11498':'questPlus_'+str(q),
           'supp_0011454':'supp_'+str(q)}
    final=[]
    for n,k,d in arc(nx/'loc/arc/quest/q0011498.arc'):
        head,leaf=n.rsplit('\\',1);n=head+'\\'+names.get(leaf,leaf.replace('0011498',str(q)))
        b=bytearray(d)
        if k==quest4u.T_QD:
            assert U(b,12)==11498 and b[20]==1 and b[22]==50 and b[31:36]==bytes([1,13,0,1,0]) and b[105:109]==bytes([60,100,141,0])
            struct.pack_into('<I',b,12,q);b[20]=56
            for i in (32,100):struct.pack_into('<H',b,i,2573)
            b[214:219]=bytes(5)
            for i,l in enumerate(quest4u.QLANGS):
                o=223+20*i;assert U(b,o)==quest4u.T_GMD
                b[o+4:o+20]=f'{q}_{l}'.encode().ljust(16,b'\0')
        elif k==quest4u.T_LINK:
            for i in range(12,len(b),20):
                key=d[i:i+16].split(b'\0')[0].decode();leaf=names.get(key,key)
                assert len(leaf)<16
                b[i:i+16]=leaf.encode().ljust(16,b'\0')
            assert b[288:308]==quest4u.ref(quest4u.T_PLUS,str(q))
            assert b.count(quest4u.ref(quest4u.T_SUPP,'supp_'+str(q)))==1
        elif k==quest4u.T_SUPP:
            # JP96 q_20314 / supp283 has one reusable 1023. Keep the GU item
            # used by the native ballista and retain J001's ordinary bolts.
            assert n.endswith(r'\supp_10011498') and len(b)==168
            slots=list(struct.iter_unpack('<HH',d[8:]))
            assert slots[14:16]==[(1731,1)]*2 and slots.count((1731,1))==2
            slots.pop(15)
            slots.append((0,0))
            b[8:]=b''.join(struct.pack('<HH',*s) for s in slots)
            assert sum(v for k0,v in slots if k0==1730)==40
        elif k==quest4u.T_PLUS:
            assert len(b)==25 and b[16]==1 and struct.unpack_from('<HH',b,21)==(1000,1000)
        elif k==quest4u.T_GMD:
            label,ss,u=quest4u.gmd_unpack(d)
            b=quest4u.gmd('questData_'+str(q),[v.decode() for v in ss],u)
        elif k==quest4u.T_REM:
            pos=24
            for count in b[9:24:2]:
                if count:
                    for i in range(count):mapped(b,pos+4*i)
                    pos+=4*(count+1)
            assert pos<=len(b)
        ext={quest4u.T_QD:'ext',quest4u.T_GMD:'gmd'}.get(k)
        if ext:put(n.replace('\\','/')+'.'+ext,bytes(b))
        final.append((n,k,bytes(b)))
    assert len(final)==26
    bind_spawn(final, put)
    pack('loc/arc/quest/q10011498.arc',final)
    save('table/quest/jhen.json',[dict(quest_id=q,star=14,group=[0,0,1],category='hub',unlock={'kind':'always'},required_species=2573,required_map=56,player_start_area=0,icons=[6066])])
def enemy(bank_data):
    bindings=rows(4);overrides={}
    for slot,path in re.findall(r'ResourceSlot::(\w+)\s*,\s*path:\s*c"([^"]+)"',(plugin/'src/resources.rs').read_text()):
        overrides[slot]=path.replace('\\\\','\\')
    change={(a[9],int(a[5],16)):overrides[a[2]]for a in bindings if a[-2]=='不同'}
    assert len(overrides)==len(change)==16
    bank=r'sound\se\em\em013_00\snd_em013_00'
    final=[]
    for n,k,d in arc(nx/'arc/enemy/em013_05.arc'):
        new=change.get((n,k),n)
        if n==bank and k==0x15d782fb:new=overrides['SoundBank']
        # GU's model loader fetches the paired MRL by model name. Neither
        # MRL nor the seven TEX references are separate SDK FILES slots.
        if n==r'enemy\em013\em013_00\mod\em013_00' and k==0x2749c8a8:new=overrides['Model']
        if n.endswith('hagi_s4_em013_00'):
            b=bytearray(d)
            for i in range(26,346,4):mapped(b,i+2)
            d=bytes(b)
        if bank.encode() in d:d=d.replace(bank.encode(),overrides['SoundBank'].encode())
        final.append((new,k,d))
    assert len(final)==686
    # The 686 J001 members plus the private battle sequence table.
    final.append((r'sound\bgm\battle\bgm_jhen',0x167dbbff,bank_data))
    final = monster_audio(final, 10)
    p='arc/enemy/em013_10.arc';pack(p,final)
    live=arc(out/p);audit=[]
    paired={(n,t):d for n,t,d in live}
    mrl=paired[overrides['Model'],0x2749c8a8]
    assert mrl[:4]==b'MRL\0' and U(mrl,12)==7
    for i in range(U(mrl,12)):
        off=U(mrl,20)+76*i+12
        texname=mrl[off:off+64].split(b'\0')[0].decode()
        assert (texname,0x241f5deb) in paired,texname
    assert (overrides['SoundBank'],0x15d782fb) in paired
    for a in bindings:
        n=overrides.get(a[2],a[9]);t=a[5]
        hit=[b for k,x,b in live if n and k==n and x==int(t,16)]
        assert len(hit)==int(bool(n)),(a[2],n,len(hit))
        if hit and a[-2]=='同内容':assert sha(hit[0])==a[11],n
        audit.append([a[1],a[2],t,n,a[-2],p if n else '',sha(hit[0]) if hit else ''])
    assert len(audit)==51 and sum(bool(a[3])for a in audit)==36
    with (work/'FILES.csv').open('w',encoding='utf-8-sig',newline='')as f:
        csv.writer(f).writerows([['槽','SDK','类型','实际键','宿主对比','载体','SHA256'],*audit])
def stage():
    from bridge import GU_ROMFS
    # Substitute only stage-owned resource names and embedded path strings.
    to56=lambda s:s.replace('m66','m56').replace('map66','map56').replace('ase66','ase56').replace('j66','j56').replace('map_66','map_56')
    rules={a[2]:to56(a[3]) for a in rows(6)}
    def new(k):
        # The stage bank is private. Its thirteen external streams are
        # retail ROMFS assets and are not members of any J001 map ARC.
        if k.startswith('sound\\bgm\\map\\m01d\\wav\\'):return k
        if k in rules:return rules[k]
        if k[3:].startswith(r'\GUI\99_texture\map\HD_'):
            return k.replace('HD_map_01dn','HD_map_56dn').replace('HD_m01a','HD_m56a').replace('HD_map_mask_ID','HD_j56_mask_ID')
        if k[3:].startswith(r'\GUI\01_quest\map\m01'):
            return k.replace('m01','m56').replace('map01','map56')
        if k.startswith(('stage\\m01d\\','sound\\se\\map\\m01d\\','sound\\bgm\\map\\m01d\\','sound\\call\\map\\m01d\\')):
            return k.replace('m01','m56').replace('map01','map56')
        return k
    pattern=re.compile(rb'(?:stage\\m01d\\|sound\\(?:se|bgm|call)\\map\\m01d\\|[a-zA-Z]{3}\\GUI\\99_texture\\map\\HD_|[a-zA-Z]{3}\\GUI\\01_quest\\map\\m01\\|effect\\pel\\st\\m01_|table\\stage\\setItemData\\m01d|table\\snd_fs_ase01)[A-Za-z0-9_\\.\-]*')
    hits=collections.defaultdict(list);audit=[]
    for path in sorted(nx.glob('**/stage/**/*.arc')):
        rel=Path(to56(path.relative_to(nx).as_posix()));final=[]
        for n,k,d in arc(path):
            b=pattern.sub(lambda m:new(m[0].decode()).encode(),d)
            assert len(b)==len(d)
            final.append((new(n),k,b))
            if n[:3] in ('fre','ita','ger','spa') and new(n)[3:].startswith(r'\GUI\01_quest\map\m56'):
                final.append(('eng'+new(n)[3:],k,b.replace(new(n).encode(),('eng'+new(n)[3:]).encode())))
        if rel.as_posix() == 'loc/arc/stage/map_com/m56.arc':
            i, = (j for j, row in enumerate(final) if row[:2] == CARRY_BANK)
            final[i] = (*CARRY_BANK, carry_bank(GU_ROMFS))
        if rel.as_posix() == 'arc/stage/m56d/a02.arc':
            deck = arc(out / 'arc/stage/m56d/a01.arc')
            final = area_audio_rows(final, 56, 2, deck)
        pack(rel,final)
        for n,k,d in arc(out/rel):hits[n,k].append(str(rel))
    for a in rows(6):
        if not a[4]:continue
        files=hits[to56(a[3]),int(a[0],16)]
        for rel in a[4].split(' | '):
            langs=quest4u.QLANGS if rel.startswith('chS') else ['']
            for lang in langs:
                target=to56(rel.replace('chS',lang))
                assert target in files,(a[3],target,files)
                audit.append([a[0],a[1],to56(a[3]),target])
    assert sum('\\collision\\' in a[2]for a in audit)==15
    stqr=next(d for n,t,d in arc(out/'arc/stage/m56d/m56d.arc')if t==0x167dbbff)
    streams=set(re.findall(rb'sound\\bgm\\map\\m01d\\wav\\[\w-]+',stqr))
    assert len(streams)==13 and all((GU_ROMFS/(s.decode()+'.opus')).is_file()for s in streams)
    with (work/'stage.csv').open('w',encoding='utf-8-sig',newline='')as f:csv.writer(f).writerows([['类型','区','键','载体'],*audit])
def items():
    text={}
    for lang in quest4u.QLANGS:
        d=next(d for n,k,d in arc(nx/f'{lang}/arc/resident_{lang}.arc')if n==f'{lang}\\table\\itemData_{lang}')
        text[lang]=quest4u.gmd_unpack(d)[1]
    def localized(text,i):return {l:v[i].decode()for l,v in text.items()}
    data=next(d for n,k,d in arc(nx/'loc/arc/resident.arc')if n==r'table\itemData')
    result=[]
    for old,id in ids.items():
        r=data[8+44*old:8+44*(old+1)]
        assert U(r)==old
        result.append(dict(id=id,name=localized(text,2*old),description=localized(text,2*old+1),
            rarity=r[5],max_carry=r[6],sort_id=H(r,7),icon_type=r[16],icon_color=r[17],se_type=r[18],
            sell_price=U(r,19),buy_price=U(r,23),category_value=r[27],category_types=list(struct.unpack_from('<8H',r,28)),
            item_type=r[4],account=bool(r[9]),supply=bool(r[10]),eatable=bool(r[11]),show_window=bool(r[12]),
            appraise=bool(r[13]),chougou=bool(r[14]),infinity=bool(r[15])))
    save('table/item/jhen.json',dict(items=result))
def av():
    tile=np.array(Image.open(base/'icons/峯山龙.png').convert('RGBA').resize((144,144),Image.Resampling.LANCZOS))
    put('GUI/jhen/species/em013_10.tex',tex.encode_gu(tile,'rgba8',1))
    path=lab/'vendor/MHGU-DE-upstream/tools/snd_bgm.py'
    tree=ast.parse(path.read_text('utf8'))
    ctx={'struct':struct,'zlib':zlib}
    exec(compile(ast.Module(body=[n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name in ('stqr_parse','stqr_build')],type_ignores=[]),str(path),'exec'),ctx)
    st=ctx['stqr_parse']((nx/'sound/bgm/battle/bgm_bt.stqr').read_bytes())
    seqs=[];streams=[]
    for data in st['seqs']:
        if 0x9e4<=U(data)<=0x9e7:
            b=bytearray(data);struct.pack_into('<I',b,0,U(data)+16);streams.append(st['streams'][U(b,92)])
            struct.pack_into('<I',b,92,len(seqs));seqs.append(bytes(b))
    assert len(seqs)==4
    bank_data=ctx['stqr_build'](dict(head=st['head'],seqs=seqs,streams=streams))
    assert [U(b) for b in ctx['stqr_parse'](bank_data)['seqs']]==list(range(0x9f4,0x9f8))
    for p in nx.glob('sound/bgm/jhen/*.opus'):put(p.relative_to(nx),p.read_bytes())
    enemy(bank_data)
if __name__=='__main__':
    for fn in (quest,stage,items,av):
        fn();print(fn.__name__,'OK',flush=True)
