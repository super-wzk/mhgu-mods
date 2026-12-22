from pathlib import Path as P
import struct,hashlib,zipfile,zlib,sys,math,json,ctypes as c,subprocess
from schedule import rows,w,native,ref,here
import os
sys.path.insert(0,os.environ["SHEN_AUDIO_TOOLS"])
import snd4u2gu as s,arcpack
from psx74 import psx
sha=lambda b:hashlib.sha256(b).hexdigest()
old=(w/'enemy/em019_02.arc').read_bytes()
assert sha(old)=='8ac5728882a23facf5eb1859e3ea790caaf1271b1925122304ba8c355769b6c4'
members=arcpack.read(old)[1]
def audio():
    h=(ref/'snd_em55.phd').read_bytes()
    bd=(ref/'snd_em55.bd').read_bytes()
    tsb=(ref/'snd_em55.tsb').read_bytes()
    prog,samp,vag=struct.unpack_from('<3I',h,20)
    assert (prog,samp,vag)==(0x20,0x490,0x7b0)
    st=prog+struct.unpack_from('<I',h,prog+16+h[prog+8]*4)[0]
    assert st==0x110
    tones=[struct.unpack_from('<4B2H2B2H',h,st+8+14*i)for i in range(h[st])]
    mapping=[]
    for rid in sorted({i for r in rows for i in (r[2],r[4]) if i>=0}):
        assert rid<104
        row=tsb[16+32*rid:48+32*rid];note=row[7]
        t,=[t for t in tones if t[2]<=note<=t[3] and t[0]<=row[4]<=t[1]]
        sample=h[samp+16+t[-1]*12:samp+28+t[-1]*12]
        wave=struct.unpack_from('<H',sample,10)[0]
        assert note==sample[5] and wave<44 and sample[8:10]==b'\0\0'
        mapping.append((rid,note,wave,t[6],sample[6],row[4]))
    dll=w/'dsp74.dll'
    if not dll.exists():
        subprocess.run([os.environ['SHEN_ZIG'],'cc','-shared','-O2',str(here/'yama_dsp74.c'),'-o',str(dll)],check=True)
    lib=c.CDLL(str(dll));coeff=(c.c_int16*16)();lib.yama_dsp_coefficients(coeff)
    waves=[];stats=[]
    wind=lambda i:rf'sound\se\em\shen_fu55\wav\wave{i:02d}'
    for index in sorted({r[2] for r in mapping}):
        off,size,unknown,rate,flags=struct.unpack_from('<5I',h,vag+16+20*index)
        assert unknown==flags==0 and rate in (8000,12000,14000,16000,24000)
        pcm=psx(bd[off:off+size])
        buf=(c.c_uint8*(8*((len(pcm)+13)//14)))()
        lib.yama_dsp_encode((c.c_int16*len(pcm))(*pcm),len(pcm),buf)
        info=dict(samples=len(pcm),rate=rate,coefs=list(coeff),data=bytes(buf),flags=b'\x01\0\0\x01')
        raw=s.gu_wave(info);parsed=s.gu_wave_parse(raw);decoded=s.dsp_decode(parsed['data'],parsed['coefs'],len(pcm))
        energy=sum(x*x for x in pcm);error=sum((a-b)**2 for a,b in zip(pcm,decoded))
        assert energy>0 and len(decoded)==len(pcm)
        stats.append((index,len(pcm),rate,round(10*math.log10(energy/max(1,error)),2)))
        waves.append((wind(index),s.TG['WAVE'],raw))
    bankname,_,bankraw=next(r for r in members if r[1]==s.TG['BANK'] and 'em019_02' in r[0])
    reqname,_,reqraw=next(r for r in members if r[1]==s.TG['REQ'] and r[0]==bankname)
    bank=s.bank_parse(bankraw); req=s.reqgu_parse(reqraw)
    base=next(x for x in req['ents'] if x[21]==0 and x[2]==1 and x[7]>>16==0)
    notes={r[1]:r[2] for r in mapping}
    entries=[]
    for note,wave in sorted(notes.items()):
        a=bytearray(bank['ents'][0][2]);a[71:75]=bytes((note,note,note,0));a[0]=0
        entries.append((wind(wave),s.TG['WAVE'],bytes(a)))
    bankdata=struct.pack('<4s4IHHII',b'SBKR',4,1,len(entries),0,0,0x800|2*len(entries),0,0)+b''.join(n.encode()+b'\0'+struct.pack('<I',k)+a for n,k,a in entries)
    assert s.bank_parse(bankdata)['ents']==entries
    reqents=[]
    for rid,note,wave,tv,sv,rv in mapping:
        assert notes[note]==wave
        q=list(base);q[0]=rid|(note<<16)|(127<<24);q[7]=0xffff;q[11]=q[12]=q[13]=0;q[14]=q[15]=q[16]=0xffffffff
        q[9]=q[10]=s.f2u(20*math.log10(tv*sv*rv/127**3))
        reqents.append(struct.pack('<33I',*q))
    common=[x for x in req['ents'] if x[21]!=0]
    reqents.extend(struct.pack('<33I',*x)for x in common)
    oldstab=struct.unpack_from('<I',reqraw,32)[0]
    banks=[]
    for i in range(max(x[21] for x in req['ents'])+1):
        off=struct.unpack_from('<I',reqraw,oldstab+i*4)[0]
        banks.append(reqraw[off:reqraw.index(b'\0',off)])
    assert banks[0]==bankname.encode()
    n=len(reqents);stab=0x34+132*n;off=stab+4*len(banks);offsets=[];blob=b''
    for name in banks:offsets.append(off+len(blob));blob+=name+b'\0'
    end=(off+len(blob)+15)&~15
    request=struct.pack('<4s7I5I',b'SRQR',5,n,0,0,0,0,s.SRQR_HASH,stab,end,end,end,end)+b''.join(reqents)+struct.pack('<'+'I'*len(offsets),*offsets)+blob
    request+=bytes(end-len(request))
    assert len(set(x[0]&65535 for x in s.reqgu_parse(request)['ents']))==n
    calldata=next(r[2] for r in members if r[1]==s.TG['CALL'])
    empty=bytearray(calldata[:0x410]);empty[16:]=bytes([255])*0x400
    struct.pack_into('<II',empty,8,struct.unpack_from('<I',calldata,8)[0]&0xffff0000,0)
    (w/'sound.json').write_text(json.dumps(dict(waves=stats,requests=mapping,events=rows,common=len(common))))
    print('sound',len(waves),len(mapping),len(common),len(rows),'min SNR',min(x[3] for x in stats))
    return waves,bankname,bankdata,request,bytes(empty)
