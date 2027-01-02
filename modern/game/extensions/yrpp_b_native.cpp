// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "directional_hit.h"
#include "game/ecs/shape_view.h"
#include <memory>
#include <algorithm>
#include <cstring>
#include "geometry.h"
#include "globals.h"
#include "index.h"
#include "target.h"
#include "house.h"
#include "houstype.h"
#include "_rules.h"
#include "rules.h"
#include "ccini.h"
#include "techno.h"
#include "scenario.h"
#include "ccrand.h"
#include "session.h"
#include "game/spawn.h"
#include "builtype.h"
#include "building.h"
#include "voc.h"
#include "vox.h"
#include "theme.h"
#include "goptions.h"
#include "revent.h"
#include "tactical.h"
#include "_tactica.h"
#include "_surface.h"
#include "_convert.h"
#include "yrpp_b_native.h"
#include "attach_shp.h"
#include "economic_visual_api.h"
#include "rule_views.h"
#include "shield_break.h"
#include "target_effects.h"
#include "ordered_layers.h"
#include "shields.h"
#include "yrpp_b_commands.h"
#include "techno_ref.h"
#include "simulation_bridge.h"
#include "counter_runtime.h"
#include "slot_runtime.h"
#include "game/engine_economy.h"
#include "game/engine_lifetime.h"
#include "techno_policy.h"
#include "map_actions.h"
#include "map_rules.h"
#include "tiberium.h"
#include "yrpp_b2_yield.inc"
#include "core_delivery.h"
#include "yrpp_a_guard.h"
#include "bomb.h"
#include "game/ares_sw.h"
#include "game/ares_powers.h"
#include "team_chrono.h"
#include "game/ares_bounty.h"
#include "aircraft.h"
#include "game/ares_ui.h"
#include "scheme.h"
#include "lightcon.h"
#include <set>
#include <map>
#include <string_view>
#include "terrtype.h"
#include "terrain.h"
#include <string>
#include "game/engine_super.h"
#include "_map.h"
#include "mouse.h"
#include "foot.h"
#include "ilocos.h"
#include "capmgr.h"
#include "parasite.h"
#include "jumpjet.h"
#include "persiststream.h"
#include "game/common_coverage.h"
#include "game/common_counts.h"
#include "team.h"
#include "teamtype.h"
#include "_weapon.h"
#include "weapon.h"
#include "warhead.h"
#include "super.h"
#include "suprtype.h"
#include "yrpp_a_refs.h"
#include "attach_runtime.h"
#include "bullet.h"
#include "bullettype.h"
#include "_warhead.h"
#include "combat.h"
#include "cell.h"
#include "display.h"
#include "game/common_space.h"
#include "game/engine_combat.h"
#include "spawnmgr.h"
#include "yrpp_b_keep.h"
#include "anim.h"
#include "animtype.h"
#include "particle.h"
#include "ptype.h"
#include "psystype.h"
#include "partsys.h"
#include "factory.h"
#include "airctype.h"
#include "unittype.h"
#include "unit.h"
#include "shapeset.h"
#include "filesystem.h"
#include "voxlib.h"
#include "motlib.h"
#include "infatype.h"
#include "infantry.h"
#include "script.h"
#include "game/common_orders.h"
#include "airport.h"
#include "service_lookup.h"
#include "rules_session.h"
#include "power_enhancer.h"
#include "game/building_index.h"
#include "yrpp_a.h"
#include "unit_parts.h"
#include "yrpp_b3_delivery.inc"
#include <cmath>
#include <cstring>
namespace GameExtensions {
int CommandAttachWithOptions(TechnoClass&,TechnoClass*,const YR_EffectItemV1*,uint32_t,bool,bool,int,int,uint32_t,uint32_t,int) noexcept;
int CommandDetachFrom(TechnoClass&,bool,const char* const*,uint32_t,const YR_BLayerFilterV1*) noexcept;
int ReadBattleLayer(const TechnoClass&,int,YR_BLayerV1*) noexcept;
}

