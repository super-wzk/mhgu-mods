"""Build the Dah'ren content from the local 4U v1.1 extract and the verified GU package."""
from pathlib import Path
import os,sys,hashlib,json,struct,csv,runpy,re,collections,zlib
import numpy as np
root=Path(os.environ['MHGU_ROOT']).resolve()
D=root/'项目文档/豪山龙-MH4U移植调查-20261214/工作窗口交接'
src=root/'豪山龙-MH4U/romfs'
lab=root/'port-lab/dahren-1215'
base=root/'MHGU-acceptance/Frontier-1559-All-WR06-AB-02-HallowedJhen'
ref=base/'mods/15-em013-06-jhen-mohran/romfs/nativeNX'
gu=root/'MHGU-apkvision/romfs/nativeNX'
tools=root/'port-lab/vendor/MHGU-Definitive-Edition-main/tools'
plugin=Path(__file__).resolve().parents[2]/'plugins/em013-06-jhen-mohran'
out=lab/'build/romfs/nativeNX'
sys.path.insert(0,str(tools))
os.environ['GU_ROMFS']=str(gu.parent)
import arcpack,emdata4u,mrl,mrl_build,mod4u2gu,mod,tex,efl4u2gu as eu,snd4u2gu as sd
from hashlib import sha256
from sandship_audio import area_audio_rows, monster_audio
from sandship_resources import CARRY_BANK, bind_spawn, carry_bank
mrl.PKG[0x22]=(str(gu/'system/app_shader/AppShaderPackage.mfx'),16,24)
mrl.PKG[0x20]=(str(src/'system/ltshader/LtShaderPackage.lfx'),32,44)
emdata4u.EM_DATA=str(src/'data/em_data.arc')
def rows(num):
    return list(csv.reader(next(D.glob(str(num)+'-*.csv')).open(encoding='utf-8-sig')))[1:]
def verify():
    versions=[(name,sha) for name,how,_,_,sha,*_ in rows(98) if how=='本机文件']
    assert len(versions)==7
    for name,sha in versions: assert sha256((tools/name).read_bytes()).hexdigest()==sha,name
    man=json.loads((base/'launch-manifest.json').read_text('utf-8-sig'))
    assert (base/'mods/load_order.txt').read_text('utf-8-sig').splitlines()==man['mods']
    for k,h in man['nros'].items():assert sha256((base/'mods'/k).read_bytes()).hexdigest()==h.lower()
    for x in (base/'mods').glob('*/romfs/nativeNX/table/*/**/*.json'):
        data=json.loads(x.read_text('utf-8-sig'))
        if x.parent.name=='quest':
            for q in data:
                assert q['quest_id']!=10011497 and q.get('required_map')!=58 and q.get('required_species')!=0x80d and 6068 not in q.get('icons',[]),x
        if x.parent.name=='item':
            for i in data.get('items',[]): assert i['id'] not in range(6140,6156),x
def read(p):
    return {(k,t):z for k,t,z in arcpack.read(p.read_bytes())[1]}
def write(p,z):
    p.parent.mkdir(parents=True,exist_ok=True)
    p.write_bytes(z)
def ordered_models(rows):
    import ast
    path=root/'port-lab/water-combat/tools/assemble_stage.py'
    node,=[x for x in ast.parse(path.read_text('utf-8-sig')).body
           if isinstance(x,ast.FunctionDef) and x.name=='ordered']
    scope=dict(TEX=TEX,MRL=MRL,MOD=MOD,SDL=0x4c0db839)
    exec(compile(ast.Module(body=[node],type_ignores=[]),str(path),'exec'),scope)
    ordered=scope['ordered'](rows)
    at={(k,t):i for i,(k,t,z) in enumerate(ordered)}
    for k,t,z in ordered:
        if t==MOD and (k,MRL) in at:
            assert at[k,MRL]<at[k,t],k
        if t==MRL:
            for kind,name in mrl.read(z)['textures']:
                if kind==TEX:
                    assert (name,kind) in at and at[name,kind]<at[k,t],(k,name)
    return ordered

def stage_dependencies(common,carrier):
    # Shared facilities keep their original material names and texture keys.
    # Copy the actual dependencies, never borrow a previous hunt's cache.
    for (k,t),z in list(common.items()):
        if t!=MRL:continue
        for kind,name in mrl.read(z)['textures']:
            if kind==TEX and (name,kind) not in common:
                common[name,kind]=carrier[name,kind]

def pack(path,data):
    p=out/path
    rows=[(k,t,z) for (k,t),z in data.items()]
    if any(t==MOD for _,t,_ in rows):
        # Same dependency order as the shared GU sandship assembler.
        # Keep questData/link ordering untouched outside model archives.
        rows=ordered_models(rows)
    if path == 'arc/enemy/em013_08.arc':
        rows = monster_audio(rows, 8)
    elif path in ('arc/stage/m58d/a01.arc', 'arc/stage/m58d/a02.arc'):
        rows = area_audio_rows(rows, 58, int(p.stem[-1]))
    write(p,arcpack.build(rows))
    assert read(p)==data
    print(path,len(data),sha256(p.read_bytes()).hexdigest())
MOD,MRL,TEX,LMT=0x58a15856,0x2749c8a8,0x241f5deb,0x76820d81
def sound(S,bank,call):
    def get(tag):
        z,=[v for (k,t),v in S.items() if t==sd.T4[tag]]
        return z
    p4=sd.req4_parse(get('REQ'))
    assert len(p4['strs'])==1 and all(e[21]==0 for e in p4['ents'])
    req,_=sd.req_build(p4,{},[bank],keep_volume=True)
    def wave(k):return bank.rsplit('\\',1)[0]+'\\wave\\'+k.split('\\')[-1]
    data={(call,sd.TG['CALL']):sd.call_build(get('CALL')),(bank,sd.TG['REQ']):req,
          (bank,sd.TG['BANK']):sd.bank_build(sd.bank_parse(get('BANK')),wave)}
    for (k,t),v in S.items():
        if t==sd.T4['WAVE']:data[wave(k),sd.TG['WAVE']]=sd.gu_wave(sd.madp_parse(v))
    assert len(data)==54 and len(sd.reqgu_parse(req)['ents'])==170
    return data
def sand_reverse():
    # Only import the strip helper. The 3U builder imports its own paths
    # and hardcodes a single 404-vertex group.
    import ast
    path=root/'port-lab/jhen-mohran/tools/jhen_vertex_alpha.py'
    node,=[x for x in ast.parse(path.read_text('utf-8-sig')).body
           if isinstance(x,ast.FunctionDef) and x.name=='_reversed_strip']
    scope={}
    exec(compile(ast.Module(body=[node],type_ignores=[]),str(path),'exec'),scope)
    return scope[node.name]

