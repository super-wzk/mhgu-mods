# 开发指引

## 仓库入口

| 位置 | 职责 |
| --- | --- |
| [crates/mhgu-sdk](../crates/mhgu-sdk/README.md) | GU 1.4 引擎绑定，包括原生输入和转向、动作、碰撞、资源与注册接口。 |
| [crates/mhfz-sdk](../crates/mhfz-sdk/README.md) | 极型武器共用的 Frontier 动作程序、动作库预加载、技能帧数补正、弹刀、镜头预设及表现时序。 |
| [plugins/mhgu-sdk-runtime](../plugins/mhgu-sdk-runtime/README.md) | 构建共享 Forge 插件 `mhgu-sdk.nro`，提供武器风格注册和角色存档服务，管理 GU 共用钩子和持久化。 |
| [极之型大剑](../plugins/great-sword-extreme/README.md)、[极之型双剑](../plugins/dual-blades-extreme/README.md)、[极之型太刀](../plugins/long-sword-extreme/README.md)、[极之型斩斧F](../plugins/switch-axe-extreme/README.md)、[极之型单手剑](../plugins/sword-shield-extreme/README.md)、[极之型铳枪](../plugins/gunlance-extreme/README.md) | 各武器的动作编号、派生优先级、精准防御规则、槽、专属狩技及表现资源。 |
| [极之型磁斩锤](../plugins/magnet-spike/README.md) | MHF-Z 磁斩锤完整移植（近战/磁力双形态、磁界接近/脱离、磁缚、防御/反击），以及独立装备、模型、购买、制造与存档。 |
| [极之型穿龙棍](../plugins/tonfa/README.md) | 双手分立模型、伸缩棍、地面和空中派生，以及独立装备回放。 |
| [tools/mhfz2mhgu](../tools/mhfz2mhgu/README.md) | 宿主资源转换 CLI。`mhf-resource` 读 FZ 格式，`mhgu-resource` 读写 GU 格式，`src/hunter.rs` 等负责具体移植映射。 |
| [tools/mhfz-monster-port](../tools/mhfz-monster-port/README.md) · [tools/mhfz-stage-port](../tools/mhfz-stage-port/README.md) | 怪物移植工具与边境场地移植工具（古迹 `m70`）；自定义任务统一通过 `nativeNX/table/quest/**/*.json` 由 `mhgu-sdk.nro` 自动扫描注册。 |
| [tools/frontier_package.py](../tools/frontier_package.py) | 各插件 `package.py` 共用的 Forge 构建、ARC 解包与原子重建 `dist/` 辅助模块。 |
| [边境地图插件](../plugins/frontier-maps/README.md) | 共用地图注册 NRO 和资源打包入口，当前收录古迹 `m70`。 |
| [tools/package_release.py](../tools/package_release.py) | 将 SDK、武器、怪物和地图模组组装到 `dist/mods`。 |

各武器当前的派生、槽、技能、特效和联机实现可在[极之型武器实现与回归](weapon-style-implementation.md)按功能查阅。

## SDK 职责边界

`mhgu-sdk` 和 `mhgu-sdk.nro` 只负责 GU 原生绑定与通用扩展机制，依赖方向固定为「内容插件 / `mhfz-sdk` → `mhgu-sdk`」：

1. **独立构建与加载**：`mhgu-sdk` 与运行时不引用 `mhfz-sdk`、特定武器规则、非 GU 动作表或内容资源路径。
2. **默认原生行为**：共享入口在未注册回调、未配置规则或未匹配对象时走 GU 原生路径，内容规则通过显式注册或提交参数启用。
3. **资源随内容发行**：资源命名空间、ARC 依赖和特效渲染器由内容插件在 Forge 初始化时登记，SDK 不附带内容资源。
4. **双路径验证**：修改共享接口后，同时核对原生默认路径与内容注册路径，确保单独加载 SDK 或调整插件加载顺序时行为稳定。

