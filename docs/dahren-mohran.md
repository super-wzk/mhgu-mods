# 豪山龙 · Dah'ren Mohran

[沙船插件](../plugins/em013-06-jhen-mohran/README.md) · [任务表](../plugins/em013-06-jhen-mohran/romfs/nativeNX/table/quest/dahren.json) · [物种注册](../plugins/em013-06-jhen-mohran/src/lib.rs) · [生成器](../tools/em013-06-jhen-mohran/dahren.py)

## 身份与装载

| 物种 | GU 资源名 | MonsterKind | 十进制 | 任务 | 地图 | 图标 |
|---|---|---|---:|---:|---:|---:|
| 峯山龙 | em013_06 | 0x060D | 1549 | 10011498 | 56 | 6066 |
| 灵山龙 | em013_07 | 0x070D | 1805 | 10011499 | 57 | 6067 |
| 豪山龙 | em013_08 | 0x080D | 2061 | 10011497 | 68 | 6068 |

MH4U v1.1 的 em046 和 m06 是豪山龙的源数据。GU 冥海龙 em046_02 保留原身份。集会所 G★4《劈开沙海的古战艇》由公会会长委托，仅讨伐。船舱 0、甲板 1、决战 2，战斗沿用 m10707 的常规路线。未纳入剧情事件 0/6、击退结算或无自然选招依据的 0307、0308。

沿用一份沙船 NRO。双龙早期输入模板使用 66、67，All-02 的实际注册、C 运行时、任务表与场景 CRC 使用 56、57。三项入口不互换任务或地图。豪山龙使用独立资源键 `em013_08`、`m68d` 和 `bgm_dh68`。

| 接口 | 豪山龙的使用方式 |
|---|---|
| CommonLarge | 任务与实例匹配后绑定私有槽 1、6、118、125、132、187、188、213。保留原销毁与非目标回退 |
| BBG1 | 主线 SDK 独占 0x4E60D4。船战 0x0D68，决战 0x0D69，决战击龙枪命中并接纳 10/136 后 0x0D6A。铜锣 10/138 不切英雄曲 |
| MSS | 保留水战 0x4D74F8 与沙船 0x4D7504。查询 100 按同区分支，再按请求行判断异区播放资格 |
| MRW1 | SDK 0x3A3874，等级 4，条件 20、30、40、50 对应角、前鳍、喷气孔、两前肢共用。GU 0x9D458 在实例上判重 |
| MWS1 / PUR1 | 沿用沙船弹体和粒子释放观察。沙船全局入口维持 61 个，无新增入口、私有槽或公共 SDK 改动 |

## 素材与报酬

[物品](../plugins/em013-06-jhen-mohran/romfs/nativeNX/table/item/dahren.json) · [共用玉](../plugins/em013-06-jhen-mohran/romfs/nativeNX/table/item/jhen.json) · [破坏报酬](../plugins/em013-06-jhen-mohran/src/dahren_rewards.rs) · [采掘与剥取](../plugins/em013-06-jhen-mohran/native/dahren_loot.h)

任务 A、B 奖池取 4U G 位 m01012，保留原表混入的上位素材。背部普通采掘、第五点、口内、本体依次对应 1071、1079、1075、183。本体表写入 `hagi_s4_em013_08`。6124 和 6125 沿用双龙编号，6147 留给既有存档。新增 G 位四件为 6149–6152。

| ID | 物品 |
|---:|---|
| 6124 | 大地的龙神玉 |
| 6125 | 大地的龙玉 |
| 6140 | 豪山龙的坚岩壳 |
| 6141 | 豪山龙的红鳞 |
| 6142 | 豪山龙的上红鳞 |
| 6143 | 豪山龙的锐牙 |
| 6144 | 豪龙岩 |
| 6145 | 豪山龙的甲壳 |
| 6146 | 豪山龙的硬腕甲 |
| 6147 | 豪龙的角 |
| 6148 | 豪山龙的腕甲 |
| 6149 | 豪山龙的重岩壳 |
| 6150 | 豪山龙的重红鳞 |
| 6151 | 豪山龙的重牙 |
| 6152 | 豪山龙的重腕甲 |

## 工房

仅 R9 终阶直接生产。武器 ID 按类别区分，模型目录按武器种类隔离。片手剑只取原作普通分支 059。配方用 GU 物品编号，征服之证与 G 分别映射 1774、1775。

