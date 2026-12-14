"""Build NEF-P1 on the native GU variant API. Run before build.ps1."""
from pathlib import Path
import os,sys,zlib,json,struct,re,ast,csv,collections,hashlib
repo=Path(__file__).resolve().parents[2]
lab=Path(os.environ.get('MHGU_PORT_LAB',repo.parents[1]))
base=lab/'nef-garmat'
p=repo/'plugins/em024-02-nef-garmat'
run=repo.parent
out=run/'overlay-S9/romfs/nativeNX'
source=base/'runtime/NEF-P1/mods/NefGarmat-P1/romfs/nativeNX'
rom=Path(os.environ.get('MHGU_NATIVE',lab.parent/'MHGU-apkvision/romfs/nativeNX'))
sys.path[:0]=[str(lab/'molten-sdk-20261212/mhgu-mods/plugins/molten-tigrex'),str(repo/'tools'),str(lab/'ceadeus-sdk-20261212/mhgu-mods/tools/abyssal-water'),str(lab/'vendor/MHGU-DE-upstream/tools')]
import package as fmt,tex
from package import U,H,arc,arcpack
def put(n,b):
 f=out/n;f.parent.mkdir(exist_ok=True,parents=True);f.write_bytes(b)
def write(n,b):(p/n).write_text(b,encoding='utf8',newline='\n')
def jsonout(n,b):put(n,json.dumps(b,ensure_ascii=False,indent=2).encode())
def crc(n):return zlib.crc32(n.encode())^0xffffffff
def key(n,k):return (crc(n),k)
gu=(lab/'morudomunto/build/gu_main_flat.bin').read_bytes()
lang=fmt.LANGS
ids={2894+i:6100+i for i in range(6)}
data=(base/'tools/build_nef_materials.py').read_text('utf8')
ctx={}
tree=ast.parse(data)
exec(compile(ast.Module(body=[n for n in tree.body if isinstance(n,ast.Assign) and getattr(n.targets[0],'id','') in ('KUSHALA_TO_NEF','NEF_ITEMS')],type_ignores=[]),'materials','exec'),ctx)
def item(i):return ids.get(ctx['KUSHALA_TO_NEF'].get(i,i),i)
def items():
 raw,=[b for n,k,b in arc(source/'loc/arc/resident.arc') if n==r'table\itemData']
 entries=[]
 for it in ctx['NEF_ITEMS']:
    old=it['id'];new=ids[old]
    r=raw[8+44*old:52+44*old]
    assert H(r,0)==old and r[17]==4
    text={l:it.get(l,it['eng']) for l in lang}
    entries.append(dict(id=new,name=fmt.localized(text,0),description=fmt.localized(text,1),
            rarity=r[5],max_carry=r[6],sort_id=H(r,7),icon_type=r[16],icon_color=r[17],se_type=r[18],
            sell_price=U(r,19),buy_price=U(r,23),category_value=r[27],category_types=list(struct.unpack_from('<8H',r,28)),
            item_type=r[4],account=bool(r[9]),supply=bool(r[10]),eatable=bool(r[11]),show_window=bool(r[12]),
            appraise=bool(r[13]),chougou=bool(r[14]),infinity=bool(r[15])))
 jsonout('table/item/nef.json',dict(items=entries))
 # Read only GU's serialized rank-4 BUI record. Never mutate GU's result table.
 b,=[d for n,k,d in arc(rom/'loc/arc/result.arc') if n.endswith('bui_s4')]
 row,=[b[o:o+462] for o in range(8,len(b),462) if H(b,o)==24]
 groups=[];off=38
 for i in (2,4):
    condition,count=row[i:i+2];entries=[]
    for j in range(count):
        chance,num,old=struct.unpack_from('<BBH',row,off);off+=4
        entries.append('Entry{chance:%d,count:%d,item:%d}'%(chance,num,item(old)))
    assert row[off]==255 and condition in (20,30);off+=4
    groups.append('Group{condition:%d,count:%d,entries:[%s].as_ptr()}'%(condition,count,','.join(entries)))
 write('src/rewards.rs','use mhgu_sdk::monster::{MonsterKind,rewards::{self,Entry,Group}};\npub fn register()->i32{unsafe{rewards::register(MonsterKind(0x218),4,&['+','.join(groups)+'])}}\n')
