// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include "logic.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "goptions.h"
#include "game/extensions/smudge_fade.h"
#endif
#include "_bench.h"
#include "_map.h"
#include "_rules.h"
#include "_tactica.h"
#include "_vanim.h"
#include "aircraft.h"
#include "alphashp.h"
#include "anim.h"
#include "bench.h"
#include "blight.h"
#include "building.h"
#include "bullet.h"
#include "empulse.h"
#include "factory.h"
#include "globals.h"
#include "incdec.h"
#include "infantry.h"
#include "ion.h"
#include "ionblast.h"
#include "laser.h"
#include "light.h"
#include "mono.h"
#include "object.h"
#include "ovrlight.h"
#include "partsys.h"
#include "rules.h"
#include "scenario.h"
#include "session.h"
#include "tactical.h"
#include "tag.h"
#include "terrain.h"
#include "tiberium.h"
#include "unit.h"
#include "vanim.h"
#include "vein.h"
#include "wave.h"
#include "bench.hh"

#include <math.h>
#include "geometry.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/frame_cost.h"
#include "game/ecs/ordered_pass.h"
#include "game/ecs/logic_signals.h"
#include "game/production_index.h"
#include "simulation_fp.h"
#include "animtype.h"
#include "unittype.h"
#endif

ULONG COMRefCount;

// SYNTHETIC: GAMEMD 0x0055AD30 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x0055AD50 SYMBOL
// _$E123
// SYNTHETIC: GAMEMD 0x0055AD80 SYMBOL
// _$E126
// SYNTHETIC: GAMEMD 0x0055ADA0 SYMBOL
// _$E129
// SYNTHETIC: GAMEMD 0x0055ADC0 SYMBOL
// _$E132
// SYNTHETIC: GAMEMD 0x0055ADE0 SYMBOL
// _$E135
// SYNTHETIC: GAMEMD 0x0055AE00 SYMBOL
// _$E138
// SYNTHETIC: GAMEMD 0x0055AE20 SYMBOL
// _$E141
// SYNTHETIC: GAMEMD 0x0055AE60 SYMBOL
// _$E144
// SYNTHETIC: GAMEMD 0x0055AE90 SYMBOL
// _$E147
// SYNTHETIC: GAMEMD 0x0055AEC0 SYMBOL
// _$E150
// SYNTHETIC: GAMEMD 0x0055AEF0 SYMBOL
// _$E153
// SYNTHETIC: GAMEMD 0x0055AF00 SYMBOL
// _$E156
// SYNTHETIC: GAMEMD 0x0055AF20 SYMBOL
// _$E159

namespace Detail { unsigned MinFrameRate = 15; unsigned BufferZoneWidth = 5; unsigned GetMinFrameRate(void); }
namespace FPSCounter { extern unsigned CurrentFrameRate; bool ReducedEffects; }

// FUNCTION: GAMEMD 0x0055AF40
void __fastcall Set_Frame_Rate_Limit(int value)
{
	Detail::MinFrameRate = value;
}

// FUNCTION: GAMEMD 0x0055AF50
void __fastcall FUN_0055AF50(int value)
{
	Detail::BufferZoneWidth = value;
}

// FUNCTION: GAMEMD 0x0055AF60
unsigned Detail::GetMinFrameRate(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const unsigned wanted = 60u / static_cast<unsigned>(Options.GameSpeed < 1 ? 1 : (Options.GameSpeed > 6 ? 6 : Options.GameSpeed));
	if (FPSCounter::CurrentFrameRate >= wanted) {
		FPSCounter::ReducedEffects = false;
		return wanted < Detail::MinFrameRate ? wanted : Detail::MinFrameRate;
	}
#endif
	if (FPSCounter::ReducedEffects) {
		if (FPSCounter::CurrentFrameRate >= Detail::MinFrameRate + Detail::BufferZoneWidth) {
			FPSCounter::ReducedEffects = false;
			return Detail::MinFrameRate;
		}
		return Detail::MinFrameRate + Detail::BufferZoneWidth;
	}
	if (FPSCounter::CurrentFrameRate < Detail::MinFrameRate) {
		FPSCounter::ReducedEffects = true;
		return Detail::MinFrameRate + Detail::BufferZoneWidth;
	}
	return Detail::MinFrameRate;
}

