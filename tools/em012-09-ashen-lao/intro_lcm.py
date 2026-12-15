"""FU 3127. Follow the US BOOT.BIN event record to the actual em07 camera."""
import math, struct, hashlib
from disc import Disc, _files
from io import BytesIO
from elftools.elf.elffile import ELFFile

CAMERA=0x39C52040
TRACK=70
CUTS=(120,190,373,456,528,580,671,763,814,873,922,993,1003,1123,1333,1383,1503,1578,1653,1833)

def ashen_script():
    with Disc() as disc:
        path=_files(disc.iso)['PSP_GAME/SYSDIR/BOOT.BIN']
        with disc.iso.open_file_from_iso(iso_path=path) as f:
            seg=next(ELFFile(BytesIO(f.read())).iter_segments())
            base=seg['p_vaddr']
            data=seg.data()
        ovl=disc.read('data/overlay/em07.ovl')
    # 88CCE58/88CCEA0 -> 88CCEE0 -> 88CCDA4. Revision ULUS-10391.
    def word(va):return struct.unpack_from('<I',data,va-base)[0]
    assert word(0x88cce58)==0x24050032 and word(0x88ccee8)==0x24050159
    ev=((word(0x88cceec)&65535)<<16)+(word(0x88ccefc)&65535)
    event,area,index,host=struct.unpack_from('<HHBB',data,ev-base)
    assert (event,area,index,host)==(0x159,14,51,7)
    # 88CDA2C -> 8813560 -> 888A254 -> 888B06C..090
    table=((word(0x888b07c)&65535)<<16)+struct.unpack_from('<h',data,0x888b084-base)[0]
    start=word(table+4*index)-struct.unpack_from('<I',ovl,8)[0]
    assert table==0x8938354 and start==0x10748
    script=ovl[start:0x12c2c]
    assert hashlib.sha256(script).hexdigest()=='e3ffd8fd53009d536d4a0cdfd9fb0fdf4d3716f6d0ee73423d89b27be95f57d4'
    return script

def source_samples():
    script=ashen_script()
    cursor=t=0
    # 888B23C indexes 8931ABC. 888EA44 copies selected starts to ends.
    # 888B4E8 copies ends to starts after each interval. Both buffers persist.
    key={}
    starts=[]
    while cursor<len(script):
        op,w,v=struct.unpack_from('<BBh',script,cursor)
        if op==42:
            assert cursor+4==len(script) and tuple(starts[1:])==CUTS and t==2013
            break
        assert w in (1,4)
        if op in (2,3,5,6):
            if op==2:starts.append(t)
            x,y,z=struct.unpack_from('<3i',script,cursor+4)
            key[op]=(x/4096-11600,y/4096,z/4096-13000)
        elif op in (14,15,16,17):
            key[op]=(v*360/65536,)
        elif op==36:
            for bit,src in enumerate((2,5,14,16)):
                if v&(1<<bit):key[src+1]=key[src]
        elif op in (18,38):
            length=v
        elif op==39:
            assert v==1 and length>0
            a=key[2]+key[5]+key[16]+key[14]
            b=key[3]+key[6]+key[17]+key[15]
            for i in range(length):
                yield tuple(x+(y-x)*i/length for x,y in zip(a,b))
            t+=length
            for k in (2,5,14,16):key[k]=key[k+1]
        else:assert (op,v) in ((0,1),(1,5),(4,4))
        cursor+=w*4
    yield b

def up_quaternion(s):
    # 8815D84 rolls the reference up vector about target - eye. GU
    # 1DF60 rotates +Y by the type-9 quaternion before constructing the view.
    if s[7]==0:return (0.,0.,0.,1.)
    x,y,z=(s[j+3]-s[j] for j in range(3))
    norm=math.sqrt(x*x+y*y+z*z)
    half=math.radians(s[7])*.5
    r=math.sin(half)/norm
    return (x*r,y*r,z*r,math.cos(half))

# Area 1 mesh 5, triangle 4314 is two-sided in m51. Across this low
# shot the farthest intersection along the fixed view axis is 155.011.
# Move just the eye by the next whole unit, keeping the aim and shake.
WALL_SHOT=(373,580)
EYE_ADVANCE=156
def clear_wall(samples):
    start,end=WALL_SHOT
    assert start in CUTS and end in CUTS
    for i in range(start,end):
        s=samples[i]
        axis=tuple(s[j+3]-s[j] for j in range(3))
        assert axis==(361.,80.,171.)
        scale=EYE_ADVANCE/math.hypot(*axis)
        samples[i]=tuple(s[j]+scale*axis[j] for j in range(3))+s[3:]

def intro_lcm(original):
    # Keep the retail directory and payload offsets. Only add an unused entry.
    assert original[:8]==b'LCM\0\x05\0\0\x01'
    slot=8+4*TRACK
    assert original[slot:slot+4]==bytes(4)
    samples=list(source_samples())
    n=len(samples)
    assert n==2014
    clear_wall(samples)
    out=bytearray(original)
    head=len(out)
    struct.pack_into('<I',out,slot,head)
    out+=bytes(172)
    struct.pack_into('<I',out,head+32,n)
    # Same GU encodings as the accepted old-fort world tracks. Duration
    # occupies lane four of a vector key and lane two of a scalar key.
    for j in range(3):
        first=samples[0][3*j:3*j+3]+(0.,) if j!=2 else up_quaternion(samples[0])
        struct.pack_into('<4I4fI',out,head+44+36*j,3 if j<2 else 9,0,16*n,len(out),*first,0)
        for index,s in enumerate(samples):
            if j==2:
                out+=struct.pack('<4f',*up_quaternion(s))
            else:
                out+=struct.pack('<3fI',*s[j*3:j*3+3],int(index<n-1))
    struct.pack_into('<IIffI',out,head+152,3,8*n,samples[0][6],samples[-1][6],len(out))
    for index,s in enumerate(samples):
        out+=struct.pack('<fI',s[6],int(index<n-1))
    return bytes(out)
