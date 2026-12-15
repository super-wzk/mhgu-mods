"""Append both Kujula series to the existing HC All-02 data mod. No SDK or save edits."""
import argparse
import collections
import csv
import io
import json
from pathlib import Path

from merge_all02 import (ITEMS, MOD, PLUGIN, PREFIX, SDK, encode, install_files,
                         load, members, require, sha)

TABLE = PREFIX + 'table/equipment/armor/kujula.json'
PARTS = ('helm', 'body', 'arm', 'wst', 'leg')
SEX = {'male': 'm', 'female': 'f'}
SLOTS = [1, 1, 1, 3, 3]
MOD_TYPE, MRL, CTC, XFS = 0x58a15856, 0x2749C8A8, 0x535D969F, 0x66C89ED2
IDS = (20648, 20649)   # 20000 + 4U head ID
# The order follows SDK part indices. Use the first ingredient as the key.
RECIPES = [
    [[20491, 2], [20492, 1], [1553, 1], [402, 2]],
    [[20491, 4], [20494, 2], [330, 4], [419, 5]],
    [[20491, 5], [20493, 1], [20495, 3], [1552, 1]],
    [[20491, 4], [20493, 2], [20494, 2], [327, 1]],
    [[20491, 6], [20495, 4], [20493, 1], [331, 3]],
]
# GU armorSeriesData 996/997, armorBuildData 13/15, armorProcessA00.
DEFENSE = ([132, 138, 144, 152, 160, 170], [79, 83, 87, 92, 97, 103])
UPGRADES = [
    dict(materials=[[351, 1]]),
    dict(materials=[[352, 1]]),
    dict(materials=[[352, 1]], category=271, rank=10),
    dict(materials=[[352, 1], [444, 1]], category=271, rank=6),
    dict(materials=[[352, 1], [1553, 1]]),
]
# 4U stores dragon before ice. GU stores ice before dragon.
RESISTS = ([3, -6, 2, 6, -5], [4, -5, 3, 7, -4])
NAMES = (
    ('头盔', '铠甲', '腕甲', '腰甲', '护腿'),
    ('头饰', '轻甲', '护臂', '围腰', '胫甲'),
)
TRAD = (
    ('頭盔', '鎧甲', '腕甲', '腰甲', '護腿'),
    ('頭飾', '輕甲', '護臂', '圍腰', '脛甲'),
)
EN = (('Glare', 'Cista', 'Grip', 'Cocoon', 'Crus'),
      ('Snarl', 'Vise', 'Embrace', 'Wind Wrap', 'Shank'))


def localized(cn, tw, en):
    return dict(chS=cn, chT=tw, **{k: en for k in ('eng', 'fre', 'ita', 'spa', 'ger', 'jpn')})


def points(style, part):
    by_tree = {
        (36, 46)[style]: ([3, 4, 3, 0, 0], [3, 3, 4, 0, 0])[style],
        95: ([3, 1, 2, 2, 2], [2, 1, 3, 2, 2])[style],
        83: [3, 2, 0, 2, 3],
        79: [4, 3, 1, 4, 3],
        1: [-1, -2, -2, -2, -1],
        (187, 188)[style]: [0, 0, 3, 1, 1],
    }
    return [[k, v[part]] for k, v in by_tree.items() if v[part]]


def make_payload(stage):
    files, rows = {}, []
    for style, sid in enumerate(IDS):
        source = 448 + style
        levels = [dict(defense=n, limit=i >= 4, **(
            {'upgrade_recipe': UPGRADES[i]} if i < 5 else {}))
                  for i, n in enumerate(DEFENSE[style])]
        for i, part in enumerate(PARTS):
            archives, models, chains = {}, {}, {}
            for gender, sex in SEX.items():
                path = f'arc/hc84/armor/{sex}{source}/{part}'
                blob = (stage/(path+'.arc')).read_bytes()
                files[PREFIX+path+'.arc'] = blob
                archives[gender] = path.replace('/', '\\')
                models[gender] = rf'player\mod\{sex}\pl{source}\{sex}_{part}{source}'
                if any(t == CTC for _, t, *_ in members(blob)):
                    chains[gender] = models[gender]
            name = localized('锈钢龙'+NAMES[style][i], '鏽鋼龍'+TRAD[style][i], 'Kujula '+EN[style][i])
            details = localized('以锈钢龙素材打造的'+('剑士', '枪手')[style]+'防具。',
                                '以鏽鋼龍素材打造的'+('劍士', '槍手')[style]+'防具。',
                                'Rusted Kushala Daora armor for '+('Blademasters.', 'Gunners.')[style])
            row = dict(id=sid, part=i, name=name, details=details, archive=archives, model=models,
                       slots=SLOTS[i], skills=points(style, i),
                       forge_recipe=dict(materials=RECIPES[i], keys=[2, 0, 0, 0]),
                       sort_id=sid, rarity=9, price=13200, levels=levels,
                       blade_wearable=style == 0, gunner_wearable=style == 1,
                       male_wearable=True, female_wearable=True, resistances=RESISTS[style],
                       symbol_color=1, male_color=[0, 0, 41], female_color=[0, 0, 41],
                       male_sound=[0, 0, 64], female_sound=[0, 1, 64])
            if chains:
                row['chain'] = chains
            rows.append(row)
    files[TABLE] = encode(dict(equipments=rows))
    return files