def nef_commands(data):
 # Private slot 37 only. GU 6FB14 publishes the variant nibble at +46581.
 # 82F80: 92 01 compares it, 20 calls g0, 14 calls g1, 00 submits cat/act.
 # P1 ran as 0018; 0218 must reach the same encounter and combat selector.
 assert hashlib.sha256(data).hexdigest()=='b4a6662a336a1443201cff0f0d80181de4a812037879455b13e5114638bff516'
 assert data[:4]==b'EMC\0' and U(data,8)==21
 b=bytearray(data)
 def script(group,idx):
    assert idx<U(data,16+16*group)
    row=U(data,20+16*group)+16*idx
    size,pos=struct.unpack_from('<II',data,row)
    return row,pos,data[pos:pos+size]
 def replace(group,idx,expected,new):
    row,pos,code=script(group,idx)
    assert code==expected and len(new)<=len(code) and new[-1]==255
    struct.pack_into('<I',b,row,len(new))
    b[pos:pos+len(code)]=new.ljust(len(code),b'\0')
 root=script(0,0)[2]
 assert root.startswith(bytes.fromhex('92 00 92 01 00')) and root.endswith(bytes.fromhex('92 02 20 01 92 ff ff'))
 replace(0,0,root,root[:4]+bytes([2])+root[5:])
 # Old Fortress has a single combat area. Preserve g1[2]'s conditional
 # land if coming from air. Use P1 ground standby (0:1) when no target
 # instead of 96/97 programming a Kushala patrol and a 3:31 climb.
 replace(0,1,bytes.fromhex('14 02 4e 00 4e 02 96 00 00 4e ff 97 00 ff'),
         bytes.fromhex('14 02 00 00 01 ff'))
 # Only grounded branches reach these two calls. Submit a real Cat7
 # request to slot125; keep the original air window 7:9 and XR chains.
 decide=bytes.fromhex('00 07 00 ff')
 replace(1,11,bytes.fromhex('00 04 00 ff'),decide)
 replace(1,79,bytes.fromhex('00 04 05 00 04 17 ff'),decide)
 return bytes(b)

# GU uses an integer base power here. Leave the quest's G4 Kushala rate,
# timings, guard impact, HTS shapes and status data alone. The final pair
# of each phase is multiplied by the runtime's 1.20 only while raised.
def nef_gu_body_power(data):
 assert hashlib.sha256(data).hexdigest()=='e2c46ae8dbfc3238a5b466d19491ff4928ff4aceec81725199dafc038090f4a9'
 assert data[:4]==b'HDE\0' and U(data,8)==85 and len(data)==16+32*85
 # 49..52 are the old preview fallbacks. Their raw XR 480 was a damage
 # presence flag in the source. Match the live tail (57/58) and dive (65/66).
 changes={49:(480,75),50:(480,80),51:(480,65),52:(480,75),
          53:(95,85), # awakening explosion
          57:(85,75),58:(95,80)} # ordinary / raised tail sweep
 b=bytearray(data)
 for idx,(before,after) in changes.items():
    offset=16+32*idx+4
    assert H(b,offset)==before
    struct.pack_into('<H',b,offset,after)
 assert all(H(b,20+32*i)==H(b,20+32*j) for i,j in [(49,57),(50,58),(51,65),(52,66)])
 return bytes(b)

