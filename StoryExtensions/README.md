# 故事模式扩展测试版 0.1.1

2026-12-21  /  GTA VI 1.0.2.1  /  VODKA 0.9.0  /  VISE 0.9.5

## 使用

退出其他游戏和测试进程，双击本目录的 [Start-Test.cmd](Start-Test.cmd)。首次加载时可能重建部分着色器缓存。原启动器仍进入正式环境。测试数据来自准备时的存档副本，之后与正式存档各自独立。不要把测试存档复制回正式目录。退出测试游戏后从原启动器进入即可回到原环境。

沿用测试目录 trial-0.1.0，缓存为 test-cache。只读使用原游戏资源路径。测试版只带现有 Kerosene 0.14.1-alpha、BlackGear、NativeAutoDrive 和 RadioWheel，未加入天气、冥想、角色编辑器、杀手或负伤开发版。前三个 ASI 在 plugins 下由 VISE 兼容库接管。原目录的 ViceHook 0.13.0 和 xinput1_4.dll 保持原样。正式启用前需再验证其余插件和游戏内表现。

|项目及源页|实际入口（相对测试目录）|用法与本地改动|
|---|---|---|
|[VISE](https://github.com/letilav0/VISE/releases/tag/v0.9.5)|vise_core.dll、xinput1_4.dll、ViceHook.dll、plugins/vise-luau.asi|启用叠加绘制，开启 Luau 脚本目录监听，关闭 ASI 热重载，不附加第二套菜单或键鼠。|
|[up309 自动转向](https://vreone.cn/#mod/up309) · [LoronsoDev](https://github.com/LoronsoDev/gta6-vise-mods/releases/tag/v1.2.1)|plugins/AutoIndicators.asi|1.0.2，源自合集 1.2.1。GPS 导航时自动打灯，Ctrl+Shift+I 切换。中文设置在 plugins/AutoIndicators/AutoIndicators.ini。已翻译可选菜单，测试版未装 VISE Menu。|
|[up56 肢解限制](https://vreone.cn/#mod/up56) · [Jose76Tron](https://github.com/Jose76Tron/larp-gore-limit/releases/tag/v1.0.0)|mods/gore_limit.asi|1.0.0，中文配置在同名 ini。仅在内存中调整，启动后查看同目录 gore_limit.log。|
|[up198 门锁](https://vreone.cn/#mod/up198) · [VIper 源码](https://github.com/viper-mods/mod-open-all-doors)|plugins/DoorBreach.asi|本地 0.1.1，基于 0.2.0 的门锁实现，使用 VISE 和游戏原生踹门互动。不要同时加载原版自动解锁插件。|
VREONE 需要登录。未核对站内再打包文件内容。原地址、发布文件哈希、源码提交、版本、依赖、改动均在 [sources.json](sources.json)。试装后文件校验值在 [install.json](trial-0.1.0/install.json)。更新时逐项复核，保留本地改动，禁止整包覆盖。开发中的测试副本最多两版。

## 复测和开关

- 退出游戏后双击 [Start-Test.cmd](Start-Test.cmd)。只想核对配置和文件校验值时使用 Start-Test.cmd --check。需要保留本轮日志时请先读取，配置探测也可能重建 vise.log。
- 退出游戏后在本目录用 PowerShell 7 执行 ./Switch.ps1 198 off 可单独关闭破门，恢复用 ./Switch.ps1 198 on。其他编号为 56 和 309。
- SpicyNPC、911、街头执法、趴下射击和街头执法快速测试入口均已卸载。原始地址保留在 sources.json，旧测试记录仅供追溯。SpicyNPC 的卸载记录见 rollback/remove-SpicyNPC，911 和街头执法见 rollback/before-remove-911-streetlaw，回退前逐项核对新改动。不要覆盖存档和用户设置。
- 肢解插件只调整连续肢解冷却和死亡后的时间窗口。破门请在自由探索时正对锁门，从地面接近，在 vise.log 查找 [DoorBreach]。
- 运行 [Offline.ps1](Offline.ps1) 检查当前组合，旧的独立测试用例仅供对应源码使用。

### up198 原生强行闯入

[本地源码](src/up198/breach/) 参考本机 1.0.2.1 脚本 introboatchase.cs 第 4903–4918、25948–26008 行的 kick_door 互动和 TASK::_BREACH_DOOR。上游 VIper 版与旧开锁模拟用例仅作源码参考，不加载。入口使用原生输入、提示与动作，不增加快捷键、开锁小游戏、自动推门或额外通缉逻辑。

- 自由探索时仅检查面前 2.25 米内的锁门。门实体、系统编号和破门任务编号须指向同一扇门。跳过已打开、可正常推开、已由任务或其他脚本接管的门。对已有可破门标记的普通锁门保留原生行为。
- 通过门两侧的游戏室内编号判断是否存在可进入的空间。只对已识别的目标请求室内加载，单次最多等待 4 秒。游戏未提供编号、室内未就绪或门缺少对应任务编号时跳过，不全局解除封闭。仅有可见内景的橱窗不保证支持。
- 互动完成后才临时接管这扇门的空闲锁层并发起原生破门。观察到原生动作和目标门反馈后暂时解除阻挡，等待实际开合，1.8 秒内仍未打开就撤销。未启动、中断、超时或身份变化时释放本插件持有的状态，不清空主角其他任务。
- 通过后只保留目标门的临时状态。离开对应室内且与门相距超过 30 米时释放。进入任务、过场、死亡、切换主角或检测到传送、读档时提前清理。不会向正式存档写入解锁列表。
- [首版验证](Breach-Verification.txt) 覆盖门锁模拟、两个本机映像内的接口与签名、Windows 加载、模拟宿主、其他插件回归以及开关检查。报告中的不匹配提示来自故意注入错误签名的测试。实际提示、动作、碰撞、声音和警察反应仍需实机确认。
- rollback/before-breach 保存试装前的管理文件与校验记录。回退玩法优先使用独立开关。需要恢复管理文件时，先比对 installed.json 和 original.json 的路径与哈希，避免覆盖后续改动。

在 E 盘项目目录用 PowerShell 7 执行 Build-Indicators.ps1 和 Build-Breach.ps1 可重编，Offline.ps1 检验已安装的测试版。共用工具为 _tools 下的 Zig 0.14.1、Rust 1.90.0 Windows GNU 和 VISE-offline-0.9.5。Rust 工具来自 [1.90.0 官方清单](https://static.rust-lang.org/dist/channel-rust-1.90.0.toml)。Package.py 只用于新目录，按清单校验所需发布文件。Trial.ps1 -Prepare 拒绝覆盖现有测试数据。不要将上游自带脚本当作本机部署入口。
