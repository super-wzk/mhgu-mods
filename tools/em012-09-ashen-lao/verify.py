from package import *
b=(root/'port-lab/quest-box/build/main.bin').read_bytes()
import csv,collections,hashlib,capstone
from elftools.elf.elffile import ELFFile
p=d.parent/'frontier-ashen-lao-20261215'
def rows(file):return list(csv.reader((p/file).open(encoding='utf-8-sig')))[1:]
def report(file,data):
 report_dir=out/'核对/岩山龙'
 report_dir.mkdir(exist_ok=True)
 with (report_dir/file).open('w',encoding='utf-8-sig',newline='') as f:csv.writer(f).writerows(data)
def gu(key):return struct.unpack_from('<II',b,0x15a0ce0+key*8)
def crc(n):return ~zlib.crc32(n.encode())&0xffffffff
def digest(v):return hashlib.sha256(v).hexdigest()
def word(s,i):return struct.unpack_from('<I',s,i)[0]
assert word(b,0x1732a68+116*4)==0x159df5c
assert species not in struct.unpack_from('<274I',b,0x1597ea4)[::2]
assert word(b,0x1731e2c+4*116)==0x1851938
for i,v in [(0,0xd78344),(4,0xd78440),(0x50,0x94e250),(0xcc,0xca128),(0x1dc,0xd78794),(0x1f4,0xd789f4),(0x1fc,0xd79b8c),(0x2a8,0xd78a8c),(0x3dc,0x75224)]:
 assert word(b,0x17a76fc+i)==v
bank=decoded(native/enemy)
from ashen_bgm import bank_path,build_bank
assert word(b,0x17a76fc+0x98)==0xd7b314
assert (native/bank_path).read_bytes()==build_bank()
assert (native/bank_path).stat().st_size>0
from ashen_gear import CARVE,carve,gear_files,validate,patch_main
payload=gear_files()
validate(payload)
assert all((native/path).read_bytes()==v for path,v in payload.items())
assert CARVE.encode()+b'\0' in (mods/plugin_key).read_bytes()
hd=read(out/'launch-manifest.json').get('ashen_hd_sha')
if hd:
 from frontier_skin import check as check_skin
 assert sha(native/enemy)==hd
 check_skin(bank)
inventory=[['slot','name','retail id','type','binding','actual path','carrier','sha256']]
bound={}
for i,key,addr,num,hash0,k,n,h,_ in rows('GU012-files.csv'):
 num=int(num)
 if i.isdigit():assert struct.unpack_from('<i',b,0x159df5c+4*int(i))[0]==num
 if num<0:
  inventory.append([i,key,num,'','native empty' if num==-1 else 'D784BC special dispatch','','',''])
  continue
 k=int(k,0)
 assert gu(num)==(int(hash0,0),k)==(crc(n),k)
 override=i in ['0','3','11','26','28','50']
 if override:n=n.replace('em012_00','em012_09')
 v=bank[n,k]
 if i=='50':
  original=decoded(origin)[n.replace('em012_09','em012_00'),k]
  assert digest(original)==h and n==CARVE and v==carve(original)
  h=digest(v)
 if i=='0' and hd:
  assert digest(decoded(origin)[n.replace('em012_09','em012_00'),k])==h
  h=digest(v)
 if i=='11':
  original=pick(origin,CAMERA)
  assert digest(original)==h and v==intro_lcm(original)
  assert word(v,8+4*70)==len(original) and word(v,len(original)+32)==2014
  h=digest(v)
 if i in ['26','28']:
  original=decoded(origin)[n.replace('em012_09','em012_00'),k]
  assert digest(original)==h and v==extend(k,original)
  h=digest(v)
 assert digest(v)==h
 bound[key]=v
 inventory.append([i,key,num,hex(k),'SDK override' if override else 'native',n,enemy,h])
assert len(inventory)==54
report('FILES.csv',inventory)
model=bound['Model']
num=struct.unpack_from('<H',model,6)[0]
mapping=model[word(model,36)+152*num:][:256]
assert num==51
body=bound['Body']
assert word(body,8)==55
joints=[j for i in range(55) for j in struct.unpack_from('<HH',body,16+i*44) if j!=65535]
assert max(mapping[j] for j in joints)<num
assert word(bound['Tuning'],56)==25000
tex=[n for n,k in bank if k==0x241f5deb and 'em012_09' in n]
if not hd:
 assert len(tex)==6
 mrl=next(v for (n,k),v in bank.items() if k==0x2749c8a8 and n.endswith('em012_09'))
 for n in tex:assert n.encode()+b'\0' in mrl
 for n,k,_,_,f in members(origin.read_bytes()):
  if n.endswith('_BM') and 'em012_00' in n:
   x=f();y=bank[n.replace('em012_00','em012_09'),k]
   assert x!=y and x[:64]==y[:64] and all(x[i:i+8]==y[i:i+8] and x[i+12:i+16]==y[i+12:i+16] for i in range(64,len(x),16))
