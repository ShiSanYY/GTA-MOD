# 杀手系统 · 无名

Based on The Contractor by ZazaTsar. Copyright (C) 2026 ZazaTsar.

Modified by ShiSanYY. 本修改版由 ShiSanYY 独立维护，原作者未参与发行。

AssassinSystem 项目以 [The Contractor v2.0 beta 9](https://github.com/ZazaTsar/the-contractor/releases/tag/v2.0-beta.9) 主脚本为基础修改，使用独立名称及图标。手机与委托改编代码按 [GPL-3.0-only](contract/licenses/LICENSE.txt) 和 [附加条款](contract/licenses/ADDITIONAL-TERMS.txt) 提供完整源码。第三方运行库和辅助插件单独导入。

日常版 0.6.11 已安装，维护源码位于 contract/scripts。快艇目标确认后立即显示跟随红点，异常位置会重新核对。详细实机记录保存在本机的 research/contract.md。

## 接单与结算

步行自由探索时拿出游戏手机，点「无名」或按 Q、鼠标 5 键、手柄 RB / R1。选择任务先看报酬、时限、方位和目标信息，摆脱通缉后选择「接单并导航」。驾驶、乘车或停车时无法打开应用。上车会关掉菜单，任务和导航继续。下车后可重新导航或放弃委托。

- 同一轮重新预览会保留模板、单价和数量，随机地点可能改变。接单后开始倒计时，按脚本运行秒数计算，路程和等待生成也占时间。死亡、超时和主动放弃计失败。完成后可立即接下一单。
- 普通暗杀限时 7～30 分钟。只有无护卫、不驾车的普通街头目标才可能成对出现。双目标每人结算一次，两人都解决才算完成一单。保镖无需全灭。没有额外的评分折扣或撤离结算环节。
- 《生化泄露》按每只 500 美元计算，全部清除后一次付清。收支和生涯记录独立保存，当前委托不跨重启。现金到账未确认时保留应付款，重新打开应用会重试。
- 执行委托期间通知配套的赏金猎人脚本暂缓派出新一队。已出现的猎人不会因此消失。

0.6.11 把普通目标的准备距离调至 310 米，丧尸调至 235 米，快艇在 290 米内确认海面。地标从 390 米开始核对。地面和水位仍需游戏加载。距离不足 95 米且在镜头内时延后创建，不足 15 米时先远离。丧尸保留 70 米激活范围。进入视野保护时按提示稍微远离并移开镜头。任务进行中通过 wuming.job 通知追杀脚本暂缓新一轮。两个脚本可以单独使用。

手机按 [The Contractor PR 12](https://github.com/ZazaTsar/the-contractor/pull/12) 的思路复用中文绘制逻辑，使用两个轮转的图片槽。上传失败回退到分段绘制。参考 [PR 13](https://github.com/ZazaTsar/the-contractor/pull/13) 仅在应用打开时屏蔽原版手机的额外菜单键。这两项是社区提案，未升级加载器。

每轮提供一单普通暗杀和一单《生化泄露》，列表顺序随机，同时只能接一单。完成后可立即接取下一单。普通暗杀有 27 份模板，报酬每人 500～2000，部分委托有两名目标。击杀方式和距离不限。关闭 VISE 角色生成时只提供普通暗杀。旧远程狙击任务已停用，原有生涯记录保留。

随机任务点以预览时主角位置为圆心。普通暗杀 800～2500 米，《生化泄露》1000～3000 米。固定场景保留原坐标。距离按水平直线计算，手机显示取整至十米。远处导航数据暂不可用时，从范围内选地标并在抵达前确认地面，最多修正 80 米。备用坐标取自本机 Kerosene 的 locations.txt，筛选并重新整理了 gtadb.org 和贡献者的 [GTA VI Landmarks Data](https://map.gtadb.org)，按 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) 使用。

《生化泄露》随机生成 5～15 只丧尸，限时 20 分钟，无保镖。丧尸在最终选点半径 30 米内生成，不按人流总数改道。创建前检查实际落点的地面和水位，周围 4 米有人时就近换点。暂时没有空位则等候重查，原任务时限继续。最后一只激活后，目标提示显示方位、水平距离及明显高低差，同时复核红点。每只丧尸取得句柄后启用游戏原生的仅玩家伤害设置。全灭后一次支付 2500～7500。小游戏中的三种基础模型与服装组成 26 套候选造型，同一单不重复抽取相同组合。原生模型及战斗调用参考 [Leonida Undead](https://github.com/ssyst3mfr/leonida-undead/blob/HEAD/src/zombie.cpp)，见 [MIT 许可](contract/licenses/Leonida-Undead.txt)。无需安装额外丧尸插件。0.6.8 已通过用户在独立环境中的玩法验收。

已汉化无名应用及任务提示。任务结束后保留现场尸体，确认接取《生化泄露》时立即疏散原任务点半径 200 米内已加载的人类 NPC，任务期间继续处理新进入的人和仍停在原地的人。追出任务区域的丧尸周围仍保留 30 米恐慌范围。警察无法脱离且附近有丧尸时允许还击。对主角直接击杀的任务目标、护卫及丧尸，按本次击杀前后的个人犯罪档案变化进行修正，不调整警方通缉。具体边界和验证状态见开发说明。

## 正式安装与回退

直接使用日常 VODKA 启动器。E:\GTA\VODKA 下的 scripts\wuming.luau 由 VISE 0.9.5 加载。plugins 中保留原有 Kerosene、BlackGear、NativeAutoDrive 和 Kerosene 个人配置，mods 中保留原生 DLL。首次正式结算会建立独立的 scripts\.data\wuming.json。0.6.11 已在两个 VISE 离线版本通过 58 项测试。目标加载、手机贴图及按键效果尚待实机确认。

**回退 0.6.11**　退出游戏，按 E:\GTA\GTA6-UserData\Backups\Patrol-1.1.0-Wuming-0.6.11\update.json 核对正式文件 after 与 original 中的 before。路径缺失、哈希不符或已有后续改动时停止。仅回退无名时选择六个旧脚本及新增的 wuming_picture.luau。按相对路径恢复旧脚本，最后恢复 wuming.luau，再移出新增模块并核对 release-0.6.10.json。不要覆盖个人进度、配置或框架。Verify-Release.ps1 校验当前版，回退后请使用对应版本清单。

**从 0.6.10 继续回退到 0.6.9**　正常退出游戏，核对 E:\GTA\GTA6-UserData\Backups\AssassinSystem-0.6.10\update.json。仅当四个正式脚本的 SHA-256 等于 after、备份等于 before 时，按相对路径将四个脚本恢复到 E:\GTA\VODKA，最后复制 scripts\wuming.luau。按 release-0.6.9.json 校验旧版。不要改动 scripts\.data、加载器或其他插件。源码和 Verify-Release.ps1 对应 0.6.10，回退后会报告版本差异。AssassinSystem-0.6.9 内为更早的任务池改动，不能用于单独回退快艇修复。

**旧加载器回退**　原 ViceHook 0.13.0、迁移前文件清单和独立测试中的个人数据差异保存在 E:\GTA\GTA6-UserData\Backups\AssassinSystem-0.6.8。original 目录也是其他项目独立测试的依赖。Restore-Previous.ps1 只针对初次迁移，遇到后来安装的负伤动画等新依赖会停止。需要恢复迁移前环境时，退出游戏，在本项目目录用 PowerShell 7 运行 `.\Restore-Previous.ps1` 检查，确认要停用无名及 VISE 后执行 `.\Restore-Previous.ps1 -Apply`。新装脚本、插件或文件版本差异可能需要人工核对。回退保留现有个人设置与进度。

## 验证与维护

- 使用稀疏检出时，在仓库根目录执行 `git sparse-checkout add '/AssassinSystem/'`。手机正式源码在 contract。使用 PowerShell 7 在本项目目录执行 `./Build-App.ps1 -CheckOnly` 做离线回归，执行 `./Verify-Release.ps1` 校验已安装文件和正式两单规则。两者均不启动游戏。本机的 contract/vise.ini、research/release.json 和外部依赖不随仓库分发。
- 历史 app 仅用于 0.3.1 回归。测试前在本项目目录运行 `./tools/Build-PhoneBands.ps1 -OutputFile "$PWD/app/scripts/lib/wuming_art.luau"` 生成旧手机界面。tests/trial-offers 只用于隔离环境的 FixedOrder 模式，日常版本使用随机顺序。
- 正式环境不安装早期随机追杀 ASI、观察工具、调试配置或测试进度。src、app、tests 以及对应的构建脚本保留用于历史回归。原测试入口已退役。
- build/route-scripts 是其他项目仍使用的游戏脚本参考。不得将其当作普通构建缓存删除。游戏资源、原始脚本导出、存档、日志和测试副本不随 MOD 分发。

## 资料与署名

- src/wallet.inc 中的版本签名与钱包接口参考 Kerosene 0.10.1 的 src/wallet.cpp，见 [MIT 许可](NOTICE-Kerosene.txt)。入口匹配仅证明版本对应，交易结果仍需实测。

- [ViceHook 0.13.0 SDK](https://github.com/0x000NULL/vicehook/blob/v0.13.0/sdk/inc/main.h) 用于插件接口、观察回调和故事模式支持范围。
- [ScriptHook VI NativeDB](https://github.com/modpapi/scripthook-vi) 由 modpapi 提供，采用 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)。从本机 OpenRage 合并表选取并简化名称、编号和参数数量。
- [GTA VI Landmarks Data](https://map.gtadb.org) 由 gtadb.org 和贡献者提供，采用 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)。从本机 Kerosene locations.txt 选取 7 个近似地点并重新分类。模型和武器候选参考本机 Kerosene 清单，模型键使用工作区 BlackGear 的计算方法。

