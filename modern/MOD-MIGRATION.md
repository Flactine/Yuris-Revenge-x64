# 尤里的复仇64位重建版 MOD 迁移指南

这里只列出与 Ares 3.0p1 有差异的 INI 标签。移植进度见 [Ares 原生集成计划](ARES-INTEGRATION.md)。

## 任务包的原版行为开关

Ares 3.0p1 始终启用下列两项修复，没有对应开关。x64 默认保持 Ares 行为。需要原版行为时，在任务地图的 `[General]` 中将对应项设为 `no`。也可以在 `rulesmd.ini` 中设置整个任务包的默认值，地图只需填写有差异的项。

| 标签 | 默认值 | 设为 `no` 的效果 |
| --- | --- | --- |
| `Ares.FixDestroyableCliffs` | `yes` | 普通命中不再判定悬崖坍塌，保留原版声波、轨道炮等特殊路径。开启时普通命中仍按 `[CombatDamage] CollapseChance` 判定。 |
| `Ares.FixCratesOnLoad` | `yes` | 读档时按原版清除编号为 `0xB3` 和 `0xF2` 的覆盖物和对应内容，不恢复箱子追踪记录。新开任务时仍放置箱子。 |

例如任务要求通过原版方式打通悬崖，同时需要在读档后保留任务箱子，可在地图中写入

```ini
[General]
Ares.FixDestroyableCliffs=no
Ares.FixCratesOnLoad=yes
```

两项设置均随对局保存。修改 INI 后请重新开始任务，读档沿用保存时的设置。

## AI 难度列表

下列标签在 Ares 中按 **困难、中等、简单** 排列，本引擎统一改为 **简单、中等、困难**。请同时检查规则和地图覆盖。三项齐全时交换首尾，短列表先按原意补全再调整顺序。

| 所在节 | 标签 | Ares 写法 | x64 写法 |
| --- | --- | --- | --- |
| `[General]` | `TotalAITeamCap` | `30,20,10` | `10,20,30` |
| 阵营 | `AI.BaseDefenseCounts` | `7,4,2` | `2,4,7` |
| 建筑 | `AIBuildCounts` | `3,2,1` | `1,2,3` |
| 建筑 | `AIExtraCounts` | `2,1,0` | `0,1,2` |

以下标签也需要同样调整。整数列表不足三项时，本引擎用最后一项补齐，空列表按零读取。

- `[General]` 编队和经济相关的 `TeamDelays`、`AIHateDelays`、`FillEarliestTeamProbability`、`MinimumAIDefensiveTeams`、`MaximumAIDefensiveTeams`、`MultiplayerAICM`、`AIVirtualPurifiers`、`AISlaveMinerNumber`、`HarvestersPerRefinery`、`AIExtraRefineries`。
- `[General]` 防御和单位相关的 `AlliedBaseDefenseCounts`、`SovietBaseDefenseCounts`、`ThirdBaseDefenseCounts`、`AIPickWallDefensePercent`、`DisabledDisguiseDetectionPercent`、`AIAutoDeployFrameDelay`、`AISuperDefenseProbability`。
- `[General]` 的 13 个 `AIIonCannon*Value` 目标权重列表。
- `[AI]` 的 `AIForcePredictionFudge`。

## 拆分配置的额外入口

Ares 3.0p1 在 `rulesmd.ini` 中使用 `[#include]`。x64 版还允许在 `artmd.ini` 和 `uimd.ini` 中拆分配置，三处均接受 `[$Include]` 别名。若需同时兼容 Ares，请保留规则文件的 `[#include]` 写法，并在发布时把美术和界面子文件按加载顺序合回各自主文件。

## 禁用按钮的默认文字颜色

Ares 3.0p1 的 `uimd.ini` 在 `[UISettings]` 下默认使用 `Color.Button.Disabled=167,0,0`。x64 版省略该键时保留阵营按钮原有的明暗处理。若要固定为 Ares 默认的深红色，请显式填写 `Color.Button.Disabled=167,0,0`。

## 乘员模式的 WeaponCount 上限

