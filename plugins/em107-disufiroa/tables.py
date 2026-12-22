"""Compile the 23602 tables into plugin-local, allocation-free lookups."""
from prepare import root,w,rows
from collections import defaultdict
import math, re, struct
out=root/'target/assets'
out.mkdir(parents=True,exist_ok=True)
import event_camera
bindings=event_camera.install((w/'em107_00.bindings.rs').read_text())
(out/'bindings.rs').write_text(bindings)
# Translate the final GU HDE to a GU shell descriptor for SDK sweeps.
# 168BE8 and 168E98 consume the same first 30 bytes. Timing, flags,
# stage damage and the optional shell multiplier have separate offsets.
from package import members
hde,=[u() for _,k,_,_,u in members((w/'em107_00.arc').read_bytes()) if k==0x70bb64ba]

def root_speeds():
    """Maximum XZ travel per sample, from the actual quantized GU tracks."""
    data, = [read() for n,k,_,_,read in members((w/'em107_00.arc').read_bytes())
             if k==0x76820d81 and n.endswith(r'\mot\fz_pose')]
    speeds = [0]*148
    for clip in range(len(speeds)):
        offset, = struct.unpack_from('<I', data, 8+4*clip)
        if not offset:
            continue
        table, count, frames = struct.unpack_from('<III', data, offset)
        track, = [p for p in range(table,table+36*count,36) if data[p+1:p+4]==b'\x04\x00\xff']
        if data[track]==1:
            continue
        size, pos = struct.unpack_from('<II', data, track+8)
        assert data[track]==4 and size==frames*8
        scale, = struct.unpack_from('<I', data, track+32)
        sx, _, sz = struct.unpack_from('<fff', data, scale)
        points = list(struct.iter_unpack('<H2xH2x', data[pos:pos+size]))
        speeds[clip] = math.ceil(max(math.hypot((x-u)*sx,(z-v)*sz)/65535
                                      for (x,z),(u,v) in zip(points,points[1:])))
    return speeds

