# 水战四怪内容插件（em046_02_abyssal_lagiacrus）

[水战四怪编号总表](../../docs/sea-dragons-ids.md) · [冥海龙](../../docs/abyssal-lagiacrus-ids.md) · [大海龙](../../docs/ceadeus-ids.md) · [皇海龙](../../docs/goldbeard-ceadeus-ids.md) · [炼黑龙](../../docs/dire-miralis-ids.md) · [水战公共运行时](../mhgu-water-runtime/README.md) · [内容挂钩表（29 处）](../../tools/em046-02-abyssal-lagiacrus/hooks/water-wr06ab-content-hooks.csv)

> **四条编号分支共享同一套水战实现**：`monster-port/em046-02-abyssal-lagiacrus`（冥海龙，共同维护入口）、`monster-port/em058-04-ceadeus`（大海龙）、`monster-port/em058-05-goldbeard-ceadeus`（皇海龙）与 `monster-port/em013-05-dire-miralis`（炼黑龙）指向**完全相同的提交**。整套水战只包含一份公共运行时（`mhgu-water-runtime.nro`）与一份四怪内容插件（`em046_02_abyssal_lagiacrus.nro`），**用户只需任选一条分支并安装一次**。

## 架构与 WR06-AB 已合并成果

- **双 NRO 分层架构**（WR01–WR06-AB）：
  - `crates/mhgu-water-api/`：版本化 `no_std` 公共接口（`WaterRuntimeV1` + `WaterCpuBridgeV1 v1.1`）。
  - `plugins/mhgu-water-runtime/`：独立猎人水战运行时（`mhgu-water-runtime.nro`，**122** 处全局挂钩 + 16 个猎人弹体私有虚表槽）。
  - `plugins/em046-02-abyssal-lagiacrus/`：四怪内容插件（`em046_02_abyssal_lagiacrus.nro`，**29** 处全局挂钩 + 57 个怪物/壳体私有虚表槽）。
  - **水战合计 151 处全局挂钩**（WR06-AB 25 NRO / 26 任务全合包共 733 处零重叠）。
- **四怪成果一览**：
  - **冥海龙（`0x022E` / 558，任务 `10011582`，海底遗迹 Map 62）**：CommonLarge 12 私有槽 + WR05 私有 EMC VM（撤除 4 处自然查询全局钩）+ WR05-B `class230` 弹体私有虚表（撤除 `0x3FA560`/`0xEAD998`）；独立选招/动作交接/停更修复、疲劳与海底净空、深渊防具 `1440–1441`、大剑 `225`/模型 `303` 非蓄力贴图与三档蓄力光效修复、全 12 类武器与 `BGM1` 战斗曲 `0x09E2`。
  - **大海龙（`0x043A` / 1082，任务 `10011586`）与皇海龙（`0x053A` / 1338，任务 `10011583`，海底遗迹 Map 62）**：WR03 CommonLarge 各自 15 私有槽；行军、破墙、换区、断角与讨伐流程；`BGM1` 动态切曲（`0x09E3`/`0x09E4` + 过场 `0x09E5`/`0x09E6`）；皇海龙 5 类武器（`226`/`304`）与赫利俄斯Z / 塞勒涅Z 防具（`1436–1439`）。
  - **炼黑龙（`0x050D` / 1293，任务 `10011584`，厄海 Map 65）**：WR04-r2 CommonLarge 13 私有槽 + 私有 EMC VM（撤除 9 处 EMC 钩）；厄海场景/水面/岸线/设施/过场、火球拖尾/落水/落地/受击与双肩喷发特效、三点独立剥取（槽 `264`）、9 种素材（`6052–6060`）、12 类 22 把武器（`229–230`/`307`）与 `BGM1` 战斗/过场曲（`0x09E7`/`0x09E8`）；WR06-A1 将 `0x4A1C84` 移交至运行时 Role 13，炼黑龙仅订阅 Layer 0。
  - **五波大连续（`10011503`）**：源码保留条件安装机制（`ab_five_wave_enabled`），WR06-AB 默认不安装五波（开启时增加 6 处内容挂钩，合计 35 处）。

## 依赖与可复现构建

- **SDK 基线**：依赖包含 `mhgu::BattleBgm`（`BGM1`）的官方 `mhgu-sdk.nro`（WR06-AB 验收基线为 `4a3e36d + e3b73c2`，对应上游 PR #7；`mhgu-sdk.nro` SHA-256 `7b823a588444ecc6fdf4d855b0a053abe7542d43573b8e23d6e40d4b84fb26a7`）。
- **工具链与外部输入**：
  - Python 3.10+、Zig 0.14.1、Rust nightly + `cargo-forge` + ARMv7 工具链。
  - 用户自行提取的 GU 1.4 扁平 `main` 二进制（SHA-256 `24c208c395c65727b21b5fa91af8381396e70cf421b0fcfee0345d8743298110`，仅用于校验原指令签名，不随仓库分发）。
  - 所有自有 C/H/S 源码已完整纳入 `tools/em046-02-abyssal-lagiacrus/vendor-native/`，无需历史测试包或旧工作目录。

```powershell
# 从仓库根目录一键干净生成原生目标文件并编译两个 NRO（mhgu-water-runtime + em046-02-abyssal-lagiacrus）
.\tools\em046-02-abyssal-lagiacrus\build_water.ps1 `
  -GuMain <path-to-gu-1.4-flat-main.bin> `
  -Zig <path-to-zig-0.14.1\zig.exe> `
  -Toolchain <path-to-armv7-toolchain>
```

### 资源与装备生成工具（`tools/em046-02-abyssal-lagiacrus/`）

用户自备原版游戏数据（GU / MH3G Cafe v96 / 002 转换资源）后，可通过下列参数化脚本生成模组 RomFS 资源：
- 冥海龙任务/地图/武器/防具：`package.py`、`gear.py`、`abyssal_armor.py`、`hcm_profile.py`
- 大海龙与皇海龙任务/资源/防具：`ceadeus.py`、`goldbeard_armor.py`
- 炼黑龙厄海场景/武器/资源/配置：`dire_assets.py`、`dire_profile.py`

## 安装与共存要求

1. 全包仅保留一份官方 `mhgu-sdk.nro`、一份 `mhgu-water-runtime.nro`、一份 `em046_02_abyssal_lagiacrus.nro`。
2. 模组加载顺序须满足：`0-mhgu-sdk` 先于 `7-mhgu-water-runtime`，`7-mhgu-water-runtime` 先于 `9-em046-02-abyssal-lagiacrus`。
3. 挂钩与私有槽核对表见 `tools/em046-02-abyssal-lagiacrus/hooks/`（WR06-AB 实测 NRO 指纹：运行时 `5f869ff4f85656c08a584e4309c76a4c01e5abe5985bc78e950da50f6f8f90a6`、内容 `c1fde91ef63a517a3d7368c7f4f26d3a447e1f462f83718d90d17e76c43522ed`）。
