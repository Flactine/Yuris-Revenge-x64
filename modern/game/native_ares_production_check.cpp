// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "audbag.h"
#include "audcache.h"
#include "auddev.h"
#include "voc.h"
bool AudioCreateGameChannels(AudioDevice *);
int __fastcall AudioEventSetUp(AudioDevice *, AudioIDXData *);
void AudioEventCloseDown();
VocClass * __fastcall Audio_Event_Type_Find(const char *);
#include "msanim.h"
#include "game/ares_ui.h"
#include "game/building_status.h"
#include "geometry.h"
#include "preview.h"
#include "tooltip.h"
#include "dsurface.h"
#include "sidebar.h"
#include "side.h"
#include "game/start_roster.h"
#include "multiplayer.h"
#include "game/building_index.h"
#include "game/production_index.h"
#include "game/engine_disposal.h"
#include "game/production_admission.h"
#include "game/ecs/factory_schedule.h"
#include "game/ecs/factory_turn.h"
#include "game/ecs/house_grid.h"
#include "game/extensions/line_job.h"
#include "game/extensions/site.h"
#include "game/common_production.h"
#include "game/extensions/hidden_delivery.h"
#include "game/extensions/hidden_production.h"
#include "game/extensions/counter_runtime.h"
#include "game/extensions/rules_session.h"
#include "game/ares_emp.h"
#include "game/ares_operator.h"
#include "game/ares_sensors.h"
#include "weapon.h"
#include "temporal.h"
#include "airstrike.h"
#include "laser.h"
#include "radbeam.h"
#include "ebolt.h"
extern DynamicVectorClass<RadBeam *> RadBeamArray;
#include "bomb.h"
#include "bomblist.h"
#include "kamikaze.h"
#include "revent.h"
#include "vein.h"
#include "tevent.h"
#include "game/ares_conversion.h"
#include "game/ares_hijack.h"
#include "game/ares_status.h"
#include "aircraft.h"
#include "animtype.h"
#include "production_animation.h"
#include "terrtype.h"
#include "isotype.h"
#include "anim.h"
#include "scheme.h"
#include "infantry.h"
#include "jumpjet.h"
#include "lzopipe.h"
#include "xpipe.h"
#include <memory>
#include "game/spawn_keyframe_cache.h"
#include "persistence/load_reference.h"
#include "persistence/load_scenario.h"
#include "airctype.h"
#include "builtype.h"
#include "building.h"
#include "ccini.h"
#include "factory.h"
#include "globals.h"
#include "game/ecs/income_turn.h"
#include "game/ecs/technology_inputs.h"
#include "house.h"
#include "extensions/ai_ini.h"
#include "extensions/tech_routes.h"
#include "common_counts.h"
#include "cameo_statistics.h"
#include "common_object.h"
#include "game/engine_commands.h"
#include "game/engine_combat.h"
#include "game/ecs/ammunition.h"
#include "game/engine_lifetime.h"
#include "game/engine_production.h"
#include "game/engine_super.h"
#include "tmission.h"
#include "team.h"
#include "vox.h"
#include "tag.h"
#include "tagtype.h"
#include "trigtype.h"
#include "trigger.h"
#include "game/ares_triggers.h"
#include "game/ares_powers.h"
#include "game/ares_delivery.h"
#include "game/ares_sw.h"
#include "campaign.h"
#include "theme.h"
#include "game/ares_defence.h"
#include "bullet.h"
#include "bullettype.h"
#include "blight.h"
#include "map.h"
#include "_map.h"
#include "_logic.h"
#include "logic.h"
#include "_tactica.h"
#include "tactical.h"
#include "game/shroud_changes.h"
#include "game/battlefield_bounds.h"
#include "game/battlefield_camera.h"
#include "bsurface.h"
#include "game/voxel_shadow_mask.h"
#include "_rect.h"
#include "game/ecs/debris_turn.h"
#include "game/ecs/radiation_schedule.h"
#include "game/ecs/object_turn.h"
#include "game/ecs/actor_jobs.h"
#include "game/ecs/hidden_actor_turn.h"
#include "game/transport_restore.h"
#include "radsite.h"
#include "empulse.h"
#include "disklaser.h"
#include "vanim.h"
#include "_vanim.h"
#include "vanimtype.h"
extern Matrix3D SlopeMatrices[];
#include "game/ecs/particle_turn.h"
#include "game/ecs/animation_turn.h"
#include "particle.h"
#include "ptype.h"
#include "partsys.h"
#include "psystype.h"
#include "parasite.h"
namespace Game { extern int ObserverMode; }
#include "cell.h"
#include "taction.h"
#include "suprtype.h"
#include "super.h"
#include "slavemgr.h"
#include "spawnmgr.h"
#include "tevent.h"
#include "waypoint.h"
#include "game/ares_firestorm.h"
#include "game/ares_prism.h"
#include "houstype.h"
#include "infatype.h"
#include "rules.h"
#include "_rules.h"
#include "scenario.h"
#include "session.h"
#include "swizzle.h"
#include "taskforc.h"
#include "teamtype.h"
#include "unittype.h"
#include "unit.h"
#include <array>
#include <cstdio>
#include <climits>
#include <new>
#include <objidl.h>
#include <map>
#include <string>
#include <vector>

#include "light.h"
#include "game/light_grid.h"
#include "tracker.h"
extern bool DAT_00A8EDDC;
HRESULT __fastcall Speech_Save(IStream *);
HRESULT __fastcall Speech_Load(IStream *);
#include "persistence/path_graph.h"
#include "persistence/techno_order.h"
#include "phobos_astar_check.inc"
#include "game/ecs/movement_path.h"
#include "game/ecs/team_schedule.h"
#include "game/ecs/logic_signals.h"
#include "game/ecs/cell_signals.h"
#include "phobos_wave_check.inc"
#include "phobos_terrain_image_check.inc"
#include "phobos_ai_check.inc"
#include "phobos_detach_check.inc"
#include "phobos_transport_check.inc"
#include "phobos_deploy_cursor_check.inc"
#include "event.h"
#include "game/ares_toggle_power.h"
#include "ares_power_command_check.inc"
#include "ares_power_overlay_check.inc"
#include "ares_power_ai_check.inc"
#include "ares_toggle_power_check.inc"
#include "ares_slot_colors_check.inc"
#include "ares_gunner_check.inc"
#include "ares_radar_jam_check.inc"
#include "ares_tunnels_check.inc"
#include "ares_debug_keys_check.inc"
#include "performance_hud_check.inc"
#include "spawn_input_check.inc"
#include "save_state_check.inc"
#include "game/spawn_progress.h"
#include "capmgr.h"
#include "script.h"
#include "_script.h"
bool __fastcall Do_Reinforcements(TeamTypeClass const *, WAYPOINT);
bool __fastcall Do_Chrono_Reinforcements(TeamTypeClass const *, WAYPOINT);
void Init_Random(void);
void Reset_Radar_Event_Cells(void);
Cell Recall_Radar_Event_Cell(void);
Cell Recall_Previous_Radar_Event_Cell(void);
extern CCINIClass ArtINI;
namespace {
int failures = 0;
void Check(bool result, const char* name)
{
    std::printf("%s %s\n", result ? "PASS" : "FAIL", name);
    failures += !result;
}

class Product : public TechnoClass {
public:
    Product(TechnoTypeClass const& type, HouseClass& owner, RTTIType kind)
        : TechnoClass(&owner), type_(&type), kind_(kind)
    {
        owner.Tracking_Add(this);
    }
    ~Product() override { if (CountedAsOwned && House) House->Tracking_Remove(this); }
    HRESULT STDMETHODCALLTYPE GetClassID(CLSID*) override { return E_NOTIMPL; }
    RTTIType Fetch_RTTI() const override { return kind_; }
    int Fetch_Object_Size() const override { return sizeof(*this); }
    ObjectTypeClass const* Class_Of() const override { return type_; }
    void Death_Announcement(TechnoClass const*) const override {}
    bool ForceCreate(Coord&, unsigned) override { return false; }
private:
    TechnoTypeClass const* type_;
    RTTIType kind_;
};

template<class Base, RTTIType Kind> class Order final : public Base {
public:
    explicit Order(const char* name) : Base(name) { this->Cost = 100; }
    ObjectClass* Create_One_Of(HouseClass* owner) const override { return new Product(*this, *owner, Kind); }
};
using VehicleOrder = Order<UnitTypeClass, RTTI_UNIT>;
using InfantryOrder = Order<InfantryTypeClass, RTTI_INFANTRY>;
using AircraftOrder = Order<AircraftTypeClass, RTTI_AIRCRAFT>;

class Queue {
public:
    Queue(HouseClass& owner, TechnoTypeClass const& type) : owner_(owner), type_(type)
    {
        owner_.Set_Factory(&factory, type_.Fetch_RTTI(), type_.Naval, 0);
        Check(factory.Set(type_, owner_, false), "create current production object");
    }
    ~Queue()
    {
        factory.Abandon();
        owner_.Set_Factory(nullptr, type_.Fetch_RTTI(), type_.Naval, 0);
    }
    bool Add(TechnoTypeClass const& type) { return factory.Set(type, owner_, false); }
    FactoryClass factory;
private:
    HouseClass& owner_;
    TechnoTypeClass const& type_;
};

void PositiveLimit(HouseClass& owner, TechnoTypeClass& type, const char* name)
{
    std::printf("CASE %s\n", name);
    type.BuildLimit = 3;
    Queue queue(owner, type);
    const auto key = YR::Common::TypeKey::From(type);
    Check(YR::Common::CurrentProduct(queue.factory, type) && YR::Common::Owned(owner, key) == 1 &&
        YR::Common::Active(owner, key) == 0 && YR::Common::Produced(owner, key) == 0,
        "current product is owned but neither active nor delivered");
    Check(queue.Add(type), "positive limit accepts the second order");
    Check(queue.Add(type), "positive limit accepts the last permitted order");
    Check(!queue.Add(type) && queue.factory.Total(&type) == 3,
        "positive limit rejects the first excess order");
    Check(queue.factory.Remove_From_Queue(&type) && !owner.FUN_0050B370(&type),
        "cancelling a waiting order restores exactly one slot");
    Check(queue.Add(type) && !queue.Add(type), "refill the cancelled slot without exceeding the limit");
}

void NegativeLimit(HouseClass& owner, TechnoTypeClass& type)
{
    type.BuildLimit = -3;
    Queue queue(owner, type);
    Check(queue.Add(type) && queue.Add(type), "negative lifetime limit accepts three pending orders");
    Check(!queue.Add(type) && queue.factory.Total(&type) == 3,
        "negative lifetime limit still counts the current object in the queue");
}

void UncountedObject(HouseClass& owner, VehicleOrder& type)
{
    type.BuildLimit = 2;
    Queue queue(owner, type);
    Check(queue.Add(type) && !queue.Add(type) && queue.factory.Total(&type) == 2,
        "objects absent from ownership counters remain counted by the queue");
}

bool CopyCounter(CounterClass& from, CounterClass& to)
{
    IStream* stream = nullptr;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream))) return false;
    const auto saved = from.Save(stream);
    LARGE_INTEGER zero{};
    const auto seek = stream->Seek(zero, STREAM_SEEK_SET, nullptr);
    const auto loaded = SUCCEEDED(saved) && SUCCEEDED(seek) ? to.Load(stream) : E_FAIL;
    stream->Release();
    return SUCCEEDED(loaded);
}

bool LoadCounterValue(CounterClass& counter, int id, int value)
{
    std::vector<int> words(static_cast<std::size_t>(id) + 3);
    words[0] = value; words[1] = id + 1; words[id + 2] = value;
    IStream* stream = nullptr;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream))) return false;
    const auto written = stream->Write(words.data(), static_cast<ULONG>(words.size() * sizeof(int)), nullptr);
    LARGE_INTEGER zero{};
    const auto seek = stream->Seek(zero, STREAM_SEEK_SET, nullptr);
    const auto loaded = SUCCEEDED(written) && SUCCEEDED(seek) ? counter.Load(stream) : E_FAIL;
    stream->Release();
    return SUCCEEDED(loaded);
}

class CounterProbe : public CounterClass {
public:
    int Capacity() const { return VectorMax; }
};

