// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/achievement_combat.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#endif
#include "geometry.h"
#include "capmgr.h"
#include "_rules.h"
#include "anim.h"
#include "animtype.h"
#include "building.h"
#include "builtype.h"
#include "mission.h"
#include "unit.h"
#include "unittype.h"
#include "house.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/engine_lifetime.h"
#include "game/engine_combat.h"
#include "game/engine_conversion.h"
#include "game/extensions/yrpp_b2_overload.inc"
#include "game/extensions/yrpp_b_native.h"
#include "globals.h"
#include "psystype.h"
#include "game/extensions/unit_runtime.h"
#include "persistence/load_reference.h"
#endif
#include "partsys.h"
#include "rules.h"
#include "scenario.h"
#include "techno.h"
#include "voc.h"
#include "ccrand.h"

#include "side.h"
extern "C" const CLSID CLSID_CaptureManagerClass;

// SYNTHETIC: GAMEMD 0x00471540 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x00471570 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x00471590 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x004715B0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x004715D0 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x004715F0 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x00471610 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x00471650 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x00471680 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x004716B0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x004716E0 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x004716F0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x00471710 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x00471730 SYMBOL
// _$E41
// SYNTHETIC: GAMEMD 0x00471750 SYMBOL
// _$E87
// SYNTHETIC: GAMEMD 0x00471790 SYMBOL
// _$E85
DynamicVectorClass<CaptureManagerClass *> CaptureManagerArray;

#include "swizzle.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "persiststream.h"
#include <memory>
#include "game/extensions/unit_runtime.h"
#include "game/extensions/unit_spawn.h"
#include "game/extensions/counter_runtime.h"
#include "game/extensions/slot_runtime.h"
#include "game/extensions/unit_nearby.h"
#if defined(YR_X64_DX11)
#include "game/render_links.h"
#endif
#include <vector>
#endif

// FUNCTION: GAMEMD 0x004717D0
CaptureManagerClass::CaptureManagerClass(TechnoClass * owner, int damage, bool infinite) :
	AbstractClass(),
	ControlNodes(),
	Owner(owner)
{
	MaxControlNodes = damage;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	TransferDelay = 0;
#endif
	InfiniteMindControl = infinite;
	OverloadDeathSoundPlayed = false;
	OverloadDamageDelay = 30;
	OverloadPipState = 0;
	CaptureManagerArray.Add(this);
}

// FUNCTION: GAMEMD 0x00471890
CaptureManagerClass::CaptureManagerClass(void) :
	AbstractClass(),
	ControlNodes()
{
	Owner = 0;
	MaxControlNodes = 1;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	TransferDelay = 0;
#endif
	InfiniteMindControl = false;
	OverloadDeathSoundPlayed = false;
	OverloadDamageDelay = 30;
	OverloadPipState = 0;
	CaptureManagerArray.Add(this);
}

// FUNCTION: GAMEMD 0x00471950
CaptureManagerClass::CaptureManagerClass(NoInitClass const & x) :
	AbstractClass(x),
	ControlNodes()
{
}

// FUNCTION: GAMEMD 0x004719A0
CaptureManagerClass::~CaptureManagerClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A cancelled restore has no resolved units to release these links.
	NativeSave::ClearOwnedNodes(ControlNodes);
#endif
	CaptureManagerArray.Delete(this);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void GameExtensions::Units::Handoff(TechnoClass& firer,TechnoClass& target,int mode)
{
	if (!RulesActive() || !firer.IsActive || !target.IsActive || firer.Strength<=0 || target.Strength<=0 ||
		firer.IsInLimbo || target.IsInLimbo || !firer.House) return;
	if (mode==1 && (!target.MindControlledBy || target.MindControlledBy==&firer || firer.House!=target.House)) {
		Counters::Slots::ReceivePending(firer,target);
		return;
	}
	if (firer.House!=target.House) return;
	auto* donor=mode==1 ? target.MindControlledBy : &firer;
	auto* receiver=mode==1 ? firer.CaptureManager : target.CaptureManager;
	auto* sender=donor ? donor->CaptureManager : nullptr;
	if ((mode!=1 && mode!=2) || !receiver || !sender || sender==receiver) return;
	if (mode==2 && Counters::Slots::Controller(firer)) {
		Counters::Slots::TransferConnections(firer,target,-1);
		return;
	}
	// Native control nodes have no target-to-slot index. Inspect only
	// this donor's list at detonation, preserving its order on transfer.
	for (int i=0;i<sender->ControlNodes.Count();) {
		if (receiver->CannotControlAnyMore()) return;
		auto* node=sender->ControlNodes[i];
		if (!node || !node->Unit || (mode==1 && node->Unit!=&target)) { ++i; continue; }
		if (!receiver->Accept_Control(*sender,i)) ++i;
		if (mode==1) return;
	}
}

bool CaptureManagerClass::Accept_Control(CaptureManagerClass& sender, int index)
{
	const bool bySlot=Owner && GameExtensions::Counters::Slots::Controller(*Owner);
	if (bySlot!=(sender.Owner && GameExtensions::Counters::Slots::Controller(*sender.Owner))) return false;
	if (!GameExtensions::RulesActive() || this==&sender || !Owner || !sender.Owner || !Owner->House ||
		Owner->House!=sender.Owner->House || Owner->CaptureManager!=this || sender.Owner->CaptureManager!=&sender ||
		!Owner->IsActive || !sender.Owner->IsActive || Owner->IsInLimbo || sender.Owner->IsInLimbo ||
		Owner->Strength<=0 || sender.Owner->Strength<=0 || Owner->Deactivated || Owner->IsUnderEMP() ||
		Owner->MindControlledBy || Owner->MindControlledByHouse ||
		(Owner->Fetch_RTTI()==RTTI_BUILDING && !Owner->IsPowerOnline()) ||
		CannotControlAnyMore() ||
		unsigned(index)>=unsigned(sender.ControlNodes.Count())) return false;
	const auto* source = GameExtensions::Units::Traits(sender.Owner->Techno_Type_Class()->Name());
	const auto* dest = GameExtensions::Units::Traits(Owner->Techno_Type_Class()->Name());
	if (!source || !(source->flags & YR_CONTROL_SEND) || !dest || !(dest->flags & YR_CONTROL_RECEIVE)) return false;
	auto* node = sender.ControlNodes[index];
	if (!node || !node->Unit || node->Unit==Owner || node->Unit->MindControlledBy!=sender.Owner ||
		!node->Unit->IsActive || node->Unit->IsInLimbo || node->Unit->Strength<=0 || !node->OriginalOwner) return false;
	if (!bySlot && GameExtensions::Battle::ControlBudget(*Owner,node->Unit,YR_B_BUDGET_TRANSFER)==0) return false;
	if (node->Unit->House!=Owner->House || (!bySlot && GameExtensions::Counters::Active(YR_CT_MIND) &&
		(GameExtensions::Counters::Run(YR_CT_MIND,Owner->House,Owner->Techno_Type_Class()->Name(),
			Owner,node->Unit,ControlNodes.Count())&YR_CT_DENY))) return false;
	GameExtensions::Battle::ControlNote moved(YR_B_CONTROL_MOVE,Owner,node->Unit,node->OriginalOwner,sender.Owner);
	const GameExtensions::Counters::Slots::ControlMove move{sender,*this,index};
	if (!(bySlot ? move.MoveWithLinks() : move.MoveNode())) return false;
	GameExtensions::Units::TransferFeedback(*sender.Owner,false);
	GameExtensions::Units::TransferFeedback(*Owner,true);
	moved.Commit();
	return true;
}