def macro_programs():
    # Preserve original instruction offsets. 05 yields to the controller.
    codes=defaultdict(list)
    for op in rows('AI宏指令'):
        codes[int(op['宏'])].append((int(op['偏移']),bytes.fromhex(op['字节'])))
    assert sum(map(len,codes.values()))==145
    yield 'pub static PROGRAMS:[&[u8];31]=['
    for m,r in enumerate(rows('AI宏分支'),1):
        code=bytes.fromhex(r['原字节'])
        assert int(r['宏'])==m and code==b''.join(x for _,x in codes[m])
        for pc,x in codes[m]:
            assert code[pc:pc+len(x)]==x
            if x[0]==5:
                assert len(x)==4 and x[3]==0 and (x[1]==3 or (x[1]==1 and x[2] in (4,10)))
            else:assert x.hex() in ('14005a','140014','1401','1402','78000080','7801','7802','800002','800110','800210','80ff','ff02')
        assert code.endswith(bytes([255,2]))
        yield f'&{list(code)},'
    yield '];'
    assert sum(x[0]==5 for q in codes.values() for _,x in q)==60
    resets=sorted({int(r['编号'][2:]) for r in rows('动作证据调用') if r['编号'].startswith('3:') and r['目标VA']=='0x816A444C'})
    assert resets==[*range(30,40),*range(41,47)]
    yield f'pub const REENTER:[u8;16]={resets};'
    guards=[r for r in rows('动作状态写入') if r['请求'].startswith('3:') and '#0xaab' in r['目标']]
    assert all('movs r0, #2' in r['近邻指令'] for r in guards)
    yield f"pub const GUARDED:&[u8]=&{sorted({int(r['请求'][2:]) for r in guards})};"
    # Input fragments are checked against the original macro directory too.
    import struct
    from elftools.elf.elffile import ELFFile
    from prepare import e
    with (e.parents[1]/'HC84-dev01/work/mhfz/eboot.bin.elf').open('rb') as fp:
        elf=ELFFile(fp)
        def read(va,n):
            fp.seek(next(elf.address_offsets(va)))
            return fp.read(n)
        for r in rows('AI宏分支'):
            code=bytes.fromhex(r['原字节'])
            assert read(int(r['入口'],16),len(code))==code
        # 816AB5B8 compares the low byte of 818E2BDC(map), not an
        # arbitrary event. Resolve the branch for map 62 before porting.
        main={int(r['槽']):bytes.fromhex(r['原始至下槽含填充']) for r in rows('AI主脚本')}
        test=main[1]
        assert read(0x825e3240,len(test))==test and test[:3]==bytes([0x7a,0,5])
        def alias(map_id):
            v=int.from_bytes(read(0x82597d1a+2*map_id,2),'little')
            return (map_id if v==65535 else v)&255
        cases={}
        for k in range(test[2]):
            op,tag,m,call,idx=test[3+k*5:8+k*5]
            assert (op,tag,call)==(0x7a,1,0x81)
            cases[alias(m)]=idx
        assert cases=={3:11,6:8,11:9,12:10,55:12} and alias(62) not in cases
        assert test[28:]==bytes.fromhex('7a 02 07 09 7a 03 ff 00')
        route=main[2]
        assert read(0x825e3264,len(route))==route
        assert route.startswith(bytes.fromhex('02 00 53 54 00 15 00 05'))
        stages=dict((int.from_bytes(route[i+2:i+4],'big'),route[i+5]) for i in range(8,38,6))
        assert stages=={95:4,97:5,176:6,178:7,278:6} and 360 not in stages
        assert route[38:42]==bytes.fromhex('15 02 07 03') and bytes.fromhex('55 01 07 0a') in route
        # 81E8CCE4 switches from group 16 to group 0 on the same contact.
        assert read(0x82c7c770,4)==struct.pack('<I',0x8278ed80)
        for j,va in ((27,0x8278ed80),(36,0x82790e78)):
            first=next(r for r in rows('全招攻击几何') if r['族']=='78' and int(r['子号'])==j)
            assert int(first['记录VA'],16)==va
            idx=int(re.search(rf'ATTACK_DISU_78_{j}: .*?= [(](\d+),',bindings)[1])
            yield f'pub const CONTACT_{j}:u32={hde[16+32*idx+25]};'
        # 07 09/0A converge on the same two 0B branches. Only the
        # target-independent requests are decoded here.
        waiting=[bytes.fromhex(r['原始至下槽含填充']) for r in rows('AI主脚本') if r['槽'] in ('9','10')]
        assert len(waiting)==2 and waiting[0]==waiting[1]
        assert all(read(addr,108)==waiting[0] for addr in (0x825e33a4,0x825e3410))
        assert waiting[0][8:39]==bytes.fromhex('80 00 04 '+''.join(f'80 {i+1:02x} 08 06 06 {i:02x} 00 ' for i in range(4)))
        # 8169C81C -> 8169C23A and 8169CCEA, normal ground hunters.
        def ptr(p):return int.from_bytes(read(p,4),'little')
        sight=0x8257f99c+107*40
        bands=struct.unpack('<4f',read(ptr(sight)+16,16))
        arcs=struct.unpack('<4H',read(0x82584278,8))
        assert bands==(1000.,3000.,5000.,8000.) and arcs[-1]==32768
        score=ptr(sight+12)
        base=struct.unpack('<4i',read(ptr(score),16))
        delta=struct.unpack('<4i',read(ptr(score+4),16))
        assert ptr(0x825770c4+4)==30000 and tuple(x+y for x,y in zip(base,delta))==(200,0,0,0)
        # Only the first distance band adds awareness for a ground
        # hunter in the default state. Check the real 0x10 script tail.
        assert read(ptr(ptr(0x82c4cad0+12))+63,6)==bytes.fromhex('05 01 02 00 ff fd')
        yield f'pub const NOTICE_ARC:u16={arcs[0]};'
        yield f'pub const NOTICE_RANGE:f32={bands[0]};'
        yield f'pub const NOTICE_LIMIT:f32={bands[-1]};'
        yield f'pub const NOTICE_TICKS:f32={30000/(base[0]+delta[0])};'
        choices=[]
        for block in waiting[0].split(bytes.fromhex('80 00 03'))[1:]:
            cuts=[]
            for i,(group,slot) in enumerate(((1,10),(0,6),(0,3))):
                op=block[7*i:7*i+7]
                assert op[:2]==bytes((128,i+1)) and op[3:]==bytes((5,group,slot,0))
                cuts.append(sum(block[2:7*i+3:7]))
            assert cuts[-1]==32
            choices.append(cuts[:2])
        assert len(choices)==2
        yield f'pub const SEARCH_CUTS:[[u32;2];2]={choices};'
        ice=list(struct.iter_unpack('<3fif',read(0x82c4c758,100)))
        assert all(bone==16 for _,_,_,bone,_ in ice) and read(0x82c4c758+112,4)==bytes([255])*4
        yield 'pub const ICE:&[(u16,[f32;3])]=&['
        for x,y,z,_,time in ice: yield f'({int(time)},[{x},{y},{z}]),'
        yield '];'
        rain=list(struct.iter_unpack('<4i',read(0x82c7bc7c,160)))
        assert read(0x82c7bc7c+160,4)==bytes([255])*4
        yield 'pub const RAIN:&[(u16,[f32;3])]=&['
        for time,x,y,z in rain: yield f'({time},[{x}.,{y}.,{z}.]),'
        yield '];'
        pts=struct.iter_unpack('<3f',read(0x82775a18,14*12))
        yield f'pub const SHARDS:[[f32;3];14]={[list(v) for v in pts]};'
        recovery=struct.unpack('<23H',read(0x82c4bc34,46))
        assert recovery[-1]==65535
        yield f'pub const RECOVERY:[u16;22]={list(recovery[:-1])};'
    for r in rows('空中分派314'):
        assert r['目标'] in ('3:16','3:17','3:18','3:19','3:20','3:21')

