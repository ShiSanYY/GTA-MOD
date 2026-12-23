# NativeAutoDrive 0.2.6

适用于本机 GTA VI Xbox Series 1.0.2.1（构建 1794606036）、VODKA 0.9.1 和 VISE 0.9.5，同时保留原版 ViceHook 0.13.0 支持。只用于单机故事模式。

正式插件位于 E:/GTA/VODKA/plugins/NativeAutoDrive.asi。VISE 场景下使用其公开的 register_hook 接口注册驾驶更新，脚本和输入沿用 ViceHook 兼容层。左上角两行提示通过 register_hud 回调直接提交原有两张贴图，画布接口不可用时退回兼容层绘制。保留 [VISE SDK 许可](../_tools/VISE-offline-0.9.5/licenses/VISE.txt)。[对应版本兼容层源码](https://github.com/letilav0/VISE/blob/v0.9.5/compat/vicehook/src/vh_platform.inc) 中 hookInstall 固定返回失败。只有未加载 VISE 的旧环境才使用独立 ViceHook 的 hookInstall。

## 第一次试车

1. 进入自由活动，坐上驾驶位，设置地图导航点。建议先在有车流的普通道路上低速行驶。
2. 松开 WASD，保持普通跟车镜头，轻按一次 Home。启用时默认为三档。正常启停仅记入日志，无法启动时会显示错误。
3. 自动寻路期间，左上角显示两行提示。上行用白色突出当前速度档位，RMB（右键）升档，LMB（左键）降档。下行显示“禁用自动驾驶”和 X 键，按住时圆环随进度变化。范围为一至三档。按住不连跳。按住 Tab 切换装备、主键盘 1 或左方向键调电台时，鼠标点击不换档。松开这些键后，需要重新点击才能换档。
4. 按 W、A、S、D 任意一键接管驾驶。也可再按 Home 或长按 X 约 0.6 秒退出。
5. 试一下任务接管和正常到达。原生状态一旦结束，插件不应自行重开。

如果提示“当前无法自动驾驶”，先检查游戏原生电影模式能否在相同条件下启用。插件保留原生路况、任务与车型判断。请在游戏里分别确认电影模式原生按键和普通视角两行提示。

## 安装和恢复

旧版曾全局清空两项自动驾驶提示参数。本机升级时恢复原来的 data.rpf 备份，不再全局替换提示。普通视角只对 Home 接管的本地驾驶任务，逐帧取消重复的两个提示标记。指示条参考原生提示自绘，无底板，文字为全不透明白色加黑边，键帽为白色圆角。在 2560×1440 参考画面上，指示区左边距 43 像素，上边距 38 像素，大小约 278×116 像素。沿用实际退出键 X。

电影镜头中 Home 不启动 MOD。由 Home 自动驾驶切入电影镜头时，清除待处理输入、停止绘制、释放输入控制，不调用停止驾驶函数。返回普通视角时不自动接管。电影模式的原生启用、调速、关闭均由游戏处理。

本机目标为 E:\GTA\VODKA\plugins\NativeAutoDrive.asi。首次安装已经完成时无需重复运行。先在项目内运行 build.ps1 生成对应版本的安装文件，关闭游戏后用 Install.cmd 安装，用 Restore.cmd 将当前版本改为 .disabled 并把 Kerosene 的自动驾驶重新绑定到 Home。两个脚本要求 PowerShell 7，会优先使用本机已有的 Codex PowerShell 运行时。安装工具只针对已设置 Kerosene Home 的这台机器。只替换 auto_drive_key 这一行，保留其余个性化设置。

启动时插件检测到 Kerosene 占用 Home、无法读取配置、接口缺失或版本不匹配时会停用。请查看 E:\GTA\VODKA\vise.log 中带 [NativeAutoDrive] 的行。若更新游戏导致停用，先恢复原快捷键，待适配新版本后再装。

## 技术说明

- 本机 playeractions 数据的启用与禁用动作 29A85738 和 5A8824CD 共享 INPUT_VEH_AUTODRIVE_TOGGLE。通过这两个动作定位到玩家驾驶任务的更新和界面提示。
- 本机脚本 0x0206057F 的 func_005B93 使用 EC17F3A2877D9F8F 查询条件，BD224F14ACBC17C1 查询运行状态。游戏另有脚本请求及清除操作 6BE770A989A03770 和 CC6B9B7C4603EBF7。插件在本地玩家的驾驶更新期间临时置同一请求位，更新返回后仅撤回自身设置的位。游戏或任务已持有请求时让出控制。
- 通过当前加载器的接口注册此版本的驾驶更新函数。原生状态 0、1、2 分别处理未启用、准备和运行。仅在确认进入状态 2 后设定速度索引 2，档位边界由原生增减档逻辑和速度计算分支交叉核对。Home 关闭使用游戏自身清理函数。插件不更改镜头或模拟按键，不修改游戏文件、导航网格或存档。
- 所有地址均限指定构建。模块仍属实验性版本。离线检查不能证明实际路况表现、全部载具支持、镜头切换、操作接管或其他插件组合下的稳定性。

## 构建和验证

构建依赖 ../_tools/VISE-offline-0.9.5 的头文件和官方离线测试宿主。每次分别检查原版 ViceHook、VISE 的接口缺失与拒绝、模拟驾驶和 SDK 加载。实机另行核对 vise.log 中的 [NativeAutoDrive] VISE register_hook OK 和 0.2.6 记录，再在自由探索中试车。

构建需要 Windows、PowerShell 7 和微软雅黑、Segoe UI。src/make-hud.ps1 生成内嵌的透明纹理，运行时无需另外安装图片。在 PowerShell 7 执行 .\build.ps1。使用 Zig 0.14.1、Python 和 pefile，默认使用本机已安装的编译器和 VODKA 缓存镜像。另可执行 .\manage.ps1 Test 在临时配置目录测试安装和回退。build/mock 中的 ViceHook.dll 只用于隔离测试，切勿复制进游戏。

本机依据包括 OpenRage 0.2.0 的游戏脚本及元数据导出、[ViceHook SDK](https://github.com/0x000NULL/vicehook/blob/v0.13.0/sdk/inc/main.h) 和 [ScriptHook VI NativeDB](https://github.com/modpapi/scripthook-vi)（[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)）。选取接口编号，对未命名接口的用途依据本机实现重新标注。
