# GU 怪物行为语言 EM

## 原版怪物的无损导出与装回

| 文件 | 用途 |
|---|---|
| `.emc` | GU 1.4 的原始 rEnemyCmd 资源。21 张表中的脚本由 GU 解释器执行。 |
| `.emcasm` | 按原始顺序显示每条指令、全部操作数、标签、目录、共享区间及填充。用于对照反编译与定位游标。 |
| `.em` | 编辑怪物状态、函数、事件、条件分支、随机选招及动作请求。编译器生成原生表，数值比较、随机分支和函数调用都由 GU 执行。 |

从仓库根目录运行，RomFS 可通过 `MHGU_ROMFS`、`.env` 或 `--romfs` 提供。

```sh
tool=tools/mhgu-monster-extract/Cargo.toml
cargo run --release --manifest-path "$tool" -- --all --emit-asm --out monster-export/emc
cargo run --release --manifest-path "$tool" -- 1 --emit-asm --out monster-export/native
cargo run --release --manifest-path "$tool" -- --assemble monster-export/native/enemy/em001_00/main.em --out em001_00.emc
cargo run --release --manifest-path "$tool" -- --disassemble em001_00.emc 1 --out em001_00.emcasm
cargo run --release --manifest-path "$tool" -- --verify-romfs
```

`--all` 遍历 `nativeNX/arc` 下的 ARC，按资源类型 `0x3AABBA02` 读取 rEnemyCmd，包括事件包。每份 EMC 附一份 EM，`--emit-asm` 增加汇编。两份文本都要独立编回原始字节才能导出。`index.json` 记录 ARC、资源名、相对文件路径、大小和 SHA-256。怪物包以 ARC 名中的种类编号填写 EM 文件头，事件包以内部资源名填写。同名变体保存在各自 ARC 的子目录。相同产物可重复导出。需要替换已有差异文件时传 `--overwrite`。

`--disassemble` 接受单份 EMC 或恰含一份 rEnemyCmd 的 ARC，按 `--out` 的扩展名写出 EM 或 EMCASM。`--assemble` 同时接受 EM 和 EMCASM。普通 GU 文件的目录与 16 字节填充由编译器重建。自定义文件若含共享脚本、特殊保留字或填充，EM 尾部的 `layout` 保存这些布局信息。每个状态块的结束符由编译器生成，脚本内部额外的原生结束指令写作 `end;`。

### EM 脚本

文件头的 `version 1;` 声明语法版本。`species N;` 指定 GU 的怪物种类编号，同一种类的不同变体可以共用编号。SDK 加载源码时核对该编号与当前怪物种类。

```rust
version 1;
species 1;
actions { bite = 4:24; }
state { attack = 1; }

think {
    state[0] {
        self.check_current_target();
        self.select_target(TargetSlot::Primary, TargetFilter::Player, 0, 0);
        if self.phase == 1 { run state.attack; }
    }
    state.attack {
        if self.query(12) {
            random {
                60% => actions.bite();
                40% => follow_up();
            }
        }
    }
}

fn follow_up() { action[2:7](); }
events { flash[0] { action[1:24](); } }
```

