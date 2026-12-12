"""Build only the numbered sea plugin and the unmodified main runtime into a new home."""
import argparse, json, re, shutil, struct, subprocess, collections, sys
from pathlib import Path
from elftools.elf.elffile import ELFFile
import ceadeus as ce
from assemble import NATIVE, copy_game_data, hashes, sha256
from frontier_quest import members

ROOT=ce.REPO
MAIN="0f44c0a79360ea3d912150a7b3a06829c887182c"
SDK_HASH="17dffdb78fd6dcee1827e5d11d485dd9a504c8b8bad676c36f20ed7715856acc"
SDK=ROOT/'plugins/mhgu-sdk-runtime'
ORDER=['Forge Resources','0-mhgu-sdk','7-em046-02-abyssal-lagiacrus']
NRO='em046_02_abyssal_lagiacrus.nro'

def read(f):return json.loads(f.read_text('utf-8-sig'))
def write(f,d):f.write_text(json.dumps(d,ensure_ascii=False,indent=2)+'\n','utf8')
def symbols(mod):
    with next(mod.glob('target/arm*/release/*.so')).open('rb') as stream:
        elf=ELFFile(stream)
        raw=next(mod.glob('*.nro')).read_bytes()
        code=elf.get_section_by_name('.text')
        pos=code['sh_addr']
        assert pos==0 and raw[:16]==code.data()[:16] and raw[0x80:code['sh_size']]==code.data()[0x80:],mod
        return {s.name for s in elf.get_section_by_name('.symtab').iter_symbols() if s['st_shndx']!='SHN_UNDEF'}

def pair():
    subprocess.run(['git','merge-base','--is-ancestor',MAIN,'HEAD'],cwd=ROOT,check=True)
    subprocess.run(['git','diff','--exit-code','--quiet',MAIN,'--','crates/mhgu-sdk','plugins/mhgu-sdk-runtime'],cwd=ROOT,check=True)
    sdk=SDK/'mhgu_sdk_runtime.nro'
    nro=ce.PLUGIN/NRO
    assert sha256(sdk)==SDK_HASH
    data=nro.read_bytes()
    api=set(re.findall(rb'mhgu::[A-Za-z0-9]+',data))
    assert {b'mhgu::ControllerManagerV1',b'mhgu::Species',b'mhgu::Stage',b'mhgu::MonsterBehaviorV1',
            b'mhgu::ParticleObservers',b'mhgu::MonsterRewards',b'mhgu::MonsterWorldAttack'}<=api
    runtime=sdk.read_bytes()
    assert all(name in runtime for name in api)
    for old in (b'HunterActionHandoff',b'MonsterSharedEntries',b'QuestProgressV1',b'HAH1',b'HAS1',b'MSE1',b'QPG1'):
        assert old not in runtime and old not in data,old
    return sdk,nro,sorted(s.decode() for s in api)

def hooks(directory,out):
    sys.path.insert(0,str(directory))
    import check_hooks as ch
    from dataclasses import replace
    names=symbols(ce.PLUGIN)
    assert {'swim_enter','swim_matches','swim_keep','swim_resume','swim_exit','swim_update','swim_row',
            'swim_factor','shell16_tick_hook','mixed_area208_tick_hook','ce_bind_actor','ce_install'}<=names
    assert not names.intersection({'item_post_hook','ce_timeout_site','water_shared_entry','abyssal_handoff_begin'})
    # Reuse address annotations only after checking the linked handlers and the selected main sources.
    water=[]
    for s in ch.read_table(directory/'Sea-Dragons-MSE1-Dev05-water.csv'):
        if s.start==0x3a070c:continue
        assert s.handler in names,s
        water.append(replace(s,module=NRO,source=s.source.replace('Sea-Dragons-MSE1-Dev05/','').replace('Dev03/','')))
    water.append(ch.Site(NRO,0x3fbcb4,8,'函数','shell16_tick_hook','native/ce_bind.inc + WaterAbyssal.c',
        'water_outer[22] → shell16_tick_hook → mixed_area208_tick_hook → GU。不能与冰麒麟直挂版并装。'))
    source='\n'.join(f.read_text('utf8') for f in (SDK/'src').rglob('*.rs')).lower()
    constants={int(v.replace('_',''),16) for v in re.findall(r'0x[0-9a-f_]+',source)}
    direct={int(v.replace('_',''),16) for v in re.findall(r'forge::hook\(\s*offset\s*=\s*(0x[0-9a-f_]+)',source)}
    sdk=[replace(s,source=s.source.split(' + ')[0],note='') for s in ch.read_table(directory/'Sea-Dragons-MSE1-Dev05.csv')
         if s.module=='mhgu-sdk' and s.source!='shared_entries.rs']
    assert direct<={s.start for s in sdk}<=constants
    detours=[s for s in symbols(SDK) if s.endswith('8___detour')]
    assert all(any(r.handler+'8___detour' in s for r in sdk) for s in detours)
    assert (len(water),len(sdk))==(168,396)
    rows=water+sdk
    assert not list(ch.overlaps(rows))
    assert not {0x48c4f0,0x3a070c,0x3fbb30}.intersection(s.start for s in rows)
    if out:ch.write_table(out,rows)
    return len(water),len(sdk)