motions={int(r[3],0):int(r[6]) for r in rows('GU012-clips.csv')}
events=rows('GU012-events.csv')
for row,ids in [(2,[514]),(18,[31]),(1,[513]),(3,[515]),(4,[516]),(5,[517]),(7,[32]),(19,[30]),(9,[2]),(8,[3]),(10,[4]),(11,[5]),(12,[8,11]),(13,[14,17]),(14,[13]),(15,[19]),(17,[1])]:
 for clip in ids:
  lmt=bound['Motion'+str(clip>>8)]
  assert word(lmt,word(lmt,8+4*(clip&255))+8)==motions[clip]
  assert any(int(r[0])==row and int(r[6],0)==clip for r in events)
for r in events:
 if int(r[0]) in (1,2,3,4,5,7,8,9,18,19) and r[5]=='1':
  assert bound['Attack'][16+32*int(r[14])+25]==int(r[21])
  count,offset=struct.unpack_from('<II',bound['HitSize'],16+int(r[21])*8)
  assert all(mapping[struct.unpack_from('<H',bound['HitSize'],offset+48*i)[0]]<num for i in range(count))
print('FILES 51+2, model 51, BDD 55, march, combat, posture events and hit shapes checked')
quest=decoded(native/f'loc/arc/quest/q{q}.arc')
main=r'quest\rem\rem_ash3127_0'
assert quest[main,0x5b3c302d]==patch_main(main,0x5b3c302d,lambda:decoded(lao)[r'quest\rem\rem_131120',0x5b3c302d])[1]
ext=next(v for (n,k),v in quest.items() if k==EXT)
assert word(ext,12)==q and ext[18]==14 and ext[20:23]==bytes([51,0,35])
assert all(struct.unpack_from('<H',ext,i)[0]==species for i in [32,100])
assert struct.unpack_from('<I4f',next(v for (n,k),v in quest.items() if k==0x2553701d),12)==(1,20025*360/65536,-9200,struct.unpack('<f',struct.pack('<f',-266.827))[0],-2000)
reg=read(native/'table/quest/ashen-lao.json')[0]
assert reg['icons']==[icon_code] and ext[214:219]==bytes(5)
assert (native/icon_path).read_bytes()==quest_icon()
assert icon_path[:-4].replace('/','\\').encode()+b'\0' in (mods/plugin_key).read_bytes()
for lang,client in clients.items():
 name=f'{lang}\\quest\\questData\\questData_{q}_{lang}'
 data=quest[name,MESSAGE]
 assert data==(native/(name.replace('\\','/')+'.gmd')).read_bytes()
 assert quest_messages(data)[1][:3]==[titles[lang][0],client,titles[lang][2]]
print('quest GMD archive and loose files, icon',icon_code,'and species texture checked')
assert (reg['quest_id'],reg['star'],reg['required_map'],reg['required_species'])==(q,14,51,species)
assert pick(source,EXT)[20:22]==bytes([51,0])
assert any(n.endswith('z_m51d_034') for n,k in quest)
assert all('m61' not in n and b'm61' not in blob for (n,k),blob in quest.items())
assert sha(native/enemy)==read(out/'launch-manifest.json')['ashen_files'][mod+'/romfs/nativeNX/'+enemy]
assert (native/f'loc/quest/questData/questData_{q}.ext').read_bytes()==ext
registry=root/'项目文档/挂钩表'
snapshot=registry/'版本'/read(registry/'当前.json')['version']
expected_nros=read(snapshot/'来源.json')['nros']
assert len(expected_nros)==28 and plugin_key in expected_nros
expected_nros[plugin_key] = sha(plugin/nrofile)
assert pick(source,0x26bec21c)==pick(native/f'loc/arc/quest/q{q}.arc',0x26bec21c)
assert read(out/'launch-manifest.json')['nros'] == expected_nros
link=next(v for (n,k),v in quest.items() if k==LINK)
for i in range(8,len(link),20):
 key=link[i+4:i+20].split(b'\0')[0].decode()
 assert any(n.endswith(key) and k==word(link,i) for n,k in quest)
assert not any(old in n or old.encode() in v or 'shen' in n for (n,k),v in quest.items())
assert sum(k==MESSAGE for n,k in quest)==7
scene={}
for path in [*sorted((shen/'arc/stage/m51d').glob('*.arc')),shen/'loc/arc/stage/map_com/m51.arc',*(shen/'eng/arc/stage').rglob('*.arc')]:
 for n,k,_,_,f in members(path.read_bytes()):scene[n.lower(),k]=path.relative_to(shen).as_posix()
assert sha(shen/'loc/arc/stage/map_com/m51.arc')=='6808c83f8c5734d3deff5db4e9e85453f5f2588fae0ca5e0c3a8be0fe8129c82'
audit=[['key','native hash','native type','m51 path','type','SDK outcome','carrier']]
def slot(id,k,n,req=False):
 h,kind=gu(id) if id<0x7f000000 else (0,0)
 path=scene.get((n.lower(),k),'')
 audit.append([hex(id) if id>=0x7f000000 else id,hex(h),hex(kind),n,hex(k),'redirect' if path else 'null',path])
 if req:assert path,n
