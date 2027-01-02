// SPDX-License-Identifier: GPL-3.0-or-later
// Links the real host, INI parser and credit display without loading a scenario.
#include "always.h"
#include "geometry.h"
#include "_map.h"
#include "map.h"
#include "cell.h"
#include "ccini.h"
#include "credits.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "rules.h"
#include "_rules.h"
#include "scenario.h"
#include "xstraw.h"
#include "game/extensions/extension_host.h"
#include "game/extensions/rule_views.h"
#include "game/extensions/phase3_rules.h"
#include "game/extensions/optional_policies.h"
#include "game/extensions/service_lookup.h"
#include "game/extensions/sw_sidebar_api.h"
#include "game/extensions/selected_display_api.h"
#include "game/extensions/factory_overlay.h"
#include "game/extensions/cameo_order.h"
#include "game/extensions/tooltip_api.h"
#include "game/extensions/tooltip_ui.h"
#include "game/extensions/extension_sidebar.h"
#include "super.h"
#include "suprtype.h"
#include "unit.h"
#include "temporal.h"
#include "unittype.h"
#include "builtype.h"
#include "factory.h"
#include "mouse.h"
#include "game/scroll_cursor.h"
extern FacingType Facing_Between_Points(Point2D const&,Point2D const&);
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

extern CCINIClass UIMDINI, RA2MDINI;
#include "extensions/protocol_grid.h"
namespace {
void Verify(bool ok, const char* message)
{
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", message);
    std::fflush(stdout);
    if (!ok) std::exit(1);
}
}

