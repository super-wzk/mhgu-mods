# 边境三龙 · Fix53

本分支取自主线 7d1a6e24，保留三个独立插件。表中编号沿用日常包。查看 [本地转换输入和安装版 SHA-256](inputs.json) 可核对每个工程对应的版本。

|物种和源码|集会所任务|地图|素材|本轮来源|
|---|---|---|---|---|
|[至天炽冻龙 em107](../../plugins/em107-disufiroa/README.md)|11023602|72 最果之地|26780–26784|Test-004、回酒馆 02、三龙装备共用入口|
|[帝征龙 em240 与卫蛇龙 em241](../../plugins/em240-guanzorumu/README.md)|11023424|75 云见砦|33087–33093|普通个体，回酒馆 03|
|[司银龙 em242](../../plugins/em242-harudomerugu/README.md)|11023367|76 迎击据点|31343–31350|HC 选招、浮空齐射和流银批处理|

[武器类别、装备号、配方和素材 ID](equipment.md)

## 重建插件

使用仓库的 Rust nightly、rust-src、ARM 目标和 cargo-forge 1.5 工具链，从仓库根目录执行。参数为对应物种的转换输出根目录，可分别指定。根目录下的 plugins 子目录按 inputs.json 的相对路径组织。仅需该物种的输入。

```powershell
python tools/frontier-trio/build.py 107 $env:DISU_INPUTS
python tools/frontier-trio/build.py 240 $env:GUAN_INPUTS
python tools/frontier-trio/build.py 242 $env:HARUDO_INPUTS
```

脚本先校验本地生成的 Rust 表、卫蛇龙队形轨迹和帝征龙分阶段肉质数据。缺少资料时应先取得匹配版本的转换输出。源码仓库不含原始客户端、反编译文本、上述九个本地生成文件、ARC、NRO、存档或安装包。仅克隆分支无法从零生成游戏资源。

构建在 target/frontier-trio 下按物种隔离。gu.patch、fz.patch 记录 Fix53 编译时的绑定差异，release.patch 仅用于帝征龙。补丁只应用在构建副本。--prepare-only 可只准备源码。生成的插件位于各自的 plugins/em编号 目录。源码应在仓库 plugins 下修改，重建时会重新复制。保留原有前置、地图、怪物资源、装备表和顺序。插件不能单独替代游戏资源。编译环境与路径可能影响生成指纹。

## 复查

1. 炽冻龙的红月、结算回村和青斩显示。确认司银龙武器不触发炽冻属性。
2. 帝征龙超咆哮及卫蛇龙抓投后中止任务，核对酒馆模型、装备、特效资源余量。连续再接一次并正常结算。
3. 同一进程接司银龙，复查扫尾轨迹、滚动、浮空流银、换区和任务返回。观察掉帧情况。

本次发布完成源码重建检查。回酒馆 03 的释放效果、流银优化后的帧耗仍待实机确认。
