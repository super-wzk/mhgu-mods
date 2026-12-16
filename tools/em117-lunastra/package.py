"""Build the Lunastra content directory from user-provided source assets."""
import argparse
import csv
import hashlib
import json
import shutil
import struct
import sys
import zlib
from pathlib import Path

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "tools"))
from frontier_quest import members, archive, emit, quest_messages, reward_table, EXT, LINK, MESSAGE

l = root / "plugins/em117-lunastra"
cli = argparse.ArgumentParser(description=__doc__)
cli.add_argument("--native", type=Path, required=True, help="GU 1.4 nativeNX")
cli.add_argument("--tower", type=Path, required=True, help="Molten Tigrex map 54 nativeNX")
cli.add_argument("--assets", type=Path, required=True, help="em117_00.arc and .tex")
cli.add_argument("--weapons", type=Path, required=True, help="Source and converted weapon files under source/ and arc/")
cli.add_argument("--output", type=Path, required=True, help="New nativeNX output directory")
args = cli.parse_args()
native, tower, assets, g = args.output, args.tower, args.assets, args.weapons
if native.exists() and any(native.iterdir()):
    cli.error("Use a new output directory")
q=11023344
old='10011375'
new=str(q)
def dump(obj):return (json.dumps(obj,indent=2,ensure_ascii=False)+'\n').encode()
def read(p):return json.loads(p.read_bytes())
titles={
'eng':('Empress of the Tower','Slay a Lunastra'),
'fre':('Impératrice de la tour','Tuer une Lunastra'),
'ger':('Herrin des Turms','Erlege eine Lunastra'),
'ita':('Imperatrice della torre','Uccidi una Lunastra'),
'spa':('Emperatriz de la torre','Abate a una Lunastra'),
'chT':('傲炎妃坐鎮古塔','討伐一頭炎妃龍'),
'chS':('傲炎妃坐镇古塔','讨伐一头炎妃龙')}
# Frontier mhfinf.bin, quest 23344, text table 0xD67E0, slots 6 (client) and 7 (request).
requests_by_lang={
 'chS':('猎人公会',[
  '炎之国的王妃，炎妃龙，',
  '出现在了古塔的顶端。',
  '其身躯极为庞大，散发着迄今为止',
  '从未感受过的压倒性威严，',
  '情况十分危险。',
  '由于前往当地的手段有限，',
  '请独自一人前往讨伐。']),
 'chT':('獵人公會',[
  '炎之國的王妃，炎妃龍，',
  '出現在了古塔的頂端。',
  '其身軀極為龐大，散發著迄今為止',
  '從未感受過的壓倒性威嚴，',
  '情況十分危險。',
  '由於前往當地的手段有限，',
  '請獨自一人前往討伐。']),
 'eng':("Hunter's Guild",[
  'Lunastra, Empress of Flame, has',
  'appeared atop the Tower. Her sheer',
  'size and overwhelming presence',
  'surpass anything we have ever seen.',
  'The danger is extreme. We can only',
  'send one hunter to the summit.',
  'Please slay her on your own.']),
 'fre':('Guilde des chasseurs',[
  "Lunastra, l'impératrice des flammes,",
  'est apparue au sommet de la Tour.',
  "Jamais nous n'avons vu de créature",
  'si imposante et si intimidante.',
  "Le danger est extrême. L'accès au",
  'sommet est limité à un chasseur.',
  'Vous devrez la terrasser en solo.']),
 'ger':('Jägergilde',[
  'Lunastra, die Kaiserin der Flammen,',
  'ist auf der Turmspitze erschienen.',
  'Noch nie haben wir ein so gewaltiges',
  'und ehrfurchtgebietendes Wesen',
  'gesehen. Die Gefahr ist enorm.',
  'Nur ein Jäger kann die Spitze',
  'erreichen. Erlege sie im Alleingang!']),
 'ita':('Gilda dei cacciatori',[
  "Lunastra, l'imperatrice delle fiamme,",
  'è apparsa in cima alla Torre.',
  'Non abbiamo mai visto una creatura',
  'così imponente e maestosa.',
  'Il pericolo è enorme. Possiamo',
  'mandare in cima un solo cacciatore.',
  'Dovrai abbatterla in solitaria.']),
 'spa':('Gremio de cazadores',[
  'Lunastra, la emperatriz de las llamas,',
  'ha aparecido en lo alto de la Torre.',
  'Jamás habíamos visto una criatura',
  'tan enorme e imponente.',
  'El peligro es extremo. Solo podemos',
  'enviar a un cazador a la cima.',
  'Tendrás que abatirla en solitario.'])}