- `think` 和 `events` 分别定义主表状态与事件。顶层 `fn name() { ... }` 定义无参数、无返回值的函数。状态、事件或其他函数可直接写 `name();`，支持先调用后声明。函数正常结束或执行 `return;` 时，GU 从调用点的下一条语句继续。
- 每个函数占用 GU 表 1 的一个槽位（0 至 255）。编译器先预留所有显式槽位，再按声明顺序给其余函数分配最小可用编号，包括未调用的函数。可以在声明前写 `@slot(7)` 固定编号，也可写 `@slot(table = 1, index = 7)`。固定槽之前的空缺生成只有结束指令的脚本。重复名称、重复槽位或第 257 个函数都会报错。
- 原版 EMC 只保存编号。导出的声明形如 `@slot(7) fn func_7() { ... }`。可以重命名函数并同步修改引用，或调整声明顺序；注解使原生代码仍能按原编号找到它。`if script.previous_function == follow_up { ... }` 按函数名比较上一次记录的函数编号。
- 顶层 `state { attack = 1; }` 为主表编号起别名，声明可写在引用前或后。`state.attack { ... }` 与 `state[1] { ... }` 定义同一槽位，`run state.attack;` 等价于 `run state[1];`。别名只保存在源码中，从 EMC 导出时显示原生编号。
- `run state[N];` 在主表执行状态 N，区域路线用 `run area_route;`，对应原生指令 `9E 00 00`。需要指定两个字节时写 `run area_route A B;`。函数和事件中的 `advance N;` 对应同一条 `0x20` 的子表路径，GU 消耗操作数并推进游标。
- `repeat RepeatMode::Count 3 { ... }` 对应原生循环。`break;` 跳至循环结束标记。`RepeatMode::Forever` 保留第二操作数但结束标记直接回跳，`RepeatMode::CounterLimit` 在循环尾递增 `status+0x5ccb` 后与操作数比较。GU 为每只怪物保存一组循环参数和续行地址，嵌套执行时共用这些字段。
- `random` 使用 GU 的加权选招，`random saved_roll` 使用已保存的随机值。`match` 保留分支顺序、重复标签和空分支。原始脚本若在首个标签前含指令，导出器将该区间放在 `before_cases { ... }`；GU 的分支扫描会越过这一段。连续的 `else` 也按原顺序写回。
- `match` 和 `random` 的默认分支为空或只含空操作时，统一导出为 `else => {}`。原有空操作的编码保存在 EM 末尾的 `encoding` 段。直接编回或只改注释、排版时可还原原始字节。修改某个脚本槽的指令后，该槽按新正文编译，空分支只生成分支标记。手写 EM 可以省略 `encoding`。
- 动作和条件使用各自的操作数类型。`self.target_kind(TargetSlot::Secondary) == TargetKind::Palico` 检查次目标槽。`self.distance_band_3d_profile(TargetSlot::Primary, 2) <= DistanceBand::Second` 使用怪物距离表第 2 行中的第 2 个阈值。四个阈值从 `First` 到 `Fourth` 按表内位置命名，实际距离由怪物资源提供。`self.target_distance_xz(slot) <= 600` 则直接编码距离 600，磁盘值为 6。尚未命名的值可以写整数。
- `self.query(N)` 把编号交给当前怪物类。`if self.query(12)` 匹配返回值 1，`if !self.query(12)` 走其余分支。需要区分多个返回值时写 `match self.query(2)` 或 `if self.query(2) == 2`。原版类已确认的返回枚举仍可用于比较。
- 当前阶段写作 `self.phase`，重置阶段用 `self.reset_phase()`。选择和检查目标使用当前怪物的方法。其他当前值也用属性，例如 `self.variant`、`self.area`、`self.next_area` 和 `self.destination_area`。计算或判断使用函数，例如 `self.health_ratio()`、`self.enraged()` 和 `self.has_cross_area_route()`。怪物提出换区请求时可用 `self.has_area_change_request()` 判断，已选出通往另一区域的路线时可用 `self.has_cross_area_route()` 判断。`self.at_next_area()` 比较当前区域和下一站。`self.init_area_route(...)`、`self.sync_position(...)` 等移动操作也由当前怪物执行。
- `self.species_command(id, arg)` 和 `self.run_species_callback()` 调用当前怪物类各自的原生命令入口。`self.target_counter_clear()` 按怪物种类和主目标查询计数，具体判定见操作码 `0x86`。
- `self.health_ratio()` 返回剩余体力比例，`0.4` 和 `40%` 是同一阈值。原生 EM 将 `if self.health_ratio() <= 40% { ... }` 编为 GU 的整数百分比比较，导出时保留百分号。
- 每只怪物有自己的脚本变量，例如 `self.script_vars[2] = 1;` 和 `if self.script_vars[2] == 1 { ... }`。状态参数使用 `script.state_parameter` 读写，`script.repeat_counter = 0;` 设置 `RepeatMode::CounterLimit` 的计数。本次解释的临时值使用 `script.local_value` 读写。以上赋值都接受 0 到 255 的整数字面量。
- 用途尚未确认的内置操作写作 `script.condition(id)` 或 `script.command(id, ...)`。原版总是跳过 then 段的条件写作 `script.disabled(id)`。这些编号可在操作码目录中查到。`nop[0x06](a, b);` 保留原始空操作；自定义资源可用 `native(0xNN, ...)` 保留未配对的指令。[原生操作码依据](../../docs/reference/emc-opcode-catalog.md)
- 脚本通过 `action[group:slot]()` 提出动作请求。GU 调用怪物类的虚表槽 127 处理该请求，组号或槽号改变时再次调用，直到两个编号稳定。

