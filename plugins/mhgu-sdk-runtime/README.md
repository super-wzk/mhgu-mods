# MHGU SDK 运行时

Forge 插件由 `mhgu-sdk-runtime` 构建，发布为 `mhgu-sdk.nro`。它提供武器和风格注册、扩展装备箱、武器交易、自定义物种、自定义地图和角色存档服务。Rust 模组通过 [mhgu-sdk](../../crates/mhgu-sdk/README.md) 注册武器、风格、物种与地图。

自定义地图服务（`stage.rs`，`STG2`）仅在首次注册自定义地图（`28..=99`）时安装钩子：拦截任务地图编号与出生区查询（`0x3A30F4`、`0x3BD2A8`、`0x3AD988`）、ARC 路径构造（`0x15339C`）、共享全局资源查找（`0x152960`，覆盖碰撞、场景模型/光照、区域信息、小地图 UI、采集、环境特效与区域关联表 `53872` `relation\m{m:02}\m{m:02}a{a:02}`）以及任务板地图名与底图显示（复用 `quest/board.rs` 共享的 `0x61225C` 行绘制入口，另挂接 `0x613170`、`0x6135FC`、`0x614778`），按 `(map_id, area_id, is_night)` 自动合成该地图全部原生路径并支持夜晚回退到白天资源，无需原版模板或资源重定向表。离线验证见 [地图注册回放](tests/verify_stage.py)。

自定义怪物可通过 MRW1 登记捕获及部位破坏报酬组。原生武器清单支持可选七色累计斩味数组。

自定义任务服务（`quest/mod.rs`，`QST4`）将千万以下原版任务 ID（`< 10_000_000`）纳入保护（清单与 C ABI 均拒绝注册 `< 10_000_000` 的 `rQuestGroup` 条目，且 `0x3D7E90` 解锁钩子对 `< 10_000_000` 始终原版透传）；对千万以上自定义任务（`>= 10_000_000`）支持约定目录 `app:/nativeNX/table/quest/**/*.json` 自动扫描注册，通过清单显式声明 `category`（`village`/`hub`/`arena`/`training`/`special_permit`）、`star`、`prowler`、`group`、`unlock`（`always`/`mirror`/`locked`）与 `required_species`（支持单个物种 ID 或物种 ID 数组，全部注册后解锁），并在存在有效清单条目时惰性安装 `rQuestGroup` 追加（`0x39BB30`）、任务解锁（`0x3D7E90`）、本地 RomFS 加载与 8+ 位 `.gmd` 引用重试（`0x3BA3C8`/`0x3BA88C`/`0x2321E8` 与 DLC 缓存拦截）、柜台分桶与承接/参团/公告板同步（`0x3BB318`/`0x3BE7E4`/`0x3BF558`/`0x3C3800`/`0x3C47A0`）、斗技/训练预设隔离（`0x3C07A4`/`0x3C09EC`/`0x3C131C`/`0x3C1568`/`0x3C2038`）以及全套分类/星级路由钩子，使 `11xxxxxx` 等任意千万以上 ID 均不再依赖十进制位号段区分。离线验证见 [任务注册回放](tests/verify_quest_registry.py)。

任务清单的可选字段 `required_map` 接收一个自定义基础地图 ID（`28..=99`）。夜晚任务填写同一个基础 ID，`+100` 只写入任务数据。登记该地图后，任务才可按原有规则开放、接取、发布或参团。使用 GU 原生地图的任务省略该字段。

自定义素材与道具服务（`item/mod.rs`，`ITM1` / `IMS1`）保护 GU 原版 `0..=2990`（`2991` 行），仅在扫描 `app:/nativeNX/table/item/**/*.json` 或经 C ABI 注册 `2991..=65534` 的有效素材后惰性安装扩展钩子：在 `0x19355C`（`sItemData::init`）及动态注册后按只追加方式扩展 `rItemData`（56 字节行数组，`0x19222C` 析构前恢复原版缓冲避免跨分配器释放），复用共享 `0xB84114`（`0x18583AC`）提供九语言名称与说明，接管 `0x1943D4`/`0x194408`/`0x19443C`/`0x194460` 避免原版道具位图越界，并在道具箱和随身道具袋序列化时，把扩展道具的完整编号、格位和数量分别保存到角色侧存档的 `custom_items` 和 `custom_pouch`。对应的 GU 槽位写入空记录，读档时按角色恢复；旧存档缺少 `custom_pouch` 时按空列表处理。

工房配方、按类别选料、生产与强化确认、道具商店的商品栏和结算均可识别已注册的扩展道具。整理含扩展道具的箱子时，按道具排序号排列，每组最多 99 件，沿用 GU 的预览和确认流程。离线验证见 [素材与道具注册回放](tests/verify_item_registry.py)。

