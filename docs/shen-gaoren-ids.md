# 砦蟹迁移编号登记表

编号以砦蟹 Test-011 的实际装配资源和对应注册代码 `1bd3f9c` 为准。装配目录中的 `assembly.json` 记录源文件、最终资源的 SHA-256 和 SDK 基线 `a728e39978f145809a3e0b619b2ea269cefd115b`。[构建与安装](../tools/em019-02-shen-gaoren/README.md)

**在任务中引用砦蟹时，使用物种 `531`、图标 `6001`。使用砦场地时，地图填 `61`。新任务另行分配任务 ID。**

## 对外编号

| 编号域 | 已占用 | 注册或引用位置 |
| --- | --- | --- |
| 怪物物种 | **`0x0213` = `531`**，资源名 `em019_02` | NRO 注册，任务讨伐目标、出怪记录和清单 `required_species` |
| 怪物图标 | **`6001`** | `SpeciesIcon::Texture` 和任务清单 `"icons": [6001]`，资源 `GUI/shen/species/em019_02.tex` |
| 地图 | **`61` = `0x3D`**，资源键 `m61`、`m61d` | 任务 EXT 地图字段，SDK 登记七区 `a00`–`a06` |
| 任务 | **`10011580`** | 集会 G★4《迫近的仙高人》，`table/quest/shen-gaoren.json` |
| 素材道具 | **`6006`–`6015`** | `table/item/shen-gaoren.json`，剥取、部位报酬、任务报酬、工房配方与存档 |
| 原生武器 | **`w00/w04/w12: 215–217`、`w07: 215`** | `table/equipment/shen-gaoren/wXX.json`，按武器类别与装备 ID 查重 |
| 武器模型 | **`w00/w04/w07/w12: 301`** | 按武器类别与模型 ID 查重，同一类别的武器共用其模型 |

砦蟹继承大名盾蟹 `0x0013`（`19`、`em019_00`）的原生构造，登记亚种 `2`。在任务出怪栏填 `19` 会刷出普通大名盾蟹。物种的密集表行由 SDK 在运行时分配，任务和存档使用完整物种 ID。[物种与地图注册](../plugins/em019-02-shen-gaoren/src/lib.rs)

砦使用场地载体槽 `2`。它由 SDK 根据分区数选取，任务 EXT 填实际地图 `61`。砦场地主档和分区使用 `arc/stage/m61d/`，小地图全图使用 `map_com/m61`，各区放大图使用 `mapUI/m61d/`。营地为 `a00`，行军经过 `a01`–`a05`。砦蟹的设施逻辑与任务 `10011580` 和砦场地绑定。[场地与任务装配](../tools/em019-02-shen-gaoren/package.py)

## 任务号与配套资源

| 字段 | 成品值 |
| --- | --- |
| 旧任务号 → 现行任务号 | `11580` → **`10011580`** |
| 柜台登记 | `category=hub`，`star=14`，`group=[0,0,1]`，`unlock=always` |
| EXT 固定字段 | 任务号 `10011580`（+12），地图 `61`（+20），讨伐目标 `531`（+32），首个出怪物种 `531`（+100），其余四个出怪位为空 |
| 任务 ARC | `loc/arc/quest/q10011580.arc` |
| 任务数据、关联和文字 | `questData_10011580`、`questLink_10011580`、`questData_10011580_<语言>`，语言 GMD 内部标签 `questData_10011580` |
| 大怪出生档 | `b_shen_10011580` |
| 小怪资源 | ARC 包含 `z_m61d_034` 与 `z_m00d_000`，当前 QDL 小怪条目指向 `z_m00d_000` |
| 补给及额外参数 | `supp_10011580`、`questPlus_10011580` |
| 固定报酬资源 | `rem_shen61_0`、`rem_shen61_1` |

新增任务时同步更新 ARC 名、EXT 任务号、QDL、语言 GMD 及其内部标签、实际出生点和报酬引用。任务图标 `6001` 由 SDK 从清单读取。成品 EXT 的五个原生图标字节已清零。

## 十种砦蟹素材

| 旧道具 ID | 现行道具 ID | 成品简中名 | `sort_id` | 道具图标类型／颜色 |
| --- | --- | --- | --- | --- |
| 3900 | **6006** | 砦蟹的甲壳 | 3901 | 92／1 |
| 3901 | **6007** | 砦蟹的坚壳 | 3902 | 92／1 |
| 3902 | **6008** | 砦蟹的重壳 | 3903 | 92／1 |
| 3903 | **6009** | 砦蟹的天壳 | 3904 | 17／4 |
| 3904 | **6010** | 砦蟹的背甲 | 3905 | 92／1 |
| 3905 | **6011** | 砦蟹的坚甲 | 3906 | 92／1 |
| 3906 | **6012** | 砦蟹的重甲 | 3907 | 92／1 |
| 3907 | **6013** | 砦蟹的钳 | 3908 | 10／1 |
| 3908 | **6014** | 砦蟹的尖爪 | 3909 | 10／1 |
| 3909 | **6015** | 砦蟹的刚爪 | 3910 | 10／1 |