def rage_steps(clips):
    # 81733142 OR chains feeding one 81F497FC each. Keep separate calls
    # at the same sample (two feet) separate, including 123 at 396.
    shared={
        '0x81A0290C':[16,44],
        '0x81A02240':[28,94],
        '0x81A022BC':[56,108,150],
        '0x81A02392':[78,124,162],
        '0x81A012DA':[12,66],
        '0x81A01088':[20,88],
        '0x81A03704':[84,156],
    }
    calls=rows('表现和挂点条件')
    steps=defaultdict(list)
    for r in calls:
        if (r['效果组'],r['子号'])!=('1023','18'):
            continue
        c=int(r['片段'])
        site=r['调用VA']
        gate,fn=r['其他正门'].split('→')
        assert fn=='0x8183B51C' and r['目标VA']=='0x81F497FC'
        # The joint read between the area check and the direct emitter
        # already uses the runtime index, unlike a PAC attachment row.
        joint,=[int(b['R1']) for b in calls if b['片段']==r['片段']
                and b['目标VA']=='0x8168CAEE' and gate<b['调用VA']<site]
        points=shared.pop(site) if not r['必经跨点VA'] else [int(r['必经采样近邻值'])]
        assert joint in (8,13,22,27) and all(2<t<clips[c][0] for t in points)
        steps[c].append(f'(JOINT_{joint} as u16,&{points})')
    assert not shared and len(steps)==23 and sum(map(len,steps.values()))==63
    yield "pub fn rage_steps(c:u16)->&'static [(u16,&'static [u16])]{match c{"
    for c,v in steps.items():
        yield f"{c}=>&[{','.join(v)}],"
    yield '_=>&[]}}'

