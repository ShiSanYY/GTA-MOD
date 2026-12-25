# RadioInput 0.2.0 · 车内电台与武器手电筒

这是 VODKA-Radio 的原生输入正式版。适用 GTA VI 单机 1.0.2.1、VODKA 0.9.2、VISE 0.9.5 SDK。当前只完成离线验证。旧版 RadioWheel.c 和原有模拟用例保留作对照，不能同时启用两个插件。

| 场景 | 操作 |
| --- | --- |
| 车内 | 按住主键盘 1 打开原版车辆菜单，松开结束 |
| 菜单显示后 | 鼠标左、右键分别向左、向右，滚轮上、下分别向上、向下 |
| 确认或开关 | 沿用游戏 A 键，当前配置为 Shift 或 Enter |
| 步行 | 按住右键瞄准时点 1，提交一次武器特殊动作。枪械需要支持枪灯 |

保留原生方向键和 Tab、Q。Shift 先于 1 按下时不接管。打开菜单前已按住的鼠标键需要先松开。不要同时按 Tab 和 1。插件读取启动时的 bindings.ini，运行中临时切换驾驶模式、改键或切换输入配置未经验证。代码检查当前配置中主键盘 1 的常见冲突。

## 设计与限制

旧工具模拟 Tab、Q。用户实测手按能切台，鼠标多次才响应一次。旧版一次记录左 10、右 9、发送 19、未发 0，无法确定输入具体丢在哪一层。离线模拟曾只验证系统调用成功，无法证明游戏处理了按键。

新版使用 VISE 游戏帧回调和 PAD::SET_CONTROL_VALUE_NEXT_FRAME。按住 1 时持续提交 INPUT_VEH_OPEN_VEHICLE_MENU。要求先在车内、原快速选择界面隐藏，之后观察到它显示才接受鼠标。1.8 秒未显示会放弃本次操作。该 HUD 由多个菜单共用，不能单独证明正在电台页。方向操作作用于当前车辆菜单，可能选择播客或车辆选项。插件不直接设置电台，不改变播放列表或游戏资源。

鼠标消息仅来自前台游戏窗口线程，结合帧采样去重。连续方向之间留一个空帧。队列最多 12 项，松开、失焦、过场、读档、死亡、换人或换车时丢弃剩余操作。单击使用菜单摇杆动作，按住不连发。武器特殊动作只在步行且右键已经按下时提交。自动驾驶沿用 NativeAutoDrive 0.2.6 对 1 的换档保护。任务中的限制仍由原版处理。游戏窗口未派发消息时，短于一帧的点击可能漏读，滚轮依赖窗口消息。

## 构建和验证

稀疏检出需同时包含 VODKA-Radio 和 DriverWheel/src/hud.hpp。使用 PowerShell 7、共用 Zig 0.14.1 和 VISE 0.9.5 SDK。在项目目录运行以下命令。

~~~powershell
.\build.ps1
.\tests\rollback.ps1
.\manage.ps1 Check
~~~

build.ps1 核对正式环境的原生表，在项目 build 下构建并使用模拟输入和模拟 VISE 宿主加载 ASI，输出 dist/RadioInput.asi。无需启动游戏。rollback.ps1 从正式目录或已校验的回退目录读取原版 RadioWheel.dll，仅操作 build/switch-test 副本。管理脚本锁定已验证的发布文件与宿主版本，重新编译后应重新审查哈希。

2026-12-26 离线通过 11 个原生名称和哈希核对、Windows 加载卸载、错误构建和键位冲突拒绝、19 次独立点击、快速点按和延迟消息、滚轮、按住不重复、菜单超时、切换角色和车辆、失焦、无效 HUD、原生拒绝、模拟枪灯、隔离安装及回退。未实测游戏内动作。正式目录不随构建改变。

## 安装与回退

退出游戏后运行 .\manage.ps1 Install。旧 mods/RadioWheel.dll 移到 GTA6-UserData/Backups/RadioInput-0.2.0，留下路径与哈希记录，新插件只放在 plugins/RadioInput.asi。运行 .\manage.ps1 Restore 恢复旧版。脚本拒绝覆盖已改动的插件和备份。保持 VISE 插件热重载关闭。

首次实测在普通车内停车，保持手动驾驶。按住 1 等菜单显示，左右各点一次，滚轮上下各一格，Shift 开关，松开 1。再测自动驾驶不换档，Tab 装备轮盘不串键，步行瞄准点 1 只切枪灯。核对 vise.log 的 [RadioInput] 行。submitted 只代表接口返回成功，station index 是游戏报告的电台编号变化，可能延迟到关闭菜单后才发生。最终以游戏实际表现为准。

## 来源和许可

新版 C++、测试和管理脚本适用 GPL-3.0-only。复用同仓库 [DriverWheel](../DriverWheel/README.md) 的 HUD 读取、VISE 接入及模拟宿主，见 [GPL 许可](../DriverWheel/LICENSE) 和 [VISE MIT 声明](../DriverWheel/VISE.txt)。发布二进制时附上许可和对应源码。

参考 JF PC Native Controls v1.4.1 的 [车内菜单](https://git.gtahub.st/jfmmm/jf-pc-native-controls/src/tag/v1.4.1/apps/native-mod/src/vehicle_menu.rs)、[方向动作](https://git.gtahub.st/jfmmm/jf-pc-native-controls/src/tag/v1.4.1/apps/native-mod/src/native_mouse_axes.tsv) 和 [键位表](https://git.gtahub.st/jfmmm/jf-pc-native-controls/src/tag/v1.4.1/docs/native-bindings.example.ini)。该项目采用 GPLv3。此处独立实现动作调度，不安装其键鼠层。
