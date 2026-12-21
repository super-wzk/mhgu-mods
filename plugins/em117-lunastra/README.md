# 炎妃龙 · Lunastra Test-005

## mods5.0 Fix53 兼容更新

热伤害判定接在 0x6A2F8。仅当原生逻辑未命中时检查炎妃龙。六条武器记录从 231 调到 223，模型及参数保留。

本分支使用主线 `906780cd`。炎妃龙物种为 `117`（`em117_00`），图标为 `10064`。集会所 G4 单人任务「傲炎妃坐镇古塔」为 `11023344`，依赖大轰龙分支的古塔之顶地图 `54`。战斗音乐通过 BattleBgmV1 注册，使用 GU 原生 `bgm_bt` 的序列 `0x001B`。

## 构建

在本插件目录运行 `cargo forge build --release`。编译使用 `src/generated` 下的资源绑定与三段移动轨迹，不依赖先前构建目录。运行时只需一份主线 SDK。

资源构建使用本地提供的边境数据、GU 1.4 和已转换的六把武器。以下命令从仓库根目录执行，将示例路径替换为本地路径。

```sh
cargo run --release --manifest-path plugins/em117-lunastra/assets/Cargo.toml -- --profile plugins/em117-lunastra/port.toml --dat DAT --romfs ROMFS --vita EBOOT_ELF --output ASSETS/em117_00.arc
python tools/em117-lunastra/package.py --native GU/nativeNX --tower MOLTEN/nativeNX --assets ASSETS --weapons WEAPONS --output NEW/nativeNX
```

- `ASSETS` 需要怪物档案 `em117_00.arc` 和图标 `em117_00.tex`。
- `WEAPONS/source` 放置原始成员，`WEAPONS/arc` 放置对应 GU 档案。脚本按 [models.csv](models.csv) 核对两组 SHA-256。
- 打包脚本读取大轰龙任务模板，生成独立任务、素材、奖励、六把武器及本插件 NRO。地图由大轰龙插件提供。输出目录须为空。
