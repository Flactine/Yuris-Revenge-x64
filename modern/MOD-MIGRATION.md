# 尤里的复仇64位重建版 MOD 迁移指南

这里只列出与 Ares 3.0p1 有差异的 INI 标签。移植进度见 [Ares 原生集成计划](ARES-INTEGRATION.md)。

## 游戏内 UI 操作教学

Ares 3.0p1 没有对应的通用分步教学配置。沿用现有 MOD 时无需改动。要启用教学，请把 [示例](game/examples/UITutorial.ini) 放到游戏工作目录，保存为 UTF-8 的 `UITutorial.ini`。

- `[UITutorial]` 的 `Enabled`、`AutoStart` 默认均为 `no`。`Enabled=yes` 启用教学，`AutoStart=yes` 在第一个适用的界面出现时自动开始一次。`Shortcut=1` 至 `12` 指定 Ctrl + Shift + F1 至 F12，默认值为 `1`。
- `[Step1]` 至 `[Step128]` 按连续编号执行。每步必须填写 `Target` 和 `Text`，默认 `Advance=Next`。可选的显示范围、操作条件、文字与按钮见 [UI 教学配置](UI-TUTORIAL.md)。

## 单人战役的国家、所属方和素材引用

Ares 3.0p1 的旧地图把不少参数写成运行时数组下标。调换注册顺序、合并国家或删掉原有类型后，同一个数字可能选中不同的对象。x64 允许在单人地图选择来源规则，不要求重排 MOD 的注册表。

```ini
[Basic]
ReferenceProfile=YR
```

- 省略时，引擎按地图内容识别已收录的 27 个 RA2 1.006 战役文件（含训练关）和 14 张 YR 原版战役，其他地图保持原有数字语义。编辑过的地图或不同发行版可显式指定。写 `Native` 保留当前 MOD 的数字含义。
- `YR` 和 `RA2` 分别使用含和不含 YuriCountry 的原版国家顺序，再按出现顺序追加地图自有的不同国家。`[Countries]` 左侧的键不参与排序。若修改过原版地图，请在该节显式填写来源版本，以免地图内容变化后无法自动识别。
- 可以自定义配置名，按下面的 `CountrySlots` 显式填写需要转换的旧下标。不要把单人兼容表用于遭遇战或联机。
- 地图的 `[Houses]`、`[Basic] Player=`、`Allies=` 仍使用原来的所属方名称。保留各所属方，按需替换其 `Country=` 及地图国家的 `ParentCountry=`。两个国家映射到同一个 MOD 国家后，两支部队仍可分别下令。

在游戏根目录新建可选的 `CampaignCompatibility.ini`。下面是格式示例，每行都可按实际需要省略，目标 ID 必须由 MOD 提供。将节名前缀换成地图选定的配置名即可复用。

```ini
[YR.Countries]
French=British
[YR.Houses]
French=BlueForce
[YR.CountrySlots]
8=Russians
[YR.Animations]
483=MyArrow
[YR.Weapons]
OilExplosion=MyExplosionWeapon
[YR.VoxelAnims]
17=MyDebris
[YR.SuperWeapons]
2=MySpecial
[YR.Buildings]
GAPOWR=MyPlant
[YR.Units]
MTNK=MyTank
[YR.Infantry]
E1=MyGI
[YR.Aircraft]
ORCA=MyJet
```

`Countries` 按原国家 ID 指定目标国家。`Houses` 在旧称呼出现歧义时直接指定地图所属方，示例要求存在 BlueForce。`CountrySlots` 把旧国家下标指向原国家名或显式所属方。旧称呼优先按原国家解析，找不到国家实例时再尝试同名所属方。显式写法不使用这项回退。

两个原版配置分别内置动画、武器、Voxel 动画、超级武器、建筑、载具、步兵和飞机的注册顺序。例如 RA2 的武器 13 指向 FlakWeapon，YR 的武器 13 指向 OilExplosion。原版动作 41 播放 ARRWSE 时，RA2 填 479，YR 填 483。

如果 MOD 删除或改名了目标素材，可以在对应素材节填写旧下标到新 ID 或原 ID 到新 ID 的映射。数字映射优先于内置表，所得 ID 再应用一次名称映射。原版表范围内已知的 ID 在 MOD 中不存在时跳过该引用，避免误用同一位置的其他素材。对于前四种素材，两种表都未覆盖的数字仍沿用当前数组下标。对于后四种类型，超出原版范围的编号按地图追加的类型解析，仍找不到时跳过。自定义配置只使用自己的映射。

新地图可以直接在原参数位置使用下列写法，无须启用旧表。保留原动作编号、参数类型码和其他字段。

