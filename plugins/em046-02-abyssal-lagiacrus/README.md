# 海底遗迹与三海龙 · 官方 HCM1 单机验收

[三海龙编号登记总表](../../docs/sea-dragons-ids.md) · [冥海龙编号](../../docs/abyssal-lagiacrus-ids.md) · [大海龙编号](../../docs/ceadeus-ids.md) · [皇海龙编号](../../docs/goldbeard-ceadeus-ids.md)

| 集会所任务 | 物种 | 资源 | 图标 | 起点 |
| --- | --- | --- | --- | --- |
| G4 冥海龙 10011582 | 558 | em046_02 | 6003 | 三区 |
| G4 皇海龙 10011583 | 1338 | em058_05 | 6005 | 三区 |
| ★7 大海龙 10011586 | 1082 | em058_04 | 6004 | 营地 |

三场都用地图 62。大海龙按单场讨伐处理，保留行军、破墙、击龙枪、同场破角和过场。沿用原任务的讨伐一头目标、时限、HP 和奖励。超时未击杀按 GU 失败，中止后从头开始。皇海龙独立决战。原测试档中其他插件的素材保留在副本，只有水战内容随包加载。

## 启动与操作

从新目录运行 `launch.cmd`。启动器将工作目录和 MHGU_HOME 设为本包根目录。`mhgurecomp.ini` 的 SaveLocation 指向本包 `save`。复制后移动整个验收目录前须同步此绝对路径。初次构建缓存需预留空间。保留原窗口模式、60 FPS、中文界面、按键和 `cheats/infinite-hp.txt`。测受击和力尽时确认关闭猎人补血作弊。入口限制为猎人和原生武器 0–4、6–12，无战斗随从。水下用方向键上、下升降，摇杆移动，B 回避，武器沿用现有水战输入。菜单打开时升降受原输入门控。

三组素材共 18 种，编号 6025–6042。冥海龙十二把武器为装备 225、模型 303。皇海龙 w01、03、04、10、11 为装备 226、模型 304。保留原有地图与战斗曲，装配直接取已增益的资源。

### 冥海龙大剑的显隐

