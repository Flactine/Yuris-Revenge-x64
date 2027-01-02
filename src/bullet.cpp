// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#ifdef YR_UNIT_GLB
#include "game/glb/rigid.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b_native.h"
#include "game/extensions/yrpp_a.h"
#include "game/extensions/attach_runtime.h"
#include "game/common_counts.h"
#include "game/common_scenario.h"
#include <map>
namespace { void ForgetMarginal(int id); }
#include <cstring>
#include "game/extensions/phase3_rules.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/passenger_limbo.h"
#include "game/ares_triggers.h"
#include "shapeset.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_firestorm.h"
#include "game/ares_flight.h"
#endif
#include "globals.h"
#include "geometry.h"
#include "bullet.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/weapon_visual.h"
#include "game/extensions/yrpp_b3_policy.inc"
#include "game/extensions/yrpp_b3_flight.inc"
#include "game/render_effect.h"
#include "game/extensions/shields.h"
#include "game/extensions/shield_break.h"
#include "game/extensions/target_effects.h"
#include "laser.h"
#include "ebolt.h"
#include "radbeam.h"
#include "voc.h"
#include "game/extensions/slot_runtime.h"
#include "game/extensions/directional_hit.h"
#include "game/extensions/atmosphere.h"
#include "game/extensions/techno_policy.h"
#include "builtype.h"
#include "game/extensions/counter_runtime.h"
#include "game/extensions/unit_runtime.h"
#include "game/extensions/sea_coverage.h"
#include <cmath>
#include <algorithm>
#include <unordered_set>
#include "game/extensions/environment_runtime.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "ionblast.h"
#include "lightstorm.h"
#endif
#include "_convert.h"
#include "_map.h"
#include "_rules.h"
#include "_surface.h"
#include "_tactica.h"
#include "aircraft.h"
#include "anim.h"
#include "building.h"
#include "bullettype.h"
#include "ccrand.h"
#include "cell.h"
#include "combat.h"
#include "convert.h"
#include "draw.h"
#include "empulse.h"
#include "fly.h"
#include "house.h"
#include "crc.h"
#include "houstype.h"
#include "infantry.h"
#include "inline.h"
#include "lightcon.h"
#include "map.h"
#include "missile.h"
#include "notify.h"
#include "overtype.h"
#include "partsys.h"
#include "radsite.h"
#include "rules.h"
#include "scheme.h"
#include "stimer.h"
#include "sun.h"
#include "swizzle.h"
#include "tactical.h"
#include "techno.h"
#include "tracker.h"
#include "trajhelp.h"
#include "unit.h"
#include "voxdrsys.h"
#if defined(YR_X64_DX11)
#include "blit.h"
#include "display/dx11_voxel_raster.h"
#include "game/gpu_sprite_batch.h"
#endif
#include "warhead.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "suprtype.h"
#include "_warhead.h"
#endif
#include "weapon.h"
#include "cast.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/engine_combat.h"
#include "game/ecs/projectile_entry.h"
#include "game/ecs/projectile_flight.h"
#include "game/ecs/projectile_contact.h"
#include "game/ecs/projectile_terminal.h"
#include "game/ecs/projectile_burst.h"
#include "game/ecs/projectile_shrapnel.h"
#include "game/ecs/projectile_impact.h"
#include "game/ecs/combat_art.h"
#include "game/common_space.h"
#endif

extern DynamicVectorClass<BulletClass *> Bullets;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)

namespace {
// Borrow only the currently dispatched shot. Nested projectile events restore
// the previous scope, and a renderer/worker thread never sees a live shot.
thread_local const BulletClass* queriedShot{};
struct ShotScope {
    const BulletClass* previous;
    explicit ShotScope(const BulletClass& b):previous(queriedShot) { queriedShot=&b; }
    ~ShotScope() { queriedShot=previous; }
};
// A nested passenger fires through its outermost live carrier. Only
// follow direct links, and reject malformed chains rather than looping.
TechnoClass* ShotCarrier(TechnoClass* source) {
    for (int depth=0;source && depth<32;++depth) {
        if (!source->IsActive) return nullptr;
        if (!source->Transporter) return source->IsInLimbo ? nullptr:source;
        source=source->Transporter;
    }
    return nullptr;
}
int AdjustShotRange(const BulletClass& b,int base) {
    auto* source=b.Firing_Unit();
    if (!source || !b.WeaponType || !(b.Class->TrajectoryFlags&YR_SHOT_MODIFIERS) || base<0) return base;
    if (b.Class->TrajectoryFlags&YR_SHOT_TRACING) {
        source=ShotCarrier(source);
        if (!source) return base;
    } else if (auto* host=source->Transporter; host && host->TClass && host->TClass->OpenTopped &&
        GameExtensions::Modules::CabinFlag(*host->TClass,YR_CABIN_TRANSPORT_RANGE_MODIFIERS)) source=host;
    return std::clamp(GameExtensions::Modules::ProjectileRange(*source,*b.WeaponType,base),0,INT_MAX/2);
}
int LaunchLevel(const ObjectClass* object,int fallback) {
    if (!object || !Map.Is_Valid(object->Get_Coord().As_Cell())) return fallback;
    const auto& tile=Map[object->Get_Coord()];
    return tile.Height*LEVEL_LEPTON_H+(tile.IsUnderBridge && object->IsOnBridge ? BRIDGE_LEPTON_HEIGHT:0);
}
}
int32_t __cdecl GameExtensions::Modules::ShotMetrics(int32_t id,int32_t base,int32_t* distance,int32_t* match) noexcept {
    const auto* b=queriedShot;
    if (!b || b->ID!=id || !distance || !match || base<YR_SHOT_DISPERSE || !b->Class ||
        !(b->Class->TrajectoryFlags&YR_SHOT_CUSTOM)) return 0;
    if (base==YR_SHOT_DISPERSE) {
        if (!b->Flow.dispersed) return 0;
        *distance=int(b->Flow.mirrorSide);
        *match=int(b->Flow.muzzle>0);
        return 1;
    }
    if (base==YR_SHOT_APEX) {
        if (!b->Flow.apexRoll) return 0;
        *distance=b->Flow.apexZ;
        *match=b->Flow.apexRoll-1;
        return 1;
    }
    if (base==YR_SHOT_BURST) {
        *distance=b->Flow.shotSlot;
        *match=(std::max)(1,b->Flow.shotCount);
        return 1;
    }
    if (base==YR_SHOT_GEOMETRY) {
        if (!(b->Class->TrajectoryFlags&(YR_SHOT_SCATTER|YR_SHOT_BOMBARD_FAN))) return 0;
        *distance=b->Flow.trajectoryX;
        *match=b->Flow.trajectoryY;
        return 1;
    }
    *distance=base<0 ? b->Flow.trajectoryDistance:AdjustShotRange(*b,base);
    *match=b->Flow.levelMatch;
    return 1;
}
namespace {
// Capture attribution before native damage can detach the attacker. The
// destructor reads only the snapshot, including on native early returns.
struct ImpactBatch {
	bool enabled;
	YR_BEventV1 event;
	const char *weapon=nullptr,*warhead=nullptr;
	YR_BHouseV1 victim{};
	~ImpactBatch() {
		if (!enabled) return;
		GameExtensions::Battle::Ordnance(event);
		GameExtensions::Battle::Trigger(event,weapon,warhead,victim);
	}
};
YR_BEventV1 OrdnanceEvent(int phase,int id,int type,const HouseClass* owner,const TechnoClass* actor,const AbstractClass* target,
	const Coord& from,const Coord& end,const Coord& destination,const WeaponTypeClass* weapon,
	const WarheadTypeClass* wh,int damage,int range,int impact,bool forced,bool exhausted)
{
	auto e=GameExtensions::Battle::Native(YR_B_ORDNANCE,0,owner,actor,target);
	e.kind=phase;
	e.instance=id;
	e.type_index=type;
	e.position={end.X,end.Y,end.Z};
	e.data.ordnance={{from.X,from.Y,from.Z},{destination.X,destination.Y,destination.Z},
		weapon ? weapon->Fetch_ID() : -1,wh ? wh->Fetch_ID() : -1,damage,range,impact,forced,exhausted};
	return e;
}
bool FlightPoint(const YR_BReplyV1& r,Coord& point)
{
	return YR::ECS::ReadFlightPoint(r,point,[](Cell cell) { return Map.Is_Valid(cell); });
}
YR_BReplyV1 ProjectileEvent(unsigned stage,int id,const BulletTypeClass* type,const HouseClass* owner,const TechnoClass* actor,
	const AbstractClass* target,const Coord& pos,const Coord& destination,
	const TVelocity3D<double>& velocity,const WeaponTypeClass* weapon,
	const WarheadTypeClass* warhead,int damage,int speed,bool deferred=false)
{
	using namespace GameExtensions::Battle;
	auto e=Native(stage,0,owner,actor,target);
    if (deferred) e.original|=YR_SHOT_DEFERRED_INITIAL;
	e.instance=id;
	e.kind=YR_B_PROJECTILE;
	e.type_index=type->Fetch_ID();
	e.position={pos.X,pos.Y,pos.Z};
	e.data.flight={{destination.X,destination.Y,destination.Z},velocity.X,velocity.Y,velocity.Z,
		weapon ? weapon->Fetch_ID() : -1,warhead ? warhead->Fetch_ID() : -1,damage,speed,
		type->Name(),weapon ? weapon->Name() : nullptr,warhead ? warhead->Name() : nullptr};
	if (stage==YR_B_CHUTE) {
		e.current=e.original=-1;
		YR_BReplyV1 result{sizeof(result),Reduce(e,YR_B_CHUTE_NO_ART,AnimTypes.Count()-1)};
		return result;
	}
    if (stage==YR_B_INITIAL)
        return DecideTrajectory(e,Scen ? +[] { return Random_Double(0.,1.); } : nullptr,
            Scen ? +[](int lo,int hi)->int { return Scen->RandomNumber(lo,hi); } : nullptr);
    if (stage==YR_B_FLIGHT || stage==YR_B_COLLISION || stage==YR_B_TERMINAL) return Decide(e);
	Reduce(e);
	return {};
}
bool ClipRay(BulletClass& b,const Coord& start,Coord& end,bool invisible)
{
	using namespace GameExtensions::Battle;
	if (!Enabled(YR_B_RAY)) return false;
	auto e=Native(YR_B_RAY,-1,b.Firing_Owner(),b.Firing_Unit(),b.TarCom);
	e.kind=invisible; e.instance=b.Fetch_ID(); e.type_index=b.Class->Fetch_ID();
	e.position={start.X,start.Y,start.Z};
	e.data.flight={{end.X,end.Y,end.Z},b.Velocity.X,b.Velocity.Y,b.Velocity.Z,
		b.WeaponType ? b.WeaponType->Fetch_ID() : -1,b.Warhead ? b.Warhead->Fetch_ID() : -1,
		b.Strength,b.MaxSpeed,b.Class->Name(),b.WeaponType ? b.WeaponType->Name() : nullptr,
		b.Warhead ? b.Warhead->Name() : nullptr};
	const int fraction=Reduce(e,-1,1000000);
	return YR::ECS::EntryGeometry::Clip(start,end,fraction,[](Cell cell) { return Map.Is_Valid(cell); });
}
}
bool GameExtensions::Battle::Dispersion(const BulletClass& shot,float distance,int range,int& amount) noexcept {
    if (!Enabled(YR_B_DISPERSION) || !shot.Class || !shot.WeaponType || !Rule || !Scen ||
        !(distance>=0.f && distance<=float(MAP_CELL_W*CELL_LEPTON*4))) return false;
    auto e=Native(YR_B_DISPERSION,0,shot.Firing_Owner(),shot.Firing_Unit(),shot.TarCom);
    e.instance=shot.Fetch_ID();
    e.kind=shot.Class->IsInvisible;
    e.type_index=shot.Class->Fetch_ID();
    e.data.dispersion={distance,int(shot.WeaponType->MinimumRange),range,shot.WeaponType->Fetch_ID(),
        int(Rule->BallisticScatter)};
    const auto r=Decide(e);
    if (r.value!=1 && r.value!=2) return false;
    amount=0;
    if (r.count<=100 && Scen->RandomNumber(0,100)>int(r.count)) return true;
    const int radius=Scen->RandomNumber(r.dx,r.dy);
    if (r.value==1) amount=radius;
    else if (range>0) amount=int((std::min)(double(INT_MAX),double(distance)*radius/range));
    return true;
}
bool GameExtensions::Battle::RememberAim(BulletClass& shot,YR_BPointV1& aim) noexcept {
    if (!shot.Class || !Enabled(YR_B_HOME)) return false;
    auto e=Native(YR_B_HOME,0,shot.Firing_Owner(),shot.Firing_Unit(),shot.TarCom);
    e.kind=shot.TarCom!=nullptr;
    e.instance=shot.Fetch_ID();
    e.type_index=shot.Class->Fetch_ID();
    const auto& p=shot.PositionCoord;
    e.position={p.X,p.Y,p.Z};
    e.data.flight={aim,shot.Velocity.X,shot.Velocity.Y,shot.Velocity.Z,
        shot.WeaponType ? shot.WeaponType->Fetch_ID() : -1,shot.Warhead ? shot.Warhead->Fetch_ID() : -1,
        shot.Strength,shot.MaxSpeed,shot.Class->Name(),shot.WeaponType ? shot.WeaponType->Name() : nullptr,
        shot.Warhead ? shot.Warhead->Name() : nullptr};
    if (!Reduce(e,0,1)) return false;
    const Coord dest=shot.TarCom ? Coord(aim.x,aim.y,aim.z) : shot.TargetCoords;
    if (dest==COORD_NONE || !Map.Is_Valid(dest.As_Cell())) return false;
    shot.TargetCoords=dest;
    aim={dest.X,dest.Y,dest.Z};
    return true;
}
bool GameExtensions::Battle::SecondaryEffects(BulletClass& shot,int kind,int parentType)
{
    auto* w=shot.WeaponType;
    const bool parent=kind==YR_B_AIRBURST_CHILD && parentType>=0 && Enabled(YR_B_AIRBURST_FX);
    if (!shot.IsActive || shot.IsInLimbo || !w || !shot.Class || (!parent && !Enabled(YR_B_SECONDARY))) return false;
    auto* actor=shot.Firing_Unit();
    auto* owner=shot.Firing_Owner();
    AbstractClass* target=shot.TarCom;
    const Coord from=shot.SourceCoords,report=kind==YR_B_PAYLOAD_CHILD ? from:shot.PositionCoord;
    const Coord to=shot.Class->IsInvisible && shot.Class->FlakScatter ? shot.PositionCoord :
        target && (target->AbstractFlags&2) ? static_cast<ObjectClass*>(target)->Target_Coord() : shot.TargetCoords;
    auto e=Native(YR_B_SECONDARY,-1,owner,actor,target);
    e.kind=kind;
    e.instance=shot.Fetch_ID();
    e.type_index=shot.Class->Fetch_ID();
    e.position={from.X,from.Y,from.Z};
    auto* wh=shot.Warhead;
    const auto v=shot.Velocity;
    e.data.flight={{to.X,to.Y,to.Z},v.X,v.Y,v.Z,w->Fetch_ID(),wh ? wh->Fetch_ID() : -1,
        shot.Strength,shot.MaxSpeed,shot.Class->Name(),w->Name(),wh ? wh->Name() : nullptr};
    int mask=-1;
    if (parent) {
        auto fx=e;
        fx.stage=YR_B_AIRBURST_FX;
        fx.kind=parentType;
        mask=Reduce(fx,0,63);
    }
    if (mask<0 && Enabled(YR_B_SECONDARY)) mask=Reduce(e,0,63);
    if (mask<0) return false;
    if (!mask) return true;
    // Snapshot endpoints before starting any native effect. No reference
    // to the parent projectile or a slot in the original actor is required.
    const int count=w->Anim.Count();
    if ((mask&YR_B_FX_MUZZLE) && count>0) {
        int index=0;
        if (count%8==0) {
            const double turn=(v.X || v.Y) ? fastmath::atan2(v.Y,v.X)/(2.*M_PI) : 0.;
            index=int(int64_t((turn+1.5)*count-count/8+0.5)%count);
        } else index=Scen->RandomNumber(0,count-1);
        if (auto* type=w->Anim[index]) {
            auto* anim=new AnimClass(type,from);
            anim->Owner=owner;
            BindInvoker(*anim,actor,owner);
            if (actor && actor->Fetch_RTTI()==RTTI_BUILDING && kind!=YR_B_PAYLOAD_CHILD)
                anim->ZAdjust=actor->GetOccupantCount()>0 ? -200:(std::min)(0,(from.Y-actor->Render_Coord().Y)/-4);
            if (wh) Mark_Bright_Anim(anim,wh,w->IsBright);
        }
    }
    if ((mask&YR_B_FX_REPORT) && w->Sound.Count()>0)
        VocClass::PlayAt(w->Sound.Pick(actor ? actor->SoundRandomSeed : Scen->RandomNumber()),report);
    if ((mask&YR_B_FX_LASER) && w->IsLaser && w->LaserDuration>0 && !shot.Flow.beamUntil) {
        if (kind==YR_B_DISPERSE_CHILD || kind==YR_B_AIRBURST_CHILD || kind==YR_B_FRAGMENT_CHILD) {
            GameExtensions::Beams::SplitLaser(shot,to,kind==YR_B_FRAGMENT_CHILD);
        } else {
            const RGBClass black(0,0,0);
            const bool house=w->IsHouseColor && owner;
            auto* laser=new LaserDrawClass(from,to,0,true,house ? owner->LaserColor : w->LaserInnerColor,
                house ? black : w->LaserOuterColor,house ? black : w->LaserOuterSpread,w->LaserDuration,
                false,true,1.f,0.f);
            laser->IsHouseColor=house;
            if (w->Effects.LaserThickness>=0) laser->Thickness=w->Effects.LaserThickness;
        }
    }
    if ((mask&YR_B_FX_BOLT) && w->IsElectricBolt) {
        auto* bolt=new EBolt();
        bolt->AlternateColor=w->IsAlternateColor;
        // Simulated firing has no physical muzzle-depth delta. Mix clamps
        // the configured positive offset itself for buildings only.
        int depth=0;
        if (kind!=YR_B_PAYLOAD_CHILD) {
            const auto* rules=GameExtensions::Phase3Rules::Beam(w->Fetch_ID());
            if (rules && (rules->present&YR_BEAM_BOLT_Z)) {
                depth=rules->bolt_z;
                if (depth>0 && actor && actor->Fetch_RTTI()==RTTI_BUILDING &&
                    !(rules->present&YR_BEAM_UNCLAMP_BOLT)) depth=0;
            }
        }
        bolt->Fire(from,to,depth,w);
    }
    if ((mask&YR_B_FX_RAD) && w->IsRadBeam) {
        // The host only ticks and retires finite rays of type 1. A temporal
        // shot uses that lifetime with the configured chrono tint.
        auto* beam=RadBeam::Allocate(1);
        const auto color=wh && wh->Temporal ? Rule->ChronoBeamColor : Rule->RadColor;
        beam->Set_Source(from);
        beam->Set_Target(to);
        beam->Set_Period(w->Effects.BeamDuration>0 ? w->Effects.BeamDuration : 15);
        beam->Set_Amplitude(w->Effects.BeamAmplitude>=0 ? w->Effects.BeamAmplitude : 40.0);
        beam->Set_Color(w->Effects.BeamTint(color,owner ? owner->LaserColor : color));
    }
    if ((mask&YR_B_FX_SYSTEM) && w->AttachedParticleSystem)
        new ParticleSystemClass(w->AttachedParticleSystem,from,target,actor,to,owner,true);
    return true;
}
#endif

// SYNTHETIC: GAMEMD 0x004660D0 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x00466100 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x00466120 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x00466140 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x00466160 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x00466180 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x004661A0 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x004661E0 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x00466210 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x00466240 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x00466270 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x00466280 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x004662A0 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x004662C0 SYMBOL
// _$E41

DynamicVectorClass<BulletClass *> BulletClass::ScalableBullets;

int DAT_0081AF00 = -65;
extern ULONG COMRefCount;
#include "airstrike.h"
#include "bomb.h"
#include "bomblist.h"
#include "capmgr.h"
#include "parasite.h"
#include "scenario.h"
#include "tag.h"
#include "temporal.h"
#include "unittype.h"
#include "vanim.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "vanimtype.h"
#endif
#include "vector3.h"
#include "voc.h"

double DAT_0081AEF8 = 100.0;



// SYNTHETIC: GAMEMD 0x004662E0 SYMBOL
// _$E160
// SYNTHETIC: GAMEMD 0x00466320 SYMBOL
// _$E157

// FUNCTION: GAMEMD 0x00466380
BulletClass::BulletClass(void) :
	BASECLASS(),
	Class(NULL),
	YR_RAW_LINK(Payback)(NULL),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ReturnMode(0), FiringOwnerSlot(-1), FiringOwnerID(-1), LaunchOwnerSlot(-1), LaunchOwnerID(-1),
#endif
	IsInaccurate(false),
	Fuse(),
	field_A4(true),
	IsLaunching(true),
	IsBright(false),
	BounceCount(0),
	CourseLockCounter(0),
	YR_RAW_LINK(TarCom)(NULL),
	MaxSpeed(0),
	InheritedColor(-1),
	ClosureSamples(0),
	SmoothedClosure(0),
	Warhead(NULL),
	AnimFrame(0),
	AnimRate(0),
	WeaponType(NULL),
	LastMapCoords(-1, -1),
	YR_RAW_LINK(NextAnim)(NULL),
	SpawnNextAnim(false)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	, Range(100000)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	, Flow{}, MissileIndex(-1), ReflectedShot(false), AntiUndergroundShot(false), ImpactClipped(0)
