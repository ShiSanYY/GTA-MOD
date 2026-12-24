# GTA VI 单机 MOD 源码

这里维护单机故事模式的插件、脚本、离线测试和构建说明。各子目录的 README 说明依赖和适用构建。请先检查脚本中本机路径、版本和目标目录。

- NativeAutoDrive 提供原生寻路接管、三档速度和左上角提示。
- InjuryVisualization、BlackGear、Meditation 和 DriverWheel 分别维护负伤反馈、装备、冥想与天气、驾驶控制等功能。
- AssassinSystem 的现用脚本位于 contract/scripts。Based on The Contractor by ZazaTsar. Copyright (C) 2026 ZazaTsar. Modified by ShiSanYY. 这是修改版，原作者未参与此版本发布。见 [GPL 第三版](AssassinSystem/contract/licenses/LICENSE.txt) 和 [附加条款](AssassinSystem/contract/licenses/ADDITIONAL-TERMS.txt)。

各组件按原有许可和署名使用。仓库不含游戏、存档、个人配置、预编译环境、原始资产及未获再分发许可的第三方依赖。部分工具依赖本机安装、外部 SDK、研究数据或独立测试环境，下载源码后无法直接作为游戏安装包使用。

## 维护与历史工具

- 公路女鬼补丁在 gta6-ghost/restore。维护时同时检出 BlackGear。重新构建还依赖本地 evidence.json、OpenRage、游戏文件及版本匹配的回退材料。
- gta6-caracara 是车辆只读检查脚本。gta6-save-edit 是旧版存档工具，二者依赖另行提供的 Save Garage 引擎和本地输入。仓库不提供存档、密钥或转换后的数据。旧脚本包含写档操作和历史安装路径，请勿对正式存档直接运行。
- vodka-hotkeys 为旧便携版的独立工具。当前插件与该工具分开维护。
- StoryExtensions 的试用入口和本机兼容性检查依赖本地安装记录。源码按需检出时，在工作树根目录运行 `git sparse-checkout add '/项目目录/'`，维护结束后检查改动并恢复原有检出范围。

Based on Save Garage by NotHGM (https://github.com/NotHGM/save-garage)

上述两项存档相关脚本由 ShiSanYY 维护，使用 Save Garage 的接口，未随附其引擎。NotHGM 未参与发布或验证这些脚本。参见 [GPLv3](gta6-save-edit/save-garage-main/LICENSE)、[附加条款](gta6-save-edit/save-garage-main/NOTICE) 和 [原项目支持页](https://savegarage.dev/support)。
