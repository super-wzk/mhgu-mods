"""Local main-only pack. All release inputs must match the linked plugin and Test-002 content."""
from overlay_moru import *
import shutil,subprocess,hashlib
sys.path.insert(0,str(lab/'molten-sdk-20261212'))
sys.modules.pop('package',None)
import assemble002 as kit
tables=lab.parent/'项目文档/挂钩表'
sys.path.insert(0,str(tables))
from check_hooks import Site,read_table,write_table,overlaps
version='Moru-Main-001'
base=Path.home()/'MHGU-Moru-SDK-20261212/Moru-Test-002'
profile=work/version
delivery=repo.parent/'delivery-0f44c0a'
moru='9-'+plugin.name
nx=Path('romfs/nativeNX')
nro=plugin/'em072_02_morudomunto.nro'
sdk=repo/'plugins/mhgu-sdk-runtime/mhgu_sdk_runtime.nro'
def git(*args):
    return subprocess.check_output(['git','-C',str(repo),*args],text=True).strip()
def savecsv(f,rows):
    with f.open('w',encoding='utf-8-sig',newline='') as stream:csv.writer(stream).writerows(rows)
def emit_hooks():
    rust=(plugin/'src/native_hooks.rs').read_text()
    c=(plugin/'native/MorudomuntoRuntime.c').read_text()
    fn=re.findall(r'\bhook_\w+',c.split('static void (*const callbacks[])(Cpu*)={')[1].split('};')[0])
    code=nro.read_bytes()
    def array(pattern):
        rows=[tuple(int(x,0) for x in row) for row in re.findall(pattern,rust,re.M)]
        blob=b''.join(struct.pack('<I',v) for row in rows for v in row)
        assert rows and code.count(blob)==1
        return rows
    sites=array(r'^\s*\((\d+), (0x\w+), (0x\w+), (0x\w+)\),')
    private=array(r'^\s*\((\d+), (\d+), (0x\w+)\),')
    assert len(fn)==24 and sorted(x[0] for x in sites+private)==list(range(24))
    elf=(lab/'abyssal-water-sdk-20261211/mhgu-mods/mhgu/main.elf').read_bytes()
    gu=bytearray(0x2000000)
    for i in range(H(elf,44)):
        typ,off,v,_,size=struct.unpack_from('<5I',elf,U(elf,28)+i*H(elf,42))
        if typ==1:gu[v:v+size]=elf[off:off+size]
    sig=kit.sha256(nro)
    rows=[]
    for i,rva,a,b in sites:
        assert (a,b)==struct.unpack_from('<II',gu,rva)
        desc={4:'返回 6F638 前刷新部位',9:'MOV r2,0 后直接进 AFDA4',16:'仅黑冠龙 Shell00 命中时抑制天廻子弹体'}.get(i,'不匹配时调用原函数一次')
        rows.append(Site('moru',rva,8,'函数',fn[i],f'{plugin.name}/src/native_hooks.rs [{i}] {sig[:16]}',desc+f'。原指令 {a:#010x} {b:#010x}'))
    assert all(U(gu,0x17eb25c+4*k)==rva for i,k,rva in private)
    assert not {0x723d4,0x48c4f0,0x6ff74,0x4e60d4,0xb6d72c,0xc9d98,0x4efb98,0x4eff24}&{r.start for r in rows}
    # Conservative SDK union includes conditionally installed sites. Recheck against main.
    sdk_src=repo/'plugins/mhgu-sdk-runtime/src'
    blob=' '.join(f.read_text('utf8').lower().replace('_','')for f in sdk_src.rglob('*.rs'))
    official=[]
    for x in read_table(tables/'Moru-Test-002.csv'):
        if x.module!='mhgu-sdk' or x.handler=='shared_entries::enter':continue
        rel=x.source.split('src/')[-1]
        assert hex(x.start)[2:] in blob
        official.append(Site(x.module,x.start,x.size,x.kind,x.handler,'0f44c0a/src/'+rel,'官方 SDK 预留范围，含条件安装'))
    assert {int(a,16)for a in re.findall(r'forge::hook\(\s*offset\s*=\s*(0x[0-9a-f]+)',blob)} <= {x.start for x in official}
    assert len(official)==396 and not list(overlaps(official+rows))
    write_table(delivery/(version+'.csv'),rows)
    write_table(delivery/(version+'-sdk-union.csv'),official+rows)
    savecsv(delivery/(version+'-private.csv'),[['物种','私有槽','表内偏移','原函数RVA','处理函数','桥编号']]+[['0x0248',k,hex(4*k),hex(v),fn[i],i]for i,k,v in sorted(private,key=lambda x:x[1])])
    # Foreign plugin rows are for cross-checking only. Never install this roster.
    foreign=[v for v in read_table(tables/'All11-Frontier-MSE1-R1-007-candidate.csv') if v.module not in ('mhgu-sdk','moru','oroshi_kirin')]
    foreign+=read_table(tables/'Oroshi-Main-001.csv')
    checks=[]
    for m,count in sorted(collections.Counter(s.module for s in foreign).items()):
        hits=[(x,y)for x,y in overlaps([s for s in foreign if s.module==m]+rows) if 'moru' in (x.module,y.module)]
        checks.append([m,count,len(hits),','.join(hex(x.start)for x,_ in hits),'Oroshi-Main-001' if m=='oroshi_kirin' else 'All11 其他内容区间，仅供对照'])
    savecsv(delivery/'cross-check.csv',[['对照模块','登记区间数','与本插件重叠数','重叠位置','来源'],['mhgu-sdk',len(official),0,'','0f44c0a 预留并集']]+checks)
    print('GU, private, SDK reserved, external references, own collisions',len(sites),len(private),len(official),len(foreign),sum(r[2] for r in checks))
