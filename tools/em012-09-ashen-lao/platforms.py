from pathlib import Path
import csv,hashlib,struct
from fu_palette import Disc
from stage import d
def platforms():
 with Disc() as disc:b=disc.read('data/overlay/em07.ovl')
 rows=list(csv.reader((d.parent/'frontier-ashen-lao-20261215/FU-compare.csv').open(encoding='utf-8-sig')))
 for address in ('0x8270d594','0x8270d4f4','0x8270d65c'):
  r=next(r for r in rows if r[1]==address)
  data=b[int(r[3],16):][:int(r[2])]
  assert hashlib.sha256(data).hexdigest()==r[5] and data[-2:]==b'\xff\xff'
  group=[]
  for i in range(0,len(data)-2,40):
   anchor,kind,flags,mask,_,radius,*points=struct.unpack_from('<4H8f',data,i)
   assert (anchor,kind,flags,mask)==(127,1,0,0)
   group.append(struct.pack('<4H10f',65535,0,kind,0,0,radius,*points[:3],0,*points[3:],0))
  yield group

def extend(k,data):
 if k==0x70bb64ba:
  assert len(data)==16+219*32
  out=bytearray(data);struct.pack_into('<I',out,8,222)
  for i in range(3):
   # Physical reaction 2 from the native Lao head hit. FU 68/69/70:
   # 10 source ticks, 30 base damage, no delay. Independent static contacts.
   hit=bytearray(data[16+6*32:16+7*32])
   struct.pack_into('<HHH',hit,0,0,20,30)
   hit[25]=42+i
   out.extend(hit)
  return bytes(out)
 assert k==0x5653c1b0 and struct.unpack_from('<I',data,8)[0]==42
 groups=[]
 for i in range(42):
  n,pos=struct.unpack_from('<II',data,16+8*i)
  groups.append(data[pos:pos+48*n])
 assert 16+8*42+sum(map(len,groups))==len(data)
 groups.extend(b''.join(g) for g in platforms())
 out=bytearray(data[:16]);struct.pack_into('<I',out,8,len(groups))
 pos=16+8*len(groups)
 for g in groups:
  out+=struct.pack('<II',len(g)//48,pos);pos+=len(g)
 return bytes(out)+b''.join(groups)
