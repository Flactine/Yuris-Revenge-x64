// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b_native.h"
#include "particle.h"
#include "ptype.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/rule_views.h"
#include "game/extensions/shield_break.h"
#include "game/extensions/unit_hull.h"
#include "game/ares_requirements.h"
#include "houstype.h"
#endif
#include "_map.h"
#include "geometry.h"
#include "combat.h"
#if defined(YR_X64_DX11)
#include "game/water_impacts.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/engine_combat.h"
#include "game/common_counts.h"
#include "game/extensions/yrpp_b_native.h"
#include "animtype.h"
#include "game/extensions/directional_hit.h"
#include "game/extensions/counter_runtime.h"
#endif
#include "_rtti.h"
#include "_rules.h"
#include "_tactica.h"
#include "aircraft.h"
#include "anim.h"
#include "bound.h"
#include "building.h"
#include "builtype.h"
#include "ccrand.h"
#include "cell.h"
#include "globals.h"
#include "goptions.h"
#include "incdec.h"
#include "infantry.h"
#include "infatype.h"
#include "inline.h"
#include "isotype.h"
#include "mouse.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/cell_spread.h"
#include <unordered_set>
#include "game/extensions/unit_runtime.h"
#include "game/extensions/sea_coverage.h"
#include "game/extensions/rules_session.h"
#include "game/extensions/sling_index.h"
#include "game/ares_emp.h"
#include "game/ares_operator.h"
#include "game/extensions/techno_policy.h"
#endif
#include "overtype.h"
#include "ovrlight.h"
#include "partsys.h"
#include "psystype.h"
#include "rules.h"
#include "scenario.h"
#include "stimer.h"
#include "tactical.h"
#include "team.h"
#include "teamtype.h"
#include "tiberium.h"
#include "unit.h"
#include "unittype.h"
#include "vanim.h"
#include "vein.h"
#include "warhead.h"
#include "mph.hh"
#include <windef.h>

// SYNTHETIC: GAMEMD 0x00488F70 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x00488F90 SYMBOL
// _$E44
// SYNTHETIC: GAMEMD 0x00488FC0 SYMBOL
// _$E47
// SYNTHETIC: GAMEMD 0x00488FE0 SYMBOL
// _$E50
// SYNTHETIC: GAMEMD 0x00489000 SYMBOL
// _$E53
// SYNTHETIC: GAMEMD 0x00489020 SYMBOL
// _$E56
// SYNTHETIC: GAMEMD 0x00489040 SYMBOL
// _$E59
// SYNTHETIC: GAMEMD 0x00489060 SYMBOL
// _$E62
// SYNTHETIC: GAMEMD 0x004890A0 SYMBOL
// _$E65
// SYNTHETIC: GAMEMD 0x004890D0 SYMBOL
// _$E68
// SYNTHETIC: GAMEMD 0x00489100 SYMBOL
// _$E71
// SYNTHETIC: GAMEMD 0x00489130 SYMBOL
// _$E74
// SYNTHETIC: GAMEMD 0x00489140 SYMBOL
// _$E77
// SYNTHETIC: GAMEMD 0x00489160 SYMBOL
// _$E80

static int DamageAfterArmor(int,WarheadTypeClass const*,ArmorType,int,bool=false);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
thread_local const WarheadTypeClass* particleOrigin;
struct ParticleOrigin {
    const WarheadTypeClass* old;
    explicit ParticleOrigin(const WarheadTypeClass* wh) : old(particleOrigin) { particleOrigin=wh; }
    ~ParticleOrigin() { particleOrigin=old; }
};
}
extern Rect TacticalDimensions;
bool GameExtensions::Battle::LightStyle(const WarheadTypeClass* wh,YR_BPointV1 p,int damage,
	bool detail,bool fps,unsigned& flags) noexcept
{
	if (!Enabled(YR_B_LIGHT_STYLE)) return detail;
	auto e=Native(YR_B_LIGHT_STYLE,-1);
	e.type_index=wh ? wh->Fetch_ID() : -1;
	e.position=p;
	e.data.scene.frame=Options.DetailLevel;
	e.data.scene.layer=detail;
	e.data.scene.resource=damage;
	e.data.scene.flags=int(flags);
	e.data.scene.brightness=fps;
	e.data.scene.type_name=wh ? wh->Name() : nullptr;
	const auto r=Decide(e);
	if (r.value<0) return detail;
	if (!r.value || r.vx==1. || (r.vx>0. && Sim_Random_Pick(0,999999)<r.vx*1000000.)) return false;
	if (r.value==2) flags=(flags&~15u)|1u;
	return true;
}
bool GameExtensions::Battle::AllowFlash(unsigned kind,const WarheadTypeClass* wh,
    YR_BPointV1 p,int damage,unsigned flags) noexcept
{
    if (!Enabled(YR_B_FLASH)) return true;
    auto e=Native(YR_B_FLASH,1);
    e.kind=kind;
    e.type_index=wh ? wh->Fetch_ID() : -1;
    e.position=p;
    e.data.scene.frame=Options.DetailLevel;
    e.data.scene.resource=damage;
    e.data.scene.flags=int(flags);
    if (kind==YR_B_SHAKE) {
        Point2D pixel{};
        e.data.scene.layer=TacticalMap ? int(TacticalMap->Coord_To_Pixel(Coord(p.x,p.y,p.z),pixel)) : -1;
        e.data.scene.palette=TacticalMap && pixel.X>=0 && pixel.Y>=0 &&
            pixel.X<TacticalDimensions.Width && pixel.Y<TacticalDimensions.Height;
    }
    e.data.scene.type_name=wh ? wh->Name() : nullptr;
    return Reduce(e,0,1)!=0;
}
bool GameExtensions::Battle::AllowAlpha(const ObjectClass& obj) noexcept
{
    const bool particle=obj.Fetch_RTTI()==RTTI_PARTICLE;
    if (!particle && obj.Fetch_RTTI()!=RTTI_PARTICLESYSTEM) return true;
    const auto* type=obj.Class_Of();
    if (!type) return true;
    const auto* system=particle ? static_cast<const ParticleClass&>(obj).System :
        &static_cast<const ParticleSystemClass&>(obj);
    const auto* origin=particleOrigin && system && system->Class==particleOrigin->Particle ? particleOrigin : nullptr;
    if (!RuleViews::AllowParticleAlpha(particle ? type->Name() : nullptr,origin ? origin->Name() : nullptr,Options.DetailLevel)) return false;
    if (!Enabled(YR_B_ALPHA)) return true;
    auto e=Native(YR_B_ALPHA,1,system ? system->OwnerHouse : nullptr,system ? system->Source_Object() : nullptr);
    e.kind=particle ? YR_B_PARTICLE : YR_B_SYSTEM;
    e.instance=obj.Fetch_ID();
    e.type_index=particle ? -1 : type->Fetch_ID();
    const auto coord=obj.Get_Coord();
    e.position={coord.X,coord.Y,coord.Z};
    e.data.scene.frame=Options.DetailLevel;
    e.data.scene.type_name=type->Name();
    e.data.scene.resource=particleOrigin && system && system->Class==particleOrigin->Particle ?
        particleOrigin->Fetch_ID() : -1;
    return Reduce(e,0,1)!=0;
}
int GameExtensions::Battle::EstimateDamage(int raw,const WarheadTypeClass* wh,
    const TechnoClass& t,int distance) noexcept
{
    return Scen && Rule && !Scen->Special.IsInert && wh && t.TClass && raw
        ? DamageAfterArmor(raw,wh,t.TClass->Armor,distance) : 0;
}
void GameExtensions::Battle::CombatPreview(const TechnoClass* victim,const TechnoClass* source,
    const HouseClass* owner,const WarheadTypeClass* wh,int raw,int distance) noexcept
{
    if (!Enabled(YR_B_ALERT_PREVIEW) || raw<=0 || !wh || !Scen || !Rule || Scen->Special.IsInert ||
        !victim || !victim->House || !victim->House->Is_Player_Control() || !victim->TClass ||
        !victim->IsActive || victim->IsInLimbo || victim->Strength<=0) return;
    // A local listener must never cause an extra synchronized armor callback.
    PreviewNotice(victim,source,owner,wh,EstimateDamage(raw,wh,*victim,distance));
}
#endif

// FUNCTION: GAMEMD 0x00489180
int Modify_Damage(int damage, WarheadTypeClass const * warhead, ArmorType armor, int distance)
{
	if (!damage || Scen->Special.IsInert || warhead == NULL) return(0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Battle::Enabled(YR_B_ARMOR))
		damage=GameExtensions::Battle::Damage(YR_B_ARMOR,nullptr,nullptr,nullptr,damage,
			warhead->Fetch_ID(),distance,int(armor));
    if (damage<0 && GameExtensions::Battle::Enabled(YR_B_SIGNED_ARMOR)) {
        using namespace GameExtensions::Battle;
        auto e=Native(YR_B_SIGNED_ARMOR,0,nullptr);
        e.owner.generation=YR::Common::Scenario().generation;
        e.data.signed_damage={damage,warhead->Fetch_ID(),int(armor),distance};
        if (Reduce(e,0,1)) return DamageAfterArmor(damage,warhead,armor,distance,true);
    }
#endif
    return DamageAfterArmor(damage,warhead,armor,distance);
}