Ares 3.0p1 说明书对 `TurretCount` 标明 127 的上限，未给 `WeaponCount` 标明同一上限。x64 版对 `Gunner=yes` 的 `WeaponCount` 也限制为最多 127。若原配置超出范围，请将实际使用的模式重新编号为 `IFVMode=0` 至 `126`，同步调整 `Weapon1` 至 `Weapon127` 及对应的炮塔索引和显示名称。仍超过 127 个模式时请拆分载具类型。

## 战场动态光照

x64 DX11 独有。在游戏使用的 `RA2MD.ini` 的 `[Video]` 节加入以下设置后重启。无需调整 SHP、VXL、色盘或 MIX。

```ini
[Video]
DynamicLighting=yes
DynamicLighting.Intensity=1.0
Daylight=no
Daylight.Hour=12.0
Daylight.Auto=no
Daylight.Speed=1.0
DynamicBuildingShadows=no
DynamicBuildingShadows.Opacity=0.45
```

`DynamicLighting` 默认关闭。`DynamicLighting.Intensity` 默认值为 `1.0`，范围为 `0` 到 `3`，设为 `0` 时关闭光照。可独立于 Bloom 和动态水面使用。

战斗标记的爆炸和炮口动画会短暂照亮周围，常规火焰和建筑受损火焰随动画明暗变化，激光沿光束按内层颜色补光。光照只影响本机画面。

`Daylight` 控制战场色调。正午保留原色，早晚偏暖，夜间偏冷。`Daylight.Hour` 指定每局的起始时间，按 15 分钟一档，范围为 0 到 23.75。例如 17.5 表示 17 点 30 分。

`Daylight.Auto` 默认关闭，开启后时间循环推进，跨过午夜回到零点。省略 `Daylight` 时它跟随 `Daylight.Auto`，显式设置 `Daylight=no` 并打开建筑动态阴影可以只让影子移动。

`Daylight.Speed` 默认 1.0，范围 0.25 到 24，按 0.25 倍一档。1 倍时每 60 个游戏逻辑帧经过 1 分钟。每秒运行 60 个逻辑帧时，1 倍走完一昼夜需 24 分钟，4 倍需 6 分钟，24 倍需 1 分钟。暂停游戏时走时也暂停。此设置仅影响本机显示，不修改任务计时或联机状态。

对局中按 **Home** 打开或关闭调节面板。录像播放时用 **Ctrl+Home**，保留 Home 跳回开头的功能。点击 Scene、Bloom 或 Water 切页，拖动滑块或用滚轮微调，也可用上下键选行、左右键调整。调整数值会开启对应效果。Reset 恢复本次打开面板前的设置，关闭面板保留预览，不写回 INI。

在 Scene 页用 Auto time 开关自动走时，Time speed 调节速度。拖动 Time 指定时间，自动走时会从新时间继续。关闭 Auto time 会停在当前时刻。开启 Shadows，拖动 Time 查看投影方向，Opacity 调节浓度。也可以用 `DynamicBuildingShadows=yes` 默认开启。`DynamicBuildingShadows.Opacity` 取值为 0 到 1，默认 0.45。关闭 Daylight 可以保留当前投影方向和地图原色。

这两个阴影设置同时控制建筑、地面 VXL 载具、SHP 步兵和 SHP 载具。移动单位直接使用现有模型或动作帧，无需制作深度图。设置 `NoShadow=yes` 的单位仍不投影。

可选的 `YRDepth.bin` 放在游戏根目录或已加载的 MIX 中，按建筑注册名匹配。原版建筑深度图包可用 `python modern/tools/build_shadow_depth.py 原版建筑深度图包.zip YRDepth.bin` 转换，需要 NumPy 和 Pillow。替换过同名建筑素材的 MOD 应使用与素材匹配的深度数据。

建筑主体和附属动画按当前 SHP 帧合成投影，包括符合条件的生产、工作和闲置动画。深度包提供完好状态参考，损坏、驻军及动画变化以当前素材轮廓为准。没有匹配深度的区域及施工帧用轮廓和地基估算。闸门、特殊围墙及无法解析的主体沿用原处理。使用原版关闭阴影的设置时仍不投影。

开启后，带法线的普通不透明 VXL 模型会按光源方向受光。车身、炮塔、炮管按各自的朝向计算，沿用原有 VPL。无须增加标签。没有法线的模型仍可获得战场补光。

## 原生动态水面与倒影

