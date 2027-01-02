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
#include "game/extensions/target_effects.h"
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
#include <memory_resource>
#include "game/ecs/area_entry.h"
#include "game/ecs/area_delivery.h"
#include "game/ecs/area_aftermath.h"
#include "game/ecs/combat_art.h"
#include "game/ecs/armor_damage.h"
#include "game/common_space.h"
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

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
static int DamageAfterArmor(int,WarheadTypeClass const*,ArmorType,int,bool=false);
#else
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
	return YR::ECS::CombatLight::Style(r.value,r.vx,detail,flags,
		[](int lo,int hi) {return Sim_Random_Pick(lo,hi);});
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
namespace {
int ResolveArmor(YR::ECS::ArmorHit hit,const WarheadTypeClass& warhead,ArmorType armor)
{
	return hit.Resolve([&] {
		return YR::ECS::ArmorProfile{warhead.SpreadFactor,warhead.PercentAtMax,
			warhead.Versus(armor),Rule->MaxDamage};
	});
}
} // namespace

int GameExtensions::Battle::EstimateDamage(int raw,const WarheadTypeClass* wh,
    const TechnoClass& t,int distance) noexcept
{
	if (!raw || !wh || !Scen || !Rule || Scen->Special.IsInert) return 0;
	const auto* type=t.TClass;
	return type ? ResolveArmor({raw,distance},*wh,type->Armor) : 0;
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	using namespace GameExtensions::Battle;
	if (!damage || !warhead || !Scen || !Rule || Scen->Special.IsInert) return 0;
	const auto hit=YR::ECS::ArmorHit::Adjust(damage,distance,[&](int raw) {
		if (!Enabled(YR_B_ARMOR)) return raw;
		return Damage(YR_B_ARMOR,nullptr,nullptr,nullptr,raw,warhead->Fetch_ID(),distance,int(armor));
	},[&](int amount) {
		if (!Enabled(YR_B_SIGNED_ARMOR)) return false;
		auto e=Native(YR_B_SIGNED_ARMOR,0,nullptr);
		e.owner.generation=YR::Common::Scenario().generation;
		e.data.signed_damage={amount,warhead->Fetch_ID(),int(armor),distance};
		return Reduce(e,0,1)!=0;
	});
	return ResolveArmor(hit,*warhead,armor);
#else
	if (!damage || Scen->Special.IsInert || warhead == NULL) return(0);
    return DamageAfterArmor(damage,warhead,armor,distance);
#endif
}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
static int DamageAfterArmor(int damage,WarheadTypeClass const* warhead,ArmorType armor,int distance,bool signedScale)
{
	if (damage < 0 && !signedScale) {
		if (distance < 8) return(damage);
		return(0);
	}

	float fdamage = (float)damage;
	float fmin = fdamage * warhead->PercentAtMax;
	int spread = (int)(warhead->SpreadFactor * 256.0f);
	if (fmin != fdamage && spread) {
		damage = (int)((fdamage - fmin) * (spread - distance) / spread + fmin);
	}

	damage = MAX(damage, 0);
	damage = (int)(damage * warhead->Modifier[armor]);
	return(MIN(damage, Rule->MaxDamage));
}
#endif