def sand_stream(source,result):
    # Same IASkinTBC4wt layout as jhen_vertex_alpha. 4U N.w is
    # signed-normalised. Pair each strip with its reverse under RSMesh,
    # so the fog pass never flips the back-facing normals into black.
    reverse=sand_reverse()
    old=mod.parse(source); gu=mod.parse(result)
    at=gu['offsets']['ib']; blob=bytearray(result); extra=bytearray()
    counts=collections.Counter(); ib=bytearray(gu['ib'])
    for i,m in enumerate(gu['mesh_list']):
        if gu['material_names'][m['material']]!='XfBA1__m01_sand':continue
        src=old['mesh_list'][i]; start=m['vertexStart']; n=m['numVertices']
        assert (src['fmt'],src['stride'],src['group'],src['numVertices'])==(0xf606f017,36,m['group'],n)
        assert m['fmt']==0x14d40022 and m['stride']==28 and m['indexValueOffset']==0
        base=src['streamOff']+36*src['vertexStart']
        alpha=np.frombuffer(old['vb'],'u1',36*n,base).reshape(n,36)[:,15].astype('u2')
        counts.update(map(int,alpha))
        stream=np.empty((n,32),'u1')
        stream[:,:28]=np.frombuffer(gu['vb'],'u1',28*n,m['streamOff']+28*start).reshape(n,28)
        stream[:,28:31]=127
        stream[:,31]=(alpha*255+63)//127
        ix=np.frombuffer(gu['ib'],'<u2',m['numIndices'],2*m['indexStart']).copy()
        mask=ix!=65535
        assert np.all((ix[mask]>=start)&(ix[mask]<start+n))
        ix[mask]-=start
        front=ix.tolist()
        both=front+[65535]+reverse(front)
        off=gu['offsets']['meshes']+i*48
        struct.pack_into('<2I',blob,off+24,len(ib)//2,len(both))
        ib.extend(np.array(both+[65535],'<u2').tobytes())
        blob[off+10]=32
        struct.pack_into('<3I',blob,off+12,0,gu['vbSize']+len(extra),0x77d87024)
        struct.pack_into('<2H',blob,off+40,0,n-1)
        extra.extend(stream.tobytes())
    assert counts=={0:190,106:6,127:67}
    struct.pack_into('<I',blob,24,gu['vbSize']+len(extra))
    struct.pack_into('<I',blob,16,len(ib)//2)
    struct.pack_into('<2I',blob,56,at+len(extra),at+len(extra)+len(ib))
    return bytes(blob[:at]+extra+ib+blob[gu['dataEnd']:])

# GU's rigid, textured scale has the same TBC layout. As in the
# Tidal Najarala conversion, use FDiffuse and a neutral byte for meshes
# lacking a colour channel. FDiffuseVertexColor with 255 clips to white.
ROCK_TEMPLATE='dh_rock_scale'
mrl_build.TEMPLATES[ROCK_TEMPLATE]=('/nativeNX/arc/enemy/em068_00.arc',r'effect\base\em068_00_001',0)

PILLAR_TEMPLATE='dh_pillar_nm'
mrl_build.TEMPLATES[PILLAR_TEMPLATE]=('/nativeNX/arc/enemy/em057_00.arc',r'enemy\em057\em057_00\mod\em057_00_tail',0)

def projectile_group(data,model,flight,group,*,keep_material=False):
    # The Test-008 carrier uses one mesh and group zero. Keep the full
    # source MOD for its own consumers, and rebase only this draw copy.
    body=data[model,MOD]; m=mod.parse(body)
    i,=[i for i,row in enumerate(m['mesh_list']) if row['group']==group]
    row=m['mesh_list'][i]
    stride=row['stride']
    assert (row['fmt'],stride) in ((0x207d603b,24),(mod4u2gu.RIGID_GU,28)) and row['envelopes']==1
    start=row['vertexStart']; count=row['numVertices']
    vb=m['vb'][start*stride:(start+count)*stride]
    pos=np.frombuffer(vb,'<f4').reshape(-1,stride//4)[:,:3]
    lo=pos.min(axis=0);hi=pos.max(axis=0)
    ib=np.frombuffer(m['ib'],'<u2',row['numIndices'],2*row['indexStart']).copy()
    valid=ib!=65535
    assert np.all((ib[valid]>=start)&(ib[valid]<start+count))
    ib[valid]-=start
    ib=ib.tobytes()+b'\xff\xff'
    sphere,=[p[1:] for p in m['group_list'] if p[0]==group]
    mi=row['material']; name=m['material_names'][mi]
    material=next(x for x in mrl.read(data[model,MRL])['mats'] if x['name']==mrl_build.name_hash(name))
    if keep_material:
        # The dust layers use their original alpha MRL, including the
        # atlas parameters. The mesh still looks up its material by name.
        data[flight,MRL]=data[model,MRL]
    else:
        albedo,=[index for slot,kind,index in material['params'] if slot=='tAlbedoMap']
        path=mrl.read(data[model,MRL])['textures'][albedo-1][1]
        assert (path,TEX) in data and 'BSSolid' in material['states']
        if stride==mod4u2gu.RIGID_STRIDE:
            assert m['material_names']==[name]
            data[flight,MRL]=data[model,MRL]
        else:
            data[flight,MRL]=mrl_build.build(eu.gu_rom(),[(name,ROCK_TEMPLATE,{'tAlbedoMap':1,'tSpecularMap':0},
                ['BSSolid','DSZTestWrite','RSMesh'])],[path])
    # Same header, layout and per-mesh envelopes as convert_effect_mod.
    offset=m['offsets']['materials']+128*mi
    mesh=bytearray(row['raw'])
    struct.pack_into('<I',mesh,4,row['lod']<<24)
    struct.pack_into('<II',mesh,12,0,0)
    struct.pack_into('<I',mesh,24,0)
    struct.pack_into('<HHH',mesh,38,0,0,count-1)
    env=m['envelopes_off']+144*sum(x['envelopes'] for x in m['mesh_list'][:i])
    meta=bytearray(body[:132])
    struct.pack_into('<HHIII',meta,8,1,1,count,len(ib)//2,0)
    struct.pack_into('<10I',meta,24,len(vb),0,1,0,132,164,292,484,484+len(vb),484+len(vb)+len(ib))
    struct.pack_into('<12f',meta,64,*sphere,*lo,0.,*hi,0.)
    struct.pack_into('<I',meta,128,1)
    data[flight,MOD]=bytes(meta)+struct.pack('<4I4f',0,0,0,0,*sphere)+body[offset:offset+128]+bytes(mesh)+body[env:env+144]+vb+ib+bytes(4)
    assert mod.parse(data[flight,MOD])['material_names']==[name]

def flight_renderer(data,model,flight):
    # 4U em046_005's type-5 generator selects model group 2 (A95CC4
    # in GU). Use its own geometry and material in an independent single
    # group resource. The original 15-group effects model stays intact.
    efl_kind=0x6d5ae854
    source=data[r'effect\efl\em\dh068\dh068_005',efl_kind]
    unit,=[o for o,size,kind in eu.efl_parse(source)['blocks'] if kind==(1,5)]
    assert source[unit+80:unit+144].split(b'\0')[0]==model.encode()
    group=(struct.unpack_from('<I',source,unit+256)[0]>>12)&15
    assert group==2
    projectile_group(data,model,flight,group)
    # Use the tested Shen model generator. Leave source 005 available
    # to all motion posts and retain the second (dust) layer in flight.
    shen=read(base/'mods/13-em019-02-shen-gaoren/romfs/nativeNX/arc/enemy/em019_02.arc')
    carrier=shen[r'effect\efl\shen\projectile_0',efl_kind]
    gen,=[o for o,size,kind in eu.efl_parse(carrier)['blocks'] if kind==(1,5)]
    # The SDK's unit_batch_renderer requires all generators in the
    # selected model unit to be type 5. Dust keeps its own source layer.
    pkt=bytearray(carrier)
    pkt[gen+80:gen+144]=flight.encode().ljust(64,b'\0')
    # Retain 4U tint, scale and angular parameters, only the isolated
    # model occupies slot 0. The SDK supplies its changing world pose.
    for a,b in ((72,80),(144,256)):pkt[gen+a:gen+b]=source[unit+a:unit+b]
    data[r'effect\efl\em\dh068\dh068_fly',efl_kind]=bytes(pkt)

def pillar_renderer(data,original):
    # EF6EE8 points at the separate 55/0 model. The 55/0 *EFL* is dust.
    # 6180300A has position, packed normal and UV at 0/12/16, like
    # 82917009, followed by tangent data, not vertex colour.
    key=r'effect\base\em\em046\em046_missle'
    dst=key.replace('em046','dh068')
    source=original[key,MOD]
    mesh=mod.parse(source)
    assert not mesh['bones'] and [(m['group'],m['fmt'],m['stride']) for m in mesh['mesh_list']]==[(100,0x6180300a,32),(0,0x6180300a,32)]
    # GU em057 tail has the native rigid TBN layout and normal sampler.
    data[dst,MOD]=mod4u2gu.convert(source,push=None,valpha=(),edges=False,vcolour=False,rebind=None)
    name,=mesh['material_names']
    mat=mrl.read(original[key,MRL])
    assert mat['mats'][0]['states'][:3]==['BSSolid','DSZTestWrite','RSMesh']
    tx=mat['textures'][0][1]
    assert tx.endswith('_05_BM')
    bm=tx.replace('em046','dh068')
    data[bm,TEX]=eu.convert_tex(original[tx,TEX])
    normal=mat['textures'][1][1]
    assert normal.endswith('_05_NM') and ('tNormalMap',3,2) in mat['mats'][0]['params']
    nm=normal.replace('em046','dh068')
    data[nm,TEX]=tex.encode_gu(tex.decode(original[normal,TEX]),'bc3')
    data[dst,MRL]=mrl_build.build(eu.gu_rom(),[(name,PILLAR_TEMPLATE,
        {'tAlbedoMap':1,'tNormalMap':2,'tSpecularMap':0},['BSSolid','DSZTestWrite','RSMesh'])],[bm,nm])
    carrier=read(base/'mods/13-em019-02-shen-gaoren/romfs/nativeNX/arc/enemy/em019_02.arc')
    pkt=bytearray(carrier[r'effect\efl\shen\projectile_0',0x6d5ae854])
    gen,=[o for o,size,kind in eu.efl_parse(pkt)['blocks'] if kind==(1,5)]
    assert ((struct.unpack_from('<I',pkt,gen+256)[0]>>12)&15)==0
    # 4U model 55/0 has group 100 first, then the full group 0.
    # Keep both on missle. Use just the full mesh in the projectile unit.
    view=r'effect\base\em\dh068\pl_dh068'
    projectile_group(data,dst,view,0)
    pkt[gen+80:gen+144]=view.encode().ljust(64,b'\0')
    # uShell020 owns scale and orientation. No Shen random scale or spin.
    struct.pack_into('<6f',pkt,gen+144,1,0,1,0,1,0)
    struct.pack_into('<6f',pkt,gen+208,0,0,0,0,0,0)
    data[r'effect\efl\em\dh068\dh068_pil',0x6d5ae854]=bytes(pkt)

def impact_renderer(data):
    # C62588 -> 10276B0 / 10278D8 subtype 2 -> EF6E80[6].
    # Retain the full 4U burst (six emitters and their controllers). Like
    # the flight rock, each GU A95CC4 type-5 draw gets its own group zero.
    # No edits to the shared models, atlas units or motion EFL.
    kind=0x6d5ae854
    key=r'effect\efl\em\dh068\dh068_006'
    pkt=bytearray(data[key,kind])
    groups=[]
    for o,size,k in eu.efl_parse(bytes(pkt))['blocks']:
        if k!=(1,5):continue
        model=pkt[o+80:o+144].split(b'\0')[0].decode()
        flags=struct.unpack_from('<I',pkt,o+256)[0]
        group=(flags>>12)&15
        dst=rf'effect\base\em\dh068\hit_dh068_{len(groups)}'
        projectile_group(data,model,dst,group,keep_material=len(groups)>=2)
        pkt[o+80:o+144]=dst.encode().ljust(64,b'\0')
        struct.pack_into('<I',pkt,o+256,flags & ~0xf000)
        groups.append(group)
    assert groups==[3,5,6,0]
    data[r'effect\efl\em\dh068\dh068_hit',kind]=bytes(pkt)

def dahren_shell_bank(data):
    # Bank::emit_tracked, list 1. 4U EF6E80[5,6] for uShell012/2 and
    # EF6EE8[0] via selectors 40/41 for uShell020. EFL 000 is not its model.
    # Give only the flight generator a private model name for SDK matching.
    model=r'effect\base\em\dh068\ef_dh068'
    flight=model.replace('ef_dh068','rk_dh068')
    flight_renderer(data,model,flight)
    impact_renderer(data)
    # 82B4F0 -> C0A9D4(28) -> 1B2FE4 -> FD0B94[28] = (0,2).
    # Common effect, not in the em046 motion set. Keep the original
    # three red generators and their shared atlas.
    effect=r'effect\efl\cm\cm000\cm000_002'
    mesh=r'effect\base\cm\cm000\cm000_001'
    common={}
    for name in ('core_common','core_quest'):
        common.update(read(src/f'eng/data/{name}.arc'))
    gm,gr,tx=eu.convert_model(mesh,common[mesh,MOD],common[mesh,MRL])
    private=mesh.replace('cm000','dc068')
    data[private,MOD]=gm
    data[private,MRL]=gr.replace(b'cm000',b'dc068')
    for key in tx:assert data[key.replace('cm000','dc068'),TEX]==eu.convert_tex(common[key,TEX])
    arrow=effect.replace('cm000','dc068')
    data[arrow,0x6d5ae854]=eu.convert_efl(common[effect,0x6d5ae854],soil=bytes((207,185,142,255)),intensity=False).replace(b'cm000',b'dc068')
    bank=[]
    # EF6E80 is an indirection table. 8, 10 and 24 are not filenames.
    for i in (5,6,0,7,10,12,33,40,41,17,1,2,3):
        efl=rf'effect\efl\em\dh068\dh068_{i:03d}'
        if i==17:efl=r'effect\efl\em\dh068\dh068_021' # EF6E80[17]
        if i==5:efl=r'effect\efl\em\dh068\dh068_fly'
        if i==6:efl=r'effect\efl\em\dh068\dh068_hit'
        if i==7:efl=r'effect\efl\em\dh068\dh068_005'
        if i in (40,41):efl=r'effect\efl\em\dh068\dh068_pil'
        assert (efl,0x6d5ae854) in data
        bank.append((efl,dict(id=i,joint=-1,pos=(0,0,0),rot=(0,0,0),
                     scl=(1.5,1,1.5) if i==41 else (1,1,1),world=i not in (1,17),k={5:0,7:1}.get(i,-1),colour=(255,255,255,255))))
    bank.append((arrow,dict(id=42,joint=-1,pos=(0,0,0),rot=(0,0,0),
                scl=(1.75,)*3,follow=True,k=-1,colour=(255,255,255,255))))
    data[r'effect\pel\dh068\rock',0x5a525c16]=eu.build_pel(bank,S=data,list2=(0,b''))
    image=(root/'豪山龙-MH4U/exefs_v11/mem.bin').read_bytes()
    # SDK hit group 0 (pillar) / 2 (volley), keep original index and shape.
    buf=bytearray(struct.pack('<4sIII',b'HTS\0',0x20131015,6,0))
    for i in range(6):buf.extend(struct.pack('<II',1,64+48*i))
    for i,table in enumerate((0x102c528,0x1028908,0x102890c,0x102b37c,0x102b380,0x1025b58)):
        p=struct.unpack_from('<I',image,table-0x100000)[0]-0x100000
        assert struct.unpack_from('<H',image,p)[0]==(255 if i==5 else 1001)
        if i!=1:assert struct.unpack_from('<f',image,p+12)[0]==(300,None,130,750,1200,600)[i]
        if i==5: # C59698 type 5 variant 9, HDS group 0 relocated to private slot 5
            row=0x1025bc8-0x100000+40*9
            assert image[row:row+40]==bytes.fromhex('00000a00000013001000000001')+bytes(15)+bytes([1])+bytes(11)
        elif i>=3: # 9A9624 uses HDS[5/6].group, not subobject ID.
            row=0x102b3d0-0x100000+40*(i+2)
            assert image[row:row+40]==bytes.fromhex('00006300780003000001003201')+bytes(12)+bytes([i,2,0,0,25])+bytes(10)
        buf.extend(image[p:p+48])
    data[r'dh068\shell\hitsize',0x5653c1b0]=bytes(buf)

def model(S,k,dst,data):
    m=S[k,MOD]
    result=mod4u2gu.convert(m,push=None,valpha=(),edges=False,vcolour=False,rebind=None)
    q=mrl.read(S[k,MRL])
    mats=[];paths=[]
    def slot(path):
        if path not in paths:paths.append(path)
        return paths.index(path)+1
    for name in mod.parse(m)['material_names']:
        mm,=[x for x in q['mats'] if x['name']==mrl_build.name_hash(name)]
        # Only w3..5 describe render states. em046 sand's animation
        # length w12=0xe8 also resolves as an RS token if masked to 12 bits.
        states=mm['states'][:3]
        assert [x[:2] for x in states]==['BS','DS','RS']
        slots={}
        for key,typ,idx in mm['params']:
            if key not in ('tAlbedoMap','tNormalMap','tExtendMap') or not idx:continue
            path=q['textures'][idx-1][1]
            new=path.replace('em046','dh068')
            img=tex.decode(S[path,TEX])
            data[new,TEX]=tex.encode_gu(img,'bc3')
            slots['tSphereMap' if key=='tExtendMap' else key]=slot(new)
            if key=='tAlbedoMap':
                spec=np.empty_like(img);spec[:,:,:3]=img[:,:,3:4];spec[:,:,3]=255
                data[new+'+A',TEX]=tex.encode_gu(spec,'bc3')
                slots['tSpecularMap']=slot(new+'+A')
        key='solid_sphere' if 'tSphereMap' in slots else 'solid' if 'BSSolid' in states else 'add'
        extra=dict(mtype=int(re.search(r'_m(\d+)_',name)[1]),bias=mm['words'][7]>>16&15)
        constants={}
        if name=='XfBAN__E0__m00_Alpha':
            # 4U uses the BM mask on all six of these surfaces. GU's
            # opaque body template ignores it. Use its normal-mapped
            # cutout counterpart with the source constants and depth bias.
            import mrl_anim as ma
            assert mm['words'][7]==0x859a8000 and 'tNormalMap' in slots
            key='tar'
            extra['alpha_ref']=(mm['words'][7]>>8)&255
            std,=[z for x,y,z in mm['params'] if x=='CBMaterialStd' and y==1]
            constants=ma.static_constants(mm['block'][std:])
        if name=='XfBA1__m01_sand':
            import mrl_anim as ma
            assert states==['BSBlendAlpha','DSZTestWrite','RSMeshCN']
            assert mm['words'][7]==0x88904000
            states[2]='RSMesh'
            # Retain blending and both tracks. GU's fog permutation has
            # alpha test enabled, so use w7's original reference byte.
            key='dh_sand_tbc'
            mrl_build.TEMPLATES[key]=('/nativeNX/arc/enemy/em071_05.arc',
                r'enemy\em071\em071_05\mod\em071_05',4)
            slots['tSphereMap']=slots['tAlbedoMap']
            extra.update(functions={'FDiffuse':'FDiffuse','FSpecular':'FSpecularMap',
                                     'FReflect':'FReflectSphereMap'},alpha_ref=(mm['words'][7]>>8)&255)
            constants={('CBMaterial','fDiffuseColor'):[1.,1.,1.],
                       ('CBMaterial','fReflectiveColor'):[0.,0.,0.],
                       ('$Globals','fPreLightScale'):[.5,.5,.5],
                       ('$Globals','fFresnelSchlick'):[1.],
                       ('$Globals','fSpecularColor'):[0.,0.,0.]}
            source=ma.material_anims(S[k,MRL])[1][mm['name']]
            assert [(x['frames'],x['flags']&3)for x in source]==[(30,3),(1,1)]
            entries=ma.gu_entries(source,mrl_build.cb_words(eu.gu_rom(),key))
            for old,new in zip(source,entries):
                new['flags']|=old['flags']&ma.FLAG_AUTOPLAY
            assert entries[0]['tracks'][0]['keys'][-1][1]==-1
            extra['anim']=ma.build(entries)
            result=sand_stream(m,result)
        mats.append((name,key,slots,states,constants,extra))
    data[dst,MRL]=mrl_build.build(eu.gu_rom(),mats,paths)
    data[dst,MOD]=result
    return mod.parse(result)
def enemy():
    fx=runpy.run_path(str(D/'豪山龙特效与转换复核.py'))['build_motion_fx'](alias=112,bake_intensity=False)
    S=fx['inputs']; raw=read(src/'data/em046.arc')
    assert len(fx['windows'])==146
    data=sound(raw,r'sound\se\em\em013_08\snd_em013_08',r'sound\call\em\em013_08')
    body=r'enemy\em013\em013_08\mod\em013_08'
    modelgu=model(S,r'enemy\em046\mod\em046',body,data)
    assert modelgu['bones']==42
    for row in list(csv.reader(next(D.parent.glob('05-*.csv')).open(encoding='utf-8-sig')))[1:]:
        for i in (3,5):
            if row[i]: assert modelgu['remap'][int(row[i])]==int(row[i+1])
    ed=emdata4u.load_4u('em046')
    for k,t,z in [('attackdata',0x70bb64ba,emdata4u.attackdata(ed['etd'])),('hitsize',0x5653c1b0,emdata4u.hitsize(ed['etd'],off2_gu=True))]:
        data['enemy\\hit_data\\em013_08_'+k,t]=z
    for name,num in [('body',8),('cam_body',9)]:
        data['enemy\\'+name+'_data\\em013_08_'+name.replace('_','')+'data',0x1ac7b52d]=emdata4u.bodydata(ed['emd'],num)
    def private(z):
        for orig,repl in [(b'em046',b'dh068'),(b'qe013',b'dq068'),(b'qe001',b'dq001'),(b'cm000',b'dc068')]:z=z.replace(orig,repl)
        return z
    def path(k):return private(k.encode()).decode()
    data[r'effect\pel\em\em013_08u',0x5a525c16]=private(fx['pel'])
    for t,count in [(0,57),(2,60),(3,61)]:
        lm=S['enemy\\em046\\mot\\em046_'+str(t),LMT]
        assert struct.unpack_from('<HH',lm,4)==(67,count)
        key=r'enemy\em013\em013_08\mot\em013_08_'+str(t)
        data[key,LMT]=lm
        data['effect\\psl\\'+key,0x254309c9]=fx['psl'][t]
    for k,z in fx['efl'].items():data[path(k),0x6d5ae854]=private(z)
    deps=set()
    for row in rows(96):
        for k,types in re.findall(r'([^\s\[]+)\[([0-9A-F,]+)\]',row[7]):
            for ty in types.split(','):deps.add((k,int(ty,16)))
    for k,t in sorted(deps):
        if t==MOD:
            if k.endswith('_missle'):model(S,k,path(k),data);continue
            options={}
            if k==r'effect\base\em\em046\ef_em046':
                # Includes group 2 (005) and the opaque debris in 006/012.
                options['solid_fill']=(127,127,127,255)
            gm,gr,tx=eu.convert_model(k,S[k,MOD],S[k,MRL],**options)
            data[path(k),MOD]=gm
            data[path(k),MRL]=private(gr)
            for key in tx:data[path(key),TEX]=eu.convert_tex(S[key,TEX])
        elif t==TEX:data[path(k),t]=eu.convert_tex(S[k,t])
        elif t==eu.T['EAN']:data[path(k),t]=eu.convert_ean(S[k,t])
    for k,t in deps:assert (path(k),t)in data,k
    for (k,t),z in data.items():
        if t==MRL:
            for ty,tx in mrl.read(z)['textures']:
                if ty==TEX: assert (tx,TEX) in data,tx
    pillar_renderer(data,raw)
    dahren_shell_bank(data)
    host(data,body,ed,modelgu)
    pack('arc/enemy/em013_08.arc',data)



def stage_environment(area,source):
    """Same day ship lighting layout as m66, with 4U m06 source tracks."""
    import sdl,stage4u2gu as st
    key=fr'stage\m66d\m66a0{area}d\sdl\m66a0{area}d-f'
    carrier=read(ref/f'arc/stage/m66d/a0{area}.arc')[key,0x4c0db839]
    # GU has no uCameraLight. Preserve its player, ambient, shadow and
    # camera light slots instead of feeding 4U class ids to the scheduler.
    assert not st.STAGE_LIGHTS
    if area in (1,2):
        # GU's m66 outdoor filters are authored as a unit. MH4U fog modes
        # 3/4 have distances 1800/9000, not linear GU mode 1. Do not copy
        # CTR exposure into GU's additional HDR bloom threshold either.
        g=sdl.parse(carrier);u=sdl.parse(source)
        go={n:tr for _,n,c,tr in sdl.objects(g)}
        uo={n:tr for _,n,c,tr in sdl.objects(u)}
        assert sdl.values(g,go['ColorFog']['mDistanceType'])==[1]
        assert sdl.values(u,uo['ColorFog']['mDistanceType'])==[area+2]
        # Retain the 4U sun/hemisphere directions and fog RGB. Alpha,
        # distance law, light gain, ambient, bloom and grading stay paired
        # with the GU day ship, including its actor-light callbacks.
        for dst,origin in [('EM01-InfiniteLight','base01-InfiniteLight'),
                           ('EM03-HemiSphereLight','base01-HemiSphereLight')]:
            a=uo[origin]['mDir'];b=go[dst]['mDir']
            assert sdl.KIND_4U_TO_GU[a['kind']]==b['kind']
            sdl.set_values(g,b,sdl.values(u,a),times=a['times'])
        a=uo['ColorFog']['mColor'];b=go['ColorFog']['mColor']
        alpha=sdl.values(g,b)[0][3]
        sdl.set_values(g,b,[(*rgb[:3],alpha) for rgb in sdl.values(u,a)],times=a['times'])
        return sdl.build(g)
    payload,mapped=st.port_filter(carrier,source)
    g=sdl.parse(payload);u=sdl.parse(source)
    gu={name:(kind,tr)for _,name,kind,tr in sdl.objects(g)}
    mh={name:(kind,tr)for _,name,kind,tr in sdl.objects(u)}
    st.stage_lights(g,gu,u,mh,mapped)
    def transfer(dst,src,tracks):
        for name in tracks:
            val=mh[src][1].get(name)
            target=gu[dst][1].get(name)
            if not val or not target or not val['nk']:continue
            if target['kind']!=sdl.KIND_4U_TO_GU[val['kind']]:continue
            sdl.set_values(g,target,sdl.values(u,val),times=val['times'])
    transfer('Jhen-3U-CameraLight','CameraLight-PL',('Draw','mColor','mBalance'))
    for name in ('BloomFilter','ColorCorrectFilter'):
        if name in mh and name in gu:
            assert mh[name][0]==gu[name][0]
            transfer(name,name,[k for k,e in mh[name][1].items() if e['kind'] in (6,7,8,9)])
    assert any(x.endswith('01-InfiniteLight.mColor')for x in mapped)
    assert any(x.endswith('03-HemiSphereLight.mRevColor')for x in mapped)
    assert 'ColorFog.mColor' in mapped
    return sdl.build(g)

def stage_visuals(area,dst,original):
    import sdl,stage4u2gu as st
    root=fr'stage\m58d\m58a0{area}d'
    main=root+fr'\m58a0{area}d'
    sched=root+fr'\sdl\m58a0{area}d'
    ty=0x4c0db839
    dst[sched+'-f',ty]=stage_environment(area,original[sched.replace('m58','m06')+'-f',ty])
    if area==0:
        # MH4U keeps the cabin inside its -a00 scheduler. GU expects the
        # interior in the main MOD/MRL pair (same binding as m66 and m67).
        room=main+'-a00'
        assert mod.parse(dst[room,MOD])['meshes']==55
        for kind in (MOD,MRL):
            dst[main,kind]=dst.pop((room,kind))
    for k,kind in list(dst):
        if kind!=ty or not re.search(r'-a\d\d$',k):continue
        doc=sdl.parse(dst[k,ty])
        if area==0 and k==sched+'-a00':
            objects=sdl.objects(doc)
            pivot=next(i for i,name,cl,tr in objects if name=='m58a00d-a00')
            # c00 was parented to the cabin at the origin. Its authored
            # camera volume and local placement now share the static hull.
            child=next(tr for _,name,cl,tr in objects if name=='m58a00d-c00')
            assert sdl.values(doc,child['mpParent'])==[pivot]
            sdl.set_values(doc,child['mpParent'],[0])
            assert sdl.remove_objects(doc,lambda c,name:name=='m58a00d-a00')==['m58a00d-a00']
            assert len(sdl.objects(doc))==4
        for _,name,cl,tr in sdl.objects(doc):
            if cl==st.USTAGESET and 'mCameraCheck'in tr and 'mDrawMode'in tr and sdl.values(doc,tr['mCameraCheck'])[0]:
                mode=tr['mDrawMode']
                sdl.set_values(doc,mode,[st.DRAWMODE_CAMCHECK.get(v,v)for v in sdl.values(doc,mode)])
        dst[k,ty]=sdl.build(doc)

def stage_reflectance(original,converted):
    """m06 exterior Std only. See water-combat convert_map_assets, r51,
    and build_stage_m06 for the GU FDiffuseVertexColorPLS expression."""
    std=mrl.cb_layout(0x20,'CBMaterialStd')
    gu=mrl.cb_layout(0x22,'$Globals')
    material=mrl.cb_layout(0x22,'CBMaterial')
    sources={m['name']:m for m in mrl.read(original)['mats']}
    out=bytearray(converted)
    for dst in mrl.read(converted)['mats']:
        if not any(n=='FDiffuse' and mrl.rec_name(0x22,val)=='FDiffuseVertexColorPLS'
                   for n,kind,val in dst['params']):continue
        srcmat=sources[dst['name']]
        base=next(v for n,kind,v in srcmat['params'] if n=='CBMaterialStd' and kind==1)
        def field(name,fmt='3f'):
            return struct.unpack_from('<'+fmt,srcmat['block'],base+4*std['fMaterialStd'+name][0])
        cb={n:dst['words'][13]+v for n,kind,v in dst['params'] if kind==1}
        def put(buffer,layout,name,rgb):
            off,_,width=layout[name]
            assert width==3
            struct.pack_into('<3f',out,cb[buffer]+off*4,*rgb)
        # In GU diffuse RGB is added AFTER multiplying the vertex shadow.
        # The source reflectance belongs on albedo. No shadow uses a unit
        # factor with no vertex term. Leave transparency and UV tracks alone.
        shadow=struct.unpack_from('<I',srcmat['block'],base+4*std['bMaterialStdVertexColorShadow'][0])[0]
        assert shadow in (0,1)
        put('CBMaterial',material,'fDiffuseColor',(float(1-shadow),)*3)
        put('$Globals',gu,'fAlbedoColor',[a*b for a,b in zip(field('AlbedoColor'),field('Diffuse'))])
        put('$Globals',gu,'fPreLightScale',field('PreLightScale') if shadow else (0.,)*3)
        assert field('Specular')==field('Emission')==(0.,)*3
        put('$Globals',gu,'fSpecularColor',field('Specular'))
        put('$Globals',gu,'fEmissionColor',field('Emission'))
    return bytes(out)

def deck_gong(z):
    # Both 4U SIS #5 (gong) and #6 (dragonator) use GU's type 5
    # switch. 2ED1C4 selects action 143 only from native point 11.
    # Preserve the source id, volume, and every other interaction.
    import sis
    info=sis.parse(z)
    rows=[p for p in info['sec'][0] if p[16]==6 and struct.unpack_from('<f',p)[0]==5.]
    assert len(rows)==1 and struct.unpack_from('<2f',rows[0],8)==(290.,550.)
    rows[0][16]=5
    return sis.write(info)

def deck_pickups(common,carrier):
    # GU 31A4F4 copies +1e to point+64 and passes +1f to 3191D8.
    # The 4U cannon's 12 00 is not GU's hand pickup 00 12.
    # Reuse m66's validated m26 interaction suffix, not its placement.
    import stage4u2gu as st
    donor=carrier[r'stage\m66d\m66d',st.T_IPS]
    n,(sec,_,_)=st.ips_sections(donor)
    tails={p[0]:p[30:] for p in st.ips_points(sec,n)[1]}
    assert {k:v[:3] for k,v in tails.items()}=={0:b'\x00\x11\x01',1:b'\x00\x12\x01'}
    for k,t in common:
        if t!=st.T_IPS:continue
        n,(a,b,c)=st.ips_sections(common[k,t])
        points=st.ips_points(a,n)
        assert n==3 and not points[0]
        for area in points[1:]:
            for i,p in enumerate(area):
                assert p[30:]==bytes([18 if p[0] else 0])+bytes(5)
                area[i]=p[:30]+tails[p[0]]
        common[k,t]=st.ips_build(n,(st.ips_pack_points(points),b,c))

def stage():
    import stage4u2gu as st,sdl,sbc
    deck=runpy.run_path(str(D/'生成动态甲板.py'))
    deck['run'].__globals__['here']=lab/'build'
    deck['run'](58)
    path=lab/'build/动态甲板候选/m58'
    st.GUU=str(lab/'build/mrl')
    for area in ['a01','a02']:
        for (k,t),z in read(gu/('arc/stage/m26d/'+area+'.arc')).items():
            if t in (MOD,MRL) and k.endswith('m26'+area+'d'):
                write(Path(st.GUU)/area/(k+'.%08x'%t),z)
    assert st.VCOL_FLOOR==0
    # The stock converter drops all-transparent meshes. Keep area 2 group 0,
    # including m00_99, with its source alpha. Restrict override to this build.
    from types import FunctionType
    convert=FunctionType(st.convert_models.__code__,dict(vars(st),hidden_4u=lambda col:False))
    srcs=[read(src/('loc/data/m06'+suffix+'.arc'))for suffix in ('','a00','a01','a02')]
    S={}
    for record in srcs:
        for key,val in record.items():
            if key[1] in (MOD,MRL,TEX):assert S.setdefault(key,val)==val,key
    def rename(k):return k.replace('m06','m58')
    def private(z):return z.replace(b'm06',b'm58')
    common={};shared={};regions=[{}, {}, {}]
    for (k,t),z in srcs[0].items():
        if t==0x51fc779f:common[rename(k),t]=sbc.convert_4u(z)
        elif t in (0x065375d5,0x52776ab1,0x25fd693f):
            if t==0x065375d5:
                import sis
                info=sis.parse(z)
                if k==r'stage\m06d\m06a00d\m06a00d-info':
                    # MH4U places two phase-specific doors at the same stairs.
                    # GU 50005C stops on the first overlap. 4FBAE0 casts the
                    # first float to an int; hunter slot 222 gates 1 on 0x4000.
                    # Keep one ordinary door, retargeted only on real arrival
                    # in area 2. Preserve 4U variant, volume and coordinates.
                    exits=info['sec'][1]
                    assert exits==[struct.pack('<4fBBHff',a,0,200,930,0,a,0,300,800)
                                   for a in (1,2)]
                    exits[0][:4]=bytes(4)
                    del exits[1]
                rows=info['sec'][2]
                # GU 4FC6B4 looks up (variant, source), including cart and camp.
                def arrival(src):
                    return bytearray(4)+z[8:20]+bytes((0,src))+z[22:24]
                assert all(row==arrival(row[17]) for row in rows)
                rows.extend(arrival(src) for src in (255,0,1,2) if all(row[17]!=src for row in rows))
                z=sis.write(info)
                if k.endswith((r'\m06a01d-info',r'\m06a02d-info')):z=deck_gong(z)
                assert len(rows)==4
            if t==0x25fd693f:
                # MH4U map 06 has precisely two item pools. Keep source offsets.
                z=bytearray(z)
                assert len(z)==68 and z[:4]==b'IPL\0'
                for off,old,new in ((54,780,1730),(62,783,2115)):
                    assert struct.unpack_from('<H',z,off)[0]==old
                    struct.pack_into('<H',z,off,new)
                z=bytes(z)
            common[rename(k),t]=z
            if t==0x25fd693f and k.endswith('m06d'): common[rename(k)+'_low',t]=z
    cache={}
    def putmodel(dst,k):
        if (rename(k),MOD) in shared:return
        if not mod.parse(S[k,MOD])['meshes']:
            assert k.endswith('m06a00d') and len(S[k,MOD])==132
            return  # bound by stage_visuals from the actual interior
        else:
            gm,mats=convert([(S[k,MOD],'')],drop_groups=(),solid_alpha=())
        assert np.isfinite(struct.unpack_from('<12f',gm,64)).all()
        assert mod.parse(gm)['meshes']==mod.parse(S[k,MOD])['meshes'],k
        gr,tx,report=st.build_mrl(mats,{0:S[k,MRL]})
        if k.startswith(('stage\\m06d\\m06a01d\\','stage\\m06d\\m06a02d\\')):
            gr=stage_reflectance(S[k,MRL],gr)
        for key in tx:
            if key not in cache:
                h=tex.parse(S[key,TEX])
                cache[key]=tex.encode_gu(tex.decode_3ds(h,0),'bc3' if h['fmt']==0x0c else 'bc1')
            dst[rename(key),TEX]=cache[key]
        dst[rename(k),MOD]=gm
        dst[rename(k),MRL]=private(gr)
    sdltype=0x4c0db839
    for row in csv.DictReader((path/'48-装配键.csv').open(encoding='utf-8-sig')):
        k=row['原键'];t=int(row['类型'],16);goal=row['GU键']
        if t==MOD:putmodel(shared,k)
        if t==sdltype:shared[goal,t]=(path/row['候选文件']).read_bytes()
        if t==0x51fc779f:assert common[goal,t]==(path/row['候选文件']).read_bytes()
    owner=next(z for (k,t),z in shared.items()if t==sdltype)
    refs=list(deck['refs'](sdl.parse(owner)))
    assert len(refs)==13 and all((k,t)in shared or (k,t)in common for _,_,t,k in refs)
    for i,dst in enumerate(regions):
        area_audio(srcs[i+1],dst,i)
        for (k,t),z in srcs[i+1].items():
            if t==MOD:putmodel(dst,k)
            if t==sdltype and not k.endswith('-s00'):
                dst[rename(k),t]=private(sdl.convert_4u(z))
        stage_visuals(i,dst,srcs[i+1])
    # GU stage descriptor and shared sandship facility dependencies.
    carrier=read(ref/'loc/arc/stage/map_com/m66.arc')
    for (k,t),z in carrier.items():
        if t in (0x6ff78212,0xc6d4399):
            common[k.replace('m66','m58'),t]=z
        elif k.startswith(('jhen\\facility\\','shell\\','arc\\shell\\','effect\\','sound\\se\\com\\','water\\')):
            common[k,t]=z
    for i,dst in enumerate(regions):
        for (k,t),z in read(ref/f'arc/stage/m66d/a0{i}.arc').items():
            if k.startswith(('jhen\\facility\\','water\\')): dst[k,t]=z
    putmodel(common,r'stage\m06d\m06-item\m06-item')
    for k,t in list(common):
        if 'm58-item' in k and t in (MOD,MRL):
            common[k.replace('m58-item','m58d-item'),t]=common.pop((k,t))
    # The SDK requests distinct projectile terrain keys even in the cabin.
    # As in m66, bind aliases to this map's actual floor and wall.
    for surface in ('g00','w00'):
        k=r'stage\m66d\m66a00d\collision\m66a00d-a-'+surface
        ty=0x51fc779f
        assert carrier[k,ty]==carrier[k+'-shell',ty]
        k=k.replace('m66','m58')
        common.setdefault((k+'-shell',ty),common[k,ty])
    deck_pickups(common,carrier)
    stage_dependencies(common,carrier)
    pack('arc/stage/m58d/m58d.arc',shared)
    common[CARRY_BANK] = carry_bank(gu)
    pack('loc/arc/stage/map_com/m58.arc',common)
    for i,dst in enumerate(regions):pack('arc/stage/m58d/a0%d.arc'%i,dst)
    crc=lambda k:zlib.crc32(k.encode())^0xffffffff
    with (plugin/'native/dahren_props.h').open('w')as f:
        assert sd.TG['REQ']==0x1bcc4966
        cabin=r'stage\m58d\m58a00d\m58a00d'
        light=r'stage\m58d\m58a00d\sdl\m58a00d-f'
        assert regions[0][cabin,MOD] and regions[0][cabin,MRL] and regions[0][light,sdltype]
        print('#define DAHREN_CABIN 0x%08xu'%crc(cabin),file=f)
        print('#define DAHREN_LIGHT 0x%08xu'%crc(light),file=f)
        print('#define DAHREN_A01_SOUND 0x%08xu'%crc(next(k for k,t in regions[1] if t==sd.TG['REQ'])),file=f)
        print('#define DAHREN_A02_SOUND 0x%08xu'%crc(next(k for k,t in regions[2] if t==sd.TG['REQ'])),file=f)
        # 4U 656B74 -> 6C2AC8, area offset via 6C40E0, extent via 6C5678.
        mem=(src.parent/'exefs_v11/mem.bin').read_bytes()
        offsets=[struct.unpack_from('<ii',mem,0xDEDC6C-0x100000+i*24) for i in range(3)]
        assert offsets==[(12700,400),(0,0),(0,0)]
        print('#define DAHREN_MAP_SPAN 30000.f',file=f)
        print('static const float dahren_map_offset[3][2] = {',file=f)
        for x,y in offsets:print('{%d.f,%d.f},'%(x,y),file=f)
        print('};',file=f)
        print('static const uint32_t dahren_props[3][5] = {',file=f)
        for i,dst in enumerate(regions):
            keys=[k for k,t in dst if t==sdltype and re.search(r'-a\d\d$',k)]
            print('{'+','.join('0x%08xu'%crc(k) for k in sorted(keys))+'},',file=f)
        print('};',file=f)


def stage_hud():
    """GU carrier 02: 61D4D4 creates both GUI objects before the first UI tick.
    The SDK redirects the ARC and the eng key, even in non-English locales.
    Keep the shared sandship layout and localized icon dependencies together.
    """
    import quest4u
    gui=0x22948394
    # Map 6 has no ordinary 5A5F14 zoom table. GU uses a 256 px square;
    # its dual-phase atlas and area panels must use the same 4U canvas.
    original=read(src/'eng/data/m06_map.arc')
    charts=[]
    for i in (1,2):
        rgba=tex.decode(original[fr'lyt\quest\m06\m06d_a0{i}_ID',TEX])
        assert rgba.shape==(128,128,4)
        charts.append(rgba.repeat(2,0).repeat(2,1))
    atlas=tex.encode_gu(np.concatenate(charts,axis=1),'rgba8',1)
    panels=[tex.encode_gu(im,'rgba8',1) for im in charts]
    def private(key):
        return (key.replace('m66','m58').replace('map66','map58')
                   .replace('66dn','58dn').replace('j66','j58'))
    emitted=[]
    for lang in quest4u.QLANGS:
        for area in (None,0,1,2):
            folder=f'{lang}/arc/stage/'
            if area is None:
                rel=folder+f'map_com/m66_{lang}.arc'
                leaf='map58dn'
            else:
                rel=folder+f'mapUI/m66d/a{area:02d}_ui_{lang}.arc'
                leaf=f'm58a{area:02d}dn'
            src_entries=read(ref/rel)
            art_key,=[k for k,ty in src_entries if ty==TEX and
                      k.endswith(('HD_map_66dn_BM_NOMIP' if area is None else
                                  f'HD_m66a{area:02d}dn_BM_NOMIP'))]
            src_entries[art_key,TEX]=atlas if area is None else panels[area==2]
            dst={}
            for (key,kind),data in src_entries.items():
                if kind==gui:
                    for token in re.findall(rb'[a-zA-Z]{3}\\GUI\\[a-zA-Z0-9_\\.\-]+',data):
                        data=data.replace(token,private(token.decode()).encode())
                dst[private(key),kind]=data
            assert len(dst)==len(src_entries)
            lookup='eng\\GUI\\01_quest\\map\\m58\\'+leaf
            assert (lookup,gui) in dst, (lang,lookup)
            for (key,kind),data in dst.items():
                if kind!=gui: continue
                for token in re.findall(rb'[a-zA-Z]{3}\\GUI\\[a-zA-Z0-9_\\.\-]+',data):
                    dep=token.decode()
                    if '\\map\\' in dep:
                        assert (dep,TEX if '99_texture' in dep else gui) in dst,(lang,key,dep)
            path=private(rel)
            pack(path,dst)
            emitted.append(path)
    assert len(set(emitted))==28
    return emitted

def scripts():
    scripts=json.loads((D/'em046-emc.json').read_text('utf-8-sig'))['scripts']
    assert len(scripts)==37
    tokens=[]; desc=[]; offsets=[]
    for key,records in scripts.items():
        g,k=map(int,key.split('/'))
        desc.append([g,k,len(tokens),len(records)])
        for off,op,*args in records:
            offsets.append(off)
            if op in (1,75) and len(args)==4:
                assert args[0]==0
                args=args[1:]
            assert len(args)<=3,(op,args)
            tokens.append([op,*args])
    assert len(tokens)==1781
    with (plugin/'native/dahren_tables.h').open('w')as f:
        def array(t,name,rows):
            print('static const',t,name,'={',file=f)
            for i in rows:print('{'+','.join(map(str,i))+'},',file=f)
            print('};',file=f)
        array('JhenEmcToken','dahren_tokens[]',tokens)
        array('JhenEmcScriptDesc','dahren_scripts[]',desc)
        mem=(src.parent/'exefs_v11/mem.bin').read_bytes()
        for off,axis in [(0xfe95cc,'31_x'),(0xfe95d4,'31_z'),(0xfe95ec,'33_x'),(0xfe95f4,'33_z'),(0xfe95fc,'34_x'),(0xfe9604,'34_z')]:
            count,ptr=struct.unpack_from('<II',mem,off-0x100000)
            points=[struct.unpack_from('<fi2f',mem,ptr-0x100000+i*16) for i in range(count)]
            assert all(a[1]<b[1] for a,b in zip(points,points[1:])) and points[-1][1]==900
            array('DhKey','dh'+axis+'[]',[[float(x).hex()+'f' for x in row] for row in points])
        for off,axis in [(0xfe9624,'y'),(0xfe9694,'x'),(0xfe9704,'z')]:
            points=[struct.unpack_from('<2f',mem,off-0x100000+i*8) for i in range(14)]
            assert points[-1]==(-1,0)
            array('float','dh_jump_'+axis+'[][2]',[[x.hex()+'f'for x in row] for row in points])
        assert struct.unpack_from('<3fHH',mem,0xe0cbb8-0x100000)==(0,180,180,32768,0)
        assert struct.unpack_from('<4H',mem,0xfe9614-0x100000)==(30,60,120,20)
        for region,count in [(1,67),(2,4)]:
            pos=[x[3:6] for x in rows(12) if int(x[0])==region]
            assert len(pos)==count
            array('float','dahren_a%d[][3]'%region,pos)
    write(lab/'build/emc-offsets.json',json.dumps(dict(descriptors=desc,byte_offsets=offsets)).encode())
def rewards():
    # G rank m01012 column 3. The two mining pools are distinct.
    assert next(x for x in rows(63) if x[0]=='m01012')[4:]==['1071','1079','1075','183']
    with (plugin/'native/dahren_loot.h').open('w')as f:
        for row,name in [(1071,'ore'),(1079,'fifth'),(1075,'mouth'),(183,'corpse')]:
            data=bytearray()
            for x in rows(62):
                if int(x[3])!=row or x[0]=='1':continue
                item=MATERIALS.get(int(x[8])) or int(x[10])
                data.extend(struct.pack('<BBH',int(x[6]),int(x[7]),item))
            assert sum(data[::4])==100
            data.extend(bytes([255,0,0,0]))
            print('static const uint8_t dahren_'+name+'_loot[] = {'+','.join(map(str,data))+'};',file=f)
def arm_damage_keys(tune,etd):
    # GU 57740 / 57068. DTT[8] keys immediately follow the 8 part rows.
    # 710F0 looks up these keys for 9D6F8 and 97DDC, not the donor IDs.
    parts,keys=struct.unpack_from('<II',etd,0x14)
    assert tune[8]==2 and tune[60:140]==etd[parts:parts+80]
    ids=etd[keys:keys+2]
    assert ids==bytes((tune[104],tune[114]))==bytes((126,127))
    # 834518 selects alternate rows. GU 57740 reads 80 bytes when header[18]==0.
    normal,broken=struct.unpack_from('<II',etd,0x1c)
    assert tune[18]==1 and tune[142:222]==etd[normal:normal+80]
    other=etd[broken:broken+80]
    assert len(other)==80 and [i for i in range(8) if
        tune[142+10*i:152+10*i]!=other[10*i:10*i+10]]==[2,6]
    return tune[:18]+bytes([0])+tune[19:140]+ids+tune[142:222]+other+tune[222:]

def host(data,body,ed,modelgu):
    g=(root/'port-lab/morudomunto/build/gu_main_flat.bin').read_bytes()
    assert sha256(g).hexdigest()=='24c208c395c65727b21b5fa91af8381396e70cf421b0fcfee0345d8743298110'
    u=lambda off:struct.unpack_from('<I',g,off)[0]
    files=u(u(0x1839618)+117*4)
    assert files==0x159e028
    catalog=0x152984+u(0x1529a0)
    native=read(gu/'arc/enemy/em013_00.arc')
    index={(zlib.crc32(k.encode())^0xffffffff,t):k for k,t in native}
    assert len(index)==len(native)
    assert index[struct.unpack_from('<II',g,catalog+8*u(files))]==body.replace('_08','_00')
    sdk=(plugin.parents[1]/'plugins/mhgu-sdk-runtime/src/species/custom.rs').read_text()
    types=[int(x,0)for x in re.findall('0x[0-9a-f]+|\\b0\\b',sdk.split('const TYPES: [u32; 51] = [')[1].split('];')[0])]
    assert len(types)==51
    import paths,shutil
    paths.GU_MAIN=str(root/'port-lab/morudomunto/build/gu_main_flat.bin')
    tmp=lab/'build/dt'
    (tmp/'dump').mkdir(parents=True,exist_ok=True)
    (tmp/'tools').mkdir(exist_ok=True)
    if not (tmp/'dump/gu_plt.json').exists():
        f=runpy.run_path(str(tools/'setup.py'))['s_gu_plt']
        f.__globals__['D']=str(tmp/'dump')
        f()
    shutil.copyfile(tools/'guemu.py',tmp/'tools/guemu.py')
    sys.path.insert(0,str(tmp/'tools'))
    import guemu,dt_convert as dt
    for kind,ty in dt.GU_TYPE.items():
        x=dt.convert(kind,dt.gu_file(eu.gu_rom(),'em013_00',kind),ed)
        if kind=='dttune':x=arm_damage_keys(x,ed['etd'])
        folder='dt_base' if kind=='dtbase' else 'dt_tune'
        data['enemy\\'+folder+'\\em013_08_'+kind,ty]=x
    assert struct.unpack_from('<I',data[r'enemy\dt_tune\em013_08_dttune',0x48e8ac29],56)[0]==16000
    donor=read(ref/'arc/enemy/em013_06.arc')
    hagity=0x33a84e14
    donor_table=donor[r'enemy\hagi\hagi_s4_em013_06',hagity]
    assert len(donor_table)==346
    corpse=next(x for x in rows(62) if x[3]=='183' and x[0]=='0')
    carve=bytes()
    for x in rows(62):
        if x[3]==corpse[3] and x[0]=='0':
            carve+=struct.pack('<BBH',int(x[6]),int(x[7]),MATERIALS[int(x[8])])
    assert sum(carve[::4])==100
    # GU 0xABA9C indexes the corpse through header[5]. No tail on this species.
    psb=bytearray(donor_table[:4]+b'\xff'*22)
    psb[4]=len(carve)//4+1
    psb[5]=0
    data[r'enemy\hagi\hagi_s4_em013_08',hagity]=bytes(psb)+carve+b'\xff\xff\0\0'*(80-len(carve)//4)
    # 5575C. The two corpse points are owned exclusively by the native DTP consumer.
    parts=bytearray(77)
    struct.pack_into('<4sI',parts,0,b'DTP\0',20160203)
    parts[10]=2
    for row in rows(61)[:2]:
        bone=modelgu['remap'][int(row[6])]
        assert bone<modelgu['bones']
        parts+=struct.pack('<BBHf4B',0,int(row[4]),0,float(row[5]),0,bone,0,0)
    data[r'enemy\dt_base\em013_08_dtbparts',0x1bbc291e]=bytes(parts)
    # Build the native initial group table and the runtime predicates together.
    ty=0x7cd0e77e
    original=native[body.replace('_08','_00'),ty]
    start,states=emdata4u.parse_xfs_states(original)
    rules=emdata4u.part_rows(ed['emd'])
    groups=sorted(set(m['group'] for m in modelgu['mesh_list']))
    assert max(groups)<128 and all(c in (0,1,7) for g,c,m,p,t in rules)
    states=[[(g,emdata4u.row_visible(rules,g,word=0))for g in groups]]+[[] for _ in states[1:]]
    payload,count=emdata4u.xfs_states(states)
    hdr=bytearray(original[:start]);struct.pack_into('<I',hdr,8,count)
    data[body,ty]=bytes(hdr)+payload
    assert emdata4u.parse_xfs_states(data[body,ty])[1]==states
    with (plugin/'native/dahren_groups.h').open('w')as f:
        print('static const uint8_t dh_groups[]={'+','.join(map(str,groups))+'};',file=f)
        print('static const struct {unsigned group,condition,mode,mask;} dh_rules[]={',file=f)
        for group,c,m,p,t in rules:
            if group in groups:print('{%d,%d,%d,%d},'%(group,c,m,p),file=f)
        print('};',file=f)
    over={0:'Model',3:'ModelProperties',4:'Motion0',6:'Motion2',7:'Motion3',12:'SoundCall',13:'SoundBank',17:'EffectUnique',18:'EffectMotion0',20:'EffectMotion2',21:'EffectMotion3',26:'Attack',28:'HitSize',30:'Body',31:'CameraBody',32:'BaseParameters',33:'Tuning',34:'Parts',50:'Carve4'}
    # Keep native companions (including empty and engine-only slots) by key.
    # Material/part/tuning construction is handled separately from FILES resolution.
    checks=[];regs=[]
    for i,key in enumerate(struct.unpack_from('<51I',g,files)):
        if key==0xffffffff:
            assert i not in over
            checks.append([i,'empty','','','']);continue
        crc,ty=struct.unpack_from('<II',g,catalog+8*key)
        orig=index[crc,ty]
        assert types[i]==ty
        if i in over:
            name=over[i]
            paths=[k for (k,t)in data if t==ty and 'em013_08' in k]
            if i==0:paths=[body]
            if i in [4,6,7,18,20,21]:paths=[k for k in paths if k.endswith('_'+name[-1])]
            if i==30:paths=[k for k in paths if '_bodydata' in k]
            if i==31:paths=[k for k in paths if '_cambodydata' in k]
            k,=paths
            regs.append('Resource{slot:ResourceSlot::'+name+',path:c"'+k.replace('\\','\\\\')+'"},')
        else:k=orig
        checks.append([i,over.get(i,'inherit'),hex(ty),k,orig])
    # Host archive supplies its native companion types, materials and dependencies.
    for key,z in native.items():data.setdefault(key,z)
    for i,name,t,k,_ in checks:
        if t:assert data[k,int(t,16)]
    with (lab/'build/files.csv').open('w',encoding='utf-8-sig',newline='')as f:
        wr=csv.writer(f);wr.writerow(['slot','binding','type','path','host']);wr.writerows(checks)
    write(plugin/'src/dahren_resources.rs',('pub static DAHREN_RESOURCES:&[Resource]=&[\n'+'\n'.join(regs)+'\n];\n').encode())

MATERIALS={651:6140,652:6141,653:6142,657:6143,658:6144,650:6145,655:6146,656:6147,654:6148,659:6125,
           1493:6149,1494:6150,1495:6151,1496:6152,1497:6124}

# Caravan Ticket G -> Wycademy Ticket G. Strong Armor Sphere -> King.
# 4U Conqueror's Seal / G -> GU Commendation G / XX.
COMMON_G={281:442,1636:331,1722:1794,1643:351,1720:1774,1721:1775,
          1450:1601,1539:1430,1609:1553}

def break_rewards():
    path=next((src.parent/'装备与任务').glob('07-*.csv'))
    rows7=list(csv.reader(path.read_text('utf-8-sig').splitlines()))[1:]
    lines=['// Generated from 4U em046 break groups, G column 3.']
    for group in range(4):
        got=[(int(z[6]),int(z[5]),(COMMON_G|MATERIALS)[int(z[3])])
             for z in rows7 if int(z[1])==group and z[2]=='3']
        assert sum(a for a,b,c in got)==100
        lines.append('pub(super) static G%d: &[super::Entry] = &['%group)
        lines.extend('    super::Entry { chance: %d, count: %d, item: %d },'%q for q in got)
        lines.append('];')
    (plugin/'src/dahren_rewards.rs').write_text(chr(10).join(lines)+chr(10),encoding='utf8')

def item_lines(text,width=19):
    return (chr(13)+chr(10)).join(text[n:n+width] for n in range(0,len(text),width))

def quest():
    import quest4u as q,items4u as items,ui_icons
    items.EXE=str(src.parent/'exefs_v11/mem.bin')
    exe=Path(items.EXE).read_bytes()
    body=next(z for(k,t),z in read(src/'loc/data/quest01.arc').items()if k.endswith('\\m10707'))
    u=lambda i:struct.unpack_from('<I',body,i)[0]
    assert body[0xc4]==6 and u(0xb4)==35
    spawn=u(u(0x28))
    assert u(spawn)==46 and body[spawn+9]==1
    pos=struct.unpack_from('<3f',body,spawn+16)
    angle=struct.unpack_from('<H',body,spawn+32)[0]*360./65536
    assert pos==(3600.,0.,6000.) and angle==180.
    stats=q.stats_4u(body,eu.gu_rom())
    assert stats==(37,75,73)
    common=read(src/'eng/data/core_common.arc')
    def lookup(b):return next(x for(k,t),x in common.items()if b in k)
    names=items.lmd(lookup('itemName_eng'))
    icon=struct.unpack_from('<H',body,0xe8)[0]
    assert icon==47
    tile=ui_icons.icon_4u(tex.decode(lookup('cmn_micon_BM_MQ_NOMIP')),icon)
    write(out/'GUI/jhen/species/em013_08.tex',tex.encode_gu(tile.repeat(4,0).repeat(4,1),'rgba8',1))
    guids=collections.defaultdict(list)
    gn=next(x for(k,t),x in read(gu/'eng/arc/resident_eng.arc').items() if 'itemData_eng' in k)[49:].split(b'\0')[:-1:2]
    for i,x in enumerate(gn):guids[x.decode()].append(i)
    assert gn[1731]==b'One-shot Binder'
    guids['Ballista Binder']=[1731]
    def missing(line):raise ValueError(line)
    supp,delivery=q.supp_4u(body,names,guids,log=missing)
    # Keep the m10707 ship script, stats, supplies and slay-only GU objective.
    reward=next(z for(k,t),z in read(src/'loc/data/quest00.arc').items()if k.endswith('\\m01012'))
    assert struct.unpack_from('<I',reward,0xb4)[0]==35
    def rem(key):
        groups=[]
        for off in range(struct.unpack_from('<I',reward,key)[0],len(reward),8):
            if reward[off:off+2]==b'\xff\xff':break
            cond,ptr=struct.unpack_from('<II',reward,off)
            assert cond in (0x8000,4)
            rows=[]
            while reward[ptr:ptr+2]!=b'\xff\xff':
                chance,item,count=struct.unpack_from('<HHH',reward,ptr)
                mapped=(MATERIALS|COMMON_G).get(item) or guids[names[item]][0]
                rows.append(struct.pack('<HBB',mapped,count,chance))
                ptr+=6
            assert sum(v[3]for v in rows)==100
            groups.append((1 if cond==0x8000 else cond,rows))
        data=struct.pack('<fI',1.,1)+b''.join(bytes((c,len(g)))for c,g in groups).ljust(16,b'\0')
        data+=b''.join(b''.join(g)+b'\0\0\0\xff' for c,g in groups)
        assert len(data)<=184
        return data.ljust(184,b'\0')
    # The native H/L quest container carries the ship and rescue assets, never the old stat rows.
    Q=10011497
    rekey=lambda k:k.replace('11498','11497').replace('m66em013_06','m58em013_08').replace('m56em013_10','m58em013_08')
    quest_rows=[]
    for (k,t),z in read(ref/'loc/arc/quest/q10011498.arc').items():
        new=rekey(k)
        b=bytearray(z)
        if t==q.T_QD:
            assert len(b)==369 and b[20:22]==bytes([66,0])
            struct.pack_into('<I',b,12,Q)
            b[20:23]=bytes((58,0,35))
            # DH02 is slay-only. No GU repel threshold or repel flag.
            b[30]=0
            for p in [32,100]:struct.pack_into('<H',b,p,0x80d)
            b[105:108]=bytes(stats)
            b[109:111]=body[0x34:0x36]
            b[88:96]=delivery
            struct.pack_into('<I',b,0x31,u(0xa4))
            struct.pack_into('<I',b,0x39,u(0xa8))
            struct.pack_into('<H',b,367,0)
            for i,lang in enumerate(q.QLANGS):b[227+20*i:243+20*i]=f'{Q}_{lang}'.encode().ljust(16,b'\0')
        elif t==q.T_LINK:
            for off in range(12,len(b),20):
                name=rekey(z[off:off+16].split(b'\0')[0].decode())
                assert len(name)<16
                b[off:off+16]=name.encode().ljust(16,b'\0')
        elif t==q.T_SET and 'em013' in k:
            struct.pack_into('<4f',b,16,angle,*pos)
        elif t==q.T_SUPP:b=supp
        elif t==q.T_PLUS:
            assert struct.unpack_from('<H',b,21)[0]==1000
        elif t==q.T_REM and k.endswith(('a','b','f')):
            b=rem(0x1c if k.endswith('a')else 0x20) if not k.endswith('f') else struct.pack('<fI',1.,1)+bytes(176)
        elif t==q.T_GMD:
            strings=['Advanced: Fleet Action','Guild Master','Defend the Dragonship in the Great Desert.','None',
                     "Slay Dah'ren Mohran.",'Time runs out, reward hits zero or the Dragonship is destroyed.','None']
            if k.startswith(('chS','chT')):
                strings=['劈开沙海的古战艇','公会会长','终于来了啊，如此威猛的豪山龙登场了！\r\n公会这边已经为你备好了最精锐的\r\n击龙船与迎击兵器。去大沙漠一展身手，\r\n把这艘横行沙海的古战艇彻底讨伐吧！','无',
                         '讨伐豪山龙','时间耗尽、报酬金归零或击龙船被破坏','无']
            b=q.gmd(f'questData_{Q}',strings,q.gmd_unpack(z)[2])
        ext={q.T_QD:'ext',q.T_GMD:'gmd'}.get(t)
        if ext:write(out/(new+'.'+ext),bytes(b))
        quest_rows.append((new,t,bytes(b)))
    bind_spawn(quest_rows, lambda path, payload: write(out / path, payload))
    pack(f'loc/arc/quest/q{Q}.arc', {(name, kind): payload for name, kind, payload in quest_rows})
    def table(path,obj):
        write(out/('table/'+path+'/dahren.json'),(json.dumps(obj,indent=2,ensure_ascii=False)+'\n').encode())
    table('quest',[dict(quest_id=Q,star=14,group=[0,0,1],category='hub',unlock={'kind':'always'},
                        required_species=0x80d,required_map=58,player_start_area=0,icons=[6068])])
    texts=json.loads(Path(__file__).with_name('dahren_items.json').read_text('utf8'))
    shared=json.loads((ref/'table/item/jhen.json').read_text('utf-8-sig'))
    template=shared['items'][0]
    materials=[]
    for orig,num in MATERIALS.items():
        if orig==656: # preserve the legacy low-rank horn for existing inventories
            title,description='豪龙的角','从豪山龙身上取得的素材。'
        else:
            title,description=texts[str(orig)]
        if orig in (659,1497):
            entry=next(o for o in shared['items'] if o['id']==num)
            assert entry['name']['chS']==title
            entry['description']['chS']=item_lines(description)
            continue
        rare,icon,color,sell,buy=items.item_4u(exe,orig)
        ent=dict(template,id=num,rarity=rare,icon_type=icon,icon_color=color,sell_price=sell,buy_price=buy,sort_id=template['sort_id']+num-6120)
        ent['name']={lang:title if lang.startswith('ch') else names[orig] for lang in template['name']}
        ent['description']={lang:item_lines(description) if lang.startswith('ch') else "Material from Dah'ren Mohran." for lang in template['name']}
        materials.append(ent)
    table('item',dict(items=materials))
    write(out/'table/item/jhen.json',(json.dumps(shared,indent=2,ensure_ascii=False)+chr(10)).encode())

def area_audio(S,dst,area):
    old=fr'sound\se\map\m06\m06a0{area}d\snd_m06a0{area}d'
    key=fr'sound\se\map\m58d\m58a0{area}d\snd_m58a0{area}d'
    req=sd.req4_parse(S[old,sd.T4['REQ']])
    bank=sd.bank_parse(S[old,sd.T4['BANK']])
    assert req['strs']==[old]
    assert sum((x[0]&65535)==62 for x in req['ents'])==(area!=0)
    rename=lambda k:key.rsplit('\\',1)[0]+'\\wav\\'+k.split('\\')[-1]
    dst[key,sd.TG['REQ']]=sd.req_build(req,{},[key],keep_volume=True)[0]
    dst[key,sd.TG['BANK']]=sd.bank_build(bank,rename)
    for k,t,_ in bank['ents']:
        z=sd.gu_wave(sd.madp_parse(S[k,t]))
        assert dst.setdefault((rename(k),sd.TG['WAVE']),z)==z




def shake_table():
    # 833954. Action-specific events and interval producers stay in the
    # controller. Both 0033 and 0035 share the same fixed frame events.
    events=[]
    for label,at,cond,_,_,bone,code,*_ in rows(82):
        if not at.isdigit() or '/' in label: continue
        for word in label.split('、'):
            events.append((int(word,16),int(at),int(code,0),-1 if bone=='-' else int(bone)))
    assert len(events)==43
    with (plugin/'native/dahren_shakes.h').open('w',encoding='utf8') as dst:
        print('/* Table 82, MH4U em046, generated by dahren.py. */',file=dst)
        print('static const struct { uint16_t clip,at; uint8_t code; int8_t bone; } dh_shakes[]={',file=dst)
        for event in sorted(events):
            print('    {0x%04x,%d,0x%02x,%d},'%event,file=dst)
        print('};',file=dst)

def music():
    # MH4U 30E4E4. Mainline BBG1 resolves inner IDs directly in bank 4.
    import snd_bgm as audio, shutil
    os.environ.setdefault('OPUS_LIB',str(root/'port-lab/deps/pyogg/opus.dll'))
    old_resample=audio.resample
    if not shutil.which('ffmpeg'):
        from scipy.signal import resample_poly
        def resample(pcm,rate,ch):
            frames=np.frombuffer(pcm,dtype='<i2').reshape(-1,ch).astype(np.float64)
            data=resample_poly(frames,audio.RATE,rate,axis=0)
            return np.rint(data).clip(-32768,32767).astype('<i2').tobytes()
        audio.resample=resample
    template=audio.stqr_parse((ref/'sound/bgm/jhen/bgm_jhen_sdk.stqr').read_bytes())
    dest=out/'sound/bgm/dahren'
    dest.mkdir(parents=True,exist_ok=True)
    tracks=rows(83)
    assert [x[3] for x in tracks]==['bgm_em046','bgm_em046_2','bgm_Eiyu']
    table=dict(head=template['head'],streams=[],seqs=[])
    try:
        for i,row in enumerate(tracks):
            mca=(src/'sound/bgm/stage/wav'/(row[3]+'.mca')).read_bytes()
            assert sha256(mca).hexdigest()==row[12]
            log=[]
            data,ns,ls,le,_=audio.convert_track(mca,log)
            check=audio.gu_opus_parse(data)
            assert (check['ns'],check['ch'],check['ls'],check['le'])==(ns,2,ls,le)
            assert (ls,le)==tuple(round(int(q)*48000/int(row[5])) for q in row[8:10])
            assert ls<le<=ns
            name='dh68_'+row[3]
            (dest/(name+'.opus')).write_bytes(data)
            meta=template['streams'][i]
            path='sound\\bgm\\dahren\\'+name
            table['streams'].append([path,len(data),ns,2,48000,ls,le,*meta[7:]])
            seq=bytearray(template['seqs'][i])
            assert struct.unpack_from('<I',seq,92)[0]==i
            struct.pack_into('<I',seq,0,0xd68+i)
            struct.pack_into('<f',seq,36,float(row[4]))
            table['seqs'].append(bytes(seq))
            print(row[3],log[-1],flush=True)
        data=audio.stqr_build(table)
        test=audio.stqr_parse(data)
        assert all(test[k]==table[k] for k in ('streams','seqs'))
        (dest/'bgm_dh68.stqr').write_bytes(data)
    finally:
        audio.resample=old_resample

if __name__=='__main__':
    verify()
    scripts()
    shake_table()
    rewards()
    break_rewards()
    quest()
    stage()
    stage_hud()
    enemy()
    music()
