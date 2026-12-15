"""Only final forms, installed into the All-02 Ashen Lao content directory."""
from package import *
import importlib.util, csv, hashlib
work=d/'gear'
GEAR=232
HORN,SHELL=20489,20490
CARVE=r'enemy\hagi\hagi_s4_em012_09'
qpath=f'loc/arc/quest/q{q}.arc'
def text(zh,tw,en,jp):
 return dict(chS=zh,chT=tw,jpn=jp,**{k:en for k in ('eng','fre','ger','ita','spa')})
# FZ mhfdat.bin 489/490 and the three descriptions in weapon-source/equipment.csv.
def items():
 rows=[]
 for i,zh,tw,en,jp,desc,trad,eng,jdesc,icon,sell in [
  (HORN,'老山龙的苍角','老山龍的蒼角','Lao-Shan Azurehorn','老山龍の蒼角',
   '从岩山般的巨龙身上切下的苍色巨角。\r\n珍贵得足以收入王室的宝库。',
   '從岩山般的巨龍身上切下的蒼色巨角。\r\n珍貴得足以收入王室的寶庫。',
   'An azure horn cut from a dragon as vast as a mountain. A treasure fit for a royal vault.',
   'ひとつの岩山のような巨大龍\r\nから切り出された蒼色の角。\r\n宝物庫に納められるほどの品。',10,9250),
  (SHELL,'老山龙的苍甲壳','老山龍的蒼甲殼','Lao-Shan Azure Shell','老山龍の蒼甲殻',
   '从岩山般的巨龙身上切下的苍色甲壳。\r\n仅仅一片，就大得如同整块岩盘。',
   '從岩山般的巨龍身上切下的蒼色甲殼。\r\n僅僅一片，就大得如同整塊岩盤。',
   'An azure shell cut from a mountain of a dragon. A single plate is as vast as a slab of bedrock.',
   'ひとつの岩山のような巨大龍\r\nから切り出された蒼色の甲殻。\r\n大きさはもはや岩盤に近い。',92,6300)]:
  rows.append(dict(id=i,name=text(zh,tw,en,jp),description=text(desc,trad,eng,jdesc),rarity=7,
    icon_type=icon,icon_color=5,sort_id=4000+i-20000,max_carry=99,se_type=0,sell_price=sell,
    buy_price=sell*10,category_value=0,category_types=[0]*8,item_type=0,account=False,
    supply=False,eatable=False,show_window=False,appraise=False,chougou=False,infinity=False))
 return dict(items=rows)

def carve(blob):
 # Preserve the body and back point layout, group headers and all native rolls.
 data=bytearray(blob)
 for off in (28,56):
  assert struct.unpack_from('<H',data,off)[0] in (1649,SHELL)
  struct.pack_into('<H',data,off,SHELL)
 return bytes(data)
def patch_carve(n,k,get):
 if n in (CARVE,CARVE.replace('_09','_00')) and k==0x33a84e14:
  return CARVE,carve(get())
def patch_main(n,k,get):
 if n==r'quest\rem\rem_ash3127_0' and k==0x5b3c302d:
  v=bytearray(get())
  assert v[8:10]==bytes([1,7]) and struct.unpack_from('<H',v,24)[0] in (1649,SHELL)
  struct.pack_into('<H',v,24,SHELL)
  return n,bytes(v)
def breaks():
 raw=next(f()for n,k,_,_,f in members((nx/'loc/arc/result.arc').read_bytes()) if n==r'quest\bui\bui_s4')
 row=raw[8+75*462:8+76*462]
 assert row[:12]==bytes.fromhex('0c00 1402 1e02 2803 3203 3c03')
 groups=[]
 pos=38
 for i in range(5):
  code,count=row[2+i*2:4+i*2]
  assert code==20+10*i
  entries=[]
  for _ in range(count):
   weight,qty,it=struct.unpack_from('<BBH',row,pos)
   entries.append(dict(item={1650:HORN,1649:SHELL}.get(it,it),quantity=qty,weight=weight))
   pos+=4
  assert row[pos:pos+4]==b'\xff\0\0\0' and sum(e['weight'] for e in entries)==100
  pos+=4
  groups.append(dict(condition='part_break_'+str(i+1),entries=entries))
 return dict(rewards=[dict(species=species,rank=4,groups=groups)])

def recipe(materials):
 # Same direct forge key convention as the single-level Abyssal weapons.
 assert len(materials)<=4 and materials[0][0]==SHELL
 m=materials+[(0,0)]*(4-len(materials))
 return dict(level=1,items=[x for x,_ in m],nums=[n for _,n in m],category=0,rank=0,
             pieces=[0]*3,piece_nums=[0]*3,display_flag=0,keys=[2,0,0,0])