// FUNCTION: GAMEMD 0x00489270
void Chain_Reaction_Damage(Cell const & cell)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (unsigned(cell.X) >= MAP_CELL_W || unsigned(cell.Y) >= MAP_CELL_H || !Map.Is_Valid(cell)) return;
	auto &tile = Map[cell];
	if (unsigned(tile.Overlay)>=unsigned(OverlayTypes.Count()) || tile.OverlayData <= 1 || !OverlayTypes[tile.Overlay]->IsChainReaction) return;
	const int id = tile.Tiberium_Type_Here();
	if (id < 0 || id >= Tiberiums.Count()) return;
	using YR::ECS::SpreadOverlay;
	const auto draw=[](int lo,int hi) {return Scen->RandomNumber(lo,hi);};
	const int levels=SpreadOverlay::Consume(tile.OverlayData,draw);
	if (!levels) return;
	const auto *ore = Tiberiums[id];
	const auto *warhead = ore->ExplosionWarhead ? ore->ExplosionWarhead : Rule->C4Warhead;
	const auto pos = tile.Center_Coord();
	tile.Reduce_Tiberium(levels); // also schedules regrowth of previously full cells
	const int damage=SpreadOverlay::Power(ore->Power,levels);
	if (warhead && damage>0) {
		if (const auto *anim = Combat_Anim(SpreadOverlay::ArtPower(damage), warhead, tile.Land_Type(), pos))
			Mark_Bright_Anim(new AnimClass(anim, pos, 0, 1, ShapeFlags_Type(0x600), 0), warhead);
		Explosion_Damage(pos, damage, nullptr, warhead, false);
	}
	if (!Rule->ChainReactionAnim) return;
	// Independent delayed propagation for each of the eight adjacent ore cells.
	for (int dir = 0; dir < 8; ++dir) {
		const Cell next = ::Adjacent_Cell(cell, FacingType(dir));
		if (unsigned(next.X) >= MAP_CELL_W || unsigned(next.Y) >= MAP_CELL_H || !Map.Is_Valid(next)) continue;
		auto &neighbor = Map[next];
		const int delay=SpreadOverlay::Delay(neighbor.OverlayData>2 && neighbor.Tiberium_Type_Here()!=TIBERIUM_NONE,draw);
		if (delay)
			new AnimClass(Rule->ChainReactionAnim, neighbor.Center_Coord(), delay, 1, ShapeFlags_Type(0x600), 0);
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

// Phobos-Recya 314a8b2, WarheadTypeExt::Detonate and getCellSpreadItemsExt.
// Reuse the ammo field query for every configured effect. Once per blast,
// snapshot only the occupied cells and air bins in reach. Native damage
// cannot provide this set: it runs later, caps footprints, visits air first
// and can be replaced entirely by NoCellSpread. Callbacks can invalidate
// the next recipient. Mix's DistinctCollector compares *a < *b (unsigned
// UniqueID). One local sort combines ordering and deduplication, without
// a tree allocation per item. Only Traction orders by distance first.
bool GameExtensions::Battle::TargetEffects::Detonate(const Coord& center,TechnoClass*& source,
    HouseClass* owner,const WarheadTypeClass& wh,int damage,const Directional::Shot* shot,
    TechnoClass* target,const Coord* bullet,bool& changed)
{
	if (!Scen || Scen->Special.IsInert) return false;
	const YR_BPointV1 at{center.X,center.Y,center.Z};
	if (!owner && source) owner=source->House;
	const bool attach=AttachmentDue(wh,true);
	const bool fracture=Shield::ProbesBreak(wh);
	const YR::Common::Combat::Engine::Identity attacker(source),recipient(target);
	BlastDraws draws;
	const bool critical=BeginCriticalBlast(draws,at,source,owner,wh,damage,shot,fracture || attach);
	if (source && !attacker.Matches(source)) source=nullptr;
	const bool perTarget=fracture || attach || critical || draws.otherEffects;
	int mode=0;
	if (wh.SpreadFactor>0 && std::isfinite(wh.SpreadFactor) && Enabled(YR_B_FIELD_AMMO) && Map.Is_Valid(center.As_Cell())) {
		auto query=Native(YR_B_FIELD_AMMO,0,owner,source);
		query.kind=YR_B_FIELD_QUERY;
		query.position=at;
		query.data.impact_ammo.warhead=wh.Fetch_ID();
		query.data.impact_ammo.spread=wh.SpreadFactor;
		query.data.impact_ammo.damage=damage;
		mode=Reduce(query,0,YR_B_FIELD_CYLINDER);
	}
	if (!perTarget && !mode) return draws.chances!=0;
	const TargetEffects effects{perTarget && (Enabled(YR_B_HIT_RELEASE) || Enabled(YR_B_HIT_CHANGE)),
		fracture || (perTarget && Shield::ProbesBreak(wh,false,true)),attach,
		perTarget && Enabled(YR_B_TRIGGER_PLAN),false,
		target && wh.SpreadFactor<=0 && Enabled(YR_B_IMPACT_AMMO) ? YR_B_POINT_HIT : mode,
		bullet ? YR_BPointV1{bullet->X,bullet->Y,bullet->Z} : at};
	const bool timing=perTarget && Enabled(YR_B_TARGET_TIMING);
	auto detonateTarget=[&](TechnoClass& unit,int distance) {
		if (!unit.IsActive || unit.IsInLimbo || unit.Strength<=0 || !unit.TClass || unit.DestructionSettled) return;
		if (timing) TargetTiming(YR_B_AT_DETONATION,unit,source,owner,wh,damage,distance,at);
		if (!effects.Apply(draws,unit,source,owner,wh,damage,distance,shot,changed)) changed=true;
	};
	auto shape=[&](unsigned stage,int max) {
		if (!Enabled(stage)) return 0;
		auto e=Native(stage,0,owner,source);
		e.type_index=wh.Fetch_ID();e.position=at;
		e.data.hit_policy.warhead=wh.Name();
		e.data.hit_policy.amount=damage;
		return Reduce(e,0,max);
	};
	if (!(wh.SpreadFactor>0)) {
		// Bullet position and its explicit target are independent of the
		// later physical snap distance. DamageArea has no implicit cell target.
		if (!target || !recipient.Matches(target) || !target->IsActive || target->IsInLimbo) return true;
		const Coord location=target->Get_Coord(),point=bullet ? *bullet : center;
		const int mask=bullet ? shape(YR_B_BLAST_SHAPE,YR_B_BLAST_CYLINDER|YR_B_BLAST_SKIP_AIR|YR_B_BLAST_SKIP_GROUND) : 0;
		const double dx=double(point.X)-location.X,dy=double(point.Y)-location.Y;
		const double dz=(mask&YR_B_BLAST_CYLINDER) ? 0. : double(point.Z)-location.Z;
		const double squared=dx*dx+dy*dy+dz*dz;
		constexpr double tolerance=CELL_LEPTON_W/4.;
		if (bullet ? squared<tolerance*tolerance &&
			((!(mask&YR_B_BLAST_SKIP_AIR) && target->In_Air()) ||
			 (!(mask&YR_B_BLAST_SKIP_GROUND) && target->On_Ground()) ||
			 (target->In_Which_Layer()==LAYER_UNDERGROUND && shape(YR_B_BLAST_DEPTH,2))) :
			squared<=tolerance*tolerance) detonateTarget(*target,0);
		return true;
	}
	if (!std::isfinite(wh.SpreadFactor) || !Map.Is_Valid(center.As_Cell())) return true;
	const bool flat=mode==YR_B_FIELD_CYLINDER || (perTarget &&
		(shape(YR_B_BLAST_SHAPE,YR_B_BLAST_CYLINDER|YR_B_BLAST_SKIP_AIR|YR_B_BLAST_SKIP_GROUND)&YR_B_BLAST_CYLINDER));
	const double radius=double(wh.SpreadFactor)*CELL_LEPTON_W;
	const auto origin=center.As_Cell();
	const int rings=AreaDamage::Radius(wh.SpreadFactor);
	struct Item {
		AreaDamage::Hit hit;
		double order;
	};
	alignas(Item) unsigned char storage[12*sizeof(Item)];
	std::pmr::monotonic_buffer_resource local(storage,sizeof(storage));
	std::pmr::vector<Item> items(&local);
	items.reserve(12);
	auto visit=[&](TechnoClass& unit,CellClass* tile) {
		if (!unit.IsActive || !unit.IsDown || unit.IsInLimbo || unit.Strength<=0 ||
			!unit.TClass || (!perTarget && (unit.TClass->MaxAmmo<=0 || unit.Ammo<0))) return;
		const bool building=unit.Fetch_RTTI()==RTTI_BUILDING;
		if (building && (!tile || static_cast<BuildingClass&>(unit).Class->IsInvisibleInGame)) return;
		const Coord point=building ? tile->Center_Coord() : unit.PositionCoord;
		const YR::ECS::AmmoVolume volume{center,radius,flat && (building || !tile)};
		const double squared=volume.SquaredDistance(point,building && tile->CellID==origin,
			!tile && unit.Fetch_RTTI()==RTTI_AIRCRAFT);
		if (squared<0.) return;
		double order=0.;
		if (draws.traction) {
			const Coord location=unit.Get_Coord();
			const double x=double(location.X)-center.X,y=double(location.Y)-center.Y,z=double(location.Z)-center.Z;
			order=x*x+y*y+z*z;
		}
		items.push_back({{&unit,int(std::sqrt(squared)),-1,YR::Common::Combat::Engine::Identity(&unit)},order});
	};
	AreaDamage::Cells cells(origin,rings);
	Cell cell;
	while (cells.Next(cell)) {
		if (!Map.Is_Valid(cell)) continue;
		auto& tile=Map[cell];
		// CellClass::GetContent picks one chain by BridgeHead (0x100).
		// The native damage pass below still inspects both layers.
		for (auto* item=tile.Cell_Occupier(tile.IsUnderBridge);item;item=item->Next) {
			if (item->Is_Techno()) visit(*static_cast<TechnoClass*>(item),&tile);
		}
	}
	// Same bin bounds as FillCurrentVector(Game::F2I(spread)) in the x64
	// tracker. Read the bins directly to preserve any outstanding query.
	// Only the distance test above quarters an aircraft's squared distance.
	const int extent=(std::max)(1,int((std::min)(wh.SpreadFactor,float(AreaDamage::MaxRadius))));
	YR::ECS::VisitBlastAir(AircraftTracker,origin,extent,[&](TechnoClass* unit) { visit(*unit,nullptr); });
	if (items.size()>1) std::sort(items.begin(),items.end(),[](const Item& a,const Item& b) {
		if (a.order!=b.order) return a.order<b.order;
		return unsigned(a.hit.identity.id)<unsigned(b.hit.identity.id);
	});
	int previous=0;
	for (const auto& item:items) {
		if (previous && item.hit.identity.id==previous) continue;
		previous=item.hit.identity.id;
		if (auto* unit=item.hit.LiveTarget()) detonateTarget(*static_cast<TechnoClass*>(unit),item.hit.Distance);
	}
	return true;
}

namespace {
// Synchronous entry adapter. Each nested explosion gets its own critical
// draw slots and actor identity; the original house remains attributable.
struct NativeAreaEntry {
	const Coord& at;
	const WarheadTypeClass& wh;
	TechnoClass*& source;
	HouseClass* owner;
	int damage;
	bool research;
	const GameExtensions::Directional::Shot* projectile;
	GameExtensions::Battle::BlastDraws& draws;
	const YR::Common::Combat::Engine::Identity& attacker;

	void RefreshSource() const {
		if (source && !attacker.Matches(source)) source=nullptr;
	}

	int MapEffects() const {
		using namespace GameExtensions::Battle;
		if (!Enabled(YR_B_MAP_IMPACT) && !Enabled(YR_B_HIT_CREDITS)) return -1;
		const int ore=MapImpact(wh,source,owner,{at.X,at.Y,at.Z},damage);
		RefreshSource();
		return ore;
	}

	bool Ordinary() const {
		return YR::ECS::AreaEntry::Ordinary(wh,damage,research);
	}

	YR::ECS::AreaEntry::Pulse Detonate(TechnoClass* target) const {
		using Pulse=GameExtensions::Directional::Shot::Effects;
		const auto stage=projectile ? projectile->effects : Pulse::Pending;
		bool fieldHit=stage==Pulse::Hit;
		const bool dispatched=stage==Pulse::Pending ?
			GameExtensions::Battle::TargetEffects::Detonate(at,source,owner,wh,damage,
				projectile,target,nullptr,fieldHit) : stage!=Pulse::Native;
		RefreshSource();
		draws.center={at.X,at.Y,at.Z};
		draws.positioned=true;
		return {dispatched,fieldHit};
	}

	bool SpreadAmmo() const {
		using namespace GameExtensions::Battle;
		if (!(wh.SpreadFactor>0) || !Enabled(YR_B_SPREAD_AMMO) || !Enabled(YR_B_IMPACT_AMMO)) return false;
		auto e=Native(YR_B_SPREAD_AMMO,0,owner ? owner : source ? source->House : nullptr,source);
		e.position={at.X,at.Y,at.Z};
		e.data.impact_ammo.warhead=wh.Fetch_ID();
		e.data.impact_ammo.spread=wh.SpreadFactor;
		e.data.impact_ammo.damage=damage;
		return Reduce(e,0,1)!=0;
	}
};

bool Burrowed(ObjectClass* object) {
	return object && object->Is_Foot() &&
		YR::ECS::AreaPresence::Underground(*static_cast<FootClass*>(object),LAYER_UNDERGROUND);
}

struct NativeAreaTarget {
	const NativeAreaEntry& blast;
	const YR::ECS::AreaHit& record;
	const GameExtensions::Directional::ImpactArt* art;
	ObjectClass* object;
	TechnoClass* unit;
	HouseClass* curtainOwner;
	int amount, distance;
	bool underground;

	bool Present() const {
		if (underground) return Burrowed(object);
		if (record.carrier<0) return object->IsDown && !object->IsInLimbo;
		const auto* host=TargetTracker.Find_Index(record.carrier);
		if (!host || host->Registration!=record.carrierRegistration || !host->Data ||
			host->Data->Fetch_RTTI()!=RTTI_UNIT || object->Fetch_RTTI()!=RTTI_UNIT) return false;
		return YR::ECS::AreaPresence::Suspended(*static_cast<UnitClass*>(object),
			*static_cast<const UnitClass*>(host->Data),GameExtensions::Units::IsPayload);
	}

	bool Refresh() const {
		blast.RefreshSource();
		return record.LiveTarget() && object->IsActive && object->Strength>0 && Present();
	}

	void Timing() const {
		GameExtensions::Battle::TargetTiming(YR_B_AT_DETONATION,*unit,blast.source,blast.owner,blast.wh,
			amount,distance,blast.draws.center);
	}
	bool Apply(const GameExtensions::Battle::TargetEffects& effects,bool& hit) const {
		return effects.Apply(blast.draws,*unit,blast.source,blast.owner,blast.wh,amount,distance,
			blast.projectile,hit) && (!hit || Refresh());
	}
	bool Ammo() const {
		// Per-hit ammo uses raw blast strength even for a merged building.
		return GameExtensions::Battle::ImpactAmmo(YR_B_AREA_HIT,*unit,blast.source,blast.owner,
			blast.wh,blast.damage,distance,blast.draws.center);
	}
	bool Emp() const { return AresEMP::Apply(*unit,blast.wh,blast.source,blast.owner); }
	bool Damage() const {
		int value=amount;
		GameExtensions::Directional::Hit bearing(blast.projectile,object,value,art);
		GameExtensions::Counters::BlastLocation center(object,&blast.wh,blast.at.X,blast.at.Y,blast.at.Z,blast.source);
		const auto result=object->Take_Damage(value,distance,&blast.wh,blast.source,false,false,blast.owner);
		return result==RESULT_DESTROYED || result==RESULT_ALREADY_DESTROYED;
	}
	void Curtain() const { AresOperator::Curtain(*unit,blast.wh,curtainOwner); }
};

// Commit world mutations in place. A collapse or a barrel detonation can
// change the terrain seen by the very next step of the same explosion.
struct NativeAftermath {
	const NativeAreaEntry& blast;
	Cell cell;
	int ground;
	bool bridge;

	void Rock() const {
		using YR::ECS::BlastRock;
		if (!blast.wh.IsRocker) return;
		const auto& at=blast.at;
		blast.RefreshSource();
		const double force=GameExtensions::Battle::Rock(blast.wh,blast.source,{at.X,at.Y,at.Z},
			blast.damage,BlastRock::Force(blast.damage));
		if (!(force>0.3)) return;
		blast.RefreshSource();
		BlastRock::Cells(cell,blast.wh.SpreadFactor>0.f,blast.source!=nullptr,[&](Cell id,bool directed) {
			const auto* tile=YR::Common::Space::Lookup(Map,id);
			if (!tile) return;
			for (auto* obj=tile->Cell_Occupier(bridge);obj;obj=obj->Next) {
				if (auto* unit=Dynamic_Cast<TechnoClass*>(obj)) {
					const auto origin=directed ? BlastRock::Offset(unit->PositionCoord,blast.source->PositionCoord) : at;
					unit->vt_entry_3D8(origin,float(force),false);
				}
			}
		});
	}

	void Cliff() const {
		if (Rule->FixDestroyableCliffs && Map[cell].Is_Tile_Destroyable_Cliff() && Percent_Chance(Rule->CollapseChance))
			Map.Collapse_Cliff(&Map[cell]);
	}

	void Water() const {
#if defined(YR_X64_DX11)
		// A single visual impulse, independent of the number of targets.
		const auto& at=blast.at;
		if (blast.damage>0 && YR::Display::waterSettings.enabled.load(std::memory_order_relaxed) &&
			YR::Display::waterSettings.waves.load(std::memory_order_relaxed)>0 &&
			YR::ECS::BlastAftermath::Wave(Map[cell],at.Z,ground) && TacticalMap) {
			const auto pixel=TacticalMap->Coord_To_Pixel_Absolute(Coord(at.X,at.Y,ground));
			YR::Display::waterImpacts.Add(pixel.X,pixel.Y,blast.damage,unsigned(Frame));
		}
#endif
	}

	void Bridges() const {
		using YR::ECS::BridgeStrike;
		using Tile=IsometricTileTypeClass;
		if (!Scen->Special.IsDestroyBridges || !blast.wh.IsWallDestroyer) return;
		auto& tile=Map[cell];
		const BridgeStrike strike{blast.wh.Impact.DestroysBridge(&blast.wh==Rule->IonCannonWarhead),blast.damage};
		const auto draw=[] {return Random_Pick(1,Rule->BridgeStrength);};
		const auto clear=[&] {tile.BecomeUntargetable();};
		const auto elevated=[&](bool rail) {
			if (tile.IsUnderBridge && !tile.IsBridgeDeck && !tile.BridgeDeckCell) return;
			const auto* deck=tile.Get_Bridge_Deck_CellClass();
			const int part=tile.ITType-(rail ? Tile::TrainBridgeSet : Tile::BridgeSet)+1;
			if (!(deck && (rail ? deck->Is_Overlay_Rail_Bridge() : deck->Is_Overlay_Bridge())) &&
				!BridgeStrike::Middle(part,Tile::BridgeMiddle1,Tile::BridgeMiddle2)) return;
			if (tile.IsUnderBridge && !BridgeStrike::InHeight(blast.at.Z,tile.Height)) return;
			strike.Apply(true,draw,[&] {return Map.Damage_Bridge(cell);},clear,[&] {
				if (!TacticalMap) return;
				Point2D point;
				TacticalMap->Coord_To_Pixel(blast.at,point);
				const int half=rail ? 96 : 128;
				TacticalMap->Register_Dirty_Area(Rect(point.X-half,point.Y-half,half*2,half*2),false);
			});
		};
		elevated(false);
		elevated(true);
		if (tile.Is_Overlay_Low_Bridge())
			strike.Apply(false,draw,[&] {return Map.Damage_Low_Bridge(cell);},clear,[]{});
		if (tile.Overlay>=0xCD && tile.Overlay<=0xE6)
			strike.Apply(false,draw,[&] {return Map.FUN_0057CCF0(cell);},clear,[]{});
	}

	bool Explosive() const {
		const int id=Map[cell].Overlay;
		return unsigned(id)<unsigned(OverlayTypes.Count()) && blast.damage>Rule->OverlayExplodeThreshold &&
			OverlayTypes[id]->IsExplosive;
	}
	void RemoveBarrel() const {
		auto& tile=Map[cell];
		tile.Register_For_Redraw();
		tile.Overlay=OVERLAY_NONE;
		tile.Recalc_Attributes(-1);
		Map.Update_Cell_Zone(tile.CellID);
		Map.Update_Cell_Subzones(tile.CellID);
		tile.BecomeUntargetable();
	}
	void DetonateBarrel() const {
		Mark_Bright_Anim(new AnimClass(Rule->BarrelExplode,blast.at,0,1,
			ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_CENTER),0,false),Rule->C4Warhead);
		Explosion_Damage(blast.at,Rule->AmmoCrateDamage,nullptr,Rule->C4Warhead,true,blast.owner);
	}
	int DebrisCount() const {return Rule->BarrelDebris.Count();}
	bool Chance(int percent) const {return Percent_Chance(percent);}
	void Debris(int i) const {new VoxelAnimClass(Rule->BarrelDebris[i],blast.at,0);}
	void Smoke() const {
		(new ParticleSystemClass(Rule->BarrelParticle,blast.at,0,0,COORD_NONE))->Spawn_Held_Particle(blast.at,blast.at);
	}
	void Particles() const {
		if (!blast.wh.Particle) return;
		const ParticleOrigin origin(&blast.wh);
		auto* psys=new ParticleSystemClass(blast.wh.Particle,blast.at,0,0,COORD_NONE,blast.owner);
		psys->Spawn_Held_Particle(blast.at,blast.at);
	}
};
} // namespace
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
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	int distance;
#endif
	ObjectClass *object;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const GameExtensions::Directional::ImpactArt* impactArt=nullptr;
	TechnoClass* areaTarget=nullptr;
	const auto* projectile=GameExtensions::Directional::Explosion::Take(&impactArt,&areaTarget);
	const YR::Common::Combat::Engine::Identity intended(areaTarget);
	const YR::Common::Combat::Engine::Identity attacker(source);
	if (warhead && GameExtensions::Battle::Enabled(YR_B_AREA)) {
		strength=GameExtensions::Battle::Damage(YR_B_AREA,source,nullptr,house,strength,
			warhead->Fetch_ID(),0);
		if (source && !attacker.Matches(source)) source=nullptr;
	}
