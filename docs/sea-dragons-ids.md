# 海底遗迹与三海龙编号登记总表

[项目编号约定](content-ids.md) · [插件与构建说明](../plugins/em046-02-abyssal-lagiacrus/README.md) · [成品装配检查](../tools/em046-02-abyssal-lagiacrus/hcm_profile.py)

**查已有怪物时，点表内名称查看对应的素材、装备、模型和任务引用。** 分配新编号时，三个分支的占用只计算一次。它们共同发布 `em046_02_abyssal_lagiacrus.nro`，每套安装只加载一份。

| 物种明细 | GU 物种 ID | 资源 | 怪物图标 | 任务 ID · 集会所 | 猎人出生 | 新增道具 ID | 装备 ID / 模型 ID |
| --- | --- | --- | --- | --- | --- | --- | --- |
| [冥海龙](abyssal-lagiacrus-ids.md) | `558` / `0x022E` | `em046_02` | `6003` | `10011582` · G4 | 三区 `3` | `6025–6030` | `225` / `303`（12 类） |
| [大海龙](ceadeus-ids.md) | `1082` / `0x043A` | `em058_04` | `6004` | `10011586` · ★7 | 营地 `0` | `6031–6037` | 无新增 |
| [皇海龙](goldbeard-ceadeus-ids.md) | `1338` / `0x053A` | `em058_05` | `6005` | `10011583` · G4 | 三区 `3` | `6038–6042` | `226` / `304`（5 类） |

## 任务与地图

- [海底遗迹](../plugins/em046-02-abyssal-lagiacrus/src/lib.rs)占用 `MapId(62)`（`0x3E`）。三场任务清单的 `required_map` 与 EXT 的 `+20` 都填 `62`。地图资源位于 `loc/arc/stage/map_com/m62.arc` 和 `arc/stage/m62d/`，后者包含 `m62d.arc` 以及 `a00.arc` 至 `a03.arc`。营地为 `0` 区。
- `player_start_area` 指定猎人起点。首只怪物的出生档由各任务 QDL 指定。任务的 `required_species`、EXT 目标和首只出怪均用表中完整物种 ID，`icons` 使用对应的怪物图标。基础号 `46`、`58` 只用来查宿主。
- 新增任务要另分配任务 ID，并同步更新清单、ARC、EXT、QDL、GMD、补给与报酬引用。[水战生成规则](../tools/em046-02-abyssal-lagiacrus/prepare_native.py)只对上表三个正式任务启用猎人接管。只新增清单不会自动启用水战。

## 素材、装备与模型查重

| 核对范围 | 现有占用 |
| --- | --- |
| 素材 | 002 道具 `3919–3936` 对应现行 `6025–6042`。配方、报酬和存档使用现行 ID。图标 `6003–6005` 属于另一编号域 |
| 冥海龙武器 | `w00`、`w01`、`w02`、`w03`、`w04`、`w06`、`w07`、`w08`、`w09`、`w10`、`w11`、`w12` 各占装备 `225`、模型 `303` |
| 皇海龙武器 | `w01`、`w03`、`w04`、`w10`、`w11` 各占装备 `226`、模型 `304` |
| 大海龙 | 新增七种素材。皇海龙也用其中 `6034`、`6036`、`6037`。大海龙无新增装备 |
| 防具 | [皇海龙 Z](goldbeard-ceadeus-ids.md#皇海龙-z-防具) 赫利俄斯Z 男剑士 1436、男射手 1438，塞勒涅Z 女剑士 1437、女射手 1439。每系列 part 0–4，共 20 件 |

原生武器分别按 `(weapon, id)` 和 `(weapon, model_id)` 查重。`225`、`226` 落在[边境原生武器的可选号段](content-ids.md)内，合包时应逐类别排除冲突。模型档案内的旧名称用于定位资源，不能用文件名中的旧号替代清单的 `model_id`。

## 水战控制器与资源复用

| 编号域 | 已用值 | 作用 |
| --- | --- | --- |
| [HCM1 独立控制器](../plugins/em046-02-abyssal-lagiacrus/src/native.rs) | 组 `M062`（小端 `0x3236304D`），优先级 `10`，组内成员 `1` | 三场共用同一个猎人控制器 |
| GU 私有动作 | 动作组 `16`，槽 `0x81E0` | 其他独立模式须避开此槽。单机 `packet_group=0`，未登记自定义收包组 |
| 大海龙与皇海龙资源 | 宿主 `em058_00` 的 FILES 槽 `35` | 两份私有 ARC 都装入同名同类型的 FUP。详见[资源生成规则](../tools/em046-02-abyssal-lagiacrus/ceadeus.py) |
| 弹体更新 | `0x3FBCB4` | 由[水战插件](../plugins/em046-02-abyssal-lagiacrus/native/ce_bind.inc)安装一次，先处理海龙水束，再交给冥海龙内层。不能同时装入冰麒麟直挂版 |

## 查阅依据

成品路径均相对 `romfs/nativeNX/`。编号按[冥海龙任务装配器](../tools/em046-02-abyssal-lagiacrus/package.py)、[两只海龙装配器](../tools/em046-02-abyssal-lagiacrus/ceadeus.py)、[装备生成器](../tools/em046-02-abyssal-lagiacrus/gear.py)以及 HCM1 单机包的实际清单、任务档案和模型核对。模组根目录 `assembly.json` 保存原生 FILES 行、资源载体和摘要。修改分配时同步更新本表与对应物种明细。
