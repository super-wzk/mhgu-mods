# mhgu-monster-dsl

MHGU 怪物行为 `.mbh` DSL 的词法、语法、编译器、IR 反编译器、原生 `EMC` 直编器及 `.mbhb` 二进制编解码库。

## 1. 顶层结构与块级关键字

| 关键字 / 语法 | 作用域 | 说明 |
|---|---|---|
| `mbh 1;` | 文件头（可选） | 指定 `.mbh` DSL 版本，目前仅支持 `1` |
| `monster <u16>;` | 文件头（必需） | 指定目标怪物种类编号（`MonsterKind`） |
| `actions { <name> = <group>:<slot>; ... }` | 顶层 | 定义动作别名，后续可用 `actions.<name>` 引用 |
| `<name> = <group>:<slot>;` | 顶层 | 顶层简写动作别名定义 |
| `use <ns>::<name> [as <alias>];` | 顶层 | 导入扩展谓词或效应；省略 `as` 时以 `<name>` 为局部别名 |
| `remap { on ... }` | 顶层 | 动作请求拦截/替换规则块 |
| `on <action_ref> [priority <u8>] => { ... }` | 顶层 / `remap` | 单条动作拦截规则；支持 `group:*` 组通配与优先级（默认 `0`） |
| `after <action_ref> [priority <u8>] => { ... }` | 顶层 / `after { ... }` | 动作结束后的衔接触发规则 |
| `think { state[idx] => { ... } ... }` | 顶层 | `tbl0` 主思考表（`TriggerKind::Think`, `group = 0`） |
| `events { <event>[state] => { ... } ... }` | 顶层 | `tbl2..=20` 语义事件表（`TriggerKind::Think`, `group = 2..=20`） |
| `state[idx] [priority <u8>] => { ... }` | 顶层 / `think` | 直接声明思考状态规则（`idx` 为 `0..=255`） |
| `macro[idx] [priority <u8>] => { ... }` | 顶层 | `tbl1` 宏子程序规则（`TriggerKind::Macro`, `group = 1`） |

`<action_ref>` 支持 `group:slot`、`group:*`（仅 `on` 支持通配）、`action[group:slot]` 与 `actions.<name>`。

## 2. `events` 语义事件表

`events { ... }` 将原生 `EMC` 表 `2..=20` 映射为怪物猎人社区习惯的语义事件名（默认状态槽为 `0`；`reaggro` 对应 `tbl5[1]`）：

| 事件名 | EMC 表 | 默认状态槽 | 语义说明 |
|---|---|---|---|
| `area_change` | `tbl2` | `0` | 换区 / 区域切换触发 |
| `notice` | `tbl3` | `0` | 发现目标 / 进入警戒 |
| `alert` | `tbl4` | `0` | 警觉 / 索敌与目标切换 |
| `aggro` | `tbl5` | `0` | 首次进入战斗 / 仇恨建立（`status+704 == 0`） |
| `reaggro` | `tbl5` | `1` | 战斗中再次仇恨 / 同区重接敌（`status+704 != 0`；禁止写 `aggro[1]`） |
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

对于默认状态槽为 `0` 的事件名，可通过 `<event>[state]` 指定其他状态槽（如 `notice[1]`）；`reaggro` 固定对应 `(5, 1)`，不允许再附加 `[state]`。

## 3. 语句、控制流与动作结果关键字

| 关键字 / 语句 | 适用上下文 | 说明 |
|---|---|---|
| `if <cond> { ... } [else { ... }]` | 所有规则体 | 条件分支；支持 `else if` 链式展开 |
| `match <expr> { <lit> => { ... } ... else => { ... } }` | 所有规则体 | 按字段值分支（如 `match self.move_mode`、`match quest.rank`） |
| `choose { <p>% => <stmt>; ... }` | 规则体 | 按权重百分比随机选择分支（支持单条结果或 `{ ... }` 动作序列） |
| `action[g:s]();` / `actions.<name>();` | `think`/`events`/`macro`/`after` | 依次请求动作；在 `{ ... }` 序列中会展开为带 `after` 前置条件的连续出招 |
| `force(<action>);` | `on` / `remap` | 强制替换为指定动作（`TransitionMode::Force`） |
| `interrupt(<action>);` | `on` / `remap` | 中断当前动作并切换（`TransitionMode::Interrupt`） |
| `replace(<action>);` | `on` / `remap` | 常规替换目标动作（`TransitionMode::Normal`） |
| `block;` | `on` / `remap` | 拦截本次动作请求（`VmOutcome::Block`） |
| `goto state[idx];` | 规则体 / `EMC` 直编 | 跳转到指定 `think` 状态槽 |
| `call macro[idx];` | 规则体 / `EMC` 直编 | 调用 `tbl1[idx]` 宏子程序 |
| `wait(<frames>);` | 规则体 / `EMC` 直编 | 等待指定帧数 |
| `nop;` | 分支 / `choose` | 空操作，继续执行后续或回退原生逻辑 |
| `native;` | 规则体 | 显式结束当前规则并回退 GU 原生行为（`RetNative`） |
| `<ns>::<effect>(<u16>);` / `<alias>(<u16>);` | 规则体 | 触发通过 `register_effect` 注册的 Rust 扩展效应（`EffectId` + 16 位参数） |

