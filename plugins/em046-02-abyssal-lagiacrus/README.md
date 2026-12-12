# 冥海龙与海底遗迹

分支 `monster-port/em046-02-abyssal-lagiacrus` 对应 GU 资源 `em046_02`。插件和装配工具分别位于 [plugins/em046-02-abyssal-lagiacrus](../../plugins/em046-02-abyssal-lagiacrus/) 和 [tools/em046-02-abyssal-lagiacrus](../../tools/em046-02-abyssal-lagiacrus/)。更新时请用 `em046_02_abyssal_lagiacrus.nro` 替换 `abyssal_water.nro`，避免重复加载。

本目录登记海底遗迹、冥海龙物种及四组部位报酬，链接 002 的游泳与冥海战斗控制器。装配器从 002 提取单怪任务、模型动作、六素材、十二把武器及水战资源。任务 10011582 在 3 区出生。

## 内容编号

| 内容 | GU 编号与资源 |
| --- | --- |
| 冥海龙 | 物种 `0x022E`（558），宿主海龙 `0x002E`（46），独立资源 `em046_02` |
| 海底遗迹 | 地图 `62`（`m62`），共 4 区 |
| 集会所单怪任务 | `10011582`，猎人首次进入 3 区 |
| 怪物图标 | `6003` |
| 冥海龙素材 | `6025–6030`，由 3U 移植素材 `3919–3924` 映射 |
| 原生武器 | `w00`、`w01`、`w02`、`w03`、`w04`、`w06`、`w07`、`w08`、`w09`、`w10`、`w11`、`w12`，各类型装备 ID 为 `225`，模型 ID 为 `303` |

用本分支的 SDK 运行时与内容插件成套构建。所需 SDK 能力包括任务首次出生区、按猎人临时动作交接和 `MWS1` 成组扫掠。原版游戏数据、转换输入、NRO 和存档由本地构建提供。


范围放电以 GU 改写后的请求为准。按 3U 日版 v96 的 `24250A4`，动作 208 对应 `7/7`、`7/15`、`7/24` 和 `7/83`。怒态 `7/83` 在第 220、330 帧分别创建独立的放电序列，疲劳态 `7/24` 只保留身体判定。四种请求收招后都回到水中待机并继续选招。

[逐招核对和部位耐久](action-audit.md)记录主选招、事件、状态变招和连招。水中入口统一由 `native/abyssal_actions.h` 分类。Dev14 还更新了遭遇脚本、任务倍率和大剑材质，部署时请同时替换插件和对应 ARC。

先运行下方的 `prepare_native.py`，将 `ABYSSAL_NATIVE_DIR` 设为其绝对输出目录，再进入 `plugins/em046-02-abyssal-lagiacrus` 运行 `cargo forge build --release`，并使用同一工作树构建 `mhgu-sdk-runtime`。修改 `native/` 头文件后重新生成 ARM 目标文件。

冥海按对象持有 `em046_02_00` 和 `em046_02_01` 两份 rShell，GU 工厂在首次检查类资源时选择它们。测试时同时核对吐息、近身放电及旋涡的实际表现、命中和收招。`[WaterAbyssal] decision` 记录原生解释器返回的请求和累计收招次数，`step failed` 记录故障阶段，`declined contact` 记录 GU 拒绝的判定。详见[狩猎全流程检查](../../docs/monster-action-progress.md)。

飞行弹体使用 `MWS1` 的单球和成组操作。请成套更新 `mhgu-sdk.nro` 和 `em046_02_abyssal_lagiacrus.nro`。吐息每发一个球，旋涡上下两个球共用一个攻击 ID，SDK 在 GU 扫描前提交。原生载体负责移动、场景碰撞、绘制和寿命。物种行为回调负责预载、执行权变化、换区和死亡清理，私有析构负责中止退出。日志中的 `SDK flight` 记录创建的攻击 ID、行号和形状数。验收时检查命中后是否只出现一次爆炸、旋涡穿过猎人后能否继续移动，以及中止重进后旧特效是否消失。

`tools/em046-02-abyssal-lagiacrus/package.py` 从 `--native` 读取 002 的 `nativeNX`，并使用 `--format-tool` 指定 砦蟹提交 `4fcf6ba5578b7f9fb44459ab677a5f40314f6f1b` 的 `plugins/lucent-nargacuga/package.py`。`--weapons-tool` 指定 002 使用的 `weapons4u.py`，`--resident` 指定 GU 原版 `loc/arc/resident.arc`。`--icon` 指定由现有 `lucent-icon-tool` 从冥海龙 PNG 生成的 TEX，`--nro` 指向本目录构建的 NRO。`--output` 指向一个新的构建目录。`assembly.json` 中的 `flight_rows` 记录成品 HDS 3–8 行与 HTS 分组检查。

`tools/em046-02-abyssal-lagiacrus/assemble.py` 从指定的主线边境包目录和三个移植怪的完整内容目录组装兼容基线。它复制指定的测试存档和启动文件，并在配置中写入独立的保存路径。游戏数据通过目录联接取自所选 Recomp 配置。两种顺序分别写入 `mods/load_order.txt` 和 `load_order.sdk-last.txt`。使用 `launch.ps1 -CheckOnly` 核对实际模组哈希和存档路径。

`tools/em046-02-abyssal-lagiacrus/prepare_native.py` 在独立输出目录复制和适配 002 C 源码。用 `--legacy` 指定 002 工程，`--zig` 指定 Zig 0.14.1，按顺序用 `--include` 指定 MG005 的 `compatibility`、`mixed-abyssal/five-rare/water/src`、`water-combat/src` 和 `water-combat/build/hm-timing-source/src`。当前产物为猎人及冥海的 ARM 目标文件。
