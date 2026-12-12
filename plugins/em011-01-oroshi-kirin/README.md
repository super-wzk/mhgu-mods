# 冰麒麟 · Oroshi-Test-001

[编号登记表](../../docs/oroshi-kirin-ids.md) · [装配工具](../../tools/em011-01-oroshi-kirin/) · [整合包挂钩表](../../tools/em011-01-oroshi-kirin/Oroshi-Test-001.csv)

2026-12-12。独立插件 em011-01-oroshi-kirin，基于 super-wzk/mhgu-mods main b621210。运行隔离成品目录的 launch.cmd。集会所 G4★《逝于冰雾中的幻影》，龙人族老猎人，任务 10011587，古塔之巅地图 17。旧版 11587 不在这个包内。使用本包 save/save_0/system 和 mhgu-sdk-0.json，测试角色的冰麒麟、浮岳龙配方素材各 99。沿用底包 cheats/infinite-hp.txt，适合查特效与受击反应，不能用回血后的血量评估伤害。

## 分支范围

本分支提供独立内容插件、装配工具及相对 main b621210 必需的通用 SDK 接口。装备通过 SDK 的 table/equipment 扫描器登记。双剑需要浮岳龙提供的 6018、6021。游戏数据、生成资源、存档、NRO 和其他物种的工作树保留在本地。下文的 Test-001 指本地多怪物测试包。

## 基线与隔离

从黑冠 Test-001 组合取 Forge Resources、SDK 配置、边境怪物和地图、月迅、砦蟹、浮岳、黑冠。接入大海龙 Dev03 的冥海龙水战、大海龙和皇海龙，使用大轰 Test-003 资源。重新构建 SDK、水战、大轰、黑冠、冰麒麟。11 个 NRO，未装旧控制器 ABI 的八个边境武器插件。仅 data/exefs 和 data/romfs 指向原版只读输入。NRO、配置、缓存目录与存档独立，无旧 002 DLL 依赖。

## 物种和冰柱

- SPC7 注册 0x010B，原生 11 号麒麟模板第 10 行，DTI 0x1850FF8，方法表 0x17A6810 共 286 槽。SDK 分配资源行。原目录的最新 20752 字节 bin、七语任务和武器防具来自同一版。成品 FILES.json 记录 51 槽，29 私有、7 继承、15 空槽，em011_01.arc 638 项。保留第 25 槽原生列表，额外 shell01 使用 64D032B1 / 4AA69872 走 SPC7 同一缓存查询。
- GU 6FB14 原生初始化返回后按完整物种与亚种登记实例。B5F0 与 B5F4 的低 16 位都需匹配，退休通知清除实例、冻雾记录及最后一个实例的资源引用。普通麒麟继续原执行路径。
- 48C388 加载时预取，48C4F0 只对已登记实例的 7E 请求在同步创建期间替换定义，取回 GU 返回值后恢复原槽并补全。原生直发、7F 派生、D707EC 与 D748D4 的补发共用创建入口。未将 SDK 攻击句柄当作 GU 对象。D707EC 保留 14 组阵型与贴地 +150。D71E54、D748D4、D7049C 保留蓄力、前方冰爆、动作中断清理。0/1/2 子型起柱 46/36/46，寿命 360/60/106。3FBCB4 保留原生推进、预兆转主柱与判定。3FBED0 只调用，黑冠仅对其自有棘柱接管，其他对象继续 GU 碎冰和销毁。
- MSE1 统一 48C4F0、3FBCB4、70028、6FF74。水战继续由 water_outer 在本插件内部串接冥海与大海龙。SDK 用 IP 尾跳转，不另建参数栈。70028 第五参数取调用者 SP，两个 ARM 桥均转发 32 字节栈参数。原九个函数入口的前八字节均无分支或 PC 相对载入。防具三入口沿用 SDK。终版登记表见 Oroshi-Test-001.csv。

## 装备和掉落