#include "pcx_backdrop_check.inc"
#include "limbo_kill_check.inc"
void testProtocolGrid()
{
    static_assert(protocol_grid::Seconds(0,15)==0 && protocol_grid::Seconds(1,15)==1);
    static_assert(protocol_grid::Seconds(6750,15)==450 && protocol_grid::Seconds(61,60)==2);
    static_assert(protocol_grid::Seconds(15,0)==1 && protocol_grid::Seconds(2147483647,1)==2147483647);
    using protocol_grid::Layout;
    using protocol_grid::make;
    const auto check=[](bool ok){ Verify(ok,"protocol panel hit test"); };
    auto hitCell = [](const Layout& l, const protocol_grid::Cell& c) { return l.hit(c.x + c.w / 2, c.y + c.h / 2); };

    Layout lo = make(5000, 5000, 8000, 6000, 0, -1, -7, 1);
    check(lo.cols == 1 && lo.rows == 1 && lo.count == 1 && lo.pages == 1 && lo.page == 0);
    Layout hi = make(5000, 5000, 8000, 6000, 99, 99, 9999, 100);
    int hcap = hi.cols * hi.rows;
    check(hi.cols == 8 && hi.rows == 6 && hi.count == 100);
    check(hi.pages == (100 + hcap - 1) / hcap && hi.page == hi.pages - 1);

    Layout full = make(0, 0, 8000, 6000, 8, 6, 0, 31);
    Layout tiny = make(0, 0, 320, 200, 8, 6, 0, 31);
    check(full.cols == 8 && full.rows == 6);
    check(tiny.cols >= 1 && tiny.cols <= 8 && tiny.rows >= 1 && tiny.rows <= 6);
    check(tiny.cols < full.cols || tiny.rows < full.rows);
    check(tiny.body.x >= 0 && tiny.body.y >= 0 && tiny.body.x + tiny.body.w <= 320 && tiny.body.y + tiny.body.h <= 200);

    Layout a = make(40, 30, 1200, 900, 4, 3, 1, 31);
    Layout b = make(140, 130, 1200, 900, 4, 3, 1, 31);
    check(a.cols == b.cols && a.rows == b.rows && a.pages == b.pages && a.page == 1 && a.pages >= 2);
    check(b.body.x - a.body.x == 100 && b.body.y - a.body.y == 100);
    check(b.prev.x - a.prev.x == 100 && b.next.y - a.next.y == 100 && b.close.x - a.close.x == 100);
    protocol_grid::Cell a0 = a.item(0), b0 = b.item(0);
    check(b0.x - a0.x == 100 && b0.y - a0.y == 100 && b0.w == a0.w && b0.h == a0.h);
    int lf = a.body.x - 40, rt = 1240 - (a.body.x + a.body.w);
    int tp = a.body.y - 30, bt = 930 - (a.body.y + a.body.h);
    check(lf >= 0 && rt >= 0 && tp >= 0 && bt >= 0);
    check(lf - rt <= 1 && rt - lf <= 1 && tp - bt <= 1 && bt - tp <= 1);

    int cap = a.cols * a.rows, rem = a.count - a.page * cap;
    if (rem > cap) rem = cap;
    check(rem > 0);
    for (int i = 0; i < rem; ++i) {
        protocol_grid::Cell c = a.item(i);
        int hx = c.x + c.w / 2, hy = c.y + c.h / 2;
        check(c.w > 0 && c.h > 0 && a.hit(hx, hy) == a.page * cap + i);
        check(b.hit(hx + 100, hy + 100) == a.hit(hx, hy));
    }
    check(hitCell(a, a.prev) == -3 && hitCell(a, a.next) == -4 && hitCell(a, a.close) == -5);
    check(a.hit(39, 29) == -1 && a.hit(100000, 100000) == -1);

    Layout last = make(2000, 1500, 1200, 900, 4, 3, 999, 31);
    Layout same = make(2000, 1500, 1200, 900, 4, 3, 0, 31);
    int lcap = last.cols * last.rows, lrem = last.count - last.page * lcap;
    check(last.page == last.pages - 1 && lrem > 0 && lrem < lcap);
    protocol_grid::Cell blank = same.item(lrem);
    check(hitCell(last, blank) == -2);

    Layout mx = make(0, 0, 1920, 1080, 8, 6, 4096, 4096);
    int mcap = mx.cols * mx.rows;
    check(mx.count == 4096 && mx.page == mx.pages - 1 && mx.pages == (4096 + mcap - 1) / mcap);
}
#include "yard_ui_check.inc"
#include "manual_policy_check.inc"
#include "map_trigger_check.inc"
#include "map_events_check.inc"
#include "map_actions_check.inc"
#include "map_strike_check.inc"
#include "house_actions_check.inc"
#include "mission_actions_check.inc"
#include "drop_crate_check.inc"
#include "banner_check.inc"
#include "build_limits_check.inc"
#include "team_orders_check.inc"
#include "team_load_check.inc"
#include "team_flow_check.inc"
#include "team_masks_check.inc"
#include "team_combat_orders_check.inc"
#include "team_repair_check.inc"
#include "team_chrono_check.inc"
#include "team_raid_orders_check.inc"
#include "condition_values_check.inc"
#include "tech_routes_check.inc"
#include "ai_conditions_check.inc"
#include "script_lists_check.inc"
#include "map_rules_check.inc"
#include "adjacency_check.inc"
#include "yrpp_placement_check.inc"
#include "placing_check.inc"
#include "techno_ref_check.inc"
#include "simulation_bridge_check.inc"
#include "factory_overlay_check.inc"
#include "yrpp_read_check.inc"
#include "game/extensions/directional_hit.h"
#include "phase6_host_check.inc"

