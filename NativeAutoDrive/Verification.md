# NativeAutoDrive 0.2.6 验证记录

独立 ViceHook 与 VISE 模拟各 62 次更新，覆盖 Tab 左右键、先松 Tab、重新点击、调电台、手动接管和 HUD。Windows 加载卸载与 SDK 宿主通过。未启动游戏。

# NativeAutoDrive 0.2.5 验证记录

2026-12-23，VODKA 0.9.1，VISE 0.9.5，GTA VI 1.0.2.1。

旧实机日志多次记录自动驾驶已开启，但旧测试在模拟 drawImage 调用后就算成功，无法证明画面可见。没有证据将问题归于某个具体图形驱动。新版本在 VISE HUD 渲染线程提交原始 RGBA 图层，脚本线程仅交换档位和圆环进度。原生任务结束时同步隐藏，电影模式、手动接管、缺少画布时均有回归测试。原 16 张 PNG 逐张 SHA-256 一致。独立 ViceHook、VISE 两条路径各 57 次更新，Windows 加载卸载、SDK 宿主、安装回退通过。

正式启动日志已确认 0.2.5 加载、register_hook OK 和 register_hud OK。该轮未记录 Home 启动自动驾驶，仍需验证 VISE HUD canvas OK、提示可见、换档、长按退出和电影视角。缺少 vise-bundle.json 时 VISE 0.9.5 的 core_dll.cpp 会用 0.7.1 记录启动版本。

# NativeAutoDrive 0.2.4 验证记录

2026-12-22T20:12:24.9101112+08:00  ·  VODKA 0.9.0  ·  VISE 0.9.5  ·  GTA VI 1.0.2.1

本机正式版 vise.log 中 0.2.3 被识别为 plain ASI，初始化记录为 ViceHook refused drive dispatcher. Disabled. 这条提示由初始化路径发出，不能证明收到 Home。VISE 0.9.5 的 compat/vicehook/src/vh_platform.inc 中 hookInstall 始终返回 0。原测试只检查导出并模拟成功，没有复现空实现。

0.2.4 改走 SDK 的 register_hook，独立 ViceHook 保持旧调用。模拟接口缺失、能力关闭、临时忙和永久拒绝时不接管 Home。只有临时忙最多重试 3 帧。两条路径分别通过 57 次模拟更新，涵盖上下车状态、限速换挡、退出、手动接管、电影模式与 HUD。Windows 载入、注册和卸载模拟通过。VISE 官方 SDK 离线宿主拒绝 0.2.3 的入口，0.2.4 通过，已加入 build.ps1。官方宿主检查使用隔离的模拟 ViceHook，不会在游戏中安装回调。

正式目录和综合测试目录已复核同一插件 FE7D468C86E22ECC8CD7582BB8781D54D8F5DD1F9595240E81EE1F5EE87507D8。StoryExtensions 的 --check 通过。588 项设置、存档、其他运行文件等前后哈希一致。未启动游戏。
回退材料位于 E:\GTA\GTA6-UserData\Backups\NativeAutoDrive-0.2.4 。回退前退出游戏，核对 deployment.json、source-before.json 和 source-after.json，若有后续修改先保留，不能覆盖。旧版在此 VISE 环境仍无法使用。
实机待核对 vise.log 中 [NativeAutoDrive] VISE register_hook OK 和 0.2.4。自由探索中在驾驶座设导航点，普通视角松开 WASD 后轻按 Home，观察三档、鼠标左右键调速以及 WASD 接管。
