# MHF-Z 怪物转换工具

`mhfz-monster-port` 从标准画质的 Frontier 怪物 PAC 生成 GU 1.4 敌人 ARC，同时生成物种插件可直接包含的 Rust 绑定。每个怪物使用一份 TOML 配置。模型和骨骼动作可以独立转换；加入行为配置后，工具还读取原始 EMD 和 Vita ELF，生成 GU EMC 和动作映射。

本体模型可用顶层 `detached_objects` 排除指定的 FMOD 对象。索引使用原始 FMOD 顺序，从零开始。骨架编号保留，重复、越界或排除全部对象会停止转换。

可选的 `[appearance]` 从 Vita 的 `directory` 指针表读取对象、局部材质槽和显示值。`base` 给出变种的初始表顺序，`by_stagger` 的每一项将一张覆盖表绑定到首次耗尽耐久的部位。`preserve` 指定由其他回调管理的表，例如尾巴。工具在原本体组之后为每种可见条件分配独立 GU 组，按实际覆盖的顶点计算包围球。`break_rows`、`count` 和 `species` 指定物种的 28 字节破坏记录，生成部位、次数与登记位的绑定。转换需要 `--vita`。

可选的 `[body_phases]` 为分阶段换肤的蒙皮模型生成按个体切换的绘制组。`enraged`、`awakened` 按原图索引给出两组目标图，`visibility_directory` 与 `break_bits` 指定成对的部位显隐表及选择位。`overlay_object` 和 `inverse_image` 指定觉醒专用的反源色混合层，使用该对象的灰度顶点强度和 GU 的无光照材质。阶段和破坏状态由物种插件提交。使用此布局时，尾尖与断面一同由显隐表管理。参见[霸种的源表与配置](../../plugins/em110-supremacy-doragyurosu/port.toml)。

可选的 `[tail]` 指定离体对象 `object`、切断规则地址 `rule` 与起始关节 `joint`。本体可用 `attached_object` 指定整组，或用 `attached_materials` 取用共用对象内的尾部材质并生成独立显示组。`object` 同时列入 `detached_objects`。工具按同一骨架和材质目录生成独立尾模型，从源剥取点读取局部落点偏移，从 EMD 的独立耐久和 `mhfdat.bin` 的物种剥取表生成 DTT、DTP 与五个 GU 剥取库。目标物品逐项显式映射，权重和次数从原表读取，缺少物品对应关系时转换会报告源 ID。 可选的 `[gathering]` 用 `items` 声明已核实的两作物品 ID 对；仅移植本体剥取时可独立启用。身体剥取行（标志 1）和尾巴行（标志 3）分别产生 GU 类型 0、1，保留各行的次数、半径和独立权重。身体剥取关节使用本体骨架重映射。

`item-descriptions --dat "$MHFZ_DAT" ID ...` 按原版物品 ID 从 PC `mhfdat.bin` 导出 CP932 描述，按传入顺序写出以 NUL 分隔并终止的原始字符串。霸种冥雷龙打包时将其转成日文 UTF-8 素材描述，旧称文字和分行随原版。

## 转换另一个怪物

本体资源按 GU 怪物 ARC 的依赖顺序写入，依次为纹理、材质（MRL）和模型（MOD）。后两项共用内部路径，由资源类型区分。

在仓库根目录运行。这个示例读取物种 143 的原始 PAC，把内部路径和 SDK 资源声明写为目标编号 109。

```sh
cargo run --release --manifest-path tools/mhfz-monster-port/Cargo.toml -- \
  --profile tools/mhfz-monster-port/examples/em143.toml \
  --dat "$MHFZ_DAT" --romfs "$MHGU_ROMFS" --output dist/em109_00.arc
```

复制 [em143.toml](examples/em143.toml)，按源 PAC 填写以下字段。构建机需要 Rust；启用行为转换时还需要一个能导入 Unicorn 2 的 Python，可用 `--python` 指定。