void CounterReads()
{
    CounterProbe counter;
    const int empty = counter.Capacity();
    Check(counter.Peek(-1) == 0 && counter.Peek(INT_MAX) == 0 && counter.Capacity() == empty,
        "missing counter reads do not reserve or traverse unseen index ranges");
    counter.Increment(3);
    const int capacity = counter.Capacity();
    Check(counter.Peek(3) == 1 && counter.Peek(INT_MAX) == 0 && counter.Capacity() == capacity,
        "existing counter reads preserve quantities and allocated capacity");
}

void DeploymentLimits(HouseClass& owner, HouseTypeClass& country)
{
    VehicleOrder core("LIMITCORE"), unrelated("LIMITUNRELATED");
    BuildingTypeClass deployed("LIMITDEPLOYED");
    CCINIClass links;
    links.Put_String(core.Name(), "DeploysInto", deployed.Name());
    links.Put_String(deployed.Name(), "UndeploysInto", core.Name());
    Check(core.TechnoTypeClass::Read_INI(links) && deployed.TechnoTypeClass::Read_INI(links) &&
        core.DeploysInto == &deployed && deployed.UndeploysInto == &core,
        "native INI loading resolves both transformation type references");
    CCINIClass overlay;
    overlay.Put_String(core.Name(), "Name", "Deployment overlay fixture");
    Check(core.TechnoTypeClass::Read_INI(overlay) && core.DeploysInto == &deployed,
        "an unrelated map overlay preserves the deployed type reference");
    core.BuildLimit = deployed.BuildLimit = 1;
    BuildingClass deployedForm(&deployed, &owner);
    auto* building = &deployedForm;
    Check(owner.Can_Build(&core, true, false) == -1 && owner.FUN_0050B370(&core),
        "a deployed core exhausts the mobile type's current build limit");
    Check(owner.Can_Build(&deployed, true, false) == -1 && owner.FUN_0050B370(&deployed),
        "a deployed core still counts normally towards its building limit");
    Check(owner.Can_Build(&unrelated, true, false) == 1 && !owner.FUN_0050B370(&unrelated),
        "unrelated types retain their independent limits");
    owner.Tracking_Remove(building);
    Check(owner.Can_Build(&core, true, false) == 1 && !owner.FUN_0050B370(&core),
        "destroying the deployed form restores the mobile build slot");
    {
        Product mobile(core, owner, RTTI_UNIT);
        Check(owner.Can_Build(&deployed, true, false) == -1 && owner.FUN_0050B370(&deployed),
            "a mobile core exhausts its undeployable building's limit");
        core.BuildLimit = 2; deployed.BuildLimit = 1;
        Check(owner.Can_Build(&core, true, false) == 1 && owner.Can_Build(&deployed, true, false) == -1,
            "each form keeps its own configured limit against the combined count");
        owner.Tracking_Add(building);
        Check(owner.Can_Build(&core, true, false) == -1 && owner.FUN_0050B370(&core),
            "mixed mobile and deployed forms both consume the limit");
        core.BuildLimit = deployed.BuildLimit = -2;
        Check(owner.Can_Build(&core, true, false) == 1 && owner.Can_Build(&deployed, true, false) == 1,
            "negative limits do not substitute current quantities for production history");
        owner.PUQuantity.Increment(core.HeapID); owner.PUQuantity.Increment(core.HeapID);
        Check(owner.Can_Build(&core, true, false) == 0 && owner.FUN_0050B370(&core) &&
            owner.Can_Build(&deployed, true, false) == 1,
            "negative lifetime counters remain specific to the original product type");
        owner.PUQuantity.Clear(); owner.Tracking_Remove(building);
    }
    Check(owner.Can_Build(&deployed, true, false) == 1 && !owner.FUN_0050B370(&deployed),
        "removing the last mobile form restores building availability");
    core.BuildLimit = 3; deployed.BuildLimit = 3; owner.Tracking_Add(building);
    {
        Queue queue(owner, core);
        Check(queue.Add(core) && !queue.Add(core) && queue.factory.Total(&core) == 2,
            "a deployed form reserves one slot while mobile orders use the remaining slots");
        core.BuildLimit = 2;
        Check(owner.Can_Build(&core, true, true) == 1 && owner.Can_Build(&core, true, false) == -1,
            "in-progress production remains visible when the combined limit is reached");
        HouseClass restored(&country);
        Check(CopyCounter(owner.UQuantity, restored.UQuantity) && CopyCounter(owner.BQuantity, restored.BQuantity) &&
            restored.Can_Build(&core, true, false) == -1 && restored.FUN_0050B370(&core),
            "native counter save/load preserves the combined deployment limit");
        core.BuildLimit = 3;
        Check(queue.factory.Remove_From_Queue(&core) && !owner.FUN_0050B370(&core),
            "cancelling a queued mobile order restores one combined-count slot");
    }
    core.BuildLimit = deployed.BuildLimit = 1;
    HouseClass capturedBy(&country);
    owner.Tracking_Remove(building); building->House = &capturedBy; capturedBy.Tracking_Add(building);
    Check(!owner.FUN_0050B370(&core) && capturedBy.FUN_0050B370(&core),
        "capture moves the deployed contribution between house counters");
    capturedBy.Tracking_Remove(building); building->House = &owner;
    core.DeploysInto = nullptr;
    {
        Product mobile(core, owner, RTTI_UNIT);
        Check(owner.FUN_0050B370(&deployed), "the building uses its own UndeploysInto link independently");
    }
    deployed.UndeploysInto = nullptr; core.DeploysInto = &deployed; owner.Tracking_Add(building);
    Check(owner.FUN_0050B370(&core), "the vehicle uses its own DeploysInto link independently");
    owner.Tracking_Remove(building);
    core.DeploysInto = nullptr;
    Check(!owner.FUN_0050B370(&core) && !owner.FUN_0050B370(&deployed),
        "missing transformation links fall back to ordinary type counts");
    core.DeploysInto = &deployed; deployed.UndeploysInto = &core;
    core.BuildLimit = deployed.BuildLimit = INT_MAX;
    {
        HouseClass huge(&country);
        Check(LoadCounterValue(huge.UQuantity, core.HeapID, INT_MAX) &&
            LoadCounterValue(huge.BQuantity, deployed.HeapID, INT_MAX) &&
            huge.Can_Build(&core, true, false) == -1 && huge.Can_Build(&deployed, true, false) == -1 &&
            huge.FUN_0050B370(&core) && huge.FUN_0050B370(&deployed),
            "combined counters cannot wrap a large positive limit into availability");
    }
    core.BuildLimit = deployed.BuildLimit = INT_MIN;
    {
        HouseClass huge(&country);
        Check(LoadCounterValue(huge.PBQuantity, deployed.HeapID, INT_MAX) &&
            huge.Can_Build(&deployed, true, false) == 1 && !huge.FUN_0050B370(&deployed),
            "the minimum signed building limit uses a wide lifetime magnitude");
        Check(LoadCounterValue(huge.PUQuantity, core.HeapID, INT_MAX), "prepare the last mobile lifetime reservation");
        Queue queue(huge, core);
        Check(huge.Can_Build(&core, true, false) == 1 && !queue.Add(core),
            "the last pending order reaches the wide mobile lifetime limit without overflow");
    }
}

void SmallMapChecks()
{
    using namespace YR::Display;
    const auto oldView = TacticalRect;
    const auto oldLocal = Map.LocalRect;
    const bool debug = Debug_Map;
    Debug_Map = false;
    TacticalRect = Rect(3, 5, 125, 172);
    Map.LocalRect = Rect(8, 7, 2, 1); // 120 by 165 pixels with vertical allowance
    BSurface surface(132, 182, 2);
    auto pixel = [&](int x, int y) { return surface.Get_Pixel(Point2D(x, y)); };
    auto draw = [&] {
        surface.Fill(0x1234);
        Mask_Native_Map_Edges(surface);
    };
    draw();
    Check(!pixel(4, 8) && !pixel(125, 172) && !pixel(5, 7) && !pixel(124, 173) &&
        pixel(5, 8) == 0x1234 && pixel(124, 172) == 0x1234,
        "small map odd margins preserve the first and last map pixels");
    Check(pixel(2, 5) == 0x1234 && pixel(128, 5) == 0x1234 && pixel(3, 4) == 0x1234 &&
        pixel(3, 177) == 0x1234, "small map masking stays clear of sidebar and HUD");
    Check(Battlefield_Contains(5, 8) && Battlefield_Contains(124, 172) &&
        !Battlefield_Contains(4, 8) && !Battlefield_Contains(125, 172) &&
        !Battlefield_Contains(5, 7) && !Battlefield_Contains(124, 173),
        "small map input and rendering share the same half-open bounds");
    Map.LocalRect.Height = 4;
    draw();
    Check(pixel(5, 5) && pixel(124, 176) && !pixel(125, 5), "small map horizontal margins only");
    Map.LocalRect = Rect(0, 0, 4, 1);
    draw();
    Check(pixel(3, 8) && pixel(127, 172) && !pixel(3, 7), "small map vertical margins only");
    Debug_Map = true;
    draw();
    Check(pixel(3, 5) && Battlefield_Contains(3, 5), "debug map retains unrestricted native view");
    Debug_Map = false;
    Map.LocalRect.Height = 4;
    draw();
    Check(pixel(3, 5) && pixel(127, 176) && Battlefield_Contains(3, 5),
        "mission area expansion immediately releases small map margins");
    TacticalRect = oldView;
    Map.LocalRect = oldLocal;
    Debug_Map = debug;

    const Rect radar(5, 7, 100, 80);
    Rect frame(85, 77, 20, 10);
    Clamp_Radar_View(frame, radar);
    Check(frame == Rect(85, 77, 20, 10), "radar frame can touch right and bottom pixels");
    frame = Rect(-30, 113, 120, 20);
    Clamp_Radar_View(frame, radar);
    Check(frame == Rect(5, 67, 100, 20), "radar frame clamps axes independently");
    frame = Rect(20, -8, 120, 190);
    Clamp_Radar_View(frame, radar);
    Check(frame == radar, "radar frame covers the full map for an oversized viewport");
}

void RefineryFunds()
{
    const auto observer = Session.MultiplayerObserver;
    BuildingTypeClass type("OBSMILL");
    HouseTypeClass country("OBSCOUNTRY");
    HouseClass owner(&country);
    BuildingClass site(&type, &owner);
    type.IsRefinery = type.ResourceDestination = true;
    type.Capacity = 0;
    site.IsSelected = true;
    site.SpiedBy = 0;
    owner.Credits = 12345;
    int amount = -1;
    Session.MultiplayerObserver = false;
    Check(!BuildingStatus::Selected_Funds(site, amount), "refinery balance is private outside observation");
    Session.MultiplayerObserver = true;
    Check(BuildingStatus::Selected_Funds(site, amount) && amount == 12345,
        "observer reads owner funds from a refinery without storage");
    owner.Credits = 0;
    Check(BuildingStatus::Selected_Funds(site, amount) && amount == 0, "observer sees zero funds after spending");
    type.IsRefinery = false;
    type.ResourceGatherer = true;
    Check(BuildingStatus::Selected_Funds(site, amount), "observer sees deployed resource gatherer funds");
    type.ResourceGatherer = type.ResourceDestination = false;
    Check(!BuildingStatus::Selected_Funds(site, amount), "unrelated buildings do not disclose funds");
    // No product or funds to paint. Exercise the native observer anchor
    // without creating a window, loading a font or touching a surface.
    auto* previousCamera = TacticalMap;
    {
        Tactical camera;
        type.ToBuild = RTTI_NONE;
        type.Power = 0;
        type.Intelligence.Fake = false;
        const auto oldPosition = site.PositionCoord;
        const bool down = site.IsDown, visible = site.IsVisible, limbo = site.IsInLimbo;
        site.IsDown = site.IsVisible = true;
        site.IsInLimbo = false;
        site.PositionCoord = Coord(256, 256, 0);
        Point2D center;
        Check(camera.Coord_To_Pixel(site.Center_Coord(), center), "observer site projects in test viewport");
        center.Y -= ISO_TILE_PIXEL_H * (type.Height(false) + type.ZHeight) / 4;
        Point2D at(-999, -999);
        Rect clip = TacticalRect;
        site.DrawInfoTipAndSpiedSelection(&at, &clip);
        Check(at == center, "observer tip starts at live roof, not the incoming marker");
        camera.TacPixelX += 13;
        camera.TacPixelY += 7;
        site.DrawInfoTipAndSpiedSelection(&at, &clip);
        Check(at == center - Point2D(13, 7), "camera movement reprojects without stacking the roof offset");
        site.IsVisible = false;
        camera.TacPixelX += 5;
        site.DrawInfoTipAndSpiedSelection(&at, &clip);
        Check(at == center - Point2D(13, 7), "invisible site rejects a previously accepted anchor");
        site.IsDown = down;
        site.IsVisible = visible;
        site.IsInLimbo = limbo;
        site.PositionCoord = oldPosition;
    }
    TacticalMap = previousCamera;
    type.Capacity = 200;
    Check(BuildingStatus::Selected_Funds(site, amount), "original storage buildings still show funds");
    site.IsSelected = false;
    Check(!BuildingStatus::Selected_Funds(site, amount), "unselected refinery does not show funds");
    Session.MultiplayerObserver = observer;
}

