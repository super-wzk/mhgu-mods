"""Create a private Recomp profile from explicit inputs. Never launch a game."""
import argparse
import hashlib
import json
import re
import shutil
import subprocess
from pathlib import Path

def digest(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()

def hashes(root):
    return {p.relative_to(root).as_posix():digest(p)for p in root.rglob('*')if p.is_file()}

OPTIONAL = {
    '1-frontier-weapons': {'dual_blades_extreme','great_sword_extreme','gunlance_extreme',
                           'long_sword_extreme','magnet_spike','switch_axe_extreme',
                           'sword_shield_extreme','tonfa'},
    '2-frontier-monsters': {'em057_11_howling_zinogre','em110_supremacy_doragyurosu'},
    '3-frontier-maps': {'frontier_maps'},
    '4-xr-weapons': {'accel_axe'},
}
LUCENT='em037_02_lucent_nargacuga'
MOON='5-em037-02-lucent-nargacuga'

def prepare(a):
    out=a.output.resolve();base=a.runtime.resolve();save=a.save.resolve()
    assert not out.exists(),'preserve existing profiles and their saves'
    original=hashes(save);assert 'save_0/system' in original
    assert all(not p.is_symlink() and not p.is_junction() for p in save.rglob('*'))
    seeds=json.loads(a.seed.read_text(encoding='utf8')) if a.seed else None
    if seeds:
        assert seeds['version']==1 and seeds['slot']==0
        assert {(e['item_id'],e['count'])for e in seeds['data']['custom_items']}=={(i,99)for i in range(6000,6006)}
    selected=[name for name in OPTIONAL if name in a.mods]
    if len(selected)!=len(a.mods) or (selected and not a.frontier):
        raise ValueError('Choose each mod once and supply its --frontier directory')
    frontier_hashes={name:hashes(a.frontier/name) for name in selected}
    manifest=json.loads((a.overlay/'assembly.json').read_text(encoding='utf8'))
    sdk_source=a.overlay/'sdk/romfs/nativeNX/plugins/mhgu-sdk.nro'
    expected={'mhgu-sdk':manifest['sdk_sha256'],LUCENT:manifest['plugin_sha256']}
    for name,files in frontier_hashes.items():
        nros={k:v for k,v in files.items() if k.lower().endswith('.nro')}
        names = OPTIONAL[name]
        if name == '2-frontier-monsters' and 'romfs/nativeNX/plugins/em111_voljang.nro' in nros:
            names = names | {'em111_voljang'}
        if set(nros) != {f'romfs/nativeNX/plugins/{n}.nro' for n in names}:
            raise ValueError(f'Unexpected official plugins in {name}')
        expected.update({Path(k).stem:v for k,v in nros.items()})
    assert digest(sdk_source)==expected['mhgu-sdk']
    out.mkdir(parents=True)
    for p in base.iterdir():
        if p.is_file() and p.suffix in ('.exe','.dll','.otf','.list') and 'updater' not in p.name:
            shutil.copy2(p,out/p.name)
    config=(base/'mhgurecomp.ini').read_text(encoding='utf-8-sig')
    config,n=re.subn(r'(?m)^SaveLocation\s*=.*$',lambda _: 'SaveLocation = '+(out/'save').as_posix(),config);assert n==1
    config=re.sub(r'(?m)^BackgroundInput\s*=.*$','BackgroundInput = Off',config)
    (out/'mhgurecomp.ini').write_text(config,encoding='utf8')
    shutil.copytree(save,out/'save')
    assert hashes(save)==original==hashes(out/'save')
    if seeds:
        path=out/'save/save_0/mhgu-sdk-0.json'
        if path.exists():
            previous=json.loads(path.read_text(encoding='utf8'))
            assert previous['version']==1 and previous['slot']==0
            entries=previous['data'].get('custom_items',[])
            previous['data']['custom_items']=[e for e in entries if e['item_id']not in range(6000,6006)]+seeds['data']['custom_items']
            seeds=previous
        path.write_text(json.dumps(seeds,ensure_ascii=False,separators=(',',':')),encoding='utf8')
    for name in ('data','cache','cheats','engine_modules','mods'):(out/name).mkdir()
    for name in ('exefs','romfs'):
        source=(base/'data'/name).resolve(strict=True);target=out/'data'/name
        # Only game data are junctions. Save and mod paths are private copies.
        q=lambda p:"'"+str(p).replace("'","''")+"'"
        subprocess.run(['powershell.exe','-NoProfile','-NonInteractive','-Command',
            f'New-Item -ItemType Junction -Path {q(target)} -Target {q(source)} | Out-Null'],check=True)
    shutil.copytree(base/'mods/Forge Resources',out/'mods/Forge Resources')
    for name in selected:shutil.copytree(a.frontier/name,out/'mods'/name)
    moon=out/'mods'/MOON
    shutil.copytree(a.overlay/'romfs',moon/'romfs')
    shutil.copy2(a.overlay/'assembly.json',moon/'assembly.json')
    sdk=out/'mods/0-mhgu-sdk/romfs/nativeNX/plugins/mhgu-sdk.nro'
    sdk.parent.mkdir(parents=True);shutil.copy2(sdk_source,sdk)
    order=['Forge Resources','0-mhgu-sdk',*selected,MOON]
    (out/'mods/load_order.txt').write_text('\n'.join(order)+'\n',encoding='utf8')
    nros=list((out/'mods').rglob('*.nro'))
    assert len(nros)==len(expected) and {p.stem:digest(p) for p in nros}==expected
    paths={}
    for mod in order:
        nx=out/'mods'/mod/'romfs/nativeNX'
        for p in nx.rglob('*'):
            if p.is_file():
                rel=p.relative_to(nx).as_posix().casefold();assert rel not in paths,(rel,paths.get(rel),mod)
                paths[rel]=mod
    for name in ('launch.ps1','launch.cmd'):shutil.copy2(Path(__file__).with_name(name),out/name)
    sidecar=out/'save/save_0/mhgu-sdk-0.json'
    items=json.loads(sidecar.read_text(encoding='utf8'))['data'].get('custom_items',[]) if sidecar.exists() else []
    counts={e['item_id']:e['count'] for e in items if e['item_id'] in range(6000,6006)}
    manifest=dict(status='DEVELOPMENT_ASSEMBLY_NOT_PLAYER_ACCEPTED',sdk_baseline=manifest['sdk_baseline'],
        nros=expected,frontier_package=str(a.frontier) if selected else None,
        frontier_input_files=frontier_hashes,mods=order,mod_files=hashes(out/'mods'),
        source_save=str(save),source_save_hashes=original,private_save=True,
        materials=counts,character_slot=0,game_started=False)
    (out/'test-manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2)+'\n',encoding='utf8')
    assert hashes(save)==original and all(hashes(a.frontier/n)==v for n,v in frontier_hashes.items())
    print(json.dumps(dict(runtime=str(out),mods=len(order),nros=len(nros),materials=counts,game_started=False)))

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for key in ('runtime','save','overlay','output'):p.add_argument('--'+key,type=Path,required=True)
    p.add_argument('--frontier',type=Path,help='official bundle containing the selected mods')
    p.add_argument('--mods',nargs='*',choices=OPTIONAL,default=[])
    p.add_argument('--seed',type=Path)
    prepare(p.parse_args())
