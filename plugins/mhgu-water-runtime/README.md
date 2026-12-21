# mhgu-water-runtime（水战公共框架运行时）

[水战四怪编号总表](../../docs/sea-dragons-ids.md) · [公共接口 crate](../../crates/mhgu-water-api/src/lib.rs) · [水战内容插件](../em046-02-abyssal-lagiacrus/README.md) · [运行时挂钩表（121 处）](../../tools/em046-02-abyssal-lagiacrus/hooks/water-wr06ab-runtime-hooks.csv)

本插件发布独立的水战框架 NRO（编译输出 `mhgu_water_runtime.nro`，模组内安装名 `mhgu-water-runtime.nro`），不包含具体怪物物种 ID 或怪物控制器。当未加载任何水战内容插件时，仅发布 `mhgu::WaterRuntimeV1` 与 `mhgu::WaterCpuBridgeV1` 服务，不安装全局 GU 挂钩。

## W01 陆地任务的怪物调度

已确认的非水战任务在角色 3 至 9 的物理入口恢复原调用现场，直接转到 Forge 保存的原函数跳板。七处入口覆盖受击完成、AI 调度、目标指令、伤害、动作播放、坡面朝向和目标刷新。后续层回调、猎人控制、资源、镜头与清理继续使用原有路径。挂钩位置与 SDK 接口不变。

只有在核心已就绪、主线程、任务编号与实时描述符一致，且任务和逻辑地图均未登记为水战时才走直通路径。旧混合任务 11503 仍走水战分派。已登记水战的加载、转场和暂时离水不依赖地图 ready 标志。

验证时保留原有加载顺序。先在霸种冥雷龙任务检查索敌、连续出招和受击恢复，再从大海龙任务回村后重进。另检查冥海龙、皇海龙和炼黑龙的开场、水陆切换与退出。

## 职责与 WR06-AB 成果

1. **猎人水战核心**：托管官方 `HCM1` 独立控制器 `SWIM`（组 `M062`，槽 `0x81E0`），完整支持 12 种原生水战武器动作、水陆切换、游泳、受击/防御/气绝与水下猫车恢复（WR04-r2）、音频读取顺序及轻重弩回退修复。
2. **唯一共享入口与路由安装方**（`native/water_shared_sites.c`）：
   - **14 个 R3 共享函数链**（Layer 0 炼黑龙 → Layer 1/2 双海龙/冥海龙 → Layer 3 猎人水战 → 末端原生仅执行一次），含 **WR06-A1 移交的唯一 `0x004A1C84` 弹体工厂绑定入口（Role 13 `ShellBind`）**。
   - **1 个 R4 壳体资源路由**（0x0048C5E8）。战斗曲由内容插件注册 BBG1，运行时不发布音乐服务。
   - **2 个过场镜头事件观察点**（`0x0001C4AC` `LR=0x21B08`、`0x0001E95C`，保持 `0x21A90` 重编译兼容砦蟹）。
3. **WR06-AB 猎人弹体私有虚表（消除 8 个全局挂钩）**（`native/hunter_bridge.c`）：
   - 通过 `0x4A1C84` Layer 3 在原生绑定执行一次之后、槽 79 初始化之前按对象独立绑定 82 槽私有虚表（含 2 字 RTTI 前缀）：
     - **A2 大锤锤波 + 狩猎笛音波**（family 36，`0x0175FF94`）：撤除 `0x46991C`、`0x469A18`。
     - **B1 斩斧属性解放弹**（family 46，kind 3/5 本地与远端，`0x01760E4C`）：撤除 `0x474A2C`、`0x474D90`，析构/失败清除 `+0x15A4` 标签防对象池串用。
     - **B2 弓直射与曲射父箭**（family 52，`0x01761870`）：撤除 `0x4784B8`、`0x47957C`，保留 `0x168E98` 原时序。
     - **B3 弓曲射子弹**（family 53，`WATER_BOW_ARC_CHILD`，`0x01761A08`）：撤除 `0x47BBD0`、`0x47BF88`，独立于父箭寿命。
   - 保留 `0x01761BA0` 公共清理补丁与峯山 CL03 `0x004A18B4` 公共析构链。
4. **121 处全局挂钩和 16 个猎人弹体私有槽**。主线 906780cd 的 room::interpolate 独占 0x2806E0。生成器只移除该入口的 timed_hook 登记。0x29BFEC 继续判断本地游泳和有效水战远端，未接管时调用入口一次，续 0x29BFF4。

## 构建与安装顺序

使用仓库根目录下的统一脚本可一键干净构建双 NRO（详见 [内容插件 README](../em046-02-abyssal-lagiacrus/README.md)）：

```powershell
.\tools\em046-02-abyssal-lagiacrus\build_water.ps1 `
  -GuMain <path-to-extracted-gu-1.4-flat-main> `
  -Zig <path-to-zig-0.14.1> `
  -Toolchain <path-to-armv7-toolchain>
```

安装加载顺序必须保证：`0-mhgu-sdk` → `7-mhgu-water-runtime`（`mhgu-water-runtime.nro`）→ `9-em046-02-abyssal-lagiacrus`（`em046_02_abyssal_lagiacrus.nro`）。
