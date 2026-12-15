# G★4 接近！岩山龙

[完整编号、模型与生产配方](../../docs/ashen-lao-ids.md) · [砦蟹共用编号](../../docs/shen-gaoren-ids.md)

本分支以砦蟹分支 7d1b991 为基点，与 BBG1 All-02 使用同一套 906780c SDK。沿用 [砦插件](../../plugins/em019-02-shen-gaoren) 的加载位，在该插件中登记岩山龙。资源目录 19-ashen-lao 没有第二份 NRO。

| 项目 | 分配 |
| --- | --- |
| 任务 | 11003127，hub 14，m51 昼，营地出发 |
| 物种 | 0x090C，继承 GU 老山龙 0x000C，图标 10050 |
| 砦蟹 | 10011580，0x0213 |
| 素材 | 20489、20490 |
| 工房 | w01、w02、w04 各用 232，只保留终阶 |
| BBG1 | 0x9F8 行军，0x9F9 五区，0x9FA 五区触发原生类型 32 命中后 |

## 入口与兼容性

- Rust 的 ashen.rs 登记物种、资源、图标与战斗音乐。native/ashen_route.c 只替换 090C 的实例表九个槽。GU 负责动作播放、硬直、死亡和背部随动。
- 旧砦设施同时识别砦蟹和岩山龙任务。地图只由砦插件提供。共享 m51d.arc 移除四区两条宿主树干 SDL，其余 97 项保持。原生 m26 沿用原资源。
- 砦插件的 42 个全局区间不变。SDK 独占 0x3A3874 与 0x4E60D4，私有 +0x98 在记录命中后尾跳原生 D7B314 一次。没有新增公共挂钩。保留 All-02 的水战查询修复。
- 合入版本共 28 个 NRO、1 个 SDK、773 个区间。首次合入的砦插件 SHA-256 为 8de144d93978766ae3d42f6ae62d4dd7078d5bb6d7f11826aa6329363bdb8251。

## 初次合入

需在本地备好已装配的岩山龙 BBG1 测试目录和原 All-02。Python 3.11 以上。第一条检查挂钩表、编号、曲号、共享文件版本及源文件指纹。第二条执行原位合并。备份目录须为新路径。

```powershell
python merge_all02.py $AshenSource $All02
python merge_all02.py $AshenSource $All02 --install-with-backup $Backup
& "$All02/launch.cmd" -CheckOnly
```

合入前后按工作区挂钩表流程做整组替换预检和实际装载指纹核对。安装只写资源、加载顺序、启动检查和清单。存档、设置、游戏原始数据及其他插件不参与复制。已装入岩山龙的版本直接更新。

## 后续开发

1. 在 plugins/em019-02-shen-gaoren 使用原工程 Forge 工具链，SHEN_ZIG 指向 Zig 0.14.1。运行 cargo forge build --release。合包只保留这一份砦插件。
2. ASHEN_WORKSPACE 指向本机 port-lab 下的岩山龙工作目录。stage.py 由该目录定位工作区根和 All-02。update_intro.py 更新插件和镜头，update_quest.py 更新委托与图标，ashen_bgm.py 从 GU 的 507 至 509 构建私有 STQR。ashen_gear.py 装配装备，frontier_skin.py 装配模型。
3. 资源工具依赖本机已有的 FU 光盘读取工具、GU 与边境导出、图标、研究表、BBG1 冥海龙装备辅助工具及平衡对照。可选的 gear 和 model-check Rust 源码按原目录结构放入 ASHEN_WORKSPACE 后运行，依赖同级 bbg1 与 abyssal-water-sdk-20261211 的本地转换器。仓库不分发这些输入、游戏资源、生成资产或存档。
4. verify.py 使用同一工作区的原表、研究结果、成品 ELF 和装载清单核对资源、场景与 ABI。更新装载指纹并运行 launch.cmd -CheckOnly 和挂钩表核对。游戏由测试者启动。
