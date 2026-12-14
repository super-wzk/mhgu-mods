# 炼黑龙（em013_05）编号与接入登记表

[水战四怪编号总表](sea-dragons-ids.md) · [项目编号约定](content-ids.md) · [水战内容插件](../plugins/em046-02-abyssal-lagiacrus/README.md) · [炼黑龙注册源码](../plugins/em046-02-abyssal-lagiacrus/src/dire.rs) · [资源与装配工具](../tools/em046-02-abyssal-lagiacrus/dire_assets.py)

本表按 **WR06-AB** 验收基线核对（`4a3e36d + e3b73c2` BattleBgm BGM1 SDK，水战双 NRO 架构：`mhgu-water-runtime.nro` + `em046_02_abyssal_lagiacrus.nro`）。四条水战编号分支指向同一提交，任选其一安装一次即可。

## 对外编号

| 编号域 | 登记值 | 说明 |
| --- | --- | --- |
| 物种 | **em013_05 · `0x050D` · `1293`** | 基类 `MonsterBase::CommonLarge`（WR04 迁移，零黑龙 `0xD8xxxx` 行为回退）；静态资源按槽继承宿主 `0x000D`（13）并叠加 `arc/enemy/em013_05.arc` |
| 怪物图标 | **`6008`** | `GUI/abyssal/species/em013_05.tex` |
| 地图 | **`MapId(65)`（`0x41` · 厄海）** | `loc/arc/stage/map_com/m65.arc`、`arc/stage/m65d/{m65d,a00,a01}.arc`；水陆混合场景、岸线扫掠、击龙枪与弩炮设施 |
| 任务 | **`10011584`**（G4★） | 清单 `table/quest/dire_miralis.json`，`required_map=65`、`required_species=1293`、`icons=[6008]` |
| 素材（9 种） | **`6052–6060`** | 清单 `table/item/dire_miralis.json`（明细见下表） |
| 原生武器（12 类 22 把） | **装备 ID `229` / `230`，模型 ID `307`** | `table/equipment/weapon/dire_miralis/w{00,01,02,03,04,06,07,08,09,10,11,12}.json`（明细见下表） |
| 防具 | **本版未新增** | 暂未移植炼黑龙防具系列，后续分配须避开 `1436–1441` 与 `6600–6601` |
| 战斗与过场音乐 | **`sound/bgm/battle/bgm_miralis.stqr`** | 经官方 SDK `mhgu::BattleBgm`（`BGM1`）注册：战斗曲 `0x09E7`（`sound/bgm/miralis/MQ_FIGHTLB.opus`）、`de067` 开场过场曲 `0x09E8`（`sound/bgm/miralis/de067_intro.opus`） |
| 弹体与特效 | 私有壳体虚表 `0x017CBB6C`（family 231） | 经共享 Role 13 `0x4A1C84` Layer 0 绑定私有壳体虚表；世界坐标发射点经 `register_world_origin_provider` 路由；火球拖尾/落水/落地/受击与双肩喷发特效接入官方粒子系统 |
| 插件与共存 | `mhgu-water-runtime.nro` + `em046_02_abyssal_lagiacrus.nro` | 须先加载 `0-mhgu-sdk` → `7-mhgu-water-runtime` → `9-em046-02-abyssal-lagiacrus`，四怪共用同一内容目录 |

## 九种素材（`6052–6060`）

| SDK 物品 ID | 中文名 | 英文名 | `sort_id` |
| --- | --- | --- | --- |
| `6052` | 炼黑龙的黑鳞 | Miralis Scale | 3938 |
| `6053` | 炼黑龙的燃壳 | Miralis Fireback | 3939 |
| `6054` | 炼黑龙的炎爪 | Miralis Fireclaw | 3940 |
| `6055` | 炼黑龙的重翼 | Miralis Hellwing | 3941 |
| `6056` | 炼黑龙的凶眼 | Miralis Evil Eye | 3942 |
| `6057` | 炼黑龙的灼热核 | Miralis Smelter | 3943 |
| `6058` | 喷涌的岩浆 | Gushing Magma | 3944 |
| `6059` | 不死的心脏 | Immortal Heart | 3945 |
| `6060` | 光炎的大龙玉 | Dire Dragongem | 3946 |

部位破坏报酬见 `plugins/em046-02-abyssal-lagiacrus/src/dire_resources.rs`（`BREAKS`）；本体三点独立剥取（每点基础 3 次，自动区分陆地/水中/岸边地面高度）由私有 CommonLarge 槽 `264`（`0x0AC6C4`）驱动。

## 十二类武器（装备 ID `229` / `230`，模型 ID `307`）

清单位于 `table/equipment/weapon/dire_miralis/wNN.json`，每类武器由 `229` 生产并派生至 `230`（重弩 `w04` 与轻弩 `w06` 为单阶 `229`）：

| 种类 | 装备 `229` | 装备 `230`（派生） | 模型 ID |
| --- | --- | --- | --- |
| `w00` 大剑 | 炼狱大剑 | 死神亦灭之炽剑 | 307 |
| `w01` 片手剑 | 炼狱利刃 | 其刃宛如曙光 | 307 |
| `w02` 大锤 | 炼狱核心 | 怀抱始祖之炎的花 | 307 |
| `w03` 长枪 | 炼狱之柱 | 漩涡红莲之矛盾 | 307 |
| `w04` 重弩 | 恶鬼亦啼之怒号炮 | — | 307 |
| `w06` 轻弩 | 燃尽命运之铳弹 | — | 307 |
| `w07` 太刀 | 炼狱太刀 | 裁断炼狱之锋芒 | 307 |
| `w08` 斩斧 | 炼狱之冠 | 暗黑赤热之剑与斧 | 307 |
| `w09` 铳枪 | 炼狱熔炉 | 堕入炽烈修罗之枪 | 307 |
| `w10` 弓 | 炼狱不死鸟 | 凤凰具现之弓矢 | 307 |
| `w11` 双刀 | 炼狱新星 | 赦罪之火天双掌 | 307 |
| `w12` 狩猎笛 | 炼狱龙鳞 | 讴歌燃烧终焉之翼 | 307 |

## 全局挂钩与私有虚表（WR06-AB）

- **炼黑龙独有全局挂钩（14 处）**：在 `em046_02_abyssal_lagiacrus.nro` 共 29 处内容挂钩中，炼黑龙占 14 处（`dire_sites.inc`：场景/墙体查询 6 处、受击/部位/警报/开场 HUD 4 处、帧与受击/设施中段 4 处）。WR04 已通过 `native/dire_script_vm.h` 撤除全部 9 处 EMC 解释器挂钩；WR06-A1 已将 `0x4A1C84` 移交至 `mhgu-water-runtime.nro` Role 13，炼黑龙仅以 Layer 0 订阅。
- **共享入口订阅（10 处）**：经 `WaterCpuBridgeV1` 订阅 Role 0/1/2/4/5/7/9/10/12/13（Layer 0）。
- **CommonLarge 私有虚表槽（13 槽）**：`0`、`1`、`6`、`49`、`118`、`119`、`125`、`129`、`132`、`133`、`161`、`247`、`264`（详见 `tools/em046-02-abyssal-lagiacrus/hooks/private-slots-water-wr06ab.csv`）。
