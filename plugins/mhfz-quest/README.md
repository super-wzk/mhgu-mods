# 旧版 MFZQ 任务清单

此插件只保留作历史格式参考。当前 [SDK 运行时](../mhgu-sdk-runtime/docs/monsters.md)扫描 `nativeNX/table/quest/**/*.json`，整合包不再生成 `quests.bin` 或加载 `mhfz-quest.nro`。新任务按[地图与任务移植流程](../../docs/porting/maps-and-quests.md)处理。

## 清单格式（`MFZQ` v1）

- 头部（8 字节）：`magic = "MFZQ"`、`version = 1`（`u16`）、`count`（`u16`）
- 每条任务（16 字节）：
  - `quest_id: u32`
  - `group: [u8; 3]`（对应 `rQuestGroup` 分组字节）
  - `unlock_kind: u8`（`0` = 直接解锁，`1` = 镜像 `unlock_arg` 任务解锁状态，`2` = 锁定）
  - `unlock_arg: u32`
  - `required_species: u16`（`0` = 不限；非零时要求对应自定义物种已在 `SpeciesManager` 注册，否则保持锁定）
  - `reserved: u16`
