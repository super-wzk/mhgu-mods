# 砦蟹官方主线验收包

适用于 MHGU Switch 1.4 与 Forge。到集会所接 G★4《迫近的仙高人》（10011580），由营地进入一区。砦蟹物种为 0x0213，地图为 61。装备、素材和防具 1432／1433 见[编号登记表](../../docs/shen-gaoren-ids.md)。

| 组件 | 来源 |
| --- | --- |
| 官方 SDK 与运行时 | `0f44c0a79360ea3d912150a7b3a06829c887182c` |
| 官方源码本次构建的 SDK SHA-256 | `86da871a285596911cb952b5716050c020fabbdd4fc7482e05f731b1b2f83c43` |
| 砦蟹编号分支迁移源 | `7c06e9c9cd5bb2caaff55c1d51d0b13c7474911e` |

本包由 GU 负责选曲、音序和结算音乐。砦蟹仍以 LCM 70 接入 GU 登场镜头，使用现有 SDK 的 MWS1 提交酸弹扫掠。

## 构建与装配

准备插件指定的 Rust nightly 与 `rust-src`、`cargo forge`、Zig 0.14.1、Python 3.12 或更新版本，以及 NumPy、Pillow 和旧工作区转换工具所需的依赖。

| 输入 | 内容 |
| --- | --- |
| `SHEN_SOURCE_REPO` | 旧 `mhgu` 工作区，包含 GU 1.4 原生 NSO、GU 资源和转换工具 |
| `SHEN_NATIVE_NX` | MG006 独立 002 的 `package/10-MHGU-SevenMonsters/romfs/nativeNX` |
| `SHEN_ICON_PNG`、`SHEN_ICON_TEX` | 砦蟹图标原图和对应的 GU TEX，可复用此前图标转换产物 |
| `SHEN_LUCENT_FORMATS` | 编号源分支里 `plugins/em037-02-lucent-nargacuga/package.py`，提供旧载体的解码器 |
| `SHEN_ZIG`、`SHEN_TOOL_BIN` | Zig 可执行文件和 Forge 工具目录 |
| `SHEN_ASSEMBLY` | 新建的装配输出目录 |

```powershell
./tools/em019-02-shen-gaoren/build.ps1 -SourceRepo $env:SHEN_SOURCE_REPO -Native $env:SHEN_NATIVE_NX -Icon $env:SHEN_ICON_PNG -IconTex $env:SHEN_ICON_TEX -LucentFormats $env:SHEN_LUCENT_FORMATS -Zig $env:SHEN_ZIG -ToolDirectories @($env:SHEN_TOOL_BIN) -Output $env:SHEN_ASSEMBLY
```

单独运行 `package.py` 可用 `--sdk-nro` 指定与上表同哈希的 NRO。防具装配默认读取工作区内的 `Monster_Hunter_Freedom_Unite_USA_PSP-BAHAMUT.iso` 和 `MHGU-apkvision/romfs/nativeNX`。可用 `--fu-iso`、`--romfs` 和 `--armor-survey` 修改输入。防具载荷须符合随附的 [ULUS-10391 来源表](armor-sources.json)。

装配输出包括 `romfs/`、`sdk/romfs/nativeNX/plugins/mhgu-sdk.nro` 和 `assembly.json`。清单记录每个输入和成品 SHA-256，及成品怪物 ARC 的 51 槽路径、类型与载体核对结果。

## Recomp 独立运行目录

将 `SHEN_BASE_RUNTIME` 指向含 Forge Resources、`mhgurecomp.ini`、`data/exefs` 和 `data/romfs` 的验收运行目录。将 `SHEN_TEST_SAVE` 指向含 `save_0/system` 的测试存档，将 `SHEN_TEST_RUNTIME` 指向新目录。

```powershell
python tools/em019-02-shen-gaoren/prepare_runtime.py --runtime $env:SHEN_BASE_RUNTIME --save $env:SHEN_TEST_SAVE --shen $env:SHEN_ASSEMBLY --output $env:SHEN_TEST_RUNTIME
& "$env:SHEN_TEST_RUNTIME/launch.cmd" -CheckOnly
```

运行目录按 Forge Resources、官方 SDK、编号砦蟹的顺序加载，合计两个 NRO。运行 `launch.cmd` 进入游戏。存档在运行目录的 `save/`。已有安装停用旧 `shen_gaoren.nro` 和旧 SDK 后，可按相同顺序部署。

## GU 入口

- 官方运行时发布物种和地图服务后，插件 Forge 入口分别登记 0x0213 和地图 61。物种创建回调按物种及变种检查，再绑定 SDK 为砦蟹克隆的析构虚表。原 GU 完整析构 `0xDB70DC` 转入 `0xC9D98`，删除析构 `0xDB70E0` 使用自己的 Forge 续行。
- 选曲 `0x4E60D4` 和音序 `0xB6D72C` 在本包均保持 GU 指令。旧音序函数入口的 8 字节是 `mov r2,r0` 和 `ldr r3,[r2,#0xB4]`。浮岳的独立入口从 `0xB6D734` 接手 `cmp/beq`，判断后续行至 `0xB6D73C` 或 `0xB6D770`。旧完整组合里黑冠龙也使用这两个函数入口，本包采用 GU 默认音乐。
- 五处受击包装重放原参数指令，调用官方 SDK 所挂的 `0x9D6F8` 一次，将伤害返回值留在 `r0`，回到 `0x171B74`、`0x1733BC`、`0x17420C`、`0x175304`、`0x177780`。浮岳的三个返回侧观察点从对应的原 GU 返回地址开始。

## 实机复查

1. 从营地进入一区，核对登场镜头释放、GU 音乐和场地移动。
2. 核对近战与远程打击、红腿、倒地、登背、采集及酸弹命中和落地。
3. 核对炮、弩炮、击龙枪、城防和任务结算。
4. 在工房预览或制作 1432／1433，检查不同性别、部位和装备重载。
5. 编号浮岳通过其独立组合验收后，依次跑砦蟹、浮岳和普通任务，检查音乐、音序和镜头恢复。
