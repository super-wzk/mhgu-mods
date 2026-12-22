"""Check the installed NRO, ARC bindings, LMT, HTS and the selected m16d carrier keys."""
from package import *
from prepare import rows
from collections import Counter
from elftools.elf.elffile import ELFFile
from assemble import out,mod,sha
import sys
branch=sys.argv[1:]==['--branch']
assert branch or not sys.argv[1:]
installed=out/'mods'/mod/'romfs/nativeNX'
nro=root/'em107_disufiroa.nro'
if not branch:assert sha(installed/'plugins/em107_disufiroa.nro')==sha(nro)
report=w/('branch-records' if branch else 'records')
report.mkdir(exist_ok=True)
def table(name,header,items):
    with (report/(name+'.csv')).open('w',newline='',encoding='utf-8-sig') as f:
        writer=csv.writer(f);writer.writerow(header);writer.writerows(items)
def unpack(path):
    return {(n,k):u for n,k,_,_,u in members(path.read_bytes())}
arc=unpack(w/'em107_00.arc' if branch else installed/'arc/enemy/em107_00.arc')
types=(repo/'plugins/mhgu-sdk-runtime/src/species/custom.rs').read_text().split('const TYPES: [u32; 51] = [')[1].split('];')[0]
types=[int(s.strip(),0) for s in types.split(',') if s.strip()]
assert len(types)==51
bindings=(root/'target/assets/bindings.rs').read_text()
paths={slot:path.replace('\\\\','\\') for slot,path in re.findall(r'ResourceSlot::(\w+), path: c"([^"]+)"',bindings)}
assert len(paths)==23
files=[]
for r in rows('承接槽差异'):
    i=int(r['槽']);n=r['名'];p=paths.get(n)
    if p:
        assert (p,types[i]) in arc and types[i]==int(r['样件类型'] or r['原类型'],16)
        size=len(arc[p,types[i]]());assert size>0
    files.append([i,n,r['FID'],r['原路径'],hex(types[i]),p or 'FFFFFFFF',size if p else 0,'em107_00.arc' if p else 'Custom 空槽，无宿主继承'])
assert len(files)==51 and sum(x[-2]>0 for x in files)==23
table('FILES',['槽','SDK','042对照FID','042原路径','类型','本种路径','长度','载体'],files)
def field(slot):return arc[paths[files[slot][1]],types[slot]]()
def u(b,i):return struct.unpack_from('<I',b,i)[0]
import event_camera
assert paths['CameraMotion']==event_camera.NAME and types[11]==event_camera.KIND
lcm=field(11)
assert lcm==event_camera.encode() and lcm[:8]==b'LCM\0\x05\0\0\x01'
assert [i for i in range(256) if u(lcm,8+4*i)]==[70,71]
for slot,index,cuts in event_camera.TRACKS:
    head=u(lcm,8+4*slot)
    assert u(lcm,head+32)==401
    for lane in range(3):
        assert u(lcm,head+44+36*lane)==(9 if lane==2 else 3)
        assert u(lcm,head+56+36*lane)+16*401<=len(lcm)
    assert u(lcm,head+168)+8*401<=len(lcm)
def h(b,i):return struct.unpack_from('<H',b,i)[0]
# GU 3267D0 selects the PEL proof by ID, not by ARC order. Check the
# compiled bank bytes, the actual path in every proof, and all EFL members.
pel=arc[r'effect\frontier_em107_00\particles',0x5a525c16]()
assert pel[:4]==b'PEL\0'
packed=bytes(map(int,bindings.split('static EFFECTS:',1)[1].split('&[',1)[1].split(']',1)[0].split(',')))
assert packed in nro.read_bytes()
selectors=list(struct.iter_unpack('<HH',packed))
assert len(selectors)==858+42
count=u(pel,12)
offset=16
lifetimes=[]
depth_rows=[]
ice_births={}
# Check the installed material blocks, including shared burst and sheet meshes.
ice_materials=set()
draws=0
for (name,kind),read in arc.items():
    if kind!=0x2749c8a8 or not name.startswith('effect\\frontier_em107_00\\'):continue
    mrl=read()
    if b'effect\\frontier_em107_00\\t3\0' in mrl:ice_materials.add(name)
    for i in range(u(mrl,8)):
        row=u(mrl,24)+60*i
        block=u(mrl,row+52)
        assert u(mrl,row+24)==27 and u(mrl,block+25*12+4)==0x5bbc25ea, name
        assert mrl[block+336:block+348]==struct.pack('<3f',1.,1.,1.), name
        assert mrl[block+656:block+668]==bytes(12), name
        draws+=1
