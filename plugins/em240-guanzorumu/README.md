# 帝征龙与卫蛇龙

任务 11023424，地图 75。普通帝征龙和四只辅助个体由同一个 em240_guanzorumu 插件注册。AI 分派见 src/ai.rs，卫蛇龙编队见 src/egyurasu.rs，抓投和超咆哮见 src/frontier_reaction.rs，粒子管理见 src/particle.rs，场景见 stage439 与 light439。

[按三龙指南准备 240 的本地输入并构建](../../tools/frontier-trio/README.md)。formation.bin 是卫蛇龙根与关节轨迹，awakened-zones.bin 是第二阶段肉质表。两份绑定和 tables.rs 与任务配置应配套。

## 回酒馆修复 03

猎人受击通过 GU 直接读取 player/mot/em240_react/0，原有怪物档案和同名独立 LMT 都要保留。移除预载及首次受击两条路径对整份 em240_00.arc 的永久注册。最后一个对应实例退出时回收插件持有的动作或声音引用。GU 已绑定的动作槽、队列中的声音、存活的粒子各自持有引用。粒子提交仍配对调用 0x3268D8 和 0x326C78。首轮报告中残留的 4368 个特效键是对照基线，未强制销毁或删减特效。
