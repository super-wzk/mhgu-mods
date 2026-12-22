"""Assemble only this plugin’s overlay. Shared converter and SDK remain unchanged."""
from prepare import root,repo,w
import json,sys,shutil,subprocess,os,struct,csv,re,hashlib
from pathlib import Path
sys.path.insert(0,str(repo/'tools'))
from frontier_monster import material_ids, quest_data
from frontier_quest import build_slay_quests,members,emit,EXT,LINK,BOSS_SET
from hashlib import sha256
rom=w.parents[1]/'MHGU-apkvision/romfs'
native=w/'overlay/romfs/nativeNX'
titles={lang:('Disufiroa','Slay a Disufiroa') for lang in ('eng','fre','ger','spa','ita')}
from frontier_quest import archive, MESSAGE, quest_messages
titles.update(chS=('红月的尽头...','讨伐一头炽冻龙',
    '血月悬空，死寂的冰棺已然崩裂。\r\n那位同时执掌极寒与业火的神明，\r\n正降下毁灭的神罚！\r\n多么美妙的绝境啊……快去吧，猎人，\r\n能死在神明面前也是无上的荣耀！'),
    chT=('紅月的盡頭...','討伐一頭熾凍龍',
    '血月懸空，死寂的冰棺已然崩裂。\r\n那位同時執掌極寒與業火的神明，\r\n正降下毀滅的神罰！\r\n多麼美妙的絕境啊……快去吧，獵人，\r\n能死在神明面前也是無上的榮耀！'))
clients={'chS':'神秘红衣男子','chT':'神秘紅衣男子'}

def quest_text():
    # The shared quest builder supports one client across all languages.
    # Keep the other localizations intact, including in the embedded GMDs.
    def localize(name,kind,read):
        lang=name.split('\\',1)[0]
        if kind!=MESSAGE or lang not in clients:return
        data=read()
        pos,fields=quest_messages(data)
        fields[0],fields[4],fields[2]=titles[lang]
        fields[1]=clients[lang]
        payload='\0'.join(fields).encode()
        result=bytearray(data[:pos])+payload
        struct.pack_into('<I',result,32,len(payload))
        emit(native,Path(*name.split('\\')).with_suffix('.gmd'),result)
        return name,result
    path=native/'loc/arc/quest/q11023602.arc'
    path.write_bytes(archive(path,localize))

def build():
    items=(root/'materials.json').read_bytes()
    ids=material_ids(items)
    assert ids==set(range(26780,26785))
    emit(native,'table/item/disufiroa.json',items)
    quests,manifest=quest_data(json.loads((root/'quest.json').read_bytes()),107,10107,72,ids)
    build_slay_quests(rom/'nativeNX',native,quests,107,'em107_00',72,(0.,-17.000023,0.),titles)
    quest_text()
    emit(native,'table/quest/disufiroa.json',manifest)
    icon=native/'GUI/frontier/species/em107_00.tex'
    icon.parent.mkdir(parents=True,exist_ok=True)
    subprocess.run(['cargo','run','--release','--manifest-path',repo/'tools/disu-monster-port/Cargo.toml','--bin','quest-icon','--','--dat',w/'dat','--species','107','--output',icon],cwd=repo,check=True)
    enemy=(w/'em107_00.arc').read_bytes()
    emit(native,'arc/enemy/em107_00.arc',enemy)
    cmd,=[unpack() for path,k,_,_,unpack in members(enemy) if path==r'enemy\cmd_tbl\em107_00_cmdtbl' and k==0x3aabba02]
    emit(native,'enemy/em107_00/main.emc',cmd)
    emit(native,'plugins/em107_disufiroa.nro',(root/'em107_disufiroa.nro').read_bytes())
    q=native/'loc/arc/quest/q11023602.arc'
    for n,k,_,_,u in members(q.read_bytes()):
        if k in [EXT,LINK,BOSS_SET]:
            b=u()
            if k==EXT:assert b[20]==72 and b[32]==b[100]==107 and int.from_bytes(b[12:16],'little')==11023602
            if k==BOSS_SET:print(n,b[:40].hex())
            if k!=BOSS_SET:assert b==(native/Path(*n.split('\\')).with_suffix('.ext' if k==EXT else '.qdl')).read_bytes()
    print('Quest OK')
if __name__=='__main__':
    from gear import build_gear
    build()
    build_gear()