assert draws==267

for i in range(count):
    length=pel[offset]
    name=pel[offset+1:offset+1+length].decode()
    offset+=length+2
    assert name==rf'effect\frontier_em107_00\e{i}' and h(pel,offset+48)==i
    offset+=160
    efl=arc[name,0x6d5ae854]()
    assert efl[:4]==b'EFL\0' and u(efl,8)+48==len(efl)
    data=efl[48:]
    assert u(data,8)&255==0x12
    particle=data[u(data,4)>>8:]
    mesh=particle[80:128].split(b'\0')[0].decode()
    if particle[116:119]==b'FZR' and h(particle,126)>1 and not particle[139]&16:
        first,index,total=struct.unpack_from('<IHH',particle,120)
        assert (first&65535)+index==i and u(data,(u(data,0)>>8)+72)==1
        ice_births.setdefault(first,[]).append((i,index,total,mesh.rsplit('\\',1)[-1]))
    if mesh in ice_materials:
        flags=particle[136:139]==b'FZF'
        no_write=flags and bool(particle[139]&64)
        soft=flags and struct.unpack_from('<f',particle,140)[0]>0
        write=not (no_write or soft)
        assert u(particle,4)==int(write)<<26
        depth_rows.append((i,mesh.rsplit('\\',1)[-1],particle[3],int(no_write),int(soft),int(write)))
    else:
        assert not u(particle,4)&(1<<26)
    lifetimes.append((u(data,u(data,16)+100),u(data,(u(data,8)>>8)+4)))
assert len(pel)==offset+4 and all(n and start+n<=count for start,n in selectors)
assert len(depth_rows)==619 and sum(r[-1] for r in depth_rows)==427
table('冰晶深度',['EFL','模型','GU混合','原版禁写','软粒子','显式写深度'],depth_rows)
assert len(ice_births)==119 and sum(map(len,ice_births.values()))==327
for packets in ice_births.values():
    assert [(index,total) for _,index,total,_ in packets]==[(j,len(packets)) for j in range(len(packets))]
assert sum([r[-1] for r in group]==['m89','m88'] for group in ice_births.values())==63
table('冰晶姿态',['分组','EFL','层序','组内层数','模型'],[(k,*r)for k,v in ice_births.items()for r in v])
def layers(idx):
    first,n=selectors[idx]
    return lifetimes[first:first+n]
# Read both RGBA endpoints of the final packets, including re-entry copies.
ice={(1024,0):{55,56,57},(1024,22):{55},(1075,0):{55,56,57},
     (1075,1):{55,56,57},(1075,11):{55,56,57},(1075,16):{117},
     (1075,19):{204,205,206},(1075,21):{111},(1075,22):{113},(1075,23):{115},
     (1075,37):{197,198,199,200},(1076,18):{192},(1076,28):{192},
     (1076,22):{111,113,115},(1076,27):{125,129,130,131},(1076,29):{141,146,147,148,149},
     (1077,21):{55,56,57,147},(1079,0):{55,56,57},(1079,3):{57},
     (1079,10):{144,145,149,*range(154,161)},(1076,33):{152,153,*range(177,186)},
     (2000,0):{88},(2000,1):{88},(2000,2):{88},(2000,3):{32845},(2000,4):{59,60}}
