"""Publish coverage from the actual branch bindings, not from the source catalogue alone."""
from assemble import out,mod,sha
from prepare import root,rows,w
from collections import defaultdict,Counter
import re,csv,shutil
import sys
branch=sys.argv[1:]==['--branch']
assert branch or not sys.argv[1:]
report=w/('branch-records' if branch else 'records')
report.mkdir(exist_ok=True)
native=out/'mods'/mod/'romfs/nativeNX'
bind=(root/'target/assets/bindings.rs').read_text()
attack={f+':'+i:n for f,i,n in re.findall(r'const ATTACK_DISU_([0-9]+)_([0-9]+): .*?= [(]([0-9]+),',bind)}
routes={b+':'+i:n for b,i,n in re.findall(r'const FX_([0-9]+)_([0-9]+):usize=([0-9]+)',bind)}
def write(name,records):
    records=list(records)
    with (report/(name+'.csv')).open('w',encoding='utf-8-sig',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=records[0].keys())
        writer.writeheader()
        writer.writerows(records)
    return len(records)
controllers={'62:192':'177、301 落地后散射 189','62:243':'觉醒 160，2000:7',
    '62:267':'132 跨 420 触发 1075:5','62:269':'270 到期后触发 1075:13',
    '62:289':'137 骨 17 周期效果','62:295':'140 上行特效','62:296':'140 跨 474 派生 297',
    '62:297':'526 后独立时钟，按十个偏移派生 198','62:300':'136 三个悬停点，234、236、238 依次发射 287'}
def label(key):
    if key in controllers:return '无独立判定，'+controllers[key]
    if key=='78:44':return '294 计数 10，跨族世界攻击'
    if key in ('78:49','62:298'):return '地面按 GU 49 定向击退适配 2:75，空中转 2，保留格挡'
    if key in ('62:326','62:327'):return '115 零威力，地面走 GU 轻受击分派，空中转 2'
    if key=='78:22':return '觉醒骨 36 咆哮，GU 43'
    if key in ('62:265','62:291','62:292'):return '主束跟骨，派生束固定，世界扫掠'
    if key in ('62:304','62:305','62:307','62:308','62:309'):return '旋转胶囊，独立时钟'
    if key=='62:183':return '182 触地后生成，在 127 达 678 或切片时转 184'
    if key in ('62:179','62:180'):return '骨 34 跟随，按片段与寿命释放世界扫掠'
    if key not in attack:return '待适配'
    if key=='78:36':return '原生主通道按源时钟切火冰，跨 270 换 27 同组几何，保留命中序号'
    if key.startswith('78:'):return '按片段跨点调用，特殊续期及位置待逐招核对'
    if key=='62:322':return 'HDE 扫掠与自持冰晶接触'
    if key=='62:325':return '晶体反射束，固定起点扫掠'
    if int(key[3:]) in (177,181,182,188,198,273,284,285,286,287,301,302,310,311,312,313,316,318,323):return 'SDK 世界弹体，独立 HTS 组'
    if key=='62:315':return '地面攻击，到期触发 327'
    return '世界 HDE，独立窗口'
def obj():
    for r in rows('对象参数联查'):
        key=r['族']+':'+r['子号']
        yield {'对象':key,'成品HDE':attack.get(key,''),'分支状态':label(key),**r}
assert write('对象进度',obj())==120
def sites():
    for r in rows('逐点生成规则'):
        key=r['对象']
        yield {'进度':label(key),'成品HDE':attack.get(key,''),**r}
