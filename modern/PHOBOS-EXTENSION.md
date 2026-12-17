# Phobos 新增功能原生 x64 DLL 移植计划

目标是在同一份 gamemd_x64.exe 上按需加载 Phobos-x64.dll。卸下 DLL 后引擎仍能独立运行。主机和插件分别构建，旧版 Win32 Phobos.dll 继续服务原版游戏。

插件现位于同级独立 Git 仓库 [Phobos-x64](../../Phobos-x64/README.md)。引擎保留接口和游戏对象接点。独立构建的 DLL 在 Phobos-x64/build/v145-x64/Release，联合构建的 DLL 在 ra2-decomp/build/v145-x64/modern/game/Release。两者由同一份源码生成。引擎默认独立构建。联合构建时显式指定 `YR_PHOBOS_DIR`。旧构建目录可能缓存了相邻仓库路径，传 `-DYR_PHOBOS_DIR=` 即可清除。

## 范围和分工

- 基线为 ra2-decomp 的 modern/x64（13736143）及同级 Phobos-Mix 的 Mix-ECpack（c88edc51）。对照提交中的实现，单独核对工作区改动。动过的生产、建筑和 AI 文件留待对应批次，禁止覆盖。
- 新能力须能给出至少一个区别于原版和内置 Ares 的输入，如新增标签、脚本、命令或界面选项。纯缺陷修正与等价性能优化交给 [PHOBOS-FIXES](PHOBOS-FIXES.md)。混合实现只提取新增选项。已有引擎能力直接复用，冲突先登记。
- 对照 Phobos 的 docs/User-Interface.md、New-or-Enhanced-Logics.md、AI-Scripting-and-Mapping.md、Miscellanous.md，以及整合包说明中的额外功能和环境增强。开发前核对 src/Phobos.INI.cpp、src/Ext、src/New、src/Misc、src/Commands 的读取、默认值、覆盖顺序和实际调用点。目录项和 Hook 数量均不代表可用功能数。
- 宿主负责文件与 MIX、对象生命周期、渲染、存档、命令同步。插件负责 Phobos 键名、选项、算法和模块状态。只传版本化的 C 数据与限时回调。禁止通过接口传递游戏类、STL、跨模块所有权或 x86 地址。宿主内部在业务调用点使用 YR::Common，插件不得链接一份独立的游戏全局状态。
- 入口继续采用 YR_X64_EXTENSION 和 YR_Extension_Query。V1 仅有日志、启停和离线帧通知。V2 添加局部显示能力。协商只在启动执行一次。功能不足时拒绝加载并记录原因。未经协商绝不把本地显示数据用于模拟。

## 载入图和控件素材

x64 战役 LS640BkgdName、LS800BkgdName 及遭遇战 File.LoadScreen 可指定带 256 色调色板的 8 位单平面 RLE PCX。页面按原尺寸放置面板内的图片。大于原面板的图片等比缩放至窗口内并居中，空白区域保留底色。主背景不使用品红透明键。标题和进度条图层另行叠加。遭遇战自定义图片读取失败时保留默认 SHP，战役图片损坏时保留底色和其他图层。

单张临时 PCX 每边最多 8192 像素，解码后 RGB565 最多 128 MiB，文件上限 129 MiB。实际峰值还包括源文件和页面绘制副本。常驻控件缓存每边最多 512 像素，SelectedInfo.PanelPCX 版式为宽 253–440、高 100。主背景不进入控件缓存。原 SHP 文件沿用原路径。

## 批次和验收

每批单独更新下表、实现清单、原始标签示例及验证结果。候选项进入开发前再与当时的原生引擎去重。表中“待做”是按模块归类的候选范围。只有原标签可用、引擎调用已接通且有验证记录的功能才计入已移植清单。