glows=[]
def check_ice(bank,fx,route,age):
    first,n=selectors[route]
    found=set()
    for j in range(first,first+n):
        data=arc[rf'effect\frontier_em107_00\e{j}',0x6d5ae854]()[48:]
        model=data[u(data,4)>>8:]
        name=model[80:116].split(b'\0')[0].rsplit(b'\\',1)[-1]
        if not name.startswith(b'm') or not name[1:].isdigit():continue
        mesh=int(name[1:])
        if mesh not in ice[bank,fx]:continue
        found.add(mesh)
        ptr=h(model,66)
        rgba=[model[ptr+8+12*k+i:ptr+12+12*k+i] for k in range(model[ptr]) for i in (0,4)]
        rgb=max(max(v[:3]) for v in rgba)
        alpha=max(v[3] for v in rgba)
        assert model[3]==0
        if bank==2000:
            assert rgb==255 and alpha==(128 if fx==3 else 255)
        else:
            assert rgb in (175,255) and alpha==255
        glows.append((bank,fx,j,name.decode(),alpha,rgb,age))
    assert found==ice[bank,fx],(bank,fx,found)
frozen_routes={}
for bank,fx in ice:
    route=int(re.search(rf'pub const FX_{bank}_{fx}:usize=(\d+)',bindings)[1])
    check_ice(bank,fx,route,0)
    if bank==2000:frozen_routes[route]=fx
assert len(glows)==127
history=[]
for route,base,steps in re.findall(r'(\d+)=>(\d+)\+usize::from\(\(age/2\).min\((\d+)\)\)',bindings):
    route,base,steps=map(int,(route,base,steps))
    for i in range(1,steps+1):
        age=2*i
        if route in frozen_routes:check_ice(2000,frozen_routes[route],base+i,age)
        expected=[(max(0,d-age),life-max(0,age-d)) for d,life in layers(route) if d+life>age]
        assert layers(base+i)==expected
        history.append((route,age,base+i,len(expected)))
assert len(history)==496 and len(glows)==687
table('冰柱发光层',['库','选择号','EFL','模型','峰值Alpha','峰值RGB','续播年龄'],glows)
fan=int(re.search(r'pub const FAN_BASE:usize=(\d+)',bindings)[1])
parent=int(re.search(r'FX_1078_14:usize=(\d+)',bindings)[1])
disc=int(re.search(r'pub const SKY_DISC:usize=(\d+)',bindings)[1])
assert disc==fan+33 and selectors[disc:]==[(count-42+i,1) for i in range(42)]
assert selectors[fan:disc]==[(selectors[parent][0]+i,1) for i in range(33)]
table('复起续播',['源路由','年龄','成品路由','有效层数'],history)
print('PEL',count,'EFL, resume',len(history),'fan',disc-fan,'disc',len(selectors)-disc)
if not branch:assert field(37)==(installed/'enemy/em107_00/main.emc').read_bytes()
mot=field(4);body=field(30);hde=field(26);hts=field(28);model=field(0)
tail=field(1);dtp=field(34);option=field(45);dtt=field(33)
assert tail[:4]==b'MOD\0' and u(tail,12)==334
assert (paths[files[1][1]],0x2749c8a8) in arc
# 819FE036 -> body and alternate textures. The detached tail shares
# this material table but does not draw slots 35..53.
mrl=arc[paths[files[0][1]],0x2749c8a8]()
animated=[]
for i in range(u(mrl,8)):
    row=u(mrl,24)+60*i
    if not u(mrl,row+48):continue
    start=u(mrl,row+56)
    assert u(mrl,start+8)==128 and u(mrl,start+36)==0x4110
    for k in range(65):
        frame,value=struct.unpack_from('<If',mrl,start+44+8*k)
        alpha=255*(32+min(k,64-k))//64
        assert frame==2*k and round(255*value)==alpha
    animated.append(i)
assert len(animated)==38 and animated[:19]==list(range(35,54))
draws={u(model,p+4)>>12&4095:p for p in range(u(model,48),u(model,48)+48*h(model,8),48)}
for i in animated:
    row=u(mrl,24)+60*i
    assert u(mrl,row)==0x23823d1b and u(mrl,row+12)==0xd3b1d18e
    assert u(model,draws[i]+20)==0x77d87024
for i in (48,49,101,102):
    p=draws[i]
    off=u(model,52)+u(model,p+16)
    alpha=model[off+31:off+32*h(model,p+2):32]
    assert len(alpha)==440 and alpha.count(0)==233 and alpha.count(255)==149