冥大剑恩法克鲁斯（装备 225、模型 303）的动作号和显示号均为 1。复用旧包时需同时更新 [PWL 和两层材质动画](../../docs/abyssal-lagiacrus-ids.md#大剑蓄力层)。构建使用 LAB 下已有的 `vendor/MHGU-Definitive-Edition-main/tools/mrl_anim.py` 和 GU 的 `w00/028.arc`。实机检查工房、收刀和普通拔刀时无矩形光片，蓄力一至三档的蓝白光逐档增强，松开或被打断后光片消退。

## 冥海龙防具与组合装配

深渊系列包括剑士 1440、射手 1441，各五件，男女独立外观。每件听觉保护 +3，五件发动高级耳塞。详见[逐件编号、路径、属性和配方](../../docs/abyssal-lagiacrus-ids.md#深渊系列防具)。ARM1 扫描 `table/equipment/armor/abyssal_lagiacrus.json`，模型号由 SDK 分配。腰用皇海龙 6042，脚用月迅龙 6005。单独加载水战时无法从任务取得月迅龙素材。大地的龙神玉、灵水晶尚未登记，暂用古龙的大宝玉、纯水晶。

防具构建使用 Python 3.14、NumPy、Pillow、项目已有的 `LAB/lucent/tools`（含 gx2）和 `LAB/vendor/MHGU-Definitive-Edition-main/tools`。LAB 指向 port-lab，原盘放在 `LAB/../MH3G/MH3G HD Ver. (JP).wua`。GU 模板取输入包的 `data/romfs/nativeNX`。从 Dev05 重建时，下方 HCM1 装配器会先核对怪物资源差分，再加入防具并重新计算清单。

对已完成装配的全怪物包，使用以下增量入口。COMBINED 指向含 mods、data 和 test-manifest.json 的三海龙组合目录，DELTA 指向尚不存在的输出目录。

~~~powershell
python tools/em046-02-abyssal-lagiacrus/abyssal_armor.py --lab $env:LAB --combined $env:COMBINED --output $env:DELTA
~~~

在组合包发布暂存目录上合并 DELTA 的同名相对路径。增量包含 20 个 ARC、1 个 ARM1 清单及重算的水战 assembly.json 和组合 test-manifest.json，只适用于本次输入。若先加入皇海龙等其他防具，请以更新后的组合清单重新生成增量。无需再次执行怪物调参或复制 SDK、NRO 和存档。

进游戏后检查男女头饰与腰饰、射手手甲、染色与水下摆动，再检查跨怪生产、强化突破及保存重载。

## 装载和挂钩

使用官方 main `0f44c0a79360ea3d912150a7b3a06829c887182c`，SDK 源码无改动。加载顺序为 Forge Resources、0-mhgu-sdk、7-em046-02-abyssal-lagiacrus。只加载以下两份 NRO，禁止并装旧水战或冰麒麟直挂版。

| 成品 | SHA-256 |
| --- | --- |
| mhgu-sdk.nro | 17dffdb78fd6dcee1827e5d11d485dd9a504c8b8bad676c36f20ed7715856acc |
| em046_02_abyssal_lagiacrus.nro | 5174d70462d0675bdda56964de4af46a82e5a8acc0b5df5cfeda9a2502b8521d |

- 编号插件在 controller 就绪后安装任务准入、水战和怪物入口，再登记地图和物种。各任务要求对应物种与部位报酬就绪。怪物更新独立于猎人。冥海龙的[招式表](action-audit.md)包含疲劳空吐、二连吐雷与放电派发。
- 0x29B8E8 由过场包裹猎人帧更新。官方 SDK 仲裁 0x282DA8，在 0x2B8178 推进组 16 槽 0x81E0。五个头文件的八条恢复路径保留原动作参数，由 RETURN_TO_SLOT 和 resume 完成。受制、换区和力尽先交还 GU。行进与镜头跟随使用原控制，精确瞄准接入镜头回调，碰撞、特殊镜头输入、部分铳枪附加特效与停顿沿用 GU。攻击行、斩斧接触倍率和怪物弹体扫掠分别走公开回调与 MWS1。
- 0x3FBCB4 由本插件单独安装。ce_bind 第 22 项通过 water_outer 包住 mixed_area208_tick_hook。shell16_tick_hook 先判定水束，未接管的对象经冥海内层继续到 GU。0x48C4F0 仍供原生发射调用。0x3FBB30 和 0x3A070C 无本包挂钩。验收目录 hooks.csv 记录静态写入区间，私有虚表按实例绑定。
- 仅单机验收。packet_group 为 0，receive 为空，旧的多字段远端包保留作对照。未发送自定义动作，也未做联机验收。

## 构建与装配

在官方提交的独立工作目录加入本插件与同名工具目录。需要 cargo-forge、Zig 0.14.1、Python 和 pyelftools。下例从仓库根执行。LAB 指向 port-lab，BASE 为 Dev05 验收目录，LEDGER 为含 check_hooks.py 和 Dev05 两张 CSV 的挂钩表目录，GU_MAIN 为 GU 1.4 展开镜像，NATIVE_OUT 和 OUT 需使用新目录。

~~~powershell
$repo = (Get-Location).Path
$name = 'em046-02-abyssal-lagiacrus'
$lab = $env:LAB
$legacy = "$lab/mg006-independent-002"
$env:PYTHONPATH = "$repo/tools"
$env:ABYSSAL_NATIVE_DIR = $env:NATIVE_OUT
python "tools/$name/prepare_native.py" --legacy $legacy --output $env:NATIVE_OUT --zig (Get-Command zig).Source --include "$lab/lucent/integration/MG005-MORU-20261207/compatibility" --include "$lab/mixed-abyssal/five-rare/water/src" --include "$lab/water-combat/src" --include "$lab/water-combat/build/hm-timing-source/src"
foreach ($module in @('mhgu-sdk-runtime',$name)) {
    Push-Location "plugins/$module"
    cargo forge build --release
    Pop-Location
}
python "tools/$name/hcm_profile.py" --base $env:BASE --gu $env:GU_MAIN --source "$legacy/package/10-MHGU-SevenMonsters/romfs/nativeNX" --ledger $env:LEDGER --output $env:OUT --lab $lab
& "$env:OUT/launch.cmd" -CheckOnly
~~~

原生编译重建九个对象。装配器比对当前提交、SDK 指纹、ELF 与 NRO 代码、服务、资源表和独立存档。使用同一提交的不同工具链重建时须先核对 SDK 指纹。原始资源生成由 ceadeus.py 负责，既有 Dev05 资源装配只改两份 ARC 的槽 35 目录键，FUP 类型 0x496F8F22、272 字节和摘要必须一致。逐槽展开结果见编号模组 assembly.json。test-manifest.json 记录加载文件、依赖和测试档初始哈希。实机按冥海龙、皇海龙、大海龙顺序检查，特别关注恢复后继续选招、破角表现、过场交还和中止重进。

### 原生音频回退

GU 的 0x4D5E90、0x4D64A8、0x4D75EC 也处理其他对象。生成的挂钩表通过 native/water_audio_owner.h 先核对当前任务和已绑定的本机猎人或活跃同伴，再交给各武器处理器。未匹配时调用对应的原函数一次。每个入口首次回退记录 [WaterAudio] 及来宾 LR。回归时先检查读档和普通任务，再检查海底遗迹、厄海水陆切换时的武器音效以及回村后的声音。

### 轻重弩及装备读取回退

生成器把轻重弩收镜、发射位置和选弹的六个入口分别绑定到 native/water_weapon_owner.h。每个处理器用自己的 GU 地址回退。当前装备仅决定是否接管。发射位置仍在原调用后恢复临时姿势。命中、挂载和蹲射标志入口先确认任务及猎人归属，再读取装备。命中保留双刀与太刀同伴记录，挂载保留轻重弩与片手剑处理。三处音频入口共用装备地址检查，空命令先退回 GU。

回归时检查非水战任务、轻重弩收镜和选弹、蹲射、发射姿势及声音、双刀太刀命中和片手剑挂载。完整装配以当前包内 hooks.csv 与 test-manifest.json 为准。