| 批次 | 功能归属 | 所需入口和验收条件 | 状态 |
| --- | --- | --- | --- |
| P00 | 插件宿主与独立构建 | V1 回退、拒绝坏表、启动失败清理、卸载重载、无插件运行 | Release 自动验证通过 |
| P01 | 资金步长与平滑、电力差值、Weeds 库存 | 读取三组 INI 与 CSF，按阵营显示。验证配置缺省、覆盖、切局、零电力和停电。发布 Release DLL | Release 自动验证通过，待实机 |
| P02 | 矿车计数、生产进度、计时器排序及百分比 | 维护已上图矿车索引和只读生产快照。覆盖被俘、出售、停工、观察者与读档 | Release 自动验证通过，待实机 |
| P03 | 万花镜双向接口、选中栏、超武侧栏、图标与提示、快捷键、换肤及字幕 | 局部绘制、命中测试和输入命令分离。验证布局缩放、隐藏、换肤、回退、触发与回放 | 首批接入，待实机及补齐功能 |
| P04 | 类型配置与状态基础 | 规则、图像、地图分层读取，类型索引、对象引用、确定性命令、随机流、版本化存档块和联机握手。缺插件及版本错配必须在清场前拒绝 | 待做 |
| P05 | 地图与 AI 脚本 | 移植变量、事件、触发动作、队伍动作、条件组。建编号清单，核对 Ares、万花镜及分支占用。验证旧图、失败路径、存档和回放 | 待做 |
| P06 | 经济、建造与运输 | 建造限制组、扩展放置、独立生产、机场 Jumpjet、乘客与部署。验证占地、取消、阻塞、易主和资金扣返 | 待做 |
| P07 | 新类型及对象效果 | 护盾、附加效果、附件、类型转换、辐射类型和动画。逐项验证来源移除、叠加、死亡、跨局和读档 | 待做 |
| P08 | 战斗与特殊能力 | 弹体轨迹、目标规则、特殊效果、超武联动与 AI 选择。复用 Ares 已有行为，验证随机序列、多人一致性与录像 | 待做 |
| P09 | 分支 AI | 科技路线、调度、任务预留、驻防、扩张、支援。按事件更新并比较维护成本，守住原脚本、难度顺序和禁用回退 | 待做 |
| P10 | 环境表现、其他分支功能及发行 | 天气、轨迹表现和剩余文档逐项核对。用实际 MOD 核对未支持项、资源回退、帧耗、存读档和双机一致性 | 待做 |

P02、P03 仅先处理本地显示。任何改变模拟结果的部分都依赖 P04。每个新增持久字段先审查存档格式和布局版本，按仓库规范拒绝旧版和未知版。新联机规则同步核对协议版本、插件特性标识和配置摘要。不得把 DLL 地址、本地 UI 配置或瞬时对象句柄写入同步数据。

## P02 验收清单

当前 WoD 的 uimd.ini 同时启用了 HarvesterCounter.Show 和 ProducingProgress.Show。P02 分三个独立步骤，每步保留关闭选项与无 DLL 的对照结果。

1. **矿车计数**。对照 Phobos-Mix 的 HouseExt::ActiveHarvesterCount、TotalHarvesterCount 和 Sidebar.HarvesterCounter.*。先明确哪些采集单位进入分母，再核对采集、往返、卸矿和空闲的状态变化。核对零辆、易主、损失、读档，验证 WoD 的 99% 与 50% 临界值、个人关闭和两种仅显示单个数字的选项。禁止在绘制时枚举单位。
2. **生产进度**。对照 ProducingProgress.Show 区分各生产栏的当前工厂与队列。优先复用宿主已有的生产及渲染数据，检查暂停、取消、切换主要工厂、完工待放置、断电和缺少素材。插件只读，不接管生产命令。
3. **计时器**。分别核对 ShowTimer.Priority 和 ShowTimer.Percentage。验证相同优先级下的顺序、总时长为零、暂停、充能完成及切换观察者时的显示。测试开关前后模拟计时一致。

## 万花镜双向联动与后续移植

联动属于移植范围。独立仓库也保留[万花镜联动清单](../../Phobos-x64/TELESCOPE.md)。以原 Phobos-Mix 和同级 Telescope（万花镜平台，main，889d05a）双方源码为基准。两个旧仓库继续负责 x86，保留原导出和回退。新 Phobos 独立仓库为 Phobos-x64。万花镜原生模块位于同级 Telescope-x64。多 DLL 注册、发现、断开与回退已接入，以下按能力分别跟踪。

**P03 已接入的接口**

