"""Assemble the isolated Lucent overlay from pinned released inputs, never install it.

Requires --source-repo (the e9b480b source tree), --native (V4 nativeNX),
--mt022 (MT-022-delta/nativeNX MH4P), --icon (accepted PNG), and --output.
"""
import argparse
import ast
import hashlib
import json
import re
import shutil
import struct
import sys
import types
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tools'))

ROOT = Path(__file__).resolve().parent
LANGS = ('eng','fre','ger','ita','spa','chT','chS')
U = lambda b, p=0: struct.unpack_from('<I', b, p)[0]
H = lambda b, p=0: struct.unpack_from('<H', b, p)[0]
SHA = lambda b: hashlib.sha256(b).hexdigest()
PIN = '878541922b2aebb6d4e405f36bec0c7c1cda7151a05908416489300b040af653'
ITEM_IDS = {i:6000+i-3600 for i in range(3600,3606)}
WEAPONS = {0:(156,157),1:(160,161),3:(156,157),4:(133,),6:(122,),
           7:(150,151),8:(131,132),9:(142,143),10:(133,),11:(152,153),12:(132,)}

def cstr(b, p): return b[p:b.index(0,p)].decode('utf8')
def sections(b):
    assert b[:4] == b'MH4P' and H(b,4)==2
    return [(tag.decode(), b[p:p+n]) for tag,p,n in struct.iter_unpack('<4sII',b[32:32+12*H(b,6)])]
def tables(b):
    for i in range(U(b)):
        name,flags,alloc,free,ctor,parse,ms,fs,base,n,p=struct.unpack_from('<6I2H3I',b,4+40*i)
        yield cstr(b,name),base,[b[p+j*fs:p+(j+1)*fs] for j in range(n)]
def texts(b):
    for i in range(U(b)):
        name,base,n,p=struct.unpack_from('<4I',b,4+16*i)
        yield cstr(b,name),base,{lang:[cstr(b,U(b,p+4*(l*n+j))) for j in range(n)] for l,lang in enumerate(LANGS)}
def layouts(path):
    tree=ast.parse(path.read_text(encoding='utf8'))
    keep={'Layout','base_layout','level_layout','CREATE','PROCESS'}
    nodes=[x for x in tree.body if isinstance(x,(ast.FunctionDef,ast.ClassDef)) and x.name in keep
           or isinstance(x,ast.Assign) and any(isinstance(t,ast.Name) and t.id in keep for t in x.targets)]
    m=types.ModuleType('released_weapon_layouts');m.struct=struct
    exec(compile(ast.Module(body=nodes,type_ignores=[]),str(path),'exec'),m.__dict__)
    return m
def item(i): return ITEM_IDS.get(i,i)
def localized(text, index): return {l:v[index] for l,v in text.items()}
def signed(i): return i if i<128 else i-256

class Assembly:
    def __init__(self,args):
        self.args=args;self.nx=args.output/'romfs/nativeNX';self.files={};self.sources={};self.audit={}
    def emit(self,path,data,source=None):
        from custom_stage_ui import localized_ui
        data = localized_ui(path, data, 50)
        path=Path(path);assert not path.is_absolute() and '..' not in path.parts
        p=self.nx/path;p.parent.mkdir(parents=True,exist_ok=True);p.write_bytes(data)
        self.files[path.as_posix()]=dict(bytes=len(data),sha256=SHA(data),source=source)
    def source(self,p):
        b=p.read_bytes();self.sources[str(p)]=dict(bytes=len(b),sha256=SHA(b));return b
    def json(self,path,value):self.emit(path,(json.dumps(value,ensure_ascii=False,indent=2)+'\n').encode())