#else
	DynamicVectorClass<DamageGroup *> groups;
	int i;
#endif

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
	GameExtensions::Battle::BlastDraws hitDraws;
	NativeAreaEntry request{coord,*warhead,source,house,strength,researcher!=nullptr,projectile,hitDraws,attacker};
	const auto entry=YR::ECS::AreaEntry::Begin(request,[&] {
		return request.Detonate(areaTarget && intended.Matches(areaTarget) ? areaTarget : nullptr);
	});
	const auto sea=GameExtensions::Sea::unified && GameExtensions::RulesActive() ?
		GameExtensions::Sea::Impact(warhead) : GameExtensions::Sea::ImpactRule{};
	const bool seaPulse=sea.rise && sea.frames!=0;
	// A surfacing-only pulse needs recipients, not ordinary damage or side effects.
	if (!entry.Collect() && !seaPulse) return entry.EarlyResult();
	YR::ECS::AreaHits groups;
	const bool timing=!entry.dispatched && GameExtensions::Battle::Enabled(YR_B_TARGET_TIMING);
	const bool triggerHit=!entry.dispatched && GameExtensions::Battle::Enabled(YR_B_TRIGGER_PLAN);
	const bool release=!entry.dispatched && (GameExtensions::Battle::Enabled(YR_B_HIT_RELEASE) ||
		GameExtensions::Battle::Enabled(YR_B_HIT_CHANGE));
	const GameExtensions::Battle::TargetEffects targetEffects{release,false,false,triggerHit};
