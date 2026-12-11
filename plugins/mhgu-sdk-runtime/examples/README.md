# MHGU SDK 运行时示例

本目录提供与 [mhgu-sdk-runtime](../README.md) 约定目录扫描（`equipment/`、`item/` 与 `quest/`）、`EEF1`/`EES1`（特效与音效）、`ETR1`/`ETS1`（战斗与数值词条）、`ITM1`/`IMS1`（自定义素材/道具）、`QST4`（自定义任务清单）、原生表只追加扩展及自定义 Rust 插件服务完全对齐的参考示例。

> 所有 JSON 示例均为自包含结构化清单，会在宿主机单元测试（`parses_and_resolves_all_example_manifests`、`parses_all_example_item_manifests`、`parses_all_example_quest_manifests`）与 ARM32 Unicorn 离线回放（`test_runtime_example_manifests_load_cleanly`、`test_runtime_example_item_manifests_load_cleanly`、`verify_quest_registry.py`）中自动校验，确保字段名、参数范围、类型与运行时解析保持同步。示例内的资源路径（`arc\example\...`、`weapon\example\...`、`sound\se\example\...`、`effect\example\...`）为演示占位路径；部署到实机时请放置对应的 GU 格式 `.arc`/`.mod`/`.mrl`/`.lmt`/`.srqr`/`.efl` 资源。

## 目录索引

| 文件 | 示例内容 |
| --- | --- |
| [equipment/00_presets.json](equipment/00_presets.json) | 跨清单共享预设：`effect_presets`（绘制组、材质动画嵌套继承及 `null` 复原默认、独立 SRQR 音效、PEL 粒子）与 `trait_presets`（刃鳞阈值/回避点覆盖及 `null` 复原、二名狩技/炼金槽）。 |
| [equipment/weapon/native_greatsword.json](equipment/weapon/native_greatsword.json) | 原生大剑（`weapon: 0`）：九语言文本、自定义模型与 `pwl` 自动分配 `model_id`、商店上架、锻造/升级配方、正/反向派生（`derivations` / `derived_from`）、多特效与音效 ARC 重定向，以及单把武器叠加 `mhgu:bladescale` + `mhgu:chaotic_affinity` + `mhgu:deviant_gauge` 多词条。 |
| [equipment/weapon/native_bow.json](equipment/weapon/native_bow.json) | 顶层 `"weapon": 10` 原生弓清单：`arc_shot`、`charge_shots`、`coatings` 与 `mhgu:enhanced_close_coating` + `mhgu:deviant_gauge` 词条。 |
| [equipment/weapon/native_light_bowgun.json](equipment/weapon/native_light_bowgun.json) | 顶层 `"weapon": 6` 原生轻弩清单：`load_shell_count`/`load_enable_shell` 与可调参 `mhgu:evade_reload`。 |
| [equipment/weapon/native_longsword_effects.json](equipment/weapon/native_longsword_effects.json) | 顶层 `"weapon": 7` 原生太刀（`id: 205`）：刀刃与刀鞘双模型、GU 1.4 气刃发光位 `states: [23]`、全部 5 个内建 `mhgu:*` 特效/音效模板及 `mhgu:bladescale` 词条。 |
| [equipment/weapon/extended_weapon.json](equipment/weapon/extended_weapon.json) | 自定义扩展武器（`weapon >= 16`）：主副手模型、统一基准价值（`price` / `shop`）、纯材料锻造/升级/反向派生、引用 `custom_states` 的自定义状态特效，以及引用第三方插件词条 `example:frenzy_guard`。 |
| [equipment/armor/example_series.json](equipment/armor/example_series.json) | 约定 `armor/` 目录与扁平 `part: 0..=4` 声明：同 `id: 1300` 自动合并五部位、男女分拆路径、`levels[]`（`limit: true`）自动推导 `rArmorBuildData`、`mhgu:draw_group` / `mhgu:material_anim` / `mhgu:particle` 外观特效（随 `record + 8` 幻化），以及 `mhgu:bladescale` / `mhgu:deviant_gauge` 实际穿戴词条（仅随 `record + 6`）。 |
| [equipment/armor/gimmick_helm.json](equipment/armor/gimmick_helm.json) | `armor/` 下显式 `id: 1301`（省略 `model_id` 自动分配）带男女分拆路径、独立 `lmt` 机关动画、共通音库槽 `0` 与 `mhgu:deviant_gauge` 词条的单件头饰示例。 |
| [equipment/amulet/example_amulets.json](equipment/amulet/example_amulets.json) | `amulet/` 清单：新增护石等级（显式固定 `id: 11`）、技能池（`skill_pools`）与孔数概率池（`slot_pools`，四项之和 `<= 100`）。 |
| [item/example_materials.json](item/example_materials.json) | `item/` 对象清单（`{"items": [...]}`）：九语言怪物素材（`id: 3001`）及省略默认字段、突破原生存档 12 位 `4095` 上限的高 ID 素材（`id: 5001`）。 |
| [item/example_tickets.json](item/example_tickets.json) | `item/` 顶层数组清单（`[...]`）：自定义任务票券/交换素材（`id: 3100`）。 |
| [quest/example_hub_quests.json](quest/example_hub_quests.json) | `quest/` 顶层数组清单（`[...]`）：集会所下位 ★3 / 上位 ★7 / G★4 自定义任务（`11000001`–`11000003`），涵盖 `category`/`star` 显式路由、`mirror`/`always` 解锁与 `required_species` 单物种/多物种数组门控。 |
| [quest/example_village_and_special.json](quest/example_village_and_special.json) | `quest/` 对象清单（`{"quests": [...]}`）：村猎喵任务（`category: "village"`, `prowler: true`）与特殊许可锁定占位任务（`category: "special_permit"`, `unlock: {"kind": "locked"}`）。 |
| [plugins/custom_effect_and_trait.rs](plugins/custom_effect_and_trait.rs) | 第三方内容插件 Rust 代码参考：订阅 `equipment_effect::when_ready` / `equipment_trait::when_ready`，登记自定义 `ParamField` Schema、`bind_state_provider`、`on_part_update`、`on_evade` / `on_art_gauge` / `on_crit_roll` / `on_stats`，以及游戏内绑定防具系列级（`part: None`）词条。 |
| [plugins/custom_items.rs](plugins/custom_items.rs) | 第三方内容插件 Rust 代码参考：订阅 `item::when_ready`，使用 `ItemRowData::material` 与完整 `ItemRowData` 配合 `ItemText::Localized` / `ItemText::Single` 通过 `ITM1` 注册扩展素材。 |

