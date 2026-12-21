# 水战四怪内容插件（em046_02_abyssal_lagiacrus）

## mods5.0 Fix53 兼容更新

四条编号分支共用一份水战运行时和内容。运行时挂钩表见 plugins/mhgu-water-runtime/hooks.csv。组装前使用本分支 prepare_native.py 重新生成原生对象。任务入口移至 0x3BCACC，设施按调用点转发。冥海龙、皇海龙、炼黑龙装备分别使用 218、219、221–222，派生目标同步更新。

[水战四怪编号总表](../../docs/sea-dragons-ids.md) · [冥海龙](../../docs/abyssal-lagiacrus-ids.md) · [大海龙](../../docs/ceadeus-ids.md) · [皇海龙](../../docs/goldbeard-ceadeus-ids.md) · [炼黑龙](../../docs/dire-miralis-ids.md) · [水战公共运行时](../mhgu-water-runtime/README.md) · [内容挂钩表（29 处）](../../tools/em046-02-abyssal-lagiacrus/hooks/water-wr06ab-content-hooks.csv)

> **四条编号分支共享同一套水战实现**：`monster-port/em046-02-abyssal-lagiacrus`（冥海龙，共同维护入口）、`monster-port/em058-04-ceadeus`（大海龙）、`monster-port/em058-05-goldbeard-ceadeus`（皇海龙）与 `monster-port/em013-05-dire-miralis`（炼黑龙）指向**完全相同的提交**。整套水战只包含一份公共运行时（`mhgu-water-runtime.nro`）与一份四怪内容插件（`em046_02_abyssal_lagiacrus.nro`），**用户只需任选一条分支并安装一次**。

## 架构与 WR06-AB 已合并成果

- **双 NRO 分层架构**（WR01–WR06-AB）：
  - `crates/mhgu-water-api/`：版本化 `no_std` 公共接口（`WaterRuntimeV1` + `WaterCpuBridgeV1 v1.1`）。
  - `plugins/mhgu-water-runtime/`：独立猎人水战运行时（`mhgu-water-runtime.nro`，**121** 处全局挂钩 + 16 个猎人弹体私有虚表槽）。
  - `plugins/em046-02-abyssal-lagiacrus/`：四怪内容插件（`em046_02_abyssal_lagiacrus.nro`，**29** 处全局挂钩 + 53 个怪物/壳体私有虚表槽）。
  - **水战共 150 处全局挂钩**，运行时 121 处，内容 29 处。
- **四怪成果一览**：
  - **冥海龙（`0x022E` / 558，任务 `10011582`，海底遗迹 Map 52）**：CommonLarge 11 私有槽 + WR05 私有 EMC VM（撤除 4 处自然查询全局钩）+ WR05-B `class230` 弹体私有虚表（撤除 `0x3FA560`/`0xEAD998`）；独立选招/动作交接/停更修复、疲劳与海底净空、深渊防具 `1440–1441`、大剑 `225`/模型 `303` 非蓄力贴图与三档蓄力光效修复、全 12 类武器与 `BBG1` 战斗曲 `0x09E2`。
  - **大海龙（`0x043A` / 1082，任务 `10011586`）与皇海龙（`0x053A` / 1338，任务 `10011583`，海底遗迹 Map 52）**：WR03 CommonLarge 各自 14 私有槽；行军、破墙、换区、断角与讨伐流程；`BBG1` 动态切曲（`0x09E3`/`0x09E4` + 过场 `0x09E5`/`0x09E6`）；皇海龙 5 类武器（`226`/`304`）与赫利俄斯Z / 塞勒涅Z 防具（`1436–1439`）。
  - **炼黑龙（`0x050D` / 1293，任务 `10011584`，厄海 Map 55）**：WR04-r2 CommonLarge 12 私有槽 + 私有 EMC VM（撤除 9 处 EMC 钩）；厄海场景/水面/岸线/设施/过场、火球拖尾/落水/落地/受击与双肩喷发特效、三点独立剥取（槽 `264`）、9 种素材（`6052–6060`）、12 类 22 把武器（`229–230`/`307`）与 `BBG1` 战斗/过场曲（`0x09E7`/`0x09E8`）；WR06-A1 将 `0x4A1C84` 移交至运行时 Role 13，炼黑龙仅订阅 Layer 0。
  - **五波大连续（`10011503`）**：源码保留条件安装机制（`ab_five_wave_enabled`），WR06-AB 默认不安装五波（开启时增加 6 处内容挂钩，合计 35 处）。

## 依赖与可复现构建

- 使用主线 906780cd 的 BattleBgmV1 和 plugins/quest_stqr.rs。双海龙的战斗和演出同用库 4，场景 50、62 选择 09E6。炼黑龙开场独立持有 bgm_miralis 的 09E8。厄海必须配套使用新版 dire_assets.py 生成的两区独立附加场景表，避免水面与营地重复调度。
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
3. 挂钩与私有槽见 tools/em046-02-abyssal-lagiacrus/hooks/。同时替换运行时与内容插件。

## 主线的 EMC 查询入口

主线在创建 CommonLarge 物种表时接管第 5 和第 133 槽。四怪通过 `src/query.rs` 在行为注册后绑定各自的 EMC 查询，成功后才开放对应任务。双海龙不再将 hooks[10] 交给全局安装循环。四怪实例表保留 51 个私有槽，加上两处冥海龙弹体和 16 处猎人弹体，共 69 处。参见[水战私有槽](../../tools/em046-02-abyssal-lagiacrus/hooks/private-slots-water-bbg1.csv)。
