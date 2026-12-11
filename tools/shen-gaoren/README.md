# 砦蟹内容插件

砦蟹作为独立内容增量安装在边境和月迅龙之上。三者共用上游主线 a728e39978f145809a3e0b619b2ea269cefd115b 的 SDK。月迅内容使用 b535f368fb94d99e7ca25ab2059417c176577ef6。砦蟹使用 SPC7、MHB1、STG2、QST4、MRW1、MonsterWorldAttack 的 MWS1、道具与装备清单以及粒子接口。本次新增公用接口 0 项。

酸弹在砦蟹原生动作更新中推进。每发在攻击窗口内用一个世界攻击句柄提交扫掠，消费 GU 接触结果 2 后取消伤害接触，保留后续飞行及落地表现。装配器核对怪物 ARC 与散装 PEL 的原始内容，把 002 的三条飞行记录和六条次级记录移到 Bank::emit_tracked 读取的第 1 组，并将同一份转换结果写回两处。粒子的世界位置随 FU 采样更新。首个飞行请求记录 acid request，GU 接受粒子后可按句柄对应 acid emit、acid draw、acid submit。

Test-007 的一区实机日志已记录 acid emit，但没有对应的 acid draw。Test-008 的模型回调按月迅的做法，从 GU 已接受的粒子父对象查两个子槽，与生成器持有的对象对应后取回该发的绘制参数。玩家已确认 Test-008 酸弹可见。

砦的全图沿用 60000 单位宽的底图和各区原有锚点。当前 SDK 将七区地图放在载体槽 2，GU 的该槽全图宽 42000 单位，还带有纵向偏移。插件在砦蟹任务内把 GU 的全图投影还原到底图比例，放大图读取绘制各区底图时使用的 m01 参数。全图原有锚点来自早期移植时的估算，仍需在区间出口核对。

开场沿用原砦蟹的六阶段入场逻辑、独立 LCM 轨道 70 和 GU 原生镜头请求。在真实换区完成后接管，按原生轨道的采样进度判断完成，并在结束、重置或退出时释放。登场用曲 0x9F2，行军和五区分别用 0x9F0、0x9F1。三条序列来自 002 砦蟹怪物 ARC 中的 STQR，装配时同时提取为独立资源供原生加载。

两档红腿共用砦蟹原有的动作更新序号，每四次更新完成一次亮度变化。材质回调在同一更新内使用同一相位。普通腿保持固定亮度。

登背按 GU 的四个猎人槽分别记录落脚、随动和离背，各猎人共用同一块背部碰撞面与采集点。原生爆弹放置查询使用放置者自己的登背状态。Test-010 待确认两名猎人同时登背、独立离背和主客机上的爆弹表现。

Test-011 在 SDK 完成砦蟹初始化后，把清理接到砦蟹私有虚表的完整析构入口。该入口随后仍调用 GU 公共析构，由 SDK 按所属怪物释放扫掠对象。三首私有曲目只在任务 10011580 中重定向，终止或销毁时按所有者停止仍在播放的登场曲。

## 编号和来源

| 字段 | 分配 |
| --- | --- |
| 物种、宿主 | 0x0213、0x0013 |
| 地图、载体、分区 | 61、2、a00 至 a06 |
| 集会任务 | G★4《迫近的仙高人》，10011580 |
| 图标 | 6001，任务清单与物种登记共用 |
| 素材 | 6006–6015，依次对应旧表 3900–3909 |
| 大剑、重弩、狩猎笛 | 各类独立编号 215–217，模型键 301 |
| 天上天下天地无双刀 | 太刀编号 215，模型键 301 |

旧 C/ARM 来源为 mhgu 的 e9b480b321928d18a80a2eca81f3fb261d0c3a64 下 port-lab/fortress。登背并入 MG005-r3 持续承载修订。酸弹所用 FU 曲线来自工作区 port-lab/fortress/stage-m4/build 中的正式生成头。资源来自 MG006 独立 002 的 package_stage3/10-MHGU-SevenMonsters/romfs/nativeNX。装配清单记录源文件和最终文件的 SHA-256、SDK 构建哈希及实际编号。