## 使用与规则要点

1. **按需投入使用**：将 `equipment/`、`item/` 或 `quest/` 下需要的 JSON 放入 `romfs/nativeNX/table/equipment/`、`romfs/nativeNX/table/item/` 或 `romfs/nativeNX/table/quest/` 对应目录结构即可；若不需要某一类扩展，直接省略对应文件（未注册或未绑定时运行时走零钩子直通）。
2. **只追加、不修改原版（强制显式稳定 `id`）**：
   - 所有装备、护石等级与自定义素材/道具必须显式填写稳定 `id`（禁止省略、`null` 或 `0`），防止模组加载顺序变化导致存档错位；仅 `model_id` 在携带自定义模型/ARC/`pwl` 时可省略或填 `null`（按当次加载动态分配）。
   - **武器类型与武器装备 ID 双重保护**：自定义武器类型 `WeaponId` 须 `>= 16`（保护 GU 原版 `0..=15`）；自定义扩展武器装备 `id` 须 `>= 256`（`0..=255` 留给 GU 原生武器表行保护）；追加的 GU 原生武器 `id` 须落在各武器种原版行数之后（`native_weapon_count(kind)..=255`，例如大剑 `>= 137`、太刀 `>= 129`、弓 `>= 108`、重弩 `>= 110`、盾斧 `>= 81` 等）。原生武器携带自定义模型/`archive`/`pwl` 且省略/`null` `model_id` 时自动分配 `>= native_model_limit`（盾斧 `150`、其余 `200`）；带自定义资源时显式填 `model_id < native_model_limit`（含 `0`）会被拒绝。
   - 防具系列必须显式填写 `id`（`1287..=65535`，保护原版 `0..=1286`），自定义防具 `model_id` 在省略/`null` 时自动从 `800` 起分配（带自定义资源时显式 `model_id < 800` 含 `0` 会被拒绝）。
   - 护石等级必须显式填写 `id`（`11..=255`，保护原版 `0..=10`）；原生音效表扩展仅对 `srqr_no >= 200` 生效。
   - 自定义素材/道具必须显式填写 `id`（`2991..=65534`，保护 GU 原版 `rItemData` 的 `0..=2990`），`max_carry` 须为 `1..=99`；超过 12 位（`>= 4096`）的 ID 通过角色侧车 `custom_items` 持久化，不破坏原生存档流。
   - 自定义任务必须显式填写千万以上 `quest_id`（`>= 10_000_000`，边境约定 `11xxxxxx`；`< 10_000_000` 全部受原版保护，拒绝注册并原版透传解锁），并在清单内显式声明 `category`、`star`、`prowler`、`group`、`unlock` 与 `required_species`（支持单个物种 ID 或物种 ID 数组，数组内全部物种均须注册后方解锁），不再依赖十进制位号段编码。
   - 依赖独立地图的任务填写 `required_map`。例如 `"required_map": 70` 要求先加载并注册古迹。夜晚任务也填写基础 ID。
3. **清单单类别隔离、武器编号来源与词条幻化隔离**：
   - 每个清单文件仅允许声明一种装备类别（禁止在同一文件内混写武器、防具与护石，护石清单亦不可带 `archive`）。
   - 武器类型仅由清单顶层 `"weapon"` 字段决定（禁止在 `equipments[]`/`derivations[]` 单条内写 `"weapon"`，也禁用 `weapon/` 下顶层数组 `[...]`），不根据目录名称推断。
   - `effects`（外观/粒子/动作/音效）在防具上读取 `record + 8` 幻化外观；`traits`（战斗与面板词条）严格读取实际穿戴的 `record + 6` 与注册扩展武器身份，绝不因幻化生效。
4. **Rust 插件编译方式**：[custom_effect_and_trait.rs](plugins/custom_effect_and_trait.rs) 与 [custom_items.rs](plugins/custom_items.rs) 展示 `crates/mhgu-sdk` 公共接口写法，供独立插件 crate（带 ARM32 `mhgu-forge` 目标配置）参照使用，不作为本运行时的宿主例程编译。