| 类别 | 武器 | ID | 模型 | 攻击 | 会心 | 水 | 防御 | 孔 | 生产素材 |
|---|---|---:|---:|---:|---:|---:|---:|---:|---|
| [w01](../plugins/em013-06-jhen-mohran/romfs/nativeNX/table/equipment/dahren/w01.json) | 豪崇剑【八重垣】 | 242 | 322 | 280 | 25% | 40 | 25 | 1 | 6151 × 3、6152 × 5、6124 × 1、1430 × 1 |
| [w02](../plugins/em013-06-jhen-mohran/romfs/nativeNX/table/equipment/dahren/w02.json) | 豪破锤【倭抚子】 | 242 | 322 | 290 | 20% | 46 | 25 | 0 | 6152 × 2、6149 × 8、6124 × 1、1553 × 1 |
| [w04](../plugins/em013-06-jhen-mohran/romfs/nativeNX/table/equipment/dahren/w04.json) | 豪岩弩【永劫】 | 242 | 322 | 330 | 20% | — | 30 | 0 | 6149 × 6、6150 × 6、6124 × 1、1774 × 3 |
| [w07](../plugins/em013-06-jhen-mohran/romfs/nativeNX/table/equipment/dahren/w07.json) | 豪斩刀【大穴牟迟】 | 242 | 322 | 300 | 10% | 50 | 25 | 0 | 6150 × 5、6151 × 5、6124 × 1、1774 × 3 |
| [w08](../plugins/em013-06-jhen-mohran/romfs/nativeNX/table/equipment/dahren/w08.json) | 豪峻剑斧【山津见】 | 242 | 322 | 300 | 0% | 44 | 25 | 2 | 6151 × 6、6149 × 6、6152 × 6、1775 × 3 |
| [w09](../plugins/em013-06-jhen-mohran/romfs/nativeNX/table/equipment/dahren/w09.json) | 豪嵩铳枪【天津日高】 | 242 | 322 | 290 | 25% | 30 | 20 | 1 | 6151 × 4、6149 × 4、6152 × 8、1601 × 1 |
| [w10](../plugins/em013-06-jhen-mohran/romfs/nativeNX/table/equipment/dahren/w10.json) | 豪岭弓【玉祖命】 | 242 | 322 | 290 | 0% | 30 | 0 | 1 | 6151 × 4、6149 × 8、6124 × 1、1775 × 3 |
| [w14](../plugins/em013-06-jhen-mohran/romfs/nativeNX/table/equipment/dahren/w14.json) | 豪溜盾斧【绵津见】 | 242 | 322 | 300 | 10% | 40 | 20 | 2 | 6151 × 3、6152 × 6、6144 × 6、6124 × 1 |

[防具表](../plugins/em013-06-jhen-mohran/romfs/nativeNX/table/equipment/armor/dahren.json)以系列与部位组合定位。部位 0–4 为头、胸、腕、腰、脚。男女原档分别用 m、f。

| 系列 ID | 名称 | 穿戴 | 4U 模型 | GU 防御 |
|---:|---|---|---:|---|
| 6708 | 残阳 | 男剑士 | 342 | 107–145 |
| 6709 | 常磐 | 女剑士 | 342 | 107–145 |
| 6710 | 东云 | 男射手 | 343 | 61–85 |
| 6711 | 八千代 | 女射手 | 343 | 61–85 |

保留原始技能点、耐性、孔位和基础防御。4U「不动」按本项目选择映射到 GU 技能树 193「铁壁」，每套 10 点。强化增量与铠玉沿用沙船双龙方案。头发显示沿用 GU 354 模板，需按发型检查穿插。

## 本地构建

分支基于双龙提交 `07f7f340` 和主线 SDK `906780cd`。仅编译 NRO 可直接使用库内 C、Rust、头文件与原有工具链。需要 Cargo Forge、ARMv7 目标和 Zig 0.14.1。在仓库根目录执行以下命令，`MHGU_PORT_LAB` 指向本地工具链目录。

```powershell
$env:DAHREN_BUILD = Join-Path $env:TEMP 'mhgu-dahren-build'
powershell -NoProfile -ExecutionPolicy Bypass -File tools/em013-06-jhen-mohran/build.ps1 -Lab $env:MHGU_PORT_LAB
```

重新生成资源需要本机自备的 MH4U v1.1 解包、GU 原版、4U 调查表和转换器、双龙的 WR06 历史模板及 BBG1 All-02 装备参考。将 `MHGU_ROOT` 设为这些输入的工作根目录。目录布局在 [dahren.py](../tools/em013-06-jhen-mohran/dahren.py) 和 [dahren_gear.py](../tools/em013-06-jhen-mohran/dahren_gear.py) 开头定义。仓库保留配置和生成代码，新增的游戏档案、音乐、解包文件、存档与安装包均留在本地。单独检出分支无法生成缺失的原作输入。

```powershell
python tools/em013-06-jhen-mohran/dahren_camera.py
python tools/em013-06-jhen-mohran/dahren.py
python tools/em013-06-jhen-mohran/dahren_gear.py --models
```

资源脚本会重写本插件的生成头文件和资源表，完成后重新编译。合入时将 `port-lab/dahren-1215/build/romfs/nativeNX` 和 `build/gear/out` 下的豪山龙资产及配套表合到同一沙船目录，保留其他物种和其他插件的文件，替换原沙船 NRO。勿加载第二份沙船插件。

## 验证记录

- All-02 与 DH02 离线核对各 9,976 个文件、34 个任务、29 个 NRO、18 个安装方、773 个全局区间。相对 All-02 无新增、移除、改绑或覆盖变化。双龙 19 个场景对象 CRC 均匹配相应成品地图。
- 玩家回归建议按峯山龙 → 豪山龙 → 灵山龙以及水战 → 豪山龙检查。关注船舱、甲板、岩柱、换区与重进、BGM、报酬和工房实际扣料。保留原生黑龙回退。此次分支没有操作游戏。
- 4U 岩柱准备声 220 的额外抑制条件仍待核实，源骨 37 的跟随音仍需实听。
