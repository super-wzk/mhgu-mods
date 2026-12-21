# 月迅龙内容插件

## mods5.0 Fix53 兼容更新

普通任务改为 10011509。打包时仍读取来源任务 11400，生成新任务档案、报酬与补给键。10011501 和联动任务 10011502 的判断保留。清理本插件旧输出后重新打包，避免仍发布 10011400。

分支 `monster-port/em037-02-lucent-nargacuga` 对应 GU 资源 `em037_02`。插件和装配工具分别位于 [plugins/em037-02-lucent-nargacuga](../../plugins/em037-02-lucent-nargacuga/) 和 [tools/em037-02-lucent-nargacuga](../../tools/em037-02-lucent-nargacuga/)。更新时请用 `em037_02_lucent_nargacuga.nro` 替换 `lucent_nargacuga.nro`，避免重复加载。

适用于 MHGU Switch 1.4 与 Forge。内容包有月迅龙战斗、古塔夜晚、普通与高难两项单怪任务、六种专属素材、月光与白影两套防具，以及 11 类共 18 把武器。

## SDK 依赖

月迅使用边境 0642 发行运行时。所有内容共用一份官方 SDK。装配工具核对 SDK SHA-256。部位耐久见[任务难度记录](../../docs/lucent-difficulty.md)。

## CommonLarge 行为与装配

CL10 使用 0642 发行 SDK。插件在 [ActionControl.c](native/ActionControl.c) 按实例独立接纳和推进动作，打断、换区或重复同一招时使旧动作失效。动作组槽及参数见 [ActionPlan.h](native/ActionPlan.h)，配套脚本由 [common_large.py](common_large.py) 从已核对的本地输入生成。装配时核对变更成员的输入和输出哈希。插件与怪物 ARC 一起更新，避免混用旧命令表。

[联合版挂钩](hooks.csv) · [验收版指纹与私有槽](build-manifest.json)。指纹对应实测包，重新编译时工具链、源文件换行和生成的源码指纹会影响 NRO 哈希。游戏档案、NRO、存档和日志不入库。

任务号通过 SDK 场景接口读取。高难任务 10011501 在 0xBD260 写入前过滤负向耐力变化。相机资格由月迅私有槽 241 在原始判断后处理，隐身状态按实例恢复。宏 188 与另外 13 处脚本条件由原生指令读取实例变量。

## 目录

| 路径 | 用途 |
| --- | --- |
| [src/](src/) | Forge 入口、SDK 注册、怪物资源槽及原生调用桥 |
| [native/](native/) | 复用的 C/ARM 战斗实现，包括隐身、目标相机、发棘与资源清理 |
| [icon-tool/](icon-tool/) | 将月迅图标 PNG 转成 GU TEX |
| [package.py](package.py) | 生成编译期注册数据并装配 ARC、任务、道具和装备清单 |
| [armor.py](armor.py) | 从 MH3G Cafe v96 读取防具数据和模型，装配两套 SDK 防具及男女部位档案 |
| [source-provenance.json](source-provenance.json) | 原移植源码对应关系 |
| [tools/em037-02-lucent-nargacuga/](../../tools/em037-02-lucent-nargacuga/) | 构建、装配独立运行目录和玩家启动脚本 |

## 构建

从仓库根目录运行 `tools/em037-02-lucent-nargacuga/build.ps1`。需要 Rust nightly、`rust-src`、`cargo forge`、Windows GNU 目标及链接器、Zig 0.14.1，以及安装了 NumPy 和 Pillow 的 Python。可用 `-Python`、`-ToolDirectories`、`-HostLinker` 指定本地工具。

| 参数 | 本地输入 |
| --- | --- |
| `-SourceRepo` | 原月迅项目源码根目录，转换工具对应提交 `e9b480b321928d18a80a2eca81f3fb261d0c3a64` |
| `-Native` | 正式 V4 的 `nativeNX` |
| `-Romfs` | GU 原版的 `nativeNX` |
| `-Mt022` | 正式 MT022 的 MH4P 载荷文件 |
| `-Icon` | 月迅图标 PNG |
| `-Zig` | Zig 0.14.1 可执行文件，默认读取 `LUCENT_ZIG` |
| `-OfficialSdk` | 边境 0642 的 mhgu-sdk.nro，SHA-256 为 f435901226944cfbd56effeeee516c38b62a8736301e0a4a4f18cd83b3277dd3 |
| `-Output` | 尚未创建的独立装配目录 |

### 月迅龙斩斧

月蚀斩击斧（180）与七星剑斧【开阳】（181）共用模型 300。针对进入剑模式后外观不变的反馈，装配时改用 GU 原版迅龙斩斧的网格和骨骼，保留月迅龙材质、贴图及动作配置。更新已有组合包时需重新装配并替换 `arc/weapon/lucent/w08/model.arc`。剑刃展开和复位尚未实机验证。

### 月光和白影

