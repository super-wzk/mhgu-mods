# 水战四怪与双地图编号登记总表（WR06-AB）

[项目编号约定](content-ids.md) · [水战公共运行时](../plugins/mhgu-water-runtime/README.md) · [水战四怪内容插件](../plugins/em046-02-abyssal-lagiacrus/README.md) · [可复现构建脚本](../tools/em046-02-abyssal-lagiacrus/build_water.ps1)

**四条水战编号分支（`em046-02-abyssal-lagiacrus`、`em058-04-ceadeus`、`em058-05-goldbeard-ceadeus`、`em013-05-dire-miralis`）统一指向同一个完整提交。** 全套水战只包含两份 NRO：`mhgu-water-runtime.nro`（猎人水战框架 + 公共共享分派）与 `em046_02_abyssal_lagiacrus.nro`（四怪内容插件）。**用户只需任选四条分支之一并安装一次，禁止重复装入。**

## 四怪总览

| 物种明细 | GU 物种 ID | 资源 | 怪物图标 | 地图 | 任务 ID · 集会所 | 猎人出生 | 新增道具 ID | 装备 ID / 模型 ID | BGM（SDK `BGM1`） |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| [冥海龙](abyssal-lagiacrus-ids.md) | `558` / `0x022E` | `em046_02` | `6003` | `62` 海底遗迹 | `10011582` · G4 | 三区 `3` | `6025–6030` | 武器 `225` / `303`（12 类）<br>防具 `1440` 剑士、`1441` 射手 | `bgm_em046_02.stqr` (`0x09E2`) |
| [大海龙](ceadeus-ids.md) | `1082` / `0x043A` | `em058_04` | `6004` | `62` 海底遗迹 | `10011586` · ★7 | 营地 `0` | `6031–6037` | 无新增 | `bgm_ceadeus.stqr` (`0x09E3/09E4/09E5/09E6`) |
| [皇海龙](goldbeard-ceadeus-ids.md) | `1338` / `0x053A` | `em058_05` | `6005` | `62` 海底遗迹 | `10011583` · G4 | 三区 `3` | `6038–6042` | 武器 `226` / `304`（5 类）<br>防具 `1436–1439`（赫利俄斯Z/塞勒涅Z） | `bgm_ceadeus.stqr` (`0x09E3/09E4/09E5/09E6`) |
| [炼黑龙](dire-miralis-ids.md) | `1293` / `0x050D` | `em013_05` | `6008` | `65` 厄海 | `10011584` · G4 | 营地 `0` | `6052–6060` | 武器 `229–230` / `307`（12 类 22 把）<br>防具暂未新增 | `bgm_miralis.stqr` (`0x09E7/09E8`) |

- **五波大连续任务 `10011503`**：保留条件安装机制（`ab_five_wave_enabled`），**WR06-AB 默认不安装五波**；若显式启用五波，会额外增加 6 处内容挂钩（`29 → 35`），详见 `tools/em046-02-abyssal-lagiacrus/hooks/water-wr06ab-content-with-fivewave-hooks.csv`。

## 地图与场景资源

| 地图 ID | 名称 | 资源路径（相对 `romfs/nativeNX/`） | 对应任务 |
| --- | --- | --- | --- |
| `MapId(62)` (`0x3E`) | 海底遗迹 | `loc/arc/stage/map_com/m62.arc`、`arc/stage/m62d/{m62d,a00,a01,a02,a03}.arc` | `10011582`、`10011586`、`10011583` |
| `MapId(65)` (`0x41`) | 厄海 | `loc/arc/stage/map_com/m65.arc`、`arc/stage/m65d/{m65d,a00,a01}.arc` | `10011584` |

## 素材、装备与模型查重

| 核对范围 | 现有占用 |
| --- | --- |
| 道具素材 | `6025–6030`（冥海龙 6 种）、`6031–6037`（大海龙 7 种）、`6038–6042`（皇海龙 5 种）、`6052–6060`（炼黑龙 9 种）；图标 `6003–6005`、`6008` |
| 冥海龙武器 | `w00`、`w01`、`w02`、`w03`、`w04`、`w06`、`w07`、`w08`、`w09`、`w10`、`w11`、`w12` 各占装备 `225`、模型 `303`（含大剑 225/303 非蓄力常态贴图与三档蓄力光效修复） |
| 皇海龙武器 | `w01`、`w03`、`w04`、`w10`、`w11` 各占装备 `226`、模型 `304` |
| 炼黑龙武器 | `w00–w04`、`w06–w12` 共 12 类 22 把，占装备 `229`（生产）与 `230`（派生，双弩单阶 `229`）、模型 `307` |
| 皇海龙防具 | [皇海龙 Z](goldbeard-ceadeus-ids.md#皇海龙-z-防具) 赫利俄斯Z 男剑士 `1436` / 男射手 `1438`、塞勒涅Z 女剑士 `1437` / 女射手 `1439`（每系列 part 0–4，共 20 件） |
| 冥海龙防具 | [深渊系列](abyssal-lagiacrus-ids.md#深渊系列防具) `1440` 剑士、`1441` 射手（每系列 part 0–4，男女 20 份独立外观，模型号由 SDK `ARM1` 分配） |

## 架构、SDK 依赖与挂钩总览（WR06-AB）

| 维度 | WR06-AB 实测基线 |
| --- | --- |
| 依赖 SDK | 官方 `mhgu-sdk.nro`（`4a3e36d + e3b73c2` BattleBgm `BGM1`，对应上游 PR #7；WR06-AB 指纹 `7b823a588444ecc6fdf4d855b0a053abe7542d43573b8e23d6e40d4b84fb26a7`） |
| 加载顺序 | `0-mhgu-sdk` → `7-mhgu-water-runtime`（`mhgu-water-runtime.nro`）→ `9-em046-02-abyssal-lagiacrus`（`em046_02_abyssal_lagiacrus.nro`） |
| HCM1 独立控制器 | 组 `M062`（`0x3236304D`），优先级 `10`，组内成员 `1`，GU 私有动作组 `16` 槽 `0x81E0` |
| 全局挂钩总数 | 水战合计 **151** 处（`mhgu-water-runtime.nro` **122** 处 + `em046_02_abyssal_lagiacrus.nro` **29** 处）；全合包 25 NRO / 26 任务共 **733** 处零交叠 |
| 私有虚表槽 | 合计 **73** 槽：冥海龙 12 CL 槽 + 2 `shell230` 槽、大海龙 15 CL 槽、皇海龙 15 CL 槽、炼黑龙 13 CL 槽、猎人 4 类弹体 16 槽（family 36/46/52/53） |
| 详细挂钩清单 | [运行时 122 处](../tools/em046-02-abyssal-lagiacrus/hooks/water-wr06ab-runtime-hooks.csv) · [内容 29 处](../tools/em046-02-abyssal-lagiacrus/hooks/water-wr06ab-content-hooks.csv) · [73 私有虚表槽](../tools/em046-02-abyssal-lagiacrus/hooks/private-slots-water-wr06ab.csv) |