namespace YR::Common::Conversion::Engine {
// Unpacking places the building first. Packing must clear its foundation
// before placing the replacement, and Limbo normally drops control links.
static const TechnoClass* packingSource=nullptr;

bool RetainsControlDuringPacking(const TechnoClass& source)
{
	return packingSource==&source && YR::Common::Engine::retiring!=&source;
}

void LimboForPacking(TechnoClass& source)
{
	struct Scope {
		const TechnoClass* previous=packingSource;
		~Scope() { packingSource=previous; }
	} scope;
	packingSource=&source;
	source.Limbo();
}
}

void YR::Common::Conversion::Engine::TransferDeploymentControl(TechnoClass& source,TechnoClass& result)
{
	// Placement has succeeded under the current owner. Keep the original
	// node and its release owner, avoiding a second ownership transition.
	if (!source.House || source.House!=result.House || !result.IsActive || result.IsInLimbo ||
		result.MindControlledBy || result.MindControlledByHouse || result.MindControlledByAUnit) return;
	if (auto* controller=source.MindControlledBy) {
		auto* manager=controller->CaptureManager;
		// Custom slot controllers also own an independent victim-ID ledger.
		if (!manager || manager->Owner!=controller || GameExtensions::Counters::Slots::Controller(*controller)) return;
		ControlNode* link=nullptr;
		for (int i=manager->ControlNodes.Count()-1;i>=0;--i) {
			auto* candidate=manager->ControlNodes[i];
			if (candidate && candidate->Unit==&source) { link=candidate; break; }
		}
		if (!link || !link->OriginalOwner) return;
		link->Unit=&result;
		source.MindControlledBy=nullptr;
		result.MindControlledBy=controller;
		YR_LINKS_CHANGED(controller);
	} else if (source.MindControlledByHouse) {
		result.MindControlledByHouse=source.MindControlledByHouse;
		result.OriginallyOwnedByHouse=source.OriginallyOwnedByHouse;
		source.MindControlledByHouse=nullptr;
		source.OriginallyOwnedByHouse=nullptr;
	}
	result.MindControlledByAUnit=source.MindControlledByAUnit;
	source.MindControlledByAUnit=false;
	auto* ring=source.MindControlRingAnim;
	if (!ring || ring->OwnerObject!=&source || !ring->IsActive || result.MindControlRingAnim) return;
	source.MindControlRingAnim=nullptr;
	result.MindControlRingAnim=ring;
	const bool building=result.RTTI==RTTI_BUILDING;
	const int height=building ? static_cast<BuildingClass&>(result).Class->ZHeight*LEVEL_LEPTON_H :
		result.Techno_Type_Class()->MindControlRingOffset;
	const YR::Common::Combat::Engine::Identity recipient(&result),animation(ring);
	ring->Attach_To(nullptr);
	if (!recipient.Matches(&result) || result.MindControlRingAnim!=ring) return;
	if (!animation.Matches(ring) || !ring->IsActive || ring->OwnerObject) {
		result.MindControlRingAnim=nullptr;
		return;
	}
	ring->Set_Coord(result.Center_Coord()+Coord(0,0,height));
	ring->ZAdjust=building ? -1024 : 0;
	ring->Attach_To(&result);
}

bool GameExtensions::Counters::Slots::ControlMove::MoveNode() const
{
	// Keep the exact node (including OriginalOwner). Failure to grow the
	// receiver leaves the sender, target and both ledgers untouched.
	auto* node=sender.ControlNodes[index];
	if (!receiver.ControlNodes.Add(node)) return false;
	sender.ControlNodes.Delete_Index(index);
	node->Unit->MindControlledBy=receiver.Owner;
	node->Unit->Wake_Tactical_Marker();
	node->LinkDrawTimer=Rule->MindControlAttackLineFrames;
	YR_LINKS_CHANGED(sender.Owner);
	YR_LINKS_CHANGED(receiver.Owner);
	return true;
}

int GameExtensions::Counters::Slots::TakeBatch(CaptureManagerClass& sender,CaptureManagerClass& receiver,int count)
{
	// Slot senders share one quota across controlled and partial targets.
	// Native-only senders retain the ordinary manager order.
	auto* from=sender.Owner;
	auto* to=receiver.Owner;
	if (!from || !to || !count) return 0;
	if (Controller(*from)) return TransferConnections(*from,*to,count);
	const YR::Common::Combat::Engine::Identity source(from),target(to);
	int taken=0;
	for (int i=sender.ControlNodes.Count()-1; i>=0 && (count<0 || taken<count); --i) {
		if (receiver.CannotControlAnyMore()) break;
		if (receiver.Accept_Control(sender,i)) ++taken;
		if (!source.Matches(from) || !target.Matches(to) || from->CaptureManager!=&sender ||
			to->CaptureManager!=&receiver) return taken;
	}
	return taken;
}

