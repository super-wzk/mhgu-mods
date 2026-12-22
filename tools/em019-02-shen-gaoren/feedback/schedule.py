from pathlib import Path
import struct,json,collections
import os
here=Path(__file__).resolve().parent
native=here.parents[2]/'plugins/em019-02-shen-gaoren/native'
ref=Path(os.environ['SHEN_FU_INPUT'])
w=here.parents[2]/'target/shen-feedback'
w.mkdir(parents=True,exist_ok=True)
data=(ref/'em55.ovl').read_bytes()
def u(addr):return struct.unpack_from('<I',data,addr-0x9d1a280)[0]
def schedule(clip):
    # FU jump table. Each case uses only register constants, moves, selection and sound calls.
    start=u(0x9d2c2c4+4*clip)
    regs=[None]*32;regs[0]=0
    rows=[];pending=None
    for addr in range(start,0x9d28844,4):
        x=u(addr)
        if x>>26==4:break
        a,b,c=(x>>21)&31,(x>>16)&31,(x>>11)&31
        if x>>26==9:
            regs[b]=regs[a]+struct.unpack('<h',struct.pack('<H',x&65535))[0]
        elif x>>26==0 and x&63 in (33,37):
            assert b==0
            regs[c]=regs[a]
        elif x>>26==3:pending=(x&0x3ffffff)<<2;continue
        else:assert x>>26 in (15,35) or x==0,hex(addr)
        if not pending:continue
        t=pending; pending=None
        f,r,bone,extra,arg,tail=regs[5:11]
        if t==0x888553c:
            regs[2]=(f,r,bone,extra);continue
        if t==0x9acbac8:
            stop,r,bone,extra=r,bone,extra,arg
            assert tail==0
        else:stop=0
        if t==0x9d20fd8:
            offset=tuple(struct.unpack_from('<3f',data,0x9d2b060+bone*12-0x9d1a280))
            bone=14
        else:offset=None
        assert t in (0x9acb620,0x9acb988,0x9acbac8,0x9d20fd8)
        if t==0x9acb620:extra=0
        ids=r if isinstance(r,tuple) else (r,8,-1,0)
        assert None not in (f,bone,extra,*ids)
        rows.append((clip,f,*ids,bone,extra,offset,stop))
        regs[2]=None
    return rows
rows=[x for j in range(1,60)for x in schedule(j)]
if __name__=='__main__':
    print('events',len(rows),'clips',len(set(r[0] for r in rows)), 'by extra',collections.Counter(r[7]for r in rows).most_common(5))
    print('joints',min(x[6]for x in rows),max(x[6]for x in rows),'offsets',list(set(x[8]for x in rows))[:4])
    print('ids',min(x[2]for x in rows),max(x[2]for x in rows),max(x[4]for x in rows))
    print('examples',rows[:2], [x for x in rows if x[9]][:2])

# FU bone ID -> model bone ID, checked against the private march shapes.
bones={2:0,4:61,5:62,6:63,8:71,9:72,10:73,13:142,14:143,16:4,17:5,18:6,20:12,21:13,22:14,24:8,25:9,26:10,28:16,29:17,30:18,31:1}
def sound_table():
    clips={int(x[1])for x in __import__('re').findall(r'\{(\d+),(\d+),\d+,[\d.]+f,',(native/'q3_geometry.h').read_text())}
    assert len(clips)==38
    listing=['/* ULUS-10391 em55 original sound cases, selected by FU clip. */',
      'typedef struct { unsigned short tick; unsigned char id0, weight0, id1, weight1, joint, offset; } ShenSE;',
      'static const ShenSE shen_se_list[]={']
    starts=[];offs=[(0,0,0)]; count=0
    for i in range(60):
        starts.append(count)
        if i not in clips:continue
        for clip,frame,id0,a,id1,b,joint,extra,offset,stop in rows:
            if clip!=i:continue
            if offset is not None and offset not in offs:offs.append(offset)
            listing.append(' {%d,%d,%d,%d,%d,%d,%d},'%(frame,id0,a,id1&255,b,bones[joint],offs.index(offset) if offset else 0))
            count+=1
    starts.append(count)
    listing+=['};','static const unsigned short shen_se_begin[]={'+','.join(map(str,starts))+'};',
              'static const float shen_offsets[][3]={'+','.join('{'+','.join(float(v).hex()+'f' for v in o)+'}'for o in offs)+'};']
    (native/'stage-m3a/shen_se.inc').write_text('\n'.join(listing)+'\n')
    print('active',count,'clips with events',sum(a!=b for a,b in zip(starts,starts[1:])), 'other',sorted(set(r[0]for r in rows)-clips))

if __name__=="__main__":sound_table()