def lucent_switch_axe(a,rows,arcpack):
    """Use GU's transforming Narga mesh with Lucent's original MRL and textures."""
    import mod
    donor=arcpack.read(a.source(a.args.romfs/'arc/weapon/w08/016.arc'))[1]
    model_type=0x58a15856
    native,=(b for n,t,b in donor if t==model_type and n==r'weapon\w08\axe016\axe016')
    index,=(i for i,(n,t,b) in enumerate(rows) if t==model_type and n==r'weapon\w08\axe162\axe162')
    name,kind,original=rows[index]
    gu=mod.parse(native)
    lucent=mod.parse(original)
    assert all(gu[k]==lucent[k] for k in ('local','invbind','remap'))
    # Match the two additive passes by mesh group, not by material table order.
    names={
        'XfB__E_m00_axe016_env':'XfB__E_m00_axe162_env_',
        'XfB__m00_axe016_add_01_':'XfB__m00_axe162_add00_',
        'XfBA0__m00_axe016_':'XfBA_E0__m00_axe162_enva_',
        'XfB__m20_axe016_add_02_':'XfB__m20_axe162_add01_',
    }
    assert set(gu['material_names'])==names.keys()
    assert set(lucent['material_names'])==set(names.values())
    model=bytearray(native)
    for i,key in enumerate(gu['material_names']):
        at=gu['offsets']['materials']+128*i
        model[at:at+128]=names[key].encode().ljust(128,b'\0')
    rows[index]=(name,kind,bytes(model))
    return arcpack.build(rows)