for i in (13,14,15,67,68,69):
    row=u(mrl,24)+60*i
    assert i in draws and u(mrl,row+16)==0xb81391b9 and u(mrl,row+28)==0x8d908000
assert len(dtp)==125 and dtp[10]==2 and dtp[13]==1
for at,kind,count,radius,joint in [(77,1,2,160.,255),(89,0,4,400.,2)]:
    assert dtp[at:at+2]==bytes([kind,count]) and struct.unpack_from('<f',dtp,at+4)[0]==radius and dtp[at+9]==joint
assert u(dtt,56)==7200
assert struct.unpack_from('<HHBBH',dtt,120)==(2000,1,1,255,4000)
assert sorted({(h(body,p),h(body,p+8),h(body,p+12)) for p in range(16,16+37*44,44) if h(body,p+12)})==[(34,0,4),(51,6,1)]
assert h(option,6)==2 and 0<u(option,12)<len(option)
for i in range(46,51):
    psb=field(i)
    assert len(psb)==346 and psb[4:6]==bytes([12,6]) and psb[8]==0
    for slot,weights in ((8,(36,36,10,10,8)),(5,(30,30,17,17,6))):
        pos=26+4*psb[slot]
        assert list(struct.iter_unpack('<BBH',psb[pos:pos+20]))==[(weight,1,26780+j) for j,weight in enumerate(weights)]
        assert psb[pos+20:pos+24]==bytes([255,255,0,0])
ids={int(i):(int(f),int(j)) for f,j,i in re.findall(r'const ATTACK_DISU_(\d+)_(\d+): .*?= [(](\d+),',bindings)}
assert h(model,6)==56 and u(body,8)==37 and sorted(ids)==list(range(u(hde,8)))
assert Counter(f for f,j in ids.values())=={62:61,78:50}
controllers={(62,i) for i in (192,243,267,269,289,295,296,297,300)}
assert set(ids.values()).isdisjoint(controllers)
assert set(ids.values())|controllers=={(int(r['族']),int(r['子号'])) for r in rows('对象参数联查')}
assert 'const FX_5036_0:' in bindings and 'const FX_5036_1:' in bindings
for suffix in ('m16399','m16400','t16385'):
    assert any(n==r'effect\frontier_em107_00'+'\\'+suffix for n,k in arc)
shapes={(int(r['族']),int(r['子号'])):r for r in rows('全招攻击几何') if r['族']=='62'}
src=''.join(p.read_text(encoding='utf8') for p in (root/'src').glob('*.rs'))
units=(root/'target/assets/tables.rs').read_text()
attack_rows=[]
assert all(h(body,16+i*44)<56 and h(body,22+i*44)<7 and h(body,24+i*44)<8 for i in range(37))
actual={i:u(mot,u(mot,8+4*i)+8) for i in range(h(mot,6)) if u(mot,8+4*i)}
assert len(actual)==97 and all(actual[int(r['片段'])]==int(float(r['原末点']))+1 for r in rows('切片与混合参数'))
for i,(f,j) in sorted(ids.items()):
    g=hde[16+i*32+25]; assert g<u(hts,8)
    count,at=struct.unpack_from('<II',hts,16+8*g)
    assert count and at+48*count<=len(hts)
    joint=h(hts,at)
    row=hde[16+i*32:48+i*32]
    name=f'ATTACK_DISU_{f}_{j}'
    assert name in src or name in units,name
    if f==62:
        if 177<=j<=189:
            assert name in src and int.from_bytes(row[12:16],'little') in (4,128,0)
        r=shapes[f,j]
        assert count==1 and joint==(65534 if r['源骨或特殊码']=='121' else 65535)
        assert h(hts,at+4)==int(r['形状']) and struct.unpack_from('<f',hts,at+12)[0]==float(r['半径'])
        if j in [177,181,182,188,198,273,284,285,286,287,301,302,304,310,311,312,313,316,318,323]:
            shell=bytes(json.loads(re.search(rf'const SHOT_{j}:\[u8;56\]=(\[.*?\]);',units)[1]))
            assert len(shell)==56 and shell[:30]==row[:30] and shell[44]==row[31] and f'SHOT_{j}' in src
    elif j in (33,44,45,46,48,53,54):
        assert count==1 and joint==65535 and name in src
    else:assert all(h(hts,at+k*48)<56 for k in range(count))
    if (f,j) in ((78,22),(78,44),(78,49),(62,298),(62,326),(62,327)):
        assert row[6]=={22:43,44:2,49:49,298:49,326:0,327:0}[j]
        assert count==(4 if j==49 else 1)
        if j in (49,298,326,327):assert h(row,4)==(40 if j in (49,298) else 0)
    if row[6] in (0,49):assert (f,j) in ((78,49),(62,298),(62,326),(62,327))
    if f==78 and j in (27,36):
        assert f'const CONTACT_{j}:u32={g};' in units
        if j==36:assert h(row,2)==132 and count==33
    attack_rows.append([i,f,j,g,count,joint,h(row,0),h(row,2),h(row,4),hex(u(row,12))])
