# 第一大关

在 Windows 下双击工程目录里的 `PlayChapter1.bat`，或在 UE 5.9 里打开 `L_Intro` 并从 Player Start 开始播放。启动脚本先编译再运行，默认使用 `D:\UE_5.9`，也可设置环境变量 `UE_59_ROOT`。每次从序章开始新一轮游戏，退出后不保留跨地图进度。

## 游玩顺序

| 顺序 | 玩法 | 地图 | 前往下一站 |
| --- | --- | --- | --- |
| 01 | 三角光口 | `L_Intro` | 调整开口，穿过光门 |
| 02 | 玻璃与格栅 | `L_LabCorridor` | 打通玻璃门，拉开格栅并穿过 |
| 03 | 电路校准 | `L_Circuit` | 接通电路，从升起的门下走过 |
| 04 | 镜像配准 | `L_Reflection` | 锁定匹配结果，从侧门离开 |
| 05 | 道具大厅与守卫走廊 | `L_Hall` | 穿过大厅，突破守卫，走到通道尽头 |
| 06 | 负空间 | `L_NegativeSpace` | 解锁并走过出口 |
| 07 | 变换顺序 | `L_Sequence` | 解锁并走过出口 |
| 08 | 视错觉桥 | `L_ImpossibleBridge` | 过桥后穿过对面出口 |
| 09 | 双重投影 | `L_DualProjection` | 等投影合拢、门升起，再走出房间 |
| 10 | 轨迹升降台 | `L_MotionLift` | 乘平台抵达接收端，穿过闸门 |
| 11 | 软管绕障 | `L_HoseObstacle` | 提交无碰撞的管线，1.8 秒后自动切换 |
| 12 | 旋转中心 | `L_RotationCenter` | 提交正确的旋转中心与旋转方向，1.8 秒后进入终关 |
| 13 | [把路画进空中](SkyRun.md) | `L_SkyRun` | 连过五段，穿环落地后完成第一大关 |

结算时按 Backspace 重玩终关，按 Enter 从序章重玩整章。游玩终关期间的 Backspace 仍返回当前段检查点。

## 维护

各地图保留自己的出生点、交互和通关判定。`Source/Corridor/ChapterRoute.cpp` 管理顺序及转场参数。添加新地图时也要核对 `Config/DefaultGame.ini` 的 `MapsToCook`。

大厅已经包含守卫走廊。独立守卫图、旧走廊和电路预览图不重复进入。第二大关的 `L_Spectrum` 继续单独启动。

## 整章回归测试

编译 Development Editor 后，在工程目录用 PowerShell 运行以下命令。测试会用脚本设置部分取景位置，执行各图的解谜操作和通关判定，再从结算页按 Enter 回到序章。终关从出生点连续跑完五段。要使用固定的 30 FPS 模拟步长，保留画面渲染供框选测试使用。

```powershell
$project = (Resolve-Path .\Corridor.uproject).Path
& 'D:\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' $project /Game/Maps/L_Intro -game -RenderOffscreen -windowed -ForceRes -ResX=1280 -ResY=720 -benchmark -fps=30 -BENCHMARKSECONDS=280 -ChapterCheck -IntroCheck -RotateCheck -ReflectionCheck -HallCheck -PhaseCheck -DualCheck -LiftCheck -SkyCheck -SkyTraverse -unattended -nosound -NoLiveCoding -NoScreenMessages -stdout
```

日志中应依次出现 `Chapter 1 [02/13]` 至 `Chapter 1 [13/13]`，随后是 `SKY_COMPLETE`、`Chapter 1 [01/13]` 与 `CHAPTER_RESTART_OK`。检查日志中是否有 `Ensure condition failed`、`SKY_FAILURE` 或关卡加载错误。仅进程退出无法证明通关。
