# mhgu-sdk

MHGU Switch 1.4 的 Rust 引擎绑定。插件通过路径依赖引用 `mhgu-sdk`，Rust 中使用 `mhgu_sdk`。包为 `no_std`；宿主工具可以使用 `MotionId` 等值类型，ARM32 小端目标还提供运行时绑定。

风格插件需要安装 [mhgu-sdk.nro](../../plugins/mhgu-sdk-runtime/README.md)。Cargo 依赖提供 Rust 类型和调用接口，进程内的版本化服务由该 NRO 提供。运行时可先于或晚于内容加载。

库与运行时的依赖和默认行为须符合 [SDK 职责边界](../../docs/development.md#sdk-职责边界)。

## 地图注册服务

`stage` 模块通过版本化服务 `mhgu::Stage`（`STG2`）向内容插件开放自定义地图注册。GU 原版地图占用 `0..=27`（`id + 100` 表示夜晚变体），内容插件可通过 `stage::when_ready` 获取 `StageManager` 并直接注册 `28..=99` 的独立 `MapId`、区域数 `area_count`（`1..=13`）及九语言本地化地图名称，无需指定原版模板地图或资源重定向表；任务数据 `questData.ext`（`+20` 字节）可直接写入该 `MapId`（或 `id + 100` 夜晚变体）。宿主机离线场景资源编解码（`SBC\xff` 碰撞、`SIS\0`、`rAreaInfo`、`rSetItemData`、静态场景 `MOD`/`MRL`）位于 [mhgu-resource](../mhgu-resource/src/lib.rs)，边境古迹转换示例见 [mhfz-stage-port](../../tools/mhfz-stage-port/README.md)。未注册任何自定义地图或当前任务使用原版地图时，所有入口均走 GU 原生路径。

## 怪物异常与受制反应

`monster::ailments` 提供按完整物种编号登记的 `MAI1` 服务。配置可调整单次命中蓄积、异常难度倍率、中毒计时、捕获与地面束缚资格。`on_reaction_enter` 在 GU 初始化第 10 组动作及其 DT 计时后调用，内容可通过 `MonsterContext` 读写当前反应或陷阱的剩余帧数。未登记的物种走 GU 原生路径。

## 自定义怪物报酬

`monster::rewards`（MRW1）允许内容按已注册物种和任务难度提供捕获与部位破坏报酬组，运行时复制数据为 GU 原生报酬行。

原生武器清单的等级可选 `sharpness`，填写七色累计边界，末值为450。省略时沿用已有 `sharpness_type`。

## 自定义素材与道具注册

[item](src/item.rs) 模块通过版本化服务 `mhgu::ItemRegistry`（`ITM1`）与启动队列 `mhgu::ItemRegistry::Startup`（`IMS1`，经 `item::when_ready` 订阅初始化）为内容插件提供只追加的自定义素材与道具注册。GU 原版 `rItemData` 占用 `0..=2990`（`NATIVE_ITEM_COUNT = 2991`），扩展道具须显式指定稳定 ID **`2991..=65534`**（严格拒绝覆盖或修改原版道具行与文本），`max_carry` 为 `1..=99`。`ItemRowData::material(id, rarity, sell_price, icon_type, icon_color)` 提供素材快捷构造，搭配九语言 `ItemText` 通过 `ItemRegistry::register(&ItemDefinition)` 登记；也可直接放入 RomFS 约定目录 `nativeNX/table/item/**/*.json`（`[...]` 或 `{"items": [...]}`，`deny_unknown_fields`）由运行时自动扫描注册。注册后，工房配方和道具商店可直接引用该 ID。运行时按角色保存道具箱和随身袋内的扩展道具；内容插件无需另行读写存档。未注册任何自定义道具时走 GU 原生路径。

## 武器类型与装备注册

用 `WeaponId`（`WeaponId::FIRST_CUSTOM = 16` 起）登记自定义扩展武器类型，用 `EquipmentId`（`EquipmentId::FIRST_CUSTOM = 256` 起）登记一件可制造的扩展武器。`0..=15` 的 GU 原版武器类型与 `0..=255` 的原版武器装备编号均受保护：`WeaponId::new`、`EquipmentId::new`、`WeaponRegistry::register` 与 `register_equipment` 会拒绝原版武器类型和受保护装备编号。同一自定义类型的多件装备共用风格，每件都有自己的名称、模型和等级表（磁斩锤类型是 16，穿龙棍类型是 17）。武器插件通过 `weapon::registry::when_ready` 初始化，调用 `register(&WEAPON, &STYLE, weapon_name, style_name, description)`，风格的 `weapon` 填武器类型的 `style_key()`。购买和生产类别显示 `weapon_name` 和 `Weapon.icon` 指定的图标。`style::hunter::uses_primary_model` 可按猎人已绑定的主手模型选择装备专属反馈，也适用于同场队友。

针对 **GU 原生装备体系** 的扩展提供独立入口：`weapon::native`（`mhgu::NativeWeaponRegistry` / `NWP1`，覆盖 `w00..w14`，跳过未使用槽 `w05`）、`armor`（`mhgu::ArmorRegistry` / `ARM1`，扩展防具系列及 `armorBuildData`/`armorCreate`/`armorProcess`/`shop`/GMD/男女模型与物理链）以及 `amulet`（`mhgu::AmuletRegistry` / `AML1`，扩展护石等级表及技能池、孔数池与 GMD）。三组接口（C ABI 与约定目录 JSON 均相同）**强制要求显式填写稳定 `id` 并且严格只追加**（拒绝 `0` 或落入 GU 原版范围：`weapon::native::{native_weapon_count, is_valid_extended_index}` 保护各武器种原版 `0..native_weapon_count(kind)`，防具需 `1287..=65535`，护石需 `11..=255`；内置 `model_limit` 分别为武器 `native_model_limit`：`w14` 计 `150`、其余 `200`，防具 `NATIVE_ARMOR_MODEL_LIMIT = 800`；防具防御成长表内置 `NATIVE_ARMOR_BUILD_COUNT = 22` 行），禁止覆盖、改写或修补 GU 原版已有装备、GMD 文本、PWL、模型或派生槽位。防具三维模型槽（`body/arm/wst/leg/helm`）与配置表部位序号（`0..=4` 对应 `Head/Body/Arm/Waist/Leg`）的映射由 `armor::ArmorPart::{model_slot, from_model_slot}` 统一处理。三组接口均可在游戏线程通过 Rust 调用，也可由运行时扫描 RomFS 的 `nativeNX/table/equipment/**/*.json` 多清单自动登记：按 `weapon/`、`armor/`、`amulet/` 与统一格式解析规范字段（防具支持扁平 `part` 单件声明、同 `id` 多部位合并、`levels[]` 自动生成 `rArmorBuildData` 成长曲线，以及省略/`null` 的自定义模型/资源自动分配 `model_id`，附带自定义资源时显式小于上限含 `0` 将被拒绝；武器类型仅由清单顶层 `weapon` 字段决定，禁用单条 `"weapon"` 覆盖与 `weapon/` 顶层数组，禁止同一清单文件混写武器、防具与护石，不依目录名推断）。

### 装备特效、预设与内建模板（`equipment_effect`）

[equipment_effect](src/equipment_effect.rs) 通过版本化服务 `mhgu::EquipmentEffectV1`（`EEF1`）及启动队列 `mhgu::EquipmentEffectStartupV1`（`EES1`，经 `equipment_effect::when_ready` 订阅初始化）为**新增装备**（追加的原生武器、追加的防具系列/部位及 `WeaponId >= 16` 扩展武器）提供可扩展的特效、机关动画、粒子与音效模板登记机制。

- **插件自定 Schema 与只读参数视图**：内容插件无需引入 JSON 解析器，只需声明常驻静态 `ParamField` 数组（支持 `Bool`、`Int`、`Float`、`Str`、`ResourcePath`、`IntArray`、`FloatArray`、`StrArray`、`RawJson` 九种 `ParamType` 及范围/默认值），用 `EffectTemplate::new(name, schema, instantiate)` 构造描述符，并通过 `EquipmentEffectRegistry::register_template` 注册一次。运行时在解析 JSON 清单与预设链并完成类型、范围校验及默认值填充后，将只读 `ParamView`（含字段读取与 `raw_json()`）交由 `instantiate(target, params)` 消费。公共注册入口禁止占用保留的 `"mhgu:"` 命名空间，且拒绝绑定到 GU 原版内置装备。
- **生命周期与自定义武器状态**：模板按需填写真选回调 `on_preload`、`on_attach`、`on_part_update`（接收 `PartUpdateContext`，含 `native_state` 位标、`motion_id`、`delta_frames` 与 `custom_states`）、`on_detach`、`on_particle_release` 及 `resolve_arc`。扩展武器插件可通过 `bind_state_provider(weapon_id, StateProviderFn)` 提交自定义武器状态掩码，并在动作或音效回调中用 `resolve_for_actor` / `resolve_for_target` 查询当前绑定的模板实例句柄。
- **共用原生部件原语（`part_fx`）**：内置模板与第三方插件共用 `equipment_effect::part_fx`，覆盖绘制组开关（`set_draw_group` / `get_draw_group`）、MRL 材质动画与跳转末尾（`play_material_anim`）、部件 LMT 运动层管理（`ensure_motion_layers`、`bind_lmt_bank`、`play_motion_layer`、`stop_motion_layer`）、原生/外部 SRQR 音效挂载与触发（`bind_native_sound_request`、`play_native_weapon_se`、`play_srqr_cue`）以及 PEL 显式选择器粒子发射（`emit_pel_selectors`）。运行时亦可通过 `attach_json` 与 `register_preset_json` 动态追加预设与绑定。

### 装备战斗与数值词条（`equipment_trait`）

[equipment_trait](src/equipment_trait.rs) 通过版本化服务 `mhgu::EquipmentTraitV1`（`ETR1`）与启动队列 `mhgu::EquipmentTraitStartupV1`（`ETS1`，经 `equipment_trait::when_ready` 订阅初始化）为**新增装备**（追加原生武器、追加防具系列/部位及 `WeaponId >= 16` 扩展武器）提供独立于外观特效的战斗与面板词条扩展。

- **严格绑定实际装备（不跟幻化）**：词条只认实际穿戴的装备编号（`record + 6` 及扩展武器注册记录），**忽略防具幻化字段（`record + 8`）**；公共 `register_template` 禁止使用 `"mhgu:"` 命名空间，且拒绝绑定到 GU 原版内置装备。
- **插件自定义参数与事件回调**：复用 `equipment_effect` 的 `ParamField` / `ParamType` / `ParamView` 与 `EquipmentTarget`、`InstanceHandle`。插件构造常驻 `TraitTemplate::new(name, schema, instantiate)` 并按需挂接 `on_evade`（`TraitEvadeContext`）、`on_art_gauge`（`TraitArtGaugeContext`，含 `ArtGaugeSource::{Hit, Other, Alchemy}`）、`on_crit_roll`（`TraitCritContext`）、`on_stats`（`TraitStatsContext`）、`query_chaotic_affinity` 与 `query_named`；在游戏线程经 `EquipmentTraitRegistry::{register_template, resolve_for_actor, resolve_for_target, attach_json, register_preset_json}` 注册与查询，或用 `equipment_trait::combat_fx` 复用 GU 原生斩味恢复、回避装填、猎技槽增加、技能查询与音效反馈原语。

自定义图标通过 `register_icon(slot, texture)` 把 128–255 的全局槽位绑定到一张独立的 64×64 GU TEX。路径相对于 `nativeNX`，使用 GU 反斜杠且省略 `.tex`。同一类型的装备均继承 `Weapon.icon`，运行时按各自的稀有度应用 GU 颜色。原生图集槽位仍可直接使用。

`register_equipment(&EQUIPMENT, LEVELS, name, description, model)` 接收常驻数据。`WeaponEquipment` 对应 GU 基础表中的稀有度、基准价值字段（`price`、`price_change_level`、`limit_level`）、两路属性或异常类型、固有技能号、音效请求号和打击音色。`EquipmentModel` 指定 ARC 和 MOD 的无扩展名资源路径。每个 `EquipmentLevel` 对应一个强化等级，依次声明攻击、防御、会心、属性值、孔数、斩味表编号和斩味等级。第 0 行为游戏里的 Lv.1，最后一行决定强化上限。

GU 原生固有技能由 `mSpecialSkill` 选择。属性、异常和固有技能可以由游戏的命中与装备逻辑消费。音效请求号、音色目前可通过装备定义查询。自定义招式的刀光、粒子和时间点由风格的动作事件提供。

在游戏线程用 `registry.equipment(id)`、`registry.level(id, upgrade)`、`registry.model(id)` 查询注册值。用 `grant(equipment_id)` 发放实例，`upgrade(instance_id)` 提升强化等级，`equipped_instance()` 查询当前实例。存档仅保存装备 ID、实例号和强化等级。[磁斩锤注册示例](../../plugins/magnet-spike/src/lib.rs)

在同一次初始化回调中，给已注册的装备登记商店上架与纯材料配方。四类登记相互独立，每把武器可登记一条商店上架项（`trade::register_shop` 或带 GU 解锁标志的 `trade::register_shop_with_flags(id, open_flag, open_flag2)`）、一条制造配方、每个起始等级一条强化配方，以及最多 `trade::MAX_DERIVATIONS`（5）条正向派生配方。商店购买价（`3 * price`）、工房制造费（`price + price / 2`）、各等级强化费（GU `calcLevelPrice(next_upgrade)`）、派生费（`target.price`）及出售基础价（`calcLevelPrice(cur_upgrade)`，再叠加已镶嵌装饰珠卖价）均按 GU 原生公式由 `WeaponEquipment` 的基准价值字段自动推导；SDK 亦提供 `trade::{level_price, shop_price, forge_price, upgrade_price, derivation_price, base_sale_price}` 供查询。商店购买与工房制造会生成一个未强化实例。强化配方的起始等级与派生的最低要求等级 `min_upgrade` 均从 0 计，对应游戏显示的 Lv.1。派生既可以从父武器通过 `trade::register_derivation` 正向登记，也可从子武器通过 `trade::register_derived_from` 反向声明；工房首页的「扩展装备强化」从装备格中读取所选实例，同时投影当前等级的升级配方与全部派生分支（包括尚未达到等级门槛的锁定预览），确认派生后将当前实例替换为目标装备的 Lv.1 并返还超槽装饰珠；新增原版武器之间的派生可通过 `weapon::native::NativeWeaponRegistry::register_derivation` 或 JSON 的 `derivations` / `derived_from` 登记（不可修改原版已有武器行）。

```rust
use mhgu_sdk::weapon::trade::{self, Material, Recipe};

trade::register_shop(EQUIPMENT.id)?;
// 或按 GU 原生村/集会所进度条件上架：
// trade::register_shop_with_flags(EQUIPMENT.id, 2, 0)?;

trade::register_recipe(EQUIPMENT.id, Recipe {
    materials: [
        Material { item: 100, quantity: 3 },
        Material::EMPTY,
        Material::EMPTY,
        Material::EMPTY,
    ],
})?;
trade::register_upgrade(EQUIPMENT.id, 0, Recipe {
    materials: [
        Material { item: 101, quantity: 2 },
        Material::EMPTY,
        Material::EMPTY,
        Material::EMPTY,
    ],
})?;
trade::register_derivation(EQUIPMENT.id, 2, TARGET_EQUIPMENT.id, Recipe {
    materials: [
        Material { item: 102, quantity: 1 },
        Material::EMPTY,
        Material::EMPTY,
        Material::EMPTY,
    ],
})?;
// 或从子装备侧反向声明来源父武器：
trade::register_derived_from(TARGET_EQUIPMENT.id, EQUIPMENT.id, 2, Recipe {
    materials: [
        Material { item: 102, quantity: 1 },
        Material::EMPTY,
        Material::EMPTY,
        Material::EMPTY,
    ],
})?;
```

材料填写 GU 道具编号，每项数量为 1–255，同一配方内编号不重复。`WeaponEquipment::price` 范围为 0–9,999,999z（超出上限、`price_change_level == 1` 或 `limit_level >= levels.len()` 均会被拒绝）。运行时在确认页用游戏的道具表检查编号，同时检查角色的余额、持有量和装备箱容量。

## 武器风格插件

`weapon::style::action::command::bind_native_filter(style_id, keep)` 对当前风格绑定的每张 GU 命令表检查原版行。回调接收目的动作的组号与槽号，返回 `false` 即排除该行。适用于多个表共同引用同一底层武器动作的情况。风格追加的派生和游戏直接发出的切招请求仍走原有入口。

[mhfz-sdk](../mhfz-sdk/README.md) 在本 SDK 的 GU 接口上提供极型武器共用的 Frontier 动作、输入及表现逻辑。

[StyleRegistry](src/weapon/style/registry.rs) 在 GU 游戏线程访问风格注册器。内容插件在 Forge 入口调用 `registry::when_ready`，在回调中执行一次 `registry.register(&STYLE, name, description)`。常驻的 `Style` 描述符提供动作编号、狩技槽位数及可选的请求、更新和防御规则。`Style.id` 是从 10 起分配的自定义风格编号，角色存档和联机共用。用 `style::selected(weapon)` 查询启用的自定义风格，返回 `None` 时沿用 GU 原版。实际用法见[极型大剑](../../plugins/great-sword-extreme/src/lib.rs)。

注册风格可通过 `weapon::style::input::bind_filter` 修改本地任务猎人的按键副本。回调在 GU 屏蔽菜单输入后、解析狩技及公共指令前运行。修改 `Buttons` 可阻止 GU 提前消费组合中的单键。未注册此回调的风格使用 GU 的正常输入路径。

输入过滤器可调用 `input::item_selector_owns_buttons`，在 GU 道具栏打开期间将按键交还原生处理。它读取当前键位和道具栏的开启状态。

GU 从武器动作组派发已登记的招式编号（0–255）。`Input` 提供 GU 已解析的公共和武器指令，`request` 处理 GU 已接受的拔刀和武器切招请求。公共动作可返回 `PASS` 交给 GU。空输入通知插件结束，actor 为 0 时代表旧猎人已失效。

[action::play_motion](src/weapon/style/action.rs) 通过 `53A06C` 启动主动作层，同步记录本次基础插值时长供后续 `53A0F8` 按播放速率换算，并在本地猎人切动作成功时对齐 GU `281998`/`281A70`/`281B4C` 调用 `19998` 重置任务镜头动作覆盖（FOV/目标偏移/固定镜头）。

[input](src/weapon/style/input.rs) 读取 GU 的组合键状态、过滤后的 X／A 按下沿和当前附加肩键。通过 [movement](src/weapon/style/movement.rs) 查询摇杆方向、应用朝向和使用原生耐力入口。方向派生用 `command_stick_yaw`，攻击执行时转向用 `attack_turn_yaw`，两者均读取猎人的 GU 指定方向类型。回避准入复用 `has_evade_stamina` 检查体术、料理和免耗效果。需要消耗强走时间的招式用 `spend_stamina` 先结算 GU 的单次耐力消耗，再以 60 Hz 帧数缩短强走药和强走旋律。读取任务专用字段前，用 [hunter::is_quest](src/weapon/style/hunter.rs) 核对角色类型。

需要读取按下时方向的风格可使用 `DeferredAttack`。仅在 GU 等待 X＋A 时保存过滤后的单键采样，确认同动作内的对应单键时取出。各风格自行选择需要采样的派生。

风格招式可用 `movement::set_evade_invulnerability` 重设 GU 的回避无敌计时，或用 `grant_evade_invulnerability` 取当前余量和新时长中的较大值，用 `evade_invulnerability_remaining` 查询剩余时间；同理可用 `set_body_push_ignore`、`grant_body_push_ignore` 与 `body_push_ignore_remaining` 操作 GU 的体格防推挤计时（`actor + 5292`，供 `281920` / `17C9D0` 在有效期内跳过怪物模型推挤）。时长均以 GU 帧为单位，由招式根据当前技能和动作事件计算。

私有空中招式通过 [action::start_airborne_weapon_state](src/weapon/style/action.rs) 进入 GU 空中移动。用 [movement::motion_frames](src/weapon/style/movement.rs) 读取包含移动倍率的时间增量，再将每 60 Hz 帧的速度和加速度交给 `advance_airborne`。该入口调用 GU 的位移积分，叠加本次更新的前向和竖直距离，再检查墙体和落地。传 `Some(0.)` 使用脚底落地检查，也可以提供其他接触距离或传 `None` 延迟检查。着地高度由 GU 的地形探测决定。返回更新后的速度、阻挡和着地结果，供风格选择后续动作。

私有招式进入地面动作时，`action::start_weapon_state` 按 GU 地面动作的规则清除空中标志。可在动作更新中通过 [movement](src/weapon/style/movement.rs) 叠加本帧的有符号世界距离。`displace_forward` 沿猎人当前朝向移动，`displace_vertical` 可在起手尚未切入空中模式时叠加竖直位移。GU 随后继续结算原有动作根轨和地形接触。

私有地面招式收招可用 `action::finish_weapon_state` 接回 GU 原生待机。需要指定混合时长时，`action::finish_weapon_state_with_blend` 通过 GU `2B6E94` 提交参数。正值经原生层播放多计两个 60 Hz 帧。

独立近战和世界判定可用 [bind_strike_contact](src/weapon/style/action/melee.rs) 订阅本地命中。GU 的伤害入口确认对应武器判定后，回调提供动作值、会心倍率和可选的怪物出生标识。SDK 检查怪物存活且和猎人在同一区域后，才提供怪物类型、配置 ID 和复活序号，可复制后用于按出生实例记录积蓄。用 [bind_monster_strikes](src/weapon/style/action/melee.rs) 可订阅当前客户端所控制怪物的本地与队友命中。按出招者的风格匹配回调，本地猎人可以装备任意武器。本地任务猎人初始化时收到清理回调，可重置上一场任务的累计数据。

[HurtScene](src/combat/collision/hurt.rs) 在碰撞回调中提供当前任务等级和按 GU 怪物表顺序迭代的同区活体怪物。借用的 `Monster` 可查询其出生标识、本地是否控制该怪物、当前启用的受击关节及关节的世界坐标，也可用 `overlaps` 查询世界坐标球是否接触其受击体积。用 `emit_joint_particle` 可在当前怪物关节上发射按世界方向定向的粒子，由 GU 原生模型父节点维持挂载。用 [observe_hurt](src/weapon/style/world_contact.rs) 可在当前猎人装备其他武器时继续观察碰撞通行，并查询本地或复制的受制动作。

GU 在任务中持续维护怪物管理器的 10 个槽。SDK 直接读取 `5CEB4` 对应的槽表，并按当前区域和存活状态筛选。同一回调有多处使用名单时，可用 `HurtScene::snapshot_monsters` 在栈上采样一次。快照里的怪物借用只在该回调内有效。

可对借用的 `Monster` 调用 [try_ground_hold](src/combat/collision/hurt/ground_hold.rs)，为本机控制且符合条件的地面怪物请求一段 GU 原生受制动作。联机任务须有活动的 GU 怪物动作同步流程，时长以整数 GU 帧同步。返回的 `GroundHold` 在游戏线程上重新校验怪物出生身份和当前动作。可通过 `observe_ground_hold` 借用本地或复制的现有受制，查询是否仍在受制和怪物的位置。控制权变化后句柄随同一出生实例查询当前控制成员，只有当前控制端可提前结束计时。受制结束后的效果可用 `resolve` 在当前 `HurtScene` 查询同区存活的原目标。受制计时生效时，GU 仍计算眩晕、麻痹和睡眠的积蓄与衰减，达标值暂时限制为阈值前一点。普通 GU 控制动作仍执行自身的异常规则。

普通地面受击硬直 `10/0` 可转入受制。`try_ground_hold_replacing_ailment` 还可打断兼容的其他地面动作，或接替计时中的眩晕、麻痹和睡眠。观察端可用 `can_ground_hold_replacing_ailment` 查询同一套入场条件，当前控制端在实际开始受制前会重新校验。

需要接替地面异常动作时，可显式调用 `can_ground_hold_replacing_ailment` 检查资格，再用 `try_ground_hold_replacing_ailment` 请求受制。接受动作后，初始化移除正在计时的眩晕、麻痹或睡眠标志，保留毒、异常积蓄及待结算的异常。

[preload](src/weapon/style/preload.rs) 登记本地风格在 GU 完成任务猎人初始化后执行的资源准备回调。[MotionBanks](src/weapon/style/action/motion_bank.rs) 缓存男女模型共用的 LMT。首次播放时才绑定运行时 bank，按装备模型选择基础片段或槽号加 128 的专用片段。私有 HTS 可通过 [CachedHitShape](src/combat/collision/shapes.rs) 复用已加载资源。

[archive::bind](src/weapon/style/archive.rs) 为内容登记私有归档及可选依赖，由 GU 在首次匹配路径时加载。[part_motion::begin_motion](src/weapon/style/part_motion.rs) 重播关联部件并沿用 GU 的混合推进。需要保持起播姿势的内容可显式指定恢复推进时剩余的 GU 场景帧数。

普通 `Strike::submit` 始终按实际几何执行 GU 碰撞，`MonsterReaction::Topple` 只决定命中后的反应。定向球形攻击可单独绑定目标回调并通过 `Strike::submit_targeted` 提交。[近战接口](src/weapon/style/action/melee.rs)

扩展武器风格可用 [`hud::bind_meter`](src/weapon/style/hud.rs) 登记任务内分段槽。回调提供余量、每格容量、格数、可选距离提示及最多两条附加进度。SDK 在原生斩味指示旁绘制一至八格。提供 `MeterSprite` 时按武器图集绘制，可相对斩味指示或屏幕中心定位。1024 像素高的 `GaugePlate` 图集用 `with_cells` 指定可见裁片。行距取 32 像素与裁片高度中的较大值。可选的 `MeterOverlay` 可给槽首和各个已充满的格子提供贴图帧，用于消耗与回充提示。可选的 `MeterPanel` 用于显示武器临时状态，回调提供静态 UTF-8 标题和最多两条进度。武器插件管理动画时钟，SDK 通过 GU HUD 绘制帧。回调参数用于匹配当前状态的猎人，怪物位置及动作数据应在所属场景回调中采样。

[remote](src/weapon/style/remote.rs) 提供 GU 名册查询和远端状态存储。风格注册成功后，用 `bind_playback` 一次提交常驻的 `Playback` 描述符，包含动作回放 `tick`、可选的逐帧观察 `observe` 和动作包状态 `action_state`。注册器校验当前武器的动作包是否有可用位，校验通过后才登记整份描述符。插件定义状态值及回放逻辑。读取远端装备前按当前名册核对猎人，角色离场、换武器或槽位更换时释放旧状态。用 `send_monster_state` 可发布由本机控制的同区怪物状态及两个附加数据字，用 `bind_monster_state` 订阅同区控制端发来的出生实例、来源和快照。用 `send_monster_exchange` 和 `bind_monster_exchange` 在已注册武器的猎人与对应怪物控制端之间发送带序号的请求、确认和结束。SDK 核对 GU 房间成员、所在区域、当前装备、控制权与怪物出生实例。

使用 GU 公共收刀的风格可通过 `bind_sheathe` 登记常驻 `Sheathe` 描述符，提供冲刺动作 ID 和两种片段的显式编码请求。注册器把收刀变体加到原生动作包，并将接收到的变体交给风格的动作编码回调。

[physical](src/weapon/style/physical.rs) 提供统一的物理攻击力回调登记。回调可限定在 GU 的左右刀身碰撞槽，也可覆盖同一猎人的独立武器碰撞。风格插件负责数值与生效条件。

扩展武器可用 [melee::Strike](src/weapon/style/action/melee.rs) 提交斩击或打击，提供动作值、命中窗口、眩晕积蓄、命中停顿和一组已加载的 HTS。SDK 通过 GU 构造命中，在可用的两槽中保留重叠窗口。已创建的扩展近战窗口随场景时间到期，跨动作保留剩余时间。同一 HTS 组的多个形状共用一个命中编号。HTS 可以使用 `0x4000 + 关节编号` 锚定猎人的主武器部件，GU 在每次展开时读取对应骨骼矩阵。

攻击默认采用 GU 模板的停顿系数。风格可通过 [hitstop::exact_frames](src/weapon/style/action/hitstop.rs) 明确指定全停时长，或用 `profiled_frames` 和 `bind` 登记按有效肉质决定全停或减速的规则。时长均使用 GU 场景帧，倒计时和播放倍率由 GU 更新。

格挡停顿可在 `GuardResult::on_block` 中用 `guard::is_monster_contact` 识别来袭来源，并用 `action::melee::extend_full_hitstop` 延长格挡者的停顿时钟。该函数返回剩余的 GU 场景帧。

设置 `Strike::deflectable` 后，已登记的 `Rules::deflection` 会处理匹配的近战接触。运行时检查 GU 的心眼等豁免，风格控制器用 `melee::take_deflection` 取得结果并切换动作。

与猎人动作独立的命中可在 [world_contact](src/weapon/style/world_contact.rs) 的碰撞回调中提交。用 [ContactPool](src/combat/collision/mod.rs) 保持接触对象地址稳定，由 `prepare_world_strike` 生成 GU 接触对象，再用 `submit_world_capsule` 提供其固定世界坐标。GU 按场景时钟更新命中窗口。风格在切换区域或失去有效的猎人时停用其接触对象。[强化磁冲击示例](../../plugins/magnet-spike/src/shock.rs)

风格可用 `Contact::struck_monster` 读取 GU 上次接触记录。需要再次命中时，可在加入碰撞队列前用 `renew_hit_serial` 从当前管理器分配新序号，并清空上次命中记录。新序号沿用已有的形状、威力及剩余时间。触发条件和次数由调用者决定。

`world_contact::bind_cut_priority` 可为指定的单胶囊斩击启用部位优先级。运行时在 GU `16C0C0` 结算前比较已经与胶囊相交的有效受击体，使用 `BAB60 → 16DC6C` 取得当前有效斩肉质。选中的受击行连同原胶囊交给 GU 结算一次，同值沿用原版顺序。未登记或回调未选择的攻击继续由 GU 按原顺序结算。[辉烈剑回放](../../plugins/great-sword-extreme/tests/verify_style.py)

[world_contact::bind_hurt](src/weapon/style/world_contact.rs) 可为当前本地任务猎人的风格登记受击检测回调。回调通过 [HurtScene](src/combat/collision/hurt.rs) 使用 GU 的地形、受击形状展开和相交函数，适合磁力标记一类只需要接触位置的效果。命中返回可跨帧保存的部位标记。在猎人动作回调中可用 `Target::position_for` 查询，SDK 会重新检查怪物身份、区域和部位，再解析当前骨骼位置。

底层是弓或弩时，扩展近战仍保留原生装备记录。注册器在 `DEE34` 和 `4D0788` 分别提供近战的能力计算分类和技能详情分类，在 `2DF9D0` 和 `2AC990` 使用 GU 普通近战的刃鳞研磨和收刀斩味回复规则。GU 原生装备、远程扩展和底层为近战的扩展沿用原生分类。

风格的动作编码器识别到自己负责的请求却无法播放时，可以返回 `action::NO_MOTION`。GU 的动作层据此返回失败。已进入私有状态的本地猎人可调用 `abort_weapon_motion`，按当前地面或空中状态交回 GU。

`world_contact::bind_impact` 可订阅 GU 确认的独立判定命中。回调收到猎人、判定实例及命中世界坐标，内容插件按自己持有的判定筛选。武器模型可通过 `MotionBanks::encode_model` 绑定指定的骨骼片段。

[world_contact::bind_attack](src/weapon/style/world_contact.rs) 在 GU 展开攻击形状后、伤害结算前派发。回调可通过 [AttackScene](src/combat/collision/attack.rs) 用世界坐标球查询当前任务猎人收到的怪物来袭攻击。判定球的位置、半径和时限由风格提供，原版攻击继续进入原有伤害结算流程。需要使用猎人本体时，`AttackScene::visit_body_hits` 以 GU 当前的受击胶囊查询相交攻击，返回各碰撞实例的序号和 HDP 威力。需要等待来袭判定结束时，可用同一序号调用 `AttackScene::strike_is_live`，查询碰撞管理器中的原生活跃状态。

独立武器可用 [melee::bind_strike_contact](src/weapon/style/action/melee.rs) 监听本地命中。运行时在 GU 结算会心后按猎人、碰撞槽和原生命中编号匹配近战。场景命中可登记 `bind_world_strike_power`，在自己的接触池中核对当前有效的接触对象并返回其动作值。两者通过同一回调提供原始动作值、生成时的加成及该次命中的实际会心倍率。独立近战的 `Strike::reaction` 可声明 `MonsterReaction::Topple`，用于在 GU 结算伤害后请求可倒地的地面怪物进入 GU 地面倒地动作。控制端用 `MonsterStrikes::restrained_contact` 指定出招者当前束缚的目标部位，其他怪物沿用原生几何判定。

[rules](src/weapon/style/rules.rs) 为已注册的风格提供可选的格挡半角、公共动作结束条件、弹刀和镜头回调。[particle](src/weapon/style/particle.rs) 提供模型粒子绘制与释放回调的登记接口。`weapon_joint_pose` 从已绑定的主武器部件复制关节矩阵。`pose_world_unit` 通过 GU 原生入口更新仍在播放的世界粒子坐标和朝向。`Bank::emit_with_anchors` 共用一次 GU 原生资源获取，为同一路由的各层提交独立锚点。`Anchor::JointAngles` 让粒子随关节移动并保留提交时的世界旋转。

需要跟随独立场景对象的特效可使用世界坐标发射。持有单位句柄时，通过 `on_release` 在原生释放前移除记录，在游戏线程用 `move_world_unit` 更新已提交单位的位置，保留其播放进度。对象结束时，先移除记录再调用 `stop_unit`。[磁力弹与部位标记示例](../../plugins/magnet-spike/src/fx.rs)

独立武器通过 `guard::bind_stance(style, half_angle)` 启用 GU 公共举防，并登记防御半角。仅在举防标志已开启、耐力达到原生要求且该次攻击可防时接受格挡。硬直和消耗沿用 GU。设置零半角会关闭扩展武器的公共举防。

风格自行播放格挡成功动作时，使用 `guard::take_for_followup` 取已确认的格挡。需要 GU 原生后退来衔接的风格使用 `guard::take`。

扩展武器可以在私有动作中使用 [`guard::Decision::InPlace`](src/weapon/style/guard.rs)。风格提供格挡角度与窗口，GU 结算后通过 `GuardResult::on_block` 通知一次，当前动作继续播放，格挡免除伤害、耐力和斩味消耗。

[guard::bind_sharpness](src/weapon/style/guard.rs) 可为风格登记负向斩味变化的拦截条件。形态切换可用 `hunter::set_sharpness_points` 直接设定点数并刷新 GU 斩味档位。独立碰撞可用 [`Contact::prepare_fixed_damage`](src/combat/collision/mod.rs) 提交已经计算的固定物理、属性类型和属性值，再由风格提供世界形状。GU 按当前目标的防御、肉质和猎人归属结算。

扩展武器通过 [`remote::bind_playback`](src/weapon/style/remote.rs) 登记队友动作回放。`ActionState` 可随动作包携带一个 0–7 的值，例如用于选择共有动作下的武器部件姿势。注册器根据收到的装备资料选择回放，内容插件按队友分别保存游标。[磁斩锤回放实现](../../plugins/magnet-spike/src/peer.rs)

已注册联机回放的武器风格可调用 [`remote::bind_position_events`](src/weapon/style/remote.rs) 登记任务位置事件。发送时沿用 GU 的任务位置包，在保留位携带 27 位武器数据。SDK 验证发射者装备，并把发射者的原生坐标一起交给接收回调。内容插件负责载荷格式、重复事件和效果清理。[磁力弹回放](../../plugins/magnet-spike/src/magnet/network.rs)

扩展武器可通过 `remote::bind_target_events` 接收队友的怪物部位接触，再用 `remote::send_target_event` 发送本地扫掠取得的 `Target`。SDK 复用 GU 的怪物资料包，按原生发送者槽、装备、区域、怪物配置 ID、复活序号和受击形状行解析目标。风格使用事件序号处理先后顺序，可在后续动作中继续查询目标骨骼上的接触点。[怪物接触接口](src/weapon/style/remote.rs)

`remote::bind_position_state` 通过 `PositionState` 登记 GU 周期位置包的编解码回调。`PositionSample::action` 可携带同一私有动作内的 0–7 值，省略 `weapon` 时可携带 0–127，按动作 ID 与动作序号核对。`PositionSample::weapon` 可携带跨动作的 0–3 值，按该武器状态的更新序号核对，待机时也能使用。两个字段都用 `u8::MAX` 表示本次未提供。位置与朝向由 GU 接收。[位置包实现](../../plugins/mhgu-sdk-runtime/src/weapon/style/multiplayer/position.rs)

[feedback](src/weapon/style/feedback.rs) 通过 GU 武器入口 `2A063C` 请求指定镜头预设，可指定本次震动的场景帧数。`camera_vertical` 接受当前位置所需的纵向位移峰值，并从 GU 原版预设中选择最接近的一档。内容插件用 `PadBank` 预读自己的 `rVibration` 资源，按槽位请求本地手柄震动。GU 的 `sVibration` 管理播放时长、优先级和控制器路由，播放遵守游戏震动开关。[melee::first_impact](src/weapon/style/action/melee.rs) 可在本地刀身判定提交后登记一次接触回调，取得首次怪物接触的有效肉质。换招或同一刀身登记新判定时，旧回调失效。

[rules::Rules](src/weapon/style/rules.rs) 可登记独立的任务镜头回调。`camera_yaw` 返回水平视角的 GU 角度单位，返回 -1 时由游戏决定视角。注册器在原版按键处理前应用该角度。`camera_lens` 在普通任务镜头的碰撞检查前按 GU 帧数调整视野角、水平半径和相对猎人高度。`camera_offset` 为视图更新提供临时的垂直震动。

`Style::commands` 可在 GU 装载命令表时追加一组有序的武器派生，由 GU 缓冲先接收的输入并在指定帧切换动作。`action::enter` 走 GU 的公共动作切换。已判定的单条派生可通过 `action::transition` 提交，狩技使用 `Transition::HUNTER_ART`。`action::play_motion` 使用猎人的原生动作编码。`Attack::submit` 把动作值和形状交给 GU 的攻击构造器及武器修正。注册器在大剑的首个有效攻击事件处理兽魂附身。`guard::Policy` 提供一次格挡结果，注册器负责把结果交给 GU 的受击、斩味和回正流程，内容插件可以用 `guard::take` 进入后续招式。

`guard::bind_in_place` 让私有防御姿势在生效时提供格挡半角和确认格挡后的结算回调。回调收到相对正面的来袭角、GU 有效防御威力及命中伤害，可请求普通防御受击动作，并返回剩余的削血。攻击排除和防御强化资格由 GU 运行时检查。


扩展装备可通过 `part_motion::bind_offhand` 为单件装备指定副手模型与动作库，或通过 `part_motion::bind_offhand_template`（`mhgu::WeaponOffhandTemplate` / `WOFT`）为整类自定义 `WeaponId` 登记共享的副手动作与覆盖层模板，由 JSON 清单中各武器的 `offhand_model` 字段自动实例化，无需在代码内硬编码装备编号或清单路径。副手与主手使用同一装备归档。独立近战的 `Strike::submit_group` 选择 GU HTS 组并携带调用者的招式编号。`melee::bind_part_impact` 返回本次击中的部位、关节、GU 当前肉质行、本机攻击者和怪物控制权标志。怪物控制端可用 `Monster::queue_part_damage` 将伤害加入 GU 部位结算。

`Monster::stun_parts` 返回受击肉质含气绝系数的部位掩码，`part_has_cut_break` 读取当前破坏阶段是否使用 GU 的切断通道。`Monster::stagger_limit` 读取 GU 任务和怪物倍率计算后的部位硬直上限。`queue_cut_buildup` 调用怪物的切断积蓄入口。`grant_hit_stun` 为指定怪物开启限时零眩晕补值，由该怪物的模拟端结算。`hunter::apply_attack_bonus` 和 `restore_sharpness` 分别使用 GU 的限时攻击加成和斩味恢复入口。

碰撞观察者需要提交部位伤害或切断积蓄时，使用 `observe_resolved_hurt`。该回调在 GU `16B15C` 清空旧伤害队列并结算当前接触后运行，提交的数值由怪物的 `97DDC` 消费。`Monster::queue_part_hit` 同时登记本次命中，让 GU 根据部位耐久和怪物当前状态选择反应。持续伤害可继续调用 `queue_part_damage`。

`Strike::submit_group` 将选定的碰撞组传给 GU `2B72D4`。`PartContact::position` 提供 GU 解算后的接触点，可用于世界空间的命中特效。

`Monster::hurt_part_joints` 遍历当前有效碰撞行的硬直部位与关节。`drop_material` 在指定世界坐标请求这只怪物的原版掉落物，由 GU 的 rHagi 表、剩余掉落次数和地面检测决定结果。

绕开 GU 原生回避动作的持刀回避，在动作被接受后调用一次 `movement::record_drawn_evade`。空中回避调用 `movement::record_airborne_evade` 以保留飞行地形标志。两个入口共用 GU 的异常恢复 `2A645C`（包括爆破）、火属性异常恢复 `2DF834` 和刃鳞研磨 `2DF9D0`。按这个顺序，`Roll` 使用类别 0／0／0，`Step` 使用 1／2／0，`LanceHop` 使用 1／1／3，`DemonStep` 使用 1／3／6。各状态、地形和消除阈值由 GU 处理。回避登记和无敌计时可在各自的事件帧独立调用。

`weapon::style::sound::contact` 在内容显式请求时调用 GU 的地面脚步、整体防具、腕甲或腰甲音效，使用当前猎人的地面和装备。

怪物插件可用 `weapon::style::sound::Bank::play_monster_at` 提交私有 SRQR 请求。GU 用第 8 类怪物音源检查区域并复制声源的世界坐标。

## 独立怪物物种与变种

`MonsterKind` 表示 GU 1.4 的 16 位打包物种 ID（低 8 位为 `base_id` `1..=255`，高 4 位 `bits 8..=11` 为变种号 `sub_id` `0..=15`，`bit 12` 为小型怪标志），可通过 `MonsterKind::large(base_id, sub_id)` 与 `MonsterKind::base(base_id)` 构造，并用 `base_id()`、`sub_id()`、`is_small()`、`is_valid_large()` 拆包或校验。

在 `species::when_ready` 中通过 `SpeciesManager::current()` 调用 `register(&SpeciesDefinition)` 登记独立大型怪物物种或自定义变种（同时保护 GU 原版 137 个基础种与原生变种不被覆盖）。`MonsterBase` 与 `ResourceSource` 正交组合：

- **`MonsterBase::CommonLarge`**：使用 GU 公共大型怪底座（`uFestaEnemy`），适合移植怪或全自定义怪物。
- **`MonsterBase::Native(template)`**：复用指定 GU 原生物种（含原版变种，如金雷公 `0x0439`）的构造器与虚表行为。注意原版怪类内部会读取 `actor + 46581`（`sub_id`）决定原生变种分支。
- **`ResourceSource::Custom(&[Resource])`**：全自定义资源槽（须提供 `ResourceSlot::Model`）。
- **`ResourceSource::Native { base, overrides }`**：继承指定 GU 原生物种的全部 51 个资源槽，仅覆盖 `overrides` 中声明的槽位；当 `overrides` 为空且名称/HR 均继承时直接复用原版行，不消耗自定义行槽位。

`SpeciesName` 支持 `Single`、`Localized([Option<&CStr>; 9])`（按 GU 九语言切换，空项回退英文或首项）或 `Inherit`；`SpeciesIcon` 支持 `Atlas(0..=195)`、`Texture { code: u32 (>= 197), path }` 或 `Inherit`。

```rust
use mhgu_sdk::monster::{
    MonsterKind,
    species::{self, Resource, ResourceSlot, ResourceSource, SpeciesDefinition, SpeciesIcon, SpeciesManager, SpeciesName},
};

// 1. 独立自定义物种（em108_00）
let custom = SpeciesDefinition::custom(
    MonsterKind::base(108).unwrap(),
    &[
        Resource { slot: ResourceSlot::Model, path: c"enemy\\em108\\em108_00\\mod\\em108_00" },
        Resource { slot: ResourceSlot::Motion0, path: c"enemy\\em108\\em108_00\\mot\\fz_pose" },
    ],
    SpeciesName::Single(c"Howling Zinogre"),
    SpeciesIcon::Texture { code: 197, path: c"GUI\\frontier\\species\\em108" },
);

// 2. 基于原版雷狼龙（57）追加新变种 em057_06（0x0639），仅覆盖模型并自定义多语言名称
let variant = SpeciesDefinition {
    resources: ResourceSource::Native {
        base: MonsterKind(57),
        overrides: &[Resource { slot: ResourceSlot::Model, path: c"enemy\\em057\\em057_06\\mod\\em057_06" }],
    },
    name: SpeciesName::Single(c"Apex Zinogre"),
    ..SpeciesDefinition::variant_of(MonsterKind::large(57, 6).unwrap(), MonsterKind(57))
};

if let Some(species) = SpeciesManager::current() {
    species.register(&custom)?;
    species.register(&variant)?;
}
```

内容应将自定义资源放入该物种对应的 GU ARC（`enemy/emXXX_YY.arc`，由 GU 原生 `0x15339C` 自动按 `(base_id, sub_id)` 合成）。根据需要用 `ResourceSlot::Commands`、`Attack`、`HitSize`、`BaseParameters`、`Tuning` 等声明战斗数据。路径为 ARC 内的资源名，使用反斜杠，省略扩展名。

`alerts_hunters` 选择是否启用 GU 的猎人发现与逃跑资格检查（`None` 时继承原生模板，无原生模板时默认 `false`）。需要脚本强制接战时，可在拥有模拟权的怪物动作回调中先确认猎人活跃且同区，再调用 `MonsterContext::engage_hunter(slot)`。该调用使用 `BaseParameters` 配置的识别时长登记猎人，并进入原生接战阶段。`track_hunter` 单独负责选择 AI 的主目标。

`SpeciesIcon::Atlas(tile)` 选择 GU 怪物图集中的 0–195 号格。`SpeciesIcon::Texture { code, path }` 登记独立贴图，`code` 为 1-based `u32`（`>= 197`）：`197..=255` 可直接写入 `EXT` 图标栏，`>= 256` 则在自定义任务清单（`nativeNX/table/quest/**/*.json`）的可选 `icons` 数组（最多 5 项，`null` 保留 `EXT` 原字节，`0` 清空，`1..=196` 走 GU 原生图集，`>= 197` 走扩展贴图）中绑定。将 TEX 放在柜台可直接加载的 `romfs/nativeNX/` 路径下，注册时使用反斜杠并省略扩展名。

内容插件可通过 `MonsterContext::part_break_stage` 读取已完成的破坏阶段，通过 `break_reaction_part` 识别当前 GU 破坏反应的部位。`mark_broken_parts` 通过 GU 的 `A3C94` 累加物种指定的破坏标志，保留已经设置的位。需要断尾的物种可显式登记 `TailModel`、`Parts`、`OptionalMotion` 和 `Carve0` 至 `Carve4`，由主控个体调用 `detach_tail` 提交起始关节与目标落点。`tail_detached` 读取原生断尾位，`set_draw_group_visible` 可同步模型绘制组。物种自行选择触发条件、关节和绘制组。

`SpeciesManager` 提供 `is_native`、`is_registered`、`is_available` 与 `hunting_record` 查询，并按完整打包物种 ID 关联任务、个体及角色狩猎记录。已发布的物种与变种应保持编号稳定；同一声明可重复登记，重复占用 ID 且配置不同会返回冲突。

物种登记成功后，可用 `SpeciesManager::register_note(kind, &MonsterNote)` 将其加入「猎人笔记 → 怪物列表」。这个可选接口使用独立服务 `mhgu::MonsterNotes`（`MNT1`）。说明至少提供一种语言，狩猎提示可省略。文本按 GU 的九种语言排列，缺译时优先使用英语。支持立即公开（`Always`）或该角色首次讨伐／捕获后公开（`AfterHunt`）。原版列表有 123 条，扩展最多登记 132 条；重复登记相同资料可成功，冲突会返回错误。[接口定义](src/monster/species/notes.rs) · [极吼登记示例](../../plugins/em108-howling-zinogre/src/lib.rs)

`on_create` 接受安全的 `extern "C" fn(&mut MonsterContext<'_>)`，在 GU 写完出场参数（含 `actor + 46576` 打包 ID、`+46580` `base_kind` 与 `+46581` `sub_kind`）后、挂入场景前执行。行为回调可通过 `MonsterSelector::for_species(id)` 精确匹配单个变种，或通过 `MonsterSelector::for_base(base_id)` 通配整族变种。任务运行时能力位于 [quest](src/quest/mod.rs)，通过 `QuestManager::current()` 获取游戏线程句柄，调用 `is_unlocked` 查询 GU 原生解锁状态或通过 `register_unlock` 登记 `UnlockCallback`（无注册或全部返回 `Native` 时走 GU 原生判定）；宿主机离线任务二进制编解码（`QuestGroup`、`QuestData`、`.qdl` 的 `QuestLink`、`.gmd` 的 `QuestGmd`）位于 [mhgu-resource::quest](../mhgu-resource/src/quest.rs)。见[物种接口](src/monster/species.rs)和[极吼样例](../../plugins/em108-howling-zinogre/README.md)。

## 怪物行为扩展

[monster](src/monster/mod.rs) 提供宿主机可编译的值类型（`MonsterKind`、`MonsterSelector`、`ActionId`、`TransitionMode`、`ActionDecision`）与纯 Rust 声明式规则引擎 [policy](src/monster/policy.rs)（`BehaviorProfile`、`ActionRule`、`Condition`、`RuleOutcome`、`const` 链式构造器 `ActionRule::replace` / `replace_group` / `block` / `custom`、`validate_rules`、`evaluate_rules`），以及 Switch ARM32 运行时接口：

- [context](src/monster/context.rs)：`MonsterContext` 在游戏线程回调内借用活体 `uEnemy` 对象，提供种类、变种、出生标识、区域、模型绑定状态（`has_model`）、三轴缩放（`scale`）、动画采样（`motion_sample`）、已发现猎人掩码（`detected_hunters`）、本地控制权（`locally_owned`）、血量、当前/上一动作与目标距离查询，以及受控制权保护的 `request_action`（调用 GU `76154`）。
- [behavior](src/monster/behavior.rs)：通过 `behavior::when_ready` 在 Forge 初始化阶段向 `BehaviorRegistry` 登记常驻 `BehaviorHooks`（`on_spawn`、`on_think`、`on_action_request`、`on_action_tick`、`on_event`，含 `Spawned`、`AreaChanged`、`PartThresholdCrossed`）、声明式 `BehaviorProfile`（不设固定条数上限，按 `trigger.group` 建索引）、编译后的 [BehaviorProgram](src/monster/program.rs)（32 位寄存器字节码与解释器），或原生 `EMC` 表覆盖 [EmcOverlay](src/monster/emc.rs)（支持在原生 `EMC` 流中嵌入 `0xA8` 自定义谓词块与 `0xA9` 自定义效应指令）。支持通过 `upsert_hooks` / `upsert_profile` / `upsert_program` / `upsert_emc_overlay` / `upsert_predicate` / `upsert_effect` 与 `unregister_*` 在游戏线程热替换或卸载已登记项。第三方扩展模组还可通过 `register_predicate`（`PredicateId`）、`register_effect`（`EffectId`）与 `register_middleware`（`EngineMiddleware`）扩展规则引擎及 `EMC` 字节码；未注册或未匹配时保留 GU 原生行为。需要修改怪物对猎人的命中反应或异常积蓄时，通过[命中回调](src/monster/hit.rs)登记 `hit::register`。
- 已登记的怪物动作回调可调用 `MonsterContext::tick_motion_action(clip, first_frame)` 播放单片段并在拥有控制权的实例上通知 EMC 续行。起始帧使用 GU LMT 的采样单位。`tick_motion_action_with` 将有序标记和当前姿势帧传给插件，每次动作进入各执行一次已跨过的标记。`open_attack` 开启主攻击通道。`open_attack_channel(AttackChannel, row, flags)` 选择主或次通道，各自拥有序号与绑骨形状；`open_attack_channel_scene_clock(AttackChannel, row, flags, elapsed)` 通过 GU `7DC2C`（`a4 = 5`）开启按纯场景时钟倒计时的攻击通道并扣除已过场景帧数，独立于动作播放倍速（`open_attack_channel` 保留 `a4 = 1` 原生路径）；`close_attack_channel` 单独回收所选通道，`close_attacks` 同时回收两者。这些调用只对本地模拟拥有者生效。回调可用 `play_clip` 切换动作内的片段，并可用 `set_motion_speed(speed)` 调用 GU `B0870` 同步设置动作播放倍速（更新 `status+920`、`actor+1292` 与 `actor+1612`）。 `tick_motion_sequence` 接受同一动作的多段 LMT 片段。每段标记采用该片段自己的 GU 采样帧，`transition` 指定切换到下一段的采样帧；最终片段结束后通知 EMC 续行。
- `tick_motion_sequence_with` 接收逐段混合长度和完成回调。中间段可将 `transition` 设为 `MotionSegment::ON_END`，按当前客户端的 GU 动画结束信号换片。插件接管讨伐死亡动作时可在逐帧回调中调用 `finish_slain_motion`，末帧按 GU 的讨伐类型和已有采集点检查触发一次尸体剥取虚方法。`resume_into_next_action` 在下一条 EMC 指令直接请求另一项经插件确认的动作时保留末姿势，由 GU 常规更新继续取指。其他指令及重复请求走原生完成入口。`play_clip_blended` 可显式指定 GU 混合帧数。
- `primary_target_position` 和 `target_yaw` 读取 GU 当前目标槽。`simulation_position` 读取模拟坐标，`set_simulation_position` 与 `set_yaw` 仅对拥有模拟权的实例生效。`terrain_blocks_path` 使用与 EMC 0x71 同一场地查询，`floor_at` 返回指定位置的地面高度。`hunters_in_area` 按参与槽返回同区活跃猎人，拥有模拟权的物种可用 `track_hunter` 选定具体槽。`next_emc_action` 可读取游标紧随的原生动作请求。`primary_hunter` 可识别单一玩家或掩码玩家槽，`schedule_emc` 让拥有模拟权的个体保留目标和末姿势并在下次原生更新续行。
- `MonsterContext::hunter_recognition_frames()` 通过 GU `71304` 读取 DTB 配置的猎人识别初始帧数。资源尚未绑定或缺少识别表时返回 `None`。`engage_hunter` 在同一区域的有效猎人槽上调用 `C4194` 刷新识别并进入接战阶段，缺表时跳过。
- [怪物行为工具](../mhgu-monster-dsl/README.md)使用 EM 描述状态、函数、事件和原生动作请求，EMCASM 提供逐指令汇编，EMC 直接交给 GU 解释器。[导出器](../../tools/mhgu-monster-extract/src/main.rs)的 `--all --emit-asm` 按 rEnemyCmd 资源类型遍历 RomFS 并验证两种文本的字节往返。

独立风格可在注册后调用 `guard::own_private_guard_entry(style_id)`。本地猎人执行该风格登记的私有动作时，SDK 从 GU 命令表移除普通防御行，同时拦截控制器以外的防御切招。控制器仍可依招式派生回盾。防御受击槽按原有格挡结算授权。

物种回调可用 `MonsterContext::spawn_world_attack` 从自己的 HDE 和 HTS 创建独立世界攻击体。HTS 关节位的 `0xffff` 表示世界轴，`0xfffe` 表示按提交的朝向旋转。需要俯仰的调用方可用 `spawn_world_attack_with_pitch(attack, pitch)`，让定向端点先绕局部 X 轴旋转，再应用朝向。角度均以 65536 单位为一周。每行球体或胶囊使用自己的半径。延迟和已过时间使用 GU 帧。句柄可用于续时、移动或撤销，伤害归属和命中序号由 GU 管理。`spawn_attached_attack(row, elapsed)` 为物种创建带独立寿命的绑骨 HDE 接触体。GU 按场景时钟扣除剩余帧，每次碰撞按本体当前骨骼和部位状态展开 HTS。换动作保留接触地址和命中序号，调用方传入越过起始标记的 GU 帧数。需要保留粒子句柄的物种可用 `particle::observe_release` 订阅原生释放事件。[世界攻击接口](src/monster/world.rs)

对于 HTS 组只含一个球体的 HDE，物种可用 `sustain_world_attack_swept(id, position)` 移动并续时。每推进一刻提交一次球心。`MWH2` 将相邻两次位置连成原球半径的胶囊，在下一轮 GU 扫描中按提交顺序结算全部移动段。扫描完成后恢复当前位置的球体。沿用原接触体的拥有者、HDE、命中序号和来袭方向。旧运行时或不支持该形状的句柄会返回 `false`，调用方可改用 `sustain_world_attack`。[HDE 世界攻击接口](src/monster/world.rs)

世界攻击的扫掠扩展 `MWS1` 从 HDS 行与已加载的单形状 HTS 组创建 shell 接触体。调用 `spawn_world_shell_attack` 后，用现有世界攻击句柄逐次提交 `sweep_world_attack`，由上次与当前位置和半径形成世界空间胶囊。一次提交只参与下一轮 GU 扫描，原生命中序号随句柄保留。`world_attack_contact` 读取最近一轮的接触字节，`255` 表示提交后未命中，`None` 表示该轮未提交或未获得形状槽。按需填写原生怪物接收反应，`255` 沿用 HDS。用 `cancel_world_attack` 结束接触体，SDK 在脱离 GU 链表后释放持有的 HTS 引用。飞行、地形接触与表现由内容维护。[HDS 胶囊接口](src/monster/world/sweep.rs)

物种可通过 `direction::register(kind, rows)` 登记逐 HDE 行的传播方向。 `OwnerAtSpawn` 在打开攻击通道或创建独立接触体时保存物种模拟朝向，再应用有符号偏移。`RelativeToHunter` 在猎人碰撞中按防御面向应用偏移。两者均使用每周 65536 角度单位。未登记、未匹配或 `Native` 的行使用 GU 原生方向。[攻击方向接口](src/monster/direction.rs)
