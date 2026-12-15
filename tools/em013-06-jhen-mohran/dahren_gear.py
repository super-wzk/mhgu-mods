import sys,json,csv,struct,re,os,collections,ast,pickle,hashlib
from pathlib import Path
import dahren as h
import armor4u2gu as A,weapon4u2gu as W,arcpack
root=h.root
orig=root/'豪山龙-MH4U'
doc=Path(os.environ['DAHREN_DOC']).parent
work=h.lab/'build/gear'
out=work/'out'
gear=list(csv.reader((doc/'装备终阶对照.csv').read_text('utf-8-sig').splitlines()))[1:]
weapons=[7,1,2,9,8,14,4,10]
def equip_path(i):
    if i<8:return 'arc/weapon/dahren/w%02d/model'%weapons[i]
    return 'arc/dahren/armor/'+Path(gear[i][-1]).stem
def models():
    import traceback,contextlib
    work.mkdir(parents=True,exist_ok=True)
    wi=pickle.loads((orig/'gear_src/weapons/out/wpn_mrl_index.pkl').read_bytes())
    ai=pickle.loads((orig/'gear_src/armor/out/mrl_index.pkl').read_bytes())
    failures=[]
    with (work/'convert.log').open('w',encoding='utf8') as log,contextlib.redirect_stdout(log):
        for i,row in enumerate(gear):
            src=str(orig/row[-1])
            dest=out/(equip_path(i)+'.arc')
            dest.parent.mkdir(parents=True,exist_ok=True)
            print(i,src,flush=True)
            try:
                if i<8:
                    data=W.convert(weapons[i],src,wi,model=322,log=print,anim=True)
                else:
                    data=A.convert(src,ai,ctc=True,edges=True,log=print)
                dest.write_bytes(data)
                (W if i<8 else A).check(str(dest))
            except (Exception,SystemExit) as e:
                traceback.print_exc()
                failures.append((i,str(e)[:112]))
    print('models',len(gear)-len(failures),collections.Counter(z for i,z in failures).most_common(4))
    assert not failures, [i for i,_ in failures]

def functions(filename,names,variables=()):
    # Load just the pure table helpers. The command-line frontends also
    # initialise unrelated 3U and GU binary dump paths at import time.
    tree=ast.parse(Path(filename).read_text('utf-8-sig'))
    keep=[x for x in tree.body if isinstance(x,ast.FunctionDef) and x.name in names or
          isinstance(x,ast.Assign) and getattr(x.targets[0],'id',None) in variables]
    scope={}
    exec(compile(ast.Module(body=keep,type_ignores=[]),str(filename),'exec'),scope)
    return scope

def source(number):
    p=next((orig/'装备与任务').glob('%02d-*.csv'%number))
    return list(csv.reader(p.read_text('utf-8-sig').splitlines()))[1:]

def data(p):
    return json.loads(p.read_text('utf-8-sig'))

def store(p,t):
    h.write(out/p,(json.dumps(t,indent=2,ensure_ascii=False)+'\n').encode())

def recipe(row,field):
    findings=re.findall(r'(\d+) [^|]*? x(\d+)',row[field])
    mapping=h.MATERIALS|h.COMMON_G
    assert len(findings)==row[field].count('|')+1<=4
    result=[[mapping[int(k)],int(num)] for k,num in findings]
    assert 6149<=result[0][0]<=6152
    return result

def content():
    # Only the two G reward pools change in the slay quest. Leave all
    # current combat, animation, menu, equipment and map inputs untouched.
    h.out=out
    h.rewards()
    h.break_rewards()
    h.quest()
    # dahren.py already builds the G-rank PSB from table 183.
    # Require that build as an input, never rewrite a live monster archive.
    enemy=h.read(h.lab/'build/romfs/nativeNX/arc/enemy/em013_08.arc')
    blob,=[z for (k,t),z in enemy.items() if k.endswith('hagi_s4_em013_08')]
    loot=b''.join(struct.pack('<BBH',int(x[6]),int(x[7]),h.MATERIALS[int(x[8])])
                  for x in h.rows(62) if x[3]=='183' and x[0]=='0')
    assert blob[5]==0 and blob[26:26+len(loot)]==loot