x64 独有，写入游戏使用的 `RA2MD.ini` 的 `[Video]` 节，重启生效。无需 ReShade、插件或波纹贴图。以下示例启用水面和倒影。

```ini
[Video]
DynamicWater=yes
Water.WaveStrength=1.0
Water.Speed=1.0
Water.Reflections=yes
Water.ReflectionStrength=0.55
```

| 标签 | 默认值 | 作用 |
| --- | --- | --- |
| `DynamicWater` | `no` | 启用 DX11 战场水面合成，可独立于 Bloom 使用。 |
| `Water.WaveStrength` | `1.0` | 波纹、高光、岸边浪花、尾流和爆炸涟漪强度，范围 0–2。设为 0 可保留平静倒影和原有 SHP 动画。 |
| `Water.Speed` | `1.0` | 随模拟帧推进的自然波速倍率，范围 0–4。设为 0 冻结自然波形，尾流和爆炸涟漪仍随游戏进度变化。 |
| `Water.Reflections` | `yes` | 关闭后只绘制波纹，减少显存占用。 |
| `Water.ReflectionStrength` | `0.55` | 倒影混合强度，范围 0–1，0 等效于关闭倒影。 |

建筑底座和附属动画中贴近水面的部分沿地基两侧反射。较高建筑的吊臂等附属动画上部使用独立的水平反射轴。倒影远端逐渐淡出，波纹越强，明显扭曲的部分消失得越早。规则中的 `Wake` 动画会在水上引起局部波动，关闭倒影仍可看见尾流扰动。无须为建筑或舰船添加标签。

开启动态水面后，近水面爆炸会按护甲结算前的正伤害产生扩散涟漪。原有 `SplashList` 水花仍按原规则播放，无须调整弹头或素材。

倒影使用画面内可见的建筑及其附属动画、舰船和地面单位，超出屏幕的部分没有倒影。无关联的独立动画、空中单位和桥上的单位不作为倒影来源。仅作用于原生 GPU 地形和精灵批次，软件回退保留原画。

## 原生选择性 Bloom

Ares 3.0p1 没有这里的原生 Bloom 标签，`Bright` 的原局部照明行为仍保留。x64 启用 Bloom 后，战场 SHP 动画和建筑 SHP 本体默认提供独立自发光输入；亮部参与扩散、曝光及色调映射，暗部受阈值抑制。地形、雪地、单位本体、建筑地基 Bib、阴影和普通界面不会仅因颜色亮而成为光源。单位或建筑播放的 SHP 动画使用动画来源，不重复叠加建筑本体倍率；体素炮塔不属于建筑 SHP 本体。

客户端在 `RA2MD.INI` 的 `[Video]` 中配置；不是 `rulesmd.ini` 的 `[Video]`。