def export_equipment(a,ss,lay,arcpack):
    tbl={name:(base,rows) for tag,b in ss if tag=='TBLA' for name,base,rows in tables(b)}
    txt={name:(base,rows) for tag,b in ss if tag=='TXTA' for name,base,rows in texts(b)}
    kb=next(b for tag,b in ss if tag=='KIRX')
    kirx={(nn,no,lv):(kt,list(bounds)) for nn,no,lv,kt,*data in
          [struct.unpack_from('<4B8H',kb,4+20*i) for i in range(U(kb))] for bounds in [data[:7]]}
    audit=[]
    for kind,ids in WEAPONS.items():
        base,records=tbl[f'table\\weapon{kind:02}BaseData'];assert base==ids[0] and len(records)==len(ids)
        bases=[lay.base_layout(kind).dec(r) for r in records]
        levels=[lay.level_layout(kind).dec(r) for r in tbl[f'table\\weapon{kind:02}LevelData'][1]]
        creates=[lay.CREATE.dec(r) for r in tbl[f'table\\weaponCreateW{kind:02}'][1]]
        processes=[lay.PROCESS.dec(r) for r in tbl[f'table\\weaponProcessW{kind:02}'][1]]
        textbase,text=txt[f'weapon{kind:02}MsgData'];out=[]
        mapping={old:180+i for i,old in enumerate(ids)}
        assert len({r['mModelID'] for r in bases})==1
        oldmodel=bases[0]['mModelID']
        source=a.args.native/f'arc/weapon/w{kind:02}/{oldmodel:03}.arc'
        data=a.source(source)
        rows=arcpack.read(data)[1]
        if kind==8:
            data=lucent_switch_axe(a,rows,arcpack)
        # Keep accepted model names and internal MRL hashes; SDK resolves them by
        # explicit archive/model overrides. Equipment ID and model key are distinct.
        archive=f'arc/weapon/lucent/w{kind:02}/model.arc'
        a.emit(archive,data,str(source))
        models=[n for n,t,b in rows if t==0x58a15856]
        # Use GU's original primary/offhand naming, not ARC directory order.
        prefixes={0:('two',''),1:('one','sld'),3:('lan','sld'),4:('hbg',''),6:('lbg',''),
                  7:('ken','saya'),8:('axe',''),9:('gun','sld'),10:('bow','ya'),11:('sou_l','sou_r'),12:('hue','')}
        def model(prefix):
            if not prefix:return None
            found=[n for n in models if n.rsplit('\\',1)[-1]==f'{prefix}{oldmodel:03}']
            assert len(found)==1,(kind,prefix,len(found));return found[0]
        primary,offhand=map(model,prefixes[kind])
        pwlkey=f'weapon\\w{kind:02}\\pwl\\pl_w{kind:02}'
        if pwlkey in tbl:
            pb,pr=tbl[pwlkey];assert pb==oldmodel and len(pr)==1
            mot,disp,carry,*params=struct.unpack('<3I4B',pr[0])
        else:
            # The accepted greatsword used PWLF to select motion 2 on its native PWL.
            resident=arcpack.read(a.source(a.args.romfs/'loc/arc/resident.arc'))[1]
            pw=next(b for n,t,b in resident if n==pwlkey)
            mot,disp,carry,*params=struct.unpack_from('<3I4B',pw,8+16*oldmodel)
        for tag,b in ss:
            if tag=='PWLF':
                for i in range(U(b)):
                    path,mid,old,new=struct.unpack_from('<IHBB',b,4+i*8)
                    if cstr(b,path)==pwlkey and mid==oldmodel:
                        assert mot==old;mot=new
        def recipe(r,create=False):
            d=dict(level=r['mLv'],items=[item(r[f'mItem[{k}]']) for k in range(4)],
                   nums=[r[f'mNum[{k}]'] for k in range(4)],category=r['mCategory'],rank=r['mRank'],
                   pieces=[item(r[f'mPiece[{k}]']) for k in range(3)],piece_nums=[r[f'mPieceNum[{k}]'] for k in range(3)])
            if create:d.update(display_flag=r['mDispFlag'],keys=[r[f'mKey[{k}]'] for k in range(4)])
            return d
        for i,(old,b) in enumerate(zip(ids,bases)):
            assert b['mIndex']==old and b['mMaxLv']==1
            d=dict(id=mapping[old],model_id=300,sound_request=b['mSrqrNo'],sound_material=b['mSndMaterial'],
                   limit_level=b['mMaxLvForLimit'],rarity=b['mRare'],price=b['mPrice'],price_change_level=b['mPriceChangeLv'],
                   element=b.get('mElement',b.get('mElement1',0)),element2=b.get('mElement2',b.get('mBinType',b.get('mShootType',0))),
                   color_index=b['mColorIndex'],sort_id=b['mSortID'],named=b['mNamed'],special_skill=b['mSpecialSkill'],
                   archive=archive[:-4].replace('/','\\'),model=primary,
                   pwl=dict(gmk_mot_no=mot,disp_type=disp,carry_type=carry,sub_param=params))
            if offhand:d['offhand_model']=offhand
            for key,index in [('name',0),('details',1),('final_name',2),('final_details',3),('limit_name',4),('limit_details',5)]:
                d[key]=localized(text,old*6-textbase+index)
            d['levels']=[]
            for r in levels:
                if r['mNo']!=old:continue
                lv=dict(level=r['mLevel'],attack=r['mAttack'],defense=r['mDefense'],affinity=signed(r['mAffinity']),slots=r['mSlotCount'])
                if kind in (4,6):
                    lv.update(deviation=r['mBure'],reload_speed=r['mReloadSpeed'],recoil=r['mRecoil'],
                        special_shots=[r[f'{"mDownShot" if kind==4 else "mQuickShot"}[{j}]'] for j in range(5)])
                    for key,oldkey,n in [('unique_shell','mUniqueShell',5),('unique_have_shell_count','mUniqueHaveShellCount',5),
                        ('unique_shell_count','mUniqueShellCount',5),('load_shell_count','mLoadShellCount',33),('load_enable_shell','mLoadEnableShell',33)]:
                        lv[key]=[r[f'{oldkey}[{j}]'] for j in range(n)]
                elif kind==10:
                    lv.update(element_value=r['mElementValue'],arc_shot=r['mKyoku'],charge_levels=r['mTameDankai'],
                        charge_shots=[r[f'mCShotKind[{j}]'] for j in range(4)],coatings=[r[f'mLoadEnableBottle[{j}]'] for j in range(12)])
                else:
                    kt,bounds=kirx[(kind,old,r['mLevel'])];assert kt==r['mKireType']
                    lv.update(sharpness_type=kt,sharpness_level=r['mKireLevel'],sharpness=bounds,
                        element_value=r.get('mElementValue',r.get('mElementValue1',0)),
                        element_value2=r.get('mElementValue2',r.get('mBinElementValue',r.get('mShootLevel',r.get('mFueMusicType',0)))))
                d['levels'].append(lv)
            assert len(d['levels'])==1
            d['creates']=[recipe(r,True) for r in creates if r['mNo']==old]
            d['processes']=[recipe(r) for r in processes if r['mNo']==old]
            d['derive_level']=[b[f'mDeriveLv[{j}]'] for j in range(5)]
            d['derive_id']=[mapping[b[f'mDeriveID[{j}]']] if b[f'mDeriveID[{j}]'] else 0 for j in range(5)]
            out.append(d);audit.append(dict(kind=kind,old_id=old,new_id=mapping[old],old_model=oldmodel,new_model=300))
        a.json(f'table/equipment/lucent/w{kind:02}.json',dict(weapon=kind,equipments=out))
    a.audit['weapons']=audit