void ParallelQueues(RulesClass& rules, HouseTypeClass& country)
{
    Session.Type = GAME_SKIRMISH;
    HouseClass ai(&country), rival(&country);
    ai.Credits = rival.Credits = 2000;
    ai.IsStarted = rival.IsStarted = true;
    VehicleOrder tank("AIQUEUE");
    BuildingTypeClass plant("AIWAR");
    plant.ToBuild = RTTI_UNITTYPE;
    BuildingClass first(&plant, &ai), second(&plant, &ai), third(&plant, &rival);
    const auto start = [&](BuildingClass& b) {
        b.CurrentMission = MISSION_GUARD;
        b.House->BuildUnit = tank.HeapID;
        b.Factory_AI();
        return b.Factory != nullptr;
    };
    const auto cancel = [](BuildingClass& b) {
        if (b.Factory) {
            b.Factory->Abandon();
            delete b.Factory;
            b.Factory = nullptr;
        }
    };
    Check(rules.AllowParallelAIQueues && start(first) && start(second), "parallel AI queues default on");
    Check(first.Factory && second.Factory && first.Factory->Get_Object() && second.Factory->Get_Object() &&
        AresUI::Selected_Product(first) == first.Factory->Get_Object() &&
        AresUI::Selected_Product(second) == second.Factory->Get_Object() &&
        AresUI::Selected_Product(first) != AresUI::Selected_Product(second),
        "observer sees each parallel factory's own product");
    cancel(first);
    Check(!AresUI::Selected_Product(first), "idle parallel factory has no production icon");
    auto** lane=ai.AI_Production_Slot(RTTI_UNITTYPE,false);
    *lane=second.Factory;
    Check(AresUI::Selected_Product(first)==second.Factory->Get_Object(),
        "parallel rules display an explicitly shared AI product on an idle line");
    Check(start(first) && *lane==second.Factory && AresUI::Selected_Product(first)==first.Factory->Get_Object(),
        "independent AI product and reserved slot coexist");
    cancel(first);
    Check(*lane==second.Factory,"parallel cancellation cannot erase a sibling reservation");
    cancel(second);
    Check(!*lane,"parallel cancellation clears the exact reserved order");
    CCINIClass config;
    config.Put_String("GlobalControls", "AllowParallelAIQueues", "no");
    rules.General(config);
    Check(!rules.AllowParallelAIQueues && start(first) && !start(second), "two AI factories cannot duplicate one order");
    Check(start(third), "a rival can still produce");
    Check(*ai.AI_Production_Slot(RTTI_UNITTYPE, false) == first.Factory &&
        !*ai.AI_Production_Slot(RTTI_UNITTYPE, true) && !*ai.AI_Production_Slot(RTTI_INFANTRYTYPE, false) &&
        !*ai.AI_Production_Slot(RTTI_AIRCRAFTTYPE, false) && !*ai.AI_Production_Slot(RTTI_BUILDINGTYPE, false),
        "land, naval, infantry, aircraft and construction queues are independent");
    Check(first.Factory && first.Factory->Get_Object() &&
        AresUI::Selected_Product(second) == first.Factory->Get_Object() &&
        AresUI::Selected_Product(second) != AresUI::Selected_Product(third),
        "observer follows a shared queue only within its owning house");
    cancel(first);
    Check(!AresUI::Selected_Product(second), "cancelled shared product no longer appears");
    Check(start(second), "cancellation frees the next factory");
    ai.Detach(second.Factory, true);
    Check(!*ai.AI_Production_Slot(RTTI_UNITTYPE, false), "order invalidation releases the slot");
    cancel(second); cancel(third);
    {
        VehicleOrder ship("AISHIP");
        ship.Naval = true;
        BuildingTypeClass port("AIPORT");
        port.ToBuild = RTTI_UNITTYPE;
        port.Naval = true;
        BuildingClass harbor(&port, &ai);
        harbor.CurrentMission = MISSION_GUARD;
        {
            // Exercise the real team deficit pass rather than feeding both
            // factory slots directly. A busy land line must not hide a ship.
            tank.Ownable = ship.Ownable = plant.Ownable = port.Ownable = 1;
            tank.Level = ship.Level = 1;
            ai.Control.TechLevel = 10;
            first.IsInLimbo = harbor.IsInLimbo = false;
            ai.Buildings.Add(&first);
            ai.Buildings.Add(&harbor);
            TaskForceClass force("AIMIXED");
            force.ClassCount = 2;
            force.Members[0] = EnlistedMemberClass(1, &tank);
            force.Members[1] = EnlistedMemberClass(1, &ship);
            ScriptTypeClass script("AIMIXSCRIPT");
            TeamTypeClass type("AIMIXTEAM");
            type.TaskForce = &force;
            type.Script = &script;
            type.Process_Task_Force();
            TeamClass task(&type, &ai);
            ai.BuildUnit = ai.BuildShip = UNIT_NONE;
            YR::Tests::AIReachability::PlanMobile(ai);
            Check(ai.BuildUnit == tank.HeapID && ai.BuildShip == ship.HeapID,
                "one mixed task force creates independent land and naval requests");
            ai.BuildShip = UNIT_NONE;
            YR::Tests::AIReachability::PlanMobile(ai);
            Check(ai.BuildUnit == tank.HeapID && ai.BuildShip == ship.HeapID,
                "an outstanding land request does not block replenishing a naval order");
            ai.Buildings.Delete(&harbor);
            ai.Buildings.Delete(&first);
            first.IsInLimbo = harbor.IsInLimbo = true;
        }
        ai.BuildShip = ship.HeapID;
        const bool started = start(first);
        harbor.Factory_AI();
        Check(started && harbor.Factory && harbor.Factory != first.Factory &&
            harbor.Factory == *ai.AI_Production_Slot(RTTI_UNITTYPE, true) &&
            harbor.Factory->Get_Object() && harbor.Factory->Get_Object()->TClass == &ship &&
            first.Factory->Get_Object() && first.Factory->Get_Object()->TClass == &tank,
            "one AI produces a tank and a ship concurrently with parallel queues disabled");
        cancel(harbor);
        Check(ai.BuildShip == UNIT_NONE && ai.BuildUnit == tank.HeapID &&
            !*ai.AI_Production_Slot(RTTI_UNITTYPE, true) && first.Factory == *lane,
            "cancelling the navy leaves the pending tank and its factory intact");
        ai.BuildShip = ship.HeapID;
        cancel(first);
        Check(ai.BuildShip == ship.HeapID && ai.BuildUnit == UNIT_NONE,
            "cancelling land production preserves the ship request");
        ai.Clear_AI_Mobile_Request(&ship);
        {
            VehicleOrder jumpjet("AIJET");
            HouseClass saved(&country);
            const auto crc = [&] { CRCEngine digest; saved.Compute_CRC(digest); return digest(); };
            const auto empty = crc();
            saved.BuildUnit = tank.HeapID;
            const auto ground = crc();
            saved.BuildShip = ship.HeapID;
            const auto navy = crc();
            saved.BuildAirportUnit = jumpjet.HeapID;
            const auto airport = crc();
            saved.JustBuiltShip = ship.HeapID;
            Check(empty != ground && ground != navy && navy != airport && airport != crc(),
                "pending mobile lanes and the last naval product contribute independently to the simulation CRC");
            const bool restored = NativeSaveStateCheck::RoundTrip(saved, [&] {
                saved.BuildUnit = saved.BuildShip = saved.BuildAirportUnit = saved.JustBuiltShip = UNIT_NONE;
                // Anger and scouting records refer to the existing houses.
                Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&country), &country);
                Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&ai), &ai);
                Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&rival), &rival);
            });
            Check(restored && saved.BuildUnit == tank.HeapID && saved.BuildShip == ship.HeapID &&
                saved.BuildAirportUnit == jumpjet.HeapID && saved.JustBuiltShip == ship.HeapID,
                "house stream preserves land, ship and airport requests and the last naval delivery");
        }
    }
    tank.Naval = true;
    Check(!start(first) && !*ai.AI_Production_Slot(RTTI_UNITTYPE, false), "mismatched factories cannot reserve a queue");
    tank.Naval = false;
    ai.IsHuman = true;
    Check(start(first) && start(second), "AI queue setting leaves player orders alone");
    cancel(first); cancel(second);
}

// Default construction registers the mobile object without creating a COM
// locomotor. The borrowed type and owner have no permanent tracking entry.
template<class Entity>
struct RegisteredMobile final : Entity {
    template<class Type>
    RegisteredMobile(Type& type, HouseClass& owner, bool limbo = false) {
        this->Class = &type;
        this->House = &owner;
        this->IsInLimbo = limbo;
    }
    ~RegisteredMobile() override { this->IsInLimbo = true; this->Class = nullptr; this->House = nullptr; }
};
using RegisteredUnit = RegisteredMobile<UnitClass>;

void GarrisonQueue(HouseTypeClass& country)
{
    // A real FootClass is required here. The ordinary Product fixture
    // deliberately has no locomotor, recruitment state or AI job.
    struct Defender final : InfantryTypeClass {
        using InfantryTypeClass::InfantryTypeClass;
        ObjectClass* Create_One_Of(HouseClass* owner) const override {
            return new RegisteredMobile<InfantryClass>(*const_cast<Defender*>(this), *owner, true);
        }
    } defender("AIDEFENDER");
    defender.Cost = 100;
    HouseClass ai(&country);
    ai.IsStarted = true;
    ai.Credits = 2000;
    BuildingTypeClass barracks("AIBARRACKS");
    barracks.ToBuild = RTTI_INFANTRYTYPE;
    BuildingClass first(&barracks, &ai), second(&barracks, &ai);
    first.CurrentMission = second.CurrentMission = MISSION_GUARD;
    first.Strength = second.Strength = 100;
    first.IsInLimbo = second.IsInLimbo = false;
    first.IsActive = second.IsActive = true;
    auto* product = GameExtensions::AIField::StartDefender(first, defender);
    Check(product && first.Factory && first.Factory->Get_Object() == product &&
        *ai.AI_Production_Slot(RTTI_INFANTRYTYPE, false) == first.Factory &&
        !ai.InfantryFactory && ai.BuildInfantry == defender.HeapID,
        "garrison defender uses only the ordinary AI barracks factory");
    Check(!GameExtensions::AIField::StartDefender(second, defender) && !second.Factory,
        "a second barracks cannot pick up an outstanding garrison order");
    for (auto* site : { &first, &second }) {
        if (site->Factory) {
            site->Factory->Abandon();
            delete site->Factory;
            site->Factory = nullptr;
        }
        site->IsInLimbo = true;
    }
    Check(ai.BuildInfantry == INFANTRY_NONE && !*ai.AI_Production_Slot(RTTI_INFANTRYTYPE, false),
        "a cancelled garrison order releases the AI slot and pending infantry");
}