assert write('攻击生成点',sites())==121
special={
'0:1':'按地图 62 解析 7A 到等待，场景 360 有目标走主槽 3',
'0:23':'脱战恢复白名单，片段 1 从 146 开始，目标状态按 GU 适配',
'1:4':'17 和 18 均按根 Z 扣距，猎人目标留 500 倍率单位，转 20',
'1:2':'1:10 及 0x10 警觉分支短转向 3 或 4',
'1:3':'由 1:10 进入长转向 6 或 7',
'1:10':'按角差转向，含近身大角后跳',
'1:11':'由 1:10 的近身分支内联',
'2:1':'8 下降和制动、落地并完成动作后 71、73',
'3:5':'120、41 升空、8 后退、42 前冲下降、43',
'3:7':'两轮 122 各转半周，轮间归位，退出后一次直切',
'3:12':'127 骨 16 的 186、两组 188、592 的 182→183→184',
'3:13':'21、22、23 升空后请求 3:15',
'3:14':'八路条件通往 3:16–21，随机半字在接招时保存',
'3:15':'参数 0 从 54 开始，三轮 55 和两次 61 后接 56',
'3:16':'59 转向、112 点 185 后降落',
'3:17':'60 反向转向、112 点 185 后降落',
'3:18':'14、49 达 106 转 50，跨 46 三次后接 51',
'3:19':'49 跨 106 两次后接 52、53，双层口束',
'3:20':'参数 1 先转向 15，再共用 54 起的连段',
'3:21':'参数 2 先转向 16，再共用 54 起的连段',
'3:22':'已接 48、62 和 2:1，无自然请求证据，不入池',
'3:23':'片段 2 三轮，70 和 72 后交 3:24',
'3:24':'39 限高、48 落弹、62 和降落',
'3:25':'共用 127，188 至 228 追转，不另加权重',
'3:26':'6:6 后继，片段 48 含 248 回卷候选',
'3:43':'双列 315 和 316，落地 317，315 到期转 327',
'3:44':'220 记点，238 生成 318，落地转 319',
'3:45':'参数 1，147 三晶与两次主束，含 320 至 325',
'3:46':'参数 2，147 侧晶顺序反转，含 320 至 325',
'4:0':'事件 12 地面部 1、6、7 或未达阈值，播 100',
'4:1':'事件 12 地面部 2 至 5 达二次，播 101',
'4:3':'地面部 0，111、从 24 播 105、106',
'4:4':'空中非头部，103 加速落地，104、105、106',
'4:5':'GU 31 接 108，计时结束转 109',
'4:12':'GU 32 从 111 进入 105 后计时，恢复 106、109',
'0:11':'GU 29 接 110，30 从 228 回卷，唤醒交 69',
'0:12':'GU 69 接 106、109',
'0:7':'麻痹解除 109',
'0:8':'睡眠解除 109',
'0:24':'眩晕解除 109',
'4:8':'空中头部，103 加速落地，104、105、106',
'0:3':'未锁定等待，识别后退出',
'0:6':'未锁定片段 12，识别后退出',
'4:6':'部 6 原生切断门、112、骨 51 离体子对象、剥取两次，临时物品',
'5:0':'普通至天收尾不走此路',
'5:10':'原生死亡组接 107 后提交结束',
'6:6':'75% 后合格请求，控制计数驱动与环境通道 1',
'6:7':'阶段 1 同区半血入口，131 回卷和 210 倒计时，中断控制并交回 EMC，按 816B462C 扣保护计数',
'6:8':'143 的 310 至 314、950 换相及 976 攻击，PAC 离区补演'}
def programs():
    cells=Counter(r['宏'] for r in rows('AI随机格'))
    ops=defaultdict(list)
    for r in rows('AI宏指令'):
        code=bytes.fromhex(r['字节'])
        if code[0]==5:
            ops[r['宏']].append(f"{code[1]}:{code[2]}@{int(r['偏移'])+len(code)}")
    for r in rows('AI宏分支'):
        n=r['宏']
        yield {'宏':n,'原入口':r['入口'],'静态格数':cells[n],'有目标时的路径':r['有效目标下请求顺序'],
               '请求及下一字节位置':' '.join(ops[n]),'执行入口':'Script::next → Controller::accept',
               '强制重入': ' '.join(q for q in r['所有请求'].split() if q.startswith('3:') and int(q[2:])>=30)}
assert write('AI宏派生',programs())==31
def requests():
    grouped=defaultdict(list)
    for r in rows('请求与片段联查'):grouped[r['请求']].append(r)
    macros=defaultdict(list)
    for r in rows('AI宏分支'):
        for q in set(r['所有请求'].split()):macros[q].append(r['宏'])
    for q,entries in grouped.items():
        clips=list(dict.fromkeys(x['片段'] for x in entries if x['片段']))
        objs={r['对象'] for r in rows('逐点生成规则') if r['片段'] in clips}
        state='未单列处理器，保留原表' if q not in macros or not q.startswith('3:') else '宏可达，片段结束返回调度，攻击覆盖另列'
        yield {'请求':q,'原入口':entries[0]['请求入口VA'],'宏引用':','.join(macros[q]),'分支进度':special.get(q,state),
            '原表片段索引':' '.join(clips),'片段关联已装行':' '.join(sorted(objs&attack.keys())),
            '片段关联控制器':' '.join(sorted(objs&controllers.keys())),'片段关联缺行':' '.join(sorted(objs-attack.keys()-controllers.keys()))}