static int DamageAfterArmor(int damage,WarheadTypeClass const* warhead,ArmorType armor,int distance,bool signedScale)
{
	if (damage < 0 && !signedScale) {
		if (distance < 8) return(damage);
		return(0);
	}

	float fdamage = (float)damage;
	float fmin = fdamage * warhead->PercentAtMax;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (signedScale) {
        // Preserve both native truncation points. Avoid negating INT_MIN
        // and avoid converting out-of-range products to signed integers.
        const auto truncate=[](double v) {
            if (v!=v) return 0;
            return v>=INT_MAX ? INT_MAX : v<=-INT_MAX ? -INT_MAX : int(v);
        };
        const int span=truncate(warhead->SpreadFactor*256.0f);
        if (span && fmin!=fdamage)
            damage=truncate((fdamage-fmin)*float(int64_t(span)-distance)/span+fmin);
        return (std::min)(truncate(damage*warhead->Versus(armor)),int(Rule->MaxDamage));
    }
#endif
	int spread = (int)(warhead->SpreadFactor * 256.0f);
	if (fmin != fdamage && spread) {
		damage = (int)((fdamage - fmin) * (spread - distance) / spread + fmin);
	}

	damage = MAX(damage, 0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	damage = (int)(damage * warhead->Versus(armor));
#else
	damage = (int)(damage * warhead->Modifier[armor]);
#endif
	return(MIN(damage, Rule->MaxDamage));
}

// FUNCTION: GAMEMD 0x00489270
void Chain_Reaction_Damage(Cell const & cell)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (unsigned(cell.X) >= MAP_CELL_W || unsigned(cell.Y) >= MAP_CELL_H || !Map.Is_Valid(cell)) return;
	auto &tile = Map[cell];
	if (tile.Overlay < 0 || tile.OverlayData <= 1 || !OverlayTypes[tile.Overlay]->IsChainReaction) return;
	const int id = tile.Tiberium_Type_Here();
	if (id < 0 || id >= Tiberiums.Count() || Scen->RandomNumber(0, 99) >= 5 * tile.OverlayData) return;
	const auto *ore = Tiberiums[id];
	const int levels = tile.OverlayData / 2;
	const auto *warhead = ore->ExplosionWarhead ? ore->ExplosionWarhead : Rule->C4Warhead;
	const auto pos = tile.Center_Coord();
	tile.Reduce_Tiberium(levels); // also schedules regrowth of previously full cells
	const auto power = static_cast<long long>(ore->Power) * levels;
	if (warhead && power > 0) {
		const int damage = power > INT_MAX ? INT_MAX : int(power);
		if (const auto *anim = Combat_Anim(damage > INT_MAX / 4 ? INT_MAX : damage * 4, warhead, tile.Land_Type(), pos))
			Mark_Bright_Anim(new AnimClass(anim, pos, 0, 1, ShapeFlags_Type(0x600), 0), warhead);
		Explosion_Damage(pos, damage, nullptr, warhead, false);
	}
	if (!Rule->ChainReactionAnim) return;
	// Independent delayed propagation for each of the eight adjacent ore cells.
	for (int dir = 0; dir < 8; ++dir) {
		const Cell next = ::Adjacent_Cell(cell, FacingType(dir));
		if (unsigned(next.X) >= MAP_CELL_W || unsigned(next.Y) >= MAP_CELL_H || !Map.Is_Valid(next)) continue;
		auto &neighbor = Map[next];
		if (neighbor.OverlayData > 2 && neighbor.Tiberium_Type_Here() != TIBERIUM_NONE && Scen->RandomNumber(0, 99) < 80)
			new AnimClass(Rule->ChainReactionAnim, neighbor.Center_Coord(), Scen->RandomNumber(15, 120), 1, ShapeFlags_Type(0x600), 0);
	}
#endif
}

namespace Unsorted { extern Cell CellSpreadTable[]; }

struct DamageGroup {
	ObjectClass *Target;
	int Distance;
};

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
int GameExtensions::Battle::MapImpact(const WarheadTypeClass& wh,const TechnoClass* source,
	const HouseClass* owner,YR_BPointV1 at,int damage)
{
	const bool mapPolicy=Enabled(YR_B_MAP_IMPACT);
	const bool money=Enabled(YR_B_HIT_CREDITS);
	if (!Scen || Scen->Special.IsInert || (!mapPolicy && !money) ||
		unsigned(at.x)>=MAP_CELL_W*CELL_LEPTON_W || unsigned(at.y)>=MAP_CELL_H*CELL_LEPTON_H) return -1;
	const auto cell=Coord(at.x,at.y,at.z).As_Cell();
	if (!Map.Is_Valid(cell)) return -1;
	if (money) HitCredits(wh,source,owner,at,true);
	if (!mapPolicy) return -1;
	auto e=Native(YR_B_MAP_IMPACT,0,owner ? owner : source ? source->House : nullptr,source);
	e.position=at;
	e.type_index=wh.Fetch_ID();
	const auto& light=Scen->NormalLighting;
	e.data.map_impact={wh.Name(),-1.,damage,CRATE_COUNT,Scen->AmbientLight,
		light.RedTint,light.GreenTint,light.BlueTint};
	YR_BMapChangeV1 out{};
	const auto sample=+[] { return Random_Double(0.,1.); };
	if (!ChooseMapChange(e,Scen->RandomNumber.Valid_State() && !Scen->RandomNumber.unknown_00 ?
		sample : nullptr,out)) return -1;
	if (out.crate>=0 && TacticalMap && Rule && Rule->WoodCrateImg && Rule->WaterCrateImg &&
		Map.In_Radar(cell)) Map.PlacePowerupCrate(cell,out.crate);
	if (out.ambient>=0 || out.red>=0 || out.green>=0 || out.blue>=0) MapLighting(out);
	return out.ore;
}

// Once per opted-in detonation, before wall chains and native damage.
// Damage hits cannot supply this set: they are capped, filtered, and
// process aircraft first. Visit only the affected cells and air bins.
// No per-frame index; deduplication lasts only for this non-mutating
// query and ammo write. Never sort or issue callbacks in hash order.
static bool FieldAmmo(const Coord& center, int damage, TechnoClass* source,
                      const WarheadTypeClass& wh, HouseClass* owner, int mode)
{
	using namespace GameExtensions::Battle;
	const bool flat=mode==YR_B_FIELD_CYLINDER;
	const double radius=double(wh.SpreadFactor)*CELL_LEPTON_W;
	const auto origin=center.As_Cell();
	const int rings=AreaDamage::Radius(wh.SpreadFactor);
	std::optional<std::unordered_set<int>> seen;
	bool changed=false;
	auto visit=[&](TechnoClass& unit,CellClass* tile) {
		if (!unit.IsActive || !unit.IsDown || unit.IsInLimbo || unit.Strength<=0 ||
			!unit.TClass || unit.TClass->MaxAmmo<=0 || unit.Ammo<0) return;
		const bool building=unit.Fetch_RTTI()==RTTI_BUILDING;
		if (building && (!tile || static_cast<BuildingClass&>(unit).Class->IsInvisibleInGame)) return;
		const Coord point=building ? tile->Center_Coord() : unit.PositionCoord;
		const double dx=double(point.X)-center.X,dy=double(point.Y)-center.Y;
		const double dz=flat ? 0. : double(point.Z)-center.Z;
		double squared=dx*dx+dy*dy+dz*dz;
		double reach=radius;
		if (building && tile->CellID==origin) {
			if (-dz<=LEVEL_LEPTON_H) squared=0.;
			else reach+=LEVEL_LEPTON_H;
		}
		if (!tile && unit.Fetch_RTTI()==RTTI_AIRCRAFT) squared*=.25;
		if (squared>reach*reach) return;
		if (!seen) seen.emplace();
		if (!seen->insert(unit.Fetch_ID()).second) return;
		if (ImpactAmmo(mode,unit,source,owner,wh,damage,int(std::sqrt(squared)),
			{center.X,center.Y,center.Z},{},YR_B_FIELD_AMMO)) changed=true;
	};
	AreaDamage::Cells cells(origin,rings);
	Cell at;
	while (cells.Next(at)) {
		if (!Map.Is_Valid(at)) continue;
		auto& tile=Map[at];
		auto* deck=tile.Cell_Bridge_Occupier();
		for (auto* item=tile.Cell_Occupier();item || deck;item=item->Next) {
			if (!item) { item=deck; deck=nullptr; }
			if (item->Is_Techno()) visit(*static_cast<TechnoClass*>(item),&tile);
		}
	}
	const int extent=(std::max)(1,AreaDamage::Radius(wh.SpreadFactor*2.f));
	const int lo=AircraftTracker.GetVectorIndex(Cell(origin.X-extent,origin.Y-extent));
	const int hi=AircraftTracker.GetVectorIndex(Cell(origin.X+extent,origin.Y+extent));
	for (int y=lo/20;y<=hi/20;++y) {
		for (int x=lo%20;x<=hi%20;++x) {
			auto& bin=AircraftTracker.TrackerVectors[x+y*20];
			for (int i=0;i<bin.Count();++i) if (bin[i]) visit(*bin[i],nullptr);
		}
	}
	return changed;
}
#endif