#else
	if (!strength || Scen->Special.IsInert || warhead == 0) {
		return 1;
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (entry.ordinary && GameExtensions::Battle::Enabled(YR_B_AREA_VIEW)) {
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
	bool hit = entry.fieldHit;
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
	const YR::ECS::AreaShape coverage{coord,shape};
	const bool nativeEffects=coverage.Flat() && (warhead->EMPDuration || warhead->CurtainDuration);
	// A cylinder can admit additional footprint cells. Record native
	// eligibility before the hit cap selects the closest projected cells.
	std::optional<std::unordered_set<int>> spherical, expandedHulls;
	auto remember=[&](ObjectClass* target,int d) {
		if (d<=range) {
			if (!spherical) spherical.emplace();
			spherical->insert(target->Fetch_ID());
		}
	};
	const bool trackedAir = warhead->Affects_Air(coord.Z - cell_height, cptr->IsUnderBridge, Rule->DamageAirConsiderBridges);
	// Exact eligibility and distance are shared by spatially indexed sling candidates.
	auto collectPayload=[&](ObjectClass* candidate) {
		if (candidate->Fetch_RTTI()!=RTTI_UNIT) return;
		auto& carrier=*static_cast<UnitClass*>(candidate);
		if (!warhead->MaxAffect || !YR::ECS::AreaPresence::Carrier(carrier)) return;
		auto* link=TargetTracker.Find_Index(carrier.LiftedUnit);
		if (!link || !link->Data || link->Data->Fetch_RTTI()!=RTTI_UNIT) return;
		auto* cargo=static_cast<UnitClass*>(link->Data);
		if (!YR::ECS::AreaPresence::Suspended(*cargo,carrier,GameExtensions::Units::IsPayload)) return;
		if (cargo==source && !GameExtensions::AreaDamageAllowsSelf(cargo->Class->DamageSelf,
			GameExtensions::WarheadPolicy::AllowDamageOnSelf(warhead),crush)) return;
		if (Scen->Special.IsHarvesterImmune && Rule->HarvesterUnit.Is_In_List(cargo->Class)) return;
		const auto point=GameExtensions::Units::SlingPosition(carrier);
		const int d=coord.Distance_To(coverage.Project(point));
		if (nativeEffects) remember(cargo,coord.Distance_To(point));
		if (d>range) return;
		if (close && d<0x55 && cargo->IsIronCurtained() && !cargo->ForceShielded &&
			GameExtensions::Battle::Protection(*cargo,warhead,source,house,strength)<=0) blocked=true;
		const YR::Common::Combat::Engine::Identity host(&carrier);
		if (host.registration) groups.Add(cargo,d,1,warhead->CurtainDuration!=0,host.id,host.registration);
	};
	if (trackedAir) {
#else
	if (cell_height < coord.Z) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		YR::ECS::VisitBlastAir(AircraftTracker,cell,rings,[&](TechnoClass* techno) {
			if (!techno->IsActive || !techno->IsDown || techno->Strength<=0) return;
			collectPayload(techno);
			if (techno==source && !GameExtensions::AreaDamageAllowsSelf(
				source->Techno_Type_Class()->DamageSelf,
				GameExtensions::WarheadPolicy::AllowDamageOnSelf(warhead),false)) return;
			const int d=coord.Distance_To(coverage.Project(techno->PositionCoord));
			if (d>range) return;
			if (nativeEffects) remember(techno,coord.Distance_To(techno->PositionCoord));
			if (close && d<0x55 && techno->IsIronCurtained() && !techno->ForceShielded &&
				GameExtensions::Battle::Protection(*techno,warhead,source,house,strength)<=0) blocked=true;
			groups.Add(techno,d,warhead->MaxAffect,warhead->CurtainDuration!=0);
		});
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
		if ((strength || warhead->AllowZeroDamage) && unsigned(cptr->Overlay)<unsigned(OverlayTypes.Count())) {
#else
		if (cptr->Overlay != -1) {
#endif
			OverlayTypeClass *overlay = OverlayTypes[cptr->Overlay];

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			using YR::ECS::SpreadOverlay;
			const auto action=SpreadOverlay::Action(entry.oreLevels,overlay->IsTiberium,overlay->IsChainReaction,
				warhead->IsTiberiumDestroyer,chain);
			if (action==SpreadOverlay::Ore::Replace && TacticalMap) {
				cptr->Reduce_Tiberium(entry.oreLevels);
			} else if (action==SpreadOverlay::Ore::Chain) {
				Chain_Reaction_Damage(tcell);
				request.RefreshSource();
			}
#else
			if (overlay->IsChainReaction &&
				(!overlay->IsTiberium ||
				 warhead->IsTiberiumDestroyer) &&
				chain) {
				cptr->Reduce_Tiberium(strength / 10);
			}
#endif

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
		YR::ECS::BlastOccupiers<ObjectClass> occupants{cptr->Cell_Occupier(),cptr->Cell_Bridge_Occupier(),
			GameExtensions::Hull::At(cptr->CellID,false,true),GameExtensions::Hull::At(cptr->CellID,true,true)};
		while ((object=occupants.Next())!=nullptr) {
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
				auto radiusTo=[&](const Coord& to) { return coverage.GroundDistance(to,building && !m); };
				group->Distance=radiusTo(coverage.Project(point));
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
						groups.Add(object,(std::min)(range,int(radiusTo(coverage.Project(hitPoint)))),-1,warhead->CurtainDuration!=0);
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
			if (!Burrowed(target)) continue;
			const int d=YR::ECS::AreaPresence::DepthDistance(coord,target->Get_Coord(),reach,mode==2);
			if (d>=0) groups.Add(target,d,-1);
		}
	}
	request.RefreshSource();
	const bool combine=groups.Count() && strength && std::isfinite(warhead->PercentAtMax) &&
		GameExtensions::Battle::BlastMode(YR_B_POLICY_FOOTPRINT,*warhead,source,house,nullptr,
			{coord.X,coord.Y,coord.Z},strength)>=0;
	if (combine) groups.MergeBuildings(range,warhead->PercentAtMax);
	const YR::ECS::AreaDelivery delivery{timing,entry.fracture,triggerHit,release,entry.areaAmmo,
		warhead->EMPDuration!=0,entry.onlyBreak,strength!=0 || warhead->AllowZeroDamage};
	for (int j=0;j<groups.Count();++j) {
		const auto& record=groups[j];
		object=record.LiveTarget();
		request.RefreshSource();
		if (!object || !object->IsActive || object->Strength<=0) continue;
		const auto kind=object->Fetch_RTTI();
		if (kind==RTTI_BUILDING) {
			const auto* type=static_cast<BuildingClass*>(object)->Class;
			if (!type || type->IsInvisibleInGame) continue;
		}
		auto* unit=object->Is_Techno() ? static_cast<TechnoClass*>(object) : nullptr;
		if (blocked && (!unit || !unit->IsIronCurtained())) continue;
		const int d=kind==RTTI_AIRCRAFT && object->In_Air() ? record.Distance/2 : record.Distance;
		if (d>range) continue;
		const bool underground=j>=belowStart;
		NativeAreaTarget target{request,record,impactArt,object,unit,curtainOwner,strength,d,underground};
		if (!target.Present()) continue;
		const bool effects=!underground && (!nativeEffects || (spherical && spherical->contains(object->Fetch_ID())));
		const bool affect=coverage.Affects(underground,[&] { return object->In_Air(); });
		if (!affect && (!effects || !(warhead->EMPDuration || warhead->CurtainDuration))) continue;
		if (combine && kind==RTTI_BUILDING) {
			target.amount=groups.MergedDamage(object,strength);
			target.distance=0;
		}
		if (unit && GameExtensions::Battle::HitPolicy(YR_B_POLICY_AREA,*unit,source,house,
			*warhead,target.amount,target.distance).deny) continue;
		if (GameExtensions::Sea::unified && kind==RTTI_UNIT) {
			auto& boat=*static_cast<UnitClass*>(object);
			if ((!sea.damage && GameExtensions::Sea::Submerged(boat)) ||
				(!strength && !warhead->AllowZeroDamage && seaPulse && GameExtensions::Sea::Unified(boat))) {
				if (affect && seaPulse) {
					int pulse=0;
					const int previous=boat.SurfaceDelay;
					boat.Take_Damage(pulse,target.distance,warhead,source,false,false,house);
					if (record.LiveTarget() && boat.SurfaceDelay>previous) hit=true;
				}
				continue;
			}
		}
		if (affect && researcher && unit) {
			const auto* type=unit->Techno_Type_Class();
			if (type && AresRequirements::Reverse(*researcher,*type)) hit=true;
		}
		const bool first=unit && delivery.NeedsPulse() && groups.FirstPulse(record);
		const bool curtain=unit && effects && warhead->CurtainDuration && groups.LastCurtain(object,j);
		if (delivery.Commit(target,first,affect,effects,curtain,
			[&](bool& changed) { return target.Apply(targetEffects,changed); })) hit=true;
	}
	request.RefreshSource();
#else
	for (int j = 0; j < groups.Count(); j++) {
		object = groups[j]->Target;
		distance = groups[j]->Distance;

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
				if (object->Strength > 0 && present && distance <= range) {
					int damage = strength;
					object->Take_Damage(
						damage, distance, warhead,
						source, false, false, house);
					hit = true;
				}
			}
		}
	}

	for (int k = 0; k < groups.Count(); k++) {
		delete groups[k];
	}

	groups.Delete_All();
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	NativeAftermath world{request,cell,cell_height,isbridge};
	return YR::ECS::BlastAftermath::Apply(world,blocked,hit,strength,warhead->AllowZeroDamage);
#else
	if (blocked) {
		return 2;
	}

	double force =
		strength * 0.01 < 4.0 ? strength * 0.01 : 4.0;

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

	bool ion = warhead == Rule->IonCannonWarhead;
	cptr = &Map[cell];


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
					(warhead == Rule->IonCannonWarhead ||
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
					(warhead == Rule->IonCannonWarhead ||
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
			if (warhead == Rule->IonCannonWarhead ||
				Random_Pick(1, Rule->BridgeStrength) < strength) {
				if (Map.Damage_Low_Bridge(cell)) {
					cptr->BecomeUntargetable();
				}
			}
		}

		if (cptr->Overlay >= 0xCD && cptr->Overlay <= 0xE6) {
			if (warhead == Rule->IonCannonWarhead ||
				Random_Pick(1, Rule->BridgeStrength) < strength) {
				if (Map.FUN_0057CCF0(cell)) {
					cptr->BecomeUntargetable();
				}
			}
		}
	}

	if (cptr->Overlay != -1 &&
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
		ParticleSystemClass *psys = new ParticleSystemClass(
			warhead->Particle, coord, 0, 0, COORD_NONE, house);
		psys->Spawn_Held_Particle(coord, coord);
	}

	return !hit;
#endif
}


// FUNCTION: GAMEMD 0x0048A4F0
AnimTypeClass const * Combat_Anim(int damage, WarheadTypeClass const * warhead, LandType land, Coord const & coord)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	using YR::ECS::CombatArt;
	if (!damage || !warhead) return nullptr;
	damage=CombatArt::Magnitude(damage);
	const auto pick=[](int lo,int hi) {return Random_Pick(lo,hi);};
	CombatArt art;
	if (CombatArt::SplashEligible(land==LAND_WATER,warhead->IsConventional,coord.Z,
			[&] {return bool(Map[coord].IsUnderBridge);},
			[&] {return Map.Get_Height_GL(coord)+LEVEL_LEPTON_H*2;})) {
		using namespace GameExtensions::Battle;
		const YR_BImpactStyleV1* choice=nullptr;
		if (Enabled(YR_B_IMPACT_STYLE)) {
			auto e=Native(YR_B_IMPACT_STYLE,0);
			e.kind=YR_B_WATER_ART;
			e.owner.generation=YR::Common::Scenario().generation;
			e.type_index=warhead->Fetch_ID();
			e.position={coord.X,coord.Y,coord.Z};
			e.data.scene.type_name=warhead->Name();
			e.data.scene.frame=land;
			e.data.scene.layer=YR_B_WET_CELL|YR_B_NATIVE_SPLASH|YR_B_CONVENTIONAL;
			e.data.scene.resource=damage;
			choice=Decide(e).impact_style;
		}
		art=CombatArt::Water(damage,Rule->SplashList.Count(),choice && choice->mode==YR_B_ART_OMIT,
			choice ? choice->animations : nullptr,choice ? choice->count : 0,
			choice && choice->mode==YR_B_ART_DAMAGE ? choice->damage_step : 0,AnimTypes,pick);
	} else {
		art=CombatArt::Ground(damage,warhead==Rule->LightningWarhead,warhead->ExplosionSet.Count(),
			warhead->IsEMEffect,pick);
	}
	switch (art.source) {
		case CombatArt::Source::Splash: return Rule->SplashList[art.index];
		case CombatArt::Source::Lightning: return Rule->WeatherConBoltExplosion;
		case CombatArt::Source::Explosion: return warhead->ExplosionSet[art.index];
		case CombatArt::Source::Custom: return AnimTypes[art.index];
		default: return nullptr;
	}
#else
	if (damage == 0 || warhead == NULL) {
		return(NULL);
	}

	if (land == LAND_WATER && warhead->IsConventional && !Map[coord].IsUnderBridge && coord.Z < Map.Get_Height_GL(coord) + LEVEL_LEPTON_H * 2) {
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
#endif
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
	const YR_BPointV1 at{coord.X,coord.Y,coord.Z};
	const bool fps=FPSCounter::CurrentFrameRate>=Detail::GetMinFrameRate();
	const auto choice=YR::ECS::CombatLight::Select(damage,warhead ? warhead->CombatLightSize : 0.f,
		disable_flags,Options.DetailLevel!=0,fps,
		[&](bool detail,bool enoughFrames,unsigned& flags) {
			return GameExtensions::Battle::LightStyle(warhead,at,damage,detail,enoughFrames,flags);
		},
		[&](unsigned flags) {
			return GameExtensions::Battle::AllowFlash(YR_B_COMBAT_LIGHT,warhead,at,damage,flags);
		});
	if (choice.size<0) return;
	auto* light=new SpotLightClass(coord,choice.size);
	light->Disable(choice.flags);
#else
	if ((Options.DetailLevel && FPSCounter::CurrentFrameRate >= Detail::GetMinFrameRate()) || (disable_flags & 0xF)) {
		if (forced || warhead != NULL && warhead->IsBright) {
			int size;
			float scale = warhead->CombatLightSize;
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
#endif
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
