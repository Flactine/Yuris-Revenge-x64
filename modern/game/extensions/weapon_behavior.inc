// SPDX-License-Identifier: GPL-3.0-or-later
// Included after the native combat types in techno.cpp.
#include "game/common_object.h"
#include "weapon_visual.h"
#include "aurora_arc.h"
#include "yrpp_b3_policy.inc"
#include "yrpp_b_native.h"
#include <tuple>

namespace GameExtensions::Aiming {
using Bucket=std::tuple<int,uint32_t,int>;
struct Target {
    Bucket bucket{};
    bool manual{};
    int intent{};
    uint32_t when{};
};
static std::map<Bucket,int> occupancy;
static std::unordered_map<int,Target> assigned;
static void Drop(const Bucket& key)
{
    auto old=occupancy.find(key);
    if (old!=occupancy.end() && --old->second<=0) occupancy.erase(old);
}
static void Forget(const TechnoClass& actor)
{
    if (actor.Observations) actor.Observations->manualTarget=0;
    if (assigned.empty()) return;
    auto old=assigned.find(actor.Fetch_ID());
    if (old!=assigned.end()) {
        Drop(old->second.bucket);
        assigned.erase(old);
    }
}
static bool Participant(const TechnoClass& actor)
{
    return Obs::distributed && actor.Is_Foot() && actor.IsActive && !actor.IsInLimbo &&
        actor.House && actor.TClass && RulesActive();
}
static uint32_t Group(const TechnoClass& actor,AbstractClass* target)
{
    if (!target || !target->Is_Techno()) return 0;
    auto* data=actor.Get_Class_Weapon_Data(actor.What_Weapon_Should_I_Use(target));
    const auto* info=data ? Obs::Behavior(data->Weapon) : nullptr;
    return info ? info->coordination_group : 0;
}
static void Record(TechnoClass& actor) noexcept
{
    if (!Obs::distributed) return;
    const auto group=Participant(actor) ? Group(actor,actor.TarCom) : 0;
    if (!group) return Forget(actor);
    const int id=actor.TarCom->Fetch_ID();
    const Bucket key{actor.House->Fetch_ID(),group,id};
    try {
        auto& state=assigned[actor.Fetch_ID()];
        const bool manual=(actor.Observations && actor.Observations->manualTarget==id) ||
            (state.manual && std::get<2>(state.bucket)==id) ||
            (state.intent==id && uint32_t(Frame)-state.when<=2u);
        if (manual) Obs::Ensure(actor).manualTarget=id;
        else if (actor.Observations) actor.Observations->manualTarget=0;
        if (key!=state.bucket) {
            ++occupancy[key];
            Drop(state.bucket);
        }
        state={key,manual,0,0};
    } catch (...) { Forget(actor); }
}
static void Intent(TechnoClass& actor,AbstractClass* target) noexcept
{
    if (actor.Observations) actor.Observations->manualTarget=0;
    if (!Participant(actor)) return;
    try {
        if (!Group(actor,target)) {
            if (auto it=assigned.find(actor.Fetch_ID());it!=assigned.end()) {
                it->second.manual=false;
                it->second.intent=0;
            }
            return;
        }
        auto& state=assigned[actor.Fetch_ID()];
        state.manual=false;
        state.intent=target->Fetch_ID();
        state.when=uint32_t(Frame);
        if (actor.TarCom==target) Record(actor);
    } catch (...) {}
}
static int Count(const Bucket& key)
{
    auto found=occupancy.find(key);
    return found==occupancy.end() ? 0 : found->second;
}
static int Score(const TechnoClass& actor,const TechnoClass& target,const WeaponTypeClass* weapon,int value)
{
    if (Battle::Enabled(YR_B_THREAT))
        value=Battle::Target(YR_B_THREAT,&actor,&target,value,1,INT32_MAX,weapon ? weapon->Fetch_ID() : -1);
    if (!Obs::distributed || value<=0) return value;
    const auto* info=Obs::Behavior(weapon);
    if (!info || !info->coordination_group || !Participant(actor)) return value;
    const Bucket key{actor.House->Fetch_ID(),info->coordination_group,target.Fetch_ID()};
    int others=Count(key);
    auto current=assigned.find(actor.Fetch_ID());
    if (current!=assigned.end()) {
        if (current->second.manual && actor.TarCom &&
            std::get<2>(current->second.bucket)==actor.TarCom->Fetch_ID()) return value;
        if (others>0 && current->second.bucket==key) --others;
    }
    const int ranked=((0x7fff-(std::min)(others,0x7ffe))<<16) | (std::min)(value,65535);
    return B3::Aim(YR_AIM_SCORE,actor.TClass->Name(),actor.Fetch_ID(),Frame,
        info->coordination_group,ranked,0,INT_MAX,others,value);
}
static void Rebalance(TechnoClass& actor,ThreatType threat,const Coord& origin)
{
    if (!actor.TarCom || !Participant(actor)) return;
    Record(actor);
    const bool due=(uint32_t(Frame)+uint32_t(actor.Fetch_ID()))%15u==0;
    const auto* api=Policies::Tail<YR_WeaponPlansV1>(YR_WEAPON_POLICY_SERVICE);
    if (!due && (!api || api->semantics!=1 || !api->choose)) return;
    auto state=assigned.find(actor.Fetch_ID());
    if (state==assigned.end() || state->second.manual) return;
    const Bucket key=state->second.bucket;
    if (!B3::Aim(YR_AIM_SCHEDULE,actor.TClass->Name(),actor.Fetch_ID(),Frame,std::get<1>(key),due,0,1)) return;
    const int others=Count(key)-1;
    if (others<=0) return;
    // Reuse the native bounded candidate search, only for a shared target
    // on this participant's scheduled update. No world or weapon scan.
    auto* next=actor.Greatest_Threat(threat,origin,false);
    if (!next || next==actor.TarCom || Group(actor,next)!=std::get<1>(key)) return;
    const int load=Count({std::get<0>(key),std::get<1>(key),next->Fetch_ID()});
    if (B3::Aim(YR_AIM_SWITCH,actor.TClass->Name(),actor.Fetch_ID(),Frame,std::get<1>(key),
        load<others,0,1,others,load)) actor.Assign_Target(next);
}
}