## 4. 条件表达式、内建字段与方法

条件表达式支持逻辑组合 `&&`、`||`、`!` 与括号 `( ... )`，比较运算符支持 `==`、`!=`、`<`、`<=`、`>`、`>=`，以及方法形式 `.eq(v)`、`.lt(v)`、`.le(v)`、`.gt(v)`、`.ge(v)`、`.between(min, max)`。

### 内建字段（`self.*` / `quest.*`）

| 表达式 | 类型 / 范围 | 支持的比较 / 方法 | 对应底层数据源 |
|---|---|---|---|
| `self.hp` | 百分比 `0%..=100%` | `<`, `<=`, `>`, `>=`, `.lt()`, `.le()`, `.gt()`, `.ge()`, `.between()` | `health_ratio` (`status+880 / 884`) |
| `self.target_distance()` | 距离 `>= 0` | `<`, `<=`, `>`, `>=`, `.between(min, max)` | `actor+5132` |
| `self.target_angle()` | 角度 `0..=180` | `<`, `<=`, `>`, `>=`, `.between(min, max)` | 目标相对朝向角 |
| `self.target_dy()` | 高度差 `>= 0` | `<`, `<=`, `>`, `>=`, `.between(min, max)` | `|target0.y - status.y|` |
| `self.ground_height()` | 离地高度 `>= 0` | `<`, `<=`, `>`, `>=`, `.between(min, max)` | `|status.y - ground_y|` |
| `self.area` | `u8` | `==`, `!=`, `.eq()` | `actor+4180` |
| `self.sub_kind` | `u8` | `==`, `!=`, `.eq()` | `actor+46580` |
| `self.emc_mode` | `u8` | `==`, `!=`, `.eq()` | 当前 `EMC` 模式（`0x6F`） |
| `self.state` | `u8` | `==`, `!=`, `.eq()` | `actor+29437`（`EmcState`） |
| `self.move_mode` | `u8` / `MoveMode` | `==`, `!=`, `.eq()` | `status+442`（`0..=6`） |
| `self.target_kind` | `u8` / `TargetKind` | `==`, `!=`, `.eq()` | `status+560` |
| `quest.rank` | `u8` / `QuestRank` | `==`, `!=`, `<`, `>=`, `.eq()`, `.lt()`, `.ge()` | `status+704` |
| `quest.map` | `u8` | `==`, `!=`, `.eq()` | `status+23734` |
| `self.enraged` | `bool` | 直接作布尔 / `!self.enraged` | `status+1285 == 1` |
| `self.fatigued` | `bool` | 直接作布尔 / `!self.fatigued` | `status+1304 != 0` |
| `self.ferocious` | `bool` | 直接作布尔 / `!self.ferocious` | `status+24051 != 0`（狞猛化） |
| `low_hp` | `bool` 简写 | 等价于 `self.hp < 30%` | `health_ratio < 0.30` |

### 内建函数式谓词

| 谓词 | 参数 | 说明 |
|---|---|---|
| `self.prev(action[g:s])` | 动作引用 | 上一个执行的动作是否匹配（`actor+29666/29667`） |
| `self.curr(action[g:s])` | 动作引用 | 当前正在执行的动作是否匹配（`actor+29664/29665`） |
| `self.part_broken(idx)` | `u8` | 指定部位是否已破坏 |
| `self.has_target()` | 无 | 0 号目标槽是否有效（`status[564] != 0xFF`） |
| `self.has_target_slot(slot)` | `u8` | 指定目标槽 `slot` 是否有效 |
| `self.actor_flag(bit)` | `u8` (`0..32`) | 检查 `actor+4200` 标志位 |
| `self.status_flag(bit)` | `u8` (`0..32`) | 检查 `status+2392` 标志位 |
| `<ns>::<pred>(<u16>)` / `<alias>(<u16>)` | `u16` | 调用通过 `register_predicate` 注册的 Rust 自定义谓词 |

## 5. 内建枚举常量

| 枚举名 | 成员与数值 |
|---|---|
| `QuestRank` | `Low = 0`, `High = 1`, `Arena = 2`, `G = 3` |
| `TargetKind` | `None = 0`, `Player = 1`, `Monster = 2` |
| `MoveMode` | `Ground = 0`, `Air = 1`, `Float = 2`, `Hover = 3`, `Submerged = 4`, `Wall = 5`, `Ceiling = 6` |