def export_items(a,ss):
    found={};tx=None
    for tag,b in ss:
        if tag=='TBLA':
            for name,base,rows in tables(b):
                if name=='table\\itemData':
                    found.update({base+i:r for i,r in enumerate(rows) if base+i in ITEM_IDS})
        if tag=='TXTA':
            for name,base,rows in texts(b):
                if name=='itemData':tx=(base,rows)
    assert len(found)==6 and tx
    out=[]
    for old,new in ITEM_IDS.items():
        r=found[old];base,text=tx
        # Reuse the accepted 44-byte serialized rItemData layout, not runtime offsets.
        out.append(dict(id=new,name=localized(text,2*old-base),description=localized(text,2*old-base+1),
            rarity=r[5],max_carry=r[6],sort_id=H(r,7),icon_type=r[16],icon_color=r[17],se_type=r[18],
            sell_price=U(r,19),buy_price=U(r,23),category_value=r[27],category_types=list(struct.unpack_from('<8H',r,28)),
            item_type=r[4],account=bool(r[9]),supply=bool(r[10]),eatable=bool(r[11]),show_window=bool(r[12]),
            appraise=bool(r[13]),chougou=bool(r[14]),infinity=bool(r[15])))
    a.json('table/item/lucent.json',dict(items=out));a.audit['items']=[dict(old_id=i,new_id=n) for i,n in ITEM_IDS.items()]

def patch_hagi(b):
    b=bytearray(b)
    # Released hagi4u.py: 26-byte header, 80 packed BBH entries.
    assert len(b)==346 and b[:4]==bytes.fromhex('03011214')
    for at in range(26,346,4):
        if H(b,at)!=0xffff:struct.pack_into('<H',b,at+2,item(H(b,at+2)))
    return bytes(b)

def patch_rewards(b):
    b=bytearray(b);assert len(b)>=24
    pos=24
    for k in range(8):
        count=b[9+2*k]
        if not count:continue
        for j in range(count):
            at=pos+4*j;struct.pack_into('<H',b,at,item(H(b,at)))
        pos+=4*(count+1)
    assert pos<=len(b)
    return bytes(b)

