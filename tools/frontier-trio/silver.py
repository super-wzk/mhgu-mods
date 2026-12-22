"""Batch the 28 silver groups. Input ARC and Rust bindings must be the pre-sweep pair."""
import argparse,struct
from pathlib import Path
import frontier_quest as fq
def u32(b,i):return struct.unpack_from('<I',b,i)[0]
def u16(b,i):return struct.unpack_from('<H',b,i)[0]
def w32(b,i,v):struct.pack_into('<I',b,i,v)
NS='effect\\frontier_em242_00\\'
EFL=0x6d5ae854
def pieces(b,i):
 return [b[48+(u32(b,48+16*i+4*j)>>8):48+((u32(b,52+16*i+4*j)>>8) if j<3 else u32(b,48+16*u16(b,16)))] for j in range(4)]
def merge(ids,units):
 # Retail EFL list directory, followed by the offset of the one common joint.
 rows=[units[i] for i in ids]
 head=bytearray(rows[0][:48]);struct.pack_into('<H',head,16,len(rows))
 data=bytearray(16*(len(rows)+1))
 joint=rows[0][48+u32(rows[0],64):]
 assert len(joint)==112
 parts=[]
 for j,b in enumerate(rows):
  assert b[:8]==head[:8] and b[12:16]==head[12:16] and b[18:48]==head[18:48] and u32(b,16)==0x10001
  assert b[48+u32(b,64):]==joint
  c,m,t,motion=pieces(b,0)
  assert len(c)==192 and u32(c,0)==1 and c[14]==0 and u32(t,4)==2*j+2
  assert m[116:119]==b'FZR' and m[136:140]==b'FZF0' and struct.unpack_from('<IHH',m,120)==(0xfd090000+ids[0],j,11)
  assert m[80:].split(b'\0')[0].startswith((NS+'m').encode())
  assert b[52]==5 and b[56]==18
  parts.append((c,m,t,motion))
 # Match retail block ordering. Offsets within each block are local.
 for k in range(4):
  for j,part in enumerate(parts):
   assert len(data)%16==0
   w32(data,16*j+k*4,(len(data)<<8)|rows[j][48+k*4])
   data.extend(part[k])
 w32(data,16*len(rows),len(data));data.extend(joint)
 w32(head,8,len(data))
 return bytes(head+data)
def prepare(q, bindings, output):
 output.mkdir(parents=True,exist_ok=False)
 old={(n,k):un for n,k,_,_,un in fq.members(q.read_bytes())}
 pel=old[NS+'particles',1515346966]()
 src=bindings.read_text(encoding='utf8')
 raw=src.split('pub static EFFECTS:')[1].split('&[')[1].split(']')[0]
 routes=bytearray(map(int,raw.split(',')))
 changes={};spec={};tracks=[]
 for name,first,lead,groups in [('1170_12',526,4,9),('1170_21',745,0,9),('1170_27',947,0,1),('1170_30',976,0,1),('1171_11',2251,7,4),('1171_22',2684,0,4)]:
  idx=int(src.split('pub const FX_'+name+':usize=')[1].split(';')[0])
  count=lead+11*groups
  assert struct.unpack_from('<HH',routes,4*idx)==(first,count)
  assert sum(1 for i,c in struct.iter_unpack('<HH',routes)if i<first+count and first<i+c)==1
  begin=first+lead
  proofs=set();units={}
  for i in range(begin,first+count):
   path=NS+f'e{i}'
   key=path.encode()+b'\0'
   pos=pel.index(key)+len(key)
   assert u16(pel,pos+48)==i and u32(pel,pos+72)==1
   proofs.add(pel[pos:pos+48]+pel[pos+50:pos+160])
   units[i]=old[path,EFL]()
  assert len(proofs)==1
  for j in range(groups):
   start=begin+j*11
   ids=list(range(start,start+11));tracks.append([begin+j,start])
   changes[NS+f'e{begin+j}',EFL]=merge(ids,units)
  struct.pack_into('<H',routes,4*idx+2,lead+groups)
  spec[name]=[first,count,lead+groups]
 def transform(n,k,u):
  if (n,k) in changes:return n,changes[n,k]
 out=output/'em242_00.arc'
 out.write_bytes(fq.archive(q,transform))
 new={(n,k):un for n,k,_,_,un in fq.members(out.read_bytes())}
 assert old.keys()==new.keys()
 assert {(n,k)for n,k in old if old[n,k]()!=new[n,k]()}==set(changes)
 for target,start in tracks:
  b=new[NS+f'e{target}',EFL]()
  assert u32(b,16)==0x1000b and u32(b,8)==len(b)-48
  for i in range(11):
   b0=old[NS+f'e{start+i}',EFL]()
   for j in range(4):
    ref=u32(b,48+16*i+4*j);part=pieces(b0,0)[j]
    assert ref&255==b0[48+4*j] and b[48+(ref>>8):48+(ref>>8)+len(part)]==part
   assert b[48+u32(b,48+16*11):]==b0[48+u32(b0,64):]
 (output/bindings.name).write_text(src.replace(raw,', '.join(map(str,routes))),encoding='utf8')
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__)
 for name in ('arc','bindings','output'):p.add_argument(name,type=Path)
 args=p.parse_args()
 prepare(args.arc,args.bindings,args.output)
