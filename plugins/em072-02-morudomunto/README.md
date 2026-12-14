# em072_02 黑冠龙（Morudomunto）

[编号与装备登记](../../docs/morudomunto-ids.md) · [全局挂钩表](hooks.csv) · [自有私有槽表](Moru-Main-001-private.csv) · [隔离档案生成器](../../tools/em072-02-morudomunto/build_moru_arc.py)

本插件将 MHXR 黑冠龙（`em072_02`、物种 `0x0248` / `584`、图标 `6006`、任务 `10011585`）注册在纯 `MonsterBase::CommonLarge` 上，彻底切断天廻龙（`0x48`）运行时行为、虚表回退与狂龙地雷；仅在 `ResourceSource::Native(0x48)` 上按槽继承静态资源并配合隔离重打包后的 `em072_02.arc`（671 成员，零跨怪同键差异）。

## 架构摘要（CL03）

- **独立战斗 BGM（CL03 新增）**（`src/lib.rs`）：通过官方 SDK `mhgu::BattleBgm`（`BGM1`，`sound::bgm::BgmManager::register_species`）为物种 `0x0248` 注册私有战斗曲 `sound\bgm\battle\bgm_moru`（序列号 `0x09E9`），无需额外 BGM 挂钩。
  - 对应音频文件为 `romfs/nativeNX/sound/bgm/battle/bgm_moru.stqr` 与 `romfs/nativeNX/sound/bgm/battle/wav/bgm_em072_moru.opus`，由 `tools/em072-02-morudomunto/overlay_moru.py` 的 `av()` 函数从 `bgm_002.stqr` 提取 `0x09E9` 序列（增益 `+6.0 dB` 对齐砦蟹战斗音量）并原样装配 `.opus` 音频流。
  - **SDK 依赖**：依赖含 `mhgu::BattleBgm`（`BGM1`）的 `mhgu-sdk.nro`（WR06-AB 验收基线为 `4a3e36d + e3b73c2`，对应上游 PR #7；WR06-AB 合包 `mhgu-sdk.nro` SHA-256 `7b823a588444ecc6fdf4d855b0a053abe7542d43573b8e23d6e40d4b84fb26a7`）。
- **注册与生命周期**（`src/lib.rs`）：使用 `MonsterBase::CommonLarge`、`ResourceSource::Native { base: MonsterKind(0x48), overrides: resources::RESOURCES }`，行为调度接入官方 `BehaviorHooks`（`on_spawn` / `on_action_request` / `on_action_tick` / `on_event`）。
- **动作、条件与地空分流**（`native/MorudomuntoRuntime.c`、`native/moru_action_table.h`、`native/moru_state_logic.h`）：
  - 完整独立动作执行器覆盖全部 15 组选择器直出动作（含补齐的 `2/1`、`2/14`）、外围组（0/1/2/3/10/11/12/13/14/16/17）与 `7/181 → 7/158` 大招链，零 `0xFBxxxx`/`0xFCxxxx` 调用。
  - 保留普通 / 蓝怒 / 红怒、首怒与半血二次转段、头/双爪/断尾破坏、翼口显示、材质动画、8 行肉质、蓝红气场、吼波、震动与音效。
- **SDK 弹体与焦油地刺**（`src/projectiles.rs`、`src/spikes.rs`、`src/sh00.hds`、`src/sh01.hds`、`src/sh11.hds`）：
  - 黑雨落枪（Shell00，7/158 共 17 轮 / 75 枚，按帧跨过事件触发，打断不补发）、焦油→硬化地刺→爆散碎片（Shell01，75 帧焦油 + 150 帧硬化 = 225 帧，长刺 0x3064 到期立即停绘、碎片 0x1164 独立播放、位置音一次）与胸口喷发（Shell11）全部迁移至官方 `particle::Bank` 与 `MWS1` 扫掠受击，不挂接原生 `Shell00`/`Shell01` 钩子。
- **最小入口（2 全局挂钩 + 6 自有私有槽）**：
  - **2 处全局挂钩**（`src/native_hooks.rs`、`hooks.csv`）：仅保留 `0x12C2B0`（猎虫表第 33 行，模型 033）与 `0xB839A8`（`insectData` 七语第 33 行文本），非目标原样回退一次；不修改主线 SDK / Forge / 公共父虚表。
  - **6 个自有 `CommonLarge` 私有槽**（`Moru-Main-001-private.csv`）：仅写入 SDK 为 `0x0248` 单独克隆的虚表（校验 `table != parent`、`table[5] != parent[5]`）：
    - 槽 `11`（`on_post_move_11` → `0x0AE368`）与槽 `10`（`on_late_move_10` → `0x0C9F38`）：依托 `sMhUnit` 三段顺序（`vt[9] move` → `vt[11] postMove` → `vt[10] lateMove`，常规猎人 `move_line = 2` < 大怪 `move_line = 4`），在无任何全局玩家挂钩的前提下实现焦油池 `0.25x` 移动前后采样、骨骼同步偏移与类别 `4/5/6` 免疫。
    - 槽 `119`（每帧状态/弹体/焦油/肉质/气场）、槽 `132`（部位显示与材质同步）、槽 `133`（EMC `0x6F` 条件）、槽 `247`（地空收招分流）。
- **浮点 ABI**：C 单元使用 `vsqrt.f32` 内联指令与 `__attribute__((pcs("aapcs")))` 桥接 Rust `libm` 三角函数，无硬/软浮点错配。

## 构建与资源生成

```powershell
# 在本插件目录构建（需要已配置的 armv7a-none-eabi 工具链与 Zig 0.14.1）
cargo forge build --release
```

- **隔离档案 `em072_02.arc`**：由 `tools/em072-02-morudomunto/build_moru_arc.py` 通过命令行参数生成（移除与冰麒麟/大轰/月迅/天廻/黑蚀冲突的同键资源并注入私有 `effect\pel\moru\projectiles` 与 `shell\em\moru\sh*_hitsize`）。
- **任务、装备、图标与战斗音乐**：由 `tools/em072-02-morudomunto/overlay_moru.py`（配合 `gear_moru.py`、`profile_moru.py`）从用户自备的原版与 002 输入生成全部 53 个模组文件（含 `sound/bgm/battle/bgm_moru.stqr` 与 `sound/bgm/battle/wav/bgm_em072_moru.opus`）。
- **WR06-AB 全合包验收指纹**：`em072_02_morudomunto.nro` SHA-256 为 `890548274a86f6d9f0b6cf50ed2ccf02494786a318583b7c219229a85080bf05`（2 处全局挂钩 + 6 个自有私有槽，随 WR06-AB 25 NRO / 26 任务 / 733 挂钩合包核对一致）。