def quests(a,arcpack):
    manifests=[]
    for old,new in [(11400,10011509),(11501,10011501)]:
        src=a.args.native/f'loc/arc/quest/q{old:07}.arc';rows=arcpack.read(a.source(src))[1]
        oldid=f'{old:07}';newid=str(new);renames={}
        for name,kind,b in rows:
            leaf=name.rsplit('\\',1)[-1]
            if oldid in leaf:renames[leaf]=leaf.replace(oldid,newid)
            elif leaf=='supp_0011400':renames[leaf]=f'supp_{new}'
            elif kind==0x2553701d and leaf=='b_lb001_037':renames[leaf]='b_m50em037_02'
            elif kind==0x5b3c302d and leaf!='rem_000000':renames[leaf]=f'rem_l{new%100000:05}{len([v for v in renames.values() if v.startswith("rem_")])}'
        # Both quests use the same six-item guarantee. Keep its QDL slot
        # and resource name, using the empty REM already in this archive.
        empty_rem=next(b for name,kind,b in rows if kind==0x5b3c302d and name==r'quest\rem\rem_000000')
        newrows=[]
        for name,kind,data in rows:
            leaf=name.rsplit('\\',1)[-1];name=name.rsplit('\\',1)[0]+'\\'+renames.get(leaf,leaf)
            b=bytearray(data)
            if kind==0x1bbfd18e:
                assert U(b,12)==old and H(b,32)==0x225 and b[20]==17
                # 37539C parses this exact EXT field into descriptor+100;
                # 3AADCC consumes it as the first main-monster spawn species.
                # The released IPS supplied the subtype separately. SPC7 must
                # receive the full packed species through the native factory.
                assert H(b,100)==0x25 and all(H(b,p)==0 for p in (114,128,142,156))
                # Keep all difficulty selectors. Selector 2 is shared with defense and ailments.
                assert b[107]==3
                a.audit.setdefault('quest_selectors',{})[new]=list(b[105:108])
                struct.pack_into('<H',b,100,0x225)
                struct.pack_into('<I',b,12,new);b[20]=50;b[214:219]=bytes(5)
                for i,lang in enumerate(LANGS):
                    off=0xdf+20*i;assert U(b,off)==0x242bb29a
                    raw=f'{new}_{lang}'.encode();b[off+4:off+20]=raw.ljust(16,b'\0')
            elif kind==0x00e0bb1c:
                for off in range(8,len(b),20):
                    oldleaf=cstr(b,off+4);newleaf=renames.get(oldleaf,oldleaf)
                    assert len(newleaf)<16;b[off+4:off+20]=newleaf.encode().ljust(16,b'\0')
            elif kind==0x242bb29a:
                count,length,nlen=struct.unpack_from('<I4xII',b,24);start=41+nlen
                assert count==7 and len(b)==start+length
                label=f'questData_{new}'.encode();b=bytearray(b[:40])+label+b'\0'+data[start:]
                struct.pack_into('<I',b,36,len(label))
            elif kind==0x5b3c302d:
                b=empty_rem if leaf=='rem_lb051_fixed' else patch_rewards(b)
            newrows.append((name,kind,bytes(b)))
            extension={0x1bbfd18e:'ext',0x00e0bb1c:'qdl',0x242bb29a:'gmd'}.get(kind)
            if extension:a.emit(name.replace('\\','/')+'.'+extension,b,str(src))
        a.emit(f'loc/arc/quest/q{new}.arc',arcpack.build(newrows),str(src))
        manifests.append(dict(quest_id=new,category='hub',star=14,group=[0,0,1],unlock={'kind':'always'},required_species=0x225,icons=[6000]))
    a.json('table/quest/lucent.json',manifests)

def map_name(name):
    return re.sub(r'(?<![A-Za-z0-9])m17(?=[dan\\_]|$)','m50',name).replace('map17','map50').replace('pec_m17','pec_m50').replace('snd_m17','snd_m50').replace('bgm_m17','bgm_m50').replace('snd_fs_ase17','snd_fs_ase50')
def map_payload(b):
    # Only zero-terminated printable resource path fields. Geometry, fog and
    # lighting numerics are not searched or rewritten.
    def change(m):
        s=m.group().decode('ascii');return map_name(s).encode('ascii')
    return re.sub(rb'[A-Za-z0-9_\\/.-]{4,}\x00',change,b)
def hide_highlight(gui, size):
    # Same native template and Vec4 layout as mhfz-stage-port::hide_sanctuary_gui_highlight.
    out = bytearray(gui)
    start, end = U(gui, 0x114), U(gui, 0x104)
    pattern = struct.pack('<8f', *size, 0, 0, 255, 255, 100, 150)
    matches = [i for i in range(start, end - 31, 16) if out[i:i+32] == pattern]
    assert len(matches) == 1
    i = matches[0]
    out[i:i+16] = bytes(16)
    out[i+28:i+32] = bytes(4)
    return bytes(out)


def night_patrol(data):
    # STG2 uses m16 as the physical map for the two-area night tower.
    # Only the archive name uses the registered ID 50 (GU 69E6F0).
    import xfs
    obj=xfs.parse(data)
    routes=[r for r in xfs.walk(obj) if 'mMapNo' in r]
    assert [(r['mMapNo'],r['mAreaNo'],r['mIndex']) for r in routes]==[(17,1,i) for i in (0,1,51)]
    for r in routes:r['mMapNo']=16
    out=xfs.build(data,obj)
    assert len(out)==len(data) and [(i,j) for i,j in zip(data,out) if i!=j]==[(17,16)]*3
    return out


