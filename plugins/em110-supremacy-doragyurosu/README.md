# 霸种冥雷龙

MHGU Switch 1.4 的独立大型怪物 `em110_09`，源为 MHF-Z 物种 95、任务变种 9。集会所有三个禁足地讨伐任务，随同星级的天廻龙任务开放。

| 集会所 | 任务 ID | 对应的 GU 解锁任务 | 血量 | 全体防御倍率 |
| --- | --- | --- | ---: | ---: |
| 下位 ★3 | `11000008` | `10334` | 5,904 | 1.00× |
| 上位 ★7 | `11000009` | `10701` | 10,872 | 0.90× |
| G★4 | `11000007` | `11408` | 18,000 | 0.70× |

基础血量设为 7,200，三档任务体力倍率和全体防御倍率与同位阶的极吼雷狼龙一致。三档各自使用对应位阶的补给，均可触发霸种觉醒。主报酬和剥取素材沿用同一套 MHF-Z 霸种素材表。

## 构建与使用

在仓库根目录运行。将 `MHGU_ROMFS` 指向含 `nativeNX` 的 MHGU 原始 RomFS，`MHFZ_DAT` 指向 MHF-Z 的 `dat`。转换使用仓库内的 `mhfz/eboot.bin.elf`，也可用 `--vita` 指定。

```sh
python3 plugins/mhgu-sdk-runtime/package.py
python3 plugins/em110-supremacy-doragyurosu/package.py "$MHGU_ROMFS" --dat "$MHFZ_DAT"
```

将运行时的 `plugins/mhgu-sdk-runtime/dist/mhgu-sdk` 与怪物的 `plugins/em110-supremacy-doragyurosu/dist/em110-supremacy-doragyurosu` 作为两个模组目录加入 Forge 运行环境。两者须一起加载。村庄与集会所中的 GU 原有任务保持各自的任务 ID。联机测试时每位玩家都要加载同一套模组文件。

使用仓库整合包时可追加 `python3 tools/package_release.py --include-supremacy-doragyurosu`，霸种资源写入 `2-frontier-monsters/`。

霸种在体力进入原版整数百分比阈值后倒地，短暂停顿后伴随龙属性判定起身。觉醒后的蓄积会增加攻击倍率，并随时间恢复。每次有效命中可独立压低蓄积。发怒时身体两处会间歇放电，断尾后尾尖不再放电。霸种按视野、近距感知和命中累积的仇恨选择同区猎人。猎人在背后时，转身招式会分段转到起手时锁定的方向。悬停时目标离区会停止追转。战斗包含六连雷球、地走雷和悬停俯冲。切断尾部后可剥取一次，击杀后可剥取本体三次。

打包按 MHF-Z 物品 ID 从 `mhfdat.bin` 取 16 项素材的日文描述，保留旧称和换行，去掉原作颜色标记。简中、繁中和英文描述均按原文翻译。

## 验证

```sh
.venv/bin/python plugins/em110-supremacy-doragyurosu/tests/verify_port.py "$MHGU_ROMFS"
```

回放使用成品任务与敌人 ARC、新版 SDK 和怪物 NRO。它核对三档任务的 GU 柜台分类、解锁条件、实际血量与全体防御倍率、讨伐目标和报酬，以及 40% 整数觉醒边界、起身的命中与蓄积变化、视野与高差、仇恨换目标、目标离区、背后转身、按攻击者分别闪光、第三次硬直的倒地方向、三轮片段 140 的判定、片段 119 和 120 挂点电弧、发怒放电挂点、六连雷球的逐刻位移和触地、非持有端雷球与地走雷的特效提交、觉醒招式、飞行与坠落、断尾和剥取分布，以及讨伐结算和本体剥取。实机渲染、完整狩猎和联机仍需验证。原版证据和 GU 适配见[移植调查](../../docs/doragyurosu-supremacy.md)。