| 参数位置 | x64 写法 |
| --- | --- |
| 触发所属方、小队 House、所属方事件、改变所属方等动作和地图脚本 | `@House:BlueForce` 精确指定所属方，或 `@Country:French` 指定唯一对应的所属方 |
| 动作 41 和地图脚本播放动画 | `@Anim:ARRWSE` |
| 动作 42 引爆 | `@Weapon:OilExplosion`，由武器提供弹头和伤害 |
| 动作 43 | `@VoxelAnim:MyDebris` |
| 动作 33、34、129、132 至 134 | `@SuperWeapon:MySpecial` |
| 事件 19、32、57（建造、存在、不存在） | `@Building:GAPOWR` |
| 事件 20、21、22（生产载具、步兵、飞机） | `@Unit:MTNK`、`@Infantry:E1`、`@Aircraft:ORCA` |
| 事件 54 的伪装步兵类型 | `@Infantry:E1` |
| 地图脚本 46、47、56、58（攻击、移动、超时空、前往友军建筑） | `@Building:GAPOWR\|2` |
| 动作 125、131 的建筑 ID 字段 | `@Building:GAPOWR`，也可沿用原来的裸 ID |

例如，下面的触发动作在路径点 A 播放动画，在 B 引爆武器。编辑器若只接受数字，可保留原地图并在兼容表中映射。

```ini
[Actions]
MyTrigger=2,41,0,@Anim:ARRWSE,0,0,0,0,A,42,0,@Weapon:OilExplosion,0,0,0,0,B
```

国家对应多个所属方时优先使用 `@House:`。无法解析的显式所属方和素材索引不会当成编号 0。使用 `-LOG` 时可在 `Debug/debug.log` 搜索 `campaign:`。保留“受到某方攻击”事件原有的所属方编号，以及 -1、8997 和玩家槽等特殊值。

地图小队脚本的播放动画指令还支持显式保留循环次数。例如 `0=51,@Anim:ARRWSE|3` 会将 3 写入原脚本参数的高 16 位。省略时为 0，可填 0 至 65535。触发动作 41 仍按原动作格式填写。

建筑脚本用竖线保留目标选择方式。省略或填 0 选择威胁最小的目标，1 为威胁最大，2 为最近，3 为最远。例如下面两行分别检测电厂是否存在、攻击最近的电厂。

~~~ini
[Events]
MyTrigger=1,32,0,@Building:GAPOWR
[MyScript]
0=46,@Building:GAPOWR|2
~~~

原版编号按原始注册表取 ID，再按当前 MOD 查找。地图自己的 [BuildingTypes]、[VehicleTypes]、[InfantryTypes]、[AircraftTypes] 在对应原表末尾顺序追加，重复 ID 不占新位置。YR 盟军首关的 CAPOWR01 至 CAPOWR08 对应 402 至 409。目标类型缺失时，相关事件保持不成立，包括事件 57，脚本跳过该步。

上述四个映射节仅处理相应的事件和脚本参数。地图预放对象、建筑升级、TaskForce 成员及动作 125、131 的原有 ID 仍需直接在地图中修改。

### 与数字编辑器交换地图

在仓库根目录运行以下命令。第一条生成 x64 具名副本，第二条生成便于 FA2sp 编辑的数字副本。把 `RA2` 换成 `YR` 可使用尤里的复仇原版表。

```powershell
python tools/campaign_refs.py mission.map --profile RA2 --to ids --out mission_x64.map
python tools/campaign_refs.py mission_x64.map --profile RA2 --to numbers --out mission_editor.map
```

省略 `--out` 只检查，不写文件。输出路径必须不存在。工具转换上述四类原版素材动作、事件 19 至 22、32、54、57 和脚本 46、47、51、56、58，不改所属方、路径点或其他动作参数。转换后自动补上来源配置并移除失效的旧 Digest 数值，保留其他内容的字节编码。它不读取 MOD 自定义别名。前四类素材在原版表外的扩展、自定义 ID 和数字覆盖建议保留数字源图。地图追加的建筑、载具、步兵和飞机可以双向转换。

### 只读排查战役引用

~~~powershell
python tools/check_campaign.py mission.map --profile YR
python tools/check_campaign.py a.map b.map --profile RA2 --rules rulesmd.ini --rules ruleslist.ini --ai aimd.ini --compat CampaignCompatibility.ini
~~~

工具按文件、行号、节名和键报告预放对象、建筑升级、小队成员、所属方歧义、类型编号、脚本和触发链接等问题。返回码 0 表示未发现问题，1 表示有待核对的引用，2 表示输入错误。只读取明文，不展开 MIX 或 INI 包含指令。