| 字段 | 如何选择 |
| --- | --- |
| `target` | GU 目标基础物种号（`1..=255`）。任务、插件和归档文件名应使用同一编号。 |
| `target_variant`（可选） | GU 目标变种号（`0..=15`，默认 `0`）。生成 `emXXX_YY` 资源路径与 `MonsterKind::large(target, target_variant)`。 |
| `pac` | 相对 Frontier `dat` 根目录的源文件。用任务变种实际加载的标准画质包。 |
| `model_member`、`textures_member`、`motion_member` | PAC 中模型与骨架子包、纹理包、动作目录的索引。目前从模型子包的成员 0 和 1 读取 FMOD、FSKL。 |
| `root`、`tag` | 指定所选骨架根的序号及动作节点标签。工具按节点顺序与轨道数核对每个片段。 |
| `motion_groups`（可选） | 默认读取所有动作组。一个动作目录含多套骨架时，显式指定与当前模型对应的组号，如 `[0, 1]`。其余组的槽保留为空；行为引用空槽会报错。 |
| `synchronized_motion_tags`（可选） | 同一帧同时驱动多套骨骼标签时，按源通道顺序给出额外标签。转换器在同一 LMT 槽内合成各标签的轨道，每个通道的空槽用该通道待机 1 补齐。 |
| `omitted_motion_slots`（可选） | 显式保留为空的源片段号。用于已调查、与当前骨架不匹配的特殊片段。 |
| `root_motion`（可选） | 导出骨架根的第一个子节点相对起始姿势的平移到 GU 根轨。局部位移骨使用绑定平移，续段携带的绝对位移只参与根轨差分。 |

`--output` 指定 ARC 文件，旁边的 `*.bindings.rs` 声明 `SPECIES` 和 `RESOURCES`。插件将它们传给 `SpeciesManager::register`。动作库保留源片段的空槽；一个源 MOT 帧写为一个 GU LMT 采样间隔，按局部平移、旋转和缩放通道生成 LMT。短曲线在同一片段内保持末值。转换后工具逐项解包核对 ARC，并检查行为引用的片段和起始帧。

已用原始 `em143.pac` 验证全目录转换，得到 38 个骨骼和 23 个有效片段。对含多套轨道的 `em144.pac`，显式选择 `motion_groups = [0]` 后得到 48 个骨骼和 27 个有效片段。这两项验证覆盖资源输出。

