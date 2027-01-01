// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "extension_sidebar.h"
#if defined(YR_X64_DX11)
#include "game/vector_font.h"
#endif
#include "extension_ui.h"
#include "game/extensions/yard_ui.h"
#include "observer_sidebar.h"
#include "sea_coverage.h"
#include "heading.h"
#include "control_session.h"
#include "cameo_order.h"
#include "collection_ui.h"
#include "tooltip_ui.h"
#include "extension_host.h"
#include "service_lookup.h"
#include "rules_session.h"
#include "voxel_lighting.h"
#include "cameo_fallback.h"
#include "../debug_log.h"
#include "scenario_display.h"
#include "techno_policy_api.h"
#include "../performance_options.h"
#include "factory_overlay.h"
#include "health_bar.h"
#include "engineer_alert.h"
#include "client_binding.h"
#include "client_presentation.h"
#include "optional_policies.h"
#include "engineer_rules.h"
#include "infantry.h"
#include "infatype.h"
#include "builtype.h"
#include "vox.h"
#include "session.h"
#include <cstdlib>
#include "globals.h"
#include "ccfile.h"
#include "game/common_house.h"
#include "ccini.h"
#include "side.h"
#include "dialog.h"
#include "dsurface.h"
#include "_surface.h"
#include "_rules.h"
#include "_map.h"
#include "map.h"
#include "stringtable.h"
#include "color.hh"
#include "unit.h"
#include "unittype.h"
#include "slavemgr.h"
#include "factory.h"
#include "super.h"
#include "suprtype.h"
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <algorithm>

extern RGBClass DAT_00B0FA1C;
extern CCINIClass RA2MDINI, UIMDINI, ArtINI;
VoxType __fastcall Vox_From_Name(char const * name);

namespace GameExtensions {
namespace {
int32_t __cdecl Read(void* context, uint32_t source, const char* section, const char* key,
    char* buffer, uint32_t size)
{
    if (!buffer || !size || size > INT_MAX) return 0;
    buffer[0] = 0;
    auto* ini = source == YR_INI_UI ? &UIMDINI : source == YR_INI_PLAYER ? &RA2MDINI :
        source == YR_INI_RULES ? RuleINI : source == YR_INI_ART ? &ArtINI :
        source == YR_INI_AI ? &AIINI :
        source == YR_INI_MAP ? ConfigView::Map(context) : nullptr;
    if (!ini) return 0;
    // Find_Entry keys its one-section cache by caller address. Neither
    // pooled type names nor strings in an unloadable DLL are permanent.
    ini->Reset();
    const int length = ini->Get_String(section, key, "", buffer, int(size));
    ini->Reset();
    return length;
}

const wchar_t* __cdecl Localize(void*, const char* key)
{
    const auto* value = StringTable::LoadString(key, nullptr, "extension_sidebar.cpp", __LINE__);
    return value && wcsncmp(value, L"MISSING:", 8) ? value : nullptr;
}

Module& Configured(const HouseClass& player)
{
    auto& module = GameModule();
    if (module.HasSidebar()) {
        const auto generation = YR::Common::Scenario().generation;
        const int side = player.Class ? int(player.Class->Side) : -1;
        if (module.NeedsSidebar(generation, side)) {
            const auto* defaults = player.Side_Defaults();
            module.ConfigureSidebar(generation, side, {defaults ? defaults->Name() : "", nullptr, Read, Localize});
        }
    }
    return module;
}

void Draw(const YR_SidebarLabelV2& label)
{
    if (!label.text[0] || label.x < -32768 || label.x > 32767 || label.y < -32768 || label.y > 32767) return;
    const int color = label.rgb == YR_TOOLTIP_RGB ? DSurface::Build_Hicolor_Pixel(DAT_00B0FA1C) :
        DSurface::Build_Hicolor_Pixel((label.rgb >> 16) & 255, (label.rgb >> 8) & 255, label.rgb & 255);
    const int align = label.alignment == YR_ALIGN_CENTER ? TPF_CENTER : label.alignment == YR_ALIGN_RIGHT ? TPF_RIGHT : 0;
    const Rect bounds = SidebarSurface->Get_Rect();
    Point2D position(SidebarSurface->Get_Width() / 2 + label.x, label.y);
#if defined(YR_X64_DX11)
    position.Y = YR::Text::CounterY(position.Y);
#endif
    Fancy_Text_Print_Wide(L"%ls", SidebarSurface, &bounds, &position, color, TBLACK,
        TextPrintType(TPF_USE_GRAD_PAL | TPF_METAL12 | align), label.text);
}
} // namespace

namespace {
struct TimerRow {
    int index;
    YR_TimerStyleV2 style;
    int left = -1, duration = -1;
    wchar_t text[24]{};
};
struct LocalDisplay {
    const HouseClass* viewer{};
    uint64_t revision{};
    std::unordered_map<const TechnoTypeClass*, bool> types;
    std::unordered_set<const TechnoClass*> miners;
    int frame = -1, active = -1, total = -1;
    YR_SidebarLabelV2 label{};
    std::vector<TimerRow> timers;
    bool timersDirty = true, rebuild = true;
    uint64_t tabsRevision{};
    bool tabsHidden{};
};
LocalDisplay ui;

// Local-only observation. The simulation and Phobos engineer repairs do not
// consume this state. Never share it between viewers, restores or DLL epochs.
struct EngineerSight {
    uint64_t revision{};
    int voice = -1;
    unsigned interval{}, last{};
    const HouseClass* viewer{};
    std::unordered_set<const TechnoClass*> sources, seen;

