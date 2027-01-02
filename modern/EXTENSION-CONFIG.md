# 万花镜 × Phobos 配置手册

## 给模组作者的快速入口

### x64 素材扩展

引擎从独立扩展查询 [yr.resource.files v1](game/extensions/resource_files.h)。将支持此服务的 ResourceProvider.dll 和 expandmd00.zip 至 expandmd99.zip 放到主程序旁。散件优先，其次是编号从高到低的 ZIP，最后为原生 MIX。sidebar.zip 仅提供侧栏素材。单项解压后上限 512 MiB。支持由 CCFile 读取的 MOD INI 及其相对路径引用。RA2、RA2MD、Keyboard、KeyboardMD、spawn、spawnmap、ddraw、debug 等本地 INI 仍由原生路径处理，不从 ZIP 加载脚本或可执行文件。使用显式扩展清单时需加入 DLL。

支持可选的 `YR_ResourceBatchV1` 尾部时，引擎在地图地形加载及 INI 引用加载时同步提示最多 32 个路径。扩展可忽略提示，返回前必须完成所有后台工作。引擎仍按原顺序读取并应用数据。只有基础 v1 接口的扩展继续按原路径逐项读取。

首次选择规则文件之前用 begin 建立只读索引，服务重新注册后重新建立。热路径从服务表按名查找，CCFile 持有独立副本。扩展缺失、接口不匹配或读取失败时可以继续走原生路径。万花镜的 yr.loose.assets 仅处理 Files.IgnoreRoot。旧式明文 HPK 与 MIX 中嵌套 ZIP 的加载已移除。

在原生 x64 引擎中，两份扩展可以独立使用。需要共享效果时，同时启用两份扩展。两个扩展使用同一套规则与地图，无需把一个扩展的文件放进另一个扩展的源码目录。

| 要做什么 | 配置位置 | 先查什么 |
| --- | --- | --- |
| 改单位、武器、弹头或效果 | rulesmd.ini 或地图中的同名节 | 先合并已有节，再补缺少的键 |
| 修改图像、炮塔或动画 | artmd.ini | 查实际使用的 Image 和图像节 |
| 改侧边栏和选中说明 | uimd.ini、RA2MD.ini、阵营节 | 分清模组默认值与本机显示选项 |
| 将同一增益施加到多种单位 | [AETypes] 和自定义效果节 | 两边共用同一个 ID，每个来源只挂一次 |
| 按剩余血量或计数器切换效果 | 低血触发、通用计数器 | 先定义 AE，再引用 ID。每一种触发器的联机支持单独判定 |
| 录制或播放比赛 | 启动器使用的 spawn.ini | 所有参与方使用同一套模拟配置，并保留录制时的地图与规则 |

