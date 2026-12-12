# MHGU 边境移植

在 MHGU Switch 1.4 中使用 MHF-Z 的武器动作、怪物和场地。项目包含 6 种原生武器的极之型、磁斩锤与穿龙棍、极吼雷狼龙与霸种冥雷龙，以及古迹地图。另提供《怪物猎人 探险》的[爆速斧](plugins/accel-axe/README.md)。运行时通过 Forge 加载。

**[按插件查操作和任务](plugins/README.md) · [开发文档](docs/README.md) · [构建与安装](docs/build.md) · [更新日志](CHANGELOG.md)**

## 浮岳龙分支

`monster-port/em019-03-yama-tsukami` 收录浮岳龙 C/ARM 战斗源码、SDK 插件和资源装配脚本。独立内容包含八区古塔、集会所 G★4 单怪任务、九种素材、五把武器与两套防具，并与主线边境、月迅龙、砦蟹共用 SDK。

| 编号域 | 已占用 |
| --- | --- |
| 怪物物种／图标 | `0x0313`（787）／6002 |
| 地图／任务 | 90／10011581 |
| 素材 | 6016–6024 |
| 防具系列 | 夜叉 真 1434、修罗 真 1435 |
| 武器／模型 | `w04、w07、w09、w10、w12` 各占装备 224、模型 302 |

[构建与安装说明](plugins/em019-03-yama-tsukami/README.md) · [完整编号登记表及共存核对](docs/yama-tsukami-ids.md)

## 使用现有内容

- 安装整合包时，保留压缩包内各模组目录的 `romfs/nativeNX` 层级，只启用一份 SDK。升级和版本核对见[安装和确认](docs/build.md#安装和确认)。
- 原生武器在装备箱的「切换风格」中选择极之型。游戏内可从「猎人笔记 → 武器操作指南」或暂停菜单「使用说明书」查看按键。扩展武器另见[磁斩锤](plugins/magnet-spike/README.md)、[穿龙棍](plugins/tonfa/README.md)与[爆速斧](plugins/accel-axe/README.md)。
- [极吼雷狼龙](plugins/em108-howling-zinogre/README.md)的任务需要[古迹地图](plugins/frontier-maps/README.md)。[霸种冥雷龙](plugins/em110-supremacy-doragyurosu/README.md)使用禁足地。两者都在集会所接取。

## 开发新内容

从[环境准备](docs/build.md#本地输入和构建)和[SDK 职责边界](docs/development.md#sdk-职责边界)开始，再选一条流程。

| 工作 | 从这里开始 |
| --- | --- |
| 追加风格或独立武器 | [武器移植与逐招验收](docs/porting/weapons.md) |
| 增加怪物或变种 | [怪物移植与完整狩猎验收](docs/porting/monsters.md) |
| 追加场地、任务和报酬 | [地图与任务联调](docs/porting/maps-and-quests.md) |
| 增加装备、素材或特效 | [装备与道具登记](docs/porting/equipment.md) |
| 修改公共入口 | [开发约定](docs/development.md) · [选择回归](docs/validation.md) |

游戏数据和反编译导出由开发者在本地准备。提交前核对[仓库约定](AGENTS.md)和[待验证问题](docs/known-issues.md)。
