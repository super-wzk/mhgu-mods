# mhfz-stage-port

将 MHF-Z 场地包（当前支持古迹营地 `stage/st460.pac` 与主战斗区 `stage/st461.pac`）转换为独立的 MHGU 1.4 自定义地图资源包（边境移植约定 `m70`–`m89`，默认 `MapId = 70`，即 `m70`），供 [mhgu_sdk::stage](../../crates/mhgu-sdk/src/stage.rs) 运行时直接加载。

底层二进制编解码全部构建在类型化库之上：
- [mhf-resource](../mhfz2mhgu/crates/mhf-resource)：解析 MHF-Z 场地表（`stage::StageTableEntry`）、`StagePac`、地面与墙体碰撞网格 `hits::Hits`（40 字节头 + 56 字节三角面）、`dat/map.txb` 原版小地图包（`stage::read_map_txb_png`）、`Entry[31]` 的 `NsoBundle`、`NsoArchive`（含 20 字节 `[0xff..0xf0]` 分块符号链接与分块类型列表解析）与 `NsoMeta`（`meta.obj` 68 字节子对象变换、广告牌/隐藏/样条动画/无光照/加法混合/UV 滚动与翻页标志、`uv_period`（`+40/+42`）、`alpha_ref`，以及 `c1` 变换关键帧 `NsoTransformKey`、`c2` 色彩关键帧、`c4` 天气事件轨解析），以及 FMOD `Material` 色值/贴图槽访问器与切线向量 `Attribute12`（`tpn_vec`）定义。
- [mhgu-resource](../../crates/mhgu-resource)：编码与往返校验 MHGU 场景碰撞 `sbc`（`SBC\xff` `2015021600`，顶层 `BVHC` QBVH + 单/多对象二维 `grco` 网格 + 可开关 `group_id` 对象组 + 多行地面材质 `StageAttr`）、场景元数据 `stage`（`SIS\0` v6 出生/营地交互/换区门、`rAreaInfo` v1.1、`rSetItemData` v1.0、空 `RPP\0`/`WAY\0`/`IPS\0`/`IPL\0`）、带顶点色静态模型 `model::static_stage_colored`（`IANonSkinBC` 24 字节顶点）、有限级 mip 图集纹理 `tex::rgba8_mip_limit` 与双材质类场景材质 `mrl::encode_stage`（受光 `MaterialStd` `0x5fb0ebe4` + 无光照 `MaterialConstant` `0x23823d1b`，严格写入硬件 `BlendState` / `DepthStencilState` / `RasterizerState`，并通过 `mrl::StageUvAnim` 生成指向 `CBMaterial` `0x6c801214`、`target = 0x85008d01` 的原生 MRL v0x22 UV 滚动/步进翻页动画块）。

## 用法