table('攻击装配',['HDE','族','子号','HTS组','形状数','首挂点','延时','持续','威力','GU属性'],attack_rows)
print('FILES 23/51; LCM 2x401; BDD 37; HDE',len(ids),'HTS',u(hts,8),'MOT',len(actual))
source=native if branch else installed
seen=set()
quest_members=unpack(source/'loc/arc/quest/q11023602.arc')
link=next(read() for (name,k),read in quest_members.items() if k==LINK)
assert link[12+20*8:12+20*9-4].rstrip(b'\0')==b'rem_723602'
main_rem=quest_members[r'quest\rem\rem_723602',0x5b3c302d]()
assert len(main_rem)==184
assert list(struct.iter_unpack('<HBB',main_rem[24:44]))==[(26780+i,2 if i<2 else 1,v) for i,v in enumerate((26,26,18,18,12))]
for (name,k),read in quest_members.items():
    lang=name.split('\\',1)[0]
    if k==MESSAGE and lang in clients:
        raw=read()
        assert raw==(source/Path(*name.split('\\')).with_suffix('.gmd')).read_bytes()
        _,fields=quest_messages(raw)
        title,target,description=titles[lang]
        assert fields[:3]==[title,clients[lang],description] and fields[4]==target
        seen.add(lang)
assert seen==set(clients) and all(n.encode()+b'\0' in nro.read_bytes() for n in ['世界尽头','世界盡頭',r'sound\bgm\em\bgm_em107_00'])
songs=[]
for a,ids in [(unpack(source/'arc/stage/m72d/m72d.arc')[r'sound\bgm\map\m72d\bgm_m72d',0x167dbbff](),[0,1,19,20]),
              ((source/'sound/bgm/em/bgm_em107_00.stqr').read_bytes(),[539,540,541,615,616])]:
    assert a[:4]==b'STQR' and u(a,4)==8 and u(a,12)==len(ids)
    for j,track in enumerate(ids):
        req=u(a,36)+140*j
        assert h(a,req)==track and u(a,req+92)==(j if j<u(a,8) else 0xffffffff)
    for i in range(u(a,8)):
        off,size,total,channels,rate,start,end,kind,pad=struct.unpack_from('<9I',a,u(a,32)+36*i)
        path=a[off:].split(b'\0',1)[0].decode().replace('\\','/')+'.opus'
        wav=(source/path).read_bytes()
        assert size==len(wav) and struct.unpack_from('<4I',wav)==(total,2,start,end)
        assert u(wav,60)==rate==48000 and channels==2 and 0<=start<end<=total
        songs.append([ids[i],path,total,start,end])
assert len(songs)==7
table('地图与战斗音乐',['请求','路径','采样','循环起','循环止'],songs)
def stage(folder,m):
    d={}
    for s in ('arc/stage/m@d/m@d.arc','arc/stage/m@d/a00.arc','arc/stage/m@d/a01.arc','loc/arc/stage/map_com/m@.arc','eng/arc/stage/map_com/m@_eng.arc','eng/arc/stage/mapUI/m@d/a00_ui_eng.arc','eng/arc/stage/mapUI/m@d/a01_ui_eng.arc'):
        path=s.replace('@',m)
        for key in unpack(folder/path):
            d[key]=path
    return d
