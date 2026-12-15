"""All-02, private em012_09 only. Build with cargo run --offline --bin skin in model-check first."""
from package import *
import csv, numpy as np, tex
from PIL import Image

work=d/'model-check'
backup=work/'gu-original.arc'
target=native/enemy
rel=target.relative_to(mods).as_posix()
hostsha='62e074c40670d44bee1e63450ebab22ee4c728a6b6fbf44bac4bc4522a4e0058'
stem=r'enemy\em012\em012_09\mod\em012_09'
MOD,MRL,TEX=0x58a15856,0x2749c8a8,0x241f5deb
def word(data,o):return struct.unpack_from('<I',data,o)[0]
def put(data,o,x):struct.pack_into('<I',data,o,x)
def namecrc(b):return ~zlib.crc32(b)&0xffffffff
def texture_names():
 return [stem+f'_fz{i}_{suffix}' for i in range(7) for suffix in ('NM_MIRROR','BM','BM+A')]

def texture_bank():
 # em050-hd stores 7 diffuse/normal/gloss triplets. GU stores the gloss twice,
 # in the base alpha and the separate BC4 plane used by the material.
 result={}
 names=texture_names()
 for i in range(7):
  def png(j):
   with Image.open(work/f'em050-hd.pac.1.{i*3+j}') as im:
    assert im.size==(1024,1024)
    return np.array(im.convert('RGBA'))
  base,normal,gloss=map(png,range(3))
  assert base[:,:,3].min()==255 and np.ptp(gloss[:,:,:3],axis=2).max()<=2
  base[:,:,3]=gloss[:,:,0]
  for j,(img,fmt) in enumerate([(normal,'bc5'),(base,'bc3'),(gloss,'bc4')]):
   result[names[3*i+j]]=tex.encode_gu(img,fmt)
 return result

# Keep the base material names at their host indices. Eye uses the native
# no-normal variant with the same image triplet as the head.
plates=[0,0,3,6,9,12,15,18]
def materials(gu,m):
 names=[gu[i:i+128].split(b'\0')[0] for i in range(8652,9036,128)]+[f'ash_fz_{i}'.encode() for i in plates[3:]]
 texnames=texture_names()
 start=28+76*len(texnames)
 out=bytearray(m[:28])
 struct.pack_into('<II',out,8,len(names),len(texnames))
 put(out,24,start)
 for n in texnames:
  assert len(n)<64
  out+=struct.pack('<III64s',TEX,0,0,n.encode())
 out+=bytes(60*len(names))
 for i,plate in enumerate(plates):
  template=i if i<3 else 2
  a=word(m,24)+60*template
  row=bytearray(m[a:a+60])
  assert namecrc(names[template])==word(row,4) and word(row,48)==0 and word(row,56)==0
  b=word(row,52)
  block=bytearray(m[b:b+word(row,8)])
  for j in range(0,12*(word(row,24)&4095),12):
   if word(block,j)&15==3:
    slot={0x22660374:1,0xcd06f371:2,0xed1b385:3}[word(block,j+8)]
    put(block,j+4,plate+slot)
  out+=bytes(-len(out)%16)
  put(row,52,len(out))
  put(row,4,namecrc(names[i]))
  out[start+i*60:start+i*60+60]=row
  out+=block
 return names,bytes(out)

# The paired break surfaces match by their independently measured position ranges.
# extra GU rear plate (12/13) has no separate FZ mesh. Keep its FZ surface with the shell.
parts={2:4,16:5,3:2,17:3,4:8,18:9,5:10,19:11,14:6,20:7}
def remesh(gu,names):
 src=(work/'bound.mod').read_bytes()
 assert src[132:132+88*51]==gu[132:132+88*51] and src[132+152*51:8140]==gu[132+152*51:8140]
 m,v,ix,end=struct.unpack_from('<4I',src,48)
 assert word(src,12)==29649 and word(src,32)==6 and end==len(src)
 with (work/'bindings.csv').open() as f:bindings={int(i):int(j) for i,j in csv.reader(f)}
 assert set(bindings)==set(range(21)) and set(bindings.values())==set(plates)
 # Keep the native part IDs for the properties file. Recompute active group bounds
 # from their new indexed meshes. Empty GU-only groups have no draw entries.
 groups=bytearray(gu[8140:8652])
 group_slot={word(groups,j):j for j in range(0,len(groups),32)}
 bounds={}
 body=bytearray(src[m:])
 for i in range(21):
  a=i*48
  draw=word(body,a+4)
  assert draw>>12&4095==i and word(body,a+20)==0x14d40022
  group=parts.get(i,0)
  mat=1 if i==1 else plates.index(bindings[i])
  put(body,a+4,draw&0xff000000|mat<<12|group)
  indices=np.frombuffer(src,'<u2',word(body,a+28),ix+2*word(body,a+24))
  idx=indices[indices!=65535]
  count=struct.unpack_from('<H',body,a+2)[0]
  assert idx.max()<count and word(body,a+12)==word(body,a+32)==0
  pos=np.ndarray((count,3),'<i2',buffer=src,offset=v+word(body,a+16),strides=(28,2))[idx]
  xyz=pos/32767.*struct.unpack_from('<f',src,132+51*88)[0]+np.array(struct.unpack_from('<3f',src,80))
  bounds.setdefault(group,[]).append(xyz)
 for group,clouds in bounds.items():
  cloud=np.vstack(clouds)
  centre=(cloud.max(0)+cloud.min(0))*.5
  struct.pack_into('<4f',groups,group_slot[group]+16,*centre,np.linalg.norm(cloud-centre,axis=1).max())
 out=bytearray(src[:8140])+groups
 for name in names:out+=name.ljust(128,b'\0')
 delta=len(out)-m
 struct.pack_into('<H',out,10,len(names))
 put(out,32,len(group_slot))
 struct.pack_into('<5I',out,44,8652,m+delta,v+delta,ix+delta,end+delta)
 out+=body
 assert len(out)==word(out,60)
 return bytes(out)

