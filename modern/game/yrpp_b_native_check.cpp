// SPDX-License-Identifier: GPL-3.0-or-later
#define INCLUDE_COM
#include "always.h"
#include "audbag.h"
#include "audcache.h"
#include "auddev.h"
#include "geometry.h"
#include "_map.h"
#include "map.h"
#include "cell.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "rules.h"
#include "_rules.h"
#include "scenario.h"
#include "ccini.h"
#include "session.h"
#include "unit.h"
#include "unittype.h"
#include "infatype.h"
#include "infantry.h"
#include "game/common_combat.h"
#include "slavemgr.h"
#include "spawnmgr.h"
#include "builtype.h"
#include "building.h"
#include "factory.h"
#include "game/production_index.h"
#include "suprtype.h"
#include "super.h"
#include "game/ares_powers.h"
#include "game/ares_status.h"
#include "vanim.h"
#include "_vanim.h"
#include "vanimtype.h"
#include "swizzle.h"
#include "persiststream.h"
#include "game/ares_sw.h"
#include "game/engine_super.h"
#include "game/engine_production.h"
#include "bullet.h"
#include "bullettype.h"
#include "bomb.h"
#include "bomblist.h"
#include "ovrlight.h"
extern Rect TacticalDimensions;
#include "warhead.h"
#include "weapon.h"
#include "classfactory.h"
#include "combat.h"
#include "revent.h"
void Reset_Radar_Event_Cells();
Cell Recall_Radar_Event_Cell();
#include "taction.h"
#include "team.h"
#include "taskforc.h"
#include "teamtype.h"
#include "airctype.h"
#include "smudtype.h"
#include "_weapon.h"
#include "aircraft.h"
#include "theme.h"
#include "voc.h"
#include "game/ares_logging.h"
#include "game/ares_ui.h"
#include "mouse_worker.h"
#include "game/extensions/yrpp_b2_ui.inc"
#include "game/extensions/yrpp_b2_marker.inc"
#include "game/extensions/yrpp_b2_details.inc"
#include "game/extensions/yrpp_b2_economy.inc"
#include "game/extensions/yrpp_b2_advice.inc"
#include "game/extensions/yrpp_b2_intent.inc"
#include "game/extensions/yrpp_b2_share.inc"
#include "game/extensions/yrpp_b2_jam.inc"
#include "game/extensions/yrpp_b2_tip.inc"
#include "game/extensions/yrpp_b3_art.inc"
#include "game/extensions/yrpp_b3_delivery.inc"
#include "game/extensions/yrpp_b3_wreck.inc"
#include "game/extensions/yrpp_b3_rig.inc"
#include "game/extensions/yrpp_b3_image.inc"
#include "game/extensions/yrpp_b3_slots.inc"
#include "game/ares_radar_jam.h"
#include "capmgr.h"
#include "game/ares_conversion.h"
#include "parasite.h"
#include "game/extensions/yrpp_b2_settled.inc"
#include "game/extensions/yrpp_b2_rally.inc"
#include "game/extensions/yrpp_b2_labels.inc"
#include "game/extensions/yrpp_b2_cameo.inc"
#include "game/extensions/yrpp_b2_radar.inc"
#include "game/extensions/yrpp_b2_return.inc"
#include "game/extensions/yrpp_b2_weeds.inc"
#include "game/extensions/yrpp_b2_yield.inc"
#include "game/extensions/yrpp_b2_map.inc"
#include "game/extensions/yrpp_b2_widget.inc"
#include "game/extensions/yrpp_b2_overload.inc"
#include "game/extensions/yrpp_b3_death.inc"
#include "game/extensions/yrpp_b3_air.inc"
#include "game/extensions/yrpp_b3_fire.inc"
#include "game/extensions/yrpp_b3_special.inc"
#include "game/extensions/yrpp_b3_pod.inc"
#include "game/extensions/yrpp_b3_mount.inc"
#include "game/extensions/yrpp_b3_delay.inc"
#include "temporal.h"
#include "game/extensions/yrpp_b2_sale.inc"
#include "game/extensions/yrpp_b2_schedule.inc"
#include "game/extensions/mission_actions.h"
#include "game/extensions/directional_hit.h"
#include "game/yrpp_b2_input.inc"
#include "game/yrpp_b2_page.inc"
#include "game/ares_csf.h"
#include <vector>
#include <memory>
int __fastcall AudioEventSetUp(AudioDevice *, AudioIDXData *);
void AudioEventCloseDown();
VocClass * __fastcall Audio_Event_Type_Find(const char *);
#include "script.h"
#include "tactical.h"
#include "_tactica.h"
#include "display.h"
#include "layer.h"
#include "tunnel.h"
#include "drive.h"
#include "jumpjet.h"
#include "isotype.h"
#include "terrain.h"
#include "_logic.h"
#include "logic.h"
#include "game/ecs/terrain_turn.h"
#include "terrtype.h"
#include "tiberium.h"
#include "overlay.h"
#include "overtype.h"
#include "shapeset.h"
#include "beacon.h"
#include "game/extensions/yrpp_b_commands.h"
extern BeaconManagerClass BeaconManager;
#include "_surface.h"
#include "dsurface.h"
#include "ptype.h"
#include "particle.h"
#include "psystype.h"
#include "partsys.h"
#include "tracker.h"
#include "animtype.h"
#include "anim.h"
#include "laser.h"
#include "ebolt.h"
#include "radbeam.h"
extern DynamicVectorClass<RadBeam*> RadBeamArray;
#include "game/extensions/attach_runtime.h"
#include "game/extensions/shields.h"
#include "game/extensions/shield_break.h"
#include "game/extensions/ordered_layers.h"
#include "game/extensions/layer_rank.h"
#include "game/extensions/lift_action.h"
#include "game/extensions/counter_threshold.h"
#include "tag.h"
#include "tagtype.h"
#include "trigtype.h"
#include "trigger.h"
#include "game/extensions/service_lookup.h"
#include "game/extensions/observation_runtime.h"
#include "game/engine_scenario.h"
#include "game/cell_spread.h"
#include "game/production_admission.h"
#include "game/extensions/yrpp_a.h"
#include "game/extensions/yrpp_a_actions_api.h"
#include "queue.h"
#include "event.h"
#include "game/extensions/yrpp_a_loss.h"
#include "goptions.h"
#include "game/extensions/yrpp_a_refs_api.h"
#include "game/extensions/yrpp_b_native.h"
#include "game/extensions/factory_overlay.h"
#include "extensions/b2_p5_access.h"
#include "extensions/tech_routes.h"
#include "extensions/ai_ini.h"
#include "game/extensions/yrpp_b_keep.h"
#include "game/extensions/phase3_rules.h"
#include "game/ares_triggers.h"
#include "tevent.h"
#include "game/extensions/map_actions.h"
#include "game/extensions/rules_session.h"
#include "game/extensions/rule_views.h"
#include "game/enhancer_preview.h"
#include "game/extensions/counter_runtime.h"
#include "game/yrpp_b_probe.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <memory>
#include <optional>

int __fastcall Add_Compressed_Events(void*,int,int,int,int,int*);
int __fastcall Extract_Compressed_Events(void*,int);
namespace N=YR::Common;
namespace GameExtensions::Shield { void Warhead(const YR_SidebarConfigV2&,const char*); }
namespace M=GameExtensions::Modules;
#include "game/extensions/yrpp_b3_abduct.inc"
namespace B=GameExtensions::Battle;
namespace YR::Tests {
struct JumpjetChecks {
    static bool Profile(const JumpjetLocomotionClass& j) {
        return j.TurnRate==8 && j.Speed==40 && j.Height==700 && j.Deviation==12 && j.NoWobbles &&
            j.Climb==6.f && j.Crash==8.f && j.Accel==.75f && j.Wobbles==.02f;
    }
    static bool Native(const JumpjetLocomotionClass& j,int turn) {
        return j.TurnRate==turn && j.Height==LEVEL_LEPTON_H*2;
    }
};
}
bool __fastcall Building_Player_Detector_Covers_Target(TechnoClass*);
static unsigned checks;
#define CHECK(x) do { ++checks; if (!(x)) { std::printf("FAIL %d %s\n",__LINE__,#x);std::exit(1); } } while(0)
namespace {
struct Trooper final : InfantryClass {
    ~Trooper() override { TarCom=nullptr; Class=nullptr; House=nullptr; IsInLimbo=true; }
    mutable int calls{};
    bool retire{};
    int chosen{};
    int What_Weapon_Should_I_Use(AbstractClass*) const override { return chosen; }
    FireErrorType Can_Fire(AbstractClass*,int,bool) const override {
        ++calls;
        return FIRE_REARM;
    }
    bool Captured(HouseClass* receiver,bool) override {
        House=receiver;
        IsInLimbo=retire;
        return !retire;
    }
    void Guard() override { ++calls; }
    void Cheer(bool) override { ++calls; }
};
struct Actor final : UnitClass {
    ~Actor() override { Class=nullptr; House=nullptr; IsInLimbo=true; }
};
// Keep these temporary types out of the large native fixture's stack frame.
__declspec(noinline) void CheckBoundPlans(const BattleProbe* probe,HouseClass& player,const GameExtensions::ConfigView& shieldConfig,CCINIClass& shieldRules)
#include "yrpp_b1_plan_check.inc"
__declspec(noinline) void CheckEffectPlans(HouseClass& player,RulesClass& rules)
#include "yrpp_b1_effect_check.inc"
__declspec(noinline) void CheckEffectOrder(HouseClass& player,HouseClass& computer,RulesClass& rules,
    const GameExtensions::ConfigView& cfg,const BattleProbe* probe,Cell at)
{
    namespace G=GameExtensions;
    struct Subject final : UnitClass {
        bool Mark(MarkType) override { return true; }
        ~Subject() override { Class=nullptr; House=nullptr; IsInLimbo=true; }
    };
    UnitTypeClass base("B1_LIFTABLE");
    base.IsVoxel=true;
    base.IsTrainable=true;
    base.Cost=100;
    base.MaxStrength=100;
    WeaponTypeClass original("B1_ORIGINAL"),a("B1_GUN_A"),b("B1_GUN_B");
    base.Weapons[0].Weapon=&original;
    const int last=Weapons.Count()-1;
    CHECK(last>=1 && Weapons[last-1]==&a && Weapons[last]==&b);
    G::BindObservationWeapon(&cfg,a.Name(),last-1,true);
    G::BindObservationWeapon(&cfg,b.Name(),last,true);
    Subject u;
    u.Class=&base;
    u.House=&player;
    u.IsActive=true;
    u.IsInLimbo=false;
    u.Strength=100;
    u.Position=at.As_Coord();
    const auto originalFrame=Frame;
    const int height=u.Get_Height_AGL();
    const auto start=u.PrimaryFacing.Current().As_Int();
    CHECK(G::ApplyObservation(u,"B1_FIRST") && G::ApplyObservation(u,"B1_SECOND"));
    CHECK(probe->timing(151) && u.Get_Class_Weapon_Data(0)->Weapon==&a);
    G::PauseForObservation(u);
    CHECK(probe->timing(150)==1);
    WarheadTypeClass lift("B1_LIFT");
    int hit=9;
    u.TechnoClass::Take_Damage(hit,0,&lift,nullptr,false,true,&computer);
    std::printf("B1 evasion second=%u first=%u hp=%d damage=%d\n",probe->timing(152),probe->timing(153),int(u.Strength),hit);
    CHECK(probe->timing(152)==1 && !probe->timing(153) && !hit && u.Strength==100);
    CHECK(G::PauseForObservation(u) && u.Get_Height_AGL()==height+70);
    G::PauseForObservation(u);
    CHECK(probe->timing(154)==1);
    ++Frame;
    CHECK(G::PauseForObservation(u) && u.Get_Height_AGL()==height+88 && probe->timing(156)==1);
    Frame+=2;
    G::PauseForObservation(u);
    CHECK(probe->timing(157)==1 && probe->timing(154)==1);
    CHECK(u.Get_Height_AGL()==height && u.PrimaryFacing.Current().As_Int()==start);
    CHECK(G::RemoveObservation(u,"B1_FIRST") && u.Get_Class_Weapon_Data(0)->Weapon==&original);
    const auto folds=probe->timing(155);
    CHECK(G::ApplyPhobosEffect(u,"B1_GAIN") && probe->timing(155)>folds);
    const auto ratio=rules.VeteranRatio;
    const auto cap=rules.VeteranCap;
    rules.VeteranRatio=1;
    rules.VeteranCap=2;
    Actor target;
    target.Class=&base;
    target.House=&computer;
    u.Veterancy.Experience=0;
    const int cost=base.Cost_Of(&player);
    target.Credit_Kill_Experience(u,10);
    CHECK(cost>0 && std::abs(u.Veterancy.Experience-25.0/cost)<0.00001);
    CHECK(G::RemovePhobosEffect(u,"B1_GAIN"));
    rules.VeteranRatio=ratio;
    rules.VeteranCap=cap;
    Frame=originalFrame;
    G::ResetObservationWeapons();
    base.Weapons[0].Weapon=nullptr;
    std::puts("B1 weapon conflict, mount veto, evasion priority, lift restore and XP OK");
}
// Stop at the native placement check. Both clients must construct for the
// same house even if the site is blocked and the temporary wall is retired.
struct SeatSite final : BuildingTypeClass {
    SeatSite() : BuildingTypeClass("B_SEAT") { IsWall=true; MaxStrength=100; }
    mutable HouseClass* seen{};
    bool Legal_Placement(const Cell&,HouseClass* house) const override {
        seen=house;
        return false;
    }
};
// Headless fixture omits renderer submission side effects and deletion queue.
// The production bullet still arms its fuse, runs AI, loses the target and
// detonates through the ordinary virtual entry points.
struct Shot final : BulletClass {
    int retired=0;
    bool Mark(MarkType) override { return true; }
    void Delete_Me() override { ++retired; IsActive=false; IsInLimbo=true; }
};
}
// Keep independent scenarios out of the driver's MSVC stack frame.
template<class F> __declspec(noinline) static void RunCase(F fn) { fn(); }
#include "ordnance_check.inc"
int wmain(int argc,wchar_t** argv) {
    std::setvbuf(stdout,nullptr,_IONBF,0);
    const bool ordnance=(argc==3 || argc==4) && !wcscmp(argv[1],L"--ordnance");
    CHECK(argc==2 || ordnance);
    std::printf("fixture sizes house=%zu type=%zu site=%zu\n",sizeof(HouseClass),sizeof(UnitTypeClass),sizeof(BuildingTypeClass));
    {
        const unsigned char plain[]={1,0,2};
        const void* p=plain;
        int w=3,h=1;
        Rect area(1,0,3,1);
        B::ScaleScope scope;
        scope.set(plain,2000);
        CHECK(B::ScaleScope::active(plain));
        Rect dirty(128,128,3,1);
        scope.bounds(dirty,area,128,128,w,h);
        // Native Union includes one guard pixel when extending the right edge.
        CHECK(dirty.X==127 && dirty.Y==127 && dirty.Width==7 && dirty.Height==2);
        const Rect oldDirty=dirty;
        scope.bounds(dirty,Rect(0,0,8192,8192),128,128,w,h);
        CHECK(dirty.X==oldDirty.X && dirty.Width==oldDirty.Width);
        B::ScaleScope::sample(false,p,area,w,h);
        CHECK(p!=plain && w==6 && h==2 && area.Width==6 && area.X==2);
        const unsigned char expected[]={1,1,0,0,2,2,1,1,0,0,2,2};
        CHECK(!std::memcmp(p,expected,sizeof(expected)));
        const unsigned char compressed[]={6,0,1,0,1,2};
        {
            B::ScaleScope nested;
            nested.set(compressed,2000);
            p=compressed; area=Rect(0,0,3,1); w=3; h=1;
            B::ScaleScope::sample(true,p,area,w,h);
            const unsigned char encoded[]={8,0,1,1,0,2,2,2,8,0,1,1,0,2,2,2};
            CHECK(p!=compressed && !std::memcmp(p,encoded,sizeof(encoded)));
            const unsigned char truncated[]={3,0,0};
            p=truncated; area=Rect(0,0,3,1); w=3; h=1;
            B::ScaleScope::sample(true,p,area,w,h);
            CHECK(p==truncated && w==3 && area.Width==3);
        }
        CHECK(B::ScaleScope::active(plain));
    }
    // Keep the world roots alive for the full suite without consuming
    // stack needed by nested native commands and engine callbacks.
    struct RuleStorage { RulesClass value; };
    struct ScenarioStorage { ScenarioClass value; };
    auto ruleStorage=std::make_unique<RuleStorage>();
    auto& rules=ruleStorage->value;
    Rule=&rules;
    auto scenarioStorage=std::make_unique<ScenarioStorage>();
    auto& scenario=scenarioStorage->value;
    Scen=&scenario;
    Session.Type=GAME_NORMAL;
    Scen->RandomNumber=Random2Class(333);
    HouseTypeClass country("B_HOUSE");
    struct HouseStorage {
        HouseClass value;
        explicit HouseStorage(HouseTypeClass& type) : value(&type) {}
    };
    auto playerStorage=std::make_unique<HouseStorage>(country);
    auto& player=playerStorage->value;
    PlayerPtr=&player;
    auto& module=GameExtensions::GameModule();
    if (ordnance) {
        if (argc==3) CHECK(!module.Load(argv[2]));
        else {
            CHECK(!_wputenv_s(L"YR_X64_AUTOLOAD",L"0"));
            CHECK(!_wputenv_s(L"YR_X64_EXTENSION",argv[2]));
            CHECK(!_wputenv_s(L"YR_X64_EXTENSIONS",argv[3]));
            module.Load_Configured();
            CHECK(module.FindService("Kaleidoscope.HUD",1,1));
        }
        CHECK(module.FindService("Phobos.SelectedDisplay",1,1));
        return Ordnance::Run(country,argc==4);
    }
    if (auto err=module.Load(argv[1])) { std::puts(err); return 1; }
    auto probe=static_cast<const BattleProbe*>(module.FindService("test.battle.results",1,sizeof(BattleProbe)));
    CHECK(probe && probe->struct_size>=sizeof(*probe) && probe->read && probe->timing && probe->harvest && probe->mount);
#include "yrpp_b2_ui_check.inc"
#include "yrpp_b2_page_check.inc"
#include "yrpp_b2_marker_check.inc"
#include "yrpp_b2_widget_check.inc"
    CHECK(!B::Enabled(YR_B_OVERLOAD) && B::Enabled(YR_B_OVERLOAD_SOUND));
    CHECK(!B::Enabled(YR_B_AREA_POINT) && B::Enabled(YR_B_AIR_DRAW));
#include "yrpp_b2_details_check.inc"
    CHECK(!module.FindService(YR_B_EVENTS_SERVICE,2,sizeof(YR_BEventsV1)));
    const auto* layerOrder=static_cast<const YR_BOrderedLayersV1*>(module.FindService(YR_B_OPERATIONS_SERVICE,1,sizeof(YR_BOrderedLayersV1)));
    CHECK(layerOrder && layerOrder->ordered_layer && layerOrder->base.struct_size>=sizeof(*layerOrder) &&
        module.FindService(YR_B_OPERATIONS_SERVICE,1,sizeof(YR_BOperationsV1))==layerOrder);
    const auto* critOps=static_cast<const YR_BCritOperationsV1*>(module.FindService(
        YR_B_OPERATIONS_SERVICE,1,sizeof(YR_BCritOperationsV1)));
    CHECK(critOps && &critOps->base==layerOrder && critOps->crit_chance && critOps->set_critical_rule &&
        critOps->critical_context && layerOrder->base.struct_size==sizeof(*critOps));
    CHECK(!module.FindService(YR_B_OPERATIONS_SERVICE,1,sizeof(*critOps)+1));
    {
        using GameExtensions::Counters::Reached;
        YR_ThresholdPolicyV1 threshold{};
        auto& slots=threshold.base.base;
        slots.struct_size=sizeof(threshold)-1;
        threshold.reached=[](double total,double need,int explicitTarget) {
            if (!explicitTarget && need!=1.) return -1;
            return int(total+.0001>=need);
        };
        CHECK(!Reached(slots,.99995,1.,true) && Reached(slots,1.,1.,false));
        slots.struct_size=sizeof(threshold);
        CHECK(!Reached(slots,.99989,1.,true) && Reached(slots,.99995,1.,true) &&
            Reached(slots,.99995,1.,false) && Reached(slots,1.,1.,true) && !Reached(slots,1.,0.,true));
        threshold.reached=[](double,double,int) { return 2; };
        CHECK(!Reached(slots,.99995,1.,true) && Reached(slots,1.,1.,true));
        threshold.reached=[](double,double,int)->int { throw 1; };
        CHECK(!Reached(slots,.99995,1.,true) && Reached(slots,1.,1.,true));
    }
    {
        using namespace GameExtensions::LiftAction;
        struct Node { Node* Member{}; Node* Next{}; } last,second{&last,&last},first{&second,&second};
        int attempts=0;
        CHECK(!Complete(&first,[&](Node* n) {
            ++attempts;
            return n==&second ? Result::Pending : Result::Done;
        }) && attempts==3);
        CHECK(!Complete(&first,[&](Node*) { ++attempts; return Result::Invalidated; }) && attempts==4);
        CHECK(Complete(&first,[](Node*) { return Result::Done; }));
        int inspected=0;
        CHECK(First(&first,&first,[&](Node* n) { ++inspected; return n!=&first; })==&second && inspected==2);
        CHECK(First(&last,&first,[](Node*) { return true; })==&last);
        CHECK(!First<Node>(nullptr,&first,[](Node*) { return false; }));
    }
    {
        GameExtensions::LayerOrder::Ranks<uint64_t> index;
        CHECK(!index.insert(0,0) && index.insert(UINT64_MAX,UINT64_MAX));
        for (unsigned i=0;i<256;++i) {
            auto id=1+((i*173)&255);
            if (!index.insert(id,id) || index.insert(id,id)) CHECK(false);
        }
        bool sorted=true;
        for (unsigned i=0;i<256;++i) sorted&=index.at(i) && *index.at(i)==i+1;
        CHECK(sorted && *index.at(256)==UINT64_MAX && !index.at(257));
        for (unsigned i=0;i<128;++i) sorted&=index.erase(2*i+1) && !index.erase(2*i+1);
        for (unsigned i=0;i<128;++i) sorted&=index.at(i) && *index.at(i)==2*i+2;
        CHECK(sorted && index.size()==129 && index.erase(UINT64_MAX));
    }
    CHECK(!B::Operations()->deliver(0,{},0,0));
    CHECK(!B::Operations()->detonate_attached(7,nullptr,0));
    auto presetOre=[&](bool admitted) {
        CHECK(B::Enabled(YR_B_ORE_RAMP)==admitted && B::Enabled(YR_B_TERRAIN_CYCLE)==admitted);
        CHECK(!B::Enabled(YR_B_SOW) && !B::Enabled(YR_B_FLIGHT));
        const auto zones=Map.CellZoneCount;
        auto* zoneList=Map.CellZones;
        auto* subzoneList=Map.CellSubzones;
        CellZoneStruct zone{};
        CellSubzoneStruct subzone{};
        Map.CellZones=&zone;
        Map.CellSubzones=&subzone;
        Map.CellZoneCount=1;
        const auto cliff=rules.CliffBackImpassability;
        rules.CliffBackImpassability=0;
        OverlayTypeClass images[20];
        for (auto& image:images) image.IsTiberium=true;
        TiberiumClass ore("B_PRESET");
        ore.Overlay=images;
        ore.Variety=ore.FrameCount=12;
        ore.RampVariety=8;
        CellClass cell;
        cell.CellID=Cell(10,10);
        cell.ITType=ISOTILE_NONE;
        cell.Ramp=1;
        cell.Overlay=images[12].HeapID;
        cell.OverlayData=2;
        cell.Recalc_Attributes();
        CHECK(admitted ? cell.Overlay==images[12].HeapID && cell.OverlayData==2 :
            cell.Overlay==OVERLAY_NONE && !cell.OverlayData);
        Map.CellZoneCount=zones;
        Map.CellZones=zoneList;
        Map.CellSubzones=subzoneList;
        rules.CliffBackImpassability=cliff;
    };
    N::Engine::Transition start(N::Phase::Initializing);
    CHECK(start.Begin(GAME_NORMAL));
    presetOre(true);
    probe->pulse(5500,0,nullptr);
    CHECK(B::RuleLayer(YR_B_LAYER_UPDATES,7,3)==6);
    CHECK(!B::RuleLayer(YR_B_LAYER_TRAFFIC,0,1));
    CHECK(B::RuleLayer(YR_B_LAYER_SIGHT,1,2)==-3);
    CHECK(B::RuleLayer(YR_B_LAYER_ROTATION,3,1,5)==2);
    probe->pulse(5500,5,nullptr);
    CHECK(B::RuleLayer(YR_B_LAYER_UPDATES,7,3)==3); // legal mask but not declared
    // Actual maps bind the catalog before Ready. A dynamic-only profile
    // has no carrier or attaching warhead to switch the shield phase on.
    if (const auto* prefix=std::getenv("YR_B1_TEST_PREFIX"); prefix && !std::strcmp(prefix,"shield-named")) {
        CCINIClass onlyNamed;
        CHECK(onlyNamed.Put_String("ShieldTypes","1","B_SHIELD"));
        GameExtensions::ConfigView earlyRules(&onlyNamed,nullptr);
        CHECK(GameExtensions::BeginRules(earlyRules));
        CHECK(!B::Enabled(YR_B_SHIELD_PROFILE) && !GameExtensions::Shield::enabled);
        start.Commit();
        CHECK(B::Enabled(YR_B_SHIELD_PROFILE) && GameExtensions::Shield::enabled);
        UnitTypeClass receiver("B_UNBOUND");
        receiver.MaxStrength=100;
        Actor test;
        test.Class=&receiver;
        test.House=&player;
        test.Strength=100;
        test.IsInLimbo=false;
        test.IsActive=true;
        const auto id=B::Ref(&test);
        CHECK(id.registration!=0);
        probe->mount(&id,"B_SHIELD");
        CHECK(GameExtensions::Shield::Tick(test) && test.ShieldData.HP==37);
        GameExtensions::EndRules();
        N::Engine::Retire();
        module.Stop();
        std::puts("PASS B1 dynamic-only named shield on Ready");
        return 0;
    }
    start.Commit();
    CHECK(!B::Enabled(YR_B_RULE_LAYER) && B::RuleLayer(YR_B_LAYER_UPDATES,7,3)==3);
    CHECK(!B::Operations()->set_layer(0,1,1));
    probe->pulse(0,0,nullptr);
    std::puts("B1 initialization only, declared settings and undeclared reply fallback OK");
    CHECK(B::Enabled(YR_B_FLIGHT));
    {
        YR_BEventV1 tip{sizeof(tip),YR_B_TOOLTIP};
        tip.instance=-401;
        auto line=[&](int i){ tip.type_index=i; return B::Decide(tip); };
        CHECK(!line(0).value && line(1).count==1 && !line(2).value);
        auto result=line(3);
        CHECK(result.value==1 && result.count==3 && result.tip_text[2]==0xde03);
        CHECK(!line(4).value && !line(5).value && !line(6).value && !line(7).value);
    }
#include "yrpp_b2_economy_check.inc"
#include "yrpp_b2_advice_check.inc"
#include "yrpp_b2_intent_check.inc"
    RunCase([&] {
#include "yrpp_b2_share_check.inc"
    });
#include "yrpp_b2_jam_check.inc"
#include "yrpp_b2_settled_check.inc"
    RunCase([&] {
#include "yrpp_b2_overload_check.inc"
    });
#include "yrpp_b2_rally_check.inc"
#include "yrpp_b2_labels_check.inc"
    RunCase([&] {
#include "yrpp_b2_cameo_check.inc"
    });
    RunCase([&] {
#include "yrpp_b2_tip_check.inc"
    });
#include "yrpp_b2_radar_check.inc"
#include "yrpp_b2_return_check.inc"
#include "yrpp_b2_weeds_check.inc"
#include "yrpp_b2_harvest_check.inc"
    RunCase([&] {
#include "yrpp_b2_sale_check.inc"
    });
#include "yrpp_b2_schedule_check.inc"
    {
        AircraftTypeClass first("BPLN1"),second("BPLN2");
        TeamTypeClass overrideType("BTEST"),invalidType("BX"),normalType("NATIVE");
        CHECK(B::DropPlane(overrideType,player,&second)==&first);
        CHECK(B::DropPlane(overrideType,player,nullptr)==&first);
        CHECK(B::DropPlane(invalidType,player,&second)==&second);
        CHECK(!B::DropPlane(invalidType,player,nullptr));
        CHECK(B::DropPlane(normalType,player,&second)==&second);
    }
    auto weight=B::Event(YR_B_TRIGGER_WEIGHT,77);
    weight.data.trigger={"Probe",-1,-1,-1};
    weight.instance=-1;
    CHECK(B::Reduce(weight,0,INT_MAX)==77);
    weight.instance=5000;
    CHECK(B::Reduce(weight,0,INT_MAX)==5000);
    weight.instance=0;
    CHECK(!B::Reduce(weight,0,INT_MAX));
    auto shroud=B::Event(YR_B_AREA_VIEW,0);
    shroud.instance=192;
    CHECK(!B::Decide(shroud).value);
    shroud.instance=191;
    CHECK(B::Decide(shroud).dy==3);
    CHECK(!B::CoverDisk(10,10,0) && !B::CoverDisk(-1,10,3));
    int32_t width=-1,height=-1;
    CHECK(!B::Operations()->caption("TXT_TEST",-1,0,0,1,&width,&height) && width==-1 && height==-1);
    {
        CCINIClass settings;
        CHECK(settings.Put_Int("Defaults","DefaultLS640BriefLocX",58));
        scenario.LS640BriefLocY=19;
        scenario.LS800BriefLocX=22;
        B::LoadSettings(scenario,settings,"B_TEST");
        CHECK(scenario.LS640BriefLocX==58 && scenario.LS640BriefLocY==19 && scenario.LS800BriefLocX==22);
        CHECK(!std::strcmp(scenario.LS640BkgdName,"b_load.pcx"));
        CHECK(settings.Put_Int("B_TEST","LS800BriefLocX",-27));
        strcpy_s(scenario.LS800BkgdName,"original.pcx");
        B::LoadSettings(scenario,settings,"B_TEST");
        CHECK(scenario.LS800BriefLocX==-27 && !std::strcmp(scenario.LS800BkgdName,"original.pcx"));
        CHECK(!std::strcmp(scenario.LS800BkgdPal,"b_wide.pal"));
        Session.Type=GAME_SKIRMISH;
        scenario.LS800BriefLocX=34;
        B::LoadSettings(scenario,settings,"B_TEST");
        CHECK(scenario.LS800BriefLocX==34);
        Session.Type=GAME_NORMAL;
    }
    B::Campaign(&scenario,1,0);
    CHECK(scenario.ParTimeEasy==21 && scenario.ParTimeMedium==22 && scenario.ParTimeDifficult==23);
    CHECK(!std::strcmp(scenario.UnderParTitle,"B_TITLE"));
    CHECK(B::Campaign(&scenario,2,0,true)==1);
    scenario.AltNextScenarioName[0]=0;
    CHECK(B::Campaign(&scenario,3,0)==0);
    CCINIClass shieldRules;
    CHECK(shieldRules.Put_String("ShieldTypes","1","B_SHIELD"));
    CHECK(shieldRules.Put_String("General","KeepAlive.Buildings","no"));
    CHECK(shieldRules.Put_String("General","KeepAlive.Defenses","yes"));
    CHECK(shieldRules.Put_String("General","KeepAlive.Infantry","yes"));
    CHECK(shieldRules.Put_String("General","KeepAlive.Units","yes"));
    CHECK(shieldRules.Put_String("General","KeepAlive.Aircraft","invalid"));
    GameExtensions::ConfigView shieldConfig(&shieldRules,nullptr);
    BulletTypeClass airType("B_AA_ONLY");
    airType.IsAntiAircraft=airType.IsAntiGround=true;
    WeaponTypeClass airGun("B_AAGUN");
    airGun.Bullet=&airType;
    CHECK(airGun.Allowed_Threats() & THREAT_BUILDINGS);
    GameExtensions::BeginRules(shieldConfig);
    CHECK(airGun.Allowed_Threats()==THREAT_AIR);
    airType.IsAntiAircraft=false;
    CHECK(airGun.Allowed_Threats() & THREAT_BUILDINGS);
    airType.IsAntiAircraft=true;
    CHECK(GameExtensions::RulesActive());
#include "yrpp_b2_p5_check.inc"
    if (const char* prefix=std::getenv("YR_B1_TEST_PREFIX"); prefix && !std::strncmp(prefix,"shield-",7)) {
        namespace S=GameExtensions::Shield;
        UnitTypeClass receiver("B_RECEIVER");
        receiver.Armor=ArmorType(1);
        Actor test;
        test.Class=&receiver;
        test.House=&player;
        test.Strength=100;
        test.IsInLimbo=false;
        test.IsActive=true;
        GameExtensions::ConfigureRuleType(shieldConfig,receiver);
        WarheadTypeClass w("B1_PIERCE");
        S::Warhead(shieldConfig,w.Name());
        S::Tick(test);
        TechnoClass* source=nullptr;
        CHECK(!S::DetonationBreak(test,source,w,1,0));
        CHECK(S::Restore(test));
        CHECK(!test.ShieldData.Timers.SelfHealing_WHModifier.HasStarted() && test.ShieldData.HP==100);
        YR_BShieldV1 preview{sizeof(preview)};
        CHECK(S::Inspect(test,&w,preview) && preview.pierced);
        GameExtensions::EndRules();
        N::Engine::Retire();
        module.Stop();
        std::printf("PASS B1 %s incomplete shield service, legacy piercing and restore\n",prefix);
        return 0;
    }
#include "yrpp_b1_progress_check.inc"
    {
        namespace Action=GameExtensions::MissionActions;
        wchar_t label[128]{};
        CHECK(!Action::SavePending() && Action::RequestSuperSave() && Action::RequestSuperSave());
        CHECK(Action::TakeSave(label) && wcsstr(label,L"SaveGame") && !Action::TakeSave(label));
        CHECK(Action::RequestSuperSave());
        const auto play=Session.Play;
        Session.Play=true;
        CHECK(!Action::TakeSave(label) && !Action::RequestSuperSave());
        Session.Play=play;
        CHECK(!Action::SavePending() && Action::RequestSuperSave());
        Action::CancelSuperSave();
        CHECK(!Action::TakeSave(label));
    }
    struct UnitStorage { UnitTypeClass value{"B_UNIT"}; };
    auto unitStorage=std::make_unique<UnitStorage>();
    auto& type=unitStorage->value;
    type.MaxStrength=100;
    {
        UnitTypeClass firstAlias("B_ALIAS1"),secondAlias("B_ALIAS2");
        CHECK(B::RecruitMatch(&type,&firstAlias,false));
        CHECK(B::RecruitMatch(&type,&secondAlias,false));
        CHECK(!B::RecruitMatch(&firstAlias,&type,false));
        CHECK(!B::RecruitMatch(&firstAlias,&secondAlias,false));
        CHECK(B::RecruitMatch(&firstAlias,&type,true));
        CHECK(!B::RecruitMatch(nullptr,&firstAlias,false));
    }
    Actor actor;
    actor.Class=&type;
    actor.House=&player;
    actor.IsActive=true;
    actor.IsInLimbo=false;
    actor.Strength=100;
    CHECK(B::Ref(&actor).registration);
    {
        auto expected=Scen->RandomNumber;
        const int normal=rules.NormalTargetingDelay,guard=rules.GuardAreaTargetingDelay;
        const auto mission=actor.CurrentMission;
        rules.NormalTargetingDelay=11;
        rules.GuardAreaTargetingDelay=19;
        actor.CurrentMission=MISSION_GUARD_AREA;
        CHECK(B::Target(YR_B_SCAN_DELAY,&actor,nullptr,21,0,INT_MAX/2)==42+player.Is_Human_Player());
        CHECK(B::Target(YR_B_SCAN_DELAY,&actor,nullptr,22,0,INT_MAX/2)==22);
        actor.CurrentMission=MISSION_GUARD;
        CHECK(B::Target(YR_B_SCAN_DELAY,&actor,nullptr,11,0,INT_MAX/2)==20+player.Is_Human_Player());
        CHECK(expected.Diagnostic_State_Hash()==Scen->RandomNumber.Diagnostic_State_Hash());
        actor.CurrentMission=mission;
        rules.NormalTargetingDelay=normal;
        rules.GuardAreaTargetingDelay=guard;
        actor.TargetingTimer=31;
        B::InitialScan(actor);
        CHECK(actor.TargetingTimer.Value()==45+expected(0,15));
        actor.TargetingTimer=32;
        B::InitialScan(actor);
        expected(0,15);
        CHECK(actor.TargetingTimer.Value()==32);
        actor.TargetingTimer=45;
        B::InitialScan(actor);
        CHECK(actor.TargetingTimer.Value()==45 && expected.Diagnostic_State_Hash()==Scen->RandomNumber.Diagnostic_State_Hash());
        Cell point=CELL_NONE;
        scenario.Clear_All_Waypoints();
        CHECK(!scenario.Pick_Waypoint(point));
        scenario.Set_Waypoint(INT_MAX,Cell(10,10));
        CHECK(scenario.Pick_Waypoint(point) && point==Cell(10,10));
        scenario.Shift_Waypoints(Cell(1,1));
        CHECK(scenario.WaypointAt(INT_MAX,point) && point==Cell(11,11));
        scenario.Clear_Waypoint(INT_MAX);
        CHECK(!scenario.Pick_Waypoint(point));
    }
    CHECK(actor.Is_Recruitable(&player));
    actor.IsSinking=true;
    CHECK(!actor.Is_Recruitable(&player));
    actor.IsSinking=false;
    actor.IsAutocreateRecruitable=false;
    CHECK(!actor.Is_Recruitable(&player));
    actor.IsAutocreateRecruitable=true;
    actor.ShouldGarrisonStructure=true;
    CHECK(!actor.Is_Recruitable(&player));
    actor.ShouldGarrisonStructure=false;
    actor.Strength=0;
    CHECK(!actor.Is_Recruitable(&player));
    actor.Strength=100;
    actor.LocomotorSource=&actor;
    CHECK(!actor.Is_Recruitable(&player));
    actor.LocomotorSource=nullptr;
    CHECK(actor.Is_Recruitable(&player));
    YR_BHouseV1 seat{};
    const auto oldSeat=scenario.HouseIndices[0];
    scenario.HouseIndices[0]=player.Fetch_Heap_ID();
    CHECK(B::Operations()->resolve_seat(0x117b,&seat) && seat.id==player.Fetch_ID() &&
        seat.generation==B::Ref(&actor).generation);
    CHECK(B::MapSeat("<Player @ A>")==-2);
    Session.Type=GAME_SKIRMISH;
    CHECK(HouseClass::FindIndexByName("<Player @ A>")==player.Fetch_Heap_ID());
    CHECK(B::MapSeat("<Player @ I>")==-2 && B::MapSeat("<Player @ A>x")==-2);
    player.IsDefeated=true;
    CHECK(HouseClass::FindIndexByName("<Player @ A>")==-1);
    player.IsDefeated=false;
    scenario.HouseIndices[0]=-1;
    CHECK(HouseClass::FindIndexByName("<Player @ A>")==-1);
    Session.Type=GAME_NORMAL;
    CHECK(!B::Operations()->resolve_seat(0x117b,&seat));
    scenario.HouseIndices[0]=oldSeat;
    CHECK(B::Target(YR_B_ELIGIBLE,&actor,&actor,1,0,1)==0);
    CHECK(B::Target(YR_B_SIGHT,&actor,nullptr,4,0,64)==6);
    CHECK(B::Team(YR_B_SCRIPT,1,606,0,true,&actor,0)==1);
    CHECK(B::Team(YR_B_SCRIPT,1,605,0,true,&actor,0)==0);
    if (const char* prefix=std::getenv("YR_B1_TEST_PREFIX"); prefix && *prefix) {
        namespace G=GameExtensions;
        UnitTypeClass base("B1_BUS"),receiver("B_RECEIVER");
        G::RuleViews::BindType(shieldConfig,base);
        CHECK(!G::RuleViews::Type(&base) && !G::RuleViews::SelectionFlash());
        int result=9;
        CHECK(!G::RuleViews::LayerOption(shieldRules,PH_LAYER_SIGHT,0,result) && result==9);
        Actor test;
        test.Class=&receiver;
        test.House=&player;
        test.Strength=100;
        test.IsInLimbo=false;
        test.IsActive=true;
        G::ConfigureRuleType(shieldConfig,receiver);
        WarheadTypeClass w("B1_PIERCE");
        G::Shield::Warhead(shieldConfig,w.Name());
        YR_BShieldV1 preview{sizeof(preview)};
        CHECK(G::Shield::Inspect(test,&w,preview) && !preview.pierced);
        int originalArmor=1;
        CHECK(G::Shield::TargetArmor(test,w,originalArmor) && originalArmor==1);
        CHECK(G::ApplyObservation(test,"B1_DENY") && G::ObservationFrozen(test));
        CHECK(G::ApplyPhobosEffect(test,"B1_REJECT"));
        G::EndRules();
        CHECK(!G::ObservationFrozen(test) && !G::HasPhobosEffect(test,"B1_REJECT"));
        N::Engine::Retire();
        module.Stop();
        CHECK(!G::RuleViews::LayerOption(shieldRules,PH_LAYER_SIGHT,0,result));
        std::printf("PASS B1 %s short table fallbacks and unload\n",prefix);
        return 0;
    }
    WarheadTypeClass wh("B_WARHEAD");
    CheckBoundPlans(probe,player,shieldConfig,shieldRules);
    {
        namespace Shield=GameExtensions::Shield;
        UnitTypeClass receiver("B_RECEIVER"),donor("B_DONOR");
        receiver.Armor=ArmorType(1);
        donor.Armor=ArmorType(3);
        Actor shielded;
        shielded.Class=&receiver;
        shielded.House=&player;
        shielded.IsInLimbo=false;
        shielded.IsActive=true;
        shielded.Strength=100;
        GameExtensions::ConfigureRuleType(shieldConfig,receiver);
        int effective=1;
        CHECK(Shield::TargetArmor(shielded,wh,effective) && effective==int(Armor_From_Name("heavy")) && effective!=1);
        UnitTypeClass unchanged("B_KEEP_ARMOR");
        GameExtensions::ConfigureRuleType(shieldConfig,unchanged);
        shielded.Class=&unchanged;
        effective=1;
        CHECK(Shield::TargetArmor(shielded,wh,effective) && effective==1);
        shielded.Class=&receiver;
        GameExtensions::ConfigureRuleType(shieldConfig,donor);
        CHECK(Shield::TargetArmor(shielded,wh,effective) && effective==3);
        CHECK(!shielded.ShieldData.HP);
        TechnoClass* shieldSource=nullptr;
        const auto boundShield=B::Ref(&shielded);
        YR_BShieldV1 shieldInfo{sizeof(shieldInfo)};
        CHECK(B::Operations()->shield(&boundShield,-1,&shieldInfo)==1 && !shieldInfo.initialized &&
            !shielded.ShieldData.HP && shieldInfo.points==100 && shieldInfo.maximum==100 &&
            shieldInfo.armor==3 && shieldInfo.requires_power && !shieldInfo.offline);
        --shieldInfo.struct_size;
        CHECK(B::Operations()->shield(&boundShield,-1,&shieldInfo)==YR_SIM_BAD_ARGUMENT);
        ++shieldInfo.struct_size;
        CHECK(B::Operations()->shield(&boundShield,INT_MAX,&shieldInfo)==YR_SIM_BAD_ARGUMENT);
        Shield::Tick(shielded);
        CHECK(shielded.ShieldData.HP==100);
        shielded.Deactivated=true;
        CHECK(Shield::TargetArmor(shielded,wh,effective));
        Shield::Tick(shielded);
        CHECK(!Shield::TargetArmor(shielded,wh,effective));
        CHECK(B::Operations()->shield(&boundShield,-1,&shieldInfo)==1 && shieldInfo.initialized &&
            shieldInfo.offline && shieldInfo.points==100);
        RunCase([&] {
            int hp=90,due=0,hit=10;
            CHECK(!B::ShieldPlan(YR_B_SHIELD_HIT,shielded,&wh,10,0,hp,due,hit));
            shielded.Deactivated=false;
            CHECK(!Shield::TargetArmor(shielded,wh,effective));
            Shield::Tick(shielded);
            for (int invalid : {77,78,79}) {
                CHECK(!B::ShieldPlan(YR_B_SHIELD_HIT,shielded,&wh,invalid,0,hp,due,hit));
                CHECK(hp==90 && !due && hit==10);
            }
            CHECK(B::ShieldPlan(YR_B_SHIELD_HIT,shielded,&wh,10,0,hp,due,hit) &&
                hp==70 && due==Frame+5 && hit==3 && shielded.ShieldData.HP==100);
            hit=0;
            CHECK(B::ShieldPlan(YR_B_SHIELD_RECOVER,shielded,nullptr,0,0,hp,due,hit) &&
                !hit && probe->timing(78)==5);
            WarheadTypeClass skip("B_SKIP_SHIELD");
            effective=1;
            hit=10;
            CHECK(!Shield::TargetArmor(shielded,skip,effective) && effective==1);
            CHECK(Shield::PrepareReceipt(shielded) && Shield::Receive(shielded,shieldSource,skip,hit,0,shielded.House) && hit==10 && shielded.ShieldData.HP==100 &&
                probe->timing(88)==2 && !probe->timing(89));
            const int savedFrame=Frame;
            CHECK(Shield::PrepareReceipt(shielded) && Shield::Receive(shielded,shieldSource,wh,hit,0,shielded.House) && hit==3 &&
                shielded.ShieldData.HP==70 && shielded.ShieldDeadline()==Frame+5 && probe->timing(89)==1);
            hit=80;
            CHECK(Shield::PrepareReceipt(shielded) && Shield::Receive(shielded,shieldSource,wh,hit,0,shielded.House) && !hit && !shielded.ShieldData.HP &&
                shielded.ShieldDeadline()==Frame+5 && probe->timing(89)==2);
            CHECK(!Shield::TargetArmor(shielded,wh,effective));
            Frame+=4;
            Shield::Tick(shielded);
            CHECK(!shielded.ShieldData.HP && probe->timing(89)==2);
            ++Frame;
            shielded.Deactivated=true;
            Shield::Tick(shielded);
            CHECK(!shielded.ShieldData.HP && probe->timing(89)==2);
            shielded.Deactivated=false;
            Shield::Tick(shielded);
            Shield::Tick(shielded);
            std::printf("B126 resume hp=%d due=%d commits=%d\n",shielded.ShieldData.HP,shielded.ShieldDeadline(),probe->timing(89));
            CHECK(shielded.ShieldData.HP==100 && !shielded.ShieldDeadline() && probe->timing(89)==3);
            CHECK(Shield::TargetArmor(shielded,wh,effective) && effective==3);
            Frame=savedFrame;
            std::puts("b126 shield targeting, hit, break and deferred respawn OK");
        });
        shielded.Deactivated=false;
        Shield::Sample current{};
        CHECK(Shield::Read(shielded,current) && current.points==100);
        {
            WarheadTypeClass pierce("B1_PIERCE"),shatter("B1_BREAK");
            Shield::Warhead(shieldConfig,pierce.Name());
            Shield::Warhead(shieldConfig,shatter.Name());
            YR_BShieldV1 preview{sizeof(preview)};
            int hit=9,armor=1;
            CHECK(Shield::Inspect(shielded,&pierce,preview) && preview.pierced && !preview.shatter);
            CHECK(!Shield::TargetArmor(shielded,pierce,armor) && armor==1);
            CHECK(Shield::PrepareReceipt(shielded) && Shield::Receive(shielded,shieldSource,pierce,hit,0,shielded.House) && hit==9 && shielded.ShieldData.HP==100);
            CHECK(Shield::Inspect(shielded,&shatter,preview) && !preview.pierced && preview.shatter);
            CHECK(Shield::TargetArmor(shielded,shatter,armor) && armor==3);
            Actor other;
            other.Class=&receiver;
            other.House=&player;
            other.IsActive=true;
            other.IsInLimbo=false;
            other.Strength=100;
            Shield::Tick(other);
            CHECK(Shield::PrepareReceipt(other) && Shield::Receive(other,shieldSource,shatter,hit,0,other.House) && !other.ShieldData.HP);
        }
        {
            namespace D=GameExtensions::Directional;
            WarheadTypeClass angled("B_ANGLE");
            WeaponTypeClass cannon("B_ANGLE_GUN");
            cannon.WarheadPtr=&angled;
            receiver.MaxStrength=100;
            const auto facing=shielded.PrimaryFacing.Current().As_Int()&65535;
            D::Shot shot;
            shot.incoming=facing;
            auto ask=[&](int d) {
                return B::HitPolicy(YR_B_POLICY_RECEIVE,shielded,&actor,&player,angled,7,d,-1,&shot);
            };
            CHECK(ask(0).factor==1.);
            shot.weapon=&cannon;
            CHECK(ask(64).Scale(7)==14 && ask(65).Scale(7)==7);
            shot.incoming=(facing+16384)&65535;
            CHECK(ask(0).Scale(-7)==-1 && ask(0).Scale(7)==1 && !ask(0).Scale(0));
            shot.incoming=(facing+32768)&65535;
            CHECK(!ask(0).Scale(7));
            shot.incoming=D::Bearing(0.,0.);
            CHECK(ask(0).factor==1.);
            CHECK(D::Bearing(0.,10.)==0 && D::Bearing(-10.,0.)==16384);
            shot.incoming=facing;
            int amount=7;
            D::Hit hit(&shot,&shielded,amount);
            int unrelated=7;
            CHECK(!D::Hit::Take(&shielded,unrelated));
            const auto cap=rules.MaxDamage;
            rules.MaxDamage=500;
            shielded.TechnoClass::Take_Damage(amount,0,&angled,&actor,false,false,&player);
            // One 2x directional adjustment, then the probe's +1 DAMAGE hook.
            CHECK(shielded.Strength==100 && shielded.ShieldData.HP==85 && !D::Hit::Take(&shielded,amount));
            WarheadTypeClass guard("B_GUARD");
            shielded.IronCurtainTimer=15;
            shielded.ForceShielded=0;
            CHECK(!B::Protection(shielded,&guard,&actor,&player,99));
            CHECK(!B::Protection(shielded,&angled,&actor,&player,7));
            CHECK(B::Protection(shielded,&guard,&actor,&player,7)==1);
            // DAMAGE adds one. The signed ARMOR fixture forwards exactly 15
            // and converts other positive inputs to healing.
            amount=14;
            shielded.TechnoClass::Take_Damage(amount,0,&guard,&actor,false,false,&player);
            CHECK(shielded.IsIronCurtained() && shielded.Strength==100 && shielded.ShieldData.HP==70);
            shielded.ForceShielded=1;
            CHECK(B::Protection(shielded,&guard,&actor,&player,7)==-1);
            amount=-7;
            CHECK(shielded.TechnoClass::Take_Damage(amount,0,&guard,&actor,false,false,&player)==RESULT_NONE &&
                !amount && shielded.ShieldData.HP==70 && shielded.IsIronCurtained());
            shielded.IronCurtainTimer=0;
            shielded.ForceShielded=0;
            rules.MaxDamage=cap;
        }
    }
    CHECK(Modify_Damage(10,&wh,ArmorType(0),0)==-4);
    {
        WarheadTypeClass scaled("B_SIGN");
        rules.MaxDamage=500;
        scaled.SpreadFactor=1.0f;
        scaled.PercentAtMax=0.5f;
        scaled.Modifier[0]=0.5;
        CHECK(Modify_Damage(-4,&scaled,ArmorType(0),8)==0);
        CHECK(Modify_Damage(-4,&scaled,ArmorType(0),7)==-4);
        CHECK(Modify_Damage(-101,&scaled,ArmorType(0),128)==-37);
        CHECK(Modify_Damage(-101,&scaled,ArmorType(0),256)==-25);
        scaled.Modifier[0]=-1.0;
        CHECK(Modify_Damage(-900,&scaled,ArmorType(0),0)==500);
        scaled.Modifier[0]=4.0;
        CHECK(Modify_Damage(-INT_MAX,&scaled,ArmorType(0),0)==-INT_MAX);
        RunCase([&] {
            const auto prior=type.Armor;
            type.Armor=ArmorType(0);
            scaled.Modifier[0]=2.5;
            BattleResults base{},after{};
            probe->read(&base);
            const auto seed=Scen->RandomNumber.Diagnostic_State_Hash();
            CHECK(B::EstimateDamage(15,&scaled,actor,128)==27);
            CHECK(B::EstimateDamage(-101,&scaled,actor,128)==0);
            CHECK(B::EstimateDamage(-101,&scaled,actor,7)==-101);
            CHECK(!B::EstimateDamage(15,nullptr,actor,0));
            CHECK(!Modify_Damage(0,&scaled,type.Armor,0) && !Modify_Damage(15,nullptr,type.Armor,0));
            const bool inert=Scen->Special.IsInert;
            Scen->Special.IsInert=true;
            CHECK(!B::EstimateDamage(15,&scaled,actor,0) && !Modify_Damage(-101,&scaled,type.Armor,0));
            Scen->Special.IsInert=inert;
            probe->read(&after);
            CHECK(after.calls[YR_B_ARMOR]==base.calls[YR_B_ARMOR] &&
                  after.calls[YR_B_SIGNED_ARMOR]==base.calls[YR_B_SIGNED_ARMOR]);
            // The probe leaves 15 alone and replaces 10 with -4, which
            // explicitly declines signed scaling. Check dispatch after replacement.
            CHECK(Modify_Damage(15,&scaled,type.Armor,128)==27);
            CHECK(Modify_Damage(10,&scaled,type.Armor,7)==-4);
            CHECK(Modify_Damage(10,&scaled,type.Armor,8)==0);
            CHECK(Modify_Damage(-101,&scaled,type.Armor,128)==-187);
            probe->read(&after);
            CHECK(after.calls[YR_B_ARMOR]==base.calls[YR_B_ARMOR]+4 &&
                  after.calls[YR_B_SIGNED_ARMOR]==base.calls[YR_B_SIGNED_ARMOR]+3);
            CHECK(Scen->RandomNumber.Diagnostic_State_Hash()==seed);
            type.Armor=prior;
        });
    }
    Reset_Radar_Event_Cells();
    {
        RadarEventClass major(RADAREVENT_COMBAT,Cell(10,10));
        CHECK(Recall_Radar_Event_Cell()==Cell(10,10));
        RadarEventClass minor(RADAREVENT_UNIT_PRODUCED,Cell(11,11));
        CHECK(minor.Location==Cell(11,11) && Recall_Radar_Event_Cell()==Cell(10,10));
    }
    Reset_Radar_Event_Cells();
    CHECK(Recall_Radar_Event_Cell()==CELL_NONE);
    std::puts("targeting, script, armor OK");
    BattleResults stats{};
    struct SiteStorage { BuildingTypeClass value{"B_SITE"}; };
    auto siteStorage=std::make_unique<SiteStorage>();
    auto& site=siteStorage->value;
    CHECK(!B::Plan(YR_B_NODE,&player,{0,1,0,0,YR_TECHNO_BUILDING,site.Fetch_Heap_ID()},1,0,1));
    auto computerStorage=std::make_unique<HouseStorage>(country);
    auto& computer=computerStorage->value;
    computer.IsStarted=true;
    RunCase([&] {
#include "yrpp_b2_sample_check.inc"
    });
    RunCase([&] {
        std::puts("begin b2_share_live");
#include "yrpp_b2_share_live.inc"
    });
    RunCase([&] {
        CHECK(!OutList.Count && !DoList.Count);
        const int oldRate=Session.FrameSendRate;
        Session.FrameSendRate=1;
        auto packetCase=[&](int firstOwner,int secondOwner,int expected) {
            EventClass first;
            first.Type=EventClass::MEGAMISSION;
            first.Data.MegaMission={};
            auto& m=first.Data.MegaMission;
            m.Mission=MISSION_GUARD;
            m.IsPlanningEvent=6;
            m.Slot=-1;
            m.Whom={701,RTTI_UNIT};
            m.Follow={firstOwner,RTTI_NONE};
            auto next=first;
            next.Data.MegaMission.Whom={702,RTTI_UNIT};
            next.Data.MegaMission.Follow.ID=secondOwner;
            CHECK(OutList.Add(first) && OutList.Add(next));
            unsigned char packet[256]{};
            EventClass header;
            header.Type=EventClass::FRAMESYNC;
            header.ID=PlayerPtr->HeapID;
            header.Frame=1;
            header.Data.FrameInfo={};
            constexpr int prefix=offsetof(EventClass,Data)+sizeof(header.Data.FrameInfo);
            std::memcpy(packet,&header,prefix);
            int added=0;
            const int size=Add_Compressed_Events(packet,sizeof(packet),1,prefix,2,&added);
            CHECK(added==2 && DoList.Count==2 && !OutList.Count && packet[prefix+1]==expected);
            DoList.Init();
            CHECK(Extract_Compressed_Events(packet,size)==2 && DoList.Count==2);
            const auto& a=DoList[0].Data.MegaMission;
            const auto& b=DoList[1].Data.MegaMission;
            CHECK(a.IsPlanningEvent==6 && b.IsPlanningEvent==6 && a.Whom.ID==701 && b.Whom.ID==702);
            CHECK(a.Follow.ID==firstOwner && b.Follow.ID==secondOwner);
            DoList.Init();
        };
        packetCase(801,802,1); // separate orders
        packetCase(803,803,2); // new pair
        packetCase(804,804,0); // cached units, current owner
        packetCase(805,806,1); // cache cannot override a different owner
        Session.FrameSendRate=oldRate;
        std::puts("shared orders: separate, combined, cached and owner change OK");
    });
    const auto oldCategory=site.BuildCat;
    site.BuildCat=5;
    CHECK(ProductionAdmission::TryDefense(computer,site.Fetch_Heap_ID()));
    probe->read(&stats);
    CHECK(stats.calls[YR_B_PRODUCTION]==1 && !stats.calls[YR_B_ORDER_RESULT] && !computer.Primary_ForDefenses);
    CHECK(computer.Begin_Production(RTTI_BUILDINGTYPE,site.Fetch_Heap_ID(),false,false)==PROD_CANT);
    probe->read(&stats);
    CHECK(stats.calls[YR_B_QUEUE_BEGIN]==1 && stats.calls[YR_B_QUEUE_RESULT]==1 && !computer.Primary_ForDefenses);
    site.BuildCat=oldCategory;
    {
        FactoryClass f;
        const auto generation=N::Scenario().generation;
        YR_BLineV1 line{sizeof(line)};
        CHECK(B::Operations()->line(generation,-1,&line) && line.total>0);
        const int index=line.total-1;
        CHECK(B::Operations()->line(generation,index,&line) && line.id==f.Fetch_ID());
        CHECK(!B::Operations()->line(generation+1,index,&line));
        actor.House=&computer;
        f.Set(actor);
        CHECK(B::Operations()->line(generation,index,&line) && line.product==actor.Fetch_ID() && line.finished);
        const bool allowed=rules.AllowParallelAIQueues;
        rules.AllowParallelAIQueues=true;
        auto** ground=computer.AI_Production_Slot(RTTI_UNITTYPE,false);
        auto** naval=computer.AI_Production_Slot(RTTI_UNITTYPE,true);
        CHECK(ground && naval && ground!=naval && !*ground && !*naval);
        FactoryClass independent;
        *ground=&f;
        *naval=&independent;
        CHECK(f.Completed());
        CHECK(!*ground && *naval==&independent);
        computer.Release_AI_Production(&independent);
        CHECK(!*naval);
        rules.AllowParallelAIQueues=allowed;
        rules.MaximumQueuedObjects=8;
        using Orders=YR::Common::Production::Engine::Orders;
        CHECK(GameExtensions::QueueBuildings());
        {
            BuildingTypeClass defense("B_DEFENSE");
            const auto category=site.BuildCat;
            site.BuildCat=0;
            defense.BuildCat=5;
            auto* oldBuildings=computer.BuildingFactory;
            auto* oldDefense=computer.Primary_ForDefenses;
            computer.BuildingFactory=&f;
            computer.Primary_ForDefenses=&independent;
            independent.Set(actor);
            CHECK(!Orders::Enqueue(independent,defense) && independent.Completed());
            CHECK(!Orders::Enqueue(f,defense) && !Orders::Enqueue(independent,site));
            CHECK(Orders::Enqueue(f,site) && Orders::Enqueue(independent,defense));
            CHECK(Orders::Enqueue(f,site) && Orders::Enqueue(independent,defense));
            // Same rebuild used after all native factory references are restored.
            ProductionIndex::Clear();
            ProductionIndex::Rebuild();
            CHECK(f.Total(&site)==2 && independent.Total(&defense)==2);
            CHECK(!f.Is_Queued(&defense) && !independent.Is_Queued(&site));
            const auto credits=computer.Available_Money();
            CHECK(!Orders::Remove(f,0,defense).Removed && !Orders::Remove(independent,0,site).Removed);
            CHECK(Orders::Remove(independent,0,defense).Removed==1 &&
                independent.PendingCount()==1 && f.PendingCount()==2);
            CHECK(Orders::RemoveMatching(f,site,true).Removed==2 && !f.PendingCount() &&
                independent.PendingAt(0)==&defense);
            CHECK(Orders::RemoveMatching(independent,defense,true).Removed==1 && !independent.PendingCount());
            CHECK(computer.Available_Money()==credits && !f.Total(&site) && !independent.Total(&defense));
            const auto record=Session.Record;
            Session.Record=true;
            CHECK(!GameExtensions::QueueBuildings() && !Orders::Enqueue(f,site));
            Session.Record=record;
            CHECK(GameExtensions::QueueBuildings());
            computer.BuildingFactory=oldBuildings;
            computer.Primary_ForDefenses=oldDefense;
            site.BuildCat=category;
        }
        CHECK(Orders::Enqueue(f,type));
        f.Resume_Queue();
        CHECK(f.PendingCount()==1 && f.PendingAt(0)==&type);
        Orders::Remove(f,0,type);
        actor.House=&player;
    }
    probe->read(&stats);
    CHECK(stats.calls[YR_B_LINE_CHANGE]>=3);
    BombClass bomb;
    actor.AttachedBomb=&bomb;
    bomb.Target=&actor;
    rules.IvanWarhead=nullptr;
    Actor attacker;
    attacker.Class=&type;
    attacker.House=&player;
    attacker.IsActive=true;
    attacker.IsInLimbo=false;
    attacker.Strength=100;
    bomb.Owner=&attacker;
    bomb.OwnerHouse=&player;
    bomb.DetonationFrame=Frame+20;
    CHECK(B::Damage(YR_B_DAMAGE,&attacker,&actor,&player,5,wh.ID,0)==6);
    CHECK(bomb.DetonationFrame==Frame && !bomb.Harmless && actor.AttachedBomb==&bomb);
    YR_BBombV1 outside{sizeof(outside)};
    const auto victim=B::Ref(&actor);
    CHECK(B::Operations()->bomb(0,&victim,&outside)==YR_SIM_DENIED);
    YR_BMagazineV1 clip{sizeof(clip)};
    CHECK(B::Operations()->magazine(0,&victim,&clip)==YR_SIM_DENIED);
    const int oldAmmo=actor.Ammo,oldMax=type.MaxAmmo,oldEmpty=type.EmptyReload;
    const auto oldArm=actor.Arm,oldReload=actor.ReloadTimer;
    type.MaxAmmo=6;
    type.EmptyReload=12;
    actor.Ammo=3;
    actor.Arm=9;
    Frame=1;
    { N::Engine::SimulationBatch batch; M::Tick(); M::Tick(); }
    probe->read(&stats);
    CHECK(stats.ticks==1 && stats.bomb==1 && stats.second==YR_SIM_REJECTED);
    CHECK(stats.calls[PROBE_AMMO_REJECT] && stats.calls[PROBE_AMMO] && stats.calls[PROBE_AMMO_EXPIRED]);
    CHECK(actor.Ammo==0 && actor.ReloadTimer.Value()==12 && actor.Arm.Value()==0);
    CHECK(B::Operations()->set_ammo(0,&clip,2,0)==YR_SIM_DENIED);
    {
        const auto savedRank=actor.Veterancy.Experience;
        const int base=type.Reload,wrap=type.PipWrap,increment=type.ReloadIncrement;
        const auto calls=stats.calls[YR_B_RELOAD_DURATION];
        actor.Veterancy.Set_Elite(true);
        actor.StartReloading();
        CHECK(actor.ReloadTimer.Value()==4);
        actor.Veterancy.Set_Rookie(true);
        type.EmptyReload=0;
        actor.StartReloading();
        CHECK(actor.ReloadTimer.Value()==0);
        type.Reload=10;
        type.PipWrap=2;
        type.ReloadIncrement=2;
        actor.Ammo=4;
        actor.StartReloading();
        CHECK(actor.ReloadTimer.Value()==18);
        actor.Veterancy.Set_Veteran(true);
        actor.StartReloading();
        CHECK(actor.ReloadTimer.Value()==7);
        actor.Ammo=6;
        actor.StartReloading();
        probe->read(&stats);
        CHECK(actor.ReloadTimer.Value()==7 && stats.calls[YR_B_RELOAD_DURATION]==calls+3);
        actor.Veterancy.Experience=savedRank;
        type.Reload=base;
        type.PipWrap=wrap;
        type.ReloadIncrement=increment;
    }
    type.MaxAmmo=oldMax;
    type.EmptyReload=oldEmpty;
    actor.Ammo=oldAmmo;
    actor.Arm=oldArm;
    actor.ReloadTimer=oldReload;
    CHECK(bomb.Harmless && !actor.AttachedBomb);
    CHECK(stats.expired==0 && stats.malformed==YR_SIM_BAD_ARGUMENT);
    CHECK(stats.delivery==YR_B_GRANTED && stats.removed==1 && !stats.blocked);
    CHECK(stats.calls[YR_B_DELIVERED]==1 && !stats.calls[YR_B_LAUNCH]);
    CHECK(!GameExtensions::Counters::VirtualCount(player,site.Fetch_Heap_ID()));
    CHECK(stats.strict==YR_SIM_REJECTED && stats.skip==1 && stats.applied==1 && stats.delayed==1);
    CHECK(stats.calls[YR_B_EFFECT]==2 && stats.attribution==2);
    CHECK(stats.calls[PROBE_ACTOR]);
    CHECK(stats.calls[PROBE_EXPIRED]);
    CHECK(stats.calls[PROBE_LAYER]);
    CHECK(stats.calls[PROBE_QUERY]);
    CHECK(stats.calls[PROBE_PREFIX]);
    CHECK(stats.calls[PROBE_PERMISSION]);
    CHECK(GameExtensions::ActivePhobosTypes(actor)==1);
    probe->read(&stats);
    CHECK(!stats.calls[YR_B_LAYER_CHANGE]);
    YR_BLayerInfoV1 viewLayer{{sizeof(viewLayer)}};
    CHECK(B::Operations()->effect_layer(&victim,1,&viewLayer.base) &&
        viewLayer.base.struct_size==sizeof(viewLayer) && !viewLayer.base.applied &&
        viewLayer.state==YR_B_WAIT_LAYER && viewLayer.projected_start==Frame+3 &&
        viewLayer.projected_end==Frame+43 && viewLayer.duration==40);
    GameExtensions::PauseForObservation(actor);
    GameExtensions::PauseForObservation(actor);
    probe->read(&stats);
    CHECK(stats.calls[PROBE_BEGIN_LAYER]==1);
    Frame+=3;
    CHECK(B::Operations()->effect_layer(&victim,1,&viewLayer.base) &&
        viewLayer.state==YR_B_LIVE_LAYER && !viewLayer.base.applied);
    CHECK(GameExtensions::ActivePhobosTypes(actor)==2);
    GameExtensions::PauseForObservation(actor);
    probe->read(&stats);
    CHECK(stats.calls[PROBE_BEGIN_LAYER]==2);
    Frame+=40;
    CHECK(B::Operations()->effect_layer(&victim,1,&viewLayer.base) &&
        viewLayer.state==YR_B_ENDED_LAYER && viewLayer.base.applied);
    CHECK(GameExtensions::ActivePhobosTypes(actor)==0);
    probe->read(&stats);
    CHECK(!stats.calls[PROBE_END_LAYER]);
    GameExtensions::PauseForObservation(actor);
    probe->read(&stats);
    CHECK(stats.calls[PROBE_END_LAYER]==2 && stats.calls[PROBE_NEXT_LAYER]==1);
    YR_BLayerV1 nextLayer{sizeof(nextLayer)};
    CHECK(B::Operations()->effect_layer(&victim,0,&nextLayer) && nextLayer.count==1 &&
        !std::strcmp(nextLayer.name,"B_NEXT") && nextLayer.origin_id==actor.Fetch_ID() &&
        nextLayer.invoker_id==attacker.Fetch_ID() && nextLayer.house_id==player.Fetch_ID() &&
        nextLayer.end-nextLayer.start==17 && !nextLayer.applied);
    GameExtensions::PauseForObservation(actor);
    CHECK(GameExtensions::ApplyPhobosEffect(actor,"B_NEXT",11,&attacker));
    probe->read(&stats);
    CHECK(stats.calls[PROBE_BEGIN_LAYER]==3 && stats.calls[PROBE_STACK_LAYER]==1);
    B::EndingLayers(actor);
    probe->read(&stats);
    CHECK(stats.calls[PROBE_DEATH_LAYER]==2);
    const char* ending[]={"B_NEXT"};
    CHECK(GameExtensions::CommandDetach(actor,false,ending,1)==2);
    CHECK(!GameExtensions::CommandDetach(actor,false,ending,1));
    CHECK(GameExtensions::ActivePhobosTypes(actor)==0);
    probe->read(&stats);
    CHECK(stats.calls[PROBE_CANCEL_LAYER]==2 && stats.calls[PROBE_LAST_LAYER]==1 &&
        stats.calls[PROBE_BAD_LAYER]==2);
    {
        WeaponTypeClass apply("B_APPLY"),bad("B_INVALID"),trim("B_TRIM");
        apply.WarheadPtr=bad.WarheadPtr=trim.WarheadPtr=&wh;
        B::LayerInput(attacker,&actor,&bad);
        CHECK(!GameExtensions::ActivePhobosTypes(actor));
        B::LayerInput(attacker,&actor,&apply);
        B::LayerInput(attacker,&actor,&trim);
        CHECK(B::Operations()->effect_layer(&victim,0,&nextLayer) && nextLayer.count==1 &&
            nextLayer.source_kind==YR_B_ORIGIN_WARHEAD && nextLayer.origin_id==wh.Fetch_ID() &&
            nextLayer.invoker_id==attacker.Fetch_ID() && nextLayer.house_id==player.Fetch_ID());
        B::LayerInput(attacker,&actor,&apply);
        GameExtensions::PauseForObservation(actor);
        B::LayerInput(attacker,&actor,&trim);
        CHECK(B::Operations()->effect_layer(&victim,0,&nextLayer) && nextLayer.count==1);
        CHECK(GameExtensions::CommandDetach(actor,false,ending,1)==1);
        probe->read(&stats);
        CHECK(stats.calls[PROBE_EDIT_OK]==2 && stats.calls[PROBE_EDIT_BAD]==1 &&
            stats.calls[PROBE_EDIT_DROP]==1);
        CHECK(GameExtensions::ApplyPhobosEffect(actor,"B_ACTIVE",12,&attacker));
        probe->read(&stats);
        const auto acquired=stats.calls[PROBE_BEGIN_LAYER];
        CHECK(GameExtensions::ApplyPhobosEffect(actor,"B_ACTIVE",21,&attacker));
        probe->read(&stats);
        CHECK(acquired==stats.calls[PROBE_BEGIN_LAYER]);
        CHECK(B::Operations()->effect_layer(&victim,0,&nextLayer) &&
            nextLayer.end==Frame+21 && nextLayer.applied);
        CHECK(GameExtensions::RemovePhobosEffect(actor,"B_ACTIVE",0));
        probe->pulse(6001,3,nullptr);
        auto applyGain=[&](int d,TechnoClass& from){ return GameExtensions::ApplyPhobosEffect(actor,"B1_GAIN",d,&from); };
        CHECK(!applyGain(9,actor) && !applyGain(11,actor));
        CHECK(applyGain(41,attacker) && applyGain(22,actor) && applyGain(36,actor));
        CHECK(B::Operations()->effect_layer(&victim,0,&nextLayer) && nextLayer.end==Frame+36);
        CHECK(B::Operations()->effect_layer(&victim,1,&nextLayer) && nextLayer.end==Frame+36);
        CHECK(!B::Operations()->effect_layer(&victim,2,&nextLayer));
        probe->pulse(6001,0,nullptr);
        CHECK(!applyGain(11,actor) && applyGain(9,actor));
        CHECK(B::Operations()->effect_layer(&victim,0,&nextLayer) && nextLayer.end==Frame+9);
        CHECK(applyGain(10,actor));
        CHECK(B::Operations()->effect_layer(&victim,0,&nextLayer) && nextLayer.end==Frame+10);
        CHECK(GameExtensions::RemovePhobosEffect(actor,"B1_GAIN",0));
        probe->pulse(0,0,nullptr);
    }
    RunCase([&] {
        const int ammo=actor.Ammo;
        actor.Ammo=9;
        CHECK(!probe->timing(74) && GameExtensions::ApplyPhobosEffect(actor,"B_WATCH",50,&attacker));
        const auto calls=probe->timing(74);
        CHECK(calls && calls==probe->timing(75) && GameExtensions::ActivePhobosTypes(actor)==1);
        actor.Ammo=8;
        CHECK(B::Operations()->effect_layer(&victim,0,&viewLayer.base) && viewLayer.state==YR_B_LIVE_LAYER);
        CHECK(probe->timing(74)==calls && !probe->timing(76));
        attacker.IsInLimbo=true;
        GameExtensions::PauseForObservation(actor);
        CHECK(probe->timing(74)==calls+1 && probe->timing(75)==calls && probe->timing(76)==1);
        CHECK(!GameExtensions::ActivePhobosTypes(actor));
        GameExtensions::PauseForObservation(actor);
        CHECK(probe->timing(74)==calls+1 && probe->timing(76)==1);
        attacker.IsInLimbo=false;
        actor.Ammo=ammo;
        const int savedAmmo=attacker.Ammo;
        actor.Ammo=attacker.Ammo=7;
        YR_BLayerRecordV1 seq{sizeof(seq)};
        CHECK(layerOrder->ordered_layer(-1,&seq) && !layerOrder->ordered_layer(-2,&seq));
        const int baseCount=seq.count;
        CHECK(!baseCount); // A trimmed prefix must not leave the surviving B_NEXT orphaned.
        const auto adds=probe->timing(167),moves=probe->timing(168),removes=probe->timing(169);
        CHECK(GameExtensions::ApplyPhobosEffect(actor,"B_WATCH",37,&attacker));
        CHECK(layerOrder->ordered_layer(baseCount,&seq) && seq.serial && seq.recipient.id==actor.Fetch_ID() &&
            !strcmp(seq.name,"B_WATCH") && seq.state==YR_B_LIVE_LAYER);
        const auto firstSerial=seq.serial;
        CHECK(GameExtensions::ApplyPhobosEffect(attacker,"B_WATCH",5,&actor));
        CHECK(layerOrder->ordered_layer(baseCount+1,&seq) && seq.serial>firstSerial && probe->timing(167)==adds+2);
        const auto high=seq.serial,rev=seq.revision;
        CHECK(GameExtensions::CommandTransfer(actor,attacker)==-1 && !probe->timing(77));
        CHECK(layerOrder->ordered_layer(-1,&seq) && seq.revision==rev && probe->timing(168)==moves);
        CHECK(GameExtensions::ActivePhobosTypes(actor)==1 && GameExtensions::ActivePhobosTypes(attacker)==1);
        CHECK(GameExtensions::RemovePhobosEffect(attacker,"B_WATCH",0));
        const auto published=probe->timing(161),emptied=probe->timing(162);
        CHECK(GameExtensions::CommandTransfer(actor,attacker)==1 && probe->timing(77)==1);
        CHECK(layerOrder->ordered_layer(baseCount,&seq) && seq.serial==firstSerial &&
            seq.recipient.id==attacker.Fetch_ID() && seq.count==baseCount+1 && seq.revision>rev &&
            GameExtensions::LayerOrder::Watermark()==high && probe->timing(168)==moves+1 &&
            probe->timing(169)==removes+1 && !layerOrder->ordered_layer(baseCount+1,&seq));
        --seq.struct_size;
        CHECK(!layerOrder->ordered_layer(-1,&seq));
        CHECK(probe->timing(161)==published+2 && probe->timing(162)==emptied+1);
        CHECK(!GameExtensions::CommandTransfer(actor,attacker) && probe->timing(77)==1);
        (void)GameExtensions::ActivePhobosTypes(attacker);
        (void)GameExtensions::PhobosSpeed(attacker);
        CHECK(probe->timing(161)==published+2);
        RunCase([&] {
            Actor loaded,rejected;
            for (auto* t : {&loaded,&rejected}) {
                t->Class=attacker.Class;
                t->House=attacker.House;
                t->IsActive=true;
                t->IsInLimbo=false;
                t->Ammo=7;
                t->Strength=100;
            }
            IStream* stream=nullptr;
            CHECK(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)));
            CHECK(SUCCEEDED(GameExtensions::Obs::Save(attacker,stream)));
            ULARGE_INTEGER length{};
            CHECK(SUCCEEDED(stream->Seek({},STREAM_SEEK_END,&length)) && length.QuadPart>8);
            CHECK(SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)));
            CHECK(SUCCEEDED(GameExtensions::Obs::Load(loaded,stream)));
            const auto copy=B::Ref(&loaded);
            YR_BLayerV1 layer{sizeof(layer)};
            CHECK(B::Operations()->effect_layer(&copy,0,&layer) && layer.count==1 &&
                layer.invoker_id==attacker.Fetch_ID() && layer.end==Frame+37 && layer.applied);
            const auto transfers=probe->timing(77);
            GameExtensions::PauseForObservation(loaded);
            CHECK(GameExtensions::ActivePhobosTypes(loaded)==1 && probe->timing(77)==transfers);
            // Detached copies are legal in isolation, never in a restored world.
            CHECK(!GameExtensions::LayerOrder::Restore(high) && !GameExtensions::LayerOrder::Watermark());
            length.QuadPart=8;
            CHECK(SUCCEEDED(stream->SetSize(length)) && SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)));
            CHECK(FAILED(GameExtensions::Obs::Load(rejected,stream)) && !rejected.Observations);
            stream->Release();
        });
        seq.struct_size=sizeof(seq);
        CHECK(!GameExtensions::LayerOrder::Restore(firstSerial-1));
        CHECK(GameExtensions::LayerOrder::Restore(high) &&
            layerOrder->ordered_layer(baseCount,&seq) && seq.serial==firstSerial &&
            seq.recipient.id==attacker.Fetch_ID() && seq.count==baseCount+1 &&
            probe->timing(167)==adds+2 && probe->timing(168)==moves+1);
        CHECK(!GameExtensions::ActivePhobosTypes(actor) && GameExtensions::ActivePhobosTypes(attacker)==1);
        CHECK(GameExtensions::RemovePhobosEffect(attacker,"B_WATCH",0));
        const uint64_t upper=(uint64_t{1}<<32)+high;
        CHECK(GameExtensions::LayerOrder::Restore(upper) && GameExtensions::LayerOrder::Watermark()==upper &&
            layerOrder->ordered_layer(-1,&seq) && seq.count==baseCount && GameExtensions::LayerOrder::Restore(high));
        actor.Ammo=ammo;
        attacker.Ammo=savedAmmo;
        std::puts("b119 committed layer conditions, atomic transfer and source expiry OK");
    });
    CheckEffectPlans(player,rules);
    {
        struct Art : ShapeSet { Art(){ Flags=0; Count=12; Width=Height=32; } } art;
        UnitTypeClass base("B_BODY"),land("B_LAND"),water("B_SEA");
        base.IsVoxel=land.IsVoxel=water.IsVoxel=false;
        base.MaxStrength=83;
        land.ImageData=water.ImageData=reinterpret_cast<SHPStruct*>(&art);
        land.ImageAllocated=water.ImageAllocated=false;
        Actor tank,one,two;
        tank.Class=&base;
        one.Class=two.Class=&land;
        tank.House=one.House=two.House=&player;
        tank.IsActive=one.IsActive=two.IsActive=true;
        tank.IsInLimbo=false;
        one.IsInLimbo=two.IsInLimbo=true;
        tank.Strength=41;
        tank.Ammo=5;
        tank.Veterancy.Set_Rookie(true);
        CHECK(B::Picture(YR_B_INSIGNIA,&tank,-1,1000).frame==3);
        tank.Veterancy.Set_Elite(true);
        CHECK(B::Picture(YR_B_INSIGNIA,&tank,15,1000).frame==5);
        tank.Veterancy.Set_Veteran(true);
        CHECK(B::Picture(YR_B_INSIGNIA,&tank,14,1000).frame==4);
        tank.Storage.Increase_Amount(0.75f,0);
        tank.Storage.Increase_Amount(1,3);
        land.Size=2;
        tank.Cargo.Attach(&one);
        CHECK(!B::UnitArt(tank,true));
        tank.Cargo.Attach(&two);
        {
            const B::BadgeView badgeView{base,&player,false};
            const ShapeSet* shape=&art;
            ConvertClass* pal=nullptr;
            int frame=-1;
            const auto weapon=tank.CurrentWeaponNumber;
            for (int k=91;k<=94;++k) {
                tank.CurrentWeaponNumber=k;
                CHECK(!B::Badge(tank,badgeView,shape,frame,pal) && frame==-1 && shape==&art);
            }
            tank.CurrentWeaponNumber=95;
            CHECK(B::Badge(tank,badgeView,shape,frame,pal) && !pal && frame==3);
            tank.CurrentWeaponNumber=96;
            CHECK(!B::Badge(tank,badgeView,shape,frame,pal) && frame==3);
            tank.CurrentWeaponNumber=97;
            CHECK(B::Badge(tank,badgeView,shape,frame,pal) && frame==5);
            tank.CurrentWeaponNumber=90;
            wchar_t cwd[MAX_PATH]{},folder[96]{};
            const auto length=GetCurrentDirectoryW(MAX_PATH,cwd);
            CHECK(length && length<MAX_PATH);
            swprintf_s(folder,L"badge-%lu-%llu",GetCurrentProcessId(),GetTickCount64());
            CHECK(CreateDirectoryW(folder,nullptr) && SetCurrentDirectoryW(folder));
            FILE* shp{};
            CHECK(!fopen_s(&shp,"B_BADGE.shp","wb"));
            const unsigned short header[4]={0,4,4,6};
            unsigned char records[6*24]{};
            CHECK(fwrite(header,1,sizeof(header),shp)==sizeof(header) &&
                fwrite(records,1,sizeof(records),shp)==sizeof(records) && !fclose(shp));
            frame=-1;
            CHECK(B::Badge(tank,badgeView,shape,frame,pal) && shape!=&art && shape->Get_Count()==6 && frame==3);
            CHECK(!fopen_s(&shp,"B_TUR.shp","wb"));
            const unsigned short turretHeader[4]={0,4,4,64};
            unsigned char turretRecords[64*24]{};
            CHECK(fwrite(turretHeader,1,sizeof(turretHeader),shp)==sizeof(turretHeader) &&
                fwrite(turretRecords,1,sizeof(turretRecords),shp)==sizeof(turretRecords) && !fclose(shp));
            const auto* turret=B::TurretImage(tank,base,31);
            CHECK(turret && turret->Get_Count()==64 && turret==B::TurretImage(tank,base,0));
            CHECK(!B::TurretImage(tank,base,1) && !B::TurretImage(tank,base,2));
            CHECK(!B::TurretImage(tank,base,3) && !B::TurretImage(tank,base,32));
            CHECK(B::TurretFrame(tank,base.Fetch_Heap_ID(),2,11,8,2)==3);
            CHECK(B::TurretFrame(tank,base.Fetch_Heap_ID(),2,99,8,2)==2);
            CHECK(B::TurretFrame(tank,base.Fetch_Heap_ID(),2,99,0,2)==0);
            const auto delta=base.PixelSelectionBracketDelta;
            base.PixelSelectionBracketDelta=-13;
            int x=10,y=6;
            tank.IsSelected=false;
            CHECK(!B::BadgePosition(tank,badgeView,x,y,0,0));
            tank.IsSelected=true;
            CHECK(B::BadgePosition(tank,badgeView,x,y,0,0) && x==14 && y==-7);
            tank.CurrentWeaponNumber=98;
            CHECK(B::BadgePosition(tank,badgeView,x,y,0,0) && x==14 && y==-7);
            base.PixelSelectionBracketDelta=delta;
            tank.IsSelected=false;
            CHECK(tank.Visual_Character()==VISUAL_HIDDEN);
            CHECK(tank.Visual_Character(true,&player)==VISUAL_NORMAL && tank.Visual_Character(false,&player)==VISUAL_NORMAL);
            tank.House=&computer;
            CHECK(tank.Visual_Character()==VISUAL_SHADOWY);
            tank.House=&player;
            CHECK(SetCurrentDirectoryW(cwd));
            tank.CurrentWeaponNumber=weapon;
        }
        CHECK(B::UnitArt(tank,false)==&land);
        CHECK(B::UnitArt(tank,true)==&water);
        tank.IsOnBridge=true;
        CHECK(B::UnitArt(tank,true)==&land);
        tank.IsOnBridge=false;
        water.IsVoxel=true;
        CHECK(B::UnitArt(tank,true)==&land);
        water.IsVoxel=false;
        water.ImageData=nullptr;
        CHECK(B::UnitArt(tank,true)==&land);
        CHECK(!B::UnitArt(tank,true,12));
        tank.Strength=42;
        CHECK(!B::UnitArt(tank,false));
        tank.Strength=41;
        tank.Ammo=-1;
        CHECK(!B::UnitArt(tank,false));
        tank.Ammo=7;
        CHECK(!B::UnitArt(tank,false));
        CHECK(GameExtensions::ApplyPhobosEffect(tank,"B_ACTIVE",12,&attacker));
        CHECK(B::UnitArt(tank,false)==&land);
        tank.Deactivated=true;
        CHECK(B::UnitArt(tank,false)==&land);
        tank.Deactivated=false;
        CHECK(GameExtensions::RemovePhobosEffect(tank,"B_ACTIVE",0));
        CHECK(!B::UnitArt(tank,false));
        tank.Ammo=8;
        CHECK(GameExtensions::ApplyPhobosEffect(tank,"B_RIDE",12,&attacker));
        CHECK(B::UnitArt(tank,false)==&land);
        tank.Deactivated=true;
        CHECK(!B::UnitArt(tank,false));
        tank.Deactivated=false;
        CHECK(B::UnitArt(tank,false)==&land);
        CHECK(GameExtensions::RemovePhobosEffect(tank,"B_RIDE",0));
        CHECK(!B::UnitArt(tank,false));
        tank.Ammo=5;
        tank.IsInLimbo=true;
        CHECK(!B::UnitArt(tank,false) && tank.Class==&base && tank.Strength==41);
        tank.Cargo.Detach(&one);
        tank.Cargo.Detach(&two);
        land.ImageData=nullptr;
    }
    {
        UnitTypeClass riderType("B_RIDER");
        Actor first,second;
        first.Class=second.Class=&riderType;
        first.House=second.House=&computer;
        first.IsActive=second.IsActive=true;
        first.IsInLimbo=second.IsInLimbo=true;
        first.Strength=second.Strength=42;
        actor.Cargo.Attach(&first);
        CHECK(B::Operations()->effect_layer(&victim,0,&viewLayer.base) &&
            viewLayer.base.invoker_id==first.Fetch_ID() && viewLayer.base.origin_id==first.Fetch_ID() &&
            viewLayer.base.house_id==computer.Fetch_ID() && viewLayer.state==YR_B_LIVE_LAYER &&
            viewLayer.firepower==1.25 && !viewLayer.base.end);
        const auto beforePower=probe->timing(161);
        actor.Deactivated=true;
        CHECK(B::Operations()->effect_layer(&victim,0,&viewLayer.base) &&
            viewLayer.state==YR_B_OFFLINE_LAYER && viewLayer.base.applied);
        CHECK(probe->timing(161)==beforePower);
        GameExtensions::PauseForObservation(actor);
        CHECK(probe->timing(161)==beforePower+1);
        GameExtensions::PauseForObservation(actor);
        CHECK(probe->timing(161)==beforePower+1);
        actor.Deactivated=false;
        GameExtensions::PauseForObservation(actor);
        CHECK(probe->timing(161)==beforePower+2);
        const char* names[]={"B_RIDE"};
        CHECK(!GameExtensions::CommandDetach(actor,false,names,1));
        actor.Cargo.Attach(&second);
        CHECK(B::Operations()->effect_layer(&victim,0,&viewLayer.base) &&
            viewLayer.base.count==1 && viewLayer.base.invoker_id==first.Fetch_ID());
        actor.Cargo.Detach(&first);
        CHECK(B::Operations()->effect_layer(&victim,0,&viewLayer.base) &&
            viewLayer.base.count==1 && viewLayer.base.invoker_id==second.Fetch_ID());
        CHECK(actor.Cargo.TransferTo(attacker.Cargo));
        CHECK(!GameExtensions::ActivePhobosTypes(actor) && GameExtensions::ActivePhobosTypes(attacker)==1);
        CHECK(attacker.Cargo.Detach_Object()==&second && !GameExtensions::ActivePhobosTypes(attacker));
    }
    std::puts("authorized delivery, revoke, bomb, effects, invalid inputs OK");
    TActionClass action;
    action.EffectLocation=WAYPT_COUNT;
    action.Action=TActionType(41);
    CHECK(!action(&player,&actor,nullptr,CELL_NONE));
    action.Action=TActionType(125);
    CHECK(!action(&player,&actor,nullptr,CELL_NONE));
    const int slot=10+10*MAP_CELL_W;
    // Construct the exact cell referenced by native Map[] accesses. Initialize
    // newly allocated slots once, as required by the native cell vector.
    const int oldSize=Map.Array.Length();
    if (oldSize<=slot) {
        Map.Array.Resize(slot+1);
        for(int i=oldSize;i<=slot;++i) Map.Array[i]=nullptr;
    }
    auto play=Map.PlayRect;
    Map.PlayRect=Rect(0,0,12,12);
    CellClass tile;
    tile.CellID=Cell(10,10);
    auto old=Map.Array[slot];
    Map.Array[slot]=&tile;
    RunCase([&] {
        struct Cyborg final : InfantryClass {
            int crawls{};
            bool Do_Action(DoType action,bool force,bool) override {
                if (action==DO_CRAWL && force && IsProne && Strength==10) ++crawls;
                return true;
            }
            ~Cyborg() override {Class=nullptr;House=nullptr;IsInLimbo=true;}
        };
        InfantryTypeClass body("E8_CYBORG");
        body.MaxStrength=43;
        body.Armor=ARMOR_NONE;
        body.IsCyborg=true;
        body.IsImmune=false;
        WarheadTypeClass weapon("E8_CRAWL");
        weapon.Modifier[ARMOR_NONE]=1.;
        Cyborg target;
        target.Class=&body;
        target.House=&computer;
        target.IsActive=true;
        target.Strength=12;
        target.Position=Coord(tile.CellID,0);
        const auto* art=rules.InfantryExplode;
        rules.InfantryExplode=nullptr;
        int amount=15;
        YR::Common::Combat::HealthChange settled{};
        CHECK(target.Take_Hull_Damage(amount,0,&weapon,nullptr,false,&player,nullptr,&settled)==RESULT_MAJOR);
        CHECK(amount==12 && target.Strength==10 && target.crawls==1 && target.IsProne);
        CHECK(settled.before==12 && settled.after==10 && settled.Delta()==-2);
        rules.InfantryExplode=art;
        Process_Deferred_Deletion();
        amount=-5;
        CHECK(target.Take_Hull_Damage(amount,0,&weapon,nullptr,true,&player,nullptr,&settled)==RESULT_NONE &&
            settled.before==10 && settled.after==15 && settled.reason==YR::Common::Combat::Change::Heal);
        amount=0;
        CHECK(target.Take_Hull_Damage(amount,0,&weapon,nullptr,false,&player,nullptr,&settled)==RESULT_NONE &&
            settled.before==15 && settled.after==15);
    });
    {
        auto* previous=TacticalMap;
        auto display=std::make_unique<Tactical>();
        TacticalMap=display.get();
        SmudgeTypeClass stamp("B1_STAMP");
        const auto before=probe->timing(148);
        const auto originalSmudge=tile.Smudge;
        const auto part=tile.SmudgeData;
        stamp.Place(tile.CellID);
        CHECK(tile.Smudge==stamp.Fetch_Heap_ID() && !tile.SmudgeData &&
            probe->timing(148)==before+1 && probe->timing(149)==unsigned(stamp.Fetch_Heap_ID())+1);
        stamp.Place(tile.CellID);
        CHECK(probe->timing(148)==before+2);
        tile.Smudge=originalSmudge;
        tile.SmudgeData=part;
        TacticalMap=previous;
        std::puts("X125 native Place first and repeated stamp OK");
    }
    {
        const auto mapped=tile.IsMapped, visible=tile.IsVisible;
        const auto counter=tile.ShroudCounter;
        const auto gaps=tile.GapsCoveringThisCell;
        const auto vision=player.IsVisionary;
        tile.IsMapped=true;
        tile.IsVisible=true;
        tile.ShroudCounter=0;
        tile.GapsCoveringThisCell=1;
        player.IsVisionary=true;
        CHECK(B::CoverDisk(10,10,1));
        CHECK(!tile.IsMapped && !tile.IsVisible && tile.ShroudCounter==1 &&
            !tile.GapsCoveringThisCell && !player.IsVisionary);
        tile.IsMapped=mapped;
        tile.IsVisible=visible;
        tile.ShroudCounter=counter;
        tile.GapsCoveringThisCell=gaps;
        player.IsVisionary=vision;
    }
    {
        SuperWeaponTypeClass root("B_ROOT"),child("B_CHILD");
        CHECK(root.HeapID==0 && child.HeapID==1);
        for (auto* sw : {&root,&child}) {
            sw->Type=SUPER_FORCE_SHIELD;
            sw->SW.Outage=sw==&root ? 12 : 17;
            sw->SW.Radar=0;
            sw->SW.Animation=sw->SW.Sound=sw->StartSound=sw->ActivationSound=-1;
        }
        HouseClass source(&country);
        auto& first=*source.SuperWeapon[root.HeapID];
        auto& second=*source.SuperWeapon[child.HeapID];
        first.IsPresent=second.IsPresent=false;
        {
            int x=5,y=6;
            CHECK(!B::PickSuper(second,x,y) && x==5 && y==6);
            CHECK(B::PickSuper(first,x,y)==1 && x==10 && y==10);
            x=7;
            CHECK(B::PickSuper(first,x,y)==-1 && x==7);
            CHECK(B::PickSuper(first,x,y)==-1 && probe->timing(69)==3);
            int queries=0;
            const auto seed=Scen->RandomNumber.Diagnostic_State_Hash();
            auto eligible=[](void* ctx,int cx,int cy) {
                ++*static_cast<int*>(ctx);
                return cx==10 && cy==10;
            };
            CHECK(B::PickSuper(second,x,y,&queries,eligible)==1 && x==10 && y==10 && queries==2);
            x=7;
            auto failed=[](void*,int,int)->bool { throw 1; };
            CHECK(!B::PickSuper(second,x,y,&queries,failed) && x==7 && y==10);
            CHECK(B::PickSuper(second,x,y,&queries,eligible)==1 && queries==4 &&
                probe->timing(69)==3 && Scen->RandomNumber.Diagnostic_State_Hash()==seed);
        }
    RunCase([&] {
#include "yrpp_b3_delivery_check.inc"
    });
        {
            const auto oldFrame=Frame;
            const auto minimum=rules.IQSuperWeapons;
            const auto iq=source.IQ;
            rules.IQSuperWeapons=7;
            source.IQ=6;
            CHECK(!B::SuperSchedule(source,false));
            ++Frame;
            source.IQ=7;
            CHECK(B::SuperSchedule(source,false));
            CHECK(!B::SuperSchedule(source,true));
            ++Frame;
            source.IQ=8;
            CHECK(!B::SuperSchedule(source,true));
            ++Frame;
            source.IQ=7;
            source.IsDefeated=true;
            CHECK(!B::SuperSchedule(source,false));
            source.IsDefeated=false;
            CHECK(B::SuperSchedule(source,true));
            source.IQ=iq;
            rules.IQSuperWeapons=minimum;
            Frame=oldFrame;
        }
        {
            const auto level=source.Control.TechLevel;
            source.Control.TechLevel=82;
            const auto key=B::HouseKey(&source);
            const auto* api=B::Operations();
            auto stale=key;
            ++stale.generation;
            YR_BPrerequisiteV1 p{sizeof(p)};
            CHECK(api->prerequisite(stale,YR_TECHNO_UNIT,0,&p)==YR_SIM_EXPIRED && !p.tech_level);
            CHECK(api->prerequisite(key,YR_TECHNO_BUILDING,-1,&p)==YR_SIM_BAD_ARGUMENT);
            --p.struct_size;
            CHECK(api->prerequisite(key,YR_TECHNO_UNIT,type.HeapID,&p)==YR_SIM_BAD_ARGUMENT);
            ++p.struct_size;
            UnitTypeClass required("B_REQUIRE");
            required.DontScore=true;
            Actor transient;
            transient.Class=&required;
            transient.House=&source;
            transient.IsInLimbo=true;
            source.IsRecalcNeeded=false;
            source.Tracking_Add(&transient);
            CHECK(source.IsRecalcNeeded && transient.CountedAsOwned);
            CHECK(api->prerequisite(key,YR_TECHNO_UNIT,required.HeapID,&p)==1 &&
                p.owned==1 && !p.active && p.tech_level==82);
            CHECK(B::Launch(first,0,0,false,YR_B_SW_ELIGIBLE,1)==1);
            source.IsRecalcNeeded=false;
            source.Tracking_Add(&transient);
            CHECK(!source.IsRecalcNeeded);
            source.Tracking_Remove(&transient);
            CHECK(source.IsRecalcNeeded && !transient.CountedAsOwned);
            CHECK(B::Launch(first,0,0,false,YR_B_SW_ELIGIBLE,1)==0);
            transient.House=&computer;
            computer.IsRecalcNeeded=false;
            computer.Tracking_Add(&transient);
            CHECK(computer.IsRecalcNeeded && api->prerequisite(B::HouseKey(&computer),
                YR_TECHNO_UNIT,required.HeapID,&p)==1 && p.owned==1);
            computer.Tracking_Remove(&transient);
            source.Control.TechLevel=level;
        }
        const auto local=Map.LocalRect;
        Map.LocalRect=Rect(0,0,12,12);
        const int oldLimit=site.BuildLimit;
        site.BuildLimit=1;
        auto planStream=Scen->RandomNumber;
        CHECK(B::SubmitSuper(first,-1,10,0,true)==YR_B_SW_TARGET);
        probe->read(&stats);
        CHECK(!stats.calls[YR_B_SW_PLAN]);
        B::SuperPlan(first,9,10,true,false);
        CHECK(Scen->RandomNumber.Diagnostic_State_Hash()==planStream.Diagnostic_State_Hash());
        CHECK(B::SubmitSuper(first,10,10,0,true)==1);
        for (int n=0;n<4;++n) planStream(0,INT_MAX-1);
        CHECK(Scen->RandomNumber.Diagnostic_State_Hash()==planStream.Diagnostic_State_Hash());
        probe->read(&stats);
        CHECK(stats.calls[YR_B_SW_PLAN_RESULT]==4 && !stats.calls[PROBE_CHAIN_ERROR]);
        CHECK(stats.calls[YR_B_DELIVERED]==2 && !stats.blocked);
        CHECK(GameExtensions::Counters::VirtualCount(source,site.HeapID)==1);
        YR_BPrerequisiteV1 hidden{sizeof(hidden)};
        CHECK(B::Operations()->prerequisite(B::HouseKey(&source),YR_TECHNO_BUILDING,site.HeapID,&hidden)==1 &&
            hidden.virtual_count==1 && hidden.building_requirement);
        CHECK(!GameExtensions::Counters::RevokeVirtual(source,site.HeapID,18,1));
        CHECK(GameExtensions::Counters::RevokeVirtual(source,site.HeapID,17,1)==1);
        site.BuildLimit=oldLimit;
        probe->read(&stats);
        CHECK(stats.calls[PROBE_PARENT]==1 && stats.calls[PROBE_CHILD]==2);
        CHECK(stats.calls[PROBE_CHAIN_ORDER]==8 && !stats.calls[PROBE_CHAIN_ERROR]);
        CHECK(int(source.PowerBlackoutTimer)==17 && !first.Firing && !second.Firing);
        CHECK(!first.ShotsFired && !second.ShotsFired && !first.IsPresent && !second.IsPresent);
        auto expectedStream=Scen->RandomNumber;
        B::Successors(first,9,11,true);
        CHECK(Scen->RandomNumber.Diagnostic_State_Hash()==expectedStream.Diagnostic_State_Hash());
        B::Successors(first,10,11,true);
        expectedStream(0,INT_MAX-1);
        expectedStream(0,INT_MAX-1);
        expectedStream(0,INT_MAX-1);
        CHECK(Scen->RandomNumber.Diagnostic_State_Hash()==expectedStream.Diagnostic_State_Hash());
        probe->read(&stats);
        CHECK(stats.calls[PROBE_ROLLS]==1 && stats.calls[PROBE_CHILD]==2);
        B::Successors(first,9,10,true);
        probe->read(&stats);
        CHECK(stats.calls[PROBE_PARENT]==2 && stats.calls[PROBE_CHILD]==2 && stats.calls[PROBE_CHAIN_ORDER]==8);
        first.IsPresent=first.IsReady=true;
        first.IsSuspended=false;
        probe->read(&stats);
        const auto notices=stats.calls[YR_B_NOTICE];
        const auto track=Theme.What_Is_Playing();
        CHECK(B::SubmitSuper(first,10,10,0,false)==1);
        probe->read(&stats);
        CHECK(stats.calls[YR_B_NOTICE]==notices+1 && Theme.What_Is_Playing()==track);
        CHECK(first.ShotsFired==1 && !first.IsReady && !second.ShotsFired);
        CHECK(second.IsPresent && second.IsReady && second.IsOneTime && !second.Control.Value());
        CHECK(stats.calls[YR_B_SW_PLAN_RESULT]==8 && !stats.calls[PROBE_CHAIN_ERROR]);
        CHECK(second.Lose() && !second.IsPresent);
        const auto planCalls=stats.calls[YR_B_SW_PLAN];
        CHECK(stats.calls[YR_B_LAUNCH]==1 && stats.calls[PROBE_BUDGET_SUCCESS]==2);
        CHECK(stats.calls[PROBE_BUDGET_USED]==62 && stats.calls[PROBE_BUDGET_BLOCKED]==3 &&
            !stats.calls[PROBE_CHAIN_ERROR]);
        CHECK(B::SubmitSuper(first,10,10,0,false)<0);
        probe->read(&stats);
        CHECK(stats.calls[YR_B_LAUNCH]==1 && stats.calls[PROBE_BUDGET_SUCCESS]==2);
        CHECK(stats.calls[YR_B_NOTICE]==notices+1);
        CHECK(stats.calls[YR_B_SW_PLAN]==planCalls && stats.calls[YR_B_SW_PLAN_RESULT]==8);
        const bool control=player.IsPlayerControl;
        player.IsPlayerControl=true;
        B::Outcome(player,true);
        B::Outcome(player,false);
        B::Outcome(source,false);
        ++ScenarioInit;
        B::Outcome(player,true);
        --ScenarioInit;
        probe->read(&stats);
        CHECK(stats.calls[YR_B_NOTICE]==notices+3);
        PlayerPtr=&source;
        B::SuperPlan(first,10,10,false,true);
        PlayerPtr=&player;
        probe->read(&stats);
        CHECK(stats.calls[YR_B_NOTICE]==notices+4 && !stats.calls[PROBE_CHAIN_ERROR]);
        CHECK(second.IsPresent && second.Lose());
        auto cue=B::Native(YR_B_NOTICE,0,&player);
        cue.data.notice.viewer=cue.owner;
        cue.data.notice.name="B_HOUSE";
        cue.data.notice.relation=YR_B_SELF;
        cue.kind=YR_B_WIN;
        const auto decision=B::Decide(cue);
        CHECK(decision.value==1 && decision.notice && decision.notice->duration==3);
        cue.kind=YR_B_LOSS;
        CHECK(!B::Decide(cue).value);
        cue.kind=YR_B_WIN;
        cue.data.notice.automatic=1;
        CHECK(!B::Decide(cue).value);
        cue.kind=YR_B_FRAME_NOTICE;
        cue.data.notice.threshold=20;
        cue.data.notice.fps=16;
        CHECK(B::Reduce(cue,0,INT_MAX)==3);
        cue.data.notice.fps=20;
        CHECK(!B::Reduce(cue,0,INT_MAX));
        CHECK(!B::SkipPresentation());
        B::MusicTick();
        B::ForgetMusic();
        CHECK(!Theme.TrackAvailable(THEME_NONE) && Theme.What_Is_Playing()==track);
        player.IsPlayerControl=control;
        first.IsPresent=first.IsReady=true;
        first.IsSuspended=false;
        first.Control=0;
        first.NextAuto=Frame;
        root.SW.Shots=-1;
        root.SW.Constraints=2|4;
        CHECK(!AresSW::AutoFire(first) && probe->timing(69)==3);
        root.SW.Constraints=0;
        root.SW.AIHouse=0;
        root.SW.AITarget=32;
        first.NextAuto=Frame;
        CHECK(!AresSW::AutoFire(first) && probe->timing(69)==4 && first.IsReady && first.ShotsFired==1);
        root.SW.AITarget=0;
        first.NextAuto=Frame;
        CHECK(AresSW::AutoFire(first) && probe->timing(69)==5 && !first.IsReady && first.ShotsFired==2);
        if (second.IsPresent) CHECK(second.Lose());
        std::puts("b123 automatic pick constraints and target validation OK");
        RunCase([&] {
            struct AirTarget final : UnitClass {
                bool aloft=true;
                bool In_Air() const override { return aloft; }
                ~AirTarget() override { IsInLimbo=true; IsDown=false; Class=nullptr; House=nullptr; }
            } one,two,three,four;
            auto& bin=AircraftTracker.TrackerVectors[0];
            CHECK(!bin.Count() && B::Operations()->air_sample(B::HouseKey(&source),0,-1,nullptr)==YR_SIM_DENIED);
            for (auto* t : {&one,&two,&three,&four}) {
                t->Class=&type;
                t->House=&computer;
                t->IsActive=t->IsDown=true;
                t->IsInLimbo=false;
                t->Strength=100;
                t->Position=Coord(tile.CellID,384);
                CHECK(bin.Add(t));
            }
            three.Position=four.Position=Coord(Cell(8,8),384);
            four.House=&source;
            int x=-1,y=-1;
            const auto seed=Scen->RandomNumber.Diagnostic_State_Hash();
            CHECK(B::PickSuper(first,x,y)==1 && x==10 && y==10);
            two.Cloak=CLOAKED;
            CHECK(B::PickSuper(first,x,y)==1 && x==8 && y==8);
            three.aloft=false;
            CHECK(B::PickSuper(first,x,y)==1 && x==10 && y==10);
            one.IsInLimbo=true;
            CHECK(B::PickSuper(first,x,y)<0 && Scen->RandomNumber.Diagnostic_State_Hash()==seed);
            bin.Clear();
            std::puts("b124 native air bin, density, ties and stale contacts OK");
        });
        Map.LocalRect=local;
    }
    BulletTypeClass projectile("B_PROJECTILE");
    projectile.Cluster=1;
    projectile.IsInvisible=false;
    projectile.IsAirburst=false;
    projectile.Splits=false;
    projectile.IsSentient=false;
    const bool active=GameActive;
    GameActive=true;
    RunCase([&] {
        const auto before=probe->timing(170);
        CHECK(GameExtensions::Modules::retirementActive && !GameExtensions::Modules::cargoWatchActive);
        int id;
        { Actor retiring; id=retiring.Fetch_ID(); }
        CHECK(probe->timing(170)==before+1 && probe->timing(171)==unsigned(id));
    });
    {
        InfantryTypeClass infantry("B_INF");
        RunCase([&] {
            UnitTypeClass vehicle("B_KEEP_UNIT");
            BuildingTypeClass structure("B_KEEP_SITE");
            AircraftTypeClass aircraft("B_KEEP_AIR");
            const B::KeepDefaults native{},custom{0,1,1,0,1},inverse{1,0,0,1,0};
            const B::KeepDefaults invalid{42,42,42,42,42};
            const auto* bound=GameExtensions::Phase3Rules::Scenario();
            CHECK(bound && bound->keep_units==1 && !(bound->present&YR_SCENARIO_KEEP_AIRCRAFT));
            const uint32_t keepBits=YR_SCENARIO_KEEP_BUILDINGS|YR_SCENARIO_KEEP_DEFENSES|
                YR_SCENARIO_KEEP_INFANTRY|YR_SCENARIO_KEEP_UNITS;
            CHECK((bound->present&keepBits)==keepBits && !bound->keep_buildings &&
                bound->keep_defenses==1 && bound->keep_infantry==1);
            const int owned=player.KeepAliveCount,sites=player.KeepAliveBuildings,other=computer.KeepAliveCount;
            player.KeepAliveCount=player.KeepAliveBuildings=0;
            TEventClass trigger;
            auto empty=[&](int id) {
                trigger.Event=TEventType(id);
                return AresTriggers::Event(trigger,id,&player,nullptr,&player,nullptr);
            };
            CHECK(empty(87) && empty(88));
            structure.BuildCat=0;
            AresTriggers::Track(player,structure,1);
            CHECK(empty(87) && empty(88));
            AresTriggers::Track(player,structure,-1);
            structure.BuildCat=5;
            AresTriggers::Track(player,structure,1);
            CHECK(!empty(87) && !empty(88));
            AresTriggers::Track(player,vehicle,1);
            AresTriggers::Track(player,structure,-1);
            CHECK(!empty(87) && empty(88) && player.KeepAliveCount==1);
            AresTriggers::Track(player,vehicle,-1);
            AresTriggers::Track(computer,vehicle,1);
            CHECK(empty(87) && computer.KeepAliveCount==other+1);
            AresTriggers::Track(computer,vehicle,-1);
            CHECK(computer.KeepAliveCount==other);
            AresTriggers::Track(player,infantry,1);
            AresTriggers::Track(player,aircraft,1);
            CHECK(player.KeepAliveCount==1);
            AresTriggers::Track(player,infantry,-1);
            AresTriggers::Track(player,aircraft,-1);
            CHECK(empty(87) && empty(88));
            player.KeepAliveCount=owned;
            player.KeepAliveBuildings=sites;
            CHECK(native.Applies(structure,true) && !native.Applies(vehicle,false));
            CHECK(invalid.Applies(vehicle,true) && !invalid.Applies(aircraft,false));
            structure.BuildCat=0;
            structure.IsBaseDefense=true;
            CHECK(!custom.Applies(structure,true) && inverse.Applies(structure,false));
            structure.BuildCat=5;
            structure.IsBaseDefense=false;
            CHECK(custom.Applies(structure,false) && !inverse.Applies(structure,true));
            CHECK(custom.Applies(infantry,false) && !inverse.Applies(infantry,true));
            CHECK(!custom.Applies(vehicle,true) && inverse.Applies(vehicle,false));
            CHECK(custom.Applies(aircraft,false) && !inverse.Applies(aircraft,true));
            aircraft.IsInsignificant=true;
            CHECK(!custom.Applies(aircraft,false));
            aircraft.KeepAlive=1;
            CHECK(inverse.Applies(aircraft,false));
            structure.DontScore=true;
            CHECK(!custom.Applies(structure,false));
            structure.KeepAlive=1;
            CHECK(custom.Applies(structure,false));
            vehicle.KeepAlive=0;
            CHECK(!inverse.Applies(vehicle,true));
            std::puts("b140 keep defaults, explicit values and excluded types OK");
        });
        infantry.MaxStrength=100;
        infantry.MZone=MZoneType(3);
        infantry.EnterWaterSound=infantry.LeaveWaterSound=-1;
        infantry.DoControls[0x28].Count=infantry.DoControls[0x29].Count=5;
        infantry.DoControls[4].Count=infantry.DoControls[3].Count=5;
        infantry.DoControls[0x16].Count=infantry.DoControls[0x11].Count=3;
        Trooper unit;
        unit.Class=&infantry;
        unit.House=&player;
        unit.IsActive=true;
        unit.Strength=100;
        unit.IsInLimbo=false;
        unit.Position=Coord(tile.CellID,31);
        const auto oldLand=tile.Land;
        tile.Land=LAND_WATER;
        CHECK(unit.Do_Action(DoType(0x28),true) && unit.Doing==0x16);
        CHECK(unit.Do_Action(DoType(4),true) && unit.Doing==4);
        tile.Land=LAND_BEACH;
        CHECK(unit.Do_Action(DoType(0x29),true) && unit.Doing==0x16);
        unit.IsOnBridge=true;
        CHECK(unit.Do_Action(DoType(0x28),true) && unit.Doing==0x28);
        unit.IsOnBridge=false;
        infantry.DoControls[0x16].Count=0;
        CHECK(unit.Do_Action(DoType(0x29),true) && unit.Doing==0x29);
        CHECK(unit.Do_Action(DoType(3),true) && unit.Doing==0x11);
        infantry.DoControls[0].Count=5;
        infantry.DoControls[0x10].Count=3;
        CHECK(unit.Do_Action(DoType(0),true) && unit.Doing==0);
        tile.Land=LAND_CLEAR;
        const auto savedSpeed=Options.GameSpeed;
        Options.GameSpeed=3;
        for (int slot : {1,2,3,4,9,10}) infantry.DoControls[slot].Count=7;
        CHECK(unit.Do_Action(DoType(3),true) && unit.Animation.Fetch_Rate()==14 && unit.Animation.Timer==14);
        unit.Animation.Timer=8;
        CHECK(!unit.Do_Action(DoType(3),true) && unit.Animation.Timer==8);
        CHECK(unit.Do_Action(DoType(4),true) && !unit.Animation.Fetch_Rate() && unit.Animation.Timer==0);
        CHECK(unit.Do_Action(DoType(9),true) && unit.Animation.Fetch_Rate()==4);
        CHECK(unit.Do_Action(DoType(10),true) && unit.Animation.Fetch_Rate()==6);
        Options.GameSpeed=0;
        CHECK(unit.Do_Action(DoType(9),true) && unit.Animation.Fetch_Rate()==7);
        CHECK(unit.Do_Action(DoType(2),true) && unit.Animation.Fetch_Rate()==6);
        CHECK(unit.Do_Action(DoType(1),true) && unit.Animation.Fetch_Rate()==0);
        Options.GameSpeed=savedSpeed;
        tile.Land=oldLand;
        {
            InfantryTypeClass alien("B_ALIEN");
            alien.NotHuman=true;
            GameExtensions::ConfigureRuleType(shieldConfig,alien);
            auto rng=Scen->RandomNumber;
            CHECK(M::LossFor(&infantry,nullptr).DeathSequence()==1);
            CHECK(M::LossFor(&alien,nullptr).DeathSequence()==rng(1,5));
            CHECK(Scen->RandomNumber.Diagnostic_State_Hash()==rng.Diagnostic_State_Hash());
        }
        {
            UnitTypeClass truck("B_RESERVE");
            BuildingTypeClass refinery("B_DOCK");
            struct Depot final : BuildingClass {
                int calls{};
                bool reject=true;
                RadioMessageType Receive_Message(RadioClass* from,RadioMessageType msg,RadioMessageParam& arg) override {
                    if (msg==RADIO_HELLO) {
                        ++calls;
                        if (reject) return RADIO_NEGATIVE;
                    }
                    return RadioClass::Receive_Message(from,msg,arg);
                }
                ~Depot() override { IsInLimbo=true; Class=nullptr; House=nullptr; }
            } depot;
            Actor miner;
            truck.Harvester=true;
            refinery.IsRefinery=true;
            miner.Class=&truck;
            depot.Class=&refinery;
            miner.House=depot.House=&player;
            miner.IsActive=depot.IsActive=true;
            miner.IsInLimbo=depot.IsInLimbo=false;
            miner.Strength=depot.Strength=50;
            miner.SetLinkCount(1);
            depot.SetLinkCount(1);
            miner.CurrentMission=MISSION_HARVEST;
            miner.MissionQueue=MISSION_NONE;
            miner.Status=2;
            const auto balance=player.Credits;
            CHECK(!M::ReserveDock(miner,depot) && !depot.calls);
            GameExtensions::ConfigureRuleType(shieldConfig,truck);
            CHECK(M::ReserveDockEnabled(truck));
            CHECK(!M::ReserveDock(miner,depot) && depot.calls==1 && !miner.HasAnyLink());
            depot.reject=false;
            CHECK(M::ReserveDock(miner,depot)==1 && miner.ContainsLink(&depot) && depot.ContainsLink(&miner));
            CHECK(M::ReserveDock(miner,depot)==1 && depot.calls==2);
            miner.Transmit_Message(RADIO_OVER_OUT,&depot);
            CHECK(!depot.HasAnyLink() && !miner.HasAnyLink() && balance==player.Credits && miner.Status==2);
        }
        infantry.IsGattling=true;
        infantry.WeaponStages=1;
        infantry.WeaponStage[0]=32;
        infantry.RateUp=4;
        infantry.RateDown=2;
        infantry.Weapons[0].Weapon=&airGun;
        unit.GattlingValue=0;
        unit.CurrentGattlingStage=0;
        unit.TarCom=&actor;
        unit.IsFiring=false;
        unit.Firing_AI();
        CHECK(unit.GattlingValue==4 && unit.calls==1);
        B::InfantryRate(unit,0,FIRE_FACING);
        CHECK(unit.GattlingValue==4);
        unit.WeaponLock=3;
        unit.Firing_AI();
        CHECK(unit.GattlingValue==2 && unit.calls==2);
        unit.WeaponLock=0;
        unit.IsInLimbo=true;
        B::InfantryRate(unit,0,FIRE_OK);
        CHECK(unit.GattlingValue==2);
        unit.IsInLimbo=false;
        unit.TarCom=nullptr;
        unit.Firing_AI();
        CHECK(!unit.GattlingValue && !unit.IsFiring && unit.calls==2);
        infantry.Weapons[0].Weapon=nullptr;
        unit.TarCom=&actor;
        unit.IsFiring=true;
        unit.GattlingValue=6;
        unit.Firing_AI();
        CHECK(!unit.IsFiring && unit.GattlingValue==4 && unit.calls==2);
        unit.TarCom=nullptr;
        infantry.IsGattling=false;
        const int priorSound=rules.SlavesFreeSound;
        rules.SlavesFreeSound=-1;
        CHECK(B::Voice(YR_B_FREE_VOICE,&unit,nullptr,-1));
        probe->read(&stats);
        const auto voices=stats.calls[YR_B_VOICE];
        SlaveManagerClass manager;
        manager.Owner=&actor;
        manager.RegenRate=6;
        auto* node=new SlaveManagerClass::SlaveControl;
        node->Slave=&unit;
        node->State=1;
        manager.SlaveNodes.Add(node);
        unit.SlaveOwner=&actor;
        manager.Killed(nullptr,&computer);
        CHECK(!manager.Owner && !node->Slave && node->State==6 && !unit.SlaveOwner &&
            unit.House==&computer && unit.calls==4);
        manager.Killed(nullptr,&computer);
        probe->read(&stats);
        CHECK(stats.calls[YR_B_VOICE]==voices+1);
        node->Slave=&unit;
        manager.Owner=&actor;
        unit.retire=true;
        manager.Killed(&actor,nullptr);
        probe->read(&stats);
        CHECK(stats.calls[YR_B_VOICE]==voices+1 && unit.calls==4 && !node->Slave);
        rules.SlavesFreeSound=priorSound;
    }
    ++ScenarioInit;
    {
        UnitTypeClass exact("B_ALIAS1"),alternate("B_ALIAS2");
        TeamTypeClass roster("B_ROSTER");
        TaskForceClass force("B_FORCE");
        force.ClassCount=2;
        force.Members[0].Class=&exact;
        force.Members[1].Class=&alternate;
        force.Members[0].Quantity=force.Members[1].Quantity=1;
        roster.TaskForce=&force;
        roster.IsReinforcable=true;
        Actor one,two;
        one.Class=two.Class=&type;
        one.House=two.House=&computer;
        one.IsActive=two.IsActive=true;
        one.IsInLimbo=two.IsInLimbo=false;
        one.Strength=two.Strength=100;
        one.IsTeamRecruitable=two.IsTeamRecruitable=true;
        one.IsAutocreateRecruitable=two.IsAutocreateRecruitable=true;
        {
            TeamClass team(nullptr,&computer);
            team.Class=&roster;
            ++roster.Number;
            team.Zone=&one;
            int slot=-1;
            const bool human=computer.IsHuman;
            computer.IsHuman=true;
            CHECK(!team.Can_Add(&one,slot,false));
            computer.IsHuman=false;
            CHECK(team.AddMember(&one,false) && one.RecruitRow==0);
            CHECK(team.AddMember(&two,false) && two.RecruitRow==1);
            CHECK(team.Quantity[0]==1 && team.Quantity[1]==1);
            two.Class=&exact;
            CHECK(team.Remove(&two) && two.RecruitRow==-1);
            CHECK(team.Quantity[0]==1 && !team.Quantity[1]);
            TEAM_MEMBER_LIST missing;
            team.Team_Members(missing);
            CHECK(missing.Count()==1 && missing[0]==&alternate);
            CHECK(team.Remove(&one) && !team.Quantity[0]);
            CHECK(team.AddMember(&two,true) && two.RecruitRow==-1);
            CHECK(team.Remove(&two) && !team.Quantity[0] && !team.Quantity[1]);
            computer.IsHuman=human;
        }
        roster.TaskForce=nullptr;
    }
    {
        SeatSite wall;
        CCINIClass map;
        CHECK(map.Put_String("Structures","0","<Player @ A>,B_SEAT,256,10,10,0,None"));
        const auto format=NewINIFormat;
        NewINIFormat=4;
        Session.Type=GAME_SKIRMISH;
        const auto count=Buildings.Count();
        scenario.HouseIndices[0]=player.Fetch_Heap_ID();
        BuildingClass::Read_INI(map);
        CHECK(wall.seen==&player && Buildings.Count()==count);
        wall.seen=nullptr;
        PlayerPtr=&computer;
        BuildingClass::Read_INI(map);
        CHECK(wall.seen==&player && Buildings.Count()==count);
        PlayerPtr=&player;
        wall.seen=nullptr;
        scenario.HouseIndices[0]=-1;
        BuildingClass::Read_INI(map);
        CHECK(!wall.seen && Buildings.Count()==count);
        scenario.HouseIndices[0]=oldSeat;
        Session.Type=GAME_NORMAL;
        NewINIFormat=format;
    }
    {
        Shot shot;
        shot.Construct(&projectile,&tile,&actor,0,&wh,20,false);
        shot.IsActive=true;
        CHECK(shot.Unlimbo(Coord(tile.CellID,128),TVelocity3D<double>(20.,0.,0.)));
        CHECK(shot.Firing_Owner()==&player);
        const auto randomBeforePitch=Scen->RandomNumber.Diagnostic_State_Hash();
        const bool arcing=projectile.IsArcing;
        projectile.IsArcing=true;
        double vx=1.,vy=2.,vz=3.;
        CHECK(!B::Pitch(shot,{1,2,3},{4,6,8},vx,vy,vz,true) && vx==1. && vy==2. && vz==3.);
        CHECK(B::Pitch(shot,{1,2,3},{4,6,8},vx,vy,vz,false) && vx==3. && vy==4. && vz==0.5);
        CHECK(Scen->RandomNumber.Diagnostic_State_Hash()==randomBeforePitch);
        projectile.IsArcing=arcing;
        CHECK(B::Operations()->asset(N::Scenario().generation,YR_TYPE_BULLET,"b_projectile",-1)>=0);
        CHECK(B::Operations()->asset(N::Scenario().generation+1,YR_TYPE_BULLET,"B_PROJECTILE",-1)<0);
        {
            const int slot=BulletTypes.Count();
            const auto generation=N::Scenario().generation;
            const auto lookup=B::Operations()->asset;
            CHECK(lookup(generation,YR_TYPE_BULLET,"<none>",-1)==-1);
            CHECK(B::PrepareDefaultProjectile()==slot && B::PrepareDefaultProjectile()==slot &&
                BulletTypes.Count()==slot+1 && lookup(generation,YR_TYPE_BULLET,"<NONE>",-1)==slot);
            auto* added=BulletTypes[slot];
            CHECK(added && added->Cluster==1 && !added->Splits && !added->IsAirburst && !added->ShrapnelWeapon &&
                lookup(generation,YR_TYPE_BULLET,nullptr,added->Fetch_ID())==slot &&
                lookup(generation+1,YR_TYPE_BULLET,"<none>",-1)==-1);
            delete added;
            CHECK(BulletTypes.Count()==slot && lookup(generation,YR_TYPE_BULLET,"<none>",-1)==-1);
            std::puts("PASS default projectile ordinal reuse, generation and removal");
        }
        ++Frame;
        attacker.House=&computer;
        // A dumping unit accepts an order but cannot commence it yet.
        attacker.IsDumping=true;
        attacker.CurrentMission=MISSION_NONE;
        attacker.MissionQueue=MISSION_NONE;
        attacker.Position=Coord(tile.CellID,128);
        actor.Position=Coord(tile.CellID,128);
        {
            const auto mission=actor.CurrentMission;
            const auto oldCloak=actor.Cloak;
            const auto oldHover=actor.IsMouseHovering;
            const auto random=Scen->RandomNumber.Diagnostic_State_Hash();
            probe->read(&stats);
            const auto before=stats;
            actor.CurrentMission=MISSION_MOVE;
            actor.IsMouseHovering=true;
            actor.Cloak=CLOAKED;
            B::Motion(actor);
            actor.CurrentMission=MISSION_GUARD;
            actor.IsMouseHovering=false;
            actor.Cloak=UNCLOAKED;
            B::Motion(actor);
            B::Motion(actor,true);
            probe->read(&stats);
            CHECK(stats.calls[PROBE_MOTION]==before.calls[PROBE_MOTION]+1);
            CHECK(stats.calls[PROBE_MOTION_STOP]==before.calls[PROBE_MOTION_STOP]+1);
            CHECK(stats.calls[PROBE_MOTION_GUARD]==before.calls[PROBE_MOTION_GUARD]+2);
            CHECK(stats.calls[PROBE_MOTION_CLEAR]==before.calls[PROBE_MOTION_CLEAR]+1);
            CHECK(Scen->RandomNumber.Diagnostic_State_Hash()==random);
            actor.CurrentMission=mission;
            actor.IsMouseHovering=oldHover;
            actor.Cloak=oldCloak;
            const YR_BStampV1 stamp{};
            CHECK(B::Operations()->stamp_owner(B::HouseKey(&player),&stamp,1)==0);
        }
        YR_BTacticsV1 initial{sizeof(initial)};
        auto probeAI=B::Ref(&attacker);
        CHECK(B::Operations()->tactics(&probeAI,&victim,0,-1,&initial));
        const auto wi=B::Operations()->asset(N::Scenario().generation,YR_TYPE_WARHEAD,"B_WARHEAD",-1);
        YR_BTargetFactsV1 info{sizeof(info)};
        type.AirRangeBonus=177;
        CHECK(wi>=0 && B::Operations()->target_facts(B::HouseKey(&computer),&probeAI,&victim,-1,wi,&info));
        YR_BTargetDetailsV1 extended{{sizeof(extended)}};
        CHECK(info.struct_size==sizeof(info) &&
            B::Operations()->target_facts(B::HouseKey(&computer),&probeAI,&victim,-1,wi,&extended.base) &&
            extended.base.struct_size==sizeof(extended) &&
            extended.verses_nonzero==(wh.Versus(type.Armor)!=0.0) &&
            extended.protection==(actor.IsIronCurtained() ? (actor.ForceShielded ? YR_B_FORCE : YR_B_IRON) : 0));
        CHECK(info.air_bonus==177 && info.width==0 && info.owner.id==player.Fetch_ID() &&
            info.origin.x==actor.Position.X && info.origin.y==actor.Position.Y);
        CHECK(!B::Operations()->target_facts(B::HouseKey(&computer),nullptr,&victim,-1,-1,&info));
        --info.struct_size;
        CHECK(!B::Operations()->target_facts(B::HouseKey(&computer),nullptr,&victim,-1,wi,&info));
        std::puts("AI snapshot and target facts OK");
        { N::Engine::SimulationBatch batch; M::Tick(); }
        probe->read(&stats);
        CHECK(stats.calls[PROBE_SNAPSHOT]==1 && stats.calls[PROBE_DIRECT_DENIED]==1);
        CHECK(stats.calls[PROBE_DIRECT]==1);
        CHECK(attacker.MissionQueue==MISSION_GUARD);
        attacker.IsDumping=false;
        CHECK(attacker.Commence() && attacker.CurrentMission==MISSION_GUARD);
        {
            TeamClass team(nullptr,&computer);
            ScriptTypeClass route("B_TEAM");
            route.MissionCount=1;
            route.MissionList[0].Mission=static_cast<decltype(route.MissionList[0].Mission)>(0);
            route.MissionList[0].Data.Value=4;
            ScriptClass script(&route);
            team.Member=&attacker;
            team.IsReforming=true;
            team.Script=&script;
            team.IsNextMission=false;
            attacker.Team=&team;
            script.Switch_Type(&route,0);
            CellClass* patrol=nullptr;
            CHECK(!B::Patrol(&team,702,true,patrol) && !patrol);
            CHECK(!B::Patrol(&team,-3,true,patrol) && !patrol);
            CHECK(B::Patrol(&team,INT_MIN,true,patrol)==1 && patrol==&tile);
            attacker.Assign_Target(&actor);
            CHECK(attacker.TarCom==&actor);
            CHECK(B::Patrol(&team,-2,false,patrol)==2 && !attacker.TarCom);
            const auto old=script.Fetch_ID();
            const auto lead=B::Ref(&attacker);
            YR_BResponderV1 rsp{{{sizeof(rsp)}}};
            CHECK(B::Operations()->tactics(&lead,&victim,0,-1,&rsp.detail.base));
            CHECK(rsp.detail.base.struct_size==sizeof(rsp));
            CHECK(rsp.detail.script_type>=0 && rsp.action==0 && rsp.argument==4);
            CHECK((rsp.team_flags&YR_B_TEAM_REFORM) && rsp.first_member.id==lead.id && !rsp.next_member.registration);
            team.IsReforming=false;
            CHECK(team.Fetch_ID()>0 && old>0);
            ++Frame;
            { N::Engine::SimulationBatch batch; M::Tick(); }
            probe->read(&stats);
            CHECK(stats.calls[PROBE_FOCUS]==1 && team.Target==&actor && team.MissionTarget==&actor);
            script.Switch_Type(&route,0);
            CHECK(script.Fetch_ID()>0 && script.Fetch_ID()!=old);
            ++Frame;
            { N::Engine::SimulationBatch batch; M::Tick(); }
            probe->read(&stats);
            CHECK(stats.calls[PROBE_SWITCH]==1);
            CHECK(stats.calls[PROBE_RESTORE]==1 && !team.Target && !team.MissionTarget);
            attacker.Team=nullptr;
            team.Member=nullptr;
            team.Script=nullptr;
        }
        attacker.House=&player;
        CHECK(!shot.Firing_Owner() && shot.FiringOwnerSlot==-2 && shot.Firing_Unit()==&actor);
        shot.LoseTarget();
        shot.AI();
        CHECK(shot.retired==1);
        Map.Remove(&shot);
    }
    probe->read(&stats);
    CHECK(stats.calls[YR_B_CREATE]==1 && stats.calls[YR_B_LOST]==1 && stats.calls[YR_B_FLIGHT]==1);
    CHECK(stats.calls[YR_B_RETIRE]==1 && !stats.calls[YR_B_DETONATE]);
    CHECK(stats.calls[YR_B_INITIAL]==1);
    std::puts("projectile creation, target loss, flight and removal OK");
    const auto prior=B::Ref(&actor);
    RunCase([&] {
        namespace Shield=GameExtensions::Shield;
        UnitTypeClass oldGuard("B_SOURCE_REPLACE"),newGuard("B_SOURCE_GUARD"),body("B_GUARD_BODY");
        GameExtensions::ConfigureRuleType(shieldConfig,oldGuard);
        GameExtensions::ConfigureRuleType(shieldConfig,newGuard);
        Actor guarded;
        guarded.Class=&body;
        guarded.House=&player;
        guarded.IsActive=true;
        guarded.IsInLimbo=false;
        guarded.Strength=100;
        const auto key=B::Ref(&guarded);
        CHECK(key.registration);
        Shield::Sample preview{};
        TechnoClass* mountSource=nullptr;
        const auto nativeProfile=guarded.ShieldProfile;
        probe->mount(&key,"B_MISSING");
        CHECK(!Shield::Read(guarded,preview) && guarded.ShieldProfile==nativeProfile);
        probe->mount(&key,"b_replaced");
        CHECK(Shield::Read(guarded,preview) && preview.points==40 && guarded.ShieldProfile==nativeProfile);
        // The read-only view exposes the initial HP. Each fresh binding
        // then receives the original AI's immediate first heal (1 or 4).
        Shield::Tick(guarded);
        CHECK(guarded.ShieldData.HP==41);
        probe->mount(&key,"B_SAVED_GUARD");
        int armor=-1;
        CHECK(Shield::TargetArmor(guarded,wh,armor) && guarded.ShieldData.HP==41);
        Shield::Tick(guarded);
        CHECK(guarded.ShieldData.HP==124);
        int hit=17;
        CHECK(Shield::PrepareReceipt(guarded) && Shield::Receive(guarded,mountSource,wh,hit,0,guarded.House) && !hit && guarded.ShieldData.HP==128);
        // The registered B peer explicitly changes 17 to -4 in YR_B_ARMOR.
        // Use its pass-through input too, to check real damage and restoration.
        hit=15;
        CHECK(Shield::PrepareReceipt(guarded) && Shield::Receive(guarded,mountSource,wh,hit,0,guarded.House) &&
            !hit && guarded.ShieldData.HP==113);
        const int due=guarded.ShieldDeadline();
        CHECK(due>Frame);
        Shield::Tick(guarded);
        CHECK(guarded.ShieldData.HP==113 && guarded.ShieldDeadline()==due);
        std::vector<uint8_t> bytes;
        CHECK(M::Capture(bytes) && M::Preflight(bytes,true));
        auto invalid=bytes;
        constexpr char name[]="B_SAVED_GUARD";
        auto marker=std::search(invalid.begin(),invalid.end(),name,name+sizeof(name));
        CHECK(marker!=invalid.end());
        *marker='X';
        CHECK(!M::Preflight(invalid,true) && guarded.ShieldData.HP==113);
        auto truncated=bytes;
        truncated.pop_back();
        CHECK(!M::Preflight(truncated,true));
        N::Engine::Transition restore(N::Phase::Loading);
        CHECK(restore.Begin(GAME_NORMAL));
        CHECK(!B::Enabled(YR_B_TERRAIN_CYCLE) && !B::Enabled(YR_B_ORE_RAMP));
        CHECK(M::Restore(bytes,true));
        restore.Commit();
        CHECK(!B::FlightTarget(prior));
        // The native carrier key may have changed. Only the module's
        // validated stable name and rebound actor can request continuity.
        guarded.ShieldProfile=0;
        CHECK(!B::FlightTarget(key));
        CHECK(Shield::Read(guarded,preview) && preview.points==113 && !guarded.ShieldProfile);
        Shield::Tick(guarded);
        CHECK(guarded.ShieldProfile && guarded.ShieldDeadline()==due && guarded.ShieldData.HP==113);
        auto rebound=B::Ref(&guarded);
        probe->mount(&rebound,nullptr);
        CHECK(!Shield::Read(guarded,preview) && !Shield::TargetArmor(guarded,wh,armor));
        Shield::Tick(guarded);
        CHECK(!guarded.ShieldData.HP && !guarded.ShieldDeadline());
        probe->mount(&rebound,"B_REPLACED");
        Shield::Tick(guarded);
        CHECK(guarded.ShieldData.HP==41);
        probe->mount(nullptr,nullptr);
        Shield::Tick(guarded);
        CHECK(!Shield::Read(guarded,preview) && !guarded.ShieldData.HP && !guarded.ShieldDeadline());
        std::puts("b134 shield attachment, replacement, read-only preview, durable rebind and detach OK");
    });
    YR_BTacticsV1 order{sizeof(order)};
    CHECK(!B::Operations()->tactics(&prior,nullptr,0,-1,&order));
    const auto fresh=B::Ref(&actor);
    CHECK(!B::Operations()->tactics(&fresh,nullptr,YR_B_PROBE_ZONE,-1,&order));
    CHECK(!B::Operations()->tactics(&fresh,&fresh,YR_B_PROBE_RANGE,-1,&order));
    --order.struct_size;
    CHECK(!B::Operations()->tactics(&fresh,nullptr,0,-1,&order));
    {
        Shot shot;
        shot.Construct(&projectile,&tile,&actor,0,&wh,20,false);
        shot.IsActive=true;
        CHECK(shot.Unlimbo(Coord(tile.CellID,128),TVelocity3D<double>(20.,0.,0.)));
        const auto links=probe->timing(172);
        shot.DamageMultiplier=384;
        shot.AI();
        CHECK(shot.retired==1);
        CHECK(probe->timing(172)==links+1 && probe->timing(173)==384);
        Map.Remove(&shot);
    }
    probe->read(&stats);
    CHECK(stats.calls[YR_B_RETIRE]==2 && stats.calls[YR_B_DETONATE]==1);
    CHECK(stats.restores==1 && stats.clears==1);
    CHECK(stats.calls[YR_B_ORDNANCE]==1 && stats.calls[YR_B_RECEIPT]==2);
    CHECK(stats.calls[PROBE_REJECTED]==2 && stats.calls[PROBE_SURFACE]==1);
    {
        Shot shot;
        shot.Construct(&projectile,&tile,&actor,0,&wh,20,false);
        shot.IsActive=true;
        CHECK(shot.Unlimbo(Coord(tile.CellID,32),TVelocity3D<double>(20.,0.,0.)));
        shot.AI();
        CHECK(shot.retired==1);
        Map.Remove(&shot);
    }
    probe->read(&stats);
    CHECK(stats.calls[YR_B_COLLISION]==1 && stats.calls[YR_B_DETONATE]==1 && stats.calls[YR_B_RETIRE]==3);
    {
        YR_BCandidateV1 candidate{sizeof(candidate)};
        YR_BViewStateV1 view{sizeof(view)};
        CHECK(!B::Operations()->candidate(0,0,&candidate));
        CHECK(!B::Operations()->view_state(-1,0,0,&view));
        int partLayer=0,partFrame=2;
        CHECK(B::Picture(YR_B_SHP,&actor,1,1000).dx==0);
        {
            B::ShapePart turret(1);
            CHECK(B::Picture(YR_B_SHP,&actor,1,1000).dx==-8);
            {
                B::ShapePart shadow(2);
                CHECK(B::Picture(YR_B_SHP,&actor,1,1000).scale==1500);
            }
            CHECK(B::Picture(YR_B_SHP,&actor,1,1000).dx==-8);
        }
        CHECK(B::Picture(YR_B_SHP,&actor,1,1000).dx==0);
        const int cruise=rules.JumpjetCruiseHeight;
        rules.JumpjetCruiseHeight=461;
        const auto shadowView=B::Picture(YR_B_SHADOW,&actor,1,1000);
        CHECK(shadowView.scale==675 && shadowView.frame==1 &&
            shadowView.dx==actor.Get_Height_AGL());
        actor.IsInLimbo=true;
        CHECK(B::Picture(YR_B_SHADOW,&actor,1,1000).scale==1000);
        actor.IsInLimbo=false;
        rules.JumpjetCruiseHeight=cruise;
        int partScale=0;
        CHECK(B::PartShadow(&actor,1,2,3,partLayer,partFrame,&partScale) &&
            partLayer==1 && partFrame==2 && partScale==1500);
        Matrix3D mount;
        mount.Make_Identity();
        CHECK(B::Pivot(mount,actor,31,1.f,1)==1.5f);
        const auto pivot=mount.Get_Translation();
        CHECK(pivot.X==18 && pivot.Y==-9 && pivot.Z==12);
        mount.Make_Identity();
        CHECK(B::Pivot(mount,actor,32,1.f,2)==1.f && mount.Get_Translation().X==32);
        mount.Make_Identity();
        CHECK(B::Pivot(mount,actor,31,.125f,4)==1.5f && mount.Get_Translation().Y==-1.125f);
        mount.Make_Identity();
        CHECK(B::Pivot(mount,actor,27,.125f,5)==1.f && mount.Get_Translation().X==3);
        CHECK(!B::PartShadow(&actor,2,2,3,partLayer,partFrame));
        int layers[2]{},frames[2]{};
        CHECK(B::ShadowLayers(&actor,0,3,3,layers,frames,2)==2);
        CHECK(layers[0]==1 && layers[1]==2 && frames[1]==-1);
        CHECK(!B::ShadowLayers(&actor,0,3,2,layers,frames,2));
        CHECK(!B::ShadowLayers(&actor,0,3,3,layers,frames,1));
        B::ShadowSelection shadows;
        CHECK(shadows.Read(&actor,0,17,3)==17 && shadows.layers[0]==16 && shadows.layers[16]==0 && shadows.frames[15]==1);
        CHECK(!shadows.Read(&actor,0,17,4));
        CHECK(!shadows.Read(&actor,0,17,5));
        CHECK(shadows.Read(&actor,0,3,3)==2 && shadows.layers==shadows.local);
        Shot shot;
        shot.Construct(&projectile,&tile,&actor,0,&wh,20,false);
        shot.IsActive=true;
        CHECK(shot.Unlimbo(Coord(tile.CellID,32),TVelocity3D<double>(20.,0.,0.)));
        projectile.IsInvisible=true;
        CHECK(B::Instant(shot) && shot.retired==1);
        projectile.IsInvisible=false;
        Map.Remove(&shot);
    }
    CHECK(B::Scene(YR_B_FOG,0,slot,-1,{10,10,0},{},2,0,2)==1);
    CHECK(B::Scene(YR_B_DRAW,YR_B_PROJECTILE,1,projectile.ID,{},{},0,0,3)==0);
    CHECK(B::Scene(YR_B_DRAW,YR_B_PROJECTILE,1,projectile.ID,{},{},0,0,4)==4);
    auto layout=B::Decide(B::Event(YR_B_BRIEFING,1));
    CHECK(layout.value==1 && layout.dx==41 && layout.dy==-10);
    auto key=B::Event(YR_B_KEY);
    key.data.input.key=81;
    CHECK(B::Decide(key).value==1);
    key.data.input.key=82;
    CHECK(B::Decide(key).value==0);
    std::puts("collision, dispatcher bounds, presentation routing OK");
    {
        // The headless runner skips Startup. Register only the actual
        // in-process projectile factory used by Create_Bullet.
        CHECK(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
        DWORD cookie{};
        CHECK(SUCCEEDED(CoRegisterClassObject(CLSID_BulletClass,new TClassFactory<BulletClass>,
            CLSCTX_INPROC_SERVER,REGCLS_MULTIPLEUSE,&cookie)));
        {
            const int before=Bullets.Count();
            const auto oldTarget=actor.TarCom;
            const bool electric=wh.ElectricAssault;
            const float spread=wh.SpreadFactor;
            const int priorAmmo=attacker.Ammo;
            const auto down=attacker.IsDown;
            auto* priorHouse=attacker.House;
            attacker.House=&computer;
            attacker.Ammo=1;
            wh.SpreadFactor=0;
            type.MaxAmmo=6;
            actor.Ammo=3;
            wh.ElectricAssault=true;
            actor.TarCom=&attacker;
            CHECK(B::Damage(YR_B_DAMAGE,&attacker,&actor,&player,5,wh.ID,0)==6);
            probe->read(&stats);
            const auto prior=stats;
            ++Frame;
            { N::Engine::SimulationBatch batch; M::Tick(); }
            actor.TarCom=oldTarget;
            wh.ElectricAssault=electric;
            CHECK(attacker.Ammo==3);
            const int limit=wh.MaxAffect;
            const bool zero=wh.AllowZeroDamage;
            const auto timer=attacker.ReloadTimer.Value();
            const auto cell=attacker.Target_Coord();
            CHECK(cell.As_Cell()==tile.CellID && !tile.OccupierPtr && !tile.BridgeOccupierPtr && !attacker.Next);
            // Same native identity in two hit records, as with a footprint.
            attacker.IsDown=true;
            tile.OccupierPtr=tile.BridgeOccupierPtr=&attacker;
            wh.SpreadFactor=0.001f;
            wh.MaxAffect=-1;
            wh.AllowZeroDamage=false;
            const int hp=attacker.Strength;
            {
                {
                    WarheadTypeClass tiny("B_TINY");
                    const int armor=attacker.Techno_Type_Class()->Armor;
                    CHECK(unsigned(armor)<ARMOR_COUNT);
                    if (unsigned(armor)<ARMOR_COUNT) {
                        tiny.Modifier[armor]=0.;
                        B::TargetTiming(YR_B_AT_RECEIVE,attacker,&actor,&player,tiny,0,0,{});
                        tiny.Modifier[armor]=0.000001;
                        B::TargetTiming(YR_B_AT_RECEIVE,attacker,&actor,&player,tiny,0,0,{});
                        CHECK(probe->timing(163)==1 && probe->timing(164)==1);
                    }
                }
                WarheadTypeClass policy("B_POLICY");
                policy.SpreadFactor=wh.SpreadFactor;
                policy.MaxAffect=-1;
                const auto mission=attacker.CurrentMission;
                attacker.CurrentMission=MISSION_HARMLESS;
                CHECK(Explosion_Damage(cell,0,&actor,&policy,false,&player)==1 && attacker.Ammo==3);
                int value=7;
                CHECK(attacker.TechnoClass::Take_Damage(value,0,&policy,&actor,false,false,&player)==RESULT_NONE &&
                    !value && attacker.Strength==hp);
                CHECK(!probe->timing(2));
                attacker.CurrentMission=MISSION_SLEEP;
                CHECK(Explosion_Damage(cell,0,&actor,&policy,false,&player)==0 && attacker.Ammo==4);
                attacker.Ammo=3;
                attacker.CurrentMission=MISSION_GUARD;
                auto decide=[&](const TechnoClass* from,int distance=0) {
                    return B::HitPolicy(YR_B_POLICY_RECEIVE,attacker,from,nullptr,policy,7,distance);
                };
                CHECK(decide(&attacker).deny && decide(nullptr).deny);
                {
                    WarheadTypeClass warp("B_WARP");
                    WeaponTypeClass emitter("B_WARP_GUN");
                    warp.Temporal=true;
                    emitter.WarheadPtr=&warp;
                    auto* oldWeapon=type.Weapons[0].Weapon;
                    type.Weapons[0].Weapon=&emitter;
                    const auto fire=actor.FirepowerBias,armor=attacker.ArmorBias;
                    actor.FirepowerBias=3.;
                    attacker.ArmorBias=2.;
                    TemporalClass mainBeam(&actor),helper(&actor);
                    mainBeam.Target=helper.Target=&attacker;
                    emitter.Attack=10;
                    CHECK(mainBeam.GetWarpPerStep()==15);
                    mainBeam.PrevTemporal=&helper;
                    CHECK(mainBeam.GetWarpPerStep()==30 && mainBeam.WarpPerStep==15 && helper.WarpPerStep==15);
                    mainBeam.PrevTemporal=nullptr;
                    emitter.Attack=11;
                    CHECK(mainBeam.GetWarpPerStep()==11);
                    emitter.Attack=20;
                    const auto maxDamage=rules.MaxDamage;
                    rules.MaxDamage=500;
                    warp.Modifier[type.Armor]=.5;
                    CHECK(mainBeam.GetWarpPerStep()==10);
                    mainBeam.Target=nullptr;
                    CHECK(mainBeam.GetWarpPerStep()==20);
                    mainBeam.WeaponSlot=TechnoTypeClass::MAX_WEAPONS;
                    CHECK(!mainBeam.GetWarpPerStep());
                    rules.MaxDamage=maxDamage;
                    actor.FirepowerBias=fire;
                    attacker.ArmorBias=armor;
                    type.Weapons[0].Weapon=oldWeapon;
                }
                WarheadTypeClass filter("B_FILTER");
                const auto exp=attacker.Veterancy.Experience;
                const auto before=attacker.Strength;
                auto rejected=[&](int phase,int selector,const TechnoClass* source) {
                    return B::HitPolicy(phase,attacker,source,&player,filter,selector,0).deny;
                };
                for (int phase : {YR_B_POLICY_PROJECTILE,YR_B_POLICY_AREA,YR_B_POLICY_RECEIVE}) {
                    CHECK(!rejected(phase,1,&attacker) && rejected(phase,1,&actor));
                    CHECK(rejected(phase,2,&attacker) && !rejected(phase,2,&actor));
                    CHECK(!rejected(phase,1,nullptr) && rejected(phase,3,nullptr));
                    attacker.CurrentMission=MISSION_HARMLESS;
                    CHECK(rejected(phase,4,&actor));
                    attacker.CurrentMission=MISSION_GUARD;
                    attacker.Strength=50;
                    attacker.Veterancy.Set_Rookie(true);
                    CHECK(rejected(phase,4,&actor));
                    attacker.Veterancy.Set_Elite(true);
                    CHECK(!rejected(phase,4,&actor));
                    attacker.Strength=25;
                    CHECK(rejected(phase,4,&actor));
                    attacker.Strength=76;
                    CHECK(rejected(phase,4,&actor));
                    attacker.Strength=before;
                    attacker.Veterancy.Experience=exp;
                }
                CHECK(!B::HitPolicy(YR_B_POLICY_RECEIVE,attacker,nullptr,&player,policy,7,0).deny);
                attacker.Strength=25;
                CHECK(decide(&actor).deny);
                attacker.Strength=50;
                const auto oldHp=actor.Strength;
                actor.Strength=100;
                CHECK(decide(&actor).Scale(10)==45);
                attacker.House=&player;
                CHECK(decide(&actor).Scale(10)==15);
                const bool oldBerzerk=actor.TechnoClass::Berzerk;
                actor.TechnoClass::Berzerk=true;
                CHECK(decide(&actor).Scale(10)==25);
                actor.TechnoClass::Berzerk=oldBerzerk;
                CHECK(decide(&actor,901).factor==1. && decide(&actor,902).factor==1. && decide(&actor,903).factor==1.);
                CHECK(decide(&actor).Scale(INT_MIN)==INT_MIN && decide(&actor).Scale(INT_MAX)==INT_MAX);
                policy.Psychedelic=true;
                policy.AffectsAllies=true;
                const bool was=attacker.TechnoClass::Berzerk;
                attacker.TechnoClass::Berzerk=true;
                const int oldDuration=attacker.BerzerkDurationLeft;
                value=10;
                CHECK(attacker.TechnoClass::Take_Damage(value,0,&policy,&actor,false,false,&player)==RESULT_LIGHT &&
                    attacker.BerzerkDurationLeft==15);
                value=20;
                CHECK(attacker.TechnoClass::Take_Damage(value,0,&policy,&actor,true,false,&player)==RESULT_NONE &&
                    attacker.BerzerkDurationLeft==15);
                CHECK(probe->timing(2)==1);
                policy.AffectsAllies=false;
                value=20;
                CHECK(attacker.TechnoClass::Take_Damage(value,0,&policy,&actor,false,false,&player)==RESULT_NONE &&
                    attacker.BerzerkDurationLeft==15);
                attacker.BerzerkDurationLeft=oldDuration;
                attacker.TechnoClass::Berzerk=was;
                actor.Strength=oldHp;
                attacker.House=&computer;
                attacker.Strength=hp;
                attacker.CurrentMission=mission;
            }
            RunCase([&] {
                // The same target occupies two chains. A field must apply just
                // once even when the native damage cap is zero.
                const int originalAmmo=attacker.Ammo;
                const auto seed=Scen->RandomNumber.Diagnostic_State_Hash();
                const bool inert=Scen->Special.IsInert;
                attacker.Ammo=1;
                probe->pulse(53010,0,nullptr);
                Scen->Special.IsInert=true;
                CHECK(Explosion_Damage(cell,92,&actor,&wh,false,&player)==1 && probe->timing(175)==1);
                Scen->Special.IsInert=inert;
                CHECK(Explosion_Damage(cell,92,&actor,&wh,false,&player)==1 && probe->timing(175)==1235);
                wh.MaxAffect=0;
                probe->pulse(53010,1,nullptr);
                CHECK(Explosion_Damage(cell,92,&actor,&wh,false,&player)==0);
                CHECK(probe->timing(175)==1234 && attacker.Ammo==2);
                probe->pulse(53010,3,nullptr);
                CHECK(Explosion_Damage(cell,92,&actor,&wh,false,&player)==1 &&
                    probe->timing(175)==1234 && attacker.Ammo==2);
                wh.MaxAffect=-1;
                probe->pulse(53010,2,nullptr);
                CHECK(Explosion_Damage(cell,92,&actor,&wh,false,&player)==0);
                CHECK(probe->timing(175)==123578 && attacker.Ammo==3);
                CHECK(attacker.Strength==hp && Scen->RandomNumber.Diagnostic_State_Hash()==seed);
                probe->pulse(0,0,nullptr);
                attacker.Ammo=originalAmmo;
                std::puts("E8 native area zero damage, field/spread ordering, caps and dual-chain ammo OK");
            });
            CHECK(Explosion_Damage(cell,0,&actor,&wh,false,&player)==0);
            CHECK(attacker.Ammo==4 && attacker.Strength==hp && attacker.ReloadTimer.Value()==timer);
            attacker.Ammo=6;
            CHECK(Explosion_Damage(cell,0,&actor,&wh,false,&player)==1 && attacker.Ammo==6);
            attacker.IsInLimbo=true;
            attacker.Ammo=1;
            CHECK(Explosion_Damage(cell,0,&actor,&wh,false,&player)==1 && attacker.Ammo==1);
            attacker.IsInLimbo=false;
            // Independent recipients are queried before native caps and
            // include air bins even when native damage has no work to do.
            wh.MaxAffect=0;
            Coord high=attacker.PositionCoord;
            high.Z+=512;
            wh.SpreadFactor=1.f/256;
            CHECK(Explosion_Damage(high,0,&actor,&wh,false,&player)==1 && attacker.Ammo==1);
            CHECK(Explosion_Damage(attacker.PositionCoord,0,&actor,&wh,false,&player)==0 && attacker.Ammo==2);
            wh.SpreadFactor=2.f/256;
            auto& bin=AircraftTracker.TrackerVectors[AircraftTracker.GetVectorIndex(tile.CellID)];
            const int index=bin.Count();
            CHECK(bin.Add(&attacker));
            CHECK(Explosion_Damage(high,0,&actor,&wh,false,&player)==0 && attacker.Ammo==3);
            tile.OccupierPtr=tile.BridgeOccupierPtr=nullptr;
            CHECK(Explosion_Damage(high,0,&actor,&wh,false,&player)==0 && attacker.Ammo==4);
            high.X+=3;
            CHECK(Explosion_Damage(high,0,&actor,&wh,false,&player)==1 && attacker.Ammo==4);
            high.X-=3;
            attacker.IsInLimbo=true;
            CHECK(Explosion_Damage(high,0,&actor,&wh,false,&player)==1 && attacker.Ammo==4);
            attacker.IsInLimbo=false;
            attacker.House=&player;
            CHECK(Explosion_Damage(high,0,&actor,&wh,false,&player)==1 && attacker.Ammo==4);
            attacker.House=&computer;
            bin.Delete_Index(index);
            CHECK(attacker.Strength==hp && attacker.ReloadTimer.Value()==timer);
            wh.SpreadFactor=spread;
            wh.MaxAffect=limit;
            wh.AllowZeroDamage=zero;
            attacker.IsDown=down;
            B::ContactAmmo(attacker,&actor,&player,&wh,111,0);
            CHECK(!attacker.Ammo);
            attacker.House=priorHouse;
            attacker.Ammo=1;
            B::ContactAmmo(attacker,&actor,&player,&wh,111,0);
            CHECK(attacker.Ammo==1);
            attacker.Ammo=priorAmmo;
            type.MaxAmmo=oldMax;
            actor.Ammo=oldAmmo;
            probe->read(&stats);
            CHECK(stats.ticks==prior.ticks+1);
            CHECK(stats.calls[PROBE_BLAST_BAD]==1);
            CHECK(stats.calls[PROBE_BLAST_OK]==1 && stats.calls[PROBE_BLAST]==1);
            CHECK(stats.calls[YR_B_RETIRE]==prior.calls[YR_B_RETIRE]+1 &&
                stats.calls[YR_B_CREATE]==prior.calls[YR_B_CREATE] && Bullets.Count()==before);
        }
        {
            struct TargetSite : BuildingClass {
                int hits=0,total=0,lastDistance=-1;
                int credit=-1,firer=-1;
                bool airborne{},crewExcluded{},bypass{};
                bool In_Air() const override { return airborne; }
                ResultType Take_Damage(int& n,int d,const WarheadTypeClass*,TechnoClass* a,bool force,bool noCrew,HouseClass* h) override {
                    credit=h ? h->Fetch_ID() : -1;
                    firer=a ? a->Fetch_ID() : -1;
                    crewExcluded=noCrew;
                    bypass=force;
                    ++hits;
                    total+=n;
                    lastDistance=d;
                    return RESULT_LIGHT;
                }
                ~TargetSite() override { IsDown=false; IsInLimbo=true; House=nullptr; Class=nullptr; }
            } block,other;
            const Coord at(tile.CellID);
            auto place=[&](TargetSite& t) {
                t.Class=&site;
                t.House=&computer;
                t.Strength=100;
                t.IsActive=true;
                t.IsInLimbo=false;
                t.IsDown=true;
                t.Position=at;
            };
            place(block);
            place(other);
            RunCase([&] {
                struct RockSite final : TargetSite {
                    int calls{};
                    float force{};
                    Coord origin{};
                    void vt_entry_3D8(const Coord& p,float f,bool) override {
                        ++calls;
                        origin=p;
                        force=f;
                    }
                } center,edge,deck;
                place(center);
                place(edge);
                place(deck);
                TargetSite firer;
                place(firer);
                firer.Position=at+Coord(100,0,0);
                CellClass west;
                west.CellID=Cell(9,10);
                const auto priorWest=Map.Array[slot-1];
                auto* ground=tile.OccupierPtr;
                auto* upper=tile.BridgeOccupierPtr;
                Map.Array[slot-1]=&west;
                west.OccupierPtr=&edge;
                tile.OccupierPtr=&center;
                tile.BridgeOccupierPtr=&deck;
                WarheadTypeClass rocker("E8_ROCK");
                rocker.MaxAffect=0;
                rocker.SpreadFactor=0.f;
                rocker.IsRocker=true;
                Explosion_Damage(at,30,&firer,&rocker,false,&player);
                Explosion_Damage(at,55,nullptr,&rocker,false,&player);
                CHECK(!center.calls && !edge.calls && !deck.calls);
                Explosion_Damage(at,901,&firer,&rocker,false,&player);
                CHECK(center.calls==1 && center.force==2.75f && !edge.calls && !deck.calls);
                CHECK(center.origin.X>at.X && center.origin.X<=at.X+10 && center.origin.Y==at.Y);
                rocker.SpreadFactor=.001f;
                Explosion_Damage(at,902,nullptr,&rocker,false,&player);
                CHECK(center.calls==2 && center.force==4.f && edge.calls==1 && !deck.calls);
                CHECK(center.origin==at && edge.origin==at);
                tile.OccupierPtr=ground;
                tile.BridgeOccupierPtr=upper;
                west.OccupierPtr=nullptr;
                Map.Array[slot-1]=priorWest;
            });
            {
                WarheadTypeClass shape("B_SHAPE");
                shape.SpreadFactor=.001f;
                shape.MaxAffect=1;
                tile.OccupierPtr=&other;
                Coord high=at;
                high.Z+=1024;
                CHECK(Explosion_Damage(high,19,&actor,&shape,false,&player)==1 && !other.hits);
                CHECK(Explosion_Damage(high,23,&actor,&shape,false,&player)==1 && !other.hits);
                CHECK(Explosion_Damage(high,20,&actor,&shape,false,&player)==0 &&
                    other.hits==1 && other.total==20 && !other.lastDistance);
                CHECK(Explosion_Damage(at,21,&actor,&shape,false,&player)==1 && other.hits==1);
                CHECK(Explosion_Damage(at,22,&actor,&shape,false,&player)==0 && other.hits==2);
                other.airborne=true;
                CHECK(Explosion_Damage(at,22,&actor,&shape,false,&player)==1 && other.hits==2);
                CHECK(Explosion_Damage(at,21,&actor,&shape,false,&player)==0 && other.hits==3);
                other.airborne=false;
                other.hits=other.total=0;
                tile.OccupierPtr=nullptr;
            }
            {
                struct Burrower final : UnitClass {
                    int hits{},distance{};
                    bool Mark(MarkType mark) override {
                        IsDown=mark==MARK_DOWN;
                        return true;
                    }
                    MoveType Can_Enter_Cell(CellClass const*,FacingType,int,CellClass const*,bool) const override {
                        return MOVE_OK;
                    }
                    ResultType Take_Damage(int& amount,int d,const WarheadTypeClass*,TechnoClass*,bool,bool,HouseClass*) override {
                        ++hits;
                        distance=d;
                        return RESULT_LIGHT;
                    }
                    ~Burrower() override { Map.Remove(this); IsDown=false; IsInLimbo=true; Class=nullptr; House=nullptr; }
                } buried;
                WarheadTypeClass depth("B_DEPTH");
                depth.SpreadFactor=.001f;
                depth.MaxAffect=1;
                auto* tunnel=new TunnelLocomotionClass;
                buried.Class=&type;
                buried.House=&computer;
                buried.IsActive=true;
                buried.IsInLimbo=false;
                buried.Strength=100;
                buried.Locomotion=tunnel;
                CHECK(SUCCEEDED(tunnel->Link_To_Object(&buried)));
                const Coord deep(at.X,at.Y,-512);
                buried.PositionCoord=deep;
                Map.Submit(&buried);
                CHECK(buried.Layer==LAYER_GROUND);
                const auto baseline=DisplayClass::Layer[LAYER_UNDERGROUND].Count();
                tunnel->ProcessDugIn();
                CHECK(buried.Layer==LAYER_UNDERGROUND && !buried.IsDown &&
                    DisplayClass::Layer[LAYER_UNDERGROUND].Count()==baseline+1);
                {
                    auto& underground=DisplayClass::Layer[LAYER_UNDERGROUND];
                    CHECK(!baseline && underground.Count()==1 && underground[0]==&buried);
                    SwizzleLoadScope scope;
                    IStream* layerStream=nullptr;
                    CHECK(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&layerStream)));
                    SwizzleID id{};
                    CHECK(SUCCEEDED(Swizzler.Fetch_Swizzle_ID(static_cast<ObjectClass*>(&buried),&id)));
                    CHECK(SUCCEEDED(underground.Save(layerStream)));
                    CHECK(SUCCEEDED(layerStream->Seek({},STREAM_SEEK_SET,nullptr)));
                    CHECK(underground.Delete(&buried) && !underground.Count());
                    CHECK(SUCCEEDED(underground.Load(layerStream)));
                    CHECK(SUCCEEDED(Swizzler.Here_I_Am(id,static_cast<ObjectClass*>(&buried))) &&
                        SUCCEEDED(Swizzler.Reset()));
                    CHECK(underground.Count()==1 && underground[0]==&buried);
                    LayerClass truncated;
                    CHECK(FAILED(truncated.Load(layerStream)) && !truncated.Count());
                    layerStream->Release();
                }
                RunCase([&] {
                    struct Patrol final : UnitClass {
                        int queries=0;
                        bool found=false;
                        int What_Weapon_Should_I_Use(AbstractClass*) const override { return 0; }
                        bool Random_Animate() override { return false; }
                        bool Target_Something_Nearby(Coord const&,ThreatType threat) override {
                            ++queries;
                            return found && threat==THREAT_AREA;
                        }
                        void Assign_Target(AbstractClass* target) override { TarCom=target; }
                        void Assign_Destination(AbstractClass* target,bool) override { NavCom=target; }
                        ~Patrol() override { IsInLimbo=true; Class=nullptr; House=nullptr; }
                    } patrol;
                    UnitTypeClass guard("B_TUNNEL_TEST");
                    WeaponTypeClass gun("B_DEPTH_GUN"),otherGun("B_OTHER_GUN");
                    gun.Bullet=otherGun.Bullet=&projectile;
                    patrol.Class=&guard;
                    patrol.House=&player;
                    patrol.IsActive=true;
                    patrol.IsInLimbo=false;
                    patrol.Strength=100;
                    patrol.Position=at;
                    const bool human=player.IsHuman;
                    player.IsHuman=true;
                    CHECK(!B::GuardHarvester(patrol) && patrol.queries==1);
                    patrol.found=true;
                    CHECK(B::GuardHarvester(patrol) && patrol.queries==2);
                    player.IsHuman=human;
                    patrol.House=&computer;
                    CHECK(!B::GuardHarvester(patrol) && patrol.queries==2);
                    CHECK(B::FriendlyWeapon(patrol,buried,false,false,&gun));
                    patrol.IsInLimbo=true;
                    CHECK(!B::FriendlyWeapon(patrol,buried,false,false,nullptr));
                    patrol.IsInLimbo=false;
                    CHECK(!B::FriendlyWeapon(patrol,buried,true,true,&gun));
                    patrol.House=&player;
                    CHECK(!B::FriendlyWeapon(patrol,buried,false,false,&gun));
                    CHECK(!B::ReturnToGuard(patrol,nullptr,0));
                    patrol.IsFiring=true;
                    patrol.Position=Coord(at.X+768,at.Y,0);
                    CHECK(B::ReturnToGuard(patrol,&buried,1024));
                    patrol.Position=at;
                    CHECK(unsigned(player.HeapID)<std::size(tile.SensorsOfHouses));
                    auto& sensors=tile.SensorsOfHouses[player.HeapID];
                    const auto original=sensors;
                    sensors=0;
                    CHECK(!B::BelowAllowed(patrol,buried,&gun));
                    sensors=1;
                    CHECK(B::BelowAllowed(patrol,buried,&gun));
                    CHECK(!B::BelowAllowed(patrol,buried,&otherGun) && !B::BelowAllowed(patrol,buried,nullptr));
                    buried.IsInLimbo=true;
                    CHECK(!B::BelowAllowed(patrol,buried,&gun));
                    buried.IsInLimbo=false;
                    buried.IsSinking=true;
                    CHECK(!B::BelowAllowed(patrol,buried,&gun));
                    buried.IsSinking=false;
                    const auto savedTunnel=buried.Locomotion;
                    buried.Locomotion=ILocomotionPtr{};
                    CHECK(!B::BelowAllowed(patrol,buried,&gun));
                    const ObjectClass* candidate=nullptr;
                    int threatScore=0;
                    const auto scans=probe->timing(117);
                    B::BelowTargets(patrol,THREAT_AREA,0,512,false,false,candidate,threatScore);
                    CHECK(!candidate && !threatScore && probe->timing(117)==scans); // no armed slot
                    guard.Weapons[0].Weapon=&gun;
                    B::BelowTargets(patrol,THREAT_VEHICLES,0,512,false,false,candidate,threatScore);
                    CHECK(!candidate && !threatScore && probe->timing(117)==scans);
                    B::BelowTargets(patrol,THREAT_AREA,0,512,false,false,candidate,threatScore);
                    CHECK(!candidate && !threatScore && probe->timing(117)==scans+1);
                    B::BelowTargets(patrol,THREAT_RANGE,0,512,false,false,candidate,threatScore);
                    CHECK(!candidate && !threatScore && probe->timing(117)==scans+2);
                    guard.Weapons[0].Weapon=nullptr;
                    buried.Locomotion=savedTunnel;
                    CHECK(B::BelowAllowed(patrol,buried,&gun));
                    sensors=original;
                    std::puts("b136 tunnel visibility, weapon and guard choices OK");
                    player.IsHuman=true;
                    patrol.IsFiring=false;
                    patrol.CurrentMission=MISSION_MOVE;
                    guard.OpportunityFire=false;
                    CHECK(B::Rescan(patrol,YR_B_SCAN_MOVE)<0 && patrol.queries==2);
                    CHECK(B::Rescan(patrol,YR_B_SCAN_HARVEST)==0 && patrol.queries==3);
                    guard.OpportunityFire=true;
                    CHECK(B::Rescan(patrol,YR_B_SCAN_MOVE)==0 && patrol.queries==4 && !patrol.ShouldLoseTargetNow);
                    CHECK(B::Rescan(patrol,YR_B_SCAN_DAMAGED)<0 && B::Rescan(patrol,YR_B_SCAN_ATTACK_LOST)<0);
                    patrol.CurrentMission=MISSION_GUARD_AREA;
                    CHECK(B::Rescan(patrol,YR_B_SCAN_LOST)==1 && patrol.ShouldLoseTargetNow);
                    patrol.IsALoaner=true;
                    CHECK(B::Rescan(patrol,YR_B_SCAN_STOP)<0 && patrol.queries==5);
                    patrol.IsALoaner=false;
                    guard.VHPScan=2;
                    const auto savedHealth=buried.EstimatedHealth;
                    buried.EstimatedHealth=1;
                    patrol.TarCom=&buried;
                    CHECK(!B::ReleaseDepleted(patrol,&buried,gun) && patrol.TarCom==&buried);
                    buried.EstimatedHealth=0;
                    CHECK(B::OrderRule(YR_B_POLICY_SCORE,patrol,780,&buried,&gun)==78);
                    CHECK(B::ReleaseDepleted(patrol,&buried,gun) && !patrol.TarCom && patrol.queries==6);
                    CHECK(!B::ReleaseDepleted(patrol,&buried,gun) && patrol.queries==6);
                    buried.EstimatedHealth=savedHealth;
                    guard.Weapons[0].Weapon=&gun;
                    gun.Range=1024;
                    patrol.Arm=5;
                    CHECK(patrol.Weapon_Range(0)==768 && gun.Range==1024);
                    CHECK(B::RearmRange(patrol,gun,&buried,0,true)==320 &&
                        B::RearmRange(patrol,gun,&buried,1024,false)==768);
                    patrol.Arm=1;
                    CHECK(B::RearmRange(patrol,gun,&buried,0,true)==0);
                    patrol.Arm=0;
                    CHECK(patrol.Weapon_Range(0)==1024);
                    guard.Weapons[0].Weapon=nullptr;
                    CHECK(B::RearmRange(patrol,gun,&buried,1024,false)==1024);
                    {
                        SpawnManagerClass carrier;
                        auto* bay=new SpawnManagerClass::SpawnControl{};
                        CHECK(!patrol.SpawnManager && carrier.SpawnedNodes.Add(bay));
                        carrier.SpawnCount=1;
                        carrier.Owner=&patrol;
                        patrol.SpawnManager=&carrier;
                        const auto reach=[&]{ return B::RearmRange(patrol,gun,&buried,1024,false); };
                        CHECK(reach()==1024);
                        carrier.Status=2;
                        bay->Status=SPAWN_TAKEOFF;
                        CHECK(reach()==1024);
                        bay->Status=SPAWN_RETURNING;
                        CHECK(reach()==1024);
                        bay->Status=SPAWN_RELOADING;
                        CHECK(reach()==768 && B::RearmRange(patrol,gun,&buried,0,true)==320);
                        carrier.Owner=&buried;
                        CHECK(reach()==1024);
                        carrier.Owner=nullptr;
                        patrol.SpawnManager=nullptr;
                    }
                    const auto previousOwner=tile.Owner;
                    const auto ag=projectile.IsAntiGround;
                    gun.WarheadPtr=&depth;
                    depth.IsWallDestroyer=true;
                    projectile.IsAntiGround=true;
                    CHECK(B::WallRule(patrol,nullptr,nullptr,0)==1);
                    tile.Owner=player.HeapID;
                    CHECK(!B::WallRule(patrol,&tile,&gun,1));
                    tile.Owner=HOUSE_NONE;
                    CHECK(B::WallRule(patrol,&tile,&gun,0)==2);
                    projectile.IsAntiGround=false;
                    CHECK(!B::WallRule(patrol,&tile,&gun,1));
                    projectile.IsAntiGround=ag;
                    tile.Owner=previousOwner;
                    YR_BPointV1 point{};
                    CHECK(!B::GuardPoint(patrol,buried,point));
                    Actor hover;
                    hover.Class=&guard;
                    hover.IsInLimbo=false;
                    hover.IsActive=true;
                    hover.House=&player;
                    hover.Strength=100;
                    hover.Position=Coord(at.X+45,at.Y-12,512);
                    auto* jet=new JumpjetLocomotionClass;
                    hover.Locomotion=jet;
                    CHECK(SUCCEEDED(jet->Link_To_Object(&hover)));
                    CHECK(B::GuardPoint(patrol,hover,point) && point.x==at.X && point.y==at.Y && point.z==512);
                    probe->pulse(412,0,nullptr);
                    CHECK(!B::GuardPoint(patrol,hover,point));
                    probe->pulse(412,1,nullptr);
                    CHECK(B::GuardPoint(patrol,buried,point));
                    probe->pulse(0,0,nullptr);
                    auto* mover=new TunnelLocomotionClass;
                    patrol.Locomotion=mover;
                    CHECK(SUCCEEDED(mover->Link_To_Object(&patrol)));
                    guard.MaxSpeed=MPHType(20);
                    guard.Weapons[0].Weapon=&gun;
                    patrol.CurrentMission=MISSION_GUARD_AREA;
                    patrol.MissionQueue=MISSION_NONE;
                    {
                        const auto oldSensors=sensors;
                        sensors=1;
                        const auto checksBefore=probe->timing(120);
                        int score=0;
                        (void)patrol.CanAutoTargetObject(THREAT_RANGE,1<<RTTI_UNIT,2048,&buried,score,-1,COORD_NONE);
                        CHECK(probe->timing(120)>checksBefore);
                        auto seen=probe->timing(120);
                        (void)patrol.TechnoClass::Can_Fire(&buried,0,false);
                        CHECK(probe->timing(120)>seen);
                        sensors=0;
                        CHECK(patrol.TechnoClass::Can_Fire(&buried,0,false)==FIRE_ILLEGAL);
                        CHECK(patrol.TechnoClass::What_Action(&buried,true)==ACTION_NONE);
                        CHECK(!patrol.TechnoClass::Fire_At(&buried,0));
                        sensors=1;
                        const auto oldHP=buried.EstimatedHealth;
                        buried.EstimatedHealth=0;
                        patrol.TarCom=&buried;
                        const int oldQueries=patrol.queries;
                        CHECK(!patrol.TechnoClass::Fire_At(&buried,0) && !patrol.TarCom && patrol.queries==oldQueries+1);
                        sensors=oldSensors;
                        buried.EstimatedHealth=oldHP;
                        patrol.ShouldLoseTargetNow=false;
                        patrol.Arm=5;
                        CHECK(!patrol.In_Range(&tile,0));
                        patrol.Arm=0;
                        CHECK(patrol.In_Range(&tile,0));
                        guard.AttackFriendlies=true;
                        const auto cursor=probe->timing(122),ally=probe->timing(121);
                        CHECK(patrol.TechnoClass::What_Action(&hover,true)!=ACTION_ATTACK);
                        CHECK(probe->timing(122)==cursor+1 && probe->timing(121)==ally+1);
                        guard.AttackFriendlies=false;
                    }
                    patrol.FootClass::Assign_Destination(&hover,true);
                    CHECK(patrol.NavCom==&hover && Coord(mover->Destination()).As_Cell()==at.As_Cell());
                    patrol.NavCom=nullptr;
                    patrol.ArchiveTarget=&hover;
                    patrol.Position=Coord(at.X+768,at.Y,0);
                    patrol.IsFiring=true;
                    guard.Harvester=true;
                    guard.CanPassiveAquire=false;
                    const int attempts=patrol.queries;
                    patrol.FootClass::Do_MISSION_GUARD_AREA();
                    CHECK(patrol.queries==attempts+1 && patrol.NavCom==&hover && patrol.MissionQueue!=MISSION_HARVEST);
                    guard.Harvester=false;
                    patrol.IsFiring=false;
                    patrol.NavCom=nullptr;
                    patrol.ArchiveTarget=nullptr;
                    patrol.Position=at;
                    {
                        OverlayTypeClass wall("B_GATE_WALL");
                        wall.IsWall=true;
                        auto oldOverlay=tile.Overlay;
                        tile.Overlay=wall.HeapID;
                        tile.Owner=HOUSE_NONE;
                        projectile.IsAntiGround=true;
                        CHECK(patrol.Evaluate_Just_Cell(tile.CellID)==INT_MAX);
                        tile.Owner=player.HeapID;
                        CHECK(!patrol.Evaluate_Just_Cell(tile.CellID));
                        tile.Owner=previousOwner;
                        tile.Overlay=oldOverlay;
                        projectile.IsAntiGround=ag;
                    }
                    patrol.MegaMission=MISSION_ATTACK_MOVE;
                    patrol.CurrentMission=MISSION_ATTACK;
                    patrol.TarCom=nullptr;
                    const int beforeLost=patrol.queries;
                    patrol.FootClass::Do_MISSION_ATTACK();
                    CHECK(patrol.queries==beforeLost+1);
                    patrol.MegaMission=MISSION_NONE;
                    patrol.CurrentMission=MISSION_GUARD_AREA;
                    guard.Weapons[0].Weapon=nullptr;
                    patrol.NavCom=&tile;
                    patrol.MissionQueue=MISSION_MOVE;
                    CHECK(!B::BeginFrenzy(patrol) && patrol.NavCom==&tile);
                    probe->pulse(412,0,nullptr);
                    patrol.TechnoClass::Berzerk=true;
                    CHECK(B::BeginFrenzy(patrol) && patrol.NavCom==&tile);
                    patrol.TechnoClass::Berzerk=false;
                    patrol.MissionQueue=MISSION_MOVE;
                    probe->pulse(0,0,nullptr);
                    patrol.FUN_0070F890(12);
                    CHECK(patrol.TechnoClass::Berzerk && !patrol.NavCom && patrol.MissionQueue==MISSION_MOVE);
                    patrol.NavCom=&tile;
                    patrol.FUN_0070F890(20);
                    CHECK(patrol.NavCom==&tile && patrol.BerzerkDurationLeft==20);
                    patrol.NavCom=nullptr;
                    player.IsHuman=human;
                    std::puts("b138 rescan, depletion, cooldown, walls, guard focus and frenzy OK");
                });
                auto detonate=[&](int value) {return Explosion_Damage(at,value,&actor,&depth,false,&player);};
                CHECK(detonate(10)==1 && detonate(11)==1 && detonate(13)==1 && !buried.hits);
                RunCase([&] {
                    // Both candidates exist at collection time. A ground hit
                    // withdraws the tunnel unit before the below-ground pass.
                    struct Withdraw final : TargetSite {
                        UnitClass* next=nullptr;
                        ResultType Take_Damage(int&,int,const WarheadTypeClass*,TechnoClass*,bool,bool,HouseClass*) override {
                            ++hits;
                            next->IsInLimbo=true;
                            return RESULT_LIGHT;
                        }
                    } above;
                    place(above);
                    above.next=&buried;
                    CHECK(!tile.OccupierPtr && !tile.BridgeOccupierPtr);
                    tile.OccupierPtr=&above;
                    CHECK(detonate(12)==0 && above.hits==1 && buried.IsInLimbo && !buried.hits);
                    tile.OccupierPtr=nullptr;
                    buried.IsInLimbo=false;
                });
                CHECK(detonate(12)==0 && buried.hits==1 && !buried.distance);
                buried.IronCurtainTimer=10;
                CHECK(detonate(12)==1 && buried.hits==1);
                buried.IronCurtainTimer=0;
                buried.IsInLimbo=true;
                CHECK(detonate(12)==1 && buried.hits==1);
                buried.IsInLimbo=false;
                buried.IsSinking=true;
                CHECK(detonate(12)==1 && buried.hits==1);
                buried.IsSinking=false;
                Map.Remove(&buried);
                CHECK(detonate(12)==1 && buried.hits==1);
                Map.Submit(&buried);
                CHECK(detonate(12)==0 && buried.hits==2);
                tunnel->Move_To(deep);
                tunnel->ProcessDigging();
                CHECK(buried.Layer==LAYER_GROUND && DisplayClass::Layer[LAYER_UNDERGROUND].Count()==baseline);
                CHECK(detonate(12)==1 && buried.hits==2);
            }
            RunCase([&] {
                struct Subject final : UnitClass {
                    int cleared=0,returns=0;
                    bool muted=false;
                    bool Captured(HouseClass* h,bool) override {
                        muted=B::QuietRelease(*this);
                        ++returns;
                        House=h;
                        return true;
                    }
                    void ClearDisguise() override { ++cleared; Disguised=false; }
                    ResultType Take_Damage(int&,int,const WarheadTypeClass*,TechnoClass*,bool,bool,HouseClass*) override {
                        return RESULT_LIGHT;
                    }
                    void Delete_Me() override { IsActive=false; IsInLimbo=true; }
                    ~Subject() override { Class=nullptr; House=nullptr; IsDown=false; IsInLimbo=true; }
                } captive,controller,leech;
                auto prepare=[&](Subject& t) {
                    t.Class=&type; t.House=&computer; t.IsDown=t.IsActive=true;
                    t.Strength=100; t.IsInLimbo=false; t.Position=at;
                };
                prepare(captive); prepare(controller); prepare(leech);
                WarheadTypeClass freeHit("B_FREE");
                freeHit.SpreadFactor=.001f;
                freeHit.MaxAffect=1;
                auto burst=[&](Subject& t,int mask) {
                    tile.OccupierPtr=&t;
                    Explosion_Damage(at,mask,&actor,&freeHit,false,&player);
                    tile.OccupierPtr=nullptr;
                };
                captive.Disguised=true;
                burst(captive,16);
                CHECK(!captive.cleared && captive.Disguised);
                burst(captive,YR_B_CLEAR_DISGUISE);
                CHECK(captive.cleared==1 && !captive.Disguised);
                const auto wasHuman=player.IsHuman;
                player.IsHuman=true;
                CaptureManagerClass manager(&controller,2,false);
                controller.CaptureManager=&manager;
                auto connect=[&]() {
                    captive.House=&computer;
                    auto* node=new ControlNode{};
                    node->Unit=&captive;
                    node->OriginalOwner=&player;
                    manager.ControlNodes.Add(node);
                    captive.MindControlledBy=&controller;
                };
                connect();
                burst(captive,YR_B_FREE_CONTROLLED);
                CHECK(captive.MindControlledBy && !captive.returns);
                burst(captive,YR_B_FREE_VICTIM|YR_B_FREE_QUIET);
                CHECK(!captive.MindControlledBy && captive.returns==1 && captive.muted && captive.House==&player);
                CHECK(!B::QuietRelease(captive) && !manager.ControlNodes.Count());
                connect();
                burst(controller,YR_B_FREE_CONTROLLED);
                CHECK(!captive.MindControlledBy && captive.returns==2 && !captive.muted && !manager.ControlNodes.Count());
                controller.CaptureManager=nullptr;
                player.IsHuman=wasHuman;
                ParasiteClass attachedBug(&leech);
                attachedBug.Victim=&captive;
                const bool priorNaval=type.Naval;
                type.Naval=true;
                CHECK(captive.Get_Cell_Ptr()==&tile && !tile.OccupierPtr);
                CHECK(attachedBug.CanExistOnVictimCell());
                tile.OccupierPtr=&block;
                CHECK(tile.Cell_Building()==&block && !attachedBug.CanExistOnVictimCell());
                tile.OccupierPtr=nullptr;
                type.Naval=priorNaval;
                leech.ParasiteImUsing=&attachedBug;
                captive.ParasiteEatingMe=&leech;
                CHECK(!B::ExpelParasite(captive,&actor,&player,&freeHit,-8));
                CHECK(B::ExpelParasite(captive,&actor,&player,&freeHit,-9));
                CHECK(!B::ExpelParasite(captive,&actor,&player,&freeHit,8));
                CHECK(B::ExpelParasite(captive,&actor,&player,&freeHit,9));
                attachedBug.Victim=nullptr;
                CHECK(!B::ExpelParasite(captive,&actor,&player,&freeHit,9));
                captive.ParasiteEatingMe=nullptr;
                leech.ParasiteImUsing=nullptr;
                WarheadTypeClass change("B_CHANGE");
                change.SpreadFactor=.001f;
                change.MaxAffect=1;
                UnitTypeClass fromType("B_PRIOR"),toType("B_CHANGED");
                fromType.MaxStrength=100;
                toType.MaxStrength=160;
                Subject subject;
                prepare(subject);
                subject.Class=&fromType;
                auto apply=[&](int mode) {
                    tile.OccupierPtr=&subject;
                    Explosion_Damage(at,mode,&actor,&change,false,&player);
                    tile.OccupierPtr=nullptr;
                };
                fromType.ImmuneToPsionics=true;
                apply(2);
                CHECK(!subject.returns && subject.House==&computer);
                apply(1);
                CHECK(subject.returns==1 && subject.House==&player && !subject.IsMindControlled());
                subject.House=&computer;
                fromType.ImmuneToPsionics=false;
                apply(2);
                CHECK(subject.returns==2 && subject.House==&player && subject.MindControlledByAUnit && !subject.MindControlRingAnim);
                subject.House=&computer;
                apply(1);
                CHECK(subject.returns==2 && subject.House==&computer);
                subject.MindControlledByAUnit=false;
                subject.Strength=50;
                apply(4);
                CHECK(subject.Class==&fromType && subject.Strength==50);
                apply(3);
                CHECK(subject.Class==&toType && subject.Strength==80 && subject.House==&computer);
                apply(3);
                CHECK(subject.Class==&toType && subject.Strength==80);
                std::puts("hit ownership and conversion OK");
                RunCase([&] {
                    UnitTypeClass empty("B_MC_EMPTY"),big("B_MC_BIG"),reducedType("B_MC_SMALL"),denied("B_MC_DENY");
                    empty.MaxStrength=big.MaxStrength=reducedType.MaxStrength=denied.MaxStrength=100;
                    WarheadTypeClass controlWH("B_MC_WH");
                    controlWH.MindControl=true;
                    WeaponTypeClass multi("B_MC_MULTI"),one("B_MC_ONE");
                    multi.WarheadPtr=one.WarheadPtr=&controlWH;
                    multi.Bullet=one.Bullet=&projectile;
                    multi.Attack=2;
                    one.Attack=1;
                    big.Weapons[0].Weapon=denied.Weapons[0].Weapon=&multi;
                    reducedType.Weapons[0].Weapon=&one;
                    Subject holder,first,second;
                    prepare(holder); prepare(first); prepare(second);
                    holder.Class=&empty;
                    first.House=second.House=&player;
                    first.CurrentMission=second.CurrentMission=MISSION_SLEEP;
                    const bool human=computer.IsHuman;
                    computer.IsHuman=true;
                    const bool original=player.IsHuman;
                    player.IsHuman=true;
                    CHECK(!Convert_Actor_Type(holder,denied) && holder.Class==&empty && !holder.CaptureManager);
                    holder.IsInLimbo=true;
                    CHECK(!Convert_Actor_Type(holder,big) && !holder.CaptureManager);
                    holder.IsInLimbo=false;
                    CHECK(Convert_Actor_Type(holder,big) && holder.Class==&big && holder.CaptureManager);
                    auto& controls=*holder.CaptureManager;
                    CHECK(controls.MaxControlNodes==2 && !controls.InfiniteMindControl && controls.Owner==&holder);
                    const auto links=probe->timing(20),unlinks=probe->timing(21);
                    {
                        B::Special::Capture source(&holder,&first,731);
                        CHECK(controls.CaptureUnit(&first));
                        CHECK(!controls.CaptureUnit(&first));
                    }
                    CHECK(probe->timing(20)==links+1 && first.MindControlledBy==&holder && first.House==&computer);
                    CHECK(controls.CaptureUnit(&second) && controls.ControlNodes.Count()==2);
                    CHECK(!B::ControlTarget(YR_B_CONTROL_ACQUIRE,actor,&first));
                    CHECK(!B::ControlTarget(YR_B_CONTROL_RETURN_FIRE,actor,&first));
                    const bool was=actor.TechnoClass::Berzerk;
                    actor.TechnoClass::Berzerk=true;
                    CHECK(B::ControlTarget(YR_B_CONTROL_ACQUIRE,actor,&first));
                    actor.TechnoClass::Berzerk=was;
                    second.IsInLimbo=true;
                    CHECK(!Convert_Actor_Type(holder,reducedType) && holder.Class==&big && controls.ControlNodes.Count()==2);
                    second.IsInLimbo=false;
                    probe->pulse(5112,0,nullptr);
                    first.IsInLimbo=true;
                    CHECK(!Convert_Actor_Type(holder,reducedType) && holder.Class==&big && controls.ControlNodes.Count()==2);
                    first.IsInLimbo=false;
                    CHECK(Convert_Actor_Type(holder,reducedType) && controls.MaxControlNodes==1 && controls.ControlNodes.Count()==1);
                    probe->pulse(0,0,nullptr);
                    CHECK(second.MindControlledBy==&holder && !first.MindControlledBy && first.House==&player);
                    CHECK(probe->timing(21)==unlinks+1);
                    CHECK(Convert_Actor_Type(holder,empty) && !holder.CaptureManager && !second.MindControlledBy);
                    CHECK(second.House==&player && probe->timing(21)==unlinks+2);
                    RunCase([&] {
                        UnitTypeClass weighted("B_MC_WEIGHT");
                        weighted.MaxStrength=100;
                        weighted.Weapons[0].Weapon=&multi;
                        multi.Attack=3;
                        CHECK(Convert_Actor_Type(holder,weighted) && holder.CaptureManager);
                        auto& m=*holder.CaptureManager;
                        CHECK(m.CaptureUnit(&first) && m.ControlNodes.Count()==1);
                        CHECK(B::ControlBudget(holder,&second,YR_B_BUDGET_TRANSFER)==0);
                        holder.CaptureManager=nullptr;
                        CHECK(!m.FreeUnit(&first) && first.MindControlledBy==&holder && first.House==&computer);
                        holder.CaptureManager=&m;
                        CHECK(m.CanCapture(&second) && !m.CannotControlAnyMore());
                        CHECK(m.CaptureUnit(&second) && m.ControlNodes.Count()==1 && m.ControlNodes[0]->Unit==&second);
                        CHECK(!first.MindControlledBy && first.House==&player && probe->timing(21)==unlinks+3);
                        m.MaxControlNodes=5;
                        CHECK(!m.CanCapture(&first) && !m.CaptureUnit(&first) && m.CannotControlAnyMore());
                        m.MaxControlNodes=6;
                        CHECK(m.CanCapture(&first) && !m.CannotControlAnyMore());
                        m.MaxControlNodes=4;
                        CHECK(m.CaptureUnit(&first) && m.CannotControlAnyMore());
                        const auto lost=probe->timing(25);
                        CHECK(m.FUN_00471F90(&second) && m.ControlNodes.Count()==1 && !m.CannotControlAnyMore());
                        CHECK(m.FUN_00471F90(&second) && probe->timing(25)==lost+1);
                        second.MindControlledBy=nullptr;
                        second.House=&player;
                        CHECK(Convert_Actor_Type(holder,empty) && !holder.CaptureManager && first.House==&player);
                        weighted.Weapons[0].Weapon=nullptr;
                        std::puts("b107 weighted control OK");
                    });
                    CHECK(B::ControlTarget(YR_B_CONTROL_ACQUIRE,actor,&first));
                    player.IsHuman=original;
                    computer.IsHuman=human;
                    big.Weapons[0].Weapon=reducedType.Weapons[0].Weapon=denied.Weapons[0].Weapon=nullptr;
                    std::puts("b106 control and conversion OK");
                });
            });
            RunCase([&] {
                WarheadTypeClass pay("B_PAY"),income("B_INCOME");
                pay.SpreadFactor=income.SpreadFactor=.001f;
                pay.MaxAffect=income.MaxAffect=-1;
                WeaponTypeClass paidGun("B_PAIDGUN");
                paidGun.WarheadPtr=&pay;
                const auto balance=player.Credits;
                const auto spent=player.CreditsSpent;
                player.Credits=30;
                CHECK(!B::Aim(&actor,&block,0,&paidGun,false) && player.Credits==30);
                tile.OccupierPtr=tile.BridgeOccupierPtr=&block;
                Explosion_Damage(at,10,&actor,&pay,false,&player);
                CHECK(player.Credits==30 && probe->timing(6)==1);
                player.Credits=31;
                CHECK(B::Aim(&actor,&block,0,&paidGun,false) && player.Credits==31 && !probe->timing(4));
                Explosion_Damage(at,10,&actor,&pay,false,&player);
                CHECK(!player.Credits && player.CreditsSpent==spent+31 && probe->timing(4)==1);
                Explosion_Damage(at,10,&actor,&income,false,&player);
                CHECK(player.Credits==17 && probe->timing(5)==1);
                player.Credits=0x7fffff80;
                Explosion_Damage(at,10,&actor,&income,false,&player);
                CHECK(player.Credits==0x7fffff80 && probe->timing(6)==2);
                player.Credits=balance;
                player.CreditsSpent=spent;
                tile.OccupierPtr=tile.BridgeOccupierPtr=nullptr;
                block.hits=block.total=0;
                std::puts("impact credits once per detonation OK");
            });
            RunCase([&] {
                TargetSite left,right,firer;
                place(left); place(right); place(firer);
                firer.House=&player;
                WarheadTypeClass shared("B_SHARED_HIT");
                shared.SpreadFactor=.001f;
                shared.MaxAffect=-1;
                auto blast=[&](int amount,int draws,int victims) {
                    auto rng=Scen->RandomNumber;
                    const int damage=left.total+right.total;
                    const int returned=firer.total;
                    const auto notified=probe->timing(27),accepted=probe->timing(28);
                    Explosion_Damage(at,amount,&firer,&shared,false,&player);
                    for (int i=0;i<draws;++i) rng(0,INT_MAX-1);
                    CHECK(probe->timing(27)==notified+victims);
                    CHECK(probe->timing(28)==accepted+(draws ? victims : 0));
                    CHECK(rng.Diagnostic_State_Hash()==Scen->RandomNumber.Diagnostic_State_Hash());
                    CHECK(left.total+right.total==damage+victims*(amount+(draws ? 17 : 0)));
                    CHECK(firer.total==returned+victims*(draws ? 9 : 0));
                };
                blast(10,0,0);
                tile.OccupierPtr=&left;
                tile.BridgeOccupierPtr=&right;
                blast(10,3,2);
                blast(11,4,2);
                blast(12,2,2);
                blast(13,0,2);
                CHECK(probe->timing(29)==6 && probe->timing(30)==6);
                tile.OccupierPtr=tile.BridgeOccupierPtr=nullptr;
                std::puts("b108 per blast and target rolls OK");
            });
            RunCase([&] {
                BuildingTypeClass type("B_ORDERTYPE");
                type.MaxStrength=100;
                UnitTypeClass unit("B_PACK_UNIT");
                struct SaleSite final : TargetSite {
                    int retired=0;
                    int Refund_Amount() const override { return 37; }
                    int How_Many_Survivors() const override { return 0; }
                    void RegisterDestruction(TechnoClass*) override {}
                    bool Limbo() override { IsInLimbo=true; return true; }
                    void Delete_Me() override { ++retired; }
                } subject;
                TargetSite firer;
                place(subject); place(firer);
                firer.House=&player;
                subject.Class=&type;
                subject.HasBuildupData=true;
                subject.CurrentMission=MISSION_GUARD;
                WarheadTypeClass order("B_ORDER_TEST");
                order.SpreadFactor=.001f;
                order.MaxAffect=1;
                tile.OccupierPtr=&subject;
                auto send=[&](int amount,bool accepted) {
                    const auto ok=probe->timing(31),no=probe->timing(32);
                    const int hits=subject.hits;
                    Explosion_Damage(at,amount,&firer,&order,false,&player);
                    CHECK(subject.hits==hits+1);
                    if (probe->timing(31)!=ok+accepted || probe->timing(32)!=no+!accepted)
                        std::printf("order %d expected %d ok %u no %u current %d target %d type %d play %d\n",
                            amount,int(accepted),probe->timing(31)-ok,probe->timing(32)-no,
                            int(subject.CurrentMission),subject.TarCom==&firer,subject.TClass!=nullptr,subject.IsInPlayfield);
                    CHECK(probe->timing(31)==ok+accepted && probe->timing(32)==no+!accepted);
                };
                subject.DriverKilled=true;
                send(201,false);
                subject.DriverKilled=false;
                send(202,false);
                send(203,false);
                CHECK(subject.CurrentMission==MISSION_GUARD && !subject.TarCom);
                send(201,true);
                send(201,true);
                CHECK(subject.CurrentMission==MISSION_ATTACK && subject.TarCom==&firer &&
                    subject.SuspendedMission==MISSION_GUARD);
                CHECK(subject.Restore_Mission());
                CHECK(!subject.TarCom);
                subject.ArchiveTarget=&tile;
                type.IsUnsellable=true;
                send(204,false);
                send(206,false);
                CHECK(subject.ArchiveTarget==&tile);
                send(205,true);
                CHECK(!subject.ArchiveTarget && subject.CurrentMission==MISSION_DECONSTRUCTION);
                send(204,false);
                subject.CurrentMission=MISSION_GUARD;
                type.IsUnsellable=false;
                subject.IsGoingToBlow=true;
                send(204,false);
                subject.IsGoingToBlow=false;
                send(204,true);
                CHECK(!subject.ArchiveTarget && subject.CurrentMission==MISSION_DECONSTRUCTION);
                subject.CurrentMission=MISSION_GUARD;
                type.UndeploysInto=&unit;
                namespace Script=GameExtensions::MapActions;
                CHECK(subject.Can_Be_Undeployed() && subject.IsStrange());
                type.UndeploySellable=true;
                CHECK(type.CanSellUndeploy() && !subject.Can_Be_Undeployed());
                subject.ArchiveTarget=&tile;
                CHECK(subject.Can_Be_Undeployed());
                subject.ArchiveTarget=nullptr;
                type.IsUnsellable=true;
                CHECK(!type.CanSellUndeploy() && !subject.Can_Demolish() && subject.Can_Be_Undeployed());
                type.IsUnsellable=false;
                type.UndeploySellable=false;
                send(204,false);
                send(205,true);
                CHECK(!subject.ArchiveTarget && subject.Status==Script::SaleInitial && !subject.Can_Be_Undeployed());
                send(205,false);
                subject.Do_MISSION_DECONSTRUCTION();
                CHECK(subject.Status==Script::SaleHolding && !subject.Can_Be_Undeployed());
                subject.QueueMission(MISSION_GUARD,false);
                CHECK(!subject.Commence() && subject.Status==Script::SaleHolding);
                subject.Set_Mission(MISSION_GUARD);
                CHECK(!subject.Status && subject.Can_Be_Undeployed());
                type.IsUnsellable=true;
                send(204,false);
                send(205,true);
                CHECK(subject.Status==Script::SaleInitial && !subject.Can_Be_Undeployed());
                type.IsUnsellable=false;
                subject.Set_Mission(MISSION_GUARD);
                CHECK(!subject.Status && subject.Can_Be_Undeployed());
                type.IsConstructionYard=true;
                auto old=Session.Options.MCVRedeploy;
                Session.Options.MCVRedeploy=false;
                send(206,false);
                Session.Options.MCVRedeploy=old;
                type.IsConstructionYard=false;
                const auto rect=Map.LocalRect;
                Map.LocalRect=Rect(0,0,12,12);
                send(207,false);
                send(206,true);
                Map.LocalRect=rect;
                CHECK(subject.ArchiveTarget==&tile && subject.CurrentMission==MISSION_DECONSTRUCTION &&
                    subject.Status==GameExtensions::MapActions::PackInitial && subject.Can_Be_Undeployed());
                subject.ArchiveTarget=nullptr;
                const auto balance=computer.Credits;
                auto finish=[&](SaleSite& sold,int phase,int during) {
                    sold.CurrentMission=MISSION_DECONSTRUCTION;
                    sold.Status=phase;
                    sold.IsTethered=true;
                    sold.Do_MISSION_DECONSTRUCTION();
                    CHECK(sold.Status==phase && !sold.Can_Be_Undeployed() && !sold.retired);
                    sold.IsTethered=false;
                    sold.Do_MISSION_DECONSTRUCTION();
                    CHECK(sold.Status==during && !sold.Can_Be_Undeployed() && !sold.retired);
                    sold.IsReadyToCommence=true;
                    sold.Do_MISSION_DECONSTRUCTION();
                    CHECK(sold.retired==1);
                };
                SaleSite restored;
                place(restored);
                restored.Class=&type;
                restored.HasBuildupData=true;
                {
                    BuildingClass image;
                    image.Class=&type;
                    image.House=&computer;
                    image.Strength=100;
                    image.CurrentMission=MISSION_DECONSTRUCTION;
                    image.Status=Script::SaleHoldingPaid;
                    IStream* stream{};
                    SwizzleID hid{},tid{};
                    CHECK(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)) &&
                        SUCCEEDED(Swizzler.Fetch_Swizzle_ID(&computer,&hid)) &&
                        SUCCEEDED(Swizzler.Fetch_Swizzle_ID(&type,&tid)));
                    CHECK(SUCCEEDED(image.Save(stream,FALSE)) && SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)));
                    image.Status=0;
                    CHECK(SUCCEEDED(image.Load(stream)));
                    stream->Release();
                    CHECK(SUCCEEDED(Swizzler.Here_I_Am(hid,&computer)) &&
                        SUCCEEDED(Swizzler.Here_I_Am(tid,&type)) && SUCCEEDED(Swizzler.Reset()));
                    CHECK(image.Class==&type && image.House==&computer && image.CurrentMission==MISSION_DECONSTRUCTION &&
                        image.Status==Script::SaleHoldingPaid && !image.Can_Be_Undeployed());
                    finish(restored,image.Status,Script::SaleDuringPaid);
                    image.House=nullptr;
                    image.Class=nullptr;
                }
                CHECK(computer.Credits==balance);
                finish(subject,Script::SaleHolding,Script::SaleDuring);
                CHECK(computer.Credits==balance+37);
                computer.Credits=balance;
                tile.OccupierPtr=nullptr;
                std::puts("b125 hit sale vs pack, reassignment and prepaid restore OK");
            });
            RunCase([&] {
                SuperWeaponTypeClass swType("B_HIT_SUPER");
                CHECK(swType.HeapID==0);
                swType.Type=SUPER_FORCE_SHIELD;
                swType.SW.Radar=0;
                swType.SW.Outage=19;
                swType.SW.AffectsHouse=1; // isolate the outage test from other fixtures
                const bool wasShielded=actor.IsIronCurtained();
                swType.SW.Animation=swType.SW.Sound=swType.StartSound=swType.ActivationSound=-1;
                HouseClass source(&country);
                auto& sw=*source.SuperWeapon[swType.HeapID];
                sw.IsPresent=sw.IsReady=sw.IsSuspended=false;
                const auto local=Map.LocalRect;
                Map.LocalRect=Rect(0,0,12,12);
                BuildingTypeClass station("B_SUPER_SITE");
                station.MaxStrength=100;
                station.SuperWeapon=swType.HeapID;
                TargetSite receiver,launcher;
                place(receiver); place(launcher);
                launcher.House=&source;
                launcher.Class=&station;
                launcher.IsOn=true;
                launcher.CurrentMission=MISSION_GUARD;
                WarheadTypeClass trigger("B_SW_TEST"),blast("B_SW_BLAST");
                blast.SpreadFactor=.001f;
                blast.MaxAffect=1;
                WeaponTypeClass weapon("B_SW_WEAPON");
                weapon.Bullet=&projectile;
                weapon.WarheadPtr=&blast;
                Shot impact;
                impact.Construct(&projectile,&receiver,&launcher,211,&trigger,20,false);
                impact.IsActive=true;
                impact.PositionCoord=at;
                tile.OccupierPtr=&receiver;
                auto send=[&](int amount,int expect) {
                    const auto old=probe->timing(expect);
                    const int total=receiver.total;
                    impact.Strength=amount;
                    impact.Detonate(at);
                    if (probe->timing(expect)!=old+1)
                        std::printf("impact %d expected %d got %u %u %u %u %u %u %u %u\n",amount,expect,
                            probe->timing(33),probe->timing(34),probe->timing(35),probe->timing(36),
                            probe->timing(37),probe->timing(38),probe->timing(39),probe->timing(40));
                    CHECK(probe->timing(expect)==old+1);
                    return receiver.total-total-amount;
                };
                send(212,34);
                send(213,35);
                swType.SW.Amount=-100;
                source.Credits=0;
                send(211,36);
                swType.SW.Amount=0;
                CHECK(send(211,33)==31+32+33);
                CHECK(probe->timing(37)==3 && probe->timing(38)==1 && probe->timing(39)==1);
                CHECK(!sw.ShotsFired && !sw.IsPresent && !sw.IsReady && !sw.Firing && int(source.PowerBlackoutTimer)==19);
                CHECK(source.Buildings.Add(&launcher));
                swType.SW.MinRange=0;
                swType.SW.MaxRange=-1;
                send(211,33);
                CHECK(probe->timing(37)==7 && probe->timing(40)==4);
                launcher.IsInLimbo=true;
                send(211,33);
                launcher.IsInLimbo=false;
                CHECK(probe->timing(38)==2 && probe->timing(40)==4);
                CHECK(source.Buildings.Delete(&launcher));
                sw.IsPresent=sw.IsReady=sw.IsSuspended=true;
                send(212,41);
                sw.IsSuspended=false;
                source.Credits=100;
                swType.SW.Amount=-15;
                CHECK(probe->timing(43)==0);
                const int priorInit=ScenarioInit;
                ScenarioInit=0;
                send(212,33);
                ScenarioInit=priorInit;
                CHECK(source.Credits==85);
                CHECK(probe->timing(43)==1);
                CHECK(sw.ShotsFired==1 && !sw.IsReady && !sw.Firing);
                CHECK(actor.IsIronCurtained()==wasShielded);
                impact.TarCom=nullptr;
                tile.OccupierPtr=nullptr;
                Map.LocalRect=local;
                // This fixture tears down a temporary rules registry before
                // B_FEEDBACK reuses the same weapon slot in this scenario.
                CHECK(B::AssetCleanup()!=nullptr);
                B::AssetCleanup()();
                std::puts("b110 impact super and provider blast OK");
            });
            RunCase([&] {
                TargetSite receiver,firer;
                place(receiver); place(firer);
                firer.House=&player;
                WarheadTypeClass world("B_WORLD");
                world.SpreadFactor=.001f;
                world.MaxAffect=1;
                Shot impact;
                impact.Construct(&projectile,&receiver,&firer,42,&world,20,false);
                impact.IsActive=true;
                impact.PositionCoord=at;
                tile.OccupierPtr=&receiver;
                auto send=[&](int amount,int expected) {
                    const auto seen=probe->timing(44);
                    const auto prior=receiver.total;
                    impact.Strength=amount;
                    impact.Detonate(at);
                    CHECK(probe->timing(44)==seen+1);
                    CHECK(receiver.total-prior==expected && impact.TarCom==&receiver);
                };
                impact.DamageMultiplier=128;
                send(42,21);
                impact.DamageMultiplier=256;
                send(22,22);
                send(23,0);
                send(24,24);
                send(25,0);
                impact.TarCom=nullptr;
                tile.OccupierPtr=nullptr;
                std::puts("b111 world area full empty invalid expired OK");
            });
            RunCase([&] {
                TargetSite subject,carrier,replacement;
                place(subject); place(carrier); place(replacement);
                carrier.House=replacement.House=&player;
                subject.CurrentMission=MISSION_GUARD;
                WarheadTypeClass pair("B_PAIR");
                pair.SpreadFactor=.001f;
                pair.MaxAffect=1;
                tile.OccupierPtr=&subject;
                auto tick=[&](TargetSite& from,int request,int expected) {
                    const auto before=probe->timing(expected);
                    ++Frame;
                    Explosion_Damage(at,request,&from,&pair,false,&player);
                    { N::Engine::SimulationBatch batch; M::Tick(); }
                    if (probe->timing(expected)!=before+1)
                        std::printf("pair %d want %d write %u state %u denied %u got %u %u %u %u\n",
                            request,expected,probe->timing(48),probe->timing(49),probe->timing(50),
                            probe->timing(51),probe->timing(52),probe->timing(53),probe->timing(54));
                    CHECK(probe->timing(expected)==before+1);
                };
                tick(carrier,51,51);
                CHECK(subject.CurrentMission==MISSION_ATTACK && subject.TarCom==&carrier);
                const auto repeats=probe->timing(160);
                subject.Assign_Target(&carrier);
                CHECK(subject.TarCom==&carrier && probe->timing(160)==repeats+1 && probe->timing(48)==1);
                tick(carrier,51,52);
                CHECK(probe->timing(48)==1);
                tick(carrier,52,53);
                CHECK(!subject.TarCom);
                tick(carrier,51,51);
                subject.Assign_Target(&replacement);
                tick(carrier,52,54);
                CHECK(subject.TarCom==&replacement);
                subject.IsInTransport=true;
                tick(carrier,51,52);
                subject.IsInTransport=false;
                tick(carrier,51,51);
                tick(replacement,51,51);
                CHECK(subject.TarCom==&replacement);
                tick(replacement,52,53);
                CHECK(!subject.TarCom && probe->timing(49)==9 && probe->timing(50)==9);
                tile.OccupierPtr=nullptr;
                std::puts("b113 paired override release and retarget OK");
            });
            RunCase([&] {
                struct Hull final : UnitClass {
                    int mounted=0;
                    void ReceiveGunner(FootClass* member) override { mounted=member->Fetch_ID(); }
                    ResultType Take_Damage(int&,int,const WarheadTypeClass*,TechnoClass*,bool,bool,HouseClass*) override {
                        return RESULT_LIGHT;
                    }
                    ~Hull() override { IsDown=false; IsInLimbo=true; House=nullptr; Class=nullptr; }
                };
                struct Rider final : UnitClass {
                    int total=0;
                    bool credited=false,evictNext=false;
                    ResultType Take_Damage(int& damage,int distance,const WarheadTypeClass*,TechnoClass* source,
                        bool forced,bool noCrew,HouseClass* owner) override {
                        total+=damage;
                        if (!noCrew || !source || !owner || source->House!=owner || distance)
                            std::printf("passenger args noCrew=%d source=%d owner=%d distance=%d\n",int(noCrew),!!source,!!owner,distance);
                        credited=noCrew && source && owner && source->House==owner && distance==0;
                        if (evictNext && Next) Transporter->Cargo.Detach(static_cast<FootClass*>(Next));
                        if (!forced) return RESULT_LIGHT;
                        Transporter->Cargo.Detach(this);
                        Transporter=nullptr;
                        Strength=0;
                        return RESULT_DESTROYED;
                    }
                    ~Rider() override { Transporter=nullptr; IsInTransport=false; House=nullptr; Class=nullptr; }
                };
                UnitTypeClass type("B_LOAD"),seat("B_SEAT_UNIT");
                type.MaxStrength=seat.MaxStrength=100;
                type.Gunner=true;
                Hull hull;
                Rider first,second;
                hull.Class=&type;
                hull.House=&computer;
                hull.Position=at;
                hull.IsDown=hull.IsActive=true;
                hull.IsInLimbo=false;
                hull.Strength=100;
                for (auto* rider : {&first,&second}) {
                    rider->Class=&seat;
                    rider->House=&computer;
                    rider->IsActive=rider->IsInLimbo=rider->IsInTransport=true;
                    rider->Strength=90;
                    rider->Transporter=&hull;
                    hull.Cargo.Attach(rider);
                }
                TargetSite source;
                place(source);
                source.House=&player;
                WarheadTypeClass seats("B_SEATS");
                seats.SpreadFactor=.001f;
                seats.MaxAffect=1;
                tile.OccupierPtr=&hull;
                auto send=[&](int damage) {
                    const auto before=probe->timing(55),copies=probe->timing(57);
                    Explosion_Damage(at,damage,&source,&seats,false,&player);
                    CHECK(probe->timing(55)>before && probe->timing(57)==copies+1);
                };
                send(61);
                CHECK(!first.total && !second.total);
                send(62);
                CHECK(first.total==7 && first.credited && !second.total);
                auto rng=Scen->RandomNumber;
                send(63);
                for (int i=0;i<3;++i) rng(0,INT_MAX-1);
                CHECK(probe->timing(56)==1 && rng.Diagnostic_State_Hash()==Scen->RandomNumber.Diagnostic_State_Hash());
                CHECK(first.total==14 && second.total==7 && second.credited);
                send(64);
                CHECK(first.total==114 && second.total==7 && hull.Cargo.How_Many()==1 &&
                    hull.mounted==second.Fetch_ID() && !probe->timing(58));
                send(65);
                CHECK(second.total==107 && !hull.Cargo.How_Many() && probe->timing(58)==1);
                type.Gunner=false;
                Actor real;
                real.Class=&seat;
                real.House=&computer;
                real.Strength=90;
                real.IsInTransport=real.IsInLimbo=real.IsActive=true;
                real.Transporter=&hull;
                GameExtensions::Shield::Sample phantom{};
                CHECK(!GameExtensions::Shield::Read(real,phantom));
                auto* travel=new TunnelLocomotionClass;
                real.Locomotion=travel;
                CHECK(SUCCEEDED(travel->Link_To_Object(&real)));
                hull.Cargo.Attach(&real);
                const int limit=rules.MaxDamage;
                rules.MaxDamage=500;
                seats.Modifier[seat.Armor]=1.;
                seats.AffectsAllies=true;
                send(60);
                // The signed-armor peer intentionally maps this hit to -4.
                CHECK(real.Strength==94 && hull.Cargo.How_Many()==1);
                send(59); // 15 is the peer's native positive control.
                rules.MaxDamage=limit;
                std::printf("real seat strength=%d in=%d host=%d seated=%d\n",real.Strength,
                    int(real.IsInLimbo),int(real.Transporter==&hull),int(hull.Cargo.Attached_Object()==&real));
                CHECK(real.Strength==79 && real.IsInLimbo &&
                    real.Transporter==&hull && hull.Cargo.Attached_Object()==&real);
                CHECK(hull.Cargo.Detach_Object()==&real);
                real.Transporter=nullptr;
                real.IsInTransport=false;
                Rider third,fourth;
                for (auto* rider : {&third,&fourth}) {
                    rider->Class=&seat;
                    rider->House=&computer;
                    rider->IsActive=rider->IsInLimbo=rider->IsInTransport=true;
                    rider->Strength=90;
                    rider->Transporter=&hull;
                    hull.Cargo.Attach(rider);
                }
                fourth.evictNext=true;
                send(60);
                CHECK(fourth.total==7 && !third.total && third.Transporter==&hull &&
                    hull.Cargo.How_Many()==1 && hull.Cargo.Detach_Object()==&fourth);
                tile.OccupierPtr=nullptr;
                std::puts("b114 seat snapshot damage force gunner and empty OK");
            });
            WarheadTypeClass merged("B_MERGED"),single("B_SINGLE");
            merged.SpreadFactor=.001f;
            merged.PercentAtMax=1.f;
            merged.MaxAffect=-1;
            CHECK(!tile.OccupierPtr && !tile.BridgeOccupierPtr);
            tile.OccupierPtr=tile.BridgeOccupierPtr=&block;
            CHECK(Explosion_Damage(at,10,&actor,&merged,false,&player)==0 &&
                block.hits==1 && block.total==20 && !block.lastDistance);
            CHECK(probe->timing(0)==1);
            merged.MaxAffect=1;
            CHECK(Explosion_Damage(at,10,&actor,&merged,false,&player)==0 &&
                block.hits==2 && block.total==30);
            CHECK(probe->timing(0)==2);
            WarheadTypeClass multi("B_MULTI");
            multi.SpreadFactor=.001f;
            multi.MaxAffect=-1;
            CHECK(Explosion_Damage(at,10,&actor,&multi,false,&player)==0 && block.hits==4 &&
                block.total==50 && probe->timing(3)==1);
            block.hits-=2;
            block.total-=20;
            RunCase([&] {
                TargetSite recycled;
                place(recycled);
                const int id=recycled.Fetch_ID();
                YR::ECS::AreaHits hits;
                hits.Add(&recycled,0,1,true);
                CHECK(hits[0].identity.registration && hits.FirstPulse(hits[0]));
                CHECK(TargetTracker.Remove_Index(id) && TargetTracker.Add_Index(id,&recycled));
                hits.Add(&recycled,128,1,true);
                CHECK(hits.Count()==2 && !hits[0].LiveTarget() && hits[1].LiveTarget()==&recycled);
                hits.MergeBuildings(256,0.);
                CHECK(hits.MergedDamage(&recycled,40)==20 && hits.LastCurtain(&recycled,1));
                CHECK(hits.FirstPulse(hits[1]) && !hits.FirstPulse(hits[1]));

                // A nearer cell evicts the later equal-distance entry.
                // One-shot effects start at the first accepted record.
                YR::ECS::AreaHits footprint;
                footprint.Add(&recycled,64,2,true);
                footprint.Add(&other,0,2,true);
                footprint.Add(&recycled,64,2,true);
                footprint.Add(&recycled,32,2,true);
                CHECK(footprint.Count()==4 && !footprint[2].LiveTarget() &&
                    footprint[0].LiveTarget()==&recycled && footprint.LastCurtain(&recycled,3));
                CHECK(footprint.FirstPulse(footprint[0]) && footprint.FirstPulse(footprint[1]) &&
                    !footprint.FirstPulse(footprint[3]));
                std::puts("E8 area hit registration reuse, footprint eviction and pulse ownership OK");
            });
            AreaDamage::Hits capped;
            capped.Add(&block,240,2,true);
            capped.Add(&other,256,2,true);
            capped.Add(&block,128,2,true);
            capped.Add(&block,0,2,true);
            capped.MergeBuildings(256,0.);
            CHECK(!capped[0].Target && capped[1].Target==&other && capped[2].Target==&block &&
                !capped[3].Target && capped.LastCurtain(&block,2));
            CHECK(capped.MergedDamage(&block,40)==60 && capped.MergedDamage(&other,-20)==-1);
            CHECK(capped.MergedDamage(&block,INT_MAX)==INT_MAX && capped.MergedDamage(&block,INT_MIN)==INT_MIN);
            tile.OccupierPtr=&other;
            tile.BridgeOccupierPtr=nullptr;
            CHECK(B::BlastMode(YR_B_POLICY_DIRECT,single,&actor,&player,&block,{},73)==-1);
            CHECK(B::BlastMode(YR_B_POLICY_DIRECT,merged,&actor,&player,&block,{},5)==-1);
            Shot direct;
            direct.Construct(&projectile,&block,&actor,11,&single,20,false);
            direct.IsActive=true;
            direct.PositionCoord=at;
            const auto liveLinks=probe->timing(172);
            CHECK(direct.IsInLimbo);
            direct.Detonate(at);
            CHECK(probe->timing(172)==liveLinks);
            CHECK(block.hits==3 && block.total==41 && !other.hits);
            block.Position.X+=4096;
            direct.Detonate(at);
            CHECK(block.hits==3 && !other.hits);
            block.Position=at;
            block.IsInLimbo=true;
            direct.Detonate(at);
            CHECK(block.hits==3 && !other.hits);
            block.IsInLimbo=false;
            direct.TarCom=nullptr;
            direct.Detonate(at);
            CHECK(probe->timing(1)==1);
            CHECK(block.hits==3 && !other.hits);
            tile.OccupierPtr=nullptr;
            RunCase([&] {
                struct Garrison final : InfantryClass {
                    int taken=0;
                    HouseClass* credit=nullptr;
                    TechnoClass* attacker=nullptr;
                    BuildingClass* retire=nullptr;
                    ResultType Take_Damage(int& amount,int,const WarheadTypeClass*,TechnoClass* source,
                                           bool,bool,HouseClass* house) override {
                        taken+=amount;
                        credit=house;
                        attacker=source;
                        if (retire) {
                            retire->IsInLimbo=true;
                            return RESULT_DESTROYED;
                        }
                        return RESULT_LIGHT;
                    }
                    ~Garrison() override { IsInLimbo=true; Class=nullptr; House=nullptr; }
                } guard;
                guard.Strength=100;
                TargetSite fort;
                place(fort);
                const auto oldGame=GameActive;
                GameActive=true;
                const auto oldFort=site.Fort;
                site.Fort.PassThrough=1.f;
                site.Fort.FatalRate=0.f;
                site.Fort.Multiplier=1.5f;
                fort.Occupants.Add(&guard);
                tile.OccupierPtr=&fort;
                CHECK(tile.Cell_Building()==&fort);
                WarheadTypeClass wh("E8_ROUTING");
                wh.SpreadFactor=.001f;
                wh.MaxAffect=1;
                Shot round;
                round.Construct(&projectile,&fort,&actor,11,&wh,20,false);
                round.IsActive=true;
                round.PositionCoord=at;
                round.DamageMultiplier=384;
                probe->pulse(53009,0,nullptr);
                round.Detonate(at);
                CHECK(fort.hits==1 && fort.total==16 && fort.credit==-1 &&
                    fort.firer==actor.Fetch_ID() && !guard.taken);
                fort.Position.X+=4096;
                round.Detonate(at);
                CHECK(fort.hits==1 && !guard.taken); // direct miss, no fallback
                fort.Position=at;
                probe->pulse(53009,1,nullptr);
                round.Detonate(at);
                CHECK(fort.hits==1 && guard.taken==24 && !guard.credit && guard.attacker==&actor);
                TargetSite adjacent;
                place(adjacent);
                tile.OccupierPtr=&adjacent;
                round.Detonate(at);
                CHECK(guard.taken==24 && !adjacent.airborne && adjacent.hits==1 && adjacent.total==16);
                tile.OccupierPtr=&fort;
                guard.retire=&fort;
                round.Detonate(at);
                CHECK(guard.taken==48 && fort.IsInLimbo && fort.Occupants.Count()==1 && fort.hits==1);
                fort.Occupants.Delete_All();
                tile.OccupierPtr=nullptr;
                site.Fort=oldFort;
                GameActive=oldGame;
                probe->pulse(0,0,nullptr);
                std::puts("E8 native impact attribution, direct miss, garrison retirement and area dispatch OK");
            });
            RunCase([&] {
                TargetSite defender;
                place(defender);
                defender.CurrentMission=MISSION_GUARD;
                defender.MissionQueue=MISSION_NONE;
                BulletTypeClass replacement("B_REPLACED");
                WarheadTypeClass revised("B_NEW_WH");
                WeaponTypeClass anti("B_DEFENSE"),rewrite("B_REWRITE");
                anti.Bullet=&projectile;
                anti.WarheadPtr=&single;
                rewrite.Bullet=&replacement;
                rewrite.WarheadPtr=&revised;
                rewrite.MaxSpeed=MPHType(33);
                Shot incoming,interceptor;
                incoming.Construct(&projectile,&tile,&actor,17,&single,20,false);
                incoming.IsActive=true;
                const int airCount=DisplayClass::Layer[LAYER_AIR].Count();
                CHECK(incoming.Unlimbo(Coord(tile.CellID,128),TVelocity3D<double>(20.,0.,0.)));
                interceptor.Construct(&projectile,&incoming,&defender,81,&single,20,false);
                interceptor.IsActive=true;
                interceptor.Set_Weapon_Type(&anti);
                interceptor.PositionCoord=at;
                interceptor.Detonate(at);
                ++Frame;
                { N::Engine::SimulationBatch batch; M::Tick(); }
                CHECK(probe->timing(62)==1 && probe->timing(63)==1);
                CHECK(probe->timing(64)==1 && !defender.TarCom && incoming.Strength==17);
                interceptor.Strength=82;
                interceptor.Detonate(at);
                CHECK(incoming.Strength==26 && incoming.Class==&projectile && incoming.MaxSpeed==20 &&
                    incoming.Warhead==&revised && incoming.WeaponType==&rewrite);
                interceptor.Strength=83;
                interceptor.Detonate(at);
                CHECK(incoming.Strength==67 && incoming.Class==&replacement && incoming.MaxSpeed==33 &&
                    incoming.TarCom==&tile && incoming.Firing_Unit()==&actor);
                interceptor.Strength=84;
                CHECK(!B::InterceptContact(interceptor,incoming,{at.X,at.Y,at.Z}).value);
                interceptor.Strength=81;
                interceptor.Detonate(at);
                // Manual limbo bypasses normal display removal. Do not leave a
                // stack projectile in the layer enumerated by later hotkeys.
                Map.Remove(&incoming);
                CHECK(DisplayClass::Layer[LAYER_AIR].Count()==airCount);
                incoming.IsInLimbo=true;
                ++Frame;
                { N::Engine::SimulationBatch batch; M::Tick(); }
                CHECK(probe->timing(65)==1 && !defender.TarCom);
                interceptor.TarCom=nullptr;
                WarheadTypeClass ring("B_INTERCEPT_RADIUS");
                ring.SpreadFactor=1.f;
                interceptor.Warhead=&ring;
                WeaponTypeClass tracked("B_FIELD_TARGET");
                tracked.Bullet=&projectile;
                tracked.WarheadPtr=&single;
                Shot left,right;
                auto track=[&](Shot& p,int damage) {
                    p.Construct(&projectile,&tile,&actor,damage,&single,20,false);
                    p.Set_Weapon_Type(&tracked);
                    p.IsActive=true;
                    CHECK(p.Unlimbo(Coord(tile.CellID,128),TVelocity3D<double>(20.,0.,0.)));
                    p.SpawnNextAnim=false;
                    p.PositionCoord=at;
                };
                track(left,45);
                track(right,46);
#include "yrpp_b3_p5_link.inc"
                const auto contactCount=probe->timing(62);
                for (int invalid : {85,86}) {
                    interceptor.Strength=invalid;
                    CHECK(B::InterceptArea(interceptor,{at.X,at.Y,at.Z},
                        [](BulletClass*,const YR_BReplyV1&){return true;})==-1);
                }
                CHECK(probe->timing(62)==contactCount && probe->timing(66)==2);
                interceptor.Strength=87;
                right.PositionCoord=Coord(at.X,at.Y,at.Z+257);
                interceptor.Detonate(at);
                CHECK(left.Strength==67 && right.Strength==46 && probe->timing(62)==contactCount+1);
                right.PositionCoord=Coord(at.X,at.Y,at.Z+256);
                interceptor.Detonate(at);
                CHECK(left.Class==&replacement && right.Class==&replacement && right.Strength==67 &&
                    probe->timing(62)==contactCount+3);
                std::puts("b116 guarded acquisition and projectile rewrite OK");
            });
            RunCase([&] {
                auto cellAmbient=[&] {
                    int intensity=0x10000,ambient=0,brightness=1000,ground=1000,deck=1000,r=0,g=0,b=0;
                    tile.Init_Light(intensity,ambient,brightness,ground,deck,r,g,b);
                    return ambient;
                };
                const int nativeLight=cellAmbient();
                WarheadTypeClass field("B_RAD_WH");
                field.SpreadFactor=1.f;
                WeaponTypeClass alpha("B_RAD_A"),beta("B_RAD_B");
                alpha.WarheadPtr=beta.WarheadPtr=&field;
                alpha.Bullet=beta.Bullet=&projectile;
                alpha.RadLevel=14;
                beta.RadLevel=28;
                Shot emitter;
                emitter.Construct(&projectile,nullptr,&actor,1,&field,20,false);
                emitter.IsActive=true;
                emitter.PositionCoord=at;
                emitter.Set_Weapon_Type(&alpha);
                const bool immune=site.ImmuneToRadiation;
                const int delay=rules.RadApplicationDelay;
                rules.RadApplicationDelay=11;
                site.ImmuneToRadiation=false;
                tile.OccupierPtr=&other;
                CHECK(!B::FieldEmit(emitter,{at.X,at.Y,at.Z},1,77) &&
                    !B::FieldEmit(emitter,{at.X,at.Y,at.Z},-1,14));
                emitter.Detonate(at);
                emitter.Set_Weapon_Type(&beta);
                site.ImmuneToRadiation=true;
                emitter.Detonate(at);
                CHECK(!tile.Get_Rad_Site() && probe->timing(59)==2);
                CHECK(probe->timing(60)==2 && probe->timing(61)==2);
                site.ImmuneToRadiation=false;
                CHECK(B::FieldLevel(actor,alpha,-1)==4 && B::FieldLevel(actor,beta,13)==-1);
                CHECK(B::FieldLevel(actor,beta,71)==71);
                CHECK(cellAmbient()==nativeLight+60);
                {
                    InfantryTypeClass profile("B_RAD_DEPLOY");
                    profile.DeployFire=true;
                    profile.IsDesolator=true;
                    profile.UndeployDelay=-1;
                    profile.Weapons[1].Weapon=&alpha;
                    Trooper soldier;
                    soldier.Class=&profile;
                    soldier.House=&player;
                    soldier.IsInLimbo=false;
                    soldier.IsActive=true;
                    soldier.Strength=100;
                    soldier.CurrentMission=MISSION_GUARD;
                    soldier.Position=at;
                    soldier.Doing=DoType(0x1b);
                    soldier.Update_Deployed_Attack();
                    CHECK(!soldier.calls && !soldier.TarCom);
                    profile.Weapons[1].Weapon=&beta;
                    soldier.Update_Deployed_Attack();
                    CHECK(soldier.calls==1 && !soldier.TarCom);
                    profile.Weapons[1].Weapon=nullptr;
                }
                int ambient=10,red=80,green=90,blue=100;
                auto light=[&](int z) { return B::FieldLight({at.X,at.Y,z},ambient,red,green,blue); };
                CHECK(!light(1) && !light(2) && ambient==10 && red==80 && green==90 && blue==100);
                blue=INT32_MAX;
                CHECK(!light(0) && ambient==10 && red==80 && green==90 && blue==INT32_MAX);
                blue=100;
                CHECK(light(0) && ambient==70 && red==70 && green==110 && blue==130);
                auto settle=[&](unsigned counter) {
                    const auto priorValidation=probe->timing(84),prior=probe->timing(counter);
                    const int beforeHits=other.hits,beforeTotal=other.total;
                    ++Frame;
                    { N::Engine::SimulationBatch batch; M::Tick(); }
                    CHECK(probe->timing(84)==priorValidation+1);
                    CHECK(probe->timing(counter)==prior+1);
                    // The emitter's own impact precedes Tick. Only count the
                    // independently scheduled contribution in this interval.
                    CHECK(other.hits-beforeHits==(counter==85 ? 1 : 0));
                    CHECK(other.total-beforeTotal==(counter==85 ? 17 : 0));
                };
                auto queueField=[&](int level=14) {
                    alpha.RadLevel=level;
                    emitter.Set_Weapon_Type(&alpha);
                    emitter.Detonate(at);
                };
                settle(85);
                CHECK(probe->timing(90)==1 && cellAmbient()==nativeLight);
                CHECK(!light(0) && other.lastDistance==0 &&
                    other.crewExcluded && !other.bypass && other.credit==player.Fetch_ID() &&
                    other.firer==actor.Fetch_ID());
                queueField();
                site.ImmuneToRadiation=true;
                settle(87);
                site.ImmuneToRadiation=false;
                queueField();
                other.airborne=true;
                settle(87);
                other.airborne=false;
                queueField();
                tile.OccupierPtr=nullptr;
                settle(86);
                tile.OccupierPtr=&other;
                queueField();
                other.House=&player;
                settle(86);
                other.House=&computer;
                queueField();
                actor.House=&computer;
                settle(85);
                actor.House=&player;
                CHECK(other.credit==player.Fetch_ID() && other.firer==-1);
                queueField();
                actor.IsInLimbo=true;
                settle(85);
                actor.IsInLimbo=false;
                CHECK(other.credit==player.Fetch_ID() && other.firer==-1);
                queueField(33);
                settle(85);
                CHECK(other.credit==player.Fetch_ID() && other.firer==-1);
                queueField(34);
                settle(85);
                CHECK(other.credit==-1 && other.firer==-1);
                field.SpreadFactor=.001f;
                field.MaxAffect=1;
                queueField(31);
                settle(85);
                CHECK(other.credit==player.Fetch_ID() && other.firer==actor.Fetch_ID());
                queueField(32);
                actor.IsInLimbo=true;
                settle(85);
                actor.IsInLimbo=false;
                CHECK(other.credit==player.Fetch_ID() && other.firer==-1);
                std::puts("b122 emission, field settlement and bounded field queries OK");
                tile.OccupierPtr=nullptr;
                site.ImmuneToRadiation=immune;
                rules.RadApplicationDelay=delay;
                std::puts("b115 typed emission and tile membership OK");
            });
            RunCase([&] {
                WeaponTypeClass feedback("B_FEEDBACK");
                feedback.Bullet=&projectile;
                feedback.WarheadPtr=&single;
                direct.TarCom=&block;
                direct.Strength=37;
                const auto pointBefore=block.total;
                direct.Detonate(at);
                CHECK(block.total==pointBefore+37+17 && probe->timing(29)==7 && probe->timing(30)==6);
                direct.Strength=122;
                direct.Detonate(at);
                CHECK(probe->timing(7)==1 && !probe->timing(8));
                direct.Strength=123;
                direct.Detonate(at);
                CHECK(probe->timing(7)==2 && probe->timing(8)==1 && !probe->timing(9));
                direct.Strength=121;
                const int before=block.total;
                direct.Detonate(at);
                CHECK(probe->timing(7)==3 && probe->timing(8)==2);
                CHECK(probe->timing(9)==1 && probe->timing(10)==1 && probe->timing(11)==1 && probe->timing(12)==1);
                CHECK(block.total==before+121+124+124);
                direct.TarCom=nullptr;
                WarheadTypeClass quiet("B_QUIET_HIT"),ai("B_AI_ONLY"),lethal("B_KILL_TEST");
                WeaponTypeClass bad("B_BAD_STRUCTURE");
                CHECK(B::AutoStructure(actor,block,&feedback)==int(player.Is_Human_Player()));
                CHECK(B::AutoStructure(block,other,&feedback)==int(computer.Is_Human_Player()));
                CHECK(B::AutoStructure(actor,block,&bad)==-1 && B::AutoStructure(actor,block,nullptr)==-1);
                CHECK(!B::Provokes(YR_B_RESPONSE_TAG,actor,&block,&quiet));
                CHECK(!B::Provokes(YR_B_RESPONSE_BASE,actor,&block,&quiet));
                CHECK(!B::Provokes(YR_B_RESPONSE_ALERT,actor,&block,&quiet));
                CHECK(B::Provokes(YR_B_RESPONSE_ALERT,block,&actor,&ai));
                CHECK(B::Provokes(YR_B_RESPONSE_RETALIATE,block,&actor,&ai)==computer.Is_Human_Player());
                CHECK(B::Provokes(YR_B_RESPONSE_RETALIATE,actor,&block,&ai)==player.Is_Human_Player());
                const bool allowed=site.CanRetaliate;
                site.CanRetaliate=true;
                const auto responseChecks=probe->timing(18);
                CHECK(!block.Is_Allowed_To_Retaliate(&actor,&quiet) && probe->timing(18)==responseChecks+1);
                site.CanRetaliate=allowed;
                std::puts("b104 retaliation gates OK");
                auto victim=[&](TechnoClass* source,int hp) {
                    Actor recipient;
                    auto* move=new TunnelLocomotionClass;
                    recipient.Class=&type;
                    recipient.House=&computer;
                    recipient.IsActive=true;
                    recipient.IsInLimbo=false;
                    recipient.Position=at;
                    recipient.Locomotion=move;
                    CHECK(SUCCEEDED(move->Link_To_Object(&recipient)));
                    recipient.Strength=hp;
                    recipient.CurrentMission=MISSION_SLEEP;
                    int value=14;
                    const auto result=recipient.TechnoClass::Take_Damage(value,0,&lethal,source,true,true,&player);
                    CHECK(hp>15 ? result!=RESULT_DESTROYED && recipient.Strength<hp : result==RESULT_DESTROYED);
                };
                const int limit=rules.MaxDamage;
                rules.MaxDamage=500;
                victim(&block,100);
                CHECK(probe->timing(15)==1 && probe->timing(17)==1);
                victim(&actor,5);
                CHECK(probe->timing(14)==1 && probe->timing(17)==2);
                victim(nullptr,5);
                CHECK(probe->timing(16)==1 && probe->timing(17)==3);
                rules.MaxDamage=limit;
                std::puts("b104 hit and kill triggers OK");
                RunCase([&] {
                    AircraftTypeClass model("B_RUN");
                    WeaponTypeClass weapon("B_STRAFING");
                    weapon.Bullet=&projectile;
                    weapon.WarheadPtr=&single;
                    weapon.Burst=1;
                    model.Weapons[0].Weapon=&weapon;
                    struct Pass final : AircraftClass {
                        int side=-1;
                        int What_Weapon_Should_I_Use(AbstractClass*) const override { return 0; }
                        FireErrorType Can_Fire(AbstractClass*,int,bool) const override { return FIRE_OK; }
                        void Assign_Destination(AbstractClass* next,bool) override { NavCom=next; }
                        bool accept=true;
                        BulletClass* shot=nullptr;
                        BulletClass* Fire_At(AbstractClass*,int slot) override {
                            side=B::MuzzleStep(*this,slot,BurstIndex);
                            return accept ? shot : nullptr;
                        }
                        void Assign_Target(AbstractClass* target) override { TarCom=target; }
                        ~Pass() override { NavCom=TarCom=nullptr; IsInLimbo=true; Class=nullptr; House=nullptr; }
                    } aircraft;
                    aircraft.Class=&model;
                    aircraft.House=&player;
                    aircraft.Strength=100;
                    aircraft.Position=at;
                    aircraft.CurrentMission=MISSION_ATTACK;
                    aircraft.IsActive=true;
                    aircraft.IsInLimbo=false;
                    aircraft.TarCom=&block;
                    aircraft.shot=&direct;
                    aircraft.Ammo=4;
                    B::AirRun pass;
                    CHECK(!pass.Prepare(aircraft,127,YR_B_RUN_FIRST));
                    aircraft.Status=98;
                    CHECK(!pass.Prepare(aircraft,0,YR_B_RUN_FIRST));
                    aircraft.Status=97;
                    CHECK(!pass.Prepare(aircraft,0,YR_B_RUN_FIRST));
                    aircraft.Status=3;
                    CHECK(pass.Prepare(aircraft,0,YR_B_RUN_FIRST)==1 && pass.delay==21);
                    block.House=&player;
                    CHECK(!pass.Fire(aircraft));
                    block.House=&computer;
                    CHECK(!pass.Prepare(aircraft,0,YR_B_RUN_FIRST) && pass.Fire(aircraft) && !pass.Fire(aircraft));
                    CHECK(pass.Finish(true) && !pass.Finish(true) && aircraft.Ammo==3 && aircraft.side==0);
                    CHECK(aircraft.TarCom==&tile && probe->timing(115)==1);
                    CHECK(pass.Prepare(aircraft,0,YR_B_RUN_NEXT)==1 && pass.Fire(aircraft));
                    CHECK(aircraft.side==5 && B::MuzzleStep(aircraft,0,13)==13);
                    CHECK(pass.Finish(true) && aircraft.Ammo==2 && probe->timing(115)==2);
                    aircraft.accept=false;
                    CHECK(pass.Prepare(aircraft,0,YR_B_RUN_NEXT)==1 && !pass.Fire(aircraft));
                    CHECK(pass.Finish(false) && aircraft.Ammo==2 && probe->timing(116)==1);
                    aircraft.accept=true;
                    weapon.Burst=2;
                    CHECK(pass.Prepare(aircraft,0,YR_B_RUN_NEXT)==1 && !(pass.event.data.run.flags&YR_B_RUN_ALTERNATE));
                    aircraft.House=&computer;
                    CHECK(!pass.Fire(aircraft) && !pass.Finish(false) && aircraft.Ammo==2);
                    aircraft.House=&player;
                    aircraft.CurrentMission=MISSION_SPYPLANE_APPROACH;
                    CHECK(pass.Prepare(aircraft,0,YR_B_RUN_SPY_ENTER)==1 && !pass.Fire(aircraft) && pass.Finish(true));
                    aircraft.CurrentMission=MISSION_SPYPLANE_OVERFLY;
                    CHECK(pass.Prepare(aircraft,0,YR_B_RUN_SPY_EXIT)==2 && !pass.active && aircraft.Ammo==2);
                    CHECK(probe->timing(115)==3 && probe->timing(116)==2);
                    aircraft.CurrentMission=MISSION_ATTACK;
                    aircraft.TarCom=&block;
                    CHECK(pass.Prepare(aircraft,0,YR_B_RUN_NEXT)==1);
                    block.IsInLimbo=true;
                    CHECK(!pass.Fire(aircraft) && pass.Finish(true) && aircraft.Ammo==2);
                    block.IsInLimbo=false;
                    CHECK(pass.Prepare(aircraft,0,YR_B_RUN_NEXT)==1);
                    aircraft.CurrentMission=MISSION_MOVE;
                    CHECK(!pass.Fire(aircraft) && !pass.Finish(true) && aircraft.Ammo==2);
                    aircraft.CurrentMission=MISSION_ATTACK;
                    CHECK(pass.Prepare(aircraft,0,YR_B_RUN_NEXT)==1);
                    CHECK(pass.Fire(aircraft) && pass.Fire(aircraft) && !pass.Fire(aircraft));
                    CHECK(pass.Finish(false) && !pass.Finish(true) && aircraft.Ammo==1);
                    CHECK(probe->timing(115)==4 && probe->timing(116)==4);
                    weapon.Burst=1;
                    weapon.ROF=7;
                    aircraft.Ammo=3;
                    aircraft.Status=4;
                    CHECK(aircraft.Is_Strafe());
                    CHECK(aircraft.Do_MISSION_ATTACK()==7 && aircraft.Status==6 && aircraft.Ammo==2);
                    CHECK(aircraft.Do_MISSION_ATTACK()==21 && aircraft.Status==3 && aircraft.Ammo==1);
                    CHECK(aircraft.side==5 && probe->timing(115)==6 && !aircraft.IsToSpendAmmo);
                    aircraft.NavCom=&tile;
                    aircraft.CurrentMission=MISSION_SPYPLANE_OVERFLY;
                    weapon.Range=2048;
                    CHECK(aircraft.Do_MISSION_SPYPLANE_OVERFLY()==3 && probe->timing(115)==6);
                    model.Weapons[0].Weapon=nullptr;
                    std::puts("b139 strafe turns, alternate muzzle, finite ammo, capture and spy receipt OK");
                });
                int retiredWeapon=-1;
                RunCase([&] {
                    UnitTypeClass march("B_ROUTE");
                    BuildingTypeClass depot("B_ROUTE_DEPOT");
                    WeaponTypeClass rifle("B_ROUTE_RIFLE");
                    retiredWeapon=rifle.Fetch_ID();
                    const int activeSlot=B::Operations()->asset(N::Scenario().generation,YR_TYPE_WEAPON,"B_ROUTE_RIFLE",-1);
                    CHECK(activeSlot>=0 && Weapons[activeSlot]==&rifle);
                    rifle.Bullet=&projectile;
                    rifle.WarheadPtr=&single;
                    rifle.Attack=20;
                    rifle.Range=2048;
                    march.MaxStrength=100;
                    march.MaxSpeed=MPHType(20);
                    march.Weapons[0].Weapon=&rifle;
                    struct Marcher final : UnitClass {
                        int What_Weapon_Should_I_Use(AbstractClass*) const override { return 0; }
                        int GetFireErrorWithoutRange(AbstractClass*,int) const override { return FIRE_OK; }
                        void Assign_Destination(AbstractClass* next,bool) override { NavCom=next; }
                        ~Marcher() override { NavCom=nullptr; MegaTarget=nullptr; MegaDestination=nullptr;
                            Assign_Archive_Target(nullptr); IsInLimbo=true; House=nullptr; Class=nullptr; }
                    } leader,follower;
                    leader.Class=follower.Class=&march;
                    leader.House=follower.House=&player;
                    leader.Strength=follower.Strength=100;
                    leader.IsActive=follower.IsActive=true;
                    leader.IsInLimbo=follower.IsInLimbo=false;
                    leader.CurrentMission=follower.CurrentMission=MISSION_MOVE;
                    leader.Position=follower.Position=at;
                    auto* drive=new TunnelLocomotionClass;
                    follower.Locomotion=drive;
                    CHECK(SUCCEEDED(drive->Link_To_Object(&follower)));
                    TargetSite unarmed;
                    place(unarmed);
                    unarmed.Class=&depot;
                    depot.MaxStrength=unarmed.EstimatedHealth=100;
                    depot.IsLegalTarget=true;
                    depot.IsInsignificant=false;
                    depot.Points=100;
                    unarmed.IsInPlayfield=unarmed.IsDiscoveredByPlayer=true;
                    unarmed.CurrentMission=MISSION_GUARD;
                    const auto previous=single.Modifier[depot.Armor];
                    single.Modifier[depot.Armor]=1.;
                    const auto human=player.IsHuman;
                    player.IsHuman=true;
                    auto acquire=[&]() {
                        int value=0;
                        return follower.CanAutoTargetObject(ThreatType(THREAT_RANGE),
                            1<<RTTI_BUILDING,2048,&unarmed,value,-1,COORD_NONE);
                    };
                    CHECK(!acquire() && !probe->timing(113));
                    follower.MegaMission=MISSION_ATTACK_MOVE;
                    const bool accepted=acquire();
                    CHECK(probe->timing(113)==1);
                    CHECK(probe->timing(114)==1 && accepted);
                    unarmed.IsInLimbo=true;
                    CHECK(!acquire() && probe->timing(113)==1);
                    unarmed.IsInLimbo=false;
                    depot.IsInsignificant=true;
                    const auto passive=computer.Class->IsMultiplayPassive;
                    computer.Class->IsMultiplayPassive=true;
                    unarmed.MindControlledByAUnit=true;
                    const auto controlCalls=probe->timing(118);
                    CHECK(!acquire());
                    CHECK(probe->timing(118)==controlCalls+1);
                    unarmed.MindControlledByAUnit=false;
                    unarmed.MindControlledBy=&leader;
                    CHECK(!acquire());
                    CHECK(probe->timing(118)==controlCalls+2);
                    depot.CivilianEnemy=true;
                    // The separate controller can still veto an otherwise hostile civilian.
                    const auto controls=probe->timing(24);
                    CHECK(!acquire() && probe->timing(24)==controls+1);
                    unarmed.MindControlledBy=nullptr;
                    unarmed.MindControlledByAUnit=true;
                    CHECK(acquire());
                    unarmed.MindControlledByAUnit=false;
                    depot.CivilianEnemy=false;
                    computer.Class->IsMultiplayPassive=passive;
                    unarmed.MindControlledBy=nullptr;
                    depot.IsInsignificant=false;
                    march.VHPScan=2;
                    unarmed.EstimatedHealth=0;
                    CHECK(acquire() && probe->timing(119));
                    march.VHPScan=0;
                    unarmed.EstimatedHealth=100;
                    {
                        InfantryTypeClass combat("B_ORDER_TEST"),plain("B_NATIVE_ENGINEER");
                        combat.IsEngineer=plain.IsEngineer=true;
                        combat.CanPassiveAquire=plain.CanPassiveAquire=true;
                        combat.ThreatRange=plain.ThreatRange=1024;
                        combat.Weapons[0].Weapon=plain.Weapons[0].Weapon=&rifle;
                        Trooper engineer;
                        engineer.Class=&plain;
                        engineer.Strength=100;
                        engineer.IsActive=true;
                        engineer.IsInLimbo=false;
                        engineer.House=&player;
                        engineer.Position=at;
                        CHECK(!engineer.Threat_Range(0) && !engineer.CanPassiveAcquireTargets());
                        engineer.Class=&combat;
                        CHECK(engineer.Is_Renovator() && engineer.Threat_Range(0)==1024 && engineer.CanPassiveAcquireTargets());
                        engineer.House=&computer;
                        auto count=probe->timing(109);
                        CHECK(!Building_Player_Detector_Covers_Target(&engineer) && probe->timing(109)==count+1);
                        engineer.House=&player;
                        CHECK(!Building_Player_Detector_Covers_Target(&engineer) && probe->timing(109)==count+1);
                    }
                    player.IsHuman=human;
                    single.Modifier[depot.Armor]=previous;
                    follower.MegaTarget=&leader;
                    CHECK(!B::FollowRoute(follower) && !follower.NavCom);
                    leader.MegaMission=MISSION_ATTACK_MOVE;
                    march.MaxSpeed=MPHType(0);
                    CHECK(!B::FollowRoute(follower) && !follower.NavCom && !probe->timing(110));
                    march.MaxSpeed=MPHType(20);
                    leader.House=&computer;
                    CHECK(!B::FollowRoute(follower) && probe->timing(111)==1 && !follower.NavCom);
                    leader.House=&player;
                    CHECK(!B::FollowRoute(follower) && probe->timing(111)==2 && !follower.NavCom);
                    auto* leadDrive=new TunnelLocomotionClass;
                    leader.Locomotion=leadDrive;
                    CHECK(SUCCEEDED(leadDrive->Link_To_Object(&leader)));
                    follower.FootClass::UpdateAttackMove();
                    CHECK(probe->timing(110)==1);
                    CHECK(follower.NavCom==&leader && follower.ArchiveTarget==&leader &&
                        !follower.MegaMissionIsAttackMove() && !B::FollowRoute(follower));
                    follower.Assign_Archive_Target(nullptr);
                    follower.MegaMission=MISSION_ATTACK_MOVE;
                    follower.CurrentMission=MISSION_MOVE;
                    follower.MissionQueue=MISSION_NONE;
                    follower.MegaDestination=&tile;
                    follower.FootClass::UpdateAttackMove();
                    CHECK(probe->timing(112)==1 && follower.NavCom==&tile);
                    std::puts("b137 native attack move structure and leader selection OK");
                });
                RunCase([&] {
                    UnitTypeClass casualty("B_LOCAL_CASUALTY"),policy("B_ORDER_TEST");
                    casualty.Points=73;
                    casualty.DontScore=true;
                    Actor victim,scanner;
                    victim.Class=&casualty;
                    scanner.Class=&policy;
                    victim.House=&computer;
                    scanner.House=&player;
                    victim.Position=scanner.Position=at;
                    victim.Strength=scanner.Strength=100;
                    victim.IsActive=scanner.IsActive=true;
                    victim.IsInLimbo=scanner.IsInLimbo=false;
                    victim.Veterancy.Set_Elite(true);
                    const auto policyCalls=probe->timing(109);
                    CHECK(B::OrderRule(YR_B_POLICY_HARVEST,scanner,0)==2);
                    CHECK(B::OrderRule(YR_B_POLICY_STRAY,scanner,300,&victim)==512);
                    CHECK(!B::OrderRule(YR_B_POLICY_PSYCHIC,scanner,1));
                    CHECK(B::OrderRule(YR_B_POLICY_STRAY,scanner,300,&victim,nullptr,998)==300);
                    victim.IsInLimbo=true;
                    CHECK(B::OrderRule(YR_B_POLICY_STRAY,scanner,300,&victim)==300 && probe->timing(109)==policyCalls+4);
                    victim.IsInLimbo=false;
                    CHECK(B::OrderRule(YR_B_POLICY_ENGINEER,scanner,0)==1);
                    CHECK(B::OrderRule(YR_B_POLICY_KEEP_LOCK,scanner,0,&victim)==1);
                    CHECK(B::OrderRule(YR_B_POLICY_CONTROLLED,scanner,0,&victim)==1);
                    CHECK(!B::OrderRule(YR_B_POLICY_ENGINEER,scanner,0,nullptr,nullptr,998));
                    scanner.IsInLimbo=true;
                    CHECK(!B::OrderRule(YR_B_POLICY_KEEP_LOCK,scanner,0,&victim));
                    scanner.IsInLimbo=false;
                    victim.Strength=0;
                    CHECK(!B::OrderRule(YR_B_POLICY_CONTROLLED,scanner,0,&victim));
                    victim.Strength=100;
                    {
                        TemporalClass beam(&scanner);
                        scanner.TemporalImUsing=&beam;
                        beam.Target=&victim;
                        scanner.TechnoClass::Enter_Idle_Mode();
                        CHECK(beam.Target==&victim);
                        CHECK(!M::WarpOutOfRange(scanner,victim));
                        victim.Position=Coord(at.X+3*CELL_LEPTON,at.Y,at.Z);
                        CHECK(M::WarpOutOfRange(scanner,victim));
                        victim.Position=at;
                        auto* drive=new TunnelLocomotionClass;
                        scanner.Locomotion=drive;
                        CHECK(SUCCEEDED(drive->Link_To_Object(&scanner)));
                        scanner.CurrentMission=MISSION_GUARD;
                        EventClass halt(player.HeapID,EventClass::IDLE,TargetClass(&scanner));
                        halt.Execute();
                        CHECK(!beam.Target);
                        scanner.TemporalImUsing=nullptr;
                    }
                    const auto hash=Scen->RandomNumber.Diagnostic_State_Hash();
                    victim.TechnoClass::RegisterDestruction(&scanner);
                    victim.TechnoClass::RegisterDestruction(&scanner);
                    CHECK(probe->timing(107)==1);
                    auto cue=B::Native(YR_B_LOCAL_CUE,0,&player);
                    cue.data.notice.name="B_VIEWER";
                    uint64_t source=0;
                    CHECK(!B::ChooseCue(cue,source).value && !source);
                    CHECK(!B::ChooseCue(cue,source).value && !source);
                    const auto track=Theme.What_Is_Playing();
                    const int init=ScenarioInit;
                    ScenarioInit=0;
                    B::MusicTick();
                    B::MusicTick();
                    ScenarioInit=init;
                    CHECK(probe->timing(108)==4 && Theme.What_Is_Playing()==track);
                    CHECK(Scen->RandomNumber.Diagnostic_State_Hash()==hash);
                    std::puts("b135 local casualty, isolated cues and order policy guards OK");
                });
                RunCase([&] {
                    UnitTypeClass dying("B_DW_TEST");
                    dying.MaxStrength=100;
                    dying.DeathWeaponDamageModifier=1.5;
                    dying.PassengerChance[0]=-1;
                    WarheadTypeClass deal("B_DW_HIT"),deny("B_DW_DENY"),blast("B_DW_BLAST");
                    blast.SpreadFactor=.001f;
                    blast.MaxAffect=1;
                    WeaponTypeClass destroy("B_DW_WEAPON");
                    destroy.Bullet=&projectile;
                    destroy.WarheadPtr=&blast;
                    destroy.Attack=22;
                    const int deathSlot=B::Operations()->asset(N::Scenario().generation,YR_TYPE_WEAPON,"B_DW_WEAPON",-1);
                    if (deathSlot<0 || Weapons[deathSlot]!=&destroy)
                        std::printf("B_DW_WEAPON id=%d count=%d index=%d old=%d\n",destroy.Fetch_ID(),Weapons.Count(),deathSlot,
                            B::Operations()->asset(N::Scenario().generation,YR_TYPE_WEAPON,"B_ROUTE_RIFLE",-1));
                    CHECK(deathSlot>=0 && Weapons[deathSlot]==&destroy);
                    CHECK(B::Operations()->asset(N::Scenario().generation,YR_TYPE_WEAPON,"B_ROUTE_RIFLE",-1)<0);
                    CHECK(B::Operations()->asset(N::Scenario().generation,YR_TYPE_WEAPON,nullptr,retiredWeapon)<0);
                    CHECK(B::Operations()->asset(N::Scenario().generation,YR_TYPE_WEAPON,nullptr,destroy.Fetch_ID())==deathSlot);
                    const auto cap=rules.MaxDamage;
                    rules.MaxDamage=500;
                    auto test=[&](bool explodes,bool reject,TechnoClass* attacker) {
                        Actor recipient,passenger;
                        passenger.Class=&type;
                        passenger.House=&computer;
                        passenger.IsActive=true;
                        passenger.IsInLimbo=true;
                        passenger.Strength=100;
                        recipient.Class=&dying;
                        recipient.House=&computer;
                        recipient.IsActive=true;
                        recipient.IsInLimbo=false;
                        recipient.Position=at;
                        auto* move=new TunnelLocomotionClass;
                        recipient.Locomotion=move;
                        CHECK(SUCCEEDED(move->Link_To_Object(&recipient)));
                        recipient.Strength=5;
                        recipient.CurrentMission=MISSION_SLEEP;
                        recipient.Cargo.Attach(&passenger);
                        dying.IsExploding=explodes;
                        const int before=other.hits;
                        tile.OccupierPtr=&other;
                        const auto gates=probe->timing(91),cargo=probe->timing(92),choices=probe->timing(93),shots=probe->timing(94);
                        int damage=14;
                        CHECK(recipient.TechnoClass::Take_Damage(damage,0,reject ? &deny : &deal,
                            attacker,true,true,&player)==RESULT_DESTROYED);
                        CHECK(probe->timing(91)==gates+1);
                        CHECK(probe->timing(92)==cargo+(explodes && !reject && dying.PassengerChance[0]<0));
                        CHECK(probe->timing(93)==choices+!reject);
                        if (probe->timing(94)!=shots+!reject)
                            std::printf("death replacement shot=%u/%u hits=%d attacker=%p reject=%d\n",
                                probe->timing(94),shots,other.hits-before,attacker,int(reject));
                        CHECK(probe->timing(94)==shots+!reject);
                        CHECK(recipient.Cargo.How_Many()==1 && passenger.Strength==100);
                        recipient.Cargo.Detach(&passenger);
                        CHECK(other.hits==before+!reject);
                        if (!reject) CHECK(other.credit==(attacker ? player.Fetch_ID() : computer.Fetch_ID()));
                        tile.OccupierPtr=nullptr;
                    };
                    test(false,false,&actor);
                    test(true,false,nullptr);
                    test(true,true,&actor);
                    dying.PassengerChance[0]=100;
                    test(true,false,nullptr);
                    rules.MaxDamage=cap;
                    std::puts("b128 lethal replacement, owner, cargo and veto OK");
                });
                RunCase([&] {
                    struct ShiftActor final : UnitClass {
                        bool blocked{},flying{};
                        int landings{};
                        void Per_Cell_Process(PCPType p) override { if (p==PCP_END) ++landings; }
                        MoveType Can_Enter_Cell(const CellClass*,FacingType,int,const CellClass*,bool) const override {
                            return blocked ? MOVE_NO : MOVE_OK;
                        }
                        LayerType In_Which_Layer() const override { return flying ? LAYER_AIR : LAYER_GROUND; }
                        bool Revealed(HouseClass*) override { return true; }
                        ~ShiftActor() override { IsDown=false; IsInLimbo=true; Class=nullptr; House=nullptr; }
                    };
                    UnitTypeClass mover("B_SHIFT_TEST");
                    mover.IsFootprint=true;
                    const auto zones=Map.CellZoneCount;
                    auto* zoneList=Map.CellZones;
                    auto* subzoneList=Map.CellSubzones;
                    CellZoneStruct zone{};
                    CellSubzoneStruct subzone{};
                    Map.CellZones=&zone;
                    Map.CellSubzones=&subzone;
                    Map.CellZoneCount=1;
                    const auto cliff=rules.CliffBackImpassability;
                    rules.CliffBackImpassability=0;
                    mover.MaxStrength=100;
                    ShiftActor f;
                    f.House=&player;
                    f.Class=&mover;
                    f.Strength=100;
                    f.IsActive=true;
                    f.IsInLimbo=false;
                    auto* travel=new TunnelLocomotionClass;
                    f.Locomotion=travel;
                    CHECK(SUCCEEDED(travel->Link_To_Object(&f)));
                    CellClass next;
                    next.CellID=Cell(9,10);
                    auto* saved=Map.Array[slot-1];
                    Map.Array[slot-1]=&next;
                    const auto flags=tile.Flag.Composite;
                    auto* content=tile.OccupierPtr;
                    tile.OccupierPtr=nullptr;
                    tile.Flag.Composite=0;
                    f.Position=at;
                    f.IsDown=false;
                    CHECK(f.Mark(MARK_DOWN) && tile.OccupierPtr==&f && tile.Flag.Occupy.Vehicle);
                    for (int i=0;i<6;++i) CHECK(!B::DisplaceStep(f) && f.PositionCoord==at);
                    CHECK(probe->timing(99)==6 && probe->timing(101)==5);
                    f.IsAttackedByLocomotor=true;
                    CHECK(!B::DisplaceStep(f));
                    f.IsAttackedByLocomotor=false;
                    f.blocked=true;
                    CHECK(!B::DisplaceStep(f));
                    f.blocked=false;
                    next.Flag.Occupy.Vehicle=true;
                    CHECK(!B::DisplaceStep(f));
                    next.Flag.Occupy.Vehicle=false;
                    CHECK(B::DisplaceStep(f));
                    CHECK(f.Get_Cell()==next.CellID && next.OccupierPtr==&f && next.Flag.Occupy.Vehicle &&
                        !tile.OccupierPtr && !tile.Flag.Occupy.Vehicle && f.IsDown);
                    CHECK(f.Mark(MARK_UP) && !next.OccupierPtr);
                    f.flying=true;
                    f.Position=Coord(at.X,at.Y,at.Z+512);
                    CHECK(f.Mark(MARK_DOWN));
                    AircraftTracker.Add(&f);
                    tile.Jumpjet=&f;
                    CHECK(B::DisplaceStep(f) && f.LastFlightMapCoords==next.CellID &&
                        next.Jumpjet==&f && !tile.Jumpjet && !next.OccupierPtr);
                    next.Jumpjet=nullptr;
                    AircraftTracker.Remove(&f);
                    CHECK(f.Mark(MARK_UP));
                    CHECK(probe->timing(100)==2 && probe->timing(101)==8 && probe->timing(102)==2);
                    f.IsInLimbo=true;
                    CHECK(!B::DisplaceStep(f) && probe->timing(99)==11);
                    UnitTypeClass jump("B_SHIFT_ARC");
                    jump.MaxStrength=100;
                    jump.IsFootprint=true;
                    f.IsInLimbo=false;
                    f.IsToExplode=f.IsFalling=f.flying=false;
                    f.Position=at;
                    auto* driver=new DriveLocomotionClass;
                    f.Locomotion=driver;
                    CHECK(SUCCEEDED(driver->Link_To_Object(&f)));
                    CHECK(f.Mark(MARK_DOWN));
                    driver->Move_To(at);
                    CHECK(driver->Is_Moving() && B::DisplaceStep(f) && !driver->Is_Moving());
                    CHECK(f.Get_Cell()==next.CellID && f.Mark(MARK_UP));
                    f.Position=at;
                    f.Class=&jump;
                    CHECK(f.Mark(MARK_DOWN));
                    const int now=Frame;
                    CHECK(B::DisplaceStep(f) && f.IsFalling && f.Get_Height_AGL()==512);
                    CHECK(!B::DisplaceStep(f) && probe->timing(106)==1);
                    ++Frame;
                    f.ObjectClass::AI();
                    CHECK(f.IsFalling && f.Get_Height_AGL()==256 && f.Get_Cell()==next.CellID);
                    CHECK(!tile.OccupierPtr && !tile.Flag.Occupy.Vehicle && next.OccupierPtr==&f);
                    ++Frame;
                    f.ObjectClass::AI();
                    CHECK(!f.IsFalling && f.Get_Height_AGL()==0 && f.landings==1);
                    ++Frame;
                    CHECK(B::DisplaceStep(f) && f.IsFalling);
                    ++Frame;
                    f.ObjectClass::AI();
                    CHECK(f.IsFalling && f.Get_Height_AGL()==64 && probe->timing(106)==5);
                    f.Riser.Z=-512;
                    ++Frame;
                    f.ObjectClass::AI();
                    CHECK(!f.IsFalling && f.landings==2 && f.Get_Height_AGL()==0 && f.Strength==100);
                    CHECK(f.Mark(MARK_UP) && !next.OccupierPtr && !next.Flag.Occupy.Vehicle);
                    f.IsInLimbo=true;
                    f.Class=&mover;
                    Frame=now;
                    std::puts("b133 moving drive handoff, arc, landing and rejected continuation OK");
                    tile.OccupierPtr=content;
                    tile.Flag.Composite=flags;
                    Map.Array[slot-1]=saved;
                    Map.CellZoneCount=zones;
                    Map.CellZones=zoneList;
                    Map.CellSubzones=subzoneList;
                    rules.CliffBackImpassability=cliff;
                    std::puts("b131 checked displacement, occupied destination, ground and air tracking OK");
                });
                RunCase([&] {
                    struct Placement final : AircraftClass {
                        Coord entry{};
                        int height{},again{},init{};
                        Dir256 dir=DIR_N;
                        bool accepted=true;
                        bool Unlimbo(const Coord& p,Dir256 d) override {
                            init=ScenarioInit;
                            entry=p;
                            dir=d;
                            height=B::EntryAltitude(*this,p.X,p.Y);
                            again=B::EntryAltitude(*this,p.X,p.Y);
                            return accepted;
                        }
                        ~Placement() override { TarCom=nullptr; Class=nullptr; House=nullptr; IsInLimbo=true; }
                    };
                    AircraftTypeClass air("B_AIR_SPAWN");
                    Placement plane;
                    plane.Class=&air;
                    plane.House=&player;
                    plane.IsALoaner=true;
                    CellClass focus,edge;
                    focus.CellID=Cell(9,10);
                    edge.CellID=Cell(8,10);
                    auto* savedFocus=Map.Array[slot-1];
                    auto* savedEdge=Map.Array[slot-2];
                    Map.Array[slot-1]=&focus;
                    Map.Array[slot-2]=&edge;
                    plane.TarCom=&focus;
                    const int savedInit=ScenarioInit;
                    CHECK(B::PlaceReinforcement(plane,edge.CellID) && plane.height==579 && !plane.again);
                    CHECK(plane.init==savedInit+1 && ScenarioInit==savedInit);
                    CHECK(plane.entry.X==at.X-384 && plane.dir==DIR_E);
                    plane.accepted=false;
                    CHECK(!B::PlaceReinforcement(plane,edge.CellID) && plane.height==579 && !plane.again);
                    CHECK(plane.entry.X==at.X && plane.dir==DIR_W && ScenarioInit==savedInit);
                    CHECK(!B::EntryAltitude(plane,at.X,at.Y));
                    plane.accepted=true;
                    CHECK(B::PlaceReinforcement(plane,edge.CellID) && plane.entry.As_Cell()==edge.CellID && !plane.height && plane.dir==DIR_N);
                    CHECK(B::PlaceReinforcement(plane,edge.CellID) && !plane.height && plane.dir==DIR_N);
                    air.MissileSpawn=true;
                    CHECK(B::PlaceReinforcement(plane,edge.CellID) && !plane.height && probe->timing(103)==4);
                    air.MissileSpawn=false;
                    plane.IsALoaner=false;
                    CHECK(B::PlaceReinforcement(plane,edge.CellID) && !plane.height && probe->timing(103)==4);
                    plane.TarCom=nullptr;
                    Map.Array[slot-2]=savedEdge;
                    Map.Array[slot-1]=savedFocus;
                    std::puts("b132 entry distance, facing, scoped height and failure cleanup OK");
                });
                RunCase([&] {
                    struct Crushed final : TargetSite {
                        int deaths{},removed{};
                        Coord Center_Coord() const override { return PositionCoord+Coord(-256,0,0); }
                        void Destroy() override { ++deaths; }
                        void RegisterDestruction(TechnoClass*) override {}
                        bool Mark(MarkType m) override {
                            if (m==MARK_UP) { IsDown=false; Map[PositionCoord.As_Cell()].OccupierPtr=nullptr; }
                            return true;
                        }
                        bool Limbo() override { IsInLimbo=true; return true; }
                        void Delete_Me() override { ++removed; }
                    };
                    CellClass adjacent;
                    adjacent.CellID=Cell(9,10);
                    auto* saved=Map.Array[slot-1];
                    Map.Array[slot-1]=&adjacent;
                    UnitTypeClass heavy("B_CRUSHER");
                    heavy.IsCrusher=true;
                    BuildingTypeClass wall("B_CRUSH_TARGET");
                    wall.IsCrushable=true;
                    wall.MaxStrength=100;
                    Actor roller;
                    roller.Class=&heavy;
                    roller.House=&player;
                    roller.IsActive=true;
                    roller.IsInLimbo=false;
                    roller.Strength=100;
                    roller.Position=at;
                    auto* move=new TunnelLocomotionClass;
                    roller.Locomotion=move;
                    CHECK(SUCCEEDED(move->Link_To_Object(&roller)));
                    Crushed subject;
                    place(subject);
                    subject.Class=&wall;
                    subject.Uncrushable=false;
                    WarheadTypeClass blast("B_CRUSH_HIT");
                    blast.SpreadFactor=.001f;
                    blast.MaxAffect=1;
                    WeaponTypeClass crush("B_CRUSH_WEAPON");
                    crush.Bullet=&projectile;
                    crush.WarheadPtr=&blast;
                    crush.Attack=19;
                    const auto prev=rules.DeathWeapon;
                    rules.DeathWeapon=&crush;
                    tile.OccupierPtr=&subject;
                    const auto gates=probe->timing(95),shots=probe->timing(96);
                    subject.IronCurtainTimer=10;
                    roller.Overrun_Square(tile.CellID,false);
                    subject.IronCurtainTimer=0;
                    subject.House=&player;
                    roller.Overrun_Square(tile.CellID,false);
                    CHECK(!subject.deaths && probe->timing(95)==gates);
                    subject.House=&computer;
                    CHECK(subject.IsCrushable(&roller));
                    roller.Overrun_Square(tile.CellID,false);
                    CHECK(subject.deaths==1 && subject.removed==1 && !tile.OccupierPtr);
                    CHECK(probe->timing(95)==gates+3 && probe->timing(96)==shots+1);
                    rules.DeathWeapon=prev;
                    Map.Array[slot-1]=saved;
                    std::puts("b129 footprint, ally, iron curtain and single global death shot OK");
                });
                RunCase([&] {
                    struct SearchActor final : UnitClass {
                        mutable int queries=0;
                        void Per_Cell_Process(PCPType) override {}
                        bool Mark(MarkType m) override { IsDown=m==MARK_DOWN; return true; }
                        int What_Weapon_Should_I_Use(AbstractClass*) const override { return 0; }
                        bool In_Range(AbstractClass*,int) const override { ++queries; return true; }
                        FireErrorType Can_Fire(AbstractClass*,int,bool) const override { ++queries; return FIRE_OK; }
                        ~SearchActor() override { IsDown=false; IsInLimbo=true; House=nullptr; Class=nullptr; }
                    };
                    UnitTypeClass scout("B_SEARCH");
                    scout.MaxStrength=100;
                    scout.Weapons[0].Weapon=&feedback;
                    scout.ThreatRange=511;
                    SearchActor left,right;
                    left.Class=right.Class=&scout;
                    left.House=&player;
                    right.House=&computer;
                    left.IsActive=right.IsActive=true;
                    left.IsInLimbo=right.IsInLimbo=false;
                    left.Strength=right.Strength=100;
                    left.Position=at;
                    right.Position=Coord(at.X+128,at.Y,at.Z);
                    CHECK(left.Threat_Range(-1)==-1 && left.Threat_Range(0)==640);
                    CHECK(left.Threat_Range(1)==5120 && left.Threat_Range(2)==7*CELL_LEPTON);
                    const double normal=left.Target_Threat(&right);
                    CHECK(!left.queries && !right.queries);
                    scout.ThreatRange=512;
                    CHECK(left.Target_Threat(&right)==normal+317 && left.queries==1 && right.queries==1);
                    const int delta=(left.Direction(right.Center_Coord()).As_Int()-left.PrimaryFacing.Current().As_Int())&65535;
                    CHECK(delta && B::SearchScore(left,right,&feedback,0,-1,18,true)==18+delta);
                    CHECK(B::SearchScore(left,right,&feedback,0,-1,19,true)==19);
                    CHECK(B::SearchScore(left,right,&feedback,0,-1,20,true)==0);
                    CHECK(B::SearchZone(left,right,&feedback,3,3) && B::SearchZone(left,right,&feedback,3,8));
                    CHECK(!B::SearchZone(left,right,nullptr,3,9) && !B::SearchZone(left,right,&feedback,3,10));
                    CHECK(!B::SearchZone(actor,right,&feedback,3,8));
                    RunCase([&] {
                        const auto prior=single.Modifier[scout.Armor];
                        single.Modifier[scout.Armor]=1.;
                        scout.DistributedFire=true;
                        scout.IsLegalTarget=true;
                        scout.IsInsignificant=false;
                        left.CurrentMission=right.CurrentMission=MISSION_GUARD;
                        right.Position=Coord(at.X+64,at.Y,at.Z+384);
                        right.IsDown=right.IsInPlayfield=right.IsDiscoveredByPlayer=true;
                        CHECK(right.In_Air());
                        right.EstimatedHealth=100;
                        auto* fallingMotion=new TunnelLocomotionClass;
                        right.Locomotion=fallingMotion;
                        CHECK(SUCCEEDED(fallingMotion->Link_To_Object(&right)));
                        right.Fall_From_Height();
                        CHECK(probe->timing(80)==1);
                        const ObjectClass* best=nullptr;
                        int score=-1;
                        auto scan=[&](int range,bool only=false) {
                            left.CurrentTargets.Clear();
                            left.CurrentTargetThreatValues.Clear();
                            best=nullptr;
                            score=-1;
                            B::FallingTargets(left,0,range,only,false,best,score);
                            return left.CurrentTargets.Count();
                        };
                        CHECK(!scan(510) && !best && !scan(511) && !best);
                        CHECK(!scan(1) && !best);
                        CHECK(!scan(509) && !best && !probe->timing(83));
                        const int selected=scan(512);
                        if (!selected) {
                            int raw=-1;
                            const auto native=left.CanAutoTargetObject(ThreatType(THREAT_AIR|THREAT_RANGE),
                                1<<RTTI_UNIT,512,&right,raw,-1,COORD_NONE);
                            std::printf("falling scan calls=%u native=%d raw=%d fire=%d passive=%d threat=%g ally=%d mission=%d visible=%d inair=%d zone=%d field=%d eligible=%d\n",
                                probe->timing(82),int(native),raw,int(left.GetFireErrorWithoutRange(&right,0)),
                                int(single.Can_Passive_Acquire(scout.Armor)),left.Target_Threat(&right),
                                int(player.Is_Ally(&right)),int(right.Current_Mission_Control().IsNoThreat),
                                int(right.IsDiscoveredByPlayer),int(right.In_Air()),int(scout.LandTargeting),
                                int(right.IsInPlayfield),B::Target(YR_B_ELIGIBLE,&left,&right,1,0,1,feedback.Fetch_ID()));
                        }
                        CHECK(selected==1 && best==&right && score>0 && probe->timing(83)==1 &&
                            left.CurrentTargetThreatValues.Count()==1 && left.CurrentTargetThreatValues[0]==score);
                        const int winner=score;
                        auto* previousTactical=TacticalMap;
                        Tactical display;
                        TacticalMap=&display;
                        const auto oldLocal=Map.LocalRect;
                        Map.LocalRect=Map.PlayRect;
                        auto* zones=Map.Zones[MZONE_NORMAL];
                        auto* cells=Map.CellZones;
                        const auto count=Map.CellZoneCount;
                        CellZoneStruct candidate{};
                        unsigned short region=7;
                        Map.CellZones=&candidate;
                        Map.CellZoneCount=1;
                        Map.Zones[MZONE_NORMAL]=&region;
                        const auto land=tile.Land;
                        const auto track=Ground[LAND_CLEAR].Cost[SPEED_TRACK];
                        tile.Land=LAND_CLEAR;
                        Ground[LAND_CLEAR].Cost[SPEED_TRACK]=1;
                        scout.Speed=SPEED_TRACK;
                        scout.MZone=MZONE_NORMAL;
                        auto zoneCheck=[&](int zone) {
                            int raw=-1;
                            return left.CanAutoTargetObject(ThreatType(THREAT_AIR|THREAT_RANGE),
                                1<<RTTI_UNIT,512,&right,raw,zone,COORD_NONE);
                        };
                        CHECK(Map.In_Local_Radar(tile.CellID,true) &&
                            Map.Is_Clear_To_Move(tile.CellID,1,1,SPEED_TRACK,-1,MZONE_NORMAL,-1,false,true));
                        CHECK(zoneCheck(60001) && !zoneCheck(60002));
                        const auto originalRange=feedback.Range;
                        feedback.Range=0;
                        CHECK(!zoneCheck(60003));
                        feedback.Range=10*CELL_LEPTON;
                        CHECK(zoneCheck(60003));
                        feedback.Range=originalRange;
                        Ground[LAND_CLEAR].Cost[SPEED_TRACK]=track;
                        tile.Land=land;
                        Map.LocalRect=oldLocal;
                        Map.Zones[MZONE_NORMAL]=zones;
                        Map.CellZones=cells;
                        Map.CellZoneCount=count;
                        TacticalMap=previousTactical;
                        std::puts("b135 native zone selection OK");
                        CHECK(left.TechnoClass::Greatest_Threat(ThreatType(THREAT_AIR|THREAT_RANGE),at,false)==&right);
                        left.CurrentTargets.Clear();
                        left.CurrentTargetThreatValues.Clear();
                        B::FallingTargets(left,0,512,false,false,best,score);
                        CHECK(score==winner && best==&right);
                        right.IsInLimbo=true;
                        CHECK(!scan(512) && !best);
                        right.IsInLimbo=false;
                        right.House=&player;
                        CHECK(!scan(512) && !best);
                        right.House=&computer;
                        const auto enemy=player.Enemy;
                        player.Enemy=HOUSE_NONE;
                        CHECK(!scan(512,true));
                        player.Enemy=enemy;
                        right.IsToExplode=false;
                        right.Riser.Z=-512;
                        right.ObjectClass::AI();
                        CHECK(!right.IsFalling && !scan(512) && probe->timing(82)>0);
                        Map.Remove(&right);
                        B::Descent(right,false);
                        const auto offered=probe->timing(82);
                        CHECK(!scan(512) && probe->timing(81)==1 && probe->timing(82)==offered);
                        single.Modifier[scout.Armor]=prior;
                        std::puts("b121 falling-only candidates and native threat filtering OK");
                    });
                    scout.Weapons[0].Weapon=nullptr;
                    std::puts("b105 search and threat OK");
                });
                RunCase([&] {
                    struct Shooter final : UnitClass {
                        int hits=0,landed=0;
                        void Per_Cell_Process(PCPType) override {}
                        bool Mark(MarkType) override { return true; }
                        ResultType Take_Damage(int& n,int,const WarheadTypeClass*,TechnoClass* src,bool,bool,HouseClass*) override {
                            if (!src) landed=n;
                            if (src==this && n==12) ++hits;
                            return RESULT_LIGHT;
                        }
                        ~Shooter() override { IsInLimbo=true; IsDown=false; Class=nullptr; House=nullptr; }
                    };
                    UnitTypeClass mount("B_FEEDBACK_TYPE");
                    Shooter gunner;
                    mount.MaxStrength=100;
                    mount.DamageSelf=true;
                    mount.Weapons[0].Weapon=&feedback;
                    feedback.Attack=19;
                    feedback.Burst=1;
                    feedback.MaxSpeed=MPHType(40);
                    feedback.Range=1024;
                    gunner.Class=&mount;
                    gunner.House=&player;
                    gunner.Strength=100;
                    gunner.IsActive=true;
                    gunner.IsInLimbo=false;
                    gunner.IsDown=true;
                    gunner.Ammo=10;
                    gunner.Position=Coord(at.X-64,at.Y,at.Z);
                    auto* move=new TunnelLocomotionClass;
                    gunner.Locomotion=move;
                    CHECK(SUCCEEDED(move->Link_To_Object(&gunner)));
                    RunCase([&] {
                        WarheadTypeClass shrink("B_SIZE_HIT");
                        shrink.SpreadFactor=.001f;
                        shrink.MaxAffect=-1;
                        const auto saved=gunner.Position;
                        const int tick=Frame;
                        gunner.Position=at;
                        tile.OccupierPtr=tile.BridgeOccupierPtr=&gunner;
                        auto scale=[&](int expected) {
                            CHECK(B::Picture(YR_B_VOXEL,&gunner,0,1000).scale==expected);
                            CHECK(B::Picture(YR_B_SHADOW,&gunner,0,1000).scale==expected);
                            int layer=0,frame=0,size=0;
                            CHECK(B::PartShadow(&gunner,1,2,1,layer,frame,&size) && size==expected);
                            Matrix3D matrix;
                            matrix.Make_Identity();
                            CHECK(B::Pivot(matrix,gunner,100,1.f,1)==float(expected)/1000.f);
                            CHECK(std::abs(matrix.Get_Translation().X-expected*.1f)<.001f);
                            matrix.Make_Identity();
                            CHECK(B::Pivot(matrix,gunner,100,1.f,3)==float(expected)/1000.f);
                            CHECK(std::abs(matrix.Get_Translation().X-expected*.1f)<.001f);
                        };
                        Explosion_Damage(at,9,&block,&shrink,false,&computer);
                        CHECK(probe->timing(47)==1);
                        scale(800);
                        Frame=tick+1;
                        Explosion_Damage(at,9,&block,&shrink,false,&computer);
                        CHECK(probe->timing(47)==2);
                        scale(640);
                        const auto beforeDraw=Scen->RandomNumber.Diagnostic_State_Hash();
                        probe->pulse(5062,1,nullptr);
                        scale(1);
                        probe->pulse(5062,8000,nullptr);
                        scale(8000);
                        probe->pulse(5062,8001,nullptr);
                        Matrix3D invalid;
                        invalid.Make_Identity();
                        CHECK(B::Pivot(invalid,gunner,100,1.f,1)==1.f && invalid.Get_Translation().X==100);
                        CHECK(B::Picture(YR_B_VOXEL,&gunner,0,1000).scale==1000);
                        probe->pulse(0,0,nullptr);
                        scale(640);
                        CHECK(beforeDraw==Scen->RandomNumber.Diagnostic_State_Hash());
                        Frame=tick+4;
                        scale(1000);
                        Frame=tick;
                        gunner.Position=saved;
                        tile.OccupierPtr=tile.BridgeOccupierPtr=nullptr;
                        std::puts("b112 impact voxel pivot shadow OK");
                    });
                    gunner.TarCom=&block;
                    RunCase([&] {
                        namespace S=GameExtensions::Shield;
                        struct Guard final : UnitClass {
                            int shots{},blocked{},forcedHits{},nested{};
                            const WarheadTypeClass* nestedWh{};
                            ResultType Take_Damage(int&,int,const WarheadTypeClass*,TechnoClass* src,bool forced,bool,HouseClass*) override {
                                if (forced) { ++forcedHits; Strength=0; return RESULT_DESTROYED; }
                                if (src==this) {
                                    ++shots;
                                    if (shots==1 && !B::EmitShieldWeapon(*this,"B_FEEDBACK")) ++blocked;
                                    if (nested==INT_MAX) { Strength=0; return RESULT_DESTROYED; }
                                    if (nested) {
                                        int amount=nested;
                                        if (nestedWh) {
                                            --amount; // peer adds one for both signs
                                            return TechnoClass::Take_Damage(amount,0,nestedWh,nullptr,true,false,House);
                                        }
                                        return ObjectClass::Take_Damage(amount,0,nullptr,nullptr,true,false,nullptr);
                                    }
                                }
                                return RESULT_LIGHT;
                            }
                            ~Guard() override { Tag=nullptr; IsDown=false; IsInLimbo=true; Class=nullptr; House=nullptr; }
                        };
                        UnitTypeClass carrier("B_RECEIVER");
                        carrier.MaxStrength=100;
                        carrier.DamageSelf=true;
                        GameExtensions::ConfigureRuleType(shieldConfig,carrier);
                        Guard guard;
                        guard.Class=&carrier; guard.House=&player; guard.Strength=100;
                        guard.IsActive=guard.IsDown=true; guard.IsInLimbo=false; guard.Position=at;
                        tile.OccupierPtr=&guard;
                        WarheadTypeClass pulse("B1_BREAK"),invalid("B_BAD_BREAK");
                        pulse.SpreadFactor=.001f;
                        pulse.MaxAffect=-1;
                        pulse.AllowZeroDamage=false;
                        S::Warhead(shieldConfig,pulse.Name());
                        S::Warhead(shieldConfig,invalid.Name());
                        S::Tick(guard);
                        TechnoClass* source=&block;
                        CHECK(S::ProbesBreak(pulse) && guard.ShieldData.HP==100);
                        CHECK(!S::DetonationBreak(guard,source,invalid,0,0) && guard.ShieldData.HP==100);
                        const auto count=probe->timing(165),ordinary=probe->timing(166);
                        CHECK(Explosion_Damage(at,0,&block,&pulse,false,&computer)==0);
                        CHECK(!guard.ShieldData.HP && guard.ShieldDeadline()>Frame && probe->timing(165)==count+1);
                        CHECK(guard.shots==1 && guard.blocked==1 && probe->timing(166)==ordinary);
                        const int due=guard.ShieldDeadline();
                        Explosion_Damage(at,0,&block,&pulse,false,&computer);
                        CHECK(guard.shots==1 && guard.ShieldDeadline()==due && probe->timing(165)==count+1);
                        // B_SHIELD respawns after 10 frames. The peer's
                        // YR_B_SHIELD_RECOVER plan returns 100 points, due 0.
                        const int initialFrame=Frame;
                        const auto recover=[&] {
                            const int broken=Frame;
                            CHECK(guard.ShieldDeadline()==broken+10);
                            Frame=broken+9;
                            CHECK(S::Tick(guard) && !guard.ShieldData.HP && guard.ShieldDeadline()==broken+10);
                            ++Frame;
                            CHECK(S::Tick(guard) && guard.ShieldData.HP==100 && !guard.ShieldDeadline());
                        };
                        recover();
                        int hull=20;
                        CHECK(S::PrepareReceipt(guard) && S::Receive(guard,source,pulse,hull,0,guard.House) && !guard.ShieldData.HP);
                        CHECK(guard.shots==2 && probe->timing(166)==ordinary+1);
                        CCINIClass triggerIni;
                        char row[80]{};
                        sprintf_s(row,"%d,Fracture,B6BRK",int(PERSISTENT));
                        triggerIni.Put_String("Tags","B6TAG",row);
                        triggerIni.Put_String("Triggers","B6BRK","B_HOUSE,<none>,Fracture,0,1,1,1,0");
                        triggerIni.Put_String("Events","B6BRK","1,600,2,0,0");
                        triggerIni.Put_String("Actions","B6BRK","1,32,0,0,0,0,0,0,A");
                        TagTypeClass tagType("B6TAG");
                        CHECK(tagType.Read_INI(triggerIni) && tagType.FirstTrigger &&
                            tagType.FirstTrigger->Read_INI(triggerIni) && tagType.FirstTrigger->FirstAction);
                        tagType.FirstTrigger->House=&country;
                        TagClass tag(&tagType);
                        tag.Trigger->IsEnabled=true;
                        guard.Tag=&tag;
                        recover();
                        CHECK(S::DetonationBreak(guard,source,pulse,0,0));
                        std::printf("N005 tag hits=%d strength=%d shots=%d enabled=%d\n",guard.forcedHits,guard.Strength,guard.shots,int(tag.Trigger->IsEnabled));
                        // No map provider in this peer. Event 600 must stay inactive.
                        CHECK(!guard.forcedHits && guard.Strength==100 && guard.shots==3);
                        guard.Tag=nullptr;
                        // Deliver actual nested damage and repair from the break weapon.
                        // The outer hit must use the health left by that callback.
                        carrier.Armor=ARMOR_NONE;
                        pulse.Modifier[ARMOR_NONE]=1.;
                        pulse.PercentAtMax=1.f;
                        const auto fracture=[&](int health,int nested) {
                            guard.Strength=health;
                            guard.ShieldData.HP=100;
                            guard.ShieldData.Timers={};
                            guard.nested=nested;
                            int amount=15;
                            return guard.ObjectClass::Take_Damage(amount,0,&pulse,nullptr,false,false,&computer);
                        };
                        CHECK(fracture(100,28)==RESULT_LIGHT && guard.Strength==57 && guard.shots==4);
                        CHECK(fracture(55,-20)==RESULT_LIGHT && guard.Strength==60 && guard.shots==5);
                        CHECK(fracture(100,INT_MAX)==RESULT_ALREADY_DESTROYED && guard.Strength==0 && guard.shots==6);
                        // Observe both calls through the SDK, including a nested
                        // repair larger than the damage of the outer hit.
                        guard.House=&computer;
                        guard.nestedWh=&pulse;
                        auto observe=[&](int hp,int nested,int expected) {
                            guard.Strength=hp;
                            guard.ShieldData.HP=100;
                            guard.ShieldData.Timers={};
                            guard.nested=nested;
                            const auto prior=probe->timing(176);
                            int amount=14; // the peer adds one at YR_B_DAMAGE
                            const auto result=guard.TechnoClass::Take_Damage(amount,0,&pulse,nullptr,false,false,&player);
                            CHECK(result==RESULT_LIGHT && guard.Strength==expected && amount==15);
                            CHECK(probe->timing(176)==prior+2 && probe->timing(177)==uint32_t(nested) &&
                                  probe->timing(178)==15);
                        };
                        observe(100,28,57);
                        observe(55,-20,60);
                        guard.House=&player;
                        guard.nestedWh=nullptr;
                        guard.Strength=100;
                        guard.nested=0;
                        tile.OccupierPtr=nullptr;
                        Frame=initialFrame;
                        std::puts("N005 actual zero blast, ordinary depletion and nested emission OK");
                    });
                    gunner.GattlingValue=23;
                    RunCase([&] {
                        const auto who=B::Ref(&gunner);
                        const auto owner=B::HouseKey(&player);
                        YR_BShiftProbeV1 step{sizeof(step)};
                        const YR_BPointV1 point{at.X,at.Y,at.Z};
                        CHECK(B::Operations()->step(&who,owner,point,&step)==1 &&
                            step.can_enter && !step.falling && step.from.x==gunner.Position.X);
                        CHECK(B::Operations()->step(&who,B::HouseKey(&computer),point,&step)==YR_SIM_EXPIRED);
                        CHECK(B::Operations()->step(&who,owner,{-2,0,0},&step)==YR_SIM_BAD_ARGUMENT);
                        gunner.IsFalling=true;
                        CHECK(B::Operations()->step(&who,owner,point,&step)==1 && step.falling && !step.can_enter);
                        gunner.IsFalling=false;
                        gunner.IsAttackedByLocomotor=true;
                        CHECK(B::Operations()->step(&who,owner,point,&step)==1 && step.controlled && !step.can_enter);
                        gunner.IsAttackedByLocomotor=false;
                        AircraftTypeClass plane("B_EDGE_TEST");
                        Cell reference=CELL_NONE;
                        int edge=1;
                        auto rng=Scen->RandomNumber;
                        CHECK(B::AirEdge(plane,player,false,-1,-1,edge,reference) && edge==3 && reference==CELL_NONE);
                        CHECK(!B::AirEdge(plane,player,false,-1,-1,edge,reference) && edge==3 &&
                            rng.Diagnostic_State_Hash()==Scen->RandomNumber.Diagnostic_State_Hash());
                        CHECK(B::AirEdge(plane,player,true,-1,-1,edge,reference) && edge==rng(0,3));
                        edge=2;
                        const int x=5+rng(-5,5),y=5+rng(-5,5);
                        // This fixture only instantiates explicitly referenced cells.
                        CellClass focus,scattered;
                        focus.CellID=Cell(5,5);
                        scattered.CellID=Cell(x,y);
                        const int start=5+5*MAP_CELL_W,end=x+y*MAP_CELL_W;
                        auto* savedStart=Map.Array[start];
                        auto* savedEnd=Map.Array[end];
                        Map.Array[start]=&focus;
                        Map.Array[end]=&scattered;
                        CHECK(B::AirEdge(plane,player,false,5,5,edge,reference) &&
                            edge==SOURCE_NONE && reference==Cell(x,y));
                        Map.Array[end]=savedEnd;
                        Map.Array[start]=savedStart;
                        CHECK(probe->timing(70)==4 && rng.Diagnostic_State_Hash()==Scen->RandomNumber.Diagnostic_State_Hash());
                        RunCase([&] {
                            struct Retreat final : AircraftClass {
                                AbstractClass* exit{};
                                void Assign_Destination(AbstractClass* dest,bool) override { exit=dest; }
                                ~Retreat() override { IsInLimbo=true; House=nullptr; Class=nullptr; }
                            };
                            const auto local=Map.LocalRect;
                            Map.LocalRect=Rect(5,5,1,1);
                            AircraftTypeClass entryType("B_EDGE_ROUTE");
                            Retreat retreat;
                            retreat.House=&player;
                            retreat.Class=&entryType;
                            retreat.Position=at;
                            retreat.IsActive=true;
                            retreat.IsInLimbo=false;
                            const auto north=Map.Calculated_Cell(SOURCE_NORTH,CELL_NONE,CELL_NONE,SPEED_WINGED,true,MZONE_NORMAL);
                            const int index=north.X+north.Y*MAP_CELL_W;
                            CHECK(index>=0 && index<Map.Array.Length() && north!=CELL_NONE);
                            auto* saved=Map.Array[index];
                            CellClass boundary;
                            boundary.CellID=north;
                            Map.Array[index]=&boundary;
                            CHECK(B::AirEdgeCell(&entryType,player,false,2,&tile,CELL_NONE)==north && probe->timing(97)==1);
                            CHECK(retreat.Do_MISSION_RETREAT()==3 && retreat.exit==&boundary && probe->timing(98)==1);
                            retreat.DirectionalExit.X=tile.CellID.X;
                            retreat.DirectionalExit.Y=tile.CellID.Y;
                            CHECK(retreat.Do_MISSION_RETREAT()==3 && retreat.exit==&tile && probe->timing(98)==1);
                            Map.Array[index]=saved;
                            Map.LocalRect=local;
                            std::puts("b130 native air edge and explicit heading priority OK");
                        });
                        CHECK(B::FallDamage(gunner,90,true)==45 && B::FallDamage(gunner,90,false)==25);
                        CHECK(B::FallDamage(gunner,13,true)==13 && probe->timing(71)==3);
                        gunner.IsInLimbo=true;
                        CHECK(B::FallDamage(gunner,90,true)==90 && probe->timing(71)==3);
                        gunner.IsInLimbo=false;
                        const auto oldSpeed=mount.Speed;
                        mount.Speed=SPEED_TRACK;
                        CellClass blocked;
                        blocked.Land=LAND_CLEAR;
                        blocked.Flag.Composite=0x20;
                        CHECK(B::LandingDamage(gunner,90,&blocked,false)==90 && probe->timing(71)==3);
                        mount.Speed=SPEED_WINGED;
                        const auto beforeDrop=gunner.Position;
                        gunner.IsFalling=gunner.IsToExplode=true;
                        gunner.Riser.Z=-512;
                        gunner.ObjectClass::AI();
                        CHECK(!gunner.IsFalling && gunner.landed==25 && probe->timing(71)==4);
                        gunner.ObjectClass::AI();
                        CHECK(probe->timing(71)==4);
                        gunner.IsToExplode=false;
                        gunner.Position=beforeDrop;
                        mount.Speed=oldSpeed;
                        for (int phase=YR_B_DEATH_EXPLODES;phase<=YR_B_DEATH_GLOBAL_DAMAGE;++phase)
                            CHECK(B::DeathGate(phase,gunner,&actor,&single,phase==YR_B_DEATH_CARGO)==
                                (phase!=YR_B_DEATH_CARGO));
                        CHECK(probe->timing(72)==6 && !B::DeathGate(-1,gunner,&actor,&single,false));
                        const auto priorModifier=mount.DeathWeaponDamageModifier;
                        mount.DeathWeaponDamageModifier=1.5;
                        B::DeathLoadout selected{};
                        CHECK(B::DeathChoice(gunner,&actor,&single,selected) && selected.damage==28 &&
                            selected.invoker.id==gunner.Fetch_ID() && selected.owner.id==player.Fetch_ID());
                        CHECK(B::DeathChoice(gunner,&actor,&single,selected) && selected.invoker.id==actor.Fetch_ID());
                        CHECK(B::DeathChoice(gunner,&block,&single,selected) && !selected.invoker.registration &&
                            selected.owner.id==player.Fetch_ID());
                        CHECK(!B::DeathChoice(gunner,&actor,&single,selected) && selected.damage==28);
                        CHECK(!B::DeathChoice(gunner,&actor,&single,selected) && probe->timing(73)==5);
                        mount.DeathWeaponDamageModifier=priorModifier;
                        WarheadTypeClass jet("B_JET");
                        YR_BJetV1 profile{sizeof(profile),3,15,400,0,0,1.,1.,.2,.01};
                        CHECK(!B::JetProfile(gunner,profile));
                        {
                            B::JetLink link(actor,gunner,jet);
                            CHECK(B::JetProfile(gunner,profile) && profile.turn==8 && profile.speed==40 &&
                                profile.height==700 && profile.deviation==12 && profile.no_wobbles &&
                                profile.climb==6. && profile.crash==8. && profile.accel==.75 && profile.wobbles==.02);
                            profile.turn=77;
                            CHECK(!B::JetProfile(gunner,profile) && profile.turn==77);
                            profile.turn=78;
                            CHECK(!B::JetProfile(gunner,profile) && profile.turn==78);
                            gunner.House=&computer;
                            CHECK(!B::JetProfile(gunner,profile));
                            gunner.House=&player;
                            profile.turn=3;
                            { B::JetLink nested(actor,gunner,single); CHECK(!B::JetProfile(gunner,profile)); }
                            CHECK(B::JetProfile(gunner,profile));
                        }
                        CHECK(!B::JetProfile(gunner,profile) && probe->timing(68)==4);
                        {
                            const auto turn=mount.JumpjetTurnRate, height=mount.JumpjetHeight;
                            mount.JumpjetHeight=1;
                            mount.JumpjetTurnRate=4;
                            JumpjetLocomotionClass motor;
                            CHECK(SUCCEEDED(motor.Link_To_Object(&gunner)) && YR::Tests::JumpjetChecks::Native(motor,4));
                            B::JetLink link(actor,gunner,jet);
                            CHECK(SUCCEEDED(motor.Link_To_Object(&gunner)) && YR::Tests::JumpjetChecks::Profile(motor));
                            mount.JumpjetTurnRate=77;
                            CHECK(SUCCEEDED(motor.Link_To_Object(&gunner)) && YR::Tests::JumpjetChecks::Native(motor,77));
                            mount.JumpjetTurnRate=turn;
                            mount.JumpjetHeight=height;
                            CHECK(probe->timing(68)==6);
                        }
                        CHECK(B::ShotDamage(gunner,&block,feedback,0,19)==19);
                        mount.IsGattling=true;
                        CHECK(B::ShotDamage(gunner,&block,feedback,0,19)==30);
                        CHECK(B::ShotDamage(gunner,&block,feedback,0,20)==20 && probe->timing(67)==2);
                        mount.IsGattling=false;
                    });
                    block.IsInLimbo=true;
                    CHECK(!gunner.TechnoClass::Fire_At(&block,0) && !probe->timing(13));
                    CHECK(gunner.GattlingValue==23);
                    block.IsInLimbo=false;
                    const auto bias=player.FirepowerBias;
                    player.FirepowerBias=1.;
                    auto* fired=gunner.TechnoClass::Fire_At(&block,0);
                    player.FirepowerBias=bias;
                    std::printf("feedback fired=%d invisible=%d plan=%u result=%u hits=%d\n",!!fired,projectile.IsInvisible,probe->timing(13),probe->timing(19),gunner.hits);
                    CHECK(fired && probe->timing(13)==1 && probe->timing(19)==1 && gunner.hits==1);
                    if (fired) { fired->Limbo(); fired->Release(); }
                    CHECK(!probe->timing(45) && probe->timing(46)==1 && gunner.GattlingValue==23);
                    mount.IsGattling=true;
                    mount.WeaponStages=1;
                    mount.DamageSelf=false;
                    gunner.BurstIndex=0;
                    gunner.Arm=0;
                    player.FirepowerBias=1.;
                    fired=gunner.TechnoClass::Fire_At(&block,0);
                    player.FirepowerBias=bias;
                    CHECK(fired && probe->timing(13)==2 && probe->timing(19)==2 && gunner.hits==1);
                    CHECK(fired && fired->Strength==30 && probe->timing(67)==3);
                    CHECK(probe->timing(45)==1 && probe->timing(46)==2);
                    CHECK(!gunner.GattlingValue && !gunner.CurrentGattlingStage);
                    mount.IsGattling=false;
                    if (fired) { fired->Limbo(); fired->Release(); }
                    gunner.TarCom=nullptr;
                    mount.Weapons[0].Weapon=nullptr;
                    std::puts("b104 native feedback OK");
                });
            });
        }
        ParticleSystemTypeClass attached("B_DUST");
        WeaponTypeClass gun("B_SECONDARY");
        gun.IsLaser=gun.IsElectricBolt=gun.IsRadBeam=true;
        gun.LaserDuration=9;
        gun.Effects.LaserThickness=4;
        gun.Effects.BeamDuration=17;
        gun.Effects.HasBoltParticles=true;
        gun.Effects.BoltParticles=nullptr;
        gun.AttachedParticleSystem=&attached;
        auto& lasers=LaserDrawClass::LaserDraws;
        const auto laserCount=lasers.Count(),radCount=RadBeamArray.Count();
        const auto boltCount=EBoltArray.Count(),sysCount=ParticleSystems.Count();
        gun.Bullet=&projectile;
        gun.WarheadPtr=&wh;
        gun.MaxSpeed=MPHType(20);
        CHECK(B::PointWeapon(actor,tile)==-1);
        {
            struct SequenceVehicle final : UnitClass {
                int shots{},last=-1;
                ~SequenceVehicle() override { Class=nullptr; House=nullptr; IsInLimbo=true; TarCom=nullptr; }
                int What_Weapon_Should_I_Use(AbstractClass*) const override { return 0; }
                FireErrorType Can_Fire(AbstractClass*,int,bool) const override { return FIRE_OK; }
                BulletClass* Fire_At(AbstractClass*,int slot) override {
                    ++shots;
                    auto* w=Get_Class_Weapon_Data(slot)->Weapon;
                    ++BurstIndex;
                    last=B::SequenceRearm(*this,*w,slot,w->Burst);
                    BurstIndex%=w->Burst;
                    return nullptr;
                }
            };
            UnitTypeClass hull("B_TIMED");
            WeaponTypeClass timed("B_SEQ");
            timed.Burst=3;
            timed.ROF=0;
            timed.WarheadPtr=&wh;
            timed.Bullet=&projectile;
            hull.IsTurretEquipped=hull.IsVoxel=false;
            hull.FiringFrames=5;
            hull.Weapons[0].Weapon=&timed;
            SequenceVehicle v;
            v.Class=&hull;
            v.House=&player;
            v.Strength=100;
            v.IsInLimbo=false;
            v.IsActive=true;
            v.TarCom=&attacker;
            v.Position=actor.Position;
            CHECK(B::Ref(&v).registration);
            v.Firing_AI();
            CHECK(v.FiringSyncDelay==9 && !v.shots);
            v.FiringSyncDelay=7;
            v.Firing_AI();
            CHECK(v.shots==1 && v.BurstIndex==1 && v.last==1);
            CHECK(!B::SequenceActive(v,0));
            v.FiringSyncDelay=6;
            v.Firing_AI();
            CHECK(v.shots==1);
            v.FiringSyncDelay=5;
            auto expected=Scen->RandomNumber;
            v.Firing_AI();
            CHECK(v.shots==2 && !v.BurstIndex && v.last==expected(0,2));
            v.Assign_Target(&actor);
            CHECK(v.FiringSyncDelay==5 && v.TarCom==&actor);
            v.Assign_Target(nullptr);
            CHECK(v.FiringSyncDelay==-1 && !B::VehicleSequence(v,0));
            v.FiringSyncDelay=3;
            v.Assign_Target(&attacker);
            CHECK(v.FiringSyncDelay==-1 && v.TarCom==&attacker);
            hull.FiringFrames=1;
            CHECK(!B::VehicleSequence(v,0));
            hull.FiringFrames=5;
            hull.IsVoxel=true;
            CHECK(!B::VehicleSequence(v,0));
            CHECK(v.shots==2 && Scen->RandomNumber.Diagnostic_State_Hash()==expected.Diagnostic_State_Hash());
            struct SequenceInfantry final : InfantryClass {
                int shots{};
                ~SequenceInfantry() override { TarCom=nullptr; IsInLimbo=true; House=nullptr; Class=nullptr; }
                int What_Weapon_Should_I_Use(AbstractClass*) const override { return 0; }
                FireErrorType Can_Fire(AbstractClass*,int,bool) const override { return FIRE_OK; }
                BulletClass* Fire_At(AbstractClass*,int slot) override {
                    IsFiring=false;
                    ++shots;
                    auto* w=Get_Class_Weapon_Data(slot)->Weapon;
                    ++BurstIndex;
                    B::SequenceRearm(*this,*w,slot,w->Burst);
                    BurstIndex%=w->Burst;
                    return nullptr;
                }
            };
            InfantryTypeClass foot("B_SEQ_FOOT");
            foot.Weapons[0].Weapon=&timed;
            foot.FireLaunch=1;
            foot.DoControls[4].Count=5;
            timed.MaxSpeed=MPHType(100);
            SequenceInfantry man;
            man.Class=&foot;
            man.House=&player;
            man.IsActive=true;
            man.IsInLimbo=false;
            man.Strength=100;
            man.TarCom=&attacker;
            man.Position=actor.Position;
            man.Doing=DoType(4);
            man.IsFiring=true;
            man.Animation.Set_Stage(1);
            man.Firing_AI();
            CHECK(man.shots==1 && man.IsFiring && man.BurstIndex==1);
            man.TarCom=nullptr;
            man.Firing_AI();
            CHECK(!man.IsFiring && man.BurstIndex==1);
            man.TarCom=&attacker;
            man.IsFiring=true;
            man.Firing_AI();
            CHECK(man.shots==1);
            man.Animation.Set_Stage(2);
            man.Firing_AI();
            CHECK(man.shots==2 && !man.IsFiring && !man.BurstIndex);
        }
        {
            UnitTypeClass armed("B_GUNNER");
            WeaponTypeClass mainGun("B_PRIMARY");
            mainGun.Bullet=&projectile;
            mainGun.WarheadPtr=&wh;
            armed.Weapons[0].Weapon=&mainGun;
            armed.Weapons[1].Weapon=&gun;
            Actor gunner;
            gunner.Class=&armed;
            gunner.House=&player;
            gunner.Strength=100;
            gunner.IsActive=true;
            gunner.IsInLimbo=false;
            gunner.IsIdle=true;
            gunner.Position=actor.Position;
            CHECK(B::Ref(&gunner).registration);
#include "yrpp_b3_fire_check.inc"
    RunCase([&] {
#include "yrpp_b3_delay_check.inc"
    });
            {
                const auto burst=gun.Burst,rof=gun.ROF;
                const int secondDelay=armed.BurstDelay[1];
                armed.BurstDelay[1]=19;
                gun.ROF=0;
                gun.Burst=7;
                gunner.BurstIndex=1;
                CHECK(gunner.Rearm_Delay(1)==0);
                gunner.BurstIndex=2;
                CHECK(gunner.Rearm_Delay(1)==19);
                gunner.BurstIndex=6;
                CHECK(gunner.Rearm_Delay(1)==13);
                auto expected=Scen->RandomNumber;
                gun.Burst=gunner.BurstIndex=1;
                CHECK(gunner.Rearm_Delay(1)==7);
                CHECK(expected.Diagnostic_State_Hash()==Scen->RandomNumber.Diagnostic_State_Hash());
                gun.Burst=gunner.BurstIndex=2;
                CHECK(gunner.Rearm_Delay(1)==expected(7,10));
                gun.Burst=gunner.BurstIndex=3;
                CHECK(gunner.Rearm_Delay(1)==expected(0,2));
                CHECK(expected.Diagnostic_State_Hash()==Scen->RandomNumber.Diagnostic_State_Hash());
                gunner.BurstIndex=0;
                gun.Burst=burst;
                gun.ROF=rof;
                armed.BurstDelay[1]=secondDelay;
            }
            CHECK(!B::Recoil(gunner,gun,1) && B::Recoil(gunner,mainGun,0));
            CHECK(B::Recoil(gunner,gun,0) && B::Recoil(gunner,gun,127));
            CHECK(B::Rock(wh,&gunner,{},901,4.)==2.75 && B::Rock(wh,nullptr,{},902,4.)==4.);
            CHECK(B::Rock(wh,&gunner,{},903,4.)==4. && B::Rock(wh,&gunner,{},1,.01)==.01);
            const auto actual=attacker.Target_Coord();
            const auto seed=Scen->RandomNumber.Diagnostic_State_Hash();
            auto* laser=gunner.CreateLaser(&attacker,1,&gun,gunner.Position);
            CHECK(laser && laser->End==actual+Coord(7,-3,0));
            delete laser;
            Tactical visualMap;
            auto* oldMap=TacticalMap;
            TacticalMap=&visualMap;
            auto* beam=gunner.CreateRadBeam(&attacker,0,1);
            TacticalMap=oldMap;
            CHECK(beam && beam->TargetLocation==actual+Coord(21,-3,0));
            RadBeamArray.Delete(beam);
            delete beam;
            auto* arc=gunner.FireEBolt(&attacker,1);
            CHECK(arc && arc->Point2==actual+Coord(14,-3,0) && attacker.Target_Coord()==actual);
            CHECK(Scen->RandomNumber.Diagnostic_State_Hash()==seed);
            const YR_BPointV1 end{actual.X,actual.Y,actual.Z};
            CHECK(B::VisualEndpoint(YR_B_END_BOLT,&gun,{445,0,0},end).x==actual.X);
            CHECK(B::VisualEndpoint(YR_B_END_BOLT,&mainGun,{},end).x==actual.X);
            CHECK(arc && arc->SplitDepth==0 && arc->HiddenStrands==2 && arc->Lifetime==(1<<30));
            CHECK(arc->FollowSource.registration && !arc->Owner && !gunner.ElectricBolt);
            const auto start=arc->Point1;
            gunner.Position.X+=256;
            arc->RefreshSource();
            CHECK(arc->Point1!=start && arc->Point1==gunner.Fire_Coord(1,Coord(0,0,0)));
            gunner.House=&computer;
            arc->RefreshSource();
            CHECK(!arc->FollowSource.registration);
            gunner.House=&player;
            gunner.Position.X-=256;
            arc->RefreshSource();
            CHECK(arc->Point1!=start);
            EBoltArray.Delete(arc);
            delete arc;
            EBolt fixed,invalid;
            fixed.Fire(Coord(444,100,0),start,0,&gun);
            fixed.TrackSource(gunner,1);
            fixed.RefreshSource();
            CHECK(!fixed.FollowSource.registration && fixed.Point1.X==444 && fixed.Lifetime==1 && fixed.SplitDepth==12);
            invalid.Fire(Coord(445,100,0),start,0,&gun);
            CHECK(!invalid.FollowMode && invalid.SplitDepth==8 && !invalid.HiddenStrands && invalid.Lifetime==0x10000);
            EBoltArray.Delete(&fixed);
            EBoltArray.Delete(&invalid);
            invalid.SetOwner(&gunner,1);
            gunner.ElectricBolt=&fixed;
            invalid.ClearOwner();
            CHECK(!invalid.Owner && gunner.ElectricBolt==&fixed);
            gunner.ElectricBolt=nullptr;
            const auto priorAA=projectile.IsAntiAircraft;
            const auto priorArea=gun.AreaFire;
            const auto priorCost=gun.AmmoCost;
            gun.AreaFire=true;
            gun.AmmoCost=3;
            for (const bool sharedFirst : {false,true}) {
                projectile.IsAntiAircraft=true;
                gunner.CurrentMission=MISSION_UNLOAD;
                probe->read(&stats);
                const auto first=stats.calls[YR_B_FALLBACK];
                CHECK(gunner.TechnoClass::What_Weapon_Should_I_Use(&attacker)==1);
                gunner.CurrentMission=MISSION_NONE;
                const auto priorStrike=wh.Airstrike;
                wh.Airstrike=true;
                CHECK(gunner.TechnoClass::What_Weapon_Should_I_Use(&attacker)==0);
                wh.Airstrike=priorStrike;
                const auto priorAmmo=gunner.Ammo;
                const auto capacity=armed.MaxAmmo;
                const auto threshold=armed.NoAmmoAmount;
                const auto emptySlot=armed.NoAmmoWeapon;
                armed.MaxAmmo=5;
                armed.NoAmmoAmount=1;
                armed.NoAmmoWeapon=1;
                gunner.Ammo=1;
                CHECK(gunner.TechnoClass::What_Weapon_Should_I_Use(&attacker)==1);
                gunner.Ammo=priorAmmo;
                armed.MaxAmmo=capacity;
                armed.NoAmmoAmount=threshold;
                armed.NoAmmoWeapon=emptySlot;
                const int fixedSlot=armed.OpenTransportWeapon;
                armed.OpenTransportWeapon=1;
                gunner.InOpenToppedTransport=true;
                CHECK(gunner.TechnoClass::What_Weapon_Should_I_Use(&attacker)==1);
                gunner.InOpenToppedTransport=false;
                armed.OpenTransportWeapon=fixedSlot;
                probe->read(&stats);
                CHECK(stats.calls[YR_B_FALLBACK]==first);
                CHECK(gunner.TechnoClass::What_Weapon_Should_I_Use(&attacker)==0);
                probe->read(&stats);
                CHECK(stats.calls[YR_B_FALLBACK]==first+1);
                struct Flying final : UnitClass {
                    bool In_Air() const override { return true; }
                    ~Flying() override { Class=nullptr; House=nullptr; IsInLimbo=true; }
                } plane;
                plane.Class=&armed;
                plane.House=&computer;
                plane.Strength=100;
                plane.IsActive=true;
                plane.IsInLimbo=false;
                plane.Position=actor.Position;
                // ECS starts with a shared AA projectile. The shield regression
                // keeps a ground-only primary through the drain check instead.
                if (sharedFirst)
                    CHECK(gunner.TechnoClass::What_Weapon_Should_I_Use(&plane)==0);
                BulletTypeClass groundOnly("B_GROUND_ONLY");
                groundOnly.IsAntiAircraft=false;
                mainGun.Bullet=&groundOnly;
                CHECK(gunner.TechnoClass::What_Weapon_Should_I_Use(&plane)==1);
                if (sharedFirst) mainGun.Bullet=&projectile;
                projectile.IsAntiAircraft=false;
                CHECK(gunner.TechnoClass::What_Weapon_Should_I_Use(&plane)==0);
                const auto priorDrain=gun.DrainWeapon;
                const auto allowDrain=armed.Drainable;
                gun.DrainWeapon=armed.Drainable=true;
                CHECK(gunner.TechnoClass::What_Weapon_Should_I_Use(&plane)==1);
                gun.DrainWeapon=priorDrain;
                armed.Drainable=allowDrain;
                probe->read(&stats);
                if (!sharedFirst) {
                    CHECK(stats.calls[YR_B_FALLBACK]==first+3);
                    mainGun.Bullet=&projectile;
                    projectile.IsAntiAircraft=true;
                    CHECK(gunner.TechnoClass::What_Weapon_Should_I_Use(&plane)==0);
                    probe->read(&stats);
                }
                CHECK(stats.calls[YR_B_FALLBACK]==first+4);
            }
            gun.AreaFire=priorArea;
            gun.AmmoCost=priorCost;
            projectile.IsAntiAircraft=priorAA;
            armed.DefaultToGuardArea=true;
            armed.Gunner=true;
            gunner.CurrentMission=MISSION_NONE;
            armed.WeaponCount=2;
            UnitTypeClass cargoType("B_CREW");
            cargoType.IFVMode=1;
            Actor crew;
            crew.Class=&cargoType;
            crew.House=&player;
            crew.IsInLimbo=true;
            gunner.AddPassenger(&crew);
            CHECK(gunner.CurrentWeaponNumber==1 && gunner.Cargo.How_Many()==1);
            gunner.Enter_Idle_Mode(false,false);
            CHECK(gunner.MissionQueue==MISSION_GUARD);
            gunner.MissionQueue=MISSION_NONE;
            gunner.RemovePassenger(&crew);
            CHECK(gunner.CurrentWeaponNumber==0 && !gunner.Cargo.How_Many());
            gunner.Enter_Idle_Mode(false,false);
            CHECK(gunner.MissionQueue==MISSION_GUARD_AREA);
            probe->read(&stats);
            CHECK(stats.calls[YR_B_GUARD_MODE]>=2);
            armed.Gunner=false;
            CHECK(B::InitialGuard(gunner));
            armed.Weapons[0].Weapon=armed.Weapons[1].Weapon=nullptr;
        }
        auto* saved=type.Weapons[1].Weapon;
        type.Weapons[1].Weapon=&gun;
        CHECK(B::PointWeapon(actor,tile)==1 && B::PointWeapon(actor,attacker)==-1);
        type.Weapons[1].Weapon=saved;
        auto n=Bullets.Count();
        auto travel=B::Native(YR_B_ORDNANCE,0,&computer,&actor);
        travel.instance=actor.Fetch_ID();
        travel.kind=YR_B_TRAVEL;
        travel.data.ordnance.damage=173;
        travel.position={2572,2572,33};
        travel.data.ordnance.destination={2722,2651,47};
        B::Ordnance(travel);
        CHECK(Bullets.Count()==n+1);
        auto* child=Bullets[n];
        CHECK(child->Firing_Unit()==&actor && child->Firing_Owner()==&computer);
        CHECK(lasers.Count()==laserCount+1 && lasers[laserCount]->Duration==9 && lasers[laserCount]->Thickness==4);
        CHECK(lasers[laserCount]->Start==child->SourceCoords && lasers[laserCount]->End==child->TargetCoords);
        CHECK(EBoltArray.Count()==boltCount+1 && EBoltArray[boltCount]->Point2==child->TargetCoords);
        CHECK(RadBeamArray.Count()==radCount+1 && RadBeamArray[radCount]->Period==17 &&
            RadBeamArray[radCount]->TargetLocation==child->TargetCoords);
        CHECK(ParticleSystems.Count()==sysCount+1);
        auto* effect=ParticleSystems[sysCount];
        CHECK(effect->Source_Object()==&actor && effect->Target_Object()==&tile && effect->OwnerHouse==&computer);
        CHECK(child->TargetCoords.X==2722 && child->TargetCoords.Y==2651 && child->TargetCoords.Z==47);
        probe->read(&stats);
        CHECK(stats.calls[PROBE_BIRTH]==1 && stats.calls[PROBE_RESULT]==unsigned(child->Fetch_ID()));
        YR_BParentV1 birth{sizeof(birth)};
        CHECK(!B::Operations()->parent(child->Fetch_ID(),&birth));
        travel.instance=child->Fetch_ID();
        travel.owner={-2,-1,N::Scenario().generation};
        B::Ordnance(travel);
        CHECK(Bullets.Count()==n+2);
        auto* next=Bullets[n+1];
        CHECK(next->Firing_Unit()==&actor && !next->Firing_Owner());
        probe->read(&stats);
        CHECK(stats.calls[PROBE_BIRTH]==2 && stats.calls[PROBE_RESULT]==unsigned(next->Fetch_ID()));
        CHECK(lasers.Count()==laserCount+2 && RadBeamArray.Count()==radCount+1 &&
            EBoltArray.Count()==boltCount+1 && ParticleSystems.Count()==sysCount+1);
        auto expected=Scen->RandomNumber;
        int scatter=-1;
        CHECK(!B::Dispersion(*child,100.f,123,scatter) && scatter==-1);
        CHECK(!B::Dispersion(*child,99.f,200,scatter) && scatter==-1);
        CHECK(expected.Diagnostic_State_Hash()==Scen->RandomNumber.Diagnostic_State_Hash());
        CHECK(B::Dispersion(*child,100.f,200,scatter) && scatter==expected(10,20)/2);
        expected(0,100);
        CHECK(B::Dispersion(*child,100.f,333,scatter) && scatter==expected(10,20));
        expected(0,100);
        expected(10,20);
        CHECK(B::Dispersion(*child,100.f,0,scatter) && scatter==0);
        CHECK(expected.Diagnostic_State_Hash()==Scen->RandomNumber.Diagnostic_State_Hash());
        YR_BPointV1 aim{2666,2690,36};
        CHECK(B::RememberAim(*child,aim) && child->TargetCoords==Coord(2666,2690,36));
        child->Assign_Target(nullptr);
        aim={};
        CHECK(B::RememberAim(*child,aim) && aim.x==2666 && aim.y==2690 && aim.z==36);
        auto fragment=B::Native(YR_B_FRAGMENT,1,&computer,&actor,&attacker);
        fragment.data.fragment.legal=1;
        fragment.data.fragment.versus=0.0;
        CHECK(!B::Reduce(fragment,0,1));
        fragment.data.fragment.versus=1.0;
        fragment.data.fragment.initial=fragment.target;
        CHECK(!B::Reduce(fragment,0,1));
        fragment.data.fragment.initial={};
        CHECK(B::Reduce(fragment,0,1));
        next->Release();
        child->Release();
        CHECK(effect->Source_Object()==&actor && effect->Target_Object()==&tile);
        delete effect;
        delete lasers[laserCount+1];
        delete lasers[laserCount];
        auto* rad=RadBeamArray[radCount];
        RadBeamArray.Delete(rad);
        delete rad;
        auto* bolt=EBoltArray[boltCount];
        EBoltArray.Delete(bolt);
        delete bolt;
        CHECK(lasers.Count()==laserCount && EBoltArray.Count()==boltCount &&
            RadBeamArray.Count()==radCount && ParticleSystems.Count()==sysCount);
        CHECK(Bullets.Count()==n);
        AnimTypeClass canopy("B_CHUTE");
        canopy.End=canopy.LoopEnd=2;
        CHECK(B::RocketPhase(actor,0,0)==1);
        CHECK(B::RocketPhase(actor,6,24)==9);
        CHECK(B::RocketPhase(actor,1,24)==24);
        CHECK(B::Wake(actor,YR_B_WALKING,nullptr)==&canopy);
        CHECK(!B::Wake(actor,YR_B_GRAPPLE,&canopy));
        CHECK(B::Wake(actor,YR_B_SINKING,&canopy)==&canopy);
        auto volley=travel;
        volley.owner=B::HouseKey(&computer);
        volley.stage=YR_B_VOLLEY;
        volley.kind=YR_B_BURST;
        volley.data.ordnance.damage=177;
        volley.data.ordnance.range=4097;
        CHECK(!B::Volley(volley));
        volley.data.ordnance.range=2;
        CHECK(!B::Volley(volley) && Bullets.Count()==n);
        volley.data.ordnance.range=0;
        CHECK(B::Volley(volley) && Bullets.Count()==n);
        probe->read(&stats);
        const auto receipts=stats.calls[YR_B_RECEIPT];
        const auto systemsBeforeChute=stats.calls[YR_B_ANIM_SYSTEM];
        volley.data.ordnance.range=33;
        CHECK(B::Volley(volley) && Bullets.Count()==n+1);
        probe->read(&stats);
        CHECK(stats.calls[YR_B_RECEIPT]==receipts+33);
        auto* bomb=Bullets[n];
        auto* chute=bomb->Parachute;
        CHECK(chute && chute->Type==&canopy && chute->Owner==&computer &&
            chute->OwnerObject==bomb && bomb->IsFalling);
        CHECK(stats.calls[YR_B_ANIM_SYSTEM]==systemsBeforeChute+1);
        CHECK(ParticleSystems.Count()==sysCount+1);
        auto* dust=ParticleSystems[sysCount];
        CHECK(dust->Source_Object()==chute && dust->Target_Object()==&tile);
        bomb->Riser.Z=-2;
        auto from=bomb->PositionCoord;
        bomb->AI();
        CHECK(bomb->PositionCoord==Coord(from.X,from.Y,from.Z-2) && bomb->IsFalling);
        bomb->Release();
        CHECK(chute->RemainingIterations==0 && !chute->OwnerObject);
        auto* observer=new ParticleSystemClass(&attached,from,chute,&actor,from,&computer,true);
        chute->Delete_Me();
        const bool detached=!dust->Source_Object() && dust->IsMarkedForDeletion;
        const bool lostTarget=!observer->Target_Object() && observer->Source_Object()==&actor;
        delete observer;
        if (detached) {
            attached.BehavesLike=PSYS_BEHAVIOR_SMOKE;
            dust->Lifetime=5;
            dust->AI();
        } else delete dust;
        Process_Deferred_Deletion();
        CHECK(detached && lostTarget);
        CHECK(Bullets.Count()==n && ParticleSystems.Count()==sysCount);
        probe->pulse(5036,-11,nullptr);
        volley.data.ordnance.range=1;
        CHECK(B::Volley(volley) && Bullets.Count()==n+1);
        if (Bullets.Count()==n+1) {
            auto* bare=Bullets[n];
            CHECK(!bare->Parachute && bare->IsFalling && bare->Riser.Z==0);
            bare->Riser.Z=-2;
            const auto pos=bare->PositionCoord;
            bare->AI();
            CHECK(bare->PositionCoord==Coord(pos.X,pos.Y,pos.Z-2) && bare->Riser.Z==-11);
            probe->pulse(5036,1,nullptr);
            CHECK(B::Special::ProjectileFall(bare->Fetch_ID(),0,-2,-3,-5,-8,false)==-3);
            probe->pulse(5036,-32768,nullptr);
            CHECK(B::Special::ProjectileFall(bare->Fetch_ID(),0,-2,-3,-5,-8,false)==-3);
            bare->Release();
            Process_Deferred_Deletion();
        }
        probe->pulse(0,0,nullptr);
        CHECK(Bullets.Count()==n && ParticleSystems.Count()==sysCount);
        {
            AnimTypeClass tileFx("B_TILE_FX");
            const int index=tileFx.Fetch_Heap_ID();
            CHECK(B::TileAnimation(index,"b_tile_fx")==index);
            CHECK(B::TileAnimation(-1,"B_TILE_FX")==index);
            CHECK(B::TileAnimation(INT_MAX,"B_TILE_FX")==index);
            CHECK(B::TileAnimation(index,"B_ABSENT")==-1);
            CHECK(B::TileAnimation(index,nullptr)==-1 && B::TileAnimation(index,"")==-1);
            CHECK(B::TileAnimation(index,"012345678901234567890123")==-1);
        }
        {
            AnimTypeClass replacement("B_TILE_SWAP");
            const int index=replacement.Fetch_Heap_ID();
            CHECK(B::TileAnimation(index,"B_TILE_FX")==-1);
            // No explicit flush: the previous destructor must have done it.
            CHECK(B::TileAnimation(-1,"b_tile_swap")==index);
            B::InvalidateAnimationIndex();
            CHECK(B::TileAnimation(-1,"b_tile_swap")==index);
            IsometricTileTypeClass one(ISOTILE_CLEAR,0,0,"B_SAME_A"),two(ISOTILE_CLEAR,0,0,"B_SAME_B");
            strcpy_s(one.TileAnimName,"B_SAME_ANIM");
            strcpy_s(two.TileAnimName,"b_same_anim");
            one.Anim=two.Anim=AnimType(index);
            const int before=AnimTypes.Count();
            IsometricTileTypeClass::Clear_Use_Counts();
            CHECK(AnimTypes.Count()==before+1 && int(one.Anim)==before && two.Anim==one.Anim);
            CHECK(B::TileAnimation(-1,one.TileAnimName)==before);
            IsometricTileTypeClass::Clear_Use_Counts();
            CHECK(AnimTypes.Count()==before+1 && int(two.Anim)==before);
            delete AnimTypes[before];
            CHECK(B::TileAnimation(before,one.TileAnimName)==-1 && AnimTypes.Count()==before);
        }
        AnimTypeClass oneShot("B_ONESHOT");
        oneShot.End=oneShot.LoopEnd=2;
        {
            const int count=Anims.Count();
            Actor promoted;
            promoted.Class=&type;
            promoted.House=&player;
            promoted.Position=actor.Position;
            promoted.IsActive=true;
            promoted.Strength=100;
            promoted.IsInLimbo=false;
            CHECK(B::Ref(&promoted).registration);
            promoted.CurrentRanking=2;
            promoted.Veterancy.Set_Veteran(true);
            AresStatus::Promotion(promoted,true);
            CHECK(promoted.CurrentRanking==1 && Anims.Count()==count+1);
            AresStatus::Promotion(promoted,true);
            CHECK(Anims.Count()==count+1);
            promoted.Veterancy.Set_Elite(true);
            AresStatus::Promotion(promoted,true);
            CHECK(promoted.CurrentRanking==0 && Anims.Count()==count+2);
            promoted.Veterancy.Set_Rookie(true);
            AresStatus::Promotion(promoted,true);
            CHECK(promoted.CurrentRanking==2 && Anims.Count()==count+2);
            promoted.Veterancy.Set_Elite(true);
            AresStatus::Promotion(promoted,true);
            CHECK(Anims.Count()==count+2);
            for (int i=count;i<count+2;++i) {
                auto* fx=Anims[i];
                CHECK(fx->Type==&oneShot && fx->Owner==&player && fx->OwnerObject==&promoted &&
                    fx->AnimationInvoker==&promoted);
                fx->Delete_Me();
            }
            Process_Deferred_Deletion();
            CHECK(Anims.Count()==count);
        }
        {
            const int count=Anims.Count(),savedFrame=Frame;
            VoxelAnimTypeClass debris("B_DEBRIS");
            debris.StartSound=VocType(-1);
            debris.IsMeteor=true;
            debris.TrailerAnim=&oneShot;
            debris.Duration=100;
            VoxelAnimClass piece;
            piece.Class=&debris;
            piece.House=&player;
            piece.ECCounter=87;
            piece.Position=actor.Position;
            piece.BounceClass::Init(Coord(actor.Position.X,actor.Position.Y,1024),0.5,1.4,0,Vector3(0,0,-1),0);
            Frame=101;
            CHECK(piece.Unused1==-1);
            piece.AI();
            CHECK(piece.Unused1==101 && Anims.Count()==count+1 && Anims[count]->Owner==&player);
            Frame=102;
            piece.AI();
            CHECK(Anims.Count()==count+1 && piece.ECCounter==85);
            IStream* stream{};
            SwizzleID hid{},tid{};
            CHECK(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)) &&
                SUCCEEDED(Swizzler.Fetch_Swizzle_ID(&player,&hid)) &&
                SUCCEEDED(Swizzler.Fetch_Swizzle_ID(&debris,&tid)));
            CHECK(SUCCEEDED(piece.Save(stream,FALSE)) && SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)));
            piece.Unused1=-1;
            CHECK(SUCCEEDED(piece.Load(stream)));
            stream->Release();
            CHECK(SUCCEEDED(Swizzler.Here_I_Am(hid,&player)) &&
                SUCCEEDED(Swizzler.Here_I_Am(tid,&debris)) && SUCCEEDED(Swizzler.Reset()));
            CHECK(piece.Unused1==101 && piece.House==&player && piece.Class==&debris);
            Frame=103;
            piece.AI();
            CHECK(Anims.Count()==count+1);
            Frame=104;
            piece.AI();
            CHECK(Anims.Count()==count+2 && Anims[count+1]->Owner==&player);
            Frame=savedFrame;
            Anims[count]->Delete_Me();
            Anims[count+1]->Delete_Me();
            Process_Deferred_Deletion();
            CHECK(Anims.Count()==count);
        }
        RunCase([&] {
            const int count=Anims.Count();
            InfantryTypeClass on("B_DESTROY_ON");
            UnitTypeClass off("B_DESTROY_OFF");
            on.Explosion.Add(&oneShot);
            on.DestroyAnim.Add(&oneShot);
            off.Explosion.Add(&oneShot);
            off.DestroyAnim.Add(&oneShot);
            Actor vehicle;
            vehicle.Class=&off;
            vehicle.House=&player;
            vehicle.IsActive=true;
            vehicle.IsInLimbo=false;
            vehicle.Position=actor.Position;
            vehicle.Destroy();
            CHECK(probe->timing(105)==1 && Anims.Count()==count);
            Trooper other;
            other.Class=&on;
            other.House=&player;
            other.IsActive=true;
            other.IsInLimbo=false;
            other.Position=actor.Position;
            other.Destroy();
            CHECK(probe->timing(104)==1 && Anims.Count()==count+2);
            CHECK(Anims[count]->Type==&oneShot && Anims[count+1]->Type==&oneShot);
            Anims[count]->Delete_Me();
            Anims[count+1]->Delete_Me();
            Process_Deferred_Deletion();
            CHECK(Anims.Count()==count);
            std::puts("b132 vehicle destroy suppression and both nonvehicle effects OK");
        });
        const auto beforeFX=Anims.Count();
        CHECK(GameExtensions::ApplyPhobosEffect(actor,"B_ACTIVE",12,&attacker));
        CHECK(Anims.Count()==beforeFX+1);
        CHECK(GameExtensions::ApplyPhobosEffect(actor,"B_ACTIVE",20,&attacker));
        CHECK(Anims.Count()==beforeFX+1);
        CHECK(GameExtensions::RemovePhobosEffect(actor,"B_ACTIVE",0));
        CHECK(Anims.Count()==beforeFX+2);
        for (int i=beforeFX;i<beforeFX+2;++i) {
            auto* fx=Anims[i];
            CHECK(fx->Type==&oneShot && fx->Owner==actor.House &&
                !fx->OwnerObject && fx->AnimationInvoker==&actor);
            fx->Detach(&actor,true);
            CHECK(!fx->AnimationInvoker && !fx->UnableToContinue);
            fx->Delete_Me();
        }
        Process_Deferred_Deletion();
        CHECK(Anims.Count()==beforeFX);
        {
            AnimTypeClass moving("B_MOTION_FX");
            moving.End=moving.LoopEnd=2;
            auto random=Scen->RandomNumber;
            random(0,1);
            const auto mission=actor.CurrentMission;
            const auto hover=actor.IsMouseHovering;
            actor.CurrentMission=MISSION_MOVE;
            actor.IsMouseHovering=true;
            B::Motion(actor);
            actor.IsMouseHovering=hover;
            actor.CurrentMission=mission;
            probe->read(&stats);
            CHECK(stats.calls[PROBE_EMIT_PRIVATE]==1);
            CHECK(stats.calls[PROBE_EMIT]==2 && stats.calls[PROBE_EMIT_BAD]==1);
            CHECK(Scen->RandomNumber.Diagnostic_State_Hash()==random.Diagnostic_State_Hash());
            CHECK(Anims.Count()==beforeFX+2);
            for (int i=beforeFX;i<beforeFX+2;++i) {
                auto* fx=Anims[i];
                CHECK(fx->Type==&moving && fx->Owner==actor.House && !fx->OwnerObject);
                fx->Delete_Me();
            }
            Process_Deferred_Deletion();
            CHECK(Anims.Count()==beforeFX);
        }
        {
            {
                auto* saved=AudioIDXData::Instance;
                auto* bank=new AudioIDXData{};
                AudioDevice device{};
                ListInit(&device.channelList);
                CHECK(AudioEventSetUp(&device,bank));
                VocEntry sound("B_SILENT_VOC");
                CHECK(sound.Voc && !std::strcmp(sound.Name(),"B_SILENT_VOC"));
                BuildingTypeClass grinder("B_AUDIO_GRIND");
                struct Site final : BuildingClass {
                    ~Site() override { IsInLimbo=true; Class=nullptr; House=nullptr; }
                } site;
                site.Class=&grinder;
                site.House=&player;
                const bool control=player.IsPlayerControl;
                player.IsPlayerControl=true;
                const auto n=probe->timing(158);
                grinder.Grinding=false;
                CHECK(!B::Voice(YR_B_GRINDER_VOICE,&actor,&site));
                grinder.Grinding=true;
                const bool taken=B::Voice(YR_B_GRINDER_VOICE,&actor,&site);
                std::printf("Grinder calls=%u sound=%u name=%s house=%d control=%d type=%d active=%d\n",
                    probe->timing(159),probe->timing(158),sound.Name(),actor.House==&player,
                    actor.House && actor.House->Is_Player_Control(),site.Fetch_RTTI(),B::Enabled(YR_B_VOICE));
                CHECK(taken && probe->timing(158)==n+1);
                CHECK(!B::InVoice() && !B::LocalProvider());
                player.IsPlayerControl=control;
                AudioEventCloseDown();
                AudioIDXData::Instance=saved;
                bank->Destroy();
            }
            VocEntry sound("B_SILENT_VOC");
            CHECK(VocArray.Count()==1 && !sound.Voc);
            AnimTypeClass detached("B_DETACHED");
            detached.End=detached.LoopEnd=2;
            detached.Report=VocType(-1);
            probe->read(&stats);
            const auto sounds=stats.calls[YR_B_SOUND];
            auto* transient=new AnimClass(&detached,Coord(tile.CellID,48));
            probe->read(&stats);
            CHECK(stats.calls[YR_B_SOUND]==sounds+1 && !transient->StartSoundAudioController.GetEvent());
            transient->Owner=&computer;
            transient->Start();
            probe->read(&stats);
            CHECK(stats.calls[YR_B_SOUND]==sounds+1);
            delete transient;
        }
        AnimTypeClass sampleType("B_DRAW");
        sampleType.End=sampleType.LoopEnd=2;
        sampleType.Tiled=true;
        auto* sample=new AnimClass(&sampleType,Coord(tile.CellID,48));
        sample->Owner=&computer;
        {
            const bool ended=sample->UnableToContinue;
            auto checkBatch=[&](int count,unsigned accepted) {
                sample->UnableToContinue=false;
                probe->read(&stats);
                const auto before=stats.calls[YR_B_RECEIPT];
                probe->pulse(8033,count,nullptr);
                CHECK(B::CellPulse(sample));
                probe->read(&stats);
                CHECK(stats.calls[YR_B_RECEIPT]==before+accepted &&
                    bool(sample->UnableToContinue)==(accepted!=0));
            };
            checkBatch(32,32);
            checkBatch(33,33);
            checkBatch(256,256);
            checkBatch(257,0);
            checkBatch(-33,0);
            sample->UnableToContinue=ended;
            probe->pulse(0,0,nullptr);
            std::puts("PASS F026 real pulse 32, 33, 256, overrun and mixed batch");
        }
        B::BindInvoker(*sample,&attacker);
        auto credit=B::Native(YR_B_ANIM_HIT,0,&player,&actor,&attacker);
        HouseClass* receiver=&computer;
        credit.kind=1;
        CHECK(B::AnimCredit(credit,receiver)==11 && receiver==&player);
        receiver=&computer;
        credit.kind=2;
        CHECK(!B::AnimCredit(credit,receiver) && receiver==&computer);
        credit.kind=3;
        CHECK(!B::AnimCredit(credit,receiver) && receiver==&computer);
        credit.kind=4;
        CHECK(!B::AnimCredit(credit,receiver) && receiver==&computer);
        sample->Attach_To(&actor);
        CHECK(sample->AnchorMode==2 && sample->OwnerObject==&actor && sample->Owner==&computer);
        auto floor=actor.Get_Coord();
        floor.Z=Map.Get_Height_GL(floor);
        CHECK(sample->Center_Coord()==floor);
        CHECK(B::ExtendFrame(*sample,-700,0) && !B::ExtendFrame(*sample,700,0));
        CHECK(!B::ExtendFrame(actor,-700,0));
        sample->Detach(&actor,false);
        CHECK(sample->OwnerObject==&actor && sample->AnchorMode==2 && !sample->UnableToContinue);
        actor.IsInLimbo=true;
        CHECK(B::AnimDraw(*sample).value==2);
        actor.IsInLimbo=false;
        auto draw=B::AnimDraw(*sample);
        CHECK(draw.value==1 && draw.dx==13 && draw.dy==1 && draw.count==3);
        const auto cloak=actor.Cloak;
        actor.Cloak=CLOAKING;
        CHECK(B::AnimDraw(*sample).value==2);
        actor.Cloak=cloak;
        sample->TranslucencyLevel=6;
        CHECK(!B::AnimDraw(*sample).value);
        sample->TranslucencyLevel=7;
        CHECK(!B::AnimDraw(*sample).value);
        sample->TranslucencyLevel=8;
        CHECK(!B::AnimDraw(*sample).value);
        sample->Detach(&attacker,false);
        CHECK(sample->AnimationInvoker==&attacker);
        sample->Detach(&attacker,true);
        CHECK(!sample->AnimationInvoker && sample->OwnerObject==&actor && !sample->UnableToContinue);
        sample->Attach_To(nullptr);
        CHECK(!sample->AnchorMode && !sample->OwnerObject && sample->Center_Coord()==floor);
        sample->Attach_To(&actor);
        CHECK(sample->AnchorMode==1 && sample->Center_Coord()==actor.Get_Coord());
        sample->Detach(&actor,true);
        CHECK(!sample->AnchorMode && !sample->OwnerObject && sample->UnableToContinue);
        YR_BReplyV1 palette{sizeof(palette)};
        palette.count=YR_B_PALETTE_FILE;
        palette.palette_file="../bad.pal";
        CHECK(!B::SpritePalette(palette,nullptr));
        palette.palette_file="bad.shp";
        CHECK(!B::SpritePalette(palette,nullptr));
        palette.count=65535;
        CHECK(!B::SpritePalette(palette,nullptr));
        palette.owner=B::HouseKey(&computer);
        ++palette.owner.generation;
        CHECK(!B::AnimPalette(palette));
        sample->Delete_Me();
        Process_Deferred_Deletion();
        RunCase([&] {
            BulletTypeClass parentType("E8_BURST"),childType("E8_CHILD");
            WeaponTypeClass payload("E8_PAYLOAD");
            WarheadTypeClass inert("E8_INERT");
            payload.Bullet=&childType;
            payload.WarheadPtr=&inert;
            payload.Attack=31;
            payload.MaxSpeed=MPHType(40);
            parentType.AirburstWeapon=&payload;
            parentType.IsAirburst=parentType.Splits=false;
            parentType.Cluster=3;
            childType.IsArcing=childType.IsInvisible=false;
            Shot parent;
            parent.Construct(&parentType,&tile,&actor,0,&inert,40,false);
            const Coord from(tile.CellID,400);
            parent.IsActive=true;
            parent.SourceCoords=parent.TargetCoords=from;
            parent.PositionCoord=from;
            parent.Flow.firepower=1.25;
            parent.Flow.critFirepower=1.5;
            const int before=Bullets.Count();
            probe->pulse(53007,0,nullptr);
            probe->read(&stats);
            const auto hits=stats.calls[YR_B_DETONATE], issued=stats.calls[YR_B_CHILD];
            auto expected=Scen->RandomNumber;
            expected(); expected(); expected(); // direction after every detonation, including the last
            parent.Bullet_Explodes(true);
            probe->read(&stats);
            CHECK(stats.calls[YR_B_DETONATE]==hits+3 && stats.calls[YR_B_CHILD]==issued);
            CHECK(Scen->RandomNumber.Diagnostic_State_Hash()==expected.Diagnostic_State_Hash());
            parentType.Splits=true;
            parentType.RetargetAccuracy=1.;
            parent.Bullet_Explodes(true);
            probe->read(&stats);
            CHECK(stats.calls[YR_B_DETONATE]==hits+4 && stats.calls[YR_B_CHILD]==issued+3);
            CHECK(Bullets.Count()==before+2);
            auto* firstChild=Bullets[before];
            auto* secondChild=Bullets[before+1];
            CHECK(firstChild->Class==&childType && secondChild->WeaponType==&payload &&
                firstChild->TarCom==&tile && secondChild->Firing_Unit()==&actor);
            CHECK(firstChild->Strength==31 && secondChild->Flow.firepower==1.25 &&
                firstChild->Flow.critFirepower==1.5 && secondChild->SourceCoords==from);
            secondChild->Release();
            firstChild->Release();
            parentType.Splits=false;
            parentType.IsAirburst=true;
            parentType.AirburstSpread=0.;
            parentType.Cluster=0;
            parent.Bullet_Explodes(true);
            probe->read(&stats);
            CHECK(stats.calls[YR_B_DETONATE]==hits+5 && stats.calls[YR_B_CHILD]==issued+4);
            CHECK(Bullets.Count()==before+1 && Bullets[before]->TarCom==&tile);
            Bullets[before]->Release();
            CHECK(Bullets.Count()==before);
            probe->pulse(0,0,nullptr);
            std::puts("E8 native cluster RNG, split veto, payload inheritance and default airburst OK");
        });
        RunCase([&] {
            BulletTypeClass parentType("E8_SHRAPNEL"), childType("E8_FRAGMENT");
            WeaponTypeClass payload("E8_FRAG_W");
            WarheadTypeClass inert("E8_FRAG_WH");
            payload.Bullet=&childType;
            payload.WarheadPtr=&inert;
            payload.Attack=17;
            payload.MaxSpeed=MPHType(40);
            payload.Range=CELL_LEPTON;
            parentType.ShrapnelWeapon=&payload;
            parentType.ShrapnelCount=1;
            childType.IsArcing=childType.IsInvisible=false;
            const auto rng=Scen->RandomNumber;
            CellClass west,north;
            west.CellID=Cell(9,10);
            north.CellID=Cell(10,9);
            auto* oldWest=Map.Array[slot-1];
            auto* oldNorth=Map.Array[slot-MAP_CELL_W];
            auto* oldOccupier=tile.OccupierPtr;
            Map.Array[slot-1]=&west;
            Map.Array[slot-MAP_CELL_W]=&north;
            struct FilterTarget final : UnitClass {
                ObjectClass* withdraw=nullptr;
                Shot* retire=nullptr;
                ObjectTypeClass const* Class_Of() const override {
                    if (withdraw) withdraw->IsInLimbo=true;
                    if (retire && retire->IsActive) retire->Delete_Me();
                    return UnitClass::Class_Of();
                }
                ~FilterTarget() override { IsInLimbo=true; Class=nullptr; House=nullptr; }
            } ally;
            ally.Class=&type;
            ally.House=actor.House;
            ally.PositionCoord=Coord(west.CellID,0);
            ally.IsActive=true;
            ally.IsInLimbo=false;
            ally.Strength=100;
            BuildingTypeClass wall("E8_FOOTPRINT");
            struct Site final : BuildingClass {
                ~Site() override { IsInLimbo=true; Class=nullptr; House=nullptr; }
            } site;
            site.Class=&wall;
            site.House=&computer;
            site.PositionCoord=Coord(north.CellID,0);
            site.IsActive=true;
            site.IsInLimbo=false;
            site.Strength=100;
            Shot parent;
            parent.Construct(&parentType,&tile,&actor,0,&inert,40,false);
            parent.IsActive=true;
            parent.PositionCoord=Coord(tile.CellID,400);
            const int before=Bullets.Count();
            auto fragments=[&] { probe->read(&stats); return stats.calls[YR_B_FRAGMENT]; };
            auto clear=[&] {
                for (int i=Bullets.Count()-1;i>=before;--i) Bullets[i]->Release();
                CHECK(Bullets.Count()==before);
            };
            const auto calls=fragments();
            probe->pulse(53008,0,nullptr);
            tile.OccupierPtr=nullptr;
            west.OccupierPtr=&ally;
            parent.Shrapnel();
            tile.OccupierPtr=&site;
            parent.Shrapnel();
            CHECK(fragments()==calls && Bullets.Count()==before);
            tile.OccupierPtr=&actor;
            parent.Shrapnel();
            CHECK(fragments()==calls+1 && (Bullets.Count()==before || Bullets[before]->TarCom!=&ally));
            clear();
            // A provider may opt an ally back in. The primary and ordinal are visible to it.
            probe->pulse(53008,1,nullptr);
            parent.Shrapnel();
            CHECK(fragments()==calls+2 && Bullets.Count()==before+1);
            auto* child=Bullets[before];
            CHECK(child->TarCom==&ally && child->Firing_Unit()==&actor && child->WeaponType==&payload &&
                child->Strength==17 && child->Class==&childType && child->SourceCoords==parent.PositionCoord);
            clear();
            west.OccupierPtr=north.OccupierPtr=&site;
            tile.OccupierPtr=&site;
            probe->pulse(53008,3,nullptr);
            parent.Shrapnel();
            CHECK(fragments()==calls+2 && (Bullets.Count()==before || Bullets[before]->TarCom!=&site));
            clear();
            tile.OccupierPtr=&actor;
            parentType.ShrapnelCount=2;
            parent.Shrapnel();
            CHECK(fragments()==calls+3 && Bullets.Count()>=before+1 && Bullets[before]->TarCom==&site);
            CHECK(Bullets.Count()==before+1 || Bullets[before+1]->TarCom!=&site);
            clear();
            probe->pulse(53008,2,nullptr);
            parent.Shrapnel();
            CHECK(fragments()==calls+5 && Bullets.Count()==before+2 &&
                Bullets[before]->TarCom==&site && Bullets[before+1]->TarCom==&site);
            clear();
            // A type query during filtering can reenter game code. The candidate
            // is still registered but no longer on the map by the time we fire.
            parentType.ShrapnelCount=1;
            probe->pulse(53008,1,nullptr);
            west.OccupierPtr=&ally;
            north.OccupierPtr=nullptr;
            int rolls[250]={0,0,1,2}; // invalid (-2,-2), then west (-1,0)
            CHECK(Scen->RandomNumber.Restore_Replay_State(0,103,rolls));
            auto expected=Scen->RandomNumber;
            expected(-2,2); expected(-2,2);
            ally.withdraw=&ally;
            parent.Shrapnel();
            CHECK(ally.IsInLimbo && Bullets.Count()==before &&
                Scen->RandomNumber.Diagnostic_State_Hash()==expected.Diagnostic_State_Hash());
            ally.withdraw=nullptr;
            parent.Shrapnel();
            CHECK(Bullets.Count()==before+1 && Bullets[before]->TarCom==&west &&
                Bullets[before]->WeaponType==&payload && Bullets[before]->Firing_Unit()==&actor);
            clear();
            ally.IsInLimbo=false;
            ally.retire=&parent;
            const auto stop=Scen->RandomNumber.Diagnostic_State_Hash();
            parent.Shrapnel();
            CHECK(parent.retired==1 && Bullets.Count()==before && Scen->RandomNumber.Diagnostic_State_Hash()==stop);
            ally.retire=nullptr;
            tile.OccupierPtr=oldOccupier;
            west.OccupierPtr=north.OccupierPtr=nullptr;
            Map.Array[slot-1]=oldWest;
            Map.Array[slot-MAP_CELL_W]=oldNorth;
            Scen->RandomNumber=rng;
            probe->pulse(0,0,nullptr);
            std::puts("E8 native shrapnel gate, ally override, footprints, callback retirement and ground RNG OK");
        });
        CHECK(SUCCEEDED(CoRevokeClassObject(cookie)));
        CoUninitialize();
    }
    std::puts("secondary ownership and exact destination OK");
    {
        YR_BLauncherV1 launcher{{sizeof(launcher)}};
        actor.BurstIndex=3;
        CHECK(B::Operations()->actor(&fresh,-1,&launcher.base) && launcher.base.struct_size==sizeof(launcher));
        CHECK(launcher.burst==3 && launcher.weapon_burst==0 && launcher.veteran==1.);
        actor.BurstIndex=0;
        const auto rot=projectile.ROT;
        const auto level=projectile.Level;
        const auto fuel=projectile.IsFueled;
        projectile.IsInvisible=true;
        projectile.Level=true;
        projectile.IsFueled=false;
        projectile.ROT=1;
        Shot virtualShot;
        const Coord origin(tile.CellID,128);
        virtualShot.Construct(&projectile,&tile,&actor,174,&wh,20,false);
        virtualShot.IsActive=true;
        CHECK(virtualShot.Unlimbo(origin,TVelocity3D<double>(20.,0.,0.)));
        CHECK(virtualShot.SourceCoords==origin && virtualShot.PositionCoord.X==origin.X+11 &&
            virtualShot.PositionCoord.Z==98 && virtualShot.Velocity.X==37.);
        virtualShot.AI();
        CHECK(!virtualShot.retired && virtualShot.PositionCoord.X==origin.X+30 && virtualShot.PositionCoord.Z==0);
        CHECK(virtualShot.TargetCoords==Coord(2612,2675,47));
        projectile.IsFueled=true;
        // Rebase twice with less remaining fuel than the origin displacement.
        // A stale reference must leave the previous precise point in place.
        virtualShot.Range=5;
        probe->pulse(53004,1,nullptr);
        virtualShot.AI();
        CHECK(!virtualShot.retired && virtualShot.Range==5 && virtualShot.TargetCoords==Coord(2612,2675,47));
        CHECK(virtualShot.PositionCoord==Coord(origin.X+42,origin.Y,61) && virtualShot.SourceCoords==origin);
        CHECK(virtualShot.LastMapCoords==virtualShot.PositionCoord.As_Cell() && virtualShot.Velocity.Magnitude()==0.);
        probe->pulse(53004,0,nullptr);
        virtualShot.AI();
        CHECK(!virtualShot.retired && virtualShot.Range==5 && virtualShot.PositionCoord==Coord(origin.X+54,origin.Y,61));
        CHECK(virtualShot.TarCom==&actor && virtualShot.TargetCoords==actor.Center_Coord());
        probe->pulse(0,0,nullptr);
        virtualShot.AI();
        CHECK(virtualShot.retired==1 && virtualShot.Range==0);
        Map.Remove(&virtualShot);
#include "yrpp_b3_final_shot.inc"
#include "yrpp_b3_p5_shot.inc"
        projectile.IsInvisible=false;
        RunCase([&] {
            Shot through;
            projectile.IsFueled=true;
            probe->pulse(53005,0,nullptr);
            through.Construct(&projectile,&tile,&actor,177,&wh,20,false);
            through.IsActive=true;
            CHECK(through.Unlimbo(origin,TVelocity3D<double>(40.,0.,0.)));
            through.Range=52;
            probe->read(&stats);
            const auto collisions=stats.calls[YR_B_COLLISION];
            through.AI();
            CHECK(!through.retired && !through.ImpactClipped && through.Range==12);
            CHECK(through.PositionCoord==Coord(origin.X+20,origin.Y,origin.Z));
            through.AI();
            CHECK(through.retired==1 && through.ImpactClipped && !through.Range);
            CHECK(through.PositionCoord==Coord(origin.X+26,origin.Y,origin.Z));
            probe->read(&stats);
            CHECK(stats.calls[YR_B_COLLISION]==collisions+2);
            CHECK(B::UnitRule(YR_B_RULE_PURSUIT,actor,nullptr,0,0,1)==1);
            Map.Remove(&through);
            probe->pulse(0,0,nullptr);
            std::puts("E8 two clipped segments, pierce then terminal at fuel limit OK");
        });
        RunCase([&] {
            AnimTypeClass pre("E8_PREIMPACT");
            pre.End=pre.LoopEnd=2;
            const auto saved=wh.Impact;
            wh.Impact.HasPreAnim=wh.Impact.Moves=true;
            wh.Impact.PreAnim=&pre;
            const int tracked=AnimPtrTracker.Count();
            const int effects=Anims.Count();
            for (int clipped : {0,1}) {
                Shot delayed;
                projectile.IsFueled=clipped!=0;
                probe->pulse(53006,clipped,nullptr);
                delayed.Construct(&projectile,&tile,&actor,177,&wh,20,false);
                delayed.IsActive=true;
                CHECK(delayed.Unlimbo(origin,TVelocity3D<double>(20.,0.,0.)));
                delayed.Range=6;
                delayed.AI();
                auto* anim=delayed.NextAnim;
                CHECK(anim && anim->Type==&pre && delayed.SpawnNextAnim && !delayed.retired);
                CHECK(delayed.ImpactClipped==clipped && AnimPtrTracker.Count()==tracked && Anims.Count()==effects+1);
                const Coord contact(origin.X+(clipped ? 6 : 20),origin.Y,origin.Z);
                const Coord moved(origin.X+75,origin.Y+8,origin.Z+15);
                anim->PositionCoord=moved;
                delayed.Assign_Target(nullptr);
                delayed.AI();
                CHECK(delayed.NextAnim==anim && !delayed.retired && delayed.PositionCoord==contact);
                anim->Delete_Me();
                Process_Deferred_Deletion();
                CHECK(!delayed.NextAnim && delayed.SpawnNextAnim && Anims.Count()==effects);
                CHECK(delayed.PositionCoord==(clipped ? contact : moved));
                CHECK(clipped ? delayed.TarCom==nullptr : delayed.TarCom==&tile);
                delayed.AI();
                CHECK(delayed.retired==1 && !delayed.SpawnNextAnim && AnimPtrTracker.Count()==tracked);
                CHECK(B::UnitRule(YR_B_RULE_PURSUIT,actor,nullptr,0,0,1)==1);
                Map.Remove(&delayed);
                probe->pulse(0,0,nullptr);
            }
            wh.Impact=saved;
            std::puts("E8 delayed shot follows detached animation unless range clipped OK");
        });
        projectile.ROT=rot;
        projectile.Level=level;
        projectile.IsFueled=fuel;
    }
    {
        auto invalid=B::Event(YR_B_TERMINAL,0);
        invalid.data.flight.damage=175;
        CHECK(!B::Decide(invalid).value);
        probe->read(&stats);
        const auto initial=stats.calls[YR_B_DETONATE];
        Shot impact;
        impact.Construct(&projectile,&tile,&actor,175,&wh,20,false);
        impact.IsActive=true;
        CHECK(impact.Unlimbo(Coord(tile.CellID,128),TVelocity3D<double>(20.,0.,0.)));
        const int sx=Map.ScreenX,sy=Map.ScreenY;
        Map.ScreenX=Map.ScreenY=0;
        wh.ShakeXlo=2;
        wh.ShakeXhi=6;
        wh.ShakeYlo=8;
        wh.ShakeYhi=10;
        const auto flashes=stats.calls[YR_B_FLASH];
        impact.AI();
        probe->read(&stats);
        CHECK(!Map.ScreenX && !Map.ScreenY && stats.calls[YR_B_FLASH]==flashes+1);
        wh.ShakeXlo=wh.ShakeYlo=wh.ShakeXhi=wh.ShakeYhi=0;
        Map.ScreenX=sx;
        Map.ScreenY=sy;
        Combat_Lighting(Coord(tile.CellID,128),108,&wh,true,1);
        probe->read(&stats);
        CHECK(stats.calls[YR_B_FLASH]==flashes+2);
        CHECK(B::AllowFlash(YR_B_COMBAT_LIGHT,nullptr,{},109,1));
        {
            unsigned flags=14;
            const auto rng=Scen->RandomNumber.Diagnostic_State_Hash();
            CHECK(B::LightStyle(&wh,{},671,false,true,flags) && flags==1);
            CHECK(!B::LightStyle(&wh,{},672,true,true,flags));
            CHECK(!B::LightStyle(&wh,{},673,false,true,flags));
            B::LightStyle(&wh,{},674,true,true,flags);
            const auto count=SpotLights.Count();
            Combat_Lighting(Coord(tile.CellID,128),672,&wh,true,2);
            CHECK(SpotLights.Count()==count);
            Combat_Lighting(Coord(tile.CellID,128),671,&wh,true,14);
            CHECK(SpotLights.Count()==count+1);
            delete SpotLights[count];
            CHECK(SpotLights.Count()==count && Scen->RandomNumber.Diagnostic_State_Hash()==rng);
            unsigned mixed=0xAEu;
            CHECK(B::LightStyle(&wh,{},671,false,false,mixed) && mixed==0xA1u);
            Combat_Lighting(Coord(tile.CellID,128),671,nullptr,false,1);
            CHECK(SpotLights.Count()==count);
            Combat_Lighting(Coord(tile.CellID,128),671,nullptr,true,1);
            CHECK(SpotLights.Count()==count+1);
            if (SpotLights.Count()>count) delete SpotLights[count];
            CHECK(SpotLights.Count()==count && Scen->RandomNumber.Diagnostic_State_Hash()==rng);
        }
        Map.Remove(&impact);
        probe->read(&stats);
        CHECK(impact.retired==1 && !impact.Strength && stats.calls[PROBE_TERMINAL]==1);
        Shot silent;
        silent.Construct(&projectile,&tile,&actor,176,&wh,20,false);
        silent.IsActive=true;
        CHECK(silent.Unlimbo(Coord(tile.CellID,128),TVelocity3D<double>(20.,0.,0.)));
        silent.AI();
        Map.Remove(&silent);
        probe->read(&stats);
        CHECK(silent.retired==1 && stats.calls[YR_B_DETONATE]==initial+1);
    }
    {
        AnimTypeClass fx("B_IMPACT_FX"),smallFx("B_SMALL_FX");
        fx.End=fx.LoopEnd=smallFx.End=smallFx.LoopEnd=2;
        fx.ZAdjust=-42;
        WarheadTypeClass artWH("B_HIT_ART");
        artWH.IsConventional=true;
        artWH.ExplosionSet.Add(&fx);
        const Coord origin(tile.CellID,0);
        CHECK(Combat_Anim(34,&artWH,LAND_WATER,origin)==&smallFx);
        CHECK(Combat_Anim(-35,&artWH,LAND_WATER,origin)==&fx);
        CHECK(Combat_Anim(34,&artWH,LAND_NONE,origin)==&fx);
        RunCase([&] {
            const auto saved=Scen->RandomNumber;
            auto expected=saved;
            const auto splashCount=Rule->SplashList.Count();
            Rule->SplashList.Add(&fx);
            const auto* fallback=Rule->SplashList[std::min<int>(812/35,splashCount)];
            CHECK(!Combat_Anim(811,&artWH,LAND_WATER,origin));
            CHECK(Combat_Anim(812,&artWH,LAND_WATER,origin)==fallback);
            CHECK(Combat_Anim(813,&artWH,LAND_WATER,origin)==&smallFx);
            CHECK(Combat_Anim(815,&artWH,LAND_WATER,origin)==Rule->SplashList[std::min<int>(815/35,splashCount)]);
            CHECK(Combat_Anim(INT_MIN,&artWH,LAND_WATER,origin)==&fx);
            CHECK(!Combat_Anim(0,&artWH,LAND_WATER,origin) && !Combat_Anim(1,nullptr,LAND_WATER,origin));
            const auto previousBridge=tile.IsUnderBridge;
            tile.IsUnderBridge=true;
            CHECK(Combat_Anim(34,&artWH,LAND_WATER,origin)==&fx);
            tile.IsUnderBridge=previousBridge;
            Coord air=origin;
            air.Z=Map.Get_Height_GL(origin)+LEVEL_LEPTON_H*2;
            CHECK(Combat_Anim(34,&artWH,LAND_WATER,air)==&fx);
            CHECK(Scen->RandomNumber.Diagnostic_State_Hash()==expected.Diagnostic_State_Hash());
            const auto* selected=expected(0,1) ? &fx : &smallFx;
            CHECK(Combat_Anim(814,&artWH,LAND_WATER,origin)==selected);
            CHECK(Scen->RandomNumber.Diagnostic_State_Hash()==expected.Diagnostic_State_Hash());
            const auto* priorLightning=Rule->LightningWarhead;
            const auto* priorBolt=Rule->WeatherConBoltExplosion;
            Rule->LightningWarhead=&artWH;
            Rule->WeatherConBoltExplosion=&smallFx;
            CHECK(Combat_Anim(35,&artWH,LAND_WATER,origin)==&fx);
            CHECK(Combat_Anim(35,&artWH,LAND_CLEAR,origin)==&smallFx);
            Rule->LightningWarhead=priorLightning;
            Rule->WeatherConBoltExplosion=priorBolt;
            Rule->SplashList.Delete_Index(splashCount);
            Scen->RandomNumber=saved;
        });
        const int n=Anims.Count();
        auto hit=[&](int damage) {
            Shot shot;
            shot.Construct(&projectile,&tile,&actor,damage,&artWH,20,false);
            shot.IsActive=true;
            CHECK(shot.Unlimbo(Coord(tile.CellID,128),TVelocity3D<double>(20.,0.,0.)));
            shot.Detonate(origin);
            Map.Remove(&shot);
        };
        auto clearArt=[&]() {
            for (int i=n;i<Anims.Count();++i) Anims[i]->Delete_Me();
            Process_Deferred_Deletion();
            CHECK(Anims.Count()==n);
        };
#include "yrpp_b3_expiry_check.inc"
#include "yrpp_b3_air_check.inc"
#include "yrpp_b3_special_check.inc"
    RunCase([&] {
#include "yrpp_b3_pod_check.inc"
    });
    RunCase([&] {
#include "yrpp_b3_mount_check.inc"
    });
    RunCase([&] {
#include "yrpp_b3_rig_check.inc"
    });
    RunCase([&] {
#include "yrpp_b3_image_check.inc"
    });
    RunCase([&] {
#include "yrpp_b3_slots_check.inc"
    });
    RunCase([&] {
        std::puts("begin b3_wreck_check");
#include "yrpp_b3_wreck_check.inc"
    });
    RunCase([&] {
        std::puts("begin b3_extra_check");
#include "yrpp_b3_extra_check.inc"
    });
    RunCase([&] {
#include "yrpp_b3_art_check.inc"
    });
        hit(0);
        CHECK(Anims.Count()==n+2);
        CHECK(Anims[n]->Type==&fx && Anims[n]->ZAdjust==-27 && Anims[n]->Position==origin);
        CHECK(Anims[n+1]->AnimationInvoker==&actor && Anims[n+1]->Owner==actor.House);
        clearArt();
        hit(1);
        CHECK(Anims.Count()==n+1 && Anims[n]->ZAdjust==fx.ZAdjust);
        clearArt();
        hit(2);
        CHECK(Anims.Count()==n+1 && Anims[n]->Type==&fx && Anims[n]->ZAdjust==Get_Explosion_Z(origin));
        clearArt();
        hit(3);
        CHECK(Anims.Count()==n);
        hit(8);
        CHECK(Anims.Count()==n+1 && Anims[n]->ZAdjust==-27 && Anims[n]->Position!=origin);
        clearArt();
        hit(9);
        CHECK(Anims.Count()==n+1 && Anims[n]->ZAdjust==Get_Explosion_Z(origin));
        clearArt();
        artWH.MinDebris=artWH.MaxDebris=3;
        const auto land=tile.Land;
        tile.Land=LAND_WATER;
        hit(4);
        CHECK(Anims.Count()==n);
        tile.Land=land;
        hit(4);
        CHECK(Anims.Count()==n+3 && Anims[n]->Owner==actor.House &&
            Anims[n]->AnimationInvoker==&actor && Anims[n]->Position==Coord(tile.CellID,128));
        clearArt();
        Tactical tactical;
        auto* prior=TacticalMap;
        TacticalMap=&tactical;
        VoxelAnimTypeClass debris("B_METAL");
        debris.Duration=100;
        debris.MaxXYVel=2.;
        debris.MinZVel=1.;
        debris.MaxZVel=2.;
        debris.MinAngularVelocity=0;
        debris.MaxAngularVelocity=1;
        debris.StartSound=VocType(-1);
        artWH.DebrisTypes.Add(&debris);
        const int nv=VoxelAnims.Count();
#include "yrpp_b3_death_check.inc"
        hit(5);
        CHECK(VoxelAnims.Count()==nv+1 && VoxelAnims[nv]->House==actor.House);
        delete VoxelAnims[nv];
        hit(6);
        CHECK(VoxelAnims.Count()==nv+3);
        while (VoxelAnims.Count()>nv) delete VoxelAnims[nv];
        debris.MaxXYVel=0;
        hit(6);
        CHECK(VoxelAnims.Count()==nv);
        debris.MaxXYVel=2.;
        artWH.MaxDebris=4;
        hit(7);
        artWH.DebrisMaximums.Add(0);
        hit(7);
        CHECK(VoxelAnims.Count()==nv && Anims.Count()==n);
        AnimTypeClass falling("B_LAND");
        falling.End=falling.LoopEnd=2;
        falling.Warhead=&artWH;
        artWH.MaxDebris=artWH.MinDebris=0;
        auto landPiece=[&](int damage,bool meteor) {
            falling.Damage=damage;
            auto* piece=new AnimClass(&falling,origin);
            piece->HasExtras=true;
            piece->Owner=actor.House;
            B::BindInvoker(*piece,&actor,actor.House);
            piece->Bounce.Init(origin,0.,1.4,0.,Vector3(0,0,-1),0.);
            falling.IsMeteor=meteor;
            piece->AI();
            falling.IsMeteor=false;
            Process_Deferred_Deletion();
        };
        CHECK(!B::ExtraShadow(YR_B_ANIMATION,falling.Fetch_Heap_ID(),falling.Name()));
        CHECK(B::ExtraShadow(YR_B_ANIMATION,fx.Fetch_Heap_ID(),fx.Name()));
        tile.Land=LAND_WATER;
        landPiece(1,false);
        CHECK(Anims.Count()==n+2 && Anims[n]->Type==&smallFx && Anims[n+1]->Type==&fx);
        CHECK(Anims[n+1]->Owner==actor.House && Anims[n+1]->AnimationInvoker==&actor);
        clearArt();
        landPiece(1,true);
        CHECK(Anims.Count()==n+1 && Anims[n]->Type==&fx);
        clearArt();
        landPiece(4,false);
        CHECK(Anims.Count()==n);
        probe->read(&stats);
        const auto explosions=stats.calls[YR_B_DETONATE];
        // Without a registered factory, the landing must stay on damage-only
        // fallback. Then exercise the actual in-process bullet factory.
        landPiece(2,false);
        probe->read(&stats);
        CHECK(stats.calls[YR_B_DETONATE]==explosions && Anims.Count()==n);
        CHECK(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
        DWORD landingCookie{};
        CHECK(SUCCEEDED(CoRegisterClassObject(CLSID_BulletClass,new TClassFactory<BulletClass>,
            CLSCTX_INPROC_SERVER,REGCLS_MULTIPLEUSE,&landingCookie)));
        const auto liveBullets=Bullets.Count();
        landPiece(2,false);
        probe->read(&stats);
        CHECK(stats.calls[YR_B_DETONATE]==explosions+1 && Bullets.Count()==liveBullets);
        clearArt();
        VoxelAnimTypeClass rock("B_LAND");
        rock.StartSound=rock.StopSound=VocType(-1);
        rock.Warhead=&artWH;
        auto landVoxel=[&](int damage,bool meteor,int height=0) {
            rock.Damage=damage;
            rock.IsMeteor=meteor;
            auto* piece=new VoxelAnimClass;
            piece->Class=&rock;
            piece->House=actor.House;
            piece->ECCounter=1;
            const Coord location(tile.CellID,height);
            piece->Position=location;
            piece->BounceClass::Init(location,0.,1.4,0.,Vector3(0,0,-1),0.);
            piece->AI();
            Process_Deferred_Deletion();
            CHECK(VoxelAnims.Count()==nv);
        };
        CHECK(!B::ExtraShadow(YR_B_DEBRIS,rock.Fetch_Heap_ID(),rock.Name()));
        landVoxel(1,false);
        CHECK(Anims.Count()==n+2 && Anims[n]->Type==&smallFx && Anims[n+1]->Type==&fx &&
            Anims[n+1]->Owner==actor.House && Anims[n+1]->Position.Z==10);
        clearArt();
        landVoxel(1,true);
        CHECK(Anims.Count()==n+1 && Anims[n]->Type==&fx && Anims[n]->Position.Z==5);
        clearArt();
        landVoxel(2,true);
        probe->read(&stats);
        CHECK(stats.calls[YR_B_DETONATE]==explosions+2 && Bullets.Count()==liveBullets);
        clearArt();
        rock.ExpireAnim=&smallFx;
        landVoxel(0,false,BRIDGE_LEPTON_HEIGHT);
        CHECK(Anims.Count()==n+1 && Anims[n]->Type==&smallFx && Anims[n]->ZAdjust==-30);
        clearArt();
        CHECK(SUCCEEDED(CoRevokeClassObject(landingCookie)));
        CoUninitialize();
        tile.Land=land;
        falling.ExpireAnim=&smallFx;
        landPiece(3,false);
        CHECK(Anims.Count()==n+1 && Anims[n]->Type==&smallFx && !Anims[n]->AnimationInvoker);
        clearArt();
        TacticalMap=prior;
    }
    probe->read(&stats);
    const auto priorUpdates=stats.calls[YR_B_UPDATE];
    const auto systemBirths=stats.calls[YR_B_SPAWN],systemDeaths=stats.calls[YR_B_DESTROY];
    ParticleTypeClass dust("B_PARTICLE");
    dust.MaxEC=10;
    dust.BehavesLike=BEHAVIOR_NONE;
    CHECK(dust.Fetch_ID()==-1);
    {
        ParticleClass p(&dust,Coord(tile.CellID,32),Coord(tile.CellID,48));
        CHECK(!B::AllowAlpha(p) && B::AllowAlpha(actor));
        p.Motion_AI();
    }
    probe->read(&stats);
    CHECK(stats.calls[YR_B_ALPHA]==1);
    CHECK(stats.calls[YR_B_SPAWN]==systemBirths+1 && stats.calls[YR_B_UPDATE]==priorUpdates+1 && stats.calls[YR_B_DESTROY]==systemDeaths+1);
    {
        Tactical tactical;
        player.IsPlayerControl=true;
        {
            VocEntry sound("B_SILENT_VOC");
            const auto saved=AllowVoice;
            AllowVoice=true;
            const auto rank=actor.Veterancy.Experience;
            const auto voice=actor.QueuedVoiceIndex;
            actor.QueuedVoiceIndex=UINT_MAX;
            actor.Veterancy.Set_Elite(true);
            CHECK(B::Voice(YR_B_ATTACK_VOICE,&actor,&attacker,3) && !actor.QueuedVoiceIndex);
            CHECK(!B::Voice(YR_B_ATTACK_VOICE,&actor,&attacker,0));
            actor.Veterancy.Set_Rookie(true);
            CHECK(!B::Voice(YR_B_ATTACK_VOICE,&actor,&attacker,3));
            actor.QueuedVoiceIndex=UINT_MAX;
            CHECK(B::ReadyVoice(&actor,&attacker) && !actor.QueuedVoiceIndex);
            probe->read(&stats);
            const auto positional=stats.calls[YR_B_SOUND];
            CHECK(!B::ReadyVoice(&actor,nullptr));
            probe->read(&stats);
            CHECK(stats.calls[YR_B_SOUND]==positional+1);
            actor.Veterancy.Experience=rank;
            actor.QueuedVoiceIndex=voice;
            InfantryTypeClass multiple("B_MULTIPLE");
            Trooper speaker;
            speaker.Class=&multiple;
            speaker.House=&player;
            speaker.Strength=100;
            speaker.IsActive=true;
            speaker.IsInLimbo=false;
            speaker.Veterancy.Set_Elite(true);
            speaker.chosen=3;
            speaker.QueuedVoiceIndex=UINT_MAX;
            speaker.Response_Attack(&attacker);
            CHECK(!speaker.QueuedVoiceIndex);
            AircraftTypeClass lift("B_CARRY");
            AircraftClass plane;
            plane.House=&player;
            plane.Class=&lift;
            plane.IsActive=true;
            plane.Strength=10;
            lift.MaxStrength=100;
            CHECK(B::Picture(YR_B_VOXEL,&plane,1,1000).image==3);
            plane.Strength=40;
            CHECK(B::Picture(YR_B_SHP,&plane,1,1000).image==2);
            plane.Strength=50;
            CHECK(!B::Picture(YR_B_VOXEL,&plane,1,1000).image);
            plane.Strength=10;
            plane.IsInLimbo=false;
            {
                struct Art : ShapeSet { Art(){ Flags=0; Count=12; Width=Height=32; } } art;
                AircraftTypeClass alt("B_AIR_ART");
                const auto voxel=lift.IsVoxel;
                lift.IsVoxel=alt.IsVoxel=false;
                lift.MaxStrength=83;
                alt.ImageAllocated=false;
                alt.ImageData=reinterpret_cast<SHPStruct*>(&art);
                CHECK(B::UnitArt(plane,false,11)==&alt && !B::UnitArt(plane,false,12));
                alt.ImageData=nullptr;
                lift.IsVoxel=voxel;
                lift.MaxStrength=100;
            }
            plane.NavCom=&actor;
            lift.IsCarryall=true;
            plane.QueuedVoiceIndex=UINT_MAX;
            plane.Response_Move();
            CHECK(!plane.QueuedVoiceIndex);
            lift.IsCarryall=false;
            CHECK(!B::Voice(YR_B_MOVE_VOICE,&plane,nullptr));
            plane.NavCom=nullptr;
            plane.IsInLimbo=true;
            plane.Class=nullptr;
            plane.House=nullptr;
            AllowVoice=saved;
        }
        wh.Malicious=true;
        rules.MaxDamage=500;
        const auto priorArmor=stats.calls[YR_B_ARMOR];
        actor.TechnoClass::Berzerk=true;
        rules.IronCurtainColor=-1;
        rules.BerserkColor=0;
        rules.ColorAdd[0]=RGBClass(255,128,8);
        CHECK(B::Tint(actor,0)==0xfc01);
        rules.BerserkColor=16;
        CHECK(B::Tint(actor,212)==212);
        actor.TechnoClass::Berzerk=false;
        CHECK(B::Tint(actor,419)==419);
        {
            int light=1000;
            unsigned short color=33;
            B::Colorize(actor,YR_B_COLOR_SHP,true,light,color);
            CHECK(light==1000 && color==33);
            B::Colorize(actor,YR_B_COLOR_SHP,false,light,color);
            CHECK(light==1150 && color==0x4210);
            color=77;
            B::Colorize(actor,YR_B_COLOR_SHP,false,light,color);
            CHECK(light==1150 && color==77);
            color=0;
            const auto observer=Session.MultiplayerObserver;
            Session.MultiplayerObserver=true;
            B::Colorize(actor,YR_B_COLOR_VOXEL,false,light,color);
            CHECK(light==1300 && color==0x07e0);
            Session.MultiplayerObserver=observer;
            const auto iron=actor.IronCurtainTimer;
            const int force=actor.ForceShielded;
            actor.IronCurtainTimer=10;
            actor.ForceShielded=0;
            B::Colorize(actor,YR_B_COLOR_TURRET,false,light,color);
            CHECK(light==1000 && color==0xf800);
            actor.ForceShielded=1;
            light=3980;
            B::Colorize(actor,YR_B_COLOR_VEHICLE,false,light,color);
            CHECK(light==4000 && color==0x001f);
            actor.IronCurtainTimer=iron;
            actor.ForceShielded=force;
            color=3;
            light=539;
            Actor foreign;
            foreign.Class=&type;
            foreign.House=&computer;
            foreign.IsActive=true;
            foreign.IsInLimbo=false;
            foreign.Position=actor.Position;
            CHECK(B::Ref(&foreign).registration);
            B::Colorize(foreign,YR_B_COLOR_ATTACHMENT,false,light,color);
            CHECK(light==539 && color==3);
        }
        YR_BPointV1 endpoint{};
        CHECK(B::Operations()->endpoint(&fresh,nullptr,-1,&endpoint));
        CHECK(!B::Operations()->endpoint(&prior,nullptr,-1,&endpoint));
        CHECK(!B::Operations()->endpoint(&fresh,nullptr,INT_MAX,&endpoint));
        B::CombatPreview(&actor,&attacker,&player,&wh,8,0);
        B::CombatPreview(&actor,&attacker,&player,&wh,0,0);
        B::CombatPreview(&actor,&attacker,&player,&wh,-8,0);
        probe->read(&stats);
        CHECK(stats.calls[YR_B_ALERT_PREVIEW]==1 && stats.calls[YR_B_ARMOR]==priorArmor);
        B::CombatNotice(&actor,&attacker,nullptr,&wh,7);
        B::CombatNotice(&actor,&attacker,&player,&wh,0);
        actor.House=&computer;
        B::CombatNotice(&actor,&attacker,&player,&wh,7);
        actor.House=&player;
        probe->read(&stats);
        CHECK(stats.calls[YR_B_ALERT]==1 && stats.calls[PROBE_ALERT]==1);
        {
            BuildingClass structure;
            structure.Class=&site;
            structure.House=&player;
            structure.Strength=100;
            structure.IsActive=true;
            structure.IsInLimbo=false;
            structure.Position=Coord(tile.CellID,0);
            {
                int x=90,y=60;
                structure.IsSelected=true;
                structure.CurrentWeaponNumber=0;
                CHECK(B::Ref(&structure).registration && B::BadgePosition(structure,{site,&player,false},x,y,40,20));
                CHECK(B::Ring(structure,false));
                structure.House=&computer;
                CHECK(!B::Ring(structure,true));
                const auto observing=Session.MultiplayerObserver;
                Session.MultiplayerObserver=true;
                CHECK(B::Ring(structure,false));
                Session.MultiplayerObserver=observing;
                structure.House=&player;
                const auto dim=site.Lepton_Dimensions();
                const auto corner=Tactical::Rectangular_To_Isometric(Point2D(-dim.X/2,dim.Y/2));
                CHECK(x==47+corner.X/256 && y==24+corner.Y/256-Tactical::Z_Lepton_To_Pixel(dim.Z)+site.PixelSelectionBracketDelta);
                structure.IsSelected=false;
                BombListClass list;
                BombClass planted;
                WeaponTypeClass ivan("B_IVAN");
                planted.OwnerHouse=&computer;
                planted.Target=&structure;
                planted.TickSound=-1;
                structure.AttachedBomb=&planted;
                CHECK(!B::BombCenter(structure,true) && !B::BombCenter(structure,false));
                planted.SourceWeapon=&ivan;
                CHECK(B::BombCenter(structure,true) && B::BombCenter(structure,false));
                list.Add_Bomb(&planted);
                auto refresh=[&]{ list.UpdateDelay=0; list.Update(); return bool(structure.BombVisible); };
                CHECK(!refresh());
                Actor eye;
                UnitTypeClass detector("B_EYE");
                detector.BombSight=2;
                eye.Class=&detector;
                eye.IsActive=true;
                eye.IsInLimbo=false;
                eye.House=&player;
                eye.Strength=100;
                eye.Position=structure.Position+Coord(512,0,0);
                list.AddDetector(&eye);
                CHECK(refresh());
                ++eye.Position.X;
                CHECK(!refresh());
                --eye.Position.X;
                eye.House=&computer;
                CHECK(!refresh());
                eye.House=&player;
                eye.IsInLimbo=true;
                CHECK(!refresh());
                list.RemoveDetector(&eye);
                const auto observer=Session.MultiplayerObserver;
                Session.MultiplayerObserver=true;
                CHECK(refresh());
                Session.MultiplayerObserver=observer;
                planted.OwnerHouse=&player;
                CHECK(refresh());
                structure.IsInLimbo=true;
                CHECK(!refresh() && !B::BombCenter(structure,false));
                structure.IsInLimbo=false;
                list.Bombs.Delete(&planted);
                auto* oldWH=rules.IvanWarhead;
                rules.IvanWarhead=nullptr;
                planted.Detonate();
                rules.IvanWarhead=oldWH;
                CHECK(!structure.AttachedBomb && !structure.BombVisible && planted.Harmless && !planted.Target);
                CHECK(!B::BombCenter(structure,true));
            }
            {
                AnimTypeClass sparkle("B_SPARKLE");
                sparkle.End=sparkle.LoopEnd=2;
                const auto count=Anims.Count();
                const int slots=site.MaxNumberOccupants,frame=Frame;
                auto* oldArt=rules.ChronoSparkle1;
                rules.ChronoSparkle1=&sparkle;
                site.MaxNumberOccupants=2;
                site.MuzzleFlash[0]=site.MuzzleFlash[1]=Point2D(0,0);
                Frame=12;
                CHECK(!B::BuildingSparkles(structure,0) && !B::BuildingSparkles(structure,4));
                CHECK(!B::BuildingSparkles(structure,1) && !B::BuildingSparkles(structure,5));
                CHECK(Anims.Count()==count);
                CHECK(B::BuildingSparkles(structure,2) && Anims.Count()==count+1);
                CHECK(Anims[count]->PositionCoord==structure.Center_Coord());
                CHECK(B::BuildingSparkles(structure,3) && Anims.Count()==count+3);
                CHECK(Anims[count+1]->ZAdjust==-200 && Anims[count+2]->PositionCoord==structure.Center_Coord());
                Frame=13;
                CHECK(B::BuildingSparkles(structure,3) && Anims.Count()==count+3);
                // Only custom slot 10 is due at frame 13, period 23.
                CHECK(B::BuildingSparkles(structure,23) && Anims.Count()==count+4);
                CHECK(Anims[count+3]->ZAdjust==-200);
                structure.IsInLimbo=true;
                CHECK(!B::BuildingSparkles(structure,23));
                structure.IsInLimbo=false;
                Frame=frame;
                site.MaxNumberOccupants=slots;
                rules.ChronoSparkle1=oldArt;
                for (int i=count;i<count+4;++i) Anims[i]->Delete_Me();
                Process_Deferred_Deletion();
                CHECK(Anims.Count()==count);
            }
    B::LayerInput(structure,&structure,nullptr,&computer);
    probe->read(&stats);
    CHECK(stats.calls[PROBE_EDIT_SPY]==1);
    const auto spyTarget=B::Ref(&structure);
    CHECK(B::Operations()->effect_layer(&spyTarget,0,&nextLayer) &&
        nextLayer.source_kind==YR_B_ORIGIN_TECHNO && nextLayer.origin_id==structure.Fetch_ID() &&
        nextLayer.invoker_id==structure.Fetch_ID() && nextLayer.house_id==player.Fetch_ID());
    CHECK(GameExtensions::CommandDetach(structure,false,ending,1)==1);
            CHECK(B::RevealRadius(structure,0)==0);
            CHECK(B::RevealRadius(structure,10)==10);
            CHECK(B::RevealRadius(structure,11)==11);
        CHECK(B::RevealRadius(structure,MAP_CELL_W)==MAP_CELL_W);
        CHECK(B::RevealRadius(structure,MAP_CELL_W+1)==-1);
        CHECK(B::RevealRadius(structure,-1)==-1);
            CHECK(B::RevealRadius(actor,4)==-1);
            CHECK(B::SightAudience::Choice()==-1);
            {
                B::SightAudience add(actor,2,false);
                CHECK(B::SightAudience::Choice()==1);
                {
                    B::SightAudience nested(actor,3,true);
                    CHECK(B::SightAudience::Choice()==-1);
                }
                CHECK(B::SightAudience::Choice()==1);
            }
            CHECK(B::SightAudience::Choice()==-1);
            auto click=B::Native(YR_B_POINTER,1,&player,&actor);
            click.kind=6;
            B::Audience(click,actor);
            CHECK(click.data.audience.relation==1 && !B::Reduce(click,0,1));
            actor.House=&computer;
            B::Audience(click,actor);
            CHECK(click.data.audience.subject.id==computer.Fetch_ID() && B::Reduce(click,0,1));
            {
                B::SightAudience remove(actor,3,false);
                CHECK(B::SightAudience::Choice()==0);
            }
            actor.House=&player;
            {
                const auto dest=B::Ref(&structure);
                const auto wasBunker=site.Bunker;
                const auto wasEligible=type.Bunkerable;
                const auto turret=type.IsTurretEquipped;
                const auto speed=type.Speed;
                auto* priorGun=type.Weapons[0].Weapon;
                WeaponTypeClass weapon("B_ADMIT");
                weapon.WarheadPtr=&wh;
                weapon.Bullet=&projectile;
                type.Weapons[0].Weapon=&weapon;
                site.Bunker=true;
                type.Bunkerable=type.IsTurretEquipped=true;
                type.Speed=SPEED_TRACK;
                structure.ActuallyPlacedOnMap=true;
                YR_BResponderV1 answer{{{sizeof(answer)}}};
                auto& info=answer.detail.base;
                CHECK(B::Operations()->tactics(&fresh,&dest,YR_B_PROBE_ENTRY,-1,&info));
                CHECK(!B::Operations()->tactics(&fresh,&dest,YR_B_PROBE_BRIDGE,-1,&info));
                CHECK(B::Operations()->tactics(&fresh,&dest,YR_B_PROBE_BRIDGE|YR_B_PROBE_ENTRY,-1,&info));
                CHECK(!(answer.site_flags&(YR_B_SITE_BRIDGE_HUT|YR_B_SITE_CAN_REPAIR)));
                CHECK(info.capacity==1 && info.occupants==0 && info.occupy==1 && (answer.site_flags&YR_B_SITE_BUNKER));
                structure.BunkerLinkedItem=&actor;
                CHECK(B::Operations()->tactics(&fresh,&dest,YR_B_PROBE_ENTRY,-1,&info));
                CHECK(info.occupants==1 && !info.occupy && (answer.site_flags&YR_B_SITE_LINKED_ACTOR));
                structure.BunkerLinkedItem=nullptr;
                type.Bunkerable=false;
                CHECK(B::Operations()->tactics(&fresh,&dest,YR_B_PROBE_ENTRY,-1,&info) && !info.occupy);
                type.Weapons[0].Weapon=priorGun;
                site.Bunker=wasBunker;
                type.Bunkerable=wasEligible;
                type.IsTurretEquipped=turret;
                type.Speed=speed;
                structure.ActuallyPlacedOnMap=false;
                YR_BApproachV1 reach{sizeof(reach)};
                CHECK(!B::Operations()->approach(&fresh,10,10,0,2,&reach));
                CHECK(!B::Operations()->approach(&fresh,-1,10,0,0,&reach));
                CHECK(!B::Operations()->approach(&prior,10,10,0,0,&reach));
            }
            const auto size=site.Size;
            auto* undeploy=site.UndeploysInto;
            site.Size=BSizeType(0);
            site.UndeploysInto=nullptr;
            B::CombatNotice(&structure,&attacker,&player,&wh,8);
            site.UndeploysInto=&type;
            B::CombatNotice(&structure,&attacker,&player,&wh,9);
            probe->read(&stats);
            CHECK(stats.calls[YR_B_ALERT]==3 && stats.calls[PROBE_ALERT]==7);
            structure.House=&computer;
            const auto lane=site.ToBuild;
            site.ToBuild=RTTI_UNITTYPE;
            const bool naval=site.Naval;
            site.Naval=false;
            CHECK(B::ParallelLine(structure,type,false)==1 && B::ParallelLine(structure,type,true)==-1);
            CHECK(!B::ParallelLine(structure,site,true));
            site.Naval=true;
            CHECK(B::ParallelLine(structure,type,false)==1 && !B::ParallelLine(structure,type,true));
            site.Naval=naval;
            structure.IsInLimbo=true;
            CHECK(!B::ParallelLine(structure,type,true));
            structure.IsInLimbo=false;
            const TechnoTypeClass* orderType=&type;
            {
                B::Offer invalid(structure,orderType);
                CHECK(orderType==&type && !invalid.changed);
            }
            site.ToBuild=lane;
            site.BuildCat=5;
            Cell proposal(10,10);
            const auto originalMode=Session.Type;
            Session.Type=GAME_SKIRMISH;
            CHECK(!B::AllowSite(computer,site,proposal));
            CHECK(B::AllowSite(computer,site,Cell(10,11)) && B::AllowSite(player,site,proposal));
            Session.Type=originalMode;
            CHECK(!B::ProposeSite(computer,site,proposal) && proposal==Cell(10,10));
            probe->read(&stats);
            CHECK(stats.calls[YR_B_OFFER]==1 && stats.calls[YR_B_OFFER_RESULT]==1 && stats.calls[YR_B_SITE]==1);
            double multiplier=-1.;
            int64_t bonus=-1;
            const auto ai=B::HouseKey(&computer);
            CHECK(B::Operations()->grid(ai,site.Fetch_Heap_ID(),{2650,2650,0},&multiplier,&bonus)==1);
            CHECK(multiplier==1. && bonus==0);
            CHECK(!B::Operations()->grid(ai,site.Fetch_Heap_ID(),{-1,2650,0},&multiplier,&bonus));
            CHECK(!B::Operations()->grid(ai,-1,{2650,2650,0},&multiplier,&bonus));
            auto& nodes=computer.Base.Nodes;
            const auto ordinal=nodes.Count();
            CHECK(nodes.Add(BaseNodeClass(site.HeapID,Cell(10,10))));
            nodes[ordinal].Attempts=3;
#include "yrpp_b2_planning_check.inc"
            B::UpgradeNode stale(&computer,&nodes[ordinal],&site,true);
            nodes[ordinal].CellID=Cell(9,9);
            stale.Placed();
            CHECK(!nodes[ordinal].Placed && nodes[ordinal].Attempts==3);
            B::UpgradeNode good(&computer,&nodes[ordinal],&site,true);
            good.Placed();
            good.Placed();
            CHECK(nodes[ordinal].Placed && !nodes[ordinal].Attempts);
            probe->read(&stats);
            CHECK(stats.calls[YR_B_UPGRADE_NODE]==1);
            nodes.Delete_Index(ordinal);
            site.BuildCat=oldCategory;
            site.Size=size;
            site.UndeploysInto=undeploy;
            structure.IsInLimbo=true;
            structure.Class=nullptr;
            structure.House=nullptr;
        }
        CHECK(B::LocalKey(94,8) && B::KeyHeld(94));
        CHECK(B::LocalKey(94,0));
        B::ReleaseKey(95);
        CHECK(B::KeyHeld(94));
        B::ReleaseKey(94);
        B::ReleaseKey(94);
        CHECK(!B::KeyHeld(94) && B::LocalKey(94,8));
        B::ReleaseKey(0);
        probe->read(&stats);
        CHECK(stats.calls[PROBE_HOLD_COMMIT]==2);
        CHECK(!B::KeyHeld(94) && stats.calls[YR_B_KEY_RELEASE]==2 && stats.calls[PROBE_KEY_CANCEL]==1);
        CHECK(B::SidebarWheel(false,10,10) && !B::SidebarWheel(true,10,10));
        CHECK(B::SidebarWheel(true,31,10) && B::SidebarWheel(true,10,99));
        {
            auto& beacons=BeaconManager;
            const int h=player.HeapID;
            CHECK(!beacons.AllocatedCount && h>=0 && h<8 && Houses[h]==&player);
            CHECK(B::BeaconKey(false) && B::BeaconKey(true));
            CHECK(!B::OpenBeaconSlot(h) && !B::OpenBeaconSlot(-1));
            beacons.PlaceBeacon(h,actor.Position,2);
            beacons.PlaceBeacon(h,actor.Position,0);
            beacons.PlaceBeacon(h,actor.Position,1);
            CHECK(!beacons.CanPlaceBeacon(h));
            Session.MultiplayerObserver=1;
            CHECK(!B::BeaconKey(true) && !B::OpenBeaconSlot(h));
            Session.MultiplayerObserver=0;
            const auto playMode=Session.Play;
            Session.Play=true;
            CHECK(!B::BeaconKey(false) && !B::OpenBeaconSlot(h));
            Session.Play=playMode;
            CHECK(!B::OpenBeaconSlot(computer.HeapID) && beacons.AllocatedCount==3);
            CHECK(B::OpenBeaconSlot(h) && !beacons.Beacons[h][2] && beacons.AllocatedCount==2);
            beacons.PlaceBeacon(h,actor.Position);
            beacons.DeleteBeacon(h,0);
            beacons.PlaceBeacon(h,actor.Position);
            CHECK(B::OpenBeaconSlot(h) && !beacons.Beacons[h][1]);
            beacons.Reset();
            CHECK(!beacons.AllocatedCount && !B::OpenBeaconSlot(h));
            beacons.PlaceBeacon(h,actor.Position,1);
            beacons.PlaceBeacon(h,actor.Position,2);
            beacons.PlaceBeacon(h,actor.Position,0);
            beacons.PlaceBeacon(h,actor.Position,1);
            CHECK(B::OpenBeaconSlot(h) && !beacons.Beacons[h][2]);
            beacons.Reset();
        }
        CHECK(B::RadarOrigin(0,0,16,172)==13);
        CHECK(B::RadarOrigin(1,1,16,172)==14);
        CHECK(B::RadarOrigin(3,2,16,172)==31);
        CHECK(B::RadarOrigin(4,0,16,172)==16 && B::RadarOrigin(-1,0,16,172)==16);
        CHECK(B::RadarOrigin(0,0,16,132)==16 && B::RadarOrigin(0,0,16,160)==16);
        actor.IsSelected=true;
        const auto costBefore=type.Cost;
        type.Cost=123;
        strcpy_s(type.GroupAs,"B_GROUP");
        CurrentObject.Add(&actor);
        CHECK(!B::LocalKey(81,1) && CurrentObject.Count()==1);
        CHECK(B::LocalKey(81,0) && CurrentObject.Count()==1);
        CHECK(!B::LocalKey(82,0));
        Session.MultiplayerObserver=1;
        CHECK(!B::LocalKey(81,0));
        Session.MultiplayerObserver=0;
        CHECK(B::LocalKey(83,0) && !actor.IsSelected);
        probe->read(&stats);
        CHECK(stats.calls[PROBE_GROUP]>=3);
        CHECK(stats.calls[PROBE_KEY_COMMIT]==1 && stats.calls[PROBE_KEY_REJECT]==1);
        CHECK(stats.calls[PROBE_KEY_EMPTY]==1);
        const auto inPlay=actor.IsInPlayfield;
        const auto known=actor.IsDiscoveredByPlayer;
        const auto savedMission=actor.CurrentMission;
        actor.IsInPlayfield=true;
        actor.IsDiscoveredByPlayer=true;
        actor.CurrentMission=MISSION_GUARD;
        auto& layer=DisplayClass::Layer[LAYER_AIR];
        CHECK(layer.Add(&actor));
        CHECK(actor.Is_Players_Army() && actor.CanBeSelectedNow());
        CHECK(!B::LocalKey(86,0) && !CurrentObject.Count());
        CHECK(B::LocalKey(84,0) && actor.IsSelected && CurrentObject.Count()==1);
        CHECK(B::LocalKey(84,0) && CurrentObject.Count()==1);
        actor.Unselect();
        actor.IsInLimbo=true;
        CHECK(B::LocalKey(85,0) && !CurrentObject.Count());
        CHECK(!B::LocalKey(87,0) && !CurrentObject.Count());
        actor.IsInLimbo=false;
        actor.House=&computer;
        CHECK(B::LocalKey(85,0) && !CurrentObject.Count());
        CHECK(!B::LocalKey(87,0) && !CurrentObject.Count());
        actor.House=&player;
        const auto miner=type.Harvester;
        type.Harvester=true;
        actor.CurrentMission=MISSION_UNLOAD;
        CHECK(type.Dock.Add(&site));
        const int dock=site.Fetch_Heap_ID();
        player.ABQuantity.Increment(dock);
        CHECK(B::LocalKey(88,0));
        player.ABQuantity.Decrement(dock);
        CHECK(B::LocalKey(89,0));
        type.Dock.Delete_Index(type.Dock.Count()-1);
        type.Harvester=miner;
        actor.CurrentMission=MISSION_GUARD;
        auto* surface=CompositeSurface;
        CompositeSurface=DSurface::Create_Memory_Surface(160,90);
        CHECK(CompositeSurface);
        const auto pt=tactical.Coord_To_Pixel_Absolute(actor.Get_Coord());
        const auto beforeX=tactical.TacPixelX,beforeY=tactical.TacPixelY;
        tactical.TacPixelX=pt.X-160;
        tactical.TacPixelY=pt.Y-90;
        CHECK(B::LocalKey(93,0));
        actor.MindControlledByAUnit=true;
        CHECK(B::LocalKey(91,0) && !B::LocalKey(90,0));
        actor.MindControlledByAUnit=false;
        actor.MindControlledBy=&attacker;
        --tactical.TacPixelX;
        CHECK(B::LocalKey(92,0) && !B::LocalKey(90,0));
        ++tactical.TacPixelX;
        CHECK(B::LocalKey(90,0) && actor.IsSelected && CurrentObject.Count()==1);
        actor.Unselect();
        actor.MindControlledBy=nullptr;
        CHECK(B::LocalKey(93,0) && !B::LocalKey(90,0));
        tactical.TacPixelX=beforeX;
        tactical.TacPixelY=beforeY;
        delete CompositeSurface;
        CompositeSurface=surface;
        CHECK(layer.Delete(&actor));
        CHECK(B::LocalKey(85,0) && !CurrentObject.Count());
        probe->read(&stats);
        CHECK(stats.calls[PROBE_IDLE]==2 && stats.calls[PROBE_MISS]==3);
        actor.IsInPlayfield=inPlay;
        actor.IsDiscoveredByPlayer=known;
        actor.CurrentMission=savedMission;
        type.Cost=costBefore;
        type.GroupAs[0]=0;
        CHECK(!CurrentObject.Count());
    }
    std::puts("particle lifetime, key snapshot, observer rejection OK");
    {
        const auto local=Map.LocalRect;
        Map.LocalRect=Rect(0,0,12,12);
        const auto oldOverlay=tile.Overlay;
        const auto oldData=tile.OverlayData;
        const auto oldSlope=tile.Ramp;
        const auto oldLand=tile.Land;
        const auto oldTile=tile.ITType;
        const auto build=Ground[LAND_CLEAR].Build;
        Ground[LAND_CLEAR].Build=true;
        tile.Land=LAND_CLEAR;
        tile.Overlay=OVERLAY_NONE;
        tile.ITType=ISOTILE_NONE;
        IsometricTileTypeClass empty(ISOTILE_CLEAR,0,0,"B_EMPTY");
        TiberiumClass other("B_ROCK"),ore("B_ORE");
#include "yrpp_b2_map_check.inc"
        OverlayTypeClass images[20];
        for (auto& image:images) image.IsTiberium=true;
        ore.Overlay=images;
        ore.Variety=ore.FrameCount=12;
        ore.CreditValue=10;
        tile.Ramp=0;
        CHECK(tile.Can_Tiberium_Germinate(&ore));
        tile.Ramp=1;
        CHECK(!tile.Can_Tiberium_Germinate(nullptr) && !B::OreRamp(&other,1));
        CHECK(tile.Can_Tiberium_Germinate(&ore));
        CHECK(Which_Tiberium_Type(images[12].HeapID)==ore.HeapID);
        other.Overlay=&images[13];
        other.Variety=1;
        CHECK(!tile.Can_Tiberium_Germinate(&ore));
        other.Overlay=nullptr;
        images[13].IsTiberium=false;
        CHECK(!tile.Can_Tiberium_Germinate(&ore));
        images[13].IsTiberium=true;
        tile.Ramp=3;
        CHECK(!tile.Can_Tiberium_Germinate(&ore));
        tile.Ramp=4;
        CHECK(tile.Can_Tiberium_Germinate(&ore));
        tile.Ramp=5;
        CHECK(!tile.Can_Tiberium_Germinate(&ore));
        tile.Ramp=0;
        tile.Overlay=images[0].HeapID;
        tile.OverlayData=3;
        {
            WarheadTypeClass mapFx("B_MAPFX");
            mapFx.SpreadFactor=.001f;
            const Coord at(tile.CellID);
            const auto before=Scen->RandomNumber.Diagnostic_State_Hash();
            auto* prior=TacticalMap;
            Tactical tactical;
            TacticalMap=&tactical;
#include "yrpp_b2_harvest_live.inc"
            const bool chain=images[0].IsChainReaction;
            images[0].IsChainReaction=false;
            Explosion_Damage(at,20,&actor,&mapFx,true,&player);
            CHECK(tile.OverlayData==1 && tile.Overlay==images[0].HeapID);
            images[0].IsChainReaction=true;
            Explosion_Damage(at,21,&actor,&mapFx,true,&player);
            CHECK(tile.OverlayData==1);
            images[0].IsChainReaction=chain;
            tile.OverlayData=3;
            TacticalMap=nullptr;
            const auto ambient=Scen->AmbientLight,desired=Scen->DesiredAmbientLight,now=Scen->CurrentAmbientLight;
            const auto light=Scen->NormalLighting;
            const YR_BPointV1 spot{at.X,at.Y,at.Z};
            B::MapImpact(mapFx,&actor,&player,spot,22);
            CHECK(Scen->AmbientLight==72 && Scen->NormalLighting.BlueTint==121 &&
                Scen->NormalLighting.RedTint==light.RedTint && Scen->NormalLighting.GreenTint==light.GreenTint);
            B::MapImpact(mapFx,&actor,&player,spot,23);
            CHECK(Scen->AmbientLight==72 && Scen->NormalLighting.RedTint==light.RedTint);
            Scen->AmbientLight=ambient;
            Scen->CurrentAmbientLight=now;
            Scen->DesiredAmbientLight=desired;
            Scen->NormalLighting=light;
            TacticalMap=prior;
            CHECK(Scen->RandomNumber.Diagnostic_State_Hash()==before);
            auto event=B::Event(YR_B_MAP_IMPACT);
            event.data.map_impact.warhead="B_MAPFX";
            event.data.map_impact.crate_count=18;
            YR_BMapChangeV1 change{};
            static int samples=0;
            const auto roll=+[] { ++samples; return .25; };
            for (int n : {23,24,25,27}) {
                event.data.map_impact.damage=n;
                CHECK(!B::ChooseMapChange(event,roll,change));
            }
            event.data.map_impact.damage=26;
            CHECK(!B::ChooseMapChange(event,nullptr,change) && !samples);
            CHECK(B::ChooseMapChange(event,roll,change) && change.crate==1 && samples==1);
        }
        const bool growth=Scen->IsTibGrowth,spread=Scen->Special.IsTSpread;
        Scen->IsTibGrowth=Scen->Special.IsTSpread=true;
        const int zones=Map.CellZoneCount;
        auto* zoneList=Map.CellZones;
        auto* subzoneList=Map.CellSubzones;
        CellZoneStruct zone{};
        CellSubzoneStruct subzone{};
        Map.CellZones=&zone;
        Map.CellSubzones=&subzone;
        Map.CellZoneCount=1;
        const auto cliff=rules.CliffBackImpassability;
        rules.CliffBackImpassability=0;
        tile.Ramp=1;
        CHECK(tile.Can_Tiberium_Grow() && tile.Can_Tiberium_Spread());
        tile.Recalc_Attributes();
        CHECK(tile.Overlay==images[0].HeapID && tile.OverlayData==3);
        tile.Ramp=3;
        CHECK(!tile.Can_Tiberium_Grow() && !tile.Can_Tiberium_Spread());
        tile.Recalc_Attributes();
        CHECK(tile.Overlay==OVERLAY_NONE && !tile.OverlayData);
        {
            WarheadTypeClass crateFx("B_MAPFX");
            crateFx.SpreadFactor=.001f;
            OverlayTypeClass wood("B_WOOD"),water("B_WATER");
            wood.IsCrate=water.IsCrate=true;
            wood.Land=LAND_CLEAR;
            water.Land=LAND_WATER;
            const auto* savedWood=rules.WoodCrateImg;
            const auto* savedWater=rules.WaterCrateImg;
            const auto track=Ground[LAND_CLEAR].Cost[SPEED_TRACK];
            auto* previous=TacticalMap;
            Tactical display;
            TacticalMap=&display;
            tile.Ramp=0;
            tile.Land=LAND_CLEAR;
            Ground[LAND_CLEAR].Cost[SPEED_TRACK]=1;
            rules.WoodCrateImg=&wood;
            rules.WaterCrateImg=&water;
            auto* freeSlot=Map.Free_Crate_Slot();
            CHECK(freeSlot && !freeSlot->Is_Valid() && tile.Overlay==OVERLAY_NONE);
            const Coord at(tile.CellID);
            const int init=ScenarioInit;
            Explosion_Damage(at,26,&actor,&crateFx,false,&player);
            CHECK(freeSlot->Is_Here(tile.CellID) && tile.Overlay==wood.HeapID &&
                (tile.OverlayData==1 || tile.OverlayData==2) && ScenarioInit==init);
            const auto reward=tile.OverlayData;
            auto* next=Map.Free_Crate_Slot();
            CHECK(next && next!=freeSlot && !next->Create_Crate(tile.CellID));
            CHECK(!next->Is_Valid() && tile.OverlayData==reward && ScenarioInit==init);
            CHECK(freeSlot->Remove_It() && !freeSlot->Remove_It() && tile.Overlay==OVERLAY_NONE);
            tile.Ramp=5;
            CHECK(!freeSlot->Create_Crate(tile.CellID) && !freeSlot->Is_Valid() && ScenarioInit==init);
            tile.Ramp=0;
            rules.WoodCrateImg=nullptr;
            Explosion_Damage(at,26,&actor,&crateFx,false,&player);
            CHECK(!freeSlot->Is_Valid() && tile.Overlay==OVERLAY_NONE);
            Process_Deferred_Deletion();
            rules.WoodCrateImg=savedWood;
            rules.WaterCrateImg=savedWater;
            Ground[LAND_CLEAR].Cost[SPEED_TRACK]=track;
            TacticalMap=previous;
        }
        rules.CliffBackImpassability=cliff;
        Map.CellZoneCount=zones;
        Map.CellZones=zoneList;
        Map.CellSubzones=subzoneList;
        tile.Overlay=images[0].HeapID;
        tile.OverlayData=3;
        tile.Ramp=0;
        Scen->IsTibGrowth=growth;
        Scen->Special.IsTSpread=spread;
        RGBClass low,high;
        tile.Cell_Color(low,high);
        CHECK(low==RGBClass(87,19,239) && high==low);
        tile.OverlayData=4;
        tile.Cell_Color(low,high);
        CHECK(low==RGBClass(170,170,130) && high==low);
        {
            AnimTypeClass fx("B_ORE_FX");
            fx.HideIfNoOre=true;
            fx.End=fx.LoopEnd=20;
            auto* indicator=new AnimClass(&fx,Coord(tile.CellID,0));
            indicator->AI();
            CHECK(!indicator->Invisible);
            tile.OverlayData=3;
            indicator->AI();
            CHECK(indicator->Invisible);
            tile.OverlayData=7;
            indicator->AI();
            CHECK(indicator->Invisible);
            indicator->Delete_Me();
            Process_Deferred_Deletion();
        }
        auto seed=B::Native(YR_B_SOW,0);
        seed.data.scene.resource=Tiberiums.Count();
        seed.instance=-2;
        CHECK(!B::Decide(seed).value);
        seed.instance=1;
        CHECK(B::Decide(seed).value==1);
        {
            struct Frames : ShapeSet { Frames(){ Flags=0; Count=16; Width=Height=32; } } art;
            TerrainTypeClass tree("B_GROW");
            tree.ImageData=reinterpret_cast<SHPStruct*>(&art);
            tree.ImageAllocated=false;
            tree.IsAnimated=true;
            tree.IsTiberiumSpawn=false;
            TerrainClass plant(&tree,CELL_NONE);
            plant.PositionCoord=Coord(tile.CellID,0);
            plant.Strength=37;
            const auto localScheme=player.Scheme,ownerScheme=computer.Scheme;
            player.Scheme=3;
            computer.Scheme=7;
            const auto land=B::Sprite(YR_B_GROUND,plant.Fetch_ID(),173,2,0,0,500,&computer,&plant);
            CHECK(land.value==2 && land.count==YR_B_PALETTE_FILE && land.owner.slot==8 &&
                land.dx==computer.HeapID && land.dy==37);
            const auto bare=B::Sprite(0,-1,173,3,0,0,500);
            CHECK(bare.value==3 && bare.count==YR_B_PALETTE_FILE && bare.owner.slot==4 && bare.dx==-1);
            player.Scheme=localScheme;
            computer.Scheme=ownerScheme;
            plant.IsActive=true;
            auto advance=[&](int start) {
                plant.Set_Rate(1);
                plant.Timer=0;
                plant.Set_Stage(start);
                plant.AI();
            };
            advance(1);
            CHECK(plant.Fetch_Stage()==2);
            advance(2);
            CHECK(!plant.Fetch_Stage() && !plant.Fetch_Rate());
            {
                namespace T=YR::ECS::TerrainTurn;
                int queries=0;
                const auto subscribe=[&] { ++queries; return true; };
                CHECK(!T::OnPlacement(false,false,subscribe) && T::OnPlacement(true,true,subscribe) && !queries);
                CHECK(T::OnPlacement(false,true,subscribe) && queries==1);
                CHECK(T::FireSlot(0,0)<0 && !T::FireSlot(1,1) && !T::FireSlot(2,2) && T::FireSlot(3,-1)==1);
                const auto probability=tree.AnimationProbability;
                const auto rate=tree.AnimationRate;
                const auto prior=Scen->RandomNumber;
                auto reference=prior;
                tree.AnimationProbability=0;
                plant.AI();
                reference();
                CHECK(!plant.Fetch_Rate() && !plant.Has_Changed() &&
                    Scen->RandomNumber.Diagnostic_State_Hash()==reference.Diagnostic_State_Hash());
                tree.AnimationProbability=1;
                tree.AnimationRate=5;
                plant.AI();
                reference();
                CHECK(plant.Fetch_Rate()==5 && !plant.Fetch_Stage() &&
                    Scen->RandomNumber.Diagnostic_State_Hash()==reference.Diagnostic_State_Hash());
                plant.AI();
                CHECK(!plant.Has_Changed() && Scen->RandomNumber.Diagnostic_State_Hash()==reference.Diagnostic_State_Hash());
                Scen->RandomNumber=prior;
                tree.AnimationProbability=probability;
                tree.AnimationRate=rate;
                plant.Set_Rate(0);
            }
            tree.IsTiberiumSpawn=true;
            auto stream=Scen->RandomNumber;
            advance(2);
            CHECK(!plant.Fetch_Stage() && !plant.Fetch_Rate() && tile.OverlayData==7);
            CHECK(Scen->RandomNumber.Diagnostic_State_Hash()!=stream.Diagnostic_State_Hash());
            Tactical tactical;
            auto* priorTactical=TacticalMap;
            TacticalMap=&tactical;
            const auto dimensions=TacticalDimensions;
            const int oldX=tactical.TacPixelX,oldY=tactical.TacPixelY;
            TacticalDimensions=Rect(0,0,800,600);
            tactical.TacPixelX=tactical.TacPixelY=0;
            CHECK(B::AllowFlash(YR_B_SHAKE,&wh,{0,0,0},607,0));
            tactical.TacPixelX=1;
            CHECK(!B::AllowFlash(YR_B_SHAKE,&wh,{0,0,0},607,0));
            tactical.TacPixelX=1000;
            CHECK(!B::AllowFlash(YR_B_SHAKE,&wh,{0,0,0},607,0));
            tactical.TacPixelX=oldX;
            tactical.TacPixelY=oldY;
            TacticalDimensions=dimensions;
            Map.CellZones=&zone;
            Map.CellSubzones=&subzone;
            Map.CellZoneCount=1;
            rules.CliffBackImpassability=0;
            tile.Overlay=OVERLAY_NONE;
            tile.OverlayData=0;
            tile.Land=LAND_CLEAR;
            tile.Ramp=1;
            CHECK(Map.Is_Valid(tile.CellID) && tile.Can_Tiberium_Germinate(&ore));
            advance(2);
            CHECK((tile.Overlay==images[12].HeapID || tile.Overlay==images[13].HeapID) &&
                  tile.OverlayData==3 && tile.Tiberium_Type_Here()==ore.HeapID);
            Process_Deferred_Deletion();
            ++ScenarioInit;
            tree.IsAnimated=false;
            tree.IsImmune=false;
            tree.IsTiberiumSpawn=false;
            tree.MaxStrength=80;
            WarheadTypeClass axe("B_AXE");
            axe.IsWoodDestroyer=true;
            auto* trunk=new TerrainClass(&tree,CELL_NONE);
            trunk->PositionCoord=plant.PositionCoord;
            trunk->IsActive=true;
            CHECK(B::Sprite(YR_B_GROUND,trunk->Fetch_ID(),tree.Fetch_Heap_ID(),1,0,0,500,nullptr,trunk).value==1);
            int hit=40;
            trunk->Take_Damage(hit,0,&axe,nullptr,true,false,nullptr);
            CHECK(trunk->Strength==40 && !trunk->Is_Animating());
            CHECK(B::Sprite(YR_B_GROUND,trunk->Fetch_ID(),tree.Fetch_Heap_ID(),1,0,0,500,nullptr,trunk).value==4);
            CHECK(probe->crumble);
            const auto startSound=probe->crumble();
            probe->read(&stats);
            const auto sound=stats.calls[YR_B_BREAK_SOUND],anim=stats.calls[YR_B_BREAK_ANIM];
            hit=50;
            CHECK(trunk->Take_Damage(hit,0,&axe,nullptr,true,false,nullptr)==RESULT_DESTROYED);
            CHECK(trunk->IsActive && trunk->Is_Animating() && !trunk->Fetch_Stage() &&
                trunk->IsSubmittedToLayer && trunk->Fetch_Rate()==2);
            hit=40;
            CHECK(trunk->Take_Damage(hit,0,&axe,nullptr,true,false,nullptr)!=RESULT_DESTROYED);
            CHECK(probe->crumble()==startSound+1);
            trunk->Timer=0;
            trunk->AI();
            probe->read(&stats);
            CHECK(trunk->IsActive && trunk->Fetch_Stage()==1 &&
                stats.calls[YR_B_BREAK_SOUND]==sound && stats.calls[YR_B_BREAK_ANIM]==anim);
            trunk->Timer=0;
            trunk->AI();
            probe->read(&stats);
            CHECK(!trunk->IsActive && !trunk->IsSubmittedToLayer &&
                stats.calls[YR_B_BREAK_SOUND]==sound+1 && stats.calls[YR_B_BREAK_ANIM]==anim+1);
            Process_Deferred_Deletion();
            trunk=new TerrainClass(&tree,CELL_NONE);
            trunk->PositionCoord=plant.PositionCoord;
            trunk->IsActive=true;
            hit=90;
            CHECK(trunk->Take_Damage(hit,0,&axe,nullptr,true,false,nullptr)==RESULT_DESTROYED);
            CHECK(trunk->IsSubmittedToLayer);
            trunk->Delete_Me();
            CHECK(!trunk->IsSubmittedToLayer);
            Process_Deferred_Deletion();
            probe->read(&stats);
            CHECK(stats.calls[YR_B_BREAK_SOUND]==sound+1 && stats.calls[YR_B_BREAK_ANIM]==anim+1);
            {
                // Two image frames cannot define a custom crumble segment.
                // Let the last real fire animation wake a dormant native tree.
                struct FireFrames : ShapeSet { FireFrames() { Flags=0; Count=2; Width=Height=32; } } fallback;
                tree.ImageData=reinterpret_cast<SHPStruct*>(&fallback);
                tree.Armor=ARMOR_WOOD;
                const auto prior=Scen->RandomNumber;
                const int count=Anims.Count(), awake=Logic.Count();
                const auto customSounds=probe->crumble();
                AnimTypeClass ember("B_TREE_FIRE");
                ember.End=ember.LoopEnd=2;
                ember.MiddleFrameIndex=-1;
                auto* burnt=new TerrainClass(&tree,CELL_NONE);
                burnt->PositionCoord=plant.PositionCoord;
                burnt->IsActive=true;
                burnt->IsInLimbo=false;
                CHECK(!rules.TreeFire.Count() && !burnt->Catch_Fire() && Anims.Count()==count);
                CHECK(rules.TreeFire.Add(&ember) && burnt->Catch_Fire() && !burnt->Catch_Fire());
                CHECK(Anims.Count()==count+1 && Anims[count]->OwnerObject==burnt && !burnt->IsSubmittedToLayer);
                burnt->Strength=0;
                Anims[count]->Delete_Me();
                Process_Deferred_Deletion();
                CHECK(Anims.Count()==count && burnt->IsSubmittedToLayer && burnt->Is_Animating() &&
                    burnt->Fetch_Rate()==2 && !burnt->Fetch_Stage() && Logic.Count()==awake+1);
                burnt->Fire_Out();
                CHECK(Logic.Count()==awake+1 && probe->crumble()==customSounds);
                burnt->IsInLimbo=true; // CELL_NONE did not acquire an actual map footprint.
                burnt->Timer=0;
                burnt->AI();
                CHECK(!burnt->IsActive && !burnt->IsSubmittedToLayer && Logic.Count()==awake);
                Process_Deferred_Deletion();
                rules.TreeFire.Delete_Index(0);
                Scen->RandomNumber=prior;
                tree.ImageData=reinterpret_cast<SHPStruct*>(&art);
            }
            --ScenarioInit;
            rules.CliffBackImpassability=cliff;
            Map.CellZoneCount=zones;
            Map.CellZones=zoneList;
            Map.CellSubzones=subzoneList;
            TacticalMap=priorTactical;
            // The sample was never submitted to the map. Avoid footprint
            // removal for an object constructed with CELL_NONE.
            plant.Class=nullptr;
            tree.ImageData=nullptr;
        }
        tile.Overlay=oldOverlay;
        tile.OverlayData=oldData;
        tile.Land=oldLand;
        tile.Ramp=oldSlope;
        tile.ITType=oldTile;
        Ground[LAND_CLEAR].Build=build;
        Map.LocalRect=local;
        std::puts("ore threshold, radar, slope images and terrain cycles OK");
    }
    {
        CHECK(probe->pulse);
        CHECK(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
        DWORD cookie{};
        CHECK(SUCCEEDED(CoRegisterClassObject(CLSID_BulletClass,new TClassFactory<BulletClass>,
            CLSCTX_INPROC_SERVER,REGCLS_MULTIPLEUSE,&cookie)));
        const auto local=Map.LocalRect;
        Map.LocalRect=Rect(0,0,12,12);
        SuperWeaponTypeClass emp("B_EMP");
        emp.Type=SUPER_EMPULSE;
        emp.SW.MaxCount=1;
        emp.SW.MinRange=0;
        emp.SW.MaxRange=-1;
        emp.SW.Auto=false;
        emp.Powers.Self=emp.Powers.Linked=false;
        emp.Powers.PulseBall=-1;
        emp.Powers.Delay=3;
        HouseClass source(&country);
        auto& sw=*source.SuperWeapon[emp.HeapID];
        sw.IsPresent=sw.IsReady=true;
        sw.IsSuspended=false;
        sw.NextAuto=Frame;
        BuildingTypeClass cannon("B_CANNON"),upgrade("B_UP");
        cannon.IsEMPulseCannon=true;
        cannon.IsNukeSilo=false;
        cannon.MaxStrength=100;
        cannon.TurretCount=1;
        cannon.WeaponCount=TechnoTypeClass::MAX_WEAPONS;
        cannon.GunnerModes=new TechnoTypeClass::GunnerMode[cannon.WeaponCount];
        WeaponTypeClass primary("B_EMP0"),extra("B_EMP126");
        for (auto* w : {&primary,&extra}) {
            w->Bullet=&projectile;
            w->WarheadPtr=&wh;
            w->Range=4096;
            w->MinimumRange=0;
            w->MaxSpeed=MPHType(30);
        }
        cannon.Weapons[0].Weapon=&primary;
        cannon.Weapons[1].Weapon=&primary;
        cannon.GunnerModes[126].Normal.Weapon=&extra;
        BuildingClass launcher;
        launcher.Class=&cannon;
        launcher.House=&source;
        launcher.IsActive=launcher.IsOn=true;
        launcher.Strength=100;
        launcher.IsInLimbo=false;
        launcher.Position=Coord(tile.CellID,0);
        launcher.CurrentMission=MISSION_GUARD;
        launcher.CurrentWeaponNumber=0;
        launcher.UpgradeLevel=1;
        launcher.Upgrades[0]=&upgrade;
        CHECK(source.Buildings.Add(&launcher));
        PulseStats ps{};
        auto select=[&](int choice,int hold=0) { probe->pulse(choice,hold,&ps); };
        const Cell point=tile.CellID;
        RunCase([&] {
            struct RiderType final : InfantryTypeClass {
                using InfantryTypeClass::InfantryTypeClass;
                mutable int attempts=0;
                mutable std::optional<Trooper> created;
                bool succeed=false;
                ObjectClass* Create_One_Of(HouseClass* owner) const override {
                    ++attempts;
                    if (!succeed || created) return nullptr;
                    auto& unit=created.emplace();
                    unit.Class=const_cast<RiderType*>(this);
                    auto* mover=new TunnelLocomotionClass;
                    unit.Locomotion=mover;
                    CHECK(SUCCEEDED(mover->Link_To_Object(&unit)));
                    unit.House=owner;
                    unit.IsInLimbo=true;
                    unit.IsActive=true;
                    unit.Strength=100;
                    return &unit;
                }
            } rider("B1_RIDER");
            InfantryTypeClass squad("B1_LOAD");
            Trooper leader;
            leader.Class=&squad;
            leader.House=&source;
#include "yrpp_b3_final_check.inc"
            select(412,1);
            CHECK(B::UnitRule(YR_B_RULE_COUNTER_EVENT,launcher,nullptr,0,0,1,1)==1);
            CHECK(B::UnitRule(YR_B_RULE_AFTER_HIT_SOURCE,launcher,nullptr,0,0,1,0,10)==1);
            CHECK(B::UnitRule(YR_B_RULE_AI_STRUCTURE,launcher,&leader,-1,-1,1)==1);
            select(412,32768);
            CHECK(B::UnitRule(YR_B_RULE_EXTRA_ARC,launcher,nullptr,2048,0,32768,32768)==32768);
            select(412,32769);
            CHECK(B::UnitRule(YR_B_RULE_EXTRA_ARC,launcher,nullptr,2048,0,32768,1)==2048);
            select(412,0);
            CHECK(!B::UnitRule(YR_B_RULE_WALK_PERIOD,launcher,nullptr,10,0,INT_MAX));
            select(0);
            CHECK(B::UnitRule(YR_B_RULE_ORE_LIMIT,launcher,nullptr,256,0,INT_MAX,412,117)==0);
            CHECK(B::UnitRule(YR_B_RULE_AI_STRUCTURE,launcher,&leader,-1,-1,1,412,117,1)==-1);
            CHECK(B::UnitRule(YR_B_RULE_COUNTER_EVENT,launcher,nullptr,0,0,1,1)==0);
            CHECK(B::UnitRule(YR_B_RULE_AFTER_HIT_SOURCE,launcher,nullptr,0,0,1,0,10)==0);
            CHECK(B::UnitRule(YR_B_RULE_PROMOTE,launcher,&leader,1000,0,1000,412,117)==0);
            CHECK(B::UnitRule(YR_B_RULE_RECALL,launcher,nullptr,1,0,1,412,117,1)==1);
            CHECK(B::UnitRule(YR_B_RULE_BOARD_HEAL,launcher,&leader,120,50,120,412,117)==50);
            CHECK(B::UnitRule(YR_B_RULE_HEALTH_FIRST,launcher,nullptr,1,0,1,412,117)==0);
            CHECK(B::UnitRule(YR_B_RULE_KEEP_LINKS,launcher,nullptr,3,0,3,412,117)==0);
            CHECK(B::UnitRule(YR_B_RULE_LOOKAHEAD,launcher,nullptr,5,1,5,412,117)==1);
            CHECK(B::UnitRule(YR_B_RULE_AWARD_RETRY,launcher,nullptr,30,0,600,412,117)==0);
            CHECK(B::UnitRule(YR_B_RULE_SEAT_VALUE,launcher,&leader,15,0,15,412,117)==0);
            CHECK(B::UnitRule(YR_B_RULE_DOCK_START,launcher,nullptr,0,0,7,412,117,1)==0);
            CHECK(B::UnitRule(YR_B_RULE_RECOVERY_BOX,launcher,&leader,1,0,1,412,117)==0);
            CHECK(B::InfantrySeats(leader,3)==3 && B::InfantrySeats(leader,2)==1);
            CHECK(B::InfantrySeats(leader,1)==0 && B::InfantrySeats(launcher,1)==1);
            std::puts("B1 bounded unit decisions OK");
            squad.MaxPassengers=1;
            squad.InitialPayload.Types.Add(&rider);
            squad.InitialPayload.Apply(leader);
            CHECK(leader.InitialPayloadApplied && !leader.Cargo.How_Many() && !rider.attempts);
            squad.MaxPassengers=2;
            squad.InitialPayload.Apply(leader);
            CHECK(!rider.attempts);
            Trooper admitted;
            admitted.House=&source;
            admitted.Class=&squad;
            squad.InitialPayload.Apply(admitted);
            CHECK(admitted.InitialPayloadApplied && rider.attempts==1 && !admitted.Cargo.How_Many());
            std::puts("B1 initial rider creation refused OK");
            rider.succeed=true;
            Trooper refused,loaded;
            refused.Class=loaded.Class=&squad;
            refused.House=loaded.House=&source;
            select(5412,0);
            squad.InitialPayload.Apply(refused);
            CHECK(refused.InitialPayloadApplied && rider.attempts==1 && !refused.Cargo.How_Many());
            select(5412,2); // out of range, fall back to one
            std::puts("B1 load count veto OK");
            squad.InitialPayload.Apply(loaded);
            std::puts("B1 initial rider attached");
            squad.InitialPayload.Apply(loaded);
            CHECK(rider.created && rider.attempts==2 && loaded.Cargo.How_Many()==1);
            CHECK(loaded.Cargo.Attached_Object()==&*rider.created && rider.created->Transporter==&loaded &&
                rider.created->IsInPlayfield && rider.created->IsInLimbo && rider.created->House==&source);
            CHECK(loaded.Cargo.Detach_Object()==&*rider.created && !loaded.Cargo.How_Many());
            rider.created->Transporter=nullptr;
            std::puts("B1 initial rider transport and detach OK");
            select(5114,2);
            CHECK(B::UnitRule(YR_B_RULE_SHARE_AMOUNT,loaded,&admitted,1,0,3,3,1)==2);
            CHECK(B::UnitRule(YR_B_RULE_SHARE_AMOUNT,loaded,&admitted,1,0,1,1,1)==1);
            select(5114,0);
            CHECK(!B::UnitRule(YR_B_RULE_SHARE_AMOUNT,loaded,&admitted,1,0,3,3,1));
            select(5045,0);
            CHECK(!B::UnitRule(YR_B_RULE_TRAFFIC_ALLOW,loaded,&admitted,1,0,1,1,1));
            select(5100,0);
            CHECK(!B::UnitRule(YR_B_RULE_DEPLOY_INTENT,loaded,nullptr,2,0,2,0,1));
            select(5017,3);
            CHECK(!B::UnitRule(YR_B_RULE_DOCK_ALLOW,loaded,&launcher,1,0,1,3));
            select(5072,20);
            CHECK(B::UnitRule(YR_B_RULE_SEAT_QUOTE,launcher,&loaded,30,0,30,30)==20);
            select(0);
            CHECK(B::FireOwner(launcher,0,"B1_OWNER",false) && B::FireOwner(launcher,1,"B1_OWNER",true));
            CHECK(!B::FireOwner(launcher,0,"B1_OWNER",true) && !B::FireOwner(launcher,0,"B1_OTHER",false));
        });
        select(126,1);
        CHECK(B::SuperBlocked(sw) && !sw.CanFire() && !sw.IsSuspended);
        CHECK(!AresSW::AutoFire(sw) && sw.NextAuto==Frame);
        CHECK(!AresPowers::CanPulse(sw,point) && !AresPowers::Launch(sw,point,false));
        CHECK(N::SuperWeapons::Engine::ExecuteMapStrike(sw,point)==N::SuperWeapons::Result::Rejected);
        CHECK(!AresSW::Fire(sw,point,false) && sw.IsReady && !sw.ShotsFired);
        sw.IsSuspended=true;
        select(126,2);
        CHECK(!B::SuperBlocked(sw) && sw.IsSuspended && !sw.CanFire());
        sw.IsSuspended=false;
        select(126);
        CHECK(sw.CanFire() && AresPowers::CanPulse(sw,point));
        CHECK(!AresPowers::CanPulse(sw,CELL_NONE));
        CHECK(!AresPowers::CanPulse(sw,Cell(-1,10)));
        launcher.Deactivated=true;
        CHECK(!AresPowers::CanPulse(sw,point));
        launcher.Deactivated=false;
        launcher.House=&player;
        CHECK(!AresPowers::CanPulse(sw,point));
        launcher.House=&source;
        for (int choice : {int(YR_B_PULSE_DENY),127,INT_MIN,INT_MAX,125}) {
            select(choice);
            CHECK(!AresPowers::CanPulse(sw,point));
        }
        select(YR_B_PULSE_AUTO);
        int selected=-1;
        CHECK(B::PulseWeapon(launcher,emp,point,YR_B_PULSE_CANDIDATE,selected)==&primary);
        CHECK(selected==launcher.What_Weapon_Should_I_Use(&tile));
        select(126);
        extra.WarheadPtr=nullptr;
        CHECK(!AresPowers::CanPulse(sw,point));
        extra.WarheadPtr=&wh;
        const auto count=Bullets.Count();
        auto queue=[&]() {
            launcher.CurrentMission=MISSION_GUARD;
            launcher.MissionQueue=MISSION_NONE;
            CHECK(AresPowers::Launch(sw,point,false));
            CHECK(launcher.PulseIndex==emp.HeapID && launcher.PulseTarget==point &&
                launcher.CurrentMission==MISSION_MISSILE && !AresPowers::CanPulse(sw,point));
        };
        queue();
        select(126);
        CHECK(ps.candidate && ps.queued==1 && !ps.cancelled && !ps.fired &&
            ps.pending==launcher.Fetch_ID() && ps.slot==126 && ps.weapon==extra.Fetch_ID());
        CHECK(launcher.Do_MISSION_MISSILE()==1 && launcher.PulseIndex>=0);
        select(126);
        CHECK(ps.aim && !ps.errors);
        launcher.Status=1;
        CHECK(launcher.Do_MISSION_MISSILE()==3 && launcher.Status==2);
        const int frames=cannon.TurretCount,burstIndex=launcher.BurstIndex,startCharge=Frame;
        cannon.TurretCount=4;
        launcher.BurstIndex=1;
        const int remaining=launcher.Arm.Value();
        const int oldBurst=extra.Burst,oldROF=extra.ROF;
        auto* oldAim=static_cast<AbstractClass*>(launcher.TarCom);
        extra.Burst=4;
        extra.ROF=40;
        launcher.TarCom=&tile;
        CHECK(B::SkipBurstCharge(launcher,126) && !B::SkipBurstCharge(launcher,127));
        launcher.BurstIndex=0;
        CHECK(!B::SkipBurstCharge(launcher,126));
        launcher.BurstIndex=1;
        launcher.TarCom=oldAim;
        B::BurstFired(launcher,extra,126,4);
        CHECK(!B::RecountBurst(launcher,&extra,126,1.) && launcher.BurstIndex==1);
        CHECK(B::WeaponTime(launcher,extra,126,2,YR_B_CHARGED,19)==19);
        CHECK(B::ChargeFrame(launcher,0)==3 && launcher.Arm.Value()==remaining);
        launcher.BurstIndex=2;
        Frame=startCharge+4;
        B::WeaponTime(launcher,extra,126,2,YR_B_CHARGED,19);
        CHECK(B::ChargeFrame(launcher,0)==2);
        std::vector<uint8_t> saved;
        UnitTypeClass retained("B_KEEP_RELOAD");
        const int beforeKeep=player.KeepAliveCount;
        AresTriggers::Track(player,retained,1);
        CHECK(player.KeepAliveCount==beforeKeep+1);
        CHECK(M::Capture(saved) && M::Preflight(saved,true));
        auto shortSave=saved;
        shortSave.pop_back();
        CHECK(!M::Preflight(shortSave,true));
        CHECK(player.KeepAliveCount==beforeKeep+1 && GameExtensions::Phase3Rules::KeepsAlive(retained,false));
        const auto oldSite=B::Ref(&launcher);
        N::Engine::Transition reload(N::Phase::Loading);
        CHECK(reload.Begin(GAME_NORMAL) && M::Restore(saved,true));
        reload.Commit();
        CHECK(GameExtensions::Phase3Rules::KeepsAlive(retained,false));
        AresTriggers::Track(player,retained,-1);
        CHECK(player.KeepAliveCount==beforeKeep);
        retained.KeepAlive=0;
        AresTriggers::Track(player,retained,1);
        CHECK(player.KeepAliveCount==beforeKeep);
        AresTriggers::Track(player,retained,-1);
        select(126);
        CHECK(ps.rebound==1 && ps.pending==launcher.Fetch_ID() && !B::FlightTarget(oldSite));
        const int oldCharge=launcher.ChargeTurretDelay;
        launcher.Arm=0;
        CHECK(B::RecountBurst(launcher,&primary,0,1.) && !launcher.BurstIndex &&
            launcher.Arm.Value()==16 && launcher.ChargeTurretDelay==16);
        launcher.BurstIndex=2;
        launcher.Arm=0;
        launcher.TarCom=nullptr;
        Frame=startCharge+39;
        CHECK(!B::RecountBurst(launcher,nullptr,-1,3.) && launcher.BurstIndex==2);
        Frame=startCharge+40;
        CHECK(B::RecountBurst(launcher,nullptr,-1,3.) && !launcher.BurstIndex && launcher.Arm.Value()==20);
        launcher.BurstIndex=1;
        extra.ROF=8;
        Frame=startCharge+29;
        CHECK(!B::RecountBurst(launcher,nullptr,-1,1.) && launcher.BurstIndex==1);
        Frame=startCharge+30;
        CHECK(!B::RecountBurst(launcher,nullptr,-1,1.) && !launcher.BurstIndex);
        launcher.BurstIndex=2;
        launcher.House=&player;
        CHECK(!B::RecountBurst(launcher,&primary,0,1.) && launcher.BurstIndex==2);
        launcher.House=&source;
        launcher.TarCom=oldAim;
        extra.Burst=oldBurst;
        extra.ROF=oldROF;
        Frame=startCharge+4;
        launcher.Arm=remaining;
        launcher.ChargeTurretDelay=oldCharge;
        CHECK(B::ChargeFrame(launcher,0)==2);
        Frame=startCharge+12;
        CHECK(B::ChargeFrame(launcher,1)==1);
        Frame=startCharge;
        launcher.BurstIndex=burstIndex;
        cannon.TurretCount=frames;
        CHECK(launcher.Do_MISSION_MISSILE()==1 && launcher.PulseIndex<0 && launcher.PulseTarget==CELL_NONE);
        select(126);
        CHECK(ps.fire>=2 && ps.fired==1 && !ps.pending && !ps.cancelled && !ps.errors);
        CHECK(Bullets.Count()==count+1 && Bullets[count]->Get_Weapon_Type()==&extra);
        Bullets[count]->Release();
        auto cancelled=[&](int expected) {
            CHECK(launcher.PulseIndex<0 && launcher.PulseTarget==CELL_NONE && Bullets.Count()==count);
            B::EndPulse(launcher);
            select(126);
            CHECK(ps.cancelled==expected && ps.queued==expected+1 && ps.fired==1 && !ps.pending && !ps.errors);
        };
        queue();
        launcher.PulseTarget=CELL_NONE;
        launcher.Do_MISSION_MISSILE();
        cancelled(1);
        queue();
        launcher.IsOn=false;
        launcher.Do_MISSION_MISSILE();
        launcher.IsOn=true;
        cancelled(2);
        queue();
        launcher.Status=2;
        select(YR_B_PULSE_DENY);
        launcher.Do_MISSION_MISSILE();
        cancelled(3);
        queue();
        launcher.Status=2;
        select(126,1);
        launcher.Do_MISSION_MISSILE();
        cancelled(4);
        queue();
        launcher.MissionQueue=MISSION_ATTACK;
        launcher.Do_MISSION_MISSILE();
        CHECK(launcher.MissionQueue==MISSION_ATTACK);
        cancelled(5);
        queue();
        emp.SW.MinRange=20;
        launcher.Do_MISSION_MISSILE();
        emp.SW.MinRange=0;
        cancelled(6);
        queue();
        launcher.Strength=0;
        launcher.Do_MISSION_MISSILE();
        cancelled(7);
        CHECK(SUCCEEDED(CoRevokeClassObject(cookie)));
        CoUninitialize();
        launcher.Strength=100;
        queue();
        launcher.Status=2;
        launcher.Do_MISSION_MISSILE();
        cancelled(8);
        queue();
        launcher.CurrentMission=MISSION_GUARD;
        launcher.Do_MISSION_MISSILE();
        cancelled(9);
        launcher.UpgradeLevel=0;
        launcher.Upgrades[0]=nullptr;
        queue();
        CHECK(launcher.Limbo());
        cancelled(10);
        CHECK(!source.Buildings.Count() || (source.Buildings.Count()==1 && source.Buildings.Delete(&launcher)));
        {
            BuildingClass retiring;
            retiring.Class=&cannon;
            retiring.House=&source;
            retiring.Strength=100;
            retiring.IsActive=true;
            retiring.IsInLimbo=false;
            retiring.Position=Coord(point,0);
            retiring.CurrentMission=MISSION_GUARD;
            CHECK(source.Buildings.Add(&retiring));
            CHECK(AresPowers::Launch(sw,point,false) && retiring.PulseIndex==emp.HeapID);
            CHECK(source.Buildings.Delete(&retiring));
            retiring.IsInLimbo=true;
        }
        select(126);
        CHECK(ps.cancelled==11 && ps.queued==12 && !ps.pending && !ps.errors);
        HouseClass conqueror(&country);
        {
            // No renderer or shroud map in this fixture. Keep the real order,
            // house transfer, power and building removal paths.
            struct HeadlessCannon final : BuildingClass {
                using BuildingClass::BuildingClass;
                bool Mark(MarkType) override { return true; }
                void vt_entry_48C(bool,bool,bool,HouseClass*) override {}
                void UpdateSight(bool,bool,bool,HouseClass*,int) override {}
                LightConvertClass* GetRemapColour() const override { return nullptr; }
                LayerType In_Which_Layer() const override { return LAYER_NONE; }
                int Risk() const override { return 0; }
            } captured(&cannon,&source);
            CHECK(captured.ObjectClass::Unlimbo(Coord(point,0),DIR_N));
            captured.CurrentMission=MISSION_GUARD;
            CHECK(source.Buildings.Add(&captured));
            source.Tracking_Active_Add(&captured,false);
            CHECK(AresPowers::Launch(sw,point,false) && captured.PulseIndex==emp.HeapID);
            CHECK(captured.Captured(&conqueror,false));
            CHECK(captured.House==&conqueror && captured.PulseIndex<0 && captured.PulseTarget==CELL_NONE);
            select(126);
            CHECK(ps.cancelled==12 && ps.queued==13 && !ps.pending && !ps.errors);
            CHECK(captured.Limbo());
            select(126);
            CHECK(ps.cancelled==12);
        }
        launcher.IsInLimbo=true;
        launcher.Class=nullptr;
        launcher.House=nullptr;
        Map.LocalRect=local;
        std::puts("EMP slot 126, veto, mission, receipts and restore OK");
    }
    --ScenarioInit;
    GameActive=active;
    // This case binds stack-local weapons to the session. Retire their
    // indexes before the descriptors die and before any slot can be reused.
    CheckEffectOrder(player,computer,rules,shieldConfig,probe,tile.CellID);
    Map.Array[slot]=old;
    Map.PlayRect=play;
    UnitTypeClass resetKeep("B_KEEP_RESET");
    CHECK(GameExtensions::Phase3Rules::KeepsAlive(resetKeep,false));
    GameExtensions::EndRules();
    CHECK(!GameExtensions::RuleViews::SelectionFlash() && !GameExtensions::RuleViews::EnhancerPreviewRevision());
    CHECK(!GameExtensions::Phase3Rules::KeepsAlive(resetKeep,false));
    CHECK(!GameExtensions::Phase3Rules::Scenario());
    CHECK(airGun.Allowed_Threats() & THREAT_BUILDINGS);
    N::Engine::Retire();
    probe->read(&stats);
    CHECK(stats.clears==3 && !B::Enabled(YR_B_DAMAGE) && !B::Enabled(YR_B_PULSE_SLOT));
    Session.Type=GAME_INTERNET;
    N::Engine::Transition blocked(N::Phase::Initializing);
    CHECK(blocked.Begin(GAME_INTERNET));
    presetOre(false);
    blocked.Commit();
    CHECK(!GameExtensions::Phase3Rules::KeepsAlive(resetKeep,false));
    CHECK(!B::Enabled(YR_B_DAMAGE) && B::Enabled(YR_B_KEY) && !B::Enabled(YR_B_PULSE_RESULT));
    CHECK(!B::Enabled(YR_B_SEQUENCE_RATE));
    CHECK(!B::Enabled(YR_B_ORDER_POLICY) && !B::Enabled(YR_B_FOLLOW_ROUTE) &&
        !B::Enabled(YR_B_FOLLOW_RESULT) && !B::Enabled(YR_B_AIR_RUN) && !B::Enabled(YR_B_AIR_RUN_RESULT));
    CHECK(B::Enabled(YR_B_LOCAL_LOSS) && B::Enabled(YR_B_LOCAL_CUE));
    const auto checkInactiveRules=[&] {
        CHECK(!B::Enabled(YR_B_UNIT_RULE) && !B::Enabled(YR_B_INITIAL) && !B::Enabled(YR_B_PATH));
        const bool saved=wh.PreventScatter, explicitFlag=wh.PreventScatterExplicit;
        wh.PreventScatterExplicit=false;
        wh.PreventScatter=true;
        CHECK(B::PreventScatter(actor,&wh));
        wh.PreventScatter=false;
        CHECK(!B::PreventScatter(actor,&wh));
        wh.PreventScatter=saved;
        wh.PreventScatterExplicit=explicitFlag;
        CHECK(B::UnitRule(YR_B_RULE_ABDUCT_DRIVER,actor,nullptr,3,0,3)==3);
        const auto forbidden=[]() -> double { CHECK(false); return 0.; };
        CHECK(B::DecideTrajectory(B::Event(YR_B_INITIAL),forbidden).value==YR_B_NATIVE);
        CHECK(B::DecideTrajectory(B::Event(YR_B_PATH),forbidden).value==YR_B_NATIVE);
    };
    checkInactiveRules();
    N::Engine::Retire();
    Session.Type=GAME_NORMAL;
    module.Stop();
    CHECK(!GameExtensions::Modules::retirementActive);
    checkInactiveRules();
    std::puts("inactive network and unloaded rules retain defaults without draws OK");
    int early=-1;
    CHECK(!GameExtensions::RuleViews::LayerOption(shieldRules,PH_LAYER_SIGHT,0,early) && early==-1);
    CHECK(!GameExtensions::RuleViews::Type(&resetKeep) && !GameExtensions::RuleViews::SelectionFlash());
    CHECK(!GameExtensions::Phase3Rules::Scenario() && !GameExtensions::Phase3Rules::KeepsAlive(resetKeep,false));
    const auto afterUnload=player.KeepAliveCount;
    AresTriggers::Track(player,resetKeep,1);
    CHECK(player.KeepAliveCount==afterUnload);
    AresTriggers::Track(player,resetKeep,-1);
    CHECK(!B::LocalUI::Flag(YR_B_UI_CHAT) && !B::LocalUI::Flag(YR_B_UI_CSF_SPACES) &&
        B::LocalUI::Seconds(120,0,30,false)==120 && B::LocalUI::Blink(5,8)==5);
    CHECK(!module.FindService("test.battle.results",1,sizeof(*probe)) && !B::Enabled(YR_B_KEY));
    CHECK(!B::BeaconKey(false) && B::BeaconKey(true) && B::SidebarWheel(true,10,10));
    CHECK(!B::LocalUI::ShowRoutes(true,false) && !B::LocalUI::Flag(YR_B_UI_CENTER_PAUSE) &&
        !B::LocalUI::Flag(YR_B_UI_HIDE_EMPTY) && !B::LocalUI::StageNote("B2:NOTE",500,2));
    CHECK(!B::Enabled(YR_B_HIT_POLICY));
    CHECK(!B::Enabled(YR_B_UNIT_RULE) && !B::Enabled(YR_B_INFANTRY_LOAD) && !B::Enabled(YR_B_FIRE_OWNER) && !B::Enabled(YR_B_HARVEST_QUOTE));
    CHECK(!B::Enabled(YR_B_ECONOMY));
    CHECK(!B::Enabled(YR_B_SCHEDULE));
    CHECK(!B::Enabled(YR_B_STANCE) && !B::Enabled(YR_B_CLICK));
    CHECK(!B::Enabled(YR_B_GRIND_AUDIO) && !B::Enabled(YR_B_SETTLED));
    CHECK(!B::Enabled(YR_B_WORLD_HIT));
    CHECK(!B::Enabled(YR_B_LOCAL_LOSS) && !B::Enabled(YR_B_LOCAL_CUE) &&
        !B::Enabled(YR_B_ORDER_POLICY) && !B::Enabled(YR_B_FOLLOW_ROUTE) &&
        !B::Enabled(YR_B_FOLLOW_RESULT) && !B::Enabled(YR_B_AIR_RUN) && !B::Enabled(YR_B_AIR_RUN_RESULT));
    CHECK(!B::Enabled(YR_B_FIELD_AMMO) && !B::Enabled(YR_B_MAP_IMPACT));
    CHECK(!B::Enabled(YR_B_BLAST_SHAPE) && !B::Enabled(YR_B_LAND_SITE));
    CHECK(!B::Enabled(YR_B_MARKER) && !B::LocalProvider());
    CHECK(!B::Enabled(YR_B_PULSE_SLOT) && !B::Enabled(YR_B_PULSE_RESULT) && !B::Enabled(YR_B_SW_BLOCK));
    PlayerPtr=nullptr;
    {
        wchar_t cwd[MAX_PATH]{},folder[96]{};
        const auto length=GetCurrentDirectoryW(MAX_PATH,cwd);
        CHECK(length && length<MAX_PATH);
        swprintf_s(folder,L"audio-%lu-%llu",GetCurrentProcessId(),GetTickCount64());
        CHECK(CreateDirectoryW(folder,nullptr) && SetCurrentDirectoryW(folder));
        const bool logging=AresDebug::Logging;
        auto* saved=AudioIDXData::Instance;
        auto* bank=new AudioIDXData{};
        bank->SampleCount=1;
        bank->Samples=new AudioIDXEntry[1]{};
        strcpy_s(bank->Samples[0].Name,"stock");
        AudioDevice device{};
        ListInit(&device.channelList);
        CHECK(AudioEventSetUp(&device,bank));
        auto* audio=Audio_Event_Type_Find("B_SAMPLES");
        AresDebug::Logging=false;
        CHECK(audio && audio->Audio_Event_Type_Add_Sample("absent") && !audio->NumSamples);
        AresDebug::Logging=true;
        CHECK(audio->Audio_Event_Type_Add_Sample("#stock") && audio->NumSamples==1);
        CHECK(GetFileAttributesW(L"debug.log")==INVALID_FILE_ATTRIBUTES);
        CHECK(audio->Audio_Event_Type_Add_Sample("$#no_sound") && audio->NumSamples==1);
        FILE* log{};
        CHECK(!fopen_s(&log,"debug.log","r"));
        char line[64]{};
        CHECK(fgets(line,sizeof(line),log) && !strcmp(line,"Missing sample no_sound\n") &&
            fgetc(log)==EOF);
        fclose(log);
        audio->NumSamples=128;
        CHECK(!audio->Audio_Event_Type_Add_Sample("stock") && audio->NumSamples==128);
        audio->NumSamples=1;
        AudioEventCloseDown();
        AudioIDXData::Instance=saved;
        AresDebug::Logging=logging;
        bank->Destroy();
        // This probe created the empty subdirectory and its single sample log.
        CHECK(DeleteFileW(L"debug.log"));
        CHECK(SetCurrentDirectoryW(cwd));
        CHECK(RemoveDirectoryW(folder));
    }
#include "yrpp_b2_pcx_check.inc"
#include "yrpp_b2_mouse_check.inc"
    std::printf("PASS %u B native checks\n",checks);
    return 0;
}