smith={
 2:('ham192','龍滅棍','Dragon Demolisher',
   '每击倒一头龙，棍身的群青色便更深一分。\r\n专为屠龙而生，蕴藏着骇人的龙属性之力。',
   '每擊倒一頭龍，棍身的群青色便更深一分。\r\n專為屠龍而生，蘊藏著駭人的龍屬性之力。',
   'Its blue deepens with every dragon slain. A hammer imbued with fearsome dragon power.',
   [(SHELL,3),(1652,1),(332,1)]),
 4:('hbg213','老山龍炮·地','Lao-Shan Cannon Terra',
   '集顶级素材与尖端工艺于一身，\r\n造就了这门最强的弩炮。\r\n如此巨炮，必将名垂青史。',
   '集頂級素材與尖端工藝於一身，\r\n造就了這門最強的弩炮。\r\n如此巨炮，必將名垂青史。',
   'The finest materials and the latest craft gave rise to a mighty bowgun destined for legend.',
   [(SHELL,4),(1652,1),(1660,1),(1592,1)]),
 1:('one329','己龍劍【蒼鬼】','Azure Ogre Sword',
   '得益于新素材，苍蓝的龙剑终于展现真力。\r\n见识过它的威力，甚至会同情起龙来。',
   '得益於新素材，蒼藍的龍劍終於展現真力。\r\n見識過它的威力，甚至會同情起龍來。',
   'New materials awaken this azure blade’s true power. One almost feels sorry for the dragons.',
   [(SHELL,3),(HORN,1),(6024,5)])}
def equipment():
 spec=importlib.util.spec_from_file_location('abyssal_gear',d.parent/'bbg1/mhgu-mods/tools/em046-02-abyssal-lagiacrus/gear.py')
 common=importlib.util.module_from_spec(spec)
 spec.loader.exec_module(common)
 design=read(work/'main/design.json')
 resident=nx/'loc/arc/resident.arc'
 assert sha(resident)==design['原表SHA256']
 audit=read(d.parent/'lucent/integration/MOLTEN-2026-11-24/reports/weapon-balance-2026-11-26/audit.json')['stock_gu']
 weapons=d.parent/'frontier-ashen-lao-20261215/weapon-source/equipment.csv'
 descriptions={int(r['原ID']):r['说明']for r in csv.DictReader(weapons.open(encoding='utf-8-sig'))}
 results={}
 for x in design['装备']:
  s=x['设计']
  ref=x['对照'][0]
  k=ref['类别']
  tag=f'w{k:02}'
  donor=next(r for r in audit if r['nn']==k and r['id']==ref['原生装备行'] and r['terminal'])
  base=donor['base_record']
  row=donor['level_record'].copy()
  assert row['mIndex']==ref['原生等级行'] and s['等级数']==1 and not s['后继']
  edge=None
  if k==4:
   assert all(row[key]==value for key,value in x['原生等级行保留字段'].items())
  else:
   sharp=x['斩味']
   row['mKireType']=sharp['type']
   row['mKireLevel']=sharp['level']
   row['mElementValue']=s['龙']
   edge=(sharp['type'],sharp['红至紫累计'])
   assert base['mElement']==4
  row.update(mLevel=1,mAttack=s['攻击'],mDefense=s['防御'],mAffinity=s['会心百分比']&255,mSlotCount=s['孔数'])
  level=common.level_fields(k,row,edge)
  part,tw,en,zhd,twd,end,materials=smith[k]
  title=text(x['名称'],tw,en,x['日文'])
  details=text(zhd,twd,end,descriptions[x['边境记录']])
  pwl=next(f()for n,t,_,_,f in members(resident.read_bytes()) if n.endswith('pl_'+tag))
  a,b,c,*sub=struct.unpack_from('<3I4B',pwl,8+16*base['mModelID'])
  directory=f'weapon\\{tag}\\ash{part[-3:]}\\'
  entry=dict(id=GEAR,archive=f'arc\\weapon\\ashen-lao\\{tag}\\model',model=directory+part,
             sound_request=base['mSrqrNo'],sound_material=base['mSndMaterial'],rarity=s['稀有度']-1,
             limit_level=0,price=140000,price_change_level=0,element=base.get('mElement',0),element2=0,
             color_index=base['mColorIndex'],sort_id=base['mSortID'],named=0,special_skill=0,
             levels=[level],derive_level=[0]*5,derive_id=[0]*5,creates=[recipe(materials)],processes=[],
             pwl=dict(gmk_mot_no=a,disp_type=b,carry_type=c,sub_param=sub))
  if k==1:entry['offhand_model']=directory+'sld329'
  for prefix in ('','final_','limit_'):
   entry[prefix+'name']=title
   entry[prefix+'details']=details
  results[tag]=dict(weapon=k,equipments=[entry])
 assert set(results)=={'w01','w02','w04'}
 return results

def gear_files():
 payload={'table/item/ashen-lao.json':dump(items()),'table/monster_reward/ashen-lao.json':dump(breaks())}
 for tag,entry in equipment().items():
  payload[f'table/equipment/weapon/ashen-lao/{tag}.json']=dump(entry)
  payload[f'arc/weapon/ashen-lao/{tag}/model.arc']=(work/f'{tag}.arc').read_bytes()
 return payload
