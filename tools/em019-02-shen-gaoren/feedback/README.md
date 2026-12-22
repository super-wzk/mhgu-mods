# Fix53 砦蟹音效、倒伏与震地

在仓库根目录运行。需要 Python、Zig 0.14.1 和自备资源。下列变量均指向本地输入。

- SHEN_FU_INPUT 指向美版 ULUS-10391 提取目录，包含 em55.ovl、game_task.ovl、snd_em55.phd、snd_em55.bd、snd_em55.tsb。
- SHEN_AUDIO_TOOLS 指向包含 snd4u2gu.py 和 arcpack.py 的 MHGU Definitive Edition 工具目录。
- SHEN_FIX53_ARC 指向改动前的 Fix53 砦蟹 romfs/nativeNX/arc，须有 enemy/em019_02.arc、stage/m51d/a01.arc 和 a05.arc。
- SHEN_YAMA_ARC 指向同版本浮岳龙的 em019_03.arc。SHEN_ZIG 指向 zig.exe。

只编译插件时，先运行 python tools/em019-02-shen-gaoren/feedback/schedule.py 从本地 em55.ovl 生成 native/stage-m3a/shen_se.inc，再走原插件编译步骤。生成表不入库。

重新制作匹配资源时依次在本目录运行 python impact.py 和 python assemble.py。前者输出倒伏与旧砦环境音修订，后者合入砦蟹专用声音、六组震地判定并重建动作事件表。结果在仓库的 target/shen-feedback 中。将根部 em019_02.arc 用作最终怪物档案，配套 stage/m51d 下的两份档案。enemy 子目录仅为中间输入。不得只换插件而漏掉对应资源。

原版 807 条分派中，38 个已接动作使用 732 条。保留 GU 公共请求和任务音乐，长音按开始帧提交。震地参考原版 09D1E7E0 与 09D1E988，通用攻击 9 的威力为零，半径为 500。GU 挂脚球和原版地面投影在坡面边缘可能有差异。请复查踩踏、倒伏、结算重进及旧砦声音。