| 标签 | 默认值 | 取值与行为 |
| --- | --- | --- |
| `Bloom` | `no` | `yes` 启用原生 DX11 Bloom，关闭保持原场景输出。 |
| `Bloom.Intensity` | `0.35` | `0..4`，色调映射前的光晕强度，与曝光独立；零关闭光晕，但不取消非一倍率的曝光设置。 |
| `Bloom.Threshold` | `0.25` | `0..16`，独立自发光输入的线性能量阈值，不是普通场景亮度阈值。 |
| `Bloom.Knee` | `0.125` | `0..8`，阈值附近的柔化范围，零为硬阈值。 |
| `Bloom.Levels` | `5` | 整数 `1..6`，请求的尺度级数。当前采用紧凑范围：实际使用 `max(1,级数-2)` 级；默认三级，最粗扩散尺度为原五级的四分之一。级数越高范围越大，小分辨率自动停止。 |
| `Bloom.Laser` | `2.0` | `0..16`，普通激光发光倍率，零关闭该输入。 |
| `Bloom.Electric` | `2.0` | `0..16`，电弧发光倍率，零关闭该输入。 |
| `Bloom.Bright` | `6.0` | `0..16`，继承武器／弹头 `Bright=yes` 的动画发光倍率，零关闭这一类的默认输入，不回退到战斗／普通动画倍率，也不关闭原局部照明。 |
| `Bloom.Animation` | `1.0` | `0..16`，未显式配置且不属于 Bright／战斗／建筑附属来源的普通 SHP 动画默认倍率；零不影响其他来源的独立输入。 |
| `Bloom.BuildingAnimation` | `0.35` | `0..16`，建筑附属动画的默认倍率，默认弱于非建筑普通动画；不叠乘本体倍率，零只关闭这一类默认输入，Bright／战斗及显式值仍优先。 |
| `Bloom.Combat` | `4.0` | `0..16`，由战斗事件创建并标记的非 Bright 开火／命中等动画的默认倍率；与普通环境／建筑动画独立，零不回退到普通动画。 |
| `Bloom.Building` | `1.0` | `0..16`，清晰可见的建筑 SHP 本体输入倍率。建筑本体与附属动画先筛选正常素材中的高光，避免中间色整片发雾，再乘各自倍率并应用全局软阈值。零只排除本体。 |
| `Bloom.MaxBrightness` | `100.0` | `1..1000`，每个来源像素乘发光倍率后的线性能量上限，按峰值等比例限制 RGB 以保留色相。不是增益：白色、倍率 1 的输入为 1，不会因上限 100 而变成 100。 |
| `Bloom.Exposure` | `1.0` | `0..8`，固定曝光倍率，分别作用于战场与发光能量，再色调映射并混合。`1` 保持无光晕区域的原明暗；非一值也会改变地形与单位明暗。UI、侧栏、页和影片不参与，不是自动曝光或几何动态光照。 |
| `Bloom.Debug` | `0` | `0` 正常合成；`1` 仅独立自发光输入；`2` 仅光晕及局部源细节。诊断画面也经过曝光和色调映射，非原始浮点值；UI 保留。 |

SHP 动画在 `artmd.ini` 的动画类型节中新增 `Bloom.Emission`，范围 `0..16`。未填写时，依次选择 Bright 来源的 `Bloom.Bright`、非 Bright 战斗来源的 `Bloom.Combat`、建筑附属来源的 `Bloom.BuildingAnimation`、其他来源的 `Bloom.Animation`；只选择一个倍率，不相乘。显式填写优先：`0` 禁用该动画的 Bloom；正值独立决定强度；建筑附属动画即使有显式倍率仍先筛选素材高光。自发光以实际素材调色板在正常光照下的颜色为基准，保留自定义调色板、所属方色、附加染色及透明混合，不从夜间／局部环境光压暗后的场景颜色提取；动画和建筑本体仍按原环境光绘制，不需要重画为白色。阴影帧不提供能量，透明像素保留透明，完全不可见的像素不提供输入。新建烟雾、尾迹及后继动画不递归继承父动画来源，分别按自身创建事件和显式配置决定；不希望发光时显式填写零。

```ini
; RA2MD.INI
[Video]
Bloom=yes
Bloom.Intensity=0.35
Bloom.Levels=5
Bloom.Bright=6.0
Bloom.Animation=1.0
Bloom.BuildingAnimation=0.35
Bloom.Combat=4.0
Bloom.Building=1.0
Bloom.MaxBrightness=100.0
Bloom.Exposure=1.0

; artmd.ini，可选：排除不希望参与 Bloom 的现有动画
[SMOKEY]
Bloom.Emission=0
```

这些是新增写法，Ares 版可删去它们而保留原有动画和 `Bright` 配置。黑幕中的动画不提供自发光，完全遮挡的像素也不合成光晕；正常可见的夜间动画仍使用正常光照源色。修改客户端配置后重新启动；修改动画配置后重新开局，读档沿用保存的动画类型值。超出范围的数值被限制到上述范围。纯软件呈现和 GPU 后处理资源不可用时不显示光晕，不影响原本的画面和局部照明。

## 修理光标默认帧

Ares 3.0p1 随附的 `[MouseCursors]` 表将 `Repair` 起始帧写为 150、`EngineerRepair` 写为 170；本引擎针对原版图集改为 `Repair=170`、`EngineerRepair=150`，分别用于侧栏维修扳手和工程师维修瞄准框。`UnitRepair`、`RepairTrench` 的默认别名也使用普通维修帧 170。

迁移时，使用原版图集且只想采用默认外观，可删除上述显式默认值，或仅交换两项的起始帧；其余参数不变。使用自定义图集时按实际图像填写，不机械交换。本引擎不会改写已有 INI，两个命名光标仍可独立覆盖。