def validate(gear):
 ids=set()
 for f in mods.glob('*/romfs/nativeNX/table/item/**/*.json'):
  if f==native/'table/item/ashen-lao.json':continue
  for r in read(f)['items']:
   ids.add(r['id'])
 assert not ids.intersection({HORN,SHELL}) and 6024 in ids
 ids.update([HORN,SHELL])
 for f in mods.glob('*/romfs/nativeNX/table/equipment/**/*.json'):
  if f.parent==native/'table/equipment/weapon/ashen-lao':continue
  entry=read(f)
  if isinstance(entry,dict) and entry.get('weapon') in smith:
   assert all(row.get('id')!=GEAR for row in entry.get('equipments',[]))
 for key,v in gear.items():
  if not key.startswith('table/equipment/'):continue
  equipment=json.loads(v)
  kind=equipment['weapon']
  r,=equipment['equipments']
  assert len(r['levels'])==1 and not any(r['derive_id']) and not r['processes']
  assert all(0<=i<=2990 or i in ids for i in r['creates'][0]['items'])
  bank={(n,k):unpack() for n,k,_,_,unpack in members(gear[r['archive'].replace('\\','/')+'.arc'])}
  for path in ([r['model'],r['offhand_model']] if kind==1 else [r['model']]):
   mesh=bank[path,0x58a15856]
   mrl=bank[path,0x2749c8a8]
   assert mesh[:4]==b'MOD\0' and mrl[:4]==b'MRL\0'
   assert struct.unpack_from('<H',mesh,10)[0]==struct.unpack_from('<I',mrl,8)[0]
   start=struct.unpack_from('<I',mrl,24)[0]
   names=struct.unpack_from('<I',mesh,44)[0]
   for j in range(mesh[10]):
    name=mesh[names+j*128:names+j*128+128].split(b'\0')[0]
    assert (~zlib.crc32(name)&0xffffffff)==struct.unpack_from('<I',mrl,start+60*j+4)[0]
   for j in range(struct.unpack_from('<I',mrl,12)[0]):
    t=mrl[40+j*76:104+j*76].split(b'\0')[0].decode()
    assert bank[t,0x241f5deb][:4]==b'TEX\0'
 print('weapon 232 x 3, sword+shield, 4 MOD/MRL, TEX, recipes and material IDs checked')

def install():
 assert out==live and out.name=='Frontier-1130-BBG1-All-02'
 payload=gear_files()
 validate(payload)
 target=native/enemy
 quest=native/qpath
 payload[enemy]=archive(target,patch_carve)
 payload[qpath]=archive(quest,patch_main)
 for f,key in [(target,enemy),(quest,qpath)]:
  before=decoded(f)
  after={(n,k):unpack() for n,k,_,_,unpack in members(payload[key])}
  assert len(before)==len(after)
  assert sum(after.get(k)!=v for k,v in before.items())<=1
  if key==enemy:assert after[CARVE,0x33a84e14]==carve(decoded(origin)[CARVE.replace('_09','_00'),0x33a84e14])
  else:assert struct.unpack_from('<H',after[r'quest\rem\rem_ash3127_0',0x5b3c302d],24)[0]==SHELL
 files={native/k:v for k,v in payload.items()}
 files[mods/plugin_key]=(plugin/nrofile).read_bytes()
 assert CARVE.encode()+b'\0' in files[mods/plugin_key]
 changes={}
 for key in ['launch','test']:
  path=out/(key+'-manifest.json')
  m=read(path)
  assert m['ashen_hd_sha']==sha(target)
  m['ashen_hd_sha']=hashlib.sha256(payload[enemy]).hexdigest()
  m['ashen_gear']={'weapons':[1,2,4],'id':GEAR,'materials':[HORN,SHELL]}
  for f,v in files.items():
   rel=f.relative_to(mods).as_posix()
   old=sha(f) if f.exists() else None
   for table in ['ashen_files']+(['mod_files'] if key=='test' else [])+(['nros'] if rel==plugin_key else [])+(['quest_files'] if f==quest else []):
    assert m[table].get(rel)==old,(table,rel)
    m[table][rel]=hashlib.sha256(v).hexdigest()
  changes[path]=dump(m)
 files.update(changes)
 saved={f:(f.read_bytes() if f.exists() else None) for f in files}
 done=[]
 try:
  for f,content in files.items():
   if saved[f]==content:continue
   f.parent.mkdir(parents=True,exist_ok=True)
   tmp=f.with_suffix(f.suffix+'.assembling')
   tmp.write_bytes(content)
   tmp.replace(f)
   done.append(f)
 except:
  for f in reversed(done):
   if saved[f] is None:f.unlink()
   else:f.write_bytes(saved[f])
  raise
 print('Updated',len(done),'files. NRO',sha(mods/plugin_key))
if __name__=='__main__':install()