if not branch:
    stock=stage(rom/'nativeNX','16');ready=stage(installed,'72')
    import ast
    arena=unpack(installed/'arc/stage/m72d/a01.arc')
    sm,=[read() for (_,k),read in arena.items() if k==0x58a15856]
    states=ast.literal_eval((root/'target/assets/moon.rs').read_text().split('3]=')[1].replace('&','').strip(';'))
    groups={}
    for p in range(u(sm,48),u(sm,48)+48*h(sm,8),48):
        groups.setdefault(u(sm,p+4)&4095,[]).append(p)
    assert set(groups)==set(range(1+max(groups))) and max(groups)<512
    assert {g for track in states for t,ids in track for g in ids}==set(groups)-{0}
    for track in states:
        for t,ids in track:
            sky,moon=ids
            assert sky!=moon and groups[sky]
            a,b=groups[moon]
            assert [u(sm,p+4)>>12&4095 for p in (a,b)]==[16,17]
            assert not any((u(sm,p+4)>>12&4095) in (16,17) for p in groups[sky])
            assert (u(sm,a+8)>>8&255)<(u(sm,b+8)>>8&255)
    def lunar_rgb(ids):
        p=groups[ids[1]][0]
        start=u(sm,52)+u(sm,p+16)
        return {tuple(sm[i:i+3]) for i in range(start+20,start+24*h(sm,p+2),24)}
    assert lunar_rgb(states[0][0][1])==lunar_rgb(states[2][-1][1])=={(89,89,89)}
    assert lunar_rgb(states[1][-1][1])==lunar_rgb(states[2][0][1])=={(89,0,17)}
    assert states[0][0][1][1]==states[1][0][1][1]==states[2][-1][1][1]
    assert states[1][-1][1][1]==states[2][0][1][1]
    colors=[next(iter(lunar_rgb(ids))) for t,ids in states[1] if t<=600]
    assert max(abs(x-y) for a,b in zip(colors,colors[1:]) for x,y in zip(a,b))==1
    for i,src in enumerate(rows('test002-review/基础雾与屏幕色层')):
        area=unpack(installed/f'arc/stage/m72d/a0{i}.arc')
        scene,=[read() for (path,k),read in area.items() if k==0x4c0db839 and path.endswith('-f')]
        def at(idx):return u(scene,24+32*idx+28)
        main=43+25*i
        assert scene[at(main-14)]==0 and scene[at(main+1)]==i
        assert u(scene,at(main+2))==1 and scene[at(main+3)]==0
        assert h(scene,at(main+5))==0 and h(scene,at(main+6))==256
        for j in range(8):
            argb=int(src[f'颜色{j}'],16).to_bytes(4,'big')
            assert bytes(round(v*255) for v in struct.unpack_from('<4f',scene,at(main+7+j)))==argb[1:]+argb[:1]
        rgb,start,end=[(0x17e0,0x17c0,0x17d0),(0x18f0,0x1910,0x1920)][i]
        assert [struct.unpack_from('<f',scene,t)[0] for t in (start,end)]==[float(src[k]) for k in ('距离16','距离17')]
        assert bytes(round(v*255) for v in struct.unpack_from('<3f',scene,rgb))==int(src['基础ARGB'],16).to_bytes(4,'big')[1:]
    sis=unpack(installed/'loc/arc/stage/map_com/m72.arc')
    camp=sis[r'stage\m72d\m72a00d\m72a00d-info',0x065375d5]()
    assert u(camp,28)==1 and camp[49]==1 and h(camp,22)==h(camp,82)==h(camp,102)==0xdb7f
    x,y,z=struct.unpack_from('<fff',camp,36)
    assert (round(x),round(y),round(z))==(-1642,-7,756) and struct.unpack_from('<ff',camp,52)==(300.,800.)
    arena=sis[r'stage\m72d\m72a01d\m72a01d-info',0x065375d5]()
    assert h(arena,22)==0x8000 and round(struct.unpack_from('<f',arena,16)[0])==3000
    sc=[]
    def slot(key,n,k,optional=False):
        target=n.replace('/','\\').replace('@','72')
        src=n.replace('/','\\').replace('@','16')
        file=ready.get((target,k))
        sc.append([key,hex(k),src,stock.get((src,k),'空'),target,file or '空','重定向' if file else ('不沿用载体附加 SDL、破坏物或镜头' if (src,k) in stock else '可选空槽')])
        if not file and not optional:raise ValueError((key,n,hex(k)))
    for area in range(2):
        s=f'stage/m@d/m@a0{area}d'
        t=f'm@a0{area}d'
        for i,suffix in enumerate(('g00','w00','g00-shell','w00-shell','cam')):
            slot(41513+364*i+208+area,s+'/collision/'+t+'-a-'+suffix,0x51fc779f)
        for key,name,k in [(43333,s+'/'+t+'-info',0x065375d5),(43725,s+'/sdl/'+t+'-f',0x4c0db839),(51007,s+'/'+t,0x58a15856),(51996,'sound/call/map/m@d/'+t,0x2543b93e),(52724,'sound/se/map/m@d/'+t+'/snd_'+t,0x1bcc4966),(53452,s+'/etc/'+t+'-cam',0x6b41a2f9),(53872,'relation/m@/'+t[:-1],0x1e329efc)]:
            slot(key+208+area,name,k,key in (53452,53872))
        for i in range(5):slot(44455+65*16+5*area+i,s+'/sdl/'+t+f'-a{i:02}',0x4c0db839,True)
        for i in range(4):slot(48095+52*16+4*area+i,s+'/sdl/'+t+f'-k{i+1:02}',0x4c0db839,True)
        slot(54465+area,'stage/_point_pos/map@/'+t[:-1],0x450a16e3)
        slot(54659+area,'stage/_way_point/map@/'+t[:-1],0x5f36b659)
        slot(55496+area,'eng/GUI/01_quest/map/m@/'+t+'n',0x22948394)
    for key,n,k in [(43697,'stage/m@d/m@d',0x6ff78212),(51735,'stage/m@d/m@d-item/m@d-item',0x58a15856),(51790,'table/snd_fs_ase@',0x58072136),(51817,'sound/se/map/m@d/snd_m@d',0x232e228c),(51848,'sound/se/map/m@d/snd_m@d',0x2b40ae8f),(51880,'sound/bgm/map/m@d/bgm_m@d',0x167dbbff),(51912,'effect/pec/pec_m@d',0x6fcc7ad4),(51968,'effect/pel/st/m@_000',0x5a525c16),(53816,'effect/pel/st/m@_100',0x5a525c16),(53844,'table/stage/setItemData/m@d',0x0c6d4399),(54244,'table/stage/kowareObjData/m@d',0x02dd067f),(55047,'stage/m@d/m@d',0x52776ab1),(55075,'enemy/area_patrol/_map@',0x0947f3c8),(55103,'enemy/area_select/_map@',0x15e98d21),(55132,'eng/GUI/01_quest/map/m@/map@dn',0x22948394)]:
        slot(key+16,n,k,key==54244)
    slot(54712+160+8,'stage/m@d/m@d_g',0x25fd693f)
    table('m72d',['键','类型','载体路径','GU档案','SDK目标','成品档案','结果'],sc)
    print('m72d',len(sc),Counter(x[-1] for x in sc))
with (root/'target/armv7a-none-eabi/release/libem107_disufiroa.so').open('rb') as f:
    elf=ELFFile(f)
    payload=nro.read_bytes()
    code=elf.get_section_by_name('.text').data()
    assert payload[16:20]==b'NRO0' and payload[:16]==code[:16] and payload[0x80:len(code)]==code[0x80:]
    assert elf.get_section_by_name('.dynstr').data() in payload
    imports=[s.name for s in elf.get_section_by_name('.dynsym').iter_symbols() if s['st_shndx']=='SHN_UNDEF' and s.name]
    assert elf.header.e_flags&0x200 and all(n.startswith('forge_') or n in ['malloc','free','realloc','__aeabi_unwind_cpp_pr0'] for n in imports)
    table('NRO导入',['导入','外部浮点运算'],[(n,'无') for n in imports])
print(sha(nro))