ref=args.native/'loc/arc/quest/q0041016.arc'
none={n.split('\\')[0]:quest_messages(f())[1][6] for n,k,_,_,f in members(ref.read_bytes()) if k==MESSAGE}
source=tower/f'loc/arc/quest/q{old}.arc'
rem={'rem_t113750':'rem_l233440','rem_t113751':'rem_l233441'}
def leaf(x):return rem.get(x,x.replace('b_mt10011375','b_lu11023344').replace(old,new))
def patch(name,kind,unpack):
 key=name.split('\\')[-1]
 path=name[:-len(key)]+leaf(key)
 data=bytearray(unpack())
 if kind==EXT:
  assert data[20:22]==bytes([54,1]) and data[31:35]==bytes([1,32,2,1]) and data[100:102]==bytes([32,2])
  struct.pack_into('<I',data,12,q)
  for pos in (32,100):struct.pack_into('<H',data,pos,117)
  # GU 3BCA04 reads both conditions. Index 47 caps the posted party at one hunter.
  assert data[26]==12 and data[27] in (0,47)
  data[27]=47
  data[40:46]=bytes(6)
  ref_ranks=[]
  for quest in ("q0011416","q0011417"):
   ex=next(u() for _,k,_,_,u in members((args.native/f'loc/arc/quest/{quest}.arc').read_bytes()) if k==EXT)
   assert ex[18]==14 and ex[100:102]==bytes((27,0))
   ref_ranks.append(ex[105:108])
  assert ref_ranks[0]==ref_ranks[1]==bytes((81,115,93))
  data[105:108]=ref_ranks[0]
  data[214:219]=bytes(5)
  data=data.replace(old.encode(),new.encode())
  assert all((new+'_'+lang).encode() in data for lang in titles)
 elif kind==LINK:
  for off in range(12,len(data),20):
   key0=data[off:off+16].split(b'\0')[0].decode()
   k=leaf(key0).encode()
   assert len(k)<16
   data[off:off+16]=k.ljust(16,b'\0')
 elif kind==MESSAGE:
  lang=name.split('\\')[0]
  _,fields=quest_messages(data)
  fields[0],fields[4]=titles[lang]
  fields[1],lines=requests_by_lang[lang]
  fields[2]='\r\n'.join(lines)
  fields[6]=none[lang]
  label=('questData_'+new).encode()
  payload='\0'.join(fields).encode()
  data=data[:40]+label+b'\0'+payload
  struct.pack_into('<II',data,32,len(payload),len(label))
 elif key in rem:
  data=reward_table(read(l/'quest-drops.json') if key.endswith('0') else [],{it['id'] for it in read(l/'materials.json')['items']})
 elif path==name:return
 if kind in (EXT,LINK,MESSAGE):
  emit(native,path.replace('\\','/')+{EXT:'.ext',LINK:'.qdl',MESSAGE:'.gmd'}[kind],data)
 return path,bytes(data)
def package():
 import shutil
 shutil.copytree(l/'gear',native,dirs_exist_ok=True)
 arc=archive(source,patch)
 emit(native,f'loc/arc/quest/q{q}.arc',arc)
 manifest=dict(quest_id=q,category='hub',star=14,prowler=False,group=[0,0,1],required_map=54,required_species=117,unlock={'kind':'always'},icons=[10064])
 emit(native,'table/quest/lunastra.json',dump([manifest]))
 from lunastra_effects import warning_arc
 enemy=warning_arc(assets/'em117_00.arc',l,l/'em117_lunastra.nro')
 emit(native,'arc/enemy/em117_00.arc',enemy)
 emc,=[f() for n,k,_,_,f in members(enemy) if k==0x3aabba02]
 emit(native,'enemy/em117_00/main.emc',emc)
 emit(native,'GUI/frontier/species/em117_00.tex',(assets/'em117_00.tex').read_bytes())
 emit(native,'plugins/em117_lunastra.nro',(l/'em117_lunastra.nro').read_bytes())

 with (l/'models.csv').open(encoding='utf-8-sig',newline='') as fp:
  records=list(csv.DictReader(fp))
 assert len(records)==6
 for row in records:
  k=int(row['GU类别'])
  emit(native,f'arc/weapon/lunastra/w{k:02}/model.arc',weapon_arc(row,k))
 ex=(native/f'loc/quest/questData/questData_{q}.ext').read_bytes()
 assert ex[20]==54 and ex[26:28]==bytes([12,47])
 assert [get() for _,kind,_,_,get in members(arc) if kind==EXT]==[ex]
 print(f'Lunastra {q}, map 54, {len(records)} weapons')

