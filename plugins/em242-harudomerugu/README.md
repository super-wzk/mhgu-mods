# 司银龙 · 操纵万物的银朱之龙

任务 11023367，迎击据点 76。此版保留 HC 分派、浮空流银齐射、换区、部位状态和近身扣血，关闭城防耐久。检查 src/combat.rs、src/pac.rs、src/silver.rs、src/passage.rs 和 src/lib.rs。四把武器的青斩判别由 em107 的共用入口提供。

[按三龙指南准备 242 的本地输入并构建](../../tools/frontier-trio/README.md)。使用当前绑定时须配套同版 ARC。若从优化前的本体档案和绑定转换，可运行以下命令，输出目录必须尚未存在。

```powershell
python tools/frontier-trio/silver.py em242_00.arc em242_00.bindings.rs silver-output
```

脚本按关节将 308 个显示窗口合为 28 组，每组保留 11 个发射器，同步更新六条路由。代码内的地面流银路由也采用合并后的数量。禁止对已优化的资源再次合并。