def main():
    # A plugin-only commit changes HEAD. Anchor the SDK to the official trees.
    commit='0f44c0a79360ea3d912150a7b3a06829c887182c'
    assert git('rev-parse','HEAD:crates/mhgu-sdk')=='ca90e183336c61e9a574a3958dc0cf970d3a8de9'
    assert git('rev-parse','HEAD:plugins/mhgu-sdk-runtime')=='f992316e21a75268b830901c20e4e30506e23e2a'
    assert not git('status','--porcelain','--','crates/mhgu-sdk','plugins/mhgu-sdk-runtime')
    assert not profile.exists() and not delivery.exists()
    assert all(not any(tag in x.read_bytes() for tag in (b'MRT1',b'MSE1',b'MPS1')) for x in (nro,sdk))
    reference=kit.hashes(base/'mods'/moru/nx)
    reference.pop('plugins/'+nro.name)
    assert len(reference)==29 and reference==kit.hashes(out)
    assert len(readj(work/'FILES.json'))==51
    assert sorted(kit.items(out))==list(ids.values()) and list(kit.quests(out))==[10011585]
    weapons=sorted(kit.gear(out))
    assert weapons==[(k,None,227) for k in [1,3,6,7,8,13]]
    for f in (out/'table/equipment').rglob('*.json'):
        obj=readj(f);w=obj['equipments'][0]
        assert w['model_id']==305 and (obj['weapon']!=13 or w['element2']==32)
    data=arc(out/'loc/arc/quest/q10011585.arc')
    ext=next(d for n,k,d in data if k==0x1bbfd18e)
    assert (U(ext,12),ext[20],H(ext,32),H(ext,100))==(10011585,20,584,584)
    assert any('忌讳之狂王'.encode() in d for n,k,d in data if k==0x242bb29a)
    delivery.mkdir()
    emit_hooks()
    root=delivery/moru/nx
    shutil.copytree(out,root)
    (root/'plugins').mkdir()
    shutil.copy2(nro,root/'plugins'/nro.name)
    hashes=kit.hashes(delivery/moru)
    savecsv(delivery/'resources.csv',[['相对路径','字节数','SHA256']]+[[n,(delivery/moru/n).stat().st_size,h]for n,h in sorted(hashes.items())])
    for f in [work/'FILES.json',plugin/'actions.csv',plugin/'README.md']:shutil.copy2(f,delivery/f.name)
    profile.mkdir()
    for f in base.iterdir():
        if f.suffix in ('.exe','.dll','.otf','.list','.cmd','.ps1'):shutil.copy2(f,profile/f.name)
    for n in ('cache','engine_modules'):(profile/n).mkdir()
    kit.copy_game_data(base,profile)
    for n in ('save','cheats','mods/Forge Resources'):shutil.copytree(base/n,profile/n)
    seed=profile/'save/save_0/mhgu-sdk-0.json'
    j=readj(seed);items=j['data']['custom_items']
    items[:]=[x for x in items if x['item_id'] in ids.values()]
    assert sorted(x['item_id'] for x in items)==list(ids.values()) and all(x['count']==99 for x in items)
    kit.save(seed,j)
    sdkroot=profile/'mods/0-mhgu-sdk'/nx/'plugins'
    sdkroot.mkdir(parents=True)
    shutil.copy2(sdk,sdkroot/'mhgu-sdk.nro')
    shutil.copytree(delivery/moru,profile/'mods'/moru)
    assert hashes==kit.hashes(profile/'mods'/moru)
    cfg='mhgurecomp.ini'
    text,count=re.subn(r'(?m)^SaveLocation\s*=.*$','SaveLocation = '+(profile/'save').as_posix(),(base/cfg).read_text('utf8'))
    assert count==1
    (profile/cfg).write_text(text,'utf8')
    order=['Forge Resources','0-mhgu-sdk',moru];alt=[order[0],moru,order[1]]
    for k,values in [('mods/load_order.txt',order),('load_order.sdk-last.txt',alt)]:
        (profile/k).write_text('\n'.join(values)+'\n','ascii')
    files=kit.hashes(profile/'mods');files.pop('load_order.txt')
    nros={k:v for k,v in files.items() if k.endswith('.nro')}
    assert len(nros)==2
    meta=dict(version=version,main=commit,sdk_tree=git('rev-parse','HEAD:crates/mhgu-sdk'),runtime_tree=git('rev-parse','HEAD:plugins/mhgu-sdk-runtime'),nros=nros,content=moru,species=584,quest=10011585,map=20,items=list(ids.values()),weapons=weapons,hook_table=version+'.csv',private_slots=version+'-private.csv')
    kit.save(delivery/'manifest.json',meta)
    kit.save(profile/'test-manifest.json',dict(**meta,mods=order,alternate_mods=alt,mod_files=files,save_seed_files=kit.hashes(profile/'save')))
    for f in delivery.iterdir():
        if f.is_file():shutil.copy2(f,profile/f.name)
    for n in (version+'.csv',version+'-private.csv'):
        target=tables/n
        assert not target.exists() or target.read_bytes()==(delivery/n).read_bytes()
        shutil.copy2(delivery/n,target)
    print('Installed',len(nros),'NROs',len(hashes),'content files at',profile)
if __name__=='__main__':main()