- 编号 6049 霜尾、6050 韧霜尾、6051 刚冰角。破角条件 20 必给刚冰角，G 位剥取特上皮 70% 和韧霜尾 30%。rem_191587 韧霜尾 18%、霜尾 5%。不登记上位冰角。骑乘 50/+50/200、测试 HP/ATK/DEF 28/35/38（十六进制）与原任务一致。
- 六把武器每类 228，模型 306，独立生产。大剑 280 冰 74、片手 250 冰 58、双剑 300 冰 48 麻 18、斩斧 300 冰 58 强属性瓶、操虫棍 300 冰 47、轻弩 330。双剑左右刃与太古之龙木 6021 ×3、太古之龙苔 6018 ×6，来自浮岳龙 10011581。轻弩速射行 17/21，保留冰结与麻痹弹。麒麟 Z 剑士和射手系列 6500/6501，模型来自 379 的男女五部位，由 SDK 分配模型号。初防 124/74，孔 2/3/2/1/2，强化至 6。
- 测试存档已持有材料，首次获得素材时的解锁提示需要干净角色另测。

## 构建及验收

### 独立编译

按[仓库构建说明](../../docs/build.md)准备 Forge 与 Rust 工具链。将环境变量 MOLTEN_ZIG 指向 Zig 0.14.1 可执行文件。在仓库根目录运行以下 PowerShell 命令。已包含注册源码，单独编译两个插件无需游戏数据。

```powershell
foreach ($plugin in 'mhgu-sdk-runtime', 'em011-01-oroshi-kirin') {
    Push-Location "plugins/$plugin"
    try {
        cargo forge build --release
        if ($LASTEXITCODE -ne 0) { throw "Build failed for $plugin" }
    } finally { Pop-Location }
}
```

SDK 在 Forge 初始化时发布 MonsterSharedEntries（MSE1）和 MonsterRetire（MRT1）。MSE1 在首个订阅者接入时安装，后续订阅者接收上一层续行。MRT1 仅调用匹配物种的清理回调。合包时水战、大轰龙和黑冠龙须使用同一版共享入口，避免旧版各自安装同址挂钩。仅替换单个 NRO 无法更新其他插件的入口。

### 资源与本地整合

- [overlay.py](../../tools/em011-01-oroshi-kirin/overlay.py) 从已验收的 oroshi-next/runtime 增量生成插件注册源码、仓库上一级的 overlay/romfs/nativeNX 和 FILES.json。以 OROSHI_LAB 指定本地 port-lab 根目录，默认取仓库上两级。需要相应的 oroshi-next、molten-sdk-20261212 中的 package.py、abyssal-water-sdk-20261211 的 GU main.elf、vendor/MHGU-DE-upstream 的转换工具及 GU 原版资源。生成后再构建。成品的 52 个资源文件已逐个与 Test-001 对照。
- 工房读取 table/equipment/weapon/oroshi 和 table/equipment/armor/oroshi.json。装配时保留 table/item、table/quest、私有模型及声音，NRO 安装在该模组的 romfs/nativeNX/plugins 下。避免与旧 002 同时加载。
- build.ps1、hooks.py、profile.py 用于已有的本地多怪物整合环境。hooks.py 需 Dev03、黑冠与旧版入口登记表。profile.py 依赖大海龙 Dev03、黑冠 Test-001、大轰 Test-003、对应共存版 NRO 和本地装配工具，仅创建新测试目录。launch.cmd -CheckOnly 和追加 -SdkLast 仅校验文件、存档路径及加载顺序。

### 实机路线

实机先看普通麒麟和冰麒麟的模型、音乐、冰雷隔离，再看长排、冰爆、冻雾、碎冰和骑乘打断恢复。查破角、结算、工房与穿戴，最后中止重进，轮换冥海龙 10011582、大海龙 10011586、皇海龙 10011583、大轰龙 10011375、黑冠龙 10011585。游戏由玩家启动。
