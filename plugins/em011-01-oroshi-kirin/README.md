# 冰麒麟 29 版 CommonLarge · 边境 2112

## mods5.0 Fix53 兼容更新

w01 片手剑、w06 轻弩登记号改为 220。其余四类仍用 228，模型仍用 306。重新生成装备表并替换旧目录，勿同时加载旧表。

2026-12-13 玩家反馈 29 版纯边境单人任务已正常。自装入口、私改虚表槽、其他模块新增代装均为 0。[实测范围及旧记录勘误](docs/29/README.md)。

[粉尘越界修正与测试路线](docs/29/README.md)。28 版任务中卡退，29 版只将粉尘的 PEL 列表改为 1。

[重构复盘与迁移指南](docs/migration.md) · [挂钩检查表模板](docs/checklist.md) · [编号登记](../../docs/oroshi-kirin-ids.md) · [29 版成品指纹](docs/29/README.md)

## 当前实现

集会所 G4★ 古塔之巅《逝于冰雾中的幻影》，任务 10011587，物种 0x010B，图标 6007。使用 CommonLarge 和普通麒麟 0x000B 的资源模板。物种回调负责选招恢复、两段霜击、独立阵型与冰柱生命周期。冰柱接触使用 MWS1 成组服务。当前插件不安装独立代码挂钩，不替换私有虚表，亦未新增代装入口。

## 构建 29 版

从仓库根目录执行。使用官方 main `906780cd` 这一版的 SDK、Rust nightly、Forge 1.5.0 和 Zig 0.14.1。运行时使用 2026-12-15 11:30 边境包。需准备本地 23 版冰麒麟档案、GU 1.4 的 main 平坦映像和普通麒麟原档。23 版输入档案 SHA-256 为 `b7bd6c1a8d14e941e76548714ebbaacade22a553cfbfa0f8bbce9b60f9af75a6`。

```powershell
$env:PYTHONPATH = $env:MHGU_DE_TOOLS
python -B tools/em011-01-oroshi-kirin/commonlarge.py $env:OROSHI_ARC23 $env:OROSHI_ARC29 $env:GU_MAIN_FLAT $env:KIRIN_HOST_ARC
if ($LASTEXITCODE) { throw 'Oroshi resource generation failed' }
& ./tools/em011-01-oroshi-kirin/build.ps1 -Zig $env:MOLTEN_ZIG
```

`MHGU_DE_TOOLS` 指向 MHGU-DE 的工具目录，需包含 `arcpack.py` 和 `emc.py`。`OROSHI_ARC29` 指定独立输出文件，父目录须已存在。生成器从原始 EMC 直接读取 141 段脚本边界，并生成本地编译输入 `src/scripts.rs`、`src/pillars.hds`、`native/Shell11.inc` 和 `native/Dust.inc`。构建脚本只编译该内容插件并核对源码指纹，生成[代码登记](../../tools/em011-01-oroshi-kirin/Oroshi-Main-029-CommonLarge.csv)及[私有槽登记](../../tools/em011-01-oroshi-kirin/Oroshi-Main-029-CommonLarge-private.csv)。

保留本种已验收的任务、装备及配套资源，将配套 NRO 和新 ARC 一起装入 `romfs/nativeNX/plugins/em011_01_oroshi_kirin.nro` 与 `romfs/nativeNX/arc/enemy/em011_01.arc`。只加载一套官方 SDK。纯边境包不带浮岳龙提供的 6018、6021。旧 `profile.py` 及以下 Native 说明仅用于历史对照。

## 历史记录

[24 版迁移](docs/24/README.md) · [25 版怒后选招](docs/25/README.md) · [26 版射线](docs/26/README.md) · [27 版世界落点](docs/27/README.md) · [28 版粒子取高](docs/28/README.md) · [23 版 Native 入口](docs/commonlarge-20261213.md)