def inspect(files):
    rows = json.loads(files[TABLE])['equipments']
    require(len(rows) == 10 and len(files) == 21, 'expected 10 rows and 21 files')
    used = {TABLE}
    counts = collections.Counter()
    for style, sid in enumerate(IDS):
        parts = sorted((r for r in rows if r['id'] == sid), key=lambda r: r['part'])
        require([r['part'] for r in parts] == list(range(5)), sid)
        require([r['slots'] for r in parts] == SLOTS, 'slots')
        total = collections.Counter()
        for r in parts:
            i = r['part']
            require(r['blade_wearable'] == (style == 0) and r['gunner_wearable'] == (style == 1), sid)
            require(r['levels'] == parts[0]['levels'] and len(r['levels']) == 6, 'growth')
            require([v['defense'] for v in r['levels']] == DEFENSE[style], sid)
            require(r['forge_recipe']['materials'] == RECIPES[i], 'recipe')
            require(len(r['skills']) == len(dict(r['skills'])) <= 5, 'skill slots')
            total.update(dict(r['skills']))
            for sex in SEX:
                key = PREFIX + r['archive'][sex].replace('\\','/') + '.arc'
                require(key not in used, key)
                used.add(key)
                model = r['model'][sex]
                ent = {(n,t):unpack() for n,t,*_,unpack in members(files[key])}
                for kind, magic in ((MOD_TYPE, b'MOD'), (MRL, b'MRL')):
                    require(ent[model,kind].startswith(magic), key)
                require(((model,XFS) in ent) == (i == 0), key)
                chain = r.get('chain',{}).get(sex)
                require(bool(chain) == any(t == CTC for _,t in ent), key)
                if chain:
                    require(ent[chain,CTC].startswith(b'CTC'), key)
                counts.update(v[:3] for v in ent.values())
        require(dict(total) == {36 if not style else 46: 10, 95: 10, 83: 10, 79: 15,
                                1: -8, 187 if not style else 188: 5}, total)
        print(sid, dict(total), 'slots', sum(SLOTS))
    require(used == set(files) and counts[b'CTC'] == 6 and counts[b'XFS'] == 4, counts)
    print('Verified armor members', dict(counts))


def report(payload):
    buf = io.StringIO()
    writer = csv.writer(buf)
    writer.writerow('系列 部位 名称 孔数 技能树与点数 生产素材与数量 各级防御 男档案 女档案'.split())
    for row in json.loads(payload[TABLE])['equipments']:
        writer.writerow([row['id'],row['part'],row['name']['chS'],row['slots'],
                         ' / '.join(f'{k}({n:+d})' for k,n in row['skills']),
                         ' / '.join(f'{k}×{n}' for k,n in row['forge_recipe']['materials']),
                         '/'.join(str(v['defense']) for v in row['levels']),
                         row['archive']['male'],row['archive']['female']])
    return buf.getvalue().encode('utf-8-sig')


def plan(dest, payload):
    mods = dest/'mods'
    base = load(dest/'test-manifest.json')
    require(base['sdk_sha256'] == SDK and MOD in base['mods'] and PLUGIN in base['nros'], MOD)
    require((mods/'load_order.txt').read_text(encoding='utf-8-sig').splitlines() == base['mods'], 'order')
    require(not (set(payload) & base['mod_files'].keys()), 'already installed')
    for k,v in base['hc84_files'].items():
        require(sha((mods/k).read_bytes()) == v,k)
    for p in mods.glob('*/romfs/nativeNX/table/equipment/**/*.json'):
        d = load(p)
        if isinstance(d,list):
            rows = d if 'armor' in p.parts else []
        else:
            rows = d.get('armor',d.get('equipments',[]) if 'armor' in p.parts else [])
        require(not any(r['id'] in IDS for r in rows), p)
    items = load(mods/(PREFIX+'table/item/hc84.json'))['items']
    require({r['id'] for r in items} == ITEMS, 'missing HC items')
    for k in payload:
        require(not any(mods.glob('*/'+k.split('/',1)[1])),k)
    files = {mods/k:v for k,v in payload.items()}
    hashes = {k:sha(v) for k,v in payload.items()}
    for name in ('launch-manifest.json','test-manifest.json'):
        path = dest/name
        doc = load(path)
        for field in ('mods','nros','sdk_sha256','quests','hc84_files'):
            require(doc[field] == base[field],field)
        doc['hc84_files'].update(hashes)
        if 'mod_files' in doc:
            doc['mod_files'].update(hashes)
        files[path] = encode(doc)
    audit = dest/'核对/锈钢龙'
    source = Path(__file__).resolve().parents[2]/'plugins/em024-03-rusted-kushala'
    files[audit/'README.md'] = (source/'README.md').read_bytes()
    files[audit/'锈钢龙防具.md'] = (source/'锈钢龙防具.md').read_bytes()
    files[audit/'锈钢龙防具.csv'] = report(payload)
    notes = dest/'测试说明.md'
    phrase = '防具尚未加入工房。'
    text = notes.read_text(encoding='utf-8-sig')
    require(phrase in text,notes)
    files[notes] = text.replace(phrase, '防具系列 20648（剑士）、20649（枪手）各五件。取得锈钢的龙壳后查看工房。'
                                '\n[防具技能与编号](核对/锈钢龙/锈钢龙防具.md) · [逐件配方](核对/锈钢龙/锈钢龙防具.csv)').encode()
    return files


def main():
    p = argparse.ArgumentParser()
    p.add_argument('stage',type=Path)
    p.add_argument('all02',type=Path)
    p.add_argument('--backup',type=Path,help='Apply once with backup. Without it, check only.')
    args = p.parse_args()
    payload = make_payload(args.stage)
    inspect(payload)
    files = plan(args.all02,payload)
    if args.backup:
        install_files(files,args.all02,args.backup)
        installed = {k:(args.all02/'mods'/k).read_bytes() for k in payload}
        require(installed == payload,'installed bytes differ')
        inspect(installed)


if __name__ == '__main__':
    main()