assert write('动作进度',requests())==84
assert write('动作音轨',({'进度':('越界保留，不提交' if r['分类']=='越界' else '等末键，依回卷条件' if int(r['采样'])==int(r['试转长度'])-1 else '已编入，依片段跨点和混合门'),**r} for r in rows('动作音轨')))==1179
def blend_review():
    for r in rows('test002-review/混合参数与早期事件'):
        raw=int(r['表值'])
        yield {**r,'Test004常规提交':raw,'源等待':int(r['缺省更新数'])*2,'执行':'GU 原生曲线，按真实主槽和剩余量开放事件'}
assert write('混合与交接',blend_review())==97
def pac():
    import ast
    bounds={int(k):ast.literal_eval(v.replace('true','True').replace('false','False')) for k,v in
            re.findall(r'(\d+)=>&(\[.*?\]),\n',bind.split('pub fn pac_layers')[1].split('_=>&[]')[0])}
    assert len(bounds)==329
    children={r['原行'] for r in rows('test002-review/需父时钟的PAC行')}
    assert len(children)==49
    table=bytes(ast.literal_eval(re.search(r'particles",&(\[.*?\])',bind)[1]))
    for r in rows('PAC动作效果'):
        flags=int(r['标志'],16)
        route=int(routes[r['库']+':'+r['选择号']])
        items=bounds[route]
        count=int.from_bytes(table[4*route+2:4*route+4],'little')
        assert [i for a,b,*_ in items for i in range(a,b)]==list(range(count))
        yield {'成品路由':route,'主层数':count,'宽层数':sum(b-a for a,b,wide,_,_ in items if wide),'周期父行':int(r['原行'] in children),'进度':'时间表已接，02 或 10 含义待核' if flags&0x12 else '已按定义分层，方向及混合门待实测',**r}
assert write('PAC动作效果',pac())==1055
def camera_rows():
    for r in rows('test002-review/镜头反馈'):
        points={'17':'56/108/150','134':'220/282','145':('100+45i' if r['调用VA']=='0x819FF2C4' else '70+45i')}
        yield {**r,'试件跨点':points.get(r['片段'],r['必经跨点近邻']),'GU时长':2*int(r['源时长']),'方向':'相机竖向，GU 近似峰值'}
assert write('镜头反馈',camera_rows())==62
def particles():
    for r in rows('粒子发射行'):
        key=r['库号']+':'+r['选择号']
        status='有路由，运行调用与子效果另核' if key in routes else '待接'
        if key=='1023:18':status='PAC 及怒态踏地分开触发，后者按脚掌坐标与本体地高发射'
        if key in ('2000:0','2000:1'):status='冻结父层，独立子钟与释放监听'
        if key=='2000:3':status='冻结周期子层，间隔 30'
        if key in ('1023:0','1023:16','1024:13'):status='随弹体移动，落地或清场停止'
        if key in ('1023:8','1024:4'):status='179 主束，骨 34 跟随'
        if key in ('1077:29','1078:17','1078:28','1079:3'):status='攻击父效果已接子时钟'
        if key in ('1077:30','1078:18','1078:19','1078:29','1078:30','1079:4'):status='攻击对象拥有子时钟，取原间隔与寿命'
        if key in ('1075:6','1075:35'):status='265 口束或派生束，独立图层'
        if key in ('1075:40','1075:41'):status='291、322 主束，骨 34 跟随'
        if key=='1075:27':status='292、325 反射束'
        if key=='1023:10':status='179 子发射，按 1023:8 周期'
        if key in ('1023:25','1024:2','1024:16','1024:3','1025:0'):status='地面判定触发'
        if key=='1024:0':status='183 持续，转 184 或清场时停止'
        if key=='5036:0':status='五轨按模式 1 进入触发'
        if key=='5036:1':status='仅打包，无五轨调用'
        yield {'成品路由':routes.get(key,''),'进度':status,**r}
assert write('粒子发射行',particles())==1166
def code_cues():
    for r in rows('表现和挂点条件'):
        status='未逐点验收'
        if (r['效果组'],r['子号'])==('1023','18'):
            status='已接同区怒态踏地，原分支内多个时点共享一次调用'
        elif r['调用VA'] in ('0x819FF5DC','0x819FF12A'):
            status='已设跨点，仍受混合和同区门限制'
        yield {'进度':status,**r}