    void configure(const YR_SidebarConfigV2& config) {
        *this = {};
        const auto* api = Lookup<YR_EngineerRulesV1>(YR_ENGINEER_RULES_SERVICE, 1);
        if (!api || !api->configure_type || !api->resolve) return;
        YR_AlertPlanV1 alert{};
        if (Client::Alert(Policies::Tail<YR_EngineerAlertV1>(YR_ENGINEER_RULES_SERVICE),
                          config,ConfigEntryExists,alert)) {
            if (!alert.voice[0]) return;
            voice=Vox_From_Name(alert.voice);
            if (voice>=0) {
                interval=unsigned(alert.interval);
                revision=GameModule().ServiceRevision();
                return;
            }
        }
        constexpr auto section = "AudioVisual";
        constexpr auto key = "EngineerDetected.EVA";
        auto* map = ConfigView::Map(config.context);
        // An empty map value disables the inherited voice.
        if (map) map->Reset();
        const bool overrideVoice = map && map->Is_Present(section, key);
        char text[128]{};
        if (!config.read(config.context, overrideVoice ? YR_INI_MAP : YR_INI_RULES,
            section, key, text, sizeof(text))) return;
        voice = Vox_From_Name(text);
        if (voice < 0) return;
        constexpr auto delay = "EngineerDetected.Interval";
        if (config.read(config.context, YR_INI_MAP, section, delay, text, sizeof(text)) ||
            config.read(config.context, YR_INI_RULES, section, delay, text, sizeof(text)))
            interval = unsigned((std::max)(0L, std::strtol(text, nullptr, 10)));
        revision = GameModule().ServiceRevision();
    }

    void place(const HouseClass& owner, const TechnoClass& object) {
        if (&owner != viewer) return;
        const auto* type = object.Techno_Type_Class();
        if (type && type->SightRange > 0) sources.insert(&object);
    }

    void remove(const TechnoClass& object) {
        if (!viewer) return;
        sources.erase(&object);
        seen.erase(&object);
    }

