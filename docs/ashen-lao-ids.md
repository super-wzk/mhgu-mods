# 岩山龙编号登记表

[编号规则](content-ids.md) · [装配与检查](../tools/em012-09-ashen-lao/README.md) · [共用旧砦与砦蟹编号](shen-gaoren-ids.md)

## 任务、物种和地图

| 项目 | 来源 | All-02 使用值 |
| --- | --- | --- |
| 集会所 G★4《接近！岩山龙》 | FU G★2 任务 3127 | 任务 11003127，hub，star 14，group [0, 0, 1]，prowler false，unlock always |
| 物种 | 边境 em050 外观，GU em012_00 原生宿主 | em012_09，基础号 12，变种 9，9 × 256 + 12 = 2316（0x090C） |
| 任务图标 | 边境物种 50 | 10050，贴图 GUI/ashen/species/em012_09.tex |
| 旧砦 | 砦蟹已登记的七区地图 | required_map 51，EXT 51，m51 昼，载体 2，player_start_area 0 |
| 登场镜头 | FU 事件 0x159 | 私有 em012_09_cam 的 LCM 轨道 70 |
| 定点攻击 | FU 桥面与高台 | 岩山龙私有攻击表 219、220、221，分别用于二区、四区、五区 |

[物种代码](../plugins/em019-02-shen-gaoren/src/ashen.rs)通过 SDK 登记 2316，任务 required_species 同为 2316。图标取源物种号 50。物种档案为 arc/enemy/em012_09.arc。原生 0x000C 和 m26 保持原身份。

19-ashen-lao 的路径均相对 romfs/nativeNX。任务表为 table/quest/ashen-lao.json，内嵌档案为 loc/arc/quest/q11003127.arc。散装 questData_11003127.ext、questLink_11003127.qdl 和各语言 GMD 使用相同任务号。

## 素材与终阶武器

| 素材 | 边境道具号 | SDK 道具号 |
| --- | --- | --- |
| 老山龙的苍角 | 489 | 20489 |
| 老山龙的苍甲壳 | 490 | 20490 |

[装配脚本](../tools/em012-09-ashen-lao/ashen_gear.py)生成 table/item/ashen-lao.json 和 table/monster_reward/ashen-lao.json。部位报酬使用 species 2316、rank 4，剥取表使用 enemy\hagi\hagi_s4_em012_09。三张生产配方的第一格都是 20490，keys 为 [2, 0, 0, 0]。

| 工房生产 | GU 类别与装备 ID | 边境记录与源模型 | 成品模型名 | 配方（道具号 × 数量） |
| --- | --- | --- | --- | --- |
| 片手剑「己龙剑【苍鬼】」 | w01 / 232 | 3748，we329 | one329、sld329 | 20490 × 3、20489 × 1、6024 × 5 |
| 大锤「龙灭棍」 | w02 / 232 | 7446，we192 | ham192 | 20490 × 3、1652 × 1、332 × 1 |
| 重弩「老山龙炮·地」 | w04 / 232 | 182，we213 | hbg213 | 20490 × 4、1652 × 1、1660 × 1、1592 × 1 |

装备按 (weapon, id) 查重，三个类别分别占用 232。每把仅有一级，可直接生产，无后继。模型编号 model_id 由运行时分配。生产表位于 table/equipment/weapon/ashen-lao/，模型档案位于 arc/weapon/ashen-lao/ 各类别目录内的 model.arc。6024 复用浮岳龙的体液，其余四种通用素材沿用 GU 道具号。此分支未为备选弓分配编号。

## 战斗音乐

[BBG1 装配脚本](../tools/em012-09-ashen-lao/ashen_bgm.py)从 GU 读取原序列，在 sound/bgm/battle/bgm_ashen_lao.stqr 登记以下曲号。

| 阶段 | GU 原序列 | 私有曲号 |
| --- | --- | --- |
| 行军 | 507 | 2552（0x9F8） |
| 五区决战 | 508 | 2553（0x9F9） |
| 五区收到类型 32 的命中 | 509 | 2554（0x9FA） |

回调只处理任务 11003127 的岩山龙实例。与砦蟹共用 em019_02_shen_gaoren.nro，19-ashen-lao 仅提供资源。
