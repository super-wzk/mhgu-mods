# 砦蟹内容插件

分支 `monster-port/em019-02-shen-gaoren` 对应 GU 资源 `em019_02`。插件和装配工具分别位于 [plugins/em019-02-shen-gaoren](../../plugins/em019-02-shen-gaoren/) 和 [tools/em019-02-shen-gaoren](../../tools/em019-02-shen-gaoren/)。更新时请用 `em019_02_shen_gaoren.nro` 替换 `shen_gaoren.nro`，避免重复加载。

适用于 MHGU Switch 1.4 与 Forge。在集会所接 G★4《迫近的仙高人》，从营地出口进入一区触发砦蟹登场。内容包含独立物种、七区砦场地、攻城任务、十种素材、金刚 真和不动 真两套 G 级防具、大剑／重弩／狩猎笛各三级，以及单独登记的「天上天下天地无双刀」。

## 版本与依赖

| 组件 | 配套版本 |
| --- | --- |
| 共享 SDK | 上游主线 `a728e39978f145809a3e0b619b2ea269cefd115b` |
| 月迅龙内容 | `b535f368fb94d99e7ca25ab2059417c176577ef6` |
| 边境内容 | `202612110013` |

边境、月迅龙和砦蟹共用一份 `mhgu-sdk.nro`。砦蟹直接使用现有的物种、行为、地图、任务、破坏报酬、道具、装备和粒子接口。酸弹使用与月迅相同的 `MonsterWorldAttack` MWS1 扫掠入口。新增 SDK 接口 0 项。

分支保留月迅配套提交，复用其图标转换、资源装配和独立运行目录工具。砦蟹 Forge 入口与移植的 C/ARM 代码位于 [plugins/em019-02-shen-gaoren](../../plugins/em019-02-shen-gaoren/)，装配入口位于 [tools/em019-02-shen-gaoren](./)。运行时由砦蟹 NRO、配套资源和共享 SDK 提供功能。

## 编号和资源来源

十种素材、十把武器、任务内部引用、36 个物种资源槽及与月迅和边境的查重结果见[砦蟹编号登记表](../../docs/shen-gaoren-ids.md)。

| 字段 | 分配 |
| --- | --- |
| 物种／构造宿主 | `0x0213`／大名盾蟹 `0x0013` |
| 场地／载体／分区 | 地图 61／槽 2／`a00` 至 `a06` |
| 集会所任务 | G★4《迫近的仙高人》，`10011580` |
| 图标 | `6001`，任务清单与物种登记共用 |
| 素材 | `6006–6015`，依次对应旧表 `3900–3909` |
| 大剑、重弩、狩猎笛 | 每个武器类别使用 `215–217`，模型键 `301` |
| 天上天下天地无双刀 | 太刀编号 `215`，模型键 `301` |

旧 C/ARM 代码来自 `mhgu` 提交 `e9b480b321928d18a80a2eca81f3fb261d0c3a64` 的 `port-lab/fortress`，登背包含 MG005-r3 持续承载修订。酸弹 FU 曲线源自旧工程 `port-lab/fortress/stage-m4/build` 的正式生成头。怪物、场地、任务和武器等资源来自 MG006 独立 002 的 `package_stage3/10-MHGU-SevenMonsters/romfs/nativeNX`。用砦蟹图标原始 PNG 生成 GU TEX。

## FU 真系列防具

