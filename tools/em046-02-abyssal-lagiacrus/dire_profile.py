"""Finish a fresh, isolated Dire test profile. Never seed a played save."""
import csv,hashlib,os,json,re,sys,struct,shutil,subprocess
from pathlib import Path
from elftools.elf.elffile import ELFFile
import dire_native as dn, hcm_profile as hp,ceadeus as ce
base,dest,lab,gu=[Path(os.environ[k]) for k in ('DIRE_BASE','DIRE_DEST','LAB','GU_MAIN')]
sys.path[:0]=[str(lab/'lucent/tools'),str(lab/'vendor/MHGU-Definitive-Edition-main/tools')]
import modsave as ms
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def load(f):return json.loads(f.read_text('utf-8-sig'))
def save(f,v):f.write_text(json.dumps(v,ensure_ascii=False,indent=2)+'\n','utf8')
def launcher():
    text=(base/'Launcher.ps1').read_text('utf-8-sig').replace('20 quests','21 quests')
    # Only the full standard-profile audit requires the original HP cheat.
    mandatory=",'cheats\\infinite-hp.txt'"
    assert text.count(mandatory)==1 and '$manifest.cheats' in text
    return text.replace(mandatory,'')
def main(update=False):
    assert base.resolve()!=dest.resolve()
    m=load(base/'test-manifest.json')
    subprocess.run(['git','diff','--quiet',m['main'],'--','crates','plugins/mhgu-sdk-runtime'],check=True,cwd=ce.REPO)
    mods=dest/'mods'
    order=mods/'load_order.txt'
    assert order.read_bytes()==(base/'mods/load_order.txt').read_bytes()
    plugin=ce.PLUGIN
    nro=next(plugin.glob('*.nro'))
    names=hp.symbols(plugin)
    data=nro.read_bytes()
    water,=[k for k in m['nros'] if k.endswith('/'+nro.name)]
    sdk,=[mods/k for k in m['nros'] if k.endswith('/mhgu-sdk.nro')]
    assert sha(sdk)==m['sdk_sha256']
    runtime=sdk.read_bytes()
    api=set(re.findall(rb'mhgu::[A-Za-z0-9]+',data))
    assert all(s in runtime for s in api)
    assert {b'mhgu::MonsterWorldAttack',b'mhgu::ControllerManagerV1',b'mhgu::MonsterBehaviorV1',b'mhgu::Species',b'mhgu::MonsterRewards',b'mhgu::Stage'}<=api
    assert len(m['nros'])==20
    assert all(sha(mods/k)==v for k,v in m['nros'].items() if k!=water)
    with next(plugin.glob('target/arm*/release/*.so')).open('rb') as stream:
        elf=ELFFile(stream)
        syms={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
        water_bytes=elf.get_section_by_name('.symtab').get_symbol_by_name('water_sites')[0]['st_size']
    im=gu.read_bytes()
    head,*hooks=list(csv.reader((base/'hooks.csv').open(encoding='utf-8-sig')))
    owners={int(r[1],16):r for r in hooks if r[0]==nro.name}
    assert len(owners)==168 and all(r[4] in names for r in owners.values())
    for i,(rva,fn) in enumerate(dn.shared.items()):
        assert struct.unpack_from('<II',data,syms['shared_sites']+12*i)==(rva,syms[fn])
        owners[rva][6]='炼黑龙 '+fn+' → '+owners[rva][4]+'，同一入口。'+owners[rva][6]
    for i,(rva,fn) in enumerate(dn.sites.items()):
        addr,a,b,ptr,mid=struct.unpack_from('<IIIII',data,syms['sites']+20*i)
        assert (addr,a,b,ptr,mid)==(rva,*struct.unpack_from('<II',im,rva),syms[fn],int(rva in dn.mid))
        hooks.append([nro.name,f'0x{addr:08X}',8,'中段' if mid else '函数',fn,'dire_native.py + dire_bind.inc',f'GU {a:08X} / {b:08X}'])
    # The shoreline hook is part of install_hunter_sites, outside dire_sites.
    offset=syms['water_sites']
    for addr,a,b,ptr in struct.iter_unpack('<4I',data[offset:offset+water_bytes]):
        assert (a,b)==struct.unpack_from('<II',im,addr)
        extra={
            0x2a84d8:('dire_land_site','厄海岸线，保留 R0、R1、S0，经 Forge 原函数返回'),
            0xbd2adc:('dire_queue_site','厄海一区水面透明排序，保留 8826FC 所有者'),
            0xb0ffc4:('dire_pattern_site','厄海水面纹理序列，原生 B0EA4C'),
        }
        if addr in extra:
            fn,note=extra[addr]
            assert ptr==syms[fn]
            if addr!=0xb0ffc4:
                off=ptr+(12 if addr==0x2a84d8 else 20)
                assert struct.unpack_from('<I',data,off)[0]==0xe58d0050
                assert struct.unpack_from('<I',data,off+12)[0]==0xe12fff1c
            hooks.append([nro.name,f'0x{addr:08X}',8,'函数',fn,'native/hunter_bridge.c',note])
        else:
            assert ptr==syms[owners[addr][4]]
    hooks.sort(key=lambda r:int(r[1],16))
    assert len(hooks)==762 and all(int(a[1],16)+int(a[2])<=int(b[1],16) for a,b in zip(hooks,hooks[1:]))
    if update:
        # Keep the existing user save, all quest content and the original seed hashes.
        old=load(dest/'test-manifest.json')
        quick=load(dest/'launch-manifest.json')
        assert quick=={k:v for k,v in old.items() if k!='mod_files'}
        assert old['main']==m['main'] and old['hooks'] in (759,760,len(hooks))
        old['hooks']=quick['hooks']=len(hooks)
        assert old['nros'][water]==old['mod_files'][water]==sha(mods/water)
        assert (mods/water).stat().st_nlink==1
        launch=launcher()
        with (dest/'hooks.csv').open('w',encoding='utf-8-sig',newline='') as f:csv.writer(f).writerows([head,*hooks])
        shutil.copyfile(nro,mods/water)
        fingerprint=sha(mods/water)
        assert fingerprint==sha(nro)
        old['nros'][water]=old['mod_files'][water]=quick['nros'][water]=fingerprint
        save(dest/'test-manifest.json',old)
        save(dest/'launch-manifest.json',quick)
        (dest/'Launcher.ps1').write_text(launch,'utf-8-sig')
        print('updated water',fingerprint,'hooks',len(hooks),'other NRO',len(m['nros'])-1)
        return
    raw=(dest/'save/save_0/system').read_bytes()
    (slot,start),=ms.slots(raw)
    assert slot==0 and ms.link_of(raw[start:start+ms.SLOT_SIZE]) is None
    rel='save_0/mhgu-sdk-0.json'
    out=dest/'save'/rel
    assert out.stat().st_nlink==1 and (mods/water).stat().st_nlink==1
    seed=load(base/'save'/rel)
    items=seed['data']['custom_items']
    used={i['slot'] for i in items}
    assert len(items)==len(used)==88
    free=iter(i for i in range(ms.BOX_N) if i not in used and not ms.getbits(raw,start+ms.BOX,i*19,19))
    for item_id in range(6052,6061):items.append(dict(slot=next(free),item_id=item_id,count=99))
    assert len({i['item_id'] for i in items})==97 and all(i['count']==99 for i in items)
    assert all(sha(dest/'save'/k)==v for k,v in m['save_seed_files'].items() if k!=rel)
    assert sha(out)==m['save_seed_files'][rel] or load(out)==seed
    save(out,seed)
    m['save_seed_files'][rel]=sha(out)
    shutil.copyfile(nro,mods/water)
    m['nros'][water]=sha(mods/water)
    assert m['nros'][water]==sha(nro)
    m.update(name=dest.name,hooks=len(hooks),initial_materials=len(items),quests=sorted(set(m['quests']+[10011584])))
    assert len(m['quests'])==21
    old=m.pop('mod_files')
    files={f.relative_to(mods).as_posix():sha(f) for f in mods.rglob('*') if f.is_file() and f!=order}
    assert old.keys()<=files.keys()
    changes=[k for k in old if files[k]!=old[k]]
    assert all(k.startswith('9-em046-02-abyssal-lagiacrus/') for k in changes)
    save(dest/'launch-manifest.json',m)
    with (dest/'hooks.csv').open('w',encoding='utf-8-sig',newline='') as f:csv.writer(f).writerows([head,*hooks])
    save(dest/'test-manifest.json',dict(m,mod_files=files))
    (dest/'Launcher.ps1').write_text(launcher(),'utf-8-sig')
    print('files',len(files),'changed',len(changes),'added',len(files)-len(old),'hooks',len(hooks),'materials',len(items),'slots',items[-9]['slot'],items[-1]['slot'],'water',sha(nro))
if __name__=='__main__':
    import argparse
    args=argparse.ArgumentParser()
    args.add_argument('--update-combat',action='store_true')
    main(args.parse_args().update_combat)
