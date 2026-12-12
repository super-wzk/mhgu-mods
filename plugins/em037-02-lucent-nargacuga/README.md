# 月迅龙内容插件

分支 `monster-port/em037-02-lucent-nargacuga` 对应 GU 资源 `em037_02`。插件和装配工具分别位于 [plugins/em037-02-lucent-nargacuga](../../plugins/em037-02-lucent-nargacuga/) 和 [tools/em037-02-lucent-nargacuga](../../tools/em037-02-lucent-nargacuga/)。更新时请用 `em037_02_lucent_nargacuga.nro` 替换 `lucent_nargacuga.nro`，避免重复加载。

适用于 MHGU Switch 1.4 与 Forge。内容包有月迅龙战斗、古塔夜晚、普通与高难两项单怪任务、六种专属素材，以及 11 类共 18 把武器。

## SDK 依赖

月迅与边境插件共用同一份 `mhgu-sdk.nro`。月迅内容目录提供 `em037_02_lucent_nargacuga.nro` 和配套资源。验收使用上游 `13f2b27` 加部位耐久注册扩展 `MPS1` 构建的 SDK，包含精确斩味、MRW1 捕获及部位破坏报酬、`MonsterWorldAttack` 的 MWS1 扫掠接口。构建脚本会单独输出配套 SDK。[SDK PR #5](https://github.com/super-wzk/mhgu-mods/pull/5)

## 目录

| 路径 | 用途 |
| --- | --- |
| [src/](src/) | Forge 入口、SDK 注册、怪物资源槽及原生调用桥 |
| [native/](native/) | 复用的 C/ARM 战斗实现，包括隐身、目标相机、发棘与资源清理 |
| [icon-tool/](icon-tool/) | 将月迅图标 PNG 转成 GU TEX |
| [package.py](package.py) | 生成编译期注册数据并装配 ARC、任务、道具和装备清单 |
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

## 安装与验收

- `<Output>/romfs/nativeNX/` 是整份月迅内容。将 `romfs/` 放进独立模组目录，例如 `mods/3-em037-02-lucent-nargacuga/`。月迅 NRO 与 ARC、任务、素材和装备清单一起安装。
- `<Output>/sdk/romfs/nativeNX/plugins/mhgu-sdk.nro` 是单独输出的配套 SDK，用于验收目录的共享运行时。边境内容从配套边境包装入。
- `<Output>/assembly.json` 记录资源来源与月迅内容的 SHA-256。游戏资源和测试存档从本地输入装配。
- 用 `python tools/em037-02-lucent-nargacuga/prepare_runtime.py --help` 查看独立验收目录的装配参数。以干净存档为输入，省略 `--seed` 得到干净副本，提供对应测试种子则给副本中的六种月迅素材各放 99 份。从输出目录的 `launch.cmd` 进入。

dev12 已完成构建和资源装配，玩家反馈可进入月迅任务。完整战斗、捕获与部位报酬、工房、保存重载和边境共存按实机验收记录核对。旧 DE 存档导入单独处理。 毒棘特效使用 SDK 粒子接口。隐身、目标相机和毒棘按月迅实例维护，双月迅同场需用双怪任务验收。

新建含月迅的任务请查物种、图标和出生文件的接法。[接入说明](../../docs/lucent-registration.md) · [编号登记表](../../docs/lucent-ids.md)

任务 10011400 和 10011501 通过 SDK 的 `register_part_scale` 分别设置部位耐久倍率 1.8 和 2.07。SDK 统一安装难度行挂钩，其他任务沿用原生倍率。