void TeamLimits(RulesClass& rules, ScenarioClass& scenario, HouseTypeClass& country)
{
    Session.Type = GAME_SKIRMISH;
    HouseClass ai(&country);
    ai.IsHuman = false;
    ai.Difficulty = DIFF_NORMAL;
    UnitTypeClass tank("TEAMTANK");
    BuildingTypeClass plant("TEAMPLANT"), deployed("TEAMDEPLOYED");
    plant.ToBuild = RTTI_UNITTYPE;
    plant.Ownable = tank.Ownable = 1;
    BuildingClass factory(&plant, &ai);
    factory.IsInLimbo = false;
    ai.Buildings.Add(&factory);
    TaskForceClass force("LIMITFORCE");
    TeamTypeClass team("LIMITTEAM");
    team.TaskForce = &force;
    force.ClassCount = 1;
    force.Members[0] = EnlistedMemberClass(2, &tank);
    const auto allowed = [&] { return ai.Can_Create_Team(&team); };

    Check(allowed(), "unlimited team production remains available");
    tank.BuildLimit = 2;
    Check(allowed(), "an exact team limit is usable");
    ai.UQuantity.Increment(tank.HeapID);
    Check(!allowed(), "team creation checks the full requested quantity");
    ai.UQuantity.Clear();
    tank.DeploysInto = &deployed;
    ai.BQuantity.Increment(deployed.HeapID);
    Check(!allowed(), "team availability counts deployed forms");
    tank.BuildLimit = -2;
    Check(allowed(), "lifetime team limit ignores the deployed form");
    ai.PUQuantity.Increment(tank.HeapID);
    Check(!allowed(), "lifetime production reduces remaining team slots");
    tank.BuildLimit = INT_MIN;
    Check(allowed(), "lifetime team limit handles INT_MIN");
    tank.DeploysInto = nullptr;
    tank.BuildLimit = 2;
    force.ClassCount = 2;
    force.Members[1] = EnlistedMemberClass(1, &tank);
    Check(!allowed(), "duplicate rows share a single limit");
    tank.BuildLimit = 3;
    Check(allowed(), "duplicate rows at the exact limit fit");
    force.Members[1] = EnlistedMemberClass(1, nullptr);
    Check(!allowed(), "missing member references are rejected");
    force.ClassCount = 1;
    tank.BuildLimit = 0;
    Check(!allowed(), "zero disables new production");
    InfantryTypeClass infantry("TEAMINF");
    infantry.Ownable = 1;
    plant.ToBuild = RTTI_INFANTRYTYPE;
    force.Members[0] = EnlistedMemberClass(1, &infantry);
    infantry.BuildLimit = 1;
    Check(allowed(), "infantry slots use a barracks");
    ai.IQuantity.Increment(infantry.HeapID);
    Check(!allowed(), "owned infantry occupy team slots");
    infantry.BuildLimit = -1;
    ai.PIQuantity.Increment(infantry.HeapID);
    Check(!allowed(), "infantry lifetime production occupies team slots");
    AircraftTypeClass aircraft("TEAMAIR");
    aircraft.Ownable = 1;
    plant.ToBuild = RTTI_AIRCRAFTTYPE;
    force.Members[0] = EnlistedMemberClass(1, &aircraft);
    aircraft.BuildLimit = 1;
    Check(allowed(), "aircraft slots use an aircraft factory");
    ai.AQuantity.Increment(aircraft.HeapID);
    Check(!allowed(), "owned aircraft occupy team slots");
    aircraft.BuildLimit = -1;
    ai.PAQuantity.Increment(aircraft.HeapID);
    Check(!allowed(), "aircraft lifetime production occupies team slots");
    aircraft.BuildLimit = INT_MIN;
    Check(allowed() && ai.Can_Build(&aircraft, true, false) == 1 && !ai.FUN_0050B370(&aircraft),
        "aircraft team, factory and queue agree at the minimum signed limit");
    plant.ToBuild = RTTI_UNITTYPE;
    force.Members[0] = EnlistedMemberClass(2, &tank);

    CCINIClass config;
    config.Put_String("GlobalControls", "AllowBypassBuildLimit", "yes, no, 0");
    rules.General(config);
    ai.Difficulty = DIFF_HARD;
    Check(ai.AI_Difficulty() == DIFF_EASY && allowed(), "easy opponent reads the first switch");
    ai.IsHuman = true;
    Check(!allowed(), "human houses cannot use the AI bypass");
    ai.IsHuman = false;
    factory.IsInLimbo = true;
    Check(!allowed(), "bypass cannot supply a missing factory");
    factory.IsInLimbo = false;
    ai.Difficulty = DIFF_NORMAL;
    Check(ai.AI_Difficulty() == DIFF_NORMAL && !allowed(), "normal opponent reads the second switch");
    ai.Difficulty = DIFF_EASY;
    Check(ai.AI_Difficulty() == DIFF_HARD && !allowed(), "hard opponent reads the third switch");
    CCINIClass overlay;
    overlay.Put_String("GlobalControls", "AllowBypassBuildLimit", "false,,TRUE");
    rules.General(overlay);
    Check(allowed(), "map-only override selects hard");
    CCINIClass partial;
    partial.Put_String("GlobalControls", "AllowBypassBuildLimit", "invalid,1");
    rules.General(partial);
    CCINIClass absent;
    rules.General(absent);
    {
        CCINIClass lobby,overrideFog;
        lobby.Put_String("MultiplayerDialogSettings","FogOfWar","yes");
        lobby.Put_String("General","FogOfWar","falsehood");
        rules.MPlayer(lobby);
        Check(rules.FogOfWar,"invalid General fog leaves the multiplayer default");
        lobby.Put_String("General","FogOfWar","no");
        rules.MPlayer(lobby);
        Check(!rules.FogOfWar,"startup General fog overrides multiplayer before lobby copy");
        overrideFog.Put_String("General","FogOfWar","TRUE");
        rules.MPlayer(overrideFog);
        Check(rules.FogOfWar,"startup honors explicit fog without multiplayer section");
        rules.General(absent);
        Check(rules.FogOfWar,"missing fog retains the effective setting");
        rules.General(lobby);
        Check(!rules.FogOfWar,"map General fog overrides the prior layer");
    }
    Check(!rules.AllowBypassBuildLimit[0] && rules.AllowBypassBuildLimit[1] && rules.AllowBypassBuildLimit[2],
        "missing and invalid slots retain prior settings without shifting indices");
    IStream* stream = nullptr;
    RulesClass restored;
    const bool loaded = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
        SUCCEEDED(rules.Save(stream)) && SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) &&
        SUCCEEDED(restored.Load(stream)) && SUCCEEDED(Swizzler.Reset());
    Check(loaded && !restored.AllowParallelAIQueues && !restored.AllowBypassBuildLimit[0] && restored.AllowBypassBuildLimit[1] &&
        restored.AllowBypassBuildLimit[2], "native rules round trip keeps AI controls");
    if (stream) stream->Release();

    Session.Type = GAME_NORMAL;
    scenario.Difficulty = DIFF_HARD;
    Check(ai.AI_Difficulty() == DIFF_HARD && allowed(), "campaign uses the selected scenario difficulty");
    scenario.Difficulty = DIFF_EASY;
    Check(!allowed(), "campaign ignores the skirmish handicap for AI switches");
    RegisteredUnit recruit(tank, ai);
    recruit.CurrentMission = recruit.MissionQueue = MISSION_NONE;
    recruit.Strength = 10;
    recruit.IsActive = true;
    recruit.IsTeamRecruitable = recruit.IsAutocreateRecruitable = true;
    Check(!allowed(), "one recruit cannot satisfy two slots");
    tank.BuildLimit = 2;
    ai.UQuantity.Increment(tank.HeapID);
    Check(allowed(), "one recruit plus one build slot can fill a campaign team");
    recruit.AIJob.id = 1;
    recruit.AIJob.kind = 2;
    Check(!recruit.Is_Recruitable(&ai) && !allowed(),
        "a team cannot count a defender already reserved for a bunker");
    recruit.AIJob = {};
    recruit.IsInLimbo = true;
    Check(!allowed(), "limbo members cannot cover the missing slot");
    recruit.IsInLimbo = false;
    factory.IsInLimbo = true;
    Check(!allowed(), "no factory requires enough existing recruits");
    force.Members[0].Quantity = 1;
    Check(allowed(), "fully recruitable campaign team needs no factory");
    ai.Buildings.Delete(&factory);
    scenario.Difficulty = DIFF_NORMAL;
}

void HijackerAudit(HouseClass& owner, HouseTypeClass& country)
{
    InfantryOrder thief("LIMITTHIEF"); VehicleOrder stolenType("LIMITSTOLEN");
    thief.IsVehicleThief = true; thief.BuildLimit = 1;
    {
        RegisteredUnit stolen(stolenType, owner);
        stolen.EnteredByInfType = static_cast<InfantryType>(thief.HeapID);
        Check(owner.Can_Build(&thief, true, false) == -1 && owner.FUN_0050B370(&thief),
            "the existing hijacker behavior counts passengers hidden inside stolen vehicles");
        HouseClass other(&country); stolen.House = &other;
        Check(owner.Can_Build(&thief, true, false) == 1 && !owner.FUN_0050B370(&thief) && other.FUN_0050B370(&thief),
            "hijacker ownership follows the current stolen vehicle owner");
        stolen.House = &owner; thief.BuildLimit = 2;
        Product infantry(thief, owner, RTTI_INFANTRY);
        Check(owner.Can_Build(&thief, true, false) == -1 && owner.FUN_0050B370(&thief),
            "visible and hidden hijackers both consume their shared type limit");
    }
    Check(!owner.FUN_0050B370(&thief), "removing a stolen vehicle releases its hidden hijacker contribution");
}
}

static void BuildTiming(RulesClass &rules, HouseClass &owner)
{
    VehicleOrder type("BTTANK");
    CCINIClass ini;
    ini.Put_Int(type.Name(), "Cost", 1000);
    rules.BuildSpeedBias = 1;
    rules.MultipleFactory = 0.5f;
    rules.LowPowerPenaltyModifier = 1;
    rules.MinLowPowerProductionSpeed = 0.25f;
    rules.MaxLowPowerProductionSpeed = 0.75f;
    owner.Power = owner.Drain = 100;
    owner.UnitFactories = 1;
    owner.NumShipyards = 4;
    Check(type.TechnoTypeClass::Read_INI(ini) && type.Time_To_Build() == TICKS_PER_MINUTE,
        "unconfigured timing uses real cost and global build speed");
    Product product(type, owner, RTTI_UNIT);
    Check(product.Time_To_Build() == TICKS_PER_MINUTE, "shipyards never accelerate land units");
    ini.Put_Int(type.Name(), "BuildTime.Cost", 500);
    ini.Put_String(type.Name(), "BuildTime.Speed", "2.0");
    ini.Put_String(type.Name(), "BuildTime.MultipleFactory", "0.75");
    ini.Put_String(type.Name(), "BuildTime.LowPowerPenalty", "0.5");
    ini.Put_String(type.Name(), "BuildTime.MinLowPower", "0.625");
    ini.Put_String(type.Name(), "BuildTime.MaxLowPower", "0.875");
    Check(type.TechnoTypeClass::Read_INI(ini) && type.Cost == 1000 && type.Time_To_Build() == TICKS_PER_MINUTE,
        "per-type build speed and nominal cost do not change the purchase price");
    owner.Power = 0;
    Check(product.Time_To_Build() == int(TICKS_PER_MINUTE / 0.625), "low power uses local minimum speed");
    owner.Power = 50;
    Check(product.Time_To_Build() == int(TICKS_PER_MINUTE / 0.75), "local penalty scales missing power");
    owner.Power = 99;
    Check(product.Time_To_Build() == int(TICKS_PER_MINUTE / 0.875), "local maximum applies only below full power");
    owner.Power = 100;
    owner.UnitFactories = 3;
    Check(product.Time_To_Build() == int(int(TICKS_PER_MINUTE * 0.75) * 0.75),
        "multiple factories truncate once per extra factory");
    CCINIClass layer;
    layer.Put_Int(type.Name(), "BuildTime.Cost", 0);
    Check(type.TechnoTypeClass::Read_INI(layer) && product.Time_To_Build() == 0 && type.BuildTime.Speed == 2,
        "explicit zero and absent overrides survive a second rules layer");
    BuildingTypeClass wall("BTWALL");
    wall.IsWall = true;
    wall.Cost = 1000;
    rules.WallBuildSpeedCoefficient = 0.5f;
    owner.BuildingFactories = 1;
    Check(wall.Build_Time_For(owner) == TICKS_PER_MINUTE / 2, "walls inherit the global coefficient");
    wall.BuildTime.Speed = 1;
    Check(wall.Build_Time_For(owner) == TICKS_PER_MINUTE, "explicit wall speed is final");
}

