"""Assemble an isolated NEF test profile from a verified All-Main runtime."""
from pathlib import Path
import argparse,hashlib,shutil,subprocess,json,os,re,csv
repo=Path(__file__).resolve().parents[2]
lab=Path(os.environ.get('MHGU_PORT_LAB',repo.parents[1]))
run=repo.parent
p=repo/'plugins/em024-02-nef-garmat'
args=argparse.ArgumentParser()
args.add_argument('baseline',type=Path)
args.add_argument('version')
args.add_argument('--combo',action='store_true')
args.add_argument('--jhen',type=Path,help='Jhen-SDK-004 standalone profile for the full build')
opt=args.parse_args()
a=opt.baseline.resolve()
assert re.fullmatch(r'NEF-S\d+(?:-Combo|-Dire|-Full)?',opt.version)
dest=run/'runtime'/opt.version
name='12-em024-02-nef-garmat'
manifest=json.loads((a/'test-manifest.json').read_text('utf8'))
assert manifest['main']==subprocess.check_output(['git','-C',str(repo),'rev-parse','origin/main'],text=True).strip()
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
src=run/'overlay-S2/romfs/nativeNX'
nro='plugins/em024_02_nef_garmat.nro'
(src/'plugins').mkdir(exist_ok=True)
shutil.copyfile(p/Path(nro).name,src/nro)
mods=manifest['mods'] if opt.combo else ['Forge Resources','0-mhgu-sdk']
extra=[]
if opt.jhen:
    assert opt.combo and opt.version.endswith('-Full')
    j=opt.jhen.resolve()
    jm=json.loads((j/'test-manifest.json').read_text('utf-8-sig'))
    assert all(jm[k]==manifest[k] for k in ('main','sdk_sha256'))
    extra=[x for x in jm['mods'] if x not in mods]
    assert extra==['13-em013-06-jhen-mohran'] and jm['quests']==[10011498]
    own={k:v for k,v in jm['mod_files'].items() if k.split('/')[0]in extra}
    nros={k:v for k,v in own.items() if k.endswith('.nro')}
    assert list(nros.values())==['d103012d119cb5884935fb9f026ff0fb6e8f2af8a2b93d6fa4ce0d65adc4f2d4']
    assert all(sha(j/'mods'/key)==v for key,v in own.items())
    assert not set(jm['quests']).intersection(manifest['quests'])
    assert not {k.split('/',1)[1].lower()for k in own}.intersection(k.split('/',1)[1].lower()for k in manifest['mod_files'])
    manifest['quests']+=jm['quests']
else:assert not opt.version.endswith('-Full')
if not dest.exists():
    dest.mkdir(parents=True)
    for path in [*manifest['runtime'],'launch.cmd','forge_imgui.ini']:
        if path in manifest['runtime']:assert sha(a/path)==manifest['runtime'][path]
        shutil.copyfile(a/path,dest/path)
    for path in ['cheats','save']:
        shutil.copytree(a/path,dest/path)
    for path in ['cache','engine_modules','data','mods']:(dest/path).mkdir()
    for path in ['exefs','romfs']:
        target=(a/'data'/path).resolve()
        assert target.is_dir()
        subprocess.run(['powershell.exe','-NoProfile','-Command','New-Item -ItemType Junction -Path $env:NEF_LINK -Target $env:NEF_NATIVE | Out-Null'],env=dict(os.environ,NEF_LINK=str(dest/'data'/path),NEF_NATIVE=str(target)),check=True)
    for mod in mods:
        shutil.copytree(a/'mods'/mod,dest/'mods'/mod)
    ini=(a/'mhgurecomp.ini').read_text('utf8')
    (dest/'mhgurecomp.ini').write_text(re.sub(r'(?m)^SaveLocation\s*=.*','SaveLocation = '+(dest/'save').as_posix(),ini),encoding='utf8')
    side=dest/'save/save_0/mhgu-sdk-0.json'
    data=json.loads(side.read_text('utf8'))
    records=data['data']['custom_items']
    assert not any(6100<=it['item_id']<=6105 for it in records)
    free=(i for i in range(945,2300) if i not in {it['slot'] for it in records})
    records.extend(dict(slot=next(free),item_id=i,count=99) for i in range(6100,6106))
    if extra:
        jr=json.loads((j/'save/save_0/mhgu-sdk-0.json').read_text('utf-8-sig'))['data']['custom_items']
        assert len(jr)==12 and not {x['item_id']for x in records}.intersection(x['item_id']for x in jr)
        for x in jr:records.append(dict(x,slot=next(free)))
    side.write_text(json.dumps(data,ensure_ascii=False,separators=(',',':')),encoding='utf8')
