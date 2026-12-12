import csv,sys
from pathlib import Path
root=Path(__file__).resolve().parents[5]
tables=root/'项目文档/挂钩表'
def rows(f):return list(csv.reader(f.open(encoding='utf-8-sig')))
head,*data=rows(tables/'Moru-Test-001.csv')
water=[v for v in rows(tables/'Ceadeus-Water-Dev03.csv')[1:] if v[0]=='abyssal_water']
old=rows(root/'项目文档/冰麒麟/Oroshi-旧DLL入口预检.csv')[1:]
shared={0x48c4f0:'water item_post_hook / moru / oroshi shell_post',
        0x3fbcb4:'water mixed_area208_tick_hook + Ceadeus / oroshi shell_step',
        0x70028:'molten_boundary_3 / oroshi psl_post, preserve caller SP',
        0x6ff74:'moru hook_uenemy_post_pel / oroshi post_efx'}
for v in water:
    if int(v[1],16)!=0x48c4f0:data.append(v)
for v in data:
    n=int(v[1],16)
    if n in shared:v[:]=['mhgu-sdk',v[1],8,'函数','MSE1 tail dispatch','shared_entries.rs',shared[n]]
    elif n in (0x129958,0x4bfea4,0x4c0324):v[6]+=' 麒麟Z使用装备清单'
    elif n==0x3fbed0:v[6]+=' oroshi calls only, GU fallback'
for v in old:
    if int(v[1],16) not in shared.keys()|{0x129958,0x4bfea4,0x4c0324}:
        data.append(['oroshi_kirin',v[1],8,'函数',v[4],'em011-01-oroshi-kirin/src/native_hooks.rs','0x010B only'])
path=Path(__file__).with_name('Oroshi-Test-001.csv')
with path.open('w',encoding='utf-8-sig',newline='') as f:
    csv.writer(f).writerows([head]+sorted(data,key=lambda v:int(v[1],16)))
print('hooks',len(data),'water',len(water))