MOD=0x58a15856
MRL=0x2749c8a8
def part(raw,index):
 # mhgu-resource model::encode_with_ids. Two independent roots, one mesh per root.
 nj,nm,nt=struct.unpack_from('<3H',raw,6)
 ng,bone,group,names,mesh,vb,ib0,end=struct.unpack_from('<8I',raw,32)
 assert (nj,nm,nt,ng,end)==(5,2,2,2,len(raw)) and raw[bone+3*24+1]==255
 start,num=[(0,3),(3,2)][index]
 joints=bytearray(raw[bone+24*start:bone+24*(start+num)])
 for i in range(num):
  a=24*i
  joints[a]=joints[a+2]=i
  if joints[a+1]!=255:joints[a+1]-=start
 for matrix in (bone+nj*24,bone+nj*88):
  joints+=raw[matrix+64*start:matrix+64*(start+num)]
 joints+=bytes(range(num))+bytes([255])*(256-num)
 groups=bytearray(raw[group+32*index:group+32*(index+1)])
 struct.pack_into('<I',groups,0,0)
 row=bytearray(raw[mesh+48*index:mesh+48*(index+1)])
 nv=struct.unpack_from('<H',row,2)[0]
 offset,layout,first,count=struct.unpack_from('<4I',row,16)
 assert layout==0x14d40022 and row[10]==28
 verts=bytearray(raw[vb+offset:vb+offset+nv*28])
 for i in range(nv):
  a=28*i+16
  assert start<=verts[a]<start+num
  for j in range(a,a+4):
   verts[j]=verts[j]-start if start<=verts[j]<start+num else 0
 indices=raw[ib0+2*first:ib0+2*(first+count+1)]
 assert indices[-2:]==b'\xff\xff' and all(i<nv or i==65535 for i, in struct.iter_unpack('<H',indices))
 row[4]=0
 struct.pack_into('<I',row,16,0)
 struct.pack_into('<I',row,24,0)
 struct.pack_into('<H',row,38,1)
 base=mesh+96+144*(raw[mesh+37] if index else 0)
 env=bytearray(raw[base:base+144*row[37]])
 for i in range(row[37]):env[144*i]-=start
 outmod=bytearray(raw[:132])
 struct.pack_into('<3H6I',outmod,6,num,1,nt,nv,count+1,0,len(verts),0,1)
 struct.pack_into('<I',outmod,128,row[37])
 # Keep the original quantization box, inverse matrices, UV and MRL material indices.
 for i,block in enumerate([joints,groups,raw[names:mesh],row+env,verts,indices,b'']):
  struct.pack_into('<I',outmod,36+i*4,len(outmod))
  outmod+=block
 return bytes(outmod)
def weapon_arc(v,k):
 file=g/'arc'/v['GU转换档案']
 for f,field in [(file,'转换SHA256'),(g/'source'/v['原始成员'],'原始SHA256')]:
  assert hashlib.sha256(f.read_bytes()).hexdigest()==v[field]
 raw=file.read_bytes()
 if k not in (1,3,11):return raw
 rec=[]
 for n,h,flags,packed,get in members(raw):
  if h not in (MOD,MRL):
   rec.append((n,h,flags,packed))
   continue
  assert n==v['资源名']
  for index,suffix in enumerate(['','_sub']):
   data=part(get(),index) if h==MOD else get()
   rec.append((n+suffix,h,(flags&0xe0000000)|len(data),zlib.compress(data)))
 outarc=bytearray(raw[:12])+bytearray(0x8000-12)
 struct.pack_into('<H',outarc,6,len(rec))
 for i,(n,h,flags,packed) in enumerate(rec):
  struct.pack_into('<64s4I',outarc,12+80*i,n.encode(),h,len(packed),flags,len(outarc))
  outarc+=packed
 return bytes(outarc)


if __name__ == '__main__':
    package()
