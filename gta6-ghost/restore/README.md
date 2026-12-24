# 公路女鬼车型补丁

2026-12-21 已在 Xbox 1.0.2.1 构建 1794606036 上从三车版更新至四车版。安装目录取自 VODKA 的 launcher-config.json。本次仅变更 pack/story000/story000.rpf 内的 worldeventsstory000。保留原版事件脚本、车辆库、流程图和存档。

## 车型与验证

卡林争夺者（contender，规格 0xF7A3BE22，事件模型编号 0xDEAC79748CD8CB2C）已命中 0504AC68 标签。两组共 12 条公路配置从三车版的 36 款过滤表中移除 contender，保留其余 35 款及全部标签。相对游戏原版，四车版增加 267CA92D 和 0504AC68 两个标签，从原版车型过滤表移除 carbonizzare，再补入共享标签的 15 款车型。

按车型表作排除用途的解释，对比本机 327 个车型的 367 条规格，相对三车版仅 contender 从不匹配变为匹配。相对原版共增加 carbonizzare、comet7、caracara4x4 和 contender。警用、应急、车况、登记、座位和模型骨骼检查不变。没有跳过第二阶段。尚未实机验证过滤方向或各阶段演出。

OpenRage 对比三车版和四车版，442 个归档中仅一项资源内容变化。安装后整包 SHA-256、事件资源回读以及 12 条条件的 XML 对比均通过。原版核查资料保留在上级目录，车型查询页已更新为四车版。

## 构建与核查

在 PowerShell 中执行只读预检。构建复用 BlackGear/tools/vehicles.py 中的模型编号函数和本项目的 evidence.json。三车版升级及四车版复核会读取下方三车版目录 original 子目录的原版备份。使用游戏 EXE 的 PE 时间戳核对构建，ViceHook 日志有版本信息时也要一致。

~~~powershell
$p = 'E:\GTA\ModsDev\gta6-ghost'
$env:TEMP = $env:TMP = $p
python -B "$p\restore\build.py"
~~~

在原版或三车版上可传入不存在的项目内输出目录创建独立构建。部署前将当前 story000.rpf 独立备份到新备份目录的 original 子目录，再将构建的 build.json 和 story000.rpf 放在该备份目录下。退出游戏后用 deploy.py 加备份目录和 install 安装。已安装四车版时仅需运行预检。

## 回退

两个目录的 build.json 和 install.json 保存路径、版本、哈希与验证结果。退出游戏后，在 PowerShell 中执行以下命令还原三车版。脚本会核对当前归档及备份，若有其他补丁改动则停止。

~~~powershell
$p = 'E:\GTA\ModsDev\gta6-ghost'
$env:TEMP = $env:TMP = $p
python -B "$p\restore\deploy.py" 'E:\GTA\GTA6-UserData\Backups\HauntedRoad-20261221-4cars' revert
~~~

仅在已还原三车版且要继续撤销全部女鬼车型适配时，使用同一脚本对三车版目录执行回退。

~~~powershell
python -B 'E:\GTA\ModsDev\gta6-ghost\restore\deploy.py' 'E:\GTA\GTA6-UserData\Backups\HauntedRoad-20261220-3cars' revert
~~~
