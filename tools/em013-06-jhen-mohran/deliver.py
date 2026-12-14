"""Create a new isolated test directory. Never replace an existing save."""
from assemble import *
import subprocess
version=sys.argv[1]
assert re.fullmatch(r'Jhen-SDK-\d{3}(-All)?',version)
full=version.endswith('-All')
seed=Path.home()/'MHGU-acceptance/All-Main-1212-02'
profile=seed.parent/version
baseline=lab/'nef-sdk-20261212/runtime/NEF-S2-Full'
mod='13-em013-06-jhen-mohran'
order=['Forge Resources','0-mhgu-sdk',mod]
def check_main(commit):
    subprocess.run(['git','merge-base','--is-ancestor',commit,'HEAD'],cwd=root,check=True)
    subprocess.run(['git','diff','--quiet',commit,'--','crates/mhgu-sdk','plugins/mhgu-sdk-runtime'],cwd=root,check=True)
source=json.loads((seed/'test-manifest.json').read_text('utf-8-sig'))
check_main(source['main'])
if full:
    source=json.loads((baseline/'test-manifest.json').read_text('utf-8-sig'))
    order=source['mods']
    assert order[-1]==mod and len(source['nros'])==22 and len(order)==15
    assert 10011498 in source['quests']
    check_main(source['main'])
profile.mkdir()
for f in seed.iterdir():
    if f.suffix in ('.exe','.dll','.otf','.list','.cmd'):shutil.copy2(f,profile/f.name)
for n in ('cache','engine_modules','data'):(profile/n).mkdir()
for n in ('romfs','exefs'):
    subprocess.run(['pwsh','-NoProfile','-Command',f"New-Item -ItemType Junction -Path '{profile/'data'/n}' -Target '{(seed/'data'/n).resolve()}' | Out-Null"],check=True)
for n in ['save','cheats',*['mods/'+name for name in order[:-1]]]:shutil.copytree((baseline if full else seed)/n,profile/n)
def write_json(path,obj):path.write_text(json.dumps(obj,ensure_ascii=False,indent=2),'utf8')
save=profile/'save/save_0/mhgu-sdk-0.json'
j=json.loads(save.read_text('utf-8-sig'));data=j['data'];items=data['custom_items']
if full:
    assert set(ids.values()) <= {it['item_id'] for it in items}
    for item in items:
        if item['item_id'] in ids.values():item['count']=99
else:
    data['custom_items']=[dict(slot=row['slot'],item_id=new,count=99) for row,new in zip(items,ids.values())]
    data['weapons']=[]
items=data['custom_items']
assert len(items)==len({it['slot'] for it in items})==len({it['item_id'] for it in items})==(115 if full else 12)
write_json(save,j)
dest=profile/'mods'/mod/'romfs/nativeNX'
shutil.copytree(out,dest)
(dest/'plugins').mkdir()
nro=plugin/'em013_06_jhen_mohran.nro'
shutil.copy2(nro,dest/'plugins'/nro.name)
cfg='mhgurecomp.ini'
s,count=re.subn(r'(?m)^SaveLocation\s*=.*$','SaveLocation = '+(profile/'save').as_posix(),(seed/cfg).read_text('utf8'))
assert count==1
(profile/cfg).write_text(s,'utf8')
(profile/'mods/load_order.txt').write_text('\n'.join(order)+'\n','ascii')
num=22 if full else 2
quests=sorted(source['quests']) if full else [10011498]
launch=(seed/'Launcher.ps1').read_text('utf-8-sig').replace('-ne 20',f'-ne {num}').replace('20 NRO',f'{num} NRO').replace('20 quests',f'{len(quests)} quest(s)')
launch=launch.replace('$env:MHGU_HOME = $base',"$env:JHEN_QUICK_SHOWDOWN = $null\n$env:JHEN_QUICK_BREATH = $null\n$env:MHGU_HOME = $base")
(profile/'Launcher.ps1').write_text(launch,'utf-8-sig')
def hashes(d):return {p.relative_to(d).as_posix():sha(p.read_bytes())for p in d.rglob('*')if p.is_file()}
files=hashes(profile/'mods')
nros={n:v for n,v in files.items()if n.endswith('.nro')}
assert len(nros)==num and source['sdk_sha256'] in nros.values()
if full:
    assert all(v.lower()==files[k].lower()for k,v in source['mod_files'].items()if k!='load_order.txt' and not k.startswith(mod+'/'))
manifest=dict(name=version,main=source['main'],sdk=source['sdk'],sdk_sha256=source['sdk_sha256'],mods=order,nros=nros,quests=quests,initial_materials=len(items),per_material=99,cheats=source['cheats'])
write_json(profile/'launch-manifest.json',manifest)
manifest.update(runtime={p.name:sha(p.read_bytes()) for p in profile.iterdir() if p.suffix in ('.exe','.dll','.otf','.ps1','.cmd')},mod_files=files)
write_json(profile/'test-manifest.json',manifest)
for n in ('FILES.csv','stage.csv'):shutil.copy2(work/n,profile/n)
hooks=list(csv.reader((baseline/'hooks.csv').read_text('utf-8-sig').splitlines()))
hooks=[h for h in hooks if h[0]!=nro.name]
if not full:hooks=[hooks[0]]+[a for a in hooks[1:] if a[0]=='mhgu-sdk']
c=(plugin/'native/JhenMohranRuntime.c').read_text('utf8')
source_rs=(plugin/'src/native_hooks.rs').read_text('utf8')
handlers={int(i):h for i,h in re.findall(r'\[(\d+)\]\s*=\s*(\w+),',c)}
handlers.update({87:'ballista_a',88:'ballista_b',89:'map_created',90:'binder_inventory'})
for i,x,a,b in re.findall(r'\(\s*(\d+),\s*(0x\w+),\s*(0x\w+),\s*(0x\w+),?\s*\)',source_rs):
    hooks.append([nro.name,'0x%08X'%int(x,16),8,'Forge',handlers[int(i)],'src/native_hooks.rs',f'{i} {a} {b}'])
assert sum(h[0]==nro.name for h in hooks)==73
hooks[1:]=sorted(hooks[1:],key=lambda h:int(h[1],16))
for a,b in zip(hooks[1:],hooks[2:]):
    assert int(a[1],16)+int(a[2])<=int(b[1],16),(a,b)
with (profile/'hooks.csv').open('w',encoding='utf-8-sig',newline='')as f:csv.writer(f).writerows(hooks)
entry=base/('峯山龙-'+version+'-正式讨伐.cmd')
with entry.open('x',encoding='ascii',newline='')as f:
    f.write('@echo off\r\nsetlocal\r\ncall "'+str(profile/'launch.cmd')+'" %*\r\nexit /b %ERRORLEVEL%\r\n')
print(entry, len(files), 'mod files')
