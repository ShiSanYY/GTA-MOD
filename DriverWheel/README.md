# DriverWheel 0.1.1

前台空闲时只采样两个鼠标键。检测到新按下后才查询 Tab，Tab 按住时再检查电台键。按住期间继续处理原有的攻击抑制。离线回归已通过，待实机验证。

适用 Xbox Series 1.0.2.1、VODKA 0.9.1、VISE 0.9.5，使用本机 Tab、Mouse1/2、键盘驾驶。仅正式 plugins 中的 DriverWheel.asi 运行。启动后重绑按键或 F5 临时改为步行映射未覆盖，建议使用默认驾驶模式测试。

普通驾驶位打开 Tab 装备轮盘，左键下一件、右键上一件。驾驶模式将鼠标从油门和刹车排除，轮盘打开时又禁用了车内射击和瞄准，导致两键没有回到扳机输入。可对照 [VODKA 0.9.0 键鼠处理](https://github.com/skuza-oss/vodka/blob/v0.9.0/crates/larp-hle/src/modules/gameinput/mnk.rs)。同版测试 driving_radial_wheel_uses_literal_buttons_without_lean_or_fire 预期左键没有扳机值，未覆盖鼠标切换道具。

按游戏帧读取鼠标按下沿，仅在 Tab、前台、轮盘可见且驾驶员匹配时调用 PAD::SET_CONTROL_VALUE_NEXT_FRAME。HUD 只读字段参见 [mouselook.rs](https://github.com/skuza-oss/vodka/blob/v0.9.0/crates/larp-hle/src/mouselook.rs)，上一件和下一件动作参见 [native_actions.rs](https://github.com/skuza-oss/vodka/blob/v0.9.0/crates/larp-hle/src/native_actions.rs)。原版 shared.cs 中使用 hud_quick_select，billionairepenthouse.cs 中有同一 PAD 原生调用方式。保留游戏内原有可用道具限制，不模拟滚轮。仅对自己处理的按键在按住期间逐帧禁用相关车内攻击或瞄准。与 NativeAutoDrive 0.2.6 配用时，按住 Tab 切装备不会同时换档。短于一个游戏帧的点击可能漏读。

## 构建与回退

PowerShell 7 执行本目录 build.ps1，使用本机 Zig 0.14.1 和 VISE 0.9.5 SDK。源码适用 GPL-3.0-only，SDK 许可见 VISE.txt。manage.ps1 Check 校验正式文件。退出游戏后执行 manage.ps1 Restore 仅移除哈希匹配且安装前不存在的本插件。manage.ps1 Install 只接受本次已验证的二进制与依赖，不覆盖已有安装。新构建需复核哈希。首次新增无旧文件备份，记录见 installation.json。

## 2026-12-22 验证

编译通过，9 项 native 名称与哈希符合本机版本。Windows 实际加载 ASI，模拟 VISE 验证注册、卸载与错误构建拒绝。离线使用模拟 HUD、角色、PAD 验证方向、单次点击、长按、松 Tab、换人、菜单、失焦、电台、乘客、飞行、电影模式、无效指针和 native 失败。
2026-12-22 用户实机确认驾驶位按住 Tab 后左右键切换正常，按原二进制定版。21:15 启动的会话中 VISE 已加载插件，日志记录左键下一件 1 次、右键上一件 8 次，均由原生调用返回成功。21:22 再次启动，加载路径为 E:\GTA\VODKA\plugins\DriverWheel.asi。以上实测结论限于用户确认的玩法，其余边界场景沿用离线记录。

定版后只保留正式 ASI，安装前无同名文件，SHA-256 见 installation.json。删除与正式文件相同的 dist 副本及专用 Zig 缓存。管理脚本已解除 Check、Restore 对 dist 的依赖，清理后 Check 通过。未对使用中的文件执行回退。仅重新构建和安装需要 dist。