write('代码表现',code_cues())
write('战区五轨',({'进度':'81F092B8 插值，模式 1 触发 5036:0，离区清理',**r} for r in rows('战区五轨')))
write('场景事件',({'进度':'月面分组换色' if r['NSO']=='566' and r['网格'] in ('5','6') and r['事件'] in ('1','2') else '未逐项移植',**r} for r in rows('场景事件')))
def impact_review():
    # Assembly evidence and runtime reachability are different columns.
    src=defaultdict(list)
    for r in rows('逐点生成规则'):
        src[int(r['片段'])].append(r)
    cues=Counter(int(r['片段']) for r in rows('PAC动作效果'))
    requests=defaultdict(set)
    for r in rows('请求与片段联查'):
        if r['片段']:requests[int(r['片段'])].add(r['请求'])
    notes={
        17:'片段 17 可按距离提前切 20，检查延时判定',
        32:'78:22 威力 0，另有 62:243，不能按缺两次伤害计算',
        48:'248 为回卷候选点，按在场猎人提前退出',
        50:'每轮动作独立跨 22',
        52:'179、180 要求骨 34 及单球扫掠',
        55:'2 点受倍率和混合门限制，28 独立地面判定',
        121:'179、180 的时长随倍率换算',
        127:'两组 188 各自短路，186 独立逐点，183 另看 678 和离片',
        137:'289 半径为零，290 与 291 需分别追踪',
        142:'307 到 308 原骨 13、26 急转，区分根位移和姿势',
        143:'两对柱和两轮弹分别判断，Test-002 初版共用互斥分支',
        146:'318 在平地可能先触地，重点检查 319 和 78:52',
        147:'322 可触发 320，325 为反射束'}
    # Keep the comparison pinned when the delivery script advances.
    reference=w/'rollback/Test-002-844408b/核对'
    if not reference.exists():reference=out/'核对'
    with (reference/'攻击装配.csv').open(encoding='utf-8-sig') as stream:
        installed={r['族']+':'+r['子号'] for r in csv.DictReader(stream)}
    def desc(ids,keys):
        bound=sum(key in ids for key in keys)
        return ('无对应行' if not bound else '均有行' if bound==len(keys) else '部分有行'),bound
    for c,entries in sorted(src.items()):
        keys=[r['对象'] for r in entries]
        old,n=desc(installed,keys)
        new,m=desc(attack,keys)
        yield {'片段':c,'原请求索引':' '.join(sorted(requests[c])),'PAC行':cues[c],'原工厂调用点':len(keys),
               'Test-002初版装配':old,'Test-002初版有行点':n,'分支装配':new,'分支有行点':m,
               '分支控制器':' '.join(sorted(set(keys)&controllers.keys())), '分支缺对象':' '.join(sorted(set(keys)-attack.keys()-controllers.keys())),
               '原检查点':' / '.join(dict.fromkeys(r['点或窗口'] for r in entries)),
               '核对提示':notes.get(c,'')}
assert write('逐招判定自查',impact_review())==45
if branch:
    write('分支指纹',({'分支文件':p.name,'SHA256':sha(p)} for p in (root/'em107_disufiroa.nro',w/'em107_00.arc')))
    print(report,len(attack),len(routes))
    raise SystemExit
assert sha(native/'plugins/em107_disufiroa.nro')==sha(root/'em107_disufiroa.nro')
write('成品指纹',({'相对路径':p.relative_to(out).as_posix(),'SHA256':sha(p)} for p in sorted((out/'mods').rglob('*.nro'))+[native/'arc/enemy/em107_00.arc',native/'loc/arc/quest/q11023602.arc',native/'arc/stage/m72d/a00.arc',native/'arc/stage/m72d/a01.arc',native/'arc/stage/m72d/m72d.arc',*sorted((native/'sound/bgm').rglob('*.opus')),native/'sound/bgm/em/bgm_em107_00.stqr']))
for n in ('hooks.txt','verify-final.txt','current.txt'):
    shutil.copy2(w/'logs'/n,report/n)
shutil.copytree(report,out/'核对',dirs_exist_ok=True)
shutil.copy2(root/'README.md',out/'测试说明.md')
for version in ('003','004'):
    name=f'Test-{version}原版对照.md'
    shutil.copy2(root/name,out/name)
print(out,len(attack),len(routes),len(list(report.glob('*.csv'))))