当前任务的两个固定报酬池各有五条，分别引用 `6006–6010`、`6011–6015`。部位报酬按 `(物种, 难度代码)` 登记，砦蟹使用 `(531, 2)` 和 `(531, 4)`，各有条件码 `20` 与 `30`。月迅使用 `(549, 4)`，相同的条件码在各自物种的报酬表内解释。[部位报酬登记](../plugins/em019-02-shen-gaoren/src/rewards.rs)

| 使用入口 | 成品引用的 GU 原生道具 ID |
| --- | --- |
| 部位报酬 | `418`、`419`、`1648`、`1649`、`1650` |
| 武器制造、强化配方与产出部件字段 | `2`、`318`、`326`、`335`、`969`、`970`、`1553`、`1649`、`1657`、`1661`、`1666`、`1789` |
| 原生巨龙爆弹 | `1732` |

## 十把武器与四个模型

旧装备 ID 与现行 ID 一致，由武器类别共同确定。三条砦蟹武器线各有三条装备记录，每条使用 Lv1，派生指向同类别的下一条记录。

| 类别 | 成品简中名 | 旧装备 ID → 现行 ID | 旧模型 ID → 现行 ID | ARC 内模型（主／副） | 同类派生 |
| --- | --- | --- | --- | --- | --- |
| `w00` 大剑 | 砦蟹大剑 | 215 → **215** | 125 → **301** | `two125` | 216（Lv1） |
| `w00` 大剑 | 砦蟹巨剑 | 216 → **216** | 125 → **301** | `two125` | 217（Lv1） |
| `w00` 大剑 | 砦蟹之鳌 | 217 → **217** | 125 → **301** | `two125` | — |
| `w04` 重弩 | 砦蟹大炮 | 215 → **215** | 199 → **301** | `hbg199` | 216（Lv1） |
| `w04` 重弩 | 砦蟹球形弩 | 216 → **216** | 199 → **301** | `hbg199` | 217（Lv1） |
| `w04` 重弩 | 坚甲球形炮 | 217 → **217** | 199 → **301** | `hbg199` | — |
| `w07` 太刀 | 天上天下天地无双刀 | 215 → **215** | 199 → **301** | `ken199`／`saya199` | — |
| `w12` 狩猎笛 | 青铜钟 | 215 → **215** | 199 → **301** | `hue199` | 216（Lv1） |
| `w12` 狩猎笛 | 砦蟹巨钟 | 216 → **216** | 199 → **301** | `hue199` | 217（Lv1） |
| `w12` 狩猎笛 | 砦蟹轰天钟 | 217 → **217** | 199 → **301** | `hue199` | — |

模型 ARC 为 `arc/weapon/shen-gaoren/wXX/model.arc`。七把近战武器的 `sharpness_type` 涉及 `8`、`10`、`28`、`66`。精确斩味由 SDK 随装备等级读取 `sharpness` 的七色累计值。大剑沿用模型三段蓄力材质动画和 PWL 显示类型 `1`。笛谱和重弩弹表随相应装备记录读取。[装备装配](../tools/em019-02-shen-gaoren/package.py)

## 资源槽与运行时编号

- 砦蟹怪物 ARC 为 `arc/enemy/em019_02.arc`。酸弹使用 `effect/pel/shen/projectile`、`effect/pel/shen/secondary` 以及 `effect/mod/shen/`、`effect/efl/shen/` 下的资产。MWS1 扫掠句柄由 SDK 按怪物对象分配。
- GU 第 35 槽 `actiontune` 继承大名盾蟹的键 `enemy\action_tune\em019_00_actiontune`，类型为 `0x496F8F22`。砦蟹 ARC 中该键使用与原版宿主逐字节相同的 FUP。GU 在武器碰撞扫描前需要该槽参与资源就绪判定。[怪物 ARC 装配](../tools/em019-02-shen-gaoren/package.py)
- 登场镜头使用砦蟹 LCM 轨道 `70`。音乐序列 `0x9F0`、`0x9F1`、`0x9F2` 分别用于行军、五区和登场，来自 `sound/bgm/battle/bgm_fu_shen.stqr`，曲目重定向限于任务 `10011580`。[镜头入口](../plugins/em019-02-shen-gaoren/native/stage-m4/gu_intro.c) · [音乐作用域](../plugins/em019-02-shen-gaoren/native/music.c)
- 下列 36 个槽属于砦蟹自己的物种资源表，其他物种可以在各自表中使用相同槽号。常规大名盾蟹使用原生资源表。[资源槽定义](../plugins/em019-02-shen-gaoren/src/resources.rs)

<details>
<summary>展开 36 个显式覆盖资源槽</summary>