static void FactionDefaults(RulesClass &rules)
{
    SideClass first("BTFIRST"), second("BTSECOND"), third("BTTHIRD"), side("BTFOURTH");
    InfantryTypeClass crew("BTCREW"), engineer("BTENG");
    BuildingTypeClass plant("BTPWR"), yard("BTYARD");
    HouseTypeClass country("BTNATION");
    AircraftTypeClass aircraft("BTAIR"), other("BTOTHER");
    UnitTypeClass tank("BTTANK2");
    AnimTypeClass canopy("BTCHUTE"), alternate("BTPARA");
    {
        using YR::ProductionAnimation::RoofAvailable;
        Check(!RoofAvailable<AnimTypeClass>(nullptr,false) && !RoofAvailable(&canopy,true),
            "roof falls back for unknown type and absent local shape");
        struct DelayedShape {
            mutable unsigned requests = 0;
            const void* Get_Image_Data() const { ++requests; return this; }
        } shape;
        Check(RoofAvailable(&shape,false) && !shape.requests && RoofAvailable(&shape,true) && shape.requests == 1,
            "roof loads delayed shape only for local selection");
    }
    tank.Cost = 600;
    crew.Cost = 200;
    CCINIClass ini;
    ini.Put_String(country.Name(), "Side", side.Name());
    ini.Put_String(country.Name(), "AI.PowerPlants", "UNKNOWN,BTPWR");
    ini.Put_String(country.Name(), "VeteranBuildings", "BTPWR,BTPWR");
    Check(country.Read_INI(ini) && country.Side == Sides.ID(&side), "country resolves the fourth side");
    HouseClass owner(&country);
    rules.AlliedCrew = &engineer;
    rules.AlliedSurvivorDivisor = 320;
    rules.Technician = &crew;
    Check(owner.Default_Crew() == &engineer && owner.Survivor_Divisor() == 320,
        "additional sides inherit the fallback personnel and divisor");
    ini.Put_String(side.Name(), "Crew", crew.Name());
    ini.Put_String(side.Name(), "Engineer", engineer.Name());
    ini.Put_String(side.Name(), "Technician", "<none>");
    ini.Put_String(side.Name(), "DefaultDisguise", crew.Name());
    ini.Put_Int(side.Name(), "SurvivorDivisor", 450);
    ini.Put_String(side.Name(), "AI.BaseDefenses", "BTYARD,UNKNOWN,BTPWR");
    ini.Put_String(side.Name(), "AI.BaseDefenseCounts", "2,4,7");
    ini.Put_String(side.Name(), "ParaDrop.Types", "BTCREW,INVALID,BTTANK2");
    ini.Put_String(side.Name(), "ParaDrop.Num", "2,9,1");
    ini.Put_String(side.Name(), "ParaDrop.Aircraft", aircraft.Name());
    ini.Put_String(side.Name(), "Parachute.Anim", canopy.Name());
    side.Read_Defaults(ini);
    auto drop = AresDrop::Resolve(owner, false);
    Check(drop.Size() == 3 && drop.At(0) == &crew && !drop.At(1) && drop.At(2) == &tank &&
        (*drop.Counts)[2] == 1 && AresDrop::Plane(owner) == &aircraft &&
        AresDrop::Chute(&owner, &tank) == &canopy, "side drop keeps mixed cargo aligned across missing IDs");
    CCINIClass variant;
    variant.Put_String(country.Name(), "ParaDrop.Aircraft", other.Name());
    variant.Put_String(country.Name(), "ParaDrop.Types", "BTTANK2");
    variant.Put_String(country.Name(), "StartInMultiplayer.Types", "BTTANK2");
    variant.Put_String(country.Name(), "StartInMultiplayer.WithConst", "yes");
    variant.Put_String(tank.Name(), "Parachute.Anim", alternate.Name());
    Check(country.Read_INI(variant) && tank.TechnoTypeClass::Read_INI(variant) &&
        AresDrop::Plane(owner) == &other && AresDrop::Resolve(owner, false).At(0) == &crew &&
        !AresDrop::Resolve(owner, true).Size() && AresDrop::Chute(&owner, &tank) == &alternate,
        "aircraft, paired cargo, American defaults and unit chute resolve independently");
    tank.Cost = 600;
    std::vector<StartRoster> rosters(2);
    rosters[0].Collect(owner);
    Check(rosters[0].Pick(99, 100) == &tank && StartRoster::Average(rosters, -1) == 600 &&
        StartRoster::Average(rosters, 240) == 240, "vehicle-only starts and fixed multiplayer budget");
    variant.Put_String(country.Name(), "StartInMultiplayer.Types", "BTCREW,BTTANK2");
    country.Read_INI(variant);
    rosters[1].Collect(owner);
    Check(StartRoster::Average(rosters, -1) == 400 && rosters[1].Pick(99, 100) == &crew,
        "participating rosters count each eligible type once");
    {
        // Exercise the MP game-mode entry used by spawn.ini, not just Create_Units.
        struct Mode final : MultiplayerGameMode {
            Mode() : MultiplayerGameMode(L"Battle", L"", "fixture.ini", "", true, 1) {}
            HouseClass *target = nullptr;
            StartRoster seen;
            int budget = -1;
            bool SpawnBaseUnits(HouseClass *, unsigned) override { return true; }
            bool GenerateStartingUnits(HouseClass *house, int &amount, StartRoster const &list) override {
                if (house == target) {
                    seen = list;
                    budget = amount;
                }
                amount = 0;
                return true;
            }
        } mode;
        mode.target = &owner;
        const auto savedRandom = Scen->RandomNumber;
        const int savedCount = Session.Options.UnitCount, savedCost = rules.StartingUnitCost;
        Session.Options.UnitCount = 10;
        rules.StartingUnitCost = 240;
        Check(mode.Create_Starting_Objects() && mode.budget == 2400 &&
              mode.seen.Vehicles == rosters[1].Vehicles && mode.seen.Infantry == rosters[1].Infantry,
              "battle mode passes the country's explicit roster and fixed ten-unit budget to placement");
        int unused = 2400;
        Check(mode.MultiplayerGameMode::GenerateStartingUnits(&owner, unused, StartRoster{}) && !unused,
              "empty starting roster skips placement without refunding the budget or stopping later houses");
        Session.Options.UnitCount = savedCount;
        rules.StartingUnitCost = savedCost;
        Scen->RandomNumber = savedRandom;
    }
    variant.Put_String(country.Name(), "StartInMultiplayer.Types", "<none>");
    country.Read_INI(variant);
    rosters[1].Collect(owner);
    Check(!rosters[1].Pick(0, 100), "explicit none disables starting units without selecting empty lists");
    Check(owner.Default_Crew() == &crew && owner.Default_Engineer() == &engineer &&
        !owner.Default_Technician() && owner.Default_Disguise() == &crew && owner.Survivor_Divisor() == 450,
        "side personnel, explicit none, disguise and survivor divisor override global defaults");
    Check(owner.Base_Defenses().Count() == 2 && owner.Base_Defenses()[0] == &yard &&
        owner.Base_Defenses()[1] == &plant, "defenses preserve order and skip missing types");
    Scen->Difficulty = DIFF_EASY;
    const int easy = owner.Base_Defense_Count();
    Scen->Difficulty = DIFF_NORMAL;
    const int normal = owner.Base_Defense_Count();
    Scen->Difficulty = DIFF_HARD;
    Check(easy == 2 && normal == 4 && owner.Base_Defense_Count() == 7,
        "base defense counts use easy, normal, hard order");
    Check(country.Starts_Veteran(plant.HeapID) && !country.Starts_Veteran(yard.HeapID) &&
        !country.Starts_Veteran(-1) && !country.Starts_Veteran(INT_MAX), "veteran building membership is bounded");
    {
        BuildingClass building(&plant, &owner);
        Check(building.Veterancy.Is_Veteran(), "a listed building starts at veteran rank");
        auto *saved = PlayerPtr;
        PlayerPtr = &owner;
        ++ScenarioInit;
        SidebarClass::StripClass tab{InitClass()};
        owner.BuildingFactories = 1;
        Check(tab.Add(RTTI_BUILDINGTYPE, plant.HeapID) && tab.BuildableCount == 1 &&
            tab.Buildables[0].InitialVeteran, "a listed building selects its veteran sidebar cameo");
        tab.Init_Clear();
        --ScenarioInit;
        PlayerPtr = saved;
        // The fixture runs outside a live match, so destruction skips this accounting.
        if (!GameActive && building.CountedAsOwned) owner.Tracking_Remove(&building);
    }
    owner.Control.TechLevel = 10;
    plant.CanAIBuildThis = false;
    yard.CanAIBuildThis = true;
    yard.AIBasePlanningSide = -1;
    yard.Ownable = 1u << country.House;
    yard.Level = 1;
    rules.BuildConst.Add(&yard);
    Check(StartRoster::Base(owner) == &yard, "pre-deployed start selects the first eligible yard");
    owner.Make_Base_Nodes();
    Check(owner.Base.Nodes.Count() == 8 && owner.Base.Nodes[0].Type == yard.HeapID &&
        int(owner.Base.Nodes[7].Type) == -1, "a one-building AI plan accepts the side defense markers");
    CCINIClass extra;
    extra.Put_String(yard.Name(), "AIBuildCounts", "1,2,3");
    extra.Put_String(yard.Name(), "AIExtraCounts", "0,0,0");
    yard.Read_AI_Counts(extra);
    owner.Make_Base_Nodes();
    Check(owner.Base.Nodes.Count() == 10 && owner.Base.Nodes[2].Type == yard.HeapID,
        "hard base plan includes two more copies of the first structure");
    Scen->Difficulty = DIFF_EASY;
    Check(yard.AI_Additional_Buildings(owner) == 0, "easy base plan uses the first count");
    Scen->Difficulty = DIFF_HARD;
    {
        // The first configured yard is absent; only the second is owned.
        // Neither is allowed to be rebuilt by this route.
        BuildingTypeClass absent("BT_OTHER_YARD");
        absent.CanAIBuildThis=true;
        absent.AIBasePlanningSide=-1;
        absent.Level=1;
        absent.Ownable=yard.Ownable;
        rules.BuildConst.Clear();
        rules.BuildConst.Add(&absent);
        rules.BuildConst.Add(&yard);
        CCINIClass route;
        route.Put_String("AITechRoutes","0","BT_ROUTE");
        route.Put_String("BT_ROUTE","Buildings",plant.Name());
        route.Put_String(country.Name(),"AI.TechRoutes","BT_ROUTE");
        route.Put_String(country.Name(),"AI.TechRouteChances","100%");
        GameExtensions::TechRoutes::Configure(GameExtensions::AIIni::Layers(&route));
        Check(!GameExtensions::TechRoutes::Allows(owner,yard) && GameExtensions::TechRoutes::Allows(owner,plant),
            "route denies rebuilding a yard independently of the planning anchor");
        std::vector<uint32_t> snapshot;
        GameExtensions::TechRoutes::Capture(snapshot);
        BuildingClass live(&yard,&owner);
        live.IsActive=live.IsDown=true;
        live.IsInLimbo=false;
        live.Strength=1;
        live.CurrentMission=MISSION_CONSTRUCTION;
        owner.ConYards.Add(&live);
        owner.Make_Base_Nodes();
        Check(owner.Base.Nodes.Count()==8 && owner.Base.Nodes[0].Type==yard.HeapID &&
            !GameExtensions::TechRoutes::Allows(owner,yard),"route keeps one owned construction anchor without extra copies");
        live.CurrentMission=MISSION_DECONSTRUCTION;
        owner.Make_Base_Nodes();
        Check(!owner.Base.Nodes.Count(),"selling yard cannot seed planning");
        live.CurrentMission=MISSION_GUARD;
        live.IsInLimbo=true;
        owner.Make_Base_Nodes();
        Check(!owner.Base.Nodes.Count(),"limbo yard cannot seed planning");
        live.IsInLimbo=false;
        live.IsDown=false;
        owner.Make_Base_Nodes();
        Check(!owner.Base.Nodes.Count(),"removed yard cannot seed planning");
        live.IsDown=true;
        live.Strength=0;
        owner.Make_Base_Nodes();
        Check(!owner.Base.Nodes.Count(),"destroyed yard cannot seed planning");
        live.Strength=1;
        {
            HouseClass otherOwner(&country);
            live.House=&otherOwner;
            owner.Make_Base_Nodes();
            Check(!owner.Base.Nodes.Count(),"foreign yard in a stale roster cannot seed planning");
            live.House=&owner;
        }
        GameExtensions::TechRoutes::Clear();
        Check(GameExtensions::TechRoutes::Restore(snapshot) && !GameExtensions::TechRoutes::Allows(owner,yard),
            "restoring a route restores the ban without caching an old anchor");
        snapshot.pop_back();
        Check(!GameExtensions::TechRoutes::Restore(snapshot) && !GameExtensions::TechRoutes::Allows(owner,yard),
            "incomplete route data cannot replace active eligibility");
        owner.Make_Base_Nodes();
        Check(owner.Base.Nodes.Count()==8,"reinstated yard restores the anchor on regeneration");
        owner.ConYards.Delete(&live);
        live.IsDown=false;
        live.IsInLimbo=true;
        if (!GameActive && live.CountedAsOwned) owner.Tracking_Remove(&live);
        GameExtensions::TechRoutes::Clear();
    }
    rules.BuildConst.Clear();
    CCINIClass art;
    art.Put_String("IMAGETEST", "DockUnloadCell", "-1, 2");
    art.Put_Int("IMAGETEST", "DockUnloadFacing", 19);
    yard.Read_Dock(art, "IMAGETEST");
    Check(yard.DockUnloadCell.X == -1 && yard.DockUnloadCell.Y == 2 && yard.DockUnloadFacing == 19,
        "refinery docking uses the image offset and 32-way facing");
    art.Put_String("IMAGETEST", "DockUnloadCell", "5");
    art.Put_Int("IMAGETEST", "DockUnloadFacing", 32);
    yard.Read_Dock(art, "IMAGETEST");
    Check(yard.DockUnloadCell.X == -1 && yard.DockUnloadFacing == 19, "invalid dock fields preserve previous art");
    CCINIClass harvest;
    harvest.Put_Int(tank.Name(), "Harvester.LongScan", 12);
    harvest.Put_Int(tank.Name(), "Harvester.ShortScan", 2);
    harvest.Put_Int(tank.Name(), "Harvester.TooFarDistance", 0);
    harvest.Put_Int(tank.Name(), "Harvester.KickDelay", -1);
    Check(tank.TechnoTypeClass::Read_INI(harvest) && tank.Harvest.Long(8) == 12 &&
        tank.Harvest.Short(9) == 2 && tank.Harvest.TooFarDistance == 0 && !tank.Harvest.Due(80, 10, 2),
        "harvester range overrides preserve zero distance and disable periodic wakeup");
    Check(crew.Harvest.Due(8, 5, 2) && !crew.Harvest.Due(7, 5, 2) &&
        !crew.Harvest.Due(10, 5, INT_MAX), "inherited wake interval avoids signed overflow");
    plant.Level = 1;
    plant.IsUnbuildable = false;
    plant.BuildLimit = 1;
    plant.Prerequisite.Add(yard.HeapID);
    Check(!owner.Choose_Power_Plant(), "power selection enforces prerequisites for AI");
    owner.ABQuantity.Increment(yard.HeapID);
    Check(owner.Choose_Power_Plant() == &plant, "power selection uses the active building counter");
    owner.BQuantity.Increment(plant.HeapID);
    Check(!owner.Choose_Power_Plant(), "power selection respects exhausted build limits");
    owner.BQuantity.Clear();

    IStream *stream = nullptr;
    LARGE_INTEGER zero{};
    bool loaded = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
        SUCCEEDED(side.Save(stream, FALSE)) && SUCCEEDED(country.Save(stream, FALSE)) &&
        SUCCEEDED(stream->Seek(zero, STREAM_SEEK_SET, nullptr)) &&
        SUCCEEDED(side.Load(stream)) && SUCCEEDED(country.Load(stream));
    if (loaded) {
        AbstractClass *types[] = {&crew, &engineer, &plant, &yard, &tank, &aircraft, &other, &canopy};
        for (auto *type : types)
            loaded = loaded && SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(type), type));
        loaded = loaded && SUCCEEDED(Swizzler.Reset());
    }
    if (stream) stream->Release();
    Swizzler.Discard();
    Check(loaded && AresDrop::Plane(owner) == &other && AresDrop::Resolve(owner, false).At(2) == &tank &&
        AresDrop::Chute(&owner, &crew) == &canopy && country.StartWithConstructionYard && country.HasStartingUnits,
        "save restores aircraft, mixed payload, chute and initial base");
    country.Detach(&other);
    side.Detach(&tank);
    Check(AresDrop::Plane(owner) == &aircraft && !AresDrop::Resolve(owner, false).At(2),
        "removed transport falls back and detached cargo leaves its slot vacant");
    Check(loaded && owner.Default_Crew() == &crew && owner.Default_Engineer() == &engineer &&
        !owner.Default_Technician() && country.Starts_Veteran(plant.HeapID) &&
        owner.Base_Defenses().Count() == 2 && owner.Base_Defenses()[0] == &yard &&
        owner.Base_Defense_Count() == 7 && owner.Choose_Power_Plant() == &plant,
        "side and country save round trip restores type references, counts and veteran bits");

    CCINIClass layer;
    layer.Put_Int(side.Name(), "SurvivorDivisor", 0);
    layer.Put_String(side.Name(), "AI.BaseDefenseCounts", "5");
    layer.Put_String(country.Name(), "VeteranBuildings", "<none>");
    side.Read_Defaults(layer);
    Check(country.Read_INI(layer) && !country.Starts_Veteran(plant.HeapID) && owner.Survivor_Divisor() == 0 &&
        owner.Default_Crew() == &crew && owner.Base_Defense_Count() == 5 && owner.Choose_Power_Plant() == &plant,
        "map layer clears veteran membership, preserves other defaults and repeats a short difficulty list");
    side.Detach(&yard);
    country.Detach(&plant);
    Check(owner.Base_Defenses().Count() == 1 && owner.Base_Defenses()[0] == &plant && !owner.Choose_Power_Plant(),
        "detached types leave no stale defense or power references");
    rules.AlliedCrew = rules.Technician = nullptr;
}