本手册收录两份说明书的配置章节。原万花镜说明书也包含旧平台用法，单项以标有 x64 的说明为准。章节中未明确开放的旧功能，不能据此认定已支持联机。当前引擎合并了[国家与统计扩展](YRPP-X64-ECS-PLAN.md#ecs-capacity)、[死亡结算调整](YRPP-X64-ECS-PLAN.md#e8-death-settlement)、[特效调度和恢复](YRPP-X64-ECS-PLAN.md#e12-verification)及[地图事件调整](YRPP-X64-ECS-PLAN.md#e12-ordered-tags)，并更新了[迷雾建筑记录](YRPP-X64-ECS-PLAN.md#ecs-render-static)，使用存档格式 108、布局 0x6400009C，联机与原生录像协议为 0x640700C7。与此前的主线和实验版均不兼容。请先开新局。联机各端请使用同一测试包、地图与规则。

## 注册军衔图标

在 [InsigniaTypes] 用未占用的键注册样式，把 InsigniaType 加到使用它的单位节。以下示例用原有图集的第 14、15 帧显示老兵、精英军衔，新兵不显示。将 YOURUNIT 换成实际单位的注册名。

```ini
[InsigniaTypes]
WodCrew=WodCrewRanks

[WodCrewRanks]
InsigniaFrame.Veteran=14
InsigniaFrame.Elite=15

[YOURUNIT]
InsigniaType=WodCrewRanks
```

若自制图集 rank.shp 依次收录新兵、老兵和精英三帧，将 [WodCrewRanks] 中的两行换成以下内容。文件名也可写成 rank。

```ini
Insignia=rank.shp
InsigniaFrames=0,1,2
```

显示敌军军衔仍受 EnemyInsignia 和 Insignia.ShowEnemy 限制。伪装单位使用观察方看见的类型，图标不会透露真实武器或载员。

## 统一 AE · 一次注册，两边共用

在 rulesmd.ini 或地图中加入以下内容。若已有 [AETypes] 或 [AP]，把键合进原节。编号已占用就换成空闲编号。示例会影响所有使用 AP 弹头的武器，建议先放在测试地图中。

```ini
[AETypes]
1001=FrostArmor
1002=March

[FrostArmor]
Duration=60
Freeze.Enable=yes
ArmorMultiplier=150%

[March]
Duration=90
SpeedMultiplier=150%

[AP]
AE.AttachTypes=FrostArmor

[MTNK]
AE.AttachTypes=March
```

双扩展同时启用时，FrostArmor 让命中目标冻结 60 帧，同时获得 1.5 倍装甲。两项共用一层，移除时一起结束。March 为 MTNK 提供 90 帧的速度倍率。只有万花镜时保留冻结，只有 Phobos 时保留它支持的倍率。不要把效果总数按属性个数相加。

| 配置目标 | 写入位置 | 关键键 |
|---|---|---|
| 出生时自带 | 单位类型节 | AE.AttachTypes、AE.DurationOverrides、AE.InitialDelays |
| 乘客给载具 | 乘客类型节 | Passenger.AE.AttachTypes |
| 命中添加或移除 | 弹头节 | AE.AttachTypes、AE.RemoveTypes |
| 要求或排斥效果 | 武器节 | AE.RequiredTypes、AE.DisallowedTypes |
| 按阈值授予 | 计数器节 | AE、NegativeAE 分别代替同侧旧列表 |
| 读取地图覆盖 | 地图的同名节 | 地图优先于规则。同一来源优先使用 AE.，显式空列表取消对应绑定 |

ID 不区分大小写。Duration 以逻辑帧为单位，默认 -1 表示常驻。Delay.Init 指首次等待，万花镜的 Delay 仍指模块触发间隔。正的 AE.InitialDelays 可逐位置覆盖首次等待。自带效果到期默认不重挂，要周期生效再配置 AE.Delays。

**迁移旧配置**　先对照 [ObservationTypes] 与 [AttachEffectTypes]。同名但含义不同的旧效果要分配不同 ID。确实是同一效果时，在 [AETypes] 注册一次，合并属性并改用同一条绑定，移除原先重复的授予入口。保留独立旧表时仍按旧路径工作，私有旧表不参与统一 AE 的同步登记。

## 空中建造核心与统一 AE

以下为离线对局的盟军电厂示例。在 rulesmd.ini 中合并同名节，登记序号按现有列表调整。工厂放出 ORCA 后，核心会自动到达并降落展开。在途中选中并指令改道，抵达后等待玩家部署。落点受阻时可以改址。将 Construction.Core 改为 SHAD 可换成跳跃喷气单位。改用地图边缘入场时，将 Construction.Core.Delivery 设为 MapEdge。

```ini
[AETypes]
1003=TestCore

[TestCore]
Duration=2000
Cumulative=yes
Cumulative.MaxCount=3
SpeedMultiplier=85%
FirepowerMultiplier=165%
Experience.Grant=100%

[GDI]
Construction.PlaceFirst=yes
Construction.PlaceFirst.Buildings=GAPOWR

[ORCA]
Speed=6

[SHAD]
JumpjetSpeed=6

[GAPOWR]
Construction.PlaceFirst=yes
Construction.Core=ORCA
Construction.Core.Delivery=Factory
Construction.Core.LandBeforeDeploy=yes
Construction.Core.BuildFrames=40
Construction.Core.DeployFrames=50
Construction.Core.WaitForCompletion=yes
Construction.Core.AE=TestCore
```

Construction.Core.AE 在核心发射时授予效果，同一配置中优先于旧的 KAE 和 PAE 列表。成功展开或被击毁后，旧核心停止提供效果。使用空投时，效果跟随乘客，不转给运输机。在效果节加入 Powered=yes 可让加成依赖基地供电，停电期间仍消耗持续时间。

## 联机、录制和回放

使用启动器启动的 x64 对局。各端需加载相同的模拟扩展和规则，扩展加载顺序可不同。单端缺少另一端正在使用的同步扩展或规则不匹配时，不要继续对局。核对地图、规则中的注册表和效果节，以及两端提供的同步接口。不要用本机 UI 设置改变模拟结果。

在原本可以开局的 spawn.ini 中合并以下选项。保留原来的玩家、地图和网络字段。

```ini
[Settings]
EnableReplayRecording=yes
ReplayFileOut=ae-match.yrrp
```

回放时使用另一份启动配置，并保留原始录像与地图。

```ini
[Settings]
ReplayFile=ae-match.yrrp
ReplayPlaybackSpeed=200
```

统一 AE 通过开局校验后才给预放单位施加，录像按同一规则重建。旧表、仅离线的控制功能以及未开放的触发器不会因使用统一 ID 自动获得联机能力。录像验证针对启动器的 .yrrp 比赛录像，和旧式输入记录不同。
