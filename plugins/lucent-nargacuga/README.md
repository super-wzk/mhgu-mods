# 月迅龙内容插件

使用 mhgu-sdk 的既有物种、地图、任务、素材和装备接口，并依赖精确斩味、MRW1 报酬和 MPJ1 弹体三项公共扩展。注册机制见 [接入说明](../../docs/lucent-registration.md)。

## 本地输入

- 原月迅项目源仓库（提交 e9b480b321928d18a80a2eca81f3fb261d0c3a64），用于复用 ARC 与武器数据转换工具。
- GU 原版 nativeNX、正式 V4 nativeNX、正式 MT022 月迅载荷与图标 PNG。
- Rust nightly、rust-src、cargo forge、Zig 0.14.1、Python（numpy、Pillow）和构建工具链。

在仓库根目录运行 `tools/lucent/build.ps1`。参数 `-SourceRepo` 为原月迅源码根目录，`-Native` 为正式 V4 nativeNX，`-Romfs` 为原版 nativeNX，`-Mt022` 为发布载荷，`-Icon` 为 PNG，`-Output` 为新输出目录。按本地工具链设置 `-Python`、`-Zig`、`-ToolDirectories` 和 `-HostLinker`。

脚本生成注册数据、转换图标、构建 SDK 与月迅 NRO 并装配资源。资源来源和 SHA256 保存在输出目录 assembly.json。

`tools/lucent/prepare_runtime.py --help` 提供独立运行目录及测试存档装配参数。安装只需统一 SDK、月迅插件及其配套资源。

## 验收

dev12 的 SDK 及月迅构建、配套资源与独立入口已经完成。玩家已反馈当前候选可用。完整战斗、捕获及部位报酬、工房、保存重载及与边境内容共存仍按对应实机路线记录。混合移植怪任务另行接入，MT023 保留。