- Phobos 提供 `Phobos.SelectedDisplay`、`Phobos.SWSidebar`、`Phobos.HUD` 和 `yr.text_action`。万花镜可提供 `Kaleidoscope.HUD` 与 `yr.cinema`。字幕未接管时仍显示原版消息。过场隐藏面板时暂停命中与快捷键响应。
- 当前万花镜的 HUD 服务提供隐藏状态。换肤和协议按钮回调缺席时，Phobos 使用玩家阵营素材并省略协议按钮。等万花镜提供对应能力后再实测皮肤切换、协议按钮位置和点击。两端共用 companion_ui.h 约定。
- 宿主采用版本化 C 接口，插件分别注册、全部注册后才互相发现。按模块管理回调的有效期、注销和失败回滚。UI 通过只读快照、界面命令与资源句柄交互。影响模拟的交互等到 P04 加入同步命令、联机握手和存档校验后启用。禁止以地址猜测、扫描函数或强转 x86 对象的方式兼容。一个动作只有一个执行者，明确区分“未接管”“已处理”“拒绝”，避免重复结算。

| 对应批次 | Phobos 需要万花镜提供 | 万花镜需要 Phobos 提供或双方要约定 | 缺失与双端验收 |
| --- | --- | --- | --- |
| P02、P03 界面 | Sidebar_QueryYardSkin、DrawYardBand、SelectYardSkin、SelectFactoryTab、GetSelectedProtocolStatus、OpenSelectedProtocolButton、Cinematic_HideHud 和 ShowSubtitle | UIExt 控件、GetSelectedProtocolButton、类型说明和协议建筑交付 | 单侧可用时走既有按钮和皮肤。双侧测试选中栏、超武侧栏、换肤、过场、字幕和快捷键，协议只能响应一次 |
| P05 脚本 | Carryall_RequestBoarding、载荷查询 | 保留万花镜 20000 放下与 20001 吊起，以及 Phobos 20002 RaidApproach 与 20003 RaidCapture | 不重排旧图编号。缺模块时给出明确诊断。验证原版装载与扩展动作 |
| P06 生产 | QueryProducerProgress、QueryProducerFactory、Construction 系列、AirportJumpjetRoute、UsesAirportJumpjetExit、UsesMixedInfantryExit、AircraftMissionV1 | 建造身份别名、放置权限、机场产线能力与载具乘客规则 | 四页签走主工厂。建筑上方进度另查独立工厂。测试排队、取消、出口受阻、重试和出厂只结算一次 |
| P06、P07 状态 | BioReactorPassengerChanged、QueryBioReactorPowerDelta、Carryall 速度与载荷 | AE_Attach、AE_Detach、AE_CountActiveTypes、AE_TransferEffects、经验和乘客存活约定 | 区分 pAE 与 kAE 来源，覆盖乘客进出、死亡、转换、易主和读档 |
| P08、P09 模拟 | 驻军威胁和射程、PrefersAutoRetreat、水下策略、飞机任务 | QuerySuperWeaponAvailability、Flares_Engage、AI 建造选址和工厂所有权 | 验证与原有脚本同时启用时只派发一次，双方禁用顺序不改变结果 |
| P10 其他 | AchievementObserve、NavigationPerformanceAPI、RadiationPerformanceAPI | 回查可见性、信息面板、渲染和统计的隐式依赖 | 共用引擎能力去重后保留查询入口。检查单插件开销、双插件一致性和卸载后的引用 |

核对入口包括 Phobos-Mix/src/Interop、Ext/Techno/Body.Visuals.cpp、Ext/Sidebar/SelectedButton、Ext/Sidebar/SWSidebar、Ext/Script/Body.h，以及 Telescope/src/Interop、UI/Sidebar、Misc/CampaignCinematic.cpp、Modules/IndependentProduction 和 Features。此表用于安排双向联调。每批还要搜索双方的 GetProcAddress、DEFINE_EXPORT、版本探测与间接调用，记录单独运行、共同运行、版本不匹配和卸载重载的结果。只有实际双端通过的项目才标记为联动完成。

## 验收记录

每项记录原始路径、引擎接点、默认值、边界测试、未验证情形及性能依据。每轮以 Release 构建宿主和 DLL，自动化验证后另列实机验收。没有测量数据时不宣称具体性能收益。

### 2026-12-16 · P00 和 P01

