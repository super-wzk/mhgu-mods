"""Build only the six Disufiroa weapon assets from the supplied source review."""
from package import *
from prepare import e

design=e/'equipment-review/weapon-design'
models=design/'六把武器模型'
work=w/'gear'
def rows_at(path):
    with path.open(encoding='utf-8-sig') as stream:
        return list(csv.DictReader(stream))
def packed(v):
    return (json.dumps(v,ensure_ascii=False,indent=2)+'\n').encode()

def model_arc(name,kind,host_id):
    tag=f'w{kind:02}'
    source=models/'source'/name
    stage=work/name
    stage.mkdir(exist_ok=True,parents=True)
    prefix=rf'weapon\disu107\{tag}\{name}'
    paths=[prefix]
    if kind not in (7,12):paths.append(prefix+'_off')
    mesh=bytearray((source/'model.fmod').read_bytes())
    if kind==10:
        # bow_preview.py: same-position anchors give joint 1, 100%.
        missing=rows_at(source/'unbound_0.csv')
        anchors=rows_at(source/'anchors_0.csv')
        assert len(missing)==30 and len(anchors)==28 and len(rows_at(models/'GU-inferred-bow/推定依据.csv'))==7
        assert {tuple(list(r.values())[2:4]) for r in anchors}=={('1','100')}
        for offset,t in [(0,1),(28,2),(40,4),(0xd3b8,0xc0000)]:
            k,_,n=struct.unpack_from('<III',mesh,offset)
            assert k==t
            struct.pack_into('<I',mesh,offset+8,n+8*len(missing))
        for q in sorted((int(list(r.values())[1]) for r in missing),reverse=True):
            assert mesh[q:q+4]==bytes(4)
            mesh[q:q+4]=struct.pack('<IIf',1,1,100.)
    (stage/'input.fmod').write_bytes(mesh)
    if host_id is not None:
        host=rom/f"nativeNX/arc/weapon/{tag}/{host_id:03}.arc"
        skeletons=[read()for _,k,_,_,read in members(host.read_bytes())if k==0x58a15856]
        assert len(skeletons)==len(paths)
        for i,b in enumerate(skeletons):(stage/f'base{i}.mod').write_bytes(b)
    src=models/('GU-inferred-bow' if kind==10 else 'GU-preview')/(name+'.arc')
    if name=='wh673':
        template,=[read() for _,k,_,_,read in members(src.read_bytes()) if k==0x2749c8a8]
        (stage/'input.mrl').write_bytes(template)
    subprocess.run([w/'host/release/disu-parts.exe',source,stage,name],check=True)
    old=rf'weapon\disu\{name}'
    def transform(n,k,read):
        assert n.startswith(old)
        if k==0x58a15856:
            return [(v,k,(stage/f'{i}.mod').read_bytes()) for i,v in enumerate(paths)]
        if k==0x2749c8a8:
            mat=bytearray((stage/'tonfa.mrl').read_bytes() if name=='wh673' else read())
            for i in range(struct.unpack_from('<I',mat,12)[0]):
                at=40+i*76
                ref=mat[at:at+64].split(b'\0')[0].decode()
                assert ref.startswith(old)
                struct.pack_into('64s',mat,at,ref.replace(old,prefix).encode())
            return [(v,k,mat)for v in paths]
        return n.replace(old,prefix),read()
    arc=archive(src,transform)
    data={(n,k):fn()for n,k,_,_,fn in members(arc)}
    for v in paths:
        b=data[v,0x58a15856]
        assert b[:4]==b'MOD\0' and struct.unpack_from('<H',b,8)[0]
        mrl=data[v,0x2749c8a8]
        for i in range(struct.unpack_from('<I',mrl,12)[0]):
            tex=mrl[40+76*i:104+76*i].split(b'\0')[0].decode()
            assert data[tex,0x241f5deb][:3]==b'TEX'
    return arc,paths

