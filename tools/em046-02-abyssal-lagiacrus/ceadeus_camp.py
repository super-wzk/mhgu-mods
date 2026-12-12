import sys,struct,re,hashlib
from pathlib import Path
from frontier_quest import members, archive
import ceadeus_fx

def compile_camp(tools, water):
    sys.path[:0]=[str(tools),str(water/'tools')]
    from prepare_ce004_wall_fx import Compiler,full,restore,pel_record,pel_lists
    from convert_map_assets import scheduler
    import sdl
    class Camp(Compiler):
        def dependency(self,name,kind):
            if not name:return ''
            if (name,kind) in self.cache:return self.cache[name,kind]
            raw=(water/'source/m07a00'/(name.replace('\\','/')+f'.{kind:08x}')).read_bytes()
            if kind==full.water.TEX:data,_=full.attack.source_texture(raw)
            else:
                assert kind==full.attack.EAN
                data,_=full.attack.cafe_ean(raw)
            key='ceadeus\\wall\\camp_'+hashlib.sha256(raw).hexdigest()[:16]
            self.asset(key,kind,data)
            self.cache[name,kind]=key
            return key
    comp=Camp()
    raw=(water/'source/m07a00/effect/efl/qe/qe000/qe000_501.6d5ae854').read_bytes()
    effect=restore(raw,unit_converter=comp.unit)

    name=comp.asset(r'ceadeus\wall\qe000_501',full.water.EFL,effect)
    rows=[];events=[];records=[];names=[]
    def fl(x):return float(x).hex()+'f'
    def vector(vec):return '{'+','.join(map(fl,vec[:3]))+'}'
    for slot in (0,1):
        source=water/f'source/m07a00/stage/m07d/m07a00d/sdl/m07a00d-k{slot:02}.4c0db839'
        scene=sdl.parse(scheduler(source.read_bytes())[0])
        for _,_,cls,tracks in sdl.objects(scene):
            def val(key):return sdl.values(scene,tracks[key])[0]
            if cls==0xf54a316:
                assert val('mInitVec')==1 and val('mLightGroup')==8
                assert sdl.values(scene,tracks['mFrame'])==[0.,1800.]
                fields=('mInitPos','mInitRot','mInitVel','mVel','mRes','mRotVel','mRotRes')
                rows.append('{'+','.join(vector(val(k)) for k in fields)+','+
                            fl(val('mJimen'))+','+fl(val('mWait'))+'},')
                names.append(val('mpModel'))
            elif cls==0x6e8b3bd3:
                assert sdl.values(scene,tracks['mpEffectList'])[1].endswith('qe000_501')
                frame=tracks['mpEffectList']['times'][1]
                tag=1715+slot
                records.append(pel_record(name,dict(id=tag,joint=-1,k=-1,pos=[0]*3,rot=[0]*3,
                    scl=list(val('mScale')[:3]),world=True,once=True),S=comp.assets))
                events.append('{'+f'{slot+4},{tag},{fl(frame)},'+vector(val('mPos'))+'},')
    assert len(names)==6 and len(events)==2
    return comp.assets,records,rows,names,events

def prepare(root, tools, water, plugin):
    import shutil,json
    assets,records,rows,names,events=compile_camp(tools,water)
    from efl4u2gu import pel_lists
    src=root/'overlay02'
    out=root/'overlay04'
    def add(k,y,get):
        if k!=r'ceadeus\wall\bank' or y!=0x5a525c16:return
        groups=pel_lists(get())
        assert [n for n,_ in groups]==[0,5,0]
        bank=b'PEL\0'+struct.pack('<3I',15,0,7)+groups[1][1]+b''.join(records)+bytes(4)
        assert [n for n,_ in pel_lists(bank)]==[0,7,0]
        return k,bank
    cooked={}
    for leaf in ('em058_04.arc','em058_05.arc'):
        f=src/'romfs/nativeNX/arc/enemy'/leaf
        blob=ceadeus_fx.append_assets(archive(f,add),assets)
        result={(k,y):g for k,y,_,_,g in members(blob)}
        assert all(result[k]()==v for k,v in assets.items())
        assert pel_lists(result[r'ceadeus\wall\bank',0x5a525c16]())[1][0]==7
        cooked[f.relative_to(src)]=blob
    if not out.exists():shutil.copytree(src,out)
    for leaf,blob in cooked.items():(out/leaf).write_bytes(blob)
    header='/* Original m07a00d-k00/k01, in SDL order. */\n'
    header+='static const CeWallDebrisConfig ce_camp_debris[]={\n'+'\n'.join(rows)+'\n};\n'
    header+='static const char *const ce_camp_names[]={'+','.join(map(json.dumps,names))+'};\n'
    header+='static const __typeof__(ce_wall_fx_events[0]) ce_camp_fx[]={\n'+'\n'.join(events)+'\n};\n'
    (plugin/'native/ce_camp.inc').write_text(header.replace('m01','m62'),'utf8')
    print('camp',len(names),'models',len(events),'events',len(assets),'assets')

if __name__=='__main__':
    w=Path(__file__).resolve().parents[2]
    root=w.parent
    prepare(root,root.parent/'ceadeus/tools',root.parent/'water-combat',w/'plugins/em046-02-abyssal-lagiacrus')