- x64 Release 引擎与 DLL 构建通过。yr_extension_check、yr_phobos_check、yr_sidebar_scale_check 共三项通过。覆盖 V1 回退、截短的 V2 接口拒载、插件启动失败、配置重载、计数格式与宿主缩放映射。缩放测试只检查映射，未验证最终像素。
- 链接游戏对象并读取 WoD 的 uimd.ini，实测余额 5000 时首步显示 60，未加载和卸载后均为 143。反向变化、强制刷新及重新读配置通过。电力测试向 DLL 输入产出 400、消耗 300，返回黄色的 +100，Weeds 隐藏。
- 启动脚本通过路径检查，未启动游戏，未替换现有模组文件。三项实机检查见下文。

### 2026-12-16 · P02 和仓库拆分

- Phobos-x64 的独立 Release 构建及单独加载 DLL 的 CTest 通过。联合 Release 构建的三项 CTest 通过。新增测试覆盖 99% 与 50% 边界、零矿车、显式覆盖、个人开关、缺少进度帧、坐标、百分比精度和零时长。
- 使用 WoD 的 uimd.ini、测试规则节和真实引擎对象运行游戏对象回归。覆盖同地址复用节名、无矿场、停用、空闲、装载重建、转移归属、移除、飞机队列回退、防御独立进度、交付、同优先级和计时器等长替换。没有实机绘制或真实存读档。万花镜 x64 仍为后续移植。
- P03 已接入多 DLL、选中信息栏、多选筛选、超武侧栏、快捷键及字幕转交。选择变更时仅遍历当前选择，超武授予、失去、切换玩家、调整尺寸或重载配置时仅重建当前玩家的超武列表。每帧读取可见项状态并提交面板局部矩形。大图只在载入页生成时解码。没有新增存档字段。
- 继续 P03 时验证拖框跨越面板、过场恢复、观察者切换、滚轮与缩放、协议按钮、换肤过渡和图标提示。护盾数值等待 P07。

## P00 与 P01 使用方法

使用仓库的 VS2026 v145 x64 环境和现有 CMake 预设，命令从仓库根目录执行。插件目标只依赖 [C 接口](game/extensions/extension.h) 和标准库，构建 DLL 本身不需要重编游戏对象。首次使用 V2 需要一并更新引擎。

```powershell
cmake --preset v145-x64 -DYR_PHOBOS_DIR=../Phobos-x64
cmake --build --preset v145-x64 --target yr_game_x64 yr_phobos yr_extension_check yr_phobos_check
ctest --preset v145-x64 -R '^(yr_phobos_check|yr_extension_check)$'
.\tools\test-native-ares.ps1 -Configuration Release -SkipBuild -Suite phobos
```

发布产物位于 `build/v145-x64/modern/game/Release`，分别为 `gamemd_x64.exe` 和 `Phobos-x64.dll`。启动脚本仅向子进程传递引擎路径、插件路径、游戏数据目录和 FFmpeg 搜索路径。加入 `-CheckOnly` 可仅核对路径。下面用现有 WoD 路径做检查。实机运行时建议使用独立的游戏数据副本，改为副本路径并去掉 `-CheckOnly`。

```powershell
.\tools\start-phobos-x64.ps1 -GameDir 'D:\CnC：War of Dawn vR1.0.0' -CheckOnly
```

手动接入其他启动器时将进程变量 `YR_X64_EXTENSION` 设为 DLL 的本地绝对路径，`YR_X64_GAME_DIR` 指向游戏数据目录。可用 -CompanionPaths 指定附加模块，或直接设置进程变量 YR_X64_EXTENSIONS，以分号分隔本地绝对路径。附加模块失败会撤销本组并重试主 DLL。启动脚本将日志写入 Release 目录的 `phobos-startup.log`，检查 `Phobos-x64 P01: sidebar extension ready (ABI 2)` 及 `Native extension loaded`。未指定插件时沿用原有显示。旧 V1 宿主无法使用这个 V2 插件。启动脚本的 -PluginPath 可指定独立构建的 DLL。勿替换原版游戏目录的 32 位 DLL。

### 已接入的标签

在已有节内按需合并。未配置时资金动画与原版一致，两项额外计数都关闭。Weeds 表示原游戏 Weed 库存。以下为开启示例，侧别名称按模组的实际定义填写。

`uimd.ini`