// Optional fixture diagnostics. Keep the original exception and exit code.
static LONG CALLBACK TraceAccess(EXCEPTION_POINTERS* info) {
    const auto* record=info->ExceptionRecord;
    if (record->ExceptionCode!=EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    static bool entered=false;
    if (entered) return EXCEPTION_CONTINUE_SEARCH;
    entered=true;
    auto report=[](void* pc) {
        HMODULE image{};
        char path[MAX_PATH]{};
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,static_cast<const char*>(pc),&image) &&
            GetModuleFileNameA(image,path,MAX_PATH))
            std::fprintf(stderr,"frame %s +%llx\n",path,uintptr_t(pc)-uintptr_t(image));
    };
    std::fprintf(stderr,"access %llu at %llx\n",record->ExceptionInformation[0],record->ExceptionInformation[1]);
    report(record->ExceptionAddress);
    void* stack[28]{};
    const auto count=CaptureStackBackTrace(0,28,stack,nullptr);
    for (unsigned i=0;i<count;++i) report(stack[i]);
    std::fflush(stderr);
    return EXCEPTION_CONTINUE_SEARCH;
}
int wmain(int argc, wchar_t** argv)
{
    // Edge scrolling still uses the independent directional Move/NoMove family.
    const Point2D directions[]={{0,-100},{100,-100},{100,0},{100,100},
        {0,100},{-100,100},{-100,0},{-100,-100}};
    for (int direction=FACING_FIRST;direction<FACING_COUNT;++direction) {
        Verify(Facing_Between_Points(Point2D(0,0),directions[direction])==FacingType(direction),
            "screen vector preserves edge scroll direction");
        Verify(MouseClass::Stock_Cursor(int(MOUSE_N)+direction).Frame==direction+2 &&
            MouseClass::Stock_Cursor(int(MOUSE_NO_N)+direction).Frame==direction+10,
            "edge scroll cursor stock frame bindings");
    }
    // All four-edge combinations, including small maps with opposing edges.
    constexpr int coastFrames[] = {385,386,388,387,390,385,389,385,
                                   392,393,385,385,391,385,385,385};
    for (unsigned blocked=0;blocked<16;++blocked) {
        const auto cursor=GameInput::CoastCursor(blocked);
        const auto shape=MouseClass::Stock_Cursor(int(cursor));
        Verify(int(cursor)==61+coastFrames[blocked]-385 && shape.Frame==coastFrames[blocked],
            "right drag selects Scroll by available map directions");
        Verify(shape.Mini==-1 && shape.MiniCount==-1 && shape.Count==1 && shape.Rate==0 &&
            shape.X==12345 && shape.Y==12345,"stock coasting artwork is full-size and centered");
    }
    if (std::getenv("YR_P6_DIAG")) AddVectoredExceptionHandler(1,TraceAccess);
    CheckPcxBackdrop();
    CheckLimboKillPlan();
    testProtocolGrid();
    const bool yrpp = argc == 4 && !std::wcscmp(argv[1], L"--yrpp-s1");
    const bool phase6=argc==4 && !std::wcscmp(argv[1],L"--phase6");
    const bool autoload=argc==2 && !std::wcscmp(argv[1],L"--autoload");
    Verify(phase6 || yrpp || argc == 2 || argc == 3, "expected DLL and optional WoD uimd.ini");
    std::string text = "[Sidebar]\nCreditsIndicator.MaxStep=60\nPowerDelta.Show=yes\n"
        "PowerDelta.ConditionYellow=75%\nPowerDelta.ConditionRed=100%\nWeedsCounter.Show=no\nHarvesterCounter.Show=yes\nProducingProgress.Show=yes\n";
    if (argc == 3) {
        std::ifstream input(std::filesystem::path(argv[2]), std::ios::binary);
        Verify(bool(input), "open WoD uimd.ini");
        text.assign(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
    }
    BufferStraw source(text.data(), int(text.size()));
    Verify(UIMDINI.Load(source, false) && UIMDINI.Get_Int("Sidebar", "CreditsIndicator.MaxStep") == 60,
        "native INI parsed credit step 60");

    CCINIClass config;
    RuleINI = &config;
    config.Put_String("AudioVisual", "SuperWeaponTimer.Percentage", "yes");
    config.Put_String("P2B", "ShowTimer.Percentage", "no");
    config.Put_String("P2B", "ShowTimer.Priority", "12");
    config.Put_String("P2C", "ShowTimer.Priority", "12");
    config.Put_String("P2MINE", "Harvester.Counted", "yes");
    RulesClass rules;
    Rule = &rules;
    ScenarioClass scenario;
    Scen = &scenario;
    HouseTypeClass country("TESTHOUSE");
    HouseClass player(&country);
    PlayerPtr = &player;
    player.Credits = 5000;
    CreditClass credits;
    credits.AI(false);
    Verify(credits.Current == 143, "no plugin uses native credit step");
    auto& module = GameExtensions::GameModule();
    if (autoload) {
        module.Load_Configured();
        Verify(module.FindService("Phobos.SelectedDisplay",1,1) && module.FindService("Kaleidoscope.HUD",1,1),
            "EXE-local autoload registers both real independent extensions");
        module.Stop();
        Verify(!module.FindService("Phobos.SelectedDisplay",1,1) && !module.FindService("Kaleidoscope.HUD",1,1),
            "autoload unload revokes both providers");
        RuleINI=nullptr;
        return 0;
    }
    if (phase6) {
        Verify(!_wputenv_s(L"YR_X64_AUTOLOAD",L"0"),"isolate explicit official loading matrix");
        const bool passed=OfficialMatrix(player,config,argv[2],argv[3]);
        // Spawn::Enable is process-wide. Run the launcher fixture last.
        Verify(!_wputenv_s(L"YR_X64_EXTENSION",argv[2]) && !_wputenv_s(L"YR_X64_EXTENSIONS",argv[3]),
            "select official DLLs for local replay rules");
        module.Load_Configured();
        Verify(module.FindService(YR_RANGE_POLICY_SERVICE,1,1)!=nullptr,"replay provider present");
        YR::Spawn::Enable();
        const_cast<YR::Spawn::Config*>(YR::Spawn::Current())->recordReplay=true;
        CheckAdjacency(player);
        module.Stop();
        RuleINI=nullptr;
        return passed ? 0 : 1;
    }
    if (yrpp) {
        YRppCheck::Run(player, argv[2], argv[3]);
        RuleINI = nullptr;
        return 0;
    }
    Verify(_wputenv_s(L"YR_X64_EXTENSION", argv[1]) == 0, "select native DLL");
    module.Load_Configured();
    Verify(module.FindService("Phobos.SelectedDisplay", 1, 1) &&
        module.FindService("Phobos.SWSidebar", 1, 1) && module.FindService("Phobos.HUD", 1, 1),
        "native HUD services available");
    if (argc == 3) {
        const auto view = GameExtensions::ConfigView(nullptr, "GDI");
        auto* tips = GameExtensions::Lookup<PhobosTooltipV1>("Phobos.Tooltips",1);
        Verify(tips && tips->configure && tips->format, "native tooltip ABI");
        PhobosTipOptions style{};
        tips->configure(&view,&style);
        Verify(style.enabled && style.anchored && style.descriptions && !wcscmp(style.cost,L"$") &&
            !wcscmp(style.time,L"\u231a"), "WoD extended tooltip settings and fallback labels");
        PhobosSWOptionsV1 bar{};
        auto* specials = static_cast<const PhobosSWBarV1*>(module.FindService("Phobos.SWSidebar",1,sizeof(PhobosSWBarV1)));
        Verify(specials && specials->configure, "super sidebar ABI");
        specials->configure(&view,&bar);
        Verify(bar.enabled && bar.interval == 20 && bar.offset == 5 && bar.height == 50 && bar.rows == 14 &&
            bar.columns == 3, "WoD super sidebar options");
        PhobosSelectedOptions selected{};
        auto* selection = static_cast<const PhobosSelectedV1*>(module.FindService("Phobos.SelectedDisplay",1,sizeof(PhobosSelectedV1)));
        Verify(selection && selection->configure, "selection ABI");
        selection->configure(&view,&selected);
        Verify(!_stricmp(selected.protocol,"WDPROT.SHP") && !_stricmp(selected.protocolPalette,"WDPROT.PAL"),
            "WoD protocol art configured");
    }
    credits.Current = 0;
    credits.AI(false);
    Verify(credits.Current == 60 && player.Credits == 5000 && module.Inputs() == (YR_UI_POWER | YR_UI_CREDITS | YR_UI_HARVEST | YR_UI_PROGRESS),
        "game credit AI and sidebar flags read through DLL, simulation funds unchanged");
    bool changed = false;
    const auto& labels = module.Labels({400, 300, 0, 1, 0}, false, changed);
    Verify(changed && labels.power.rgb == 0xffff00 && !wcscmp(labels.power.text, L"\u26a1+100") &&
        !labels.weeds.text[0], "WoD thresholds and power text");
    credits.AI(true);
    Verify(credits.Current == 5000, "forced refresh bypasses animation");
    player.Credits = 0;
    credits.AI(false);
    Verify(credits.Current == 4940 && !credits.IsUp, "decreasing uses same limit");
    UIMDINI.Put_String("Sidebar", "CreditsIndicator.Smooth", "no");
    UIMDINI.Put_String("Sidebar", "CreditsIndicator.MaxStep", "0");
    module.InvalidateSidebar();
    credits.AI(false);
    Verify(credits.Current == 0, "reload changes credit animation");
    using namespace GameExtensions;
    {
        UnitTypeClass alpha("P3ALPHA"), beta("P3BETA");
        SuperWeaponTypeClass special("P3SPECIAL");
        config.Put_String("P3ALPHA","CameoPriority","2");
        config.Put_String("P3SPECIAL","CameoPriority","3");
        CCINIClass map;
        map.Put_String("P3ALPHA","CameoPriority","-1");
        map.Put_String("P3SPECIAL","CameoPriority","0");
        ConfigureScenarioDisplay(&map);
        Verify(CameoOrder::Priority(alpha,beta,0) > 0 && !CameoOrder::Priority(special,beta,0),
            "map changes and clears cameo priorities");
        ClearScenarioDisplay();
        Verify(!CameoOrder::Priority(alpha,beta,0), "scenario clear drops ordering");
        RestoreScenarioDisplay(nullptr);
        Verify(CameoOrder::Priority(alpha,beta,0) < 0 && CameoOrder::Priority(special,alpha,0) < 0,
            "restore rebuilds rules priorities for units and specials");
        ClearScenarioDisplay();
    }
    {
        SuperWeaponTypeClass a("P2A"), b("P2B"), c("P2C");
        SuperClass first(&a, &player), second(&b, &player), third(&c, &player);
        ShowTimers.Add(&first);
        ShowTimers.Add(&second);
        ShowTimers.Add(&third);
        Verify(PrepareTimers(player) && TimerIndex(0) == 1 && TimerIndex(1) == 2 && TimerIndex(2) == 0 &&
            !TimerPercentage(0) && TimerPercentage(1) && !wcscmp(TimerText(1, 75, 100), L"25.00%") &&
            ShowTimers[0] == &first, "stable local priority, per-type percentage override and original save order");
        ShowTimers.Delete(&second);
        ShowTimers.Add(&second);
        TimersChanged();
        Verify(PrepareTimers(player) && TimerIndex(0) == 1 && TimerPercentage(0) && !TimerPercentage(1),
            "timer list invalidation at unchanged size");
    }
    {
        UnitTypeClass mine("P2MINE");
        BuildingTypeClass dock("P2REF");
        mine.Dock.Add(&dock);
        UnitClass unit;
        unit.Class = &mine;
        unit.House = &player;
        unit.Strength = 100;
        unit.CurrentMission = MISSION_HARVEST;
        unit.IsUseless = false;
        unit.IsInLimbo = false;
        // Find_Entry caches the caller's pointer. Seed it with the same
        // address but another section to reproduce pooled type ID reuse.
        char prior[24];
        strcpy_s(prior, mine.Name());
        mine.IniName = "P2B";
        Verify(config.Get_Int(mine.Name(), "ShowTimer.Priority", 0) == 12, "seed previous section");
        mine.IniName = prior;
        Placed(player, unit);
        Placed(player, unit);
        RefreshHarvesters(player);
        Verify(wcsstr(HarvesterLabel().text, L"0/1") != nullptr, "one placed miner without dock");
        player.ABQuantity.Increment(dock.Fetch_Heap_ID());
        ++Frame;
        RefreshHarvesters(player);
        Verify(wcsstr(HarvesterLabel().text, L"1/1") != nullptr, "active miner with owned dock");
        unit.Deactivated = true;
        ++Frame;
        RefreshHarvesters(player);
        Verify(wcsstr(HarvesterLabel().text, L"0/1") != nullptr, "disabled miner is idle");
        unit.Deactivated = false;
        unit.IsUseless = true;
        ++Frame;
        RefreshHarvesters(player);
        Verify(wcsstr(HarvesterLabel().text, L"0/1") != nullptr, "idle on harvest mission");
        unit.IsInLimbo = true;
        unit.IsInTransport = true;
        ResetDisplay();
        RefreshHarvesters(player);
        Verify(wcsstr(HarvesterLabel().text, L"0/1") != nullptr, "restore retains transported miner");
        HouseClass other(&country);
        unit.Set_Owner(&other);
        RefreshHarvesters(player);
        Verify(wcsstr(HarvesterLabel().text, L"0/0") != nullptr, "transfer removes transported miner");
        unit.Set_Owner(&player);
        RefreshHarvesters(player);
        Verify(wcsstr(HarvesterLabel().text, L"0/1") != nullptr, "transfer back restores transported miner");
        Removed(player, unit);
        RefreshHarvesters(player);
        Verify(wcsstr(HarvesterLabel().text, L"0/0") != nullptr, "miner removed");
        player.ABQuantity.Decrement(dock.Fetch_Heap_ID());
        unit.IsInTransport = false;
        FactoryClass order;
        order.Set(unit);
        YR_TabV2 tabs[4]{{10},{10},{10},{10}};
        player.AircraftFactory = &order;
        Verify(UpdateTabs(player, tabs, true) && tabs[3].frame == 9 && tabs[2].frame == -1 &&
            !UpdateTabs(player, tabs, false), "aircraft fallback and unchanged tab");
        player.AircraftFactory = nullptr;
        player.Primary_ForDefenses = &order;
        Verify(UpdateTabs(player, tabs, false) && tabs[3].frame == -1 && tabs[1].frame == 9,
            "defense and vehicle tabs are independent");
        player.Primary_ForDefenses = nullptr;
        Verify(order.Completed() && UpdateTabs(player, tabs, false) && tabs[1].frame == -1,
            "delivery clears tab");
        unit.House = nullptr;
        unit.Class = nullptr;
    }
    CheckYardRows();
    CheckYardUI(player);
    CheckManualPolicy(player);
    CheckCrateOptionsPolicy();
    CheckCrateRerollPolicy();
    CheckBerzerkPolicy();
    CheckWarheadPolicy();
    CheckAnimRemap(player);
    CheckWeaponPolicy();
    CheckTimerPolicy();
    CheckBuildingWaypointsPolicy(player);
    CheckAdjacentWallPolicy();
    CheckEngineerPolicy(player);
    CheckTargetingOptionsPolicy();
    CheckCombatTargetingPolicy();
    CheckFacilityPowerPolicy();
    CheckCloningPowerPolicy();
    CheckPowerPlantDamagePolicy();
    CheckRoundOnePolicy();
    CheckMapRules(player);
    CheckAdjacency(player);
    PlacementComparison::Run();
    CheckPlacingOrders(player);
    CheckFactoryOverlay();
    if (argc == 3) {
        const auto directory=std::filesystem::path(argv[2]).parent_path();
        CheckWoDPolicy(directory);
        CheckWoDRaids(directory);
    }
    Verify(module.FindService(YR_TECHNO_READER_SERVICE,1,sizeof(YR_TechnoReaderV1)) == TechnoRefs::Reader(),
        "engine reference reader published alongside extension services");
    CheckTechnoRef(player);
    Verify(module.FindService(YR_SIMULATION_SERVICE,1,sizeof(YR_SimulationV1)) == SimulationBridge::Service(),
        "simulation API published");
    Verify(module.FindService(YR_EFFECT_COMMANDS_SERVICE,1,sizeof(YR_EffectCommandsV1)) == SimulationBridge::Effects() &&
        module.FindService(YR_SCENARIO_VARIABLES_SERVICE,1,sizeof(YR_ScenarioVariablesV1)) == SimulationBridge::Variables() &&
        module.FindService(YR_SCENARIO_VARIABLES_SERVICE,1,sizeof(YR_ScenarioUpsertV1)) == SimulationBridge::Variables() &&
        !module.FindService(YR_SCENARIO_VARIABLES_SERVICE,1,sizeof(YR_ScenarioUpsertV1)+1) &&
        module.FindService(YR_TECHNO_READER_SERVICE,1,offsetof(YR_TechnoReaderV1,read_effect_summary)) == TechnoRefs::Reader() &&
        !module.FindService(YR_TECHNO_READER_SERVICE,1,sizeof(YR_TechnoReaderV1)+1),
        "scenario commands and compatible techno reader prefix published");
    CheckSimulationBridge(player);
    ResetDisplay();
    RuleINI = nullptr;
    module.Stop();
    Verify(!Tips::Available() && !CameoOrder::Available(), "release clears tooltip and sorting services");
    Verify(!GameExtensions::Phase3Rules::HasLimboKill(),"service disappearance disables kill launch capability");
    Verify(!GameExtensions::Lookup<PhobosPlacingV1>(PH_PLACING_SERVICE,1),"evacuation released on unload");
    Verify(!GameExtensions::Lookup<PhobosAdjacencyV1>(PH_ADJACENCY_SERVICE,1),"adjacency released on unload");
    Verify(!module.FindService("Phobos.SelectedDisplay",1,1), "native HUD services released");
    Verify(!GameExtensions::TechnoPolicy::Available() &&
        !GameExtensions::TechnoFeatures(PH_ALLOW_DEPLOY_CONTROLLED_MCV) &&
        !GameExtensions::TechnoFeatures(PH_BUILDING_WAYPOINTS) &&
        GameExtensions::TechnoPolicy::BerzerkTargeting() == 15,
        "techno policy features released on unload");
    player.Credits = 5000;
    credits.AI(false);
    Verify(credits.Current == 143, "stop restores native display");
    PlayerPtr = nullptr;
    return 0;
}