static void PreviewChanges()
{
    Check(MapPreviewClass::LoadingFrame(Rect(560, 240, 800, 600)) == Rect(1059, 619, 216, 166) &&
          MapPreviewClass::LoadingFrame(Rect(112, 84, 800, 600)) == Rect(611, 463, 216, 166),
          "loading preview follows the centered 800 panel at 1920x1080 and 1024x768");
    Check(MapPreviewClass::LoadingFrame(Rect(0, 0, 800, 600)) == Rect(499, 379, 216, 166) &&
          MapPreviewClass::LoadingFrame(Rect(0, 0, 640, 480)) == Rect(385, 270, 200, 200),
          "loading preview keeps the original offsets at native sizes");
    CCINIClass header;
    header.Put_String("Header", "Waypoint1", "17");
    const TPoint2D<int> fallback(9, 13);
    Check(header.Get_Point("Header", "Waypoint1", fallback) == fallback,
        "D124 incomplete waypoint coordinates return the entire fallback");
    const TPoint3D<int> offset(3, 4, 5);
    const TPoint3D<float> position(1.5f, 2.5f, 3.5f);
    header.Put_String("Header", "Short", "1,2");
    Check(header.Get_Point("Header", "Short", offset) == offset &&
        header.Get_Point("Header", "Short", position) == position,
        "D124 partial triples never use an uninitialized component");
    {
        const auto oldSession = Session.Type;
        ScenarioClass map;
        header.Put_Int("Header", "NumberStartingPoints", 2);
        header.Put_String("Header", "Waypoint2", " 17 , -13");
        header.Put_Int("Header", "NumCoopHumanStartSpots", 2);
        map.NumberStartingPoints = 0;
        Session.Type = GAME_NORMAL;
        map.ReadStartPoints(header, true);
        Check(map.NumberStartingPoints == 0, "D124 campaign loading ignores multiplayer header positions");
        map.ReadStartPoints(header);
        Check(map.NumberStartingPoints == 2 && map.StartingPoints[0] == Point2D(0, 0) &&
            map.StartingPoints[1] == Point2D(17, -13), "D124 preview still reads valid positions before selecting a mode");
        Session.Type = GAME_SKIRMISH;
        header.Put_String("Header", "Waypoint1", "9,13");
        map.ReadStartPoints(header, true);
        Check(map.StartingPoints[0] == Point2D(9, 13) && map.NumCoopHumanStartSpots == 2,
            "D124 skirmish loading preserves valid map starting points");
        header.Put_Int("Header", "NumberStartingPoints", 9);
        header.Put_Int("Header", "NumCoopHumanStartSpots", 0);
        map.ReadStartPoints(header);
        Check(!map.NumberStartingPoints && map.NumCoopHumanStartSpots == 4,
            "D124 invalid header counts do not overflow the start array or leave zero co-op slots");
        Session.Type = oldSession;
    }
    MapPreviewClass preview;
    auto load = [&](int width, unsigned char shade) {
        CCINIClass ini;
        ini.Put_String("Map", "Theater", "TEMPERATE");
        ini.Put_Rect("Preview", "Size", Rect(0, 0, width, 1));
        unsigned char data[1024] = {};
        BufferPipe output(data, sizeof(data));
        LZOPipe encoder(LZOPipe::COMPRESS);
        encoder.Put_To(&output);
        unsigned char rgb[6] = {shade, shade, shade, shade, shade, shade};
        const int body = encoder.Put(rgb, width * 3);
        const int bytes = body + encoder.End();
        ini.Put_UUBlock("PreviewPack", data, bytes);
        if (!preview.Read_INI(ini)) return false;
        auto *surface = preview.Get_Preview_Surface();
        return surface && surface->Get_Width() == width &&
            surface->Get_Pixel(Point2D(width - 1, 0)) == DSurface::Build_Hicolor_Pixel(shade, shade, shade);
    };
    Check(load(1, 0), "decode a preview following the Map section without a live menu");
    Check(load(2, 255), "another map replaces the dimensions and pixels of the previous preview");
    CCINIClass empty;
    Check(!preview.Read_INI(empty) && !preview.Get_Preview_Surface(), "missing map preview clears the previous image");
    empty.Put_Rect("Preview", "Size", Rect(0, 0, 9000, 1));
    empty.Put_String("PreviewPack", "1", "AAAA");
    Check(!preview.Read_INI(empty) && !preview.Get_Preview_Surface(), "oversized previews stay blank");
}

static void SidebarChanges(HouseClass &owner, HouseTypeClass &country)
{
    auto *saved = PlayerPtr;
    PlayerPtr = &owner;
    ++ScenarioInit;
    SidebarClass::StripClass tab{InitClass()};
    std::vector<std::unique_ptr<UnitTypeClass>> units;
    for (int i = 0; i < 96; ++i) {
        char name[24];
        sprintf_s(name, "TAB%03d", i);
        auto &type = *units.emplace_back(std::make_unique<UnitTypeClass>(name));
        type.Cost = 500 - i;
        type.Naval = false;
    }
    auto *factoryCount = owner.Factory_Counter(RTTI_UNITTYPE, false);
    const int previousCount = *factoryCount;
    *factoryCount = 0;
    Check(!tab.Add(RTTI_UNITTYPE, units[0]->HeapID), "no land factory means no construction option");
    *factoryCount = 1;
    country.VeteranUnits.Add(units.back().get());
    for (auto &unit : units) tab.Add(RTTI_UNITTYPE, unit->HeapID);
    Check(tab.BuildableCount == 96 && tab.Buildables.size() == 96, "sidebar grows beyond the legacy 75 entries");
    int veterans = 0;
    for (auto &entry : tab.Buildables)
        if (entry.InitialVeteran) veterans += entry.BuildableID == units.back()->HeapID ? 1 : 100;
    Check(veterans == 1, "only the designated starting veteran has the alternate cameo");
    Check(!tab.Add(RTTI_UNITTYPE, units[0]->HeapID), "duplicate entries remain suppressed after growth");
    tab.Init_Clear();
    Check(tab.Buildables.empty() && tab.BuildableCount == 0, "scenario reset drops all tab entries");
    country.VeteranUnits.Clear();
    *factoryCount = previousCount;
    --ScenarioInit;
    PlayerPtr = saved;
}

