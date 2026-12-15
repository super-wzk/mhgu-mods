from stage import *
from frontier_quest import members,archive,emit,quest_messages,reward_table,EXT,MESSAGE,LINK,struct
import re,zlib
mods=out/'mods'
native=mods/mod/'romfs/nativeNX'
shen=mods/'15-em019-02-shen-gaoren/romfs/nativeNX'
nx=live/'data/romfs/nativeNX'
q=11003127
species=0x090c
old='10011580'
new=str(q)
origin=nx/'arc/enemy/em012_00.arc'
source=shen/f'loc/arc/quest/q{old}.arc'
lao=nx/'loc/arc/quest/q0011319.arc'
enemy='arc/enemy/em012_09.arc'
def dump(obj):return (json.dumps(obj,indent=2,ensure_ascii=False)+'\n').encode()
def read(p):return json.loads(p.read_bytes())
def decoded(p):return {(n,k):f() for n,k,_,_,f in members(p.read_bytes())}
def pick(p,kind):
 data,=[f() for n,k,_,_,f in members(p.read_bytes()) if k==kind]
 return data
# Same-length private model and material paths. Only BC3 colour endpoints change.
from fu_palette import transfer
from platforms import extend
from intro_lcm import CAMERA,intro_lcm
def skin(n,k,unpack):
 if k==CAMERA and n.endswith('em012_00_cam'):
  return n.replace('em012_00','em012_09'),intro_lcm(unpack())
 if n.startswith('enemy\\hit_data\\em012_00_') and k in (0x70bb64ba,0x5653c1b0):
  return n.replace('em012_00','em012_09'),extend(k,unpack())
 if not n.startswith(r'enemy\em012\em012_00\mod'+'\\'):return
 data=unpack()
 if k==0x2749c8a8:
  assert data.count(b'em012_00')==12
  data=data.replace(b'em012_00',b'em012_09')
 if k==0x241f5deb and n.endswith('_BM'):
  data=transfer(n,data)
 return n.replace('em012_00','em012_09'),data
titles={
'eng':('Ashen Lao-Shan Lung Draws Near!','Slay or repel Ashen Lao-Shan Lung','Protect the fortress. Weaken the dragon\r\nbefore time runs out.'),
'fre':('Le Lao-Shan Lung cendré approche','Tuer ou repousser le Lao-Shan Lung','Défendez la forteresse.'),
'ger':('Der Aschene Lao-Shan Lung naht','Erlege oder vertreibe Lao-Shan Lung','Verteidige die Festung.'),
'ita':('Si avvicina il Lao-Shan Lung cenere','Uccidi o respingi il Lao-Shan Lung','Difendi la fortezza.'),
'spa':('Se acerca el Lao-Shan Lung ceniza','Abate o repele al Lao-Shan Lung','Defiende la fortaleza.'),
'chT':('接近！岩山龍','討伐或擊退岩山龍','看來，我們的土地\r\n又一次陷入了危機。\r\n巨大的古龍，岩山龍，\r\n正從群山之中向村莊逼近。\r\n請立即前往砦，\r\n守護我們賴以生存的家園！'),
'chS':('接近！岩山龙','讨伐或击退岩山龙','看来，我们的土地\r\n又一次陷入了危机。\r\n巨大的古龙，岩山龙，\r\n正从群山之中向村庄逼近。\r\n请立即前往砦，\r\n守护我们赖以生存的家园！')}
clients={'chS':'公会会长','chT':'公會會長'}
icon_code=10050
icon_path='GUI/ashen/species/em012_09.tex'
def quest_icon():
 from PIL import Image
 import numpy as np,tex
 with Image.open(root/'icons/岩山龙.png') as img:
  return tex.encode_gu(np.array(img.convert('RGBA')),'rgba8')
plugin=Path(__file__).resolve().parents[2]/'plugins/em019-02-shen-gaoren'
nrofile='em019_02_shen_gaoren.nro'
plugin_key='15-em019-02-shen-gaoren/romfs/nativeNX/plugins/'+nrofile
stats=pick(lao,EXT)[102:114]
def leaf(x):
 return x.replace('b_shen_','b_ash_').replace('rem_shen61_','rem_ash3127_').replace(old,new)
def patch(name,kind,unpack):
 key=name.split('\\')[-1]
 path=name[:-len(key)]+leaf(key)
 data=bytearray(unpack())
 if kind==EXT:
  assert data[20:22]==bytes([51,0]) and data[31:35]==bytes([1,19,2,1])
  struct.pack_into('<I',data,12,q)
  data[18]=14
  for pos in (32,100):struct.pack_into('<H',data,pos,species)
  data[102:114]=stats
  data=data.replace(old.encode(),new.encode())
 elif kind==LINK:
  for off in range(12,len(data),20):
   k=leaf(data[off:off+16].split(b'\0')[0].decode()).encode()
   assert len(k)<16
   data[off:off+16]=k.ljust(16,b'\0')
 elif kind==MESSAGE:
  lang=name.split('\\')[0]
  _,fields=quest_messages(data)
  fields[0],fields[4],fields[2]=titles[lang]
  fields[1]=clients.get(lang,'FU 3127')
  if lang=='eng':fields[5]='Reward hits zero, the gate falls,\r\nor time expires before repel.'
  label=('questData_'+new).encode()
  payload='\0'.join(fields).encode()
  data=data[:40]+label+b'\0'+payload
  struct.pack_into('<II',data,32,len(payload),len(label))
 elif kind==0x2553701d:
  data=bytearray(next(f() for n,k,_,_,f in members(lao.read_bytes()) if n.endswith('b_m26em012_00')))
  struct.pack_into('<I4f',data,12,1,20025*360/65536,-9200.,-266.827,-2000.)

 elif kind==0x5b3c302d:
  data=next(f() for n,k,_,_,f in members(lao.read_bytes()) if n.endswith('rem_131120' if key.endswith('0') else 'rem_230087'))
  if key.endswith('0'):
   from ashen_gear import patch_main
   return patch_main(path,kind,lambda:data)
 elif kind==0x54539aee:data=pick(lao,kind)
 elif path==name:return
 if kind in (EXT,LINK,MESSAGE):
  emit(native,path.replace('\\','/')+{EXT:'.ext',LINK:'.qdl',MESSAGE:'.gmd'}[kind],data)
 return path,bytes(data)

if __name__=='__main__':
 from update_intro import update
 update()
