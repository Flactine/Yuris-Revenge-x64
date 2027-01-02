// SPDX-License-Identifier: GPL-3.0-or-later
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "../../src/crush_policy.h"
#include "extensions/yrpp_b.h"
#include "extensions/local_chat.h"
#include "extensions/unit_collections.h"
#include "game/sight_cells.h"
#include "game/common_sync_report.h"
#include "game/shroud_changes.h"
#include "game/spread_index.h"
#include "dsurface.h"
#include "tactical.h"
#include "_tactica.h"
#include "_map.h"
#include "map.h"
#include "cell.h"
#include "overtype.h"
#include "logic.h"
#include "_logic.h"
#include "globals.h"
#include "event.h"
#include "queue.h"
#include "house.h"
#include "houstype.h"
#include "rules.h"
#include "ccini.h"
#include "_rules.h"
#include "scenario.h"
#include "session.h"
#include "unit.h"
#include "tiberium.h"
#include "slavemgr.h"
#include "game/ares_status.h"
#include "game/extensions/selected_display.h"
#include "tag.h"
#include "tagtype.h"
#include "trigtype.h"
#include "side.h"
#include "team.h"
#include "teamtype.h"
#include "script.h"
#include "swizzle.h"
#include "game/transport_restore.h"
#include "game/ares_conversion.h"
#include "game/extensions/unit_runtime.h"
#include "game/extensions/unit_spawn.h"
#include "game/ecs/object_turn.h"
#include "game/extensions/unit_parts.h"
#include "game/observer_visibility.h"
#include "game/extensions/carrier_deck.h"
#include "game/extensions/unit_hull.h"
#include "game/extensions/advanced_drive.h"
#include "game/extensions/flight_path.h"
#include <map>
#include "game/extensions/counter_runtime.h"
#include "aircraft.h"
#include "airctype.h"
#include "spawnmgr.h"
#include "rocket.h"
#include "kamikaze.h"
#include "parasite.h"
#include "game/extensions/yrpp_a_spawn.h"
#include "game/extensions/yrpp_a_loss.h"
#include "infantry.h"
#include "infatype.h"
#include "drive.h"
#include "walk.h"
#include "fly.h"
#include "game/building_index.h"
#include "game/ares_factories.h"
#include "jumpjet.h"
#include "ship.h"
#include "game/extensions/sea_traffic.h"
#include "game/extensions/sea_coverage.h"
#include "game/extensions/observation_runtime.h"
#include "persistence/motion_hold.h"
#include "tunnel.h"
#include "teleport.h"
#include "warhead.h"
#include "combat.h"
#include "builtype.h"
#include "building.h"
#include "factory.h"
#include "game/production_index.h"
#include "game/extensions/yrpp_b_native.h"
#include "terrain.h"
#include "terrtype.h"
#include "unittype.h"
#include "animtype.h"
#include "anim.h"
#include "psystype.h"
#include "partsys.h"
#include "isotype.h"
extern CCINIClass ArtINI;
#include "weapon.h"
#include "bullettype.h"
#include "bullet.h"
#include "classfactory.h"
#include "tracker.h"
#include "saveformat.h"
#include "game/engine_scenario.h"
#include "game/extensions/techno_ref.h"
#include "game/extensions/type_updates.h"
#include "game/ecs/type_components.h"
#include "game/extensions/service_lookup.h"
#include "game/extensions/yrpp_a_bridges.h"
#include "game/extensions/rules_session.h"
#include "game/extensions/control_session.h"
#include "game/extensions/achievement.h"
#include "inline.h"
#include <string>
#include "game/yrpp_a_probe.h"
#include "game/ini_type_value.h"
#include "game/yrpp_module_protocol.h"
#include "persistence/module_snapshot.h"
#include <cstdio>
#include <cstdlib>
#include <thread>
#include "game/extensions/yrpp_a_guard.h"
#include "game/extensions/group_order.h"
#include "game/extensions/country_crew.h"

extern QueueClass<EventClass,(MAX_EVENTS*2)> MirrorList;
void __fastcall Spread_Units_Around_Cell(int,int);
namespace YR::Tests {
struct RocketChecks {
    static void Dive(RocketLocomotionClass& motion) {
        motion.MissionState=5;
        motion.CurrentSpeed=0.;
    }
    static double Pitch(RocketLocomotionClass& motion) { return motion.Pitch_To_Target(); }
};
struct JumpjetChecks {
    static void Cruise(JumpjetLocomotionClass& jet,Coord goal) {
        jet.CurrentSpeed=32;
        jet.CurrentState=JumpjetLocomotionClass::CRUISING;
        jet.HeadToCoord=goal;
        jet.Facing.Set(DirType(DIR_W));
        jet.Facing.Set_Desired(DirType(DIR_W));
    }
};
}
namespace N=YR::Common;
namespace M=GameExtensions::Modules;
extern void __fastcall Compute_Game_CRC();
extern unsigned DAT_00AC51FC;
extern int DAT_00AFA26C;
namespace Game { extern unsigned char EnableMPSyncDebug; }
using GameExtensions::TechnoRefs::Make;
static unsigned checks;
#define CHECK(expr) do { ++checks; if (!(expr)) { std::printf("FAIL %d %s\n",__LINE__,#expr); std::exit(1); } } while(0)
// The fixture supplies deterministic locomotor/placement edges. Radio,
// roster, assignment, service routing and tracker are real engine code.
static bool place=true;
static int placedFacing,deleted;
static Coord placedCoord;
static CellClass* home;
static void GroupOrders(HouseClass& player,bool enabled) {
    namespace Group=GameExtensions::GroupOrder;
    struct Candidate final : UnitClass {
        ActionType action{ACTION_MOVE};
        int clicks{},paths{};
        bool flying{};
        bool In_Air() const override { return flying; }
        bool Is_Weapon_Equipped() const override { return false; }
        bool IsUnderEMP() const override { return false; }
        ActionType What_Action(const ObjectClass*,bool) const override { return action; }
        void Set_Waypoint_Path(PathType,char) override { ++paths; }
        bool Active_Click_With(ActionType a,ObjectClass*,bool) override { clicks+=a==ACTION_ENTER; return true; }
        ~Candidate() override { IsInLimbo=true; Class=nullptr; House=nullptr; }
    };
    UnitTypeClass type("GROUP");
    type.MaxPassengers=2;
    Candidate lead,rider,carrier;
    auto prepare=[&](Candidate& actor) {
        actor.Class=&type;
        actor.House=&player;
        actor.Strength=10;
        actor.IsActive=actor.IsOnPatrol=true;
        actor.IsInLimbo=false;
        actor.TechnoClass::Berzerk=false;
        CHECK(CurrentObject.Add(&actor));
    };
    CHECK(!CurrentObject.Count());
    prepare(lead);
    prepare(rider);
    prepare(carrier);
    rider.action=carrier.action=ACTION_ENTER;
    CHECK(Group::Hover(&carrier)==(enabled ? ACTION_ENTER : ACTION_MOVE));
    lead.action=ACTION_ATTACK;
    CHECK(Group::Hover(&carrier)==ACTION_ATTACK);
    lead.action=ACTION_NO_ENTER;
    carrier.flying=true;
    CHECK(Group::Hover(&carrier)==ACTION_NO_ENTER &&
        !Group::Dispatch(&carrier,ACTION_ENTER,PATH_NONE,0));
    carrier.flying=false;
    rider.action=ACTION_MOVE;
    CHECK(Group::Hover(&carrier)==ACTION_NO_ENTER);
    CHECK(Group::Dispatch(&carrier,ACTION_ENTER,PATH_NONE,0)==enabled && !rider.clicks && !rider.paths);
    rider.action=ACTION_ENTER;
    CHECK(Group::Dispatch(&carrier,ACTION_ENTER,PATH_NONE,0)==enabled);
    CHECK(rider.clicks==int(enabled) && rider.paths==int(enabled) && rider.IsOnPatrol!=enabled &&
        !lead.clicks && !lead.paths && lead.IsOnPatrol && !carrier.clicks && !carrier.paths && carrier.IsOnPatrol);
    CurrentObject.Delete(&carrier);
    CurrentObject.Delete(&rider);
    CurrentObject.Delete(&lead);
}
struct GuardRoom final : BuildingClass {
    bool Mark(MarkType) override { return true; }
    int Risk() const override { return 0; }
    ~GuardRoom() override { IsInLimbo=true; Class=nullptr; House=nullptr; }
};
struct GuardMember final : InfantryClass {
    bool Limbo() override { IsInLimbo=true; return true; }
    bool Unlimbo(const Coord&,Dir256) override {
        if (place) IsInLimbo=false;
        return place;
    }
    bool In_Air() const override { return false; }
    MoveType Can_Enter_Cell(const CellClass*,FacingType,int,const CellClass*,bool) const override { return MOVE_OK; }
    ~GuardMember() override { IsInLimbo=true; Class=nullptr; House=nullptr; }
};
struct Vehicle final : UnitClass {
    bool recordSpawn{};
    bool testingWarp{};
    bool Mark(MarkType m) override { return testingWarp || UnitClass::Mark(m); }
    HouseClass* captureOnArrival{};
    HouseClass* changeOwnerOnLoad{};
    RadioMessageType Receive_Message(RadioClass* from,RadioMessageType message,RadioMessageParam& param) override {
        if (message==RADIO_CAN_LOAD && changeOwnerOnLoad) {
            House=changeOwnerOnLoad;
            changeOwnerOnLoad=nullptr;
            return RADIO_ROGER;
        }
        return UnitClass::Receive_Message(from,message,param);
    }
    void Per_Cell_Process(PCPType why) override {
        if (!testingWarp) UnitClass::Per_Cell_Process(why);
        else if (captureOnArrival) House=captureOnArrival;
    }
    bool flying{};
    bool In_Air() const override { return flying; }
    void Set_Occupy_Bit(const Coord&) override {}
    void Clear_Occupy_Bit(const Coord&) override {}
    bool Limbo() override { IsInLimbo=true; return true; }
    bool Unlimbo(const Coord& pos,Dir256 facing) override {
        placedCoord=pos;
        placedFacing=int(facing);
        if (place && recordSpawn) PositionCoord=pos;
        if (place) IsInLimbo=false;
        return place;
    }
    MoveType Can_Enter_Cell(const CellClass*,FacingType,int,const CellClass*,bool) const override { return MOVE_OK; }
    CellClass* Get_Cell_Ptr() const override { return home; }
    Coord Destination_Coord(TechnoClass* docker) const override {
        return Locomotion ? UnitClass::Destination_Coord(docker) : Center_Coord();
    }
    bool testingLift{};
    void Assign_Destination(AbstractClass* target,bool immediate) override {
        if (testingLift) UnitClass::Assign_Destination(target,immediate);
        else NavCom=target;
    }
    void Delete_Me() override { ++deleted; delete this; }
    ~Vehicle() override { Class=nullptr; House=nullptr; IsInLimbo=true; }
};
// Keep the real category, tracker and factory dispatch. Substitute map mutation
// so each failure can be checked without terrain or a running pathfinder.
template<class Base> struct PlacementActor : Base {
    bool consume{};
    bool Unlimbo(const Coord& pos,Dir256 facing) override {
        placedCoord=pos;
        placedFacing=int(facing);
        if (place && consume) { this->Delete_Me(); return true; }
        this->IsInLimbo=!place;
        return place;
    }
    MoveType Can_Enter_Cell(const CellClass*,FacingType,int,const CellClass*,bool) const override { return MOVE_OK; }
    void Delete_Me() override { ++deleted; delete this; }
    ~PlacementActor() override { this->Class=nullptr; this->House=nullptr; this->IsInLimbo=true; }
};
struct BayAircraft final : PlacementActor<AircraftClass> {
    bool allowDock{}, hit{};
    bool Limbo() override { return IsInLimbo=allowDock; }
    void Assign_Destination(AbstractClass* t,bool) override { NavCom=t; }
    void Assign_Target(AbstractClass* t) override { TarCom=t; }
    void QueueMission(MissionType m,bool) override { MissionQueue=m; }
    ResultType Take_Damage(int& damage,int distance,const WarheadTypeClass* wh,TechnoClass* src,
                           bool force,bool crew,HouseClass* other) override {
        hit=damage==Strength && !distance && wh==Rule->C4Warhead && !src && force && !crew && !other;
        return RESULT_DESTROYED;
    }
};
struct BayType final : AircraftTypeClass {
    bool failCreation{};
    BayType(const char* name) : AircraftTypeClass(name) { MaxStrength=100; }
    ObjectClass* Create_One_Of(HouseClass* house) const override {
        if (failCreation) return nullptr;
        auto* obj=new BayAircraft;
        obj->Class=const_cast<BayType*>(this);
        obj->House=house;
        obj->Strength=100;
        obj->IsActive=true;
        obj->IsInLimbo=true;
        return obj;
    }
};
// Keep the actual bullet, detonation, cell lookup and damage dispatch.
// Record at the victim so a duplicate hit cannot hide behind the final HP.
struct BlastWitness final : UnitClass {
    int hits{}, total{};
    const WarheadTypeClass* received{};
    int attacker=-1;
    ResultType Take_Damage(int& damage,int,const WarheadTypeClass* wh,TechnoClass* source,
                           bool,bool,HouseClass*) override {
        ++hits;
        total+=damage;
        received=wh;
        attacker=source ? source->Fetch_ID() : -1;
        return RESULT_LIGHT;
    }
    ~BlastWitness() override { IsDown=false; IsInLimbo=true; Class=nullptr; House=nullptr; }
};
template<class Type,class Base> struct PlacementType final : Type {
    BuildingClass* yard{};
    BuildingClass* Who_Can_Build_Me(bool,bool,bool,HouseClass*) const override { return yard; }
    bool legal=true,consume=false;
    HouseClass* wrong{};
    PlacementType(const char* name) : Type(name) { this->MaxStrength=100; }
    bool Legal_Placement(const Cell& cell,HouseClass* house) const override {
        return legal && house && home && cell==home->CellID;
    }
    ObjectClass* Create_One_Of(HouseClass* house) const override {
        auto* obj=new PlacementActor<Base>;
        obj->consume=consume;
        obj->Class=const_cast<PlacementType*>(this);
        obj->House=wrong ? wrong : house;
        obj->Strength=50;
        obj->IsActive=true;
        obj->IsInLimbo=true;
        return obj;
    }
};
template<class Base> struct ParasiteTarget final : PlacementActor<Base> {
    int hits{},last{};
    bool forced{};
    CellClass* Get_Cell_Ptr() const override { return nullptr; }
    void vt_entry_3D8(const Coord&,float,bool) override {}
    ResultType Take_Damage(int& amount,int,const WarheadTypeClass*,TechnoClass*,bool force,bool,HouseClass*) override {
        ++hits;
        last=amount;
        forced=force;
        return RESULT_NONE;
    }
};

static void CheckParasitePolicy(const YR_SidebarConfigV2& cfg,HouseClass& house,
                                UnitTypeClass& hull,InfantryTypeClass& crew,const Coord& where) {
    auto model=std::make_unique<UnitTypeClass>("A_LEECH");
    auto first=std::make_unique<WarheadTypeClass>("A_BITE");
    auto last=std::make_unique<WarheadTypeClass>("A_BITE2");
    auto weapon=std::make_unique<WeaponTypeClass>("A_FANG");
    first->Parasite=last->Parasite=true;
    model->Naval=false;
    model->Weapons[0].Weapon=weapon.get();
    weapon->WarheadPtr=first.get();
    weapon->ROF=8;
    weapon->Attack=13;
    // Headless fixture has no player palette. Still exercise real attachment.
    struct Leech final : PlacementActor<UnitClass> {
        mutable int remaps{};
        LightConvertClass* GetRemapColour() const override { ++remaps; return nullptr; }
    } source;
    ParasiteTarget<UnitClass> tank;
    ParasiteTarget<InfantryClass> man;
    source.Class=model.get();
    tank.Class=&hull;
    man.Class=&crew;
    source.House=tank.House=man.House=&house;
    source.IsActive=tank.IsActive=man.IsActive=true;
    source.Strength=tank.Strength=man.Strength=77;
    tank.ObjectClass::Set_Coord(where);
    man.ObjectClass::Set_Coord(where);
    ParasiteClass bite(&source);
    bite.Victim=&man;
    const int systems=ParticleSystems.Count();
    const auto* sparks=Rule->DefaultSparkSystem;
    {
        ParticleSystemTypeClass effect("A_SPARKS");
        AnimTypeClass grapple("A_TENTACLE");
        Rule->DefaultSparkSystem=&effect;
        M::Configure(&cfg,YR_TECHNO_UNIT,model->Fetch_Heap_ID(),"A_LEECH");
        const auto rule=M::ParasiteFor(*model,*last);
        CHECK(M::parasiteActive && rule.cull==(YR_CULL_UNIT|YR_CULL_AIRCRAFT) &&
            rule.system==ParticleSystemTypes.Count()-1 && rule.grapple==grapple.Fetch_Heap_ID());
        CHECK(M::ParasiteFor(*model,*first).system==YR_PARASITE_OFF);
        const int previousCount=Logic.Count();
        Rule->UpdateParasites=true;
        source.IsInLimbo=true;
        source.Keep_Hidden_Update(TechnoClass::HiddenRole::Launch);
        CHECK(source.Hidden_Fire_Blocked() && Logic.Count()==previousCount+1);
        bite.AI();
        CHECK(source.Get_Coord()==man.Get_Coord());
        Logic.Remove(&source);
        source.HiddenTick=TechnoClass::HiddenRole::None;
        Rule->UpdateParasites=false;
        CHECK(man.hits==1 && man.last==13 && !man.forced && ParticleSystems.Count()==systems);
        bite.AI();
        CHECK(man.hits==1 && bite.DamageDeliveryTimer.Value()==8);
        weapon->WarheadPtr=last.get();
        bite.DamageDeliveryTimer=0;
        Rule->DefaultSparkSystem=nullptr;
        bite.AI();
        CHECK(man.hits==2 && !man.forced && ParticleSystems.Count()==systems+1);
        if (ParticleSystems.Count()==systems+1) {
            CHECK(ParticleSystems[systems]->Class==&effect);
            delete ParticleSystems[systems];
        }
        bite.Victim=&tank;
        bite.DamageDeliveryTimer=0;
        bite.AI();
        CHECK(tank.hits==1 && tank.forced && tank.last==77 && ParticleSystems.Count()==systems);
        {
            auto air=std::make_unique<AircraftTypeClass>("A_LEECH_AIR");
            ParasiteTarget<AircraftClass> plane;
            plane.Class=air.get();
            plane.House=&house;
            plane.Strength=45;
            plane.IsActive=true;
            plane.ObjectClass::Set_Coord(where);
            bite.Victim=&plane;
            bite.DamageDeliveryTimer=0;
            bite.AI();
            CHECK(plane.hits==1 && plane.forced && plane.last==45 && ParticleSystems.Count()==systems);
            bite.Victim=&tank;
        }
        grapple.End=-1;
        bite.UpdateSquid();
        CHECK(!bite.GrappleAnim && bite.GrappleState==1);
        const int trackers=AnimPtrTracker.Count();
        bite.Clear_Grapple();
        grapple.End=grapple.LoopEnd=240;
        bite.UpdateSquid();
        CHECK(bite.GrappleAnim && bite.GrappleAnim->Type==&grapple &&
            bite.GrappleAnim->OwnerObject==&tank && source.remaps==1);
        bite.Clear_Grapple();
        CHECK(!bite.GrappleAnim && AnimPtrTracker.Count()==trackers);
        weapon->WarheadPtr=first.get();
        bite.UpdateSquid();
        CHECK(!bite.GrappleAnim);
        bite.Clear_Grapple();
        Rule->DefaultSparkSystem=sparks;
    }
    {
        ParticleSystemTypeClass replacement("A_OTHER_SPARKS");
        AnimTypeClass unrelated("A_OTHER_GRAB");
        const auto stale=M::ParasiteFor(*model,*last);
        CHECK(stale.system==-1 && stale.grapple==-1 && stale.cull==(YR_CULL_UNIT|YR_CULL_AIRCRAFT));
    }
    M::Configure(&cfg,YR_TECHNO_UNIT,model->Fetch_Heap_ID(),"A_NO_PARASITE");
    CHECK(M::ParasiteFor(*model,*last).cull==YR_CULL_INFANTRY);
    bite.DamageDeliveryTimer=0;
    bite.Victim=&man;
    bite.AI();
    CHECK(man.hits==3 && man.forced && man.last==77);
    bite.Victim=nullptr;
    model->Weapons[0].Weapon=nullptr;
}
static void CheckSquidRelease(HouseClass& house, UnitTypeClass& hull, bool direct) {
    struct Ship final : PlacementActor<UnitClass> {
        bool hit{},stunned{};
        mutable bool announced{};
        CellClass* Get_Cell_Ptr() const override { return nullptr; }
        void Death_Announcement(TechnoClass const* source) const override {
            CHECK(!source && IsSinking && !ParasiteEatingMe);
            announced=true;
        }
        void Stun() override { stunned=true; }
        ResultType Take_Damage(int& damage,int distance,const WarheadTypeClass* wh,TechnoClass* source,
                               bool forced,bool crew,HouseClass* other) override {
            CHECK(!source && wh==Rule->C4Warhead && forced && !crew && !distance && !other);
            CHECK(!ParasiteEatingMe && !IsSinking && damage==Strength);
            hit=true;
            return RESULT_DESTROYED;
        }
    } ship;
    auto squid=std::make_unique<UnitTypeClass>("A_SQUID");
    auto warhead=std::make_unique<WarheadTypeClass>("A_GRAB");
    auto weapon=std::make_unique<WeaponTypeClass>("A_GRAB_WEAPON");
    const auto* oldC4=Rule->C4Warhead;
    Rule->C4Warhead=warhead.get();
    warhead->Culling=warhead->Parasite=true;
    warhead->AffectsOwner=1;
    warhead->CullingChance[0]=warhead->CullingBelowHealth[0]=100;
    weapon->WarheadPtr=warhead.get();
    squid->Weapons[0].Weapon=weapon.get();
    squid->Naval=squid->IsTrainable=false;
    auto* source=new PlacementActor<UnitClass>;
    source->Class=squid.get();
    ship.Class=&hull;
    ship.House=source->House=&house;
    ship.IsActive=source->IsActive=true;
    ship.Strength=1;
    source->Strength=100;
    const auto hp=hull.MaxStrength;
    hull.MaxStrength=100;
    const int before=deleted;
    auto* grab=new ParasiteClass(source);
    source->ParasiteImUsing=grab;
    ship.ParasiteEatingMe=source;
    grab->Victim=&ship;
    grab->SuppressionTimer=10; // No exit cell. Owner destructor frees grab during UpdateSquid.
    grab->GrappleState=4;
    CHECK(!Rule->SplashList.Count() && grab->Active_Weapon()==weapon.get());
    grab->UpdateSquid();
    CHECK(deleted==before+1 && !ship.ParasiteEatingMe && !ship.ParalysisTimer.Value());
    CHECK(ship.hit!=direct && ship.IsSinking==direct && ship.announced==direct && ship.stunned==direct);
    hull.MaxStrength=hp;
    Rule->C4Warhead=oldC4;
    squid->Weapons[0].Weapon=nullptr;
}
struct Product final : UnitTypeClass {
    Product() : UnitTypeClass("A_PRODUCT") {}
    ObjectClass* Create_One_Of(HouseClass* house) const override {
        auto* obj=new Vehicle;
        obj->Class=const_cast<Product*>(this);
        obj->House=house;
        obj->Strength=50;
        obj->IsActive=true;
        obj->IsInLimbo=true;
        return obj;
    }
};
// The actual extension anchors profiles beside the fixture executable.
static void ProfileChecks(HouseClass& player) {
    namespace C=GameExtensions::Control;
    const auto* api=static_cast<const YR_AchievementV1*>(GameExtensions::GameModule().FindService(
        YR_ACHIEVEMENT_SERVICE,1,sizeof(YR_AchievementV1)));
    CHECK(api && api->accept && api->struct_size>=sizeof(YR_AchievementTimingV1));
    wchar_t exe[MAX_PATH]{};
    const auto length=GetModuleFileNameW(nullptr,exe,MAX_PATH);
    CHECK(length && length<MAX_PATH && wcsrchr(exe,L'\\'));
    std::wstring path(exe,wcsrchr(exe,L'\\')+1);
    char name[48]{};
    sprintf_s(name,"yr_record_%lu_%llu",GetCurrentProcessId(),GetTickCount64());
    path.append(name,name+std::strlen(name));
    CHECK(CreateDirectoryW(path.c_str(),nullptr));
    const auto mod=path+L"\\sandbox";
    const auto folder=mod+L"\\local";
    const auto file=folder+L"\\records.ini";
    auto settings=std::make_unique<CCINIClass>();
    settings->Put_String("AchievementSystem","Enabled","yes");
    settings->Put_String("AchievementSystem","Directory",name);
    settings->Put_String("AchievementSystem","ModID","sandbox");
    settings->Put_String("AchievementSystem","Profile","local");
    auto add=[&](const char* index,const char* id,const char* when) {
        settings->Put_String("AchievementRecords",index,id);
        settings->Put_String(id,"Operation","Add");
        settings->Put_String(id,"Metric","Parameter");
        settings->Put_String(id,"Timing",when);
    };
    add("0","Instant","Immediate");
    add("1","Won","Win");
    add("2","Lost","Loss");
    add("3","Either","End");
    GameExtensions::ConfigView view(settings.get(),"profile");
    const auto previous=player.LocalRecords;
    const auto observer=Session.MultiplayerObserver;
    Session.MultiplayerObserver=false;
    player.LocalRecords={};
    C::ConfigureRecords(&view);
    CHECK(api->accept("Instant") && !api->accept("Lost") && !api->accept("Unknown"));
    const auto read=[&](const wchar_t* key) {
        return GetPrivateProfileIntW(L"Achievements",key,0,file.c_str());
    };
    const auto initial=player.LocalRecords;
    C::Record("Unknown",-1,17);
    C::Record("Instant",player.Fetch_Heap_ID()+1,17);
    Session.MultiplayerObserver=true;
    C::Record("Instant",-1,17);
    Session.MultiplayerObserver=false;
    CHECK(!player.LocalRecords.Sequence && GetFileAttributesW(file.c_str())==INVALID_FILE_ATTRIBUTES);
    C::Record("Instant",-1,4);
    CHECK(player.LocalRecords.Sequence==1 && read(L"Instant")==4);
    // Replaying a loaded operation must not add it twice.
    player.LocalRecords=initial;
    C::Record("Instant",-1,4);
    CHECK(player.LocalRecords.Sequence==1 && read(L"Instant")==4);
    C::Record("Won",-1,5);
    C::Record("Lost",-1,6);
    C::Record("Either",-1,7);
    CHECK(player.LocalRecords.Sequence==4 && !read(L"Won") && !read(L"Lost") && !read(L"Either"));
    IStream* data{};
    CHECK(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&data)) && SUCCEEDED(C::SaveRecords(data)));
    C::ConfigureRecords(nullptr);
    C::ConfigureRecords(&view);
    C::FinishRecords(true);
    CHECK(!read(L"Won") && !read(L"Either"));
    auto restore=[&] { return SUCCEEDED(data->Seek({},STREAM_SEEK_SET,nullptr)) && SUCCEEDED(C::LoadRecords(data)); };
    CHECK(restore());
    C::FinishRecords(true);
    CHECK(read(L"Won")==5 && !read(L"Lost") && read(L"Either")==7);
    CHECK(restore());
    C::FinishRecords(true);
    CHECK(read(L"Won")==5 && read(L"Either")==7);
    CHECK(restore());
    ULARGE_INTEGER shortImage{};
    shortImage.QuadPart=5;
    CHECK(SUCCEEDED(data->SetSize(shortImage)) && !restore());
    data->Release();
    C::FinishRecords(false);
    CHECK(!read(L"Lost"));
    C::Record("Lost",-1,9);
    C::FinishRecords(false);
    CHECK(read(L"Lost")==9);
    // The optional session tail. The module accepts exactly the three known
    // kinds; the host reports the kind before configure on the success path.
    const auto* session=static_cast<const YR_AchievementSessionV1*>(
        GameExtensions::GameModule().FindService(YR_ACHIEVEMENT_SERVICE,1,sizeof(YR_AchievementSessionV1)));
    CHECK(session && session->session && session->session(YR_SESSION_MULTIPLAYER) &&
        session->session(YR_SESSION_SKIRMISH) && session->session(YR_SESSION_CAMPAIGN) &&
        !session->session(3));
    const GameType sessionType=Session.Type;
    for (const auto kind:{GAME_NORMAL,GAME_SKIRMISH,GAME_IPX}) {
        Session.Type=kind;
        C::ConfigureRecords(nullptr);
        C::ConfigureRecords(&view);
        C::ConfigureRecords(nullptr);
        CHECK(!api->accept("Instant"));
    }
    Session.Type=sessionType;
    C::ConfigureRecords(nullptr);
    CHECK(!api->accept("Instant"));
    Session.MultiplayerObserver=observer;
    player.LocalRecords=previous;
    CHECK(DeleteFileW(file.c_str()) && RemoveDirectoryW(folder.c_str()) &&
        RemoveDirectoryW(mod.c_str()) && RemoveDirectoryW(path.c_str()));
}
static void AutoDeathChecks(HouseClass& player,HouseClass& enemy) {
    namespace U=GameExtensions::Units;
    struct TestUnit final : PlacementActor<UnitClass> {
        int removed{},damaged{},credited{};
        // This fixture uses a synthetic map and has no linked locomotor.
        bool Mark(MarkType m) override { if (m!=MARK_CHANGE) IsDown=m!=MARK_UP; return true; }
        void Stun() override {}
        bool Limbo() override { return IsInLimbo=true; }
        void RegisterDestruction(TechnoClass*) override { ++credited; }
        void Delete_Me() override { ++removed; IsActive=false; }
        ResultType Take_Damage(int& amount,int,const WarheadTypeClass*,TechnoClass*,bool force,bool,HouseClass*) override {
            if (amount==Strength && force) ++damaged;
            return RESULT_DESTROYED;
        }
    };
    using Values=std::map<std::string,std::string>;
    Values values;
    YR_SidebarConfigV2 cfg{"auto",&values,[](void* context,uint32_t source,const char* section,const char* key,char* out,uint32_t size)->int32_t {
        const auto& data=*static_cast<Values*>(context);
        const auto it=data.find(std::string(source==YR_INI_MAP ? "m." : "")+section+"."+key);
        if (it==data.end() || size<=it->second.size()) return 0;
        std::memcpy(out,it->second.c_str(),it->second.size()+1);
        return int(it->second.size());
    }};
    {
        namespace F=GameExtensions::FlightPath;
        auto type=std::make_unique<AircraftTypeClass>("A_FLIGHT");
        U::IndexType(*type,cfg);
        const auto initial=F::For(type.get());
        CHECK(!type->CanUseWaypoint() && !initial.extended && !initial.smooth && !initial.scramble && !initial.Hover());
        values={{"General.ExtendedAircraftMissions","yes"},{"General.ExtendedAircraftMissions.UnlandDamage","5"},
            {"A_FLIGHT.ExtendedAircraftMissions.RearApproach","no"},
            {"A_FLIGHT.ExtendedAircraftMissions.SmoothMoving","yes"},
            {"m.A_FLIGHT.ExtendedAircraftMissions.SmoothMoving","no"}};
        U::IndexType(*type,cfg);
        const auto m=F::For(type.get());
        CHECK(type->CanUseWaypoint() && m.extended && m.descend && m.scramble && !m.rear && !m.smooth && m.Hover() && m.damage==5);
        CHECK(m.DamageDue(11,8,1) && !m.DamageDue(12,8,1) && m.DamageDue(15,8,1));
        values["A_FLIGHT.ExtendedAircraftMissions.UnlandDamage"]="0";
        values["A_FLIGHT.ExtendedAircraftMissions.FastScramble"]="no";
        U::IndexType(*type,cfg);
        const auto steady=F::For(type.get());
        CHECK(steady.Hover() && !steady.DamageDue(11,8,1) && !steady.scramble);
        values["m.A_FLIGHT.ExtendedAircraftMissions"]="no";
        U::IndexType(*type,cfg);
        CHECK(!type->CanUseWaypoint());
        values.erase("m.A_FLIGHT.ExtendedAircraftMissions");
        U::IndexType(*type,cfg);
        CHECK(F::ApproachLevel(600,20,100,200,true)==310 && F::ApproachLevel(600,20,0,200,true)==20);
        CHECK(F::ApproachLevel(600,20,100,200,false)==600 && F::ApproachLevel(600,20,0,0,true)==600);
        CHECK(F::Aligned(65530,10) && !F::Aligned(16384,0) && !F::Aligned(0,32768));
        CHECK(F::TurnRadius(100,0)==0 && F::TurnRadius(100,4)>F::TurnRadius(100,8));
        struct Patrol final : PlacementActor<AircraftClass> {
            void Assign_Destination(AbstractClass* dest,bool) override { NavCom=dest; }
            void QueueMission(MissionType m,bool) override { MissionQueue=m; }
        };
        auto plane=std::make_unique<Patrol>();
        type->IsAirportBound=true;
        plane->Class=type.get();
        plane->House=&player;
        plane->Strength=100;
        plane->IsActive=true;
        plane->IsInLimbo=plane->IsALoaner=false;
        plane->CurrentMission=MISSION_ATTACK;
        plane->MissionQueue=MISSION_NONE;
        plane->Status=10; // RETURN_TO_BASE with a pending round
        plane->IsToSpendAmmo=true;
        plane->Ammo=type->MaxAmmo=-1;
        plane->ArchiveTarget=home;
        CHECK(plane->Do_MISSION_ATTACK()==1 && !plane->IsToSpendAmmo && plane->Ammo==-1);
        CHECK(plane->MissionQueue==MISSION_GUARD_AREA && plane->NavCom==home);
        plane->CurrentMission=MISSION_GUARD_AREA;
        plane->MissionQueue=MISSION_NONE;
        CHECK(plane->Do_MISSION_GUARD_AREA()==1 && plane->MissionQueue==MISSION_NONE && plane->NavCom==home);
        plane->NavCom=nullptr;
        plane->ArchiveTarget=nullptr;
        values.clear();
        U::IndexType(*type,cfg);
        CHECK(!F::For(type.get()).extended && !F::For(type.get()).Hover());
    }
    {
        namespace H=GameExtensions::Hull;
        auto type=std::make_unique<UnitTypeClass>("A_HULL");
        struct HullTarget final : PlacementActor<UnitClass> {
            int hits{};
            ResultType Take_Damage(int& amount,int,const WarheadTypeClass*,TechnoClass*,bool,bool,HouseClass*) override {
                if (amount==10) ++hits;
                return RESULT_NONE;
            }
        };
        auto hull=std::make_unique<HullTarget>();
        hull->Class=type.get();
        hull->House=&player;
        hull->IsInLimbo=false;
        hull->IsActive=hull->IsDown=true;
        hull->Strength=100;
        hull->PositionCoord=home->Center_Coord();
        hull->PrimaryFacing.Set(DirType(FACING_N));
        auto at=[&](int i){return ::Adjacent_Cell(home->CellID,FacingType(i));};
        const auto originalGame=Session.Type;
        Session.Type=GAME_NORMAL;
        const auto origin=home->CellID;
        auto* head=home->OccupierPtr;
        values={{"A_HULL.Foundation","3x1"},{"A_HULL.Foundation.MaxClimb","0"}};
        U::IndexType(*type,cfg);
        CHECK(H::Shape(type.get(),0).size()==3 && H::Shape(type.get(),2).size()==3);
        CHECK(H::Hits(*hull).enabled && !H::Hits(*hull).perCell && !H::Hits(*hull).all);
        H::Place(*hull);
        CHECK(H::At(origin,false)==hull.get() && !H::At(origin,false,true) && head==home->OccupierPtr);
        CHECK(H::At(at(0),false)==hull.get() && H::At(at(4),false)==hull.get() && !H::At(at(2),false));
        CellClass edge;
        edge.CellID=at(0);
        CHECK(edge.Cell_Unit(false)==hull.get() && !edge.Cell_Unit(true) && !edge.Is_Clear_To_Build());
        const auto key=[](Cell c){return c.X+c.Y*MAP_CELL_W;};
        const auto slot=key(edge.CellID);
        auto* saved=Map.Array[slot];
        Map.Array[slot]=&edge;
        auto edgeHit=[&]() {
            WarheadTypeClass wh("A_EDGE_HIT");
            wh.PercentAtMax=1;
            wh.MaxAffect=-1;
            wh.SpreadFactor=0;
            hull->hits=0;
            Explosion_Damage(edge.Center_Coord(),10,nullptr,&wh,false,&enemy);
            return hull->hits;
        };
        CHECK(edgeHit()==1);
        hull->PrimaryFacing.Set(DirType(FACING_E));
        H::Place(*hull);
        CHECK(!H::At(at(0),false) && H::At(at(6),false)==hull.get() && H::At(at(2),false)==hull.get());
        hull->IsOnBridge=true;
        H::Place(*hull);
        CHECK(!H::At(at(2),false) && H::At(at(2),true)==hull.get());
        H::Remove(*hull);
        CHECK(!H::At(at(2),true));
        U::RebuildActorIndexes();
        CHECK(H::At(at(2),true)==hull.get());
        hull->IsInLimbo=true;
        CHECK(!H::At(at(2),true));
        H::Remove(*hull);
        hull->IsInLimbo=hull->IsOnBridge=false;
        hull->IsDown=true;
        values["m.A_HULL.Foundation.Rotates"]="no";
        values["A_HULL.Foundation.PerCellDamage"]="yes";
        values["A_HULL.Foundation.HitAllCells"]="yes";
        U::IndexType(*type,cfg);
        H::Place(*hull);
        CHECK(H::At(at(0),false)==hull.get() && !H::At(at(2),false));
        CHECK(H::Hits(*hull).perCell && H::Hits(*hull).all);
        CellClass tail;
        tail.CellID=at(4);
        auto* last=Map.Array[key(tail.CellID)];
        Map.Array[key(tail.CellID)]=&tail;
        CHECK(edgeHit()==3);
        Map.Array[key(tail.CellID)]=last;
        Map.Array[slot]=saved;
        H::Remove(*hull);
        values={{"A_HULL.Foundation","2,1"},{"A_HULL.Foundation.Raster","lattice"}};
        U::IndexType(*type,cfg);
        CHECK(H::Shape(type.get(),0).size()==2 && H::Shape(type.get(),1).size()==2);
        Session.Type=GAME_INTERNET;
        U::IndexType(*type,cfg);
        CHECK(H::Shape(type.get(),0).empty());
        values["Phobos.MultiCell.DisabledInMultiplayer"]="no";
        U::IndexType(*type,cfg);
        CHECK(H::Shape(type.get(),0).size()==2);
        Session.Type=originalGame;
        values["A_HULL.Foundation.Length"]="65";
        U::IndexType(*type,cfg);
        CHECK(H::Shape(type.get(),0).empty() && !H::Hits(*hull).enabled);
        values.clear();
        U::IndexType(*type,cfg);
        hull->IsDown=false;
    }
    {
        namespace D=GameExtensions::AdvancedDrive;
        auto type=std::make_unique<UnitTypeClass>("A_REVERSE");
        auto a=std::make_unique<TestUnit>(),b=std::make_unique<TestUnit>();
        const bool human=player.IsHuman;
        player.IsHuman=true;
        for (auto* u:{a.get(),b.get()}) {
            u->Class=type.get(); u->House=&player; u->PositionCoord=home->Center_Coord();
            u->IsActive=true; u->IsInLimbo=false; u->Strength=100;
            u->PrimaryFacing.Set(DirType(FACING_N));
        }
        CHECK(!D::Order(*a,&player,true) && !D::Backing(*a,FACING_S));
        values={{"A_REVERSE.Locomotor","AdvancedDrive"},{"A_REVERSE.AdvancedDrive.Reverse.Speed","75%"}};
        U::IndexType(*type,cfg);
        CHECK(!D::Order(*a,&enemy,true) && !a->ReverseOrder);
        CHECK(!OutList.Count && CurrentObject.Add(a.get()) && CurrentObject.Add(b.get()));
        D::Selection();
        CHECK(OutList.Count==2 && !a->ReverseOrder && !b->ReverseOrder);
        for (int i=0;i<2;++i) {
            EventClass cmd=OutList.First();
            OutList.Next();
            CHECK(D::Format(cmd.Data.MegaMission,MISSION_MOVE));
            auto malformed=cmd;
            malformed.Data.MegaMission.Mission=MISSION_ATTACK;
            malformed.Execute();
            CHECK(!b->ReverseOrder);
            cmd.Execute(); cmd.Execute();
        }
        CHECK(a->ReverseOrder && b->ReverseOrder && D::Backing(*a,FACING_S) && D::Speed(*a,100)==75);
        type->IsVoxel=false;
        type->WalkFrames=5;
        CHECK(D::WalkFrame(*a,0)==1279 && D::WalkFrame(*a,3)==2 && D::SignedTilt(*a,.05f)==-.05f);
        CHECK(D::Order(*b,&player,false));
        D::Selection();
        CHECK(OutList.Count==1 && OutList.First().Data.MegaMission.IsPlanningEvent==D::Forward);
        OutList.First().Execute();
        OutList.Next();
        CHECK(!a->ReverseOrder && !b->ReverseOrder && !D::Backing(*a,FACING_S) && D::Speed(*a,100)==100);
        CurrentObject.Delete(a.get()); CurrentObject.Delete(b.get());
        player.IsHuman=false;
        a->NavCom=home;
        CHECK(D::Backing(*a,FACING_S) && !D::Backing(*a,FACING_N));
        a->NavCom=nullptr;
        const auto savedFrame=Frame;
        Frame=100;
        D::Damaged(*a);
        CHECK(D::Backing(*a,FACING_S) && !D::Backing(*a,FACING_E)); // ties go forward
        Frame+=151;
        CHECK(!D::Backing(*a,FACING_S));
        player.IsHuman=true;
        type->Locomotor=CLSID_DriveLocomotion;
        a->Locomotion=new DriveLocomotionClass;
        CHECK(SUCCEEDED(a->Locomotion->Link_To_Object(a.get())));
        a->CurrentMission=MISSION_ATTACK;
        a->MissionQueue=MISSION_NONE;
        a->TarCom=b.get();
        a->NavCom=home;
        CHECK(D::Chasing(*a,b.get()) && !D::Chasing(*a,home));
        a->MissionQueue=MISSION_STOP;
        CHECK(!D::Chasing(*a,b.get()));
        a->MissionQueue=MISSION_NONE;
        a->IsAttackedByLocomotor=true;
        CHECK(!D::Chasing(*a,b.get()));
        a->IsAttackedByLocomotor=false;
        a->NavCom=nullptr;
        a->TarCom=nullptr;
        a->CurrentMission=MISSION_GUARD;
        CHECK(D::Get(*a) && !D::Get(*a)->dynamics.enabled);
        values["A_REVERSE.AdvancedDrive.DynamicSpeed"]="yes";
        U::IndexType(*type,cfg);
        const auto profile=*D::Get(*a);
        CHECK(profile.dynamics.enabled);
        a->Set_Speed(0);
        D::Advance(*a,profile,1.,1024,12);
        CHECK(a->Speed==.12);
        D::Advance(*a,profile,1.,1024,12);
        CHECK(a->Speed==.12); // starting a second track this frame gets no second acceleration
        a->Set_Speed(1.);
        D::EnterTrack(*a,profile,FACING_N,FACING_NE,FACING_N);
        CHECK(a->Speed==1.);
        D::EnterTrack(*a,profile,FACING_N,FACING_E,FACING_E);
        CHECK(a->Speed==.60);
        ++Frame;
        D::Advance(*a,profile,1.,1024,12);
        CHECK(std::abs(a->Speed-.64)<.00001);
        ++Frame;
        a->Set_Speed(1.);
        D::Advance(*a,profile,1.,1,12);
        CHECK(std::abs(a->Speed-.90)<.00001);
        ++Frame;
        D::EmergencyStop(*a);
        D::Advance(*a,profile,1.,400,12);
        CHECK(a->DriveBrake && std::abs(a->Speed-.65)<.00001);
        ++Frame;
        a->Set_Speed(.12);
        D::Advance(*a,profile,1.,400,12);
        CHECK(a->Speed==.12); // stop during launch must not accelerate to the rolling limit
        ++Frame;
        D::Advance(*a,profile,1.,400,0);
        CHECK(!a->Speed && !a->DriveBoost);
        D::Reset(*a);
        CHECK(!a->DriveBrake && a->DriveHeading==8 && a->DriveTick<0 && a->DriveHurt<0);
        Frame=savedFrame;
        player.IsHuman=human;
        values["m.A_REVERSE.AdvancedDrive.Reverse"]="no";
        values["A_REVERSE.AdvancedDrive.Hover"]="yes";
        values["A_REVERSE.AdvancedDrive.Hover.Tilt"]="no";
        values["A_REVERSE.AdvancedDrive.Hover.Height"]="48";
        values["A_REVERSE.AdvancedDrive.Hover.Bob"]="0";
        values["A_REVERSE.AdvancedDrive.Hover.Dampen"]="0.5";
        U::IndexType(*type,cfg);
        CHECK(!D::Order(*a,&player,true) && !D::Tilts(*a));
        const auto gravity=Rule->Gravity;
        Rule->Gravity=6;
        a->Set_Height_AGL(0);
        a->IsDown=true;
        a->Path[0]=FACING_NONE;
        D::Hover(*a,true);
        CHECK(!a->DriveAltitude && a->DriveLift==4.);
        D::Hover(*a,true);
        CHECK(a->DriveAltitude==4 && a->Get_Height_AGL()==4);
        a->CurrentMission=MISSION_SLEEP; // no spin RNG in the synthetic fixture
        a->EMPLockRemaining=1;
        D::Hover(*a,false);
        // With clearance 4 < 48/4 the low-altitude term survives EMP.
        // Lift is (6 + 6/3 - 6) * 0.5, then (1 + 6/3 - 6) * 0.5.
        CHECK(a->DriveAltitude==10 && a->DriveLift==1.);
        D::Hover(*a,false);
        CHECK(a->DriveAltitude==11 && a->DriveLift==-1.5);
        a->EMPLockRemaining=0;
        a->IsDown=false;
        Rule->Gravity=gravity;
        values.clear();
        U::IndexType(*type,cfg);
    }
    {
        namespace P=GameExtensions::Units::Parts;
        auto type=std::make_unique<UnitTypeClass>("A_PARENT");
        auto child=std::make_unique<PlacementType<UnitTypeClass,UnitClass>>("A_PART");
        auto host=std::make_unique<TestUnit>();
        host->House=&player; host->Class=type.get(); host->Strength=100;
        host->IsActive=true; host->IsInLimbo=false;
        host->PositionCoord=home->Center_Coord();
        host->PrimaryFacing.Set(DirType(FACING_N));
        values={{"A_PARENT.AttachmentTypes","arm"},{"arm.TechnoType","A_PART"},{"arm.FLH","10,0,12"},
            {"arm.RespawnDelay","3"},{"arm.InheritHeightStatus","no"},{"arm.OccupiesCell","no"},
            {"arm.InheritDestruction","no"},{"arm.TransparentToMouse","yes"},{"arm.YSortPosition","OverParent"},
            {"A_PART.Locomotor","Attachment"},{"General.AttachmentTopLayerMinHeight","500"},
            {"m.A_PART.AttachmentTopLayerMinHeight","256"},{"A_PART.AttachmentUndergroundLayerMaxHeight","-100"}};
        U::IndexType(*type,cfg); U::IndexType(*child,cfg);
        const int start=Frame,count=Units.Count();
        const bool allow=place;
        place=true;
        U::SpawnTick(*host);
        CHECK(Units.Count()==count+1);
        auto* part=Units[count];
        CHECK(part && part->Class==child.get() && P::Linked(*part) && !P::Targetable(*part));
        CHECK(!P::Occupies(*part) && P::Transparent(*part) && !part->IsInLimbo);
        CHECK(!P::SkipPointer(*host) && P::SkipPointer(*part) && !YR::View::VisibleToPointer(*part));
        CHECK(!part->CanBeSelected() && P::Targetable(*host));
        CHECK(placedCoord.Z==host->PositionCoord.Z+12 && placedCoord.Y<host->PositionCoord.Y);
        CHECK(P::Sort(*part,0)==host->Sort_Y()+1 && P::Low(*part));
        host->EMPLockRemaining=9;
        U::SpawnTick(*host);
        CHECK(part->EMPLockRemaining==9 && Units.Count()==count+1);
        host->EMPLockRemaining=0;
        part->PositionCoord=host->PositionCoord;
        part->HeightAGL=0;
        CHECK(P::Layer(*part,LAYER_NONE)==LAYER_GROUND);
        part->HeightAGL=255;
        CHECK(P::Layer(*part,LAYER_NONE)==LAYER_AIR);
        part->HeightAGL=256;
        CHECK(P::Layer(*part,LAYER_NONE)==LAYER_TOP);
        part->HeightAGL=-100;
        CHECK(P::Layer(*part,LAYER_NONE)==LAYER_UNDERGROUND);
        part->HeightAGL=0;
        IStream* data{};
        const unsigned word=P::Word(*host);
        CHECK(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&data)) && SUCCEEDED(P::Save(*host,data)) &&
            SUCCEEDED(P::Save(*part,data)));
        P::Forget(*host); P::Forget(*part);
        CHECK(!P::Linked(*part) && P::Targetable(*part) && !P::Word(*host));
        const bool hostUnit=host->Fetch_RTTI()==RTTI_UNIT, partUnit=part->Fetch_RTTI()==RTTI_UNIT;
        CHECK(FAILED(P::Load(*host,data,hostUnit)) && !P::Word(*host));
        CHECK(SUCCEEDED(data->Seek({},STREAM_SEEK_SET,nullptr)) && SUCCEEDED(P::Load(*host,data,hostUnit)) &&
            SUCCEEDED(P::Load(*part,data,partUnit)) && P::Linked(*part) && P::Word(*host)==word);
        data->Release();
        P::Release(*part,true);
        part->Delete_Me();
        Frame+=2;
        U::SpawnTick(*host);
        CHECK(Units.Count()==count);
        ++Frame;
        U::SpawnTick(*host);
        CHECK(Units.Count()==count+1 && P::Linked(*Units[count]));
        part=Units[count];
        P::Release(*host,true);
        CHECK(!P::Linked(*part) && part->IsActive && P::Targetable(*part));
        part->Delete_Me();
        place=allow;
        Frame=start;
        values.clear();
        U::IndexType(*type,cfg); U::IndexType(*child,cfg);
    }
    {
        namespace D=GameExtensions::Units::Deck;
        auto type=std::make_unique<UnitTypeClass>("A_SHIP");
        auto jet=std::make_unique<BayType>("A_JET_CV");
        auto ship=std::make_unique<TestUnit>();
        ship->House=&player; ship->Class=type.get(); ship->Strength=100;
        ship->IsActive=true; ship->IsInLimbo=false; ship->PositionCoord=home->Center_Coord();
        ship->PrimaryFacing.Set(DirType(FACING_N));
        jet->MaxSpeed=MPHType(40);
        jet->MaxAmmo=3; jet->ReloadRate=0.;
        const auto now=Frame;
        const bool allow=place;
        const int count=Aircraft.Count();
        place=true;
        values={{"A_SHIP.AircraftCarrier","yes"},{"A_SHIP.NumberOfDocks","2"},
            {"A_SHIP.AircraftCarrier.Payloads","A_JET_CV"},{"A_SHIP.AircraftCarrier.PayloadsNum","2"},
            {"A_SHIP.AircraftCarrier.Restore","3"},{"A_SHIP.AircraftCarrier.TakeOff","Runway"},
            {"A_SHIP.AircraftCarrier.RunwayTaxiSpeed","16"},{"A_SHIP.AircraftCarrier.RunwayTakeoffDelay","2"},
            {"A_SHIP.AircraftCarrier.RunwayTurnRate","32768"},{"A_SHIP.AircraftCarrier.RunwayApproachDistance","24"},
            {"A_SHIP.AircraftCarrier.RunwayDescentDistance","40"},{"A_SHIP.AircraftCarrier.TakeoffAcceleration","8"},
            {"A_SHIP.DockingOffset0","0,20,64"},{"A_SHIP.DockingOffset1","0,-20,64"},
            {"A_SHIP.TakeoffRunwayCount","1"},{"A_SHIP.TakeoffRunway0A","0,0,64"},
            {"A_SHIP.TakeoffRunway0Z","40,0,64"},{"A_SHIP.LandingRunwayCount","1"},
            {"A_SHIP.LandingRunway0A","40,0,64"},{"A_SHIP.LandingRunway0Z","0,0,64"}};
        U::IndexType(*type,cfg); U::IndexType(*jet,cfg);
        auto step=[&](){++Frame; U::SpawnTick(*ship);};
        step();
        CHECK(Aircraft.Count()==count+2);
        auto* a=static_cast<BayAircraft*>(Aircraft[count]);
        auto* b=static_cast<BayAircraft*>(Aircraft[count+1]);
        CHECK(D::Controlled(*a) && D::Controlled(*b) && a->PositionCoord!=b->PositionCoord);
        CHECK(D::CanEnter(*a,ship.get()) && a->Ammo==3 && a->PositionCoord.Z==ship->PositionCoord.Z+64);
        auto* spare=static_cast<BayAircraft*>(jet->Create_One_Of(&player));
        CHECK(!D::CanEnter(*spare,ship.get()));
        auto* hostile=static_cast<BayAircraft*>(jet->Create_One_Of(&enemy));
        CHECK(!D::CanEnter(*hostile,ship.get()) && !D::Enter(*hostile,ship.get()));
        hostile->Delete_Me();
        spare->Delete_Me();
        const Coord first=a->PositionCoord;
        ship->PositionCoord=ship->PositionCoord+Coord(4,0,0);
        step();
        CHECK(a->PositionCoord.X==first.X+4);
        const Coord spot=a->PositionCoord,other=b->PositionCoord;
        a->NavCom=home; b->NavCom=home;
        a->MissionQueue=b->MissionQueue=MISSION_MOVE;
        step();
        CHECK(a->PositionCoord!=spot && b->PositionCoord==other && D::Controlled(*a));
        IStream* data{};
        const unsigned crc=D::Word(*ship);
        CHECK(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&data)) && SUCCEEDED(D::Save(*ship,data)));
        D::Release(*ship,false);
        CHECK(!D::Controlled(*a) && !D::Word(*ship));
        IStream* corrupt{};
        const int duplicate[]={2,a->Fetch_ID(),0,0,-1,0,a->Fetch_ID(),0,0,-1,0};
        CHECK(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&corrupt)) &&
            SUCCEEDED(corrupt->Write(duplicate,sizeof duplicate,nullptr)) &&
            SUCCEEDED(corrupt->Seek({},STREAM_SEEK_SET,nullptr)));
        const bool shipUnit=ship->Fetch_RTTI()==RTTI_UNIT;
        CHECK(FAILED(D::Load(*ship,corrupt,shipUnit)) && !D::Controlled(*a) && !D::Word(*ship));
        corrupt->Release();
        CHECK(SUCCEEDED(data->Seek({},STREAM_SEEK_SET,nullptr)) && SUCCEEDED(D::Load(*ship,data,shipUnit)) &&
            D::Controlled(*a) && D::Word(*ship)==crc);
        data->Release();
        for (int i=0;i<100 && D::Controlled(*a);++i) step();
        CHECK(!D::Controlled(*a) && D::Controlled(*b));
        for (int i=0;i<100 && D::Controlled(*b);++i) step();
        CHECK(!D::Controlled(*b));
        a->Ammo=1;
        a->NavCom=ship.get();
        CHECK(a->Do_MISSION_ENTER()==1 && D::Controlled(*a));
        for (int i=0;i<300 && a->PositionCoord!=spot;++i) step();
        step(); step();
        CHECK(a->PositionCoord==spot && a->Ammo==3 && a->CurrentMission==MISSION_GUARD);
        b->Ammo=0;
        step();
        CHECK(D::Controlled(*b));
        D::Release(*b,true);
        b->Delete_Me();
        step(); step();
        CHECK(Aircraft.Count()==count+1);
        step();
        CHECK(Aircraft.Count()==count+2 && D::Controlled(*Aircraft[count+1]));
        b=static_cast<BayAircraft*>(Aircraft[count+1]);
        D::Release(*ship,true);
        CHECK(a->hit && b->hit && !D::Controlled(*a) && !D::Controlled(*b));
        a->Delete_Me(); b->Delete_Me();
        values.clear();
        U::IndexType(*type,cfg); U::IndexType(*jet,cfg);
        place=allow; Frame=now;
    }
    auto model=std::make_unique<UnitTypeClass>("A_DTH");
    auto other=std::make_unique<UnitTypeClass>("A_ALIVE");
    auto unit=std::make_unique<TestUnit>(),sibling=std::make_unique<TestUnit>();
    auto reset=[&](TestUnit& obj) {
        obj.House=&player;
        obj.Class=model.get();
        obj.Strength=100;
        obj.IsActive=true;
        obj.IsInLimbo=false;
        obj.AutoDeathSince=obj.AutoDeathType=-1;
        obj.removed=obj.damaged=obj.credited=0;
    };
    const auto frame=Frame;
    const bool human=player.IsHuman,ai=enemy.IsHuman;
    const auto money=player.Credits,power=player.Power,drain=player.Drain;
    auto bind=[&]() { U::IndexType(*model,cfg); reset(*unit); };
    U::IndexType(*other,cfg);
    bind();
    CHECK(!U::DeathTick(*unit) && unit->AutoDeathType==-1);
    auto beforeAI=[](TechnoClass& actor) {
        LogicClass layer;
        layer.Submit(&actor);
        YR::ECS::ObjectTurn turn(layer);
        CHECK(turn.Take(layer)==&actor);
        const bool consumed=U::BeforeAI(actor,turn);
        layer.Remove(&actor);
        return consumed;
    };
    CHECK(!beforeAI(*unit) && unit->AutoDeathType==-1);
    values={{"A_DTH.AutoDeath.Behavior","Vanish"},{"A_DTH.AutoDeath.AfterDelay","1"},{"m.A_DTH.AutoDeath.AfterDelay","3"}};
    bind();
    CHECK(!beforeAI(*unit) && unit->AutoDeathSince==Frame);
    unit->Class=other.get();
    CHECK(!beforeAI(*unit) && unit->AutoDeathSince==-1 && unit->AutoDeathType==-1);
    unit->Class=model.get();
    CHECK(!U::DeathTick(*unit) && unit->AutoDeathSince==Frame);
    Frame+=2;
    CHECK(!beforeAI(*unit) && !unit->removed && unit->AutoDeathSince==Frame-2);
    ++Frame;
    CHECK(beforeAI(*unit) && unit->removed==1 && unit->credited==1 && !U::DeathTick(*unit));
    values={{"A_DTH.AutoDeath.Behavior","Kill"},{"A_DTH.AutoDeath.OnAmmoDepletion","yes"}};
    auto warhead=std::make_unique<WarheadTypeClass>("A_DTH_WH");
    auto* prior=Rule->C4Warhead;
    Rule->C4Warhead=warhead.get();
    bind();
    model->MaxAmmo=-1;
    unit->Ammo=0;
    CHECK(!U::DeathTick(*unit));
    model->MaxAmmo=5;
    CHECK(beforeAI(*unit) && unit->damaged==1 && !U::DeathTick(*unit));
    Rule->C4Warhead=prior;
    values={{"A_DTH.AutoDeath.Behavior","Vanish"},{"A_DTH.AutoDeath.OnOwnerChange.HumanToComputer","yes"},
        {"CombatDamage.AutoDeath.OnOwnerChange.IgnoreRevertOnExit","yes"}};
    bind();
    player.IsHuman=true;
    enemy.IsHuman=false;
    U::restoringPassenger=unit.get();
    U::DeathOwner(*unit,&enemy);
    U::restoringPassenger=nullptr;
    CHECK(unit->AutoDeathSince==-1);
    U::DeathOwner(*unit,&enemy);
    CHECK(unit->AutoDeathSince==-2);
    unit->House=&enemy;
    CHECK(beforeAI(*unit) && unit->removed==1);
    bind();
    unit->House=&enemy;
    U::DeathOwner(*unit,&player);
    CHECK(unit->AutoDeathSince==-1);
    player.IsHuman=human;
    enemy.IsHuman=ai;
    values={{"A_DTH.AutoDeath.Behavior","Vanish"},{"A_DTH.AutoDeath.PlayerMoney.Max","50"},{"A_DTH.AutoDeath.PlayerMoney.Min","40"}};
    bind();
    reset(*sibling);
    player.Credits=39;
    CHECK(!U::DeathTick(*unit));
    ++Frame;
    player.Credits=50;
    CHECK(beforeAI(*unit));
    player.Credits=51;
    CHECK(U::DeathTick(*sibling));
    ++Frame;
    reset(*unit);
    CHECK(!U::DeathTick(*unit));
    player.Credits=money;
    values={{"A_DTH.AutoDeath.Behavior","Vanish"},{"A_DTH.AutoDeath.PlayerPowerState","Low"}};
    bind();
    player.Power=1;
    player.Drain=2;
    Frame=0;
    CHECK(!U::DeathTick(*unit));
    ++Frame;
    CHECK(U::DeathTick(*unit));
    player.Power=power;
    player.Drain=drain;
    values={{"A_DTH.AutoDeath.Behavior","Vanish"},{"A_DTH.AutoDeath.TechnosExist","A_ALIVE"}};
    bind();
    const int idx=other->Fetch_Heap_ID();
    player.UQuantity.Increment(idx);
    CHECK(!U::DeathTick(*unit));
    values["A_DTH.AutoDeath.TechnosExist.AllowLimboed"]="true";
    bind();
    CHECK(U::DeathTick(*unit));
    player.UQuantity.Decrement(idx);
    values={{"A_DTH.AutoDeath.Behavior","Vanish"},{"A_DTH.AutoDeath.TechnosDontExist","A_ALIVE"}};
    bind();
    player.AUQuantity.Increment(idx);
    CHECK(!U::DeathTick(*unit));
    player.AUQuantity.Decrement(idx);
    ++Frame;
    CHECK(U::DeathTick(*unit));
    values={{"A_DTH.AutoDeath.Behavior","Vanish"},{"A_DTH.AutoDeath.AfterDelay","1"},{"CombatDamage.AutoDeath.AllowLimboed","no"}};
    bind();
    unit->IsInLimbo=true;
    U::HiddenDeath(*unit);
    ++Frame;
    U::TickHiddenDeaths();
    CHECK(!unit->removed && unit->AutoDeathType==-1);
    values["A_DTH.AutoDeath.AllowLimboed"]="yes";
    bind();
    reset(*sibling);
    unit->IsInLimbo=true;
    unit->Transporter=sibling.get();
    sibling->Cargo.Attach(unit.get());
    const bool recalc=player.RecalcPower;
    U::HiddenDeath(*unit);
    U::TickHiddenDeaths();
    CHECK(!unit->removed && unit->AutoDeathSince==Frame);
    U::ForgetDeath(*unit);
    U::RebuildActorIndexes();
    ++Frame;
    {
        LogicClass outer,inner;
        YR::ECS::ObjectTurn pass(outer);
        inner.Update_Objects();
        CHECK(!unit->removed && !unit->credited && sibling->Cargo.How_Many()==1);
    }
    U::TickHiddenDeaths();
    CHECK(unit->removed==1 && unit->credited==1 && !sibling->Cargo.How_Many() && !unit->Transporter);
    player.RecalcPower=recalc;
    values.clear();
    U::IndexType(*model,cfg);
    Frame=frame;
}
static void TrafficChecks(CellClass& tile,HouseClass& player,HouseClass& enemy) {
    struct Driver final : PlacementActor<UnitClass> {
        int called{};
        CellClass* source{};
        CellClass* spare{};
        CellClass* exit{};
        bool refused{};
        CellClass* Get_Cell_Ptr() const override { return source; }
        Coord Destination_Coord(TechnoClass*) const override { return source->Center_Coord(); }
        void Assign_Destination(AbstractClass* target,bool) override { if (!refused) NavCom=target; }
        void QueueMission(MissionType m,bool) override { MissionQueue=m; }
        void Scatter(const Coord&,bool forced,bool urgent) override {
            ++called;
            if (forced && urgent) Yield_To_Cell(FACING_N);
        }
        MoveType Can_Enter_Cell(const CellClass* c,FacingType,int,const CellClass*,bool) const override {
            return c==exit ? MOVE_OK : c==spare ? MOVE_TEMP : MOVE_NO;
        }
    };
    auto type=std::make_unique<UnitTypeClass>("A_TRAFFIC");
    type->MaxSpeed=MPHType(32);
    auto mover=std::make_unique<Driver>(),block=std::make_unique<Driver>(),side=std::make_unique<Driver>();
    auto around=std::make_unique<CellClass[]>(8);
    CellClass* old[8]{};
    for (int i=0;i<8;++i) {
        auto& c=around[i];
        c.CellID=::Adjacent_Cell(tile.CellID,FacingType(i));
        auto& slot=Map.Array[c.CellID.X+c.CellID.Y*MAP_CELL_H];
        old[i]=slot;
        slot=&c;
    }
    const bool human=player.IsHuman,control=player.IsPlayerControl,enabled=Rule->ExtendedScatterAction;
    const int close=Rule->CloseEnoughDistance;
    const auto now=Frame;
    auto* contents=tile.OccupierPtr;
    player.IsHuman=player.IsPlayerControl=false;
    Rule->ExtendedScatterAction=true;
    Rule->CloseEnoughDistance=32;
    for (auto* p:{mover.get(),block.get(),side.get()}) {
        p->House=&player;
        p->Class=type.get();
        p->Strength=100;
        p->IsActive=true;
        p->IsInLimbo=false;
        p->CurrentMission=MISSION_MOVE;
        p->MissionQueue=MISSION_NONE;
        p->PositionCoord=tile.Center_Coord();
        p->source=&tile;
        p->spare=&around[0];
        p->exit=&around[2];
    }
    tile.OccupierPtr=block.get();
    around[4].OccupierPtr=side.get();
    block->NavCom=&around[6];
    mover->QueueUpToEnter=block.get();
    tile.Incoming_Traffic(mover.get(),false);
    CHECK(!block->called && !side->called);
    mover->QueueUpToEnter=nullptr;
    block->IsTethered=true;
    tile.Incoming_Traffic(mover.get(),false);
    CHECK(!block->called);
    block->IsTethered=false;
    block->CurrentMission=MISSION_ATTACK;
    tile.Incoming_Traffic(mover.get(),false);
    CHECK(!block->called);
    block->CurrentMission=MISSION_MOVE;
    block->refused=true;
    tile.Incoming_Traffic(mover.get(),false);
    CHECK(block->called==1 && block->MissionQueue==MISSION_NONE && !block->Is_Yielding() && !block->NavQueue.Count() && block->NavCom==&around[6]);
    block->refused=false;
    tile.Incoming_Traffic(mover.get(),false);
    CHECK(block->called==2 && !side->called && block->Is_Yielding() && block->NavCom==&around[2] &&
        block->NavQueue.Count()==1 && block->NavQueue[0]==&around[6] && !block->Traffic_Range(32));
    player.IsHuman=true;
    side->House=&enemy;
    tile.Incoming_Traffic(mover.get(),false);
    CHECK(!side->called && block->called==2);
    side->House=&player;
    side->exit=nullptr;
    tile.Incoming_Traffic(mover.get(),false);
    CHECK(player.Is_Human_Player() && Map.In_Radar(around[4].CellID) && Map.In_Radar(around[0].CellID));
    CHECK(Map[around[4].CellID].Cell_Occupier(false)==side.get() && side->called==1);
    CHECK(side->NavCom==&around[0] && side->Is_Yielding());
    side->AbortMotion();
    CHECK(!side->Is_Yielding() && !side->NavCom);
    Frame=now+60;
    CHECK(block->Is_Yielding());
    ++Frame;
    CHECK(!block->Is_Yielding() && block->Traffic_Range(32)==32);
    auto inf=std::make_unique<GuardMember>();
    inf->YieldDeadline=unsigned(Frame)+61;
    CHECK(inf->Traffic_Range(32)==128);
    block->NavQueue.Clear();
    block->NavCom=nullptr;
    block->PrimaryFacing.Set(DirType(FACING_N));
    mover->PrimaryFacing.Set(DirType(FACING_N));
    tile.Incoming_Traffic(mover.get(),false,true);
    CHECK(block->called==2 && side->called==1);
    block->PrimaryFacing.Set(DirType(FACING_S));
    block->PositionCoord=Coord((tile.CellID.X<<8)+129,(tile.CellID.Y<<8)+128,0);
    tile.Incoming_Traffic(mover.get(),false,true);
    CHECK(block->called==2);
    block->PositionCoord=Coord((tile.CellID.X<<8)+128,(tile.CellID.Y<<8)+128,0);
    tile.Incoming_Traffic(mover.get(),false,true);
    CHECK(block->called==3 && block->Is_Yielding() && side->called==1);
    block->NavCom=nullptr;
    tile.OccupierPtr=contents;
    around[4].OccupierPtr=nullptr;
    for (int i=0;i<8;++i) {
        auto c=around[i].CellID;
        Map.Array[c.X+c.Y*MAP_CELL_H]=old[i];
    }
    Frame=now;
    player.IsHuman=human;
    player.IsPlayerControl=control;
    Rule->ExtendedScatterAction=enabled;
    Rule->CloseEnoughDistance=close;
}
static void LauncherChecks(CellClass& tile,HouseClass& player) {
    struct Rider final : PlacementActor<UnitClass> {
        bool denied{},killed{};
        int depth{-1}, attempts{};
        bool Limbo() override { if (denied) return false; IsInLimbo=true; return true; }
        bool Unlimbo(const Coord& at,Dir256 facing) override {
            ++attempts;
            depth=ScenarioInit;
            return PlacementActor::Unlimbo(at,facing);
        }
        void Assign_Target(AbstractClass* what) override { TarCom=what; }
        ResultType Take_Damage(int& amount,int distance,const WarheadTypeClass* wh,TechnoClass* source,
            bool force,bool crew,HouseClass* h) override {
            killed=amount==Strength && wh==Rule->C4Warhead && !distance && force && !crew && !source && h==House;
            return RESULT_DESTROYED;
        }
    };
    auto type=std::make_unique<UnitTypeClass>("A_LAUNCHER");
    type->Speed=SPEED_TRACK;
    type->MZone=MZONE_NORMAL;
    auto unit=std::make_unique<Rider>();
    auto target=std::make_unique<Vehicle>();
    unit->Class=target->Class=type.get();
    unit->House=target->House=&player;
    unit->Strength=target->Strength=100;
    unit->IsActive=target->IsActive=true;
    unit->IsInLimbo=target->IsInLimbo=false;
    unit->PrimaryFacing.Set(DirType(DIR_E));
    auto wh=std::make_unique<WarheadTypeClass>("A_LAND");
    auto projectile=std::make_unique<BulletTypeClass>("A_RETURN");
    auto weapon=std::make_unique<WeaponTypeClass>("A_FLIGHT");
    weapon->WarheadPtr=wh.get();
    weapon->Bullet=projectile.get();
    weapon->LimboLaunch=true;
    auto bullet=std::make_unique<BulletClass>();
    bullet->Construct(projectile.get(),target.get(),unit.get(),1,wh.get(),40,false);
    bullet->Set_Weapon_Type(weapon.get());
    CHECK(!wh->UnlimboDetonate && !wh->ReturnExact && wh->ReturnKeepTarget && wh->ReturnKeepSelected);
    CHECK(!bullet->Carry_Launcher(*unit) && !unit->IsInLimbo);
    auto ini=std::make_unique<CCINIClass>();
    ini->Put_String(wh->Name(),"UnlimboDetonate","yes");
    ini->Put_String(wh->Name(),"UnlimboDetonate.ForceLocation","yes");
    ini->Put_String(wh->Name(),"UnlimboDetonate.KeepSelected","no");
    CHECK(wh->Read_INI(*ini) && wh->UnlimboDetonate && wh->ReturnExact && !wh->ReturnKeepSelected);
    wh->Parasite=true;
    CHECK(!bullet->Carry_Launcher(*unit) && !unit->IsInLimbo);
    wh->Parasite=false;
    unit->denied=true;
    CHECK(!bullet->Carry_Launcher(*unit) && !bullet->ReturnMode);
    unit->denied=false;
    const auto prior=place;
    place=true;
    const int depth=ScenarioInit;
    const auto center=tile.Center_Coord();
    const Coord point(center.X+53,center.Y-23,center.Z+384);
    CHECK(bullet->Carry_Launcher(*unit) && unit->IsInLimbo && bullet->ReturnMode==7);
    CHECK(!bullet->Carry_Launcher(*unit));
    bullet->Return_Launcher(point);
    CHECK(!bullet->ReturnMode && unit->attempts==1 && unit->depth==depth+1 && ScenarioInit==depth &&
        !unit->IsInLimbo && placedCoord==point && placedFacing==DIR_E && unit->TarCom==target.get());
    bullet->Return_Launcher(point);
    CHECK(unit->attempts==1);
    ini->Put_String(wh->Name(),"UnlimboDetonate.ForceLocation","no");
    ini->Put_String(wh->Name(),"UnlimboDetonate.KeepTarget","no");
    CHECK(wh->Read_INI(*ini) && !wh->ReturnKeepTarget && !wh->ReturnExact);
    target->flying=true;
    CHECK(bullet->Carry_Launcher(*unit));
    bullet->Return_Launcher(point);
    CHECK(unit->depth==depth && !unit->TarCom && unit->IsFalling &&
        placedCoord.X==center.X && placedCoord.Y==center.Y && placedCoord.Z==point.Z);
    target->flying=false;
    unit->IsFalling=false;
    const auto old=Rule->C4Warhead;
    Rule->C4Warhead=wh.get();
    place=false;
    wh->ReturnExact=true;
    CHECK(bullet->Carry_Launcher(*unit));
    bullet->Return_Launcher(point);
    CHECK(unit->killed && unit->IsInLimbo && !bullet->ReturnMode && ScenarioInit==depth && unit->attempts==3);
    Rule->C4Warhead=old;
    place=prior;
}
static void SpawnPolicies(const YR_SidebarConfigV2& cfg,CellClass& tile,HouseClass& player,HouseClass& enemy) {
    namespace U=GameExtensions::Units;
    struct Reward final : UnitTypeClass {
        Reward() : UnitTypeClass("A_REWARD") {}
        mutable int made{};
        mutable Vehicle* last{};
        ObjectClass* Create_One_Of(HouseClass* owner) const override {
            ++made;
            last=new Vehicle;
            last->Class=const_cast<Reward*>(this);
            last->recordSpawn=true;
            last->House=owner;
            last->Strength=50;
            last->IsActive=last->IsInLimbo=true;
            return last;
        }
    };
    auto reward=std::make_unique<Reward>();
    auto box=std::make_unique<UnitTypeClass>("A_BOX");
    auto death=std::make_unique<UnitTypeClass>("A_DYING");
    auto squad=std::make_unique<UnitTypeClass>("A_SQUAD");
    box->MaxAmmo=8;
    reward->MaxAmmo=4;
    reward->MaxStrength=100;
    reward->IsTrainable=true;
    reward->Speed=SPEED_TRACK;
    reward->MZone=MZONE_NORMAL;
    GameExtensions::ConfigureRuleType(cfg,*box);
    GameExtensions::ConfigureRuleType(cfg,*death);
    GameExtensions::ConfigureRuleType(cfg,*squad);
    GameExtensions::ConfigureRuleType(cfg,*reward);
    auto* previous=TacticalMap;
    const auto bounds=Map.LocalRect;
    const auto cost=Ground[LAND_CLEAR].Cost[SPEED_TRACK];
    const auto flag=tile.Flag.Composite;
    const auto land=tile.Land;
    const bool prior=place;
    {
        auto display=std::make_unique<Tactical>();
        Map.LocalRect=Map.PlayRect;
        Ground[LAND_CLEAR].Cost[SPEED_TRACK]=1;
        tile.Flag.Composite=0;
        tile.Land=LAND_CLEAR;
        LauncherChecks(tile,player);
        const auto init=[&](Vehicle& v,UnitTypeClass* type) {
            v.Class=type;
            v.House=&player;
            v.IsActive=true;
            v.IsInLimbo=false;
            v.PositionCoord=Coord(tile.CellID);
            v.Strength=60;
            v.CurrentMission=MISSION_GUARD;
        };
        auto parentObject=std::make_unique<Vehicle>();
        auto& parent=*parentObject;
        init(parent,box.get());
        parent.Group=3;
        parent.PrimaryFacing.Set(DirType(DIR_W));
        parent.SecondaryFacing.Set(DirType(DIR_E));
        parent.NavCom=&tile;
        parent.Assign_Archive_Target(&tile);
        parent.Veterancy.Experience=1.25f;
        parent.Ammo=6;
        parent.Arm=17;
        place=false;
        const int before=deleted;
        CHECK(!U::SpawnTick(parent) && parent.SpawnSlot==1 && !reward->made);
        CHECK(!U::SpawnTick(parent) && deleted==before+1 && !parent.SpawnRounds && reward->made==1);
        place=true;
        CHECK(!U::SpawnTick(parent) && parent.SpawnRounds==1 && reward->made==2);
        auto* prize=reward->last;
        CHECK(prize && prize->House==&player && prize->Group==3 && prize->Strength==37 &&
            prize->EstimatedHealth==37 && prize->Ammo==4 && int(prize->Arm)==17 &&
            prize->Veterancy.Experience==1.25f && prize->SpawnRounds==-1 && !prize->IsInLimbo);
        CHECK(prize->PrimaryFacing.Current().As_Dir256()==DIR_W &&
            prize->SecondaryFacing.Current().As_Dir256()==DIR_E && prize->NavCom==&tile && prize->ArchiveTarget==&tile);
        CHECK(!U::SpawnTick(parent) && !U::SpawnTick(*prize) && reward->made==2);
        delete prize;
        auto lostObject=std::make_unique<Vehicle>();
        auto& lost=*lostObject;
        init(lost,death.get());
        CHECK(!U::SpawnTick(lost) && reward->made==2);
        U::OnDestroyed(lost);
        U::OnDestroyed(lost);
        CHECK(lost.SpawnRounds==-1 && reward->made==3);
        delete reward->last;
        auto leaderObject=std::make_unique<Vehicle>();
        auto& leader=*leaderObject;
        init(leader,squad.get());
        place=false;
        CHECK(!U::SpawnTick(leader) && leader.SquadHead<0 && !leader.SpawnMask && deleted==before+3);
        place=true;
        CHECK(!U::SpawnTick(leader) && leader.SpawnMask==3 && reward->made==7);
        auto* head=reward->last;
        CHECK(leader.SquadHead==head->Fetch_ID() && head->SpawnParent==leader.Fetch_ID() && head->SquadNext>=0);
        auto* other=static_cast<Vehicle*>(TargetTracker[head->SquadNext]);
        CHECK(other && other->SpawnParent==leader.Fetch_ID() && other->SquadNext<0);
        head->House=&enemy;
        U::OwnerChanged(*head);
        CHECK(head->SpawnParent<0 && head->SpawnSlot<0 && leader.SquadHead==other->Fetch_ID() &&
            leader.SpawnMask==1 && leader.SpawnDelay==2);
        delete head;
        CHECK(!U::SpawnTick(leader) && leader.SpawnDelay==1 && reward->made==7);
        CHECK(!U::SpawnTick(leader) && leader.SpawnMask==3 && reward->made==8);
        head=reward->last;
        U::OnDestroyed(leader);
        auto* heir=head->SpawnParent<0 ? head : other;
        auto* child=heir==head ? other : head;
        CHECK(leader.SquadHead<0 && heir->SquadPlan>=0 && heir->SpawnParent<0 &&
            heir->SquadHead==child->Fetch_ID() && child->SpawnParent==heir->Fetch_ID() &&
            heir->SpawnMask==(1ull<<child->SpawnSlot) && heir->SpawnDelay==2);
        CHECK(!U::SpawnTick(*heir) && reward->made==8);
        CHECK(!U::SpawnTick(*heir) && heir->SpawnMask==3 && reward->made==9);
        child->Class=box.get();
        CHECK(!U::SpawnTick(*child) && child->SpawnParent<0 && child->SpawnSlot<0 &&
            heir->SquadHead==reward->last->Fetch_ID() && reward->last->SquadNext<0 &&
            heir->SpawnMask==(1ull<<reward->last->SpawnSlot) && heir->SpawnDelay==2);
        heir->House=&enemy;
        U::OwnerChanged(*heir);
        CHECK(heir->SquadHead<0 && !heir->SpawnMask && child->SpawnParent<0 && reward->last->SpawnParent<0);
        delete child;
        delete reward->last;
        delete heir;
        {
            auto busType=std::make_unique<UnitTypeClass>("A_BUS");
            auto bus=std::make_unique<Vehicle>();
            auto captain=std::make_unique<Vehicle>();
            auto follower=std::make_unique<Vehicle>();
            init(*bus,busType.get());
            init(*captain,squad.get());
            init(*follower,reward.get());
            busType->MaxPassengers=2;
            busType->PassengersBySize=true;
            busType->SizeLimit=4;
            squad->Size=2;
            reward->Size=1;
            captain->SquadHead=follower->Fetch_ID();
            follower->SpawnParent=captain->Fetch_ID();
            follower->SpawnSlot=0;
            CHECK(!U::SquadFits(*captain,*bus,false) && !GameExtensions::Counters::HasRoom(*bus,captain.get()));
            busType->MaxPassengers=3;
            CHECK(U::SquadFits(*captain,*bus,false) && GameExtensions::Counters::HasRoom(*bus,captain.get()));
            busType->PassengersBySize=false;
            busType->MaxPassengers=2;
            CHECK(U::SquadFits(*captain,*bus,false));
            auto factory=std::make_unique<BuildingTypeClass>("A_RECYCLE");
            auto grinder=std::make_unique<GuardRoom>();
            grinder->Class=factory.get();
            grinder->Strength=100;
            grinder->House=&player;
            grinder->IsActive=true;
            grinder->IsInLimbo=false;
            U::SquadRecycle(*captain,grinder.get());
            CHECK(!follower->NavCom);
            factory->Grinding=true;
            U::SquadRecycle(*captain,grinder.get());
            CHECK(follower->NavCom==grinder.get() && follower->MissionQueue==MISSION_EATEN);
            follower->NavCom=nullptr;
            follower->MissionQueue=MISSION_NONE;
            captain->IsInLimbo=true;
            captain->Transporter=bus.get();
            bus->AddPassenger(captain.get());
            CHECK(bus->Cargo.How_Many()==2 && follower->Transporter==bus.get() &&
                follower->IsInLimbo && follower->IsInTransport);
            U::SquadEntered(*captain,*bus,false);
            CHECK(bus->Cargo.How_Many()==2 && U::SquadFits(*captain,*bus,false));
            for (auto* p:{follower.get(),captain.get()}) {
                bus->Cargo.Detach(p);
                p->Transporter=nullptr;
                p->IsInTransport=false;
                p->SpawnParent=p->SpawnSlot=p->SquadHead=-1;
            }
        }
        {
            auto kind=std::make_unique<BuildingTypeClass>("A_HOLD");
            auto troop=std::make_unique<InfantryTypeClass>("A_SQUAD");
            auto man=std::make_unique<InfantryTypeClass>("A_RIFLE");
            auto fort=std::make_unique<GuardRoom>();
            auto first=std::make_unique<GuardMember>();
            auto next=std::make_unique<GuardMember>();
            GameExtensions::ConfigureRuleType(cfg,*troop);
            kind->CanBeOccupied=true;
            kind->MaxNumberOccupants=1;
            troop->Occupier=true;
            man->Occupier=true;
            fort->Class=kind.get();
            first->Class=troop.get();
            next->Class=man.get();
            for (TechnoClass* p:{static_cast<TechnoClass*>(fort.get()),static_cast<TechnoClass*>(first.get()),
                static_cast<TechnoClass*>(next.get())}) {
                p->House=&player;
                p->IsActive=true;
                p->IsInLimbo=false;
                p->Strength=100;
                p->ObjectClass::Set_Coord(Coord(tile.CellID));
            }
            first->SquadHead=next->Fetch_ID();
            next->SpawnParent=first->Fetch_ID();
            next->SpawnSlot=0;
            CHECK(!fort->CanBeOccupiedBy(first.get()));
            first->FUN_00522910(fort.get());
            CHECK(!first->IsInLimbo && !next->IsInLimbo && !fort->Occupants.Count());
            kind->MaxNumberOccupants=2;
            man->Occupier=false;
            CHECK(!fort->CanBeOccupiedBy(first.get()));
            man->Occupier=true;
            CHECK(fort->CanBeOccupiedBy(first.get()));
            first->FUN_00522910(fort.get());
            CHECK(first->IsInLimbo && next->IsInLimbo && fort->Occupants.Count()==2 &&
                fort->Occupants[0]==first.get() && fort->Occupants[1]==next.get());
            U::SquadEntered(*first,*fort,true);
            CHECK(fort->Occupants.Count()==2);
            fort->Occupants.Clear();
            first->SquadHead=next->SpawnParent=next->SpawnSlot=-1;
        }
        {
            // The peer supplies only the normal A_BOX gift. Elite actors
            // must retain its countdown, failed-placement retry and limit.
            auto elite=std::make_unique<Vehicle>();
            init(*elite,box.get());
            elite->Veterancy.Set_Elite(true);
            const int made=reward->made;
            place=false;
            CHECK(!U::SpawnTick(*elite) && elite->SpawnSlot==1 && reward->made==made);
            CHECK(!U::SpawnTick(*elite) && !elite->SpawnRounds && reward->made==made+1);
            place=true;
            CHECK(!U::SpawnTick(*elite) && elite->SpawnRounds==1 && reward->made==made+2);
            auto* prize=reward->last;
            CHECK(prize && prize->Strength==37 && prize->Veterancy.Is_Elite() && !prize->IsInLimbo);
            CHECK(!U::SpawnTick(*elite) && reward->made==made+2);
            delete prize;
        }
        {
            auto selected=std::make_unique<UnitTypeClass>("A_GIFT_PICK");
            auto unresolved=std::make_unique<UnitTypeClass>("A_GIFT_FAIL");
            GameExtensions::ConfigureRuleType(cfg,*selected);
            GameExtensions::ConfigureRuleType(cfg,*unresolved);
            auto elite=std::make_unique<Vehicle>();
            init(*elite,selected.get());
            elite->Veterancy.Set_Elite(true);
            const int made=reward->made;
            CHECK(!U::SpawnTick(*elite) && elite->SpawnRounds==1 && reward->made==made+1);
            auto* prize=reward->last;
            CHECK(prize && prize->Strength==73 && prize->Veterancy.Is_Elite());
            CHECK(!U::SpawnTick(*elite) && reward->made==made+1);
            delete prize;
            auto failed=std::make_unique<Vehicle>();
            init(*failed,unresolved.get());
            failed->Veterancy.Set_Elite(true);
            // A present but unresolved elite gift must not borrow the normal
            // entry, even over enough calls to exhaust its normal countdown.
            CHECK(!U::SpawnTick(*failed) && !U::SpawnTick(*failed) && !U::SpawnTick(*failed) &&
                !failed->SpawnRounds && failed->SpawnSlot==-1 && reward->made==made+1);
        }
    }
    TacticalMap=previous;
    Map.LocalRect=bounds;
    Ground[LAND_CLEAR].Cost[SPEED_TRACK]=cost;
    tile.Flag.Composite=flag;
    tile.Land=land;
    place=prior;
    U::ResetTypes();
}
// Standalone on the real x64 unit policy. All authored values are supplied
// through an in-memory view so this test never opens a game installation.
static __declspec(noinline) void UnifiedSeaChecks(YR_SidebarConfigV2& base,UnitTypeClass& sub,
    Vehicle& boat,CellClass& tile,HouseTypeClass& country) {
    namespace Sea=GameExtensions::Sea;
    const int initial=checks;
    Sea::Configure(base);
    CHECK(!Sea::unified);
    YR_SidebarConfigV2 cfg{"dive",&base,[](void* ctx,uint32_t layer,const char* name,
        const char* key,char* out,uint32_t length)->int32_t {
        auto& original=*static_cast<YR_SidebarConfigV2*>(ctx);
        const char* v=nullptr;
        if (layer==YR_INI_RULES) {
            if (!strcmp(name,"CombatDamage") && !strcmp(key,"EnhancedUnderwater.Unified")) v="yes";
            if (!strcmp(name,"A_SONAR")) {
                if (!strcmp(key,"AntiSubmarine")) v="yes";
                if (!strcmp(key,"AntiSubmarine.Sight")) v="2";
            }
            if (!strcmp(name,"A_DECK")) {
                if (!strcmp(key,"ExposeToFire")) v="yes";
                if (!strcmp(key,"CanTarget.Underwater")) v="no";
                if (!strcmp(key,"Submarine.SurfaceTime")) v="4";
            }
            if (!strcmp(name,"A_TORP") && !strcmp(key,"CanTarget.Underwater")) v="yes";
            if (!strcmp(name,"A_CHARGE") && !strcmp(key,"CanDamage.Underwater")) v="yes";
            if (!strcmp(name,"A_PULSE") && !strcmp(key,"Submarine.SurfaceOnHit")) v="yes";
            if (!strcmp(name,"A_PULSE") && !strcmp(key,"Submarine.SurfaceTime")) v="3";
        }
        if (!v) return original.read(original.context,layer,name,key,out,length);
        if (strlen(v)>=length) return 0;
        strcpy_s(out,length,v);
        return int(strlen(v));
    }};
    Sea::Configure(cfg);
    CHECK(Sea::Unified(boat));
    struct Sample {
        UnitTypeClass sonar{"A_SONAR"};
        WeaponTypeClass deck{"A_DECK"},torp{"A_TORP"};
        BulletTypeClass round{"A_SEA_ROUND"};
        WarheadTypeClass he{"A_REGULAR"},charge{"A_CHARGE"},pulse{"A_PULSE"};
        Vehicle scout;
    };
    auto sample=std::make_unique<Sample>();
    auto& [sonar,deck,torp,round,he,charge,pulse,scout]=*sample;
    deck.Bullet=torp.Bullet=&round;
    round.IsAntiGround=true;
    deck.WarheadPtr=&he;
    torp.WarheadPtr=&charge;
    deck.Attack=torp.Attack=7;
    deck.Range=torp.Range=6*CELL_LEPTON_W;
    deck.AmmoCost=torp.AmmoCost=1;
    deck.OmniFire=torp.OmniFire=true;
    he.Modifier[sub.Armor]=charge.Modifier[sub.Armor]=pulse.Modifier[sub.Armor]=1.;
    deck.Burst=torp.Burst=1;
    auto enemy=std::make_unique<HouseClass>(&country);
    Sea::Bind(sonar,cfg,-1);
    Sea::Weapon(cfg,deck.Name(),Weapons.ID(&deck));
    Sea::Weapon(cfg,torp.Name(),Weapons.ID(&torp));
    Sea::Warhead(cfg,he);
    Sea::Warhead(cfg,charge);
    Sea::Warhead(cfg,pulse);
    CHECK(Sea::NeedsSurface(&deck) && !Sea::NeedsSurface(&torp));
    CHECK(!Sea::Impact(&he).damage && !Sea::Impact(&he).rise);
    CHECK(Sea::Impact(&charge).damage && !Sea::Impact(&charge).rise);
    CHECK(!Sea::Impact(&pulse).damage && Sea::Impact(&pulse).rise);
    CHECK(Sea::Allows(&torp,0) && !Sea::Allows(&deck,1) && !Sea::Allows(&torp,6));
    sonar.NavalTargeting=0;
    sonar.Weapons[0].Weapon=&deck;
    sonar.Weapons[1].Weapon=&torp;
    scout.Class=&sonar;
    scout.House=enemy.get();
    scout.Locomotion=new ShipLocomotionClass;
    CHECK(SUCCEEDED(scout.Locomotion->Link_To_Object(&scout)));
    scout.IsActive=true;
    scout.IsInLimbo=false;
    sonar.MaxStrength=scout.Strength=scout.EstimatedHealth=100;
    scout.Ammo=3;
    scout.CurrentMission=MISSION_GUARD;
    scout.PositionCoord=Coord(Cell(2,1));
    tile.Land=LAND_WATER;
    boat.NavCom=nullptr;
    boat.CurrentMission=MISSION_GUARD;
    boat.MissionQueue=MISSION_NONE;
    boat.SurfaceDelay=0;
    boat.Update_Dive();
    CHECK(boat.DiveDepth==7 && Sea::Submerged(boat));
    boat.CloakDelay=80;
    CHECK(!Sea::Visible(boat,enemy.get()) && Sea::Visible(boat,boat.House));
    CHECK(boat.Visual_Character(true,enemy.get())==VISUAL_HIDDEN);
    CHECK(boat.Visual_Character(false,enemy.get())==VISUAL_HIDDEN);
    CHECK(!boat.Can_Cloak(true) && !boat.Can_Cloak(false));
    CHECK(!Sea::CanAim(scout,boat,&torp));
    CHECK(scout.SelectNavalTargeting(&boat)==-1);
    CHECK(scout.TechnoClass::Can_Fire(&boat,1,true)==FIRE_ILLEGAL);
    Sea::Update(scout);
    CHECK(Sea::Visible(boat,enemy.get()) && boat.Visual_Character(true,enemy.get())==VISUAL_SHADOWY);
    CHECK(!Sea::CanAim(scout,boat,&deck) && Sea::CanAim(scout,boat,&torp));
    CHECK(scout.SelectNavalTargeting(&boat)==1 && !boat.SurfaceDelay && boat.DiveDepth==7);
    CHECK(scout.TechnoClass::Can_Fire(&boat,0,true)==FIRE_ILLEGAL);
    CHECK(!scout.TechnoClass::Fire_At(&boat,0) && scout.Ammo==3);
    CHECK(scout.TechnoClass::Can_Fire(&boat,1,true)==FIRE_OK);
    CHECK(Sea::CanTrack(enemy.get(),boat,&torp,&scout));
    CHECK(!Sea::CanTrack(enemy.get(),boat,&deck,&scout));
    WeaponTypeClass native("A_NATIVE");
    native.Bullet=&round;
    native.WarheadPtr=&he;
    sonar.NavalTargeting=1;
    sonar.Weapons[0].Weapon=&native;
    CHECK(!Sea::CanAim(scout,boat,&native) && !Sea::CanTrack(enemy.get(),boat,&native,&scout));
    sonar.Weapons[1].Weapon=&native;
    CHECK(Sea::CanAim(scout,boat,&native) && Sea::CanTrack(enemy.get(),boat,&native,&scout));
    CHECK(scout.SelectNavalTargeting(&boat)==1);
    sonar.NavalTargeting=6;
    CHECK(!Sea::CanAim(scout,boat,&torp) && !Sea::CanTrack(enemy.get(),boat,&torp,&scout));
    sonar.Weapons[0].Weapon=&deck;
    sonar.Weapons[1].Weapon=&torp;
    sonar.NavalTargeting=0;
    Sea::Remove(scout);
    CHECK(!Sea::CanTrack(enemy.get(),boat,&torp,&scout) && !boat.SurfaceDelay && boat.DiveDepth==7);
    {
        auto lost=std::make_unique<BulletClass>();
        lost->Construct(&round,&boat,&scout,7,&charge,40,false);
        lost->Set_Weapon_Type(&torp);
        lost->TargetCoords=Coord(Cell(2,1));
        lost->LoseTarget();
        CHECK(lost->TarCom==&Map[Cell(2,1)] && lost->TarCom!=&tile);
    }
    boat.Update_Dive();
    CHECK(boat.DiveDepth==10);
    sub.MaxStrength=100;
    boat.Strength=boat.EstimatedHealth=100;
    he.Modifier[sub.Armor]=charge.Modifier[sub.Armor]=pulse.Modifier[sub.Armor]=1.;
    he.PreventScatter=charge.PreventScatter=pulse.PreventScatter=true;
    auto hit=[&](WarheadTypeClass& wh,int amount) {
        return boat.Take_Damage(amount,0,&wh,nullptr,false,true,enemy.get());
    };
    CHECK(hit(he,7)==RESULT_NONE && boat.Strength==100 && !boat.SurfaceDelay);
    // Blind anti-submarine damage needs no target lock. Fire on the surface
    // must not transfer to a submerged recipient, even if damage is nonzero.
    CHECK(hit(charge,7)!=RESULT_NONE && boat.Strength<100 && !boat.SurfaceDelay);
    boat.Strength=boat.EstimatedHealth=100;
    auto splash=[&](WarheadTypeClass& wh,int strength) {
        const bool original=boat.IsDown;
        boat.IsDown=true;
        tile.OccupierPtr=&boat;
        wh.SpreadFactor=0.5f;
        wh.PercentAtMax=1;
        wh.MaxAffect=-1;
        Explosion_Damage(tile.Center_Coord(),strength,nullptr,&wh,false,enemy.get());
        tile.OccupierPtr=nullptr;
        boat.IsDown=original;
    };
    splash(he,7);
    CHECK(boat.Strength==100 && !boat.SurfaceDelay);
    splash(charge,7);
    CHECK(boat.Strength<100 && !boat.SurfaceDelay);
    boat.Strength=boat.EstimatedHealth=100;
    pulse.AffectsEnemies=false;
    CHECK(hit(pulse,0)==RESULT_NONE && !boat.SurfaceDelay);
    pulse.AffectsEnemies=true;
    pulse.Modifier[sub.Armor]=0.;
    CHECK(hit(pulse,10)==RESULT_NONE && !boat.SurfaceDelay);
    pulse.Modifier[sub.Armor]=1.;
    boat.IronCurtainTimer=100;
    CHECK(hit(pulse,0)==RESULT_NONE && !boat.SurfaceDelay);
    boat.IronCurtainTimer=0;
    splash(pulse,0);
    CHECK(boat.SurfaceDelay==3 && boat.Strength==100);
    CHECK(hit(pulse,0)==RESULT_NONE && boat.Strength==100 && boat.SurfaceDelay==3);
    tile.IsUnderBridge=true;
    boat.Update_Dive();
    CHECK(boat.DiveDepth==10 && boat.SurfaceDelay==3 && Sea::Submerged(boat));
    tile.IsUnderBridge=false;
    boat.Update_Dive();
    CHECK(boat.DiveDepth==3 && boat.SurfaceDelay==3 && Sea::Submerged(boat));
    CHECK(hit(he,7)==RESULT_NONE && boat.Strength==100);
    boat.Update_Dive();
    CHECK(!boat.DiveDepth && boat.SurfaceDelay==3 && !Sea::Submerged(boat));
    CHECK(boat.Visual_Character(true,enemy.get())==VISUAL_NORMAL);
    CHECK(Sea::CanAim(scout,boat,&deck) && scout.SelectNavalTargeting(&boat)==0);
    CHECK(scout.TechnoClass::Can_Fire(&boat,0,true)==FIRE_OK);
    sonar.NavalTargeting=2;
    CHECK(scout.SelectNavalTargeting(&boat)==-1 && !Sea::CanAim(scout,boat,&torp));
    sonar.NavalTargeting=6;
    CHECK(scout.SelectNavalTargeting(&boat)==-1 && !Sea::CanAim(scout,boat,&deck));
    sonar.NavalTargeting=0;
    CHECK(hit(he,7)!=RESULT_NONE && boat.Strength<100 && boat.SurfaceDelay==3);
    boat.Strength=boat.EstimatedHealth=100;
    Sea::Fired(boat,&deck);
    CHECK(boat.SurfaceDelay==4);
    Sea::Hold(boat,2);
    CHECK(boat.SurfaceDelay==4);
    boat.Update_Dive();
    CHECK(boat.SurfaceDelay==3 && !boat.DiveDepth);
    boat.SurfaceDelay=0;
    boat.Update_Dive();
    CHECK(boat.DiveDepth==7 && Sea::Submerged(boat) && !Sea::CanAim(scout,boat,&deck));
    CHECK(hit(he,7)==RESULT_NONE && boat.Strength==100 && !boat.SurfaceDelay);
    boat.CloakDelay=0;
    sub.Weapons[0].Weapon=&deck;
    sub.NavalTargeting=0;
    boat.CurrentMission=MISSION_ATTACK;
    boat.TarCom=&scout;
    boat.Ammo=3;
    CHECK(boat.TechnoClass::Can_Fire(&scout,0,true)==FIRE_REARM);
    CHECK(!boat.TechnoClass::Fire_At(&scout,0) && boat.Ammo==3 && !boat.SurfaceDelay);
    boat.DiveDepth=10;
    boat.Update_Dive();
    CHECK(boat.DiveDepth==3 && !boat.SurfaceDelay);
    boat.TarCom=nullptr;
    boat.Update_Dive();
    CHECK(boat.DiveDepth==10 && !boat.SurfaceDelay && boat.Ammo==3);
    boat.TarCom=&scout;
    boat.Ammo=0;
    boat.Update_Dive();
    CHECK(boat.DiveDepth==10 && !boat.SurfaceDelay);
    boat.Ammo=3;
    boat.Arm=12;
    boat.Update_Dive();
    CHECK(boat.DiveDepth==10 && !boat.SurfaceDelay && boat.Ammo==3);
    boat.Arm=0;
    boat.Update_Dive();
    boat.Update_Dive();
    CHECK(!boat.DiveDepth && !boat.SurfaceDelay && boat.Ammo==3);
    CHECK(boat.TechnoClass::Can_Fire(&scout,0,true)==FIRE_OK);
    boat.Arm=12;
    boat.Update_Dive();
    CHECK(!boat.DiveDepth && !boat.SurfaceDelay && boat.Ammo==3);
    boat.Arm=0;
    boat.TarCom=nullptr;
    boat.CurrentMission=MISSION_GUARD;
    sub.Weapons[0].Weapon=nullptr;

    // Use real map-layer enumeration for extra guns. A deployed shot has
    // its own slot and must work without SurfaceBeforeDeploy on the hull.
    auto data=std::make_unique<CCINIClass>();
    GameExtensions::ConfigView view(data.get(),"pod");
    auto pod=std::make_unique<UnitTypeClass>("A_POD");
    pod->Underwater=true;
    pod->NavalTargeting=0;
    pod->Locomotor=CLSID_ShipLocomotion;
    pod->MaxStrength=100;
    data->Put_String("A_POD","Underwater","yes");
    data->Put_String("A_POD","Submarine.SubmergeDepth","10");
    data->Put_String("A_POD","Submarine.SubmergeSpeed","7");
    data->Put_String("A_POD","ExtraFire.Primary","A_DECK");
    GameExtensions::ConfigureRuleType(view,*pod);
    const auto* profile=GameExtensions::Units::Traits("A_POD");
    CHECK(profile && profile->dive_depth==10 && !(profile->flags&YR_DIVE_DEPLOY));
    pod->Weapons[0].Weapon=&torp;
    pod->Weapons[1].Weapon=&deck;
    pod->DeployFire=true;
    pod->DeployFireWeapon=1;
    boat.Class=pod.get();
    boat.CurrentMission=MISSION_UNLOAD;
    boat.DiveDepth=10;
    boat.Update_Dive();
    CHECK(boat.DiveDepth==3 && !boat.SurfaceDelay && boat.Ammo==3);
    boat.Update_Dive();
    CHECK(!boat.DiveDepth && !boat.SurfaceDelay && boat.Ammo==3);
    boat.DiveDepth=10;
    pod->DeployFireWeapon=0;
    boat.Update_Dive();
    CHECK(boat.DiveDepth==10 && !boat.SurfaceDelay);
    pod->DeployFire=false;
    boat.CurrentMission=MISSION_ATTACK;
    boat.TarCom=&scout;
    // An unregistered extra cannot block a real underwater launch.
    CHECK(!Sea::AwaitSurface(boat,&scout,0,&torp));
    N::Engine::Transition playing(N::Phase::Initializing);
    CHECK(playing.Begin(GAME_NORMAL));
    playing.Commit();
    GameExtensions::BindExtraWeapon(deck.Name(),Weapons.ID(&deck));
    CHECK(Sea::AwaitSurface(boat,&scout,0,&torp));
    // Visibility and eligibility are also checked when the primary can
    // shoot but the extra gun has a different surface-only restriction.
    scout.Strength=0;
    CHECK(!Sea::AwaitSurface(boat,&scout,0,&torp));
    scout.Strength=100;
    CHECK(boat.TechnoClass::Can_Fire(&scout,0,true)==FIRE_REARM);
    boat.Update_Dive();
    CHECK(boat.DiveDepth==3 && !boat.SurfaceDelay && boat.Ammo==3);
    boat.TarCom=nullptr;
    boat.CurrentMission=MISSION_GUARD;
    boat.Update_Dive();
    CHECK(boat.DiveDepth==10 && !boat.SurfaceDelay);
    GameExtensions::ResetObservationWeapons();
    // Legacy zero-depth types use the same combat rules, but never write Z.
    auto logical=std::make_unique<UnitTypeClass>("A_INSTANT");
    data->Put_String("A_INSTANT","Underwater","yes");
    data->Put_String("A_INSTANT","Submarine.SubmergeDepth","0");
    logical->Underwater=true;
    logical->MaxStrength=100;
    GameExtensions::ConfigureRuleType(view,*logical);
    boat.Class=logical.get();
    boat.DiveDepth=0;
    boat.PositionCoord=Coord(tile.CellID);
    const auto origin=boat.PositionCoord;
    CHECK(Sea::Unified(boat) && Sea::Submerged(boat));
    CHECK(boat.Visual_Character(true,enemy.get())==VISUAL_HIDDEN);
    CHECK(hit(he,7)==RESULT_NONE && boat.Strength==100);
    CHECK(hit(pulse,7)==RESULT_NONE && boat.Strength==100 && boat.SurfaceDelay==3);
    CHECK(!Sea::Submerged(boat) && boat.Visual_Character(true,enemy.get())==VISUAL_NORMAL);
    boat.Update_Dive();
    boat.Update_Dive();
    CHECK(boat.SurfaceDelay==1 && !Sea::Submerged(boat));
    boat.Update_Dive();
    CHECK(!boat.SurfaceDelay && Sea::Submerged(boat) && origin==boat.PositionCoord);
    // The normal finalization pass must actually deliver weapon and warhead
    // plans. Do not let successful direct bindings mask a missing dispatch.
    data->Put_String("CombatDamage","EnhancedUnderwater","yes");
    data->Put_String("CombatDamage","EnhancedUnderwater.Unified","yes");
    data->Put_String("A_NATIVE","ExposeToFire","yes");
    data->Put_String("A_NATIVE","Submarine.SurfaceTime","8");
    data->Put_String("A_REGULAR","CanDamage.Underwater","yes");
    data->Put_String("A_REGULAR","Submarine.SurfaceOnHit","yes");
    data->Put_String("A_REGULAR","Submarine.SurfaceTime","5");
    GameExtensions::FinalizeRules(view);
    CHECK(Sea::unified && !Sea::NeedsSurface(&deck) && Sea::NeedsSurface(&native));
    CHECK(Sea::Impact(&he).damage && Sea::Impact(&he).rise && Sea::Impact(&he).frames==5);
    CHECK(!Sea::Impact(&charge).damage && !Sea::Impact(&pulse).rise);
    CHECK(hit(he,7)!=RESULT_NONE && boat.Strength<100 && boat.SurfaceDelay==5);
    Sea::Fired(boat,&native);
    CHECK(boat.SurfaceDelay==8);
    N::Engine::Retire();
    boat.Class=&sub;
    boat.DiveDepth=0;
    pod->Weapons[0].Weapon=pod->Weapons[1].Weapon=nullptr;
    sonar.Weapons[0].Weapon=sonar.Weapons[1].Weapon=nullptr;
    scout.Locomotion=nullptr;
    Sea::Configure(base);
    CHECK(!Sea::unified);
    std::printf("PASS unified submarine rules (%d checks)\n",checks-initial);
}

// Keep the large host fixture off the extension loading and I/O call stack.
static __declspec(noinline) int HostChecks(wchar_t** argv,RulesClass& rules,ScenarioClass& scenario,
    HouseTypeClass& country,HouseClass& player);
int wmain(int argc,wchar_t** argv) {
    std::setvbuf(stdout,nullptr,_IONBF,0);
    CHECK(argc==2 || argc==4);
    {
        YR::ECS::TypeComponents<int> table;
        CHECK(!table.Find(-1) && !table.Find(0));
        table.Ensure(63)=1;
        table.Ensure(64)=2;
        table.Ensure(65535)=3;
        table.Ensure(65536)=4;
        table.Ensure(INT_MAX-4)=5;
        CHECK(*table.Find(63)==1 && *table.Find(64)==2 && *table.Find(65535)==3 &&
            *table.Find(65536)==4 && *table.Find(INT_MAX-4)==5 && !table.Find(128));
        table.Erase(64);
        table.Erase(INT_MAX-4);
        CHECK(!*table.Find(64) && !table.Find(INT_MAX-4) && *table.Find(63)==1);
        table.Clear();
        CHECK(!table.Find(63) && !table.Find(65536));
    }
    {
        YR::Orders::SpreadIndex group(513);
        for (int i=0;i<513;++i) group.Register(i&1,i/2,i+11);
        group.Register(0,0,999);
        CHECK(group.First(0,0)==11 && group.First(1,0)==12 && group.First(0,256)==523);
        CHECK(group.First(1,256)==-1 && group.First(1,-1)==-1);
        bool correct=true;
        for (int i=0;i<513;++i) correct &= group.Leader(short(i%256),-1,i)==i%256;
        CHECK(correct && group.Leader(-1,0,513)==513 && group.Leader(0,-1,514)==0);
        YR::Orders::SpreadIndex nested(2);
        nested.Register(0,0,3);
        CHECK(nested.First(0,0)==3 && nested.Leader(0,-1,1)==1 && group.First(0,0)==11);
    }
    {
        using namespace YR::Sight;
        CHECK(Effective(0,8,512)==0 && Effective(-1,8,512)==0 && Effective(9,-8,512)==9);
        CHECK(Effective(7,6,512)==13 && Effective(9,INT_MAX,512)==512);
        // Compare every generated position to an independent distance predicate,
        // including observer disks whose native writes must stay on the rim.
        for (int r : {11,12,17,32,MAP_CELL_W}) {
            int full=0,rim=0;
            bool valid=true;
            for (int y=-r;y<=r;++y) for (int x=-r;x<=r;++x) {
                const int dx=abs(x),dy=abs(y);
                const int d=dx+dy-((dx<dy ? dx : dy)+1)/2;
                full+=d<=r;
                rim+=d<=r && d>r-3;
            }
            for (bool capture : {false,true}) {
                const Cell sentinel(0,0);
                Cells cells(r,r-3,capture,nullptr,nullptr,&sentinel);
                int n=0,local=0,last=-1;
                while (cells.Next()) {
                    const auto pt=cells.offset;
                    const int dx=abs(pt.X),dy=abs(pt.Y);
                    const int d=dx+dy-((dx<dy ? dx : dy)+1)/2;
                    const int index=(pt.Y+r)*(2*r+1)+pt.X+r;
                    valid &= d<=r && index>last && cells.local==(d>r-3);
                    valid &= pt.X*cells.blocker.X+pt.Y*cells.blocker.Y<=0;
                    last=index;
                    local+=cells.local;
                    ++n;
                }
                CHECK(valid && local==rim && n==(capture ? full : rim));
            }
        }
    }
    {
        CCINIClass cfg;
        cfg.Put_String("child","$Inherits"," first,missing, second");
        cfg.Put_String("first","$Inherits","child,base");
        cfg.Put_String("base","speed","19");
        cfg.Put_String("second","speed","32");
        cfg.Put_String("second","late","yes");
        CHECK(cfg.Get_Int("child","speed",0)==19 && cfg.Get_Bool("child","late",false));
        CHECK(cfg.Get_Int("child","absent",70)==70 && cfg.Entry_Count("child")==1);
        cfg.Put_String("child","speed","45");
        CHECK(cfg.Get_Int("child","speed",0)==45 && cfg.Get_Int("base","speed",0)==19);
        cfg.Clear("child","speed");
        CHECK(cfg.Get_Int("child","speed",0)==19 && cfg.Get_Int("base","speed",0)==19);
        cfg.Put_String("base","speed","22");
        CHECK(cfg.Get_Int("child","speed",0)==22);
        char reused[16]="child";
        CHECK(cfg.Get_Int(reused,"speed",0)==22);
        std::strcpy(reused,"second");
        CHECK(cfg.Get_Int(reused,"speed",0)==32);
        cfg.Clear("first");
        CHECK(cfg.Get_Int("child","speed",0)==32);
    }
    // Keep the native stack available for extension callbacks and profile I/O.
    auto ruleStorage=std::make_unique<RulesClass>();
    auto& rules=*ruleStorage;
    Rule=&rules;
    auto sceneStorage=std::make_unique<ScenarioClass>();
    auto& scenario=*sceneStorage;
    Scen=&scenario;
    Session.Type=GAME_NORMAL;
    Scen->RandomNumber=Random2Class(123);
    {
        IsometricTileTypeClass tile(ISOTILE_CLEAR,0,0,"A_TILE");
        auto* alternate=new IsometricTileTypeClass(ISOTILE_CLEAR,0,0,"A_VARIANT",true);
        tile.NextTileTypeInSet=alternate;
        strcpy_s(tile.TileAnimName,"A_TILE_FX");
        strcpy_s(alternate->TileAnimName,"a_tile_fx");
        tile.UseCount=alternate->UseCount=7;
        {
            AnimTypeClass original("A_TILE_FX");
            tile.Anim=alternate->Anim=AnimType(original.Fetch_Heap_ID());
            IsometricTileTypeClass::Clear_Use_Counts();
            CHECK(!tile.UseCount && !alternate->UseCount && int(tile.Anim)==original.Fetch_Heap_ID());
        }
        AnimTypeClass replacement("A_OTHER_FX");
        const int count=AnimTypes.Count();
        ArtINI.Put_Int("A_TILE_FX","Rate",0);
        ArtINI.Put_Int("A_TILE_FX","DetailLevel",2);
        IsometricTileTypeClass::Clear_Use_Counts();
        CHECK(int(tile.Anim)==count && tile.Anim==alternate->Anim && AnimTypes.Count()==count+1);
        auto* restored=AnimTypes[count];
        CHECK(restored && restored!=&replacement && restored->DetailLevel==2 && restored->Rate==0);
        ArtINI.Put_Int("A_TILE_FX","DetailLevel",1);
        IsometricTileTypeClass::Clear_Use_Counts();
        CHECK(AnimTypes.Count()==count+1 && AnimTypes[count]==restored && restored->DetailLevel==2);
        delete restored;
        strcpy_s(alternate->TileAnimName,"<none>");
        IsometricTileTypeClass::Clear_Use_Counts();
        CHECK(alternate->Anim==ANIM_NONE && alternate->TileAnimName[0] && int(tile.Anim)==count &&
            AnimTypes.Count()==count+1 && AnimTypes[count]->DetailLevel==1);
        delete AnimTypes[count];
        ArtINI.Clear("A_TILE_FX");
    }
    HouseTypeClass country("TESTHOUSE");
    HouseClass player(&country);
    PlayerPtr=&player;
    auto& module=GameExtensions::GameModule();
    const bool phobosFirst=argc==4 && !wcscmp(argv[1],L"--sea-pk");
    const bool kaleidoFirst=argc==4 && !wcscmp(argv[1],L"--sea-kp");
    if (argc==4) {
        CHECK(!module.Load(argv[2]));
        CHECK(module.FindService("Phobos.SelectedDisplay",1,1) && !module.FindService("Kaleidoscope.HUD",1,1));
        module.Stop();
        CHECK(!GetModuleHandleW(argv[2]));
        if (phobosFirst || kaleidoFirst) {
            CHECK(!_wputenv_s(L"YR_X64_AUTOLOAD",L"0"));
            CHECK(!_wputenv_s(L"YR_X64_EXTENSION",argv[phobosFirst ? 2 : 3]));
            CHECK(!_wputenv_s(L"YR_X64_EXTENSIONS",argv[phobosFirst ? 3 : 2]));
            module.Load_Configured();
            CHECK(module.FindService("Kaleidoscope.HUD",1,1) && module.FindService("Phobos.SelectedDisplay",1,1));
        } else {
            CHECK(!module.Load(argv[3]));
            CHECK(module.FindService("Kaleidoscope.HUD",1,1) && !module.FindService("Phobos.SelectedDisplay",1,1));
        }
        // Older independent modules need not publish the optional flyout.
        if (const auto* icons=static_cast<const YR_CollectionsV1*>(
            module.FindService(YR_COLLECTION_SERVICE,1,sizeof(YR_CollectionsV1)))) {
            YR_SidebarConfigV2 settings{"",nullptr,[](void*,uint32_t layer,const char* section,
                const char* key,char* text,uint32_t size)->int32_t {
                if (layer!=YR_INI_RULES || strcmp(section,"UnitCollections")) return 0;
                const char* value=!strcmp(key,"Group1") ? "AMFV, AMFVE1, AMFVEM, AMFVGGI" :
                    !strcmp(key,"Group2") ? "OTHER,amfve1" : "";
                return snprintf(text,size,"%s",value);
            },nullptr};
            CHECK(icons->configure(&settings));
            const auto main=icons->member("amfv");
            CHECK(main && !(main%YR_COLLECTION_MAX) && icons->member("AMFVEM")==main+2 &&
                icons->member("AMFVGGI")==main+3 && !icons->member("OTHER"));
            YR_CollectionTimerV1 timer{100};
            YR_CollectionViewV1 view{};
            auto step=[&](unsigned now,int hover,int y=80) {
                return icons->layout(&timer,now,hover,550,y,60,48,640,400,1,3,&view);
            };
            CHECK(!step(249,1) && step(250,1) && view.columns==3 && view.price &&
                view.x>=0 && view.x+view.w<=640 && view.y==128);
            CHECK(step(270,1,344) && view.y+view.h==344);
            CHECK(step(300,0) && step(499,0) && !step(500,0));
            CHECK(!icons->configure(nullptr) && !icons->member("AMFV"));
            std::puts("PASS unit collections: membership, overlap, hover, bounds, linger and reset");
        }
        const auto* crew=static_cast<const YR_CountryCrewV1*>(
            module.FindService(YR_COUNTRY_CREW_SERVICE,1,sizeof(YR_CountryCrewV1)));
        CHECK(crew && crew->struct_size>=sizeof(*crew) && crew->resolve && crew->configure);
        struct Entry { const char* value; int reads; } entry{"E1",0};
        YR_SidebarConfigV2 cfg{"crew",&entry,[](void* ctx,uint32_t source,const char*,const char* key,
                                                char* text,uint32_t n)->int32_t {
            if (source!=YR_INI_RULES || std::strcmp(key,"Crew") || n<3) return 0;
            auto& e=*static_cast<Entry*>(ctx);
            ++e.reads;
            std::memcpy(text,e.value,3);
            return 2;
        }};
        auto resolve=[&]() {
            return crew->resolve(crew->state,&cfg,"TESTHOUSE",[](const char* name)->int32_t {
                return !std::strcmp(name,"E1") ? 0 : !std::strcmp(name,"E2") ? 7 : -1;
            });
        };
        crew->configure(crew->state,&cfg);
        CHECK(resolve()==0 && resolve()==0 && entry.reads==1);
        entry.value="E2";
        crew->configure(crew->state,&cfg);
        CHECK(resolve()==7 && entry.reads==2);
        entry.value="XX";
        crew->configure(crew->state,&cfg);
        CHECK(resolve()==-1 && resolve()==-1 && entry.reads==3);
        crew->configure(crew->state,nullptr);
        CHECK(resolve()==-1 && entry.reads==3);
        {
            UnitTypeClass sub("A_DIVER");
            sub.Underwater=true;
            YR_SidebarConfigV2 water{"dive",nullptr,[](void*,uint32_t source,const char* section,
                                      const char* key,char* out,uint32_t n)->int32_t {
                if (!section || !key || n<4) return 0;
                const char* value=nullptr;
                if (source==YR_INI_RULES && !std::strcmp(section,"CombatDamage") &&
                    !std::strcmp(key,"EnhancedUnderwater")) value="yes";
                if (!std::strcmp(section,"A_DIVER")) {
                    if (source==YR_INI_RULES) {
                        if (!std::strcmp(key,"Underwater") || !std::strcmp(key,"Submarine.SurfaceBeforeDeploy")) value="yes";
                        if (!std::strcmp(key,"Submarine.SubmergeDepth")) value="10";
                        if (!std::strcmp(key,"Submarine.SubmergeSpeed")) value="3";
                        if (!std::strcmp(key,"Submarine.SurfaceTime")) value="2";
                    } else if (source==YR_INI_MAP && !std::strcmp(key,"Submarine.SubmergeSpeed")) value="7";
                }
                if (!value) return 0;
                std::memcpy(out,value,std::strlen(value)+1);
                return int(std::strlen(value));
            }};
            CHECK(GameExtensions::BeginRules(water) && GameExtensions::RulesActive());
            ProfileChecks(player);
            GameExtensions::ConfigureRuleType(water,sub);
            const auto* dive=GameExtensions::Units::Traits(sub.IniName);
            CHECK(dive && dive->dive_depth==10 && dive->dive_speed==7 && dive->surface_delay==2);
            CellClass tile;
            tile.Land=LAND_WATER;
            tile.CellID=Cell(1,1);
            const int slot=1+MAP_CELL_W, size=Map.Array.Length();
            if (size<=slot+1) {
                Map.Array.Resize(slot+2);
                for (int i=size;i<=slot+1;++i) Map.Array[i]=nullptr;
            }
            auto* old=Map.Array[slot];
            auto* priorStart=Map.Array[slot+1];
            CellClass start;
            start.Land=LAND_WATER;
            start.CellID=Cell(2,1);
            home=Map.Array[slot]=&tile;
            Map.Array[slot+1]=&start;
            CHECK(&Map[Cell(1+MAP_CELL_W,0)]==&InvalidCell &&
                &Map[Cell(1-MAP_CELL_W,2)]==&InvalidCell &&
                &Map[Coord((1+MAP_CELL_W)*CELL_LEPTON_W,0,0)]==&InvalidCell);
            CHECK(&Map[Cell(17,16)]==&InvalidCell && &Map[tile.CellID]==&tile);
            Vehicle boat;
            boat.Class=&sub;
            boat.House=&player;
            boat.IsActive=true;
            boat.IsInLimbo=false;
            boat.Strength=10;
            boat.PositionCoord=Coord(tile.CellID);
            // Depth is owned by a linked ship locomotor, including during
            // the first descent and after the route has been released.
            sub.Locomotor=CLSID_ShipLocomotion;
            auto* second=new ShipLocomotionClass;
            boat.Locomotion=second;
            CHECK(SUCCEEDED(second->Link_To_Object(&boat)));
            const int z=Map.Get_Height_GL(boat.PositionCoord);
            boat.Update_Dive();
            CHECK(boat.DiveDepth==7 && boat.DiveDirection==1 && boat.PositionCoord.Z==z-7);
            boat.Update_Dive();
            CHECK(boat.DiveDepth==10 && boat.PositionCoord.Z==z-10);
            boat.MissionQueue=MISSION_UNLOAD;
            tile.IsUnderBridge=true;
            boat.Update_Dive();
            CHECK(boat.DiveDepth==10 && boat.Do_MISSION_UNLOAD()==1);
            tile.IsUnderBridge=false;
            namespace Sea=GameExtensions::Sea;
            CHECK(Sea::Diver(boat) && Sea::MotionHeight(boat)==-10);
            tile.Flag.Occupy.Vehicle=true;
            boat.Update_Dive();
            CHECK(boat.DiveDepth==10);
            boat.UnitClass::Clear_Occupy_Bit(boat.PositionCoord);
            CHECK(tile.Flag.Occupy.Vehicle);
            tile.Flag.Occupy.Vehicle=false;
            Vehicle visitor;
            visitor.Class=&sub;
            visitor.House=&player;
            visitor.IsActive=true;
            visitor.IsInLimbo=false;
            visitor.Strength=20;
            tile.OccupierPtr=&boat;
            boat.Next=&visitor;
            boat.Update_Dive();
            CHECK(boat.DiveDepth==10);
            boat.Next=nullptr;
            tile.OccupierPtr=nullptr;
            boat.Update_Dive();
            CHECK(boat.DiveDepth==3 && boat.DiveDirection==-1);
            boat.Update_Dive();
            CHECK(!boat.DiveDepth && boat.SurfaceDelay==2 && boat.PositionCoord.Z==z);
            boat.MissionQueue=MISSION_NONE;
            boat.Update_Dive();
            CHECK(!boat.DiveDepth && boat.SurfaceDelay==1);
            boat.Update_Dive();
            CHECK(!boat.DiveDepth && !boat.SurfaceDelay);
            auto* ship=new ShipLocomotionClass;
            visitor.Locomotion=ship;
            CHECK(SUCCEEDED(ship->Link_To_Object(&visitor)));
            visitor.DiveDepth=4;
            visitor.PositionCoord=Coord(start.CellID);
            CHECK(ship->Start_Driver(Coord(tile.CellID)));
            CHECK(!tile.Flag.Occupy.Vehicle && Sea::Reserved(boat,tile) && !Sea::Reserved(visitor,tile));
            boat.Update_Dive();
            CHECK(!boat.DiveDepth);
            ship->Mark_All_Occupation_Bits(MARK_UP);
            CHECK(!Sea::Reserved(boat,tile));
            ship->Mark_All_Occupation_Bits(MARK_DOWN);
            ship->Mark_All_Occupation_Bits(MARK_DOWN);
            CHECK(Sea::Reserved(boat,tile) && !Sea::Reserved(visitor,tile));
            Sea::ResetRoutes();
            CHECK(!Sea::Reserved(boat,tile));
            Sea::RestoreRoute(visitor);
            CHECK(Sea::Reserved(boat,tile) && !Sea::Reserved(visitor,tile));
            Sea::ResetRoutes();
            GameExtensions::Units::RebuildActorIndexes();
            CHECK(Sea::Reserved(boat,tile) && !Sea::Reserved(visitor,tile));
            CHECK(ship->Stop_Driver() && !Sea::Reserved(boat,tile));
            boat.Update_Dive();
            CHECK(boat.DiveDepth==7);
            CHECK(ship->Start_Driver(Coord(tile.CellID)) && Sea::Reserved(boat,tile));
            Sea::ForgetRoute(visitor);
            CHECK(!Sea::Reserved(boat,tile) && ship->Stop_Driver());
            // A second holder cannot erase the first hull's head or bend.
            CellClass corner;
            corner.CellID=Cell(0,2);
            corner.Land=LAND_WATER;
            ship->Force_Track(1,Coord(tile.CellID));
            CHECK(Sea::Reserved(boat,tile) && Sea::Reserved(boat,corner));
            second->Force_Track(0,Coord(tile.CellID));
            CHECK(Sea::Reserved(boat,tile) && Sea::Reserved(visitor,tile));
            second->Force_Track(-1,COORD_NONE);
            CHECK(!second->Is_Moving() && Sea::Reserved(boat,tile) && !Sea::Reserved(visitor,tile));
            ship->Force_Track(999,Coord(tile.CellID));
            CHECK(ship->Get_Track_Number()==1 && Sea::Reserved(boat,corner));
            ship->Force_Track(-1,COORD_NONE);
            CHECK(!ship->Is_Moving() && !Sea::Reserved(boat,tile) && !Sea::Reserved(boat,corner));
            tile.OccupierPtr=&visitor;
            CHECK(Sea::LowerBlocked(boat,tile) && !Sea::SurfaceBlocked(boat,tile));
            tile.OccupierPtr=nullptr;
            boat.IsOnBridge=true;
            boat.Update_Dive();
            CHECK(boat.DiveDepth==7);
            boat.IsOnBridge=false;
            tile.Land=LAND_CLEAR;
            boat.Update_Dive();
            CHECK(!boat.DiveDepth && boat.PositionCoord.Z==z);
            UnifiedSeaChecks(water,sub,boat,tile,country);
            boat.DiveDepth=0;
            GameExtensions::EndRules();
            tile.Land=LAND_WATER;
            boat.Update_Dive();
            CHECK(!boat.DiveDepth && !GameExtensions::Units::Traits(sub.IniName));
            boat.Locomotion=nullptr;
            visitor.Locomotion=nullptr;
            home=nullptr;
            Map.Array[slot+1]=priorStart;
            Map.Array[slot]=old;
        }
        module.Stop();
        CHECK(!GetModuleHandleW(argv[3]) && !module.FindService(YR_COUNTRY_CREW_SERVICE,1,sizeof(YR_CountryCrewV1)));
    }
    if (phobosFirst || kaleidoFirst || (argc==4 && !wcscmp(argv[1],L"--sea-only"))) {
        CHECK(!GetModuleHandleW(argv[2]) && !module.FindService("Phobos.SelectedDisplay",1,1));
        std::printf("PASS submarine modules %s\n",phobosFirst ? "P+K" : kaleidoFirst ? "K+P" : "K");
        return 0;
    }
    return HostChecks(argv,rules,scenario,country,player);
}
static __declspec(noinline) int HostChecks(wchar_t** argv,RulesClass& rules,ScenarioClass& scenario,
    HouseTypeClass& country,HouseClass& player) {
    auto& module=GameExtensions::GameModule();
    {
        namespace P=GameExtensions::ModuleProtocol;
        const auto catalog=M::Actions()->catalog;
        char id[128]={'!'};
        CHECK(!P::binding && catalog(YR_CATALOG_COUNTRY,-1,nullptr,0)==-1);
        P::binding=true;
        TeamTypeClass teamType("A_SDK_TEAM");
        const int teamIndex=TeamTypes.ID(&teamType);
        CHECK(teamIndex>=0 && catalog(YR_CATALOG_TEAM,-1,nullptr,0)>teamIndex);
        CHECK(catalog(YR_CATALOG_TEAM,teamIndex,id,1)==-1 && id[0]=='!');
        CHECK(catalog(YR_CATALOG_TEAM,teamIndex,id,sizeof(id))==1 && !std::strcmp(id,"A_SDK_TEAM"));
        id[0]='!';
        const int count=catalog(YR_CATALOG_COUNTRY,-1,nullptr,0);
        const int slot=HouseTypes.ID(&country);
        const bool bounded=slot>=0 && slot<count &&
            catalog(YR_CATALOG_COUNTRY,count,id,sizeof(id))==-1 &&
            catalog(YR_CATALOG_COUNTRY,slot,id,1)==-1 && id[0]=='!' &&
            catalog(YR_CATALOG_COUNTRY,slot,id,sizeof(id))==1 && !std::strcmp(id,country.Name());
        P::binding=false;
        CHECK(bounded && catalog(YR_CATALOG_COUNTRY,slot,id,sizeof(id))==-1);
    }
    CHECK(!module.Load(argv[1]));
    CHECK(M::Registered() && M::NeedsTypes() && GameExtensions::HaveRulesServices());
    auto* api=static_cast<const YR_TestProbe*>(module.FindService("test.modules",1,sizeof(YR_TestProbe)));
    CHECK(api && api->struct_size==sizeof(*api) && api->set && api->read);
    CHECK(!module.FindService(YR_WORLD_SERVICE,1,sizeof(YR_WorldV1)+1));
    CHECK(!module.FindService(YR_MODULES_SERVICE,2,sizeof(YR_ModulesV1)));
    const auto* world=M::World();
    CHECK(!world->order(1,nullptr) && !world->spawn(1,{},{},{},0,nullptr));
    CHECK(!world->convert(1,nullptr,{},nullptr) && !world->board(1,nullptr,nullptr));
    CHECK(!M::Service()->toggle_power(nullptr));
    // The start-time veto must survive even a later switch to local flags.
    auto vetoed=[&] {
        N::Engine::Transition blocked(N::Phase::Initializing);
        CHECK(blocked.Begin(Session.Type));
        blocked.Commit();
        Session.Type=GAME_NORMAL;
        Session.Play=Session.Record=false;
        { N::Engine::SimulationBatch batch; M::Tick(); M::AfterLogic(); }
        YR_TestResult state{};
        NativeSave::ModuleSnapshot empty;
        CHECK(api->read(&state) && !state.calls && !state.errors);
        CHECK(M::Capture(empty.bytes) && M::Preflight(empty.bytes,false) && !M::Preflight(empty.bytes,true));
        N::Engine::Retire();
    };
    {
        Session.Type=GAME_IPX;
        N::Engine::Transition init(N::Phase::Initializing);
        CHECK(init.Begin(GAME_IPX) && M::NetworkState());
        UnitTypeClass networkType("A_NETWORK");
        AnimTypeClass networkAnimation("A_CFG_FX");
        TerrainTypeClass networkTerrain("A_CFG_TREE");
        YR_SidebarConfigV2 cfg{"local",nullptr,[](void*,uint32_t,const char*,const char* key,char* out,uint32_t n)->int32_t {
            if (n<2 || std::strcmp(key,"Test")) return 0;
            out[0]='7'; out[1]=0; return 1;
        }};
        CHECK(GameExtensions::BeginRules(cfg) && !GameExtensions::RulesActive());
        GameExtensions::ConfigureRuleType(cfg,networkType);
        YR_TestResult state{};
        CHECK(api->read(&state) && state.configs==1 && !state.errors && !M::Active());
        namespace P=GameExtensions::ModuleProtocol;
        CHECK(!P::binding && M::Actions()->catalog(YR_TYPE_TERRAIN,-1,nullptr,0)==-1);
        const auto first=P::Loaded();
        CHECK(first && first!=P::Declared());
        P::playback=first;
        CHECK(P::Playback() && !P::Network());
        CHECK(GameExtensions::BeginRules(cfg));
        GameExtensions::ConfigureRuleType(cfg,networkType);
        CHECK(P::Playback() && P::Loaded()==first);
        cfg.read=[](void*,uint32_t,const char*,const char*,char* out,uint32_t n)->int32_t {
            if (n<3) return 0;
            out[0]='7'; out[1]='1'; out[2]=0; return 2;
        };
        CHECK(GameExtensions::BeginRules(cfg));
        GameExtensions::ConfigureRuleType(cfg,networkType);
        CHECK(!P::Playback() && P::Loaded()!=first);
        P::playback=0;
        GameExtensions::EndRules();
        init.Commit();
        CHECK(!M::Active());
        N::Engine::Retire();
    }
    Session.Type=GAME_INTERNET;
    vetoed();
    Session.Play=true;
    vetoed();
    Session.Record=true;
    vetoed();
    N::Engine::Transition start(N::Phase::Initializing);
    CHECK(start.Begin(GAME_NORMAL));
    start.Commit();
    UnitTypeClass type("A_TEST"), other("A_NEXT");
    {
        CCINIClass base,map,broken;
        auto alias=[&](const char* token,const CLSID& expected) {
            base.Put_String("parent","Locomotor",token);
            CHECK(base.Get_CLSID("child","Locomotor",GUID_NULL)==expected);
        };
        base.Put_String("child","$Inherits","parent");
        alias("dRive",CLSID_DriveLocomotion);
        alias("AdvancedDrive",CLSID_DriveLocomotion);
        alias("Attachment",CLSID_DriveLocomotion);
        alias("{C5D54B98-8C98-4275-8CE4-EF75CB0CBE3E}",CLSID_DriveLocomotion);
        alias("{4A582751-9839-11D1-B709-00A024DDAFD1}",CLSID_DriveLocomotion);
        alias("Jumpjet",CLSID_JumpjetLocomotion);
        alias("Hover",CLSID_HoverLocomotion);
        alias("Rocket",LocomotionClass::CLSIDs::Rocket);
        alias("Tunnel",CLSID_TunnelLocomotion);
        alias("Walk",CLSID_WalkLocomotion);
        alias("Fly",CLSID_FlyerLocomotion);
        alias("Teleport",CLSID_TeleportLocomotion);
        alias("Mech",CLSID_MechLocomotion);
        alias("Ship",CLSID_ShipLocomotion);
        alias("DROPPOD",CLSID_BallisticLocomotion);
        alias("{4A582741-9839-11D1-B709-00A024DDAFD1}",CLSID_DriveLocomotion);
        base.Put_String("child","Locomotor","bad_name");
        CHECK(base.Get_CLSID("child","Locomotor",CLSID_MechLocomotion)==CLSID_MechLocomotion);
        auto speed=[&](const char* v,int baseline) {
            base.Put_String("A_SPEED","Speed",v);
            return int(YR::Config::ReadSpeed(base,"A_SPEED",MPHType(baseline)));
        };
        CHECK(speed("7.5",0)==19 && speed("7",0)==17);
        CHECK(speed("0.390625",0)==1 && speed("0.390624",9)==0);
        CHECK(speed("99.99",0)==255 && speed("100",0)==255 && speed("1e38",0)==255);
        CHECK(speed("-0.01",24)==24 && speed("7.5foo",24)==24 && speed("NaN",24)==24);
        CHECK(YR::Config::ReadSpeed(map,"A_SPEED",MPHType(24))==24);
        UnitTypeClass jump("A_JUMP");
        base.Put_String("JumpjetControls","TurnRate","5");
        base.Put_String("JumpjetControls","Speed","31");
        base.Put_String("JumpjetControls","Crash","7.25");
        base.Put_String("JumpjetControls","Climb","4.75");
        base.Put_String("JumpjetControls","CruiseHeight","480");
        base.Put_String("JumpjetControls","Acceleration","75%");
        base.Put_String("JumpjetControls","NoWobbles","yes");
        base.Put_String("JumpjetControls","WobblesPerSecond","0.5");
        base.Put_String("JumpjetControls","WobbleDeviation","38");
        base.Put_String("JumpjetControls","RotateOnCrash","no");
        base.Put_String(jump.Name(),"JumpjetSpeed","24");
        base.Put_String(jump.Name(),"JumpjetCrash","NaN");
        CHECK(rules.Jumpjet_Controls(base) && rules.JumpjetAcceleration==0.75 &&
            rules.JumpjetSpeed==31 && rules.JumpjetTurnRate==5);
        UnitTypeClass bound("A_BOUND");
        CHECK(bound.JumpjetTurnRate==5 && bound.JumpjetSpeed==31 && bound.JumpjetAccel==0.75f);
        jump.Read_Jumpjet_Controls(base);
        CHECK(jump.JumpjetTurnRate==5 && jump.JumpjetSpeed==24 && jump.JumpjetCrash==7.25f);
        CHECK(jump.JumpjetClimb==4.75f && jump.JumpjetHeight==480 && jump.JumpjetAccel==0.75f);
        CHECK(jump.JumpjetNoWobbles && jump.JumpjetWobbles==0.5f && jump.JumpjetDeviation==38 &&
            !jump.JumpjetRotateOnCrash);
        map.Put_String("JumpjetControls","Speed","28");
        map.Put_String("JumpjetControls","Crash","4.5");
        map.Put_String(jump.Name(),"JumpjetRotateOnCrash","true");
        jump.Read_Jumpjet_Controls(map);
        CHECK(jump.JumpjetSpeed==24 && jump.JumpjetCrash==4.5f && jump.JumpjetRotateOnCrash);
        broken.Put_String(jump.Name(),"JumpjetSpeed","0");
        broken.Put_String(jump.Name(),"JumpjetTurnRate","0");
        broken.Put_String(jump.Name(),"JumpjetCrash","4.6foo");
        jump.Read_Jumpjet_Controls(broken);
        CHECK(jump.JumpjetSpeed==24 && jump.JumpjetTurnRate==5 && jump.JumpjetCrash==4.5f);
        WarheadTypeClass wh("A_SCATTER");
        base.Put_String("CombatDamage","Warhead.PreventScatter","yes");
        wh.Read_INI(base);
        CHECK(wh.PreventScatter && !wh.PreventScatterExplicit);
        broken.Put_String(wh.Name(),"PreventScatter","invalid");
        wh.Read_INI(broken);
        CHECK(wh.PreventScatter && !wh.PreventScatterExplicit);
        map.Put_String(wh.Name(),"PreventScatter","no");
        wh.Read_INI(map);
        wh.Read_INI(base);
        CHECK(!wh.PreventScatter && wh.PreventScatterExplicit);
        UnitTypeClass generic("A_DEFAULTS"),specific("A_EXPLICIT");
        base.Put_String("General","DefaultToGuardArea","yes");
        base.Put_String("AudioVisual","LeptonMindControlOffset","-18");
        base.Put_String("AudioVisual","MindControlRingOffset","195");
        base.Put_String(specific.Name(),"DefaultToGuardArea","no");
        base.Put_String(specific.Name(),"LeptonMindControlOffset","0");
        base.Put_String(specific.Name(),"MindControlRingOffset","broken");
        generic.TechnoTypeClass::Read_INI(base);
        specific.TechnoTypeClass::Read_INI(base);
        CHECK(generic.DefaultToGuardArea && generic.LeptonMindControlOffset==-18 && generic.MindControlRingOffset==195);
        CHECK(!specific.DefaultToGuardArea && !specific.LeptonMindControlOffset && specific.MindControlRingOffset==195);
        map.Put_String("General","DefaultToGuardArea","yes");
        map.Put_String("AudioVisual","LeptonMindControlOffset","23");
        map.Put_String("AudioVisual","MindControlRingOffset","-6");
        map.Put_String(generic.Name(),"DefaultToGuardArea","false");
        generic.TechnoTypeClass::Read_INI(map);
        specific.TechnoTypeClass::Read_INI(map);
        CHECK(!generic.DefaultToGuardArea && generic.LeptonMindControlOffset==23 && generic.MindControlRingOffset==-6);
        CHECK(!specific.DefaultToGuardArea && !specific.LeptonMindControlOffset && specific.MindControlRingOffset==-6);
        broken.Put_String(generic.Name(),"MindControlRingOffset","12bad");
        broken.Put_String(generic.Name(),"DefaultToGuardArea","maybe");
        generic.TechnoTypeClass::Read_INI(broken);
        CHECK(!generic.DefaultToGuardArea && generic.MindControlRingOffset==-6);
        CCINIClass art;
        base.Put_String("AudioVisual","Anim.ShouldUseCellDrawer","no");
        CHECK(!YR::Config::CellDrawer(base,art,"A_VIS",true));
        art.Put_String("A_VIS","ShouldUseCellDrawer","true");
        CHECK(YR::Config::CellDrawer(base,art,"A_VIS",false));
        art.Put_String("A_VIS","ShouldUseCellDrawer","invalid");
        CHECK(!YR::Config::CellDrawer(base,art,"A_VIS",true));
        CHECK(YR::Config::CellDrawer(broken,art,"A_VIS",true));
    }
    type.MaxStrength=100;
    other.MaxStrength=200;
    Vehicle actor;
    actor.Class=&type;
    actor.House=&player;
    actor.IsActive=true;
    actor.IsInLimbo=false;
    actor.Strength=50;
    auto ref=Make(actor);
    CHECK(ref.registration);
    {
        InfantryTypeClass baseCrew("A_BASE_CREW"),overrideCrew("A_ALT_CREW"),third("A_THIRD_CREW");
        const auto side=country.Side;
        const auto* saved=rules.AlliedCrew;
        const auto chance=type.TechnicianChance;
        const bool enabled=type.IsCrew;
        const int pilots=type.PilotCount;
        country.Side=SideType(0);
        type.TechnicianChance=0;
        type.IsCrew=true;
        rules.AlliedCrew=&baseCrew;
        CHECK(actor.Crew_Type()==&overrideCrew);
        CHECK(M::CountryCrew("OTHER",player.Fetch_ID(),0)==-1);
        {
            GameExtensions::ReadOnlyScope guard;
            CHECK(actor.Crew_Type()==&baseCrew);
        }
        rules.AlliedCrew=&third;
        CHECK(actor.Crew_Type()==&third);
        type.IsCrew=false;
        type.PilotCount=0;
        CHECK(!actor.Crew_Type());
        type.PilotCount=pilots;
        type.IsCrew=enabled;
        type.TechnicianChance=chance;
        country.Side=side;
        rules.AlliedCrew=saved;
    }
    {
        AircraftTypeClass model("A_SHUFFLE");
        AircraftClass aircraft;
        aircraft.Class=&model;
        aircraft.House=&player;
        aircraft.IsActive=true;
        aircraft.IsInLimbo=false;
        const bool original=rules.IsCurleyShuffle;
        rules.IsCurleyShuffle=false;
        CHECK(M::CurleyShuffle(aircraft));
        rules.IsCurleyShuffle=true;
        bool applied=true;
        CHECK(M::Parameter(aircraft,YR_PARAM_CURLEY_SHUFFLE,1,0,1,&applied)==1 && !applied);
        CHECK(M::CurleyShuffle(aircraft));
        rules.IsCurleyShuffle=original;
        aircraft.Class=nullptr;
        aircraft.House=nullptr;
        aircraft.IsInLimbo=true;
    }
    {
        CCINIClass speeds;
        auto bind=[&](const char* text) {
            speeds.Put_String(type.Name(),"Speed",text);
            type.MaxSpeed=YR::Config::ReadSpeed(speeds,type.Name(),type.MaxSpeed);
            return actor.Get_Max_Speed();
        };
        CHECK(bind("7.5")==19 && bind("0")==0 && bind("7.5")==19);
        CHECK(bind("nan")==19 && bind("-1")==19 && bind("12.5")==32);
    }
    type.MaxSpeed=MPHType(31);
    CHECK(actor.Get_Max_Speed()==37);
    type.MaxSpeed=MPHType(32);
    CHECK(actor.Get_Max_Speed()==32);
    CHECK(M::Parameter(actor,YR_PARAM_HARVEST_RATE,2,0,INT_MAX/3)==7);
    double low=12,high=12;
    M::Rates(actor,YR_RATE_DUMP,low,high);
    CHECK(low==14.5 && high==14.5);
    low=2; high=7;
    M::Rates(actor,YR_RATE_IDLE,low,high);
    CHECK(low==2 && high==7);
    YR_TestInput input{ref,{}, {ref.generation,ref.kind,type.Fetch_Heap_ID()},
        {ref.generation,player.Fetch_Heap_ID(),player.Fetch_ID()},{-1,-1,0},TestGuard};
    YR_TestResult result{};
    auto tick=[&] {
        api->set(&input);
        N::Engine::SimulationBatch batch;
        M::Tick();
        M::Tick();
        M::AfterLogic();
        M::AfterLogic();
        CHECK(api->read(&result) && !result.errors);
    };
    Frame=1;
    Session.Record=true;
    tick();
    CHECK(!result.calls);
    Session.Record=false;
    Session.Type=GAME_INTERNET;
    tick();
    CHECK(!result.calls);
    Session.Type=GAME_NORMAL;
    { N::Engine::PresentationScope local; tick(); }
    CHECK(!result.calls);
    tick();
    CHECK(result.calls==1 && result.post==1 && result.accepted==YR_SIM_QUEUED);
    actor.Set_Mission(MISSION_SLEEP);
    CHECK(api->read(&result) && result.missions);
    YR_ManifestV1 manifest{};
    CHECK(world->manifest(&ref,-1,&manifest)==1 && !manifest.count);
    CHECK(world->manifest(&ref,0,&manifest)==YR_SIM_BAD_ARGUMENT);
    NativeSave::ModuleSnapshot image,loaded;
    CHECK(M::Capture(image.bytes) && M::Preflight(image.bytes,true));
    CHECK(!M::Preflight(image.bytes,false));
    {
        GameExtensions::ReadOnlyScope guard;
        CHECK(!M::Preflight(image.bytes,true) && !M::Capture(image.bytes));
        CHECK(!M::Lifecycle(GameExtensions::Module::Stage::CanStop));
    }
    bool denied=false;
    std::thread outsider([&] {
        YR_OccupancyV1 cell{};
        YR_MobileSlotV1 slot{sizeof(slot)};
        YR_ManifestV1 hold{};
        YR_SavedActorV1 key{};
        const auto* space=M::SpaceService();
        denied=world->occupancy(ref.generation,{10,10,0},&cell)==YR_SIM_DENIED &&
            world->manifest(&ref,-1,&hold)==YR_SIM_DENIED &&
            space->mobile(ref.generation,-1,&slot)==YR_SIM_DENIED &&
            space->range(ref.generation,{10,10,0},0,nullptr,0)==YR_SIM_DENIED &&
            !M::Service()->persist(&ref,&key) && !M::Input(77,0) &&
            !M::Preflight(image.bytes,true) && !M::Capture(image.bytes);
    });
    outsider.join();
    CHECK(denied && M::Preflight(image.bytes,true));
    CHECK(SaveFormat::Accepts(SaveFormat::Version,SaveFormat::Layout));
    CHECK(!SaveFormat::Accepts(84,0x64000083));
    CHECK(!SaveFormat::Accepts(84,SaveFormat::Layout));
    CHECK(!SaveFormat::Accepts(SaveFormat::Version,0x64000083));
    CHECK(!SaveFormat::Accepts(79,0x6400007D));
    CHECK(!SaveFormat::Accepts(SaveFormat::Version,0x6400007D));
    CHECK(!SaveFormat::Accepts(78,0x6400007C));
    CHECK(!SaveFormat::Accepts(SaveFormat::Version,0x6400007C));
    CHECK(!SaveFormat::Accepts(SaveFormat::Version+1,SaveFormat::Layout));
    CHECK(!SaveFormat::Accepts(SaveFormat::Version,0x64000063));
    CHECK(!SaveFormat::Accepts(SaveFormat::Version-1,SaveFormat::Layout));
    CHECK(!SaveFormat::Accepts(SaveFormat::Version,SaveFormat::Layout+1));
    ILockBytesPtr memory;
    IStoragePtr storage;
    CHECK(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr,TRUE,&memory)));
    CHECK(SUCCEEDED(StgCreateDocfileOnILockBytes(memory,STGM_CREATE|STGM_READWRITE|STGM_SHARE_EXCLUSIVE,0,&storage)));
    CHECK(!loaded.Read(storage) && image.Write(storage) && loaded.Read(storage) && loaded.bytes==image.bytes);
    {
        IStreamPtr stream;
        CHECK(SUCCEEDED(storage->OpenStream(NativeSave::ModuleSnapshot::Stream,nullptr,
            STGM_READWRITE|STGM_SHARE_EXCLUSIVE,0,&stream)));
        LARGE_INTEGER pos{};
        pos.QuadPart=8;
        uint8_t changed=image.bytes.front()^1;
        CHECK(SUCCEEDED(stream->Seek(pos,STREAM_SEEK_SET,nullptr)) &&
            SUCCEEDED(stream->Write(&changed,1,nullptr)));
    }
    NativeSave::ModuleSnapshot corrupt;
    CHECK(!corrupt.Read(storage) && api->read(&result) && !result.clears);
    auto bad=loaded.bytes;
    bad.pop_back();
    CHECK(!M::Preflight(bad,true) && api->read(&result) && !result.clears);
    N::Engine::Transition load(N::Phase::Loading);
    CHECK(load.Begin(GAME_NORMAL));
    CHECK(M::Restore(loaded.bytes,true));
    load.Commit();
    CHECK(api->read(&result) && result.clears==1 && result.restores==1 &&
        result.ref.generation!=ref.generation && result.ref.id==ref.id);
    CHECK(world->manifest(&ref,-1,&manifest)==YR_SIM_EXPIRED);
    ref=input.actor=result.ref;
    input.owner.generation=input.type.generation=ref.generation;
    input.command=TestMove;
    ++Frame;
    tick();
    CHECK(result.calls==2 && result.events==1 && result.value==42 && result.accepted==YR_SIM_REJECTED);
    {
        // Start from a wrapped, full native ring. One real DLL submission
        // forces expansion. All preceding commands must keep their order.
        const bool human=player.IsHuman;
        player.IsHuman=true;
        CHECK(!OutList.Count && M::NetworkState());
        {
            namespace Protocol = GameExtensions::ModuleProtocol;
            namespace Report = YR::Common::SyncReport;
            const auto oldSample = Report::latest;
            const auto oldRandom = Scen->RandomNumber;
            const auto oldDebug = Game::EnableMPSyncDebug;
            const auto oldWord = DAT_00AFA26C;
            const auto oldCRC = DAT_00AC51FC;
            Game::EnableMPSyncDebug = 0;
            const auto state = M::SyncWord();
            Compute_Game_CRC();
            const auto sampled = Scen->RandomNumber.Diagnostic_State_Hash();
            const auto& report = Report::latest;
            char summary[192];
            CHECK(state && report.modules == state && report.manifest == Protocol::Declared() &&
                report.configuration == Protocol::Loaded() && report.configuration);
            CHECK(report.Format(summary, sizeof(summary), N::Scenario().generation, Frame) &&
                report.crc == DAT_00AC51FC && report.random == DAT_00AFA26C &&
                sampled == Scen->RandomNumber.Diagnostic_State_Hash() && state == M::SyncWord());
            DAT_00AC51FC = oldCRC;
            DAT_00AFA26C = oldWord;
            Game::EnableMPSyncDebug = oldDebug;
            Scen->RandomNumber = oldRandom;
            Report::latest = oldSample;
        }
        EventClass previous(player.HeapID,EventClass::ALL_CHEER);
        bool inserted=true;
        for (unsigned n=0;n<MAX_EVENTS+3;++n) {
            inserted=OutList.Add(previous,n) && inserted;
            if (n<3) OutList.Next();
        }
        CHECK(inserted && OutList.Count==MAX_EVENTS);
        Session.MultiplayerObserver=true;
        CHECK(!M::Input(77,0) && OutList.Count==MAX_EVENTS);
        Session.MultiplayerObserver=false;
        CHECK(M::Input(77,0) && OutList.Count==MAX_EVENTS+1);
        bool ordered=true;
        for (unsigned n=0;n<MAX_EVENTS;++n) {
            ordered=ordered && OutList.First().Type==EventClass::ALL_CHEER && OutList.Timing(0)==n+3;
            OutList.Next();
        }
        CHECK(ordered);
        EventClass command=OutList.First();
        OutList.Init();
        CHECK(command.Type==EventClass::MODULE_INPUT && command.ID==player.HeapID);
        EventClass malformed=command;
        malformed.Data.DataBuffer[sizeof(GameExtensions::ModuleProtocol::Wire)-1]=1;
        malformed.Execute();
        command.Execute();
        command.Execute();
        ++Frame; tick();
        CHECK(result.events==2 && result.inputs==1);
        CHECK(!CurrentObject.Count() && !M::Input(78,0) && !OutList.Count);
        HouseClass opponent(&country);
        Vehicle second,foreign;
        for (auto* v:{&second,&foreign}) {
            v->Class=&type;
            v->IsActive=true;
            v->IsInLimbo=false;
            v->Strength=40;
            v->House=v==&second ? &player : &opponent;
        }
        CHECK(CurrentObject.Add(&foreign) && !M::Input(78,0) && !OutList.Count);
        CHECK(CurrentObject.Add(&actor) && CurrentObject.Add(&second));
        {
            const auto oldDebug=rules.DebugKeysEnabled;
            const auto originalType=Session.Type;
            rules.DebugKeysEnabled=false;
            CHECK(!M::LocalKey(120,0) && !M::LocalKey(121,0));
            rules.DebugKeysEnabled=true;
            CHECK(M::LocalDelay(2)==3 && M::LocalDelay(6)==6);
            Session.Type=GAME_SKIRMISH;
            CHECK(M::LocalDelay(2)==(Frame%2 ? 0 : 5));
            Session.Type=originalType;
            CHECK(M::LocalKey(121,0));
            foreign.Strength=41;
            M::LocalHover(&foreign);
            CHECK(M::LocalKey(122,0) && !M::LocalKey(121,0));
            CHECK(M::LocalKey(123,0));
            rules.DebugKeysEnabled=false;
            CHECK(!M::LocalKey(123,0));
            second.Strength=42;
            CHECK(M::LocalKey(124,0));
            second.Strength=40;
            rules.DebugKeysEnabled=true;
            foreign.IsInLimbo=true;
            CHECK(M::LocalKey(121,0));
            foreign.IsInLimbo=false;
            foreign.Strength=40;
            M::LocalHover(nullptr);
            CHECK(!M::LocalKey(120,1) && M::LocalKey(120,0) && M::LocalHold());
            CHECK(!M::LocalKey(61,0) && M::LocalHold());
            // Validate the six public debug shortcuts against the tick gate.
            for (const unsigned n:{1u,5u,10u,15u,30u,60u}) {
                CHECK(M::LocalKey(n,0));
                unsigned passed=0;
                while (passed<=n && !M::LocalHold()) ++passed;
                CHECK(passed==n && M::LocalHold());
            }
            CHECK(M::LocalKey(120,0) && !M::LocalHold());
            CHECK(M::LocalKey(120,0));
            Session.Record=true;
            CHECK(!M::LocalHold() && !M::LocalKey(120,0) && M::LocalDelay(2)==2);
            Session.Record=false;
            Session.Play=true;
            CHECK(!M::LocalKey(120,0) && M::LocalDelay(2)==2);
            Session.Play=false;
            Session.Type=GAME_IPX;
            CHECK(!M::LocalKey(120,0) && M::LocalDelay(2)==2);
            Session.Type=originalType;
            CHECK(M::LocalKey(120,0));
            rules.DebugKeysEnabled=false;
            CHECK(!M::LocalHold());
            rules.DebugKeysEnabled=oldDebug;
        }
        Session.MultiplayerObserver=true;
        CHECK(!M::Input(78,0) && !OutList.Count);
        Session.MultiplayerObserver=false;
        CHECK(M::Input(78,0) && OutList.Count==2 && api->read(&result) && result.accepted==2);
        auto dispatchSelection=[&](int seq) {
            for (int i=0;i<2;++i) {
                GameExtensions::ModuleProtocol::Wire w{};
                EventClass next=OutList.First();
                OutList.Next();
                std::memcpy(&w,next.Data.DataBuffer,sizeof(w));
                CHECK(w.actor==(i ? second.Fetch_ID() : actor.Fetch_ID()) && w.kind==ref.kind &&
                    w.sequence==unsigned(seq+i) && w.size==1 && w.bytes[0]==77);
                next.Execute();
                next.Execute();
            }
        };
        dispatchSelection(2);
        ++Frame; tick();
        CHECK(result.inputs==3 && result.ref.id==second.Fetch_ID() && result.ref.registration==Make(second).registration);
        CHECK(M::Input(78,0) && OutList.Count==2);
        dispatchSelection(4);
        second.House=&opponent;
        ++Frame; tick();
        CHECK(result.inputs==4 && result.ref.id==actor.Fetch_ID() && result.ref.registration==ref.registration);
        CHECK(M::Input(78,0) && OutList.Count==1);
        OutList.First().Execute();
        OutList.Next();
        actor.IsInLimbo=true;
        ++Frame; tick();
        actor.IsInLimbo=false;
        CHECK(result.inputs==4 && !OutList.Count);
        CurrentObject.Delete(&actor);
        CurrentObject.Delete(&second);
        CurrentObject.Delete(&foreign);
        player.IsHuman=human;
    }
    input.command=TestGuard;
    HouseClass enemy(&country);
    actor.House=&enemy;
    ++Frame;
    tick();
    CHECK(result.accepted==YR_SIM_EXPIRED);
    actor.House=&player;
    input.command=TestSpawn;
    ++Frame;
    tick();
    CHECK(result.accepted==YR_SIM_REJECTED);
    input.command=TestConvert;
    ++Frame;
    tick();
    CHECK(result.accepted==YR_SIM_REJECTED);
    input.type.index=other.Fetch_Heap_ID();
    input.command=TestChecked;
    input.rider.id=input.type.index;
    ++Frame;
    tick();
    CHECK(result.accepted==YR_SIM_EXPIRED && actor.Class==&type);
    input.rider.id=type.Fetch_Heap_ID();
    actor.House=&enemy;
    ++Frame;
    tick();
    CHECK(result.accepted==YR_SIM_EXPIRED && actor.Class==&type);
    actor.House=&player;
    {
        WarheadTypeClass mind("A_PENDING_WH");
        WeaponTypeClass gun("A_PENDING_GUN");
        mind.MindControl=true;
        gun.WarheadPtr=&mind;
        other.Weapons[1].Weapon=&gun;
        ++Frame; tick();
        CHECK(result.accepted==YR_SIM_REJECTED && actor.Class==&type &&
            actor.Strength==50 && actor.House==&player && Make(actor).registration==ref.registration);
        other.Weapons[1].Weapon=nullptr;
    }
    ++Frame;
    tick();
    CHECK(result.accepted==1 && result.ref.id==ref.id && actor.Class==&other && actor.Strength==100);
    YR_TechnoSnapshotV1 snap{};
    CHECK(GameExtensions::TechnoRefs::Read(&ref,type.Fetch_Heap_ID(),&snap)==YR_TECHNO_TYPE_CHANGED);
    {
        const int slot=10+10*MAP_CELL_H, size=Map.Array.Length();
        const int last=slot+MAP_CELL_H+1;
        if (size<=last) {
            Map.Array.Resize(last+1);
            for (int i=size;i<=last;++i) Map.Array[i]=nullptr;
        }
        auto* old=Map.Array[slot];
        const auto play=Map.PlayRect;
        {
            const auto fog=Scen->Special.IsFogOfWar;
            Scen->Special.IsFogOfWar=true;
            auto* previous=TacticalMap;
            {
                auto tactical=std::make_unique<Tactical>();
                CellClass tiles[9];
                CellClass* saved[9]{};
                auto& changes=ShroudChanges::state;
                changes.BeginMap();
                for (int i=0;i<9;++i) {
                    auto& t=tiles[i];
                    t.CellID=Cell(5+i%3,5+i/3);
                    auto& entry=Map.Array[t.CellID.X+t.CellID.Y*MAP_CELL_W];
                    saved[i]=entry;
                    entry=&t;
                    t.IsMapped=t.IsFogMapped=true;
                    t.LastRedrawFrame=Frame;
                }
                auto& center=tiles[4];
                changes.Include(6,6,false);
                center.FogFrame=center.ShadowFrame=-1;
                center.VisibilityChanged=false;
                tiles[1].IsFogMapped=false;
                Map.FUN_00578100();
                CHECK(center.ShadowFrame==-1 && center.FogFrame!=-1 && center.VisibilityChanged);
                center.VisibilityChanged=false;
                tiles[1].IsFogMapped=true;
                changes.Include(6,5,false);
                changes.Changed(tiles[1].CellID);
                tiles[1].ShadowFrame=char(tactical->Cell_Shadow(tiles[1].CellID,false));
                Map.FUN_00578100();
                CHECK(center.ShadowFrame==-1 && center.FogFrame==-1 && center.VisibilityChanged);
                changes.Invalidate();
                {
                    TerrainTypeClass footprint("A_TAIL");
                    footprint.Foundation=BSIZE_11;
                    const Cell offsets[]{Cell(0,0),Cell(1,0)};
                    IStream* input=nullptr;
                    ULONG written=0;
                    LARGE_INTEGER zero{};
                    CHECK(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&input)) &&
                        SUCCEEDED(input->Write(offsets,sizeof(offsets),&written)) &&
                        SUCCEEDED(input->Seek(zero,STREAM_SEEK_SET,nullptr)) &&
                        SUCCEEDED(footprint.Load_Footprint(input,2)));
                    input->Release();
                    const YR_WorldTypeV1 terrainKey{ref.generation,YR_FOOTPRINT_TERRAIN,footprint.Fetch_Heap_ID()};
                    YR_OffsetV1 actual[2]{};
                    CHECK(world->footprint(terrainKey,actual,1)==YR_CELL_OVERFLOW &&
                        world->footprint(terrainKey,actual,2)==2 && actual[1].x==1 && actual[1].y==0);
                    TerrainClass tree(&footprint,CELL_NONE),conflict(&footprint,CELL_NONE);
                    tree.IsActive=true;
                    tree.IsInLimbo=false;
                    Map.PlayRect=Rect(0,0,10,10);
                    YR_OccupancyV1 occupied{};
                    auto& right=tiles[5];
                    const auto mask=center.Flag.Composite, other=right.Flag.Composite;
                    center.Flag.Composite=right.Flag.Composite=0;
                    auto* next=actor.Next;
                    actor.Next=nullptr;
                    center.OccupierPtr=&actor;
                    center.Occupy_Down(&tree,false);
                    right.Occupy_Down(&tree,false);
                    right.Occupy_Down(&tree,false);
                    CHECK(center.OccupierPtr==&actor && actor.Next==&tree && !tree.Next &&
                        right.OccupierPtr==&tree && (center.Flag.Composite&28)==28 && (right.Flag.Composite&28)==28);
                    CHECK(world->occupancy(ref.generation,{7,6,0},&occupied)==1 &&
                        occupied.terrain_id==tree.Fetch_ID() && occupied.terrain_type==terrainKey.index);
                    CHECK(!conflict.Unlimbo(center.CellID.As_Coord()));
                    center.Occupy_Up(&tree,false);
                    CHECK(!actor.Next && !(center.Flag.Composite&28) && right.OccupierPtr==&tree);
                    right.Occupy_Up(&tree,false);
                    CHECK(!right.OccupierPtr && !(right.Flag.Composite&28));
                    tree.IsInLimbo=true;
                    CHECK(world->occupancy(ref.generation,{7,6,0},&occupied)==1 && occupied.terrain_id==-1);
                    Map.PlayRect=play;
                    actor.Next=next;
                    center.OccupierPtr=nullptr;
                    center.Flag.Composite=mask;
                    right.Flag.Composite=other;
                }
                for (int i=0;i<9;++i) Map.Array[5+i%3+(5+i/3)*MAP_CELL_W]=saved[i];
            }
            TacticalMap=previous;
            Scen->Special.IsFogOfWar=fog;
        }
        Map.PlayRect=Rect(0,0,12,12);
        CellClass tile;
        tile.CellID=Cell(10,10);
        home=Map.Array[slot]=&tile;
        input.cell={10,10,0};
        {
            UnitTypeClass fixed("A_HALTED");
            Vehicle held;
            held.Class=&fixed;
            held.House=&player;
            held.IsActive=true;
            held.IsInLimbo=false;
            held.Strength=10;
            held.PositionCoord=Coord(tile.CellID);
            {
                // E7: same frame, same registration. No stale layer, height,
                // facing or destination after an in-place change.
                const auto key=Make(held);
                const auto* reader=GameExtensions::TechnoRefs::Reader();
                YR_FootSnapshotV1 foot{};
                YR_ObjectPoseV1 pose{};
                const auto read=[&] { return reader->read_foot(&key,YR_TECHNO_ANY_TYPE,&foot); };
                const auto origin=held.Position;
                const bool bridge=tile.IsUnderBridge;
                tile.IsUnderBridge=true;
                held.IsOnBridge=false;
                held.Set_Height_AGL(13);
                const int below=held.Get_Height();
                CHECK(held.Get_Height_AGL()==13 && held.Get_Cell_Height()==tile.Height);
                CHECK(read()==YR_TECHNO_OK && foot.flags==YR_FOOT_HAS_BRIDGE && foot.z==below);
                held.IsOnBridge=true;
                held.Set_Height_AGL(13);
                held.NavCom=&tile;
                CHECK(held.Get_Height()==below+BRIDGE_LEPTON_HEIGHT && held.Get_Height_AGL()==13 &&
                      held.Get_Cell_Height()==tile.Height+BRIDGE_CELL_HEIGHT);
                CHECK(read()==YR_TECHNO_OK && foot.cell_height==tile.Height && foot.z==held.Get_Height() &&
                      foot.flags==(YR_FOOT_HAS_BRIDGE|YR_FOOT_ON_BRIDGE|YR_FOOT_HAS_DESTINATION));
                held.Set_Height(below+BRIDGE_LEPTON_HEIGHT+9);
                CHECK(reader->read_pose(&key,YR_TECHNO_ANY_TYPE,&pose)==YR_TECHNO_OK &&
                      pose.height==held.Get_Height() && held.Get_Height_AGL()==22 &&
                      (pose.flags&YR_POSE_ON_BRIDGE) && !(pose.flags&YR_POSE_AIRBORNE));
                held.PrimaryFacing.Set(DIR_W);
                held.SecondaryFacing.Set(DIR_E);
                YR_PoseV1 facing{sizeof(facing)};
                CHECK(M::SpaceService()->pose(&key,&facing)==1 && facing.layer==1 && facing.body==DIR_W &&
                      facing.turret==DIR_E && facing.z==pose.height);
                held.NavCom=nullptr;
                held.IsOnBridge=false;
                tile.IsUnderBridge=bridge;
                held.ObjectClass::Set_Coord(Coord(-1,origin.Y,origin.Z));
                CHECK(read()==YR_TECHNO_INVALID && !foot.flags && !foot.x && !foot.z);
                held.ObjectClass::Set_Coord(origin);
                CHECK(read()==YR_TECHNO_OK && foot.x==origin.X && foot.z==origin.Z);
            }
            held.Locomotion=new DriveLocomotionClass;
            CHECK(SUCCEEDED(held.Locomotion->Link_To_Object(&held)));
            const auto land=tile.Land;
            const auto factor=country.SpeedUnitsMult;
            country.SpeedUnitsMult=1;
            fixed.MaxSpeed=MPHType(0);
            CHECK(held.Movement_Blocked(false));
            held.UnitClass::Assign_Destination(&tile,true);
            CHECK(!held.NavCom);
            fixed.MaxSpeed=MPHType(24);
            fixed.MovementRestrictedTo=LAND_ROAD;
            fixed.Locomotor=CLSID_DriveLocomotion;
            tile.Land=LAND_WATER;
            CHECK(held.Movement_Blocked(false));
            held.IsOnBridge=true;
            CHECK(!held.Movement_Blocked(false));
            held.IsOnBridge=false;
            tile.Land=LAND_TUNNEL;
            CHECK(!held.Movement_Blocked(false));
            fixed.Locomotor=CLSID_JumpjetLocomotion;
            CHECK(held.Movement_Blocked(false));
            tile.Land=land;
            fixed.MovementRestrictedTo=LAND_NONE;
            held.DriverKilled=true;
            CHECK(held.Movement_Blocked(true));
            held.LocomotorSource=&actor;
            CHECK(!held.Movement_Blocked(true));
            held.LocomotorSource=nullptr;
            held.DriverKilled=false;
            held.CurrentMission=MISSION_MOVE;
            held.MissionQueue=MISSION_NONE;
            held.NavCom=&tile;
            held.TarCom=&actor;
            held.SpeedBias=0;
            held.Update_Speed_Hold();
            CHECK(held.SpeedHeld && held.Movement_Blocked(true) && !held.Movement_Blocked(false) &&
                !held.NavCom && held.HeldSpeedDestination==&tile && held.HeldSpeedTarget==&actor &&
                held.CurrentMission==MISSION_GUARD);
            held.Update_Speed_Hold();
            CHECK(held.HeldSpeedDestination==&tile && held.HeldSpeedTarget==&actor);
            {
                namespace Motion=NativeSave::Motion;
                IStreamPtr data;
                CHECK(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&data)));
                Motion::Scope writing;
                CHECK(SUCCEEDED(writing.Write(data,held)));
                Motion::Pair pair{};
                CHECK(SUCCEEDED(data->Seek({},STREAM_SEEK_SET,nullptr)) &&
                    SUCCEEDED(Read_Exact(data,&pair,sizeof(pair))) && pair.destination.kind==RTTI_CELL &&
                    pair.destination.ordinal==slot && pair.target.kind==RTTI_UNIT &&
                    pair.target.identity==actor.Fetch_ID() && Units[pair.target.ordinal]==&actor);
                Vehicle restored,invalid;
                restored.SpeedHeld=invalid.SpeedHeld=1;
                auto rewind=[&]{ return SUCCEEDED(data->Seek({},STREAM_SEEK_SET,nullptr)); };
                {
                    Motion::Scope batch;
                    CHECK(rewind() && SUCCEEDED(batch.Stage(data,restored)));
                    ++pair.target.identity;
                    CHECK(rewind() && SUCCEEDED(Write_Exact(data,&pair,sizeof(pair))) &&
                        rewind() && SUCCEEDED(batch.Stage(data,invalid)));
                    CHECK(!batch.Resolve() && !restored.HeldSpeedTarget && !restored.HeldSpeedDestination &&
                        !invalid.HeldSpeedTarget && !invalid.HeldSpeedDestination);
                }
                --pair.target.identity;
                Motion::Scope loading;
                CHECK(rewind() && SUCCEEDED(Write_Exact(data,&pair,sizeof(pair))) && rewind() &&
                    SUCCEEDED(loading.Stage(data,restored)) && loading.Resolve() &&
                    restored.HeldSpeedDestination==&tile && restored.HeldSpeedTarget==&actor);
                restored.Clear_Speed_Hold();
                ULARGE_INTEGER len{};
                len.QuadPart=sizeof(pair)-1;
                CHECK(SUCCEEDED(data->SetSize(len)) && rewind() && FAILED(loading.Stage(data,invalid)));
                invalid.Clear_Speed_Hold();
            }
            held.SpeedBias=1;
            held.Update_Speed_Hold();
            CHECK(!held.SpeedHeld && held.NavCom==&tile && held.TarCom==&actor &&
                !held.HeldSpeedDestination && !held.HeldSpeedTarget && held.MissionQueue==MISSION_MOVE);
            held.Effects.Speed=0;
            held.Update_Speed_Hold();
            held.UnitClass::Assign_Destination(&actor,true);
            CHECK(held.SpeedHeld && held.HeldSpeedDestination==&actor && !held.NavCom);
            held.Effects.Speed=1;
            held.Update_Speed_Hold();
            CHECK(!held.SpeedHeld && held.NavCom==&actor);
            country.SpeedUnitsMult=0;
            held.Update_Speed_Hold();
            CHECK(held.SpeedHeld && held.HeldSpeedDestination==&actor);
            held.Detach(&actor,true);
            CHECK(!held.HeldSpeedDestination && !held.HeldSpeedTarget);
            country.SpeedUnitsMult=1;
            held.Update_Speed_Hold();
            CHECK(!held.SpeedHeld && !held.NavCom && !held.TarCom);
            held.NavCom=&tile;
            held.SpeedBias=0;
            held.Update_Speed_Hold();
            held.AbortMotion();
            held.SpeedBias=1;
            held.Update_Speed_Hold();
            CHECK(!held.SpeedHeld && !held.NavCom);
            held.NavCom=&tile;
            held.SpeedBias=0;
            held.Update_Speed_Hold();
            held.Set_Owner(&enemy);
            CHECK(!held.SpeedHeld && !held.HeldSpeedDestination && !held.NavCom);
            country.SpeedUnitsMult=factor;
        }
        {
            Vehicle follower;
            follower.Class=&type;
            follower.House=&player;
            follower.PositionCoord=actor.PositionCoord;
            follower.IsActive=true;
            follower.Strength=50;
            follower.IsInLimbo=false;
            EventClass leader,otherOrder;
            leader.Type=EventClass::MEGAMISSION;
            leader.Data.MegaMission.Whom=TargetClass(&actor);
            leader.Data.MegaMission.Destination=TargetClass(&tile);
            otherOrder=leader;
            otherOrder.Data.MegaMission.Whom=TargetClass(&follower);
            otherOrder.Data.MegaMission.Destination.Invalidate();
            CHECK(!MirrorList.Count && leader.Data.MegaMission.Destination.As_Cell()==&tile &&
                leader.Data.MegaMission.Whom.As_Techno()==&actor && otherOrder.Data.MegaMission.Whom.As_Techno()==&follower);
            // Wrap the head and leave an identical target immediately outside the group.
            for (int i=0;i<MAX_EVENTS*2-1;++i) {
                MirrorList.Add(leader,0);
                MirrorList.Next();
            }
            MirrorList.Add(leader,0);
            MirrorList.Add(otherOrder,0);
            MirrorList.Add(otherOrder,0);
            tile.IsToGrowVeins=true;
            Spread_Units_Around_Cell(0,2);
            CHECK(MirrorList[1].Data.MegaMission.Destination.As_Cell()==&tile &&
                !MirrorList[2].Data.MegaMission.Destination.Is_Valid() && tile.IsToGrowVeins);
            tile.IsToGrowVeins=false;
            Spread_Units_Around_Cell(0,2);
            CHECK(!tile.IsToGrowVeins && MirrorList.Count==3);
            MirrorList.Init();
        }
        {
            InfantryTypeClass mobile("A_INF_WALK"), fixed("A_INF_DEPLOY");
            CHECK(fixed.Fetch_Heap_ID()==mobile.Fetch_Heap_ID()+1 && mobile.DoControls);
            mobile.MaxStrength=100;
            fixed.MaxStrength=180;
            mobile.Deployer=true;
            mobile.UndeployDelay=-1;
            mobile.DoControls[0x1b].Count=0;
            fixed.WeaponCount=1;
            // Avoid COM locomotion in the fixture. The mission and conversion
            // are native and must still request destination cancellation.
            struct Soldier final : PlacementActor<InfantryClass> {
                bool cancelled{};
                void Assign_Destination(AbstractClass* target,bool immediate) override {
                    cancelled=!target && immediate;
                }
            } infantry;
            infantry.Class=&mobile;
            infantry.House=&player;
            infantry.IsActive=true;
            infantry.IsInLimbo=false;
            infantry.Strength=50;
            infantry.ObjectClass::Set_Coord(Coord(tile.CellID));
            infantry.CurrentWeaponNumber=2;
            infantry.TarCom=&actor;
            infantry.CurrentMission=MISSION_UNLOAD;
            auto savedInfantry=Make(infantry);
            CHECK(savedInfantry.registration);
            CHECK(!M::InfantryTransition(infantry,YR_PARAM_UNDEPLOY_TYPE) && infantry.Class==&mobile);
            CHECK(infantry.Can_Deploy_Now());
            CHECK(infantry.Do_MISSION_UNLOAD()==1 && infantry.Class==&fixed && infantry.cancelled);
            CHECK(infantry.CurrentMission==MISSION_GUARD && infantry.CurrentWeaponNumber==0);
            CHECK(infantry.Strength==90 && infantry.TarCom==&actor && Make(infantry).registration==savedInfantry.registration);
            CHECK(M::InfantryTransition(infantry,YR_PARAM_UNDEPLOY_TYPE) && infantry.Class==&mobile);
            CHECK(infantry.Strength==50 && Make(infantry).id==savedInfantry.id);
            infantry.TarCom=nullptr;
        }
        auto* space=M::SpaceService();
        CHECK(!space->force_track(0,nullptr) && !space->release(0,&ref));
        CHECK(Map.ZoneConnections.Count()==0);
        auto crossing=[&](Cell from,Cell to,int kind) {
            ZoneConnectionClass c{};
            c.From=from;
            c.To=to;
            c.Type=kind;
            c.IsPassable=true;
            CHECK(Map.ZoneConnections.Add(c));
            M::bridges.Appended(Map.ZoneConnections);
        };
        M::bridges.Reset(&Map.ZoneConnections);
        crossing({8,10},{14,10},1);
        crossing({8,10},{14,10},0);
        crossing({10,7},{10,11},0);
        crossing({10,11},{10,7},0);
        YR_BridgeV1 span{sizeof(span)};
        CHECK(space->bridge(ref.generation,input.cell,0,0,&span)==1 && span.index==1 && span.passable);
        CHECK(space->bridge(ref.generation,input.cell,0,2,&span)==1 && span.index==2 && span.to_y==11);
        CHECK(space->bridge(ref.generation,input.cell,0,3,&span)==1 && span.index==-1);
        CHECK(space->bridge(ref.generation,input.cell,0,-1,&span)==YR_SIM_BAD_ARGUMENT);
        CHECK(space->bridge(ref.generation,input.cell,17,0,&span)==YR_SIM_BAD_ARGUMENT);
        Map.ZoneConnections[1].IsPassable=false;
        CHECK(space->bridge(ref.generation,input.cell,0,0,&span)==1 && span.index==1 && !span.passable);
        Map.ZoneConnections[1].IsPassable=true;
        CHECK(space->bridge(ref.generation,input.cell,0,0,&span)==1 && span.passable);
        M::bridges.Reset();
        CHECK(Map.Zone_Connection_Index(tile.CellID,0,2)==2);
        Map.ZoneConnections.Clear();
        M::bridges.Reset(&Map.ZoneConnections);
        crossing({12,5},{12,15},0);
        CHECK(space->bridge(ref.generation,input.cell,1,0,&span)==1 && span.index==-1);
        CHECK(space->bridge(ref.generation,input.cell,2,0,&span)==1 && span.index==0);
        M::bridges.Reset();
        Map.ZoneConnections.Clear();
        YR_TechnoRefV1 claimant{};
        input.command=TestReserve;
        ++Frame;
        tick();
        CHECK(result.accepted==1 && space->claimant(ref.generation,input.cell,&claimant)==1 && claimant.id==ref.id);
        NativeSave::ModuleSnapshot occupied;
        CHECK(M::Capture(occupied.bytes) && M::Preflight(occupied.bytes,true));
        input.cell.layer=1;
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_REJECTED);
        input.cell.layer=0;
        CHECK(space->claimant(ref.generation,input.cell,&claimant)==1 && claimant.id==ref.id);
        input.command=TestFree;
        ++Frame;
        tick();
        CHECK(result.accepted==1 && space->claimant(ref.generation,input.cell,&claimant)==1 && !claimant.id);
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_REJECTED);
        YR_OccupancyV1 local{};
        CHECK(world->occupancy(ref.generation-1,input.cell,&local)==YR_SIM_DENIED);
        CHECK(world->occupancy(ref.generation,input.cell,&local)==1 && local.terrain_id==-1);
        CHECK(world->occupancy(ref.generation,{10,10,1},&local)==YR_SIM_BAD_ARGUMENT);
        tile.IsUnderBridge=true;
        CHECK(world->occupancy(ref.generation,{10,10,1},&local)==1 && local.bridge);
        {
            // A west-facing bridge affects its anchor and four adjacent cells.
            CellClass neighbors[4];
            CellClass* saved[4];
            constexpr int offsets[]={-3,-2,-1,1};
            for (int i=0;i<4;++i) {
                auto& entry=Map.Array[slot+offsets[i]];
                saved[i]=entry;
                neighbors[i].CellID=Cell(10+offsets[i],10);
                entry=&neighbors[i];
            }
            const bool visionary=player.IsVisionary;
            player.IsVisionary=true;
            auto& outer=neighbors[0];
            auto& edge=neighbors[1];
            outer.IsMapped=true;
            edge.IsVisible=edge.IsMapped=true;
            edge.GapsCoveringThisCell=2;
            edge.ShroudCounter=3;
            CHECK(!GameExtensions::Battle::CoverDisk(-1,10,2) &&
                !GameExtensions::Battle::CoverDisk(10,10,0) &&
                !GameExtensions::Battle::CoverDisk(10,10,41) && player.IsVisionary && edge.IsMapped);
            CHECK(GameExtensions::Battle::CoverDisk(10,10,2) && outer.IsMapped &&
                !edge.IsMapped && !edge.IsVisible && !edge.GapsCoveringThisCell &&
                edge.ShroudCounter==1 && !player.IsVisionary);
            CHECK(GameExtensions::Battle::CoverDisk(10,10,2) && edge.ShroudCounter==1);
            player.IsVisionary=visionary;
            // Sweep a turn from the anchor across two neighbors. A failed
            // replacement must leave every previous cell reserved.
            input.command=TestSweep;
            ++Frame; tick();
            CHECK(result.accepted==1);
            YR_WorldCellV1 left{9,10,0}, right{11,10,0};
            CHECK(space->claimant(ref.generation,left,&claimant)==1 && claimant.id==ref.id);
            CHECK(space->claimant(ref.generation,right,&claimant)==1 && claimant.id==ref.id);
            YR_WorldCellV1 turn[]{left,input.cell,right};
            YR_SweepV1 query{sizeof(query),3,ref,input.owner.id,input.type.index,turn};
            uint32_t at{};
            CHECK(space->check(&query,&at)==1 && at==UINT32_MAX);
            turn[2]=left;
            CHECK(space->check(&query,&at)==YR_SIM_BAD_ARGUMENT && at==2);
            turn[2]=right;
            Map.Array[slot+1]=nullptr;
            ++Frame; tick();
            Map.Array[slot+1]=&neighbors[3];
            CHECK(result.accepted==YR_SIM_REJECTED);
            CHECK(space->claimant(ref.generation,right,&claimant)==1 && claimant.id==ref.id);
            tile.Set_Under_Bridge(FACING_W,true);
            input.cell.layer=1;
            input.command=TestReserve;
            ++Frame;
            tick();
            CHECK(result.accepted==1 && space->claimant(ref.generation,input.cell,&claimant)==1 && claimant.id==ref.id);
            CHECK(space->claimant(ref.generation,left,&claimant)==1 && !claimant.id);
            CHECK(space->claimant(ref.generation,right,&claimant)==1 && !claimant.id);
            tile.Set_Under_Bridge(FACING_W,false);
            CHECK(!tile.IsBridgeTraversable && !tile.IsUnderBridge);
            tile.Set_Under_Bridge(FACING_W,true);
            CHECK(space->claimant(ref.generation,input.cell,&claimant)==1 && !claimant.id);
            tile.Set_Under_Bridge(FACING_W,false);
            for (int i=0;i<4;++i) Map.Array[slot+offsets[i]]=saved[i];
            input.cell.layer=0;
        }
        tile.IsUnderBridge=false;
        BuildingTypeClass site("A_SITE");
        const Cell shape[]={{0,0},{0,1},{1,1},REFRESH_EOL};
        const auto* original=site.OccupyList;
        site.OccupyList=shape;
        YR_OffsetV1 offsets[3]{};
        const YR_WorldTypeV1 key{ref.generation,YR_TECHNO_BUILDING,site.Fetch_Heap_ID()};
        CHECK(world->footprint(key,offsets,2)==YR_CELL_OVERFLOW);
        CHECK(world->footprint(key,offsets,3)==3 && offsets[1].x==0 && offsets[2].y==1);
        YR_FootprintRectV1 testRect{sizeof(testRect),0,key,10,10,11,10,1,1,0};
        int32_t intersects=-1;
        CHECK(space->struct_size>=offsetof(YR_SpaceV1,overlaps_rect)+sizeof(space->overlaps_rect) &&
            space->overlaps_rect && space->overlaps_rect(&testRect,&intersects)==1 && intersects==0);
        testRect.spacing=1;
        CHECK(space->overlaps_rect(&testRect,&intersects)==1 && intersects==1);
        testRect.spacing=0;
        testRect.y=11;
        CHECK(space->overlaps_rect(&testRect,&intersects)==1 && intersects==1);
        testRect.width=INT_MAX;
        CHECK(space->overlaps_rect(&testRect,&intersects)==YR_SIM_BAD_ARGUMENT && intersects==1);
        testRect.width=1;
        testRect.type.generation--;
        CHECK(space->overlaps_rect(&testRect,&intersects)==YR_SIM_DENIED && intersects==1);
        testRect.type=key;
        testRect.struct_size--;
        CHECK(space->overlaps_rect(&testRect,&intersects)==YR_SIM_BAD_ARGUMENT && intersects==1);
        const Cell single[]={{0,0},REFRESH_EOL};
        site.OccupyList=single;
        const bool bib=site.IsBibbed;
        site.IsBibbed=true;
        testRect.struct_size++;
        testRect.x=10;
        testRect.y=10+site.Height(false);
        CHECK(space->overlaps_rect(&testRect,&intersects)==1 && !intersects);
        testRect.include_bib=1;
        CHECK(space->overlaps_rect(&testRect,&intersects)==1 && intersects);
        site.IsBibbed=bib;
        site.OccupyList=original;
        BuildingClass building;
        building.Class=&site;
        building.House=&player;
        building.Strength=100;
        building.IsActive=true;
        building.IsInLimbo=false;
        auto siteRef=Make(building);
        CHECK(world->garrison(&siteRef,-1,&manifest)==1 && !manifest.count);
        {
            auto before=input;
            const auto bounds=Map.LocalRect;
            Map.LocalRect=Map.PlayRect;
            BuildingTypeClass kind("A_GARRISON"), upgraded("A_GARRISON2");
            {
                BuildingTypeClass bounded("A_SLOTS");
                CCINIClass layer;
                layer.Put_Int(bounded.Name(),"MaxNumberOccupants",10);
                CHECK(bounded.Read_INI(layer) && bounded.MaxNumberOccupants==10);
                ArtINI.Put_String(bounded.Graphic_Name(),"MuzzleFlash10","12,-5");
                layer.Put_Int(bounded.Name(),"MaxNumberOccupants",11);
                CHECK(bounded.Read_INI(layer) && bounded.MaxNumberOccupants==11);
                CHECK(bounded.Occupant_Muzzle(10)==Point2D(12,-5));
                CHECK(bounded.Occupant_Muzzle(11)==Point2D(0,0));
                layer.Put_Int(bounded.Name(),"MaxNumberOccupants",-1);
                CHECK(bounded.Read_INI(layer) && bounded.MaxNumberOccupants==11);
                layer.Put_Int(bounded.Name(),"MaxNumberOccupants",BuildingTypeClass::MaxGarrisonSlots+1);
                CHECK(bounded.Read_INI(layer) && bounded.MaxNumberOccupants==11);
                layer.Put_Int(bounded.Name(),"MaxNumberOccupants",10);
                CHECK(bounded.Read_INI(layer) && bounded.Occupant_Muzzle(10)==Point2D(0,0));
            }
            kind.MaxStrength=100;
            kind.CanBeOccupied=true;
            kind.MaxNumberOccupants=2;
            InfantryTypeClass guard("A_GUARD");
            guard.Occupier=true;
            GuardRoom fort;
            fort.Class=&kind;
            fort.House=&player;
            fort.Strength=100;
            fort.IsInLimbo=false;
            fort.IsActive=true;
            fort.ObjectClass::Set_Coord(Coord(tile.CellID));
            tile.OccupierPtr=&fort;
            GuardMember one,two;
            auto prepare=[&](GuardMember& m) {
                m.Class=&guard;
                m.House=&player;
                m.IsActive=true;
                m.IsInLimbo=false;
                m.Strength=50;
                m.ObjectClass::Set_Coord(Coord(tile.CellID));
            };
            prepare(one); prepare(two);
            const bool active=GameActive;
            GameActive=true; // Native Cell_Building only resolves during a live game.
            {
                Vehicle tank;
                tank.Class=&type;
                tank.House=&player;
                tank.Strength=50;
                tank.IsActive=true;
                tank.IsInLimbo=false;
                tank.ObjectClass::Set_Coord(Coord(tile.CellID));
                const auto size=kind.Size;
                kind.Bunker=true;
                kind.Size=BSIZE_22;
                CHECK(fort.Docking_Coord(&tank)!=fort.Center_Coord());
                kind.Size=BSIZE_11;
                CHECK(fort.Docking_Coord(&tank)==fort.Center_Coord());
                tank.Locomotion=new DriveLocomotionClass;
                CHECK(SUCCEEDED(tank.Locomotion->Link_To_Object(&tank)));
                fort.BunkerLinkedItem=&tank;
                fort.TankBunkerState=2;
                fort.UpdateBunker();
                CHECK(fort.TankBunkerState==4 && tank.Locomotion->Get_Track_Number()==-1 &&
                    tank.PrimaryFacing.Desired()==DirType(DIR_S));
                tank.BunkerLinkedItem=&fort;
                fort.TankBunkerState=6;
                ObjectLinks::Restoring(&fort);
                ObjectLinks::Restoring(&tank);
                CHECK(ObjectLinks::ValidateLoadedOwners());
                tank.BunkerLinkedItem=nullptr;
                CHECK(!ObjectLinks::ValidateLoadedOwners());
                tank.BunkerLinkedItem=&fort;
                fort.TankBunkerState=4;
                CHECK(!ObjectLinks::ValidateLoadedOwners());
                fort.TankBunkerState=6;
                CHECK(SUCCEEDED(Swizzler.ResolveChecked(ObjectLinks::ValidateLoadedOwners)));
                tank.Locomotion=nullptr;
                CHECK(tank.Do_MISSION_UNLOAD()==1 && tank.BunkerLinkedItem==&fort &&
                    fort.BunkerLinkedItem==&tank && fort.TankBunkerState==6);
                fort.UnloadBunker();
                CHECK(!fort.BunkerLinkedItem && !tank.BunkerLinkedItem && !fort.TankBunkerState);
                auto* oldMap=TacticalMap;
                {
                    auto display=std::make_unique<Tactical>();
                    CellClass outside;
                    outside.CellID=Cell(11,10);
                    outside.Land=LAND_CLEAR;
                    auto* prior=Map.Array[slot+1];
                    Map.Array[slot+1]=&outside;
                    const auto flag=tile.Flag.Composite;
                    tile.Flag.Occupy.Building=true;
                    const auto cost=Ground[LAND_CLEAR].Cost[SPEED_TRACK];
                    Ground[LAND_CLEAR].Cost[SPEED_TRACK]=1;
                    const auto speed=type.Speed;
                    const auto zone=type.MZone;
                    type.Speed=SPEED_TRACK;
                    type.MZone=MZONE_NORMAL;
                    tank.Locomotion=new DriveLocomotionClass;
                    CHECK(SUCCEEDED(tank.Locomotion->Link_To_Object(&tank)));
                    tank.CurrentMission=MISSION_UNLOAD;
                    tank.MissionQueue=MISSION_NONE;
                    tank.BunkerLinkedItem=&fort;
                    fort.BunkerLinkedItem=&tank;
                    fort.TankBunkerState=6;
                    CHECK(tank.Do_MISSION_UNLOAD()==1 && !tank.BunkerLinkedItem && !fort.BunkerLinkedItem &&
                        !fort.TankBunkerState && tank.NavCom==&outside && tank.MissionQueue==MISSION_MOVE &&
                        tank.Locomotion->Get_Track_Number()==-1);
                    tank.NavCom=nullptr;
                    type.Speed=speed;
                    type.MZone=zone;
                    Ground[LAND_CLEAR].Cost[SPEED_TRACK]=cost;
                    tile.Flag.Composite=flag;
                    Map.Array[slot+1]=prior;
                }
                TacticalMap=oldMap;
                kind.Size=size;
                kind.Bunker=false;
            }
            input.actor=Make(fort);
            input.owner.id=player.Fetch_ID();
            input.scene.id=player.Fetch_ID();
            input.rider=Make(one);
            const int beforeGarrison=Logic.Count();
            CHECK(!Rule->UpdateOccupiers && !Rule->UpdatePassengers && !Rule->UpdateParasites);
            Rule->UpdateOccupiers=true;
            input.command=TestGarrison;
            ++input.scene.id;
            ++Frame; tick();
            CHECK(result.accepted==YR_SIM_EXPIRED && !fort.Occupants.Count());
            CHECK(Logic.Count()==beforeGarrison && !one.IsSubmittedToLayer);
            --input.scene.id;
            ++Frame; tick();
            CHECK(result.accepted==1 && fort.Occupants.Count()==1 && one.IsInLimbo);
            input.rider=Make(two);
            ++Frame; tick();
            CHECK(result.accepted==1 && fort.Occupants.Count()==2 && two.IsInLimbo);
            CHECK(one.HiddenTick==TechnoClass::HiddenRole::Occupier && !one.Hidden_Fire_Blocked() &&
                two.IsSubmittedToLayer && Logic.Count()==beforeGarrison+2);
            fort.FiringOccupantIndex=1;
            ObjectLinks::Restoring(&fort);
            CHECK(ObjectLinks::ValidateLoadedOwners());
            fort.FiringOccupantIndex=2;
            CHECK(!ObjectLinks::ValidateLoadedOwners());
            fort.FiringOccupantIndex=1;
            CHECK(fort.Occupants.Replace(1,&one) && !ObjectLinks::ValidateLoadedOwners());
            CHECK(fort.Occupants.Replace(1,&two) && SUCCEEDED(Swizzler.ResolveChecked(ObjectLinks::ValidateLoadedOwners)));
            const auto occupied=input;
            upgraded.MaxStrength=200;
            upgraded.CanBeOccupied=true;
            upgraded.MaxNumberOccupants=1;
            input.command=TestConvert;
            input.type={input.actor.generation,YR_TECHNO_BUILDING,upgraded.Fetch_Heap_ID()};
            auto rejected=[&]() {
                ++Frame; tick();
                CHECK(result.accepted==YR_SIM_REJECTED && fort.Class==&kind && fort.Strength==100 &&
                    fort.Occupants.Count()==2 && fort.Occupants[0]==&one && fort.Occupants[1]==&two &&
                    fort.FiringOccupantIndex==1);
            };
            rejected();
            upgraded.MaxNumberOccupants=2;
            fort.Contested=true;
            rejected();
            fort.Contested=false;
            two.House=nullptr;
            rejected();
            two.House=&player;
            upgraded.CanOccupyFire=!kind.CanOccupyFire;
            rejected();
            upgraded.CanOccupyFire=kind.CanOccupyFire;
            ++Frame; tick();
            CHECK(result.accepted==1 && fort.Class==&upgraded && fort.Strength==200 &&
                result.ref.id==occupied.actor.id && result.ref.registration==occupied.actor.registration);
            CHECK(fort.Occupants.Count()==2 && fort.Occupants[0]==&one && fort.Occupants[1]==&two &&
                fort.FiringOccupantIndex==1 && one.IsInLimbo && two.IsInLimbo && tile.OccupierPtr==&fort);
            input=occupied;
            input.command=TestEvacuate;
            input.rider=Make(one);
            place=false;
            ++Frame; tick();
            CHECK(result.accepted==YR_SIM_REJECTED && fort.Occupants.Count()==2 &&
                fort.Occupants[0]==&one && fort.FiringOccupantIndex==1);
            CHECK(one.HiddenTick==TechnoClass::HiddenRole::Occupier && Logic.Count()==beforeGarrison+2);
            place=true;
            ++Frame; tick();
            CHECK(result.accepted==1 && !one.IsInLimbo && fort.Occupants.Count()==1 &&
                fort.Occupants[0]==&two && !fort.FiringOccupantIndex);
            input.rider=Make(two);
            ++Frame; tick();
            CHECK(result.accepted==1 && !fort.Occupants.Count() && !two.IsInLimbo);
            CHECK(one.HiddenTick==TechnoClass::HiddenRole::None && two.HiddenTick==TechnoClass::HiddenRole::None);
            Logic.Remove(&one);
            Logic.Remove(&two);
            CHECK(Logic.Count()==beforeGarrison);
            Rule->UpdateOccupiers=false;
            CHECK(fort.Occupants.Add(&one) && fort.Occupants.Add(&two));
            fort.FiringOccupantIndex=1;
            fort.Contested=true;
            fort.ContestDelay=9;
            fort.Detach(&one,true);
            CHECK(fort.Occupants.Count()==1 && fort.Occupants[0]==&two &&
                !fort.FiringOccupantIndex && !fort.Contested && !fort.ContestDelay);
            fort.Detach(&two,true);
            CHECK(!fort.Occupants.Count());
            tile.OccupierPtr=nullptr;
            GameActive=active;
            Map.LocalRect=bounds;
            input=before;
        }
        tile.OccupierPtr=&building;
        YR_SpatialHitV1 hit{};
        CHECK(space->range(ref.generation,input.cell,0,&hit,1)==1 && hit.object.id==siteRef.id);
        CHECK(space->range(ref.generation,input.cell,YR_SPACE_RADIUS+1,&hit,1)==YR_SIM_BAD_ARGUMENT);
        YR_SweepV1 sweep{sizeof(sweep),1,ref,input.owner.id,input.type.index,&input.cell};
        uint32_t blocked=1;
        CHECK(space->check(&sweep,&blocked)==YR_SIM_REJECTED && !blocked);
        CHECK(world->occupancy(ref.generation,input.cell,&local)==1 && local.building.id==building.Fetch_ID());
        BuildingTypeClass nextSite("A_NEXT_SITE");
        site.MaxStrength=200;
        nextSite.MaxStrength=150;
        const auto originalInput=input;
        input.command=TestConvert;
        input.actor=siteRef;
        input.type={siteRef.generation,YR_TECHNO_BUILDING,nextSite.Fetch_Heap_ID()};
        nextSite.IsWall=true;
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_REJECTED && building.Class==&site && building.Strength==100);
        nextSite.IsWall=false;
        ++Frame;
        tick();
        CHECK(result.accepted==1 && building.Class==&nextSite && building.Strength==75);
        CHECK(result.ref.id==siteRef.id && result.ref.registration==siteRef.registration);
        CHECK(world->occupancy(ref.generation,input.cell,&local)==1 && local.building.id==siteRef.id);
        input=originalInput;
        tile.OccupierPtr=nullptr;
        building.IsInLimbo=true;
        building.Class=nullptr;
        building.House=nullptr;
        CHECK(world->occupancy(ref.generation,input.cell,&local)==1 && !local.building.id);
        Product product;
        input.command=TestSpawn;
        input.type.index=product.Fetch_Heap_ID();
        place=false;
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_REJECTED && deleted==1);
        place=true;
        ++Frame;
        tick();
        CHECK(result.accepted==1 && placedFacing==64 && result.ref.registration);
        auto* created=TargetTracker.Find_Index(result.ref.id);
        CHECK(created && created->Data);
        auto productRef=result.ref;
        static_cast<Vehicle*>(created->Data)->Delete_Me();
        CHECK(deleted==2 && world->manifest(&productRef,-1,&manifest)==YR_SIM_EXPIRED);
        input.command=TestShortPlace;
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_BAD_ARGUMENT && deleted==2);
        input.command=TestPlace;
        product.MaxStrength=41;
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_BAD_ARGUMENT && deleted==2);
        product.MaxStrength=64;
        input.cell.layer=1;
        tile.IsUnderBridge=true;
        tile.IsBridgeTraversable=false;
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_REJECTED && deleted==2);
        tile.IsBridgeTraversable=true;
        ++Frame;
        tick();
        CHECK(result.accepted==1 && placedFacing==233);
        const auto center=tile.Center_Coord();
        CHECK(placedCoord.X==center.X+37 && placedCoord.Y==center.Y-28 &&
            placedCoord.Z==center.Z+BRIDGE_CELL_HEIGHT*LEVEL_LEPTON_H);
        created=TargetTracker.Find_Index(result.ref.id);
        CHECK(created && created->Data);
        const auto* placed=static_cast<Vehicle*>(created->Data);
        CHECK(placed->Strength==42 && placed->IsOnBridge);
        static_cast<Vehicle*>(created->Data)->Delete_Me();
        CHECK(deleted==3);
        tile.IsUnderBridge=tile.IsBridgeTraversable=false;
        input.cell.layer=0;
        input.command=TestSpawn;
        {
            auto saved=input;
            PlacementType<BuildingTypeClass,BuildingClass> factory("A_FACTORY");
            PlacementType<AircraftTypeClass,AircraftClass> aircraft("A_JET");
            PlacementType<InfantryTypeClass,InfantryClass> soldier("A_SOLDIER");
            auto exercise=[&](auto& kind,int32_t tag) {
                input.type={ref.generation,tag,kind.Fetch_Heap_ID()};
                int before=deleted;
                ++input.owner.id;
                ++Frame; tick();
                CHECK(result.accepted==YR_SIM_EXPIRED && deleted==before);
                --input.owner.id;
                if (tag==YR_TECHNO_BUILDING) {
                    kind.legal=false;
                    ++Frame; tick();
                    CHECK(result.accepted==YR_SIM_REJECTED && deleted==before);
                    kind.legal=true;
                    input.command=TestPlace;
                    ++Frame; tick();
                    CHECK(result.accepted==YR_SIM_REJECTED && deleted==before);
                    input.command=TestSpawn;
                }
                kind.wrong=&enemy;
                ++Frame; tick();
                CHECK(result.accepted==YR_SIM_REJECTED && deleted==before+1);
                kind.wrong=nullptr;
                place=false;
                ++Frame; tick();
                CHECK(result.accepted==YR_SIM_REJECTED && deleted==before+2);
                place=true;
                ++Frame; tick();
                CHECK(result.accepted==1 && result.ref.registration && placedFacing==64);
                auto* live=TargetTracker.Find_Index(result.ref.id);
                CHECK(live && live->Data);
                auto* obj=static_cast<TechnoClass*>(live->Data);
                CHECK(obj->House==&player && obj->Techno_Type_Class()==&kind && !obj->IsInLimbo);
                obj->Delete_Me();
                CHECK(deleted==before+3 && world->manifest(&result.ref,-1,&manifest)==YR_SIM_EXPIRED);
            };
            const Cell footprint[]={{0,0},REFRESH_EOL};
            const Cell offMap[]={{0,0},{-11,0},REFRESH_EOL};
            const auto* previous=factory.OccupyList;
            factory.OccupyList=offMap;
            factory.IsCanPlaceAnywhere=true;
            input.type={ref.generation,YR_TECHNO_BUILDING,factory.Fetch_Heap_ID()};
            ++Frame; tick();
            CHECK(result.accepted==YR_SIM_REJECTED && deleted==3);
            factory.OccupyList=footprint;
            factory.IsCanPlaceAnywhere=false;
            exercise(factory,YR_TECHNO_BUILDING);
            factory.OccupyList=previous;
            exercise(aircraft,YR_TECHNO_AIRCRAFT);
            exercise(soldier,YR_TECHNO_INFANTRY);
            {
                YR_PlacementV1 wreck{sizeof(wreck),123,{ref.generation,YR_TECHNO_UNIT,product.Fetch_Heap_ID()},
                    {ref.generation,player.Fetch_Heap_ID(),player.Fetch_ID()},input.cell,7,-9,31};
                auto out=ref;
                auto drop=[&] { return GameExtensions::Modules::PlaceWreck(wreck,&out); };
                const int prior=deleted;
                const bool previousPlace=place;
                ++wreck.owner.id;
                CHECK(drop()==YR_SIM_EXPIRED && !out.registration && deleted==prior);
                --wreck.owner.id;
                for (int health : {0,-7}) {
                    wreck.strength=health;
                    CHECK(drop()==1 && out.registration);
                    auto* deadNode=TargetTracker.Find_Index(out.id);
                    CHECK(deadNode && deadNode->Registration==out.registration);
                    auto* deadWreck=static_cast<TechnoClass*>(deadNode->Data);
                    CHECK(deadWreck->Strength==health && deadWreck->EstimatedHealth==health);
                    CHECK(world->manifest(&out,-1,&manifest)==YR_SIM_EXPIRED);
                    deadWreck->Delete_Me();
                }
                const int healthDeleted=deleted;
                wreck.strength=31;
                place=false;
                CHECK(drop()==YR_SIM_REJECTED && !out.registration && deleted==healthDeleted+1);
                place=true;
                CHECK(drop()==1 && out.registration && placedFacing==123);
                auto* node=TargetTracker.Find_Index(out.id);
                CHECK(node && node->Data && node->Registration==out.registration);
                auto* placedUnit=static_cast<Vehicle*>(node->Data);
                CHECK(placedUnit->Strength==31 && placedUnit->House==&player && placedUnit->Class==&product);
                placedUnit->Delete_Me();
                CHECK(world->manifest(&out,-1,&manifest)==YR_SIM_EXPIRED);
                // Live firestorm/ToOverlay buildings retain a reference;
                // native upgrade/wall success consumes it. Exercise identity
                // expiry without touching freed storage after Unlimbo.
                wreck.type={ref.generation,YR_TECHNO_BUILDING,factory.Fetch_Heap_ID()};
                wreck.offset_x=wreck.offset_y=0;
                factory.OccupyList=footprint;
                factory.IsFirestormWall=true;
                CHECK(drop()==1 && out.registration);
                static_cast<TechnoClass*>(TargetTracker.Find_Index(out.id)->Data)->Delete_Me();
                factory.IsFirestormWall=false;
                OverlayTypeClass wreckWall("A_WRECK_WALL");
                wreckWall.IsWall=true;
                factory.ToOverlay=&wreckWall;
                CHECK(drop()==1 && out.registration);
                static_cast<TechnoClass*>(TargetTracker.Find_Index(out.id)->Data)->Delete_Me();
                factory.IsWall=true;
                factory.consume=true;
                CHECK(drop()==1 && !out.registration);
                factory.consume=false;
                factory.IsWall=false;
                factory.ToOverlay=nullptr;
                factory.PowersUpBuilding[0]='X';
                factory.PowersUpBuilding[1]=0;
                factory.consume=true;
                CHECK(drop()==1 && !out.registration);
                place=false;
                CHECK(drop()==YR_SIM_REJECTED && !out.registration);
                factory.consume=false;
                factory.PowersUpBuilding[0]=0;
                factory.OccupyList=previous;
                place=previousPlace;
            }
            {
                struct Expiring final : AnimClass {
                    int removed{};
                    void Delete_Me() override { ++removed; IsActive=false; IsInLimbo=true; }
                    ~Expiring() override { Owner=nullptr; Type=nullptr; IsInLimbo=true; }
                };
                AnimTypeClass effect("A_EXPIRY");
                effect.End=effect.LoopEnd=2;
                effect.LoopStart=effect.Start=0;
                effect.MakeInfantry=-1;
                auto request=input;
                request.command=TestExpiry;
                request.scene.id=effect.Fetch_Heap_ID();
                request.type={ref.generation,YR_TECHNO_UNIT,product.Fetch_Heap_ID()};
                request.owner={ref.generation,player.Fetch_Heap_ID(),player.Fetch_ID()};
                api->set(&request);
                CHECK(api->read(&result) && !result.errors && M::animationPlacementActive);
                const int initial=result.expiryCalls, prior=deleted;
                const bool previousPlace=place;
                auto finish=[&](bool cancel,int loops) {
                    Expiring anim;
                    anim.Type=&effect;
                    anim.Owner=&player;
                    anim.IsInert=anim.IsInLimbo=anim.SkipProcessOnce=false;
                    anim.IsActive=true;
                    anim.PositionCoord=tile.Center_Coord();
                    anim.RemainingIterations=loops;
                    anim.UnableToContinue=cancel;
                    for (int i=0;i<loops && anim.IsActive;++i) {
                        anim.Animation.Set_Stage(1);
                        anim.Animation.Set_Rate(0);
                        anim.Animation.Just_Set_Rate(1);
                        anim.AI();
                        if (i+1<loops) CHECK(!anim.removed && anim.RemainingIterations==loops-1);
                    }
                    CHECK(anim.removed==1 && api->read(&result) && !result.errors);
                };
                finish(true,1);
                CHECK(result.expiryCalls==initial && deleted==prior);
                place=false;
                finish(false,1);
                CHECK(result.expiryCalls==initial+1 && result.accepted==YR_SIM_REJECTED && !result.ref.registration && deleted==prior+1);
                place=true;
                finish(false,2);
                CHECK(result.expiryCalls==initial+2 && result.accepted==1 && result.ref.registration && placedFacing==192);
                auto* made=TargetTracker.Find_Index(result.ref.id);
                CHECK(made && made->Data);
                if (made && made->Data) {
                    auto* actor=static_cast<Vehicle*>(made->Data);
                    CHECK(actor->House==&player && actor->Strength==29 && actor->Class==&product);
                    actor->Delete_Me();
                }
                ++request.type.generation;
                api->set(&request);
                finish(false,1);
                CHECK(result.expiryCalls==initial+3 && result.accepted==YR_SIM_EXPIRED && !result.ref.registration && deleted==prior+2);
                place=previousPlace;
                api->set(&input);
            }
            const bool started=enemy.IsStarted;
            enemy.IsStarted=true;
            factory.BuildCat=5;
            factory.OccupyList=footprint;
            input.owner={ref.generation,enemy.Fetch_Heap_ID(),enemy.Fetch_ID()};
            input.type={ref.generation,YR_TECHNO_BUILDING,factory.Fetch_Heap_ID()};
            auto order=[&](unsigned command,int product=0) {
                input.command=command;
                input.rider.id=product;
                ++Frame; tick();
                return result.accepted;
            };
            CHECK(M::Actions()->build_order(0,nullptr,nullptr)==YR_SIM_DENIED);
            CHECK(order(TestBuildQuery)==1 && result.value==YR_BUILD_EMPTY);
            factory.IsUnbuildable=true;
            CHECK(order(TestBuildBegin)==YR_SIM_REJECTED);
            factory.IsUnbuildable=false;
            factory.Level=0;
            factory.Cost=100;
            factory.BuildLimit=10;
            PlacementActor<BuildingClass> yard;
            yard.House=&enemy;
            yard.Class=&factory;
            yard.Strength=50;
            yard.IsActive=true;
            yard.IsInLimbo=false;
            factory.yard=&yard;
            CHECK(order(TestBuildBegin)==1 && result.value==YR_BUILD_ACTIVE);
            auto* lane=ProductionIndex::Independent(enemy);
            CHECK(lane && lane->Get_Object());
            if (!lane || !lane->Get_Object()) return 1;
            CHECK(order(TestBuildPause,result.ref.id)==1);
            auto* primary=enemy.Primary_ForDefenses;
            const int product=lane->Get_Object()->Fetch_ID();
            CHECK(order(TestBuildQuery)==1 && result.value==YR_BUILD_PAUSED && result.ref.id==product);
            CHECK(order(TestBuildCancel,product+1)==YR_SIM_EXPIRED);
            CHECK(order(TestBuildBegin)==YR_SIM_REJECTED);
            lane->ModuleProvider++;
            CHECK(order(TestBuildQuery)==YR_SIM_DENIED);
            lane->ModuleProvider--;
            CHECK(order(TestBuildResume,product)==1 && result.value==YR_BUILD_ACTIVE);
            CHECK(order(TestBuildPause,product)==1 && result.value==YR_BUILD_PAUSED);
            CHECK(order(TestBuildPause,product)==YR_SIM_REJECTED);
            CHECK(order(TestBuildPlace,product)==YR_SIM_REJECTED);
            IStream* stream{};
            CHECK(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)));
            auto* object=lane->Get_Object();
            SwizzleID hid{},oid{};
            CHECK(SUCCEEDED(Swizzler.Fetch_Swizzle_ID(&enemy,&hid)) &&
                SUCCEEDED(Swizzler.Fetch_Swizzle_ID(object,&oid)));
            CHECK(SUCCEEDED(lane->Save(stream,FALSE)) && SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)));
            lane->ModuleProvider=1;
            CHECK(SUCCEEDED(lane->Load(stream)));
            stream->Release();
            CHECK(SUCCEEDED(Swizzler.Here_I_Am(hid,&enemy)) &&
                SUCCEEDED(Swizzler.Here_I_Am(oid,static_cast<BuildingClass*>(object))) &&
                SUCCEEDED(Swizzler.Reset()));
            CHECK(lane->Get_Object()==object && lane->Get_House()==&enemy && lane->ModuleProvider==0x414141);
            ProductionIndex::Rebuild();
            CHECK(ProductionIndex::Independent(enemy)==lane);
            CHECK(ProductionIndex::ValidateIndependent([](uint64_t key){return key==0x414141;}));
            CHECK(!ProductionIndex::ValidateIndependent([](uint64_t){return false;}));
            CHECK(order(TestBuildCancel,product)==1 && result.value==YR_BUILD_EMPTY);
            CHECK(!ProductionIndex::Independent(enemy) && primary==enemy.Primary_ForDefenses);
            CHECK(order(TestBuildQuery,product)==YR_SIM_EXPIRED);
            auto* ready=static_cast<BuildingClass*>(factory.Create_One_Of(&enemy));
            lane=new FactoryClass;
            lane->ModuleProvider=0x414141;
            lane->Set(*ready);
            CHECK(ProductionIndex::BindIndependent(*lane));
            const int finished=ready->Fetch_ID();
            CHECK(order(TestBuildQuery)==1 && result.value==YR_BUILD_READY);
            CHECK(order(TestBuildPause,finished)==YR_SIM_REJECTED);
            place=false;
            CHECK(order(TestBuildPlace,finished)==YR_SIM_REJECTED && ready->IsInLimbo &&
                ProductionIndex::Independent(enemy)==lane);
            place=true;
            CHECK(order(TestBuildPlace,finished)==1 && result.value==YR_BUILD_PLACED &&
                result.ref.id==finished && !ready->IsInLimbo);
            CHECK(!ProductionIndex::Independent(enemy) && primary==enemy.Primary_ForDefenses);
            if (ProductionIndex::Independent(enemy)) ProductionIndex::CancelIndependent(enemy);
            else ready->Delete_Me();
            CHECK(order(TestBuildQuery)==1 && result.value==YR_BUILD_EMPTY);
            CHECK(order(TestBuildBegin)==1);
            ProductionIndex::StopIndependent();
            CHECK(!ProductionIndex::Independent(enemy) && primary==enemy.Primary_ForDefenses);
            enemy.IsStarted=started;
            factory.OccupyList=previous;
            input=saved;
        }
        Vehicle rider;
        rider.Class=&type;
        rider.House=&player;
        rider.Strength=20;
        rider.IsActive=true;
        rider.IsInLimbo=false;
        actor.ObjectClass::Set_Coord(Coord(tile.CellID));
        rider.ObjectClass::Set_Coord(Coord(tile.CellID));
        YR_MobileSlotV1 mobile{sizeof(mobile)};
        CHECK(space->mobile(ref.generation,-1,&mobile)==1 && mobile.total==Feet.Count() && !mobile.object.registration);
        const int mobileIndex=mobile.total-1;
        CHECK(space->mobile(ref.generation,mobileIndex,&mobile)==1 && mobile.object.id==rider.Fetch_ID());
        CHECK(mobile.owner.id==player.Fetch_ID() && mobile.type==type.Fetch_Heap_ID() && mobile.x==rider.Get_Coord().X);
        {
            IStreamPtr teams,scripts;
            CHECK(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&teams)));
            CHECK(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&scripts)));
            int teamId{},scriptId{};
            const int frame=Frame;
            {
                ScriptClass script;
                TeamClass team(nullptr,nullptr);
                team.Script=&script;
                rider.Team=&team;
                teamId=team.Fetch_ID();
                CHECK(teamId>0 && script.Fetch_ID()>0 && script.Fetch_ID()!=teamId);
                CHECK(space->mobile(ref.generation,mobileIndex,&mobile)==1 && mobile.team==teamId &&
                    (mobile.flags&YR_MOBILE_TEAM));
                const int prior=script.Fetch_ID();
                script.Switch_Type(nullptr,-1);
                scriptId=script.Fetch_ID();
                CHECK(scriptId>0 && scriptId!=prior && team.Fetch_ID()==teamId);
                CHECK(SUCCEEDED(team.Save(teams,FALSE)) && SUCCEEDED(script.Save(scripts,FALSE)));
                rider.Team=nullptr;
                team.Script=nullptr;
            }
            CHECK(space->mobile(ref.generation,mobileIndex,&mobile)==1 && !(mobile.flags&YR_MOBILE_TEAM));
            ScriptClass next;
            TeamClass replacement(nullptr,nullptr);
            rider.Team=&replacement;
            CHECK(Frame==frame && space->mobile(ref.generation,mobileIndex,&mobile)==1 &&
                mobile.team>0 && mobile.team!=teamId && next.Fetch_ID()!=scriptId);
            rider.Team=nullptr;
            LARGE_INTEGER beginning{};
            CHECK(SUCCEEDED(teams->Seek(beginning,STREAM_SEEK_SET,nullptr)) &&
                SUCCEEDED(scripts->Seek(beginning,STREAM_SEEK_SET,nullptr)));
            const int serial=Scen->UniqueID;
            CHECK(SUCCEEDED(replacement.Load(teams)) && SUCCEEDED(next.Load(scripts)));
            CHECK(SUCCEEDED(Swizzler.Reset()));
            CHECK(replacement.Script==&next && replacement.Fetch_ID()==teamId &&
                next.Fetch_ID()==scriptId && Scen->UniqueID==serial);
            replacement.Script=nullptr;
        }
        CHECK(space->mobile(ref.generation-1,mobileIndex,&mobile)==YR_SIM_DENIED && mobile.object.id==rider.Fetch_ID());
        --mobile.struct_size;
        CHECK(space->mobile(ref.generation,mobileIndex,&mobile)==YR_SIM_BAD_ARGUMENT && mobile.object.id==rider.Fetch_ID());
        ++mobile.struct_size;
        CHECK(space->mobile(ref.generation,-2,&mobile)==YR_SIM_BAD_ARGUMENT);
        CHECK(space->mobile(ref.generation,mobile.total,&mobile)==1 && !mobile.object.registration);
        rider.TarCom=&actor;
        rider.ShouldEnterAbsorber=true;
        CHECK(space->mobile(ref.generation,mobileIndex,&mobile)==1 && mobile.target.id==actor.Fetch_ID() &&
            (mobile.flags&YR_MOBILE_HAS_TARGET) && (mobile.flags&YR_MOBILE_ENTER_ABSORBER));
        rider.TarCom=nullptr;
        rider.ShouldEnterAbsorber=false;
        input.command=TestMobile;
        ++Frame;
        tick();
        CHECK(result.accepted==1 && result.ref.id==rider.Fetch_ID());
        YR_SpatialHitV1 sky[2]{};
        actor.flying=rider.flying=true;
        AircraftTracker.Add(&rider);
        AircraftTracker.Add(&actor);
        AircraftTracker.Add(&actor);
        CHECK(space->air_range(ref.generation,input.cell,0,sky,1)==YR_CELL_OVERFLOW);
        CHECK(space->air_range(ref.generation,input.cell,0,sky,2)==2 && sky[0].object.id<sky[1].object.id);
        CHECK(space->air_range(ref.generation,{10,10,1},0,sky,2)==YR_SIM_BAD_ARGUMENT);
        CHECK(space->air_range(ref.generation-1,input.cell,0,sky,2)==YR_SIM_DENIED);
        actor.flying=false;
        CHECK(space->air_range(ref.generation,input.cell,1,sky,2)==1 && sky[0].object.id==rider.Fetch_ID());
        rider.House=&enemy;
        CHECK(space->mobile(ref.generation,mobileIndex,&mobile)==1 && mobile.owner.id==enemy.Fetch_ID() &&
            !mobile.target.registration && !(mobile.flags&YR_MOBILE_HAS_TARGET));
        CHECK(space->air_range(ref.generation,input.cell,1,sky,2)==1 && sky[0].owner==enemy.Fetch_ID());
        rider.House=&player;
        AircraftTracker.Remove(&rider);
        AircraftTracker.Remove(&actor);
        rider.flying=false;
        CHECK(!space->air_range(ref.generation,input.cell,0,sky,2));
        other.IsSimpleDeployer=true;
        input.type.index=other.Fetch_Heap_ID();
        M::Rates(actor,YR_RATE_IDLE,low,high);
        CHECK(low==25 && high==88.5);
        const auto priorLocomotor=actor.Locomotion;
        auto track=[&](ILocomotion* locomotor) {
            actor.Locomotion=locomotor;
            CHECK(SUCCEEDED(locomotor->Link_To_Object(&actor)));
            input.command=TestBadTrack;
            ++Frame;
            tick();
            CHECK(result.accepted==YR_SIM_BAD_ARGUMENT && locomotor->Get_Track_Number()==-1);
            input.command=TestResetTrack;
            ++Frame;
            tick();
            CHECK(result.accepted==1 && locomotor->Get_Track_Number()==-1);
            input.command=TestTrack;
            ++Frame;
            tick();
            CHECK(result.accepted==1 && locomotor->Get_Track_Number()==0);
            const Coord heading=locomotor->Head_To_Coord();
            CHECK(heading.X==center.X+16 && heading.Y==center.Y-32);
            ++Frame;
            tick();
            CHECK(result.accepted==YR_SIM_REJECTED && locomotor->Get_Track_Number()==0);
            actor.Locomotion=priorLocomotor;
        };
        track(new DriveLocomotionClass);
        track(new ShipLocomotionClass);
        {
            auto* tunnel=new TunnelLocomotionClass;
            actor.Locomotion=tunnel;
            CHECK(SUCCEEDED(tunnel->Link_To_Object(&actor)));
            const Coord start=actor.PositionCoord;
            tunnel->Move_To(Coord(start.X+4*CELL_LEPTON,start.Y,start.Z));
            tunnel->ProcessDigging();
            Coord moved=actor.PositionCoord;
            CHECK(moved.X-start.X==41 && moved.Y==start.Y);
            const auto oldBias=actor.SpeedBias;
            const auto oldSpeed=country.SpeedUnitsMult;
            const auto oldEffect=actor.Effects.Speed;
            const auto oldMax=other.MaxSpeed;
            actor.SpeedBias=0.5;
            country.SpeedUnitsMult=1.5;
            actor.Effects.Speed=0.5;
            tunnel->ProcessDigging();
            moved=actor.PositionCoord;
            CHECK(moved.X-start.X==41+15 && other.MaxSpeed==oldMax);
            actor.SpeedBias=0;
            tunnel->ProcessDigging();
            CHECK(actor.PositionCoord==moved);
            actor.SpeedBias=0.5;
            actor.PositionCoord=Coord(start.X,start.Y,-200);
            tunnel->ProcessDugIn();
            CHECK(actor.Center_Coord().Z==-211);
            tunnel->ProcessPreDigOut();
            CHECK(actor.Center_Coord().Z==-202);
            actor.SpeedBias=oldBias;
            country.SpeedUnitsMult=oldSpeed;
            actor.Effects.Speed=oldEffect;
            actor.PositionCoord=Coord(start.X,start.Y,-440);
            tunnel->ProcessDugIn();
            moved=actor.PositionCoord;
            CHECK(moved.Z==-451);
            actor.PositionCoord=start;
            actor.Locomotion=priorLocomotor;
            CHECK(M::Parameter(actor,YR_PARAM_TUNNEL_DISTANCE,12,0,INT_MAX)==6);
            CHECK(M::Parameter(actor,YR_PARAM_TUNNEL_PATH,15,0,INT_MAX)==9);
            CHECK(M::Parameter(actor,YR_PARAM_DIG_START_TICKS,12,0,INT_MAX)==7);
            CHECK(M::Parameter(actor,YR_PARAM_DIG_END_TICKS,12,0,INT_MAX)==11);
            CHECK(M::Parameter(actor,YR_PARAM_DIG_UP,19,1,32768)==19);
            CHECK(M::WarpDelay(actor,59)==4 && M::WarpDelay(actor,60)==20);
            {
                AnimTypeClass sample("A_WARP");
                CHECK(M::WarpEffect(actor,YR_WARP_OUT,59).animation==-1);
                CHECK(M::WarpEffect(actor,YR_WARP_OUT,60).animation==0);
                CHECK(M::WarpEffect(actor,YR_WARP_IN,59).animation==0);
                CHECK(M::WarpEffect(actor,YR_WARP_IN,60).animation==-1);
                BulletTypeClass projectile("A_WARP_BULLET");
                WarheadTypeClass warhead("A_WARP_WH");
                WeaponTypeClass weapon("A_WARP_WEAPON");
                weapon.Bullet=&projectile;
                weapon.WarheadPtr=nullptr;
                CHECK(M::WarpEffect(actor,YR_WARP_IN,513).weapon==-1);
                weapon.WarheadPtr=&warhead;
                const auto armed=M::WarpEffect(actor,YR_WARP_IN,513);
                CHECK(armed.weapon==0 && armed.flags==YR_WARP_DAMAGE_CELLS);
                CHECK(M::WarpEffect(actor,YR_SHIFT_OUT).animation==-1);
                AnimTypeClass secondAnim("A_WARP_TWO");
                auto expected=Scen->RandomNumber;
                const int picked=expected(0,1);
                CHECK(M::WarpEffect(actor,YR_SHIFT_IN).animation==picked);
                CHECK(Scen->RandomNumber(0,65535)==expected(0,65535));
                CHECK(M::WarpEffect(actor,YR_WARP_AWAY).animation==-1);
                CHECK(M::Parameter(actor,YR_PARAM_WARP_CLEAR_TICKS,1,0,INT_MAX)==12);
                CHECK(M::Parameter(actor,YR_PARAM_WARP_SPHERE_TICKS,1,0,INT_MAX)==22);
            }
            bool applied=false;
            CHECK(M::Parameter(actor,YR_PARAM_PRONE_CRAWL,13,0,INT_MAX,&applied)==13 && applied);
            CHECK(M::Parameter(actor,YR_PARAM_PRONE_STILL,13,0,INT_MAX,&applied)==13 && !applied);
        }
        {
            CHECK(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
            DWORD cookie{};
            CHECK(SUCCEEDED(CoRegisterClassObject(CLSID_BulletClass,new TClassFactory<BulletClass>,
                CLSCTX_INPROC_SERVER,REGCLS_MULTIPLEUSE,&cookie)));
            const int bullets=Bullets.Count(),sx=Map.ScreenX,sy=Map.ScreenY;
            BulletTypeClass shot("A_SHIFT_SHOT");
            WarheadTypeClass leave("A_LEAVE"),enter("A_ENTER");
            WeaponTypeClass outgoing("A_FROM"),incoming("A_TO");
            // Two distinct observable markers on real self detonations,
            // without requiring an area-damage map in the headless test.
            leave.BombDisarm=enter.BombDisarm=true;
            leave.ShakeXlo=leave.ShakeXhi=7;
            enter.ShakeYlo=enter.ShakeYhi=11;
            outgoing.WarheadPtr=&leave;
            incoming.WarheadPtr=&enter;
            outgoing.Bullet=incoming.Bullet=&shot;
            outgoing.MaxSpeed=incoming.MaxSpeed=MPHType(20);
            outgoing.Attack=19;
            incoming.Attack=34;
            Map.ScreenX=Map.ScreenY=0;
            auto* warp=new TeleportLocomotionClass;
            actor.Locomotion=warp;
            CHECK(SUCCEEDED(warp->Link_To_Object(&actor)));
            const Coord start=actor.PositionCoord;
            actor.testingWarp=true;
            actor.PositionCoord=Coord(center.X-64,center.Y,center.Z);
            CHECK(api->read(&result));
            const auto outs=result.departures,ins=result.arrivals;
            warp->Move_To(center);
            CHECK(warp->Is_Moving());
            warp->Stop_Moving();
            warp->Process();
            CHECK(api->read(&result) && result.departures==outs && result.arrivals==ins);
            CHECK(!Map.ScreenX && !Map.ScreenY && Bullets.Count()==bullets);
            warp->Move_To(center);
            warp->Process();
            CHECK(!warp->Is_Moving() && actor.PositionCoord==center);
            YR_FootSnapshotV1 landed{};
            CHECK(GameExtensions::TechnoRefs::ReadFoot(&ref,YR_TECHNO_ANY_TYPE,&landed)==YR_TECHNO_OK &&
                landed.x==center.X && landed.y==center.Y && landed.z==center.Z && !(landed.flags&YR_FOOT_MOVING));
            CHECK(api->read(&result) && result.departures==outs+1 && result.arrivals==ins+1 && result.lastDistance==64);
            warp->Process();
            CHECK(api->read(&result) && result.departures==outs+1 && result.arrivals==ins+1);
            actor.WarpingOut=false;
            // As in the main loop, committed projectiles are retired first
            // and released only at the end of the step.
            CHECK(Bullets.Count()==bullets+2 && Bullets[bullets]->Is_Inactive() &&
                Bullets[bullets+1]->Is_Inactive() && Bullets[bullets]->Strength==19 &&
                Bullets[bullets+1]->Strength==0);
            Process_Deferred_Deletion();
            CHECK(Map.ScreenX==7 && Map.ScreenY==11 && Bullets.Count()==bullets);
            Map.ScreenX=Map.ScreenY=0;
            actor.captureOnArrival=&enemy;
            actor.PositionCoord=Coord(center.X-64,center.Y,center.Z);
            warp->Move_To(center);
            warp->Process();
            CHECK(actor.House==&enemy && !warp->Is_Moving());
            warp->Process();
            CHECK(api->read(&result) && result.departures==outs+2 && result.arrivals==ins+1);
            CHECK(Bullets.Count()==bullets+1 && Bullets[bullets]->Is_Inactive());
            Process_Deferred_Deletion();
            CHECK(Map.ScreenX==7 && !Map.ScreenY && Bullets.Count()==bullets);
            Map.ScreenX=sx;
            Map.ScreenY=sy;
            CHECK(SUCCEEDED(CoRevokeClassObject(cookie)));
            CoUninitialize();
            actor.captureOnArrival=nullptr;
            actor.House=&player;
            actor.WarpingOut=false;
            // Enter the native post-landing phase via the same resume
            // field as reinforcements. Only the sphere clears that marker.
            const auto savedFrame=Frame;
            const auto targetBefore=actor.TarCom;
            actor.TarCom=&rider;
            auto* sphere=new TeleportLocomotionClass;
            actor.Locomotion=sphere;
            CHECK(SUCCEEDED(sphere->Link_To_Object(&actor)));
            actor.unknown_280=6;
            sphere->Process();
            actor.unknown_280=0;
            actor.WarpingOut=true;
            sphere->Process();
            CHECK(actor.WarpingOut);
            Frame+=21;
            sphere->Process();
            CHECK(actor.WarpingOut);
            ++Frame;
            sphere->Process();
            CHECK(!actor.WarpingOut);
            actor.unknown_280=6;
            sphere->Process();
            actor.WarpingOut=true;
            sphere->Process();
            CHECK(!actor.WarpingOut);
            sphere->Process();
            CHECK(!actor.unknown_280);
            actor.TarCom=targetBefore;
            Frame=savedFrame;
            actor.testingWarp=false;
            actor.PositionCoord=start;
            actor.Locomotion=priorLocomotor;
        }
        input.command=TestPlan;
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_QUEUED && actor.AutoDeployCell==slot+1);
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_REJECTED && actor.AutoDeployCell==slot+1);
        input.command=TestCancelPlan;
        ++Frame;
        tick();
        CHECK(result.accepted==1 && !actor.AutoDeployCell);
        actor.CurrentMission=MISSION_GUARD;
        actor.MissionQueue=MISSION_NONE;
        actor.NavCom=nullptr;
        input.command=TestPlan;
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_QUEUED && actor.AutoDeployCell);
        input.command=TestStop;
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_QUEUED && !actor.AutoDeployCell && !actor.NavCom);
        actor.MissionQueue=MISSION_NONE;
        input.command=TestPlan;
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_QUEUED);
        actor.AutoDeployDeadline=unsigned(Frame);
        actor.Check_Planned_Deploy();
        CHECK(!actor.AutoDeployCell && actor.MissionQueue==MISSION_NONE);
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_QUEUED);
        actor.House=&enemy;
        actor.Check_Planned_Deploy();
        CHECK(!actor.AutoDeployCell && actor.MissionQueue==MISSION_NONE);
        actor.House=&player;
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_QUEUED);
        actor.Check_Planned_Deploy();
        CHECK(!actor.AutoDeployCell && actor.MissionQueue==MISSION_UNLOAD);
        actor.MissionQueue=MISSION_NONE;
        other.IsSimpleDeployer=false;
        other.MaxPassengers=2;
        other.SizeLimit=10;
        type.Size=1;
        input.rider=Make(rider);
        input.command=TestDock;
        ++Frame;
        tick();
        YR_PoseV1 pose{sizeof(pose)};
        CHECK(space->pose(&ref,&pose)==1 && pose.type==input.type.index && pose.owner==input.owner.id);
        CHECK(result.accepted==1 && space->holder(&ref,7,&claimant)==1 && claimant.id==input.rider.id);
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_REJECTED);
        CHECK(M::Capture(occupied.bytes) && M::Preflight(occupied.bytes,true));
        input.command=TestUndock;
        ++Frame;
        tick();
        CHECK(result.accepted==1 && space->holder(&ref,7,&claimant)==1 && !claimant.id);
        for (const auto cmd : {TestBooking,TestEnter,TestBoard}) {
            actor.changeOwnerOnLoad=&enemy;
            input.command=cmd;
            ++Frame;
            tick();
            CHECK(result.accepted==YR_SIM_EXPIRED && actor.House==&enemy && actor.BoardingRider==-1 &&
                !actor.Cargo.How_Many() && !rider.IsInLimbo && !rider.Transporter && rider.NavCom!=&actor);
            actor.House=&player;
        }
        input.command=TestBooking;
        ++Frame;
        tick();
        const auto* actions=M::Actions();
        CHECK(actions && actions->struct_size>=sizeof(YR_CarrierActionsV1));
        if (actions && actions->struct_size>=sizeof(YR_CarrierActionsV1)) {
            const auto watch=reinterpret_cast<const YR_CarrierActionsV1*>(actions)->watch_cargo;
            CHECK(watch && !watch(nullptr) && !watch([](void*,const YR_CargoNoticeV1*) {}));
        }
        YR_TransportStateV1 snapshot{sizeof(snapshot)};
        CHECK(result.accepted==1 && actions->state(&ref,&snapshot)==1 && snapshot.reserved.id==input.rider.id);
        actor.Set_Owner(&player);
        CHECK(actor.BoardingRider==rider.Fetch_ID());
        actor.Set_Owner(&enemy);
        CHECK(actor.BoardingRider==-1 && actions->state(&ref,&snapshot)==1 && !snapshot.reserved.id);
        actor.Set_Owner(&player);
        ++Frame; tick();
        CHECK(result.accepted==1 && actor.BoardingRider==rider.Fetch_ID());
        char name[32]{};
        CHECK(actions->type_name({ref.generation,ref.kind,other.Fetch_Heap_ID()},name,32)==1 &&
            std::strcmp(name,"A_NEXT")==0);
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_REJECTED && actor.BoardingRider==rider.Fetch_ID());
        input.command=TestRelease;
        ++Frame;
        tick();
        CHECK(result.accepted==1 && actor.BoardingRider==-1);
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_REJECTED);
        input.command=TestEnter;
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_QUEUED && rider.NavCom==&actor && rider.MissionQueue==MISSION_ENTER);
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_REJECTED);
        input.command=TestAbort;
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_QUEUED && !rider.NavCom && rider.MissionQueue==MISSION_GUARD);
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_REJECTED);
        input.command=TestBoard;
        ++Frame;
        tick();
        CHECK(result.accepted==1 && rider.IsInLimbo && rider.Transporter==&actor);
        CHECK(space->mobile(ref.generation,mobileIndex,&mobile)==1 && !mobile.object.registration);
        CHECK(world->manifest(&ref,0,&manifest)==1 && manifest.count==1 && manifest.member.id==input.rider.id);
        ++Frame;
        tick();
        CHECK(result.accepted<0 && actor.Cargo.How_Many()==1);
        Vehicle second;
        second.Class=&type;
        second.House=&player;
        second.Strength=20;
        second.IsActive=true;
        second.IsInLimbo=false;
        {
            const Coord origin=actor.Center_Coord(), saved=rider.PositionCoord;
            const int range=rules.OpenToppedWarpDistance;
            rules.OpenToppedWarpDistance=0;
            second.PositionCoord=origin+Coord(CELL_LEPTON,0,0);
            CHECK(!M::WarpOutOfRange(actor,second));
            // Use native integer distance (approximate sqrt), not raw X delta.
            second.PositionCoord=origin+Coord(CELL_LEPTON+16,0,0);
            CHECK(origin.Distance_To(second.Center_Coord())>CELL_LEPTON);
            CHECK(M::WarpOutOfRange(actor,second));
            rider.InOpenToppedTransport=true;
            rider.PositionCoord=origin-Coord(3*CELL_LEPTON,0,0);
            second.PositionCoord=origin+Coord(2*CELL_LEPTON,0,0);
            CHECK(!M::WarpOutOfRange(rider,second));
            actor.DestructionSettled=true;
            CHECK(M::WarpOutOfRange(rider,second));
            actor.DestructionSettled=false;
            second.PositionCoord=origin+Coord(2*CELL_LEPTON+16,0,0);
            CHECK(origin.Distance_To(second.Center_Coord())>2*CELL_LEPTON);
            CHECK(M::WarpOutOfRange(rider,second));
            rider.InOpenToppedTransport=false;
            rider.PositionCoord=saved;
            rules.OpenToppedWarpDistance=range;
        }
        second.ObjectClass::Set_Coord(Coord(tile.CellID));
        input.rider=Make(second);
        ++Frame;
        tick();
        CHECK(result.accepted==1 && actor.Cargo.Attached_Object()==&second);
        input.rider=Make(rider);
        CHECK(world->manifest(&ref,1,&manifest)==1 && manifest.member.id==input.rider.id);
        {
            const auto command=input;
            UnitTypeClass compact("A_COMPACT");
            compact.MaxStrength=other.MaxStrength;
            compact.MaxPassengers=1;
            compact.SizeLimit=1;
            compact.PassengersBySize=other.PassengersBySize;
            input.command=TestConvert;
            input.type.index=compact.Fetch_Heap_ID();
            ++Frame; tick();
            CHECK(result.accepted==YR_SIM_REJECTED && actor.Class==&other && actor.Cargo.How_Many()==2);
            compact.MaxPassengers=2;
            compact.SizeLimit=0;
            ++Frame; tick();
            CHECK(result.accepted==YR_SIM_REJECTED && actor.Class==&other && second.Next==&rider);
            compact.SizeLimit=1;
            ++Frame; tick();
            CHECK(result.accepted==1 && actor.Class==&compact && result.ref.registration==ref.registration &&
                actor.Cargo.How_Many()==2 && second.Next==&rider &&
                rider.Transporter==&actor && second.Transporter==&actor);
            input.type.index=other.Fetch_Heap_ID();
            ++Frame; tick();
            CHECK(result.accepted==1 && actor.Class==&other && actor.Cargo.Attached_Object()==&second);
            input=command;
        }
        input.command=TestUnload;
        place=false;
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_REJECTED && actor.Cargo.Attached_Object()==&second &&
            second.Next==&rider && actor.Cargo.How_Many()==2 && rider.Transporter==&actor);
        actor.LiftedUnit=rider.Fetch_ID();
        input.command=TestDrop;
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_REJECTED && actor.LiftedUnit==rider.Fetch_ID() &&
            actor.Cargo.Attached_Object()==&second && second.Next==&rider && rider.Transporter==&actor &&
            actor.Cargo.How_Many()==2 && actions->state(&ref,&snapshot)==1 && snapshot.lifted.id==rider.Fetch_ID());
        place=true;
        ++Frame;
        tick();
        CHECK(actor.LiftedUnit==-1 && actor.Cargo.Attached_Object()==&second && !second.Next);
        CHECK(result.accepted==1 && actor.Cargo.How_Many()==1 && !rider.IsInLimbo && !rider.Transporter);
        CHECK(space->mobile(ref.generation,mobileIndex,&mobile)==1 && mobile.object.id==rider.Fetch_ID());
        input.command=TestRescue;
        input.rider=Make(second);
        ++Frame;
        tick();
        CHECK(result.accepted==1 && !actor.Cargo.How_Many() && !second.IsInLimbo && !second.Transporter);
        {
            const auto prev=input;
            InfantryTypeClass passengerType("A_RELOAD");
            GuardMember passenger;
            passengerType.MaxAmmo=4;
            passengerType.ReloadAmount=1;
            passengerType.EmptyReloadAmount=2;
            passengerType.HasEmptyReloadAmount=true;
            passengerType.Reload=0;
            passengerType.ReloadIncrement=0;
            passengerType.EmptyReload=7;
            passengerType.IsManualReload=true;
            passenger.Class=&passengerType;
            passenger.House=&player;
            passenger.IsActive=true;
            passenger.Strength=60;
            passenger.Ammo=0;
            passenger.ReloadTimer=0;
            passenger.IsInLimbo=passenger.IsInTransport=true;
            passenger.Transporter=&actor;
            actor.Cargo.Attach(&passenger);
            input.command=TestReloadPassenger;
            input.rider=Make(passenger);
            input.scene.id=player.Fetch_ID();
            ++Frame; tick();
            CHECK(result.accepted==YR_SIM_REJECTED && !passenger.Ammo);
            passengerType.IsManualReload=false;
            passenger.StartReloading();
            CHECK(passenger.ReloadTimer.Value()==7);
            ++Frame; tick();
            CHECK(result.accepted==YR_SIM_REJECTED && !passenger.Ammo);
            passenger.ReloadTimer=0;
            input.scene.id=enemy.Fetch_ID();
            ++Frame; tick();
            CHECK(result.accepted==YR_SIM_EXPIRED && !passenger.Ammo);
            ++Frame;
            CCINIClass seatRules;
            GameExtensions::ConfigView seatCfg(&seatRules,"seat");
            seatRules.Put_String("A_RELOAD","TestAutoReload","0");
            CHECK(GameExtensions::BeginRules(seatCfg) && GameExtensions::RulesActive());
            GameExtensions::ConfigureRuleType(seatCfg,passengerType);
            M::SeatedReload(passenger);
            CHECK(passenger.Ammo==0);
            seatRules.Put_String("A_RELOAD","TestAutoReload","1");
            GameExtensions::ConfigureRuleType(seatCfg,passengerType);
            passenger.Deactivated=true;
            M::SeatedReload(passenger);
            CHECK(passenger.Ammo==0);
            passenger.Deactivated=false;
            passenger.PositionCoord=Coord(tile.CellID);
            passenger.LastAdjacencyCell=tile.CellID;
            passenger.Locomotion=new WalkLocomotionClass;
            CHECK(SUCCEEDED(passenger.Locomotion->Link_To_Object(&passenger)));
            std::unique_ptr<DSurface> seatRadar(DSurface::Create_Memory_Surface(8,8));
            CHECK(seatRadar);
            auto* priorRadar=Map.RadarSurface;
            Map.RadarSurface=seatRadar.get();
            const int beforeSeat=Logic.Count();
            passenger.Keep_Hidden_Update(TechnoClass::HiddenRole::Passenger);
            CHECK(!passenger.IsSubmittedToLayer && Logic.Count()==beforeSeat);
            Rule->UpdatePassengers=true;
            passenger.Keep_Hidden_Update(TechnoClass::HiddenRole::Passenger);
            passenger.Keep_Hidden_Update(TechnoClass::HiddenRole::Passenger);
            CHECK(passenger.Hidden_Fire_Blocked() && Logic.Count()==beforeSeat+1 &&
                passenger.TechnoClass::Can_Fire(&actor,0,true)==FIRE_ILLEGAL);
            actor.EnteredOpenTopped(&passenger);
            CHECK(!passenger.Hidden_Fire_Blocked());
            Rule->UpdatePassengers=false;
            CHECK(passenger.InOpenToppedTransport && Logic.Count()==beforeSeat+1);
            passenger.InfantryClass::AI();
            actor.ExitedOpenTopped(&passenger);
            Logic.Remove(&passenger);
            CHECK(!passenger.InOpenToppedTransport && Logic.Count()==beforeSeat);
            Map.RadarSurface=priorRadar;
            passenger.Locomotion=nullptr;
            CHECK(passenger.Ammo==2 && passenger.ReloadTimer.Value()==1);
            M::SeatedReload(passenger);
            CHECK(passenger.Ammo==2);
            input.scene.id=player.Fetch_ID();
            tick();
            CHECK(result.accepted==YR_SIM_REJECTED && passenger.Ammo==2);
            passenger.Ammo=0;
            passenger.ReloadTimer=0;
            seatRules.Put_String("A_RELOAD","TestAutoReload","0");
            GameExtensions::ConfigureRuleType(seatCfg,passengerType);
            ++Frame; tick();
            CHECK(result.accepted==1 && passenger.Ammo==2 && passenger.ReloadTimer.Value()==1);
            seatRules.Put_String("A_RELOAD","TestAutoReload","1");
            GameExtensions::ConfigureRuleType(seatCfg,passengerType);
            M::SeatedReload(passenger);
            CHECK(passenger.Ammo==2);
            GameExtensions::EndRules();
            passengerType.PipWrap=2;
            passengerType.Reload=3;
            passengerType.ReloadIncrement=2;
            ++Frame; tick();
            CHECK(result.accepted==1 && passenger.Ammo==3 && passenger.ReloadTimer.Value()==5);

            // A closed passenger has no AI tick. The roster caches type policy,
            // never the current timer or whether a round is missing.
            const bool savedTransportReload=Rule->ReloadInTransport;
            Rule->ReloadInTransport=true;
            passengerType.ReloadInTransport=0;
            passenger.Ammo=0;
            passenger.ReloadTimer=0;
            actor.Cargo.InvalidatePassengerTypes();
            actor.Cargo.Reload_Passengers(actor);
            CHECK(!actor.Cargo.ReloadersPresent && !passenger.Ammo);
            passengerType.ReloadInTransport=-1;
            actor.Cargo.InvalidatePassengerTypes();
            passenger.ReloadTimer=7;
            actor.Cargo.Reload_Passengers(actor);
            CHECK(actor.Cargo.ReloadersPresent==1 && !passenger.Ammo && passenger.ReloadTimer.Value()==7);
            passenger.ReloadTimer=0;
            actor.Cargo.Reload_Passengers(actor);
            actor.Cargo.Reload_Passengers(actor);
            CHECK(passenger.Ammo==2 && passenger.ReloadTimer.Value()==5);
            Rule->ReloadInTransport=false;
            passengerType.ReloadInTransport=1;
            actor.Cargo.InvalidatePassengerTypes();
            passenger.ReloadTimer=0;
            actor.Cargo.Reload_Passengers(actor);
            CHECK(passenger.Ammo==3 && passenger.ReloadTimer.Value()==5);
            passengerType.ReloadInTransport=-1;
            Rule->ReloadInTransport=savedTransportReload;
            actor.Cargo.Detach(&passenger);
            CHECK(actor.Cargo.ReloadersPresent==-1);
            passenger.IsInTransport=false;
            passenger.Transporter=nullptr;
            passenger.ReloadTimer=0;
            ++Frame; tick();
            CHECK(result.accepted==YR_SIM_REJECTED && passenger.Ammo==3);
            input=prev;
        }
        {
            // Run through the DLL's authorized tick. Selecting an inner seat
            // must leave the newer and older seats in their original order.
            const auto saved=input;
            InfantryTypeClass kind("A_CONSUME"),firstKind("A_GUNNER");
            const bool gunner=other.Gunner;
            const int weaponCount=other.WeaponCount;
            const int previousWeapon=actor.CurrentWeaponNumber;
            other.Gunner=true;
            other.WeaponCount=3;
            firstKind.IFVMode=2;
            kind.IFVMode=1;
            struct Seat final : PlacementActor<InfantryClass> {
                int* count{};
                TechnoClass** credited{};
                bool selfDelete{};
                bool Limbo() override { IsInLimbo=true; return true; }
                void RegisterDestruction(TechnoClass* by) override {
                    ++*count;
                    *credited=by;
                    if (selfDelete) Delete_Me();
                }
            };
            int losses=0;
            TechnoClass* by=nullptr;
            auto add=[&](TechnoClass& host) {
                auto* p=new Seat;
                p->Class=&kind;
                p->House=&player;
                p->Strength=50;
                p->IsActive=p->IsInLimbo=p->IsInTransport=true;
                p->Transporter=&host;
                p->credited=&by;
                p->count=&losses;
                host.Cargo.Attach(p);
                return p;
            };
            const int before=deleted;
            auto* tail=add(actor);
            tail->Class=&firstKind;
            actor.ReceiveGunner(tail);
            CHECK(actor.CurrentWeaponNumber==2);
            auto* selected=add(actor);
            auto* head=add(actor);
            // The nested child deletes itself inside its death callback.
            add(*selected)->selfDelete=true;
            input.command=TestConsumeCredit;
            input.rider=Make(*selected);
            input.scene.id=enemy.Fetch_ID();
            ++Frame; tick();
            CHECK(result.accepted==YR_SIM_EXPIRED && !losses && actor.Cargo.How_Many()==3);
            input.scene.id=player.Fetch_ID();
            actor.LiftedUnit=selected->Fetch_ID();
            ++Frame; tick();
            CHECK(result.accepted==YR_SIM_REJECTED && !losses && head->Next==selected);
            actor.LiftedUnit=-1;
            selected->Transporter=nullptr;
            ++Frame; tick();
            CHECK(result.accepted==YR_SIM_REJECTED && !losses && selected->Next==tail);
            selected->Transporter=&actor;
            ++Frame; tick();
            CHECK(result.accepted==1 && losses==2 && by==&actor && deleted==before+2);
            CHECK(actor.CurrentWeaponNumber==2);
            CHECK(actor.Cargo.How_Many()==2 && actor.Cargo.Attached_Object()==head &&
                head->Next==tail && !tail->Next && !TargetTracker.Find_Index(input.rider.id));
            ++Frame; tick();
            CHECK(result.accepted==YR_SIM_EXPIRED && losses==2);
            input.command=TestConsume;
            input.rider=Make(*tail);
            tail->selfDelete=true;
            ++Frame; tick();
            CHECK(result.accepted==1 && !by && losses==3 && deleted==before+3);
            CHECK(actor.CurrentWeaponNumber==1);
            CHECK(actor.Cargo.How_Many()==1 && actor.Cargo.Attached_Object()==head && !head->Next);
            input.rider=Make(*head);
            ++Frame; tick();
            CHECK(result.accepted==1 && !by && losses==4 && deleted==before+4 &&
                !actor.Cargo.How_Many() && !actor.Cargo.Attached_Object());
            CHECK(actor.CurrentWeaponNumber==0);
            // A partial request, invalid factor and overflow are sent by the
            // peer before the real request. No failed call may pay or detach.
            const int cash=player.Credits;
            const auto infRate=country.CostInfantryMult,unitRate=country.CostUnitsMult;
            country.CostInfantryMult=country.CostUnitsMult=1.f;
            kind.Soylent=51;
            kind.Cost=133;
            kind.Size=2.5;
            firstKind.Soylent=17;
            auto* settled=add(actor);
            add(*settled);
            settled->EnteredByInfType=firstKind.HeapID;
            auto squid=std::make_unique<UnitTypeClass>("A_SEAT_PARASITE");
            squid->Soylent=31;
            squid->Naval=false;
            auto* attached=new PlacementActor<UnitClass>;
            attached->Class=squid.get();
            attached->House=&player;
            attached->Strength=30;
            attached->IsActive=attached->IsInLimbo=true;
            auto* grab=new ParasiteClass(attached);
            attached->ParasiteImUsing=grab;
            settled->ParasiteEatingMe=attached;
            grab->Victim=settled;
            input.rider=Make(*settled);
            input.command=TestConsumeCredit;
            ++Frame; tick();
            CHECK(result.accepted==YR_SIM_REJECTED && player.Credits==cash &&
                actor.Cargo.How_Many()==1 && settled->ParasiteEatingMe==attached);
            input.command=TestSettle;
            ++Frame; tick();
            CHECK(result.accepted==1 && by==&actor && losses==6 && deleted==before+7 &&
                !actor.Cargo.How_Many() && !TargetTracker.Find_Index(input.rider.id));
            CHECK(player.Credits==cash+25+25+8+15);
            input.command=TestConsume;
            ++Frame; tick();
            CHECK(result.accepted==YR_SIM_EXPIRED && player.Credits==cash+73 && losses==6);
            player.Credits=cash;
            country.CostInfantryMult=infRate;
            country.CostUnitsMult=unitRate;
            other.WeaponCount=weaponCount;
            other.Gunner=gunner;
            actor.Set_Current_Weapon(previousWeapon);
            input=saved;
        }
        // Delayed commands must distinguish a former owner from a current ally.
        rider.House=&enemy;
        rider.ObjectClass::Set_Coord(Coord(tile.CellID));
        input.rider=Make(rider);
        input.command=TestBoardOwned;
        input.scene.id=player.Fetch_ID();
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_EXPIRED && !actor.Cargo.How_Many());
        input.scene.id=enemy.Fetch_ID();
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_REJECTED && !rider.IsInLimbo);
        {
            const auto bounds=Map.LocalRect;
            auto* previous=TacticalMap;
            auto display=std::make_unique<Tactical>();
            Map.LocalRect=Map.PlayRect;
            CHECK(!enemy.Is_Ally(&player));
            TrafficChecks(tile,player,enemy);
            Map.LocalRect=bounds;
            display.reset();
            TacticalMap=previous;
        }
        player.Add_Starting_Allies(1u<<enemy.HeapID);
        ++Frame; tick();
        CHECK(result.accepted==YR_SIM_REJECTED && !rider.Transporter && !actor.Cargo.How_Many());
        enemy.Add_Starting_Allies(1u<<player.HeapID);
        ++Frame;
        tick();
        CHECK(result.accepted==1 && rider.Transporter==&actor && rider.House==&enemy);
        input.command=TestUnloadOwned;
        rider.House=&player;
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_EXPIRED && actor.Cargo.How_Many()==1);
        input.scene.id=player.Fetch_ID();
        place=false;
        ++Frame;
        tick();
        CHECK(result.accepted==YR_SIM_REJECTED && actor.Cargo.Attached_Object()==&rider && rider.Transporter==&actor);
        place=true;
        ++Frame;
        tick();
        CHECK(result.accepted==1 && !rider.Transporter && !actor.Cargo.How_Many());
        input.scene={};
        {
            // Use the actual mission, locomotors, tracker, attachment and drop
            // path. Only final terrain insertion and the DLL policy are fixtures.
            YR_SidebarConfigV2 cfg{"sling",nullptr,[](void*,uint32_t,const char*,const char*,char*,uint32_t)->int32_t {
                return 0;
            }};
            CHECK(GameExtensions::BeginRules(cfg) && GameExtensions::RulesActive());
            {
                AutoDeathChecks(player,enemy);
                SpawnPolicies(cfg,tile,player,enemy);
                auto model=std::make_unique<UnitTypeClass>("A_XP");
                Vehicle miner;
                miner.Class=model.get();
                miner.House=&player;
                miner.IsActive=true;
                miner.Strength=40;
                miner.IsInLimbo=false;
                model->Cost=100;
                const double ratio=Rule->VeteranRatio,cap=Rule->VeteranCap;
                Rule->VeteranRatio=3.;
                Rule->VeteranCap=2.;
                auto points=[&](float progress,int expected,int total) {
                    miner.Veterancy.Experience=progress;
                    int value=-1,limit=-1;
                    CHECK(GameExtensions::SelectedDisplay::Experience(miner,value,limit));
                    CHECK(value==expected && limit==total && miner.Veterancy.Experience==progress);
                };
                points(.5f,50,300);
                points(1.25f,375,600); // Invalid provider fraction uses the native curve.
                points(1.5f,200,300);
                points(2.f,300,300);
                Rule->VeteranCap=1.5;
                points(2.f,200,200);
                Rule->VeteranCap=2.;
                Rule->VeteranRatio=2.;
                points(1.5f,300,400);
                Rule->VeteranRatio=3.;
                int current=12,maximum=13;
                miner.House=&enemy; // Earlier boarding cases made this house an ally.
                points(1.5f,200,300);
                auto hostile=std::make_unique<HouseClass>(&country);
                miner.House=hostile.get();
                CHECK(!hostile->Is_Ally(&player));
                CHECK(!GameExtensions::SelectedDisplay::Experience(miner,current,maximum) &&
                    current==12 && maximum==13);
                Session.MultiplayerObserver=true;
                points(.75f,75,300);
                Session.MultiplayerObserver=false;
                miner.House=&player;
                miner.IsInLimbo=true;
                CHECK(!GameExtensions::SelectedDisplay::Experience(miner,current,maximum));
                miner.IsInLimbo=false;
                miner.Veterancy.Experience=-1;
                CHECK(!GameExtensions::SelectedDisplay::Experience(miner,current,maximum) && current==12 && maximum==13);
                Rule->VeteranRatio=ratio;
                Rule->VeteranCap=cap;
            }
            GameExtensions::ConfigureRuleType(cfg,other);
            {
                using Jet=PlacementType<AircraftTypeClass,AircraftClass>;
                Jet standard("A_BASIC");
                BayType escort("A_ESCORT");
                Jet missile("A_CRUISE");
                missile.CustomMissile=true;
                UnitTypeClass bays("A_BAYS"), targetType("A_REPAIR");
                targetType.MaxStrength=100;
                WeaponTypeClass launcher("A_LAUNCH");
                launcher.Spawner=true;
                launcher.Burst=3;
                bays.Weapons[1].Weapon=&launcher;
                GameExtensions::ConfigureRuleType(cfg,bays);
                Vehicle carrier,patient;
                carrier.Class=&bays;
                patient.Class=&targetType;
                carrier.House=patient.House=&player;
                carrier.IsActive=patient.IsActive=true;
                carrier.Strength=100;
                patient.Strength=74;
                const auto green=Rule->ConditionGreen;
                Rule->ConditionGreen=.75;
                SpawnManagerClass squad(&carrier,&standard,4,31,42);
                auto& nodes=squad.SpawnedNodes;
                CHECK(nodes.Count()==4 && squad.CountAliveSpawns()==1);
                {
                    auto last=std::make_unique<UnitTypeClass>("A_BAYS_LAST");
                    GameExtensions::ConfigureRuleType(cfg,*last);
                    auto* plan=M::Spawns(last.get());
                    CHECK(plan && plan->Select(squad,0)==&escort && plan->Select(squad,-1)==&missile);
                    M::Configure(&cfg,YR_TECHNO_UNIT,last->Fetch_Heap_ID(),"A_RESET");
                    CHECK(!M::Spawns(last.get()));
                }
                CHECK(nodes[0]->Unit && nodes[0]->Unit->Class==&escort && nodes[0]->Unit->SpawnOwner==&carrier);
                CHECK(!nodes[1]->Unit && nodes[1]->Status==SPAWN_DEAD && nodes[1]->SpawnTimer.Value()==31);
                auto advance=[&] { squad.UpdateTimer=0; squad.AI(); };
                escort.failCreation=true;
                nodes[1]->SpawnTimer=0;
                carrier.Veterancy.Experience=1.25f;
                advance();
                CHECK(!nodes[1]->Unit && nodes[1]->SpawnTimer.Value()==31 && squad.CountAliveSpawns()==1);
                CHECK(nodes[0]->Unit->Veterancy.Experience==1.25f);
                nodes[0]->Unit->Veterancy.Experience=2;
                escort.failCreation=false;
                nodes[1]->SpawnTimer=0; nodes[2]->SpawnTimer=0; nodes[3]->SpawnTimer=0;
                advance();
                CHECK(nodes[0]->Unit->Veterancy.Experience==2 && squad.CountAliveSpawns()==4);
                CHECK(nodes[1]->Unit->Class==&escort && nodes[2]->Unit->Class==&missile &&
                    nodes[2]->IsSpawnMissile && nodes[3]->Unit->Class==&standard);
                auto lose=[&](int i) {
                    auto* old=nodes[i]->Unit;
                    squad.UnlinkPointer(old,true);
                    old->Delete_Me();
                };
                lose(0); lose(2);
                nodes[2]->SpawnTimer=0;
                advance();
                CHECK(nodes[2]->Unit->Class==&escort && !nodes[2]->IsSpawnMissile);
                nodes[0]->SpawnTimer=0;
                advance();
                CHECK(nodes[0]->Unit->Class==&missile && nodes[0]->IsSpawnMissile);
                std::swap(nodes[0],nodes[2]);
                carrier.PositionCoord=Coord(tile.CellID);
                patient.PositionCoord=carrier.PositionCoord+Coord(256,0,0);
                carrier.Veterancy.Experience=0;
                squad.Status=1;
                squad.Target=&patient;
                squad.SpawnTimer=20;
                advance();
                CHECK(squad.Target==&patient && squad.UpdateTimer.Value()==7);
                patient.PositionCoord=patient.PositionCoord+Coord(1,0,0);
                squad.AI();
                // Distance uses the native lookup table and truncation.
                CHECK(carrier.Distance(&patient)==256 && squad.Target==&patient);
                patient.PositionCoord=carrier.PositionCoord+Coord(258,0,0);
                CHECK(carrier.Distance(&patient)>256);
                squad.AI();
                CHECK(!squad.Target && !squad.Status && squad.UpdateTimer.Value()==7);
                carrier.Veterancy.Experience=2;
                squad.Status=1;
                squad.Target=&patient;
                patient.PositionCoord=carrier.PositionCoord+Coord(768,0,0);
                squad.AI();
                CHECK(squad.Target==&patient && squad.UpdateTimer.Value()==7);
                patient.PositionCoord=carrier.PositionCoord+Coord(770,0,0);
                CHECK(carrier.Distance(&patient)>768);
                squad.AI();
                CHECK(!squad.Target && !squad.Status);
                patient.PositionCoord=carrier.PositionCoord;
                carrier.Veterancy.Experience=0;
                squad.Target=&patient;
                squad.Status=1;
                patient.Strength=75;
                advance();
                CHECK(!squad.Target && !squad.NewTarget && !squad.Status);
                patient.Strength=40;
                squad.Status=1;
                squad.Target=&patient;
                squad.SpawnTimer=0;
                carrier.BurstIndex=5;
                nodes[0]->Status=nodes[1]->Status=nodes[3]->Status=SPAWN_RELOADING;
                nodes[0]->SpawnTimer=100; nodes[1]->SpawnTimer=100; nodes[3]->SpawnTimer=100;
                const bool priorPlace=place;
                place=false;
                placedCoord=Coord(0,0,0);
                advance();
                CHECK(nodes[2]->Status==SPAWN_IDLE && nodes[2]->Unit->IsInLimbo && !squad.SpawnTimer.Value());
                CHECK(placedCoord.Z==carrier.Render_Coord().Z+76 && carrier.BurstIndex==5);
                place=priorPlace;
                squad.UnlinkPointer(&patient,true);
                CHECK(!squad.Target && !squad.Status);
                squad.KillNodes();
                CHECK(!squad.CountAliveSpawns());
                Rule->ConditionGreen=green;
                BayType plane("A_BAYUNIT");
                SpawnManagerClass dock(&carrier,&plane,1,11,29);
                auto* bay=dock.SpawnedNodes[0];
                CHECK(bay->Unit && bay->Unit->Class==&escort);
                auto* jet=static_cast<BayAircraft*>(bay->Unit);
                jet->IsInLimbo=false;
                jet->Ammo=0;
                const auto origin=carrier.Render_Coord();
                int x=carrier.PositionCoord.X,y=carrier.PositionCoord.Y,z=carrier.PositionCoord.Z;
                M::RecoveryOffset(carrier,x,y,z);
                CHECK(x==origin.X && y==origin.Y && z==origin.Z+81);
                jet->ObjectClass::Set_Coord(Coord(x+3,y+4,z+1));
                bay->Status=SPAWN_RETURNING;
                auto step=[&] { dock.UpdateTimer=0; dock.AI(); };
                jet->allowDock=true;
                step();
                CHECK(bay->Status==SPAWN_RETURNING && jet->NavCom==&carrier);
                jet->ObjectClass::Set_Coord(Coord(x+3,y+4,z));
                jet->allowDock=false;
                step();
                CHECK(bay->Status==SPAWN_RETURNING && !jet->IsInLimbo);
                jet->allowDock=true;
                step();
                CHECK(bay->Status==SPAWN_RELOADING && jet->IsInLimbo && bay->SpawnTimer.Value()==29);
                CHECK(jet->PositionCoord==carrier.PositionCoord);
                bay->SpawnTimer=0;
                step();
                CHECK(bay->Status==SPAWN_IDLE && jet->Strength==100);
                place=true;
                dock.Status=1;
                dock.Target=&patient;
                step();
                CHECK(jet->TarCom==&patient && jet->MissionQueue==MISSION_ATTACK && !jet->IsReturningFromAttackRun);
                CHECK(dock.SpawnTimer.Value()==7 && dock.UpdateTimer.Value()==7);
                carrier.Veterancy.Experience=2;
                patient.ObjectClass::Set_Coord(carrier.PositionCoord+Coord(512,0,0));
                CHECK(carrier.Distance(&patient)>256 && carrier.Distance(&patient)<=768);
                dock.AI();
                CHECK(dock.Target==&patient);
                carrier.Veterancy.Experience=0;
                dock.AI();
                CHECK(!dock.Target && !dock.Status && dock.UpdateTimer.Value()==7);
                place=priorPlace;
                dock.UnlinkPointer(jet,true);
                jet->Delete_Me();

                BuildingTypeClass hangar("A_HANGAR");
                GameExtensions::ConfigureRuleType(cfg,hangar);
                GuardRoom building;
                building.Class=&hangar;
                building.House=&player;
                building.IsActive=true;
                SpawnManagerClass group(&building,&plane,4,11,29);
                building.SpawnManager=&group;
                group.Target=&patient;
                group.NewTarget=&carrier;
                auto& roster=group.SpawnedNodes;
                roster[1]->Status=SPAWN_ATTACKING;
                roster[2]->Status=SPAWN_RETURNING;
                roster[3]->Status=SPAWN_RELOADING;
                CHECK(M::LostCarrierPower(building) && !group.Target && !group.NewTarget);
                CHECK(!static_cast<BayAircraft*>(roster[0]->Unit)->hit && !static_cast<BayAircraft*>(roster[3]->Unit)->hit);
                CHECK(static_cast<BayAircraft*>(roster[1]->Unit)->hit && static_cast<BayAircraft*>(roster[2]->Unit)->hit);
                static_cast<BayAircraft*>(roster[2]->Unit)->hit=false;
                building.IsOn=false;
                building.Strength=0;
                group.UpdateTimer=0;
                group.AI();
                CHECK(static_cast<BayAircraft*>(roster[2]->Unit)->hit && !static_cast<BayAircraft*>(roster[0]->Unit)->hit);
                roster[1]->Status=roster[2]->Status=SPAWN_IDLE;
                group.KillNodes();
                building.SpawnManager=nullptr;

                GameExtensions::ConfigureRuleType(cfg,missile);
                CHECK(M::InterceptDeath(&missile) && !M::InterceptDeath(&escort));
                CHECK(M::FlightStep(missile,YR_MOVE_FLIGHT_CLIMB,10,44)==23);
                CHECK(M::FlightStep(missile,YR_MOVE_FLIGHT_CLIMB,10,6)==6);
                CHECK(M::FlightStep(missile,YR_MOVE_FLIGHT_DESCENT,20,19)==8);
                CHECK(M::FlightStep(escort,YR_MOVE_FLIGHT_DESCENT,20,19)==20);
                CHECK(!M::Movement(missile,YR_MOVE_ATTACK_SCATTER,1) && M::Movement(escort,YR_MOVE_ATTACK_SCATTER,1));
                {
                    auto* guided=static_cast<AircraftClass*>(missile.Create_One_Of(&player));
                    guided->PositionCoord=Coord(tile.CellID);
                    guided->Locomotion=new RocketLocomotionClass;
                    CHECK(SUCCEEDED(guided->Locomotion->Link_To_Object(guided)));
                    const auto savedMissile=missile.Missile;
                    missile.Missile.PauseFrames=0;
                    missile.Missile.TiltFrames=24;
                    const bool limbo=patient.IsInLimbo;
                    patient.IsInLimbo=false;
                    guided->NavCom=&patient;
                    guided->Locomotion->Move_To(guided->PositionCoord);
                    patient.PositionCoord=guided->PositionCoord+Coord(256,128,400);
                    CHECK(guided->Locomotion->Process() && Coord(guided->Locomotion->Destination())==patient.Center_Coord());
                    patient.PositionCoord=patient.PositionCoord+Coord(127,0,0);
                    CHECK(guided->Locomotion->Process() && Coord(guided->Locomotion->Destination())==patient.Center_Coord());
                    const Coord last=patient.Center_Coord();
                    guided->NavCom=nullptr;
                    patient.PositionCoord=patient.PositionCoord+Coord(0,111,0);
                    CHECK(guided->Locomotion->Process() && Coord(guided->Locomotion->Destination())==last);
                    patient.IsInLimbo=limbo;
                    missile.Missile=savedMissile;
                    guided->Delete_Me();
                }
                {
                    struct Probe final : PlacementActor<AircraftClass> {
                        int Get_Height_AGL() const override { return 512; }
                        CellClass* Get_Cell_Ptr() const override { return home; }
                        void QueueMission(MissionType mission,bool) override { MissionQueue=mission; }
                        void Assign_Target(AbstractClass* t) override { TarCom=t; }
                    };
                    const bool priorSpawn=missile.MissileSpawn,limbo=patient.IsInLimbo;
                    const auto oldPoint=Coord(patient.PositionCoord);
                    const auto priorRocket=missile.Missile;
                    missile.MissileSpawn=true;
                    missile.Missile.PauseFrames=0;
                    missile.Missile.TiltFrames=10;
                    missile.Missile.BodyLength=0;
                    patient.IsInLimbo=false;
                    patient.flying=true;
                    CHECK(!patient.Locomotion && patient.FootClass::Destination_Coord(nullptr)==patient.Center_Coord());
                    auto launch=[&]() {
                        auto* plane=new Probe;
                        plane->Class=&missile;
                        plane->House=&player;
                        plane->IsActive=true;
                        plane->Strength=100;
                        plane->PositionCoord=Coord(tile.CellID,512);
                        patient.PositionCoord=plane->PositionCoord+Coord(0,0,128);
                        plane->Locomotion=new RocketLocomotionClass;
                        CHECK(SUCCEEDED(plane->Locomotion->Link_To_Object(plane)));
                        plane->AircraftClass::Assign_Destination(&patient,true);
                        CHECK(plane->NavCom==&patient && Coord(plane->Locomotion->Destination())==patient.Center_Coord());
                        return plane;
                    };
                    M::Configure(&cfg,YR_TECHNO_AIRCRAFT,missile.Fetch_Heap_ID(),"A_FIXED_SHOT");
                    auto* fixed=launch();
                    const Coord point=patient.Center_Coord();
                    patient.PositionCoord=patient.PositionCoord+Coord(70,0,0);
                    CHECK(fixed->Locomotion->Process() && Coord(fixed->Locomotion->Destination())==point);
                    fixed->NavCom=nullptr;
                    fixed->Delete_Me();
                    GameExtensions::ConfigureRuleType(cfg,missile);
                    auto* plane=launch();
                    Kamikaze queue;
                    queue.Add(plane,&patient);
                    queue.UpdateTimer=0;
                    queue.Update();
                    CHECK(plane->TarCom==&patient && plane->MissionQueue==MISSION_ATTACK);
                    auto* motion=static_cast<RocketLocomotionClass*>(static_cast<ILocomotion*>(plane->Locomotion));
                    motion->AddRef();
                    YR::Tests::RocketChecks::Dive(*motion);
                    CHECK(YR::Tests::RocketChecks::Pitch(*motion)>1.56);
                    CHECK(motion->Process());
                    plane->NavCom=nullptr;
                    queue.UpdateTimer=0;
                    queue.Update();
                    CHECK(plane->TarCom==&tile && motion->Process());
                    queue.Remove(plane);
                    plane->NavCom=&patient;
                    patient.PositionCoord=plane->PositionCoord;
                    const int previous=deleted;
                    CHECK(!motion->Process() && deleted==previous+1);
                    motion->Release();
                    patient.IsInLimbo=limbo;
                    patient.flying=false;
                    patient.PositionCoord=oldPoint;
                    missile.Missile=priorRocket;
                    missile.MissileSpawn=priorSpawn;
                }
                auto* intercepted=static_cast<AircraftClass*>(missile.Create_One_Of(&player));
                intercepted->Strength=0;
                auto* motion=new RocketLocomotionClass;
                motion->AddRef();
                CHECK(SUCCEEDED(motion->Link_To_Object(intercepted)));
                const int before=deleted;
                CHECK(!motion->Process() && deleted==before+1);
                motion->Release();

                CHECK(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
                DWORD cookie{};
                CHECK(SUCCEEDED(CoRegisterClassObject(CLSID_BulletClass,new TClassFactory<BulletClass>,
                    CLSCTX_INPROC_SERVER,REGCLS_MULTIPLEUSE,&cookie)));
                BulletTypeClass shell("A_PAYLOAD");
                auto pitch=[&](const char* name) {
                    M::Configure(&cfg,YR_TECHNO_AIRCRAFT,standard.Fetch_Heap_ID(),name);
                    return M::InitialFacing(shell);
                };
                shell.Vertical=true;
                shell.IsVoxel=false;
                CHECK(!M::InitialFacing(shell) && pitch("A_PITCH3"));
                shell.Vertical=false;
                CHECK(!M::InitialFacing(shell) && pitch("A_PITCH2"));
                shell.IsVoxel=true;
                CHECK(!pitch("A_PITCH1") && pitch("A_PITCH0") && !M::facingActive);
                shell.IsVoxel=false;
                WarheadTypeClass splash("A_BLAST");
                WeaponTypeClass payload("A_FINAL");
                payload.Bullet=&shell;
                payload.WarheadPtr=&splash;
                splash.SpreadFactor=0.5f;
                payload.Attack=38;
                missile.DeathWeapon=&payload;
                missile.DeathWeaponDamageModifier=0.5;
                BlastWitness witness;
                witness.Class=&targetType;
                witness.House=&player;
                witness.IsActive=witness.IsDown=true;
                witness.IsInLimbo=false;
                witness.Strength=100;
                witness.PositionCoord=Coord(tile.CellID);
                auto* prior=tile.OccupierPtr;
                tile.OccupierPtr=&witness;
                const int rounds=Bullets.Count();
                auto* armed=static_cast<AircraftClass*>(missile.Create_One_Of(&player));
                armed->PositionCoord=witness.PositionCoord;
                const int identity=armed->Fetch_ID();
                armed->Strength=0;
                auto* flight=new RocketLocomotionClass;
                flight->AddRef(); // keep Process alive through the missile's deletion
                armed->Locomotion=flight; // death weapon queries AircraftClass::In_Air
                CHECK(SUCCEEDED(flight->Link_To_Object(armed)));
                CHECK(!flight->Process());
                flight->Release();
                CHECK(witness.hits==1 && witness.total==19 && witness.received==&splash && witness.attacker==identity);
                CHECK(deleted==before+2 && Bullets.Count()==rounds && !TargetTracker.Find_Index(identity));
                WarheadTypeClass impact("A_INTERCEPT");
                impact.SuppressUnitLost=true;
                auto* struck=static_cast<AircraftClass*>(missile.Create_One_Of(&player));
                struck->PositionCoord=witness.PositionCoord;
                struck->IsInLimbo=false;
                struck->Locomotion=new RocketLocomotionClass;
                CHECK(SUCCEEDED(struck->Locomotion->Link_To_Object(struck)));
                const int struckId=struck->Fetch_ID();
                int lethal=struck->Strength;
                CHECK(struck->Take_Damage(lethal,0,&impact,nullptr,true,true,nullptr)==RESULT_DESTROYED);
                tile.OccupierPtr=prior;
                CHECK(witness.hits==2 && witness.total==38 && witness.received==&splash && witness.attacker==struckId);
                CHECK(deleted==before+3 && Bullets.Count()==rounds && !TargetTracker.Find_Index(struckId));
                missile.DeathWeapon=nullptr;
                CHECK(SUCCEEDED(CoRevokeClassObject(cookie)));
                CoUninitialize();
            }
            {
                CHECK(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
                DWORD drive{},walk{},fly{};
                CHECK(SUCCEEDED(CoRegisterClassObject(CLSID_DriveLocomotion,new TClassFactory<DriveLocomotionClass>,
                    CLSCTX_INPROC_SERVER,REGCLS_MULTIPLEUSE,&drive)));
                CHECK(SUCCEEDED(CoRegisterClassObject(CLSID_WalkLocomotion,new TClassFactory<WalkLocomotionClass>,
                    CLSCTX_INPROC_SERVER,REGCLS_MULTIPLEUSE,&walk)));
                CHECK(SUCCEEDED(CoRegisterClassObject(CLSID_FlyerLocomotion,new TClassFactory<FlyLocomotionClass>,
                    CLSCTX_INPROC_SERVER,REGCLS_MULTIPLEUSE,&fly)));
                UnitTypeClass truck("A_HP_CAR");
                struct Recruit final : InfantryTypeClass {
                    using InfantryTypeClass::InfantryTypeClass;
                    mutable Random2Class beforeHealth{0};
                    ObjectClass* Create_One_Of(HouseClass* house) const override {
                        auto* copy=InfantryTypeClass::Create_One_Of(house);
                        // Constructors consume simulation randomness independently.
                        beforeHealth=Scen->RandomNumber;
                        return copy;
                    }
                } recruit("A_HP_MAN");
                AircraftTypeClass plane("A_HP_AIR");
                BuildingTypeClass fixed("A_HP_FIXED"),range("A_HP_RANGE"),zero("A_HP_ZERO");
                truck.Locomotor=CLSID_DriveLocomotion;
                recruit.Locomotor=CLSID_WalkLocomotion;
                plane.Locomotor=CLSID_FlyerLocomotion;
                truck.MaxStrength=recruit.MaxStrength=plane.MaxStrength=120;
                auto vat=[&](BuildingTypeClass& type) {
                    type.Cloning=true;
                    type.ToBuild=RTTI_NONE;
                    type.MaxStrength=500;
                    GameExtensions::ConfigureRuleType(cfg,type);
                };
                vat(fixed);
                vat(range);
                vat(zero);
                GameExtensions::ConfigureRuleType(cfg,truck);
                GameExtensions::ConfigureRuleType(cfg,recruit);
                GameExtensions::ConfigureRuleType(cfg,plane);
                {
                    UnitClass car(&truck,&player);
                    InfantryClass soldier(&recruit,&player);
                    AircraftClass air(&plane,&player);
                    CHECK(car.Strength==21+YR_TECHNO_UNIT && car.EstimatedHealth==car.Strength);
                    CHECK(soldier.Strength==21+YR_TECHNO_INFANTRY && soldier.EstimatedHealth==soldier.Strength);
                    CHECK(air.Strength==21+YR_TECHNO_AIRCRAFT && air.EstimatedHealth==air.Strength);
                    truck.MaxStrength=10;
                    CHECK(M::InitialStrength(truck)==10);
                    truck.MaxStrength=120;
                }
                {
                    UnitTypeClass before("A_MANAGED"),after("A_MANAGED_2");
                    WarheadTypeClass wh("A_CONTROL");
                    WeaponTypeClass first("A_LINK"),replacement("A_RELINK");
                    wh.MindControl=wh.Temporal=wh.Parasite=true;
                    first.WarheadPtr=replacement.WarheadPtr=&wh;
                    first.Attack=replacement.Attack=2;
                    first.InfiniteMindControl=replacement.InfiniteMindControl=false;
                    before.Locomotor=after.Locomotor=CLSID_DriveLocomotion;
                    before.MaxStrength=120;
                    after.MaxStrength=240;
                    before.Weapons[1].Weapon=&first;
                    after.Weapons[1].Weapon=&replacement;
                    UnitClass car(&before,&player);
                    auto* control=car.CaptureManager;
                    auto* temporal=car.TemporalImUsing;
                    auto* parasite=car.ParasiteImUsing;
                    CHECK(control && temporal && parasite);
                    car.Strength=car.EstimatedHealth=37;
                    car.CurrentMission=MISSION_GUARD;
                    car.MissionQueue=MISSION_MOVE;
                    const auto identity=Make(car);
                    const int owned=player.UQuantity.Peek(before.HeapID);
                    const int next=player.UQuantity.Peek(after.HeapID);
                    auto unchanged=[&] {
                        CHECK(!Convert_Actor_Type(car,after));
                        CHECK(car.Class==&before && car.Strength==37 && car.EstimatedHealth==37 &&
                            car.CaptureManager==control && car.TemporalImUsing==temporal &&
                            car.ParasiteImUsing==parasite && car.CurrentMission==MISSION_GUARD &&
                            car.MissionQueue==MISSION_MOVE && Make(car).registration==identity.registration);
                        CHECK(player.UQuantity.Peek(before.HeapID)==owned && player.UQuantity.Peek(after.HeapID)==next);
                    };
                    replacement.Attack=3;
                    unchanged();
                    replacement.Attack=2;
                    replacement.InfiniteMindControl=true;
                    unchanged();
                    replacement.InfiniteMindControl=false;
                    after.Weapons[1].Weapon=nullptr;
                    after.Weapons[0].Weapon=&replacement;
                    unchanged();
                    after.Weapons[0].Weapon=nullptr;
                    after.Weapons[1].Weapon=&replacement;
                    after.Spawns=&plane;
                    unchanged();
                    after.Spawns=nullptr;
                    after.Enslaves=&recruit;
                    unchanged();
                    after.Enslaves=nullptr;
                    after.AirstrikeTeam=1;
                    unchanged();
                    after.AirstrikeTeam=before.AirstrikeTeam;
                    after.Locomotor=CLSID_JumpjetLocomotion;
                    unchanged();
                    after.Locomotor=before.Locomotor;
                    CHECK(Convert_Actor_Type(car,after) && car.Class==&after && car.Strength==74 &&
                        car.EstimatedHealth==74 && car.House==&player && car.CaptureManager==control &&
                        car.TemporalImUsing==temporal && car.ParasiteImUsing==parasite &&
                        car.CurrentMission==MISSION_GUARD && car.MissionQueue==MISSION_MOVE &&
                        Make(car).registration==identity.registration);
                    CHECK(player.UQuantity.Peek(before.HeapID)==owned-1 && player.UQuantity.Peek(after.HeapID)==next+1);
                }
                {
                    InfantryTypeClass engineer("A_PENDING_ENG"),line("A_LINE");
                    engineer.MaxStrength=line.MaxStrength=100;
                    engineer.Locomotor=line.Locomotor=CLSID_WalkLocomotion;
                    engineer.IsEngineer=true;
                    InfantryClass builder(&engineer,&player);
                    const auto id=Make(builder);
                    builder.CurrentMission=MISSION_CAPTURE;
                    builder.CaptureFrames=4;
                    builder.CaptureBegan=Frame;
                    CHECK(!Convert_Actor_Type(builder,line) && builder.Class==&engineer &&
                        builder.CaptureFrames==4 && builder.CaptureBegan==Frame &&
                        builder.CurrentMission==MISSION_CAPTURE);
                    builder.CaptureFrames=0;
                    builder.CurrentMission=MISSION_MOVE;
                    builder.AutoDeployCell=1;
                    builder.AutoDeployDeadline=Frame+9;
                    CHECK(!Convert_Actor_Type(builder,line) && builder.Class==&engineer &&
                        builder.AutoDeployCell==1 && builder.AutoDeployDeadline==unsigned(Frame+9));
                    builder.AutoDeployCell=0;
                    CHECK(Convert_Actor_Type(builder,line) && builder.Class==&line &&
                        builder.CurrentMission==MISSION_MOVE && Make(builder).registration==id.registration);
                }
                struct Vat final : BuildingClass {
                    using BuildingClass::BuildingClass;
                    int calls{},hp{},estimate{};
                    uint64_t afterHealth{};
                    int Exit_Object(TechnoClass* copy,Cell) override {
                        ++calls;
                        hp=copy->Strength;
                        estimate=copy->EstimatedHealth;
                        afterHealth=Scen->RandomNumber.Diagnostic_State_Hash();
                        return 0; // exercise the blocked exit and discard path
                    }
                };
                auto clone=[&](BuildingTypeClass& type,int expected) {
                    Vat source(&type,&player);
                    CHECK(source.Strength==44 && source.EstimatedHealth==44);
                    source.IsActive=source.IsOn=true;
                    source.IsInLimbo=false;
                    source.CurrentMission=MISSION_GUARD;
                    source.MissionQueue=MISSION_NONE;
                    BuildingIndex::Synchronize(&source);
                    const auto count=Infantry.Count();
                    AresFactories::Clone(player,recruit);
                    auto rng=recruit.beforeHealth;
                    if (&type==&range) expected=int(120*(rng(25,75)/100.0));
                    CHECK(source.afterHealth==rng.Diagnostic_State_Hash());
                    CHECK(source.calls==1 && source.hp==expected && source.estimate==expected);
                    CHECK(Infantry.Count()==count);
                    source.IsInLimbo=true;
                    BuildingIndex::Synchronize(&source);
                };
                clone(fixed,45);
                clone(zero,1);
                clone(range,0);
                Session.Record=true;
                CHECK(M::InitialStrength(recruit)==120 && M::InitialStrength(fixed)==500);
                Session.Record=false;
                CHECK(M::InitialStrength(recruit)==21+YR_TECHNO_INFANTRY);
                BuildingTypeClass nativeVat("A_NATIVE_VAT");
                nativeVat.Cloning=true;
                nativeVat.ToBuild=RTTI_NONE;
                nativeVat.MaxStrength=500;
                CHECK(M::InitialStrength(nativeVat)==500);
                {
                    InfantryClass intact(&recruit,&player);
                    intact.Strength=intact.EstimatedHealth=63;
                    M::CloneStrength(nativeVat,intact);
                    CHECK(intact.Strength==63 && intact.EstimatedHealth==63);
                }
                CHECK(SUCCEEDED(CoRevokeClassObject(fly)) && SUCCEEDED(CoRevokeClassObject(walk)) &&
                    SUCCEEDED(CoRevokeClassObject(drive)));
                CoUninitialize();
            }
            {
                struct Rider final : InfantryClass {
                    int deaths{};
                    bool failExit{};
                    void Assign_Destination(AbstractClass* t,bool) override { NavCom=t; }
                    ~Rider() override { Class=nullptr; House=nullptr; IsInLimbo=true; }
                    void RegisterDestruction(TechnoClass*) override { ++deaths; IsActive=false; }
                    void Delete_Me() override { IsActive=false; }
                    bool Limbo() override { IsInLimbo=true; return true; }
                    bool Unlimbo(const Coord&,Dir256) override { if (failExit) return false; IsInLimbo=false; return true; }
                    void Scatter(const Coord&,bool,bool) override {}
                    void QueueMission(MissionType m,bool) override { CurrentMission=m; }
                    MoveType Can_Enter_Cell(const CellClass*,FacingType,int,const CellClass*,bool) const override {return MOVE_OK;}
                };
                struct Crew final : InfantryTypeClass {
                    using InfantryTypeClass::InfantryTypeClass;
                    mutable Rider* created{};
                    ObjectClass* Create_One_Of(HouseClass* owner) const override {
                        created=new Rider;
                        created->Class=const_cast<Crew*>(this);
                        created->House=owner;
                        created->IsActive=true;
                        return created;
                    }
                };
                struct Truck final : UnitClass {
                    bool flying{};
                    bool In_Air() const override { return flying; }
                    Crew* crew{};
                    int How_Many_Survivors() const override { return crew ? 1 : 0; }
                    const InfantryTypeClass* Crew_Type() const override { return crew; }
                    ~Truck() override { Class=nullptr; House=nullptr; IsInLimbo=true; }
                    bool Captured(HouseClass* next,bool) override { House=next; return true; }
                    int Get_Height_AGL() const override { return 0; }
                    void Guard() override { CurrentMission=MISSION_HARMLESS; }
                };
                struct Case {
                    HouseTypeClass faction{"A_PASSIVE"};
                    HouseClass recipient{&faction};
                    InfantryTypeClass pilot{"A_OPERATOR"},person{"A_OCCUPANT"};
                    UnitTypeClass model{"A_KEEP_SEATS"},other{"A_NO_TAG"};
                    Truck truck;
                    Crew crew{"A_TAG_CREW"};
                    Rider head,middle,tail;
                    CCINIClass ini;
                };
                auto sample=std::make_unique<Case>();
                auto& [faction,recipient,pilot,person,model,plain,bus,crew,head,middle,tail,ini]=*sample;
                ini.Put_String(model.Name(),"Operator",pilot.Name());
                CHECK(model.TechnoTypeClass::Read_INI(ini));
                model.MaxStrength=100;
                model.MaxPassengers=4;
                model.Organic=model.Natural=false;
                model.DriverMinHealth=1.0;
                bus.Class=&model;
                bus.House=&player;
                bus.Strength=50;
                bus.IsActive=true;
                bus.Deactivated=true;
                bus.IsInLimbo=false;
                bus.ObjectClass::Set_Coord(Coord(tile.CellID));
                faction.IsMultiplayPassive=true;
                // Exercise the live entry event. Raw cargo restoration must not heal.
                pilot.MaxStrength=90;
                person.MaxStrength=80;
                model.EnterTransportSound=-1;
                GameExtensions::ConfigureRuleType(cfg,person);
                auto med=[&](InfantryTypeClass& kind,int hp,int want,bool raw=false) {
                    head.Class=&kind;
                    head.House=&player;
                    head.IsActive=true;
                    head.Transporter=&bus;
                    head.Strength=hp;
                    head.EstimatedHealth=7;
                    if (raw) bus.Cargo.Attach(&head);
                    else bus.AddPassenger(&head);
                    CHECK(head.Strength==want && head.EstimatedHealth==(want==hp ? 7 : want));
                    head.Strength=13;
                    CHECK(bus.Cargo.Detach_Object()==&head && head.Strength==13);
                    head.Transporter=nullptr;
                };
                med(pilot,12,12);
                {
                    struct Part final : PlacementActor<UnitClass> {
                        bool flying{};
                        int moves{};
                        Coord where{};
                        bool force{}, urgent{};
                        bool In_Air() const override { return flying; }
                        void Scatter(const Coord& pos,bool f,bool u) override {
                            ++moves; where=pos; force=f; urgent=u; CurrentMission=MISSION_GUARD;
                        }
                    } child,parent;
                    for (auto* part : {&child,&parent}) {
                        part->Class=&model;
                        part->House=&player;
                        part->Strength=75;
                        part->IsActive=true;
                        part->IsInLimbo=false;
                        part->CurrentMission=MISSION_MOVE;
                    }
                    auto* previousOccupier=tile.OccupierPtr;
                    tile.OccupierPtr=&child;
                    const Coord threat(66,44,22);
                    auto links=input;
                    links.command=TestScatter;
                    links.actor=Make(parent);
                    links.rider=Make(child);
                    api->set(&links);
                    CHECK(M::scatterActive && !child.Can_Scatter() && parent.Can_Scatter());
                    parent.flying=true;
                    tile.Incoming(threat,true,true,false);
                    CHECK(!child.moves && !parent.moves && parent.CurrentMission==MISSION_MOVE);
                    parent.flying=false;
                    tile.Incoming(threat,true,true,false);
                    CHECK(parent.moves==1 && !child.moves && parent.force && parent.urgent && parent.where==threat);
                    ++links.actor.registration;
                    api->set(&links);
                    tile.Incoming(threat,false,true,false);
                    CHECK(child.moves==1 && parent.moves==1 && child.Can_Scatter());
                    links.actor=links.rider;
                    api->set(&links);
                    CHECK(child.Can_Scatter());
                    links.actor=Make(parent);
                    api->set(&links);
                    parent.IsInLimbo=true;
                    tile.Incoming(threat,false,true,false);
                    CHECK(child.moves==2 && parent.moves==1);
                    parent.IsInLimbo=false;
                    api->set(&input);
                    tile.Incoming(threat,false,true,false);
                    CHECK(child.moves==3 && parent.moves==1 && child.Can_Scatter());
                    tile.OccupierPtr=previousOccupier;
                }
                {
                    auto policy=[&](const char* name) { M::Configure(&cfg,YR_TECHNO_UNIT,model.Fetch_Heap_ID(),name); };
                    auto board=[&](Rider& who,HouseClass& owner) {
                        who.Class=&pilot;
                        who.House=&owner;
                        who.IsActive=true;
                        who.Strength=33;
                        who.Transporter=&bus;
                        who.IsInTransport=true;
                        bus.AddPassenger(&who);
                    };
                    const auto points=player.PointTotal;
                    const auto otherPoints=recipient.PointTotal;
                    policy("A_SYNC");
                    board(head,recipient);
                    board(middle,player);
                    CHECK(head.House==&player && head.PassengerOriginalHouse==&recipient &&
                        middle.House==&player && middle.PassengerOriginalHouse==&player);
                    bus.Set_Owner(&recipient);
                    CHECK(head.House==&recipient && middle.House==&recipient && middle.PassengerOriginalHouse==&player);
                    bus.Set_Owner(&player);
                    CHECK(head.House==&player && middle.House==&player && head.PassengerOriginalHouse==&recipient);
                    head.failExit=true;
                    CHECK(!bus.Cargo.TryUnload(bus,head,tile,false) && bus.Cargo.How_Many()==2 &&
                        middle.Next==&head && head.House==&player && head.PassengerOriginalHouse==&recipient);
                    head.failExit=false;
                    CHECK(bus.Cargo.TryUnload(bus,head,tile,false) && head.House==&recipient &&
                        !head.PassengerOriginalHouse && !head.Transporter && !middle.Next);
                    bus.Set_Owner(&recipient);
                    bus.Kill_Cargo(nullptr);
                    CHECK(middle.deaths==1 && middle.House==&player && !middle.PassengerOriginalHouse && !bus.Cargo.How_Many());
                    middle.deaths=0;
                    middle.Transporter=nullptr;
                    middle.IsInTransport=false;
                    middle.IsActive=true;
                    bus.Set_Owner(&player);
                    policy("A_KEEP");
                    board(head,recipient);
                    CHECK(head.House==&player && !head.PassengerOriginalHouse);
                    CHECK(bus.Cargo.TryUnload(bus,head,tile,false) && head.House==&player);
                    policy("A_UNSYNC");
                    board(head,recipient);
                    CHECK(head.House==&recipient && !head.PassengerOriginalHouse);
                    CHECK(bus.Cargo.TryUnload(bus,head,tile,false) && head.House==&recipient);
                    CHECK(player.PointTotal==points && recipient.PointTotal==otherPoints);
                    head.House=&player;
                    head.IsInLimbo=true;
                    policy("A_RESET");
                }
                AnimTypeClass hideA("A_CLOAK_A"),hideB("A_CLOAK_B");
                double cap=0;
                {
                    const auto rank=bus.Veterancy;
                    const auto saved=head.Veterancy;
                    const bool crusher=model.IsCrusher,omni=model.OmniCrusher;
                    const auto zone=model.MZone;
                    const bool deployed=head.Uncrushable;
                    model.IsCrusher=model.OmniCrusher=false;
                    model.MZone=MZONE_NORMAL;
                    head.House=&recipient;
                    head.Class=&person;
                    head.Uncrushable=false;
                    bus.Veterancy.Set_Rookie(true);
                    head.Veterancy.Set_Rookie(true);
                    M::Configure(&cfg,YR_TECHNO_UNIT,model.Fetch_Heap_ID(),"A_POWER");
                    M::Configure(&cfg,YR_TECHNO_INFANTRY,person.Fetch_Heap_ID(),"A_ARMOR");
                    CHECK(M::CrushLevels(model) && M::CrushLevels(person) && !M::CrushFor(model));
                    CHECK(!CrushPolicy::Enabled(bus,model) && !head.IsCrushable(&bus));
                    model.IsCrusher=true;
                    CHECK(CrushPolicy::Enabled(bus,model) && !head.IsCrushable(&bus));
                    model.IsCrusher=false;
                    bus.Veterancy.Set_Veteran(true);
                    CHECK(CrushPolicy::Enabled(bus,model) && !head.IsCrushable(&bus));
                    CHECK(!CrushPolicy::Through(bus,model) && !CrushPolicy::Aggressive(bus,model));
                    OverlayTypeClass sand("A_SAND"),wall("A_WALL");
                    wall.IsWall=true;
                    wall.IsCrushable=false;
                    CHECK(wall.HeapID!=OVERLAY_SANDBAG_WALL &&
                        !CrushPolicy::Overlay(bus,model,wall,true) && !CrushPolicy::Overlay(bus,model,wall,false));
                    model.MZone=MZONE_CRUSHER_ALL;
                    CHECK(CrushPolicy::Overlay(bus,model,wall,true) && CrushPolicy::Overlay(bus,model,wall,false));
                    model.MZone=MZONE_NORMAL;
                    wall.IsCrushable=true;
                    CHECK(CrushPolicy::Overlay(bus,model,wall,true) && CrushPolicy::Overlay(bus,model,wall,false));
                    wall.IsCrushable=false;
                    head.Veterancy.Set_Veteran(true);
                    head.Uncrushable=true;
                    CHECK(head.IsCrushable(&bus));
                    head.Uncrushable=false;
                    CHECK(!head.IsCrushable(&bus));
                    bus.Veterancy.Set_Elite(true);
                    CHECK(head.IsCrushable(&bus) && !bus.IsCrushable(&bus));
                    CHECK(CrushPolicy::Overlay(bus,model,wall,true) && CrushPolicy::Overlay(bus,model,wall,false));
                    {
                        struct Victim final : InfantryClass {
                            int destroyed{},credited{};
                            ~Victim() override { Class=nullptr; House=nullptr; IsInLimbo=true; }
                            void Destroy() override { ++destroyed; }
                            void RegisterDestruction(TechnoClass*) override { ++credited; }
                            bool Mark(MarkType) override { return true; }
                            bool Limbo() override { IsInLimbo=true; return true; }
                            void Delete_Me() override { IsActive=false; }
                        } victim;
                        victim.Class=&person;
                        victim.House=&recipient;
                        victim.IsInLimbo=false;
                        victim.IsActive=true;
                        victim.Strength=80;
                        victim.ObjectClass::Set_Coord(Coord(tile.CellID));
                        auto* prior=tile.OccupierPtr;
                        tile.OccupierPtr=&victim;
                        bus.Veterancy.Set_Veteran(true);
                        bus.Overrun_Square(tile.CellID,false);
                        CHECK(victim.IsActive && !victim.destroyed && !victim.credited);
                        bus.Veterancy.Set_Elite(true);
                        bus.Overrun_Square(tile.CellID,false);
                        CHECK(!victim.IsActive && victim.IsInLimbo && victim.destroyed==1 && victim.credited==1);
                        tile.OccupierPtr=prior;
                    }
                    CHECK(CrushPolicy::Through(bus,model) && CrushPolicy::Through(bus,model,true) &&
                        CrushPolicy::Aggressive(bus,model));
                    head.IronCurtainTimer=5;
                    CHECK(!head.IsCrushable(&bus));
                    head.IronCurtainTimer=0;
                    head.House=&player;
                    CHECK(!head.IsCrushable(&bus));
                    head.House=&recipient;
                    head.Veterancy.Set_Elite(true);
                    head.Uncrushable=true;
                    CHECK(!head.IsCrushable(&bus));
                    head.Uncrushable=false;
                    CHECK(head.IsCrushable(&bus));
                    bus.Veterancy.Set_Rookie(true);
                    model.OmniCrusher=true;
                    CHECK(CrushPolicy::Aggressive(bus,model) && !CrushPolicy::Through(bus,model,true) &&
                        !head.IsCrushable(&bus));
                    M::Configure(&cfg,YR_TECHNO_INFANTRY,person.Fetch_Heap_ID(),"A_PLAIN");
                    CHECK(!M::CrushLevels(person));
                    head.Class=&pilot;
                    head.House=&player;
                    head.Uncrushable=deployed;
                    head.Veterancy=saved;
                    bus.Veterancy=rank;
                    model.IsCrusher=crusher;
                    model.OmniCrusher=omni;
                    model.MZone=zone;
                }
                M::Configure(&cfg,YR_TECHNO_UNIT,model.Fetch_Heap_ID(),"A_NOSLOW");
                CHECK(!M::CrushLevels(model));
                CHECK(!M::CrushCap(model,cap) && M::CrushStep(model,true,-.02f)==-.02f);
                CHECK(M::CrushStep(model,false,-.05f)==0);
                M::Configure(&cfg,YR_TECHNO_UNIT,model.Fetch_Heap_ID(),"A_MOTION");
                CHECK(M::CrushCap(model,cap) && cap==.625 && M::CrushStep(model,false,-.05f)==-.125f);
                CHECK(!M::CrushStep(model,true,-.02f) && M::CrushFor(model)->extra==.03125f);
                CHECK(M::CrushCap(plain,cap) && cap==.2 && M::CrushStep(plain,true,-.02f)==-.02f);
                CHECK(M::CloakFlag(model,YR_HIDE_LOW_HP) && M::CloakFlag(model,YR_HIDE_EJECT) && M::CloakFlag(model,YR_HIDE_CRUSH));
                {
                    auto expected=Scen->RandomNumber;
                    CHECK(M::CloakAnimation(plain,true)==-1 && M::CloakAnimation(model,false)==hideA.Fetch_Heap_ID());
                    const int pick=expected(0,1);
                    CHECK(M::CloakAnimation(model,true)==(pick ? hideA : hideB).Fetch_Heap_ID());
                    CHECK(Scen->RandomNumber(0,65535)==expected(0,65535));
                    auto* priorOccupier=tile.OccupierPtr;
                    tile.OccupierPtr=&bus;
                    bus.Cloak=CLOAKED;
                    tile.Shimmer();
                    CHECK(bus.Cloak==CLOAKED);
                    bus.Cloak=UNCLOAKED;
                    tile.OccupierPtr=priorOccupier;
                }
                CHECK(M::Movement(model,YR_MOVE_SINK_SPEED,5)==11 && !M::Movement(model,YR_MOVE_SINKABLE,1));
                CHECK(!M::Movement(model,YR_MOVE_SQUID_SINK,1) && M::Movement(plain,YR_MOVE_SQUID_SINK,1));
                CheckParasitePolicy(cfg,player,model,person,Coord(tile.CellID));
                CheckSquidRelease(player,model,false);
                CheckSquidRelease(player,plain,true);
                CHECK(M::Movement(model,YR_MOVE_JET_SPEED_TYPE,SPEED_HOVER)==SPEED_WINGED);
                CHECK(M::Movement(model,YR_MOVE_JET_PREDICT,0) && M::Movement(model,YR_MOVE_JET_NO_STOP,0));
                CHECK(M::Movement(model,YR_MOVE_JET_IGNORE_BUILDINGS,0));
                {
                    float forward=0,side=0;
                    CHECK(!M::JetTilt(model,0,1,100,forward,side));
                    CHECK(M::JetTilt(model,32,0,-16384,forward,side) && forward>.392f && forward<.394f && side<-.196f && side>-.197f);
                    CHECK(M::JetTilt(model,9999,1,32000,forward,side) && forward>1.57f && forward<1.571f && side==forward);
                    M::Configure(&cfg,YR_TECHNO_INFANTRY,person.Fetch_Heap_ID(),"A_SEATED");
                    head.Class=&person;
                    head.Transporter=&bus;
                    WeaponTypeClass weapon("A_CABIN");
                    weapon.FireWhileMoving=true;
                    CHECK(M::CabinDamage(head,20,2.)==15 && M::CabinDamage(head,-20,2.)==-15);
                    CHECK(M::CabinRange(head,512,2)==1536 && M::CabinRange(head,INT_MAX,2)==INT_MAX);
                    CHECK(M::CabinFlag(model,YR_CABIN_NO_SHARE) && M::CabinFlag(model,YR_CABIN_NO_DECLOAK));
                    CHECK(M::CabinFlag(model,YR_CABIN_TRANSPORT_RANGE_MODIFIERS));
                    CHECK(!M::CabinAllows(head,weapon));
                    bus.Deactivated=false;
                    bus.IsAttackedByLocomotor=true;
                    CHECK(!M::CabinAllows(head,weapon));
                    bus.IsAttackedByLocomotor=false;
                    CHECK(M::CabinAllows(head,weapon));
                    auto* jet=new JumpjetLocomotionClass;
                    bus.Locomotion=jet;
                    CHECK(SUCCEEDED(jet->Link_To_Object(&bus)));
                    YR::Tests::JumpjetChecks::Cruise(*jet,Coord(Cell(4,10)));
                    CHECK(!M::CabinAllows(head,weapon));
                    CellClass strip[5];
                    CellClass* oldStrip[5]{};
                    for (int i=0;i<5;++i) {
                        strip[i].CellID=Cell(9-i,10);
                        oldStrip[i]=Map.Array[slot-1-i];
                        Map.Array[slot-1-i]=&strip[i];
                    }
                    model.BalloonHover=true;
                    CHECK(!M::BalloonPath(bus));
                    const auto savedPathing=Rule->BalloonHoverPathingFix;
                    Rule->BalloonHoverPathingFix=1;
                    CHECK(M::BalloonPath(bus,true) && !M::BalloonPath(bus));
                    bus.flying=true;
                    CHECK(M::BalloonPath(bus));
                    Rule->BalloonHoverPathingFix=0;
                    CHECK(!M::BalloonPath(bus,true) && !M::BalloonPath(bus));
                    Rule->BalloonHoverPathingFix=savedPathing;
                    CHECK(M::BalloonPath(bus));
                    strip[4].Height=6;
                    CHECK(jet->Desired_Flight_Level()==strip[4].Occupier_Height() && strip[4].Occupier_Height()>0);
                    CHECK(bus.Can_Enter_Cell(&strip[4],FACING_NONE,0,nullptr,true)==MOVE_OK);
                    auto* oldNav=static_cast<AbstractClass*>(bus.NavCom);
                    const Coord overCliff(strip[4].CellID);
                    jet->Move_To(overCliff);
                    CHECK(bus.NavCom==&strip[4] && Coord(jet->Head_To_Coord())==overCliff);
                    bus.NavCom=oldNav;
                    bus.flying=false;
                    model.BalloonHover=false;
                    strip[2].IsUnderBridge=true;
                    strip[4].Height=0;
                    CHECK(jet->Desired_Flight_Level()>=BRIDGE_LEPTON_HEIGHT);
                    Map.Array[slot-2]=nullptr;
                    CHECK(jet->Desired_Flight_Level()<BRIDGE_LEPTON_HEIGHT);
                    for (int i=0;i<5;++i) Map.Array[slot-1-i]=oldStrip[i];
                    bus.Locomotion=nullptr;
                    head.Transporter=nullptr;
                    bus.Deactivated=true;
                    M::Configure(&cfg,YR_TECHNO_INFANTRY,person.Fetch_Heap_ID(),"A_RESET");
                }
                Session.Record=true;
                CHECK(M::Movement(model,YR_MOVE_SINK_SPEED,5)==5);
                Session.Record=false;
                M::Configure(&cfg,YR_TECHNO_UNIT,model.Fetch_Heap_ID(),"A_MED_EXCEPT");
                CHECK(!M::MovementFor(model) && !M::CabinFor(model) && !M::jetTiltActive);
                CHECK(!M::CrushFor(model) && !M::CloakFlag(model,YR_HIDE_BLOCKED) && M::CloakAnimation(model,false)==-1);
                CHECK(M::boardingHealActive);
                med(pilot,12,90);
                med(person,12,12);
                med(pilot,90,90);
                med(pilot,110,110);
                med(pilot,0,0);
                med(pilot,12,12,true);
                M::Configure(&cfg,YR_TECHNO_UNIT,model.Fetch_Heap_ID(),"A_MED_ONLY");
                med(person,12,80);
                med(pilot,12,12);
                M::Configure(&cfg,YR_TECHNO_UNIT,model.Fetch_Heap_ID(),"A_RESET");
                CHECK(!M::boardingHealActive);
                med(person,12,12);
                auto board=[&](Rider& m,InfantryTypeClass& kind) {
                    m.Class=&kind;
                    m.House=&player;
                    m.IsActive=true;
                    m.Strength=30;
                    m.Transporter=&bus;
                    bus.Cargo.Attach(&m);
                };
                board(tail,person);
                board(middle,pilot);
                board(head,person);
                CHECK(M::Survivors(model)==YR_SURVIVOR_DEFAULT);
                GameExtensions::ConfigureRuleType(cfg,model);
                GameExtensions::ConfigureRuleType(cfg,plain);
                CHECK(M::Survivors(model)==(YR_DRIVER_KEEP_PASSENGERS|YR_DRIVER_KILL_PASSENGERS|YR_SURVIVOR_TAG_PASSENGERS));
                CHECK(!M::Survivors(plain));
                CHECK(AresStatus::RemoveDriver(bus,&recipient));
                CHECK(bus.DriverKilled && bus.House==&recipient && middle.deaths==1 && !middle.Transporter);
                CHECK(bus.Cargo.How_Many()==2 && bus.Cargo.Attached_Object()==&head &&
                    head.Next==&tail && !tail.Next && !middle.Next && head.Transporter==&bus && tail.Transporter==&bus);
                CHECK(!AresStatus::RemoveDriver(bus,&enemy) && !head.deaths && !tail.deaths);
                bus.DriverKilled=false;
                bus.House=&player;
                faction.IsMultiplayPassive=false;
                CHECK(AresStatus::RemoveDriver(bus,&recipient));
                CHECK(!bus.DriverKilled && !bus.Cargo.How_Many() && head.deaths==1 && tail.deaths==1 &&
                    !head.Transporter && !tail.Transporter);
                bus.House=&player;
                bus.Deactivated=false;
                model.Crashable=model.JumpJet=false;
                model.PassengerChance[2-bus.Veterancy.Remaining_Levels()]=-1;
                auto tagType=std::make_unique<TagTypeClass>("A_PARENT");
                tagType->FirstTrigger=new TriggerTypeClass("A_INHERIT");
                tagType->FirstTrigger->Set_To_Inherit(true);
                auto tag=std::make_unique<TagClass>(tagType.get());
                CHECK(bus.Attach_Tag(tag.get()) && tag->Is_To_Inherit());
                const auto bounds=Map.LocalRect;
                Map.LocalRect=Map.PlayRect;
                const auto attached=tag->AttachCount;
                bus.crew=&crew;
                crew.MaxStrength=60;
                model.PilotChance[2-bus.Veterancy.Remaining_Levels()]=100;
                const auto escape=[&](bool thief,bool inherits) {
                    bus.SurvivorsDone=false;
                    if (thief) {
                        crew.IsVehicleThief=true;
                        crew.HijackerOneTime=false;
                        bus.EnteredByInfType=crew.HeapID;
                        bus.HijackerHouse=&player;
                        bus.HijackerHealth=40;
                    }
                    bus.Spawn_Survivors(nullptr,false,thief,false);
                    CHECK(crew.created && crew.created->IsActive && !crew.created->IsInLimbo);
                    CHECK(crew.created->Tag==(inherits ? tag.get() : nullptr));
                    crew.created->Attach_Tag(nullptr);
                    delete crew.created;
                    crew.created=nullptr;
                    CHECK(tag->AttachCount==attached);
                };
                escape(false,false);
                escape(true,false);
                board(head,person);
                bus.Spawn_Survivors(nullptr,false,true,false);
                CHECK(!head.IsInLimbo && head.IsActive && !head.Transporter && head.Tag==tag.get());
                CHECK(tag->AttachCount==attached+1);
                head.Attach_Tag(nullptr);
                tagType->FirstTrigger->Set_To_Inherit(false);
                board(tail,person);
                bus.Spawn_Survivors(nullptr,false,true,false);
                CHECK(!tail.IsInLimbo && !tail.Tag && tag->AttachCount==attached);
                tagType->FirstTrigger->Set_To_Inherit(true);
                M::Configure(&cfg,YR_TECHNO_UNIT,model.Fetch_Heap_ID(),"A_RESET");
                board(head,person);
                bus.Spawn_Survivors(nullptr,false,true,false);
                CHECK(!head.IsInLimbo && !head.Tag && M::Survivors(model)==YR_SURVIVOR_DEFAULT);
                escape(false,true);
                escape(true,true);
                bus.Attach_Tag(nullptr);
                Map.LocalRect=bounds;
                M::Configure(&cfg,YR_TECHNO_UNIT,plain.Fetch_Heap_ID(),"A_RESET");
                CHECK(!M::survivorsActive);
            }
            {
                struct Worker final : InfantryClass {
                    int captures{},guards{},cheers{},deaths{};
                    bool Captured(HouseClass* receiver,bool) override {
                        ++captures;
                        House=receiver;
                        return true;
                    }
                    void Guard() override { ++guards; }
                    void Cheer(bool) override { ++cheers; }
                    ResultType Take_Damage(int& damage,int distance,const WarheadTypeClass* wh,TechnoClass* src,
                                           bool force,bool crew,HouseClass* other) override {
                        CHECK(damage==Strength && !distance && wh==Rule->C4Warhead && !src && force && !crew && !other);
                        ++deaths;
                        return RESULT_DESTROYED;
                    }
                    ~Worker() override { IsInLimbo=true; Class=nullptr; House=nullptr; }
                };
                struct Case {
                    InfantryTypeClass killer{"A_FREE_1"},master{"A_FREE_2"},neutral{"A_FREE_3"},die{"A_FREE_4"};
                    Worker worker;
                    Vehicle attacker;
                    SlaveManagerClass manager;
                };
                auto sample=std::make_unique<Case>();
                auto& [killer,master,neutral,die,worker,attacker,manager]=*sample;
                const auto savedSide=country.Side;
                const bool active=GameActive;
                country.Side=SIDE_NONE;
                attacker.Class=&type;
                attacker.House=&enemy;
                attacker.IsActive=worker.IsActive=true;
                attacker.IsInLimbo=worker.IsInLimbo=false;
                attacker.Strength=worker.Strength=60;
                auto* node=new SlaveManagerClass::SlaveControl;
                CHECK(manager.SlaveNodes.Add(node));
                const auto release=[&](InfantryTypeClass& kind,TechnoClass* source,HouseClass* expected) {
                    worker.Class=&kind;
                    worker.House=&player;
                    worker.captures=worker.guards=worker.cheers=worker.deaths=0;
                    worker.SlaveOwner=manager.Owner=&actor;
                    node->Slave=&worker;
                    node->State=1;
                    GameActive=true;
                    ++ScenarioInit;
                    manager.Killed(source,&enemy);
                    manager.Killed(source,&enemy);
                    --ScenarioInit;
                    GameActive=active;
                    CHECK(!manager.Owner && !node->Slave && !worker.SlaveOwner && node->State==6);
                    if (expected) {
                        CHECK(worker.House==expected && worker.captures==1 && worker.guards==1 &&
                            worker.cheers==1 && !worker.deaths);
                    } else {
                        CHECK(worker.deaths==1 && !worker.captures && !worker.guards && !worker.cheers);
                    }
                };
                release(master,nullptr,&enemy);
                GameExtensions::ConfigureRuleType(cfg,killer);
                GameExtensions::ConfigureRuleType(cfg,master);
                GameExtensions::ConfigureRuleType(cfg,neutral);
                GameExtensions::ConfigureRuleType(cfg,die);
                release(master,&attacker,&player);
                release(killer,&attacker,&enemy);
                release(die,&attacker,nullptr);
                if (SideClass::From_Name("Civilian")==SIDE_NONE) {
                    release(killer,nullptr,nullptr);
                    release(neutral,&attacker,&enemy);
                }
                {
                    auto civilians=std::make_unique<SideClass>("Civilian");
                    auto faction=std::make_unique<HouseTypeClass>("A_CIV");
                    faction->Side=SideClass::From_Name("Civilian");
                    auto freed=std::make_unique<HouseClass>(faction.get());
                    release(neutral,&attacker,freed.get());
                    release(killer,nullptr,freed.get());
                }
                Session.Record=true;
                release(die,nullptr,&enemy);
                Session.Record=false;
                M::Configure(&cfg,YR_TECHNO_INFANTRY,master.Fetch_Heap_ID(),"A_RESET");
                release(master,&attacker,&enemy);
                M::Configure(&cfg,YR_TECHNO_INFANTRY,neutral.Fetch_Heap_ID(),"A_RESET");
                M::Configure(&cfg,YR_TECHNO_INFANTRY,die.Fetch_Heap_ID(),"A_RESET");
                M::Configure(&cfg,YR_TECHNO_INFANTRY,killer.Fetch_Heap_ID(),"A_RESET");
                CHECK(!M::slaveRulesActive);
                country.Side=savedSide;
            }
            {
                struct Editor {
                    bool editing=true,EnableOverflow=true;
                    int removals{};
                    bool Is_Edit() const { return editing; }
                    void Remove_Edit() { editing=false; ++removals; }
                    void Clear_Overflow_Buf() { EnableOverflow=false; }
                } editor;
                GameExtensions::Client::LocalDraft draft{1,2,true};
                CHECK(!draft.CancelIfExpired(editor,true,1,2));
                CHECK(draft.CancelIfExpired(editor,true,3,2) && !editor.EnableOverflow);
                CHECK(!draft.CancelIfExpired(editor,false,3,2) && editor.removals==1);
                editor.editing=true;
                CHECK(!draft.CancelIfExpired(editor,false,3,2) && editor.editing);
                draft={3,2,true};
                CHECK(draft.CancelIfExpired(editor,false,3,2));
                editor.editing=true;
                draft={3,2,true};
                CHECK(draft.CancelIfExpired(editor,true,3,4));
                struct ReserveSite final : BuildingClass {
                    bool refuse{},redirect{};
                    int hellos{};
                    RadioMessageType Receive_Message(RadioClass* from,RadioMessageType msg,RadioMessageParam& param) override {
                        if (msg==RADIO_CAN_LOAD) return RADIO_ROGER;
                        if (msg==RADIO_HELLO) {
                            ++hellos;
                            if (refuse) return RADIO_NEGATIVE;
                            if (redirect) static_cast<UnitClass*>(from)->MissionQueue=MISSION_MOVE;
                        }
                        return RadioClass::Receive_Message(from,msg,param);
                    }
                    ~ReserveSite() override { IsInLimbo=true; Class=nullptr; House=nullptr; }
                };
                struct Case {
                    TiberiumClass ore{"A_ORE"},gems{"A_GEMS"};
                    BuildingTypeClass refinery{"A_BANK"};
                    UnitTypeClass truck{"A_QUICK"};
                    ReserveSite bank;
                    Vehicle miner;
                };
                auto sample=std::make_unique<Case>();
                auto& [ore,gems,refinery,truck,bank,miner]=*sample;
                const int s1=ore.HeapID,s2=gems.HeapID;
                CHECK(s1>=0 && s2>s1 && s2<4);
                if (s1>=0 && s2>s1 && s2<4) {
                    ore.CreditValue=10;
                    gems.CreditValue=25;
                    truck.Harvester=true;
                    truck.Weeder=false;
                    refinery.UseStorage=false;
                    CHECK(truck.Dock.Add(&refinery));
                    bank.Class=&refinery;
                    miner.Class=&truck;
                    miner.House=bank.House=&player;
                    miner.IsActive=bank.IsActive=true;
                    miner.IsInLimbo=bank.IsInLimbo=false;
                    miner.Strength=bank.Strength=50;
                    miner.ObjectClass::Set_Coord(Coord(tile.CellID));
                    CellClass adjacent;
                    adjacent.CellID=Cell(11,10);
                    auto* saved=Map.Array[slot+1];
                    Map.Array[slot+1]=&adjacent;
                    bank.ObjectClass::Set_Coord(Coord(adjacent.CellID));
                    adjacent.OccupierPtr=&bank;
                    const bool active=GameActive,human=player.IsHuman;
                    const auto income=country.IncomeMult;
                    const auto purifiers=player.NumOrePurifiers;
                    const int balance=player.Credits;
                    const auto points=player.PointTotal;
                    player.BQuantity.Increment(refinery.HeapID);
                    player.IsHuman=true;
                    player.NumOrePurifiers=0;
                    country.IncomeMult=1;
                    GameActive=true;
                    miner.CurrentMission=MISSION_HARVEST;
                    miner.Status=2; // FINDHOME
                    miner.NavCom=&bank;
                    miner.Storage.Increase_Amount(3,s1);
                    miner.Storage.Increase_Amount(2,s2);
                    miner.MissionQueue=MISSION_NONE;
                    CHECK(!M::TryQuickUnload(miner));
                    miner.NavCom=nullptr;
                    bank.SetLinkCount(1);
                    miner.SetLinkCount(1);
                    refinery.IsRefinery=true;
                    CHECK(!M::ReserveDock(miner,bank) && !bank.hellos);
                    M::Configure(&cfg,YR_TECHNO_UNIT,truck.Fetch_Heap_ID(),"A_DOCK");
                    CHECK(M::reserveDockActive && !M::QuickRule(truck).receipt);
                    bank.RadioLinks[0]=&actor;
                    CHECK(!M::ReserveDock(miner,bank) && !bank.hellos && bank.ContainsLink(&actor));
                    bank.RadioLinks[0]=nullptr;
                    bank.refuse=true;
                    CHECK(!M::ReserveDock(miner,bank) && bank.hellos==1 && !miner.HasAnyLink() && !bank.HasAnyLink());
                    bank.refuse=false;
                    miner.MissionQueue=MISSION_MOVE;
                    CHECK(!M::ReserveDock(miner,bank) && bank.hellos==1);
                    miner.MissionQueue=MISSION_NONE;
                    bank.redirect=true;
                    CHECK(M::ReserveDock(miner,bank)<0 && miner.MissionQueue==MISSION_MOVE &&
                        !miner.HasAnyLink() && !bank.HasAnyLink() && bank.hellos==2);
                    bank.redirect=false;
                    miner.MissionQueue=MISSION_NONE;
                    const auto beforeZone=truck.MZone;
                    const auto beforeRange=truck.Harvest.TooFarDistance;
                    truck.MZone=MZONE_NONE;
                    truck.Harvest.TooFarDistance=0;
                    miner.Locomotion=new DriveLocomotionClass;
                    miner.Locomotion->Link_To_Object(&miner);
                    bank.ObjectClass::Set_Coord(Coord(Cell(16,10)));
                    CHECK(player.Buildings.Add(&bank));
                    miner.Do_MISSION_HARVEST();
                    CHECK(miner.Status==3 && !miner.NavCom && bank.hellos==3 &&
                        bank.ContainsLink(&miner) && miner.ContainsLink(&bank));
                    CHECK(miner.Storage.First_Used_Slot()==s1 && player.Credits==balance);
                    CHECK(M::ReserveDock(miner,bank)==1 && bank.hellos==3);
                    miner.Transmit_Message(RADIO_OVER_OUT,&bank);
                    CHECK(!miner.HasAnyLink() && !bank.HasAnyLink());
                    player.Buildings.Delete(&bank);
                    miner.Locomotion=nullptr;
                    truck.MZone=beforeZone;
                    truck.Harvest.TooFarDistance=beforeRange;
                    bank.ObjectClass::Set_Coord(Coord(adjacent.CellID));
                    miner.Status=2;
                    miner.NavCom=&bank;
                    GameExtensions::ConfigureRuleType(cfg,truck);
                    CHECK(!M::reserveDockActive);
                    CHECK(M::QuickRule(truck).receipt);
                    miner.MissionQueue=MISSION_MOVE;
                    CHECK(!M::TryQuickUnload(miner) && player.Credits==balance && miner.Storage.Get_Total_Amount()==5);
                    miner.MissionQueue=MISSION_NONE;
                    bank.House=&enemy;
                    CHECK(!M::TryQuickUnload(miner) && miner.Status==2 && miner.NavCom==&bank);
                    bank.House=&player;
                    bank.IsInLimbo=true;
                    CHECK(!M::TryQuickUnload(miner) && player.Credits==balance);
                    bank.IsInLimbo=false;
                    Session.Record=true;
                    CHECK(!M::TryQuickUnload(miner));
                    Session.Record=false;
                    CHECK(miner.Do_MISSION_HARVEST()==1 && miner.Status==0 && !miner.NavCom);
                    CHECK(miner.Storage.First_Used_Slot()==-1 && player.Credits==balance+80);
                    CHECK(api->read(&result) && !result.errors && result.unloads==1 && result.completed &&
                        result.removed[s1]==3 && result.removed[s2]==2 && result.cash==80);
                    miner.Status=2;
                    CHECK(!M::TryQuickUnload(miner) && player.Credits==balance+80);
                    // A second valid entrance west of the miner. Only the first
                    // candidate is vetoed. No debit is permitted during the retry.
                    ReserveSite west;
                    CellClass entrance;
                    entrance.CellID=Cell(9,10);
                    auto* oldWest=Map.Array[slot-1];
                    Map.Array[slot-1]=&entrance;
                    west.Class=&refinery;
                    west.House=&player;
                    west.IsActive=true;
                    west.IsInLimbo=false;
                    west.Strength=50;
                    west.ObjectClass::Set_Coord(Coord(entrance.CellID));
                    entrance.OccupierPtr=&west;
                    int visits=0;
                    auto* events=GameExtensions::Battle::Service();
                    GameExtensions::Battle::EnableSimulation(false);
                    GameExtensions::Battle::Connecting(true);
                    auto handle=events->subscribe(YR_B_UNIT_RULE,0,5017,
                        [](void* context,const YR_BEventV1* event,YR_BReplyV1* reply)->int32_t {
                            if (event->kind!=YR_B_RULE_DOCK_ALLOW) return YR_B_PASS;
                            reply->value=++*static_cast<int*>(context)>1;
                            return YR_B_SET;
                        },&visits);
                    GameExtensions::Battle::Connecting(false);
                    GameExtensions::Battle::EnableSimulation(true);
                    CHECK(handle);
                    miner.Storage.Increase_Amount(1,s2);
                    CHECK(miner.Do_MISSION_HARVEST()==1 && miner.Status==0 && player.Credits==balance+105);
                    CHECK(visits==2);
                    GameExtensions::Battle::EnableSimulation(false);
                    CHECK(events->unsubscribe(handle));
                    GameExtensions::Battle::EnableSimulation(true);
                    entrance.OccupierPtr=nullptr;
                    Map.Array[slot-1]=oldWest;
                    CHECK(api->read(&result) && result.unloads==2 && result.cash==25 &&
                        result.removed[s1]==0 && result.removed[s2]==1);
                    const auto savedBonus=Rule->PurifierBonus;
                    Rule->PurifierBonus=.5f;
                    player.NumOrePurifiers=1;
                    miner.Storage.Increase_Amount(2,s1);
                    miner.Status=2;
                    CHECK(miner.Do_MISSION_HARVEST()==1 && miner.Status==0 && player.Credits==balance+135);
                    CHECK(api->read(&result) && result.unloads==3 && result.cash==30 &&
                        result.removed[s1]==2 && !result.removed[s2]);
                    if (GetEnvironmentVariableA("YR_P6_QUICK",nullptr,0)) {
                        M::Configure(&cfg,YR_TECHNO_UNIT,truck.Fetch_Heap_ID(),"A_QUOTE");
                        CHECK(M::QuickRule(truck).quote);
                        // Agreed direct cash, refusal, then a malformed answer.
                        for (int amount=1;amount<=3;++amount) {
                            const int expected=amount==1 ? 123 : amount*15;
                            const int initial=player.Credits;
                            miner.Storage.Increase_Amount(float(amount),s1);
                            miner.Status=2;
                            CHECK(M::TryQuickUnload(miner) && !miner.Status && player.Credits==initial+expected);
                            CHECK(miner.Storage.First_Used_Slot()==-1 && !M::TryQuickUnload(miner));
                            CHECK(api->read(&result) && !result.errors && result.unloads==3+amount &&
                                result.completed && result.cash==expected);
                        }
                        GameExtensions::ConfigureRuleType(cfg,truck);
                        CHECK(M::QuickRule(truck).receipt && !M::QuickRule(truck).quote);
                    }
                    Rule->PurifierBonus=savedBonus;
                    M::Configure(&cfg,YR_TECHNO_UNIT,truck.Fetch_Heap_ID(),"A_RESET");
                    CHECK(!M::quickUnloadActive && !M::QuickRule(truck).receipt);
                    miner.NavCom=nullptr;
                    player.Credits=balance;
                    player.PointTotal=points;
                    player.BQuantity.Decrement(refinery.HeapID);
                    country.IncomeMult=income;
                    player.NumOrePurifiers=purifiers;
                    player.IsHuman=human;
                    GameActive=active;
                    adjacent.OccupierPtr=nullptr;
                    Map.Array[slot+1]=saved;
                }
            }
            {
                struct Case {
                    UnitTypeClass van{"A_FAST"};
                    Vehicle bus,guest;
                };
                auto sample=std::make_unique<Case>();
                auto& [van,bus,guest]=*sample;
                van.MaxPassengers=1;
                van.SizeLimit=10;
                bus.Class=&van;
                guest.Class=&type;
                bus.House=guest.House=&player;
                bus.Strength=guest.Strength=20;
                bus.IsActive=guest.IsActive=true;
                bus.IsInLimbo=guest.IsInLimbo=false;
                guest.CurrentMission=MISSION_ENTER;
                guest.MissionQueue=MISSION_NONE;
                guest.NavCom=&bus;
                const Coord center(tile.CellID);
                bus.ObjectClass::Set_Coord(center);
                auto offset=[&](int x,int y,int z) {
                    guest.ObjectClass::Set_Coord(Coord(center.X+x,center.Y+y,center.Z+z));
                };
                offset(0,0,0);
                CHECK(!M::MissionBoard(bus,guest));
                GameExtensions::ConfigureRuleType(cfg,van);
                CHECK(M::FastBoardDistance(van)==384);
                offset(384,0,0);
                CHECK(M::MissionBoard(bus,guest)<0 && !bus.Cargo.How_Many());
                offset(0,-384,0);
                CHECK(M::MissionBoard(bus,guest)<0 && !guest.IsInLimbo);
                offset(0,0,LEVEL_LEPTON_H);
                CHECK(M::MissionBoard(bus,guest)<0 && !guest.Transporter);
                offset(383,383,LEVEL_LEPTON_H-1);
                bus.BoardingRider=actor.Fetch_ID();
                CHECK(M::MissionBoard(bus,guest)<0 && bus.BoardingRider==actor.Fetch_ID());
                bus.BoardingRider=-1;
                guest.EMPLockRemaining=10;
                CHECK(M::MissionBoard(bus,guest)<0 && !guest.IsInLimbo);
                guest.EMPLockRemaining=0;
                bus.IsOnBridge=true;
                CHECK(M::MissionBoard(bus,guest)<0 && !bus.Cargo.How_Many());
                bus.IsOnBridge=false;
                Vehicle first;
                first.Class=&type;
                first.House=&player;
                first.NavCom=&bus;
                first.ObjectClass::Set_Coord(center);
                bus.SetLinkCount(1);
                bus.RadioLinks[0]=&first;
                CHECK(M::MissionBoard(bus,guest)<0 && !guest.IsInLimbo && bus.ContainsLink(&first));
                van.PassengersBySize=true;
                CHECK(M::MissionBoard(bus,guest)<0 && !guest.IsInLimbo && bus.ContainsLink(&first));
                van.PassengersBySize=false;
                bus.RadioLinks[0]=nullptr;
                first.NavCom=nullptr;
                bus.changeOwnerOnLoad=&enemy;
                CHECK(guest.FootClass::Do_MISSION_ENTER()==1 && bus.House==&enemy &&
                    !bus.Cargo.How_Many() && !guest.Transporter && !guest.IsInLimbo);
                bus.House=&player;
                const auto passenger=Make(guest);
                YR_FootSnapshotV1 aboard{};
                const Coord approach=guest.Position;
                offset(0,0,0);
                CHECK(GameExtensions::TechnoRefs::ReadFoot(&passenger,YR_TECHNO_ANY_TYPE,&aboard)==YR_TECHNO_OK);
                guest.ObjectClass::Set_Coord(approach);
                bus.BoardingRider=guest.Fetch_ID();
                CHECK(guest.FootClass::Do_MISSION_ENTER()==1 && bus.BoardingRider==-1 &&
                    guest.IsInLimbo && guest.Transporter==&bus && bus.Cargo.Attached_Object()==&guest);
                CHECK(bus.Cargo.How_Many()==1 && guest.IsInTransport);
                CHECK(GameExtensions::TechnoRefs::ReadFoot(&passenger,YR_TECHNO_ANY_TYPE,&aboard)==YR_TECHNO_LIMBO &&
                    !aboard.x && !aboard.y && !aboard.flags);
                bus.Cargo.Detach(&guest);
                guest.Transporter=nullptr;
                guest.IsInTransport=false;
                guest.NavCom=nullptr;
                M::Configure(&cfg,YR_TECHNO_UNIT,van.Fetch_Heap_ID(),"A_RESET");
                CHECK(!M::fastBoardActive && !M::FastBoardDistance(van));
            }
            {
                // Drive the production AI. Isolate its fire decision and count
                // shots without launching a projectile on the one-cell map.
                struct Gunner final : UnitClass {
                    FireErrorType decision=FIRE_OK;
                    int shots{};
                    int What_Weapon_Should_I_Use(AbstractClass*) const override { return 0; }
                    FireErrorType Can_Fire(AbstractClass*,int,bool) const override { return decision; }
                    BulletClass* Fire_At(AbstractClass*,int) override { ++shots; return nullptr; }
                };
                struct Drive final : DriveLocomotionClass {
                    bool moving{};
                    boolean STDMETHODCALLTYPE Is_Moving_Now() override { return moving; }
                };
                struct Case {
                    UnitTypeClass type{"A_OMNI"};
                    WeaponTypeClass all{"A_TRACK"},single{"A_ONCE"},off{"A_IDLE"};
                    Gunner unit;
                };
                auto sample=std::make_unique<Case>();
                auto& [model,all,single,off,u]=*sample;
                all.OmniFire=single.OmniFire=off.OmniFire=true;
                GameExtensions::ConfigureRuleType(cfg,model);
                CHECK(M::OmniAim(model,all)==7 && M::OmniAim(model,single)==YR_OMNI_BODY && !M::OmniAim(model,off));
                u.Class=&model;
                u.House=&player;
                const Coord cell(tile.CellID);
                u.PositionCoord=Coord(cell.X-256,cell.Y,cell.Z);
                u.TarCom=&tile;
                u.CurrentMission=MISSION_GUARD;
                auto* drive=new Drive;
                u.Locomotion=drive;
                CHECK(SUCCEEDED(u.Locomotion->Link_To_Object(&u)));
                const auto aim=u.GetTargetDirection(&tile);
                const DirType start(DIR_N);
                CHECK(aim!=start);
                model.IsTurretEquipped=false;
                model.Weapons[0].Weapon=&all;
                u.PrimaryFacing.Set(start);
                u.Firing_AI();
                CHECK(u.PrimaryFacing.Desired()==aim && u.shots==1);
                u.PrimaryFacing.Set(start);
                u.decision=FIRE_REARM;
                u.Firing_AI();
                CHECK(u.PrimaryFacing.Desired()==aim && u.shots==1);
                u.PrimaryFacing.Set(start);
                model.Weapons[0].Weapon=&single;
                u.Firing_AI();
                CHECK(u.PrimaryFacing.Desired()==start);
                u.decision=FIRE_OK;
                u.Firing_AI();
                CHECK(u.PrimaryFacing.Desired()==aim && u.shots==2);
                u.PrimaryFacing.Set(start);
                model.Weapons[0].Weapon=&off;
                u.Firing_AI();
                CHECK(u.PrimaryFacing.Desired()==start && u.shots==3);
                model.Weapons[0].Weapon=&all;
                drive->moving=true;
                u.Firing_AI();
                CHECK(u.PrimaryFacing.Desired()==start && u.shots==4);
                drive->moving=false;
                u.decision=FIRE_RANGE;
                u.Firing_AI();
                CHECK(u.PrimaryFacing.Desired()==start && u.shots==4);
                u.CurrentMission=MISSION_UNLOAD;
                model.DeployFire=true;
                u.decision=FIRE_REARM;
                u.Firing_AI();
                CHECK(u.PrimaryFacing.Desired()==start);
                model.DeployFire=false;
                u.CurrentMission=MISSION_GUARD;
                model.TurretSpins=true;
                u.Firing_AI();
                CHECK(u.PrimaryFacing.Desired()==start);
                model.TurretSpins=false;
                model.IsTurretEquipped=true;
                model.HasTurret=false;
                u.Firing_AI();
                CHECK(u.PrimaryFacing.Desired()==start);
                u.SecondaryFacing.Set(start);
                u.Rotation_AI();
                CHECK(u.SecondaryFacing.Desired()==aim);
                u.IsRotating=false;
                model.Weapons[0].TurretLocked=true;
                u.Rotation_AI();
                CHECK(u.SecondaryFacing.Desired()==start);
                model.Weapons[0].TurretLocked=false;
                u.IsRotating=false;
                u.SecondaryFacing.Set(start);
                model.Weapons[0].Weapon=&off;
                u.Rotation_AI();
                CHECK(u.SecondaryFacing.Desired()==start);
                model.IsTurretEquipped=false;
                model.Weapons[0].Weapon=&all;
                u.Locomotion=new JumpjetLocomotionClass;
                CHECK(SUCCEEDED(u.Locomotion->Link_To_Object(&u)));
                u.Firing_AI();
                CHECK(u.SecondaryFacing.Desired()==aim && u.PrimaryFacing.Desired()==aim);
                all.OmniFire=false;
                CHECK(!M::OmniAim(model,all));
                all.OmniFire=true;
                Session.Record=true;
                CHECK(!M::OmniAim(model,all));
                Session.Record=false;
                M::Configure(&cfg,YR_TECHNO_UNIT,model.Fetch_Heap_ID(),"A_RESET");
                CHECK(!M::OmniAim(model,all) && !M::omniActive);
                u.TarCom=nullptr;
            }
            {
                using M::HitRule;
                CHECK((HitRule{YR_DURATION_IF_ZERO}.Duration(0,8)==8 &&
                    HitRule{YR_DURATION_IF_ZERO}.Duration(9,8)==9));
                CHECK((HitRule{YR_DURATION_MIN}.Duration(12,3)==3 &&
                    HitRule{YR_DURATION_MAX}.Duration(12,3)==12));
                CHECK((HitRule{YR_DURATION_ADD}.Duration(INT_MAX,5)==INT_MAX &&
                    HitRule{YR_DURATION_SUBTRACT}.Duration(2,3)==0));
                CHECK((HitRule{YR_DURATION_MULTIPLY}.Duration(INT_MAX,2)==INT_MAX &&
                    HitRule{YR_DURATION_DIVIDE}.Duration(12,0)==12 &&
                    HitRule{YR_DURATION_DIVIDE}.Duration(11,3)==3));
                struct Case {
                    UnitTypeClass victim{"A_IMPACT"};
                    WarheadTypeClass plus{"A_PLUS"},minus{"A_MINUS"},native{"A_KEEP"};
                    Vehicle target;
                };
                auto sample=std::make_unique<Case>();
                auto& [victim,plus,minus,native,target]=*sample;
                victim.MaxStrength=200;
                victim.ImmuneToPsionics=false;
                plus.Modifier[victim.Armor]=minus.Modifier[victim.Armor]=native.Modifier[victim.Armor]=1.0;
                plus.Psychedelic=minus.Psychedelic=native.Psychedelic=true;
                GameExtensions::ConfigureRuleType(cfg,victim);
                CHECK(M::HitFor(victim,plus).duration==YR_DURATION_ADD && !M::HitFor(victim,plus).keepCloak);
                CHECK(M::HitFor(victim,minus).duration==YR_DURATION_SUBTRACT && !M::HitFor(victim,minus).keepCloak);
                CHECK(!M::HitFor(victim,native).duration && M::HitFor(victim,native).keepCloak);
                auto attacker=std::make_unique<HouseClass>(&country);
                target.Class=&victim;
                target.House=&player;
                target.IsInLimbo=false;
                target.IsActive=true;
                target.Strength=target.EstimatedHealth=200;
                target.PositionCoord=Coord(tile.CellID);
                target.CurrentMission=MISSION_GUARD;
                target.Locomotion=new DriveLocomotionClass;
                CHECK(SUCCEEDED(target.Locomotion->Link_To_Object(&target)));
                plus.PreventScatter=native.PreventScatter=true;
                auto hit=[&](WarheadTypeClass& wh,int amount) {
                    return target.TechnoClass::Take_Damage(amount,0,&wh,nullptr,false,true,attacker.get());
                };
                CHECK(hit(minus,3)==RESULT_NONE && !target.TechnoClass::Berzerk && !target.BerzerkDurationLeft);
                CHECK(hit(plus,9)==RESULT_LIGHT && target.TechnoClass::Berzerk && target.BerzerkDurationLeft==9);
                CHECK(hit(plus,4)==RESULT_LIGHT && target.BerzerkDurationLeft==13);
                CHECK(hit(minus,6)==RESULT_LIGHT && target.BerzerkDurationLeft==7);
                CHECK(hit(native,5)==RESULT_LIGHT && target.BerzerkDurationLeft==5);
                victim.ImmuneToPsionics=true;
                CHECK(hit(plus,6)==RESULT_NONE && target.BerzerkDurationLeft==5);
                victim.ImmuneToPsionics=false;
                CHECK(hit(minus,6)==RESULT_NONE && !target.BerzerkDurationLeft && target.Strength==200);
                target.TechnoClass::Berzerk=false;
                target.MissionQueue=MISSION_NONE;
                native.Psychedelic=plus.Psychedelic=false;
                target.Cloak=CLOAKED;
                CHECK(hit(native,4)!=RESULT_NONE && target.Strength==196 && target.Cloak==CLOAKED);
                // Non-forced zero exits before the native survival branch.
                CHECK(hit(plus,0)==RESULT_NONE && target.Cloak==CLOAKED);
                plus.AllowZeroDamage=true;
                CHECK(hit(plus,0)==RESULT_NONE && target.Cloak==CLOAKED);
                plus.AllowZeroDamage=false;
                native.SonarDuration=30;
                CHECK(hit(native,1)!=RESULT_NONE && target.Cloak==UNCLOAKING && target.SonarLock==30);
                target.SonarLock=0;
                target.Cloak=CLOAKED;
                CHECK(hit(plus,5)!=RESULT_NONE && target.Strength==190 && target.Cloak==UNCLOAKING);
                target.Cloak=CLOAKING;
                CHECK(hit(plus,2)!=RESULT_NONE && target.Cloak==UNCLOAKING);
                Session.Record=true;
                CHECK(!M::HitFor(victim,plus).duration && !M::HitFor(victim,plus).keepCloak);
                Session.Record=false;
                native.SonarDuration=0;
                target.Cloak=CLOAKED;
                // Healing returns NONE but still traverses Do_Shimmer unless
                // the bound warhead explicitly preserves the cloak.
                CHECK(hit(native,-1)==RESULT_NONE && target.Strength==189 && target.Cloak==CLOAKED);
                M::Configure(&cfg,YR_TECHNO_UNIT,victim.Fetch_Heap_ID(),"A_RESET");
                CHECK(!M::HitFor(victim,native).keepCloak);
                CHECK(hit(native,-1)==RESULT_NONE && target.Strength==190 && target.Cloak==UNCLOAKING);
                target.Cloak=CLOAKED;
                CHECK(hit(native,1)!=RESULT_NONE && target.Strength==189 && target.Cloak==UNCLOAKING);
            }
            {
                WarheadTypeClass burn("A_BURN"), freeze("A_FREEZE");
                InfantryTypeClass alien("A_LOSS");
                alien.NotHuman=true;
                BuildingTypeClass bunker("A_EVAC");
                GameExtensions::ConfigureRuleType(cfg,alien);
                GameExtensions::ConfigureRuleType(cfg,bunker);
                auto rng=Scen->RandomNumber;
                CHECK(M::LossFor(&alien,nullptr).DeathSequence()==rng(1,5));
                CHECK(M::LossFor(&alien,&burn).DeathSequence()==2);
                rng(1,5);
                CHECK(M::LossFor(&alien,&freeze).DeathSequence()==5);
                rng(1,5);
                CHECK(M::LossFor(&other,&freeze).DeathSequence()==1);
                CHECK(Scen->RandomNumber(0,65535)==rng(0,65535));
                M::Configure(&cfg,YR_TECHNO_INFANTRY,alien.Fetch_Heap_ID(),"A_OVERRIDE");
                const auto replacement=M::LossFor(&alien,&freeze);
                CHECK(replacement.flags==YR_LOSS_NO_OCCUPANTS && replacement.DeathSequence()==3);
                CHECK(M::LossFor(&alien,&burn).flags==(YR_LOSS_NO_CREW|YR_LOSS_RANDOM_SEQUENCE));
                CHECK(Scen->RandomNumber(0,65535)==rng(0,65535));
                M::Configure(&cfg,YR_TECHNO_INFANTRY,alien.Fetch_Heap_ID(),"A_LOSS");
                alien.MaxStrength=100;
                alien.DoControls[DO_GUN_DEATH+4].Count=3;
                freeze.SuppressUnitLost=true;
                GuardMember casualty;
                casualty.Class=&alien;
                casualty.House=&player;
                casualty.PositionCoord=Coord(tile.CellID);
                casualty.IsInLimbo=false;
                casualty.IsActive=true;
                casualty.Strength=100;
                casualty.Locomotion=new WalkLocomotionClass;
                CHECK(SUCCEEDED(casualty.Locomotion->Link_To_Object(&casualty)));
                int fatal=100;
                CHECK(casualty.Take_Damage(fatal,0,&freeze,nullptr,true,true,nullptr)==RESULT_DESTROYED);
                CHECK(casualty.Doing==DO_GUN_DEATH+4);
                casualty.Locomotion=nullptr;
                CHECK(M::LossFor(&bunker,&burn).flags==YR_LOSS_NO_PASSENGERS);
                const auto policy=M::LossFor(&bunker,&freeze);
                CHECK(policy.flags==(YR_LOSS_NO_CREW|YR_LOSS_NO_OCCUPANTS));
                GuardRoom site,second;
                site.Class=second.Class=&bunker;
                site.House=second.House=&player;
                BuildingTypeClass shortBank("A_SHORT"),wide("A_WIDE");
                WeaponTypeClass mainGun("A_MAIN"), upgradeGun("A_UPGRADE");
                shortBank.WeaponCount=2;
                bunker.WeaponCount=wide.WeaponCount=127;
                bunker.GunnerModes=new TechnoTypeClass::GunnerMode[127];
                wide.GunnerModes=new TechnoTypeClass::GunnerMode[127];
                bunker.GunnerModes[126].Normal.Weapon=&mainGun;
                site.Upgrades[0]=&shortBank;
                site.UpgradeLevel=1;
                CHECK(!shortBank.GetWeapon(126) && site.Get_Class_Weapon_Data(126)==bunker.GetWeapon(126));
                site.Upgrades[1]=&wide;
                site.UpgradeLevel=2;
                CHECK(site.Get_Class_Weapon_Data(126)==bunker.GetWeapon(126));
                wide.GunnerModes[126].Normal.Weapon=&upgradeGun;
                CHECK(site.Get_Class_Weapon_Data(126)==wide.GetWeapon(126));
                CHECK(!site.Get_Class_Weapon_Data(127));
                site.Upgrades[0]=site.Upgrades[1]=nullptr;
                site.UpgradeLevel=0;
                bunker.IsCrew=true;
                {
                    M::CrewScope outer(site,policy.flags);
                    CHECK(!site.How_Many_Survivors());
                    {
                        M::CrewScope inner(second,YR_LOSS_NO_PASSENGERS);
                        CHECK(!M::CrewScope::blocked);
                    }
                    CHECK(M::CrewScope::blocked==&site);
                }
                CHECK(!M::CrewScope::blocked);
                // Stop at the shared lethal hit, before the transport-specific
                // survivor phase can independently remove the passenger.
                bunker.MaxStrength=100;
                burn.SuppressUnitLost=true;
                const int released=deleted;
                auto strike=[&](GuardRoom& host,WarheadTypeClass& wh) {
                    host.PositionCoord=Coord(tile.CellID);
                    host.IsActive=true;
                    host.IsInLimbo=false;
                    host.Strength=100;
                    auto* rider=new PlacementActor<InfantryClass>;
                    rider->Class=&alien;
                    rider->House=&player;
                    rider->Strength=80;
                    rider->IsActive=rider->IsInTransport=rider->IsInLimbo=true;
                    rider->Locomotion=new WalkLocomotionClass;
                    CHECK(SUCCEEDED(rider->Locomotion->Link_To_Object(rider)));
                    host.Cargo.Attach(rider);
                    rider->Transporter=&host;
                    int amount=100;
                    return host.TechnoClass::Take_Damage(amount,0,&wh,nullptr,true,true,nullptr);
                };
                CHECK(strike(site,burn)==RESULT_DESTROYED && !site.Cargo.How_Many() && deleted==released+1);
                CHECK(strike(second,freeze)==RESULT_DESTROYED && second.Cargo.How_Many()==1 && deleted==released+1);
                second.Kill_Cargo(nullptr);
                CHECK(deleted==released+2);
            }
            {
                UnitTypeClass low("A_LOW"), half("A_HALF"), finalType("A_FULL");
                low.MaxStrength=100;
                half.MaxStrength=200;
                finalType.MaxStrength=300;
                low.MaxAmmo=half.MaxAmmo=10;
                finalType.MaxAmmo=1;
                M::Configure(&cfg,YR_TECHNO_UNIT,low.Fetch_Heap_ID(),"A_CAPTURE_ONLY");
                CHECK(M::transitionsActive && !M::typeTicksActive && M::TransitionFor(low));
                GameExtensions::ConfigureRuleType(cfg,low);
                GameExtensions::ConfigureRuleType(cfg,half);
                GameExtensions::ConfigureRuleType(cfg,finalType);
                CHECK(M::typeTicksActive && M::cargoWatchActive && api->read(&result) && !result.errors);
                const auto initialTicks=result.cargoTicks;
                CHECK(M::transitionsActive && M::TransitionFor(low) && M::TransitionFor(half));
                CHECK(!M::TransitionFor(finalType) && half.Fetch_Heap_ID()==low.Fetch_Heap_ID()+1 &&
                    finalType.Fetch_Heap_ID()==half.Fetch_Heap_ID()+1);
                struct ChangingUnit final : UnitClass {
                    bool In_Air() const override { return false; }
                    bool Mark(MarkType) override { return true; }
                    void vt_entry_48C(bool,bool,bool,HouseClass*) override {}
                    void UpdateSight(bool,bool,bool,HouseClass*,int) override {}
                    int Risk() const override { return 0; }
                    bool Enter_Idle_Mode(bool,bool) override { return true; }
                    void Assign_Target(AbstractClass*) override {}
                    void Assign_Destination(AbstractClass*,bool) override {}
                    void Detach_All(bool) override {}
                    LayerType In_Which_Layer() const override { return LAYER_NONE; }
                    LightConvertClass* GetRemapColour() const override { return nullptr; }
                    void Hidden() override {}
                    ~ChangingUnit() override { Class=nullptr; House=nullptr; IsInLimbo=true; }
                } mobile;
                mobile.Class=&low;
                mobile.Set_Owner(&player);
                mobile.IsActive=true;
                mobile.IsInLimbo=true;
                mobile.Locomotion=new DriveLocomotionClass;
                CHECK(SUCCEEDED(mobile.Locomotion->Link_To_Object(&mobile)));
                const bool live=GameActive;
                GameActive=true;
                ++ScenarioInit;
                CHECK(mobile.ObjectClass::Unlimbo(Coord(tile.CellID),DIR_N));
                --ScenarioInit;
                mobile.PositionCoord=Coord(tile.CellID);
                mobile.LastAdjacencyCell=tile.CellID;
                mobile.Strength=50;
                mobile.Ammo=4;
                player.Tracking_Add(&mobile);
                player.Tracking_Active_Add(&mobile,false);
                const auto stable=Make(mobile);
                CHECK(!M::ApplyTransitions(mobile));
                mobile.Ammo=9;
                CHECK(!M::ApplyTransitions(mobile) && mobile.Class==&low);
                mobile.Ammo=3;
                mobile.IsInLimbo=true;
                CHECK(!M::ApplyTransitions(mobile));
                mobile.IsInLimbo=false;
                mobile.IsInTransport=true;
                CHECK(!M::ApplyTransitions(mobile));
                mobile.IsInTransport=false;
                mobile.Strength=25;
                M::TickTypeComponents(mobile);
                CHECK(mobile.Class==&half && mobile.Strength==50 && api->read(&result) &&
                    result.cargoTicks==initialTicks+1 && result.cargoType==half.Fetch_Heap_ID() && !result.cargoSeats);
                CHECK(!M::ApplyTransitions(mobile));
                mobile.Strength=101;
                CHECK(!M::ApplyTransitions(mobile));
                mobile.Strength=100;
                CHECK(M::ApplyTransitions(mobile) && mobile.Class==&finalType &&
                    mobile.Strength==150 && mobile.Ammo==1 && Make(mobile).registration==stable.registration);
                CHECK(Convert_Actor_Type(mobile,low));
                mobile.Strength=50;
                mobile.Ammo=1;
                // The headless fixture has no radar surface. AI still updates radar coordinates.
                std::unique_ptr<DSurface> radar(DSurface::Create_Memory_Surface(8,8));
                CHECK(radar);
                auto* savedRadar=Map.RadarSurface;
                Map.RadarSurface=radar.get();
                finalType.IsInvisible=true;
                mobile.TechnoClass::AI();
                Map.RadarSurface=savedRadar;
                CHECK(mobile.Class==&finalType && mobile.Strength==150);
                CHECK(api->read(&result) && result.cargoTicks==initialTicks+2 &&
                    result.cargoType==finalType.Fetch_Heap_ID() && !result.errors);
                CHECK(!M::ApplyTransitions(mobile));
                // Rebinding one type must not erase another provider slot.
                M::Configure(&cfg,YR_TECHNO_UNIT,finalType.Fetch_Heap_ID(),"A_EMPTY");
                M::TickTypeComponents(mobile);
                CHECK(M::cargoWatchActive && api->read(&result) && result.cargoTicks==initialTicks+2);
                M::Configure(&cfg,YR_TECHNO_UNIT,finalType.Fetch_Heap_ID(),"A_FULL");
                M::TickTypeComponents(mobile);
                CHECK(api->read(&result) && result.cargoTicks==initialTicks+3 && !result.errors);
                CHECK(Convert_Actor_Type(mobile,low));
                mobile.Strength=100;
                const bool wasHuman=player.IsHuman;
                player.IsHuman=true;
                CHECK(!M::ApplyTransitions(mobile,&player));
                CHECK(mobile.Captured(&enemy,false) && mobile.Class==&half && mobile.House==&enemy);
                CHECK(!mobile.Captured(&enemy,false) && mobile.Class==&half);
                CHECK(mobile.Captured(&player,false) && mobile.Class==&low && mobile.Strength==100);
                CHECK(Make(mobile).registration==stable.registration);
                M::Configure(&cfg,YR_TECHNO_UNIT,low.Fetch_Heap_ID(),"A_EMPTY");
                M::Configure(&cfg,YR_TECHNO_UNIT,half.Fetch_Heap_ID(),"A_EMPTY");
                CHECK(!M::transitionsActive && M::cargoWatchActive && M::typeTicksActive);
                M::Configure(&cfg,YR_TECHNO_UNIT,finalType.Fetch_Heap_ID(),"A_EMPTY");
                CHECK(!M::cargoWatchActive && !M::typeTicksActive);
                player.Tracking_Active_Remove(&mobile,false);
                player.Tracking_Remove(&mobile);
                player.IsHuman=wasHuman;
                CHECK(mobile.ObjectClass::Limbo());
                mobile.Locomotion=nullptr;
                GameActive=live;
            }
            {
                TerrainTypeClass oak("A_TREE1"), pine("A_TREE2");
                UnitTypeClass mask("A_MASK"), empty("A_EMPTY");
                InfantryTypeClass agent("A_AGENT");
                GameExtensions::ConfigureRuleType(cfg,mask);
                GameExtensions::ConfigureRuleType(cfg,empty);
                GameExtensions::ConfigureRuleType(cfg,agent);
                Vehicle spy;
                spy.Class=&mask;
                spy.House=&player;
                spy.IsActive=true;
                spy.RadarPos=Point2D(0,0); // Exercise the pre-radar startup path.
                CHECK(!mask.PermaDisguise && M::ApplyDisguise(spy,false) &&
                    spy.Disguised && spy.Disguise==&mask && spy.DisguisedAsHouse==&player);
                CHECK(M::DisguiseView(spy,&player)==1 && M::BlinkVisible(spy));
                mask.MaxSpeed=MPHType(17);
                empty.MaxSpeed=MPHType(38);
                spy.Disguise=&empty;
                CHECK(spy.Get_Max_Speed()==38);
                spy.DisguiseBlinkTimer=20;
                CHECK(spy.Get_Max_Speed()==38);
                {
                    struct MaskHouses {
                        HouseTypeClass never{"A_MASK_NONE"},neutral{"A_MASK_NEUTRAL"};
                        HouseClass denied{&never},passive{&neutral};
                    };
                    auto pair=std::make_unique<MaskHouses>();
                    auto& [never,neutral,denied,passive]=*pair;
                    neutral.IsMultiplayPassive=true;
                    spy.House=&denied;
                    CHECK(M::DisguiseView(spy,&denied)==0 && !M::BlinkVisible(spy));
                    spy.House=&passive;
                    const auto mode=Session.Type;
                    Session.Type=GAME_SKIRMISH;
                    CHECK(M::DisguiseView(spy,&player)==1 && M::DisguiseView(spy,&passive)==0);
                    Session.Type=mode;
                    spy.House=&player;
                }
                spy.Disguise=&oak;
                CHECK(!M::DisguiseType(spy) && spy.Get_Max_Speed()==17);
                spy.Disguise=&mask;
                spy.DisguiseBlinkTimer=0;
                spy.ClearDisguise();
                CHECK(!spy.Disguised && !spy.Disguise);
                CHECK(spy.Get_Max_Speed()==17 && !M::BlinkVisible(spy));
                mask.PermaDisguise=true;
                spy.ClearDisguise();
                CHECK(spy.Disguised && spy.Disguise==&mask && spy.DisguisedAsHouse==&player);
                GuardMember scout;
                scout.Class=&agent;
                scout.House=&player;
                CHECK(M::ApplyDisguise(scout,false) && scout.Disguise==&agent);
                scout.Disguise=nullptr;
                agent.PermaDisguise=true;
                scout.ClearDisguise();
                CHECK(scout.Disguised && scout.Disguise==&agent && scout.DisguisedAsHouse==&player);
                ObjectTypeClass* image=&pine;
                auto rng=Scen->RandomNumber;
                CHECK(M::ChooseTerrain(&empty,image) && !image && !M::ChooseTerrain(&other,image));
                const int pick=rng(0,2);
                CHECK(M::ChooseTerrain(&mask,image) && image==(pick==1 ? &oak : &pine));
                CHECK(Scen->RandomNumber(0,65535)==rng(0,65535));
            }
            CHECK(M::VehiclePorts(&other) && !M::VehiclePorts(&type));
            {
                const auto old=other.AlternativeFLH[1];
                other.AlternativeFLH[1]=Point3D(0,0,13);
                const Coord zero(0,0,0);
                const auto z=actor.Render_Coord().Z;
                CHECK(actor.Fire_Coord(-1,zero).Z==z+37 && actor.Fire_Coord(-2,zero).Z==z+13);
                CHECK(actor.Fire_Coord(-6,zero).Z==z && actor.Fire_Coord(-8,zero).Z==z+83);
                CHECK(actor.Fire_Coord(-65536,zero).Z==z-12 && actor.Fire_Coord(INT_MIN,zero).Z==z);
                other.AlternativeFLH[1]=old;
            }
            const auto oldRider=rider.Locomotion;
            const auto oldLoc=other.Locomotor;
            const auto oldHover=other.BalloonHover;
            const auto oldLiftSpeed=other.MaxSpeed;
            other.MaxSpeed=MPHType(32);
            const auto oldAllowed=type.CarryallAllowed;
            actor.Locomotion=new JumpjetLocomotionClass;
            rider.Locomotion=new DriveLocomotionClass;
            CHECK(SUCCEEDED(actor.Locomotion->Link_To_Object(&actor)));
            CHECK(SUCCEEDED(rider.Locomotion->Link_To_Object(&rider)));
            other.BalloonHover=true;
            other.Locomotor=CLSID_JumpjetLocomotion;
            actor.testingLift=true;
            actor.CurrentMission=MISSION_GUARD;
            actor.MissionQueue=MISSION_NONE;
            actor.HeightAGL=0;
            type.CarryallAllowed=0;
            input.command=TestLift;
            ++Frame; tick();
            CHECK(result.accepted==YR_SIM_REJECTED && actor.LiftRequest==-1);
            type.CarryallAllowed=1;
            auto request=[&] {
                // Already at the pickup cell. Avoid pathfinding on the one-cell map.
                actor.NavCom=&tile;
                input.command=TestLift;
                ++Frame; tick();
                CHECK(result.accepted==YR_SIM_QUEUED && actor.LiftRequest==rider.Fetch_ID() &&
                    actions->state(&ref,&snapshot)==1 && snapshot.requested.id==rider.Fetch_ID());
            };
            request();
            ++Frame; tick();
            CHECK(result.accepted==YR_SIM_REJECTED);
            input.command=TestCancelLift;
            ++Frame; tick();
            CHECK(result.accepted==1 && actor.LiftRequest==-1 && !rider.Transporter);
            request();
            input.command=TestBoard;
            ++Frame; tick();
            CHECK(result.accepted==YR_SIM_REJECTED && actor.LiftRequest==rider.Fetch_ID() && !rider.Transporter);
            actor.MissionQueue=MISSION_ATTACK;
            actor.Update_Lift();
            CHECK(actor.LiftRequest==-1 && !rider.Transporter && !actor.Cargo.How_Many());
            actor.MissionQueue=MISSION_NONE;
            request();
            const auto drive=rider.Locomotion;
            rider.Locomotion=nullptr;
            actor.Update_Lift();
            CHECK(actor.LiftRequest==-1 && !rider.Transporter);
            rider.Locomotion=drive;
            {
                HouseClass stranger(&country);
                request();
                rider.House=&stranger;
                actor.Update_Lift();
                CHECK(actor.LiftRequest==-1 && !rider.Transporter && !actor.Cargo.How_Many());
                rider.House=&player;
            }
            request();
            actor.Set_Owner(&enemy);
            CHECK(actor.LiftRequest==-1 && !rider.Transporter);
            actor.Set_Owner(&player);
            request();
            actor.HeightAGL=17;
            actor.Update_Lift();
            CHECK(actor.LiftRequest==rider.Fetch_ID() && !rider.Transporter);
            actor.HeightAGL=0;
            actor.Update_Lift();
            CHECK(actor.LiftRequest==-1 && actor.LiftedUnit==rider.Fetch_ID() &&
                rider.IsInLimbo && rider.Transporter==&actor && actor.Cargo.Attached_Object()==&rider);
            CHECK(!GameExtensions::Units::CabinLoad(actor,false) && !GameExtensions::Units::CabinLoad(actor,true));
            // The sling must not take the only cabin seat. Dropping a
            // payload behind a seated rider must preserve that rider.
            other.MaxPassengers=1;
            second.ObjectClass::Set_Coord(Coord(tile.CellID));
            input.command=TestBoard;
            input.rider=Make(second);
            ++Frame; tick();
            CHECK(result.accepted==1 && actor.Cargo.How_Many()==2 && second.Next==&rider);
            CHECK(GameExtensions::Units::CabinLoad(actor,false)==1 &&
                GameExtensions::Units::CabinLoad(actor,true)==int(second.Techno_Type_Class()->Size));
            second.InOpenToppedTransport=true;
            {
                const auto facing=actor.PrimaryFacing;
                actor.PrimaryFacing.Set(DirType(DIR_N));
                const Coord north=second.Fire_Coord(0,Coord(0,0,0));
                CHECK(north==actor.Fire_Coord(-1,Coord(0,0,0)) && north==second.Fire_Coord(1,Coord(0,0,0)));
                actor.PrimaryFacing.Set(DirType(DIR_E));
                const Coord east=second.Fire_Coord(1,Coord(0,0,0));
                CHECK(east!=north && east==actor.Fire_Coord(-1,Coord(0,0,0)));
                actor.PrimaryFacing=facing;
            }
            second.InOpenToppedTransport=false;
            ObjectLinks::Restoring(&actor);
            CHECK(ObjectLinks::ValidateLoadedOwners());
            second.Next=nullptr;
            CHECK(!ObjectLinks::ValidateLoadedOwners());
            second.Next=&rider;
            rider.Next=&second;
            CHECK(!ObjectLinks::ValidateLoadedOwners());
            rider.Next=nullptr;
            second.Transporter=&building;
            CHECK(!ObjectLinks::ValidateLoadedOwners());
            second.Transporter=&actor;
            rider.Transporter=nullptr;
            CHECK(!ObjectLinks::ValidateLoadedOwners());
            rider.Transporter=&actor;
            actor.LiftedUnit=actor.Fetch_ID();
            CHECK(!ObjectLinks::ValidateLoadedOwners());
            actor.LiftedUnit=rider.Fetch_ID();
            CHECK(SUCCEEDED(Swizzler.ResolveChecked(ObjectLinks::ValidateLoadedOwners)));
            CHECK(GameExtensions::Units::IsPayload(rider) && !GameExtensions::Units::IsPayload(second));
            {
                // This peer supplies lift but no spawn callback. Exercise the
                // restored external mount independently from the cabin seat.
                auto gun=std::make_unique<WeaponTypeClass>("A_SLING_GUN");
                YR_SidebarConfigV2 mount{"sling",&type,[](void* ctx,uint32_t source,const char* name,
                    const char* key,char* out,uint32_t n)->int32_t {
                    if (source!=YR_INI_MAP || std::strcmp(name,static_cast<UnitTypeClass*>(ctx)->Name())) return 0;
                    const char* value=(!std::strcmp(key,"Carryall.CargoFire") ||
                        !std::strcmp(key,"Carryall.SyncTarget")) ? "yes" :
                        !std::strcmp(key,"Carryall.CargoFireWeapon") ? "A_SLING_GUN" : nullptr;
                    if (!value || n<=std::strlen(value)) return 0;
                    std::memcpy(out,value,std::strlen(value)+1);
                    return int(std::strlen(value));
                }};
                namespace U=GameExtensions::Units;
                CHECK(!U::PayloadFireAllowed(rider) && U::PayloadFireAllowed(second));
                U::IndexType(type,mount);
                U::UpdatePayload(actor);
                CHECK(U::PayloadFireAllowed(rider) && U::PayloadSyncTarget(rider) && U::PayloadSlot(rider)==0);
                const bool priorSeat=second.InOpenToppedTransport;
                second.InOpenToppedTransport=true;
                CHECK(rider.InOpenToppedTransport && !U::UsesCabinRules(rider));
                CHECK(U::UsesCabinRules(second));
                second.InOpenToppedTransport=priorSeat;
                CHECK(rider.Get_Class_Weapon_Data(0)->Weapon==gun.get() && !U::PayloadWeapon(second));
                U::IndexType(type,cfg);
                CHECK(!U::PayloadFireAllowed(rider) && !U::PayloadSyncTarget(rider) && !U::PayloadWeapon(rider));
                CHECK(!rider.TechnoClass::Fire_At(&actor,0));
            }
            input.rider=Make(rider);
            input.command=TestUnload;
            ++Frame; tick();
            CHECK(result.accepted==YR_SIM_REJECTED && actor.LiftedUnit==rider.Fetch_ID());
            input.command=TestDrop;
            ++Frame; tick();
            CHECK(result.accepted==1 && actor.LiftedUnit==-1 && !rider.Transporter &&
                actor.Cargo.How_Many()==1 && actor.Cargo.Attached_Object()==&second && !second.Next);
            input.command=TestRescue;
            input.rider=Make(second);
            ++Frame; tick();
            CHECK(result.accepted==1 && !actor.Cargo.How_Many() && !second.Transporter);
            other.MaxPassengers=2;
            {
                CCINIClass map;
                ScriptTypeClass scriptType("A_LIFT_AI");
                map.Put_String(scriptType.Name(),"Name","Carryall");
                map.Put_String(scriptType.Name(),"0","20001,1024");
                map.Put_String(scriptType.Name(),"1","20000,0");
                CHECK(scriptType.Read_INI(map) && scriptType.MissionCount==2);
                ScriptClass script(&scriptType);
                TeamTypeClass group("A_LIFT_GROUP");
                TeamClass team(nullptr,&player);
                team.Script=&script;
                team.Class=&group;
                team.Member=&actor;
                team.IsAltered=team.IsUnderStrength=false;
                team.IsMoving=team.IsFullStrength=true;
                team.IsNextMission=true;
                const auto active=GameActive;
                const auto bounds=Map.LocalRect;
                Map.LocalRect=Map.PlayRect;
                GameActive=true;
                Scen->Set_Waypoint(WAYPOINT(1024),tile.CellID);
                tile.OccupierPtr=&rider;
                actor.CurrentMission=MISSION_GUARD;
                actor.MissionQueue=MISSION_NONE;
                actor.NavCom=&tile;
                team.AI();
                CHECK(!team.IsNextMission && actor.LiftRequest==rider.Fetch_ID());
                team.AI();
                CHECK(!team.IsNextMission && !actor.Cargo.How_Many() && actor.LiftRequest==rider.Fetch_ID());
                tile.OccupierPtr=nullptr;
                actor.Update_Lift();
                team.AI();
                CHECK(team.IsNextMission && actor.LiftedUnit==rider.Fetch_ID() && rider.Transporter==&actor);
                place=false;
                team.AI();
                CHECK(!team.IsNextMission && actor.LiftedUnit==rider.Fetch_ID() && actor.Cargo.How_Many()==1);
                place=true;
                team.AI();
                CHECK(team.IsNextMission && actor.LiftedUnit==-1 && !rider.Transporter && !actor.Cargo.How_Many());
                Scen->Clear_Waypoint(WAYPOINT(1024));
                GameActive=active;
                Map.LocalRect=bounds;
                team.Member=nullptr;
                team.Script=nullptr;
                team.Class=nullptr;
            }
            actor.LiftedUnit=rider.Fetch_ID();
            actor.VerifiedLanding=true;
            rider.IsInLimbo=rider.IsInTransport=true;
            rider.Transporter=&actor;
            actor.Cargo.Attach(&rider);
            GameExtensions::Units::DetachDeadPayload(rider);
            GameExtensions::Units::DetachDeadPayload(rider);
            CHECK(actor.LiftedUnit==-1 && !actor.VerifiedLanding && !actor.Cargo.How_Many() &&
                !rider.Transporter && !rider.IsInTransport && !GameExtensions::Units::IsPayload(rider));
            rider.IsInLimbo=false;
            actor.testingLift=false;
            actor.Locomotion=priorLocomotor;
            rider.Locomotion=oldRider;
            other.Locomotor=oldLoc;
            other.BalloonHover=oldHover;
            other.MaxSpeed=oldLiftSpeed;
            type.CarryallAllowed=oldAllowed;
            GameExtensions::EndRules();
            CHECK(!M::VehiclePorts(&other) && !M::transitionsActive);
        }
        Map.Array[slot]=old;
        Map.PlayRect=play;
        home=nullptr;
    }
    GroupOrders(player,true);
    actor.DestructionSettled=true;
    CHECK(world->manifest(&ref,-1,&manifest)==YR_SIM_EXPIRED);
    actor.DestructionSettled=false;
    {
        N::Engine::Transition failed(N::Phase::Loading);
        CHECK(failed.Begin(GAME_NORMAL));
        actor.DestructionSettled=true;
        CHECK(!M::Restore(loaded.bytes,true));
        actor.DestructionSettled=false;
    }
    CHECK(N::Scenario().phase==N::Phase::Idle && api->read(&result) && result.clears==3 && !result.ref.registration);
    module.Stop();
    CHECK(!M::hitRulesActive);
    GroupOrders(player,false);
    CHECK(!M::LocalHold() && !M::LocalKey(120,0) && M::LocalDelay(2)==2);
    CHECK(!module.FindService(YR_EXPERIENCE_DISPLAY_SERVICE,1,sizeof(YR_ExperienceDisplayV1)));
    CHECK(!M::Interested(YR_PARAM_KEEP_WARP_CELLS) && !M::Interested(YR_PARAM_CURLEY_SHUFFLE));
    CHECK(!M::WarpOutOfRange(actor,actor));
    CHECK(!module.FindService("test.modules",1,sizeof(*api)) && !M::Service()->subscribe(nullptr));
    N::Engine::Transition next(N::Phase::Initializing);
    CHECK(next.Begin(GAME_NORMAL));
    next.Commit();
    { N::Engine::SimulationBatch batch; M::Tick(); M::AfterLogic(); }
    N::Engine::Retire();
    CHECK(!GetModuleHandleW(argv[1]) && !M::Registered());
    PlayerPtr=nullptr;
    std::printf("PASS %u native DLL checks\n",checks);
    return 0;
}
