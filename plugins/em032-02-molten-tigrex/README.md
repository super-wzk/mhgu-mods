# 大轰龙 · em032_02

[编号登记表](../../docs/molten-tigrex-ids.md) · [插件入口](src/lib.rs) · [挂钩注册](src/native_hooks.rs) · [装配工具](package.py)

本分支将 Test-007 迁至 [官方 main 0f44c0a](https://github.com/super-wzk/mhgu-mods/commit/0f44c0a79360ea3d912150a7b3a06829c887182c)。物种 544 使用原生轰龙的控制器，包含古塔之顶、4 个单怪任务和 1 个双怪任务。无需安装黑轰龙插件。黑轰前置武器和 8 种配方素材由本插件登记，保留原配方，不自动向玩家道具箱发放素材。

## 安装与共存

1. 按[构建指引](../../docs/build.md)使用该提交的官方 SDK。隔离测试只加载一份官方 `romfs/nativeNX/plugins/mhgu-sdk.nro` 与一份 `em032_02_molten_tigrex.nro`。参考[构建清单](build-manifest.json)和[本插件安装区间](hooks.csv)。
2. 将装配输出放在单独的模组目录。分支产物为 `em032_02_molten_tigrex.nro`，替换本地测试版时请移除旧的 `molten_tigrex.nro`，避免两份插件重复注册。
3. G4「高难度：胧月轰天」由本插件登记。需在另行合包时装入同一官方基线的月迅物种 549 和夜塔 60。月迅的 m60.arc 应保留载体 16、区域 1 的巡逻路线 0、1、51。缺少依赖时双怪任务隐藏。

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

## 行为与挂钩

复用 MT023 的原生事件逻辑、月迅 ARM 桥和原有移植装配器。旧 DE 模块源自 GPL-3.0-or-later 工程。保留 Test-007 的大轰的扬尘、红烟、飞石和巡逻逻辑。

| GU RVA | 安装方式 | 功能 |
|---|---|---|
| 0x70028 | 物种私有表第 75 槽 | 大轰专属粉尘过滤，保留栈上第五参数的输出 |
| 0x723D4 | 本包独占函数入口 | 眼部、血管与断尾的部位同步 |
| 0xE37570 | 直接 | 原生动作分派与缺失事件补充 |
| 0x4A24F8 | 直接 | 大轰私有壳体定义绑定 |
| 0xE1E90C | 直接 | 接触云的移动与攻击续期 |
| 0x69C258 | 直接 | 仅区域动作表借用轰龙第 27 行和迅龙第 31 行，保留 SDK 动态物种身份 |

### 粉尘事件与原生回退

官方 `spawn.rs` 从宿主表复制 286 槽，替换第 5 槽的 DTI 查询。工厂为实例设置复制表，`0x6FB14` 原初始化完成后调用 `on_create`。本插件只在 0x0220、子种 2 的 `created` 回调检查表地址、DTI 槽及 `+0x12C` 原指针。先保存原函数到索引 3，再以 release 顺序写入包装入口。重复出生遇到已有包装只核对续行。遇到共享表或不匹配的槽时记录错误并保留原表。复制表属于当前提交的实现细节，升级 SDK 时需重查。

GU 1.4 的轰龙构造器 `0xE23440` 经过 `0xC9CF0 → 0xACC8C → 0x6D8C4 → 0x717B8 → 0x53985C`。`0x5398BC` 写入实例 `+0xFD8` 的适配表 `0x176BD78`，`0x539B9C` 在 `+0xFDC` 保存实例。`0xAD13C` 将该适配器交给特效系统。其 `+0x18` 入口 `0x53B728` 分派到 `+0x40` 的 `0x53B7E0`，最终 `0x53B848` 调实例第 75 槽。另两个调用 `0x121B15C` 和 `0x121B6CC` 对应 `0x10A5D7C` 构造的其他适配表。此处依据为静态调用链。

`r0` 为实例，`r1` 为原事件上下文，`r2` 为事件表，`r3` 为索引。桥帧 `+52` 保存来访 SP，栈顶是第五参。仅在种类 4、特定事件、非怒态且不属于保留的烟云事件时拦截。拦截时若有输出，在 `+8` 写 1，返回 0。其余调用原函数一次并保留返回值。`0x53B84C` 先保存返回值，再清理临时参数。未改写 `0x70028` 的代码或普通轰龙表。

### 部位更新与组合边界

`0xAE418` 调用通用更新 `0x6F5A4`，其早期虚调用都在最后的 `0x6F634` 部位写入之前。`0x6F638` 装入实例，`0x6F63C` 直接调用 `0x723D4`。原表没有同一时机的独立物种槽。本包在该函数入口只安装一次，索引 1 在大轰原更新前执行 `mt_parts_post`，其他物种直接走原续行。没有按帧轮询。合包前必须重查此处的唯一安装者，禁止叠加其他同址直挂。

六个 C/ARM 索引保持 0–5，直接安装跳过索引 3，按原索引保存续行。区域动作表入口 `0x69C258` 由大轰统一安装。

## 验收

独立包先检查四个单怪任务可见、双怪任务隐藏。进入 G4「坏天瓦解」观察自然巡逻、怒前怒后粉尘、红烟接触、推石和破坏部位后的模型，随后中止重进，并在原生轰龙任务确认回退。另行合包后再检查月迅双怪同场与双目标结算，按大轰、冰麒麟、大轰的顺序检查特效隔离。
