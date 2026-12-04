# mhfz-quest

数据驱动的边境任务注册插件。运行时读取 RomFS 下的 `nativeNX/loc/frontier/quests.bin`（`MFZQ` v1 清单），向 `mhgu-sdk-runtime` 的 `mhgu::Quest` 服务批量登记 `rQuestGroup` 分组条目与任务柜台解锁规则。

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