def patch_tuning(f,v):
    # Keep compressed payloads, audio and alignment byte-for-byte. Only the ARC key changes.
    raw=bytearray(f.read_bytes())
    old=ce.TUNE.replace('_00',f'_0{v}')
    hits=0
    for i,(key,kind,_,_,get) in enumerate(members(raw)):
        if key==old:
            assert kind==ce.TUNE_KIND
            ce.check_tune(get())
            pos=12+80*i
            raw[pos:pos+64]=ce.TUNE.encode().ljust(64,b'\0')
            hits+=1
    assert hits==1
    f.write_bytes(raw)

def audit(dest,gu,source):
    results={'abyssal':ce.water.audit_files_row(gu,dest/'arc/enemy/em046_02.arc')}
    slots=list(ce.files(gu,source/'arc/enemy/em058_04.arc'))
    assert (ce.PLUGIN/'src/ce_resources.rs').read_text('utf8').startswith(ce.gen_resources(slots))
    for v,_,name in ce.VARIANTS:
        carrier=f'arc/enemy/em058_0{v}.arc'
        raw=(dest/carrier).read_bytes()
        bank={(key,kind):get for key,kind,_,_,get in members(raw)}
        assert len(bank)==ce.water.u16(raw,6)
        assert (ce.TUNE.replace('_00',f'_0{v}'),ce.TUNE_KIND) not in bank
        report=[]
        for i,slot,key,kind in slots:
            if not key:
                report.append(dict(slot=i,origin='empty'))
                continue
            path=ce.rename(key,v)
            data=bank[path,kind]()
            assert data and len(path)<64
            if i==35:ce.check_tune(data)
            report.append(dict(slot=i,path=path,type=kind,carrier=carrier,
                         origin='override' if path!=key else 'inherited',sha256=ce.water.hashlib.sha256(data).hexdigest()))
        assert collections.Counter(r['origin'] for r in report)==dict(override=35,inherited=2,empty=14)
        results[name]=report
    assert all(len(v)==51 for v in results.values())
    assert (dest/'loc/arc/stage/map_com/m62.arc').is_file()
    assert all((dest/f'arc/stage/m62d/a0{i}.arc').is_file() for i in range(4))
    quests=[q for path in (dest/'table/quest').glob('*.json') for q in read(path)]
    assert len(quests)==3
    for qid,species,icon,area in [(10011582,558,6003,3),(10011583,1338,6005,3),(10011586,1082,6004,0)]:
        q=next(r for r in quests if r['quest_id']==qid)
        assert (q['required_species'],q['icons'],q['required_map'],q['player_start_area'])==(species,[icon],62,area)
        quest=(dest/f'loc/arc/quest/q{qid}.arc').read_bytes()
        rows=[(key,kind,get) for key,kind,_,_,get in members(quest)]
        ext=next(get() for _,kind,get in rows if kind==ce.water.EXT)
        assert ext==(dest/f'loc/quest/questData/questData_{qid}.ext').read_bytes()
        assert ce.water.u32(ext,12)==qid and ext[20]==62 and ext[31]==1 and ce.water.u16(ext,34)==1
        assert ce.water.u16(ext,32)==ce.water.u16(ext,100)==species
        if qid==10011586:
            messages=[get() for key,k,get in rows if k==ce.water.MESSAGE]
            assert any(b'Slay a Ceadeus' in v for v in messages)
            assert any('讨伐1头大海龙'.encode() in v for v in messages)
            assert not any(re.search(rb'repel|40%',v,re.I) or '击退'.encode() in v for v in messages)
    return results