    bool visible(Coord position) const {
        // The shroud also includes allies, previously explored cells and
        // scripted reveals. Only the viewer's own active sight sources count.
        // Their coordinates move continuously, sample on hostile engineer
        // cadence instead of updating a second world grid on every move.
        for (const auto* source : sources) {
            if (source->House != viewer || !source->IsActive || source->Strength <= 0 || source->IsInLimbo) continue;
            const auto* type = source->Techno_Type_Class();
            if (!type || type->SightRange <= 0) continue;
            const auto point = source->Get_Coord();
            const double dx = double(point.X) - position.X, dy = double(point.Y) - position.Y;
            const double range = double(type->SightRange) * CELL_LEPTON_W;
            if (dx * dx + dy * dy <= range * range) return true;
        }
        return false;
    }
};
EngineerSight sightings;

void Sync(const HouseClass& player, Module& module)
{
    if (ui.viewer == &player && ui.revision == module.DisplayRevision()) return;
    ui = {};
    ui.revision = module.DisplayRevision();
    ui.viewer = &player;
}

void RebuildMiners(const HouseClass& player)
{
    ui.rebuild = false;
    // One rebuild on activation or viewer/config change. Production objects
    // still in a factory have never left limbo and must not count.
    for (int i = 0; i < Technos.Count(); ++i) {
        const auto* t = Technos[i];
        if (t && t->House == &player && (!t->IsInLimbo || t->Transporter || t->IsInTransport))
            Placed(player, *t);
    }
}

bool LegacyWorking(const TechnoClass& t)
{
    if (!t.IsActive || t.Strength <= 0 || t.IsInLimbo || t.TemporalTargetingMe ||
        t.IsBeingWarpedOut() || t.Deactivated || t.IsUnderEMP()) return false;
    if (t.SlaveManager && t.SlaveManager->State != 0) return true;
    if (t.Fetch_RTTI() == RTTI_BUILDING) return t.IsPowerOnline();
    const auto* u = t.Fetch_RTTI() == RTTI_UNIT ? static_cast<const UnitClass*>(&t) : nullptr;
    const auto mission = t.Get_Mission();
    const BuildingTypeClass* required = nullptr;
    switch (mission) {
        case MISSION_UNLOAD: break;
        case MISSION_HARVEST:
            if (u && u->IsUseless) return false;
            if (u && u->HasAnyLink()) {
                auto* link = u->FUN_0065AD40(0);
                if (!link || link->Fetch_RTTI() != RTTI_BUILDING) return false;
                required = static_cast<BuildingClass*>(link)->Class;
            }
            break;
        case MISSION_ENTER:
            if (t.HasAnyLink()) {
                auto* link = t.FUN_0065AD40(0);
                if (!link || link->Fetch_RTTI() != RTTI_BUILDING) return false;
            }
            break;
        case MISSION_GUARD:
            if (!u || !u->ArchiveTarget || u->Storage.Get_Total_Amount() <= 0 ||
                !u->Locomotion || !u->Locomotion->Is_Moving()) return false;
            break;
        default: return false;
    }
    const auto& docks = t.Techno_Type_Class()->Dock;
    bool available = false, linked = !required;
    for (int i = 0; i < docks.Count(); ++i) {
        const auto* dock = docks[i];
        if (!dock) continue;
        linked |= dock == required;
        available |= t.House->ABQuantity.Peek(dock->Fetch_Heap_ID()) > 0;
        if (linked && available) return true;
    }
    return false;
}

bool Working(const TechnoClass& t)
{
    const bool legacy=LegacyWorking(t);
    const auto* api=Client::LayoutPolicy();
    if (!api || !api->working || !t.IsActive || t.Strength<=0 || t.IsInLimbo ||
        t.IsBeingWarpedOut() || !t.House || t.House!=PlayerPtr || !t.TClass) return legacy;
    uint32_t flags=0;
    if (t.IsUnderEMP()) flags|=YR_WORK_EMP;
    if (t.Deactivated) flags|=YR_WORK_DISABLED;
    if (t.TemporalTargetingMe) flags|=YR_WORK_TEMPORAL;
    if (t.SlaveManager && t.SlaveManager->State!=0) flags|=YR_WORK_SLAVES;
    if (t.HasAnyLink()) flags|=YR_WORK_LINKED;
    if (t.Fetch_RTTI()==RTTI_BUILDING) {
        flags|=YR_WORK_BUILDING;
        if (t.IsPowerOnline()) flags|=YR_WORK_POWERED;
    } else if (t.Fetch_RTTI()==RTTI_UNIT) {
        const auto& u=static_cast<const UnitClass&>(t);
        if (u.Storage.Get_Total_Amount()>0) flags|=YR_WORK_LOADED;
        if (u.Locomotion && u.Locomotion->Is_Moving()) flags|=YR_WORK_MOVING;
        if (u.ArchiveTarget) flags|=YR_WORK_RETURNING;
        if (u.IsUseless) flags|=YR_WORK_USELESS;
    }
    return Client::WorkingChoice(*api,t.TClass->Name(),int(t.Get_Mission()),flags,legacy);
}
} // namespace

bool HarvestingNow(const TechnoClass& t) noexcept
{
    return t.TClass && t.House && Working(t);
}

int EngineerAlert(const InfantryClass& infantry)
{
    auto& s = sightings;
    if (s.voice < 0 || Frame % 15 || !PlayerPtr || Session.MultiplayerObserver ||
        s.revision != GameModule().ServiceRevision() || !infantry.Class || !infantry.Class->IsEngineer) return -1;
    if (!infantry.House || !infantry.IsActive || infantry.Strength <= 0 || infantry.IsInLimbo ||
        infantry.House->Is_Ally(PlayerPtr)) {
        s.seen.erase(&infantry);
        return -1;
    }
    if (s.viewer != PlayerPtr) {
        s.sources.clear();
        s.seen.clear();
        s.viewer = PlayerPtr;
        s.last = 0;
        // Once on first eligible contact after activation, restore or viewer
        // change. Earlier placements have no event to replay. Later changes
        // use the same placement, transfer and removal events as harvesters.
        for (int i = 0; i < Technos.Count(); ++i) {
            const auto* t = Technos[i];
            if (t && t->House == PlayerPtr && !t->IsInLimbo) s.place(*PlayerPtr, *t);
        }
    }
    if (!s.visible(infantry.Get_Coord())) {
        s.seen.erase(&infantry);
        return -1;
    }
    const unsigned now = unsigned(Frame);
    if (!s.seen.insert(&infantry).second || now == s.last || now - s.last < s.interval) return -1;
    s.last = now;
    return s.voice;
}

ConfigView::ConfigView(CCINIClass* map, const char* sideName)
    : YR_SidebarConfigV2{sideName ? sideName : "", nullptr, Read, Localize}, source{map}
{
    if (map) context=&source;
}

static void ConfigurePortraits(const ConfigView& config)
{
    namespace Cards = Battle::Cameo;
    // Cache only basenames for this scenario. The rules are also available
    // when the optional per-card callback is absent or cannot be reentered.
    const auto query=[&](int type,const char* key) {
        auto art=Cards::Read(5,nullptr,type,0,false,false);
        if (*art.name) return art;
        char name[66]{};
        if (!config.read(config.context,YR_INI_MAP,"AudioVisual",key,name,sizeof name))
            config.read(config.context,YR_INI_RULES,"AudioVisual",key,name,sizeof name);
        if (!_stricmp(name,"XXICON.SHP")) return Cards::Art{};
        return Cards::FromFile(name);
    };
    Cards::portraits={GameModule().ServiceRevision(),query(RTTI_NONE,"MissingCameo"),
        query(RTTI_UNITTYPE,"SelectedVehicleMissingPCX"),query(RTTI_INFANTRYTYPE,"SelectedInfantryMissingPCX"),
        query(RTTI_AIRCRAFTTYPE,"SelectedAircraftMissingPCX"),query(RTTI_BUILDINGTYPE,"SelectedBuildingMissingPCX")};
    if (YR::DebugLog::enabled)
        YR::DebugLog::Write("cameo: missing=%s building=%s",Cards::portraits.global.name,Cards::portraits.building.name);
}

void ConfigureScenarioDisplay(CCINIClass* map)
{
    Client::current={};
    const auto* service = Lookup<YR_ScenarioDisplayV1>(YR_SCENARIO_DISPLAY_SERVICE, 1);
    const auto* selection = Lookup<YR_SelectionV1>(YR_SELECTION_SERVICE, 1);
    const auto* health = Lookup<YR_HealthBarV1>(YR_HEALTH_BAR_SERVICE, 1);
    if ((!service || !service->configure) && (!selection || !selection->configure_type) &&
        (!health || !health->configure_type) && !CameoOrder::Available() && !Collections::Available() && !Tips::Available() &&
        !Yard::Available() && !Yard::FactoryTabsAvailable() && !FactoryOverlay::Available() && !HaveRulesServices() &&
        !Policies::Tail<YR_ClientHudV1>("Kaleidoscope.HUD")) return;
    const auto* defaults = PlayerPtr && PlayerPtr->Class ? PlayerPtr->Side_Defaults() : nullptr;
    const auto config = ConfigView(map, defaults ? defaults->Name() : "");
    Client::current.Bind(GameModule().ServiceRevision(),Policies::Tail<YR_ClientHudV1>("Kaleidoscope.HUD"),config);
    const auto* logging=Client::current.Get(GameModule().ServiceRevision(),YR_CLIENT_LOG);
    const auto diagnostics=FrameCost::Local::Read((service && service->configure) || logging ? &config : nullptr,
        logging ? &logging->logging : nullptr);
    const auto* policy=diagnostics.detail ? Lookup<PhobosTechnoPolicyV1>(PH_TECHNO_POLICY_SERVICE,1) : nullptr;
    FrameCost::Local::Configure(diagnostics,nullptr,
        diagnostics.detail && service ? reinterpret_cast<const void*>(service->configure) : nullptr,
        policy ? reinterpret_cast<const void*>(policy->configure_type) : nullptr);
    sightings.configure(config);
    if (service && service->configure) service->configure(service->state, &config);
    const bool rules = BeginRules(config);
    Control::ConfigureRecords(&config);
    Yard::Configure(&config);
    const bool factoryTabs = Yard::BeginFactoryTabs(map);
    const bool observerCards = ObserverCards::Configure(&config);
    FactoryOverlay::Configure(&config);
    const bool ordering = CameoOrder::Begin(config);
    const bool collections = Collections::Configure(&config);
    const bool tips = Tips::Begin(config);
    // Share one pass over type definitions at scenario start / restore. The
    // borrowed map is gone at first selection or cameo insertion. Keeping it
    // or reopening it in every comparison would cost more than caching keys.
    auto display = [&](const AbstractTypeClass& type) {
        if (ordering) CameoOrder::Apply(config, type);
        if (tips) Tips::Apply(config, type);
    };
    if (factoryTabs || observerCards || rules || ordering || collections || tips || (selection && selection->configure_type) || (health && health->configure_type)) {
        for (int i = 0; i < TechnoTypes.Count(); ++i) {
            const auto* type = TechnoTypes[i];
            if (!type) continue;
            display(*type);
            if (collections) Collections::Bind(*type);
            if (factoryTabs && type->Fetch_RTTI() == RTTI_BUILDINGTYPE)
                Yard::ConfigureFactoryTab(map, static_cast<const BuildingTypeClass&>(*type));
            if (observerCards) ObserverCards::Type(config,*type);
            if (rules) ConfigureRuleType(config, *type);
            if (selection && selection->configure_type)
                selection->configure_type(selection->state, &config, type->Name());
            if (health && health->configure_type &&
                (type->Fetch_RTTI() == RTTI_UNITTYPE || type->Fetch_RTTI() == RTTI_AIRCRAFTTYPE))
                health->configure_type(health->state, &config, type->Name());
        }
    }
    if (rules) {
        for (int i = 0; i < HouseTypes.Count(); ++i)
            if (const auto* type = HouseTypes[i]) ConfigureRuleHouse(config, *type);
    }
    if (rules) FinalizeRules(config);
    Battle::ArtView::ConfigureVoxelLighting(true);
    ConfigurePortraits(config);
    const bool actions = HaveSuperActions();
    const bool heading=Heading::Begin();
    if (heading) Heading::ConfigureFormation(config);
    if (ordering || tips || actions || heading) {
        for (int i = 0; i < SuperWeaponTypes.Count(); ++i)
            if (const auto* type = SuperWeaponTypes[i]) {
                if (ordering || tips) display(*type);
                if (actions) ConfigureSuperAction(config,*type);
                if (heading) Heading::Type(config,*type);
            }
    }
}

void ClearScenarioDisplay()
{
    Battle::Cameo::portraits={};
    Battle::ArtView::ConfigureVoxelLighting(false);
    Client::current={};
    FrameCost::Local::Configure({});
    sightings = {};
    EndRules();
    Control::ConfigureRecords(nullptr);
    Heading::Begin();
    Yard::Configure(nullptr);
    ObserverCards::Configure(nullptr);
    FactoryOverlay::Configure(nullptr);
    CameoOrder::Clear();
    Collections::Configure(nullptr);
    Tips::Clear();
    const auto* service = Lookup<YR_ScenarioDisplayV1>(YR_SCENARIO_DISPLAY_SERVICE, 1);
    if (service && service->configure) service->configure(service->state, nullptr);
}

void RestoreScenarioDisplay(const char* name)
{
    if (!Lookup<YR_ScenarioDisplayV1>(YR_SCENARIO_DISPLAY_SERVICE, 1) &&
        !CameoOrder::Available() && !Collections::Available() && !Tips::Available() && !Yard::Available() &&
        !Yard::FactoryTabsAvailable() && !FactoryOverlay::Available() && !HaveRulesServices() &&
        !Policies::Tail<YR_ClientHudV1>("Kaleidoscope.HUD")) return;
    // Rebuild derived configuration after object fixups. Open the map only once.
    if (name && *name) {
        CCFileClass file(name);
        CCINIClass map;
        if (file.Is_Available() && map.Load(file, false)) {
            ConfigureScenarioDisplay(&map);
            return;
        }
    }
    ConfigureScenarioDisplay(nullptr);
}

void ResetDisplay() { ResetUI(); ui = {}; GameModule().InvalidateSidebar(); }

void Placed(const HouseClass& owner, const TechnoClass& object)
{
    ObserverCards::Placed(owner,object);
    if (Sea::enabled && object.House==&owner && object.TClass && object.TClass->SeaSensorRadius>0) Sea::Update(object);
    // A hostile engineer coming back from a transport is a new contact.
    if (sightings.viewer && &owner != sightings.viewer && object.Fetch_RTTI() == RTTI_INFANTRY)
        sightings.seen.erase(&object);
    sightings.place(owner, object);
    if (ui.viewer != &owner) return;
    auto& module = GameModule();
    if (!(module.Inputs() & YR_UI_HARVEST) || ui.revision != module.DisplayRevision()) return;
    const auto* type = object.Techno_Type_Class();
    if (!type) return;
    auto [it, fresh] = ui.types.try_emplace(type);
    if (fresh) {
        const bool normal = type->Enslaves || (object.Fetch_RTTI() == RTTI_UNIT &&
            static_cast<const UnitTypeClass*>(type)->Harvester);
        const YR_SidebarConfigV2 cfg{"", nullptr, Read, Localize};
        it->second = module.Extras().counted(module.DisplayState(), &cfg, type->Name(), normal) != 0;
    }
    if (it->second && ui.miners.insert(&object).second) ui.frame = -1;
}

void Removed(const HouseClass& owner, const TechnoClass& object)
{
    Sea::Remove(object);
    ObserverCards::Removed(object);
    if (ui.viewer == &owner) Forget(object);
    else sightings.remove(object);
}

void Forget(const TechnoClass& object)
{
    ObserverCards::Removed(object);
    sightings.remove(object);
    if (!ui.miners.empty() && ui.miners.erase(&object)) ui.frame = -1;
}

void RefreshHarvesters(const HouseClass& player)
{
    auto& module = Configured(player);
    if (!(module.Inputs() & YR_UI_HARVEST)) return;
    Sync(player, module);
    if (ui.rebuild) RebuildMiners(player);
    if (ui.frame == Frame) return;
    ui.frame = Frame;
    int active = 0;
    // Mission alone does not describe idle, dock, movement, EMP and slave state.
    for (const auto* t : ui.miners) active += Working(*t);
    const int total = int(ui.miners.size());
    if (ui.total == total && ui.active == active) return;
    ui.total = total;
    ui.active = active;
    ui.label = {};
    module.Extras().harvester(module.DisplayState(), active, total, &ui.label);
    ui.label.text[95] = 0;
    Map.IsToRedrawCredits = true;
}

const YR_SidebarLabelV2& HarvesterLabel() { return ui.label; }

bool ProgressEnabled(const HouseClass& player)
{
    return (Configured(player).Inputs() & YR_UI_PROGRESS) != 0;
}

bool UpdateTabs(const HouseClass& player, YR_TabV2 (&tabs)[4], bool reset)
{
    auto& module = Configured(player);
    if (!(module.Inputs() & YR_UI_PROGRESS)) return false;
    Sync(player, module);
    auto* vehicle = player.UnitFactory;
    if (!vehicle || !vehicle->Get_Object()) vehicle = player.Primary_ForShips;
    if (!vehicle || !vehicle->Get_Object()) vehicle = player.AircraftFactory;
    FactoryClass* queues[] = {player.BuildingFactory, player.Primary_ForDefenses, player.InfantryFactory, vehicle};
    bool changed = reset || ui.tabsRevision != ui.revision || ui.tabsHidden != player.IsDefeated;
    for (int i = 0; i < 4; ++i) {
        auto* q = queues[i];
        const int stage = !player.IsDefeated && q && q->Get_Object() ? q->Completion() : -1;
        changed |= tabs[i].stage != stage;
        tabs[i].stage = stage;
    }
    if (changed) {
        const int oldFrames[] = {tabs[0].frame, tabs[1].frame, tabs[2].frame, tabs[3].frame};
        const bool layout = reset || ui.tabsRevision != ui.revision;
        ui.tabsRevision = ui.revision;
        ui.tabsHidden = player.IsDefeated;
        module.Extras().progress(module.DisplayState(), player.Class ? int(player.Class->Side) : -1, tabs);
        return layout || oldFrames[0] != tabs[0].frame || oldFrames[1] != tabs[1].frame ||
            oldFrames[2] != tabs[2].frame || oldFrames[3] != tabs[3].frame;
    }
    return false;
}

void TimersChanged() { ui.timersDirty = true; }

bool PrepareTimers(const HouseClass& player)
{
    auto& module = Configured(player);
    if (!module.Extras().timer_style || !module.Extras().timer_text) return false;
    Sync(player, module);
    const int count = ShowTimers.Count();
    if (!ui.timersDirty && int(ui.timers.size()) == count) return true;
    ui.timersDirty = false;
    ui.timers.clear();
    ui.timers.reserve(count);
    const YR_SidebarConfigV2 cfg{"", nullptr, Read, Localize};
    bool sort = false;
    for (int i = 0; i < count; ++i) {
        auto* timer = ShowTimers[i];
        TimerRow row{i, {}};
        if (timer && timer->Class)
            module.Extras().timer_style(module.DisplayState(), &cfg, timer->Class->Name(), &row.style);
        sort |= i && ui.timers.back().style.priority < row.style.priority;
        ui.timers.push_back(row);
    }
    if (sort) std::sort(ui.timers.begin(), ui.timers.end(), [](const TimerRow& a, const TimerRow& b) {
        return a.style.priority != b.style.priority ? a.style.priority > b.style.priority : a.index < b.index;
    });
    return true;
}

int TimerIndex(int row) { return ui.timers[row].index; }
bool TimerPercentage(int row) { return ui.timers[row].style.percentage != 0; }

const wchar_t* TimerText(int row, int left, int duration)
{
    auto& item = ui.timers[row];
    if (item.left != left || item.duration != duration || !item.text[0]) {
        auto& module = GameModule();
        module.Extras().timer_text(module.DisplayState(), left, duration, item.text, 24);
        item.text[23] = 0;
        item.left = left;
        item.duration = duration;
    }
    return item.text;
}

int CreditStep(const HouseClass& player, int distance, int fallback)
{
    return Configured(player).CreditStep(distance, fallback);
}

void DrawSidebar(const HouseClass& player)
{
    auto& module = Configured(player);
    const auto inputs = module.Inputs();
    if ((inputs & YR_UI_HARVEST) && !player.IsDefeated && ui.viewer == &player &&
        ui.revision == module.DisplayRevision()) Draw(ui.label);
    if (!(inputs & (YR_UI_POWER | YR_UI_WEEDS))) return;
    YR_SidebarValuesV2 values{};
    if (!player.IsDefeated) {
        if (inputs & YR_UI_POWER) {
            const auto grid = YR::Common::House::Power(player);
            values.output = grid.output;
            values.drain = grid.drain;
            values.blackout = grid.blackout;
            values.has_buildings = player.Buildings.Count() > 0;
        }
        if (inputs & YR_UI_WEEDS) values.weeds = int(player.Weed.Get_Total_Amount());
    }
    bool changed = false;
    const auto& labels = module.Labels(values, player.IsDefeated, changed);
    if (changed) Map.IsToRedrawCredits = true;
    Draw(labels.power);
    Draw(labels.weeds);
}
} // namespace GameExtensions