## 构建

在本仓库运行以下命令。需要 Forge CLI、仓库指定的 Rust nightly、Python 和 Zig 0.14.1。Windows 构建使用月迅的工具链目录和 nightly 的 GNU host linker。

~~~powershell
$legacy = 'D:/MHGU/git-publish/mhgu'
$native = 'D:/MHGU/port-lab/mg006-independent-002/nro_port/package_stage3/10-MHGU-SevenMonsters/romfs/nativeNX'
$lucent = 'D:/MHGU/port-lab/lucent-sdk-20261211'
$toolchain = "$lucent/toolchain"
$rustBin = "$env:USERPROFILE/.rustup/toolchains/nightly-x86_64-pc-windows-gnu/lib/rustlib/x86_64-pc-windows-gnu/bin/self-contained"
$zig = 'D:/MHGU/port-lab/lucent/tools/zig-0.14.1/ziglang/zig.exe'
$icon = 'D:/MHGU/项目文档/砦蟹/icon.png'
$out = "$env:USERPROFILE/MHGU-Shen-SDK-20261211/assembly-rebuild"
./tools/shen-gaoren/build.ps1 -SourceRepo $legacy -Native $native -Output $out -Icon $icon -Zig $zig -ToolDirectories @("$toolchain/bin", $toolchain, $rustBin) -HostLinker "$rustBin/x86_64-w64-mingw32-gcc.exe"

$runner = "$lucent/runtime/Lucent-Frontier-Clean-005"
$test = "$env:USERPROFILE/MHGU-Shen-SDK-20261211/Shen-Frontier-Rebuild"
python tools/shen-gaoren/prepare_runtime.py --runtime $runner --save "$runner/save" --frontier "$lucent/frontier-202612110013" --overlay "$lucent/assembly-pr-lucent" --lucent-nro "$lucent/lucent-mws/plugins/lucent-nargacuga/lucent_nargacuga.nro" --lucent-commit b535f368fb94d99e7ca25ab2059417c176577ef6 --shen $out --output $test --frontier-label 'mhgu边境-202612110013.7z'
& "$test/launch.ps1" -CheckOnly
~~~

## 安装与恢复

1. 在运行器关闭后备份现用模组配置和存档。使用本次 SDK 基线的配置只需要新增砦蟹内容目录，把装配输出的 romfs 放到独立模组目录 4-shen-gaoren。
2. 边境自带 SDK 或仍用月迅早期的 SDK 时，将装配输出 sdk 下的 SDK 放入共享 SDK 模组目录。启用顺序为 Forge Resources、共享 SDK、边境武器及怪物、月迅、砦蟹。
3. 恢复时停用砦蟹目录。如已更换 SDK，恢复备份中的 SDK 和模组顺序。如曾在该配置下保存新装备或库存，同时恢复对应的原存档副本。

旧号库存导入独立处理。装配器只转换内容 ID 和任务资源，测试存档使用独立副本，旧库存和装备槽未导入。

## 当前候选验收

构建及装配检查使用最终 NRO 和实际边境、月迅、砦蟹资源。启动前的检查验证独立存档、加载顺序、完整文件哈希以及唯一的 SDK。玩家实机结果待记录。

1. 从集会 G★4 接任务，进营地并从出口进一区。确认实际生成砦蟹，开场动作和镜头播放、释放后开始行军。
2. 检查跨区、炮与弩炮、五区击龙枪、音乐切换和城防。确认真正的攻城动作扣城防。
3. 检查红腿与倒地、壳外观、登背持续承载、采集、主动离背和原生巨龙爆弹扣包。确认酸弹飞行、碰撞、拖尾和落地爆散。
4. 检查击杀五剥、击退与失败。用新获得的素材领取、制造、强化、装备、保存和重载。
5. 退出砦蟹任务再进一次，随后检查月迅毒棘、极吼相关入口和普通大名盾蟹。