void CaptureManagerClass::Transfer_AI()
{
	if (TransferDelay>0) --TransferDelay;
	if (!(Frame%15) && Owner && Owner->CounterData) GameExtensions::Counters::Slots::StartDiscovery(*Owner);
	if (Frame%15 || TransferDelay || !Owner || !Owner->House || Owner->IsInLimbo || !Owner->IsActive ||
		CannotControlAnyMore()) return;
	const auto* cfg = GameExtensions::Units::Traits(Owner->Techno_Type_Class()->Name());
	if (!cfg || !cfg->control_count || cfg->control_range<=0 || cfg->control_range>512*CELL_LEPTON ||
		!(cfg->flags & YR_CONTROL_RECEIVE) || Owner->Deactivated || Owner->IsUnderEMP() ||
		Owner->MindControlledBy || Owner->MindControlledByHouse ||
		(Owner->Fetch_RTTI()==RTTI_BUILDING && !Owner->IsPowerOnline())) return;
	// Search every 15 ticks. Duplicate cells of one
	// building and jumpjet overlaps must not consume two per-sender quotas.
	struct Source { int distance,id; CaptureManagerClass* manager; };
	std::vector<Source> sources;
	auto consider=[&](TechnoClass& t) {
			if (t.House!=Owner->House || !t.CaptureManager ||
				(!t.CaptureManager->ControlNodes.Count() && !GameExtensions::Counters::Slots::HasConnections(t))) return false;
			const auto* entry = GameExtensions::Units::Traits(t.Techno_Type_Class()->Name());
			if (!entry || !(entry->flags & YR_CONTROL_SEND)) return false;
			const int distance = Owner->Distance(&t);
			if (distance<=cfg->control_range) sources.push_back({distance,t.Fetch_ID(),t.CaptureManager});
			return false;
		};
	// The manager registry also includes airborne donors. For large ranges
	// checking its owners once avoids probing up to a whole map of cells.
	// Distance() accounts for building footprints, including at the edge.
	if (cfg->control_range>40*CELL_LEPTON) {
		for (int i=0;i<CaptureManagerArray.Count();++i) {
			auto* manager=CaptureManagerArray[i];
			auto* t=manager ? manager->Owner : nullptr;
			if (t && t!=Owner && t->CaptureManager==manager && t->IsActive &&
				!t->IsInLimbo && t->Strength>0) consider(*t);
		}
	} else {
		GameExtensions::Units::Nearby(*Owner,Owner->Center_Coord().As_Cell(),
			1+cfg->control_range/CELL_LEPTON,consider);
	}
	std::sort(sources.begin(),sources.end(),[](const Source& a,const Source& b) {
		return a.distance!=b.distance ? a.distance<b.distance : a.id<b.id;
	});
	CaptureManagerClass* last=nullptr;
	const YR::Common::Combat::Engine::Identity receiving(Owner);
	auto* receiver=Owner;
	for (const auto& source : sources) {
		if (last==source.manager) continue;
		last=source.manager;
		auto* donor=last->Owner;
		const YR::Common::Combat::Engine::Identity sending(donor);
		const int taken=GameExtensions::Counters::Slots::TakeBatch(*last,*this,cfg->control_count);
		if (!receiving.Matches(receiver) || receiver->CaptureManager!=this) return;
		if (taken && !(cfg->flags & YR_CONTROL_ALL)) GameExtensions::Counters::Slots::StartDiscovery(*Owner);
		if (donor && sending.Matches(donor) && donor->CaptureManager==last &&
			(!taken || !cfg->control_cooldown) && (cfg->control_count<0 || taken<cfg->control_count))
			GameExtensions::Counters::Slots::RememberReceiver(*donor,*Owner,taken);
		if (taken) {
			TransferDelay=cfg->control_cooldown;
			if (!(cfg->flags & YR_CONTROL_ALL) || CannotControlAnyMore()) return;
		}
	}
}
#endif