def enemy(bank):
 path='arc/enemy/em024_02.arc'
 assert hashlib.sha256((source/path).read_bytes()).hexdigest()=='3433b46995809fc160e4f9e189fe2df183734224434ee5d6bb4e54ebd1cb2285'
 rows=arc(source/path)
 ret={(n,k):b for n,k,b in arc(rom/'arc/enemy/em024_00.arc')}
 changed={n for n,k,b in rows if (n,k) in ret and ret[n,k]!=b}
 assert len(rows)==1189 and sum((n,k) in ret and ret[n,k]!=b for n,k,b in rows)==98
 names={}
 for n,k,b in rows:
    if n.startswith('effect\\mod\\qe\\'):
        # P1 and Moru ship distinct copies of seven QE dependencies.
        names[n]=n.replace('effect\\mod\\qe\\','effect\\mod\\nf\\')
    elif n in changed or n.startswith(('shell\\em\\em024_00_shell00\\','arc\\shell\\em\\em024_00_shell')):
        new=n.replace('em024_00','em024_02').replace('cm202_002','nf202_002')
        if new==n and n.endswith('em024'):new=n[:-5]+'emN24'
        assert new!=n and len(new)==len(n),n
        names[n]=new
 replacements={key(n,k):key(names[n],k) for n,k,b in rows if n in names}
 final=[]
 for n,k,b in rows:
    if k==0x70bb64ba:
        assert n==r'enemy\hit_data\em024_00_attackdata' and names[n]==r'enemy\hit_data\em024_02_attackdata'
        b=nef_gu_body_power(b)
    elif k==0x3aabba02:
        assert n==r'enemy\cmd_tbl\em024_00_cmdtbl' and names[n]==r'enemy\cmd_tbl\em024_02_cmdtbl'
        b=nef_commands(b)
    elif k==0x73850d05:
        assert b[:4]==b'ARCS'
        refs=list(struct.iter_unpack('<II',b[12:]))
        assert H(b,6)==len(refs)
        refs.extend(key(nn,kk) for nn,kk,_ in rows if nn.startswith('shell\\em\\em024_00_shell00\\') and key(nn,kk) not in refs)
        b=b[:6]+struct.pack('<H',len(refs))+b[8:12]+b''.join(struct.pack('<II',*replacements.get(x,x)) for x in refs)
    elif k==0x33a84e14 and n.endswith('s4_em024_00'):
        b=bytearray(b)
        for o in range(28,346,4):struct.pack_into('<H',b,o,item(H(b,o)))
        b=bytes(b)
    elif k==0x6d5ae854 and b'effect\\mod\\qe\\' in b:
        b=b.replace(b'effect\\mod\\qe\\',b'effect\\mod\\nf\\')
    elif n in names and k in (0x4aa69872,0x5a525c16,0x1bcc4966,0x2749c8a8,0x6d5ae854):
        for old,new in sorted(names.items(),key=lambda i:-len(i[0])):
            if old.encode() in b:b=b.replace(old.encode(),new.encode())
    final.append((names.get(n,n),k,b))
 # Five inherited launchers retain seven references to native PEL / SE.
 # Keep their native keys byte-identical for steel and the shared resource
 # cache. Only launcher 175 and the private FILES row use NEF replacements.
 inherited={r'effect\pel\em\em024_00c',r'effect\pel\em\em024_00u',r'sound\se\em\em024_00\snd_em024_00'}
 keep=[(n,k,b) for (n,k),b in ret.items() if n in inherited]
 assert len(keep)==4
 final.extend(keep)
 music=r'sound\bgm\battle\bgm_nef'
 final.append((music,0x167dbbff,bank))
 put(path,arcpack.build(final))
 loaded=arc(out/path)
 assert loaded==final
 actual={key(n,k):(n,b)for n,k,b in loaded}
 assert len(actual)==len(final)
 assert not any(b'effect\\mod\\qe\\' in b for n,k,b in loaded)
 absent=set(names)-{n for n,k,b in loaded}
 assert not any(v.encode()+b'\0' in b for n,k,b in loaded for v in absent)
 for n,k,b in loaded:
    for m in re.findall(rb'effect\\mod\\nf\\[a-zA-Z0-9_\\]+',b):
        kind=0x241f5deb if k==0x2749c8a8 else 0x58a15856
        assert key(m.decode(),kind) in actual,(n,m)
 leaks=[n for n,k,b in loaded if (n,k) in ret and ret[n,k]!=b]
 assert not leaks,leaks[:3]
 shell=next(b for n,k,b in loaded if k==0x73850d05)
 assert all(pair in actual for pair in struct.iter_unpack('<II',shell[12:]))
 launcher=struct.unpack_from('<II',gu,0x15a0ce0+8*35330)
 assert replacements[launcher] in actual
 write('native/shell_key.h','#define NEF_SHELL_KEY 0x%08xu\n'%replacements[launcher][0]+'#define NEF_MUSIC_KEY 0x%08xu\n'%crc(music))
 host=struct.unpack_from('<51i',gu,U(gu,0x1732a68+23*4))
 assert dict(struct.iter_unpack('<II',gu[0x1597ea4:0x1597ea4+137*8]))[24]==23
 types=(repo/'plugins/mhgu-sdk-runtime/src/species/custom.rs').read_text().split('const TYPES: [u32; 51] = [')[1].split('];')[0]
 types=[int(v,0) for v in types.strip().rstrip(',').split(',')]
 slots=(repo/'crates/mhgu-sdk/src/monster/species/resources.rs').read_text().split('pub enum ResourceSlot {')[1].split('}')[0]
 enums={};pos=0
 for label,value in re.findall(r'(\w+)\s*(?:=\s*(\d+))?,',slots):
    if value:pos=int(value)
    enums[pos]=label;pos+=1
 audit=[];overrides=[];payload={}
 for i,f in enumerate(host):
    if f<0:audit.append(dict(slot=i,source='empty'));continue
    old=struct.unpack_from('<II',gu,0x15a0ce0+8*f)
    pair=replacements.get(old,old)
    assert pair[1]==types[i] and pair in actual,(i,pair)
    n,b=actual[pair];payload[i]=b
    if old!=pair:
        overrides.append('Resource { slot: ResourceSlot::%s, path: c"%s" },'%(enums[i],n.replace('\\','\\\\')))
    audit.append(dict(slot=i,source='GU 23' if pair==old else 'private',archive=path,member=n,type=hex(pair[1]),bytes=len(b),hash=hashlib.sha256(b).hexdigest()))
 assert len(payload)==39 and audit[35]['source']=='GU 23' and payload[28].startswith(b'HTS')
 assert H(payload[0],6)==49 and payload[37][:3]==b'EMC'
 assert audit[26]['source']=='private' and payload[26]==nef_gu_body_power(next(d for _,t,d in rows if t==0x70bb64ba))
 assert audit[37]['source']=='private' and payload[37]==nef_commands(next(d for _,t,d in rows if t==0x3aabba02))
 write('src/resources.rs' ,'use mhgu_sdk::monster::species::{Resource,ResourceSlot};\npub const RESOURCES:&[Resource]=&[\n'+'\n'.join(overrides)+'\n];\n')
 (run/'FILES.json').write_text(json.dumps(audit,indent=2))
 print('FILES',collections.Counter(x['source'] for x in audit),'ARCS',H(shell,6))