生成包含古迹的 Forge 地图模组时，使用[边境地图打包入口](../../plugins/frontier-maps/README.md#构建与安装)。以下命令单独转换地图资源。

在仓库根目录执行：

```sh
cargo run --release --manifest-path tools/mhfz-stage-port/Cargo.toml -- \
  --dat "$MHFZ_DAT" \
  --romfs "$MHGU_ROMFS" \
  --output path/to/romfs/nativeNX \
  --map-id 70
```

运行单元测试：

```sh
cargo test --manifest-path tools/mhfz2mhgu/crates/mhf-resource/Cargo.toml
cargo test --manifest-path crates/mhgu-resource/Cargo.toml
cargo test --manifest-path tools/mhfz-stage-port/Cargo.toml
```

## 古迹（`st460` + `st461` → `m70`）转换要点

1. **纯平移对齐（保持原始罗盘方向）**
   - 0 区营地（`st460`）整体平移 `(-11250, 0, -11000)`，保留东侧帐篷/补给箱与西侧双火把峡谷出口，并使西侧出口完整落入 `m70a00dn` 局部小地图画布。
   - 1 区战斗区（`st461`）整体平移 `(-8044, 0, -8600)`，使圆形遗迹中心落在 `(0, 0, 0)`；猎人入场点位于南侧 `(-64, 0, 1925)` 面向正北 `-Z`（`0x8000`），极吼出生点位于 `(0, 0, -800)`。

2. **子对象变换、白昼天气筛选与外围完整石柱还原**
   - 原版 `st460`/`st461` 的 `Entry[0]` FMOD 仅为 `y = -20000` 的占位单三角面，真实场景全部位于 `Entry[31]` NSO 场景包（营地主包 `0x0634`、战斗区主包 `0x0635` 及外围六根完整遗迹石柱实例 `0x0636`、`0x0637`、`0x0638`、`0x0639`、`0x0660`、`0x0665`）。
   - 解析 `NsoMeta` 的 `c2` 色彩轨与 `c4` 天气时段事件，按白昼默认槽位 `Slot 1` 求值每个子对象的初始 RGBA 倍率：自动跳过夕阳、夜晚、暴风雨与灰色备用天穹（默认 `color_track = 1, alpha = 0`）避免叠层 Z-fighting，仅保留白昼蓝天渐变天穹与日间云海。
   - 按 MHF-Z `sub_81F60B18`、`sub_81F51266` 与 `sub_81F555BC` 烘焙每个子对象的局部平移/缩放/欧拉旋转与 NSO 摆放偏移：跳过隐藏对象、普通相机朝向广告牌（日轮光晕与静态灯笼光晕等）、未摆放的原点特效模板（`flags & 0x4c000`）以及带 `c1` 位移/旋转轨的动态翻页对象（如 1 区绕飞海鸟 `st461 sub[32..34]`，因 GU 静态地形无骨架动作）；保留并还原全套原生 `MRL v0x22` 运行时动画：
     - **0/1 区连续流水、急流、浪花与远景薄雾滚动**：按 MHF-Z `sub_81F58A54`（`+40/+42` 有符号 `uv_period`、`60Hz` 时钟与 GU `cUnit::mDeltaTime` `1:1` 对应）编码 `interp = 1` 线性 UV 轨（`target = 0x85008d01`）。双轴周期优先取整数最小公倍数（如 `st460 sub[36]` `(2000, 5000)` → `(10000, +5, +2)`），最小公倍数过大时取互质整数近似循环保持无缝衔接（如 `st461 sub[37]` `(25536, -30000)` → `(179376, +7, -6)`）；`MatKey` 将 `uv_anim` 纳入去重键，确保 `st461` 共用 `m70` 的水面三层保留各自流速与方向。
     - **0 区 4×4 步进翻页**：静态水面波纹（`st460 sub[38]`，周期 `64`）与西侧走廊 8 盏火把火焰（`sub[80..87]`，周期 `32`、相位种子 `0/4/10/6`）由原版垂直广告牌转为正交交叉双面片（`X`-quad）后接入 `interp = 0` 的 16 键步进翻页轨，贴图按单格分辨率限制 mip 层级以免相邻格颜色渗色。
     - **0/1 区单调云海漂移**：检验云海（`st460 sub[1]`、`st460 sub[2]`、`st461 sub[1]`）的 `c1` `rotY` 角度周期与水平环线 `dU/dφ` 单调一致性，无接缝地转为等效 `delta_u = -1` 线性飘动（营地双层视差云 `21250`/`8571` 帧/圈、战斗区 `20000` 帧/圈）。

3. **顶点烘焙色、主地面深写分离与由远及近绘制序**
   - 按 `RenderingBlock` 的 `COLOR_SOURCE_WORD` 选择顶点色源：`0` 读取 `Component::Colors`（`0..=255`），`1` 取材质 `diffuse_rgba`；两者均乘以 `NsoMeta` 白昼 `Slot 1` 色调与透明度衰减，UV 直接使用源坐标（`V = 0` 对应天顶与贴图首行）。无纹理槽位的 FMOD 材质（如 `st461` `MAT[30]`、`st460` `MAT[64]`）自动绑定 4×4 纯白不透明贴图，避免误绑 0 号镂空图。
   - 地面、山壁、营地设施与石柱使用受光 `MaterialStd`（`0x5fb0ebe4`）+ `BSSolid`（`0x62b2d186`）+ `DSZTestWrite`（`0xb81391b9`）。对于以不透明顶点为主的底座网格（`a >= 245` 顶点占比 `>= 85%`，如 `st461` `sub[39]` 主地面 91.6%），按条带逐条分离：全部不透明的内部地面条带进入 `tier = 0`（写深度、不偏置），仅边缘 `a < 245` 淡出条带及贴图柔混材质拆入近地透明层，防止深渊远景谷底反向覆盖主地面；本身为半透明叠层贴花的网格（不透明顶点 `< 85%`，如 `sub[40..43]`）整组保留在透明层避免与 `y = 0` 主地面 Z-fighting。
   - 透明队列严格按由远及近分档（`tier = 2` 远景云海、远山与外围深渊谷底先于 `tier = 3` 场内近地地面贴花、流水波沫与交叉火把火焰绘制）；带边缘抗锯齿的草木花叶贴片（半透明像素占比 `< 20%`）保持受光 `Cutout`（`BSSolid` + `DSZTestWrite` + `RSMeshCN` `0x923331d0` + `0x8d908000`）；连续流水/浪花层（`flags & 0x0380`，稀疏波沫 `> 1%` 即触发平滑混合）与地表过渡贴花使用受光 `BSBlendAlpha`（`0x23baf188`）+ `DSZTest`（`0x7d2f61bb`，关深度写入）+ `RSMeshCN`（`0x8f900000`）并赋予 `0.5 + 0.35 * rank` 高度偏置；近地平面水波高光（`st460 sub[38]`）与走廊火把火焰（`sub[80..87]`）保持加法混合（`BSAddAlpha` `0xd3b1d18e`），其中平面水波同样赋予近地高度偏置防闪烁；`alpha_ref > 0` 但贴图不透明的河床保持 `Opaque`。
   - 白昼主渐变天穹（跨度 `> 50000` 且近单点 UV）使用无光照 `MaterialConstant`（`0x23823d1b`）+ `BSSolid` + `DSZTestWrite` + `RSMeshCN` + `SSAlbedoMapClamp`（`0x92388223`）作为 `tier = 1` 不透明背景写入深度；第 3 层云海（半透明像素 `> 20%` 或顶点渐隐）与加法光束（`BSAddAlpha` `0xd3b1d18e`，`dst_blend == 1` 或 `src == 1 && dst == 1 && blend_op == 0`）使用 `MaterialConstant` + `BSBlendAlpha` / `BSAddAlpha` + `DSZTest` + `RSMeshCN`，环绕云穹保留 `SSAlbedoMap` 水平平铺避免极点接缝拉扯。

4. **五路碰撞、动态可破坏场景对象、营地交互与 MHF-Z 原版小地图**
   - 对含有可破坏结构分块（`chunk 13`）的 NSO（古迹 1 区六根遗迹石柱 `0x0636`、`0x0637`、`0x0638`、`0x0639`、`0x0660`、`0x0665`）进行通用动态破坏映射，不再烘焙进静态地形：
     - 将每个 `chunk 13` NSO 单独导出为以自身 XZ 中心为原点的 `m{id}a{area}d-k{k:02}m01`（`MOD`/`MRL`/`TEX`）及配套 `m{id}a{area}d-k{k:02}` SDL（放入 `m{id}d.arc`），并在 `loc/arc/stage/map_com/m{id}.arc` 写入 `table\stage\kowareObjData\m{id}d`（`0x02dd067f`，每根 `hp = 200`）；`mhgu-sdk-runtime` 自动为自定义地图加载 `-k05` 起的多余可破坏对象槽位。
     - 为每根石柱提取水平 XZ 凸包并挤出外向墙体与相机碰撞（`y = -200..1200`），作为独立的可开关 `SBCInfo` 对象组（`group_id = 1..=N`）写入 `-a-w00`、`-a-w00-shell` 与 `-a-cam`；泛洪地面时不将可破坏柱体计入永久边界墙，保证柱体破坏后 `uKowareObj` 关闭对应碰撞组且原柱底地面保持可行走。
   - 先对可行走地面与永久腰部高度墙体执行连通域泛洪（剔除围墙外地板与深渊兜底面），据此裁剪 `-a-g00`（永久地面 `0x02000000` + 石/土/草/木四档脚步材质）、`-a-g00-shell` 与 `-a-cam` 的地面三角面（剔除 `y < -500` 的外围深渊面及围墙外地表），并测量 0/1 区可行走世界包围盒；同时输出含永久墙体（`group_id = 0`）与可破坏柱体组的 `-a-w00`、`-a-w00-shell` 及 `-a-cam`（`surface_attr = 0x100`），保证 `floor_at` 与角色落点不会落到场外。
   - `m70a00d-info`（`SIS\0` v6）以 `snap_floor_y` 将营地互动柱体锁定在 `y = 0` 可行走地面（避免误吸附到 `y = +183.25` 箱盖碰撞面导致站立地面无法交互），并取足够越过箱体碰撞围栏的触发半径：帐篷内床铺 `(1230, 0, -1820)`（`r = 230`）、东侧蓝色支给品箱 `(1710, 0, -735)`（`r = 280`）、西侧红色纳品箱 `(595, 0, -740)`（`r = 280`）。西侧峡谷出口沿封口墙 `w[0]`（原始 `(6968, 10840)..(7558, 13030)`）墙前 `200` 单位等距布置 4 个重叠步行换区柱体（`header = 0`、`r = 520`、`h = 800`），触发前沿落在第二对火把口并无缝覆盖全走廊宽度，避免需贴死封口墙才换区；`m70a01d-info` 设为单向跳入首领场（无换区出口）。
   - 直接从 `$MHFZ_DAT/map.txb` 读取原版古迹小地图 PNG（成员 `58`，即 Vita `unk_8258A420[97]`），提取 0 区营地岛与 1 区战斗区圆台像素包围盒，按 `camp_grid`/`arena_grid` 世界包围盒反推源像素比例并自动计算不重叠的 `rAreaInfo` 总览偏移，以预乘 Alpha `3×3` 超采样分别生成七语言总览 `map70dn`（完整保留通道与单向箭头）、`m70a00dn`（仅裁剪营地并叠加床铺/支给箱/纳品箱标记）与 `m70a01dn`（仅裁剪 1 区绿地与 `"1"` 标牌），精确对齐 MHGU `dword_18977A8[2 * 16]`（半跨度 `15000`）与 `DEC[16]`（0 区 `2.8×` 偏移 `(+20, +16)`、1 区 `1.9×` 偏移 `(+4, +8)`）；同时隐藏七语言 `.gui` 模板中禁足地残留的淡黄色区域高亮椭圆，重定位 `m70d-item.mrl`、BGM 与区域环境音内部路径，并剔除禁足地固定镜头轨（`0x6b41a2f9`）。