#include "bomblist.h"
#include "disklaser.h"
#include "kamikaze.h"
#include "radsite.h"

bool FUN_0053A120(void);

#include "lightstorm.h"
#include "chronoscreen.h"

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/unit_spawn.h"
#include "game/ecs/object_turn.h"
#include "game/extensions/ordered_layers.h"
#include "game/extensions/heading.h"
#include "game/extensions/rule_views.h"
namespace {
FrameCost::Stage AiStage(RTTIType kind)
{
	switch (kind) {
		case RTTI_UNIT: return FrameCost::AiUnits;
		case RTTI_INFANTRY: return FrameCost::AiInfantry;
		case RTTI_AIRCRAFT: return FrameCost::AiAircraft;
		case RTTI_BUILDING: return FrameCost::AiBuildings;
		case RTTI_ANIM:
		case RTTI_VOXELANIM: return FrameCost::AiAnims;
		case RTTI_BULLET: return FrameCost::AiBullets;
		case RTTI_PARTICLE:
		case RTTI_PARTICLESYSTEM: return FrameCost::AiParticles;
		default: return FrameCost::AiOther;
	}
}
}

void LogicClass::Init()
{
    YR::ECS::ObjectTurn::Cleared(*this);
    BASECLASS::Init();
}

void LogicClass::Update_Objects()
{
    YR::ECS::ObjectTurn turn(*this);
    if (turn.Interrupted()) return;
    // The hidden roster is global. A nested layer owns only its own actors.
    if (turn.Root()) GameExtensions::Units::TickHiddenDeaths();
    while (auto* object=turn.Take(*this)) {
        if (object->Is_Techno()) {
            auto& actor=*static_cast<TechnoClass*>(object);
            if (GameExtensions::Units::BeforeAI(actor,turn) || !turn.Live()) continue;
            if (actor.Cargo.Is_Something_Attached() && actor.Cargo.ReloadersPresent) {
                actor.Cargo.Reload_Passengers(actor);
                if (!turn.Live()) continue;
            }
        }
		if (FrameCost::active || FrameCost::Local::level >= 2) {
			const auto kind = object->Fetch_RTTI();
			const auto anim = kind == RTTI_ANIM ? static_cast<AnimClass*>(object)->Type : nullptr;
			FrameCost::CallTimer cost(AiStage(kind), static_cast<unsigned>(kind), anim ? unsigned(anim->HeapID) + 1 : 0);
			if (kind == RTTI_UNIT) {
				const auto* unit = static_cast<UnitClass*>(object);
				cost.unit = {unit->Class ? unsigned(unit->Class->HeapID) + 1 : 0, unsigned(unit->CurrentMission) + 1};
			}
			object->AI();
		} else {
			object->AI();
		}
    }
}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static int Fog_Interval()
{
	// Zero means the next tick, never disable the recovery loop.
	const double interval = TICKS_PER_MINUTE * Rule->FogRate;
	return interval >= 2147483647.0 ? 2147483647 : interval > 1 ? int(interval) : 1;
}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void YR::ECS::LogicSignals::Run()
{
	if (Debug_Map || !LogicTags.Count()) return;
	TagPass::Run(LogicTags, [](TagClass& tag) {
		if (Poll(tag, *Scen)) return;
		// Re-read each group after callbacks. A script can change globals,
		// lighting or the mission timer without waiting for the next tag.
		if (Scen->IsCrateBeenPickedUp && tag.Spring(TEVENT_PICKUP_CRATE_ANY)) return;
		if (Scen->IsGlobalChanged && (tag.Spring(TEVENT_GLOBAL_SET) ||
			tag.Spring(TEVENT_GLOBAL_CLEAR) || tag.Spring(TEVENT_LOCAL_SET) ||
			tag.Spring(TEVENT_LOCAL_CLEAR))) return;
		if (Scen->IsAmbientLightChanged && (tag.Spring(TEVENT_AMBIENT_LESS_THAN) ||
			tag.Spring(TEVENT_AMBIENT_GREATER_THAN))) return;
		if (tag.Spring(TEVENT_TIME) || tag.Spring(TEVENT_RANDOM_TIME)) return;
		if (Scen->MissionTimer.Is_Active() && Scen->MissionTimer == 0)
			tag.Spring(TEVENT_MISSION_TIMER_EXPIRED);
	});
}
#endif

