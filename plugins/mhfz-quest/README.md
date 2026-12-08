# mhfz-quest（已由 `mhgu-sdk-runtime` 约定目录任务清单取代）

> [!NOTE]
> 千万以上自定义任务（`>= 10_000_000`）现已由 `mhgu-sdk-runtime` 直接扫描 `nativeNX/table/quest/**/*.json` 完成注册与分类路由，不再需要 `mhfz-quest.nro` 或打包汇总 `quests.bin`。本目录仅保留作历史参考。

## 清单格式（`MFZQ` v1）

- 头部（8 字节）：`magic = "MFZQ"`、`version = 1`（`u16`）、`count`（`u16`）
- 每条任务（16 字节）：
  - `quest_id: u32`
  - `group: [u8; 3]`（对应 `rQuestGroup` 分组字节）
  - `unlock_kind: u8`（`0` = 直接解锁，`1` = 镜像 `unlock_arg` 任务解锁状态，`2` = 锁定）
  - `unlock_arg: u32`
  - `required_species: u16`（`0` = 不限；非零时要求对应自定义物种已在 `SpeciesManager` 注册，否则保持锁定）
  - `reserved: u16`

## 构建

```sh
python3 plugins/mhfz-quest/package.py
```

输出位于 `plugins/mhfz-quest/dist/mhfz-quest/`，由 `tools/package_release.py` 自动合入 `dist/mods/2-frontier-monsters/` 并汇总各怪物或任务包的 `quest_manifest.json` 生成 `quests.bin`。