def stage(a, arcpack):
    # SDK STG2 maps every two-area custom stage to carrier m16. Use the same
    # clean m16 GUI template as Ancient Ruins and transform the authored m17 art.
    # Native DEC[16]/DEC[17] and overview span initializer 50585C:
    # m16 overview 30000 * 1/1, m17 53000 * 1/1.625.
    # Native m17 overview also shifts Y by 42 pixels on the 256-pixel texture.
    # Recenter/scale the original bitmap around (128,128), compensating that
    # Y offset in rAreaInfo. Keep the original camp/arena positions and geometry.
    import numpy as np
    from PIL import Image
    sys.path.insert(0, str(a.args.source_repo / 'port-lab/vendor/MHGU-Definitive-Edition-main/tools'))
    import tex
    old_rate = 128 * 1.625 / 26500
    new_rate = 128 / 15000
    ratio = new_rate / old_rate
    # The target detail projections use the native 16 scale/center.
    # Camp scales down to 75% to keep its existing exit and markers inside
    # the target viewport. Adjust map_scale so the player marker follows.
    old_centers = [(120, 88), (130, 132)]
    new_centers = [(148, 144), (132, 136)]
    old_scales = [1.5, 1.2]
    new_scales = [2.8, 1.9]
    art_scales = [.75, 1.]
    map_scales = [round(10000 * n / (o * r)) for n, o, r in zip(new_scales, old_scales, art_scales)]
    shift_z = round(42 / old_rate)

    for rel in ['arc/stage/m50d/a00.arc','arc/stage/m50d/a01.arc','arc/stage/m50d/m50d.arc','loc/arc/stage/map_com/m50.arc']:
        src=a.args.native/rel.replace('m50','m60');rows=arcpack.read(a.source(src))[1]
        out=[]
        for name,kind,data in rows:
            data = data if kind == 0x167dbbff else map_payload(data)
            if kind==0x0947f3c8 and name==r'enemy\area_patrol\_map17':
                data=night_patrol(data)
                a.audit['patrol_map_area_index'] = [[16,1,i] for i in (0,1,51)]
            if kind == 0x6ff78212:
                assert len(data) == 48 and U(data,4) == 2
                data = bytearray(data)
                for area in range(2):
                    pos = 8+20*area
                    x,z,scale = struct.unpack_from('<iih',data,pos)
                    assert scale == 10000
                    struct.pack_into('<iih',data,pos,x,z+shift_z,map_scales[area])
                data = bytes(data)
            out.append((map_name(name),kind,data))
        assert len({(n,t)for n,t,b in out})==len(out)
        a.emit(rel,arcpack.build(out),str(src))

    def transform(data, source_center, dest_center, scale):
        decoded = tex.decode(data)
        assert decoded.shape == (256,256,4)
        # Pillow samples target coordinates in the source texture.
        image = Image.fromarray(decoded).convert('RGBa')
        inv = 1/scale
        coeff = (inv,0,source_center[0]-dest_center[0]*inv,
                 0,inv,source_center[1]-dest_center[1]*inv)
        image = image.transform((256,256),Image.Transform.AFFINE,coeff,
                                resample=Image.Resampling.BICUBIC).convert('RGBA')
        return tex.encode_gu(np.asarray(image),fmt='rgba8',mips=1)

    count = 0
    for lang in LANGS:
        for area in (None,0,1):
            if area is None:
                orig = a.args.romfs/lang/f'arc/stage/map_com/m17_{lang}.arc'
                template = a.args.romfs/lang/f'arc/stage/map_com/m16_{lang}.arc'
                src_tag,template_tag,target_tag = 'map_17dn','map_16dn','map_50dn'
                image_center, dest_center, scale = (128,128),(128,128),ratio
                target = f'{lang}/arc/stage/map_com/m50_{lang}.arc'
                highlight = (116,88)
            else:
                orig = a.args.romfs/lang/f'arc/stage/mapUI/m17d/a{area:02}_ui_{lang}.arc'
                template = a.args.romfs/lang/f'arc/stage/mapUI/m16d/a00_ui_{lang}.arc'
                src_tag,template_tag,target_tag = f'm17a{area:02}dn','m16a00dn',f'm50a{area:02}dn'
                image_center,dest_center = old_centers[area],new_centers[area]
                scale = new_scales[area]*10000/(old_scales[area]*map_scales[area])
                target = f'{lang}/arc/stage/mapUI/m50d/a{area:02}_ui_{lang}.arc'
                highlight = (46,46)
            original=arcpack.read(a.source(orig))[1]
            art=[data for name,kind,data in original if kind==0x241f5deb and src_tag in name]
            assert len(art)==1
            pixels=transform(art[0],image_center,dest_center,scale)
            result=[]
            for name,kind,data in arcpack.read(a.source(template))[1]:
                if kind==0x241f5deb and template_tag in name:
                    data=pixels
                if kind==0x22948394 and '\\m16\\' in name:
                    data=hide_highlight(data,highlight)
                def rename(value):
                    return value.replace(template_tag,target_tag).replace('map16dn','map50dn').replace('m16','m50')
                name=rename(name)
                if kind==0x22948394:
                    # All replacements are fixed width for GUI string offsets.
                    data=data.replace(template_tag.encode(),target_tag.encode()).replace(b'map16dn',b'map50dn').replace(b'm16',b'm50')
                result.append((name,kind,data))
            assert sum(kind==0x22948394 and '\\m50\\' in name for name,kind,_ in result)==1
            a.emit(target,arcpack.build(result),str(template));count+=1
    a.audit['stage_ui_archives']=count
    a.audit['stage_ui_projection']={'carrier':16,'source':17,'overview_scale':ratio,
        'overview_offset_z':shift_z,'detail_map_scales':map_scales,
        'detail_source_centers':old_centers,'detail_target_centers':new_centers}