namespace GameExtensions::Battle {
bool KeepDefaults::Applies(const TechnoTypeClass& type,bool native) const noexcept {
    if (type.KeepAlive>=0) return type.KeepAlive!=0;
    if (type.DontScore || type.IsInsignificant) return false;
    int overrideValue=-1;
    switch (type.Fetch_RTTI()) {
    case RTTI_UNITTYPE: overrideValue=vehicles; break;
    case RTTI_INFANTRYTYPE: overrideValue=infantry; break;
    case RTTI_AIRCRAFTTYPE: overrideValue=aircraft; break;
    case RTTI_BUILDINGTYPE: {
        // BuildCat_From_Name maps Combat to 5 independently of IsBaseDefense.
        constexpr int combat=5;
        const auto& site=static_cast<const BuildingTypeClass&>(type);
        overrideValue=site.BuildCat==combat ? defenses : buildings;
        break;
    }
    default: return native;
    }
    return unsigned(overrideValue)>1 ? native : overrideValue!=0;
}
void ProjectileContext(YR_BEventV1& event) noexcept {
    // Asset resolution needs the active generation even for ownerless shots.
    event.owner.generation=YR::Common::Scenario().generation;
}
int AirTargetFlags(const AbstractClass* target) noexcept {
    if (!target || target->Fetch_RTTI()!=RTTI_BUILDING) return 0;
    const auto* b=static_cast<const BuildingClass*>(target);
    if (!b->IsActive || b->IsInLimbo || !b->Class) return 0;
    return YR_B_TARGET_BUILDING_FACTS | (b->IsStrange() ? YR_B_TARGET_STRANGE : 0) |
        (b->Class->CanC4 ? YR_B_TARGET_CAN_C4 : 0);
}
YR_BHouseV1 HouseKey(const HouseClass* h) noexcept {
    return h ? YR_BHouseV1{int(h->HeapID),h->Fetch_ID(),YR::Common::Scenario().generation} : YR_BHouseV1{-1,-1};
}
YR_TechnoRefV1 Ref(const AbstractClass* object) noexcept {
    return object && object->Is_Techno() ? TechnoRefs::Make(*static_cast<const TechnoClass*>(object)) : YR_TechnoRefV1{};
}
YR_BEventV1 Native(uint32_t stage,int32_t value,const HouseClass* owner,
    const AbstractClass* actor,const AbstractClass* target) noexcept {
    auto e=Event(stage,value);
    e.tick=Frame;
    e.owner=HouseKey(owner);
    if (!owner && stage==YR_B_CHUTE) ProjectileContext(e);
    e.actor=Ref(actor);
    e.target=Ref(target);
    return e;
}
namespace {
struct ActiveSequence {
    FiringSequence plan;
    YR_TechnoRefV1 shooter;
    bool committed=false,continuing=false;
};
thread_local ActiveSequence activeSequence{};
struct ShotSequenceScope {
    ActiveSequence previous=activeSequence;
    ~ShotSequenceScope() { activeSequence=previous; }
};
}
FiringSequence Sequence(const TechnoClass& t,int slot,int initial,int current,int length,bool moving) noexcept {
    if (!Enabled(YR_B_WEAPON_TIME) || !t.TarCom || !t.House || !t.TClass || !t.IsActive || t.IsInLimbo ||
        length<=0 || length>65535 || unsigned(current)>=unsigned(length) ||
        unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS) return {};
    const auto* data=t.Get_Class_Weapon_Data(slot);
    const auto* w=data ? data->Weapon : nullptr;
    if (!w || unsigned(t.BurstIndex)>=unsigned(w->Burst) || w->Burst<=0) return {};
    auto e=Native(YR_B_WEAPON_TIME,initial,t.House,&t,t.TarCom);
    if (!e.actor.registration) return {};
    e.kind=YR_B_FIRE_SEQUENCE;
    e.type_index=w->Fetch_ID();
    e.data.scene.frame=t.BurstIndex;
    e.data.scene.layer=w->Burst;
    e.data.scene.facing=slot;
    e.data.scene.resource=length;
    e.data.scene.brightness=current;
    e.data.scene.flags=moving;
    e.data.scene.type_name=w->Name();
    const auto r=Decide(e);
    if (!r.count) return {};
    return {r.value,length,r.dx,e.type_index,slot,t.BurstIndex,r.dy==1};
}
bool VehicleSequence(TechnoClass& t,int slot) {
    if (!Enabled(YR_B_WEAPON_TIME) || t.Fetch_RTTI()!=RTTI_UNIT || !t.TClass || t.TClass->IsVoxel ||
        t.TClass->IsTurretEquipped) return false;
    auto& v=static_cast<UnitClass&>(t);
    const int count=v.Class->FiringFrames;
    if (count<=0 || count>65535) return false;
    const int last=2*count-1;
    const int now=unsigned(v.FiringSyncDelay)>unsigned(last) ? 0 : (last-v.FiringSyncDelay)/2;
    const bool moving=v.Locomotion && v.Locomotion->Is_Moving_Now();
    const auto plan=Sequence(v,slot,-1,now,count,moving);
    if (plan.launch<0) return false;
    if (moving && !v.Class->OpportunityFire) {
        v.FiringSyncDelay=-1;
        return true;
    }
    if (unsigned(v.FiringSyncDelay)>unsigned(last)) v.FiringSyncDelay=last;
    // Vehicle art holds each frame for two ticks. Only its leading tick fires.
    if (now==plan.launch && (v.FiringSyncDelay&1)) plan.Fire(v);
    return true;
}
void RepeatTarget(TechnoClass& t) noexcept {
    if (!Enabled(YR_B_TARGET_REPEAT) || !t.House || !t.IsActive || !t.TarCom) return;
    auto e=Native(YR_B_TARGET_REPEAT,0,t.House,&t,t.TarCom);
    if (e.actor.registration && e.target.registration) Reduce(e);
}
void SequenceTarget(TechnoClass& t) noexcept {
    if (Enabled(YR_B_TARGET_WRITE) && t.House && t.IsActive) {
        auto e=Native(YR_B_TARGET_WRITE,0,t.House,&t,t.TarCom);
        e.kind=t.TarCom!=nullptr;
        if (e.actor.registration) Reduce(e);
    }
    if (!Enabled(YR_B_WEAPON_TIME) || t.Fetch_RTTI()!=RTTI_UNIT || !t.House || !t.TClass) return;
    auto& vehicle=static_cast<UnitClass&>(t);
    if (vehicle.FiringSyncDelay<0 || t.TClass->IsVoxel || t.TClass->IsTurretEquipped) return;
    auto e=Native(YR_B_WEAPON_TIME,-1,t.House,&t,t.TarCom);
    e.kind=YR_B_RETARGET_SEQUENCE;
    e.type_index=t.TClass->Fetch_Heap_ID();
    e.data.scene.frame=vehicle.FiringSyncDelay;
    e.data.scene.flags=t.TarCom!=nullptr;
    const int choice=Reduce(e,0,1);
    if (choice==1 || (choice==0 && !t.TarCom)) vehicle.FiringSyncDelay=-1;
}
bool SequenceActive(const TechnoClass& t,int slot) noexcept {
    const auto& a=activeSequence;
    if (a.plan.slot!=slot || !a.shooter.registration) return false;
    const auto ref=Ref(&t);
    return ref.registration==a.shooter.registration && ref.generation==a.shooter.generation && ref.id==a.shooter.id;
}
bool FiringSequence::Fire(TechnoClass& t) const {
    if (launch<0 || !t.TarCom || t.BurstIndex!=shot || !t.IsActive || t.IsInLimbo) return false;
    const auto* data=t.Get_Class_Weapon_Data(slot);
    if (!data || !data->Weapon || data->Weapon->Fetch_ID()!=weapon) return false;
    ShotSequenceScope restore;
    activeSequence={*this,Ref(&t)};
    if (!activeSequence.shooter.registration) return false;
    t.Fire_At(t.TarCom,slot);
    if (activeSequence.continuing && SequenceActive(t,slot) && t.IsActive && !t.IsInLimbo &&
        t.TarCom && t.Fetch_RTTI()==RTTI_INFANTRY) static_cast<InfantryClass&>(t).IsFiring=true;
    return activeSequence.committed;
}
int SequenceRearm(TechnoClass& t,const WeaponTypeClass& w,int slot,int burst) {
    auto& a=activeSequence;
    if (!SequenceActive(t,slot) || a.committed || a.plan.weapon!=w.Fetch_ID() || a.plan.shot!=t.BurstIndex-1)
        return t.Rearm_Delay(slot);
    a.committed=true;
    const auto& p=a.plan;
    if (!p.multiple) return t.Rearm_Delay(slot);
    int next=-1,gap=0;
    if (t.BurstIndex<burst) {
        // Only roll once after the shot commits. Never replay earlier rolls
        // while polling a multi-tick animation frame.
        gap=p.interval<0 ? Random_Pick(3,5) : p.interval ? p.interval : 1;
        if (p.launch+gap<p.length) {
            next=p.launch+gap;
            a.continuing=true;
        } else t.BurstIndex=burst;
    }
    auto e=Native(YR_B_WEAPON_TIME,next,t.House,&t,t.TarCom);
    e.kind=YR_B_SEQUENCE_SHOT;
    e.type_index=p.weapon;
    e.data.scene.frame=p.shot;
    e.data.scene.layer=burst;
    e.data.scene.facing=slot;
    e.data.scene.resource=p.length;
    e.data.scene.type_name=w.Name();
    Reduce(e);
    return next<0 ? t.Rearm_Delay(slot) : gap;
}
int WeaponTime(const TechnoClass& t,const WeaponTypeClass& w,int slot,int burst,int kind,int original) noexcept {
    if (Enabled(YR_B_WEAPON_TIME) && t.IsActive && !t.IsInLimbo && t.House && t.TClass &&
        unsigned(slot)<TechnoTypeClass::MAX_WEAPONS && burst>0 && t.BurstIndex>0) {
        auto e=Native(YR_B_WEAPON_TIME,original,t.House,&t);
        if (e.actor.registration) {
            e.type_index=w.Fetch_ID();
            e.kind=kind;
            e.data.scene.frame=t.BurstIndex-1;
            e.data.scene.layer=burst;
            e.data.scene.facing=slot;
            e.data.scene.type_name=w.Name();
            if (kind==YR_B_CHARGED) {
                Reduce(e);
                return original;
            }
            const auto r=Decide(e);
            if (r.count) return r.dx==r.dy ? r.dx : Scen->RandomNumber(r.dx,r.dy);
        }
    }
    return kind==YR_B_JITTER ? Random_Pick(0,2) : original;
}
namespace {
YR_BEventV1 BurstEvent(const TechnoClass& t,int kind,const WeaponTypeClass* w,int slot) noexcept {
    auto e=Native(YR_B_BURST_CONTROL,0,t.House,&t,t.TarCom);
    e.kind=kind;
    e.type_index=w ? w->Fetch_ID() : -1;
    auto& d=e.data.scene;
    d.frame=t.BurstIndex;
    d.layer=w ? w->Burst : 0;
    d.resource=w ? w->ROF : 0;
    d.facing=slot;
    d.type_name=w ? w->Name() : nullptr;
    return e;
}
bool BurstActor(const TechnoClass& t) noexcept {
    return t.BurstIndex>0 && Enabled(YR_B_BURST_CONTROL) && t.IsActive && !t.IsInLimbo &&
        t.TClass && t.House && t.Strength>0 && !t.DestructionSettled;
}
}
int UnitRule(int kind,const TechnoClass& actor,const TechnoClass* target,int original,
             int low,int high,int a,int b,double x,double y) noexcept {
    if (!Enabled(YR_B_UNIT_RULE) || low>=high || !actor.TClass) return original;
    auto e=Native(YR_B_UNIT_RULE,original,actor.House,&actor,target);
    e.kind=kind;
    e.type_index=actor.TClass->Fetch_Heap_ID();
    e.data.unit_rule={low,high,a,b,x,y};
    return Reduce(e,low,high);
}
bool PreventScatter(const TechnoClass& victim,const WarheadTypeClass* warhead) noexcept {
    if (!warhead) return false;
    if (warhead->PreventScatterExplicit || !Enabled(YR_B_UNIT_RULE)) return warhead->PreventScatter;
    return UnitRule(YR_B_RULE_SCATTER_DEFAULT,victim,nullptr,warhead->PreventScatter,
                    0,1,warhead->Fetch_ID())!=0;
}
int InfantrySeats(const TechnoClass& t,int room) noexcept {
    if (room<=0 || !Enabled(YR_B_INFANTRY_LOAD) || !t.TClass) return room;
    auto e=Native(YR_B_INFANTRY_LOAD,room,t.House,&t,nullptr);
    e.data.scene.type_name=t.TClass->Name();
    return Reduce(e,0,room);
}
int FireOwner(const TechnoClass& t,int weapon,const char* animation,bool infantry) noexcept {
    if (!Enabled(YR_B_FIRE_OWNER)) return false;
    auto e=Native(YR_B_FIRE_OWNER,0,t.House,&t,nullptr);
    e.kind=2;
    e.type_index=weapon;
    e.data.scene.type_name=animation;e.data.scene.flags=infantry;
    const int policy=Reduce(e,0,63);
    if (policy&32) return policy;
    e.kind=infantry;
    return Reduce(e,0,1);
}
bool SkipBurstCharge(const BuildingClass& t,int slot) noexcept {
    if (!BurstActor(t) || !t.TarCom || unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS) return false;
    const auto* data=t.Get_Class_Weapon_Data(slot);
    const auto* w=data ? data->Weapon : nullptr;
    if (!w || t.BurstIndex>=w->Burst) return false;
    auto e=BurstEvent(t,YR_B_SKIP_CHARGE,w,slot);
    return e.actor.registration && Reduce(e,0,1)==1;
}
void BurstFired(const TechnoClass& t,const WeaponTypeClass& w,int slot,int burst) noexcept {
    if (!BurstActor(t) || burst<1 || unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS) return;
    auto e=BurstEvent(t,YR_B_BURST_FIRED,&w,slot);
    e.data.scene.layer=burst;
    if (e.actor.registration) Reduce(e,0,0);
}
bool RecountBurst(TechnoClass& t,const WeaponTypeClass* w,int slot,double rof) noexcept {
    if (!BurstActor(t) || (w ? unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS : t.TarCom!=nullptr) ||
        !(rof>=0. && rof<=INT32_MAX)) return false;
    auto e=BurstEvent(t,w ? YR_B_BURST_SWITCH : YR_B_BURST_IDLE,w,slot);
    if (!e.actor.registration) return false;
    const auto r=Decide(e);
    if (r.value!=1 || unsigned(r.dx)>=unsigned(Weapons.Count())) return false;
    const auto* old=Weapons[r.dx];
    if (!old || old==w || old->Burst<=t.BurstIndex || old->ROF<0) return false;
    const auto elapsed=uint32_t(e.tick)-uint32_t(r.dy);
    const auto limit=old->ROF>30 ? unsigned(old->ROF) : 30u;
    if (elapsed>INT32_MAX || (!w && elapsed<limit)) return false;
    const double duration=double(t.BurstIndex)/old->Burst*old->ROF*rof;
    if (!(duration>=0. && duration<=INT32_MAX)) return false;
    const int remaining=int(duration)-int(w ? elapsed : limit);
    t.BurstIndex=0;
    if (remaining<=0) return false;
    // Do not shorten an unrelated longer native lock.
    if (t.Arm.Value()<remaining) {
        t.ChargeTurretDelay=remaining;
        t.Arm=remaining;
    }
    return true;
}
YR_BPointV1 VisualEndpoint(int kind,const WeaponTypeClass* w,YR_BPointV1 source,YR_BPointV1 dest) noexcept {
    if (!w || !Enabled(YR_B_VISUAL_ENDPOINT)) return dest;
    auto e=Native(YR_B_VISUAL_ENDPOINT,0);
    e.position=source;
    e.kind=kind;
    e.type_index=e.data.flight.weapon=w->Fetch_ID();
    e.data.flight.weapon_name=w->Name();
    e.data.flight.destination=dest;
    const auto r=Decide(e);
    if (r.value!=1) return dest;
    const auto x=int64_t(dest.x)+r.dx,y=int64_t(dest.y)+r.dy;
    if (x<0 || y<0 || x>=MAP_CELL_W*CELL_LEPTON || y>=MAP_CELL_H*CELL_LEPTON ||
        !Map.Is_Valid(Coord(int(x),int(y),dest.z).As_Cell())) return dest;
    return {int(x),int(y),dest.z};
}
int ChargeFrame(const TechnoClass& t,int original) noexcept {
    if (!Enabled(YR_B_WEAPON_TIME) || !t.IsActive || t.IsInLimbo || !t.House ||
        !t.TClass || t.TClass->TurretCount<=0) return original;
    auto e=Native(YR_B_WEAPON_TIME,original,t.House,&t);
    if (!e.actor.registration) return original;
    e.kind=YR_B_CHARGE_FRAME;
    e.data.scene.resource=t.TClass->TurretCount;
    e.data.scene.frame=t.ChargeTurretDelay;
    e.data.scene.layer=t.Arm.Value();
    e.data.scene.facing=-1;
    return Reduce(e,0,t.TClass->TurretCount-1);
}
bool Recoil(const TechnoClass& t,const WeaponTypeClass& weapon,int slot) noexcept {
    if (!Enabled(YR_B_RECOIL) || unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS || !t.IsActive ||
        t.IsInLimbo || !t.House || !t.TClass) return true;
    auto e=Native(YR_B_RECOIL,1,t.House,&t);
    if (!e.actor.registration) return true;
    e.type_index=weapon.Fetch_ID();
    e.kind=slot;
    e.data.scene.type_name=weapon.Name();
    return Reduce(e,0,1)!=0;
}
double Rock(const WarheadTypeClass& wh,const TechnoClass* source,YR_BPointV1 point,int damage,double fallback) noexcept {
    if (!Enabled(YR_B_ROCK)) return fallback;
    auto e=Native(YR_B_ROCK,damage,source ? source->House : nullptr,source);
    e.position=point;
    e.type_index=wh.Fetch_ID();
    e.data.scene.type_name=wh.Name();
    const auto r=Decide(e);
    return r.count ? r.vx : fallback;
}
static int LiveLayer(const TechnoClass& t) noexcept {
    // A Foot may be between locomotors during a conversion.
    const auto* mobile=t.Is_Foot() ? static_cast<const FootClass*>(&t) : nullptr;
    return mobile && !mobile->Locomotion ? -1 : int(t.In_Which_Layer());
}
bool BuildingSparkles(BuildingClass& t,int delay) {
    if (!Enabled(YR_B_SPARKLES) || !t.Class || !t.House || !t.IsActive || t.IsInLimbo ||
        t.DestructionSettled || !Rule || !Rule->ChronoSparkle1 || !TacticalMap || delay<=0) return false;
    auto e=Native(YR_B_SPARKLES,0,t.House,&t);
    if (!e.actor.registration) return false;
    const auto center=t.Center_Coord(),origin=t.Render_Coord();
    const int slots=std::clamp(t.Class->MaxNumberOccupants,0,int(_countof(t.Class->MuzzleFlash)));
    const int occupied=std::clamp(t.Occupants.Count(),0,slots);
    e.type_index=t.Class->Fetch_Heap_ID();
    e.position={center.X,center.Y,center.Z};
    e.data.sparkle={delay,occupied,slots,{origin.X,origin.Y,origin.Z}};
    const auto r=Decide(e);
    if (!r.value) return false;
    const bool supplied=(r.value&YR_B_OFFSETS)!=0;
    const int count=supplied ? int(r.count) : r.value&YR_B_SLOTS ? slots :
        r.value&YR_B_OCCUPIED ? occupied : 0;
    // Visit only due slots (normally zero or one). Copy before any
    // constructor can call another listener and expire borrowed offsets.
    Coord points[256];
    int n=0;
    const int phase=Frame%delay;
    const int first=phase>0 ? delay-phase : -phase;
    for (int64_t i=first;i<count;i+=delay) {
        Point2D pixel;
        if (supplied) {
            const auto& p=r.offsets[i];
            if (p.x< -4096 || p.x>4096 || p.y< -4096 || p.y>4096 || p.z) return false;
            pixel=Point2D(p.x,p.y);
        } else pixel=t.Class->MuzzleFlash[i];
        const Coord at=origin+Coord(TacticalMap->Pixel_To_Lepton(pixel),0);
        if (supplied && (unsigned(at.X)>=MAP_CELL_W*CELL_LEPTON ||
            unsigned(at.Y)>=MAP_CELL_H*CELL_LEPTON || !Map.Is_Valid(at.As_Cell()))) return false;
        points[n++]=at;
    }
    auto* const art=Rule->ChronoSparkle1;
    for (int i=0;i<n;++i) {
        auto* anim=new AnimClass(art,points[i],0,1,ShapeFlags_Type(0x600),0,false);
        if (anim) anim->ZAdjust=-200;
    }
    if ((!count || (r.value&YR_B_CENTER)) && !phase)
        new AnimClass(art,center,0,1,ShapeFlags_Type(0x600),0,false);
    return true;
}
void InfantryRate(InfantryClass& t,int weapon,int reason) noexcept {
    if (!Enabled(YR_B_INFANTRY_RATE) || !t.Class || !t.Class->IsGattling || !t.House ||
        !t.IsActive || t.IsInLimbo || t.Strength<=0 || t.DestructionSettled) return;
    const int stages=t.Class->WeaponStages,stage=t.CurrentGattlingStage;
    if (stages<=0 || stages>int(_countof(t.Class->WeaponStage)) || unsigned(stage)>=unsigned(stages)) return;
    auto e=Native(YR_B_INFANTRY_RATE,0,t.House,&t,t.TarCom);
    if (!e.actor.registration) return;
    const bool locked=int(t.WeaponLock)>0 || t.DriverKilled;
    const bool deployed=t.IsDeployed();
    const bool rise=!deployed && !locked && t.TarCom && unsigned(weapon)<unsigned(stages*2) &&
        (reason==FIRE_OK || reason==FIRE_REARM || reason==FIRE_FACING || reason==FIRE_ROTATING);
    e.type_index=t.Class->Fetch_Heap_ID();
    e.data.rate={weapon,reason,stage,stages,t.GattlingValue,int(deployed),int(locked),int(rise)};
    const int step=Reduce(e,-1,1);
    if (step<0) t.GattlingRateDown(1);
    else if (step>0 && rise && t.Class->RateUp>0 &&
        int64_t(t.GattlingValue)+t.Class->RateUp<=INT32_MAX) t.GattlingRateUp(1);
}
int WaterSequence(const InfantryClass& t,int original,int mapped,int land) noexcept {
    if (!Enabled(YR_B_WATER_SEQUENCE) || !t.Class || !t.Class->DoControls || !t.House ||
        unsigned(original)>0x29u || unsigned(mapped)>0x29u) return mapped;
    auto e=Native(YR_B_WATER_SEQUENCE,0,t.House,&t);
    if (!e.actor.registration) return mapped;
    const auto* frames=t.Class->DoControls;
    const bool secondary=original==0x28 || original==0x29;
    const int slot=secondary ? 1 : original==4 || original==8 ? 0 : -1;
    e.type_index=t.Class->Fetch_Heap_ID();
    e.data.water={land,original,mapped,slot,frames[original].Count,frames[mapped].Count,frames[0x16].Count};
    const int mode=Reduce(e,0,2);
    if (mode==2 && secondary && frames[0x16].Count>0) return 0x16;
    return (mode==1 || (mode==2 && secondary)) && frames[original].Count>0 ? original : mapped;
}
bool InitialGuard(const TechnoClass& t) noexcept {
    if (!Enabled(YR_B_GUARD_MODE) || !t.TClass || !t.TClass->Gunner || !t.House ||
        !t.IsActive || t.IsInLimbo || t.DestructionSettled || t.Strength<=0) return true;
    auto e=Native(YR_B_GUARD_MODE,1,t.House,&t);
    if (!e.actor.registration) return true;
    e.type_index=t.TClass->Fetch_Heap_ID();
    e.data.guard={t.CurrentWeaponNumber,int(t.House->Is_Human_Player()),t.Cargo.How_Many()};
    return Reduce(e,0,1)!=0;
}
bool AllowFallback(const TechnoClass& t,const AbstractClass& target,
    const WeaponTypeClass& primary,const WeaponTypeClass& secondary) noexcept {
    if (!Enabled(YR_B_FALLBACK) || !t.TClass || !t.House || !t.IsActive || t.IsInLimbo ||
        t.Strength<=0 || t.DestructionSettled || !secondary.Bullet) return true;
    auto e=Native(YR_B_FALLBACK,1,t.House,&t,&target);
    if (!e.actor.registration || (target.Is_Techno() && !e.target.registration)) return true;
    e.type_index=t.TClass->Fetch_Heap_ID();
    e.kind=target.Fetch_RTTI();
    const auto* unit=target.Is_Techno() ? static_cast<const TechnoClass*>(&target) : nullptr;
    const auto pos=target.As_Coord();
    e.position={pos.X,pos.Y,pos.Z};
    e.data.fallback={primary.Fetch_ID(),secondary.Fetch_ID(),secondary.Bullet->Fetch_ID(),
        int(secondary.Bullet->IsAntiAircraft),int(target.In_Air()),unit ? LiveLayer(*unit) : -1,
        t.Ammo,secondary.AmmoCost,int(secondary.HasAmmo(t.Ammo))};
    return Reduce(e,0,1)!=0;
}
static_assert(sizeof(YR_BEventV1{}.data.hit_policy)<=sizeof(YR_BFlightV1));
int BlastMode(int phase,const WarheadTypeClass& wh,const TechnoClass* source,const HouseClass* owner,
    const AbstractClass* target,YR_BPointV1 point,int amount,int projectile) noexcept {
    if (!Enabled(YR_B_HIT_POLICY)) return -1;
    auto e=Native(YR_B_HIT_POLICY,0,owner ? owner : source ? source->House : nullptr,source,target);
    e.kind=phase;
    e.type_index=wh.Fetch_ID();
    e.position=point;
    auto& h=e.data.hit_policy;
    h.warhead=wh.Name();
    h.amount=amount;
    h.projectile=projectile;
    const auto r=Decide(e);
    return r.value==YR_B_POLICY_SINGLE ? r.dx : r.value==YR_B_POLICY_MERGE ? 0 : -1;
}
int Protection(const TechnoClass& t,const WarheadTypeClass* wh,const TechnoClass* source,
    const HouseClass* owner,int amount,bool receive) noexcept {
    if (!wh || !Enabled(YR_B_PROTECTION) || !t.IsActive || t.DestructionSettled || t.Strength<=0) return 0;
    auto e=Native(YR_B_PROTECTION,0,owner ? owner : source ? source->House : nullptr,source,&t);
    if (!e.target.registration) return 0;
    e.type_index=wh->Fetch_ID();
    e.kind=t.ForceShielded ? 2 : 1;
    e.instance=receive;
    e.data.hit_policy.warhead=wh->Name();
    e.data.hit_policy.amount=amount;
    e.data.hit_policy.victim=HouseKey(t.House);
    return Reduce(e,-1,1);
}
namespace {
HouseClass* House(YR_BHouseV1) noexcept;
thread_local uint64_t quietVictim{};
}
int32_t PlaceWreck(const YR_PlacementV1& request,YR_TechnoRefV1* out) noexcept {
    if (!out) return YR_SIM_BAD_ARGUMENT;
    *out={};
    if (InCallback() || !Enabled(YR_B_DELIVERY)) return YR_SIM_DENIED;
    if (request.struct_size<sizeof(request)) return YR_SIM_BAD_ARGUMENT;
    return Modules::PlaceWreck(request,out);
}
#include "yrpp_b_search.inc"
bool Provokes(int kind,const ObjectClass& victim,const AbstractClass* source,const WarheadTypeClass* wh) noexcept {
    if (!wh || !Enabled(YR_B_PROVOKE) || !victim.Is_Techno()) return true;
    const auto& t=static_cast<const TechnoClass&>(victim);
    auto e=Native(YR_B_PROVOKE,1,t.House,&t,source);
    e.kind=kind;
    e.instance=t.House && t.House->Is_Human_Player();
    e.type_index=wh->Fetch_ID();
    e.data.hit_policy.warhead=wh->Name();
    return Reduce(e,0,1)!=0;
}
int AutoStructure(const TechnoClass& actor,const TechnoClass& target,const WeaponTypeClass* weapon) noexcept {
    // Explicit structure policy takes precedence over the optional fallback.
    const bool structure=Enabled(YR_B_AUTO_STRUCTURE);
    const bool ai=actor.House && !actor.House->Is_Human_Player();
    if (!structure && !Enabled(YR_B_ORDER_POLICY) && !(ai && Enabled(YR_B_UNIT_RULE))) return -1;
    auto e=Native(YR_B_AUTO_STRUCTURE,-1,actor.House,&actor,&target);
    e.instance=actor.House && actor.House->Is_Human_Player();
    e.type_index=weapon ? weapon->Fetch_ID() : -1;
    e.data.scene.type_name=weapon ? weapon->Name() : nullptr;
    const auto policy=structure ? Reduce(e,-1,1) : -1;
    if (policy!=-1 || !actor.MegaMissionIsAttackMove() || !target.House || !actor.House ||
        actor.House->Is_Ally(&target)) return policy;
    if (ai) {
        const int chosen=UnitRule(YR_B_RULE_AI_STRUCTURE,actor,&target,-1,-1,1,e.type_index);
        if (chosen!=-1 || !structure) return chosen;
    }
    return OrderRule(YR_B_POLICY_AGGRESSIVE,actor,0,&target,weapon) ? 1 : -1;
}
bool HitCredits(const WarheadTypeClass& wh,const TechnoClass* source,const HouseClass* owner,
    YR_BPointV1 at,bool commit) {
    auto e=Native(YR_B_HIT_CREDITS,0,owner ? owner : source ? source->House : nullptr,source);
    auto* h=House(e.owner);
    if (!h || h->IsDefeated) return true;
    e.type_index=wh.Fetch_ID();
    e.position=at;
    e.kind=commit ? 2 : 1;
    e.data.hit_policy.warhead=wh.Name();
    const int amount=Reduce(e,-INT_MAX,INT_MAX);
    if (!amount) return true;
    const bool enough=amount>0 || h->Available_Money()>=-amount;
    if (!commit) return enough;
    int posted=0;
    if (enough) posted=amount<0 ? -h->Spend_Money(-amount) :
        YR::Common::Economy::Engine::SettleCredits(*h,amount).actual;
    e.stage=YR_B_HIT_POSTED;
    e.data.hit_policy.amount=amount;
    e.original=e.current=posted;
    Reduce(e,posted,posted);
    return posted==amount;
}
bool QuietRelease(const TechnoClass& t) noexcept {
    return quietVictim && quietVictim==Ref(&t).registration;
}
bool ReleaseHit(TechnoClass& t,const TechnoClass* source,HouseClass*& owner,
    const WarheadTypeClass& wh,int amount) {
    if (!t.IsActive || t.IsInLimbo || t.Strength<=0 || t.DestructionSettled || t.IsSinking) return false;
    const int mask=(t.MindControlledBy && t.MindControlledBy->CaptureManager ? YR_B_FREE_VICTIM : 0) |
        (t.CaptureManager && t.CaptureManager->ControlNodes.Count() ? YR_B_FREE_CONTROLLED : 0) |
        (t.IsDisguised() && (t.Fetch_RTTI()==RTTI_UNIT || t.Fetch_RTTI()==RTTI_INFANTRY) ? YR_B_CLEAR_DISGUISE : 0);
    const bool change=Enabled(YR_B_HIT_CHANGE);
    if (!mask && !change) return false;
    auto e=Native(YR_B_HIT_RELEASE,0,owner ? owner : source ? source->House : nullptr,source,&t);
    if (!e.target.registration) return false;
    e.kind=mask;
    e.type_index=wh.Fetch_ID();
    e.data.hit_transfer={wh.Name(),HouseKey(t.House),0.,amount,YR_B_CRIT_PREQUALIFIED};
    const int flags=mask ? Reduce(e,0,15) : 0;
    if (!(flags&mask) && !change) return false;
    auto present=[&] {
        const TechnoClass* live=nullptr;
        return TechnoRefs::ResolveRef(&e.target,YR_TECHNO_ANY_TYPE,live)==YR_TECHNO_OK &&
            live==&t && !live->IsInLimbo && live->Strength>0 && !live->DestructionSettled;
    };
    if (!present()) return false;
    bool changed=false;
    if ((flags&mask&YR_B_FREE_VICTIM) && t.MindControlledBy && t.MindControlledBy->CaptureManager) {
        struct SoundScope {
            uint64_t prior=quietVictim;
            ~SoundScope() { quietVictim=prior; }
        } scope;
        quietVictim=flags&YR_B_FREE_QUIET ? e.target.registration : 0;
        t.MindControlledBy->CaptureManager->FreeUnit(&t);
        if (!present()) return true;
        changed=!t.MindControlledBy;
        owner=t.House;
        e.owner=HouseKey(owner);
    }
    if ((flags&mask&YR_B_FREE_CONTROLLED) && t.CaptureManager && t.CaptureManager->Owner==&t) {
        // Only the existing owner's captive list, once on an explicit all-release.
        // Each node must return its own unit; no extra world or type index.
        t.CaptureManager->FreeAll();
        if (!present()) return true;
        changed=true;
    }
    if (change && t.TClass && t.House) {
        e.stage=YR_B_HIT_CHANGE;
        e.kind=1;
        e.instance=t.TClass->Fetch_Heap_ID();
        e.data.hit_transfer.victim=HouseKey(t.House);
        const int mode=Reduce(e,0,2);
        auto* next=mode ? House(e.owner) : nullptr;
        if (next && (next!=t.House || mode==2) && !next->IsDefeated && !t.IsMindControlled() &&
            (mode!=2 || !t.TClass->ImmuneToPsionics)) {
            YR::Common::Engine::OwnerTransfer transfer(t,next);
            // FreeUnit can already have restored this house. ApplyOwnerChange
            // still applies permanent control without a second owner change.
            const bool accepted=next==t.House || t.Captured(next,true);
            if (!present()) return true;
            if (accepted && t.House==next) {
                changed=true;
                if (mode==2) {
                    t.MindControlledByAUnit=true;
                    e.kind=2;
                    e.original=e.current=-1;
                    const int ring=Reduce(e,-1,AnimTypes.Count()-1);
                    auto* art=unsigned(ring)<unsigned(AnimTypes.Count()) ? AnimTypes[ring] : nullptr;
                    if (art && !t.MindControlRingAnim && (art->End>=0 || art->Get_Image_Data())) {
                        const bool site=t.Fetch_RTTI()==RTTI_BUILDING;
                        const int dz=site ? static_cast<BuildingClass&>(t).Class->ZHeight*LEVEL_LEPTON_H :
                            t.TClass->MindControlRingOffset;
                        auto* fx=new AnimClass(art,t.Position+Coord(0,0,dz),0,1,ShapeFlags_Type(0x600),0,false);
                        if (fx && (fx->IsInLimbo || !present() || t.House!=next)) fx->Release();
                        else if (fx) {
                            t.MindControlRingAnim=fx;
                            fx->Attach_To(&t);
                            if (site) fx->ZAdjust=-1024;
                        }
                    }
                }
                transfer.Commit();
                if (!present()) return true;
            }
        }
        if (t.Is_Foot() && t.TClass && t.House) {
            e.kind=3;
            e.original=e.current=-1;
            e.instance=t.TClass->Fetch_Heap_ID();
            e.data.hit_transfer.victim=HouseKey(t.House);
            const int to=Reduce(e,-1,INT_MAX);
            if (to>=0 && to!=e.instance) {
                const bool converted=Delivery::Commit({e.target,e.instance,t.House->Fetch_ID(),to});
                if (!present()) return true;
                changed|=converted;
            }
        }
    }
    if ((flags&mask&YR_B_CLEAR_DISGUISE) && t.IsDisguised()) {
        t.ClearDisguise();
        changed=true;
    }
    return changed;
}
bool ExpelParasite(const FootClass& t,const TechnoClass* source,const HouseClass* owner,
    const WarheadTypeClass* wh,int amount) noexcept {
    const FootClass* p=t.ParasiteEatingMe;
    if (!p || !p->ParasiteImUsing || p->ParasiteImUsing->Owner!=p ||
        p->ParasiteImUsing->Victim!=&t) return false;
    if (!wh || !Enabled(YR_B_PARASITE_EXIT) || !p->TClass || !t.IsActive || t.IsInLimbo ||
        t.DestructionSettled || t.Strength<=0) return amount<0;
    auto e=Native(YR_B_PARASITE_EXIT,amount<0,owner ? owner : source ? source->House : nullptr,source,&t);
    if (!e.target.registration) return amount<0;
    e.kind=p->Fetch_RTTI();
    e.instance=p->TClass->Fetch_Heap_ID();
    e.type_index=wh->Fetch_ID();
    e.data.hit_policy.warhead=wh->Name();
    e.data.hit_policy.victim=HouseKey(t.House);
    e.data.hit_policy.amount=amount;
    return Reduce(e,0,1)!=0;
}
void TargetTiming(int phase,const TechnoClass& t,const TechnoClass* source,const HouseClass* owner,
    const WarheadTypeClass& wh,int amount,int distance,YR_BPointV1 at) noexcept {
    if (!t.IsActive || t.IsInLimbo || t.Strength<=0 || t.DestructionSettled || t.IsSinking) return;
    auto e=Native(YR_B_TARGET_TIMING,amount,owner ? owner : source ? source->House : nullptr,source,&t);
    if (!e.target.registration) return;
    e.kind=phase;
    e.type_index=wh.Fetch_ID();
    if (t.TClass) {
        e.instance=YR_B_TIMING_FACTS |
            (wh.Versus(ArmorType(Shield::Armor(t,wh)))!=0.0 ? YR_B_TIMING_NONZERO : 0) |
            (t.IsBeingWarpedOut() ? YR_B_TIMING_WARPING : 0) |
            (t.TClass->IsVoxel ? YR_B_TIMING_VOXEL : 0);
    }
    e.position=at;
    auto& h=e.data.hit_policy;
    h.warhead=wh.Name();
    h.victim=HouseKey(t.House);
    h.amount=amount;
    h.distance=distance;
    h.health=t.Strength;
    h.maximum=t.TClass ? t.TClass->MaxStrength : 0;
    Reduce(e,amount,amount);
}
int HitDecision::Scale(int amount) const noexcept {
    if (!amount || factor==1.) return amount;
    const double product=double(amount)*factor;
    if (!(product>=INT32_MIN && product<=INT32_MAX)) return amount;
    const int scaled=int(product);
    return !scaled && keepOne && (factor!=0. || keepZero) ? (amount>0 ? 1 : -1) : scaled;
}
HitDecision HitPolicy(int phase,const TechnoClass& t,const TechnoClass* source,const HouseClass* owner,
    const WarheadTypeClass& wh,int amount,int distance,int projectile,const Directional::Shot* shot) noexcept {
    const bool effects=phase==YR_B_POLICY_EFFECTS;
    if (effects && (!t.IsActive || t.IsInLimbo || !t.TClass || t.Strength<=0 || t.DestructionSettled ||
        t.IsSinking || t.IsBeingWarpedOut() || !wh.Affects_House(source && source->House ? source->House : owner,t.House)))
        return {true};
    if (!effects && (!Enabled(YR_B_HIT_POLICY) || !t.IsActive || !t.TClass || t.DestructionSettled)) return {};
    const auto armor=effects ? ArmorType(Shield::Armor(t,wh)) : t.TClass->Armor;
    const auto verses=wh.Versus(armor);
    if (effects && wh.EffectsRequireVerses && !verses) return {true};
    if (effects && !Enabled(YR_B_HIT_POLICY)) return {};
    const auto* from=source && source->House ? source->House : owner;
    auto e=Native(YR_B_HIT_POLICY,phase==YR_B_POLICY_RECEIVE ? YR_B_POLICY_HEALTH : 0,from,source,&t);
    if (!e.target.registration) return {};
    e.kind=phase;
    e.type_index=wh.Fetch_ID();
    e.position={t.Position.X,t.Position.Y,t.Position.Z};
    auto& h=e.data.hit_policy;
    h.warhead=wh.Name();
    h.victim=HouseKey(t.House);
    h.armor=armor;
    h.verses=verses;
    if (effects) e.instance=wh.EffectsRequireVerses ? int(t.In_Air()) : -1;
    h.projectile=projectile;
    h.amount=amount;
    h.distance=distance;
    h.health=t.Strength;
    h.maximum=t.TClass->MaxStrength;
    h.rank=t.Veterancy.Is_Elite()?2:t.Veterancy.Is_Veteran()?1:0;
    h.asleep=t.CurrentMission==MISSION_SLEEP;
    h.harmless=t.CurrentMission==MISSION_HARMLESS;
    if (phase==YR_B_POLICY_RECEIVE && shot && shot->weapon && shot->weapon->WarheadPtr==&wh &&
        unsigned(shot->incoming)<=65535 && unsigned(distance)<=64 && t.Fetch_RTTI()==RTTI_UNIT &&
        !Directional::Service()) {
        e.instance=shot->weapon->Fetch_ID();
        h.incoming=shot->incoming;
        h.facing=t.PrimaryFacing.Current().As_Int()&65535;
    }
    h.neutral=t.House && t.House->Class && !_stricmp(t.House->Class->Name(),"Neutral");
    h.affects_enemies=wh.AffectsEnemies;
    if (from && t.House) h.relation=from==t.House ? 1 : from->Is_Ally(t.House) ? 2 : 3;
    if (e.actor.registration && source && source->IsActive && !source->DestructionSettled) {
        h.self=source==&t;
        h.source_health=source->Strength;
        h.source_maximum=source->TClass ? source->TClass->MaxStrength : 0;
        h.berserk=source->Berzerk;
    } else e.actor={};
    const auto r=Decide(e);
    return {r.value==YR_B_POLICY_DENY,(r.value&YR_B_POLICY_ALLIED)!=0,
        (r.value&YR_B_POLICY_SCALE) ? r.vx : 1.,(r.value&YR_B_POLICY_KEEP_ONE)!=0,
        (r.value&YR_B_POLICY_KEEP_ZERO)!=0,
        (r.value&YR_B_POLICY_HEALTH) ? r.vy : 0.,(r.value&YR_B_POLICY_HEALTH) ? r.vz : 0.};
}
bool ImpactAmmo(int phase,TechnoClass& t,const TechnoClass* source,const HouseClass* owner,
    const WarheadTypeClass& wh,int amount,int distance,YR_BPointV1 impact,YR_BPointV1 projectile,int stage,bool qualified) noexcept {
    if (!t.IsActive || t.IsInLimbo || t.Strength<=0 || t.DestructionSettled || t.IsSinking ||
        !t.TClass || t.TClass->MaxAmmo<=0 || t.Ammo<0 || !t.House || t.IsBeingWarpedOut()) return false;
    auto e=Native(stage,t.Ammo,owner ? owner : source ? source->House : nullptr,source,&t);
    if (!e.target.registration) return false;
    e.type_index=t.TClass->Fetch_Heap_ID();
    e.kind=phase;
    e.position=impact;
    const int layer=LiveLayer(t);
    e.data.impact_ammo={projectile,{t.Position.X,t.Position.Y,t.Position.Z},HouseKey(t.House),
        wh.Fetch_ID(),amount,distance,t.TClass->MaxAmmo,int(t.In_Air()),layer,float(wh.SpreadFactor),
        qualified ? unsigned(YR_B_CRIT_PREQUALIFIED) : 0u};
    const int rounds=Reduce(e,0,t.TClass->MaxAmmo);
    if (rounds==t.Ammo) return false;
    t.Ammo=rounds;
    t.Mark(MARK_CHANGE);
    return true;
}
void ContactAmmo(TechnoClass& t,const TechnoClass* actor,const HouseClass* owner,
    const WarheadTypeClass* wh,int amount,int distance) noexcept {
    if (wh && Enabled(YR_B_IMPACT_AMMO))
        ImpactAmmo(YR_B_CONTACT,t,actor,owner,*wh,amount,distance,{t.Position.X,t.Position.Y,t.Position.Z});
}
int ReloadDuration(const TechnoClass& unit,int native,bool empty) noexcept {
    if (native<=0 || !Enabled(YR_B_RELOAD_DURATION) || !unit.TClass || !unit.House ||
        !unit.IsActive || unit.DestructionSettled || unit.Strength<=0) return native;
    auto event=Native(YR_B_RELOAD_DURATION,native,unit.House,&unit);
    if (!event.actor.registration) return native;
    event.kind=empty;
    event.type_index=unit.TClass->Fetch_Heap_ID();
    event.data.reload={unit.Ammo,unit.TClass->MaxAmmo,
        unit.Veterancy.Is_Elite() ? 2 : unit.Veterancy.Is_Veteran() ? 1 : 0};
    return Reduce(event,1,INT32_MAX);
}
namespace {
thread_local TechnoClass* motionUnit=nullptr;
thread_local bool motionPlan=false;
bool WorldPoint(YR_BPointV1) noexcept;
void EmitMotion(const YR_BEventV1& origin,const YR_BReplyV1& reply) noexcept;
int32_t __cdecl SampleMotion(YR_BPointV1 flh,uint32_t flags,YR_BMotionSampleV1* out) noexcept {
    auto* unit=motionUnit;
    if (!unit || !out || out->struct_size<sizeof(*out) || flags>3 ||
        flh.x< -32768 || flh.x>32767 || flh.y< -32768 || flh.y>32767 ||
        flh.z< -32768 || flh.z>32767) return 0;
    YR_BMotionSampleV1 s{sizeof(s)};
    auto* foot=unit->Is_Foot() ? static_cast<FootClass*>(unit) : nullptr;
    const bool loco=foot && foot->Locomotion;
    Matrix3D m;
    if (loco) {
        m=foot->Locomotion->Draw_Matrix(nullptr);
        s.underground=foot->Locomotion->In_Which_Layer()==LAYER_UNDERGROUND;
        if (flags&2) {
            try {
                IPersistPtr persist(foot->Locomotion);
                CLSID id{};
                s.drop_pod=persist && SUCCEEDED(persist->GetClassID(&id)) && id==CLSID_BallisticLocomotion;
            } catch (...) { return 0; }
        }
    } else m.Make_Identity();
    const auto body=unit->PrimaryFacing.Current().As_Radian32();
    if (flags&1) {
        m.Translate(unit->TClass->TurretOffset,0,0);
        m.Rotate_Z(unit->Turret_Facing().As_Radian32()-(loco ? body : 0.));
    } else if (!loco) m.Rotate_Z(body);
    m.Translate(flh.x,flh.y,flh.z);
    const Vector3 delta=m*Vector3(0,0,0);
    const Coord at=unit->Render_Coord()+Coord(delta.X,-delta.Y,delta.Z);
    s.point={at.X,at.Y,at.Z};
    if (motionPlan) { *out=s; return 1; }
    s.observer=Session.MultiplayerObserver!=0;
    s.allied=PlayerPtr && unit->House && unit->House->Is_Ally(PlayerPtr);
    if (PlayerPtr && Map.Is_Valid(at.As_Cell())) {
        s.shrouded=Map.Is_Shrouded(at);
        s.fog=Map.Is_Under_Fog(at);
        if (Map.Is_Valid(unit->PositionCoord.As_Cell()))
            s.sensed=YR::Common::Coverage::Sensed(Map[unit->PositionCoord],PlayerPtr->HeapID);
    } else s.shrouded=s.fog=1;
    if (out->struct_size>=sizeof(YR_BMotionColorV1)) {
        int rgb=-1;
        if (unit->House) {
            const auto& c=unit->House->LaserColor;
            rgb=(c.Get_Red()<<16)|(c.Get_Green()<<8)|c.Get_Blue();
        }
        s.struct_size=sizeof(YR_BMotionColorV1);
        *reinterpret_cast<YR_BMotionColorV1*>(out)={s,rgb};
    } else *out=s;
    return 1;
}
}
void TrailStep(int kind,int id,int type,const char* name,const HouseClass* owner,
    YR_BPointV1 previous,YR_BPointV1 current,bool removed,bool invisible,bool rebase) noexcept {
    // This stage is specific to moving projectiles and voxel debris. Do not
    // enable generic SPAWN/UPDATE/DESTROY for every particle and animation.
    if (id<=0 || type<0 || !Enabled(YR_B_TRAIL_PLAN)) return;
    auto e=Native(YR_B_TRAIL_PLAN,0,owner);
    e.kind=kind;e.instance=id;e.type_index=type;e.position=current;
    auto& d=e.data.trail;
    d={sizeof(d),removed,invisible,-1,YR::Common::Scenario().generation,name,previous,rebase};
    if (owner) {
        const auto& c=owner->LaserColor;
        d.house_rgb=(c.Get_Red()<<16)|(c.Get_Green()<<8)|c.Get_Blue();
    }
    const auto reply=Decide(e);
    if (!removed && reply.value==1 && reply.count && reply.emissions) EmitMotion(e,reply);
}
void Motion(TechnoClass& unit,bool removed) noexcept {
    if (motionUnit || !unit.TClass || !Enabled(YR_B_MOTION)) return;
    auto e=Native(YR_B_MOTION,unit.TClass->MissileSpawn ? YR_B_MOTION_MISSILE : 0,unit.House,&unit);
    e.instance=unit.Fetch_ID();
    e.kind=unit.Fetch_RTTI();
    e.type_index=unit.TClass->Fetch_Heap_ID();
    auto& d=e.data.motion;
    d.name=unit.TClass->Name();
    d.removed=removed || !unit.IsActive || unit.IsInLimbo || unit.Strength<=0;
    if (!d.removed) {
        const Coord at=unit.Get_Coord();
        e.position={at.X,at.Y,at.Z};
        d.mission=unit.CurrentMission;
        d.moving_order=d.mission==MISSION_MOVE || d.mission==MISSION_ATTACK_MOVE || unit.MegaMissionIsAttackMove();
        d.cloaked=unit.Cloak==CLOAKED || unit.Cloak==CLOAKING;
        d.uncloaking=unit.Cloak==UNCLOAKING;
        d.selected=unit.IsSelected;
        d.hovered=unit.IsMouseHovering;
        d.airborne=unit.In_Air();
        d.spawn_owner=unit.SpawnOwner ? unit.SpawnOwner->Fetch_ID() : 0;
        d.body=unit.PrimaryFacing.Current().As_Int();
        d.turret=unit.Turret_Facing().As_Int();
        d.sample=SampleMotion;
        motionUnit=&unit;
    }
    Reduce(e,0,0);
    if (Enabled(YR_B_MOTION_PLAN)) {
        d.selected=d.hovered=0;
        e.stage=YR_B_MOTION_PLAN;
        motionPlan=true;
        const auto reply=Decide(e);
        motionPlan=false;
        motionUnit=nullptr;
        if (!d.removed && reply.value==1 && reply.count && reply.emissions) EmitMotion(e,reply);
    } else motionUnit=nullptr;
}
int RadarOrigin(int side,int style,int x,int width) noexcept {
    if (side<0 || unsigned(style)>2 || width<140 || !Enabled(YR_B_RADAR_ORIGIN)) return x;
    auto e=Native(YR_B_RADAR_ORIGIN,x,PlayerPtr);
    e.type_index=side;
    e.kind=style;
    e.position={width,140,0};
    return Reduce(e,0,width-140);
}
void BindOwnedAnimation(AnimClass& a,TechnoClass* source,HouseClass* origin) noexcept {
    // A trailer can outlive its invoker. The house and the weak invoker link serve different purposes.
    if (a.Type && a.Type->Makes_Infantry()) a.Set_Infantry_Owner(origin,nullptr,origin,true);
    else a.FUN_00424CA0(origin);
    BindInvoker(a,source,origin);
}
void BindInvoker(AnimClass& a,TechnoClass* source,HouseClass* origin) noexcept {
    a.AnimationInvoker=source;
    if (!Enabled(YR_B_INVOKER) || !a.Type) return;
    auto e=Native(YR_B_INVOKER,0,origin ? origin : source ? source->House : nullptr,a.OwnerObject,source);
    e.instance=a.Fetch_ID();
    e.type_index=a.Type->Fetch_Heap_ID();
    const auto pos=a.Center_Coord();
    e.position={pos.X,pos.Y,pos.Z};
    e.data.scene.type_name=a.Type->Name();
    Reduce(e,0,0);
}
int AnimCredit(const YR_BEventV1& e,HouseClass*& h) noexcept {
    const auto r=Decide(e);
    if (!r.owner.generation) return r.value;
    if (!YR::Common::Scenario().Accepts(r.owner.generation) ||
        unsigned(r.owner.slot)>=unsigned(Houses.Count())) return 0;
    auto* owner=Houses[r.owner.slot];
    if (!owner || owner->Fetch_ID()!=r.owner.id) return 0;
    h=owner;
    return r.value|8;
}
TechnoClass* FlightTarget(const YR_TechnoRefV1& ref) noexcept {
    const TechnoClass* p=nullptr;
    return TechnoRefs::ResolveRef(&ref,YR_TECHNO_ANY_TYPE,p)==YR_TECHNO_OK ? const_cast<TechnoClass*>(p) : nullptr;
}
HouseClass* Attribution(HouseClass* h,const TechnoClass* actor,const AbstractClass* target,
    int id,int weapon,int warhead) noexcept {
    auto e=Native(YR_B_ATTRIBUTION,0,h,actor,target);
    e.instance=id;
    e.data.combat.weapon=weapon;
    e.data.combat.warhead=warhead;
    const auto reply=Decide(e);
    if (reply.value==YR_B_NO_OWNER) return nullptr;
    if (reply.value!=1 || !YR::Common::Scenario().Accepts(reply.owner.generation) ||
        unsigned(reply.owner.slot)>=unsigned(Houses.Count())) return h;
    auto* owner=Houses[reply.owner.slot];
    return owner && owner->Fetch_ID()==reply.owner.id ? owner : h;
}
namespace {
const TechnoClass* selectingActor;
const TechnoClass* selectingTarget;
int32_t ProbeCandidate(const TechnoClass* a,const TechnoClass* t,int slot,int checkRange,YR_BCandidateV1* out,bool concrete=false) noexcept {
    if (!a || !t || !a->TClass || !t->TClass || !out ||
        out->struct_size<sizeof(*out) || unsigned(checkRange)>1 ||
        unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS || !a->Is_Valid_Weapon_Index(slot) ||
        a->IsInLimbo || t->IsInLimbo || !a->IsActive || !t->IsActive || !a->House || !t->House) return 0;
    // Can_Fire reads the target's movement layer. Detached foot objects
    // with no locomotor cannot provide a valid candidate snapshot.
    if (t->Is_Foot() && !static_cast<const FootClass*>(t)->Locomotion) return 0;
    const auto* data=a->Get_Class_Weapon_Data(slot);
    const auto* w=data ? data->Weapon : nullptr;
    if (!w || !w->Bullet || !w->WarheadPtr || !t->Get_Cell_Ptr() || !a->Get_Cell_Ptr()) return 0;
    const auto land=t->Get_Cell_Ptr()->Land_Type();
    const auto* wh=w->WarheadPtr;
    const auto armor=ArmorType(Shield::Armor(*t,wh));
    if ((wh->Parasite && a->Is_Foot() && !static_cast<const FootClass*>(a)->ParasiteImUsing) ||
        (wh->MindControl && !wh->PermanentControl && !a->CaptureManager)) return 0;
    const auto verdict=concrete ? a->Can_Fire(const_cast<TechnoClass*>(t),slot,checkRange!=0) :
        a->TechnoClass::Can_Fire(const_cast<TechnoClass*>(t),slot,checkRange!=0);
    *out={sizeof(*out),w->Fetch_ID(),wh->Fetch_ID(),w->AmmoCost,w->HasAmmo(a->Ammo),w->NeverUse,
        w->Bullet->IsAntiAircraft,w->Bullet->IsAntiGround,w->MinimumRange,a->Weapon_Range(slot),
        t->In_Air(),!t->IsOnBridge && !t->In_Air() && (land==LAND_WATER || land==LAND_BEACH),
        t->IsOnBridge,verdict==FIRE_OK,int(verdict),int(wh->Versus_Flags(armor)),wh->Versus(armor)};
    return 1;
}
int32_t __cdecl Candidate(int slot,int checkRange,YR_BCandidateV1* out) noexcept {
    return InCallback() && ProbeCandidate(selectingActor,selectingTarget,slot,checkRange,out);
}
}
int PointWeapon(const TechnoClass& actor,const AbstractClass& target) noexcept {
    if (!Enabled(YR_B_WEAPON_POINT) || !actor.TClass || target.Is_Techno()) return -1;
    auto e=Native(YR_B_WEAPON_POINT,-1,actor.House,&actor);
    if (!e.actor.registration) return -1;
    const auto p=target.As_Coord();
    e.position={p.X,p.Y,p.Z};
    e.kind=int(target.Fetch_RTTI());
    e.instance=target.Fetch_ID();
    const int slot=Reduce(e,0,TechnoTypeClass::MAX_WEAPONS-1);
    if (unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS || !actor.Is_Valid_Weapon_Index(slot)) return -1;
    const auto* data=actor.Get_Class_Weapon_Data(slot);
    return data && data->Weapon ? slot : -1;
}
bool MayRecruit(const FootClass& t) noexcept {
    if (!Enabled(YR_B_RECRUIT_CHECK)) return true;
    auto e=Native(YR_B_RECRUIT_CHECK,1,t.House,&t);
    e.kind=t.Fetch_RTTI();
    e.type_index=t.TClass ? t.TClass->Fetch_Heap_ID() : -1;
    e.data.recruit={int(t.IsActive),t.Strength,int(t.IsSinking),int(t.IsAutocreateRecruitable),
        int(t.Is_Entering_Structure()),int(t.Is_Draining()),int(t.BunkerLinkedItem!=nullptr),
        int(t.LocomotorSource!=nullptr)};
    return Reduce(e,0,1)!=0;
}
void InitialScan(TechnoClass& t) noexcept {
    if (!Enabled(YR_B_SCAN_INITIAL) || !t.House || !t.TClass || !Scen ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running ||
        !Scen->RandomNumber.Valid_State() || Scen->RandomNumber.unknown_00) return;
    auto e=Native(YR_B_SCAN_INITIAL,0,t.House,&t);
    e.type_index=t.TClass->Fetch_Heap_ID();
    e.kind=t.Fetch_RTTI();
    e.data.scan={int(t.House->Is_Human_Player()),t.TargetingTimer.Value()};
    const int mode=Reduce(e,0,2);
    if (mode==1 || mode==2) {
        const int offset=Scen->RandomNumber(0,15);
        if (mode==1) t.TargetingTimer=45+offset;
    }
}
void InitialMapScans() noexcept {
    if (!Enabled(YR_B_SCAN_INITIAL)) return;
    // Preplaced units were initialized before the simulation services were
    // negotiated. On a fresh map only, use the live registry in native order.
    // A separate queue would duplicate the registry and require invalidation.
    const int count=Technos.Count();
    for (int i=0;i<count;++i)
        if (auto* t=Technos[i]; t && t->IsActive) InitialScan(*t);
}
int Target(uint32_t stage,const TechnoClass* actor,const TechnoClass* target,
    int value,int low,int high,int weapon) noexcept {
    if (!Enabled(stage) || !actor) return value;
    auto e=Native(stage,value,actor->House,actor,target);
    e.data.combat.weapon=weapon;
    e.data.combat.warhead=-1;
    if (!e.actor.registration || (target && !e.target.registration)) return value;
    if (stage==YR_B_SCAN_DELAY && actor->House && actor->TClass && Rule) {
        const bool area=actor->CurrentMission==MISSION_GUARD_AREA;
        const auto base=area ? Rule->GuardAreaTargetingDelay : Rule->NormalTargetingDelay;
        const auto jitter=int64_t(value)-base;
        e.type_index=actor->TClass->Fetch_Heap_ID();
        const auto prefix=e.data.combat;
        e.data.cycle={prefix,uint8_t(actor->House->Is_Human_Player()),uint8_t(area),
            uint8_t(actor->MegaMissionIsAttackMove()),int8_t(jitter>=0 && jitter<=2 ? jitter : -1),
            int(actor->CurrentMission),Rule->NormalTargetingDelay,Rule->GuardAreaTargetingDelay};
    }
    if (stage!=YR_B_WEAPON) return Reduce(e,low,high);
    selectingActor=actor;
    selectingTarget=target;
    const int result=Reduce(e,low,high);
    selectingActor=selectingTarget=nullptr;
    return result;
}
SequenceScope::SequenceScope(const TechnoClass* actor,int weapon) noexcept {
    preserved=actor && actor->Fetch_RTTI()==RTTI_INFANTRY &&
        !Target(YR_B_SEQUENCE,actor,nullptr,1,0,1,weapon) ? actor : nullptr;
}
namespace {
bool choosingFuses;
BombClass* Attached(const YR_TechnoRefV1* target) noexcept {
    const TechnoClass* p=nullptr;
    const int rc=TechnoRefs::ResolveRef(target,YR_TECHNO_ANY_TYPE,p);
    if ((rc!=YR_TECHNO_OK && rc!=YR_TECHNO_LIMBO) || !p || p->Strength<=0) return nullptr;
    auto* bomb=p->AttachedBomb;
    return bomb && !bomb->Harmless && bomb->Target==p ? bomb : nullptr;
}
int32_t __cdecl BombInfo(uint64_t token,const YR_TechnoRefV1* target,YR_BBombV1* out) noexcept {
    if (!(choosingFuses && InCallback()) && !SimulationBridge::Authorized(token)) return YR_SIM_DENIED;
    if (!out || out->struct_size<sizeof(*out)) return YR_SIM_BAD_ARGUMENT;
    auto* bomb=Attached(target);
    if (!bomb) return YR_SIM_EXPIRED;
    const int lease=BombLease::Observe(bomb);
    if (lease<=0) return YR_SIM_REJECTED;
    *out={sizeof(*out),lease,bomb->PlantingFrame,bomb->DetonationFrame,int(bomb->DeathBomb),
        bomb->SourceWeapon ? bomb->SourceWeapon->Fetch_ID() : -1,bomb->Target->IsInLimbo,
        Ref(bomb->Owner),HouseKey(bomb->OwnerHouse)};
    return 1;
}
int ApplyFuse(const YR_BFuseV1& r) noexcept {
    auto* bomb=Attached(&r.target);
    if (!bomb || !BombLease::Matches(bomb,r.lease)) return YR_SIM_EXPIRED;
    if (bomb->DetonationFrame<=Frame) return 0;
    bomb->DetonationFrame=Frame;
    return 1;
}
int32_t __cdecl ShortenFuse(uint64_t token,const YR_BFuseV1* r) noexcept {
    if (!SimulationBridge::Authorized(token)) return YR_SIM_DENIED;
    return r ? ApplyFuse(*r) : YR_SIM_BAD_ARGUMENT;
}
}
int Damage(uint32_t stage,const TechnoClass* actor,const TechnoClass* target,
    const HouseClass* owner,int value,int warhead,int distance,int armor,const AbstractClass* source) noexcept {
    if (!Enabled(stage)) return value;
    auto e=Native(stage,value,owner,actor,target);
    e.data.combat={Ref(source),-1,warhead,distance,armor,0,0};
    if (target && target->AttachedBomb) e.instance=BombLease::Observe(target->AttachedBomb);
    if (source) {
        e.kind=source->Fetch_RTTI();
        e.instance=source->Fetch_ID();
    }
    if (stage==YR_B_DAMAGE && target && Enabled(YR_B_FUSE)) {
        auto query=e;
        query.stage=YR_B_FUSE;
        choosingFuses=true;
        const auto answer=Decide(query);
        choosingFuses=false;
        // One bounded pass over the provider's choices, no searches and no
        // callbacks during commit. Duplicate leases are idempotent.
        for (unsigned i=0;i<answer.count;++i) ApplyFuse(answer.fuses[i]);
    }
    if (stage==YR_B_DAMAGED || stage==YR_B_HIT) { Reduce(e); return value; }
    return Reduce(e,-INT32_MAX,INT32_MAX);
}
namespace { thread_local const TechnoClass* importing=nullptr; }
ImportScope::ImportScope(const TechnoClass* t) noexcept : previous(importing) { importing=t; }
ImportScope::~ImportScope() { importing=previous; }
bool BuildingEntry(uint32_t stage,const TechnoClass* actor,bool value) noexcept {
    // Preplaced structures did not just complete a buildup. An explicit provider
    // may still override the native default; normal construction is unaffected.
    if (stage==YR_B_NATURAL && actor && importing==actor) value=false;
    if (!Enabled(stage) || !actor || !actor->House || actor->Fetch_RTTI()!=RTTI_BUILDING) return value;
    auto* b=static_cast<const BuildingClass*>(actor);
    auto e=Native(stage,value,b->House,b);
    e.position={b->PositionCoord.X,b->PositionCoord.Y,b->PositionCoord.Z};
    e.type_index=b->Class->Fetch_Heap_ID();
    e.data.plan.mode=int(Session.Type);
    e.data.plan.difficulty=int(b->House->AI_Difficulty());
    e.data.plan.preplaced=importing==actor;
    e.data.plan.repair=b->IsToRepair;
    return Reduce(e,0,1)!=0;
}
int Plan(uint32_t stage,HouseClass* owner,const YR_BPlanV1& plan,int value,int low,int high,
    const TechnoClass* actor,const TechnoClass* target) noexcept {
    if (!Enabled(stage) || !owner) return value;
    auto e=Native(stage,value,owner,actor,target);
    e.data.plan=plan;
    e.data.plan.credits=owner->Available_Money();
    e.data.plan.mode=int(Session.Type); e.data.plan.players=Session.NumPlayers;
    e.data.plan.difficulty=int(owner->AI_Difficulty());
    if (stage==YR_B_TEAM_DELAY) {
        auto& p=e.data.plan;
        p.starting_points=Scen ? Scen->NumberStartingPoints : 0;
        p.participants=p.alive=0;
        // Once per subscribed timer reset. No combined roster index exists:
        // checking up to 32 slots avoids maintaining one on defeat, observer
        // transitions, reload and diplomacy changes. Never walks units.
        const auto* lobby=YR::Spawn::Current();
        for (int i=0;i<32 && i<Houses.Count();++i) {
            const auto* h=Houses[i];
            if (!h || !h->Class || (lobby && lobby->Observer(unsigned(i))) ||
                !_stricmp(h->Class->Name(),"Neutral")) continue;
            p.participants|=1u<<i;
            if (!h->IsDefeated) p.alive|=1u<<i;
        }
        p.allies=owner->Allied_House_Mask()&p.participants;
    }
    e.data.plan.power=owner->Power; e.data.plan.drain=owner->Drain;
    return Reduce(e,low,high);
}
int Action(uint32_t stage,const HouseClass* h,int type,int number,int parameter,
    int waypoint,int x,int y,int value) noexcept {
    if (!Enabled(stage)) return value;
    auto e=Native(stage,value,h);
    e.position={x,y,0};
    e.type_index=type;
    e.data.action={YR_B_ACTION_ID,number,parameter,waypoint,NewINIFormat,1};
    return Reduce(e,0,1);
}
void Life(uint32_t stage,int kind,int id,int type,YR_BPointV1 point,
    const AbstractClass* parent,const HouseClass* owner,int attachment,const char* name) noexcept {
    if (!Enabled(stage)) return;
    auto e=Native(stage,0,owner,parent);
    e.kind=kind;
    e.instance=id;
    e.type_index=type;
    e.position=point;
    e.data.scene.resource=attachment;
    e.data.scene.type_name=name;
    Reduce(e);
}
int Scene(uint32_t stage,int kind,int id,int type,YR_BPointV1 point,
    const YR_BSceneV1& context,int value,int low,int high) noexcept {
    if (!Enabled(stage)) return value;
    auto e=Native(stage,value);
    e.kind=kind;
    e.instance=id;
    e.type_index=type;
    e.position=point;
    e.data.scene=context;
    return Reduce(e,low,high);
}
int Team(uint32_t stage,int team,int number,int parameter,bool first,const TechnoClass* member,int value,int teamType) noexcept {
    if (!Enabled(stage)) return value;
    auto e=Native(stage,value,member ? member->House : nullptr,member);
    e.instance=team;
    e.data.action={YR_B_SCRIPT_ID,number,parameter,teamType,NewINIFormat,int(first)};
    // RECRUIT kind 1 carries a team catalog ordinal, never an instance/row.
    if (stage==YR_B_RECRUIT && teamType>=0) e.kind=1;
    return Reduce(e,0,1);
}
namespace {
HouseClass* Owner(uint64_t token,YR_BHouseV1 key,int type,int group) noexcept {
    if (ReadOnlyScope::Active() || !SimulationBridge::Authorized(token) || group<0 ||
        !YR::Common::Scenario().Accepts(key.generation) ||
        unsigned(key.slot)>=unsigned(Houses.Count()) || unsigned(type)>=unsigned(BuildingTypes.Count()) ||
        !BuildingTypes[type]) return nullptr;
    auto* h=Houses[key.slot];
    return h && !h->IsDefeated && h->Fetch_ID()==key.id ? h : nullptr;
}
int StoreBuilding(HouseClass* h,int type,int group) noexcept {
    ReadOnlyScope guard;
    if (Counters::VirtualLimitReached(*h,*BuildingTypes[type])) return YR_B_AT_LIMIT;
    if (!Counters::GrantVirtual(*h,type,group)) return 0;
    if (Enabled(YR_B_DELIVERED)) {
        auto e=Native(YR_B_DELIVERED,group,h);
        e.type_index=type;
        Reduce(e);
    }
    return YR_B_GRANTED;
}
int32_t __cdecl Deliver(uint64_t token,YR_BHouseV1 key,int32_t type,int32_t group) noexcept {
    auto* h=Owner(token,key,type,group);
    return h ? StoreBuilding(h,type,group) : 0;
}
int32_t __cdecl Revoke(uint64_t token,YR_BHouseV1 key,int32_t type,int32_t group,int32_t count) noexcept {
    auto* h=Owner(token,key,type,group);
    if (!h || count<=0) return 0;
    ReadOnlyScope guard;
    return Counters::RevokeVirtual(*h,type,group,count);
}
int32_t __cdecl ResolveSeat(int32_t encoded,YR_BHouseV1* out) noexcept {
    int32_t seat;
    if (!out || !YR::Common::OnSimulationThread() || !Scen ||
        YR::Common::Scenario().phase!=YR::Common::Phase::Running || !Service()->decode_seat(encoded,&seat)) return 0;
    const int slot=Scen->FUN_0068C030(seat);
    if (unsigned(slot)>=unsigned(Houses.Count())) return 0;
    if (const auto* lobby=YR::Spawn::Current(); lobby && lobby->Observer(unsigned(slot))) return 0;
    auto* h=Houses[slot];
    if (!h || h->IsDefeated) return 0;
    *out=HouseKey(h);
    return 1;
}
TechnoClass* Live(const YR_TechnoRefV1* ref) noexcept {
    const TechnoClass* p=nullptr;
    return ref && TechnoRefs::ResolveRef(ref,YR_TECHNO_ANY_TYPE,p)==YR_TECHNO_OK ?
        const_cast<TechnoClass*>(p) : nullptr;
}
int32_t AttachCore(uint64_t token,const YR_TechnoRefV1* target,YR_BHouseV1 owner,
    const YR_TechnoRefV1* actor,const YR_TechnoRefV1* origin,int32_t delay,int32_t skip,
    const YR_EffectItemV1* items,uint32_t count,int32_t* applied,int id,uint32_t kind,uint32_t flags) noexcept {
    if (!SimulationBridge::Authorized(token)) return YR_SIM_DENIED;
    if (!items || !count || count>YR_EFFECT_MAX_ITEMS || !applied || !target ||
        unsigned(delay)>1 || unsigned(skip)>1) return YR_SIM_BAD_ARGUMENT;
    const bool unowned=owner.slot==-1 && owner.id==-1;
    if (!YR::Common::Scenario().Accepts(owner.generation) || (!unowned &&
        (unsigned(owner.slot)>=unsigned(Houses.Count()) || !Houses[owner.slot] ||
         Houses[owner.slot]->Fetch_ID()!=owner.id))) return YR_SIM_EXPIRED;
    auto* receiver=Live(target);
    auto* invoker=Live(actor);
    auto* source=Live(origin);
    if (!receiver || (actor && !invoker) || (origin && !source)) return YR_SIM_EXPIRED;
    // Reject malformed batches before staging any changes. Only the caller's
    // bounded rows, not all configured definitions, need validation.
    for (uint32_t i=0;i<count;++i) {
        const auto& row=items[i];
        if (!row.id || !*row.id || strnlen(row.id,64)>=64 || row.initial<0 || row.delay< -1 ||
            row.recreate< -1 || unsigned(row.self_owned)>1) return YR_SIM_BAD_ARGUMENT;
    }
    ReadOnlyScope guard;
    auto e=Native(YR_B_EFFECT,0,unowned ? nullptr : Houses[owner.slot],invoker,receiver);
    e.owner=owner;
    e.data.combat={Ref(source),-1,-1,0,-1,delay,items[0].self_owned,items,count};
    e.kind=source ? uint32_t(YR_B_ORIGIN_TECHNO) : kind;
    e.instance=source ? source->Fetch_ID() : id;
    const int n=CommandAttachWithOptions(*receiver,invoker,items,count,delay!=0,skip!=0,
        e.instance,unowned ? 0 : owner.id,e.kind,flags,owner.slot);
    if (n<0) return YR_SIM_REJECTED;
    *applied=n;
    if (n && Enabled(YR_B_EFFECT)) {
        e.original=e.current=n;
        Reduce(e,n,n);
    }
    return YR_SIM_SAMPLED;
}
int32_t __cdecl Attach(uint64_t token,const YR_TechnoRefV1* target,YR_BHouseV1 owner,
    const YR_TechnoRefV1* actor,const YR_TechnoRefV1* origin,int32_t delay,int32_t skip,
    const YR_EffectItemV1* items,uint32_t count,int32_t* applied) noexcept {
    return AttachCore(token,target,owner,actor,origin,delay,skip,items,count,applied,0,0,0);
}
int32_t __cdecl DetonateAttached(uint64_t token,const YR_TechnoRefV1* target,int32_t expected) noexcept {
    if (!SimulationBridge::Authorized(token)) return YR_SIM_DENIED;
    auto* p=Live(target);
    if (!p) return YR_SIM_EXPIRED;
    auto* bomb=p->AttachedBomb;
    if (!bomb || !BombLease::Matches(bomb,expected) || bomb->Target!=p || bomb->Harmless)
        return YR_SIM_REJECTED;
    ReadOnlyScope guard;
    BombLease::Release(bomb);
    bomb->Detonate(); // Native detaches before nested damage. No later borrows.
    return YR_SIM_SAMPLED;
}
}
static bool ArtFile(const char* p,const char* ext) noexcept {
    if (!p) return false;
    const auto length=strnlen(p,32);
    if (length<5 || length==32 || _stricmp(p+length-4,ext)) return false;
    for (size_t i=0;i<length-4;++i) {
        const unsigned c=static_cast<unsigned char>(p[i]);
        if (!(c>='0' && c<='9') && !((c|32)>='a' && (c|32)<='z') && c!='_' && c!='-' && c!='~')
            return false;
    }
    return true;
}
ConvertClass* SpritePalette(const YR_BReplyV1& reply,ConvertClass* fallback) noexcept {
    if (!reply.count) return fallback;
    if (reply.count!=YR_B_PALETTE_FILE) {
        const auto i=reply.count-1;
        if (i<unsigned(ColorSchemes.Count()) && ColorSchemes[i] && ColorSchemes[i]->Converter)
            return ColorSchemes[i]->Converter;
        return fallback;
    }
    const char* p=reply.palette_file;
    if (!ArtFile(p,".pal")) return fallback;
    try {
        static std::set<std::string,std::less<>> names;
        static uint64_t epoch{},revision{};
        const auto now=YR::Common::Scenario().generation;
        const auto current=AresUI::AssetRevision();
        if (now!=epoch || current!=revision) {
            names.clear(); epoch=now; revision=current;
        }
        if (!names.contains(p)) {
            if (names.size()>=256) return fallback;
            names.emplace(p);
        }
        return reply.owner.slot>0 ? AresUI::RemappedPalette(p,reply.owner.slot-1,fallback) :
            AresUI::Palette(p,fallback);
    } catch (...) { return fallback; }
}
namespace {
int KindOf(const TechnoTypeClass*) noexcept;
thread_local YR_TechnoRefV1 badgeRef{};
thread_local int badgeSize=-1;
int32_t __cdecl BadgeOccupancy() noexcept {
    if (!badgeRef.registration) return -1;
    if (badgeSize>=0) return badgeSize;
    const TechnoClass* owner=nullptr;
    if (TechnoRefs::ResolveRef(&badgeRef,YR_TECHNO_ANY_TYPE,owner)!=YR_TECHNO_OK) return -1;
    return badgeSize=owner->Cargo.GetTotalSize();
}
}
// Bounded negative cache. Never hold a borrowed image across a theater reload.
// A basename is validated before lookup, at most 31 bytes per explicit request.
static const ShapeSet* LocalShape(const char* name,uint64_t epoch) noexcept {
    if (!ArtFile(name,".shp")) return nullptr;
    try {
        static std::map<std::string,bool,std::less<>> assets;
        static uint64_t generation{};
        if (generation!=epoch) { assets.clear(); generation=epoch; }
        auto it=assets.find(name);
        if (it==assets.end()) {
            if (assets.size()>=512) return nullptr;
            it=assets.emplace(name,true).first;
        }
        if (!it->second) return nullptr;
        const auto* shape=static_cast<const ShapeSet*>(FileSystem::LoadFile(name,true));
        if (!shape) it->second=false;
        return shape;
    } catch (...) { return nullptr; }
}
const ShapeSet* PodImage(const TechnoClass& t,int frame) noexcept {
    if (!Enabled(YR_B_AIR_DRAW) || frame<0 || !t.IsActive || t.IsInLimbo || !t.Techno_Type_Class()) return nullptr;
    auto e=Native(YR_B_AIR_DRAW,0,t.House,&t);
    e.kind=8;
    e.instance=t.Fetch_ID();
    e.type_index=t.Techno_Type_Class()->Fetch_Heap_ID();
    e.data.scene.type_name=t.Techno_Type_Class()->Name();
    e.data.scene.frame=frame;
    const auto r=Decide(e);
    const auto* image=LocalShape(r.shape_file,YR::Common::Scenario().generation);
    return image && frame<image->Get_Count() ? image : nullptr;
}
int TurretFrame(const TechnoClass& t,int type,int hull,int clock,int frames,int fallback) noexcept {
    if (frames<=0) return 0;
    if (unsigned(fallback)>=unsigned(frames)) fallback=int(unsigned(fallback)%unsigned(frames));
    if (!Enabled(YR_B_TURRET_FRAME) || !PlayerPtr || !t.House || !t.IsClearlyVisibleTo(PlayerPtr)) return fallback;
    auto e=Native(YR_B_TURRET_FRAME,fallback,t.House,&t);
    e.type_index=type;
    e.data.scene.frame=hull;
    e.data.scene.layer=clock;
    e.data.scene.resource=frames;
    return Reduce(e,0,frames-1);
}
const ShapeSet* TurretImage(const TechnoClass& t,const TechnoTypeClass& art,int facing) noexcept {
    if (!Enabled(YR_B_TURRET_IMAGE) || unsigned(facing)>=32 || !PlayerPtr || !t.House || !t.IsClearlyVisibleTo(PlayerPtr)) return nullptr;
    auto e=Native(YR_B_TURRET_IMAGE,0,t.House,&t);
    e.type_index=art.Fetch_Heap_ID();
    e.data.scene.type_name=art.Graphic_Name();
    e.data.scene.facing=facing;
    const auto r=Decide(e);
    if (!r.shape_file) return nullptr;
    auto* turret=LocalShape(r.shape_file,e.owner.generation);
    return turret && turret->Get_Count()==64 ? turret : nullptr;
}
static int ViewRelation(const TechnoClass& t) noexcept {
    return t.House==PlayerPtr ? 0 : t.House && PlayerPtr && t.House->Is_Ally(PlayerPtr) ? 1 : 2;
}
bool Ring(const TechnoClass& t,bool original) noexcept {
    if (!Enabled(YR_B_RING) || !t.House || !t.TClass || !PlayerPtr) return original;
    if (t.IsInLimbo || !t.IsActive || !t.IsClearlyVisibleTo(PlayerPtr)) return false;
    auto e=Native(YR_B_RING,original,t.House,&t);
    e.kind=t.House->Class && !_stricmp(t.House->Class->Name(),"Neutral") ? 3 : ViewRelation(t);
    e.type_index=t.TClass->Fetch_Heap_ID();
    e.data.scene.observer=Session.MultiplayerObserver;
    return Reduce(e,0,1)!=0;
}
int DefaultVisual(const TechnoClass& t) noexcept {
    if (!PlayerPtr || !t.House || !t.TClass || !t.IsActive || t.IsInLimbo || !t.IsClearlyVisibleTo(PlayerPtr))
        return VISUAL_NORMAL;
    auto e=Native(YR_B_DEFAULT_VISUAL,VISUAL_NORMAL,t.House,&t);
    e.kind=ViewRelation(t);
    e.type_index=t.TClass->Fetch_Heap_ID();
    e.data.scene.observer=Session.MultiplayerObserver;
    return Reduce(e,VISUAL_NORMAL,VISUAL_HIDDEN);
}
bool BadgePosition(const TechnoClass& t,const BadgeView& view,int& x,int& y,int originX,int originY) noexcept {
    if (!t.TClass || !Enabled(YR_B_BADGE_POSITION)) return true;
    auto e=Native(YR_B_BADGE_POSITION,1,view.owner,&t);
    e.kind=view.owner==PlayerPtr ? 0 : view.owner && PlayerPtr && view.owner->Is_Ally(PlayerPtr) ? 1 : 2;
    e.type_index=view.type.Fetch_Heap_ID();
    e.data.scene.frame=t.Veterancy.Is_Elite()?2:t.Veterancy.Is_Veteran()?1:0;
    e.data.scene.layer=view.masked ? 0 : t.CurrentWeaponNumber;
    e.data.scene.resource=view.type.PixelSelectionBracketDelta;
    e.data.scene.observer=Session.MultiplayerObserver;
    e.data.scene.flags=int(t.IsSelected) | (int(t.IsMouseHovering)<<1);
    const auto r=Decide(e);
    if (!r.value) return false;
    if (r.count && t.Fetch_RTTI()==RTTI_BUILDING) {
        const auto& b=*static_cast<const BuildingTypeClass*>(t.Techno_Type_Class());
        const auto dim=b.Lepton_Dimensions();
        const auto corner=Tactical::Rectangular_To_Isometric(Point2D(-dim.X/2,dim.Y/2));
        const int w=(dim.X/256)*15/2,h=(dim.Y/256)*15/2;
        const int height=Tactical::Z_Lepton_To_Pixel(dim.Z);
        const int left=originX+corner.X/256+3,top=originY+corner.Y/256-height+4-2*h;
        const bool west=r.count==2 || r.count==3,east=r.count==5 || r.count==6;
        x=left+(west ? 0 : 4*h)+(east ? 4*w : 0);
        y=top+(west || r.count==4 ? 2*h : 0)+(east || r.count==4 ? 2*w : 0)+
            (r.count>=3 && r.count<=5 ? height : 0);
    }
    x+=r.dx;
    y+=r.dy;
    return true;
}
bool Badge(const TechnoClass& t,const BadgeView& view,const ShapeSet*& shape,int& frame,ConvertClass*& palette) noexcept {
    if (badgeRef.registration || !Enabled(YR_B_BADGE) || !t.TClass || t.IsInLimbo || !t.IsActive) return false;
    auto e=Native(YR_B_BADGE,frame,view.owner,&t);
    if (!e.actor.registration) return false;
    // DrawVeterancyPips has already selected the visible type and owner
    // and checked the viewer's permission. Do not re-query simulation
    // state (unavailable in network games and native replays) to draw it.
    const int kind=view.masked ? KindOf(&view.type) : e.actor.kind;
    if (unsigned(kind)>YR_TECHNO_BUILDING) return false;
    if (!view.owner) e.owner.generation=e.actor.generation;
    e.type_index=view.type.Fetch_Heap_ID();
    e.instance=t.Fetch_ID();
    e.kind=sizeof(YR_BBadgeInputV1);
    e.data.badge={t.Veterancy.Is_Elite()?2:t.Veterancy.Is_Veteran()?1:0,
        view.masked ? -1 : t.CurrentWeaponNumber,view.masked ? -1 : t.Cargo.How_Many(),
        view.masked ? nullptr : BadgeOccupancy,
        YR_B_BADGE_VIEW_FILTERED | (view.masked ? unsigned(YR_B_BADGE_MASKED) : 0u),kind};
    badgeRef=e.actor;
    badgeSize=-1;
    const auto result=Decide(e);
    badgeRef={};
    badgeSize=-1;
    if (!result.badge) return false;
    if (result.count==YR_B_BADGE_HIDE) { frame=-1;return true; }
    const auto files=*result.badge;
    const ShapeSet* art=result.count==YR_B_BADGE_USE_PIPS ?
        static_cast<const ShapeSet*>(view.type.PipShapes) : shape;
    if (files.image[0]) art=LocalShape(files.image,e.owner.generation);
    if (!art || unsigned(result.value)>=unsigned(art->Get_Count()) || art->Get_Count()<=0) return false;
    if (files.palette[0]) {
        YR_BReplyV1 tint{sizeof(tint)};
        tint.count=YR_B_PALETTE_FILE;
        tint.palette_file=files.palette;
        palette=SpritePalette(tint,palette);
    }
    shape=art;
    frame=result.value;
    return true;
}
static void Viewer(YR_BPictureV1& p,const HouseClass* owner,const AbstractClass* parent) noexcept {
    p.observer=Session.MultiplayerObserver!=0;
    p.player_slot=PlayerPtr ? int(PlayerPtr->HeapID) : -1;
    if (parent && parent->Is_Techno()) {
        const auto* t=static_cast<const TechnoClass*>(parent);
        p.health=t->Strength;
        p.maximum=t->TClass ? t->TClass->MaxStrength : 0;
        if (t->House) owner=t->House;
    }
    p.owner_slot=owner ? int(owner->HeapID) : -1;
    p.allied=PlayerPtr && unsigned(p.owner_slot)<32 && (PlayerPtr->Allied_House_Mask()&(1u<<p.owner_slot));
}
YR_BReplyV1 Sprite(int kind,int id,int type,int frame,int x,int y,int brightness,
    const HouseClass* owner,const AbstractClass* parent,int flags) noexcept {
    auto e=Native(YR_B_SPRITE,frame,owner,parent);
    e.kind=kind;
    e.instance=id;
    e.type_index=type;
    e.position={x,y,flags};
    e.data.picture={frame,brightness,0,0,1000,1};
    Viewer(e.data.picture,owner,parent);
    if (kind==0 || kind==YR_B_GROUND) {
        // Palette indices are zero based. Preserve the actual cell owner
        // separately from the local player's fallback remap.
        const auto* house=owner ? owner : PlayerPtr;
        e.data.picture.palette=house ? int(house->Scheme) : -1;
        if (kind==YR_B_GROUND && parent && parent->Fetch_RTTI()==RTTI_TERRAIN) {
            const auto& tree=*static_cast<const TerrainClass*>(parent);
            e.data.picture.health=tree.Strength;
            e.data.picture.maximum=tree.Class ? tree.Class->MaxStrength : 0;
            const auto* image=static_cast<const ShapeSet*>(tree.Get_Image_Data());
            if (image) { e.position.z|=2; e.data.picture.image=image->Get_Count(); }
        }
    }
    return Decide(e);
}
static thread_local Promotion* promoting;
#include "yrpp_b_decisions.inc"
ConvertClass* AnimPalette(const YR_BReplyV1& r) noexcept {
    if (!r.owner.generation) return nullptr;
    const auto* h=House(r.owner);
    if (!h || h->Scheme<1 || h->Scheme>ColorSchemes.Count()) return nullptr;
    const int index=h->Scheme-1+(r.vz==1.);
    if (index>=ColorSchemes.Count() || !ColorSchemes[index]) return nullptr;
    return ColorSchemes[index]->Converter;
}
namespace {
bool MagazineBlocked(const TechnoClass& unit) noexcept {
    return unit.TemporalTargetingMe || unit.IsBeingWarpedOut() || unit.Deactivated || unit.IsUnderEMP();
}
int32_t __cdecl Magazine(uint64_t token,const YR_TechnoRefV1* ref,YR_BMagazineV1* out) noexcept {
    if (!SimulationBridge::Authorized(token)) return YR_SIM_DENIED;
    if (!ref || !out || out->struct_size<sizeof(*out)) return YR_SIM_BAD_ARGUMENT;
    auto* t=Live(ref);
    if (!t || !t->TClass || !t->House || !t->IsActive || t->IsInLimbo ||
        t->Strength<=0 || t->DestructionSettled) return YR_SIM_EXPIRED;
    if (t->TClass->MaxAmmo<=0 || t->Ammo<0) return YR_SIM_REJECTED;
    *out={sizeof(*out),*ref,Ref(t->TarCom),HouseKey(t->House),
        {t->Position.X,t->Position.Y,t->Position.Z},Frame,t->TClass->Fetch_Heap_ID(),
        t->Ammo,t->TClass->MaxAmmo,t->Arm.Value(),t->ReloadTimer.Value(),
        int(t->Berzerk),int(MagazineBlocked(*t))};
    return YR_SIM_SAMPLED;
}
int32_t __cdecl SetAmmo(uint64_t token,const YR_BMagazineV1* expected,int32_t rounds,uint32_t flags) noexcept {
    if (!SimulationBridge::Authorized(token)) return YR_SIM_DENIED;
    if (!expected || expected->struct_size<sizeof(*expected) || rounds<0 ||
        (flags&~uint32_t(YR_B_START_RELOAD|YR_B_RESET_REARM)) ||
        ((flags&YR_B_START_RELOAD) && (rounds || expected->actor.kind==YR_TECHNO_AIRCRAFT)))
        return YR_SIM_BAD_ARGUMENT;
    auto* t=Live(&expected->actor);
    if (!t || !t->TClass || !t->House || !t->IsActive || t->Strength<=0 || t->IsInLimbo ||
        t->DestructionSettled || Frame!=expected->tick || House(expected->owner)!=t->House ||
        expected->type_index!=t->TClass->Fetch_Heap_ID() || expected->capacity!=t->TClass->MaxAmmo ||
        expected->rounds!=t->Ammo || expected->rearm!=t->Arm.Value() || expected->reload!=t->ReloadTimer.Value())
        return YR_SIM_EXPIRED;
    if (rounds>t->TClass->MaxAmmo) return YR_SIM_BAD_ARGUMENT;
    if (t->TClass->MaxAmmo<=0 || t->Ammo<0 || t->Ammo==rounds || t->Berzerk ||
        MagazineBlocked(*t) || expected->berserk || expected->disabled) return YR_SIM_REJECTED;
    ReadOnlyScope guard;
    if (flags&YR_B_RESET_REARM) t->Arm=0;
    t->Ammo=rounds;
    if (flags&YR_B_START_RELOAD) t->StartReloading();
    t->Mark(MARK_CHANGE);
    return YR_SIM_SAMPLED;
}
}
#include "yrpp_b_payload.inc"
// Called after tag, reverse-engineering, audio and animation. A self-shot
// can retire the incoming unit, so the caller must not then delete it again.
bool FinishGrind(const YR_BEventV1& e) noexcept {
    if (ReadOnlyScope::Active() || !e.actor.registration || !e.target.registration ||
        e.stage!=YR_B_GRIND_RESULT || e.data.grind_result.credits<0) return true;
    const TechnoClass *site=nullptr,*incoming=nullptr;
    const auto alive=[&] {
        return TechnoRefs::ResolveRef(&e.target,YR_TECHNO_ANY_TYPE,incoming)==YR_TECHNO_OK &&
            incoming->IsActive && !incoming->DestructionSettled && incoming->Strength>0;
    };
    if (!alive()) return false;
    if (TechnoRefs::ResolveRef(&e.actor,e.type_index,site)!=YR_TECHNO_OK ||
        e.actor.kind!=YR_TECHNO_BUILDING || site->House!=House(e.owner) || !site->House ||
        site->Strength<=0 || site->DestructionSettled || !site->IsActive ||
        !static_cast<const BuildingClass*>(site)->Class->Grinding) return true;
    auto result=e;
    result.kind=YR_B_GRIND_ROF;
    result.data.grind_result.weapon_rof=[](int32_t i) -> int32_t {
        if (unsigned(i)>=unsigned(Weapons.Count())) return -1;
        auto* w=Weapons[i];
        if (!w || !w->Bullet || !w->WarheadPtr || w->Attack==INT_MIN ||
            w->Bullet->Cluster!=1 || w->Bullet->IsAirburst || w->Bullet->Splits ||
            w->Bullet->ShrapnelWeapon) return -1;
        return w->ROF;
    };
    const int index=Reduce(result,0,Weapons.Count()-1);
    if (unsigned(index)>=unsigned(Weapons.Count())) return true;
    auto* w=Weapons[index];
    if (!w || !w->Bullet || !w->WarheadPtr || w->Attack==INT_MIN) return true;
    YR_BPayloadV1 row{};
    const auto at=site->As_Coord();
    row.position={at.X,at.Y,at.Z};
    row.damage=w->Attack;
    if (!WorldPoint(row.position)) return true;
    auto* actor=const_cast<TechnoClass*>(site);
    DetonateResolved(&row,actor,actor,w->Bullet,w->WarheadPtr,w);
    return alive();
}
#include "yrpp_b_control.inc"
#include "yrpp_b2_harvest.inc"
#include "yrpp_b_landing.inc"
#include "yrpp_b_campaign.inc"
#include "yrpp_b_production.inc"
#include "yrpp_b_scale.inc"
#include "yrpp_b_tactics.inc"
#include "stance_runtime.inc"
#include "bounce_runtime.inc"
namespace {
int32_t __cdecl CritChance(const YR_TechnoRefV1* ref,int32_t warhead,double chance,double* out) noexcept {
    if (!out || !std::isfinite(chance) || !InCallback() || !YR::Common::OnSimulationThread()) return 0;
    auto* firer=Live(ref);
    const auto* wh=unsigned(warhead)<unsigned(Warheads.Count()) ? Warheads[warhead] : nullptr;
    if (!firer || !wh) return 0;
    *out=PhobosCritChance(*firer,wh->Name(),chance);
    return 1;
}
}
const YR_BOperationsV1* Operations() noexcept {
    static constexpr YR_BCritOperationsV1 ops{{{sizeof(ops),Deliver,Revoke,ResolveSeat,Attach,DetonateAttached,Actor,SuperAction,Payload,Projectile,BindKey,View,Sight,Attachment,AttachFrom,Layer,Waypoint,Audio,Production,Surface,AttachmentState,BombInfo,ShortenFuse,Candidate,ViewState,FactoryInfo,Asset,SetFirerOwner,Line,DetachFrom,Tactics,Direct,TargetFacts,Parent,Grid,Endpoint,Caption,Approach,StampOwner,Magazine,SetAmmo,DetonateNow,Prerequisite,HarvestCell,OverrideTarget,Members,InterceptOrder,ShieldView,StepView,FieldHit,AirSample,RefreshLight,ProjectileLink,SetLayer},LayerOrder::Read},CritChance,RegisterCriticalRule,CriticalContext};
    return &ops.base.base;
}
}
