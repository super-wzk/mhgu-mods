"""Only for cloning the isolated local acceptance package. Never write the seed."""
from package import *
from low_hp import install_low_hp
import _winapi
base=w.parents[1]/'MHGU-acceptance/Frontier-1130-BBG1-All-02'
out=base.parent/'Disufiroa-23602-Test-004'
mod='21-em107-disufiroa'
def sha(path):
    return sha256(path.read_bytes()).hexdigest()
def assemble():
    if not out.exists():
        out.mkdir()
        for name in ('mods','save','engine_modules','cheats'):
            shutil.copytree(base/name,out/name)
        for src in base.iterdir():
            if src.is_file() and src.suffix.lower() in ('.cmd','.ini','.exe','.dll','.otf','.csv'):
                shutil.copy2(src,out/src.name)
        (out/'data').mkdir()
        for name in ('exefs','romfs'):
            _winapi.CreateJunction(str(rom.parent/name),str(out/'data'/name))
        ini=(base/'mhgurecomp.ini').read_text(encoding='utf8')
        ini=re.sub('(?m)^SaveLocation *=.*$',lambda m:'SaveLocation = '+str(out/'save'),ini)
        (out/'mhgurecomp.ini').write_text(ini,encoding='utf8')
    assert not (out/'save').samefile(base/'save') and not (out/'mods').samefile(base/'mods')
    # Same installer and interval. Record the active StageUpdateV1 consumer.
    with (base/'hooks.csv').open(encoding='utf-8-sig') as src:
        hooks=list(csv.reader(src))
    site,=[r for r in hooks[1:] if r[0]=='mhgu-sdk' and int(r[1],0)==0x518c08]
    assert site[4]=='stage_unit_move'
    site[-1]='StageUpdateV1 条件安装，Test-004 由 21-em107-disufiroa 订阅 m72，先原调用再调区域回调'
    with (root/'hooks.csv').open(encoding='utf-8-sig') as stream:
        header,*entries=csv.reader(stream)
        assert header==hooks[0] and all(row[0]=='em107_disufiroa.nro' for row in entries)
        assert len(entries)==len({int(row[1],0) for row in entries})==28
        assert {'draw_heat','stage_color_fog','grade_init','hit_main','hit_alt'} <= {row[4] for row in entries}
        hooks.extend(entries)
    with (out/'hooks.csv').open('w',encoding='utf-8-sig',newline='') as stream:
        csv.writer(stream).writerows(hooks)
    mods=out/'mods'
    dest=mods/mod
    shutil.copytree(w/'overlay',dest,dirs_exist_ok=True)
    launch=(base/'Launcher.ps1').read_text(encoding='utf-8-sig')
    launch=launch.replace('$found.Count -ne 29','$found.Count -ne 30').replace(' -ne 22)', ' -ne 23)').replace('$order.Count -ne 22','$order.Count -ne 23').replace('$questIds.Count -ne 34','$questIds.Count -ne 35').replace('29 NRO, 34 quests','30 NRO, 35 quests')
    anchor='if ($q.quest_id -eq 11024084'
    assert anchor in launch
    launch=launch.replace(anchor,"""if ($q.quest_id -eq 11023602 -and ($mod -ne '21-em107-disufiroa' -or $q.required_species -ne 107 -or $q.required_map -ne 72 -or $q.star -ne 14 -or ($q.icons -join ',') -ne '10107')) {throw '炽冻龙任务依赖异常。'}
                """+anchor)
    (out/'Launcher.ps1').write_text(launch,encoding='utf-8-sig')
    m=json.loads((base/'test-manifest.json').read_bytes())
    assert 11023602 not in m['quests'] and mod not in m['mods']
    assert not any(any(token in k.lower() for token in ('/m72','11023602','em107_00','disufiroa')) for k in m['mod_files'])
    m['name']=out.name
    m['hooks']=f'hooks.csv ({len(hooks)-1} entries including conditional hooks)'
    # Old BBG1 clients carry a shared RGB scale. Let the unscaled
    # provider claim the vacant service once, directly after mhgu-sdk.
    m['mods'].insert(m['mods'].index('0-mhgu-sdk')+1,mod)
    m['quests']=sorted(m['quests']+[11023602])
    (mods/'load_order.txt').write_text('\n'.join(m['mods'])+'\n',encoding='utf8')
    files={x.relative_to(mods).as_posix():sha(x) for x in dest.rglob('*') if x.is_file()}
    m['nros'].update({k:v for k,v in files.items() if k.endswith('.nro')})
    m['quest_files'].update(files)
    m['mod_files'].update(files)
    m['mod_files']['load_order.txt']=sha(mods/'load_order.txt')
    m['save_seed_files']={k:sha(out/k) for k in m['save_seed_files']}
    for name in ('test','launch'):
        if name=='launch':del m['mod_files']
        (out/f'{name}-manifest.json').write_text(json.dumps(m,ensure_ascii=False,indent=2)+'\n',encoding='utf8')
    nx=mod+'/romfs/nativeNX/'
    raw=nx+'loc/quest/questData/questData_11023602.ext'
    qdl=nx+'loc/quest/questLink/questLink_11023602.qdl'
    index='全部怪物与任务.csv'
    with (base/index).open(encoding='utf-8-sig') as f: original=list(csv.reader(f))
    with (out/index).open('w',encoding='utf-8-sig',newline='') as f:
        writer=csv.writer(f);writer.writerows(original)
        writer.writerow([11023602,titles['chS'][0],'炽冻龙','hub',14,107,62,72,72,1,'独立测试',nx+'table/quest/disufiroa.json',raw,nx+'loc/arc/quest/q11023602.arc',files[raw],files[qdl]])
    install_low_hp(out,mod)
    print(out,len(files),len(m['nros']),len(m['quests']))
if __name__=='__main__':assemble()