月光（剑士）使用系列 ID **1430**，白影（射手）使用 **1431**。男女共用编号，每个系列分五个部位，模型号由 SDK 动态分配。[十件防具的部位编号和资源路径](../../docs/lucent-ids.md#月光与白影防具)

防具装配使用 Python 3.14 的 `compression.zstd`，需要在 `<SourceRepo>/MH3G/` 放置原版 Cafe v96 WUA。复用 `port-lab/lucent/tools/` 的 WUA、ARC 和 GX2 贴图读取工具，以及 `port-lab/vendor/MHGU-Definitive-Edition-main/tools/` 的 MOD 和 TEX 转换工具。装配时从原盘读取 RPX 和 20 份部位 ARC。

游戏使用 `table/equipment/armor/lucent.json` 和 `arc/lucent/armor/`。仅更新防具时，将增量中的 `romfs/` 合并到现有月迅内容目录。已校验哈希的独立测试目录请直接使用新装配版。

| 系列 | 适用 | 单件 Lv1 至 Lv6 防御 | 全套技能 |
| --- | --- | --- | --- |
| 月光 | 剑士 | 128、134、140、148、156、166 | 锋利度等级+1、挑战者+1、无畏、剥取名人、霉运 |
| 白影 | 射手 | 76、80、84、89、94、100 | 装填数UP、挑战者+1、无畏、剥取名人、霉运 |

两套均为稀有度 10，每件 12,760z，手 2 孔、腰 3 孔。技能点、耐性和孔位来自原盘。防御取 GU 金银火龙 Z 之间的数值，强化按其铠玉进度，后期另用月迅素材。生产沿用 [月光](https://w.atwiki.jp/mh3g/pages/364.html) 与 [白影](https://w.atwiki.jp/mh3g/pages/561.html) 的原版配方。头部的 2 个灵水晶暂由 2 个纯水晶代替，灵山龙接入后检查 `armor.py` 中的 `QUARTZ`。

原版网格、蒙皮和主贴图搭配 GU 迅龙 X 材质及头饰物理，默认染色采用 GU 相近色。实机重点核对男女款头发和面部显示、转身时头饰和腰部、染色、工房生产强化、混搭和保存重载。

### 夜塔巡逻

地图 50 使用载体 16，1 区有路线 0、1、51。编译前在 PowerShell 指定巡逻查询安装方，组合中只允许一份 0x69C258。

- 仅装月迅时设置 $env:LUCENT_PATROL_OWNER = 'lucent'，由月迅查询巡逻行 31。
- 与大轰合装时设置 $env:LUCENT_PATROL_OWNER = 'molten'（默认），由大轰统一查询两只怪物的巡逻行。

双怪任务 10011502 由大轰龙插件登记。组合时在同一官方运行时下各加载一份编号插件和配套资源。月迅仅对 10011501 应用高难等待、耐力和毒棘加成。双怪中按物种启用隐身与毒棘，沿用双怪任务自己的难度行。

## 安装与验收

- `<Output>/romfs/nativeNX/` 是整份月迅内容。将 `romfs/` 放进独立模组目录，例如 `mods/5-em037-02-lucent-nargacuga/`。月迅 NRO 与 ARC、任务、素材和装备清单一起安装。
- `<Output>/sdk/romfs/nativeNX/plugins/mhgu-sdk.nro` 是官方运行时副本。已有同一份运行时的组合目录只装月迅内容。
- `<Output>/assembly.json` 记录资源来源与月迅内容的 SHA-256。游戏资源和测试存档从本地输入装配。
- 用 `python tools/em037-02-lucent-nargacuga/prepare_runtime.py --help` 查看独立验收目录的装配参数。以干净存档为输入，省略 `--seed` 得到干净副本，提供对应测试种子则给副本中的六种月迅素材各放 99 份。从输出目录的 `launch.cmd` 进入。

默认仅装 Forge Resources、官方 SDK 和月迅。按需选装边境内容，以下示例选取四组。省略 --frontier 和 --mods 可装配独立版。两个版本都从 --overlay 下读取已核对的 SDK。先在新目录运行 launch.cmd -CheckOnly 核对装配。

~~~powershell
python tools/em037-02-lucent-nargacuga/prepare_runtime.py --runtime $Runtime --save $Save --overlay $Output --output $Profile --frontier $Bundle --mods 1-frontier-weapons 2-frontier-monsters 3-frontier-maps 4-xr-weapons
~~~

新建含月迅的任务请查物种、图标和出生文件的接法。[接入说明](../../docs/lucent-registration.md) · [编号登记表](../../docs/lucent-ids.md)

「不可视的迅龙」（10011509）和高难度「星天月地」（10011501）均取消了六种月迅素材各 1 份的固定报酬。随机任务报酬、剥取、捕获和部位破坏报酬不变。

两份单怪任务均保留 selector 2 的第 3 行，部位倍率为 0.95。首部位首次与重置均为 171，普通任务旧值 324，高难旧值 372。实机重点核对连续硬直、尾破与倒地频率。