def rewards_source(a,ss):
    b=next(b for tag,b in ss if tag=='BUI4');groups,total=struct.unpack_from('<2I',b);pos=8+((2*groups+3)&~3)
    lines=['// Generated from released BUI4, with only material IDs remapped.',
           'use mhgu_sdk::monster::{MonsterKind,rewards::{self,Entry,Group}};']
    for g in range(groups):
        n=b[8+groups+g];entries=[]
        for j in range(n):
            chance,count,it=struct.unpack_from('<BBH',b,pos+4*j)
            entries.append(f'Entry{{chance:{chance},count:{count},item:{item(it)}}}')
        assert b[pos+4*n]==255;pos+=4*(n+1)
        lines.append(f'static ENTRIES_{g}: &[Entry]=&['+','.join(entries)+'];')
    lines.append('pub fn register()->i32 { rewards::register(MonsterKind(0x225),4,&[')
    for g in range(groups):lines.append(f'Group::new({b[8+g]}, ENTRIES_{g}),')
    lines.append(']).map_or(-1, |_| 0) }')
    (ROOT/'src/rewards.rs').write_text('\n'.join(lines)+'\n',encoding='utf8')

def names_source(ss):
    b=next(b for tag,b in ss if tag=='NAME')
    names=[cstr(b,U(b,4+4*i)) for i in range(7)]
    # NAME order is the five western languages, then traditional/simplified
    # Chinese; SDK slots also contain Japanese and DLC fallback positions.
    slots=[names[0],*names[:5],names[0],*names[5:]]
    value=','.join('Some(c'+json.dumps(n,ensure_ascii=False)+')' for n in slots)
    (ROOT/'src/names.rs').write_text('// Generated from released NAME.\n'
        'pub const NAME: mhgu_sdk::monster::species::SpeciesName = '
        'mhgu_sdk::monster::species::SpeciesName::Localized(['+value+']);\n',encoding='utf8')

def source_fingerprint():
    files=[ROOT/'build.rs',*(ROOT/'src').rglob('*'),*(ROOT/'native').rglob('*')]
    h=0xcbf29ce484222325
    for path in sorted((p for p in files if p.is_file()),key=lambda p:p.relative_to(ROOT).as_posix()):
        for b in path.relative_to(ROOT).as_posix().encode()+b'\0'+path.read_bytes()+b'\0':
            h=((h^b)*0x100000001b3)&0xffffffffffffffff
    return f'{h:016x}'

