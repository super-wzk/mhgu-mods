# mhfz2mhgu

转换 Frontier 武器的动作、粒子、音频和 HUD，供 GU 1.4 风格插件打包使用。七把武器各自包含 `feedback.vib`，其中的三种手柄波形按 FZ 原版的强度和持续时间生成。CLI 还支持检查 PAC、导出通用模型和动作，以及构建包含外观资源的 ARC。

```sh
cargo run --release --manifest-path tools/mhfz2mhgu/Cargo.toml -- --help
cargo test --workspace --manifest-path tools/mhfz2mhgu/Cargo.toml
```

`effects` 模块也供[怪物转换器](../mhfz-monster-port/docs/presentation.md#粒子与原生回调)使用，可将 Frontier 发射器、粒子网格及纹理写成 GU PEL、EFL 及其依赖。特效网格省略 FMOD 渲染参数块时，导出为线性过滤、重复寻址的 GU 材质。

`sound::MonsterRequests` 解码共用请求表，在各怪物 SNP 中定位唯一有效的程序并按音符查找音区。每条波形按自身采样率编码为 GU 单声道 DSP ADPCM，同时生成 SBKR 和 SRQR。极吼的私有路径、绑定和原版触发时序见[怪物音效](../mhfz-monster-port/docs/presentation.md#怪物音效)。

武器构建使用各插件的打包脚本，输入为 Frontier 的 `dat` 目录及 GU RomFS。见[开发指引](../../docs/build.md#本地输入和构建)和[武器风格移植流程](../../docs/reference/weapon-runtime.md#动作资源与时序)。

[mhf-resource](crates/mhf-resource) 读取 Frontier 的 PAC、模型、骨架、动作、场地表与 NSO 场景包（`stage`）及场地碰撞（`hits`）。[mhgu-resource](../../crates/mhgu-resource) 读写对应的 GU 资源（含任务二进制编解码 `quest`、场景碰撞 `sbc`、场景元数据 `stage` 及带顶点色静态场景模型/材质编码）。工具使用本地游戏输入，生成物由调用方指定输出路径。独立场地移植见 [mhfz-stage-port](../mhfz-stage-port/README.md)。

## 主要子命令与模块

| 子命令 / 模块 | 用途 |
| --- | --- |
| `weapon-model` | 从 MHA 武器包按成员名取出 PAC，将 FMOD/FSKL/贴图转为 GU 的 MOD/MRL/TEX。 |
| `magnet-spike-icon` | 从 `mhf.bin` 导出磁斩锤 64×64 武器图标 TEX。 |
| `magnet-spike-battle` | 导出磁斩锤动作/武器 ARC、HTS、音效表 `frontier_ms_sound.flse`、状态表 `magnet_spike.fmsa` 及粒子路由。 |
| 通用武器转换（`src/hunter.rs` 等） | 导出各极之型武器动作、音效、粒子、HUD 与 `feedback.vib` 手柄震动波形。 |

`weapon-model` 从 MHA 武器包按成员名取出 PAC，将 FMOD 网格、FSKL 骨骼和原贴图转换为 GU 的 MOD、MRL 和 TEX。磁斩锤打包脚本提供资源路径与材质模板。[磁斩锤构建](../../plugins/magnet-spike/README.md)

## 各武器的转换依据

- [磁斩锤的动作、贴图和音库](../../plugins/magnet-spike/docs/implementation.md#模型音库与粒子产物)
- [穿龙棍的循环与握把](../../plugins/tonfa/docs/implementation.md#动画转换)
- [铳枪的炮击与声音](../../plugins/gunlance-extreme/docs/implementation.md#转换产物)
