"""Build a fresh, self-contained test tree with an independent copy of the SDK test save."""
from pathlib import Path
import sys,re,shutil,json,hashlib,struct
repo=Path(__file__).resolve().parents[2]
work=repo.parent
lab=work.parent
sys.path.insert(0,str(lab/'molten-sdk-20261212'))
import assemble002 as kit
base=lab/'ceadeus-sdk-20261212/acceptance/Ceadeus-Water-Dev03'
mb=Path.home()/'MHGU-Moru-SDK-20261212/Moru-Test-001'
profile=work/'Oroshi-Test-001'
nx=Path('romfs/nativeNX')
pl='em011-01-oroshi-kirin'
oro='10-'+pl
moru='9-em072-02-morudomunto'
mt='8-molten-tigrex'
water='7-abyssal-water'
ids={3952:6049,3953:6050,3955:6051}
readj=kit.load
def U(b,i):return struct.unpack_from('<I',b,i)[0]
def save(name,j):kit.save(profile/name,j)
def seed(order):
    rowsfile=profile/'save/save_0/mhgu-sdk-0.json'
    j=readj(rowsfile);rows=j['data']['custom_items']
    ms=kit.ms;system=rowsfile.parent/'system';raw=bytearray(system.read_bytes())
    off=ms.CONTAINER+U(raw,ms.CONTAINER+ms.SLOT_PTR);box=off+ms.BOX
    get=lambda k:ms.getbits(raw,box,k*19,19)
    roots={k:profile/'mods'/k/nx for k in order}
    bymod={k:kit.items(root) for k,root in roots.items()}
    items=[i for row in bymod.values() for i in row]
    eq=[e for root in roots.values() for e in kit.gear(root)]
    quests=[i for root in roots.values() for i in kit.quests(root)]
    assert len(set(items))==len(items) and len(eq)==len(set(eq)) and len(set(quests))==len(quests)
    assert sorted(bymod[oro])==list(ids.values()) and len(list(kit.gear(roots[oro])))==16
    rows[:]=[x for x in rows if x['item_id'] in items]
    free=iter(i for i in range(857,ms.BOX_N) if not get(i) and i not in {r['slot']for r in rows})
    for item in sorted(set(items)-{e['item_id']for e in rows}):
        rows.append(dict(slot=next(free),item_id=item,count=99))
    assert len(rows)==len(items) and all(not get(e['slot']) for e in rows)
    req={n for k in [mt,moru,oro] for f in (roots[k]/'table/equipment').rglob('*.json') for n in kit.req(readj(f))}
    native=req-set(items)
    # 6049 is a quest reward, never an ingredient in G-only production.
    assert set(ids.values()) <= set(items) and {6050,6051,6018,6021} <= req
    assert 6049 not in req and all(0<i<ms.GU_ITEM_FIRST_ADDED for i in native)
    for i in sorted(native|{2}):
        stock=[k for k in range(ms.BOX_N) if get(k)&4095==i]
        k=max(stock,key=get) if stock else next(free)
        if get(k)>>12<99:ms.setbits(raw,box,k*19,19,i|(99<<12))
        ms.setbits(raw,off+ms.OBTAINED,i,1,1)
    system.write_bytes(raw);kit.save(rowsfile,j)
    print('IDs',len(quests),len(eq),len(rows),'materials')
    return {k:len(v)for k,v in bymod.items() if v}

def build():
    order=readj(mb/'test-manifest.json')['mods']
    order.insert(order.index(mt),water)
    order.append(oro)
    deps={k:mb/'mods'/k for k in order}
    deps[water]=base/'mods'/water
    deps[oro]=work/'overlay'
    # Use the Test-003 sky fix; the previous profile carries the Test-002 sky.
    deps[mt]=lab/'molten-sdk-20261212/overlay-003'
    for key,path in deps.items():
        assert path.is_dir(),path
    new={p.relative_to(deps[oro]/nx).as_posix().lower() for p in (deps[oro]/nx).rglob('*') if p.is_file()}
    for k,path in deps.items():
        if k!=oro:
            overlap={p.relative_to(path/nx).as_posix().lower() for p in (path/nx).rglob('*') if p.is_file()} & new
            assert not overlap,(k,overlap)
    profile.mkdir()
    for f in base.iterdir():
        if f.suffix in ('.exe','.dll','.otf','.list','.cmd','.ps1'):shutil.copy2(f,profile/f.name)
    for name in ('cache','engine_modules'):(profile/name).mkdir()
    kit.copy_game_data(base,profile)
    for name in ['save','cheats']:shutil.copytree(base/name,profile/name)
    for k,root in deps.items():shutil.copytree(root,profile/'mods'/k)
    builds=[('0-mhgu-sdk','mhgu-sdk-runtime','mhgu-sdk'),(mt,'molten-tigrex','molten_tigrex'),
            (water,'abyssal-water','abyssal_water'),(moru,moru[2:],'em072_02_morudomunto'),(oro,pl,pl.replace('-','_'))]
    for k,plug,name in builds:
        f=repo/'plugins'/plug/(plug.replace('-','_')+'.nro')
        dest=profile/'mods'/k/nx/'plugins'/(name+'.nro')
        dest.parent.mkdir(exist_ok=True,parents=True)
        shutil.copyfile(f,dest)
        assert list(dest.parent.glob('*.nro'))==[dest]
    cfg='mhgurecomp.ini'
    text,count=re.subn(r'(?m)^SaveLocation\s*=.*$','SaveLocation = '+(profile/'save').as_posix(),(base/cfg).read_text('utf8'))
    assert count==1
    (profile/cfg).write_text(text,'utf8')
    alt=[k for k in order if k!='0-mhgu-sdk']+['0-mhgu-sdk']
    for k,values in [('mods/load_order.txt',order),('load_order.sdk-last.txt',alt)]:
        (profile/k).write_text('\n'.join(values)+'\n','ascii')
    finish(order,deps)

def finish(order,deps):
    alt=[k for k in order if k!='0-mhgu-sdk']+['0-mhgu-sdk']
    counts=seed(order)
    files=kit.hashes(profile/'mods');files.pop('load_order.txt')
    nros={k:v for k,v in files.items() if k.endswith('.nro')}
    assert len(nros)==11 and len(set(nros.values()))==len(nros),list(nros)[:3]
    table=Path(__file__).with_name('Oroshi-Test-001.csv')
    shutil.copy2(table,profile/table.name)
    shutil.copy2(work/'FILES.json',profile/'FILES.json')
    save('test-manifest.json',dict(version='Oroshi-Test-001',mods=order,alternate_mods=alt,
        inputs={k:str(v)for k,v in deps.items()},sdk='b621210 + MSE1/MRT1/MPS1 + Dev03 handoff',nros=nros,mod_files=files,
        save_seed_files=kit.hashes(profile/'save'),materials=counts,hook_table=table.name))
    print('Installed',len(nros),'NROs',len(files),'files at',profile)
if __name__=='__main__':build()