#endif
#endif
{
	Create_ID();
	SourceCoords.X = 0;
	SourceCoords.Y = 0;
	SourceCoords.Z = 0;
	TargetCoords.X = 0;
	TargetCoords.Y = 0;
	TargetCoords.Z = 0;
	Bullets.Add(this);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/bullet_capacity.inc"
#endif

// FUNCTION: GAMEMD 0x004664C0
void BulletClass::Construct(BulletTypeClass const *type, AbstractClass *target, TechnoClass *payback, int strength, WarheadTypeClass const *warhead, int max_speed, bool bright)
{
	Class = (BulletTypeClass *)type;
	Payback = payback;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	FiringOwnerSlot=FiringOwnerID=-1;
	const auto* launchedBy = payback ? payback->House : nullptr;
	LaunchOwnerSlot = launchedBy ? launchedBy->HeapID : -1;
	LaunchOwnerID = launchedBy ? launchedBy->Fetch_ID() : -1;
	ReturnMode=0;
	ImpactClipped=0;
	AntiUndergroundShot=false;
    // Parasite launch can reconstruct an already counted projectile in place.
    if (Flow.beamUntil) GameExtensions::Beams::StopProjectile(ID);
    RetireTravel(*this);
    if (Flow.interceptArmor) ForgetMarginal(ID);
	Flow={};
	Flow.air=target && target->In_Air();
    Flow.technoTarget=target && target->Is_Techno();
	Flow.firepower=payback ? GameExtensions::Battle::PayloadFactor(*payback) : 1.;
	Flow.critFirepower=1.;
	// A noncritical parent may produce a critical airburst child. Snapshot
	// all parents only when a configured detonation crit needs this factor.
	if (payback && (GameExtensions::Battle::ActiveCriticalModes()&4)) {
		const double value=GameExtensions::PhobosFirepower(*payback);
		if (std::isfinite(value) && value>=0.) Flow.critFirepower=value;
	}
#endif
	TarCom = target;
	MaxSpeed = max_speed;
	Warhead = (WarheadTypeClass *)warhead;
	IsBright = bright;
	Strength = strength;
	AnimFrame = 0;
	AnimRate = Class->AnimRate;
	if (Class->FirersPalette && Payback != NULL) {
		InheritedColor = Payback->House->Scheme;
	} else {
		InheritedColor = -1;
	}
	DamageMultiplier = 256;
	NextAnim = NULL;
	SpawnNextAnim = false;
}

// FUNCTION: GAMEMD 0x00466560
// BulletClass::~BulletClass
BulletClass::~BulletClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Flow.beamUntil) GameExtensions::Beams::StopProjectile(ID);
	RetireTravel(*this);
	if (Flow.interceptArmor) ForgetMarginal(ID);
	if (Parachute) {
		Parachute->RemainingIterations=0;
		Parachute=nullptr;
	}
	if (GameExtensions::Battle::Enabled(YR_B_RETIRE)) {
		auto event=GameExtensions::Battle::Native(YR_B_RETIRE,0);
		event.instance=ID;
		event.kind=YR_B_PROJECTILE;
		GameExtensions::Battle::Reduce(event);
	}
#endif
	Detach_This_From_All(this, true);

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	if (SpawnNextAnim) {
		AnimPtrTracker.Delete(this);
	}
#endif

	if (GameActive) {
		BulletClass::Limbo();
	}

	Class = NULL;
	Payback = NULL;
	NextAnim = NULL;
	Bullets.Delete(this);
}

// FUNCTION: GAMEMD 0x00466660
Cell const * BulletClass::Occupy_List(bool) const
{
	static Cell const _list[] = { REFRESH_EOL };

	return(_list);
}

// SYNTHETIC: GAMEMD 0x004666B0 SYMBOL
// _$E165

// FUNCTION: GAMEMD 0x004666C0
bool BulletClass::Mark(MarkType mark)
{
	if (BASECLASS::Mark(mark)) {
		return(true);
	}
	return(false);
}

#include "revent.h"
#include "voxel.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "_voxel.h"
#endif

void FUN_0053AB70(void);

static inline int Coord_Dist(Coord const & a, Coord const & b);