# Power, affinity, water, defense, slots, natural white and handicraft purple
tune={7:(300,10,50,25,0,70,20),1:(280,25,40,25,1,50,20),2:(290,20,46,25,0,40,30),
      9:(290,25,30,20,1,40,20),8:(300,0,44,25,2,60,20),14:(300,10,40,20,2,50,20),
      4:(330,20,0,30,0,0,0),10:(290,0,30,0,1,0,0)}
templates={7:240,1:186,2:240,9:224,8:240,14:233,4:240,10:240}
# Tree 27 is intentionally mapped to GU 193 (Iron Wall), as agreed.
trees={20:40,37:70,27:193,38:90,46:98,24:65,22:45,59:49,134:124}
base=root/'MHGU-acceptance/Frontier-1130-BBG1-All-02/mods'

def equipment():
    import copy,zlib
    j=functions(Path(__file__).with_name('build_jhen_gear.py'),{'format_desc','lang_map','build_weapon_json'})
    wrap=j['format_desc']
    w=functions(h.tools/'weapons4u.py',{'ammo_4u','bottles_4u'},{'AMMO_SLOT','AMMO_4U','COATING_4U'})
    exe=(orig/'exefs_v11/mem.bin').read_bytes()
    tables=[data(p) for p in base.glob('*/romfs/nativeNX/table/equipment/**/*.json')
            if p.parent.name!='dahren' and p.name!='dahren.json']
    def equips(a):return [e for t in tables if t.get('weapon')==a for e in t['equipments']]
    colors=next(x for(k,t),x in h.read(h.gu/'loc/arc/resident.arc').items()if k.endswith('equipBaseColorData'))
    variants={e['id']:e['levels'] for e in equips(None) if 6700<=e['id']<=6703 and 'levels' in e}
    pathcheck={k:(int(size),int(crc)) for k,alias,size,crc in source(9)}
    armors=[]
    for i,row in enumerate(gear):
        raw=(orig/row[-1]).read_bytes()
        assert pathcheck[row[-1]]==(len(raw),zlib.crc32(raw))
        name,desc,provided,eng=row[4:8]
        src,=[x for x in source(2 if i<8 else 1) if x[:2]==row[8:10]]
        assert src[2]==eng and src[-2]==row[-1]
        native=bytes.fromhex(src[-1])
        a=equip_path(i)
        assets=h.read(out/(a+'.arc'))
        archive=a.replace('/','\\')
        models=[p for p,t in assets if t==h.MOD]
        assert all((m,h.MRL)in assets for m in models)
        if i<8:
            kind=weapons[i]
            assert not any(e['id']==242 or e.get('model_id')==322 or '322' in str(e.get('model')) for e in equips(kind))
            templ,=[e for e in equips(kind) if e['id']==templates[kind]]
            attack,crit,water,defense,slots,white,purple=tune[kind]
            lv=dict(level=1,attack=attack,affinity=crit,defense=defense,slots=slots)
            extra=0
            if white:
                # Native level 10 uses 400 units, Handicraft +2 extends it to 450.
                lv.update(element_value=water,element_value2=0,sharpness_type=65,sharpness_level=10,
                          sharpness=[60,100,190,300,400-white,450-purple,450])
                if kind in (8,14):
                    extra=native[17]
                    assert extra==1
                if kind==9:
                    extra=native[17]%3
                    lv['element_value2']=native[17]//3
                    assert (extra,lv['element_value2'])==(0,4)
            elif kind==4:
                addr=w['AMMO_4U'][4]-0x100000+39*native[7]
                ammo,_=w['ammo_4u'](dict(ammo=exe[addr:addr+39],loadable=int.from_bytes(native[32:37],'little')))
                rounds=ammo.split()+['0']
                counts=[int(k.strip('()')) for k in rounds]
                enabled=[int(k.isdigit() and k!='0') for k in rounds]
                assert counts[3:6]==[3,2,6] and all(enabled[s] for s in (4,5,16))
                lv.update(deviation=0,reload_speed=3,recoil=5,special_shots=[4,5,17,0,0],
                          load_shell_count=counts,load_enable_shell=enabled)
                for prop in ('unique_shell','unique_have_shell_count','unique_shell_count'):
                    lv[prop]=templ['levels'][0][prop]
            else:
                bottles=list(w['bottles_4u'](int.from_bytes(native[32:36],'little')))
                bottles[1]=bottles[3]=1
                lv.update(element_value=water,arc_shot=2,charge_levels=3,charge_shots=[3,14,14,15],coatings=bottles)
            mats=recipe(src,11)
            assert len(mats)==4
            first,=[m for m in models if not m.endswith(('sld322','ya322'))]
            off=[m for m in models if m!=first]
            assert len(off)==int(kind in (1,9,14,10))
            args=dict(nn=kind,id=242,model_id=322,sort_id=242,rarity=9,price=int(src[9]),
                      element=2 if water else 0,element2=extra,name_eng=eng,name_chS=name,
                      desc_chS=desc,desc_eng=src[12],level=lv,pwl=templ['pwl'],sound_request=templ['sound_request'],
                      sound_material=templ['sound_material'],create_items=[x for x,y in mats],create_nums=[y for x,y in mats])
            t=j['build_weapon_json'](args,archive,first,off[0] if off else None)
            store('table/equipment/dahren/w%02d.json'%kind,t)
        else:
            sex='male' if row[2]=='男' else 'female'
            blade=row[3]=='剑士'
            group=(i-8)%4
            part=(i-8)//4
            assert group==2*int(not blade)+int(sex=='female')
            assert row[8]==['Head','Body','Arm','Waist','Leg'][part]
            assert not any(x['id']==6708+group for x in equips(None))
            primary,=models
            assert not any(primary in str(e.get('model')) for e in equips(None))
            pos=8+3*native[19]
            color=list(colors[pos:pos+3])
            # 4U sets the starting defense. Use the GU Dragonship upgrade
            # increments and armor spheres with the local materials.
            levels=copy.deepcopy(variants[6700+group])
            diff=int(src[7])-levels[0]['defense']
            for lv in levels:
                lv['defense']+=diff
                for mat in lv.get('upgrade_recipe',{}).get('materials',[]):
                    mat[0]={6120:6149,6121:6150,6122:6152}.get(mat[0],mat[0])
            recipe4=recipe(src,12)
            entry=dict(id=6708+group,part=part,sort_id=6708+group,rarity=int(src[6]),price=int(src[11]),
                       slots=int(src[8]),skills=[[trees[s],p]for s,p in ast.literal_eval(src[10])],
                       levels=levels,resistances=ast.literal_eval(src[9]),male_wearable=sex=='male',
                       female_wearable=sex=='female',blade_wearable=blade,gunner_wearable=not blade,
                       symbol_color=1,male_color=color,female_color=color,male_sound=[6,0,0],female_sound=[0,0,0],
                       name=j['lang_map'](name,eng),archive={sex:archive},model={sex:primary},
                       forge_recipe=dict(materials=recipe4,keys=[2,0,0,0]))
            if (primary,A.T_CTC) in assets:entry['chain']={sex:primary}
            if part==4:
                assert name in ('残阳【具足】','常磐【具足】','东云【具足】','八千代【具足】')
                desc='仿照破浪前行的沙海巨龙打造的极东胫甲与战靴。让穿戴者如同扎根大地一般稳固，拥有不被任何震动与风压动摇的铁壁下盘。'
            assert desc
            text=wrap(desc)
            entry['details']=j['lang_map'](text,src[13])
            if part:
                for field in ('sort_id','rarity','price','levels','resistances','male_wearable','female_wearable',
                              'blade_wearable','gunner_wearable','symbol_color','male_color','female_color','male_sound','female_sound'):
                    assert entry.pop(field)==armors[group][field],field
            armors.append(entry)
    for g in range(4):
        group=armors[g::4]
        assert len(group)==5 and sum(p for e in group for s,p in e['skills'] if s==193)==10
    store('table/equipment/armor/dahren.json',dict(equipments=sorted(armors,key=lambda x:(x['id'],x['part']))))

if __name__=='__main__':
    if '--models' in sys.argv:models()
    content()
    equipment()