for a in range(7):
 t='m51a%02dd'%a
 pre=f'stage\\m51d\\{t}\\'
 for j,suf in enumerate(['g00','w00','g00-shell','w00-shell','cam']):
  slot(41513+364*j+26+a,0x51fc779f,pre+'collision\\'+t+'-a-'+suf,True)
 for key,k,n in [(43333,0x065375d5,t+'-info'),(43725,0x4c0db839,'sdl\\'+t+'-f'),(51007,0x58a15856,t),(53452,0x6b41a2f9,'etc\\'+t+'-cam')]:
  slot(key+26+a,k,pre+n,key!=53452)
 for key,k,n in [(51996+26,0x2543b93e,'sound\\call\\map\\m51d\\'+t),(52724+26,0x1bcc4966,'sound\\se\\map\\m51d\\'+t+'\\snd_'+t),(53872+26,0x1e329efc,'relation\\m51\\'+t[:-1]),(54337,0x450a16e3,'stage\\_point_pos\\map51\\'+t[:-1]),(54531,0x5f36b659,'stage\\_way_point\\map51\\'+t[:-1]),(55369,0x22948394,'eng\\GUI\\01_quest\\map\\m51\\'+t[:-1]+'dn')]:
  slot(key+a,k,n)
 for j in range(16):slot(48095+104+4*a+j if j<4 else 0x7f000000+16*a+j,0x4c0db839,pre+'sdl\\'+t+f'-k{j+1:02}')
audit.append(['44453-48094','','','carrier extras','','suppress',''])
for key,k,n in [(43697,0x6ff78212,'stage/m51d/m51d'),(51735,0x58a15856,'stage/m51d/m51d-item/m51d-item'),(51790,0x58072136,'table/snd_fs_ase51'),(51817,0x232e228c,'sound/se/map/m51d/snd_m51d'),(51848,0x2b40ae8f,'sound/se/map/m51d/snd_m51d'),(51880,0x167dbbff,'sound/bgm/map/m51d/bgm_m51d'),(51912,0x6fcc7ad4,'effect/pec/pec_m51d'),(51968,0x5a525c16,'effect/pel/st/m51_000'),(53816,0x5a525c16,'effect/pel/st/m51_100'),(53844,0xc6d4399,'table/stage/setItemData/m51d'),(54244,0x2dd067f,'table/stage/kowareObjData/m51d'),(54738,0x25fd693f,'stage/m51d/m51d_g'),(55047,0x52776ab1,'stage/m51d/m51d'),(55075,0x0947f3c8,'enemy/area_patrol/_map51'),(55103,0x15e98d21,'enemy/area_select/_map51'),(55132,0x22948394,'eng/GUI/01_quest/map/m51/map51dn')]:
 slot(key+2,k,n.replace('/','\\'),key in (43697,55075,55103))
from fort_trees import omit,archive_path,relative
assert sha(archive_path)==read(out/'launch-manifest.json')['ashen_files'][relative]
assert {r[3] for r in audit if r[0] in (48215,48216) and r[5]=='null'}==omit
assert all(r[5]=='redirect' for r in audit if r[0] in (48211,48212,48219))
report('m51.csv',audit)
print('m51',collections.Counter(x[5] for x in audit[1:]))
elf=ELFFile(open(plugin/'target/armv7a-none-eabi/release/libem019_02_shen_gaoren.so','rb'))
nro=(mods/plugin_key).read_bytes()
assert b'mhgu::BattleBgmV1' in nro and bank_path[:-5].replace('/','\\').encode()+b'\0' in nro
assert all(elf.get_section_by_name('.symtab').get_symbol_by_name(k) for k in ('ash_bgm_phase','ash_hit_music'))
print('BBG1 Lao 1/2/3, private STQR, native streams, private hit slot checked')
imports=[s.name for s in elf.get_section_by_name('.dynsym').iter_symbols() if not s['st_value'] and s.name]
assert set(imports)<={'__aeabi_unwind_cpp_pr0','__aeabi_unwind_cpp_pr1','forge_hook_create','forge_patch_create','malloc','free','forge_mem_getMainTextAddr','forge_log_getLevel','forge_log','realloc'}
calls=[['function','start','site','instruction','operand']]
for s in elf.get_section_by_name('.symtab').iter_symbols():
 if s['st_info']['type']=='STT_FUNC':
  start=s['st_value'];size=s['st_size']
  for ins in capstone.Cs(capstone.CS_ARCH_ARM,capstone.CS_MODE_ARM).disasm(nro[start:start+size],start):
   if ins.mnemonic in ['bl','blx','bx','b'] or ins.mnemonic.startswith('v'):
    calls.append([s.name,hex(start),hex(ins.address),ins.mnemonic,ins.op_str])
report('NRO-calls.csv',calls)
print('quest spawn, links, NRO imports',len(imports),'external FP 0')