```ini
[Sidebar]
CreditsIndicator.MaxStep=60
CreditsIndicator.Smooth=yes
PowerDelta.Show=yes
PowerDelta.ConditionYellow=75%
PowerDelta.ConditionRed=100%
WeedsCounter.Show=yes

[ToolTips]
PowerLabel=<none>
PowerBlackoutLabel=<none>
```

`ra2md.ini` 的个人开关默认为 yes。只有模组启用了对应计数，个人开关才会生效。

```ini
[Phobos]
ShowPowerDelta=yes
ShowWeedsCounter=yes
```

`rulesmd.ini` 示例。未填 Weeds 颜色时跟随提示文字颜色。阵营按当前玩家所属方读取，尚未支持地图分层覆盖和运行时换肤联动。

```ini
[GDI]
Sidebar.PowerDelta.Offset=0,0
Sidebar.PowerDelta.Align=left
Sidebar.PowerDelta.ColorGreen=0,255,0
Sidebar.PowerDelta.ColorYellow=255,255,0
Sidebar.PowerDelta.ColorRed=255,0,0
Sidebar.PowerDelta.ColorGrey=128,128,128
Sidebar.WeedsCounter.Offset=0,0
Sidebar.WeedsCounter.Color=0,255,255
```

- 每次资金显示更新，平滑模式取差额绝对值的八分之一，向下取整且至少为 1。关闭平滑时取整个差额。两者都受 MaxStep 上限约束，默认 143，非正值取消上限。要立即更新可设置 Smooth=no 和 MaxStep=0。强制刷新直接显示实际资金。
- 电力按产出减消耗显示，颜色按消耗占产出的比例判定。默认低于 75% 为绿，75% 至 100% 为黄，超过 100% 为红。没有建筑时隐藏电力，停电时只显示灰色停电标志。标签取 CSF 键，缺省为 ⚡ 和 ⚡❌，字形取决于字体。对齐支持 left、right、center、centre。
- [宿主适配](game/extensions/extension_sidebar.cpp) 从现有游戏配置和本地玩家生成值快照。[插件](../../Phobos-x64/src/sidebar.cpp) 实现选项与文字格式。参考 Phobos-Mix 的 src/Phobos.INI.cpp、src/Misc/Hooks.UI.cpp 与 src/Ext/Side/Body.cpp。
- 缓存按对局代次、侧别、UI 配置重新加载和卸载失效。仅在输入变化时跨 DLL 重新生成文本，绘制仍跟随原有资金栏刷新。无额外帧回调。开启 Weeds 后每次绘制读取一次原有 StorageClass::Get_Total_Amount，固定读取四个库存槽，沿用引擎取整口径。独立总数需维护所有写入、清空和读档路径，且仍需重现逐槽取整，因此沿用原查询。未新增单位遍历或全图重绘。每个插件实例只在启动时分配一次配置，标签与前次快照固定存储。此批无新增存档字段、模拟命令或网络协议。
- [插件回归](../../Phobos-x64/tests/check.cpp) 检查缺省、重载、配置切换、阈值、停电、无建筑、战败、重新显示及停用。[游戏对象回归](game/phobos_extension_check.cpp) 链接真实游戏对象，走 CCINIClass、CreditClass::AI 和 DLL 配置路径。可追加 `-PhobosUI 'D:\CnC：War of Dawn vR1.0.0\uimd.ini'` 验证当前 WoD 样本（步长 60、平滑开启、电力 75% 和 100%、Weeds 关闭）。该断言只针对这套配置。
- 实机验收保留三个项目。检查三种阵营侧栏及缩放后的文字位置。检查停电、恢复和观察者切换时的可见性。检查进入下一局、读档与无插件运行。其余标签暂不接管，不能据此推断整套 WoD 已兼容。

## P02 侧栏与超武计时器

x64 插件在 V2 表尾追加可选的 YR_DisplayExtrasV2，宿主按 struct_size 读取。旧表继续走 P01。单独构建使用仓库内 sdk/extension.h 快照，联合构建使用引擎头文件。升级时同步头文件后分别测试。当前处理普通规则文件，未增加地图覆盖、任务计时器变量或万花镜独立工厂逻辑。

### 配置

以下按现有节合并。矿车与生产进度开关默认关闭。个人开关默认为 yes。计数颜色、字体和偏移依赖模组素材。Weeds 和矿车默认在同一位置，同时开启需调整偏移。