assert not (dest/'save').is_junction()
shutil.copytree(run/'overlay-S2',dest/'mods'/name,dirs_exist_ok=True)
if extra:shutil.copytree(j/'mods'/extra[0],dest/'mods'/extra[0],dirs_exist_ok=True)
order=mods+[name]+extra
(dest/'mods/load_order.txt').write_text('\n'.join(order)+'\n',encoding='utf8')
manifest.update(name=opt.version,mods=order,quests=sorted((manifest['quests'] if opt.combo else [])+[10010295]))
manifest['mod_files']={k:v for k,v in manifest['mod_files'].items() if k.split('/')[0] in mods}
manifest['nros']={k:v for k,v in manifest['nros'].items() if k.split('/')[0] in mods}
if extra:
    manifest['nros'].update(nros)
    manifest['mod_files'].update(own)
for f in src.rglob('*'):
    if f.is_file():
        key=name+'/romfs/nativeNX/'+f.relative_to(src).as_posix()
        manifest['mod_files'][key]=sha(f)
        if f.suffix=='.nro':manifest['nros'][key]=sha(f)
manifest['save_seed_files']={f.relative_to(dest).as_posix():sha(f) for f in (dest/'save').rglob('*') if f.is_file()}
manifest['initial_materials']=len(json.loads((dest/'save/save_0/mhgu-sdk-0.json').read_text('utf8'))['data']['custom_items'])
manifest['hooks']='see hooks.csv'
loader=(a/'Launcher.ps1').read_text('utf-8-sig')
cnt=len(manifest['nros'])
if extra:
    loader=loader.replace('20 quests','23 quests').replace('21 quests','23 quests')
loader=loader.replace('20 NRO',f'{cnt} NRO').replace('-ne 20 ','-ne '+str(cnt)+' ').replace('20 quests',str(len(manifest['quests']))+' quests').replace('21 quests',str(len(manifest['quests']))+' quests')
(dest/'Launcher.ps1').write_text(loader,encoding='utf-8-sig')
(dest/'test-manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf8')
manifest.pop('mod_files')
(dest/'launch-manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf8')
# Include both the main SDK sites and the conditional entries from the installed reference.
hooks=list(csv.DictReader((a/'hooks.csv').open(encoding='utf-8-sig')))
if not opt.combo:hooks=[h for h in hooks if h['模块']=='mhgu-sdk']
for row in csv.DictReader((Path(__file__).with_name('hooks.csv')).open()):
    addr=int(row['rva'],16)
    assert not any(int(h['起始RVA'],16)<addr+8 and addr<int(h['起始RVA'],16)+int(h['字节数']) for h in hooks),hex(addr)
    hooks.append(dict(模块='nef',起始RVA=hex(addr),字节数=8,方式='ARM',处理函数=row['name'],依据='native_hooks.rs',备注=''))
if extra:
    jh=[h for h in csv.DictReader((j/'hooks.csv').open(encoding='utf-8-sig'))if 'jhen' in h['模块'].lower()]
    assert len(jh)==72
    for h in jh:
        addr=int(h['起始RVA'],16)
        assert not any(int(q['起始RVA'],16)<addr+int(h['字节数']) and addr<int(q['起始RVA'],16)+int(q['字节数'])for q in hooks),hex(addr)
        hooks.append(h)
with (dest/'hooks.csv').open('w',newline='',encoding='utf-8-sig') as fp:
    w=csv.DictWriter(fp,fieldnames=hooks[0].keys());w.writeheader();w.writerows(hooks)
entry=lab.parent/('启动冥晶龙旧砦迹主线测试-'+opt.version+'.cmd')
rel=dest.relative_to(lab.parent)
entry.write_text('@echo off\ncall "%~dp0'+str(rel)+'\\launch.cmd" %*\nexit /b %errorlevel%\n',encoding='ascii')
print(entry,'NRO',cnt,'Quest',len(manifest['quests']),'hooks',len(hooks))