从仓库根目录运行 `python3 plugins/mhgu-sdk-runtime/package.py`，生成开发安装目录 `plugins/mhgu-sdk-runtime/dist/mhgu-sdk/`。SDK 可单独加载，其依赖与默认行为须符合[职责边界](../../docs/development.md#sdk-职责边界)。

游戏只需安装一份 SDK 模组。升级时更新 SDK 和武器模组。武器的固定位置碰撞继续使用 SDK 统一挂接的 GU 碰撞展开入口 `1696FC`。

独立风格启用控制器后，`2E9B7C` 绑定命令表和 `2AB670` 切换动作都过滤由 GU 武器虚表派发的跳步、空战和武士道派生、勇气纳刀与回避。扩展武器通过 `guard::bind_stance` 启用 GU 普通防御。未绑定防御姿态的扩展武器只在 GU 结算已接受的精确防御时进入防御硬直。收到已识别装备标签的队友也采用相同规则，明确识别为扩展武器时只接受其注册武器动作和 GU 共用武器槽。普通回避、受击、落地、共用互动、片手刃药动作 `1:195/261` 和风格保留的狩技仍走 GU。风格可用 `action::command::bind_native_filter` 进一步过滤自己的命令表。原版风格和未标明风格的队友继续使用 GU 动作。

收到队友装备资料后，GU 的动作编码和解码会查询该风格的公共动作映射。能识别扩展近战武器身份的任务猎人使用公会大剑的共用动作请求。[公共动作回放](tests/verify_expanded_motion.py)

GU 的公共小刀动作也位于武器组 16。`2B81A0` 处理槽 801–807、809 和 810，绑定命令表及切换动作时保留这些槽。墙面小刀收招后由 GU 决定挂回墙面或离开当前姿态。[八武器攀爬回放](tests/verify_climbing.py)

扩展近战武器进入任务时，SDK 在 `275A68` 为本地猎人和已识别的队友建立独立的 GU 装备。原版大剑第 0 行提供武器记录、猎人类、公会风格和命令表，扩展实例提供自身模型、动作、属性和珠子。GU 用 `26FC24` 重算任务装备。猎人销毁时释放该副本。切换猎猫等流程往装备管理器拷回时使用原版装备记录。[任务装备和切回回放](tests/verify_expanded_motion.py)

任务武器在 GU 部件准备入口 `288D10` 等待扩展模型就绪，由 `289670` 提交绑定。双手装备的主模型和副模型均就绪后再提交主部件，武器判定分别读取自己所在部件的关节。扩展模型不可用时，GU 可继续使用已提交的原版资源请求。[任务模型与挂点回放](../tonfa/tests/verify_port.py)

联机装备包经 `202894 → 274400` 写入房间槽位。对已识别的扩展武器及其换回原版的更新，SDK 按原生绑定 `26FD90` 和退房 `2776D4` 确认槽位所属猎人，在 GU 重算能力值前恢复装备记录中的猎人引用，使 `26E964` 能通知正确的猎人更新防具。任务和集会所猎人处理扩展换装时，目标部件仍忙会保留 GU 的装备变更位（`+9344`），空闲后由 `2861F0` 读取最新配装。已知的扩展武器在本次请求的准备阶段（`288D10`，状态 3）等待归档和主、副模型，再由 `289670` 首次绑定。资源确定缺失时使用本次请求的原版结果。[联机装备与模型回放](../magnet-spike/tests/verify_lobby_model.py)

GU 的收刀移动表 1000/1001 通过 `1:4/5/29` 上台阶，持刀公会表 2000 使用 `1:137–139`。GU 派发起爬、抬升和台面收尾。回到地面后武器控制器恢复。[台阶与攀爬回放](tests/verify_climbing.py)

GU `2C181C` 在部分受击反应结束时查询普通举防。采用公会大剑底座的猎人若当前风格不接受这个防御动作，运行时会在查询时告知 GU 改走公共移动恢复。已启用普通防御的扩展装备按 GU 原生规则处理。[受击恢复回放](tests/verify_reaction_recovery.py)

GU 的怪物命中入口 `17885C` 按登记风格派发独立判定的 `world_contact::bind_impact` 回调。坐标沿用本次命中的碰撞实例，伤害和眩晕继续由 GU 结算。

风格可为单胶囊斩击登记 `world_contact::bind_cut_priority`。运行时以 GU 已展开的碰撞形状和有效斩肉质选择受击行，伤害与部位结算沿用 GU 原生入口。[回放](../great-sword-extreme/tests/verify_style.py)

内容插件在 Forge 初始化阶段登记风格。SDK 在绑定时收集碰撞回调、队友逐帧观察及粒子释放的订阅者。战斗中这些入口只遍历各自的订阅名单。扩展装备登记时保留对应的风格条目，之后可直接从装备定义取得。[共用武器回放](tests/verify_weapon_styles.py)

注册器在 GU `2A79CC` 调用 `27EBBC` 时向当前风格提供已过滤的按键。磁斩锤在这里等待组合键，并在确认普通翻滚或收刀时将按下沿交给原版指令表。对于风格已接管的按键，注册器还会撤销对应的原生收刀和翻滚缓冲，并检查随后到达的动作请求。当猎人未处于自定义动作且命中 GU 原生束缚/异常判定（`2A98AC` 雪人/泥人/蛛丝/骸龙骨粘液/重泡、`2F1900` 气绝、麻痹 `+10404`、睡眠 `+10412`）时，`27EBBC`、`282DA8` 与 `action::activate_hunter_art` 直接让出控制权交由 GU 处理，避免绕过原版空指令表 `9999`。见[物理手柄输入回放](../magnet-spike/tests/verify_inputs.py)与[穿龙棍回放](../tonfa/tests/verify_port.py)。

SDK 在碰撞展开入口 `16ABAC` 前接收风格提交的独立接触对象，供强化磁冲击等场景命中使用。该入口返回后，SDK 为当前任务猎人的风格派发碰撞查询。磁界弹查询怪物受击形状，打击形态磁力回避在 `16B15C` 结算前查询来袭攻击形状。注册武器也可观察所有本地任务猎人的碰撞通行，用同一受击场景查询怪物出生实例、控制权和受制动作。对应接口见 [MHGU SDK](../../crates/mhgu-sdk/README.md)。

运行时在 GU `17885C` 结算会心后，将同区存活怪物的磁斩锤命中交给怪物控制端的积蓄回调。回调按攻击者的风格匹配，同时支持本地猎人和队友的近战及独立场景命中。控制端通过 `netEmUniqueData` 发布怪物积蓄、耐性及活动束缚资料，接收端按 GU 发送者和怪物控制成员核对同区出生实例。风格的着地请求、确认和中断复用该通道，只有目标怪物控制端能确认。同一控制端也结算队友的磁缚终结与倒地。

磁缚通过 `76AFC` 对本机控制的怪物请求 GU 地面受制动作。运行时在同一次请求的 `A2C04` 中设置计时，原版麻痹自行进入原有初始化。共享受制动作计时有效时，`A27C8`、`A2B10`、`A2E18` 仍用 GU 计算异常积蓄和衰减，但把本次达标限制为阈值前一点。原版受击和部位结算照常执行。联机时使用 GU 的 `netEmAction`，`1EB1E8` 在 `status_bit` 的高 12 位写入 GU 帧数。`CC154` 只为同一出生实例应用当前控制端发来的受制计时，收到后续动作时清除该计时。GU 转移怪物控制权时保留现有计时。[GroundHold](../../crates/mhgu-sdk/src/combat/collision/hurt/ground_hold.rs) 按出生实例继续查询该动作，当前控制端可释放受制怪物。

风格可显式请求打断兼容的地面动作，或接替正在计时的地面眩晕、麻痹或睡眠。请求沿用 GU 对特殊受击、陷阱和骑乘的限制。带受制时长且通过控制端校验的复制动作也会接替本地正在播放的异常动作，受制初始化保留毒与异常积蓄。

## 武器风格

在 MHGU 1.4 的装备箱打开原版「切换风格」页面，原版武器已注册的风格会列在六个原版风格之后。装备扩展武器时，原生页面直接显示它已生效的注册风格与说明。用原版光标选择并确认；取消或退出不会改变已装备风格。选择原版风格会恢复 GU 的动作。超过八项时可左右翻页。

普通防御扩展由 `mhgu::GuardStanceV1` 提供。在扩展武器登记半角后，GU 防御组 32 的动作 0、1、9 可使用该角度。原版武器走 GU 的武器类型判定。风格接管成功动作时可调用 `guard::take_for_followup` 取已结算的格挡结果，直接播放自己的接招。

个人状态和队友状态的概要、详情使用实际装备对应的风格名称。队友名称随 GU 的装备资料同步，双方需要加载支持风格资料同步的 SDK，查看方需要安装对应风格。未收到可识别的风格编号时，界面使用 GU 原有名称。

注册了联机回放的原生武器风格与扩展武器均可登记位置事件。动作和位置事件沿用 GU 的任务包。SDK 从原生装备资料定位接收端的武器插件，原生坐标与插值照常应用。接口见 [MHGU SDK 联机回放](../../crates/mhgu-sdk/src/weapon/style/remote.rs)。

在装备箱登记或覆盖装备组合时，SDK 记录当时的风格。概要和详情显示该组合保存的风格，穿上组合后恢复。原版组合或缺少已记录插件时沿用组合的 GU 原版风格。调换组合时风格随组合移动，删除或覆盖时清除旧记录。斗技场固定装备预览和公会名片历史沿用 GU 记录。

SDK 加载后，按下右摇杆（R3）使用 GU 原生目标选择，循环切换任务目标。左摇杆按下（L3）的地图缩放等操作遵循 GU 当前的操作设置。原版附加肩键的聊天快捷键也会停用（默认 ZR，随 GU 肩键设置交换），聊天仍可通过原版菜单或触屏打开。

猎人笔记的「武器操作指南」在 GU 武器的原有风格之后列出已安装的极之型手册。有手册的扩展武器在随从猫之后有自己的武器分类和风格页。暂停菜单的「使用说明书」中按 A 打开指南，已装备扩展武器时先显示该武器。装备箱的「切换风格」页也可按 X 直接打开已装备扩展武器的指南。方向键左右翻页、上下切换武器，取消键返回。手册使用简体中文，可以在装备该风格之前查阅。

手册是风格插件的可选项。风格登记成功后可调用 `mhgu_sdk::weapon::style::manual::bind(id, include_str!("manual.txt"))`。UTF-8 文件用空行分页。操作页首行为标题，以下每行用一个制表符分隔操作与招式，最多九行。说明页支持 GU 的 `<ICON>`、`<SIZE>` 和 `<COL>` 标记。两种页面均可写 `{X}`、`{A}`、`{B}`、`{Y}`、`{R}`、`{ZL}`、`{ZR}` 和 `{ANALOG}`。指定方向时用 `{ANALOG_U}`、`{ANALOG_D}`、`{ANALOG_L}`、`{ANALOG_R}` 显示原版方向图标。

## 扩展装备与约定目录扫描

运行时的武器与装备模块管理扩展装备定义、等级表、库存、模型、装备组合，以及对 GU 原生装备表（武器、防具、护石）的按需扩展。[武器模块](src/weapon/mod.rs) · [风格子模块](src/weapon/style/mod.rs) · [约定目录扫描与原生表扩展](src/equipment/mod.rs)

- **约定目录多清单扫描**：运行时在 Forge 启动结束、GU `0x13C630`（`sEquipData::init`）以及自定义 `WeaponId` / 装备注册后，按词法序递归扫描 `app:/nativeNX/table/equipment/` 下任意子目录中的所有 `.json` 清单文件（自动去重）。按约定目录区分载体与校验边界：`weapon/` 下须使用顶层对象 `{ weapon, archive?, effect_presets?/presets?, trait_presets?, equipments, derivations? }`（禁用顶层数组 `[...]`，`archive` 仅限字符串，拒绝 `part`/`armor`/`amulets`）；`armor/` 下使用顶层数组 `[...]` 或 `{ part?, archive?, effect_presets?/presets?, trait_presets?, equipments }`（拒绝 `weapon`/`derivations`/`armor`/`amulets`）；`amulet/` 下使用顶层数组 `[...]` 或 `{ effect_presets?/presets?, trait_presets?, amulets }`；根目录及其他子目录同样须按单一类别编写对象（`{ weapon, archive?, effect_presets?/presets?, trait_presets?, equipments, derivations? }`、`{ part?, archive?, effect_presets?/presets?, trait_presets?, armor }` 或 `{ effect_presets?/presets?, trait_presets?, amulets }`；**禁止在同一清单文件混写武器、防具与护石**，护石亦不可声明 `archive`）。**武器类型仅由清单顶层 `weapon` 字段决定（禁止在 `equipments[]` 或 `derivations[]` 单条中写 `weapon`，也不根据目录名推断或限制武器编号）**；**强制要求显式填写稳定 `id`（禁止省略、`null` 或 `0`）并同时保护 GU 原版武器类型（`0..=15`）与原版武器装备编号**：扩展武器 `id` 须 `>= 256`（保护 `0..=255`），原生武器 `id` 须落在各武器种原版行数之后（`native_weapon_count(kind)..=255`），防具 `id` 须为 `1287..=65535`，护石等级 `id` 须为 `11..=255`；拒绝缺省顶层 `weapon` 字段、未实现槽 `5`/`15`、旧版按操作分开计价的经济字段（`purchase_price`、`levels[].sale_price`、`recipe.zenny`，原版与扩展武器均由 `deny_unknown_fields` 统一拒绝，全面采用 GU 统一的 `price` / `price_change_level` / `limit_level` / `shop` 基准价值模型），以及显式指定内置 `model_id`（`w14 < 150`、其余原生武器 `< 200`、防具 `< 800`）时附加自定义模型/ARC/链/PWL 覆盖。所有清单均使用统一完整字段名（`deny_unknown_fields`，不保留旧缩写别名）：`id`、`weapon`/`part`、`level`/`limit_level`/`price_change_level`/`derive_level`、`forge_recipe`/`upgrade_recipe`/`display_flag`、`sharpness_type`/`sharpness_level`、`sound_request`/`sound_material`、`model`/`offhand_model`/`chain`/`archive`、`details`、`resistances`、`symbol_color`、`male_sound`/`female_sound`、`gimmick_display_type`。武器在 `equipments` 下统一采用 `element`/`element2`（兼按武器机理使用 `bin_type`/`shoot_type`/`insect_type`/`extra`）、`element_value`/`element_value2`（及 `bin_element_value`/`shoot_level`/`music_type`/`extra`，禁用 `elements`/`element_values`）、`levels[].upgrade_recipe`、正向 `derivations` 与子武器反向 `derived_from`（单对象或数组，支持跨清单乱序与晚注册父武器延迟挂接）以及 `shop`（`bool` 或 `{ open_flag, open_flag2 }`）；防具采用与武器一致的扁平单件声明，用数字 `part`（`0=头`、`1=胸`、`2=手`、`3=腰`、`4=脚`，`>= 5` 拒绝）指定部位，同系列 `id`（`1287..=65535`）可在单清单内或跨清单多文件自动合并不同 `part` 到同一系列（重复 `(id, part)` 或冲突的系列字段报错）；移除手填 `max_lv`、`max_lv_for_limit`、`defense` 与 `defense_table`，改以 `levels[]`（`1..=21` 项：`defense` 非降、`limit: true` 连续后缀起自第 2 级以后、非末级可附 `upgrade_recipe`）自动推导 `mMaxLv`/`mMaxLvForLimit`/`mDef` 并去重生成 `rArmorBuildData` 成长表行；防具 `archive`/`model`/`chain` 支持单路径字符串或 `{ male, female }` 对象，原生武器与防具在提供自定义模型/链/ARC（或原生武器 PWL）且省略/`null` 时仅自动分配运行时的 `model_id`（原生武器 `>= native_model_limit`，防具 `>= 800`，附带自定义资源时显式 `"model_id": 0` 会被拒绝）。
- **原版装备与护石只追加扩展（禁止覆盖原版 + 零注册直通）**：未注册任何原生武器、原生派生、防具或护石扩展时，仅挂接轻量入口 `0x13C630` 扫描 RomFS，不安装其余原生钩子。存在有效扩展时再惰性安装钩子，并且**严格不覆盖、不修补任何 GU 原版已有装备、GMD 文本、PWL 行、模型/ARC 路径或已有武器派生槽位**（索引与原版表冲突或来源父武器落在原版行数内的条目会被跳过且保留原版直通）：仅扩展追加新行 `rWeaponXXBaseData`/`LevelData`/`MsgData`（`0x13CC80`、`0x4CA0C4`、`0x4CA540` 及 `0x13C630` 扩展 `rPlayerWeaponList`；支持新增武器间的 `upgrade_recipe`、`derivations` 与 `derived_from`）、`rArmorSeriesData`（`0x129958`、`0x4BFEA4`、`0x4C0324`）、`rArmorBuildData`（`0x12875C` 与 `0x13C630` `s_equip[19]`，从第 `22` 行起按需追加去重防御增量行至最多 `255`）、商店列表（`0x6E7E08`）、`rAmuletData`/`SkillData00..07`/`SlotData00..03`（`0x13C630`）、九语言 GMD 查找（`0xB84114`）以及共享 `0x288D10`/`0x152960`/`0x15339C` 模型与 ARC 路径合成，同时暴露 Rust 服务 `NWP1`、`ARM1`、`AML1` 与 `WOFT`。[约定目录装备回放](tests/verify_equipment_registry.py)
- **装备特效模板、预设与内建 GU 原生模板（`EEF1` / `EES1`）**：约定目录 JSON 支持顶层 `"effect_presets"`（别名 `"presets"`）以及追加原生武器、追加防具系列/部位、扩展武器的 `"effects"` 数组（支持预设名字符串、`{"preset": ..., "params": ...}` 与 `{"template": ..., "params": ...}`）。预设支持跨清单/乱序注册、最多 8 层继承链与循环检测、浅合并参数（显式 `null` 可清除继承到的可选键以恢复模板默认值），并会在所属模板或目标装备注册后自动延迟实例化。运行时禁止为原版内置装备绑定特效（含公共 `register_template` 禁止使用 `"mhgu:"` 前缀）；若仅声明 `effect_presets` 而无任何有效装备绑定，不安装部件钩子（零绑定直通）；按需仅在已绑定模板声明相应回调时才惰性安装部件钩子（`0x307B70` 含 `part+5081 == 0` 在 `0x3078B8` 的回退、`0x303790`、`0x289670`、`0x303C10`，支持防具 `record+8` 幻化外观解析）与 `0x15339C` `case 38` 音效 ARC 重写（仅 `srqr_no >= 200`）。通过同一 `EffectTemplate` 接口内置五个 GU 原生模板：`mhgu:draw_group`、`mhgu:material_anim`、`mhgu:bone_gimmick`、`mhgu:sound_bank` 与 `mhgu:particle`。[装备特效回放](tests/verify_equipment_effects.py)
- **装备战斗/数值词条与内建 GU 原生词条（`ETR1` / `ETS1`）**：约定目录 JSON 支持顶层 `"trait_presets"`（最多 8 层继承链、跨清单合并、`null` 复原默认）与 `"traits"` 数组（字符串简写先查预设再匹配模板名，亦支持 `{"preset": ..., "params": ...}` 与 `{"template": ..., "params": ...}`），可用于追加原生武器、追加防具系列/部位与扩展武器（旧 `special_skill` / `named` 字段保留兼容）。词条严格**按实际穿戴绑定（从 `record + 6` 与扩展注册身份解析，不走 `record + 8` 幻化）**，禁止绑定到原版内置装备及在公共接口占用 `"mhgu:"`。无词条绑定或仅声明 `trait_presets` 时完全零安装；存在有效绑定时按能力惰性安装 `0x2DF9D0`（回避；`handled_native = true` 阻止与 95/297 技能重复结算）、`0x1722C0`/`0x2A2720`/`0x11E3690`（狩技/炼金槽倍率并抑制 `0xDBB98` 的 `1.2x` 二次乘算）、`0xE1FE4`（面板数值重算与红/绿染色）、`0xDE21C`（配合 `0xDE1C0` 狂龙双重会心并同步写入原生武器 `mSpecialSkill = 3`）及 `0xDBB98`（二名标志）；`0x17885C` 会心结算后向已绑定实例派发 `on_crit_roll`。内置五个可调参 `mhgu:*` 原生词条：`mhgu:bladescale`（`threshold=0`、默认 `restore=5` / `restore_with_skill=7` / `evade_points` / `play_sound=true` / `sound_id=129`）、`mhgu:evade_reload`（`reload_count=1`、`reload_count_with_skill=2`、`chance=100`、`play_sound=true`）、`mhgu:chaotic_affinity`（`negative_affinity=0`，仅限武器）、`mhgu:deviant_gauge`（`art_gauge_multiplier=1.2`、`alchemy_multiplier=1.2`、`mark_named=true`）与 `mhgu:enhanced_close_coating`（弓专用，默认 `upgrade_existing_only=false` 授予近战瓶 lv2）。[装备词条回放](tests/verify_equipment_traits.py)
- **完整示例集（`examples/`）**：[运行时示例索引](examples/README.md)提供预设继承链（`00_presets.json`）、全采用顶层 `"weapon"` 声明的原生大剑/独立拆分的弓（`10`）与轻弩（`6`）/太刀（`7`）、自定义扩展武器、五部位合并与显式 `id` 省略 `model_id` 的单件防具、全部 5 个内建特效与音效模板、护石、自定义素材/道具（`item/example_materials.json`、`item/example_tickets.json`）、自定义任务（`quest/example_hub_quests.json`、`quest/example_village_and_special.json`）以及第三方 Rust 插件模板与素材注册示例（[custom_effect_and_trait.rs](examples/plugins/custom_effect_and_trait.rs)、[custom_items.rs](examples/plugins/custom_items.rs)），并由宿主机单测（`parses_and_resolves_all_example_manifests`、`parses_all_example_item_manifests`、`parses_all_example_quest_manifests`）与 ARM32 离线回放共同验证。

从道具箱首页进入「扩展装备箱」，在 GU 的装备管理子菜单选择换装、装饰品、移动或出售。各页面沿用原版的光标、翻页、排序、确认与返回。装饰品页先选装备，再选孔位和珠子，可替换、卸下或一键卸下扩展箱内全部珠子。移动和排序结果随角色保存。已装备的武器不能出售，带珠出售会连同珠子一并结算。基础卖价与商店买价、工房制造/强化/派生费一样，由武器定义的 `price`、`price_change_level`、`limit_level` 与 `rarity` 按 GU 原生公式自动推导，带珠出售会连同装饰珠卖价一并结算。商店、工房与装备格按同一装备编号统计持有数。注册器提供扩展库存、模型、孔位和实例属性，装备扩展武器时，武器的「已装备」标记显示在扩展实例上，原版防具按实际穿戴显示。在原版装备箱可以直接选回先前的武器。[扩展装备箱故障排查](../../docs/weapon-style-troubleshooting.md#扩展装备箱入口)

确认装备扩展武器后，GU 按该武器的近战或远程类别卸下不兼容的防具，保留兼容的防具和护石。卸下的防具及其珠子仍在装备箱。换装对比对候选配装副本执行同一检查。[枪手防具换装回放](tests/verify_armor_switch.py)

[武器注册器](../../crates/mhgu-sdk/src/weapon/registry.rs)提供武器定义、发放、强化和查询接口。角色最多持有 128 个扩展武器实例，允许同时持有同一武器的多个实例。当前整合包包含六个原生武器极之型，扩展装备页显示通过内容插件发放、商店购买或工房制造取得的实例。强化等级由 SDK 持久化，内容插件负责登记配方和实现各级效果。

任务中装备扩展武器时，SDK 会跳过只包含回退武器专用槽的 HUD 布局绘制。生命值、斩味和狩技等共用界面继续由 GU 绘制。扩展武器可通过 `weapon::style::hud::bind_meter` 在斩味旁显示自己的资源槽，SDK 在 `hud0.gui` 的主组下创建 GU 多边形及可选的闪光贴图，图元随任务布局回收。SDK 在原生状态控件更新后检查 HUD0 主组和 GU 的任务状态显示条件，任一关闭时隐藏所有自定义图元。武器也可提供整套 FZ 图集帧，由原生贴图对象绘制槽框、图标、准星和游标。临时提示从同一个回调读取，用 `hud0.gui` 原生文字和条形图元在屏幕中央显示。斗技大会等使用原版固定装备时，GU 会照常显示该装备的武器槽。

装备身份统一由 [records.rs](src/weapon/records.rs) 解析。整套配装用 `records::display`（同时识别本地集会所房间槽位 `manager + 7004 + 1376 * slot`），单件武器记录用 `records::for_record`。插件临时创建的展示记录用 `records::with_record` 限定关联的生命周期。整套装备经 GU 复制（`E175C`）以及临时部件复制（`DADF0`，跳过原生存档箱范围）后继承来源的武器、等级和珠子；状态页与页数查询（`57EDAC`、`57F468`）会对扩展武器及对比栏使用中立的大剑临时记录并清除幻化字段，避免显示错页或沿用回退武器斩味。

任务队友姓名旁的武器图标按联机槽位更新。扩展装备资料或贴图晚于姓名行到达时，在原生面板更新时替换图标，队友切回原版武器时恢复原版图标。绘制保留 GU 的玩家颜色。[联机图标回放](../magnet-spike/tests/verify_magnet_spike.py)

选档时先保留该槽保存的装备编号、等级和装饰品。GU 排队加载预览武器时先请求扩展资源包，再取模型；资源就绪后由原生部件完成首次绑定。技能详情的武器栏和总计使用扩展实例的装饰品点数，即使原版配装的武器栏为空。[选档与技能详情回放](../magnet-spike/tests/verify_magnet_spike.py)

商店和工房预览按当前选中的扩展装备编号绑定模型。预览的原生部件会在模型就绪后补绑，对两部件武器分别更新主手和副手。[工房预览回放](../tonfa/tests/verify_port.py)

扩展装备箱的装饰品对比显示所选武器在镶嵌、替换或卸下前后的技能点数。原版武器栏为空或对应条目不可用时，对比仍使用所选扩展实例。[装饰品对比回放](../magnet-spike/tests/verify_magnet_spike.py)

装备模型在原生武器部件绑定时由 SDK 解析。扩展武器可在注册后调用 `weapon::style::part_motion::bind` 登记主部件的动作库和选片函数。SDK 在 GU 部件更新入口应用挂点矩阵并采样注册轨道。磨刀动作 5255 按原版装备事件 30 标记手持阶段，供挂点和部件选片共同使用。片段有独立的循环终点时按猎人的帧增量推进。内容插件可通过 `part_motion::begin_motion` 为本地或队友登记换招时的部件重播和起播姿势混合。状态栏、装备资料和装备组合按装备 ID 找到名称，风格栏按类型找到风格。查看方缺少对应装备时显示原版资料。

原版装备和组合仍可在移除模组后直接读取。SDK 将扩展武器实例、强化、当前选择和装备组合关联保存在角色槽侧车中。组合关联使用原版记录指纹，应用时缺少武器插件或指纹变化会沿用原版组合。装备箱、队友资料和装备组合回退可用 [离线回放](../great-sword-extreme/tests/verify_menu.py) 核对。

## 商店与工房

进入武器商店的购买武器或工房的武器生产，原版类别之后按每页 7 条继续排列注册类型，按左右键循环翻页，也可从最后一个原版类别向下进入注册类型。第一页向前翻会到包含扩展类别的最后一页。选择对应名称和图标，例如「磁斩锤」。A 打开商品列表，方向键选择装备，A 确认，B 返回。工房生产沿用原版材料面板。首页的「扩展装备强化」位于「装备强化」和「装饰品」之间。GU 强化页从扩展装备格选择实例，显示材料、费用及前后数值。确认后更新该实例，未装备的武器可在成功提示后选择装备。列表中的名称、图标和等级数值都从对应装备读取。

扩展商品通过 GU 商店和工房的原版入口打开同一套列表，由 GU 处理商品翻页、预览操作、退出、确认框及成功音效。SDK 为这些控制器提供商品和配方，为预览提供注册模型。「扩展装备强化」支持同武器升级配方及最多 5 条正向派生分支（支持父武器 `derivations` 正向声明与子武器 `derived_from` 反向挂接）：按等级解锁情况向 GU 共用面板投影目标武器与 `Lv.N` 锁定提示，预览目标装备面板与 3D 模型；若目标 `Lv.1` 孔数不足以容纳已镶嵌珠子，在道具箱有空位时确认派生后会将其返还到道具箱并刷新猎人当前持武模型与技能。GU 扣除钱包里的金钱和原版材料，先用随身道具袋，再用道具箱。购买、制造、强化或派生成功后，原版确认框询问是否立即装备。选择「是」时装备这次交易得到的扩展实例，选择「否」时保留在扩展装备箱。扩展装备箱满时仍可强化或派生已有武器。[武器派生回放](tests/verify_weapon_derivation.py)

在工房预览中切换扩展商品时，SDK 使 GU `4AD8CC` 重新创建预览猎人并请求当前装备的模型。同武器类型的不同装备也按各自登记的资源加载。

## 猎人资料与公会卡片

集会所的角色头顶姓名、玩家资料和任务板参加者名单按各人的实际装备显示武器图标。头顶姓名沿用 GU 的排版、玩家颜色和任务状态标记。任务板按报名行中的房间槽位识别队员。

角色选档预览随光标读取该槽保存的武器。选档等候资源期间沿用 GU 的部件加载顺序，切换角色会重新核对当前装备。能力值、装备一览和装备详情按实例强化等级读取攻击、会心、属性、防御加成和斩味。匠在该等级的基础斩味上生效。队友资料和模型通过 GU 的房间装备包取得扩展装备 ID 和强化等级。双方需要安装本版 SDK 及相同的武器插件。接收端缺少对应注册装备时沿用原版资料和模型。

任务内的扩展近战武器按自身强化等级和匠初始化斩味，并通过任务装备的原版近战类别走 GU 的斩味消耗、刃鳞和收刀回复。战斗 HUD 与命中计算读取同一个当前斩味等级。[战斗斩味回放](../magnet-spike/tests/verify_magnet_spike.py)

换装对比的当前栏和候选栏分别读取对应实例的攻击、属性、会心、孔位与斩味，会心技能和匠使用该栏的配装。装备详情的匠高亮跟随该实例的斩味条末端。切换幻化显示触发重绘时，装备列表的名称、图标及详情标题沿用各自副本关联的武器实例。[装备显示回放](../magnet-spike/tests/verify_magnet_spike.py)

自己的公会卡片随 GU 刷新装备时保存扩展武器快照。装备页和封面展示读取该快照。武器使用情况把注册的武器类型依次排在 GU 原版栏目之后。所有列沿同一条基线等距排列，在原版绘图区内居中，图标和柱宽随列数缩放。左右仍切换综合、村庄、集会所和斗技大会。扩展武器的次数按类型独立记录，GU 判定使用固定装备的斗技任务仍按原版计数。猎人生活日记保留原版任务、日期与滚动列表，在对应新记录上补充扩展武器类型，每累计 100 次会在该条记录标注里程碑。

GU 刷新名片装备时，同时写入已装备的扩展武器编号和强化等级。双方安装相应模组时，收到新版名片也能在装备页和封面查看这把武器。旧版收到的名片沿用 GU 装备外观，扩展使用次数和日记保存在本机。

## 角色存档

SDK 在 GU 存档对象的更新入口 `3E6434` 读取角色加载和保存的阶段。GU 提交普通保存或预先准备好的存档缓冲区时，SDK 按该缓冲区的角色槽记录当时的风格、装备和强化等级。主存档及其备份都写入成功后，SDK 再提交这份扩展资料。

菜单的「保存并退出」、床上休息和任务结算都会同步保存扩展资料。GU 确认角色保存成功后，SDK 将风格、扩展库存、强化等级和公会卡片的扩展资料直接写入 `savedata:/mhgu-sdk-<角色槽>.json`（每个角色管理一份，例如第一个角色用 `mhgu-sdk-0.json`）：已有存档时原地调用 `OpenFile` + `SetFileSize` + `WriteFile(Flush)` 覆写，首次建档时直接 `CreateFile` 写入，回读校验后调用 `CommitSaveData` 提交到存档设备，不再创建 `.tmp`/`.bak` 临时文件（依靠 Switch SaveData 原生事务提交保证原子性，避免在空间紧张的实机存档分区触发 `0x3c02` 空间不足）。原版角色存档仍保存金钱和材料。若在 GU 保存成功后、扩展资料写入前退出，两边可能相差最后一笔交易。

读取时仍兼容旧版遗留文件：正式文件缺失或校验损坏时优先从有效的旧版 `.bak` 或 `.tmp` 恢复，并在加载或保存时自动清理残留的 `.tmp`/`.bak`。对不支持 `CommitSaveData` 的重定向/普通文件系统挂载点（返回 `MountNameNotFound` 或 `UnsupportedOperation`）视为无需额外提交继续完成保存。扩展资料写入失败后，下次在同一角色保存时会重试。Forge 日志的 `failed to save character data` 会带角色槽、失败步骤和可用的文件系统返回码。

新版从单文件读取。旧版轮换文件和交易日志留在原处，首次使用新版时从空的扩展资料开始。

JSON 版本 1 包含 `slot` 和 `data`。`weapons` 按 GU 武器编号记录风格，`equipment_sets` 记录组合的风格 ID、武器编号和指纹。`inventory.instances` 按实例 ID 记录装备定义编号与强化级别，`inventory.decorations` 按实例 ID 保存已镶嵌的装饰品，空记录省略。`inventory.equipped` 记录当前实例，`inventory.sets` 按组合槽保存实例 ID 和原版组合指纹。`guild_card` 保存装备快照、武器类型使用次数和与原版日记条目关联的扩展资料，`species_records` 保存自定义物种与变种狩猎记录，`custom_items` 和 `custom_pouch` 分别保存道具箱和随身袋中扩展道具的 `(slot, item_id, count)` 侧车记录。缺少该字段时从空白记录开始。旧的 `custom_weapons` 启用标记会被忽略。

## 风格注册与动作派发

| 风格 | GU 武器编号 | 自定义风格 ID |
| --- | --- | --- |
| 极之型大剑 | `0` | `10` |
| 极之型双剑 | `11` | `11` |
| 极之型太刀 | `7` | `12` |
| 极之型斩斧F | `8` | `13` |
| 极之型单手剑 | `1` | `14` |
| 极之型铳枪 | `9` | `15` |

通过 [SDK 风格注册表](../../crates/mhgu-sdk/src/weapon/style/registry.rs) 声明常驻 `static Style`，填入角色存档和联机共用的全局唯一编号（10–65535）、GU 武器类型、动作及回调。内容插件在 Forge 入口调用 `registry::when_ready`，在回调中使用 `registry.register(&STYLE, name, description)` 登记一次。编号冲突返回 `Conflict`，保留先注册的声明。用 `registry.selected(weapon)` 查询启用的自定义编号，沿用原版时返回 `None`。更新时将 SDK 和武器 NRO 一起替换。

风格注册服务同时提供攻击提交与格挡结果。GU 从武器动作组派发已登记的 `0x8000..0x80ff` 槽位。风格根据 GU 已接受的拔刀或切招请求选择招式，并自行定义动作、派生窗口和格挡规则。注册器负责大剑切招、狩技接续、下一击强化与格挡收尾的原生对接。切出风格时用空输入通知控制器，actor 为 0 表示旧猎人已失效。

本地任务猎人使用角色装备记录时，运行时优先派发已装备的扩展武器风格，过滤回退武器的原生命令和动作槽。GU 仍处理公共动作与狩技。扩展武器的狩技兼容校验只作用于角色装备记录。固定配装的斗技场等模式按 GU 分配的装备记录派发，由 GU 管理配发狩技。扩展武器须实现自己的武器输入与私有动作，才能在任务中出招。[扩展武器控制及狩技回放](../great-sword-extreme/tests/verify_menu.py)

## 联机同步

联机由 [multiplayer 模块](src/weapon/style/multiplayer.rs) 转接 GU 的 `netPlAction` 收发、远端风格查找、私有动作与逐帧观察派发。风格注册成功后通过 [`remote::bind_playback`](../../crates/mhgu-sdk/src/weapon/style/remote.rs) 登记一次回放描述符。注册器按当前名册和远端猎人的装备武器选择回放。每把武器负责自己的动作、附加状态值与效果清理。动作包格式沿用现有 GU 布局。运行时与武器 NRO 使用同次构建的成品。

扩展武器通过装备资料包识别实际武器类型和装备 ID。其三位可选动作状态值和存在标记放在 `mPlAttr` 的位 22–25，确保回退武器仍按原版解读位 16–19，与收刀标记的位 20–21 也互不重叠。

绑定 `remote::bind_position_state` 的扩展武器在私有动作包的位 26–31 携带动作序号。GU `200438` 的周期位置包在 `mPlAttr` 的位 8–13、16–23、24–26、27 分别携带序号、私有动作 ID、状态值和存在标记。确认收到对应动作后，注册器再派发附加动作状态。跨动作的武器状态用位 28–29 携带状态值，位 30 表示存在，位 0–3 和 14–15 携带更新序号。每次武器状态变化推进一次序号，接收端丢弃旧值和重复值。两个字段可随同一包发送，GU `1FFFF4` 继续更新位置与朝向。[位置包实现](src/weapon/style/multiplayer/position.rs)

[风格资料同步](src/weapon/profile.rs)通过 `netPlData::mAttr` 携带完整的注册编号，保留 GU 的装备风格字节和回包请求位。注册器核对接收槽位、当前装备记录和武器类型后再显示名称。替换装备资料或离开房间会清除对应记录。

扩展武器的怪物接触走 GU `1F00F8` 和 `1F51F4` 的 `netEmUniqueData`，使用 `CB120` 保留的类型 9。原生头部保存 `em_set_id` 和 `rev_count`，资料区带有 SDK 标识、风格、事件序号、区域、部位、受击形状行和骨骼局部偏移。注册器通过 GU 的接收槽验证当前队友装备，在接收者区域解析同一次生成的怪物。[怪物接触包](src/weapon/style/multiplayer/target.rs)

带冲刺收刀的风格通过 `remote::bind_sheathe` 登记冲刺动作与两种收刀片段。双方使用本版时，队友可直接从收刀包确定片段。未携带收刀标记的旧版动作包沿用接收端的动作历史。[冲刺收刀联机回放](tests/verify_sheathe_multiplayer.py)覆盖六种极之型、错过冲刺或刹停、两名队友以及收刀结束。

`art_slots` 指定狩技槽位数（0–3），装备、充能和发动由 GU 处理。扩展武器在原版「切换风格」页确认已装备风格后，进入 GU 狩技页。换装时，运行时让 GU 按当前武器清理不兼容的狩技，在风格槽位额度内保留通用狩技。狩技仍由 GU 保存。扩展武器和原版武器的风格页统一由[风格注册运行时](src/weapon/style/menu.rs)接入。`independent` 使 GU 的固定长度风格表使用索引 0，并停用勇气槽。仅替换动作资源的风格可以省略控制器。

## 资源与渲染

内容可用 `archive::bind` 登记资源命名空间、私有 ARC 和可选依赖。首次匹配请求时，通过 GU `BCAD18` 依次载入已登记的依赖及私有 ARC，并持有缓存引用。GU `B39F58` 按注册归档的目录顺序加载。其他请求沿用原生资源加载。[打包回归](../../tools/tests/verify_packed_release.py)

极之型武器使用同一个[预读入口](../../crates/mhgu-sdk/src/weapon/style/preload.rs)。GU `29B7D4` 完成任务初始化后，注册器只调用本地猎人当前风格的预读回调。男女模型共用的三组动作库和私有命中形状同步准备，供入场后的首次攻击使用。PEL、SRQR 和 HUD TEX 交给 GU 资源加载线程，原生资源标记完成后才能使用。动作库在实际播放时绑定到猎人。

内容插件可通过 [ParticleModelV1](../../crates/mhgu-sdk/src/weapon/style/particle.rs) 登记模型粒子绘制回调。SDK 在有匹配 `ModelRenderer` 时按 GU 渲染流程合批：跳过粒子链表为空的生成器（`generator + 176 == 0`），并在 GU `C06E4C`（单线程）、`96AFCC` 与 `BA62A8`（任务队列）绘制循环内对连续命中同一 `ModelRenderer` 的纯匹配 `uEffectUnit` 仅在首尾各执行一次全量状态保存与恢复（`87A7AC`/`87B778`，状态栈满时改用每上下文槽复用的堆缓冲），以及派发粒子释放回调。没有登记任何 `ModelRenderer` 时直接沿用 GU 原生入口，不产生批处理开销。同一模块还提供 `mhgu::NativeShellEffectV1`（`particle::bind_shell_effect_filter`），在 GU `282624` 决定是否生成猎人原生随身特效；未绑定或未匹配注册风格时直接走 GU 原生入口。

## 离线验证

构建注册器与武器模组后，用装有 Unicorn 的 Python 运行 `plugins/great-sword-extreme/tests/verify_style.py` 和 `verify_menu.py`。后者回放装备箱选择、角色槽隔离、GU 保存失败、单文件重载、装备组合保存和应用、概要及详情、个人与队友状态及装备资料收发。使用内存文件、渲染替身和传输替身。[交易与存档回放](../great-sword-extreme/tests/verify_trade.py)执行成品 NRO 的工房、商店和保存钩子，使用 GU 原生金额及扣材料函数验证购买、制造、强化、容量、材料扣除失败和强化等级重载。

`verify_menu.py` 也从 GU 原版「装备强化」的调用点回放装备组合检查，核对原版组合查询和出售资格，并拦截 Recomp 无法解析的函数内部跳转。见[扩展装备箱入口排查](../../docs/weapon-style-troubleshooting.md#扩展装备箱入口)。

按[开发指引](../../docs/development.md#验证范围)打包全部武器后，运行 `python3 plugins/mhgu-sdk-runtime/tests/verify_weapon_styles.py`。该入口覆盖 SDK 最后启动、猎人笔记与暂停菜单中的手册显示和返回，以及各武器的任务预读与粒子资源。手册文字随武器 NRO 更新。

## 战斗判定、规则与格挡转接

在选中并已注册控制器的风格中，同次采样的实体面键优先于触屏特殊攻击。SDK 在 GU `27EBBC` 清除冲突的队列项 79，GU `27CA28` 继续解析实体特殊攻击键和单独的触屏输入。普通风格沿用 GU 的输入优先级。[穿龙棍输入回放](../tonfa/tests/verify_port.py)

刀身判定可使用 [first_impact](../../crates/mhgu-sdk/src/weapon/style/action/melee.rs) 登记一次本地怪物接触回调，取得 GU 结算的有效肉质。运行时按猎人、左右刀身、当前动作和本次判定序号匹配，重交判定或退出动作时释放该次监听。

内容插件可通过 [StyleRulesV3](../../crates/mhgu-sdk/src/weapon/style/rules.rs) 登记格挡半角、公共动作结束条件、弹刀、镜头与状态栏技能适用性回调（覆盖 GU `4D0788`）。技能页按所查看装备的风格调用此回调，GU 复制装备到状态页时保留已登记的技能显示规则。普通任务镜头在 GU `255CC` 的手动镜头输入前读取风格的水平视角，在 `26E64` 的原生碰撞前读取构图和视野角。视野角供当前镜头投影与绘制使用，下一次 `21A90` 更新原版镜头前恢复基准。垂直震动在 `898AC0` 的视图更新中计算。注册器在 GU 近战解算后按猎人、动作槽和刀身的打击序号匹配 `Attack::DEFLECTABLE` 或 `Strike::deflectable` 标记的命中，并用 GU 的斩味修正、心眼与相关豁免完成判定。动作控制器通过 `mhgu::BladeDeflectionV1` 取得结果。

本地任务猎人的负向斩味变化可以由选中风格通过 `guard::bind_sharpness` 拦截。没有已注册且匹配的拦截回调时，继续走 GU 原生斩味和精准防御处理。

`melee::bind_strike_contact` 在 GU `17885C` 结算会心后通知本地独立武器，提供原始动作值、生成时的加成和实际会心倍率。场景接触由 `bind_world_strike_power` 从风格的接触池取得已登记的动作值。`MonsterReaction::Topple` 在命中后请求 GU `9A828` 的地面倒地反应 33，并保留死亡和异常状态优先级。GU `9D67C` 清空伤害时会同时清除待处理的倒地。定向球形判定由内容通过 `bind_strike_target` 登记并用 `submit_targeted` 显式提交，内容负责选择目标及受击行，GU 负责碰撞和伤害结算。[战斗回放](../magnet-spike/tests/verify_battle.py)

同一队友动作包再次进入当前扩展动作时，GU `2AB670` 会清除刀身的启用字段。SDK 恢复该动作已提交且仍有效的定向判定，沿用原命中编号和剩余时限。原生接触及实际换招沿用 GU 的处理。

攻击者默认沿用 GU 模板的停顿系数和原生分档。显式时长使用 GU 场景帧。风格可以登记按有效肉质返回停顿请求的回调。运行时从 GU `178030` 或 `1748A8` 取得修正后的肉质，经 `16DB68` 消费本次结果，并由原生 `29CEC4` 倒计时。两种停顿均沿用 GU `29BEF4` 的动作播放处理。[停顿接入](src/weapon/style/attack/stop.rs) · [命中回放](../magnet-spike/tests/verify_battle.py)

已注册风格的原地格挡（`Decision::InPlace`，涵盖私有动作与防御组 32 的 GP 动作）在 GU `2F2BA0` 查询窗口、朝向和可防性，在 GU `2F0670` 直接清零伤害、授予无敌帧与体格防推挤计时（`actor + 5292`，供 GU `281920` / `17C9D0` 跳过怪物模型推挤）并回调 `on_block` 一次，跳过 GU 原生防御硬直（`32:3/4/5`）、耐力与斩味消耗，后续反击或继续原招由武器控制器按其动作表派发。本地独立风格处于私有动作时，`2AB670` 只接受本次精准格挡结算或已确认的私有防御姿势结算回调内发出的 GU 防御受击槽 `32:3/4/5/8` 请求。普通举盾的受击和无注册的情况仍走 GU。[格挡转接](src/weapon/style/guard.rs)

私有防御姿势可通过 `guard::bind_in_place` 注册。风格在当前动作返回适用的格挡半角，并在确认格挡后依据 GU 的来袭角、有效防御威力和伤害选择受击动作与削血。运行时保留 GU 攻击排除和防御强化资格处理。未注册姿势或当前姿势未生效时，继续查询已有的风格防御和 GU 原生处理。

## 独立物种与变种

运行时通过 `mhgu::Species`（`SPC7`）接收独立大型怪物物种及自定义变种声明（`base_id` `1..=255`、`sub_id` `0..=15`，严禁覆盖原版 137 个基础种与原生变种或占用小型怪位 `0x1000`）。`MonsterBase::Native(template)` 复用指定原生物种的构造器与虚表并转发其 CRO 模块状态，`MonsterBase::CommonLarge` 使用公共 `uFestaEnemy` 的原生分配器、构造器和销毁流程；GU 1.4 的大型怪物表引用 61 种原生类型。`ResourceSource::Native { base, overrides }` 从原版 51 槽资源行继承未覆盖的槽位，仅把 `overrides` 槽路由至自定义资源缓存查找；当无资源覆盖且名称、HR 点数均继承时直接复用原版行，不消耗 `137–254` 的自定义行槽位。`55BC4C`/`55BAC0` 按当前语言字节（`sScene + 165`）返回九语言本地化名称或回落到原版模板行；`ACB1C` 缺省参数表按原生模板行或行 0 安全回退。离线回放见[物种与变种注册回放](tests/verify_species_variants.py)。

GU 的物种图标查询 `560CA4` 和任务 EXT 图标查询 `3A3178` 都通向 `56EF50`。首次登记独立 TEX 后，运行时在这两条路径绑定整张贴图，柜台详情的 `613318` 按原始任务字节区分已登记图标与原版狞猛化标记。换回原版行时，`546F84` 恢复该控件的图集和裁切区域。[任务图标回放](../em108-howling-zinogre/tests/verify_quest_icon.py)

`4EBFC` 按打包物种 ID 选择已登记的类型描述符（DTI 类名为 `uEmXXX_YY`，与原生 `0x15339C` 合成的 `enemy\emXXX_YY` 路径一致），GU 随后调用构造函数并挂入场景。普通物种使用原始 DTI。声明了 `on_create` 时，`6FB14` 写完出场参数后执行回调。新增物种或变种的行为文件位于 `nativeNX/enemy/emNNN_YY/main.em` 或 `main.emc`。

物种服务 `SPC7` 支持按物种/变种配置或继承 `alerts_hunters`、`icon`、`name` 与 `hunter_rank_points`。`6B3FC` 按声明返回猎人警戒位或继承原版模板查表，未注册物种沿用原生路径。猎人侧的 `66F5C` 和背向威胁查询 `671AC` 按 GU 规则读取怪物的接战阶段、猎人识别位及所在区域。使用该接口的内容插件需要配套构建的运行时。

狩猎时在 GU 原生任务记录写入处（`3A75FC`）把新增物种的大小、讨伐和捕获数写入独立行，再返回原版目标判定和通知流程。结算时按物种 ID 合并到当前角色的 `species_records` 存档字段。已有存档缺少该字段时按空表读取。任务柜台的解锁查询（`3D7E90`）由[任务解锁服务](src/quest.rs)统一托管，按内容插件登记的 `UnlockCallback` 决定沿用原版、映射到模板任务或强制锁定，无注册或返回 `Native` 时保持 GU 原生行为。SDK 单独加载、内容先后加载、原生任务读取、独立实例及角色存档的回放见[极吼测试说明](../em108-howling-zinogre/README.md)。

怪物图鉴服务 `MNT1` 在首次登记有效条目时接入 GU 的怪物列表。打开列表时在已解锁的原版条目后追加当前角色可见的物种，详情沿用原版的资料、生态和狩猎提示页。名称和图标来自物种登记，讨伐、捕获与体型来自该角色已有的狩猎记录。扩展体型以相对标准个体的百分比显示。图鉴解锁无需额外存档字段。[图鉴回放](../em108-howling-zinogre/tests/verify_notes.py)

## 怪物异常服务

`mhgu::MonsterAilments`（`MAI1`）按完整物种编号分派。`9D8B4` 在同帧合并前处理单击，`755B4` 在 GU 装入普通或陷阱内反应计时后通知已登记的物种。运行时对未登记物种保留 GU 的命中、难度、计时及捕获判定。接口见 [mhgu-sdk](../../crates/mhgu-sdk/README.md#怪物异常与受制反应)。

## 怪物行为服务

怪物插件可按物种登记 `monster::hit::register_damage_queued` 和 `register_attack_rate_bonus`。前者在 GU `9D6F8` 成功提交伤害后逐笔派发，后者在 `C0528` 写入原生攻击系数后叠加有限数值。`register_damage_credit` 在 GU `9DD40` 提交正值仇恨后提供原生猎人槽，其他来源使用 `u8::MAX`。硬直阈值事件内可读取 `MonsterContext::damage_reaction_yaw` 取得 GU 保存的受击反应角。每个回调入口按需挂接，其他物种维持 GU 原生流程。[霸种成品回放](../em110-supremacy-doragyurosu/tests/verify_port.py)

`MonsterContext::motion_ended` 查询 GU 动作完成状态，`restart_motion_sequence` 将当前动作回调的片段游标归零。拥有怪物模拟权的回调可调用 `extend_enrage`，给 GU 已进入活跃态的怒计时设置下限。原生动作和怒状态的转换继续由 GU 处理。

GU 在 826B4 初始化怪物时调用 7109C 获取原生表。SDK 在本机控制的实例上依次查找 `nativeNX/enemy/<类名去掉 u 后转小写>/main.em`、`main.emc`。加载器读取 EM 文件头的 `version 1;`，核对 `species N;` 与当前怪物种类，再使用编译出的 GU 命令表。独立 EMC 直接读取。原有表的槽位必须全部覆盖。无匹配资源或首次加载失败时沿用原版。已有资源更新失败时，新实例可继续使用同种类且覆盖原始槽位的上次有效版本。已绑定的实例保留脚本及宏续行指针直到析构，下一实例初始化时读取更新。[三层格式与导出](../../crates/mhgu-monster-dsl/README.md#原版怪物的无损导出与装回)

EM 与 EMC 的动作请求均交给 GU 派发。GU 调用怪物类的虚表槽 127，直到返回的动作编号稳定。

使用带 Unicorn 的 Python 运行 `python3 plugins/mhgu-sdk-runtime/tests/verify_monster_emc.py --profile monster-export/emc/enemy/em001_00/em001_00_cmdtbl.emc`，核对首条脚本、各表槽、通过 `run state.follow_target;` 调用带别名的状态并嵌套执行命名函数后回到原状态的下一条语句、自动分配的函数调用固定槽位函数并经 `return;` 返回、计数循环回跳及循环内写入的 `script.local_value` 在循环后的比较、实例脚本变量与状态参数的写入和比较、下一站与最终目的区不同的路线、按种类和主目标查询计数的分支、40%、40.5% 和 41% 血量下的原生阈值分支、种类 1 的查询与变体，以及两个思考状态至动作选择的轨迹、原版资源及替换表下的槽 127 动作改写和源码无效时的资源回退。

[怪物模块](src/monster.rs)发布 `mhgu::MonsterBehaviorV1` 与 `mhgu::MonsterHunterHit` 服务，并挂接 GU 怪物动作派发入口 `76154`、有效模拟帧入口 `ADB3C`、部位阈值重置入口 `99DB8`、析构入口 `C9D98`，以及按物种注册的猎人命中确认入口 `178B00`。在未登记任何行为规则、程序、钩子或引擎中间件、或目标怪物不匹配已登记的 `MonsterSelector` 时，所有钩子直接走 GU 原生路径。登记时对 `BehaviorProfile` 按 `trigger.group` 建桶索引、对 `BehaviorProgram` 按 `(TriggerKind, ActionId)` 建索引，并支持 `upsert_*` 热替换重建索引与 `unregister_*` 卸载。对于本机控制的怪物（`locally_owned`），`76154` 入口依次执行 `EngineMiddleware::before_evaluate`、匹配的 `BehaviorProfile` 组索引规则或 `BehaviorProgram`（`ActionRequest` / `AfterAction`，由 SDK 字节码解释器执行，支持第三方注册的 `Condition::Custom` 谓词与 `RuleOutcome::Custom` 效应器）、`BehaviorHooks::on_action_request` 及 `EngineMiddleware::after_evaluate`；未注册的自定义谓词或效应器安全回退至原生。`AD7B4` 通过状态检查后，每个有效模拟帧调用一次 `ADB3C`。该入口按实例追踪首次出生与换区事件，并驱动 `on_think`、按 `EMC` 状态槽（`actor+29437`）匹配 `state N` 的 `Think` 字节码入口与 `on_action_tick`；`82F80` 入口为已登记 `EmcOverlay` 的怪物克隆并覆写 `rEnemyCmd` 表指针（`actor+29428`），并在原生 `EMC` 解释循环中无缝分派 `0xA8`（`PredicateId` 条件块）与 `0xA9`（`EffectId` 效应指令）扩展字节码；`C9D98` 负责清理已销毁实例的跟踪与绑定记录。

独立风格可在注册后调用 `guard::own_private_guard_entry(style_id)`。本地猎人执行该风格登记的私有动作时，SDK 从 GU 命令表移除普通防御行，同时拦截控制器以外的防御切招。控制器仍可依招式派生回盾。防御受击槽按原有格挡结算授权。

物种显式提交的世界攻击与独立绑骨攻击在 GU 碰撞遍历前登记。绑骨接触体使用原生 HTS 展开入口 `1696FC`，切换动作保留其命中序号。常规攻击优先使用原生形状槽，超出 64 槽的独立攻击组在对应猎人结算时临时展开并恢复。失去模拟所有权、离区、死亡或销毁时撤销该个体的判定。[世界攻击接口](../../crates/mhgu-sdk/src/monster/world.rs)

物种首次登记 HDE 传播方向时启用 `16DA88` 转接。运行时按接触地址、拥有者和命中序号匹配方向，猎人相对方向使用 `16BB38` 当前处理的猎人。未匹配时回到 GU 原生方向计算。[攻击方向接口](../../crates/mhgu-sdk/src/monster/direction.rs)

HDE 世界攻击通过 `sustain_world_attack_swept` 启用单球体扫掠。每次移动产生一段胶囊。累计多段时，各段按飞行顺序进入 GU 碰撞列表，共享拥有者、来袭方向与命中序号。每段占一个形状槽，超出 64 槽时沿用猎人临时展开。运行时在 `16B15C` 结束后撤销该轮各段。[HDE 世界攻击接口](../../crates/mhgu-sdk/src/monster/world.rs)

HDS 世界攻击的扫掠扩展在 `16B15C` 扫描前提交普通世界空间胶囊，扫描后按现有世界攻击句柄记录接触字节。只有实际提交并指定怪物接收反应的接触体才启用并命中 `172BF0` 转接。猎人受击、其他接触体和未启用扩展的扫描沿用 GU 路径。[HDS 扫掠接口](../../crates/mhgu-sdk/src/monster/world/sweep.rs)
