from audio55 import *
from schedule import bones, sound_table
def attack():
    k=r'enemy\fu_fortress\shen\march_foot'
    hde,hts=[next(v for n,t,v in members if n==k+suf)for suf in ['_data','_size']]
    assert len(hde)==848 and hde[790]==hde[822]==2
    # Native GU category 6 and zero power from the verified Yama quake.
    y=P(os.environ["SHEN_YAMA_ARC"])
    refh=next(v for n,t,v in arcpack.read(y.read_bytes())[1]if n.endswith('em019_03_attackdata'))
    hrow=bytearray(refh[16+76*32:16+77*32])
    assert (hrow[4:7],hrow[11])==(b'\0\0\x06',10)
    assert struct.unpack_from('<I',hts,8)[0]==14
    src=(ref/'game_task.ovl').read_bytes()
    pos=0x9bff5a0-0x9a5f300+9*24
    rec=src[pos:pos+24];assert rec[:11]==bytes.fromhex('000a0013001000e00a0106')
    volume=struct.unpack_from('<I',src,0x9bff568+rec[10]*4-0x9a5f300)[0]
    radius=struct.unpack_from('<f',src,volume+12-0x9a5f300)[0]
    assert radius==500
    groups=[]
    for g in range(14):
        n,o=struct.unpack_from('<II',hts,16+g*8)
        groups.append(hts[o:o+48*n])
    new=bytearray(hde)
    for index,joint in enumerate((26,22,18,30,6,10)):
        refshape=bytearray(groups[9][:48])
        assert struct.unpack_from('<HH',refshape)==(10,10)
        struct.pack_into('<HH',refshape,0,bones[joint],bones[joint])
        struct.pack_into('<4f',refshape,12,radius,0,0,0)
        hrow[25]=len(groups)
        groups.append(bytes(refshape));new+=hrow
    struct.pack_into('<I',new,8,32)
    tab=bytearray(hts[:16]);struct.pack_into('<I',tab,8,len(groups))
    start=16+8*len(groups)
    for group in groups:
        tab+=struct.pack('<II',len(group)//48,start);start+=len(group)
    return {k+'_data':bytes(new),k+'_size':bytes(tab)+b''.join(groups)}
def assemble():
    sound_table()
    waves,bank,b,r,call=audio()
    patch=attack()
    new=[]
    for n,t,v in members:
        if n==bank and t==s.TG['BANK']:
            new.extend(waves);v=b
        if n==bank and t==s.TG['REQ']:v=r
        if t==s.TG['CALL']:
            assert n==r'sound\call\em\em019'
            n+= '_02';v=call
        new.append((n,t,patch.get(n,v)))
    result=arcpack.build(new,level=4)
    assert arcpack.read(result)[1]==new
    (w/'em019_02.arc').write_bytes(result)
    print('archive',len(new),len(result))
if __name__=='__main__':assemble()
