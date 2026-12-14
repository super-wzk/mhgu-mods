# em024-02-nef-garmat（冥晶龙 Nef-Garmat · CommonLarge）

MHXR 冥晶龙（物种 `em024_02` / `0x0218` = `536`，图标 `6100`，任务 `10010295`《吞噬大地的冥神》，旧砦迹 `27`，素材 `6100..6105`）的纯 `MonsterBase::CommonLarge` 内容插件。

## 架构摘要

- **彻底切断钢龙行为**：注册为 `MonsterBase::CommonLarge` + `ResourceSource::Native(MonsterKind(0x18))` 静态资源槽覆盖，最终 NRO 零 `0xDFxxxx`/`0xE0xxxx` 钢龙代码调用、零 `+0xCAC0` 读取。
- **行为与动作分派**：
  - SDK `BehaviorHooks`：`on_spawn`、`on_event`（`Spawned`/`AreaChanged`）、`on_action_request`（交战态 `2:2 -> 2:3` 战斗转向重映射、濒死态 `2:0 -> 2:1` 奔跑重映射）。
  - SDK `hit::register_attack_rate_bonus`：结晶强化 `1.2x` 攻击倍率（替代原 `0x169550` 挂钩）。
  - SDK `mhgu::BattleBgm`（`BGM1`）：绑定 `sound\bgm\battle\bgm_nef`（`0x09F3`），撤除旧 3 处全局 BGM 挂钩。
  - SDK `MWS1` 扫掠弹体 + `particle::Bank`：替代旧 Shell00 全部弹体挂钩。
- **入口统计（旧 S9 31 全局 + 5 宿主槽 → CL08 10 全局 + 6 独立 CommonLarge 私有槽）**：
  - **AI 选招对齐 XR `em_cmd00.emc` 高难度档（`Nando == 3`）**：强化态远距大招（`burst_cd <= 0`、`band >= 3`、50% 概率）走原版宏 `72`（`Cat7:64` / `A05`，拉起 5 根雕刻遗址石柱并砸落弹跳，空中使用时先着陆，收招接 `1:11`）。
  - **10 处全局挂钩**（见 [hooks.csv](hooks.csv)）：
    - `0x002F0F04`（猎人持晶防御后 `/10` 至少 `1` 减伤）
    - `0x00174018 / 0x001751A0 / 0x00177570`（`0x9DD40` 消费前感应晶 3× HP 增伤）
    - `0x001741FC / 0x001752F4 / 0x00177770`（`0x9D6F8` 消费前感应晶 3× 部位增伤 + BDD 关节号分左右翼/尾晶 140–143）
    - `0x00C90B50 / 0x008826FC / 0x00327BB4`（感应晶 `em123_000/001` 防双层与世界矩阵同步、`nef_fx` `FLighting 0x569` 与场地 `pec_m*` 土色染色）
  - **6 处独立克隆 `CommonLarge` 私有虚表槽**（见 [private-slots.csv](private-slots.csv)，均经 `table != 0x1734D44 && table[5] != parent[5]` 校验）：
    - `10` / `11`（`lateMove` / `postMove`：牵引与持晶跟随，撤除旧 `0x29C370` 全局猎人挂钩）
    - `119` / `125`（帧计时与自有动作分派 + `0x082510` 同帧续接，确保全部 XR 动作切段/转向/高度与 `0x0A5E74 / 0x0A6084 / 0x0A649C` 同步）
    - `195` / `218`（XR 合并硬直池前后双半，撤除旧 `0x097DEC` 全局挂钩）

## 构建

依赖 `mhgu-sdk`（含 `sdk/monster-battle-bgm` 接口）与 Zig 0.14.1（环境变量 `MOLTEN_ZIG`）：

```powershell
cargo forge build --release
```
