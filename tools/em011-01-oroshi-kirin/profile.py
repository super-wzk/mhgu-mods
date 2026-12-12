"""Build a fresh two-NRO profile from a launcher, GU dump and isolated seed."""
import argparse, json, re, shutil, subprocess
from pathlib import Path
from hooks import HERE, REPO, P, NAME, digest, emit
WORK = REPO.parent
NX = Path('romfs/nativeNX')
BASE = '0f44c0a79360ea3d912150a7b3a06829c887182c'
def read(f):
    return json.loads(f.read_text('utf-8-sig'))
def dump(f, obj):
    f.parent.mkdir(parents=True,exist_ok=True)
    f.write_text(json.dumps(obj,ensure_ascii=False,indent=2)+'\n','utf-8')
def git(*args):
    return subprocess.check_output(['git','-C',str(REPO),*args],text=True).strip()
def build(a):
    overlay=WORK/'overlay'/NX
    gear=overlay/'table/equipment'
    q=read(overlay/'table/quest/oroshi.json')[0]
    assert (q['quest_id'],q['required_species'],q['icons'])==(10011587,267,[6007])
    assert sum(len(read(f)['equipments']) for f in gear.rglob('*.json'))==16
    dual=read(gear/'weapon/oroshi/w11.json')['equipments'][0]['creates'][0]
    assert dual['items']==[6051,6050,6021,6018] and dual['nums']==[7,3,3,6]
    dep={x['id']:x for x in read(a.yama_items)['items'] if x['id'] in (6018,6021)} if a.yama_items and a.yama_items.is_file() else {}
    if len(dep)!=2:
        raise SystemExit('缺少浮岳龙 6018 / 6021。请用 --yama-items 指定浮岳龙素材清单，保留双剑原配方。')
    own={x['id'] for x in read(overlay/'table/item/oroshi.json')['items']}
    assert own=={6049,6050,6051}
    assert not git('status','--porcelain','-uall','--','crates/mhgu-sdk','plugins/mhgu-sdk-runtime')
    assert not git('diff','--name-only',BASE,'--','crates/mhgu-sdk','plugins/mhgu-sdk-runtime')
    seed=a.seed/'save_0'
    save=read(seed/'mhgu-sdk-0.json')
    materials=save['data']['custom_items']
    save['data']['custom_items']=[x for x in materials if x['item_id'] in own|dep.keys()]
    engine=a.engine
    game=a.game
    assert (game/'exefs/main').is_file() and (game/'romfs').is_dir()
    emit()
    out=a.out.resolve()
    out.mkdir(parents=True,exist_ok=False)
    for src in engine.iterdir():
        if src.is_file() and src.suffix.lower() in ('.exe','.dll','.otf','.list'):
            shutil.copy2(src,out/src.name)
    for launch in ['launch.cmd','launch.ps1']:
        shutil.copy2(HERE/launch,out/launch)
    for folder in ['cache','engine_modules','data','save/save_0']:
        (out/folder).mkdir(parents=True)
    for folder in ['exefs','romfs']:
        # Only the retail read-only input is linked. All mod and save files are copies.
        subprocess.run(['cmd.exe','/d','/c','mklink','/J',str(out/'data'/folder),str((game/folder).resolve())],check=True)
    cfg,count=re.subn(r'(?m)^SaveLocation\s*=.*$',lambda _: 'SaveLocation = '+(out/'save').as_posix(),
                     (engine/'mhgurecomp.ini').read_text('utf-8-sig'))
    assert count==1
    (out/'mhgurecomp.ini').write_text(cfg,encoding='utf-8')
    shutil.copy2(seed/'system',out/'save/save_0/system')
    dump(out/'save/save_0/mhgu-sdk-0.json',save)
    mods=out/'mods'
    order=['Forge Resources','0-mhgu-sdk','1-yama-recipe-items','2-'+HERE.name]
    shutil.copytree(engine/'mods'/order[0],mods/order[0])
    dump(mods/order[2]/NX/'table/item/yama-recipe.json',{'items':list(dep.values())})
    root=mods/order[3]/NX
    shutil.copytree(overlay,root)
    sdk=REPO/'plugins/mhgu-sdk-runtime/mhgu_sdk_runtime.nro'
    plugin=P/'em011_01_oroshi_kirin.nro'
    for src,dst in [(sdk,mods/order[1]/NX/'plugins/mhgu-sdk.nro'),(plugin,root/'plugins'/plugin.name)]:
        dst.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(src,dst)
    alt=[order[0],*order[2:],order[1]]
    for seq,path in [(order,mods/'load_order.txt'),(alt,out/'load_order.sdk-last.txt')]:
        path.write_text('\n'.join(seq)+'\n','ascii')
    hashes={f.relative_to(mods).as_posix():digest(f) for f in mods.rglob('*') if f.is_file() and f.name!='load_order.txt'}
    nros={k:v for k,v in hashes.items() if k.lower().endswith('.nro')}
    assert len(nros)==2 and set(nros.values())=={digest(plugin),digest(sdk)}
    files=read(WORK/'FILES.json')
    assert len(files['slots'])==51 and files['archive_sha256']==digest(root/'arc/enemy/em011_01.arc')
    for file in [WORK/'FILES.json',HERE/(NAME+'.csv'),HERE/(NAME+'-private.csv')]:
        shutil.copy2(file,out/file.name)
    dump(out/'test-manifest.json',dict(version=NAME,main=BASE,sdk_tree=git('rev-parse',BASE+':crates/mhgu-sdk'),
        runtime_tree=git('rev-parse',BASE+':plugins/mhgu-sdk-runtime'),mods=order,alternate_mods=alt,nros=nros,
        mod_files=hashes,recipe_dependencies=sorted(dep),hook_table=NAME+'.csv',private_table=NAME+'-private.csv'))
    print(out, 'NROs',len(nros),'files',len(hashes))
if __name__=='__main__':
    parser=argparse.ArgumentParser()
    for option in ('engine','game','seed','yama-items'):
        parser.add_argument('--'+option,type=Path,required=option!='yama-items')
    parser.add_argument('--out',type=Path,default=WORK/NAME)
    build(parser.parse_args())