def build_gear():
    stock=json.loads((w.parents[1]/'port-lab/lucent/integration/MOLTEN-2026-11-24/reports/weapon-balance-2026-11-26/audit.json').read_bytes())['stock_gu']
    base={(r['nn'],r['id']):r for r in stock}
    assert not any(row.get('mKireType')==147 for x in stock for row in x['all_levels'])
    pwl={n.split('\\')[-1]:fn() for n,k,_,_,fn in members((rom/'nativeNX/loc/arc/resident.arc').read_bytes())if '\\pwl\\' in n}
    specs={r['模型']:r for r in rows_at(design/'终点设计.csv') if r['组'] in ('素材主线','扩展')}
    recipes=json.loads((design/'首发五素材/武器生产字段片段.json').read_bytes())
    rows=[]
    for r in rows_at(design/'六把武器文案.csv'):
        name=r['模型']
        s=specs[name]
        kind=int(s['GU类别'])
        tag=f'w{kind:02}'
        # Select the model and PWL by part layout. Stat/sound templates
        # (e.g. gunlance #91 with a special display track) are independent.
        host_id={7:4,3:154,9:97,10:7,12:6}.get(kind)
        item=base[kind,{12:90,9:91,10:82}.get(kind,0)] if kind!=17 else None
        if kind in (7,3):
            item=next(x for x in stock if x['nn']==kind and x['base_record']['mModelID']=={7:116,3:154}[kind])
        main=item['base_record'] if item else None
        blob,paths=model_arc(name,kind,host_id)
        path=f'arc/weapon/disu107/{tag}/model'
        emit(native,path+'.arc',blob)
        lv=dict(attack=int(s['攻击']),affinity=int(s['会心百分比']),slots=int(s['孔']),element_value=int(s['面板属性']))
        if kind!=10:lv.update(sharpness_type=147,sharpness_level=9)
        entry=dict(id=4356 if kind==17 else 234,rarity=10,price=140000,model=paths[0],element=1,levels=[lv],**recipes[name])
        if len(paths)>1:entry['offhand_model']=paths[1]
        config=dict(weapon=kind,equipments=[entry])
        if kind==17:
            config['archive']=path.replace('/','\\')
            entry.update(name=r['中文名'],details=r['中文说明'])
        else:
            a,b,c,*sub=struct.unpack_from('<3I4B',pwl['pl_'+tag],8+16*host_id)
            entry.update(archive=path.replace('/','\\'),limit_level=0,sound_request=main['mSrqrNo'],sound_material=main['mSndMaterial'],
                element2=main.get('mShootType',0),sort_id=main['mSortID'],pwl=dict(gmk_mot_no=a,disp_type=b,carry_type=c,sub_param=sub))
            for p in ('','final_','limit_'):
                for field,cn in [('name','中文名'),('details','中文说明')]:
                    entry[p+field]={lang:r[cn] for lang in ('eng','fre','ger','ita','spa','chT','chS')}
            src=item['level_record']
            lv['level']=1
            if kind==12:lv['element_value2']=src['mFueMusicType']
            if kind==9:lv['element_value2']=src['mShootLevel']
            if kind==10:
                lv.update(arc_shot=src['mKyoku'],charge_levels=src['mTameDankai'],
                    charge_shots=[src[f'mCShotKind[{i}]']for i in range(4)],
                    coatings=[src[f'mLoadEnableBottle[{i}]']for i in range(12)])
                assert lv['coatings'][1]==1
        rel='w17/disu107' if kind==17 else 'disu107/'+tag
        emit(native,'table/equipment/weapon/'+rel+'.json',packed(config))
        rows.append([r['武器种'],r['中文名'],r['中文说明'],tag,entry['id'],lv['attack'],lv['affinity'],lv['element_value'],lv['slots'],
             entry['price'],path+'.arc',*paths[:1],entry.get('offhand_model',''),json.dumps(lv,ensure_ascii=False),json.dumps(recipes[name],ensure_ascii=False)])
    assert len(rows)==6
    with (work/'武器.csv').open('w',encoding='utf-8-sig',newline='')as fp:
        writer=csv.writer(fp)
        writer.writerow('类别 名称 说明 GU 装备编号 攻击 会心 炽冻 孔 生产费 档案 主手 副手 等级参数 生产'.split())
        writer.writerows(rows)
if __name__=='__main__':build_gear()