默认用来源版本的八张表检查。指定 --rules 后，用提供的文件中四类单位注册列表的并集检查目标 ID，务必提供完整列表。脚本和触发中的动画、武器、Voxel 动画与超武只检查源编号与参数格式，无法推断 MOD 隐式注册项。可重复传入 --ai 补充全局小队、脚本和编队表。报告不判断触发是否会执行，也不自动修改地图。

## 32 向 SHP 抛射体的零帧间隔

规则节的 `AnimLength` 大于 1、美术节设置 `Rotates=yes` 且 `AnimLow`、`AnimHigh` 均为 0 时，Ares 3.0p1 的方向动画不能使用 `AnimRate=0`，否则会除零。x64 在这种情况下按 `AnimRate=1` 取帧。需要兼容两个版本时，请在弹体图像的美术节显式填写正数。此回退不改变 `AnimLow` 或 `AnimHigh` 非零时的独立播放计时。

## 直线激光的颜色和粗细

新版 x64 的 `IsLaser=yes` 可以同时使用自定义颜色和 `LaserThickness`。原先为了加粗而设置 `IsHouseColor=yes` 的武器，改成 `no` 后即可指定束心、外沿和色差。例如黑色束心配紫色外沿可写成

```ini
[MyLaser]
IsLaser=yes
IsHouseColor=no
LaserInnerColor=0,0,0
LaserOuterColor=164,91,255
LaserOuterSpread=24,13,32
LaserThickness=6
LaserDuration=18
```

- `LaserInnerColor` 的三个通道都参与混合，包括零值。纯黑可以覆盖亮地面，淡出时逐渐露出底色。最终颜色仍受 RGB565 精度限制。
- `LaserOuterColor=0,0,0` 关闭彩色外沿。`LaserOuterSpread` 控制外沿 RGB 三个通道的随机偏移幅度，固定配色请填 `0,0,0`。
- `IsHouseColor=yes` 继续使用所属方激光色，普通武器的外沿取该颜色的一半。该开关独立于粗细。
- `LaserThickness=N` 从中心向两侧扩展，束心约为 `2N-1` 个场景像素，外沿另算。0 和 1 都画一像素。绘制时最多按 4096 处理。旧配置中过大的数值现在会明显变粗，建议先用 2–6 预览。未填写时保留发射方的默认值，光棱支援仍会增加粗细。
- `LaserDuration` 按逻辑帧指定寿命。建筑副武器使用自身的激光参数。扩展电弧、波动武器另有绘制规则。

用浏览器打开 [激光调校台](../tools/laser-preview.html)，可粘贴一个武器段、拖入截图、调整方向、逐帧预览并复制配置。默认按普通单位补齐缺省值。工具不修改游戏文件。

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

战役地图也可以用 `[$Include]` 或 `[#include]` 引用公共规则，例如在 `[$Include]` 下写 `0=ra2champion.ini`。公共文件从游戏资源路径读取，只补充地图未填写的键。同名键以地图为准。遭遇战和联机地图不展开这些引用。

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

舰船的倒影沿可见船底逐列起算，炮塔与舰体共用水线。游泳步兵按当前动作帧的阵营色区域估算胸口水线，排除原版单位色盘中的水纹色和水下部分。自定义步兵若改变了这些调色板索引，接水位置可能会有偏差。“主要”等前景标签不会投到水面上。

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

## x64 三维模型 GLB 美术

战役和遭遇战支持载具、飞机、建筑炮塔、可见的三维抛射体和 VoxelAnim 残骸。配置示例见 [各类模型](game/glb/roles.ini)。示例文件名和节点名仅作说明，请替换成实际素材。使用 -LOG 时，rigid drawn 表示首次绘制，fallback to VXL 表示加载失败。