def build(textures):
 assert sha(backup)==hostsha
 gu=decoded(backup)
 names,mat=materials(gu[stem,MOD],gu[stem,MRL])
 model=remesh(gu[stem,MOD],names)
 records=[]
 def add(n,k,flags,blob):
  records.append((n,k,(flags&0xe0000000)|len(blob),zlib.compress(blob)))
 inserted=False
 raw=backup.read_bytes()
 for n,k,flags,packed,_ in members(raw):
  if n.startswith(stem) and k==TEX:
   if not inserted:
    for path in texture_names():add(path,TEX,flags,textures[path])
    inserted=True
  elif n==stem and k in (MOD,MRL):add(n,k,flags,model if k==MOD else mat)
  else:records.append((n,k,flags,packed))
 # The existing archive() helper supports replacement and omission only.
 # Grow the TEX run in place in the directory, before the referring MRL.
 assert len(records)==len(gu)+15
 arc=bytearray(raw[:12])
 struct.pack_into('<H',arc,6,len(records))
 arc+=bytes(80*len(records))
 arc+=bytes(-len(arc)%0x8000)
 for i,(name,kind,flags,packed) in enumerate(records):
  struct.pack_into('<64s4I',arc,12+80*i,name.encode(),kind,len(packed),flags,len(arc))
  arc+=packed
 old=[x[:4] for x in members(raw) if not(x[0].startswith(stem) and x[1] in (MOD,MRL,TEX))]
 new=[x[:4] for x in members(bytes(arc)) if not(x[0].startswith(stem) and x[1] in (MOD,MRL,TEX))]
 assert old==new
 return bytes(arc)

def check(bank):
 gu=decoded(backup)
 model=bank[stem,MOD]
 mrl=bank[stem,MRL]
 assert sha(backup)==hostsha
 names,expected=materials(gu[stem,MOD],gu[stem,MRL])
 assert mrl==expected and model==remesh(gu[stem,MOD],names)
 assert {n for n,k in bank if n.startswith(stem) and k==TEX}==set(texture_names())
 assert word(mrl,12)==21 and word(mrl,8)==8
 for i,path in enumerate(texture_names()):
  assert mrl[40+76*i:104+76*i].split(b'\0')[0]==path.encode()
  t=bank[path,TEX]
  assert t[:4]==b'TEX\0' and t[13]==(31,23,25)[i%3] and word(t,8)==0x2001000b and len(t)==64+word(t,16)
 for i,name in enumerate(names):
  a=word(mrl,24)+60*i
  assert namecrc(name)==word(mrl,a+4)
  b=word(mrl,a+52)
  slots=[word(mrl,j+4) for j in range(b,b+12*(word(mrl,a+24)&4095),12) if word(mrl,j)&15==3]
  assert set(slots)=={plates[i]+s for s in ((2,3) if i==1 else (1,2,3))}
 assert bank[stem,0x7cd0e77e]==gu[stem,0x7cd0e77e]
 print('em050-hd: 29649 positions, 21 draws, 8 materials, 21 TEX, 5 break pairs')

def install(restore=False,cached=False):
 assert out==live and target.resolve().is_relative_to(live.resolve()/'mods') and sha(backup)==hostsha
 if restore:
  blob=backup.read_bytes()
 else:
  textures=({n:(work/f'triplet-{i}.tex').read_bytes() for i,n in enumerate(texture_names())} if cached else texture_bank())
  blob=build(textures)
  check({(n,k):f() for n,k,_,_,f in members(blob)})
 if 'ashen_gear' in read(out/'launch-manifest.json'):
  from ashen_gear import patch_carve
  from io import BytesIO
  class ArchiveBuffer(BytesIO):
   def read_bytes(self):return self.getvalue()
  blob=archive(ArchiveBuffer(blob),patch_carve)
 digest=hashlib.sha256(blob).hexdigest()
 old=sha(target)
 changes={target:blob}
 for key in ('launch','test'):
  path=out/(key+'-manifest.json')
  data=read(path)
  assert data['ashen_files'][rel]==old and data['name']==live.name
  assert old in (hostsha,data.get('ashen_hd_sha'),data.get('ashen_restored_sha'))
  data['ashen_files'][rel]=digest
  if restore:
   data.pop('ashen_hd_sha',None)
   data['ashen_restored_sha']=digest
  else:
   data.pop('ashen_restored_sha',None)
   data['ashen_hd_sha']=digest
  if key=='test':
   assert data['mod_files'][rel]==old
   data['mod_files'][rel]=digest
  changes[path]=dump(data)
 prior={p:p.read_bytes() for p in changes}
 done=[]
 try:
  for p,data in changes.items():
   temp=p.with_suffix(p.suffix+'.assembling')
   temp.write_bytes(data)
   temp.replace(p)
   done.append(p)
 except:
  for p in reversed(done):p.write_bytes(prior[p])
  raise
 print('Installed',digest,len(blob))
if __name__=='__main__':
 assert sys.argv[1:] in ([],['--restore'],['--cached'])
 install('--restore' in sys.argv,'--cached' in sys.argv)