static inline Coord Ballistic_Move(TVelocity3D<double> & position, TVelocity3D<double> & velocity, double gravity, double elasticity, double max_velocity, TechnoClass * payback, ImpactType & impact, bool & forced, bool ignoreGround=false)
{
	velocity.Z -= gravity;
	if (max_velocity > 0.0) {
		double speed = velocity.Speed();
		if (speed > max_velocity) {
			velocity *= (float)(speed / speed);
		}
	}
	Coord old_coord(position.X, position.Y, position.Z);
	position += velocity;
	Coord new_coord(position.X, position.Y, position.Z);
	if (ignoreGround) return new_coord;
	int height = Map.Get_Height_GL(new_coord);
	int bridge_height = height + BRIDGE_LEPTON_HEIGHT;
	CellClass * cellptr = &Map[new_coord];
	bool rose_through_bridge;
	bool fell_through_bridge;
	fell_through_bridge = false;
	rose_through_bridge = false;
	if (cellptr->IsUnderBridge || Map[old_coord].IsUnderBridge) {
		if (new_coord.Z >= bridge_height) {
			if (old_coord.Z < bridge_height) {
				rose_through_bridge = true;
			}
		} else if (old_coord.Z >= bridge_height) {
			fell_through_bridge = true;
		}
	}
	bool hit_obstacle = false;
	if (!fell_through_bridge && !rose_through_bridge) {
		if (position.Z >= height && position.Z - 150 < height) {
			BuildingClass * building = cellptr->Cell_Building();
			hit_obstacle = building != NULL || cellptr->Has_Wall_Or_Gate();
			if (hit_obstacle) {
				if (building != NULL) {
					if (building == payback || building->Class->IsLaserFence && building->LaserFenceFrame >= 8) {
						hit_obstacle = false;
					}
					if (building->IsStrange()) {
						hit_obstacle = false;
					}
					if (payback != NULL && payback->House->Is_Ally(building)) {
						hit_obstacle = false;
					}
				}
			}
		}
	}
	bool do_bounce = true;
	if (position.Z >= height) {
		if (!fell_through_bridge && !rose_through_bridge && !hit_obstacle) {
			do_bounce = false;
		}
	}
	if (do_bounce) {
		bool contact = true;
		if (payback == NULL) {
			if (fell_through_bridge) {
				position.Z = bridge_height;
			} else if (rose_through_bridge) {
				bridge_height -= 20;
				position.Z = bridge_height;
			} else {
				bridge_height = height - 100;
				if (bridge_height < position.Z) {
					position.Z = height;
				}
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Matrix3D slope_matrix = Get_Bounce_Slope_Matrix(TacticalMap->Get_Cell_Ramp(new_coord));
#else
			Matrix3D slope_matrix = Get_Slope_Matrix(TacticalMap->Get_Cell_Ramp(new_coord));
#endif
			Matrix3D slope_matrix_inv = Matrix3D::Orthogonal_Inverse(slope_matrix);
			Vector3 vec(velocity.X, -velocity.Y, velocity.Z);
			vec = slope_matrix_inv.Rotate_Vector(vec);
			vec *= elasticity;
			vec.Z = -vec.Z;
			vec = slope_matrix.Rotate_Vector(vec);
			velocity.X = vec.X;
			velocity.Y = -vec.Y;
			velocity.Z = vec.Z;
		} else {
			if (fell_through_bridge) {
				position.Z = bridge_height;
			} else if (rose_through_bridge) {
				bridge_height -= 20;
				position.Z = bridge_height;
			} else {
				contact = false;
			}
		}
		if (contact) {
			impact = IMPACT_NORMAL;
			forced = true;
		}
	}
	Coord result;
	result.X = (int)position.X;
	result.Y = (int)position.Y;
	result.Z = (int)position.Z;
	return(result);
}

static inline void Set_Horizontal_Velocity(TVelocity3D<double> & velocity,
		double const & x, double const & y)
{
	velocity.X = x;
	velocity.Y = y;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b3_special.inc"
#include "game/extensions/rule_views.h"
#include "game/extensions/observation_runtime.h"
#include "game/extensions/bullet_flow.inc"
#include "game/extensions/interceptor_guard.inc"
#include "game/extensions/bullet_proximity.inc"
#endif

// FUNCTION: GAMEMD 0x004666E0
void BulletClass::AI(void)
{
	static const int _limit = 4 * TICKS_PER_SECOND;
	Coord coord;
	int distance;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// ObjectClass::AI already integrates the vertical fall and caps Riser.
	// Capture before landing clears IsFalling. No second gravity or fuse.
	const bool dropping=IsFalling;
	if (GameExtensions::Sea::unified && TarCom && TarCom->Fetch_RTTI()==RTTI_UNIT &&
		!GameExtensions::Sea::CanTrack(Firing_Owner(),*static_cast<const TechnoClass*>(TarCom),
			WeaponType,Payback)) {
		LoseTarget();
	}
#endif
	BASECLASS::AI();
	if (!IsActive) return;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	using YR::ECS::DelayedImpact;
	switch (DelayedImpact::Consume(SpawnNextAnim,NextAnim != nullptr)) {
		case DelayedImpact::Phase::Flying: break;
		case DelayedImpact::Phase::Waiting: return;
		case DelayedImpact::Phase::Ready:
			GameExtensions::B3::EndFlight<YR::Common::Combat::Engine::Identity>(*this,Warhead && Warhead->Impact.Moves);
			return;
	}
#else
	if (SpawnNextAnim) {
		if (NextAnim != NULL) return;
		AnimPtrTracker.Delete(this);
		SpawnNextAnim = false;
		Bullet_Explodes(false);
		Delete_Me();
		return;
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    bool deferredDrop=false;
    if (Flow.dropTarget) {
        auto* target=TarCom && TarCom->Is_Foot() ? As_Foot(TarCom) : nullptr;
        if (Flow.dropTarget==-1 && target) {
            const auto sample=target->Get_Coord();
            Flow.dropTarget=target->Fetch_ID();
            Flow.dropX=sample.X;Flow.dropY=sample.Y;Flow.dropZ=sample.Z;
            return;
        }
        const auto proposed=BombardAim(*this,TargetCoords,true);
        Flow.dropTarget=Flow.dropX=Flow.dropY=Flow.dropZ=0;
        YR_BReplyV1 r{};
        {
            const ShotScope scope(*this);
            r=ProjectileEvent(YR_B_INITIAL,ID,Class,Firing_Owner(),Payback,TarCom,
                SourceCoords,proposed,Velocity,WeaponType,Warhead,Strength,MaxSpeed,true);
        }
        Coord start;
        if (r.value!=YR_B_MANAGED_ORIGIN || !FlightPoint(r,start)) {
            Mark();
            Delete_Me();
            return;
        }
        Mark();
        PositionCoord=start;LastMapCoords=start.As_Cell();
        TargetCoords=proposed;
        Velocity.X=r.vx;Velocity.Y=r.vy;Velocity.Z=r.vz;
        Fuse.Arm_Fuse(start,proposed,As_Aircraft(TarCom) ? 0 : Class->Arming);
        UpdateBulletFacing(*this,true);
        deferredDrop=true;
        const YR::Common::Combat::Engine::Identity before(this);
        TurningArt(*this);
        if (!before.Matches(this) || !IsActive || IsInLimbo) return;
    }
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (Flow.beamUntil && Frame>=Flow.beamUntil) {
        GameExtensions::Beams::StopProjectile(ID);
        Flow.beamUntil=0;
    }
#endif
	bool collided = false;
	bool forced = false;
	if (Class->IsDropping && !IsFalling) {
		forced = true;
	}
	if (Class->AnimLow || Class->AnimHigh) {
		AnimRate--;
		if (AnimRate == 0) {
			AnimRate = Class->AnimRate;
			AnimFrame++;
			if (AnimFrame > Class->AnimHigh) {
				AnimFrame = Class->AnimLow;
			}
		}
	}
	coord = PositionCoord;
	if (Class->Trailer != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int delay = Class->ScaledSpawnDelay ? Class->ScaledSpawnDelay : Class->SpawnDelay;
		if (delay > 0 && Frame % delay == 0) {
			if (auto* trail = new AnimClass(Class->Trailer, coord, 1, 1))
				GameExtensions::Battle::BindOwnedAnimation(*trail, Payback, Firing_Owner());
		}
#else
		if (Class->ScaledSpawnDelay) {
			int trailer_phase = Frame % Class->ScaledSpawnDelay;
			if (trailer_phase == 0) {
				new AnimClass(Class->Trailer, coord, 1, 1);
			}
		} else {
			int trailer_phase = Frame % Class->SpawnDelay;
			if (trailer_phase == 0) {
				new AnimClass(Class->Trailer, coord, 1, 1);
			}
		}
#endif
	}

	ImpactType impact = IMPACT_NONE;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Expiry and pending detonation precede synchronization and all periodic weapons.
	if (GameExtensions::Battle::Enabled(YR_B_FLIGHT)) {
		const auto decision=ProjectileEvent(YR_B_FLIGHT,ID,Class,Firing_Owner(),Payback,TarCom,
			PositionCoord,TargetCoords,Velocity,WeaponType,Warhead,Strength,MaxSpeed);
		using YR::ECS::FlightControl;
		const FlightControl control{Velocity,TargetCoords,Fuse};
		const auto result = control.Apply(decision,Warhead != nullptr,PositionCoord,Class->Arming,
			[&](Coord& aim) {
				if (!FlightPoint(decision,aim)) return false;
				Assign_Target(&Map[aim]);
				return true;
			},
			[&](Coord& aim) {
				auto* next = GameExtensions::Battle::FlightTarget(decision.target);
				if (!next) return FlightControl::Target::Missing;
				Assign_Target(next);
				aim = next->Center_Coord();
				return As_Aircraft(next) ? FlightControl::Target::Aircraft : FlightControl::Target::Ordinary;
			});
		if (result != FlightControl::Result::Continue) {
			Mark();
			if (result == FlightControl::Result::Explode)
				GameExtensions::B3::EndFlight<YR::Common::Combat::Engine::Identity>(*this,true);
            else if (IsActive) {
                // A terminal disperse volley precedes peaceful removal too.
                if (Terminal_Flight_Rules()) return;
                Delete_Me();
            }
			return;
		}
	}
    // Mix MissileTrajectory::OnEarlyUpdate spends the previous moving speed
    // before steering or firing periodic weapons. On exhaustion it detonates
    // here, never one accelerated segment past the requested range. The
    // unique curve supplies a negative distance to bypass this check.
    if (!dropping && Class->TrajectoryRanged && (Class->TrajectoryFlags&YR_SHOT_MISSILE) &&
        Class->TrajectoryDistance>=0) {
        // Magnitude() uses a legacy approximate float square root. Recover
        // the normalized double speed without losing an integer cap to ULPs.
        const double speed=std::sqrt(Velocity.X*Velocity.X+Velocity.Y*Velocity.Y+Velocity.Z*Velocity.Z);
        const int spend=int((std::min)(double(INT_MAX),speed+1.e-9));
        if (Range<=spend && Warhead) {
            Range=0;
            Mark();
            GameExtensions::B3::EndFlight<YR::Common::Combat::Engine::Identity>(*this,true);
            return;
        }
        Range=(std::max)(0,Range)-spend;
    }
    // No borrowed rules survive a callback. Copy once only for active flight rules.
    YR_BFlightRulesV1 flightRules;
    bool periodic=false,retargeted=false;
    int contactSnap=0;
    unsigned search=0;
    if (Flow.active>=0) {
        const auto* profile=FlightProfile(*this,&search);
        if (!profile || (!profile->barriers && !profile->pass && !profile->cycles && !profile->radius &&
            !profile->sync && profile->lost<0 && !profile->turnCount)) Flow.active=-1;
        else {
            flightRules=*profile;
            if ((flightRules.barriers&3) && (Class->TrajectoryFlags&(YR_SHOT_PHYSICAL|YR_SHOT_THROUGH))==YR_SHOT_PHYSICAL)
                contactSnap=YR::ECS::ProjectileContact::SnapRadius(*profile);
            const auto* previous=TarCom;
            if (Advance_Flight_Rules(FlightPhase::Acquire,flightRules,search)) return;
            retargeted=TarCom && previous!=TarCom;
            periodic=flightRules.pass || (Flow.cycles && flightRules.range>=0);
        }
    }
	YR::ECS::FlightSegment segment(dropping);
	if (segment.Falling() && !IsFalling) forced=true;
	if (!segment.Falling() && GameExtensions::Battle::Enabled(YR_B_PATH)) {
		using namespace GameExtensions::Battle;
		auto e=Native(YR_B_PATH,retargeted ? YR_B_PATH_NEW_TARGET:0,Firing_Owner(),Payback,TarCom);
		e.kind=YR_B_PROJECTILE;
		e.instance=ID;
		e.type_index=Class->Fetch_ID();
		e.position={coord.X,coord.Y,coord.Z};
		e.data.path={{SourceCoords.X,SourceCoords.Y,SourceCoords.Z},{TargetCoords.X,TargetCoords.Y,TargetCoords.Z},
			Velocity.X,Velocity.Y,Velocity.Z,Range,Strength,MaxSpeed};
		const ShotScope scope(*this);
		const auto r=DecideTrajectory(e,Scen ? +[] { return Random_Double(0.,1.); } : nullptr,
			Scen ? +[](int lo,int hi)->int { return Scen->RandomNumber(lo,hi); } : nullptr);
		if (!segment.Apply(r,Warhead != nullptr,!Flow.turned && Flow.active > 0,coord,Velocity,FlightPoint,
			[&] {
				const YR::Common::Combat::Engine::Identity before(this);
				TurningArt(*this);
				return before.Matches(this) && IsActive && !IsInLimbo;
			},
			[&](const Coord& origin) {
				Mark();
				PositionCoord = origin;
				LastMapCoords = origin.As_Cell();
			})) return;
	}
	if (segment.Native())
#endif
	if (Class->ROT > 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const YR::ECS::HomingMotion homing{IsLaunching,CourseLockCounter,ClosureSamples,SmoothedClosure};
		homing.Accelerate(Velocity,MaxSpeed,Class->CourseLockDuration,Class->Acceleration,Frame);
#else
		int max_speed = MaxSpeed;
		double speed = Velocity.Magnitude();
		if (Class->CourseLockDuration == 0) {
			if (MaxSpeed >= 40 || speed + 0.5 >= max_speed) {
				IsLaunching = false;
			}
		} else {
			if (CourseLockCounter < Class->CourseLockDuration) {
				CourseLockCounter++;
				if (CourseLockCounter >= Class->CourseLockDuration) {
					IsLaunching = false;
				}
			}
		}
		int acceleration = Class->Acceleration;
		if (IsLaunching && Class->CourseLockDuration == 0) {
			acceleration = (Frame % 2 == 0) ? 1 : 0;
		}
		if (speed < max_speed) {
			speed += acceleration;
			if (speed >= max_speed) {
				speed = max_speed;
			}
			Velocity.Set_Speed(speed);
		} else if (speed > max_speed) {
			speed -= acceleration / 2;
			if (speed <= 0) {
				speed = 0;
			}
			Velocity.Set_Speed(speed);
		}
#endif
		TVelocity3D<double> velocity = Velocity;
		Coord target_coord = TarCom != NULL ? TarCom->As_Coord() : COORD_NONE;
		if (TarCom != NULL && (TarCom->AbstractFlags & 2)) {
			target_coord = ((ObjectClass *)TarCom)->Target_Coord();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (GameExtensions::Sea::enabled && TarCom->Fetch_RTTI()==RTTI_UNIT &&
				GameExtensions::Sea::Tracks(WeaponType)) {
				const auto* boat=static_cast<const UnitClass*>(TarCom);
				if (boat->DiveDepth && GameExtensions::Sea::Submerged(*boat)) target_coord=boat->PositionCoord;
			}
#endif
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExtensions::Battle::Enabled(YR_B_HOME)) {
			YR_BPointV1 aim{target_coord.X,target_coord.Y,target_coord.Z};
			if (GameExtensions::Battle::RememberAim(*this,aim)) target_coord=Coord(aim.x,aim.y,aim.z);
		}
#endif
		double & rotvar = Rule->MissileROTVar;
		double phase = ((Frame + Fetch_ID()) % TICKS_PER_SECOND) * (1.0 / TICKS_PER_SECOND);
		int rot = (fastmath::sin(phase * DEG_TO_RAD(360)) * rotvar + (rotvar + 1)) * Class->ROT;
		if (Center_Coord().Distance_To(target_coord) < CELL_LEPTON) {
			rot *= 1.5;
		}
		Coord old_coord = coord;
		int is_aircraft;
		if (TarCom != NULL && TarCom->Fetch_RTTI() == RTTI_AIRCRAFT) {
			is_aircraft = true;
		} else {
			is_aircraft = false;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (AntiUndergroundShot && TarCom && TarCom->Is_Techno()) target_coord=static_cast<TechnoClass*>(TarCom)->Get_Coord();
		distance = Projectile_Motion(coord, velocity, target_coord, DirType((Dir256)(IsLaunching == false ? rot : 0)),
			AntiUndergroundShot || bool(is_aircraft), Class->IsAirburst, Class->IsVeryHigh, !AntiUndergroundShot && Class->Level);
#else
		distance = Projectile_Motion(coord, velocity, target_coord, DirType((Dir256)(IsLaunching == false ? rot : 0)), (bool &)is_aircraft, Class->IsAirburst, Class->IsVeryHigh, Class->Level);
#endif
		CellClass * cellptr = &Map[coord];
		TVelocity3D<double> new_velocity = velocity;
		Velocity = new_velocity;
		double half_speed = Velocity.Magnitude() * 0.5;
		if (distance <= half_speed ||
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			(!AntiUndergroundShot && HeightAGL <= 0)
#else
			HeightAGL <= 0
#endif
		) {
			forced = true;
			impact = IMPACT_NORMAL;
			if (HeightAGL > 0 && !Class->IsAirburst && target_coord != COORD_NONE) {
				coord = target_coord;
			}
		}
		int safeAltitude=Rule->MissileSafetyAltitude;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (target_coord==COORD_NONE && GameExtensions::Battle::Enabled(YR_B_RESOURCE))
			safeAltitude=GameExtensions::Battle::Scene(YR_B_RESOURCE,YR_B_PROJECTILE,ID,Class->Fetch_ID(),
				{coord.X,coord.Y,coord.Z},{},safeAltitude,0,32767);
#endif
		if (target_coord == COORD_NONE && HeightAGL >= safeAltitude) {
			forced = true;
			impact = IMPACT_NORMAL;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (homing.Stalled(old_coord,coord,target_coord,_limit) && !Class->IsAirburst && !Class->IsVeryHigh) {
			forced = true;
			impact = IMPACT_NORMAL;
		}
#else
		int delta = Coord_Dist(old_coord, target_coord) - Coord_Dist(coord, target_coord);
		if (!IsLaunching) {
			if (ClosureSamples < _limit) {
				ClosureSamples++;
				SmoothedClosure += delta;
			} else {
				SmoothedClosure = SmoothedClosure * ((4 * TICKS_PER_SECOND - 1.0) / (4 * TICKS_PER_SECOND)) + delta;
				if (SmoothedClosure >= 0 && SmoothedClosure < _limit) {
					if (!Class->IsAirburst && !Class->IsVeryHigh) {
						forced = true;
						impact = IMPACT_NORMAL;
					}
				}
			}
		}
#endif
		if (impact == IMPACT_NONE &&
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			!AntiUndergroundShot &&
#endif
			(cellptr->IsUnderBridge || Map[old_coord].IsUnderBridge)) {
			int ground = Map.Get_Height_GL(coord);
			int bridge_height = ground + BRIDGE_LEPTON_HEIGHT;
			if (coord.Z > bridge_height && old_coord.Z < bridge_height) {
				impact = IMPACT_NORMAL;
				coord.Z = bridge_height;
				forced = true;
			} else if (coord.Z < bridge_height && old_coord.Z > bridge_height) {
				impact = IMPACT_NORMAL;
				coord.Z = bridge_height;
				forced = true;
			}
		}
	} else {
		TVelocity3D<double> new_velocity;
		TVelocity3D<double> const & previous = Velocity;
		TVelocity3D<double> captured(previous, previous.Z);
		new_velocity = captured;
		TVelocity3D<double> velocity;
		Set_Horizontal_Velocity(velocity, captured.X, captured.Y);
		velocity.Z = captured.Z;
		if (new_velocity.Speed() < 8) {
			impact = IMPACT_NORMAL;
		}
		TVelocity3D<double> position(coord.X, coord.Y, coord.Z);
		double gravity = Rule->Gravity;
		if (Class->IsFloater) {
			gravity = Get_Floater_Gravity();
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExtensions::Battle::Enabled(YR_B_GRAVITY) && gravity>=-8192 && gravity<=8192)
			gravity=GameExtensions::Battle::Scene(YR_B_GRAVITY,YR_B_PROJECTILE,ID,Class->Fetch_ID(),
				{coord.X,coord.Y,coord.Z},{},int(gravity*1024),-8388608,8388608)/1024.0;
#endif
		if (Class->Vertical) {
			int speed = Velocity.Speed();
			if (speed < MaxSpeed) {
				Velocity.Set_Speed(speed + Class->Acceleration);
			}
			TVelocity3D<double> move_velocity = Velocity;
			Point3D displacement(move_velocity.X, move_velocity.Y, move_velocity.Z);
			Coord old_coord = coord;
			coord = old_coord + displacement;
			if (coord.Z > Class->DetonationAltitude) {
				impact = IMPACT_NORMAL;
				forced = true;
			} else if (HeightAGL < 0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				&& !AntiUndergroundShot
#endif
			) {
				impact = IMPACT_NORMAL;
				forced = true;
			} else {
				int ground = Map.Get_Height_GL(coord);
				int bridge_height = ground + BRIDGE_LEPTON_HEIGHT;
				if (
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					!AntiUndergroundShot &&
#endif
					(Map[coord].IsUnderBridge || Map[old_coord].IsUnderBridge)) {
					if (coord.Z >= bridge_height) {
						if (old_coord.Z < bridge_height) {
							impact = IMPACT_NORMAL;
							forced = true;
						}
					} else if (old_coord.Z >= bridge_height) {
						impact = IMPACT_NORMAL;
						forced = true;
					}
				}
			}
		} else {
			coord = Ballistic_Move(position, velocity, gravity, Class->Elasticity, 0.0, Payback, impact, forced
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				,AntiUndergroundShot
#endif
			);
		}

		Cell cell = coord.As_Cell();
		Cell target_cell = TargetCoords.As_Cell();
		if (cell == target_cell && !Class->Vertical && HeightAGL < LEVEL_LEPTON_H * 2
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			&& (!AntiUndergroundShot || Coord_Dist(coord,TargetCoords)<=(std::max)(32,int(Velocity.Magnitude())))
#endif
		) {
			impact = IMPACT_NORMAL;
			forced = true;
			collided = true;
		} else
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!AntiUndergroundShot)
#endif
		{
			CellClass * cellptr = &Map[cell];
			CellClass * target_cellptr = &Map[target_cell];
			BuildingClass * building = cellptr->Cell_Building();
			BuildingClass * target_building = target_cellptr->Cell_Building();
			if (building != NULL && !Class->Vertical && building == target_building && HeightAGL < LEVEL_LEPTON_H * 2) {
				impact = IMPACT_NORMAL;
				forced = true;
				collided = true;
			} else {
				TechnoClass * techno = Map[coord].Cell_Techno();
				bool has_techno = techno != NULL;
				bool has_payback = Payback != NULL;
				bool is_payback = has_payback && techno == Payback;
				bool is_ally = has_techno && has_payback && Payback->House->Is_Ally(techno);
				bool nearby = has_techno && Coord_Dist(coord, techno->PositionCoord) < CELL_LEPTON / 2;
				if (!is_payback && !is_ally && nearby) {
					impact = IMPACT_NORMAL;
					forced = true;
					if (!Class->IsInaccurate) {
						coord = techno->PositionCoord;
					}
				} else if (!Map.In_Radar(coord)) {
					impact = IMPACT_EDGE;
					forced = true;
					coord = PositionCoord;
				} else {
					Set_Horizontal_Velocity(new_velocity, velocity.X, velocity.Y);
					if (!Class->Vertical) {
						TVelocity3D<double> updated_velocity = new_velocity;
						updated_velocity.Z = velocity.Z;
						Velocity = updated_velocity;
					}
					if (Velocity.Speed() < 10 && HeightAGL < 10) {
						impact = IMPACT_NORMAL;
						forced = true;
					}
				}
			}
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	using YR::ECS::ProjectileContact;
	ProjectileContact contact{coord,impact,forced,collided};
	if (Class->TrajectoryRanged && !(Class->TrajectoryFlags&YR_SHOT_MISSILE) && segment.Managed() && impact!=IMPACT_EDGE) {
        // Keep the trajectory's endpoint. Native clipping would replace it.
        const double speed=std::sqrt(Velocity.X*Velocity.X+Velocity.Y*Velocity.Y+Velocity.Z*Velocity.Z);
        // Lead sampling can retain a facing vector while held at the muzzle.
        if (coord!=PositionCoord) Range=std::max(0,Range)-int(std::min(speed,double(INT_MAX)));
        if (Range<=0) {Range=0;forced=contact.exhausted=contact.clipped=true;}
    } else if (Class->IsFueled && impact != IMPACT_EDGE) contact.SpendRange(PositionCoord,Range);
	if (impact != IMPACT_EDGE && !Class->IsInvisible) {
		if (ClipRay(*this,PositionCoord,coord,false)) contact.Clip();
		if ((!segment.Native() || Flow.impacts) && !segment.Falling() && ClipFlight(*this,coord,contact.obstacle))
			contact.Clip();
		if (Class->SubjectToBuildings) {
			const Coord start = PositionCoord;
			auto* source = &Map[SourceCoords];
			auto* target = &Map[TargetCoords];
			contact.Buildings(start,[&](const Coord& point) {
				auto* cell = &Map[point];
				if (!AresDefence::Obstacle(source,target,cell,point.Z,Class,Firing_Owner())) return false;
				if (GameExtensions::Battle::Enabled(YR_B_OBSTACLE)) {
					auto e=GameExtensions::Battle::Native(YR_B_OBSTACLE,1,Firing_Owner(),Payback,cell->Cell_Building());
					e.instance=ID;
					e.kind=YR_B_PROJECTILE;
					e.type_index=Class->Fetch_ID();
					e.position={point.X,point.Y,point.Z};
					e.data.path={{start.X,start.Y,start.Z},{coord.X,coord.Y,coord.Z},
						Velocity.X,Velocity.Y,Velocity.Z,Range,Strength,MaxSpeed,int(impact),forced,contact.exhausted};
					if (!GameExtensions::Battle::Reduce(e,0,1)) return false;
				}
				auto* building = cell->Cell_Building();
				Assign_Target(building);
				contact.InterceptedBy(building);
				return true;
			});
		}
	}
    // Retain an identity, never a raw obstacle, across pass/volley damage.
    FlowRef pendingObstacle(contact.obstacle);
	if (AresFirestorm::ActiveCount && !Class->IsIgnoresFirestorm) {
		const Coord hit = Map.Firestorm_On_Path(PositionCoord, coord, Firing_Owner());
		if (hit != COORD_NONE) {
			AresFirestorm::Impact(hit);
			Mark();
			Delete_Me();
			return;
		}
	}
	const auto outcome = contact.Dispatch(
        [&] {
            // Mix order: pass damage, proximity candidates, dispersal, final impact.
            bool lastContact=false;
            if (periodic && flightRules.pass && Advance_Flight_Rules(FlightPhase::Pass,flightRules)) return false;
            if (Flow.impacts && !TravelContacts(*this,coord,pendingObstacle,lastContact)) return false;
            if (periodic && Flow.cycles && Advance_Flight_Rules(FlightPhase::Disperse,flightRules,search)) return false;
            return !pendingObstacle.object || TravelObstacle(*this,pendingObstacle,lastContact,contact);
        },
		[&] {
			if (!GameExtensions::Battle::Enabled(YR_B_ORDNANCE)) return true;
			const YR::Common::Combat::Engine::Identity moving(this);
			GameExtensions::Battle::Ordnance(OrdnanceEvent(YR_B_TRAVEL,ID,Class->Fetch_ID(),Firing_Owner(),Payback,TarCom,
				PositionCoord,coord,TargetCoords,WeaponType,Warhead,Strength,Range,int(impact),forced,contact.exhausted));
			return moving.Matches(this) && IsActive && !IsInLimbo;
		},
		[&]() -> int {
			if (!GameExtensions::Battle::Enabled(YR_B_COLLISION)) return YR_B_NATIVE;
			const auto decision=ProjectileEvent(YR_B_COLLISION,ID,Class,Firing_Owner(),Payback,TarCom,
				coord,TargetCoords,Velocity,WeaponType,Warhead,Strength,MaxSpeed);
			return decision.value == YR_B_EXPLODE && !Warhead ? YR_B_NATIVE : decision.value;
		});
	if (outcome == ProjectileContact::Outcome::Retired) return;
	if (outcome == ProjectileContact::Outcome::Remove) {
		Mark();
		Delete_Me();
		return;
	}
#endif
	switch (impact) {
		case IMPACT_EDGE:
			Mark();
			Delete_Me();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			return;
#else
			break;
#endif
		default:
		case IMPACT_NONE:
		case IMPACT_NORMAL: {
			Mark();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// A clipped segment owns the impact point through a delayed
			// explosion, even after load. Piercing continues with a fresh segment.
			ImpactClipped=contact.Finish(segment.Final());
            // TravelObstacle has selected the true blocker. Damage and
            // collision callbacks may have destroyed or replaced it.
            if (contactSnap && ImpactClipped && segment.Managed() && contact.obstacle &&
                pendingObstacle.object==contact.obstacle && TarCom==pendingObstacle.object && pendingObstacle.live()) {
                auto* blocker=contact.obstacle;
                if (blocker->IsActive && !blocker->IsInLimbo && blocker->Strength>0)
                    contact.SnapToObstacle(blocker->Get_Coord(),contactSnap);
            }
			if (GameExtensions::Battle::Enabled(YR_B_PATH_RESULT) || GameExtensions::Battle::Enabled(YR_B_TRAIL_PLAN)) {
				using namespace GameExtensions::Battle;
				const Coord start=PositionCoord;
				PositionCoord=coord;
				auto e=Native(YR_B_PATH_RESULT,int(contact.pierced),Firing_Owner(),Payback,TarCom);
				e.kind=YR_B_PROJECTILE;
				e.instance=ID;
				e.type_index=Class->Fetch_ID();
				e.position={coord.X,coord.Y,coord.Z};
				e.data.path={{start.X,start.Y,start.Z},{TargetCoords.X,TargetCoords.Y,TargetCoords.Z},
					Velocity.X,Velocity.Y,Velocity.Z,Range,Strength,MaxSpeed,int(impact),forced,contact.exhausted};
				const YR::Common::Combat::Engine::Identity pathResultIdentity(this);
				Reduce(e);
				if (!pathResultIdentity.Matches(this) || !IsActive || IsInLimbo) return;
				if (Enabled(YR_B_TRAIL_PLAN)) {
					// The committed segment already includes this frame's movement,
					// steering and collision clipping. Never add velocity twice.
					TrailStep(YR_B_PROJECTILE,ID,e.type_index,nullptr,Firing_Owner(),e.data.path.source,e.position,false,false,deferredDrop || segment.Rebased());
					if (!pathResultIdentity.Matches(this) || !IsActive || IsInLimbo) return;
				}
			} else
#endif
				PositionCoord = coord;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            if (Flow.beamUntil && segment.Managed() && !forced && !collided && impact==IMPACT_NONE)
                GameExtensions::Beams::MoveProjectile(*this,ShotMuzzle(*this));
			if (contact.ContinueFlight(segment.Managed())) break;
#endif
			if (!forced) {
				Coord cur_coord = PositionCoord;
				forced = Is_Forced_To_Explode(cur_coord);
				PositionCoord = cur_coord;
			}
			if (forced && HeightAGL < 0) {
				HeightAGL = 0;
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const auto fuse = YR::ECS::ProjectileFuse::Evaluate(segment.Final() || contact.exhausted,
				Is_Homing() || Class->IsFueled,forced,Class->IsDropping,
				[&] { return Fuse.Fuse_Checkup(coord); },
				[&] { return Payback && Payback->Techno_Type_Class()->JumpJet; });
			if (!fuse.detonate) {
				fuse.Decay(Class->IsDegenerate,Strength);
				break;
			}
			if (TarCom && YR::ECS::ImpactAim::Read(*Class,ImpactClipped).Snap(coord,fuse.result,collided,
				[&] { return TarCom->As_Coord(); },[&] { return Velocity.Speed(); })) {
				PositionCoord = TarCom->Center_Coord();
			}
			{
				const auto &impact = Warhead->Impact;
				const bool nuke = *Warhead == "NUKE";
				if ((impact.Flash || impact.PreAnim || nuke) && HeightAGL < 0) HeightAGL = 0;
				if (impact.Flash) {
					AresPowers::FlashIndex = MissileIndex;
					FUN_0053AB70();
					NukeFlash::Duration = impact.Flash;
				}
				if (nuke) RadarEventClass::Create(RADAREVENT_SUPERWEAPON_ACTIVATED, PositionCell);
				const auto* pre = DelayedImpact::Animation(impact,nuke,[]() -> const AnimTypeClass* {
					const auto index = AnimTypeClass::From_Name("NUKEBALL");
					return index == ANIM_NONE ? nullptr : AnimTypes[index];
				});
				if (pre) {
					const YR::Common::Combat::Engine::Identity before(this);
					auto* anim = new AnimClass(pre,PositionCoord,0,1,ShapeFlags_Type(0x2600),Get_Explosion_Z(PositionCoord));
					if (!before.Matches(this) || !IsActive || IsInLimbo) return;
					// Subscribe before the invoker event, which can detach the animation.
					NextAnim = anim;
					SpawnNextAnim = true;
					if (anim) GameExtensions::Battle::BindInvoker(*anim,Payback,Firing_Owner());
					if (!before.Matches(this) || !IsActive || IsInLimbo) return;
					break;
				}
			}
			GameExtensions::B3::EndFlight<YR::Common::Combat::Engine::Identity>(*this,forced);
			return;
#else
			FuseResultType fuse = (Is_Homing() || Class->IsFueled) ? Fuse.Fuse_Checkup(coord) : FUSE_WAIT;
			if (Payback != NULL && Payback->Techno_Type_Class()->JumpJet && fuse == FUSE_EXPLODE_FAR) {
				fuse = FUSE_EXPLODE_CLOSE;
			}
			if (!forced && (Class->IsDropping || fuse == FUSE_WAIT)) {
				if (Class->IsDegenerate && Strength > 5) {
					Strength--;
				}
			} else {
				if (TarCom != NULL) {
					if ((fuse == FUSE_EXPLODE_CLOSE || collided) && !Class->IsInaccurate
						&& !Class->IsAirburst
					) {
						Coord midpoint = coord;
						Coord target_coord = TarCom->As_Coord();
						midpoint.Z = (midpoint.Z + target_coord.Z) / 2;
						int target_distance = midpoint.Distance_To(target_coord);
						if (collided) {
							target_distance /= 3;
						}
						if (fuse == FUSE_EXPLODE_CLOSE || target_distance <= MAX(CELL_LEPTON / 2, Velocity.Speed() * 2)) {
							PositionCoord = TarCom->Center_Coord();
						}
					}
				}
				if (*Warhead == "NUKE") {
					if (HeightAGL < 0) {
						HeightAGL = 0;
					}
					FUN_0053AB70();
					RadarEventClass::Create(RADAREVENT_SUPERWEAPON_ACTIVATED, PositionCell);
					AnimType anim = AnimTypeClass::From_Name("NUKEBALL");
					if (anim != ANIM_NONE) {
						AnimTypeClass * anim_type = AnimTypes[anim];
						if (anim_type != NULL) {
							NextAnim = new AnimClass(anim_type, PositionCoord, 0, 1, ShapeFlags_Type(0x2600), Get_Explosion_Z(PositionCoord));
							SpawnNextAnim = true;
							AnimPtrTracker.Add(this);
							break;
						}
					}
				}
				Bullet_Explodes(forced);
				Delete_Me();
			}
#endif
			break;
		}
	}
	LastMapCoords = coord.As_Cell();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    UpdateBulletFacing(*this);
#endif
}

// FUNCTION: GAMEMD 0x00468000
int BulletClass::Shape_Number(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Ares 3.0p1 BulletClass_GetAnimFrame: native sequences own the
	// entire SHP. Only a rotating strip uses the global animation clock.
	if (Class->AnimLow || Class->AnimHigh) return AnimFrame;
	if (Class->NoRotate) return 0;

	const auto facing = BulletFacing(*this);
	const double angle = fastmath::atan2(-facing.Y, facing.X);
	// The order matters at strip boundaries. Ares truncates the angle in
	// 65535 units before subtracting it from a quarter turn. DirType's
	// general radian constructor subtracts first and uses a different scale.
	DirType dir;
	dir.Raw = static_cast<unsigned short>(0x3fff - static_cast<int>(angle * (65535.0 / (2.0 * M_PI))));
	const int strip = TechnoClass::BodyShape[dir.As_Dir32()];
	const int length = Class->AnimLength;
	if (length <= 1) return strip;
	const int rate = Class->AnimRate ? Class->AnimRate : 1;
	return strip * length + (::Frame / rate) % length;
#else
	int shapenum = 0;

	if (!Class->NoRotate) {
		shapenum = TechnoClass::BodyShape[DirType(fastmath::atan2(-Velocity.Y, Velocity.X)).As_Dir32()];
	}

	if (Class->AnimLow || Class->AnimHigh) {
		shapenum = AnimFrame;
	}

	return(shapenum);
#endif
}

// FUNCTION: GAMEMD 0x00468090
void BulletClass::Draw_It(Point2D const & inputPoint, Rect const & cliprect) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Class || !Scen || !TacticalMap || !LogicalSurface) return;
#endif
	Point2D point=inputPoint;
	if (Scen->Special.IsFogOfWar && Map.Is_Fogged(Get_Coord())) return;

	if (Class->IsInvisible) return;

	if (SpawnNextAnim) return;

	if (Class->IsVoxel) {
		Matrix3D matrix(true);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        const auto facing=BulletFacing(*this);
        matrix.Rotate_Z(facing.Get_Yaw().As_Radian32());
        matrix.Rotate_Y(-facing.Get_Pitch().As_Radian32());
#else
		matrix.Rotate_Z(Velocity.Get_Yaw().As_Radian32());
		matrix.Rotate_Y(-Velocity.Get_Pitch().As_Radian32());
#endif
		Draw_Voxel(Class->Voxel, Get_Isometric_View_Matrix() * matrix, point, cliprect, 0, SHAPE_ALPHA, NORMAL_LIGHT);

	} else {
		ShapeSet const * shapeptr = (ShapeSet const *)Get_Image_Data();
		if (shapeptr == NULL) return;

		int shapenum = Shape_Number();
        int shiftZ=0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExtensions::Battle::Enabled(YR_B_DRAW)) {
			shapenum=GameExtensions::Battle::Scene(YR_B_DRAW,YR_B_PROJECTILE,ID,Class->Fetch_ID(),
				{point.X,point.Y,0},{shapenum,0,InheritedColor},shapenum,0,shapeptr->Get_Count()-1);
			if (!YR::Display::EffectCurrent(this)) return;
		}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        ConvertClass* selectedPalette=nullptr;
        GameExtensions::Battle::ScaleScope bScale;
        if (GameExtensions::Battle::Enabled(YR_B_SPRITE)) {
            const auto r=GameExtensions::Battle::Sprite(YR_B_PROJECTILE,ID,Class->Fetch_ID(),
                shapenum,point.X,point.Y,NORMAL_LIGHT,Firing_Owner(),Payback);
            if (r.value<0 || !YR::Display::EffectCurrent(this)) return;
            const int image=int(r.vz)-1;
            auto* replacement=unsigned(image)<unsigned(BulletTypes.Count()) && BulletTypes[image] ?
                static_cast<const ShapeSet*>(BulletTypes[image]->Get_Image_Data()) : nullptr;
            if (replacement && r.value<replacement->Get_Count()) shapeptr=replacement;
            if (r.value<shapeptr->Get_Count()) shapenum=r.value;
            selectedPalette=GameExtensions::Battle::SpritePalette(r,nullptr);
            bScale.set(shapeptr,int(r.vx));
            point.X+=r.dx; point.Y+=r.dy;
        }
        if (GameExtensions::Battle::Enabled(YR_B_BEAM)) {
            shiftZ=GameExtensions::Battle::Scene(YR_B_BEAM,YR_B_PROJECTILE,ID,Class->Fetch_ID(),
                {point.X,point.Y,0},{shapenum},0,-4096,4096);
            if (!YR::Display::EffectCurrent(this)) return;
        }
        if (shapenum < 0 || shapenum >= shapeptr->Get_Count()) return;
#endif

#if defined(YR_X64_DX11)
		if (Class->IsShadow && NormalDrawer) {
			const auto at = YR::ECS::SpatialPosition::Read(*this);
			const auto plane = YR::ECS::EffectAltitude::Projectile(at, Map.Get_Height_GL(at.point),
				[&] { return Map[at.point].IsUnderBridge; });
			if (plane.relative > 0) {
				YR::ECS::ActorPassScope shadow(YR::ECS::ActorPass::Shadow);
				const auto shadowpoint = point + Point2D(0, TacticalMap->Z_Lepton_To_Pixel(plane.relative));
				Draw_Shape(*LogicalSurface, *NormalDrawer, shapeptr, shapenum, shadowpoint, cliprect,
					ShapeFlags_Type(SHAPE_DARKEN|SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ZGRAD), 0,
					-10 - TacticalMap->Z_Lepton_To_Pixel(plane.base));
			}
		}
#else
		int height_agl = HeightAGL;
		int height_gl = Map.Get_Height_GL(Get_Coord());

		if (!IsOnBridge && Map[Get_Coord()].IsUnderBridge && height_agl >= BRIDGE_LEPTON_HEIGHT) {
			height_agl -= BRIDGE_LEPTON_HEIGHT;
			height_gl += BRIDGE_LEPTON_HEIGHT;
		}

		if (height_agl > 0 && Class->IsShadow) {
			Point2D shadowpoint = point + Point2D(0, TacticalMap->Z_Lepton_To_Pixel(height_agl));
			Draw_Shape(*LogicalSurface, *NormalDrawer, shapeptr, shapenum, shadowpoint, cliprect, ShapeFlags_Type(SHAPE_DARKEN|SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ZGRAD), 0, -10 - TacticalMap->Z_Lepton_To_Pixel(height_gl));
		}
#endif

		ConvertClass * drawer = NormalDrawer;
		if (Class->IsAnimPalette) {
			drawer = AnimDrawer;
		} else if (Class->FirersPalette) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const int scheme = InheritedColor == -1 && PlayerPtr ? PlayerPtr->Scheme : InheritedColor;
			if (unsigned(scheme) < unsigned(ColorSchemes.Count()) && ColorSchemes[scheme] &&
				ColorSchemes[scheme]->Converter) drawer = ColorSchemes[scheme]->Converter;
#else
			if (InheritedColor != -1) {
				drawer = ColorSchemes[InheritedColor]->Converter;
			} else {
				drawer = ColorSchemes[PlayerPtr->Scheme]->Converter;
			}
#endif
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->CustomPalette[0]) drawer = AresUI::Palette(Class->CustomPalette, drawer);
		if (selectedPalette) drawer=selectedPalette;
		if (GameExtensions::Battle::Enabled(YR_B_PALETTE)) {
			const int choice=GameExtensions::Battle::Scene(YR_B_PALETTE,YR_B_PROJECTILE,ID,Class->Fetch_ID(),
				{point.X,point.Y,0},{shapenum,0,InheritedColor},-1,0,ColorSchemes.Count()-1);
			if (!YR::Display::EffectCurrent(this)) return;
			if (unsigned(choice)<unsigned(ColorSchemes.Count()) && ColorSchemes[choice] && ColorSchemes[choice]->Converter)
				drawer=ColorSchemes[choice]->Converter;
		}
		if (!drawer) return;
#endif
		Draw_Shape(*LogicalSurface, *drawer, shapeptr, shapenum, point, cliprect, ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ALPHA|SHAPE_ZGRAD), 0, shiftZ - 30 - TacticalMap->Z_Lepton_To_Pixel(Height));
	}
}

// FUNCTION: GAMEMD 0x00468430
void BulletClass::LoseTarget(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Flow.lost=true;
	if (Class && GameExtensions::Battle::Enabled(YR_B_LOST))
		ProjectileEvent(YR_B_LOST,ID,Class,Firing_Owner(),Payback,TarCom,
			PositionCoord,TargetCoords,Velocity,WeaponType,Warhead,Strength,MaxSpeed);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Do not sample a hidden target to choose a new aim point on lock loss.
	Cell cell = GameExtensions::Sea::unified && TarCom->Fetch_RTTI()==RTTI_UNIT &&
		GameExtensions::Sea::Submerged(*static_cast<const TechnoClass*>(TarCom))
		? TargetCoords.As_Cell() : TarCom->Center_Coord().As_Cell();
#else
	Cell cell = TarCom->Center_Coord();
#endif
	if (!ScenarioInit && !TarCom->In_Air() && cell != CELL_NONE) {
		TarCom = &Map[cell];
	} else {
		TarCom = NULL;
	}
}

// FUNCTION: GAMEMD 0x004684E0
void BulletClass::Detach(AbstractClass const * target, bool all)
{
	BASECLASS::Detach(target, all);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (all && Payback == target && !YR::Game::PassengerLimbo::Boarding(target)) {
		// Resolve once on final detach, never on boarding or a temporary cloak.
		// A capture in flight must not overwrite the launch-time fallback.
		if (FiringOwnerSlot == -1 && Payback) {
			if (LaunchOwnerSlot>=0) {
				FiringOwnerSlot=LaunchOwnerSlot;
				FiringOwnerID=LaunchOwnerID;
			} else if (Payback->House) {
				FiringOwnerSlot=Payback->House->HeapID;
				FiringOwnerID=Payback->House->Fetch_ID();
			}
		}
#else
	if (Payback == target) {
#endif
		Payback = NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ReturnMode=0;
#endif
	}
	if (TarCom == target) {
		LoseTarget();
	}
	if (Class == target) {
		Class = NULL;
	}
	if (WeaponType == target) {
		WeaponType = NULL;
	}
	if (NextAnim == target) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (NextAnim && Warhead) {
			YR::ECS::DelayedImpact::Detach(ImpactClipped,Warhead->Impact.Moves,
				[&] { return NextAnim->Get_Coord(); },
				[](const Coord& point) { return Map.In_Radar(point); },
				[&](const Coord& point) {
					PositionCoord = point;
					Assign_Target(&Map[point]);
				});
		}
#endif
		NextAnim = NULL;
	}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	if (all && target->Fetch_RTTI() == RTTI_BULLET) {
		BulletClass * bullet = (BulletClass *)target;
		if (bullet->Class->Scalable) {
			for (int i = 0; i < ScalableBullets.Count(); i++) {
				if (bullet == ScalableBullets[i]) {
					ScalableBullets.Delete(bullet);
					return;
				}
			}
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x00468670
bool BulletClass::Unlimbo(Coord const & coord, TVelocity3D<double> const & velocity)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	using YR::ECS::EntryGeometry;
	if (!Class || !TarCom || !BeginTravel(*this)) return false;
#endif
    if (BASECLASS::Unlimbo(coord)) {
        Velocity = velocity;
		SourceCoords = coord;
		LastMapCoords = SourceCoords.As_Cell();
		Map.Remove(this);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        Coord tcoord = TarCom->As_Coord();
        YR_BPointV1 point;
        if (GameExtensions::Battle::PointDestination(*this,point)) tcoord=Coord(point.x,point.y,point.z);
        else if ((Class->TrajectoryFlags&YR_SHOT_GROUND_FOOT) && TarCom->Is_Foot()) {
            // Mix resolves a moving target to its ground cell once, before aiming.
            // Never replace an explicit point, building or already selected cell.
            const Cell cell=As_Foot(TarCom)->Get_Coord().As_Cell();
            if (Map.Is_Valid(cell)) {
                Assign_Target(&Map[cell]);
                tcoord=TarCom->As_Coord();
            }
        }
        // Snapshot the initial destination before flight and collision
        // callbacks can retarget the child. Emit only on successful placement.
        const Coord arcTarget=tcoord;
#else
		Coord tcoord = TarCom->As_Coord();
#endif
		TargetCoords = tcoord;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        Flow.attenuationRange=WeaponType ? AdjustShotRange(*this,WeaponType->Range) : 0;
        if (Class->TrajectoryFlags&YR_SHOT_THROUGH) {
            const int distance=Class->TrajectoryDistance;
            Flow.trajectoryDistance=distance<0 ? -AdjustShotRange(*this,-distance) : AdjustShotRange(*this,distance);
            Flow.levelMatch=LaunchLevel(Payback,coord.Z)==LaunchLevel(As_Object(TarCom),tcoord.Z);
        }
		bool managedLaunch=false;
		if (GameExtensions::Battle::Enabled(YR_B_INITIAL)) {
            if (Class->TrajectoryFlags&YR_SHOT_CUSTOM) {
                if (!Flow.dispersed) {
                    Flow.shotSlot=Payback && Flow.muzzle ? (std::max)(0,Payback->BurstIndex) : 0;
                    Flow.shotCount=WeaponType ? (std::max)(1,WeaponType->Burst) : 1;
                    Flow.mirrorSide=(Flow.shotSlot&1)!=0;
                }
                if (Class->TrajectoryFlags&YR_SHOT_SCATTER) {
                    const auto delta=LaunchScatter(*this,tcoord);
                    Flow.trajectoryX=delta.X;Flow.trajectoryY=delta.Y;
                }
            }
			const auto proposed=BombardAim(*this,tcoord);
            if (Flow.dropTarget) {
                managedLaunch=true;
                Velocity.X=Velocity.Y=Velocity.Z=0.;
            } else {
                const ShotScope scope(*this);
                // Coord_Fixup lifts a ground-level muzzle to floor + 1.
                // INITIAL, CREATE and the first physical PATH must agree,
                // or straight lead rejects the held sample as a deflection.
                const Coord origin=(Class->TrajectoryFlags&YR_SHOT_PHYSICAL) ? PositionCoord : coord;
				const auto r=ProjectileEvent(YR_B_INITIAL,ID,Class,Firing_Owner(),Payback,TarCom,
					origin,proposed,Velocity,WeaponType,Warhead,Strength,MaxSpeed);
				const auto motion = YR::ECS::EntryMotion::Resolve(r.value,[&] {
					Coord start;
					if (!FlightPoint(r,start)) return false;
					// SourceCoords is still the original muzzle for later path events.
					PositionCoord = start;
					LastMapCoords = start.As_Cell();
					TurningArt(*this);
					return true;
				});
				managedLaunch = motion.managed;
                if (managedLaunch) SourceCoords=origin;
				if (motion.useVelocity) {
					TargetCoords=tcoord=proposed;
					Velocity.X=r.vx; Velocity.Y=r.vy; Velocity.Z=r.vz;
				}
            }
		}
#else
        constexpr bool managedLaunch=false;
#endif

        if (!managedLaunch && Class->FlakScatter && Class->IsInvisible) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const float distance = EntryGeometry::Distance(coord,tcoord);
			int scatter = 0;
			const int range = WeaponType ? int(WeaponType->Range) : 0;
			if (!GameExtensions::Battle::Dispersion(*this,distance,range,scatter)) {
				scatter = EntryGeometry::Scatter(Rule->BallisticScatter,distance,range,
					[](int low, int high) { return Random_Pick(low,high); });
			}
			if (GameExtensions::Battle::Enabled(YR_B_SCATTER))
				scatter=GameExtensions::Battle::Scene(YR_B_SCATTER,YR_B_PROJECTILE,ID,Class->Fetch_ID(),
					{coord.X,coord.Y,coord.Z},{int(distance)},scatter,0,32767);
#else
			TPoint3D<float> delta;
			delta.X = coord.X - tcoord.X;
			delta.Y = tcoord.Y - coord.Y;
			float vertical = coord.Z - tcoord.Z;
			delta.Z = vertical;
			float distance = delta.Length();
			int scatter = Random_Pick(0, Rule->BallisticScatter * 2);
			scatter *= (int)distance;
			scatter /= WeaponType->Range;
#endif
			double scatter_angle = Random_Double(0.0, M_PI * 2.0);
			tcoord = Move_Coord(tcoord, DirType(scatter_angle), scatter);
		}

		if (!managedLaunch && Class->IsInvisible) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			HouseClass* house = Firing_Owner();
			if (!AntiUndergroundShot && ClipRay(*this,coord,tcoord,true)) {
				Assign_Target(&Map[tcoord]);
				TargetCoords=tcoord;
			}
			Coord firestorm_coord = Class->IsIgnoresFirestorm ? COORD_NONE : Map.Firestorm_On_Path(coord, tcoord, house);
#else
			HouseClass * house = Payback != NULL ? Payback->House : NULL;
			Coord firestorm_coord = Map.Firestorm_On_Path(coord, tcoord, house);
#endif
			if (firestorm_coord != COORD_NONE) {
				firestorm_coord.Z = Map.Get_Height_GL(firestorm_coord);
				PositionCoord = firestorm_coord;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				RetireTravel(*this);
				AresFirestorm::Impact(firestorm_coord);
				// Let the creator release this projectile without arming or detonating it.
				return false;
#endif
			} else {
				CellClass * obstacle =
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					AntiUndergroundShot ? nullptr :
#endif
					TrajectoryHelper::FindFirstObstacle(coord, tcoord, Class, house);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// Publish the possible impact for the callback. An unobstructed
				// shot only needs the final spatial write below.
				if (obstacle) PositionCoord = obstacle->Center_Coord();
				if (obstacle && GameExtensions::Battle::Enabled(YR_B_OBSTACLE)) {
					auto e=GameExtensions::Battle::Native(YR_B_OBSTACLE,1,house,Payback,obstacle->Cell_Building());
					e.instance=ID;
					e.kind=YR_B_PROJECTILE;
					e.type_index=Class->Fetch_ID();
					e.position={PositionCoord.X,PositionCoord.Y,PositionCoord.Z};
					e.data.path.source={coord.X,coord.Y,coord.Z};
					e.data.path.destination={tcoord.X,tcoord.Y,tcoord.Z};
					e.data.path.impact=int(obstacle->Land);
					const int hit=GameExtensions::Battle::Reduce(e,0,2);
					if (!hit) obstacle=nullptr;
					else if (hit==2) {
						Assign_Target(obstacle);
						TargetCoords=tcoord=PositionCoord;
					}
				}
				// A provider may reject the cell or pin the impact to it.
				// Resolve its current occupant only after the callback.
				auto* building = obstacle && Class->SubjectToBuildings ? obstacle->Cell_Building() : nullptr;
				if (building) {
					Assign_Target(building);
					TargetCoords = tcoord = PositionCoord;
				} else {
					PositionCoord = tcoord;
				}
#else
				if (obstacle != NULL) {
					PositionCoord = obstacle->Center_Coord();
				} else {
					PositionCoord = tcoord;
				}
				// The target position replaces the obstacle position.
				PositionCoord = tcoord;
#endif
				MaxSpeed = 0;
				Velocity.Set_Speed(0);
			}
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        if (managedLaunch && (Class->TrajectoryFlags&YR_SHOT_CUSTOM) && !(Class->TrajectoryFlags&YR_SHOT_PHYSICAL)) {
            if (!Flow.dispersed && !Flow.mountID) CaptureShotMuzzle(*this);
            if (WeaponType && WeaponType->IsLaser && WeaponType->LaserDuration>0)
                Flow.beamUntil=int((std::min)(int64_t(INT_MAX),int64_t(Frame)+WeaponType->LaserDuration));
        }
#endif
		Fuse.Arm_Fuse(PositionCoord, tcoord, As_Aircraft(TarCom) != NULL ? 0 : Class->Arming);
		if (!managedLaunch && Is_Homing()) {
			Velocity.Set_Speed(1);
		}
		if (IsActive) {
			Map.Submit(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!Parachute && !IsFalling && HeightAGL>0 && GameExtensions::Battle::Enabled(YR_B_CHUTE)) {
				const auto index=ProjectileEvent(YR_B_CHUTE,ID,Class,Firing_Owner(),Payback,TarCom,
					PositionCoord,TargetCoords,Velocity,WeaponType,Warhead,Strength,MaxSpeed).value;
				auto* type=unsigned(index)<unsigned(AnimTypes.Count()) ? AnimTypes[index] : nullptr;
				if (index==YR_B_CHUTE_NO_ART) {
					IsFalling=true;
					Riser=Coord(0,0,0);
				} else if (type && (type->End>=0 || type->Get_Image_Data())) {
					auto* chute=new AnimClass(type,PositionCoord,0,1,ShapeFlags_Type(0x600));
					if (chute && !chute->IsInLimbo) {
						chute->Owner=Firing_Owner();
						if (type->ShouldUseCellDrawer) {
							const int scheme=chute->Owner ? chute->Owner->Scheme :
								GameExtensions::Phase3Rules::DefaultAnimScheme();
							if (unsigned(scheme)<unsigned(ColorSchemes.Count()) && ColorSchemes[scheme])
								chute->LightConvert=ColorSchemes[scheme]->Converter;
						}
						Parachute=chute;
						chute->Attach_To(this);
						IsFalling=true;
						Riser=Coord(0,0,0);
					} else if (chute) chute->Delete_Me();
				}
			}
            UpdateBulletFacing(*this,true);
			if (GameExtensions::Battle::Enabled(YR_B_CREATE)) {
                const ShotScope scope(*this);
				ProjectileEvent(YR_B_CREATE,ID,Class,Firing_Owner(),Payback,TarCom,
					PositionCoord,TargetCoords,Velocity,WeaponType,Warhead,Strength,MaxSpeed);
            }
#endif
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (WeaponType) GameExtensions::Beams::SecondaryArc(*this,arcTarget);
#endif
		return(true);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    RetireTravel(*this);
#endif
    return(false);
}

// FUNCTION: GAMEMD 0x00468B90
LayerType BulletClass::In_Which_Layer(void) const
{
	return(Class->Flat ? LAYER_SURFACE : LAYER_AIR);
}

// FUNCTION: GAMEMD 0x00468BB0
bool BulletClass::Is_Forced_To_Explode(Coord & coord) const
{
	coord = PositionCoord;
	CellClass * cell = &Map[coord];

	if ((Class->SubjectToCliffs || Class->SubjectToWalls)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& !AntiUndergroundShot
#endif
	) {
		CellClass * source = &Map[SourceCoords];
		CellClass * target = &Map[TargetCoords];
		CellClass * current = &Map[LastMapCoords];
		HouseClass * owner = (HouseClass *)Payback;
		if (Payback != NULL) {
			owner = Payback->House;
		}
		if (TrajectoryHelper::GetObstacle(source, target, current, coord, Class, owner)) {
			return(true);
		}
	}

	if (HeightAGL <= -LEVEL_LEPTON_H * 4
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& !AntiUndergroundShot
#endif
	) {
		return(true);
	}

	if (TarCom != NULL && Class->FlakScatter
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& !AntiUndergroundShot
#endif
	) {
		Coord pos = PositionCoord;
		if (pos.Z < TarCom->As_Coord().Z && HeightAGL < 0) {
			return(true);
		}
	}

	if (Class->Level && cell->On_Ground()
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& !AntiUndergroundShot
#endif
	) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		using namespace GameExtensions::Battle;
		if (!Enabled(YR_B_OBSTACLE)) return(true);
		auto e=Native(YR_B_OBSTACLE,1,Firing_Owner(),Payback,nullptr);
		e.kind=YR_B_LEVEL_GROUND;
		e.instance=ID;
		e.type_index=Class->Fetch_ID();
		e.position={coord.X,coord.Y,coord.Z};
		e.data.path.impact=int(cell->Land);
		if (Reduce(e,0,1)) return(true);
		// The veto applies only to Level. Keep the proximity check below.
#else
		return(true);
#endif
	}

	if (Class->IsAntiAircraft && TarCom != NULL && TarCom->In_Air() && Distance(TarCom) < 128) {
		return(true);
	}

	return(false);
}

static inline int Coord_Dist(Coord const & a, Coord const & b)
{
	return(Coord(a - b).Length());
}

// FUNCTION: GAMEMD 0x00468D80
void BulletClass::Bullet_Explodes(bool forced)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (Flow.beamUntil) {
        GameExtensions::Beams::StopProjectile(ID);
        Flow.beamUntil=0;
    }
	if (Terminal_Flight_Rules()) return;
	if (Parachute) {
		Parachute->RemainingIterations=0;
		Parachute=nullptr;
	}
#endif
	Coord coord = PositionCoord;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto aim = YR::ECS::ImpactAim::Read(*Class,ImpactClipped);
	if (TarCom) aim.NearCenter(coord,[&] { return TarCom->Center_Coord(); });
	if (aim.accurate && aim.AdjustAllowed(Warhead->IsEMEffect)) {
		YR::ECS::ImpactAim::RestoreFuse(coord,forced,Class->IsArcing,Is_Homing(),[&] { return Fuse.Fuse_Target(); });
		if (TarCom) {
			const bool air = TarCom->In_Air() && static_cast<ObjectClass*>(TarCom)->In_Which_Layer() != LAYER_GROUND;
			if (aim.InReach(air,Distance(TarCom))) {
				if (air) {
					coord = static_cast<TechnoClass*>(TarCom)->Target_Coord();
				} else {
					coord = TarCom->As_Coord();
					if (TarCom->Fetch_RTTI() == RTTI_BUILDING) {
						const auto& offset = static_cast<BuildingClass*>(TarCom)->Class->TargetCoordOffset;
						if (offset.X || offset.Y || offset.Z) coord = static_cast<ObjectClass*>(TarCom)->Target_Coord();
					}
				}
			}
		}
	}
    if (GameExtensions::Battle::Enabled(YR_B_TERMINAL)) {
        const auto r=ProjectileEvent(YR_B_TERMINAL,ID,Class,Firing_Owner(),Payback,TarCom,
            coord,TargetCoords,Velocity,WeaponType,Warhead,Strength,MaxSpeed);
        if (!YR::ECS::ImpactAim::ApplyTerminal(r,coord,Strength,FlightPoint)) return;
    }
	if (!Class->IsAirburst && !Class->Splits) {
#else
	TechnoClass * target = NULL;
	if (TarCom != NULL && TarCom->In_Air()) {
		target = (TechnoClass *)TarCom;
	}

	if (!Class->IsInaccurate) {
		if (TarCom != NULL) {
			if (Coord_Dist(coord, TarCom->Center_Coord()) < 32
				&& !Class->IsAirburst && !Class->IsInaccurate
			) {
				coord = TarCom->Center_Coord();
			}
		}

		if (!Warhead->IsEMEffect && !Class->IsAirburst) {
			if (!forced && !Class->IsArcing && !Is_Homing() && Fuse.Fuse_Target() != COORD_NONE) {
				coord = Fuse.Fuse_Target();
			}

			if (target != NULL && target->In_Which_Layer() != LAYER_GROUND) {
				if (Distance(TarCom) < 128) {
					coord = target->Target_Coord();
				}
			} else if (TarCom != NULL && Distance(TarCom) < 42) {
				coord = TarCom->As_Coord();
				if (TarCom->Fetch_RTTI() == RTTI_BUILDING) {
					Point3D const & offset = ((BuildingClass *)TarCom)->Class->TargetCoordOffset;
					if (offset.X != 0 || offset.Y != 0 || offset.Z != 0) {
						coord = ((ObjectClass *)TarCom)->Target_Coord();
					}
				}
			}
		}
	}

	if (!Class->IsAirburst) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const YR::Common::Combat::Engine::Identity cluster(this);
		const bool launched = !IsInLimbo;
		YR::ECS::ClusterBurst::Fire(coord,[&] { return Class->Cluster; },
			[&](const Coord& at) {
				Detonate(at);
				return cluster.Matches(this) && IsActive && Class && (!launched || !IsInLimbo);
			},
			[&](const Coord& origin, int index) {
				using namespace GameExtensions::Battle;
				const int bounds = Enabled(YR_B_CLUSTER_RANGE)
					? Scene(YR_B_CLUSTER_RANGE,YR_B_PROJECTILE,ID,Class->Fetch_ID(),
						{origin.X,origin.Y,origin.Z},{index},-1,0,0x7fff7fff) : -1;
				const int radius = YR::ECS::ClusterBurst::Radius(bounds,
					[](int lo,int hi) { return Random_Pick(lo,hi); },
					[&](int spread) {
						return Enabled(YR_B_CLUSTER) ? Scene(YR_B_CLUSTER,YR_B_PROJECTILE,ID,Class->Fetch_ID(),
							{origin.X,origin.Y,origin.Z},{index},spread,0,32767) : spread;
					});
				return Coord_Scatter(origin,radius);
			});
#else
		Coord newcoord = coord;
		for (int i = 0; i < Class->Cluster; i++) {
			Detonate(coord);
			if (!IsActive) break;
			int spread = Random_Pick(CELL_LEPTON,CELL_LEPTON*2);
			coord = Coord_Scatter(newcoord,spread);
		}
#endif
	} else {
		Detonate(coord);
	}
}

// FUNCTION: GAMEMD 0x004690B0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
int GameExtensions::Directional::Bearing(double dx,double dy,bool inviso)
{
	if ((!dx && !dy) || !std::isfinite(dx) || !std::isfinite(dy)) return -1;
	// Mix DetonateLogics + YRpp-Mix DirStruct(double). Only the service
	// boundary reverses the flight direction to its incoming bearing.
	const double rad=inviso ? fastmath::atan2(dy,dx) : -fastmath::atan2(dy,dx);
	const int dir=static_cast<int>(rad/(-2.*M_PI/65536.));
	return (dir+16384+32768)&65535;
}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b_impacts.inc"
// Bind only the successful LimboLaunch projectile. Normal detachment
// clears Payback on all other shots, including any older shot in flight.
bool BulletClass::Carry_Launcher(TechnoClass& source)
{
	if (ReturnMode || !Warhead || !Warhead->UnlimboDetonate || Warhead->Parasite ||
		!WeaponType || !WeaponType->LimboLaunch || !source.Is_Foot() || source.IsInLimbo ||
		Payback!=&source || source.Transporter || source.IsInTransport || !source.House) return false;
	using YR::Common::Combat::Engine::Identity;
	const Identity launcher(&source),shot(this);
	const bool selected=source.IsSelected && Warhead->ReturnKeepSelected && source.House->Is_Player_Control();
	const unsigned char mode=1 | (Warhead->ReturnExact ? 2 : 0) | (Warhead->ReturnKeepTarget ? 4 : 0);
	if (!source.Limbo() || !launcher.Matches(&source) || !shot.Matches(this)) return false;
	Payback=&source;
	ReturnMode=mode;
	source.ShouldBeReselectOnUnlimbo=selected;
	return true;
}
void BulletClass::Return_Launcher(Coord const& impact)
{
	const auto mode=ReturnMode;
	ReturnMode=0; // consume before any callback can reenter
	if (!mode) return;
	auto* unit=As_Foot(Payback);
	if (!unit || !unit->IsActive || !unit->IsInLimbo || unit->Transporter || unit->IsInTransport ||
		unit->Strength<=0 || !unit->TClass || !unit->House) return;
	using YR::Common::Combat::Engine::Identity;
	const Identity launcher(unit),shot(this);
	const bool exact=(mode&2)!=0;
	const bool keep=(mode&4)!=0;
	const bool select=unit->ShouldBeReselectOnUnlimbo;
	unit->ShouldBeReselectOnUnlimbo=false;
	auto* target=As_Foot(TarCom);
	const bool air=target && target->In_Air();
	auto loc=impact;
	auto cell=impact.As_Cell();
	bool ok=false;
	if (Map.In_Radar(cell)) {
		if (!exact) {
			auto landing=Map.Nearby_Location(cell,unit->TClass->Speed,-1,unit->TClass->MZone,
				false,Point2D(1,1),true,false,false,true,CELL_NONE,false,false);
			if (landing!=CELL_NONE && Map.In_Radar(landing)) cell=landing;
		}
		auto& tile=Map[cell];
		unit->IsOnBridge=tile.IsBridgeTraversable;
		if (!exact) {
			loc=tile.Center_Coord();
			if (unit->IsOnBridge) loc.Z+=BRIDGE_LEPTON_HEIGHT;
			if (air) loc.Z=impact.Z;
		}
		if (exact) ++ScenarioInit;
		ok=unit->Unlimbo(loc,unit->PrimaryFacing.Current().As_Dir256());
		if (exact) --ScenarioInit;
	}
	if (!launcher.Matches(unit)) return;
	if (!ok) {
		unit->IsOnBridge=false;
		unit->PositionCoord=loc;
		if (Rule && Rule->C4Warhead) {
			int damage=unit->Strength;
			unit->Take_Damage(damage,0,Rule->C4Warhead,nullptr,true,false,unit->House);
		} else unit->Delete_Me();
		return;
	}
	if (air) unit->IsFalling=true;
	AbstractClass* aim=nullptr;
	if (keep && shot.Matches(this)) aim=TarCom;
	unit->Assign_Target(aim && aim!=unit && aim->Is_Object() ? aim : nullptr);
	if (select && launcher.Matches(unit) && unit->House && unit->House->Is_Player_Control() &&
		unit->CanBeSelectedNow()) unit->Select();
}
namespace {
// The adapter owns no objects. Read the tracked links again at each phase;
// callbacks can detach either link without retiring the projectile itself.
struct NativeProjectileImpact {
	BulletClass& round;
	const YR::Common::Combat::Engine::Identity& identity;
	const Coord at;
	const bool launched;
	HouseClass* owner;
	const bool attribute = GameExtensions::Battle::Enabled(YR_B_ATTRIBUTION);
	const bool notify = GameExtensions::Battle::Enabled(YR_B_HIT);
	const bool policy = GameExtensions::Battle::Enabled(YR_B_HIT_POLICY);

	bool Live() const {
		return identity.Matches(&round) && round.IsActive && round.Class && round.Warhead &&
			(!launched || !round.IsInLimbo);
	}

	bool Attribute() {
		owner = GameExtensions::Battle::Attribution(owner,round.Firing_Unit(),round.TarCom,round.Fetch_ID(),
			round.WeaponType ? round.WeaponType->Fetch_ID() : -1,round.Warhead->Fetch_ID());
		return Live();
	}

	bool Notify(int damage) const {
		auto hit = GameExtensions::Battle::Native(YR_B_HIT,damage,owner,round.Firing_Unit(),round.TarCom);
		hit.instance = round.Fetch_ID();
		hit.position = {at.X,at.Y,at.Z};
		hit.data.combat.weapon = round.WeaponType ? round.WeaponType->Fetch_ID() : -1;
		hit.data.combat.warhead = round.Warhead->Fetch_ID();
		GameExtensions::Battle::Reduce(hit,damage,damage);
		return Live();
	}

	int DirectReach(int damage) const {
		return GameExtensions::Battle::BlastMode(YR_B_POLICY_DIRECT,*round.Warhead,round.Firing_Unit(),
			owner,round.TarCom,{at.X,at.Y,at.Z},damage,round.Class->Fetch_ID());
	}

	bool HitOccupant(int damage) const {
		auto* target = round.TarCom;
		if (!target || target->Fetch_RTTI()!=RTTI_BUILDING || Map[at].Cell_Building()!=target) return false;
		auto* building = static_cast<BuildingClass*>(target);
		return building->Class && building->IsActive && !building->IsInLimbo &&
			AresDefence::HitOccupant(round,*building,damage,round.Firing_Unit(),owner);
	}

	void PrepareShot(GameExtensions::Directional::Shot& shot) const {
		using YR::ECS::ImpactDirection;
		const auto* weapon = round.WeaponType && round.WeaponType->WarheadPtr==round.Warhead ? round.WeaponType : nullptr;
		const bool instant=round.Class->IsInvisible;
#if defined(YR_X64_DX11)
		if (!round.ReflectedShot && !round.Flow.intercepted && weapon &&
			GameExtensions::Rendering::KineticRound(weapon->Name())) {
			// A clipped round may still name an actor behind the obstacle.
			auto* target = round.TarCom;
			const bool actor = target && target->Is_Techno();
			if (actor ? ImpactDirection::Contact(at,target->Center_Coord()) : !round.ImpactClipped) {
				const auto v = ImpactDirection::Read(instant,round.SourceCoords,round.TargetCoords,round.Velocity);
				shot.art = {actor ? target->Fetch_ID() : 0,float(v.x-v.y),float((v.x+v.y)*0.5),true};
			}
		}
#endif
		// Preserve the firing identity when reflection is the only active counter.
		if (GameExtensions::Counters::Active(YR_CT_REFLECT) || GameExtensions::Counters::Active(YR_CT_REBATE)) {
			auto* source=round.Firing_Unit();
			shot.attacker=source ? source->Fetch_ID() : 0;
			if (weapon) {
				shot.weapon=weapon;
				shot.reflected=round.ReflectedShot;
			}
		}
		const auto* service = GameExtensions::RulesActive() ? GameExtensions::Directional::Service() : nullptr;
		if (service ? service->directional(round.Warhead->Name()) : weapon && policy) {
			// Engrave and Tracing have virtual motion only. Invisible rounds
			// use the source relative to the target, unlike kinetic impact art.
			if ((round.Class->TrajectoryFlags&(YR_SHOT_CUSTOM|YR_SHOT_PHYSICAL))!=YR_SHOT_CUSTOM) {
				const auto v = ImpactDirection::Read(instant,round.TargetCoords,round.SourceCoords,round.Velocity);
				shot.incoming = GameExtensions::Directional::Bearing(v.x,v.y,instant);
			}
			shot.weapon = weapon;
			shot.reflected = round.ReflectedShot;
		}
	}
};

} // namespace

static int SingleImpact(AbstractClass* target,Coord at,int snap,int damage,const WarheadTypeClass* wh,
	TechnoClass* source,HouseClass* house,const GameExtensions::Directional::Shot& shot)
{
	using namespace GameExtensions::Battle;
	auto* obj=As_Object(target);
	YR::ECS::ImpactParticipants<YR::Common::Combat::Engine::Identity> pair(obj,source);
	const auto refresh=[&] { return pair.Refresh(obj,source); };
	if (!refresh() || Scen->Special.IsInert) return 1;
	int64_t reach=snap;
	if (obj->Fetch_RTTI()==RTTI_BUILDING) {
		const auto* type=static_cast<BuildingClass*>(obj)->Class;
		if (!type || type->IsInvisibleInGame) return 1;
		reach=GameExtensions::B3::SingleReach(wh->Name(),obj->Fetch_ID(),Frame,snap,
			type->Width(),type->Height(false));
		if (!refresh()) return 1;
	}
	if (at.Distance_To(obj->Get_Coord())>reach) return 1;
	if (Enabled(YR_B_MAP_IMPACT) || Enabled(YR_B_HIT_CREDITS)) {
		MapImpact(*wh,source,house,{at.X,at.Y,at.Z},damage);
		if (!refresh()) return 1;
	}
	if (obj==source && !GameExtensions::AreaDamageAllowsSelf(source->Techno_Type_Class()->DamageSelf,
		GameExtensions::WarheadPolicy::AllowDamageOnSelf(wh),wh==Rule->CrushWarhead)) return 1;
	if (obj->Fetch_RTTI()==RTTI_UNIT && Scen->Special.IsHarvesterImmune &&
		Rule->HarvesterUnit.Is_In_List(static_cast<UnitClass*>(obj)->Class)) return 1;
	auto* victim=As_Techno(obj);
	bool blocked=false;
	if (victim) {
		if (HitPolicy(YR_B_POLICY_AREA,*victim,source,house,*wh,damage,0).deny || !refresh()) return 1;
		if (shot.effects==GameExtensions::Directional::Shot::Effects::Native) {
			if (Enabled(YR_B_TARGET_TIMING)) {
				TargetTiming(YR_B_AT_DETONATION,*victim,source,house,*wh,damage,0,{at.X,at.Y,at.Z});
				if (!refresh()) return 1;
			}
			const TargetEffects effects{Enabled(YR_B_HIT_RELEASE) || Enabled(YR_B_HIT_CHANGE),
				false,false,Enabled(YR_B_TRIGGER_PLAN)};
			BlastDraws draws;
			bool changed=false;
			if (effects.Any() && (!effects.Apply(draws,*victim,source,house,*wh,damage,0,&shot,changed) ||
				!refresh())) return 0;
		}
		if (victim->IsIronCurtained() && !victim->ForceShielded) {
			blocked=Protection(*victim,wh,source,house,damage)<=0;
			if (!refresh()) return 0;
		}
	}
	GameExtensions::Directional::Hit bearing(&shot,obj,damage);
	GameExtensions::Counters::BlastLocation center(obj,wh,at.X,at.Y,at.Z,source);
	obj->Take_Damage(damage,0,wh,source,false,false,house);
	return blocked ? 2 : 0;
}

// Recheck state that may change between launch and impact. A failed grab
// must still run the normal launcher return, impact art and airburst code.
static bool Can_Imbue_At_Impact(const FootClass& target)
{
	if (const auto* unit = As_Unit(&target)) {
		if (unit->BunkerLinkedItem || unit->FUN_00746DB0() ||
			(unit->Class->IsSimpleDeployer && unit->CurrentMission == MISSION_UNLOAD)) return false;
	}
	return !target.Techno_Type_Class()->JumpJet || !target.Locomotion || !target.Locomotion->Is_Moving_Now();
}
#endif
void BulletClass::Detonate(Coord const & coord)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const YR::Common::Combat::Engine::Identity detonating(this);
	const bool launched = !IsInLimbo; // Direct damage can also use a temporary shot in limbo.
	if (GameExtensions::Battle::Enabled(YR_B_INTERCEPT)) {
		const auto apply=[](BulletClass* incoming,const YR_BReplyV1& decision) {
            // A partial intercept may rearm the payload without making the
            // missile ineligible for the next interceptor.
            const auto commit=[&](bool legacy) {
                if (decision.count&YR_B_INTERCEPT_TRACK) {
                    incoming->Flow.interceptHealth=decision.impact_damage;
                    if (decision.count&YR_B_INTERCEPT_FINISH) incoming->Flow.intercepted=true;
                } else if (legacy) incoming->Flow.intercepted=true;
            };
            if (decision.value==YR_B_INTERCEPT_CLAIM) {commit(false);return true;}
			if ((decision.value==YR_B_INTERCEPT_REARM || decision.value==YR_B_INTERCEPT_REPLACE) &&
				unsigned(decision.dx)<unsigned(Weapons.Count())) {
				auto* weapon=Weapons[decision.dx];
				const bool replace=decision.value==YR_B_INTERCEPT_REPLACE;
				// Changing scalable membership would leave the native launch list stale.
				// Keep the original fuse, source, launch range and target.
				if (weapon && weapon->WarheadPtr && !weapon->LimboLaunch && !weapon->Spawner &&
					(!replace || (weapon->Bullet && weapon->Bullet->Scalable==incoming->Class->Scalable))) {
                    commit(true);
					incoming->WeaponType=weapon;
					incoming->Warhead=const_cast<WarheadTypeClass*>(weapon->WarheadPtr);
					incoming->IsBright=weapon->IsBright;
                    if (decision.count&YR_B_INTERCEPT_DAMAGE) {
                        const int prior=(decision.count&YR_B_INTERCEPT_ADD) ? incoming->Strength:0;
                        incoming->Strength=int(std::clamp<int64_t>(int64_t(prior)+weapon->Attack,-INT_MAX,INT_MAX));
                    } else incoming->Strength=decision.dy;
					if (replace && incoming->Class!=weapon->Bullet) {
						incoming->Class=const_cast<BulletTypeClass*>(weapon->Bullet);
						incoming->MaxSpeed=weapon->MaxSpeed;
						incoming->AnimFrame=0;
						incoming->AnimRate=incoming->Class->AnimRate;
					}
					return true;
				}
			}
			return false;
		};
		const YR_BPointV1 point{coord.X,coord.Y,coord.Z};
		const int area=GameExtensions::Battle::InterceptArea(*this,point,apply);
		if (area>0) return;
		if (area<0 && TarCom && TarCom->Fetch_RTTI()==RTTI_BULLET) {
			auto* incoming=static_cast<BulletClass*>(static_cast<AbstractClass*>(TarCom));
			if (apply(incoming,GameExtensions::Battle::InterceptContact(*this,*incoming,point))) return;
		}
	}
	if (GameExtensions::Battle::Enabled(YR_B_WORLD_HIT) &&
		GameExtensions::Battle::WorldHit(*this,{coord.X,coord.Y,coord.Z})) return;
	// Mix WarheadType/Hooks.cpp 46920B. Dispatch exactly once here, before
	// special projectile handling, the physical snap gate and DamageArea.
	GameExtensions::Directional::Shot criticalShot;
	if (Warhead) {
		criticalShot.intercepted=Flow.intercepted;
		criticalShot.firepower=Flow.critFirepower;
		criticalShot.weapon=WeaponType && WeaponType->WarheadPtr==Warhead ? WeaponType : nullptr;
		TechnoClass* source=Payback;
		auto* target=As_Techno(TarCom);
		const auto point=Get_Coord();
		bool changed=false;
		const bool dispatched=GameExtensions::Battle::TargetEffects::Detonate(
			coord,source,Firing_Owner(),*Warhead,Strength,&criticalShot,target,&point,changed);
		if (!detonating.Matches(this) || !IsActive) return;
		using Pulse=GameExtensions::Directional::Shot::Effects;
		criticalShot.effects=changed ? Pulse::Hit : dispatched ? Pulse::Applied : Pulse::Native;
	}
	const bool denyPoint=Warhead && TarCom && TarCom->Is_Techno() &&
		GameExtensions::Battle::Enabled(YR_B_HIT_POLICY) &&
		GameExtensions::Battle::HitPolicy(YR_B_POLICY_PROJECTILE,*static_cast<TechnoClass*>(TarCom),
			Payback,Firing_Owner(),*Warhead,Strength,0,Class ? Class->Fetch_ID() : -1).deny;
	if (criticalShot.effects==GameExtensions::Directional::Shot::Effects::Native &&
		!denyPoint && GameExtensions::Battle::Enabled(YR_B_IMPACT_AMMO) && Warhead && Warhead->SpreadFactor<=0 &&
		TarCom && TarCom->Is_Techno()) {
		GameExtensions::Battle::ImpactAmmo(YR_B_POINT_HIT,*static_cast<TechnoClass*>(TarCom),Payback,
			Firing_Owner(),*Warhead,Strength,0,{coord.X,coord.Y,coord.Z},
			{PositionCoord.X,PositionCoord.Y,PositionCoord.Z});
	}
	ImpactBatch extra;
	const bool triggerImpact=Class && GameExtensions::Battle::Enabled(YR_B_TRIGGER_PLAN);
	extra.enabled=triggerImpact || (Class && GameExtensions::Battle::Enabled(YR_B_ORDNANCE));
	if (triggerImpact) {
		extra.weapon=WeaponType ? WeaponType->Name() : nullptr;
		extra.warhead=Warhead ? Warhead->Name() : nullptr;
		if (TarCom && TarCom->Is_Techno())
			extra.victim=GameExtensions::Battle::HouseKey(static_cast<TechnoClass*>(TarCom)->House);
	}
	if (extra.enabled)
		extra.event=OrdnanceEvent(YR_B_IMPACT,ID,Class->Fetch_ID(),Firing_Owner(),Payback,TarCom,PositionCoord,
			coord,TargetCoords,WeaponType,Warhead,Strength,Range,IMPACT_NORMAL,true,false);
	if (Class && GameExtensions::Battle::Enabled(YR_B_DETONATE))
		ProjectileEvent(YR_B_DETONATE,ID,Class,Firing_Owner(),Payback,TarCom,
			coord,TargetCoords,Velocity,WeaponType,Warhead,Strength,MaxSpeed);
	// A rejected target still gets the detonation observation and ImpactBatch extras.
	if (denyPoint || !detonating.Matches(this) || !IsActive || !Class || !Warhead || (launched && IsInLimbo)) return;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (WeaponType && WeaponType->Abductor && Payback && TarCom && TarCom->Is_Foot() &&
		AresTriggers::Abduct(*static_cast<TechnoClass *>(TarCom), *Payback, *WeaponType, false)) return;
	if (GameExtensions::Environment::bound && Warhead)
		GameExtensions::Environment::Impact(coord,Warhead->Name(),-1,
			Strength,int(Warhead->SpreadFactor));
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Warhead->Impact.Cannon || Warhead->Impact.Frames()) {
		IonBlastClass::Launch(coord, *Warhead);
		if (!detonating.Matches(this) || !IsActive) return;
	}
#endif
	int result = 1;
	bool nullified = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool shakeX = Warhead->ShakeXlo || Warhead->ShakeXhi;
	const bool shakeY = Warhead->ShakeYlo || Warhead->ShakeYhi;
	if (shakeX || shakeY) {
		// These draws are synchronized even if a local client hides shake.
		const int x = shakeX ? Sim_Random_Pick(Warhead->ShakeXlo, Warhead->ShakeXhi) : 0;
		const int y = shakeY ? Sim_Random_Pick(Warhead->ShakeYlo, Warhead->ShakeYhi) : 0;
		if (GameExtensions::Battle::AllowFlash(YR_B_SHAKE,Warhead,{coord.X,coord.Y,coord.Z},Strength,0)) {
			if (shakeX) Map.ScreenX = x;
			if (shakeY) Map.ScreenY = y;
		}
	}
#else
	if (Warhead->ShakeXlo != 0 || Warhead->ShakeXhi != 0) {
		Map.ScreenX = Sim_Random_Pick(Warhead->ShakeXlo, Warhead->ShakeXhi);
	}
	if (Warhead->ShakeYlo != 0 || Warhead->ShakeYhi != 0) {
		Map.ScreenY = Sim_Random_Pick(Warhead->ShakeYlo, Warhead->ShakeYhi);
	}
#endif

	if (WeaponType != NULL && WeaponType->RadLevel > 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int radius = (int)WeaponType->WarheadPtr->SpreadFactor;
		if (!GameExtensions::Battle::FieldEmit(*this,{coord.X,coord.Y,coord.Z},radius,WeaponType->RadLevel))
			ApplyRadiationToCell(coord.As_Cell(),radius,WeaponType->RadLevel);
#else
		ApplyRadiationToCell(coord.As_Cell(), (int)WeaponType->WarheadPtr->SpreadFactor, WeaponType->RadLevel);
#endif
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// MindControlTransfer::OnDetonate acts on the projectile's direct
	// target only. CellSpread does not create additional transfers.
	if (Payback && TarCom && TarCom->Is_Techno() && Warhead &&
		GameExtensions::RulesActive()) {
		const auto* api=GameExtensions::Units::Policy();
		if (api && api->handoff) {
			const int mode=api->handoff(WeaponType ? WeaponType->Name() : nullptr,Warhead->Name());
			if (mode) GameExtensions::Units::Handoff(*Payback,*static_cast<TechnoClass*>(TarCom),mode);
		}
	}
#endif
	if (Warhead->MindControl) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Payback && (Warhead->PermanentControl || Payback->CaptureManager)) {
#else
		if (Payback != NULL && Payback->CaptureManager != NULL) {
#endif
			ObjectClass * object = As_Object(TarCom);
			bool player = (TarCom != NULL && (TarCom->AbstractFlags & 1) && ((TechnoClass *)TarCom)->House->Is_Player_Control());
			if (object != NULL && object->IsActive && object->Tag != NULL) {
				object->Tag->Spring(TEVENT_ATTACKED, object, CELL_NONE, false, Payback);
				object->Tag->Spring(TEVENT_ATTACKED_BY, object, CELL_NONE, false, Payback);
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			auto *victim = As_Techno(TarCom);
			GameExtensions::Battle::Special::Capture source(Payback,victim,Warhead->Fetch_ID());
			const bool captured = victim && victim == object && victim->IsActive &&
				(Warhead->PermanentControl ? Warhead->Take_Control(*victim, Payback->House) :
				 GameExtensions::Counters::Slots::Link(*Payback,*victim,WeaponType?WeaponType->Name():nullptr));
			if (captured && Rule->YuriMindControlSound != -1) {
#else
			if (Payback->CaptureManager->CaptureUnit(TarCom) && Rule->YuriMindControlSound != -1) {
#endif
				if (Payback->House->Is_Player_Control() || player) {
					VocClass::PlayAt(Rule->YuriMindControlSound, object->PositionCoord);
				}
			}
		}
	} else if (Warhead->IvanBomb) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		BombListInstance.Plant(Payback, As_Techno(TarCom), WeaponType);
#else
		BombListInstance.Plant(Payback, As_Techno(TarCom));
#endif
	} else if (Warhead->ElectricAssault) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (TarCom && TarCom->Fetch_RTTI() == RTTI_BUILDING && Payback &&
			(Payback->Fetch_RTTI() == RTTI_INFANTRY || Payback->Fetch_RTTI() == RTTI_UNIT)) {
			static_cast<BuildingClass *>(TarCom)->Rotate_Overpowerer(Payback);
#else
		if (TarCom != NULL && TarCom->Fetch_RTTI() == RTTI_BUILDING && Payback != NULL && Payback->Fetch_RTTI() == RTTI_INFANTRY) {
			((BuildingClass *)TarCom)->Rotate_Overpowerer((InfantryClass *)Payback);
#endif
		}
	} else if (Warhead->Parasite) {
		if (Payback != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			auto *source = As_Foot(Payback);
			if (source && source->ParasiteImUsing && As_Foot(TarCom)) source->ParasiteImUsing->TryInfect(As_Foot(TarCom));
#else
			((FootClass *)Payback)->ParasiteImUsing->TryInfect(As_Foot(TarCom));
#endif
		}
	} else if (Warhead->Temporal) {
		if (Payback != NULL && TarCom != NULL) {
			if (!(TarCom->AbstractFlags & 4) || As_Foot(TarCom)->In_Which_Layer() == LAYER_GROUND
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				|| (AntiUndergroundShot && As_Foot(TarCom)->In_Which_Layer()==LAYER_UNDERGROUND)
#endif
			) {
				TechnoClass * techno = (TechnoClass *)TarCom;
				if (techno != NULL) {
					if (!(techno->AbstractFlags & 1)) {
						techno = NULL;
					} else if (techno->BunkerLinkedItem != NULL && techno->Fetch_RTTI() == RTTI_UNIT) {
						techno = techno->BunkerLinkedItem;
						Payback->Assign_Target(techno);
					}
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (techno && Payback->TemporalImUsing && Payback->TemporalImUsing->Owner == Payback)
					Payback->TemporalImUsing->Fire(techno);
#else
				Payback->TemporalImUsing->Fire(techno);
#endif
			}
		}
	} else if (Warhead->IsLocomotor) {
		if (Payback != NULL && Payback->LocomotorTarget != TarCom && Payback->LocomotorSource == NULL) {
			if (!As_Foot(Payback) || !As_Foot(Payback)->IsAttackedByLocomotor) {
				bool infactory = false;
				if (TarCom != NULL && TarCom->Fetch_RTTI() == RTTI_UNIT) {
					TechnoClass * contact = As_Unit(TarCom)->FUN_0065AD30(0);
					if (contact != NULL && contact->Fetch_RTTI() == RTTI_BUILDING && ((BuildingClass *)contact)->Class->IsWeaponsFactory) {
						if (Map[As_Unit(TarCom)->Get_Coord()].Cell_Building() == contact) {
							infactory = true;
						}
					}
				}

				if (Payback->LocomotorTarget != NULL) {
					Payback->ReleaseLocomotor(false);
				}

				if (TarCom != NULL && !infactory) {
					if (!As_Foot(TarCom) || As_Foot(TarCom)->In_Which_Layer() == LAYER_GROUND) {
						FootClass * foot = (FootClass *)TarCom;
						if (As_Foot(foot) && !foot->IsIronCurtained()) {
							if ((TarCom != NULL && TarCom->Fetch_RTTI() == RTTI_UNIT) || (TarCom != NULL && TarCom->Fetch_RTTI() == RTTI_AIRCRAFT)) {
								if (!foot->IsAttackedByLocomotor && foot->Techno_Type_Class()->Size < Strength
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
									&& Can_Imbue_At_Impact(*foot)
#endif
								) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
									if (GameExtensions::Battle::Enabled(YR_B_JET_PROFILE)) {
										GameExtensions::Battle::JetLink link(*Payback,*foot,*Warhead);
										Payback->ImbueLocomotor(foot, Warhead->Locomotor);
									} else
#endif
									Payback->ImbueLocomotor(foot, Warhead->Locomotor);
								}
							}
						}
					}
				}
			}
		}
	} else if (Warhead->Airstrike) {
		if (Payback != NULL && TarCom != NULL && (TarCom->AbstractFlags & 1) && Payback->Airstrike != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (GameExtensions::Battle::Special::RuleValue(*Payback,5,1,0,1,TarCom,WeaponType) &&
				Payback->Airstrike->FUN_0041D7E0(As_Techno(TarCom))) {
#else
			if (Payback->Airstrike->FUN_0041D7E0(As_Techno(TarCom))) {
#endif
				Payback->Airstrike->StartMission(As_Techno(TarCom));
			}
		}
	} else if (Warhead->DirectRocker && TarCom != NULL && TarCom->Fetch_RTTI() == RTTI_UNIT) {
		TechnoClass * techno = As_Techno(TarCom);
		if (Payback != NULL && techno != NULL && !techno->IsIronCurtained()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const auto scaled = (static_cast<long long>(DamageMultiplier) * Strength) >> 8;
			double force = MIN(scaled * Rule->DirectRockingCoefficient / DAT_0081AEF8, 4.0);
#else
			double force = MIN(((DamageMultiplier * Strength) >> 8) * Rule->DirectRockingCoefficient / DAT_0081AEF8, 4.0);
#endif
			Coord tcoord = techno->PositionCoord;
			Coord pcoord = Payback->PositionCoord;
			TPoint3D<float> dir((float)(pcoord.X - tcoord.X), (float)(pcoord.Y - tcoord.Y), (float)(pcoord.Z - tcoord.Z));
			dir = dir.Normalize() * 10.0f;
			tcoord += Coord(dir.X, dir.Y, dir.Z);
			techno->vt_entry_3D8(tcoord, (float)force, true);
			techno->DirectRockerLinkedUnit = (FootClass *)Payback;
			Payback->DirectRockerLinkedUnit = (FootClass *)techno;
		}
	} else if (Warhead->BombDisarm) {
		if (TarCom != NULL && (TarCom->AbstractFlags & 2) && ((ObjectClass *)TarCom)->AttachedBomb != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (auto *bomb = ((ObjectClass *)TarCom)->AttachedBomb; bomb->Detachable()) bomb->Disarm();
#else
			((ObjectClass *)TarCom)->AttachedBomb->Disarm();
#endif
		}
	} else if (Warhead->MakesDisguise) {
		if (Payback != NULL) {
			Payback->DisguiseAs(TarCom);
		}
	} else if (Warhead->NukeMaker) {
		NukeMaker();
	} else {
		if (Class->ShrapnelWeapon != NULL) {
			Shrapnel();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!detonating.Matches(this) || !IsActive || !Class || (launched && IsInLimbo)) return;
#endif
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		using Impact = YR::ECS::ProjectileImpact;
		const int damage = Impact::Damage(DamageMultiplier,Strength);
		NativeProjectileImpact context{*this,detonating,coord,launched,Firing_Owner()};
		const auto route = Impact::Select(context,damage);
		if (route.path == Impact::Path::Interrupted) return;
		if (route.path == Impact::Path::Occupant) result = 1;
		else {
			context.PrepareShot(criticalShot);
			if (route.path == Impact::Path::Direct)
				result = SingleImpact(TarCom,context.at,route.reach,damage,Warhead,Payback,context.owner,criticalShot);
			else {
				GameExtensions::Directional::Explosion scope(criticalShot);
				result = Explosion_Damage(context.at,damage,Payback,Warhead,true,context.owner);
			}
		}
		if (!context.Live()) return;
#else
		int damage = (DamageMultiplier * Strength) >> 8;
		HouseClass * house = NULL;
		if (Payback != NULL) {
			house = Payback->House;
		}
		result = Explosion_Damage(coord, damage, Payback, Warhead, true, house);
#endif
		if (!IsActive) return;
		if (result == 2) {
			nullified = true;
		}
	}

	Coord blast = coord;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (ReturnMode) {
		Return_Launcher(coord);
		if (!detonating.Matches(this) || !IsActive) return;
	}
	bool surfaceShip=false;
#else
	if (Class->IsInvisible) {
		blast = Coord_Scatter(blast, CELL_LEPTON / 8, false);
	}
#endif

	LandType land = LAND_NONE;
	if (HeightAGL < LEVEL_LEPTON_H * 2) {
		land = Map[Get_Coord()].Land_Type();
		if (land == LAND_WATER && result == 0) {
			ObjectClass * occupier = Map[Get_Coord()].Cell_Occupier();
			if (occupier != NULL && occupier->Fetch_RTTI() == RTTI_UNIT) {
				UnitTypeClass * utype = ((UnitClass *)occupier)->Class;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const auto& hull=*static_cast<UnitClass*>(occupier);
				if (utype->Naval && (!utype->Underwater || (GameExtensions::Sea::Unified(hull) &&
					!GameExtensions::Sea::Submerged(hull)))) {
					surfaceShip=true;
#else
				if (utype->Naval && !utype->Underwater) {
#endif
					land = LAND_NONE;
				}
			}
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ImpactArt art;
	if (!nullified) art.Query(*this,YR_B_HIT_ART,coord,land,surfaceShip);
	if (Class->IsInvisible && (art.mode==YR_B_ART_KEEP || art.low<0))
		blast=Coord_Scatter(blast,CELL_LEPTON/8,false);
	bool criticalArt=false;
	if (!nullified && criticalShot.critCount>0) {
		// Match Combat_Anim's splash branch exactly. A bridge, a high impact
		// or a nonconventional warhead still uses the critical AnimList.
		const bool splash=land==LAND_WATER && Warhead->IsConventional && !Map[PositionCoord].IsUnderBridge &&
			PositionCoord.Z<Map.Get_Height_GL(PositionCoord)+LEVEL_LEPTON_H*2;
		criticalArt=!splash;
	}
	const auto* anim=art.mode==YR_B_ART_KEEP && !criticalArt ? Combat_Anim(Strength,Warhead,land,PositionCoord) : nullptr;
#else
	AnimTypeClass const * anim = Combat_Anim(Strength, Warhead, land, PositionCoord);
#endif

	if (IsBright && !nullified) {
		unsigned int flags = 0;
		if (Warhead->CLDisableRed) flags = 2;
		if (Warhead->CLDisableGreen) flags |= 4;
		if (Warhead->CLDisableBlue) flags |= 8;
		Combat_Lighting(blast, Strength, Warhead, true, flags);
	}

	if (nullified) {
		AnimTypeClass const * nullanim = Rule->WeaponNullifyAnim;
		if (nullanim != NULL) {
			new AnimClass(nullanim, blast, 0, 1, ShapeFlags_Type(0x2600), Get_Explosion_Z(blast));
		}
		return;
	}

	if (anim != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AnimClass * aptr = new AnimClass(anim,blast,0,1,ShapeFlags_Type(0x2600),art.Depth(blast));
#else
		AnimClass * aptr = new AnimClass(anim, blast, 0, 1, ShapeFlags_Type(0x2600), Get_Explosion_Z(blast));
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (aptr) GameExtensions::Battle::BindOwnedAnimation(*aptr,Payback,Firing_Owner());
#endif
		Mark_Bright_Anim(aptr, Warhead, IsBright);
		if (aptr == NULL && Warhead == Rule->NukeWarhead) {
			HousesType house = HOUSE_NONE;
			if (Payback != NULL) {
				house = Payback->House->Class->House;
			}
			AnimClass::Do_Atom_Damage(house, blast.As_Cell());
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!detonating.Matches(this) || !IsActive) return;
    if (criticalArt) GameExtensions::Battle::CriticalImpactArt(criticalShot,{blast.X,blast.Y,blast.Z},Payback,Firing_Owner(),*Warhead,Strength,IsBright,art.Depth(blast));
	else art.DrawImpact(*this,coord,blast,IsBright);
	if (!detonating.Matches(this) || !IsActive) return;
	if (Warhead->MaxDebris>0) {
		ImpactDebris(*this,coord,land);
		if (!detonating.Matches(this) || !IsActive) return;
	}
#else
	if (Warhead->MaxDebris > 0) {
		int count = Random_Pick(Warhead->MinDebris, Warhead->MaxDebris - 1);
		if (Warhead->DebrisTypes.Count() > 0) {
			int index = 0;
			while (count > 0) {
				int number = abs((int)Scen->RandomNumber) % (Warhead->DebrisMaximums[index] + 1);
				if (number >= count) number = count;
				for (int i = 0; i < number; i++) {
					new VoxelAnimClass(Warhead->DebrisTypes[index], Center_Coord(), NULL);
				}
				count -= number;
				index++;
				if (index >= Warhead->DebrisTypes.Count()) {
					index = 0;
				}
			}
		}
		if (Warhead->DebrisTypes.Count() == 0) {
			for (; count > 0; count--) {
				new AnimClass(Rule->MetallicDebris[Random_Pick(0, Rule->MetallicDebris.Count() - 1)], Center_Coord() + Coord(0, 0, 20), 0, 1, ShapeFlags_Type(0x600), 0, false);
			}
		}
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Class || !(Class->IsAirburst || Class->Splits) || (launched && IsInLimbo)) return;
	const auto alive = [&] {
		return detonating.Matches(this) && IsActive && Class && (!launched || !IsInLimbo);
	};
	auto *weapon = Class->AirburstWeapon;
	if (!weapon || !weapon->Bullet || !weapon->WarheadPtr) return;
	const Coord origin = PositionCoord;
	const bool policy=GameExtensions::Battle::Enabled(YR_B_SPLIT_TARGETS);
	const auto* source=policy ? FlowOwner(*this) : Firing_Owner();
	if (policy && !source) return;
	const Coord aim = Class->Around_Target() ? (TarCom ? TarCom->As_Coord() : (policy ? origin : TargetCoords)) : origin;
	if (GameExtensions::Battle::Enabled(YR_B_VOLLEY)) {
		auto e=OrdnanceEvent(YR_B_BURST,ID,Class->Fetch_ID(),Firing_Owner(),Payback,TarCom,
			aim,origin,TargetCoords,weapon,weapon->WarheadPtr,weapon->Attack,Class->Cluster,Class->Splits,false,false);
		e.stage=YR_B_VOLLEY;
		if (GameExtensions::Battle::Volley(e) || !alive()) return;
	}
	const Cell center = aim.As_Cell();
	YR_BFlightRulesV1 burst{};
	if (const auto* v=FlightProfile(*this)) burst=*v;
	YR::ECS::ChildFlight flight;
	const auto draw = [](int lo,int hi) { return Random_Pick(lo,hi); };
	double baseAngle=0.;
	if (burst.segments>0) {
		const AbstractClass* facing=Map.Is_Valid(center) ? static_cast<AbstractClass*>(&Map[center]) : this;
		baseAngle=GetTargetDirection(facing).As_Radian32();
	}
	const int parentType=GameExtensions::Battle::Enabled(YR_B_AIRBURST_FX) ? Class->Fetch_ID() : -1;
	// True means continue with the next child, even after a veto or failed placement.
	auto launch = [&](AbstractClass *target) -> bool {
		if (GameExtensions::Battle::Enabled(YR_B_CHILD)) {
			auto e=GameExtensions::Battle::Native(YR_B_CHILD,1,source,Payback,target);
			e.instance=ID;
			e.kind=YR_B_PROJECTILE;
			e.type_index=weapon->Bullet->Fetch_ID();
			e.position={origin.X,origin.Y,origin.Z};
			e.data.flight.weapon=weapon->Fetch_ID();
			e.data.flight.warhead=weapon->WarheadPtr->Fetch_ID();
			e.data.flight.projectile_name=weapon->Bullet->Name();
			e.data.flight.weapon_name=weapon->Name();
			const bool allowed=GameExtensions::Battle::Reduce(e,0,1)!=0;
			if (!alive()) return false;
			if (!allowed) return true;
		}
		const int damage=burst.firepower ? FlowDamage(weapon->Attack,Flow.firepower,false) : weapon->Attack;
		auto *child = Create_Bullet(weapon->Bullet, target, Payback, damage,
			weapon->WarheadPtr, weapon->MaxSpeed, weapon->IsBright);
		if (!child) return alive();
		if (!alive() || child->TarCom!=target) {
			child->Release();
			return alive();
		}
		child->FiringOwnerSlot=policy ? int(source->HeapID) : FiringOwnerSlot;
		child->FiringOwnerID=policy ? source->Fetch_ID() : FiringOwnerID;
		child->Set_Weapon_Type(weapon);
		if (policy && child->Class->FirersPalette) child->InheritedColor=source->Scheme;
		child->Flow.firepower=Flow.firepower;
		child->Flow.critFirepower=Flow.critFirepower;
		const Coord endpoint=target ? target->Center_Coord() : aim;
		const Coord start=YR::ECS::ChildFlight::Start(origin,Class->IsAirburst && burst.atTarget && target,
			burst.skipHeight!=0,burst.minimum,burst.maximum,
			[&] { return target->As_Coord(); },
			[](const Coord& from,int lo,int hi) { return Coord_Scatter(from,Random_Pick(lo,hi),false); });
		auto velocity=ChildVelocity(*child,start,endpoint,burst.head!=0);
		if (burst.segments>0) flight.Fan(velocity,baseAngle,burst.segments);
		const YR::Common::Combat::Engine::Identity issued(child);
		const bool placed=child->Unlimbo(start,velocity);
		if (!issued.Matches(child)) return alive();
		if (!placed) child->Release();
		else if (child->IsActive && !child->IsInLimbo) {
			if (alive() && issued.Matches(child) && child->IsActive && !child->IsInLimbo &&
				(parentType>=0 || GameExtensions::Battle::Enabled(YR_B_SECONDARY)))
				GameExtensions::Battle::SecondaryEffects(*child,YR_B_AIRBURST_CHILD,parentType);
		}
		return alive();
	};
	const int cluster = Class->Cluster;
	auto query = [&](int kind, AbstractClass* candidate) {
		using namespace GameExtensions::Battle;
		auto plan=Native(YR_B_SPLIT_TARGETS,kind==YR_B_SPLIT_FILTER,source,Payback,candidate);
		plan.kind=kind;
		plan.instance=ID;
		plan.type_index=Class->Fetch_ID();
		plan.position={aim.X,aim.Y,aim.Z};
		plan.data.flight.weapon=weapon->Fetch_ID();
		plan.data.flight.warhead=weapon->WarheadPtr->Fetch_ID();
		plan.data.flight.projectile_name=Class->Name();
		plan.data.flight.weapon_name=weapon->Name();
		if (kind==YR_B_SPLIT_FILTER) plan.data.flight.damage=Special::TargetFacts(candidate,true);
		return plan;
	};
	if (!Class->Splits) {
		int pattern=0;
		if (policy) {
			const auto reply=GameExtensions::Battle::Decide(query(YR_B_SPLIT_CELLS,TarCom));
			if (reply.count==YR_B_SPLIT_OPTIONS) pattern=reply.value;
		}
		if (!pattern) {
			AresFlight::AirburstCellsWhile(center,Class->AirburstSpread,[&](Cell cell) {
				return !Map.Is_Valid(cell) || launch(&Map[cell]);
			});
			return;
		}
		if (cluster<=0) return;
		std::vector<Cell> cells;
		AresFlight::AirburstCells(center, Class->AirburstSpread, [&](Cell cell) {
			if (Map.Is_Valid(cell)) cells.push_back(cell);
		});
		YR::ECS::AirburstPattern::Fire(cells,Map.Is_Valid(center) || cells.empty() ? center : cells.front(),pattern,cluster,draw,
			[&](Cell cell) { return launch(&Map[cell]); });
		return;
	}
	if (cluster<=0) return;
	// Previous children may detach or replace an object before its slot is selected.
	AresFlight::CandidateList<FlowRef> candidates;
	bool air=weapon->Bullet->IsAntiAircraft;
	bool ground=true;
	int radius=2*CELL_LEPTON, cellRange=3;
	bool extended=false, cylindrical=false, repeat=false, weaponTargeting=false;
	double acceptSelf=0.5;
	if ((!TarCom || Class->RetargetAccuracy<1.0) && policy) {
		const auto reply=GameExtensions::Battle::Decide(query(-1,TarCom));
		const int mode=reply.value;
		if (reply.count&YR_B_SPLIT_OPTIONS) {
			extended=true;
			weaponTargeting=mode==2;
			radius=reply.dx;
			cellRange=reply.dy;
			cylindrical=(reply.count&YR_B_SPLIT_CYLINDRICAL)!=0;
			repeat=(reply.count&YR_B_SPLIT_REPEAT)!=0;
			acceptSelf=reply.vx;
		}
		if (mode==1) air=Class->IsAntiAircraft;
		if (mode==2 && air) {
			const auto* data=GameExtensions::Phase3Rules::Payload(weapon->Bullet);
			ground=!data || !(data->present&YR_PAYLOAD_AA_ONLY);
		}
	}
	// A building can occupy multiple cells. Use membership only, never hash
	// iteration, so the first qualifying cell fixes the candidate order.
	std::unordered_set<TechnoClass*> buildings;
	auto consider = [&](TechnoClass *unit, bool airborne, Cell cell) {
		if (!YR::ECS::SplitOrder::Present(unit,extended) ||
			(!Class->RetargetSelf && unit == Payback) || unit->In_Air() != airborne ||
			(!weaponTargeting && !weapon->WarheadPtr->Affects_House(source, unit->House))) return;
		if (extended) {
			const bool building=unit->Fetch_RTTI()==RTTI_BUILDING;
			if (building && static_cast<BuildingClass*>(unit)->Class->IsInvisibleInGame) return;
			const auto at=building ? Map[cell].Center_Coord() : unit->Get_Coord();
			if (!YR::ECS::SplitOrder::Within(at,aim,radius,cylindrical,building && cell==center,
				airborne && unit->Fetch_RTTI()==RTTI_AIRCRAFT)) return;
			if (building && !buildings.insert(unit).second) return;
		} else if (aim.Distance_To(unit->Get_Coord())>radius) return;
		if (weaponTargeting) {
			const auto* type=unit->Class_Of();
			if (!type || !type->IsLegalTarget) return;
			int armor=int(type->Armor);
			GameExtensions::Shield::TargetArmor(*unit,*weapon->WarheadPtr,armor);
			const auto versus=weapon->WarheadPtr->Versus(ArmorType(armor));
			if (!std::isfinite(versus) || versus==0. ||
				!GameExtensions::Battle::SplitEffectsAllow(Payback,unit,*weapon) ||
				!GameExtensions::Battle::Reduce(query(YR_B_SPLIT_FILTER,unit),0,1)) return;
		}
		candidates.Add(FlowRef(unit));
	};
	if (!TarCom || Class->RetargetAccuracy < 1.0) {
		// Keep the old origin-only traversal for scalar providers. Allow for
		// subcell offsets in the broad phase, then test exact lepton distance.
		auto inspect = [&](Cell cell, ObjectClass *object) {
			for (; object; object = object->Next)
				if (object->Get_Cell()==cell || (extended && object->Fetch_RTTI()==RTTI_BUILDING))
					consider(As_Techno(object),false,cell);
		};
		const double cells=double(radius)/CELL_LEPTON;
		if (ground) AresFlight::AirburstCells(center, extended ? cells+1.415 : 3.0, [&](Cell cell) {
			if (!Map.Is_Valid(cell)) return;
			inspect(cell, Map[cell].Cell_Occupier());
			inspect(cell, Map[cell].Cell_Bridge_Occupier());
		});
		if (air) {
			const int extent=extended ? int(std::ceil(2*cells)) : 2;
			const int lo = AircraftTracker.GetVectorIndex(Cell(center.X - extent, center.Y - extent));
			const int hi = AircraftTracker.GetVectorIndex(Cell(center.X + extent, center.Y + extent));
			for (int y = lo / 20; y <= hi / 20; ++y) {
				for (int x = lo % 20; x <= hi % 20; ++x) {
					auto &bin = AircraftTracker.TrackerVectors[x + y * 20];
					for (int j = 0; j < bin.Count(); ++j) consider(bin[j],true,center);
				}
			}
		}
	}
	using YR::ECS::SplitOrder;
	auto order=SplitOrder::Begin(candidates.Count(),cluster,repeat,cellRange>=0,draw);
	for (int i=0; i<cluster; ++i) {
		AbstractClass* target=TarCom;
		const auto choice=order.Next(target!=nullptr,Class->RetargetAccuracy,acceptSelf,
			[&](int pick) { return Payback && candidates.Get(pick).object==Payback; },
			draw,[] { return Random_Double(0.0,1.0); },extended);
		if (choice.kind==SplitOrder::Kind::Skip) continue;
		if (choice.kind!=SplitOrder::Kind::Primary) {
			if (choice.index<candidates.Count()) {
				const auto ref=choice.kind==SplitOrder::Kind::Repeat ? candidates.Get(choice.index) : candidates.Take(choice.index);
				auto* unit=static_cast<TechnoClass*>(ref.live());
				if (!SplitOrder::Present(unit,extended)) continue; // No fallback draw for a stale slot.
				target=unit;
			} else {
				Cell cell;
				if (!SplitOrder::Fallback(center,cellRange,cell,draw,[](Cell at) { return Map.Is_Valid(at); })) continue;
				target=&Map[cell];
			}
		}
		if (!launch(target)) return;
	}
#else
	if (Class->IsAirburst) {
		WeaponTypeClass * weapon = Class->AirburstWeapon;
		BulletTypeClass const * btype = weapon->Bullet;
		FacingType face = FACING_N;
		CellClass * cell = Get_Cell_Ptr();
		for (int i = 0; i < 8; i++) {
			CellClass * adjacent = &cell->Adjacent_Cell(face);
			face = Facing_Add(face, 1);
			BulletClass * bullet = Create_Bullet(btype, adjacent, Payback, weapon->Attack, weapon->WarheadPtr, 50, false);
			if (bullet != NULL) {
				TVelocity3D<double> velocity(DirType((Dir256)Random_Pick(DIR_MIN, DIR_NE)), DirType(DIR_S), weapon->MaxSpeed / 10);
				bullet->Unlimbo(PositionCoord, velocity);
			}
		}

		BulletClass * bullet = Create_Bullet(btype, cell, Payback, weapon->Attack, weapon->WarheadPtr, 50, false);
		if (bullet != NULL) {
			TVelocity3D<double> velocity(DirType((Dir256)Random_Pick(DIR_MIN, DIR_NE)), DirType(DIR_S), weapon->MaxSpeed / 10);
			bullet->Unlimbo(PositionCoord, velocity);
		}
	}
#endif
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/cell_spread.h"
#endif
namespace Unsorted { extern Cell CellSpreadTable[]; }

// FUNCTION: GAMEMD 0x0046A310
void BulletClass::Shrapnel(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	using Volley = YR::ECS::ShrapnelVolley;
	using Result = Volley::Result;
	using YR::Common::Combat::Engine::Identity;
	const int configured = Class->ShrapnelCount;
	const int count = Volley::Count(configured, Payback != nullptr, [&] {
		return ::Distance(Payback->Center_Coord(), PositionCoord);
	});
	if (configured < 0 && !count) return;

	const Identity parent(this);
	const bool launched = !IsInLimbo;
	const auto alive = [&] {
		return parent.Matches(this) && IsActive && Class && (!launched || !IsInLimbo);
	};
	auto* occupant = Get_Cell_Ptr()->Cell_Occupier();
	const Identity initial(occupant);
	const int kind = occupant ? int(occupant->Fetch_RTTI()) : -1;
	const Volley::Building primary{kind == RTTI_BUILDING ? occupant : nullptr,initial.registration};
	auto rule=GameExtensions::Battle::Native(YR_B_SHRAPNEL,Volley::DefaultSpawn(occupant!=nullptr,kind==RTTI_BUILDING),Firing_Owner(),Payback,TarCom);
	rule.kind=YR_B_PROJECTILE;
	rule.instance=ID;
	rule.type_index=Class->Fetch_ID();
	rule.position={PositionCoord.X,PositionCoord.Y,PositionCoord.Z};
	rule.data.scene={count,kind};
	const int policy=GameExtensions::Battle::Reduce(rule,0,7);
	if (!(policy&YR_B_SHRAPNEL_EMIT) || !count || !alive()) return;
	if (Warhead && TarCom && TarCom->Is_Techno() &&
		GameExtensions::Battle::HitPolicy(YR_B_POLICY_SHRAPNEL,*static_cast<TechnoClass*>(TarCom),
			Payback,Firing_Owner(),*Warhead,Strength,0,Class->Fetch_ID()).deny) return;
	const bool weaponTargets=(policy&YR_B_SHRAPNEL_WEAPON)!=0;
	auto* weapon = Class->ShrapnelWeapon;
	if (!weapon || !weapon->Bullet || !weapon->WarheadPtr) return;
	Volley volley(policy);
	const auto launch = [&](AbstractClass* target, ObjectClass* object, const Identity& candidate) {
		const auto valid = [&] {
			return !object || (candidate.Matches(object) && object->IsActive && !object->IsInLimbo);
		};
		auto* child = Create_Bullet(weapon->Bullet,target,Payback,weapon->Attack,
			weapon->WarheadPtr,weapon->MaxSpeed,weapon->IsBright);
		if (!child) return alive() ? Result::Skip : Result::Stop;
		if (!alive() || child->TarCom != target || !valid()) {
			child->Release();
			return alive() ? Result::Skip : Result::Stop;
		}
		const Coord start = PositionCoord, end = target->Center_Coord();
		auto velocity = Volley::Velocity(start,end,weapon->MaxSpeed,!object);
		child->Set_Weapon_Type(weapon);
		child->FiringOwnerSlot = FiringOwnerSlot;
		child->FiringOwnerID = FiringOwnerID;
		const Identity issued(child);
		const bool placed = child->Unlimbo(start,velocity);
		if (issued.Matches(child)) {
			if (!placed) child->Release();
			else if (child->IsActive && !child->IsInLimbo && alive()) {
				const bool handled = GameExtensions::Battle::Enabled(YR_B_SECONDARY) &&
					issued.Matches(child) && child->IsActive && !child->IsInLimbo &&
					GameExtensions::Battle::SecondaryEffects(*child,YR_B_FRAGMENT_CHILD);
				if (!handled) {
					if (weapon->IsLaser && alive() && Payback && valid())
						Payback->CreateLaser(target,0,weapon,start);
					if (weapon->IsElectricBolt && alive() && Payback && valid())
						Payback->CreateEBolt(target,weapon,start);
				}
			}
		}
		if (!alive()) return Result::Stop;
		return placed ? Result::Fired : Result::Skip;
	};

	// The cell ring is the authoritative order. Read just its first occupier
	// at visit time, stopping as soon as all slots have been assigned.
	AreaDamage::Cells cells(Get_Cell(),weapon->Range / CELL_LEPTON,1);
	const auto attempt = [&](Cell next, int fired) {
		const auto* tile = YR::Common::Space::Lookup(Map,next);
		auto* object = tile ? tile->Cell_Occupier() : nullptr;
		if (!Volley::Candidate<ObjectClass>(object,Payback)) return Result::Skip;
		const bool building = object->Fetch_RTTI() == RTTI_BUILDING;
		const Identity candidate(object);
		const Volley::Building key{object,candidate.registration};
		if (building && volley.Blocked(key,primary)) return Result::Skip;
		bool allowed = Payback && Payback->House && (weaponTargets || !Payback->House->Is_Ally(object));
		if (weaponTargets && allowed) {
			using namespace GameExtensions::Battle;
			const bool techno=object->Is_Techno();
			const AbstractClass* subject=techno ? static_cast<AbstractClass*>(object) : tile;
			if (!Special::RuleValue(*Payback,7,1,0,1,subject,weapon,0,0,nullptr,true) ||
				(techno && !SplitEffectsAllow(Payback,object,*weapon))) return Result::Skip;
			if (!alive()) return Result::Stop;
			if (!candidate.Matches(object) || !Volley::Candidate<ObjectClass>(object,Payback)) return Result::Skip;
		}
		if (GameExtensions::Battle::Enabled(YR_B_FRAGMENT)) {
			using namespace GameExtensions::Battle;
			auto* type = object->Class_Of();
			if (!type) return Result::Skip;
			int armor = int(type->Armor);
			const bool shield = object->Is_Techno() &&
				GameExtensions::Shield::TargetArmor(*static_cast<TechnoClass*>(object),*weapon->WarheadPtr,armor);
			auto e = Native(YR_B_FRAGMENT,allowed,Firing_Owner(),Payback,object);
			e.instance = ID;
			e.type_index = Class->Fetch_ID();
			e.position = {next.X,next.Y,0};
			auto* hit = occupant && initial.Matches(occupant) && occupant->IsActive && !occupant->IsInLimbo
				? occupant : nullptr;
			e.data.fragment = {Ref(hit),weapon->Fetch_ID(),weapon->WarheadPtr->Fetch_ID(),
				armor,int(type->IsLegalTarget),int(shield),int(building),
				fired,count,weapon->WarheadPtr->Versus(ArmorType(armor))};
			allowed = Reduce(e,0,1) != 0;
			if (!alive()) return Result::Stop;
			if (!candidate.Matches(object) || !Volley::Candidate<ObjectClass>(object,Payback)) return Result::Skip;
		}
		if (!allowed) return Result::Skip;
		const auto result = launch(object,object,candidate);
		if (building && result == Result::Fired && fired+1 < count) volley.Remember(key);
		return result;
	};
	Volley::Fire(count,cells,attempt,[&] { return Get_Cell(); },
		[](int lo,int hi) { return Random_Pick(lo,hi); },[&](Cell cell) {
			if (!Map.Is_Valid(cell)) return Result::Skip;
			return launch(&Map[cell],nullptr,Identity{});
		});
#else
	int configured = Class->ShrapnelCount;
	int count;
	if (configured < 0) {
		if (Payback == NULL) {
			count = 3;
		} else {
			count = -configured - ::Distance(Payback->Center_Coord(), PositionCoord) / CELL_LEPTON;
			if (count <= 0) {
				return;
			}
		}
	} else {
		count = configured;
	}

	if (Get_Cell_Ptr()->Cell_Occupier() == NULL ||
		Get_Cell_Ptr()->Cell_Occupier()->Fetch_RTTI() == RTTI_BUILDING) {
		return;
	}

	WeaponTypeClass * weapon = Class->ShrapnelWeapon;
	BulletTypeClass const * type = weapon->Bullet;
	Cell center = Get_Cell();
	int range = weapon->Range / CELL_LEPTON;
	int fired = 0;
	TVelocity3D<double> velocity;
	for (int radius = 1; radius <= range; radius++) {
		int end = MapClass::RadiusCount[radius];
		for (int index = MapClass::RadiusCount[radius - 1]; index < end; index++) {
			CellClass * cellptr = &Map[center + Unsorted::CellSpreadTable[index]];
			ObjectClass * object = cellptr->Cell_Occupier();
			if (object != NULL && object != Payback && Payback != NULL &&
				!Payback->House->Is_Ally(object)) {
				BulletClass * bullet = Create_Bullet(type, object, Payback,
					weapon->Attack, weapon->WarheadPtr, weapon->MaxSpeed, weapon->IsBright);
				if (bullet != NULL) {
					velocity.Set(0, 0, 0);
					velocity.Set_Yaw(::Direction(PositionCoord, object->Center_Coord()));
					velocity.Set_Pitch(DirType(DIR_NE));
					velocity.Set_Speed(weapon->MaxSpeed);
					bullet->Unlimbo(PositionCoord, velocity);
					Coord source;
					source = PositionCoord;
					if (weapon->IsLaser && Payback != NULL) {
						Payback->CreateLaser(object, 0, weapon, source);
					}
					if (weapon->IsElectricBolt && Payback != NULL) {
						Payback->CreateEBolt(object, weapon, source);
					}
				}
				fired++;
				if (fired == count) {
					return;
				}
			}
		}
	}

	for (; fired < count; fired++) {
		Cell cell = Get_Cell();
		cell.X += Random_Pick(-2, 2);
		cell.Y += Random_Pick(-2, 2);
		BulletClass * bullet = Create_Bullet(type, &Map[cell], Payback,
			weapon->Attack, weapon->WarheadPtr, weapon->MaxSpeed, weapon->IsBright);
		if (bullet != NULL) {
			velocity.Set(0, 0, 0);
			CellClass & destination = Map[cell];
			velocity.Set_Yaw(::Direction(PositionCoord, destination.Center_Coord()));
			velocity.Set_Speed(weapon->MaxSpeed);
			velocity.Set_Pitch(DirType(DIR_NE));
			bullet->Unlimbo(PositionCoord, velocity);
			Coord source;
			source = PositionCoord;
			if (weapon->IsLaser && Payback != NULL) {
				Payback->CreateLaser(&Map[cell], 0, weapon, source);
			}
			if (weapon->IsElectricBolt && Payback != NULL) {
				Payback->CreateEBolt(&Map[cell], weapon, source);
			}
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x0046ADE0
void BulletClass::ApplyRadiationToCell(Cell cell, int radius, int amount)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (!Map.Is_Valid(cell)) return;
#endif
	CellClass * cptr = &Map[cell];
	RadSiteClass * site = cptr->Get_Rad_Site();
	if (site == NULL) {
		site = new RadSiteClass();
		site->SetBaseCell(&cell);
		site->SetSpread(radius);
		site->SetRadLevel(amount);
		site->Activate();
		cptr->Set_Rad_Site(site);
	} else {
		site->Add(amount);
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
HouseClass* BulletClass::Firing_Owner() const
{
	// -1 follows the live firer. -2 is an explicit null, not a dangling
	// pointer. Validate the slot and native ID on every use, including load.
	if (FiringOwnerSlot==-1) return Payback ? Payback->House : nullptr;
	if (unsigned(FiringOwnerSlot)>=unsigned(Houses.Count())) return nullptr;
	auto* h=Houses[FiringOwnerSlot];
	return h && h->Fetch_ID()==FiringOwnerID ? h : nullptr;
}

void BulletClass::Compute_CRC(CRCEngine& crc) const
{
	BASECLASS::Compute_CRC(crc);
	crc(FiringOwnerSlot);
	crc(FiringOwnerID);
	crc(LaunchOwnerSlot);
	crc(LaunchOwnerID);
	crc(int(ImpactClipped));
	crc(AntiUndergroundShot);
	crc(Flow.quotaOwner);crc(Flow.quotaType);crc(Flow.impacts);crc(Flow.proximityDamage);
    if (Flow.impacts) {
        const auto it=shotContacts.find(this);
        if (it!=shotContacts.end()) for (auto contact:it->second) {crc(contact.id);crc(contact.ticks);}
    }
    crc(Flow.trajectoryDistance);crc(Flow.attenuationRange);crc(Flow.levelMatch);
    crc(Flow.trajectoryX);crc(Flow.trajectoryY);crc(Flow.shotSlot);crc(Flow.shotCount);
    crc(Flow.dispersed);crc(Flow.mirrorSide);
    crc(Flow.apexZ);crc(Flow.apexRoll);
    crc(Flow.mountID);crc(Flow.mountX);crc(Flow.mountY);crc(Flow.mountZ);crc(Flow.mountAngle);
    crc(Flow.beamUntil);
    crc(Flow.dropTarget);crc(Flow.dropX);crc(Flow.dropY);crc(Flow.dropZ);crc(int(Flow.technoTarget));
    crc(Flow.interceptArmor);crc(Flow.interceptHealth);crc(Flow.muzzle);crc(Flow.active);crc(Flow.pass);crc(Flow.fire);crc(Flow.cycles);crc(Flow.left);crc(Flow.group);
	crc(Flow.damage);crc(Flow.retry);crc(Flow.age);crc(int(Flow.air));crc(int(Flow.lost));crc(int(Flow.turned));crc(Flow.firepower);crc(Flow.critFirepower);crc(Flow.barriers);crc(int(Flow.intercepted));
    crc(Flow.facingX);crc(Flow.facingY);crc(Flow.facingZ);
	if (ReturnMode) { crc(int(ReturnMode)); crc(Payback ? Payback->Fetch_ID() : -1); }
}
#endif

// FUNCTION: GAMEMD 0x0046AE70
HRESULT STDMETHODCALLTYPE BulletClass::Load(IStream * stream)
{
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) BulletClass(NoInitClass());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// House objects are not necessarily restored yet. Reject malformed
		// encodings now and check identity after swizzling on resolution.
		if (!RestoreTravel(*this,stream) || ImpactClipped>1) return Swizzler.Fail(STG_E_INVALIDHEADER);
        if (unsigned(Flow.apexRoll)>201 || Flow.apexZ< -32767 || Flow.apexZ>32767 ||
            Flow.mountID==INT_MIN || unsigned(Flow.mountAngle)>31 || Flow.beamUntil<0 ||
            std::abs(double(Flow.mountX))>1048576 || std::abs(double(Flow.mountY))>1048576 ||
            std::abs(double(Flow.mountZ))>1048576 ||
            Flow.dropTarget< -1 || (Flow.dropTarget<=0 && (Flow.dropX || Flow.dropY || Flow.dropZ)) ||
            Flow.shotSlot<0 || Flow.shotCount<0 ||
            (Flow.dispersed && (Flow.shotCount>4096 || Flow.shotSlot>=Flow.shotCount)) ||
            Flow.trajectoryDistance==INT_MIN || !std::isfinite(Flow.critFirepower) || Flow.critFirepower<0. ||
            !std::isfinite(Flow.facingX) || !std::isfinite(Flow.facingY) || !std::isfinite(Flow.facingZ) ||
            std::abs(Flow.facingX)>1.000001 || std::abs(Flow.facingY)>1.000001 || std::abs(Flow.facingZ)>1.000001)
            return Swizzler.Fail(STG_E_INVALIDHEADER);
		if (ReturnMode && (!(ReturnMode&1) || ReturnMode>7 || !Payback)) {
			ReturnMode=0;
			YR_RAW_LINK(Payback)=nullptr;
			return Swizzler.Fail(STG_E_INVALIDHEADER);
		}
		if (FiringOwnerSlot< -2 || (FiringOwnerSlot<0 ? FiringOwnerID!=-1 : FiringOwnerID<=0) ||
			LaunchOwnerSlot< -1 || (LaunchOwnerSlot<0 ? LaunchOwnerID!=-1 : LaunchOwnerID<=0))
			return Swizzler.Fail(STG_E_INVALIDHEADER);
#endif
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		if (NextAnim != NULL) {
			AnimPtrTracker.Add(this);
		}
#endif

		Swizzle_Pointer(&Class);
		Swizzle_Pointer(&YR_RAW_LINK(Payback));
		Swizzle_Pointer(&Warhead);
		Swizzle_Pointer(&YR_RAW_LINK(TarCom));
		Swizzle_Pointer(&WeaponType);
		Swizzle_Pointer(&YR_RAW_LINK(NextAnim));
	}
	return(result);
}

// FUNCTION: GAMEMD 0x0046AFB0
HRESULT STDMETHODCALLTYPE BulletClass::Save(IStream * stream, BOOL cleardirty)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!std::isfinite(Flow.critFirepower) || Flow.critFirepower<0.) return STG_E_INVALIDHEADER;
#endif
	const HRESULT result=BASECLASS::Save(stream, cleardirty);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (SUCCEEDED(result) && Flow.impacts) {
        const auto it=shotContacts.find(this);
        const ULONG count=it==shotContacts.end() ? 0 : ULONG(it->second.size());
        ULONG wrote=0;
        if (count>1048576 || stream->Write(&count,sizeof(count),&wrote)!=S_OK || wrote!=sizeof(count)) return STG_E_WRITEFAULT;
        const ULONG bytes=count*sizeof(Contact);
        if (count && (stream->Write(it->second.data(),bytes,&wrote)!=S_OK || wrote!=bytes)) return STG_E_WRITEFAULT;
    }
#endif
    return result;
}

// FUNCTION: GAMEMD 0x0046AFD0
ULONG STDMETHODCALLTYPE BulletClass::AddRef(void)
{
	COMRefCount++;
	return(InterlockedIncrement(&RefCount));
}

// FUNCTION: GAMEMD 0x0046AFF0
ULONG STDMETHODCALLTYPE BulletClass::Release(void)
{
	COMRefCount--;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// An intercepted projectile may retire without an impact callback.
	if (RefCount==1 && ReturnMode && GameActive && !ScenarioInit) Return_Launcher(PositionCoord);
#endif
	ULONG count = InterlockedDecrement(&RefCount);
	if (count == 0) {
		delete this;
	}
	return(count);
}

// FUNCTION: GAMEMD 0x0046B030
bool BulletClass::Is_Homing(void) const
{
	if (Class->ROT > 0) {
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0046B050
BulletClass * __fastcall Create_Bullet(BulletTypeClass const * type, AbstractClass * target, TechnoClass * payback, int strength, WarheadTypeClass const * warhead, int max_speed, bool bright)
{
	LPVOID unk = NULL;
	if (FAILED(CoCreateInstance(CLSID_BulletClass, NULL, CLSCTX_INPROC_SERVER | CLSCTX_INPROC_HANDLER | CLSCTX_LOCAL_SERVER, IID_IUnknown, &unk))) {
		return(NULL);
	}

	BulletClass * bullet = (BulletClass *)unk;
	bullet->Construct(type, target, payback, strength, warhead, max_speed, bright);
	return(bullet);
}

// FUNCTION: GAMEMD 0x0046B0C0
void BulletClass::Draw_Voxel(VoxelDataStruct const & voxeldata, Matrix3D const & transform, Point2D const & drawpoint, Rect const & cliprect, int frame, ShapeFlags_Type flags, int brightness) const
{
	VoxelLibrary * voxlib = voxeldata.VoxLib;
	MotionLibrary * motlib = voxeldata.MotLib;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!LogicalSurface || !Class) return;
#ifdef YR_UNIT_GLB
	auto* mesh=YR::Glb::Find(Class);
	if (!mesh)
#endif
	{
		if (!voxlib || !voxlib->Get_Layer_Count()) return;
		if (motlib && (motlib->Get_Layer_Count()<voxlib->Get_Layer_Count() ||
			frame<0 || unsigned(frame)>=motlib->Get_Frame_Count())) return;
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A provider can replace either the scheme or the palette. Resolve it
	// exactly once before touching shared voxel scratch, including on a
	// successful projection and on a rejected projection followed by a blit.
	const int original = Class->Color;
	int scheme = original;
	if (ColorSchemes.Count() > 0 && GameExtensions::Battle::Enabled(YR_B_VOXEL_PALETTE)) {
		scheme = GameExtensions::Battle::Scene(YR_B_VOXEL_PALETTE, YR_B_PROJECTILE, ID, Class->Fetch_ID(),
			{drawpoint.X,drawpoint.Y,0}, {frame,0,InheritedColor,0,original,brightness}, original,0,ColorSchemes.Count()-1);
		if (!YR::Display::EffectCurrent(this)) return;
	}
	int mode = 0;
	if (GameExtensions::Battle::Enabled(YR_B_PROJECTILE_PALETTE)) {
		mode = GameExtensions::Battle::Scene(YR_B_PROJECTILE_PALETTE, YR_B_PROJECTILE, ID, Class->Fetch_ID(),
			{drawpoint.X,drawpoint.Y,0}, {frame,0,InheritedColor,0,original,brightness}, 0,0,1);
		if (!YR::Display::EffectCurrent(this)) return;
	}
	auto* drawer = GameExtensions::B3::ProjectileDrawer<ConvertClass>(original,scheme,mode,AnimDrawer,
		[](int index)->ConvertClass* {
			return unsigned(index)<unsigned(ColorSchemes.Count()) && ColorSchemes[index] ?
				ColorSchemes[index]->Converter : nullptr;
		});
	if (!drawer) return;
#ifdef YR_UNIT_GLB
	if (mesh) {
		const int extra=Class->Flat ? DAT_0081AF00 : 0;
		const auto f=ShapeFlags_Type((flags & ~SHAPE_REMAP) | (Class->Flat ? 0x2000 : 0));
		auto& img=YR::Glb::Rigid(*mesh,transform,frame).image;
		YR::Glb::Paint(*mesh,img,drawpoint,cliprect,drawer->Blitter_From_Flags(f),extra,
			Class->Flat ? ZGRAD_GROUND : ZGRAD_90DEG,brightness,0,Map[Coord(Position)].Is_Shrouded());
		return;
	}
#endif
	if (!VoxelDrawSystem::Get_Surface()) return;
	VoxelDrawSystem::Precalculate_Light(voxlib, 0, 0, transform, VoxelCameraMatrix, VoxelLightSource, 3.0f);
#else
	VoxelDrawSystem::Precalculate_Light(voxlib, 0, 0, transform, VoxelLightSource);
#endif
	VoxelDrawSystem::Reset();

	for (unsigned int i = 0; i < voxlib->Get_Layer_Count(); i++) {
		Matrix3D matrix;
		if (motlib != NULL) {
			Matrix3D hva_transform = motlib->Get_Layer_Matrix(i, frame);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (VoxelDrawSystem::Skip_Hidden_HVA(hva_transform)) continue;
#endif
			matrix = transform * hva_transform;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		} else {
			matrix = transform;
#endif
		}
		VoxelDrawSystem::Prep_For_Object(voxlib, i, 0, VoxelCameraMatrix * matrix);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (VoxelDrawSystem::HiddenHVALayers == voxlib->Get_Layer_Count()) return;
#endif
#if defined(YR_X64_DX11)
	// Keep bombs in painter order with the ships below them. Locking the
	// destination for a software blit resolves earlier draws without water tags.
	if (!Class->Flat && flags == SHAPE_ALPHA && YR::Display::Is_Sprite_Capture_Active(LogicalSurface)) {
		YR::Display::VoxelProjectionInput projection{};
		SurfaceRegion projected;
		if (VoxelDrawSystem::Prepare_Dx11_Projection(projection, projected)) {
			const auto bounds = VoxelDrawSystem::Get_Surface()->Get_Rect();
			Rect source = projected.Bounds;
			Rect dest(projected.Point + drawpoint, source.Width, source.Height);
			if (XSurface::Clip_Software_Copy(dest, cliprect, LogicalSurface->Get_Rect(), source, bounds, bounds)
				&& Try_Queue_Voxel_Blit(*LogicalSurface, cliprect, dest.Top_Left(), source, projection,
					drawer->Blitter_From_Flags(flags), 0, ZGRAD_90DEG, brightness, 0)) {
				drawer->Set_Remap(nullptr);
				return;
			}
		}
	}
#endif
	SurfaceRegion region = VoxelDrawSystem::Render();
	int extra = 0;
	ShapeFlags_Type f = ShapeFlags_Type(flags & ~SHAPE_REMAP);
	if (Class->Flat) {
		extra = DAT_0081AF00;
		f = ShapeFlags_Type(f | 0x2000);
	}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	auto* drawer=ColorSchemes[Class->Color]->Converter;
#endif
	Blit_Block(*LogicalSurface, *drawer, *VoxelDrawSystem::Get_Surface(), region.Bounds, region.Point + drawpoint, cliprect, NULL, drawer->Blitter_From_Flags(f), extra, Class->Flat ? ZGRAD_GROUND : ZGRAD_90DEG, brightness, 0, 0);
}

// FUNCTION: GAMEMD 0x0046B260
void BulletClass::Set_Weapon_Type(WeaponTypeClass * weapon)
{
	WeaponType = weapon;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Range = weapon ? weapon->Effects.ProjectileRange : 100000;
	AntiUndergroundShot=weapon && Payback && TarCom && TarCom->Is_Foot() &&
		static_cast<FootClass*>(TarCom)->Layer==LAYER_UNDERGROUND &&
		GameExtensions::Battle::BelowAllowed(*Payback,*static_cast<FootClass*>(TarCom),weapon);
#endif
}

// FUNCTION: GAMEMD 0x0046B270
WeaponTypeClass * BulletClass::Get_Weapon_Type(void) const
{
	return(WeaponType);
}

// FUNCTION: GAMEMD 0x0046B280
void BulletClass::InitScalable(void)
{
	ScalableBullets.Add(this);
	int extra = ScalableBullets.Count() - 5;
	if (extra < 0) {
		extra = 0;
	}
	Class->SetScaledSpawnDelay(Class->SpawnDelay + extra / 3);
}

// FUNCTION: GAMEMD 0x0046B310
void BulletClass::NukeMaker(void)
{
	AbstractClass * target = TarCom;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!target || !WeaponType || !WeaponType->Bullet) return;
#endif
	CellClass * cptr = &Map[target->Center_Coord().As_Cell()];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto sw = MissileIndex >= 0 && MissileIndex < SuperWeaponTypes.Count() ? SuperWeaponTypes[MissileIndex] : nullptr;
	int payload = sw && sw->Powers.Payload != -2 ? sw->Powers.Payload : int(WeaponTypeClass::From_Name("NukePayload"));
	if (payload < 0 || payload >= Weapons.Count() || !Weapons[payload]->Bullet) return;
	auto weapon = Weapons[payload];
#else
	WeaponTypeClass * weapon = Weapons[WeaponTypeClass::From_Name("NukePayload")];
#endif

	BulletTypeClass const * type = weapon->Bullet;
	WarheadTypeClass const * warhead = weapon->WarheadPtr;
	int speed = weapon->MaxSpeed;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (sw && sw->SW.Warhead >= 0 && sw->SW.Warhead < Warheads.Count()) warhead = Warheads[sw->SW.Warhead];
	int damage = sw && sw->SW.Damage != INT_MIN ? sw->SW.Damage : weapon->Attack;
	auto bullet = Create_Bullet(type, target, Payback, damage, warhead, speed, weapon->IsBright);
	if (bullet) {
		bullet->MissileIndex = MissileIndex;
		bullet->FiringOwnerSlot=FiringOwnerSlot;
		bullet->FiringOwnerID=FiringOwnerID;
	}
#else
	BulletClass * bullet = Create_Bullet(type, target, Payback, weapon->Attack, warhead, speed, true);
#endif
	if (bullet != NULL) {
		bullet->Limbo();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bullet->Set_Weapon_Type(weapon);
#else
		bullet->WeaponType = weapon;
#endif
		Coord coord = cptr->Center_Coord();
		coord = coord + Coord(0, 0, WeaponType->Bullet->DetonationAltitude);
		TVelocity3D<double> velocity(DIR_N, DIR_N, -1.0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!bullet->Unlimbo(coord, velocity)) bullet->Delete_Me();
#else
		bullet->Unlimbo(coord, velocity);
#endif
	}
}

// FUNCTION: GAMEMD 0x0046B540
int BulletClass::Fetch_Object_Size(void) const
{
	return(sizeof(*this));
}

// FUNCTION: GAMEMD 0x0046B550
RTTIType BulletClass::Fetch_RTTI(void) const
{
	return(RTTI_BULLET);
}

// FUNCTION: GAMEMD 0x0046B560
HRESULT STDMETHODCALLTYPE BulletClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_BulletClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x0046B5A0
void BulletClass::Assign_Target(AbstractClass * target)
{
	TarCom = target;
}

// FUNCTION: GAMEMD 0x0046B5B0
ObjectTypeClass const * BulletClass::Class_Of(void) const
{
	return(Class);
}

// SYNTHETIC: GAMEMD 0x0046B5C0
// ??_GBulletClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x0046B5E0
// ?Clear@?$DynamicVectorClass@PAVBulletClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x0046B610
// ?ID@?$DynamicVectorClass@PAVBulletClass@@@@UAEHPBQAVBulletClass@@@Z
// TEMPLATE: GAMEMD 0x0046B630
// ?GetItem@?$VectorClass@PAVBulletClass@@@@UBEPAVBulletClass@@H@Z

// TEMPLATE: GAMEMD 0x0046B640
// ??0?$CDTimerClass@VFrameTimerClass@@@@QAE@H@Z

// TEMPLATE: GAMEMD 0x0046B660
// ??8?$VectorClass@PAVBulletClass@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x0046B6A0
// ?Resize@?$VectorClass@PAVBulletClass@@@@UAE_NHPBQAVBulletClass@@@Z
// TEMPLATE: GAMEMD 0x0046B750
// ?Clear@?$VectorClass@PAVBulletClass@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x0046B780
// ?ID@?$VectorClass@PAVBulletClass@@@@UAEHABQAVBulletClass@@@Z
// TEMPLATE: GAMEMD 0x0046B7C0
// ?ID@?$VectorClass@PAVBulletClass@@@@UAEHPBQAVBulletClass@@@Z
// TEMPLATE: GAMEMD 0x0046B7E0
// ?Resize@?$DynamicVectorClass@PAVBulletClass@@@@UAE_NHPBQAVBulletClass@@@Z
// TEMPLATE: GAMEMD 0x0046B890
// ?ID@?$DynamicVectorClass@PAVBulletClass@@@@UAEHABQAVBulletClass@@@Z
// SYNTHETIC: GAMEMD 0x0046B8C0
// ??_G?$VectorClass@PAVBulletClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x0046B910
// ??_G?$DynamicVectorClass@PAVBulletClass@@@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x0046B960
// ??Y?$TVelocity3D@N@@QAEAAV0@ABV0@@Z

// FUNCTION: GAMEMD 0x0046B990
// BulletClass::AddRef

// FUNCTION: GAMEMD 0x0046B9A0
// BulletClass::Release

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace GameExtensions::Battle {
int Spread(const TechnoClass& actor,const BulletClass& p,int slot,int amount,int distance,int range) noexcept {
    if (!Enabled(YR_B_SPREAD) || !p.Class) return amount;
    auto event=Native(YR_B_SPREAD,amount,actor.House,&actor,p.TarCom);
    event.instance=p.Fetch_ID();
    event.type_index=p.Class->Fetch_ID();
    event.kind=slot;
    event.data.path.range=range;
    event.data.path.speed=distance;
    return Reduce(event,0,32767);
}
bool Pitch(const BulletClass& shot,YR_BPointV1 start,YR_BPointV1 destination,
    double& vx,double& vy,double& vz,bool valid) noexcept {
    if (!shot.Class || !shot.Class->IsArcing || !Enabled(YR_B_PITCH)) return false;
    const auto* w=shot.WeaponType;
    const auto* wh=shot.Warhead;
    auto e=Native(YR_B_PITCH,0,shot.Firing_Owner(),shot.Firing_Unit(),shot.TarCom);
    e.kind=valid; e.instance=shot.Fetch_ID(); e.type_index=shot.Class->Fetch_ID();
    e.position=start;
    e.data.flight={destination,vx,vy,vz,w ? w->Fetch_ID() : -1,wh ? wh->Fetch_ID() : -1,
        shot.Strength,shot.MaxSpeed,shot.Class->Name(),w ? w->Name() : nullptr,wh ? wh->Name() : nullptr};
    const auto reply=Decide(e);
    if (reply.value!=YR_B_VELOCITY) return false;
    vx=reply.vx; vy=reply.vy; vz=reply.vz;
    return true;
}
bool Aim(const TechnoClass* a,const AbstractClass* target,int slot,const WeaponTypeClass* w,bool check) noexcept {
    if (a && w && w->WarheadPtr && Enabled(YR_B_HIT_CREDITS) &&
        !HitCredits(*w->WarheadPtr,a,a->House,{},false)) return false;
    if (!Enabled(YR_B_AIM) || !a || !a->TClass || !target || !w || !w->Bullet ||
        unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS || !a->Is_Valid_Weapon_Index(slot)) return true;
    auto e=Native(YR_B_AIM,1,a->House,a,target);
    auto p=a->Fire_Coord(slot,Coord(0,0,0));
    auto q=target->As_Coord();
    e.position={p.X,p.Y,p.Z}; e.instance=slot; e.kind=check;
    e.type_index=w->Bullet->Fetch_ID();
    e.data.flight={{q.X,q.Y,q.Z},0,0,0,w->Fetch_ID(),w->WarheadPtr ? w->WarheadPtr->Fetch_ID() : -1,
        w->Attack,w->MaxSpeed,w->Bullet->Name(),w->Name(),w->WarheadPtr ? w->WarheadPtr->Name() : nullptr};
    return Reduce(e,0,1)!=0;
}
bool Instant(BulletClass& p) noexcept {
    if (!Enabled(YR_B_INSTANT) || !p.Class || !p.Class->IsInvisible || !p.Warhead ||
        p.IsInLimbo || !p.IsActive || p.SpawnNextAnim || p.Warhead->Impact.PreAnim ||
        p.Warhead->Impact.Flash || *p.Warhead=="NUKE") return false;
    auto* actor=p.Firing_Unit();
    auto event=Native(YR_B_INSTANT,0,p.Firing_Owner(),actor,p.TarCom);
    event.instance=p.Fetch_ID();
    event.type_index=p.Class->Fetch_ID();
    event.position={p.PositionCoord.X,p.PositionCoord.Y,p.PositionCoord.Z};
    event.data.combat.weapon=p.WeaponType ? p.WeaponType->Fetch_ID() : -1;
    event.data.combat.warhead=p.Warhead->Fetch_ID();
    if (!Reduce(event,0,1)) return false;
    // The firing site relinquishes the bullet. Do not also schedule an AI
    // pass or resolve a pre-impact animation on the same frame.
    p.Mark();
    GameExtensions::B3::EndFlight<YR::Common::Combat::Engine::Identity>(p,true);
    return true;
}
}
#endif