// FUNCTION: GAMEMD 0x00489280
int __fastcall Explosion_Damage(
	Coord const &coord,
	int strength,
	TechnoClass *source,
	WarheadTypeClass const *warhead,
	bool chain,
	HouseClass *house)
{
	int distance;
	ObjectClass *object;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AreaDamage::Hits groups;
	const GameExtensions::Directional::ImpactArt* impactArt=nullptr;
	const auto* projectile=GameExtensions::Directional::Explosion::Take(&impactArt);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (warhead && GameExtensions::Battle::Enabled(YR_B_AREA))
		strength=GameExtensions::Battle::Damage(YR_B_AREA,source,nullptr,house,strength,
			warhead->Fetch_ID(),0);
#endif
#else
	DynamicVectorClass<DamageGroup *> groups;
#endif
	int i;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* policy=warhead ? GameExtensions::RuleViews::Impact(warhead->Name()) : nullptr;
	HouseClass* researcher=nullptr;
	if (policy) {
		if (policy->reverse==PH_RESEARCH_ATTACKER_OR_HOUSE) researcher=source && source->House ? source->House : house;
		else if (policy->reverse==PH_RESEARCH_ATTACKER) researcher=source ? source->House : nullptr;
		else if (policy->reverse==PH_RESEARCH_HOUSE) researcher=house;
	}
	if (researcher && (!researcher->Class || researcher->Class->IsMultiplayPassive)) researcher=nullptr;
	if (!warhead || Scen->Special.IsInert) return 1;
	const int oreLevels=GameExtensions::Battle::MapImpact(*warhead,source,house,
		{coord.X,coord.Y,coord.Z},strength);
	const auto sea=GameExtensions::Sea::unified && GameExtensions::RulesActive() ?
		GameExtensions::Sea::Impact(warhead) : GameExtensions::Sea::ImpactRule{};
	const bool seaPulse=sea.rise && sea.frames!=0;
	const bool ordinary=strength || warhead->AllowZeroDamage || warhead->EMPDuration || warhead->CurtainDuration || researcher;
	bool fieldHit=false;
	int fieldMode=0;
	if (warhead->SpreadFactor>0 && std::isfinite(warhead->SpreadFactor) &&
		GameExtensions::Battle::Enabled(YR_B_FIELD_AMMO) && Map.Is_Valid(coord.As_Cell())) {
		using namespace GameExtensions::Battle;
		auto query=Native(YR_B_FIELD_AMMO,0,house ? house : source ? source->House : nullptr,source);
		query.kind=YR_B_FIELD_QUERY;
		query.position={coord.X,coord.Y,coord.Z};
		query.data.impact_ammo.warhead=warhead->Fetch_ID();
		query.data.impact_ammo.spread=warhead->SpreadFactor;
		query.data.impact_ammo.damage=strength;
		fieldMode=Reduce(query,0,YR_B_FIELD_CYLINDER);
		if (fieldMode) fieldHit=FieldAmmo(coord,strength,source,*warhead,house,fieldMode);
	}
	const bool timing=GameExtensions::Battle::Enabled(YR_B_TARGET_TIMING);
	const bool triggerHit=GameExtensions::Battle::Enabled(YR_B_TRIGGER_PLAN);
	GameExtensions::Battle::BlastDraws hitDraws;
	hitDraws.center={coord.X,coord.Y,coord.Z};
	hitDraws.positioned=true;
	bool critical=false;
	if (GameExtensions::Battle::MayDetonateCritical(*warhead)) {
		const YR::Common::Combat::Engine::Identity criticalSource(source);
		critical=GameExtensions::Battle::BeginCriticalBlast(hitDraws,{coord.X,coord.Y,coord.Z},source,house,*warhead,strength,projectile);
		if (source && !criticalSource.Matches(source)) source=nullptr;
	}
	const bool release=GameExtensions::Battle::Enabled(YR_B_HIT_RELEASE) || GameExtensions::Battle::Enabled(YR_B_HIT_CHANGE);
	bool areaAmmo=false;
	if (!fieldMode && warhead->SpreadFactor>0 && GameExtensions::Battle::Enabled(YR_B_SPREAD_AMMO) &&
		GameExtensions::Battle::Enabled(YR_B_IMPACT_AMMO)) {
		using namespace GameExtensions::Battle;
		auto ask=Native(YR_B_SPREAD_AMMO,0,house ? house : source ? source->House : nullptr,source);
		ask.position={coord.X,coord.Y,coord.Z};
		ask.data.impact_ammo.warhead=warhead->Fetch_ID();
		ask.data.impact_ammo.spread=float(warhead->SpreadFactor);
		ask.data.impact_ammo.damage=strength;
		areaAmmo=Reduce(ask,0,1)!=0;
	}
	const bool fracture=GameExtensions::Shield::ProbesBreak(*warhead);
	// A pure surfacing pulse needs the victim list, not an ordinary blast.
	// Preserve zero-damage suppression for unrelated recipients and effects.
	const bool effectsOnly=!ordinary && !areaAmmo && !critical;
	if (effectsOnly && !fracture && !seaPulse) return fieldHit ? 0 : 1;
#else
	if (!strength || Scen->Special.IsInert || warhead == 0) {
		return 1;
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (ordinary && GameExtensions::Battle::Enabled(YR_B_AREA_VIEW)) {
        using namespace GameExtensions::Battle;
        auto* owner=house ? house : source ? source->House : nullptr;
        if (owner && !owner->IsDefeated) {
            auto e=Native(YR_B_AREA_VIEW,0,owner,source);
            e.position={coord.X,coord.Y,coord.Z};
            e.data.combat.warhead=warhead->Fetch_ID();
            e.data.combat.weapon=-1;
            e.type_index=warhead->Fetch_ID();
            e.instance=strength;
            const auto r=Decide(e);
            // Dispatch exactly once before local-view predicates. Never run
            // policy code or draw random numbers inside the player branches.
            if (r.value==1) {
                if (r.dy==-1) {
                    // Each enemy has an independent MapIsClear flag. Only a
                    // whole-map order needs the native house registry.
                    for (int i=0;i<Houses.Count();++i) {
                        auto* h=Houses[i];
                        if (h && h!=owner && !h->IsDefeated && !h->SpySatActive && !owner->Is_Ally(h))
                            Map.Reshroud(h);
                    }
                } else if (r.dy>0 && PlayerPtr && !PlayerPtr->IsDefeated && !PlayerPtr->SpySatActive &&
                    !owner->Is_Player_Control() && !owner->Is_Ally(PlayerPtr)) {
                    const auto at=coord.As_Cell();
                    if (CoverDisk(at.X,at.Y,r.dy)) Map.Flag_To_Redraw(GS_REDRAW_ALL);
                }
                if (r.dx==-1) Map.Reveal(owner);
                else if (r.dx>0 && PlayerPtr && !PlayerPtr->IsDefeated && !PlayerPtr->IsVisionary &&
                    (owner->Is_Player_Control() || owner->Is_Ally(PlayerPtr))) {
                    Coord at=coord;
                    Map.RevealArea2(&at,r.dx,owner,false,false,false,true,false);
                    Map.Flag_To_Redraw(GS_REDRAW_ALL);
                }
            }
        }
    }
	const int rings = AreaDamage::Radius(warhead->SpreadFactor);
	HouseClass *curtainOwner = warhead->CurtainDuration && source && source->House ? source->House : house;
	int range = (int)(warhead->SpreadFactor * 256.0f);
#else
	int range = (int)(warhead->SpreadFactor * 256.0f);
#endif
	bool crush = false;

	if (warhead == Rule->CrushWarhead) {
		crush = true;
	}

	Cell cell = coord.As_Cell();
	CellClass *cptr = &Map[cell];
	bool isbridge = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	bool hit = fieldHit;
#else
	bool hit = false;
#endif
	bool blocked = false;
	bool close = true;

	if (warhead->SpreadFactor > 0.5f) {
		close = false;
	}

	int cell_height = Map.Get_Height_GL(cell);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int shape=0;
	if (warhead->SpreadFactor>0 && GameExtensions::Battle::Enabled(YR_B_BLAST_SHAPE)) {
		using namespace GameExtensions::Battle;
		auto e=Native(YR_B_BLAST_SHAPE,0,house ? house : source ? source->House : nullptr,source);
		e.type_index=warhead->Fetch_ID();
		e.position={coord.X,coord.Y,coord.Z};
		e.data.hit_policy.warhead=warhead->Name();
		e.data.hit_policy.amount=strength;
		shape=Reduce(e,0,YR_B_BLAST_CYLINDER|YR_B_BLAST_SKIP_AIR|YR_B_BLAST_SKIP_GROUND);
	}
	const bool flat=(shape&YR_B_BLAST_CYLINDER)!=0;
	const bool nativeEffects=flat && (warhead->EMPDuration || warhead->CurtainDuration);
	// A cylinder can admit additional footprint cells. Record native
	// eligibility before the hit cap selects the closest projected cells.
	std::optional<std::unordered_set<int>> spherical, expandedHulls;
	auto remember=[&](ObjectClass* target,int d) {
		if (d<=range) {
			if (!spherical) spherical.emplace();
			spherical->insert(target->Fetch_ID());
		}
	};
	auto projected=[&](Coord point) {
		if (flat) point.Z=coord.Z;
		return point;
	};
	const bool trackedAir = warhead->Affects_Air(coord.Z - cell_height, cptr->IsUnderBridge, Rule->DamageAirConsiderBridges);
	// Exact eligibility and distance are shared by spatially indexed sling candidates.
	auto collectPayload=[&](ObjectClass* candidate) {
		if (candidate->Fetch_RTTI()!=RTTI_UNIT) return;
		auto& carrier=*static_cast<UnitClass*>(candidate);
		if (carrier.LiftedUnit<0 || carrier.IsInLimbo || !carrier.IsActive ||
			!carrier.IsDown || carrier.Strength<=0 || !warhead->MaxAffect) return;
		auto* link=TargetTracker.Find_Index(carrier.LiftedUnit);
		if (!link || !link->Data || link->Data->Fetch_RTTI()!=RTTI_UNIT) return;
		auto* cargo=static_cast<UnitClass*>(link->Data);
		if (cargo->Transporter!=&carrier || !cargo->IsInLimbo || !cargo->IsActive ||
			!cargo->Class || cargo->Strength<=0 || !GameExtensions::Units::IsPayload(*cargo)) return;
		if (cargo==source && !GameExtensions::AreaDamageAllowsSelf(cargo->Class->DamageSelf,
			GameExtensions::WarheadPolicy::AllowDamageOnSelf(warhead),crush)) return;
		if (Scen->Special.IsHarvesterImmune && Rule->HarvesterUnit.Is_In_List(cargo->Class)) return;
		const auto point=GameExtensions::Units::SlingPosition(carrier);
		const int d=coord.Distance_To(projected(point));
		if (nativeEffects) remember(cargo,coord.Distance_To(point));
		if (d>range) return;
		if (close && d<0x55 && cargo->IsIronCurtained() && !cargo->ForceShielded &&
			GameExtensions::Battle::Protection(*cargo,warhead,source,house,strength)<=0) blocked=true;
		groups.Add(cargo,d,1,warhead->CurtainDuration!=0,carrier.Fetch_ID());
	};
	if (trackedAir) {
#else
	if (cell_height < coord.Z) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Visit each overlapping aircraft bin once, including off-diagonal
		// bins outside the small native stencil. Do not drain shared scratch.
		const int extent = MAX(1, rings);
		const int lo = AircraftTracker.GetVectorIndex(Cell(cell.X - extent, cell.Y - extent));
		const int hi = AircraftTracker.GetVectorIndex(Cell(cell.X + extent, cell.Y + extent));
		for (int y = lo / 20; y <= hi / 20; ++y) {
			for (int x = lo % 20; x <= hi % 20; ++x) {
				auto& bin = AircraftTracker.TrackerVectors[x + y * 20];
				for (int index = 0; index < bin.Count(); ++index) {
					auto* techno = bin[index];
					if (!techno || !techno->IsActive || !techno->IsDown || techno->Strength <= 0) continue;
					collectPayload(techno);
					if (techno == source && !GameExtensions::AreaDamageAllowsSelf(
						source->Techno_Type_Class()->DamageSelf,
						GameExtensions::WarheadPolicy::AllowDamageOnSelf(warhead), false)) continue;
					distance = coord.Distance_To(projected(techno->PositionCoord));
					if (distance > range) continue;
					if (nativeEffects) remember(techno,coord.Distance_To(techno->PositionCoord));
					if (close && distance < 0x55 && techno->IsIronCurtained() && !techno->ForceShielded &&
						GameExtensions::Battle::Protection(*techno,warhead,source,house,strength)<=0) blocked = true;
					groups.Add(techno, distance, warhead->MaxAffect, warhead->CurtainDuration != 0);
				}
			}
		}
#else
		AircraftTracker.FillCurrentVector(
			cptr, (int)warhead->SpreadFactor);

		TechnoClass *techno;
		while ((techno = AircraftTracker.Get()) != 0) {
			if (techno->IsActive &&
				techno->IsDown &&
				techno->Strength > 0) {
				distance = coord.Distance_To(techno->PositionCoord);

				if (distance <= range) {
					if (close &&
						distance < 0x55 &&
						techno->IsIronCurtained() &&
						!techno->ForceShielded) {
						blocked = true;
					}

					DamageGroup *group = new DamageGroup;
					group->Target = techno;
					group->Distance =
						coord.Distance_To(techno->PositionCoord);
					groups.Add(group);
				}
			}
		}
#endif
	}

	if (cptr->IsUnderBridge &&
		coord.Z > Map.Get_Height_GL(coord) +
			BRIDGE_LEPTON_HEIGHT / 2) {
		isbridge = true;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AreaDamage::Cells cells(cell, rings);
	Cell tcell;
	while (cells.Next(tcell)) {
		const int m = tcell == cell ? 0 : 1;
		if (!Map.Is_Valid(tcell)) continue;
#else
	int rings = (int)(warhead->SpreadFactor + 0.99);

	for (int m = 0; m < MapClass::RadiusCount[rings]; m++) {
		Cell tcell = cell + Unsorted::CellSpreadTable[m];
#endif
		cptr = &Map[tcell];

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if ((strength || warhead->AllowZeroDamage) && cptr->Overlay != -1) {
#else
		if (cptr->Overlay != -1) {
#endif
			OverlayTypeClass *overlay = OverlayTypes[cptr->Overlay];

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Same spread cells as the native chain. A replacement amount
			// never also starts a second, random ore chain on this tile.
			if (oreLevels>=0 && overlay->IsTiberium) {
				if (oreLevels && TacticalMap) cptr->Reduce_Tiberium(oreLevels);
			} else
#endif
			if (overlay->IsChainReaction &&
				(!overlay->IsTiberium ||
				 warhead->IsTiberiumDestroyer) &&
				chain) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				Chain_Reaction_Damage(tcell);
#else
				cptr->Reduce_Tiberium(strength / 10);
#endif
			}

			if (overlay->IsWall) {
				if (warhead->WallAbsoluteDestroyer) {
					cptr->Reduce_Wall(-1);
				} else if (
					warhead->IsWallDestroyer ||
					(warhead->IsWoodDestroyer &&
					 overlay->Armor == ARMOR_WOOD)) {
					cptr->Reduce_Wall(strength);
				}
			}

			if (cptr->Overlay == -1) {
				cptr->BecomeUntargetable();
			}
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// The deck and ground have independent occupant chains. Keep the
		// original 3D distance test and process terrain only once per cell.
		ObjectClass* heads[]={cptr->Cell_Occupier(),cptr->Cell_Bridge_Occupier(),
			GameExtensions::Hull::At(cptr->CellID,false,true),GameExtensions::Hull::At(cptr->CellID,true,true)};
		int chain=0;
		// Virtual hull cells are singletons. Never follow Next into the origin's chain.
		for (object=heads[0];chain<4;object=chain<2 ? object->Next : nullptr) {
			while (!object && ++chain<4) object=heads[chain];
			if (!object) break;
			// During takeoff a tracked aircraft can still be linked to its cell.
			// The bin pass already considered it. Don't consume another hit.
			if (trackedAir && object->Is_Techno() &&
				static_cast<TechnoClass *>(object)->GetLastFlightMapCoords() != CELL_NONE) continue;
#else
		object = cptr->Cell_Occupier(isbridge);

		for (; object; object = object->Next) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			collectPayload(object);
			const bool selfDamageAllowed = object != source || GameExtensions::AreaDamageAllowsSelf(
				source->Techno_Type_Class()->DamageSelf,warhead &&
				GameExtensions::WarheadPolicy::AllowDamageOnSelf(warhead),crush);
#else
			const bool selfDamageAllowed = object != source ||
				source->Techno_Type_Class()->DamageSelf || crush;
#endif
			if (selfDamageAllowed && object->IsActive) {
				if (object->Fetch_RTTI() == RTTI_UNIT &&
					Scen->Special.IsHarvesterImmune) {
					if (Rule->HarvesterUnit.Is_In_List(
							(UnitTypeClass *)object->Class_Of())) {
						continue;
					}
				}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				DamageGroup item{object, 0};
				DamageGroup* group = &item;
#else
				DamageGroup *group = new DamageGroup;
				group->Target = object;
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const bool building=object->Fetch_RTTI()==RTTI_BUILDING;
				const auto hull=object->Fetch_RTTI()==RTTI_UNIT ?
					GameExtensions::Hull::Hits(*static_cast<UnitClass*>(object)) : GameExtensions::Hull::Damage{};
				Coord point=building ? cptr->Center_Coord() : object->Target_Coord();
				if (hull.enabled) {
					const Coord center=cptr->Center_Coord();
					point.X=center.X;
					point.Y=center.Y;
				}
				auto radiusTo=[&](const Coord& to) {
					if (building && !m)
						return coord.Z-to.Z>LEVEL_LEPTON_H*2 ? Distance(coord,to)-LEVEL_LEPTON_H*2 : 0;
					return Distance(coord,to);
				};
				group->Distance=radiusTo(projected(point));
				if (nativeEffects && object->Is_Techno()) {
					const int d=radiusTo(point);
					remember(object,object->Fetch_RTTI()==RTTI_AIRCRAFT && object->In_Air() ? d/2 : d);
				}
#else
				if (object->Fetch_RTTI() == RTTI_BUILDING) {
					if (m == 0) {
						if (coord.Z - cptr->Center_Coord().Z >
							LEVEL_LEPTON_H * 2) {
							group->Distance =
								Distance(coord, cptr->Center_Coord()) -
								LEVEL_LEPTON_H * 2;
						} else {
							group->Distance = 0;
						}
					} else {
						group->Distance =
							Distance(coord, cptr->Center_Coord());
					}
				} else {
					group->Distance =
						Distance(coord, object->Target_Coord());
				}
#endif

				if (close && m == 0 && object) {
					if (object->Is_Techno() &&
						((TechnoClass *)object)->IsIronCurtained() &&
						!((TechnoClass *)object)->ForceShielded &&
						group->Distance < 0x55
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						&& GameExtensions::Battle::Protection(*static_cast<TechnoClass*>(object),warhead,source,house,strength)<=0
#endif
					) {
						blocked = true;
					}
				}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (hull.all && warhead->MaxAffect) {
					if (group->Distance>range) continue;
					if (!expandedHulls) expandedHulls.emplace();
					if (!expandedHulls->insert(object->Fetch_ID()).second) continue;
					auto& unit=*static_cast<UnitClass*>(object);
					const auto origin=unit.Get_Cell();
					// Only on an actual hit. Clamp the falloff at the outer edge for distant hull cells.
					for (const auto& d:GameExtensions::Hull::Shape(unit.Class,unit.PrimaryFacing.Current().Round_To_8())) {
						const Cell pos(origin.X+d.X,origin.Y+d.Y);
						if (!Map.In_Radar(pos)) continue;
						auto hitPoint=Map[pos].Center_Coord();
						hitPoint.Z=point.Z;
						groups.Add(object,(std::min)(range,int(radiusTo(projected(hitPoint)))),-1,warhead->CurtainDuration!=0);
					}
					continue;
				}
				const int limit=hull.enabled && !hull.perCell && warhead->MaxAffect ? 1 : warhead->MaxAffect;
				groups.Add(object, group->Distance, limit, warhead->CurtainDuration &&
					(group->Distance <= range || (object->Fetch_RTTI() == RTTI_AIRCRAFT && object->In_Air() && group->Distance / 2 <= range)));
#else
				groups.Add(group);
#endif
			}
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Per explosion, supplement the native hit order using only overlapping sling bins;
	// the one-hit cap deduplicates visited carriers without widening their search or scanning all carriers.
	if (warhead->MaxAffect && GameExtensions::Units::HasIndexedPayloads()) {
		for (int y=GameExtensions::Transport::SlingAxis(int64_t(coord.Y)-range);y<=GameExtensions::Transport::SlingAxis(int64_t(coord.Y)+range);++y) {
			for (int x=GameExtensions::Transport::SlingAxis(int64_t(coord.X)-range);x<=GameExtensions::Transport::SlingAxis(int64_t(coord.X)+range);++x) {
				for (const int id:GameExtensions::Units::PayloadBin(x+y*32)) {
					auto* entry=TargetTracker.Find_Index(id);
					if (!entry || !entry->Data || entry->Data->Fetch_ID()!=id || entry->Data->Fetch_RTTI()!=RTTI_UNIT) continue;
					auto* carrier=static_cast<UnitClass*>(entry->Data);
					if (trackedAir || carrier->GetLastFlightMapCoords()==CELL_NONE) collectPayload(carrier);
				}
			}
		}
	}
	// Snapshot only the existing underground layer into the native hit list.
	// Earlier hits may remove a later candidate. Revalidate at delivery.
	const int belowStart=groups.Count();
	auto burrowed=[](ObjectClass* obj) {
		return obj && obj->Layer==LAYER_UNDERGROUND && obj->IsActive && !obj->IsDown &&
			!obj->IsInLimbo && obj->Is_Foot() && obj->Strength>0 && !static_cast<FootClass*>(obj)->IsSinking &&
			!obj->IsIronCurtained() && obj->In_Which_Layer()==LAYER_UNDERGROUND;
	};
	auto& below=DisplayClass::Layer[LAYER_UNDERGROUND];
	if (!blocked && below.Count() && range>=0 && warhead->MaxAffect &&
		(strength || warhead->AllowZeroDamage) && GameExtensions::Battle::Enabled(YR_B_BLAST_DEPTH)) {
		using namespace GameExtensions::Battle;
		auto e=Native(YR_B_BLAST_DEPTH,0,house ? house : source ? source->House : nullptr,source);
		e.type_index=warhead->Fetch_ID();
		e.position={coord.X,coord.Y,coord.Z};
		e.data.hit_policy.warhead=warhead->Name();
		e.data.hit_policy.amount=strength;
		const int mode=Reduce(e,0,2);
		const double reach=double(warhead->SpreadFactor)*CELL_LEPTON;
		if (mode && reach>=0 && reach<=INT_MAX) for (int k=0;k<below.Count();++k) {
			auto* target=below[k];
			if (!burrowed(target)) continue;
			const Coord p=target->Get_Coord();
			const double dx=double(p.X)-coord.X,dy=double(p.Y)-coord.Y,dz=mode==2 ? 0. : double(p.Z)-coord.Z;
			const double squared=dx*dx+dy*dy+dz*dz;
			if (squared<=reach*reach) groups.Add(target,int(std::sqrt(squared)),-1);
		}
	}
	const YR::Common::Combat::Engine::Identity attacker(source);
	const bool combine=groups.Count() && strength && std::isfinite(warhead->PercentAtMax) &&
		GameExtensions::Battle::BlastMode(YR_B_POLICY_FOOTPRINT,*warhead,source,house,nullptr,
			{coord.X,coord.Y,coord.Z},strength)>=0;
	if (combine) groups.MergeBuildings(range,warhead->PercentAtMax);
#endif
	for (int j = 0; j < groups.Count(); j++) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		object = groups[j].LiveTarget();
		if (source && !attacker.Matches(source)) source = nullptr;
		if (!object) continue;
		distance = groups[j].Distance;
#else
		object = groups[j]->Target;
		distance = groups[j]->Distance;
#endif

		if (object->IsActive &&
			(object->Fetch_RTTI() != RTTI_BUILDING ||
			 !((BuildingClass *)object)->Class->IsInvisibleInGame)) {
			if (!blocked ||
				(object &&
				 object->Is_Techno() &&
				 ((TechnoClass *)object)->IsIronCurtained())) {
				if (object->Fetch_RTTI() == RTTI_AIRCRAFT && object->In_Air()) {
					distance /= 2;
				}

				bool present=object->IsDown && !object->IsInLimbo;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const bool underground=j>=belowStart;
				if (underground) present=burrowed(object);
				else if (groups[j].carrier>=0) {
					const auto* host=TargetTracker.Find_Index(groups[j].carrier);
					const auto* cargo=static_cast<UnitClass*>(object);
					const auto* carrier=host && host->Data && host->Data->Fetch_RTTI()==RTTI_UNIT
						? static_cast<const UnitClass*>(host->Data) : nullptr;
					present=carrier && cargo->Transporter==carrier && cargo->IsInLimbo &&
						carrier->IsActive && carrier->IsDown && !carrier->IsInLimbo && carrier->Strength>0 &&
						GameExtensions::Units::IsPayload(*cargo);
				}
#endif
				if (object->Strength > 0 && present && distance <= range) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					const bool effects=!underground && (!nativeEffects || (spherical && spherical->contains(object->Fetch_ID())));
					const bool affect=underground || !(shape&(YR_B_BLAST_SKIP_AIR|YR_B_BLAST_SKIP_GROUND)) ||
						!(shape & (object->In_Air() ? YR_B_BLAST_SKIP_AIR : YR_B_BLAST_SKIP_GROUND));
					if (!affect && (!effects || !(warhead->EMPDuration || warhead->CurtainDuration))) continue;
					const bool merged=combine && object->Fetch_RTTI()==RTTI_BUILDING;
					const int amount=merged ? groups.MergedDamage(object,strength) : strength;
					if (merged) distance=0;
					if (object->Is_Techno() && GameExtensions::Battle::HitPolicy(YR_B_POLICY_AREA,
						*static_cast<TechnoClass*>(object),source,house,*warhead,amount,distance).deny) continue;
					if (GameExtensions::Sea::unified && object->Fetch_RTTI()==RTTI_UNIT) {
						auto& boat=*static_cast<UnitClass*>(object);
						// Skip on-hit side effects before they can dispatch extra
						// damage. Direct and area hits share the same pulse gate.
						if ((!sea.damage && GameExtensions::Sea::Submerged(boat)) ||
							(!strength && !warhead->AllowZeroDamage && seaPulse && GameExtensions::Sea::Unified(boat))) {
							if (affect && seaPulse) {
								int pulse=0;
								const int previous=boat.SurfaceDelay;
								boat.Take_Damage(pulse,distance,warhead,source,false,false,house);
								if (groups[j].LiveTarget() && boat.SurfaceDelay>previous) hit=true;
							}
							continue;
						}
					}
					if (affect && researcher && object->Is_Techno()) {
						const auto* type=static_cast<TechnoClass*>(object)->Techno_Type_Class();
						if (type && AresRequirements::Reverse(*researcher,*type)) hit=true;
					}
					// Share the existing hit cap table and the first eligible
					// footprint cell with EMP. Do not advance the pulse twice.
					const bool first=(warhead->EMPDuration || areaAmmo || timing || release || triggerHit || fracture) && object->Is_Techno() &&
						groups.FirstPulse(object,warhead->MaxAffect);
					if (!effectsOnly && first && affect && timing) GameExtensions::Battle::TargetTiming(YR_B_AT_DETONATION,
						*static_cast<TechnoClass*>(object),source,house,*warhead,amount,distance,
						{coord.X,coord.Y,coord.Z});
					if (first && affect && fracture && GameExtensions::Shield::DetonationBreak(
						*static_cast<TechnoClass*>(object),source,*warhead,amount,distance)) {
						hit=true;
						if (!groups[j].LiveTarget() || !object->IsActive || object->IsInLimbo || object->Strength<=0) continue;
					}
					if (effectsOnly) continue;
					if (first && affect && triggerHit && GameExtensions::Battle::TriggerHit(hitDraws,
						*static_cast<TechnoClass*>(object),source,house,*warhead,amount,distance,projectile)) {
						if (source && !attacker.Matches(source)) source=nullptr;
						if (!groups[j].LiveTarget() || !object->IsActive || object->IsInLimbo || object->Strength<=0) {
							hit=true;
							continue;
						}
					}
					if (first && affect && release && GameExtensions::Battle::ReleaseHit(
						*static_cast<TechnoClass*>(object),source,house,*warhead,amount)) {
						hit=true;
						if (source && !attacker.Matches(source)) source=nullptr;
						if (!groups[j].LiveTarget() || object->IsInLimbo || object->Strength<=0) continue;
					}
					if (first && affect && areaAmmo && GameExtensions::Battle::ImpactAmmo(YR_B_AREA_HIT,
						*static_cast<TechnoClass*>(object),source,house,*warhead,strength,distance,
						{coord.X,coord.Y,coord.Z})) hit=true;
					if (first && effects && warhead->EMPDuration) {
						hit = true;
						if (AresEMP::Apply(*static_cast<TechnoClass*>(object), *warhead, source, house) || !groups[j].LiveTarget()) continue;
						if (source && !attacker.Matches(source)) source = nullptr;
					}
					if (effects && warhead->CurtainDuration && object->Is_Techno() && groups.LastCurtain(object, j)) {
						hit = true;
						if (affect && (strength || warhead->AllowZeroDamage)) {
							int damage = amount;
							GameExtensions::Directional::Hit bearing(projectile,object,damage,impactArt);
							GameExtensions::Counters::BlastLocation center(object,warhead,coord.As_Cell().X,coord.As_Cell().Y);
							const auto result = object->Take_Damage(damage, distance, warhead, source, false, false, house);
							if (result == RESULT_DESTROYED || result == RESULT_ALREADY_DESTROYED || !groups[j].LiveTarget()) continue;
						}
						AresOperator::Curtain(*static_cast<TechnoClass*>(object), *warhead, curtainOwner);
						continue;
					}
					if (!affect || (!strength && !warhead->AllowZeroDamage)) continue;
					int damage = amount;
#else
					int damage = strength;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					GameExtensions::Directional::Hit bearing(projectile,object,damage,impactArt);
					GameExtensions::Counters::BlastLocation center(object,warhead,coord.As_Cell().X,coord.As_Cell().Y);
#endif
					object->Take_Damage(
						damage, distance, warhead,
						source, false, false, house);
					hit = true;
				}
			}
		}
	}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	for (int k = 0; k < groups.Count(); k++) {
		delete groups[k];
	}

	groups.Delete_All();
#else
	if (source && !attacker.Matches(source)) source = nullptr;
#endif

	if (blocked) {
		return 2;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!strength && !warhead->AllowZeroDamage) return hit ? 0 : 1;
#endif
	double force =
		strength * 0.01 < 4.0 ? strength * 0.01 : 4.0;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (warhead->IsRocker)
		force=GameExtensions::Battle::Rock(*warhead,source,{coord.X,coord.Y,coord.Z},strength,force);
#endif
	if (warhead->IsRocker && force > 0.3) {
		for (int x = cell.X - 3; x <= cell.X + 3; x++) {
			for (int y = cell.Y - 3; y <= cell.Y + 3; y++) {
				object = isbridge
					? Map[Cell(x, y)].Cell_Bridge_Occupier()
					: Map[Cell(x, y)].Cell_Occupier(false);

				for (; object; object = object->Next) {
					TechnoClass *techno =
						Dynamic_Cast<TechnoClass *>(object);

					if (techno) {
						if ((short)x == cell.X &&
							(short)y == cell.Y &&
							source) {
							Coord tcoord = techno->PositionCoord;
							Coord scoord = source->PositionCoord;

							TPoint3D<float> dir(
								(float)(scoord.X - tcoord.X),
								(float)(scoord.Y - tcoord.Y),
								(float)(scoord.Z - tcoord.Z));

							dir = dir.Normalize() * 10.0f;
							tcoord += Coord(dir.X, dir.Y, dir.Z);

							techno->vt_entry_3D8(
								tcoord, (float)force, false);
						} else if (warhead->SpreadFactor > 0.0f) {
							techno->vt_entry_3D8(
								coord, (float)force, false);
						}
					}
				}
			}
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// The original wave and particle paths have their own collapse rolls.
	if (Rule->FixDestroyableCliffs && Map[cell].Is_Tile_Destroyable_Cliff() && Percent_Chance(Rule->CollapseChance)) {
		Map.Collapse_Cliff(&Map[cell]);
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool ion = warhead->Impact.DestroysBridge(warhead == Rule->IonCannonWarhead);
#else
	bool ion = warhead == Rule->IonCannonWarhead;
#endif
	cptr = &Map[cell];

#if defined(YR_X64_DX11)
	// One visual impulse per unblocked blast, regardless of target count.
	// Leave Combat_Anim and the mod's SplashList entirely in charge of spray.
	if (strength > 0 && YR::Display::waterSettings.enabled.load(std::memory_order_relaxed) &&
		YR::Display::waterSettings.waves.load(std::memory_order_relaxed) > 0 &&
		coord.Z < cell_height + LEVEL_LEPTON_H * 2 && !cptr->IsUnderBridge && !cptr->IsBridgeDeck &&
		cptr->Land_Type() == LAND_WATER && !cptr->IsFogged && !cptr->Is_Shrouded() && TacticalMap) {
		const auto at = TacticalMap->Coord_To_Pixel_Absolute(Coord(coord.X, coord.Y, cell_height));
		YR::Display::waterImpacts.Add(at.X, at.Y, strength, unsigned(Frame));
	}
#endif

	if (Scen->Special.IsDestroyBridges &&
		warhead->IsWallDestroyer) {
		int ittype =
			cptr->ITType - IsometricTileTypeClass::BridgeSet + 1;

		CellClass *bcptr = 0;
		if (cptr->IsUnderBridge) {
			if (cptr->IsBridgeDeck) {
				bcptr = &Map[cptr->Fetch_CellID()];
			} else {
				bcptr = &Map[cptr->BridgeDeckCell->Fetch_CellID()];
			}
		}

		if (bcptr && bcptr->Is_Overlay_Bridge() ||
			ittype == IsometricTileTypeClass::BridgeMiddle1 + 0 ||
			ittype == IsometricTileTypeClass::BridgeMiddle1 + 1 ||
			ittype == IsometricTileTypeClass::BridgeMiddle1 + 2 ||
			ittype == IsometricTileTypeClass::BridgeMiddle1 + 3 ||
			ittype == IsometricTileTypeClass::BridgeMiddle2 + 0 ||
			ittype == IsometricTileTypeClass::BridgeMiddle2 + 1 ||
			ittype == IsometricTileTypeClass::BridgeMiddle2 + 2 ||
			ittype == IsometricTileTypeClass::BridgeMiddle2 + 3) {
			if (!cptr->IsUnderBridge ||
				(coord.Z <= BRIDGE_LEPTON_HEIGHT +
					LEVEL_LEPTON_H * (cptr->Height + 1) &&
				 coord.Z > BRIDGE_LEPTON_HEIGHT +
					LEVEL_LEPTON_H * (cptr->Height - 2))) {
				if (warhead->IsWallDestroyer &&
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					(ion ||
#else
					(warhead == Rule->IonCannonWarhead ||
#endif
					 Random_Pick(1, Rule->BridgeStrength) < strength)) {
					bool damaged = Map.Damage_Bridge(cell);
					int tries = 3;

					while (!damaged && ion && tries > 0) {
						damaged = Map.Damage_Bridge(cell);
						tries--;
					}

					if (damaged) {
						cptr->BecomeUntargetable();
					}

					Point2D point;
					TacticalMap->Coord_To_Pixel(coord, point);
					TacticalMap->Register_Dirty_Area(
						Rect(point.X - 128, point.Y - 128, 256, 256),
						false);
				}
			}
		}

		int ittype2 =
			cptr->ITType - IsometricTileTypeClass::TrainBridgeSet + 1;

		if (bcptr && bcptr->Is_Overlay_Rail_Bridge() ||
			ittype2 == IsometricTileTypeClass::BridgeMiddle1 + 0 ||
			ittype2 == IsometricTileTypeClass::BridgeMiddle1 + 1 ||
			ittype2 == IsometricTileTypeClass::BridgeMiddle1 + 2 ||
			ittype2 == IsometricTileTypeClass::BridgeMiddle1 + 3 ||
			ittype2 == IsometricTileTypeClass::BridgeMiddle2 + 0 ||
			ittype2 == IsometricTileTypeClass::BridgeMiddle2 + 1 ||
			ittype2 == IsometricTileTypeClass::BridgeMiddle2 + 2 ||
			ittype2 == IsometricTileTypeClass::BridgeMiddle2 + 3) {
			if (!cptr->IsUnderBridge ||
				(coord.Z <= BRIDGE_LEPTON_HEIGHT +
					LEVEL_LEPTON_H * (cptr->Height + 1) &&
				 coord.Z > BRIDGE_LEPTON_HEIGHT +
					LEVEL_LEPTON_H * (cptr->Height - 2))) {
				if (warhead->IsWallDestroyer &&
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					(ion ||
#else
					(warhead == Rule->IonCannonWarhead ||
#endif
					 Random_Pick(1, Rule->BridgeStrength) < strength)) {
					bool damaged = Map.Damage_Bridge(cell);
					int tries = 3;

					while (!damaged && ion && tries > 0) {
						damaged = Map.Damage_Bridge(cell);
						tries--;
					}

					if (damaged) {
						cptr->BecomeUntargetable();
					}

					Point2D point;
					TacticalMap->Coord_To_Pixel(coord, point);
					TacticalMap->Register_Dirty_Area(
						Rect(point.X - 96, point.Y - 96, 192, 192),
						false);
				}
			}
		}

		if (cptr->Overlay >= OVERLAY_LOWBRIDGE_01 && cptr->Overlay <= OVERLAY_LOWBRIDGE_26) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (ion ||
#else
			if (warhead == Rule->IonCannonWarhead ||
#endif
				Random_Pick(1, Rule->BridgeStrength) < strength) {
				if (Map.Damage_Low_Bridge(cell)) {
					cptr->BecomeUntargetable();
				}
			}
		}

		if (cptr->Overlay >= 0xCD && cptr->Overlay <= 0xE6) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (ion ||
#else
			if (warhead == Rule->IonCannonWarhead ||
#endif
				Random_Pick(1, Rule->BridgeStrength) < strength) {
				if (Map.FUN_0057CCF0(cell)) {
					cptr->BecomeUntargetable();
				}
			}
		}
	}

	if (cptr->Overlay != -1 &&
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		strength > Rule->OverlayExplodeThreshold &&
#endif
		OverlayTypes[cptr->Overlay]->IsExplosive) {
		cptr->Register_For_Redraw();
		cptr->Overlay = OVERLAY_NONE;
		cptr->Recalc_Attributes(-1);
		Map.Update_Cell_Zone(cptr->CellID);
		Map.Update_Cell_Subzones(cptr->CellID);
		cptr->BecomeUntargetable();

		Mark_Bright_Anim(new AnimClass(
			Rule->BarrelExplode, coord, 0, 1,
			ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_CENTER),
			0, false), Rule->C4Warhead);

		Explosion_Damage(
			coord, Rule->AmmoCrateDamage, (TechnoClass *)0,
			Rule->C4Warhead, true, house);

		for (i = 0; i < Rule->BarrelDebris.Count(); i++) {
			if (Percent_Chance(15)) {
				new VoxelAnimClass(Rule->BarrelDebris[i], coord, 0);
				break;
			}
		}

		if (Percent_Chance(25)) {
			(new ParticleSystemClass(
				Rule->BarrelParticle, coord, 0, 0, COORD_NONE))
				->Spawn_Held_Particle(coord, coord);
		}
	}

	if (warhead->Particle != 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        const ParticleOrigin origin(warhead);
#endif
		ParticleSystemClass *psys = new ParticleSystemClass(
			warhead->Particle, coord, 0, 0, COORD_NONE, house);
		psys->Spawn_Held_Particle(coord, coord);
	}

	return !hit;
}


// FUNCTION: GAMEMD 0x0048A4F0
AnimTypeClass const * Combat_Anim(int damage, WarheadTypeClass const * warhead, LandType land, Coord const & coord)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (damage < 0) damage = damage == INT_MIN ? INT_MAX : -damage;
#endif
	if (damage == 0 || warhead == NULL) {
		return(NULL);
	}

	if (land == LAND_WATER && warhead->IsConventional && !Map[coord].IsUnderBridge && coord.Z < Map.Get_Height_GL(coord) + LEVEL_LEPTON_H * 2) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExtensions::Battle::Enabled(YR_B_IMPACT_STYLE)) {
			using namespace GameExtensions::Battle;
			auto e=Native(YR_B_IMPACT_STYLE,0);
			e.kind=YR_B_WATER_ART;
			e.owner.generation=YR::Common::Scenario().generation;
			e.type_index=warhead->Fetch_ID();
			e.position={coord.X,coord.Y,coord.Z};
			e.data.scene.type_name=warhead->Name();
			e.data.scene.frame=land;
			e.data.scene.layer=YR_B_WET_CELL|YR_B_NATIVE_SPLASH|YR_B_CONVENTIONAL;
			e.data.scene.resource=damage;
			if (const auto* choice=Decide(e).impact_style) {
				if (choice->mode==YR_B_ART_OMIT) return nullptr;
				if (choice->count) {
					const int last=int(choice->count)-1;
					// Check this borrowed list once at splash selection. Reject the
					// whole plan before drawing a random index from a malformed list.
					bool valid=true;
					for (int i=0;i<=last;++i) {
						const int id=choice->animations[i];
						auto* type=unsigned(id)<unsigned(AnimTypes.Count()) ? AnimTypes[id] : nullptr;
						if (!type || (type->End<0 && !type->Get_Image_Data())) { valid=false; break; }
					}
					if (valid) {
						const int index=choice->mode==YR_B_ART_DAMAGE ? MIN(last,damage/choice->damage_step) :
							last ? Random_Pick(0,last) : 0;
						return AnimTypes[choice->animations[index]];
					}
				}
			}
		}
#endif
		if (Rule->SplashList.Count()) {
			int val = MIN(damage, 35 * Rule->SplashList.Count() - 1);
			return(Rule->SplashList[val / 35]);
		}
		return(NULL);
	}

	if (warhead == Rule->LightningWarhead) {
		return(Rule->WeatherConBoltExplosion);
	}

	if (warhead->ExplosionSet.Count()) {
		if (warhead->IsEMEffect) {
			return(warhead->ExplosionSet[Random_Pick(0, warhead->ExplosionSet.Count() - 1)]);
		}
		int val = MIN(damage, 25 * warhead->ExplosionSet.Count() - 1);
		return(warhead->ExplosionSet[val / 25]);
	}

	return(NULL);
}

namespace FPSCounter { extern unsigned CurrentFrameRate; }
namespace Detail { unsigned GetMinFrameRate(void); }

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
AnimClass * Mark_Bright_Anim(AnimClass * anim, WarheadTypeClass const * warhead, bool weapon_bright)
{
	if (anim) {
		anim->BloomFromCombat = true;
		anim->BloomFromBright = weapon_bright || (warhead && warhead->IsBright);
	}
	return anim;
}
#endif

// FUNCTION: GAMEMD 0x0048A620
void Combat_Lighting(Coord coord, int damage, WarheadTypeClass const * warhead, bool forced, unsigned int disable_flags)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!forced && (!warhead || !warhead->IsBright)) return;
	const bool fps=FPSCounter::CurrentFrameRate>=Detail::GetMinFrameRate();
	const bool detail=(Options.DetailLevel && fps) || (disable_flags&15);
	if (GameExtensions::Battle::LightStyle(warhead,{coord.X,coord.Y,coord.Z},damage,detail,fps,disable_flags)) {
#else
	if ((Options.DetailLevel && FPSCounter::CurrentFrameRate >= Detail::GetMinFrameRate()) || (disable_flags & 0xF)) {
#endif
		if (forced || warhead != NULL && warhead->IsBright) {
			int size;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!GameExtensions::Battle::AllowFlash(YR_B_COMBAT_LIGHT,warhead,
					{coord.X,coord.Y,coord.Z},damage,disable_flags)) return;
			float scale = warhead ? warhead->CombatLightSize : 0.0f;
#else
			float scale = warhead->CombatLightSize;
#endif
			if (scale > 0.0f) {
				if (scale > 1.0f) scale = 1.0f;
				size = (int)(scale * 63.0f);
			} else {
				size = (damage << 6) >> 8;
				if (size >= 63) {
					size = 63;
				} else if (size <= 21) {
					size = 21;
				}
			}
			SpotLightClass * light = new SpotLightClass(coord, size);
			light->Disable(disable_flags);
		}
	}
}

// FUNCTION: GAMEMD 0x0048A700
void Wide_Area_Damage(Coord const & coord, LEPTON radius, int rawdamage, TechnoClass * source, WarheadTypeClass const * warhead)
{
	if (warhead == NULL) return;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const YR::Common::Combat::Engine::Identity attacker(source);
#endif
	int cell_radius = (radius + CELL_LEPTON_W-1) / CELL_LEPTON_W;
	Cell cell = coord.As_Cell();

	for (int x = -cell_radius; x <= cell_radius; x++) {
		for (int y = -cell_radius; y <= cell_radius; y++) {
			int xpos = cell.X + x;
			int ypos = cell.Y + y;
			if ((unsigned)xpos > MAP_CELL_W) {
				continue;
			}
			if ((unsigned)ypos > MAP_CELL_H) {
				continue;
			}
			Cell tcell = Cell(xpos, ypos);
			if (!Map.In_Radar(tcell)) continue;

			int dist_from_center = Distance(Coord(x+cell_radius, y+cell_radius), Coord(cell_radius, cell_radius));
			double damagemod = 1;
			if (dist_from_center > 0) {
				damagemod = 1.0 / ((double)cell_radius / dist_from_center);
			}
			Coord tcoord(tcell, coord.Z);
			Explosion_Damage(tcoord, rawdamage * damagemod, source, warhead);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (source && !attacker.Matches(source)) source = nullptr;
#endif
		}
	}
}

// FUNCTION: GAMEMD 0x0048A8D0
bool Calculate_Projectile_Pitch(bool high_arc, int speed, int distance, int height, double gravity, DirType & pitch)
{
	double angle;
	if (Calculate_Projectile_Angle(high_arc, speed, distance, height, gravity, angle)) {
		if (high_arc) {
			pitch = DirType(angle);
			return(true);
		}

		double test;
		Calculate_Projectile_Angle(false, speed, distance + 1, height, gravity, test);
		if (test < angle) {
			pitch = DirType(-angle);
		} else {
			pitch = DirType(angle);
		}
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0048A9D0
bool Calculate_Projectile_Angle(bool high_arc, int speed, int distance, int height, double gravity, double & angle)
{
	if (height > 0) {
		angle = 0.7853822499999998;
		return(true);
	}

	if ((double)distance == 0.0) {
		distance = 0;
	}

	double dx = (double)distance;
	double velocity = (double)speed;
	double dy = (double)height;
	double v = velocity;

	double vsq = v * v;
	double base = vsq - ((double)height * gravity);
	double g2 = gravity * gravity;
	double dx2 = (dx * dx);

	double value = (v * v * vsq)
				 - (2 * vsq * dy * gravity)
				 - (g2 * dx2);

	double denominator = (((dy * dy) / dx2) + 1.0) * 2;

	if (value < 0.0 || denominator == 0.0) {
		return(false);
	}

	double numerator = !high_arc ? base + fastmath::sqrt(value)
								  : base - fastmath::sqrt(value);

	value = numerator / denominator;

	if (value >= 0.0) {
		angle = fastmath::acos(fastmath::sqrt(value) / v);
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0048AB20
bool Calculate_Projectile_Dir(int speed, int distance, int height, double gravity, DirType & dir)
{
	double angle;
	if (Calculate_Projectile_Angle(false, speed, distance, height, gravity, angle)) {
		if (angle < 0.0) {
			angle += M_PI * 2;
		}
		dir = DirType(angle);
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0048AB90
MPHType Calculate_Projectile_Speed(int range, double gravity)
{
	return((MPHType)(int)fastmath::sqrt((double)range * gravity * 1.2));
}

// FUNCTION: GAMEMD 0x0048ABC0
bool Is_Projectile_Trajectory_Valid(int speed, int distance, int height, double gravity)
{
	double v = (double)speed;
	double dx = (double)distance;
	if (dx == 0.0) dx = 0.001;
	double dy = (double)height;

	double y2 = dy * dy;
	double vsq = v * v;
	double g2 = gravity * gravity;
	double x2 = dx * dx;

	double discriminant = (v * v * vsq)
						- (2 * vsq * dy * gravity)
						- (g2 * x2);

	if (discriminant < 0.0) {
		return(false);
	}

	double denominator = 2 * ((y2 / x2) + 1.0);
	if (denominator == 0.0) {
		return(false);
	}

	double base = vsq - (dy * gravity);

	if (((base + fastmath::sqrt(discriminant)) / denominator) >= 0.0 ||
		((base - fastmath::sqrt(discriminant)) / denominator) >= 0.0) {
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0048ACE0
int Get_Explosion_Z(Coord coord)
{
	return(-15);
}

// FUNCTION: GAMEMD 0x0048ACF0
double Get_Floater_Gravity(void)
{
	return(Rule->Gravity * 0.5);
}

// TEMPLATE: GAMEMD 0x0048AD10
// ?Clear@?$DynamicVectorClass@PAUDamageGroup@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x0048AD40
// ?ID@?$DynamicVectorClass@PAUDamageGroup@@@@UAEHPBQAUDamageGroup@@@Z

// TEMPLATE: GAMEMD 0x0048AD60
// ?GetItem@?$VectorClass@PAUDamageGroup@@@@UBEPAUDamageGroup@@H@Z

// TEMPLATE: GAMEMD 0x0048AD70
// ??8?$VectorClass@PAUDamageGroup@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x0048ADB0
// ?Resize@?$VectorClass@PAUDamageGroup@@@@UAE_NHPBQAUDamageGroup@@@Z
// TEMPLATE: GAMEMD 0x0048AE60
// ?Clear@?$VectorClass@PAUDamageGroup@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x0048AE90
// ?ID@?$VectorClass@PAUDamageGroup@@@@UAEHABQAUDamageGroup@@@Z
// TEMPLATE: GAMEMD 0x0048AED0
// ?ID@?$VectorClass@PAUDamageGroup@@@@UAEHPBQAUDamageGroup@@@Z
// TEMPLATE: GAMEMD 0x0048AEF0
// ?Resize@?$DynamicVectorClass@PAUDamageGroup@@@@UAE_NHPBQAUDamageGroup@@@Z
// TEMPLATE: GAMEMD 0x0048AFA0
// ?ID@?$DynamicVectorClass@PAUDamageGroup@@@@UAEHABQAUDamageGroup@@@Z
// SYNTHETIC: GAMEMD 0x0048AFD0
// ??_G?$VectorClass@PAUDamageGroup@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x0048B020
// ??_G?$DynamicVectorClass@PAUDamageGroup@@@@UAEPAXI@Z
// TEMPLATE: GAMEMD 0x0048B070
// ??0?$VectorClass@PAUDamageGroup@@@@QAE@HPBQAUDamageGroup@@@Z