- 飞机和抛射体在实际 Image 对应的美术节保留 Voxel=yes，使用 Model3D.Body。飞机跟随飞行姿态，抛射体使用弹道朝向。
- 建筑在建筑美术节配置 Model3D.Turret 和可选的 Model3D.Barrel，规则保留 TurretAnimIsVoxel=yes。只有炮管为三维时保留 BarrelAnimIsVoxel=yes，仅指定 Model3D.Barrel。地基和主体沿用 SHP。单独绘制的炮管按 Model3D.Scale 缩放，保留原炮管支点偏移。阵营色只填所选部件实际使用的材质，不能把仅用于炮塔的材质也填给独立炮管。
- 独立残骸使用 Model3D.Body，随原有翻滚和弹跳运动。在残骸规则节中指定 ShareSource，并选择 ShareBodyData、ShareTurretData 或 ShareBarrelData 之一，即可复用来源的基础车体、炮塔或炮管。建议写在基础规则中，读档时仅在地图内设置的共享关系可能无法恢复。抛射体和残骸使用 HVA 第 0 帧。
- Model3D.Animation 可填 GLB 内置刚性动画名或从零开始的 #序号。按游戏逻辑帧循环播放，同类实例同步。支持节点和父节点的位置、旋转、缩放，插值可用 STEP 或 LINEAR。未填写时保留原姿态。单独配置 HVA 的部件以 HVA 作为基础动作。选错片段、所选部件不受该动画影响或使用不支持的插值时，回退到原版素材。
- 载具和飞机可在美术节用 Model3D.Animation.Move 指定移动时循环播放的片段。载具、飞机和建筑炮塔可用 Model3D.Animation.Fire 指定开火后播放一次的片段，再次发射时从头播放。两项均可省略，取值格式与 Model3D.Animation 相同。无需改动旧配置。
- 每个部件优先使用开火动作，其次为移动动作，再回到基础动作。例如车体可在炮塔后坐时继续播放履带动作。开火片段控制的炮塔或炮管在播放期间暂停叠加对应的原生后坐。只有引擎记录了发射帧的武器才会触发。
- 联机沿用原素材。未配置 GLB 或导入失败时仍需对应的 VXL/HVA，建议将其保留在包中。

Ares 3.0p1 使用 VXL/HVA。常规 x64 版本已内置 GLB 支持，可在载具实际引用的美术节（即 Image）中添加下列项。保留 Voxel=yes 作为三维载具标记，Remapable=yes 用于阵营色。GLB 直接使用三角网格，未指定动作时不依赖 HVA。建议保留 VXL/HVA 供联机和加载失败时使用。示例见 [灰熊坦克](game/glb/grizzly.ini)。

使用 DX11 战场渲染时，灰熊等 GLB 载具会优先由显卡绘制新姿态。车体、炮塔分别缓存，保留原有的阵营色、阴影和战场遮挡。软件渲染或设备不可用时自动使用 CPU 三角网格，无需新增美术配置。使用 -LOG 启动后，在 Debug/debug.log 搜索 indexed triangles drawn，可查看首次绘制的车体（hull）、炮塔（turret）和部件合成（composite）分别使用 DX11 还是 CPU。支持计算着色器的设备会将各部件的采样结果保留在显存中，合成后的图像和阴影打包读回。

| 美术项 | 取值与默认行为 |
| --- | --- |
| `Model3D` | 游戏目录或 MIX 内的 GLB 文件名，不含路径。留空沿用 VXL。 |
| `Model3D.Body` | 车身网格节点，默认 `body`。 |
| `Model3D.Turret` | 带炮塔的单位默认 `tur`，无炮塔的单位留空。 |
| `Model3D.Barrel` | 可选的独立炮管网格节点，默认无。炮管和炮塔已合并时留空。 |
| `Model3D.TeamColorMaterial` | 精确匹配一个材质。默认不染色。命中材质使用玩家颜色色阶 16 至 31，保留亮度和表面光照。 |
| `Model3D.TeamColorMaterials` | 多个所属色材质用英文逗号隔开，如 `#1,#3`（序号从 0 开始）。与单数配置二选一。每项均需命中已选网格，重复项或拼写错误会回退至 VXL。 |
| `Model3D.Headlights` | 可选车灯投射，如 `0.983,0.766,5.4`。依次为 GLB 世界坐标中的车头灯 Z、到车体中线的横向距离、照射距离，使用缩放前的单位。第二项为 0 时使用单灯。需启用 DX11 战场渲染、DynamicLighting 和 Daylight。游戏时间 17 至 19 时渐亮，次日 5 至 7 时渐灭。省略时保留材质自发光，关闭地面投射。 |
| `Model3D.Scale` | 每个 GLB 长度单位对应的模型空间长度（沿用原比例），正数，默认 1。 |
| `Model3D.Origin` | GLB 世界坐标中的共同原点，默认 `0,0,0`。先减原点，再缩放。 |
| `Model3D.Palette.N` | N 为从 0 开始的材质序号。可指定色板索引 1 至 255，0 或省略时按材质底色取色。只有指定的阵营色材质可以用 16 至 31。 |
| `Model3D.Body.HVA`、`Model3D.Turret.HVA`、`Model3D.Barrel.HVA` | 可选的单层 HVA 文件名，与对应节点配合。默认使用单帧单位变换，炮塔转向仍由游戏控制。 |