def make():
    # 81F76DEE selects distance/color channels, independent of moon and light keys.
    fog=rows('test002-review/环境八键')
    tracks=defaultdict(list)
    for r in fog:
        if r['场景']=='360':
            assert float(r['距离0'])==0 and float(r['权重'])==1
            tracks[int(r['轨号'])].append((int(r['计时']),float(r['距离1']),[int(r[k]) for k in 'RGB'],int(r['过渡20'])))
    assert list(map(len,tracks.values()))==[4,1,2,1]
    yield "pub type FogKey=(u16,f32,[u8;3],u16);pub const FOG:[&[FogKey];4]=["+",".join('&'+str(tracks[i]) for i in range(1,5))+"];"
    for obj in (177,181,182,188,198,273,284,285,286,287,301,302,304,310,311,312,313,316,318,323):
        i=int(re.search(rf'const ATTACK_DISU_62_{obj}: .*?= [(](\d+),',bindings)[1])
        h=hde[16+i*32:48+i*32]
        assert len(h)==32 and h[6]==2
        shell=bytearray(56)
        shell[:30]=h[:30]
        shell[30:32]=bytes([255,255])
        shell[32]=h[30]
        shell[40:44]=bytes([0,0,128,63])
        shell[44]=h[31]
        yield f'pub const SHOT_{obj}:[u8;56]={list(shell)};'

    yield 'use crate::port::*;'
    yield from macro_programs()
    burst=[r for r in rows('逐点生成规则') if r['对象']=='62:188']
    yield 'pub const BURSTS:[(&[u16],u16);2]=['
    for r,pitch in zip(burst,(0x11c7,0x889),strict=True):
        points=list(map(int,r['点或窗口'].split()))
        assert len(points)==11 and r['片段']=='127'
        yield f'(&{points},{pitch}),'
    yield '];'
    yield 'pub fn area_time(row:u16)->f32{match row{'
    for obj in (178,183,184,185,186,187,189,264,266,268,270,271,272,288,290,293,294,298,299,303,304,305,306,307,308,309,326,327,314,315,317,319,321,324):
        i=int(re.search(rf'const ATTACK_DISU_62_{obj}: .*?= [(](\d+),',bindings)[1])
        h=hde[16+i*32:48+i*32]
        yield f'{i}=>{int.from_bytes(h[:2],"little")+int.from_bytes(h[2:4],"little")}.,'
    i=int(re.search(r'const ATTACK_DISU_78_44: .*?= [(](\d+),',bindings)[1])
    h=hde[16+i*32:48+i*32]
    yield f'{i}=>{int.from_bytes(h[:2],"little")+int.from_bytes(h[2:4],"little")}.,'
    yield '_=>unreachable!()}}'

    for clip,count in ((17,177),(18,51)):
        z=[float(r['本地Z']) for r in rows('根位移采样') if int(r['片段'])==clip]
        assert len(z)==count and z[-1]>z[0]
        yield f'pub const APPROACH_{clip}:[f32;{count}]={z};'
    cells=[-1]*640
    for r in rows('AI随机格'):
        i=(((int(r['EMD'],16)-36)*2+int(r['35分支']))*5+int(r['距离档'])-1)*32+int(r['低5位'])
        assert cells[i]==-1
        cells[i]=int(r['宏'])
    assert min(cells)==1 and max(cells)==31
    yield f'pub static MACROS:[u8;640]={cells};'
    clips=[(0,0,0,False)]*148
    for r in rows('切片与混合参数'):
        clips[int(r['片段'])]=(int(float(r['原末点'])),int(r['有符号混合6']),int(float(r['循环起点原值'])) if r['循环']=='1' else 0,r['循环']=='1')
    yield f'pub static MOT:[(u16,u8,u16,bool);148]={str(clips).lower()};'
    yield f'pub static ROOT_SPEED:[u16;148]={root_speeds()};'
    assert clips[147][0]==866 and clips[48][2]==88
    review=rows('test002-review/混合参数与早期事件')
    assert len(review)==len(set(r['片段'] for r in review))==97
    for r in review:
        end,raw,b,loop=clips[int(r['片段'])]
        assert (end,raw,b,int(loop))==tuple(int(r[k]) for k in ('末键','表值','回卷点','循环'))
        assert int(r['缺省更新数'])==(raw//2+1 if raw else 0)
    yield from rage_steps(clips)
    cameras=defaultdict(list)
    review=rows('test002-review/镜头反馈')
    assert len(review)==62
    for r in review:
        c=int(r['片段'])
        if c==17: points=[56,108,150] # 81A02244..C8
        elif c==134: points=[220,282] # 81A0078C..C0
        elif c==145: # 819FF240..358
            start=100 if r['调用VA']=='0x819FF2C4' else 70
            points=[start+45*i for i in range(5)]
        else: points=[int(r['必经跨点近邻'])]
        for t in points:
            cameras[c].append((t,int(r['源时长'])*2,int(r['峰值']),int(r['距离范围'])))
    yield "pub fn shakes(c:u16)->&'static [(u16,u16,u16,u16)]{match c{"
    for c,entries in cameras.items(): yield f"{c}=>&{entries},"
    yield '_=>&[]}}'
    fx=defaultdict(list)
    for r in rows('PAC动作效果'):
        c=int(r['片段'])
        route="FX_"+r['库']+'_'+r['选择号']
        assert f'const {route}:' in bindings,route
        xyz=[float(r[k]) for k in 'XYZ']
        fx[c].append("(%s,%s,JOINT_%s,%s,%s)"%(r['采样'],route,r['骨'],xyz,r['标志']))
    assert sum(map(len,fx.values()))==1055 and len(fx[147])==42
    yield "pub type Cue=(u16,usize,i16,[f32;3],u16);pub fn fx(c:u16)->&'static [Cue]{match c{"
    for c,v in fx.items():yield f"{c}=>&[{','.join(v)}],"
    yield '_=>&[]}}'
    hits=defaultdict(list)
    for r in rows('逐点生成规则'):
        if not r['对象'].startswith('78:'):continue
        key='ATTACK_DISU_'+r['对象'].replace(':','_')
        if 'const '+key+':' in bindings:
            hits[int(r['片段'])].append('(%s,%s.0)'%(r['点或窗口'],key))
    assert len(hits[147])==3 and len(hits[143])==3
    yield "pub fn attached(c:u16)->&'static [(u16,u16)]{match c{"
    for c,v in hits.items(): yield f"{c}=>&[{','.join(v)}],"
    yield '_=>&[]}}'
    yield 'pub const COLUMNS:&[(u16,u16,[f32;3])]=&['
    for r in rows('逐点生成规则'):
        if r['片段']!='145':continue
        pts=re.findall(r'局部[(]([^)]+)[)]',r['证据与限制'])
        assert len(pts)==5
        for t,xyz in zip(r['点或窗口'].split(),pts,strict=True):
            yield f"({t},{r['对象'][3:]},[{xyz}]),"
    yield '];'
    yield 'pub type SkyKey=(u16,u8,[f32;3]);pub static SKY:[([u16;3],&[SkyKey]);5]=['
    for i in range(5):
        track=[r for r in rows('战区五轨') if int(r['序号'])==i]
        rot=[int(track[0]['转角'+k]) for k in ['44','48','52']]
        yield f'({rot},&['
        for r in track:
            yield '(%s,%s,%s),'%(r['源计数'],r['模式'],[float(r[k]) for k in 'XYZ'])
        yield ']),'
    yield '];'
(out/'tables.rs').write_text('\n'.join(make()),encoding='utf8')