static void TooltipBounds()
{
    ToolTipManager tips(nullptr);
    ToolTip area;
    area.ID = 500;
    area.Region = Rect(0, 0, 1752, 1048);
    tips.Add(&area);
    area.ID = 1000;
    area.Region = Rect(1752, 160, 60, 48);
    tips.Add(&area);
    area.ID = 1001;
    area.Region = Rect(1812, 160, 60, 48);
    tips.Add(&area);
    Point2D map(1751, 164), first(1752, 164), second(1812, 164), past(1812, 208);
    const auto *terrain = tips.Find_From_Pos(map);
    const auto *left = tips.Find_From_Pos(first);
    const auto *right = tips.Find_From_Pos(second);
    Check(terrain && terrain->ID == 500 && left && left->ID == 1000 && right && right->ID == 1001 &&
        !tips.Find_From_Pos(past), "sidebar and map tooltip regions do not share edge pixels");
}

static void CountriesChecks()
{
    HouseTypeClass a("SEL_A"), b("SEL_B"), c("SEL_C");
    CCINIClass config;
    config.Put_String(a.Name(), "Multiplay", "yes");
    config.Put_String(b.Name(), "Multiplay", "yes");
    config.Put_String(c.Name(), "Multiplay", "yes");
    config.Put_Int(a.Name(), "ListIndex", 10);
    config.Put_Int(b.Name(), "ListIndex", -1);
    config.Put_Int(c.Name(), "ListIndex", 5);
    config.Put_Int(a.Name(), "RandomSelectionWeight", 0);
    config.Put_Int(b.Name(), "RandomSelectionWeight", 1);
    config.Put_Int(c.Name(), "RandomSelectionWeight", 0);
    config.Put_Int(b.Name(), "AIRandomSelectionWeight", 0);
    config.Put_Int(c.Name(), "AIRandomSelectionWeight", 1);
    config.Put_String(c.Name(), "MenuText.Status", "STT:MyCountry");
    config.Put_String(c.Name(), "File.Flag", "testflag.pcx");
    a.Read_INI(config);
    b.Read_INI(config);
    c.Read_INI(config);
    a.UIName = b.UIName = c.UIName = L"Selection";
    HouseTypeClass *pool[YR::ECS::Country::Slots];
    Check(HouseTypeClass::Menu_Countries(pool) == 2 && pool[0] == &c && pool[1] == &a &&
        !strcmp(c.MenuStatus, "STT:MyCountry") && !strcmp(c.FlagFile, "testflag.pcx"),
        "country order, status label and flag respect the menu configuration");
    Check(HouseTypeClass::Pick_Country(false) == b.House && HouseTypeClass::Pick_Country(true) == c.House,
        "hidden countries can participate in human and AI draws independently");
    c.ListIndex = a.ListIndex;
    Check(HouseTypeClass::Menu_Countries(pool) == 2 && pool[0] == &a && pool[1] == &c,
        "country list breaks ties in registration order");
    c.RandomWeight = a.RandomWeight = INT_MAX;
    const auto pick = HouseTypeClass::Pick_Country(false);
    Check(pick == a.House || pick == b.House || pick == c.House, "large combined country weights stay in range");

    namespace Country = YR::ECS::Country;
    bool voices = true;
    for (int id = 0; id < Country::Slots; ++id) for (int line = 1; line <= 8; ++line) {
        const int code = Country::Taunt(id, line);
        voices &= unsigned(code) <= 255 && Country::Voice(static_cast<unsigned char>(code)) == id &&
            Country::Line(static_cast<unsigned char>(code)) == line && (id >= 16 || code == id * 16 + line);
    }
    Check(voices && Country::Taunt(-1, 1) < 0 && Country::Taunt(32, 8) < 0 &&
        Country::Taunt(0, 0) < 0 && Country::Taunt(0, 9) < 0,
        "all 256 country and taunt combinations round trip and preserve original bytes");

    const int start = HouseTypes.Count();
    if (start > 16) { Check(false, "country boundary fixture has free slots"); return; }
    std::unique_ptr<HouseTypeClass> extra[Country::Slots + 1];
    a.RandomWeight = b.RandomWeight = c.RandomWeight = 0;
    a.AIRandomWeight = b.AIRandomWeight = c.AIRandomWeight = 0;
    for (int id = start; id <= Country::Slots; ++id) {
        char name[24];
        sprintf_s(name, "SEL_TEST_%d", id);
        extra[id] = std::make_unique<HouseTypeClass>(name);
        auto& t = *extra[id];
        t.IsMultiplay = id == 16 || id == 31 || id == 32;
        t.UIName = L"High country";
        t.ListIndex = id + 100;
        t.RandomWeight = id == 16 || id == 32;
        t.AIRandomWeight = id == 31 || id == 32;
    }
    Check(HouseTypeClass::Menu_Countries(pool) == 4 && pool[2] == extra[16].get() && pool[3] == extra[31].get() &&
        HouseTypeClass::Pick_Country(false) == 16 && HouseTypeClass::Pick_Country(true) == 31,
        "menu and both weighted draws include slots 16 and 31 but exclude slot 32");
    config.Put_String("SEL_MASK", "Owner", "SEL_TEST_16,SEL_TEST_31,SEL_TEST_32");
    Check(unsigned(config.Get_Owners("SEL_MASK", "Owner", 0)) == 0x80010000u,
        "owner mask keeps the sign bit without aliasing slot 32 onto slot zero");
}

#include "ares_ini_check.inc"
#include "phobos_tiberium_check.inc"
#include "phobos_terrain_foundation_check.inc"
#include "phobos_bridge_check.inc"
#include "phobos_base_center_check.inc"
#include "phobos_boarding_check.inc"
#include "phobos_falling_check.inc"
#include "phobos_light_save_check.inc"
#include "requirements_check.inc"
#include "factories_check.inc"
#include "income_check.inc"
#include "ore_check.inc"
#include "payload_check.inc"
#include "ammo_check.inc"
#include "bounty_check.inc"
#include "armor_check.inc"
#include "relative_check.inc"
#include "cloak_check.inc"
#include "parasite_check.inc"
#include "sensor_check.inc"
#include "effect_check.inc"
#include "spawn_voxel_shadow_check.inc"
#include "spawn_cell_shadow_check.inc"
#include "area_damage_check.inc"
#include "conversion_check.inc"
#include "common_lifetime_check.inc"
#include "common_contract_check.inc"
#include "game/common_sync_report.h"
#include "common_sync_check.inc"

// Keep the real game sampler isolated from the next assertion and from later fixtures.
static unsigned SampleEffectSync()
{
    const auto rng=Scen->RandomNumber;
    const auto crc=DAT_00AC51FC;
    const auto random=DAT_00AFA26C;
    const auto debug=Game::EnableMPSyncDebug;
    const auto record=YR::Common::SyncReport::latest;
    Game::EnableMPSyncDebug=0;
    Compute_Game_CRC();
    const auto result=DAT_00AC51FC;
    Scen->RandomNumber=rng;
    DAT_00AC51FC=crc;
    DAT_00AFA26C=random;
    Game::EnableMPSyncDebug=debug;
    YR::Common::SyncReport::latest=record;
    return result;
}

#include "wave_turn_check.inc"
#include "common_runtime_check.inc"
#include "common_config_check.inc"
#include "common_world_check.inc"
#include "common_house_check.inc"
#include "common_restore_check.inc"
#include "common_production_check.inc"
#include "particle_turn_check.inc"
#include "debris_turn_check.inc"
#include "radiation_turn_check.inc"
#include "pulse_turn_check.inc"
#include "disk_turn_check.inc"
#include "object_turn_check.inc"
#include "animation_watches_check.inc"
#include "animation_turn_check.inc"
#include "factory_schedule_check.inc"
#include "factory_turn_check.inc"
#include "factory_dispatch_check.inc"
#include "factory_site_index_check.inc"
#include "radar_sources_check.inc"
#include "common_combat_check.inc"
#include "weapon_range_check.inc"
#include "threat_candidate_check.inc"
#include "threat_score_check.inc"
#include "projectile_launch_check.inc"
#include "projectile_entry_check.inc"
#include "projectile_flight_check.inc"
#include "projectile_contact_check.inc"
#include "projectile_terminal_check.inc"
#include "projectile_burst_check.inc"
#include "projectile_shrapnel_check.inc"
#include "projectile_impact_check.inc"
#include "area_entry_check.inc"
#include "area_delivery_check.inc"
#include "area_aftermath_check.inc"
#include "combat_art_check.inc"
#include "armor_damage_check.inc"
#include "hull_hit_check.inc"
#include "hull_damage_check.inc"
#include "hull_events_check.inc"
#include "death_settlement_check.inc"
#include "kill_experience_check.inc"
#include "hit_reaction_check.inc"
#include "death_effects_check.inc"
#include "hit_outcome_check.inc"
#include "hit_protection_check.inc"
#include "hit_intake_check.inc"
#include "mission_state_check.inc"
#include "team_schedule_check.inc"
#include "logic_signals_check.inc"
#include "trigger_pass_check.inc"
#include "variable_clocks_check.inc"
#include "tag_links_check.inc"
#include "trigger_links_check.inc"
#include "cell_signals_check.inc"
#include "foot_signals_check.inc"
#include "team_guard_check.inc"
#include "team_move_check.inc"
#include "team_field_check.inc"
#include "mission_targeting_check.inc"
#include "target_release_check.inc"
#include "attack_move_check.inc"
#include "movement_entry_check.inc"
#include "movement_path_check.inc"
#include "assault_objective_check.inc"
#include "scenario_lifecycle_check.inc"
#include "emp_check.inc"
#include "hijack_check.inc"
#include "ares_crew_check.inc"
#include "ares_commands_check.inc"
#include "ares_flight_check.inc"
#include "ares_structures_check.inc"
#include "operator_check.inc"
#include "attachment_check.inc"
#include "layer_check.inc"
#include "light_check.inc"
#include "ui_check.inc"
#include "foundation_check.inc"
#include "firestorm_check.inc"
#include "prism_check.inc"
#include "trigger_check.inc"
#include "campaign_refs_check.inc"
#include "delivery_check.inc"
#include "hidden_delivery_check.inc"
#include "powers_check.inc"
#include "sw_check.inc"
#include "defence_check.inc"
#include "spawn_config_check.inc"
#include "spawn_statistics_check.inc"
#include "spawn_replay_check.inc"
#include "spawn_lifetime_check.inc"
#include "spawn_replay_controls_check.inc"
#include "spawn_replay_bar_check.inc"
#include "spawn_replay_beacon_check.inc"
#include "spawn_replay_orders_check.inc"
#include "spawn_load_check.inc"