支持 GLB 内嵌的 PNG、JPEG 不透明底色贴图和金属度／粗糙度贴图。导出时将贴图嵌入二进制缓冲区，使用第一套 UV（TEXCOORD_0），不引用外部文件。金属度取蓝通道，粗糙度取绿通道，分别乘以材质参数。单边最大 4096 像素，所有选中部件的贴图绑定共用 8,388,608 像素预算，重复引用按次计入。已有 Model3D.Palette.N 非零值会覆盖对应底色，改用贴图时可移除这一项。阵营色材质仍按玩家色阶显示。

支持 GLB 内嵌的切线空间法线贴图（normalTexture，OpenGL +Y，线性数据）。在 Blender 中把图像色彩空间设为「非色彩」，经「法线贴图」节点连接到材质法线输入，导出时勾选切线。使用第一套 UV，镜像接缝应拆分。未导出切线时，引擎根据 UV 和三角面生成近似切线，可能与烘焙结果略有差异。无贴图、强度为零或切线退化时沿用顶点法线。normalTexture.scale 控制强度，Model3D.Palette.N 不会关闭凹凸效果。无需新增 INI 配置。开启 -LOG 后搜索 normal map batches，可查看使用法线贴图及自动生成切线的批次数。

GLB 车灯、尾灯等可用材质自发光。设置 emissiveFactor（线性 RGB，默认黑色），可选用内嵌的 emissiveTexture（sRGB，第一套 UV）。要保留贴图原色，把因子设为 [1,1,1]。可通过 KHR_materials_emissive_strength 调整强度，泛光倍率上限约为 16。自发光独立于 Model3D.Palette.N 和玩家色阶，无需额外 INI 配置。DX11 下关闭 Bloom 后仍显示灯芯，开启后光晕由现有泛光设置决定。材质自发光只影响模型本身，地面投射由 Model3D.Headlights 单独控制。纯软件渲染及半透明等特殊状态保留色板路径。开启 -LOG 后搜索 emissive batches 可查看车体、炮塔、炮管的发光批次数。

引擎根据游戏内太阳方向计算表面明暗和高光。只改变太阳方向时复用三维投影。法线贴图只影响光照，不改变轮廓、深度和投影范围。暂不支持透明材质及清漆等额外材质效果。

节点名和材质名按 UTF-8 精确匹配，也可以填写 `#N` 指定从 0 开始的索引。新版灰熊的车体和炮塔所属色分别使用 `#1` 和 `#3`。不要为了一个材质名重编码整个旧版 INI。切到另一个模型时，应同时检查色板映射。

单机战役和遭遇战的载具可以从同一 GLB 文件中切换部件。多人联机继续使用 VXL/HVA。任一必需节点加载失败时，整个单位类型回退至原有 VXL/HVA。移除 Model3D 项即可恢复原显示。

| 美术节配置 | 选择规则 |
| --- | --- |
| `Model3D.Turret.N` | 多炮塔使用从 0 开始的炮塔编号，按乘员、武器和扩展返回的炮塔映射切换。N 最大为 TurretCount 减 1。第 0 槽可用原有 Model3D.Turret，其他各槽必须明确填写节点名，或用 `-` 表示不绘制炮塔。规则映射为 -1 时也只显示车身。 |
| `Model3D.Barrel.N` | 对应炮塔的独立炮管。第 0 槽可用原有 Model3D.Barrel。多炮塔的其他槽省略此项时不显示独立炮管。 |
| `IsGattling=yes` 的载具 | 上述 N 改为从 0 开始的火力阶段，按 WeaponStages 确定数量。升档和降档使用相同映射。未配置的阶段分别沿用第 0 槽的炮塔、炮管。可用 `Model3D.Barrel.N=-` 隐藏独立炮管。 |
| `Model3D.NoSpawnAlt` | 对应规则中 NoSpawnAlt=yes 的空载车身节点名。停靠数归零时切换，重新停靠后恢复。可以用 Model3D.NoSpawnAlt.HVA 指定空载动作。 |

同一部件可在多个槽位复用，请统一用节点名或统一用索引。新增炮塔和炮管节点为刚体，跟随朝向和俯仰。详细示例见 [载具部件配置](game/glb/variants.ini)。

DX11 下的 GLB 普通材质保留独立 RGB 颜色，继续受战场光照、遮挡和染色影响。阵营色使用玩家色阶。要保留每通道 8 位颜色，可在 RA2MD.ini 的 [Video] 下设置 UseRGB888=yes。此选项影响整个战场，删除该行即可恢复跟随规则。RGB565 模式仍使用模型颜色，按输出精度取整。纯软件渲染及半透明等特殊混合继续使用色板。