SDK_BASELINE='4d5c6fd817f4d7df901eed2369289f317af48d5c'
SDK_SHA256='81e73ab85b45ec6fe15262bad39baac2017537d0d32ee0737d9612994f61c52c'

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for key in ['source-repo','native','romfs','mt022','icon','output','sdk']:p.add_argument('--'+key,type=Path,required=True)
    p.add_argument('--prepare-only',action='store_true',help='generate compile-time registrations before building')
    args=p.parse_args();assert args.output.resolve()!=args.native.resolve() and not args.output.exists(), 'use a fresh isolated output directory'
    tools=args.source_repo/'port-lab/lucent/integration/MOLTEN-2026-11-24/merged/tools'
    sys.path.insert(0,str(tools));import arcpack
    a=Assembly(args);raw=a.source(args.mt022);assert SHA(raw)==PIN,'MT022 input differs from released pinned artifact'
    sdk=a.source(args.sdk)
    if SHA(sdk)!=SDK_SHA256:raise ValueError('Expected the official 202612160012 SDK runtime')
    ss=sections(raw);lay=layouts(tools/'weapons4u.py')
    rewards_source(a,ss);names_source(ss)
    if args.prepare_only:
        print(json.dumps(dict(status='PREPARED',source_fingerprint=source_fingerprint())));return
    tag=('LUCENT_SRC_'+source_fingerprint()+'_END').encode()
    assert tag in (ROOT/'em037_02_lucent_nargacuga.nro').read_bytes(), 'NRO is stale: prepare, build, then assemble'
    export_items(a,ss);export_equipment(a,ss,lay,arcpack)
    source=args.native/'arc/enemy/em037_02.arc';rows=arcpack.read(a.source(source))[1]
    # Preserve all dynamic em061, lucent flight, hit resources and sounds.
    out=[]
    native_host=arcpack.read(a.source(args.romfs/'arc/enemy/em037_00.arc'))[1]
    native_tune=next(b for n,t,b in native_host if n==r'enemy\action_tune\em037_00_actiontune')
    for n,t,b in rows:
        if n==r'enemy\action_tune\em037_02_actiontune':
            assert b==native_tune
            n=r'enemy\action_tune\em037_00_actiontune'
        if n == r'effect\pel\lucent\lb024_flight':
            # Bank::emit_tracked calls GU 3267D0 with list 1. Move the one
            # record from list 2 without changing its selector or payload.
            assert t == 0x5A525C16 and b[:8] == b'PEL\0\x0f\0\0\0'
            assert len(b) == 212 and struct.unpack_from('<3I', b, 8) == (0, 0, 1)
            b = b[:12] + b[16:] + bytes(4)
        out.append((n,t,patch_hagi(b) if t==0x33a84e14 else b))
    from common_large import adapt
    a.emit('arc/enemy/em037_02.arc',arcpack.build(adapt(out)),str(source))
    stage(a,arcpack);quests(a,arcpack)
    import armor
    armor.assemble(a,arcpack)
    # Icon conversion uses the SDK's own mhgu-resource implementation (see icon-tool).
    icon=ROOT/'generated/lucent.tex';assert icon.exists(),'run icon-tool first with the accepted PNG'
    a.source(args.icon);a.emit('GUI/lucent/species/em037_02.tex',icon.read_bytes(),str(args.icon))
    plugin=ROOT/'em037_02_lucent_nargacuga.nro'
    payload=a.source(plugin)
    a.emit('plugins/'+plugin.name,payload,str(plugin))
    runtime=args.output/'sdk/romfs/nativeNX/plugins/mhgu-sdk.nro'
    runtime.parent.mkdir(parents=True)
    runtime.write_bytes(sdk)
    a.audit.update(status='ASSEMBLED_NOT_VALIDATED',sdk_baseline=SDK_BASELINE,
                   sdk_sha256=SHA(sdk),sdk_source=str(args.sdk),plugin_sha256=SHA(payload),
                   sources=a.sources,files=a.files)
    (args.output/'assembly.json').write_text(json.dumps(a.audit,ensure_ascii=False,indent=2)+'\n',encoding='utf8')
    print(json.dumps(dict(status=a.audit['status'],files=len(a.files),weapons=len(a.audit['weapons']),materials=6)))
if __name__=='__main__':main()
