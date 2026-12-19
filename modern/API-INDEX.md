# 原生 x64 API 暴露索引

65 组服务与 ABI 版本 · 123 个引擎函数和方法 · 187 个服务表成员 · 43 个基础或辅助回调 · 22 个回调类型 · 76 个引用章节

由 [tools/api_index.py](../tools/api_index.py) 生成。请修改声明或功能文档后重新生成。使用 Ctrl+F 搜中文用途、服务 ID、表成员、类型或函数。 [服务目录](#服务目录) · [扩展接口](#扩展接口) · [通用接口](#通用接口) · [章节反查](#章节反查)

- 范围为本仓库的服务发现与发布、扩展公开 C 接口、`YR::Common` 对内接口及关联类型。排除 `Detail`、`Engine`、私有成员、函数体和测试服务。每个重载分别列出。
- 宿主查询说明存在查询代码。实际可用性还取决于提供方、ABI 长度、必需指针和当前模式。可选标注来自声明，不代表其他成员在所有配置下一定存在。声明行链接可查完整约束。
- D 编号链接到对应文档章节。仅按明确的限定名、表名、成员名或服务 ID 关联。引用可能是说明、示例或测试。服务和头文件的引用单列，重载共用同名引用。横线表示未找到明确引用。

## 服务目录

服务 ID 和版本 | 用途 | 宿主动作与源码 | 接口表 | 章节
---|---|---|---|---
`Kaleidoscope.CarryallBoarding ABI 1` | 小队装载与运输机登机 | 宿主查询 [1](../modern/game/extensions/team_load.cpp#L25) | [`YR_CarryallBoardingV1`](../modern/game/extensions/team_load_api.h#L14) | [D034](../modern/EXTENSION-WORK.md?plain=1#L39)
`Kaleidoscope.HUD ABI 1` | HUD 联动 | 宿主查询 [1](../modern/game/extensions/extension_ui.cpp#L51) | [`KaleidoscopeHudV1`](../modern/game/extensions/companion_ui.h#L8) | [D034](../modern/EXTENSION-WORK.md?plain=1#L39) [D038](../modern/PHOBOS-EXTENSION.md?plain=1#L72)
`Phobos.AIConditions ABI 1` | AI 触发条件 | 宿主查询 [1](../modern/game/extensions/ai_conditions.cpp#L40) | [`PhobosAIConditionsV1`](../modern/game/extensions/ai_conditions_api.h#L24) | [D047](../modern/PHOBOS-EXTENSION.md?plain=1#L301)
`Phobos.Adjacency ABI 1` | 建筑邻接 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L61) | [`PhobosAdjacencyV1`](../modern/game/extensions/adjacency_api.h#L11) | [D056](../modern/PHOBOS-EXTENSION.md?plain=1#L380)
`Phobos.AirportExit ABI 1` | 机场出厂 | 宿主查询 [1](../modern/game/extensions/airport_exit.cpp#L23) | [`PhobosAirportExitV1`](../modern/game/extensions/airport_exit.h#L6) | [D034](../modern/EXTENSION-WORK.md?plain=1#L39)
`Phobos.Banner ABI 1` | 地图横幅 | 宿主查询 [1](../modern/game/extensions/banners.cpp#L44) | [`PhobosBannerV1`](../modern/game/extensions/banner_api.h#L32) | [D053](../modern/PHOBOS-EXTENSION.md?plain=1#L356)
`Phobos.BuildLimits ABI 1` | 建造限制 | 宿主查询 [1](../modern/game/extensions/build_limits.cpp#L48) | [`PhobosBuildLimitsV1`](../modern/game/extensions/build_limits_api.h#L28) | [D054](../modern/PHOBOS-EXTENSION.md?plain=1#L363)
`Phobos.CameoOrder ABI 1` | 图标排序 | 宿主查询 [1](../modern/game/extensions/cameo_order.cpp#L36) | [`PhobosCameoOrderV1`](../modern/game/extensions/cameo_order_api.h#L16) | [D038](../modern/PHOBOS-EXTENSION.md?plain=1#L72)
`Phobos.DropCrate ABI 1` | 掉落箱子 | 宿主查询 [1](../modern/game/extensions/drop_crate.cpp#L27) | [`PhobosDropCrateV1`](../modern/game/extensions/drop_crate_api.h#L25) | [D052](../modern/PHOBOS-EXTENSION.md?plain=1#L348)
`Phobos.ExtendedBuildingPlacing ABI 1` | 放置、让路与部署 | 宿主查询 [1](../modern/game/extensions/placing.cpp#L47) [2](../modern/game/extensions/placing.cpp#L316) | [`PhobosPlacingAutoV1`](../modern/game/extensions/placing_api.h#L29) [`PhobosPlacingV1`](../modern/game/extensions/placing_api.h#L11) | [D057](../modern/PHOBOS-EXTENSION.md?plain=1#L390)
`Phobos.HUD ABI 1` | HUD 联动 | 宿主查询 [1](../modern/game/extensions/extension_ui.cpp#L50) | [`PhobosHudV1`](../modern/game/extensions/companion_ui.h#L16) | [D034](../modern/EXTENSION-WORK.md?plain=1#L39) [D038](../modern/PHOBOS-EXTENSION.md?plain=1#L72)
`Phobos.HouseActions ABI 1` | 所属方动作 | 宿主查询 [1](../modern/game/extensions/house_actions.cpp#L20) | [`PhobosHouseActionsV1`](../modern/game/extensions/house_actions_api.h#L20) | [D050](../modern/PHOBOS-EXTENSION.md?plain=1#L333)
`Phobos.MapActions ABI 1` | 地图动作 | 宿主查询 [1](../modern/game/extensions/map_actions.cpp#L32) | [`PhobosMapActionsV1`](../modern/game/extensions/map_actions_api.h#L20) | [D043](../modern/PHOBOS-EXTENSION.md?plain=1#L256)
`Phobos.MapEvents ABI 1` | 地图事件 | 宿主查询 [1](../modern/game/extensions/map_events.cpp#L21) | [`PhobosMapEventsV1`](../modern/game/extensions/map_events_api.h#L27) | [D048](../modern/PHOBOS-EXTENSION.md?plain=1#L314)
`Phobos.MapStrike ABI 1` | 地图发射超武 | 宿主查询 [1](../modern/game/extensions/map_strike.cpp#L28) | [`PhobosMapStrikeV1`](../modern/game/extensions/strike_api.h#L33) | [D049](../modern/PHOBOS-EXTENSION.md?plain=1#L323)
`Phobos.MapVariables ABI 1` | 地图变量 | 宿主查询 [1](../modern/game/extensions/map_rules.cpp#L61) | [`PhobosMapVariablesV1`](../modern/game/extensions/map_variables.h#L20) | [D042](../modern/PHOBOS-EXTENSION.md?plain=1#L247)
`Phobos.Mission ABI 1` | 任务与计时器 | 宿主查询 [1](../modern/game/extensions/mission_actions.cpp#L22) | [`PhobosMissionV1`](../modern/game/extensions/mission_api.h#L21) | [D051](../modern/PHOBOS-EXTENSION.md?plain=1#L340)
`Phobos.SWSidebar ABI 1` | 超武侧栏 | 宿主查询 [1](../modern/game/extensions/sw_sidebar.cpp#L234) [2](../modern/game/extensions/sw_sidebar.cpp#L416) | [`PhobosSWBarV1`](../modern/game/extensions/sw_sidebar_api.h#L22) | [D038](../modern/PHOBOS-EXTENSION.md?plain=1#L72)
`Phobos.SelectedDisplay ABI 1` | 选中栏 | 宿主查询 [1](../modern/game/extensions/selected_display.cpp#L163) [2](../modern/game/extensions/selected_display.cpp#L165) | [`PhobosSelectedV1`](../modern/game/extensions/selected_display_api.h#L42) | [D038](../modern/PHOBOS-EXTENSION.md?plain=1#L72)
`Phobos.TeamChrono ABI 1` | 超时空小队 | 宿主查询 [1](../modern/game/extensions/team_chrono.cpp#L30) | [`PhobosTeamChronoV1`](../modern/game/extensions/team_chrono_api.h#L14) | [D044](../modern/PHOBOS-EXTENSION.md?plain=1#L268)
`Phobos.TeamCombat ABI 1` | 小队战斗 | 宿主查询 [1](../modern/game/extensions/team_combat.cpp#L32) | [`PhobosTeamCombatV1`](../modern/game/extensions/team_combat_api.h#L15) | [D045](../modern/PHOBOS-EXTENSION.md?plain=1#L279)
`Phobos.TeamFlow ABI 1` | 脚本流程 | 宿主查询 [1](../modern/game/extensions/team_flow.cpp#L34) | [`PhobosTeamFlowV1`](../modern/game/extensions/team_flow_api.h#L18) | [D044](../modern/PHOBOS-EXTENSION.md?plain=1#L268)
`Phobos.TeamLoad ABI 1` | 小队装载与运输机登机 | 宿主查询 [1](../modern/game/extensions/team_load.cpp#L19) | [`PhobosTeamLoadV1`](../modern/game/extensions/team_load_api.h#L40) | [D034](../modern/EXTENSION-WORK.md?plain=1#L39) [D043](../modern/PHOBOS-EXTENSION.md?plain=1#L256)
`Phobos.TeamOrders ABI 1` | 小队命令 | 宿主查询 [1](../modern/game/extensions/team_orders.cpp#L23) | [`PhobosTeamOrdersV1`](../modern/game/extensions/team_orders_api.h#L20) | [D043](../modern/PHOBOS-EXTENSION.md?plain=1#L256)
`Phobos.TeamRaid ABI 1` | 工程师突袭 | 宿主查询 [1](../modern/game/extensions/team_raid.cpp#L34) | [`PhobosTeamRaidV1`](../modern/game/extensions/team_raid_api.h#L11) | [D046](../modern/PHOBOS-EXTENSION.md?plain=1#L290)
`Phobos.TeamRepair ABI 1` | 小队维修 | 宿主查询 [1](../modern/game/extensions/team_repair.cpp#L27) | [`PhobosTeamRepairV1`](../modern/game/extensions/team_repair_api.h#L20) | [D044](../modern/PHOBOS-EXTENSION.md?plain=1#L268)
`Phobos.TechnoPolicy ABI 1` | 单位规则、战斗与箱子 | 宿主查询 [1](../modern/game/extensions/techno_policy.cpp#L151) [2](../modern/game/extensions/techno_policy.cpp#L158) [3](../modern/game/extensions/techno_policy.cpp#L163) [4](../modern/game/extensions/techno_policy.cpp#L168) [5](../modern/game/extensions/techno_policy.cpp#L173) [6](../modern/game/extensions/techno_policy.cpp#L178) [7](../modern/game/extensions/techno_policy.cpp#L183) [8](../modern/game/extensions/techno_policy.cpp#L188) [9](../modern/game/extensions/techno_policy.cpp#L193) [10](../modern/game/extensions/techno_policy.cpp#L198) [11](../modern/game/extensions/techno_policy.cpp#L203) | [`PhobosTechnoPolicyV1`](../modern/game/extensions/techno_policy_api.h#L83) | [D036](../modern/PHOBOS-EXTENSION.md?plain=1#L45) [D037](../modern/PHOBOS-EXTENSION.md?plain=1#L54) [D042](../modern/PHOBOS-EXTENSION.md?plain=1#L247) [D055](../modern/PHOBOS-EXTENSION.md?plain=1#L373) [D059](../modern/PHOBOS-EXTENSION.md?plain=1#L412) [D060](../modern/PHOBOS-EXTENSION.md?plain=1#L420) [D061](../modern/PHOBOS-EXTENSION.md?plain=1#L440) [D062](../modern/PHOBOS-EXTENSION.md?plain=1#L452) [D063](../modern/PHOBOS-EXTENSION.md?plain=1#L462) [D064](../modern/PHOBOS-EXTENSION.md?plain=1#L472) [D065](../modern/PHOBOS-EXTENSION.md?plain=1#L482) [D066](../modern/PHOBOS-EXTENSION.md?plain=1#L490) [D067](../modern/PHOBOS-EXTENSION.md?plain=1#L500) [D068](../modern/PHOBOS-EXTENSION.md?plain=1#L510) [D069](../modern/PHOBOS-EXTENSION.md?plain=1#L522) [D070](../modern/PHOBOS-EXTENSION.md?plain=1#L532) [D071](../modern/PHOBOS-EXTENSION.md?plain=1#L542) [D072](../modern/PHOBOS-EXTENSION.md?plain=1#L552) [D073](../modern/PHOBOS-EXTENSION.md?plain=1#L562) [D074](../modern/PHOBOS-EXTENSION.md?plain=1#L572)
`Phobos.Tooltips ABI 1` | 提示文字 | 宿主查询 [1](../modern/game/extensions/tooltip_ui.cpp#L53) [2](../modern/game/extensions/tooltip_ui.cpp#L55) | [`PhobosTooltipV1`](../modern/game/extensions/tooltip_api.h#L18) | [D038](../modern/PHOBOS-EXTENSION.md?plain=1#L72) [D039](../modern/PHOBOS-EXTENSION.md?plain=1#L104)
`yr.brief ABI 1` | 任务简报 | 宿主查询 [1](../src/gscreen.cpp#L152) | [`YR_BriefV1`](../modern/game/extensions/brief.h#L28) | —
`yr.build_speed ABI 1` | 建造速度 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L141) [2](../src/techtype.cpp#L703) | [`YR_BuildSpeedV1`](../modern/game/extensions/build_speed.h#L10) | —
`yr.camera.action ABI 1` | 视角与缩放 | 宿主查询 [1](../modern/game/battlefield_camera.cpp#L477) | [`YR_CameraActionV1`](../modern/game/extensions/tactical_zoom.h#L32) | —
`yr.camera.fixed ABI 1` | 视角与缩放 | 宿主查询 [1](../modern/game/battlefield_camera.cpp#L454) | [`YR_FixedViewV1`](../modern/game/extensions/tactical_zoom.h#L39) | —
`yr.cinema ABI 1` | 过场与字幕 | 宿主查询 [1](../modern/game/battlefield_camera.cpp#L1022) [2](../src/gscreen.cpp#L551) | [`YR_CinemaV1`](../modern/game/extensions/cinema.h#L22) | [D038](../modern/PHOBOS-EXTENSION.md?plain=1#L72)
`yr.construction.ai ABI 1` | 工地、AI 与效果 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L335) | [`YR_SiteAIV1`](../modern/game/extensions/site_policy.h#L24) | —
`yr.construction.core ABI 1` | 建筑核心交付 | 宿主查询 [1](../modern/game/extensions/core_delivery.cpp#L31) | [`YR_CorePolicyV1`](../modern/game/extensions/core_policy.h#L15) | [D034](../modern/EXTENSION-WORK.md?plain=1#L39)
`yr.construction.display ABI 1` | 工地、AI 与效果 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L373) | [`YR_SiteDisplayV1`](../modern/game/extensions/site_policy.h#L17) | —
`yr.construction.effects ABI 1` | 工地、AI 与效果 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L360) | [`YR_SiteEffectsV1`](../modern/game/extensions/site_policy.h#L32) | —
`yr.construction.extra_providers ABI 1` | 额外建造范围来源 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L65) | [`YR_RangeExtrasV1`](../modern/game/extensions/range_extras.h#L8) | [D034](../modern/EXTENSION-WORK.md?plain=1#L39)
`yr.construction.providers ABI 1` | 建造范围与来源资格 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L57) | [`YR_RangeFilterV1`](../modern/game/extensions/range_policy.h#L17) | [D034](../modern/EXTENSION-WORK.md?plain=1#L39) [D056](../modern/PHOBOS-EXTENSION.md?plain=1#L380)
`yr.construction.range ABI 1` | 建造范围与来源资格 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L56) | [`YR_RangePolicyV1`](../modern/game/extensions/range_policy.h#L10) | [D034](../modern/EXTENSION-WORK.md?plain=1#L39)
`yr.construction.site ABI 1` | 工地、AI 与效果 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L58) | [`YR_SitePolicyV1`](../modern/game/extensions/site_policy.h#L6) | [D034](../modern/EXTENSION-WORK.md?plain=1#L39)
`yr.country_crew ABI 1` | 国家乘员 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L135) [2](../src/techno.cpp#L8211) | [`YR_CountryCrewV1`](../modern/game/extensions/country_crew.h#L12) | —
`yr.credits.text ABI 1` | 对局显示、资金文本与选择 | 宿主查询 [1](../src/credits.cpp#L150) | [`YR_CreditTextV1`](../modern/game/extensions/scenario_display.h#L15) | —
`yr.cursor_art ABI 1` | 光标素材 | 宿主查询 [1](../src/mouse.cpp#L277) | [`YR_CursorArtV1`](../modern/game/extensions/cursor_art.h#L11) | —
`yr.display.factory_bars ABI 1` | 工厂进度与样式 | 宿主查询 [1](../modern/game/extensions/factory_overlay.cpp#L26) | [`YR_FactoryBarsV1`](../modern/game/extensions/factory_bars.h#L22) | [D034](../modern/EXTENSION-WORK.md?plain=1#L39) [D058](../modern/PHOBOS-EXTENSION.md?plain=1#L402)
`yr.engineer.rules ABI 1` | 工程师规则 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L138) [2](../src/infantry.cpp#L782) | [`YR_EngineerRulesV1`](../modern/game/extensions/engineer_rules.h#L11) | —
`yr.health_bar ABI 1` | 血条 | 宿主查询 [1](../modern/game/extensions/extension_sidebar.cpp#L188) [2](../src/techno.cpp#L1811) | [`YR_HealthBarV1`](../modern/game/extensions/health_bar.h#L15) | —
`yr.ime_follow ABI 1` | 输入法跟随 | 宿主查询 [1](../src/msglist.cpp#L47) | [`YR_ImeFollowV1`](../modern/game/extensions/ime_follow.h#L18) | —
`yr.loadscreen ABI 1` | 载入画面 | 宿主查询 [1](../src/ldprgmgr.cpp#L696) | [`YR_LoadScreenV1`](../modern/game/extensions/loadscreen.h#L28) | —
`yr.mouse_control ABI 1` | 鼠标控制 | 宿主查询 [1](../modern/game/extensions/mouse_control.h#L33) | [`YR_MouseControlV1`](../modern/game/extensions/mouse_control.h#L11) | —
`yr.production.cash ABI 1` | 生产资金 | 宿主查询 [1](../modern/game/ares_bounty.cpp#L51) [2](../modern/game/ares_bounty.cpp#L59) [3](../modern/game/extensions/rules_session.cpp#L112) [4](../src/factory.cpp#L136) | [`YR_ProductionCashV1`](../modern/game/extensions/production_cash.h#L14) | —
`yr.production.dispatch ABI 1` | 多生产线、等待队列与分派 | 宿主查询 [1](../modern/game/extensions/airport.cpp#L37) [2](../modern/game/extensions/airport.cpp#L79) [3](../modern/game/extensions/airport_exit.cpp#L37) [4](../modern/game/extensions/production_lines.cpp#L118) [5](../modern/game/extensions/rules_session.cpp#L96) | [`YR_DispatchV1`](../modern/game/extensions/production_dispatch.h#L21) | [D034](../modern/EXTENSION-WORK.md?plain=1#L39)
`yr.production.gate ABI 1` | 生产资格 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L132) | [`YR_ProductionGateV1`](../modern/game/extensions/production_gate.h#L13) | —
`yr.production.progress ABI 1` | 工厂进度与样式 | 宿主查询 [1](../modern/game/extensions/factory_overlay.cpp#L33) | [`YR_ProducerProgressV1`](../modern/game/extensions/factory_bars.h#L13) | [D034](../modern/EXTENSION-WORK.md?plain=1#L39) [D058](../modern/PHOBOS-EXTENSION.md?plain=1#L402)
`yr.production.queue ABI 1` | 建筑排队 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L118) | [`YR_QueuePolicyV1`](../modern/game/extensions/queue_policy.h#L6) | [D034](../modern/EXTENSION-WORK.md?plain=1#L39)
`yr.reactor.power ABI 1` | 反应堆电力 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L115) [2](../src/building.cpp#L7081) [3](../src/cargo.cpp#L59) | [`YR_ReactorPowerV1`](../modern/game/extensions/reactor_power.h#L10) | —
`yr.recruit.identity ABI 1` | 招募身份 | 宿主查询 [1](../modern/game/extensions/rules_session.cpp#L121) | [`YR_RecruitIdentityV1`](../modern/game/extensions/recruit_identity.h#L12) | —
`yr.refund ABI 1` | 退款与回收 | 宿主查询 [1](../modern/game/extensions/refund.h#L32) [2](../modern/game/extensions/rules_session.cpp#L109) | [`YR_RefundV1`](../modern/game/extensions/refund.h#L12) | —
`yr.scenario.display ABI 1` | 对局显示、资金文本与选择 | 宿主查询 [1](../modern/game/extensions/extension_sidebar.cpp#L186) [2](../modern/game/extensions/extension_sidebar.cpp#L234) [3](../modern/game/extensions/extension_sidebar.cpp#L240) | [`YR_ScenarioDisplayV1`](../modern/game/extensions/scenario_display.h#L9) | —
`yr.selection.filter ABI 1` | 对局显示、资金文本与选择 | 宿主查询 [1](../modern/game/extensions/extension_sidebar.cpp#L187) [2](../src/object.cpp#L495) | [`YR_SelectionV1`](../modern/game/extensions/scenario_display.h#L21) | —
`yr.sidebar.yard_skin ABI 1` | 建造场皮肤 | 宿主查询 [1](../modern/game/extensions/yard_ui.cpp#L19) | [`YR_YardSkinV1`](../modern/game/extensions/yard_skin.h#L19) | [D038](../modern/PHOBOS-EXTENSION.md?plain=1#L72)
`yr.simulation.v1 ABI 1` | 模拟随机数与延后捕获 | 宿主发布 [1](../src/startup.cpp#L703) | [`YR_SimulationV1`](../modern/game/extensions/simulation_api.h#L21) | [D032](../modern/EXTENSION-PORTING.md?plain=1#L223) [D034](../modern/EXTENSION-WORK.md?plain=1#L39) [D037](../modern/PHOBOS-EXTENSION.md?plain=1#L54)
`yr.tactical.zoom ABI 1` | 视角与缩放 | 宿主查询 [1](../modern/game/battlefield_camera.cpp#L355) [2](../modern/game/battlefield_camera.cpp#L498) | [`YR_TacticalZoomV1`](../modern/game/extensions/tactical_zoom.h#L21) | —
`yr.techno.reader ABI 1` | 对象读取、生命快照 | 宿主发布 [1](../src/startup.cpp#L701) | [`YR_TechnoReaderV1`](../modern/game/extensions/techno_ref_api.h#L34) | [D032](../modern/EXTENSION-PORTING.md?plain=1#L223) [D034](../modern/EXTENSION-WORK.md?plain=1#L39) [D036](../modern/PHOBOS-EXTENSION.md?plain=1#L45)
`yr.text_action ABI 1` | 过场与字幕 | 宿主查询 [1](../src/taction.cpp#L957) | [`YR_TextActionV1`](../modern/game/extensions/cinema.h#L35) | [D038](../modern/PHOBOS-EXTENSION.md?plain=1#L72)

## 扩展接口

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

### 机场出厂 · [airport_exit.h](../modern/game/extensions/airport_exit.h)

引用本头文件的章节　[D034](../modern/EXTENSION-WORK.md?plain=1#L39)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`PhobosAirportExitV1`](../modern/game/extensions/airport_exit.h#L6) | `uint32_t struct_size, semantics` | —
表成员 | [`PhobosAirportExitV1.configure`](../modern/game/extensions/airport_exit.h#L10) | `int32_t (__cdecl *configure)(const YR_SidebarConfigV2*,YR_EntryExistsV1,const char*,int32_t,int32_t* xyz)` | —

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

### 任务简报 · [brief.h](../modern/game/extensions/brief.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_BriefLineV1`](../modern/game/extensions/brief.h#L13) | `const wchar_t* text; const wchar_t* markup` | —
结构 | [`YR_BriefTextV1`](../modern/game/extensions/brief.h#L17) | `uint64_t revision; const YR_BriefLineV1* lines; uint32_t count; int32_t max_line_width` | —
结构 | [`YR_BriefBoxV1`](../modern/game/extensions/brief.h#L23) | `int32_t x, y, width, height; int32_t padding, advance; uint32_t backdrop_percent` | —
结构 | [`YR_BriefV1`](../modern/game/extensions/brief.h#L28) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_BriefV1.text`](../modern/game/extensions/brief.h#L31) | `const YR_BriefTextV1* (__cdecl *text)(void*)` | —
表成员 | [`YR_BriefV1.place`](../modern/game/extensions/brief.h#L33) | `int32_t (__cdecl *place)(void*, int32_t view_width, int32_t view_height, int32_t line_width, int32_t line_height, YR_BriefBoxV1*)` | —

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

### HUD 联动 · [companion_ui.h](../modern/game/extensions/companion_ui.h)

引用本头文件的章节　[D034](../modern/EXTENSION-WORK.md?plain=1#L39)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`KaleidoscopeHudV1`](../modern/game/extensions/companion_ui.h#L8) | `uint32_t struct_size; void* context` | —
表成员 | [`KaleidoscopeHudV1.hidden`](../modern/game/extensions/companion_ui.h#L11) | `int32_t (__cdecl *hidden)(void*)` | —
表成员 | [`KaleidoscopeHudV1.skin`](../modern/game/extensions/companion_ui.h#L12) | `int32_t (__cdecl *skin)(void*, int32_t* side)` | —
表成员 | [`KaleidoscopeHudV1.protocol_status`](../modern/game/extensions/companion_ui.h#L13) | `int32_t (__cdecl *protocol_status)(void*, int32_t* points, int32_t* progress)` | —
表成员 | [`KaleidoscopeHudV1.open_protocol`](../modern/game/extensions/companion_ui.h#L14) | `int32_t (__cdecl *open_protocol)(void*)` | —
结构 | [`PhobosHudV1`](../modern/game/extensions/companion_ui.h#L16) | `uint32_t struct_size; const KaleidoscopeHudV1* companion` | —

### 建筑核心交付 · [core_policy.h](../modern/game/extensions/core_policy.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_CorePlanV1`](../modern/game/extensions/core_policy.h#L8) | `char vehicle[32]; int32_t max_active; int32_t build_frames; int32_t deploy_frames; int32_t land_first` | —
结构 | [`YR_CorePolicyV1`](../modern/game/extensions/core_policy.h#L15) | `uint32_t struct_size` | —
表成员 | [`YR_CorePolicyV1.plan`](../modern/game/extensions/core_policy.h#L17) | `int32_t (__cdecl *plan)(int32_t side,int32_t building,YR_CorePlanV1* result)` | —
表成员 | [`YR_CorePolicyV1.stage`](../modern/game/extensions/core_policy.h#L18) | `int32_t (__cdecl *stage)(int32_t elapsed,int32_t duration)` | —
表成员 | [`YR_CorePolicyV1.due`](../modern/game/extensions/core_policy.h#L19) | `int32_t (__cdecl *due)(int32_t balance,int32_t stage,int32_t next)` | —
表成员 | [`YR_CorePolicyV1.descend`](../modern/game/extensions/core_policy.h#L20) | `int32_t (__cdecl *descend)(int32_t height)` | —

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

### 掉落箱子 · [drop_crate_api.h](../modern/game/extensions/drop_crate_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
回调类型 | [`PH_TryDrop`](../modern/game/extensions/drop_crate_api.h#L22) | `typedef int32_t (__cdecl *PH_TryDrop)(void* context, int32_t dx, int32_t dy, int32_t powerup)` | —
结构 | [`PhobosDropCrateV1`](../modern/game/extensions/drop_crate_api.h#L25) | `uint32_t struct_size, semantics` | —
表成员 | [`PhobosDropCrateV1.parse`](../modern/game/extensions/drop_crate_api.h#L27) | `int32_t (__cdecl *parse)(const char* name)` | —
表成员 | [`PhobosDropCrateV1.override_value`](../modern/game/extensions/drop_crate_api.h#L28) | `int32_t (__cdecl *override_value)(int32_t behavior, int32_t index, int32_t* out)` | —
表成员 | [`PhobosDropCrateV1.place`](../modern/game/extensions/drop_crate_api.h#L30) | `int32_t (__cdecl *place)(void* context, int32_t powerup, PH_TryDrop try_drop)` | —

### 工程师规则 · [engineer_rules.h](../modern/game/extensions/engineer_rules.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_EngineerRulesV1`](../modern/game/extensions/engineer_rules.h#L11) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_EngineerRulesV1.configure_type`](../modern/game/extensions/engineer_rules.h#L15) | `void (__cdecl *configure_type)(void*, const YR_SidebarConfigV2*, const char* type)` | —
表成员 | [`YR_EngineerRulesV1.resolve`](../modern/game/extensions/engineer_rules.h#L18) | `void (__cdecl *resolve)(void*, const char* type, float* threshold, float* damage)` | —

### 扩展加载、侧栏与注册表 · [extension.h](../modern/game/extensions/extension.h)

引用本头文件的章节　[D002](../modern/COMMON-API-QUICKSTART.md?plain=1#L7) [D031](../modern/EXTENSION-PORTING.md?plain=1#L155) [D040](../modern/PHOBOS-EXTENSION.md?plain=1#L118) [D076](../modern/README.md?plain=1#L83)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
常量 | [`YR_EXTENSION_ABI_V1`](../modern/game/extensions/extension.h#L7) | `YR_EXTENSION_ABI_V1 1u` | —
常量 | [`YR_EXTENSION_ABI_V2`](../modern/game/extensions/extension.h#L8) | `YR_EXTENSION_ABI_V2 2u` | —
导出 | [`YR_Extension_Query`](../modern/game/extensions/extension.h#L9) | `YR_EXTENSION_QUERY_EXPORT "YR_Extension_Query"` | [D035](../modern/PHOBOS-EXTENSION.md?plain=1#L11) [D076](../modern/README.md?plain=1#L83)
结构 | [`YR_ExtensionHostV1`](../modern/game/extensions/extension.h#L16) | `uint32_t struct_size; uint32_t abi_version; void* log_context` | —
基础回调 | [`YR_ExtensionHostV1.log`](../modern/game/extensions/extension.h#L20) | `void (__cdecl *log)(void* log_context, const char* message)` | —
结构 | [`YR_ExtensionApiV1`](../modern/game/extensions/extension.h#L23) | `uint32_t struct_size; uint32_t abi_version` | —
基础回调 | [`YR_ExtensionApiV1.start`](../modern/game/extensions/extension.h#L27) | `int32_t (__cdecl *start)(const YR_ExtensionHostV1* host, void** state)` | —
基础回调 | [`YR_ExtensionApiV1.stop`](../modern/game/extensions/extension.h#L28) | `void (__cdecl *stop)(void* state)` | —
基础回调 · 可选 | [`YR_ExtensionApiV1.after_logic`](../modern/game/extensions/extension.h#L30) | `void (__cdecl *after_logic)(void* state, uint32_t frame)` | —
枚举 | [`YR_INI_UI`](../modern/game/extensions/extension.h#L35) | `enum { YR_INI_UI, YR_INI_PLAYER, YR_INI_RULES, YR_INI_MAP, YR_INI_ART = 0x53504152 }` | —
结构 | [`YR_SidebarConfigV2`](../modern/game/extensions/extension.h#L36) | `const char* side; void* context` | [D068](../modern/PHOBOS-EXTENSION.md?plain=1#L510) [D069](../modern/PHOBOS-EXTENSION.md?plain=1#L522) [D070](../modern/PHOBOS-EXTENSION.md?plain=1#L532)
基础回调 | [`YR_SidebarConfigV2.read`](../modern/game/extensions/extension.h#L39) | `int32_t (__cdecl *read)(void*, uint32_t source, const char* section, const char* key, char* buffer, uint32_t capacity)` | —
基础回调 | [`YR_SidebarConfigV2.localize`](../modern/game/extensions/extension.h#L41) | `const wchar_t* (__cdecl *localize)(void*, const char* key)` | —
枚举 | [`YR_UI_CREDITS`](../modern/game/extensions/extension.h#L44) | `enum { YR_UI_CREDITS = 1, YR_UI_POWER = 2, YR_UI_WEEDS = 4 }` | —
结构 | [`YR_SidebarValuesV2`](../modern/game/extensions/extension.h#L45) | `int32_t output, drain, blackout, has_buildings, weeds` | —
枚举 | [`YR_ALIGN_LEFT`](../modern/game/extensions/extension.h#L48) | `enum { YR_ALIGN_LEFT, YR_ALIGN_CENTER, YR_ALIGN_RIGHT }` | —
常量 | [`YR_TOOLTIP_RGB`](../modern/game/extensions/extension.h#L49) | `YR_TOOLTIP_RGB 0xffffffffu` | —
结构 | [`YR_SidebarLabelV2`](../modern/game/extensions/extension.h#L50) | `wchar_t text[96]; int32_t x, y; uint32_t rgb, alignment` | —
结构 | [`YR_SidebarLabelsV2`](../modern/game/extensions/extension.h#L55) | `YR_SidebarLabelV2 power, weeds` | —
结构 | [`YR_ExtensionApiV2`](../modern/game/extensions/extension.h#L59) | `YR_ExtensionApiV1 base` | —
基础回调 · 可选 | [`YR_ExtensionApiV2.configure_sidebar`](../modern/game/extensions/extension.h#L62) | `uint32_t (__cdecl *configure_sidebar)(void*, const YR_SidebarConfigV2*)` | —
基础回调 | [`YR_ExtensionApiV2.credit_step`](../modern/game/extensions/extension.h#L63) | `int32_t (__cdecl *credit_step)(void*, int32_t distance)` | —
基础回调 | [`YR_ExtensionApiV2.sidebar_labels`](../modern/game/extensions/extension.h#L64) | `void (__cdecl *sidebar_labels)(void*, const YR_SidebarValuesV2*, YR_SidebarLabelsV2*)` | —
枚举 | [`YR_UI_HARVEST`](../modern/game/extensions/extension.h#L67) | `enum { YR_UI_HARVEST = 8, YR_UI_PROGRESS = 16 }` | —
结构 | [`YR_TabV2`](../modern/game/extensions/extension.h#L68) | `int32_t frames, stage; int32_t x, y, frame` | —
结构 | [`YR_TimerStyleV2`](../modern/game/extensions/extension.h#L72) | `int32_t priority, percentage` | —
结构 | [`YR_DisplayExtrasV2`](../modern/game/extensions/extension.h#L75) | `YR_DisplayExtrasV2` | [D041](../modern/PHOBOS-EXTENSION.md?plain=1#L186)
基础回调 · 可选 | [`YR_DisplayExtrasV2.counted`](../modern/game/extensions/extension.h#L76) | `int32_t (__cdecl *counted)(void*, const YR_SidebarConfigV2*, const char* type, int32_t default_value)` | —
基础回调 · 可选 | [`YR_DisplayExtrasV2.harvester`](../modern/game/extensions/extension.h#L77) | `void (__cdecl *harvester)(void*, int32_t active, int32_t total, YR_SidebarLabelV2*)` | —
基础回调 · 可选 | [`YR_DisplayExtrasV2.progress`](../modern/game/extensions/extension.h#L78) | `void (__cdecl *progress)(void*, int32_t side, YR_TabV2* four_tabs)` | —
基础回调 · 可选 | [`YR_DisplayExtrasV2.timer_style`](../modern/game/extensions/extension.h#L79) | `void (__cdecl *timer_style)(void*, const YR_SidebarConfigV2*, const char* type, YR_TimerStyleV2*)` | —
基础回调 · 可选 | [`YR_DisplayExtrasV2.timer_text`](../modern/game/extensions/extension.h#L80) | `void (__cdecl *timer_text)(void*, int32_t remaining, int32_t duration, wchar_t* text, uint32_t capacity)` | —
结构 | [`YR_ExtensionApiV2Display`](../modern/game/extensions/extension.h#L82) | `YR_ExtensionApiV2 prefix; YR_DisplayExtrasV2 extras` | —
回调类型 | [`YR_ExtensionQuery`](../modern/game/extensions/extension.h#L89) | `typedef const YR_ExtensionApiV1* (__cdecl *YR_ExtensionQuery)(uint32_t abi_version)` | —
常量 | [`YR_SERVICES_ABI_V1`](../modern/game/extensions/extension.h#L93) | `YR_SERVICES_ABI_V1 1u` | —
导出 | [`YR_Extension_Services`](../modern/game/extensions/extension.h#L94) | `YR_SERVICES_QUERY_EXPORT "YR_Extension_Services"` | [D001](../AGENTS.md?plain=1#L3) [D002](../modern/COMMON-API-QUICKSTART.md?plain=1#L7) [D031](../modern/EXTENSION-PORTING.md?plain=1#L155) [D076](../modern/README.md?plain=1#L83)
结构 | [`YR_ServicesV1`](../modern/game/extensions/extension.h#L96) | `uint32_t struct_size; uint32_t abi_version; void* context` | —
基础回调 | [`YR_ServicesV1.publish`](../modern/game/extensions/extension.h#L102) | `int32_t (__cdecl *publish)(void*, const char* name, uint32_t version, const void* table, uint32_t bytes)` | —
基础回调 | [`YR_ServicesV1.find`](../modern/game/extensions/extension.h#L104) | `const void* (__cdecl *find)(void*, const char* name, uint32_t version, uint32_t minimum_bytes)` | —
结构 | [`YR_ServiceHooksV1`](../modern/game/extensions/extension.h#L107) | `uint32_t struct_size; uint32_t abi_version` | —
基础回调 · 可选 | [`YR_ServiceHooksV1.publish`](../modern/game/extensions/extension.h#L112) | `int32_t (__cdecl *publish)(void* state, const YR_ServicesV1* registry)` | —
基础回调 · 可选 | [`YR_ServiceHooksV1.connect`](../modern/game/extensions/extension.h#L113) | `int32_t (__cdecl *connect)(void* state, const YR_ServicesV1* registry)` | —
基础回调 | [`YR_ServiceHooksV1.disconnect`](../modern/game/extensions/extension.h#L116) | `void (__cdecl *disconnect)(void* state)` | —
回调类型 | [`YR_ExtensionServicesQuery`](../modern/game/extensions/extension.h#L119) | `typedef const YR_ServiceHooksV1* (__cdecl *YR_ExtensionServicesQuery)(uint32_t version)` | —

### 工厂进度与样式 · [factory_bars.h](../modern/game/extensions/factory_bars.h)

引用本头文件的章节　[D034](../modern/EXTENSION-WORK.md?plain=1#L39)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_ProgressInputV1`](../modern/game/extensions/factory_bars.h#L10) | `int32_t independent, order[2], slots[3]` | —
结构 | [`YR_ProducerProgressV1`](../modern/game/extensions/factory_bars.h#L13) | `uint32_t struct_size` | —
表成员 | [`YR_ProducerProgressV1.read`](../modern/game/extensions/factory_bars.h#L16) | `int32_t (__cdecl *read)(const YR_ProgressInputV1*, int32_t* first, int32_t* second)` | —
结构 | [`YR_FactoryStyleV1`](../modern/game/extensions/factory_bars.h#L18) | `int32_t enabled, visibility, x, y, frame; char shape[128]` | —
结构 | [`YR_FactoryBarsV1`](../modern/game/extensions/factory_bars.h#L22) | `uint32_t struct_size` | —
表成员 | [`YR_FactoryBarsV1.configure`](../modern/game/extensions/factory_bars.h#L24) | `void (__cdecl *configure)(const YR_SidebarConfigV2*, YR_FactoryStyleV1*)` | —

### 血条 · [health_bar.h](../modern/game/extensions/health_bar.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_HealthBarStyleV1`](../modern/game/extensions/health_bar.h#L10) | `int32_t length; int32_t rows; char board[128]` | —
结构 | [`YR_HealthBarV1`](../modern/game/extensions/health_bar.h#L15) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_HealthBarV1.configure_type`](../modern/game/extensions/health_bar.h#L18) | `void (__cdecl *configure_type)(void*, const YR_SidebarConfigV2*, const char* type)` | —
表成员 | [`YR_HealthBarV1.style`](../modern/game/extensions/health_bar.h#L20) | `const YR_HealthBarStyleV1* (__cdecl *style)(void*, const char* type)` | —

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

### 载入画面 · [loadscreen.h](../modern/game/extensions/loadscreen.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_LoadScreenInputV1`](../modern/game/extensions/loadscreen.h#L13) | `YR_SidebarConfigV2 config; int32_t side_index` | —
辅助回调 | [`YR_LoadScreenInputV1.key`](../modern/game/extensions/loadscreen.h#L16) | `const char* (__cdecl *key)(void* context, const char* section, int32_t ordinal, const char* name)` | —
结构 | [`YR_LoadLayerV1`](../modern/game/extensions/loadscreen.h#L19) | `char image[128], palette[128]; int32_t dx, dy` | —
结构 | [`YR_LoadArtV1`](../modern/game/extensions/loadscreen.h#L24) | `YR_LoadLayerV1 title, frame, bar` | —
结构 | [`YR_LoadScreenV1`](../modern/game/extensions/loadscreen.h#L28) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_LoadScreenV1.configure`](../modern/game/extensions/loadscreen.h#L33) | `int32_t (__cdecl *configure)(void*, const YR_LoadScreenInputV1*, YR_LoadArtV1*)` | —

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
结构 | [`PH_MapEventOps`](../modern/game/extensions/map_events_api.h#L16) | `void* context` | —
辅助回调 | [`PH_MapEventOps.owns`](../modern/game/extensions/map_events_api.h#L19) | `int32_t (__cdecl *owns)(void*, int32_t house, const char* type)` | —
辅助回调 | [`PH_MapEventOps.matches_house`](../modern/game/extensions/map_events_api.h#L21) | `int32_t (__cdecl *matches_house)(void*, int32_t house)` | —
辅助回调 | [`PH_MapEventOps.matches_type`](../modern/game/extensions/map_events_api.h#L22) | `int32_t (__cdecl *matches_type)(void*, const char* type)` | —
辅助回调 | [`PH_MapEventOps.matches_list`](../modern/game/extensions/map_events_api.h#L24) | `int32_t (__cdecl *matches_list)(void*, int32_t index)` | —
结构 | [`PhobosMapEventsV1`](../modern/game/extensions/map_events_api.h#L27) | `uint32_t struct_size, semantics` | —
表成员 | [`PhobosMapEventsV1.evaluate`](../modern/game/extensions/map_events_api.h#L30) | `int32_t (__cdecl *evaluate)(const PH_MapEventOps*, int32_t id, int32_t house, const char* text)` | —

### 地图变量 · [map_variables.h](../modern/game/extensions/map_variables.h)

引用本头文件的章节　[D042](../modern/PHOBOS-EXTENSION.md?plain=1#L247)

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

### 放置、让路与部署 · [placing_api.h](../modern/game/extensions/placing_api.h)

引用本头文件的章节　[D034](../modern/EXTENSION-WORK.md?plain=1#L39) [D057](../modern/PHOBOS-EXTENSION.md?plain=1#L390)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`PH_PLACE_CHECK`](../modern/game/extensions/placing_api.h#L6) | `enum { PH_PLACE_CHECK = 1, PH_PLACE_MOVE = 2, PH_PLACE_LAST = 4 }` | —
结构 | [`PhobosPlacingV1`](../modern/game/extensions/placing_api.h#L11) | `uint32_t struct_size` | —
表成员 | [`PhobosPlacingV1.schedule`](../modern/game/extensions/placing_api.h#L15) | `uint32_t (__cdecl *schedule)(uint32_t elapsed)` | [D057](../modern/PHOBOS-EXTENSION.md?plain=1#L390)
表成员 | [`PhobosPlacingV1.assign`](../modern/game/extensions/placing_api.h#L20) | `int32_t (__cdecl *assign)(uint32_t units, uint32_t cells, uint32_t edges, const uint32_t* offsets, const uint32_t* choices, uint32_t* results)` | [D057](../modern/PHOBOS-EXTENSION.md?plain=1#L390)
枚举 | [`PH_AUTO_DEPLOY`](../modern/game/extensions/placing_api.h#L26) | `enum { PH_AUTO_DEPLOY = 1, PH_AUTO_AI = 2 }` | —
枚举 | [`PH_AUTO_CLEAR`](../modern/game/extensions/placing_api.h#L27) | `enum { PH_AUTO_CLEAR = 0, PH_AUTO_MOBILE = 1, PH_AUTO_BLOCKED = 2 }` | —
枚举 | [`PH_AUTO_ABORT`](../modern/game/extensions/placing_api.h#L28) | `enum { PH_AUTO_ABORT = 0, PH_AUTO_PLACE = 1, PH_AUTO_WAIT = 2, PH_AUTO_MOVE = 3 }` | —
结构 | [`PhobosPlacingAutoV1`](../modern/game/extensions/placing_api.h#L29) | `PhobosPlacingV1 base` | [D057](../modern/PHOBOS-EXTENSION.md?plain=1#L390)
表成员 · 可选 | [`PhobosPlacingAutoV1.decide`](../modern/game/extensions/placing_api.h#L33) | `uint32_t (__cdecl *decide)(uint32_t kind, uint32_t state, uint32_t elapsed, uint32_t since_move, uint32_t* delay)` | [D057](../modern/PHOBOS-EXTENSION.md?plain=1#L390)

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

引用本头文件的章节　[D034](../modern/EXTENSION-WORK.md?plain=1#L39)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_LineStatus`](../modern/game/extensions/production_dispatch.h#L4) | `enum YR_LineStatus { YR_LINE_IDLE, YR_LINE_WAITING, YR_LINE_DISABLED, YR_LINE_PAUSED, YR_LINE_FUNDS, YR_LINE_WORKING, YR_LINE_READY }` | —
回调类型 | [`YR_EntryVisitV1`](../modern/game/extensions/production_dispatch.h#L10) | `typedef void (__cdecl *YR_EntryVisitV1)(void*,const char* value)` | —
回调类型 | [`YR_ListEntriesV1`](../modern/game/extensions/production_dispatch.h#L11) | `typedef void (__cdecl *YR_ListEntriesV1)(void*,uint32_t,const char*,YR_EntryVisitV1,void*)` | —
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
表成员 · 可选 | [`YR_DispatchV1.recover`](../modern/game/extensions/production_dispatch.h#L52) | `int32_t (__cdecl *recover)(void*,int32_t house,int32_t manager,const char* product)` | —
表成员 · 可选 | [`YR_DispatchV1.categories`](../modern/game/extensions/production_dispatch.h#L55) | `uint32_t (__cdecl *categories)(void*,const char* site)` | —
表成员 · 可选 | [`YR_DispatchV1.selected_only`](../modern/game/extensions/production_dispatch.h#L56) | `int32_t (__cdecl *selected_only)(void*,const char* product)` | —
表成员 · 可选 | [`YR_DispatchV1.catalog`](../modern/game/extensions/production_dispatch.h#L58) | `int32_t (__cdecl *catalog)(void*,const char* site,YR_LineV1* out)` | —
表成员 · 可选 | [`YR_DispatchV1.lane_at`](../modern/game/extensions/production_dispatch.h#L60) | `int32_t (__cdecl *lane_at)(void*,const char* site,int32_t position)` | —
表成员 · 可选 | [`YR_DispatchV1.source`](../modern/game/extensions/production_dispatch.h#L63) | `const char* (__cdecl *source)(void*,const char* site)` | —
表成员 · 可选 | [`YR_DispatchV1.group_row`](../modern/game/extensions/production_dispatch.h#L65) | `const wchar_t* (__cdecl *group_row)(int32_t index,int32_t orders,const wchar_t* current, int32_t status,int32_t percent)` | —
表成员 · 可选 | [`YR_DispatchV1.airport`](../modern/game/extensions/production_dispatch.h#L68) | `int32_t (__cdecl *airport)(void*,const char* site)` | —
表成员 · 可选 | [`YR_DispatchV1.from_airport`](../modern/game/extensions/production_dispatch.h#L69) | `int32_t (__cdecl *from_airport)(void*,const char* product)` | —
表成员 · 可选 | [`YR_DispatchV1.airport_allows`](../modern/game/extensions/production_dispatch.h#L70) | `int32_t (__cdecl *airport_allows)(void*,const char* site,const char* product)` | —

### 生产资格 · [production_gate.h](../modern/game/extensions/production_gate.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
回调类型 | [`YR_BuildingIndexV1`](../modern/game/extensions/production_gate.h#L10) | `typedef int32_t (__cdecl *YR_BuildingIndexV1)(const char* name)` | —
回调类型 | [`YR_BuildingCountV1`](../modern/game/extensions/production_gate.h#L11) | `typedef int32_t (__cdecl *YR_BuildingCountV1)(const void* owner, int32_t index)` | —
回调类型 | [`YR_EntryExistsV1`](../modern/game/extensions/production_gate.h#L12) | `typedef int32_t (__cdecl *YR_EntryExistsV1)(void* context, uint32_t source, const char* section, const char* key)` | —
结构 | [`YR_ProductionGateV1`](../modern/game/extensions/production_gate.h#L13) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_ProductionGateV1.keep_empty`](../modern/game/extensions/production_gate.h#L17) | `int32_t (__cdecl *keep_empty)(const char* key)` | —
表成员 | [`YR_ProductionGateV1.reset`](../modern/game/extensions/production_gate.h#L18) | `void (__cdecl *reset)(void*)` | —
表成员 | [`YR_ProductionGateV1.configure_type`](../modern/game/extensions/production_gate.h#L19) | `void (__cdecl *configure_type)(void*, const YR_SidebarConfigV2*, const char*, YR_BuildingIndexV1, YR_EntryExistsV1)` | —
表成员 | [`YR_ProductionGateV1.allows`](../modern/game/extensions/production_gate.h#L20) | `int32_t (__cdecl *allows)(void*, const char*, const void* owner, YR_BuildingCountV1)` | —
表成员 | [`YR_ProductionGateV1.watches`](../modern/game/extensions/production_gate.h#L21) | `int32_t (__cdecl *watches)(void*, int32_t index)` | —

### 建筑排队 · [queue_policy.h](../modern/game/extensions/queue_policy.h)

引用本头文件的章节　[D034](../modern/EXTENSION-WORK.md?plain=1#L39)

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

### 对局显示、资金文本与选择 · [scenario_display.h](../modern/game/extensions/scenario_display.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR_ScenarioDisplayV1`](../modern/game/extensions/scenario_display.h#L9) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_ScenarioDisplayV1.configure`](../modern/game/extensions/scenario_display.h#L13) | `void (__cdecl *configure)(void*, const YR_SidebarConfigV2*)` | —
结构 | [`YR_CreditTextV1`](../modern/game/extensions/scenario_display.h#L15) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_CreditTextV1.format`](../modern/game/extensions/scenario_display.h#L19) | `int32_t (__cdecl *format)(void*, int32_t amount, wchar_t* output, uint32_t capacity)` | —
结构 | [`YR_SelectionV1`](../modern/game/extensions/scenario_display.h#L21) | `uint32_t struct_size; void* state` | —
表成员 | [`YR_SelectionV1.configure_type`](../modern/game/extensions/scenario_display.h#L25) | `void (__cdecl *configure_type)(void*, const YR_SidebarConfigV2*, const char* type)` | —
表成员 | [`YR_SelectionV1.deny`](../modern/game/extensions/scenario_display.h#L26) | `int32_t (__cdecl *deny)(void*, const char* type, int32_t zero_foundation)` | —

### 选中栏 · [selected_display_api.h](../modern/game/extensions/selected_display_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`PhobosSelectedOptions`](../modern/game/extensions/selected_display_api.h#L6) | `int32_t enabled, expand, maxCameos, ingameTimer; char panel[128], emblem[128], bottom[128], main[128], toggle[128], palette[128]; char protocol[128], protocolPalette[128]` | —
枚举 | [`PH_VALUE_NONE`](../modern/game/extensions/selected_display_api.h#L11) | `enum { PH_VALUE_NONE, PH_VALUE_HP, PH_VALUE_AMMO, PH_VALUE_PASSENGERS, PH_VALUE_STORAGE, PH_VALUE_MIND_CONTROL, PH_VALUE_SPAWNS, PH_VALUE_EXPERIENCE, PH_VALUE_OCCUPANTS, PH_VALUE_GATTLING_STAGE, PH_VALUE_ROF, PH_VALUE_RELOAD, PH_VALUE_SPAWN_TIMER, PH_VALUE_GATTLING_TIMER, PH_VALUE_CASH, PH_VALUE_SUPER, PH_VALUE_IRON, PH_VALUE_TEMPORAL, PH_VALUE_FACTORY }` | —
枚举 | [`PH_SELECTED_ART`](../modern/game/extensions/selected_display_api.h#L17) | `enum { PH_SELECTED_ART = YR_INI_ART }` | [D036](../modern/PHOBOS-EXTENSION.md?plain=1#L45)
结构 | [`PhobosSelectedLine`](../modern/game/extensions/selected_display_api.h#L18) | `int32_t value, divisor; uint32_t color` | —
结构 | [`PhobosSelectedType`](../modern/game/extensions/selected_display_api.h#L22) | `char group[64]; PhobosSelectedLine upper, below` | —
结构 | [`PhobosSelectedDetails`](../modern/game/extensions/selected_display_api.h#L26) | `PhobosSelectedType fields; int32_t upperIndex, belowIndex, cameoIndex, cameoValue; char selectedPCX[128]` | —
结构 | [`PhobosSelectedView`](../modern/game/extensions/selected_display_api.h#L31) | `int32_t width, height, selected, groups, start, observer; int32_t panelWidth, hasMain, hasEmblem, hasToggle; int32_t protocolWidth, protocolHeight` | —
结构 | [`PhobosSelectedLayout`](../modern/game/extensions/selected_display_api.h#L36) | `int32_t bottom, width, height, footer, toggleX, extra, panel, multi; int32_t grouped, first, visible, lastStart, protocolX, protocolY` | —
枚举 | [`PH_OUTSIDE`](../modern/game/extensions/selected_display_api.h#L40) | `enum { PH_OUTSIDE, PH_BACKGROUND, PH_TOGGLE, PH_EXPAND, PH_LEFT, PH_RIGHT, PH_PROTOCOL, PH_CAMEO = 16 }` | —
结构 | [`PhobosSelectedV1`](../modern/game/extensions/selected_display_api.h#L42) | `PhobosSelectedV1` | —
表成员 | [`PhobosSelectedV1.configure`](../modern/game/extensions/selected_display_api.h#L43) | `void (__cdecl *configure)(const YR_SidebarConfigV2*, PhobosSelectedOptions*)` | —
表成员 | [`PhobosSelectedV1.type`](../modern/game/extensions/selected_display_api.h#L44) | `void (__cdecl *type)(const YR_SidebarConfigV2*, const char*, PhobosSelectedType*)` | —
表成员 | [`PhobosSelectedV1.layout`](../modern/game/extensions/selected_display_api.h#L45) | `void (__cdecl *layout)(const PhobosSelectedOptions*, const PhobosSelectedView*, PhobosSelectedLayout*)` | —
表成员 | [`PhobosSelectedV1.hit`](../modern/game/extensions/selected_display_api.h#L46) | `int32_t (__cdecl *hit)(const PhobosSelectedView*, const PhobosSelectedLayout*, int32_t x, int32_t y)` | —
表成员 | [`PhobosSelectedV1.pick`](../modern/game/extensions/selected_display_api.h#L48) | `int32_t (__cdecl *pick)(int32_t count, uint32_t frame, int32_t shift)` | —
表成员 · 可选 | [`PhobosSelectedV1.details`](../modern/game/extensions/selected_display_api.h#L50) | `void (__cdecl *details)(const YR_SidebarConfigV2*, const char* type, const char* image, PhobosSelectedDetails*)` | —

### 模拟随机数与延后捕获 · [simulation_api.h](../modern/game/extensions/simulation_api.h)

引用本头文件的章节　[D030](../modern/EXTENSION-PORTING.md?plain=1#L26) [D032](../modern/EXTENSION-PORTING.md?plain=1#L223) [D034](../modern/EXTENSION-WORK.md?plain=1#L39) [D037](../modern/PHOBOS-EXTENSION.md?plain=1#L54)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_SIM_DENIED`](../modern/game/extensions/simulation_api.h#L11) | `enum { YR_SIM_DENIED = 0, YR_SIM_SAMPLED = 1, YR_SIM_QUEUED = 2, YR_SIM_BAD_ARGUMENT = -1, YR_SIM_EXPIRED = -2, YR_SIM_REJECTED = -3, YR_SIM_QUEUE_FULL = -4 }` | —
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

### 超武侧栏 · [sw_sidebar_api.h](../modern/game/extensions/sw_sidebar_api.h)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`PhobosSWOptionsV1`](../modern/game/extensions/sw_sidebar_api.h#L9) | `int32_t enabled, allow_by_default, threshold; int32_t pyramid, interval, offset, height, rows, columns; int32_t toggle_key, fire_keys` | —
结构 | [`PhobosSWArtV1`](../modern/game/extensions/sw_sidebar_api.h#L14) | `char top[128], center[128], bottom[128], on[128], off[128]` | —
结构 | [`PhobosSWItemV1`](../modern/game/extensions/sw_sidebar_api.h#L17) | `int32_t index, priority, recharge; const wchar_t* name; int32_t column, row, x, y` | —
结构 | [`PhobosSWBarV1`](../modern/game/extensions/sw_sidebar_api.h#L22) | `PhobosSWBarV1` | —
表成员 | [`PhobosSWBarV1.configure`](../modern/game/extensions/sw_sidebar_api.h#L23) | `void (__cdecl *configure)(const YR_SidebarConfigV2*, PhobosSWOptionsV1*)` | —
表成员 | [`PhobosSWBarV1.skin`](../modern/game/extensions/sw_sidebar_api.h#L24) | `void (__cdecl *skin)(const YR_SidebarConfigV2*, PhobosSWArtV1*)` | —
表成员 | [`PhobosSWBarV1.eligible`](../modern/game/extensions/sw_sidebar_api.h#L25) | `int32_t (__cdecl *eligible)(const YR_SidebarConfigV2*, const PhobosSWOptionsV1*, const char* country, const char* type, int32_t* priority)` | —
表成员 | [`PhobosSWBarV1.layout`](../modern/game/extensions/sw_sidebar_api.h#L28) | `int32_t (__cdecl *layout)(const PhobosSWOptionsV1*, int32_t width, int32_t height, PhobosSWItemV1* items, int32_t count)` | —
C 声明 | [`PhobosSWBarAPI`](../modern/game/extensions/sw_sidebar_api.h#L32) | `const void* PhobosSWBarAPI(void)` | —
C 声明 | [`PhobosSWBarAPISize`](../modern/game/extensions/sw_sidebar_api.h#L33) | `uint32_t PhobosSWBarAPISize(void)` | —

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

引用本头文件的章节　[D034](../modern/EXTENSION-WORK.md?plain=1#L39)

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
结构 | [`PhobosCrateOptionsV1`](../modern/game/extensions/techno_policy_api.h#L65) | `int32_t unitCrateVehicleCap; int32_t freeMcvCreditsThreshold` | [D064](../modern/PHOBOS-EXTENSION.md?plain=1#L472)
结构 | [`PhobosCrateRerollV1`](../modern/game/extensions/techno_policy_api.h#L69) | `uint32_t chanceBits` | [D068](../modern/PHOBOS-EXTENSION.md?plain=1#L510)
结构 | [`PhobosWallDamageV1`](../modern/game/extensions/techno_policy_api.h#L72) | `int32_t adjacentWallDamage` | [D069](../modern/PHOBOS-EXTENSION.md?plain=1#L522)
结构 | [`PhobosEngineerRepairV1`](../modern/game/extensions/techno_policy_api.h#L75) | `int32_t amount; int32_t repairedSound; uint32_t flags` | [D070](../modern/PHOBOS-EXTENSION.md?plain=1#L532)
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

### 对象读取、生命快照 · [techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)

引用本头文件的章节　[D030](../modern/EXTENSION-PORTING.md?plain=1#L26) [D032](../modern/EXTENSION-PORTING.md?plain=1#L223) [D034](../modern/EXTENSION-WORK.md?plain=1#L39)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR_TECHNO_INFANTRY`](../modern/game/extensions/techno_ref_api.h#L12) | `enum { YR_TECHNO_INFANTRY = 0, YR_TECHNO_UNIT = 1, YR_TECHNO_AIRCRAFT = 2, YR_TECHNO_BUILDING = 3 }` | —
结构 | [`YR_TechnoRefV1`](../modern/game/extensions/techno_ref_api.h#L16) | `uint64_t generation, registration; int32_t id, kind` | —
枚举 | [`YR_TECHNO_OK`](../modern/game/extensions/techno_ref_api.h#L21) | `enum { YR_TECHNO_OK = 1, YR_TECHNO_LIMBO = 2, YR_TECHNO_INVALID = 0, YR_TECHNO_WRONG_PHASE = -1, YR_TECHNO_EXPIRED = -2, YR_TECHNO_INACTIVE = -3, YR_TECHNO_TYPE_CHANGED = -4 }` | [D036](../modern/PHOBOS-EXTENSION.md?plain=1#L45)
枚举 | [`YR_TECHNO_IN_LIMBO`](../modern/game/extensions/techno_ref_api.h#L26) | `enum { YR_TECHNO_IN_LIMBO = 1, YR_TECHNO_ANY_TYPE = -1 }` | —
结构 | [`YR_TechnoSnapshotV1`](../modern/game/extensions/techno_ref_api.h#L27) | `int32_t type_index; int32_t owner_id; int32_t strength; uint32_t flags` | —
结构 | [`YR_TechnoReaderV1`](../modern/game/extensions/techno_ref_api.h#L34) | `uint32_t struct_size` | —
表成员 | [`YR_TechnoReaderV1.read`](../modern/game/extensions/techno_ref_api.h#L40) | `int32_t (__cdecl *read)(const YR_TechnoRefV1*, int32_t expected_type, YR_TechnoSnapshotV1*)` | —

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
常量 | [`PHOBOS_TOOLTIP_V1_BASE_SIZE`](../modern/game/extensions/tooltip_api.h#L28) | `PHOBOS_TOOLTIP_V1_BASE_SIZE offsetof(PhobosTooltipV1, blur_size)` | —

### 建造场皮肤 · [yard_skin.h](../modern/game/extensions/yard_skin.h)

引用本头文件的章节　[D075](../modern/PHOBOS-EXTENSION.md?plain=1#L644)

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

## 通用接口

### 生命、伤害与失能 · [common_combat.h](../modern/game/common_combat.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D015](../modern/COMMON-API.md?plain=1#L134) [D018](../modern/COMMON-API.md?plain=1#L156) [D030](../modern/EXTENSION-PORTING.md?plain=1#L26) [D032](../modern/EXTENSION-PORTING.md?plain=1#L223) [D034](../modern/EXTENSION-WORK.md?plain=1#L39)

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
函数 | [`YR::Common::Combat::SetHealth`](../modern/game/common_combat.h#L28) | `[[nodiscard]] inline CommandResult SetHealth(TechnoRef subject, int value, HealthChange& change)` | [D032](../modern/EXTENSION-PORTING.md?plain=1#L223) [D033](../modern/EXTENSION-PORTING.md?plain=1#L233)
枚举 | [`YR::Common::Combat::Disable`](../modern/game/common_combat.h#L41) | `enum Disable : unsigned { Emp = 1, Driver = 2, Operator = 4, Power = 8, Inactive = 16 }` | —
函数 | [`YR::Common::Combat::DisabledBy`](../modern/game/common_combat.h#L51) | `inline unsigned DisabledBy(const TechnoClass& object)` | —
结构 | [`YR::Common::Combat::Status`](../modern/game/common_combat.h#L55) | `int remainingLevels; float experience; CloakType cloak; unsigned disabledBy` | —
方法 | [`YR::Common::Combat::Status::HiddenOrCloaking`](../modern/game/common_combat.h#L60) | `bool HiddenOrCloaking() const` | —
函数 | [`YR::Common::Combat::ReadStatus`](../modern/game/common_combat.h#L62) | `inline Status ReadStatus(const TechnoClass& object)` | —
结构 | [`YR::Common::Combat::Impact`](../modern/game/common_combat.h#L67) | `ResultType result; HealthChange health` | —
方法 | [`YR::Common::Combat::Impact::DealtDamage`](../modern/game/common_combat.h#L70) | `bool DealtDamage() const` | —
方法 | [`YR::Common::Combat::Impact::Survived`](../modern/game/common_combat.h#L71) | `bool Survived() const` | —

### INI 配置与难度列表 · [common_config.h](../modern/game/common_config.h)

引用本头文件的章节　[D012](../modern/COMMON-API.md?plain=1#L96) [D018](../modern/COMMON-API.md?plain=1#L156) [D023](../modern/COMMON-API.md?plain=1#L239) [D025](../modern/COMMON-API.md?plain=1#L258)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR::Common::Config::Key`](../modern/game/common_config.h#L15) | `CCINIClass const &ini; char const *section; char const *name` | [D012](../modern/COMMON-API.md?plain=1#L96)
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

引用本头文件的章节　[D007](../modern/COMMON-API-QUICKSTART.md?plain=1#L112) [D008](../modern/COMMON-API.md?plain=1#L21) [D011](../modern/COMMON-API.md?plain=1#L89) [D018](../modern/COMMON-API.md?plain=1#L156) [D023](../modern/COMMON-API.md?plain=1#L239) [D024](../modern/COMMON-API.md?plain=1#L248) [D030](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR::Common::CommandResult`](../modern/game/common_contract.h#L10) | `enum class CommandResult { InvalidReference, WrongPhase, ConditionFailed, Queued, Executed, QueueFull }` | —
函数 | [`YR::Common::Capture`](../modern/game/common_contract.h#L22) | `[[nodiscard]] inline CommandResult Capture(TechnoRef subject, HouseClass& owner, bool announce = true)` | [D008](../modern/COMMON-API.md?plain=1#L21)
结构 | [`YR::Common::FrameDeadline`](../modern/game/common_contract.h#L36) | `YR::Common::FrameDeadline` | [D011](../modern/COMMON-API.md?plain=1#L89)
方法 | [`YR::Common::FrameDeadline::Reset`](../modern/game/common_contract.h#L42) | `void Reset(int frames) noexcept` | —
方法 | [`YR::Common::FrameDeadline::Cancel`](../modern/game/common_contract.h#L49) | `void Cancel() noexcept` | —
方法 | [`YR::Common::FrameDeadline::Cancelled`](../modern/game/common_contract.h#L50) | `bool Cancelled() const noexcept` | —
方法 | [`YR::Common::FrameDeadline::Remaining`](../modern/game/common_contract.h#L51) | `int Remaining() const noexcept` | —
方法 | [`YR::Common::FrameDeadline::Expired`](../modern/game/common_contract.h#L52) | `bool Expired() const noexcept` | —
函数 | [`YR::Common::DeferCapture`](../modern/game/common_contract.h#L66) | `[[nodiscard]] inline CommandResult DeferCapture(TechnoRef subject, const HouseClass& owner, bool announce = true)` | —
结构 | [`YR::Common::NoticeStamp`](../modern/game/common_contract.h#L85) | `std::uint64_t generation; int frame` | —
函数 | [`YR::Common::Stamp`](../modern/game/common_contract.h#L89) | `inline NoticeStamp Stamp(const ScenarioNotice& notice) noexcept` | [D008](../modern/COMMON-API.md?plain=1#L21)
函数 | [`YR::Common::Stamp`](../modern/game/common_contract.h#L92) | `inline NoticeStamp Stamp(const ObjectNotice& notice) noexcept` | [D008](../modern/COMMON-API.md?plain=1#L21)
结构 | [`YR::Common::LocalObjectView`](../modern/game/common_contract.h#L96) | `NoticeStamp stamp; ObjectEvent event; Coord position; TypeKey type; int ownerId` | —
函数 | [`YR::Common::ForLocalDisplay`](../modern/game/common_contract.h#L103) | `[[nodiscard]] inline LocalObjectView ForLocalDisplay(const ObjectNotice& notice) noexcept` | [D007](../modern/COMMON-API-QUICKSTART.md?plain=1#L112) [D008](../modern/COMMON-API.md?plain=1#L21)

### 对象转型 · [common_conversion.h](../modern/game/common_conversion.h)

引用本头文件的章节　[D014](../modern/COMMON-API.md?plain=1#L128) [D018](../modern/COMMON-API.md?plain=1#L156) [D030](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR::Common::Conversion::Change`](../modern/game/common_conversion.h#L9) | `TechnoClass& source; TechnoClass& result; const TechnoTypeClass& previous` | —
方法 | [`YR::Common::Conversion::Change::RetainsIdentity`](../modern/game/common_conversion.h#L13) | `bool RetainsIdentity() const` | —

### 阵营拥有、在场与交付计数 · [common_counts.h](../modern/game/common_counts.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D008](../modern/COMMON-API.md?plain=1#L21) [D018](../modern/COMMON-API.md?plain=1#L156) [D030](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR::Common::TypeKey`](../modern/game/common_counts.h#L13) | `RTTIType category; int id` | [D036](../modern/PHOBOS-EXTENSION.md?plain=1#L45)
方法 | [`YR::Common::TypeKey::UnscoredIndex`](../modern/game/common_counts.h#L16) | `int UnscoredIndex() const` | —
方法 | [`YR::Common::TypeKey::From`](../modern/game/common_counts.h#L26) | `static TypeKey From(const TechnoTypeClass& type)` | [D003](../modern/COMMON-API-QUICKSTART.md?plain=1#L38) [D008](../modern/COMMON-API.md?plain=1#L21)
函数 | [`YR::Common::Owned`](../modern/game/common_counts.h#L34) | `inline int Owned(const HouseClass& owner, TypeKey type)` | [D004](../modern/COMMON-API-QUICKSTART.md?plain=1#L75) [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D008](../modern/COMMON-API.md?plain=1#L21)
函数 | [`YR::Common::Active`](../modern/game/common_counts.h#L47) | `inline int Active(const HouseClass& owner, TypeKey type)` | [D003](../modern/COMMON-API-QUICKSTART.md?plain=1#L38) [D004](../modern/COMMON-API-QUICKSTART.md?plain=1#L75) [D005](../modern/COMMON-API-QUICKSTART.md?plain=1#L88) [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D008](../modern/COMMON-API.md?plain=1#L21)
函数 | [`YR::Common::Produced`](../modern/game/common_counts.h#L59) | `inline int Produced(const HouseClass& owner, TypeKey type)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D008](../modern/COMMON-API.md?plain=1#L21)
函数 | [`YR::Common::CurrentProduct`](../modern/game/common_counts.h#L72) | `inline bool CurrentProduct(const FactoryClass& factory, const TechnoTypeClass& type)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D008](../modern/COMMON-API.md?plain=1#L21)
函数 | [`YR::Common::TriggerCount`](../modern/game/common_counts.h#L78) | `inline int TriggerCount(const HouseClass& owner, const TechnoTypeClass& type)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D008](../modern/COMMON-API.md?plain=1#L21)

### 地格覆盖与进出 · [common_coverage.h](../modern/game/common_coverage.h)

引用本头文件的章节　[D014](../modern/COMMON-API.md?plain=1#L128)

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

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D018](../modern/COMMON-API.md?plain=1#L156) [D024](../modern/COMMON-API.md?plain=1#L248) [D030](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
函数 | [`YR::Common::Project`](../modern/game/common_draw.h#L11) | `inline bool Project(Tactical* camera, const Coord& world, Point2D& pixel)` | [D018](../modern/COMMON-API.md?plain=1#L156) [D019](../modern/COMMON-API.md?plain=1#L169)
结构 | [`YR::Common::LocalCanvas`](../modern/game/common_draw.h#L16) | `YR::Common::LocalCanvas` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D018](../modern/COMMON-API.md?plain=1#L156) [D019](../modern/COMMON-API.md?plain=1#L169) [D024](../modern/COMMON-API.md?plain=1#L248)
方法 | [`YR::Common::LocalCanvas::LocalCanvas`](../modern/game/common_draw.h#L21) | `LocalCanvas(Surface* surface, Rect window)` | —
方法 | [`YR::Common::LocalCanvas::Fill`](../modern/game/common_draw.h#L24) | `bool Fill(Rect box, int color) const` | —
方法 | [`YR::Common::LocalCanvas::Text`](../modern/game/common_draw.h#L27) | `bool Text(const wchar_t* label, Point2D at, unsigned color, TextPrintType style) const` | —
方法 | [`YR::Common::LocalCanvas::Image`](../modern/game/common_draw.h#L32) | `bool Image(ConvertClass* palette, const ShapeSet* shape, int frame, Point2D at, ShapeFlags_Type flags = SHAPE_NORMAL, int height = 0) const` | —

### 经济与资金 · [common_economy.h](../modern/game/common_economy.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D016](../modern/COMMON-API.md?plain=1#L140) [D018](../modern/COMMON-API.md?plain=1#L156) [D030](../modern/EXTENSION-PORTING.md?plain=1#L26)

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

引用本头文件的章节　[D003](../modern/COMMON-API-QUICKSTART.md?plain=1#L38) [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D016](../modern/COMMON-API.md?plain=1#L140) [D018](../modern/COMMON-API.md?plain=1#L156) [D030](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR::Common::House::Relation`](../modern/game/common_house.h#L15) | `enum class Relation { Unknown, Self, Ally, Neutral, Enemy }` | —
函数 | [`YR::Common::House::Between`](../modern/game/common_house.h#L16) | `inline Relation Between(const HouseClass& observer, const HouseClass* subject)` | —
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

引用本头文件的章节　[D016](../modern/COMMON-API.md?plain=1#L140) [D024](../modern/COMMON-API.md?plain=1#L248) [D028](../modern/COMMON-API.md?plain=1#L382)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
函数 | [`YR::Common::HouseSync::TechnoWord`](../modern/game/common_house_sync.h#L46) | `inline unsigned TechnoWord(const TechnoClass& object)` | —
函数 | [`YR::Common::HouseSync::AddPower`](../modern/game/common_house_sync.h#L49) | `inline void AddPower(CRCEngine& crc, const HouseClass& house)` | —

### 本地输入 · [common_input.h](../modern/game/common_input.h)

引用本头文件的章节　[D018](../modern/COMMON-API.md?plain=1#L156) [D030](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
函数 | [`YR::Common::InitialKeyPress`](../modern/game/common_input.h#L7) | `constexpr bool InitialKeyPress(std::intptr_t flags) noexcept` | [D018](../modern/COMMON-API.md?plain=1#L156)

### 对象生命周期与事件 · [common_lifetime.h](../modern/game/common_lifetime.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D009](../modern/COMMON-API.md?plain=1#L53) [D010](../modern/COMMON-API.md?plain=1#L69) [D018](../modern/COMMON-API.md?plain=1#L156) [D030](../modern/EXTENSION-PORTING.md?plain=1#L26)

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
函数 | [`YR::Common::ObserveObjects`](../modern/game/common_lifetime.h#L34) | `inline bool ObserveObjects(unsigned priority, ObjectObserver observer) noexcept` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D009](../modern/COMMON-API.md?plain=1#L53)
函数 | [`YR::Common::StopObservingObjects`](../modern/game/common_lifetime.h#L37) | `inline bool StopObservingObjects(unsigned priority, ObjectObserver observer) noexcept` | [D009](../modern/COMMON-API.md?plain=1#L53)

### 对象引用与解析 · [common_object.h](../modern/game/common_object.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D008](../modern/COMMON-API.md?plain=1#L21) [D018](../modern/COMMON-API.md?plain=1#L156) [D022](../modern/COMMON-API.md?plain=1#L223) [D030](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR::Common::TechnoRef`](../modern/game/common_object.h#L11) | `std::uint64_t generation{}; int id{}; RTTIType kind = RTTI_NONE; std::uint64_t registration{}` | [D007](../modern/COMMON-API-QUICKSTART.md?plain=1#L112)
枚举 | [`YR::Common::LookupStatus`](../modern/game/common_object.h#L18) | `enum class LookupStatus { Found, WrongPhase, Expired, Invalid, NotRegistered, WrongKind }` | —
结构 | [`YR::Common::TechnoLookup`](../modern/game/common_object.h#L19) | `LookupStatus status; const TechnoClass* object = nullptr` | —
函数 | [`YR::Common::Resolve`](../modern/game/common_object.h#L24) | `inline TechnoLookup Resolve(TechnoRef ref)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D007](../modern/COMMON-API-QUICKSTART.md?plain=1#L112) [D008](../modern/COMMON-API.md?plain=1#L21)
函数 | [`YR::Common::Reference`](../modern/game/common_object.h#L46) | `inline TechnoRef Reference(const TechnoClass& object)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D007](../modern/COMMON-API-QUICKSTART.md?plain=1#L112) [D008](../modern/COMMON-API.md?plain=1#L21) [D036](../modern/PHOBOS-EXTENSION.md?plain=1#L45)

### 目标与命令 · [common_orders.h](../modern/game/common_orders.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D014](../modern/COMMON-API.md?plain=1#L128) [D018](../modern/COMMON-API.md?plain=1#L156) [D028](../modern/COMMON-API.md?plain=1#L382) [D030](../modern/EXTENSION-PORTING.md?plain=1#L26)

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
函数 | [`YR::Common::Orders::Request`](../modern/game/common_orders.h#L47) | `inline CommandResult Request(TechnoRef ref, MissionType mission, bool start)` | —

### 本地显示与选中对象 · [common_presentation.h](../modern/game/common_presentation.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D018](../modern/COMMON-API.md?plain=1#L156) [D030](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
别名 | [`YR::Common::LocalPresentation`](../modern/game/common_presentation.h#L13) | `using LocalPresentation = Detail::PresentationScope` | —
函数 | [`YR::Common::PrimarySelection`](../modern/game/common_presentation.h#L16) | `inline const ObjectClass* PrimarySelection()` | [D018](../modern/COMMON-API.md?plain=1#L156)
函数 | [`YR::Common::ResolveSelection`](../modern/game/common_presentation.h#L20) | `inline const TechnoClass* ResolveSelection(TechnoRef ref)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D018](../modern/COMMON-API.md?plain=1#L156)
函数 | [`YR::Common::ReplaceTooltip`](../modern/game/common_presentation.h#L25) | `inline bool ReplaceTooltip(ToolTipManager* manager, const ToolTip& tip)` | [D018](../modern/COMMON-API.md?plain=1#L156)
函数 | [`YR::Common::SidebarButton`](../modern/game/common_presentation.h#L31) | `constexpr int SidebarButton(unsigned input, unsigned mask, unsigned first, unsigned count)` | [D018](../modern/COMMON-API.md?plain=1#L156)
函数 | [`YR::Common::RefreshTab`](../modern/game/common_presentation.h#L36) | `inline bool RefreshTab(int tab, int active, int count)` | [D018](../modern/COMMON-API.md?plain=1#L156)
函数 | [`YR::Common::LocalText`](../modern/game/common_presentation.h#L40) | `inline const wchar_t* LocalText(const char* key, const wchar_t* english, const wchar_t* chinese)` | [D018](../modern/COMMON-API.md?plain=1#L156)
函数 | [`YR::Common::PlaySound`](../modern/game/common_presentation.h#L46) | `inline bool PlaySound(int id)` | [D018](../modern/COMMON-API.md?plain=1#L156)
函数 | [`YR::Common::Announce`](../modern/game/common_presentation.h#L51) | `inline void Announce(const char* name)` | [D018](../modern/COMMON-API.md?plain=1#L156)
函数 | [`YR::Common::LocalFrame`](../modern/game/common_presentation.h#L56) | `inline int LocalFrame(const ShapeSet* shape, unsigned tick, int period)` | [D018](../modern/COMMON-API.md?plain=1#L156)

### 生产、前置与工厂 · [common_production.h](../modern/game/common_production.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D017](../modern/COMMON-API.md?plain=1#L145) [D018](../modern/COMMON-API.md?plain=1#L156) [D030](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR::Common::Production::Reason`](../modern/game/common_production.h#L10) | `enum class Reason { Allowed, MissingPrerequisite, NoFactory, Restricted, AtLimit, QueueLimit, BuildingBusy }` | —
函数 | [`YR::Common::Production::Prerequisites`](../modern/game/common_production.h#L11) | `Reason Prerequisites(HouseClass const &, TechnoTypeClass const &)` | —
函数 | [`YR::Common::Production::Build`](../modern/game/common_production.h#L12) | `Reason Build(HouseClass const &, TechnoTypeClass const &, bool includeInProgress)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95)
函数 | [`YR::Common::Production::Limit`](../modern/game/common_production.h#L13) | `Reason Limit(HouseClass &, TechnoTypeClass const &)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95)
枚举 | [`YR::Common::Production::FactoryUse`](../modern/game/common_production.h#L14) | `enum class FactoryUse { Visibility, Sidebar }` | —
结构 | [`YR::Common::Production::Producer`](../modern/game/common_production.h#L15) | `BuildingClass const *Site; Reason Status` | —
函数 | [`YR::Common::Production::FindProducer`](../modern/game/common_production.h#L16) | `Producer FindProducer(HouseClass &, TechnoTypeClass const &, FactoryUse)` | —
函数 | [`YR::Common::Production::Visible`](../modern/game/common_production.h#L17) | `Reason Visible(HouseClass &, TechnoTypeClass const &)` | —
函数 | [`YR::Common::Production::Sidebar`](../modern/game/common_production.h#L18) | `Reason Sidebar(HouseClass &, TechnoTypeClass const &, bool buildingBusy)` | —
枚举 | [`YR::Common::Production::Phase`](../modern/game/common_production.h#L20) | `enum class Phase { Empty, Queued, Running, Suspended, Ready }` | —
枚举 | [`YR::Common::Production::StartResult`](../modern/game/common_production.h#L23) | `enum class StartResult { Rejected, Started, WaitingForFunds, Held }` | —
枚举 | [`YR::Common::Production::Delivery`](../modern/game/common_production.h#L24) | `enum class Delivery { Pending, Mobile, Building, Upgrade, Special }` | —
结构 | [`YR::Common::Production::Cancellation`](../modern/game/common_production.h#L25) | `int Removed; int Refund` | —

### 乘员与对象关系 · [common_relations.h](../modern/game/common_relations.h)

引用本头文件的章节　[D014](../modern/COMMON-API.md?plain=1#L128) [D018](../modern/COMMON-API.md?plain=1#L156) [D030](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
函数 | [`YR::Common::Relations::Occupant`](../modern/game/common_relations.h#L11) | `inline const InfantryClass* Occupant(const BuildingClass& site, int index)` | —

### 规则读取与覆盖 · [common_rule_config.h](../modern/game/common_rule_config.h)

引用本头文件的章节　[D012](../modern/COMMON-API.md?plain=1#L96) [D020](../modern/COMMON-API.md?plain=1#L198) [D023](../modern/COMMON-API.md?plain=1#L239) [D028](../modern/COMMON-API.md?plain=1#L382)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
函数 | [`YR::Common::Config::InitialTeamDelay`](../modern/game/common_rule_config.h#L11) | `inline int InitialTeamDelay(HouseClass const &owner, RulesClass const &rules)` | —
函数 | [`YR::Common::Config::ResetLayeredRules`](../modern/game/common_rule_config.h#L20) | `inline void ResetLayeredRules(RulesClass &rules)` | —
函数 | [`YR::Common::Config::AddSimulationRules`](../modern/game/common_rule_config.h#L35) | `inline void AddSimulationRules(CRCEngine &crc, RulesClass const &rules)` | —

### 对局阶段与订阅 · [common_scenario.h](../modern/game/common_scenario.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D007](../modern/COMMON-API-QUICKSTART.md?plain=1#L112) [D008](../modern/COMMON-API.md?plain=1#L21) [D011](../modern/COMMON-API.md?plain=1#L89) [D018](../modern/COMMON-API.md?plain=1#L156) [D020](../modern/COMMON-API.md?plain=1#L198) [D023](../modern/COMMON-API.md?plain=1#L239) [D024](../modern/COMMON-API.md?plain=1#L248) [D026](../modern/COMMON-API.md?plain=1#L269) [D029](../modern/CPU-PARALLELISM.md?plain=1#L19) [D030](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
结构 | [`YR::Common::MapNotice`](../modern/game/common_scenario.h#L12) | `int event; int actorId; int superIndex; ScenarioState state` | —
函数 | [`YR::Common::OnSimulationThread`](../modern/game/common_scenario.h#L25) | `inline bool OnSimulationThread() noexcept` | —
函数 | [`YR::Common::DirectWritesAllowed`](../modern/game/common_scenario.h#L26) | `inline bool DirectWritesAllowed() noexcept` | —
函数 | [`YR::Common::Scenario`](../modern/game/common_scenario.h#L28) | `inline ScenarioState Scenario() noexcept` | [D003](../modern/COMMON-API-QUICKSTART.md?plain=1#L38) [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D008](../modern/COMMON-API.md?plain=1#L21)
函数 | [`YR::Common::CommandsAllowed`](../modern/game/common_scenario.h#L34) | `inline bool CommandsAllowed() noexcept` | [D008](../modern/COMMON-API.md?plain=1#L21)
函数 | [`YR::Common::ObserveSimulationMap`](../modern/game/common_scenario.h#L39) | `inline bool ObserveSimulationMap(unsigned priority, Observer<MapNotice> observer) noexcept` | —
函数 | [`YR::Common::StopObservingSimulationMap`](../modern/game/common_scenario.h#L42) | `inline bool StopObservingSimulationMap(unsigned priority, Observer<MapNotice> observer) noexcept` | —
函数 | [`YR::Common::ObserveMap`](../modern/game/common_scenario.h#L45) | `inline bool ObserveMap(unsigned priority, Observer<MapNotice> observer) noexcept` | —
函数 | [`YR::Common::StopObservingMap`](../modern/game/common_scenario.h#L48) | `inline bool StopObservingMap(unsigned priority, Observer<MapNotice> observer) noexcept` | —
函数 | [`YR::Common::ObserveScenario`](../modern/game/common_scenario.h#L52) | `inline bool ObserveScenario(unsigned priority, ScenarioObserver observer) noexcept` | [D008](../modern/COMMON-API.md?plain=1#L21)
函数 | [`YR::Common::StopObservingScenario`](../modern/game/common_scenario.h#L56) | `inline bool StopObservingScenario(unsigned priority, ScenarioObserver observer) noexcept` | [D008](../modern/COMMON-API.md?plain=1#L21)

### 地形、通行与着陆 · [common_space.h](../modern/game/common_space.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D014](../modern/COMMON-API.md?plain=1#L128) [D018](../modern/COMMON-API.md?plain=1#L156) [D030](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
函数 | [`YR::Common::Space::Lookup`](../modern/game/common_space.h#L11) | `inline const CellClass* Lookup(const MapClass& map, Cell cell)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95)
函数 | [`YR::Common::Space::Lookup`](../modern/game/common_space.h#L17) | `inline const CellClass* Lookup(const MapClass& map, Coord point)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95)
函数 | [`YR::Common::Space::Passable`](../modern/game/common_space.h#L22) | `inline bool Passable(const CellClass& tile, SpeedType speed, int zone = -1, MZoneType mode = MZONE_NORMAL, int height = -1, bool checkBridge = true)` | —
函数 | [`YR::Common::Space::LandingClear`](../modern/game/common_space.h#L29) | `inline bool LandingClear(const CellClass& tile, SpeedType speed, bool deck)` | —
函数 | [`YR::Common::Space::Landing`](../modern/game/common_space.h#L35) | `inline const CellClass* Landing(const MapClass& map, Coord point, SpeedType speed, bool deck)` | —

### 超级武器 · [common_super.h](../modern/game/common_super.h)

引用本头文件的章节　[D017](../modern/COMMON-API.md?plain=1#L145) [D018](../modern/COMMON-API.md?plain=1#L156) [D030](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
枚举 | [`YR::Common::SuperWeapons::Result`](../modern/game/common_super.h#L8) | `enum class Result { Rejected, Selected, Deferred, Activated, Ended }` | —
函数 | [`YR::Common::SuperWeapons::Held`](../modern/game/common_super.h#L9) | `bool Held(SuperClass const &)` | —
函数 | [`YR::Common::SuperWeapons::Available`](../modern/game/common_super.h#L10) | `bool Available(SuperClass const &)` | —
函数 | [`YR::Common::SuperWeapons::Ready`](../modern/game/common_super.h#L11) | `bool Ready(SuperClass const &)` | —
函数 | [`YR::Common::SuperWeapons::Target`](../modern/game/common_super.h#L12) | `bool Target(SuperClass const &, Cell const &, bool ai)` | —

### 同步命令 · [common_sync.h](../modern/game/common_sync.h)

引用本头文件的章节　[D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D013](../modern/COMMON-API.md?plain=1#L102) [D018](../modern/COMMON-API.md?plain=1#L156) [D021](../modern/COMMON-API.md?plain=1#L204) [D027](../modern/COMMON-API.md?plain=1#L313) [D030](../modern/EXTENSION-PORTING.md?plain=1#L26)

类型 | 名称与源码 | 声明或数据字段 | 章节
---|---|---|---
函数 | [`YR::Common::QueueTogglePower`](../modern/game/common_sync.h#L14) | `[[nodiscard]] inline CommandResult QueueTogglePower(HouseClass* sender, TechnoRef subject)` | [D006](../modern/COMMON-API-QUICKSTART.md?plain=1#L95) [D013](../modern/COMMON-API.md?plain=1#L102) [D018](../modern/COMMON-API.md?plain=1#L156)

### 运行阶段、代次与通知 · [access.h](../modern/game/runtime/access.h)

引用本头文件的章节　[D026](../modern/COMMON-API.md?plain=1#L269)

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
[D008](../modern/COMMON-API.md?plain=1#L21) | COMMON-API.md | 已接入的接口（2026-12-15） | `YR::Common::Scenario`、`YR::Common::ObserveScenario`、`YR::Common::StopObservingScenario`、`YR::Common::Capture`、`YR::Common::CommandsAllowed`、`YR::Common::Stamp`、`YR::Common::ForLocalDisplay`、`YR::Common::Reference`、`YR::Common::Resolve`、`YR::Common::Owned`、`YR::Common::Active`、`YR::Common::Produced`、`YR::Common::CurrentProduct`、`YR::Common::TriggerCount`、`YR::Common::TypeKey::From` | [common_scenario.h](../modern/game/common_scenario.h)、[common_contract.h](../modern/game/common_contract.h)、[common_object.h](../modern/game/common_object.h)、[common_counts.h](../modern/game/common_counts.h)
[D009](../modern/COMMON-API.md?plain=1#L53) | COMMON-API.md | 对象登记和永久移除 | `YR::Common::ObserveObjects`、`YR::Common::StopObservingObjects` | [common_lifetime.h](../modern/game/common_lifetime.h)
[D010](../modern/COMMON-API.md?plain=1#L69) | COMMON-API.md | 归属移交（N12） | — | [common_lifetime.h](../modern/game/common_lifetime.h)
[D011](../modern/COMMON-API.md?plain=1#L89) | COMMON-API.md | 线程、计时和事件 | `YR::Common::FrameDeadline` | [common_scenario.h](../modern/game/common_scenario.h)、[common_contract.h](../modern/game/common_contract.h)
[D012](../modern/COMMON-API.md?plain=1#L96) | COMMON-API.md | 配置和读档 | `YR::Common::Config::Key` | [common_config.h](../modern/game/common_config.h)、[common_rule_config.h](../modern/game/common_rule_config.h)
[D013](../modern/COMMON-API.md?plain=1#L102) | COMMON-API.md | 同步和性能 | `YR::Common::QueueTogglePower` | [common_sync.h](../modern/game/common_sync.h)
[D014](../modern/COMMON-API.md?plain=1#L128) | COMMON-API.md | B5、E1–E4　转换、地图、任务与关系 | — | [common_conversion.h](../modern/game/common_conversion.h)、[common_space.h](../modern/game/common_space.h)、[common_coverage.h](../modern/game/common_coverage.h)、[common_orders.h](../modern/game/common_orders.h)、[common_relations.h](../modern/game/common_relations.h)
[D015](../modern/COMMON-API.md?plain=1#L134) | COMMON-API.md | D1–D5　单位状态与结算 | — | [common_combat.h](../modern/game/common_combat.h)
[D016](../modern/COMMON-API.md?plain=1#L140) | COMMON-API.md | F2–F5、J3　阵营、经济和同步 | — | [common_house.h](../modern/game/common_house.h)、[common_economy.h](../modern/game/common_economy.h)、[common_house_sync.h](../modern/game/common_house_sync.h)
[D017](../modern/COMMON-API.md?plain=1#L145) | COMMON-API.md | G1–G4、J4　生产、科技与 AI | — | [common_production.h](../modern/game/common_production.h)、[common_super.h](../modern/game/common_super.h)
[D018](../modern/COMMON-API.md?plain=1#L156) | COMMON-API.md | 公共入口速查（L3） | `YR::Common::Project`、`YR::Common::LocalCanvas`、`YR::Common::InitialKeyPress`、`YR::Common::PrimarySelection`、`YR::Common::ResolveSelection`、`YR::Common::SidebarButton`、`YR::Common::ReplaceTooltip`、`YR::Common::RefreshTab`、`YR::Common::QueueTogglePower`、`YR::Common::LocalText`、`YR::Common::PlaySound`、`YR::Common::Announce`、`YR::Common::LocalFrame` | [common_scenario.h](../modern/game/common_scenario.h)、[common_object.h](../modern/game/common_object.h)、[common_lifetime.h](../modern/game/common_lifetime.h)、[common_contract.h](../modern/game/common_contract.h)、[common_config.h](../modern/game/common_config.h)、[common_conversion.h](../modern/game/common_conversion.h)、[common_space.h](../modern/game/common_space.h)、[common_relations.h](../modern/game/common_relations.h)、[common_orders.h](../modern/game/common_orders.h)、[common_combat.h](../modern/game/common_combat.h)、[common_house.h](../modern/game/common_house.h)、[common_counts.h](../modern/game/common_counts.h)、[common_economy.h](../modern/game/common_economy.h)、[common_production.h](../modern/game/common_production.h)、[common_super.h](../modern/game/common_super.h)、[common_draw.h](../modern/game/common_draw.h)、[common_input.h](../modern/game/common_input.h)、[common_presentation.h](../modern/game/common_presentation.h)、[common_sync.h](../modern/game/common_sync.h)
[D019](../modern/COMMON-API.md?plain=1#L169) | COMMON-API.md | 两处接入示例 | `YR::Common::LocalCanvas`、`YR::Common::Project` | —
[D020](../modern/COMMON-API.md?plain=1#L198) | COMMON-API.md | A 组　权限、建造和同步 | — | [common_scenario.h](../modern/game/common_scenario.h)、[common_rule_config.h](../modern/game/common_rule_config.h)
[D021](../modern/COMMON-API.md?plain=1#L204) | COMMON-API.md | B 组　头文件、引擎接入、查询成本与输入 | — | [common_sync.h](../modern/game/common_sync.h)
[D022](../modern/COMMON-API.md?plain=1#L223) | COMMON-API.md | 查询和销毁性能复测（2026-12-16） | — | [common_object.h](../modern/game/common_object.h)
[D023](../modern/COMMON-API.md?plain=1#L239) | COMMON-API.md | 复查后第一批修复（2026-12-16） | — | [common_contract.h](../modern/game/common_contract.h)、[common_scenario.h](../modern/game/common_scenario.h)、[common_config.h](../modern/game/common_config.h)、[common_rule_config.h](../modern/game/common_rule_config.h)
[D024](../modern/COMMON-API.md?plain=1#L248) | COMMON-API.md | 复查后第二批修复（2026-12-16） | `YR::Common::LocalCanvas` | [common_scenario.h](../modern/game/common_scenario.h)、[common_contract.h](../modern/game/common_contract.h)、[common_draw.h](../modern/game/common_draw.h)、[common_house_sync.h](../modern/game/common_house_sync.h)
[D025](../modern/COMMON-API.md?plain=1#L258) | COMMON-API.md | 复查后第三批修复（2026-12-16） | — | [common_config.h](../modern/game/common_config.h)
[D026](../modern/COMMON-API.md?plain=1#L269) | COMMON-API.md | 复查后第四批修复与统一验收（2026-12-16） | — | [common_scenario.h](../modern/game/common_scenario.h)、[access.h](../modern/game/runtime/access.h)
[D027](../modern/COMMON-API.md?plain=1#L313) | COMMON-API.md | A、C 两组初验（2026-12-16） | — | [common_sync.h](../modern/game/common_sync.h)
[D028](../modern/COMMON-API.md?plain=1#L382) | COMMON-API.md | 加载与线程边界复审 | — | [common_orders.h](../modern/game/common_orders.h)、[common_rule_config.h](../modern/game/common_rule_config.h)、[common_house_sync.h](../modern/game/common_house_sync.h)
[D029](../modern/CPU-PARALLELISM.md?plain=1#L19) | CPU-PARALLELISM.md | 2. 当前线程和执行顺序 | — | [common_scenario.h](../modern/game/common_scenario.h)
[D030](../modern/EXTENSION-PORTING.md?plain=1#L26) | EXTENSION-PORTING.md | 1.2 按顺序验证候选入口 | — | [common_object.h](../modern/game/common_object.h)、[common_lifetime.h](../modern/game/common_lifetime.h)、[common_conversion.h](../modern/game/common_conversion.h)、[techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)、[common_combat.h](../modern/game/common_combat.h)、[common_orders.h](../modern/game/common_orders.h)、[common_contract.h](../modern/game/common_contract.h)、[common_house.h](../modern/game/common_house.h)、[common_relations.h](../modern/game/common_relations.h)、[common_counts.h](../modern/game/common_counts.h)、[common_space.h](../modern/game/common_space.h)、[common_economy.h](../modern/game/common_economy.h)、[common_production.h](../modern/game/common_production.h)、[common_super.h](../modern/game/common_super.h)、[common_input.h](../modern/game/common_input.h)、[common_presentation.h](../modern/game/common_presentation.h)、[common_draw.h](../modern/game/common_draw.h)、[common_scenario.h](../modern/game/common_scenario.h)、[common_sync.h](../modern/game/common_sync.h)、[simulation_api.h](../modern/game/extensions/simulation_api.h)
[D031](../modern/EXTENSION-PORTING.md?plain=1#L155) | EXTENSION-PORTING.md | 5.1 服务、生命周期与兼容 | `YR_Extension_Services` | [extension.h](../modern/game/extensions/extension.h)
[D032](../modern/EXTENSION-PORTING.md?plain=1#L223) | EXTENSION-PORTING.md | 7.1 两边独立查询应得到的共同结论 | `YR::Common::Combat::SetHealth`、`yr.techno.reader`、`yr.simulation.v1` | [common_combat.h](../modern/game/common_combat.h)、[techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)、[simulation_api.h](../modern/game/extensions/simulation_api.h)
[D033](../modern/EXTENSION-PORTING.md?plain=1#L233) | EXTENSION-PORTING.md | 7.2 两边会怎样分工 | `YR::Common::Combat::SetHealth` | —
[D034](../modern/EXTENSION-WORK.md?plain=1#L39) | EXTENSION-WORK.md | 查重索引 | `yr.production.queue`、`yr.production.dispatch`、`yr.display.factory_bars`、`yr.production.progress`、`yr.construction.providers`、`yr.construction.extra_providers`、`yr.construction.range`、`yr.construction.site`、`yr.construction.core`、`Phobos.AirportExit`、`Phobos.TeamLoad`、`Kaleidoscope.CarryallBoarding`、`Phobos.HUD`、`Kaleidoscope.HUD`、`yr.techno.reader`、`yr.simulation.v1` | [common_combat.h](../modern/game/common_combat.h)、[techno_ref_api.h](../modern/game/extensions/techno_ref_api.h)、[queue_policy.h](../modern/game/extensions/queue_policy.h)、[production_dispatch.h](../modern/game/extensions/production_dispatch.h)、[factory_bars.h](../modern/game/extensions/factory_bars.h)、[placing_api.h](../modern/game/extensions/placing_api.h)、[airport_exit.h](../modern/game/extensions/airport_exit.h)、[team_load_api.h](../modern/game/extensions/team_load_api.h)、[companion_ui.h](../modern/game/extensions/companion_ui.h)、[simulation_api.h](../modern/game/extensions/simulation_api.h)
[D035](../modern/PHOBOS-EXTENSION.md?plain=1#L11) | PHOBOS-EXTENSION.md | 范围和分工 | `YR_Extension_Query` | —
[D036](../modern/PHOBOS-EXTENSION.md?plain=1#L45) | PHOBOS-EXTENSION.md | P04 第一批 · 离线类型规则与短期引用 | `yr.techno.reader`、`YR::Common::Reference`、`YR_TECHNO_OK`、`Phobos.TechnoPolicy`、`PH_SELECTED_ART`、`YR::Common::TypeKey` | —
[D037](../modern/PHOBOS-EXTENSION.md?plain=1#L54) | PHOBOS-EXTENSION.md | P04 第二批 · 保存开局规则与同步检查 | `Phobos.TechnoPolicy`、`yr.simulation.v1` | [simulation_api.h](../modern/game/extensions/simulation_api.h)
[D038](../modern/PHOBOS-EXTENSION.md?plain=1#L72) | PHOBOS-EXTENSION.md | 万花镜双向联动与后续移植 | `Phobos.Tooltips`、`Phobos.CameoOrder`、`Phobos.SelectedDisplay`、`Phobos.SWSidebar`、`Phobos.HUD`、`yr.text_action`、`Kaleidoscope.HUD`、`yr.cinema`、`yr.sidebar.yard_skin` | —
[D039](../modern/PHOBOS-EXTENSION.md?plain=1#L104) | PHOBOS-EXTENSION.md | 2026-12-16 · P02 和仓库拆分 | `Phobos.Tooltips` | —
[D040](../modern/PHOBOS-EXTENSION.md?plain=1#L118) | PHOBOS-EXTENSION.md | P00 与 P01 使用方法 | — | [extension.h](../modern/game/extensions/extension.h)
[D041](../modern/PHOBOS-EXTENSION.md?plain=1#L186) | PHOBOS-EXTENSION.md | P02 侧栏与超武计时器 | `YR_DisplayExtrasV2` | —
[D042](../modern/PHOBOS-EXTENSION.md?plain=1#L247) | PHOBOS-EXTENSION.md | P05 整数变量 | `Phobos.MapVariables`、`Phobos.TechnoPolicy` | [map_variables.h](../modern/game/extensions/map_variables.h)
[D043](../modern/PHOBOS-EXTENSION.md?plain=1#L256) | PHOBOS-EXTENSION.md | P05 通用脚本与地图动作 | `Phobos.TeamOrders`、`Phobos.TeamLoad`、`Phobos.MapActions` | —
[D044](../modern/PHOBOS-EXTENSION.md?plain=1#L268) | PHOBOS-EXTENSION.md | P05 超时空、维修与流程控制 | `Phobos.TeamChrono`、`Phobos.TeamRepair`、`Phobos.TeamFlow` | —
[D045](../modern/PHOBOS-EXTENSION.md?plain=1#L279) | PHOBOS-EXTENSION.md | P05 攻击、移动与目标选择 | `Phobos.TeamCombat` | —
[D046](../modern/PHOBOS-EXTENSION.md?plain=1#L290) | PHOBOS-EXTENSION.md | P05 工程师突袭 | `Phobos.TeamRaid` | —
[D047](../modern/PHOBOS-EXTENSION.md?plain=1#L301) | PHOBOS-EXTENSION.md | P05 AI 触发条件与科技线路 | `Phobos.AIConditions` | —
[D048](../modern/PHOBOS-EXTENSION.md?plain=1#L314) | PHOBOS-EXTENSION.md | P05 所属方与单元格事件 | `Phobos.MapEvents` | —
[D049](../modern/PHOBOS-EXTENSION.md?plain=1#L323) | PHOBOS-EXTENSION.md | P05 地图发射超武 | `Phobos.MapStrike` | —
[D050](../modern/PHOBOS-EXTENSION.md?plain=1#L333) | PHOBOS-EXTENSION.md | P05 所属方动作 | `Phobos.HouseActions` | —
[D051](../modern/PHOBOS-EXTENSION.md?plain=1#L340) | PHOBOS-EXTENSION.md | P05 地图存档与任务计时器 | `Phobos.Mission` | —
[D052](../modern/PHOBOS-EXTENSION.md?plain=1#L348) | PHOBOS-EXTENSION.md | P05 死亡掉箱 | `Phobos.DropCrate` | —
[D053](../modern/PHOBOS-EXTENSION.md?plain=1#L356) | PHOBOS-EXTENSION.md | P05 地图横幅 | `Phobos.Banner` | —
[D054](../modern/PHOBOS-EXTENSION.md?plain=1#L363) | PHOBOS-EXTENSION.md | P06 建造限制组 | `Phobos.BuildLimits` | —
[D055](../modern/PHOBOS-EXTENSION.md?plain=1#L373) | PHOBOS-EXTENSION.md | P06 受控基地车部署 | `Phobos.TechnoPolicy` | —
[D056](../modern/PHOBOS-EXTENSION.md?plain=1#L380) | PHOBOS-EXTENSION.md | P06 建筑邻接 | `Phobos.Adjacency`、`yr.construction.providers` | —
[D057](../modern/PHOBOS-EXTENSION.md?plain=1#L390) | PHOBOS-EXTENSION.md | P06 建筑放置自动让路 | `Phobos.ExtendedBuildingPlacing`、`PhobosPlacingV1.schedule`、`PhobosPlacingV1.assign`、`PhobosPlacingAutoV1.decide`、`PhobosPlacingAutoV1` | [placing_api.h](../modern/game/extensions/placing_api.h)
[D058](../modern/PHOBOS-EXTENSION.md?plain=1#L402) | PHOBOS-EXTENSION.md | P06 建筑生产进度 | `yr.display.factory_bars`、`yr.production.progress` | —
[D059](../modern/PHOBOS-EXTENSION.md?plain=1#L412) | PHOBOS-EXTENSION.md | P08 弹头不可击杀 | `Phobos.TechnoPolicy` | —
[D060](../modern/PHOBOS-EXTENSION.md?plain=1#L420) | PHOBOS-EXTENSION.md | P08 攻击移动忽略武器检查 | `Phobos.TechnoPolicy` | —
[D061](../modern/PHOBOS-EXTENSION.md?plain=1#L440) | PHOBOS-EXTENSION.md | P08 混乱目标筛选 | `Phobos.TechnoPolicy` | —
[D062](../modern/PHOBOS-EXTENSION.md?plain=1#L452) | PHOBOS-EXTENSION.md | P08 随机地图箱仅陆地 | `Phobos.TechnoPolicy` | —
[D063](../modern/PHOBOS-EXTENSION.md?plain=1#L462) | PHOBOS-EXTENSION.md | P08 基地回血不散开 | `Phobos.TechnoPolicy` | —
[D064](../modern/PHOBOS-EXTENSION.md?plain=1#L472) | PHOBOS-EXTENSION.md | P08 免费 MCV 与车辆箱上限 | `Phobos.TechnoPolicy`、`PhobosCrateOptionsV1` | —
[D065](../modern/PHOBOS-EXTENSION.md?plain=1#L482) | PHOBOS-EXTENSION.md | P08 连发无延迟 | `Phobos.TechnoPolicy` | —
[D066](../modern/PHOBOS-EXTENSION.md?plain=1#L490) | PHOBOS-EXTENSION.md | P08 计时器暂停 | `Phobos.TechnoPolicy` | —
[D067](../modern/PHOBOS-EXTENSION.md?plain=1#L500) | PHOBOS-EXTENSION.md | P08 建筑路径点 | `Phobos.TechnoPolicy` | —
[D068](../modern/PHOBOS-EXTENSION.md?plain=1#L510) | PHOBOS-EXTENSION.md | P08 单位箱重抽概率 | `Phobos.TechnoPolicy`、`YR_SidebarConfigV2`、`PhobosCrateRerollV1` | —
[D069](../modern/PHOBOS-EXTENSION.md?plain=1#L522) | PHOBOS-EXTENSION.md | P08 邻近墙体伤害 | `Phobos.TechnoPolicy`、`YR_SidebarConfigV2`、`PhobosWallDamageV1` | —
[D070](../modern/PHOBOS-EXTENSION.md?plain=1#L532) | PHOBOS-EXTENSION.md | P08 工程师修复 | `Phobos.TechnoPolicy`、`YR_SidebarConfigV2`、`PhobosEngineerRepairV1` | —
[D071](../modern/PHOBOS-EXTENSION.md?plain=1#L542) | PHOBOS-EXTENSION.md | P08 自伤放行 | `Phobos.TechnoPolicy` | —
[D072](../modern/PHOBOS-EXTENSION.md?plain=1#L552) | PHOBOS-EXTENSION.md | P08 飞机开火保留乘客 | `Phobos.TechnoPolicy` | —
[D073](../modern/PHOBOS-EXTENSION.md?plain=1#L562) | PHOBOS-EXTENSION.md | P08 基地中心忽略类型 | `Phobos.TechnoPolicy` | —
[D074](../modern/PHOBOS-EXTENSION.md?plain=1#L572) | PHOBOS-EXTENSION.md | P08 禁用目标选择提前返回 | `Phobos.TechnoPolicy` | —
[D075](../modern/PHOBOS-EXTENSION.md?plain=1#L644) | PHOBOS-EXTENSION.md | P05 编号清单 | — | [yard_skin.h](../modern/game/extensions/yard_skin.h)
[D076](../modern/README.md?plain=1#L83) | README.md | Native x64 extension host | `YR_Extension_Services`、`YR_Extension_Query` | [extension.h](../modern/game/extensions/extension.h)