namespace GameExtensions::Beams {
using Key=std::tuple<int,int,int>;
struct Tracking {
    YR::Common::TechnoRef shooter;
    int target,weapon,slot,burst;
    int follow,initialType;
    bool sustained,aimAtObject;
    uint64_t targetRegistration{};
    int dx{},dy{},dz{};
    Coord impactOffset{0,0,0};
    int projectile{};
    Key key() const { return {shooter.id,slot,burst}; }
};
static std::map<Key,LaserDrawClass*> beams;
static std::unordered_map<LaserDrawClass*,Tracking> tracking;
// One beam per live virtual shot. The reverse key lets native laser cleanup
// run before bullet cleanup on a map switch without retaining freed storage.
static std::unordered_map<int,LaserDrawClass*> projectileBeams;
static std::unordered_map<const LaserDrawClass*,Aurora::State> arcs;
static uint32_t arcSerial{};

void Retire(LaserDrawClass* beam) noexcept
{
    if (!arcs.empty()) arcs.erase(beam);
    if (tracking.empty()) return;
    auto it=tracking.find(beam);
    if (it==tracking.end()) return;
    if (it->second.projectile) projectileBeams.erase(it->second.projectile);
    if (!it->second.sustained) { tracking.erase(it); return; }
    auto b=beams.find(it->second.key());
    if (b!=beams.end() && b->second==beam) beams.erase(b);
    tracking.erase(it);
}
void StopProjectile(int id) noexcept
{
    if (projectileBeams.empty()) return;
    auto it=projectileBeams.find(id);
    if (it==projectileBeams.end()) return;
    auto* beam=it->second;
    beam->Duration=0;
    Retire(beam);
}
// Finite child beams and moving virtual beams share the same palette and
// thickness rules, but only the latter live as long as their projectile.
static std::unique_ptr<LaserDrawClass> ShotLaser(const BulletClass& shot,const Coord& start,
    const Coord& end,int duration,bool fade,unsigned style)
{
    const auto* w=shot.WeaponType;
    const auto* owner=shot.Firing_Owner();
    const bool single=w->IsHouseColor || (style&Obs::SingleColor);
    const RGBClass black(0,0,0);
    auto beam=std::make_unique<LaserDrawClass>(start,end,Phase3Rules::LaserDepth(w,0),
        true,w->IsHouseColor && owner ? owner->LaserColor:w->LaserInnerColor,single ? black:w->LaserOuterColor,
        single ? black:w->LaserOuterSpread,duration,false,fade,1.f,0.f);
    beam->Thickness=single && w->Effects.LaserThickness>=0 ? w->Effects.LaserThickness:3;
    beam->IsHouseColor=single;
    beam->IsSupported=single && beam->Thickness>3;
    return beam;
}
static unsigned ShotStyle(const WeaponTypeClass* w) noexcept
{
    const auto it=Obs::laserOptions.find(w);
    return it==Obs::laserOptions.end() ? 0:it->second;
}
void SplitLaser(const BulletClass& shot,const Coord& end,bool fragment)
{
    const auto* w=shot.WeaponType;
    const auto style=ShotStyle(w);
    auto beam=ShotLaser(shot,shot.SourceCoords,end,w->LaserDuration,true,style);
    if (fragment && w->Effects.LaserThickness>=0) beam->Thickness=w->Effects.LaserThickness;
    // Fragments, split and disperse launches have no live weapon slot. 'Firer' is
    // stationary and 'All' follows only the target, even if the firer dies.
    auto* target=shot.TarCom;
    if ((style&Obs::MoveTarget) && target && (target->AbstractFlags&2)) {
        Tracking t{};
        t.target=target->Fetch_ID();
        const auto* entry=TargetTracker.Find_Index(t.target);
        if (entry && entry->Data==target && entry->Registration) {
            t.follow=Obs::MoveTarget;
            t.targetRegistration=entry->Registration;
            try { tracking.emplace(beam.get(),t); } catch (...) {} // keep the finite static beam
        }
    }
    beam.release();
}
void MoveProjectile(const BulletClass& shot,const Coord& start) noexcept
{
    const int id=shot.Fetch_ID();
    if (id<=0) return;
    if (auto it=projectileBeams.find(id);it!=projectileBeams.end()) {
        it->second->Start=start;
        it->second->End=shot.PositionCoord;
        return;
    }
    const auto* w=shot.WeaponType;
    if (!w || !w->IsLaser || shot.Flow.beamUntil<=Frame) return;
    try {
        auto beam=ShotLaser(shot,start,shot.PositionCoord,INT_MAX,false,ShotStyle(w));
        Tracking t{};
        t.projectile=id;
        tracking.emplace(beam.get(),t);
        projectileBeams.emplace(id,beam.get());
        beam.release();
    } catch (...) {} // A missing visual must not change the simulation.
}
static Coord Muzzle(TechnoClass& actor,const Tracking& t)
{
    const auto previous=actor.BurstIndex;
    actor.BurstIndex=t.burst;
    const Coord pos=actor.Fire_Coord(t.slot,Coord(0,0,0));
    actor.BurstIndex=previous;
    return pos;
}
void Update(LaserDrawClass* beam) noexcept
{
    if (tracking.empty()) return;
    auto it=tracking.find(beam);
    if (it==tracking.end()) return;
    auto& t=it->second;
    if (t.projectile) { beam->Set_Stage(0); return; }
    auto* actor=t.shooter.registration ? const_cast<TechnoClass*>(YR::Common::Resolve(t.shooter).object) : nullptr;
    // A finite Phobos beam keeps its native stage, expiration and fade.
    // Resolve the original endpoints independently, even after retargeting.
    if (!t.sustained) {
        if (!RulesActive()) { tracking.erase(it); return; }
        if (t.follow&Obs::MoveMuzzle) {
            if (!actor || !actor->IsActive || actor->IsInLimbo || !actor->TClass ||
                ((t.follow&Obs::StopOnConvert) && actor->TClass->Fetch_ID()!=t.initialType) ||
                !actor->Get_Class_Weapon_Data(t.slot)) t.follow&=~Obs::MoveMuzzle;
            else {
                const auto pos=Muzzle(*actor,t);
                beam->Start=Coord(pos.X+t.dx,pos.Y+t.dy,pos.Z+t.dz);
            }
        }
        if (t.follow&Obs::MoveTarget) {
            const auto* entry=TargetTracker.Find_Index(t.target);
            auto* obj=entry && entry->Registration==t.targetRegistration ? entry->Data : nullptr;
            auto* live=obj && (obj->AbstractFlags&2) ? static_cast<ObjectClass*>(obj) : nullptr;
            if (live && live->IsActive && !live->IsInLimbo)
                beam->End=live->Target_Coord()+t.impactOffset;
            else t.follow&=~Obs::MoveTarget;
        }
        if (!(t.follow&3)) tracking.erase(it);
        return;
    }
    auto* target=actor ? actor->TarCom : nullptr;
    if (!actor || !target || target->Fetch_ID()!=t.target || actor->IsInLimbo ||
        !actor->IsActive || !RulesActive()) {
        beam->Duration=0;
        return;
    }
    if ((t.follow&4) && (!actor->TClass || actor->TClass->Fetch_ID()!=t.initialType)) {
        beam->Duration=0;
        return;
    }
    const auto* slot=actor->Get_Class_Weapon_Data(t.slot);
    if (!slot || !slot->Weapon || slot->Weapon->Fetch_ID()!=t.weapon) { beam->Duration=0; return; }
    if (!actor->IsCloseEnoughToAttack(target) && (!actor->TClass ||
        !B3::FollowBeyondRange(actor->TClass->Name(),actor->Fetch_ID(),Frame,t.weapon,t.slot,t.target))) {
        beam->Duration=0;
        return;
    }
    if (t.follow&1) {
        const auto pos=Muzzle(*actor,t);
        beam->Start=Coord(pos.X+t.dx,pos.Y+t.dy,pos.Z+t.dz);
    }
    if (t.follow&2) beam->End=(t.aimAtObject && (target->AbstractFlags&2)
        ? static_cast<ObjectClass*>(target)->Target_Coord() : target->Center_Coord())+t.impactOffset;
    beam->Set_Stage(0);
}
static void Track(TechnoClass& actor,AbstractClass* target,WeaponTypeClass* weapon,int slot,LaserDrawClass* beam,const WeaponShot* shot,const Coord& visualOffset)
{
    const auto* info=Obs::Behavior(weapon);
    if (!beam || !target || !weapon || !actor.TClass) return;
    int mode=info && info->tracking ? 3 : 0;
    if (Battle::Enabled(YR_B_TRACK_BEAM)) {
        auto event=Battle::Native(YR_B_TRACK_BEAM,mode,actor.House,&actor,target);
        event.type_index=slot;
        event.data.combat.weapon=weapon->Fetch_ID();
        mode=Battle::Reduce(event,0,7);
    }
    const bool sustained=(mode&3)!=0;
    unsigned style=0;
    if (!Obs::laserOptions.empty() && RulesActive()) {
        const auto found=Obs::laserOptions.find(weapon);
        if (found!=Obs::laserOptions.end()) style=found->second;
    }
    if (style&Obs::SingleColor) {
        beam->IsHouseColor=true;
        if (beam->Thickness>3) beam->IsSupported=true;
    }
    // Keep one tracker per laser. AlwaysTracking owns continuous lifetime
    // and both endpoints. Phobos alone requests only its named endpoints.
    if (!sustained) mode=style&3;
    if (style&Obs::StopOnConvert) mode|=Obs::StopOnConvert;
    if (!(mode&3)) return;
    if ((style&Obs::MoveMuzzle) && actor.Fetch_RTTI()==RTTI_BUILDING &&
        static_cast<BuildingClass&>(actor).Class->MaxNumberOccupants>0)
        mode&=~Obs::MoveMuzzle;
    Tracking t{YR::Common::Reference(actor),target->Fetch_ID(),weapon->Fetch_ID(),slot,
        shot ? shot->Burst : actor.BurstIndex,mode,actor.TClass->Fetch_ID(),sustained,(style&Obs::MoveTarget)!=0};
    if (shot && shot->Scattered) t.impactOffset=shot->Impact-(t.aimAtObject && (target->AbstractFlags&2)
        ? static_cast<ObjectClass*>(target)->Target_Coord() : target->Center_Coord());
    t.impactOffset=t.impactOffset+visualOffset;
    if (!t.shooter.registration) return;
    if (mode&style&Obs::MoveMuzzle) {
        const auto origin=Muzzle(actor,t);
        t.dx=beam->Start.X-origin.X; t.dy=beam->Start.Y-origin.Y; t.dz=beam->Start.Z-origin.Z;
    }
    if (!sustained && (mode&Obs::MoveTarget)) {
        const auto* entry=(target->AbstractFlags&2) ? TargetTracker.Find_Index(t.target) : nullptr;
        if (entry && entry->Data==target) t.targetRegistration=entry->Registration;
        if (!t.targetRegistration) t.follow&=~Obs::MoveTarget;
    }
    if (!(t.follow&3)) return;
    if (GameTrace::effectEvents)
        std::fprintf(GameTrace::effectEvents,"laser %d %d %d %u %d %d %d\n",Frame,t.shooter.id,t.target,
            style,t.follow,int(sustained),int(beam->IsHouseColor));
    try {
        if (!sustained) { tracking.emplace(beam,t); return; }
        auto old=beams.find(t.key());
        if (old!=beams.end()) {
            const auto it=tracking.find(old->second);
            if (it!=tracking.end() && it->second.target==t.target && it->second.weapon==t.weapon &&
                old->second->Duration>0) { beam->Duration=0; return; }
            old->second->Duration=0;
        }
        tracking.emplace(beam,t);
        beams[t.key()]=beam;
        beam->Duration=INT_MAX;
        beam->Fades=false;
    } catch (...) { Retire(beam); }
}
Aurora::State* Arc(const LaserDrawClass* beam) noexcept
{
    if (arcs.empty()) return nullptr;
    const auto found=arcs.find(beam);
    return found!=arcs.end() ? &found->second : nullptr;
}
static void ArcShot(const YR_WeaponBehaviorV1& info,const Coord& from,const Coord& to) noexcept
{
    if (!Aurora::Valid(info,{from.X,from.Y,from.Z},{to.X,to.Y,to.Z})) return;
    const RGBClass black(0,0,0);
    try {
        // Keep one native timer for the whole shot. Vertices are allocated
        // lazily by the renderer and retired by the existing laser destructor.
        auto beam=std::make_unique<LaserDrawClass>(from,to,info.z_adjust,true,black,black,black,
            info.duration,false,false,1.f,0.f);
        if (arcs.try_emplace(beam.get(),info,++arcSerial).second) beam.release();
    } catch (const std::bad_alloc&) {}
}
static void DirectArc(const TechnoClass& source,const AbstractClass& target,WeaponTypeClass* weapon,int slot)
{
    const auto* info=Obs::Behavior(weapon);
    if (!info || !info->ribbons) return;
    // The legacy pre-fire callback uses GetFLH and GetCoords, before any
    // area targeting, dropping, scatter or TargetCoordOffset corrections.
    const Coord muzzle=slot<0 ? Coord(0,0,0) : source.Fire_Coord(slot,Coord(0,0,0));
    ArcShot(*info,muzzle==Coord(0,0,0) ? source.Center_Coord() : muzzle,target.Center_Coord());
}
void SecondaryArc(const BulletClass& shot,const Coord& target) noexcept
{
    if (!Obs::arcEnabled || DirectShot::current==&shot) return;
    const auto* info=Obs::Behavior(shot.WeaponType);
    if (info && info->ribbons) ArcShot(*info,shot.SourceCoords,target);
}
void Reset() noexcept
{
    // Each registered visual must be retired before campaign change or
    // unplug. This is a single pass over current beams, not all objects.
    for (auto& [beam,_]:tracking) beam->Duration=0;
    for (auto& [beam,_]:arcs) const_cast<LaserDrawClass*>(beam)->Duration=0;
    tracking.clear(); beams.clear(); arcs.clear(); arcSerial=0; projectileBeams.clear();
    Aiming::assigned.clear(); Aiming::occupancy.clear();
}
}
