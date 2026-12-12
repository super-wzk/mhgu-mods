"""Add the source roar layers and ordinary 10/247 break presentation."""
import re
import struct
import sys
import zlib
from pathlib import Path
from frontier_quest import members

def prepare(tools, water):
    sys.path.insert(0,str(tools))
    from prepare_ce004_scene50_fx import SceneCompiler,restore,efl_parse,pel_record,PROJECT,fx
    fx.water.PROJECT=PROJECT
    from prepare_ce004_attack_fx import Compiler
    class Convert(SceneCompiler):
     def __init__(self):
      Compiler.__init__(self)
      self.curves=[]
     def track(self,raw,at,colour):
      n,linear,zero,mode=raw[at:at+4]
      assert n and linear in (0,0x40) and zero==0
      assert mode in ((0,1,2,0x20) if colour else (0,4))
      header=n|((linear>>5)<<8)|((mode>>5)<<24)|((mode&2)<<29)|(((mode>>2)&7)<<27)
      return struct.pack('<I',header)+b''.join(raw[i:i+4][::-1] for i in range(at+4,at+4+12*n,4))
    comp=Convert()
    import prepare_effect_structure_r24 as r24
    movement_base=r24.movement
    def move(data,kind):
     if kind==0x20 and len(data)==144 and data[56:64]==bytes.fromhex('0050000000000000'):
      buf=bytearray(data[:80]);buf[56:58]=bytes(2)
      out=bytearray(movement_base(buf,kind))
      struct.pack_into('<H',out,56,80)
      # This is a two-key XYZ velocity curve (two vectors per key).
      assert data[80:84]==bytes.fromhex('02000000') and data[112:116]==bytes.fromhex('0000003c')
      out+=struct.pack('<I',2)+b''.join(data[i:i+4][::-1] for i in range(84,144,4))
      return out
     return movement_base(data,kind)
    r24.movement=move

    try:
        raw=(PROJECT/'source/visual/effect/efl/em/em020/em020_020.6d5ae854').read_bytes()
        effect=restore(raw,unit_converter=comp.draw)
    finally:
        r24.movement=movement_base
    root=r'ceadeus\attack\break020'
    comp.asset(root,fx.water.EFL,effect)
    source={(k,y):g for k,y,_,_,g in members(water.read_bytes())}
    records=[]
    for i,code in enumerate([0,1,3,183]):
        key=root
        if code!=183:
            key=rf'water\aafx\roar{code}'
            data=source[key,fx.water.EFL]()
            comp.asset(key,fx.water.EFL,data)
            for path in set(re.findall(rb'water[^\x00]+',data)):
                name=path.decode()
                match=[(kind,f) for (k,kind),f in source.items() if k==name]
                assert match,name
                for kind,f in match:comp.asset(name,kind,f())
        rec=bytearray(pel_record(key,dict(id=1730+i,joint=-1,k=-1,pos=[0,0,0],
            rot=[0,0,0],scl=[1,1,1],world=True,once=True),S=comp.assets))
        # Water's roar0/1/3 each contains the selected subset of the source EFL.
        struct.pack_into('<I',rec,rec[0]+3+0x48,65535)
        records.append(bytes(rec))
    return comp.assets,records

def extend_pel(data,records):
    from efl4u2gu import pel_lists
    groups=pel_lists(data)
    count,body=groups[2]
    pos=0
    for _ in range(count):
        state=pos+3+body[pos]
        assert struct.unpack_from('<H',body,state+52)[0] not in range(1730,1734)
        pos=state+160
    assert pos==len(body)
    out=bytearray(data)
    struct.pack_into('<I',out,len(data)-pos-4,count+len(records))
    out+=b''.join(records)
    assert pel_lists(out)[2][0]==count+4
    return bytes(out)

def append_assets(raw,extra):
    current={(k,kind):f for k,kind,_,_,f in members(raw)}
    for key in current.keys() & extra.keys():
        assert current[key]()==extra[key],key
    add=[(k,y,blob) for (k,y),blob in extra.items() if (k,y) not in current]
    count=len(current)
    first=struct.unpack_from('<I',raw,88)[0]
    expand=max(0,12+80*(count+len(add))-first)
    shift=(expand+32767)&~32767
    out=bytearray(raw[:first]+bytes(shift)+raw[first:])
    for j in range(count):
        loc=88+j*80
        struct.pack_into('<I',out,loc,struct.unpack_from('<I',raw,loc)[0]+shift)
    for j,(key,y,data) in enumerate(add,count):
        packed=zlib.compress(data)
        assert len(key)<64
        struct.pack_into('<64s4I',out,12+80*j,key.encode(),y,len(packed),len(data)|0x40000000,len(out))
        out+=packed
    struct.pack_into('<H',out,6,count+len(add))
    return bytes(out)
