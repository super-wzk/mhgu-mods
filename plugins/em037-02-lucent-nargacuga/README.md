# 月迅龙内容插件

分支 `monster-port/em037-02-lucent-nargacuga` 对应 GU 资源 `em037_02`。插件和装配工具分别位于 [plugins/em037-02-lucent-nargacuga](../../plugins/em037-02-lucent-nargacuga/) 和 [tools/em037-02-lucent-nargacuga](../../tools/em037-02-lucent-nargacuga/)。更新时请用 `em037_02_lucent_nargacuga.nro` 替换 `lucent_nargacuga.nro`，避免重复加载。

适用于 MHGU Switch 1.4 与 Forge。内容包有月迅龙战斗、古塔夜晚、普通与高难两项单怪任务、六种专属素材、月光与白影两套防具，以及 11 类共 18 把武器。

## SDK 依赖

月迅与边境插件共用同一份 `mhgu-sdk.nro`。月迅内容目录提供 `em037_02_lucent_nargacuga.nro` 和配套资源。验收使用上游 `13f2b27` 加部位耐久注册扩展 `MPS1` 构建的 SDK，包含精确斩味、MRW1 捕获及部位破坏报酬、`MonsterWorldAttack` 的 MWS1 扫掠接口。构建脚本会单独输出配套 SDK。[SDK PR #5](https://github.com/super-wzk/mhgu-mods/pull/5)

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
| `-Output` | 尚未创建的独立装配目录 |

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

本分支装配夜塔巡逻路线。地图注册号为 60，1 区路线 0、1、51 的内部地图号为 16。区域动作查表由大轰龙 Test-007 的 `0x69C258` 共用挂钩负责。它在查询时将月迅 `0x225` 的动态行映射到原版迅龙第 31 行，大轰 `0x220` 映射到第 27 行，其他物种沿用原参数。单独加载月迅 NRO 只包含地图资源修正。

已有 Test-007 的组合包直接沿用大轰插件。若集成目录仍使用 Test-006 源码，在含 `plugins/molten-tigrex/` 的仓库根目录应用[源码补丁](../../tools/em037-02-lucent-nargacuga/molten-test007-area-act.patch)，然后按大轰插件流程重建并替换其 NRO。该挂钩仅由大轰插件安装一次。

```sh
git apply --check tools/em037-02-lucent-nargacuga/molten-test007-area-act.patch
git apply tools/em037-02-lucent-nargacuga/molten-test007-area-act.patch
```

## 安装与验收

- `<Output>/romfs/nativeNX/` 是整份月迅内容。将 `romfs/` 放进独立模组目录，例如 `mods/3-em037-02-lucent-nargacuga/`。月迅 NRO 与 ARC、任务、素材和装备清单一起安装。
- `<Output>/sdk/romfs/nativeNX/plugins/mhgu-sdk.nro` 是单独输出的配套 SDK，用于验收目录的共享运行时。边境内容从配套边境包装入。
- `<Output>/assembly.json` 记录资源来源与月迅内容的 SHA-256。游戏资源和测试存档从本地输入装配。
- 用 `python tools/em037-02-lucent-nargacuga/prepare_runtime.py --help` 查看独立验收目录的装配参数。以干净存档为输入，省略 `--seed` 得到干净副本，提供对应测试种子则给副本中的六种月迅素材各放 99 份。从输出目录的 `launch.cmd` 进入。

dev12 已完成构建和资源装配，玩家反馈可进入月迅任务。完整战斗、捕获与部位报酬、工房、保存重载和边境共存按实机验收记录核对。旧 DE 存档导入单独处理。 毒棘特效使用 SDK 粒子接口。隐身、目标相机和毒棘按月迅实例维护，双月迅同场需用双怪任务验收。

新建含月迅的任务请查物种、图标和出生文件的接法。[接入说明](../../docs/lucent-registration.md) · [编号登记表](../../docs/lucent-ids.md)

「不可视的迅龙」（10011400）和高难度「星天月地」（10011501）均取消了六种月迅素材各 1 份的固定报酬。随机任务报酬、剥取、捕获和部位破坏报酬不变。

任务 10011400 和 10011501 通过 SDK 的 `register_part_scale` 分别设置部位耐久倍率 1.8 和 2.07。SDK 统一安装难度行挂钩，其他任务沿用原生倍率。