def quest():
    rows=arc(source/'loc/arc/quest/q0010295.arc')
    new=10010295
    names={'b_m27em024_00':'b_nef10295'}
    for n,k,d in rows:
        leaf=n.split('\\')[-1]
        if '0010295' in leaf:names[leaf]=leaf.replace('0010295',str(new))
        if k==0x5b3c302d:names[leaf]='rem_nef'+str(len(names))
    final=[]
    for n,k,d in rows:
        head,leaf=n.rsplit('\\',1);n=head+'\\'+names.get(leaf,leaf)
        b=bytearray(d)
        if k==0x1bbfd18e:
            assert U(b,12)==10295 and b[20]==27 and H(b,32)==H(b,42)==H(b,100)==24
            struct.pack_into('<I',b,12,new)
            for i in (32,42,100):struct.pack_into('<H',b,i,536)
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
        elif k==0x5b3c302d:b=fmt.patch_rewards(b,item)
        ext={0x1bbfd18e:'ext',0xe0bb1c:'qdl',0x242bb29a:'gmd'}.get(k)
        if ext:put(n.replace('\\','/')+'.'+ext,bytes(b))
        final.append((n,k,bytes(b)))
    path=f'loc/arc/quest/q{new}.arc'
    put(path,arcpack.build(final))
    assert len(final)==18 and arc(out/path)==final and [k for _,k,_ in rows[-9:]]==[k for _,k,_ in final[-9:]]
    jsonout('table/quest/nef.json',[dict(quest_id=new,star=14,group=[0,0,1],category='hub',unlock={'kind':'always'},required_species=536,icons=[6100])])
def av():
    atlas=tex.decode_gu(tex.parse(next(source.rglob('HD_cmn_micon01*.tex')).read_bytes()))
    tile=atlas[432:504,72:144]
    assert tile.shape==(72,72,4) and tile[:,:,3].any()
    put('GUI/nef/species/em024_02.tex',tex.encode_gu(tile,'rgba8',1))
    path=lab/'vendor/MHGU-DE-upstream/tools/snd_bgm.py'
    tree=ast.parse(path.read_text('utf8'))
    ctx={'struct':struct,'zlib':zlib}
    exec(compile(ast.Module(body=[n for n in tree.body if isinstance(n,ast.FunctionDef) and n.name in ('stqr_parse','stqr_build')],type_ignores=[]),str(path),'exec'),ctx)
    path='sound/bgm/battle/bgm_bt.stqr'
    st=ctx['stqr_parse']((source/path).read_bytes())
    retail=ctx['stqr_parse']((rom/path).read_bytes())
    assert st['seqs'][:-1]==retail['seqs'] and st['streams'][:-1]==retail['streams']
    assert U(st['seqs'][-1])==0x9f0 and U(st['seqs'][-1],92)==len(st['streams'])-1
    seq=bytearray(st['seqs'][-1])
    struct.pack_into('<I',seq,0,0x9f3)
    struct.pack_into('<I',seq,92,0)
    bank=ctx['stqr_build'](dict(head=st['head'],streams=[st['streams'][-1]],seqs=[bytes(seq)]))
    assert ctx['stqr_parse'](bank)['seqs']==[bytes(seq)]
    path='sound/bgm/battle/wav/bgm_em120_NefGarmat.opus'
    put(path,(source/path).read_bytes())
    return bank
if __name__=='__main__':
    items();quest();enemy(av())