def build(base,gu,source,ledger,output,lab=None):
    sdk,nro,api=pair()
    print('hook counts',hooks(ledger,None),flush=True)
    water=base/'mods'/ORDER[2]
    info=read(water/'assembly.json')
    cfg,count=re.subn(r'(?m)^SaveLocation\s*=.*$',f"SaveLocation = {(output/'save').as_posix()}",
                     (base/'mhgurecomp.ini').read_text('utf-8-sig'))
    assert count==1 and not any(f.is_symlink() or f.is_junction() for f in [base/'save',*(base/'save').rglob('*')])
    output.mkdir(parents=True,exist_ok=False)
    for f in base.iterdir():
        if f.is_file() and (f.suffix.lower() in ('.exe','.dll','.otf','.list') or f.name in ('launch.cmd','launch.ps1','FILES.json')):
            shutil.copy2(f,output/f.name)
    for name in ('cache','engine_modules'):(output/name).mkdir()
    copy_game_data(base,output)
    (output/'mhgurecomp.ini').write_text(cfg,'utf8')
    for name in ('save','cheats'):shutil.copytree(base/name,output/name)
    saved=hashes(output/'save')
    assert saved==hashes(base/'save')
    items=read(output/'save/save_0/mhgu-sdk-0.json')['data']['custom_items']
    assert all(any(it['item_id']==i and it['count']>0 for it in items) for i in range(6025,6043))
    mods=output/'mods'
    shutil.copytree(base/'mods'/ORDER[0],mods/ORDER[0])
    installed=mods/ORDER[1]/NATIVE/'plugins/mhgu-sdk.nro'
    installed.parent.mkdir(parents=True)
    shutil.copy2(sdk,installed)
    dest=mods/ORDER[2]/NATIVE
    shutil.copytree(water/NATIVE,dest,ignore=shutil.ignore_patterns('*.nro'))
    shutil.copy2(nro,dest/'plugins'/NRO)
    for v in (4,5):patch_tuning(dest/f'arc/enemy/em058_0{v}.arc',v)
    reports=audit(dest,gu,source)
    files=hashes(dest)
    assert {k for k,v in files.items() if info['files'].get(k)!=v}=={'plugins/'+NRO,'arc/enemy/em058_04.arc','arc/enemy/em058_05.arc'}
    # Dev05 already contains converted equipment, bypassing gear.equipment().
    gs=dest/'table/equipment/weapon/abyssal-water/w00.json'
    weapons=read(gs)
    blade,=weapons['equipments']
    ce.gear.greatsword_display(blade)
    write(gs,weapons)
    import abyssal_armor
    if lab is None:
        lab=next(p for p in source.parents if (p/'lucent/tools/arc3u.py').is_file())
    model=dest/(blade['archive']+'.arc')
    model.write_bytes(ce.gear.greatsword_materials(model,base/'data/romfs/nativeNX',lab))
    info['abyssal_armor']=abyssal_armor.build(dest,base/'data/romfs/nativeNX',lab)
    files=hashes(dest)
    info.update(files=files,sdk_sha256=sha256(installed),commit=MAIN,version=output.name,plugin=NRO,
                species_files_row=reports.pop('abyssal'),ceadeus_files=reports,services=api)
    write(dest.parent.parent/'assembly.json',info)
    manifest=hashes(mods)
    nros={k:v for k,v in manifest.items() if k.endswith('.nro')}
    assert len(nros)==2 and sorted(nros.values())==sorted([SDK_HASH,sha256(nro)])
    (mods/'load_order.txt').write_text('\n'.join(ORDER)+'\n','utf8')
    (output/'load_order.sdk-last.txt').write_text('\n'.join(ORDER[::-1])+'\n','utf8')
    hooks(ledger,output/'hooks.csv')
    write(output/'test-manifest.json',dict(version=output.name,mods=ORDER,alternate_mods=ORDER[::-1],commit=MAIN,
        sdk_sha256=SDK_HASH,nros=nros,mod_files=manifest,save_seed_files=saved,hook_table='hooks.csv',
        materials={ORDER[2]:18},services=api,ceadeus='single hunt'))
    print(output,len(files),'files, 153 slots, 3 quests, 18 materials',nros)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('base','gu','source','ledger','output'):parser.add_argument('--'+name,type=Path,required=True)
    parser.add_argument('--lab',type=Path,help='port-lab containing the Cafe and GU converters')
    build(**{k:v.resolve() if v else None for k,v in vars(parser.parse_args()).items()})