[十件防具的编号、素材和男女资源](../../docs/shen-gaoren-ids.md#金刚-真与不动-真)。`package.py` 的 `equipment()` 调用 [armor.py](armor.py)，复用 `port-lab/fortress/weapons/convert_models.py`、`port-lab/scan.py`、modkit 与 DE 工具。Python 需可导入 NumPy、Pillow 及上述工具依赖。执行下方构建前，在 `SHEN_SOURCE_REPO` 下准备原盘与 GU 资源。`armor-sources.json` 随仓库提供，对照 ULUS-10391 记录 PAC 索引和校验哈希。单独执行 `package.py` 时可用右列选项改路径。

| 输入 | 默认相对路径 | 选项 |
| --- | --- | --- |
| FU 美版原盘 | `Monster_Hunter_Freedom_Unite_USA_PSP-BAHAMUT.iso` | `--fu-iso` |
| 防具装配数据 | [armor-sources.json](armor-sources.json)，位于装配脚本同目录 | `--armor-survey` |
| GU 原生资源 | `MHGU-apkvision/romfs/nativeNX` | `--romfs` |

可用 `--sdk-nro` 指向同一 SDK 基线已构建的 NRO。原版任务、报酬、素材和怪物逻辑沿用现有砦蟹内容。独立测试时先从工房逐部位预览，检查头发、头饰、颈部、腰腿衔接，再制作、强化、保存并重载。

## 在 Windows 构建与装配

准备插件目录声明的 Rust nightly 和 `rust-src`、`cargo forge`、可构建 `x86_64-pc-windows-gnu` 的工具链和链接器、Python 3.12 或更新版本、Zig 0.14.1。从仓库根目录运行，先把下列环境变量设为自己的目录或文件。

| 变量 | 本地输入 |
| --- | --- |
| `SHEN_SOURCE_REPO` | 上述旧 `mhgu` 仓库的检出目录，装配器从其中的 `port-lab/lucent/integration/MOLTEN-2026-11-24/merged/tools` 读取转换工具 |
| `SHEN_NATIVE_NX` | 上述 MG006 独立 002 的 `nativeNX` 目录 |
| `SHEN_ICON_PNG` | 砦蟹图标 PNG |
| `SHEN_ZIG` | Zig 0.14.1 的可执行文件 |
| `SHEN_TOOL_BIN` | Windows GNU 构建工具所在目录，额外目录也可传给 `-ToolDirectories` |
| `SHEN_HOST_LINKER` | Windows GNU 链接器的可执行文件 |
| `SHEN_ASSEMBLY` | 尚未创建的输出目录 |

~~~powershell
./tools/em019-02-shen-gaoren/build.ps1 -SourceRepo $env:SHEN_SOURCE_REPO -Native $env:SHEN_NATIVE_NX -Icon $env:SHEN_ICON_PNG -Zig $env:SHEN_ZIG -ToolDirectories @($env:SHEN_TOOL_BIN) -HostLinker $env:SHEN_HOST_LINKER -Output $env:SHEN_ASSEMBLY
~~~

- `romfs/` 包含完整砦蟹内容，包括 `em019_02_shen_gaoren.nro`、任务、怪物、场地、特效、装备和素材清单。
- `sdk/romfs/nativeNX/plugins/mhgu-sdk.nro` 是配套共享 SDK。
- `assembly.json` 记录源资源与最终文件 SHA-256、SDK 提交与 NRO 哈希以及实际编号。

需要排查动作、骨骼或逐击状态时，可在构建前设置 `$env:SHEN_NATIVE_TRACE = '1'`，启用原有的逐帧与逐击调试记录。

## 安装与恢复

1. 备份现用模组配置和存档，把砦蟹装配输出的 `romfs/` 放进独立目录，例如 `mods/4-em019-02-shen-gaoren/`。
2. 用装配输出的 SDK 更新共享 SDK 目录，保留一份启用的 `mhgu-sdk.nro`。按 Forge Resources、共享 SDK、边境、月迅龙、砦蟹的顺序加载。
3. 恢复时停用砦蟹模组，按备份恢复 SDK 和加载顺序。若已用砦蟹内容写入装备或素材，也恢复对应的原存档副本。

独立验收目录从现有 Recomp 运行目录和测试存档副本装配。将 `SHEN_BASE_RUNTIME` 指向含 Forge Resources、`mhgurecomp.ini` 和 `data/exefs`、`data/romfs` 的基准运行目录，`SHEN_TEST_SAVE` 指向含 `save_0/system` 的存档目录，`SHEN_FRONTIER` 指向解压后的配套边境包，`SHEN_LUCENT_OVERLAY` 指向月迅资源装配目录，`SHEN_LUCENT_NRO` 指向配套月迅 NRO，`SHEN_TEST_RUNTIME` 指向尚未创建的目录。[月迅装配说明](../../plugins/em037-02-lucent-nargacuga/README.md)

~~~powershell
python tools/em019-02-shen-gaoren/prepare_runtime.py --runtime $env:SHEN_BASE_RUNTIME --save $env:SHEN_TEST_SAVE --frontier $env:SHEN_FRONTIER --overlay $env:SHEN_LUCENT_OVERLAY --lucent-nro $env:SHEN_LUCENT_NRO --lucent-commit b535f368fb94d99e7ca25ab2059417c176577ef6 --shen $env:SHEN_ASSEMBLY --output $env:SHEN_TEST_RUNTIME --frontier-label 'mhgu边境-202612110013.7z'
& "$env:SHEN_TEST_RUNTIME/launch.cmd" -CheckOnly
~~~

检查通过后，从输出目录的 `launch.cmd` 启动。独立存档位于同目录的 `save/`。旧号库存导入独立处理，装配流程只复制传入的存档。

## 当前验收

Test-008 实机已确认从营地进一区生成砦蟹，酸弹飞行可见。Test-014 在 Test-013 的兼容修订上优化本体和酸弹更新。身体碰撞表在资源绑定变化时完整校验，原生重置后继续恢复肉质指针。默认关闭高频调试记录。酸弹在同一次更新内共用玩家区域，只计算当前模型实际读取的旋转轴。

酸弹飞行由砦蟹动作更新推进。攻击窗口内，每发使用一个世界攻击句柄提交扫掠，消费 GU 的命中结果后取消伤害接触，继续更新飞行和落地表现。绘制参数按月迅已验收的做法，从 GU 接受的粒子父对象与子槽匹配回该发。迁移同类弹体时沿用当前 SDK 中已验收的生成、绘制与释放路径。

红腿的两档亮度随砦蟹动作更新脉动，普通腿保持固定亮度。登背按 GU 的四个猎人槽分别追踪落脚、随动和离背，共用背部碰撞面和采集点。巨龙爆弹读取放置者自己的登背状态。小地图全图按旧砦底图比例校正，区间出口仍需核对原有锚点。

Test-013 把伤害函数入口 `0x9D6F8` 留给主线 SDK。砦蟹在五个 GU 命中调用点读取当时的身体碰撞记录，再调用当前的伤害入口，用返回的有效伤害推进四腿各自的累计。SDK 在原入口按物种分发霸种冥雷龙的逐击回调。Test-013 的本地组合仍使用边境包 `202612110013`，霸种冥雷龙的合包实机验收待补。

Test-016 沿用月迅的装配方式，将砦蟹 ARC 内的 `actiontune` 打包到第 35 槽继承的大名盾蟹资源键。旧装配保留了 `_02` 键，GU 查找 `_00` 键失败，在武器碰撞扫描前跳过了砦蟹。两份 FUP 载荷逐字节相同，装配时核对其类型和 SHA-256。

Test-016 优先检查一区近战和远程命中、单腿累计变红，以及砦蟹换区后能否继续命中。其余共存验收项目如下。

1. 从柜台接任务，核对图标、一区登场与镜头释放、行军、区间出口及小地图箭头。
2. 检查红腿脉动、倒地、壳破坏及酸弹单次结算、落地爆散和退出后的清理。
3. 检查两名猎人登背后持续随动、分别离背，验证采集及原生巨龙爆弹扣包、附着与爆炸。
4. 验证炮、弩炮、击龙枪、城防与任务结算。用本任务素材走通领取、制造、强化、装备、保存和重载。
5. 退出后重进砦蟹任务，再检查月迅毒棘、极吼入口与普通大名盾蟹。