// FUNCTION: GAMEMD 0x0055AFB0
void LogicClass::AI(void)
{
	int index;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::RestoreSimulationFP();
    const bool fadeFog=Scen && Scen->Special.IsFogOfWar;
    GameExtensions::SmudgeFade::Tick(fadeFog && Session.Type!=GAME_NORMAL && Session.Type!=GAME_SKIRMISH,fadeFog);
	FrameCost::Timer logic_cost(FrameCost::Logic);
	GameExtensions::RuleViews::CheckOccupation();
	GameExtensions::Heading::IssueFormation();
	FrameCost::Timer trigger_cost(FrameCost::LogicTriggers);
#endif
	FramesThisSecond++;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::ECS::LogicSignals::Run();
#else
	for (LogicTriggerID = 0; LogicTriggerID < LogicTags.Count(); LogicTriggerID++) {
		TagClass * trig = LogicTags[LogicTriggerID];

		if (Scen->IsCrateBeenPickedUp) {
			if (trig->Spring(TEVENT_PICKUP_CRATE_ANY)) continue;
		}

		if (Scen->IsGlobalChanged) {
			if (trig->Spring(TEVENT_GLOBAL_SET)) continue;
			if (trig->Spring(TEVENT_GLOBAL_CLEAR)) continue;
			if (trig->Spring(TEVENT_LOCAL_SET)) continue;
			if (trig->Spring(TEVENT_LOCAL_CLEAR)) continue;
		}

		if (Scen->IsAmbientLightChanged) {
			if (trig->Spring(TEVENT_AMBIENT_LESS_THAN)) continue;
			if (trig->Spring(TEVENT_AMBIENT_GREATER_THAN)) continue;
		}

		if (trig->Spring(TEVENT_TIME)) continue;
		if (trig->Spring(TEVENT_RANDOM_TIME)) continue;

		if (Scen->MissionTimer.Is_Active() && Scen->MissionTimer == 0) {
			if (trig->Spring(TEVENT_MISSION_TIMER_EXPIRED)) continue;
		}
	}
#endif

	if (Scen->MissionTimer.Is_Active() && Scen->MissionTimer == 0) {
		Scen->MissionTimer.Stop();
		Map.Flag_To_Redraw(GS_REDRAW_ALL);
	}

	Scen->IsGlobalChanged = false;
	Scen->IsBridgeChanged = false;
	Scen->IsAmbientLightChanged = false;
	Scen->IsCrateBeenPickedUp = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	trigger_cost.Stop();
	FrameCost::Timer environment_cost(FrameCost::LogicEnvironment);
#endif

	if (Rule->IsShroudGrow && Rule->ShroudRate != 0 && Scen->ShroudTimer == 0) {
		Scen->ShroudTimer = TICKS_PER_MINUTE * Rule->ShroudRate;
		Map.Encroach_Shadow();
	}

	if (Frame % 120 == 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		FrameCost::Timer shroud_cost(FrameCost::Shroud);
#endif
		Map.FUN_00578100();
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Scen->Special.IsFogOfWar && Scen->FogTimer == 0) {
		Scen->FogTimer = Fog_Interval();
#else
	if (Scen->Special.IsFogOfWar && Rule->FogRate != 0 && Scen->FogTimer == 0) {
		Scen->FogTimer = TICKS_PER_MINUTE * Rule->FogRate;
#endif
		Map.Encroach_Fog();
	}

	if (Scen->DesiredAmbientLight != Scen->CurrentAmbientLight && Rule->AmbientLightChangeRate != 0 && Scen->AmbientChangeTimer == 0) {
		if (NukeFlash::IsFadingIn() || FUN_0053A120() || ChronoScreenEffect::Active()) {
			Scen->AmbientChangeTimer = Scen->NukeAmbientChangeRate;
		} else if (PsyDom::Active()) {
			Scen->AmbientChangeTimer = Scen->DominatorAmbientChangeRate;
		} else {
			Scen->AmbientChangeTimer = TICKS_PER_MINUTE * Rule->AmbientLightChangeRate;
		}

		Scen->DesiredAmbientLight = MAX(Scen->DesiredAmbientLight, 0);

		int value = 100.0 * Rule->AmbientLightChangeStep;

		if (Scen->DesiredAmbientLight < Scen->CurrentAmbientLight) {
			Scen->CurrentAmbientLight -= value;
			Scen->CurrentAmbientLight = MAX(Scen->CurrentAmbientLight, Scen->DesiredAmbientLight);
		} else {
			Scen->CurrentAmbientLight += value;
			Scen->CurrentAmbientLight = MIN(Scen->CurrentAmbientLight, Scen->DesiredAmbientLight);
		}
		Scen->IsAmbientLightChanged = true;
		Map.Update_Cell_Colors();
		Map.Flag_To_Redraw(GS_REDRAW_TACTICAL);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	environment_cost.Stop();
	FrameCost::Timer resource_cost(FrameCost::LogicResources);
#endif
	TiberiumClass::Tiberium_Growth();
	TiberiumClass::Tiberium_Spread();
	BombListInstance.Update();
	KamikazeInstance.Update();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	resource_cost.Stop();
	FrameCost::Timer team_cost(FrameCost::Teams);
	YR::ECS::TeamPass::Run(Teams, [](TeamClass& team) { team.AI(); });
#else
	DynamicVectorClass<TeamClass *> teams;
	for (index = 0; index < Teams.Count(); index++) {
		teams.Add(Teams[index]);
	}

	for (index = 0; index < teams.Count(); index++) {
		teams[index]->AI();
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	team_cost.Stop();
	FrameCost::Timer effect_cost(FrameCost::LogicEffects);
	FrameCost::Timer part_cost(FrameCost::EffectDisks);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	DiskLaserClass::Update_All();
#else
	for (index = DiskLasers.Count() - 1; index >= 0; index--) {
		DiskLasers[index]->AI();
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	part_cost.Next(FrameCost::EffectSpotlights);
#endif
	SpotLightClass::Update_All();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	part_cost.Next(FrameCost::EffectLasers);
#endif
	LaserDrawClass::Update_All();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	part_cost.Stop();
#endif
	IonStormClass::AI();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	FrameCost::Timer rad_cost(FrameCost::EffectRadiation);
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	RadSiteClass::Update_All();
#else
	for (index = RadSites.Count() - 1; index >= 0; index--) {
		RadSites[index]->AI();
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	rad_cost.Stop();
	effect_cost.Stop();
	FrameCost::Timer lighting_cost(FrameCost::Lighting);
#endif
	LightSourceClass::Process_Lighting(6);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	lighting_cost.Stop();
	FrameCost::Timer object_cost(FrameCost::Objects);
#endif
	EMPulseClass::Update_All();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Update_Objects();
	GameExtensions::LayerOrder::FinishDeaths();
#else
	for (index = 0; index < Count(); index++) {
		(*this)[index]->AI();
	}
#endif

	if (Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH) {
		for (index = 0; index < MoveFlashes.Count(); index++) {
			MoveFlashes[index]->AI();
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	object_cost.Stop();
	FrameCost::Timer map_cost(FrameCost::LogicMap);
#endif
	IonBlastClass::Update_All();
	AlphaShapeClass::Update_All();

	Map.Logic();

	TacticalMap->AI();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	map_cost.Stop();
	FrameCost::Timer factory_cost(FrameCost::LogicFactories);
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ProductionIndex::Advance();
#else
	for (index = 0; index < Factories.Count(); index++) {
		Factories[index]->AI();
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	factory_cost.Stop();
	FrameCost::Timer house_cost(FrameCost::Houses);
#endif
	for (HousesType house = HOUSE_FIRST; house < Houses.Count(); house++) {
		HouseClass * hptr = Houses[house];
		if (hptr) {
			hptr->AI();
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	house_cost.Stop();
#endif
	if (Map.Object_To_Follow() != NULL) {
		TacticalMap->Set_Tactical_Position(Coord(Map.Object_To_Follow()->Position));
	}
}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
// FUNCTION: GAMEMD 0x0055B720
void LogicClass::Environment_AI(void)
{
	if (Rule->IsShroudGrow && Rule->ShroudRate != 0 && Scen->ShroudTimer == 0) {
		Scen->ShroudTimer = TICKS_PER_MINUTE * Rule->ShroudRate;
		Map.Encroach_Shadow();
	}

	if (Scen->Special.IsFogOfWar && Rule->FogRate != 0 && Scen->FogTimer == 0) {
		Scen->FogTimer = TICKS_PER_MINUTE * Rule->FogRate;
		Map.Encroach_Fog();
	}

	for (int index = 0; index < Count(); index++) {
		FootClass *foot = (FootClass *)(*this)[index];
		if (foot->Is_Foot() && foot->Locomotion != NULL && !foot->IsSinking) {
			foot->Locomotion->Process();
		}
	}
}

#endif

// FUNCTION: GAMEMD 0x0055B880
void LogicClass::Detach(AbstractClass const * target, bool all)
{
	if (Is_Target_Tag(target)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		YR::ECS::TagPass::RemoveAll(LogicTags, static_cast<const TagClass*>(target));
#else
		for (int index = 0; index < LogicTags.Count(); index++) {
			if (target == (AbstractClass *)LogicTags[index]) {
				LogicTags.Delete_Index(index);
				index--;
			}
		}
#endif
	}
}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
// FUNCTION: GAMEMD 0x0055B8F0
void FUN_0055B8F0(void)
{
	int index;
	for (index = Anims.Count() - 1; index >= 0; index--) {
		AnimClass * anim = Anims[index];
		if (anim->IsSubmittedToLayer) anim->AI();
	}
	for (index = BuildingLights.Count() - 1; index >= 0; index--) {
		BuildingLightClass * blight = BuildingLights[index];
		if (blight->IsSubmittedToLayer) blight->AI();
	}
	for (index = Bullets.Count() - 1; index >= 0; index--) {
		BulletClass * bullet = Bullets[index];
		if (bullet->IsSubmittedToLayer) bullet->AI();
	}
	for (index = Buildings.Count() - 1; index >= 0; index--) {
		BuildingClass * building = Buildings[index];
		if (building->IsSubmittedToLayer) building->AI();
	}
	for (index = Aircraft.Count() - 1; index >= 0; index--) {
		AircraftClass * aircraft = Aircraft[index];
		if (aircraft->IsSubmittedToLayer) aircraft->AI();
	}
	for (index = Infantry.Count() - 1; index >= 0; index--) {
		InfantryClass * infantry = Infantry[index];
		if (infantry->IsSubmittedToLayer) infantry->AI();
	}
	for (index = Units.Count() - 1; index >= 0; index--) {
		UnitClass * unit = Units[index];
		if (unit->IsSubmittedToLayer) unit->AI();
	}
	for (index = ParticleSystems.Count() - 1; index >= 0; index--) {
		ParticleSystemClass * partsys = ParticleSystems[index];
		if (partsys->IsSubmittedToLayer) partsys->AI();
	}
	for (index = Terrains.Count() - 1; index >= 0; index--) {
		TerrainClass * terrain = Terrains[index];
		if (terrain->IsSubmittedToLayer) terrain->AI();
	}
	for (index = VoxelAnims.Count() - 1; index >= 0; index--) {
		VoxelAnimClass * voxelanim = VoxelAnims[index];
		if (voxelanim->IsSubmittedToLayer) voxelanim->AI();
	}
	for (index = Waves.Count() - 1; index >= 0; index--) {
		WaveClass * wave = Waves[index];
		if (wave->IsSubmittedToLayer) wave->AI();
	}
}

#endif

// FUNCTION: GAMEMD 0x0055BAA0
bool LogicClass::Submit(ObjectClass const * object, bool sort)
{
	if (object->IsSubmittedToLayer) {
		return(true);
	}

	if (BASECLASS::Submit(object, sort)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        if (!sort) YR::ECS::ObjectTurn::Inserted(*this,Count()-1,object);
#endif
		((ObjectClass *)object)->IsSubmittedToLayer = true;
		return(true);
	}

	return(false);
}

// FUNCTION: GAMEMD 0x0055BAE0
void LogicClass::Remove(ObjectClass * object)
{
	if (object->IsSubmittedToLayer) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Reuse the index lookup from Delete. Deleting a later object must
		// not replay the current one, even if multiple objects leave at once.
		const int removed = ID(object);
        if (removed >= 0 && Delete_Index(removed)) YR::ECS::ObjectTurn::Erased(*this,removed,object);
#else
		Delete(object);
#endif
		object->IsSubmittedToLayer = false;
	}
}

// TEMPLATE: GAMEMD 0x0055BB40
// ??0?$VectorClass@PAVTeamClass@@@@QAE@HPBQAVTeamClass@@@Z

unsigned FramesThisSecond=0;
