# 大轰龙 · em032_02

[编号登记表](../../docs/molten-tigrex-ids.md) · [插件入口](src/lib.rs) · [挂钩注册](src/native_hooks.rs) · [装配工具](package.py)

物种 544 使用 CommonLarge，继承轰龙资源。包含古塔之顶、4 个单怪任务和 1 个双怪任务。无需安装黑轰龙插件。黑轰前置武器和 8 种配方素材由本插件登记，保留原配方，不自动向玩家道具箱发放素材。

## 安装与共存

1. 按[构建指引](../../docs/build.md)使用 0642 官方 SDK。隔离测试只加载一份官方 `romfs/nativeNX/plugins/mhgu-sdk.nro` 与一份 `em032_02_molten_tigrex.nro`。参考[构建清单](build-manifest.json)和[本插件安装区间](hooks.csv)。
2. 将装配输出放在单独的模组目录。分支产物为 `em032_02_molten_tigrex.nro`，替换本地测试版时请移除旧的 `molten_tigrex.nro`，避免两份插件重复注册。
3. G4「高难度：胧月轰天」由本插件登记。需在另行合包时装入同一官方基线的月迅物种 549 和夜塔 50。月迅的 m50.arc 应保留载体 16、区域 1 的巡逻路线 0、1、51。缺少依赖时双怪任务隐藏。

## 构建

源码含登记表，单独编译 NRO 无需游戏文件。使用仓库的 ARMv7 Forge 工具链，设置 `MOLTEN_ZIG` 指向 Zig 0.14.1。在本插件目录执行 `cargo forge build --release`。完整资源装配另需 Python 3、NumPy、Pillow 和下列本地输入。游戏档案、图标、内存镜像、存档与构建产物均不随源码分发。

| 参数 | 输入 |
|---|---|
| `--merged` | 本地移植工程的合并目录，含 `monsters/molten_tigrex`、`monsters/brute_tigrex`、`maps/molten_tower` 和 `tools`。工具目录需有 arcpack、xfs、sdl、efl4u2gu 与 weapons4u.py |
| `--native` | 已合并的原移植版 nativeNX，含大轰怪物档案、武器档案和五个旧任务 |
| `--romfs` | GU Switch 1.4 原版 romfs/nativeNX |
| `--gu-elf` | 同版本 GU main.elf，用于核对原生 FILES 行 |
| `--mh4u-memory` | 4U 原版地图表所在内存镜像，基址 0x100000 |
| `--tex-tools` | 提供 tex.py 的本地转换工具目录 |
| `--icon` | 已转换的物种图标 molten.tex |

在 PowerShell 中将上述路径设置为对应环境变量，`MOLTEN_OUT` 指向尚不存在的输出目录。准备和打包使用相同输入。

```powershell
$inputs = @(
    '--merged', $env:MOLTEN_MERGED, '--native', $env:MOLTEN_NATIVE,
    '--romfs', $env:GU_NATIVE, '--gu-elf', $env:GU_ELF,
    '--mh4u-memory', $env:MH4U_MEMORY, '--tex-tools', $env:TEX_TOOLS,
    '--icon', $env:MOLTEN_ICON
)
python -X utf8 package.py $env:MOLTEN_OUT @inputs --prepare
if ($LASTEXITCODE) { throw 'Prepare failed' }
cargo forge build --release
if ($LASTEXITCODE) { throw 'Build failed' }
python -X utf8 package.py $env:MOLTEN_OUT @inputs
```

装配器核对原生 51 槽，含 20 个覆盖槽、21 个继承槽、10 个空槽及另行加载的 3 份壳体资源。输出的 assembly.json 包含输入路径、摘要和映射，保存在本地。

## CommonLarge 行为与装配

CL10 使用 0642 发行 SDK。插件在 [ActionControl.c](native/ActionControl.c) 按实例独立接纳和推进动作，打断、换区或重复同一招时使旧动作失效。动作组槽及参数见 [ActionPlan.h](native/ActionPlan.h)，配套脚本由 [common_large.py](common_large.py) 从已核对的本地输入生成。装配时核对变更成员的输入和输出哈希。插件与怪物 ARC 一起更新，避免混用旧命令表。

[联合版挂钩](hooks.csv) · [验收版指纹与私有槽](build-manifest.json)。指纹对应实测包，重新编译时工具链、源文件换行和生成的源码指纹会影响 NRO 哈希。游戏档案、NRO、存档和日志不入库。

[选招](native/MoltenChoice.h)完成后只分派一次。区域查询 0x69C258 由本插件安装一次，544 和 549 分别使用巡逻行 27 和 31。其余行按原参数查询。双怪合装时月迅按 LUCENT_PATROL_OWNER=molten 构建。保留私有槽 171、172 以兼容原 14 字节姿态包。

前爪特效的 111 条事件保留在 GU 动作 PSL。私有槽 75 只筛选专属列表 1 中类型 4 的 2、3、27、28，怒态 1 和 2 放行。创建返回值交给 GU 绑定结束信号。其余七条非爪事件由插件处理。不要重复补发爪部事件。

旧 DE 模块源自 GPL-3.0-or-later 工程。保留原扬尘、红烟、飞石与巡逻机制。

## 验收

独立包先检查四个单怪任务可见、双怪任务隐藏。进入 G4「坏天瓦解」观察自然巡逻、怒前怒后粉尘、红烟接触、推石和破坏部位后的模型，随后中止重进，并在原生轰龙任务确认回退。另行合包后再检查月迅双怪同场与双目标结算，按大轰、冰麒麟、大轰的顺序检查特效隔离。