int main(int argc, char** argv)
{
    if (argc == 2 && !strcmp(argv[1], "--read-replay-checkpoint"))
        return ReadCheckpointFixture() ? 0 : 1;
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    RulesClass rules;
    Rule = &rules;
    if (argc==2 && !strcmp(argv[1],"--replay-bar")) {
        SpawnReplayBarChecks();
        std::puts("PASS native replay bar checks");
        return 0;
    }
    if (argc==2 && !strcmp(argv[1],"--module-replay")) {
        ScenarioClass scenario;
        Scen=&scenario;
        SpawnReplayChecks();
        SpawnReplayOrderChecks();
        std::puts("PASS native module replay checks");
        return 0;
    }
    YR::Tests::AStarCapacity::Run(Check);
    HiddenDeliveryChecks();
    YR::Tests::WaveBounds::Run(Check);
    IniCompositionCheck();
    rules.MaximumQueuedObjects = 20;
    ScenarioClass scenario;
    Scen = &scenario;
    YR::Tests::AStarCapacity::WalkReuse(Check);
    RestoreFailures::UnownedRecords();
    RestoreFailures::OwnedSlots();
    SpawnConfigChecks();
    SpawnStatisticsChecks();
    SpawnReplayChecks();
    SpawnReplayControlsChecks();
    SpawnReplayBarChecks();
    SpawnReplayBeaconChecks();
    SpawnReplayOrderChecks();
    SpawnLoadChecks();
    YR::Tests::TerrainImageOwnership::Run(Check);
    YR::Tests::AIReachability::Run(Check);
    PhobosTiberiumChecks();
    PhobosTerrainFoundationChecks();
    PhobosLightSaveChecks();
    HouseTypeClass country("LIMITCOUNTRY");
    CampaignAlliesCheck(country);
    ParallelQueues(rules, country);
    GarrisonQueue(country);
    const auto registrations = [] {
        return std::array{Technos.Count(), Feet.Count(), Units.Count(), Buildings.Count()};
    };
    const auto initial = registrations();
    TeamLimits(rules, scenario, country);
    Check(registrations() == initial, "campaign team test releases all object registrations");
    VehicleOrder vehicle("LIMITVEH"), ship("LIMITSHIP"), other("LIMITOTHER");
    InfantryOrder infantry("LIMITINF");
    AircraftOrder plane("LIMITPLANE"), padPlane("LIMITPAD"), otherPad("LIMITPAD2");
    HouseClass owner(&country);
    owner.Credits = 10000;
    CheckWeaponRange(owner);
    CheckThreatCandidates(owner);
    CheckThreatScore(country,rules);
    CheckProjectileLaunch(owner);
    CheckProjectileEntry();
    CheckProjectileFlight();
    CheckProjectileContact();
    CheckProjectileTerminal();
    CheckDelayedImpactLinks();
    CheckProjectileBurst();
    CheckProjectileShrapnel();
    CheckProjectileImpact();
    CheckAreaEntry();
    CheckAreaDelivery();
    CheckAreaAftermath();
    CheckCombatArt();
    CheckArmorDamage();
    CheckHullHit();
    CheckHullDamage();
    CheckHullEvents();
    CheckDeathSettlement();
    CheckHitReaction();
    CheckDeathEffects();
    CheckHitOutcome();
    CheckHitProtection();
    CheckHitIntake();
    YR::Tests::SpawnerInput::Run(Check, owner);
    YR::Tests::PowerCommand::Run(Check, owner);
    YR::Tests::PowerOverlayCheck::Run(Check, owner, rules);
    YR::Tests::PowerAI::Run(Check);
    YR::Tests::PowerSwitch::Run(Check);
    YR::Tests::SlotColors::Run(Check);
    YR::Tests::Gunner::Run(Check);
    YR::Tests::RadarJam::Run(Check);
    YR::Tests::Tunnels::Run(Check);
    YR::Tests::DebugKeys::Run(Check);
    YR::Tests::PerfHud::Run(Check, owner);
    YR::Tests::TemporaryReferences::Run(Check, owner);
    YR::Tests::PassengerReferences::Run(Check, owner);
    PhobosBaseCenterChecks(owner);
    PhobosBoardingChecks(owner);
    PhobosFallingChecks(owner);
    YR::Tests::DeployCursor::Run(Check, owner);
    Session.Type = GAME_NORMAL;
    CCINIClass defaults;
    defaults.Put_String(vehicle.Name(), "Name", "Production limit fixture");
    Check(vehicle.TechnoTypeClass::Read_INI(defaults) && vehicle.BuildLimit == INT_MAX,
        "absent BuildLimit preserves the native unlimited default");
    defaults.Put_String(vehicle.Name(), "BuildLimit", "4");
    Check(vehicle.TechnoTypeClass::Read_INI(defaults) && vehicle.BuildLimit == 4,
        "rules BuildLimit is read by the real type loader");
    CCINIClass overlay;
    overlay.Put_String(vehicle.Name(), "Name", "Map overlay fixture");
    Check(vehicle.TechnoTypeClass::Read_INI(overlay) && vehicle.BuildLimit == 4,
        "an unrelated map overlay preserves the configured limit");
    overlay.Put_String(vehicle.Name(), "BuildLimit", "0");
    Check(vehicle.TechnoTypeClass::Read_INI(overlay) && vehicle.BuildLimit == 0,
        "an explicit map zero overrides the earlier limit");
    ship.Naval = true;
    plane.IsAirportBound = false;
    PositiveLimit(owner, vehicle, "vehicle");
    PositiveLimit(owner, ship, "naval vehicle");
    PositiveLimit(owner, infantry, "infantry");
    PositiveLimit(owner, plane, "non-pad aircraft");
    NegativeLimit(owner, vehicle);
    NegativeLimit(owner, infantry);
    NegativeLimit(owner, plane);

    vehicle.BuildLimit = 2;
    {
        Queue queue(owner, other);
        queue.factory.Set(*new Product(vehicle, owner, RTTI_UNIT));
        Check(queue.factory.Has_Completed() && queue.Add(vehicle) && !queue.Add(vehicle),
            "a completed product awaiting release is counted exactly once");
    }
    {
        Product owned(vehicle, owner, RTTI_UNIT);
        Queue queue(owner, other);
        Check(queue.Add(vehicle) && !queue.Add(vehicle),
            "a different current product is never subtracted from the requested type");
    }
    {
        Queue queue(owner, vehicle);
        owner.Tracking_Remove(queue.factory.Get_Object());
        Check(queue.Add(vehicle) && !queue.Add(vehicle), "an unregistered current product keeps its reservation");
    }
    vehicle.DontScore = true;
    UncountedObject(owner, vehicle);
    vehicle.DontScore = false;
    vehicle.IsInsignificant = true;
    UncountedObject(owner, vehicle);
    vehicle.IsInsignificant = false;
    vehicle.BuildLimit = 1;
    {
        Product owned(vehicle, owner, RTTI_UNIT);
        Check(owner.FUN_0050B370(&vehicle), "owned units exhaust the limit without a factory");
    }
    Check(!owner.FUN_0050B370(&vehicle), "removing the owned unit restores build availability");
    vehicle.BuildLimit = 0;
    Check(owner.FUN_0050B370(&vehicle), "explicit zero remains unbuildable");
    Check(owner.FUN_0050B370(nullptr), "null production types remain disabled");
    vehicle.BuildLimit = -2;
    owner.PUQuantity.Increment(vehicle.Fetch_Heap_ID());
    {
        Queue queue(owner, vehicle);
        Check(!queue.Add(vehicle), "lifetime production history reserves the remaining current order");
    }
    owner.PUQuantity.Clear();

    padPlane.IsAirportBound = otherPad.IsAirportBound = true;
    rules.PadAircraft.Add(&padPlane);
    rules.PadAircraft.Add(&otherPad);
    owner.AirportDocks = 8;
    padPlane.BuildLimit = 2;
    {
        Queue queue(owner, padPlane);
        Check(queue.Add(padPlane) && !queue.Add(padPlane) && queue.factory.Total(&padPlane) == 2,
            "airport aircraft respect their positive limit despite spare docks");
    }
    padPlane.BuildLimit = -2;
    {
        Queue queue(owner, padPlane);
        Check(queue.Add(padPlane) && !queue.Add(padPlane),
            "airport aircraft respect their negative lifetime limit");
    }
    padPlane.BuildLimit = 10;
    owner.AirportDocks = 2;
    {
        Queue queue(owner, otherPad);
        owner.AAQuantity.Increment(padPlane.Fetch_Heap_ID());
        Check(owner.FUN_0050B370(&padPlane), "present aircraft and other current pad types share dock capacity");
        owner.AAQuantity.Clear();
        Check(queue.Add(padPlane) && !queue.Add(padPlane), "queued pad types share the remaining dock capacity");
        Check(queue.factory.Remove_From_Queue(&padPlane) && !owner.FUN_0050B370(&padPlane),
            "cancelling a pad order restores its dock reservation");
    }
    owner.AirportDocks = 0;
    Check(owner.FUN_0050B370(&padPlane), "pad aircraft remain disabled without docks");
    padPlane.BuildLimit = 0;
    owner.AirportDocks = 8;
    Check(owner.FUN_0050B370(&padPlane), "spare docks cannot override an explicit zero limit");
    DeploymentLimits(owner, country);
    Check(registrations() == initial, "deployment test releases all object registrations");
    HijackerAudit(owner, country);
    Check(registrations() == initial, "hijacker limit test releases all object registrations");
    HijackCheck(owner, country);
    CrewCheck(owner, country);
    OperatorCheck(owner, country);
    AttachmentChecks(owner);
    LayerChecks();
    SensorDelayChecks(argc == 3 && !strcmp(argv[1], "--ogg-fixture") ? argv[2] : nullptr);
    InterfaceChecks();
    CounterReads();
    PreviewChanges();
    SidebarChanges(owner, country);
    BuildTiming(rules, owner);
    FactionDefaults(rules);
    TooltipBounds();
    CountriesChecks();
    RequirementsChecks(rules);
    HiddenNativeDeliveryChecks();
    FactoriesChecks(rules);
    IncomeChecks(rules);
    OreChecks(rules);
    PayloadChecks(rules);
    AmmoChecks(rules);
    AresCommandChecks(rules);
    BountyChecks(rules);
    Check_Armor_Types();
    RelativeChecks(rules);
    SpawnLifetimeChecks(owner);
    SpawnVoxelShadowChecks();
    CloakChecks(rules);
    ParasiteChecks(rules);
    SensorChecks();
    EffectChecks();
    AreaChecks(rules);
    FlightChecks(rules);
    StructureSettingsCheck();
    EMPChecks(rules);
    CheckTypeConversion(owner);
    CheckCommonContract();
    LifetimeChecks::Run(owner);
    CheckCommonSync(owner);
    CheckCommonRuntime(owner);
    CheckCommonConfig(owner);
    CheckCommonWorld(owner);
    CheckMissionState(owner);
    CheckMissionTargeting(owner);
    CheckAttackMove(owner);
    CheckMovementEntry(owner);
    CheckMovementPath();
    CheckTeamSchedule(owner);
    CheckTeamDeparture();
    CheckLogicSignals();
    CheckTriggerPass();
    CheckVariableClocks();
    CheckTagLinks();
    CheckTriggerLinks();
    CheckCellSignals();
    CheckFootSignals(owner);
    CheckTeamGuard(owner);
    CheckTeamMove(owner);
    CheckTeamField(owner);
    CheckAssaultObjectives(owner);
    CheckCommonCombat(owner);
    CheckNativeHullEvents();
    CheckKillExperience();
    CheckNativeReturnFire();
    CheckNativeDeathEffects();
    CheckNativeHitOutcome();
    CheckNativeProtection();
    CheckCommonHouse(owner);
    CheckCommonRestore(owner);
    CheckCommonProduction(owner);
    CheckAnimationWatches(owner);
    CheckStandaloneAnimationWatches();
    CheckAnimationTurns();
    CheckParticleTurns();
    CheckParticleContacts(owner);
    CheckDebrisTurn(owner);
    CheckRadiationTurn();
    CheckPulseTurn();
    CheckDiskTurn(owner);
    YR::Tests::WaveTurns::Run(Check,owner);
    CheckObjectTurn();
    CheckTargetRelease(owner);
    CheckFactorySchedule();
    CheckFactoryTurn(owner);
    CheckFactoryDispatch();
    CheckFactorySiteIndex(owner);
    CheckBuildableSlots(owner);
    CheckRadarSources(owner);
    ScenarioLifecycleChecks::Run(owner);
    FoundationChecks(rules);
    FirestormChecks(rules);
    DefenceChecks(rules);
    PrismChecks(rules);
    TriggerChecks(rules);
    CampaignReferenceChecks();
    DeliveryChecks(rules);
    PowersChecks(rules);
    SWChecks(rules);
    PhobosBridgeChecks();
    NativeSaveStateCheck::Run(Check);
    SmallMapChecks();
    RefineryFunds();
    PhobosDockChecks(owner);
    PhobosGrinderChecks(owner);
    std::printf("production failures=%d\n", failures);
    return failures ? 1 : 0;
}
