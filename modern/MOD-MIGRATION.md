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
