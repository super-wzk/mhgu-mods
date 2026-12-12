# MHGU 移植开发

本仓库为 MHGU Switch 1.4 提供 [mhgu-sdk](crates/mhgu-sdk/README.md)、[共享 Forge 运行时](plugins/mhgu-sdk-runtime/README.md)、MHF-Z 资源转换工具与 8 种武器移植插件。

## 砦蟹分支

`monster-port/em019-02-shen-gaoren` 收录砦蟹插件源码和资源装配脚本。砦蟹可作为独立内容目录加到配套边境与月迅龙上，三者共用一份上游 `mhgu-sdk.nro`。从集会所 G★4《迫近的仙高人》进入七区砦场地。[版本、构建与安装说明](tools/em019-02-shen-gaoren/README.md) · [编号登记表](docs/shen-gaoren-ids.md)

## 月迅龙分支

`monster-port/em037-02-lucent-nargacuga` 收录月迅龙内容源码与资源装配工具。公共 SDK 扩展已合入上游，月迅使用上游的 MonsterWorldAttack 扫掠。[插件与安装说明](plugins/em037-02-lucent-nargacuga/README.md) · [在新任务中引用月迅](docs/lucent-registration.md) · [编号登记表](docs/lucent-ids.md) · [SDK PR #5](https://github.com/super-wzk/mhgu-mods/pull/5)

## 仓库组成

| 模块 | 说明 |
| --- | --- |
| [crates/mhgu-sdk](crates/mhgu-sdk/README.md) | GU 1.4 引擎绑定、动作/碰撞/资源与武器风格注册接口 |
| [crates/mhfz-sdk](crates/mhfz-sdk/README.md) | MHF-Z 极之型共用的动作游标、技能帧数补正、弹刀与表现时序 |
| [plugins/mhgu-sdk-runtime](plugins/mhgu-sdk-runtime/README.md) | 共享运行时 `mhgu-sdk.nro`，管理风格注册、扩展装备与角色存档 |
| [六种极之型风格](docs/weapon-style-porting.md#1-确认源武器和招式表) | 大剑、双剑、太刀、斩斧 F、单手剑、铳枪的动作、派生与表现插件 |
| [磁斩锤](plugins/magnet-spike/README.md) / [穿龙棍](plugins/tonfa/README.md) | 独立扩展武器（含专属装备、模型、交易、存档与动作控制） |
| [tools/mhfz-monster-port](tools/mhfz-monster-port/README.md) | 用物种配置把 Frontier 怪物原始资源和支持的行为转换成 GU ARC 与 SDK 绑定 |
| [tools/mhfz2mhgu](tools/mhfz2mhgu/README.md) | Frontier 动作、模型、粒子、音效与 HUD 资源转换工具 |

## 文档导航

- [开发指引](docs/development.md)：本地输入、构建打包、安装与验证范围
- [武器风格移植流程](docs/weapon-style-porting.md)：从源招式调查到 GU 动作、输入与表现接入的步骤
- [极吼雷狼龙独立物种](plugins/em108-howling-zinogre/README.md)：构建、测试任务与离线验证
- [边境地图插件](plugins/frontier-maps/README.md) · [场地转换工具](tools/mhfz-stage-port/README.md)
- [霸种冥雷龙独立物种](plugins/em110-supremacy-doragyurosu/README.md) · [原版逆向与移植调查](docs/doragyurosu-supremacy.md)
- [MHF-Z 怪物行为指令与 GU 对照](docs/mhfz-monster-opcode-catalog.md) · [MHGU EMC 指令目录](docs/emc-opcode-catalog.md)
- [极之型武器实现与回归](docs/weapon-style-implementation.md)：各武器的派生、槽、狩技、特效与联机实现说明
- [常见故障与排查](docs/weapon-style-troubleshooting.md)：按模块整理的常见问题、关键入口与排查方法
- [极之型缺陷跟踪](docs/known-issues.md)：待跟进事项与已修复问题归档
- [更新日志](CHANGELOG.md) · [仓库开发约定](AGENTS.md)

各武器的操作方式见对应插件 README，也可在游戏内「猎人笔记 → 武器操作指南」或暂停菜单「使用说明书」中查看。