| 槽号 | 槽名 | 资源键 |
| --- | --- | --- |
| 0 | `Model` | `enemy\em019\em019_02\mod\em019_02` |
| 3 | `ModelProperties` | `enemy\em019\em019_02\mod\em019_02` |
| 4 | `Motion0` | `enemy\em019\em019_02\mot\em019_02_0` |
| 6 | `Motion2` | `enemy\em019\em019_02\mot\em019_02_2` |
| 7 | `Motion3` | `enemy\em019\em019_02\mot\em019_02_3` |
| 11 | `CameraMotion` | `enemy\em019\em019_02\mot\em019_02_cam` |
| 12 | `SoundCall` | `sound\call\em\em019` |
| 13 | `SoundBank` | `sound\se\em\em019_02\snd_em019_02` |
| 14 | `SoundPointsCommon` | `sound\pts\em\em019_02c` |
| 15 | `SoundPointsUnique` | `sound\pts\em\em019_02u` |
| 16 | `EffectCommon` | `effect\pel\em\em019_02c` |
| 17 | `EffectUnique` | `effect\pel\em\em019_02u` |
| 18 | `EffectMotion0` | `effect\psl\enemy\em019\em019_02\mot\em019_02_0` |
| 20 | `EffectMotion2` | `effect\psl\enemy\em019\em019_02\mot\em019_02_2` |
| 21 | `EffectMotion3` | `effect\psl\enemy\em019\em019_02\mot\em019_02_3` |
| 25 | `Shell` | `arc\shell\em\em019_02_shell` |
| 26 | `Attack` | `enemy\hit_data\em019_02_attackdata` |
| 28 | `HitSize` | `enemy\hit_data\em019_02_hitsize` |
| 30 | `Body` | `enemy\body_data\em019_02_bodydata` |
| 31 | `CameraBody` | `enemy\cam_body_data\em019_02_cambodydata` |
| 32 | `BaseParameters` | `enemy\dt_base\em019_02_dtbase` |
| 33 | `Tuning` | `enemy\dt_tune\em019_02_dttune` |
| 34 | `Parts` | `enemy\dt_base\em019_02_dtbparts` |
| 37 | `Commands` | `enemy\cmd_tbl\em019_02_cmdtbl` |
| 38 | `Hyper` | `enemy\dou_mou_ka\em019_02_doumouka` |
| 39 | `HyperG` | `enemy\dou_mou_ka\em019_02_doumouka_G` |
| 40 | `AreaLink` | `enemy\area_link\em019_02` |
| 41 | `AreaEat` | `enemy\area_eat\em019_02` |
| 42 | `MapInfo` | `enemy\map_info\em019_02` |
| 43 | `AreaSelect` | `enemy\area_select\em019_02` |
| 44 | `AreaPatrol` | `enemy\area_patrol\em019_02` |
| 46 | `Carve0` | `enemy\hagi\hagi_s0_em019_02` |
| 47 | `Carve1` | `enemy\hagi\hagi_s1_em019_02` |
| 48 | `Carve2` | `enemy\hagi\hagi_s2_em019_02` |
| 49 | `Carve3` | `enemy\hagi\hagi_s3_em019_02` |
| 50 | `Carve4` | `enemy\hagi\hagi_s4_em019_02` |

</details>

## 与月迅龙、边境的编号核对

对照 Test-011 内的月迅成品 `b535f368fb94d99e7ca25ab2059417c176577ef6`、月迅远端分支 `cdc17c70f9302d1c93358e56aa77c7e0f7f56a9c` 和配套边境 `202612110013`。两份成品的注册清单、任务 EXT 和内容文件 SHA-256 均已核对。月迅远端合并提交与配套提交的月迅插件、装配工具和编号文档内容相同。[月迅编号登记表](lucent-ids.md)

| 查重键 | 砦蟹 | 月迅 | 交集 |
| --- | --- | --- | --- |
| 完整物种 ID | `0x0213`（531） | `0x0225`（549） | 0 |
| 地图 ID | `61` | `60` | 0 |
| 任务 ID | `10011580` | `10011400`、`10011501`，另核对预留 `10011500`、`10011502` | 0 |
| 怪物图标代码 | `6001` | `6000` | 0 |
| 道具 ID | `6006–6015` | `6000–6005` | 0 |
| 武器类别 × 装备 ID | 四类共十条，ID `215–217` | 十一类共十八条，ID `180/181` | 0 |
| 武器类别 × 模型 ID | 四类各用 `301` | 十一类各用 `300` | 0 |
| `nativeNX` 相对路径（忽略大小写） | 127 个内容文件 | 72 个内容文件 | 0 |

砦蟹的怪物图标 `6001` 与月迅素材「月迅龙的豪斑毛」的道具 ID 同值。图标注册表和道具注册表各自查询 `6001`。两边 ARC 内以资源名和类型比较，共有 352 个同键成员，内容全部一致。

配套边境实际装入极吼物种 `2873`、地图 `70`、任务 `11000001–11000003`、图标 `10146`。当前边境武器包有四条扩展武器记录，分别为 `w16: 4097/4098` 与 `w17: 4353/4354`。按上表各键核对，砦蟹与这份边境成品的交集均为 0。边境保留的原生武器范围 `200–255` 涵盖砦蟹的 `215–217`，添加其他边境原生武器时须在每个武器类别内复核实际占用。[仓库编号约定](../AGENTS.md)