安装到模组的 `romfs/nativeNX/enemy/<类名去掉 u 后转小写>/main.em` 或 `main.emc`。SDK 先查源码，再查二进制。原生表在怪物初始化取得首条脚本前绑定，实例持有相同的表直到析构。低级汇编只在宿主工具中使用。[运行时与回放](../../plugins/mhgu-sdk-runtime/docs/monsters.md#怪物行为服务)

### 移动模式与目标类型

| 枚举 | 成员与原生值 |
|---|---|
| `MoveMode` | `Ground = 0`、`Air = 1`、`Float = 2`、`Hover = 3`、`Submerged = 4`、`Wall = 5`、`Ceiling = 6` |
| `TargetKind` | `None = 0`、`Player = 1`、`Palico = 2`、`Monster = 3` |

### 事件表

`events` 中的事件名对应以下原生表。省略槽号时使用默认槽，显式的 `flash[0]`、`notice[1]` 等直接指定表内索引。

| 事件名 | EMC 表 | 默认状态槽 | 语义说明 |
|---|---|---|---|
| `area_change` | `tbl2` | `0` | 换区 / 区域切换触发 |
| `notice` | `tbl3` | `0` | 发现目标 / 进入警戒 |
| `alert` | `tbl4` | `0` | 警觉 / 索敌与目标切换 |
| `aggro` | `tbl5` | `0` | 首次进入战斗 / 仇恨建立（`status+704 == 0`） |
| `reaggro` | `tbl5` | `1` | 战斗中再次仇恨 / 同区重接敌（`status+704 != 0`） |
| `eat` | `tbl6` | `0` | 捕食 / 进食 |
| `phase_step` | `tbl7` | `0` | 阶段推进 |
| `status_timer` | `tbl8` | `0` | 状态计时回调 |
| `enrage_phase3` | `tbl9` | `0` | 狂暴 / 三阶段触发 |
| `terrain_route` | `tbl10` | `0` | 地形路径 / 移动路线 |
| `retreat` | `tbl11` | `0` | 撤退 / 脱离 |
| `fallback` | `tbl12` | `0` | 通用回退分支 |
| `flash` | `tbl13` | `0` | 闪光受击反应 |
| `group16` | `tbl14` | `0` | 16 组特殊行为 |
| `reserved15` | `tbl15` | `0` | 保留事件表 15 |
| `special_mode` | `tbl16` | `0` | 特殊模式切换 |
| `exhaust_eat` | `tbl17` | `0` | 疲劳后进食 |
| `waypoint_route` | `tbl18` | `0` | 路点巡逻路线 |
| `exhaust_end` | `tbl19` | `0` | 疲劳结束恢复 |
| `zone_reset` | `tbl20` | `0` | 区域重置 / 归位 |

### EMCASM

`emcasm 1` 文件头后跟 `species N`。每行一条指令，`//` 开始注释。`table` 与 `slot` 使用标签引用目录和脚本起止，`align4` 为目录对齐。`action G S`、`call_macro N` 等助记符保留原始操作数。`op_XX` 后的字节按磁盘顺序排列，块开始、case、else、结束标记均占独立一行。`bytes` 保留头部、填充和其他原始数据。