// FUNCTION: GAMEMD 0x00471A50
void CaptureManagerClass::HandleOverload(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Transfer_AI();
	const bool custom=Owner && GameExtensions::Counters::Slots::Controller(*Owner);
	const double load=custom ? GameExtensions::Counters::Slots::NativeOverload(*Owner) : double(ControlNodes.Count());
	if (custom && !(load>0.)) {
		if (OverloadPipState>0) --OverloadPipState;
		if (OverloadDamageDelay>0) --OverloadDamageDelay;
		OverloadDeathSoundPlayed=false;
		return;
	}
	if ((!custom && !InfiniteMindControl) || !Rule || !Owner) return;
	const bool configured=Rule->OverloadCount.Count() && Rule->OverloadFrames.Count() &&
		Rule->OverloadDamage.Count();
	if (!configured && !GameExtensions::Battle::Enabled(YR_B_OVERLOAD)) return;
#else
	if (!InfiniteMindControl) return;
#endif
	if (OverloadPipState > 0) --OverloadPipState;
	if (OverloadDamageDelay > 0) {
		--OverloadDamageDelay;
		return;
	}
	int stage = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	while (configured && load > Rule->OverloadCount[stage]) {
#else
	while (ControlNodes.Count() > Rule->OverloadCount[stage]) {
#endif
		if (stage >= Rule->OverloadCount.Count() - 1) break;
		++stage;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	namespace OL=GameExtensions::Battle::Overload;
	auto* controller=Owner;
	const auto* type=controller->Techno_Type_Class();
	const OL::Query query{controller->House,controller,type ? type->Fetch_Heap_ID() : -1,ControlNodes.Count()};
	stage=query.Read(OL::Step,stage,configured ? stage : -1);
	if (stage<0) return;
	OverloadDamageDelay=query.Read(OL::Delay,stage,OL::At(Rule->OverloadFrames,stage));
	int damage=query.Read(OL::Damage,stage,OL::At(Rule->OverloadDamage,stage));
	if (damage<=0) {
		OverloadDeathSoundPlayed=false;
		return;
	}
	const int system=query.Read(OL::System,stage,-2,ParticleSystemTypes.Count()-1);
	const auto* spark=system==-2 ? Rule->DefaultSparkSystem : system<0 ? nullptr : ParticleSystemTypes[system];
	const int count=spark ? query.Read(OL::Particles,stage,5,256) : 0;
	const int sound=OverloadDeathSoundPlayed ? -1 :
		query.Read(0,stage,Rule->MasterMindOverloadDeathSound,VocArray.Count()-1);
	const auto position=controller->PositionCoord;
	const YR::Common::Combat::Engine::Identity identity(controller);
	OverloadPipState=10;
	OverloadDeathSoundPlayed=true;
    const GameExtensions::AchievementCombat::Overload achievementOverload(controller);
	controller->Take_Damage(damage,0,Rule->C4Warhead,NULL,false,false,NULL);
	if (sound>=0) VocClass::PlayAt(sound,position,NULL);
	// Each requested system consumes its own native random pair and spawn.
	for (int i=0; i<count; ++i) {
		Coord where(position.X+Random_Pick(-200,200),position.Y+Random_Pick(-200,200),position.Z+100);
		new ParticleSystemClass(spark,where);
	}
	if (stage>0 && identity.Matches(controller) && controller->IsActive &&
		controller->CaptureManager==this && controller->Strength>0 && !controller->IsInLimbo && !controller->IsSinking) {
		const float rate=stage==1 ? 0.015f : 0.03f;
		controller->RockingSidewaysPerFrame=Random_Pick(0,100)<50 ? -rate : rate;
	}
#else
	OverloadDamageDelay = Rule->OverloadFrames[stage];
	int damage = Rule->OverloadDamage[stage];
	if (damage > 0) {
		OverloadPipState = 10;
		Owner->Take_Damage(damage, 0, Rule->C4Warhead, NULL, false, false, NULL);
		if (!OverloadDeathSoundPlayed) {
			VocClass::PlayAt(Rule->MasterMindOverloadDeathSound, Owner->PositionCoord, NULL);
			OverloadDeathSoundPlayed = true;
		}
		for (int i = 0; i < 5; ++i) {
			Coord where(Owner->PositionCoord.X + Random_Pick(-200, 200),
				Owner->PositionCoord.Y + Random_Pick(-200, 200),
				Owner->PositionCoord.Z + 100);
			new ParticleSystemClass(Rule->DefaultSparkSystem, where);
		}
		if (stage > 0 && Owner->IsActive) {
			float rate = 0.015f;
			if (stage != 1) rate = 0.03f;
			if (Random_Pick(0, 100) < 50) rate = -rate;
			Owner->RockingSidewaysPerFrame = rate;
		}
	} else {
		OverloadDeathSoundPlayed = false;
	}
#endif
}

// FUNCTION: GAMEMD 0x00471C90
bool CaptureManagerClass::CanCapture(TechnoClass * techno)
{
	if (techno == NULL) {
		return false;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool slots=Owner && GameExtensions::Counters::Slots::Controller(*Owner);
	if (slots && techno->CurrentMission!=MISSION_DECONSTRUCTION && techno->CurrentMission!=MISSION_CONSTRUCTION &&
		techno->MindControlledBy && techno->MindControlledBy->House==Owner->House &&
		!techno->Techno_Type_Class()->ImmuneToPsionics && !techno->Has_Ability(ABILITY_PSIONICS_IMMUNE) &&
		!(techno->BunkerLinkedItem && techno->RTTI==RTTI_UNIT) && !techno->IsIronCurtained())
		return GameExtensions::Counters::Slots::CanLink(*Owner,*techno);
#endif
	if (techno->Owner_HouseClass() == Owner->Owner_HouseClass()) {
		return false;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (techno->Techno_Type_Class()->ImmuneToPsionics || techno->Has_Ability(ABILITY_PSIONICS_IMMUNE)) {
#else
	if (techno->Techno_Type_Class()->ImmuneToPsionics) {
#endif
		return false;
	}
	if (techno->BunkerLinkedItem != NULL && techno->RTTI == RTTI_UNIT) {
		return false;
	}
	if (techno->IsMindControlled()) {
		return false;
	}
	if (techno->MindControlledByHouse != NULL) {
		return false;
	}
	if (techno->IsIronCurtained()) {
		return false;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (slots) return techno->CurrentMission!=MISSION_DECONSTRUCTION && techno->CurrentMission!=MISSION_CONSTRUCTION &&
		GameExtensions::Counters::Slots::CanLink(*Owner,*techno);
	if (GameExtensions::Counters::Active(YR_CT_MIND) &&
		(GameExtensions::Counters::Run(YR_CT_MIND,Owner->House,Owner->Techno_Type_Class()->Name(),
			Owner,techno,ControlNodes.Count())&YR_CT_DENY)) return false;
	if (Owner && GameExtensions::Battle::Enabled(YR_B_CONTROL_BUDGET)) {
		const int mode=GameExtensions::Battle::ControlBudget(*Owner,techno,YR_B_BUDGET_PROBE);
		if (mode>=0) return mode!=0 && techno->CurrentMission!=MISSION_DECONSTRUCTION &&
			techno->CurrentMission!=MISSION_CONSTRUCTION;
	}
#endif
	if (InfiniteMindControl || ControlNodes.Count() < MaxControlNodes || MaxControlNodes == 1) {
		if (techno->CurrentMission == MISSION_DECONSTRUCTION || techno->CurrentMission == MISSION_CONSTRUCTION) {
			return false;
		}
		return true;
	}
	return false;
}

// FUNCTION: GAMEMD 0x00471D40
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b3_air.inc"
#include "game/extensions/yrpp_b3_special.inc"
#endif
bool CaptureManagerClass::CaptureUnit(AbstractClass * target)
{
	if (target == NULL) {
		return false;
	}
	TechnoClass * techno = (target->AbstractFlags & 1) ? (TechnoClass *)target : NULL;
	if (!CanCapture(techno)) {
		return false;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool custom=Owner && MaxControlNodes>1 && !InfiniteMindControl &&
		GameExtensions::Battle::Enabled(YR_B_CONTROL_BUDGET) && !GameExtensions::Counters::Slots::Controller(*Owner);
	static thread_local bool replacing=false;
	if (custom && replacing) return false;
	struct BudgetScope {
		bool active;
		explicit BudgetScope(bool enter) : active(enter) { if (active) replacing=true; }
		~BudgetScope() { if (active) replacing=false; }
	} scope(custom);
	if (custom) {
		auto* holder=Owner;
		const YR::Common::Combat::Engine::Identity controller(holder),candidate(techno);
		const auto* house=holder->House;
		const auto* original=techno->House;
		int mode=GameExtensions::Battle::ControlBudget(*holder,techno,YR_B_BUDGET_COMMIT);
		if (!mode || (mode<0 && ControlNodes.Count()>=MaxControlNodes)) return false;
		// Evict only the required prefix, and require one fewer link per
		// step. Callbacks can change costs, ownership or remove a candidate.
		while (mode==2) {
			const int before=ControlNodes.Count();
			if (!before || !ControlNodes[0] || !ControlNodes[0]->Unit ||
				!FreeUnit(ControlNodes[0]->Unit) || !controller.Matches(holder) ||
				!candidate.Matches(techno) || holder->CaptureManager!=this ||
				holder->House!=house || techno->House!=original || holder->IsInLimbo ||
				techno->IsInLimbo || !holder->IsActive || !techno->IsActive ||
				holder->Strength<=0 || techno->Strength<=0 || ControlNodes.Count()!=before-1 ||
				!CanCapture(techno)) return false;
			mode=GameExtensions::Battle::ControlBudget(*holder,techno,YR_B_BUDGET_COMMIT);
			if (mode<=0) return false;
		}
	}
#endif
	if (MaxControlNodes == 1
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& !InfiniteMindControl && !GameExtensions::Counters::Slots::Controller(*Owner)
#endif
	) {
		FreeAll();
	}

	HouseClass * previous = techno->Owner_HouseClass();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Battle::ControlNote linked(YR_B_CONTROL_LINK,Owner,techno,previous,nullptr,
		GameExtensions::Battle::Special::Capture::Source(Owner,techno));
	YR::Common::Engine::OwnerTransfer transfer(*techno, Owner->Owner_HouseClass(), YR::Common::OwnerReason::Control);
#endif
	if (!techno->Captured(Owner->Owner_HouseClass(), true)) {
		return false;
	}

	ControlNode * node = new ControlNode;
	node->Unit = techno;
	node->OriginalOwner = previous;
	ControlNodes.Add(node);
	YR_LINKS_CHANGED(Owner);
	techno->MindControlledBy = Owner;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	techno->Wake_Tactical_Marker();
#endif
	node->LinkDrawTimer = Rule->MindControlAttackLineFrames;

	if (techno != NULL && techno->RTTI == RTTI_UNIT && ((techno->RTTI == RTTI_UNIT) ? (UnitClass *)techno : NULL)->Class->IsSimpleDeployer && techno->CurrentMission == MISSION_UNLOAD) {
	} else if (techno->CurrentMission != MISSION_DECONSTRUCTION && techno->CurrentMission != MISSION_CONSTRUCTION) {
		techno->Guard();
	}

	DecideUnitFate(techno);

	BuildingClass * building;
	Coord ring;
	if (target->RTTI == RTTI_BUILDING) {
		building = (BuildingClass *)target;
		ring = techno->Center_Coord() + Coord(0, 0, building->Class->ZHeight * LEVEL_LEPTON_H);
	} else {
		building = NULL;
		ring = techno->Center_Coord() + Coord(0, 0, techno->Techno_Type_Class()->MindControlRingOffset);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* selected=GameExtensions::Battle::AirArt::Select(*techno,Owner,2,Rule->ControlledAnimationType,
		GameExtensions::Battle::Special::Capture::Source(Owner,techno));
	auto* anim=selected ? new AnimClass(selected,ring,0,1,ShapeFlags_Type(0x600),0,false) : nullptr;
	if (anim && anim->IsInLimbo) { anim->Release(); anim=nullptr; }
#else
	AnimClass * anim = new AnimClass(Rule->ControlledAnimationType, ring, 0, 1, (ShapeFlags_Type)0x600, 0, false);
#endif
	techno->MindControlRingAnim = anim;
	if (anim != NULL) {
		anim->Attach_To(techno);
		if (building != NULL) {
			techno->MindControlRingAnim->ZAdjust = -1024;
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	transfer.Commit();
	linked.Commit();
#endif
	return true;
}

// FUNCTION: GAMEMD 0x00471F90
bool CaptureManagerClass::FUN_00471F90(AbstractClass * ptr)
{
	for (int index = ControlNodes.Count() - 1; index >= 0; index--) {
		ControlNode * node = ControlNodes[index];
		if (node->Unit == ptr) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (node->Unit && YR::Common::Conversion::Engine::RetainsControlDuringPacking(*node->Unit))
				return true;
			GameExtensions::Battle::ControlNote lost(YR_B_CONTROL_LOST,Owner,node->Unit,node->OriginalOwner);
#endif
			delete node;
			ControlNodes.Delete_Index(index);
			YR_LINKS_CHANGED(Owner);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			lost.Commit();
#endif
		}
	}
	return true;
}

// FUNCTION: GAMEMD 0x00471FF0
bool CaptureManagerClass::FreeUnit(TechnoClass * techno)
{
	if (techno == NULL) {
		return false;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Weighted replacement always starts at the oldest link. Shrinking
	// starts at the newest. Both endpoints can be removed without a scan.
	int start=ControlNodes.Count()-1;
	if (start>0 && ControlNodes[0] && ControlNodes[0]->Unit==techno) start=0;
	for (int index=start;index>=0;--index) {
#else
	for (int index = ControlNodes.Count() - 1; index >= 0; index--) {
#endif
		ControlNode * node = ControlNodes[index];
		if (node->Unit == techno) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const auto* holder=Owner;
			const YR::Common::Combat::Engine::Identity controller(holder),victim(techno);
			auto linked=[&] {
				return controller.Matches(holder) && victim.Matches(techno) &&
					holder && holder->CaptureManager==this && index<ControlNodes.Count() &&
					ControlNodes[index]==node && node->Unit==techno;
			};
			if (!linked() || !node->OriginalOwner) return false;
			GameExtensions::Battle::ControlNote released(YR_B_CONTROL_UNLINK,Owner,techno,node->OriginalOwner);
			const auto state=GameExtensions::Counters::Slots::Released(*Owner,*techno,index);
			if (state==GameExtensions::Counters::Slots::Release::Passed) return true;
#endif
			if (techno->MindControlRingAnim != NULL) {
				techno->MindControlRingAnim->Delete_Me();
				techno->MindControlRingAnim = NULL;
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!GameExtensions::Battle::QuietRelease(*techno))
#endif
			{
			int sound = techno->Techno_Type_Class()->MindClearedSound;
			if (sound != -1) {
				VocClass::PlayAt(techno->Techno_Type_Class()->MindClearedSound, techno->PositionCoord);
			} else if (Rule->MindClearedSound != -1) {
				VocClass::PlayAt(Rule->MindClearedSound, techno->PositionCoord);
			}
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			YR::Common::Engine::OwnerTransfer transfer(*techno, node->OriginalOwner, YR::Common::OwnerReason::Release);
			const bool transferred = state==GameExtensions::Counters::Slots::Release::Restore
				? GameExtensions::Counters::Slots::RestoreOwner(*techno,node->OriginalOwner)
				: techno->Captured(node->OriginalOwner, true);
			if (!linked()) return false;
#else
			techno->Captured(node->OriginalOwner, true);
#endif
			DecideUnitFate(techno);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!linked()) return false;
#endif
			techno->MindControlledBy = NULL;
			delete ControlNodes[index];
			ControlNodes.Delete_Index(index);
			YR_LINKS_CHANGED(Owner);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (transferred) { transfer.Commit(); released.Commit(); }
			// CanCapture forbids a second link to the same victim. No need
			// to rescan retained links after removing the last node.
			return true;
#endif
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A secondary or still-pending contribution has no native node.
	if (Owner && Owner->CounterData && techno->CounterData && Owner->CaptureManager==this &&
		techno->MindControlledBy!=Owner) GameExtensions::Counters::Slots::ReleasePending(*Owner,*techno);
#endif
	return true;
}

// FUNCTION: GAMEMD 0x00472140
void CaptureManagerClass::FreeAll(void)
{
	for (int index = ControlNodes.Count() - 1; index >= 0; index--) {
		FreeUnit(ControlNodes[index]->Unit);
	}
}

// FUNCTION: GAMEMD 0x00472160
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "foot.h"
#include "parasite.h"
#endif
void CaptureManagerClass::DrawLinks(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Owner || (Owner->Is_Foot() && static_cast<FootClass *>(Owner)->ParasiteImUsing &&
		static_cast<FootClass *>(Owner)->ParasiteImUsing->Victim)) return;
#endif
	bool ownerSelected = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto* origin=Owner->Transporter && GameExtensions::Units::KeepControl() ? Owner->Transporter : Owner;
	ownerSelected=origin->IsSelected;
#endif
	if (Owner->IsSelected) {
		ownerSelected = true;
	}
	for (int index = ControlNodes.Count() - 1; index >= 0; index--) {
		ControlNode * node = ControlNodes[index];
		TechnoClass * unit = node->Unit;
		bool draw = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!unit) continue;
		auto* end=unit->Transporter && GameExtensions::Units::KeepControl() ? unit->Transporter : unit;
		draw=end->IsSelected;
#endif
		if (node->LinkDrawTimer.Value() > 0) {
			draw = true;
		}
		if (unit->IsSelected) {
			draw = true;
		}
		if (Owner != NULL && unit != NULL && (ownerSelected || draw)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const bool aboard = end!=unit || origin!=Owner;
			if (aboard && (!origin->IsVisible || !end->IsVisible || !end->TClass || origin->IsInLimbo || end->IsInLimbo)) continue;
#if defined(YR_X64_DX11)
			const YR::Display::LinkQuery query;
			const auto* const controller = Owner;
			const auto* const sourceHouse = controller->House;
			const auto* const recipientHouse = unit->House;
			const auto* const recipientController = unit->MindControlledBy;
			const auto* const carriedBy = unit->Transporter;
			const auto* const sourceCarrier = controller->Transporter;
			const auto startPosition = origin->PositionCoord, endPosition = end->PositionCoord;
			const int count = ControlNodes.Count();
			// A changed list cannot advance by the old descending index.
			const auto linked = [&] {
				return query.Current() && controller->CaptureManager == this && controller->House == sourceHouse &&
					Owner == controller && ControlNodes.Count() == count && ControlNodes[index] == node &&
					node->Unit == unit && unit->House == recipientHouse && unit->MindControlledBy == recipientController &&
					unit->Transporter == carriedBy && controller->Transporter == sourceCarrier &&
					origin->PositionCoord == startPosition && end->PositionCoord == endPosition &&
					(!aboard || (origin->IsVisible && end->IsVisible && end->TClass && !origin->IsInLimbo && !end->IsInLimbo));
			};
			if (!sourceHouse) continue;
#endif
			if (aboard) {
				Coord start=origin->Fire_Coord(-1-index%5,Coord(0,0,0));
#if defined(YR_X64_DX11)
				if (!linked()) return;
#endif
				Coord target=end->Center_Coord();
#if defined(YR_X64_DX11)
				if (!linked()) return;
#endif
				target.Z+=end->TClass->LeptonMindControlOffset;
				if (origin==end) { start=target; start.X+=128; start.Z+=128; }
				origin->Draw_A_Link_To(start,target,Owner->House->RemapColorRGB);
				continue;
			}
#endif
			Coord target = unit->Position;
#if defined(YR_X64_DX11)
			const auto* const type = unit->Techno_Type_Class();
			if (!linked()) return;
			if (!type) continue;
			target.Z += type->LeptonMindControlOffset;
			const auto start = Owner->Fire_Coord(-1 - index % 5, Coord(0, 0, 0));
			if (!linked()) return;
			Owner->Draw_A_Link_To(start, target, sourceHouse->RemapColorRGB);
#else
			target.Z += unit->Techno_Type_Class()->LeptonMindControlOffset;
			Owner->Draw_A_Link_To(Owner->Fire_Coord(-1 - index % 5, Coord(0, 0, 0)), target, Owner->House->RemapColorRGB);
#endif
		}
	}
}

// FUNCTION: GAMEMD 0x004722A0
bool CaptureManagerClass::CannotControlAnyMore(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Owner && GameExtensions::Counters::Slots::Controller(*Owner)) return false;
	if (Owner && GameExtensions::Battle::Enabled(YR_B_CONTROL_BUDGET)) {
		const int mode=GameExtensions::Battle::ControlBudget(*Owner,nullptr,YR_B_BUDGET_FULL);
		if (mode>=0) return mode==0;
	}
#endif
	if (InfiniteMindControl) {
		return false;
	}
	if (ControlNodes.Count() >= MaxControlNodes) {
		return true;
	}
	return false;
}

// FUNCTION: GAMEMD 0x004722C0
bool CaptureManagerClass::IsControllingSomething(void) const
{
	return ControlNodes.Count() > 0;
}

// FUNCTION: GAMEMD 0x004722D0
int CaptureManagerClass::GetControlledCount(void) const
{
	return ControlNodes.Count();
}

// FUNCTION: GAMEMD 0x004722E0
bool CaptureManagerClass::FUN_004722E0(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return !InfiniteMindControl && MaxControlNodes == 1;
#else
	return MaxControlNodes == 1;
#endif
}

// FUNCTION: GAMEMD 0x004722F0
HouseClass * CaptureManagerClass::GetOriginalOwner(TechnoClass * techno) const
{
	for (int index = ControlNodes.Count() - 1; index >= 0; index--) {
		if (ControlNodes[index]->Unit == techno) {
			return ControlNodes[index]->OriginalOwner;
		}
	}
	return NULL;
}

#include "houstype.h"

// FUNCTION: GAMEMD 0x00472330
bool CaptureManagerClass::FUN_00472330(TechnoClass * techno)
{
	int count = Houses.Count();
	SideType side = SideClass::From_Name("Civilian");
	HouseClass * civilian = NULL;
	for (int i = 0; i < count; i++) {
		if (Houses[i]->Class->Side == side) {
			civilian = Houses[i];
			break;
		}
	}
	if (civilian == NULL) {
		return false;
	}
	for (int index = ControlNodes.Count() - 1; index >= 0; index--) {
		if (ControlNodes[index]->Unit == techno) {
			ControlNodes[index]->OriginalOwner = civilian;
		}
	}
	return true;
}

#include "temporal.h"
#include "foot.h"
#include "team.h"
#include "teamtype.h"
void __cdecl FUN_004068E0(char const * format, ...);
char const * DAT_0081B528[4] = {
	"Low on Money", "Low on Power", "Unit is Wounded", "Nothing Special",
};
char const * DAT_0081B538[6] = {
	"<Don't care>", "Add To Team", "Put in Grinder", "Put in Bio Reactor",
	"Go to Hunt", "Do Nothing",
};

// FUNCTION: GAMEMD 0x004723B0
void CaptureManagerClass::DecideUnitFate(TechnoClass * techno)
{
	if (techno == NULL) {
		return;
	}
	if (techno->AbstractFlags & 4) {
		if (((FootClass *)techno)->Team != NULL) {
			((FootClass *)techno)->Team->Remove((FootClass *)techno, -1, false);
		}
	}
	if (techno->TemporalImUsing != NULL && techno->TemporalImUsing->Target != NULL) {
		techno->TemporalImUsing->LetGo();
	}
	if (techno->Techno_Type_Class()->OpenTopped) {
		techno->SetTargetForPassengers(NULL);
	}

	bool changed = false;
	if (techno->House != Owner->House) {
		changed = true;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (techno->RTTI == RTTI_BUILDING) {
		techno->QueueMission(MISSION_GUARD, false);
		return;
	}
#endif
	if (techno->House->IsHuman) {
		return;
	}
	int decision = 0;
	int reason;
	TypeList<int> * list;
	if (Owner->House->Available_Money() < Rule->AICaptureLowMoneyMark) {
		reason = 0;
		list = &Rule->AICaptureLowMoney;
	} else if (Owner->House->Power_Fraction() < 1.0) {
		reason = 1;
		list = &Rule->AICaptureLowPower;
	} else if ((float)techno->Strength / techno->Techno_Type_Class()->MaxStrength < Rule->AICaptureWoundedMark) {
		reason = 2;
		list = &Rule->AICaptureWounded;
	} else {
		reason = 3;
		list = &Rule->AICaptureNormal;
	}

	int roll = Scen->RandomNumber(1, 100);
	int sum = 0;
	int i = 0;
	while (roll > sum) {
		if (decision == 6) {
			return;
		}
		if (i == list->Count()) {
			return;
		}
		decision++;
		sum += list->GetItem(i++);
	}
	FUN_004068E0("AICapture: I think (%s) so I roll a %d and decide (%s) with a %s.\n", DAT_0081B528[reason], roll, DAT_0081B538[decision], techno->Techno_Type_Class()->Full_Name());

	if (Owner != NULL && (Owner->AbstractFlags & 4) && ((FootClass *)Owner)->Team != NULL) {
		int forced = ((FootClass *)Owner)->Team->Class->MindControlDecision;
		if (forced != 0) {
			decision = forced;
			FUN_004068E0("AICapture: Capturer's Team overrides with (%s).\n", DAT_0081B538[forced]);
		}
	}

	bool result = false;
	if (decision == 1) {
		if (!changed && Owner != NULL && (Owner->AbstractFlags & 4) && ((FootClass *)Owner)->Team != NULL) {
			FootClass * foot = (techno->AbstractFlags & 4) ? (FootClass *)techno : NULL;
			result = ((FootClass *)Owner)->Team->Add(foot);
		}
	} else if (decision == 2) {
		result = techno->EnterGrinder();
	} else if (decision == 3) {
		result = techno->EnterBioReactor();
	} else if (decision == 5) {
		result = true;
	}
	if (result) {
		return;
	}
	FUN_004068E0("AICapture: Naw, let's put him in hunt.\n");
	techno->QueueMission(MISSION_HUNT, false);
}

// FUNCTION: GAMEMD 0x00472640
bool CaptureManagerClass::NeedsToDrawLinks(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Owner || (Owner->Is_Foot() && static_cast<FootClass *>(Owner)->ParasiteImUsing &&
		static_cast<FootClass *>(Owner)->ParasiteImUsing->Victim)) return false;
#endif
	if (Owner->IsSelected) {
		return true;
	}
	if (Owner->Transporter != NULL && Owner->Transporter->IsSelected) {
		return true;
	}
	for (int index = ControlNodes.Count() - 1; index >= 0; index--) {
		ControlNode * node = ControlNodes[index];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (node->Unit->Transporter && node->Unit->Transporter->IsSelected && GameExtensions::Units::KeepControl()) return true;
#endif
		if (node->Unit->IsSelected) {
			return true;
		}
		if (node->LinkDrawTimer.Value() > 0) {
			return true;
		}
	}
	return false;
}

// FUNCTION: GAMEMD 0x004726C0
bool CaptureManagerClass::IsOverloading(bool * flag)
{
	if (InfiniteMindControl && ControlNodes.Count() > MaxControlNodes) {
		*flag = OverloadPipState > 0;
		return true;
	}
	return false;
}

// FUNCTION: GAMEMD 0x004726F0
void CaptureManagerClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
	if (Owner != NULL) {
		crc(Owner->Fetch_ID());
	}
}

// FUNCTION: GAMEMD 0x00472720
HRESULT STDMETHODCALLTYPE CaptureManagerClass::Load(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	NativeSave::ClearOwnedNodes(ControlNodes);
	HRESULT result = BASECLASS::Load(stream);
	if (FAILED(result)) return result;
	new (this) CaptureManagerClass(NoInitClass());
	if (TransferDelay<0) return Swizzler.Fail(STG_E_INVALIDHEADER);
	result = Swizzler.Swizzle(reinterpret_cast<void **>(&Owner));
	if (FAILED(result)) return result;

	int count;
	result = Read_Object_Count(stream, count);
	if (FAILED(result)) return result;

	try {
		std::vector<std::unique_ptr<ControlNode>> nodes;
		for (int index = 0; index < count; ++index) {
			HouseClass * original;
			TechnoClass * unit;
			result = Read_Exact(stream, &original, sizeof(original));
			if (FAILED(result)) return result;
			result = Read_Exact(stream, &unit, sizeof(unit));
			if (FAILED(result)) return result;
			nodes.push_back(std::make_unique<ControlNode>(
				ControlNode{unit, original, CDTimerClass<FrameTimerClass>(0)}));
		}
		if (!ControlNodes.Resize(count)) return E_OUTOFMEMORY;

		// Register only complete records. The nodes keep stable addresses when transferred.
		for (const auto &node : nodes) {
			result = Swizzler.Swizzle(reinterpret_cast<void **>(&node->OriginalOwner));
			if (FAILED(result)) return result;
			result = Swizzler.Swizzle(reinterpret_cast<void **>(&node->Unit));
			if (FAILED(result)) return result;
		}
		for (int index = 0; index < count; ++index) ControlNodes[index] = nodes[index].release();
		ControlNodes.Set_Active(count);
		return S_OK;
	} catch (const std::bad_alloc &) {
		return E_OUTOFMEMORY;
	}
#else
	int count;
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) CaptureManagerClass(NoInitClass());
		Swizzle_Pointer(&Owner);
		count = 0;
		result = stream->Read(&count, sizeof(count), NULL);
		if (FAILED(result)) {
			return result;
		}
		int index;
		for (index = 0; index < count; index++) {
			ControlNode * node = new ControlNode;
			HouseClass * original = NULL;
			TechnoClass * unit = NULL;
			HRESULT hr = stream->Read(&original, sizeof(original), NULL);
			if (FAILED(hr)) {
				return hr;
			}
			result = stream->Read(&unit, sizeof(unit), NULL);
			if (FAILED(result)) {
				return result;
			}
			node->OriginalOwner = original;
			node->Unit = unit;
			node->LinkDrawTimer = CDTimerClass<FrameTimerClass>(0);
			ControlNodes.Add(node);
		}
		for (index = 0; index < count; index++) {
			Swizzle_Pointer(&ControlNodes[index]->OriginalOwner);
			Swizzle_Pointer(&ControlNodes[index]->Unit);
		}
	}
	return result;
#endif
}

// FUNCTION: GAMEMD 0x004728E0
HRESULT STDMETHODCALLTYPE CaptureManagerClass::Save(IStream * stream, BOOL cleardirty)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	HRESULT result = BASECLASS::Save(stream, FALSE);
	if (FAILED(result)) return result;

	int count = ControlNodes.Count();
	if (count < 0 || count > 1048576) return STG_E_INVALIDHEADER;
	result = Write_Exact(stream, &count, sizeof(count));
	if (FAILED(result)) return result;
	for (int index = 0; index < count; ++index) {
		ControlNode * node = ControlNodes[index];
		result = Write_Exact(stream, &node->OriginalOwner, sizeof(node->OriginalOwner));
		if (FAILED(result)) return result;
		result = Write_Exact(stream, &node->Unit, sizeof(node->Unit));
		if (FAILED(result)) return result;
	}
	if (cleardirty) Dirty = false;
	return S_OK;
#else
	HRESULT result = BASECLASS::Save(stream, cleardirty);
	if (SUCCEEDED(result)) {
		int count = ControlNodes.Count();
		HRESULT written = stream->Write(&count, sizeof(count), NULL);
		if (FAILED(written)) {
			return written;
		}
		for (int index = 0; index < count; index++) {
			ControlNode * node = ControlNodes[index];
			stream->Write(&node->OriginalOwner, sizeof(node->OriginalOwner), NULL);
			written = stream->Write(&node->Unit, sizeof(node->Unit), NULL);
			if (FAILED(written)) {
				return written;
			}
		}
	}
	return result;
#endif
}

// FUNCTION: GAMEMD 0x00472960
HRESULT STDMETHODCALLTYPE CaptureManagerClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_CaptureManagerClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x004729A0
int CaptureManagerClass::Fetch_Object_Size(void) const
{
	return(sizeof(CaptureManagerClass));
}

// FUNCTION: GAMEMD 0x004729B0
RTTIType CaptureManagerClass::Fetch_RTTI(void) const
{
	return(RTTI_CAPTUREMANAGER);
}

// SYNTHETIC: GAMEMD 0x004729C0
// ??_GCaptureManagerClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x00472A80
// ?Clear@?$DynamicVectorClass@PAUControlNode@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x00472AB0
// ?ID@?$DynamicVectorClass@PAUControlNode@@@@UAEHPBQAUControlNode@@@Z

// TEMPLATE: GAMEMD 0x00472AD0
// ?GetItem@?$VectorClass@PAUControlNode@@@@UBEPAUControlNode@@H@Z

// TEMPLATE: GAMEMD 0x00472AE0
// ?Clear@?$DynamicVectorClass@PAVCaptureManagerClass@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x00472B10
// ?ID@?$DynamicVectorClass@PAVCaptureManagerClass@@@@UAEHPBQAVCaptureManagerClass@@@Z

// TEMPLATE: GAMEMD 0x00472B30
// ?GetItem@?$VectorClass@PAVCaptureManagerClass@@@@UBEPAVCaptureManagerClass@@H@Z

// TEMPLATE: GAMEMD 0x00472B40
// ??8?$VectorClass@PAUControlNode@@@@UBE_NABV0@@Z

// TEMPLATE: GAMEMD 0x00472B80
// ?Resize@?$VectorClass@PAUControlNode@@@@UAE_NHPBQAUControlNode@@@Z

// TEMPLATE: GAMEMD 0x00472C30
// ?Clear@?$VectorClass@PAUControlNode@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x00472C60
// ?ID@?$VectorClass@PAUControlNode@@@@UAEHABQAUControlNode@@@Z

// TEMPLATE: GAMEMD 0x00472CA0
// ?ID@?$VectorClass@PAUControlNode@@@@UAEHPBQAUControlNode@@@Z

// TEMPLATE: GAMEMD 0x00472CC0
// ?Resize@?$DynamicVectorClass@PAUControlNode@@@@UAE_NHPBQAUControlNode@@@Z

// TEMPLATE: GAMEMD 0x00472D70
// ?ID@?$DynamicVectorClass@PAUControlNode@@@@UAEHABQAUControlNode@@@Z

// TEMPLATE: GAMEMD 0x00472DA0
// ??8?$VectorClass@PAVCaptureManagerClass@@@@UBE_NABV0@@Z

// TEMPLATE: GAMEMD 0x00472DE0
// ?Resize@?$VectorClass@PAVCaptureManagerClass@@@@UAE_NHPBQAVCaptureManagerClass@@@Z

// TEMPLATE: GAMEMD 0x00472E90
// ?Clear@?$VectorClass@PAVCaptureManagerClass@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x00472EC0
// ?ID@?$VectorClass@PAVCaptureManagerClass@@@@UAEHABQAVCaptureManagerClass@@@Z

// TEMPLATE: GAMEMD 0x00472F00
// ?ID@?$VectorClass@PAVCaptureManagerClass@@@@UAEHPBQAVCaptureManagerClass@@@Z

// TEMPLATE: GAMEMD 0x00472F20
// ?Resize@?$DynamicVectorClass@PAVCaptureManagerClass@@@@UAE_NHPBQAVCaptureManagerClass@@@Z

// TEMPLATE: GAMEMD 0x00472FD0
// ?ID@?$DynamicVectorClass@PAVCaptureManagerClass@@@@UAEHABQAVCaptureManagerClass@@@Z

// TEMPLATE: GAMEMD 0x00473000
// ??_G?$VectorClass@PAUControlNode@@@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x00473050
// ??_G?$DynamicVectorClass@PAUControlNode@@@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x004730A0
// ??_G?$VectorClass@PAVCaptureManagerClass@@@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x004730F0
// ??_G?$DynamicVectorClass@PAVCaptureManagerClass@@@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x00473140
// ??0?$VectorClass@PAUControlNode@@@@QAE@HPBQAUControlNode@@@Z