怪物移植的通用资源和原表由 `mhfz-monster-port` 解析。任务的源等级和 GU 基础体力放在 `port.toml` 的 `[quest]`。转换器从 EMD、SDT 和 Vita 描述符生成战斗资源及动作参数，按 EMD 物种行转换推挤档位与猎人识别时长。需要独立追踪目标的插件从加载后的 DTB 读取时长，自行判断刷新和离区条件。物种构建入口用 `Extensions::combat` 选择原生回调实际使用的攻击行、壳体寿命、肉质组及 GU 同区优先级。旧式壳体由插件提供描述符和形状目录，通用转换器解析表行。详见[战斗资源](../tools/mhfz-monster-port/README.md#战斗资源)。

[剥取与主报酬](../tools/mhfz-monster-port/README.md#断尾与剥取)由怪物插件配置。`gathering.json` 控制本体与尾部的次数、数量和权重。转换器只从源剥取点提取骨骼、半径和偏移。`quest.json` 的 `main_rewards` 可由单个任务覆盖。两个插件通过 [frontier_monster.py](../tools/frontier_monster.py) 统一打包，使用 Python 3.11 以上版本。仅当引用自定义素材时，才需要在 `materials.json` 定义对应物品及多语言文本。构建后核对任务 ARC 的主报酬、怪物 ARC 内的 DTP 和五个 PSB，检查打包后的物品清单能否由 SDK 注册。

怪物身体的 FMOD 材质、纹理、混合状态和 Vita 显隐表由转换器读取，物种构建入口通过 `Extensions::appearance` 提供原生回调的选表顺序、条件和换肤逻辑。部位外观按实际触发字段更新，破坏登记、硬直次数和断尾位分别核对。参考[身体材质与显隐](../tools/mhfz-monster-port/README.md#身体材质与显隐)。修改绘制分组后须同时重建怪物 ARC 和 NRO。

[怪物动作转换](../tools/mhfz-monster-port/README.md#动作通道与空槽)按 MOT 目录和 FSKL 标签自动合并通道。尾部未绑定的轨道只参与时长计算。原始目录全空时可单独导出模型。遇到缺少骨架标签或轨道不足的片段，先核对构建诊断中的源槽号和骨架，再检查行为脚本及插件原生回调是否会请求该片段。脚本引用空槽时构建失败。待机补齐的通道不额外触发音效。

行为脚本由物种构建入口通过 `Extensions::behavior` 选表和组装主状态。通用转换器读取 EMD 与 Vita 目录，解析距离、权重、条件及动作请求，提供原生动作跟踪并编码 EMC。物种原生回调的语义、开场及运行时续接归插件。跟踪未完成时，须逐请求核对已捕获的片段与停止原因。独立 CLI 可在不执行物种回调的情况下导出资源。见[转换选招和动作请求](../tools/mhfz-monster-port/README.md#转换选招和动作请求)。

PAC 发射器的延迟、位移、UV 和固定循环子轨随资源自动转换。物种原生回调的分支、挂点选择和直接绘制由对应插件实现。需要随动时，插件在 `Extensions::prepare_particles` 中用原版壳体表绑定已识别的子轨，运行时负责创建、移动和回收。插件需要烘焙模型粒子时，构建程序可调用转换库读取原表并向该怪物的 PEL 追加绘制层。

[怪物音效](../tools/mhfz-monster-port/README.md#怪物音效)从 EMD、SNP、共用请求表和动作音轨自动转换。物种插件仅在原版加载器另选变种音库或动作音轨时指定对应分支，依赖战斗状态的请求替换由插件在事件到帧时执行。

## 文档同步

1. **修改前**：阅读本页与受影响的插件 README；涉及玩家操作时同步查看对应的 `src/manual.txt`。
2. **修改时**：键位、派生与槽规则记在武器 README，玩家操作同步到 `src/manual.txt`；共用接入规则记在[移植流程](weapon-style-porting.md)，跨武器行为记在[实现与回归](weapon-style-implementation.md)，典型故障与关键地址记在[常见故障与排查](weapon-style-troubleshooting.md)。
3. **交付前**：检查受影响文档中的命令参数、链接与旧描述是否失效，并用打包后的 NRO 运行[共用武器验收](../plugins/mhgu-sdk-runtime/tests/verify_weapon_styles.py)核对手册格式。

> 游戏内武器手册沿用 GU 的操作表和简短提示，招式名以 MHF-Z 简体中文译名为准；帧数、结算细节与排查说明留在 README 与 `docs/`。

## 本地输入和构建

准备 Rust、插件目录声明的 nightly 和 `rust-src`、`cargo forge` 以及 Python 3。Forge 插件使用 ARM32 小端自定义目标。直接执行 `cargo forge build` 时从插件目录启动，让 Cargo 发现该目录的 `.cargo/config.toml`。

| 输入 | 用途 |
| --- | --- |
| `MHFZ_DAT` | Frontier 的 `dat` 目录。转换器读取其中的猎人模型、动作、动作表、判定、音效和粒子资源。 |
| `MHGU_ROMFS` | 包含 `nativeNX` 的 GU RomFS 根目录。武器打包脚本统一通过第二个位置参数接收此路径。部分离线回放从环境变量读取 GU 武器 ARC。 |
| `mhfz/eboot.bin.elf`、`mhgu/main.elf` | 对应版本的本地 ELF。部分离线脚本使用这两个仓库相对位置。 |
| `mhfz/out/`、`mhgu/out/` | 可选的本地反编译导出。优先用 `function_list.txt` 和 `decompiled.c` 定位函数，再用资源表和调用者核对解释。 |

首次构建或修改资源后，从仓库根目录打包。只运行所需的武器打包命令即可。

```sh
export MHGU_ROMFS="${MHGU_ROMFS:?请指定包含 nativeNX 的 GU RomFS 根目录}"
: "${MHFZ_DAT:?请指定 Frontier 的 dat 目录}"
python3 plugins/mhgu-sdk-runtime/package.py
python3 plugins/great-sword-extreme/package.py "$MHFZ_DAT" "$MHGU_ROMFS"
python3 plugins/dual-blades-extreme/package.py "$MHFZ_DAT" "$MHGU_ROMFS"
python3 plugins/long-sword-extreme/package.py "$MHFZ_DAT" "$MHGU_ROMFS"
python3 plugins/switch-axe-extreme/package.py "$MHFZ_DAT" "$MHGU_ROMFS"
python3 plugins/sword-shield-extreme/package.py "$MHFZ_DAT" "$MHGU_ROMFS"
python3 plugins/gunlance-extreme/package.py "$MHFZ_DAT" "$MHGU_ROMFS"
python3 tools/package_release.py
```

铳枪打包还从本地 `mhfz/eboot.bin.elf` 读取边境炮击的判定形状与持续帧。武器打包脚本先把源数据转换到插件的 `target/assets/`，再构建 NRO 并组装 `dist/<插件名>/romfs/nativeNX`。动作程序和部分事件表由 `include_bytes!` 编入 NRO，LMT、命中、粒子、音效和贴图先以开发散文件生成，供单武器回放读取。每种武器的男女模型共用 `0.lmt`、`2.lmt`、`4.lmt` 三个动作库。

`tools/package_release.py` 从各插件开发目录组装发布版 `dist/mods`。`0-mhgu-sdk/` 提供 `mhgu-sdk.nro`；`1-frontier-weapons/` 统一收录共用贴图与音频去重后的 `arc/frontier/common.arc`，以及六把基础极之型武器的独立 NRO 和 `arc/frontier/<武器>.arc`。武器插件为各自路径登记私有 ARC 和共用 ARC 的依赖。基础整合包共 2 个模组目录、14 个文件；加选磁斩锤和穿龙棍时均收入 `1-frontier-weapons/`（各自携带 NRO、武器 ARC、图标 TEX 与 `table/equipment/weapon/wXX/*.json` 清单），合计 8 种武器、22 个文件。打包器按内容去重共用贴图和音频样本，并重写 MRL 和 SBKR 引用。

已有匹配的资源且本次仅改 Rust 时，可以增量构建。离线脚本通常读取 `dist` 中的 NRO，需同步本次产物再运行。以下以双剑为例。

```sh
(cd plugins/dual-blades-extreme && cargo forge build --release) &&
  cp plugins/dual-blades-extreme/dual_blades_extreme.nro \
     plugins/dual-blades-extreme/dist/dual-blades-extreme/romfs/nativeNX/plugins/
```

共用 SDK 改动后重建运行时及受影响的内容插件，再运行 `tools/package_release.py` 组装发布版。转换器、源数据或资源格式发生变化时，重新运行相关打包脚本，让 NRO 内的事件表与外部资源一起更新。整理代码后也可对比重建前后的非 NRO 文件清单和哈希，确认生成资源一致。

## 调查原生入口

已有导出时可用 `rg -n 'func-address: 0x2b72d4' mhgu/out/decompiled.c` 定位攻击构造器，再跟到调用者、虚表或数据资源。记录游戏版本、函数相对地址、输入与返回语义。反编译推断不确定时才核对该入口的指令。带浮点数的原生调用还要确认参数走通用寄存器还是 VFP 寄存器，优先复用 SDK 现有的桥接函数。

运行时在所属游戏线程使用活对象及借用指针。注册描述符和提供给引擎长期读取的表使用常驻存储。共享派发入口可能收到集会所猎人，读取任务专用字段前通过 `hunter::is_quest` 确认类型。切换动作、场景或角色时，按实际生命周期清理插件状态，确认旧对象仍有效后再访问它。

新增 SDK 接口优先接收值类型或经 SDK 验证的借用句柄，并在 SDK 内完成原生指针读写与调用。碰撞展开等时机敏感的接口可接收模组返回的形状参数，由 SDK 在原生回调内校验并提交。直接挂接原生回调时，原始地址到借用句柄的转换仍须确认对象、线程和生命周期。

运行时通过版本化函数表向内容 NRO 提供服务。模组在 Cargo 中依赖 `crates/mhgu-sdk`，可在各自的 Forge 入口用 `weapon::style::registry::when_ready` 登记风格初始化函数，自定义武器用 `weapon::registry::when_ready`，装备特效模板用 `equipment_effect::when_ready`，装备战斗/数值词条用 `equipment_trait::when_ready`。未发布的内部服务在同一开发周期沿用固定标识。已发布接口出现不兼容的函数签名或布局变更时，再为新接口分配一个版本。修改共用接口后，一起重建并安装运行时和使用该接口的插件。

## 安装和确认

启用 Forge 后，把打包输出的 `0-mhgu-sdk/` 和 `1-frontier-weapons/` 装入 MHGURecomp 的模组目录，保留完整的 `romfs/nativeNX` 层级。使用开发散文件版时，可以使用 `plugins/mhgu-sdk-runtime/dist/mhgu-sdk/`。同一游戏只需一份 SDK，武器可在 SDK 前后加载。升级时移除旧的 `style-registry` 及旧版分拆武器目录，保留原有存档。共用钩子或资源布局变化时，整目录更新 `0-mhgu-sdk/` 和 `1-frontier-weapons/`，保证 NRO、`common.arc` 和武器 ARC 来自同一包。仅修改代码且资源匹配时可以只更新对应的 NRO。

完整极之型合包包含 `0-mhgu-sdk/` 和 `1-frontier-weapons/` 两个模组目录。验证磁斩锤时，先用 `python3 plugins/magnet-spike/package.py "$MHFZ_DAT" "$MHGU_ROMFS"` 构建，再用 `python3 tools/package_release.py --include-magnet-spike` 将磁斩锤 NRO、模型 ARC、专用图标 TEX 及 `table/equipment/weapon/w16/magnet_spike.json` 一并打入 `1-frontier-weapons/`（合计 18 个文件）。打包回归 `tools/tests/verify_packed_release.py` 同样传入 `--include-magnet-spike`。归档前核对每个目录的 NRO 和配套资源。需要生成压缩归档时可追加 `--7z [路径]`，未指定路径时默认输出到 `dist/mhgu边境-YYYYMMDDHHMM.7z`。

穿龙棍构建后可在组装和打包回归命令上追加 `--include-tonfa`，同样收入 `1-frontier-weapons/`，可与 `--include-magnet-spike` 同时使用。两个扩展都打包时共有 22 个文件。

按[极吼构建说明](../plugins/em108-howling-zinogre/README.md#构建与使用)生成极吼和边境地图两个模组。整合包使用 `--include-howling-zinogre` 时，将怪物和三个任务收入 `2-frontier-monsters/`。需要随包提供古迹时，另加 `--include-frontier-maps` 将地图包收入 `3-frontier-maps/`。打包回归使用相同开关。追加 `--7z` 可将 `dist/mods` 下的各个模组目录归档为 `.7z`。

按[霸种冥雷龙构建说明](../plugins/em110-supremacy-doragyurosu/README.md#构建与使用)生成模组后，在组装和 `tools/tests/verify_packed_release.py` 上追加 `--include-supremacy-doragyurosu`。敌人 ARC、NRO、EMC、任务图标、素材清单和集会所下位 ★3、上位 ★7、G★4 任务收入 `2-frontier-monsters/`。开关可与 `--include-howling-zinogre` 共用。

### 边境内容编号约定（地图、任务、素材与装备）

- **移植地图（`MapId`）**：统一分配在 **`m70`–`m89`**。边境地图插件注册各张地图的基础编号，引用该地图的任务填写 `required_map`。例如古迹填写 `70`，夜晚只在任务数据中编码为 `170`。
- **边境任务 ID**：统一使用 **`11xxxxxx`**（`11_000_000..=11_999_999`；如极吼集会所下位 ★3 `11000001`、上位 ★7 `11000002`、G★4 `11000003`）。
  - 千万以上自定义任务 ID（`>= 10_000_000`）**不再依赖十进制位号段区分**，而是通过约定目录 `nativeNX/table/quest/**/*.json` 清单显式声明 `category`（`village`/`hub`/`arena`/`training`/`special_permit`）、`star`、`prowler`、`group`、`unlock`（`always`/`mirror`/`locked`）与 `required_species`（单个物种 ID 或物种 ID 数组），由 `mhgu-sdk-runtime` 统一路由分类、柜台星级与本地 RomFS 加载。
  - 千万以下任务 ID（`< 10_000_000`）纳入原版保护：`mhgu-sdk-runtime` 拒绝在清单或 C ABI 中注册 `< 10_000_000` 的任务分组，且 `quest_open` 解锁钩子对 `< 10_000_000` 始终原版透传。
- **边境素材 / 道具 ID** 使用 `20000..=39999`。已有边境素材保留按 `20000 + fz_item_id` 分配的编号，显式写入 `materials.json`，通过 `nativeNX/table/item/**/*.json` 注册并由 SDK 侧车持久化。剥取和报酬直接引用最终 ID。普通雷狼龙等 GU 既有素材直接使用原生编号 `1..=2990`。
- **边境武器 ID**：
  - **原生 14 种武器（`w00`–`w14`，不含 `w05`）**：统一使用 **`200..=255`**（受 `rWeaponXXLevelData.mNo` 的 `u8` 上限限制，避开原版 `0..=136` 与常规第三方 `140..=199`）。
  - **扩展武器（`w16` 磁斩锤、`w17` 穿龙棍）**：沿用 **`(weapon << 8) | seq`**（`w16`: `4097..=4351`、`w17`: `4353..=4607`）。
- **边境防具系列 ID**：统一使用 **`10000..=19999`**，按 **`10000 + fz_armor_id`** 一对一映射 MHF-Z 原版防具系列 ID（避开 GU 原版 `0..=1286` 与常规第三方 `1287..=9999`；原生武器与防具携带自定义资源时省略或填 `null` `model_id` 由运行时自动分配）。

```sh
python3 tools/package_release.py --include-magnet-spike --include-tonfa --include-howling-zinogre --include-frontier-maps --7z
python3 tools/tests/verify_packed_release.py --include-magnet-spike --include-tonfa --include-howling-zinogre --include-frontier-maps
```

逐招核对穿龙棍时，运行 `python3 plugins/tonfa/tests/verify_program.py "$MHFZ_DECODED_DAT"`，参数为解码后的 `mhfdat.bin` 文件。该回放在宿主机运行武器使用的 Rust 动作解释器，将片段结束、派生受理与执行、事件和长短棍条件逐项对照 Vita 原函数。成品动作入口和跨循环的实际位移分别看 `verify_port.py` 和 `verify_sockets.py`。

重启游戏后，在原版装备箱按当前武器选风格。风格和装备组合随 GU 角色存档写入 [每个角色的 SDK JSON](../plugins/mhgu-sdk-runtime/README.md#角色存档)。升级后可在装备箱重新选择并保存游戏。查错误时依次确认 **安装包的 NRO 和资源、Forge 初始化和钩子日志、装备箱选择、任务内执行路径**。看到模组被列出或 NRO 被加载，只能确认到了加载阶段。

## 验证范围

| 修改内容 | 优先检查 |
| --- | --- |
| 约定目录装备清单与原生装备表 | [约定目录装备回放](../plugins/mhgu-sdk-runtime/tests/verify_equipment_registry.py)核对零注册时原生直通、`weapon/`·`armor/`·`amulet/` 目录载体隔离、单文件单类别隔离（禁止在同一清单混写武器、防具与护石）与统一完整字段名（拒绝旧别名与 `deny_unknown_fields` 未知键）、武器类型仅由清单顶层 `"weapon"` 字段决定（拒绝 `weapon/` 顶层数组 `[...]`、缺省顶层 `"weapon"` 及 `equipments[]`/`derivations[]` 单条 `"weapon"`；不依目录名推断，`weapon/w00/` 下顶层声明 `"weapon": 18` 可正常注册）、**强制显式稳定 `id` 及原版武器类型/装备编号双重保护**（拒绝省略/`null`/`0` `id`、`0..=15` 原版武器类型与超限索引、全武器统一拒绝旧版 `purchase_price`/`sale_price`/`recipe.zenny` 与无效 `price`/`price_change_level`/`limit_level`、扩展武器 `id` `0..=255`、原生武器各武器种 `0..native_weapon_count(kind)`、防具 `0..=1286`、护石 `0..=10` 及其 `NWP1`/`ARM1`/`AML1`/`WPN8`/`WTR3`（含移除的 `SALE`）C ABI 保护）、**只追加不覆盖原版**（拒绝显式 `w14 < 150` / 其余武器 `< 200` / 防具 `< 800` 模型与 PWL 覆盖、带自定义资源时显式 `model_id: 0`，跳过碰撞索引及原版已有武器的派生修补）、省略或填 `null` 的自定义资源运行时 `model_id` 自动分配、防具数字 `part`（`0..=4`）扁平声明、同 `id` 跨文件合并与 `levels[]` 自动推导 `rArmorSeriesData`/`rArmorBuildData`（`0x12875C` + 原生 `0xDA2F8`/`0xDA244`/`0xCF4F0` 验证）、`nativeNX/table/equipment/` 多 JSON 清单扫描（内联/顶层/子武器反向 `derived_from` 延迟挂接，含乱序清单与代码晚注册父武器）、原生武器/防具/护石表与 `sub_13DDB0`/`sub_13DAC4`、九语言 GMD 查询、模型与 ARC 前缀解析，以及 `WOFT` 副手模板动态绑定。[武器派生回放](../plugins/mhgu-sdk-runtime/tests/verify_weapon_derivation.py)核对非 `wXX` 目录下扩展武器正向与反向 `derived_from` 派生的等级锁定提示、目标预览/对比、超槽珠子返还道具箱、实例原地转换、存档重载及纯派生满级武器分支。 |
| 装备特效模板、预设与内建模板 | [装备特效回放](../plugins/mhgu-sdk-runtime/tests/verify_equipment_effects.py)核对零绑定与纯预设清单不安装惰性特效钩子、仅新增装备与 `srqr_no >= 200` 及 `"mhgu:"` 命名空间保留保护、全部 5 个内建模板（`mhgu:draw_group`、`mhgu:material_anim`、`mhgu:bone_gimmick`、`mhgu:sound_bank`、`mhgu:particle`）与粒子提前释放回收、防具系列/部位/幻化外观解析、第三方 `EEF1` 模板的 9 种 `ParamType`、跨清单嵌套预设链（含显式 `null` 清空复原默认值）、自定义 `bind_state_provider` 与参数校验错误码。扩展武器独立音库预设切换亦由[磁斩锤战斗与音效回放](../plugins/magnet-spike/tests/verify_battle.py)覆盖。 |
| 装备战斗/数值词条与内建词条 | [装备词条回放](../plugins/mhgu-sdk-runtime/tests/verify_equipment_traits.py)核对 `ETR1` 发布及无词条/仅 `trait_presets` 时零惰性钩子直通（兼由[约定目录装备回放](../plugins/mhgu-sdk-runtime/tests/verify_equipment_registry.py)校验零注册）、只追加与 `"mhgu:"` 保护（含禁止狂龙词条绑防具）、全部 5 个可调参内建 `mhgu:*` 词条（`mhgu:bladescale`、`mhgu:evade_reload`、`mhgu:chaotic_affinity`、`mhgu:deviant_gauge`、`mhgu:enhanced_close_coating`）的默认与调参行为、防具按 `record + 6` 实际装备绑定且隔离 `record + 8` 幻化外观、多词条叠加不重复结算、第三方 `ETR1` 插件模板的跨清单预设链、`on_evade`/`on_art_gauge`/`on_crit_roll`/`on_stats` 与数值染色校验，以及 [运行时示例清单与插件模板](../plugins/mhgu-sdk-runtime/examples/README.md) 的宿主机解析与 ARM32 实机加载验收。 |
| 自定义地图注册与场景资源 | [地图注册回放](../plugins/mhgu-sdk-runtime/tests/verify_stage.py)核对古迹独立加载、未注册时的原版透传、场地资源路径与夜晚回退白天。[极吼成品回放](../plugins/em108-howling-zinogre/tests/verify_identity.py)核对古迹的碰撞、营地交互、渲染资源和小地图，验证缺图时锁定、拒绝接取及参团，并检查地图登记后的原有解锁条件。 |
| 霸种冥雷龙与独立讨伐任务 | [霸种成品回放](../plugins/em110-supremacy-doragyurosu/tests/verify_port.py)覆盖任务目标和报酬、觉醒和压制蓄积、雷球、地走雷、飞行与坠落、断尾和剥取分布、讨伐结算及本体剥取。 |
| 怪物世界攻击的胶囊扫掠 | [HDS 回放](../plugins/mhgu-sdk-runtime/tests/verify_world_sweep.py)核对无提交时的回退、形状槽已满、段中命中与段外落空、同一命中序号下的新伤害与毒积蓄、结果时效及脱链后释放。[极吼回放](../plugins/em108-howling-zinogre/tests/verify_thunderbugs.py)核对 HDE 逐刻扫掠的弯道命中与弦线落空、异常与反应、满槽时临时展开及恢复球体。[霸种回放](../plugins/em110-supremacy-doragyurosu/tests/verify_port.py)核对六颗雷球补算多刻时的各段端点、命中序号、出生朝向和触地回收。 |
| 自定义物种图鉴 | [极吼图鉴回放](../plugins/em108-howling-zinogre/tests/verify_notes.py)检查零登记、解锁与角色切换、原版和扩展条目混排、三页详情与多语言回退。 |
| 自定义任务清单与千万以下保护 | [任务注册回放](../plugins/mhgu-sdk-runtime/tests/verify_quest_registry.py)核对零注册原版直通（零钩子）、`< 10_000_000` 原版任务 ID 保护（清单与 `QST4` C ABI 拒绝注册、`0x3D7E90` 透传原生）、`nativeNX/table/quest/**/*.json` 扫描追加 `rQuestGroup`、重复 ID 拒绝覆写、`11xxxxxx` 等任意千万以上 ID 的清单元数据分类路由（集会所/村/星级/非 DLC/本地 RomFS 加载）以及 `always`/`mirror`/`locked` 与 `required_species`（单物种/多物种数组）解锁门控。 |
| 自定义素材与道具注册 | [素材与道具注册回放](../plugins/mhgu-sdk-runtime/tests/verify_item_registry.py)核对零注册原版直通、原版 `0..=2990` 保护、`nativeNX/table/item/**/*.json` 自动扫描与 `ITM1` C ABI 注册（含超 12 位 `id = 5000`）、`rItemData` 只追加扩展与 `0x19222C` 析构恢复、九语言 `0xB84114`（`0x18583AC`）GMD 查询、`0x1943D4`/`408`/`43C`/`460` 位图防越界以及 道具箱（`0x19A55C`/`0x19A4EC`）和随身袋（`0x19E180`/`0x19E0AC`）的侧存档剥离与恢复、跨角色加载、箱内合堆排序，以及工房素材栏和道具商店的价格与扣款。 |
| 怪物剥取与任务报酬 | [配置测试](../tools/tests/test_monster_rewards.py)检查按任务指定主报酬、物品引用、数量和权重。[极吼](../plugins/em108-howling-zinogre/tests/verify_identity.py)和[霸种](../plugins/em110-supremacy-doragyurosu/tests/verify_port.py)回放核对三档剥取选表和主报酬的固定首格、100 个抽选值。[整合包回放](../tools/tests/verify_packed_release.py)挂载自定义素材清单并验证名称与说明。 |
| 极吼讨伐与地面反应 | [古迹狩猎回放](../plugins/em108-howling-zinogre/tests/verify_hunt.py)使用三个任务的实际强度档，经[怪物耐性回放](../plugins/em108-howling-zinogre/tests/verify_resistances.py)核对 EMD 基础时长、物种反应覆盖、逐击蓄积和实际毒伤，并从个体伤害验证部位硬直、普通地面死亡、一次本体剥取点创建和 GU 成功返程倒计时。参数与原版依据见[极吼狩猎说明](../plugins/em108-howling-zinogre/README.md#地面硬直死亡与讨伐完成)。 |
| 单个速度、距离或计时参数 | 构建受影响的插件。需要安装时对照安装文件与本次产物。手感由任务内观察确认。 |
| 装备箱选择、快捷键与 GU 命令优先级 | [装备箱与保存](../plugins/great-sword-extreme/tests/verify_menu.py)、[聊天、目标切换与地图缩放](../plugins/mhgu-sdk-runtime/tests/verify_chat_shortcut.py)、[大剑输入及动作生命周期](../plugins/great-sword-extreme/tests/verify_style.py)。 |
| 枪手换装与防具兼容性 | 设置 `MHGU_ROMFS` 后运行 [枪手防具换装回放](../plugins/mhgu-sdk-runtime/tests/verify_armor_switch.py)。使用 GU 原版防具目录和弓、重弩、轻弩猎人，核对原版与扩展武器的跨类别警告、取消、候选对比、卸甲、装备箱及切回后重新穿戴。 |
| 个人和队友状态、装备组合风格名称、自定义武器 | [状态与装备资料回放](../plugins/great-sword-extreme/tests/verify_menu.py)覆盖 GU 状态页面、装备资料收发、队友槽位复用、扩展装备箱原版控制器的打开、翻页、排序和换位重载、GU 原版出售确认、等级售价与钱包、换装、原版装备数据完整性、组合应用、按孔装珠、替换与一键卸下、实例存档重载和缺少武器插件时的回退。[磁斩锤装备回放](../plugins/magnet-spike/tests/verify_magnet_spike.py)核对原版技能点、任务斩味与 HUD、选档冷启动的首次模型请求、延迟加载中切档及公会卡片的延迟模型绑定，还有猎人笔记里的独立武器分类。实机用同版本 SDK 的两台客户端在集会所和任务中互查状态，切回原版后再检查一次。 |
| 扩展武器购买、制造和强化 | [交易与存档回放](../plugins/great-sword-extreme/tests/verify_trade.py)覆盖原版工房与商店入口、翻页、原版成功音效和立即装备分支、配方、余额、道具袋和道具箱扣除、实例强化、库存满、GU 保存失败和强化等级重载。「保存并退出」回放执行 GU 原生的预序列化存档状态机，检查异步写入和角色槽隔离。存档部分在 GU 的 ARM32 文件系统入口注入打开、创建、写入、回读、替换和提交错误，检查旧档和重试。[穿龙棍工房回放](../plugins/tonfa/tests/verify_port.py)从已有的试作型穿龙棍逐级强化至 Lv.8，检查七瓶回复药的扣除、钱包、轰龙穿龙棍的独立配方及两把武器的存档重载。实机用已登记交易的内容插件检查原版工房与商店的列表布局、确认、取消和重进角色。 |
| 冲刺收刀和击飞受身 | [公共动作回放](../plugins/mhgu-sdk-runtime/tests/verify_ground_recovery.py)核对冲刺、刹停和普通收刀选片、GU 的收刀退出，六把武器冲刺和刹停时的三个狩技输入，以及双剑、斩斧和铳枪击飞后提前按 B 的前后受身。[收刀联机回放](../plugins/mhgu-sdk-runtime/tests/verify_sheathe_multiplayer.py)使用 `MHGU_ROMFS` 验证队友跳过冲刺或刹停时的选片。 |
| 攻击、防御、狩技和武器专属派生 | [大剑精防、蓄力与派生](../plugins/great-sword-extreme/tests/verify_style.py)、[大剑与双剑弹刀、刃打、鬼人回避斩和冲刺派生](../plugins/mhgu-sdk-runtime/tests/verify_deflection.py)、[专属狩技](../plugins/mhgu-sdk-runtime/tests/verify_weapon_arts.py)、[太刀](../plugins/long-sword-extreme/tests/verify_port.py)、[斩斧](../plugins/switch-axe-extreme/tests/verify_port.py)、[单手剑](../plugins/sword-shield-extreme/tests/verify_port.py)及[铳枪](../plugins/gunlance-extreme/tests/verify_port.py)的动作回放。 |
| 磁斩锤战斗、磁缚与镜头 | [磁斩锤战斗回放](../plugins/magnet-spike/tests/verify_battle.py)覆盖近战/磁力形态切换、R 组合键、磁界弹与标记、磁界接近/脱离、磁缚阈值/耐性/延长/终结与倒地，以及联机控制权交接、怪物资料包同步、镜头追踪与强化磁冲击。 |
| 磁斩锤挥动轨迹与判定生效帧 | [逐帧姿势对照](../tools/mhfz2mhgu/tests/magnet_trajectory.rs)比较原始 MOT 与男女猎人、武器的成品关节和判定端点。[动作时钟回放](../plugins/magnet-spike/tests/verify_swing_frames.py)对照 Vita 的挂点与事件分发，战斗回放另经两作的原生时钟检查混合、循环和接触寿命。命令见[磁斩锤构建与验证](../plugins/magnet-spike/README.md#构建与验证)。 |
| 动作、音效、特效与材质 | 对照输出槽位、事件帧、挂点或材质字段。参考[资源检查](../plugins/great-sword-extreme/tests/verify_assets.py)、[原生粒子](../plugins/great-sword-extreme/tests/verify_native_fx.py)、[磁斩锤粒子绘制](../plugins/magnet-spike/tests/verify_fx.py)和[材质绘制](../plugins/great-sword-extreme/tests/verify_native_material.py)。 |
| 注册顺序、手册、预加载和角色交接 | [共用武器验收](../plugins/mhgu-sdk-runtime/tests/verify_weapon_styles.py)覆盖六种武器、注册器最后启动、两个手册入口、任务预读和成品粒子路径。[斩斧集会所回放](../plugins/switch-axe-extreme/tests/verify_lobby.py)核对任务角色与集会所角色交接。[集会所模型回放](../plugins/magnet-spike/tests/verify_lobby_model.py)检查联机装备收包、身体与脸发的首次请求次数、加载中换装、房间槽位复用和原版回退。 |
| 联机动作与伤害归属 | [大剑与双剑](../plugins/mhgu-sdk-runtime/tests/verify_gs_db_multiplayer.py)、[太刀](../plugins/long-sword-extreme/tests/verify_multiplayer.py)、[片手与铳枪](../plugins/mhgu-sdk-runtime/tests/verify_sns_gl_multiplayer.py)、[斩斧](../plugins/switch-axe-extreme/tests/verify_port.py)和[磁斩锤](../plugins/magnet-spike/tests/verify_battle.py)覆盖 GU 原生动作包和队员命中。实机另查双方的动作、特效和结算。 |
| 穿龙棍动作、龙气与时钟 | [穿龙棍成品回放](../plugins/tonfa/tests/verify_port.py)覆盖收刀奔跑拔刀、蓄力中补按 R、炮击后四向跳步、空中穿击触地分界，以及同一怪物部位从首次积蓄到引爆后的粒子。[穿龙棍挂点回放](../plugins/tonfa/tests/verify_sockets.py)在 30 和 60 Hz 对照边境与 GU 的持刀冲刺、长短棍空中踢击循环时钟。成品战斗回放检查 GU 原生翻滚抢输入、最后一帧的组合键、普通防御的角度和耐力、卡肉与龙气音效。 |

从仓库根目录使用可导入 `unicorn` 的 Python 运行离线脚本。准备相应的本地 ELF，并保留打包生成的 `target/assets` 和 `dist`。涉及 GU 原版武器 ARC 的脚本还需要导出 `MHGU_ROMFS`。共用武器验收需要已构建的注册器和所有武器风格的 `dist`。

```sh
python3 plugins/mhgu-sdk-runtime/tests/verify_chat_shortcut.py
python3 plugins/mhgu-sdk-runtime/tests/verify_weapon_styles.py
python3 plugins/mhgu-sdk-runtime/tests/verify_direction_type.py
python3 tools/tests/verify_packed_release.py
python3 plugins/switch-axe-extreme/tests/verify_lobby.py
python3 plugins/switch-axe-extreme/tests/verify_port.py
```

分别记录构建、安装、离线回放和实机结果。离线回放可以核对事件、命令、资源路径与原生回调。光效外观、实际距离、操作手感及真实联机以任务内观察为准，复现记录应包含角色状态、输入顺序、区域、预期与实际表现。