`uimd.ini`

```ini
[Sidebar]
HarvesterCounter.Show=yes
HarvesterCounter.Label=<none>
HarvesterCounter.ConditionYellow=99%
HarvesterCounter.ConditionRed=50%
ProducingProgress.Show=yes
```

`ra2md.ini`

```ini
[Phobos]
ShowHarvesterCounter=yes
```

`rulesmd.ini` 示例中的名称用模组实际阵营、类型和超武节名替换。Sidebar.GDIPositions 在此批仅控制进度条坐标，默认第一个阵营为 yes。绿色未指定时取提示文字颜色。

```ini
[GDI]
Sidebar.GDIPositions=yes
Sidebar.HarvesterCounter.Offset=0,0
Sidebar.HarvesterCounter.HideMaxValue=no
Sidebar.HarvesterCounter.OnlyMaxValue=no
Sidebar.HarvesterCounter.ColorGreen=0,255,0
Sidebar.HarvesterCounter.ColorYellow=255,255,0
Sidebar.HarvesterCounter.ColorRed=255,0,0
Sidebar.ProducingProgress.Offset=0,0

[HARV]
Harvester.Counted=yes

[AudioVisual]
SuperWeaponTimer.Percentage=no

[MySpecial]
ShowTimer=yes
ShowTimer.Priority=0
ShowTimer.Percentage=yes
```

- **矿车**。参考 Phobos-Mix 的 Ext/House/Body.cpp、Ext/Techno/Body.cpp、Ext/TechnoType 和 Ext/UnitType。默认包含 Harvester 载具和带 Enslaves 的类型，可显式覆盖。总数按已上图记录，临时装载保留。活跃度取决于可用矿场、任务、待机、链接、移动、停用及奴隶矿场状态。0/0 按满效率显示。严格大于黄线为绿，严格大于红线为黄，剩余为红。HideMaxValue 比 OnlyMaxValue 优先。
- **进度**。参考 Ext/Sidebar/Hooks.cpp。依次使用 TAB00PP.SHP 至 TAB03PP.SHP，分别对应建筑、防御、步兵及车辆。最后一栏按陆军、海军、飞机顺序选择有产品的主工厂。暂停保持当前帧，交付和取消清空，无素材时跳过该栏。进度 0 至 54 映射到素材首尾帧。
- **计时器**。参考 Ext/SWType/Hooks.cpp 和 Misc/Hooks.UI.cpp。优先级默认 0，降序，同值保持原顺序。每个超武可覆盖全局百分比开关。保留 Ares 可见性和原暂停规则。按剩余帧计算已完成比例，两位小数，非正时长显示 100.00%，极端数值限制在 0 至 100%。不改任务计时器和停电倒计时。

### 成本与边界

- 只有启用矿车计数才在首次刷新、切换玩家、配置失效或读档后重建索引。引擎现有索引不包含由 Harvester.Counted 自定义的所有类型，每次重建只读一次 Technos。正常上图、易主、转换和删除时增量维护，绘制只读缓存。每个逻辑帧最多核对当前玩家的已登记矿车及相关 Dock 短列表一次。任务事件不能覆盖移动、停用、失去矿场和奴隶状态的所有变化，为每种状态单独建立反向关系的维护成本较高。仅数量变化时重排文本。读档重建可识别在图、载员及有运输者的对象。其他离图且没有运输记录的对象没有“曾上图”持久标志，重建时可能暂时漏计。
- 页签只查四个位置，第四栏最多看三条队列。素材随侧栏资源加载与释放。阶段变化才计算帧，像素帧不变时不额外触发刷新，进度更新不强制雷达刷新。计时器只在列表变动、切局或配置失效时重建显示索引，顺序已经正确时跳过排序。复用原绘制循环，剩余帧或总时长变化时更新百分比文字。未改变 ShowTimers 原始列表、模拟状态、存档布局或联机协议。
- 实机待验收。测试侧栏在原始和缩放布局下的遮挡、提示字体、进度素材帧、暂停及恢复、观察者、读档和切局。WoD 当前的 uimd.ini 打开矿车与生产页签，计时器覆盖使用测试配置。自动化结果不代表 WoD 各模块都已兼容。
