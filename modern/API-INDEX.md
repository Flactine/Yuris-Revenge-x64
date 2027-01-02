# 原生 x64 API 暴露索引

130 组服务与 ABI 版本 · 126 个引擎函数和方法 · 709 个服务表成员 · 176 个基础或辅助回调 · 70 个回调类型 · 215 个引用章节

由 [tools/api_index.py](../tools/api_index.py) 生成。请修改声明或功能文档后重新生成。使用 Ctrl+F 搜中文用途、服务 ID、表成员、类型或函数。 [服务目录](#服务目录) · [扩展接口](#扩展接口) · [通用接口](#通用接口) · [章节反查](#章节反查)

- 范围为本仓库的服务发现与发布、扩展公开 C 接口、`YR::Common` 对内接口及关联类型。排除 `Detail`、`Engine`、私有成员、函数体和测试服务。每个重载分别列出。
- 宿主查询说明存在查询代码。实际可用性还取决于提供方、ABI 长度、必需指针和当前模式。可选标注来自声明，不代表其他成员在所有配置下一定存在。声明行链接可查完整约束。
- D 编号链接到对应文档章节。仅按明确的限定名、表名、成员名或服务 ID 关联。引用可能是说明、示例或测试。服务和头文件的引用单列，重载共用同名引用。横线表示未找到明确引用。

## 服务目录

服务 ID 和版本 | 用途 | 宿主动作与源码 | 接口表 | 章节
---|---|---|---|---
`Kaleidoscope.CarryallBoarding ABI 1` | 小队装载与运输机登机 | 宿主查询 [1](../modern/game/extensions/team_load.cpp#L28) | [`YR_CarryallBoardingV1`](../modern/game/extensions/team_load_api.h#L14) | [D058](../modern/EXTENSION-WORK.md?plain=1#L300) [D166](../modern/YRPP-X64-PHASE1.md?plain=1#L56)
`Kaleidoscope.HUD ABI 1` | HUD 联动 | 宿主查询 [1](../modern/game/extensions/extension_ui.cpp#L82) [2](../modern/game/extensions/observer_sidebar.inc#L390) [3](../modern/game/extensions/tooltip_ui.cpp#L98) [4](../modern/game/extensions/yard_ui.cpp#L375) [5](../src/bittext.cpp#L374) [6](../src/init.cpp#L5671) | [`KaleidoscopeHudV1`](../modern/game/extensions/companion_ui.h#L8) [`YR_ClientHudV1`](../modern/game/extensions/client_plans.h#L46) [`YR_PlatformClientV1`](../modern/game/extensions/client_plans.h#L67) | [D058](../modern/EXTENSION-WORK.md?plain=1#L300) [D060](../modern/EXTENSION-WORK.md?plain=1#L325) [D061](../modern/EXTENSION-WORK.md?plain=1#L344) [D062](../modern/EXTENSION-WORK.md?plain=1#L359) [D063](../modern/EXTENSION-WORK.md?plain=1#L378) [D080](../modern/PHOBOS-EXTENSION.md?plain=1#L311) [D201](../modern/YRPP-X64-SDK.md?plain=1#L356) [D213](../modern/YRPP-X64-SDK.md?plain=1#L460)
`Kaleidoscope.UnitCollections ABI 1` | unit_collections | 宿主查询 [1](../modern/game/extensions/collection_ui.inc#L46) | [`YR_CollectionsV1`](../modern/game/extensions/unit_collections.h#L19) | —
`Phobos.AIConditions ABI 1` | AI 触发条件 | 宿主查询 [1](../modern/game/extensions/ai_conditions.cpp#L44) [2](../modern/game/extensions/rule_views.cpp#L313) | [`PhobosAIConditionsV1`](../modern/game/extensions/ai_conditions_api.h#L24) [`PhobosTriggerRulesV1`](../modern/game/extensions/phobos_rule_views.h#L481) | [D089](../modern/PHOBOS-EXTENSION.md?plain=1#L540)
`Phobos.AIField ABI 2` | ai_field_api | 宿主查询 [1](../modern/game/extensions/ai_field_runtime.inc#L78) | [`PhobosAIFieldV1`](../modern/game/extensions/ai_field_api.h#L36) | [D212](../modern/YRPP-X64-SDK.md?plain=1#L455)
`Phobos.Adjacency ABI 1` | 建筑邻接 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L120) | [`PhobosAdjacencyV1`](../modern/game/extensions/adjacency_api.h#L11) | [D098](../modern/PHOBOS-EXTENSION.md?plain=1#L619)
`Phobos.AirportExit ABI 1` | 机场出厂 | 宿主查询 [1](../modern/game/extensions/airport_exit.cpp#L33) [2](../modern/game/extensions/airport_exit.cpp#L66) [3](../modern/game/extensions/airport_exit.cpp#L81) [4](../modern/game/extensions/rules_session.cpp#L554) | [`PhobosAircraftEntryV1`](../modern/game/extensions/airport_exit.h#L12) [`PhobosAirportExitV1`](../modern/game/extensions/airport_exit.h#L6) [`YR_AirportPlansV1`](../modern/game/extensions/airport_exit.h#L21) | [D058](../modern/EXTENSION-WORK.md?plain=1#L300) [D063](../modern/EXTENSION-WORK.md?plain=1#L378) [D135](../modern/SHARED-PORT-REVIEW.md?plain=1#L9)
`Phobos.Banner ABI 1` | 地图横幅 | 宿主查询 [1](../modern/game/extensions/banners.cpp#L46) | [`PhobosBannerV1`](../modern/game/extensions/banner_api.h#L32) | [D095](../modern/PHOBOS-EXTENSION.md?plain=1#L595)
`Phobos.BuildLimits ABI 1` | 建造限制 | 宿主查询 [1](../modern/game/extensions/build_limits.cpp#L56) | [`PhobosBuildLimitsV1`](../modern/game/extensions/build_limits_api.h#L28) | [D096](../modern/PHOBOS-EXTENSION.md?plain=1#L602) [D135](../modern/SHARED-PORT-REVIEW.md?plain=1#L9)
`Phobos.CameoOrder ABI 1` | 图标排序 | 宿主查询 [1](../modern/game/extensions/cameo_order.cpp#L36) | [`PhobosCameoOrderV1`](../modern/game/extensions/cameo_order_api.h#L16) | [D080](../modern/PHOBOS-EXTENSION.md?plain=1#L311)
`Phobos.DropCrate ABI 1` | 掉落箱子 | 宿主查询 [1](../modern/game/extensions/drop_crate.cpp#L27) | [`PhobosDropCrateV1`](../modern/game/extensions/drop_crate_api.h#L25) | [D094](../modern/PHOBOS-EXTENSION.md?plain=1#L587)
`Phobos.ExtendedBuildingPlacing ABI 1` | 放置、让路与部署 | 宿主查询 [1](../modern/game/extensions/construction_cover.inc#L23) [2](../modern/game/extensions/placing.cpp#L65) [3](../modern/game/extensions/placing.cpp#L462) [4](../modern/game/extensions/rule_views.cpp#L343) [5](../src/init.cpp#L5681) | [`PhobosPlacingAutoV1`](../modern/game/extensions/placing_api.h#L29) [`PhobosPlacingV1`](../modern/game/extensions/placing_api.h#L11) [`PhobosSiteRulesV1`](../modern/game/extensions/phobos_rule_views.h#L476) [`PhobosSiteSelectionV1`](../modern/game/extensions/placing_candidates.h#L16) | [D049](../modern/EXTENSION-WORK.md?plain=1#L117) [D060](../modern/EXTENSION-WORK.md?plain=1#L325) [D099](../modern/PHOBOS-EXTENSION.md?plain=1#L629) [D135](../modern/SHARED-PORT-REVIEW.md?plain=1#L9) [D168](../modern/YRPP-X64-S0.md?plain=1#L41)
`Phobos.HUD ABI 1` | HUD 联动 | 宿主查询 [1](../modern/game/extensions/extension_ui.cpp#L80) [2](../modern/game/extensions/rule_views.cpp#L364) [3](../modern/game/extensions/rule_views.cpp#L367) [4](../modern/game/extensions/yard_ui.cpp#L259) | [`PhobosFactoryHudV1`](../modern/game/extensions/companion_ui.h#L23) [`PhobosHudRulesV1`](../modern/game/extensions/phobos_rule_views.h#L486) [`PhobosHudV1`](../modern/game/extensions/companion_ui.h#L16) [`YR_ClientFactoryV1`](../modern/game/extensions/client_plans.h#L58) [`YR_PlatformHudV1`](../modern/game/extensions/client_plans.h#L76) | [D049](../modern/EXTENSION-WORK.md?plain=1#L117) [D058](../modern/EXTENSION-WORK.md?plain=1#L300) [D080](../modern/PHOBOS-EXTENSION.md?plain=1#L311) [D135](../modern/SHARED-PORT-REVIEW.md?plain=1#L9) [D201](../modern/YRPP-X64-SDK.md?plain=1#L356) [D213](../modern/YRPP-X64-SDK.md?plain=1#L460)
`Phobos.HouseActions ABI 1` | 所属方动作 | 宿主查询 [1](../modern/game/extensions/house_actions.cpp#L22) | [`PhobosHouseActionsV1`](../modern/game/extensions/house_actions_api.h#L20) | [D092](../modern/PHOBOS-EXTENSION.md?plain=1#L572)
`Phobos.MapActions ABI 1` | 地图动作 | 宿主查询 [1](../modern/game/extensions/map_actions.cpp#L33) | [`PhobosMapActionsV1`](../modern/game/extensions/map_actions_api.h#L20) | [D085](../modern/PHOBOS-EXTENSION.md?plain=1#L495)
`Phobos.MapEvents ABI 1` | 地图事件 | 宿主查询 [1](../modern/game/extensions/map_events.cpp#L22) | [`PhobosMapEventsV1`](../modern/game/extensions/map_events_api.h#L29) | [D090](../modern/PHOBOS-EXTENSION.md?plain=1#L553)
`Phobos.MapStrike ABI 1` | 地图发射超武 | 宿主查询 [1](../modern/game/extensions/map_strike.cpp#L28) | [`PhobosMapStrikeV1`](../modern/game/extensions/strike_api.h#L33) | [D091](../modern/PHOBOS-EXTENSION.md?plain=1#L562)
`Phobos.MapVariables ABI 1` | 地图变量 | 宿主查询 [1](../modern/game/extensions/map_rules.cpp#L101) [2](../src/init.cpp#L5646) | [`PhobosMapVariablesV1`](../modern/game/extensions/map_variables.h#L20) | [D084](../modern/PHOBOS-EXTENSION.md?plain=1#L486) [D135](../modern/SHARED-PORT-REVIEW.md?plain=1#L9)
`Phobos.Mission ABI 1` | 任务与计时器 | 宿主查询 [1](../modern/game/extensions/mission_actions.cpp#L27) [2](../modern/game/extensions/mission_actions.cpp#L107) | [`PhobosMissionV1`](../modern/game/extensions/mission_api.h#L21) | [D093](../modern/PHOBOS-EXTENSION.md?plain=1#L579)
`Phobos.SWSidebar ABI 1` | 超武侧栏 | 宿主查询 [1](../modern/game/extensions/sw_sidebar.cpp#L291) [2](../modern/game/extensions/sw_sidebar.cpp#L506) | [`PhobosSWBarV1`](../modern/game/extensions/sw_sidebar_api.h#L22) | [D060](../modern/EXTENSION-WORK.md?plain=1#L325) [D061](../modern/EXTENSION-WORK.md?plain=1#L344) [D080](../modern/PHOBOS-EXTENSION.md?plain=1#L311)
`Phobos.SelectedDisplay ABI 1` | phobos_rule_views | 宿主查询 [1](../modern/game/extensions/rule_views.cpp#L370) [2](../modern/game/extensions/selected_display.cpp#L215) [3](../modern/game/extensions/selected_display.cpp#L217) | [`PhobosEntryRulesV1`](../modern/game/extensions/phobos_rule_views.h#L492) [`PhobosSelectedV1`](../modern/game/extensions/selected_display_api.h#L42) | [D080](../modern/PHOBOS-EXTENSION.md?plain=1#L311)
`Phobos.TeamChrono ABI 1` | 超时空小队 | 宿主查询 [1](../modern/game/extensions/team_chrono.cpp#L31) | [`PhobosTeamChronoV1`](../modern/game/extensions/team_chrono_api.h#L14) | [D078](../modern/PHOBOS-EXTENSION.md?plain=1#L275) [D086](../modern/PHOBOS-EXTENSION.md?plain=1#L507)
`Phobos.TeamCombat ABI 1` | 小队战斗 | 宿主查询 [1](../modern/game/extensions/team_combat.cpp#L49) | [`PhobosTeamCombatV1`](../modern/game/extensions/team_combat_api.h#L15) | [D087](../modern/PHOBOS-EXTENSION.md?plain=1#L518)
`Phobos.TeamDecisions ABI 2` | team_decisions_api | 宿主查询 [1](../modern/game/extensions/ai_team_runtime.inc#L69) | [`PhobosTeamDecisionsV1`](../modern/game/extensions/team_decisions_api.h#L23) | [D212](../modern/YRPP-X64-SDK.md?plain=1#L455)
`Phobos.TeamFlow ABI 1` | 脚本流程 | 宿主查询 [1](../modern/game/extensions/team_flow.cpp#L38) | [`PhobosTeamFlowV1`](../modern/game/extensions/team_flow_api.h#L18) | [D086](../modern/PHOBOS-EXTENSION.md?plain=1#L507)
`Phobos.TeamLoad ABI 1` | 小队装载与运输机登机 | 宿主查询 [1](../modern/game/extensions/team_load.cpp#L22) | [`PhobosTeamLoadV1`](../modern/game/extensions/team_load_api.h#L40) | [D058](../modern/EXTENSION-WORK.md?plain=1#L300) [D085](../modern/PHOBOS-EXTENSION.md?plain=1#L495) [D166](../modern/YRPP-X64-PHASE1.md?plain=1#L56)
`Phobos.TeamOrders ABI 1` | 小队命令 | 宿主查询 [1](../modern/game/extensions/team_orders.cpp#L24) | [`PhobosTeamOrdersV1`](../modern/game/extensions/team_orders_api.h#L20) | [D050](../modern/EXTENSION-WORK.md?plain=1#L167) [D085](../modern/PHOBOS-EXTENSION.md?plain=1#L495)
`Phobos.TeamRaid ABI 1` | 工程师突袭 | 宿主查询 [1](../modern/game/extensions/team_raid.cpp#L36) | [`PhobosTeamRaidV1`](../modern/game/extensions/team_raid_api.h#L11) | [D088](../modern/PHOBOS-EXTENSION.md?plain=1#L529)
`Phobos.TeamRepair ABI 1` | 小队维修 | 宿主查询 [1](../modern/game/extensions/team_repair.cpp#L28) | [`PhobosTeamRepairV1`](../modern/game/extensions/team_repair_api.h#L20) | [D086](../modern/PHOBOS-EXTENSION.md?plain=1#L507)
`Phobos.TechnoPolicy ABI 1` | phobos_rule_views | 宿主查询 [1](../modern/game/extensions/building_binding.inc#L73) [2](../modern/game/extensions/extension_sidebar.cpp#L387) [3](../modern/game/extensions/rule_views.cpp#L270) [4](../modern/game/extensions/rule_views.cpp#L319) [5](../modern/game/extensions/rule_views.cpp#L322) [6](../modern/game/extensions/rule_views.cpp#L325) [7](../modern/game/extensions/rule_views.cpp#L328) [8](../modern/game/extensions/rule_views.cpp#L331) [9](../modern/game/extensions/rule_views.cpp#L334) [10](../modern/game/extensions/rule_views.cpp#L337) [11](../modern/game/extensions/rule_views.cpp#L340) [12](../modern/game/extensions/rule_views.cpp#L346) [13](../modern/game/extensions/rule_views.cpp#L349) [14](../modern/game/extensions/rule_views.cpp#L352) [15](../modern/game/extensions/rule_views.cpp#L355) [16](../modern/game/extensions/rule_views.cpp#L358) [17](../modern/game/extensions/rule_views.cpp#L361) [18](../modern/game/extensions/techno_policy.cpp#L159) [19](../modern/game/extensions/techno_policy.cpp#L166) [20](../modern/game/extensions/techno_policy.cpp#L171) [21](../modern/game/extensions/techno_policy.cpp#L176) [22](../modern/game/extensions/techno_policy.cpp#L181) [23](../modern/game/extensions/techno_policy.cpp#L186) [24](../modern/game/extensions/techno_policy.cpp#L191) [25](../modern/game/extensions/techno_policy.cpp#L196) [26](../modern/game/extensions/techno_policy.cpp#L201) [27](../modern/game/extensions/techno_policy.cpp#L206) [28](../modern/game/extensions/techno_policy.cpp#L211) | [`PH_TypePlanRulesV1`](../modern/game/extensions/phobos_rule_views.h#L569) [`PhobosTechnoPolicyV1`](../modern/game/extensions/techno_policy_api.h#L83) [`PhobosTypeRulesV1`](../modern/game/extensions/phobos_rule_views.h#L498) | [D063](../modern/EXTENSION-WORK.md?plain=1#L378) [D078](../modern/PHOBOS-EXTENSION.md?plain=1#L275) [D079](../modern/PHOBOS-EXTENSION.md?plain=1#L289) [D084](../modern/PHOBOS-EXTENSION.md?plain=1#L486) [D097](../modern/PHOBOS-EXTENSION.md?plain=1#L612) [D101](../modern/PHOBOS-EXTENSION.md?plain=1#L655) [D102](../modern/PHOBOS-EXTENSION.md?plain=1#L663) [D103](../modern/PHOBOS-EXTENSION.md?plain=1#L683) [D104](../modern/PHOBOS-EXTENSION.md?plain=1#L695) [D105](../modern/PHOBOS-EXTENSION.md?plain=1#L705) [D106](../modern/PHOBOS-EXTENSION.md?plain=1#L715) [D107](../modern/PHOBOS-EXTENSION.md?plain=1#L725) [D108](../modern/PHOBOS-EXTENSION.md?plain=1#L733) [D109](../modern/PHOBOS-EXTENSION.md?plain=1#L743) [D110](../modern/PHOBOS-EXTENSION.md?plain=1#L753) [D111](../modern/PHOBOS-EXTENSION.md?plain=1#L765) [D112](../modern/PHOBOS-EXTENSION.md?plain=1#L775) [D113](../modern/PHOBOS-EXTENSION.md?plain=1#L785) [D114](../modern/PHOBOS-EXTENSION.md?plain=1#L795) [D115](../modern/PHOBOS-EXTENSION.md?plain=1#L805) [D116](../modern/PHOBOS-EXTENSION.md?plain=1#L815)
`Phobos.Tooltips ABI 1` | 提示文字 | 宿主查询 [1](../modern/game/extensions/tooltip_ui.cpp#L240) [2](../modern/game/extensions/tooltip_ui.cpp#L242) [3](../modern/game/extensions/tooltip_ui.cpp#L294) [4](../modern/game/extensions/tooltip_ui.cpp#L388) | [`PhobosCargoTipsV1`](../modern/game/extensions/tooltip_api.h#L32) [`PhobosShotsTipsV1`](../modern/game/extensions/tooltip_api.h#L38) [`PhobosTooltipV1`](../modern/game/extensions/tooltip_api.h#L18) | [D046](../modern/EXTENSION-WORK.md?plain=1#L52) [D060](../modern/EXTENSION-WORK.md?plain=1#L325) [D080](../modern/PHOBOS-EXTENSION.md?plain=1#L311) [D081](../modern/PHOBOS-EXTENSION.md?plain=1#L343)
`YR.PauseInfo ABI 1` | pause_info | 宿主查询 [1](../src/goptions.cpp#L295) | [`YR_PauseInfoV1`](../modern/game/extensions/pause_info.h#L10) | —
`YR.Planning.Pipeline ABI 1` | yrpp_b2_pipeline | 宿主查询 [1](../modern/game/extensions/b2_p5_access.h#L9) | [`YR_PipelineV1`](../modern/game/extensions/yrpp_b2_pipeline.h#L53) | —
`phobos.attach_effect ABI 1` | 附加效果及其来源 | 宿主查询 [1](../modern/game/extensions/attach_runtime.inc#L47) [2](../modern/game/extensions/attach_runtime.inc#L95) [3](../modern/game/extensions/attach_runtime.inc#L100) [4](../modern/game/extensions/attach_runtime.inc#L339) [5](../modern/game/extensions/attach_runtime.inc#L357) [6](../modern/game/extensions/rules_session.cpp#L435) [7](../modern/game/extensions/rules_session.cpp#L448) [8](../modern/game/extensions/rules_session.cpp#L458) | [`YR_AttachDecisionsV1`](../modern/game/extensions/attach_effect.h#L323) [`YR_AttachEditsV1`](../modern/game/extensions/attach_effect.h#L358) [`YR_AttachEffectV1`](../modern/game/extensions/attach_effect.h#L268) [`YR_AttachPlansV1`](../modern/game/extensions/attach_effect.h#L286) [`YR_AttachSyncV1`](../modern/game/extensions/attach_effect.h#L335) | [D046](../modern/EXTENSION-WORK.md?plain=1#L52) [D047](../modern/EXTENSION-WORK.md?plain=1#L69) [D049](../modern/EXTENSION-WORK.md?plain=1#L117) [D167](../modern/YRPP-X64-S0.md?plain=1#L7) [D170](../modern/YRPP-X64-S0.md?plain=1#L54) [D175](../modern/YRPP-X64-SDK.md?plain=1#L65)
`phobos.bolt_trails ABI 1` | bolt_trails_api | 宿主查询 [1](../src/ebolt.cpp#L350) | [`YR_BeamTrailsV1`](../modern/game/extensions/bolt_trails_api.h#L29) [`YR_BoltTrailsV1`](../modern/game/extensions/bolt_trails_api.h#L16) | [D214](../modern/phase6/README.md?plain=1#L107)
`phobos.interceptor ABI 1` | 抛射体拦截 | 宿主查询 [1](../modern/game/extensions/observation_runtime.inc#L2091) [2](../modern/game/extensions/rules_session.cpp#L541) | [`YR_InterceptorV1`](../modern/game/extensions/interceptor_policy.h#L11) | [D011](../modern/COMMON-API.md?plain=1#L29) [D049](../modern/EXTENSION-WORK.md?plain=1#L117)
`yr.achievement.record ABI 1` | 成就记录 | 宿主查询 [1](../modern/game/extensions/control_session.cpp#L270) [2](../modern/game/extensions/control_session.cpp#L334) [3](../modern/game/extensions/control_session.cpp#L387) [4](../modern/game/extensions/control_session.cpp#L420) [5](../modern/game/extensions/control_session.cpp#L503) [6](../modern/game/extensions/control_session.cpp#L510) [7](../modern/game/extensions/control_session.cpp#L528) [8](../modern/game/extensions/control_session.cpp#L534) [9](../modern/game/extensions/control_session.cpp#L537) [10](../modern/game/extensions/control_session.cpp#L629) [11](../modern/game/extensions/control_session.cpp#L649) [12](../modern/game/extensions/optional_policies.h#L76) | [`YR_AchievementBattleV1`](../modern/game/extensions/achievement.h#L68) [`YR_AchievementMetricV1`](../modern/game/extensions/achievement.h#L54) [`YR_AchievementOutcomeV1`](../modern/game/extensions/achievement.h#L98) [`YR_AchievementSessionV1`](../modern/game/extensions/achievement.h#L79) [`YR_AchievementSpawnV1`](../modern/game/extensions/achievement.h#L43) [`YR_AchievementStatsV1`](../modern/game/extensions/achievement.h#L21) [`YR_AchievementTimingV1`](../modern/game/extensions/achievement.h#L27) [`YR_AchievementV1`](../modern/game/extensions/achievement.h#L11) | [D046](../modern/EXTENSION-WORK.md?plain=1#L52) [D049](../modern/EXTENSION-WORK.md?plain=1#L117) [D161](../modern/YRPP-X64-MODULES.md?plain=1#L18) [D203](../modern/YRPP-X64-SDK.md?plain=1#L378) [D212](../modern/YRPP-X64-SDK.md?plain=1#L455)
`yr.ae.observation ABI 1` | 附加效果及其来源 | 宿主查询 [1](../modern/game/extensions/attach_runtime.inc#L42) [2](../modern/game/extensions/rules_session.cpp#L439) [3](../modern/game/extensions/rules_session.cpp#L449) | [`YR_ObservationLayerSyncV1`](../modern/game/extensions/attach_effect.h#L339) [`YR_ObservationLayersV1`](../modern/game/extensions/attach_effect.h#L281) | [D047](../modern/EXTENSION-WORK.md?plain=1#L69)
`yr.ai.planning ABI 1` | 弹体、超武、世界、美术与 AI 规则 | 宿主查询 [1](../modern/game/extensions/phase3_rules.cpp#L71) | [`YR_AIPlacementV1`](../modern/game/extensions/phase3_rules_api.h#L493) [`YR_AIPlanningV1`](../modern/game/extensions/phase3_rules_api.h#L476) | [D183](../modern/YRPP-X64-SDK.md?plain=1#L158) [D192](../modern/YRPP-X64-SDK.md?plain=1#L223)
`yr.ai.routes ABI 1` | yrpp_b2_plans | 宿主查询 [1](../modern/game/extensions/yrpp_b2_access.h#L22) [2](../modern/game/extensions/yrpp_b2_access.h#L26) | [`YR_AIPlansV1`](../modern/game/extensions/yrpp_b2_plans.h#L40) [`YR_TeamPlansV1`](../modern/game/extensions/yrpp_b2_plans.h#L79) | [D183](../modern/YRPP-X64-SDK.md?plain=1#L158)
`yr.aircraft.heading ABI 1` | 航空队航向 | 宿主查询 [1](../modern/game/extensions/heading.inc#L82) | [`YR_DirectionalDragV1`](../modern/game/extensions/directional.h#L18) [`YR_DirectionalV1`](../modern/game/extensions/directional.h#L9) [`YR_FormationV1`](../modern/game/extensions/directional.h#L29) | [D049](../modern/EXTENSION-WORK.md?plain=1#L117) [D184](../modern/YRPP-X64-SDK.md?plain=1#L164)
`yr.art.rules ABI 1` | 弹体、超武、世界、美术与 AI 规则 | 宿主查询 [1](../modern/game/extensions/phase3_rules.cpp#L72) | [`YR_ArtRulesV1`](../modern/game/extensions/phase3_rules_api.h#L503) | —
`yr.b.bounce ABI 1` | bounce_api | 宿主发布 [1](../src/startup.cpp#L757) | [`YR_BBounceV1`](../modern/game/extensions/bounce_api.h#L18) | [D214](../modern/phase6/README.md?plain=1#L107)
`yr.b.events ABI 1` | yrpp_b_api | 宿主发布 [1](../src/startup.cpp#L753) | [`YR_BEventsV1`](../modern/game/extensions/yrpp_b_api.h#L2410) | [D153](../modern/YRPP-X64-EVENTS.md?plain=1#L1) [D198](../modern/YRPP-X64-SDK.md?plain=1#L298) [D212](../modern/YRPP-X64-SDK.md?plain=1#L455)
`yr.b.operations ABI 1` | yrpp_b_api | 宿主发布 [1](../src/startup.cpp#L755) | [`YR_BCritOperationsV1`](../modern/game/extensions/yrpp_b_api.h#L2780) [`YR_BOperationsV1`](../modern/game/extensions/yrpp_b_api.h#L2550) [`YR_BOrderedLayersV1`](../modern/game/extensions/yrpp_b_api.h#L2768) | [D172](../modern/YRPP-X64-SDK.md?plain=1#L21) [D189](../modern/YRPP-X64-SDK.md?plain=1#L205) [D198](../modern/YRPP-X64-SDK.md?plain=1#L298)
`yr.bootstrap.names ABI 1` | 启动时的窗口标题、资源后缀和文件名 | 宿主查询 [1](../modern/game/extensions/extension_host.cpp#L324) | [`YR_BootstrapNamesV1`](../modern/game/extensions/bootstrap.h#L30) | [D123](../modern/README.md?plain=1#L205)
`yr.brief ABI 1` | 任务简报 | 宿主查询 [1](../src/gscreen.cpp#L366) | [`YR_BriefV1`](../modern/game/extensions/brief.h#L33) | [D060](../modern/EXTENSION-WORK.md?plain=1#L325) [D061](../modern/EXTENSION-WORK.md?plain=1#L344) [D062](../modern/EXTENSION-WORK.md?plain=1#L359)
`yr.brief.variables ABI 1` | 任务简报 | 宿主查询 [1](../src/gscreen.cpp#L183) | [`YR_BriefVariablesV1`](../modern/game/extensions/brief.h#L45) | [D050](../modern/EXTENSION-WORK.md?plain=1#L167) [D051](../modern/EXTENSION-WORK.md?plain=1#L180) [D053](../modern/EXTENSION-WORK.md?plain=1#L195) [D166](../modern/YRPP-X64-PHASE1.md?plain=1#L56)
`yr.build_speed ABI 1` | 建造速度 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L208) [2](../src/techtype.cpp#L742) | [`YR_BuildSpeedV1`](../modern/game/extensions/build_speed.h#L10) | —
`yr.camera.action ABI 1` | 视角与缩放 | 宿主查询 [1](../modern/game/battlefield_camera.cpp#L817) [2](../modern/game/zoom_command.h#L36) | [`YR_CameraActionV1`](../modern/game/extensions/tactical_zoom.h#L32) | [D060](../modern/EXTENSION-WORK.md?plain=1#L325)
`yr.camera.fixed ABI 1` | 视角与缩放 | 宿主查询 [1](../modern/game/battlefield_camera.cpp#L794) | [`YR_FixedViewV1`](../modern/game/extensions/tactical_zoom.h#L39) | [D060](../modern/EXTENSION-WORK.md?plain=1#L325)
`yr.cargo.display ABI 1` | 原生货舱格子显示 | 宿主查询 [1](../src/techno.cpp#L2870) | [`YR_CargoDisplayV1`](../modern/game/extensions/cargo_display.h#L12) | [D049](../modern/EXTENSION-WORK.md?plain=1#L117)
`yr.cinema ABI 1` | 过场与字幕 | 宿主查询 [1](../modern/game/battlefield_camera.cpp#L1587) [2](../modern/game/battlefield_camera.cpp#L1635) [3](../src/gscreen.cpp#L1030) | [`YR_CinemaV1`](../modern/game/extensions/cinema.h#L22) | [D060](../modern/EXTENSION-WORK.md?plain=1#L325) [D080](../modern/PHOBOS-EXTENSION.md?plain=1#L311)
`yr.client.presentation ABI 1` | client_plans | 宿主查询 [1](../modern/game/extensions/client_presentation.h#L9) [2](../modern/game/extensions/client_presentation.h#L22) | [`YR_ClientLayoutV1`](../modern/game/extensions/client_plans.h#L115) [`YR_ClientPresentationV1`](../modern/game/extensions/client_plans.h#L104) [`YR_ClientVisualsV1`](../modern/game/extensions/client_plans.h#L144) | [D203](../modern/YRPP-X64-SDK.md?plain=1#L378)
`yr.construction.ai ABI 1` | 工地、AI 与效果 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L987) | [`YR_SiteAIV1`](../modern/game/extensions/site_policy.h#L24) | —
`yr.construction.core ABI 1` | 建筑核心交付 | 宿主查询 [1](../modern/game/building_index.cpp#L337) [2](../modern/game/extensions/core_delivery.cpp#L62) [3](../modern/game/extensions/core_delivery.cpp#L71) [4](../modern/game/extensions/core_delivery.cpp#L87) [5](../modern/game/extensions/core_delivery.cpp#L88) [6](../modern/game/extensions/core_delivery.cpp#L89) [7](../modern/game/extensions/core_delivery.cpp#L90) [8](../modern/game/extensions/core_delivery.cpp#L174) [9](../modern/game/extensions/core_delivery.cpp#L759) [10](../modern/game/extensions/core_delivery.cpp#L1113) | [`YR_CoreDispatchV1`](../modern/game/extensions/core_policy.h#L61) [`YR_CoreOptionsPolicyV1`](../modern/game/extensions/core_policy.h#L51) [`YR_CorePlacementPolicyV1`](../modern/game/extensions/core_policy.h#L55) [`YR_CorePolicyV1`](../modern/game/extensions/core_policy.h#L23) [`YR_CoreSourcePolicyV1`](../modern/game/extensions/core_policy.h#L43) [`YR_CoreTimedPolicyV1`](../modern/game/extensions/core_policy.h#L37) | [D058](../modern/EXTENSION-WORK.md?plain=1#L300) [D060](../modern/EXTENSION-WORK.md?plain=1#L325) [D061](../modern/EXTENSION-WORK.md?plain=1#L344) [D062](../modern/EXTENSION-WORK.md?plain=1#L359)
`yr.construction.display ABI 1` | 工地、AI 与效果 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L1030) | [`YR_SiteDisplayV1`](../modern/game/extensions/site_policy.h#L17) | —
`yr.construction.effects ABI 1` | 工地、AI 与效果 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L1017) | [`YR_SiteEffectsV1`](../modern/game/extensions/site_policy.h#L32) | —
`yr.construction.extra_providers ABI 1` | 额外建造范围来源 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L124) | [`YR_RangeExtrasV1`](../modern/game/extensions/range_extras.h#L8) | [D058](../modern/EXTENSION-WORK.md?plain=1#L300)
`yr.construction.providers ABI 1` | 建造范围与来源资格 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L116) | [`YR_RangeFilterV1`](../modern/game/extensions/range_policy.h#L17) | [D058](../modern/EXTENSION-WORK.md?plain=1#L300) [D098](../modern/PHOBOS-EXTENSION.md?plain=1#L619)
`yr.construction.range ABI 1` | 建造范围与来源资格 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L115) | [`YR_RangePolicyV1`](../modern/game/extensions/range_policy.h#L10) | [D058](../modern/EXTENSION-WORK.md?plain=1#L300)
`yr.construction.site ABI 1` | 工地、AI 与效果 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L117) | [`YR_SitePolicyV1`](../modern/game/extensions/site_policy.h#L6) | [D058](../modern/EXTENSION-WORK.md?plain=1#L300) [D060](../modern/EXTENSION-WORK.md?plain=1#L325) [D061](../modern/EXTENSION-WORK.md?plain=1#L344)
`yr.construction.upgrades ABI 1` | 建筑插件独立订单 | 宿主查询 [1](../modern/game/extensions/upgrade_batch.inc#L7) [2](../modern/game/extensions/upgrade_work.inc#L25) [3](../modern/game/extensions/upgrade_work.inc#L85) [4](../modern/game/extensions/upgrade_work.inc#L90) [5](../modern/game/extensions/upgrade_work.inc#L310) | [`YR_UpgradeBatchV1`](../modern/game/extensions/upgrade_policy.h#L74) [`YR_UpgradeDecisionV1`](../modern/game/extensions/upgrade_policy.h#L39) [`YR_UpgradeHubV1`](../modern/game/extensions/upgrade_policy.h#L25) [`YR_UpgradePolicyV1`](../modern/game/extensions/upgrade_policy.h#L14) [`YR_UpgradeQueueV1`](../modern/game/extensions/upgrade_policy.h#L56) | [D055](../modern/EXTENSION-WORK.md?plain=1#L217) [D191](../modern/YRPP-X64-SDK.md?plain=1#L219)
`yr.control.policy ABI 1` | client_plans | 宿主查询 [1](../modern/game/extensions/control_session.cpp#L151) [2](../modern/game/extensions/control_session.cpp#L717) [3](../modern/game/extensions/rules_session.cpp#L563) | [`YR_ControlOptionsV1`](../modern/game/extensions/client_plans.h#L85) [`YR_ControlPolicyV1`](../modern/game/extensions/control_policy.h#L10) | [D049](../modern/EXTENSION-WORK.md?plain=1#L117) [D201](../modern/YRPP-X64-SDK.md?plain=1#L356)
`yr.counter.choice.route ABI 1` | 协议选择路由 | 宿主查询 [1](../modern/game/extensions/yrpp_a.cpp#L695) | [`YR_ChoiceRouteV1`](../modern/game/extensions/choice_route.h#L8) | [D048](../modern/EXTENSION-WORK.md?plain=1#L107) [D173](../modern/YRPP-X64-SDK.md?plain=1#L27)
`yr.counter.policy ABI 1` | 通用计数器 | 宿主查询 [1](../modern/game/extensions/counter_fields.inc#L5) [2](../modern/game/extensions/counter_runtime.cpp#L995) [3](../modern/game/extensions/counter_runtime.cpp#L1059) [4](../modern/game/extensions/counter_runtime.cpp#L1194) [5](../modern/game/extensions/counter_runtime.cpp#L1196) [6](../modern/game/extensions/counter_runtime.cpp#L1198) [7](../modern/game/extensions/counter_runtime.cpp#L1301) [8](../modern/game/extensions/counter_runtime.cpp#L2596) [9](../modern/game/extensions/counter_runtime.cpp#L2671) [10](../modern/game/extensions/counter_runtime.cpp#L2731) [11](../modern/game/extensions/counter_sources.inc#L46) [12](../modern/game/extensions/optional_policies.h#L40) [13](../modern/game/extensions/optional_policies.h#L51) [14](../modern/game/extensions/rules_session.cpp#L312) | [`YR_CounterDeliveryV1`](../modern/game/extensions/counter_policy.h#L358) [`YR_CounterLifecycleV1`](../modern/game/extensions/counter_policy.h#L469) [`YR_CounterMiningV1`](../modern/game/extensions/counter_policy.h#L370) [`YR_CounterPermissionV1`](../modern/game/extensions/counter_policy.h#L353) [`YR_CounterPolicyV1`](../modern/game/extensions/counter_policy.h#L329) [`YR_CounterReadV1`](../modern/game/extensions/counter_policy.h#L385) [`YR_CounterRearmV1`](../modern/game/extensions/counter_policy.h#L462) [`YR_CounterResolveV1`](../modern/game/extensions/counter_policy.h#L399) [`YR_CounterSettlementV1`](../modern/game/extensions/counter_policy.h#L456) [`YR_CounterUpdateV1`](../modern/game/extensions/counter_policy.h#L415) [`YR_CounterWeaponV1`](../modern/game/extensions/counter_policy.h#L430) | [D011](../modern/COMMON-API.md?plain=1#L29) [D044](../modern/EXTENSION-WORK.md?plain=1#L5) [D049](../modern/EXTENSION-WORK.md?plain=1#L117) [D173](../modern/YRPP-X64-SDK.md?plain=1#L27) [D215](../tools/PORT-INDEX.md?plain=1#L5)
`yr.counter.queue ABI 1` | counter_queue | 宿主查询 [1](../modern/game/extensions/counter_runtime.cpp#L553) [2](../modern/game/extensions/counter_runtime.cpp#L2152) | [`YR_CounterQueueV1`](../modern/game/extensions/counter_queue.h#L10) | —
`yr.counter.replay ABI 1` | 通用计数器单机回放 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L235) [2](../modern/game/extensions/yrpp_a.cpp#L666) | [`YR_CounterReplayV1`](../modern/game/extensions/counter_replay.h#L10) | [D048](../modern/EXTENSION-WORK.md?plain=1#L107) [D173](../modern/YRPP-X64-SDK.md?plain=1#L27)
`yr.country_crew ABI 1` | 国家乘员 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L202) [2](../src/techno.cpp#L11972) | [`YR_CountryCrewV1`](../modern/game/extensions/country_crew.h#L12) | [D198](../modern/YRPP-X64-SDK.md?plain=1#L298)
`yr.credits.text ABI 1` | 对局显示、资金文本与选择 | 宿主查询 [1](../src/credits.cpp#L157) | [`YR_CreditTextV1`](../modern/game/extensions/scenario_display.h#L27) | —
`yr.cursor_art ABI 1` | 光标素材 | 宿主查询 [1](../src/mouse.cpp#L296) | [`YR_CursorArtV1`](../modern/game/extensions/cursor_art.h#L11) | —
`yr.directional.armor ABI 1` | 方向装甲与来袭角度 | 宿主查询 [1](../modern/game/extensions/directional_hit.h#L14) | [`YR_DirectionalArmorV1`](../modern/game/extensions/directional_armor.h#L11) [`YR_DirectionalFactorV1`](../modern/game/extensions/directional_armor.h#L25) | [D049](../modern/EXTENSION-WORK.md?plain=1#L117) [D135](../modern/SHARED-PORT-REVIEW.md?plain=1#L9)
`yr.display.factory_bars ABI 1` | 工厂进度与样式 | 宿主查询 [1](../modern/game/extensions/factory_overlay.cpp#L34) [2](../modern/game/extensions/factory_overlay.cpp#L91) | [`YR_FactoryBarsV1`](../modern/game/extensions/factory_bars.h#L22) [`YR_ProgressBarsV1`](../modern/game/extensions/factory_bars.h#L40) | [D058](../modern/EXTENSION-WORK.md?plain=1#L300) [D062](../modern/EXTENSION-WORK.md?plain=1#L359) [D100](../modern/PHOBOS-EXTENSION.md?plain=1#L645) [D190](../modern/YRPP-X64-SDK.md?plain=1#L215)
`yr.effect.commands ABI 1` | 受控效果操作与场景变量 | 宿主发布 [1](../src/startup.cpp#L733) | [`YR_EffectCommandsV1`](../modern/game/extensions/scenario_commands_api.h#L22) | [D079](../modern/PHOBOS-EXTENSION.md?plain=1#L289) [D135](../modern/SHARED-PORT-REVIEW.md?plain=1#L9) [D141](../modern/YRPP-X64-ECS-HANDOFF.md?plain=1#L35)
`yr.engineer.rules ABI 1` | client_plans | 宿主查询 [1](../modern/game/extensions/extension_sidebar.cpp#L155) [2](../modern/game/extensions/extension_sidebar.cpp#L158) [3](../modern/game/extensions/rules_session.cpp#L205) [4](../src/infantry.cpp#L1085) | [`YR_EngineerAlertV1`](../modern/game/extensions/client_plans.h#L94) [`YR_EngineerRulesV1`](../modern/game/extensions/engineer_rules.h#L11) | [D060](../modern/EXTENSION-WORK.md?plain=1#L325) [D061](../modern/EXTENSION-WORK.md?plain=1#L344) [D201](../modern/YRPP-X64-SDK.md?plain=1#L356)
`yr.environment.effects ABI 1` | 场景地形与光照 | 宿主查询 [1](../modern/game/extensions/environment_relief.inc#L23) [2](../modern/game/extensions/environment_runtime.inc#L82) [3](../modern/game/extensions/environment_runtime.inc#L312) [4](../modern/game/extensions/environment_runtime.inc#L356) [5](../modern/game/extensions/optional_policies.h#L81) [6](../modern/game/extensions/rules_session.cpp#L556) | [`YR_EnvironmentLayersV1`](../modern/game/extensions/environment_policy.h#L28) [`YR_EnvironmentLightingV1`](../modern/game/extensions/environment_policy.h#L57) [`YR_EnvironmentReliefV1`](../modern/game/extensions/environment_policy.h#L86) [`YR_EnvironmentSurfaceV1`](../modern/game/extensions/environment_policy.h#L46) [`YR_EnvironmentTileV1`](../modern/game/extensions/environment_policy.h#L33) [`YR_EnvironmentV1`](../modern/game/extensions/environment_policy.h#L19) | [D049](../modern/EXTENSION-WORK.md?plain=1#L117) [D201](../modern/YRPP-X64-SDK.md?plain=1#L356)
`yr.events.local ABI 1` | 离线只读场景、对象与地图通知 | 宿主发布 [1](../modern/game/extensions/extension_host.cpp#L219) | [`YR_LocalEventsV1`](../modern/game/extensions/local_events_api.h#L34) | [D064](../modern/EXTENSION-WORK.md?plain=1#L391)
`yr.experience.display ABI 1` | yrpp_a_actions_api | 宿主查询 [1](../modern/game/extensions/selected_display.cpp#L904) | [`YR_ExperienceDisplayV1`](../modern/game/extensions/yrpp_a_actions_api.h#L591) | [D046](../modern/EXTENSION-WORK.md?plain=1#L52)
`yr.experience.growth ABI 1` | 经验换算与晋升 | 宿主查询 [1](../src/techno.cpp#L9339) | [`YR_GrowthV1`](../modern/game/extensions/experience_growth.h#L17) | [D049](../modern/EXTENSION-WORK.md?plain=1#L117)
`yr.health_bar ABI 1` | 血条 | 宿主查询 [1](../modern/game/extensions/extension_sidebar.cpp#L376) [2](../modern/game/extensions/shields.inc#L315) [3](../src/techno.cpp#L2792) | [`YR_HealthBarV1`](../modern/game/extensions/health_bar.h#L15) [`YR_ShieldStylesV1`](../modern/game/extensions/health_bar.h#L24) | [D049](../modern/EXTENSION-WORK.md?plain=1#L117) [D060](../modern/EXTENSION-WORK.md?plain=1#L325) [D061](../modern/EXTENSION-WORK.md?plain=1#L344) [D135](../modern/SHARED-PORT-REVIEW.md?plain=1#L9) [D169](../modern/YRPP-X64-S0.md?plain=1#L48)
`yr.ime_follow ABI 1` | 输入法跟随 | 宿主查询 [1](../src/msglist.cpp#L51) | [`YR_ImeFollowV1`](../modern/game/extensions/ime_follow.h#L18) | [D060](../modern/EXTENSION-WORK.md?plain=1#L325) [D062](../modern/EXTENSION-WORK.md?plain=1#L359) [D063](../modern/EXTENSION-WORK.md?plain=1#L378)
`yr.ini.keys ABI 1` | 按来源读取 INI 节内键名 | 宿主发布 [1](../src/startup.cpp#L731) | [`YR_IniKeysV1`](../modern/game/extensions/ini_keys.h#L18) | [D015](../modern/COMMON-API.md?plain=1#L91) [D049](../modern/EXTENSION-WORK.md?plain=1#L117) [D056](../modern/EXTENSION-WORK.md?plain=1#L280) [D141](../modern/YRPP-X64-ECS-HANDOFF.md?plain=1#L35)
`yr.input.group_order ABI 1` | yrpp_a_actions_api | 宿主查询 [1](../src/init.cpp#L6500) | [`YR_GroupOrderV1`](../modern/game/extensions/yrpp_a_actions_api.h#L581) | [D164](../modern/YRPP-X64-MODULES.md?plain=1#L145)
`yr.loadscreen ABI 1` | 载入画面 | 宿主查询 [1](../src/ldprgmgr.cpp#L823) | [`YR_LoadScreenV1`](../modern/game/extensions/loadscreen.h#L28) | [D060](../modern/EXTENSION-WORK.md?plain=1#L325)
`yr.local.disguise ABI 1` | yrpp_a_actions_api | 宿主查询 [1](../modern/game/extensions/yrpp_a.cpp#L1461) | [`YR_DisguiseViewV1`](../modern/game/extensions/yrpp_a_actions_api.h#L607) | —
`yr.local.session ABI 1` | yrpp_a_actions_api | 宿主查询 [1](../modern/game/extensions/yrpp_a.cpp#L840) | [`YR_LocalSessionV1`](../modern/game/extensions/yrpp_a_actions_api.h#L622) | —
`yr.loose.assets ABI 1` | 资源搜索路径 | 宿主查询 [1](../modern/game/extensions/control_session.cpp#L112) | [`YR_ArchiveAssetsV1`](../modern/game/extensions/loose_assets.h#L15) [`YR_ArchiveFilesV1`](../modern/game/extensions/loose_assets.h#L35) [`YR_ArchiveMountV1`](../modern/game/extensions/loose_assets.h#L28) [`YR_ArchivePriorityV1`](../modern/game/extensions/loose_assets.h#L22) [`YR_LooseAssetsV1`](../modern/game/extensions/loose_assets.h#L7) | [D039](../modern/EXTENSION-CONFIG.md?plain=1#L5) [D049](../modern/EXTENSION-WORK.md?plain=1#L117)
`yr.mission.display ABI 1` | 任务显示 | 宿主查询 [1](../modern/game/extensions/counter_runtime.cpp#L2787) | [`YR_MissionDisplayV1`](../modern/game/extensions/mission_display.h#L10) | [D011](../modern/COMMON-API.md?plain=1#L29) [D049](../modern/EXTENSION-WORK.md?plain=1#L117)
`yr.mouse_control ABI 1` | 鼠标控制 | 宿主查询 [1](../modern/game/extensions/mouse_control.h#L33) | [`YR_MouseControlV1`](../modern/game/extensions/mouse_control.h#L11) | —
`yr.observation.policy ABI 1` | 附加效果与命中 | 宿主查询 [1](../modern/game/extensions/observation_runtime.inc#L464) [2](../modern/game/extensions/observation_runtime.inc#L466) [3](../modern/game/extensions/observation_runtime.inc#L471) [4](../modern/game/extensions/observation_runtime.inc#L793) [5](../modern/game/extensions/observation_runtime.inc#L1238) [6](../modern/game/extensions/observation_runtime.inc#L2229) [7](../modern/game/extensions/optional_policies.h#L104) [8](../modern/game/extensions/rules_session.cpp#L238) [9](../modern/game/extensions/rules_session.cpp#L459) | [`YR_ObservationCycleV1`](../modern/game/extensions/observation_policy.h#L157) [`YR_ObservationGrowthV1`](../modern/game/extensions/observation_policy.h#L203) [`YR_ObservationPlansV1`](../modern/game/extensions/observation_policy.h#L165) [`YR_ObservationPolicyV1`](../modern/game/extensions/observation_policy.h#L123) [`YR_ObservationStepV1`](../modern/game/extensions/observation_policy.h#L195) | [D047](../modern/EXTENSION-WORK.md?plain=1#L69) [D049](../modern/EXTENSION-WORK.md?plain=1#L117)
`yr.power.enhancer ABI 1` | 电厂增幅 | 宿主查询 [1](../modern/game/building_index.cpp#L158) [2](../modern/game/building_index.cpp#L212) [3](../modern/game/extensions/mobile_power.inc#L34) [4](../modern/game/extensions/rules_session.cpp#L614) [5](../modern/game/extensions/rules_session.cpp#L797) [6](../modern/game/extensions/rules_session.cpp#L905) [7](../modern/game/extensions/yrpp_b_production.inc#L276) [8](../src/building.cpp#L9842) | [`YR_PowerEnhancerV1`](../modern/game/extensions/power_enhancer.h#L15) | [D013](../modern/COMMON-API.md?plain=1#L53) [D049](../modern/EXTENSION-WORK.md?plain=1#L117)
`yr.production.cash ABI 1` | 生产资金 | 宿主查询 [1](../modern/game/ares_bounty.cpp#L52) [2](../modern/game/ares_bounty.cpp#L60) [3](../modern/game/extensions/rules_session.cpp#L179) [4](../src/factory.cpp#L164) | [`YR_ProductionCashV1`](../modern/game/extensions/production_cash.h#L14) | [D060](../modern/EXTENSION-WORK.md?plain=1#L325)
`yr.production.dispatch ABI 1` | 多生产线、等待队列与分派 | 宿主查询 [1](../modern/game/extensions/airport.cpp#L36) [2](../modern/game/extensions/airport.cpp#L86) [3](../modern/game/extensions/airport_exit.cpp#L174) [4](../modern/game/extensions/optional_policies.h#L65) [5](../modern/game/extensions/production_lines.cpp#L135) [6](../modern/game/extensions/production_lines.cpp#L341) [7](../modern/game/extensions/rules_session.cpp#L161) | [`YR_DispatchQueueV1`](../modern/game/extensions/production_dispatch.h#L88) [`YR_DispatchUpgradeV1`](../modern/game/extensions/production_dispatch.h#L80) [`YR_DispatchV1`](../modern/game/extensions/production_dispatch.h#L21) | [D058](../modern/EXTENSION-WORK.md?plain=1#L300) [D061](../modern/EXTENSION-WORK.md?plain=1#L344) [D062](../modern/EXTENSION-WORK.md?plain=1#L359) [D063](../modern/EXTENSION-WORK.md?plain=1#L378)
`yr.production.gate ABI 1` | 生产资格 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L199) | [`YR_ProductionGateV1`](../modern/game/extensions/production_gate.h#L13) | —
`yr.production.progress ABI 1` | 工厂进度与样式 | 宿主查询 [1](../modern/game/extensions/factory_overlay.cpp#L43) | [`YR_ProducerProgressV1`](../modern/game/extensions/factory_bars.h#L13) | [D058](../modern/EXTENSION-WORK.md?plain=1#L300) [D062](../modern/EXTENSION-WORK.md?plain=1#L359) [D100](../modern/PHOBOS-EXTENSION.md?plain=1#L645)
`yr.production.queue ABI 1` | 建筑排队 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L185) | [`YR_QueuePolicyV1`](../modern/game/extensions/queue_policy.h#L6) | [D058](../modern/EXTENSION-WORK.md?plain=1#L300)
`yr.projectile.rules ABI 1` | 弹体、超武、世界、美术与 AI 规则 | 宿主查询 [1](../modern/game/extensions/phase3_rules.cpp#L68) | [`YR_ProjectileRulesV1`](../modern/game/extensions/phase3_rules_api.h#L444) | —
`yr.reactor.power ABI 1` | 反应堆电力 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L182) [2](../src/building.cpp#L9783) [3](../src/cargo.cpp#L114) | [`YR_ReactorPowerV1`](../modern/game/extensions/reactor_power.h#L10) | [D060](../modern/EXTENSION-WORK.md?plain=1#L325) [D061](../modern/EXTENSION-WORK.md?plain=1#L344)
`yr.recruit.identity ABI 1` | 招募身份 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L188) | [`YR_RecruitIdentityV1`](../modern/game/extensions/recruit_identity.h#L12) | —
`yr.refund ABI 1` | 退款与回收 | 宿主查询 [1](../modern/game/extensions/refund.h#L32) [2](../modern/game/extensions/rules_session.cpp#L176) | [`YR_RefundV1`](../modern/game/extensions/refund.h#L12) | —
`yr.render.device ABI 1` | 本地 DX11 设备代次、可见战场合成与逐帧参数 | 宿主发布 [1](../src/startup.cpp#L725) | [`YR_RenderDeviceV1`](../modern/game/extensions/render_api.h#L52) | [D008](../modern/COMMON-API.md?plain=1#L5) [D045](../modern/EXTENSION-WORK.md?plain=1#L25) [D125](../modern/RENDER-API.md?plain=1#L7) [D171](../modern/YRPP-X64-SDK.md?plain=1#L5)
`yr.render.pass ABI 1` | 本地 DX11 设备代次、可见战场合成与逐帧参数 | 宿主发布 [1](../src/startup.cpp#L727) | [`YR_RenderPassV1`](../modern/game/extensions/render_api.h#L191) | [D008](../modern/COMMON-API.md?plain=1#L5) [D045](../modern/EXTENSION-WORK.md?plain=1#L25) [D125](../modern/RENDER-API.md?plain=1#L7) [D126](../modern/RENDER-API.md?plain=1#L23) [D171](../modern/YRPP-X64-SDK.md?plain=1#L5)
`yr.resource.files ABI 1` | resource_files | 宿主查询 [1](../modern/game/extensions/control_session.cpp#L62) [2](../modern/game/extensions/control_session.cpp#L73) [3](../modern/game/extensions/control_session.cpp#L98) [4](../modern/game/extensions/yard_ui.cpp#L162) | [`YR_ResourceBatchV1`](../modern/game/extensions/resource_files.h#L19) [`YR_ResourceFilesV1`](../modern/game/extensions/resource_files.h#L10) | [D039](../modern/EXTENSION-CONFIG.md?plain=1#L5)
`yr.rules.sync ABI 1` | 联机和录像共享规则 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L234) | [`YR_SyncedRulesV1`](../modern/game/extensions/synced_rules.h#L14) | [D048](../modern/EXTENSION-WORK.md?plain=1#L107) [D174](../modern/YRPP-X64-SDK.md?plain=1#L35)
`yr.scenario.display ABI 1` | 对局显示、资金文本与选择 | 宿主查询 [1](../modern/game/extensions/extension_sidebar.cpp#L374) [2](../modern/game/extensions/extension_sidebar.cpp#L462) [3](../modern/game/extensions/extension_sidebar.cpp#L468) [4](../modern/game/extensions/observer_sidebar.inc#L409) [5](../src/scenario.cpp#L2630) | [`YR_ScenarioDisplayV1`](../modern/game/extensions/scenario_display.h#L9) [`YR_ScenarioObserverV1`](../modern/game/extensions/scenario_display.h#L22) | [D060](../modern/EXTENSION-WORK.md?plain=1#L325) [D061](../modern/EXTENSION-WORK.md?plain=1#L344) [D062](../modern/EXTENSION-WORK.md?plain=1#L359) [D063](../modern/EXTENSION-WORK.md?plain=1#L378)
`yr.scenario.variables ABI 1` | 受控效果操作与场景变量 | 宿主发布 [1](../src/startup.cpp#L735) | [`YR_ScenarioUpsertV1`](../modern/game/extensions/scenario_commands_api.h#L54) [`YR_ScenarioVariablesV1`](../modern/game/extensions/scenario_commands_api.h#L36) | [D079](../modern/PHOBOS-EXTENSION.md?plain=1#L289) [D141](../modern/YRPP-X64-ECS-HANDOFF.md?plain=1#L35) [D181](../modern/YRPP-X64-SDK.md?plain=1#L137)
`yr.selection.filter ABI 1` | 对局显示、资金文本与选择 | 宿主查询 [1](../modern/game/extensions/extension_sidebar.cpp#L375) [2](../src/object.cpp#L594) | [`YR_SelectionV1`](../modern/game/extensions/scenario_display.h#L33) | —
`yr.settlement ABI 1` | 载员逃生与击杀经验 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L567) [2](../modern/game/extensions/rules_session.cpp#L660) [3](../src/foot.cpp#L5429) [4](../src/techno.cpp#L9523) | [`YR_SettlementEventsV1`](../modern/game/extensions/settlement_api.h#L36) | [D057](../modern/EXTENSION-WORK.md?plain=1#L286)
`yr.shield.policy ABI 1` | phobos_rule_views | 宿主查询 [1](../modern/game/extensions/rule_views.cpp#L316) [2](../modern/game/extensions/shields.inc#L75) [3](../modern/game/extensions/shields.inc#L100) [4](../modern/game/extensions/shields.inc#L127) [5](../modern/game/extensions/shields.inc#L200) [6](../modern/game/extensions/shields.inc#L329) [7](../modern/game/extensions/shields.inc#L350) [8](../modern/game/extensions/shields.inc#L402) [9](../modern/game/extensions/shields.inc#L414) [10](../modern/game/extensions/shields.inc#L466) [11](../modern/game/extensions/shields.inc#L469) [12](../modern/game/extensions/shields.inc#L516) [13](../modern/game/extensions/shields.inc#L522) [14](../modern/game/extensions/shields.inc#L542) [15](../modern/game/extensions/shields.inc#L708) [16](../modern/game/extensions/shields.inc#L719) [17](../src/rules.cpp#L1159) | [`PH_ShieldArtV1`](../modern/game/extensions/phobos_rule_views.h#L373) [`PH_ShieldBindingV1`](../modern/game/extensions/phobos_rule_views.h#L470) [`PH_ShieldBreakPlansV1`](../modern/game/extensions/phobos_rule_views.h#L362) [`PH_ShieldCarrierV1`](../modern/game/extensions/phobos_rule_views.h#L342) [`PH_ShieldFullV1`](../modern/game/extensions/phobos_rule_views.h#L457) [`PH_ShieldPlansV1`](../modern/game/extensions/phobos_rule_views.h#L333) [`PH_ShieldRuntimeV1`](../modern/game/extensions/phobos_rule_views.h#L398) [`PH_ShieldSignedV1`](../modern/game/extensions/phobos_rule_views.h#L381) [`PhobosShieldRulesV1`](../modern/game/extensions/phobos_rule_views.h#L325) [`YR_ShieldPolicyV1`](../modern/game/extensions/shield_policy.h#L12) | [D011](../modern/COMMON-API.md?plain=1#L29) [D049](../modern/EXTENSION-WORK.md?plain=1#L117) [D135](../modern/SHARED-PORT-REVIEW.md?plain=1#L9) [D167](../modern/YRPP-X64-S0.md?plain=1#L7) [D177](../modern/YRPP-X64-SDK.md?plain=1#L77) [D186](../modern/YRPP-X64-SDK.md?plain=1#L180) [D210](../modern/YRPP-X64-SDK.md?plain=1#L435)
`yr.sidebar.yard_skin ABI 1` | 建造场皮肤 | 宿主查询 [1](../modern/game/extensions/yard_ui.cpp#L188) | [`YR_YardSkinV1`](../modern/game/extensions/yard_skin.h#L19) | [D060](../modern/EXTENSION-WORK.md?plain=1#L325) [D061](../modern/EXTENSION-WORK.md?plain=1#L344) [D062](../modern/EXTENSION-WORK.md?plain=1#L359) [D063](../modern/EXTENSION-WORK.md?plain=1#L378) [D080](../modern/PHOBOS-EXTENSION.md?plain=1#L311)
`yr.simulation.actions ABI 1` | yrpp_a_actions_api | 宿主发布 [1](../src/startup.cpp#L745) | [`YR_ActionsV1`](../modern/game/extensions/yrpp_a_actions_api.h#L347) [`YR_CarrierActionsV1`](../modern/game/extensions/yrpp_a_actions_api.h#L496) [`YR_ProjectileActionsV1`](../modern/game/extensions/yrpp_a_actions_api.h#L567) [`YR_QuickActionsV1`](../modern/game/extensions/yrpp_a_actions_api.h#L535) [`YR_RetirementActionsV1`](../modern/game/extensions/yrpp_a_actions_api.h#L510) | [D074](../modern/PHOBOS-EXTENSION.md?plain=1#L135) [D187](../modern/YRPP-X64-SDK.md?plain=1#L188) [D198](../modern/YRPP-X64-SDK.md?plain=1#L298)
`yr.simulation.dictionary ABI 1` | yrpp_a_api | 宿主发布 [1](../src/startup.cpp#L741) | [`YR_DictionaryV1`](../modern/game/extensions/yrpp_a_api.h#L56) | [D198](../modern/YRPP-X64-SDK.md?plain=1#L298)
`yr.simulation.modules ABI 1` | yrpp_a_api | 宿主发布 [1](../src/startup.cpp#L737) | [`YR_ModulesV1`](../modern/game/extensions/yrpp_a_api.h#L60) | [D198](../modern/YRPP-X64-SDK.md?plain=1#L298)
`yr.simulation.references ABI 1` | yrpp_a_refs_api | 宿主发布 [1](../src/startup.cpp#L743) | [`YR_ReferencesV1`](../modern/game/extensions/yrpp_a_refs_api.h#L24) | [D198](../modern/YRPP-X64-SDK.md?plain=1#L298)
`yr.simulation.space ABI 1` | yrpp_a_space_api | 宿主发布 [1](../src/startup.cpp#L747) | [`YR_SpaceV1`](../modern/game/extensions/yrpp_a_space_api.h#L73) | [D198](../modern/YRPP-X64-SDK.md?plain=1#L298) [D202](../modern/YRPP-X64-SDK.md?plain=1#L372)
`yr.simulation.sync ABI 1` | yrpp_a_sync_api | 宿主发布 [1](../src/startup.cpp#L739) | [`YR_ModuleSyncV1`](../modern/game/extensions/yrpp_a_sync_api.h#L36) | [D198](../modern/YRPP-X64-SDK.md?plain=1#L298)
`yr.simulation.v1 ABI 1` | 模拟随机数与延后捕获 | 宿主发布 [1](../src/startup.cpp#L759) | [`YR_SimulationV1`](../modern/game/extensions/simulation_api.h#L21) | [D042](../modern/EXTENSION-PORTING.md?plain=1#L223) [D058](../modern/EXTENSION-WORK.md?plain=1#L300) [D079](../modern/PHOBOS-EXTENSION.md?plain=1#L289) [D141](../modern/YRPP-X64-ECS-HANDOFF.md?plain=1#L35) [D148](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2212) [D168](../modern/YRPP-X64-S0.md?plain=1#L41)
`yr.simulation.world ABI 1` | yrpp_a_api | 宿主发布 [1](../src/startup.cpp#L749) | [`YR_WorldV1`](../modern/game/extensions/yrpp_a_api.h#L96) | [D198](../modern/YRPP-X64-SDK.md?plain=1#L298)
`yr.super.action ABI 1` | 超武操作分类 | 宿主查询 [1](../modern/game/extensions/optional_policies.h#L91) [2](../modern/game/extensions/rules_session.cpp#L110) | [`YR_SuperActionV1`](../modern/game/extensions/super_action.h#L10) [`YR_SuperRouteV1`](../modern/game/extensions/super_action.h#L21) | [D049](../modern/EXTENSION-WORK.md?plain=1#L117)
`yr.super.rules ABI 1` | yrpp_b2_plans | 宿主查询 [1](../modern/game/extensions/phase3_rules.cpp#L70) [2](../modern/game/extensions/rules_session.cpp#L572) [3](../modern/game/extensions/yrpp_b2_access.h#L37) | [`YR_SuperPlansV1`](../modern/game/extensions/yrpp_b2_plans.h#L20) [`YR_SuperRulesV1`](../modern/game/extensions/phase3_rules_api.h#L458) | [D050](../modern/EXTENSION-WORK.md?plain=1#L167) [D051](../modern/EXTENSION-WORK.md?plain=1#L180) [D135](../modern/SHARED-PORT-REVIEW.md?plain=1#L9)
`yr.tactical.zoom ABI 1` | 视角与缩放 | 宿主查询 [1](../modern/game/battlefield_camera.cpp#L573) [2](../modern/game/battlefield_camera.cpp#L838) | [`YR_TacticalZoomV1`](../modern/game/extensions/tactical_zoom.h#L21) | [D060](../modern/EXTENSION-WORK.md?plain=1#L325)
`yr.techno.reader ABI 1` | 对象、类型、效果摘要、所属方关系与分层地格 | 宿主发布 [1](../src/startup.cpp#L729) | [`YR_TechnoReaderV1`](../modern/game/extensions/techno_ref_api.h#L179) | [D042](../modern/EXTENSION-PORTING.md?plain=1#L223) [D049](../modern/EXTENSION-WORK.md?plain=1#L117) [D058](../modern/EXTENSION-WORK.md?plain=1#L300) [D064](../modern/EXTENSION-WORK.md?plain=1#L391) [D065](../modern/EXTENSION-WORK.md?plain=1#L401) [D078](../modern/PHOBOS-EXTENSION.md?plain=1#L275) [D079](../modern/PHOBOS-EXTENSION.md?plain=1#L289) [D137](../modern/YRPP-X64-AUDIT.md?plain=1#L33) [D141](../modern/YRPP-X64-ECS-HANDOFF.md?plain=1#L35) [D145](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2102) [D147](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2191) [D152](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2338) [D168](../modern/YRPP-X64-S0.md?plain=1#L41)
`yr.techno.stance ABI 1` | stance_api | 宿主发布 [1](../src/startup.cpp#L751) | [`YR_StanceV1`](../modern/game/extensions/stance_api.h#L9) | —
`yr.text_action ABI 1` | 过场与字幕 | 宿主查询 [1](../src/taction.cpp#L1031) | [`YR_TextActionV1`](../modern/game/extensions/cinema.h#L35) | [D060](../modern/EXTENSION-WORK.md?plain=1#L325) [D080](../modern/PHOBOS-EXTENSION.md?plain=1#L311)
`yr.ui.controls ABI 1` | 本地控件、布局、分页与输入 | 宿主发布 [1](../modern/game/extensions/extension_host.cpp#L220) | [`YR_ControlsV1`](../modern/game/extensions/controls_api.h#L62) | [D065](../modern/EXTENSION-WORK.md?plain=1#L401)
`yr.unit.override ABI 1` | yrpp_b3_plans | 宿主查询 [1](../modern/game/extensions/yrpp_unit_override_access.h#L9) | [`YR_UnitOverrideV1`](../modern/game/extensions/yrpp_b3_plans.h#L224) | [D186](../modern/YRPP-X64-SDK.md?plain=1#L180) [D195](../modern/YRPP-X64-SDK.md?plain=1#L235) [D204](../modern/YRPP-X64-SDK.md?plain=1#L392)
`yr.unit.policy ABI 1` | yrpp_b3_plans | 宿主查询 [1](../modern/game/extensions/patient_round.inc#L5) [2](../modern/game/extensions/rules_session.cpp#L239) [3](../modern/game/extensions/rules_session.cpp#L550) [4](../modern/game/extensions/unit_runtime.h#L33) [5](../modern/game/extensions/unit_runtime.h#L41) [6](../modern/game/extensions/unit_runtime.h#L43) [7](../modern/game/extensions/yrpp_b3_policy.inc#L12) | [`YR_PatientPlansV1`](../modern/game/extensions/yrpp_b3_plans.h#L203) [`YR_UnitPlansV1`](../modern/game/extensions/yrpp_b3_plans.h#L189) [`YR_UnitPolicyV1`](../modern/game/extensions/unit_policy.h#L136) | [D049](../modern/EXTENSION-WORK.md?plain=1#L117) [D050](../modern/EXTENSION-WORK.md?plain=1#L167) [D195](../modern/YRPP-X64-SDK.md?plain=1#L235)
`yr.weapon.policy ABI 1` | yrpp_b3_plans | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L552) [2](../modern/game/extensions/rules_session.cpp#L820) [3](../modern/game/extensions/weapon_behavior.inc#L116) [4](../modern/game/extensions/weapon_runtime.h#L13) [5](../modern/game/extensions/yrpp_b3_policy.inc#L76) [6](../modern/game/extensions/yrpp_b3_policy.inc#L82) | [`YR_WeaponPlansV1`](../modern/game/extensions/yrpp_b3_plans.h#L254) [`YR_WeaponPolicyV1`](../modern/game/extensions/weapon_policy.h#L41) | [D049](../modern/EXTENSION-WORK.md?plain=1#L117)
`yr.world.override ABI 1` | yrpp_b2_plans | 宿主查询 [1](../modern/game/extensions/yrpp_world_override_access.h#L10) | [`YR_WorldOverrideV1`](../modern/game/extensions/yrpp_b2_plans.h#L211) | [D186](../modern/YRPP-X64-SDK.md?plain=1#L180) [D194](../modern/YRPP-X64-SDK.md?plain=1#L231) [D204](../modern/YRPP-X64-SDK.md?plain=1#L392) [D205](../modern/YRPP-X64-SDK.md?plain=1#L396)
`yr.world.rules ABI 1` | yrpp_b2_plans | 宿主查询 [1](../modern/game/extensions/phase3_rules.cpp#L69) [2](../modern/game/extensions/phase3_rules.cpp#L151) [3](../modern/game/extensions/phase3_rules.cpp#L152) [4](../modern/game/extensions/phase3_rules.cpp#L153) [5](../modern/game/extensions/yrpp_b2_access.h#L30) [6](../modern/game/extensions/yrpp_b2_access.h#L34) [7](../modern/game/extensions/yrpp_b2_followup_access.h#L9) | [`YR_BuildPlansV1`](../modern/game/extensions/yrpp_b2_plans.h#L144) [`YR_MapPlansV1`](../modern/game/extensions/yrpp_b2_plans.h#L115) [`YR_WorldChoicesV1`](../modern/game/extensions/yrpp_b2_plans.h#L199) [`YR_WorldRulesV1`](../modern/game/extensions/phase3_rules_api.h#L468) | [D194](../modern/YRPP-X64-SDK.md?plain=1#L231)

## 扩展接口

### 成就记录 · [achievement.h](../modern/game/extensions/achievement.h)

引用本头文件的章节　[D012](../modern/COMMON-API.md?plain=1#L42) [D014](../modern/COMMON-API.md?plain=1#L67)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_ImmediateRecordV1`](../modern/game/extensions/achievement.h#L7) | `uint32_t match[4], sequence; int32_t parameter, frames, cash` | —
结构 | [`YR_AchievementV1`](../modern/game/extensions/achievement.h#L11) | `uint32_t struct_size` | —
表成员 | [`YR_AchievementV1.configure`](../modern/game/extensions/achievement.h#L14) | `int32_t (__cdecl *configure)(const YR_SidebarConfigV2*,YR_ListEntriesV1)` | —
表成员 | [`YR_AchievementV1.accept`](../modern/game/extensions/achievement.h#L16) | `int32_t (__cdecl *accept)(const char* id)` | —
表成员 | [`YR_AchievementV1.record`](../modern/game/extensions/achievement.h#L19) | `int32_t (__cdecl *record)(const char* id,const YR_ImmediateRecordV1*)` | —
结构 | [`YR_AchievementStatsV1`](../modern/game/extensions/achievement.h#L21) | `YR_AchievementV1 base` | —
表成员 · 可选 | [`YR_AchievementStatsV1.record_stats`](../modern/game/extensions/achievement.h#L24) | `int32_t (__cdecl *record_stats)(const char*,const YR_ImmediateRecordV1*,int32_t,int32_t,int32_t)` | —
枚举 | [`YR_RECORD_IMMEDIATE`](../modern/game/extensions/achievement.h#L26) | `enum { YR_RECORD_IMMEDIATE=1,YR_RECORD_WIN,YR_RECORD_LOSS,YR_RECORD_END }` | —
结构 | [`YR_AchievementTimingV1`](../modern/game/extensions/achievement.h#L27) | `YR_AchievementStatsV1 base` | —
表成员 | [`YR_AchievementTimingV1.timing`](../modern/game/extensions/achievement.h#L31) | `int32_t (__cdecl *timing)(const char*)` | —
表成员 | [`YR_AchievementTimingV1.finish`](../modern/game/extensions/achievement.h#L32) | `int32_t (__cdecl *finish)(const char*,const YR_ImmediateRecordV1*,int32_t,int32_t,int32_t,int32_t won)` | —
枚举 | [`YR_SPAWN_SOURCE`](../modern/game/extensions/achievement.h#L36) | `enum { YR_SPAWN_SOURCE=1, YR_SPAWN_LANDED=2, YR_SPAWN_RELEASE=3 }` | —
结构 | [`YR_SpawnObservationV1`](../modern/game/extensions/achievement.h#L37) | `uint32_t struct_size, phase; uint64_t animation; int32_t local_house, owner, source_owner; const char *type, *source_type` | —
结构 | [`YR_AchievementSpawnV1`](../modern/game/extensions/achievement.h#L43) | `YR_AchievementTimingV1 base` | —
表成员 | [`YR_AchievementSpawnV1.observe_spawn`](../modern/game/extensions/achievement.h#L45) | `int32_t (__cdecl *observe_spawn)(const YR_SpawnObservationV1*)` | —
结构 | [`YR_SpawnMetricV1`](../modern/game/extensions/achievement.h#L47) | `char id[32]; int32_t parameter` | —
结构 | [`YR_AchievementMetricV1`](../modern/game/extensions/achievement.h#L54) | `YR_AchievementSpawnV1 base` | [D203](../modern/YRPP-X64-SDK.md?plain=1#L378)
表成员 | [`YR_AchievementMetricV1.spawn_metric`](../modern/game/extensions/achievement.h#L56) | `int32_t (__cdecl *spawn_metric)(YR_SpawnMetricV1* out,uint32_t capacity)` | —
枚举 | [`YR_CHALLENGE_TANK`](../modern/game/extensions/achievement.h#L62) | `enum { YR_CHALLENGE_TANK=1, YR_CHALLENGE_WING=2, YR_CHALLENGE_HERO=4, YR_CHALLENGE_BUFFS=8 }` | —
结构 | [`YR_ChallengeEventV1`](../modern/game/extensions/achievement.h#L63) | `uint32_t struct_size, kind, match[4]; int32_t identity, value; const char *type, *description` | —
结构 | [`YR_AchievementBattleV1`](../modern/game/extensions/achievement.h#L68) | `YR_AchievementMetricV1 base` | [D046](../modern/EXTENSION-WORK.md?plain=1#L52)
表成员 | [`YR_AchievementBattleV1.challenge_mask`](../modern/game/extensions/achievement.h#L70) | `uint32_t (__cdecl *challenge_mask)(void)` | —
表成员 | [`YR_AchievementBattleV1.challenge`](../modern/game/extensions/achievement.h#L72) | `int32_t (__cdecl *challenge)(const YR_ChallengeEventV1*)` | —
枚举 | [`YR_SESSION_MULTIPLAYER`](../modern/game/extensions/achievement.h#L74) | `enum { YR_SESSION_MULTIPLAYER=0, YR_SESSION_CAMPAIGN=1, YR_SESSION_SKIRMISH=2 }` | —
结构 | [`YR_AchievementSessionV1`](../modern/game/extensions/achievement.h#L79) | `YR_AchievementBattleV1 base` | —
表成员 | [`YR_AchievementSessionV1.session`](../modern/game/extensions/achievement.h#L82) | `int32_t (__cdecl *session)(uint32_t type)` | —
枚举 | [`YR_ACH_COUNT_ALLIES`](../modern/game/extensions/achievement.h#L87) | `enum { YR_ACH_COUNT_ALLIES=1, YR_ACH_COUNT_NEUTRAL=2, YR_ACH_EVENT_RULES=4 }` | —
结构 | [`YR_AchievementFlagV1`](../modern/game/extensions/achievement.h#L88) | `const char* id; int64_t value` | —
结构 | [`YR_AchievementSnapshotV1`](../modern/game/extensions/achievement.h#L89) | `uint32_t struct_size,match[4],sequence,session,result,phase; int64_t frames,unit_kills,building_kills,unit_losses,building_losses,kill_value,cash,net_cash,points,score; int32_t parameter,has_score; const char* outcome_tag; uint32_t flag_count; const YR_AchievementFlagV1* flags` | —
结构 | [`YR_AchievementOutcomeV1`](../modern/game/extensions/achievement.h#L98) | `YR_AchievementSessionV1 base` | [D212](../modern/YRPP-X64-SDK.md?plain=1#L455)
表成员 | [`YR_AchievementOutcomeV1.options`](../modern/game/extensions/achievement.h#L100) | `uint32_t (__cdecl *options)(void)` | —
表成员 | [`YR_AchievementOutcomeV1.outcome`](../modern/game/extensions/achievement.h#L101) | `int32_t (__cdecl *outcome)(const YR_AchievementSnapshotV1*)` | —
表成员 | [`YR_AchievementOutcomeV1.record_context`](../modern/game/extensions/achievement.h#L102) | `int32_t (__cdecl *record_context)(const char*,const YR_AchievementSnapshotV1*)` | —

### 建筑邻接 · [adjacency_api.h](../modern/game/extensions/adjacency_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`PH_ADJ_FILTER`](../modern/game/extensions/adjacency_api.h#L6) | `enum { PH_ADJ_FILTER = 1, PH_ADJ_VETO = 2, PH_ADJ_NO_BUILDUP = 4 }` | —
结构 | [`PhobosAdjacencyV1`](../modern/game/extensions/adjacency_api.h#L11) | `uint32_t struct_size` | —
表成员 | [`PhobosAdjacencyV1.flags`](../modern/game/extensions/adjacency_api.h#L16) | `uint32_t (__cdecl *flags)(int32_t target)` | —

### AI 触发条件 · [ai_conditions_api.h](../modern/game/extensions/ai_conditions_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`PH_AI_INVALID`](../modern/game/extensions/ai_conditions_api.h#L6) | `enum { PH_AI_INVALID, PH_AI_ALL, PH_AI_ANY, PH_AI_NOT, PH_AI_COUNT, PH_AI_PREREQUISITE, PH_AI_MONEY, PH_AI_POWER_SURPLUS, PH_AI_LOW_POWER, PH_AI_SUPER_WEAPON, PH_AI_TECH_ROUTE, PH_AI_CAPTURE_RAIDS }` | —
枚举 | [`PH_AI_SELF`](../modern/game/extensions/ai_conditions_api.h#L7) | `enum { PH_AI_SELF, PH_AI_ENEMY, PH_AI_NEUTRAL }` | —
枚举 | [`PH_AI_LESS`](../modern/game/extensions/ai_conditions_api.h#L8) | `enum { PH_AI_LESS, PH_AI_LESS_EQUAL, PH_AI_EQUAL, PH_AI_GREATER_EQUAL, PH_AI_GREATER, PH_AI_NOT_EQUAL }` | —
结构 | [`PH_AIConditionNodeV1`](../modern/game/extensions/ai_conditions_api.h#L9) | `double value; int32_t object; uint32_t first, count; uint32_t kind, subject, compare` | —
结构 | [`PH_AIConditionGraphV1`](../modern/game/extensions/ai_conditions_api.h#L15) | `const PH_AIConditionNodeV1* nodes; const uint32_t* edges; uint32_t node_count, edge_count` | —
结构 | [`PH_AIConditionCacheV1`](../modern/game/extensions/ai_conditions_api.h#L20) | `uint64_t serial; int32_t result` | —
回调类型 | [`PH_AIConditionReadV1`](../modern/game/extensions/ai_conditions_api.h#L23) | `typedef int32_t (__cdecl *PH_AIConditionReadV1)(void*, uint32_t kind, uint32_t subject, int32_t object, double*)` | —
结构 | [`PhobosAIConditionsV1`](../modern/game/extensions/ai_conditions_api.h#L24) | `uint32_t struct_size, semantics` | —
表成员 | [`PhobosAIConditionsV1.validate`](../modern/game/extensions/ai_conditions_api.h#L28) | `int32_t (__cdecl *validate)(const PH_AIConditionGraphV1*, uint32_t* depth, uint32_t capacity)` | —
表成员 | [`PhobosAIConditionsV1.evaluate`](../modern/game/extensions/ai_conditions_api.h#L32) | `int32_t (__cdecl *evaluate)(const PH_AIConditionGraphV1*, uint32_t root, PH_AIConditionCacheV1*, uint32_t capacity, uint64_t serial, void* context, PH_AIConditionReadV1)` | —

### ai_field_api · [ai_field_api.h](../modern/game/extensions/ai_field_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`PH_FieldSettingsV1`](../modern/game/extensions/ai_field_api.h#L8) | `int32_t mode,diagnostics,trace,scan,interval,arbitrate,submit,reserve,candidates,factories,age_step,age_limit; int32_t support,combat_deploy,radius,naval_radius,chase,naval_chase,quiet,duration,responders; int32_t garrison,max_unready,reactive,defense_quiet,defense_reserve; int32_t assault_period,assault_budget,forward_bases,rescue,avoid,map_adapt; double naval_weight,air_weight; int32_t probe; int32_t defense_predict; double defense_lookahead` | —
结构 | [`PH_GarrisonEntryV1`](../modern/game/extensions/ai_field_api.h#L18) | `int32_t type,count` | —
结构 | [`PH_GarrisonPlanV1`](../modern/game/extensions/ai_field_api.h#L19) | `int32_t count,total,roles,priority,allowed; PH_GarrisonEntryV1 entries[64]` | —
回调类型 | [`PH_AIResolveV1`](../modern/game/extensions/ai_field_api.h#L23) | `typedef int32_t (__cdecl *PH_AIResolveV1)(void*,const char*,int32_t tank)` | —
回调类型 | [`PH_AICountryV1`](../modern/game/extensions/ai_field_api.h#L24) | `typedef int32_t (__cdecl *PH_AICountryV1)(void*,const char*)` | —
回调类型 | [`PH_AIPlanSinkV1`](../modern/game/extensions/ai_field_api.h#L25) | `typedef int32_t (__cdecl *PH_AIPlanSinkV1)(void*,const PH_GarrisonPlanV1*)` | —
结构 | [`PH_SupportIncidentV1`](../modern/game/extensions/ai_field_api.h#L26) | `int32_t protect_x,protect_y,attacker_x,attacker_y,frame,last_damage; int32_t active,hostile,visible,victim_alive,victim_ours,sea,discovered_sea,cross_domain` | —
结构 | [`PH_SupportOrderV1`](../modern/game/extensions/ai_field_api.h#L30) | `int32_t protect_x,protect_y,home_x,home_y,unit_x,unit_y,target_x,target_y,now,started; int32_t active,same_task,live_target,in_range,sea,air` | —
结构 | [`PH_TaskWalletV1`](../modern/game/extensions/ai_field_api.h#L34) | `int32_t money,fragile; int64_t unpaid,promised` | —
结构 | [`PH_TaskOfferV1`](../modern/game/extensions/ai_field_api.h#L35) | `int32_t source,recovery,air_defense,attacked,cost,startup,age; int64_t credit` | —
结构 | [`PhobosAIFieldV1`](../modern/game/extensions/ai_field_api.h#L36) | `uint32_t struct_size,semantics` | —
表成员 | [`PhobosAIFieldV1.settings`](../modern/game/extensions/ai_field_api.h#L38) | `int32_t (__cdecl *settings)(const YR_SidebarConfigV2*,PH_FieldSettingsV1*)` | —
表成员 | [`PhobosAIFieldV1.garrison`](../modern/game/extensions/ai_field_api.h#L40) | `int32_t (__cdecl *garrison)(const YR_SidebarConfigV2*,const char* building,int32_t tank, int32_t capacity,void*,PH_AIResolveV1,PH_AICountryV1,PH_AIPlanSinkV1)` | —
表成员 | [`PhobosAIFieldV1.support_offer`](../modern/game/extensions/ai_field_api.h#L42) | `int32_t (__cdecl *support_offer)(const PH_FieldSettingsV1*,const PH_SupportIncidentV1*,int32_t assigned,int32_t ready,int32_t in_range)` | —
表成员 | [`PhobosAIFieldV1.support_review`](../modern/game/extensions/ai_field_api.h#L44) | `int32_t (__cdecl *support_review)(const PH_FieldSettingsV1*,const PH_SupportOrderV1*,int32_t threat)` | —
表成员 | [`PhobosAIFieldV1.arbitrate`](../modern/game/extensions/ai_field_api.h#L45) | `int32_t (__cdecl *arbitrate)(const PH_FieldSettingsV1*,const PH_TaskWalletV1*,const PH_TaskOfferV1*)` | —
表成员 | [`PhobosAIFieldV1.assault_wave`](../modern/game/extensions/ai_field_api.h#L46) | `int32_t (__cdecl *assault_wave)(const PH_FieldSettingsV1*,int32_t frame,int32_t slot,int32_t roster,int32_t epoch)` | —
表成员 | [`PhobosAIFieldV1.type_options`](../modern/game/extensions/ai_field_api.h#L47) | `int32_t (__cdecl *type_options)(const YR_SidebarConfigV2*,const char*,double* spacing,int32_t* deploy)` | —
表成员 | [`PhobosAIFieldV1.map_weight`](../modern/game/extensions/ai_field_api.h#L48) | `int32_t (__cdecl *map_weight)(const PH_FieldSettingsV1*,int32_t native,int32_t roles,int32_t known,int32_t island)` | —

### 机场出厂 · [airport_exit.h](../modern/game/extensions/airport_exit.h)

引用本头文件的章节　[D058](../modern/EXTENSION-WORK.md?plain=1#L300)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`PhobosAirportExitV1`](../modern/game/extensions/airport_exit.h#L6) | `uint32_t struct_size, semantics` | —
表成员 | [`PhobosAirportExitV1.configure`](../modern/game/extensions/airport_exit.h#L10) | `int32_t (__cdecl *configure)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,int32_t,int32_t* xyz)` | —
结构 | [`PhobosAircraftEntryV1`](../modern/game/extensions/airport_exit.h#L12) | `PhobosAirportExitV1 base` | —
表成员 · 可选 | [`PhobosAircraftEntryV1.distance`](../modern/game/extensions/airport_exit.h#L15) | `int32_t (__cdecl *distance)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,int32_t*)` | —
结构 | [`YR_AirportProxyV1`](../modern/game/extensions/airport_exit.h#L20) | `uint32_t struct_size; char type[128]` | —
结构 | [`YR_AirportPlansV1`](../modern/game/extensions/airport_exit.h#L21) | `PhobosAircraftEntryV1 base` | —
表成员 | [`YR_AirportPlansV1.proxy`](../modern/game/extensions/airport_exit.h#L23) | `int32_t (__cdecl *proxy)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,YR_AirportProxyV1*)` | —

### 附加效果及其来源 · [attach_effect.h](../modern/game/extensions/attach_effect.h)

引用本头文件的章节　[D012](../modern/COMMON-API.md?plain=1#L42)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
回调类型 | [`YR_AttachHasV1`](../modern/game/extensions/attach_effect.h#L13) | `typedef int32_t (__cdecl *YR_AttachHasV1)(void*,uint32_t,const char*,const char*)` | —
枚举 | [`YR_AE_UNIT`](../modern/game/extensions/attach_effect.h#L14) | `enum { YR_AE_UNIT=0,YR_AE_WARHEAD=1,YR_AE_WEAPON=2, YR_AE_HOUSE=3 }` | —
枚举 | [`YR_AE_ENTRY`](../modern/game/extensions/attach_effect.h#L17) | `enum { YR_AE_ENTRY=1,YR_AE_MOVING=2,YR_AE_STILL=4,YR_AE_DRAIN=8,YR_AE_FIRE=16,YR_AE_DAMAGE=32, YR_AE_INVOKER_DIE=64,YR_AE_SELL=128,YR_AE_AMMO=256,YR_AE_HEALTH=512 }` | —
结构 | [`YR_AttachRuleV1`](../modern/game/extensions/attach_effect.h#L19) | `uint32_t struct_size; const char* name; int32_t duration,limit,powered,cloak,disable_weapons,apply_timer; double firepower,armor,speed,rof,experience; uint32_t discard; int32_t fire_count,damage_count,ammo_min,ammo_max; double health_min,health_max; int32_t cumulative` | —
结构 | [`YR_AttachGroupedRuleV1`](../modern/game/extensions/attach_effect.h#L30) | `YR_AttachRuleV1 base; const char* const* groups; uint32_t group_count` | —
结构 | [`YR_AttachTransferRuleV1`](../modern/game/extensions/attach_effect.h#L35) | `YR_AttachGroupedRuleV1 prefix; int32_t transfer; uint32_t allow_count, deny_count; const char* const* allow; const char* const* deny` | —
枚举 | [`YR_AE_DEATH_KILL`](../modern/game/extensions/attach_effect.h#L44) | `enum { YR_AE_DEATH_KILL=1, YR_AE_DEATH_VANISH=2, YR_AE_DEATH_SELL=3 }` | —
结构 | [`YR_AttachDeathRuleV1`](../modern/game/extensions/attach_effect.h#L45) | `YR_AttachTransferRuleV1 prefix; uint32_t behavior, animation_count; const char* const* animations` | [D046](../modern/EXTENSION-WORK.md?plain=1#L52)
结构 | [`YR_AttachUnifiedRuleV1`](../modern/game/extensions/attach_effect.h#L53) | `YR_AttachDeathRuleV1 prefix; uint32_t unified; int32_t initial` | [D047](../modern/EXTENSION-WORK.md?plain=1#L69)
结构 | [`YR_AttachAnimationRuleV1`](../modern/game/extensions/attach_effect.h#L60) | `YR_AttachUnifiedRuleV1 base; const char* animation; int32_t reset_on_reapply,temporal_action` | [D210](../modern/YRPP-X64-SDK.md?plain=1#L435)
结构 | [`YR_AttachTintRuleV1`](../modern/game/extensions/attach_effect.h#L67) | `YR_AttachAnimationRuleV1 base; uint32_t rgb,visible; int32_t intensity,cumulative; uint32_t penetrates` | [D118](../modern/PHOBOS-EXTENSION.md?plain=1#L923)
结构 | [`YR_AttachDamageRuleV1`](../modern/game/extensions/attach_effect.h#L78) | `YR_AttachTintRuleV1 base; uint32_t damage_house` | —
结构 | [`YR_AttachConvertRuleV1`](../modern/game/extensions/attach_effect.h#L84) | `YR_AttachDamageRuleV1 base; int32_t transfer_convert` | —
结构 | [`YR_AttachExpireWeaponRuleV1`](../modern/game/extensions/attach_effect.h#L92) | `YR_AttachConvertRuleV1 base; const char* expire_weapon; uint32_t trigger_on; int32_t cumulative_only_once,use_invoker_as_owner` | [D119](../modern/PHOBOS-EXTENSION.md?plain=1#L935)
结构 | [`YR_AttachCombatRuleV1`](../modern/game/extensions/attach_effect.h#L104) | `YR_AttachExpireWeaponRuleV1 base; const char* revenge_weapon; uint32_t revenge_houses; int32_t revenge_use_invoker; int32_t reflect_enabled,reflect_detonate,reflect_delay,reflect_override,reflect_has_override,reflect_use_invoker; const char* reflect_warhead; double reflect_multiplier,reflect_chance; uint32_t reflect_houses; int32_t vampire_enabled,vampire_detonate,vampire_delay,vampire_override,vampire_has_override,vampire_use_invoker; const char* vampire_warhead; double vampire_multiplier,vampire_chance; uint32_t vampire_houses,vampire_targets; double crit_multiplier,crit_extra_chance; uint32_t crit_allow_count,crit_deny_count; const char* const* crit_allow; const char* const* crit_deny; int32_t unkillable` | [D119](../modern/PHOBOS-EXTENSION.md?plain=1#L935)
结构 | [`YR_AttachModifiersRuleV1`](../modern/game/extensions/attach_effect.h#L126) | `YR_AttachCombatRuleV1 base; uint32_t armor_allow_count,armor_deny_count; const char* const* armor_allow; const char* const* armor_deny; double armor_chance; int32_t armor_delay; uint32_t armor_houses; uint32_t armor_hit_anim_count; const char* const* armor_hit_anims; uint32_t affects_targets; int32_t force_decloak,duration_firepower,duration_target_armor; double range_multiplier,range_extra; uint32_t range_allow_count,range_deny_count; const char* const* range_allow; const char* const* range_deny` | [D119](../modern/PHOBOS-EXTENSION.md?plain=1#L935)
枚举 | [`YR_AE_IN_RANGE`](../modern/game/extensions/attach_effect.h#L146) | `enum { YR_AE_IN_RANGE=1, YR_AE_OUT_OF_RANGE=2, YR_AE_UNDEPLOYING=4, YR_AE_HARVESTING=8, YR_AE_MISSION=16, YR_AE_LAND=32, YR_AE_SEQUENCE=64, YR_AE_OWNER_CHANGE=128 }` | —
结构 | [`YR_AttachDrawOffsetV1`](../modern/game/extensions/attach_effect.h#L149) | `int32_t dx,dy; uint32_t required_count; const char* const* required` | —
结构 | [`YR_AttachLifecycleRuleV1`](../modern/game/extensions/attach_effect.h#L154) | `YR_AttachModifiersRuleV1 base; uint32_t discard_extra; uint32_t mission_count,ai_mission_count,sequence_count; const int32_t* missions; const int32_t* ai_missions; const int32_t* sequences; uint32_t land_types; int32_t ai_missions_set,sequence_immediate,move_by_destination,harvesting_stationary; int32_t has_range_override; double range_override_cells; int32_t owner_human_to_computer,owner_computer_to_human,owner_ignore_revert; int32_t animation_offline_action,animation_use_invoker; uint32_t cumulative_animation_count; const char* const* cumulative_animations; int32_t cumulative_restart,cumulative_increment; uint32_t animation_hide_count; const char* const* animation_hide; uint32_t draw_offset_count; const YR_AttachDrawOffsetV1* draw_offsets; const char* laser_trail_name; double shp_scale_multiplier; int32_t shp_scale_transition` | [D119](../modern/PHOBOS-EXTENSION.md?plain=1#L935)
结构 | [`YR_AttachAnimationVisibilityRuleV1`](../modern/game/extensions/attach_effect.h#L192) | `YR_AttachLifecycleRuleV1 base; int32_t animation_detach_on_cloak; uint32_t cumulative_detach_count; const int32_t* cumulative_detach_on_cloak` | [D119](../modern/PHOBOS-EXTENSION.md?plain=1#L935)
结构 | [`YR_AttachItemV1`](../modern/game/extensions/attach_effect.h#L199) | `const char* name; int32_t duration,initial,delay,recreate` | —
结构 | [`YR_AttachListV1`](../modern/game/extensions/attach_effect.h#L203) | `const YR_AttachItemV1* items; uint32_t count` | —
结构 | [`YR_AttachBindingV1`](../modern/game/extensions/attach_effect.h#L207) | `uint32_t struct_size; YR_AttachListV1 add,remove,passenger,required,blocked; int32_t self,refresh_all,refresh_on_attach,same_source` | —
结构 | [`YR_AttachWeaponFilterV1`](../modern/game/extensions/attach_effect.h#L219) | `YR_AttachBindingV1 base; uint32_t required_min_count,required_max_count; uint32_t blocked_min_count,blocked_max_count; uint32_t required_types,blocked_types; const int32_t* required_min; const int32_t* required_max; const int32_t* blocked_min; const int32_t* blocked_max; int32_t required_any,blocked_any; int32_t required_houses,blocked_houses; int32_t ignore_same_source,same_source_only` | —
结构 | [`YR_AttachWeaponGroupsV1`](../modern/game/extensions/attach_effect.h#L234) | `YR_AttachWeaponFilterV1 base; int32_t required_groups,blocked_groups` | —
结构 | [`YR_AttachCumulativeRemoveV1`](../modern/game/extensions/attach_effect.h#L243) | `YR_AttachBindingV1 base; uint32_t remove_min_count,remove_max_count; const int32_t* remove_min; const int32_t* remove_max` | —
枚举 | [`YR_AE_RESPONSE_REVENGE`](../modern/game/extensions/attach_effect.h#L255) | `enum { YR_AE_RESPONSE_REVENGE=1,YR_AE_RESPONSE_REFLECT=2, YR_AE_RESPONSE_REVENGE_TYPES=4,YR_AE_RESPONSE_REFLECT_TYPES=8, YR_AE_RESPONSE_REFLECT_GROUPS=16 }` | —
结构 | [`YR_AttachResponseBindingV1`](../modern/game/extensions/attach_effect.h#L258) | `YR_AttachCumulativeRemoveV1 base; uint32_t response_set; int32_t suppress_revenge,suppress_reflect; uint32_t revenge_type_count,reflect_type_count,reflect_group_count; const char* const* revenge_types; const char* const* reflect_types; const char* const* reflect_groups` | —
结构 | [`YR_AttachEffectV1`](../modern/game/extensions/attach_effect.h#L268) | `uint32_t struct_size` | —
表成员 | [`YR_AttachEffectV1.reset`](../modern/game/extensions/attach_effect.h#L270) | `void (__cdecl *reset)(void)` | —
表成员 | [`YR_AttachEffectV1.begin`](../modern/game/extensions/attach_effect.h#L271) | `void (__cdecl *begin)(const YR_SidebarConfigV2*,YR_AttachHasV1,YR_ListEntriesV1)` | —
表成员 | [`YR_AttachEffectV1.bind`](../modern/game/extensions/attach_effect.h#L272) | `void (__cdecl *bind)(const YR_SidebarConfigV2*,YR_AttachHasV1,const char*,uint32_t kind)` | —
表成员 | [`YR_AttachEffectV1.rule`](../modern/game/extensions/attach_effect.h#L273) | `const YR_AttachRuleV1* (__cdecl *rule)(const char* id)` | —
表成员 | [`YR_AttachEffectV1.binding`](../modern/game/extensions/attach_effect.h#L274) | `const YR_AttachBindingV1* (__cdecl *binding)(const char* id,uint32_t kind)` | —
表成员 | [`YR_AttachEffectV1.enabled`](../modern/game/extensions/attach_effect.h#L275) | `uint32_t (__cdecl *enabled)(void)` | —
结构 | [`YR_ObservationLayersV1`](../modern/game/extensions/attach_effect.h#L281) | `YR_AttachEffectV1 base` | —
结构 | [`YR_AttachPlansV1`](../modern/game/extensions/attach_effect.h#L286) | `YR_AttachEffectV1 base` | —
表成员 | [`YR_AttachPlansV1.insert`](../modern/game/extensions/attach_effect.h#L290) | `int32_t (__cdecl *insert)(const char* effect,int32_t count,int32_t limit, int32_t duration,int32_t has_candidate,int32_t same_source)` | —
表成员 | [`YR_AttachPlansV1.experience`](../modern/game/extensions/attach_effect.h#L294) | `double (__cdecl *experience)(const char* effect,double accumulated,double factor)` | —
结构 | [`YR_AttachCandidateV1`](../modern/game/extensions/attach_effect.h#L306) | `uint32_t struct_size; const char* effect; const YR_AttachBindingV1* binding; const YR_AttachItemV1* item; int32_t count,limit,duration,source_count,eligible_count,same_source; int64_t remaining` | —
结构 | [`YR_AttachTimingV1`](../modern/game/extensions/attach_effect.h#L319) | `YR_AttachCandidateV1 base; int64_t pending` | [D175](../modern/YRPP-X64-SDK.md?plain=1#L65)
结构 | [`YR_AttachDecisionsV1`](../modern/game/extensions/attach_effect.h#L323) | `YR_AttachPlansV1 base` | [D175](../modern/YRPP-X64-SDK.md?plain=1#L65)
表成员 | [`YR_AttachDecisionsV1.decide`](../modern/game/extensions/attach_effect.h#L329) | `int32_t (__cdecl *decide)(const YR_AttachCandidateV1*)` | —
结构 | [`YR_AttachSyncV1`](../modern/game/extensions/attach_effect.h#L335) | `YR_AttachDecisionsV1 base; uint64_t provider, configuration` | —
结构 | [`YR_ObservationLayerSyncV1`](../modern/game/extensions/attach_effect.h#L339) | `YR_ObservationLayersV1 base; uint64_t provider, configuration` | —
结构 | [`YR_AttachRemovalOrderV1`](../modern/game/extensions/attach_effect.h#L346) | `YR_AttachResponseBindingV1 base; uint32_t named_count` | —
结构 | [`YR_AttachEditsV1`](../modern/game/extensions/attach_effect.h#L358) | `YR_AttachSyncV1 base` | —
表成员 | [`YR_AttachEditsV1.edit_binding`](../modern/game/extensions/attach_effect.h#L360) | `const YR_AttachBindingV1* (__cdecl *edit_binding)(const char* id,uint32_t kind, const struct YR_BLayerEditV1* edit)` | —

### 地图横幅 · [banner_api.h](../modern/game/extensions/banner_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`PH_BannerClockV1`](../modern/game/extensions/banner_api.h#L14) | `int32_t duration, delay, frame` | —
回调类型 | [`PhobosBannerFormatKindFn`](../modern/game/extensions/banner_api.h#L18) | `typedef int32_t (__cdecl *PhobosBannerFormatKindFn)(const char* text)` | —
回调类型 | [`PhobosBannerComposeFn`](../modern/game/extensions/banner_api.h#L19) | `typedef int32_t (__cdecl *PhobosBannerComposeFn)( int32_t kind, const wchar_t* text, int32_t has_variable, int32_t value, wchar_t* out, uint32_t capacity)` | —
回调类型 | [`PhobosBannerAnchorFn`](../modern/game/extensions/banner_api.h#L22) | `typedef int32_t (__cdecl *PhobosBannerAnchorFn)( int32_t percent, int32_t viewport, int32_t extent, int32_t alignment, int32_t clamp)` | —
回调类型 | [`PhobosBannerTickFn`](../modern/game/extensions/banner_api.h#L24) | `typedef int32_t (__cdecl *PhobosBannerTickFn)( PH_BannerClockV1* state, int32_t duration, int32_t delay, int32_t refresh, int32_t frames)` | —
结构 | [`PhobosBannerV1`](../modern/game/extensions/banner_api.h#L32) | `uint32_t struct_size, semantics` | —
表成员 | [`PhobosBannerV1.format_kind`](../modern/game/extensions/banner_api.h#L34) | `PhobosBannerFormatKindFn format_kind` | —
表成员 | [`PhobosBannerV1.compose`](../modern/game/extensions/banner_api.h#L35) | `PhobosBannerComposeFn compose` | —
表成员 | [`PhobosBannerV1.anchor`](../modern/game/extensions/banner_api.h#L36) | `PhobosBannerAnchorFn anchor` | —
表成员 | [`PhobosBannerV1.tick`](../modern/game/extensions/banner_api.h#L37) | `PhobosBannerTickFn tick` | —

### bolt_trails_api · [bolt_trails_api.h](../modern/game/extensions/bolt_trails_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_BoltTrailV1`](../modern/game/extensions/bolt_trails_api.h#L11) | `uint32_t struct_size; int32_t x,y,z,tx,ty,tz,age,plots,z_adjust,alternate,hidden,rgb[3]` | —
回调类型 | [`YR_BoltSinkV1`](../modern/game/extensions/bolt_trails_api.h#L15) | `typedef int32_t (__cdecl *YR_BoltSinkV1)(void*,const YR_BoltTrailV1*)` | —
结构 | [`YR_BoltTrailsV1`](../modern/game/extensions/bolt_trails_api.h#L16) | `uint32_t struct_size; const void* context` | —
表成员 | [`YR_BoltTrailsV1.visit`](../modern/game/extensions/bolt_trails_api.h#L19) | `void (__cdecl *visit)(const void*,int32_t tick,void*,YR_BoltSinkV1)` | —
结构 | [`YR_RadTrailV1`](../modern/game/extensions/bolt_trails_api.h#L23) | `uint32_t struct_size; int32_t x,y,z,tx,ty,tz,age,period,rgb; double amplitude` | —
回调类型 | [`YR_RadSinkV1`](../modern/game/extensions/bolt_trails_api.h#L28) | `typedef int32_t (__cdecl *YR_RadSinkV1)(void*,const YR_RadTrailV1*)` | —
结构 | [`YR_BeamTrailsV1`](../modern/game/extensions/bolt_trails_api.h#L29) | `YR_BoltTrailsV1 base` | [D119](../modern/PHOBOS-EXTENSION.md?plain=1#L935)
表成员 | [`YR_BeamTrailsV1.visit_beams`](../modern/game/extensions/bolt_trails_api.h#L31) | `void (__cdecl *visit_beams)(const void*,int32_t tick,void*,YR_RadSinkV1)` | —

### 启动时的窗口标题、资源后缀和文件名 · [bootstrap.h](../modern/game/extensions/bootstrap.h)

引用本头文件的章节　[D123](../modern/README.md?plain=1#L205)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
导出 | [`YR_Extension_Bootstrap`](../modern/game/extensions/bootstrap.h#L9) | `YR_BOOTSTRAP_QUERY_EXPORT "YR_Extension_Bootstrap"` | [D122](../modern/README.md?plain=1#L175) [D123](../modern/README.md?plain=1#L205)
常量 | [`YR_BOOTSTRAP_NAMES_ABI`](../modern/game/extensions/bootstrap.h#L11) | `YR_BOOTSTRAP_NAMES_ABI 1u` | —
常量 | [`YR_NAMES_FALLBACK_MD`](../modern/game/extensions/bootstrap.h#L12) | `YR_NAMES_FALLBACK_MD 1u` | —
枚举 | [`YR_NameSlot`](../modern/game/extensions/bootstrap.h#L14) | `enum YR_NameSlot { YR_NAME_SETTINGS, YR_NAME_RULES, YR_NAME_ART, YR_NAME_AI, YR_NAME_BATTLE, YR_NAME_MISSION, YR_NAME_SOUND, YR_NAME_EVA, YR_NAME_THEME, YR_NAME_UI, YR_NAME_KEYBOARD, YR_NAME_COOP_CAMP, YR_NAME_MP_MODES, YR_NAME_MAP_SEL, YR_NAME_RMG, YR_NAME_MOVIE, YR_NAME_STRING_TABLE, YR_NAME_EXPAND, YR_NAME_MULTI_MIX, YR_NAME_THEME_MIX, YR_NAME_MAPS, YR_NAME_MOVIES, YR_NAME_LANGUAGE_MIX, YR_NAME_GAME_MIX, YR_NAME_CACHE_MIX, YR_NAME_LOCAL_MIX, YR_NAME_CONQ_MIX, YR_NAME_GENER_MIX, YR_NAME_ISOGEN_MIX, YR_NAME_CAMEO_MIX, YR_NAME_LOAD_MIX, YR_NAME_AUDIO_MIX, YR_NAME_NEUTRAL_MIX, YR_NAME_COUNT }` | —
结构 | [`YR_BootstrapNamesV1`](../modern/game/extensions/bootstrap.h#L30) | `uint32_t struct_size; uint32_t flags; uint16_t window_title[256]; char suffix[17]; char files[YR_NAME_COUNT][64]` | [D123](../modern/README.md?plain=1#L205)

### bounce_api · [bounce_api.h](../modern/game/extensions/bounce_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_BBounceSurfaceV1`](../modern/game/extensions/bounce_api.h#L8) | `uint32_t struct_size; int32_t eligible,height,slope; double nx,ny,nz` | —
结构 | [`YR_BFacingV1`](../modern/game/extensions/bounce_api.h#L13) | `uint32_t struct_size; YR_BPointV1 position; double x,y` | —
结构 | [`YR_BBounceV1`](../modern/game/extensions/bounce_api.h#L18) | `uint32_t struct_size` | —
表成员 | [`YR_BBounceV1.surface`](../modern/game/extensions/bounce_api.h#L20) | `int32_t (__cdecl *surface)(const YR_ObjectRefV1*,YR_BPointV1,uint32_t,uint32_t,YR_BBounceSurfaceV1*)` | —
表成员 · 可选 | [`YR_BBounceV1.impact`](../modern/game/extensions/bounce_api.h#L24) | `int32_t (__cdecl *impact)(const YR_ObjectRefV1*,YR_BPointV1,double,int32_t)` | —
表成员 | [`YR_BBounceV1.facing`](../modern/game/extensions/bounce_api.h#L26) | `int32_t (__cdecl *facing)(const YR_TechnoRefV1*,int32_t,YR_BFacingV1*)` | —

### 任务简报 · [brief.h](../modern/game/extensions/brief.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
常量 | [`YR_BRIEF_NATIVE_FRAME`](../modern/game/extensions/brief.h#L9) | `YR_BRIEF_NATIVE_FRAME L"native:frame"` | —
常量 | [`YR_BRIEF_NATIVE_CREDITS`](../modern/game/extensions/brief.h#L10) | `YR_BRIEF_NATIVE_CREDITS L"native:credits"` | —
结构 | [`YR_BriefLineV1`](../modern/game/extensions/brief.h#L18) | `const wchar_t* text; const wchar_t* markup` | —
结构 | [`YR_BriefTextV1`](../modern/game/extensions/brief.h#L22) | `uint64_t revision; const YR_BriefLineV1* lines; uint32_t count; int32_t max_line_width` | —
结构 | [`YR_BriefBoxV1`](../modern/game/extensions/brief.h#L28) | `int32_t x, y, width, height; int32_t padding, advance; uint32_t backdrop_percent` | —
结构 | [`YR_BriefV1`](../modern/game/extensions/brief.h#L33) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_BriefV1.text`](../modern/game/extensions/brief.h#L36) | `const YR_BriefTextV1* (__cdecl *text)(void*)` | —
表成员 | [`YR_BriefV1.place`](../modern/game/extensions/brief.h#L38) | `int32_t (__cdecl *place)(void*, int32_t view_width, int32_t view_height, int32_t line_width, int32_t line_height, YR_BriefBoxV1*)` | —
结构 | [`YR_BriefVariablesV1`](../modern/game/extensions/brief.h#L45) | `uint32_t struct_size` | —
表成员 | [`YR_BriefVariablesV1.read`](../modern/game/extensions/brief.h#L47) | `int32_t (__cdecl *read)(const uint16_t* key,int32_t* value)` | [D052](../modern/EXTENSION-WORK.md?plain=1#L187) [D053](../modern/EXTENSION-WORK.md?plain=1#L195)

### 建造限制 · [build_limits_api.h](../modern/game/extensions/build_limits_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`PH_LimitTermV1`](../modern/game/extensions/build_limits_api.h#L17) | `int32_t slot; int32_t weight; int32_t limit` | —
回调类型 | [`PH_LimitCountV1`](../modern/game/extensions/build_limits_api.h#L23) | `typedef int32_t (__cdecl *PH_LimitCountV1)(void* context, int32_t slot, int32_t queued, int32_t extra)` | —
结构 | [`PhobosBuildLimitsV1`](../modern/game/extensions/build_limits_api.h#L28) | `uint32_t struct_size; uint32_t semantics` | —
表成员 | [`PhobosBuildLimitsV1.blocked`](../modern/game/extensions/build_limits_api.h#L31) | `int32_t (__cdecl *blocked)(void* context, PH_LimitCountV1 count, const PH_LimitTermV1* members, uint32_t size, const PH_LimitTermV1* extras, uint32_t extra_size, int32_t product, int32_t factor, int32_t shared, int32_t any, int32_t queue, int32_t ceiling)` | —

### 建造速度 · [build_speed.h](../modern/game/extensions/build_speed.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_BuildSpeedV1`](../modern/game/extensions/build_speed.h#L10) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_BuildSpeedV1.configure_type`](../modern/game/extensions/build_speed.h#L13) | `void (__cdecl *configure_type)(void*, const YR_SidebarConfigV2*, const char* type)` | —
表成员 | [`YR_BuildSpeedV1.scale`](../modern/game/extensions/build_speed.h#L16) | `int32_t (__cdecl *scale)(void*, const char* type, int32_t human, uint32_t ai_difficulty, int32_t ticks)` | —

### 图标排序 · [cameo_order_api.h](../modern/game/extensions/cameo_order_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
回调类型 | [`PhobosCameoCountry`](../modern/game/extensions/cameo_order_api.h#L11) | `typedef int32_t (__cdecl *PhobosCameoCountry)(const char* country)` | —
结构 | [`PhobosCameoKeyV1`](../modern/game/extensions/cameo_order_api.h#L12) | `int32_t priority; uint32_t houses` | —
结构 | [`PhobosCameoOrderV1`](../modern/game/extensions/cameo_order_api.h#L16) | `uint32_t struct_size` | —
表成员 | [`PhobosCameoOrderV1.by_name`](../modern/game/extensions/cameo_order_api.h#L18) | `int32_t (__cdecl *by_name)(const YR_SidebarConfigV2*)` | —
表成员 | [`PhobosCameoOrderV1.read`](../modern/game/extensions/cameo_order_api.h#L19) | `void (__cdecl *read)(const YR_SidebarConfigV2*, const char* section, PhobosCameoCountry resolve, PhobosCameoKeyV1* out)` | —
表成员 | [`PhobosCameoOrderV1.priority`](../modern/game/extensions/cameo_order_api.h#L22) | `int32_t (__cdecl *priority)(PhobosCameoKeyV1 left, PhobosCameoKeyV1 right, int32_t country)` | —
表成员 | [`PhobosCameoOrderV1.name`](../modern/game/extensions/cameo_order_api.h#L23) | `int32_t (__cdecl *name)(const char* left, const char* right)` | —

### 原生货舱格子显示 · [cargo_display.h](../modern/game/extensions/cargo_display.h)

引用本头文件的章节　[D016](../modern/COMMON-API.md?plain=1#L95)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_CargoStyleV1`](../modern/game/extensions/cargo_display.h#L6) | `char image[128], box[128]; int32_t count, spacing, x, y; int32_t frame, partial_frame, empty_frame, box_frame, box_x, box_y` | —
结构 | [`YR_CargoRunsV1`](../modern/game/extensions/cargo_display.h#L11) | `int32_t full, partial, empty` | —
结构 | [`YR_CargoDisplayV1`](../modern/game/extensions/cargo_display.h#L12) | `uint32_t struct_size` | —
表成员 | [`YR_CargoDisplayV1.style`](../modern/game/extensions/cargo_display.h#L16) | `const YR_CargoStyleV1* (__cdecl *style)(const char* type, int32_t native_capacity)` | —
表成员 | [`YR_CargoDisplayV1.runs`](../modern/game/extensions/cargo_display.h#L18) | `int32_t (__cdecl *runs)(double amount, int32_t capacity, int32_t count, YR_CargoRunsV1*)` | —

### 协议选择路由 · [choice_route.h](../modern/game/extensions/choice_route.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_ChoiceRouteV1`](../modern/game/extensions/choice_route.h#L8) | `uint32_t struct_size, event; uint64_t provider` | —

### 过场与字幕 · [cinema.h](../modern/game/extensions/cinema.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_CinemaFrameV1`](../modern/game/extensions/cinema.h#L14) | `int32_t hide_hud, bar_height, full_bar_height; int32_t sidebar_reveal, subtitle_opacity; uint32_t sidebar_rgb; const wchar_t *title, *location, *subtitle; uint64_t revision` | —
结构 | [`YR_CinemaV1`](../modern/game/extensions/cinema.h#L22) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_CinemaV1.frame`](../modern/game/extensions/cinema.h#L25) | `void (__cdecl *frame)(void*, uint32_t now, int32_t locked, int32_t height, YR_CinemaFrameV1*)` | —
表成员 | [`YR_CinemaV1.hide_hud`](../modern/game/extensions/cinema.h#L26) | `int32_t (__cdecl *hide_hud)(void*)` | —
表成员 | [`YR_CinemaV1.show_subtitle`](../modern/game/extensions/cinema.h#L27) | `int32_t (__cdecl *show_subtitle)(void*, uint32_t now, int32_t locked, const wchar_t* text)` | —
表成员 | [`YR_CinemaV1.decorate`](../modern/game/extensions/cinema.h#L29) | `void (__cdecl *decorate)(void*, uint32_t now, uint16_t* pixels, int32_t stride_pixels, int32_t width, int32_t height)` | —
结构 | [`YR_TextActionV1`](../modern/game/extensions/cinema.h#L35) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_TextActionV1.show`](../modern/game/extensions/cinema.h#L38) | `int32_t (__cdecl *show)(void*, uint32_t now, int32_t locked, const wchar_t* text)` | —

### client_plans · [client_plans.h](../modern/game/extensions/client_plans.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_CLIENT_SIDEBAR`](../modern/game/extensions/client_plans.h#L17) | `enum { YR_CLIENT_SIDEBAR=1, YR_CLIENT_OBSERVER=2, YR_CLIENT_TIPS=4, YR_CLIENT_LOG=8, YR_PANEL_ENABLED=1, YR_PANEL_OVERLAY=2, YR_PANEL_EDGE=4, YR_PANEL_RADAR_ONLY=8, YR_PANEL_KEEP_RADAR=16, YR_PANEL_CYCLE=32, YR_PANEL_AUTO_HIDE=64, YR_PANEL_SUPPORT=128, YR_PANEL_RADAR_FIT=256, YR_PANEL_SHELL_FIT=512, YR_PANEL_SIX=1024, YR_PANEL_PROGRESS=2048, YR_PANEL_CAMEOS=4096, YR_PANEL_SUPERS=8192, YR_PANEL_DEBUG=16384, YR_PANEL_CALIBRATED=32768, YR_PANEL_FULL=0, YR_PANEL_ROWS=1, YR_PANEL_RATIO=2, YR_WATCH_PANEL=1, YR_WATCH_TIPS=2, YR_WATCH_SIGHT=4, YR_WATCH_MULTI_FIX=8, YR_LOG_RECORD=1, YR_LOG_PLAIN_NAMES=2 }` | —
结构 | [`YR_PanelPlanV1`](../modern/game/extensions/client_plans.h#L27) | `uint32_t flags, mode; int32_t columns, rows; double ratio; int32_t show_ms, hide_ms, progress_x, progress_y; int32_t period_ms, pulses, boost; int32_t x, y, width, height` | —
结构 | [`YR_ClientPlanV1`](../modern/game/extensions/client_plans.h#L35) | `uint32_t present, observer, logging; int32_t radius, fade_in, fade_out; YR_PanelPlanV1 panel` | —
结构 | [`YR_ObserverGroupV1`](../modern/game/extensions/client_plans.h#L40) | `int32_t hidden; char alias[128]` | —
结构 | [`YR_ClientHudV1`](../modern/game/extensions/client_plans.h#L46) | `KaleidoscopeHudV1 base` | [D201](../modern/YRPP-X64-SDK.md?plain=1#L356)
表成员 | [`YR_ClientHudV1.client`](../modern/game/extensions/client_plans.h#L48) | `int32_t (__cdecl *client)(const YR_SidebarConfigV2*,YR_ClientPlanV1*,uint32_t)` | —
表成员 | [`YR_ClientHudV1.group`](../modern/game/extensions/client_plans.h#L49) | `int32_t (__cdecl *group)(const YR_SidebarConfigV2*,const char*,YR_ObserverGroupV1*,uint32_t)` | —
结构 | [`YR_SaveShotPlanV1`](../modern/game/extensions/client_plans.h#L52) | `int32_t enabled, width, preview` | —
结构 | [`YR_ClientFactoryV1`](../modern/game/extensions/client_plans.h#L58) | `PhobosHudRulesV1 base` | [D201](../modern/YRPP-X64-SDK.md?plain=1#L356)
表成员 | [`YR_ClientFactoryV1.factory`](../modern/game/extensions/client_plans.h#L60) | `int32_t (__cdecl *factory)(const YR_SidebarConfigV2*,const char* type,int32_t* value)` | —
表成员 | [`YR_ClientFactoryV1.save_shot`](../modern/game/extensions/client_plans.h#L61) | `int32_t (__cdecl *save_shot)(const YR_SidebarConfigV2*,YR_SaveShotPlanV1*,uint32_t)` | —
结构 | [`YR_PlatformClientV1`](../modern/game/extensions/client_plans.h#L67) | `YR_ClientHudV1 base` | [D213](../modern/YRPP-X64-SDK.md?plain=1#L460)
表成员 · 可选 | [`YR_PlatformClientV1.external_menu`](../modern/game/extensions/client_plans.h#L69) | `int32_t (__cdecl *external_menu)(const YR_SidebarConfigV2*)` | —
结构 | [`YR_MenuLayoutV1`](../modern/game/extensions/client_plans.h#L71) | `int32_t x,y,sub_x,sub_y,button,gap,row,width; uint32_t edge,panel,normal,highlight,text,accent; char icons[3][64]` | [D213](../modern/YRPP-X64-SDK.md?plain=1#L460)
结构 | [`YR_PlatformHudV1`](../modern/game/extensions/client_plans.h#L76) | `YR_ClientFactoryV1 base` | [D213](../modern/YRPP-X64-SDK.md?plain=1#L460)
表成员 | [`YR_PlatformHudV1.menu_layout`](../modern/game/extensions/client_plans.h#L80) | `int32_t (__cdecl *menu_layout)(int32_t width,int32_t height,int32_t grip_x,int32_t grip_y, int32_t category,YR_MenuLayoutV1* out,uint32_t bytes)` | —
结构 | [`YR_ControlOptionsV1`](../modern/game/extensions/client_plans.h#L85) | `YR_ControlPolicyV1 base` | [D201](../modern/YRPP-X64-SDK.md?plain=1#L356)
表成员 | [`YR_ControlOptionsV1.options`](../modern/game/extensions/client_plans.h#L87) | `int32_t (__cdecl *options)(const YR_SidebarConfigV2*,uint32_t* flags)` | —
结构 | [`YR_AlertPlanV1`](../modern/game/extensions/client_plans.h#L89) | `char voice[128]; int32_t interval` | —
结构 | [`YR_EngineerAlertV1`](../modern/game/extensions/client_plans.h#L94) | `YR_EngineerRulesV1 base` | [D201](../modern/YRPP-X64-SDK.md?plain=1#L356)
表成员 | [`YR_EngineerAlertV1.alert`](../modern/game/extensions/client_plans.h#L96) | `int32_t (__cdecl *alert)(void*,const YR_SidebarConfigV2*,YR_EntryExistsV1,YR_AlertPlanV1*,uint32_t)` | —
枚举 | [`YR_INTEL_DEFAULT`](../modern/game/extensions/client_plans.h#L103) | `enum { YR_INTEL_DEFAULT=0, YR_INTEL_TEXT=1, YR_INTEL_HIDE=2 }` | —
结构 | [`YR_ClientPresentationV1`](../modern/game/extensions/client_plans.h#L104) | `uint32_t struct_size` | [D203](../modern/YRPP-X64-SDK.md?plain=1#L378)
表成员 | [`YR_ClientPresentationV1.intel`](../modern/game/extensions/client_plans.h#L108) | `int32_t (__cdecl *intel)(int32_t observer,const char* building_type)` | —
枚举 | [`YR_WORK_EMP`](../modern/game/extensions/client_plans.h#L110) | `enum { YR_WORK_EMP=1, YR_WORK_DISABLED=2, YR_WORK_SLAVES=4, YR_WORK_POWERED=8, YR_WORK_LOADED=16, YR_WORK_MOVING=32, YR_WORK_RETURNING=64, YR_WORK_USELESS=128, YR_WORK_LINKED=256, YR_WORK_BUILDING=512, YR_WORK_TEMPORAL=1024 }` | —
结构 | [`YR_ClientLayoutV1`](../modern/game/extensions/client_plans.h#L115) | `YR_ClientPresentationV1 base` | [D203](../modern/YRPP-X64-SDK.md?plain=1#L378)
表成员 | [`YR_ClientLayoutV1.working`](../modern/game/extensions/client_plans.h#L119) | `int32_t (__cdecl *working)(const char* type,int32_t mission,uint32_t flags,int32_t legacy)` | —
表成员 | [`YR_ClientLayoutV1.wipe`](../modern/game/extensions/client_plans.h#L121) | `int32_t (__cdecl *wipe)(int32_t from,int32_t to,int32_t progress,int32_t height)` | —
表成员 | [`YR_ClientLayoutV1.pause_origin`](../modern/game/extensions/client_plans.h#L124) | `int32_t (__cdecl *pause_origin)(int32_t width,int32_t height,int32_t art_w,int32_t art_h, int32_t* x,int32_t* y)` | —
枚举 | [`YR_UI_FRAME`](../modern/game/extensions/client_plans.h#L129) | `enum { YR_UI_FRAME=1, YR_UI_WIDGET, YR_UI_CLEAR, YR_UI_FIRE_COLUMN, YR_UI_BAR_RGB, YR_UI_SHIELD_TOP, YR_UI_PROTOCOL_SOURCE, YR_UI_NOTE_RGB, YR_UI_NOTE_INSET, YR_UI_GROUP_ENTER, YR_UI_EMPTY_ENTER, YR_UI_CHAT_OPEN, YR_UI_LOCK_HINT }` | —
结构 | [`YR_ClientVisualsV1`](../modern/game/extensions/client_plans.h#L144) | `YR_ClientLayoutV1 base` | [D203](../modern/YRPP-X64-SDK.md?plain=1#L378)
表成员 | [`YR_ClientVisualsV1.choose`](../modern/game/extensions/client_plans.h#L146) | `int32_t (__cdecl *choose)(int32_t kind,int32_t a,int32_t b,int32_t c,int32_t legacy)` | —

### HUD 联动 · [companion_ui.h](../modern/game/extensions/companion_ui.h)

引用本头文件的章节　[D058](../modern/EXTENSION-WORK.md?plain=1#L300) [D159](../modern/YRPP-X64-GAPS.md?plain=1#L30)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`KaleidoscopeHudV1`](../modern/game/extensions/companion_ui.h#L8) | `uint32_t struct_size; void* context` | —
表成员 | [`KaleidoscopeHudV1.hidden`](../modern/game/extensions/companion_ui.h#L11) | `int32_t (__cdecl *hidden)(void*)` | —
表成员 | [`KaleidoscopeHudV1.skin`](../modern/game/extensions/companion_ui.h#L12) | `int32_t (__cdecl *skin)(void*, int32_t* side)` | —
表成员 | [`KaleidoscopeHudV1.protocol_status`](../modern/game/extensions/companion_ui.h#L13) | `int32_t (__cdecl *protocol_status)(void*, int32_t* points, int32_t* progress)` | —
表成员 | [`KaleidoscopeHudV1.open_protocol`](../modern/game/extensions/companion_ui.h#L14) | `int32_t (__cdecl *open_protocol)(void*)` | —
结构 | [`PhobosHudV1`](../modern/game/extensions/companion_ui.h#L16) | `uint32_t struct_size; const KaleidoscopeHudV1* companion` | [D159](../modern/YRPP-X64-GAPS.md?plain=1#L30)
枚举 | [`PH_TAB_NONE`](../modern/game/extensions/companion_ui.h#L22) | `enum { PH_TAB_NONE, PH_TAB_BUILDING, PH_TAB_INFANTRY, PH_TAB_UNIT, PH_TAB_NAVAL, PH_TAB_AIRCRAFT }` | —
结构 | [`PhobosFactoryHudV1`](../modern/game/extensions/companion_ui.h#L23) | `PhobosHudV1 base` | —
表成员 | [`PhobosFactoryHudV1.factory_page`](../modern/game/extensions/companion_ui.h#L25) | `int32_t (__cdecl *factory_page)(int32_t kind, int32_t configured, int32_t active, int32_t six)` | —

### 离线操作控制 · [control_policy.h](../modern/game/extensions/control_policy.h)

引用本头文件的章节　[D014](../modern/COMMON-API.md?plain=1#L67)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_CONTROL_OFF`](../modern/game/extensions/control_policy.h#L5) | `enum { YR_CONTROL_OFF, YR_CONTROL_TEST, YR_CONTROL_TAKE }` | —
枚举 | [`YR_TEST_TOGGLE`](../modern/game/extensions/control_policy.h#L6) | `enum { YR_TEST_TOGGLE, YR_TEST_NEXT, YR_TEST_HOME, YR_TAKE_NEXT, YR_TAKE_HOME, YR_TAKE_ACTION=18010, YR_RETURN_ACTION=18011 }` | —
枚举 | [`YR_TEST_ENABLED`](../modern/game/extensions/control_policy.h#L8) | `enum { YR_TEST_ENABLED=1, YR_TAKE_ENABLED=2, YR_CONTROL_CAMPAIGN=4, YR_CONTROL_OFFLINE=8 }` | —
结构 | [`YR_ControlPolicyV1`](../modern/game/extensions/control_policy.h#L10) | `uint32_t struct_size` | —
表成员 | [`YR_ControlPolicyV1.decide`](../modern/game/extensions/control_policy.h#L13) | `int32_t (__cdecl *decide)(int32_t action,int32_t current,uint32_t flags)` | —

### 本地控件、布局、分页与输入 · [controls_api.h](../modern/game/extensions/controls_api.h)

引用本头文件的章节　[D065](../modern/EXTENSION-WORK.md?plain=1#L401) [D138](../modern/YRPP-X64-AUDIT.md?plain=1#L42)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
别名 | [`YR_Control`](../modern/game/extensions/controls_api.h#L15) | `typedef uint64_t YR_Control` | —
枚举 | [`YR_ControlKind`](../modern/game/extensions/controls_api.h#L16) | `enum YR_ControlKind { YR_UI_PANEL=1, YR_UI_DIALOG, YR_UI_BUTTON, YR_UI_ICON_BUTTON, YR_UI_CHECKBOX, YR_UI_LABEL, YR_UI_STRIP, YR_UI_LIST, YR_UI_PAGES }` | —
枚举 | [`YR_ControlModal`](../modern/game/extensions/controls_api.h#L20) | `enum YR_ControlModal { YR_UI_PASS, YR_UI_AREA, YR_UI_TACTICAL, YR_UI_SCREEN }` | —
枚举 | [`YR_ControlAnchor`](../modern/game/extensions/controls_api.h#L21) | `enum YR_ControlAnchor { YR_UI_ORIGIN, YR_UI_CENTER, YR_UI_LEFT, YR_UI_RIGHT, YR_UI_TOP, YR_UI_TOP_LEFT, YR_UI_TOP_RIGHT, YR_UI_BOTTOM, YR_UI_BOTTOM_LEFT, YR_UI_BOTTOM_RIGHT }` | —
枚举 | [`YR_ControlEvent`](../modern/game/extensions/controls_api.h#L25) | `enum YR_ControlEvent { YR_UI_CLICK, YR_UI_RIGHT_CLICK, YR_UI_TOGGLE, YR_UI_CLOSE }` | —
枚举 | [`YR_ControlLayout`](../modern/game/extensions/controls_api.h#L26) | `enum YR_ControlLayout { YR_UI_FREE, YR_UI_ROW, YR_UI_COLUMN, YR_UI_GRID }` | —
枚举 | [`YR_ControlMask`](../modern/game/extensions/controls_api.h#L27) | `enum YR_ControlMask { YR_UI_POS=1, YR_UI_SIZE=2, YR_UI_ANCHOR=4, YR_UI_VISIBLE=8, YR_UI_ENABLED=16, YR_UI_BORDER=32, YR_UI_COLORS=64 }` | —
结构 | [`YR_ControlDescV1`](../modern/game/extensions/controls_api.h#L31) | `uint32_t struct_size, kind; int32_t x, y, width, height; const wchar_t* text` | —
结构 | [`YR_ControlViewV1`](../modern/game/extensions/controls_api.h#L37) | `uint32_t struct_size, mask; int32_t x, y, width, height; uint32_t anchor, visible, enabled, border, hover_border, border_rgb; uint32_t normal_rgb, hover_rgb, disabled_rgb, text_rgb, opacity` | —
结构 | [`YR_ControlTextV1`](../modern/game/extensions/controls_api.h#L44) | `uint32_t struct_size, delegate_tip, tip_width; const wchar_t *text, *tip_title, *tip` | —
结构 | [`YR_ControlSkinV1`](../modern/game/extensions/controls_api.h#L49) | `uint32_t struct_size, frame, anchor; int32_t x, y; const char *file, *palette` | —
结构 | [`YR_ControlLayoutV1`](../modern/game/extensions/controls_api.h#L55) | `uint32_t struct_size, mode, columns, rows; int32_t width, height, gap_x, gap_y; const int32_t* widths` | —
回调类型 | [`YR_ControlEventV1`](../modern/game/extensions/controls_api.h#L61) | `typedef void (__cdecl *YR_ControlEventV1)(void*, YR_Control, uint32_t event, int32_t checked)` | —
结构 | [`YR_ControlsV1`](../modern/game/extensions/controls_api.h#L62) | `uint32_t struct_size; void* context` | —
表成员 | [`YR_ControlsV1.create`](../modern/game/extensions/controls_api.h#L65) | `uint64_t (__cdecl *create)(void*, const YR_ControlDescV1*)` | —
表成员 | [`YR_ControlsV1.open`](../modern/game/extensions/controls_api.h#L66) | `int32_t (__cdecl *open)(void*, YR_Control, uint32_t modal)` | —
表成员 | [`YR_ControlsV1.close`](../modern/game/extensions/controls_api.h#L67) | `int32_t (__cdecl *close)(void*, YR_Control)` | —
表成员 | [`YR_ControlsV1.set_parent`](../modern/game/extensions/controls_api.h#L68) | `int32_t (__cdecl *set_parent)(void*, YR_Control child, YR_Control parent)` | —
表成员 | [`YR_ControlsV1.set_view`](../modern/game/extensions/controls_api.h#L69) | `int32_t (__cdecl *set_view)(void*, YR_Control, const YR_ControlViewV1*)` | —
表成员 | [`YR_ControlsV1.set_text`](../modern/game/extensions/controls_api.h#L70) | `int32_t (__cdecl *set_text)(void*, YR_Control, const YR_ControlTextV1*)` | —
表成员 | [`YR_ControlsV1.set_skin`](../modern/game/extensions/controls_api.h#L71) | `int32_t (__cdecl *set_skin)(void*, YR_Control, const YR_ControlSkinV1*)` | —
表成员 | [`YR_ControlsV1.bind_input`](../modern/game/extensions/controls_api.h#L72) | `int32_t (__cdecl *bind_input)(void*, YR_Control, uint32_t event, uint32_t vk, YR_ControlEventV1 callback, void* user)` | —
表成员 | [`YR_ControlsV1.activate`](../modern/game/extensions/controls_api.h#L74) | `int32_t (__cdecl *activate)(void*, YR_Control, uint32_t right)` | —
表成员 | [`YR_ControlsV1.set_checked`](../modern/game/extensions/controls_api.h#L75) | `int32_t (__cdecl *set_checked)(void*, YR_Control, uint32_t checked)` | —
表成员 | [`YR_ControlsV1.layout`](../modern/game/extensions/controls_api.h#L76) | `int32_t (__cdecl *layout)(void*, YR_Control, const YR_ControlLayoutV1*)` | —
表成员 | [`YR_ControlsV1.select_page`](../modern/game/extensions/controls_api.h#L77) | `int32_t (__cdecl *select_page)(void*, YR_Control, int32_t index, uint32_t relative)` | —
表成员 | [`YR_ControlsV1.page_info`](../modern/game/extensions/controls_api.h#L78) | `int32_t (__cdecl *page_info)(void*, YR_Control, int32_t* index, int32_t* count)` | —
表成员 | [`YR_ControlsV1.refresh`](../modern/game/extensions/controls_api.h#L79) | `int32_t (__cdecl *refresh)(void*, YR_Control)` | —

### 建筑核心交付 · [core_policy.h](../modern/game/extensions/core_policy.h)

引用本头文件的章节　[D010](../modern/COMMON-API.md?plain=1#L17) [D066](../modern/EXTENSION-WORK.md?plain=1#L407)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_CorePlanV1`](../modern/game/extensions/core_policy.h#L9) | `char vehicle[32]; int32_t max_active; int32_t build_frames; int32_t deploy_frames; int32_t land_first` | —
结构 | [`YR_CoreRouteV1`](../modern/game/extensions/core_policy.h#L18) | `int32_t edge; uint32_t count; const int32_t* buildings` | —
结构 | [`YR_CorePolicyV1`](../modern/game/extensions/core_policy.h#L23) | `uint32_t struct_size` | —
表成员 | [`YR_CorePolicyV1.plan`](../modern/game/extensions/core_policy.h#L25) | `int32_t (__cdecl *plan)(int32_t side,int32_t building,YR_CorePlanV1* result)` | —
表成员 | [`YR_CorePolicyV1.stage`](../modern/game/extensions/core_policy.h#L26) | `int32_t (__cdecl *stage)(int32_t elapsed,int32_t duration)` | —
表成员 | [`YR_CorePolicyV1.due`](../modern/game/extensions/core_policy.h#L27) | `int32_t (__cdecl *due)(int32_t balance,int32_t stage,int32_t next)` | —
表成员 | [`YR_CorePolicyV1.descend`](../modern/game/extensions/core_policy.h#L28) | `int32_t (__cdecl *descend)(int32_t height)` | —
表成员 | [`YR_CorePolicyV1.routed_plan`](../modern/game/extensions/core_policy.h#L29) | `int32_t (__cdecl *routed_plan)(int32_t side,int32_t building,YR_CorePlanV1* result,YR_CoreRouteV1* route)` | —
表成员 | [`YR_CorePolicyV1.is_exit`](../modern/game/extensions/core_policy.h#L30) | `int32_t (__cdecl *is_exit)(int32_t building)` | —
结构 | [`YR_CoreTimingV1`](../modern/game/extensions/core_policy.h#L34) | `int32_t build_bonus,deploy_bonus` | —
结构 | [`YR_CoreTimedPolicyV1`](../modern/game/extensions/core_policy.h#L37) | `YR_CorePolicyV1 base` | —
表成员 | [`YR_CoreTimedPolicyV1.timed_plan`](../modern/game/extensions/core_policy.h#L39) | `int32_t (__cdecl *timed_plan)(int32_t side,int32_t building,YR_CorePlanV1*,YR_CoreRouteV1*,YR_CoreTimingV1*)` | [D054](../modern/EXTENSION-WORK.md?plain=1#L205)
结构 | [`YR_CoreSourcePolicyV1`](../modern/game/extensions/core_policy.h#L43) | `YR_CoreTimedPolicyV1 base` | —
表成员 | [`YR_CoreSourcePolicyV1.source_plan`](../modern/game/extensions/core_policy.h#L45) | `int32_t (__cdecl *source_plan)(int32_t side,int32_t building,YR_CorePlanV1*,YR_CoreRouteV1*,YR_CoreTimingV1*,int32_t* source)` | [D053](../modern/EXTENSION-WORK.md?plain=1#L195)
结构 | [`YR_CoreOptionsV1`](../modern/game/extensions/core_policy.h#L47) | `int32_t wait, paradrop; char transport[32]` | —
结构 | [`YR_CoreOptionsPolicyV1`](../modern/game/extensions/core_policy.h#L51) | `YR_CoreSourcePolicyV1 base` | —
表成员 | [`YR_CoreOptionsPolicyV1.options_plan`](../modern/game/extensions/core_policy.h#L53) | `int32_t (__cdecl *options_plan)(int32_t side,int32_t building,YR_CorePlanV1*,YR_CoreRouteV1*,YR_CoreTimingV1*,int32_t* source,YR_CoreOptionsV1*)` | [D052](../modern/EXTENSION-WORK.md?plain=1#L187)
结构 | [`YR_CorePlacementPolicyV1`](../modern/game/extensions/core_policy.h#L55) | `YR_CoreOptionsPolicyV1 base` | —
表成员 | [`YR_CorePlacementPolicyV1.placement_plan`](../modern/game/extensions/core_policy.h#L57) | `int32_t (__cdecl *placement_plan)(int32_t side,int32_t building,YR_CorePlanV1*,YR_CoreRouteV1*,YR_CoreTimingV1*,int32_t* source,YR_CoreOptionsV1*,int32_t* build_first)` | [D052](../modern/EXTENSION-WORK.md?plain=1#L187)
结构 | [`YR_CoreDispatchV1`](../modern/game/extensions/core_policy.h#L61) | `YR_CorePlacementPolicyV1 base` | —
表成员 | [`YR_CoreDispatchV1.inset`](../modern/game/extensions/core_policy.h#L63) | `int32_t (__cdecl *inset)(int32_t width,int32_t height)` | —
表成员 | [`YR_CoreDispatchV1.retry`](../modern/game/extensions/core_policy.h#L64) | `int32_t (__cdecl *retry)(int32_t mode,int64_t remaining)` | —
表成员 | [`YR_CoreDispatchV1.launch_effects`](../modern/game/extensions/core_policy.h#L67) | `void (__cdecl *launch_effects)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char* section, void* context,void (__cdecl *emit)(void*,const char* id,int32_t kind))` | —

### 通用计数器 · [counter_policy.h](../modern/game/extensions/counter_policy.h)

引用本头文件的章节　[D011](../modern/COMMON-API.md?plain=1#L29) [D012](../modern/COMMON-API.md?plain=1#L42) [D013](../modern/COMMON-API.md?plain=1#L53) [D014](../modern/COMMON-API.md?plain=1#L67)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_CT_HOUSE`](../modern/game/extensions/counter_policy.h#L15) | `enum { YR_CT_HOUSE, YR_CT_UNIT, YR_CT_TARGET, YR_CT_TARGET_HOUSE, YR_CT_SETTLEMENT }` | —
枚举 | [`YR_CT_PLAYER_BASE`](../modern/game/extensions/counter_policy.h#L18) | `enum { YR_CT_PLAYER_BASE=256 }` | —
枚举 | [`YR_CT_TICK`](../modern/game/extensions/counter_policy.h#L19) | `enum { YR_CT_TICK, YR_CT_CAN_FIRE, YR_CT_SHOT, YR_CT_KILL, YR_CT_CAPTURE, YR_CT_ACTION, YR_CT_HIT, YR_CT_DAMAGE, YR_CT_HEAL, YR_CT_SUPER_CHECK, YR_CT_SUPER, YR_CT_PRODUCED, YR_CT_SUPPLY, YR_CT_HARVEST, YR_CT_SPY, YR_CT_CHARGE, YR_CT_RECOVER, YR_CT_SEAT, YR_CT_MIND, YR_CT_MONEY, YR_CT_LOSS, YR_CT_REFLECT, YR_CT_PRICE, YR_CT_BUY, YR_CT_PANEL, YR_CT_PICK, YR_CT_GATHER, YR_CT_CARGO, YR_CT_RELOAD, YR_CT_QUOTE, YR_CT_BALANCE, YR_CT_REBATE }` | —
枚举 | [`YR_CT_ATTACH`](../modern/game/extensions/counter_policy.h#L25) | `enum { YR_CT_ATTACH=1, YR_CT_DETACH, YR_CT_BUILD, YR_CT_GRANT, YR_CT_ACTIVATE, YR_CT_NOTICE }` | —
枚举 | [`YR_CT_MISSION_ACCESS`](../modern/game/extensions/counter_policy.h#L29) | `enum { YR_CT_MISSION_ACCESS=7, YR_CT_PERMIT, YR_CT_PROHIBIT, YR_CT_PERMANENT, YR_CT_HIDDEN, YR_CT_AVAILABLE, YR_CT_UNUSED, YR_CT_DELIVER_UNIT, YR_CT_EXPIRE_WEAPON }` | —
枚举 | [`YR_CT_DENY`](../modern/game/extensions/counter_policy.h#L34) | `enum { YR_CT_DENY=1, YR_CT_NO_ROF=2, YR_CT_NO_AMMO=4, YR_CT_HANDLED=8, YR_CT_ACTOR_LOST=16, YR_CT_AMMO_EMPTY=32, YR_CT_AMMO_INCOMPLETE=64 }` | —
枚举 | [`YR_CT_READ_NONE`](../modern/game/extensions/counter_policy.h#L38) | `enum { YR_CT_READ_NONE, YR_CT_READ_HEALTH, YR_CT_READ_HEALTH_PERCENT, YR_CT_READ_AMMO, YR_CT_READ_ROF_REMAINING, YR_CT_READ_RELOAD_REMAINING, YR_CT_READ_IRONCURTAIN_REMAINING, YR_CT_READ_CLOAK_REMAINING, YR_CT_READ_EMP_REMAINING, YR_CT_READ_CHRONO_REMAINING, YR_CT_READ_BERSERK_REMAINING, YR_CT_READ_EXPERIENCE, YR_CT_READ_RANK, YR_CT_READ_GATTLING_VALUE, YR_CT_READ_GATTLING_STAGE, YR_CT_READ_PASSENGERS, YR_CT_READ_POSITION_X, YR_CT_READ_POSITION_Y, YR_CT_READ_POSITION_Z, YR_CT_READ_FIREPOWER_MULTIPLIER, YR_CT_READ_ARMOR_MULTIPLIER, YR_CT_READ_HOUSE_MONEY, YR_CT_READ_HOUSE_POWEROUTPUT, YR_CT_READ_HOUSE_POWERDRAIN, YR_CT_READ_HOUSE_POWERSURPLUS, YR_CT_READ_TYPE_STRENGTH, YR_CT_READ_TYPE_AMMO, YR_CT_READ_TYPE_COST, YR_CT_READ_WEAPON_DAMAGE, YR_CT_READ_WEAPON_ROF, YR_CT_READ_WEAPON_RANGE, YR_CT_READ_WEAPON_BURST, YR_CT_READ_WEAPON_SPEED, YR_CT_READ_COUNTER, YR_CT_READ_HEIGHT, YR_CT_READ_INAIR, YR_CT_READ_DEACTIVATED, YR_CT_READ_CLOAK_STATE, YR_CT_READ_CLOAK_PROGRESS, YR_CT_READ_STORAGE, YR_CT_READ_STORAGE_VALUE, YR_CT_READ_STORAGE_PERCENT, YR_CT_READ_HOUSE_CREDITSSPENT, YR_CT_READ_HOUSE_HARVESTEDCREDITS, YR_CT_READ_HOUSE_COSTUNITS, YR_CT_READ_HOUSE_COSTINFANTRY, YR_CT_READ_HOUSE_COSTAIRCRAFT, YR_CT_READ_HOUSE_COSTBUILDINGS, YR_CT_READ_HOUSE_COSTDEFENSES, YR_CT_READ_TYPE_SPEED, YR_CT_READ_TYPE_SIGHT, YR_CT_READ_TYPE_STORAGE, YR_CT_READ_TYPE_PASSENGERS, YR_CT_READ_BUILDING_OCCUPANTS, YR_CT_READ_SCENARIO_FRAME, YR_CT_READ_CAPTURE_COUNT, YR_CT_READ_CAPTURE_CAPACITY, YR_CT_READ_CAPTURE_OVERLOADREMAINING, YR_CT_READ_SUBMARINE_DEPTH, YR_CT_READ_SUBMARINE_EXPOSEREMAINING, YR_CT_READ_MIND_LOAD, YR_CT_READ_MIND_STRENGTH, YR_CT_READ_MIND_PRESSURE, YR_CT_READ_MIND_EXCESS, YR_CT_READ_MIND_CAPACITY, YR_CT_READ_MIND_TOLERANCE, YR_CT_READ_COUNTER_CAP, YR_CT_READ_HOUSE_COUNTER, YR_CT_READ_HOUSE_COUNTER_CAP, YR_CT_READ_BUILDING_POWERDRAIN, YR_CT_READ_BUILDING_POWEROUTPUT, YR_CT_READ_BUILDING_REPAIRPROGRESS, YR_CT_READ_BUILDING_UPGRADELEVEL, YR_CT_READ_CELL_LEVEL, YR_CT_READ_CELL_OREVALUE, YR_CT_READ_CELL_RADIATION, YR_CT_READ_CONSTRUCTION_PROGRESS, YR_CT_READ_FACTORY_BALANCE, YR_CT_READ_FACTORY_BUILDFRAMES, YR_CT_READ_FACTORY_DONE, YR_CT_READ_FACTORY_ONHOLD, YR_CT_READ_FACTORY_PROGRESS, YR_CT_READ_FACTORY_QUEUED, YR_CT_READ_HOUSE_AIRCRAFT, YR_CT_READ_HOUSE_AIRPADS, YR_CT_READ_HOUSE_BARRACKS, YR_CT_READ_HOUSE_BUILDINGS, YR_CT_READ_HOUSE_CONYARDS, YR_CT_READ_HOUSE_INFANTRY, YR_CT_READ_HOUSE_KILLEDBUILDINGS, YR_CT_READ_HOUSE_KILLEDUNITS, YR_CT_READ_HOUSE_NAVY, YR_CT_READ_HOUSE_OREPURIFIERS, YR_CT_READ_HOUSE_OWNED, YR_CT_READ_HOUSE_POWERPERCENT, YR_CT_READ_HOUSE_PRESENT, YR_CT_READ_HOUSE_PRODUCED, YR_CT_READ_HOUSE_SHIPYARDS, YR_CT_READ_HOUSE_STOLENCREDITS, YR_CT_READ_HOUSE_STORAGE, YR_CT_READ_HOUSE_STORAGEPERCENT, YR_CT_READ_HOUSE_UNITS, YR_CT_READ_HOUSE_WARFACTORIES, YR_CT_READ_PROTOCOL_EXPERIENCE, YR_CT_READ_PROTOCOL_POINTS, YR_CT_READ_REFLECTION_COUNT, YR_CT_READ_ROF, YR_CT_READ_SCENARIO_GLOBAL, YR_CT_READ_SCENARIO_LOCAL, YR_CT_READ_SCENARIO_REMAINING, YR_CT_READ_SLAVE_CAPACITY, YR_CT_READ_SLAVE_REGENFRAMES, YR_CT_READ_SLAVE_RELOADFRAMES, YR_CT_READ_SPAWN_ALIVE, YR_CT_READ_SPAWN_CAPACITY, YR_CT_READ_SPAWN_DOCKED, YR_CT_READ_SPAWN_LAUNCHING, YR_CT_READ_SPAWN_REGENFRAMES, YR_CT_READ_SPAWN_RELOADFRAMES, YR_CT_READ_SPEED, YR_CT_READ_SPEED_MULTIPLIER, YR_CT_READ_SPEED_PERCENTAGE, YR_CT_READ_STORAGE_COUNTER, YR_CT_READ_SUPER_ONHOLD, YR_CT_READ_SUPER_READY, YR_CT_READ_SUPER_RECHARGEFRAMES, YR_CT_READ_SUPER_REMAINING, YR_CT_READ_SUPER_STATE, YR_CT_READ_TEMPORAL_PERSTEP, YR_CT_READ_TEMPORAL_REMAINING, YR_CT_READ_TYPE_BUILDLIMIT, YR_CT_READ_PASSENGERS_COUNTER, }` | —
枚举 | [`YR_CT_SELF`](../modern/game/extensions/counter_policy.h#L165) | `enum { YR_CT_SELF, YR_CT_AIM, YR_CT_TRANSPORT, YR_CT_PARENT, YR_CT_CONTROLLER }` | —
结构 | [`YR_CounterValueV1`](../modern/game/extensions/counter_policy.h#L166) | `double value; uint32_t frame; int32_t extra` | —
结构 | [`YR_ChoiceV1`](../modern/game/extensions/counter_policy.h#L173) | `const char *id,*title,*description,*icon; int32_t level,levels,points,cash,enabled,confirm` | —
结构 | [`YR_CounterViewV1`](../modern/game/extensions/counter_policy.h#L177) | `uint32_t struct_size; int32_t first,capacity; YR_ChoiceV1* rows; int32_t count,columns,lines,points,experience,cooldown,button; const char* title` | —
结构 | [`YR_ProtocolViewV1`](../modern/game/extensions/counter_policy.h#L186) | `YR_CounterViewV1 base; int32_t draw, open_requested` | —
结构 | [`YR_ProtocolStatusV1`](../modern/game/extensions/counter_policy.h#L192) | `YR_ProtocolViewV1 base; uint64_t used; int32_t cooldown_total` | —
结构 | [`YR_ProtocolSkinV1`](../modern/game/extensions/counter_policy.h#L199) | `YR_ProtocolStatusV1 base; const char *main_background, *bottom_background, *palette` | —
结构 | [`YR_ProtocolEdgeV1`](../modern/game/extensions/counter_policy.h#L211) | `int32_t index,level` | —
结构 | [`YR_ProtocolNodeV1`](../modern/game/extensions/counter_policy.h#L214) | `int32_t column,layer; int32_t group,limit; int32_t first,count,minimum` | —
枚举 | [`YR_PROTOCOL_LOCKED`](../modern/game/extensions/counter_policy.h#L219) | `enum { YR_PROTOCOL_LOCKED=1, YR_PROTOCOL_PENDING=2, YR_PROTOCOL_NO_FACTORY=3 }` | —
结构 | [`YR_ProtocolProgressV1`](../modern/game/extensions/counter_policy.h#L220) | `int32_t taken,locked` | —
结构 | [`YR_ProtocolTreeV1`](../modern/game/extensions/counter_policy.h#L223) | `YR_ProtocolSkinV1 base; uint64_t revision; const YR_ProtocolNodeV1* nodes; const YR_ProtocolEdgeV1* edges; int32_t edge_count; const int32_t* indices; YR_ProtocolProgressV1* progress` | [D044](../modern/EXTENSION-WORK.md?plain=1#L5)
结构 | [`YR_CounterQuoteV1`](../modern/game/extensions/counter_policy.h#L233) | `uint32_t struct_size; void* context` | —
辅助回调 | [`YR_CounterQuoteV1.line`](../modern/game/extensions/counter_policy.h#L236) | `void (__cdecl *line)(void*,const char* id,const char* label,double cost,double available)` | —
结构 | [`YR_BalanceStyleV1`](../modern/game/extensions/counter_policy.h#L242) | `int32_t x,y,sidebar,bar; uint32_t color; const wchar_t* title` | —
结构 | [`YR_BalanceViewV1`](../modern/game/extensions/counter_policy.h#L247) | `YR_CounterQuoteV1 base; YR_BalanceStyleV1* style` | —
枚举 | [`YR_CT_SOURCE_INFANTRY`](../modern/game/extensions/counter_policy.h#L253) | `enum { YR_CT_SOURCE_INFANTRY=2 }` | —
结构 | [`YR_CounterEventV1`](../modern/game/extensions/counter_policy.h#L254) | `uint32_t struct_size, event, frame; int32_t owner, target_owner, burst, aircraft, powered, ai; const char *id, *unit, *target; double amount, health, target_health; void* context; double* accepted; int32_t max_health, target_kind, allied, nested; double size, contents; int32_t target_id; uint32_t cell; int32_t production_cost; int32_t incoming, body, turret, weapon, unit_type; const char* country; YR_CounterViewV1* view; const double* stored; double* capacities; int32_t* groups; const char* const* ores; const YR_CargoStyleV1** styles; double armor; const YR_CounterQuoteV1* quote; uint32_t source_fields; int32_t* unload_wait` | [D013](../modern/COMMON-API.md?plain=1#L53) [D049](../modern/EXTENSION-WORK.md?plain=1#L117)
辅助回调 | [`YR_CounterEventV1.get`](../modern/game/extensions/counter_policy.h#L261) | `int32_t (__cdecl *get)(void*,int32_t,const char*,YR_CounterValueV1*)` | —
辅助回调 | [`YR_CounterEventV1.put`](../modern/game/extensions/counter_policy.h#L262) | `int32_t (__cdecl *put)(void*,int32_t,const char*,const YR_CounterValueV1*)` | —
辅助回调 | [`YR_CounterEventV1.cash`](../modern/game/extensions/counter_policy.h#L266) | `int32_t (__cdecl *cash)(void*,int32_t,int32_t)` | —
辅助回调 · 可选 | [`YR_CounterEventV1.effect`](../modern/game/extensions/counter_policy.h#L272) | `int32_t (__cdecl *effect)(void*,uint32_t,const char*,int32_t)` | —
辅助回调 · 可选 | [`YR_CounterEventV1.notice`](../modern/game/extensions/counter_policy.h#L275) | `void (__cdecl *notice)(void*,const wchar_t*,uint32_t,uint32_t)` | —
辅助回调 · 可选 | [`YR_CounterEventV1.source_live`](../modern/game/extensions/counter_policy.h#L278) | `int32_t (__cdecl *source_live)(void*,int32_t,uint32_t,int32_t)` | —
辅助回调 · 可选 | [`YR_CounterEventV1.draw`](../modern/game/extensions/counter_policy.h#L280) | `int32_t (__cdecl *draw)(void*,int32_t lo,int32_t hi)` | —
辅助回调 · 可选 | [`YR_CounterEventV1.reply`](../modern/game/extensions/counter_policy.h#L287) | `int32_t (__cdecl *reply)(void*,int32_t attacker,int32_t owner,int32_t weapon,int32_t damage,const char* override_id)` | —
辅助回调 · 可选 | [`YR_CounterEventV1.attach`](../modern/game/extensions/counter_policy.h#L288) | `int32_t (__cdecl *attach)(void*,const char*,uint32_t channel,int32_t add)` | —
辅助回调 · 可选 | [`YR_CounterEventV1.sample`](../modern/game/extensions/counter_policy.h#L290) | `int32_t (__cdecl *sample)(void*,uint32_t object,uint32_t field,const char* id,int32_t slot,double* value)` | —
辅助回调 · 可选 | [`YR_CounterEventV1.notice_at`](../modern/game/extensions/counter_policy.h#L302) | `void (__cdecl *notice_at)(void*,const wchar_t*,uint32_t color,uint32_t viewers, int32_t recipient,int32_t at_firer,int32_t dx,int32_t dy)` | —
辅助回调 · 可选 | [`YR_CounterEventV1.award_effect`](../modern/game/extensions/counter_policy.h#L309) | `int32_t (__cdecl *award_effect)(void*,const char* effect,int32_t duration, uint32_t mode,const char* const* types,uint32_t count)` | —
辅助回调 · 可选 | [`YR_CounterEventV1.power_loss`](../modern/game/extensions/counter_policy.h#L311) | `int32_t (__cdecl *power_loss)(void*,int32_t amount,int32_t duration)` | —
辅助回调 · 可选 | [`YR_CounterEventV1.announce`](../modern/game/extensions/counter_policy.h#L312) | `void (__cdecl *announce)(void*,const char* voice)` | —
辅助回调 · 可选 | [`YR_CounterEventV1.edit`](../modern/game/extensions/counter_policy.h#L319) | `int32_t (__cdecl *edit)(void*,uint32_t operation,uint32_t missing_house)` | —
辅助回调 · 可选 | [`YR_CounterEventV1.read_source`](../modern/game/extensions/counter_policy.h#L323) | `int32_t (__cdecl *read_source)(void*,uint32_t object,uint32_t field,const char* id, int32_t slot,double* value,double* maximum)` | —
辅助回调 · 可选 | [`YR_CounterEventV1.echo_live`](../modern/game/extensions/counter_policy.h#L325) | `int32_t (__cdecl *echo_live)(void*,int32_t attacker,int32_t owner,int32_t weapon,const char* override_id)` | —
枚举 | [`YR_CT_EDIT_CHECK`](../modern/game/extensions/counter_policy.h#L327) | `enum { YR_CT_EDIT_CHECK, YR_CT_EDIT_BEGIN, YR_CT_EDIT_COMMIT, YR_CT_EDIT_CANCEL }` | —
枚举 | [`YR_AWARD_CHECK`](../modern/game/extensions/counter_policy.h#L328) | `enum { YR_AWARD_CHECK, YR_AWARD_EXISTING, YR_AWARD_PRODUCED }` | —
结构 | [`YR_CounterPolicyV1`](../modern/game/extensions/counter_policy.h#L329) | `uint32_t struct_size` | [D049](../modern/EXTENSION-WORK.md?plain=1#L117)
表成员 | [`YR_CounterPolicyV1.begin`](../modern/game/extensions/counter_policy.h#L331) | `void (__cdecl *begin)(const YR_SidebarConfigV2*,YR_EntryExistsV1,YR_ListEntriesV1)` | —
表成员 | [`YR_CounterPolicyV1.section`](../modern/game/extensions/counter_policy.h#L332) | `void (__cdecl *section)(const YR_SidebarConfigV2*,const char*,YR_EntryExistsV1,YR_ListEntriesV1)` | —
表成员 | [`YR_CounterPolicyV1.events`](../modern/game/extensions/counter_policy.h#L333) | `uint32_t (__cdecl *events)(void)` | —
表成员 | [`YR_CounterPolicyV1.apply`](../modern/game/extensions/counter_policy.h#L334) | `uint32_t (__cdecl *apply)(const YR_CounterEventV1*)` | —
表成员 · 可选 | [`YR_CounterPolicyV1.instant`](../modern/game/extensions/counter_policy.h#L335) | `int32_t (__cdecl *instant)(const char*)` | —
表成员 · 可选 | [`YR_CounterPolicyV1.slots`](../modern/game/extensions/counter_policy.h#L336) | `const struct YR_CounterSlotsV1* (__cdecl *slots)(void)` | —
枚举 | [`YR_PERMISSION_MISSION`](../modern/game/extensions/counter_policy.h#L341) | `enum { YR_PERMISSION_MISSION=1, YR_PERMISSION_ALLOW=2, YR_PERMISSION_BLOCK=3 }` | —
结构 | [`YR_BuildPermissionV1`](../modern/game/extensions/counter_policy.h#L342) | `uint32_t struct_size, kind; int32_t duration; char target[128]` | —
枚举 | [`YR_DELIVER_POWER`](../modern/game/extensions/counter_policy.h#L347) | `enum { YR_DELIVER_POWER=1, YR_DELIVER_BUILDING=2, YR_DELIVER_LIMBO=3, YR_DELIVER_UNIT=4 }` | —
结构 | [`YR_DeliveryRuleV1`](../modern/game/extensions/counter_policy.h#L348) | `uint32_t struct_size, kind; int32_t amount, permanent, activate, limbo_id; char target[128]` | —
结构 | [`YR_CounterPermissionV1`](../modern/game/extensions/counter_policy.h#L353) | `YR_CounterPolicyV1 base` | —
表成员 | [`YR_CounterPermissionV1.build_permission`](../modern/game/extensions/counter_policy.h#L355) | `int32_t (__cdecl *build_permission)(const YR_SidebarConfigV2*,YR_EntryExistsV1, const char* section,int32_t mission,YR_BuildPermissionV1*)` | —
结构 | [`YR_CounterDeliveryV1`](../modern/game/extensions/counter_policy.h#L358) | `YR_CounterPermissionV1 base` | —
表成员 | [`YR_CounterDeliveryV1.delivery_rule`](../modern/game/extensions/counter_policy.h#L360) | `int32_t (__cdecl *delivery_rule)(const YR_SidebarConfigV2*,YR_EntryExistsV1, const char* section,YR_DeliveryRuleV1*)` | —
结构 | [`YR_OreSupplyV1`](../modern/game/extensions/counter_policy.h#L365) | `uint32_t struct_size; int32_t amount, frames, stock, public_access, play_anim; char ore[64]` | —
结构 | [`YR_CounterMiningV1`](../modern/game/extensions/counter_policy.h#L370) | `YR_CounterDeliveryV1 base` | —
表成员 | [`YR_CounterMiningV1.supply_rule`](../modern/game/extensions/counter_policy.h#L372) | `int32_t (__cdecl *supply_rule)(const YR_SidebarConfigV2*,YR_EntryExistsV1, const char* section,YR_OreSupplyV1*)` | [D055](../modern/EXTENSION-WORK.md?plain=1#L217)
枚举 | [`YR_BAR_FILL`](../modern/game/extensions/counter_policy.h#L377) | `enum { YR_BAR_FILL=0, YR_BAR_GROUPS=1, YR_BAR_FRAMES=2 }` | —
结构 | [`YR_CounterBarV1`](../modern/game/extensions/counter_policy.h#L378) | `const char *image, *box; int32_t x,y,box_x,box_y,box_frame,mode,frame,spacing; int32_t count,rounds,round_frame` | —
回调类型 | [`YR_CounterPaintV1`](../modern/game/extensions/counter_policy.h#L383) | `typedef void (__cdecl *YR_CounterPaintV1)(void*,const YR_CounterBarV1*)` | —
枚举 | [`YR_CT_SOURCE_QUOTED_REBATE`](../modern/game/extensions/counter_policy.h#L384) | `enum { YR_CT_SOURCE_QUOTED_REBATE=4 }` | —
结构 | [`YR_CounterReadV1`](../modern/game/extensions/counter_policy.h#L385) | `YR_CounterMiningV1 base` | —
表成员 | [`YR_CounterReadV1.bars`](../modern/game/extensions/counter_policy.h#L387) | `void (__cdecl *bars)(const YR_CounterEventV1*,int32_t infantry,void*,YR_CounterPaintV1)` | [D054](../modern/EXTENSION-WORK.md?plain=1#L205)
表成员 | [`YR_CounterReadV1.rebate`](../modern/game/extensions/counter_policy.h#L390) | `double (__cdecl *rebate)(const YR_CounterEventV1*)` | —
枚举 | [`YR_CT_SCOPE_UNIT`](../modern/game/extensions/counter_policy.h#L397) | `enum { YR_CT_SCOPE_UNIT, YR_CT_SCOPE_HOUSE, YR_CT_SCOPE_SEAT, YR_CT_SCOPE_STORAGE, YR_CT_SCOPE_ECHO, YR_CT_SCOPE_LOAD, YR_CT_SCOPE_STRENGTH, YR_CT_SCOPE_PRESSURE, YR_CT_SCOPE_EXCESS }` | —
结构 | [`YR_CounterResolveV1`](../modern/game/extensions/counter_policy.h#L399) | `YR_CounterReadV1 base` | —
表成员 | [`YR_CounterResolveV1.resolve`](../modern/game/extensions/counter_policy.h#L401) | `int32_t (__cdecl *resolve)(const YR_CounterEventV1*,const char* name,int32_t house, double* value,double* capacity)` | [D053](../modern/EXTENSION-WORK.md?plain=1#L195)
枚举 | [`YR_CU_CONTINUOUS`](../modern/game/extensions/counter_policy.h#L407) | `enum { YR_CU_CONTINUOUS=1, YR_CU_INITIALIZE=2, YR_CU_REFLECTION=4, YR_CU_COMMON_AMMO=32 }` | —
枚举 | [`YR_CU_INERT`](../modern/game/extensions/counter_policy.h#L410) | `enum { YR_CU_INERT=0, YR_CU_QUEUE=1, YR_CU_ECHO_QUEUE=2, YR_CU_OWNER_TYPE=3, YR_CU_AIRPORT_QUEUE=4 }` | —
常量 | [`YR_CT_AIRPORT_KEY`](../modern/game/extensions/counter_policy.h#L414) | `YR_CT_AIRPORT_KEY "$Airport"` | —
结构 | [`YR_CounterUpdateV1`](../modern/game/extensions/counter_policy.h#L415) | `YR_CounterResolveV1 base` | —
表成员 | [`YR_CounterUpdateV1.type_updates`](../modern/game/extensions/counter_policy.h#L417) | `uint32_t (__cdecl *type_updates)(const char* unit)` | —
表成员 | [`YR_CounterUpdateV1.row_kind`](../modern/game/extensions/counter_policy.h#L420) | `uint32_t (__cdecl *row_kind)(const char* key)` | —
表成员 | [`YR_CounterUpdateV1.update_both`](../modern/game/extensions/counter_policy.h#L423) | `uint32_t (__cdecl *update_both)(const YR_CounterEventV1*)` | —
枚举 | [`YR_CW_PROJECTILE`](../modern/game/extensions/counter_policy.h#L429) | `enum { YR_CW_PROJECTILE=1, YR_CW_DISK_LASER=2, YR_CW_SPAWNER=4 }` | —
结构 | [`YR_CounterWeaponV1`](../modern/game/extensions/counter_policy.h#L430) | `YR_CounterUpdateV1 base` | —
表成员 | [`YR_CounterWeaponV1.weapon_section`](../modern/game/extensions/counter_policy.h#L432) | `void (__cdecl *weapon_section)(const YR_SidebarConfigV2*,const char* id, YR_EntryExistsV1,YR_ListEntriesV1,uint32_t facts)` | —
枚举 | [`YR_CT_SOURCE_ORDER`](../modern/game/extensions/counter_policy.h#L437) | `enum { YR_CT_SOURCE_ORDER=8, YR_CT_SOURCE_REFLECTED=16, YR_CT_SOURCE_DRIVEN=32 }` | —
枚举 | [`YR_CT_SOURCE_BEARING16`](../modern/game/extensions/counter_policy.h#L440) | `enum { YR_CT_SOURCE_BEARING16=64 }` | —
枚举 | [`YR_CT_SOURCE_ECHO_STABLE`](../modern/game/extensions/counter_policy.h#L443) | `enum { YR_CT_SOURCE_ECHO_STABLE=128 }` | —
枚举 | [`YR_CT_SOURCE_BINDING`](../modern/game/extensions/counter_policy.h#L446) | `enum { YR_CT_SOURCE_BINDING=256 }` | —
枚举 | [`YR_CT_SOURCE_CLOCK_UPDATE`](../modern/game/extensions/counter_policy.h#L450) | `enum { YR_CT_SOURCE_CLOCK_UPDATE=512, YR_CT_ADVANCE_CLOCK=-1 }` | —
枚举 | [`YR_CT_PREPAY`](../modern/game/extensions/counter_policy.h#L455) | `enum { YR_CT_PREPAY=1, YR_CT_LAUNCHED, YR_CT_REWARD, YR_CT_SCORE }` | —
结构 | [`YR_CounterSettlementV1`](../modern/game/extensions/counter_policy.h#L456) | `YR_CounterWeaponV1 base` | —
表成员 | [`YR_CounterSettlementV1.settle`](../modern/game/extensions/counter_policy.h#L458) | `uint32_t (__cdecl *settle)(const YR_CounterEventV1*,uint32_t phase)` | —
结构 | [`YR_CounterRearmV1`](../modern/game/extensions/counter_policy.h#L462) | `YR_CounterSettlementV1 base` | —
表成员 | [`YR_CounterRearmV1.replaces_rof`](../modern/game/extensions/counter_policy.h#L464) | `int32_t (__cdecl *replaces_rof)(const char* weapon,const char* unit,int32_t max_health)` | —
回调类型 | [`YR_CounterFieldLinkV1`](../modern/game/extensions/counter_policy.h#L468) | `typedef int32_t (__cdecl *YR_CounterFieldLinkV1)(void*,uint32_t meter,uint32_t impact)` | —
结构 | [`YR_CounterLifecycleV1`](../modern/game/extensions/counter_policy.h#L469) | `YR_CounterRearmV1 base` | —
表成员 | [`YR_CounterLifecycleV1.retype`](../modern/game/extensions/counter_policy.h#L472) | `void (__cdecl *retype)(const YR_CounterEventV1*)` | —
表成员 | [`YR_CounterLifecycleV1.charge`](../modern/game/extensions/counter_policy.h#L474) | `uint32_t (__cdecl *charge)(const YR_CounterEventV1*,YR_CounterFieldLinkV1)` | —
表成员 | [`YR_CounterLifecycleV1.contribute`](../modern/game/extensions/counter_policy.h#L476) | `int32_t (__cdecl *contribute)(const YR_CounterEventV1*,uint32_t meter,uint32_t impact,int32_t remove)` | —
枚举 | [`YR_BAR_PIPS`](../modern/game/extensions/counter_policy.h#L479) | `enum { YR_BAR_PIPS=3 }` | —
结构 | [`YR_CounterPipsV1`](../modern/game/extensions/counter_policy.h#L480) | `YR_CounterBarV1 base; int32_t total,empty_frame` | [D053](../modern/EXTENSION-WORK.md?plain=1#L195)

### counter_queue · [counter_queue.h](../modern/game/extensions/counter_queue.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_CounterQueueV1`](../modern/game/extensions/counter_queue.h#L10) | `uint32_t struct_size` | —
表成员 | [`YR_CounterQueueV1.save_slot`](../modern/game/extensions/counter_queue.h#L12) | `int32_t (__cdecl *save_slot)(const char* meter,int32_t impact)` | —
表成员 | [`YR_CounterQueueV1.load_slot`](../modern/game/extensions/counter_queue.h#L13) | `int32_t (__cdecl *load_slot)(const char* meter,int32_t slot,uint32_t* order)` | —
表成员 · 可选 | [`YR_CounterQueueV1.meter_id`](../modern/game/extensions/counter_queue.h#L16) | `uint32_t (__cdecl *meter_id)(uint32_t ordinal)` | —

### 通用计数器单机回放 · [counter_replay.h](../modern/game/extensions/counter_replay.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_CounterReplayV1`](../modern/game/extensions/counter_replay.h#L10) | `uint32_t struct_size; uint32_t reserved; uint64_t provider, configuration; const YR_CounterPolicyV1* policy` | —

### 乘员和心控槽位 · [counter_slots.h](../modern/game/extensions/counter_slots.h)

引用本头文件的章节　[D011](../modern/COMMON-API.md?plain=1#L29) [D066](../modern/EXTENSION-WORK.md?plain=1#L407)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_SLOT_SEAT`](../modern/game/extensions/counter_slots.h#L12) | `enum { YR_SLOT_SEAT=1,YR_SLOT_SOURCE=2,YR_SLOT_TARGET=3,YR_SLOT_DYNAMIC=4 }` | —
枚举 | [`YR_SLOT_ALLOW`](../modern/game/extensions/counter_slots.h#L13) | `enum { YR_SLOT_ALLOW=1,YR_SLOT_ALLIES=2,YR_SLOT_NESTED=4,YR_SLOT_CONTENTS=8, YR_SLOT_OVERLOAD=16,YR_SLOT_ANY=32,YR_SLOT_FAST_ENTER=64,YR_SLOT_FAST_EXIT=128, YR_SLOT_OLDEST=256,YR_SLOT_NEWEST=512, YR_SLOT_NATIVE_OVERLOAD=1024, YR_SLOT_VISIBILITY=2048, YR_SLOT_AUDIENCE_SHIFT=12, YR_SLOT_TRANSFER=32768 }` | —
结构 | [`YR_CounterSlotV1`](../modern/game/extensions/counter_slots.h#L17) | `uint32_t struct_size,index,flags; const char* name; const char* capacity; const char* channel; double maximum,limit,cost,strength,tolerance` | —
结构 | [`YR_CounterSlotsV1`](../modern/game/extensions/counter_slots.h#L24) | `uint32_t struct_size` | [D011](../modern/COMMON-API.md?plain=1#L29) [D049](../modern/EXTENSION-WORK.md?plain=1#L117)
辅助回调 | [`YR_CounterSlotsV1.count`](../modern/game/extensions/counter_slots.h#L26) | `uint32_t (__cdecl *count)(const char* type,uint32_t mode)` | —
辅助回调 | [`YR_CounterSlotsV1.describe`](../modern/game/extensions/counter_slots.h#L27) | `int32_t (__cdecl *describe)(const char* type,uint32_t mode,uint32_t position, const char* other,uint32_t kind,double size,YR_CounterSlotV1* out)` | —
辅助回调 | [`YR_CounterSlotsV1.allows`](../modern/game/extensions/counter_slots.h#L29) | `int32_t (__cdecl *allows)(const char* weapon,const char* slot)` | —
结构 | [`YR_SeatPolicyV1`](../modern/game/extensions/counter_slots.h#L33) | `YR_CounterSlotsV1 base` | —
辅助回调 | [`YR_SeatPolicyV1.select`](../modern/game/extensions/counter_slots.h#L35) | `int32_t (__cdecl *select)(const char*,const char*,uint32_t,double,int32_t same,int32_t allied, int32_t nested,int32_t fallback,void*,int32_t (__cdecl *fits)(void*,uint32_t,const YR_CounterSlotV1*))` | —
结构 | [`YR_ThresholdPolicyV1`](../modern/game/extensions/counter_slots.h#L44) | `YR_SeatPolicyV1 base` | [D187](../modern/YRPP-X64-SDK.md?plain=1#L188)
辅助回调 | [`YR_ThresholdPolicyV1.reached`](../modern/game/extensions/counter_slots.h#L46) | `int32_t (__cdecl *reached)(double total,double need,int32_t explicit_target)` | —

### 国家乘员 · [country_crew.h](../modern/game/extensions/country_crew.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
回调类型 | [`YR_FindInfantryV1`](../modern/game/extensions/country_crew.h#L11) | `typedef int32_t (__cdecl *YR_FindInfantryV1)(const char* name)` | —
结构 | [`YR_CountryCrewV1`](../modern/game/extensions/country_crew.h#L12) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_CountryCrewV1.configure`](../modern/game/extensions/country_crew.h#L16) | `void (__cdecl *configure)(void*, const YR_SidebarConfigV2*)` | —
表成员 | [`YR_CountryCrewV1.resolve`](../modern/game/extensions/country_crew.h#L20) | `int32_t (__cdecl *resolve)(void*, const YR_SidebarConfigV2*, const char* country, YR_FindInfantryV1)` | —

### 光标素材 · [cursor_art.h](../modern/game/extensions/cursor_art.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_CursorArtV1`](../modern/game/extensions/cursor_art.h#L11) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_CursorArtV1.select_image`](../modern/game/extensions/cursor_art.h#L16) | `int32_t (__cdecl *select_image)(void*, const YR_SidebarConfigV2*, char* name, uint32_t capacity)` | —

### 航空队航向 · [directional.h](../modern/game/extensions/directional.h)

引用本头文件的章节　[D014](../modern/COMMON-API.md?plain=1#L67)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_HeadingCellV1`](../modern/game/extensions/directional.h#L6) | `int16_t X,Y` | —
结构 | [`YR_HeadingRouteV1`](../modern/game/extensions/directional.h#L7) | `YR_HeadingCellV1 entry, target, exit` | —
回调类型 | [`YR_HeadingInsideV1`](../modern/game/extensions/directional.h#L8) | `typedef int32_t (__cdecl *YR_HeadingInsideV1)(int32_t x,int32_t y)` | —
结构 | [`YR_DirectionalV1`](../modern/game/extensions/directional.h#L9) | `uint32_t struct_size` | —
表成员 | [`YR_DirectionalV1.spacing`](../modern/game/extensions/directional.h#L13) | `int32_t (__cdecl *spacing)(const YR_SidebarConfigV2*,const char* section)` | —
表成员 | [`YR_DirectionalV1.route`](../modern/game/extensions/directional.h#L14) | `int32_t (__cdecl *route)(YR_HeadingCellV1 first,YR_HeadingCellV1 second, int32_t lane,int32_t count,int32_t spacing,YR_HeadingInsideV1 inside,YR_HeadingRouteV1* out)` | —
结构 | [`YR_DirectionalDragV1`](../modern/game/extensions/directional.h#L18) | `YR_DirectionalV1 base` | —
表成员 · 可选 | [`YR_DirectionalDragV1.drag_spacing`](../modern/game/extensions/directional.h#L20) | `int32_t (__cdecl *drag_spacing)(const YR_SidebarConfigV2*,const char* section)` | —
回调类型 | [`YR_FormationCheckV1`](../modern/game/extensions/directional.h#L27) | `typedef int32_t (__cdecl *YR_FormationCheckV1)(void*,int32_t lane,int32_t x,int32_t y)` | —
结构 | [`YR_FormationSlotV1`](../modern/game/extensions/directional.h#L28) | `YR_HeadingCellV1 cell; int32_t valid` | —
结构 | [`YR_FormationV1`](../modern/game/extensions/directional.h#L29) | `YR_DirectionalDragV1 base` | [D184](../modern/YRPP-X64-SDK.md?plain=1#L164)
表成员 | [`YR_FormationV1.layout`](../modern/game/extensions/directional.h#L31) | `int32_t (__cdecl *layout)(YR_HeadingCellV1 anchor,YR_HeadingCellV1 facing,int32_t pixels, int32_t count,void* user,YR_FormationCheckV1 check,YR_FormationSlotV1* out)` | —
表成员 | [`YR_FormationV1.budget`](../modern/game/extensions/directional.h#L33) | `int32_t (__cdecl *budget)(int32_t queued,int32_t capacity)` | —

### 方向装甲与来袭角度 · [directional_armor.h](../modern/game/extensions/directional_armor.h)

引用本头文件的章节　[D012](../modern/COMMON-API.md?plain=1#L42)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_DirectionalArmorV1`](../modern/game/extensions/directional_armor.h#L11) | `uint32_t struct_size` | —
表成员 | [`YR_DirectionalArmorV1.begin`](../modern/game/extensions/directional_armor.h#L13) | `void (__cdecl *begin)(const YR_SidebarConfigV2*)` | —
表成员 | [`YR_DirectionalArmorV1.vehicle`](../modern/game/extensions/directional_armor.h#L14) | `void (__cdecl *vehicle)(const YR_SidebarConfigV2*,const char*)` | —
表成员 | [`YR_DirectionalArmorV1.warhead`](../modern/game/extensions/directional_armor.h#L15) | `void (__cdecl *warhead)(const YR_SidebarConfigV2*,const char*)` | —
表成员 | [`YR_DirectionalArmorV1.directional`](../modern/game/extensions/directional_armor.h#L17) | `int32_t (__cdecl *directional)(const char* warhead)` | —
表成员 | [`YR_DirectionalArmorV1.damage`](../modern/game/extensions/directional_armor.h#L20) | `int32_t (__cdecl *damage)(const char* vehicle,const char* warhead, int32_t facing,int32_t incoming,int32_t damage)` | —
结构 | [`YR_DirectionalFactorV1`](../modern/game/extensions/directional_armor.h#L25) | `YR_DirectionalArmorV1 base` | [D049](../modern/EXTENSION-WORK.md?plain=1#L117)
表成员 · 可选 | [`YR_DirectionalFactorV1.factor`](../modern/game/extensions/directional_armor.h#L27) | `double (__cdecl *factor)(const char* vehicle,const char* warhead, int32_t facing,int32_t incoming)` | —

### 掉落箱子 · [drop_crate_api.h](../modern/game/extensions/drop_crate_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
回调类型 | [`PH_TryDrop`](../modern/game/extensions/drop_crate_api.h#L22) | `typedef int32_t (__cdecl *PH_TryDrop)(void* context, int32_t dx, int32_t dy, int32_t powerup)` | —
结构 | [`PhobosDropCrateV1`](../modern/game/extensions/drop_crate_api.h#L25) | `uint32_t struct_size, semantics` | —
表成员 | [`PhobosDropCrateV1.parse`](../modern/game/extensions/drop_crate_api.h#L27) | `int32_t (__cdecl *parse)(const char* name)` | —
表成员 | [`PhobosDropCrateV1.override_value`](../modern/game/extensions/drop_crate_api.h#L28) | `int32_t (__cdecl *override_value)(int32_t behavior, int32_t index, int32_t* out)` | —
表成员 | [`PhobosDropCrateV1.place`](../modern/game/extensions/drop_crate_api.h#L30) | `int32_t (__cdecl *place)(void* context, int32_t powerup, PH_TryDrop try_drop)` | —

### economic_visual_api · [economic_visual_api.h](../modern/game/extensions/economic_visual_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_CargoReceiptV1`](../modern/game/extensions/economic_visual_api.h#L9) | `YR_CargoSettlementV1 base; int32_t* refund` | —
结构 | [`YR_HarvestArtV1`](../modern/game/extensions/economic_visual_api.h#L13) | `YR_BHarvestV1 base; uint32_t count,move; const int32_t* animations` | —

### 工程师规则 · [engineer_rules.h](../modern/game/extensions/engineer_rules.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_EngineerRulesV1`](../modern/game/extensions/engineer_rules.h#L11) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_EngineerRulesV1.configure_type`](../modern/game/extensions/engineer_rules.h#L15) | `void (__cdecl *configure_type)(void*, const YR_SidebarConfigV2*, const char* type)` | —
表成员 | [`YR_EngineerRulesV1.resolve`](../modern/game/extensions/engineer_rules.h#L18) | `void (__cdecl *resolve)(void*, const char* type, float* threshold, float* damage)` | —

### 场景地形与光照 · [environment_policy.h](../modern/game/extensions/environment_policy.h)

引用本头文件的章节　[D012](../modern/COMMON-API.md?plain=1#L42) [D013](../modern/COMMON-API.md?plain=1#L53)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_EnvLightV1`](../modern/game/extensions/environment_policy.h#L12) | `int32_t color[4],duration,delay; char group[64]` | —
结构 | [`YR_EnvBindingV1`](../modern/game/extensions/environment_policy.h#L13) | `YR_EnvLightV1 light; int32_t radius,duration,strength,damage,restore; int32_t cone,distance,height,turret,color[3]` | —
回调类型 | [`YR_EnvSampleV1`](../modern/game/extensions/environment_policy.h#L18) | `typedef int32_t (__cdecl *YR_EnvSampleV1)(int32_t,int32_t,int32_t*,int32_t*)` | —
结构 | [`YR_EnvironmentV1`](../modern/game/extensions/environment_policy.h#L19) | `uint32_t struct_size` | [D201](../modern/YRPP-X64-SDK.md?plain=1#L356)
表成员 | [`YR_EnvironmentV1.begin`](../modern/game/extensions/environment_policy.h#L21) | `int32_t (__cdecl *begin)(const YR_SidebarConfigV2*,YR_EntryExistsV1,YR_ListEntriesV1)` | —
表成员 | [`YR_EnvironmentV1.bind`](../modern/game/extensions/environment_policy.h#L22) | `int32_t (__cdecl *bind)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,int32_t,YR_EnvBindingV1*)` | —
表成员 | [`YR_EnvironmentV1.mix`](../modern/game/extensions/environment_policy.h#L23) | `int32_t (__cdecl *mix)(const YR_EnvLightV1*,uint32_t,const int32_t*,int32_t*)` | —
表成员 | [`YR_EnvironmentV1.trace`](../modern/game/extensions/environment_policy.h#L24) | `int32_t (__cdecl *trace)(int32_t,int32_t,int32_t,int32_t,int32_t,int32_t,YR_EnvSampleV1,int32_t*)` | —
结构 | [`YR_EnvironmentLayersV1`](../modern/game/extensions/environment_policy.h#L28) | `YR_EnvironmentV1 base` | —
表成员 · 可选 | [`YR_EnvironmentLayersV1.profile`](../modern/game/extensions/environment_policy.h#L30) | `int32_t (__cdecl *profile)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*, char* name,uint32_t capacity,int32_t* break_top)` | —
结构 | [`YR_EnvironmentTileV1`](../modern/game/extensions/environment_policy.h#L33) | `YR_EnvironmentLayersV1 base` | —
表成员 · 可选 | [`YR_EnvironmentTileV1.tile`](../modern/game/extensions/environment_policy.h#L36) | `int32_t (__cdecl *tile)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char* profile)` | —
枚举 | [`YR_SURFACE_LAND`](../modern/game/extensions/environment_policy.h#L38) | `enum { YR_SURFACE_LAND=1,YR_SURFACE_PLATFORM,YR_SURFACE_ICE, YR_SURFACE_RAISE,YR_SURFACE_LOWER,YR_SURFACE_FILL }` | —
结构 | [`YR_SurfaceLimitsV1`](../modern/game/extensions/environment_policy.h#L40) | `uint32_t struct_size, mode; int32_t height, restore_interval, affect_all_land; int32_t tile, cracked_tile, crack_delay; double crack_weight, break_weight` | —
结构 | [`YR_EnvironmentSurfaceV1`](../modern/game/extensions/environment_policy.h#L46) | `YR_EnvironmentTileV1 base` | —
表成员 | [`YR_EnvironmentSurfaceV1.surface_limits`](../modern/game/extensions/environment_policy.h#L49) | `int32_t (__cdecl *surface_limits)(const YR_SidebarConfigV2*,YR_EntryExistsV1, const char* profile,YR_SurfaceLimitsV1*)` | —
回调类型 | [`YR_StartLightV1`](../modern/game/extensions/environment_policy.h#L55) | `typedef uint64_t (__cdecl *YR_StartLightV1)(const YR_EnvLightV1*)` | —
回调类型 | [`YR_StopLightV1`](../modern/game/extensions/environment_policy.h#L56) | `typedef int32_t (__cdecl *YR_StopLightV1)(uint64_t)` | —
结构 | [`YR_EnvironmentLightingV1`](../modern/game/extensions/environment_policy.h#L57) | `YR_EnvironmentSurfaceV1 base` | —
表成员 | [`YR_EnvironmentLightingV1.attach`](../modern/game/extensions/environment_policy.h#L59) | `void (__cdecl *attach)(YR_StartLightV1,YR_StopLightV1)` | [D055](../modern/EXTENSION-WORK.md?plain=1#L217)
表成员 | [`YR_EnvironmentLightingV1.begin_light`](../modern/game/extensions/environment_policy.h#L60) | `uint64_t (__cdecl *begin_light)(const char* profile)` | [D055](../modern/EXTENSION-WORK.md?plain=1#L217)
表成员 | [`YR_EnvironmentLightingV1.end_light`](../modern/game/extensions/environment_policy.h#L61) | `int32_t (__cdecl *end_light)(uint64_t handle)` | [D055](../modern/EXTENSION-WORK.md?plain=1#L217)
结构 | [`YR_ReliefCellV1`](../modern/game/extensions/environment_policy.h#L65) | `int32_t tile,land; uint8_t sub,level,slope,elevation` | —
结构 | [`YR_ReliefEditV1`](../modern/game/extensions/environment_policy.h#L69) | `int32_t x,y; YR_ReliefCellV1 before,after` | —
枚举 | [`YR_RELIEF_READ`](../modern/game/extensions/environment_policy.h#L73) | `enum { YR_RELIEF_READ=1,YR_RELIEF_BUSY=2,YR_RELIEF_DEFORMABLE=4 }` | —
枚举 | [`YR_RELIEF_STEP`](../modern/game/extensions/environment_policy.h#L74) | `enum { YR_RELIEF_STEP=7,YR_RELIEF_VALIDATE=8 }` | —
枚举 | [`YR_RELIEF_BLOCKED`](../modern/game/extensions/environment_policy.h#L75) | `enum { YR_RELIEF_BLOCKED=0,YR_RELIEF_READY=1,YR_RELIEF_EMPTY=2,YR_RELIEF_CONFLICT=3 }` | —
结构 | [`YR_ReliefRequestV1`](../modern/game/extensions/environment_policy.h#L76) | `uint32_t struct_size,mode; int32_t x,y,radius,height; const YR_ReliefEditV1* region; uint32_t count; void* context` | —
辅助回调 | [`YR_ReliefRequestV1.read`](../modern/game/extensions/environment_policy.h#L82) | `uint32_t (__cdecl *read)(void*,int32_t,int32_t,YR_ReliefCellV1*)` | —
辅助回调 | [`YR_ReliefRequestV1.art`](../modern/game/extensions/environment_policy.h#L83) | `int32_t (__cdecl *art)(void*,int32_t slope,int32_t level,YR_ReliefCellV1*)` | —
辅助回调 | [`YR_ReliefRequestV1.emit`](../modern/game/extensions/environment_policy.h#L84) | `int32_t (__cdecl *emit)(void*,const YR_ReliefEditV1*)` | —
结构 | [`YR_EnvironmentReliefV1`](../modern/game/extensions/environment_policy.h#L86) | `YR_EnvironmentLightingV1 base` | —
表成员 | [`YR_EnvironmentReliefV1.plan_relief`](../modern/game/extensions/environment_policy.h#L88) | `int32_t (__cdecl *plan_relief)(const YR_ReliefRequestV1*)` | [D054](../modern/EXTENSION-WORK.md?plain=1#L205)

### 经验换算与晋升 · [experience_growth.h](../modern/game/extensions/experience_growth.h)

引用本头文件的章节　[D016](../modern/COMMON-API.md?plain=1#L95)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_XP_KILL`](../modern/game/extensions/experience_growth.h#L9) | `enum { YR_XP_KILL, YR_XP_BONUS, YR_XP_DAMAGE, YR_XP_REPAIR }` | —
枚举 | [`YR_XP_OWNER`](../modern/game/extensions/experience_growth.h#L10) | `enum { YR_XP_OWNER=1, YR_XP_ALLIES=2, YR_XP_ENEMIES=4, YR_XP_NEUTRAL=8, YR_XP_SPECIAL=16 }` | —
结构 | [`YR_GrowthInputV1`](../modern/game/extensions/experience_growth.h#L11) | `uint32_t struct_size, reason, relation; int32_t cost; const char* type; double progress, amount, ratio, cap` | —
结构 | [`YR_GrowthV1`](../modern/game/extensions/experience_growth.h#L17) | `uint32_t struct_size` | —
表成员 | [`YR_GrowthV1.enabled`](../modern/game/extensions/experience_growth.h#L21) | `uint32_t (__cdecl *enabled)(const char* type)` | —
表成员 | [`YR_GrowthV1.advance`](../modern/game/extensions/experience_growth.h#L22) | `double (__cdecl *advance)(const YR_GrowthInputV1*)` | —

### 扩展加载、侧栏与注册表 · [extension.h](../modern/game/extensions/extension.h)

引用本头文件的章节　[D002](../modern/COMMON-API-QUICKSTART.md?plain=1#L7) [D041](../modern/EXTENSION-PORTING.md?plain=1#L155) [D059](../modern/EXTENSION-WORK.md?plain=1#L318) [D082](../modern/PHOBOS-EXTENSION.md?plain=1#L357) [D124](../modern/README.md?plain=1#L230) [D158](../modern/YRPP-X64-GAPS.md?plain=1#L11)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
常量 | [`YR_EXTENSION_ABI_V1`](../modern/game/extensions/extension.h#L7) | `YR_EXTENSION_ABI_V1 1u` | —
常量 | [`YR_EXTENSION_ABI_V2`](../modern/game/extensions/extension.h#L8) | `YR_EXTENSION_ABI_V2 2u` | —
导出 | [`YR_Extension_Query`](../modern/game/extensions/extension.h#L9) | `YR_EXTENSION_QUERY_EXPORT "YR_Extension_Query"` | [D076](../modern/PHOBOS-EXTENSION.md?plain=1#L231) [D077](../modern/PHOBOS-EXTENSION.md?plain=1#L241) [D122](../modern/README.md?plain=1#L175) [D123](../modern/README.md?plain=1#L205) [D124](../modern/README.md?plain=1#L230) [D125](../modern/RENDER-API.md?plain=1#L7) [D140](../modern/YRPP-X64-AUDIT.md?plain=1#L73) [D196](../modern/YRPP-X64-SDK.md?plain=1#L239)
结构 | [`YR_ExtensionHostV1`](../modern/game/extensions/extension.h#L16) | `uint32_t struct_size; uint32_t abi_version; void* log_context` | —
基础回调 | [`YR_ExtensionHostV1.log`](../modern/game/extensions/extension.h#L20) | `void (__cdecl *log)(void* log_context, const char* message)` | [D061](../modern/EXTENSION-WORK.md?plain=1#L344)
结构 | [`YR_ExtensionApiV1`](../modern/game/extensions/extension.h#L23) | `uint32_t struct_size; uint32_t abi_version` | —
基础回调 | [`YR_ExtensionApiV1.start`](../modern/game/extensions/extension.h#L27) | `int32_t (__cdecl *start)(const YR_ExtensionHostV1* host, void** state)` | —
基础回调 | [`YR_ExtensionApiV1.stop`](../modern/game/extensions/extension.h#L28) | `void (__cdecl *stop)(void* state)` | —
基础回调 · 可选 | [`YR_ExtensionApiV1.after_logic`](../modern/game/extensions/extension.h#L30) | `void (__cdecl *after_logic)(void* state, uint32_t frame)` | —
枚举 | [`YR_INI_UI`](../modern/game/extensions/extension.h#L35) | `enum { YR_INI_UI, YR_INI_PLAYER, YR_INI_RULES, YR_INI_MAP, YR_INI_ART = 0x53504152, YR_INI_AI = 0x53504149 }` | —
结构 | [`YR_SidebarConfigV2`](../modern/game/extensions/extension.h#L37) | `const char* side; void* context` | [D059](../modern/EXTENSION-WORK.md?plain=1#L318) [D061](../modern/EXTENSION-WORK.md?plain=1#L344) [D062](../modern/EXTENSION-WORK.md?plain=1#L359) [D063](../modern/EXTENSION-WORK.md?plain=1#L378) [D110](../modern/PHOBOS-EXTENSION.md?plain=1#L753) [D111](../modern/PHOBOS-EXTENSION.md?plain=1#L765) [D112](../modern/PHOBOS-EXTENSION.md?plain=1#L775)
基础回调 | [`YR_SidebarConfigV2.read`](../modern/game/extensions/extension.h#L40) | `int32_t (__cdecl *read)(void*, uint32_t source, const char* section, const char* key, char* buffer, uint32_t capacity)` | [D015](../modern/COMMON-API.md?plain=1#L91)
基础回调 | [`YR_SidebarConfigV2.localize`](../modern/game/extensions/extension.h#L42) | `const wchar_t* (__cdecl *localize)(void*, const char* key)` | —
枚举 | [`YR_UI_CREDITS`](../modern/game/extensions/extension.h#L45) | `enum { YR_UI_CREDITS = 1, YR_UI_POWER = 2, YR_UI_WEEDS = 4 }` | —
结构 | [`YR_SidebarValuesV2`](../modern/game/extensions/extension.h#L46) | `int32_t output, drain, blackout, has_buildings, weeds` | —
枚举 | [`YR_ALIGN_LEFT`](../modern/game/extensions/extension.h#L49) | `enum { YR_ALIGN_LEFT, YR_ALIGN_CENTER, YR_ALIGN_RIGHT }` | —
常量 | [`YR_TOOLTIP_RGB`](../modern/game/extensions/extension.h#L50) | `YR_TOOLTIP_RGB 0xffffffffu` | —
结构 | [`YR_SidebarLabelV2`](../modern/game/extensions/extension.h#L51) | `wchar_t text[96]; int32_t x, y; uint32_t rgb, alignment` | —
结构 | [`YR_SidebarLabelsV2`](../modern/game/extensions/extension.h#L56) | `YR_SidebarLabelV2 power, weeds` | —
结构 | [`YR_ExtensionApiV2`](../modern/game/extensions/extension.h#L60) | `YR_ExtensionApiV1 base` | —
基础回调 · 可选 | [`YR_ExtensionApiV2.configure_sidebar`](../modern/game/extensions/extension.h#L63) | `uint32_t (__cdecl *configure_sidebar)(void*, const YR_SidebarConfigV2*)` | —
基础回调 | [`YR_ExtensionApiV2.credit_step`](../modern/game/extensions/extension.h#L64) | `int32_t (__cdecl *credit_step)(void*, int32_t distance)` | —
基础回调 | [`YR_ExtensionApiV2.sidebar_labels`](../modern/game/extensions/extension.h#L65) | `void (__cdecl *sidebar_labels)(void*, const YR_SidebarValuesV2*, YR_SidebarLabelsV2*)` | —
枚举 | [`YR_UI_HARVEST`](../modern/game/extensions/extension.h#L68) | `enum { YR_UI_HARVEST = 8, YR_UI_PROGRESS = 16 }` | —
结构 | [`YR_TabV2`](../modern/game/extensions/extension.h#L69) | `int32_t frames, stage; int32_t x, y, frame` | —
结构 | [`YR_TimerStyleV2`](../modern/game/extensions/extension.h#L73) | `int32_t priority, percentage` | —
结构 | [`YR_DisplayExtrasV2`](../modern/game/extensions/extension.h#L76) | `YR_DisplayExtrasV2` | [D083](../modern/PHOBOS-EXTENSION.md?plain=1#L425)
基础回调 · 可选 | [`YR_DisplayExtrasV2.counted`](../modern/game/extensions/extension.h#L77) | `int32_t (__cdecl *counted)(void*, const YR_SidebarConfigV2*, const char* type, int32_t default_value)` | —
基础回调 · 可选 | [`YR_DisplayExtrasV2.harvester`](../modern/game/extensions/extension.h#L78) | `void (__cdecl *harvester)(void*, int32_t active, int32_t total, YR_SidebarLabelV2*)` | —
基础回调 · 可选 | [`YR_DisplayExtrasV2.progress`](../modern/game/extensions/extension.h#L79) | `void (__cdecl *progress)(void*, int32_t side, YR_TabV2* four_tabs)` | —
基础回调 · 可选 | [`YR_DisplayExtrasV2.timer_style`](../modern/game/extensions/extension.h#L80) | `void (__cdecl *timer_style)(void*, const YR_SidebarConfigV2*, const char* type, YR_TimerStyleV2*)` | —
基础回调 · 可选 | [`YR_DisplayExtrasV2.timer_text`](../modern/game/extensions/extension.h#L81) | `void (__cdecl *timer_text)(void*, int32_t remaining, int32_t duration, wchar_t* text, uint32_t capacity)` | —
结构 | [`YR_ExtensionApiV2Display`](../modern/game/extensions/extension.h#L83) | `YR_ExtensionApiV2 prefix; YR_DisplayExtrasV2 extras` | —
回调类型 | [`YR_ExtensionQuery`](../modern/game/extensions/extension.h#L90) | `typedef const YR_ExtensionApiV1* (__cdecl *YR_ExtensionQuery)(uint32_t abi_version)` | —
常量 | [`YR_SERVICES_ABI_V1`](../modern/game/extensions/extension.h#L94) | `YR_SERVICES_ABI_V1 1u` | —
导出 | [`YR_Extension_Services`](../modern/game/extensions/extension.h#L95) | `YR_SERVICES_QUERY_EXPORT "YR_Extension_Services"` | [D001](../AGENTS.md?plain=1#L3) [D002](../modern/COMMON-API-QUICKSTART.md?plain=1#L7) [D041](../modern/EXTENSION-PORTING.md?plain=1#L155) [D047](../modern/EXTENSION-WORK.md?plain=1#L69) [D123](../modern/README.md?plain=1#L205) [D124](../modern/README.md?plain=1#L230) [D125](../modern/RENDER-API.md?plain=1#L7) [D136](../modern/VXL-BAKING.md?plain=1#L26) [D140](../modern/YRPP-X64-AUDIT.md?plain=1#L73) [D161](../modern/YRPP-X64-MODULES.md?plain=1#L18) [D196](../modern/YRPP-X64-SDK.md?plain=1#L239)
结构 | [`YR_ServicesV1`](../modern/game/extensions/extension.h#L97) | `uint32_t struct_size; uint32_t abi_version; void* context` | [D197](../modern/YRPP-X64-SDK.md?plain=1#L255)
基础回调 | [`YR_ServicesV1.publish`](../modern/game/extensions/extension.h#L103) | `int32_t (__cdecl *publish)(void*, const char* name, uint32_t version, const void* table, uint32_t bytes)` | [D057](../modern/EXTENSION-WORK.md?plain=1#L286)
基础回调 | [`YR_ServicesV1.find`](../modern/game/extensions/extension.h#L105) | `const void* (__cdecl *find)(void*, const char* name, uint32_t version, uint32_t minimum_bytes)` | —
结构 | [`YR_ServiceHooksV1`](../modern/game/extensions/extension.h#L108) | `uint32_t struct_size; uint32_t abi_version` | —
基础回调 · 可选 | [`YR_ServiceHooksV1.publish`](../modern/game/extensions/extension.h#L113) | `int32_t (__cdecl *publish)(void* state, const YR_ServicesV1* registry)` | —
基础回调 · 可选 | [`YR_ServiceHooksV1.connect`](../modern/game/extensions/extension.h#L114) | `int32_t (__cdecl *connect)(void* state, const YR_ServicesV1* registry)` | —
基础回调 | [`YR_ServiceHooksV1.disconnect`](../modern/game/extensions/extension.h#L117) | `void (__cdecl *disconnect)(void* state)` | —
回调类型 | [`YR_ExtensionServicesQuery`](../modern/game/extensions/extension.h#L120) | `typedef const YR_ServiceHooksV1* (__cdecl *YR_ExtensionServicesQuery)(uint32_t version)` | —

### 工厂进度与样式 · [factory_bars.h](../modern/game/extensions/factory_bars.h)

引用本头文件的章节　[D058](../modern/EXTENSION-WORK.md?plain=1#L300)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_ProgressInputV1`](../modern/game/extensions/factory_bars.h#L10) | `int32_t independent, order[2], slots[3]` | —
结构 | [`YR_ProducerProgressV1`](../modern/game/extensions/factory_bars.h#L13) | `uint32_t struct_size` | —
表成员 | [`YR_ProducerProgressV1.read`](../modern/game/extensions/factory_bars.h#L16) | `int32_t (__cdecl *read)(const YR_ProgressInputV1*, int32_t* first, int32_t* second)` | —
结构 | [`YR_FactoryStyleV1`](../modern/game/extensions/factory_bars.h#L18) | `int32_t enabled, visibility, x, y, frame; char shape[128]` | —
结构 | [`YR_FactoryBarsV1`](../modern/game/extensions/factory_bars.h#L22) | `uint32_t struct_size` | [D190](../modern/YRPP-X64-SDK.md?plain=1#L215)
表成员 | [`YR_FactoryBarsV1.configure`](../modern/game/extensions/factory_bars.h#L24) | `void (__cdecl *configure)(const YR_SidebarConfigV2*, YR_FactoryStyleV1*)` | —
枚举 | [`YR_ProgressSource`](../modern/game/extensions/factory_bars.h#L31) | `enum YR_ProgressSource { YR_PROGRESS_SUPER = 1, YR_PROGRESS_UNIT_FORCE = 2, YR_PROGRESS_UNIT_IRON = 3, YR_PROGRESS_BUILDING_FORCE = 4, YR_PROGRESS_BUILDING_IRON = 5, YR_PROGRESS_UNIT_TEMPORAL = 6, YR_PROGRESS_BUILDING_TEMPORAL = 7 }` | [D190](../modern/YRPP-X64-SDK.md?plain=1#L215)
结构 | [`YR_ProgressBarsV1`](../modern/game/extensions/factory_bars.h#L40) | `YR_FactoryBarsV1 base` | —
表成员 | [`YR_ProgressBarsV1.style`](../modern/game/extensions/factory_bars.h#L42) | `void (__cdecl *style)(const YR_SidebarConfigV2*, int32_t kind, YR_FactoryStyleV1*)` | [D190](../modern/YRPP-X64-SDK.md?plain=1#L215)

### 血条 · [health_bar.h](../modern/game/extensions/health_bar.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_HealthBarStyleV1`](../modern/game/extensions/health_bar.h#L10) | `int32_t length; int32_t rows; char board[128]` | —
结构 | [`YR_HealthBarV1`](../modern/game/extensions/health_bar.h#L15) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_HealthBarV1.configure_type`](../modern/game/extensions/health_bar.h#L18) | `void (__cdecl *configure_type)(void*, const YR_SidebarConfigV2*, const char* type)` | —
表成员 | [`YR_HealthBarV1.style`](../modern/game/extensions/health_bar.h#L20) | `const YR_HealthBarStyleV1* (__cdecl *style)(void*, const char* type)` | —
结构 | [`YR_ShieldStylesV1`](../modern/game/extensions/health_bar.h#L24) | `YR_HealthBarV1 base` | —
表成员 | [`YR_ShieldStylesV1.shield`](../modern/game/extensions/health_bar.h#L26) | `int32_t (__cdecl *shield)(const YR_SidebarConfigV2*,const char* unit,const char* shield, YR_HealthBarStyleV1* out)` | —

### 所属方动作 · [house_actions_api.h](../modern/game/extensions/house_actions_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`PH_HouseOrder`](../modern/game/extensions/house_actions_api.h#L16) | `int32_t selector, operation, operand` | —
结构 | [`PhobosHouseActionsV1`](../modern/game/extensions/house_actions_api.h#L20) | `uint32_t struct_size, semantics` | —
表成员 | [`PhobosHouseActionsV1.plan`](../modern/game/extensions/house_actions_api.h#L22) | `int32_t (__cdecl *plan)(int32_t id, int32_t value, int32_t p3, int32_t p4, PH_HouseOrder* out)` | —
表成员 | [`PhobosHouseActionsV1.edit`](../modern/game/extensions/house_actions_api.h#L24) | `int32_t (__cdecl *edit)(int32_t current, int32_t operation, int32_t operand, int32_t* result)` | —

### 输入法跟随 · [ime_follow.h](../modern/game/extensions/ime_follow.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_ImeCaretV1`](../modern/game/extensions/ime_follow.h#L12) | `int32_t edit_x, edit_y, prefix_width, line_height; int32_t logical_width, logical_height; int32_t viewport_x, viewport_y, viewport_width, viewport_height` | —
回调类型 | [`YR_ApplyImeAnchorV1`](../modern/game/extensions/ime_follow.h#L17) | `typedef int32_t (__cdecl *YR_ApplyImeAnchorV1)(void*, int32_t client_x, int32_t client_y)` | —
结构 | [`YR_ImeFollowV1`](../modern/game/extensions/ime_follow.h#L18) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_ImeFollowV1.begin`](../modern/game/extensions/ime_follow.h#L22) | `void (__cdecl *begin)(void*, const YR_SidebarConfigV2*)` | —
表成员 | [`YR_ImeFollowV1.enabled`](../modern/game/extensions/ime_follow.h#L23) | `int32_t (__cdecl *enabled)(void*)` | —
表成员 | [`YR_ImeFollowV1.update`](../modern/game/extensions/ime_follow.h#L24) | `void (__cdecl *update)(void*, const YR_ImeCaretV1*, YR_ApplyImeAnchorV1, void*)` | —

### 按来源读取 INI 节内键名 · [ini_keys.h](../modern/game/extensions/ini_keys.h)

引用本头文件的章节　[D015](../modern/COMMON-API.md?plain=1#L91) [D056](../modern/EXTENSION-WORK.md?plain=1#L280)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
回调类型 | [`YR_EntryVisitV1`](../modern/game/extensions/ini_keys.h#L9) | `typedef void (__cdecl *YR_EntryVisitV1)(void*,const char* text)` | —
回调类型 | [`YR_ListEntriesV1`](../modern/game/extensions/ini_keys.h#L10) | `typedef void (__cdecl *YR_ListEntriesV1)(void*,uint32_t,const char*,YR_EntryVisitV1,void*)` | —
结构 | [`YR_IniKeysV1`](../modern/game/extensions/ini_keys.h#L18) | `uint32_t struct_size` | —
表成员 | [`YR_IniKeysV1.keys`](../modern/game/extensions/ini_keys.h#L20) | `YR_ListEntriesV1 keys` | [D015](../modern/COMMON-API.md?plain=1#L91) [D056](../modern/EXTENSION-WORK.md?plain=1#L280)

### 抛射体拦截 · [interceptor_policy.h](../modern/game/extensions/interceptor_policy.h)

引用本头文件的章节　[D011](../modern/COMMON-API.md?plain=1#L29)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_InterceptorV1`](../modern/game/extensions/interceptor_policy.h#L11) | `uint32_t struct_size` | —
表成员 | [`YR_InterceptorV1.reset`](../modern/game/extensions/interceptor_policy.h#L13) | `void (__cdecl *reset)(void)` | —
表成员 | [`YR_InterceptorV1.configure`](../modern/game/extensions/interceptor_policy.h#L14) | `void (__cdecl *configure)(const YR_SidebarConfigV2*,const char*,int32_t (__cdecl *)(void*,uint32_t,const char*,const char*))` | —
表成员 | [`YR_InterceptorV1.weapon`](../modern/game/extensions/interceptor_policy.h#L15) | `int32_t (__cdecl *weapon)(const char*)` | —

### 载入画面 · [loadscreen.h](../modern/game/extensions/loadscreen.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_LoadScreenInputV1`](../modern/game/extensions/loadscreen.h#L13) | `YR_SidebarConfigV2 config; int32_t side_index` | —
辅助回调 | [`YR_LoadScreenInputV1.key`](../modern/game/extensions/loadscreen.h#L16) | `const char* (__cdecl *key)(void* context, const char* section, int32_t ordinal, const char* name)` | —
结构 | [`YR_LoadLayerV1`](../modern/game/extensions/loadscreen.h#L19) | `char image[128], palette[128]; int32_t dx, dy` | —
结构 | [`YR_LoadArtV1`](../modern/game/extensions/loadscreen.h#L24) | `YR_LoadLayerV1 title, frame, bar` | —
结构 | [`YR_LoadScreenV1`](../modern/game/extensions/loadscreen.h#L28) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_LoadScreenV1.configure`](../modern/game/extensions/loadscreen.h#L33) | `int32_t (__cdecl *configure)(void*, const YR_LoadScreenInputV1*, YR_LoadArtV1*)` | —

### 离线只读场景、对象与地图通知 · [local_events_api.h](../modern/game/extensions/local_events_api.h)

引用本头文件的章节　[D064](../modern/EXTENSION-WORK.md?plain=1#L391) [D158](../modern/YRPP-X64-GAPS.md?plain=1#L11) [D165](../modern/YRPP-X64-PHASE1.md?plain=1#L40)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_NOTICE_SESSION`](../modern/game/extensions/local_events_api.h#L11) | `enum { YR_NOTICE_SESSION=1, YR_NOTICE_OBJECT=2, YR_NOTICE_MAP=4 }` | —
枚举 | [`YR_NOTICE_READY`](../modern/game/extensions/local_events_api.h#L12) | `enum { YR_NOTICE_READY=1, YR_NOTICE_CLEARING, YR_NOTICE_RESTORED, YR_NOTICE_REJECTED, YR_NOTICE_RESTORE_FAILED, YR_NOTICE_UNAVAILABLE, YR_NOTICE_CREATED=10, YR_NOTICE_REMOVED, YR_NOTICE_ENTERED, YR_NOTICE_LEFT, YR_NOTICE_OWNER_CHANGED, YR_NOTICE_MAP_EVENT=20 }` | —
枚举 | [`YR_REASON_NONE`](../modern/game/extensions/local_events_api.h#L18) | `enum { YR_REASON_NONE=0, YR_REASON_PLACED, YR_REASON_BOARDED, YR_REASON_UNLOADED, YR_REASON_WITHDRAWN, YR_REASON_REMOVED, YR_REASON_ABANDONED, YR_REASON_SOLD, YR_REASON_CAPTURED, YR_REASON_CONTROL, YR_REASON_RELEASE, YR_REASON_PERMANENT, YR_REASON_DEPENDENT }` | —
结构 | [`YR_LocalNoticeV1`](../modern/game/extensions/local_events_api.h#L24) | `uint32_t struct_size, channel, event, reason; uint64_t generation; int32_t frame; int32_t type_index, owner_id, previous_owner_id; YR_TechnoRefV1 subject; int32_t x, y, z; int32_t map_event, actor_id, super_index` | [D197](../modern/YRPP-X64-SDK.md?plain=1#L255)
回调类型 | [`YR_LocalCallbackV1`](../modern/game/extensions/local_events_api.h#L33) | `typedef void (__cdecl *YR_LocalCallbackV1)(void*,const YR_LocalNoticeV1*)` | —
结构 | [`YR_LocalEventsV1`](../modern/game/extensions/local_events_api.h#L34) | `uint32_t struct_size; void* context` | —
表成员 | [`YR_LocalEventsV1.subscribe`](../modern/game/extensions/local_events_api.h#L39) | `int32_t (__cdecl *subscribe)(void*,uint32_t channels,YR_LocalCallbackV1,void* user)` | —

### 资源搜索路径 · [loose_assets.h](../modern/game/extensions/loose_assets.h)

引用本头文件的章节　[D014](../modern/COMMON-API.md?plain=1#L67)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
回调类型 | [`YR_LooseNameV1`](../modern/game/extensions/loose_assets.h#L6) | `typedef int32_t (__cdecl *YR_LooseNameV1)(void*,const char*)` | —
结构 | [`YR_LooseAssetsV1`](../modern/game/extensions/loose_assets.h#L7) | `uint32_t struct_size` | —
表成员 | [`YR_LooseAssetsV1.parse`](../modern/game/extensions/loose_assets.h#L11) | `int32_t (__cdecl *parse)(const char* names,void* destination,YR_LooseNameV1 append)` | —
结构 | [`YR_ArchiveAssetsV1`](../modern/game/extensions/loose_assets.h#L15) | `YR_LooseAssetsV1 base` | —
表成员 | [`YR_ArchiveAssetsV1.begin`](../modern/game/extensions/loose_assets.h#L17) | `int32_t (__cdecl *begin)(const uint16_t* directory)` | —
表成员 | [`YR_ArchiveAssetsV1.read`](../modern/game/extensions/loose_assets.h#L18) | `int32_t (__cdecl *read)(const char* path,uint8_t* dst,uint32_t capacity)` | —
结构 | [`YR_ArchivePriorityV1`](../modern/game/extensions/loose_assets.h#L22) | `YR_ArchiveAssetsV1 base` | —
表成员 | [`YR_ArchivePriorityV1.preferred`](../modern/game/extensions/loose_assets.h#L24) | `int32_t (__cdecl *preferred)(const char* path)` | —
结构 | [`YR_ArchiveMountV1`](../modern/game/extensions/loose_assets.h#L28) | `YR_ArchivePriorityV1 base` | —
表成员 | [`YR_ArchiveMountV1.mount_zip`](../modern/game/extensions/loose_assets.h#L30) | `int32_t (__cdecl *mount_zip)(const uint8_t* data,uint32_t bytes)` | [D055](../modern/EXTENSION-WORK.md?plain=1#L217)
结构 | [`YR_ArchiveFilesV1`](../modern/game/extensions/loose_assets.h#L35) | `YR_ArchiveMountV1 base` | [D052](../modern/EXTENSION-WORK.md?plain=1#L187)
表成员 | [`YR_ArchiveFilesV1.size`](../modern/game/extensions/loose_assets.h#L37) | `int32_t (__cdecl *size)(const char* path)` | [D053](../modern/EXTENSION-WORK.md?plain=1#L195)

### 地图动作 · [map_actions_api.h](../modern/game/extensions/map_actions_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`PH_MapActionOps`](../modern/game/extensions/map_actions_api.h#L11) | `void* context` | —
辅助回调 | [`PH_MapActionOps.redeploy`](../modern/game/extensions/map_actions_api.h#L13) | `void (__cdecl *redeploy)(void*, int32_t enabled)` | —
辅助回调 | [`PH_MapActionOps.undeploy`](../modern/game/extensions/map_actions_api.h#L15) | `void (__cdecl *undeploy)(void*, const char* type, int32_t house, int32_t waypoint)` | —
辅助回调 | [`PH_MapActionOps.attach`](../modern/game/extensions/map_actions_api.h#L16) | `int32_t (__cdecl *attach)(void*, int32_t follower_index)` | —
辅助回调 | [`PH_MapActionOps.next`](../modern/game/extensions/map_actions_api.h#L17) | `void (__cdecl *next)(void*, const char* filename)` | —
结构 | [`PhobosMapActionsV1`](../modern/game/extensions/map_actions_api.h#L20) | `uint32_t struct_size, semantics` | —
表成员 | [`PhobosMapActionsV1.action`](../modern/game/extensions/map_actions_api.h#L23) | `int32_t (__cdecl *action)(const PH_MapActionOps*, int32_t id, int32_t p3, int32_t waypoint, const char* text, int32_t campaign)` | —
表成员 | [`PhobosMapActionsV1.can_pack`](../modern/game/extensions/map_actions_api.h#L25) | `int32_t (__cdecl *can_pack)(int32_t yard, int32_t redeploy, int32_t controlled)` | —

### 地图事件 · [map_events_api.h](../modern/game/extensions/map_events_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`PH_MapEventOps`](../modern/game/extensions/map_events_api.h#L17) | `void* context` | —
辅助回调 | [`PH_MapEventOps.owns`](../modern/game/extensions/map_events_api.h#L20) | `int32_t (__cdecl *owns)(void*, int32_t house, const char* type)` | —
辅助回调 | [`PH_MapEventOps.matches_house`](../modern/game/extensions/map_events_api.h#L22) | `int32_t (__cdecl *matches_house)(void*, int32_t house)` | —
辅助回调 | [`PH_MapEventOps.matches_type`](../modern/game/extensions/map_events_api.h#L24) | `int32_t (__cdecl *matches_type)(void*, const char* type)` | —
辅助回调 | [`PH_MapEventOps.matches_list`](../modern/game/extensions/map_events_api.h#L26) | `int32_t (__cdecl *matches_list)(void*, int32_t index)` | —
结构 | [`PhobosMapEventsV1`](../modern/game/extensions/map_events_api.h#L29) | `uint32_t struct_size, semantics` | —
表成员 | [`PhobosMapEventsV1.evaluate`](../modern/game/extensions/map_events_api.h#L32) | `int32_t (__cdecl *evaluate)(const PH_MapEventOps*, int32_t id, int32_t house, const char* text)` | —

### 地图变量 · [map_variables.h](../modern/game/extensions/map_variables.h)

引用本头文件的章节　[D084](../modern/PHOBOS-EXTENSION.md?plain=1#L486)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`PH_VariableOps`](../modern/game/extensions/map_variables.h#L12) | `void* context` | —
辅助回调 | [`PH_VariableOps.get`](../modern/game/extensions/map_variables.h#L14) | `int32_t (__cdecl *get)(void*, int32_t global, int32_t index, int32_t* out)` | —
辅助回调 | [`PH_VariableOps.put`](../modern/game/extensions/map_variables.h#L15) | `void (__cdecl *put)(void*, int32_t global, int32_t index, int32_t value)` | —
辅助回调 | [`PH_VariableOps.random_range`](../modern/game/extensions/map_variables.h#L16) | `int32_t (__cdecl *random_range)(void*, int32_t low, int32_t high, int32_t* out)` | —
辅助回调 | [`PH_VariableOps.print`](../modern/game/extensions/map_variables.h#L17) | `void (__cdecl *print)(void*, int32_t value)` | —
结构 | [`PhobosMapVariablesV1`](../modern/game/extensions/map_variables.h#L20) | `uint32_t struct_size, semantics` | —
表成员 | [`PhobosMapVariablesV1.action`](../modern/game/extensions/map_variables.h#L23) | `int32_t (__cdecl *action)(const PH_VariableOps*, int32_t id, int32_t value, int32_t p3, int32_t p4, int32_t p5, int32_t p6)` | —
表成员 | [`PhobosMapVariablesV1.event`](../modern/game/extensions/map_variables.h#L24) | `int32_t (__cdecl *event)(const PH_VariableOps*, int32_t id, int32_t value, const char* text)` | —
表成员 | [`PhobosMapVariablesV1.script`](../modern/game/extensions/map_variables.h#L25) | `int32_t (__cdecl *script)(const PH_VariableOps*, int32_t id, int32_t arg)` | —

### 任务与计时器 · [mission_api.h](../modern/game/extensions/mission_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`PH_MissionTimer`](../modern/game/extensions/mission_api.h#L17) | `int32_t mode, base, reverse` | —
结构 | [`PhobosMissionV1`](../modern/game/extensions/mission_api.h#L21) | `uint32_t struct_size, semantics` | —
表成员 | [`PhobosMissionV1.configure`](../modern/game/extensions/mission_api.h#L23) | `int32_t (__cdecl *configure)(PH_MissionTimer* state, int32_t mode, int32_t base, int32_t reverse)` | —
表成员 | [`PhobosMissionV1.format`](../modern/game/extensions/mission_api.h#L25) | `int32_t (__cdecl *format)(const PH_MissionTimer* state, int32_t seconds, int32_t variable, wchar_t* out, uint32_t capacity)` | —
表成员 | [`PhobosMissionV1.label`](../modern/game/extensions/mission_api.h#L27) | `int32_t (__cdecl *label)(const wchar_t* title, const wchar_t* suffix, wchar_t* out, uint32_t capacity)` | —

### 任务显示 · [mission_display.h](../modern/game/extensions/mission_display.h)

引用本头文件的章节　[D011](../modern/COMMON-API.md?plain=1#L29)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_MissionPageV1`](../modern/game/extensions/mission_display.h#L6) | `int32_t x,y,rows,count,remaining,done,required; uint16_t text[32][96]` | —
结构 | [`YR_MissionDisplayV1`](../modern/game/extensions/mission_display.h#L10) | `uint32_t struct_size` | —
表成员 | [`YR_MissionDisplayV1.page`](../modern/game/extensions/mission_display.h#L14) | `int32_t (__cdecl *page)(const YR_CounterEventV1*,YR_MissionPageV1*)` | —

### 鼠标控制 · [mouse_control.h](../modern/game/extensions/mouse_control.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_MOUSE_NATIVE`](../modern/game/extensions/mouse_control.h#L10) | `enum { YR_MOUSE_NATIVE = -1, YR_MOUSE_CLASSIC = 0, YR_MOUSE_RIGHT = 1 }` | —
结构 | [`YR_MouseControlV1`](../modern/game/extensions/mouse_control.h#L11) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_MouseControlV1.configure`](../modern/game/extensions/mouse_control.h#L15) | `void (__cdecl *configure)(void*, const YR_SidebarConfigV2*, int32_t native_right)` | —
表成员 | [`YR_MouseControlV1.mode`](../modern/game/extensions/mouse_control.h#L16) | `int32_t (__cdecl *mode)(void*)` | —
表成员 | [`YR_MouseControlV1.clear_clicks`](../modern/game/extensions/mouse_control.h#L17) | `void (__cdecl *clear_clicks)(void*)` | —
表成员 | [`YR_MouseControlV1.radar_buttons`](../modern/game/extensions/mouse_control.h#L18) | `uint32_t (__cdecl *radar_buttons)(void*, uint32_t flags)` | —
表成员 | [`YR_MouseControlV1.release`](../modern/game/extensions/mouse_control.h#L22) | `int32_t (__cdecl *release)(void*, int32_t x, int32_t y, uint32_t now, uint32_t double_click_ms, int32_t* range)` | —

### 附加效果与命中 · [observation_policy.h](../modern/game/extensions/observation_policy.h)

引用本头文件的章节　[D012](../modern/COMMON-API.md?plain=1#L42) [D013](../modern/COMMON-API.md?plain=1#L53) [D014](../modern/COMMON-API.md?plain=1#L67)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_OBS_TRAIN`](../modern/game/extensions/observation_policy.h#L12) | `enum { YR_OBS_TRAIN=4, YR_OBS_TRAIN_PERCENT=5 }` | —
结构 | [`YR_ObservationXPV1`](../modern/game/extensions/observation_policy.h#L13) | `double gain, kill, bonus, damage, repair; uint32_t damage_to, repair_to` | —
结构 | [`YR_SharedRecipientV1`](../modern/game/extensions/observation_policy.h#L17) | `YR_GrowthInputV1 input; YR_ObservationXPV1 effects` | —
结构 | [`YR_ObservationWeaponV1`](../modern/game/extensions/observation_policy.h#L21) | `int32_t slot; const char* normal; const char* elite` | —
枚举 | [`YR_CHARGE_PREPARE`](../modern/game/extensions/observation_policy.h#L26) | `enum { YR_CHARGE_PREPARE=1, YR_CHARGE_SHOT=2, YR_CHARGE_TICK=3 }` | —
结构 | [`YR_ChargeStateV1`](../modern/game/extensions/observation_policy.h#L27) | `int32_t phase, duration, owner, type, target, assigned, weapon, model; uint32_t start, idle` | —
结构 | [`YR_ChargeStepV1`](../modern/game/extensions/observation_policy.h#L31) | `uint32_t event, frame; int32_t remaining, owner, type, target, assigned, weapon` | —
枚举 | [`YR_MOUNT_AUTO`](../modern/game/extensions/observation_policy.h#L35) | `enum { YR_MOUNT_AUTO=0,YR_MOUNT_TARGET=1,YR_MOUNT_FIRE=2 }` | —
枚举 | [`YR_MOUNT_SINGLE`](../modern/game/extensions/observation_policy.h#L36) | `enum { YR_MOUNT_SINGLE=0,YR_MOUNT_ALL=1,YR_MOUNT_LIMITED=2,YR_MOUNT_ROUND=3,YR_MOUNT_SELF=4,YR_MOUNT_POSITION=5 }` | —
枚举 | [`YR_MOUNT_SPECIAL`](../modern/game/extensions/observation_policy.h#L38) | `enum { YR_MOUNT_SPECIAL=1<<10, YR_MOUNT_FEEDBACK=1<<11, YR_MOUNT_VERSUS=1<<12, YR_MOUNT_RANGE=1<<13, YR_MOUNT_AA=1<<14, YR_MOUNT_AA_ONLY=1<<15, YR_MOUNT_AG=1<<16 }` | —
结构 | [`YR_MountV1`](../modern/game/extensions/observation_policy.h#L42) | `const char *weapon[2]; int32_t slot, mode, target, interval, limit; int32_t flh[2][3], has_flh[2], body[2], rof[2], aboard[2], mask[2]` | —
结构 | [`YR_ObservationRuleV1`](../modern/game/extensions/observation_policy.h#L47) | `uint32_t struct_size; const char* name; int32_t duration, initial, period, limit, discard; int32_t evasion, attempts, cooldown; double chance; YR_ObservationXPV1 xp; double grant; int32_t percent, max_rank; uint32_t replacement_count; const YR_ObservationWeaponV1* replacements; int32_t freeze, invulnerable; int32_t lock_health, lock_duration, lock_cooldown, threshold_percent; double threshold; const YR_MountV1* mount; const char* evade_success; const char* evade_failed; int32_t shared_damage, split_damage, shared_target; double shared_range; const char* evade_ready; const char* evade_delay; int32_t convert_owner, to_neutral; int32_t translucent; uint32_t mark_count; const char* const* marks` | —
结构 | [`YR_ObservationStackRuleV1`](../modern/game/extensions/observation_policy.h#L76) | `YR_ObservationRuleV1 base; uint32_t cumulative` | —
结构 | [`YR_ObservationLockRuleV1`](../modern/game/extensions/observation_policy.h#L81) | `YR_ObservationStackRuleV1 stack; double threshold_value` | —
结构 | [`YR_ObservationListV1`](../modern/game/extensions/observation_policy.h#L85) | `uint32_t count; const uint32_t* ids` | —
结构 | [`YR_ObservationLiftV1`](../modern/game/extensions/observation_policy.h#L89) | `int32_t duration, height, ramp, rotation, damage, interval` | —
结构 | [`YR_ExtraShotV1`](../modern/game/extensions/observation_policy.h#L92) | `const char* weapon; int32_t has_flh, f, l, h, on_body; int32_t check_rof, check_range, check_aa, check_aa_only, check_ag, check_versus; int32_t feedback, only_aboard` | —
结构 | [`YR_ExtraListV1`](../modern/game/extensions/observation_policy.h#L98) | `uint32_t count; const YR_ExtraShotV1* shots` | —
结构 | [`YR_LowHealthV1`](../modern/game/extensions/observation_policy.h#L102) | `const char* effect; int32_t threshold,repeat,remove_on_recover` | —
结构 | [`YR_ObservationSourceV1`](../modern/game/extensions/observation_policy.h#L106) | `uint32_t struct_size; int32_t duration, adjust, bypass_evasion; YR_ObservationListV1 attach, detach, passenger, cabin; YR_ObservationLiftV1 lift; const char* flare; int32_t flare_count, flare_delay; uint32_t low_count; const YR_LowHealthV1* low` | —
结构 | [`YR_ObservationLevelsV1`](../modern/game/extensions/observation_policy.h#L118) | `YR_ObservationSourceV1 base; uint32_t level_count; const uint32_t* ends` | —
结构 | [`YR_ObservationPolicyV1`](../modern/game/extensions/observation_policy.h#L123) | `uint32_t struct_size` | —
表成员 | [`YR_ObservationPolicyV1.index`](../modern/game/extensions/observation_policy.h#L125) | `int32_t (__cdecl *index)(const char* id)` | —
表成员 | [`YR_ObservationPolicyV1.rule`](../modern/game/extensions/observation_policy.h#L126) | `const YR_ObservationRuleV1* (__cdecl *rule)(uint32_t index)` | —
表成员 | [`YR_ObservationPolicyV1.source`](../modern/game/extensions/observation_policy.h#L127) | `const YR_ObservationSourceV1* (__cdecl *source)(const char* id, int32_t warhead)` | —
表成员 | [`YR_ObservationPolicyV1.advance`](../modern/game/extensions/observation_policy.h#L130) | `double (__cdecl *advance)(const YR_GrowthInputV1*,const YR_ObservationXPV1*)` | —
表成员 | [`YR_ObservationPolicyV1.has_passengers`](../modern/game/extensions/observation_policy.h#L131) | `int32_t (__cdecl *has_passengers)(void)` | —
表成员 | [`YR_ObservationPolicyV1.has_flares`](../modern/game/extensions/observation_policy.h#L132) | `int32_t (__cdecl *has_flares)(void)` | —
表成员 | [`YR_ObservationPolicyV1.extra`](../modern/game/extensions/observation_policy.h#L133) | `const YR_ExtraListV1* (__cdecl *extra)(const char* type,int32_t slot,int32_t numbered,int32_t elite)` | —
表成员 | [`YR_ObservationPolicyV1.charge`](../modern/game/extensions/observation_policy.h#L135) | `int32_t (__cdecl *charge)(const char* id,const YR_ChargeStepV1*,YR_ChargeStateV1*)` | —
表成员 | [`YR_ObservationPolicyV1.charge_model`](../modern/game/extensions/observation_policy.h#L136) | `const char* (__cdecl *charge_model)(const char* id,int32_t model)` | —
表成员 | [`YR_ObservationPolicyV1.share_window`](../modern/game/extensions/observation_policy.h#L138) | `int32_t (__cdecl *share_window)(void)` | —
表成员 | [`YR_ObservationPolicyV1.share`](../modern/game/extensions/observation_policy.h#L139) | `int32_t (__cdecl *share)(const YR_SharedRecipientV1*,uint32_t count,double pool,double* progress)` | —
表成员 | [`YR_ObservationPolicyV1.burst`](../modern/game/extensions/observation_policy.h#L142) | `int32_t (__cdecl *burst)(const char* effect,const char* weapon,int32_t* mode)` | —
表成员 · 可选 | [`YR_ObservationPolicyV1.filter`](../modern/game/extensions/observation_policy.h#L146) | `int32_t (__cdecl *filter)(const char* effect,const char* weapon,const char* target_type, double shooter_hp,double target_hp,int32_t family_and_house)` | —
结构 | [`YR_MountCycleV1`](../modern/game/extensions/observation_policy.h#L151) | `uint32_t struct_size; int32_t shooter_id, slot, frame, fired, delay, check_rof; int64_t ready; const char *effect, *weapon` | —
结构 | [`YR_ObservationCycleV1`](../modern/game/extensions/observation_policy.h#L157) | `YR_ObservationPolicyV1 base` | —
表成员 | [`YR_ObservationCycleV1.mount_cycle`](../modern/game/extensions/observation_policy.h#L159) | `int32_t (__cdecl *mount_cycle)(const YR_MountCycleV1*,int64_t* next_ready)` | —
结构 | [`YR_ObservationPlansV1`](../modern/game/extensions/observation_policy.h#L165) | `YR_ObservationCycleV1 base` | —
表成员 | [`YR_ObservationPlansV1.attach`](../modern/game/extensions/observation_policy.h#L169) | `int32_t (__cdecl *attach)(const char* effect,const char* recipient,int32_t source, int32_t active_layers,int32_t limit,int32_t duration)` | —
表成员 | [`YR_ObservationPlansV1.priority`](../modern/game/extensions/observation_policy.h#L172) | `uint32_t (__cdecl *priority)(const char* effect,uint32_t index)` | —
表成员 | [`YR_ObservationPlansV1.mount_rank`](../modern/game/extensions/observation_policy.h#L174) | `int32_t (__cdecl *mount_rank)(const char* effect,int32_t elite,int32_t aboard,uint32_t layer)` | —
表成员 | [`YR_ObservationPlansV1.below`](../modern/game/extensions/observation_policy.h#L176) | `int32_t (__cdecl *below)(const YR_LowHealthV1*,int32_t health,int32_t maximum,uint32_t status)` | —
表成员 | [`YR_ObservationPlansV1.training`](../modern/game/extensions/observation_policy.h#L179) | `int32_t (__cdecl *training)(const char*,int32_t layers,double progress,double* grant,int32_t* period)` | —
表成员 | [`YR_ObservationPlansV1.replace`](../modern/game/extensions/observation_policy.h#L181) | `int32_t (__cdecl *replace)(const char* effect,int32_t slot,int32_t elite,int32_t current_weapon, int32_t offered_weapon,int64_t current_start,int64_t start,uint64_t current_order,uint64_t order)` | —
表成员 | [`YR_ObservationPlansV1.evasion`](../modern/game/extensions/observation_policy.h#L184) | `int32_t (__cdecl *evasion)(const char*,int32_t remaining,int32_t health,double* chance,int32_t* cooldown)` | —
表成员 | [`YR_ObservationPlansV1.lift`](../modern/game/extensions/observation_policy.h#L187) | `int32_t (__cdecl *lift)(const char* warhead,uint32_t age,int32_t base_height,int32_t from_height, uint32_t since_pulse,int32_t* height,uint32_t* phase,int32_t* pulse)` | —
结构 | [`YR_ObservationStepV1`](../modern/game/extensions/observation_policy.h#L195) | `YR_ObservationPlansV1 base` | [D204](../modern/YRPP-X64-SDK.md?plain=1#L392)
表成员 | [`YR_ObservationStepV1.lift_step`](../modern/game/extensions/observation_policy.h#L197) | `int32_t (__cdecl *lift_step)(const char* warhead,uint32_t age,int32_t base_height, int32_t from_height,uint32_t since_pulse,uint32_t previous_phase,int32_t done, int32_t* height,uint32_t* phase,int32_t* pulse)` | —
结构 | [`YR_ObservationGrowthV1`](../modern/game/extensions/observation_policy.h#L203) | `YR_ObservationStepV1 base; uint32_t source_order` | —
表成员 | [`YR_ObservationGrowthV1.type_modifiers`](../modern/game/extensions/observation_policy.h#L205) | `void (__cdecl *type_modifiers)(const YR_GrowthInputV1*,YR_ObservationXPV1*)` | —
表成员 | [`YR_ObservationGrowthV1.advance_total`](../modern/game/extensions/observation_policy.h#L206) | `double (__cdecl *advance_total)(const YR_GrowthInputV1*,const YR_ObservationXPV1*,int32_t layers)` | —
表成员 | [`YR_ObservationGrowthV1.share_total`](../modern/game/extensions/observation_policy.h#L207) | `int32_t (__cdecl *share_total)(const YR_SharedRecipientV1*,uint32_t,double,double*)` | —

### pause_info · [pause_info.h](../modern/game/extensions/pause_info.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_PauseInfoV1`](../modern/game/extensions/pause_info.h#L10) | `uint32_t struct_size; wchar_t title[64]; wchar_t about[24]; wchar_t message[320]; wchar_t back[24]` | —

### 弹体、超武、世界、美术与 AI 规则 · [phase3_rules_api.h](../modern/game/extensions/phase3_rules_api.h)

引用本头文件的章节　[D009](../modern/COMMON-API.md?plain=1#L13) [D066](../modern/EXTENSION-WORK.md?plain=1#L407) [D075](../modern/PHOBOS-EXTENSION.md?plain=1#L202) [D158](../modern/YRPP-X64-GAPS.md?plain=1#L11) [D165](../modern/YRPP-X64-PHASE1.md?plain=1#L40)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_RuleSourceV1`](../modern/game/extensions/phase3_rules_api.h#L15) | `uint32_t struct_size; const YR_SidebarConfigV2* config; const char* section; const char* art_section` | —
辅助回调 | [`YR_RuleSourceV1.has`](../modern/game/extensions/phase3_rules_api.h#L18) | `int32_t (__cdecl *has)(void*, uint32_t, const char*, const char*)` | —
枚举 | [`YR_TRAJECTORY_KIND`](../modern/game/extensions/phase3_rules_api.h#L30) | `enum { YR_TRAJECTORY_KIND = 1u << 0, YR_TRAJECTORY_GRAVITY = 1u << 1, YR_TRAJECTORY_ELEVATION_INACCURACY = 1u << 2, YR_TRAJECTORY_AFFECT_GROUND = 1u << 3, YR_TRAJECTORY_PASS_THROUGH = 1u << 4, YR_TRAJECTORY_BOMBARD_HEIGHT = 1u << 5, YR_TRAJECTORY_IGNORE_WATER = 1u << 6, YR_TRAJECTORY_SOURCE_COORD = 1u << 7, YR_TRAJECTORY_FIRE_MODE = 1u << 8, YR_TRAJECTORY_TRACE_MODE = 1u << 9, YR_TRAJECTORY_SUBJECT_TO_LAND = 1u << 10, YR_TRAJECTORY_SCALE_SCATTER = 1u << 11, YR_TRAJECTORY_SCATTER_MIN = 1u << 12, YR_TRAJECTORY_SCATTER_MAX = 1u << 13, YR_TRAJECTORY_CLUSTER_MIN = 1u << 14, YR_TRAJECTORY_CLUSTER_MAX = 1u << 15, YR_TRAJECTORY_Z_ADJUST = 1u << 16, }` | —
结构 | [`YR_TrajectoryDataV1`](../modern/game/extensions/phase3_rules_api.h#L49) | `uint32_t present; char kind[96]; double gravity; int32_t elevation_inaccuracy; int32_t affect_ground; int32_t pass_through; double bombard_height; int32_t ignore_water; char source_coord[512]; char fire_mode[96]; char trace_mode[96]; int32_t subject_to_land; int32_t scale_scatter; double scatter_min; double scatter_max; double cluster_min; double cluster_max; int32_t z_adjust` | —
枚举 | [`YR_PAYLOAD_LIFETIME`](../modern/game/extensions/phase3_rules_api.h#L70) | `enum { YR_PAYLOAD_LIFETIME = 1u << 0, YR_PAYLOAD_PASS_DETONATE = 1u << 1, YR_PAYLOAD_WARHEAD = 1u << 2, YR_PAYLOAD_DAMAGE = 1u << 3, YR_PAYLOAD_INTERVAL = 1u << 4, YR_PAYLOAD_INITIAL_DELAY = 1u << 5, YR_PAYLOAD_LOCAL = 1u << 6, YR_PAYLOAD_DISPERSE_COORD = 1u << 7, YR_PAYLOAD_WEAPONS = 1u << 8, YR_PAYLOAD_BURSTS = 1u << 9, YR_PAYLOAD_DELAYS = 1u << 10, YR_PAYLOAD_RETARGET_INTERVAL = 1u << 11, YR_PAYLOAD_RETARGET_RADIUS = 1u << 12, YR_PAYLOAD_RETARGET_HOUSES = 1u << 13, YR_PAYLOAD_AA_ONLY = 1u << 14, }` | —
结构 | [`YR_ProjectilePayloadDataV1`](../modern/game/extensions/phase3_rules_api.h#L87) | `uint32_t present; int32_t lifetime; int32_t pass_detonate; char warhead[96]; int32_t damage; int32_t interval; int32_t initial_delay; int32_t local; int32_t disperse_coord; char weapons[512]; char bursts[512]; char delays[512]; int32_t retarget_interval; double retarget_radius; char retarget_houses[512]` | —
结构 | [`YR_ProjectileTravelV1`](../modern/game/extensions/phase3_rules_api.h#L106) | `YR_ProjectilePayloadDataV1 base; uint32_t travel_bytes; int32_t capacity, impacts, radius, damage; int32_t direct, medial, allies, flight, sphere, vehicles, buildings; double attenuation, edge; char warhead[96]` | —
枚举 | [`YR_DELIVERY_USE_WEEDS`](../modern/game/extensions/phase3_rules_api.h#L115) | `enum { YR_DELIVERY_USE_WEEDS = 1u << 0, YR_DELIVERY_AMOUNT = 1u << 1, YR_DELIVERY_STORAGE_TIMER = 1u << 2, YR_DELIVERY_READINESS = 1u << 3, YR_DELIVERY_TYPES = 1u << 4, YR_DELIVERY_IDS = 1u << 5, YR_DELIVERY_NEXT = 1u << 6, YR_DELIVERY_REAL_LAUNCH = 1u << 7, YR_DELIVERY_IGNORE_INHIBITORS = 1u << 8, YR_DELIVERY_IGNORE_DESIGNATORS = 1u << 9, YR_DELIVERY_MIN_RANGE = 1u << 10, YR_DELIVERY_MAX_RANGE = 1u << 11, YR_DELIVERY_DESIGNATORS = 1u << 12, YR_DELIVERY_INHIBITORS = 1u << 13, }` | —
结构 | [`YR_SuperDeliveryDataV1`](../modern/game/extensions/phase3_rules_api.h#L131) | `uint32_t present; int32_t use_weeds; int32_t amount; int32_t storage_timer; double readiness; char types[512]; char ids[512]; char next[512]; int32_t real_launch; int32_t ignore_inhibitors; int32_t ignore_designators; double min_range; double max_range; char designators[512]; char inhibitors[512]` | —
枚举 | [`YR_SCENARIO_KEEP_BUILDINGS`](../modern/game/extensions/phase3_rules_api.h#L149) | `enum { YR_SCENARIO_KEEP_BUILDINGS = 1u << 0, YR_SCENARIO_FIRE_SALE = 1u << 1, YR_SCENARIO_DESTROY_ORE = 1u << 2, YR_SCENARIO_IGNORE_TARGET = 1u << 3, YR_SCENARIO_INSTANT_INVISIBLE = 1u << 4, YR_SCENARIO_VEIN_WARHEAD = 1u << 5, YR_SCENARIO_BATTLE_ADVANTAGE = 1u << 6, YR_SCENARIO_SHRAPNEL_GROUND = 1u << 7, YR_SCENARIO_KEEP_DEFENSES = 1u << 8, YR_SCENARIO_KEEP_INFANTRY = 1u << 9, YR_SCENARIO_KEEP_UNITS = 1u << 10, YR_SCENARIO_KEEP_AIRCRAFT = 1u << 11, YR_SCENARIO_FIRE_SALE_DELAY = 1u << 12, YR_SCENARIO_GATHER_MCV = 1u << 13, }` | —
结构 | [`YR_ScenarioRulesDataV1`](../modern/game/extensions/phase3_rules_api.h#L165) | `uint32_t present; int32_t keep_buildings; int32_t fire_sale; int32_t destroy_ore; int32_t ignore_target; int32_t instant_invisible; char vein_warhead[96]; int32_t battle_advantage; int32_t shrapnel_ground; int32_t keep_defenses,keep_infantry,keep_units,keep_aircraft; int32_t fire_sale_delay,gather_mcv` | [D162](../modern/YRPP-X64-MODULES.md?plain=1#L75)
枚举 | [`YR_TERRAIN_ANIMATION_LENGTH`](../modern/game/extensions/phase3_rules_api.h#L181) | `enum { YR_TERRAIN_ANIMATION_LENGTH = 1u << 0, YR_TERRAIN_RESOURCE_TYPE = 1u << 1, YR_TERRAIN_RESOURCE_RANGE = 1u << 2, YR_TERRAIN_DESTROY_ANIM = 1u << 3, YR_TERRAIN_DESTROY_SOUND = 1u << 4, YR_TERRAIN_RADAR = 1u << 5, YR_TERRAIN_PALETTE = 1u << 6, YR_TERRAIN_PALETTE_REMAP = 1u << 7, }` | —
结构 | [`YR_TerrainRulesDataV1`](../modern/game/extensions/phase3_rules_api.h#L191) | `uint32_t present; int32_t animation_length; int32_t resource_type; int32_t resource_range; char destroy_anim[512]; char destroy_sound[96]; int32_t radar[3]; char palette[96]; int32_t palette_remap` | —
枚举 | [`YR_OVERLAY_Z_ADJUST`](../modern/game/extensions/phase3_rules_api.h#L203) | `enum { YR_OVERLAY_Z_ADJUST = 1u << 0, YR_OVERLAY_PALETTE = 1u << 1, YR_OVERLAY_PALETTE_REMAP = 1u << 2, YR_OVERLAY_IGNORE_MOUSE = 1u << 3, }` | —
结构 | [`YR_OverlayRulesDataV1`](../modern/game/extensions/phase3_rules_api.h#L209) | `uint32_t present; int32_t z_adjust; char palette[96]; int32_t palette_remap; int32_t ignore_mouse` | —
枚举 | [`YR_BASE_RULES_PLANNER`](../modern/game/extensions/phase3_rules_api.h#L217) | `enum { YR_BASE_RULES_PLANNER = 1u << 0, YR_BASE_RULES_EXPAND = 1u << 1, YR_BASE_RULES_EXPANSION_BUDGET = 1u << 2, YR_BASE_RULES_PLACEMENT_TIMEOUT = 1u << 3, YR_BASE_RULES_RETRY_DELAY = 1u << 4, YR_BASE_RULES_REACTIVE_DEFENSE = 1u << 5, YR_BASE_RULES_AUTO_DEPLOY = 1u << 6, YR_BASE_RULES_REBUILD = 1u << 7, YR_BASE_RULES_ENHANCERS = 1u << 8, YR_BASE_RULES_ADJACENT_MAX = 1u << 9, YR_BASE_RULES_DOCK_GATE = 1u << 10, }` | —
结构 | [`YR_BaseRulesDataV1`](../modern/game/extensions/phase3_rules_api.h#L230) | `uint32_t present; int32_t planner; int32_t expand; int32_t expansion_budget; int32_t placement_timeout; int32_t retry_delay; int32_t reactive_defense; int32_t auto_deploy; int32_t rebuild; int32_t enhancers; int32_t adjacent_max; int32_t dock_gate` | —
枚举 | [`YR_BASE_RULES_SELL_HEALTH`](../modern/game/extensions/phase3_rules_api.h#L245) | `enum { YR_BASE_RULES_SELL_HEALTH=1u<<11, YR_BASE_RULES_ASSISTED=1u<<12, YR_BASE_RULES_SPAWN_BIAS=1u<<13, YR_BASE_RULES_FORBID_YARD=1u<<14, YR_BASE_RULES_NODE_WALLS=1u<<15, YR_BASE_RULES_CLEAN_WALL=1u<<16 }` | —
结构 | [`YR_BaseSiegeRulesV1`](../modern/game/extensions/phase3_rules_api.h#L248) | `YR_BaseRulesDataV1 base; int32_t assisted, sell_health_percent; int32_t spawn_bias,forbid_yard,node_walls,clean_wall` | [D055](../modern/EXTENSION-WORK.md?plain=1#L217)
枚举 | [`YR_TASK_BUDGET_ARBITRATION`](../modern/game/extensions/phase3_rules_api.h#L254) | `enum { YR_TASK_BUDGET_ARBITRATION = 1u << 0, YR_TASK_BUDGET_DIAGNOSTICS = 1u << 1, YR_TASK_BUDGET_INTERVAL = 1u << 2, YR_TASK_BUDGET_CANDIDATES = 1u << 3, YR_TASK_BUDGET_SUBMIT = 1u << 4, YR_TASK_BUDGET_FACTORIES = 1u << 5, YR_TASK_BUDGET_RESERVE = 1u << 6, YR_TASK_BUDGET_AGE_STEP = 1u << 7, YR_TASK_BUDGET_AGE_LIMIT = 1u << 8, }` | —
结构 | [`YR_TaskBudgetDataV1`](../modern/game/extensions/phase3_rules_api.h#L265) | `uint32_t present; int32_t arbitration; int32_t diagnostics; int32_t interval; int32_t candidates; int32_t submit; int32_t factories; int32_t reserve; int32_t age_step; int32_t age_limit` | —
枚举 | [`YR_SUPPORT_RULES_SUPPORT`](../modern/game/extensions/phase3_rules_api.h#L278) | `enum { YR_SUPPORT_RULES_SUPPORT = 1u << 0, YR_SUPPORT_RULES_RETARGET = 1u << 1, YR_SUPPORT_RULES_CAPTURE_RAIDS = 1u << 2, YR_SUPPORT_RULES_MAP_ADAPTATION = 1u << 3, YR_SUPPORT_RULES_GARRISON = 1u << 4, YR_SUPPORT_RULES_INTERVAL = 1u << 5, YR_SUPPORT_RULES_SCAN_BUDGET = 1u << 6, YR_SUPPORT_RULES_PAIR_BUDGET = 1u << 7, YR_SUPPORT_RULES_ORDER_BUDGET = 1u << 8, YR_SUPPORT_RULES_RADIUS = 1u << 9, YR_SUPPORT_RULES_CHASE_RADIUS = 1u << 10, YR_SUPPORT_RULES_QUIET_FRAMES = 1u << 11, YR_SUPPORT_RULES_MAX_DURATION = 1u << 12, YR_SUPPORT_RULES_RESPONDERS = 1u << 13, }` | —
结构 | [`YR_SupportRulesDataV1`](../modern/game/extensions/phase3_rules_api.h#L294) | `uint32_t present; int32_t support; int32_t retarget; int32_t capture_raids; int32_t map_adaptation; int32_t garrison; int32_t interval; int32_t scan_budget; int32_t pair_budget; int32_t order_budget; int32_t radius; int32_t chase_radius; int32_t quiet_frames; int32_t max_duration; int32_t responders` | —
枚举 | [`YR_TYPE_ART_YELLOW`](../modern/game/extensions/phase3_rules_api.h#L312) | `enum { YR_TYPE_ART_YELLOW = 1u << 0, YR_TYPE_ART_RED = 1u << 1, YR_TYPE_ART_INSIGNIA_FRAMES = 1u << 2, YR_TYPE_ART_VOXEL_SCALE = 1u << 3, YR_TYPE_ART_SHP_SCALE = 1u << 4, YR_TYPE_ART_SHADOW_INDICES = 1u << 5, }` | —
结构 | [`YR_TechnoArtDataV1`](../modern/game/extensions/phase3_rules_api.h#L320) | `uint32_t present; char yellow[96]; char red[96]; char insignia_frames[512]; double voxel_scale; double shp_scale; char shadow_indices[512]` | —
枚举 | [`YR_ANIMATION_X_OFFSET`](../modern/game/extensions/phase3_rules_api.h#L330) | `enum { YR_ANIMATION_X_OFFSET = 1u << 0, YR_ANIMATION_OBJECT_LAYER = 1u << 1, YR_ANIMATION_EXPLODE_WATER = 1u << 2, YR_ANIMATION_DAMAGE_DELAY = 1u << 3, YR_ANIMATION_VISIBLE_TO = 1u << 4, YR_ANIMATION_OBSERVER = 1u << 5, }` | —
结构 | [`YR_AnimationRulesDataV1`](../modern/game/extensions/phase3_rules_api.h#L338) | `uint32_t present; int32_t x_offset; int32_t object_layer; int32_t explode_water; int32_t damage_delay; char visible_to[512]; int32_t observer` | —
枚举 | [`YR_PARTICLE_ADJUST_ROTATION`](../modern/game/extensions/phase3_rules_api.h#L348) | `enum { YR_PARTICLE_ADJUST_ROTATION = 1u << 0, YR_PARTICLE_DRIFT_SPEED = 1u << 1, YR_PARTICLE_TRAILS = 1u << 2, }` | —
结构 | [`YR_ParticleRulesDataV1`](../modern/game/extensions/phase3_rules_api.h#L353) | `uint32_t present; int32_t adjust_rotation; int32_t drift_speed; char trails[512]` | —
枚举 | [`YR_BEAM_RADIUS`](../modern/game/extensions/phase3_rules_api.h#L360) | `enum { YR_BEAM_RADIUS = 1u << 0, YR_BEAM_RESET_SEQUENCE = 1u << 1, YR_BEAM_ARCS = 1u << 2, YR_BEAM_BOLT_Z = 1u << 3, YR_BEAM_LASER_Z = 1u << 4, YR_BEAM_SINGLE_COLOR = 1u << 5, YR_BEAM_LASER_UPDATE = 1u << 6, YR_BEAM_STOP_CONVERT = 1u << 7, YR_BEAM_ANIM_UPDATE = 1u << 8, YR_BEAM_UNCLAMP_BOLT = 1u << 9, }` | —
结构 | [`YR_BeamRulesDataV1`](../modern/game/extensions/phase3_rules_api.h#L374) | `uint32_t present; double radius; int32_t reset_sequence; int32_t arcs; int32_t bolt_z; int32_t laser_z; int32_t single_color; char laser_update[96]; int32_t stop_convert` | —
枚举 | [`YR_AUDIO_PICKUP`](../modern/game/extensions/phase3_rules_api.h#L386) | `enum { YR_AUDIO_PICKUP = 1u << 0, YR_AUDIO_DISABLE_DAMAGE = 1u << 1, YR_AUDIO_GRINDER = 1u << 2, YR_AUDIO_SOLD = 1u << 3, YR_AUDIO_COMBAT_ALERT = 1u << 4, }` | —
结构 | [`YR_AudioRulesDataV1`](../modern/game/extensions/phase3_rules_api.h#L393) | `uint32_t present; char pickup[96]; int32_t disable_damage; char grinder[96]; char sold[96]; int32_t combat_alert` | —
枚举 | [`YR_SCENE_LIGHT_FIX`](../modern/game/extensions/phase3_rules_api.h#L402) | `enum { YR_SCENE_LIGHT_FIX = 1u << 0, YR_SCENE_SPARKLE_DELAY = 1u << 1, YR_SCENE_GLOBAL_VOICE = 1u << 2, YR_SCENE_TURRET_SHADOW = 1u << 3, YR_SCENE_COLOR_RGB8 = 1u << 4, YR_SCENE_PARTICLE_FLASH = 1u << 5, YR_SCENE_RAIN = 1u << 6, YR_SCENE_SNOW = 1u << 7, YR_SCENE_FIRE = 1u << 8, YR_SCENE_THUNDER = 1u << 9, YR_SCENE_CLOUD_MODE = 1u << 10, YR_SCENE_RAIN_SOUND = 1u << 11, YR_SCENE_SNOW_SOUND = 1u << 12, YR_SCENE_GAME_TIME = 1u << 13, YR_SCENE_WEATHER_CONFIG = 1u << 14, YR_SCENE_WEATHER_DETAIL = 1u << 15, }` | —
结构 | [`YR_SceneRulesDataV1`](../modern/game/extensions/phase3_rules_api.h#L420) | `uint32_t present; int32_t light_fix; int32_t sparkle_delay; int32_t global_voice; int32_t turret_shadow; int32_t color_rgb8; int32_t particle_flash; int32_t rain; int32_t snow; int32_t fire; int32_t thunder; int32_t cloud_mode; char rain_sound[96]; char snow_sound[96]; int32_t game_time,game_time_opacity; int32_t rain_volume,snow_volume,rain_sound_enable,snow_sound_enable; int32_t cloud_opacity,thunder_flash,thunder_bolt,thunder_volume,thunder_min,thunder_max; uint32_t rain_color,snow_color,thunder_color; char thunder_sound[512]; YR_WeatherDetailV1 weather` | —
结构 | [`YR_ProjectileRulesV1`](../modern/game/extensions/phase3_rules_api.h#L444) | `uint32_t struct_size, semantics` | —
表成员 | [`YR_ProjectileRulesV1.trajectory`](../modern/game/extensions/phase3_rules_api.h#L446) | `int32_t (__cdecl *trajectory)(const YR_RuleSourceV1*, YR_TrajectoryDataV1*, uint32_t)` | —
表成员 | [`YR_ProjectileRulesV1.payload`](../modern/game/extensions/phase3_rules_api.h#L447) | `int32_t (__cdecl *payload)(const YR_RuleSourceV1*, YR_ProjectilePayloadDataV1*, uint32_t)` | —
枚举 | [`YR_LIMBO_KILL_MAX_GROUPS`](../modern/game/extensions/phase3_rules_api.h#L451) | `enum { YR_LIMBO_KILL_MAX_GROUPS = 512 }` | —
结构 | [`YR_LimboKillDataV1`](../modern/game/extensions/phase3_rules_api.h#L454) | `uint32_t present, affects_house, count; int32_t groups[YR_LIMBO_KILL_MAX_GROUPS], amounts[YR_LIMBO_KILL_MAX_GROUPS]` | —
结构 | [`YR_SuperRulesV1`](../modern/game/extensions/phase3_rules_api.h#L458) | `uint32_t struct_size, semantics` | [D009](../modern/COMMON-API.md?plain=1#L13)
表成员 | [`YR_SuperRulesV1.delivery`](../modern/game/extensions/phase3_rules_api.h#L460) | `int32_t (__cdecl *delivery)(const YR_RuleSourceV1*, YR_SuperDeliveryDataV1*, uint32_t)` | —
表成员 | [`YR_SuperRulesV1.limbo_kill`](../modern/game/extensions/phase3_rules_api.h#L461) | `int32_t (__cdecl *limbo_kill)(const YR_RuleSourceV1*, YR_LimboKillDataV1*, uint32_t)` | [D051](../modern/EXTENSION-WORK.md?plain=1#L180)
表成员 · 可选 | [`YR_SuperRulesV1.accepts`](../modern/game/extensions/phase3_rules_api.h#L463) | `int32_t (__cdecl *accepts)(uint32_t mask,int32_t same,int32_t allied,int32_t neutral)` | —
表成员 | [`YR_SuperRulesV1.keep_empty`](../modern/game/extensions/phase3_rules_api.h#L464) | `int32_t (__cdecl *keep_empty)(const char* key)` | —
结构 | [`YR_WorldRulesV1`](../modern/game/extensions/phase3_rules_api.h#L468) | `uint32_t struct_size, semantics` | —
表成员 | [`YR_WorldRulesV1.scenario`](../modern/game/extensions/phase3_rules_api.h#L470) | `int32_t (__cdecl *scenario)(const YR_RuleSourceV1*, YR_ScenarioRulesDataV1*, uint32_t)` | —
表成员 | [`YR_WorldRulesV1.terrain`](../modern/game/extensions/phase3_rules_api.h#L471) | `int32_t (__cdecl *terrain)(const YR_RuleSourceV1*, YR_TerrainRulesDataV1*, uint32_t)` | —
表成员 | [`YR_WorldRulesV1.overlay`](../modern/game/extensions/phase3_rules_api.h#L472) | `int32_t (__cdecl *overlay)(const YR_RuleSourceV1*, YR_OverlayRulesDataV1*, uint32_t)` | —
结构 | [`YR_AIPlanningV1`](../modern/game/extensions/phase3_rules_api.h#L476) | `uint32_t struct_size, semantics` | [D183](../modern/YRPP-X64-SDK.md?plain=1#L158)
表成员 | [`YR_AIPlanningV1.base_rules`](../modern/game/extensions/phase3_rules_api.h#L478) | `int32_t (__cdecl *base_rules)(const YR_RuleSourceV1*, YR_BaseRulesDataV1*, uint32_t)` | —
表成员 | [`YR_AIPlanningV1.task_budget`](../modern/game/extensions/phase3_rules_api.h#L479) | `int32_t (__cdecl *task_budget)(const YR_RuleSourceV1*, YR_TaskBudgetDataV1*, uint32_t)` | —
表成员 | [`YR_AIPlanningV1.support_rules`](../modern/game/extensions/phase3_rules_api.h#L480) | `int32_t (__cdecl *support_rules)(const YR_RuleSourceV1*, YR_SupportRulesDataV1*, uint32_t)` | —
结构 | [`YR_PlotSpanV1`](../modern/game/extensions/phase3_rules_api.h#L485) | `int32_t y,x,end` | —
结构 | [`YR_PlotV1`](../modern/game/extensions/phase3_rules_api.h#L488) | `int32_t x,y,width,height,bib; uint32_t count; const YR_PlotSpanV1* spans` | —
结构 | [`YR_AIPlacementV1`](../modern/game/extensions/phase3_rules_api.h#L493) | `YR_AIPlanningV1 base` | [D183](../modern/YRPP-X64-SDK.md?plain=1#L158)
表成员 | [`YR_AIPlacementV1.overlap`](../modern/game/extensions/phase3_rules_api.h#L499) | `int32_t (__cdecl *overlap)(const YR_PlotV1* candidate, const YR_PlotV1* reserved, int32_t gap)` | [D192](../modern/YRPP-X64-SDK.md?plain=1#L223)
结构 | [`YR_ArtRulesV1`](../modern/game/extensions/phase3_rules_api.h#L503) | `uint32_t struct_size, semantics` | —
表成员 | [`YR_ArtRulesV1.type_art`](../modern/game/extensions/phase3_rules_api.h#L505) | `int32_t (__cdecl *type_art)(const YR_RuleSourceV1*, YR_TechnoArtDataV1*, uint32_t)` | —
表成员 | [`YR_ArtRulesV1.animation`](../modern/game/extensions/phase3_rules_api.h#L506) | `int32_t (__cdecl *animation)(const YR_RuleSourceV1*, YR_AnimationRulesDataV1*, uint32_t)` | —
表成员 | [`YR_ArtRulesV1.particle`](../modern/game/extensions/phase3_rules_api.h#L507) | `int32_t (__cdecl *particle)(const YR_RuleSourceV1*, YR_ParticleRulesDataV1*, uint32_t)` | —
表成员 | [`YR_ArtRulesV1.beam`](../modern/game/extensions/phase3_rules_api.h#L508) | `int32_t (__cdecl *beam)(const YR_RuleSourceV1*, YR_BeamRulesDataV1*, uint32_t)` | —
表成员 | [`YR_ArtRulesV1.audio`](../modern/game/extensions/phase3_rules_api.h#L509) | `int32_t (__cdecl *audio)(const YR_RuleSourceV1*, YR_AudioRulesDataV1*, uint32_t)` | —
表成员 | [`YR_ArtRulesV1.scene`](../modern/game/extensions/phase3_rules_api.h#L510) | `int32_t (__cdecl *scene)(const YR_RuleSourceV1*, YR_SceneRulesDataV1*, uint32_t)` | —

### phobos_rule_views · [phobos_rule_views.h](../modern/game/extensions/phobos_rule_views.h)

引用本头文件的章节　[D067](../modern/EXTENSION-WORK.md?plain=1#L422) [D068](../modern/EXTENSION-WORK.md?plain=1#L429) [D075](../modern/PHOBOS-EXTENSION.md?plain=1#L202) [D151](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2311)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`PH_TriggerRulesV1`](../modern/game/extensions/phobos_rule_views.h#L21) | `uint32_t present; uint32_t ai_scheduler; char group[128]; int32_t priority; int32_t max_preparing; int32_t prepare_timeout` | —
结构 | [`PH_BindDefenseV1`](../modern/game/extensions/phobos_rule_views.h#L31) | `uint32_t present; double condition_yellow; double condition_red; char armor[128]; uint32_t inherit_armor_from_techno; uint32_t powered; char inherit_from[128]` | —
结构 | [`PH_CombatRulesV1`](../modern/game/extensions/phobos_rule_views.h#L42) | `uint32_t present; uint32_t psychic_detectable; uint32_t aggressive_stance; double extra_threat_is_threat; uint32_t engineer_can_auto_fire` | —
结构 | [`PH_LifeRulesV1`](../modern/game/extensions/phobos_rule_views.h#L51) | `uint32_t present; uint32_t iron_curtain_kept_on_deploy; int32_t ammo_auto_convert_minimum_amount; uint32_t cloak_kick_out_parasite; uint32_t auto_death_allow_limboed; uint32_t mind_control_ignore_size; uint32_t convert_reset_mind_control` | —
结构 | [`PH_MovementRulesV1`](../modern/game/extensions/phobos_rule_views.h#L62) | `uint32_t present; double damaged_speed; uint32_t approach_target_pursuit_target; int32_t subterranean_height; uint32_t keep_target_on_move; uint32_t attack_move_follow; uint32_t firing_by_pass_moving_check; uint32_t keep_warping` | —
结构 | [`PH_TransportRulesV1`](../modern/game/extensions/phobos_rule_views.h#L74) | `uint32_t present; uint32_t parasite_allow_water_exit; uint32_t passengers_sync_owner; uint32_t open_topped_ignore_rangefinding; uint32_t no_queue_up_to_enter; uint32_t amphibious_enter; uint32_t no_queue_up_to_unload` | —
结构 | [`PH_MountRulesV1`](../modern/game/extensions/phobos_rule_views.h#L85) | `uint32_t present; int32_t rate_down_delay; uint32_t force_weapon_in_range_techno_only; uint32_t can_manual_reload; uint32_t recount_burst; uint32_t ammo_shared` | —
结构 | [`PH_SpawnRulesV1`](../modern/game/extensions/phobos_rule_views.h#L95) | `uint32_t present; uint32_t spawner_attack_immediately; char spawns_queue[128]; int32_t initial_spawns_number; uint32_t promote_include_spawns; uint32_t missile_spawn_use_other_flhs` | —
结构 | [`PH_FacilityRulesV1`](../modern/game/extensions/phobos_rule_views.h#L105) | `uint32_t present; double power_plant_damage_factor; uint32_t grinding_allow_allies; uint32_t grinding_allow_owner; double units_repair_rate; int32_t units_repair_step; double units_repair_percent; uint32_t units_use_repair_cost; uint32_t reserved_v1; int32_t engineer_capture_delay; uint32_t engineer_ignore_neutral; char engineer_progress_offset[128]` | —
结构 | [`PH_FacilityOptionsV1`](../modern/game/extensions/phobos_rule_views.h#L122) | `PH_FacilityRulesV1 base; uint32_t fields; char guard[64]; int32_t bunker_delay; uint32_t bunker_any; double occupy_damage; double occupy_rof; double bunker_damage; double bunker_rof; double extra_damage; double extra_rof; char walls_up[96]; char walls_down[96]; char sell[96]; int32_t online; int32_t charge; uint32_t satellite; uint32_t drown; int32_t power; int32_t ai_power; uint32_t ai_enhancers; int32_t radar_jam; char gain[32]` | —
结构 | [`PH_FactoryRulesV1`](../modern/game/extensions/phobos_rule_views.h#L149) | `uint32_t present; char barracks_exit_cell[128]; uint32_t exclude_from_multiple_factory_bonus; int32_t factory_plant_max_count` | —
结构 | [`PH_BuildingOptionsV1`](../modern/game/extensions/phobos_rule_views.h#L158) | `PH_FactoryRulesV1 base; uint32_t fields; uint32_t vehicle; int32_t face; uint32_t random; int32_t sell; uint32_t hide_alpha; int32_t fire_delay; int32_t idle; int32_t off_idle; int32_t fire; int32_t off_fire; int32_t idle_rate; int32_t fire_rate; uint32_t obstacle; uint32_t rally; char rally_speed[48]; int32_t air_barrier` | —
结构 | [`PH_PlacementRulesV1`](../modern/game/extensions/phobos_rule_views.h#L180) | `uint32_t present; uint32_t can_be_built_on; uint32_t extra_base_normal; uint32_t extra_base_for_ally_building` | —
结构 | [`PH_DeployFormsV1`](../modern/game/extensions/phobos_rule_views.h#L188) | `PH_PlacementRulesV1 base; uint32_t extra; char land[512], water[512]` | —
结构 | [`PH_DeployViewV1`](../modern/game/extensions/phobos_rule_views.h#L198) | `PH_DeployFormsV1 base; uint32_t count_as_main; char direction_shape[128]; char direction_palette[128]` | [D193](../modern/YRPP-X64-SDK.md?plain=1#L227)
结构 | [`PH_DeployPlacementV1`](../modern/game/extensions/phobos_rule_views.h#L205) | `PH_DeployViewV1 base; uint32_t can_build_under_units; uint32_t limbo_build; int32_t limbo_build_id` | [D211](../modern/YRPP-X64-SDK.md?plain=1#L445)
结构 | [`PH_FireRulesV1`](../modern/game/extensions/phobos_rule_views.h#L213) | `uint32_t present; uint32_t attack_no_threat_buildings; uint32_t cylinder_rangefinding; char area_fire_target[128]; char rof_random_delay[128]; char burst_delays[128]` | —
结构 | [`PH_DamageRulesV1`](../modern/game/extensions/phobos_rule_views.h#L223) | `uint32_t present; uint32_t temporal_apply_versus; uint32_t create_anims_on_zero_damage; uint32_t merge_building_damage; uint32_t affects_underground; uint32_t detonate_on_all_map_objects; uint32_t no_cell_spread; uint32_t affects_harmless` | —
结构 | [`PH_ImpactRulesV1`](../modern/game/extensions/phobos_rule_views.h#L235) | `uint32_t present; uint32_t remove_mind_control_silent; uint32_t remove_mind_control_on_victim; int32_t transact_money; uint32_t remove_parasite; uint32_t remove_disguise; uint32_t building_sell; double voxel_scale_factor` | —
结构 | [`PH_AttachmentRulesV1`](../modern/game/extensions/phobos_rule_views.h#L247) | `uint32_t present; char flh[128]; uint32_t is_on_turret; uint32_t respawn_at_creation; int32_t respawn_delay; uint32_t inherit_commands; uint32_t inherit_commands_stop_command; uint32_t inherit_commands_deploy_command` | —
结构 | [`PH_VisibilityRulesV1`](../modern/game/extensions/phobos_rule_views.h#L259) | `uint32_t present; char radar_jam_houses[128]; char radar_invisible_to_house[128]` | —
结构 | [`PH_RelationRulesV1`](../modern/game/extensions/phobos_rule_views.h#L266) | `uint32_t present; uint32_t building_radio_link_sync_owner` | —
结构 | [`PH_DisplayOptionsV1`](../modern/game/extensions/phobos_rule_views.h#L272) | `uint32_t present; int32_t selection_flash_duration; uint32_t show_designator_range; uint32_t placement_preview; int32_t placement_preview_translucency; uint32_t build_range_fill; uint32_t build_range_disable_yellow; uint32_t build_range_disable_red` | —
结构 | [`PH_InputOptionsV1`](../modern/game/extensions/phobos_rule_views.h#L284) | `uint32_t present; uint32_t scroll_sidebar_strip_in_tactical; uint32_t hold_alt; uint32_t hold_ctrl; uint32_t hold_shift; uint32_t select_captured; uint32_t switch_no_move` | —
结构 | [`PH_InputFiltersV1`](../modern/game/extensions/phobos_rule_views.h#L296) | `PH_InputOptionsV1 base; uint32_t box; uint32_t deploy; uint32_t buildings` | —
结构 | [`PH_EntryStyleV1`](../modern/game/extensions/phobos_rule_views.h#L304) | `uint32_t present; uint32_t unique_techno; uint32_t low_selection_priority` | —
结构 | [`PH_EntryFiltersV1`](../modern/game/extensions/phobos_rule_views.h#L312) | `PH_EntryStyleV1 base; uint32_t low_deploy; uint32_t high_deploy; char forbid[4096]` | —
结构 | [`PH_EntryCameoV1`](../modern/game/extensions/phobos_rule_views.h#L319) | `PH_EntryFiltersV1 filters; uint32_t always_exist,should_count,statistics; char override_types[1024],count_types[1024],count_water_types[1024]` | —
结构 | [`PhobosShieldRulesV1`](../modern/game/extensions/phobos_rule_views.h#L325) | `YR_ShieldPolicyV1 base` | —
表成员 | [`PhobosShieldRulesV1.bind_defense`](../modern/game/extensions/phobos_rule_views.h#L327) | `int32_t (__cdecl *bind_defense)(const YR_SidebarConfigV2*, const char*, PH_BindDefenseV1* out, uint32_t bytes)` | —
枚举 | [`PH_SHIELD_COVER`](../modern/game/extensions/phobos_rule_views.h#L332) | `enum { PH_SHIELD_COVER, PH_SHIELD_PIERCE, PH_SHIELD_BREAK }` | —
结构 | [`PH_ShieldPlansV1`](../modern/game/extensions/phobos_rule_views.h#L333) | `PhobosShieldRulesV1 base` | —
表成员 | [`PH_ShieldPlansV1.warhead`](../modern/game/extensions/phobos_rule_views.h#L335) | `int32_t (__cdecl *warhead)(const YR_SidebarConfigV2*,const char*,int32_t* cookie)` | —
表成员 | [`PH_ShieldPlansV1.impact`](../modern/game/extensions/phobos_rule_views.h#L336) | `int32_t (__cdecl *impact)(int32_t cookie,const char* shield)` | —
结构 | [`PH_ShieldCarrierV1`](../modern/game/extensions/phobos_rule_views.h#L342) | `PH_ShieldPlansV1 base` | [D177](../modern/YRPP-X64-SDK.md?plain=1#L77)
表成员 | [`PH_ShieldCarrierV1.inherit`](../modern/game/extensions/phobos_rule_views.h#L344) | `int32_t (__cdecl *inherit)(const char* shield,const char* carrier,int32_t current)` | —
枚举 | [`PH_SHIELD_PROBE`](../modern/game/extensions/phobos_rule_views.h#L355) | `enum { PH_SHIELD_PROBE=1, PH_SHIELD_DETONATE=2, PH_SHIELD_BROKEN=3 }` | —
结构 | [`PH_ShieldBreakV1`](../modern/game/extensions/phobos_rule_views.h#L356) | `char weapon[128]` | —
结构 | [`PH_ShieldBreakPlansV1`](../modern/game/extensions/phobos_rule_views.h#L362) | `PH_ShieldCarrierV1 base` | [D178](../modern/YRPP-X64-SDK.md?plain=1#L81)
表成员 | [`PH_ShieldBreakPlansV1.fracture`](../modern/game/extensions/phobos_rule_views.h#L364) | `int32_t (__cdecl *fracture)(int32_t stage,const char* warhead,const char* shield, PH_ShieldBreakV1* out,uint32_t bytes)` | —
结构 | [`PH_ShieldArtV1`](../modern/game/extensions/phobos_rule_views.h#L373) | `PH_ShieldBreakPlansV1 base` | [D186](../modern/YRPP-X64-SDK.md?plain=1#L180)
表成员 | [`PH_ShieldArtV1.break_art`](../modern/game/extensions/phobos_rule_views.h#L375) | `int32_t (__cdecl *break_art)(const char* warhead,const char* shield, const char* const** names,uint32_t* count)` | —
结构 | [`PH_ShieldSignedV1`](../modern/game/extensions/phobos_rule_views.h#L381) | `PH_ShieldArtV1 base` | [D181](../modern/YRPP-X64-SDK.md?plain=1#L137)
表成员 | [`PH_ShieldSignedV1.bind_signed`](../modern/game/extensions/phobos_rule_views.h#L383) | `int32_t (__cdecl *bind_signed)(const YR_SidebarConfigV2*,const char* type,YR_ShieldRuleV1*)` | —
结构 | [`PH_ShieldEditV1`](../modern/game/extensions/phobos_rule_views.h#L388) | `const char* const* attach; const char* const* remove; uint32_t attach_count,remove_count; int32_t remove_all,replace_only,replace_nonrespawning,inherit_state,minimum_delay` | —
结构 | [`PH_ShieldIdleV1`](../modern/game/extensions/phobos_rule_views.h#L394) | `char animation[128]; int32_t temporal_action` | —
结构 | [`PH_ShieldRuntimeV1`](../modern/game/extensions/phobos_rule_views.h#L398) | `PH_ShieldSignedV1 base` | [D210](../modern/YRPP-X64-SDK.md?plain=1#L435)
表成员 | [`PH_ShieldRuntimeV1.edit`](../modern/game/extensions/phobos_rule_views.h#L400) | `int32_t (__cdecl *edit)(const YR_SidebarConfigV2*,const char*,PH_ShieldEditV1*)` | —
表成员 | [`PH_ShieldRuntimeV1.named`](../modern/game/extensions/phobos_rule_views.h#L401) | `int32_t (__cdecl *named)(const YR_SidebarConfigV2*,const char*,YR_ShieldRuleV1*)` | —
表成员 | [`PH_ShieldRuntimeV1.idle`](../modern/game/extensions/phobos_rule_views.h#L402) | `int32_t (__cdecl *idle)(const YR_SidebarConfigV2*,const char*,PH_ShieldIdleV1*)` | —
结构 | [`PH_ShieldNamesV1`](../modern/game/extensions/phobos_rule_views.h#L410) | `const char* const* names; uint32_t count` | —
结构 | [`PH_ShieldClockV1`](../modern/game/extensions/phobos_rule_views.h#L414) | `double amount; int32_t rate,restart,delay,duration,reset,has_amount` | —
结构 | [`PH_ShieldFXV1`](../modern/game/extensions/phobos_rule_views.h#L419) | `PH_ShieldNamesV1 hit_anim,break_anim,respawn_anim; char break_weapon[128],respawn_weapon[128]; int32_t skip_hit,flash,flash_size,flash_red,flash_green,flash_blue,flash_black` | —
结构 | [`PH_ShieldVisualV1`](../modern/game/extensions/phobos_rule_views.h#L424) | `double yellow,red; int32_t pips[3],building[3],empty,hide; char background[128],idle[6][128]; int32_t offline_action,temporal_action; int32_t tint[3]; double tint_intensity; int32_t tint_houses; PH_ShieldFXV1 fx` | —
结构 | [`PH_ShieldTypeV1`](../modern/game/extensions/phobos_rule_views.h#L434) | `YR_ShieldRuleV1 rule; double absorb,pass; int32_t minimum,maximum,apply_armor,transfer,convert,immune_crit,immune_berserk,powered; char armor[128],inherit_from[128]; int32_t inherit; PH_ShieldClockV1 heal,respawn; PH_ShieldNamesV1 enabled_by; PH_ShieldVisualV1 visual` | —
结构 | [`PH_ShieldEffectsV1`](../modern/game/extensions/phobos_rule_views.h#L445) | `int32_t cookie,detonate,require_verses,shatter; double absorb,pass,min_multiplier,max_multiplier; int32_t minimum,maximum,has_absorb,has_pass,has_min,has_max; PH_ShieldClockV1 heal,respawn; PH_ShieldFXV1 fx; PH_ShieldEditV1 edits` | —
枚举 | [`PH_SHIELD_MATCH_PIERCE`](../modern/game/extensions/phobos_rule_views.h#L455) | `enum { PH_SHIELD_MATCH_PIERCE=1, PH_SHIELD_MATCH_BREAK=2, PH_SHIELD_MATCH_ABSORB=4, PH_SHIELD_MATCH_HEAL=8, PH_SHIELD_MATCH_RESPAWN=16 }` | —
结构 | [`PH_ShieldFullV1`](../modern/game/extensions/phobos_rule_views.h#L457) | `PH_ShieldRuntimeV1 base` | —
表成员 | [`PH_ShieldFullV1.type`](../modern/game/extensions/phobos_rule_views.h#L459) | `int32_t (__cdecl *type)(const YR_SidebarConfigV2*,const char* shield,PH_ShieldTypeV1*)` | —
表成员 | [`PH_ShieldFullV1.effects`](../modern/game/extensions/phobos_rule_views.h#L460) | `int32_t (__cdecl *effects)(const YR_SidebarConfigV2*,const char* wh,PH_ShieldEffectsV1*)` | —
表成员 | [`PH_ShieldFullV1.matches`](../modern/game/extensions/phobos_rule_views.h#L461) | `int32_t (__cdecl *matches)(int32_t cookie,const char* shield)` | —
结构 | [`PH_ShieldBindingV1`](../modern/game/extensions/phobos_rule_views.h#L470) | `PH_ShieldFullV1 base` | —
表成员 | [`PH_ShieldBindingV1.carrier`](../modern/game/extensions/phobos_rule_views.h#L472) | `int32_t (__cdecl *carrier)(const YR_SidebarConfigV2*,const char* techno,char* shield,uint32_t bytes)` | —
表成员 | [`PH_ShieldBindingV1.resolve`](../modern/game/extensions/phobos_rule_views.h#L473) | `void (__cdecl *resolve)(int32_t (__cdecl *exists)(const char* techno))` | —
结构 | [`PhobosSiteRulesV1`](../modern/game/extensions/phobos_rule_views.h#L476) | `PhobosPlacingAutoV1 base` | —
表成员 | [`PhobosSiteRulesV1.placement_rules`](../modern/game/extensions/phobos_rule_views.h#L478) | `int32_t (__cdecl *placement_rules)(const YR_SidebarConfigV2*, const char*, PH_PlacementRulesV1* out, uint32_t bytes)` | —
结构 | [`PhobosTriggerRulesV1`](../modern/game/extensions/phobos_rule_views.h#L481) | `PhobosAIConditionsV1 base` | —
表成员 | [`PhobosTriggerRulesV1.trigger_rules`](../modern/game/extensions/phobos_rule_views.h#L483) | `int32_t (__cdecl *trigger_rules)(const YR_SidebarConfigV2*, const char*, PH_TriggerRulesV1* out, uint32_t bytes)` | —
结构 | [`PhobosHudRulesV1`](../modern/game/extensions/phobos_rule_views.h#L486) | `PhobosFactoryHudV1 base` | —
表成员 | [`PhobosHudRulesV1.display_options`](../modern/game/extensions/phobos_rule_views.h#L488) | `int32_t (__cdecl *display_options)(const YR_SidebarConfigV2*, const char*, PH_DisplayOptionsV1* out, uint32_t bytes)` | —
表成员 | [`PhobosHudRulesV1.input_options`](../modern/game/extensions/phobos_rule_views.h#L489) | `int32_t (__cdecl *input_options)(const YR_SidebarConfigV2*, const char*, PH_InputOptionsV1* out, uint32_t bytes)` | —
结构 | [`PhobosEntryRulesV1`](../modern/game/extensions/phobos_rule_views.h#L492) | `PhobosSelectedV1 base` | —
表成员 | [`PhobosEntryRulesV1.entry_style`](../modern/game/extensions/phobos_rule_views.h#L494) | `int32_t (__cdecl *entry_style)(const YR_SidebarConfigV2*, const char*, PH_EntryStyleV1* out, uint32_t bytes)` | —
结构 | [`PhobosTypeRulesV1`](../modern/game/extensions/phobos_rule_views.h#L498) | `PhobosTechnoPolicyV1 base; const YR_BuildingPolicyV1* buildings` | —
表成员 | [`PhobosTypeRulesV1.combat_rules`](../modern/game/extensions/phobos_rule_views.h#L500) | `int32_t (__cdecl *combat_rules)(const YR_SidebarConfigV2*, const char*, PH_CombatRulesV1* out, uint32_t bytes)` | —
表成员 | [`PhobosTypeRulesV1.life_rules`](../modern/game/extensions/phobos_rule_views.h#L501) | `int32_t (__cdecl *life_rules)(const YR_SidebarConfigV2*, const char*, PH_LifeRulesV1* out, uint32_t bytes)` | —
表成员 | [`PhobosTypeRulesV1.movement_rules`](../modern/game/extensions/phobos_rule_views.h#L502) | `int32_t (__cdecl *movement_rules)(const YR_SidebarConfigV2*, const char*, PH_MovementRulesV1* out, uint32_t bytes)` | —
表成员 | [`PhobosTypeRulesV1.transport_rules`](../modern/game/extensions/phobos_rule_views.h#L503) | `int32_t (__cdecl *transport_rules)(const YR_SidebarConfigV2*, const char*, PH_TransportRulesV1* out, uint32_t bytes)` | —
表成员 | [`PhobosTypeRulesV1.mount_rules`](../modern/game/extensions/phobos_rule_views.h#L504) | `int32_t (__cdecl *mount_rules)(const YR_SidebarConfigV2*, const char*, PH_MountRulesV1* out, uint32_t bytes)` | —
表成员 | [`PhobosTypeRulesV1.spawn_rules`](../modern/game/extensions/phobos_rule_views.h#L505) | `int32_t (__cdecl *spawn_rules)(const YR_SidebarConfigV2*, const char*, PH_SpawnRulesV1* out, uint32_t bytes)` | —
表成员 | [`PhobosTypeRulesV1.facility_rules`](../modern/game/extensions/phobos_rule_views.h#L506) | `int32_t (__cdecl *facility_rules)(const YR_SidebarConfigV2*, const char*, PH_FacilityRulesV1* out, uint32_t bytes)` | —
表成员 | [`PhobosTypeRulesV1.factory_rules`](../modern/game/extensions/phobos_rule_views.h#L507) | `int32_t (__cdecl *factory_rules)(const YR_SidebarConfigV2*, const char*, PH_FactoryRulesV1* out, uint32_t bytes)` | —
表成员 | [`PhobosTypeRulesV1.fire_rules`](../modern/game/extensions/phobos_rule_views.h#L508) | `int32_t (__cdecl *fire_rules)(const YR_SidebarConfigV2*, const char*, PH_FireRulesV1* out, uint32_t bytes)` | —
表成员 | [`PhobosTypeRulesV1.damage_rules`](../modern/game/extensions/phobos_rule_views.h#L509) | `int32_t (__cdecl *damage_rules)(const YR_SidebarConfigV2*, const char*, PH_DamageRulesV1* out, uint32_t bytes)` | —
表成员 | [`PhobosTypeRulesV1.impact_rules`](../modern/game/extensions/phobos_rule_views.h#L510) | `int32_t (__cdecl *impact_rules)(const YR_SidebarConfigV2*, const char*, PH_ImpactRulesV1* out, uint32_t bytes)` | —
表成员 | [`PhobosTypeRulesV1.attachment_rules`](../modern/game/extensions/phobos_rule_views.h#L511) | `int32_t (__cdecl *attachment_rules)(const YR_SidebarConfigV2*, const char*, PH_AttachmentRulesV1* out, uint32_t bytes)` | —
表成员 | [`PhobosTypeRulesV1.visibility_rules`](../modern/game/extensions/phobos_rule_views.h#L512) | `int32_t (__cdecl *visibility_rules)(const YR_SidebarConfigV2*, const char*, PH_VisibilityRulesV1* out, uint32_t bytes)` | —
表成员 | [`PhobosTypeRulesV1.relation_rules`](../modern/game/extensions/phobos_rule_views.h#L513) | `int32_t (__cdecl *relation_rules)(const YR_SidebarConfigV2*, const char*, PH_RelationRulesV1* out, uint32_t bytes)` | —
枚举 | [`PH_PLAN_SHARE`](../modern/game/extensions/phobos_rule_views.h#L523) | `enum { PH_PLAN_SHARE=1u, PH_PLAN_DECAY=2u, PH_PLAN_DUMP=4u, PH_PLAN_OWNER=8u, PH_PLAN_PROTECTION=16u, PH_PLAN_ORE=32u, PH_PLAN_DROP=64u, PH_PLAN_PRONE=128u, PH_PLAN_AUTO=256u, PH_PLAN_SPIN=512u, PH_PLAN_TARGET=1024u, PH_PLAN_AMMO=2048u, PH_PLAN_LAND=4096u }` | —
枚举 | [`PH_FACT_CRAWLS`](../modern/game/extensions/phobos_rule_views.h#L529) | `enum { PH_FACT_CRAWLS=1, PH_FACT_SIMPLE=2, PH_FACT_GATTLING=4 }` | —
枚举 | [`PH_RESEARCH_NONE`](../modern/game/extensions/phobos_rule_views.h#L530) | `enum { PH_RESEARCH_NONE, PH_RESEARCH_ATTACKER, PH_RESEARCH_HOUSE, PH_RESEARCH_ATTACKER_OR_HOUSE }` | —
结构 | [`PH_TypePlanV1`](../modern/game/extensions/phobos_rule_views.h#L532) | `uint32_t struct_size,present; int32_t shared,group,decay_key,delay; float dump_limit; int32_t sync_owner,revert_owner,keep_iron,keep_force,empty_hold; int32_t drop,drop_end; double prone; int32_t auto_deploy; float spin; int32_t keep_target,weapon,distance,no_pursuit; int32_t auto_min,auto_max,unlock_min,unlock_max,delta; int32_t check_path,block_buildings,custom_land; uint32_t blocked_land` | —
结构 | [`PH_DeployArtPlanV1`](../modern/game/extensions/phobos_rule_views.h#L547) | `PH_TypePlanV1 base; uint32_t deploy_art_present; int32_t keep_visible,reverse_undeploy,use_unit_drawer; char deploying_anims[4096]` | —
结构 | [`PH_DisplayPlanV1`](../modern/game/extensions/phobos_rule_views.h#L553) | `uint32_t struct_size; int32_t flash_frames,enhancer_preview` | —
枚举 | [`PH_LAYER_UPDATES`](../modern/game/extensions/phobos_rule_views.h#L557) | `enum { PH_LAYER_UPDATES=1, PH_LAYER_TRAFFIC=2, PH_LAYER_SIGHT=3, PH_LAYER_ROTATION=4 }` | —
结构 | [`PH_LayerInputV1`](../modern/game/extensions/phobos_rule_views.h#L562) | `uint32_t struct_size,operation; int32_t previous; void* context; const char* section` | —
辅助回调 | [`PH_LayerInputV1.read`](../modern/game/extensions/phobos_rule_views.h#L566) | `int32_t (__cdecl *read)(void*,const char* section,const char* key,int32_t fallback,int32_t boolean)` | —
结构 | [`PH_TypePlanRulesV1`](../modern/game/extensions/phobos_rule_views.h#L569) | `PhobosTypeRulesV1 base` | —
表成员 | [`PH_TypePlanRulesV1.type_plan`](../modern/game/extensions/phobos_rule_views.h#L571) | `int32_t (__cdecl *type_plan)(const YR_BindSourceV1*,const char*,int32_t , uint32_t ,PH_TypePlanV1*)` | —
表成员 | [`PH_TypePlanRulesV1.share`](../modern/game/extensions/phobos_rule_views.h#L574) | `int32_t (__cdecl *share)(int32_t carrier_group,int32_t passenger_group)` | —
表成员 | [`PH_TypePlanRulesV1.decay`](../modern/game/extensions/phobos_rule_views.h#L576) | `int32_t (__cdecl *decay)(int32_t key,int32_t ammo,int32_t native_rate,int32_t* rate)` | —
表成员 | [`PH_TypePlanRulesV1.research`](../modern/game/extensions/phobos_rule_views.h#L577) | `int32_t (__cdecl *research)(const YR_BindSourceV1*,const char* warhead,int32_t* mode)` | —
表成员 | [`PH_TypePlanRulesV1.display`](../modern/game/extensions/phobos_rule_views.h#L578) | `int32_t (__cdecl *display)(const YR_BindSourceV1*,PH_DisplayPlanV1*)` | —
表成员 | [`PH_TypePlanRulesV1.stop_planning`](../modern/game/extensions/phobos_rule_views.h#L579) | `int32_t (__cdecl *stop_planning)(const YR_BindSourceV1*,int32_t* stop)` | —
表成员 | [`PH_TypePlanRulesV1.layer`](../modern/game/extensions/phobos_rule_views.h#L580) | `int32_t (__cdecl *layer)(const PH_LayerInputV1*,int32_t* result)` | —

### 放置、让路与部署 · [placing_api.h](../modern/game/extensions/placing_api.h)

引用本头文件的章节　[D058](../modern/EXTENSION-WORK.md?plain=1#L300) [D099](../modern/PHOBOS-EXTENSION.md?plain=1#L629)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`PH_PLACE_CHECK`](../modern/game/extensions/placing_api.h#L6) | `enum { PH_PLACE_CHECK = 1, PH_PLACE_MOVE = 2, PH_PLACE_LAST = 4 }` | —
结构 | [`PhobosPlacingV1`](../modern/game/extensions/placing_api.h#L11) | `uint32_t struct_size` | —
表成员 | [`PhobosPlacingV1.schedule`](../modern/game/extensions/placing_api.h#L15) | `uint32_t (__cdecl *schedule)(uint32_t elapsed)` | [D099](../modern/PHOBOS-EXTENSION.md?plain=1#L629)
表成员 | [`PhobosPlacingV1.assign`](../modern/game/extensions/placing_api.h#L20) | `int32_t (__cdecl *assign)(uint32_t units, uint32_t cells, uint32_t edges, const uint32_t* offsets, const uint32_t* choices, uint32_t* results)` | [D099](../modern/PHOBOS-EXTENSION.md?plain=1#L629)
枚举 | [`PH_AUTO_DEPLOY`](../modern/game/extensions/placing_api.h#L26) | `enum { PH_AUTO_DEPLOY = 1, PH_AUTO_AI = 2 }` | —
枚举 | [`PH_AUTO_CLEAR`](../modern/game/extensions/placing_api.h#L27) | `enum { PH_AUTO_CLEAR = 0, PH_AUTO_MOBILE = 1, PH_AUTO_BLOCKED = 2 }` | —
枚举 | [`PH_AUTO_ABORT`](../modern/game/extensions/placing_api.h#L28) | `enum { PH_AUTO_ABORT = 0, PH_AUTO_PLACE = 1, PH_AUTO_WAIT = 2, PH_AUTO_MOVE = 3 }` | —
结构 | [`PhobosPlacingAutoV1`](../modern/game/extensions/placing_api.h#L29) | `PhobosPlacingV1 base` | [D099](../modern/PHOBOS-EXTENSION.md?plain=1#L629)
表成员 · 可选 | [`PhobosPlacingAutoV1.decide`](../modern/game/extensions/placing_api.h#L33) | `uint32_t (__cdecl *decide)(uint32_t kind, uint32_t state, uint32_t elapsed, uint32_t since_move, uint32_t* delay)` | [D099](../modern/PHOBOS-EXTENSION.md?plain=1#L629)

### 建筑让路候选批次 · [placing_candidates.h](../modern/game/extensions/placing_candidates.h)

引用本头文件的章节　[D049](../modern/EXTENSION-WORK.md?plain=1#L117) [D099](../modern/PHOBOS-EXTENSION.md?plain=1#L629) [D146](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2129)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`PH_SITE_BATCH`](../modern/game/extensions/placing_candidates.h#L9) | `enum { PH_SITE_BATCH = 32 }` | —
结构 | [`PH_SiteOccupantV1`](../modern/game/extensions/placing_candidates.h#L10) | `int32_t kind; uint32_t motion; uint32_t excluded` | —
结构 | [`PhobosSiteSelectionV1`](../modern/game/extensions/placing_candidates.h#L16) | `PhobosSiteRulesV1 base` | —
表成员 | [`PhobosSiteSelectionV1.select`](../modern/game/extensions/placing_candidates.h#L22) | `int32_t (__cdecl *select)(uint32_t count, const PH_SiteOccupantV1* rows, uint32_t* mask)` | [D099](../modern/PHOBOS-EXTENSION.md?plain=1#L629)

### 电厂增幅 · [power_enhancer.h](../modern/game/extensions/power_enhancer.h)

引用本头文件的章节　[D013](../modern/COMMON-API.md?plain=1#L53)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
回调类型 | [`YR_CountEnhancersV1`](../modern/game/extensions/power_enhancer.h#L13) | `typedef int32_t (__cdecl *YR_CountEnhancersV1)(void*,int32_t source,int32_t radius)` | —
回调类型 | [`YR_FindPlantV1`](../modern/game/extensions/power_enhancer.h#L14) | `typedef int32_t (__cdecl *YR_FindPlantV1)(const char* name)` | —
结构 | [`YR_PowerEnhancerV1`](../modern/game/extensions/power_enhancer.h#L15) | `uint32_t struct_size` | —
表成员 | [`YR_PowerEnhancerV1.reset`](../modern/game/extensions/power_enhancer.h#L17) | `void (__cdecl *reset)()` | —
表成员 | [`YR_PowerEnhancerV1.configure`](../modern/game/extensions/power_enhancer.h#L18) | `void (__cdecl *configure)(const YR_SidebarConfigV2*,YR_FindPlantV1,int32_t source,const char* name)` | —
表成员 | [`YR_PowerEnhancerV1.source`](../modern/game/extensions/power_enhancer.h#L19) | `int32_t (__cdecl *source)(int32_t type)` | —
表成员 | [`YR_PowerEnhancerV1.adjust`](../modern/game/extensions/power_enhancer.h#L22) | `int32_t (__cdecl *adjust)(int32_t plant,void*,YR_CountEnhancersV1,double* factor,int64_t* bonus)` | —

### 生产资金 · [production_cash.h](../modern/game/extensions/production_cash.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_CashOrderV1`](../modern/game/extensions/production_cash.h#L10) | `int32_t amount, free_order` | —
回调类型 | [`YR_DrawIncomeV1`](../modern/game/extensions/production_cash.h#L13) | `typedef void (__cdecl *YR_DrawIncomeV1)(void*, int32_t x, int32_t y, int32_t z, int32_t lift, const wchar_t*)` | —
结构 | [`YR_ProductionCashV1`](../modern/game/extensions/production_cash.h#L14) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_ProductionCashV1.reset`](../modern/game/extensions/production_cash.h#L17) | `void (__cdecl *reset)(void*)` | —
表成员 | [`YR_ProductionCashV1.configure_type`](../modern/game/extensions/production_cash.h#L18) | `void (__cdecl *configure_type)(void*, const YR_SidebarConfigV2*, const char* type)` | —
表成员 | [`YR_ProductionCashV1.order`](../modern/game/extensions/production_cash.h#L21) | `const YR_CashOrderV1* (__cdecl *order)(void*, const char* type)` | —
表成员 | [`YR_ProductionCashV1.post`](../modern/game/extensions/production_cash.h#L23) | `void (__cdecl *post)(void*, int32_t frame, int32_t x, int32_t y, int32_t z, int32_t amount, int32_t production)` | —
表成员 | [`YR_ProductionCashV1.draw`](../modern/game/extensions/production_cash.h#L24) | `void (__cdecl *draw)(void*, int32_t frame, YR_DrawIncomeV1, void*)` | —

### 多生产线、等待队列与分派 · [production_dispatch.h](../modern/game/extensions/production_dispatch.h)

引用本头文件的章节　[D056](../modern/EXTENSION-WORK.md?plain=1#L280) [D058](../modern/EXTENSION-WORK.md?plain=1#L300) [D059](../modern/EXTENSION-WORK.md?plain=1#L318) [D158](../modern/YRPP-X64-GAPS.md?plain=1#L11)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_LineStatus`](../modern/game/extensions/production_dispatch.h#L6) | `enum YR_LineStatus { YR_LINE_IDLE, YR_LINE_WAITING, YR_LINE_DISABLED, YR_LINE_PAUSED, YR_LINE_FUNDS, YR_LINE_WORKING, YR_LINE_READY }` | —
枚举 | [`YR_LINE_CATEGORY_INVALID`](../modern/game/extensions/production_dispatch.h#L12) | `enum { YR_LINE_CATEGORY_INVALID=8 }` | —
回调类型 | [`YR_AcceptOrderV1`](../modern/game/extensions/production_dispatch.h#L13) | `typedef int32_t (__cdecl *YR_AcceptOrderV1)(void*,int32_t slot,const char* product)` | —
枚举 | [`YR_LINE_SHOW`](../modern/game/extensions/production_dispatch.h#L14) | `enum { YR_LINE_SHOW=1, YR_LINE_BONUS=2, YR_LINE_RETURN=4, YR_LINE_REFUND=8, YR_LINE_IGNORE_PREREQ=16, YR_LINE_IGNORE_HOUSES=32, YR_LINE_IGNORE_NAVAL=64 }` | —
结构 | [`YR_LineV1`](../modern/game/extensions/production_dispatch.h#L16) | `int32_t manager; uint32_t flags; double speed` | —
结构 | [`YR_DispatchV1`](../modern/game/extensions/production_dispatch.h#L21) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_DispatchV1.keep_empty`](../modern/game/extensions/production_dispatch.h#L24) | `int32_t (__cdecl *keep_empty)(const char*)` | —
表成员 | [`YR_DispatchV1.configure`](../modern/game/extensions/production_dispatch.h#L25) | `void (__cdecl *configure)(void*,const YR_SidebarConfigV2*,YR_ListEntriesV1,int32_t building_queue)` | —
表成员 | [`YR_DispatchV1.add_type`](../modern/game/extensions/production_dispatch.h#L27) | `void (__cdecl *add_type)(void*,const YR_SidebarConfigV2*,const char*,int32_t producer,YR_EntryExistsV1)` | —
表成员 | [`YR_DispatchV1.line`](../modern/game/extensions/production_dispatch.h#L29) | `int32_t (__cdecl *line)(void*,const char* site,const char* product,YR_LineV1*)` | —
表成员 | [`YR_DispatchV1.submit`](../modern/game/extensions/production_dispatch.h#L31) | `int32_t (__cdecl *submit)(void*,int32_t house,int32_t manager,const char* product,int32_t limit, int32_t building,int32_t slots,int32_t native_available,YR_AcceptOrderV1,void*)` | —
表成员 | [`YR_DispatchV1.cancel`](../modern/game/extensions/production_dispatch.h#L33) | `int32_t (__cdecl *cancel)(void*,int32_t house,int32_t manager,const char* product,int32_t all)` | —
表成员 | [`YR_DispatchV1.dispatch`](../modern/game/extensions/production_dispatch.h#L36) | `int32_t (__cdecl *dispatch)(void*,int32_t house,int32_t manager,int32_t order,int32_t slots, int32_t native_available,YR_AcceptOrderV1,void*)` | —
表成员 · 可选 | [`YR_DispatchV1.products`](../modern/game/extensions/production_dispatch.h#L40) | `void (__cdecl *products)(void*,const char* site,YR_EntryVisitV1 visit,void* data)` | —
表成员 · 可选 | [`YR_DispatchV1.managers`](../modern/game/extensions/production_dispatch.h#L41) | `int32_t (__cdecl *managers)(void*)` | —
表成员 · 可选 | [`YR_DispatchV1.manager_name`](../modern/game/extensions/production_dispatch.h#L42) | `const char* (__cdecl *manager_name)(void*,int32_t manager)` | —
表成员 · 可选 | [`YR_DispatchV1.native`](../modern/game/extensions/production_dispatch.h#L43) | `int32_t (__cdecl *native)(void*,int32_t manager)` | —
表成员 · 可选 | [`YR_DispatchV1.count`](../modern/game/extensions/production_dispatch.h#L45) | `int32_t (__cdecl *count)(void*,int32_t house,int32_t manager,const char* product)` | —
表成员 · 可选 | [`YR_DispatchV1.item`](../modern/game/extensions/production_dispatch.h#L46) | `const char* (__cdecl *item)(void*,int32_t house,int32_t manager,int32_t order)` | —
表成员 · 可选 | [`YR_DispatchV1.cursor`](../modern/game/extensions/production_dispatch.h#L47) | `uint32_t (__cdecl *cursor)(void*,int32_t house,int32_t manager)` | —
表成员 · 可选 | [`YR_DispatchV1.restore`](../modern/game/extensions/production_dispatch.h#L49) | `int32_t (__cdecl *restore)(void*,int32_t house,int32_t manager,uint32_t cursor, const char* const* products,int32_t length)` | —
表成员 · 可选 | [`YR_DispatchV1.recover`](../modern/game/extensions/production_dispatch.h#L52) | `int32_t (__cdecl *recover)(void*,int32_t house,int32_t manager,const char* product)` | [D059](../modern/EXTENSION-WORK.md?plain=1#L318)
表成员 · 可选 | [`YR_DispatchV1.categories`](../modern/game/extensions/production_dispatch.h#L55) | `uint32_t (__cdecl *categories)(void*,const char* site)` | —
表成员 · 可选 | [`YR_DispatchV1.selected_only`](../modern/game/extensions/production_dispatch.h#L56) | `int32_t (__cdecl *selected_only)(void*,const char* product)` | —
表成员 · 可选 | [`YR_DispatchV1.catalog`](../modern/game/extensions/production_dispatch.h#L58) | `int32_t (__cdecl *catalog)(void*,const char* site,YR_LineV1* out)` | —
表成员 · 可选 | [`YR_DispatchV1.lane_at`](../modern/game/extensions/production_dispatch.h#L60) | `int32_t (__cdecl *lane_at)(void*,const char* site,int32_t position)` | —
表成员 · 可选 | [`YR_DispatchV1.source`](../modern/game/extensions/production_dispatch.h#L63) | `const char* (__cdecl *source)(void*,const char* site)` | —
表成员 · 可选 | [`YR_DispatchV1.group_row`](../modern/game/extensions/production_dispatch.h#L65) | `const wchar_t* (__cdecl *group_row)(int32_t index,int32_t orders,const wchar_t* current, int32_t status,int32_t percent)` | —
表成员 · 可选 | [`YR_DispatchV1.airport`](../modern/game/extensions/production_dispatch.h#L68) | `int32_t (__cdecl *airport)(void*,const char* site)` | —
表成员 · 可选 | [`YR_DispatchV1.from_airport`](../modern/game/extensions/production_dispatch.h#L69) | `int32_t (__cdecl *from_airport)(void*,const char* product)` | —
表成员 · 可选 | [`YR_DispatchV1.airport_allows`](../modern/game/extensions/production_dispatch.h#L70) | `int32_t (__cdecl *airport_allows)(void*,const char* site,const char* product)` | —
结构 | [`YR_UpgradeBindingV1`](../modern/game/extensions/production_dispatch.h#L75) | `uint32_t struct_size; int32_t house, product, slot; uint64_t host, order` | —
结构 | [`YR_DispatchUpgradeV1`](../modern/game/extensions/production_dispatch.h#L80) | `YR_DispatchV1 base` | —
表成员 | [`YR_DispatchUpgradeV1.bind_upgrade`](../modern/game/extensions/production_dispatch.h#L82) | `int32_t (__cdecl *bind_upgrade)(const YR_UpgradeBindingV1* live, const YR_UpgradeBindingV1* previous,int32_t slot_count,YR_UpgradeBindingV1* result)` | —
结构 | [`YR_DispatchQueueV1`](../modern/game/extensions/production_dispatch.h#L88) | `YR_DispatchUpgradeV1 base` | [D204](../modern/YRPP-X64-SDK.md?plain=1#L392)
表成员 | [`YR_DispatchQueueV1.priority`](../modern/game/extensions/production_dispatch.h#L90) | `int32_t (__cdecl *priority)(const YR_PlanItemV1*,uint32_t count,int32_t* out)` | —

### 生产资格 · [production_gate.h](../modern/game/extensions/production_gate.h)

引用本头文件的章节　[D059](../modern/EXTENSION-WORK.md?plain=1#L318)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
回调类型 | [`YR_BuildingIndexV1`](../modern/game/extensions/production_gate.h#L10) | `typedef int32_t (__cdecl *YR_BuildingIndexV1)(const char* name)` | —
回调类型 | [`YR_BuildingCountV1`](../modern/game/extensions/production_gate.h#L11) | `typedef int32_t (__cdecl *YR_BuildingCountV1)(const void* owner, int32_t index)` | [D059](../modern/EXTENSION-WORK.md?plain=1#L318)
回调类型 | [`YR_EntryExistsV1`](../modern/game/extensions/production_gate.h#L12) | `typedef int32_t (__cdecl *YR_EntryExistsV1)(void* context, uint32_t source, const char* section, const char* key)` | [D015](../modern/COMMON-API.md?plain=1#L91)
结构 | [`YR_ProductionGateV1`](../modern/game/extensions/production_gate.h#L13) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_ProductionGateV1.keep_empty`](../modern/game/extensions/production_gate.h#L17) | `int32_t (__cdecl *keep_empty)(const char* key)` | —
表成员 | [`YR_ProductionGateV1.reset`](../modern/game/extensions/production_gate.h#L18) | `void (__cdecl *reset)(void*)` | —
表成员 | [`YR_ProductionGateV1.configure_type`](../modern/game/extensions/production_gate.h#L19) | `void (__cdecl *configure_type)(void*, const YR_SidebarConfigV2*, const char*, YR_BuildingIndexV1, YR_EntryExistsV1)` | —
表成员 | [`YR_ProductionGateV1.allows`](../modern/game/extensions/production_gate.h#L20) | `int32_t (__cdecl *allows)(void*, const char*, const void* owner, YR_BuildingCountV1)` | [D059](../modern/EXTENSION-WORK.md?plain=1#L318)
表成员 | [`YR_ProductionGateV1.watches`](../modern/game/extensions/production_gate.h#L21) | `int32_t (__cdecl *watches)(void*, int32_t index)` | —

### 建筑排队 · [queue_policy.h](../modern/game/extensions/queue_policy.h)

引用本头文件的章节　[D058](../modern/EXTENSION-WORK.md?plain=1#L300)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_QueuePolicyV1`](../modern/game/extensions/queue_policy.h#L6) | `uint32_t struct_size` | —
表成员 | [`YR_QueuePolicyV1.queue_buildings`](../modern/game/extensions/queue_policy.h#L9) | `int32_t (__cdecl *queue_buildings)(const YR_SidebarConfigV2*)` | —

### 额外建造范围来源 · [range_extras.h](../modern/game/extensions/range_extras.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_RangeExtrasV1`](../modern/game/extensions/range_extras.h#L8) | `uint32_t struct_size` | —
表成员 | [`YR_RangeExtrasV1.begin`](../modern/game/extensions/range_extras.h#L10) | `int32_t (__cdecl *begin)(const YR_SidebarConfigV2*)` | —
表成员 | [`YR_RangeExtrasV1.unit`](../modern/game/extensions/range_extras.h#L11) | `int32_t (__cdecl *unit)(const YR_SidebarConfigV2*,int32_t key,const char* name)` | —
表成员 | [`YR_RangeExtrasV1.target`](../modern/game/extensions/range_extras.h#L12) | `void (__cdecl *target)(const YR_SidebarConfigV2*,YR_RangeHas,YR_RangeFind,int32_t index,const char* name)` | —
表成员 | [`YR_RangeExtrasV1.accept`](../modern/game/extensions/range_extras.h#L13) | `int32_t (__cdecl *accept)(int32_t target,int32_t key,int32_t own)` | —
表成员 | [`YR_RangeExtrasV1.distance`](../modern/game/extensions/range_extras.h#L14) | `int32_t (__cdecl *distance)(int32_t target)` | —

### 建造范围与来源资格 · [range_policy.h](../modern/game/extensions/range_policy.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_PROVIDER_RADIUS`](../modern/game/extensions/range_policy.h#L6) | `enum { YR_PROVIDER_RADIUS=1, YR_UNLIMITED_PLACEMENT=2 }` | —
回调类型 | [`YR_RangeHas`](../modern/game/extensions/range_policy.h#L7) | `typedef int32_t (__cdecl *YR_RangeHas)(void*,uint32_t,const char*,const char*)` | —
回调类型 | [`YR_RangeFind`](../modern/game/extensions/range_policy.h#L8) | `typedef int32_t (__cdecl *YR_RangeFind)(const char*)` | —
结构 | [`YR_RangePolicyV1`](../modern/game/extensions/range_policy.h#L10) | `uint32_t struct_size` | —
表成员 | [`YR_RangePolicyV1.reset`](../modern/game/extensions/range_policy.h#L12) | `void (__cdecl *reset)()` | —
表成员 | [`YR_RangePolicyV1.keep_empty`](../modern/game/extensions/range_policy.h#L13) | `int32_t (__cdecl *keep_empty)(const char*)` | —
表成员 | [`YR_RangePolicyV1.configure`](../modern/game/extensions/range_policy.h#L14) | `void (__cdecl *configure)(const YR_SidebarConfigV2*,YR_RangeHas,int32_t is_side,int32_t index,const char* name)` | —
表成员 | [`YR_RangePolicyV1.policy`](../modern/game/extensions/range_policy.h#L15) | `uint32_t (__cdecl *policy)(int32_t side,int32_t building)` | —
结构 | [`YR_RangeFilterV1`](../modern/game/extensions/range_policy.h#L17) | `uint32_t struct_size` | —
表成员 | [`YR_RangeFilterV1.reset`](../modern/game/extensions/range_policy.h#L19) | `void (__cdecl *reset)()` | —
表成员 | [`YR_RangeFilterV1.keep_empty`](../modern/game/extensions/range_policy.h#L20) | `int32_t (__cdecl *keep_empty)(const char*)` | —
表成员 | [`YR_RangeFilterV1.configure`](../modern/game/extensions/range_policy.h#L21) | `void (__cdecl *configure)(const YR_SidebarConfigV2*,YR_RangeHas,YR_RangeFind,int32_t index,const char* name)` | —
表成员 | [`YR_RangeFilterV1.test`](../modern/game/extensions/range_policy.h#L23) | `int32_t (__cdecl *test)(int32_t target,int32_t provider,int32_t own,int32_t constructing)` | —

### 反应堆电力 · [reactor_power.h](../modern/game/extensions/reactor_power.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_ReactorPowerV1`](../modern/game/extensions/reactor_power.h#L10) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_ReactorPowerV1.keep_empty`](../modern/game/extensions/reactor_power.h#L13) | `int32_t (__cdecl *keep_empty)(const char* key)` | —
表成员 | [`YR_ReactorPowerV1.reset`](../modern/game/extensions/reactor_power.h#L14) | `void (__cdecl *reset)(void*)` | —
表成员 | [`YR_ReactorPowerV1.configure_type`](../modern/game/extensions/reactor_power.h#L16) | `void (__cdecl *configure_type)(void*, const YR_SidebarConfigV2*, const char* type, YR_EntryExistsV1)` | —
表成员 | [`YR_ReactorPowerV1.active`](../modern/game/extensions/reactor_power.h#L17) | `int32_t (__cdecl *active)(void*)` | —
表成员 | [`YR_ReactorPowerV1.power`](../modern/game/extensions/reactor_power.h#L20) | `int32_t (__cdecl *power)(void*, const char* type)` | —

### 招募身份 · [recruit_identity.h](../modern/game/extensions/recruit_identity.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_RECRUIT_INFANTRY`](../modern/game/extensions/recruit_identity.h#L9) | `enum { YR_RECRUIT_INFANTRY, YR_RECRUIT_VEHICLE, YR_RECRUIT_AIRCRAFT, YR_RECRUIT_KINDS }` | —
结构 | [`YR_RecruitIdentityV1`](../modern/game/extensions/recruit_identity.h#L12) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_RecruitIdentityV1.keep_empty`](../modern/game/extensions/recruit_identity.h#L15) | `int32_t (__cdecl *keep_empty)(const char*)` | —
表成员 | [`YR_RecruitIdentityV1.reset`](../modern/game/extensions/recruit_identity.h#L16) | `void (__cdecl *reset)(void*)` | —
表成员 | [`YR_RecruitIdentityV1.add`](../modern/game/extensions/recruit_identity.h#L17) | `void (__cdecl *add)(void*, const YR_SidebarConfigV2*, const char*, uint32_t kind, int32_t index, YR_EntryExistsV1)` | —
表成员 | [`YR_RecruitIdentityV1.finalize`](../modern/game/extensions/recruit_identity.h#L18) | `int32_t (__cdecl *finalize)(void*)` | —
表成员 | [`YR_RecruitIdentityV1.same`](../modern/game/extensions/recruit_identity.h#L19) | `int32_t (__cdecl *same)(void*, uint32_t kind, int32_t first, int32_t second)` | —

### 退款与回收 · [refund.h](../modern/game/extensions/refund.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_REFUND_SELL`](../modern/game/extensions/refund.h#L10) | `enum { YR_REFUND_SELL = 0, YR_REFUND_GRIND = 1 }` | —
枚举 | [`YR_REFUND_EARLY`](../modern/game/extensions/refund.h#L11) | `enum { YR_REFUND_EARLY = 1, YR_REFUND_DISPLAY = 2 }` | —
结构 | [`YR_RefundV1`](../modern/game/extensions/refund.h#L12) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_RefundV1.configure`](../modern/game/extensions/refund.h#L15) | `void (__cdecl *configure)(void*, const YR_SidebarConfigV2*)` | —
表成员 | [`YR_RefundV1.configure_type`](../modern/game/extensions/refund.h#L16) | `void (__cdecl *configure_type)(void*, const YR_SidebarConfigV2*, const char* type)` | —
表成员 | [`YR_RefundV1.sale_flags`](../modern/game/extensions/refund.h#L17) | `uint32_t (__cdecl *sale_flags)(void*, const char* type)` | —
表成员 | [`YR_RefundV1.amount`](../modern/game/extensions/refund.h#L19) | `int32_t (__cdecl *amount)(void*, const char* type, uint32_t kind, int32_t native_amount, int32_t soylent, int32_t health, int32_t strength)` | —

### 本地 DX11 设备代次、可见战场合成与逐帧参数 · [render_api.h](../modern/game/extensions/render_api.h)

引用本头文件的章节　[D008](../modern/COMMON-API.md?plain=1#L5) [D134](../modern/RENDER-ARCHITECTURE.md?plain=1#L1987) [D143](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L1070)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
常量 | [`YR_RENDER_MAX_DXBC_BYTES`](../modern/game/extensions/render_api.h#L9) | `YR_RENDER_MAX_DXBC_BYTES 262144u` | —
常量 | [`YR_RENDER_PARAMETER_WORDS`](../modern/game/extensions/render_api.h#L10) | `YR_RENDER_PARAMETER_WORDS 32u` | —
常量 | [`YR_RENDER_MAX_PASSES`](../modern/game/extensions/render_api.h#L11) | `YR_RENDER_MAX_PASSES 4u` | —
枚举 | [`YR_RENDER_DX11`](../modern/game/extensions/render_api.h#L14) | `enum { YR_RENDER_DX11 = 1u, YR_RENDER_VISIBLE_WORLD = 2u, YR_RENDER_WARP = 4u, YR_RENDER_TILE_GEOMETRY = 8u, YR_RENDER_BUILDING_HEIGHT = 16u, YR_RENDER_LOCAL_LIGHT = 32u, YR_RENDER_SURFACES = 64u, YR_RENDER_SHADOWED_LIGHT = 128u }` | [D128](../modern/RENDER-API.md?plain=1#L51)
枚举 | [`YR_RENDER_WATER`](../modern/game/extensions/render_api.h#L23) | `enum { YR_RENDER_WATER = 1u, YR_RENDER_GROUND = 2u, YR_RENDER_CLOUDS = 4u, YR_RENDER_DAYLIGHT = 8u, YR_RENDER_IMPACTS = 16u, YR_RENDER_THEATER_SHIFT = 8u, YR_RENDER_THEATER_MASK = 0xff00u }` | —
枚举 | [`YR_RENDER_UNKNOWN_THEATER`](../modern/game/extensions/render_api.h#L28) | `enum { YR_RENDER_UNKNOWN_THEATER = 0, YR_RENDER_TEMPERATE = 1, YR_RENDER_SNOW = 2, YR_RENDER_URBAN = 3, YR_RENDER_DESERT = 4, YR_RENDER_NEW_URBAN = 5, YR_RENDER_LUNAR = 6 }` | —
枚举 | [`YR_RECEIVER_NONE`](../modern/game/extensions/render_api.h#L34) | `enum { YR_RECEIVER_NONE = 0, YR_RECEIVER_LAND = 1, YR_RECEIVER_SOIL = 2, YR_RECEIVER_SHORE = 3, YR_RECEIVER_WATER = 4, YR_RECEIVER_COASTAL_WATER = 5, YR_RECEIVER_SPRITE = 6, YR_RECEIVER_VOXEL = 7, YR_RECEIVER_BUILDING = 8, YR_RECEIVER_BRIDGE = 9 }` | —
枚举 | [`YR_RENDER_UNKNOWN`](../modern/game/extensions/render_api.h#L40) | `enum { YR_RENDER_UNKNOWN = 0, YR_RENDER_PENDING = 1, YR_RENDER_SUBMITTED = 2, YR_RENDER_SKIPPED = 3, YR_RENDER_BAD_SHADER = 4, YR_RENDER_RESOURCE_FAILURE = 5, YR_RENDER_CALLBACK_FAILURE = 6 }` | —
结构 | [`YR_RenderDeviceInfoV1`](../modern/game/extensions/render_api.h#L46) | `uint32_t struct_size; uint32_t capabilities; uint64_t generation` | —
结构 | [`YR_RenderDeviceV1`](../modern/game/extensions/render_api.h#L52) | `uint32_t struct_size` | [D125](../modern/RENDER-API.md?plain=1#L7)
表成员 | [`YR_RenderDeviceV1.read`](../modern/game/extensions/render_api.h#L55) | `int32_t (__cdecl *read)(YR_RenderDeviceInfoV1* out)` | —
结构 | [`YR_RenderFrameV1`](../modern/game/extensions/render_api.h#L58) | `uint32_t struct_size; uint32_t tick; uint64_t scenario; YR_RenderDeviceInfoV1 device; uint32_t width, height; uint32_t left, top, right, bottom; int32_t origin_x, origin_y; uint32_t screen_width, screen_height; uint32_t native_effects; uint32_t daylight_rgb; float sun_ray_x, sun_ray_y, sunlight, cloud_seconds` | [D129](../modern/RENDER-API.md?plain=1#L65)
结构 | [`YR_RenderParametersV1`](../modern/game/extensions/render_api.h#L72) | `uint32_t words[YR_RENDER_PARAMETER_WORDS]` | [D129](../modern/RENDER-API.md?plain=1#L65)
回调类型 | [`YR_PrepareRenderV1`](../modern/game/extensions/render_api.h#L79) | `typedef int32_t (__cdecl *YR_PrepareRenderV1)(void* user, const YR_RenderFrameV1* frame, YR_RenderParametersV1* parameters)` | —
结构 | [`YR_RenderPassDescV1`](../modern/game/extensions/render_api.h#L82) | `uint32_t struct_size; uint32_t byte_count; const void* bytecode; uint64_t key; void* user; uint32_t inputs; uint32_t reserved` | [D125](../modern/RENDER-API.md?plain=1#L7) [D126](../modern/RENDER-API.md?plain=1#L23)
辅助回调 · 可选 | [`YR_RenderPassDescV1.prepare`](../modern/game/extensions/render_api.h#L87) | `YR_PrepareRenderV1 prepare` | —
常量 | [`YR_RENDER_PIXEL_LOCAL`](../modern/game/extensions/render_api.h#L99) | `YR_RENDER_PIXEL_LOCAL 1024u` | [D130](../modern/RENDER-API.md?plain=1#L100)
常量 | [`YR_RENDER_REGIONAL`](../modern/game/extensions/render_api.h#L109) | `YR_RENDER_REGIONAL 2048u` | [D130](../modern/RENDER-API.md?plain=1#L100)
C 声明 | [`YR_RenderMargins`](../modern/game/extensions/render_api.h#L110) | `static inline uint32_t YR_RenderMargins(uint8_t left, uint8_t top, uint8_t right, uint8_t bottom)` | [D130](../modern/RENDER-API.md?plain=1#L100)
常量 | [`YR_RENDER_SEASONAL_ART`](../modern/game/extensions/render_api.h#L122) | `YR_RENDER_SEASONAL_ART 256u` | [D126](../modern/RENDER-API.md?plain=1#L23)
常量 | [`YR_RENDER_MAX_SEASON_TICKS`](../modern/game/extensions/render_api.h#L123) | `YR_RENDER_MAX_SEASON_TICKS 65536u` | —
结构 | [`YR_SeasonalRenderPassV1`](../modern/game/extensions/render_api.h#L124) | `YR_RenderPassDescV1 pass; uint32_t period; uint32_t full_ticks; const uint8_t* rates` | [D126](../modern/RENDER-API.md?plain=1#L23)
常量 | [`YR_RENDER_WEATHER_PANEL`](../modern/game/extensions/render_api.h#L135) | `YR_RENDER_WEATHER_PANEL 512u` | [D127](../modern/RENDER-API.md?plain=1#L41)
枚举 | [`YR_WEATHER_AUTO`](../modern/game/extensions/render_api.h#L136) | `enum { YR_WEATHER_AUTO, YR_WEATHER_CLEAR, YR_WEATHER_DRIZZLE, YR_WEATHER_RAIN, YR_WEATHER_STORM, YR_WEATHER_AFTER_RAIN, YR_WEATHER_SHOWCASE, YR_WEATHER_SNOWFALL, YR_WEATHER_MODES }` | —
枚举 | [`YR_WEATHER_PRECIPITATION`](../modern/game/extensions/render_api.h#L140) | `enum { YR_WEATHER_PRECIPITATION = 1u, YR_WEATHER_SPLASHES = 2u, YR_WEATHER_WETNESS = 4u, YR_WEATHER_REFLECTIONS = 8u, YR_WEATHER_SNOW_COVER = 16u, YR_WEATHER_BUILDING_SNOW = 32u, YR_WEATHER_LIGHTNING = 64u, YR_WEATHER_THUNDER = 128u, YR_WEATHER_RICOCHETS = 256u, YR_WEATHER_BLOOD = 512u, YR_WEATHER_FLAGS = 1023u }` | —
结构 | [`YR_WeatherOptionsV1`](../modern/game/extensions/render_api.h#L148) | `uint32_t mode, flags, full_ticks, available` | [D127](../modern/RENDER-API.md?plain=1#L41)
结构 | [`YR_WeatherPlanV1`](../modern/game/extensions/render_api.h#L151) | `uint32_t inputs, period; const uint8_t* rates` | —
枚举 | [`YR_WEATHER_PREVIEW`](../modern/game/extensions/render_api.h#L155) | `enum { YR_WEATHER_PREVIEW, YR_WEATHER_APPLY }` | [D127](../modern/RENDER-API.md?plain=1#L41)
回调类型 | [`YR_WeatherControlV1`](../modern/game/extensions/render_api.h#L158) | `typedef int32_t (__cdecl *YR_WeatherControlV1)(void* user, uint32_t operation, const YR_WeatherOptionsV1* options, YR_WeatherPlanV1* plan)` | —
结构 | [`YR_AtmosphereV1`](../modern/game/extensions/render_api.h#L163) | `float direct_light; uint32_t storm, strike_tick, distance_metres` | —
回调类型 | [`YR_AtmosphereQueryV1`](../modern/game/extensions/render_api.h#L167) | `typedef int32_t (__cdecl *YR_AtmosphereQueryV1)(void* user, uint32_t tick, uint32_t theater, YR_AtmosphereV1* result)` | —
枚举 | [`YR_IMPACT_RICOCHET`](../modern/game/extensions/render_api.h#L174) | `enum { YR_IMPACT_RICOCHET = 1u, YR_IMPACT_BLOOD = 2u, YR_MAX_IMPACTS = 128u }` | —
结构 | [`YR_ImpactV1`](../modern/game/extensions/render_api.h#L175) | `int32_t x, y; float dx, dy; uint32_t tick, seed, kind, intensity` | [D127](../modern/RENDER-API.md?plain=1#L41)
结构 | [`YR_WeatherRenderPassV1`](../modern/game/extensions/render_api.h#L180) | `YR_SeasonalRenderPassV1 season; YR_WeatherOptionsV1 options; const char* section; const void* impact_bytecode; const char* ricochet_weapons; uint32_t impact_bytes, reserved` | [D127](../modern/RENDER-API.md?plain=1#L41)
辅助回调 | [`YR_WeatherRenderPassV1.control`](../modern/game/extensions/render_api.h#L183) | `YR_WeatherControlV1 control` | —
辅助回调 · 可选 | [`YR_WeatherRenderPassV1.atmosphere`](../modern/game/extensions/render_api.h#L185) | `YR_AtmosphereQueryV1 atmosphere` | —
结构 | [`YR_RenderPassV1`](../modern/game/extensions/render_api.h#L191) | `uint32_t struct_size` | [D125](../modern/RENDER-API.md?plain=1#L7)
表成员 | [`YR_RenderPassV1.install`](../modern/game/extensions/render_api.h#L195) | `uint64_t (__cdecl *install)(const YR_RenderPassDescV1* desc)` | —
表成员 | [`YR_RenderPassV1.remove`](../modern/game/extensions/render_api.h#L198) | `int32_t (__cdecl *remove)(uint64_t handle)` | —
表成员 | [`YR_RenderPassV1.status`](../modern/game/extensions/render_api.h#L200) | `uint32_t (__cdecl *status)(uint64_t handle)` | —

### resource_files · [resource_files.h](../modern/game/extensions/resource_files.h)

引用本头文件的章节　[D039](../modern/EXTENSION-CONFIG.md?plain=1#L5)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
常量 | [`YR_RESOURCE_LIMIT`](../modern/game/extensions/resource_files.h#L5) | `YR_RESOURCE_LIMIT (512 * 1024 * 1024)` | —
结构 | [`YR_ResourceFilesV1`](../modern/game/extensions/resource_files.h#L10) | `uint32_t struct_size` | —
表成员 | [`YR_ResourceFilesV1.begin`](../modern/game/extensions/resource_files.h#L12) | `int32_t (__cdecl *begin)(const uint16_t* root)` | —
表成员 | [`YR_ResourceFilesV1.size`](../modern/game/extensions/resource_files.h#L13) | `int32_t (__cdecl *size)(const char* path)` | —
表成员 | [`YR_ResourceFilesV1.read`](../modern/game/extensions/resource_files.h#L14) | `int32_t (__cdecl *read)(const char* path,uint8_t* dst,uint32_t capacity)` | —
结构 | [`YR_ResourceBatchV1`](../modern/game/extensions/resource_files.h#L19) | `YR_ResourceFilesV1 base` | [D039](../modern/EXTENSION-CONFIG.md?plain=1#L5)
表成员 · 可选 | [`YR_ResourceBatchV1.preload`](../modern/game/extensions/resource_files.h#L21) | `void (__cdecl *preload)(const char* const* paths,uint32_t count)` | —

### 受控效果操作与场景变量 · [scenario_commands_api.h](../modern/game/extensions/scenario_commands_api.h)

引用本头文件的章节　[D075](../modern/PHOBOS-EXTENSION.md?plain=1#L202) [D079](../modern/PHOBOS-EXTENSION.md?plain=1#L289)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_EFFECT_TYPE`](../modern/game/extensions/scenario_commands_api.h#L15) | `enum { YR_EFFECT_TYPE = 0, YR_EFFECT_GROUP = 1, YR_EFFECT_MAX_ITEMS = 1024 }` | —
结构 | [`YR_EffectItemV1`](../modern/game/extensions/scenario_commands_api.h#L16) | `const char* id; int32_t duration; int32_t initial, delay, recreate; int32_t self_owned` | —
结构 | [`YR_EffectCommandsV1`](../modern/game/extensions/scenario_commands_api.h#L22) | `uint32_t struct_size` | —
表成员 · 可选 | [`YR_EffectCommandsV1.attach`](../modern/game/extensions/scenario_commands_api.h#L25) | `int32_t (__cdecl *attach)(uint64_t token, const YR_TechnoRefV1* target, const YR_TechnoRefV1* source, const YR_EffectItemV1* items, uint32_t count, int32_t* applied)` | —
表成员 | [`YR_EffectCommandsV1.detach`](../modern/game/extensions/scenario_commands_api.h#L28) | `int32_t (__cdecl *detach)(uint64_t token, const YR_TechnoRefV1* target, int32_t filter, const char* const* ids, uint32_t count, int32_t* affected)` | —
表成员 | [`YR_EffectCommandsV1.transfer`](../modern/game/extensions/scenario_commands_api.h#L31) | `int32_t (__cdecl *transfer)(uint64_t token, const YR_TechnoRefV1* from, const YR_TechnoRefV1* to, int32_t* moved)` | —
枚举 | [`YR_VARIABLE_LOCAL`](../modern/game/extensions/scenario_commands_api.h#L35) | `enum { YR_VARIABLE_LOCAL = 0, YR_VARIABLE_GLOBAL = 1 }` | —
结构 | [`YR_ScenarioVariablesV1`](../modern/game/extensions/scenario_commands_api.h#L36) | `uint32_t struct_size` | —
表成员 | [`YR_ScenarioVariablesV1.read`](../modern/game/extensions/scenario_commands_api.h#L39) | `int32_t (__cdecl *read)(uint64_t token, int32_t scope, int32_t index, int32_t* out)` | —
表成员 | [`YR_ScenarioVariablesV1.write`](../modern/game/extensions/scenario_commands_api.h#L40) | `int32_t (__cdecl *write)(uint64_t token, int32_t scope, int32_t index, int32_t value)` | —
枚举 | [`YR_VARIABLE_MISSING`](../modern/game/extensions/scenario_commands_api.h#L53) | `enum { YR_VARIABLE_MISSING=2 }` | [D181](../modern/YRPP-X64-SDK.md?plain=1#L137)
结构 | [`YR_ScenarioUpsertV1`](../modern/game/extensions/scenario_commands_api.h#L54) | `YR_ScenarioVariablesV1 base` | [D181](../modern/YRPP-X64-SDK.md?plain=1#L137)
表成员 | [`YR_ScenarioUpsertV1.get_or_zero`](../modern/game/extensions/scenario_commands_api.h#L56) | `int32_t (__cdecl *get_or_zero)(uint64_t token,int32_t scope,int32_t index,int32_t* out)` | —
表成员 | [`YR_ScenarioUpsertV1.put`](../modern/game/extensions/scenario_commands_api.h#L57) | `int32_t (__cdecl *put)(uint64_t token,int32_t scope,int32_t index,int32_t value)` | —

### 对局显示、资金文本与选择 · [scenario_display.h](../modern/game/extensions/scenario_display.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_ScenarioDisplayV1`](../modern/game/extensions/scenario_display.h#L9) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_ScenarioDisplayV1.configure`](../modern/game/extensions/scenario_display.h#L13) | `void (__cdecl *configure)(void*, const YR_SidebarConfigV2*)` | —
结构 | [`YR_ObserverTipV1`](../modern/game/extensions/scenario_display.h#L17) | `const wchar_t *name, *description, *cost_label, *time_label, *power_label; int32_t cost, seconds, power` | —
结构 | [`YR_ObserverTipTextV1`](../modern/game/extensions/scenario_display.h#L21) | `wchar_t text[2048]` | —
结构 | [`YR_ScenarioObserverV1`](../modern/game/extensions/scenario_display.h#L22) | `YR_ScenarioDisplayV1 base` | —
表成员 | [`YR_ScenarioObserverV1.observer_tip`](../modern/game/extensions/scenario_display.h#L25) | `int32_t (__cdecl *observer_tip)(const YR_ObserverTipV1*, YR_ObserverTipTextV1*)` | —
结构 | [`YR_CreditTextV1`](../modern/game/extensions/scenario_display.h#L27) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_CreditTextV1.format`](../modern/game/extensions/scenario_display.h#L31) | `int32_t (__cdecl *format)(void*, int32_t amount, wchar_t* output, uint32_t capacity)` | —
结构 | [`YR_SelectionV1`](../modern/game/extensions/scenario_display.h#L33) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_SelectionV1.configure_type`](../modern/game/extensions/scenario_display.h#L37) | `void (__cdecl *configure_type)(void*, const YR_SidebarConfigV2*, const char* type)` | —
表成员 | [`YR_SelectionV1.deny`](../modern/game/extensions/scenario_display.h#L38) | `int32_t (__cdecl *deny)(void*, const char* type, int32_t zero_foundation)` | —

### 选中栏 · [selected_display_api.h](../modern/game/extensions/selected_display_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`PhobosSelectedOptions`](../modern/game/extensions/selected_display_api.h#L6) | `int32_t enabled, expand, maxCameos, ingameTimer; char panel[128], emblem[128], bottom[128], main[128], toggle[128], palette[128]; char protocol[128], protocolPalette[128]` | —
枚举 | [`PH_VALUE_NONE`](../modern/game/extensions/selected_display_api.h#L11) | `enum { PH_VALUE_NONE, PH_VALUE_HP, PH_VALUE_AMMO, PH_VALUE_PASSENGERS, PH_VALUE_STORAGE, PH_VALUE_MIND_CONTROL, PH_VALUE_SPAWNS, PH_VALUE_EXPERIENCE, PH_VALUE_OCCUPANTS, PH_VALUE_GATTLING_STAGE, PH_VALUE_ROF, PH_VALUE_RELOAD, PH_VALUE_SPAWN_TIMER, PH_VALUE_GATTLING_TIMER, PH_VALUE_CASH, PH_VALUE_SUPER, PH_VALUE_IRON, PH_VALUE_TEMPORAL, PH_VALUE_FACTORY }` | —
枚举 | [`PH_SELECTED_ART`](../modern/game/extensions/selected_display_api.h#L17) | `enum { PH_SELECTED_ART = YR_INI_ART }` | [D078](../modern/PHOBOS-EXTENSION.md?plain=1#L275)
结构 | [`PhobosSelectedLine`](../modern/game/extensions/selected_display_api.h#L18) | `int32_t value, divisor; uint32_t color` | —
结构 | [`PhobosSelectedType`](../modern/game/extensions/selected_display_api.h#L22) | `char group[64]; PhobosSelectedLine upper, below` | —
结构 | [`PhobosSelectedDetails`](../modern/game/extensions/selected_display_api.h#L26) | `PhobosSelectedType fields; int32_t upperIndex, belowIndex, cameoIndex, cameoValue; char selectedPCX[128]` | —
结构 | [`PhobosSelectedView`](../modern/game/extensions/selected_display_api.h#L31) | `int32_t width, height, selected, groups, start, observer; int32_t panelWidth, hasMain, hasEmblem, hasToggle; int32_t protocolWidth, protocolHeight` | —
结构 | [`PhobosSelectedLayout`](../modern/game/extensions/selected_display_api.h#L36) | `int32_t bottom, width, height, footer, toggleX, extra, panel, multi; int32_t grouped, first, visible, lastStart, protocolX, protocolY` | —
枚举 | [`PH_OUTSIDE`](../modern/game/extensions/selected_display_api.h#L40) | `enum { PH_OUTSIDE, PH_BACKGROUND, PH_TOGGLE, PH_EXPAND, PH_LEFT, PH_RIGHT, PH_PROTOCOL, PH_CAMEO = 16 }` | —
结构 | [`PhobosSelectedV1`](../modern/game/extensions/selected_display_api.h#L42) | `PhobosSelectedV1` | [D139](../modern/YRPP-X64-AUDIT.md?plain=1#L50)
表成员 | [`PhobosSelectedV1.configure`](../modern/game/extensions/selected_display_api.h#L43) | `void (__cdecl *configure)(const YR_SidebarConfigV2*, PhobosSelectedOptions*)` | —
表成员 | [`PhobosSelectedV1.type`](../modern/game/extensions/selected_display_api.h#L44) | `void (__cdecl *type)(const YR_SidebarConfigV2*, const char*, PhobosSelectedType*)` | —
表成员 | [`PhobosSelectedV1.layout`](../modern/game/extensions/selected_display_api.h#L45) | `void (__cdecl *layout)(const PhobosSelectedOptions*, const PhobosSelectedView*, PhobosSelectedLayout*)` | —
表成员 | [`PhobosSelectedV1.hit`](../modern/game/extensions/selected_display_api.h#L46) | `int32_t (__cdecl *hit)(const PhobosSelectedView*, const PhobosSelectedLayout*, int32_t x, int32_t y)` | —
表成员 | [`PhobosSelectedV1.pick`](../modern/game/extensions/selected_display_api.h#L48) | `int32_t (__cdecl *pick)(int32_t count, uint32_t frame, int32_t shift)` | —
表成员 · 可选 | [`PhobosSelectedV1.details`](../modern/game/extensions/selected_display_api.h#L50) | `void (__cdecl *details)(const YR_SidebarConfigV2*, const char* type, const char* image, PhobosSelectedDetails*)` | —

### selection_art · [selection_art.h](../modern/game/extensions/selection_art.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_B_VISIBLE_ART_LAYERED`](../modern/game/extensions/selection_art.h#L7) | `enum { YR_B_VISIBLE_ART_LAYERED=0x10000\|YR_B_VISIBLE_ART, YR_B_SELECTION_BEFORE=0x40000000 }` | [D188](../modern/YRPP-X64-SDK.md?plain=1#L196)
结构 | [`YR_BSelectionArtV1`](../modern/game/extensions/selection_art.h#L11) | `YR_BVisibleArtV1 base; int32_t ground_valid,ground_x,ground_y,airborne` | —
辅助回调 | [`YR_BSelectionArtV1.line`](../modern/game/extensions/selection_art.h#L14) | `int32_t (__cdecl *line)(int32_t x,int32_t y,int32_t end_x,int32_t end_y,uint32_t rgb,int32_t dashed)` | —

### 载员逃生与击杀经验 · [settlement_api.h](../modern/game/extensions/settlement_api.h)

引用本头文件的章节　[D016](../modern/COMMON-API.md?plain=1#L95) [D049](../modern/EXTENSION-WORK.md?plain=1#L117)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
常量 | [`YR_SETTLEMENT_PROVIDER_PREFIX`](../modern/game/extensions/settlement_api.h#L19) | `YR_SETTLEMENT_PROVIDER_PREFIX "yr.settlement."` | —
结构 | [`YR_EscapeInputV1`](../modern/game/extensions/settlement_api.h#L24) | `uint32_t struct_size; int32_t carrier_rank, passenger_rank, native_percent; const char* carrier_type; const char* passenger_type` | [D057](../modern/EXTENSION-WORK.md?plain=1#L286)
结构 | [`YR_ExperienceInputV1`](../modern/game/extensions/settlement_api.h#L30) | `uint32_t struct_size; int32_t victim_rank, killer_rank, weighted_points; const char* victim_type; const char* killer_type` | [D057](../modern/EXTENSION-WORK.md?plain=1#L286)
结构 | [`YR_SettlementEventsV1`](../modern/game/extensions/settlement_api.h#L36) | `uint32_t struct_size` | [D057](../modern/EXTENSION-WORK.md?plain=1#L286)
表成员 | [`YR_SettlementEventsV1.try_escape`](../modern/game/extensions/settlement_api.h#L38) | `int32_t (__cdecl *try_escape)(const YR_EscapeInputV1*)` | [D057](../modern/EXTENSION-WORK.md?plain=1#L286)
表成员 | [`YR_SettlementEventsV1.price_experience`](../modern/game/extensions/settlement_api.h#L39) | `int32_t (__cdecl *price_experience)(const YR_ExperienceInputV1*)` | [D057](../modern/EXTENSION-WORK.md?plain=1#L286)

### 护盾与伤害吸收 · [shield_policy.h](../modern/game/extensions/shield_policy.h)

引用本头文件的章节　[D011](../modern/COMMON-API.md?plain=1#L29)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_ShieldRuleV1`](../modern/game/extensions/shield_policy.h#L7) | `char name[128]; int32_t maximum,initial,heal,interval,respawn,delay; int32_t absorb,pass,discard,restart,offset` | —
结构 | [`YR_ShieldPolicyV1`](../modern/game/extensions/shield_policy.h#L12) | `uint32_t struct_size` | —
表成员 | [`YR_ShieldPolicyV1.begin`](../modern/game/extensions/shield_policy.h#L16) | `int32_t (__cdecl *begin)(const YR_SidebarConfigV2*,YR_ListEntriesV1)` | —
表成员 | [`YR_ShieldPolicyV1.bind`](../modern/game/extensions/shield_policy.h#L17) | `int32_t (__cdecl *bind)(const YR_SidebarConfigV2*,const char* type,YR_ShieldRuleV1*)` | —

### 模拟随机数与延后捕获 · [simulation_api.h](../modern/game/extensions/simulation_api.h)

引用本头文件的章节　[D040](../modern/EXTENSION-PORTING.md?plain=1#L26) [D042](../modern/EXTENSION-PORTING.md?plain=1#L223) [D058](../modern/EXTENSION-WORK.md?plain=1#L300) [D079](../modern/PHOBOS-EXTENSION.md?plain=1#L289) [D144](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L1802) [D168](../modern/YRPP-X64-S0.md?plain=1#L41)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_SIM_DENIED`](../modern/game/extensions/simulation_api.h#L11) | `enum { YR_SIM_DENIED = 0, YR_SIM_SAMPLED = 1, YR_SIM_QUEUED = 2, YR_SIM_BAD_ARGUMENT = -1, YR_SIM_EXPIRED = -2, YR_SIM_REJECTED = -3, YR_SIM_QUEUE_FULL = -4 }` | [D202](../modern/YRPP-X64-SDK.md?plain=1#L372)
结构 | [`YR_SimulationV1`](../modern/game/extensions/simulation_api.h#L21) | `uint32_t struct_size` | —
表成员 | [`YR_SimulationV1.random_range`](../modern/game/extensions/simulation_api.h#L26) | `int32_t (__cdecl *random_range)(uint64_t token, int32_t low, int32_t high, int32_t* out)` | —
表成员 | [`YR_SimulationV1.defer_capture`](../modern/game/extensions/simulation_api.h#L30) | `int32_t (__cdecl *defer_capture)(uint64_t token, const YR_TechnoRefV1* subject, int32_t destination_slot, int32_t destination_id, int32_t announce)` | —
回调类型 | [`YR_SimulationCallbackV1`](../modern/game/extensions/simulation_api.h#L34) | `typedef void (__cdecl *YR_SimulationCallbackV1)(void* context, uint64_t token)` | —

### 工地、AI 与效果 · [site_policy.h](../modern/game/extensions/site_policy.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_SitePolicyV1`](../modern/game/extensions/site_policy.h#L6) | `uint32_t struct_size` | —
表成员 | [`YR_SitePolicyV1.reset`](../modern/game/extensions/site_policy.h#L8) | `void (__cdecl *reset)()` | —
表成员 | [`YR_SitePolicyV1.keep_empty`](../modern/game/extensions/site_policy.h#L9) | `int32_t (__cdecl *keep_empty)(const char*)` | —
表成员 | [`YR_SitePolicyV1.configure`](../modern/game/extensions/site_policy.h#L10) | `void (__cdecl *configure)(const YR_SidebarConfigV2*,YR_RangeHas,YR_RangeFind,int32_t is_side,int32_t index,const char* name)` | —
表成员 | [`YR_SitePolicyV1.enabled`](../modern/game/extensions/site_policy.h#L11) | `int32_t (__cdecl *enabled)(int32_t side,int32_t building)` | —
枚举 | [`YR_SITE_SIDEBAR`](../modern/game/extensions/site_policy.h#L16) | `enum { YR_SITE_SIDEBAR=1, YR_SITE_BUILDING=2 }` | —
结构 | [`YR_SiteDisplayV1`](../modern/game/extensions/site_policy.h#L17) | `uint32_t struct_size` | —
表成员 | [`YR_SiteDisplayV1.flags`](../modern/game/extensions/site_policy.h#L19) | `uint32_t (__cdecl *flags)(int32_t building)` | —
结构 | [`YR_SiteAIV1`](../modern/game/extensions/site_policy.h#L24) | `uint32_t struct_size` | —
表成员 | [`YR_SiteAIV1.enabled`](../modern/game/extensions/site_policy.h#L26) | `int32_t (__cdecl *enabled)(int32_t side,int32_t building)` | —
枚举 | [`YR_SITE_DEATH_WEAPON`](../modern/game/extensions/site_policy.h#L31) | `enum { YR_SITE_DEATH_WEAPON=1, YR_SITE_CONTINUOUS_PARTICLES=2 }` | —
结构 | [`YR_SiteEffectsV1`](../modern/game/extensions/site_policy.h#L32) | `uint32_t struct_size` | —
表成员 | [`YR_SiteEffectsV1.flags`](../modern/game/extensions/site_policy.h#L34) | `uint32_t (__cdecl *flags)(int32_t building)` | —

### stance_api · [stance_api.h](../modern/game/extensions/stance_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_StanceV1`](../modern/game/extensions/stance_api.h#L9) | `uint32_t struct_size,abi_version` | —
表成员 | [`YR_StanceV1.selection`](../modern/game/extensions/stance_api.h#L13) | `int32_t (__cdecl *selection)(int32_t mode)` | —
表成员 | [`YR_StanceV1.apply`](../modern/game/extensions/stance_api.h#L15) | `int32_t (__cdecl *apply)(uint64_t,const YR_TechnoRefV1*,int32_t owner,int32_t mode,int32_t desired)` | —
表成员 | [`YR_StanceV1.read`](../modern/game/extensions/stance_api.h#L16) | `int32_t (__cdecl *read)(const YR_TechnoRefV1*)` | —

### 地图发射超武 · [strike_api.h](../modern/game/extensions/strike_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
常量 | [`PH_STRIKE_VALID`](../modern/game/extensions/strike_api.h#L6) | `PH_STRIKE_VALID 1` | —
常量 | [`PH_STRIKE_NEUTRAL`](../modern/game/extensions/strike_api.h#L7) | `PH_STRIKE_NEUTRAL 2` | —
常量 | [`PH_STRIKE_HUMAN`](../modern/game/extensions/strike_api.h#L8) | `PH_STRIKE_HUMAN 4` | —
常量 | [`PH_STRIKE_DEFEATED`](../modern/game/extensions/strike_api.h#L9) | `PH_STRIKE_DEFEATED 8` | —
常量 | [`PH_STRIKE_OBSERVER`](../modern/game/extensions/strike_api.h#L10) | `PH_STRIKE_OBSERVER 16` | —
结构 | [`PH_StrikePlan`](../modern/game/extensions/strike_api.h#L16) | `int32_t slot, x, y` | —
结构 | [`PH_StrikeOps`](../modern/game/extensions/strike_api.h#L20) | `void* context; int32_t house_count, weapon_count, sum_min, sum_max, diff_min, diff_max` | —
辅助回调 | [`PH_StrikeOps.resolve`](../modern/game/extensions/strike_api.h#L24) | `int32_t (__cdecl *resolve)(void*, int32_t house)` | —
辅助回调 | [`PH_StrikeOps.traits`](../modern/game/extensions/strike_api.h#L26) | `int32_t (__cdecl *traits)(void*, int32_t slot)` | —
辅助回调 | [`PH_StrikeOps.waypoint`](../modern/game/extensions/strike_api.h#L28) | `int32_t (__cdecl *waypoint)(void*, int32_t index, int32_t* x, int32_t* y)` | —
辅助回调 | [`PH_StrikeOps.random`](../modern/game/extensions/strike_api.h#L30) | `int32_t (__cdecl *random)(void*, int32_t low, int32_t high, int32_t* out)` | —
结构 | [`PhobosMapStrikeV1`](../modern/game/extensions/strike_api.h#L33) | `uint32_t struct_size, semantics` | —
表成员 | [`PhobosMapStrikeV1.plan`](../modern/game/extensions/strike_api.h#L36) | `int32_t (__cdecl *plan)(const PH_StrikeOps*, int32_t id, int32_t weapon, int32_t house, int32_t x, int32_t y, PH_StrikePlan* result)` | —

### 超武操作分类 · [super_action.h](../modern/game/extensions/super_action.h)

引用本头文件的章节　[D016](../modern/COMMON-API.md?plain=1#L95)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_SUPER_NATIVE`](../modern/game/extensions/super_action.h#L9) | `enum { YR_SUPER_NATIVE = 0, YR_SUPER_SAVE = 1 }` | —
结构 | [`YR_SuperActionV1`](../modern/game/extensions/super_action.h#L10) | `uint32_t struct_size` | —
表成员 | [`YR_SuperActionV1.action`](../modern/game/extensions/super_action.h#L14) | `int32_t (__cdecl *action)(const YR_SidebarConfigV2*, const char*, YR_EntryExistsV1)` | —
枚举 | [`YR_AIR_HEADING`](../modern/game/extensions/super_action.h#L16) | `enum { YR_AIR_HEADING=1,YR_AIR_LINE=2 }` | —
结构 | [`YR_AirRouteV1`](../modern/game/extensions/super_action.h#L17) | `uint32_t struct_size, mode; int32_t cross, spacing, cross_distance, drag` | —
结构 | [`YR_SuperRouteV1`](../modern/game/extensions/super_action.h#L21) | `YR_SuperActionV1 base` | —
表成员 | [`YR_SuperRouteV1.air_route`](../modern/game/extensions/super_action.h#L24) | `int32_t (__cdecl *air_route)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,YR_AirRouteV1*)` | —

### 超武侧栏 · [sw_sidebar_api.h](../modern/game/extensions/sw_sidebar_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`PhobosSWOptionsV1`](../modern/game/extensions/sw_sidebar_api.h#L9) | `int32_t enabled, allow_by_default, threshold; int32_t pyramid, interval, offset, height, rows, columns; int32_t toggle_key, fire_keys` | —
结构 | [`PhobosSWArtV1`](../modern/game/extensions/sw_sidebar_api.h#L14) | `char top[128], center[128], bottom[128], on[128], off[128]` | —
结构 | [`PhobosSWItemV1`](../modern/game/extensions/sw_sidebar_api.h#L17) | `int32_t index, priority, recharge; const wchar_t* name; int32_t column, row, x, y` | —
结构 | [`PhobosSWBarV1`](../modern/game/extensions/sw_sidebar_api.h#L22) | `PhobosSWBarV1` | [D139](../modern/YRPP-X64-AUDIT.md?plain=1#L50)
表成员 | [`PhobosSWBarV1.configure`](../modern/game/extensions/sw_sidebar_api.h#L23) | `void (__cdecl *configure)(const YR_SidebarConfigV2*, PhobosSWOptionsV1*)` | —
表成员 | [`PhobosSWBarV1.skin`](../modern/game/extensions/sw_sidebar_api.h#L24) | `void (__cdecl *skin)(const YR_SidebarConfigV2*, PhobosSWArtV1*)` | —
表成员 | [`PhobosSWBarV1.eligible`](../modern/game/extensions/sw_sidebar_api.h#L25) | `int32_t (__cdecl *eligible)(const YR_SidebarConfigV2*, const PhobosSWOptionsV1*, const char* country, const char* type, int32_t* priority)` | —
表成员 | [`PhobosSWBarV1.layout`](../modern/game/extensions/sw_sidebar_api.h#L28) | `int32_t (__cdecl *layout)(const PhobosSWOptionsV1*, int32_t width, int32_t height, PhobosSWItemV1* items, int32_t count)` | —
C 声明 | [`PhobosSWBarAPI`](../modern/game/extensions/sw_sidebar_api.h#L32) | `const void* PhobosSWBarAPI(void)` | —
C 声明 | [`PhobosSWBarAPISize`](../modern/game/extensions/sw_sidebar_api.h#L33) | `uint32_t PhobosSWBarAPISize(void)` | —

### 联机和录像共享规则 · [synced_rules.h](../modern/game/extensions/synced_rules.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_SyncedRulesV1`](../modern/game/extensions/synced_rules.h#L14) | `uint32_t struct_size, reserved; uint64_t provider, configuration; const YR_CounterPolicyV1* counters; const YR_ObservationPolicyV1* observation; const YR_UnitPolicyV1* units` | —
表成员 | [`YR_SyncedRulesV1.configure`](../modern/game/extensions/synced_rules.h#L21) | `void (__cdecl *configure)(const YR_SidebarConfigV2*,const char*,YR_EntryExistsV1,YR_ListEntriesV1)` | —

### 视角与缩放 · [tactical_zoom.h](../modern/game/extensions/tactical_zoom.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_ZoomInputV1`](../modern/game/extensions/tactical_zoom.h#L13) | `int32_t width, height; int32_t minimum, maximum, target; int32_t wheel_delta, control, reset` | —
结构 | [`YR_ZoomDecisionV1`](../modern/game/extensions/tactical_zoom.h#L18) | `int32_t percent, duration_ms, smooth_downscale` | —
结构 | [`YR_TacticalZoomV1`](../modern/game/extensions/tactical_zoom.h#L21) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_TacticalZoomV1.request`](../modern/game/extensions/tactical_zoom.h#L26) | `int32_t (__cdecl *request)(void*, const YR_ZoomInputV1*, YR_ZoomDecisionV1*)` | —
表成员 | [`YR_TacticalZoomV1.message`](../modern/game/extensions/tactical_zoom.h#L28) | `int32_t (__cdecl *message)(void*, int32_t percent, wchar_t* output, uint32_t capacity)` | —
结构 | [`YR_CameraActionV1`](../modern/game/extensions/tactical_zoom.h#L32) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_CameraActionV1.cut`](../modern/game/extensions/tactical_zoom.h#L35) | `int32_t (__cdecl *cut)(void*, int32_t action, int32_t param3, const YR_ZoomInputV1*, YR_ZoomDecisionV1*)` | —
结构 | [`YR_FixedViewV1`](../modern/game/extensions/tactical_zoom.h#L39) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_FixedViewV1.plan`](../modern/game/extensions/tactical_zoom.h#L42) | `int32_t (__cdecl *plan)(void*, int32_t action, int32_t width, int32_t height, int32_t waypoint)` | —
表成员 | [`YR_FixedViewV1.accept`](../modern/game/extensions/tactical_zoom.h#L43) | `void (__cdecl *accept)(void*)` | —

### 超时空小队 · [team_chrono_api.h](../modern/game/extensions/team_chrono_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`PH_CHRONO_SKIP`](../modern/game/extensions/team_chrono_api.h#L7) | `enum { PH_CHRONO_SKIP, PH_CHRONO_WAIT, PH_CHRONO_LAUNCH }` | —
结构 | [`PH_ChronoRequestV1`](../modern/game/extensions/team_chrono_api.h#L8) | `int32_t ready, remaining, duration; float minimum_charge; int32_t safe_distance, extra_distance; int32_t home_x, home_y, enemy_x, enemy_y` | —
结构 | [`PhobosTeamChronoV1`](../modern/game/extensions/team_chrono_api.h#L14) | `uint32_t struct_size, semantics` | —
表成员 | [`PhobosTeamChronoV1.plan`](../modern/game/extensions/team_chrono_api.h#L18) | `int32_t (__cdecl *plan)(const PH_ChronoRequestV1*, int32_t* x, int32_t* y)` | —

### 小队战斗 · [team_combat_api.h](../modern/game/extensions/team_combat_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`PH_COMBAT_NONE`](../modern/game/extensions/team_combat_api.h#L6) | `enum { PH_COMBAT_NONE, PH_COMBAT_ATTACK, PH_COMBAT_MOVE, PH_COMBAT_WAIT, PH_COMBAT_DISTANCE, PH_COMBAT_END_MODE, PH_COMBAT_REWARD, PH_COMBAT_ENEMY }` | —
结构 | [`PH_CombatPlanV1`](../modern/game/extensions/team_combat_api.h#L8) | `int32_t kind, value, friendly, list, random, single, farther, threat` | —
结构 | [`PH_CombatTargetV1`](../modern/game/extensions/team_combat_api.h#L11) | `int32_t distance, risk, health, maximum, estimated, vhp; double special, enemy_bonus` | —
结构 | [`PhobosTeamCombatV1`](../modern/game/extensions/team_combat_api.h#L15) | `uint32_t struct_size, semantics` | —
表成员 | [`PhobosTeamCombatV1.plan`](../modern/game/extensions/team_combat_api.h#L17) | `int32_t (__cdecl *plan)(int32_t id, int32_t argument, PH_CombatPlanV1*)` | —
表成员 | [`PhobosTeamCombatV1.score`](../modern/game/extensions/team_combat_api.h#L19) | `double (__cdecl *score)(const PH_CombatPlanV1*,const PH_CombatTargetV1*)` | —

### team_decisions_api · [team_decisions_api.h](../modern/game/extensions/team_decisions_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`PH_TeamSettingsV1`](../modern/game/extensions/team_decisions_api.h#L8) | `int32_t extended_stray,scheduler,retarget,review_interval,hold,assault_period,assault_budget; double risk,improvement; int32_t search_radius,scan_budget,pair_budget,order_budget,horizon; int32_t threat_radius` | —
结构 | [`PH_PatrolV1`](../modern/game/extensions/team_decisions_api.h#L14) | `int32_t mask,list,mode,allies,attackable` | —
结构 | [`PH_ScheduleRulesV1`](../modern/game/extensions/team_decisions_api.h#L15) | `int32_t group,priority,maximum,timeout,map_roles` | —
结构 | [`PH_PreparationV1`](../modern/game/extensions/team_decisions_api.h#L16) | `int32_t origin,created,frame,timeout,total,required,launched,full,forced,dirty,cancelling,released` | —
结构 | [`PH_ExchangeV1`](../modern/game/extensions/team_decisions_api.h#L19) | `double reward,loss,travel,dps,health; int32_t known,eligible,in_range` | —
结构 | [`PhobosTeamDecisionsV1`](../modern/game/extensions/team_decisions_api.h#L23) | `uint32_t struct_size,semantics` | —
表成员 | [`PhobosTeamDecisionsV1.settings`](../modern/game/extensions/team_decisions_api.h#L25) | `int32_t (__cdecl *settings)(const YR_SidebarConfigV2*,PH_TeamSettingsV1*)` | —
表成员 | [`PhobosTeamDecisionsV1.trigger`](../modern/game/extensions/team_decisions_api.h#L26) | `int32_t (__cdecl *trigger)(const YR_SidebarConfigV2*,const char*,PH_ScheduleRulesV1*)` | —
表成员 | [`PhobosTeamDecisionsV1.patrol`](../modern/game/extensions/team_decisions_api.h#L27) | `int32_t (__cdecl *patrol)(int32_t,PH_PatrolV1*)` | —
表成员 | [`PhobosTeamDecisionsV1.close`](../modern/game/extensions/team_decisions_api.h#L28) | `int32_t (__cdecl *close)(int32_t moving,int32_t cell,int32_t stray,int32_t distance, void*,int32_t (__cdecl *occupied)(void*,int32_t))` | —
表成员 | [`PhobosTeamDecisionsV1.timeout`](../modern/game/extensions/team_decisions_api.h#L31) | `int32_t (__cdecl *timeout)(const PH_PreparationV1*)` | —
表成员 | [`PhobosTeamDecisionsV1.review`](../modern/game/extensions/team_decisions_api.h#L33) | `int32_t (__cdecl *review)(const PH_ExchangeV1*,const PH_ExchangeV1*,double cost,double risk, double improvement,int32_t elapsed,int32_t hold,double target_moved,double leader_moved)` | —

### 脚本流程 · [team_flow_api.h](../modern/game/extensions/team_flow_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`PH_FLOW_PASS`](../modern/game/extensions/team_flow_api.h#L6) | `enum { PH_FLOW_PASS, PH_FLOW_TIMER, PH_FLOW_SKIP, PH_FLOW_CALL, PH_FLOW_RETURN, PH_FLOW_WEIGHT, PH_FLOW_CLEAR_SUCCESS }` | —
结构 | [`PH_FlowInputV1`](../modern/game/extensions/team_flow_api.h#L8) | `int32_t id, argument, choices; double success_delta, failure_delta; void* context` | —
辅助回调 | [`PH_FlowInputV1.draw`](../modern/game/extensions/team_flow_api.h#L12) | `int32_t (__cdecl *draw)(void*, int32_t low, int32_t high)` | —
结构 | [`PH_FlowActionV1`](../modern/game/extensions/team_flow_api.h#L14) | `int32_t parameter; double delta` | —
结构 | [`PhobosTeamFlowV1`](../modern/game/extensions/team_flow_api.h#L18) | `uint32_t struct_size, semantics` | —
表成员 | [`PhobosTeamFlowV1.decide`](../modern/game/extensions/team_flow_api.h#L20) | `int32_t (__cdecl *decide)(const PH_FlowInputV1*, PH_FlowActionV1*)` | —

### 小队装载与运输机登机 · [team_load_api.h](../modern/game/extensions/team_load_api.h)

引用本头文件的章节　[D058](../modern/EXTENSION-WORK.md?plain=1#L300)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_BOARD_DECLINED`](../modern/game/extensions/team_load_api.h#L13) | `enum { YR_BOARD_DECLINED = -1, YR_BOARD_NATIVE = 0, YR_BOARD_PENDING = 1 }` | —
结构 | [`YR_CarryallBoardingV1`](../modern/game/extensions/team_load_api.h#L14) | `uint32_t struct_size, semantics` | —
表成员 | [`YR_CarryallBoardingV1.request`](../modern/game/extensions/team_load_api.h#L18) | `int32_t (__cdecl *request)(const YR_TechnoRefV1* carrier, const YR_TechnoRefV1* rider)` | —
结构 | [`PH_LoadCarrierV1`](../modern/game/extensions/team_load_api.h#L21) | `double size_limit; int32_t remaining, airborne` | —
结构 | [`PH_LoadRiderV1`](../modern/game/extensions/team_load_api.h#L25) | `double size; int32_t entering, aircraft` | —
结构 | [`PH_LoadOpsV1`](../modern/game/extensions/team_load_api.h#L33) | `void* context` | —
辅助回调 | [`PH_LoadOpsV1.next_carrier`](../modern/game/extensions/team_load_api.h#L35) | `int32_t (__cdecl *next_carrier)(void*, PH_LoadCarrierV1*)` | —
辅助回调 | [`PH_LoadOpsV1.next_rider`](../modern/game/extensions/team_load_api.h#L36) | `int32_t (__cdecl *next_rider)(void*, PH_LoadRiderV1*)` | —
辅助回调 · 可选 | [`PH_LoadOpsV1.boarding`](../modern/game/extensions/team_load_api.h#L37) | `int32_t (__cdecl *boarding)(void*)` | —
辅助回调 | [`PH_LoadOpsV1.enter`](../modern/game/extensions/team_load_api.h#L38) | `void (__cdecl *enter)(void*)` | —
结构 | [`PhobosTeamLoadV1`](../modern/game/extensions/team_load_api.h#L40) | `uint32_t struct_size, semantics` | —
表成员 | [`PhobosTeamLoadV1.step`](../modern/game/extensions/team_load_api.h#L42) | `int32_t (__cdecl *step)(const PH_LoadOpsV1*)` | —

### 小队命令 · [team_orders_api.h](../modern/game/extensions/team_orders_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`PH_ORDER_AREA`](../modern/game/extensions/team_orders_api.h#L7) | `enum { PH_ORDER_AREA, PH_ORDER_RETURN, PH_ORDER_SELECT, PH_ORDER_HOLD, PH_ORDER_FOLLOW }` | —
结构 | [`PH_OrderMemberV1`](../modern/game/extensions/team_orders_api.h#L8) | `int32_t ammo, capacity, self_reload, aircraft, airport_bound; int32_t leadership, initiated, leader, nearby, attacking` | —
结构 | [`PH_OrderOpsV1`](../modern/game/extensions/team_orders_api.h#L15) | `void* context` | —
辅助回调 | [`PH_OrderOpsV1.next`](../modern/game/extensions/team_orders_api.h#L17) | `int32_t (__cdecl *next)(void*, int32_t rewind, PH_OrderMemberV1*)` | —
辅助回调 | [`PH_OrderOpsV1.issue`](../modern/game/extensions/team_orders_api.h#L18) | `void (__cdecl *issue)(void*, int32_t order)` | —
结构 | [`PhobosTeamOrdersV1`](../modern/game/extensions/team_orders_api.h#L20) | `uint32_t struct_size, semantics` | —
表成员 | [`PhobosTeamOrdersV1.step`](../modern/game/extensions/team_orders_api.h#L23) | `int32_t (__cdecl *step)(const PH_OrderOpsV1*, int32_t id, int32_t argument, int32_t first, int32_t remaining, int32_t* delay)` | —

### 工程师突袭 · [team_raid_api.h](../modern/game/extensions/team_raid_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`PH_RaidPlanV1`](../modern/game/extensions/team_raid_api.h#L6) | `int32_t radius, budget; uint32_t next_review` | —
枚举 | [`PH_RAID_DONE`](../modern/game/extensions/team_raid_api.h#L10) | `enum { PH_RAID_DONE, PH_RAID_SLEEP, PH_RAID_REVIEW }` | —
结构 | [`PhobosTeamRaidV1`](../modern/game/extensions/team_raid_api.h#L11) | `uint32_t struct_size, semantics` | —
表成员 | [`PhobosTeamRaidV1.review`](../modern/game/extensions/team_raid_api.h#L13) | `int32_t (__cdecl *review)(int32_t capture,uint32_t elapsed,uint32_t next_review,PH_RaidPlanV1*)` | —
表成员 | [`PhobosTeamRaidV1.rank`](../modern/game/extensions/team_raid_api.h#L15) | `int32_t (__cdecl *rank)(int32_t to_base,int32_t to_leader)` | —

### 小队维修 · [team_repair_api.h](../modern/game/extensions/team_repair_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`PH_RepairSiteV1`](../modern/game/extensions/team_repair_api.h#L14) | `int32_t repairable, warping, selling; int32_t bridge_hut, broken_bridge; int32_t damaged, restorable_rubble, civilian_garrison` | —
结构 | [`PhobosTeamRepairV1`](../modern/game/extensions/team_repair_api.h#L20) | `uint32_t struct_size, semantics` | —
表成员 | [`PhobosTeamRepairV1.should_repair`](../modern/game/extensions/team_repair_api.h#L22) | `int32_t (__cdecl *should_repair)(const PH_RepairSiteV1*, int32_t allied)` | —

### 单位规则、战斗与箱子 · [techno_policy_api.h](../modern/game/extensions/techno_policy_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`PH_NO_MANUAL_MOVE`](../modern/game/extensions/techno_policy_api.h#L11) | `enum { PH_NO_MANUAL_MOVE = 1u, PH_NO_MANUAL_EJECT = 2u, PH_NO_AUTO_FIRE_AI = 4u, PH_DEPLOY_SKIP_PASSENGER_UNLOAD = 8u, PH_DEPLOY_NO_PASSENGER = 16u, PH_HAS_DROP_CRATE = 32u, PH_ALLOW_DEPLOY_CONTROLLED_MCV = 64u, PH_DISABLE_OVEROPTIMIZATION = 1u << 5, PH_NO_KILL = 128u, PH_ATTACK_MOVE_IGNORE_WEAPON_CHECK = 256u, PH_APPROACH_STOP_IN_RANGE = 1u << 13, PH_APPROACH_STOP_IN_RANGE_SET = 1u << 14, PH_BERZERK_TARGETING = 1u << 16, PH_BERZERK_TARGETING_SHIFT = 17, PH_BERZERK_TARGETING_MASK = 15u << PH_BERZERK_TARGETING_SHIFT, PH_CRATE_ONLY_ON_LAND = 1u << 21, PH_HEAL_BASE_NO_SCATTER = 1u << 22, PH_CRATE_OPTIONS = 1u << 23, PH_FREE_MCV = 1u << 24, PH_BURST_NO_DELAY = 1u << 25, PH_NO_REARM_UNDER_EMP = 1u << 26, PH_NO_REARM_TEMPORAL = 1u << 27, PH_NO_RELOAD_UNDER_EMP = 1u << 28, PH_NO_RELOAD_TEMPORAL = 1u << 29, PH_NO_REARM_UNDER_EMP_SET = 1u << 5, PH_NO_REARM_TEMPORAL_SET = 1u << 6, PH_NO_RELOAD_UNDER_EMP_SET = 1u << 7, PH_NO_RELOAD_TEMPORAL_SET = 1u << 15, PH_BUILDING_WAYPOINTS = 1u << 30, PH_CRATE_REROLL = 1u << 31, PH_ADJACENT_WALL_DAMAGE = 1u << 15, PH_ENGINEER_REPAIR = 1u << 9, PH_REPAIRED_SOUND_SET = 1u, PH_NO_KICK_OUT_PASSENGERS = 1u << 10, PH_ALLOW_DAMAGE_ON_SELF = 1u << 11, PH_HAS_IGNORE_FOR_BASE_CENTER = 1u << 12, PH_IGNORE_FOR_BASE_CENTER = 1u << 24, PH_AIRCRAFT_IS_A_LOANER_SET = 1u << 16, PH_AIRCRAFT_IS_A_LOANER = 1u << 17, PH_AUTO_TARGET_OWN_POSITION = 1u << 18, PH_AUTO_TARGET_OWN_POSITION_SELF = 1u << 19, PH_RATE_DOWN_RESET = 1u << 20, PH_FACTORY_PLANT_POWERED = 1u << 21, PH_ORE_PURIFIER_POWERED = 1u << 22, PH_CLONING_POWERED_OFF = 1u << 23, PH_POWER_PLANT_DAMAGE_FACTOR = 1u << 25, PH_TECHNO_CAP_ENGINEER_REPAIR = 1u << 7, PH_TECHNO_CAP_NO_KICK_OUT_PASSENGERS = 1u << 8, PH_TECHNO_CAP_ALLOW_DAMAGE_ON_SELF = 1u << 9, PH_TECHNO_CAP_IGNORE_FOR_BASE_CENTER = 1u << 10, PH_TECHNO_CAP_TARGETING_OPTIONS = 1u << 11, PH_TECHNO_CAP_COMBAT_TARGETING = 1u << 12, PH_TECHNO_CAP_FACILITY_POWER = 1u << 13, PH_TECHNO_CAP_CLONING_POWER = 1u << 14, PH_TECHNO_CAP_POWER_PLANT_DAMAGE = 1u << 15 }` | —
结构 | [`PhobosCrateOptionsV1`](../modern/game/extensions/techno_policy_api.h#L65) | `int32_t unitCrateVehicleCap; int32_t freeMcvCreditsThreshold` | [D106](../modern/PHOBOS-EXTENSION.md?plain=1#L715)
结构 | [`PhobosCrateRerollV1`](../modern/game/extensions/techno_policy_api.h#L69) | `uint32_t chanceBits` | [D110](../modern/PHOBOS-EXTENSION.md?plain=1#L753)
结构 | [`PhobosWallDamageV1`](../modern/game/extensions/techno_policy_api.h#L72) | `int32_t adjacentWallDamage` | [D111](../modern/PHOBOS-EXTENSION.md?plain=1#L765)
结构 | [`PhobosEngineerRepairV1`](../modern/game/extensions/techno_policy_api.h#L75) | `int32_t amount; int32_t repairedSound; uint32_t flags` | [D112](../modern/PHOBOS-EXTENSION.md?plain=1#L775)
结构 | [`PhobosPowerPlantDamageV1`](../modern/game/extensions/techno_policy_api.h#L80) | `uint32_t factorBits` | —
结构 | [`PhobosTechnoPolicyV1`](../modern/game/extensions/techno_policy_api.h#L83) | `uint32_t struct_size; uint32_t semantics; uint32_t capabilities` | —
表成员 | [`PhobosTechnoPolicyV1.configure_type`](../modern/game/extensions/techno_policy_api.h#L87) | `uint32_t (__cdecl *configure_type)(const YR_SidebarConfigV2*, int32_t kind, const char* section)` | —
表成员 · 可选 | [`PhobosTechnoPolicyV1.configure_global`](../modern/game/extensions/techno_policy_api.h#L89) | `uint32_t (__cdecl *configure_global)(const YR_SidebarConfigV2*)` | —
表成员 · 可选 | [`PhobosTechnoPolicyV1.configure_warhead`](../modern/game/extensions/techno_policy_api.h#L91) | `uint32_t (__cdecl *configure_warhead)(const YR_SidebarConfigV2*, const char* section)` | —
表成员 · 可选 | [`PhobosTechnoPolicyV1.configure_crates`](../modern/game/extensions/techno_policy_api.h#L93) | `uint32_t (__cdecl *configure_crates)(const YR_SidebarConfigV2*, PhobosCrateOptionsV1* options)` | —
表成员 · 可选 | [`PhobosTechnoPolicyV1.configure_weapon`](../modern/game/extensions/techno_policy_api.h#L95) | `uint32_t (__cdecl *configure_weapon)(const YR_SidebarConfigV2*, const char* section)` | —
表成员 · 可选 | [`PhobosTechnoPolicyV1.configure_timers`](../modern/game/extensions/techno_policy_api.h#L97) | `uint32_t (__cdecl *configure_timers)(const YR_SidebarConfigV2*, int32_t kind, const char* section)` | —
表成员 · 可选 | [`PhobosTechnoPolicyV1.configure_crate_reroll`](../modern/game/extensions/techno_policy_api.h#L99) | `uint32_t (__cdecl *configure_crate_reroll)(const YR_SidebarConfigV2*, const char* section, PhobosCrateRerollV1* chance)` | —
表成员 · 可选 | [`PhobosTechnoPolicyV1.configure_wall_damage`](../modern/game/extensions/techno_policy_api.h#L102) | `uint32_t (__cdecl *configure_wall_damage)(const YR_SidebarConfigV2*, PhobosWallDamageV1* value)` | —
表成员 · 可选 | [`PhobosTechnoPolicyV1.configure_engineer_repair`](../modern/game/extensions/techno_policy_api.h#L104) | `uint32_t (__cdecl *configure_engineer_repair)(const YR_SidebarConfigV2*, int32_t kind, const char* section, int32_t (__cdecl *find_sound)(const char*), PhobosEngineerRepairV1* value)` | —
表成员 · 可选 | [`PhobosTechnoPolicyV1.configure_power_plant_damage`](../modern/game/extensions/techno_policy_api.h#L109) | `uint32_t (__cdecl *configure_power_plant_damage)(const YR_SidebarConfigV2*, const char* section, PhobosPowerPlantDamageV1* value)` | —

### 对象、类型、效果摘要、所属方关系与分层地格 · [techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)

引用本头文件的章节　[D040](../modern/EXTENSION-PORTING.md?plain=1#L26) [D042](../modern/EXTENSION-PORTING.md?plain=1#L223) [D049](../modern/EXTENSION-WORK.md?plain=1#L117) [D058](../modern/EXTENSION-WORK.md?plain=1#L300) [D064](../modern/EXTENSION-WORK.md?plain=1#L391) [D075](../modern/PHOBOS-EXTENSION.md?plain=1#L202) [D078](../modern/PHOBOS-EXTENSION.md?plain=1#L275) [D079](../modern/PHOBOS-EXTENSION.md?plain=1#L289) [D137](../modern/YRPP-X64-AUDIT.md?plain=1#L33) [D144](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L1802) [D145](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2102) [D147](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2191) [D149](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2232) [D150](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2278) [D158](../modern/YRPP-X64-GAPS.md?plain=1#L11) [D165](../modern/YRPP-X64-PHASE1.md?plain=1#L40) [D168](../modern/YRPP-X64-S0.md?plain=1#L41)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_TECHNO_INFANTRY`](../modern/game/extensions/techno_ref_api.h#L17) | `enum { YR_TECHNO_INFANTRY = 0, YR_TECHNO_UNIT = 1, YR_TECHNO_AIRCRAFT = 2, YR_TECHNO_BUILDING = 3 }` | —
结构 | [`YR_TechnoRefV1`](../modern/game/extensions/techno_ref_api.h#L21) | `uint64_t generation, registration; int32_t id, kind` | —
枚举 | [`YR_TECHNO_OK`](../modern/game/extensions/techno_ref_api.h#L26) | `enum { YR_TECHNO_OK = 1, YR_TECHNO_LIMBO = 2, YR_TECHNO_INVALID = 0, YR_TECHNO_WRONG_PHASE = -1, YR_TECHNO_EXPIRED = -2, YR_TECHNO_INACTIVE = -3, YR_TECHNO_TYPE_CHANGED = -4 }` | [D078](../modern/PHOBOS-EXTENSION.md?plain=1#L275) [D145](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2102) [D197](../modern/YRPP-X64-SDK.md?plain=1#L255)
枚举 | [`YR_TECHNO_IN_LIMBO`](../modern/game/extensions/techno_ref_api.h#L31) | `enum { YR_TECHNO_IN_LIMBO = 1, YR_TECHNO_ANY_TYPE = -1 }` | —
结构 | [`YR_TechnoSnapshotV1`](../modern/game/extensions/techno_ref_api.h#L32) | `int32_t type_index; int32_t owner_id; int32_t strength; uint32_t flags` | —
枚举 | [`YR_FOOT_ON_BRIDGE`](../modern/game/extensions/techno_ref_api.h#L38) | `enum { YR_FOOT_ON_BRIDGE = 1, YR_FOOT_HAS_BRIDGE = 2, YR_FOOT_HAS_DESTINATION = 4, YR_FOOT_MOVING = 8 }` | —
结构 | [`YR_FootSnapshotV1`](../modern/game/extensions/techno_ref_api.h#L45) | `YR_TechnoSnapshotV1 techno; int32_t x, y, z; int32_t cell_x, cell_y, cell_height; uint32_t flags` | —
枚举 | [`YR_TYPE_LABEL_VALID`](../modern/game/extensions/techno_ref_api.h#L51) | `enum { YR_TYPE_LABEL_VALID = 1, YR_TYPE_FIXED_WING_VALID = 2, YR_TYPE_FIXED_WING = 4 }` | —
枚举 | [`YR_HOUSE_SELF`](../modern/game/extensions/techno_ref_api.h#L55) | `enum { YR_HOUSE_SELF = 1, YR_HOUSE_ALLY = 2, YR_HOUSE_PASSIVE = 4, YR_HOUSE_NEUTRAL_ID = 8, YR_HOUSE_SPECIAL_ID = 16, YR_HOUSE_KNOWN = 32 }` | —
结构 | [`YR_HouseRelationV1`](../modern/game/extensions/techno_ref_api.h#L59) | `int32_t observer_id, subject_id, subject_slot; uint32_t flags` | —
枚举 | [`YR_CELL_GROUND`](../modern/game/extensions/techno_ref_api.h#L64) | `enum { YR_CELL_GROUND = 0, YR_CELL_DECK = 1, YR_CELL_LIMIT = 16, YR_CELL_WATER = 1, YR_CELL_HAS_BRIDGE = 2, YR_CELL_TOP_TECHNO = 4, YR_CELL_STRANGE = 1, YR_CELL_OVERFLOW = -6 }` | —
结构 | [`YR_CellOccupantV1`](../modern/game/extensions/techno_ref_api.h#L69) | `YR_TechnoRefV1 ref; uint32_t flags, house_flags` | —
结构 | [`YR_CellSnapshotV1`](../modern/game/extensions/techno_ref_api.h#L75) | `int32_t height; uint32_t flags, count; YR_CellOccupantV1 objects[YR_CELL_LIMIT]` | —
枚举 | [`YR_AREA_RADIUS`](../modern/game/extensions/techno_ref_api.h#L81) | `enum { YR_AREA_RADIUS = 3, YR_AREA_CELLS = 49, YR_AREA_LIMIT = 64 }` | —
结构 | [`YR_AreaObjectV1`](../modern/game/extensions/techno_ref_api.h#L82) | `YR_CellOccupantV1 object; uint64_t cells` | —
结构 | [`YR_AreaSnapshotV1`](../modern/game/extensions/techno_ref_api.h#L88) | `uint64_t valid, water, bridge, top_techno; uint32_t count; int32_t height[YR_AREA_CELLS]; YR_AreaObjectV1 objects[YR_AREA_LIMIT]` | —
枚举 | [`YR_STATUS_ON_MAP`](../modern/game/extensions/techno_ref_api.h#L95) | `enum { YR_STATUS_ON_MAP = 1, YR_STATUS_HAS_TARGET = 2, YR_STATUS_TECHNO_TARGET = 4, YR_STATUS_BASE_WEAPON = 8, YR_STATUS_BUILDING = 16, YR_STATUS_SELF_RELOAD = 32, YR_STATUS_ATTACKING = 64, YR_STATUS_NO_SLOT = -1 }` | —
结构 | [`YR_ActorStatusV1`](../modern/game/extensions/techno_ref_api.h#L103) | `YR_TechnoSnapshotV1 techno; YR_TechnoRefV1 target; int32_t max_strength, ammo, capacity, mission, queued_mission; int32_t weapon_id, range, minimum_range, ammo_cost; uint32_t flags` | —
结构 | [`YR_OwnerEconomyV1`](../modern/game/extensions/techno_ref_api.h#L110) | `int32_t id, slot, available, power, drain` | —
枚举 | [`YR_POSE_AIRBORNE`](../modern/game/extensions/techno_ref_api.h#L117) | `enum { YR_POSE_AIRBORNE=1, YR_POSE_ON_BRIDGE=2, YR_POSE_MIND_CONTROLLED=4, YR_POSE_ON_MAP=8 }` | —
结构 | [`YR_ObjectPoseV1`](../modern/game/extensions/techno_ref_api.h#L121) | `YR_TechnoSnapshotV1 techno; int32_t center_x,center_y,center_z,cell_x,cell_y,height,max_strength; uint32_t flags` | —
枚举 | [`YR_OWNER_HUMAN`](../modern/game/extensions/techno_ref_api.h#L126) | `enum { YR_OWNER_HUMAN=1, YR_OWNER_HUMAN_CONTROL=2, YR_OWNER_PASSIVE=4, YR_OWNER_NEUTRAL_ID=8, YR_OWNER_SPECIAL_ID=16, YR_OWNER_DEFEATED=32 }` | —
结构 | [`YR_OwnerInfoV1`](../modern/game/extensions/techno_ref_api.h#L132) | `int32_t id,slot,country,side,difficulty; uint32_t flags` | —
结构 | [`YR_GroundInfoV1`](../modern/game/extensions/techno_ref_api.h#L138) | `int32_t height; uint32_t flags` | —
结构 | [`YR_SessionInfoV1`](../modern/game/extensions/techno_ref_api.h#L145) | `uint64_t generation; int32_t frame, left, top, width, height; int32_t local_slot, local_id` | —
枚举 | [`YR_TRAIT_TRAINABLE`](../modern/game/extensions/techno_ref_api.h#L150) | `enum { YR_TRAIT_TRAINABLE=1, YR_TRAIT_ORGANIC=2, YR_TRAIT_NAVAL=4, YR_TRAIT_CLOAKABLE=8, YR_TRAIT_PASSENGERS_BY_SIZE=16 }` | —
结构 | [`YR_ActorTypeV1`](../modern/game/extensions/techno_ref_api.h#L154) | `int32_t kind, type_index, strength, cost, armor, sight, speed, ammo, passengers; uint32_t flags; char id[32]` | —
枚举 | [`YR_CONDITION_CLOAKED`](../modern/game/extensions/techno_ref_api.h#L159) | `enum { YR_CONDITION_CLOAKED=1, YR_CONDITION_DEACTIVATED=2, YR_CONDITION_EMP=4, YR_CONDITION_INVULNERABLE=8, YR_CONDITION_WARP_OUT=16, YR_CONDITION_WARP_IN=32, YR_CONDITION_CRASHING=64, YR_CONDITION_SINKING=128, YR_CONDITION_IN_TRANSPORT=256, YR_CONDITION_IMMOBILIZED=512, YR_CONDITION_SELECTED=1024, YR_CONDITION_FALLING=2048, YR_CONDITION_UNCLOAKED=4096, YR_CONDITION_DISGUISED=8192 }` | —
结构 | [`YR_ActorConditionV1`](../modern/game/extensions/techno_ref_api.h#L166) | `int32_t rank, passengers; uint32_t flags` | —
枚举 | [`YR_LINK_TRANSPORTER`](../modern/game/extensions/techno_ref_api.h#L170) | `enum { YR_LINK_TRANSPORTER=1, YR_LINK_CONTROLLER=2, YR_LINK_SPAWN_OWNER=3, YR_LINK_FIRST_PASSENGER=4, YR_LINK_PARASITE=5, YR_LINK_PARASITE_VICTIM=6, YR_LINK_ATTACHMENT_PARENT=7 }` | —
结构 | [`YR_ActorLinkV1`](../modern/game/extensions/techno_ref_api.h#L174) | `YR_TechnoRefV1 ref; uint32_t present` | —
结构 | [`YR_TechnoReaderV1`](../modern/game/extensions/techno_ref_api.h#L179) | `uint32_t struct_size` | —
表成员 | [`YR_TechnoReaderV1.read`](../modern/game/extensions/techno_ref_api.h#L185) | `int32_t (__cdecl *read)(const YR_TechnoRefV1*, int32_t expected_type, YR_TechnoSnapshotV1*)` | —
表成员 · 可选 | [`YR_TechnoReaderV1.read_effect_summary`](../modern/game/extensions/techno_ref_api.h#L188) | `int32_t (__cdecl *read_effect_summary)(const YR_TechnoRefV1*, int32_t* count)` | —
表成员 · 可选 | [`YR_TechnoReaderV1.read_type_info`](../modern/game/extensions/techno_ref_api.h#L191) | `int32_t (__cdecl *read_type_info)(int32_t kind, int32_t type_index, char* label, uint32_t capacity, uint32_t* flags)` | —
表成员 · 可选 | [`YR_TechnoReaderV1.read_foot`](../modern/game/extensions/techno_ref_api.h#L196) | `int32_t (__cdecl *read_foot)(const YR_TechnoRefV1*, int32_t expected_type, YR_FootSnapshotV1*)` | —
表成员 · 可选 | [`YR_TechnoReaderV1.read_relation`](../modern/game/extensions/techno_ref_api.h#L198) | `int32_t (__cdecl *read_relation)(const YR_TechnoRefV1* observer, const YR_TechnoRefV1* subject, YR_HouseRelationV1*)` | —
表成员 · 可选 | [`YR_TechnoReaderV1.read_cell`](../modern/game/extensions/techno_ref_api.h#L203) | `int32_t (__cdecl *read_cell)(const YR_TechnoRefV1* observer, int32_t x, int32_t y, int32_t layer, YR_CellSnapshotV1*)` | —
表成员 · 可选 | [`YR_TechnoReaderV1.read_area`](../modern/game/extensions/techno_ref_api.h#L209) | `int32_t (__cdecl *read_area)(const YR_TechnoRefV1* observer, int32_t x, int32_t y, int32_t radius, int32_t layer, YR_AreaSnapshotV1*)` | —
表成员 · 可选 | [`YR_TechnoReaderV1.read_status`](../modern/game/extensions/techno_ref_api.h#L212) | `int32_t (__cdecl *read_status)(const YR_TechnoRefV1*,int32_t expected_type, int32_t slot,YR_ActorStatusV1*)` | —
表成员 · 可选 | [`YR_TechnoReaderV1.read_economy`](../modern/game/extensions/techno_ref_api.h#L215) | `int32_t (__cdecl *read_economy)(const YR_TechnoRefV1*,YR_OwnerEconomyV1*)` | —
表成员 · 可选 | [`YR_TechnoReaderV1.read_pose`](../modern/game/extensions/techno_ref_api.h#L218) | `int32_t (__cdecl *read_pose)(const YR_TechnoRefV1*,int32_t expected_type,YR_ObjectPoseV1*)` | —
表成员 · 可选 | [`YR_TechnoReaderV1.read_owner`](../modern/game/extensions/techno_ref_api.h#L219) | `int32_t (__cdecl *read_owner)(const YR_TechnoRefV1*,YR_OwnerInfoV1*)` | —
表成员 · 可选 | [`YR_TechnoReaderV1.read_ground`](../modern/game/extensions/techno_ref_api.h#L220) | `int32_t (__cdecl *read_ground)(int32_t x,int32_t y,int32_t layer,YR_GroundInfoV1*)` | —
表成员 · 可选 | [`YR_TechnoReaderV1.read_session`](../modern/game/extensions/techno_ref_api.h#L223) | `int32_t (__cdecl *read_session)(YR_SessionInfoV1*)` | —
表成员 · 可选 | [`YR_TechnoReaderV1.read_actor_type`](../modern/game/extensions/techno_ref_api.h#L224) | `int32_t (__cdecl *read_actor_type)(const YR_TechnoRefV1*,int32_t expected_type,YR_ActorTypeV1*)` | —
表成员 · 可选 | [`YR_TechnoReaderV1.read_condition`](../modern/game/extensions/techno_ref_api.h#L225) | `int32_t (__cdecl *read_condition)(const YR_TechnoRefV1*,int32_t expected_type,YR_ActorConditionV1*)` | —
表成员 · 可选 | [`YR_TechnoReaderV1.read_link`](../modern/game/extensions/techno_ref_api.h#L226) | `int32_t (__cdecl *read_link)(const YR_TechnoRefV1*,int32_t relation,YR_ActorLinkV1*)` | —
表成员 · 可选 | [`YR_TechnoReaderV1.read_house`](../modern/game/extensions/techno_ref_api.h#L228) | `int32_t (__cdecl *read_house)(uint64_t generation,int32_t slot,int32_t id,YR_OwnerInfoV1*)` | —

### 提示文字 · [tooltip_api.h](../modern/game/extensions/tooltip_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`PhobosTipOptions`](../modern/game/extensions/tooltip_api.h#L6) | `int32_t enabled, descriptions, anchored, max_width, realtime, adaptive, opacity; uint32_t rgb; wchar_t cost[64], time[64], power[64]` | —
结构 | [`PhobosTipKeys`](../modern/game/extensions/tooltip_api.h#L11) | `char normal[128], unbuildable[128]` | —
结构 | [`PhobosTipValues`](../modern/game/extensions/tooltip_api.h#L14) | `const wchar_t *name, *description, *disabled; int32_t special, price, ticks, power, speed, fps, locked` | —
结构 | [`PhobosTooltipV1`](../modern/game/extensions/tooltip_api.h#L18) | `uint32_t struct_size` | —
表成员 | [`PhobosTooltipV1.configure`](../modern/game/extensions/tooltip_api.h#L20) | `void (__cdecl *configure)(const YR_SidebarConfigV2*, PhobosTipOptions*)` | —
表成员 | [`PhobosTooltipV1.keys`](../modern/game/extensions/tooltip_api.h#L21) | `void (__cdecl *keys)(const YR_SidebarConfigV2*, uint32_t, const char*, PhobosTipKeys*)` | —
表成员 | [`PhobosTooltipV1.format`](../modern/game/extensions/tooltip_api.h#L22) | `void (__cdecl *format)(const PhobosTipOptions*, const PhobosTipValues*, wchar_t*, uint32_t)` | —
表成员 · 可选 | [`PhobosTooltipV1.blur_size`](../modern/game/extensions/tooltip_api.h#L25) | `float (__cdecl *blur_size)(const YR_SidebarConfigV2*)` | —
表成员 · 可选 | [`PhobosTooltipV1.blur_rgb565`](../modern/game/extensions/tooltip_api.h#L26) | `void (__cdecl *blur_rgb565)(uint16_t* pixels, int32_t width, int32_t height, int32_t pitch, float size)` | —
枚举 | [`PH_TIP_CARGO_ON`](../modern/game/extensions/tooltip_api.h#L31) | `enum { PH_TIP_CARGO_ON=1, PH_TIP_HIDE_TRANSPORT=2, PH_TIP_HIDE_PASSENGER=4 }` | —
结构 | [`PhobosCargoTipsV1`](../modern/game/extensions/tooltip_api.h#L32) | `PhobosTooltipV1 base` | —
表成员 | [`PhobosCargoTipsV1.cargo`](../modern/game/extensions/tooltip_api.h#L34) | `uint32_t (__cdecl *cargo)(const YR_SidebarConfigV2*, const char* type)` | —
结构 | [`PhobosShotsTipsV1`](../modern/game/extensions/tooltip_api.h#L38) | `PhobosCargoTipsV1 base` | —
表成员 | [`PhobosShotsTipsV1.format_shots`](../modern/game/extensions/tooltip_api.h#L40) | `void (__cdecl *format_shots)(const YR_SidebarConfigV2*, const PhobosTipOptions*, const PhobosTipValues*, int32_t remaining, int32_t total, wchar_t*, uint32_t)` | —
常量 | [`PHOBOS_TOOLTIP_V1_BASE_SIZE`](../modern/game/extensions/tooltip_api.h#L43) | `PHOBOS_TOOLTIP_V1_BASE_SIZE offsetof(PhobosTooltipV1, blur_size)` | —

### unit_collections · [unit_collections.h](../modern/game/extensions/unit_collections.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_COLLECTION_MAX`](../modern/game/extensions/unit_collections.h#L10) | `enum { YR_COLLECTION_MAX = 8 }` | —
结构 | [`YR_CollectionTimerV1`](../modern/game/extensions/unit_collections.h#L13) | `uint32_t entered, left, open, leaving` | —
结构 | [`YR_CollectionViewV1`](../modern/game/extensions/unit_collections.h#L16) | `int32_t x, y, w, h, columns, stride, price` | —
结构 | [`YR_CollectionsV1`](../modern/game/extensions/unit_collections.h#L19) | `uint32_t struct_size` | —
表成员 | [`YR_CollectionsV1.configure`](../modern/game/extensions/unit_collections.h#L22) | `int32_t (__cdecl *configure)(const YR_SidebarConfigV2*)` | —
表成员 | [`YR_CollectionsV1.member`](../modern/game/extensions/unit_collections.h#L25) | `uint32_t (__cdecl *member)(const char* type)` | —
表成员 | [`YR_CollectionsV1.layout`](../modern/game/extensions/unit_collections.h#L27) | `int32_t (__cdecl *layout)(YR_CollectionTimerV1*, uint32_t now, int32_t inside, int32_t x, int32_t y, int32_t w, int32_t h, int32_t screen_w, int32_t screen_h, int32_t right, int32_t count, YR_CollectionViewV1*)` | —

### 建筑处置与电力 · [unit_policy.h](../modern/game/extensions/unit_policy.h)

引用本头文件的章节　[D010](../modern/COMMON-API.md?plain=1#L17) [D012](../modern/COMMON-API.md?plain=1#L42) [D013](../modern/COMMON-API.md?plain=1#L53) [D014](../modern/COMMON-API.md?plain=1#L67) [D016](../modern/COMMON-API.md?plain=1#L95) [D066](../modern/EXTENSION-WORK.md?plain=1#L407) [D151](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2311)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
回调类型 | [`YR_UnitCanStandV1`](../modern/game/extensions/unit_policy.h#L9) | `typedef int32_t (__cdecl *YR_UnitCanStandV1)(void* context,int32_t x,int32_t y)` | —
枚举 | [`YR_PLAN_INFANTRY`](../modern/game/extensions/unit_policy.h#L12) | `enum { YR_PLAN_INFANTRY=1, YR_PLAN_SIMPLE=2, YR_PLAN_BUILDING=3, YR_PLAN_UNLOAD=4, YR_PLAN_REJECT=0, YR_PLAN_MOVE=1, YR_PLAN_MARK=2 }` | —
枚举 | [`YR_SPAWN_SQUAD`](../modern/game/extensions/unit_policy.h#L16) | `enum { YR_SPAWN_SQUAD=1, YR_SPAWN_PATROL=2, YR_SPAWN_HUB=3, YR_SPAWN_GIFT=4, YR_SPAWN_REMOVE=1, YR_SPAWN_POWERED=2, YR_SPAWN_CONTROL=4, YR_SPAWN_KEEP=8, YR_SPAWN_DETACH=16, YR_SPAWN_DESTROY=32, YR_GIFT_DEATH=64, YR_GIFT_EXPERIENCE=128, YR_GIFT_AMMO=256, YR_GIFT_REARM=512, YR_GIFT_HP=1024, YR_GIFT_TARGET=2048, YR_PATROL_LOWEST=4096, YR_GIFT_EXPLODE=8192, YR_GIFT_GUARD=16384, YR_GIFT_AREA=32768, YR_GIFT_HUNT=65536, YR_GIFT_SLEEP=131072, YR_SQUAD_SELECT=262144, YR_SQUAD_SUCCESSOR=524288, YR_GIFT_TRANSFORM=1048576, YR_GIFT_REAL=2097152, YR_GIFT_PASSENGERS=4194304, YR_HUB_MANUAL=16777216, YR_GIFT_MARKED=8388608, YR_SQUAD_INHERIT_REFILL=33554432 }` | —
结构 | [`YR_UnitSpawnV1`](../modern/game/extensions/unit_policy.h#L31) | `uint32_t kind, flags, count; int32_t delay, retry, respawn, radius, chase, maximum; double health; char names[64][25]` | —
结构 | [`YR_UnitSpawnDisplayV1`](../modern/game/extensions/unit_policy.h#L38) | `YR_UnitSpawnV1 base; int32_t ghost, offset_x, offset_y, thickness, height, peak, line_base, pulse` | [D052](../modern/EXTENSION-WORK.md?plain=1#L187)
结构 | [`YR_UnitGiftV1`](../modern/game/extensions/unit_policy.h#L45) | `YR_UnitSpawnV1 plan; int32_t earliest, latest, draws, empty_only; double chance[64], cumulative[64]; int32_t health_number; double health_fraction` | —
结构 | [`YR_UnitGiftEffectsV1`](../modern/game/extensions/unit_policy.h#L54) | `YR_UnitGiftV1 base; uint32_t inherit, remove_count, add_count; char remove[64][64], add[64][64]; double chance[64]` | —
结构 | [`YR_UnitGiftGateV1`](../modern/game/extensions/unit_policy.h#L60) | `YR_UnitGiftEffectsV1 effects; uint32_t mark_count; char marks[64][64]` | —
枚举 | [`YR_GARRISON_ALLIES`](../modern/game/extensions/unit_policy.h#L65) | `enum { YR_GARRISON_ALLIES = 1, YR_GARRISON_CONTEST = 2, YR_GARRISON_ATTACK_FIRST = 4, YR_CONTROL_BOARD = 8, YR_CONTROL_SEND = 16, YR_CONTROL_RECEIVE = 32, YR_CONTROL_ALL = 64, YR_ORBIT_HOLD = 128, YR_ORBIT_REVERSE = 256, YR_ORBIT_RETURN_EMPTY = 512, YR_LIFT_ENABLE = 1024, YR_DIVE_ENABLE = 2048, YR_DIVE_DEPLOY = 4096, YR_SQUAD_LOCAL_TARGET = 8192, YR_SQUAD_LOCAL_MISSION = 16384, YR_SQUAD_LOCAL_GOAL = 32768, YR_SQUAD_CIRCLE = 65536, YR_ORBIT_ATTACK = 131072, YR_DEPLOY_PREVIEW = 262144, YR_LIFT_VEHICLES=524288, YR_LIFT_PARADROP=1048576, YR_DIVE_NO_BRIDGE=2097152, YR_HUB_NO_RESPAWN=4194304, YR_SQUAD_SELECTABLE=8388608, YR_ORBIT_INTERCEPT=16777216 }` | —
结构 | [`YR_UnitTraitsV1`](../modern/game/extensions/unit_policy.h#L79) | `uint32_t flags; int32_t contest_interval; double contest_weight; int32_t control_range, control_cooldown, control_count; int32_t orbit_radius; int32_t lift_limit, dive_depth, dive_speed, surface_delay, expose_delay; int32_t follow_cells, replace_delay, sale_delay, search_cells; int32_t garrison_independent, garrison_scan, garrison_member; int32_t orbit_speed; int32_t lift_fire; double lift_speed; char drop_mission[32]` | —
结构 | [`YR_UnitFlightV1`](../modern/game/extensions/unit_policy.h#L95) | `YR_UnitTraitsV1 base; double guard_radius, chase_extra, pass_distance; int32_t pass_frames` | —
枚举 | [`YR_SALE_SELL`](../modern/game/extensions/unit_policy.h#L100) | `enum { YR_SALE_SELL = 1, YR_SALE_QUERY_HOSTILE = 2, YR_SALE_QUERY_ENGINEER = 4, YR_SALE_DIRECT = 8, YR_SALE_RETREAT = 16, YR_SALE_QUERIED = 4, YR_SALE_HOSTILE = 8, YR_SALE_ENGINEER = 16, YR_SALE_CAN_RETREAT = 32 }` | —
结构 | [`YR_RosterMemberV1`](../modern/game/extensions/unit_policy.h#L113) | `int32_t seat, id, owner; uint32_t allies; const char* type` | —
结构 | [`YR_RosterV1`](../modern/game/extensions/unit_policy.h#L118) | `void* context; int32_t count` | —
辅助回调 | [`YR_RosterV1.read`](../modern/game/extensions/unit_policy.h#L121) | `int32_t (__cdecl *read)(void*,int32_t,YR_RosterMemberV1*)` | —
辅助回调 | [`YR_RosterV1.allied`](../modern/game/extensions/unit_policy.h#L122) | `int32_t (__cdecl *allied)(void*,int32_t,int32_t)` | —
辅助回调 | [`YR_RosterV1.draw`](../modern/game/extensions/unit_policy.h#L123) | `double (__cdecl *draw)(void*)` | —
辅助回调 | [`YR_RosterV1.pick`](../modern/game/extensions/unit_policy.h#L124) | `int32_t (__cdecl *pick)(void*,int32_t)` | —
结构 | [`YR_RosterPolicyV1`](../modern/game/extensions/unit_policy.h#L126) | `uint32_t struct_size` | —
辅助回调 | [`YR_RosterPolicyV1.contest`](../modern/game/extensions/unit_policy.h#L128) | `int32_t (__cdecl *contest)(const char*,const YR_RosterV1*,int32_t* delay,int32_t* contested)` | —
辅助回调 | [`YR_RosterPolicyV1.independent`](../modern/game/extensions/unit_policy.h#L129) | `int32_t (__cdecl *independent)(const char*,const char* member,int32_t mixed)` | —
辅助回调 | [`YR_RosterPolicyV1.command`](../modern/game/extensions/unit_policy.h#L130) | `int32_t (__cdecl *command)(int32_t owner,int32_t issuer,int32_t allied,int32_t occupant)` | —
辅助回调 | [`YR_RosterPolicyV1.admit`](../modern/game/extensions/unit_policy.h#L131) | `int32_t (__cdecl *admit)(const char*,int32_t allied,int32_t attack)` | —
辅助回调 | [`YR_RosterPolicyV1.prefer`](../modern/game/extensions/unit_policy.h#L132) | `int32_t (__cdecl *prefer)(int32_t passive,int32_t taken,int32_t distance,int32_t id, int32_t shared,int32_t bestDistance,int32_t bestId)` | —
辅助回调 | [`YR_RosterPolicyV1.scan`](../modern/game/extensions/unit_policy.h#L134) | `int32_t (__cdecl *scan)(const char*)` | —
结构 | [`YR_UnitPolicyV1`](../modern/game/extensions/unit_policy.h#L136) | `uint32_t struct_size; const YR_RosterPolicyV1* roster` | —
表成员 | [`YR_UnitPolicyV1.weapon`](../modern/game/extensions/unit_policy.h#L138) | `void (__cdecl *weapon)(const YR_SidebarConfigV2*,const char*,int32_t range)` | —
表成员 | [`YR_UnitPolicyV1.sale`](../modern/game/extensions/unit_policy.h#L141) | `int32_t (__cdecl *sale)(const char*,int32_t control,uint32_t flags,int32_t health, int32_t strength,int32_t* countdown,int32_t* visits)` | —
表成员 | [`YR_UnitPolicyV1.infiltrated`](../modern/game/extensions/unit_policy.h#L143) | `void (__cdecl *infiltrated)(const char*,int32_t control,int32_t* visits)` | —
表成员 | [`YR_UnitPolicyV1.drain`](../modern/game/extensions/unit_policy.h#L145) | `int32_t (__cdecl *drain)(const char* unit,const char* weapon,int32_t generation, int32_t* cut,int32_t* extra,int32_t* transfer)` | —
表成员 | [`YR_UnitPolicyV1.unpowered`](../modern/game/extensions/unit_policy.h#L148) | `int32_t (__cdecl *unpowered)(const char* weapon,int32_t output,int32_t load)` | —
表成员 | [`YR_UnitPolicyV1.shot`](../modern/game/extensions/unit_policy.h#L151) | `int32_t (__cdecl *shot)(const char* weapon,int32_t* duration,int32_t* gradual)` | —
表成员 | [`YR_UnitPolicyV1.block_distant`](../modern/game/extensions/unit_policy.h#L154) | `int32_t (__cdecl *block_distant)(const char* weapon,int32_t x,int32_t y,int32_t target_x,int32_t target_y)` | —
表成员 | [`YR_UnitPolicyV1.engineer_range`](../modern/game/extensions/unit_policy.h#L157) | `int32_t (__cdecl *engineer_range)(const char* type)` | —
表成员 | [`YR_UnitPolicyV1.traits`](../modern/game/extensions/unit_policy.h#L158) | `const YR_UnitTraitsV1* (__cdecl *traits)(const char* type, uint32_t size)` | —
表成员 | [`YR_UnitPolicyV1.orbit`](../modern/game/extensions/unit_policy.h#L160) | `int32_t (__cdecl *orbit)(const YR_UnitTraitsV1*,int32_t step,int32_t* x,int32_t* y)` | —
表成员 | [`YR_UnitPolicyV1.move`](../modern/game/extensions/unit_policy.h#L163) | `int32_t (__cdecl *move)(int32_t frame,int32_t owner,uint32_t actor,int32_t* x,int32_t* y, void* context,YR_UnitCanStandV1 valid)` | —
表成员 | [`YR_UnitPolicyV1.spawn`](../modern/game/extensions/unit_policy.h#L165) | `const YR_UnitSpawnV1* (__cdecl *spawn)(const char* type,uint32_t size)` | —
表成员 | [`YR_UnitPolicyV1.gift`](../modern/game/extensions/unit_policy.h#L166) | `const YR_UnitGiftV1* (__cdecl *gift)(const char* type,int32_t elite,uint32_t size)` | —
表成员 | [`YR_UnitPolicyV1.upgrade`](../modern/game/extensions/unit_policy.h#L169) | `int32_t (__cdecl *upgrade)(const char* plugin,const char* host)` | —
表成员 | [`YR_UnitPolicyV1.deployment`](../modern/game/extensions/unit_policy.h#L171) | `int32_t (__cdecl *deployment)()` | —
表成员 | [`YR_UnitPolicyV1.depth`](../modern/game/extensions/unit_policy.h#L173) | `int32_t (__cdecl *depth)(const YR_UnitTraitsV1*,int32_t current,int32_t wait,int32_t surfacing)` | —
表成员 | [`YR_UnitPolicyV1.lift`](../modern/game/extensions/unit_policy.h#L174) | `int32_t (__cdecl *lift)(const YR_UnitTraitsV1*,double size,int32_t allowed,int32_t ally, int32_t occupied,int32_t unavailable,int32_t airborne)` | —
表成员 | [`YR_UnitPolicyV1.warhead`](../modern/game/extensions/unit_policy.h#L176) | `void (__cdecl *warhead)(const YR_SidebarConfigV2*,const char*)` | —
表成员 | [`YR_UnitPolicyV1.handoff`](../modern/game/extensions/unit_policy.h#L179) | `int32_t (__cdecl *handoff)(const char* weapon,const char* warhead)` | —
表成员 | [`YR_UnitPolicyV1.dive`](../modern/game/extensions/unit_policy.h#L182) | `int32_t (__cdecl *dive)(const YR_UnitTraitsV1*,const char* weapon,const char* warhead, int32_t damage,int32_t* visibility,int32_t* surface)` | —
表成员 | [`YR_UnitPolicyV1.naval`](../modern/game/extensions/unit_policy.h#L185) | `int32_t (__cdecl *naval)(const char* weapon,int32_t mode)` | —
表成员 | [`YR_UnitPolicyV1.universal`](../modern/game/extensions/unit_policy.h#L187) | `int32_t (__cdecl *universal)(const char* type)` | —
表成员 · 可选 | [`YR_UnitPolicyV1.plan`](../modern/game/extensions/unit_policy.h#L190) | `int32_t (__cdecl *plan)(int32_t kind)` | —

### 建筑插件独立订单 · [upgrade_policy.h](../modern/game/extensions/upgrade_policy.h)

引用本头文件的章节　[D066](../modern/EXTENSION-WORK.md?plain=1#L407)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_UpgradeRulesV1`](../modern/game/extensions/upgrade_policy.h#L10) | `int32_t enabled,x,y,delay,explicit_ai,ignore_level,hide; char manual[2048],automatic[2048],chances[2048],eva[96]` | —
结构 | [`YR_UpgradePolicyV1`](../modern/game/extensions/upgrade_policy.h#L14) | `uint32_t struct_size` | —
表成员 | [`YR_UpgradePolicyV1.read`](../modern/game/extensions/upgrade_policy.h#L16) | `int32_t (__cdecl *read)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,YR_UpgradeRulesV1*)` | [D055](../modern/EXTENSION-WORK.md?plain=1#L217)
结构 | [`YR_HubLayoutV1`](../modern/game/extensions/upgrade_policy.h#L20) | `uint64_t offsets; uint8_t radius[64]; int16_t x[64],y[64]` | —
结构 | [`YR_UpgradeHubV1`](../modern/game/extensions/upgrade_policy.h#L25) | `YR_UpgradePolicyV1 base` | —
表成员 | [`YR_UpgradeHubV1.layout`](../modern/game/extensions/upgrade_policy.h#L27) | `int32_t (__cdecl *layout)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,YR_HubLayoutV1*)` | [D054](../modern/EXTENSION-WORK.md?plain=1#L205)
结构 | [`YR_UpgradeSelectionV1`](../modern/game/extensions/upgrade_policy.h#L31) | `int32_t count,explicit_list,initial_delay,delay,cursor; uint64_t approved; void* context` | —
辅助回调 | [`YR_UpgradeSelectionV1.chance`](../modern/game/extensions/upgrade_policy.h#L35) | `int32_t (__cdecl *chance)(void*,int32_t index)` | —
辅助回调 | [`YR_UpgradeSelectionV1.draw`](../modern/game/extensions/upgrade_policy.h#L36) | `int32_t (__cdecl *draw)(void*)` | —
辅助回调 | [`YR_UpgradeSelectionV1.eligible`](../modern/game/extensions/upgrade_policy.h#L37) | `int32_t (__cdecl *eligible)(void*,int32_t index)` | —
结构 | [`YR_UpgradeDecisionV1`](../modern/game/extensions/upgrade_policy.h#L39) | `YR_UpgradeHubV1 base` | —
表成员 | [`YR_UpgradeDecisionV1.decode`](../modern/game/extensions/upgrade_policy.h#L41) | `void (__cdecl *decode)(const char*,const char*,void*,void (__cdecl *)(void*,const char*,int32_t))` | —
表成员 | [`YR_UpgradeDecisionV1.select`](../modern/game/extensions/upgrade_policy.h#L42) | `int32_t (__cdecl *select)(YR_UpgradeSelectionV1*)` | —
表成员 | [`YR_UpgradeDecisionV1.page`](../modern/game/extensions/upgrade_policy.h#L43) | `int32_t (__cdecl *page)(int32_t count,int32_t capacity,int32_t* current,int32_t* pages,int32_t* offset)` | —
枚举 | [`YR_UpgradeFact`](../modern/game/extensions/upgrade_policy.h#L48) | `enum YR_UpgradeFact { YR_UPGRADE_INVALID = -3, YR_UPGRADE_INSTALLED = -2, YR_UPGRADE_BUSY = -1, YR_UPGRADE_WAIT = 0, YR_UPGRADE_READY = 1 }` | —
回调类型 | [`YR_UpgradeFactV1`](../modern/game/extensions/upgrade_policy.h#L55) | `typedef int32_t (__cdecl *YR_UpgradeFactV1)(void* context, int32_t index)` | —
结构 | [`YR_UpgradeQueueV1`](../modern/game/extensions/upgrade_policy.h#L56) | `YR_UpgradeDecisionV1 base` | —
表成员 | [`YR_UpgradeQueueV1.select_v2`](../modern/game/extensions/upgrade_policy.h#L64) | `int32_t (__cdecl *select_v2)(YR_UpgradeSelectionV1* selection, YR_UpgradeFactV1 facts)` | [D191](../modern/YRPP-X64-SDK.md?plain=1#L219)
枚举 | [`YR_UPGRADE_BATCH_LIMIT`](../modern/game/extensions/upgrade_policy.h#L69) | `enum { YR_UPGRADE_BATCH_LIMIT=4096 }` | —
结构 | [`YR_UpgradeCandidateV1`](../modern/game/extensions/upgrade_policy.h#L70) | `const char* type; int32_t chance` | —
结构 | [`YR_UpgradeBatchV1`](../modern/game/extensions/upgrade_policy.h#L74) | `YR_UpgradeQueueV1 base` | [D206](../modern/YRPP-X64-SDK.md?plain=1#L404)
表成员 | [`YR_UpgradeBatchV1.bind`](../modern/game/extensions/upgrade_policy.h#L80) | `int32_t (__cdecl *bind)(const char* host_type,int32_t explicit_list,const char* chances, const YR_UpgradeCandidateV1* items,uint32_t count,int32_t* weights)` | —
表成员 | [`YR_UpgradeBatchV1.select_v3`](../modern/game/extensions/upgrade_policy.h#L96) | `int32_t (__cdecl *select_v3)(const YR_UpgradeSelectionV1* input,YR_UpgradeFactV1 facts, uint64_t* pending,uint32_t words,int32_t sampled,int32_t* next_delay)` | —

### 武器选择与发射 · [weapon_policy.h](../modern/game/extensions/weapon_policy.h)

引用本头文件的章节　[D016](../modern/COMMON-API.md?plain=1#L95)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_WeaponRuleV1`](../modern/game/extensions/weapon_policy.h#L14) | `uint32_t struct_size; int32_t switch_slot; double distance_cells; uint32_t moving_half_arc; uint32_t scatter_enabled; int32_t scatter_min, scatter_max; int32_t follow_buffer; uint32_t walk_fire; int32_t walking_slot[2]; int32_t walk_start, walk_count, walk_stride, walk_facing; int32_t follow_hysteresis` | —
回调类型 | [`YR_WeaponNameV1`](../modern/game/extensions/weapon_policy.h#L29) | `typedef const char* (__cdecl *YR_WeaponNameV1)(const void* context, int32_t slot, int32_t elite)` | —
结构 | [`YR_WeaponBehaviorV1`](../modern/game/extensions/weapon_policy.h#L31) | `uint32_t struct_size, coordination_group, tracking; uint32_t ribbons, intensity_rgb, end_rgb, outer_rgb, spread_rgb, ribbon2_rgb, ribbon3_rgb; int32_t duration, jitter_interval, generations, thickness, z_adjust; double intensity, spread, sharpness, decay, start_intensity, end_intensity; uint32_t arc_inherit_end` | —
常量 | [`YR_WEAPON_BEHAVIOR_V1_PREFIX`](../modern/game/extensions/weapon_policy.h#L40) | `YR_WEAPON_BEHAVIOR_V1_PREFIX offsetof(YR_WeaponBehaviorV1, arc_inherit_end)` | —
结构 | [`YR_WeaponPolicyV1`](../modern/game/extensions/weapon_policy.h#L41) | `uint32_t struct_size` | —
表成员 | [`YR_WeaponPolicyV1.by_type`](../modern/game/extensions/weapon_policy.h#L43) | `const YR_WeaponRuleV1* (__cdecl *by_type)(const char* id)` | —
表成员 | [`YR_WeaponPolicyV1.select_slot`](../modern/game/extensions/weapon_policy.h#L45) | `int32_t (__cdecl *select_slot)(const YR_WeaponRuleV1*, int32_t x, int32_t y, int32_t target_x, int32_t target_y)` | —
表成员 | [`YR_WeaponPolicyV1.warhead`](../modern/game/extensions/weapon_policy.h#L48) | `void (__cdecl *warhead)(const struct YR_SidebarConfigV2*, const char* id)` | —
表成员 | [`YR_WeaponPolicyV1.infiltrates`](../modern/game/extensions/weapon_policy.h#L49) | `int32_t (__cdecl *infiltrates)(const char* warhead_id)` | —
表成员 | [`YR_WeaponPolicyV1.follow_radius`](../modern/game/extensions/weapon_policy.h#L52) | `int32_t (__cdecl *follow_radius)(const YR_WeaponRuleV1*, int32_t range, int32_t x, int32_t y, int32_t tx, int32_t ty, int32_t* close_enough)` | —
表成员 | [`YR_WeaponPolicyV1.bind_infantry`](../modern/game/extensions/weapon_policy.h#L55) | `void (__cdecl *bind_infantry)(const struct YR_SidebarConfigV2*, const char* id, const char* image, int32_t count, const void* context, YR_WeaponNameV1 weapon_name)` | —
表成员 | [`YR_WeaponPolicyV1.walk_frame`](../modern/game/extensions/weapon_policy.h#L59) | `int32_t (__cdecl *walk_frame)(const YR_WeaponRuleV1*, int32_t phase, int32_t fire_frames, int32_t facing, int32_t shape_frames)` | —
表成员 | [`YR_WeaponPolicyV1.follow_speed`](../modern/game/extensions/weapon_policy.h#L63) | `double (__cdecl *follow_speed)(const YR_WeaponRuleV1*, int32_t desired, int32_t distance, int32_t target_speed, int32_t maximum, double original, double applied, int32_t* in_band)` | —
表成员 | [`YR_WeaponPolicyV1.configure_weapon`](../modern/game/extensions/weapon_policy.h#L66) | `int32_t (__cdecl *configure_weapon)(const struct YR_SidebarConfigV2*, const char* id, int32_t index, YR_WeaponBehaviorV1* output)` | —

### weather_config · [weather_config.h](../modern/game/extensions/weather_config.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_WeatherKindV1`](../modern/game/extensions/weather_config.h#L8) | `int32_t density; int32_t vLo, vHi; int32_t aLo, aHi; int32_t lenLo, lenHi; int32_t sizeLo, sizeHi; int32_t windLo, windHi; int32_t spread; int32_t sway; int32_t bigRate; int32_t splashLo, splashHi; int32_t splashRate; int32_t head; int32_t lit; int32_t alwaysParticle; int32_t fade; int32_t tailSmoke; int32_t plume; int32_t smokeLo, smokeHi; int32_t colA[3], colB[3], colC[3]` | —
结构 | [`YR_WeatherConfigV1`](../modern/game/extensions/weather_config.h#L29) | `int32_t speedScale; int32_t imageSpeed; int32_t smokeLifeLo, smokeLifeHi; int32_t smokeALo, smokeAHi; int32_t smokeR; int32_t smokeGrowLo, smokeGrowHi; int32_t rippleLo, rippleHi; int32_t powderLifeLo, powderLifeHi; int32_t lightMix; int32_t cloudOpacity; int32_t cloudScale; int32_t cloudSpeedX, cloudSpeedY; int32_t cloudStyle; int32_t cloudFogFloor; int32_t thFlash; int32_t thBolt; int32_t thVol; int32_t thLo, thHi; int32_t rainVol; int32_t rainSnd; int32_t snowVol; int32_t snowSnd; int32_t thCol[3]; char thSnd[3][24]; char rainName[24]; char snowName[24]; int32_t smokeLight[3], smokeDark[3]` | —
结构 | [`YR_WeatherDetailV1`](../modern/game/extensions/weather_config.h#L64) | `YR_WeatherConfigV1 cfg; YR_WeatherKindV1 kind[3]; uint32_t cloud_styles; int32_t draw_mode` | —

### 建造场皮肤 · [yard_skin.h](../modern/game/extensions/yard_skin.h)

引用本头文件的章节　[D117](../modern/PHOBOS-EXTENSION.md?plain=1#L887)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_YARD_SELECT`](../modern/game/extensions/yard_skin.h#L11) | `enum { YR_YARD_SELECT, YR_YARD_PRIMARY, YR_YARD_MAP }` | —
枚举 | [`YR_YARD_MAP_ACTION`](../modern/game/extensions/yard_skin.h#L12) | `enum { YR_YARD_MAP_ACTION = 18040 }` | —
结构 | [`YR_YardFrameV1`](../modern/game/extensions/yard_skin.h#L13) | `int32_t from, to, progress, duration_ms; uint32_t rgb` | —
结构 | [`YR_YardSkinV1`](../modern/game/extensions/yard_skin.h#L19) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_YardSkinV1.configure`](../modern/game/extensions/yard_skin.h#L24) | `int32_t (__cdecl *configure)(void*, const YR_SidebarConfigV2*, int32_t home, const char* const* sides, uint32_t count)` | —
表成员 | [`YR_YardSkinV1.request`](../modern/game/extensions/yard_skin.h#L28) | `int32_t (__cdecl *request)(void*, uint32_t now_ms, int32_t cause, const char* yard, int32_t side)` | —
表成员 | [`YR_YardSkinV1.frame`](../modern/game/extensions/yard_skin.h#L29) | `int32_t (__cdecl *frame)(void*, uint32_t now_ms, YR_YardFrameV1*)` | —
表成员 | [`YR_YardSkinV1.decorate`](../modern/game/extensions/yard_skin.h#L31) | `void (__cdecl *decorate)(void*, uint32_t now_ms, uint16_t* pixels, int32_t stride_pixels, int32_t width, int32_t height, int32_t edge)` | —

### yrpp_a_actions_api · [yrpp_a_actions_api.h](../modern/game/extensions/yrpp_a_actions_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_PARAM_MAX_SPEED`](../modern/game/extensions/yrpp_a_actions_api.h#L9) | `enum { YR_PARAM_MAX_SPEED=1,YR_PARAM_DEPLOY_ALLOWED,YR_PARAM_DEPLOY_TYPE,YR_PARAM_UNDEPLOY_TYPE, YR_PARAM_DEPLOY_DELAY,YR_PARAM_HARVEST_RATE, YR_PARAM_TUNNEL_DISTANCE,YR_PARAM_TUNNEL_PATH, YR_PARAM_TUNNEL_Z,YR_PARAM_TUNNEL_STEP,YR_PARAM_DIG_DOWN,YR_PARAM_DIG_UP, YR_PARAM_DIG_START_TICKS,YR_PARAM_DIG_END_TICKS, YR_PARAM_WARP_TRIGGER,YR_PARAM_WARP_FACTOR,YR_PARAM_WARP_MIN_TICKS, YR_PARAM_WARP_MIN_DISTANCE,YR_PARAM_WARP_PRE_TICKS,YR_PARAM_WARP_LOCK_TICKS, YR_PARAM_PRONE_CRAWL,YR_PARAM_PRONE_STILL, YR_PARAM_CURLEY_SHUFFLE,YR_PARAM_OPEN_WARP_CELLS,YR_PARAM_KEEP_WARP_CELLS, YR_PARAM_TUNNEL_BASE,YR_PARAM_DIG_DOWN_BASE,YR_PARAM_DIG_UP_BASE, YR_PARAM_WARP_CLEAR_TICKS,YR_PARAM_WARP_SPHERE_TICKS, YR_PARAM_SEATED_RELOAD, YR_PARAM_COUNT }` | —
结构 | [`YR_ParameterV1`](../modern/game/extensions/yrpp_a_actions_api.h#L34) | `uint32_t struct_size,parameter; YR_TechnoRefV1 actor; int32_t type,owner,value,frame` | —
回调类型 | [`YR_ParameterQueryV1`](../modern/game/extensions/yrpp_a_actions_api.h#L42) | `typedef int32_t (__cdecl *YR_ParameterQueryV1)(void*,const YR_ParameterV1*,int32_t*)` | —
枚举 | [`YR_RATE_DUMP`](../modern/game/extensions/yrpp_a_actions_api.h#L43) | `enum { YR_RATE_DUMP=1,YR_RATE_IDLE=2 }` | —
结构 | [`YR_RateV1`](../modern/game/extensions/yrpp_a_actions_api.h#L46) | `uint64_t lower_bits,upper_bits` | —
回调类型 | [`YR_RateQueryV1`](../modern/game/extensions/yrpp_a_actions_api.h#L47) | `typedef int32_t (__cdecl *YR_RateQueryV1)(void*,const YR_ParameterV1*,YR_RateV1*)` | —
枚举 | [`YR_CARGO_RESERVE`](../modern/game/extensions/yrpp_a_actions_api.h#L48) | `enum { YR_CARGO_RESERVE=1,YR_CARGO_CANCEL,YR_CARGO_LIFT,YR_CARGO_CANCEL_LIFT, YR_CARGO_DROP,YR_CARGO_GARRISON,YR_CARGO_EVACUATE,YR_CARGO_RELEASE, YR_CARGO_ENTER,YR_CARGO_ABORT_ENTER, YR_CARGO_BOARD,YR_CARGO_UNLOAD, YR_CARGO_RELOAD, YR_CARGO_CONSUME,YR_CARGO_CONSUME_CREDIT, YR_CARGO_SETTLE }` | —
结构 | [`YR_TransportRequestV1`](../modern/game/extensions/yrpp_a_actions_api.h#L66) | `uint32_t struct_size,action; YR_TechnoRefV1 carrier,member; int32_t carrier_owner,member_owner; YR_WorldCellV1 cell` | —
结构 | [`YR_CargoSettlementV1`](../modern/game/extensions/yrpp_a_actions_api.h#L79) | `YR_TransportRequestV1 request; double factor; int32_t suppression_ticks; uint32_t credit_kill` | [D163](../modern/YRPP-X64-MODULES.md?plain=1#L83)
枚举 | [`YR_SEAT_ALLIED`](../modern/game/extensions/yrpp_a_actions_api.h#L85) | `enum { YR_SEAT_ALLIED=1, YR_SEAT_SLING=2, YR_SEAT_PARASITE=4, YR_SEAT_HOST_EMP=8, YR_SEAT_HOST_DISABLED=16, YR_SEAT_RELATION_VALID=32, YR_SEAT_PASSIVE=64 }` | —
结构 | [`YR_SeatInfoV1`](../modern/game/extensions/yrpp_a_actions_api.h#L90) | `YR_TechnoRefV1 member; int32_t carrier_owner,member_owner,type_index,cost; double size; uint32_t flags,reserved` | —
结构 | [`YR_TransportStateV1`](../modern/game/extensions/yrpp_a_actions_api.h#L96) | `uint32_t struct_size,count,capacity; int32_t owner; YR_TechnoRefV1 reserved,requested,lifted` | —
回调类型 | [`YR_AfterLogicV1`](../modern/game/extensions/yrpp_a_actions_api.h#L101) | `typedef void (__cdecl *YR_AfterLogicV1)(void* user,uint64_t token,int32_t frame)` | —
结构 | [`YR_PlacementV1`](../modern/game/extensions/yrpp_a_actions_api.h#L105) | `uint32_t struct_size,facing; YR_WorldTypeV1 type; YR_WorldHouseV1 owner; YR_WorldCellV1 cell; int32_t offset_x,offset_y,strength` | —
枚举 | [`YR_BUILD_QUERY`](../modern/game/extensions/yrpp_a_actions_api.h#L117) | `enum { YR_BUILD_QUERY=0, YR_BUILD_BEGIN, YR_BUILD_PAUSE, YR_BUILD_RESUME, YR_BUILD_CANCEL, YR_BUILD_PLACE }` | —
枚举 | [`YR_BUILD_EMPTY`](../modern/game/extensions/yrpp_a_actions_api.h#L119) | `enum { YR_BUILD_EMPTY=0, YR_BUILD_ACTIVE, YR_BUILD_PAUSED, YR_BUILD_READY, YR_BUILD_PLACED }` | —
结构 | [`YR_BuildOrderV1`](../modern/game/extensions/yrpp_a_actions_api.h#L120) | `uint32_t struct_size,action; YR_WorldHouseV1 owner; int32_t building,expected_id; YR_WorldCellV1 cell` | —
结构 | [`YR_BuildResultV1`](../modern/game/extensions/yrpp_a_actions_api.h#L126) | `uint32_t struct_size,state; int32_t product_id,progress` | —
枚举 | [`YR_WARP_OUT`](../modern/game/extensions/yrpp_a_actions_api.h#L130) | `enum { YR_WARP_OUT=1,YR_WARP_IN,YR_SHIFT_OUT,YR_SHIFT_IN,YR_WARP_AWAY }` | [D198](../modern/YRPP-X64-SDK.md?plain=1#L298)
枚举 | [`YR_WARP_DAMAGE_CELLS`](../modern/game/extensions/yrpp_a_actions_api.h#L131) | `enum { YR_WARP_DAMAGE_CELLS=1 }` | [D198](../modern/YRPP-X64-SDK.md?plain=1#L298)
结构 | [`YR_WarpStageV1`](../modern/game/extensions/yrpp_a_actions_api.h#L134) | `uint32_t struct_size,stage; YR_TechnoRefV1 actor; int32_t type,owner,frame,x,y,z,distance,threshold; int32_t choice` | —
结构 | [`YR_WarpEffectV1`](../modern/game/extensions/yrpp_a_actions_api.h#L143) | `uint32_t struct_size,flags; int32_t animation,weapon; uint32_t choices` | —
回调类型 | [`YR_WarpQueryV1`](../modern/game/extensions/yrpp_a_actions_api.h#L150) | `typedef int32_t (__cdecl *YR_WarpQueryV1)(void*,const YR_WarpStageV1*,YR_WarpEffectV1*)` | —
回调类型 | [`YR_CrewQueryV1`](../modern/game/extensions/yrpp_a_actions_api.h#L153) | `typedef int32_t (__cdecl *YR_CrewQueryV1)(void*,const char*,int32_t,int32_t)` | —
枚举 | [`YR_CATALOG_OVERLAY`](../modern/game/extensions/yrpp_a_actions_api.h#L156) | `enum { YR_CATALOG_OVERLAY=256,YR_CATALOG_TIBERIUM,YR_CATALOG_SOUND, YR_CATALOG_COUNTRY=259, YR_CATALOG_TEAM=260 }` | —
结构 | [`YR_FiringPortV1`](../modern/game/extensions/yrpp_a_actions_api.h#L160) | `int32_t slot,forward,lateral,height` | —
枚举 | [`YR_PORT_ON_BODY`](../modern/game/extensions/yrpp_a_actions_api.h#L161) | `enum { YR_PORT_ON_BODY=1, YR_PORT_VEHICLES=2 }` | —
枚举 | [`YR_SPAWN_PROMOTE`](../modern/game/extensions/yrpp_a_actions_api.h#L162) | `enum { YR_SPAWN_PROMOTE=1, YR_SPAWN_RECALL_GREEN=2, YR_SPAWN_TURRET_FACING=4, YR_SPAWN_ATTACK_NOW=8, YR_SPAWN_BURST_OFFSETS=16, YR_SPAWN_POWER_LOSS=32, YR_SPAWN_INTERCEPT_DEATH=64, YR_SPAWN_RECOVER_TURRET=128, YR_SPAWN_LIMIT_RANGE=256, YR_SPAWN_LAST_MISSING=0x10000 }` | —
结构 | [`YR_SpawnRecoveryV1`](../modern/game/extensions/yrpp_a_actions_api.h#L174) | `uint32_t struct_size; int32_t forward,lateral,height,range; uint32_t count; const int32_t* animations` | —
结构 | [`YR_SpawnSlotsV1`](../modern/game/extensions/yrpp_a_actions_api.h#L180) | `uint32_t struct_size,flags; int32_t initial,delay; uint32_t count; const int32_t* aircraft; const YR_SpawnRecoveryV1* recovery; int32_t normal_range,elite_range` | —
枚举 | [`YR_LOSS_NO_CREW`](../modern/game/extensions/yrpp_a_actions_api.h#L192) | `enum { YR_LOSS_NO_CREW=1, YR_LOSS_NO_PASSENGERS=2, YR_LOSS_NO_OCCUPANTS=4, YR_LOSS_RANDOM_SEQUENCE=8, YR_LOSS_REPLACE_FLAGS=0x10000 }` | —
枚举 | [`YR_DURATION_NATIVE`](../modern/game/extensions/yrpp_a_actions_api.h#L199) | `enum { YR_DURATION_NATIVE=0, YR_DURATION_REPLACE, YR_DURATION_IF_ZERO, YR_DURATION_MIN, YR_DURATION_MAX, YR_DURATION_ADD, YR_DURATION_SUBTRACT, YR_DURATION_MULTIPLY, YR_DURATION_DIVIDE }` | —
结构 | [`YR_LossRuleV1`](../modern/game/extensions/yrpp_a_actions_api.h#L203) | `int32_t warhead; uint32_t flags; int32_t sequence` | —
枚举 | [`YR_OMNI_BODY`](../modern/game/extensions/yrpp_a_actions_api.h#L208) | `enum { YR_OMNI_BODY=1, YR_OMNI_REARM=2, YR_OMNI_TURRET=4 }` | —
枚举 | [`YR_TRANSITION_AMMO`](../modern/game/extensions/yrpp_a_actions_api.h#L213) | `enum { YR_TRANSITION_AMMO=1, YR_TRANSITION_HEALTH=2, YR_TRANSITION_CAPTURE=4 }` | —
结构 | [`YR_TransitionInputV1`](../modern/game/extensions/yrpp_a_actions_api.h#L214) | `uint32_t struct_size,reason; YR_TechnoRefV1 actor; int32_t type,owner,previous_owner; int32_t ammo,max_ammo,strength,max_strength; uint32_t human,previous_human` | —
回调类型 | [`YR_TransitionQueryV1`](../modern/game/extensions/yrpp_a_actions_api.h#L223) | `typedef int32_t (__cdecl *YR_TransitionQueryV1)(void*,const YR_TransitionInputV1*)` | —
结构 | [`YR_QuickUnloadV1`](../modern/game/extensions/yrpp_a_actions_api.h#L227) | `uint32_t struct_size,completed; YR_TechnoRefV1 vehicle,dock; float removed[4]; int64_t cash_delta` | —
回调类型 | [`YR_QuickReceiptV1`](../modern/game/extensions/yrpp_a_actions_api.h#L233) | `typedef void (__cdecl *YR_QuickReceiptV1)(void*,const YR_QuickUnloadV1*)` | —
枚举 | [`YR_SLAVE_NATIVE`](../modern/game/extensions/yrpp_a_actions_api.h#L234) | `enum { YR_SLAVE_NATIVE=0, YR_SLAVE_KILLER, YR_SLAVE_MASTER, YR_SLAVE_NEUTRAL, YR_SLAVE_SUICIDE }` | —
枚举 | [`YR_DRIVER_KEEP_PASSENGERS`](../modern/game/extensions/yrpp_a_actions_api.h#L235) | `enum { YR_DRIVER_KEEP_PASSENGERS=1, YR_DRIVER_KILL_PASSENGERS=2, YR_SURVIVOR_TAG_THIEF=4, YR_SURVIVOR_TAG_CREW=8, YR_SURVIVOR_TAG_PASSENGERS=16, YR_SURVIVOR_DEFAULT=YR_SURVIVOR_TAG_THIEF\|YR_SURVIVOR_TAG_CREW }` | —
枚举 | [`YR_MOVE_FLIGHT_CLIMB`](../modern/game/extensions/yrpp_a_actions_api.h#L240) | `enum { YR_MOVE_FLIGHT_CLIMB=0, YR_MOVE_FLIGHT_DESCENT, YR_MOVE_ATTACK_SCATTER, YR_MOVE_TRACE_MISSILE, YR_MOVE_JET_SPEED_TYPE, YR_MOVE_JET_PREDICT, YR_MOVE_JET_IGNORE_BUILDINGS, YR_MOVE_JET_NO_STOP, YR_MOVE_SINKABLE, YR_MOVE_SINK_SPEED, YR_MOVE_SQUID_SINK, YR_MOVE_BALLOON_PATH, YR_MOVE_DISGUISE_SPEED, YR_MOVE_AMPHIBIOUS_UNLOAD, YR_MOVE_BUILDING_ENTER, YR_MOVE_BUILDING_EXIT, YR_MOVE_COUNT }` | —
枚举 | [`YR_CABIN_NO_EMP_FIRE`](../modern/game/extensions/yrpp_a_actions_api.h#L259) | `enum { YR_CABIN_NO_EMP_FIRE=1, YR_CABIN_NO_LOCO_FIRE=2, YR_CABIN_NO_SHARE=4, YR_CABIN_NO_DECLOAK=8, YR_CABIN_STOP_CARRIER=16, YR_CABIN_STOP_RIDER=32, YR_CABIN_IGNORE_RANGE=64, YR_CABIN_SYNC_OWNER=128, YR_CABIN_KEEP_OWNER=256, YR_CABIN_NO_SYNC_OWNER=512, YR_CABIN_TRANSPORT_RANGE_MODIFIERS=1024 }` | —
结构 | [`YR_CabinV1`](../modern/game/extensions/yrpp_a_actions_api.h#L267) | `uint32_t struct_size,flags; int32_t carrier_cells,rider_cells; double carrier_factor,rider_factor` | —
结构 | [`YR_JetTiltV1`](../modern/game/extensions/yrpp_a_actions_api.h#L272) | `uint32_t struct_size; float acceleration,speed,rotation,turn_speed` | —
枚举 | [`YR_CRUSH_VEHICLE`](../modern/game/extensions/yrpp_a_actions_api.h#L278) | `enum { YR_CRUSH_VEHICLE=1, YR_CRUSH_OVERLAY=2, YR_CRUSH_CUSTOM_STEP=4, YR_CRUSH_SKIP=8 }` | —
结构 | [`YR_CrushV1`](../modern/game/extensions/yrpp_a_actions_api.h#L279) | `uint32_t struct_size,flags; float step,extra; double cap` | —
枚举 | [`YR_CRUSH_LEVELS`](../modern/game/extensions/yrpp_a_actions_api.h#L290) | `enum { YR_CRUSH_LEVELS=16, YR_CRUSH_NATIVE_MOTION=32 }` | —
结构 | [`YR_CrushLevelsV1`](../modern/game/extensions/yrpp_a_actions_api.h#L291) | `YR_CrushV1 motion; int32_t attack[3],resistance[3],deployed[3]; int32_t crusher,omni,wall` | —
枚举 | [`YR_HIDE_BLOCKED`](../modern/game/extensions/yrpp_a_actions_api.h#L297) | `enum { YR_HIDE_BLOCKED=1, YR_HIDE_LOW_HP=2, YR_HIDE_CRUSH=4, YR_HIDE_EJECT=8 }` | —
结构 | [`YR_CloakV1`](../modern/game/extensions/yrpp_a_actions_api.h#L298) | `uint32_t struct_size,flags; const int32_t *enter,*exit; uint32_t enter_count,exit_count` | —
枚举 | [`YR_CULL_INFANTRY`](../modern/game/extensions/yrpp_a_actions_api.h#L306) | `enum { YR_CULL_INFANTRY=1, YR_CULL_UNIT=2, YR_CULL_AIRCRAFT=4, YR_PARASITE_DEFAULT=-1, YR_PARASITE_OFF=-2 }` | —
结构 | [`YR_ParasiteV1`](../modern/game/extensions/yrpp_a_actions_api.h#L308) | `uint32_t struct_size,cull; int32_t warhead; int32_t system; int32_t grapple` | —
枚举 | [`YR_SCATTER_PARENT`](../modern/game/extensions/yrpp_a_actions_api.h#L318) | `enum { YR_SCATTER_PARENT=1, YR_SCATTER_OCCUPIES=2 }` | —
回调类型 | [`YR_ScatterParentV1`](../modern/game/extensions/yrpp_a_actions_api.h#L319) | `typedef int32_t (__cdecl *YR_ScatterParentV1)(void*,const YR_TechnoRefV1*,YR_TechnoRefV1*)` | —
结构 | [`YR_AnimationEndV1`](../modern/game/extensions/yrpp_a_actions_api.h#L322) | `uint32_t struct_size; int32_t instance,type,frame,x,y,z; YR_WorldHouseV1 owner; YR_TechnoRefV1 invoker` | —
枚举 | [`YR_ANIM_CAN_RANDOM`](../modern/game/extensions/yrpp_a_actions_api.h#L333) | `enum { YR_ANIM_CAN_RANDOM=1, YR_ANIM_VICTIM=2, YR_ANIM_INVOKER=4, YR_ANIM_KILLER=8, YR_ANIM_CIVILIAN=16, YR_ANIM_DEATH_DIR=32, YR_ANIM_OWNER_RESOLVED=64, YR_ANIM_RANDOM_FACING=256 }` | —
结构 | [`YR_AnimationOriginV1`](../modern/game/extensions/yrpp_a_actions_api.h#L336) | `YR_AnimationEndV1 base; uint32_t flags; int32_t body,turret; YR_WorldHouseV1 victim,invoker_house,killer,civilian` | [D181](../modern/YRPP-X64-SDK.md?plain=1#L137)
回调类型 | [`YR_AnimationPlanV1`](../modern/game/extensions/yrpp_a_actions_api.h#L345) | `typedef int32_t (__cdecl *YR_AnimationPlanV1)(void*,const YR_AnimationEndV1*,YR_PlacementV1*)` | —
回调类型 | [`YR_AnimationResultV1`](../modern/game/extensions/yrpp_a_actions_api.h#L346) | `typedef void (__cdecl *YR_AnimationResultV1)(void*,const YR_AnimationEndV1*,int32_t,const YR_TechnoRefV1*)` | —
结构 | [`YR_ActionsV1`](../modern/game/extensions/yrpp_a_actions_api.h#L347) | `uint32_t struct_size` | —
表成员 | [`YR_ActionsV1.parameters`](../modern/game/extensions/yrpp_a_actions_api.h#L350) | `int32_t (__cdecl *parameters)(uint64_t provider,uint32_t mask,YR_ParameterQueryV1)` | [D198](../modern/YRPP-X64-SDK.md?plain=1#L298)
表成员 | [`YR_ActionsV1.transport`](../modern/game/extensions/yrpp_a_actions_api.h#L351) | `int32_t (__cdecl *transport)(uint64_t token,const YR_TransportRequestV1*)` | [D163](../modern/YRPP-X64-MODULES.md?plain=1#L83)
表成员 | [`YR_ActionsV1.state`](../modern/game/extensions/yrpp_a_actions_api.h#L352) | `int32_t (__cdecl *state)(const YR_TechnoRefV1*,YR_TransportStateV1*)` | —
表成员 | [`YR_ActionsV1.type_name`](../modern/game/extensions/yrpp_a_actions_api.h#L354) | `int32_t (__cdecl *type_name)(YR_WorldTypeV1,char* text,uint32_t capacity)` | —
表成员 | [`YR_ActionsV1.plan_deploy`](../modern/game/extensions/yrpp_a_actions_api.h#L357) | `int32_t (__cdecl *plan_deploy)(uint64_t token,const YR_TechnoRefV1*,int32_t owner,int32_t type, YR_WorldCellV1 destination,uint32_t duration)` | —
表成员 | [`YR_ActionsV1.rates`](../modern/game/extensions/yrpp_a_actions_api.h#L359) | `int32_t (__cdecl *rates)(uint64_t provider,uint32_t mask,YR_RateQueryV1)` | —
表成员 | [`YR_ActionsV1.after_logic`](../modern/game/extensions/yrpp_a_actions_api.h#L362) | `int32_t (__cdecl *after_logic)(uint64_t provider,YR_AfterLogicV1)` | [D160](../modern/YRPP-X64-MODULES.md?plain=1#L1)
表成员 | [`YR_ActionsV1.place`](../modern/game/extensions/yrpp_a_actions_api.h#L363) | `int32_t (__cdecl *place)(uint64_t token,const YR_PlacementV1*,YR_TechnoRefV1*)` | —
表成员 | [`YR_ActionsV1.convert_checked`](../modern/game/extensions/yrpp_a_actions_api.h#L370) | `int32_t (__cdecl *convert_checked)(uint64_t token,const YR_TechnoRefV1* actor, int32_t owner,int32_t previous_type,YR_WorldTypeV1 target,YR_TechnoRefV1* out)` | —
表成员 | [`YR_ActionsV1.build_order`](../modern/game/extensions/yrpp_a_actions_api.h#L372) | `int32_t (__cdecl *build_order)(uint64_t token,const YR_BuildOrderV1*,YR_BuildResultV1*)` | [D198](../modern/YRPP-X64-SDK.md?plain=1#L298)
表成员 | [`YR_ActionsV1.warp`](../modern/game/extensions/yrpp_a_actions_api.h#L374) | `int32_t (__cdecl *warp)(uint64_t provider,YR_WarpQueryV1)` | [D198](../modern/YRPP-X64-SDK.md?plain=1#L298)
表成员 · 可选 | [`YR_ActionsV1.crew`](../modern/game/extensions/yrpp_a_actions_api.h#L377) | `int32_t (__cdecl *crew)(uint64_t provider,YR_CrewQueryV1)` | [D198](../modern/YRPP-X64-SDK.md?plain=1#L298)
表成员 | [`YR_ActionsV1.catalog`](../modern/game/extensions/yrpp_a_actions_api.h#L382) | `int32_t (__cdecl *catalog)(int32_t kind,int32_t index,char* out,uint32_t capacity)` | —
表成员 | [`YR_ActionsV1.firing_ports`](../modern/game/extensions/yrpp_a_actions_api.h#L388) | `int32_t (__cdecl *firing_ports)(const YR_FiringPortV1* ports,uint32_t count,uint32_t flags)` | —
表成员 | [`YR_ActionsV1.disguises`](../modern/game/extensions/yrpp_a_actions_api.h#L394) | `int32_t (__cdecl *disguises)(int32_t kind,int32_t fixed_index,const int32_t* terrain,int32_t count)` | —
表成员 | [`YR_ActionsV1.spawn_slots`](../modern/game/extensions/yrpp_a_actions_api.h#L402) | `int32_t (__cdecl *spawn_slots)(const YR_SpawnSlotsV1*)` | —
表成员 | [`YR_ActionsV1.loss_rules`](../modern/game/extensions/yrpp_a_actions_api.h#L409) | `int32_t (__cdecl *loss_rules)(uint32_t defaults,const YR_LossRuleV1* rules,uint32_t count)` | —
表成员 | [`YR_ActionsV1.transitions`](../modern/game/extensions/yrpp_a_actions_api.h#L412) | `int32_t (__cdecl *transitions)(uint32_t mask,YR_TransitionQueryV1 query,void* user)` | —
表成员 | [`YR_ActionsV1.initial_health`](../modern/game/extensions/yrpp_a_actions_api.h#L418) | `int32_t (__cdecl *initial_health)(int32_t initial,double clone_low,double clone_high)` | —
表成员 | [`YR_ActionsV1.hit_rule`](../modern/game/extensions/yrpp_a_actions_api.h#L423) | `int32_t (__cdecl *hit_rule)(int32_t warhead,uint32_t duration,uint32_t keep_cloak)` | —
表成员 | [`YR_ActionsV1.omni_aim`](../modern/game/extensions/yrpp_a_actions_api.h#L428) | `int32_t (__cdecl *omni_aim)(int32_t weapon,uint32_t flags)` | —
表成员 | [`YR_ActionsV1.fast_board`](../modern/game/extensions/yrpp_a_actions_api.h#L434) | `int32_t (__cdecl *fast_board)(int32_t distance)` | —
表成员 | [`YR_ActionsV1.quick_unload`](../modern/game/extensions/yrpp_a_actions_api.h#L439) | `int32_t (__cdecl *quick_unload)(YR_QuickReceiptV1 receipt,void* user)` | —
表成员 | [`YR_ActionsV1.slave_release`](../modern/game/extensions/yrpp_a_actions_api.h#L444) | `int32_t (__cdecl *slave_release)(uint32_t policy)` | —
表成员 | [`YR_ActionsV1.survivors`](../modern/game/extensions/yrpp_a_actions_api.h#L449) | `int32_t (__cdecl *survivors)(uint32_t flags)` | —
表成员 | [`YR_ActionsV1.boarding_heal`](../modern/game/extensions/yrpp_a_actions_api.h#L455) | `int32_t (__cdecl *boarding_heal)(int32_t kind,int32_t index,uint32_t enable)` | —
表成员 | [`YR_ActionsV1.reserve_dock`](../modern/game/extensions/yrpp_a_actions_api.h#L459) | `int32_t (__cdecl *reserve_dock)(uint32_t enable)` | —
表成员 | [`YR_ActionsV1.movement`](../modern/game/extensions/yrpp_a_actions_api.h#L460) | `int32_t (__cdecl *movement)(uint32_t key,int32_t value)` | —
表成员 | [`YR_ActionsV1.initial_facing`](../modern/game/extensions/yrpp_a_actions_api.h#L464) | `int32_t (__cdecl *initial_facing)(int32_t projectile,int32_t mode)` | —
表成员 | [`YR_ActionsV1.cabin`](../modern/game/extensions/yrpp_a_actions_api.h#L466) | `int32_t (__cdecl *cabin)(const YR_CabinV1*)` | —
表成员 | [`YR_ActionsV1.jet_tilt`](../modern/game/extensions/yrpp_a_actions_api.h#L467) | `int32_t (__cdecl *jet_tilt)(const YR_JetTiltV1*)` | —
表成员 | [`YR_ActionsV1.crush`](../modern/game/extensions/yrpp_a_actions_api.h#L469) | `int32_t (__cdecl *crush)(const YR_CrushV1*)` | —
表成员 | [`YR_ActionsV1.cloak`](../modern/game/extensions/yrpp_a_actions_api.h#L470) | `int32_t (__cdecl *cloak)(const YR_CloakV1*)` | —
表成员 · 可选 | [`YR_ActionsV1.read_seats`](../modern/game/extensions/yrpp_a_actions_api.h#L475) | `int32_t (__cdecl *read_seats)(const YR_TechnoRefV1* carrier, YR_SeatInfoV1* rows,uint32_t capacity,uint32_t* count)` | —
表成员 · 可选 | [`YR_ActionsV1.parasite`](../modern/game/extensions/yrpp_a_actions_api.h#L478) | `int32_t (__cdecl *parasite)(const YR_ParasiteV1*)` | —
表成员 · 可选 | [`YR_ActionsV1.scatter_parent`](../modern/game/extensions/yrpp_a_actions_api.h#L480) | `int32_t (__cdecl *scatter_parent)(uint64_t provider,YR_ScatterParentV1)` | —
表成员 · 可选 | [`YR_ActionsV1.animation_placement`](../modern/game/extensions/yrpp_a_actions_api.h#L482) | `int32_t (__cdecl *animation_placement)(uint64_t provider,YR_AnimationPlanV1,YR_AnimationResultV1)` | —
枚举 | [`YR_CARGO_TICK`](../modern/game/extensions/yrpp_a_actions_api.h#L489) | `enum { YR_CARGO_TICK=1, YR_CARGO_RETIRED=2 }` | —
结构 | [`YR_CargoNoticeV1`](../modern/game/extensions/yrpp_a_actions_api.h#L490) | `uint32_t struct_size,reason; YR_TechnoRefV1 actor; int32_t type,frame,passengers,emp,disabled` | —
回调类型 | [`YR_CargoWatchV1`](../modern/game/extensions/yrpp_a_actions_api.h#L495) | `typedef void (__cdecl *YR_CargoWatchV1)(void* user,const YR_CargoNoticeV1*)` | —
结构 | [`YR_CarrierActionsV1`](../modern/game/extensions/yrpp_a_actions_api.h#L496) | `YR_ActionsV1 base` | [D187](../modern/YRPP-X64-SDK.md?plain=1#L188)
表成员 | [`YR_CarrierActionsV1.watch_cargo`](../modern/game/extensions/yrpp_a_actions_api.h#L501) | `int32_t (__cdecl *watch_cargo)(YR_CargoWatchV1)` | [D207](../modern/YRPP-X64-SDK.md?plain=1#L412)
回调类型 | [`YR_RetiredV1`](../modern/game/extensions/yrpp_a_actions_api.h#L509) | `typedef void (__cdecl *YR_RetiredV1)(void* user,int32_t id)` | —
结构 | [`YR_RetirementActionsV1`](../modern/game/extensions/yrpp_a_actions_api.h#L510) | `YR_CarrierActionsV1 base` | —
表成员 | [`YR_RetirementActionsV1.watch_retirement`](../modern/game/extensions/yrpp_a_actions_api.h#L513) | `int32_t (__cdecl *watch_retirement)(uint64_t provider,YR_RetiredV1 callback)` | —
结构 | [`YR_QuickQuoteV1`](../modern/game/extensions/yrpp_a_actions_api.h#L522) | `uint32_t struct_size; int32_t credits; YR_TechnoRefV1 vehicle,dock; float amount[4]; int32_t price[4]; double multiplier` | —
结构 | [`YR_QuickCashV1`](../modern/game/extensions/yrpp_a_actions_api.h#L530) | `uint32_t struct_size; int32_t cash[4]` | —
回调类型 | [`YR_QuickQuoteFnV1`](../modern/game/extensions/yrpp_a_actions_api.h#L534) | `typedef int32_t (__cdecl *YR_QuickQuoteFnV1)(void*,const YR_QuickQuoteV1*,YR_QuickCashV1*)` | —
结构 | [`YR_QuickActionsV1`](../modern/game/extensions/yrpp_a_actions_api.h#L535) | `YR_RetirementActionsV1 base` | [D185](../modern/YRPP-X64-SDK.md?plain=1#L172)
表成员 | [`YR_QuickActionsV1.quick_quote`](../modern/game/extensions/yrpp_a_actions_api.h#L540) | `int32_t (__cdecl *quick_quote)(YR_QuickReceiptV1 receipt,YR_QuickQuoteFnV1 quote,void* user)` | —
枚举 | [`YR_SHOT_CUSTOM`](../modern/game/extensions/yrpp_a_actions_api.h#L548) | `enum { YR_SHOT_CUSTOM=1, YR_SHOT_PHYSICAL=2, YR_SHOT_THROUGH=4, YR_SHOT_MODIFIERS=8, YR_SHOT_IGNORE_WATER_FLOOR=16, YR_SHOT_MISSILE=32, YR_SHOT_SCATTER=64, YR_SHOT_BOMBARD_FAN=128, YR_SHOT_TRACING=256, YR_SHOT_DROP_LEAD=512, YR_SHOT_GROUND_FOOT=1024 }` | —
枚举 | [`YR_SHOT_DEFERRED_INITIAL`](../modern/game/extensions/yrpp_a_actions_api.h#L555) | `enum { YR_SHOT_DEFERRED_INITIAL=0x20000 }` | [D072](../modern/PHOBOS-EXTENSION.md?plain=1#L111)
枚举 | [`YR_SHOT_BURST`](../modern/game/extensions/yrpp_a_actions_api.h#L566) | `enum { YR_SHOT_BURST=-2, YR_SHOT_GEOMETRY=-3, YR_SHOT_APEX=-4, YR_SHOT_DISPERSE=-5 }` | [D070](../modern/PHOBOS-EXTENSION.md?plain=1#L86) [D073](../modern/PHOBOS-EXTENSION.md?plain=1#L127)
结构 | [`YR_ProjectileActionsV1`](../modern/game/extensions/yrpp_a_actions_api.h#L567) | `YR_QuickActionsV1 base` | [D074](../modern/PHOBOS-EXTENSION.md?plain=1#L135)
表成员 | [`YR_ProjectileActionsV1.bind_trajectory`](../modern/game/extensions/yrpp_a_actions_api.h#L569) | `int32_t (__cdecl *bind_trajectory)(int32_t type,uint32_t flags,int32_t distance)` | —
表成员 | [`YR_ProjectileActionsV1.shot_metrics`](../modern/game/extensions/yrpp_a_actions_api.h#L570) | `int32_t (__cdecl *shot_metrics)(int32_t id,int32_t base,int32_t* distance,int32_t* level_match)` | [D073](../modern/PHOBOS-EXTENSION.md?plain=1#L127)
枚举 | [`YR_GROUP_HOVER`](../modern/game/extensions/yrpp_a_actions_api.h#L580) | `enum { YR_GROUP_HOVER=1,YR_GROUP_CLICK=2 }` | —
结构 | [`YR_GroupOrderV1`](../modern/game/extensions/yrpp_a_actions_api.h#L581) | `uint32_t struct_size` | —
表成员 | [`YR_GroupOrderV1.enter`](../modern/game/extensions/yrpp_a_actions_api.h#L583) | `int32_t (__cdecl *enter)(uint32_t stage,uint32_t count,int32_t unit_type, int32_t owned,int32_t airborne)` | [D164](../modern/YRPP-X64-MODULES.md?plain=1#L145)
结构 | [`YR_ExperienceDisplayV1`](../modern/game/extensions/yrpp_a_actions_api.h#L591) | `uint32_t struct_size` | —
表成员 | [`YR_ExperienceDisplayV1.points`](../modern/game/extensions/yrpp_a_actions_api.h#L593) | `int32_t (__cdecl *points)(const char* type,int32_t cost,double ratio, double progress,double cap,int32_t* current,int32_t* maximum)` | —
枚举 | [`YR_BLINK_OWNER`](../modern/game/extensions/yrpp_a_actions_api.h#L604) | `enum { YR_BLINK_OWNER=1, YR_BLINK_ALLY=2, YR_BLINK_ENEMY=4, YR_BLINK_NEUTRAL=8 }` | —
结构 | [`YR_DisguiseViewV1`](../modern/game/extensions/yrpp_a_actions_api.h#L607) | `uint32_t struct_size` | —
表成员 | [`YR_DisguiseViewV1.audience`](../modern/game/extensions/yrpp_a_actions_api.h#L609) | `int32_t (__cdecl *audience)(const char* country)` | —
枚举 | [`YR_LOCAL_TOGGLE`](../modern/game/extensions/yrpp_a_actions_api.h#L614) | `enum { YR_LOCAL_TOGGLE=-1, YR_LOCAL_INSPECT=-2, YR_LOCAL_TOOL=-3, YR_LOCAL_INSPECT_SELECTED=-4, YR_LOCAL_TOOL_SELECTED=-5 }` | —
结构 | [`YR_LocalObjectV1`](../modern/game/extensions/yrpp_a_actions_api.h#L616) | `uint32_t struct_size; YR_TechnoRefV1 actor; const char* name; int32_t owner,type,health,maximum,ammo,mission,x,y,z,frame,hovered` | —
结构 | [`YR_LocalSessionV1`](../modern/game/extensions/yrpp_a_actions_api.h#L622) | `uint32_t struct_size` | —
表成员 | [`YR_LocalSessionV1.key`](../modern/game/extensions/yrpp_a_actions_api.h#L624) | `int32_t (__cdecl *key)(uint32_t key,uint32_t modifiers,int32_t held)` | —
表成员 | [`YR_LocalSessionV1.inspect`](../modern/game/extensions/yrpp_a_actions_api.h#L626) | `int32_t (__cdecl *inspect)(int32_t request,const YR_LocalObjectV1*)` | —
表成员 | [`YR_LocalSessionV1.delay`](../modern/game/extensions/yrpp_a_actions_api.h#L629) | `int32_t (__cdecl *delay)(int32_t frame,int32_t native_delay,int32_t campaign)` | —

### yrpp_a_api · [yrpp_a_api.h](../modern/game/extensions/yrpp_a_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_MODULE_FRAME`](../modern/game/extensions/yrpp_a_api.h#L14) | `enum { YR_MODULE_FRAME=0, YR_MODULE_EVENTS=32, YR_MODULE_BYTES=64, YR_MODULE_QUEUE=64, YR_MODULE_STATE=2097152, YR_MODULE_STATE_TOTAL=33554432, YR_MODULE_VARIABLES=4096 }` | —
结构 | [`YR_SimNoticeV1`](../modern/game/extensions/yrpp_a_api.h#L16) | `uint32_t struct_size, event; int32_t frame; uint32_t size; const uint8_t* data` | —
结构 | [`YR_SavedActorV1`](../modern/game/extensions/yrpp_a_api.h#L22) | `int32_t id, kind` | —
回调类型 | [`YR_RebindActorV1`](../modern/game/extensions/yrpp_a_api.h#L23) | `typedef int32_t (__cdecl *YR_RebindActorV1)(YR_SavedActorV1,YR_TechnoRefV1*)` | —
枚举 | [`YR_MISSION_BEGIN`](../modern/game/extensions/yrpp_a_api.h#L24) | `enum { YR_MISSION_BEGIN=1,YR_MISSION_OVERRIDE=2,YR_MISSION_RESUME=3,YR_MISSION_CANCEL=4 }` | —
结构 | [`YR_MissionNoticeV1`](../modern/game/extensions/yrpp_a_api.h#L25) | `uint32_t struct_size,reason; int32_t frame,previous,current,owner_id; YR_TechnoRefV1 actor,target,destination; int32_t destination_x,destination_y` | —
结构 | [`YR_SimModuleV1`](../modern/game/extensions/yrpp_a_api.h#L31) | `uint32_t struct_size, schema; uint64_t key, config; uint32_t event_mask, state_size; void* user` | [D198](../modern/YRPP-X64-SDK.md?plain=1#L298)
辅助回调 | [`YR_SimModuleV1.dispatch`](../modern/game/extensions/yrpp_a_api.h#L38) | `void (__cdecl *dispatch)(void*,uint64_t,const YR_SimNoticeV1*)` | —
辅助回调 | [`YR_SimModuleV1.save`](../modern/game/extensions/yrpp_a_api.h#L40) | `int32_t (__cdecl *save)(void*,uint8_t*,uint32_t)` | —
辅助回调 | [`YR_SimModuleV1.validate`](../modern/game/extensions/yrpp_a_api.h#L41) | `int32_t (__cdecl *validate)(void*,const uint8_t*,uint32_t)` | —
辅助回调 | [`YR_SimModuleV1.restore`](../modern/game/extensions/yrpp_a_api.h#L42) | `int32_t (__cdecl *restore)(void*,const uint8_t*,uint32_t,YR_RebindActorV1)` | —
辅助回调 | [`YR_SimModuleV1.clear`](../modern/game/extensions/yrpp_a_api.h#L43) | `void (__cdecl *clear)(void*)` | —
辅助回调 · 可选 | [`YR_SimModuleV1.configure`](../modern/game/extensions/yrpp_a_api.h#L45) | `void (__cdecl *configure)(void*,const YR_SidebarConfigV2*,int32_t kind,int32_t index,const char* name)` | —
辅助回调 | [`YR_SimModuleV1.mission`](../modern/game/extensions/yrpp_a_api.h#L47) | `void (__cdecl *mission)(void*,const YR_MissionNoticeV1*)` | —
枚举 | [`YR_DYNAMIC_DEFINE`](../modern/game/extensions/yrpp_a_api.h#L49) | `enum { YR_DYNAMIC_DEFINE=1, YR_DYNAMIC_READ=2, YR_DYNAMIC_WRITE=3 }` | —
枚举 | [`YR_DYNAMIC_PUT`](../modern/game/extensions/yrpp_a_api.h#L55) | `enum { YR_DYNAMIC_PUT=4, YR_DYNAMIC_GET_OR_ZERO=5 }` | —
结构 | [`YR_DictionaryV1`](../modern/game/extensions/yrpp_a_api.h#L56) | `uint32_t struct_size` | —
表成员 | [`YR_DictionaryV1.access`](../modern/game/extensions/yrpp_a_api.h#L58) | `int32_t (__cdecl *access)(uint64_t token,uint32_t scope,uint32_t operation,int32_t key,int32_t* value)` | —
结构 | [`YR_ModulesV1`](../modern/game/extensions/yrpp_a_api.h#L60) | `uint32_t struct_size` | —
表成员 | [`YR_ModulesV1.subscribe`](../modern/game/extensions/yrpp_a_api.h#L63) | `int32_t (__cdecl *subscribe)(const YR_SimModuleV1*)` | —
表成员 | [`YR_ModulesV1.enqueue`](../modern/game/extensions/yrpp_a_api.h#L65) | `int32_t (__cdecl *enqueue)(uint64_t,uint32_t event,const uint8_t*,uint32_t size)` | —
表成员 | [`YR_ModulesV1.variable`](../modern/game/extensions/yrpp_a_api.h#L67) | `int32_t (__cdecl *variable)(uint64_t,uint32_t operation,int32_t key,int32_t* value)` | —
表成员 | [`YR_ModulesV1.persist`](../modern/game/extensions/yrpp_a_api.h#L68) | `int32_t (__cdecl *persist)(const YR_TechnoRefV1*,YR_SavedActorV1*)` | —
表成员 | [`YR_ModulesV1.toggle_power`](../modern/game/extensions/yrpp_a_api.h#L71) | `int32_t (__cdecl *toggle_power)(const YR_TechnoRefV1*)` | —
结构 | [`YR_WorldTypeV1`](../modern/game/extensions/yrpp_a_api.h#L73) | `uint64_t generation; int32_t kind,index` | —
结构 | [`YR_WorldHouseV1`](../modern/game/extensions/yrpp_a_api.h#L74) | `uint64_t generation; int32_t slot,id` | —
结构 | [`YR_WorldCellV1`](../modern/game/extensions/yrpp_a_api.h#L75) | `int32_t x,y,layer` | [D202](../modern/YRPP-X64-SDK.md?plain=1#L372)
结构 | [`YR_ManifestV1`](../modern/game/extensions/yrpp_a_api.h#L76) | `uint32_t count,capacity; YR_TechnoRefV1 member` | —
枚举 | [`YR_ORDER_MOVE`](../modern/game/extensions/yrpp_a_api.h#L80) | `enum { YR_ORDER_MOVE=1,YR_ORDER_GUARD=2,YR_ORDER_ATTACK=3,YR_ORDER_DEPLOY=4,YR_ORDER_STOP=5 }` | —
结构 | [`YR_WorldOrderV1`](../modern/game/extensions/yrpp_a_api.h#L81) | `uint32_t struct_size,action; YR_TechnoRefV1 subject,target; YR_WorldCellV1 cell; int32_t expected_owner,expected_type` | —
结构 | [`YR_OccupancyV1`](../modern/game/extensions/yrpp_a_api.h#L87) | `YR_TechnoRefV1 building; int32_t terrain_id,terrain_type,bridge,level` | —
枚举 | [`YR_FOOTPRINT_TERRAIN`](../modern/game/extensions/yrpp_a_api.h#L91) | `enum { YR_FOOTPRINT_TERRAIN=4, YR_BRIDGE_NONE=0, YR_BRIDGE_BLOCKED=1, YR_BRIDGE_OPEN=2 }` | —
结构 | [`YR_OffsetV1`](../modern/game/extensions/yrpp_a_api.h#L92) | `int32_t x,y` | —
结构 | [`YR_WorldV1`](../modern/game/extensions/yrpp_a_api.h#L96) | `uint32_t struct_size` | [D202](../modern/YRPP-X64-SDK.md?plain=1#L372)
表成员 | [`YR_WorldV1.manifest`](../modern/game/extensions/yrpp_a_api.h#L99) | `int32_t (__cdecl *manifest)(const YR_TechnoRefV1*,int32_t index,YR_ManifestV1*)` | —
表成员 | [`YR_WorldV1.board`](../modern/game/extensions/yrpp_a_api.h#L100) | `int32_t (__cdecl *board)(uint64_t,const YR_TechnoRefV1*,const YR_TechnoRefV1*)` | —
表成员 | [`YR_WorldV1.unload`](../modern/game/extensions/yrpp_a_api.h#L101) | `int32_t (__cdecl *unload)(uint64_t,const YR_TechnoRefV1*,const YR_TechnoRefV1*,YR_WorldCellV1)` | —
表成员 | [`YR_WorldV1.convert`](../modern/game/extensions/yrpp_a_api.h#L102) | `int32_t (__cdecl *convert)(uint64_t,const YR_TechnoRefV1*,YR_WorldTypeV1,YR_TechnoRefV1*)` | —
表成员 | [`YR_WorldV1.order`](../modern/game/extensions/yrpp_a_api.h#L103) | `int32_t (__cdecl *order)(uint64_t,const YR_WorldOrderV1*)` | —
表成员 | [`YR_WorldV1.spawn`](../modern/game/extensions/yrpp_a_api.h#L104) | `int32_t (__cdecl *spawn)(uint64_t,YR_WorldTypeV1,YR_WorldHouseV1,YR_WorldCellV1,uint32_t facing,YR_TechnoRefV1*)` | —
表成员 | [`YR_WorldV1.occupancy`](../modern/game/extensions/yrpp_a_api.h#L105) | `int32_t (__cdecl *occupancy)(uint64_t generation,YR_WorldCellV1,YR_OccupancyV1*)` | —
表成员 | [`YR_WorldV1.garrison`](../modern/game/extensions/yrpp_a_api.h#L106) | `int32_t (__cdecl *garrison)(const YR_TechnoRefV1*,int32_t index,YR_ManifestV1*)` | —
表成员 | [`YR_WorldV1.release_boarding`](../modern/game/extensions/yrpp_a_api.h#L107) | `int32_t (__cdecl *release_boarding)(uint64_t,const YR_TechnoRefV1*,const YR_TechnoRefV1*)` | —
表成员 | [`YR_WorldV1.footprint`](../modern/game/extensions/yrpp_a_api.h#L110) | `int32_t (__cdecl *footprint)(YR_WorldTypeV1,YR_OffsetV1*,uint32_t capacity)` | —

### yrpp_a_refs_api · [yrpp_a_refs_api.h](../modern/game/extensions/yrpp_a_refs_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_REF_BULLET`](../modern/game/extensions/yrpp_a_refs_api.h#L9) | `enum { YR_REF_BULLET=1, YR_REF_ANIM, YR_REF_PARTICLE, YR_REF_SYSTEM, YR_REF_TERRAIN, YR_REF_ALL=31 }` | —
结构 | [`YR_ObjectRefV1`](../modern/game/extensions/yrpp_a_refs_api.h#L11) | `uint64_t generation,registration; int32_t id; uint32_t kind` | —
结构 | [`YR_SavedObjectV1`](../modern/game/extensions/yrpp_a_refs_api.h#L17) | `uint32_t kind,ordinal; int32_t identity` | —
枚举 | [`YR_TYPE_INFANTRY`](../modern/game/extensions/yrpp_a_refs_api.h#L18) | `enum { YR_TYPE_INFANTRY=0,YR_TYPE_UNIT,YR_TYPE_AIRCRAFT,YR_TYPE_BUILDING, YR_TYPE_TERRAIN,YR_TYPE_ANIM,YR_TYPE_BULLET,YR_TYPE_PARTICLE, YR_TYPE_SYSTEM,YR_TYPE_WEAPON,YR_TYPE_WARHEAD,YR_TYPE_SUPER }` | —
结构 | [`YR_SavedTypeV1`](../modern/game/extensions/yrpp_a_refs_api.h#L21) | `int32_t kind,index; char name[32]` | —
结构 | [`YR_SavedHouseV1`](../modern/game/extensions/yrpp_a_refs_api.h#L22) | `int32_t slot,id` | —
结构 | [`YR_ReferencesV1`](../modern/game/extensions/yrpp_a_refs_api.h#L24) | `uint32_t struct_size` | —
表成员 | [`YR_ReferencesV1.track`](../modern/game/extensions/yrpp_a_refs_api.h#L27) | `int32_t (__cdecl *track)(uint32_t mask)` | —
表成员 | [`YR_ReferencesV1.find`](../modern/game/extensions/yrpp_a_refs_api.h#L28) | `int32_t (__cdecl *find)(uint32_t kind,int32_t id,YR_ObjectRefV1*)` | —
表成员 | [`YR_ReferencesV1.valid`](../modern/game/extensions/yrpp_a_refs_api.h#L29) | `int32_t (__cdecl *valid)(const YR_ObjectRefV1*)` | —
表成员 | [`YR_ReferencesV1.persist`](../modern/game/extensions/yrpp_a_refs_api.h#L31) | `int32_t (__cdecl *persist)(const YR_ObjectRefV1*,YR_SavedObjectV1*)` | —
表成员 | [`YR_ReferencesV1.bind`](../modern/game/extensions/yrpp_a_refs_api.h#L33) | `int32_t (__cdecl *bind)(const YR_SavedObjectV1*,YR_ObjectRefV1*)` | —
表成员 | [`YR_ReferencesV1.save_type`](../modern/game/extensions/yrpp_a_refs_api.h#L34) | `int32_t (__cdecl *save_type)(YR_WorldTypeV1,YR_SavedTypeV1*)` | —
表成员 | [`YR_ReferencesV1.bind_type`](../modern/game/extensions/yrpp_a_refs_api.h#L35) | `int32_t (__cdecl *bind_type)(const YR_SavedTypeV1*,YR_WorldTypeV1*)` | —
表成员 | [`YR_ReferencesV1.save_house`](../modern/game/extensions/yrpp_a_refs_api.h#L36) | `int32_t (__cdecl *save_house)(YR_WorldHouseV1,YR_SavedHouseV1*)` | —
表成员 | [`YR_ReferencesV1.bind_house`](../modern/game/extensions/yrpp_a_refs_api.h#L37) | `int32_t (__cdecl *bind_house)(const YR_SavedHouseV1*,YR_WorldHouseV1*)` | —

### yrpp_a_space_api · [yrpp_a_space_api.h](../modern/game/extensions/yrpp_a_space_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_SPACE_CELLS`](../modern/game/extensions/yrpp_a_space_api.h#L9) | `enum { YR_SPACE_CELLS=128, YR_SPACE_RADIUS=16, YR_SPACE_RESERVATIONS=1024 }` | —
结构 | [`YR_FootprintRectV1`](../modern/game/extensions/yrpp_a_space_api.h#L10) | `uint32_t struct_size; uint32_t spacing; YR_WorldTypeV1 type; int32_t anchor_x,anchor_y; int32_t x,y,width,height; uint32_t include_bib` | [D200](../modern/YRPP-X64-SDK.md?plain=1#L352)
结构 | [`YR_SpatialHitV1`](../modern/game/extensions/yrpp_a_space_api.h#L18) | `YR_TechnoRefV1 object; YR_WorldCellV1 cell; int32_t owner` | —
结构 | [`YR_SweepV1`](../modern/game/extensions/yrpp_a_space_api.h#L23) | `uint32_t struct_size,count; YR_TechnoRefV1 actor; int32_t expected_owner,expected_type; const YR_WorldCellV1* cells` | —
结构 | [`YR_TrackOrderV1`](../modern/game/extensions/yrpp_a_space_api.h#L29) | `uint32_t struct_size; int32_t track,expected_owner,expected_type; YR_TechnoRefV1 actor; YR_WorldCellV1 destination; int32_t offset_x,offset_y` | —
结构 | [`YR_DockV1`](../modern/game/extensions/yrpp_a_space_api.h#L45) | `uint32_t struct_size,slot; YR_TechnoRefV1 host,client; int32_t host_owner,client_owner` | —
结构 | [`YR_PoseV1`](../modern/game/extensions/yrpp_a_space_api.h#L50) | `uint32_t struct_size; int32_t owner,type,x,y,z,body,turret,layer` | —
结构 | [`YR_BridgeV1`](../modern/game/extensions/yrpp_a_space_api.h#L54) | `uint32_t struct_size; int32_t index,from_x,from_y,to_x,to_y,passable` | —
枚举 | [`YR_MOBILE_TRANSPORTED`](../modern/game/extensions/yrpp_a_space_api.h#L58) | `enum { YR_MOBILE_TRANSPORTED=1, YR_MOBILE_BUNKER=2, YR_MOBILE_SLAVE=4, YR_MOBILE_ENTER_ABSORBER=8, YR_MOBILE_ENTER_OCCUPIABLE=16, YR_MOBILE_GARRISON=32, YR_MOBILE_DEACTIVATED=64, YR_MOBILE_WARPING_OUT=128, YR_MOBILE_SPAWN_OWNER=256, YR_MOBILE_GATHERER=512, YR_MOBILE_SPAWNED=1024, YR_MOBILE_MISSILE=2048, YR_MOBILE_HARVESTER=4096, YR_MOBILE_WEEDER=8192, YR_MOBILE_NAVAL=16384, YR_MOBILE_INITIATED=32768, YR_MOBILE_RECRUITABLE=65536, YR_MOBILE_HAS_TARGET=131072, YR_MOBILE_HAS_DESTINATION=262144, YR_MOBILE_TEAM=524288 }` | —
结构 | [`YR_MobileSlotV1`](../modern/game/extensions/yrpp_a_space_api.h#L67) | `uint32_t struct_size,flags; int32_t total,type,team,mission,queued,x,y,z; YR_WorldHouseV1 owner; YR_TechnoRefV1 object,target` | —
结构 | [`YR_SpaceV1`](../modern/game/extensions/yrpp_a_space_api.h#L73) | `uint32_t struct_size` | —
表成员 | [`YR_SpaceV1.range`](../modern/game/extensions/yrpp_a_space_api.h#L75) | `int32_t (__cdecl *range)(uint64_t generation,YR_WorldCellV1 center,uint32_t radius, YR_SpatialHitV1* hits,uint32_t capacity)` | —
表成员 | [`YR_SpaceV1.check`](../modern/game/extensions/yrpp_a_space_api.h#L77) | `int32_t (__cdecl *check)(const YR_SweepV1*,uint32_t* blocked_index)` | —
表成员 | [`YR_SpaceV1.reserve`](../modern/game/extensions/yrpp_a_space_api.h#L78) | `int32_t (__cdecl *reserve)(uint64_t token,const YR_SweepV1*,uint32_t* blocked_index)` | —
表成员 | [`YR_SpaceV1.release`](../modern/game/extensions/yrpp_a_space_api.h#L79) | `int32_t (__cdecl *release)(uint64_t token,const YR_TechnoRefV1*)` | —
表成员 | [`YR_SpaceV1.claimant`](../modern/game/extensions/yrpp_a_space_api.h#L80) | `int32_t (__cdecl *claimant)(uint64_t generation,YR_WorldCellV1,YR_TechnoRefV1*)` | —
表成员 | [`YR_SpaceV1.waypoint`](../modern/game/extensions/yrpp_a_space_api.h#L81) | `int32_t (__cdecl *waypoint)(uint64_t generation,int32_t index,int32_t layer,YR_WorldCellV1*)` | [D202](../modern/YRPP-X64-SDK.md?plain=1#L372)
表成员 | [`YR_SpaceV1.force_track`](../modern/game/extensions/yrpp_a_space_api.h#L83) | `int32_t (__cdecl *force_track)(uint64_t token,const YR_TrackOrderV1*)` | —
表成员 | [`YR_SpaceV1.dock`](../modern/game/extensions/yrpp_a_space_api.h#L84) | `int32_t (__cdecl *dock)(uint64_t token,const YR_DockV1*,int32_t release)` | —
表成员 | [`YR_SpaceV1.holder`](../modern/game/extensions/yrpp_a_space_api.h#L85) | `int32_t (__cdecl *holder)(const YR_TechnoRefV1* host,uint32_t slot,YR_TechnoRefV1* out)` | —
表成员 | [`YR_SpaceV1.pose`](../modern/game/extensions/yrpp_a_space_api.h#L86) | `int32_t (__cdecl *pose)(const YR_TechnoRefV1*,YR_PoseV1*)` | —
表成员 | [`YR_SpaceV1.air_range`](../modern/game/extensions/yrpp_a_space_api.h#L89) | `int32_t (__cdecl *air_range)(uint64_t generation,YR_WorldCellV1 center,uint32_t radius, YR_SpatialHitV1* hits,uint32_t capacity)` | —
表成员 | [`YR_SpaceV1.bridge`](../modern/game/extensions/yrpp_a_space_api.h#L94) | `int32_t (__cdecl *bridge)(uint64_t generation,YR_WorldCellV1 center,uint32_t distance, int32_t start,YR_BridgeV1* out)` | —
表成员 · 可选 | [`YR_SpaceV1.mobile`](../modern/game/extensions/yrpp_a_space_api.h#L102) | `int32_t (__cdecl *mobile)(uint64_t generation,int32_t slot,YR_MobileSlotV1* out)` | [D199](../modern/YRPP-X64-SDK.md?plain=1#L337)
表成员 · 可选 | [`YR_SpaceV1.overlaps_rect`](../modern/game/extensions/yrpp_a_space_api.h#L106) | `int32_t (__cdecl *overlaps_rect)(const YR_FootprintRectV1*,int32_t* out)` | [D200](../modern/YRPP-X64-SDK.md?plain=1#L352)

### yrpp_a_sync_api · [yrpp_a_sync_api.h](../modern/game/extensions/yrpp_a_sync_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_SyncInputV1`](../modern/game/extensions/yrpp_a_sync_api.h#L12) | `uint32_t struct_size,key,modifiers; int32_t frame,house_slot,house_id` | —
回调类型 | [`YR_ModuleInputV1`](../modern/game/extensions/yrpp_a_sync_api.h#L16) | `typedef void (__cdecl *YR_ModuleInputV1)(void*,const YR_SyncInputV1*)` | —
结构 | [`YR_SyncOptionsV1`](../modern/game/extensions/yrpp_a_sync_api.h#L17) | `uint32_t struct_size,wire_mask; uint64_t provider,configuration` | —
辅助回调 | [`YR_SyncOptionsV1.input`](../modern/game/extensions/yrpp_a_sync_api.h#L20) | `YR_ModuleInputV1 input` | —
辅助回调 | [`YR_SyncOptionsV1.state_word`](../modern/game/extensions/yrpp_a_sync_api.h#L23) | `uint64_t (__cdecl *state_word)(void*)` | —
结构 | [`YR_SyncNoticeV1`](../modern/game/extensions/yrpp_a_sync_api.h#L27) | `YR_SimNoticeV1 base; int32_t source_slot,source_id; uint32_t sequence; int32_t accepted_frame; YR_TechnoRefV1 selected` | [D198](../modern/YRPP-X64-SDK.md?plain=1#L298)
结构 | [`YR_ModuleSyncV1`](../modern/game/extensions/yrpp_a_sync_api.h#L36) | `uint32_t struct_size` | —
表成员 | [`YR_ModuleSyncV1.enable`](../modern/game/extensions/yrpp_a_sync_api.h#L38) | `int32_t (__cdecl *enable)(const YR_SyncOptionsV1*)` | —
表成员 | [`YR_ModuleSyncV1.submit`](../modern/game/extensions/yrpp_a_sync_api.h#L39) | `int32_t (__cdecl *submit)(uint32_t event,const uint8_t* data,uint32_t length)` | —
表成员 · 可选 | [`YR_ModuleSyncV1.submit_selection`](../modern/game/extensions/yrpp_a_sync_api.h#L43) | `int32_t (__cdecl *submit_selection)(uint32_t event,const uint8_t* data,uint32_t length)` | —

### yrpp_b2_pipeline · [yrpp_b2_pipeline.h](../modern/game/extensions/yrpp_b2_pipeline.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_PLAN_ROUTES`](../modern/game/extensions/yrpp_b2_pipeline.h#L13) | `enum { YR_PLAN_ROUTES=1, YR_PLAN_GRAPH, YR_PLAN_QUEUE, YR_PLAN_EFFECTS, YR_PLAN_CHARGE, YR_PLAN_RALLY }` | —
枚举 | [`YR_PLAN_ROUTE`](../modern/game/extensions/yrpp_b2_pipeline.h#L15) | `enum { YR_PLAN_ROUTE=1, YR_PLAN_MEMBER, YR_PLAN_WEIGHT, YR_PLAN_EDGE, YR_PLAN_NODE, YR_PLAN_GATE }` | —
结构 | [`YR_PlanItemV1`](../modern/game/extensions/yrpp_b2_pipeline.h#L17) | `int32_t kind,a,b,c,d; double value; const char* name` | —
回调类型 | [`YR_PlanSinkV1`](../modern/game/extensions/yrpp_b2_pipeline.h#L22) | `typedef int32_t (__cdecl *YR_PlanSinkV1)(void*,const char* key,const char* value)` | —
结构 | [`YR_PlanInputV1`](../modern/game/extensions/yrpp_b2_pipeline.h#L23) | `uint32_t struct_size; void* context` | —
辅助回调 | [`YR_PlanInputV1.visit`](../modern/game/extensions/yrpp_b2_pipeline.h#L29) | `int32_t (__cdecl *visit)(void*,const char*,void*,YR_PlanSinkV1)` | —
辅助回调 | [`YR_PlanInputV1.emit`](../modern/game/extensions/yrpp_b2_pipeline.h#L32) | `int32_t (__cdecl *emit)(void*,const YR_PlanItemV1*)` | —
结构 | [`YR_PipelineV1`](../modern/game/extensions/yrpp_b2_pipeline.h#L53) | `uint32_t struct_size,semantics` | —
表成员 | [`YR_PipelineV1.compile`](../modern/game/extensions/yrpp_b2_pipeline.h#L55) | `int32_t (__cdecl *compile)(int32_t domain,const YR_PlanInputV1*)` | —
表成员 | [`YR_PipelineV1.choose`](../modern/game/extensions/yrpp_b2_pipeline.h#L56) | `int32_t (__cdecl *choose)(int32_t domain,const YR_PlanItemV1*,uint32_t count,int32_t* out)` | —

### yrpp_b2_plans · [yrpp_b2_plans.h](../modern/game/extensions/yrpp_b2_plans.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_WeedPlanV1`](../modern/game/extensions/yrpp_b2_plans.h#L15) | `uint32_t struct_size; int32_t amount, storage_timer, near_frames, far_frames; double threshold` | —
结构 | [`YR_SuperPlansV1`](../modern/game/extensions/yrpp_b2_plans.h#L20) | `YR_SuperRulesV1 base` | —
表成员 | [`YR_SuperPlansV1.tab`](../modern/game/extensions/yrpp_b2_plans.h#L22) | `int32_t (__cdecl *tab)(const YR_RuleSourceV1*,int32_t*)` | —
表成员 | [`YR_SuperPlansV1.weeds`](../modern/game/extensions/yrpp_b2_plans.h#L25) | `int32_t (__cdecl *weeds)(const YR_RuleSourceV1*,const YR_SuperDeliveryDataV1*,int32_t capacity,YR_WeedPlanV1*)` | —
枚举 | [`YR_B2_SUPER`](../modern/game/extensions/yrpp_b2_plans.h#L28) | `enum { YR_B2_SUPER, YR_B2_WEAPONS, YR_B2_HELIPAD, YR_B2_BARRACKS, YR_B2_NAVAL }` | —
枚举 | [`YR_B2_SKIP`](../modern/game/extensions/yrpp_b2_plans.h#L29) | `enum { YR_B2_SKIP, YR_B2_KEEP, YR_B2_COMMIT }` | —
结构 | [`YR_ExpansionPlanV1`](../modern/game/extensions/yrpp_b2_plans.h#L30) | `uint32_t struct_size; int32_t stall, retry, compact; int32_t order[5]` | —
结构 | [`YR_AIPlansV1`](../modern/game/extensions/yrpp_b2_plans.h#L40) | `YR_AIPlanningV1 base` | [D183](../modern/YRPP-X64-SDK.md?plain=1#L158)
表成员 | [`YR_AIPlansV1.weight`](../modern/game/extensions/yrpp_b2_plans.h#L43) | `int32_t (__cdecl *weight)(const char* country,const char* route,const char* text,int32_t*)` | —
表成员 | [`YR_AIPlansV1.route`](../modern/game/extensions/yrpp_b2_plans.h#L45) | `int32_t (__cdecl *route)(const char* country,const int32_t* ends,uint32_t count,int32_t roll,int32_t*)` | —
表成员 | [`YR_AIPlansV1.allow`](../modern/game/extensions/yrpp_b2_plans.h#L47) | `int32_t (__cdecl *allow)(const char* route,const char* building,int32_t listed,int32_t*)` | —
表成员 | [`YR_AIPlansV1.root_rank`](../modern/game/extensions/yrpp_b2_plans.h#L49) | `int32_t (__cdecl *root_rank)(int32_t owner,int32_t building,int32_t build_const_index,int32_t*)` | —
表成员 | [`YR_AIPlansV1.expansion`](../modern/game/extensions/yrpp_b2_plans.h#L50) | `int32_t (__cdecl *expansion)(const YR_SidebarConfigV2*,YR_ExpansionPlanV1*)` | —
表成员 | [`YR_AIPlansV1.demand`](../modern/game/extensions/yrpp_b2_plans.h#L51) | `int32_t (__cdecl *demand)(int32_t owner,int32_t building,int32_t roster,int32_t*)` | —
表成员 | [`YR_AIPlansV1.site`](../modern/game/extensions/yrpp_b2_plans.h#L54) | `int32_t (__cdecl *site)(int32_t owner,int32_t x,int32_t y,int32_t ore,int32_t has_choice,int32_t*)` | —
枚举 | [`YR_B2_ANY`](../modern/game/extensions/yrpp_b2_plans.h#L60) | `enum { YR_B2_ANY=1, YR_B2_STRUCTURE, YR_B2_GATHERER, YR_B2_INFANTRY, YR_B2_VEHICLE, YR_B2_FACTORY, YR_B2_DEFENSE, YR_B2_THREAT, YR_B2_POWER, YR_B2_OCCUPIED, YR_B2_ENGINEER, YR_B2_REFINERY, YR_B2_MIND_CONTROL, YR_B2_AIR, YR_B2_WATER, YR_B2_DISRUPTOR, YR_B2_GROUND_VEHICLE, YR_B2_ECONOMY, YR_B2_INFANTRY_FACTORY, YR_B2_LAND_FACTORY, YR_B2_AIR_FACTORY, YR_B2_RADAR, YR_B2_TECH, YR_B2_SHIPYARD, YR_B2_SUPER_SITE, YR_B2_BASE, YR_B2_PASSIVE, YR_B2_GAP, YR_B2_JAMMER, YR_B2_INHIBITOR, YR_B2_WATER_FOOT, YR_B2_MOBILE_OR_RESOURCE, YR_B2_CAPTURE, YR_B2_IN_RANGE, YR_B2_UNIT_FACTORY, YR_B2_NON_DEFENSE, YR_B2_BRIDGE_REPAIR, YR_B2_DEPLOY_FACTORY, YR_B2_DEPLOY_LAND, YR_B2_LAND }` | —
结构 | [`YR_TargetPlanV1`](../modern/game/extensions/yrpp_b2_plans.h#L71) | `uint32_t struct_size; int32_t predicate,neutral,threat_scale,weapon_scale` | —
枚举 | [`YR_B2_SCORE_ALL`](../modern/game/extensions/yrpp_b2_plans.h#L75) | `enum { YR_B2_SCORE_ALL, YR_B2_SAMPLE_TYPE, YR_B2_SAMPLE_OBJECT }` | —
回调类型 | [`YR_ChronoTypeV1`](../modern/game/extensions/yrpp_b2_plans.h#L78) | `typedef int32_t (__cdecl *YR_ChronoTypeV1)(int32_t index,const char** name,int32_t* successor)` | —
结构 | [`YR_TeamPlansV1`](../modern/game/extensions/yrpp_b2_plans.h#L79) | `YR_AIPlansV1 base` | [D183](../modern/YRPP-X64-SDK.md?plain=1#L158)
表成员 | [`YR_TeamPlansV1.target`](../modern/game/extensions/yrpp_b2_plans.h#L81) | `int32_t (__cdecl *target)(int32_t script_mask,YR_TargetPlanV1*)` | —
表成员 | [`YR_TeamPlansV1.sample`](../modern/game/extensions/yrpp_b2_plans.h#L83) | `int32_t (__cdecl *sample)(int32_t action,int32_t argument,int32_t random,int32_t*)` | —
表成员 | [`YR_TeamPlansV1.retry_frames`](../modern/game/extensions/yrpp_b2_plans.h#L84) | `int32_t (__cdecl *retry_frames)(int32_t action,int32_t remaining,int32_t*)` | —
表成员 | [`YR_TeamPlansV1.arrived`](../modern/game/extensions/yrpp_b2_plans.h#L85) | `int32_t (__cdecl *arrived)(int32_t mode,int32_t leader,int32_t nearby,int32_t eligible,int32_t*)` | —
表成员 | [`YR_TeamPlansV1.reward`](../modern/game/extensions/yrpp_b2_plans.h#L86) | `int32_t (__cdecl *reward)(int32_t pending,int32_t* award,int32_t* retain)` | —
表成员 | [`YR_TeamPlansV1.enemy`](../modern/game/extensions/yrpp_b2_plans.h#L87) | `int32_t (__cdecl *enemy)(int32_t mode,int32_t*)` | —
表成员 | [`YR_TeamPlansV1.timeout`](../modern/game/extensions/yrpp_b2_plans.h#L88) | `int32_t (__cdecl *timeout)(int32_t period,int32_t* repeat,int32_t* guard)` | —
表成员 | [`YR_TeamPlansV1.raid`](../modern/game/extensions/yrpp_b2_plans.h#L89) | `int32_t (__cdecl *raid)(const YR_SidebarConfigV2*,uint32_t*)` | —
表成员 | [`YR_TeamPlansV1.chrono`](../modern/game/extensions/yrpp_b2_plans.h#L90) | `int32_t (__cdecl *chrono)(const YR_SidebarConfigV2*,int32_t count,YR_ChronoTypeV1,int32_t* sphere,int32_t* warp)` | —
表成员 | [`YR_TeamPlansV1.condition`](../modern/game/extensions/yrpp_b2_plans.h#L93) | `int32_t (__cdecl *condition)(const char* type,const char* house,const char* op, uint32_t* kind,uint32_t* subject,uint32_t* comparison)` | —
表成员 | [`YR_TeamPlansV1.levels`](../modern/game/extensions/yrpp_b2_plans.h#L96) | `int32_t (__cdecl *levels)(int32_t raw,int32_t global_respect,const char* respect, const char* low,const char* high,int32_t* minimum,int32_t* maximum)` | —
回调类型 | [`YR_PlanBoolV1`](../modern/game/extensions/yrpp_b2_plans.h#L100) | `typedef int32_t (__cdecl *YR_PlanBoolV1)(void* context,const char* section,const char* key,int32_t fallback)` | —
结构 | [`YR_ExportPlanV1`](../modern/game/extensions/yrpp_b2_plans.h#L101) | `uint32_t struct_size; int32_t enabled; char local_name[64],global_name[64]` | —
结构 | [`YR_BannerStyleV1`](../modern/game/extensions/yrpp_b2_plans.h#L108) | `uint32_t struct_size; char pcx[128],shp[128],palette[128],csf[128]; int32_t duration,delay,format,rgb,background,refresh,clamp,horizontal,vertical` | —
枚举 | [`YR_B2_ANGER_EDIT`](../modern/game/extensions/yrpp_b2_plans.h#L113) | `enum { YR_B2_ANGER_EDIT, YR_B2_ANGER_CLEAR, YR_B2_ANGER_SKIP }` | —
枚举 | [`YR_B2_BANNER_SKIP`](../modern/game/extensions/yrpp_b2_plans.h#L114) | `enum { YR_B2_BANNER_SKIP, YR_B2_BANNER_LOCAL, YR_B2_BANNER_GLOBAL, YR_B2_BANNER_DELETE }` | —
结构 | [`YR_MapPlansV1`](../modern/game/extensions/yrpp_b2_plans.h#L115) | `YR_WorldRulesV1 base` | —
表成员 | [`YR_MapPlansV1.save`](../modern/game/extensions/yrpp_b2_plans.h#L118) | `int32_t (__cdecl *save)(int32_t id,const char* label,void* context,YR_PlanBoolV1 read,int32_t* enabled)` | —
表成员 | [`YR_MapPlansV1.variables`](../modern/game/extensions/yrpp_b2_plans.h#L119) | `int32_t (__cdecl *variables)(int32_t ending,void* context,YR_PlanBoolV1 read,YR_ExportPlanV1*)` | —
表成员 | [`YR_MapPlansV1.anger`](../modern/game/extensions/yrpp_b2_plans.h#L121) | `int32_t (__cdecl *anger)(int32_t action,int32_t* op,int32_t* include_allies)` | —
表成员 | [`YR_MapPlansV1.radar`](../modern/game/extensions/yrpp_b2_plans.h#L122) | `int32_t (__cdecl *radar)(int32_t human,int32_t mode,int32_t* apply)` | —
表成员 | [`YR_MapPlansV1.style`](../modern/game/extensions/yrpp_b2_plans.h#L125) | `int32_t (__cdecl *style)(const YR_SidebarConfigV2*,const char* section,YR_BannerStyleV1*)` | —
表成员 | [`YR_MapPlansV1.banner`](../modern/game/extensions/yrpp_b2_plans.h#L127) | `int32_t (__cdecl *banner)(int32_t action,int32_t* op,int32_t* restart)` | —
枚举 | [`YR_B2_DEPLOY_SEARCH`](../modern/game/extensions/yrpp_b2_plans.h#L130) | `enum { YR_B2_DEPLOY_SEARCH, YR_B2_DEPLOY_WAIT, YR_B2_DEPLOY_NATIVE }` | —
结构 | [`YR_DeployStyleV1`](../modern/game/extensions/yrpp_b2_plans.h#L131) | `uint32_t struct_size; char animation[128],shape[128],palette[128]; int32_t x,y,z` | —
结构 | [`YR_LimitPlanV1`](../modern/game/extensions/yrpp_b2_plans.h#L136) | `uint32_t struct_size,flags; int32_t factor,ceiling` | —
回调类型 | [`YR_LimitEmitV1`](../modern/game/extensions/yrpp_b2_plans.h#L143) | `typedef int32_t (__cdecl *YR_LimitEmitV1)(void*,const char* name,int32_t weight,int32_t limit,int32_t extra)` | —
结构 | [`YR_BuildPlansV1`](../modern/game/extensions/yrpp_b2_plans.h#L144) | `YR_MapPlansV1 base` | —
表成员 | [`YR_BuildPlansV1.deploy`](../modern/game/extensions/yrpp_b2_plans.h#L146) | `int32_t (__cdecl *deploy)(int32_t unit_type,int32_t building_type,int32_t* blocked_action)` | —
表成员 | [`YR_BuildPlansV1.preview`](../modern/game/extensions/yrpp_b2_plans.h#L147) | `int32_t (__cdecl *preview)(const YR_SidebarConfigV2*,const char* type,YR_DeployStyleV1*)` | —
表成员 | [`YR_BuildPlansV1.crate`](../modern/game/extensions/yrpp_b2_plans.h#L148) | `int32_t (__cdecl *crate)(const YR_SidebarConfigV2*,const char* type,int32_t* powerup)` | —
表成员 | [`YR_BuildPlansV1.has_limit`](../modern/game/extensions/yrpp_b2_plans.h#L151) | `int32_t (__cdecl *has_limit)(const YR_SidebarConfigV2*,const char* type,int32_t* out)` | —
表成员 | [`YR_BuildPlansV1.limit`](../modern/game/extensions/yrpp_b2_plans.h#L152) | `int32_t (__cdecl *limit)(const YR_SidebarConfigV2*,const char* type,void*,YR_LimitEmitV1,YR_LimitPlanV1*)` | —
常量 | [`YR_B2_WORLD_CHOICES`](../modern/game/extensions/yrpp_b2_plans.h#L157) | `YR_B2_WORLD_CHOICES 1` | —
枚举 | [`YR_B2_INHERIT_AMOUNT`](../modern/game/extensions/yrpp_b2_plans.h#L158) | `enum { YR_B2_INHERIT_AMOUNT=1, YR_B2_MANUAL_SAVE=2, YR_B2_SHIELD_EVENT=3, YR_B2_SPEECH=4, YR_B2_LIFT_MEMBER=5, YR_B2_EXIT_ANIM=6, YR_B2_SITE_ORDER=7, YR_B2_LINE_RETRY=8, YR_B2_COUNT_GATE=9, YR_B2_PREFER_NODE=10, YR_B2_REPAIR_LEVEL=11, YR_B2_PASSIVE_TARGET=12, YR_B2_RADAR_TIME=13, YR_B2_SPY_FIRST=14, YR_B2_FOLLOW_RADIUS=15, YR_B2_REPAIR_MEMBER=16, YR_B2_WEIGHT_TRIGGER=17, YR_B2_ATTACH_LEADER=18, YR_B2_NEXT_BRANCH=19, YR_B2_DELAY_CURRENT=20, YR_B2_MOVE_DISTANCE=21, YR_B2_PATROL_PERIOD=22, YR_B2_ALLY_ANGER=23, YR_B2_STRAY_RANGE=24, YR_B2_DEFENSE_FUNDS=25, YR_B2_HEAL_SHARE=26, YR_B2_DEFENSE_BAR=27, YR_B2_BUNKER_ORIGIN=28, YR_B2_FORM_RANGE=29, YR_B2_SATELLITE=30, YR_B2_VIRTUAL_GRID=31, YR_B2_EFFECT_RETRY=32, }` | —
结构 | [`YR_WorldChoicesV1`](../modern/game/extensions/yrpp_b2_plans.h#L199) | `YR_BuildPlansV1 base` | —
表成员 | [`YR_WorldChoicesV1.choose`](../modern/game/extensions/yrpp_b2_plans.h#L201) | `int32_t (__cdecl *choose)(int32_t op,int32_t a,int32_t b,int32_t c,int32_t d,int32_t* out)` | —
结构 | [`YR_WorldOverrideV1`](../modern/game/extensions/yrpp_b2_plans.h#L211) | `uint32_t struct_size, semantics` | —
表成员 | [`YR_WorldOverrideV1.preview`](../modern/game/extensions/yrpp_b2_plans.h#L213) | `int32_t (__cdecl *preview)(const YR_SidebarConfigV2*,const char* type,YR_DeployStyleV1*)` | —
表成员 | [`YR_WorldOverrideV1.choose`](../modern/game/extensions/yrpp_b2_plans.h#L214) | `int32_t (__cdecl *choose)(int32_t op,int32_t a,int32_t b,int32_t c,int32_t d,int32_t* out)` | —

### yrpp_b3_plans · [yrpp_b3_plans.h](../modern/game/extensions/yrpp_b3_plans.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_PLAN_DEATH`](../modern/game/extensions/yrpp_b3_plans.h#L16) | `enum { YR_PLAN_DEATH=1, YR_PLAN_HULL, YR_PLAN_DECK, YR_PLAN_BAY, YR_PLAN_SLING, YR_PLAN_FLIGHT, YR_PLAN_SENSOR, YR_PLAN_DEPTH_WEAPON, YR_PLAN_PARTS, YR_PLAN_PART, YR_PLAN_DRIVE, YR_PLAN_TRANSFER_SEND, YR_PLAN_TRANSFER_RECEIVE, YR_PLAN_FORMATION, YR_PLAN_GUIDE, YR_PLAN_MULTI_WEAPON, YR_PLAN_IMAGE_SWAP, YR_PLAN_IMAGE_NAME, YR_PLAN_RETURN, YR_PLAN_SQUAD_MARKER=20, YR_PLAN_DRIVE_DYNAMICS=21, YR_PLAN_SEA_RULES=22, YR_PLAN_SEA_WEAPON=23, YR_PLAN_SEA_IMPACT=24, YR_PLAN_GUIDE_STYLE=25 }` | —
结构 | [`YR_SeaWeaponV1`](../modern/game/extensions/yrpp_b3_plans.h#L38) | `uint32_t struct_size, surface_to_fire; int32_t target_underwater, surface_time` | —
结构 | [`YR_SeaImpactV1`](../modern/game/extensions/yrpp_b3_plans.h#L42) | `uint32_t struct_size, damage_underwater, surface_on_hit; int32_t surface_time` | —
结构 | [`YR_UnitBindV1`](../modern/game/extensions/yrpp_b3_plans.h#L46) | `uint32_t struct_size, operation; const YR_SidebarConfigV2* config; const char* type; int32_t index` | —
结构 | [`YR_ReturnPlanV1`](../modern/game/extensions/yrpp_b3_plans.h#L57) | `uint32_t struct_size, enabled, exact, keep_target, keep_selected` | —
结构 | [`YR_ImagePlanV1`](../modern/game/extensions/yrpp_b3_plans.h#L60) | `uint32_t struct_size; char name[26]` | —
结构 | [`YR_DeathPlanV1`](../modern/game/extensions/yrpp_b3_plans.h#L63) | `uint32_t struct_size, enabled, limbo, money, power; char vanish_animation[64]` | —
结构 | [`YR_HullPlanV1`](../modern/game/extensions/yrpp_b3_plans.h#L67) | `uint32_t struct_size, enabled, rotates, lattice, assist, crush, per_cell, hit_all; int32_t length,width,climb,arc; double forward,lateral` | —
结构 | [`YR_DeckPlanV1`](../modern/game/extensions/yrpp_b3_plans.h#L74) | `uint32_t struct_size, count, attached, strict, restore, runway; int32_t interval,radius,taxi,wait,approach,descend,turn,accel,initial,brake` | —
结构 | [`YR_BayPlanV1`](../modern/game/extensions/yrpp_b3_plans.h#L78) | `uint32_t struct_size, facing; char aircraft[64]` | —
结构 | [`YR_SlingPlanV1`](../modern/game/extensions/yrpp_b3_plans.h#L82) | `uint32_t struct_size, verified, destroy; int32_t forward,lateral,height,shield,armed,sync,slot; char weapon[64], payload[64]` | —
结构 | [`YR_FlightPlanV1`](../modern/game/extensions/yrpp_b3_plans.h#L87) | `uint32_t struct_size, extended,smooth,descend,rear,scramble; int32_t damage` | —
结构 | [`YR_SensorPlanV1`](../modern/game/extensions/yrpp_b3_plans.h#L91) | `uint32_t struct_size, radius; char up[64],down[64]` | —
结构 | [`YR_UnitSwitchV1`](../modern/game/extensions/yrpp_b3_plans.h#L96) | `uint32_t struct_size, enabled` | —
结构 | [`YR_PartsPlanV1`](../modern/game/extensions/yrpp_b3_plans.h#L97) | `uint32_t struct_size,count; int32_t top,below` | —
结构 | [`YR_PartPlanV1`](../modern/game/extensions/yrpp_b3_plans.h#L101) | `uint32_t struct_size, turret,initial,target,force,owner,experience,effects,destroy,layer; uint32_t occupies,targetable,transparent,low,commands,stop,deploy; int32_t forward,left,height,rotation,delay,sort; char type[64],on_child[64],on_parent[64],destroy_mission[64],detach_mission[64]` | —
结构 | [`YR_DrivePlanV1`](../modern/game/extensions/yrpp_b3_plans.h#L107) | `uint32_t struct_size, enabled,reverse,face,hover,sink,spin,tilt; int32_t range,minimum,duration,height; double ratio,damp,bob` | —
结构 | [`YR_DriveDynamicsV1`](../modern/game/extensions/yrpp_b3_plans.h#L115) | `uint32_t struct_size, enabled; uint32_t acceleration[4], stages[3], turn[4]; uint32_t braking, emergency, uphill, downhill` | —
结构 | [`YR_TransferPlanV1`](../modern/game/extensions/yrpp_b3_plans.h#L120) | `uint32_t struct_size; char animation[64],sound[64]` | [D209](../modern/YRPP-X64-SDK.md?plain=1#L424)
结构 | [`YR_GuidePlanV1`](../modern/game/extensions/yrpp_b3_plans.h#L124) | `uint32_t struct_size; double scale; char arrow[128]` | —
结构 | [`YR_GuideStyleV1`](../modern/game/extensions/yrpp_b3_plans.h#L132) | `uint32_t struct_size, rail_argb, arrow_argb, peak_alpha, pulse_ms, phases; double pitch_cells, half_width_cells, rail_bend, taper; double length, wing, shoulder, notch` | —
枚举 | [`YR_DECIDE_DEATH`](../modern/game/extensions/yrpp_b3_plans.h#L137) | `enum { YR_DECIDE_DEATH=1, YR_DECIDE_OWNER, YR_DECIDE_AIM, YR_DECIDE_REVERSE, YR_DECIDE_PATROL, YR_DECIDE_PATIENT, YR_DECIDE_GIFT, YR_DECIDE_DRAW, YR_DECIDE_HEALTH, YR_DECIDE_PATROL_DUE, YR_DECIDE_GIFT_GATE, YR_DECIDE_GIFT_WAIT, YR_DECIDE_PURSUE, YR_DECIDE_STOP_APPROACH, YR_DECIDE_MOVING_EXEMPTIONS, YR_DECIDE_FIRING_INDEX, YR_DECIDE_AIRPORT_OFFSET }` | —
结构 | [`YR_UnitFactsV1`](../modern/game/extensions/yrpp_b3_plans.h#L174) | `uint32_t struct_size,operation; const char* type; int32_t actor,frame,original` | —
辅助回调 | [`YR_UnitFactsV1.data.death.present`](../modern/game/extensions/yrpp_b3_plans.h#L183) | `int32_t (__cdecl *present)(void*,const char*,uint32_t)` | —
结构 | [`YR_UnitChoiceV1`](../modern/game/extensions/yrpp_b3_plans.h#L188) | `uint32_t struct_size; int32_t value` | —
结构 | [`YR_UnitPlansV1`](../modern/game/extensions/yrpp_b3_plans.h#L189) | `YR_UnitPolicyV1 base; uint32_t semantics` | —
表成员 | [`YR_UnitPlansV1.bind`](../modern/game/extensions/yrpp_b3_plans.h#L192) | `int32_t (__cdecl *bind)(const YR_UnitBindV1*, void* output, uint32_t output_bytes)` | [D209](../modern/YRPP-X64-SDK.md?plain=1#L424)
表成员 | [`YR_UnitPlansV1.decide`](../modern/game/extensions/yrpp_b3_plans.h#L193) | `int32_t (__cdecl *decide)(const YR_UnitFactsV1*, YR_UnitChoiceV1*)` | —
结构 | [`YR_PatientV1`](../modern/game/extensions/yrpp_b3_plans.h#L198) | `uint32_t workers,id; double health; uint64_t distance_squared` | —
结构 | [`YR_PatientPlansV1`](../modern/game/extensions/yrpp_b3_plans.h#L203) | `YR_UnitPlansV1 base` | —
表成员 | [`YR_PatientPlansV1.prefer`](../modern/game/extensions/yrpp_b3_plans.h#L207) | `int32_t (__cdecl *prefer)(const char* parent_type,uint32_t flags, const YR_PatientV1* candidate,const YR_PatientV1* incumbent)` | [D207](../modern/YRPP-X64-SDK.md?plain=1#L412)
结构 | [`YR_UnitOverrideV1`](../modern/game/extensions/yrpp_b3_plans.h#L224) | `uint32_t struct_size, semantics` | —
表成员 | [`YR_UnitOverrideV1.bind`](../modern/game/extensions/yrpp_b3_plans.h#L226) | `int32_t (__cdecl *bind)(const YR_UnitBindV1*, void* output, uint32_t output_bytes)` | —
表成员 | [`YR_UnitOverrideV1.decide`](../modern/game/extensions/yrpp_b3_plans.h#L227) | `int32_t (__cdecl *decide)(const YR_UnitFactsV1*, YR_UnitChoiceV1*)` | —
枚举 | [`YR_AIM_SCHEDULE`](../modern/game/extensions/yrpp_b3_plans.h#L240) | `enum { YR_AIM_SCHEDULE=1,YR_AIM_SWITCH,YR_AIM_SCORE,YR_AIM_RADIUS,YR_AIM_ANGLE, YR_AIM_AREA_ORDER,YR_AIM_DEBRIS_ORDER,YR_AIM_BEAM_RANGE, YR_AIM_SINGLE_PADDING,YR_AIM_SPAWN_PORT }` | —
结构 | [`YR_AimFactsV1`](../modern/game/extensions/yrpp_b3_plans.h#L249) | `uint32_t struct_size,operation,group; const char* type; int32_t actor,frame,original,low,high,others,candidate` | —
结构 | [`YR_WeaponPlansV1`](../modern/game/extensions/yrpp_b3_plans.h#L254) | `YR_WeaponPolicyV1 base; uint32_t semantics` | —
表成员 | [`YR_WeaponPlansV1.choose`](../modern/game/extensions/yrpp_b3_plans.h#L257) | `int32_t (__cdecl *choose)(const YR_AimFactsV1*, YR_UnitChoiceV1*)` | —

### yrpp_b_api · [yrpp_b_api.h](../modern/game/extensions/yrpp_b_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
常量 | [`YR_B3_ART_V1`](../modern/game/extensions/yrpp_b_api.h#L6) | `YR_B3_ART_V1 1` | —
枚举 | [`YR_B_CREATE`](../modern/game/extensions/yrpp_b_api.h#L13) | `enum { YR_B_CREATE=1, YR_B_FLIGHT, YR_B_LOST, YR_B_COLLISION, YR_B_DETONATE, YR_B_RETIRE, YR_B_THREAT, YR_B_ELIGIBLE, YR_B_SIGHT, YR_B_WEAPON, YR_B_DAMAGE, YR_B_DAMAGED, YR_B_HIT, YR_B_AREA, YR_B_ARMOR, YR_B_SPAWN, YR_B_UPDATE, YR_B_DESTROY, YR_B_LAUNCH, YR_B_DELIVERED, YR_B_NODE, YR_B_BUDGET, YR_B_SUPPORT, YR_B_PRODUCTION, YR_B_ORDER_RESULT, YR_B_JOIN, YR_B_LEAVE, YR_B_SCRIPT, YR_B_ANIM_ACTION, YR_B_BUILD_ACTION, YR_B_EFFECT, YR_B_SCENARIO, YR_B_TERRAIN, YR_B_SCAN_DELAY, YR_B_CHILD, YR_B_DRIFT, YR_B_ATTRIBUTION, YR_B_DRAW, YR_B_PALETTE, YR_B_OVERLAY, YR_B_BEAM, YR_B_RADAR, YR_B_BRIEFING, YR_B_KEY, YR_B_FOG, YR_B_REDRAW, YR_B_SOUND, YR_B_LIGHT, YR_B_WEATHER, YR_B_QUEUE_BEGIN, YR_B_QUEUE_CANCEL, YR_B_QUEUE_PLACE, YR_B_QUEUE_PAUSE, YR_B_QUEUE_RESULT, YR_B_STEP, YR_B_SURVIVE, YR_B_SALE, YR_B_LAUNCH_CHECK, YR_B_LAUNCH_RESULT, YR_B_PATH, YR_B_GRAVITY, YR_B_OBSTACLE, YR_B_SCATTER, YR_B_CLUSTER, YR_B_SHRAPNEL, YR_B_PARTICLE_MOVE, YR_B_SYSTEM_MOVE, YR_B_ANIM_DAMAGE, YR_B_ANIM_WATER, YR_B_ACTION, YR_B_CONDITION, YR_B_UNLINK, YR_B_LINK, YR_B_LAYER, YR_B_RESOURCE, YR_B_CRATER, YR_B_ADMIT, YR_B_RECRUIT, YR_B_VOXEL, YR_B_SHP, YR_B_SHADOW, YR_B_INSIGNIA, YR_B_SPRITE, YR_B_VISIBLE, YR_B_AUDIO, YR_B_VIEW, YR_B_CAMPAIGN, YR_B_RENDER, YR_B_VOXEL_PALETTE, YR_B_ARCS, YR_B_LASER_COLOR, YR_B_SW_ELIGIBLE, YR_B_BASENODE_FAILED, YR_B_SCAN, YR_B_FIRE_ALLOWED, YR_B_TEAM_DELAY, YR_B_ORDNANCE, YR_B_RECEIPT, YR_B_VOICE, YR_B_MINIMAP, YR_B_SEED, YR_B_BREAK_ANIM, YR_B_BREAK_SOUND, YR_B_SEQUENCE, YR_B_AMBIENT, YR_B_TRACK_BEAM, YR_B_BOLT_PLOTS, YR_B_INSTANT, YR_B_SPREAD, YR_B_DRIFT_LIMIT, YR_B_REAIM, YR_B_FUSE, YR_B_DISK_RADIUS, YR_B_SHADOW_LAYERS, YR_B_KILL, YR_B_READY_VOICE, YR_B_POINTER, YR_B_REPAIR_ENTRY, YR_B_NATURAL, YR_B_CELL_PULSE, YR_B_PART_SHADOW, YR_B_LINE_CHECK, YR_B_LINE_CHANGE, YR_B_ALERT, YR_B_AIM, YR_B_INITIAL, YR_B_RAY, YR_B_LOAD_SETTINGS, YR_B_SUCCESSORS, YR_B_SUCCESSOR_RESULT, YR_B_ALERT_PREVIEW, YR_B_ALPHA, YR_B_PITCH, YR_B_OFFER, YR_B_OFFER_RESULT, YR_B_SITE, YR_B_NODE_MATCH, YR_B_UPGRADE_NODE, YR_B_TINT, YR_B_WEAPON_POINT, YR_B_TERMINAL, YR_B_TRIGGER_WEIGHT, YR_B_SITE_CHECK, YR_B_AREA_VIEW, YR_B_DROP_PLANE, YR_B_SIGNED_ARMOR, YR_B_REMEMBER_RADAR, YR_B_PATROL, YR_B_SCAN_INITIAL, YR_B_RECRUIT_CHECK, YR_B_SECONDARY, YR_B_HOME, YR_B_FRAGMENT, YR_B_DISPERSION, YR_B_VOLLEY, YR_B_ANIM_SYSTEM, YR_B_CHUTE, YR_B_ROCKET, YR_B_WAKE, YR_B_RECRUIT_MATCH, YR_B_REVEAL_RADIUS, YR_B_SIGHT_SHARE, YR_B_ANCHOR, YR_B_ANIM_HIT, YR_B_ANIM_DRAW, YR_B_INVOKER, YR_B_KEEP_ANIM, YR_B_EXTEND_FRAME, YR_B_LAYER_CHANGE, YR_B_LAYER_RESULT, YR_B_LAYER_INPUT, YR_B_LAYER_COMMIT, YR_B_MOTION, YR_B_PIVOT, YR_B_MOTION_PLAN, YR_B_MOTION_RESULT, YR_B_KEY_RESULT, YR_B_RADAR_ORIGIN, YR_B_BEACON_KEY, YR_B_BEACON_SLOT, YR_B_SIDEBAR_WHEEL, YR_B_KEY_RELEASE, YR_B_RELOAD_DURATION, YR_B_SPREAD_AMMO, YR_B_IMPACT_AMMO, YR_B_GUARD_MODE, YR_B_FALLBACK, YR_B_SPLIT_TARGETS, YR_B_PARALLEL_LINE, YR_B_WATER_SEQUENCE, YR_B_INFANTRY_RATE, YR_B_SPARKLES, YR_B_FLASH, YR_B_NOTICE, YR_B_SW_PLAN, YR_B_SW_PLAN_RESULT, YR_B_SUPER_DEPENDENCY, YR_B_SUPER_CYCLE, YR_B_PULSE_SLOT, YR_B_PULSE_RESULT, YR_B_SW_BLOCK, YR_B_ORE_THRESHOLD, YR_B_ORE_COLOR, YR_B_ORE_RAMP, YR_B_TERRAIN_CYCLE, YR_B_SOW, YR_B_CRUMBLE, YR_B_CRUMBLE_SOUND, YR_B_UNIT_ART, YR_B_BADGE, YR_B_SEQUENCE_RATE, YR_B_COLORIZE, YR_B_BOLT_STYLE, YR_B_RANK_EFFECT, YR_B_TRAILER_DELAY, YR_B_TURRET_FRAME, YR_B_TURRET_IMAGE, YR_B_BADGE_POSITION, YR_B_DEFAULT_VISUAL, YR_B_BOMB_CENTER, YR_B_BOMB_MARKER, YR_B_RECOIL, YR_B_ROCK, YR_B_LIGHT_STYLE, YR_B_RING, YR_B_WEAPON_TIME, YR_B_IMPACT_STYLE, YR_B_DEBRIS_IMPACT, YR_B_EXTRA_SHADOW, YR_B_BURST_CONTROL, YR_B_VISUAL_ENDPOINT, YR_B_UI_OPTION, YR_B_HIT_POLICY, YR_B_MARKER, YR_B_ECONOMY, YR_B_SCHEDULE, YR_B_STANCE, YR_B_CLICK, YR_B_GRIND_AUDIO, YR_B_SETTLED, YR_B_FIELD_AMMO, YR_B_LAND_SITE, YR_B_BLAST_SHAPE, YR_B_MAP_IMPACT, YR_B_UNDERLAY, YR_B_WIDGET_PICK, YR_B_OVERLOAD, YR_B_OVERLOAD_SOUND, YR_B_EXPIRY_FX, YR_B_DEATH_ART, YR_B_DEPLOY_ART, YR_B_ATTACHED_ART, YR_B_AIR_DRAW, YR_B_MUZZLE, YR_B_DISTANCE, YR_B_AREA_POINT, YR_B_TARGET_TIMING, YR_B_SPECIAL_RULE, YR_B_POD_RULE, YR_B_CAMEO, YR_B_BLAST_DEPTH, YR_B_ROTATION, YR_B_MOUNT_DRAW, YR_B_PRE_FIRE, YR_B_PROTECTION, YR_B_TEMPORAL_STEP, YR_B_ART_LOCAL, YR_B_SMUDGE_STAMP, YR_B_TOOLTIP, YR_B_DELIVERY, YR_B_HIT_RELEASE, YR_B_PARASITE_EXIT, YR_B_HIT_CHANGE, YR_B_HIT_CREDITS, YR_B_HIT_POSTED, YR_B_TRIGGER_PLAN, YR_B_TRIGGER_RESULT, YR_B_PROVOKE, YR_B_AUTO_STRUCTURE, YR_B_SEARCH, YR_B_CONTROL_CHANGE, YR_B_CONTROL_RULE, YR_B_CONTROL_BUDGET, YR_B_WORLD_HIT, YR_B_TARGET_WRITE, YR_B_SEAT_HIT, YR_B_FIELD_EMIT, YR_B_INTERCEPT, YR_B_INTERCEPT_AREA, YR_B_SHOT_DAMAGE, YR_B_JET_PROFILE, YR_B_SW_PICK, YR_B_AIR_EDGE, YR_B_FALL_DAMAGE, YR_B_DEATH_GATE,YR_B_DEATH_LOADOUT, YR_B_LAYER_POLICY, YR_B_LAYER_MOVED, YR_B_SHIELD_PLAN, YR_B_DESCENT, YR_B_FALL_TARGETS, YR_B_FIELD_LEVEL, YR_B_FIELD_LIGHT, YR_B_SHIELD_COVER, YR_B_SHIELD_COMMITTED, YR_B_DISPLACE,YR_B_DISPLACE_RESULT, YR_B_AIR_SPAWN, YR_B_SHIELD_PROFILE, YR_B_LOCAL_LOSS,YR_B_LOCAL_CUE, YR_B_ORDER_POLICY, YR_B_FOLLOW_ROUTE,YR_B_FOLLOW_RESULT, YR_B_AIR_RUN,YR_B_AIR_RUN_RESULT, YR_B_INFANTRY_LOAD,YR_B_HARVEST_QUOTE,YR_B_FIRE_OWNER, YR_B_UNIT_RULE, YR_B_TARGET_REPEAT, YR_B_PATH_RESULT, YR_B_PROJECTILE_PALETTE, YR_B_RULE_LAYER, YR_B_LAYER_PUBLISHED, YR_B_LAYER_INDEX, YR_B_BAR_LOCAL, YR_B_VISIBLE_ART, YR_B_CLUSTER_RANGE, YR_B_GRIND_RESULT, YR_B_AIRBURST_FX, YR_B_ANIM_POLICY, YR_B_FLIGHT_RULES, YR_B_EXTRA_WARHEADS, YR_B_EXTRA_THREAT, YR_B_TRAIL_PLAN, YR_B_TRAIL_RESULT, YR_B_LIMIT }` | —
枚举 | [`YR_B_ANIM_ONCE`](../modern/game/extensions/yrpp_b_api.h#L373) | `enum { YR_B_ANIM_ONCE=1, YR_B_ANIM_POWER=2, YR_B_ANIM_BY_INVOKER=4 }` | —
枚举 | [`YR_B_ANIM_TERRAIN`](../modern/game/extensions/yrpp_b_api.h#L374) | `enum { YR_B_ANIM_TERRAIN=1, YR_B_ANIM_REVERSE=2, YR_B_ANIM_HAS_HOUSE=4, YR_B_ANIM_HAS_POWER=8 }` | —
枚举 | [`YR_B_HARVEST_REAL`](../modern/game/extensions/yrpp_b_api.h#L378) | `enum { YR_B_HARVEST_REAL=0x48525631 }` | —
枚举 | [`YR_B_TIMING_FACTS`](../modern/game/extensions/yrpp_b_api.h#L379) | `enum { YR_B_TIMING_FACTS=1, YR_B_TIMING_NONZERO=2, YR_B_TIMING_WARPING=4, YR_B_TIMING_VOXEL=8 }` | —
枚举 | [`YR_B_LAYER_UPDATES`](../modern/game/extensions/yrpp_b_api.h#L380) | `enum { YR_B_LAYER_UPDATES=1, YR_B_LAYER_TRAFFIC, YR_B_LAYER_SIGHT, YR_B_LAYER_ROTATION }` | —
枚举 | [`YR_B_CHUTE_NO_ART`](../modern/game/extensions/yrpp_b_api.h#L386) | `enum { YR_B_CHUTE_NO_ART=-3 }` | [D208](../modern/YRPP-X64-SDK.md?plain=1#L418)
枚举 | [`YR_B_TARGET_BUILDING_FACTS`](../modern/game/extensions/yrpp_b_api.h#L390) | `enum { YR_B_TARGET_BUILDING_FACTS=256, YR_B_TARGET_STRANGE=512, YR_B_TARGET_CAN_C4=1024, YR_B_TARGET_SURFACE_FACTS=2048,YR_B_TARGET_WATER=4096,YR_B_TARGET_EMPTY=8192 }` | —
枚举 | [`YR_B_AIR_WALK_CLOCK`](../modern/game/extensions/yrpp_b_api.h#L401) | `enum { YR_B_AIR_WALK_CLOCK=1 }` | [D157](../modern/YRPP-X64-EVENTS.md?plain=1#L213)
枚举 | [`YR_B_AIR_POD_IMAGE`](../modern/game/extensions/yrpp_b_api.h#L410) | `enum { YR_B_AIR_POD_IMAGE=8, YR_B_AIR_TARGET_TINT=9 }` | —
枚举 | [`YR_B_RULE_REPAIR`](../modern/game/extensions/yrpp_b_api.h#L424) | `enum { YR_B_RULE_REPAIR=1, YR_B_RULE_PROMOTE, YR_B_RULE_RECALL, YR_B_RULE_BOARD_HEAL, YR_B_RULE_HEALTH_FIRST, YR_B_RULE_KEEP_LINKS, YR_B_RULE_LOOKAHEAD, YR_B_RULE_AWARD_RETRY, YR_B_RULE_DOCK_START, YR_B_RULE_SEAT_VALUE, YR_B_RULE_RECOVERY_BOX, YR_B_RULE_RESCAN_GATE, YR_B_RULE_AI_STRUCTURE, YR_B_RULE_ORE_LIMIT, YR_B_RULE_AFTER_HIT_SOURCE, YR_B_RULE_COUNTER_EVENT, YR_B_RULE_WALK_PERIOD, YR_B_RULE_EXTRA_ARC, YR_B_RULE_GUARD_FOCUS, YR_B_RULE_FRENZY_NAV, YR_B_RULE_ABDUCT_DRIVER, YR_B_RULE_SCATTER_DEFAULT, YR_B_RULE_SHARE_AMOUNT, YR_B_RULE_LOAD_COUNT, YR_B_RULE_RELEASE_INDEX, YR_B_RULE_TRAFFIC_ALLOW, YR_B_RULE_DEPLOY_INTENT, YR_B_RULE_DOCK_ALLOW, YR_B_RULE_SEAT_QUOTE, YR_B_RULE_PURSUIT, YR_B_RULE_STOP_APPROACH, YR_B_RULE_MOVING_EXEMPTIONS, YR_B_RULE_FIRING_INDEX, YR_B_RULE_DIRECT_INTERCEPT, YR_B_RULE_PROJECTILE_FALL }` | —
枚举 | [`YR_B_FREE_VICTIM`](../modern/game/extensions/yrpp_b_api.h#L482) | `enum { YR_B_FREE_VICTIM=1, YR_B_FREE_CONTROLLED=2, YR_B_CLEAR_DISGUISE=4, YR_B_FREE_QUIET=8 }` | —
枚举 | [`YR_B_BLAST_CYLINDER`](../modern/game/extensions/yrpp_b_api.h#L488) | `enum { YR_B_BLAST_CYLINDER=1,YR_B_BLAST_SKIP_AIR=2,YR_B_BLAST_SKIP_GROUND=4 }` | —
枚举 | [`YR_B_WARP_MULTIPLIERS`](../modern/game/extensions/yrpp_b_api.h#L504) | `enum { YR_B_WARP_MULTIPLIERS=1, YR_B_WARP_VERSUS=2 }` | —
枚举 | [`YR_B_AT_DETONATION`](../modern/game/extensions/yrpp_b_api.h#L505) | `enum { YR_B_AT_DETONATION=1, YR_B_AT_RECEIVE }` | —
枚举 | [`YR_B_POLICY_PROJECTILE`](../modern/game/extensions/yrpp_b_api.h#L506) | `enum { YR_B_POLICY_PROJECTILE=1,YR_B_POLICY_AREA,YR_B_POLICY_RECEIVE, YR_B_POLICY_FOOTPRINT,YR_B_POLICY_DIRECT, YR_B_POLICY_SHRAPNEL, YR_B_POLICY_EFFECTS }` | —
枚举 | [`YR_B_SHRAPNEL_EMIT`](../modern/game/extensions/yrpp_b_api.h#L512) | `enum { YR_B_SHRAPNEL_EMIT=1, YR_B_SHRAPNEL_UNIQUE=2, YR_B_SHRAPNEL_WEAPON=4 }` | —
枚举 | [`YR_B_POLICY_MERGE`](../modern/game/extensions/yrpp_b_api.h#L513) | `enum { YR_B_POLICY_MERGE=8,YR_B_POLICY_SINGLE=16 }` | —
枚举 | [`YR_B_POLICY_KEEP_ONE`](../modern/game/extensions/yrpp_b_api.h#L523) | `enum { YR_B_POLICY_KEEP_ONE=32,YR_B_POLICY_KEEP_ZERO=64 }` | —
枚举 | [`YR_B_POLICY_HEALTH`](../modern/game/extensions/yrpp_b_api.h#L528) | `enum { YR_B_POLICY_HEALTH=128 }` | —
枚举 | [`YR_B_POLICY_DENY`](../modern/game/extensions/yrpp_b_api.h#L529) | `enum { YR_B_POLICY_DENY=1,YR_B_POLICY_SCALE=2,YR_B_POLICY_ALLIED=4 }` | —
枚举 | [`YR_B_SCHED_PRIORITY`](../modern/game/extensions/yrpp_b_api.h#L540) | `enum { YR_B_SCHED_PRIORITY=1,YR_B_SCHED_PICKED,YR_B_SCHED_CREATED, YR_B_SCHED_UPDATE,YR_B_SCHED_ENDED }` | —
枚举 | [`YR_B_STANCE_STRUCTURE`](../modern/game/extensions/yrpp_b_api.h#L546) | `enum { YR_B_STANCE_STRUCTURE=1,YR_B_STANCE_SCAN,YR_B_STANCE_RETALIATE }` | —
结构 | [`YR_BClickTestV1`](../modern/game/extensions/yrpp_b_api.h#L552) | `YR_BClickTestV1` | —
辅助回调 | [`YR_BClickTestV1.test`](../modern/game/extensions/yrpp_b_api.h#L553) | `int32_t (__cdecl *test)(const YR_TechnoRefV1*)` | —
结构 | [`YR_BScheduleV1`](../modern/game/extensions/yrpp_b_api.h#L555) | `int32_t created,total,required,full,moving,reforming,forced,defense` | —
枚举 | [`YR_B_ECON_REPAIR`](../modern/game/extensions/yrpp_b_api.h#L564) | `enum { YR_B_ECON_REPAIR=1,YR_B_ECON_RESCAN,YR_B_ECON_REFINERY,YR_B_ECON_STORAGE, YR_B_ECON_DEFEND,YR_B_ECON_STATION,YR_B_ECON_CAPTURE_SELL,YR_B_ECON_ANGER, YR_B_ECON_AUTO_REPAIR,YR_B_ECON_HUNT,YR_B_ECON_GRIND, YR_B_ECON_KEEP_CENTER,YR_B_ECON_CENTER,YR_B_ECON_STRAY, YR_B_ECON_SUCCESSOR,YR_B_ECON_INHERIT,YR_B_ECON_JAM,YR_B_ECON_JAM_STEP,YR_B_ECON_SHARE, YR_B_ECON_FIRST_ALLY,YR_B_ECON_DROP_NODE, YR_B_ECON_COLLECT }` | —
枚举 | [`YR_B_SETTLED_ORE`](../modern/game/extensions/yrpp_b_api.h#L589) | `enum { YR_B_SETTLED_ORE=1,YR_B_SETTLED_GRIND,YR_B_SETTLED_SHIELD,YR_B_SETTLED_REPAIR }` | —
枚举 | [`YR_B_STEALTH_FACTS`](../modern/game/extensions/yrpp_b_api.h#L600) | `enum { YR_B_STEALTH_FACTS=1,YR_B_STEALTH_NEUTRAL=2,YR_B_STEALTH_OBSERVER=4 }` | —
枚举 | [`YR_B_UI_CSF_SPACES`](../modern/game/extensions/yrpp_b_api.h#L604) | `enum { YR_B_UI_CSF_SPACES=1,YR_B_UI_CHAT,YR_B_UI_TIMER_SECONDS,YR_B_UI_TIMER_BLINK, YR_B_UI_PLAN_PATHS,YR_B_UI_CENTER_PAUSE,YR_B_UI_HIDE_EMPTY,YR_B_UI_LOADING_NOTE,YR_B_UI_REPAIR_ON, YR_B_UI_TEXT,YR_B_UI_WHEEL,YR_B_UI_HOVER,YR_B_UI_SCHEME, YR_B_UI_STEALTH,YR_B_UI_RADAR,YR_B_UI_REMAP,YR_B_UI_LOCKED, YR_B_UI_TYPE_MATCH=18 }` | —
枚举 | [`YR_B_INPUT_REPAIR`](../modern/game/extensions/yrpp_b_api.h#L618) | `enum { YR_B_INPUT_REPAIR=0x10001 }` | —
回调类型 | [`YR_BPageStageV1`](../modern/game/extensions/yrpp_b_api.h#L624) | `typedef int32_t (__cdecl *YR_BPageStageV1)(const char* csf,int32_t width,int32_t lines)` | —
结构 | [`YR_BPageV1`](../modern/game/extensions/yrpp_b_api.h#L625) | `const struct YR_SidebarConfigV2* config; const char* country; int32_t observer,campaign` | —
辅助回调 | [`YR_BPageV1.stage`](../modern/game/extensions/yrpp_b_api.h#L629) | `YR_BPageStageV1 stage` | —
枚举 | [`YR_B_BURST_FIRED`](../modern/game/extensions/yrpp_b_api.h#L641) | `enum { YR_B_BURST_FIRED=1,YR_B_BURST_SWITCH,YR_B_BURST_IDLE,YR_B_SKIP_CHARGE }` | —
枚举 | [`YR_B_END_LASER`](../modern/game/extensions/yrpp_b_api.h#L645) | `enum { YR_B_END_LASER=1,YR_B_END_BOLT,YR_B_END_BEAM }` | —
枚举 | [`YR_B_SPLIT_OPTIONS`](../modern/game/extensions/yrpp_b_api.h#L650) | `enum { YR_B_SPLIT_OPTIONS=1, YR_B_SPLIT_CYLINDRICAL=2, YR_B_SPLIT_REPEAT=4 }` | —
枚举 | [`YR_B_SPLIT_CELLS`](../modern/game/extensions/yrpp_b_api.h#L655) | `enum { YR_B_SPLIT_CELLS=1, YR_B_SPLIT_FILTER=2 }` | —
枚举 | [`YR_B_PULSE_DENY`](../modern/game/extensions/yrpp_b_api.h#L668) | `enum { YR_B_PULSE_DENY=-2, YR_B_PULSE_AUTO=-1, YR_B_PULSE_CANDIDATE=1, YR_B_PULSE_AIM, YR_B_PULSE_FIRE, YR_B_PULSE_QUEUED, YR_B_PULSE_FIRED, YR_B_PULSE_CANCELLED }` | —
枚举 | [`YR_B_WIN`](../modern/game/extensions/yrpp_b_api.h#L685) | `enum { YR_B_WIN=1,YR_B_LOSS,YR_B_SUPER_NOTICE,YR_B_FRAME_NOTICE,YR_B_LINK_NOTICE, YR_B_IMPACT_NOTICE }` | —
枚举 | [`YR_B_SELF`](../modern/game/extensions/yrpp_b_api.h#L690) | `enum { YR_B_SELF=1,YR_B_ALLY,YR_B_ENEMY }` | —
结构 | [`YR_BNoticeV1`](../modern/game/extensions/yrpp_b_api.h#L691) | `uint32_t struct_size; int32_t duration; char theme[32],eva[40]; uint16_t text[128]` | —
枚举 | [`YR_B_CENTER`](../modern/game/extensions/yrpp_b_api.h#L702) | `enum { YR_B_CENTER=1,YR_B_OCCUPIED=2,YR_B_SLOTS=4,YR_B_OFFSETS=8 }` | —
枚举 | [`YR_B_COMBAT_LIGHT`](../modern/game/extensions/yrpp_b_api.h#L708) | `enum { YR_B_COMBAT_LIGHT=1,YR_B_SHAKE=2 }` | —
枚举 | [`YR_B_JITTER`](../modern/game/extensions/yrpp_b_api.h#L733) | `enum { YR_B_JITTER=1,YR_B_BURST_WAIT,YR_B_CHARGED,YR_B_CHARGE_FRAME, YR_B_FIRE_SEQUENCE,YR_B_SEQUENCE_SHOT,YR_B_RETARGET_SEQUENCE }` | —
枚举 | [`YR_B_MARK_SELF`](../modern/game/extensions/yrpp_b_api.h#L744) | `enum { YR_B_MARK_SELF=1,YR_B_MARK_ALLY=2,YR_B_MARK_ENEMY=4,YR_B_MARK_NEUTRAL=8 }` | —
枚举 | [`YR_B_PALETTE_FILE`](../modern/game/extensions/yrpp_b_api.h#L771) | `enum { YR_B_PALETTE_FILE=65536 }` | [D156](../modern/YRPP-X64-EVENTS.md?plain=1#L176)
枚举 | [`YR_B_REPLACE`](../modern/game/extensions/yrpp_b_api.h#L795) | `enum { YR_B_REPLACE=1,YR_B_ADD,YR_B_REMOVE_SELECTION,YR_B_CLEAR_SELECTION, YR_B_FOCUS_SELECTION, YR_B_SELECTION_MISS, YR_B_SELECT_GROUP, YR_B_HOLD_KEY }` | —
枚举 | [`YR_B_DEFAULT_HARVESTER`](../modern/game/extensions/yrpp_b_api.h#L804) | `enum { YR_B_DEFAULT_HARVESTER=1, YR_B_CONTROLLED=2, YR_B_PERMANENT=4, YR_B_ON_SCREEN=8 }` | —
枚举 | [`YR_B_MOVE_VOICE`](../modern/game/extensions/yrpp_b_api.h#L810) | `enum { YR_B_MOVE_VOICE=1,YR_B_ENTER_VOICE,YR_B_HIT_VOICE,YR_B_FREE_VOICE, YR_B_ATTACK_VOICE,YR_B_ANIM_VOICE, YR_B_EMPTY_HOLD, YR_B_GRINDER_VOICE=8 }` | —
枚举 | [`YR_B_SEAT_DAMAGE`](../modern/game/extensions/yrpp_b_api.h#L817) | `enum { YR_B_SEAT_DAMAGE=1,YR_B_SEAT_FATAL=2 }` | —
枚举 | [`YR_B_REQUEST_SEAT`](../modern/game/extensions/yrpp_b_api.h#L826) | `enum { YR_B_REQUEST_SEAT=1003,YR_B_SEAT_READY=1004 }` | [D182](../modern/YRPP-X64-SDK.md?plain=1#L145)
枚举 | [`YR_B_GRIND_ROF`](../modern/game/extensions/yrpp_b_api.h#L829) | `enum { YR_B_GRIND_ROF=0x47524f46 }` | [D182](../modern/YRPP-X64-SDK.md?plain=1#L145)
枚举 | [`YR_B_PARTICLE`](../modern/game/extensions/yrpp_b_api.h#L833) | `enum { YR_B_PARTICLE=1, YR_B_SYSTEM, YR_B_ANIMATION, YR_B_GROUND, YR_B_PROJECTILE, YR_B_DEBRIS=7 }` | —
枚举 | [`YR_B_LEVEL_GROUND`](../modern/game/extensions/yrpp_b_api.h#L837) | `enum { YR_B_LEVEL_GROUND=8 }` | [D180](../modern/YRPP-X64-SDK.md?plain=1#L127)
枚举 | [`YR_B_PICK_ELIGIBLE`](../modern/game/extensions/yrpp_b_api.h#L842) | `enum { YR_B_PICK_ELIGIBLE=0x5049434B }` | [D179](../modern/YRPP-X64-SDK.md?plain=1#L119)
枚举 | [`YR_B_PASS`](../modern/game/extensions/yrpp_b_api.h#L848) | `enum { YR_B_PASS=0, YR_B_SET=1, YR_B_STOP=2 }` | [D154](../modern/YRPP-X64-EVENTS.md?plain=1#L5)
枚举 | [`YR_B_NATIVE`](../modern/game/extensions/yrpp_b_api.h#L849) | `enum { YR_B_NATIVE=0, YR_B_VELOCITY=1, YR_B_EXPLODE=2, YR_B_REMOVE=3, YR_B_RETARGET=4 }` | —
枚举 | [`YR_B_SCRIPT_ID`](../modern/game/extensions/yrpp_b_api.h#L850) | `enum { YR_B_SCRIPT_ID=1, YR_B_ACTION_ID=2, YR_B_EVENT_ID=3 }` | —
结构 | [`YR_BPointV1`](../modern/game/extensions/yrpp_b_api.h#L851) | `int32_t x,y,z` | [D202](../modern/YRPP-X64-SDK.md?plain=1#L372)
结构 | [`YR_BSowV1`](../modern/game/extensions/yrpp_b_api.h#L870) | `uint32_t struct_size,count; int32_t resource,min_cells,max_cells,min_stage,max_stage,particle; const YR_BPointV1* offsets` | —
结构 | [`YR_BHouseV1`](../modern/game/extensions/yrpp_b_api.h#L875) | `int32_t slot,id; uint64_t generation` | —
结构 | [`YR_BFlightV1`](../modern/game/extensions/yrpp_b_api.h#L876) | `YR_BPointV1 destination; double vx,vy,vz; int32_t weapon,warhead,damage,speed; const char *projectile_name,*weapon_name,*warhead_name` | —
结构 | [`YR_BFuseV1`](../modern/game/extensions/yrpp_b_api.h#L886) | `YR_TechnoRefV1 target; int32_t lease` | —
结构 | [`YR_BBombV1`](../modern/game/extensions/yrpp_b_api.h#L890) | `uint32_t struct_size; int32_t lease,planted,due,on_death,weapon,limbo; YR_TechnoRefV1 planter; YR_BHouseV1 owner` | —
枚举 | [`YR_B_POLICY_HARVEST`](../modern/game/extensions/yrpp_b_api.h#L899) | `enum { YR_B_POLICY_HARVEST=1, YR_B_POLICY_ENGINEER, YR_B_POLICY_KEEP_LOCK, YR_B_POLICY_FOLLOW_SELF, YR_B_POLICY_CONTROLLED, YR_B_POLICY_BERZERK, YR_B_POLICY_PSYCHIC, YR_B_POLICY_STRAY, YR_B_POLICY_PURSUIT, YR_B_POLICY_FRIENDLY,YR_B_POLICY_CURSOR, YR_B_POLICY_ESTIMATE, YR_B_POLICY_DEPLETED, YR_B_POLICY_DROP, YR_B_POLICY_WALL, YR_B_POLICY_RESCAN, YR_B_POLICY_SCAN_BELOW, YR_B_POLICY_BELOW, YR_B_POLICY_MIN_RANGE,YR_B_POLICY_MAX_RANGE, YR_B_POLICY_STRAFE, YR_B_POLICY_PASSES, YR_B_POLICY_AMMO,YR_B_POLICY_CELL,YR_B_POLICY_SIM_BURST, YR_B_POLICY_DELAY, YR_B_POLICY_AGGRESSIVE, YR_B_POLICY_SCORE }` | —
枚举 | [`YR_B_RUN_FIRST`](../modern/game/extensions/yrpp_b_api.h#L925) | `enum { YR_B_RUN_FIRST=1,YR_B_RUN_NEXT,YR_B_RUN_SPY_ENTER,YR_B_RUN_SPY_EXIT,YR_B_RUN_DIRECTIONAL }` | —
枚举 | [`YR_B_RUN_ALTERNATE`](../modern/game/extensions/yrpp_b_api.h#L928) | `enum { YR_B_RUN_ALTERNATE=1,YR_B_RUN_SPEND=2,YR_B_RUN_CELL=4 }` | —
枚举 | [`YR_B_SCAN_STOP`](../modern/game/extensions/yrpp_b_api.h#L929) | `enum { YR_B_SCAN_STOP=1,YR_B_SCAN_MOVE,YR_B_SCAN_HARVEST,YR_B_SCAN_ATTACK_LOST, YR_B_SCAN_SITE_LOST,YR_B_SCAN_LOST,YR_B_SCAN_DAMAGED,YR_B_SCAN_PREDICTED }` | —
结构 | [`YR_BKillV1`](../modern/game/extensions/yrpp_b_api.h#L933) | `YR_BHouseV1 victim; int32_t victim_kind,victim_type,killer_kind,killer_type,points,capture; int32_t veteran_rank,mind_controlled,neutral; uint32_t killer_allies,victim_allies` | —
枚举 | [`YR_B_ALERT_RADAR`](../modern/game/extensions/yrpp_b_api.h#L944) | `enum { YR_B_ALERT_RADAR=1,YR_B_ALERT_SOUND=2,YR_B_ALERT_EVA=4 }` | —
结构 | [`YR_BAlertV1`](../modern/game/extensions/yrpp_b_api.h#L945) | `YR_BHouseV1 source; int32_t warhead,malicious,allied,onscreen,in_playfield,insignificant,spawned; int32_t feedback,attack,damage,building` | —
结构 | [`YR_BCombatV1`](../modern/game/extensions/yrpp_b_api.h#L954) | `YR_TechnoRefV1 source; int32_t weapon,warhead,distance,armor,delay,self_owned; const YR_EffectItemV1* items; uint32_t count` | —
枚举 | [`YR_B_DRIVING`](../modern/game/extensions/yrpp_b_api.h#L999) | `enum { YR_B_DRIVING=1,YR_B_HOVERING,YR_B_SAILING,YR_B_WALKING,YR_B_GRAPPLE,YR_B_SINKING }` | —
枚举 | [`YR_B_AIRBURST_CHILD`](../modern/game/extensions/yrpp_b_api.h#L1020) | `enum { YR_B_AIRBURST_CHILD=1, YR_B_FRAGMENT_CHILD=2, YR_B_PAYLOAD_CHILD=3, YR_B_DISPERSE_CHILD=4 }` | —
枚举 | [`YR_B_FX_LASER`](../modern/game/extensions/yrpp_b_api.h#L1021) | `enum { YR_B_FX_LASER=1, YR_B_FX_BOLT=2, YR_B_FX_RAD=4, YR_B_FX_SYSTEM=8, YR_B_FX_MUZZLE=16, YR_B_FX_REPORT=32 }` | —
结构 | [`YR_BPlanV1`](../modern/game/extensions/yrpp_b_api.h#L1057) | `int32_t node,attempts,credits,reserved,kind,candidate,quantity,age; int32_t mode,players,difficulty,power,drain; int32_t starting_points; uint32_t participants,alive,allies; int32_t preplaced,repair` | —
结构 | [`YR_BSceneV1`](../modern/game/extensions/yrpp_b_api.h#L1066) | `int32_t frame,layer,palette,facing,resource,brightness,observer,flags; const char* type_name` | —
结构 | [`YR_BActionV1`](../modern/game/extensions/yrpp_b_api.h#L1072) | `int32_t space,number,parameter,waypoint,format,first` | —
结构 | [`YR_BSelectionV1`](../modern/game/extensions/yrpp_b_api.h#L1075) | `YR_TechnoRefV1 object; int32_t type_index` | —
结构 | [`YR_BSelectionInfoV1`](../modern/game/extensions/yrpp_b_api.h#L1082) | `uint32_t struct_size; int32_t category,type_index,cost,actual_cost,ordinal,selected,eligible; const char *name,*group; const uint16_t* label` | —
结构 | [`YR_BInputV1`](../modern/game/extensions/yrpp_b_api.h#L1088) | `uint32_t key,modifiers,count; const YR_BSelectionV1* selection` | —
辅助回调 | [`YR_BInputV1.message`](../modern/game/extensions/yrpp_b_api.h#L1093) | `int32_t (__cdecl *message)(const uint16_t*,uint32_t length,int32_t ticks)` | —
辅助回调 · 可选 | [`YR_BInputV1.describe`](../modern/game/extensions/yrpp_b_api.h#L1096) | `int32_t (__cdecl *describe)(const YR_TechnoRefV1*,int32_t ordinal,YR_BSelectionInfoV1*)` | —
辅助回调 | [`YR_BInputV1.at`](../modern/game/extensions/yrpp_b_api.h#L1101) | `int32_t (__cdecl *at)(uint32_t index,YR_BSelectionV1*)` | —
辅助回调 | [`YR_BInputV1.next_owned`](../modern/game/extensions/yrpp_b_api.h#L1108) | `int32_t (__cdecl *next_owned)(uint64_t* cursor,YR_BSelectionV1*)` | —
辅助回调 | [`YR_BInputV1.harvesting`](../modern/game/extensions/yrpp_b_api.h#L1109) | `int32_t (__cdecl *harvesting)(const YR_TechnoRefV1*)` | —
辅助回调 · 可选 | [`YR_BInputV1.traits`](../modern/game/extensions/yrpp_b_api.h#L1114) | `int32_t (__cdecl *traits)(const YR_TechnoRefV1*)` | —
辅助回调 | [`YR_BInputV1.localized`](../modern/game/extensions/yrpp_b_api.h#L1118) | `const uint16_t* (__cdecl *localized)(const char* key)` | —
结构 | [`YR_BShadowLayerV1`](../modern/game/extensions/yrpp_b_api.h#L1128) | `int32_t layer,frame` | —
结构 | [`YR_BPictureV1`](../modern/game/extensions/yrpp_b_api.h#L1129) | `int32_t frame,brightness,dx,dy,scale,visible,image,palette; int32_t observer,player_slot,owner_slot,allied,health,maximum` | —
枚举 | [`YR_B_ALTITUDE`](../modern/game/extensions/yrpp_b_api.h#L1135) | `enum { YR_B_ALTITUDE=1,YR_B_AIRCRAFT_ART=2,YR_B_JET_ART=4, YR_B_SELECTED_ART=8,YR_B_HOVER_ART=16,YR_B_VOXEL_ART=32,YR_B_SHP_AE=64 }` | —
结构 | [`YR_BPictureViewV1`](../modern/game/extensions/yrpp_b_api.h#L1137) | `YR_BPictureV1 base; uint32_t size,flags; int32_t altitude,cruise,category,rank` | —
结构 | [`YR_BSHPViewV1`](../modern/game/extensions/yrpp_b_api.h#L1146) | `YR_BPictureV1 base; uint32_t size,flags; double effect; int32_t category,rank` | [D119](../modern/PHOBOS-EXTENSION.md?plain=1#L935)
结构 | [`YR_BUnitArtV1`](../modern/game/extensions/yrpp_b_api.h#L1158) | `uint32_t struct_size; int32_t health,maximum,ammo,passengers,rank,water,bridge,voxel; double stored` | —
枚举 | [`YR_B_BADGE_VIEW_FILTERED`](../modern/game/extensions/yrpp_b_api.h#L1187) | `enum { YR_B_BADGE_VIEW_FILTERED=1, YR_B_BADGE_MASKED=2 }` | [D155](../modern/YRPP-X64-EVENTS.md?plain=1#L12)
结构 | [`YR_BBadgeInputV1`](../modern/game/extensions/yrpp_b_api.h#L1188) | `int32_t rank,weapon,passengers; uint32_t view_flags; int32_t display_kind` | [D155](../modern/YRPP-X64-EVENTS.md?plain=1#L12)
辅助回调 | [`YR_BBadgeInputV1.occupied`](../modern/game/extensions/yrpp_b_api.h#L1190) | `int32_t (__cdecl *occupied)(void)` | —
枚举 | [`YR_B_BADGE_USE_PIPS`](../modern/game/extensions/yrpp_b_api.h#L1197) | `enum { YR_B_BADGE_USE_PIPS=1, YR_B_BADGE_HIDE=2 }` | [D155](../modern/YRPP-X64-EVENTS.md?plain=1#L12)
结构 | [`YR_BBadgeV1`](../modern/game/extensions/yrpp_b_api.h#L1198) | `uint32_t struct_size; char image[32],palette[32]` | —
结构 | [`YR_BQueueV1`](../modern/game/extensions/yrpp_b_api.h#L1202) | `int32_t operation,category,index,naval,option,power,drain,credits,alive,buildings` | —
结构 | [`YR_BStepV1`](../modern/game/extensions/yrpp_b_api.h#L1205) | `int32_t number,argument,first; void* context` | —
辅助回调 | [`YR_BStepV1.next`](../modern/game/extensions/yrpp_b_api.h#L1209) | `int32_t (__cdecl *next)(void*,YR_TechnoRefV1*)` | —
枚举 | [`YR_B_SW_INSPECT`](../modern/game/extensions/yrpp_b_api.h#L1211) | `enum { YR_B_SW_INSPECT=0,YR_B_SW_GRANT,YR_B_SW_LOSE,YR_B_SW_CHARGE,YR_B_SW_HOLD,YR_B_SW_FIRE,YR_B_SW_STRIKE }` | —
枚举 | [`YR_B_IGNORE_INHIBITORS`](../modern/game/extensions/yrpp_b_api.h#L1212) | `enum { YR_B_IGNORE_INHIBITORS=1,YR_B_IGNORE_DESIGNATORS=2 }` | —
枚举 | [`YR_B_SW_ABSENT`](../modern/game/extensions/yrpp_b_api.h#L1213) | `enum { YR_B_SW_ABSENT=-10,YR_B_SW_WAIT=-11,YR_B_SW_SUSPENDED=-12,YR_B_SW_COST=-13, YR_B_SW_TARGET=-14,YR_B_SW_CONSTRAINT=-15,YR_B_SW_BUSY=-16,YR_B_SW_VETO=-17,YR_B_SW_REJECT=-18 }` | —
枚举 | [`YR_B_REQUEST_ROLLS`](../modern/game/extensions/yrpp_b_api.h#L1231) | `enum { YR_B_REQUEST_ROLLS=1001, YR_B_ROLLS_READY=1002 }` | —
枚举 | [`YR_B_HAS_RANGED`](../modern/game/extensions/yrpp_b_api.h#L1238) | `enum { YR_B_HAS_RANGED=0x10000, YR_B_REQUEST_RANGES=1003 }` | [D157](../modern/YRPP-X64-EVENTS.md?plain=1#L213) [D186](../modern/YRPP-X64-SDK.md?plain=1#L180)
枚举 | [`YR_B_SEEK_FORWARD`](../modern/game/extensions/yrpp_b_api.h#L1241) | `enum { YR_B_SEEK_FORWARD=1, YR_B_SEEK_LOCKED=2, YR_B_DISPERSE_HOUSES=4, YR_B_USE_DISPERSE_COORD=8, YR_B_PATH_NEW_TARGET=0x40000 }` | —
结构 | [`YR_BRangeV1`](../modern/game/extensions/yrpp_b_api.h#L1242) | `int32_t low,high,kind` | —
结构 | [`YR_BSuccessorV1`](../modern/game/extensions/yrpp_b_api.h#L1243) | `int32_t index,action,flags` | —
枚举 | [`YR_B_CAN_READY_NEW`](../modern/game/extensions/yrpp_b_api.h#L1255) | `enum { YR_B_CAN_READY_NEW=1,YR_B_CAN_UNGROUPED=2,YR_B_READY_NEW=16 }` | [D184](../modern/YRPP-X64-SDK.md?plain=1#L164)
枚举 | [`YR_B_PLAN_DIRECT`](../modern/game/extensions/yrpp_b_api.h#L1259) | `enum { YR_B_PLAN_DIRECT=1,YR_B_PLAN_AFTER=2 }` | —
枚举 | [`YR_B_PLAN_STORE`](../modern/game/extensions/yrpp_b_api.h#L1260) | `enum { YR_B_PLAN_STORE=1,YR_B_PLAN_ADJUST=2 }` | —
枚举 | [`YR_B_GRANT_ONCE`](../modern/game/extensions/yrpp_b_api.h#L1261) | `enum { YR_B_GRANT_ONCE=1,YR_B_RESET_CHARGE=2,YR_B_READY_CHARGE=4,YR_B_RESET_NEW=8 }` | —
结构 | [`YR_BChainResultV1`](../modern/game/extensions/yrpp_b_api.h#L1262) | `YR_BSuccessorV1 request; int32_t ordinal,status` | —
结构 | [`YR_BSuperV1`](../modern/game/extensions/yrpp_b_api.h#L1266) | `uint32_t struct_size; int32_t present,ready,suspended,one_time,remaining,shots,available,affordable,allowed,valid; int32_t max_shots,amount; float min_range,max_range` | —
结构 | [`YR_BActorV1`](../modern/game/extensions/yrpp_b_api.h#L1272) | `uint32_t struct_size; YR_BHouseV1 owner; YR_BPointV1 position; int32_t ammo,driver_killed,strength,weapon,range,damage,warhead; YR_TechnoRefV1 parasite; int32_t falling,shield,mission,armor` | —
结构 | [`YR_BLauncherV1`](../modern/game/extensions/yrpp_b_api.h#L1283) | `YR_BActorV1 base; int32_t burst,weapon_burst; double firepower,veteran` | —
结构 | [`YR_BActorStateV1`](../modern/game/extensions/yrpp_b_api.h#L1290) | `YR_BLauncherV1 launcher; YR_TechnoRefV1 target; int32_t maximum,rank,curtain,force,emp,deactivated,transported,sinking; int32_t underground,warping,limbo,active,charge,stage` | —
枚举 | [`YR_B_OVERRIDE_ATTACK`](../modern/game/extensions/yrpp_b_api.h#L1296) | `enum { YR_B_OVERRIDE_ATTACK=1,YR_B_RELEASE_ATTACK=2 }` | —
结构 | [`YR_BCandidateV1`](../modern/game/extensions/yrpp_b_api.h#L1304) | `uint32_t struct_size; int32_t weapon,warhead,ammo_cost,has_ammo,never_use,anti_air,anti_ground; int32_t minimum_range,maximum_range,target_air,target_water,target_bridge; int32_t can_fire,native_reason,flags; double versus` | —
结构 | [`YR_BViewStateV1`](../modern/game/extensions/yrpp_b_api.h#L1311) | `uint32_t struct_size; int32_t tracking,grey,allies,viewed,shade,overridden; YR_BHouseV1 house` | —
结构 | [`YR_BPathV1`](../modern/game/extensions/yrpp_b_api.h#L1316) | `YR_BPointV1 source,destination; double vx,vy,vz; int32_t range,damage,speed,impact,forced,exhausted` | —
枚举 | [`YR_B_SEGMENT`](../modern/game/extensions/yrpp_b_api.h#L1351) | `enum { YR_B_SEGMENT=5, YR_B_PIERCE=6, YR_B_NO_OWNER=7, YR_B_MANAGED=8, YR_B_MANAGED_ORIGIN=9, YR_B_RETARGET_POINT=10, YR_B_END_SEGMENT=11 }` | —
枚举 | [`YR_B_POINT_HIT`](../modern/game/extensions/yrpp_b_api.h#L1377) | `enum { YR_B_POINT_HIT=1,YR_B_AREA_HIT=2,YR_B_CONTACT=3 }` | —
枚举 | [`YR_B_FIELD_QUERY`](../modern/game/extensions/yrpp_b_api.h#L1385) | `enum { YR_B_FIELD_QUERY=0,YR_B_FIELD_SPHERE=1,YR_B_FIELD_CYLINDER=2 }` | —
枚举 | [`YR_B_DIRECT`](../modern/game/extensions/yrpp_b_api.h#L1386) | `enum { YR_B_DIRECT=1,YR_B_SPLASH=2,YR_B_SPAWN_SHOT=3,YR_B_SPAWN_POINT=4, YR_B_FULL_WARHEAD=5,YR_B_FULL_WEAPON=6, YR_B_ORDER_ATTACK=7,YR_B_ORDER_SELL=8,YR_B_ORDER_PACK=9, YR_B_IMPACT_FIRE=10,YR_B_IMPACT_STRIKE=11, YR_B_RESET_GATTLING=12, YR_B_CRIT_ANIM=13, YR_B_CHANCE_ANIM=14, YR_B_CRIT_CONTEXT=15 }` | —
枚举 | [`YR_B_CRIT_SURFACE`](../modern/game/extensions/yrpp_b_api.h#L1410) | `enum { YR_B_CRIT_SURFACE=0x10000, YR_B_CRIT_WATER=0x20000, YR_B_CRIT_STRANGE=0x40000, YR_B_CRIT_INTERCEPTED=0x80000, YR_B_CRIT_SHIELDED=0x100000, YR_B_CRIT_BEGIN=0x200000, YR_B_CRIT_FIREPOWER=0x400000, YR_B_CRIT_ONLY=0x800000, YR_B_CRIT_IN_APPLY=0x1000000, YR_B_CRIT_PROTOCOL=0x2000000, YR_B_CRIT_RECEIVE=0x4000000, YR_B_CRIT_PREQUALIFIED=0x8000000, YR_B_BLAST_EFFECTS=0x10000000, YR_B_PHASED_HIT=0x20000000 }` | —
枚举 | [`YR_B_CONTEXT_EFFECTS`](../modern/game/extensions/yrpp_b_api.h#L1422) | `enum { YR_B_CONTEXT_EFFECTS=1, YR_B_CONTEXT_ORDERS=2, YR_B_CONTEXT_TRACTION=4 }` | —
枚举 | [`YR_B_AT_PROVIDER`](../modern/game/extensions/yrpp_b_api.h#L1426) | `enum { YR_B_AT_PROVIDER=256, YR_B_CRITICAL=512 }` | —
枚举 | [`YR_B_AFTER_SHOT`](../modern/game/extensions/yrpp_b_api.h#L1427) | `enum { YR_B_AFTER_SHOT=5,YR_B_AFTER_KILL,YR_B_AFTER_IMPACT,YR_B_AFTER_HIT, YR_B_BEFORE_HIT, YR_B_AFTER_SUPER, YR_B_HIT_ORDERS }` | —
枚举 | [`YR_B_FROM_TRANSPORT`](../modern/game/extensions/yrpp_b_api.h#L1443) | `enum { YR_B_FROM_TRANSPORT=1,YR_B_FORCED_HIT=2 }` | —
枚举 | [`YR_B_RESPONSE_RETALIATE`](../modern/game/extensions/yrpp_b_api.h#L1444) | `enum { YR_B_RESPONSE_RETALIATE=1,YR_B_RESPONSE_TAG,YR_B_RESPONSE_BASE,YR_B_RESPONSE_ALERT }` | —
枚举 | [`YR_B_SEARCH_RANGE`](../modern/game/extensions/yrpp_b_api.h#L1445) | `enum { YR_B_SEARCH_RANGE=1,YR_B_SEARCH_ZONE,YR_B_SEARCH_REQUEST,YR_B_SEARCH_BONUS,YR_B_SEARCH_FINAL, YR_B_SEARCH_RANGE_RAW, YR_B_SEARCH_BONUS_REAL }` | —
枚举 | [`YR_B_CONTROL_LINK`](../modern/game/extensions/yrpp_b_api.h#L1451) | `enum { YR_B_CONTROL_LINK=1,YR_B_CONTROL_MOVE,YR_B_CONTROL_UNLINK, YR_B_CONTROL_ACQUIRE,YR_B_CONTROL_RETURN_FIRE,YR_B_CONTROL_RESET,YR_B_CONTROL_LOST }` | —
枚举 | [`YR_B_BUDGET_FULL`](../modern/game/extensions/yrpp_b_api.h#L1453) | `enum { YR_B_BUDGET_FULL=1,YR_B_BUDGET_PROBE,YR_B_BUDGET_COMMIT,YR_B_BUDGET_TRANSFER }` | —
结构 | [`YR_BParentV1`](../modern/game/extensions/yrpp_b_api.h#L1457) | `uint32_t struct_size; int32_t instance,phase,ordinal; YR_BPointV1 destination` | —
结构 | [`YR_BCriticalPlanV1`](../modern/game/extensions/yrpp_b_api.h#L1465) | `int32_t weapon,warhead,damage; uint32_t flags,count; const double* samples; const char *weapon_name,*warhead_name; YR_BHouseV1 victim_owner; int32_t distance,incoming; double firepower` | —
结构 | [`YR_BPayloadV1`](../modern/game/extensions/yrpp_b_api.h#L1474) | `uint32_t struct_size,action; YR_TechnoRefV1 source,target; YR_BHouseV1 owner; YR_BPointV1 position,destination; int32_t index,damage,distance; double vx,vy,vz` | —
枚举 | [`YR_B_TRAVEL`](../modern/game/extensions/yrpp_b_api.h#L1486) | `enum { YR_B_TRAVEL=1, YR_B_IMPACT, YR_B_ANIM_TICK, YR_B_ANIM_DIRECT, YR_B_MAX_ACTIONS=32, YR_B_MAX_PULSE=256 }` | —
枚举 | [`YR_B_BURST`](../modern/game/extensions/yrpp_b_api.h#L1495) | `enum { YR_B_BURST=4, YR_B_MAX_VOLLEY=4096 }` | —
枚举 | [`YR_B_WORLD_AREA`](../modern/game/extensions/yrpp_b_api.h#L1501) | `enum { YR_B_WORLD_AREA=1,YR_B_WORLD_FULL=2 }` | —
结构 | [`YR_BWorldHitV1`](../modern/game/extensions/yrpp_b_api.h#L1502) | `const char* warhead_name; int32_t warhead,weapon,damage,aircraft,buildings,infantry,units,limit` | —
辅助回调 | [`YR_BWorldHitV1.at`](../modern/game/extensions/yrpp_b_api.h#L1505) | `int32_t (__cdecl *at)(uint32_t,int32_t,YR_TechnoRefV1*)` | —
结构 | [`YR_BOrdnanceV1`](../modern/game/extensions/yrpp_b_api.h#L1507) | `YR_BPointV1 previous,destination; int32_t weapon,warhead,damage,range,impact,forced,exhausted; int32_t ordinal,status,result` | —
枚举 | [`YR_B_CELL_PULSE_DIRECT`](../modern/game/extensions/yrpp_b_api.h#L1521) | `enum { YR_B_CELL_PULSE_DIRECT=0x20000\|YR_B_CELL_PULSE }` | —
结构 | [`YR_BOccupantV1`](../modern/game/extensions/yrpp_b_api.h#L1522) | `YR_TechnoRefV1 techno; int32_t height,immune_to_veins,vein_proof` | —
结构 | [`YR_BPulseV1`](../modern/game/extensions/yrpp_b_api.h#L1526) | `int32_t overlay,frame,ramp,veins,vein_damage; void* context` | —
辅助回调 | [`YR_BPulseV1.next`](../modern/game/extensions/yrpp_b_api.h#L1529) | `int32_t (__cdecl *next)(void*,YR_BOccupantV1*)` | —
枚举 | [`YR_B_INTERCEPT_CLAIM`](../modern/game/extensions/yrpp_b_api.h#L1531) | `enum { YR_B_INTERCEPT_CLAIM=1,YR_B_INTERCEPT_REARM,YR_B_INTERCEPT_REPLACE }` | —
枚举 | [`YR_B_INTERCEPT_TRACK`](../modern/game/extensions/yrpp_b_api.h#L1532) | `enum { YR_B_INTERCEPT_TRACK=1,YR_B_INTERCEPT_FINISH=2,YR_B_INTERCEPT_DAMAGE=4,YR_B_INTERCEPT_ADD=8 }` | —
枚举 | [`YR_B_SPAWN_DISTANCE`](../modern/game/extensions/yrpp_b_api.h#L1533) | `enum { YR_B_SPAWN_DISTANCE=1,YR_B_SPAWN_HEIGHT=2,YR_B_SPAWN_FACE=4 }` | —
枚举 | [`YR_B_EDGE_FIXED`](../modern/game/extensions/yrpp_b_api.h#L1534) | `enum { YR_B_EDGE_FIXED=1,YR_B_EDGE_RANDOM,YR_B_EDGE_CLOSEST }` | —
枚举 | [`YR_B_DEATH_EXPLODES`](../modern/game/extensions/yrpp_b_api.h#L1535) | `enum { YR_B_DEATH_EXPLODES=1,YR_B_DEATH_CARGO,YR_B_DEATH_CRUSHED,YR_B_DEATH_DESTROY_FX, YR_B_DEATH_FOUNDATION,YR_B_DEATH_GLOBAL_DAMAGE }` | —
枚举 | [`YR_B_SHIELD_HIT`](../modern/game/extensions/yrpp_b_api.h#L1537) | `enum { YR_B_SHIELD_HIT=1,YR_B_SHIELD_RECOVER }` | —
枚举 | [`YR_B_SHIELD_BIND`](../modern/game/extensions/yrpp_b_api.h#L1538) | `enum { YR_B_SHIELD_BIND=1,YR_B_SHIELD_REMOVE,YR_B_SHIELD_REBIND }` | —
结构 | [`YR_BShieldV1`](../modern/game/extensions/yrpp_b_api.h#L1539) | `uint32_t struct_size; int32_t points,maximum,initial,due,armor,requires_power,offline; int32_t absorb,pass,discard,restart,heal,interval,respawn,delay; int32_t pierced,shatter,initialized; char name[128]` | —
枚举 | [`YR_B_SHIFT_STEP`](../modern/game/extensions/yrpp_b_api.h#L1549) | `enum { YR_B_SHIFT_STEP=1,YR_B_SHIFT_ARC=2 }` | —
结构 | [`YR_BDisplaceV1`](../modern/game/extensions/yrpp_b_api.h#L1550) | `uint32_t struct_size; int32_t tick; YR_BHouseV1 owner; YR_BPointV1 from,to` | —
结构 | [`YR_BShiftProbeV1`](../modern/game/extensions/yrpp_b_api.h#L1556) | `uint32_t struct_size; YR_BPointV1 from; int32_t facing,height,airborne,bridge,deck,ground,can_enter,controlled,falling` | —
结构 | [`YR_BJetV1`](../modern/game/extensions/yrpp_b_api.h#L1561) | `uint32_t struct_size; int32_t turn,speed,height,deviation,no_wobbles; double climb,crash,accel,wobbles` | —
结构 | [`YR_BInterceptV1`](../modern/game/extensions/yrpp_b_api.h#L1566) | `const YR_BFlightV1 *strike,*incoming; YR_BHouseV1 other; int32_t projectile; uint64_t generation; YR_BPointV1 position; int32_t invisible; double spread` | —
结构 | [`YR_BFieldRulesV1`](../modern/game/extensions/yrpp_b_api.h#L1575) | `uint32_t struct_size; int32_t duration,interval,maximum,decay_delay,light_delay,red,green,blue; double factor,light,tint; const char* warhead_name` | —
结构 | [`YR_BAirSampleV1`](../modern/game/extensions/yrpp_b_api.h#L1583) | `uint32_t struct_size; YR_TechnoRefV1 actor; YR_BHouseV1 owner; int32_t x,y,allied,cloaked` | —
结构 | [`YR_BFieldLightV1`](../modern/game/extensions/yrpp_b_api.h#L1589) | `uint32_t struct_size; int32_t ambient,red,green,blue` | —
结构 | [`YR_BFieldV1`](../modern/game/extensions/yrpp_b_api.h#L1593) | `const char* weapon_name; const YR_BFieldRulesV1* defaults; int32_t level,radius; uint64_t generation` | —
结构 | [`YR_BMemberV1`](../modern/game/extensions/yrpp_b_api.h#L1599) | `YR_TechnoRefV1 ref; YR_BHouseV1 owner; int32_t height,airborne,building,immune_to_radiation` | —
结构 | [`YR_BFieldHitV1`](../modern/game/extensions/yrpp_b_api.h#L1609) | `uint32_t struct_size,action; YR_TechnoRefV1 source,target; YR_BHouseV1 owner,expected; YR_BPointV1 tile; int32_t deck,warhead,damage,projectile` | —
结构 | [`YR_BSurfaceV1`](../modern/game/extensions/yrpp_b_api.h#L1616) | `uint32_t struct_size; int32_t height,land,water,bridge,deck,overlay,data; YR_TechnoRefV1 building` | —
结构 | [`YR_BDispatchV1`](../modern/game/extensions/yrpp_b_api.h#L1623) | `int32_t space,number,raised,format,argument,extra,waypoint,x,y,width,height; const char* text` | —
枚举 | [`YR_B_VIEW_GET`](../modern/game/extensions/yrpp_b_api.h#L1627) | `enum { YR_B_VIEW_GET=0,YR_B_VIEW_OWNER,YR_B_VIEW_REVEAL,YR_B_VIEW_COVER, YR_B_VIEW_ADD,YR_B_VIEW_REMOVE,YR_B_VIEW_REFRESH,YR_B_VIEW_RESET }` | —
枚举 | [`YR_B_MAP_REVEAL`](../modern/game/extensions/yrpp_b_api.h#L1629) | `enum { YR_B_MAP_REVEAL=1,YR_B_MAP_RESHROUD,YR_B_MAP_SIGHT,YR_B_MAP_CELL,YR_B_MAP_REDUCE }` | —
枚举 | [`YR_B_NEW_SYSTEM`](../modern/game/extensions/yrpp_b_api.h#L1630) | `enum { YR_B_NEW_SYSTEM=1,YR_B_NEW_PARTICLE,YR_B_NEW_ANIM,YR_B_BIND_ANIM,YR_B_END_SYSTEM,YR_B_END_PARTICLE, YR_B_SET_INVOKER, YR_B_NEW_INVOKED_ANIM }` | —
结构 | [`YR_BAttachmentV1`](../modern/game/extensions/yrpp_b_api.h#L1635) | `uint32_t struct_size,operation; int32_t index; YR_BHouseV1 owner; YR_TechnoRefV1 source,target; YR_BPointV1 position,destination; const struct YR_ObjectRefV1* parent` | —
结构 | [`YR_BAttachmentStateV1`](../modern/game/extensions/yrpp_b_api.h#L1646) | `uint32_t struct_size,parent_kind; int32_t parent_id,remaining,stage,retiring; YR_BHouseV1 owner; YR_TechnoRefV1 source,target; YR_BPointV1 position,destination; char type_name[64]` | —
枚举 | [`YR_B_ORIGIN_TECHNO`](../modern/game/extensions/yrpp_b_api.h#L1656) | `enum { YR_B_ORIGIN_TECHNO=6,YR_B_ORIGIN_HOUSE,YR_B_ORIGIN_WEAPON,YR_B_ORIGIN_WARHEAD }` | —
枚举 | [`YR_B_DELAY`](../modern/game/extensions/yrpp_b_api.h#L1657) | `enum { YR_B_DELAY=1,YR_B_SKIP_UNKNOWN=2,YR_B_REFRESH_ALL=4,YR_B_REFRESH_ATTACH=8,YR_B_SAME_SOURCE=16 }` | —
结构 | [`YR_BOriginV1`](../modern/game/extensions/yrpp_b_api.h#L1658) | `uint32_t struct_size,kind; const struct YR_ObjectRefV1* object; YR_TechnoRefV1 techno; YR_BHouseV1 house; uint64_t generation; int32_t index` | —
结构 | [`YR_BLayerFilterV1`](../modern/game/extensions/yrpp_b_api.h#L1670) | `uint32_t struct_size; int32_t source_kind,origin_id,invoker_id,house_id; uint64_t generation` | —
结构 | [`YR_BLayerV1`](../modern/game/extensions/yrpp_b_api.h#L1675) | `uint32_t struct_size,count,source_kind,channel; int32_t invoker_id,house_id,origin_id,delay,recreate,applied; int64_t start,end; char name[64]` | —
枚举 | [`YR_B_WATCH_LAYER`](../modern/game/extensions/yrpp_b_api.h#L1685) | `enum { YR_B_WATCH_LAYER=1u<<23 }` | —
结构 | [`YR_BLayerPolicyV1`](../modern/game/extensions/yrpp_b_api.h#L1686) | `const YR_BLayerV1* layer; int32_t health,maximum,ammo,mission,queued,land,sequence,has_destination; int32_t moving,harvesting,human,shots,hits` | —
枚举 | [`YR_B_UNKNOWN_LAYER`](../modern/game/extensions/yrpp_b_api.h#L1691) | `enum { YR_B_UNKNOWN_LAYER=0,YR_B_WAIT_LAYER,YR_B_LIVE_LAYER,YR_B_OFFLINE_LAYER, YR_B_ENDED_LAYER,YR_B_RESTART_LAYER }` | —
结构 | [`YR_BLayerInfoV1`](../modern/game/extensions/yrpp_b_api.h#L1693) | `YR_BLayerV1 base; int32_t state,duration,shots,hits; int64_t projected_start,projected_end; double firepower,armor,speed,rof,experience; int32_t cloak,disable_weapons` | [D176](../modern/YRPP-X64-SDK.md?plain=1#L71)
结构 | [`YR_BLayerArmorV1`](../modern/game/extensions/yrpp_b_api.h#L1703) | `YR_BLayerInfoV1 base; int32_t known,remaining` | [D119](../modern/PHOBOS-EXTENSION.md?plain=1#L935)
结构 | [`YR_BLayerIdentityV1`](../modern/game/extensions/yrpp_b_api.h#L1709) | `YR_BLayerArmorV1 base; uint64_t serial` | [D119](../modern/PHOBOS-EXTENSION.md?plain=1#L935)
枚举 | [`YR_B_INDEX_ADD`](../modern/game/extensions/yrpp_b_api.h#L1713) | `enum { YR_B_INDEX_ADD=1,YR_B_INDEX_REMOVE,YR_B_INDEX_MOVE }` | [D189](../modern/YRPP-X64-SDK.md?plain=1#L205)
结构 | [`YR_BLayerRecordV1`](../modern/game/extensions/yrpp_b_api.h#L1719) | `uint32_t struct_size,count; uint64_t serial,revision; YR_TechnoRefV1 recipient; int32_t state; char name[64]` | —
结构 | [`YR_BLayerDropV1`](../modern/game/extensions/yrpp_b_api.h#L1738) | `const char* name; uint32_t minimum,maximum` | —
结构 | [`YR_BLayerEditV1`](../modern/game/extensions/yrpp_b_api.h#L1739) | `uint32_t struct_size,flags,add_count,remove_count; const YR_EffectItemV1* add; const YR_BLayerDropV1* remove` | —
枚举 | [`YR_B_ACTIVATE_LAYER`](../modern/game/extensions/yrpp_b_api.h#L1754) | `enum { YR_B_ACTIVATE_LAYER=1,YR_B_EXPIRE_LAYER,YR_B_DISCARD_LAYER, YR_B_REMOVE_LAYER,YR_B_DEATH_LAYER }` | —
结构 | [`YR_BLoadV1`](../modern/game/extensions/yrpp_b_api.h#L1762) | `const char *mission,*background,*palette; int32_t x,y` | —
辅助回调 | [`YR_BLoadV1.read`](../modern/game/extensions/yrpp_b_api.h#L1765) | `int32_t (__cdecl *read)(int32_t scope,const char* key,char* out,uint32_t capacity)` | —
结构 | [`YR_BLayoutV1`](../modern/game/extensions/yrpp_b_api.h#L1767) | `const char *background,*palette` | —
结构 | [`YR_BCampaignV1`](../modern/game/extensions/yrpp_b_api.h#L1768) | `const char *mission,*briefing_key,*normal,*alternate,*text_key; int32_t retry` | —
辅助回调 | [`YR_BCampaignV1.flag`](../modern/game/extensions/yrpp_b_api.h#L1771) | `int32_t (__cdecl *flag)(int32_t global_scope,int32_t index,int32_t* out)` | —
辅助回调 | [`YR_BCampaignV1.set_key`](../modern/game/extensions/yrpp_b_api.h#L1772) | `int32_t (__cdecl *set_key)(const char*)` | —
枚举 | [`YR_B_AUDIO_PLAY`](../modern/game/extensions/yrpp_b_api.h#L1774) | `enum { YR_B_AUDIO_PLAY=1,YR_B_AUDIO_PLAY_AT,YR_B_AUDIO_STOP,YR_B_AUDIO_LIVE,YR_B_AUDIO_VOLUME }` | —
枚举 | [`YR_B_PIXEL`](../modern/game/extensions/yrpp_b_api.h#L1775) | `enum { YR_B_PIXEL=1,YR_B_LINE,YR_B_FILL }` | —
结构 | [`YR_BPrimitiveV1`](../modern/game/extensions/yrpp_b_api.h#L1776) | `uint32_t shape,color; int32_t x,y,x2,y2` | —
枚举 | [`YR_B_MOTION_MISSILE`](../modern/game/extensions/yrpp_b_api.h#L1782) | `enum { YR_B_MOTION_MISSILE=1 }` | [D120](../modern/PHOBOS-EXTENSION.md?plain=1#L1020)
结构 | [`YR_BEmissionV1`](../modern/game/extensions/yrpp_b_api.h#L1797) | `YR_BPointV1 position; uint32_t count; const int32_t* animations` | —
结构 | [`YR_BFreeTrailV1`](../modern/game/extensions/yrpp_b_api.h#L1806) | `uint32_t struct_size; int32_t removed,invisible,house_rgb; uint64_t generation; const char* type_name; YR_BPointV1 source; int32_t rebase` | —
结构 | [`YR_BMotionSampleV1`](../modern/game/extensions/yrpp_b_api.h#L1814) | `uint32_t struct_size; YR_BPointV1 point; int32_t underground,drop_pod,observer,allied,sensed,shrouded,fog` | —
结构 | [`YR_BMotionColorV1`](../modern/game/extensions/yrpp_b_api.h#L1821) | `YR_BMotionSampleV1 base; int32_t house_rgb` | [D119](../modern/PHOBOS-EXTENSION.md?plain=1#L935)
结构 | [`YR_BMotionV1`](../modern/game/extensions/yrpp_b_api.h#L1825) | `const char* name; int32_t removed,mission,moving_order,cloaked,uncloaking,selected,hovered; int32_t airborne,spawn_owner,body,turret` | —
辅助回调 | [`YR_BMotionV1.sample`](../modern/game/extensions/yrpp_b_api.h#L1829) | `int32_t (__cdecl *sample)(YR_BPointV1 flh,uint32_t flags,YR_BMotionSampleV1*)` | —
结构 | [`YR_BStampV1`](../modern/game/extensions/yrpp_b_api.h#L1831) | `int32_t animation,frame,x,y,brightness,translucency` | —
结构 | [`YR_BRasterV1`](../modern/game/extensions/yrpp_b_api.h#L1836) | `uint32_t struct_size; int32_t x,y,width,height; uint32_t count; const uint32_t* pixels` | [D142](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L457)
结构 | [`YR_BTrailSegmentV1`](../modern/game/extensions/yrpp_b_api.h#L1844) | `uint32_t struct_size; YR_BPointV1 a,b; uint32_t rgb,thickness,opacity` | —
结构 | [`YR_BRenderV1`](../modern/game/extensions/yrpp_b_api.h#L1849) | `int32_t width,height,camera_x,camera_y` | [D120](../modern/PHOBOS-EXTENSION.md?plain=1#L1020)
辅助回调 | [`YR_BRenderV1.draw`](../modern/game/extensions/yrpp_b_api.h#L1852) | `int32_t (__cdecl *draw)(const YR_BPrimitiveV1*,uint32_t)` | —
辅助回调 | [`YR_BRenderV1.stamp`](../modern/game/extensions/yrpp_b_api.h#L1855) | `int32_t (__cdecl *stamp)(const YR_BStampV1*,uint32_t)` | —
辅助回调 | [`YR_BRenderV1.project`](../modern/game/extensions/yrpp_b_api.h#L1856) | `int32_t (__cdecl *project)(YR_BPointV1 world,YR_BPointV1* screen)` | —
辅助回调 | [`YR_BRenderV1.blend`](../modern/game/extensions/yrpp_b_api.h#L1857) | `int32_t (__cdecl *blend)(const YR_BRasterV1*)` | —
辅助回调 | [`YR_BRenderV1.lasers`](../modern/game/extensions/yrpp_b_api.h#L1861) | `int32_t (__cdecl *lasers)(const YR_BTrailSegmentV1*,uint32_t)` | —
枚举 | [`YR_B_MARKER_BEFORE`](../modern/game/extensions/yrpp_b_api.h#L1867) | `enum { YR_B_MARKER_BEFORE=1,YR_B_MARKER_AFTER }` | —
枚举 | [`YR_B_MARKER_SELECTED`](../modern/game/extensions/yrpp_b_api.h#L1868) | `enum { YR_B_MARKER_SELECTED=1,YR_B_MARKER_HOVER=2,YR_B_MARKER_NATIVE=4, YR_B_MARKER_OBSERVER=8,YR_B_MARKER_ALLY=16,YR_B_MARKER_OWN=32,YR_B_MARKER_DETAILS=64,YR_B_MARKER_BOUNDS=128 }` | —
枚举 | [`YR_B_MARKER_WITH_DETAILS`](../modern/game/extensions/yrpp_b_api.h#L1880) | `enum { YR_B_MARKER_WITH_DETAILS=0x10000\|YR_B_MARKER,YR_B_MARKER_SHIELD=19 }` | —
回调类型 | [`YR_BMeasureV1`](../modern/game/extensions/yrpp_b_api.h#L1881) | `typedef int32_t (__cdecl *YR_BMeasureV1)(int32_t kind,int32_t index,int32_t* current,int32_t* maximum)` | —
回调类型 | [`YR_BPortraitV1`](../modern/game/extensions/yrpp_b_api.h#L1882) | `typedef int32_t (__cdecl *YR_BPortraitV1)(const YR_TechnoRefV1*,int32_t seat,int32_t x,int32_t y)` | —
枚举 | [`YR_B_HIDE_BAR`](../modern/game/extensions/yrpp_b_api.h#L1883) | `enum { YR_B_HIDE_BAR=1,YR_B_HIDE_BOARD=2,YR_B_HIDE_PIPS=4 }` | —
枚举 | [`YR_B_BAR_SHOW`](../modern/game/extensions/yrpp_b_api.h#L1888) | `enum { YR_B_BAR_SHOW=1,YR_B_BAR_FILL=2 }` | [D188](../modern/YRPP-X64-SDK.md?plain=1#L196)
结构 | [`YR_BBarLocalV1`](../modern/game/extensions/yrpp_b_api.h#L1889) | `int32_t strength,maximum,length; uint32_t flags` | —
C 声明 | [`YR_BarFill`](../modern/game/extensions/yrpp_b_api.h#L1895) | `static inline int32_t YR_BarFill(int32_t count,int32_t translucency)` | [D188](../modern/YRPP-X64-SDK.md?plain=1#L196)
C 声明 | [`YR_BarFillValid`](../modern/game/extensions/yrpp_b_api.h#L1900) | `static inline int32_t YR_BarFillValid(int32_t value,int32_t length)` | [D188](../modern/YRPP-X64-SDK.md?plain=1#L196)
枚举 | [`YR_B_ART_BOUNDS`](../modern/game/extensions/yrpp_b_api.h#L1909) | `enum { YR_B_ART_BOUNDS=1,YR_B_ART_VOXEL=2,YR_B_ART_OCCUPY=4 }` | —
结构 | [`YR_BLocalShapeV1`](../modern/game/extensions/yrpp_b_api.h#L1910) | `uint32_t struct_size; int32_t x,y,frame; char image[64],palette[64]` | [D188](../modern/YRPP-X64-SDK.md?plain=1#L196)
结构 | [`YR_BVisibleArtV1`](../modern/game/extensions/yrpp_b_api.h#L1915) | `uint32_t struct_size,flags; int32_t left,right; int32_t weapon_slots,occupy_range` | —
辅助回调 | [`YR_BVisibleArtV1.stamp`](../modern/game/extensions/yrpp_b_api.h#L1922) | `int32_t (__cdecl *stamp)(const YR_BLocalShapeV1*)` | —
枚举 | [`YR_B_MARKER_SPRITES`](../modern/game/extensions/yrpp_b_api.h#L1926) | `enum { YR_B_MARKER_SPRITES=256, YR_B_MARKER_GLYPHS=21 }` | —
结构 | [`YR_BMarkerRunV1`](../modern/game/extensions/yrpp_b_api.h#L1927) | `uint32_t struct_size, count; char image[64],palette[64]; int32_t x,y,step_x,step_y,align,above,ratio; int32_t frames[YR_B_MARKER_GLYPHS]` | —
结构 | [`YR_BMarkerV1`](../modern/game/extensions/yrpp_b_api.h#L1933) | `const YR_BRenderV1* render; uint32_t flags; int32_t strength,maximum,offset; int32_t left,top,right,bottom; const YR_BPointV1* brackets` | —
辅助回调 | [`YR_BMarkerV1.measure`](../modern/game/extensions/yrpp_b_api.h#L1937) | `YR_BMeasureV1 measure` | —
辅助回调 | [`YR_BMarkerV1.portrait`](../modern/game/extensions/yrpp_b_api.h#L1938) | `YR_BPortraitV1 portrait` | —
辅助回调 | [`YR_BMarkerV1.sprites`](../modern/game/extensions/yrpp_b_api.h#L1943) | `int32_t (__cdecl *sprites)(const YR_BMarkerRunV1*)` | —
枚举 | [`YR_B_AI_QUERY`](../modern/game/extensions/yrpp_b_api.h#L1946) | `enum { YR_B_AI_QUERY=0,YR_B_AI_START,YR_B_AI_RESUME,YR_B_AI_PAUSE,YR_B_AI_CANCEL, YR_B_AI_PLACE,YR_B_AI_NODE,YR_B_AI_ATTEMPTS,YR_B_AI_PREPARED,YR_B_AI_SELL }` | —
结构 | [`YR_BProductionV1`](../modern/game/extensions/yrpp_b_api.h#L1955) | `uint32_t struct_size,action; YR_BHouseV1 owner; int32_t kind,index; int32_t x,y,expected_id,attempts` | —
结构 | [`YR_BSaleV1`](../modern/game/extensions/yrpp_b_api.h#L1961) | `YR_BProductionV1 base; YR_TechnoRefV1 subject` | —
结构 | [`YR_BProductionStateV1`](../modern/game/extensions/yrpp_b_api.h#L1965) | `uint32_t struct_size; int32_t credits,power,drain,difficulty,nodes,naval,build_category,price; int32_t current_id,progress,suspended,finished,placed,x,y,attempts,result` | —
枚举 | [`YR_B_SHARED`](../modern/game/extensions/yrpp_b_api.h#L1970) | `enum { YR_B_SHARED=0,YR_B_MAIN,YR_B_INDEPENDENT,YR_B_BARRACKS,YR_B_AIRFIELD }` | —
枚举 | [`YR_B_TEST_BUILD`](../modern/game/extensions/yrpp_b_api.h#L1971) | `enum { YR_B_TEST_BUILD=1, YR_B_TEST_SITE=2 }` | —
结构 | [`YR_BFactoryV1`](../modern/game/extensions/yrpp_b_api.h#L1972) | `uint32_t struct_size; int32_t level,cost,can_build,legal,adjacent,power,drain; int32_t output,usage,present,outstanding,pending,progress,suspended,finished; int32_t current_id,current_kind,current_type,pending_kind,pending_type` | —
枚举 | [`YR_B_ASSIGNED`](../modern/game/extensions/yrpp_b_api.h#L1982) | `enum { YR_B_ASSIGNED=1,YR_B_CANCELLED,YR_B_CONSUMED,YR_B_EXITED, YR_B_DETACHED,YR_B_FACTORY_GONE,YR_B_REPLACED }` | —
结构 | [`YR_BLineV1`](../modern/game/extensions/yrpp_b_api.h#L1984) | `uint32_t struct_size; int32_t total,id,reason,product,kind,index,outstanding,progress,pending,suspended,finished; YR_BHouseV1 owner` | —
枚举 | [`YR_B_IRON`](../modern/game/extensions/yrpp_b_api.h#L1992) | `enum { YR_B_IRON=1,YR_B_FORCE=2,YR_B_BERSERK=4,YR_B_AIRSTRIKE=8 }` | [D189](../modern/YRPP-X64-SDK.md?plain=1#L205)
结构 | [`YR_BTintV1`](../modern/game/extensions/yrpp_b_api.h#L1993) | `int32_t iron,force,berserk,airstrike; uint32_t flags` | —
枚举 | [`YR_B_COLOR_SHP`](../modern/game/extensions/yrpp_b_api.h#L2001) | `enum { YR_B_COLOR_SHP=1,YR_B_COLOR_VOXEL,YR_B_COLOR_TURRET,YR_B_COLOR_VEHICLE,YR_B_COLOR_ATTACHMENT }` | —
结构 | [`YR_BColorV1`](../modern/game/extensions/yrpp_b_api.h#L2002) | `YR_BTintV1 effects; int32_t brightness,observer,player_slot,owner_slot,allied` | —
结构 | [`YR_BMapChangeV1`](../modern/game/extensions/yrpp_b_api.h#L2014) | `uint32_t struct_size; int32_t ore,crate,ambient,red,green,blue` | —
结构 | [`YR_BEventV1`](../modern/game/extensions/yrpp_b_api.h#L2018) | `uint32_t struct_size,stage; int32_t tick,instance,kind,type_index; YR_BHouseV1 owner; YR_TechnoRefV1 actor,target; YR_BPointV1 position; int32_t original,current` | [D153](../modern/YRPP-X64-EVENTS.md?plain=1#L1)
辅助回调 | [`YR_BEventV1.data.grind_result.weapon_rof`](../modern/game/extensions/yrpp_b_api.h#L2046) | `int32_t (__cdecl *weapon_rof)(int32_t ordinal)` | —
辅助回调 | [`YR_BEventV1.data.pick.at`](../modern/game/extensions/yrpp_b_api.h#L2076) | `int32_t (__cdecl *at)(uint32_t,int32_t,YR_TechnoRefV1*)` | —
辅助回调 | [`YR_BEventV1.data.pick.eligible`](../modern/game/extensions/yrpp_b_api.h#L2077) | `int32_t (__cdecl *eligible)(int32_t x,int32_t y)` | —
枚举 | [`YR_B_HIT_ART`](../modern/game/extensions/yrpp_b_api.h#L2298) | `enum { YR_B_HIT_ART=1,YR_B_FRAGMENTS,YR_B_WATER_ART }` | —
枚举 | [`YR_B_ART_KEEP`](../modern/game/extensions/yrpp_b_api.h#L2299) | `enum { YR_B_ART_KEEP=0,YR_B_ART_OMIT,YR_B_ART_PICK,YR_B_ART_ALL,YR_B_ART_DAMAGE,YR_B_ART_VOXELS }` | —
枚举 | [`YR_B_WET_CELL`](../modern/game/extensions/yrpp_b_api.h#L2300) | `enum { YR_B_WET_CELL=1,YR_B_SURFACE_SHIP=2,YR_B_NATIVE_SPLASH=4,YR_B_INVISIBLE_SHOT=8, YR_B_CONVENTIONAL=16,YR_B_ART_CAP=256 }` | —
结构 | [`YR_BFragmentRangeV1`](../modern/game/extensions/yrpp_b_api.h#L2302) | `int32_t slot,minimum,maximum` | —
结构 | [`YR_BImpactStyleV1`](../modern/game/extensions/yrpp_b_api.h#L2303) | `uint32_t struct_size,mode,count,repeat; int32_t z_adjust,scatter_min,scatter_max,damage_step; const int32_t* animations; const YR_BFragmentRangeV1* ranges` | —
枚举 | [`YR_B_EXPLODE_WATER`](../modern/game/extensions/yrpp_b_api.h#L2316) | `enum { YR_B_EXPLODE_WATER=1,YR_B_FULL_BLAST=2,YR_B_RANDOM_SPLASH=4 }` | —
结构 | [`YR_BLandingV1`](../modern/game/extensions/yrpp_b_api.h#L2317) | `uint32_t struct_size,flags,wake_count,splash_count; int32_t projectile; const int32_t* wakes; const int32_t* splashes` | —
枚举 | [`YR_B_FLOW_MAX`](../modern/game/extensions/yrpp_b_api.h#L2326) | `enum { YR_B_FLOW_MAX=32 }` | —
结构 | [`YR_BFlightRulesV1`](../modern/game/extensions/yrpp_b_api.h#L2327) | `uint32_t struct_size; int32_t pass,local,warhead,damage,delay,initial; double attenuation,edge; int32_t radius,interval,lost,houses,sync,silent; int32_t cycles,start,range,separate,suicide,force,fromFirer; int32_t weapons,groups; int32_t weapon[YR_B_FLOW_MAX],burst[YR_B_FLOW_MAX],count[YR_B_FLOW_MAX],wait[YR_B_FLOW_MAX]; int32_t atTarget,skipHeight,head,segments,minimum,maximum,firepower; int32_t turnCount,turnAnim[YR_B_FLOW_MAX]; int32_t barriers,retarget,location,tendency,holistic,marginal,repeat,face; YR_BPointV1 offset; YR_BPointV1 aim_offset,rotation_axis; int32_t bombard,lead,lead_max,mirror,inaccurate; double height,fall,gravity,fan; int32_t interceptable,house_mask[YR_B_FLOW_MAX]; char armor[96]` | —
结构 | [`YR_BBombardRulesV1`](../modern/game/extensions/yrpp_b_api.h#L2348) | `YR_BFlightRulesV1 base; double percent,shift` | [D071](../modern/PHOBOS-EXTENSION.md?plain=1#L103)
结构 | [`YR_BContactRulesV1`](../modern/game/extensions/yrpp_b_api.h#L2355) | `YR_BBombardRulesV1 bombard; int32_t target_snap_distance` | [D069](../modern/PHOBOS-EXTENSION.md?plain=1#L43)
结构 | [`YR_BExtraRowV1`](../modern/game/extensions/yrpp_b_api.h#L2360) | `int32_t warhead,damage,full; double chance` | —
结构 | [`YR_BExtraPlanV1`](../modern/game/extensions/yrpp_b_api.h#L2361) | `uint32_t struct_size,rows,weight_rows,rolls; const YR_BExtraRowV1* entries; const uint32_t* weights; const double* roll_chances; int32_t projectile` | —
结构 | [`YR_BReplyV1`](../modern/game/extensions/yrpp_b_api.h#L2368) | `uint32_t struct_size; int32_t value; double vx,vy,vz; union { const YR_BFlightRulesV1* flight_rules; const YR_BExtraPlanV1* extra_warheads; const YR_TechnoRefV1* selection; const YR_BPayloadV1* actions; const YR_BRangeV1* ranges; const YR_BJetV1* jet; const struct YR_ObjectRefV1* projectiles; const YR_BShadowLayerV1* layers; const YR_BSuccessorV1* successors; const YR_BLayoutV1* layout; const char* palette_file; const char* shape_file; const char* next_layer; const YR_BLayerEditV1* edits; const YR_BEmissionV1* emissions; const YR_BNoticeV1* notice; const YR_BPointV1* offsets; const YR_BSowV1* sow; const YR_BBadgeV1* badge; const YR_BImpactStyleV1* impact_style; const YR_BLandingV1* landing; const YR_BMapChangeV1* map_change; const int32_t* animations; int32_t impact_damage; int32_t air_delay; const YR_BFuseV1* fuses; const char* shield_name; const YR_BDisplaceV1* displace; const YR_BFieldLightV1* field_light; const uint16_t* tip_text; }; uint32_t count; YR_TechnoRefV1 target; YR_BHouseV1 owner; int32_t dx,dy` | —
回调类型 | [`YR_BCallbackV1`](../modern/game/extensions/yrpp_b_api.h#L2409) | `typedef int32_t (__cdecl *YR_BCallbackV1)(void*,const YR_BEventV1*,YR_BReplyV1*)` | —
结构 | [`YR_BEventsV1`](../modern/game/extensions/yrpp_b_api.h#L2410) | `uint32_t struct_size` | [D153](../modern/YRPP-X64-EVENTS.md?plain=1#L1)
表成员 | [`YR_BEventsV1.subscribe`](../modern/game/extensions/yrpp_b_api.h#L2415) | `uint64_t (__cdecl *subscribe)(uint32_t stage,int32_t priority,uint64_t key,YR_BCallbackV1,void*)` | —
表成员 | [`YR_BEventsV1.unsubscribe`](../modern/game/extensions/yrpp_b_api.h#L2416) | `int32_t (__cdecl *unsubscribe)(uint64_t handle)` | —
表成员 | [`YR_BEventsV1.decode_cell`](../modern/game/extensions/yrpp_b_api.h#L2419) | `int32_t (__cdecl *decode_cell)(int32_t format,int32_t packed,int32_t width,int32_t height,YR_BPointV1*)` | —
表成员 | [`YR_BEventsV1.decode_seat`](../modern/game/extensions/yrpp_b_api.h#L2420) | `int32_t (__cdecl *decode_seat)(int32_t encoded,int32_t* slot)` | —
表成员 | [`YR_BEventsV1.waypoint_id`](../modern/game/extensions/yrpp_b_api.h#L2421) | `int32_t (__cdecl *waypoint_id)(const char* letters,uint32_t length,int32_t* index)` | —
回调类型 | [`YR_CalculateExtraThreatV1`](../modern/game/extensions/yrpp_b_api.h#L2428) | `typedef double (__cdecl *YR_CalculateExtraThreatV1)(void*,const YR_TechnoRefV1*, const YR_TechnoRefV1*,double)` | —
结构 | [`YR_ExtraThreatBindingV1`](../modern/game/extensions/yrpp_b_api.h#L2430) | `uint32_t struct_size; void* context` | [D212](../modern/YRPP-X64-SDK.md?plain=1#L455)
辅助回调 | [`YR_ExtraThreatBindingV1.calculate`](../modern/game/extensions/yrpp_b_api.h#L2432) | `YR_CalculateExtraThreatV1 calculate` | —
C 声明 | [`YR_ExtraThreatDispatch`](../modern/game/extensions/yrpp_b_api.h#L2435) | `static inline int32_t __cdecl YR_ExtraThreatDispatch(void* opaque,const YR_BEventV1* event,YR_BReplyV1* reply)` | —
C 声明 | [`RegisterCalculateExtraThreatCallback`](../modern/game/extensions/yrpp_b_api.h#L2443) | `static inline uint64_t RegisterCalculateExtraThreatCallback(const YR_BEventsV1* events, int32_t priority,uint64_t provider,YR_ExtraThreatBindingV1* binding)` | [D212](../modern/YRPP-X64-SDK.md?plain=1#L455)
C 声明 | [`UnregisterCalculateExtraThreatCallback`](../modern/game/extensions/yrpp_b_api.h#L2449) | `static inline int32_t UnregisterCalculateExtraThreatCallback(const YR_BEventsV1* events,uint64_t handle)` | [D212](../modern/YRPP-X64-SDK.md?plain=1#L455)
枚举 | [`YR_B_GRANTED`](../modern/game/extensions/yrpp_b_api.h#L2453) | `enum { YR_B_GRANTED=1, YR_B_AT_LIMIT=2 }` | —
枚举 | [`YR_B_VOC_TYPE`](../modern/game/extensions/yrpp_b_api.h#L2454) | `enum { YR_B_VOC_TYPE=100 }` | —
枚举 | [`YR_B_PROBE_WEAPON`](../modern/game/extensions/yrpp_b_api.h#L2458) | `enum { YR_B_PROBE_WEAPON=1, YR_B_PROBE_RANGE=2, YR_B_PROBE_ZONE=4, YR_B_PROBE_ENTRY=8, YR_B_PROBE_BRIDGE=16 }` | —
枚举 | [`YR_B_REDIRECT`](../modern/game/extensions/yrpp_b_api.h#L2459) | `enum { YR_B_REDIRECT=1,YR_B_RESTORE_FOCUS,YR_B_STAND_DOWN,YR_B_ENGAGE,YR_B_CAPTURE,YR_B_OCCUPY,YR_B_REPAIR_BRIDGE }` | —
结构 | [`YR_BTacticsV1`](../modern/game/extensions/yrpp_b_api.h#L2460) | `uint32_t struct_size; YR_BHouseV1 owner,opponent; int32_t tick,unit_id,opponent_id,current,queued,started,target_id,destination_id; int32_t team,script,line,step_done,focus_id,mission_target_id; YR_TechnoRefV1 focus,mission_target; int32_t recruited_allowed,initiated,transported,controlled,disabled; int32_t same_zone,capture,occupy,occupants,capacity; int32_t slot,damage,spawner,weapon_valid; YR_BCandidateV1 weapon` | —
结构 | [`YR_BTacticsDetailV1`](../modern/game/extensions/yrpp_b_api.h#L2474) | `YR_BTacticsV1 base; int32_t script_type,team_created` | —
枚举 | [`YR_B_TEAM_REFORM`](../modern/game/extensions/yrpp_b_api.h#L2481) | `enum { YR_B_TEAM_REFORM=1, YR_B_TEAM_REGROUP=2, YR_B_TEAM_SUSPENDED=4, YR_B_TEAM_LEAVING=8, YR_B_TEAM_SUICIDE=16, YR_B_TEAM_FOREIGN=32 }` | —
枚举 | [`YR_B_SITE_PLACED`](../modern/game/extensions/yrpp_b_api.h#L2483) | `enum { YR_B_SITE_PLACED=1, YR_B_SITE_POWERED=2, YR_B_SITE_DISABLED=4, YR_B_SITE_EMP=8, YR_B_SITE_WARP=16, YR_B_SITE_SELLING=32, YR_B_SITE_DISCOVERED=64, YR_B_SITE_BUNKER=128, YR_B_SITE_RESERVED=256, YR_B_SITE_LINKED_ACTOR=512, YR_B_SITE_BRIDGE_HUT=1024, YR_B_SITE_CAN_REPAIR=2048 }` | —
结构 | [`YR_BResponderV1`](../modern/game/extensions/yrpp_b_api.h#L2487) | `YR_BTacticsDetailV1 detail; int32_t team_type,action,argument,team_size; uint32_t team_flags,site_flags; YR_TechnoRefV1 first_member,next_member` | —
结构 | [`YR_BRouteFactsV1`](../modern/game/extensions/yrpp_b_api.h#L2495) | `YR_BResponderV1 base; int32_t attack_move,airborne,type_index; YR_BPointV1 origin` | —
结构 | [`YR_BRoutePressureV1`](../modern/game/extensions/yrpp_b_api.h#L2500) | `YR_BRouteFactsV1 base; int32_t pressure` | —
结构 | [`YR_BTargetFactsV1`](../modern/game/extensions/yrpp_b_api.h#L2507) | `uint32_t struct_size; YR_BHouseV1 owner; YR_BPointV1 origin; int32_t legal,warping,air,allied,disguised,cloaked,sensed; int32_t width,height,armor,damage100,range,air_bonus` | —
结构 | [`YR_BTargetDetailsV1`](../modern/game/extensions/yrpp_b_api.h#L2516) | `YR_BTargetFactsV1 base; uint32_t verses_nonzero; uint32_t protection` | [D189](../modern/YRPP-X64-SDK.md?plain=1#L205)
结构 | [`YR_BApproachV1`](../modern/game/extensions/yrpp_b_api.h#L2521) | `uint32_t struct_size; int32_t movement,speed,source_zone,destination_zone; int32_t clear,found; YR_BPointV1 position` | —
结构 | [`YR_BMagazineV1`](../modern/game/extensions/yrpp_b_api.h#L2529) | `uint32_t struct_size; YR_TechnoRefV1 actor,target; YR_BHouseV1 owner; YR_BPointV1 position; int32_t tick,type_index,rounds,capacity,rearm,reload; int32_t berserk,disabled` | —
枚举 | [`YR_B_START_RELOAD`](../modern/game/extensions/yrpp_b_api.h#L2537) | `enum { YR_B_START_RELOAD=1, YR_B_RESET_REARM=2 }` | —
结构 | [`YR_BPrerequisiteV1`](../modern/game/extensions/yrpp_b_api.h#L2538) | `uint32_t struct_size; int32_t tech_level,owned,active,virtual_count,building_requirement` | —
结构 | [`YR_BHarvestV1`](../modern/game/extensions/yrpp_b_api.h#L2542) | `uint32_t struct_size; YR_TechnoRefV1 actor; YR_BHouseV1 owner; int32_t x,y,ore,levels; double multiplier; int32_t taken,credits` | —
结构 | [`YR_BOperationsV1`](../modern/game/extensions/yrpp_b_api.h#L2550) | `uint32_t struct_size` | [D189](../modern/YRPP-X64-SDK.md?plain=1#L205)
表成员 | [`YR_BOperationsV1.deliver`](../modern/game/extensions/yrpp_b_api.h#L2555) | `int32_t (__cdecl *deliver)(uint64_t token,YR_BHouseV1 owner,int32_t type,int32_t group)` | —
表成员 | [`YR_BOperationsV1.revoke`](../modern/game/extensions/yrpp_b_api.h#L2556) | `int32_t (__cdecl *revoke)(uint64_t token,YR_BHouseV1 owner,int32_t type,int32_t group,int32_t count)` | —
表成员 | [`YR_BOperationsV1.resolve_seat`](../modern/game/extensions/yrpp_b_api.h#L2557) | `int32_t (__cdecl *resolve_seat)(int32_t encoded,YR_BHouseV1* owner)` | —
表成员 · 可选 | [`YR_BOperationsV1.attach`](../modern/game/extensions/yrpp_b_api.h#L2565) | `int32_t (__cdecl *attach)(uint64_t token,const YR_TechnoRefV1* target, YR_BHouseV1 owner,const YR_TechnoRefV1* invoker,const YR_TechnoRefV1* origin, int32_t has_delay,int32_t skip_unknown,const YR_EffectItemV1* items,uint32_t count,int32_t* applied)` | —
表成员 | [`YR_BOperationsV1.detonate_attached`](../modern/game/extensions/yrpp_b_api.h#L2570) | `int32_t (__cdecl *detonate_attached)(uint64_t token,const YR_TechnoRefV1* target,int32_t bomb_id)` | —
表成员 · 可选 | [`YR_BOperationsV1.actor`](../modern/game/extensions/yrpp_b_api.h#L2573) | `int32_t (__cdecl *actor)(const YR_TechnoRefV1*,int32_t slot,YR_BActorV1*)` | —
表成员 | [`YR_BOperationsV1.super_action`](../modern/game/extensions/yrpp_b_api.h#L2580) | `int32_t (__cdecl *super_action)(uint64_t,YR_BHouseV1,int32_t index,int32_t action, int32_t option,int32_t cell_x,int32_t cell_y,YR_BSuperV1*)` | —
表成员 | [`YR_BOperationsV1.payload`](../modern/game/extensions/yrpp_b_api.h#L2584) | `int32_t (__cdecl *payload)(uint64_t,const YR_BPayloadV1*,int32_t* result)` | —
表成员 | [`YR_BOperationsV1.projectile`](../modern/game/extensions/yrpp_b_api.h#L2586) | `int32_t (__cdecl *projectile)(const struct YR_ObjectRefV1*,YR_BEventV1*)` | —
表成员 | [`YR_BOperationsV1.bind_key`](../modern/game/extensions/yrpp_b_api.h#L2588) | `uint64_t (__cdecl *bind_key)(uint32_t key,uint32_t modifiers,int32_t priority, uint64_t provider,YR_BCallbackV1,void*)` | —
表成员 | [`YR_BOperationsV1.view`](../modern/game/extensions/yrpp_b_api.h#L2592) | `int32_t (__cdecl *view)(uint32_t mode,YR_BHouseV1* owner,int32_t x,int32_t y,int32_t radius)` | —
表成员 | [`YR_BOperationsV1.sight`](../modern/game/extensions/yrpp_b_api.h#L2595) | `int32_t (__cdecl *sight)(uint64_t,YR_BHouseV1 owner,uint32_t mode,int32_t x,int32_t y,int32_t radius)` | —
表成员 | [`YR_BOperationsV1.attachment`](../modern/game/extensions/yrpp_b_api.h#L2598) | `int32_t (__cdecl *attachment)(uint64_t,const YR_BAttachmentV1*,int32_t* instance)` | —
表成员 | [`YR_BOperationsV1.attach_from`](../modern/game/extensions/yrpp_b_api.h#L2599) | `int32_t (__cdecl *attach_from)(uint64_t,const YR_TechnoRefV1* target,YR_BHouseV1 owner, const YR_TechnoRefV1* invoker,const YR_BOriginV1*,uint32_t flags, const YR_EffectItemV1*,uint32_t count,int32_t* applied)` | —
表成员 | [`YR_BOperationsV1.effect_layer`](../modern/game/extensions/yrpp_b_api.h#L2603) | `int32_t (__cdecl *effect_layer)(const YR_TechnoRefV1*,int32_t index,YR_BLayerV1*)` | —
表成员 | [`YR_BOperationsV1.waypoint`](../modern/game/extensions/yrpp_b_api.h#L2604) | `int32_t (__cdecl *waypoint)(int32_t id,YR_BPointV1* cell)` | —
表成员 | [`YR_BOperationsV1.audio`](../modern/game/extensions/yrpp_b_api.h#L2607) | `int32_t (__cdecl *audio)(uint32_t op,int32_t voc,YR_BPointV1 position,int32_t volume,uint64_t* handle)` | —
表成员 | [`YR_BOperationsV1.production`](../modern/game/extensions/yrpp_b_api.h#L2612) | `int32_t (__cdecl *production)(uint64_t,const YR_BProductionV1*,YR_BProductionStateV1*)` | —
表成员 | [`YR_BOperationsV1.surface`](../modern/game/extensions/yrpp_b_api.h#L2614) | `int32_t (__cdecl *surface)(uint64_t generation,YR_BPointV1,YR_BSurfaceV1*)` | —
表成员 | [`YR_BOperationsV1.attachment_state`](../modern/game/extensions/yrpp_b_api.h#L2615) | `int32_t (__cdecl *attachment_state)(const struct YR_ObjectRefV1*,YR_BAttachmentStateV1*)` | —
表成员 | [`YR_BOperationsV1.bomb`](../modern/game/extensions/yrpp_b_api.h#L2618) | `int32_t (__cdecl *bomb)(uint64_t,const YR_TechnoRefV1*,YR_BBombV1*)` | —
表成员 | [`YR_BOperationsV1.shorten_fuse`](../modern/game/extensions/yrpp_b_api.h#L2619) | `int32_t (__cdecl *shorten_fuse)(uint64_t,const YR_BFuseV1*)` | —
表成员 | [`YR_BOperationsV1.candidate`](../modern/game/extensions/yrpp_b_api.h#L2620) | `int32_t (__cdecl *candidate)(int32_t slot,int32_t check_range,YR_BCandidateV1*)` | —
表成员 | [`YR_BOperationsV1.view_state`](../modern/game/extensions/yrpp_b_api.h#L2623) | `int32_t (__cdecl *view_state)(int32_t slot,int32_t x,int32_t y,YR_BViewStateV1*)` | —
表成员 · 可选 | [`YR_BOperationsV1.factory`](../modern/game/extensions/yrpp_b_api.h#L2627) | `int32_t (__cdecl *factory)(const YR_BProductionV1*,const YR_TechnoRefV1* producer, uint32_t lane,int32_t ordinal,uint32_t tests,YR_BFactoryV1*)` | —
表成员 | [`YR_BOperationsV1.asset`](../modern/game/extensions/yrpp_b_api.h#L2635) | `int32_t (__cdecl *asset)(uint64_t generation,int32_t kind,const char* name,int32_t id)` | [D180](../modern/YRPP-X64-SDK.md?plain=1#L127)
表成员 | [`YR_BOperationsV1.set_firer_owner`](../modern/game/extensions/yrpp_b_api.h#L2638) | `int32_t (__cdecl *set_firer_owner)(uint64_t,const struct YR_ObjectRefV1*,const YR_BHouseV1* owner)` | —
表成员 | [`YR_BOperationsV1.line`](../modern/game/extensions/yrpp_b_api.h#L2640) | `int32_t (__cdecl *line)(uint64_t generation,int32_t ordinal,YR_BLineV1*)` | —
表成员 | [`YR_BOperationsV1.detach_from`](../modern/game/extensions/yrpp_b_api.h#L2643) | `int32_t (__cdecl *detach_from)(uint64_t,const YR_TechnoRefV1*,const YR_BLayerFilterV1*, int32_t filter,const char* const* ids,uint32_t count,int32_t* affected)` | —
表成员 | [`YR_BOperationsV1.tactics`](../modern/game/extensions/yrpp_b_api.h#L2653) | `int32_t (__cdecl *tactics)(const YR_TechnoRefV1*,const YR_TechnoRefV1*, uint32_t probes,int32_t slot,YR_BTacticsV1*)` | —
表成员 | [`YR_BOperationsV1.direct`](../modern/game/extensions/yrpp_b_api.h#L2659) | `int32_t (__cdecl *direct)(uint64_t,uint32_t mode,const YR_TechnoRefV1* actor, const YR_BTacticsV1* expected,const YR_TechnoRefV1* target,const YR_TechnoRefV1* previous_mission_target)` | —
表成员 | [`YR_BOperationsV1.target_facts`](../modern/game/extensions/yrpp_b_api.h#L2661) | `int32_t (__cdecl *target_facts)(YR_BHouseV1 viewer,const YR_TechnoRefV1* firer, const YR_TechnoRefV1* target,int32_t weapon_index,int32_t warhead_index,YR_BTargetFactsV1*)` | —
表成员 | [`YR_BOperationsV1.parent`](../modern/game/extensions/yrpp_b_api.h#L2665) | `int32_t (__cdecl *parent)(int32_t child,YR_BParentV1*)` | —
表成员 | [`YR_BOperationsV1.grid`](../modern/game/extensions/yrpp_b_api.h#L2669) | `int32_t (__cdecl *grid)(YR_BHouseV1 owner,int32_t plant,YR_BPointV1 center,double* scale,int64_t* bonus)` | —
表成员 | [`YR_BOperationsV1.endpoint`](../modern/game/extensions/yrpp_b_api.h#L2673) | `int32_t (__cdecl *endpoint)(const YR_TechnoRefV1*,const struct YR_ObjectRefV1*, int32_t slot,YR_BPointV1* out)` | —
表成员 | [`YR_BOperationsV1.caption`](../modern/game/extensions/yrpp_b_api.h#L2678) | `int32_t (__cdecl *caption)(const char* label,int32_t scheme,int32_t x,int32_t y, int32_t measure,int32_t* width,int32_t* height)` | —
表成员 | [`YR_BOperationsV1.approach`](../modern/game/extensions/yrpp_b_api.h#L2683) | `int32_t (__cdecl *approach)(const YR_TechnoRefV1*,int32_t x,int32_t y, int32_t layer,int32_t search,YR_BApproachV1*)` | —
表成员 · 可选 | [`YR_BOperationsV1.stamp_owner`](../modern/game/extensions/yrpp_b_api.h#L2687) | `int32_t (__cdecl *stamp_owner)(YR_BHouseV1,const YR_BStampV1*,uint32_t)` | —
表成员 | [`YR_BOperationsV1.magazine`](../modern/game/extensions/yrpp_b_api.h#L2696) | `int32_t (__cdecl *magazine)(uint64_t,const YR_TechnoRefV1*,YR_BMagazineV1*)` | —
表成员 | [`YR_BOperationsV1.set_ammo`](../modern/game/extensions/yrpp_b_api.h#L2697) | `int32_t (__cdecl *set_ammo)(uint64_t,const YR_BMagazineV1*,int32_t rounds,uint32_t flags)` | —
表成员 · 可选 | [`YR_BOperationsV1.detonate`](../modern/game/extensions/yrpp_b_api.h#L2705) | `int32_t (__cdecl *detonate)(uint64_t,const YR_BPayloadV1*,int32_t projectile,int32_t current)` | —
表成员 | [`YR_BOperationsV1.prerequisite`](../modern/game/extensions/yrpp_b_api.h#L2711) | `int32_t (__cdecl *prerequisite)(YR_BHouseV1,int32_t kind,int32_t index,YR_BPrerequisiteV1*)` | —
表成员 | [`YR_BOperationsV1.harvest_cell`](../modern/game/extensions/yrpp_b_api.h#L2714) | `int32_t (__cdecl *harvest_cell)(uint64_t token,YR_BHarvestV1* io)` | —
表成员 | [`YR_BOperationsV1.override_target`](../modern/game/extensions/yrpp_b_api.h#L2719) | `int32_t (__cdecl *override_target)(uint64_t token,uint32_t operation, const YR_TechnoRefV1* actor,YR_BHouseV1 owner,const YR_TechnoRefV1* target,YR_BHouseV1 other)` | —
表成员 | [`YR_BOperationsV1.members`](../modern/game/extensions/yrpp_b_api.h#L2725) | `int32_t (__cdecl *members)(uint64_t generation,YR_BPointV1 position,int32_t deck, YR_BMemberV1* records,uint32_t capacity,uint32_t stride)` | —
表成员 | [`YR_BOperationsV1.intercept`](../modern/game/extensions/yrpp_b_api.h#L2730) | `int32_t (__cdecl *intercept)(uint64_t token,const YR_TechnoRefV1* actor,YR_BHouseV1 owner, const struct YR_ObjectRefV1* projectile,YR_BHouseV1 other,int32_t release)` | —
表成员 · 可选 | [`YR_BOperationsV1.shield`](../modern/game/extensions/yrpp_b_api.h#L2736) | `int32_t (__cdecl *shield)(const YR_TechnoRefV1*,int32_t warhead,YR_BShieldV1*)` | —
表成员 | [`YR_BOperationsV1.step`](../modern/game/extensions/yrpp_b_api.h#L2737) | `int32_t (__cdecl *step)(const YR_TechnoRefV1*,YR_BHouseV1 owner,YR_BPointV1,YR_BShiftProbeV1*)` | —
表成员 | [`YR_BOperationsV1.field_hit`](../modern/game/extensions/yrpp_b_api.h#L2741) | `int32_t (__cdecl *field_hit)(uint64_t token,const YR_BFieldHitV1*,int32_t* result)` | —
表成员 | [`YR_BOperationsV1.air_sample`](../modern/game/extensions/yrpp_b_api.h#L2746) | `int32_t (__cdecl *air_sample)(YR_BHouseV1 viewer,int32_t region,int32_t ordinal, YR_BAirSampleV1* sample)` | —
表成员 | [`YR_BOperationsV1.refresh_light`](../modern/game/extensions/yrpp_b_api.h#L2751) | `int32_t (__cdecl *refresh_light)(uint64_t token,uint64_t generation,int32_t x,int32_t y)` | —
表成员 · 可选 | [`YR_BOperationsV1.projectile_link`](../modern/game/extensions/yrpp_b_api.h#L2756) | `int32_t (__cdecl *projectile_link)(const struct YR_ObjectRefV1* key,struct YR_ObjectRefV1* target,int32_t* multiplier)` | —
表成员 · 可选 | [`YR_BOperationsV1.set_layer`](../modern/game/extensions/yrpp_b_api.h#L2760) | `int32_t (__cdecl *set_layer)(uint64_t subscription,int32_t kind,int32_t value)` | —
结构 | [`YR_BOrderedLayersV1`](../modern/game/extensions/yrpp_b_api.h#L2768) | `YR_BOperationsV1 base` | [D119](../modern/PHOBOS-EXTENSION.md?plain=1#L935) [D172](../modern/YRPP-X64-SDK.md?plain=1#L21) [D189](../modern/YRPP-X64-SDK.md?plain=1#L205)
表成员 | [`YR_BOrderedLayersV1.ordered_layer`](../modern/game/extensions/yrpp_b_api.h#L2770) | `int32_t (__cdecl *ordered_layer)(int32_t ordinal,YR_BLayerRecordV1* out)` | —
结构 | [`YR_BCritOperationsV1`](../modern/game/extensions/yrpp_b_api.h#L2780) | `YR_BOrderedLayersV1 base` | [D119](../modern/PHOBOS-EXTENSION.md?plain=1#L935) [D172](../modern/YRPP-X64-SDK.md?plain=1#L21)
表成员 | [`YR_BCritOperationsV1.crit_chance`](../modern/game/extensions/yrpp_b_api.h#L2782) | `int32_t (__cdecl *crit_chance)(const YR_TechnoRefV1* firer,int32_t warhead, double base_chance,double* result)` | —
表成员 | [`YR_BCritOperationsV1.set_critical_rule`](../modern/game/extensions/yrpp_b_api.h#L2787) | `int32_t (__cdecl *set_critical_rule)(uint64_t subscription,int32_t warhead,uint32_t modes)` | —
表成员 | [`YR_BCritOperationsV1.critical_context`](../modern/game/extensions/yrpp_b_api.h#L2791) | `int32_t (__cdecl *critical_context)(int32_t field,double* result)` | —

### yrpp_building · [yrpp_building.h](../modern/game/extensions/yrpp_building.h)

引用本头文件的章节　[D066](../modern/EXTENSION-WORK.md?plain=1#L407)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_RULE_VALUE`](../modern/game/extensions/yrpp_building.h#L12) | `enum { YR_RULE_VALUE, YR_ART_VALUE, YR_PLAYER_VALUE }` | —
枚举 | [`YR_INTEGER`](../modern/game/extensions/yrpp_building.h#L13) | `enum { YR_INTEGER, YR_BOOLEAN, YR_ZONE, YR_SUPER_ID, YR_PRESENT }` | —
枚举 | [`YR_SOUND_ID`](../modern/game/extensions/yrpp_building.h#L16) | `enum { YR_SOUND_ID, YR_ANIM_ID, YR_SPEED_ID, YR_BUILDING_ID, YR_LAND_ID=4 }` | —
结构 | [`YR_BindSourceV1`](../modern/game/extensions/yrpp_building.h#L17) | `void* context` | —
辅助回调 | [`YR_BindSourceV1.number`](../modern/game/extensions/yrpp_building.h#L19) | `int32_t (__cdecl *number)(void*,uint32_t,const char*,const char*,uint32_t,int32_t)` | —
辅助回调 | [`YR_BindSourceV1.text`](../modern/game/extensions/yrpp_building.h#L20) | `int32_t (__cdecl *text)(void*,uint32_t,const char*,const char*,char*,uint32_t)` | —
辅助回调 | [`YR_BindSourceV1.real`](../modern/game/extensions/yrpp_building.h#L21) | `double (__cdecl *real)(void*,const char*,const char*,double)` | —
辅助回调 | [`YR_BindSourceV1.resolve`](../modern/game/extensions/yrpp_building.h#L22) | `int32_t (__cdecl *resolve)(uint32_t,const char*)` | [D180](../modern/YRPP-X64-SDK.md?plain=1#L127)
结构 | [`YR_IntervalV1`](../modern/game/extensions/yrpp_building.h#L24) | `int32_t low,high` | —
结构 | [`YR_FacilityPlanV1`](../modern/game/extensions/yrpp_building.h#L25) | `int32_t victimWeapon,infiltratorWeapon; YR_IntervalV1 guard; double occupyDamage,occupyROF,bunkerDamage,bunkerROF,extraDamage,extraROF; int32_t bunkerDelay,up,down,sell,online,charge,satellite,drown,power,aiPower,aiEnhancers,jam,gain; int32_t bunkerAny,customAI,range; uint32_t fields` | —
结构 | [`YR_BuildingPlanV1`](../modern/game/extensions/yrpp_building.h#L33) | `int32_t vehicle,face,sell,delay,speed,zone; int32_t idle,lowIdle,fire,lowFire,idleRate,fireRate; int32_t random,hideAlpha,depth,obstacle,turret` | —
结构 | [`YR_PreviewV1`](../modern/game/extensions/yrpp_building.h#L38) | `int32_t x,y,z,frame,alpha,preview,remap; char shape[256],palette[256]` | —
结构 | [`YR_GridV1`](../modern/game/extensions/yrpp_building.h#L42) | `int32_t expand,corners,preview,fill,disableYellow,disableRed,opacity,refresh; int32_t colors[3][3],alpha,land[3],water[3],styles[4]` | —
结构 | [`YR_BuildDefaultsV1`](../modern/game/extensions/yrpp_building.h#L46) | `YR_IntervalV1 guard; int32_t bunkerDelay,hover; YR_BuildingPlanV1 building; YR_PreviewV1 preview; YR_GridV1 grid; int32_t mobile,directRally,cleanAir,placing,direction,productionPose,fieldPose,defaultPose` | —
结构 | [`YR_NoticeV1`](../modern/game/extensions/yrpp_building.h#L54) | `int32_t x,y; uint32_t audience` | —
结构 | [`YR_TransferV1`](../modern/game/extensions/yrpp_building.h#L55) | `int32_t request,show,target,income; YR_NoticeV1 source,destination` | —
结构 | [`YR_PowerPartV1`](../modern/game/extensions/yrpp_building.h#L59) | `int64_t supply,budget,loadDelta,extra,budgetExtra` | —
结构 | [`YR_RoofV1`](../modern/game/extensions/yrpp_building.h#L62) | `char Anim[16],AnimDamaged[16],AnimGarrisoned[16]; int32_t x,y,YSort,ZAdjust,Powered,PoweredLight,PoweredEffect,PoweredSpecial` | —
结构 | [`YR_FactoryPlanV1`](../modern/game/extensions/yrpp_building.h#L66) | `int32_t direction,bib,rows,defaultPose,hasRoof,upgrade; YR_RoofV1 roof` | —
结构 | [`YR_FactoryFactsV1`](../modern/game/extensions/yrpp_building.h#L70) | `int32_t id,upgrade,linear,naval,warFactory,docks,canAnimate; const char *name,*art` | —
结构 | [`YR_LandingV1`](../modern/game/extensions/yrpp_building.h#L74) | `int32_t carrier,dock,slot,heading,pose,production,defaultPose,landing,airport,current,fallback` | —
结构 | [`YR_HealPlanV1`](../modern/game/extensions/yrpp_building.h#L77) | `int32_t limit,allies,controlled` | —
结构 | [`YR_BuildingPolicyV1`](../modern/game/extensions/yrpp_building.h#L81) | `uint32_t struct_size` | —
辅助回调 | [`YR_BuildingPolicyV1.reset`](../modern/game/extensions/yrpp_building.h#L83) | `void (__cdecl *reset)(void)` | —
辅助回调 | [`YR_BuildingPolicyV1.begin`](../modern/game/extensions/yrpp_building.h#L84) | `int32_t (__cdecl *begin)(const YR_BindSourceV1*,const YR_SidebarConfigV2*,YR_BuildDefaultsV1*)` | —
辅助回调 | [`YR_BuildingPolicyV1.facility`](../modern/game/extensions/yrpp_building.h#L85) | `int32_t (__cdecl *facility)(const YR_BindSourceV1*,const char*,int32_t,int32_t,const PH_FacilityOptionsV1*,YR_FacilityPlanV1*)` | —
辅助回调 | [`YR_BuildingPolicyV1.building`](../modern/game/extensions/yrpp_building.h#L86) | `int32_t (__cdecl *building)(const YR_BindSourceV1*,const char*,const char*,const PH_BuildingOptionsV1*,YR_BuildingPlanV1*,YR_PreviewV1*)` | —
辅助回调 | [`YR_BuildingPolicyV1.factory`](../modern/game/extensions/yrpp_building.h#L87) | `int32_t (__cdecl *factory)(const YR_BindSourceV1*,const YR_FactoryFactsV1*,YR_FactoryPlanV1*)` | —
辅助回调 | [`YR_BuildingPolicyV1.product`](../modern/game/extensions/yrpp_building.h#L88) | `int32_t (__cdecl *product)(const YR_BindSourceV1*,const char*,int32_t,int32_t)` | —
辅助回调 | [`YR_BuildingPolicyV1.country`](../modern/game/extensions/yrpp_building.h#L89) | `int32_t (__cdecl *country)(const YR_BindSourceV1*,const char*)` | —
辅助回调 | [`YR_BuildingPolicyV1.training`](../modern/game/extensions/yrpp_building.h#L90) | `void (__cdecl *training)(int32_t,void*,void (__cdecl *)(void*,const char*,int32_t))` | —
辅助回调 | [`YR_BuildingPolicyV1.terrain`](../modern/game/extensions/yrpp_building.h#L91) | `int32_t (__cdecl *terrain)(const YR_BindSourceV1*,const char*,int32_t)` | —
辅助回调 | [`YR_BuildingPolicyV1.campaign`](../modern/game/extensions/yrpp_building.h#L92) | `int32_t (__cdecl *campaign)(const YR_BindSourceV1*)` | —
辅助回调 | [`YR_BuildingPolicyV1.upgrade`](../modern/game/extensions/yrpp_building.h#L93) | `int32_t (__cdecl *upgrade)(int32_t,int32_t,int32_t,int32_t,int32_t,int32_t,int32_t)` | —
辅助回调 | [`YR_BuildingPolicyV1.automatic`](../modern/game/extensions/yrpp_building.h#L94) | `int32_t (__cdecl *automatic)(int32_t,int32_t,int32_t,int32_t)` | —
辅助回调 | [`YR_BuildingPolicyV1.landing`](../modern/game/extensions/yrpp_building.h#L95) | `int32_t (__cdecl *landing)(const YR_LandingV1*)` | —
辅助回调 | [`YR_BuildingPolicyV1.form`](../modern/game/extensions/yrpp_building.h#L96) | `uint32_t (__cdecl *form)(uint32_t,uint32_t)` | —
辅助回调 | [`YR_BuildingPolicyV1.deploy`](../modern/game/extensions/yrpp_building.h#L97) | `int32_t (__cdecl *deploy)(int32_t,int32_t,int32_t,int32_t,int32_t)` | —
辅助回调 | [`YR_BuildingPolicyV1.animation`](../modern/game/extensions/yrpp_building.h#L98) | `int32_t (__cdecl *animation)(const YR_BuildingPlanV1*,int32_t,int32_t,int32_t,uint64_t*,int32_t)` | —
辅助回调 | [`YR_BuildingPolicyV1.validate`](../modern/game/extensions/yrpp_building.h#L99) | `int32_t (__cdecl *validate)(uint64_t)` | —
辅助回调 | [`YR_BuildingPolicyV1.capture`](../modern/game/extensions/yrpp_building.h#L100) | `int32_t (__cdecl *capture)(const PH_FacilityRulesV1*,const PH_FacilityRulesV1*,int32_t)` | —
辅助回调 | [`YR_BuildingPolicyV1.charge`](../modern/game/extensions/yrpp_building.h#L101) | `int32_t (__cdecl *charge)(const YR_FacilityPlanV1*,int64_t,int32_t,int32_t)` | —
辅助回调 | [`YR_BuildingPolicyV1.level`](../modern/game/extensions/yrpp_building.h#L102) | `int32_t (__cdecl *level)(const YR_BindSourceV1*,const char*)` | —
辅助回调 | [`YR_BuildingPolicyV1.service`](../modern/game/extensions/yrpp_building.h#L103) | `int32_t (__cdecl *service)(const PH_FacilityRulesV1*,int32_t)` | —
辅助回调 | [`YR_BuildingPolicyV1.repair`](../modern/game/extensions/yrpp_building.h#L104) | `void (__cdecl *repair)(const PH_FacilityRulesV1*,int32_t,int32_t,int32_t,double,int32_t*,int32_t*)` | —
辅助回调 | [`YR_BuildingPolicyV1.factor`](../modern/game/extensions/yrpp_building.h#L105) | `double (__cdecl *factor)(const YR_FacilityPlanV1*,const YR_FacilityPlanV1*,int32_t,int32_t,double)` | —
辅助回调 | [`YR_BuildingPolicyV1.healing`](../modern/game/extensions/yrpp_building.h#L106) | `void (__cdecl *healing)(int32_t,int32_t,int32_t,int32_t,YR_HealPlanV1*)` | —
辅助回调 | [`YR_BuildingPolicyV1.pip`](../modern/game/extensions/yrpp_building.h#L107) | `void (__cdecl *pip)(int32_t,int32_t,int32_t*,int32_t*,int32_t*)` | —
辅助回调 | [`YR_BuildingPolicyV1.surplus`](../modern/game/extensions/yrpp_building.h#L108) | `int32_t (__cdecl *surplus)(int32_t,int32_t,int32_t)` | —
辅助回调 | [`YR_BuildingPolicyV1.sound`](../modern/game/extensions/yrpp_building.h#L109) | `int32_t (__cdecl *sound)(const YR_FacilityPlanV1*,int32_t,int32_t)` | —
辅助回调 | [`YR_BuildingPolicyV1.voice`](../modern/game/extensions/yrpp_building.h#L110) | `const char* (__cdecl *voice)(int32_t)` | —
辅助回调 | [`YR_BuildingPolicyV1.transfer`](../modern/game/extensions/yrpp_building.h#L111) | `int32_t (__cdecl *transfer)(int32_t,int32_t,int32_t,int32_t,int32_t,YR_TransferV1*)` | —
辅助回调 | [`YR_BuildingPolicyV1.effect`](../modern/game/extensions/yrpp_building.h#L112) | `int32_t (__cdecl *effect)(int32_t)` | —
辅助回调 | [`YR_BuildingPolicyV1.component`](../modern/game/extensions/yrpp_building.h#L113) | `void (__cdecl *component)(const YR_FacilityPlanV1*,int64_t,int32_t,int32_t,double,int64_t,YR_PowerPartV1*)` | —
辅助回调 | [`YR_BuildingPolicyV1.output`](../modern/game/extensions/yrpp_building.h#L114) | `int32_t (__cdecl *output)(int64_t,double,double,double)` | —
辅助回调 | [`YR_BuildingPolicyV1.mobile`](../modern/game/extensions/yrpp_building.h#L115) | `void (__cdecl *mobile)(const YR_FacilityPlanV1*,double,int64_t,YR_PowerPartV1*)` | —
辅助回调 | [`YR_BuildingPolicyV1.discount`](../modern/game/extensions/yrpp_building.h#L116) | `int32_t (__cdecl *discount)(const YR_SidebarConfigV2*,const char*,void*,void (__cdecl *)(void*,const char*,int32_t))` | —
辅助回调 | [`YR_BuildingPolicyV1.copies`](../modern/game/extensions/yrpp_building.h#L117) | `int32_t (__cdecl *copies)(int32_t,int32_t)` | —
辅助回调 | [`YR_BuildingPolicyV1.accepts`](../modern/game/extensions/yrpp_building.h#L118) | `int32_t (__cdecl *accepts)(int32_t,int32_t,int32_t)` | —
辅助回调 | [`YR_BuildingPolicyV1.academy`](../modern/game/extensions/yrpp_building.h#L119) | `int32_t (__cdecl *academy)(int32_t,int32_t,int32_t)` | —
辅助回调 | [`YR_BuildingPolicyV1.face`](../modern/game/extensions/yrpp_building.h#L120) | `int32_t (__cdecl *face)(const YR_BuildingPlanV1*,int32_t,int32_t (__cdecl *)(void))` | —
辅助回调 | [`YR_BuildingPolicyV1.capture_art`](../modern/game/extensions/yrpp_building.h#L121) | `void (__cdecl *capture_art)(const YR_SidebarConfigV2*,const char*,char*,char*,uint32_t)` | —
辅助回调 | [`YR_BuildingPolicyV1.upgrade_art`](../modern/game/extensions/yrpp_building.h#L123) | `uint32_t (__cdecl *upgrade_art)(const YR_BindSourceV1*,const char*,int32_t,uint32_t)` | —
辅助回调 | [`YR_BuildingPolicyV1.requires_link`](../modern/game/extensions/yrpp_building.h#L124) | `int32_t (__cdecl *requires_link)(int32_t warFactory,int32_t vehicleCloning)` | —
辅助回调 | [`YR_BuildingPolicyV1.use_pointer`](../modern/game/extensions/yrpp_building.h#L125) | `int32_t (__cdecl *use_pointer)(int32_t onBattlefield)` | —

## 通用接口

### 生命、伤害与失能 · [common_combat.h](../modern/game/common_combat.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D024](../modern/COMMON-API.md?plain=1#L218) [D027](../modern/COMMON-API.md?plain=1#L240) [D040](../modern/EXTENSION-PORTING.md?plain=1#L26) [D042](../modern/EXTENSION-PORTING.md?plain=1#L223) [D058](../modern/EXTENSION-WORK.md?plain=1#L300)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR::Common::Combat::Health`](../modern/game/common_combat.h#L8) | `int current, maximum` | —
方法 | [`YR::Common::Combat::Health::Ratio`](../modern/game/common_combat.h#L10) | `double Ratio() const` | —
函数 | [`YR::Common::Combat::ReadHealth`](../modern/game/common_combat.h#L13) | `inline Health ReadHealth(const ObjectClass& object)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D007](../modern/COMMON-API-QUICKSTART.md?plain=1#L112)
枚举 | [`YR::Common::Combat::Change`](../modern/game/common_combat.h#L19) | `enum class Change { Set, Repair, Heal, Damage }` | —
结构 | [`YR::Common::Combat::HealthChange`](../modern/game/common_combat.h#L20) | `int before, after; Change reason` | —
方法 | [`YR::Common::Combat::HealthChange::Delta`](../modern/game/common_combat.h#L23) | `long long Delta() const` | —
方法 | [`YR::Common::Combat::HealthChange::Lost`](../modern/game/common_combat.h#L24) | `bool Lost() const` | —
方法 | [`YR::Common::Combat::HealthChange::Fatal`](../modern/game/common_combat.h#L25) | `bool Fatal() const` | —
函数 | [`YR::Common::Combat::SetHealth`](../modern/game/common_combat.h#L28) | `[[nodiscard]] inline CommandResult SetHealth(TechnoRef subject, int value, HealthChange& change)` | [D042](../modern/EXTENSION-PORTING.md?plain=1#L223) [D043](../modern/EXTENSION-PORTING.md?plain=1#L233)
枚举 | [`YR::Common::Combat::Disable`](../modern/game/common_combat.h#L41) | `enum Disable : unsigned { Emp = 1, Driver = 2, Operator = 4, Power = 8, Inactive = 16 }` | —
函数 | [`YR::Common::Combat::DisabledBy`](../modern/game/common_combat.h#L51) | `inline unsigned DisabledBy(const TechnoClass& object)` | —
结构 | [`YR::Common::Combat::Status`](../modern/game/common_combat.h#L55) | `int remainingLevels; float experience; CloakType cloak; unsigned disabledBy` | —
方法 | [`YR::Common::Combat::Status::HiddenOrCloaking`](../modern/game/common_combat.h#L60) | `bool HiddenOrCloaking() const` | —
函数 | [`YR::Common::Combat::ReadStatus`](../modern/game/common_combat.h#L62) | `inline Status ReadStatus(const TechnoClass& object)` | —
结构 | [`YR::Common::Combat::Impact`](../modern/game/common_combat.h#L67) | `ResultType result; HealthChange health` | —
方法 | [`YR::Common::Combat::Impact::DealtDamage`](../modern/game/common_combat.h#L70) | `bool DealtDamage() const` | —
方法 | [`YR::Common::Combat::Impact::Survived`](../modern/game/common_combat.h#L71) | `bool Survived() const` | —

### INI 配置与难度列表 · [common_config.h](../modern/game/common_config.h)

引用本头文件的章节　[D021](../modern/COMMON-API.md?plain=1#L180) [D027](../modern/COMMON-API.md?plain=1#L240) [D032](../modern/COMMON-API.md?plain=1#L323) [D034](../modern/COMMON-API.md?plain=1#L342)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR::Common::Config::Key`](../modern/game/common_config.h#L15) | `CCINIClass const &ini; char const *section; char const *name` | [D021](../modern/COMMON-API.md?plain=1#L180)
方法 | [`YR::Common::Config::Key::Text`](../modern/game/common_config.h#L20) | `char const *Text() const` | —
方法 | [`YR::Common::Config::Key::Boolean`](../modern/game/common_config.h#L25) | `bool Boolean(bool fallback) const` | —
方法 | [`YR::Common::Config::Key::Skip`](../modern/game/common_config.h#L29) | `static char const *Skip(char const *p)` | —
方法 | [`YR::Common::Config::Key::Integer`](../modern/game/common_config.h#L30) | `int Integer(int fallback, int low = INT_MIN, int high = INT_MAX) const` | —
方法 | [`YR::Common::Config::Key::Frames`](../modern/game/common_config.h#L46) | `int Frames(int fallback) const` | —
方法 | [`YR::Common::Config::Key::Ratio`](../modern/game/common_config.h#L47) | `double Ratio(double fallback) const` | —
方法 | [`YR::Common::Config::Key::Distance`](../modern/game/common_config.h#L58) | `int Distance(int fallback) const` | —
方法 | [`YR::Common::Config::Key::Enumeration`](../modern/game/common_config.h#L64) | `template<class Enum> Enum Enumeration(Enum fallback, Enum invalid, Enum (*parse)(char const *)) const` | —
方法 | [`YR::Common::Config::Key::Existing`](../modern/game/common_config.h#L72) | `template<class T> bool Existing(DynamicVectorClass<T *> const &types, T *&out) const` | —
方法 | [`YR::Common::Config::Key::Register`](../modern/game/common_config.h#L81) | `template<class T> T const *Register(T const *fallback) const` | —
方法 | [`YR::Common::Config::Key::Difficulties`](../modern/game/common_config.h#L89) | `bool Difficulties(TypeList<int> &values) const` | —

### 捕获、延后执行与计时 · [common_contract.h](../modern/game/common_contract.h)

引用本头文件的章节　[D007](../modern/COMMON-API-QUICKSTART.md?plain=1#L112) [D017](../modern/COMMON-API.md?plain=1#L105) [D020](../modern/COMMON-API.md?plain=1#L173) [D027](../modern/COMMON-API.md?plain=1#L240) [D032](../modern/COMMON-API.md?plain=1#L323) [D033](../modern/COMMON-API.md?plain=1#L332) [D040](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR::Common::CommandResult`](../modern/game/common_contract.h#L10) | `enum class CommandResult { InvalidReference, WrongPhase, ConditionFailed, Queued, Executed, QueueFull }` | —
函数 | [`YR::Common::Capture`](../modern/game/common_contract.h#L22) | `[[nodiscard]] inline CommandResult Capture(TechnoRef subject, HouseClass& owner, bool announce = true)` | [D017](../modern/COMMON-API.md?plain=1#L105)
结构 | [`YR::Common::FrameDeadline`](../modern/game/common_contract.h#L36) | `YR::Common::FrameDeadline` | [D020](../modern/COMMON-API.md?plain=1#L173)
方法 | [`YR::Common::FrameDeadline::Reset`](../modern/game/common_contract.h#L42) | `void Reset(int frames) noexcept` | —
方法 | [`YR::Common::FrameDeadline::Cancel`](../modern/game/common_contract.h#L49) | `void Cancel() noexcept` | —
方法 | [`YR::Common::FrameDeadline::Cancelled`](../modern/game/common_contract.h#L50) | `bool Cancelled() const noexcept` | —
方法 | [`YR::Common::FrameDeadline::Remaining`](../modern/game/common_contract.h#L51) | `int Remaining() const noexcept` | —
方法 | [`YR::Common::FrameDeadline::Expired`](../modern/game/common_contract.h#L52) | `bool Expired() const noexcept` | —
函数 | [`YR::Common::DeferCapture`](../modern/game/common_contract.h#L66) | `[[nodiscard]] inline CommandResult DeferCapture(TechnoRef subject, const HouseClass& owner, bool announce = true)` | —
结构 | [`YR::Common::NoticeStamp`](../modern/game/common_contract.h#L85) | `std::uint64_t generation; int frame` | —
函数 | [`YR::Common::Stamp`](../modern/game/common_contract.h#L89) | `inline NoticeStamp Stamp(const ScenarioNotice& notice) noexcept` | [D017](../modern/COMMON-API.md?plain=1#L105)
函数 | [`YR::Common::Stamp`](../modern/game/common_contract.h#L92) | `inline NoticeStamp Stamp(const ObjectNotice& notice) noexcept` | [D017](../modern/COMMON-API.md?plain=1#L105)
结构 | [`YR::Common::LocalObjectView`](../modern/game/common_contract.h#L96) | `NoticeStamp stamp; ObjectEvent event; Coord position; TypeKey type; int ownerId` | —
函数 | [`YR::Common::ForLocalDisplay`](../modern/game/common_contract.h#L103) | `[[nodiscard]] inline LocalObjectView ForLocalDisplay(const ObjectNotice& notice) noexcept` | [D007](../modern/COMMON-API-QUICKSTART.md?plain=1#L112) [D017](../modern/COMMON-API.md?plain=1#L105)

### 对象转型 · [common_conversion.h](../modern/game/common_conversion.h)

引用本头文件的章节　[D023](../modern/COMMON-API.md?plain=1#L212) [D027](../modern/COMMON-API.md?plain=1#L240) [D040](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR::Common::Conversion::Change`](../modern/game/common_conversion.h#L14) | `TechnoClass& source; TechnoClass& result; const TechnoTypeClass& previous` | —
方法 | [`YR::Common::Conversion::Change::RetainsIdentity`](../modern/game/common_conversion.h#L18) | `bool RetainsIdentity() const` | —

### 阵营拥有、在场与交付计数 · [common_counts.h](../modern/game/common_counts.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D017](../modern/COMMON-API.md?plain=1#L105) [D027](../modern/COMMON-API.md?plain=1#L240) [D040](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR::Common::TypeKey`](../modern/game/common_counts.h#L13) | `RTTIType category; int id` | [D078](../modern/PHOBOS-EXTENSION.md?plain=1#L275)
方法 | [`YR::Common::TypeKey::UnscoredIndex`](../modern/game/common_counts.h#L16) | `int UnscoredIndex() const` | —
方法 | [`YR::Common::TypeKey::From`](../modern/game/common_counts.h#L26) | `static TypeKey From(const TechnoTypeClass& type)` | [D003](../modern/COMMON-API-QUICKSTART.md?plain=1#L38) [D017](../modern/COMMON-API.md?plain=1#L105)
函数 | [`YR::Common::Owned`](../modern/game/common_counts.h#L34) | `inline int Owned(const HouseClass& owner, TypeKey type)` | [D004](../modern/COMMON-API-QUICKSTART.md?plain=1#L75) [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D017](../modern/COMMON-API.md?plain=1#L105)
函数 | [`YR::Common::Active`](../modern/game/common_counts.h#L47) | `inline int Active(const HouseClass& owner, TypeKey type)` | [D003](../modern/COMMON-API-QUICKSTART.md?plain=1#L38) [D004](../modern/COMMON-API-QUICKSTART.md?plain=1#L75) [D005](../modern/COMMON-API-QUICKSTART.md?plain=1#L88) [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D017](../modern/COMMON-API.md?plain=1#L105)
函数 | [`YR::Common::Produced`](../modern/game/common_counts.h#L59) | `inline int Produced(const HouseClass& owner, TypeKey type)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D017](../modern/COMMON-API.md?plain=1#L105)
函数 | [`YR::Common::CurrentProduct`](../modern/game/common_counts.h#L72) | `inline bool CurrentProduct(const FactoryClass& factory, const TechnoTypeClass& type)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D017](../modern/COMMON-API.md?plain=1#L105)
函数 | [`YR::Common::TriggerCount`](../modern/game/common_counts.h#L78) | `inline int TriggerCount(const HouseClass& owner, const TechnoTypeClass& type)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D017](../modern/COMMON-API.md?plain=1#L105)

### 地格覆盖与进出 · [common_coverage.h](../modern/game/common_coverage.h)

引用本头文件的章节　[D023](../modern/COMMON-API.md?plain=1#L212)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR::Common::Coverage::Crossing`](../modern/game/common_coverage.h#L8) | `enum class Crossing { None, Enter, Leave }` | —
函数 | [`YR::Common::Coverage::Cross`](../modern/game/common_coverage.h#L9) | `constexpr Crossing Cross(bool wasInside, bool inside)` | —
函数 | [`YR::Common::Coverage::Revealed`](../modern/game/common_coverage.h#L12) | `inline bool Revealed(const CellClass& tile)` | —
函数 | [`YR::Common::Coverage::Sensed`](../modern/game/common_coverage.h#L13) | `inline bool Sensed(const CellClass& tile, HousesType house, bool disguise = false)` | —
函数 | [`YR::Common::Coverage::First`](../modern/game/common_coverage.h#L18) | `inline const ObjectClass* First(const CellClass& tile, bool deck = false)` | —
结构 | [`YR::Common::Coverage::Closest`](../modern/game/common_coverage.h#L23) | `ObjectClass* object = nullptr; int leptons = 0` | —
方法 | [`YR::Common::Coverage::Closest::Consider`](../modern/game/common_coverage.h#L26) | `void Consider(ObjectClass& candidate, int distance)` | —

### 投影与本地绘制 · [common_draw.h](../modern/game/common_draw.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D027](../modern/COMMON-API.md?plain=1#L240) [D033](../modern/COMMON-API.md?plain=1#L332) [D040](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
函数 | [`YR::Common::Project`](../modern/game/common_draw.h#L11) | `inline bool Project(Tactical* camera, const Coord& world, Point2D& pixel)` | [D027](../modern/COMMON-API.md?plain=1#L240) [D028](../modern/COMMON-API.md?plain=1#L253)
结构 | [`YR::Common::LocalCanvas`](../modern/game/common_draw.h#L16) | `YR::Common::LocalCanvas` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D027](../modern/COMMON-API.md?plain=1#L240) [D028](../modern/COMMON-API.md?plain=1#L253) [D033](../modern/COMMON-API.md?plain=1#L332)
方法 | [`YR::Common::LocalCanvas::LocalCanvas`](../modern/game/common_draw.h#L21) | `LocalCanvas(Surface* surface, Rect window)` | —
方法 | [`YR::Common::LocalCanvas::Fill`](../modern/game/common_draw.h#L24) | `bool Fill(Rect box, int color) const` | —
方法 | [`YR::Common::LocalCanvas::Text`](../modern/game/common_draw.h#L27) | `bool Text(const wchar_t* label, Point2D at, unsigned color, TextPrintType style) const` | —
方法 | [`YR::Common::LocalCanvas::Image`](../modern/game/common_draw.h#L32) | `bool Image(ConvertClass* palette, const ShapeSet* shape, int frame, Point2D at, ShapeFlags_Type flags = SHAPE_NORMAL, int height = 0) const` | —

### 经济与资金 · [common_economy.h](../modern/game/common_economy.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D025](../modern/COMMON-API.md?plain=1#L224) [D027](../modern/COMMON-API.md?plain=1#L240) [D040](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
函数 | [`YR::Common::Economy::Available`](../modern/game/common_economy.h#L8) | `inline int Available(HouseClass& house)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95)
结构 | [`YR::Common::Economy::Inventory`](../modern/game/common_economy.h#L13) | `int capacity, used` | —
方法 | [`YR::Common::Economy::Inventory::Free`](../modern/game/common_economy.h#L13) | `int Free() const` | —
函数 | [`YR::Common::Economy::Stock`](../modern/game/common_economy.h#L14) | `inline Inventory Stock(const HouseClass& house)` | —
枚举 | [`YR::Common::Economy::Reason`](../modern/game/common_economy.h#L18) | `enum class Reason { Income, Expense, Refund }` | —
结构 | [`YR::Common::Economy::Change`](../modern/game/common_economy.h#L19) | `Reason reason; int actual` | —
函数 | [`YR::Common::Economy::Adjust`](../modern/game/common_economy.h#L21) | `Change Adjust(HouseClass& house, long long delta)` | —
函数 | [`YR::Common::Economy::Refund`](../modern/game/common_economy.h#L22) | `Change Refund(HouseClass& house, int amount)` | —

### 阵营关系与电力 · [common_house.h](../modern/game/common_house.h)

引用本头文件的章节　[D003](../modern/COMMON-API-QUICKSTART.md?plain=1#L38) [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D025](../modern/COMMON-API.md?plain=1#L224) [D027](../modern/COMMON-API.md?plain=1#L240) [D040](../modern/EXTENSION-PORTING.md?plain=1#L26) [D147](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2191)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR::Common::House::Relation`](../modern/game/common_house.h#L15) | `enum class Relation { Unknown, Self, Ally, Neutral, Enemy }` | —
函数 | [`YR::Common::House::Between`](../modern/game/common_house.h#L16) | `inline Relation Between(const HouseClass& observer, const HouseClass* subject)` | [D147](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2191)
函数 | [`YR::Common::House::FriendlyToViewer`](../modern/game/common_house.h#L23) | `inline bool FriendlyToViewer(const HouseClass& subject)` | —
函数 | [`YR::Common::House::Defeated`](../modern/game/common_house.h#L26) | `inline bool Defeated(const HouseClass& house)` | —
函数 | [`YR::Common::House::Owner`](../modern/game/common_house.h#L29) | `inline const HouseClass* Owner(const TechnoClass& object)` | —
结构 | [`YR::Common::House::Grid`](../modern/game/common_house.h#L33) | `int output, drain; bool blackout, drained` | —
方法 | [`YR::Common::House::Grid::Low`](../modern/game/common_house.h#L36) | `bool Low() const` | —
方法 | [`YR::Common::House::Grid::Outage`](../modern/game/common_house.h#L37) | `bool Outage() const` | —
函数 | [`YR::Common::House::Power`](../modern/game/common_house.h#L39) | `inline Grid Power(const HouseClass& house)` | [D003](../modern/COMMON-API-QUICKSTART.md?plain=1#L38) [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95)
函数 | [`YR::Common::House::SwitchedOn`](../modern/game/common_house.h#L44) | `inline bool SwitchedOn(const BuildingClass& site)` | —
函数 | [`YR::Common::House::Index::Upgrade`](../modern/game/common_house.h#L52) | `inline bool Upgrade(const HouseClass& owner, int id)` | —
函数 | [`YR::Common::House::Index::Supplied`](../modern/game/common_house.h#L55) | `inline bool Supplied(const HouseClass& owner, const TechnoTypeClass& unit)` | —
函数 | [`YR::Common::House::Index::Jammed`](../modern/game/common_house.h#L58) | `inline bool Jammed(const TechnoClass& receiver)` | —
结构 | [`YR::Common::House::Index::Factory`](../modern/game/common_house.h#L61) | `const BuildingClass* site; std::uint64_t token` | —
函数 | [`YR::Common::House::Index::NextFactory`](../modern/game/common_house.h#L62) | `inline Factory NextFactory(const HouseClass& owner, RTTIType type, bool naval, std::uint64_t after)` | —

### 阵营同步校验 · [common_house_sync.h](../modern/game/common_house_sync.h)

引用本头文件的章节　[D025](../modern/COMMON-API.md?plain=1#L224) [D033](../modern/COMMON-API.md?plain=1#L332) [D037](../modern/COMMON-API.md?plain=1#L466)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
函数 | [`YR::Common::HouseSync::TechnoWord`](../modern/game/common_house_sync.h#L67) | `inline unsigned TechnoWord(const TechnoClass& object)` | —
函数 | [`YR::Common::HouseSync::AddPower`](../modern/game/common_house_sync.h#L70) | `inline void AddPower(CRCEngine& crc, const HouseClass& house)` | —

### 本地输入 · [common_input.h](../modern/game/common_input.h)

引用本头文件的章节　[D027](../modern/COMMON-API.md?plain=1#L240) [D040](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
函数 | [`YR::Common::InitialKeyPress`](../modern/game/common_input.h#L7) | `constexpr bool InitialKeyPress(std::intptr_t flags) noexcept` | [D027](../modern/COMMON-API.md?plain=1#L240)

### 对象生命周期与事件 · [common_lifetime.h](../modern/game/common_lifetime.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D018](../modern/COMMON-API.md?plain=1#L137) [D019](../modern/COMMON-API.md?plain=1#L153) [D027](../modern/COMMON-API.md?plain=1#L240) [D040](../modern/EXTENSION-PORTING.md?plain=1#L26) [D132](../modern/RENDER-ARCHITECTURE.md?plain=1#L45)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR::Common::ObjectEvent`](../modern/game/common_lifetime.h#L8) | `enum class ObjectEvent { Created, Removed, EnteredWorld, LeftWorld, OwnerChanged }` | —
枚举 | [`YR::Common::OwnerReason`](../modern/game/common_lifetime.h#L9) | `enum class OwnerReason { None, Capture, Control, Release, PermanentControl, Dependent }` | —
枚举 | [`YR::Common::WorldReason`](../modern/game/common_lifetime.h#L10) | `enum class WorldReason { None, Placement, Boarding, Unload, Withdrawal, Removal }` | —
枚举 | [`YR::Common::RemovalReason`](../modern/game/common_lifetime.h#L11) | `enum class RemovalReason { None, FactoryAbandoned, Unspecified, Sold }` | —
结构 | [`YR::Common::ObjectNotice`](../modern/game/common_lifetime.h#L13) | `ObjectEvent event; TechnoRef subject; int frame; TypeKey type; int ownerId; RemovalReason reason; Coord position; WorldReason world = WorldReason::None; int previousOwnerId = -1; OwnerReason ownership = OwnerReason::None` | —
别名 | [`YR::Common::ObjectObserver`](../modern/game/common_lifetime.h#L26) | `using ObjectObserver = void (*)(const ObjectNotice&) noexcept` | —
函数 | [`YR::Common::ObserveSimulationObjects`](../modern/game/common_lifetime.h#L28) | `inline bool ObserveSimulationObjects(unsigned priority, ObjectObserver observer) noexcept` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95)
函数 | [`YR::Common::StopObservingSimulationObjects`](../modern/game/common_lifetime.h#L31) | `inline bool StopObservingSimulationObjects(unsigned priority, ObjectObserver observer) noexcept` | —
函数 | [`YR::Common::ObserveObjects`](../modern/game/common_lifetime.h#L34) | `inline bool ObserveObjects(unsigned priority, ObjectObserver observer) noexcept` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D018](../modern/COMMON-API.md?plain=1#L137)
函数 | [`YR::Common::StopObservingObjects`](../modern/game/common_lifetime.h#L37) | `inline bool StopObservingObjects(unsigned priority, ObjectObserver observer) noexcept` | [D018](../modern/COMMON-API.md?plain=1#L137)

### 对象引用与解析 · [common_object.h](../modern/game/common_object.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D017](../modern/COMMON-API.md?plain=1#L105) [D027](../modern/COMMON-API.md?plain=1#L240) [D031](../modern/COMMON-API.md?plain=1#L307) [D040](../modern/EXTENSION-PORTING.md?plain=1#L26) [D131](../modern/RENDER-ARCHITECTURE.md?plain=1#L39)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR::Common::TechnoRef`](../modern/game/common_object.h#L11) | `std::uint64_t generation{}; int id{}; RTTIType kind = RTTI_NONE; std::uint64_t registration{}` | [D007](../modern/COMMON-API-QUICKSTART.md?plain=1#L112)
枚举 | [`YR::Common::LookupStatus`](../modern/game/common_object.h#L18) | `enum class LookupStatus { Found, WrongPhase, Expired, Invalid, NotRegistered, WrongKind }` | —
结构 | [`YR::Common::TechnoLookup`](../modern/game/common_object.h#L19) | `LookupStatus status; const TechnoClass* object = nullptr` | —
函数 | [`YR::Common::Resolve`](../modern/game/common_object.h#L24) | `inline TechnoLookup Resolve(TechnoRef ref)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D007](../modern/COMMON-API-QUICKSTART.md?plain=1#L112) [D017](../modern/COMMON-API.md?plain=1#L105)
函数 | [`YR::Common::Reference`](../modern/game/common_object.h#L46) | `inline TechnoRef Reference(const TechnoClass& object)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D007](../modern/COMMON-API-QUICKSTART.md?plain=1#L112) [D017](../modern/COMMON-API.md?plain=1#L105) [D078](../modern/PHOBOS-EXTENSION.md?plain=1#L275) [D133](../modern/RENDER-ARCHITECTURE.md?plain=1#L133)

### 目标与命令 · [common_orders.h](../modern/game/common_orders.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D023](../modern/COMMON-API.md?plain=1#L212) [D027](../modern/COMMON-API.md?plain=1#L240) [D037](../modern/COMMON-API.md?plain=1#L466) [D040](../modern/EXTENSION-PORTING.md?plain=1#L26) [D144](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L1802)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR::Common::Orders::State`](../modern/game/common_orders.h#L9) | `MissionType current, queued, suspended` | —
方法 | [`YR::Common::Orders::State::Effective`](../modern/game/common_orders.h#L11) | `MissionType Effective() const` | —
函数 | [`YR::Common::Orders::Read`](../modern/game/common_orders.h#L13) | `inline State Read(const MissionClass& actor)` | —
函数 | [`YR::Common::Orders::Settled`](../modern/game/common_orders.h#L19) | `inline bool Settled(const MissionClass& actor)` | —
函数 | [`YR::Common::Orders::Accepts`](../modern/game/common_orders.h#L22) | `inline bool Accepts(const MissionClass& actor, MissionType request)` | —
函数 | [`YR::Common::Orders::CanOrder`](../modern/game/common_orders.h#L27) | `inline bool CanOrder(const TechnoClass& actor)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95)
枚举 | [`YR::Common::Orders::Slot`](../modern/game/common_orders.h#L31) | `enum class Slot { Target, Destination }` | —
函数 | [`YR::Common::Orders::Assign`](../modern/game/common_orders.h#L32) | `inline CommandResult Assign(TechnoRef ref, TechnoRef target, Slot slot)` | —
函数 | [`YR::Common::Orders::Request`](../modern/game/common_orders.h#L49) | `inline CommandResult Request(TechnoRef ref, MissionType mission, bool start)` | —

### 本地显示与选中对象 · [common_presentation.h](../modern/game/common_presentation.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D027](../modern/COMMON-API.md?plain=1#L240) [D040](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
别名 | [`YR::Common::LocalPresentation`](../modern/game/common_presentation.h#L13) | `using LocalPresentation = Detail::PresentationScope` | —
函数 | [`YR::Common::PrimarySelection`](../modern/game/common_presentation.h#L16) | `inline const ObjectClass* PrimarySelection()` | [D027](../modern/COMMON-API.md?plain=1#L240)
函数 | [`YR::Common::ResolveSelection`](../modern/game/common_presentation.h#L20) | `inline const TechnoClass* ResolveSelection(TechnoRef ref)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D027](../modern/COMMON-API.md?plain=1#L240)
函数 | [`YR::Common::ReplaceTooltip`](../modern/game/common_presentation.h#L25) | `inline bool ReplaceTooltip(ToolTipManager* manager, const ToolTip& tip)` | [D027](../modern/COMMON-API.md?plain=1#L240)
函数 | [`YR::Common::SidebarButton`](../modern/game/common_presentation.h#L31) | `constexpr int SidebarButton(unsigned input, unsigned mask, unsigned first, unsigned count)` | [D027](../modern/COMMON-API.md?plain=1#L240)
函数 | [`YR::Common::RefreshTab`](../modern/game/common_presentation.h#L36) | `inline bool RefreshTab(int tab, int active, int count)` | [D027](../modern/COMMON-API.md?plain=1#L240)
函数 | [`YR::Common::LocalText`](../modern/game/common_presentation.h#L40) | `inline const wchar_t* LocalText(const char* key, const wchar_t* english, const wchar_t* chinese)` | [D027](../modern/COMMON-API.md?plain=1#L240)
函数 | [`YR::Common::PlaySound`](../modern/game/common_presentation.h#L46) | `inline bool PlaySound(int id)` | [D027](../modern/COMMON-API.md?plain=1#L240)
函数 | [`YR::Common::Announce`](../modern/game/common_presentation.h#L51) | `inline void Announce(const char* name)` | [D027](../modern/COMMON-API.md?plain=1#L240)
函数 | [`YR::Common::LocalFrame`](../modern/game/common_presentation.h#L56) | `inline int LocalFrame(const ShapeSet* shape, unsigned tick, int period)` | [D027](../modern/COMMON-API.md?plain=1#L240)

### 生产、前置与工厂 · [common_production.h](../modern/game/common_production.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D026](../modern/COMMON-API.md?plain=1#L229) [D027](../modern/COMMON-API.md?plain=1#L240) [D040](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR::Common::Production::Reason`](../modern/game/common_production.h#L10) | `enum class Reason { Allowed, MissingPrerequisite, NoFactory, Restricted, AtLimit, QueueLimit, BuildingBusy }` | —
函数 | [`YR::Common::Production::Prerequisites`](../modern/game/common_production.h#L11) | `Reason Prerequisites(HouseClass const &, TechnoTypeClass const &)` | —
函数 | [`YR::Common::Production::Build`](../modern/game/common_production.h#L12) | `Reason Build(HouseClass const &, TechnoTypeClass const &, bool includeInProgress)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95)
函数 | [`YR::Common::Production::Limit`](../modern/game/common_production.h#L13) | `Reason Limit(HouseClass &, TechnoTypeClass const &)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95)
枚举 | [`YR::Common::Production::FactoryUse`](../modern/game/common_production.h#L14) | `enum class FactoryUse { Visibility, Sidebar }` | —
结构 | [`YR::Common::Production::Producer`](../modern/game/common_production.h#L15) | `BuildingClass const *Site; Reason Status` | —
函数 | [`YR::Common::Production::FindProducer`](../modern/game/common_production.h#L16) | `Producer FindProducer(HouseClass &, TechnoTypeClass const &, FactoryUse)` | —
函数 | [`YR::Common::Production::CameoPreview`](../modern/game/common_production.h#L17) | `bool CameoPreview(HouseClass&,TechnoTypeClass const&)` | —
函数 | [`YR::Common::Production::Visible`](../modern/game/common_production.h#L18) | `Reason Visible(HouseClass &, TechnoTypeClass const &)` | —
函数 | [`YR::Common::Production::Sidebar`](../modern/game/common_production.h#L19) | `Reason Sidebar(HouseClass &, TechnoTypeClass const &, bool buildingBusy)` | —
枚举 | [`YR::Common::Production::Phase`](../modern/game/common_production.h#L21) | `enum class Phase { Empty, Queued, Running, Suspended, Ready }` | —
枚举 | [`YR::Common::Production::StartResult`](../modern/game/common_production.h#L24) | `enum class StartResult { Rejected, Started, WaitingForFunds, Held }` | —
枚举 | [`YR::Common::Production::Delivery`](../modern/game/common_production.h#L25) | `enum class Delivery { Pending, Mobile, Building, Upgrade, Special }` | —
结构 | [`YR::Common::Production::Cancellation`](../modern/game/common_production.h#L26) | `int Removed; int Refund` | —

### 乘员与对象关系 · [common_relations.h](../modern/game/common_relations.h)

引用本头文件的章节　[D023](../modern/COMMON-API.md?plain=1#L212) [D027](../modern/COMMON-API.md?plain=1#L240) [D040](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
函数 | [`YR::Common::Relations::Occupant`](../modern/game/common_relations.h#L11) | `inline const InfantryClass* Occupant(const BuildingClass& site, int index)` | —

### 规则读取与覆盖 · [common_rule_config.h](../modern/game/common_rule_config.h)

引用本头文件的章节　[D021](../modern/COMMON-API.md?plain=1#L180) [D029](../modern/COMMON-API.md?plain=1#L282) [D032](../modern/COMMON-API.md?plain=1#L323) [D037](../modern/COMMON-API.md?plain=1#L466)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
函数 | [`YR::Common::Config::InitialTeamDelay`](../modern/game/common_rule_config.h#L11) | `inline int InitialTeamDelay(HouseClass const &owner, RulesClass const &rules)` | —
函数 | [`YR::Common::Config::ResetLayeredRules`](../modern/game/common_rule_config.h#L20) | `inline void ResetLayeredRules(RulesClass &rules)` | —
函数 | [`YR::Common::Config::AddSimulationRules`](../modern/game/common_rule_config.h#L36) | `inline void AddSimulationRules(CRCEngine &crc, RulesClass const &rules)` | —

### 对局阶段与订阅 · [common_scenario.h](../modern/game/common_scenario.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D007](../modern/COMMON-API-QUICKSTART.md?plain=1#L112) [D017](../modern/COMMON-API.md?plain=1#L105) [D020](../modern/COMMON-API.md?plain=1#L173) [D027](../modern/COMMON-API.md?plain=1#L240) [D029](../modern/COMMON-API.md?plain=1#L282) [D032](../modern/COMMON-API.md?plain=1#L323) [D033](../modern/COMMON-API.md?plain=1#L332) [D035](../modern/COMMON-API.md?plain=1#L353) [D038](../modern/CPU-PARALLELISM.md?plain=1#L21) [D040](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR::Common::MapNotice`](../modern/game/common_scenario.h#L12) | `int event; int actorId; int superIndex; ScenarioState state` | —
函数 | [`YR::Common::OnSimulationThread`](../modern/game/common_scenario.h#L25) | `inline bool OnSimulationThread() noexcept` | —
函数 | [`YR::Common::DirectWritesAllowed`](../modern/game/common_scenario.h#L26) | `inline bool DirectWritesAllowed() noexcept` | —
函数 | [`YR::Common::Scenario`](../modern/game/common_scenario.h#L28) | `inline ScenarioState Scenario() noexcept` | [D003](../modern/COMMON-API-QUICKSTART.md?plain=1#L38) [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D017](../modern/COMMON-API.md?plain=1#L105)
函数 | [`YR::Common::CommandsAllowed`](../modern/game/common_scenario.h#L34) | `inline bool CommandsAllowed() noexcept` | [D017](../modern/COMMON-API.md?plain=1#L105)
函数 | [`YR::Common::ObserveSimulationMap`](../modern/game/common_scenario.h#L39) | `inline bool ObserveSimulationMap(unsigned priority, Observer<MapNotice> observer) noexcept` | —
函数 | [`YR::Common::StopObservingSimulationMap`](../modern/game/common_scenario.h#L42) | `inline bool StopObservingSimulationMap(unsigned priority, Observer<MapNotice> observer) noexcept` | —
函数 | [`YR::Common::ObserveMap`](../modern/game/common_scenario.h#L45) | `inline bool ObserveMap(unsigned priority, Observer<MapNotice> observer) noexcept` | —
函数 | [`YR::Common::StopObservingMap`](../modern/game/common_scenario.h#L48) | `inline bool StopObservingMap(unsigned priority, Observer<MapNotice> observer) noexcept` | —
函数 | [`YR::Common::ObserveScenario`](../modern/game/common_scenario.h#L52) | `inline bool ObserveScenario(unsigned priority, ScenarioObserver observer) noexcept` | [D017](../modern/COMMON-API.md?plain=1#L105)
函数 | [`YR::Common::StopObservingScenario`](../modern/game/common_scenario.h#L56) | `inline bool StopObservingScenario(unsigned priority, ScenarioObserver observer) noexcept` | [D017](../modern/COMMON-API.md?plain=1#L105)

### 地形、通行与着陆 · [common_space.h](../modern/game/common_space.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D023](../modern/COMMON-API.md?plain=1#L212) [D027](../modern/COMMON-API.md?plain=1#L240) [D040](../modern/EXTENSION-PORTING.md?plain=1#L26) [D144](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L1802) [D145](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2102)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
函数 | [`YR::Common::Space::Lookup`](../modern/game/common_space.h#L11) | `inline const CellClass* Lookup(const MapClass& map, Cell cell)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D145](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2102)
函数 | [`YR::Common::Space::Lookup`](../modern/game/common_space.h#L17) | `inline const CellClass* Lookup(const MapClass& map, Coord point)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D145](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2102)
函数 | [`YR::Common::Space::Passable`](../modern/game/common_space.h#L22) | `inline bool Passable(const CellClass& tile, SpeedType speed, int zone = -1, MZoneType mode = MZONE_NORMAL, int height = -1, bool checkBridge = true)` | [D121](../modern/PHOBOS-FIXES-AUDIT.md?plain=1#L145)
函数 | [`YR::Common::Space::LandingClear`](../modern/game/common_space.h#L29) | `inline bool LandingClear(const CellClass& tile, SpeedType speed, bool deck)` | —
函数 | [`YR::Common::Space::Landing`](../modern/game/common_space.h#L35) | `inline const CellClass* Landing(const MapClass& map, Coord point, SpeedType speed, bool deck)` | —

### 超级武器 · [common_super.h](../modern/game/common_super.h)

引用本头文件的章节　[D026](../modern/COMMON-API.md?plain=1#L229) [D027](../modern/COMMON-API.md?plain=1#L240) [D040](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR::Common::SuperWeapons::Result`](../modern/game/common_super.h#L8) | `enum class Result { Rejected, Selected, Deferred, Activated, Ended }` | —
函数 | [`YR::Common::SuperWeapons::Held`](../modern/game/common_super.h#L9) | `bool Held(SuperClass const &)` | —
函数 | [`YR::Common::SuperWeapons::Available`](../modern/game/common_super.h#L10) | `bool Available(SuperClass const &)` | —
函数 | [`YR::Common::SuperWeapons::Ready`](../modern/game/common_super.h#L11) | `bool Ready(SuperClass const &)` | —
函数 | [`YR::Common::SuperWeapons::Target`](../modern/game/common_super.h#L12) | `bool Target(SuperClass const &, Cell const &, bool ai)` | —

### 同步命令 · [common_sync.h](../modern/game/common_sync.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D022](../modern/COMMON-API.md?plain=1#L186) [D027](../modern/COMMON-API.md?plain=1#L240) [D030](../modern/COMMON-API.md?plain=1#L288) [D036](../modern/COMMON-API.md?plain=1#L397) [D040](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
函数 | [`YR::Common::QueueTogglePower`](../modern/game/common_sync.h#L14) | `[[nodiscard]] inline CommandResult QueueTogglePower(HouseClass* sender, TechnoRef subject)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D022](../modern/COMMON-API.md?plain=1#L186) [D027](../modern/COMMON-API.md?plain=1#L240)

### sync_report · [common_sync_report.h](../modern/game/common_sync_report.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR::Common::SyncReport::Sample`](../modern/game/common_sync_report.h#L9) | `std::uint64_t generation{}, manifest{}, configuration{}; int frame = -1; unsigned modules{}, variables{}, crc{}; int random{}` | —
方法 | [`YR::Common::SyncReport::Sample::Matches`](../modern/game/common_sync_report.h#L15) | `bool Matches(std::uint64_t current, int tick) const noexcept` | —
方法 | [`YR::Common::SyncReport::Sample::Format`](../modern/game/common_sync_report.h#L18) | `bool Format(char* dest, std::size_t capacity, std::uint64_t current, int tick) const noexcept` | —
变量 | [`YR::Common::SyncReport::latest`](../modern/game/common_sync_report.h#L33) | `inline Sample latest` | —
变量 | [`YR::Common::SyncReport::history`](../modern/game/common_sync_report.h#L34) | `inline Sample history[256]` | —

### 运行阶段、代次与通知 · [access.h](../modern/game/runtime/access.h)

引用本头文件的章节　[D035](../modern/COMMON-API.md?plain=1#L353)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR::Common::Phase`](../modern/game/runtime/access.h#L10) | `enum class Phase { Idle, Initializing, Running, Loading, Clearing }` | —
结构 | [`YR::Common::ScenarioState`](../modern/game/runtime/access.h#L11) | `std::uint64_t generation; Phase phase; int mode; int frame` | —
方法 | [`YR::Common::ScenarioState::Accepts`](../modern/game/runtime/access.h#L16) | `bool Accepts(std::uint64_t stamp) const noexcept` | —
枚举 | [`YR::Common::ScenarioEvent`](../modern/game/runtime/access.h#L21) | `enum class ScenarioEvent { Ready, Clearing, Restored, LoadRejected, RestoreFailed }` | —
结构 | [`YR::Common::ScenarioNotice`](../modern/game/runtime/access.h#L22) | `ScenarioEvent event; ScenarioState state` | —
别名 | [`YR::Common::Observer`](../modern/game/runtime/access.h#L29) | `template<class Notice> using Observer = void (*)(const Notice&) noexcept` | —
别名 | [`YR::Common::ScenarioObserver`](../modern/game/runtime/access.h#L30) | `using ScenarioObserver = Observer<ScenarioNotice>` | —

## 章节反查

编号 | 文档 | 章节 | 接口或类型 | 引用的头文件
---|---|---|---|---
[D001](../AGENTS.md?plain=1#L3) | AGENTS.md | x64 扩展 DLL 独立性 | `YR_Extension_Services` | —
[D002](../modern/COMMON-API-QUICKSTART.md?plain=1#L7) | COMMON-API-QUICKSTART.md | 先选开发入口 | `YR_Extension_Services` | [extension.h](../modern/game/extensions/extension.h)
[D003](../modern/COMMON-API-QUICKSTART.md?plain=1#L38) | COMMON-API-QUICKSTART.md | 2. 看懂这个判断 | `YR::Common::Scenario`、`YR::Common::TypeKey::From`、`YR::Common::Active`、`YR::Common::House::Power` | [common_house.h](../modern/game/common_house.h)
[D004](../modern/COMMON-API-QUICKSTART.md?plain=1#L75) | COMMON-API-QUICKSTART.md | 在哪里改，怎样确认改对了 | `YR::Common::Active`、`YR::Common::Owned` | —
[D005](../modern/COMMON-API-QUICKSTART.md?plain=1#L88) | COMMON-API-QUICKSTART.md | 3. 把判断接到自己的功能 | `YR::Common::Active` | —
[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) | COMMON-API-QUICKSTART.md | 常用接口速查 | `YR::Common::Scenario`、`YR::Common::Reference`、`YR::Common::Resolve`、`YR::Common::Owned`、`YR::Common::Active`、`YR::Common::Produced`、`YR::Common::CurrentProduct`、`YR::Common::TriggerCount`、`YR::Common::Combat::ReadHealth`、`YR::Common::Economy::Available`、`YR::Common::House::Power`、`YR::Common::Production::Build`、`YR::Common::Production::Limit`、`YR::Common::Space::Lookup`、`YR::Common::Orders::CanOrder`、`YR::Common::ObserveObjects`、`YR::Common::ObserveSimulationObjects`、`YR::Common::QueueTogglePower`、`YR::Common::LocalCanvas`、`YR::Common::ResolveSelection` | [common_scenario.h](../modern/game/common_scenario.h)、[common_object.h](../modern/game/common_object.h)、[common_counts.h](../modern/game/common_counts.h)、[common_combat.h](../modern/game/common_combat.h)、[common_economy.h](../modern/game/common_economy.h)、[common_house.h](../modern/game/common_house.h)、[common_production.h](../modern/game/common_production.h)、[common_space.h](../modern/game/common_space.h)、[common_orders.h](../modern/game/common_orders.h)、[common_lifetime.h](../modern/game/common_lifetime.h)、[common_sync.h](../modern/game/common_sync.h)、[common_draw.h](../modern/game/common_draw.h)、[common_presentation.h](../modern/game/common_presentation.h)
[D007](../modern/COMMON-API-QUICKSTART.md?plain=1#L112) | COMMON-API-QUICKSTART.md | 4. 跨帧、读档和联机要注意什么 | `YR::Common::TechnoRef`、`YR::Common::Reference`、`YR::Common::Resolve`、`YR::Common::Combat::ReadHealth`、`YR::Common::ForLocalDisplay` | [common_scenario.h](../modern/game/common_scenario.h)、[common_contract.h](../modern/game/common_contract.h)
[D008](../modern/COMMON-API.md?plain=1#L5) | COMMON-API.md | 战场渲染扩展 | `yr.render.device`、`yr.render.pass` | [render_api.h](../modern/game/extensions/render_api.h)
[D009](../modern/COMMON-API.md?plain=1#L13) | COMMON-API.md | 万花镜第四阶段第六轮 | `YR_SuperRulesV1` | [phase3_rules_api.h](../modern/game/extensions/phase3_rules_api.h)
[D010](../modern/COMMON-API.md?plain=1#L17) | COMMON-API.md | 万花镜第四阶段第五轮 | — | [core_policy.h](../modern/game/extensions/core_policy.h)、[unit_policy.h](../modern/game/extensions/unit_policy.h)
[D011](../modern/COMMON-API.md?plain=1#L29) | COMMON-API.md | 万花镜第二十九批本地联调 | `yr.shield.policy`、`phobos.interceptor`、`yr.mission.display`、`YR_CounterSlotsV1`、`yr.counter.policy` | [shield_policy.h](../modern/game/extensions/shield_policy.h)、[interceptor_policy.h](../modern/game/extensions/interceptor_policy.h)、[mission_display.h](../modern/game/extensions/mission_display.h)、[counter_slots.h](../modern/game/extensions/counter_slots.h)、[counter_policy.h](../modern/game/extensions/counter_policy.h)
[D012](../modern/COMMON-API.md?plain=1#L42) | COMMON-API.md | 万花镜第二十八批本地联调 | — | [attach_effect.h](../modern/game/extensions/attach_effect.h)、[directional_armor.h](../modern/game/extensions/directional_armor.h)、[counter_policy.h](../modern/game/extensions/counter_policy.h)、[achievement.h](../modern/game/extensions/achievement.h)、[unit_policy.h](../modern/game/extensions/unit_policy.h)、[observation_policy.h](../modern/game/extensions/observation_policy.h)、[environment_policy.h](../modern/game/extensions/environment_policy.h)
[D013](../modern/COMMON-API.md?plain=1#L53) | COMMON-API.md | 万花镜第二十七批本地联调 | `yr.power.enhancer`、`YR_CounterEventV1` | [power_enhancer.h](../modern/game/extensions/power_enhancer.h)、[environment_policy.h](../modern/game/extensions/environment_policy.h)、[counter_policy.h](../modern/game/extensions/counter_policy.h)、[observation_policy.h](../modern/game/extensions/observation_policy.h)、[unit_policy.h](../modern/game/extensions/unit_policy.h)
[D014](../modern/COMMON-API.md?plain=1#L67) | COMMON-API.md | 万花镜第二十六批本地联调 | — | [counter_policy.h](../modern/game/extensions/counter_policy.h)、[observation_policy.h](../modern/game/extensions/observation_policy.h)、[unit_policy.h](../modern/game/extensions/unit_policy.h)、[control_policy.h](../modern/game/extensions/control_policy.h)、[directional.h](../modern/game/extensions/directional.h)、[achievement.h](../modern/game/extensions/achievement.h)、[loose_assets.h](../modern/game/extensions/loose_assets.h)
[D015](../modern/COMMON-API.md?plain=1#L91) | COMMON-API.md | 扩展读取跳号配置 | `yr.ini.keys`、`YR_IniKeysV1.keys`、`YR_SidebarConfigV2.read`、`YR_EntryExistsV1` | [ini_keys.h](../modern/game/extensions/ini_keys.h)
[D016](../modern/COMMON-API.md?plain=1#L95) | COMMON-API.md | 离线单位、武器和超武配置 | — | [weapon_policy.h](../modern/game/extensions/weapon_policy.h)、[unit_policy.h](../modern/game/extensions/unit_policy.h)、[cargo_display.h](../modern/game/extensions/cargo_display.h)、[experience_growth.h](../modern/game/extensions/experience_growth.h)、[settlement_api.h](../modern/game/extensions/settlement_api.h)、[super_action.h](../modern/game/extensions/super_action.h)
[D017](../modern/COMMON-API.md?plain=1#L105) | COMMON-API.md | 已接入的接口（2026-12-15） | `YR::Common::Scenario`、`YR::Common::ObserveScenario`、`YR::Common::StopObservingScenario`、`YR::Common::Capture`、`YR::Common::CommandsAllowed`、`YR::Common::Stamp`、`YR::Common::ForLocalDisplay`、`YR::Common::Reference`、`YR::Common::Resolve`、`YR::Common::Owned`、`YR::Common::Active`、`YR::Common::Produced`、`YR::Common::CurrentProduct`、`YR::Common::TriggerCount`、`YR::Common::TypeKey::From` | [common_scenario.h](../modern/game/common_scenario.h)、[common_contract.h](../modern/game/common_contract.h)、[common_object.h](../modern/game/common_object.h)、[common_counts.h](../modern/game/common_counts.h)
[D018](../modern/COMMON-API.md?plain=1#L137) | COMMON-API.md | 对象登记和永久移除 | `YR::Common::ObserveObjects`、`YR::Common::StopObservingObjects` | [common_lifetime.h](../modern/game/common_lifetime.h)
[D019](../modern/COMMON-API.md?plain=1#L153) | COMMON-API.md | 归属移交（N12） | — | [common_lifetime.h](../modern/game/common_lifetime.h)
[D020](../modern/COMMON-API.md?plain=1#L173) | COMMON-API.md | 线程、计时和事件 | `YR::Common::FrameDeadline` | [common_scenario.h](../modern/game/common_scenario.h)、[common_contract.h](../modern/game/common_contract.h)
[D021](../modern/COMMON-API.md?plain=1#L180) | COMMON-API.md | 配置和读档 | `YR::Common::Config::Key` | [common_config.h](../modern/game/common_config.h)、[common_rule_config.h](../modern/game/common_rule_config.h)
[D022](../modern/COMMON-API.md?plain=1#L186) | COMMON-API.md | 同步和性能 | `YR::Common::QueueTogglePower` | [common_sync.h](../modern/game/common_sync.h)
[D023](../modern/COMMON-API.md?plain=1#L212) | COMMON-API.md | B5、E1–E4　转换、地图、任务与关系 | — | [common_conversion.h](../modern/game/common_conversion.h)、[common_space.h](../modern/game/common_space.h)、[common_coverage.h](../modern/game/common_coverage.h)、[common_orders.h](../modern/game/common_orders.h)、[common_relations.h](../modern/game/common_relations.h)
[D024](../modern/COMMON-API.md?plain=1#L218) | COMMON-API.md | D1–D5　单位状态与结算 | — | [common_combat.h](../modern/game/common_combat.h)
[D025](../modern/COMMON-API.md?plain=1#L224) | COMMON-API.md | F2–F5、J3　阵营、经济和同步 | — | [common_house.h](../modern/game/common_house.h)、[common_economy.h](../modern/game/common_economy.h)、[common_house_sync.h](../modern/game/common_house_sync.h)
[D026](../modern/COMMON-API.md?plain=1#L229) | COMMON-API.md | G1–G4、J4　生产、科技与 AI | — | [common_production.h](../modern/game/common_production.h)、[common_super.h](../modern/game/common_super.h)
[D027](../modern/COMMON-API.md?plain=1#L240) | COMMON-API.md | 公共入口速查（L3） | `YR::Common::Project`、`YR::Common::LocalCanvas`、`YR::Common::InitialKeyPress`、`YR::Common::PrimarySelection`、`YR::Common::ResolveSelection`、`YR::Common::SidebarButton`、`YR::Common::ReplaceTooltip`、`YR::Common::RefreshTab`、`YR::Common::QueueTogglePower`、`YR::Common::LocalText`、`YR::Common::PlaySound`、`YR::Common::Announce`、`YR::Common::LocalFrame` | [common_scenario.h](../modern/game/common_scenario.h)、[common_object.h](../modern/game/common_object.h)、[common_lifetime.h](../modern/game/common_lifetime.h)、[common_contract.h](../modern/game/common_contract.h)、[common_config.h](../modern/game/common_config.h)、[common_conversion.h](../modern/game/common_conversion.h)、[common_space.h](../modern/game/common_space.h)、[common_relations.h](../modern/game/common_relations.h)、[common_orders.h](../modern/game/common_orders.h)、[common_combat.h](../modern/game/common_combat.h)、[common_house.h](../modern/game/common_house.h)、[common_counts.h](../modern/game/common_counts.h)、[common_economy.h](../modern/game/common_economy.h)、[common_production.h](../modern/game/common_production.h)、[common_super.h](../modern/game/common_super.h)、[common_draw.h](../modern/game/common_draw.h)、[common_input.h](../modern/game/common_input.h)、[common_presentation.h](../modern/game/common_presentation.h)、[common_sync.h](../modern/game/common_sync.h)
[D028](../modern/COMMON-API.md?plain=1#L253) | COMMON-API.md | 两处接入示例 | `YR::Common::LocalCanvas`、`YR::Common::Project` | —
[D029](../modern/COMMON-API.md?plain=1#L282) | COMMON-API.md | A 组　权限、建造和同步 | — | [common_scenario.h](../modern/game/common_scenario.h)、[common_rule_config.h](../modern/game/common_rule_config.h)
[D030](../modern/COMMON-API.md?plain=1#L288) | COMMON-API.md | B 组　头文件、引擎接入、查询成本与输入 | — | [common_sync.h](../modern/game/common_sync.h)
[D031](../modern/COMMON-API.md?plain=1#L307) | COMMON-API.md | 查询和销毁性能复测（2026-12-16） | — | [common_object.h](../modern/game/common_object.h)
[D032](../modern/COMMON-API.md?plain=1#L323) | COMMON-API.md | 复查后第一批修复（2026-12-16） | — | [common_contract.h](../modern/game/common_contract.h)、[common_scenario.h](../modern/game/common_scenario.h)、[common_config.h](../modern/game/common_config.h)、[common_rule_config.h](../modern/game/common_rule_config.h)
[D033](../modern/COMMON-API.md?plain=1#L332) | COMMON-API.md | 复查后第二批修复（2026-12-16） | `YR::Common::LocalCanvas` | [common_scenario.h](../modern/game/common_scenario.h)、[common_contract.h](../modern/game/common_contract.h)、[common_draw.h](../modern/game/common_draw.h)、[common_house_sync.h](../modern/game/common_house_sync.h)
[D034](../modern/COMMON-API.md?plain=1#L342) | COMMON-API.md | 复查后第三批修复（2026-12-16） | — | [common_config.h](../modern/game/common_config.h)
[D035](../modern/COMMON-API.md?plain=1#L353) | COMMON-API.md | 复查后第四批修复与统一验收（2026-12-16） | — | [common_scenario.h](../modern/game/common_scenario.h)、[access.h](../modern/game/runtime/access.h)
[D036](../modern/COMMON-API.md?plain=1#L397) | COMMON-API.md | A、C 两组初验（2026-12-16） | — | [common_sync.h](../modern/game/common_sync.h)
[D037](../modern/COMMON-API.md?plain=1#L466) | COMMON-API.md | 加载与线程边界复审 | — | [common_orders.h](../modern/game/common_orders.h)、[common_rule_config.h](../modern/game/common_rule_config.h)、[common_house_sync.h](../modern/game/common_house_sync.h)
[D038](../modern/CPU-PARALLELISM.md?plain=1#L21) | CPU-PARALLELISM.md | 2. 当前线程和执行顺序 | — | [common_scenario.h](../modern/game/common_scenario.h)
[D039](../modern/EXTENSION-CONFIG.md?plain=1#L5) | EXTENSION-CONFIG.md | x64 素材扩展 | `yr.resource.files`、`YR_ResourceBatchV1`、`yr.loose.assets` | [resource_files.h](../modern/game/extensions/resource_files.h)
[D040](../modern/EXTENSION-PORTING.md?plain=1#L26) | EXTENSION-PORTING.md | 1.2 按顺序验证候选入口 | — | [common_object.h](../modern/game/common_object.h)、[common_lifetime.h](../modern/game/common_lifetime.h)、[common_conversion.h](../modern/game/common_conversion.h)、[techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)、[common_combat.h](../modern/game/common_combat.h)、[common_orders.h](../modern/game/common_orders.h)、[common_contract.h](../modern/game/common_contract.h)、[common_house.h](../modern/game/common_house.h)、[common_relations.h](../modern/game/common_relations.h)、[common_counts.h](../modern/game/common_counts.h)、[common_space.h](../modern/game/common_space.h)、[common_economy.h](../modern/game/common_economy.h)、[common_production.h](../modern/game/common_production.h)、[common_super.h](../modern/game/common_super.h)、[common_input.h](../modern/game/common_input.h)、[common_presentation.h](../modern/game/common_presentation.h)、[common_draw.h](../modern/game/common_draw.h)、[common_scenario.h](../modern/game/common_scenario.h)、[common_sync.h](../modern/game/common_sync.h)、[simulation_api.h](../modern/game/extensions/simulation_api.h)
[D041](../modern/EXTENSION-PORTING.md?plain=1#L155) | EXTENSION-PORTING.md | 5.1 服务、生命周期与兼容 | `YR_Extension_Services` | [extension.h](../modern/game/extensions/extension.h)
[D042](../modern/EXTENSION-PORTING.md?plain=1#L223) | EXTENSION-PORTING.md | 7.1 两边独立查询应得到的共同结论 | `YR::Common::Combat::SetHealth`、`yr.techno.reader`、`yr.simulation.v1` | [common_combat.h](../modern/game/common_combat.h)、[techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)、[simulation_api.h](../modern/game/extensions/simulation_api.h)
[D043](../modern/EXTENSION-PORTING.md?plain=1#L233) | EXTENSION-PORTING.md | 7.2 两边会怎样分工 | `YR::Common::Combat::SetHealth` | —
[D044](../modern/EXTENSION-WORK.md?plain=1#L5) | EXTENSION-WORK.md | 纵向协议树 | `yr.counter.policy`、`YR_ProtocolTreeV1` | —
[D045](../modern/EXTENSION-WORK.md?plain=1#L25) | EXTENSION-WORK.md | 纯显示扩展的战场渲染阶段 | `yr.render.device`、`yr.render.pass` | —
[D046](../modern/EXTENSION-WORK.md?plain=1#L52) | EXTENSION-WORK.md | 万花镜与 Phobos 离线联动 | `yr.achievement.record`、`YR_AchievementBattleV1`、`Phobos.Tooltips`、`phobos.attach_effect`、`YR_AttachDeathRuleV1`、`yr.experience.display` | —
[D047](../modern/EXTENSION-WORK.md?plain=1#L69) | EXTENSION-WORK.md | N001 与万花镜共用 AE | `YR_Extension_Services`、`phobos.attach_effect`、`yr.ae.observation`、`yr.observation.policy`、`YR_AttachUnifiedRuleV1` | —
[D048](../modern/EXTENSION-WORK.md?plain=1#L107) | EXTENSION-WORK.md | 万花镜合并记录 | `yr.counter.replay`、`yr.counter.choice.route`、`yr.rules.sync` | —
[D049](../modern/EXTENSION-WORK.md?plain=1#L117) | EXTENSION-WORK.md | 当前分工 | `yr.techno.reader`、`Phobos.ExtendedBuildingPlacing`、`YR_CounterEventV1`、`YR_CounterPolicyV1`、`yr.shield.policy`、`yr.health_bar`、`yr.loose.assets`、`yr.unit.policy`、`phobos.interceptor`、`YR_CounterSlotsV1`、`yr.mission.display`、`phobos.attach_effect`、`yr.directional.armor`、`YR_DirectionalFactorV1`、`yr.power.enhancer`、`yr.environment.effects`、`yr.observation.policy`、`yr.counter.policy`、`yr.control.policy`、`yr.aircraft.heading`、`yr.achievement.record`、`yr.cargo.display`、`yr.weapon.policy`、`Phobos.HUD`、`yr.super.action`、`yr.experience.growth`、`yr.ini.keys` | [techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)、[placing_candidates.h](../modern/game/extensions/placing_candidates.h)、[settlement_api.h](../modern/game/extensions/settlement_api.h)
[D050](../modern/EXTENSION-WORK.md?plain=1#L167) | EXTENSION-WORK.md | 第四阶段第七轮的接口归属 | `yr.unit.policy`、`Phobos.TeamOrders`、`yr.super.rules`、`yr.brief.variables` | —
[D051](../modern/EXTENSION-WORK.md?plain=1#L180) | EXTENSION-WORK.md | 第四阶段第六轮的接口归属 | `yr.super.rules`、`YR_SuperRulesV1.limbo_kill`、`yr.brief.variables` | —
[D052](../modern/EXTENSION-WORK.md?plain=1#L187) | EXTENSION-WORK.md | 第四阶段第五轮的接口归属 | `YR_CoreOptionsPolicyV1.options_plan`、`YR_CorePlacementPolicyV1.placement_plan`、`YR_UnitSpawnDisplayV1`、`YR_BriefVariablesV1.read`、`YR_ArchiveFilesV1` | —
[D053](../modern/EXTENSION-WORK.md?plain=1#L195) | EXTENSION-WORK.md | 第四阶段第四轮的接口归属 | `yr.brief.variables`、`YR_BriefVariablesV1.read`、`YR_ArchiveFilesV1.size`、`YR_CoreSourcePolicyV1.source_plan`、`YR_CounterResolveV1.resolve`、`YR_CounterPipsV1` | —
[D054](../modern/EXTENSION-WORK.md?plain=1#L205) | EXTENSION-WORK.md | 第四阶段第三轮的接口归属 | `YR_CoreTimedPolicyV1.timed_plan`、`YR_UpgradeHubV1.layout`、`YR_CounterReadV1.bars`、`YR_EnvironmentReliefV1.plan_relief` | —
[D055](../modern/EXTENSION-WORK.md?plain=1#L217) | EXTENSION-WORK.md | 第四阶段第二轮的接口归属 | `yr.construction.upgrades`、`YR_UpgradePolicyV1.read`、`YR_ArchiveMountV1.mount_zip`、`YR_CounterMiningV1.supply_rule`、`YR_BaseSiegeRulesV1`、`YR_EnvironmentLightingV1.attach`、`YR_EnvironmentLightingV1.begin_light`、`YR_EnvironmentLightingV1.end_light` | —
[D056](../modern/EXTENSION-WORK.md?plain=1#L280) | EXTENSION-WORK.md | 配置期的稀疏 INI 键名 | `yr.ini.keys`、`YR_IniKeysV1.keys` | [ini_keys.h](../modern/game/extensions/ini_keys.h)、[production_dispatch.h](../modern/game/extensions/production_dispatch.h)
[D057](../modern/EXTENSION-WORK.md?plain=1#L286) | EXTENSION-WORK.md | 载员逃生与击杀经验 | `YR_ServicesV1.publish`、`yr.settlement`、`YR_SettlementEventsV1`、`YR_SettlementEventsV1.try_escape`、`YR_EscapeInputV1`、`YR_SettlementEventsV1.price_experience`、`YR_ExperienceInputV1` | —
[D058](../modern/EXTENSION-WORK.md?plain=1#L300) | EXTENSION-WORK.md | 查重索引 | `yr.production.queue`、`yr.production.dispatch`、`yr.display.factory_bars`、`yr.production.progress`、`yr.construction.providers`、`yr.construction.extra_providers`、`yr.construction.range`、`yr.construction.site`、`yr.construction.core`、`Phobos.AirportExit`、`Phobos.TeamLoad`、`Kaleidoscope.CarryallBoarding`、`Phobos.HUD`、`Kaleidoscope.HUD`、`yr.techno.reader`、`yr.simulation.v1` | [common_combat.h](../modern/game/common_combat.h)、[techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)、[queue_policy.h](../modern/game/extensions/queue_policy.h)、[production_dispatch.h](../modern/game/extensions/production_dispatch.h)、[factory_bars.h](../modern/game/extensions/factory_bars.h)、[placing_api.h](../modern/game/extensions/placing_api.h)、[airport_exit.h](../modern/game/extensions/airport_exit.h)、[team_load_api.h](../modern/game/extensions/team_load_api.h)、[companion_ui.h](../modern/game/extensions/companion_ui.h)、[simulation_api.h](../modern/game/extensions/simulation_api.h)
[D059](../modern/EXTENSION-WORK.md?plain=1#L318) | EXTENSION-WORK.md | 独立产线退单与建筑数量前提 | `YR_DispatchV1.recover`、`YR_ProductionGateV1.allows`、`YR_BuildingCountV1`、`YR_SidebarConfigV2` | [production_dispatch.h](../modern/game/extensions/production_dispatch.h)、[production_gate.h](../modern/game/extensions/production_gate.h)、[extension.h](../modern/game/extensions/extension.h)
[D060](../modern/EXTENSION-WORK.md?plain=1#L325) | EXTENSION-WORK.md | 万花镜十二项复查 | `yr.scenario.display`、`yr.tactical.zoom`、`yr.camera.action`、`yr.camera.fixed`、`yr.ime_follow`、`Phobos.Tooltips`、`yr.brief`、`yr.loadscreen`、`yr.health_bar`、`yr.cinema`、`yr.text_action`、`yr.sidebar.yard_skin`、`Kaleidoscope.HUD`、`Phobos.SWSidebar`、`yr.construction.core`、`yr.construction.site`、`Phobos.ExtendedBuildingPlacing`、`yr.engineer.rules`、`yr.reactor.power`、`yr.production.cash` | —
[D061](../modern/EXTENSION-WORK.md?plain=1#L344) | EXTENSION-WORK.md | 万花镜第十九批 | `yr.scenario.display`、`YR_ExtensionHostV1.log`、`yr.health_bar`、`yr.brief`、`Kaleidoscope.HUD`、`YR_SidebarConfigV2`、`yr.sidebar.yard_skin`、`Phobos.SWSidebar`、`yr.construction.core`、`yr.construction.site`、`yr.production.dispatch`、`yr.engineer.rules`、`yr.reactor.power` | —
[D062](../modern/EXTENSION-WORK.md?plain=1#L359) | EXTENSION-WORK.md | 万花镜第二十批 | `yr.scenario.display`、`YR_SidebarConfigV2`、`yr.ime_follow`、`Kaleidoscope.HUD`、`yr.brief`、`yr.sidebar.yard_skin`、`yr.production.dispatch`、`yr.construction.core`、`yr.production.progress`、`yr.display.factory_bars` | —
[D063](../modern/EXTENSION-WORK.md?plain=1#L378) | EXTENSION-WORK.md | 万花镜第二十一批 | `yr.scenario.display`、`YR_SidebarConfigV2`、`Phobos.TechnoPolicy`、`yr.ime_follow`、`Kaleidoscope.HUD`、`yr.sidebar.yard_skin`、`yr.production.dispatch`、`Phobos.AirportExit` | —
[D064](../modern/EXTENSION-WORK.md?plain=1#L391) | EXTENSION-WORK.md | SDK 独立交付 S18–S20 | `yr.techno.reader`、`yr.events.local` | [techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)、[local_events_api.h](../modern/game/extensions/local_events_api.h)
[D065](../modern/EXTENSION-WORK.md?plain=1#L401) | EXTENSION-WORK.md | 双仓全量审查与 SDK 优先顺序 | `yr.techno.reader`、`yr.ui.controls` | [controls_api.h](../modern/game/extensions/controls_api.h)
[D066](../modern/EXTENSION-WORK.md?plain=1#L407) | EXTENSION-WORK.md | 第 02、03 期 DLL 职责调整 | — | [unit_policy.h](../modern/game/extensions/unit_policy.h)、[counter_slots.h](../modern/game/extensions/counter_slots.h)、[upgrade_policy.h](../modern/game/extensions/upgrade_policy.h)、[core_policy.h](../modern/game/extensions/core_policy.h)、[yrpp_building.h](../modern/game/extensions/yrpp_building.h)、[phase3_rules_api.h](../modern/game/extensions/phase3_rules_api.h)
[D067](../modern/EXTENSION-WORK.md?plain=1#L422) | EXTENSION-WORK.md | 双仓移植第 02 期 | — | [phobos_rule_views.h](../modern/game/extensions/phobos_rule_views.h)
[D068](../modern/EXTENSION-WORK.md?plain=1#L429) | EXTENSION-WORK.md | 双仓移植第 03 期 | — | [phobos_rule_views.h](../modern/game/extensions/phobos_rule_views.h)
[D069](../modern/PHOBOS-EXTENSION.md?plain=1#L43) | PHOBOS-EXTENSION.md | 拦截落点和方向装甲 | `YR_BContactRulesV1` | —
[D070](../modern/PHOBOS-EXTENSION.md?plain=1#L86) | PHOBOS-EXTENSION.md | 新抛射体第七轮 | `YR_SHOT_BURST` | —
[D071](../modern/PHOBOS-EXTENSION.md?plain=1#L103) | PHOBOS-EXTENSION.md | 新抛射体第五轮 | `YR_BBombardRulesV1` | —
[D072](../modern/PHOBOS-EXTENSION.md?plain=1#L111) | PHOBOS-EXTENSION.md | 新抛射体第四轮 | `YR_SHOT_DEFERRED_INITIAL` | —
[D073](../modern/PHOBOS-EXTENSION.md?plain=1#L127) | PHOBOS-EXTENSION.md | 新抛射体第二轮 | `YR_ProjectileActionsV1.shot_metrics`、`YR_SHOT_BURST` | —
[D074](../modern/PHOBOS-EXTENSION.md?plain=1#L135) | PHOBOS-EXTENSION.md | 新抛射体第一轮 | `yr.simulation.actions`、`YR_ProjectileActionsV1` | —
[D075](../modern/PHOBOS-EXTENSION.md?plain=1#L202) | PHOBOS-EXTENSION.md | 第三阶段的公共接口 | — | [scenario_commands_api.h](../modern/game/extensions/scenario_commands_api.h)、[techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)、[phase3_rules_api.h](../modern/game/extensions/phase3_rules_api.h)、[phobos_rule_views.h](../modern/game/extensions/phobos_rule_views.h)
[D076](../modern/PHOBOS-EXTENSION.md?plain=1#L231) | PHOBOS-EXTENSION.md | EXE 同目录自动加载 | `YR_Extension_Query` | —
[D077](../modern/PHOBOS-EXTENSION.md?plain=1#L241) | PHOBOS-EXTENSION.md | 范围和分工 | `YR_Extension_Query` | —
[D078](../modern/PHOBOS-EXTENSION.md?plain=1#L275) | PHOBOS-EXTENSION.md | P04 第一批 · 离线类型规则与短期引用 | `Phobos.TeamChrono`、`yr.techno.reader`、`YR::Common::Reference`、`YR_TECHNO_OK`、`Phobos.TechnoPolicy`、`PH_SELECTED_ART`、`YR::Common::TypeKey` | [techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)
[D079](../modern/PHOBOS-EXTENSION.md?plain=1#L289) | PHOBOS-EXTENSION.md | P04 第二批 · 保存开局规则与同步检查 | `Phobos.TechnoPolicy`、`yr.simulation.v1`、`yr.effect.commands`、`yr.scenario.variables`、`yr.techno.reader` | [simulation_api.h](../modern/game/extensions/simulation_api.h)、[scenario_commands_api.h](../modern/game/extensions/scenario_commands_api.h)、[techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)
[D080](../modern/PHOBOS-EXTENSION.md?plain=1#L311) | PHOBOS-EXTENSION.md | 万花镜双向联动与后续移植 | `Phobos.Tooltips`、`Phobos.CameoOrder`、`Phobos.SelectedDisplay`、`Phobos.SWSidebar`、`Phobos.HUD`、`yr.text_action`、`Kaleidoscope.HUD`、`yr.cinema`、`yr.sidebar.yard_skin` | —
[D081](../modern/PHOBOS-EXTENSION.md?plain=1#L343) | PHOBOS-EXTENSION.md | 2026-12-16 · P02 和仓库拆分 | `Phobos.Tooltips` | —
[D082](../modern/PHOBOS-EXTENSION.md?plain=1#L357) | PHOBOS-EXTENSION.md | P00 与 P01 使用方法 | — | [extension.h](../modern/game/extensions/extension.h)
[D083](../modern/PHOBOS-EXTENSION.md?plain=1#L425) | PHOBOS-EXTENSION.md | P02 侧栏与超武计时器 | `YR_DisplayExtrasV2` | —
[D084](../modern/PHOBOS-EXTENSION.md?plain=1#L486) | PHOBOS-EXTENSION.md | P05 整数变量 | `Phobos.MapVariables`、`Phobos.TechnoPolicy` | [map_variables.h](../modern/game/extensions/map_variables.h)
[D085](../modern/PHOBOS-EXTENSION.md?plain=1#L495) | PHOBOS-EXTENSION.md | P05 通用脚本与地图动作 | `Phobos.TeamOrders`、`Phobos.TeamLoad`、`Phobos.MapActions` | —
[D086](../modern/PHOBOS-EXTENSION.md?plain=1#L507) | PHOBOS-EXTENSION.md | P05 超时空、维修与流程控制 | `Phobos.TeamChrono`、`Phobos.TeamRepair`、`Phobos.TeamFlow` | —
[D087](../modern/PHOBOS-EXTENSION.md?plain=1#L518) | PHOBOS-EXTENSION.md | P05 攻击、移动与目标选择 | `Phobos.TeamCombat` | —
[D088](../modern/PHOBOS-EXTENSION.md?plain=1#L529) | PHOBOS-EXTENSION.md | P05 工程师突袭 | `Phobos.TeamRaid` | —
[D089](../modern/PHOBOS-EXTENSION.md?plain=1#L540) | PHOBOS-EXTENSION.md | P05 AI 触发条件与科技线路 | `Phobos.AIConditions` | —
[D090](../modern/PHOBOS-EXTENSION.md?plain=1#L553) | PHOBOS-EXTENSION.md | P05 所属方与单元格事件 | `Phobos.MapEvents` | —
[D091](../modern/PHOBOS-EXTENSION.md?plain=1#L562) | PHOBOS-EXTENSION.md | P05 地图发射超武 | `Phobos.MapStrike` | —
[D092](../modern/PHOBOS-EXTENSION.md?plain=1#L572) | PHOBOS-EXTENSION.md | P05 所属方动作 | `Phobos.HouseActions` | —
[D093](../modern/PHOBOS-EXTENSION.md?plain=1#L579) | PHOBOS-EXTENSION.md | P05 地图存档与任务计时器 | `Phobos.Mission` | —
[D094](../modern/PHOBOS-EXTENSION.md?plain=1#L587) | PHOBOS-EXTENSION.md | P05 死亡掉箱 | `Phobos.DropCrate` | —
[D095](../modern/PHOBOS-EXTENSION.md?plain=1#L595) | PHOBOS-EXTENSION.md | P05 地图横幅 | `Phobos.Banner` | —
[D096](../modern/PHOBOS-EXTENSION.md?plain=1#L602) | PHOBOS-EXTENSION.md | P06 建造限制组 | `Phobos.BuildLimits` | —
[D097](../modern/PHOBOS-EXTENSION.md?plain=1#L612) | PHOBOS-EXTENSION.md | P06 受控基地车部署 | `Phobos.TechnoPolicy` | —
[D098](../modern/PHOBOS-EXTENSION.md?plain=1#L619) | PHOBOS-EXTENSION.md | P06 建筑邻接 | `Phobos.Adjacency`、`yr.construction.providers` | —
[D099](../modern/PHOBOS-EXTENSION.md?plain=1#L629) | PHOBOS-EXTENSION.md | P06 建筑放置自动让路 | `Phobos.ExtendedBuildingPlacing`、`PhobosSiteSelectionV1.select`、`PhobosPlacingV1.schedule`、`PhobosPlacingV1.assign`、`PhobosPlacingAutoV1.decide`、`PhobosPlacingAutoV1` | [placing_candidates.h](../modern/game/extensions/placing_candidates.h)、[placing_api.h](../modern/game/extensions/placing_api.h)
[D100](../modern/PHOBOS-EXTENSION.md?plain=1#L645) | PHOBOS-EXTENSION.md | P06 建筑生产进度 | `yr.display.factory_bars`、`yr.production.progress` | —
[D101](../modern/PHOBOS-EXTENSION.md?plain=1#L655) | PHOBOS-EXTENSION.md | P08 弹头不可击杀 | `Phobos.TechnoPolicy` | —
[D102](../modern/PHOBOS-EXTENSION.md?plain=1#L663) | PHOBOS-EXTENSION.md | P08 攻击移动忽略武器检查 | `Phobos.TechnoPolicy` | —
[D103](../modern/PHOBOS-EXTENSION.md?plain=1#L683) | PHOBOS-EXTENSION.md | P08 混乱目标筛选 | `Phobos.TechnoPolicy` | —
[D104](../modern/PHOBOS-EXTENSION.md?plain=1#L695) | PHOBOS-EXTENSION.md | P08 随机地图箱仅陆地 | `Phobos.TechnoPolicy` | —
[D105](../modern/PHOBOS-EXTENSION.md?plain=1#L705) | PHOBOS-EXTENSION.md | P08 基地回血不散开 | `Phobos.TechnoPolicy` | —
[D106](../modern/PHOBOS-EXTENSION.md?plain=1#L715) | PHOBOS-EXTENSION.md | P08 免费 MCV 与车辆箱上限 | `Phobos.TechnoPolicy`、`PhobosCrateOptionsV1` | —
[D107](../modern/PHOBOS-EXTENSION.md?plain=1#L725) | PHOBOS-EXTENSION.md | P08 连发无延迟 | `Phobos.TechnoPolicy` | —
[D108](../modern/PHOBOS-EXTENSION.md?plain=1#L733) | PHOBOS-EXTENSION.md | P08 计时器暂停 | `Phobos.TechnoPolicy` | —
[D109](../modern/PHOBOS-EXTENSION.md?plain=1#L743) | PHOBOS-EXTENSION.md | P08 建筑路径点 | `Phobos.TechnoPolicy` | —
[D110](../modern/PHOBOS-EXTENSION.md?plain=1#L753) | PHOBOS-EXTENSION.md | P08 单位箱重抽概率 | `Phobos.TechnoPolicy`、`YR_SidebarConfigV2`、`PhobosCrateRerollV1` | —
[D111](../modern/PHOBOS-EXTENSION.md?plain=1#L765) | PHOBOS-EXTENSION.md | P08 邻近墙体伤害 | `Phobos.TechnoPolicy`、`YR_SidebarConfigV2`、`PhobosWallDamageV1` | —
[D112](../modern/PHOBOS-EXTENSION.md?plain=1#L775) | PHOBOS-EXTENSION.md | P08 工程师修复 | `Phobos.TechnoPolicy`、`YR_SidebarConfigV2`、`PhobosEngineerRepairV1` | —
[D113](../modern/PHOBOS-EXTENSION.md?plain=1#L785) | PHOBOS-EXTENSION.md | P08 自伤放行 | `Phobos.TechnoPolicy` | —
[D114](../modern/PHOBOS-EXTENSION.md?plain=1#L795) | PHOBOS-EXTENSION.md | P08 飞机开火保留乘客 | `Phobos.TechnoPolicy` | —
[D115](../modern/PHOBOS-EXTENSION.md?plain=1#L805) | PHOBOS-EXTENSION.md | P08 基地中心忽略类型 | `Phobos.TechnoPolicy` | —
[D116](../modern/PHOBOS-EXTENSION.md?plain=1#L815) | PHOBOS-EXTENSION.md | P08 禁用目标选择提前返回 | `Phobos.TechnoPolicy` | —
[D117](../modern/PHOBOS-EXTENSION.md?plain=1#L887) | PHOBOS-EXTENSION.md | P05 编号清单 | — | [yard_skin.h](../modern/game/extensions/yard_skin.h)
[D118](../modern/PHOBOS-EXTENSION.md?plain=1#L923) | PHOBOS-EXTENSION.md | 载入提示和附加效果的显示 | `YR_AttachTintRuleV1` | —
[D119](../modern/PHOBOS-EXTENSION.md?plain=1#L935) | PHOBOS-EXTENSION.md | 弹头暴击和动态附加效果 | `YR_BCritOperationsV1`、`YR_BOrderedLayersV1`、`YR_AttachExpireWeaponRuleV1`、`YR_AttachCombatRuleV1`、`YR_AttachModifiersRuleV1`、`YR_AttachLifecycleRuleV1`、`YR_AttachAnimationVisibilityRuleV1`、`YR_BLayerArmorV1`、`YR_BLayerIdentityV1`、`YR_BMotionColorV1`、`YR_BeamTrailsV1`、`YR_BSHPViewV1` | —
[D120](../modern/PHOBOS-EXTENSION.md?plain=1#L1020) | PHOBOS-EXTENSION.md | 激光尾迹与直线激光 | `YR_B_MOTION_MISSILE`、`YR_BRenderV1` | —
[D121](../modern/PHOBOS-FIXES-AUDIT.md?plain=1#L145) | PHOBOS-FIXES-AUDIT.md | 原版移动、部署、空军与运输 | `YR::Common::Space::Passable` | —
[D122](../modern/README.md?plain=1#L175) | README.md | Native x64 extension host | `YR_Extension_Query`、`YR_Extension_Bootstrap` | —
[D123](../modern/README.md?plain=1#L205) | README.md | Startup file names and window title | `YR_Extension_Bootstrap`、`YR_Extension_Query`、`YR_Extension_Services`、`YR_BootstrapNamesV1`、`yr.bootstrap.names` | [bootstrap.h](../modern/game/extensions/bootstrap.h)
[D124](../modern/README.md?plain=1#L230) | README.md | Regular services | `YR_Extension_Services`、`YR_Extension_Query` | [extension.h](../modern/game/extensions/extension.h)
[D125](../modern/RENDER-API.md?plain=1#L7) | RENDER-API.md | 接入顺序 | `YR_Extension_Query`、`YR_Extension_Services`、`YR_RenderPassDescV1`、`yr.render.device`、`YR_RenderDeviceV1`、`yr.render.pass`、`YR_RenderPassV1` | —
[D126](../modern/RENDER-API.md?plain=1#L23) | RENDER-API.md | 可选的雪地建筑积雪 | `YR_RenderPassDescV1`、`YR_SeasonalRenderPassV1`、`yr.render.pass`、`YR_RENDER_SEASONAL_ART` | —
[D127](../modern/RENDER-API.md?plain=1#L41) | RENDER-API.md | 天气面板、直射光和可见命中 | `YR_WeatherRenderPassV1`、`YR_RENDER_WEATHER_PANEL`、`YR_WeatherOptionsV1`、`YR_WEATHER_PREVIEW`、`YR_ImpactV1` | —
[D128](../modern/RENDER-API.md?plain=1#L51) | RENDER-API.md | 阶段与线程 | `YR_RENDER_DX11` | —
[D129](../modern/RENDER-API.md?plain=1#L65) | RENDER-API.md | 帧参数和着色器 | `YR_RenderFrameV1`、`YR_RenderParametersV1` | —
[D130](../modern/RENDER-API.md?plain=1#L100) | RENDER-API.md | 显示采样与读写范围（ABI 1，可选） | `YR_RENDER_PIXEL_LOCAL`、`YR_RENDER_REGIONAL`、`YR_RenderMargins` | —
[D131](../modern/RENDER-ARCHITECTURE.md?plain=1#L39) | RENDER-ARCHITECTURE.md | 现状与设计取舍 | — | [common_object.h](../modern/game/common_object.h)
[D132](../modern/RENDER-ARCHITECTURE.md?plain=1#L45) | RENDER-ARCHITECTURE.md | 谁负责写入，旧路径何时退出 | — | [common_lifetime.h](../modern/game/common_lifetime.h)
[D133](../modern/RENDER-ARCHITECTURE.md?plain=1#L133) | RENDER-ARCHITECTURE.md | D　共用可见输入 | `YR::Common::Reference` | —
[D134](../modern/RENDER-ARCHITECTURE.md?plain=1#L1987) | RENDER-ARCHITECTURE.md | R6 与 R7　颜色、设备与扩展 | — | [render_api.h](../modern/game/extensions/render_api.h)
[D135](../modern/SHARED-PORT-REVIEW.md?plain=1#L9) | SHARED-PORT-REVIEW.md | 逐模块判断 | `Phobos.HUD`、`Phobos.BuildLimits`、`Phobos.ExtendedBuildingPlacing`、`yr.effect.commands`、`yr.super.rules`、`Phobos.AirportExit`、`yr.health_bar`、`yr.shield.policy`、`yr.directional.armor`、`Phobos.MapVariables` | —
[D136](../modern/VXL-BAKING.md?plain=1#L26) | VXL-BAKING.md | 2.2 缓存权限 | `YR_Extension_Services` | —
[D137](../modern/YRPP-X64-AUDIT.md?plain=1#L33) | YRPP-X64-AUDIT.md | S16　读取接口和连接 | `yr.techno.reader` | [techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)
[D138](../modern/YRPP-X64-AUDIT.md?plain=1#L42) | YRPP-X64-AUDIT.md | S17　通用本地控件 | — | [controls_api.h](../modern/game/extensions/controls_api.h)
[D139](../modern/YRPP-X64-AUDIT.md?plain=1#L50) | YRPP-X64-AUDIT.md | S18–S20 公共 SDK 独立验收 | `PhobosSelectedV1`、`PhobosSWBarV1` | —
[D140](../modern/YRPP-X64-AUDIT.md?plain=1#L73) | YRPP-X64-AUDIT.md | S16–S17 集中验收 | `YR_Extension_Query`、`YR_Extension_Services` | —
[D141](../modern/YRPP-X64-ECS-HANDOFF.md?plain=1#L35) | YRPP-X64-ECS-HANDOFF.md | 二、现成的东西可以用到哪一步 | `yr.techno.reader`、`yr.ini.keys`、`yr.simulation.v1`、`yr.effect.commands`、`yr.scenario.variables` | —
[D142](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L457) | YRPP-X64-ECS-PLAN.md | 2026-12-30　模拟与渲染对接，第六批为扩展数字和图块 | `YR_BRasterV1` | —
[D143](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L1070) | YRPP-X64-ECS-PLAN.md | 第一百一十九至一百二十批　外部着色的发布与撤销 | — | [render_api.h](../modern/game/extensions/render_api.h)
[D144](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L1802) | YRPP-X64-ECS-PLAN.md | 协作入口 | — | [techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)、[common_space.h](../modern/game/common_space.h)、[common_orders.h](../modern/game/common_orders.h)、[simulation_api.h](../modern/game/extensions/simulation_api.h)
[D145](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2102) | YRPP-X64-ECS-PLAN.md | S1 只读样例 | `yr.techno.reader`、`YR_TECHNO_OK`、`YR::Common::Space::Lookup` | [techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)、[common_space.h](../modern/game/common_space.h)
[D146](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2129) | YRPP-X64-ECS-PLAN.md | S2 建筑让路对照 | — | [placing_candidates.h](../modern/game/extensions/placing_candidates.h)
[D147](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2191) | YRPP-X64-ECS-PLAN.md | S4 和 S5 的关系与类型 | `yr.techno.reader`、`YR::Common::House::Between` | [techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)、[common_house.h](../modern/game/common_house.h)
[D148](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2212) | YRPP-X64-ECS-PLAN.md | S7 和 S8 的命令与恢复 | `yr.simulation.v1` | —
[D149](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2232) | YRPP-X64-ECS-PLAN.md | S6 区域查询及成本 | — | [techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)
[D150](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2278) | YRPP-X64-ECS-PLAN.md | S11 对象和玩家快照 | — | [techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)
[D151](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2311) | YRPP-X64-ECS-PLAN.md | 双仓批量移植第一批 | — | [phobos_rule_views.h](../modern/game/extensions/phobos_rule_views.h)、[unit_policy.h](../modern/game/extensions/unit_policy.h)
[D152](../modern/YRPP-X64-ECS-PLAN.md?plain=1#L2338) | YRPP-X64-ECS-PLAN.md | 5. 下一次开工 | `yr.techno.reader` | —
[D153](../modern/YRPP-X64-EVENTS.md?plain=1#L1) | YRPP-X64-EVENTS.md | B 场景事件子操作 | `yr.b.events`、`YR_BEventsV1`、`YR_BEventV1` | —
[D154](../modern/YRPP-X64-EVENTS.md?plain=1#L5) | YRPP-X64-EVENTS.md | 读取约定 | `YR_B_PASS` | —
[D155](../modern/YRPP-X64-EVENTS.md?plain=1#L12) | YRPP-X64-EVENTS.md | YR_B_BADGE · 本地 · M006 F104 X114 | `YR_BBadgeInputV1`、`YR_B_BADGE_VIEW_FILTERED`、`YR_B_BADGE_USE_PIPS` | —
[D156](../modern/YRPP-X64-EVENTS.md?plain=1#L176) | YRPP-X64-EVENTS.md | YR_B_ART_LOCAL · 本地 · F029 X125 X140 | `YR_B_PALETTE_FILE` | —
[D157](../modern/YRPP-X64-EVENTS.md?plain=1#L213) | YRPP-X64-EVENTS.md | 6.0.26 弹道抽样和采矿时钟 | `YR_B_HAS_RANGED`、`YR_B_AIR_WALK_CLOCK` | —
[D158](../modern/YRPP-X64-GAPS.md?plain=1#L11) | YRPP-X64-GAPS.md | 确定缺少的公共能力 | — | [local_events_api.h](../modern/game/extensions/local_events_api.h)、[production_dispatch.h](../modern/game/extensions/production_dispatch.h)、[extension.h](../modern/game/extensions/extension.h)、[techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)、[phase3_rules_api.h](../modern/game/extensions/phase3_rules_api.h)
[D159](../modern/YRPP-X64-GAPS.md?plain=1#L30) | YRPP-X64-GAPS.md | 本轮边界与复核结果 | `PhobosHudV1` | [companion_ui.h](../modern/game/extensions/companion_ui.h)
[D160](../modern/YRPP-X64-MODULES.md?plain=1#L1) | YRPP-X64-MODULES.md | YRpp-x64 模拟模块与宿主验收 | `YR_ActionsV1.after_logic` | —
[D161](../modern/YRPP-X64-MODULES.md?plain=1#L18) | YRPP-X64-MODULES.md | 生命周期与存档 | `YR_Extension_Services`、`yr.achievement.record` | —
[D162](../modern/YRPP-X64-MODULES.md?plain=1#L75) | YRPP-X64-MODULES.md | 第三阶段共享调用点终审 | `YR_ScenarioRulesDataV1` | —
[D163](../modern/YRPP-X64-MODULES.md?plain=1#L83) | YRPP-X64-MODULES.md | 指定乘员移除 | `YR_ActionsV1.transport`、`YR_CargoSettlementV1` | —
[D164](../modern/YRPP-X64-MODULES.md?plain=1#L145) | YRPP-X64-MODULES.md | 组命令、招募与动画恢复 | `yr.input.group_order`、`YR_GroupOrderV1.enter` | —
[D165](../modern/YRPP-X64-PHASE1.md?plain=1#L40) | YRPP-X64-PHASE1.md | 已有直接反例的公共能力 | — | [techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)、[phase3_rules_api.h](../modern/game/extensions/phase3_rules_api.h)、[local_events_api.h](../modern/game/extensions/local_events_api.h)
[D166](../modern/YRPP-X64-PHASE1.md?plain=1#L56) | YRPP-X64-PHASE1.md | 9 组规则与 2 个服务 | `Kaleidoscope.CarryallBoarding`、`Phobos.TeamLoad`、`yr.brief.variables` | —
[D167](../modern/YRPP-X64-S0.md?plain=1#L7) | YRPP-X64-S0.md | 版本与输入 | `yr.shield.policy`、`phobos.attach_effect` | —
[D168](../modern/YRPP-X64-S0.md?plain=1#L41) | YRPP-X64-S0.md | 建筑让路 | `Phobos.ExtendedBuildingPlacing`、`yr.techno.reader`、`yr.simulation.v1` | [techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)、[simulation_api.h](../modern/game/extensions/simulation_api.h)
[D169](../modern/YRPP-X64-S0.md?plain=1#L48) | YRPP-X64-S0.md | 护盾 | `yr.health_bar` | —
[D170](../modern/YRPP-X64-S0.md?plain=1#L54) | YRPP-X64-S0.md | Phobos 附加效果 | `phobos.attach_effect` | —
[D171](../modern/YRPP-X64-SDK.md?plain=1#L5) | YRPP-X64-SDK.md | 战场渲染 | `yr.render.device`、`yr.render.pass` | —
[D172](../modern/YRPP-X64-SDK.md?plain=1#L21) | YRPP-X64-SDK.md | 弹头暴击与附加效果 | `yr.b.operations`、`YR_BOrderedLayersV1`、`YR_BCritOperationsV1` | —
[D173](../modern/YRPP-X64-SDK.md?plain=1#L27) | YRPP-X64-SDK.md | 通用计数器与原生回放 | `yr.counter.replay`、`yr.counter.policy`、`yr.counter.choice.route` | —
[D174](../modern/YRPP-X64-SDK.md?plain=1#L35) | YRPP-X64-SDK.md | 联机和录像共享规则 | `yr.rules.sync` | —
[D175](../modern/YRPP-X64-SDK.md?plain=1#L65) | YRPP-X64-SDK.md | 离线效果插入 | `phobos.attach_effect`、`YR_AttachDecisionsV1`、`YR_AttachTimingV1` | —
[D176](../modern/YRPP-X64-SDK.md?plain=1#L71) | YRPP-X64-SDK.md | 层提交和目标事实 | `YR_BLayerInfoV1` | —
[D177](../modern/YRPP-X64-SDK.md?plain=1#L77) | YRPP-X64-SDK.md | 离线护盾装甲 | `yr.shield.policy`、`PH_ShieldCarrierV1` | —
[D178](../modern/YRPP-X64-SDK.md?plain=1#L81) | YRPP-X64-SDK.md | 离线护盾破裂提案 | `PH_ShieldBreakPlansV1` | —
[D179](../modern/YRPP-X64-SDK.md?plain=1#L119) | YRPP-X64-SDK.md | 6.0.34 超武候选合法性 | `YR_B_PICK_ELIGIBLE` | —
[D180](../modern/YRPP-X64-SDK.md?plain=1#L127) | YRPP-X64-SDK.md | 6.0.33 默认抛体与地形解析 | `YR_BOperationsV1.asset`、`YR_BindSourceV1.resolve`、`YR_B_LEVEL_GROUND` | —
[D181](../modern/YRPP-X64-SDK.md?plain=1#L137) | YRPP-X64-SDK.md | 6.0.32 模块容量与地图变量 | `yr.scenario.variables`、`YR_ScenarioUpsertV1`、`YR_VARIABLE_MISSING`、`YR_AnimationOriginV1`、`PH_ShieldSignedV1` | —
[D182](../modern/YRPP-X64-SDK.md?plain=1#L145) | YRPP-X64-SDK.md | 6.0.31 回收自射与乘员条件抽样 | `YR_B_GRIND_ROF`、`YR_B_REQUEST_SEAT` | —
[D183](../modern/YRPP-X64-SDK.md?plain=1#L158) | YRPP-X64-SDK.md | 6.0.29 离线 AI 规划服务拆分 | `yr.ai.planning`、`YR_AIPlanningV1`、`YR_AIPlacementV1`、`YR_AIPlansV1`、`YR_TeamPlansV1`、`yr.ai.routes` | —
[D184](../modern/YRPP-X64-SDK.md?plain=1#L164) | YRPP-X64-SDK.md | 6.0.28 列队、雷达与新授予充能 | `yr.aircraft.heading`、`YR_FormationV1`、`YR_B_CAN_READY_NEW` | —
[D185](../modern/YRPP-X64-SDK.md?plain=1#L172) | YRPP-X64-SDK.md | 6.0.27 快速卸矿与集束散布 | `YR_QuickActionsV1` | —
[D186](../modern/YRPP-X64-SDK.md?plain=1#L180) | YRPP-X64-SDK.md | 6.0.26 吊运、死亡策略与弹道抽样 | `yr.world.override`、`yr.unit.override`、`yr.shield.policy`、`PH_ShieldArtV1`、`YR_B_HAS_RANGED` | —
[D187](../modern/YRPP-X64-SDK.md?plain=1#L188) | YRPP-X64-SDK.md | 6.0.25 永久失效与分组阈值 | `yr.simulation.actions`、`YR_CarrierActionsV1`、`YR_ThresholdPolicyV1` | —
[D188](../modern/YRPP-X64-SDK.md?plain=1#L196) | YRPP-X64-SDK.md | 6.0.24 本地血条与对象图层 | `YR_B_BAR_SHOW`、`YR_BarFill`、`YR_BarFillValid`、`YR_B_VISIBLE_ART_LAYERED`、`YR_BLocalShapeV1` | —
[D189](../modern/YRPP-X64-SDK.md?plain=1#L205) | YRPP-X64-SDK.md | 6.0.23 有序效果与目标事实 | `yr.b.operations`、`YR_BOrderedLayersV1`、`YR_BOperationsV1`、`YR_B_INDEX_ADD`、`YR_BTargetDetailsV1`、`YR_B_IRON` | —
[D190](../modern/YRPP-X64-SDK.md?plain=1#L215) | YRPP-X64-SDK.md | 6.0.1 本地进度条 | `yr.display.factory_bars`、`YR_FactoryBarsV1`、`YR_ProgressBarsV1.style`、`YR_ProgressSource` | —
[D191](../modern/YRPP-X64-SDK.md?plain=1#L219) | YRPP-X64-SDK.md | 6.0.2 离线升级队列 | `yr.construction.upgrades`、`YR_UpgradeQueueV1.select_v2` | —
[D192](../modern/YRPP-X64-SDK.md?plain=1#L223) | YRPP-X64-SDK.md | 6.0.3 离线放置候选 | `yr.ai.planning`、`YR_AIPlacementV1.overlap` | —
[D193](../modern/YRPP-X64-SDK.md?plain=1#L227) | YRPP-X64-SDK.md | 6.0.4 放置输出 | `PH_DeployViewV1` | —
[D194](../modern/YRPP-X64-SDK.md?plain=1#L231) | YRPP-X64-SDK.md | 6.0.5 独立世界策略 | `yr.world.override`、`yr.world.rules` | —
[D195](../modern/YRPP-X64-SDK.md?plain=1#L235) | YRPP-X64-SDK.md | 6.0.6 独立单位策略 | `yr.unit.override`、`yr.unit.policy` | —
[D196](../modern/YRPP-X64-SDK.md?plain=1#L239) | YRPP-X64-SDK.md | 入口 | `YR_Extension_Query`、`YR_Extension_Services` | —
[D197](../modern/YRPP-X64-SDK.md?plain=1#L255) | YRPP-X64-SDK.md | 连接和读取 | `YR_LocalNoticeV1`、`YR_TECHNO_OK`、`YR_ServicesV1` | —
[D198](../modern/YRPP-X64-SDK.md?plain=1#L298) | YRPP-X64-SDK.md | 模拟模块与原生操作 | `yr.simulation.modules`、`yr.simulation.world`、`YR_SimModuleV1`、`yr.simulation.sync`、`YR_SyncNoticeV1`、`yr.simulation.dictionary`、`yr.simulation.references`、`yr.simulation.space`、`yr.simulation.actions`、`YR_ActionsV1.parameters`、`YR_ActionsV1.crew`、`yr.country_crew`、`YR_ActionsV1.warp`、`YR_WARP_OUT`、`YR_WARP_DAMAGE_CELLS`、`YR_ActionsV1.build_order`、`yr.b.events`、`yr.b.operations` | —
[D199](../modern/YRPP-X64-SDK.md?plain=1#L337) | YRPP-X64-SDK.md | 按预算取移动单位 | `YR_SpaceV1.mobile` | —
[D200](../modern/YRPP-X64-SDK.md?plain=1#L352) | YRPP-X64-SDK.md | 实际占地与矩形相交 | `YR_SpaceV1.overlaps_rect`、`YR_FootprintRectV1` | —
[D201](../modern/YRPP-X64-SDK.md?plain=1#L356) | YRPP-X64-SDK.md | 客户端策略与兼容边界 | `Kaleidoscope.HUD`、`YR_ClientHudV1`、`Phobos.HUD`、`YR_ClientFactoryV1`、`yr.control.policy`、`YR_ControlOptionsV1`、`yr.engineer.rules`、`YR_EngineerAlertV1`、`yr.environment.effects`、`YR_EnvironmentV1` | —
[D202](../modern/YRPP-X64-SDK.md?plain=1#L372) | YRPP-X64-SDK.md | 会话与路径点 | `yr.simulation.space`、`YR_SpaceV1.waypoint`、`YR_WorldCellV1`、`YR_SIM_DENIED`、`YR_WorldV1`、`YR_BPointV1` | —
[D203](../modern/YRPP-X64-SDK.md?plain=1#L378) | YRPP-X64-SDK.md | 本地展示与模拟决策 | `yr.client.presentation`、`YR_ClientPresentationV1`、`YR_ClientLayoutV1`、`YR_ClientVisualsV1`、`yr.achievement.record`、`YR_AchievementMetricV1` | —
[D204](../modern/YRPP-X64-SDK.md?plain=1#L392) | YRPP-X64-SDK.md | 6.0.8 离线策略补充 | `YR_DispatchQueueV1`、`yr.world.override`、`YR_ObservationStepV1`、`yr.unit.override` | —
[D205](../modern/YRPP-X64-SDK.md?plain=1#L396) | YRPP-X64-SDK.md | 6.0.9 离线效果重试 | `yr.world.override` | —
[D206](../modern/YRPP-X64-SDK.md?plain=1#L404) | YRPP-X64-SDK.md | 6.0.12 离线升级候选 | `YR_UpgradeBatchV1` | —
[D207](../modern/YRPP-X64-SDK.md?plain=1#L412) | YRPP-X64-SDK.md | 6.0.14 载客通知与维修候选 | `YR_CarrierActionsV1.watch_cargo`、`YR_PatientPlansV1.prefer` | —
[D208](../modern/YRPP-X64-SDK.md?plain=1#L418) | YRPP-X64-SDK.md | 6.0.15 队型目录与挂伞弹 | `YR_B_CHUTE_NO_ART` | —
[D209](../modern/YRPP-X64-SDK.md?plain=1#L424) | YRPP-X64-SDK.md | 6.0.16 小队标志 | `YR_UnitPlansV1.bind`、`YR_TransferPlanV1` | —
[D210](../modern/YRPP-X64-SDK.md?plain=1#L435) | YRPP-X64-SDK.md | 第二轮 N001 / N005：附加动画与运行时护盾 | `YR_AttachAnimationRuleV1`、`PH_ShieldRuntimeV1`、`yr.shield.policy` | —
[D211](../modern/YRPP-X64-SDK.md?plain=1#L445) | YRPP-X64-SDK.md | 第二轮 N024：后台建造标识匹配 | `PH_DeployPlacementV1` | —
[D212](../modern/YRPP-X64-SDK.md?plain=1#L455) | YRPP-X64-SDK.md | 第三轮扩展接口 | `yr.b.events`、`RegisterCalculateExtraThreatCallback`、`YR_ExtraThreatBindingV1`、`UnregisterCalculateExtraThreatCallback`、`yr.achievement.record`、`YR_AchievementOutcomeV1`、`Phobos.AIField`、`Phobos.TeamDecisions` | —
[D213](../modern/YRPP-X64-SDK.md?plain=1#L460) | YRPP-X64-SDK.md | 第四轮可选菜单与残骸交付 | `Kaleidoscope.HUD`、`YR_PlatformClientV1`、`Phobos.HUD`、`YR_PlatformHudV1`、`YR_MenuLayoutV1` | —
[D214](../modern/phase6/README.md?plain=1#L107) | README.md | 第二轮移植与兼容范围 | `phobos.bolt_trails`、`yr.b.bounce` | —
[D215](../tools/PORT-INDEX.md?plain=1#L5) | PORT-INDEX.md | 在引擎仓库根目录运行 | `yr.counter.policy` | —