`Mixed12` 曲线在每个键的模式字段为 `0x0002_0000` 时按 Hermite 插值。霸种冥雷龙的源动画通道及特殊轨道布局见[移植调查](../../docs/doragyurosu-supremacy.md#动作包与转换状态)。

`[legacy_ai]` 为支持的旧式物种读取 Vita 选招表、旧宏续行与距离表。生成的 EMC 在主表待机槽 0、3 进入插件的决策动作。插件负责原版索敌和空中动作入口，按所选目标查询原版距离带和动作宏，并在宏结束时交回 EMC。`[combat].legacy_strikes` 指定旧式攻击行地址、行数和形状指针目录，生成相同 GU HDE 与 HTS 输出。`legacy_family` 可在单个攻击项中指定独立的行和形状目录。锚点 126 是壳体世界坐标，`shell_joint` 可显式把特定局部关节形状转换为壳体坐标。`gu_stun` 对超过 GU 单字节有符号范围的源气绝量提供逐行覆盖。使用实例见[霸种配置](../../plugins/em110-supremacy-doragyurosu/port.toml)。

原版用代码生成的共用模型壳体，在 `[effects].common_shell_meshes` 中指定 FMOD 对象、寿命、缩放和颜色曲线。运动曲线可选。混合默认使用加法。`alpha_blend = true` 选择 Alpha 混合，`reverse_subtract = true` 使用源 Alpha 与反源 Alpha 做反向减法。两项混合选项互斥。转换器从共用模型库读取网格和材质，生成可在 GU 世界位置播放的特效路由。

## 任务图标

`quest-icon` 读取解码后的 PC `mhfdat.bin` 头部偏移 `0x51c` 所指的半字表，按源物种号选取 `micon128.bin` 的 PNG 成员，导出保留透明度的独立 RGBA8 TEX。极吼的物种号为 146，表值为 120。极吼打包脚本会生成散文件，也可单独转换。

```sh
cargo run --release --manifest-path tools/mhfz-monster-port/Cargo.toml --bin quest-icon -- \
  --dat "$MHFZ_DAT" --species 146 --output species_icon.tex
```

## 怪物音效

可选的 `[sound]` 指定共用请求文件 `requests`、导出的最后一个请求号 `last_request`（含）及各音库的 `name`、`snp`、`program`。路径相对 `--dat`。极吼的两份 SNP 均为双成员 MOMO。成员 0 经 JKR 解压得到 `Head / Prog / Smpl / Vagi`，成员 1 是单声道 48 kHz Ogg。每份 SNP 提供音符区间、样本和波形切片。动作帧和播放条件由包外的游戏逻辑提供。

Vita `818DF67A` 加载 `sound/em999.snd` 及怪物音库。`em999.snd` 成员 2 的 `dbsT` 含 510 个请求。`82031AF8` 取请求的 program 偏移与音符，`82031336` 按选中的 program 和音区定位样本。物种 146 的 EMD `root[2]` 第 146 行（每行 52 字节）在偏移 2、3 都是 146。`818DDA22` 在默认请求时取偏移 3，调用方显式传入 243 时保留 243。

| 源音库 | 有效 program | 源波形数 | 生成绑定及 ARC 内 SRQR/SBKR 共用路径 |
| --- | ---: | ---: | --- |
| `sound/em146.snp` | 146 | 55 | `SOUND_BASE` · `sound\se\em\em057_11\base` |
| `sound/em146_plus.snp` | 243 | 34 | `SOUND_PLUS` · `sound\se\em\em057_11\plus` |

此配置各导出请求 0–99，覆盖两个程序的全部音区。每个绑定为 `&'static core::ffi::CStr`，可直接传给 `Bank::new`。运行时传原请求号 `u8`，SRQR 按 `4096 + id` 查找。SBKR 记录对应音区的音量、音高和波形路径，同库内引用同一波形的请求共用一份 ADPCM。两组资源都随敌人 ARC 打包。

只使用部分请求的音库可用 `cues` 明确列出原请求号。未填写时转换整个 `0..=last_request` 范围。霸种的补充库 program 254 使用请求 0–20。

### 通用动作音轨

极吼配置的 `motion_timeline` 读取 PC `mhfdat.bin` 头部偏移 `0x8FC` 所指的物种目录。Vita `816B731C` 通过运行时头部的 `+0x900` 指针取表，`81D93642` 为物种 146、变种 11 保留默认目录。每个片段占 8 字节，含源文件偏移和行数。每条事件占 16 字节。前两个半字为 MOT 帧和原请求号，第 4 字节为骨索引。在这份物种表中，偏移 5–13 全为零。最后一个半字为 0 时，`81D94D44` 走默认 program 146。值为 1 时，`81D94382` 通过 `81B35D6E` 选 program 243。

生成绑定 `motion_sounds(clip: u16) -> &'static [(u16, bool, u8, u16)]` 返回该片段的事件，字段依次为源 MOT 帧、是否使用 plus 库、原请求号和 GU 骨索引。事件按帧升序，同帧保持原表顺序。空槽返回空切片。运行时用实际播放的区间处理跨帧、循环和从中途起播的动作。Vita `81733142` 在普通推进时检查当前帧 ≤ 事件帧 < 下一帧。

成品共 110 个片段含 974 条通用音轨事件，其中 913 条使用基础库，61 条使用 plus 库。片段 8 的第 30 帧依次从骨 9 播放请求 0、从骨 3 播放请求 9。出场片段 195 从第 20 帧开始时，第一条是基础库请求 20，挂骨 22。已用物种 146 的原始目录回放 Vita `81D93B1C`，放行帧检查后逐项核对了全部 200 个槽的库、请求、帧和挂点。另保留原版帧判断，以 30 Hz 逐刻核对了片段 8、151、177 以及片段 195 从第 20 帧到第 124 帧的出场段。

### 极吼动作回调中的直接请求

下表均使用 plus 库。帧号来自 Vita `81D97044` 接收的 MOT 帧参数，片段号对应 `81D97F38` 执行的虚表槽 `451 + clip`。坐标来自各调用点传给 `818DDBB4` 的位置。骨号为源骨号。标为落点时，回调用地面高度替换 Y。

| 片段 | 源帧 → 请求号 | 触发条件和位置 | 播放调用地址 |
| --- | --- | --- | --- |
| 19 | 94 → 20 | 本体位置 | `81B43334` |
| 113 | 4 → 9，180 → 11 | 电量等级非零。前者在本体，后者在骨 26 落点，放电前检查等级 | `81B43934`、`81B439D2` |
| 115 | 24 → 9，182 → 11 | 动作组 5 且电量等级非零。位置同 113 | `81B43A7E`、`81B43B1C` |
| 130、165 | 58 → 3 | 极吼特殊阶段且电量三级，分别在骨 16、9 的爪雷落点 | `81B43CAE`、`81B44D34` |
| 155 | 84 → 30 | 电量三级且通过 `816B2CCC` 变种检查，骨 31 落点 | `81B44446` |
| 172、181 | 110 → 33 | 电量等级非零，骨 32 落点 | `81B44F58`、`81B45B8E` |
| 174 | 208 → 32 | 本体位置 | `81B45644` |
| 175 | 88 → 30 | 电量三级，骨 26 落点 | `81B457DC` |
| 179、180 | 102 → 16 | 极吼变种，分别在骨 16、9 落点 | `81B45914`、`81B45A46` |

另外，`81B42410` 以 30 Hz 逻辑时钟和源骨 0 播放带电音。一级每 29 刻请求 0。二级每 31 刻请求 1，每 24 刻请求 6。三级每 23 刻请求 22，每 24 刻请求 4。三级跳过出场等待动作 `0:18`，极吼片段 182 等隐藏状态还受函数入口条件约束。离体攻击和状态回调由各自的触发器定位并计时。

## 转换选招和动作请求

```sh
cargo run --release --manifest-path tools/mhfz-monster-port/Cargo.toml -- \
  --profile plugins/em108-howling-zinogre/port.toml \
  --dat "$MHFZ_DAT" --romfs "$MHGU_ROMFS" --vita mhfz/eboot.bin.elf \
  --output dist/em108_00.arc
```

行为表地址与本仓库分析的 Vita 可执行文件版本配套。新物种需从对应版本确认入口。字段和实例如下。见[极吼配置](../../plugins/em108-howling-zinogre/port.toml)。

| 行为字段 | 消费方式 |
| --- | --- |
| `source`、`variant` | 原版任务中的 FZ 物种、变种，用于 Vita 动作分派的离线场景。 |
| `selector`、`distances` | 解压后 `mhfemd.bin` 的 `root[9]` 脚本索引，以及 Vita 目标距离阈值表地址。 |
| `ai_descriptor`、`actor_vtable`、`motion_table` | Vita AI 描述符、实际动作对象的虚表、每行 12 字节的动作记录表地址。工具从描述符第 18 个指针读取子脚本表。 |
| `opening` | 按源动作标识和等待片段生成一次性状态 0，完成后进入常规状态 1。物种模块负责等待条件和固定派生。 |
| `initial_actor_bytes` | 以 `[偏移, 值]` 指定源初始化函数写入的字段。参数查询读取 EMD 物种描述符中的 40 字节动作行。 |
| `directional_actions` | 在相反朝向下分别运行指定动作，左右结果有差异时用 GU 0x2E 选定整段序列。 |
| `runtime_actions` | 需按运行时条件处理的源动作组和槽。生成的 `source_action(action)` 保留请求身份，即使两个请求使用同一片段也可分别处理。 |
| `allow_partial_traces` | 默认关闭。打开后允许对已取得片段、但未抵达原生完成回调的动作生成预览序列。每个请求在标准错误输出其片段、起始帧和停止原因。 |

当前编译器支持 `83` 距离分段、每段合计 32 的 `80` 权重、`82 03` 子脚本、叶子中的 `05 group slot 00`、已识别的 `22` 距离分支及对应 `FF` 终止符。生成的 GU 主表通过 `16` 比较三维距离，叶子 `22` 用 `58` 比较水平距离。每轮进入一个距离档，使用 `02` 读取本轮随机值、`14` 调用宏、`00` 请求动作。编译器按 GU 的 16 位随机字对 100 取余后的实际频数生成分支。余数 0–31 和 36–99 可直接选招，32–35 各对应一个含八个源桶的子组，组内按同样规则细分，最多使用三个随机字。每个源槽位恰占 1/32，同招的相邻槽位共用分支。生成绑定中的 `motion(action)` 给出 GU 片段号、起始采样和源入场/退出混合值。

原生动作跟踪在一个静止场景中记录主动画通道。遇到 `8173331C` 门槛并在同一处理刻请求下一片段时，从 VFP 的 `s0` 读取源帧，写入当前动作的 `handoff(action)`。日志的五项依次为片段、起始帧、入场混合、退出混合和续段源帧，最后一项为零表示没有记录到提前切换。相同片段的收招和提前切换分别保留动作槽。依赖任务状态、动画跨帧、地面和命中结果的逻辑由物种插件实现。未识别的配置字段、脚本结构、骨架、材质或动作通道会报错。

## 攻击判定和粒子

| 输入 | 产物与约束 |
| --- | --- |
| `[combat]` / `[[combat.attacks]]` | `sdt_family` 选取解包后 SDT 的家族。`name` 命名插件绑定，`source_row` 选取 40 字节攻击行，`duration` 为覆盖原值的 30 Hz 逻辑刻数，HDE 以两倍采样数写入；若置位 `spawn_tick_consumed = true`，转换器先扣除生成当刻已被消费的 1 个逻辑刻再乘 2 写入。按攻击行内的形状组索引解析 32 字节目录，按 FSKL 重映射关节，生成 HDE 与 HTS。同组资源复用。支持绑骨形状、源锚点 127 的世界坐标形状和 121 的定向形状，同组可含多个胶囊。缺省持续时间来自 SDT，壳体倍率来自 SDT 参数表。转换器按小端 16 位读取 SDT +6 的受击反应。源值 1、2 可直接写入 HDE，其余源值须用 `gu_reaction` 显式选择 GU 对应反应。攻击属性支持物理和源行自带的雷属性，遇到其他编码会报错。SDT +14 的防御击退分级写入 HDE +11；SDT +10 的防御位写入 HDE +8（`0x80` 对应位 `0x20` 强化防御可防）和 HDE +9（`0x200 \| 0x400` 对应位 `0x01` 不可防御）。SDT +33 的气绝基础值写入 GU HDE +29。SDT +20 含麻痹位 4 时，将该位和 +24 的剂量写入 HDE +16、+24。 |
| `[combat.defense]` | `sphere_table` 是 Vita 身体表地址，`perception_table` 是当前变种的 Vita 感知表地址。可选的 `wall_sphere_table` 与 `push_sphere_table` 分别读取 `[x, y, z, radius]`，生成 GU DTB 偏移 `+132`（`712A4` / `A71AC` 墙体推回球，写入两行以覆盖不同任务组）与 `+136`（`712E8` 角色互推球）；省略时墙体行保持零半径且省略互推节。DTT 将默认视野行的最大距离、上/下高度和水平半角转换为 GU 原生视野行。当前支持从角色位置探测、最小距离为零且最大距离与两侧高度均有限的配置。`species`、`rank`、`zones`、`initial_bank`、`alternate_bank` 选取 EMD 体力、部位耐久及肉质。生成 BDD、DTB 与 DTT。GU 在 `4BD24` 成对绑定 DTB 与 DTT。DTB 将源模型的基础缩放设为 1 并提供 16 对中立反应方向参数。可选的 `part_staggers = true` 使 GU 在越过部位耐久阈值时请求原生硬直动作，默认关闭。`hunter_recognition_frames` 指定 GU 对单个猎人的识别保留时间，写入 `71304` 返回的 DTB 计时行，范围 0–32767，默认 0。DTT 提供源物种战斗参数。BDD 保留肉质区、硬直部位与可表示的破坏条件。进攻与受击可独立转换。 |
| `[combat.action_parameters]` | `species` 选择 EMD 参数表，`fields` 按行和字节偏移导出有名的 `f32` 或 `i16` 常量。 |
| `combat.placement_tables` | 从 Vita ELF 的 `address` 读取 `count` 对有符号 32 位整数。极吼用它转换落雷距离与延时。 |
| `behavior.selector_action` | 可选的源动作组、槽对。转换器追踪其单片段结果，在加权选招前请求该动作。插件可调用 `resume_emc` 继续选择。 |
| `[effects]` | 从怪物 PAC 的 `banks_member` 内按目录项类型 1 和 bank 编号取发射器，再按 selector 取各层。`object_bank` 对应所提供的模型、纹理成员。生成独立的 PEL、EFL、网格、材质、贴图以及插件使用的路由和可选骨骼常量。可选的 `shared_object_bank` 从 FZ 的 `dat/effect.bin` 取另一组模型和纹理，局部编号按对象库分别解析。`common_shell_meshes` 可用可选的 `name` 为同一个网格生成多条曲线不同的路由。 |

`effects.common_shell_meshes` 的每一项可用 `bank` 指定模型库。填 `effects.object_bank` 会从该怪物 PAC 取模型与贴图，省略时沿用 `shared_object_bank`。`camera_facing` 启用朝向镜头的模型层。`uv_travel = [u, v]` 给出寿命内的总纹理位移，另设 `uv_phases = N` 时生成 N 个固定偏移的路由，供壳体按当前刻选用。`effects.joint_groups = { directory, count }` 可读取 Vita 的挂点指针表，每行 24 字节，含本地偏移和 FSKL 关节，运行时按组选择已映射的 GU 挂点。

发射器路由可按源定义启用 `native_delay`（保留 EFL 层延迟）、`absolute_ground`（短定义的首个绝对位移与地图尘色）和 `animated_mesh`（按 Vita 81F4ED5E 的模型键切换）。`looping_child = true` 会从短定义 +36 找到子发射轨，检查等间隔的循环键和已声明的目标选择器，生成含路由、起始延时、间隔、寿命的 `CHILD_*` 绑定。动作插件按实际壳体位置驱动该轨。当前支持单控制器、未变速、固定子选择器的循环轨。攻击路由的 `shell_turn = true` 从 SDT 壳体参数首个浮点数导出转角。行为绑定的 `SOURCE_MACROS` 按 GU EMC 表 1 槽位保存源选招脚本号，供共用片段区分原动作。

`isolated_uv_tiles = true` 将单材质阶跃 UV 动画的源贴图按帧裁成独立图格，重写 UV 键并生成透明边距和各格独立的 mip。短定义模式 7 的离散键用 `stepped_uv_keys = true` 对接。大量同屏粒子的路由可启用 `native_depth_test`，使用一次 GU 深度测试绘制，省去近似源软粒子淡出的两次采样。

短定义的 UV 模式 7 使用向量轨。当该轨的关键帧对应贴图图集中的各格时，可在路由启用 `stepped_uv_keys = true`，保持当前格直到下一个键。连续滚动的图层仍按原速率采样。

攻击行转换读取 SDT +10 的方向与防御标志。Vita `816F3816` 在位 `0x4` 有效且位 `0x2` 清除时用相交形状计算来袭角。转换器写入 HDE +8 位 `0x10`，由 GU `16DA88` 计算。生成的 `ATTACK_DIRECTIONS` 按 HDE 行号排列。位 `0x2` 记录创建接触体时的物种朝向，按 SDT +12 的有符号角度偏移。位 `0x100` 优先，使用命中时的猎人防御面向减 90°。同一字段中的位 `0x80` 写入 HDE +8 位 `0x20`（强壁可防），`0x200` 或 `0x400` 写入 HDE +9 位 `0x01`（不可防御），SDT +14 写入 HDE +11 防御击退分级。物种通过 SDK 登记方向表。Vita 按特定场景、玩家状态或物种另行改写角度的分支由对应内容处理。

转换读取 GU 武器包中的材质和粒子格式模板。配置阶段混合层时还读取原版场景包 `m02d/a00.arc` 中的无光照材质模板。所有怪物材质名、纹理引用和 EMC 表在构建时生成。绑定仅登记产物中的资源槽。攻击绑定包含生成的 HDE 行号和持续逻辑刻数。物种插件按原版动作回调决定开启的 MOT 帧和派生条件。对于原回调会读取壳体准备时间的世界攻击，设置 `shell_windup = true` 后，转换器将 SDT 壳体参数第 16 字节处的逻辑刻数换算为 GU 判定延迟。极吼的攻击和充电回调见[插件源代码](../../plugins/em108-howling-zinogre/src/combat.rs)。

定向或世界轴壳体可用 `bake_shell_radius = true` 将 SDT 缩放仅写入 HTS 半径，保留源端点和单位提交倍率。原版回调直接覆盖壳体缩放时，`callback_sets_scale = true` 省略该行默认倍率绑定，由物种传入实际值。`combat.action_parameters.float_tables` 可按 `first`、`count` 选择连续的 40 字节 EMD 行，并按 `offsets` 提取浮点列，生成 `PARAM_<名称>` 二维数组。带行为配置的绑定还导出任务变种 `SOURCE_VARIANT` 与初始化字节 `INITIAL_ACTOR_BYTES`，供回调读取配置中的变种和初始状态。

`[combat.defense].base_hp` 可为 GU 位阶平衡指定正的基础体力，省略时使用源 EMD。任务 EXT 的体力档仍由 GU 的 NAN 表结算。
