// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#ifdef YR_UNIT_GLB
#include "game/glb/rigid.h"
#endif
#if defined(YR_X64_DX11)
#include "game/draw_projection.h"
#include "game/ecs/building_view.h"
#include "game/render_radial.h"
#include "game/ecs/callback_registration.h"
#include "game/ecs/foreground_view.h"
#include "game/battle_view.h"
#include "game/view_cull.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/achievement_combat.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/factory_defense.h"
#include "game/common_production.h"
#include "game/passenger_limbo.h"
#include "game/ares_ui.h"
#include "game/extensions/cameo_fallback.h"
#include "game/building_status.h"
#include "game/extensions/yrpp_b_native.h"
#include "game/extensions/shields.h"
#include "game/extensions/yrpp_b3_special.inc"
#include "game/extensions/yrpp_b2_followup_access.h"
#include "game/extensions/b2_p5_access.h"
#include "game/extensions/client_presentation.h"
#include "game/extensions/yrpp_b2_advice.inc"
#include "game/extensions/yrpp_b2_cameo.inc"
#include "game/extensions/yrpp_b2_economy.inc"
#include "game/extensions/yrpp_b_commands.h"
#include "game/extensions/yard_ui.h"
#include "game/extensions/map_actions.h"
#include "game/extensions/map_rules.h"
#include "game/extensions/reactor_power.h"
#include "game/extensions/unit_policy.h"
#include "game/extensions/counter_runtime.h"
#include "game/extensions/slot_runtime.h"
#include "game/extensions/environment_runtime.h"
#include "game/extensions/water_art.h"
#include "game/extensions/unit_runtime.h"
#include "game/extensions/flight_path.h"
#include "game/extensions/power_enhancer.h"
#include "game/extensions/rule_views.h"
#include "game/extensions/building_presentation.h"
#include "game/production_animation.h"
#include "game/extensions/construction_cover.h"
#include "game/extensions/production_art.h"
#include "game/extensions/phase3_rules.h"
#include "game/extensions/site_values.h"
#include <cmath>
#include "game/extensions/observation_runtime.h"
#include "game/extensions/rules_session.h"
#include "game/extensions/site.h"
#include "game/extensions/core_delivery.h"
#include "game/extensions/production_lines.h"
#include "game/extensions/placing.h"
#include "game/extensions/line_job.h"
#include "game/extensions/unit_spawn.h"
#include "game/extensions/service_lookup.h"
#include <algorithm>
#include <unordered_set>
#include <vector>
#include "game/extensions/refund.h"
#include "game/extensions/production_cash.h"
#include "game/extensions/techno_policy.h"
#include "game/extensions/airport.h"
#include "game/extensions/airport_exit.h"
#include "jumpjet.h"
#include "game/engine_production.h"
#include "game/production_index.h"
#include "game/ecs/house_grid.h"
#include "game/production_admission.h"
#endif
#include "ftimer.h"
#include "geometry.h"
#include "building.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/building_index.h"
#include "game/common_scenario.h"
#include "game/ares_radar_jam.h"
#include "game/ares_firestorm.h"
#include "game/ares_emp.h"
#include "game/ares_sensors.h"
#include "game/ares_sw.h"
#include "game/spawn.h"
#include <bit>
#endif
#include "_convert.h"
#include "_keyboar.h"
#include "_map.h"
#include "_rect.h"
#include "_rules.h"
#include "_surface.h"
#include "_tactica.h"
#include "aircraft.h"
#include "airstrike.h"
#include "anim.h"
#include "animtype.h"
#include "blight.h"
#include "bomb.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "bomblist.h"
#endif
#include "bound.h"
#include "bsurface.h"
#include "builtype.h"
#include "bullet.h"
#include "bullettype.h"
#include "capmgr.h"
#include "ccrand.h"
#include "cell.h"
#include "targetcell.h"
#include "combat.h"
#include "conquer.h"
#include "dbgprint.h"
#include "draw.h"
#include "drive.h"
#include "dsurface.h"
#include "event.h"
#include "fastmath.h"
#include "factory.h"
#include "fog.h"
#if defined(YR_X64_DX11)
#include "game/frozen_turret.h"
#include "game/seasonal_art.h"
#endif
#include "globals.h"
#include "goptions.h"
#include "house.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "_logic.h"
#include "logic.h"
#include "game/engine_lifetime.h"
#include "game/engine_scenario.h"
#include "persistence/techno_load.h"
#include "game/engine_conversion.h"
#include "game/engine_relations.h"
#include "game/common_coverage.h"
#include "game/common_orders.h"
#endif
#include "houstype.h"
#include "iloco.h"
#include "ilocos.h"
#include "incdec.h"
#include "infantry.h"
#include "infatype.h"
#include "inline.h"
#include "ion.h"
#include "ipiggy.h"
#include "isotile.h"
#include "isotype.h"
#include "laser.h"
#include "light.h"
#include "lightcon.h"
#include "mono.h"
#include "overlay.h"
#include "overtype.h"
#include "partsys.h"
#include "planning.h"
#include "psystype.h"
#include "queue.h"
#include "revent.h"
#include "rules.h"
#include "scheme.h"
#include "session.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/observer_visibility.h"
#if defined(YR_ZEP_BENCHMARK)
namespace ZepBenchmark {
void BuildingEvent(const BuildingClass& site, bool entered);
void BuildingImage(const BuildingClass& site, const void* image);
}
#endif
#endif
#include "shapeset.h"
#include "smudtype.h"
#include "stimer.h"
#include "sun.h"
#include "super.h"
#include "slavemgr.h"
#include "suprtype.h"
#include "swizzle.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "persiststream.h"
#endif
#include "tactical.h"
#include "tag.h"
#include "tagtype.h"
#include "techtype.h"
#include "tiberium.h"
#include "tracker.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_a_spawn.h"
#include "game/extensions/yrpp_a.h"
#include "game/extensions/yrpp_a_loss.h"
#endif
#include "unit.h"
#include "unittype.h"
#include "vox.h"
#include "warhead.h"
#include "weapon.h"
#include "color.hh"
#include "cast.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/engine_combat.h"
#include "game/ecs/ammunition.h"
#include "game/ecs/building_draw.h"
#include "game/ecs/building_parts.h"
#include "game/ecs/income_turn.h"
#endif
#if defined(YR_X64_DX11)
#include "game/render_actor.h"
#endif

// SYNTHETIC: GAMEMD 0x0043AF40 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x0043AF70 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x0043AF90 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x0043AFB0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x0043AFD0 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x0043AFF0 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x0043B010 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x0043B050 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x0043B080 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x0043B0B0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x0043B0E0 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x0043B0F0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x0043B110 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x0043B130 SYMBOL
// _$E41

class Reestablish
{
public:
	Reestablish(TechnoClass * contact, bool tethered) : Contact(contact), WasTethered(tethered) {}
	TechnoClass * Contact;
	bool WasTethered;
};
#include "side.h"
AudioEvent * __fastcall FUN_00750D40(Coord const & coord, AudioController * controller);
#include "temporal.h"
#include "airctype.h"

inline int BuildingClass::Fetch_Object_Size(void) const
{
	return(sizeof(BuildingClass));
}

inline HRESULT STDMETHODCALLTYPE BuildingClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_BuildingClass;
	return(S_OK);
}

inline RTTIType BuildingClass::Fetch_RTTI(void) const
{
	return(RTTI_BUILDING);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "stringtable.h"
#undef LoadString
#endif
inline wchar_t const * BuildingClass::Full_Name(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->EnemyUIName[0] && House && PlayerPtr && PlayerPtr->Class && !Session.MultiplayerObserver
		&& PlayerPtr != House && !House->Is_Ally(PlayerPtr)) {
		if (!(SpiedBy & PlayerPtr->Spy_Mask())) {
			if (auto label = StringTable::LoadString(Class->EnemyUIName, nullptr, __FILE__, __LINE__)) return label;
		}
	}
#endif
	return(Class->UIName);
}

inline ObjectTypeClass const * BuildingClass::Class_Of(void) const
{
	return(Class);
}

inline Coord BuildingClass::Render_Coord(void) const
{
	return(PositionCoord - Coord(CELL_LEPTON/2, CELL_LEPTON/2, 0));
}

static inline bool Is_Cell(AbstractClass const * target)
{
	if (target == NULL) return(false);
	RTTIType rtti = target->RTTI;
	return(rtti == RTTI_CELL);
}

// FUNCTION: GAMEMD 0x0043B150
bool __fastcall Building_Player_Detector_Covers_Target(TechnoClass * techno)
{
	HouseClass * owner = techno->House;
#if defined(YR_X64_DX11)
	if (!PlayerPtr || PlayerPtr->Is_Ally(owner)) return false;
	if (GameExtensions::Battle::Enabled(YR_B_ORDER_POLICY)) {
		// A policy may synchronously retire this view. Check the borrowed
		// actor and viewer before opening the detector roster or its targets.
		const auto* const viewer = PlayerPtr;
		const auto world = YR::ECS::WorldLifetime();
		const YR::ECS::CallbackRegistration actor(*techno, TargetTracker);
		if (!GameExtensions::Battle::OrderRule(YR_B_POLICY_PSYCHIC,*techno,1) ||
			world != YR::ECS::WorldLifetime() || viewer != PlayerPtr ||
			!actor.Current(TargetTracker) || techno->House != owner) return false;
	}
#else
	if (PlayerPtr->Is_Ally(owner)) return false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!GameExtensions::Battle::OrderRule(YR_B_POLICY_PSYCHIC,*techno,1)) return false;
#endif
#endif
	int count = PlayerPtr->PsychicDetectionBuildings.Count();
	for (int i = 0; i < count; i++) {
		BuildingClass * building = PlayerPtr->PsychicDetectionBuildings[i];
		if (building->IsPowerOnline()) {
			AbstractClass * target = techno->TarCom;
			if (As_Techno(target) != NULL) {
				bool in_range = building->Is_In_Psychic_Range(As_Techno(target));
				if (in_range) return in_range;
			} else if (Is_Cell(target)) {
				bool in_range = building->Is_Cell_In_Psychic_Range((CellClass *)target);
				if (in_range) return in_range;
			}
			if (techno->Is_Foot()) {
				FootClass * foot = (FootClass *)techno;
				AbstractClass * destination;
				if (foot->RouteQueue.Count() == 0) {
					destination = foot->NavCom;
				} else {
					destination = foot->RouteQueue[foot->RouteQueue.Count() - 1];
				}
				if (destination != NULL) {
					if (Is_Cell(destination)) {
						bool in_range = building->Is_Cell_In_Psychic_Range((CellClass *)destination);
						if (in_range) return in_range;
					} else if (destination->AbstractFlags & 1) {
						bool in_range = building->Is_In_Psychic_Range(destination);
						if (in_range) return in_range;
					}
				}
			}
		}
	}
	return false;
}


// FUNCTION: GAMEMD 0x0043B4C0
bool __fastcall Psychic_Detector_Covers_Cell(HouseClass * house, CellClass * cell)
{
	if (PlayerPtr->Is_Ally(house)) return false;
	int count = PlayerPtr->PsychicDetectionBuildings.Count();
	for (int i = 0; i < count; i++) {
		BuildingClass * bld = PlayerPtr->PsychicDetectionBuildings[i];
		if (bld->IsPowerOnline()) {
			Coord a = bld->Center_Coord();
			Coord b = cell->Cell_Coord();
			Coord delta = Coord(a.X - b.X, a.Y - b.Y, a.Z - b.Z);
			if (delta.Length() <= bld->Class->PsychicDetectionRadius << 8) return true;
		}
	}
	return false;
}


// FUNCTION: GAMEMD 0x0043B5E0
AnimClass * HouseClass::PsiWarn(HouseClass * house, CellClass * target, BulletClass * bullet, char const * name)
{
	AnimType type = AnimTypeClass::From_Name(name);
	AnimTypeClass * animtype = AnimTypes[type];
	Coord coord = target->Center_Coord();
	AnimClass * anim = new AnimClass(animtype, coord, 0, 1, (ShapeFlags_Type)0x600, 0, false);
	anim->FUN_00424C90(bullet);
	anim->FUN_00424CA0(house);
	anim->Invisible = true;
	return anim;
}


static bool Yard_Repack_Enabled()
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Session.Options.MCVRedeploy && (Session.Type!=GAME_NORMAL || GameExtensions::MapRules::Active());
#else
	return Session.Type && Session.Options.MCVRedeploy;
#endif
}

static bool Gate_Axis(const BuildingTypeClass* type,bool east)
{
	if (east ? (type==Rule->GDIGateOne || type==Rule->NodGateOne) :
		(type==Rule->GDIGateTwo || type==Rule->NodGateTwo)) return true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return (GameExtensions::RuleViews::GateAxes(type)&(east ? 1 : 2))!=0;
#else
	return false;
#endif
}

// FUNCTION: GAMEMD 0x0043B680
BuildingClass::BuildingClass(NoInitClass const & x) :
	BASECLASS(x),
	CountDown(x),
	PlacementDelay(x),
	GateTimer(x),
	BuildingStage(),
	CashProductionTimer(x)
{
}


// FUNCTION: GAMEMD 0x0043B740
BuildingClass::BuildingClass(BuildingTypeClass const * type, HouseClass * house) :
	BASECLASS(house),
	Class((BuildingTypeClass *)type),
	Factory(0),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR_RAW_LINK(SecondaryRally)(nullptr),
	IndependentFactory(nullptr),
	IndependentInfantry(nullptr),
	IndependentAircraft(nullptr),
	IndependentExitFrame(-1),
	AutoSellCountdown(0), AutoSellSpyCount(0), AutoPackOwner(-1),
	PluginOrder(GameExtensions::UpgradeWork::fresh), PlacementForm(-1),
	SiegeHit(-1), SiegeReview(-1),
	ContestDelay(0), PaveRetry(0), ConstructionFacing(-1), PresentationState(0), Contested(false),
	TransferCredit(0), TransferReceiver(-1), TransferReceiverID(0), DrainWeaponName{},
#endif
	CountDown(0),
	BState(BSTATE_NONE),
	QueueBState(BSTATE_NONE),
	WhoLastHurtMe(HOUSE_FIRST),
	YR_RAW_LINK(WhomToRepay)(NULL),
	LastStrength(0),
	YR_RAW_LINK(AnimToTrack)(NULL),
	YR_RAW_LINK(PsiWarnAnim)(NULL),
	PlacementDelay(0),
	RequiresDamageFires(false),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Record construction independently of visibility and local graphics settings.
	ArtCompletion(YR::Common::Scenario().phase == YR::Common::Phase::Running
		? YR::Display::CompletionStamp::Pending() : YR::Display::CompletionStamp{}),
#endif
	LastSuperWeaponIndex(-1),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	PulseIndex(-1), PulseTarget(CELL_NONE), MissileTarget(CELL_NONE), BatteryOnline(false), BatteryOverpower(false),
#endif
	TurretIndex(-1),
	YR_RAW_LINK(BuildingLight)(NULL),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	BeforeRaid(-1), DeliveryNoBase(false),
#endif
	GateTimer(0),
	LightSource(NULL),
	LaserFenceFrame(0),
	FirestormWallFrame(0),
	LastRenderRect(RECT_NONE),
	LastRenderCoord(COORD_NONE),
	LastRenderOffset(Point2D(0, 0)),
	IsOn(true),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	RestorePowerAfterTemporal(false),
#endif
	IsOverpowered(false),
	RegisteredAsPoweredUnitSource(false),
	SupportingPrisms(0),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR_RAW_LINK(PrismSupportTarget)(NULL),
	Prism{},
#endif
	HasExtraPowerBonus(false),
	HasExtraPowerDrain(false),
	FiringOccupantIndex(0),
	WasOnline(false),
	IsNominal(false),
	IsToRebuild(false),
	IsToRepair(false),
	HasEngineer(false),
	CashProductionTimer(0),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Stock{},
	Cash{},
#endif
	IsAllowedToSell(true),
	IsReadyToCommence(false),
	IsWrenchVisible(false),
	IsGoingToBlow(false),
	IsSurvivorless(false),
	IsCharging(false),
	IsCharged(false),
	IsCaptured(false),
	ActuallyPlacedOnMap(false),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    AITemporaryWave(0),AITemporaryOwner(-1),AITemporaryThreat(0),AITemporarySale(0),
#endif
	HasOpened(false),
	IsDamagedAnims(false),
	IsFogged(false),
	IsRepairing(false),
	HasBuildupData(false),
	IsPoweredOn(true),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	SensorActive(false), DisguiseDetectorActive(false),
#endif
	CloakGeneratorState(0),
	CurrentCloakRadius(0),
	TranslucencyLevel(0),
	StorageFilledSlots(0),
	SecretProduction(NULL),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	RadarViewers(0), BoonPicked(false),
#endif
	ColorAdd(0),
	ColorAddG(0),
	ColorAddB(0),
	unknown_int_6FC(0),
	Brightness(NORMAL_LIGHT),
	UpgradeLevel(0),
	GateFrame(-1),
	PrismStage(0),
	DelayBeforeFiring(0),
	TankBunkerState(0)
{
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	Create_ID();
#endif

	for (int i = 0; i < BUILDING_UPGRADE_MAX; i++) {
		Upgrades[i] = NULL;
	}
	CoordStruct zero = {0, 0, 0};
	PrismTargetCoords = zero;

	if (Class != NULL) {
		BarrelPitch.Set_Desired(Class->StartPitch);
	}

	memset(YR_RAW_LINK(Anims), 0, sizeof(YR_RAW_LINK(Anims)));
	for (int k = 0; k < 8; k++) YR_RAW_LINK(DamageFireAnims)[k] = NULL;
	for (int j = 0; j < BANIM_COUNT; j++) AnimStates[j] = false;
	Audio7.Init();
	Audio8.Init();
	BarrelPitch.Set_Desired(Dir256(DIR_E));
	BuildingStage.Set_Stage(0);

#if defined(YR_X64_DX11)
	const int ordinal = Buildings.Count();
	if (Buildings.Add(this)) YR::ECS::BuildingSlotsChanged(ordinal, ordinal, ordinal + 1);
#else
	Buildings.Add(this);
#endif

	Init();

	FactoryPtrTracker.Add(this);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	AnimPtrTracker.Add(this);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Common::Engine::RegisterNew(*this, [this] {
		SetLinkCount(Class && Class->NumberOfDocks > 1 ? Class->NumberOfDocks : 1);
	});
#else
	TargetTracker.Add_Index(Fetch_ID(), this);

	if (Class != NULL) {
		SetLinkCount(Class->NumberOfDocks < 1 ? 1 : Class->NumberOfDocks);
	} else {
		SetLinkCount(1);
	}
#endif
}

extern DynamicVectorClass<BuildingClass *> DAT_008B41E0;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Normal Limbo removes these registrations. A disappearing type or an
// in-place load can take away the footprint before Limbo gets a chance.
static void Retire_Building_Placement(BuildingClass & site)
{
	// Losing the type or replacing the object bypasses TechnoClass::Limbo.
	if (site.Class && site.Class->BombSight && !site.IsInLimbo) BombListInstance.RemoveDetector(&site);
	if (site.IsDown && !site.IsInLimbo && site.Class) {
		// During whole-map disposal inactive units can already be gone and
		// their old cell chains must not be walked to recompute passability.
		if (!YR::Common::Engine::MapDisposal::Active()) {
			const Cell origin = site.PositionCell;
			Map.RemoveContentAt(&origin, &site);
		}
		site.IsDown = false;
	}
	if (site.Layer != LAYER_NONE) Map.Remove(&site);
	if (site.IsSubmittedToLayer) Logic.Remove(&site);
}

// Destruction and in-place replacement both retire the old identity. The
// building may already be in limbo, with no tactical view to detach it.
static void Retire_Building_Links(BuildingClass & site)
{
	GameExtensions::Placing::Cancel(site);
	GameExtensions::Lines::Remove(site);
	site.Unselect();
	if (Map.Object_To_Follow() == &site) Map.Set_To_Follow(nullptr);
	if (Map.PendingObjectPtr == &site) Map.PendingObjectPtr = nullptr;
	if (Map.CurrentBuildingCopy == &site) {
		Map.FUN_004A8D50(nullptr);
		Map.CurrentBuildingCopy = nullptr;
		Map.CurrentBuildingTypeCopy = nullptr;
		Map.CurrentBuildingOwnerArrayIndexCopy = HOUSE_NONE;
	}
	AresPrism::Cancel(site);
	if (site.House) BuildingIndex::SuperMembership(*site.House,site,false);
	BuildingIndex::Remove(&site);
	// Storage removal needs the old type's capacity and refinery flags.
	if (site.Stock.Registered && site.Class && site.House) AresIncome::Remove(*site.House, site, false);
}
#endif

#if defined(YR_X64_DX11)
static void Remove_Building_Slot(BuildingClass* site)
{
	// Same ID lookup as DynamicVector::Delete. Reuse its result instead
	// of performing a second search for the first displaced ordinal.
	const int ordinal = Buildings.ID(site);
	if (ordinal >= 0 && Buildings.Delete_Index(ordinal))
		YR::ECS::BuildingSlotsChanged(ordinal, Buildings.Count() + 1, Buildings.Count());
	else
		YR::ECS::InvalidateBuildingView();
}
#endif

// FUNCTION: GAMEMD 0x0043BCF0
BuildingClass::~BuildingClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Yard::Lost(*this);
	GameExtensions::UpgradeWork::Forget(*this);
	GameExtensions::Units::ForgetHub(*this);
	const YR::Common::Engine::Removal removal(*this);
	// An in-place load can fail while other objects still refer to the
	// destination. Notify those receivers without operating on the map or
	// following the incomplete image's own links.
	if (!Class && ObjectLinks::Unresolved(this)) {
		ObjectLinks::Dispatch(this, true);
#if defined(YR_X64_DX11)
		Remove_Building_Slot(this);
#else
		Buildings.Delete(this);
#endif
		DAT_008B41E0.Delete(this);
		FactoryPtrTracker.Delete(this);
		if (TargetTracker[Fetch_ID()] == this) TargetTracker.Remove_Index(Fetch_ID());
		IsActive = false;
		return;
	}
	if (GameActive && PulseIndex>=0) GameExtensions::Battle::EndPulse(*this);
	GameExtensions::Core::Removed(*this);
	// Active removal must observe the product link before Detach clears it.
	if (GameActive && GameExtensions::Site::Order(*this)) Limbo();
	if (GameActive && TransferCredit) Set_Drain_Credit(nullptr, 0);
	Retire_Building_Links(*this);
#endif
	Audio8.EndLooping();
	Audio7.EndLooping();
	Audio8.FUN_00405C00();
	Audio7.FUN_00405C00();

	if (LightSource != NULL) {
		LightSource->Disable();
		delete LightSource;
		LightSource = NULL;
	}

	Detach_This_From_All(this, true);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A live building can outlast its type. Retire all its links and owned
	// resources, skipping only operations which require the vanished type.
	if (Class) Limbo();
	Retire_Building_Placement(*this);
#else
	Limbo();
#endif
#if defined(YR_X64_DX11)
	Remove_Building_Slot(this);
#else
	Buildings.Delete(this);
#endif
	DAT_008B41E0.Delete(this);
	End_Anim(BANIM_ALL);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class) Class->Free_Buildup_Data();
#else
	Class->Free_Buildup_Data();
#endif
	Remove_Damage_Fires();

	if (GameActive && Class != NULL && Class->IsCloakGenerator) {
		Disable_Cloak_Generator();
		CurrentCloakRadius = 1;
		Cloaking_AI(true);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class && House && (Class->ExtraSupers.Count() || FirstActiveSWIdx() != -1 || SecondActiveSWIdx() != -1)) {
#else
	if (FirstActiveSWIdx() != -1 || SecondActiveSWIdx() != -1) {
#endif
		House->Update_Present_Super_Weapons();
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameActive && Class && House) {
#else
	if (GameActive) {
#endif
		if (Strength != LastStrength) {
			House->RecalcPower = true;
		}
		if (GameActive && Class) {
			if (House) {
				House->Tracking_Remove(this);
			}
			Limbo();
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	delete IndependentFactory;
	IndependentFactory = nullptr;
	delete IndependentInfantry;
	IndependentInfantry = nullptr;
	delete IndependentAircraft;
	IndependentAircraft = nullptr;
#endif
	delete Factory;
	Factory = NULL;

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	AnimPtrTracker.Delete(this);
#endif
	FactoryPtrTracker.Delete(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	removal.Unregister(Fetch_ID());
#else
	TargetTracker.Remove_Index(Fetch_ID());
#endif

	Class = NULL;
	IsActive = false;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto & overpowerers = Overpowerers;
#else
	DynamicVectorClass<InfantryClass *> & overpowerers = Overpowerers;
#endif
	int max = overpowerers.Length();
	overpowerers.Clear();
	overpowerers.Resize(max, 0);
	max = Occupants.Length();
	Occupants.Clear();
	Occupants.Resize(max, 0);
}

// FUNCTION: GAMEMD 0x0043C0D0
void BuildingClass::Create_Damage_Fires(void)
{
	int count = Rule->DamageFireTypes.Count();
	if (count) {
		int idx = Random_Pick(0, count - 1);
		for (int i = 0; i < 8; i++) {
			if (Class->DamageFireOffset[i] == Point2D(COORD_NONE.X, COORD_NONE.Y)) return;
			if (DamageFireAnims[i]) return;
			Coord c = Coord(TacticalMap->Pixel_To_Lepton(Class->DamageFireOffset[i]), 0);
			c += Render_Coord();
			AnimClass * anim = new AnimClass(Rule->DamageFireTypes[idx], c, 0, 1, (ShapeFlags_Type)0x600, 0, false);
			if (anim) {
				DamageFireAnims[i] = anim;
				anim->ZAdjust = (((Class->DamageFireOffset[i].Y - (Class->Height() + Class->Width()) * 15) * 3) >> 1) - 10;
				if (anim->ZAdjust > 0) anim->ZAdjust = 0;
				if (anim->Type->End > 0) anim->Animation.Set_Stage(Random_Pick(0, anim->Type->End - 1));
				if (++idx >= count) idx = 0;
			}
		}
	}
}

// FUNCTION: GAMEMD 0x0043C2A0
void BuildingClass::Remove_Damage_Fires(void)
{
	for (int i = 0; i < 8; i++) {
		if (DamageFireAnims[i]) {
			DamageFireAnims[i]->Delete_Me();
			DamageFireAnims[i] = 0;
		}
	}
}


#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool Compatible_Dock(const BuildingTypeClass &dock, const TechnoTypeClass &entrant)
{
	return dock.Naval == entrant.Naval || entrant.MZone == MZONE_AMPHIBIOUS ||
		entrant.MZone == MZONE_AMPHIBIOUS_DESTROYER || entrant.MZone == MZONE_AMPHIBIOUS_CRUSHER;
}

bool BuildingStatus::Can_Grind(const BuildingClass &site, const RadioClass &entrant)
{
	const auto &type = *site.Class;
	const auto kind = entrant.Fetch_RTTI();
	if (!type.Grinding || (kind != RTTI_UNIT && kind != RTTI_INFANTRY) ||
		!site.House || !site.IsOn || site.Strength <= 0 ||
		site.BState == BSTATE_CONSTRUCTION || site.IsBeingWarpedOut() || site.IsWarpingIn()) return false;
	const auto mission = site.Get_Mission();
	if (mission == MISSION_CONSTRUCTION || mission == MISSION_DECONSTRUCTION) return false;

	const auto* owner = entrant.Owner_HouseClass();
	if (!owner || (owner != site.House && !site.House->Is_Ally(&entrant)) ||
		!GameExtensions::RuleViews::AllowGrinding(&type, owner == site.House)) return false;

	// On grinders these flags filter entrants, not passenger slots.
	if ((type.UnitAbsorb || type.InfantryAbsorb) &&
		!(kind == RTTI_UNIT ? type.UnitAbsorb : type.InfantryAbsorb)) return false;
	const auto *mobile = entrant.Techno_Type_Class();
	return mobile && !mobile->BalloonHover && !(kind == RTTI_UNIT && mobile->MZone == MZONE_FLYER) &&
		Compatible_Dock(type, *mobile) &&
		GameExtensions::Battle::Advice::Policy(YR_B_ECON_GRIND,site.House,
			mobile->Fetch_Heap_ID(),mobile->Fetch_RTTI(),&site,&entrant);
}
#endif

// FUNCTION: GAMEMD 0x0043C2D0
RadioMessageType BuildingClass::Receive_Message(RadioClass * from, RadioMessageType message, RadioMessageParam & param)
{
	switch (message) {

		case RADIO_CAN_LOAD:
			BASECLASS::Receive_Message(from, message, param);
			if (!House->Is_Ally(from)) return(RADIO_STATIC);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (Class->Grinding) return BuildingStatus::Can_Grind(*this, *from) ? RADIO_ROGER : RADIO_NEGATIVE;
#endif
			if (Mission == MISSION_CONSTRUCTION || Mission == MISSION_DECONSTRUCTION || BState == BSTATE_CONSTRUCTION || (!ScenarioInit && !HasFreeLink((TechnoClass *)from) && !Class->UnitAbsorb && !Class->InfantryAbsorb)) return(RADIO_NEGATIVE);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!Compatible_Dock(*Class, *from->Techno_Type_Class())) return RADIO_NEGATIVE;
#else
			if (((TechnoClass *)from)->Techno_Type_Class()->MZone != 5) {
				if ((Techno_Type_Class()->Naval && !((TechnoClass *)from)->Techno_Type_Class()->Naval) || (!Techno_Type_Class()->Naval && ((TechnoClass *)from)->Techno_Type_Class()->Naval)) {
					return(RADIO_NEGATIVE);
				}
			}
#endif
			if (((TechnoClass *)from)->Techno_Type_Class()->BalloonHover) return(RADIO_NEGATIVE);
			if (!IsOn) return(RADIO_NEGATIVE);
			if (IsAbsorbAllowed()) {
				if ((from->Fetch_RTTI() == RTTI_UNIT && !Class->UnitAbsorb) || (from->Fetch_RTTI() == RTTI_INFANTRY && !Class->InfantryAbsorb)) {
					return(RADIO_NEGATIVE);
				}
				if (((TechnoClass *)from)->CaptureManager != NULL && ((TechnoClass *)from)->CaptureManager->IsControllingSomething()) return(RADIO_NEGATIVE);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (!Accepts_Passenger(from)) return RADIO_NEGATIVE;
				goto roger;
#else
				if (Cargo.How_Many() + 1 <= Class->MaxPassengers && ((TechnoClass *)from)->Techno_Type_Class()->Size <= Class->SizeLimit) {
					goto roger;
				}
#endif
			}
			if (Class->Grinding) goto roger;
			if (Class->Bunker) {
				if (((TechnoClass *)from)->FUN_0070FB50()) {
					if (Transmit_Message(RADIO_ON_DEPOT, from) != RADIO_ROGER) {
						return(RADIO_ROGER);
					}
				}
				return(RADIO_NEGATIVE);
			}
			if (Class->IsCanUnitRepair) {
				if (from->Fetch_RTTI() == RTTI_UNIT || from->Fetch_RTTI() == RTTI_AIRCRAFT) {
					if (Transmit_Message(RADIO_ON_DEPOT, from) != RADIO_ROGER) {
						return(RADIO_ROGER);
					}
				}
				return(RADIO_NEGATIVE);
			}
			if (Class->IsArmory || Class->IsHospital) {
				if (from->Fetch_RTTI() == RTTI_INFANTRY) {
					InfantryClass * infantry = !from ? NULL : (from->Fetch_RTTI() == RTTI_INFANTRY ? (InfantryClass *)from : NULL);
					if (infantry->CaptureManager != NULL && infantry->CaptureManager->IsControllingSomething()) return(RADIO_NEGATIVE);
					if (infantry->IsMindControlled()) return(RADIO_NEGATIVE);
					return(Ammo != 0 ? RADIO_ROGER : RADIO_NEGATIVE);
				}
			}
			if (Class->IsHelipad) {
				return(from->What_Am_I() == RTTI_AIRCRAFT ? RADIO_ROGER : RADIO_NEGATIVE);
			}
			if (Class->IsDockUnload && from->Fetch_RTTI() == RTTI_UNIT && ((UnitClass *)from)->Class->Harvester && (ScenarioInit || !Cargo.Is_Something_Attached())) {
				goto roger;
			}
			if (Class->IsWeeder && from->Fetch_RTTI() == RTTI_UNIT && ((UnitClass *)from)->Class->Weeder) {
				if (ScenarioInit) goto roger;
				if (!Cargo.Is_Something_Attached()) return(RADIO_ROGER);
			}
			return(RADIO_STATIC);

		case RADIO_IM_IN:
			if (Mission == MISSION_DECONSTRUCTION) {
				return(RADIO_NEGATIVE);
			}
			if (IsAbsorbAllowed()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (!Accepts_Passenger(from)) return RADIO_NEGATIVE;
#endif
				goto roger;
			}
			if (Class->IsCanUnitRepair || Class->IsCanUnitReload || Class->IsHospital || Class->IsArmory) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (Class->IsCanUnitReload && from && from->Fetch_RTTI() == RTTI_AIRCRAFT) {
					auto *air = static_cast<TechnoClass *>(from);
					YR::ECS::Magazine(*air).timer = static_cast<AircraftTypeClass const *>(air->Techno_Type_Class())->Dock_Reload_Delay();
					// A new arrival may need service before the previous earliest deadline.
					Shorten_Mission_Timer();
				}
#endif
				IsReadyToCommence = true;
				QueueMission(MISSION_REPAIR, false);
				from->QueueMission(MISSION_SLEEP, false);
				return(RADIO_ROGER);
			}
			if (Class->Bunker) {
				IsReadyToCommence = true;
				QueueMission(MISSION_REPAIR, false);
				return(RADIO_ROGER);
			}
			if (Class->IsDockUnload) {
				from->QueueMission(MISSION_UNLOAD, false);
				return(RADIO_ROGER);
			}
			break;

		case RADIO_DOCKING: {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (IsAbsorbAllowed() && (!Accepts_Passenger(from))) return RADIO_NEGATIVE;
#endif
			BASECLASS::Receive_Message(from, message, param);

			if (!IsOn) {
				return(RADIO_NEGATIVE);
			}

			if (Class->IsCanUnitRepair && ContainsLink((TechnoClass *)from)) {
				if (Transmit_Message(RADIO_NEED_REPAIR, from) == RADIO_NEGATIVE) {
					return(RADIO_NEGATIVE);
				}
			}

			if (Class->Bunker && ContainsLink((TechnoClass *)from)) {
				if (!((TechnoClass *)from)->FUN_0070FB50()) {
					return(RADIO_NEGATIVE);
				}
			}

			if (Class->IsHospital || Class->IsArmory) {
				if (!HasFreeLink((TechnoClass *)from)) {
					for (int i = 0; i < RadioLinkCount(); i++) {
						TechnoClass * link = FUN_0065AD30(i);
						if (Transmit_Message(RADIO_NEED_REPAIR, link) == RADIO_NEGATIVE) {
							Transmit_Message(RADIO_RUN_AWAY, link);
						}
					}
					if (HasFreeLink((TechnoClass *)from)) goto roger;
					return(RADIO_NEGATIVE);
				}
				param = (RadioMessageParam)&Map[Get_Coord()];
				Transmit_Message(RADIO_MOVE_HERE, param, from);
				return(RADIO_ROGER);
			}

			if (!ContainsLink((TechnoClass *)from) && HasFreeLink((TechnoClass *)from)) {
				Transmit_Message(RADIO_HELLO, from);
				ContainsLink((TechnoClass *)from);
			}

			bool needs_to_move = false;

			if (ContainsLink((TechnoClass *)from)) {
				if (Class->IsDockUnload || Class->IsWeeder) {
					FootClass * foot = As_Foot(from);
					CellClass * docking_cell = &Map[Docking_Coord(foot)];
					AbstractClass * navcom = foot->NavCom;
					if (navcom != NULL && docking_cell != navcom) {
						needs_to_move = true;
					}
				}
			}

			if (FUN_0065AD30(0) != NULL) {
				if (Class->IsCanUnitRepair || Class->Bunker) {
					if (Distance_To(FUN_0065AD30(0)) > CELL_LEPTON / 2) {
						needs_to_move = true;
					}
				}
			}

			if (Transmit_Message(RADIO_NEED_TO_MOVE, from) == RADIO_ROGER || needs_to_move) {
				param = (RadioMessageParam)this;
				if (Class->IsDockUnload || Class->IsWeeder) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					param = (RadioMessageParam)&Map[Docking_Coord(As_Foot(from))];
#else
					param = (RadioMessageParam)&Map[Get_Cell() + Cell(3, 1)];
#endif

					if (Transmit_Message(RADIO_MOVE_HERE, param, from) == RADIO_YEA_NOW_WHAT) {
						Transmit_Message(RADIO_TETHER, from);
						if (Transmit_Message(RADIO_BACKUP_NOW, from) != RADIO_ROGER) {
							from->Scatter(COORD_NONE, true, true);
						}
					}
				} else if (Class->IsHelipad) {
					param = (RadioMessageParam)this;
					if (Transmit_Message(RADIO_MOVE_HERE, param, from) == RADIO_YEA_NOW_WHAT) {
						Transmit_Message(RADIO_TETHER);
					}
				}
			}
			return(RADIO_ROGER);
		}

		case RADIO_ARE_REFINERY:
			if (Cargo.Is_Something_Attached() || !HasFreeLink((TechnoClass *)from) || IsInLimbo || House != from->Owner_HouseClass() || (!Class->IsRefinery && !Class->IsCanUnitRepair && !Class->IsWeeder)) {
				return(RADIO_NEGATIVE);
			}
			return(RADIO_ROGER);

		case RADIO_BUILDING:
			QueueMission(MISSION_REPAIR, false);
			BASECLASS::Receive_Message(from, message, param);
			return(RADIO_ROGER);

		case RADIO_COMPLETE:
			if (Mission != MISSION_DECONSTRUCTION) {
				QueueMission(MISSION_GUARD, false);
				if (Class->IsConstructionYard) {
					End_Anim(BANIM_PRE_PRODUCTION);
					End_Anim(BANIM_IDLE);
					PlayNthAnim(BANIM_PRODUCTION, HealthRatio <= Rule->ConditionYellow, false, 0);
				}
			}
		base:
			BASECLASS::Receive_Message(from, message, param);
		roger:
			return(RADIO_ROGER);

		case RADIO_OVER_OUT:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Closing the temporary yard link does not finish a buildup.
			if (GameExtensions::Site::ReadyPlacement::product!=this || BState!=BSTATE_CONSTRUCTION)
#endif
				Begin_Mode(BSTATE_IDLE);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (Class->IsCanUnitReload && from && from->Fetch_RTTI() == RTTI_AIRCRAFT) {
				YR::ECS::Magazine(*static_cast<TechnoClass *>(from)).timer.Stop();
			}
#endif
			BASECLASS::Receive_Message(from, message, param);
			return(RADIO_ROGER);

		case RADIO_UNLOADED:
			if (Class->IsCanUnitRepair || Class->Bunker) {
				if (Distance_To((TechnoClass *)from) < 3 * CELL_LEPTON / 2) {
					return(RADIO_ROGER);
				}
			}
			BASECLASS::Receive_Message(from, message, param);
			if (Class->IsWeaponsFactory || Class->IsCanUnitRepair || Class->Bunker) return(RADIO_RUN_AWAY);
			return(RADIO_ROGER);

		case RADIO_REDRAW:
			if (Class->IsWeaponsFactory) {
				return(RADIO_ROGER);
			}
			break;

		default:
			break;
	}

	return(BASECLASS::Receive_Message(from, message, param));
}


#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "dialog.h"
#include "game/frame_cost.h"
#endif
#if defined(YR_X64_DX11)
#include "game/gpu_sprite_batch.h"
#include "display/water_settings.h"
#include "game/water_animation.h"
#include "msanim.h"
#include "blit.h"
#include "display/building_preparation.h"
#include "game/ecs/world_lifetime.h"
#include "display/render_pass.h"
#include "terrain/dx11_tile.h"
#include "terrain.h"
#include "isotileset.h"
#include "display/lighting_controls.h"
#include "game/building_shadow.h"
#include "game/battle_assets.h"
#include "ccfile.h"
#include <map>
#include <memory>
#include <tuple>
#include <unordered_map>

extern Rect TacticalDimensions;

namespace YR::Display {
namespace {
using ShadowKey = std::tuple<std::uintptr_t,int,int,int>;
using PoseKey = std::vector<ShadowKey>;
struct Pose {
	BuildingProjection projection;
	int minutes = -1;
};
struct BuildingPose : Pose {
	Pose future;
	int lastFrame{};
	unsigned stable{};
	bool pinned{}, pending{};
	std::uint64_t publication{};
};
// Never reset on cache clear: an erased/reinserted key, even at the same
// map-node address, cannot receive an earlier speculative projection.
thread_local std::uint64_t buildingPosePublication{};
void FlushBuildingCasts();
void CancelBuildingCasts() noexcept;
struct FacadeEntry {
	FacadeLight light, future;
	FacadeNormals normals;
	FacadeSamples samples;
};
thread_local ShadowSchedule schedule;
template<typename K,typename V,size_t N>
struct ShadowCache {
	std::map<K,V> entries;
	std::array<const K*,N> fifo{};
	size_t next{};
	V& Insert(const K& key) {
		if (entries.size()==N) {
			const auto oldest=entries.find(*fifo[next]);
			if constexpr (std::is_same_v<V, BuildingPose>) {
				if (oldest->second.pinned) FlushBuildingCasts();
			}
			entries.erase(oldest);
		}
		auto it=entries.try_emplace(key).first;
		if constexpr (std::is_same_v<V, BuildingPose>) {
			it->second.publication=buildingPosePublication==UINT64_MAX ? 0 : ++buildingPosePublication;
		}
		fifo[next]=&it->first;
		next=(next+1)%N;
		return it->second;
	}
	void Clear() { entries.clear(); next=0; }
};
using ShapePtr=ShadowShape;
thread_local ShadowCache<ShadowKey,ShapePtr,256> shapes;
thread_local ShadowCache<PoseKey,BuildingPose,128> poses;
thread_local ShadowCache<ShadowKey,Pose,512> mobilePoses;
thread_local ShadowCache<ShadowKey,Pose,128> terrainPoses;
struct AnimationPass {
	uint64_t pass;
	const BuildingTypeClass* type;
	int x,y;
};
thread_local std::unordered_map<const AnimClass*,AnimationPass> shadowPass;
thread_local ShadowCache<const BuildingTypeClass*,FacadeEntry,64> facades;
thread_local uint64_t passId;
thread_local ShadowAtlas atlas;
thread_local bool triedAtlas;

// Owner-only metadata. The worker sees only BuildingTask's immutable values
// and owning silhouettes/atlas, never these identities or any cache node.
struct BuildingForwardContext {
	std::uint64_t publication{}, world{};
	SunLight light;
	std::uintptr_t tactical{}, drawer{}, surface{};
	int cameraX{}, cameraY{}, width{}, height{}, detail{};
	bool debug{}, shapeShadows{};
};
thread_local BuildingForwardContext buildingForward;

bool BuildingForwardCurrent() noexcept
{
	const auto& saved=buildingForward;
	const auto& light=sunLight;
	if (!saved.publication || saved.world!=ECS::WorldLifetime() || !TacticalMap ||
		saved.tactical!=reinterpret_cast<std::uintptr_t>(TacticalMap) ||
		saved.drawer!=reinterpret_cast<std::uintptr_t>(NormalDrawer) ||
		saved.cameraX!=TacticalMap->TacPixelX || saved.cameraY!=TacticalMap->TacPixelY ||
		saved.width!=TacticalDimensions.Width || saved.height!=TacticalDimensions.Height ||
		saved.detail!=Options.DetailLevel || saved.debug!=bool(Debug_Map) ||
		saved.shapeShadows!=bool(DrawShapeShadows) ||
		saved.light.enabled!=light.enabled || saved.light.shadows!=light.shadows ||
		saved.light.opacity!=light.opacity || saved.light.automatic!=light.automatic ||
		saved.light.speed!=light.speed || saved.light.startMinutes!=light.startMinutes) return false;
	const auto elapsed=static_cast<long long>(light.lastFrame)-saved.light.lastFrame;
	// Only the following distinct simulation tick may consume. A seek, skipped
	// draw or hidden target drops the hint instead of accumulating old work.
	if (elapsed<0 || elapsed>1) return false;
	auto expected=saved.light;
	expected.Update(light.lastFrame);
	return light.minutes==expected.minutes && light.fraction==expected.fraction;
}

void DiscardBuildingForward() noexcept
{
	BuildingForwardPreparation().Discard();
	buildingForward.publication=0;
}

template<class Accept>
bool Load_Depth_Atlas(Accept accept)
{
	CCFileClass file("YRDepth.bin");
	if (!file.Is_Available() || !file.Open(FileClass::READ)) return false;
	const int size=file.Size();
	if (size<8 || size>64*1024*1024 || !accept(size)) return false;
	auto bytes=std::make_shared<std::vector<unsigned char>>(size);
	if (file.Read(bytes->data(),size)!=size) return false;
	atlas=std::move(bytes);
	return true;
}

BuildingDepth Depth_For(const BuildingTypeClass& type)
{
	if (!triedAtlas) {
		triedAtlas=true;
		Load_Depth_Atlas([](int) { return true; });
	}
	return atlas ? BuildingDepth::Find(*atlas,type.Name()) : BuildingDepth{};
}
} // namespace

// Same owner and lifetime as lazy loading. A budget skip, transient I/O
// failure or unavailable optional file must leave the first draw free to retry.
void WarmBuildingDepth(BattleAssets::Budget& budget, BattleAssets::Counts& count) noexcept
{
	if (triedAtlas || (!sunLight.shadows && !(requestedRenderInputs & YR_RENDER_BUILDING_HEIGHT))) return;
	try {
		bool accepted = false;
		if (Load_Depth_Atlas([&](int size) {
			if (!(accepted = budget.Fits(size))) ++count.skipped;
			return accepted;
		})) {
			triedAtlas = true;
			budget.Charge(atlas->size(), count);
		} else if (accepted) ++count.failed;
	} catch (const std::bad_alloc&) { ++count.failed; }
}

bool Read_Building_Silhouette(BuildingSilhouette& body, SHPStruct* art, int frame, int w, int h)
{
	art->Load();
	const auto* data = static_cast<const SHPFile*>(art->GetData());
	if (!data || frame < 0 || frame >= data->Get_Count()) return false;
	const auto& header = data->Frames[frame];
	if (header.Offset < int(sizeof(SHPStruct)+sizeof(SHPFrame)*data->Get_Count())) return false;
	// Bound the decoder by the following nonempty SHP frame. If an art
	// set has no following data, leave its original shadow alone.
	int end=0;
	for (int i=frame+1; i<data->Get_Count(); ++i) {
		if (data->Frames[i].Offset>header.Offset) { end=data->Frames[i].Offset; break; }
	}
	if (end<=header.Offset || end-header.Offset>1024*1024) return false;
	return body.Read(header.Width,header.Height,header.Left-data->Get_Width()/2,
		header.Top-data->Get_Height()/2,w,h,
		{reinterpret_cast<const unsigned char*>(data)+header.Offset,size_t(end-header.Offset)},
		(header.Flags & 2)!=0);
}

namespace {
ShapePtr Shape_For(const void* image,int frame,int w,int h,const BuildingTypeClass* makeType=nullptr)
{
	if (!image || frame<0) return {};
	// Demand-loaded MK buffers are freed at completion. Their addresses can
	// be reused by another building. Keep decoded poses by type until map reset.
	const ShadowKey key{reinterpret_cast<std::uintptr_t>(makeType ? makeType : image),makeType ? ~frame : frame,w,h};
	const auto it=shapes.entries.find(key);
	if (it!=shapes.entries.end()) return it->second;
	auto& result=shapes.Insert(key);
	auto* art=static_cast<SHPStruct*>(const_cast<void*>(image));
	auto shape=std::make_shared<BuildingSilhouette>();
	if (Read_Building_Silhouette(*shape,art,frame,w,h)) result=std::move(shape);
	return result;
}

// The factory swaps the whole sprite when unloading. Both replacement
// layers use the idle canvas origin, including the separate roof exit.
bool Factory_Layer(const BuildingClass& b,const void* image)
{
	const auto& t=*b.Class;
	return b.Mission==MISSION_UNLOAD && image && (image==t.DeployingAnim ||
		image==t.RoofDeployingAnim || image==t.UnderDoorAnim ||
		image==t.UnderRoofDoorAnim || image==t.DoorAnim);
}

bool Uses_Buildup(const BuildingClass& b)
{
	return ECS::BuildingSurface::UsesBuildup(b.BState==BSTATE_CONSTRUCTION, b.ActuallyPlacedOnMap);
}

ShapePtr Body_For(const BuildingClass& b,const void* image,int frame)
{
	const auto& type=*b.Class;
	const bool buildup=Uses_Buildup(b);
	if (!image || type.IsVoxel || type.NoShadow || type.IsGate || type.IsLaserFence || type.IsFirestormWall ||
		b.IsFogged || b.IsInLimbo ||
		(image!=(buildup ? type.BuildupData : type.ImageData) && (buildup || !Factory_Layer(b,image))) ||
		frame<0 || frame>=static_cast<const SHPStruct*>(image)->Get_Count()/2) return {};
	return Shape_For(image,frame,type.Width(),type.Height(false),buildup ? &type : nullptr);
}
} // namespace

ECS::BuildingSurface Building_Surface(const BuildingClass& site)
{
	const MissionType mission = site.Mission;
	bool shifted = mission != MISSION_CONSTRUCTION && mission != MISSION_DECONSTRUCTION;
	if (!shifted) {
		if (const auto* options = GameExtensions::RuleViews::BuildingPolicy(site.Class)) shifted = options->depth;
	}
	const bool gate = mission == MISSION_OPEN &&
		(site.Door.Is_Door_Opening() || site.Door.Is_Door_Closing() || site.Door.Is_Door_Open());
	return ECS::BuildingSurface::Capture(site.BState == BSTATE_CONSTRUCTION, site.ActuallyPlacedOnMap, shifted, gate);
}

int Gate_Frame(const BuildingClass& site)
{
	const int stages = site.Class->GateStages;
	const ECS::BuildingDoorFrame door{stages, int(site.Door.Percent_Complete() * stages),
		site.Door.Is_Door_Closing(), site.Door.Is_Door_Closed()};
	return door.Number(site.Door.Is_Door_Open(), site.HealthRatio <= Rule->ConditionYellow ? stages + 1 : 0);
}

FactoryArt Factory_Art(const BuildingClass& b)
{
	if (b.Mission!=MISSION_UNLOAD) return {};
	const auto* product=b.RadioLinkCount() ? b.FUN_0065AD40(0) : nullptr;
	const auto* type=product ? product->Techno_Type_Class() : nullptr;
	// Use the same per-product override as PlayFactoryExit for both the
	// foreground door and the projected factory silhouette.
	const bool roof=type && GameExtensions::RuleViews::ThroughRoof(type,type->JumpJet || type->BalloonHover);
	const auto& t=*b.Class;
	return {roof ? t.RoofDeployingAnim : t.DeployingAnim,
		roof ? t.UnderRoofDoorAnim : t.UnderDoorAnim,roof};
}

static int Factory_Door_Frame(const BuildingClass& b)
{
	const int stages=b.Class->DoorStages;
	if (stages<=0) return 0;
	const ECS::BuildingDoorFrame door{stages,int(b.Door.Percent_Complete()*stages),
		b.Door.Is_Door_Closing(),b.Door.Is_Door_Closed()};
	return door.Number(false,b.Class->IsDamagedDoor && b.HealthRatio<=Rule->ConditionYellow ? stages : 0);
}

static FacadeView Facade_For(const BuildingTypeClass& type,int x,int y)
{
	if (!sunLight.shadows || sunLight.opacity<=0) return {};
	const int clock=sunLight.ShadowMinutes();
	try {
		const auto found=facades.entries.find(&type);
		auto& entry=found==facades.entries.end() ? facades.Insert(&type) : found->second;
		auto& map=entry.light;
		auto& future=entry.future;
		// Reuse the normal cache during smooth weather transitions. A unique
		// opacity each tick would force a full facade bake on every building.
		const float strength=sunLight.opacity*(0.13f+0.87f*int(weatherSun*16.f+0.5f)/16.f);
		if (map.minutes!=clock || map.opacity!=strength) {
			if (future.minutes==clock && future.opacity==strength) {
				std::swap(map,future);
			} else {
				FrameCost::Timer cost(FrameCost::FacadeBake);
				// First visibility is already expensive. Build the slope cache
				// only when a later automatic lighting update is actually due.
				map.Bake(Depth_For(type),clock,strength,&entry.normals);
			}
		} else if (schedule.facade && !map.gain.empty() &&
			(future.minutes!=schedule.next || future.opacity!=strength)) {
			schedule.facade=false;
			FrameCost::Timer cost(FrameCost::FacadeWarm);
			try {
				const auto depth=Depth_For(type);
				if (entry.normals.index.empty()) entry.normals.Prepare(depth);
				future.Bake(depth,schedule.next,strength,&entry.normals);
			} catch (const std::bad_alloc&) { future.minutes=-1; }
		}
		if (!map.gain.empty()) return {&map,x+map.x,y+map.y};
	} catch (const std::bad_alloc&) {}
	return {};
}

static FacadeView Measured_Facade(const BuildingTypeClass& type, int x, int y, FacadeView view, unsigned layer)
{
	try {
		const auto found = facades.entries.find(&type);
		auto& entry = found == facades.entries.end() ? facades.Insert(&type) : found->second;
		auto& samples = entry.samples;
		// A bib can borrow the body's already paired bytes without relighting
		// the runway. MeasureOnly suppresses gain on CPU replay and GPU alike.
		if (!samples.Matches(view.map) && (view.map || samples.pairs.empty())) {
			FrameCost::Timer cost(FrameCost::FacadeBake);
			samples.Bake(Depth_For(type), view.map);
		}
		if (!samples.pairs.empty()) return {view.map,x+samples.x,y+samples.y,&samples,layer};
	} catch (const std::bad_alloc&) {}
	return view;
}

FacadeView Building_Facade(const BuildingClass& b,const void* image,int x,int y,bool lighting,bool height)
{
	if (!image || b.IsFogged || Uses_Buildup(b)) return {};
	if (image == b.Class->BibShape)
		return height ? Measured_Facade(*b.Class,x,y,{},1) : FacadeView{};
	if (image!=b.Class->ImageData && !Factory_Layer(b,image)) return {};
	// NoShadow disables native gain. A valid, measured body can still be
	// wet or receive a highlight without turning its native shadow on.
	auto view = lighting && !b.Class->NoShadow ? Facade_For(*b.Class,x,y) : FacadeView{};
	if (!height || image != b.Class->ImageData) return view;
	return Measured_Facade(*b.Class,x,y,view,0);
}

FacadeView Animation_Facade(const AnimClass* anim,const BuildingClass* owner,int x,int y)
{
	FacadeView view{};
	if (sunLight.shadows) {
		const auto it=shadowPass.find(anim);
		if (it!=shadowPass.end() && it->second.pass==passId) {
			const auto& a=it->second;
			view=Facade_For(*a.type,a.x,a.y);
		}
	}
	// Reuse the cell's existing visible owner. Only the four active slots
	// may share a measurement, never a firing, upgrade or factory door.
	constexpr unsigned required = YR_RENDER_BUILDING_HEIGHT | YR_RENDER_SURFACES;
	if (!anim || !owner || (requestedRenderInputs & required) != required ||
		(RenderDevicePublication::Read().capabilities & required) != required ||
		owner->IsFogged || owner->IsInLimbo || !owner->Class || owner->Class->IsVoxel ||
		(owner->Anims[BANIM_ACTIVE_ONE] != anim && owner->Anims[BANIM_ACTIVE_TWO] != anim &&
		 owner->Anims[BANIM_ACTIVE_THREE] != anim && owner->Anims[BANIM_ACTIVE_FOUR] != anim) ||
		Uses_Buildup(*owner) || owner->Visual_Character()!=VISUAL_NORMAL) return view;
	Point2D point;
	TacticalMap->Coord_To_Pixel(owner->Render_Coord(),point);
	if (point.X+TacticalRect.X != x || point.Y+TacticalRect.Y != y) return view;
	return Measured_Facade(*owner->Class,x,y,view,2);
}
void Begin_Building_Shadows()
{
	++passId;
	schedule.Begin(sunLight);
	if (PreparationWorkers() && buildingForward.publication && !BuildingForwardCurrent()) DiscardBuildingForward();
}
void Forget_Animation_Shadow(const AnimClass* anim) { shadowPass.erase(anim); }
bool Replaces_Animation_Shadow(const AnimClass* anim)
{
	if (!sunLight.shadows) return false;
	auto it=shadowPass.find(anim);
	return it!=shadowPass.end() && it->second.pass==passId;
}
void Clear_Building_Shadows()
{
	DiscardBuildingForward();
	CancelBuildingCasts();
	Clear_Seasonal_Art();
	schedule={};
	shapes.Clear();
	poses.Clear();
	mobilePoses.Clear();
	terrainPoses.Clear();
	shadowPass.clear();
	facades.Clear();
	atlas.reset();
	triedAtlas=false;
}

// BUILDNGZ.SHA is anchored to the same canvas for live and last-seen art.
const ShapeSet* Building_Depth_Shape(const BuildingTypeClass& type, Point2D& origin, bool shifted)
{
	origin=Point2D(198,446);
	const int width=type.Width();
	if (width>=8 || !BuildingTypeClass::BuildingZShape) return nullptr;
	if (shifted) origin+=type.ZShapePointMove;
	origin-=TacticalMap->Coord_To_Pixel_Absolute(Point2D(
		(width-1)*CELL_LEPTON,(type.Height(false)-1)*CELL_LEPTON));
	return static_cast<const ShapeSet*>(BuildingTypeClass::BuildingZShape);
}

bool Replaces_Building_Shadow(const BuildingClass& b, const void* image, int frame)
{
	// Door layers are included in the factory's single projected mask.
	if (Factory_Layer(b,image) && (image==b.Class->UnderDoorAnim ||
		image==b.Class->UnderRoofDoorAnim || image==b.Class->DoorAnim)) {
		const auto art=Factory_Art(b);
		image=art.body ? art.body : b.Class->ImageData;
		frame=b.Shape_Number();
	}
	return sunLight.shadows && NormalDrawer && Body_For(b,image,frame);
}

static bool Blit_Shadow(Surface& surface,const Rect& clip,const Point2D& point,int adjust,BuildingProjection& p)
{
	const Rect dest(point.X+p.x,point.Y+p.y,p.width,p.height);
	if (dest.X>=clip.Width || dest.Y>=clip.Height ||
		dest.X+dest.Width<=0 || dest.Y+dest.Height<=0) return true;
	const auto* blitter=NormalDrawer->Blitter_From_Flags(ShapeFlags_Type(SHAPE_DARKEN|SHAPE_ZGRAD|SHAPE_ALPHA));
	if (!blitter) return false;
	BSurface mask(p.width,p.height,1,p.mask.data());
	dynamicShadowOpacity=(std::max)(1u,unsigned(sunLight.ShadowOpacity()*256+0.5f));
	Bit_Blit(surface,clip,dest,mask,mask.Get_Rect(),mask.Get_Rect(),*blitter,adjust,ZGRAD_GROUND,1000,0,0);
	dynamicShadowOpacity=0;
	return true;
}

// Static rocks are already in the retained terrain. Match their bottom-anchored
// ZGRAD_90DEG on opaque runs only. Keep tall canopies and the caster out.
static void Receive_On_Prop(const TerrainClass& prop,const TerrainRect& area,int ground,
	std::vector<unsigned char>& lift,bool& active)
{
	if (!prop.Class || !prop.IsDown || prop.IsInLimbo || prop.Is_Animating() || prop.Class->IsTiberiumSpawn) return;
	const int dz=Tactical::Z_Lepton_To_Pixel(prop.Height)-ground;
	if (dz < -15 || dz>30) return;
	const auto origin=TacticalMap->Coord_To_Pixel_Absolute(prop.Render_Coord());
	const int x=origin.X-area.x, y=origin.Y-area.y;
	const auto frame=prop.Strength<2 ? 1 : 0;
	const auto* image=static_cast<const SHPStruct*>(prop.Get_Image_Data());
	if (!image || frame>=image->Get_Count()/2) return;
	const auto body=Shape_For(image,frame,1,1);
	if (!body || body->runs.empty() || body->runs.back().y-body->runs.front().y>=40 ||
		x+body->left>=area.width || x+body->left+body->width<=0 ||
		y+body->runs.front().y>=area.height || y+body->runs.back().y<0) return;
	const auto bounds=image->GetFrameBounds(frame);
	if (!bounds.Is_Valid()) return;
	const int bottom=bounds.Y+bounds.Height-image->Get_Height()/2-1;
	// The SHP starts 12 units in front of ground, then gains one more
	// per three rows above its bottom. Allow for the 0..2 rounding phase.
	for (const auto& run:body->runs) {
		const int row=y+run.y;
		if (row<0) continue;
		if (row>=area.height) break;
		const int first=(std::max)(0,x+run.x), last=(std::min)(area.width,x+run.end);
		if (first>=last) continue;
		const int rise=bottom-run.y;
		const int delta=dz+12+rise+(rise+1)/3;
		if (delta<=0 || delta>96) continue;
		if (!active) { lift.assign(area.width*area.height,0); active=true; }
		auto* dst=lift.data()+row*area.width;
		for (int i=first;i<last;++i) if (dst[i]<delta) dst[i]=static_cast<unsigned char>(delta);
	}
}

// The uphill portion can sit outside the 60x30 diamond (e.g. SLOPE03).
// Match Draw_Tile's extra-plane coverage, but never lift transparent holes.
// From_File_Data checked both plane lengths. Clip file offsets in wide math.
static void Receive_On_Ramp_Extra(const IsoTileRecord& rec,const TerrainRect& area,
	int x,int y,int base,std::vector<unsigned char>& lift,bool& active)
{
	const auto left=int64_t(x)+rec.ExtraX-rec.X-area.x;
	const auto top=int64_t(y)+rec.ExtraY-rec.Y-area.y;
	if (left>=area.width || top>=area.height || left+rec.ExtraWidth<=0 || top+rec.ExtraHeight<=0) return;
	const int first=int((std::max)(int64_t(0),left));
	const int last=int((std::min)(int64_t(area.width),left+rec.ExtraWidth));
	const int end=int((std::min)(int64_t(area.height),top+rec.ExtraHeight));
	const auto* pixels=reinterpret_cast<const unsigned char*>(&rec)+rec.ExtraOffset;
	const auto* depth=reinterpret_cast<const unsigned char*>(&rec)+rec.ExtraZOffset;
	for (int row=int((std::max)(int64_t(0),top));row<end;++row) {
		auto src=size_t((row-top)*rec.ExtraWidth+first-left);
		for (int col=first;col<last;++col,++src) {
			if (!pixels[src]) continue;
			const int delta=base-area.y-row-depth[src];
			if (delta<=0 || delta>32) continue;
			if (!active) { lift.assign(area.width*area.height,0); active=true; }
			auto& out=lift[row*area.width+col];
			if (delta>out) out=static_cast<unsigned char>(delta);
		}
	}
}

static const unsigned char* Receiver_Lift(int width,int height,int left,int top,int ground,
	bool props,const TerrainClass* caster)
{
	static thread_local std::vector<unsigned char> lift;
	const TerrainRect area{left,top,width,height};
	bool active=false;
	// Inverse isometric grid, 30 px per difference and 15 per sum. Probe
	// just the overlapping diamonds up to two levels uphill. No map scan,
	// terrain readback or per-instance invalidation cache. Flat tiles need
	// no depth plane. Read only the clipped diamond and uphill extension.
	const int first=(left-30)/30, last=(left+width+30)/30;
	const int end=(top+height+ground+60)/15;
	for (int sum=(top+ground-29)/15;sum<=end;++sum) {
		for (int diff=first+((first^sum)&1);diff<=last;diff+=2) {
			const Cell id((sum+diff)/2,(sum-diff)/2);
			if (!Map.In_Radar(id) || !Map.Is_Valid(id)) continue;
			const auto& tile=Map[id];
			if (props && tile.OccupierPtr && !tile.Is_Shrouded() && !tile.Is_Fogged()) {
				const auto* prop=tile.Cell_Terrain();
				if (prop && prop!=caster && prop->Get_Cell()==id) Receive_On_Prop(*prop,area,ground,lift,active);
			}
			if (!tile.Ramp || unsigned(tile.ITType)>=unsigned(IsometricTileTypes.Count())) continue;
			const int x=30*diff-30, y=15*(sum-tile.Height);
			if (y>=top+height+30 || y+29<=top || tile.Height*15>ground+30) continue;
			const auto* type=IsometricTileTypes[tile.ITType];
			// Only already rendered tiles can occlude the caster. Never load TMPs here.
			const auto* set=type ? static_cast<const IsoTileSet*>(type->ImageData) : nullptr;
			if (!set || set->Pixel_Width()!=60 || set->Pixel_Height()!=30) continue;
			const auto* rec=set->Fetch_Record_Pointer_Unsafe(tile.SubTile);
			if (!rec || !rec->IsHasZData) continue;
			if (rec->IsHasExtraData)
				Receive_On_Ramp_Extra(*rec,area,x,y,15*sum+30-ground,lift,active);
			if (y>=top+height) continue;
			const auto* depth=reinterpret_cast<const unsigned char*>(rec)+rec->ZDataOffset;
			const auto diamond=Prepare_Terrain_Diamond(x,y,area);
			for (int row=0;row<diamond.bounds.height;++row) {
				const auto& span=diamond.rows[row];
				if (!span.pixelCount) continue;
				if (!active) { lift.assign(width*height,0); active=true; }
				const int sy=diamond.bounds.y+row;
				auto* out=lift.data()+(sy-top)*width+(diamond.bounds.x-left)+span.firstColumn;
				const int base=15*sum+30-sy-ground;
				for (unsigned i=0;i<span.pixelCount;++i) {
					const int delta=base-depth[span.sourceOffset+i];
					if (delta>out[i] && delta<=32) out[i]=static_cast<unsigned char>(delta);
				}
			}
		}
	}
	return active ? lift.data() : nullptr;
}

ShadowReceiver Terrain_Receiver(const BuildingProjection& p,int left,int top,int ground,const TerrainClass* caster)
{
	const auto* lift=Receiver_Lift(p.width,p.height,left,top,ground,true,caster);
	return lift ? ShadowReceiver{p.mask.data(),lift,p.mask.size()} : ShadowReceiver{};
}

std::span<const unsigned char> Ramp_Receiver(const Rect& area,int ground)
{
	const auto* lift=Receiver_Lift(area.Width,area.Height,
		area.X-TacticalRect.X+TacticalMap->TacPixelX,area.Y-TacticalRect.Y+TacticalMap->TacPixelY,
		ground,false,nullptr);
	if (!lift) return {};
	return {lift,std::size_t(area.Width)*area.Height};
}

bool Terrain_Shadow(Surface* target,const Rect& clip,const Point2D& point,int adjust,
	const void* image,int frame,const TerrainClass* caster)
{
	if (!sunLight.shadows || !NormalDrawer || !image || (target && target!=CompositeSurface) ||
		frame<0 || frame>=static_cast<const SHPStruct*>(image)->Get_Count()/2) return false;
	const ShadowKey key{reinterpret_cast<std::uintptr_t>(image),frame,0,0};
	const auto found=terrainPoses.entries.find(key);
	auto& cached=found==terrainPoses.entries.end() ? terrainPoses.Insert(key) : found->second;
	const int minutes=sunLight.ShadowMinutes();
	if (cached.minutes!=minutes) {
		const auto body=Shape_For(image,frame,1,1);
		cached.minutes=minutes;
		if (!body || !cached.projection.ProjectMobile(*body,nullptr,minutes,false,true))
			cached.projection.width=0;
	}
	if (!cached.projection.width) return false;
	if (!target || sunLight.opacity<=0) return true;
	auto& p=cached.projection;
	const int x=point.X+p.x, y=point.Y+p.y;
	if (x>=clip.Width || y>=clip.Height || x+p.width<=0 || y+p.height<=0) return true;
	shadowReceiver=Terrain_Receiver(p,x+clip.X-TacticalRect.X+TacticalMap->TacPixelX,
		y+clip.Y-TacticalRect.Y+TacticalMap->TacPixelY,-adjust-3,caster);
	const bool drawn=Blit_Shadow(*target,clip,point,adjust,p);
	shadowReceiver={};
	return drawn;
}

bool Draw_Mobile_Shadow(Surface& surface,const Rect& clip,const Point2D& point,int adjust,
	const void* image,int frame,bool infantry,int turret,const UnitClass* airborne)
{
	if (!sunLight.shadows || !NormalDrawer || &surface!=CompositeSurface || !image ||
		frame<0 || frame>=static_cast<const SHPStruct*>(image)->Get_Count()/2) return false;
	if (sunLight.opacity<=0) return true;
	auto cast=point;
	const int altitude=airborne ? Jumpjet_Shadow_Point(*airborne,cast,adjust) : 0;
	// Reuse the same bounded SHP cache across hover jitter. Four bands
	// reach full softness at the same height as airborne voxel shadows.
	const int band=std::clamp(Tactical::Z_Lepton_To_Pixel(altitude)/16,0,4);
	const ShadowKey key{reinterpret_cast<std::uintptr_t>(image),frame,turret,2*band+int(infantry)};
	const auto found=mobilePoses.entries.find(key);
	auto& cached=found==mobilePoses.entries.end() ? mobilePoses.Insert(key) : found->second;
	const int minutes=sunLight.ShadowMinutes();
	if (cached.minutes!=minutes) {
		const auto body=Shape_For(image,frame,1,1);
		if (!body) return false;
		const auto top=turret>=0 ? Shape_For(image,turret,1,1) : ShapePtr{};
		cached.minutes=-1;
		if (!cached.projection.ProjectMobile(*body,top.get(),minutes,infantry,false,16*band)) return false;
		cached.minutes=minutes;
	}
	return Blit_Shadow(surface,clip,cast,adjust,cached.projection);
}

namespace {
// These references never leave the game thread. A FIFO eviction that would
// retire a referenced pose flushes the prefix before the map node is erased.
struct BuildingCasts {
	struct Target { BuildingPose* entry; bool warm; };
	struct Draw { BuildingPose* entry; Point2D point; int adjust; };
	Surface* surface{};
	std::array<Target,BuildingTaskLimit> targets;
	std::array<Draw,128> draws;
	unsigned jobs{}, size{}, largest{}, weight{};
};
thread_local BuildingCasts casts;

void CancelBuildingCasts() noexcept
{
	if (casts.jobs) {
		BuildingPreparation().Cancel();
		for (unsigned i=0;i<casts.jobs;++i) {
			auto& entry=*casts.targets[i].entry;
			entry.pending=entry.pinned=false;
		}
		casts.jobs=0;
	}
	for (unsigned i=0;i<casts.size;++i) casts.draws[i].entry->pinned=false;
	casts.size=0;
}

void FlushBuildingCasts()
{
	if (!casts.jobs) return;
	{
		FrameCost::Timer cost(casts.jobs>1 ? FrameCost::ShadowBatch :
			casts.targets[0].warm ? FrameCost::ShadowWarm : FrameCost::ShadowProject);
		auto finish=[](unsigned i,const BuildingTask& input,BuildingProjection* prepared) noexcept {
			const auto [entry,warm]=casts.targets[i];
			auto& pose=warm ? entry->future : static_cast<Pose&>(*entry);
			if (prepared) std::swap(pose.projection,*prepared);
			pose.minutes=(prepared || input.Compute(pose.projection)) ? input.cast.minutes : -1;
			entry->pinned=entry->pending=false;
		};
		const auto stats=BuildingPreparation().Run(PreparationWorkers(),casts.largest,finish);
		FrameCost::Add(FrameCost::ShadowWorkers,stats.workers);
		FrameCost::Add(FrameCost::ShadowReady,stats.ready);
		FrameCost::Add(FrameCost::ShadowLate,stats.late);
		casts.jobs=0;
	}
	// Always blit in original frozen/live order, including repeated cache hits.
	for (unsigned i=0;i<casts.size;++i) {
		auto& draw=casts.draws[i];
		draw.entry->pinned=false;
		if (draw.entry->minutes==schedule.clock)
			Blit_Shadow(*casts.surface,TacticalRect,draw.point,draw.adjust,draw.entry->projection);
	}
	casts.size=0;
}
} // namespace

BuildingShadowScope::BuildingShadowScope(Surface& surface) : previous(casts.surface)
{
	if (previous) FlushBuildingCasts();
	Begin_Building_Shadows();
	casts.surface=sunLight.shadows && PreparationWorkers() ? &surface : nullptr;
}

void BuildingShadowScope::Flush() { FlushBuildingCasts(); }

BuildingShadowScope::~BuildingShadowScope()
{
	if (casts.jobs || casts.size) CancelBuildingCasts();
	casts.surface=previous;
}

static void Project_Building_Shadow(const BuildingTypeClass& type, Surface& surface,
	const Point2D& point, int height, const void* image, int frame, bool buildup,
	const ShapePtr& body, const PoseKey& key, const BuildingPart* parts, const ShapePtr* held, size_t count)
{
	static_assert(BANIM_COUNT+2<=BuildingTask::MaxParts);
	if (sunLight.opacity<=0) return;
	if (casts.jobs && (casts.surface!=&surface || casts.size==casts.draws.size() ||
		casts.jobs==BuildingTaskLimit)) FlushBuildingCasts();
	const auto found=poses.entries.find(key);
	auto& cached=found==poses.entries.end() ? poses.Insert(key) : found->second;
	const int minutes=sunLight.ShadowMinutes();
	// Poll only the cache entry already visited by the original visible walk.
	// There is no async target pointer, cache scan or cross-thread cache write.
	if (PreparationWorkers() && buildingForward.publication &&
		buildingForward.publication==cached.publication &&
		buildingForward.light.lastFrame!=sunLight.lastFrame) {
		if (!BuildingForwardCurrent()) DiscardBuildingForward();
		else {
			BuildingForwardPreparation().TryConsume([&](const BuildingTask& input, BuildingProjection* result) noexcept {
				bool same=result && buildingForward.surface==reinterpret_cast<std::uintptr_t>(&surface) &&
					input.body==body && input.count==count && input.cast.frame==frame && !buildup &&
					(input.cast.minutes==minutes || input.cast.minutes==schedule.next) &&
					(!input.cast.depth.pixels || input.atlas==atlas);
				// Existing bounded attachment input, not another object traversal.
				for (size_t i=0; same && i<count; ++i)
					same=input.held[i]==held[i] && input.parts[i].x==parts[i].x && input.parts[i].y==parts[i].y;
				if (same) {
					std::swap(cached.future.projection,*result);
					cached.future.minutes=input.cast.minutes;
				}
				buildingForward.publication=0;
			});
		}
	}
	auto project=[&](bool warm) {
		const int clock=warm ? schedule.next : minutes;
		const int frames=buildup ? static_cast<const SHPStruct*>(image)->Get_Count()/2 : -1;
		FrameCost::Add(FrameCost::ShadowJobs);
		// Load the optional depth file before claiming a slot. Neither a failed
		// allocation nor a resource callback can leave an opened, empty batch.
		const BuildingCast source{Depth_For(type),clock,frame,frames};
		if (warm && PreparationWorkers() && TacticalMap && cached.publication && count<=BuildingTask::MaxParts &&
			BuildingForwardPreparation().Submit(PreparationWorkers(),[&](BuildingTask& input) noexcept {
				input.Set(source,atlas,body,{parts,count},held);
			})) {
			buildingForward={cached.publication,ECS::WorldLifetime(),sunLight,
				reinterpret_cast<std::uintptr_t>(TacticalMap),reinterpret_cast<std::uintptr_t>(NormalDrawer),
				reinterpret_cast<std::uintptr_t>(&surface),TacticalMap->TacPixelX,TacticalMap->TacPixelY,
				TacticalDimensions.Width,TacticalDimensions.Height,Options.DetailLevel,bool(Debug_Map),bool(DrawShapeShadows)};
			return true;
		}
		if (casts.surface==&surface && (casts.jobs || BuildingPreparation().Open())) {
			BuildingPreparation().Append().Set(source,atlas,body,{parts,count},held);
			const auto weight=unsigned(body->width*body->runs.size());
			if (!casts.jobs || weight>casts.weight) {
				casts.weight=weight;
				casts.largest=casts.jobs;
			}
			casts.targets[casts.jobs++]={&cached,warm};
			cached.pinned=true;
			if (!warm) cached.pending=true;
			return true;
		}
		FrameCost::Timer cost(warm ? FrameCost::ShadowWarm : FrameCost::ShadowProject);
		auto& pose=warm ? cached.future : static_cast<Pose&>(cached);
		pose.minutes=-1;
		if (!source.Project(pose.projection,*body,{parts,count})) return false;
		pose.minutes=clock;
		return true;
	};
	// Count distinct consecutive frames, not instances or repeated paints.
	if (!cached.stable || cached.lastFrame!=schedule.frame) {
		cached.stable=static_cast<long long>(cached.lastFrame)+1==schedule.frame ?
			(std::min)(cached.stable+1,3u) : 1u;
		cached.lastFrame=schedule.frame;
	}
	if (!cached.pending && cached.minutes!=minutes) {
		if (cached.future.minutes==minutes) {
			std::swap(static_cast<Pose&>(cached),cached.future);
		} else if (!project(false)) return;
	} else if (schedule.pose && !buildup && cached.stable>=3 && cached.future.minutes!=schedule.next) {
		schedule.pose=false;
		try { project(true); }
		catch (const std::bad_alloc&) { cached.future.minutes=-1; }
	}
	const int adjust=-4-TacticalMap->Z_Lepton_To_Pixel(height);
	if (casts.jobs) {
		cached.pinned=true;
		casts.draws[casts.size++]={&cached,point,adjust};
	} else {
		Blit_Shadow(surface,TacticalRect,point,adjust,cached.projection);
	}
}

static ShapePtr Frozen_Body(const BuildingTypeClass& type, const void* image, int frame, bool buildup)
{
	if (!sunLight.shadows || !NormalDrawer || !image || type.IsVoxel || type.NoShadow ||
		type.IsGate || type.IsInvisibleInGame || type.IsLaserFence || type.IsFirestormWall ||
		frame<0 || frame>=static_cast<const SHPStruct*>(image)->Get_Count()/2) return {};
	return Shape_For(image,frame,type.Width(),type.Height(false),buildup ? &type : nullptr);
}

bool Replaces_Frozen_Shadow(const BuildingTypeClass& type, const void* image, int frame, bool buildup)
{
	return bool(Frozen_Body(type,image,frame,buildup));
}

void Draw_Frozen_Shadow(const FoggedObjectClass& saved, Surface& surface, Point2D point)
{
	// A building can change owner, be destroyed or be replaced in the fog.
	// Read only the last observed frame and its recorded attachments.
	if (!saved.CanDraw || saved.RTTI!=RTTI_BUILDING || !saved.Records.Count()) return;
	const auto& head=saved.Records[0];
	if (!head.TypeClass || head.TypeClass->Fetch_RTTI()!=RTTI_BUILDINGTYPE) return;
	const auto& type=*static_cast<const BuildingTypeClass*>(head.TypeClass);
	const bool buildup=head.SurfaceState.Making();
	const void* image=Frozen_Base_Image(type,head.SurfaceState);
	const auto body=Frozen_Body(type,image,head.FrameNumber,buildup);
	if (!body) return;
	static thread_local PoseKey key;
	key.clear();
	key.emplace_back(buildup ? 0 : reinterpret_cast<std::uintptr_t>(image),head.FrameNumber,body->half,body->tip);
	key.emplace_back(reinterpret_cast<std::uintptr_t>(&type),buildup,0,0);
	std::array<BuildingPart,BANIM_COUNT> parts;
	std::array<ShapePtr,BANIM_COUNT> held;
	size_t count=0;
	for (int i=1; !buildup && i<saved.Records.Count() && i<=BANIM_COUNT; ++i) {
		const auto& record=saved.Records[i];
		if (!record.TypeClass || record.TypeClass->Fetch_RTTI()!=RTTI_ANIMTYPE) continue;
		const auto& anim=*static_cast<const AnimTypeClass*>(record.TypeClass);
		if (anim.DetailLevel>Options.DetailLevel || anim.Flat || anim.Tiled || anim.Translucent ||
			anim.Translucency || anim.Flamer || anim.Scorch || anim.IsMeteor || anim.IsFlamingGuy ||
			anim.IsVeins || (!anim.Shadow && (anim.UseNormalLight || anim.BloomEmission>0))) continue;
		const auto* art=static_cast<const SHPStruct*>(anim.Get_Image_Data());
		const int stage=record.FrameNumber, y=anim.YDrawOffset;
		if (!art || stage<0 || stage>=art->Get_Count()/(anim.Shadow ? 2 : 1) || y < -512 || y>512) continue;
		auto shape=Shape_For(art,stage,1,1);
		if (!shape || shape->left < -512 || shape->left+shape->width>512) continue;
		key.emplace_back(reinterpret_cast<std::uintptr_t>(art),stage,0,y);
		parts[count]={shape.get(),0,y};
		held[count++]=std::move(shape);
	}
	Project_Building_Shadow(type,surface,point,saved.Position.Z,image,head.FrameNumber,buildup,
		body,key,parts.data(),held.data(),count);
}

// Reuse the decoded body only, never the projected shadow, bib or animation.
// The opaque runs are sorted by scanline and then by increasing exclusive end.
bool Hits_Garrison_Art(const BuildingClass& b, const Point2D& point)
{
	if (b.IsFogged || !b.IsDown || Uses_Buildup(b) || b.Class->IsVoxel ||
		b.Class->IsInvisibleInGame || !b.Class->ImageData) return false;
	Point2D origin;
	TacticalMap->Coord_To_Pixel(b.Render_Coord(),origin);
	const int x=point.X-origin.X, y=point.Y-origin.Y;
	const auto* art=static_cast<const SHPStruct*>(static_cast<const void*>(b.Class->ImageData));
	if (unsigned(x+art->Get_Width()/2)>=unsigned(art->Get_Width()) ||
		unsigned(y+art->Get_Height()/2)>=unsigned(art->Get_Height())) return false;
	const auto body=Shape_For(art,b.Shape_Number(),b.Class->Width(),b.Class->Height(false));
	if (!body || unsigned(x-body->left)>=unsigned(body->width) ||
		y<body->tops[x-body->left] || y>body->bottoms[x-body->left]) return false;
	const auto& runs=body->runs;
	const auto hit=std::lower_bound(runs.begin(),runs.end(),x+1,[y](const auto& run,int end) {
		return run.y<y || (run.y==y && run.end<end);
	});
	return hit!=runs.end() && hit->y==y && hit->x<=x;
}

void Draw_Building_Shadow(const BuildingClass& b, Surface& surface, ECS::BuildingRenderOrigin* origin)
{
	if (!NormalDrawer || b.IsFogged || b.IsInLimbo ||
		Map[b.Center_Coord().As_Cell()].Is_Shrouded() || b.Visual_Character()!=VISUAL_NORMAL) return;
	const bool buildup=Uses_Buildup(b);
	const auto factory=buildup ? FactoryArt{} : Factory_Art(b);
	const void* image=buildup ? b.Get_Image_Data() : factory.body ? factory.body : b.Class->ImageData;
	const int frame=b.Shape_Number();
	const auto body=Body_For(b,image,frame);
	if (!body) return;
	const auto anchor=b.Render_Coord();
	const auto project=[](const Coord& position) { return TacticalMap->Coord_To_Pixel_Absolute(position); };
	const auto absolute=origin ? origin->Absolute(anchor,project) : project(anchor);
	const Point2D point=absolute-Point2D(TacticalMap->TacPixelX,TacticalMap->TacPixelY);
	static thread_local PoseKey key;
	key.clear();
	key.emplace_back(buildup ? 0 : reinterpret_cast<std::uintptr_t>(image),frame,body->half,body->tip);
	key.emplace_back(reinterpret_cast<std::uintptr_t>(b.Class),buildup,0,0);
	std::array<BuildingPart,BANIM_COUNT+2> parts;
	std::array<ShapePtr,BANIM_COUNT+2> held;
	size_t count=0;
	if (!buildup) {
		if (b.Mission==MISSION_UNLOAD) {
			const auto attach=[&](const ShapeSet* layer,int stage) {
				if (!layer || stage<0 || stage>=layer->Get_Count()/2) return;
				auto shape=Shape_For(layer,stage,1,1);
				if (!shape) return;
				key.emplace_back(reinterpret_cast<std::uintptr_t>(layer),stage,0,0);
				parts[count]={shape.get(),0,0};
				held[count++]=std::move(shape);
			};
			if (factory.under) attach(factory.under,b.HealthRatio<=Rule->ConditionYellow);
			if (b.Class->DoorAnim) attach(b.Class->DoorAnim,Factory_Door_Frame(b));
		}
		// The 21 fixed attachment slots are authoritative after load, capture,
		// replay seeks and replacement. Never scan the global animation list.
		for (int slot=0;slot<BANIM_COUNT;++slot) {
			auto* anim=b.Anims[slot];
			if (!anim || !Animated_Shadow_Caster(*anim)) continue;
			const void* art=anim->Get_Image_Data();
			const int stage=anim->Type->Start+anim->Animation.Fetch_Stage();
			if (!art || stage<0 || stage>=static_cast<const SHPStruct*>(art)->Get_Count()/(anim->Type->Shadow ? 2 : 1)) continue;
			Point2D at;
			TacticalMap->Coord_To_Pixel(anim->Render_Coord(),at);
			const int x=at.X-point.X, y=at.Y-point.Y+anim->Type->YDrawOffset;
			if (std::abs(x)>512 || std::abs(y)>512) continue;
			auto shape=Shape_For(art,stage,1,1);
			if (!shape || shape->left+x < -512 || shape->left+x+shape->width > 512) continue;
			key.emplace_back(reinterpret_cast<std::uintptr_t>(art),stage,x,y);
			parts[count]={shape.get(),x,y};
			held[count++]=std::move(shape);
			shadowPass[anim]={passId,b.Class,point.X+TacticalRect.X,point.Y+TacticalRect.Y};
		}
	}
	Project_Building_Shadow(*b.Class,surface,point,b.Get_Height(),image,frame,buildup,
		body,key,parts.data(),held.data(),count);
}
} // namespace YR::Display

YR::Display::WaterProfile YR::Display::Building_Profile(const BuildingTypeClass& type)
{
	auto profile = Foundation_Profile(type.Width(), type.Height(false), type.ZHeight);
	// Some yards leave a water apron inside the footprint. Bound the tip by
	// the normal body, never by the clipped draw or an animated crane.
	const auto* art = static_cast<const SHPStruct*>(type.ImageData);
	// MIX-backed SHPs are references even after Draw_Shape loads them.
	// GetFrameBounds resolves both forms, including before the first draw.
	if (!type.IsVoxel && art && art->Get_Count() > 0) {
		const Rect bounds = art->GetFrameBounds(0);
		const int bottom = bounds.Y + bounds.Height - art->Get_Height() / 2 - 1;
		if (bounds.Is_Valid() && bottom > 0 && bottom < profile.y) {
			profile.y = bottom;
			// Dock pilings can extend below the deck. Snap inward by at
			// most half a projected grid step, never out into open water.
			if (type.Naval && bottom >= 15)
				profile.y = (std::min)(bottom, (bottom + 7) / 15 * 15);
		}
	}
	return profile;
}
#endif
// FUNCTION: GAMEMD 0x0043CEA0
bool BuildingClass::Render(Rect & rect, bool forced, bool extras_only) const
{
	if (Debug_Map || !MainWindow || ((forced || IsToDisplay) && IsDown && !IsInLimbo)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Foreground extras do not repaint the body on TileSurface.
		if (!extras_only) {
			IsToDisplay = false;
		}
#else
		IsToDisplay = false;
#endif
		rect = Intersect(rect, TacticalRect);

		if (rect.Is_Overlapping(((BuildingClass *)this)->Get_Render_Rect() + TacticalRect.TopLeft)) {
			Point2D point;
#if defined(YR_X64_DX11)
			YR::Display::ProjectObject(*this, Render_Coord(), point);
#else
			TacticalMap->Coord_To_Pixel(Render_Coord(), point);
#endif
			if (rect.X > TacticalRect.X) {
				point.X += TacticalRect.X - rect.X;
			}

			if (rect.Y > TacticalRect.Y) {
				point.Y += TacticalRect.Y - rect.Y;
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			FrameCost::ReplayScope scope(FrameCost::BuildingReplay);
			FrameCost::Timer draw_cost(FrameCost::DrawBuildings, !extras_only || !IsFogged);
			if (!extras_only || !IsFogged) FrameCost::Add(FrameCost::BuildingDraws);
#endif
			if (extras_only) {
				if (!IsFogged) {
#if defined(YR_X64_DX11)
					YR::Display::SpriteBatchScope extras(LogicalSurface);
#endif
					((BuildingClass *)this)->Draw_Extras(point, rect);
#if defined(YR_X64_DX11)
					if (!YR::Display::ActorCurrent(this)) return true;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (Cash.Shown && (House == PlayerPtr || Session.MultiplayerObserver)) {
						const int age = Frame - Cash.Since;
						if (age >= 0 && age < 30) {
							wchar_t text[32];
							const bool gain = Cash.Shown > 0;
							const auto value = static_cast<long long>(Cash.Shown);
							swprintf_s(text, L"%lc$%lld", gain ? L'+' : L'-', gain ? value : -value);
							Point2D pos = point - Point2D(0, Class->ZHeight * 12 + 8 + age / 2);
							const auto color = DSurface::Build_Hicolor_Pixel(gain ? RGBClass(0, 255, 0) : RGBClass(255, 0, 0));
							Simple_Text_Print_Wide(text, LogicalSurface, &rect, &pos, color, 0, (TextPrintType)0x149, 1);
						}
					}
#endif
				}
			} else {
#if defined(YR_X64_DX11)
				YR::Display::WaterReflectionScope reflection(
					YR::Display::waterCamera.reflection > 0 && !IsFogged
						? YR::Display::Building_Profile(*Class).At(point.X + rect.X, point.Y + rect.Y)
						: YR::Display::WaterProfile{});
#endif
				Draw_It(point, rect);
			}
			return(true);
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0043D030
void BuildingClass::Editor_Draw_It(Point2D const & xdrawpoint, Rect const & xcliprect) const
{
	Cell cell = PositionCell;

	ShapeSet const * shapefile = (ShapeSet const *)Get_Image_Data();
	if (shapefile == NULL) return;

	if (Class->IsInvisibleInGame) return;

	if (Mission != MISSION_OPEN || Door.Is_Door_Closed()) {

		if (Mission == MISSION_UNLOAD) {
			if (Class->DeployingAnim != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                auto* product=Factory ? Factory->Get_Object() : nullptr;
                const auto* type=product ? product->Techno_Type_Class() : nullptr;
                if (type && Class->RoofDeployingAnim &&
                    GameExtensions::RuleViews::ThroughRoof(type,type->JumpJet || type->BalloonHover)) {
#else
                TechnoClass * object = Factory->Get_Object();
                if (object != NULL && object->Techno_Type_Class()->JumpJet) {
#endif
					shapefile = Class->RoofDeployingAnim;
				} else {
					shapefile = Class->DeployingAnim;
				}
			}
		}

		Point2D drawpoint = xdrawpoint;
		int shapeheight = shapefile->Get_Height();
		int height = drawpoint.Y - shapeheight / 2;

		Rect cliprect = xcliprect;
		if (cliprect.Height > height) {
			cliprect.Height = height;
		}

		if (cliprect.Height > 0) {
			Techno_Draw_Object(shapefile, Shape_Number(), drawpoint, cliprect, DIR_N, 256, -2 - TacticalMap->Z_Lepton_To_Pixel(Height), ZGRAD_90DEG, false, Map[cell].Brightness, 0, 0, 0, Point2D(0, 0), SHAPE_NORMAL);
		}

		cliprect = xcliprect;
		Point2D xy = drawpoint;
		cliprect.Y += height;
		cliprect.Height = shapeheight;
		xy.Y -= height;
		if (cliprect.Y + cliprect.Height > xcliprect.Y + xcliprect.Height) {
			cliprect.Height = xcliprect.Y + xcliprect.Height - cliprect.Y;
		}
		if (cliprect.Y < xcliprect.Y) {
			cliprect.Height += cliprect.Y - xcliprect.Y;
			xy.Y += cliprect.Y - xcliprect.Y;
			cliprect.Y = xcliprect.Y;
		}

		if (cliprect.Height > 0) {
			Techno_Draw_Object(shapefile, Shape_Number(), xy, cliprect, DIR_N, 256, -TacticalMap->Z_Lepton_To_Pixel(Height), ZGRAD_GROUND, false, Map[cell].Brightness, 0, 0, 0, Point2D(0, 0), SHAPE_NORMAL);
		}
	}
}

// FUNCTION: GAMEMD 0x0043D290
void BuildingClass::Draw_It(Point2D const &drawpoint, Rect const &cliprect) const
{
	Cell cell = PositionCell;
	ShapeSet const *shapefile = (ShapeSet const *)Get_Image_Data();
#if defined(YR_ZEP_BENCHMARK)
	ZepBenchmark::BuildingImage(*this, shapefile);
#endif
	if (shapefile == NULL)
		return;

	BuildingClass const *building = As_Building(this);
	if (building != NULL && building->BState == BSTATE_CONSTRUCTION && building->Mission == MISSION_DECONSTRUCTION) {
		for (int i = 0; i < BANIM_COUNT; i++) {
			if (Anims[i] != NULL) {
				Anims[i]->Invisible = true;
			}
		}
	}
	if (Class->IsInvisibleInGame)
		return;

	Point2D zdrawpoint(198, 446);
	int zadjust = Class->NormalZAdjust;
#if defined(YR_X64_DX11)
	YR::Display::SeasonalScope season(this);
	const auto factory=YR::Display::Factory_Art(*this);
	const bool air_product=factory.roof;
#else
	bool air_product = false;
	if (Mission == MISSION_UNLOAD) {
		TechnoClass *product = FUN_0065AD40(0);
		if (product != NULL &&
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			GameExtensions::RuleViews::ThroughRoof(product->Techno_Type_Class(),
				product->Techno_Type_Class()->JumpJet || product->Techno_Type_Class()->BalloonHover)
#else
			(product->Techno_Type_Class()->JumpJet || product->Techno_Type_Class()->BalloonHover)
#endif
		) {
			air_product = true;
		}
	}

#endif
	const WORD tint = Extras_Tint();
#if defined(YR_X64_DX11)
	if (!YR::Display::ActorCurrent(this)) return;
#endif

#if defined(YR_X64_DX11)
	const auto surface = YR::Display::Building_Surface(*this);
	if (surface.Gate()) {
#else
	if (Mission == MISSION_OPEN && (Door.Is_Door_Opening() || Door.Is_Door_Closing() || Door.Is_Door_Open())) {
#endif
#if defined(YR_X64_DX11)
		const auto* gate_shape = shapefile;
		const int shapenum = YR::Display::Gate_Frame(*this);
#elif defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int stages = Class->GateStages;
		const YR::ECS::BuildingDoorFrame door{stages, int(Door.Percent_Complete() * stages),
			Door.Is_Door_Closing(), Door.Is_Door_Closed()};
		const auto* gate_shape = static_cast<const ShapeSet*>(Get_Image_Data());
		const int shapenum = door.Number(Door.Is_Door_Open(), HealthRatio <= Rule->ConditionYellow ? stages + 1 : 0);
#else
		int shapenum = (int)(Door.Percent_Complete() * Class->GateStages);
		if (Door.Is_Door_Closing())
			shapenum = Class->GateStages - shapenum;
		if (Door.Is_Door_Closed())
			shapenum = 0;
		if (Door.Is_Door_Open())
			shapenum = Class->GateStages - 1;
		if (shapenum >= Class->GateStages)
			shapenum = Class->GateStages - 1;
		if (shapenum < 0)
			shapenum = 0;
		ShapeSet const *gate_shape = (ShapeSet const *)Get_Image_Data();
		shapenum += (HealthRatio <= Rule->ConditionYellow ? Class->GateStages + 1 : 0);
#endif
		Techno_Draw_Object(gate_shape, shapenum, drawpoint, cliprect, DIR_N, 256,
		                   zadjust - TacticalMap->Z_Lepton_To_Pixel(Height), ZGRAD_90DEG, true, Map[cell].Brightness, tint);
		return;
	}

#if defined(YR_X64_DX11)
	if (factory.body) {
		shapefile=factory.body;
		zadjust=air_product ? -40 : -20;
	}
#else
	if (Mission == MISSION_UNLOAD &&
	    ((air_product && Class->RoofDeployingAnim != NULL) || (!air_product && Class->DeployingAnim != NULL))) {
		if (air_product) {
			shapefile = Class->RoofDeployingAnim;
			zadjust = -40;
		} else {
			shapefile = Class->DeployingAnim;
			zadjust = -20;
		}
	}

#endif
#if defined(YR_X64_DX11)
	const auto* zshapefile = YR::Display::Building_Depth_Shape(*Class, zdrawpoint, surface.Shifted());
#else
	MissionType mission = Mission;
	bool adjustDepth=mission != MISSION_CONSTRUCTION && mission != MISSION_DECONSTRUCTION;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!adjustDepth) if (const auto* b=GameExtensions::RuleViews::BuildingPolicy(Class)) adjustDepth=b->depth;
#endif
	if (adjustDepth) {
		zdrawpoint += Class->ZShapePointMove;
	}
	Point2D zsizeoffset(Class->Width() * CELL_LEPTON - CELL_LEPTON, Class->Height(false) * CELL_LEPTON - CELL_LEPTON);
	zdrawpoint -= TacticalMap->Coord_To_Pixel_Absolute(zsizeoffset);
	ShapeSet const *zshapefile = (ShapeSet const *)BuildingTypeClass::BuildingZShape;
	if (Class->Width() >= 8)
		zshapefile = NULL;
#endif

	if (cliprect.Height > 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Draw calls can invoke extensions. Do not carry this frame across
		// the body submission into the separately sampled bib.
		const int shapenum = YR::ECS::BuildingFrame::Body(Shape_Number(), shapefile->Get_Count());
#else
		int shapenum = Shape_Number() < shapefile->Get_Count() / 2 ? Shape_Number() : shapefile->Get_Count() / 2;
#endif
		Techno_Draw_Object(shapefile, shapenum, drawpoint, cliprect, DIR_N, 256,
		                   zadjust - TacticalMap->Z_Lepton_To_Pixel(Height), ZGRAD_90DEG, true,
		                   Map[cell].Brightness + Class->ExtraLight, tint, zshapefile, 0, zdrawpoint);
#if defined(YR_X64_DX11)
		if (!YR::Display::ActorCurrent(this)) return;
#endif
	}
	if (Class->BibShape != NULL && BState != BSTATE_CONSTRUCTION
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// The animation can briefly leave CONSTRUCTION before the building opens.
		&& ActuallyPlacedOnMap
#endif
	) {
		Techno_Draw_Object(Class->BibShape, Shape_Number(), drawpoint, cliprect, DIR_N, 256,
		                   -1 - TacticalMap->Z_Lepton_To_Pixel(Height), ZGRAD_GROUND, true,
		                   Map[cell].Brightness + Class->ExtraLight, tint);
#if defined(YR_X64_DX11)
		if (!YR::Display::ActorCurrent(this)) return;
#endif
	}
	if (Mission == MISSION_UNLOAD &&
	    ((air_product && Class->UnderRoofDoorAnim != NULL) || (!air_product && Class->UnderDoorAnim != NULL))) {
		if (air_product) {
			Techno_Draw_Object(Class->UnderRoofDoorAnim, HealthRatio <= Rule->ConditionYellow, drawpoint, cliprect, DIR_N,
			                   256, -TacticalMap->Z_Lepton_To_Pixel(Height), ZGRAD_GROUND, true,
			                   Map[cell].Brightness + Class->ExtraLight, tint);
		} else {
			Techno_Draw_Object(Class->UnderDoorAnim, HealthRatio <= Rule->ConditionYellow, drawpoint, cliprect, DIR_N, 256,
			                   -TacticalMap->Z_Lepton_To_Pixel(Height), ZGRAD_GROUND, true,
			                   Map[cell].Brightness + Class->ExtraLight, tint);
		}
	}
}

#include "voxfacing.h"

unsigned short BuildingClass::Extras_Tint() const
{
	WORD tint = 0;
	if (Targeting_Airstrike() != NULL) {
		int index=Rule->LaserTargetColor;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (unsigned(index)>=16) index=0;
		const auto* incoming=Targeting_Airstrike();
		if (incoming->Owner)
			index=GameExtensions::Battle::Special::Color(*incoming->Owner,9,index,this);
#if defined(YR_X64_DX11)
		if (!YR::Display::ActorCurrent(this)) return 0;
#endif
#endif
		BYTE red = Rule->ColorAdd[index].Get_Red();
		BYTE green = Rule->ColorAdd[index].Get_Green();
		BYTE blue = Rule->ColorAdd[index].Get_Blue();
		switch (DSurface::Get_Primary_Color_Mode()) {
		case 2:
			tint = (((red << 6) | green) << 5) | blue;
		case 1:
			tint |= (((green >> 1) | (red << 5)) << 6) | blue;
		default:
			tint |= (((green >> 1) | (red << 5)) << 5) | blue;
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (IsIronCurtained()) tint |= YR::View::ProtectionTint(*this);
#else
	if (IsIronCurtained() && ForceShielded == 1) {
		BYTE red = Rule->ColorAdd[Rule->ForceShieldColor].Get_Red();
		BYTE green = Rule->ColorAdd[Rule->ForceShieldColor].Get_Green();
		BYTE blue = Rule->ColorAdd[Rule->ForceShieldColor].Get_Blue();
		switch (DSurface::Get_Primary_Color_Mode()) {
		case 2:
			tint |= (((red << 6) | green) << 5) | blue;
		case 1:
			tint |= (((green >> 1) | (red << 5)) << 6) | blue;
		default:
			tint |= (((green >> 1) | (red << 5)) << 5) | blue;
		}
	}
#endif
	if (Map[Center_Coord().As_Cell()].Is_Shrouded()) tint = 0;
	return tint;
}

// FUNCTION: GAMEMD 0x0043DA80
void BuildingClass::Draw_Extras(Point2D & xy, Rect & rect)
{
	Cell cell = PositionCell;

	// Draw a vehicle exiting through the factory door opening.
	if (Mission == MISSION_UNLOAD
		&& (Door.Is_Door_Opening() || Door.Is_Door_Open()
			|| Door.Is_Door_Closed() || Door.Is_Door_Closing())
		&& IsTethered) {

		for (int index = 0; index < RadioLinkCount(); index++) {
			TechnoClass * techno = FUN_0065AD40(index);
			if (techno != NULL && !techno->IsInLimbo
				&& techno->RTTI != RTTI_BUILDING) {
				Coord coord = techno->Destination_Coord();
				coord.Z = techno->PositionCoord.Z;
				if (!MainWindow || Debug_Map || !Scen->Special.IsFogOfWar
					|| (!Map.Is_Fogged(techno->PositionCoord)
						&& !Map.Is_Fogged(coord))) {
					Point2D point;
					TacticalMap->Coord_To_Pixel(techno->Render_Coord(), point);
					techno->Draw_It(point, rect);
#if defined(YR_X64_DX11)
					// The child has its own registration while exiting the
					// factory. A callback can also retire the factory.
					if (!YR::Display::ActorCurrent(this)) return;
#endif
				}
			}
		}
	}

	const WORD tint = Extras_Tint();
#if defined(YR_X64_DX11)
	if (!YR::Display::ActorCurrent(this)) return;
#endif

	// Draw the factory door animation.
	if (Mission == MISSION_UNLOAD && Class->DoorAnim != NULL) {
		if (Door.Is_Door_Closed() || Door.Is_Door_Opening()
			|| Door.Is_Door_Closing() || Door.Is_Door_Open()) {

#if defined(YR_X64_DX11)
			const int shapenum=YR::Display::Factory_Door_Frame(*this);
#else
			int shapenum = (int)(Door.Percent_Complete() * Class->DoorStages);
			if (Door.Is_Door_Closing()) {
				shapenum = Class->DoorStages - shapenum;
			}
			if (Door.Is_Door_Closed()) {
				shapenum = 0;
			}
			if (shapenum >= Class->DoorStages) {
				shapenum = Class->DoorStages - 1;
			}
			if (shapenum < 0) {
				shapenum = 0;
			}

			if (HealthRatio <= Rule->ConditionYellow && Class->IsDamagedDoor) {
				shapenum += Class->DoorStages;
			}

#endif
			int zadjust = -5 - Tactical::Z_Lepton_To_Pixel(Height);
			Techno_Draw_Object(Class->DoorAnim, shapenum, xy, rect, DIR_N,
				256, zadjust, ZGRAD_GROUND, false, Map[cell].Brightness);

#if defined(YR_X64_DX11)
			if (!YR::Display::ActorCurrent(this)) return;
#endif
			if (Door.Is_Door_Closing() && shapenum == 0) {
				IsToDisplay = true;
			}
		}
	}

#if defined(YR_X64_DX11)
	Draw_Voxel_Turret(xy, rect, tint, nullptr);
}

// Freeze only the turret pass. Drawing all extras here would run factory,
// door and animation side effects and would miss off-camera buildings.
void BuildingClass::Draw_Voxel_Turret(Point2D xy, const Rect& rect, unsigned short tint, YR::Display::FrozenTurret* capture)
{
	if (!Class->IsTurretAnimAVoxel && !Class->IsBarrelAnimAVoxel) return;
	using YR::ECS::BuildingTurretPose;
	const auto& make = Class->Anims[BSTATE_CONSTRUCTION];
	if (!BuildingTurretPose::Visible(CurrentMission == MISSION_CONSTRUCTION || MissionQueue == MISSION_CONSTRUCTION,
		CurrentMission == MISSION_DECONSTRUCTION, Class->IsTurretAnimAVoxel && Class->IsArtillary,
		make.Start + make.Count - 1, [this] { return Animation.Fetch_Stage(); })) return;
	const Cell cell = PositionCell;
#ifdef YR_UNIT_GLB
	auto* mesh=YR::Glb::Find(Class);
	const auto action=YR::Glb::Action::At(Frame,LastFireBulletFrame);
	const auto drawMesh=[&](Point2D point,const Matrix3D& pose,const Matrix3D* barrel) {
		const int light=Map[cell].Brightness;
		if (capture) {
			if (capture->parts.size()>=2) return;
			const auto& img=YR::Glb::Rigid(*mesh,pose,TurretAnimFrame,barrel,false,true,-1,action).image;
			const Rect bounds(point.X+img.x,point.Y+img.y,img.w,img.h);
			const int z=Get_Z_Adjust(), level=Apparent_Brightness(light);
			if (img.w>0 && img.w<=VOXEL_BITMAP_WIDTH && img.h>0 && img.h<=VOXEL_BITMAP_HEIGHT &&
				bounds.X>=-32768 && bounds.X<=32767 && bounds.Y>=-32768 && bounds.Y<=32767 &&
				z>=-32768 && z<=32767 && level>=0 && level<=65535)
				capture->parts.push_back({bounds,z,level,tint,img.pixels});
			return;
		}
		YR::Glb::RigidScope draw(this,*mesh);
		draw.barrel=barrel;
		draw.action=action;
		this->Draw_Voxel(Class->IsTurretAnimAVoxel ? Class->AuxVoxel : Class->AuxVoxel2,
			TurretAnimFrame,-1,nullptr,rect,point,pose,light,tint,SHAPE_NORMAL);
	};
#endif
	const auto Draw_Voxel = [&](const VoxelDataStruct& data, int frame, int key, VoxelIndexClass* index,
		const Rect& clip, Point2D point, const Matrix3D& matrix, int light, unsigned short color, ShapeFlags_Type flags) {
		if (capture) capture->Capture(*this, data, frame, point, matrix, light, color);
		else this->Draw_Voxel(data, frame, key, index, clip, point, matrix, light, color, flags);
	};
#endif
	if (Class->IsTurretAnimAVoxel) {
#if defined(YR_X64_DX11)
		{
			const auto heading = PrimaryFacing.Current();
			const BuildingTurretPose pose{int(heading.As_Dir32()), TurretAnimFrame, bool(UseVoxelCache)};
			const auto* motion = Class->AuxVoxel.MotLib;
			const int turret_frame = pose.Frame(motion ? motion->Get_Frame_Count() : 0);
			int key = pose.Key(turret_frame);
#else
		bool construction = false;
		if ((CurrentMission == MISSION_CONSTRUCTION
				|| MissionQueue == MISSION_CONSTRUCTION)
			&& Animation.Fetch_Stage()
				< Class->Anims[BSTATE_CONSTRUCTION].Count
					+ Class->Anims[BSTATE_CONSTRUCTION].Start - 1) {
			construction = true;
		}

		if ((CurrentMission != MISSION_DECONSTRUCTION
				|| Animation.Fetch_Stage() <= 0)
			&& !construction || Class->IsArtillary) {

			int key;
			int barrel_key;
			if (UseVoxelCache) {
				key = PrimaryFacing.Current().As_Dir32();
				barrel_key = PrimaryFacing.Current().As_Dir32();
			} else {
				key = -1;
				barrel_key = -1;
			}
			int turret_frame = 0;
			int barrel_frame = 0;
			if (Class->AuxVoxel.MotLib != NULL && Class->AuxVoxel.MotLib->Get_Frame_Count()) {
				turret_frame =
					TurretAnimFrame % Class->AuxVoxel.MotLib->Get_Frame_Count();
			}
			if (Class->AuxVoxel2.MotLib != NULL && Class->AuxVoxel2.MotLib->Get_Frame_Count()) {
				barrel_frame =
					TurretAnimFrame % Class->AuxVoxel2.MotLib->Get_Frame_Count();
			}
			key |= (turret_frame & 0xFF) << 16;
			barrel_key |= (barrel_frame & 0xFF) << 16;
#endif
			Matrix3D matrix;
			matrix.Make_Identity();

			if (Class->AuxVoxel.VoxLib != NULL
#ifdef YR_UNIT_GLB
				|| mesh
#endif
			) {
#if defined(YR_X64_DX11)
				matrix.Rotate_Z(heading.As_Radian32());
#else
				matrix.Rotate_Z(PrimaryFacing.Current().As_Radian32());
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				GameExtensions::Battle::Pivot(matrix,*this,Class->TurretOffset,.125f,5);
#if defined(YR_X64_DX11)
				if (!capture && !YR::Display::ActorCurrent(this)) return;
#endif
#else
				matrix.Translate_X(Class->TurretOffset / 8);
#endif

				Matrix3D barrel_matrix;
				barrel_matrix = matrix;
				Vector3 vec2 = matrix.Get_Translation();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// Neither part can cache a callback-dependent translation.
				if ((Class->TurretOffset || vec2.X || vec2.Y || vec2.Z) && GameExtensions::Battle::Enabled(YR_B_PIVOT))
					key = -1;
#endif
				barrel_matrix.Translate(-vec2);
				if (TurretRecoil.State != 0
#ifdef YR_UNIT_GLB
					&& !(mesh && mesh->model.parts[0].Firing(action))
#endif
				) {
					matrix.Translate_X(-TurretRecoil.TravelSoFar);
					key = -1;
				}
				if (BarrelRecoil.State != 0
#ifdef YR_UNIT_GLB
					&& !(mesh && mesh->model.parts[1].Firing(action))
#endif
				) {
					barrel_matrix.Translate_X(-BarrelRecoil.TravelSoFar);
					key = -1;
				}
#if defined(YR_X64_DX11)
				// A paired barrel uses frame zero, independently of the turret
				// clip. A pivot or recoil invalidates both cached transforms.
				const auto pitch = BarrelPitch.Current();
				const int pairedKey = key < 0 ? -1 : pose.Key(0, int(pitch.As_Dir32()));
				barrel_matrix.Rotate_Y(-pitch.As_Radian32());
#else
				const int pairedKey = key;
				barrel_matrix.Rotate_Y(-(BarrelPitch.Current().As_Radian32()));
#endif
				barrel_matrix.Translate(vec2);

				Point2D drawpoint = xy + Point2D(
					Class->AnimData[BANIM_TURRET].Location.X,
					Class->AnimData[BANIM_TURRET].Location.Y);

#ifdef YR_UNIT_GLB
				if (mesh) {
					const auto view=Get_Isometric_View_Matrix();
					const auto gun=view*barrel_matrix;
					drawMesh(drawpoint,view*matrix,&gun);
					return;
				}
#endif
				VoxelDataStruct * voxl;
#if defined(YR_X64_DX11)
				const bool draw_barrel = BuildingTurretPose::BarrelAhead(PrimaryFacing.Current().As_Dir4());
#else
				bool draw_barrel = Is_Barrel_Ahead(PrimaryFacing);
#endif
				if (!draw_barrel) {
					voxl = &Class->AuxVoxel2;
					if (voxl->VoxLib != NULL && voxl->MotLib != NULL) {
						Draw_Voxel(Class->AuxVoxel2, 0, pairedKey,
							&Class->AuxVoxel2Index, rect, drawpoint,
							Get_Isometric_View_Matrix() * barrel_matrix,
							Map[cell].Brightness, tint, SHAPE_NORMAL);
#if defined(YR_X64_DX11)
						if (!capture && !YR::Display::ActorCurrent(this)) return;
#endif
					}
				}

				Draw_Voxel(Class->AuxVoxel, turret_frame, key,
					&Class->AuxVoxelIndex, rect, drawpoint,
					Get_Isometric_View_Matrix() * matrix,
					Map[cell].Brightness, tint, SHAPE_NORMAL);

				if (draw_barrel) {
#if defined(YR_X64_DX11)
					if (!capture && !YR::Display::ActorCurrent(this)) return;
#endif
					voxl = &Class->AuxVoxel2;
					if (voxl->VoxLib != NULL && voxl->MotLib != NULL) {
						Draw_Voxel(Class->AuxVoxel2, 0, pairedKey,
							&Class->AuxVoxel2Index, rect, drawpoint,
							Get_Isometric_View_Matrix() * barrel_matrix,
							Map[cell].Brightness, tint, SHAPE_NORMAL);
					}
				}

			} else if (Class->AuxVoxel2.VoxLib != NULL
				&& Class->AuxVoxel2.MotLib != NULL) {
				Vector3 vec2 = matrix.Get_Translation();
				matrix.Translate(-vec2);
#if defined(YR_X64_DX11)
				const auto pitch = BarrelPitch.Current();
				const int barrel_frame = pose.Frame(Class->AuxVoxel2.MotLib->Get_Frame_Count());
				const int barrel_key = pose.Key(barrel_frame, int(pitch.As_Dir32()));
				matrix.Rotate_Z(heading.As_Radian32());
				matrix.Rotate_Y(-pitch.As_Radian32());
#else
				matrix.Rotate_Z(PrimaryFacing.Current().As_Radian32());
				matrix.Rotate_Y(-(BarrelPitch.Current().As_Radian32()));
#endif
				matrix.Translate(vec2);
				Draw_Voxel(Class->AuxVoxel2, barrel_frame, barrel_key,
					&Class->AuxVoxel2Index, rect,
					xy + Point2D(Class->AnimData[BANIM_TURRET].Location.X,
						Class->AnimData[BANIM_TURRET].Location.Y),
					Get_Isometric_View_Matrix() * matrix,
					Map[cell].Brightness, tint, SHAPE_NORMAL);
			}
		}

	} else if (Class->IsBarrelAnimAVoxel) {
#if defined(YR_X64_DX11)
		{
#else
		bool construction = false;
		if ((CurrentMission == MISSION_CONSTRUCTION
				|| MissionQueue == MISSION_CONSTRUCTION)
			&& Animation.Fetch_Stage()
				< Class->Anims[BSTATE_CONSTRUCTION].Count
					+ Class->Anims[BSTATE_CONSTRUCTION].Start - 1) {
			construction = true;
		}

		if ((CurrentMission != MISSION_DECONSTRUCTION
				|| Animation.Fetch_Stage() <= 0)
			&& !construction) {

			static int _dir_adjust = 28;
#endif
			static bool _make_visible = true;

			Matrix3D matrix;
#ifdef YR_UNIT_GLB
			if (mesh) {
				// Model3D.Scale was applied at import. Native VXL barrel scale
				// can be zero here, and is also used by the simulation muzzle.
				// Preserve all three pivot offsets without changing that scale.
				matrix.Make_Identity();
				const auto shift=[&](const Point3D& p) {
					matrix.Translate_X(p.X);
					matrix.Translate_Y(p.Y);
					matrix.Translate_Z(p.Z);
				};
				shift(Class->VoxelBarrelOffsetToBuildingPivotPoint);
				matrix.Rotate_Z(PrimaryFacing.Current().As_Radian32());
				shift(Class->VoxelBarrelOffsetToRotatePivotPoint);
				matrix.Rotate_Y(-BarrelPitch.Current().As_Radian32());
				shift(Class->VoxelBarrelOffsetToPitchPivotPoint);
			} else
#endif
			matrix=Get_Barrel_Matrix();

#if defined(YR_X64_DX11)
			const bool in_front = BuildingTurretPose::MixedBarrelAhead(PrimaryFacing.Current().As_Dir32());
#else
			int dir = (_dir_adjust + PrimaryFacing.Current().As_Dir32())
				% (FACING_COUNT * 4);
			bool in_front = (dir <= 16);
#endif
			AnimClass * anim = Anims[BANIM_TURRET];
#if defined(YR_X64_DX11)
			if (capture) anim = nullptr; // The SHP turret is already in Records.
#endif

			if (in_front) {
				if (anim != NULL) {
					if (_make_visible) {
						anim->Make_Visible();
					}
					anim->Render(TacticalRect, true, false);
					anim->Make_Invisible();
#if defined(YR_X64_DX11)
					if (!YR::Display::ActorCurrent(this)) return;
#endif
				}
			}

#ifdef YR_UNIT_GLB
			if (mesh) {
				const auto& loc=Class->AnimData[BANIM_TURRET].Location;
				drawMesh(xy+Point2D(loc.X,loc.Y),Get_Isometric_View_Matrix()*matrix,nullptr);
			} else
#endif
			Draw_Voxel(Class->AuxVoxel2, 0, -1, &Class->VoxelIndex, rect,
				xy + Point2D(Class->AnimData[BANIM_TURRET].Location.X,
					Class->AnimData[BANIM_TURRET].Location.Y),
				Get_Isometric_View_Matrix() * matrix,
				Map[cell].Brightness, tint, SHAPE_NORMAL);

			if (!in_front) {
#if defined(YR_X64_DX11)
				if (!capture && !YR::Display::ActorCurrent(this)) return;
#endif
				if (anim != NULL) {
					if (_make_visible) {
						anim->Make_Visible();
					}
					anim->Render(TacticalRect, true, false);
					anim->Make_Invisible();
				}
			}
		}
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool BuildingStatus::Selected_Funds(const BuildingClass &site, int &amount)
{
	if (!site.IsSelected || !site.House || !site.Class) return false;
	const auto &type = *site.Class;
	// Refineries can credit income directly without any storage capacity.
	if (type.Capacity <= 0 && !(Session.MultiplayerObserver &&
		(type.IsRefinery || (type.ResourceGatherer && type.ResourceDestination)))) return false;
	if (!Session.MultiplayerObserver && !(PlayerPtr && (site.SpiedBy & PlayerPtr->Spy_Mask()))) return false;
	amount = site.House->Available_Money();
	return true;
}

const TechnoClass* AresUI::Selected_Product(const BuildingClass& building)
{
	if (!building.Class || !building.House) return nullptr;
	if (auto* local = GameExtensions::LineJob::Progress(building, 0)) return local->Get_Object();
	if (GameExtensions::Lines::Independent(building)) return nullptr;
	const auto kind = building.Class->ToBuild;
	if (kind == RTTI_NONE) return nullptr;
	auto* owner = building.House;
	const bool naval = building.Class->Naval;
	// A parallel AI order belongs to this building. Only a shared queue
	// may be displayed at another factory of the same production kind.
	if (building.Factory && building.Factory->Get_Object()) return building.Factory->Get_Object();
	if (!owner->Is_Human_Player() && Rule) {
		auto** shared = owner->AI_Production_Slot(kind, naval);
		if (shared && *shared && (*shared)->Get_Object()) return (*shared)->Get_Object();
	}
	auto* order = owner->Fetch_Factory(kind, naval, 0);
	if (order && order->Get_Object()) return order->Get_Object();
	if (kind == RTTI_BUILDINGTYPE || kind == RTTI_BUILDING) {
		auto* defense = owner->Fetch_Factory(kind, naval, 5);
		if (defense) return defense->Get_Object();
	}
	return nullptr;
}

template<class Place>
static bool Draw_Production_Cameo(const TechnoClass& product, const Point2D& at, const Rect& clip, Place&& place)
{
	auto* type = product.Techno_Type_Class();
	if (!type) return false;
	// The observed product carries its owner's veterancy. PlayerPtr is the viewer.
	const bool veteran = product.Veterancy.Is_Veteran() || product.Veterancy.Is_Elite();
	const auto icon=GameExtensions::Battle::Cameo::Resolve(type->Icon.Image(veteran),
		static_cast<const ShapeSet*>(veteran && type->AltCameoData ? type->AltCameoData : type->CameoData),
		PlayerPtr,type->Fetch_RTTI(),type->Fetch_Heap_ID());
	// A cameo provider is the last external callback before painting. An
	// invalidated tip must suppress the text fallback as well.
	if (!place()) return true;
	if (auto* image = icon.picture) {
		const Rect source = image->Get_Rect();
		const Rect dest(at.X - source.Width / 2, at.Y - source.Height / 2, source.Width, source.Height);
		return LogicalSurface->Blit_From(clip, dest, *image, source, source, false, true);
	}
	auto* shape = icon.shape;
	if (!shape) return false;
	auto* drawer = AresUI::Palette(type->Icon.palette, CameoDrawer);
	if (!drawer) return false;
	Draw_Shape(*LogicalSurface, *drawer, shape, icon.frame, at, clip, ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL));
	return true;
}
#endif

// FUNCTION: GAMEMD 0x0043E7B0
void BuildingClass::DrawInfoTipAndSpiedSelection(Point2D * location, Rect * rect) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!IsSelected || !House || !Class) return;
#if defined(YR_X64_DX11)
	using YR::ECS::BuildingTip;
	const auto viewer = YR::Display::CurrentBattleView();
	const auto subject = YR::ECS::ForegroundSubject::Capture(viewer, YR::Display::displayLayerRevision, *this);
	const int type = Class->HeapID;
	const auto access = [&]() {
		const bool spied = PlayerPtr && (SpiedBy & PlayerPtr->Spy_Mask());
		return YR::ECS::SelectBuildingTip(IsSelected, IsDown,
			YR::ECS::HiddenBuilding(IsFogged, Scen && Scen->Special.IsFogOfWar, viewer),
			viewer.observer, spied, !viewer.observer && !spied && PlayerPtr && House->Is_Ally(PlayerPtr));
	};
	const auto tip = access();
	if (tip == BuildingTip::None) return;
	const auto current = [&]() {
		return YR::Display::ActorCurrent(this) &&
			subject.Current(YR::Display::CurrentBattleView(), YR::Display::displayLayerRevision, *this) &&
			House && Class && Class->HeapID == type && access() == tip;
	};
	const auto place = [&]() {
		if (!current()) return false;
		// Always start at the current center. A failed cameo can fall back
		// to text without accumulating the height offset a second time.
		*rect = TacticalRect;
		return YR::Display::ProjectObject(*this, Center_Coord(), *location) &&
			YR::ECS::BuildingTipY(location->Y, ISO_TILE_PIXEL_H, Class->Height(false), Class->ZHeight);
	};
	if (tip == BuildingTip::Allied) {
		if (place()) Draw_Text_Overlay(Point2D(location->X - 10, location->Y + 10), *location, *rect);
		return;
	}
#else
	if (!Session.MultiplayerObserver && !(PlayerPtr && (SpiedBy & PlayerPtr->Spy_Mask()))) {
		if (PlayerPtr && House->Is_Ally(PlayerPtr))
			Draw_Text_Overlay(Point2D(location->X - 10, location->Y + 10), *location, *rect);
		return;
	}
	const auto place = [] { return true; };
#endif
	const int view=GameExtensions::Client::Intel(Session.MultiplayerObserver!=0,Class->Name());
	if (view==YR_INTEL_HIDE) return;
#if defined(YR_X64_DX11)
	if (view != YR_INTEL_TEXT && !current()) return;
#endif
	if (view!=YR_INTEL_TEXT) {
		if (auto* product=AresUI::Selected_Product(*this); product && Draw_Production_Cameo(*product,*location,*rect,place))
			return;
	}
	if (!place()) return;
	wchar_t text[128]{};
	int funds;
	if (Class->Intelligence.Fake) {
		if (auto *label = StringTable::LoadString("TXT_FAKE", nullptr, __FILE__, __LINE__))
			wcsncpy_s(text, label, _TRUNCATE);
	} else if (Class->Power > 0) {
		if (auto *format = StringTable::LoadString("TXT_POWER_DRAIN2", nullptr, __FILE__, __LINE__))
			_snwprintf_s(text, _TRUNCATE, format, House->Power_Output(), House->Power_Drain());
	} else if (BuildingStatus::Selected_Funds(*this, funds)) {
		if (auto *format = StringTable::LoadString("TXT_MONEY_FORMAT_1", nullptr, __FILE__, __LINE__))
			_snwprintf_s(text, _TRUNCATE, format, funds);
		if (!*text) _snwprintf_s(text, _TRUNCATE, L"$%d", funds);
	}
	if (*text) {
		const int color = DSurface::Build_Hicolor_Pixel(House->RemapColorRGB);
		const auto box = Drawing_GetTextDimensions(text, *location + rect->Top_Left(), 0x149, 4, 2);
		LogicalSurface->Fill_Rect(Intersect(box, *rect), 0);
		LogicalSurface->Draw_Rect(*rect, box, color);
		Simple_Text_Print_Wide(text, LogicalSurface, rect, location, color, 0, (TextPrintType)0x149, 1);
	}
#else
	Cell cell = PositionCell;

	if (IsSelected) {
		if (House->Is_Ally(PlayerPtr) || (SpiedBy & (1 << PlayerPtr->Class->House))) {
			Point2D point = Point2D(location->X - 10, location->Y + 10);
			Draw_Text_Overlay(point, *location, *rect);
		}
	}
	if ((SpiedBy & (1 << PlayerPtr->Class->House)) && IsSelected) {
		FactoryClass * factory;
		if (House->Is_Human_Player()) {
			factory = House->Fetch_Factory(Class->ToBuild, Class->Naval, 0);
		} else {
			factory = Factory;
		}
		if (factory) {
			TechnoClass * object = factory->Get_Object();
			if (object) {
				Draw_Shape(*LogicalSurface, *NormalDrawer, (ShapeSet const *)object->Techno_Type_Class()->Get_Cameo_Data(), 0, *location, *rect, ShapeFlags_Type(0xe00));
			}
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x0043E900
int BuildingClass::Get_Z_Adjust(void) const
{
	int pixel = -Tactical::Z_Lepton_To_Pixel(Height);

	if (Class->IsTurretAnimAVoxel) {
		return(Class->AnimData[BANIM_TURRET].ZAdjust + pixel);
	}
	return(pixel);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
struct PulseFlight {
	Coord origin;
	Coord destination;
	int speed;
	DirType pitch;
};

// Keep the preview and launch on the same trajectory, including the muzzle
// offset and the gravity applied by BulletClass::AI.
static PulseFlight Pulse_Flight(BuildingClass const & site, AbstractClass * target, WeaponTypeClass const & weapon, int slot=0)
{
	Coord origin = site.Fire_Coord(slot, Coord(0, 0, 0));
	Coord destination = target->Center_Coord();
	Coord delta = destination - origin;
	int horizontal = Point2D(delta).Length();
	double gravity = weapon.Bullet && weapon.Bullet->IsFloater ? Get_Floater_Gravity() : Rule->Gravity;
	int speed = Calculate_Projectile_Speed(delta.Length(), gravity);
	bool high = site.Should_Use_High_Arc(slot);
	DirType pitch;
	if (!Calculate_Projectile_Pitch(high, speed, horizontal, delta.Z, gravity, pitch)) {
		int retry = speed * 10 / 8;
		if (Calculate_Projectile_Pitch(high, retry, horizontal, delta.Z, gravity, pitch))
			speed = retry;
		else
			pitch = DirType(Dir256(DIR_NW + 26));
	}
	return {origin, destination, speed, pitch};
}
#endif

// FUNCTION: GAMEMD 0x0043E940
DirType BuildingClass::Barrel_Pitch(AbstractClass * target) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!target || !PrimaryWeapon) return BarrelPitch.Current();
#endif
	if (PrimaryWeapon->IsLaser) {
		Techno_Type_Class();
		if (target != NULL) {
			Coord predicted = Predict_Target_Coord();
			WeaponDataStruct const * weap = Get_Class_Weapon_Data();
			int z = weap->FireFLH.Z;
			Coord coord = Render_Coord() + Coord(0, 0, z);
			Coord pt(TacticalMap->Pixel_To_Lepton(Point2D(Class->AnimData[BANIM_TURRET].Location.X,
				Class->AnimData[BANIM_TURRET].Location.Y)), 0);
			coord += pt;
			Coord fire = predicted - coord;

			if (fire.Z == 0) {
				return(DIR_E);
			}

			double dr;
			int d;

			d = fire.X * fire.X + fire.Y * fire.Y;
			dr = fastmath::sqrt(d);
			d = fire.Length();
			dr = dr / d;
			if (dr > 1) {
				dr = 1;
			}

			DirType dir = (int)((fastmath::asin(dr) * 16384.0) * M_2_PI);
			if (fire.Z < 0) {
				dir = DirType(DIR_S) - dir;
			}

			return(dir);
		} else {
			return(BarrelPitch.Current());
		}
	} else if (Class->IsEMPulseCannon) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		return PrimaryWeapon && target ? Pulse_Flight(*this, target, *PrimaryWeapon).pitch : BarrelPitch.Current();
#else
		Point3D ground_target(target->Center_Coord(), Map.Get_Height_GL(target->Center_Coord()));
		Coord fcoord = Fire_Coord(0, Coord(0, 0, 0));
		::Direction(fcoord, ground_target);
		int max_speed = Calculate_Projectile_Speed(Distance(target), Rule->Gravity);

		Coord ucoord = Turret_Coord();
		Coord disp = target->Center_Coord() - ucoord;
		int distance2 = disp.X * disp.X + disp.Y * disp.Y;

		DirType pitch;
		bool valid = Calculate_Projectile_Pitch(Should_Use_High_Arc(0), max_speed, fastmath::sqrt(distance2), disp.Z, Rule->Gravity, pitch);
		if (!valid) {
			valid = Calculate_Projectile_Pitch(Should_Use_High_Arc(0), max_speed * 10 / 8, fastmath::sqrt(distance2), disp.Z, Rule->Gravity, pitch);
		}
		return(pitch);
#endif
	} else {
		return(BASECLASS::Barrel_Pitch(target));
	}
}

// FUNCTION: GAMEMD 0x0043ED40
DirType BuildingClass::Aim_Direction(AbstractClass * target) const
{
	Coord coord = COORD_NONE;

	if (Class->PrimaryFirePixelOffset != Point2D(0xFFFF, 0xFFFF)) {
		coord = Coord(TacticalMap->Pixel_To_Lepton(Class->PrimaryFirePixelOffset), 0);
	} else {
		Point2D pt(Class->AnimData[BANIM_TURRET].Location.X, Class->AnimData[BANIM_TURRET].Location.Y);
		if (pt != Point2D(0, 0)) {
			coord = Coord(TacticalMap->Pixel_To_Lepton(pt), 0);
		}
	}
	coord = coord + Center_Coord();
	return(::Direction(coord, target->Center_Coord()));
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace GameExtensions::BuildingPresentation {
bool LowPower(const BuildingClass& site)
{
	return !site.IsPoweredOn || !site.IsPowerOnline();
}

bool HideAlpha(const BuildingClass& site)
{
	const auto* policy=RuleViews::BuildingPolicy(site.Class);
	if (!policy) return false;
	return site.Get_Mission()==MISSION_CONSTRUCTION ? policy->hideAlpha : !site.IsPowerOnline();
}

int Turret(BuildingClass& site, int facing)
{
	auto* anim=site.Anims[BANIM_TURRET];
	if (!anim || !site.Class || site.Class->IsTurretAnimAVoxel) return facing;
	const auto* b=RuleViews::BuildingPolicy(site.Class);
	// The drawing caller already checked equipment. A shot has no such guarantee.
	if (!b || !b->turret || (facing<0 && !site.Is_Turret_Equipped())) return facing;
	const auto* shp=static_cast<const ShapeSet*>(anim->Get_Image_Data());
	const int count=shp ? shp->Get_Count() : 0;
	if (count<=0) return facing;
	return RuleViews::TurretStage(*b,facing,LowPower(site),Frame,site.PresentationState,count);
}
}
#endif

// FUNCTION: GAMEMD 0x0043EE50
int BuildingClass::Set_Turret_Frame(void)
{
	int stage = 0;

	if (Is_Turret_Equipped() && Anims[BANIM_TURRET] != NULL) {
		stage = BASECLASS::BodyShape[PrimaryFacing.Current().As_Dir32()];
		AnimClass * anim = Anims[BANIM_TURRET];
		if (anim != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			stage=GameExtensions::BuildingPresentation::Turret(*this,stage);
#endif
			anim->Animation.Set_Stage(stage);
			anim->Animation.Set_Step(0);
		}
	}
	return(stage);
}

// FUNCTION: GAMEMD 0x0043EEB0
void BuildingClass::Set_Turret_Index(int index)
{
	char buffer[64];
	if (index != TurretIndex && !Class->IsTurretAnimAVoxel) {
		End_Anim(BANIM_TURRET);
		if (index != -1) {
			strcpy(buffer, Class->GraphicName);
			strcat(buffer, "_");
			int len = strlen(buffer);
			buffer[len] = index + 'B';
			buffer[len + 1] = '\0';
			PlayAnim(buffer, BANIM_TURRET, false, false, false);
			TurretIndex = index;
		}
	}
}

// FUNCTION: GAMEMD 0x0043EF90
int BuildingClass::Shape_Number(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	using YR::ECS::BuildingFrame;
	const auto& type = *Class;
	if (type.IsLaserFence) return LaserFenceFrame;
	if (type.IsFirestormWall) return FirestormWallFrame;

	if (BState == BSTATE_CONSTRUCTION) {
		const auto& make = type.Anims[BSTATE_CONSTRUCTION];
		return BuildingFrame::Construction(Animation.Fetch_Stage(), make.Start, make.Count,
			type.IsGate, Get_Mission() == MISSION_DECONSTRUCTION).Number();
	}
	if (type.CanBeOccupied) {
		const bool occupied = GetOccupantCount() > 0;
		return BuildingFrame::Garrison(occupied, type.Level, HealthRatio,
			Rule->ConditionRed, Rule->ConditionYellow).Number();
	}

	const bool damaged = HealthRatio <= Rule->ConditionYellow;
	if (type.IsGate) return damaged ? type.GateStages + 1 : 0;
	BuildingFrame frame{Animation.Fetch_Stage()};
	if (damaged) {
		frame.offset = BState == BSTATE_IDLE ? 1 :
			BuildingFrame::DamageOffset(type.Anims[BSTATE_IDLE], type.Anims[BSTATE_ACTIVE],
				type.Anims[BSTATE_AUX1], type.Anims[BSTATE_AUX2]);
	}
	return frame.Number();
#else
	int shapenum = Animation.Fetch_Stage();

	if (Class->IsLaserFence) {
		return(LaserFenceFrame);
	}

	if (Class->IsFirestormWall) {
		return(FirestormWallFrame);
	}

	if (BState == BSTATE_CONSTRUCTION) {
		if (Class->IsGate) {
			shapenum = (Class->Anims[BSTATE_CONSTRUCTION].Start + Class->Anims[BSTATE_CONSTRUCTION].Count - 1) - shapenum;
		}
		if (Get_Mission() == MISSION_DECONSTRUCTION) {
			shapenum = (Class->Anims[BState].Start + Class->Anims[BState].Count - 1) - shapenum;
		}
	} else if (Class->CanBeOccupied) {
		shapenum = 0;
		if (GetOccupantCount() > 0) {
			shapenum = 2;
		}
		if (HealthRatio <= Rule->ConditionRed || (Techno_Type_Class()->Level > 0 && HealthRatio <= Rule->ConditionYellow)) {
			shapenum++;
		}
		if (Class->Level == -1 && shapenum == 3) {
			shapenum = 1;
		}
	} else if (Class->IsGate) {
		if (HealthRatio <= Rule->ConditionYellow) {
			return(Class->GateStages + 1);
		}
		return(0);
	} else {
		if (HealthRatio <= Rule->ConditionYellow) {
			if (BState == BSTATE_IDLE) {
				shapenum++;
			} else {
				int last1 = Class->Anims[BSTATE_IDLE].Start + Class->Anims[BSTATE_IDLE].Count;
				int last2 = Class->Anims[BSTATE_ACTIVE].Start + Class->Anims[BSTATE_ACTIVE].Count;
				int largest = MAX(last1, last2);
				last2 = Class->Anims[BSTATE_AUX1].Start + Class->Anims[BSTATE_AUX1].Count;
				largest = MAX(largest, last2);
				last2 = Class->Anims[BSTATE_AUX2].Start + Class->Anims[BSTATE_AUX2].Count;
				largest = MAX(largest, last2);
				shapenum += largest;
			}
		}
	}
	return(shapenum);
#endif
}

// FUNCTION: GAMEMD 0x0043F180
bool BuildingClass::Mark(MarkType mark)
{
	if (BASECLASS::Mark(mark)) {
#if defined(YR_X64_DX11)
		// MARK_UP can only remove a candidate and is rechecked at use.
		// Re-entry must also cover an in-place height change or relocation.
		if (mark == MARK_DOWN || mark == MARK_DOWN_FORCED) YR::ECS::BuildingPositionChanged(Buildings, this);
#endif
		Cell cell = PositionCell;

		switch (mark) {
			case MARK_UP:
				Map.RemoveContentAt(&cell, this);
				break;

			case MARK_DOWN:
			case MARK_DOWN_FORCED:

				if (Class->ToTile != NULL) {
					if (Can_Enter_Cell(&Map[cell]) == MOVE_OK) {
						int w = Class->Width();
						int h = Class->Height(false);
						bool any_created = false;
						int x;
						int y;

						for (y = 0; y < h; y++) {
							for (x = 0; x < w; x++) {
								Cell newcell = cell + Cell(x, y);
								if (Map[newcell].Is_Clear_To_Build(Class->Speed, Class, House)) {
									if (Map[newcell].ITType != Class->ToTile->HeapID && Map[newcell].Land_Type() != LAND_ROAD) {
										CellClass * cptr = &Map[newcell];
										if (cptr->Smudge != SMUDGE_NONE) {
											SmudgeTypeClass * sptr = SmudgeTypes[cptr->Smudge];
											Cell position = cptr->CellID;
											int width = sptr->Width;
											int xx = cptr->SmudgeData % width;
											int yy = cptr->SmudgeData / width;
											position -= Cell(xx, yy);
											for (int smy = 0; smy < sptr->Height; smy++) {
												for (int smx = 0; smx < sptr->Width; smx++) {
													Map[position + Cell(smx, smy)].Smudge = SMUDGE_NONE;
													Map[position + Cell(smx, smy)].Register_As_Dirty();
												}
											}
										}
										IsometricTileClass * iptr = (IsometricTileClass *)Class->ToTile->Create_One_Of(House);
										iptr->Unlimbo(Coord(newcell));
										if (House == PlayerPtr) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
											{
												Coord center(newcell);
												Map.RevealArea2(&center, 1, PlayerPtr, false, false, false, true, false);
											}
#else
											Map.RevealArea2(&Coord(newcell), 1, PlayerPtr, false, false, false, true, false);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
											{
												Coord center(newcell);
												Map.RevealArea2(&center, 1, PlayerPtr, false, false, false, true, true);
											}
#else
											Map.RevealArea2(&Coord(newcell), 1, PlayerPtr, false, false, false, true, true);
#endif
										}
										any_created = true;
									}
								}
							}
						}

						for (y = 0; y < h + 2; y++) {
							for (x = 0; x < w + 2; x++) {
								Cell snewcell = cell + Cell(x - 1, y - 1);
								Map[snewcell].Register_For_Redraw();
							}
						}

						if (any_created) {
							SendToEachLink(RADIO_OVER_OUT);
							Delete_Me();
							return(true);
						} else {
							BASECLASS::Mark(MARK_UP);
							return(false);
						}
					} else {
						BASECLASS::Mark(MARK_UP);
						return(false);
					}
				} else if (Class->IsWall) {
					new OverlayClass(Class->ToOverlay, cell, House->Class->House);
					SendToEachLink(RADIO_OVER_OUT);
					Delete_Me();

				} else {
					if (mark != MARK_DOWN_FORCED) {
						if (Can_Enter_Cell(&Map[cell]) != MOVE_OK) {
							return(false);
						}
					}
					Map.AddContentAt(&cell, this);
					PositionCoord = Class->Coord_Fixup(Coord(cell));
					Set_Anim_Coords();

					int w = Class->Width();
					int h = Class->Height(false);
					int x;
					int y;
					for (y = 0; y < h; y++) {
						for (x = 0; x < w; x++) {
							Cell newcell = cell + Cell(x, y);
							CellClass * cptr = &Map[newcell];
							if (cptr->Smudge != SMUDGE_NONE) {
								SmudgeTypeClass * sptr = SmudgeTypes[cptr->Smudge];
								Cell position = cptr->CellID;
								int width = sptr->Width;
								int xx = cptr->SmudgeData % width;
								int yy = cptr->SmudgeData / width;
								position -= Cell(xx, yy);
								for (int smy = 0; smy < sptr->Height; smy++) {
									for (int smx = 0; smx < sptr->Width; smx++) {
										Map[position + Cell(smx, smy)].Smudge = SMUDGE_NONE;
										Map[position + Cell(smx, smy)].Register_As_Dirty();
									}
								}
							}
						}
					}

					for (y = 0; y < h + 2; y++) {
						for (x = 0; x < w + 2; x++) {
							Cell snewcell = cell + Cell(x - 1, y - 1);
							Map[snewcell].Register_For_Redraw();
						}
					}
				}
				break;

			case MARK_CHANGE:
				Update_Anim_Appearance();
				break;

			default:
				break;
		}
		return(true);
	}
	return(false);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/unit_nearby.h"
#include "game/extensions/garrison_runtime.inc"
static void Garrison_Combat(BuildingClass& site)
{
	if (site.Occupants.Count()<2) { site.Contested=false; site.ContestDelay=0; return; }
	if (site.ContestDelay>0 && --site.ContestDelay) return;
	const auto* policy=GameExtensions::Units::Roster();
	if (!policy) { site.Contested=false; return; }
	const YR_RosterV1 view{&site,site.Occupants.Count(),
		[](void* ctx,int32_t i,YR_RosterMemberV1* out)->int32_t {
			auto& s=*static_cast<BuildingClass*>(ctx);
			if (!out || unsigned(i)>=unsigned(s.Occupants.Count())) return 0;
			const auto* u=s.Occupants[i];
			if (!u || !u->House || !u->Class || !u->IsActive || u->Strength<=0) return 0;
			*out={i,int(u->Fetch_ID()),int(u->House->HeapID),unsigned(u->House->Allied_House_Mask()),u->Class->Name()};
			return 1;
		},
		[](void* ctx,int32_t a,int32_t b)->int32_t {
			const auto& list=static_cast<BuildingClass*>(ctx)->Occupants;
			if (unsigned(a)>=unsigned(list.Count()) || unsigned(b)>=unsigned(list.Count()) ||
				!list[a] || !list[b] || !list[a]->House || !list[b]->House) return 1;
			auto* first=list[a]->House;
			auto* second=list[b]->House;
			return first==second || (first->Is_Ally(second) && second->Is_Ally(first));
		},
		[](void*)->double { return Random_Double(0.,1.); },
		[](void*,int32_t count)->int32_t { return count>0 ? Random_Pick(0,count-1) : -1; }};
	int32_t contested=0,delay=0;
	const int index=policy->contest(site.Class->Name(),&view,&delay,&contested);
	site.Contested=contested!=0;
	site.ContestDelay=(std::max)(0,delay);
	if (!site.Contested || unsigned(index)>=unsigned(site.Occupants.Count())) return;
	auto* victim=site.Occupants[index];
	if (!victim || !victim->IsActive || victim->Strength<=0 || !victim->House) return;
	site.Occupants.Delete(victim);
	site.FiringOccupantIndex=0;
	if (site.Occupants.Count()<2) site.Contested=false;
	AresDefence::SyncRaid(site);
	victim->Delete_Me();
}

static int Auto_Sell_Control(HouseClass& house)
{
	if (house.Is_Human_Player()) return 3;
	const auto difficulty = unsigned(house.AI_Difficulty());
	return difficulty < DIFF_COUNT ? int(difficulty) : -1;
}

template<class Match>
static bool Nearby_Enemies(BuildingClass& site, Cell center, int radius, Match match)
{
	return GameExtensions::Units::Nearby(site,center,radius,[&](TechnoClass& t) {
		return t.House != site.House && !t.House->Is_Ally(site.House) && match(t);
	});
}

static double Siege_Damage(TechnoClass& actor,TechnoClass& target)
{
	GameExtensions::Shield::Sample shield;
	if (actor.Deactivated || actor.Is_Immobilized() ||
		(GameExtensions::Shield::enabled && GameExtensions::Shield::Read(target,shield)) || target.IsIronCurtained() ||
		(actor.Fetch_RTTI()==RTTI_BUILDING && !actor.IsPowerOnline()) || !actor.IsCloseEnoughToAttack(&target)) return 0.;
	const int weapon=actor.What_Weapon_Should_I_Use(&target);
	if (weapon<0 || !actor.Is_Valid_Weapon_Index(weapon)) return 0.;
	const auto* slot=actor.Get_Class_Weapon_Data(weapon);
	auto* w=slot ? slot->Weapon : nullptr;
	auto* wh=w ? w->WarheadPtr : nullptr;
	if (!wh || !w->Bullet || w->Attack<=0 || wh->Temporal || wh->MindControl || wh->Parasite || wh->IvanBomb) return 0.;
	const auto error=actor.GetFireErrorWithoutRange(&target,weapon);
	if (error==FIRE_ILLEGAL || error==FIRE_CANT || error==FIRE_AMMO) return 0.;
	const double factor=wh->Versus(target.Techno_Type_Class()->Armor);
	const double power=double(w->Attack)*(std::max)(1,w->Burst)*factor*actor.FirepowerBias;
	return (std::max)(0.,power)/(std::max)(.01,target.ArmorBias)/(std::max)(1,w->ROF);
}
static bool Siege_Sale(BuildingClass& site)
{
	if (site.SiegeHit<0 || Frame-site.SiegeHit>90 ||
		(site.SiegeReview>=0 && Frame-site.SiegeReview<45) ||
		site.CurrentMission==MISSION_DECONSTRUCTION || site.MissionQueue==MISSION_DECONSTRUCTION ||
		site.CurrentMission==MISSION_CONSTRUCTION || site.Class->IsUnsellable || !site.IsAllowedToSell ||
		site.IsMindControlled() || site.House->Is_Human_Player() || site.House->Class->IsMultiplayPassive ||
		Session.Type==GAME_NORMAL || !GameExtensions::RulesActive()) return false;
	const int threshold=GameExtensions::Phase3Rules::SiegeThreshold();
	if (threshold<=0 || 100LL*site.Strength>int64_t(threshold)*site.Class->MaxStrength) return false;
	site.SiegeReview=Frame;
	const Cell center=site.PositionCell;
	// Only a recently struck low-health site can request this 8-cell query.
	// Multiple cells can name the same building. Accumulate once per ID and
	// inspect just the local defenders if two attackers actually threaten it.
	std::unordered_set<int> seen;
	std::vector<TechnoClass*> allies;
	TechnoClass* first=nullptr;
	double incoming=0.,health=0.,defense=0.;
	int enemies=0;
	GameExtensions::Units::Nearby(site,center,8,[&](TechnoClass& actor) {
		const Cell cell=actor.Get_Cell();
		const int x=cell.X-center.X,y=cell.Y-center.Y;
		if (x*x+y*y>64 || !seen.insert(actor.Fetch_ID()).second) return false;
		if (site.House->Is_Ally(actor.House)) allies.push_back(&actor);
		else if (!actor.House->Class->IsMultiplayPassive) {
			const auto dps=Siege_Damage(actor,site);
			if (dps>0.) {
				if (!first) first=&actor;
				++enemies;
				incoming+=dps;
				health+=actor.Strength;
			}
		}
		return false;
	});
	if (enemies<2 || site.Strength>90.*incoming) return false;
	defense=Siege_Damage(site,*first);
	for (auto* actor:allies) defense+=Siege_Damage(*actor,*first);
	return health/(std::max)(.01,defense)>site.Strength/incoming;
}
static unsigned Auto_Sell_Proximity(BuildingClass& site, const YR_UnitPolicyV1& policy, int request)
{
	unsigned facts = YR_SALE_QUERIED;
	const auto* slot = (request & YR_SALE_QUERY_HOSTILE) ? site.Get_Class_Weapon_Data(0) : nullptr;
	int range = slot && slot->Weapon ? slot->Weapon->Range : 0;
	int engineer = (request & YR_SALE_QUERY_ENGINEER) && policy.engineer_range ?
		policy.engineer_range(site.Class->Name()) : 0;
	if (range<=0 && engineer<=0) return facts;
	const int bonus = (site.Class->Width()+site.Class->Height()+3)/4;
	// Bound only the spatial query to the actual map, never the configured
	// distance test. Wide requests inspect the native live-object vector when
	// that costs less than visiting mostly empty map cells. This query is made
	// only by configured automatic disposal rules, and stops on sufficient facts;
	// a new index would require maintaining every move/limbo/capture lifecycle.
	const int mapRadius=(std::max)(int(MAP_CELL_W),int(MAP_CELL_H));
	const int radius=int((std::min)(int64_t(mapRadius),(std::max)(
		range>0 ? int64_t(range)/CELL_LEPTON+4 : 0,
		engineer>0 ? int64_t(engineer)+bonus+1 : 0)));
	auto inspect=[&](TechnoClass& t) {
		if (engineer>0 && t.Fetch_RTTI()==RTTI_INFANTRY && static_cast<InfantryClass&>(t).Class->IsEngineer &&
				int64_t(t.Planar_Distance(&site))<=int64_t(engineer)*CELL_LEPTON) {
			facts |= YR_SALE_ENGINEER;
		}
		if (range>0 && !(facts & YR_SALE_HOSTILE)) {
			const auto* type = t.Techno_Type_Class();
			if (type && !type->IsInsignificant && type->IsSelectable && site.Planar_Distance(&t)<=range)
				facts |= YR_SALE_HOSTILE;
		}
		return (!engineer || (facts & YR_SALE_ENGINEER)) && (!range || (facts & YR_SALE_HOSTILE));
	};
	if (int64_t(2*radius+1)*(2*radius+1)>Technos.Count()) {
		for (int i=0;i<Technos.Count();++i) {
			auto* t=Technos[i];
			if (t && t!=&site && t->IsActive && !t->IsInLimbo && t->Strength>0 && t->House &&
				t->House!=site.House && !t->House->Is_Ally(site.House) && inspect(*t)) break;
		}
	} else Nearby_Enemies(site,site.Center_Coord().As_Cell(),radius,inspect);
	return facts;
}

// On an actual retreat only, examine each perimeter until the first passable
// ring. Gather enemies within 30 cells of that ring once, deduplicating
// multi-cell buildings and aircraft which also occupy a jumpjet slot.
static CellClass* Auto_Sell_Exit(BuildingClass& site)
{
	auto* type = site.Class->UndeploysInto;
	const Cell from = site.Center_Coord().As_Cell();
	if (!type) return nullptr;
	for (int r=2; r<=40; ++r) {
		CellClass* best = nullptr;
		double bestScore = 0;
		int bestDistance = 0;
		std::vector<Cell> enemies;
		auto consider = [&](int dx,int dy) {
			const Cell dest(from.X+dx,from.Y+dy);
			if (!Map.In_Radar(dest)) return;
			auto* tile = &Map[dest];
			if (!tile->Is_Clear_To_Move(type->Speed,false,false,-1,type->MZone)) return;
			if (!best) {
				std::unordered_set<TechnoClass*> seen;
				Nearby_Enemies(site,from,r+30,[&](TechnoClass& t) {
					if (seen.insert(&t).second) enemies.push_back(t.Center_Coord().As_Cell());
					return false;
				});
			}
			double score = 0;
			for (auto at : enemies) {
				const int d = abs(at.X-dest.X)+abs(at.Y-dest.Y);
				if (!d) { score=1e12; break; }
				if (d<=30) score+=2.0/d;
			}
			const int distance = abs(dx)+abs(dy);
			if (!best || score<bestScore || (score==bestScore && distance>bestDistance)) {
				best=tile;
				bestScore=score;
				bestDistance=distance;
			}
		};
		for (int x=-r; x<=r; ++x) consider(x,-r);
		for (int y=1-r; y<r; ++y) { consider(-r,y); consider(r,y); }
		for (int x=-r; x<=r; ++x) consider(x,r);
		if (best) return best;
	}
	return site.Get_Cell_Ptr();
}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
enum PulseMissionStep { PulseInitial, PulseBall, PulseFire, PulseDone };
void Cancel_Pulse_Mission(BuildingClass& site)
{
    // A cancelled command must not fall back to the house's older EMPDest.
    if (site.CurrentMission==MISSION_MISSILE) site.Status=PulseDone;
    GameExtensions::Battle::EndPulse(site);
}
}
#endif

// FUNCTION: GAMEMD 0x0043FB20
void BuildingClass::AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (PulseIndex>=0 && ((CurrentMission!=MISSION_MISSILE && MissionQueue!=MISSION_MISSILE) ||
		(MissionQueue!=MISSION_NONE && MissionQueue!=MISSION_MISSILE) || Deactivated ||
		!IsActive || Strength<=0 || IsInLimbo || !IsPowerOnline() || IsBeingWarpedOut()))
		Cancel_Pulse_Mission(*this);
	if (Observations && GameExtensions::PauseForObservation(*this)) return;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (IsActive && !IsInLimbo && IsDown && Strength > 0 && House && House->Class && Class) {
        GameExtensions::AIField::BuildingTick(*this);
		if (GameExtensions::Environment::paving && GameExtensions::Environment::Pave(*this)) return;
		if (Occupants.Count()>1 || Contested) Garrison_Combat(*this);
		if (Occupants.Count() && !GameExtensions::Garrison::Fire(*this)) return;
		if (AutoPackOwner!=-1 && CurrentMission!=MISSION_DECONSTRUCTION) AutoPackOwner=-1;
		if (GameExtensions::UpgradeWork::enabled) GameExtensions::UpgradeWork::Tick(*this);
		const auto* policy = GameExtensions::Units::Policy();
		bool handled=false;
		if (policy && policy->sale && GameExtensions::RulesActive() && _stricmp(House->Class->IniName, "Neutral")) {
			unsigned flags = (Get_Mission() == MISSION_CONSTRUCTION ? 1u : 0u) |
				(Get_Mission() == MISSION_DECONSTRUCTION || MissionQueue == MISSION_DECONSTRUCTION ? 2u : 0u);
			if (Class->UndeploysInto && !UpgradeLevel && HasBuildupData && (!Class->IsConstructionYard ||
				(Yard_Repack_Enabled() &&
					(!MindControlledBy || GameExtensions::TechnoFeatures(PH_ALLOW_DEPLOY_CONTROLLED_MCV)))))
				flags |= YR_SALE_CAN_RETREAT;
			const bool spy = AutoSellSpyCount < 0;
			const int control = Auto_Sell_Control(*House);
			auto evaluate = [&]() { return policy->sale(Class->Name(), control, flags, Strength, Class->MaxStrength,
				&AutoSellCountdown, &AutoSellSpyCount); };
			int action = evaluate();
			if (action & (YR_SALE_QUERY_ENGINEER | YR_SALE_QUERY_HOSTILE)) {
				flags |= Auto_Sell_Proximity(*this,*policy,action);
				action = evaluate();
			}
			if (action == YR_SALE_RETREAT && (flags & YR_SALE_CAN_RETREAT)) {
				handled=true;
				auto* dest = Auto_Sell_Exit(*this);
				if (dest) {
					AbstractClass* previous = ArchiveTarget;
					Assign_Archive_Target(dest);
					Sell_Back(1);
					if (CurrentMission == MISSION_DECONSTRUCTION) {
						// Use the native scripted pack phases for AI and human yards
						// alike. Do not convert a rejected order into a cash refund.
						Status = GameExtensions::MapActions::PackInitial;
						AutoPackOwner = House->Fetch_ID();
					} else Assign_Archive_Target(previous);
				}
			}
			if (action == YR_SALE_SELL || action == YR_SALE_DIRECT) {
				handled=true;
				if (spy || action == YR_SALE_DIRECT) Assign_Archive_Target(nullptr);
				// A wall without a buildup can retire synchronously in Sell_Back.
				const bool immediate = !HasBuildupData && Class->IsFirestormWall &&
					!House->FirestormDefenseActivated && BeforeRaid < 0 && !Class->Fort.Intact.Enabled();
				Sell_Back(1);
				if (immediate) return;
			}
		}
		if (!handled && Siege_Sale(*this)) {
			if (Class->IsConstructionYard) Assign_Archive_Target(nullptr);
			Sell_Back(1);
			return;
		}
	}
	if (IndependentFactory || IndependentInfantry || IndependentAircraft) GameExtensions::Lines::Update(*this);
#endif
	bool powered;
	if (IsPowerOnline() && Get_Mission() != MISSION_CONSTRUCTION && Get_Mission() != MISSION_DECONSTRUCTION) {
		powered = true;
	} else {
		powered = false;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->RadarJamRadius > 0) AresRadarJam::Synchronize(*this);
	if (Class->IsSensorArray || Class->DetectDisguise) {
		const bool online = powered && IsPoweredOn && !Deactivated && !IsBeingWarpedOut() && !IsInLimbo;
		if (Class->IsSensorArray && SensorActive != online) {
			if (online) SensorArrayActivate(CELL_NONE);
			else SensorArrayDeactivate(CELL_NONE);
		}
		if (Class->DetectDisguise && DisguiseDetectorActive != online) {
			if (online) DisguiseDetectorActivate(CELL_NONE);
			else DisguiseDetectorDeactivate(CELL_NONE);
		}
	}
#endif
	if (powered != WasOnline) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->IsLaserFencePost) Toggle_Laser_Fence_Post(false);
		if (!powered && House->FirestormDefenseActivated) AresFirestorm::Offline(*this);
		if (!powered && SpawnManager && !GameExtensions::Modules::LostCarrierPower(*this)) return;
#endif
		if (Class->WorkingSound != -1 || Class->NotWorkingSound != -1) {
			Audio8.End();
			if (powered) {
				VocClass::PlayAt(Class->WorkingSound, Get_Coord(), &Audio8);
			} else {
				VocClass::PlayAt(Class->NotWorkingSound, Get_Coord(), &Audio8);
			}
		}
		FUN_004549B0();
		WasOnline = powered;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Factory) Factory->Set_Local_Power(powered && IsPoweredOn);
		const bool enhancer=BuildingIndex::IsEnhancer(Class->HeapID);
		if (Class->IsPowerProvider || enhancer || GameExtensions::Shield::WatchBuilding(Class->HeapID)) BuildingIndex::Synchronize(this);
		if (enhancer && House) House->RecalcPower=true;
#endif
	} else if (Class->WorkingSound != -1 || Class->NotWorkingSound != -1) {
		FUN_00750D40(Get_Coord(), &Audio8);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->IsFirestormWall && House->FirestormDefenseActivated) AresFirestorm::Idle(*this);
#endif
	bool damaged;
	if (Class->CanBeOccupied) {
		damaged = HealthRatio <= Rule->ConditionRed;
	} else {
		damaged = HealthRatio <= Rule->ConditionYellow;
	}
	if (damaged != RequiresDamageFires) {
		if (damaged) {
			Create_Damage_Fires();
		} else {
			Remove_Damage_Fires();
		}
		RequiresDamageFires = damaged;
	}

	if (Class->IsTurretEquipped) {
		TurretIsRotating = PrimaryFacing.Is_Rotating();
	} else {
		TurretIsRotating = 0;
	}

	if (TemporalTargetingMe != NULL) {
		TemporalTargetingMe->AI();
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Temporal displacement skips Run_Delayed_Fire entirely.
	if (Prism.Root && (!powered || !IsPoweredOn || Deactivated || IsBeingWarpedOut() || IsWarpingIn()))
		AresPrism::Cancel(*this);
#endif
	if (!IsBeingWarpedOut() && !IsWarpingIn()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AresIncome::Tick(*this);
#else
		if (CashProductionTimer == 1) {
			CashProductionTimer = 0;
			Produce_Cash();
		}
#endif

		if (Targeting_Airstrike() != NULL && Targeting_Airstrike()->Target == this) {
			Mark(MARK_CHANGE);
		}

		if (Class->IsSAM && TarCom != NULL && !TarCom->In_Air()) {
			Assign_Target(NULL);
		}

		Animation_AI();

		if (Ready_To_Next_Mission() && BState != BSTATE_CONSTRUCTION && Commence()) {
			IsReadyToCommence = false;
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool actorLost = false;
		Techno_AI(actorLost);
		if (actorLost) return;
		if (IsActive && CurrentMission == MISSION_UNLOAD) FactoryDefense::Tick(*this);
#else
		BASECLASS::AI();
#endif

		if (!IsActive) return;

		if (Techno_Type_Class()->IsGattling && FUN_0070DDF0() > 0) {
			TurretAnimFrame++;
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (YR::ECS::Magazine::Automatic(*Class) && !Class->IsHospital && !Class->IsArmory) {
		Reload();
	}
#else
		if (!Ammo && !Class->IsHospital && !Class->IsArmory) {
			Ammo = Class->MaxAmmo;
		}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Get_Mission() != MISSION_ATTACK &&
			!(CurrentMission == MISSION_UNLOAD && TarCom && FactoryDefense::Armed(*this))) {
#else
		if (Get_Mission() != MISSION_ATTACK) {
#endif
			if (Techno_Type_Class()->IsGattling) {
				if (Frame - LastFireBulletFrame > Rule->GuardAreaTargetingDelay + 5) {
					FUN_0070DE40(Class->RateDown);
					int stage = FUN_0070DDF0();
					int current = FUN_0070DDC0();
					if (current > 0) {
						int threshold = Veterancy.Is_Elite() ? Class->EliteStage[current - 1] : Class->WeaponStage[current - 1];
						if (stage < threshold) {
							SetCurrentWeaponStage(current - 1);
						}
					}
				}
			}
			if (Techno_Type_Class()->IsGattling && FUN_0070DDF0() > 0) {
				TurretAnimFrame++;
			}
		}

		if (Ready_To_Next_Mission() && Commence()) {
			IsReadyToCommence = false;
		}

		if (QueueBState != BSTATE_NONE) {
			if (BState != QueueBState) {
				BState = QueueBState;
				BuildingTypeClass::AnimControlType const * ctrl = &Class->Anims[BState];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (BState == BSTATE_CONSTRUCTION) {
					Animation.Set_Rate(Class->FactoryRules.FrameDelay(ctrl->Count, Get_Mission() == MISSION_DECONSTRUCTION, Rule->BuildupTime));
				} else if (BState == BSTATE_IDLE) {
					Animation.Set_Rate(Options.Normalize_Delay(ctrl->Rate));
#else
				if (BState == BSTATE_CONSTRUCTION || BState == BSTATE_IDLE) {
					Animation.Set_Rate(Options.Normalize_Delay(ctrl->Rate));
#endif
				} else {
					Animation.Set_Rate(ctrl->Rate);
				}
				Animation.Set_Stage(ctrl->Start);
			}
			QueueBState = BSTATE_NONE;
		}

		if (Strength != LastStrength) {
			House->RecalcPower = true;
			House->RecalcRadar = true;
			LastStrength = Strength;
		}

		if (Strength == 0) {
			Remove_Damage_Fires();
			if (CountDown == 0) {
				Limbo();
				Drop_Debris(WhomToRepay);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (AresDefence::Replace(*this, false)) return;
#endif
				Delete_Me();
				AfterDestruction();
				return;
			}
			return;
		}

		Run_Delayed_Fire();

		if (Class->Overpowerable) {
			Update_Overpowerers();
		}

		if (Class->CanBeOccupied) {
			FUN_00458200();
		}

		Repair_AI();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->ToBuild != RTTI_NONE && powered && IsPoweredOn) {
#else
		if (Class->ToBuild != RTTI_NONE) {
#endif
			Factory_AI();
		}

		if (IsGoingToBlow && CountDown == 0) {
			int damage = Strength;
			if (Class->IsBridgeRepairHut) {
				bool wood = false;
				for (int y = -2; y < 3; y++) {
					for (int x = -2; x < 3; x++) {
						IsometricTileType tile = Map[Get_Cell() + Cell(x, y)].ITType;
						int overlay = Map[Get_Cell() + Cell(x, y)].Overlay;
						if ((tile >= IsometricTileTypeClass::TrainBridgeSet && tile < IsometricTileTypeClass::TrainBridgeSet + 16) || (overlay >= 0x4a && overlay <= 0x65)) {
							wood = true;
						}
					}
				}
				if (wood) {
					Map.DestroyWoodBridgeAt(Get_Cell());
				} else {
					Map.DestroyConcreteBridgeAt(Get_Cell());
				}
				IsGoingToBlow = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				DestructionSettled = BountyAwarded = false;
#endif
				WhomToRepay = NULL;
			} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				Take_Damage(damage, 0, Rule->C4Warhead, (TechnoClass *)WhomToRepay, true, false, nullptr);
#else
				Take_Damage(damage, 0, Rule->C4Warhead, (TechnoClass *)WhomToRepay, true, false, false);
#endif
			}
			if (!IsActive) return;
			Mark(MARK_CHANGE);
		}

		if (TarCom != NULL && !IsCloseEnoughToAttack(TarCom)) {
			if (TarCom->Fetch_RTTI() != RTTI_AIRCRAFT) {
				Assign_Target(NULL);
			} else if (TarCom->On_Ground()) {
				Assign_Target(NULL);
			}
		}
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Rule->ChronoSparkle1 && GameExtensions::Battle::BuildingSparkles(*this,GameExtensions::Phase3Rules::SparkleDelay())) {
			// The provider also owns the frames between emissions.
		} else
#endif
		if (Class->MaxNumberOccupants != 0 && Rule->ChronoSparkle1 != NULL) {
			for (int i = 0; i < Class->MaxNumberOccupants; i++) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if ((Frame + i) % GameExtensions::Phase3Rules::SparkleDelay() == 0 && Rule->ChronoSparkle1 != NULL) {
#else
				if ((Frame + i) % 24 == 0 && Rule->ChronoSparkle1 != NULL) {
#endif
					Coord coord(TacticalMap->Pixel_To_Lepton(Class->Occupant_Muzzle(i)), 0);
					coord = coord + Render_Coord();
					AnimClass * anim = new AnimClass(Rule->ChronoSparkle1, coord, 0, 1, ShapeFlags_Type(0x600), 0, false);
					anim->ZAdjust = -200;
				}
			}
		} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (Frame % GameExtensions::Phase3Rules::SparkleDelay() == 0 && Rule->ChronoSparkle1 != NULL) {
#else
			if (Frame % 24 == 0 && Rule->ChronoSparkle1 != NULL) {
#endif
				new AnimClass(Rule->ChronoSparkle1, Get_Coord(), 0, 1, ShapeFlags_Type(0x600), 0, false);
			}
		}
		if (TarCom != NULL) {
			Assign_Target(NULL);
		}
	}
}




// FUNCTION: GAMEMD 0x00440580
bool BuildingClass::Unlimbo(Coord const & coord, Dir256 dir)
{
	bool ok = Can_Enter_Cell(&Map[coord], FACING_NONE) == MOVE_OK;

	if (ok) {
		if (Class == Rule->WallTower) {
			CellClass * cellptr = &Map[coord];
			HouseClass * owner = NULL;
			if (cellptr->Owner >= HOUSE_FIRST) {
				owner = Houses[cellptr->Owner];
			}
			if (owner == House) {
				if (cellptr->Overlay == OVERLAY_BRICK_WALL || cellptr->Overlay == OVERLAY_SANDBAG_WALL) {
					House->Sell_Wall(cellptr->CellID);
				}
			}
		} else if (Class->ToOverlay != NULL) {
			CellClass * cellptr = &Map[coord];
			HouseClass * owner = NULL;
			if (cellptr->Owner >= HOUSE_FIRST) {
				owner = Houses[cellptr->Owner];
			}
			if (owner == House) {
				if (cellptr->Overlay == Class->ToOverlay->HeapID) {
					House->Sell_Wall(cellptr->CellID);
				}
			}
		} else if (Class->IsGate) {
			Cell cell = coord.As_Cell();
			Cell const * occupy = Class->Occupy_List(true);
			while (*occupy != REFRESH_EOL) {
				CellClass * cellptr = &Map[cell + *occupy];
				HouseClass * owner = NULL;
				if (cellptr->Owner >= HOUSE_FIRST) {
					owner = Houses[cellptr->Owner];
				}
				if (owner == House) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (cellptr->Overlay != OVERLAY_NONE && OverlayTypes[cellptr->Overlay]->IsWall) {
#else
					if (cellptr->Overlay == OVERLAY_BRICK_WALL || cellptr->Overlay == OVERLAY_SANDBAG_WALL || cellptr->Overlay == OVERLAY_NOD_WALL) {
#endif
						House->Sell_Wall(cellptr->CellID);
					}
				}
				BuildingClass * building = cellptr->Cell_Building();
				if (building != NULL && building->Class->IsLaserFence && building->Owner() == Owner()) {
					Unlimbo_Laser_Fence_Helper(cellptr->Fetch_CellID());
				}
				occupy++;
			}
		}
	}

	if (Class->IsWall) {
		if (Can_Enter_Cell(&Map[coord], FACING_NONE) == MOVE_OK) {
			ObjectClass * o = Class->ToOverlay->Create_One_Of(House);
			if (o && o->Unlimbo(coord)) {
				Map[coord].Owner = (HousesType)House->HeapID;
				Transmit_Message(RADIO_OVER_OUT);
				Map.RevealArea2((Coord *)&coord, Class->SightRange, House, false, false, false, true, false);
				Map.RevealArea2((Coord *)&coord, Class->SightRange, House, false, false, false, true, true);
				Delete_Me();
				return(true);
			}
		}
		return(false);
	}

	if (Class->PowersUpBuilding[0] != '\0'
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		|| GameExtensions::Units::Universal(Class->Name())
#endif
	) {
		ObjectClass * object = Map.Cell_Object(coord.As_Cell(), Point2D(0, 0));
		if (object != NULL && object->RTTI == RTTI_BUILDING) {
			BuildingClass * building = (BuildingClass *)object;
			BuildingTypeClass * btype = Class;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (building->Can_Upgrade(btype, House)) {
#else
			if (House == building->House && stricmp(btype->PowersUpBuilding, (char *)building->Class->IniName) == 0) {
#endif
				bool ok = false;
				if (btype->PowersUpToLevel != -1) {
					if (btype->PowersUpToLevel <= 0 || btype->PowersUpToLevel > BUILDING_UPGRADE_MAX) {
						return(false);
					}
				} else {
					if (building->UpgradeLevel < building->Class->Upgrades) {
						ok = true;
					}
				}
				if (!ok && building->UpgradeLevel) {
					return(false);
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (unsigned(building->UpgradeLevel) >= BUILDING_UPGRADE_MAX ||
					(building->Class != Rule->WallTower && building->UpgradeLevel >= building->Class->Upgrades)) return false;
#endif

				// The purchaser pays for the order. The installed upgrade and
				// its services belong to the host, including allied placements.
				auto* recipient=building->House;
				recipient->RecalcRadar = true;
				recipient->RecalcPower = true;
				int levels = Class->PowersUpToLevel;
				if (levels == -1) {
					levels = 1;
				}
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
				char * anim = building->Class->AnimData[building->UpgradeLevel].Anim;
				if (stricmp(anim, Class->GraphicName) != 0) {
					strncpy(anim, Class->GraphicName, sizeof(building->Class->AnimData[0].Anim));
				}
#endif
				while (levels) {
					building->Add_Upgrade();
					levels--;
				}
				building->Upgrades[building->UpgradeLevel - 1] = Class;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (building->House) BuildingIndex::SuperMembership(*building->House,*building,true);
				// Only the installed slot owns an animation, not each level
				// skipped on the way to an explicit PowersUpToLevel.
				if (building->Class != Rule->WallTower)
					building->PlayNthAnim(BAnimType(building->UpgradeLevel - 1), building->HealthRatio <= Rule->ConditionYellow, false);
				AresIncome::Install(*building, building->UpgradeLevel - 1);
				GameExtensions::Units::UpgradeHub(*building);
                if(building->House)GameExtensions::Control::EventUpgrade(*building->House,*Class);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (Class->Requirements.Permanent && building->House) AresRequirements::Capture(*building, *building->House);
				BuildingIndex::Synchronize(building);
#endif
				recipient->AISupers();
				recipient->IsRecalcNeeded = true;
				if (Class->IsThreatRatingNode) {
					recipient->Activate_Threat_Node();
				}
				Delete_Me();
				return(true);
			}
		}

		return(false);
	}

	if (Class->IsLaserFence) {
		if ((DirType(dir).As_Dir8() & 3) == FACING_E) {
			LaserFenceFrame = 8;
		} else {
			LaserFenceFrame = 12;
		}
	}

	if (ok && Class->IsLaserFencePost) {
		LaserFenceFrame = 0;
		BuildingClass * building = Map[coord.As_Cell()].Cell_Building();
		if (building != NULL && building->Class->IsLaserFence && Owner() == building->Owner()) {
			building->Delete_Me();
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Common::Engine::WorldChange change(*this, YR::Common::ObjectEvent::EnteredWorld);
	GameExtensions::RuleViews::BuildingEntry placing(ScenarioInit ? nullptr : this);
#endif
	if (BASECLASS::Unlimbo(coord, dir)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (IsActive) GameExtensions::RuleViews::ObstacleChanged(*this,Get_Cell(),false);
		if (IsActive && GameExtensions::WaterArt::active) GameExtensions::WaterArt::Change(*this,Get_Cell(),false);
#endif
		if (Class->IsCloakGenerator) {
			House->HasCloakGenerator = true;
		}

		if (!IsActive) {
			return(true);
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!House->Is_Human_Player() && !House->Class->IsMultiplayPassive &&
			GameExtensions::Battle::BuildingEntry(YR_B_REPAIR_ENTRY,this,Session.Type!=GAME_NORMAL)) {
#else
		if (Session.Type != GAME_NORMAL && !House->Is_Human_Player() && !House->Class->IsMultiplayPassive) {
#endif
			IsToRepair = true;
		}

		if (Scen->Special.IsFogOfWar) {
			if (Should_Fog()) {
				Make_Fogged();
			}
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!DeliveryNoBase && Class->FactoryRules.ExtendsBase((Class->UndeploysInto == NULL || !Class->ResourceGatherer) && !IsStrange())) {
			Reserve_Base_Area();
#else
		if ((Class->UndeploysInto == NULL || !Class->ResourceGatherer) && !IsStrange()) {
			Reserve_Base_Area();
#endif
		}

		int width = Class->Width();
		int height = Class->Height();
		Cell cell = coord.As_Cell();

		for (int y = 0; y < height + 2; y++) {
			for (int x = 0; x < width + 2; x++) {
				CellClass * cptr = &Map[Cell(x, y) + (cell - Cell(1,1))];
				cptr->AdjacentObjectCount++;
			}
		}

		House->Recalc_Center();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (auto* foundation = GameExtensions::Site::Order(*this))
			ProductionIndex::ClockChanged(*foundation);
		else
#endif
			House->Active_Add(this);
		House->IsRecalcNeeded = true;
		LastStrength = 0;

		if ((!IsDiscoveredByPlayer && Map[coord].IsVisible) || Session.Type != GAME_NORMAL) {
			Revealed(PlayerPtr);
		} else if (Class->LightIntensity != 0) {
			if (LightSource == NULL) {
				LightSource = new LightSourceClass(Center_Coord(), Class->LightVisibility, Class->LightIntensity, Class->LightRedTint, Class->LightGreenTint, Class->LightBlueTint);
			}
			LightSource->Enable();
		}

		if (Class->IsLaserFencePost && !ScenarioInit) {
			if (IsActive && !IsInLimbo) {
				Connect_Laser_Fence(FACING_N);
				Connect_Laser_Fence(FACING_E);
				Connect_Laser_Fence(FACING_S);
				Connect_Laser_Fence(FACING_W);
				Toggle_Laser_Fence_Post(true);
			}
		}

		if (!House->Is_Human_Player()) {
			Revealed(House);
		}

		if (IsOwnedByPlayer) {
			Map.PowerClass::IsToRedraw = true;
			Map.Flag_To_Redraw();
		}

		if (Class->NaturalParticleSystem != NULL && ParticleSystems[2] == NULL
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			&& GameExtensions::Battle::BuildingEntry(YR_B_NATURAL,this,true)
#endif
		) {
			Coord sysloc = Class->NaturalParticleLocation;
			ParticleSystems[2] = new ParticleSystemClass(Class->NaturalParticleSystem, PositionCoord + sysloc, &Map[Get_Coord()], NULL, COORD_NONE, NULL);
		}

		if (Class == Rule->WallTower) {
			cell = Map[coord].Fetch_CellID();
			Map[cell + Cell(1, 0)].Wall_Update();
			Map[cell + Cell(-1, 0)].Wall_Update();
			Map[cell + Cell(0, 1)].Wall_Update();
			Map[cell + Cell(0, -1)].Wall_Update();
		}

		if (Gate_Axis(Class,true)) {
			cell = Map[coord].Fetch_CellID();
			Map[cell + Cell(-1, 0)].Wall_Update();
			Map[cell + Cell(3, 0)].Wall_Update();
		}

		if (Gate_Axis(Class,false)) {
			cell = Map[coord].Fetch_CellID();
			Map[cell + Cell(0, -1)].Wall_Update();
			Map[cell + Cell(0, 3)].Wall_Update();
		}

		if (Class->HasSpotlight) {
			BuildingLight = new BuildingLightClass(this);
		}

		IsLeader = false;
		if (Class->ToBuild != RTTI_NONE) {
			FUN_00448070(false);
		}

		if (Rule->BuildConst.Is_In_List(Class)) {
			House->ConYards.Add(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			House->Bias_Base_Spawn();
#endif
		}
		if (Class->IsCanUnitRepair) {
			House->UnitRepairStations.Add(this);
		}
		if (Class->Grinding) {
			House->Grinders.Add(this);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (IsAbsorbAllowed() && !Class->Tunnel.ID) {
#else
		if (IsAbsorbAllowed()) {
#endif
			House->Absorbers.Add(this);
		}
		if (Class->Bunker) {
			House->Bunkers.Add(this);
		}
		if (Class->CanBeOccupied && Class->Level > -1) {
			House->Occupiables.Add(this);
		}
		if (Class->Cloning) {
			House->CloningVats.Add(this);
		}
		if (Class->SecretLab) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!ScenarioInit) AresRequirements::PickBoon(*this, false);
#endif
			House->SecretLabs.Add(this);
		}
		if (Class->PsychicDetectionRadius > 0) {
			House->PsychicDetectionBuildings.Add(this);
		}
		if (Class->FactoryPlant) {
			House->FactoryPlants.Add(this);
			House->CalculateCostMultipliers();
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// The physical roster also contains unpaid foundations. Only the
		// superweapon membership follows it before activation.
		if (House->Buildings.Add(this)) BuildingIndex::SuperMembership(*House,*this,true);
#else
		House->Buildings.Add(this);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AresPowers::Refresh(*this);
		if (Class->IsFirestormWall) AresFirestorm::Links(Get_Cell(), this);
#endif

		if (!House->Is_Human_Player()) {
			House->Base.Mark_Node_Placed(this);
		}

		if (Class->ToBuild != RTTI_NONE) {
			House->Update_Factories(Class->ToBuild, Class->Naval, 0);
		}

#if defined(YR_ZEP_BENCHMARK)
		ZepBenchmark::BuildingEvent(*this, true);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		change.Commit();
#endif
		return(true);
	}
	return(false);
}

extern FacingType DAT_00818CB8[4];

// FUNCTION: GAMEMD 0x004415F0
void BuildingClass::Do_Destruction(TechnoClass * last_contact, TechnoClass * source, bool forced, Cell const * offset)
{
	Remove_Damage_Fires();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Clear_Radar_Viewers();
	SpiedBy = 0;
#else
	if (SpiedBy) {
		SpiedBy = 0;
		if (Class->IsRadar) {
			Update_Radar_Spied();
		}
	}
#endif

	if (Class->IsCloakGenerator) {
		Disable_Cloak_Generator();
		CurrentCloakRadius = 1;
		Cloaking_AI(true);
	}

	if (Class->IsLaserFencePost) {
		Update_Laser_Fence_Connections(true);
	}

	if (Class->RevealToAll && !House->Is_Player_Control()) {
		vt_entry_48C(0, 0, 1, PlayerPtr);
	}

	if (Techno_Type_Class()->DieSound.Count() == 0) {
		VocClass::PlayIndexAtPos(Rule->BuildingDieSound, PositionCoord, 0);
	}

	if (Class->Width() >= 2 && Class->Height(false) >= 2) {
		if (Class->Width() > 2) {
			Random_Pick(0, Class->Width() - 2);
		}
		if (Class->Height(false) > 2) {
			Random_Pick(0, Class->Height(false) - 2);
		}
		if (Percent_Chance(50)) {
			SmudgeTypeClass::Scorch_The_Ground(Coord(PositionCoord.As_Cell()), 100, 100, true);
		} else {
			SmudgeTypeClass::Crater_The_Ground(Coord(PositionCoord.As_Cell()), 100, 100, true);
		}
	}

	while (*offset != REFRESH_EOL) {
		Coord pos;
		Coord coord(0, 0, 0);
		Cell cell = Render_Coord().As_Cell() + *offset++;
		if (Class->Explosion.Count() > 0) {
			coord.Z = PositionCoord.Z;
			Coord ccoord = cell;
			pos = coord + Coord_Scatter(ccoord, CELL_LEPTON / 4);
			new AnimClass(Class->Explosion.Pick(Scen->RandomNumber), pos, Random_Pick(0, 3), 1, (ShapeFlags_Type)0x600, 0, false);
		}
	}

	if (Class->IsExploding) {
		for (int i = 0; i < 4; i++) {
			Coord coord = Adjacent_Coord_With_Height(PositionCoord, DAT_00818CB8[i]);
			if (Map[coord].Overlay != OVERLAY_NONE) {
				if (OverlayTypes[Map[coord].Overlay]->IsExplosive) {
					new AnimClass(AnimTypes[AnimTypeClass::From_Name("FIRE3")], coord, Random_Pick(1, 3) + 3, 1, (ShapeFlags_Type)0x600, 0, false);
				}
			}
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AresIncome::DestroyStock(*this);
#else
	while (Storage.Get_Total_Amount() >= 1.0f) {
		int slot = Storage.First_Used_Slot();
		Storage.Decrease_Amount(1.0f, slot);
		House->Tiberium.Decrease_Amount(1.0f, slot);
		Coord coord = Coord_Scatter(PositionCoord, Random_Pick(CELL_LEPTON, 3 * CELL_LEPTON), true);
		Map[coord].Place_Tiberium((TiberiumType)slot, 1);
	}
#endif

	int shakes = Class->Cost_Of(House) / Rule->ShakeScreen;
	if (shakes > 0) {
		Shake_The_Screen(shakes);
	}

	if (Get_Mission() == MISSION_DECONSTRUCTION || Class->IsExploding) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Take_Damage retires the original building immediately for a positive
		// countdown. Zero defers cleanup to a later building AI tick.
		CountDown = Class->IsExploding && Class->Fort.Destroyed.Enabled() ? 1 : 0;
#else
		CountDown = 0;
#endif
		Animation.Set_Rate(0);
	} else {
		CountDown = 8;
	}

	if (Class->DestroyAnim.Count() > 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AnimTypeClass const * type = Class->DestroyAnim.Random_Pick(Scen->RandomNumber);
#else
		AnimTypeClass const * type = Class->DestroyAnim.Pick(Scen->RandomNumber);
#endif
		if (type != NULL) {
			AnimClass * anim = new AnimClass(type, Render_Coord(), 0, 1, (ShapeFlags_Type)0x600, 0, false);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			anim->Owner = House;
			if (House && !Techno_Type_Class()->Palette) {
				anim->LightConvert = GetRemapColour();
				anim->LightConvertIndex = House->Scheme;
			}
#endif
			if (Techno_Type_Class()->Palette != NULL) {
				anim->LightConvert = GetRemapColour();
				if (Class->PaletteFile[0]) {
					strncpy(anim->PaletteName, Class->PaletteFile, 32);
				}
			}
		}
	}

	DynamicVectorClass<ParticleSystemTypeClass const *> list;
	for (int i = Techno_Type_Class()->DestroyParticleSystems.Count() - 1; i >= 0; i--) {
		if (Techno_Type_Class()->DestroyParticleSystems[i]->BehavesLike == 0) {
			list.Add(Techno_Type_Class()->DestroyParticleSystems[i]);
		}
	}

	if (ParticleSystems[7] == NULL && list.Count() > 0 && Get_Height_AGL() > -10) {
		Coord off = Techno_Type_Class()->DestroySmokeOffset;
		ParticleSystems[7] = new ParticleSystemClass(list[Random_Pick(0, list.Count() - 1)], PositionCoord + off, NULL, this, COORD_NONE, NULL);
	}

	Strength = 0;
	if (forced) {
		IsSurvivorless = true;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->Tunnel.ID) Kill_Cargo(source); // Only the final entrance still owns occupants.
#endif
	Drop_Debris(WhomToRepay);
	Kill_Cargo(source);
}

// FUNCTION: GAMEMD 0x00441F60
void BuildingClass::AfterDestruction(void)
{
	ShapeSet const * shape;
	int frame;

	if (Class->FUN_0045F160(&shape, &frame)) {
		Cell const * offset = Occupy_List();
		Cell origin = Render_Coord();

		while (*offset != REFRESH_EOL) {
			Cell newcell = origin + *offset++;
			CellClass * cellptr = &Map[newcell];
			cellptr->Register_For_Redraw();
			cellptr->Overlay = (OverlayType)0xef;
			cellptr->Rubble = NULL;
			cellptr->Recalc_Attributes(-1);
			Map.Update_Cell_Zone(cellptr->CellID);
			Map.Update_Cell_Subzones(cellptr->CellID);
			cellptr->BecomeUntargetable();
		}

		CellClass * cellptr = &Map[origin];
		cellptr->Rubble = Class;
		Rect area = Union(cellptr->Overlay_Render_Rect(), cellptr->Overlay_Shadow_Render_Rect());
		TacticalMap->Register_Dirty_Area(area - TacticalRect.TopLeft, false);
		TacticalMap->Flag_Cell(Map[origin]);
	}

	if (Class->CrateBeneath) {
		Cell cell = Render_Coord().As_Cell();
		if (Class->CrateBeneathIsMoney) {
			Map.PlacePowerupCrate(cell, 0);
		} else {
			Map.PlacePowerupCrate(cell, 20);
		}
	}
}

// FUNCTION: GAMEMD 0x00442230
ResultType BuildingClass::Take_Damage(int & damage, int distance, WarheadTypeClass const * warhead, TechnoClass * source, bool forced, bool no_crew, HouseClass * house)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!forced && Class->IsFirestormWall && House->FirestormDefenseActivated) {
		AresFirestorm::Drain(*House, damage);
		damage = 0;
		return RESULT_NONE;
	}
#endif
	ResultType res = RESULT_NONE;

	if (this != source || source->Techno_Type_Class()->DamageSelf
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		|| (warhead && GameExtensions::WarheadPolicy::AllowDamageOnSelf(warhead))
#endif
		) {
		float healthratio = HealthRatio;
		int shapenum = Shape_Number();

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		if (source != NULL && !IsStrange()) {
			House->LATime = Frame;
			House->LAEnemy = source->Owner_HouseClass()->HeapID;
			Base_Is_Attacked(source);
		}
#endif

		Cell const * offset = Occupy_List(false);
		DynamicVectorClass<TechnoClass *> contacts;
		int i;
		for (i = 0; i < RadioLinkCount(); i++) {
			TechnoClass * link = FUN_0065AD30(i);
			if (link != NULL) {
				contacts.Add(link);
			}
		}

		if (Class->IsLaserFence && !forced) {
			return(RESULT_NONE);
		}

		if (Class->IsBridgeRepairHut && Class->IsImmune) {
			return(RESULT_NONE);
		}

		if (Strength != 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const int healthBefore=Strength;
			const auto* attacker = source ? source->Owner_HouseClass() : house;
			const YR::Common::Combat::Engine::Identity responseSource(
				source && GameExtensions::Battle::Enabled(YR_B_TRIGGER_PLAN) ? source : nullptr);
#endif
			res = BASECLASS::Take_Damage(damage, distance, warhead, source, forced, no_crew, house);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (source && !responseSource.Matches(source)) source=nullptr;
#endif
			if (!IsActive) {
				return(res);
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Damage can be absorbed, turn into healing or remove its source.
			if (res != RESULT_NONE && res != RESULT_ALREADY_DESTROYED && Strength < healthBefore &&
				attacker && House && !House->Is_Ally(attacker) && !IsStrange() &&
				GameExtensions::Battle::Provokes(YR_B_RESPONSE_BASE,*this,source,warhead)) {
				House->LATime = Frame;
				House->LAEnemy = attacker->HeapID;
				if (source) Base_Is_Attacked(source);
			}
			if (source && Strength>0 && Strength<healthBefore && House && !House->Is_Human_Player() &&
				source->House && !House->Is_Ally(source->House) && GameExtensions::Phase3Rules::SiegeThreshold())
				SiegeHit=Frame;
#endif
			switch (res) {
				case RESULT_ALREADY_DESTROYED:
					return(res);

				case RESULT_DESTROYED:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					AresPrism::Cancel(*this);
					if (!warhead || !warhead->SuppressUnitLost) Death_Announcement(source);
#endif
					if (BunkerLinkedItem != NULL) {
						contacts.Delete(BunkerLinkedItem);
						UnloadBunker();
					}
					if (CaptureManager != NULL) {
						CaptureManager->FreeAll();
					}
					if (LocomotorTarget != NULL) {
						ReleaseLocomotor(true);
					}
					for (i = 0; i < contacts.Count(); i++) {
						TechnoClass * tech = contacts[i];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (Class->IsHelipad && tech->Fetch_RTTI()==RTTI_AIRCRAFT &&
							GameExtensions::FlightPath::For(tech->TClass).scramble) {
							auto& plane=*static_cast<AircraftClass*>(tech);
							plane.QueueUpToEnter=nullptr;
							if (plane.DockNowHeadingTo==this) plane.DockNowHeadingTo=nullptr;
							Transmit_Message(RADIO_RUN_AWAY,&plane);
							continue;
						}
#endif
						if (Distance_To(tech) >= CELL_LEPTON && !Class->IsHelipad) {
							Transmit_Message(RADIO_RUN_AWAY, tech);
							tech->QueueUpToEnter = NULL;
						} else {
							int strength = tech->Techno_Type_Class()->MaxStrength * 10;
							tech->Take_Damage(strength, 0, Rule->C4Warhead, NULL, true, true, NULL);
						}
					}
					contacts.Delete_All();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					{
					const auto loss=GameExtensions::Modules::LossFor(Class,warhead);
					if (Class->CanBeOccupied && (loss.flags & YR_LOSS_NO_OCCUPANTS)) {
						if (Occupants.Count()) KillOccupants(source);
					} else
#endif
					if (Class->CanBeOccupied) {
						FUN_00457DE0(false, false);
					}
					if (LightSource != NULL) {
						LightSource->Disable(false);
					}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					GameExtensions::Modules::CrewScope suppression(*this,loss.flags);
#endif
					Do_Destruction(NULL, source, forced, offset);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					}
#endif
					if (CountDown > 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (AresDefence::Replace(*this, false)) break;
#endif
						Delete_Me();
						AfterDestruction();
					}
					break;

				case RESULT_HALF:
					if (ParticleSystems[2] != NULL) {
						ParticleSystems[2]->SpawnFrames *= 1.5f;
					}

				case RESULT_MAJOR:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (Techno_Type_Class()->DamageSound == -1 && GameExtensions::RuleViews::DamageSound(Class)) {
#else
					if (Techno_Type_Class()->DamageSound == -1) {
#endif
						VocClass::PlayIndexAtPos(Rule->BuildingDamageSound, PositionCoord, 0);
					}
					while (*offset != REFRESH_EOL) {
						Cell cell = Get_Cell() + Cell(*offset++);
						Coord coord(cell);
						coord.Z = Map.Get_Height_GL(coord);
						if (warhead->IsSparky) {
							AnimClass * anim = NULL;
							switch (Random_Pick(0, 5 + Class->Height(false) + Class->Width())) {
								case 1:
								case 2:
								case 3:
								case 4:
								case 5:
									anim = new AnimClass(Rule->OnFire[0], Coord_Scatter(coord, 3 * CELL_LEPTON / 8, false), 0, Random_Pick(1, 3), (ShapeFlags_Type)0x600, 0, false);
									break;

								case 6:
								case 7:
								case 8:
									anim = new AnimClass(Rule->OnFire[1], Coord_Scatter(coord, 3 * CELL_LEPTON / 8, false), 0, Random_Pick(1, 3), (ShapeFlags_Type)0x600, 0, false);
									break;

								case 9:
									anim = new AnimClass(Rule->OnFire[2], Coord_Scatter(coord, 3 * CELL_LEPTON / 8, false), 0, 1, (ShapeFlags_Type)0x600, 0, false);
									break;
							}
							if (anim) {
								anim->Attach_To(this);
							}
						}
					}
					break;

				default:
					break;
			}
		}

		if (!IsActive) {
			return(RESULT_DESTROYED);
		}

		if (source != NULL && res != RESULT_NONE) {
			if (!Class->IsInsignificant && !IsStrange()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if ((!warhead || warhead->Malicious || !Class->UndeploysInto || !Class->ResourceGatherer) &&
					GameExtensions::Battle::Provokes(YR_B_RESPONSE_ALERT,*this,source,warhead)) House->Attacked(this);
#else
				House->Attacked(this);
#endif
			}
			WhoLastHurtMe = source->Owner_HouseClass()->HeapID;
			if (CurrentMission != MISSION_DECONSTRUCTION &&
				!House->Is_Ally(source) &&
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				GameExtensions::Battle::ControlTarget(YR_B_CONTROL_RETURN_FIRE,*this,source) &&
				GameExtensions::Battle::Provokes(YR_B_RESPONSE_RETALIATE,*this,source,warhead) &&
#endif
				Get_Class_Weapon_Data(0)->Weapon != NULL &&
				!Get_Class_Weapon_Data(0)->Weapon->Bullet->IsAntiAircraft &&
				(TarCom == NULL || !IsCloseEnoughToAttack(TarCom))) {
				if (source->Fetch_RTTI() != RTTI_AIRCRAFT && (!House->Is_Human_Player() || Rule->IsSmartDefense)) {
					Assign_Target(source);
				} else if (!PrimaryFacing.Is_Rotating() && IsPowerOnline()) {
					PrimaryFacing.Set_Desired(Random_Dir(DIR_N, DIR_MAX));
				}
			}
		}

		if (res != RESULT_NONE) {
			Set_Anim_Damage_State(HealthRatio <= Rule->ConditionYellow);
		}

		if (shapenum != Shape_Number()) {
			IsToDisplay = true;
			Set_Anim_Damage_State(HealthRatio <= Rule->ConditionYellow);
		}
	}

	return(res);
}

// FUNCTION: GAMEMD 0x00442C40
void BuildingClass::Init(void)
{
	BASECLASS::Init();
	if (House != NULL) {
		WhoLastHurtMe = House->Class->House;
		House->Tracking_Add(this);
	}
	if (Class != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		EstimatedHealth = Strength = GameExtensions::Modules::InitialStrength(*Class);
		IsCloakable = Class->IsCloakable;
#else
		EstimatedHealth = Strength = Class->MaxStrength;
#endif
		if (Class->InitialAmmo == -1) {
			Ammo = Class->MaxAmmo;
		} else {
			Ammo = Class->InitialAmmo;
		}
		PrimaryFacing.Set_ROT(Class->ROT);
		if (Class->Get_Buildup_Data() == NULL) {
			IsAllowedToSell = false;
		} else {
			Class->Free_Buildup_Data();
			HasBuildupData = true;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (House && (House->Class->Starts_Veteran(Class->HeapID) ||
			(House->WarFactoryInfiltrated && !Class->Naval && Class->IsTrainable && Class->UndeploysInto))) {
#else
		if (House != NULL && House->WarFactoryInfiltrated && !Class->Naval && Class->IsTrainable && Class->UndeploysInto != NULL) {
#endif
			Veterancy.Set_Veteran(true);
		}
	}
	if (Class != NULL && Class->SecretLab) {
		DAT_008B41E0.Add(this);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class && House) AresFactories::Promote(*this, *Class);
#endif
}

// FUNCTION: GAMEMD 0x00442D90
void BuildingClass::Drop_Debris(AbstractClass * source)
{
	Cell const * offset;
	Cell cell;

	cell = Get_Cell();
	offset = Occupy_List();
	int odds = 2;
	if (WhomToRepay != NULL) odds -= 1;
	if (IsCaptured) odds += 6;
	int count = How_Many_Survivors();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->Tunnel.ID && Cargo.Is_Something_Attached()) Kill_Cargo(As_Techno(source));
#endif

	if (IsAbsorbAllowed() && Cargo.How_Many() > 0) {
		FootClass * passenger = Cargo.Detach_Object();
		do {
			if (passenger != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (Class->CustomFoundation && *offset == REFRESH_EOL) offset = Occupy_List();
#endif
				Cell const & off = *offset++;
				Cell newcell = cell + off;
				Coord newcoord = Coord(newcell) + Coord(0, 36, 0);
				if (passenger->Fetch_RTTI() == RTTI_UNIT) {
					newcoord = Map[newcoord].Center_Coord();
				} else {
					newcoord = Map[newcoord].Closest_Free_Spot(newcoord);
				}
				ScenarioInit++;
				passenger->IsOnBridge = IsOnBridge;
				Coord position = PositionCoord;
				position.Z = Get_Cell_Ptr()->Center_Coord().Z;
				if (!IsSurvivorless && passenger->Unlimbo(position, PrimaryFacing.Current().As_Dir256())) {
					if (!passenger->CountedAsOwnedSpecial) {
						passenger->House->CurInfantry++;
						passenger->CountedAsOwnedSpecial = true;
					}
					passenger->Absorbed = false;
					passenger->Scatter(COORD_NONE, true);
					if (!House->Is_Human_Player()) passenger->QueueMission(MISSION_HUNT, false);
				} else {
					passenger->RegisterDestruction(As_Techno(source));
					passenger->Delete_Me();
				}
				ScenarioInit--;
				passenger = Cargo.Detach_Object();
			}
		} while (passenger != NULL);
	}
	if (count == 0) return;
	while (*offset != REFRESH_EOL) {
		Cell const & off = *offset++;
		Cell newcell = cell + off;
		CellClass const * cellptr = &Map[newcell];

		if (!House->IsToDie && count > 0) {
			if (Random_Pick(0, odds) == 1) {
				InfantryClass * i = NULL;
				const InfantryTypeClass * typ = Crew_Type();
				if (typ != NULL) i = new InfantryClass(typ, House);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (i) DebugString("Creating survivor type '%s' from building type '%s'\n", (char *)i->Class->GivenName, (char *)Class->GivenName);
#else
				DebugString("Creating survivor type '%s' from building type '%s'\n", (char *)i->Class->GivenName, (char *)Class->GivenName);
#endif
				if (i != NULL) {
					if (HasBuildupData && i->Class->IsNominal) i->IsTechnician = true;
					ScenarioInit++;
					Coord newcoord = Coord(newcell) + Coord(0, 36, 0);
					newcoord = Map[newcoord].Closest_Free_Spot(newcoord);

					if (newcoord != COORD_NONE && i->Unlimbo(newcoord, DIR_N)) {
						DebugString("Survivor unlimbo OK\n");
						count--;
						i->Strength = Random_Pick(5, i->Class->MaxStrength);
						i->Scatter(COORD_NONE, true);
						if (source != NULL && !House->CanOverpower(source)) {
							i->QueueMission(MISSION_ATTACK, false);
							i->Assign_Target(source);
						} else {
							if (House->Is_Human_Player()) {
								i->QueueMission(MISSION_MOVE, false);
							} else {
								i->QueueMission(MISSION_HUNT, false);
							}
						}
					} else {
						delete i;
					}
					ScenarioInit--;
				}
			}
		}

		if (cellptr->Is_Clear_To_Move(SPEED_TRACK, true, true)) {

			if (Percent_Chance(50)) {
				SmudgeTypeClass::Scorch_The_Ground(Coord(Coord_Scatter(newcell, CELL_LEPTON / 2, false).As_Cell()));
			} else {
				SmudgeTypeClass::Crater_The_Ground(Coord(Coord_Scatter(newcell, CELL_LEPTON / 2, false).As_Cell()));
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00443410
bool BuildingClass::Active_Click_With(ActionType action, ObjectClass * object, bool)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (action != ACTION_DETONATE && !YR::Common::Orders::CanOrder(*this)) return false;
	if (PlanningNodeClass::PlanningModeActive && action != ACTION_ATTACK &&
		GameExtensions::TechnoFeatures(PH_BUILDING_WAYPOINTS)) return true;
	if (action == ACTION_ENTER && Class->Fort.Trench[0] && object && object->Fetch_RTTI() == RTTI_BUILDING) {
		Player_Assign_Mission(MISSION_ENTER, object, NULL, NULL);
		return true;
	}
#endif
	if (action == ACTION_ATTACK) {
		if (object != NULL) {
			Player_Assign_Mission(MISSION_ATTACK, object, NULL, NULL);
			return(true);
		}
		return(true);
	}

	if (action == ACTION_SELF) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if ((GameExtensions::RuleViews::CanDeployFire(Class) && !Has_Deploy_Occupants() && !IsAbsorbAllowed()) ||
			(PlayerPtr != House && GameExtensions::Garrison::Controls(*this, PlayerPtr))) {
			Player_Assign_Mission(MISSION_UNLOAD, object, NULL, NULL);
			return true;
		}
#endif
		if (Class->ToBuild != RTTI_NONE) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Primary selection and passenger evacuation are separate commands.
			if (!IsLeader) OutList.Add(EventClass(Owner(), EventClass::PRIMARY, TargetClass(this)));
			return true;
#else
			OutList.Add(EventClass(Owner(), EventClass::PRIMARY, TargetClass(this)));
#endif
		}
		if (Class->GapGenerator) {
			Player_Assign_Mission(MISSION_UNLOAD, object, NULL, NULL);
		}
		if (IsAbsorbAllowed()) {
			Player_Assign_Mission(MISSION_UNLOAD, object, NULL, NULL);
		}
		if (GetOccupantCount() > 0) {
			Player_Assign_Mission(MISSION_UNLOAD, object, NULL, NULL);
			return(true);
		}
		return(true);
	}

	if (action == (ActionType)0x37) {
		OutList.Add(EventClass(AttachedBomb->OwnerHouse->HeapID, EventClass::DETONATE, TargetClass(this)));
	} else if (action == ACTION_MOVE) {
		RTTIType build = Class->ToBuild;
		if (build != RTTI_INFANTRYTYPE && build != RTTI_UNITTYPE && build != RTTI_AIRCRAFTTYPE) {
			OutList.Add(EventClass(Owner(), EventClass::ARCHIVE, TargetClass(this), TargetClass(object)));
		} else {
			Cell cell = object->Center_Coord().As_Cell();
			Assign_Rally_Point(cell, true);
		}
		return(true);
	}

	return(true);
}

// FUNCTION: GAMEMD 0x004436F0
bool BuildingClass::Active_Click_With(ActionType action, Cell const & cell, Cell const & cell2, bool)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!YR::Common::Orders::CanOrder(*this)) return false;
	if (PlanningNodeClass::PlanningModeActive && action != ACTION_ATTACK &&
		GameExtensions::TechnoFeatures(PH_BUILDING_WAYPOINTS)) return true;
#endif
	if (action == ACTION_ATTACK) {
		Player_Assign_Mission(MISSION_ATTACK, &Map[cell], NULL, NULL);
		return(true);
	}

	if (action == (ActionType)6 || action == ACTION_MOVE) {
		bool blocked = false;
		if (Class->IsConstructionYard) {
			if (!House->Is_Human_Player() || !Yard_Repack_Enabled() ||
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				(MindControlledBy != NULL && !GameExtensions::TechnoFeatures(PH_ALLOW_DEPLOY_CONTROLLED_MCV))
#else
				MindControlledBy != NULL
#endif
			) {
				blocked = true;
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!blocked && (Class->UndeploysInto || Is_Move_Override())) {
			const bool undeploy = Class->UndeploysInto && !GameExtensions::TechnoFlag(Class, PH_NO_MANUAL_MOVE);
			// No valid move destination must never be interpreted as a sale.
			if (Assign_Rally_Point(cell, !undeploy, undeploy) && undeploy)
				OutList.Add(EventClass(Owner(), EventClass::SELL, TargetClass(this)));
		}
#else
		if (!blocked) {
			if (Class->UndeploysInto != NULL || Is_Move_Override()) {
				Assign_Rally_Point(cell, true);
			}
		}
		if (Class->UndeploysInto != NULL && !blocked) {
			OutList.Add(EventClass(Owner(), EventClass::SELL, TargetClass(this)));
		}
#endif
	}
	return(true);
}

// FUNCTION: GAMEMD 0x00443860
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool BuildingClass::Assign_Rally_Point(Cell const & cell, bool play_eva, bool undeploy)
#else
void BuildingClass::Assign_Rally_Point(Cell const & cell, bool play_eva)
#endif
{
	Cell nearbyloc;
	SpeedType speed = SPEED_FOOT;
	MZoneType mzone = MZONE_NORMAL;

	bool underbridge = Map[cell].IsUnderBridge;

	if (Class->ToBuild == RTTI_AIRCRAFTTYPE) {
		speed = SPEED_WINGED;
		mzone = MZONE_FLYER;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->Naval || Class->Speed == SPEED_FLOAT) {
#else
	if (Class->Naval) {
#endif
		speed = (SpeedType)6;
		mzone = (MZoneType)4;
	}

	Coord here = Position;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// The packed vehicle travels to this point. A silent default rally point
	// from Grand_Opening still belongs to the factory and uses its own rules.
	if (undeploy && Class->UndeploysInto) {
		speed = Class->UndeploysInto->Speed;
		mzone = Class->UndeploysInto->MZone;
		if (unsigned(speed) >= SPEED_COUNT || unsigned(mzone) >= MZONE_COUNT) return false;
	} else if (const auto* p=GameExtensions::RuleViews::BuildingPolicy(Class)) {
		if (p->speed>=0 && p->speed<SPEED_COUNT) speed=SpeedType(p->speed);
		if (p->zone>=0 && p->zone<MZONE_COUNT) mzone=MZoneType(p->zone);
	}
	Cell originCell = here.As_Cell();
	int zone = Map.Get_Cell_Zone(&originCell, mzone, underbridge);
#else
	int zone = Map.Get_Cell_Zone(&here.As_Cell(), mzone, underbridge);
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::RuleViews::DirectRally() && Map.In_Radar(cell)) nearbyloc=cell;
	else
#endif
	nearbyloc = Map.Nearby_Location(cell, speed, zone, mzone, underbridge, Point2D(1, 1), false, false, false, true, Cell(0, 0), false, false);

	if (nearbyloc != CELL_NONE) {
		OutList.Add(EventClass(Owner(), EventClass::ARCHIVE, TargetClass(this), TargetClass(&Map[nearbyloc])));
	} else if (Class->IsConstructionYard && House->Is_Human_Player() && Yard_Repack_Enabled() &&
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		(MindControlledBy == NULL || GameExtensions::TechnoFeatures(PH_ALLOW_DEPLOY_CONTROLLED_MCV))
#else
		MindControlledBy == NULL
#endif
	) {
		OutList.Add(EventClass(Owner(), EventClass::ARCHIVE, TargetClass(this), TargetClass(&Map[Center_Coord()])));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		return true;
#else
		return;
#endif
	}
	if (play_eva && House->Is_Player_Control() && !Class->IsConstructionYard && !Class->ResourceDestination) {
		VoxClass::Play("EVA_NewRallyPointEstablished", -1, -1);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return nearbyloc != CELL_NONE;
#endif
}

// FUNCTION: GAMEMD 0x00443B90
void BuildingClass::Assign_Target(AbstractClass * target)
{
	if (CurrentMission == MISSION_DECONSTRUCTION) goto none;
	if (!IsPowerOnline()) {
none:
		target = NULL;
	} else if (target != NULL && PrimaryWeapon != NULL && !PrimaryWeapon->Bullet->IsAntiAircraft && !IsCloseEnoughToAttack(target)) {
		BASECLASS::Assign_Target(NULL);
		if (Class->IsTickTank || Class->IsArtillary) {
			if (!House->Is_Human_Player() && !IsUnderEMP()) {
				QueueMission(MISSION_DECONSTRUCTION, false);
				Commence();
			}
		}
		return;
	}
	BASECLASS::Assign_Target(target);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// RADIO_HELLO assigns the first vacant link. An ordinary building has a
// radio link too, so it must also be a helipad with a real docking offset.
static int Independent_Dock(const BuildingClass& pad, const AircraftTypeClass& plane)
{
	if (!pad.Class || !pad.Class->IsHelipad || (plane.Dock.Count() && !plane.Dock.Is_In_List(pad.Class))) return -1;
	for (int i = 0; i < pad.RadioLinkCount() && i < pad.Class->NumberOfDocks && i < pad.Class->DockingOffsets.Length(); ++i)
		if (!pad.RadioLinks[i]) return i;
	return -1;
}

bool GameExtensions::LineJob::HasDock(BuildingClass& site, const TechnoTypeClass& type)
{
	return type.Fetch_RTTI() != RTTI_AIRCRAFTTYPE || AirportExit::Proxy(&type) ||
		Independent_Dock(site, static_cast<const AircraftTypeClass&>(type)) >= 0;
}

bool GameExtensions::LineJob::ReleasePlane(BuildingClass& site,TechnoClass& product)
{
	// Never redirect a paid local order to the map edge or another pad.
	auto* plane = static_cast<AircraftClass*>(&product);
	const int dock = Independent_Dock(site, *plane->Class);
	if (dock < 0 || site.House->IonSensitivesShouldBeOffline()) return false;
	const Coord position = site.Center_Coord() + site.Class->DockingOffsets[dock];
	plane->Set_Height(0);
	++ScenarioInit;
	const bool placed = plane->Unlimbo(position, Dir256(GameExtensions::RuleViews::AircraftPose(*plane,&site,true,plane->Pose_Dir())));
	--ScenarioInit;
	if (!placed) return false;
	if (site.RadioLinks[dock] || site.Transmit_Message(RADIO_HELLO, plane) != RADIO_ROGER) {
		plane->Limbo();
		return false;
	}
	plane->IsInPlayfield = true;
	site.Transmit_Message(RADIO_TETHER, plane);
	plane->Set_Coord(site.Docking_Coord(plane));
	plane->DockNowHeadingTo = &site;
	if (site.ArchiveTarget && !plane->Class->IsAirportBound) {
		plane->Assign_Destination(site.ArchiveTarget);
		plane->QueueMission(MISSION_MOVE, false);
	}
	return true;
}
#endif

// FUNCTION: GAMEMD 0x00443C60
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static void PlayFactoryExit(BuildingClass& site,const TechnoClass* product,bool infantry=false)
{
	const bool damaged=site.HealthRatio<=Rule->ConditionYellow;
	const auto* type=product ? product->Techno_Type_Class() : nullptr;
	const bool roof=type && GameExtensions::RuleViews::ThroughRoof(type,type->JumpJet || type->BalloonHover);
	if (infantry) {
		const int play=GameExtensions::B2::Choose(YR_B2_EXIT_ANIM,site.Class->Fetch_Heap_ID(),
			type ? type->Fetch_Heap_ID() : -1,roof,0,-1);
		// Legacy providers used production admission as the implicit opt-in.
		if (play<0 ? !ProductionAdmission::Enabled() : !play) return;
	}
	if (roof) {
		if (const auto* art=GameExtensions::RuleViews::RoofArt(site.Class)) {
			const bool occupied=site.Occupants.Count()>0;
			const char* name=occupied && *art->AnimGarrisoned ? art->AnimGarrisoned :
				damaged && *art->AnimDamaged ? art->AnimDamaged : art->Anim;
			// PlayAnim resolves this borrowed roof variant once before retiring idle.
			site.PlayAnim(name,BANIM_PRODUCTION,damaged,occupied,0);
			return;
		}
	}
	if (*site.Class->AnimData[BANIM_PRODUCTION].Anim) site.End_Anim(BANIM_IDLE);
	site.PlayNthAnim(BANIM_PRODUCTION,damaged,false,0);
}
#endif

static Dir256 ProducedHeading(AircraftClass& plane,BuildingClass& site)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Dir256(GameExtensions::RuleViews::AircraftPose(plane,&site,true,plane.Pose_Dir()));
#else
	return plane.Pose_Dir();
#endif
}

int BuildingClass::Exit_Object(TechnoClass * base, Cell preferred)
{
	if (!base) return(0);

	bool vehicleExit = Class->IsWeaponsFactory;
	bool infantryExit = Class->ToBuild == RTTI_INFANTRYTYPE || Class->IsHospital || Class->IsArmory || Class->Cloning;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Return the existing retry code before changing the product or the AI's
	// pending unit request. A construction mission can also be queued.
	if (base->Fetch_RTTI() == RTTI_UNIT && (vehicleExit || Class->ToBuild == RTTI_UNITTYPE) &&
		(CurrentMission == MISSION_CONSTRUCTION || MissionQueue == MISSION_CONSTRUCTION)) return 1;
	if (base->Fetch_RTTI()==RTTI_UNIT && GameExtensions::Airport::Restricted(*base->Techno_Type_Class()) &&
		Class->ToBuild==RTTI_AIRCRAFTTYPE) {
		if (!GameExtensions::Airport::Allows(*this,*base->Techno_Type_Class())) return 1;
		if (GameExtensions::AirportExit::Release(*this,*base)!=2) return 1;
		// A native airport Jumpjet bypasses the vehicle exit below. Only
		// consume its request after successful takeoff, never on a retry.
		if (GameExtensions::Airport::Native(*base->Techno_Type_Class())) {
			House->Update_Production_Mode(RTTI_UNIT);
			House->Clear_AI_Mobile_Request(base->Techno_Type_Class());
		}
		return 2;
	}
	const bool independent = (IndependentFactory && IndependentFactory->Get_Object() == base) ||
		(IndependentInfantry && IndependentInfantry->Get_Object() == base) ||
		(IndependentAircraft && IndependentAircraft->Get_Object() == base);
	if (independent && GameExtensions::LineJob::NeedsNearby(*this, *base->Techno_Type_Class())) {
		return GameExtensions::LineJob::ExitNearby(*this, *base) ? 2 : 1;
	}
	if (independent && base->Fetch_RTTI() == RTTI_INFANTRY) {
		// Select the barracks path locally without changing the building
		// type shared by every other producer.
		vehicleExit = false;
		infantryExit = true;
	}
	if (independent && base->Fetch_RTTI() == RTTI_AIRCRAFT)
		return GameExtensions::LineJob::ReleasePlane(*this,*base) ? 2 : 1;
	const bool wasInPlayfield = base->IsInPlayfield;
	const bool landDoor = vehicleExit && !Class->Naval && !Class->IsRefinery && !Class->IsWeeder;
	const auto notifyProduction = [&] {
		if (Class->IsHospital || Class->IsArmory || independent || AresFactories::IsCloner(*Class)) return;
		House->Update_Production_Mode(base->Fetch_RTTI());
		House->Clear_AI_Mobile_Request(base->Techno_Type_Class());
	};
#endif
	base->IsInPlayfield = true;

	AircraftClass * air = NULL;
	if (base->Fetch_RTTI() == RTTI_AIRCRAFT) {
		air = (AircraftClass *)base;
	}

	Cell cell;

	switch (base->Fetch_RTTI()) {

		case RTTI_AIRCRAFT:

			House->Update_Production_Mode(RTTI_AIRCRAFT);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			House->Clear_AI_Mobile_Request(base->Techno_Type_Class());
#else
			House->BuildAircraft = AIRCRAFT_NONE;
#endif

			if (!HasFreeLink(base) && (!House->IonSensitivesShouldBeOffline() || air->Class->IsAirportBound)) {

				if (air->Class->IsAirportBound) {
					return(0);
				}

				Cell edge = Cell(Map.LocalRect.X, -Map.LocalRect.X) + Cell(1, Map.PlayRect.Width) + Cell(Map.LocalRect.Y, Map.LocalRect.Y);

				Cell diff;
				diff = Center_Coord().As_Cell() - edge;

				if (diff.X - diff.Y > Map.LocalRect.Width) {
					edge = edge - Cell(1, 0) + Cell(Map.LocalRect.Width, -Map.LocalRect.Width);
					cell = edge;
					int random = Random_Pick(0, Map.LocalRect.Height);
					cell += Cell(random, random);
				} else {
					edge = Cell(edge.X - 1, edge.Y);
					cell = edge;
					int random = Random_Pick(0, Map.LocalRect.Height);
					cell += Cell(random, random);
				}


				ScenarioInit++;
				if (air->Unlimbo(Coord(cell, 0), DIR_N)) {
					if (ArchiveTarget != NULL) {
						air->Assign_Destination(ArchiveTarget);
					} else {
						Cell nearby = air->Nearby_Location(this);
						if (nearby != CELL_NONE) {
							air->Assign_Destination(&Map[nearby]);
						} else {
							air->Assign_Destination(NULL);
						}
					}
					air->Set_Mission(MISSION_MOVE);
					ScenarioInit--;
					return(2);
				}
				ScenarioInit--;

			} else {

				air->Set_Height(0);
				ScenarioInit++;

				if (House->IonSensitivesShouldBeOffline()) {
					Cell nearby = air->Nearby_Location(this);
					if (air->Unlimbo(Coord(nearby, 0), ProducedHeading(*air,*this))) {
						ScenarioInit--;
						return(2);
					}
				} else {
					if (air->Unlimbo(Docking_Coord(air), ProducedHeading(*air,*this))) {
						Transmit_Message(RADIO_HELLO, air);
						Transmit_Message(RADIO_TETHER, air);
						air->Set_Coord(Docking_Coord(air));
						air->DockNowHeadingTo = this;

						if (ArchiveTarget != NULL && !air->Class->IsAirportBound) {
							air->Assign_Destination(ArchiveTarget);
							air->QueueMission(MISSION_MOVE, false);
						}
						ScenarioInit--;
						return(2);
					}
				}
				ScenarioInit--;
			}
			break;

		case RTTI_INFANTRY:
		case RTTI_UNIT:

			if (!Class->IsHospital && !Class->IsArmory &&
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				GameExtensions::RuleViews::RequiresExitLink(*Class) &&
#else
				!Class->IsWeaponsFactory &&
#endif
				!HasFreeLink()) {
				return(1);
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!landDoor) notifyProduction();
#else
			if (!Class->IsHospital && !Class->IsArmory) {
				House->Update_Production_Mode(base->Fetch_RTTI());

				if (base->Fetch_RTTI() == RTTI_UNIT) {
					House->BuildUnit = UNIT_NONE;
				}
				if (base->Fetch_RTTI() == RTTI_INFANTRY) {
					House->BuildInfantry = INFANTRY_NONE;
				}
			}
#endif

			if (Class->IsRefinery || Class->IsWeeder) {

				if (base->Fetch_RTTI() == RTTI_UNIT) {

					cell = Adjacent_Cell(Center_Coord().As_Cell(), FACING_SW);

					ScenarioInit++;
					if (base->Unlimbo(Coord(Adjacent_Cell(cell, FACING_S), 0), DIR_SW)) {
						base->PrimaryFacing.Set(DirType(DIR_S));
						base->QueueMission(MISSION_HARVEST, false);
					}

				} else {
					base->Scatter(COORD_NONE, true, false);
					return(0);
				}
			} else {

				if (vehicleExit) {

					if (Class->Naval) {

						if (!HasAnyLink()) {
							QueueMission(MISSION_UNLOAD, false);
						}

						Cell cell = Target_Cell(this);

						if (ArchiveTarget != NULL) {
							FacingType facing = DirType().Direction(Get_Cell(), Target_Cell(ArchiveTarget)).As_Facing();
							while (Map[cell].Cell_Building() == this) {
								cell = Adjacent_Cell(cell, facing);
							}
						}

						if (ArchiveTarget == NULL || Map[cell].Land_Type() != LAND_WATER || Map[cell].Cell_Techno() != NULL || !Map.In_Local_Radar(cell)) {
							cell = Map.Nearby_Location(Target_Cell(this), base->Techno_Type_Class()->Speed);
						}

						if (!base->Unlimbo(Map[cell].Center_Coord(), DIR_E)) {
							return(0);
						}

						if (ArchiveTarget != NULL) {
							base->Assign_Destination(ArchiveTarget);
							base->QueueMission(MISSION_MOVE, false);
						}
						base->Mark(MARK_UP);
						base->Set_Coord(Map[cell].Cell_Coord());
						base->Mark(MARK_DOWN);
						return(2);
					}

					base->Assign_Archive_Target(ArchiveTarget);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (Get_Mission() == MISSION_UNLOAD || MissionQueue == MISSION_UNLOAD) {
#else
					if (Get_Mission() == MISSION_UNLOAD) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						const auto last = BuildingIndex::LastToken();
						std::uint64_t cursor = 0;
						while (auto candidate = BuildingIndex::NextFactory(House, Class->ToBuild, Class->Naval, cursor)) {
							cursor = candidate.Token;
							if (cursor > last) break;
							BuildingClass * bldg = candidate.Building;
							if (bldg != this && bldg->House == House && bldg->IsActive && !bldg->IsInLimbo &&
								bldg->IsOn && bldg->Strength > 0 && bldg->MissionQueue != MISSION_UNLOAD &&
								(bldg->Get_Mission() == MISSION_GUARD ||
								 (bldg->Get_Mission() == MISSION_ATTACK && FactoryDefense::Armed(*bldg))) &&
								AresFactories::Allows(*bldg->Class, *base->Techno_Type_Class()) &&
								bldg->MissionQueue != MISSION_DECONSTRUCTION && bldg->MissionQueue != MISSION_CONSTRUCTION && !bldg->Factory) {
								FactoryClass * temp = Factory;
								bldg->Factory = temp;
								Factory = NULL;
								const int result = bldg->Exit_Object(base, CELL_NONE);
								bldg->Factory = NULL;
								Factory = temp;
								if (result == 2) return result;
							}
						}
						base->IsInPlayfield = wasInPlayfield;
#else
						int count = House->Buildings.Count();
						for (int index = 0; index < count; index++) {
							BuildingClass * bldg = House->Buildings[index];
							if (bldg->Class == Class && bldg != this && bldg->Get_Mission() == MISSION_GUARD && !bldg->Factory) {
								FactoryClass * temp = Factory;
								bldg->Factory = Factory;
								Factory = NULL;
								int retval = bldg->Exit_Object(base, CELL_NONE);
								bldg->Factory = NULL;
								Factory = temp;
								return(retval);
							}
						}
#endif
						return(1);
					}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					Coord spawn;
					if (!GameExtensions::AirportExit::FactoryPosition(*this,*base,spawn)) {
						base->IsInPlayfield = wasInPlayfield;
						return 1;
					}
					const int exitDir=GameExtensions::RuleViews::FactoryDirection(Class);
					ScenarioInit++;
					if (base->Unlimbo(spawn,exitDir>=0 ? Dir256(exitDir*32) : DIR_E)) {
#else
					ScenarioInit++;
					if (base->Unlimbo(Exit_Coord(0), DIR_E)) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						// Only the door which accepted the order consumes the AI request.
						notifyProduction();
#endif
						base->Mark(MARK_UP);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						base->Set_Coord(spawn);
#else
						base->Set_Coord(Exit_Coord(0));
#endif
						base->Mark(MARK_DOWN);
						Transmit_Message(RADIO_HELLO, base);
						Transmit_Message(RADIO_TETHER, base);
						QueueMission(MISSION_UNLOAD, false);
						ScenarioInit--;
						return(2);
					}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					base->IsInPlayfield = wasInPlayfield;
					// A blocked door is temporary. Balance the scope here exactly once,
					// then retain the completed order for the next placement attempt.
					--ScenarioInit;
					return 1;
#endif

				} else if (infantryExit) {

					base->Assign_Archive_Target(ArchiveTarget);

					cell = Find_Exit_Cell(base, CELL_NONE);
					if (cell == CELL_NONE) {
						return(0);
					}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					// Normal production creates clones only after successful placement, in Just_Built.
#else
					if (Class->ToBuild == RTTI_INFANTRYTYPE && !Class->Cloning) {
						TechnoTypeClass const * ttype = base->Techno_Type_Class();
						for (int i = 0; i < House->CloningVats.Count(); i++) {
							BuildingClass * vat = House->CloningVats[i];
							TechnoClass * clone = (TechnoClass *)ttype->Create_One_Of(vat->House);
							vat->Exit_Object(clone, CELL_NONE);
						}
					}
#endif

					Coord exitcellcoord(cell);
					Dir256 dir = ::Direction(Center_Coord(), exitcellcoord).As_Dir256();

					Cell to = cell;
					Cell here = Get_Cell();
					int x = here.X;
					if (to.X >= x + Class->Width()) {
						to.X -= 1;
					} else if (to.X < here.X) {
						to.X += 1;
					}
					int y = here.Y;
					if (to.Y >= y + Class->Height()) {
						to.Y -= 1;
					} else if (to.Y < here.Y) {
						to.Y += 1;
					}

					Coord exitcoord = to.As_Coord();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (const auto* view=GameExtensions::RuleViews::Type(Class); view && view->has_exit) {
						exitcoord = exitcoord + Class->ExitCoordinate;
					} else
#endif
					{
						if (Class->IsGDIBarracks) {
							if (cell.X == x + 1 && cell.Y == y + 2) {
								exitcoord = exitcoord + Class->ExitCoordinate;
							}
						}
						if (Class->IsNODBarracks && cell.X == x + 2 && cell.Y == y + 2) {
							exitcoord = exitcoord + Class->ExitCoordinate;
						}
						if (Class->IsYuriBarracks && cell.X == x + 2 && cell.Y == y + 1) {
							exitcoord = exitcoord + Class->ExitCoordinate;
						}
	#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						// A shared type must keep its normal vehicle exit. Only the
						// infantry job uses the factory-relative configured origin.
						if (independent && Class->ToBuild != RTTI_INFANTRYTYPE &&
							Class->ExitCoordinate != COORD_NONE && GameExtensions::AirportExit::Available()) {
							exitcoord = Exit_Coord(0);
							const Cell origin = exitcoord.As_Cell();
							if (!Map.Is_Valid(origin) || !Map.In_Local_Radar(origin,false)) return 1;
						}
	#endif
					}

					ScenarioInit++;
					if (base->Unlimbo(exitcoord, dir)) {

						FootClass * foot = (FootClass *)base;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (Class->ToBuild==RTTI_INFANTRYTYPE) PlayFactoryExit(*this,base,true);
						// A fresh jet has no Move_To. A tether alone cannot start ascent,
						// and the ascent notice would scatter it off the chosen exit.
						const auto* productType=base->Techno_Type_Class();
						auto* jet=base->Fetch_RTTI()==RTTI_INFANTRY && productType->JumpJet &&
							!productType->Teleporter && !Class->IsHospital && !Class->IsArmory
							? JumpjetLocomotionClass::From(foot->Locomotion) : nullptr;
						// Fresh infantry have no NavCom. Always give walkers the first
						// leg out of the building. ArchiveTarget holds the optional
						// rally point for FootClass to resume after reaching the exit.
						const bool walkOut = (base->Fetch_RTTI() == RTTI_INFANTRY || foot->NavCom != NULL) &&
							!base->Techno_Type_Class()->JumpJet && !base->Techno_Type_Class()->Teleporter;
						if (Class->IsArmory || Class->IsHospital || walkOut) {
#else
						if (foot->NavCom != NULL && !base->Techno_Type_Class()->JumpJet && !base->Techno_Type_Class()->Teleporter) {
#endif
							if (foot->NavCom != NULL) {
								base->Assign_Archive_Target(foot->NavCom);
							}
							base->QueueMission(MISSION_MOVE, false);
							base->Assign_Destination(&Map[cell]);
						}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (!House->Is_Human_Player() && !Class->IsArmory && !Class->IsHospital) {
#else
						if (!House->Is_Human_Player() || Class->IsHospital) {
#endif
							base->QueueMission(MISSION_GUARD_AREA, false);

							Cell where = House->Where_To_Go((FootClass *)base);
							if (where != CELL_NONE && Class->ToBuild != RTTI_NONE) {
								base->Assign_Archive_Target(&Map[where]);
								((FootClass *)base)->Queue_Navigation_List(&Map[where]);
							} else {
								base->Assign_Archive_Target(NULL);
							}
						}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (jet) {
							auto* destination=base->Fetch_Archive_Target();
							if (!destination) destination=&Map[cell];
							const bool human=House->Is_Human_Player();
							if (human) base->Assign_Archive_Target(nullptr);
							if (destination->Center_Coord().As_Cell()!=foot->Get_Cell()) {
								if (human) base->QueueMission(MISSION_MOVE,false);
								base->Assign_Destination(destination,true);
							} else {
								// Infantry ignores a destination in its own cell. Start the
								// normal climb explicitly, including BalloonHover on arrival.
								if (human) base->QueueMission(MISSION_GUARD,false);
								jet->Take_Off_Here();
							}
						} else
#endif
						if (Transmit_Message(RADIO_HELLO, base) == RADIO_ROGER) {
							Transmit_Message(RADIO_UNLOAD, base);
						}
						ScenarioInit--;
						return(2);
					}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (independent) {
						// This retry must not fall through to the shared decrement below.
						--ScenarioInit;
						base->IsInPlayfield = wasInPlayfield;
						return 1;
					}
#endif
				} else {

					Coord exitcoord;
					cell = Find_Exit_Cell(base, preferred);
					if (cell == CELL_NONE) {
						return(0);
					}

					Dir256 dir = ::Direction(Center_Coord(), Coord(cell)).As_Dir256();

					Cell to = cell;
					Cell here = Get_Cell();
					int x = here.X;
					if (to.X >= x + Class->Width()) {
						to.X -= 1;
					} else if (to.X < here.X) {
						to.X += 1;
					}
					int y = here.Y;
					if (to.Y >= y + Class->Height()) {
						to.Y -= 1;
					} else if (to.Y < here.Y) {
						to.Y += 1;
					}

					exitcoord = to.As_Coord();
					if (Class->IsGDIBarracks) {
						if (cell.X == x + 1 && cell.Y == y + 2) {
							exitcoord = exitcoord + Class->ExitCoordinate;
						}
					}
					if (Class->IsNODBarracks && cell.X == x + 2 && cell.Y == y + 2) {
						exitcoord = exitcoord + Class->ExitCoordinate;
					}
					if (Class->IsYuriBarracks && cell.X == x + 2 && cell.Y == y + 1) {
						exitcoord = exitcoord + Class->ExitCoordinate;
					}

					ScenarioInit++;
					if (base->Unlimbo(exitcoord, dir)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (Class->ToBuild==RTTI_INFANTRYTYPE) PlayFactoryExit(*this,base,true);
#endif
						base->QueueMission(MISSION_MOVE, false);

						base->Assign_Destination(&Map[cell]);

						if (!House->Is_Human_Player()) {
							base->QueueMission(MISSION_GUARD_AREA, false);

							Cell where = House->Where_To_Go((FootClass *)base);
							if (where != CELL_NONE && Class->ToBuild != RTTI_NONE) {
								base->Assign_Archive_Target(&Map[where]);
							} else {
								base->Assign_Archive_Target(NULL);
							}
						}

						ScenarioInit--;
						return(2);
					}

				}

			}
			ScenarioInit--;
			break;

		case RTTI_BUILDING:

			if (!House->Is_Human_Player()) {

				House->Update_Production_Mode(RTTI_BUILDING);
				House->BuildStructure = STRUCT_NONE;

				BuildingClass * building = (BuildingClass *)base;
				BaseNodeClass * node = House->Base.Next_Buildable(building->Class->HeapID);
				Coord placementcoord(0, 0, 0);
				BuildingTypeClass * buildingtype = building->Class;
				Cell upgrade;

				bool isUpgrade=buildingtype->PowersUpBuilding[0]!='\0';
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				isUpgrade |= GameExtensions::RuleViews::ExtendedUpgrade(buildingtype->Name());
#endif
				if (node != NULL && node->CellID != Cell(0, 0)) {

					if (isUpgrade || House->FUN_0050B760(buildingtype, node->CellID)) {
						placementcoord = Coord(node->CellID);
					} else {
						placementcoord = Coord(House->Where_To_Place_Building(buildingtype, HouseClass::Base_Cell_Weight_By_Distance, -1));
						if (placementcoord == COORD_NONE) {
							return(0);
						}
						node->CellID = placementcoord.As_Cell();
					}

				} else {

					if (!isUpgrade) {
						placementcoord = Coord(House->Where_To_Place_Building(buildingtype, HouseClass::Base_Cell_Weight_By_Distance, -1));
					} else {
						upgrade = House->Where_To_Place_Upgrade(buildingtype);
						if (upgrade != CELL_NONE) {
							placementcoord = Coord(upgrade);
						}
					}

					if (node != NULL && placementcoord != COORD_NONE) {
						node->CellID = placementcoord.As_Cell();
					}
				}

				if (placementcoord != COORD_NONE) {

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                    // A friendly unit walking off a reserved footprint is not
                    // a failed base node. Preserve the finished factory order.
                    auto* const finished = Factory && !Factory->Is_AI_Site() && Factory->Get_Object()==base &&
                        Factory->Has_Completed() ? Factory : nullptr;
                    const int plan=finished ? GameExtensions::Placing::AIPlacement(*building,placementcoord.As_Cell()) : -1;
                    if (plan==1) return 1;
                    bool orphanWall=false;
                    if (buildingtype->IsWall && GameExtensions::Phase3Rules::BaseOption(YR_BASE_RULES_CLEAN_WALL)) {
                        orphanWall=true;
                        // Placement only: the eight neighbouring cells are the
                        // rule's complete domain; no building collection scan.
                        for (int d=0;d<8;++d) {
                            const auto at=Adjacent_Cell(placementcoord.As_Cell(),FacingType(d));
                            if (!Map.Is_Valid(at)) continue;
                            const auto* protectedBuilding=Map[at].Cell_Building();
                            if (protectedBuilding && protectedBuilding->Class->ProtectWithWall) {orphanWall=false;break;}
                        }
                    }
                    switch (orphanWall ? 1 : plan<0 ? buildingtype->Flush_For_Placement(placementcoord.As_Cell(),House) : plan) {
#else
					switch (((BuildingTypeClass *)base->Class_Of())->Flush_For_Placement(placementcoord.As_Cell(), House)) {
#endif

						default:
							return(0);

						case 1:
							{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								auto &nodes = House->Base.Nodes;
								const int index = node ? nodes.ID(node) : -1;
								if (index >= 0 && index < nodes.Count() && &nodes[index] == node) {
									const int failures = House->Base.FailedToPlaceNode(node);
									if (failures > Rule->MaximumBuildingPlacementFailures &&
									    (Session.Type != GAME_NORMAL ||
									     GameExtensions::Battle::Advice::Policy(YR_B_ECON_DROP_NODE, House) == 1)) {
										nodes.Delete_Index(index);
									}
								}
#else
								int failures = House->Base.FailedToPlaceNode(node);
								if (Session.Type != GAME_NORMAL && failures > Rule->MaximumBuildingPlacementFailures && node != NULL) {
									House->Base.Nodes.Delete_Index(House->Base.Nodes.ID(node));
								}
#endif
							}
							return(1);

						case 0: {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							GameExtensions::Battle::UpgradeNode completion(House,node,buildingtype,isUpgrade);
							// Walls and upgrades delete the temporary building on success.
							const bool consumed=buildingtype->IsWall || buildingtype->PowersUpBuilding[0] ||
								GameExtensions::Units::Universal(buildingtype->Name());
							const auto productType=buildingtype->HeapID;
							// Unlimbo can reveal a local AI's product before it has a
							// construction mission. As for manual placement, let that
							// mission open the building, not the discovery callback.
							// An unfinished AI foundation keeps its live order.
							GameExtensions::Site::ReadyPlacement ready(!consumed && Factory==finished ? finished : nullptr,building);
#endif
							if (base->Unlimbo(placementcoord)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								completion.Placed();
								if (consumed) {
									if (node && House->BuildStructure==productType) House->BuildStructure=STRUCT_NONE;
									return(2);
								}
#endif
								if (base->SlaveManager != NULL) {
									base->SlaveManager->Deploy2();
								}

								if (node != NULL) {
									if (building->Class->HeapID == House->BuildStructure) {
										House->BuildStructure = STRUCT_NONE;
									}
								}

								if (base->CurrentMission == MISSION_NONE && base->MissionQueue == MISSION_CONSTRUCTION) {
									base->Commence();
								}

								if (base->Fetch_RTTI() == RTTI_BUILDING) {
									if (building->Class->IsFirestormWall) {
										Map.Place_Firestorm_Wall(placementcoord.As_Cell(), House, building->Class);
									} else if (building->Class->ToOverlay != NULL && building->Class->ToOverlay->IsWall) {
										Map.Place_Wall(placementcoord.As_Cell(), House, building->Class);
									}
								}

								if (building->Class == Rule->WallTower) {
									int index = House->Base.Nodes.ID(node) + 1;
									int count = House->Base.Nodes.Count();
									for (; index < count; index++) {
										if (House->Base.Nodes[index].Type >= STRUCT_FIRST && BuildingTypes[House->Base.Nodes[index].Type]->IsBaseDefense) {
											House->Base.Nodes[index].CellID = base->Get_Coord().As_Cell();
											break;
										}
									}
								}
								return(2);
							}
						}
							// fall through

						case 2:
							if (node == NULL) {
								return(0);
							} else {
								int index = House->Base.Nodes.ID(node);

								BuildingTypeClass * nodetype = BuildingTypes[node->Type];
								if (!nodetype->IsWall && !nodetype->IsGate) {
									Cell placecell = placementcoord.As_Cell();
									for (int i = 0; i < House->Base.Nodes.Count(); i++) {
										if (House->Base.Nodes[i].CellID == placecell) {
											House->Base.Nodes[i].CellID = Cell(0, 0);
										}
									}
									return(0);
								}
								House->Base.Nodes.Delete_Index(index);
							}
							break;
					}

				} else {

					if (isUpgrade) {
						if (House->Base.Next_Buildable(STRUCT_NONE) == node) {
							House->Base.Nodes.Delete_Index(House->Base.Next_Buildable_Index(STRUCT_NONE));
						}
					}
				}
			}
			break;

		default:
			break;
	}

	return(0);
}

// FUNCTION: GAMEMD 0x004456D0
void BuildingClass::Update_Buildables(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (EMPLockRemaining) return;
#endif
	if (House == PlayerPtr && !IsInLimbo && IsDiscoveredByPlayer && IsOn) {
		switch (Class->ToBuild) {
			StructType i;
			UnitType u;
			InfantryType f;
			AircraftType a;

			case RTTI_BUILDINGTYPE:
				for (i = STRUCT_FIRST; i < BuildingTypes.Count(); i++) {
					if (PlayerPtr->Can_Build((const ObjectTypeClass *)BuildingTypes[i], false, true)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						|| GameExtensions::Battle::Cameo::IsLockedCard(PlayerPtr,RTTI_BUILDINGTYPE,i)
                        || YR::Common::Production::CameoPreview(*PlayerPtr,*BuildingTypes[i])
#endif
					) {
						Map.Add(RTTI_BUILDINGTYPE, i);
					}
				}
				break;

			case RTTI_UNITTYPE:
				for (u = UNIT_FIRST; u < UnitTypes.Count(); u++) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (GameExtensions::Airport::Restricted(*UnitTypes[u])) continue;
#endif
					if (PlayerPtr->Can_Build((const ObjectTypeClass *)UnitTypes[u], false, true)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						|| GameExtensions::Battle::Cameo::IsLockedCard(PlayerPtr,RTTI_UNITTYPE,u)
                        || YR::Common::Production::CameoPreview(*PlayerPtr,*UnitTypes[u])
#endif
					) {
						Map.Add(RTTI_UNITTYPE, u);
					}
				}
				break;

			case RTTI_INFANTRYTYPE:
				for (f = INFANTRY_FIRST; f < InfantryTypes.Count(); f++) {
					if (PlayerPtr->Can_Build((const ObjectTypeClass *)InfantryTypes[f], false, true)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						|| GameExtensions::Battle::Cameo::IsLockedCard(PlayerPtr,RTTI_INFANTRYTYPE,f)
                        || YR::Common::Production::CameoPreview(*PlayerPtr,*InfantryTypes[f])
#endif
					) {
						Map.Add(RTTI_INFANTRYTYPE, f);
					}
				}
				break;

			case RTTI_AIRCRAFTTYPE:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				GameExtensions::Airport::AddIcons(*this);
#endif
				for (a = AIRCRAFT_FIRST; a < AircraftTypes.Count(); a++) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (!GameExtensions::Airport::Allows(*Class,*AircraftTypes[a])) continue;
#endif
					if (PlayerPtr->Can_Build((const ObjectTypeClass *)AircraftTypes[a], false, true)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						|| GameExtensions::Battle::Cameo::IsLockedCard(PlayerPtr,RTTI_AIRCRAFTTYPE,a)
                        || YR::Common::Production::CameoPreview(*PlayerPtr,*AircraftTypes[a])
#endif
					) {
						Map.Add(RTTI_AIRCRAFTTYPE, a);
					}
				}
				break;

			default:
				break;
		}
	}
}

// FUNCTION: GAMEMD 0x00445880
bool BuildingClass::Limbo(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Common::Engine::WorldChange change(*this, YR::Common::ObjectEvent::LeftWorld);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AresPrism::Cancel(*this);
#endif
	Coord coord = PositionCoord;
	bool threatnode = false;
	bool res = false;
	Cell cell = coord;
	int i;

	if (!IsInLimbo && Class != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AutoSellCountdown = AutoSellSpyCount = 0;
		AutoPackOwner = -1;
		SiegeHit=SiegeReview=-1;
		GameExtensions::UpgradeWork::Cancel(*this,GameActive && Strength>0);
		Contested=false;
		ContestDelay=PaveRetry=0;
		if (TransferCredit) Set_Drain_Credit(nullptr, 0);
		DrainWeaponName[0] = 0;
		Clear_Radar_Viewers();
		if (Class->SecretLab && House) House->SecretLabs.Delete(this);
		if (House && House->FirestormDefenseActivated) AresFirestorm::Offline(*this);
#endif

		for (i = 0; i < 8; i++) {
			if (DamageFireAnims[i] != NULL) {
				DamageFireAnims[i]->Delete_Me();
				DamageFireAnims[i] = NULL;
			}
		}

		if (Class->OrePurifier && ActuallyPlacedOnMap) {
			House->NumOrePurifiers--;
			if (House->NumOrePurifiers < 0) {
				House->NumOrePurifiers = 0;
			}
		}

		if (Class->IsHelipad && ActuallyPlacedOnMap) {
			House->AirportDocks -= Class->NumberOfDocks;
			if (House->AirportDocks < 0) {
				House->AirportDocks = 0;
			}
		}

		if (Class->InfantryGainSelfHeal && ActuallyPlacedOnMap) {
			House->InfantrySelfHeal -= Class->InfantryGainSelfHeal;
			if (House->InfantrySelfHeal < 0) {
				House->InfantrySelfHeal = 0;
			}
		}

		if (Class->UnitsGainSelfHeal && ActuallyPlacedOnMap) {
			House->UnitsSelfHeal -= Class->UnitsGainSelfHeal;
			if (House->UnitsSelfHeal < 0) {
				House->UnitsSelfHeal = 0;
			}
		}

		if (Class->IsLaserFencePost) {
			Update_Laser_Fence_Connections(false);
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (SensorActive) SensorArrayDeactivate(CELL_NONE);
		if (DisguiseDetectorActive) DisguiseDetectorDeactivate(CELL_NONE);
		if (!ScenarioInit) {
#else
		if (!ScenarioInit) {
			if (Class->IsSensorArray) {
				SensorArrayDeactivate(CELL_NONE);
			}
			if (Class->DetectDisguise) {
				DisguiseDetectorDeactivate(CELL_NONE);
			}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!DeliveryNoBase && Class->FactoryRules.ExtendsBase((Class->UndeploysInto == NULL || !Class->ResourceGatherer) && !IsStrange())) {
				Release_Base_Area();
#else
			if ((Class->UndeploysInto == NULL || !Class->ResourceGatherer) && !IsStrange()) {
				Release_Base_Area();
#endif
			}
		}

		for (i = 0; i < BUILDING_UPGRADE_MAX; i++) {
			if (Upgrades[i] != NULL && Upgrades[i]->IsThreatRatingNode) {
				threatnode = true;
				break;
			}
		}

		if (!GameActive) {
			res = true;
		}

		if (!res) {
			if (Class == Rule->WallTower) {
				for (i = 0; i < FACING_COUNT; i += FACING_COUNT / 4) {
					Cell c = AdjacentCell[i & 7] + cell;
					CellClass * cptr = &Map[c];
					cptr->Wall_Update(false);
					if (cptr->Overlay != OVERLAY_NONE && OverlayTypes[cptr->Overlay]->IsWall && cptr->OverlayData < OVERLAYDATA_WALL_DAMAGE_STAGE) {
						cptr->Reduce_Wall(200);
					}
				}
			}

			if (Gate_Axis(Class,true)) {
				Map[Cell(cell - Cell(1, 0))].Wall_Update(false);
				Map[Cell(cell + Cell(3, 0))].Wall_Update(false);
			}

			if (Gate_Axis(Class,false)) {
				Map[Cell(cell - Cell(0, 1))].Wall_Update(false);
				Map[Cell(cell + Cell(0, 3))].Wall_Update(false);
			}

			if (Class->ToTile == NULL) {
				int w = Class->Width();
				int h = Class->Height();
				Cell position = PositionCell;

				for (int y = 0; y < h + 2; y++) {
					for (int x = 0; x < w + 2; x++) {
						CellClass *cptr = &Map[(position - Cell(1, 1)) + Cell(x, y)];
						cptr->AdjacentObjectCount--;
					}
				}
			}

			if (TacticalMap != NULL) {
				TacticalMap->Register_Dirty_Area(Get_Render_Rect());
			}

			if (BuildingLight != NULL) {
				BuildingLight->Delete_Me();
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!GameExtensions::Site::Order(*this))
#endif
				House->Active_Remove(this);
			House->IsRecalcNeeded = true;
			House->Recalc_Center();

			if (House == PlayerPtr) {
				Map.PowerClass::IsToRedraw = true;
				Map.Flag_To_Redraw();
			}

			House->Invalidate_Base_Node_Position(this);
		}
	}

	if (!res) {
		res = BASECLASS::Limbo();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (res && Class) GameExtensions::RuleViews::ObstacleChanged(*this,cell,true);

		if (res && Class && Class->IsFirestormWall) {
			BuildingIndex::Remove(this);
			AresFirestorm::Links(cell, nullptr);
		}
#endif

		if (threatnode) {
			House->Activate_Threat_Node();
		}

		if (Class->ToBuild != RTTI_NONE) {
			House->Update_Factories(Class->ToBuild, Class->Naval, 0);
		}
	}

	if (Class->IsLaserFencePost && !ScenarioInit) {
		LaserFenceFrame = 0;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (res && GameActive && !ScenarioInit && (Class->IsHospital || Class->IsArmory)) {
		// The foundation is now clear. Never leave a patient on a disappearing carrier.
		while (auto *patient = Cargo.Detach_Object()) {
			const YR::Common::Engine::UnloadScope unloading(patient);
			patient->Transporter = nullptr;
			patient->IsInTransport = false;
			Coord exit = Map.Closest_Free_Spot(coord, false);
			if (exit != COORD_NONE && patient->Unlimbo(exit, DIR_S)) {
				patient->QueueMission(MISSION_GUARD, false);
			} else if (Exit_Object(patient, CELL_NONE) != 2) {
				patient->Delete_Me();
			}
		}
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (res) {
        if (Class && GameExtensions::WaterArt::active) GameExtensions::WaterArt::Change(*this,cell,true);
		GameExtensions::Yard::Lost(*this);
		if (PulseIndex>=0) Cancel_Pulse_Mission(*this);
		change.Commit();
	}
#endif
	return(res);
}

// FUNCTION: GAMEMD 0x00445E50
DirType BuildingClass::Turret_Facing(void) const
{
	if (!Is_Turret_Equipped() && TarCom != NULL) {
		return(::Direction(Center_Coord(), TarCom->Center_Coord()));
	}
	return(PrimaryFacing.Current());
}

// FUNCTION: GAMEMD 0x00445F00
AbstractClass * BuildingClass::Greatest_Threat(ThreatType threat, Coord const & coord, bool onlyenemy) YR_THREAT_CONST
{
	if (PrimaryWeapon != NULL) {
		threat = ThreatType(threat | PrimaryWeapon->Allowed_Threats());
	}
	if (SecondaryWeapon != NULL) {
		threat = ThreatType(threat | SecondaryWeapon->Allowed_Threats());
	}
	threat = ThreatType(threat | THREAT_RANGE);
	return(BASECLASS::Greatest_Threat(threat, coord, onlyenemy));
}

static inline void Replay_Anim(BuildingClass * building, BAnimType anim, bool damaged)
{
	char const * name = damaged ? building->Class->AnimData[anim].AnimDamaged : building->Class->AnimData[anim].Anim;
	if (name != NULL && *name) {
		building->PlayAnim(name, anim, damaged, false, false);
	}
}


#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool BuildingClass::Super_Uses_Charged_Art() const
{
	// SuperWeapon indexes the owner's list. Type only identifies the behavior
	// and several independent timers can share it.
	const auto slot = Class->SuperWeapon;
	if (!House || unsigned(slot) >= unsigned(House->SuperWeapon.Count())) return false;
	const auto *power = House->SuperWeapon[slot];
	if (!power || !power->IsPresent) return false;
	if (power->IsReady) return true;
	const float minutes = Class->ChargedAnimTime;
	if (minutes > 990.0f) return false; // No advance animation configured.
	const int left = power->Control.Value();
	return left > 0 && left <= minutes * TICKS_PER_MINUTE;
}
#endif

// FUNCTION: GAMEMD 0x00445F80
void BuildingClass::Grand_Opening(bool captured)
{
	if (!ActuallyPlacedOnMap || captured) {
#if defined(YR_ZEP_BENCHMARK)
		ZepBenchmark::BuildingEvent(*this, false);
#endif
		if (Class->ProduceCashDelay) {
			CashProductionTimer = Class->ProduceCashDelay;
		}

		if (!ActuallyPlacedOnMap) {
			if (Class->IsRefinery
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				&& !(GameExtensions::Battle::Enabled(YR_B_ECONOMY) &&
					GameExtensions::Battle::Economy::Query(YR_B_ECON_REFINERY,Class->Fetch_Heap_ID(),Class->Fetch_RTTI(),0,House,this))
#endif
			) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const int level = Storage_Level();
#else
				int level = (int)Storage.Get_Total_Amount();
				if (level != 0) {
					level = (4 * (int)Storage.Get_Total_Amount()) / Class->Capacity;
				}
#endif
				StorageFilledSlots = level;
				if (StorageFilledSlots >= 3) {
					Replay_Anim(this, BANIM_ACTIVE_FOUR, HealthRatio <= Rule->ConditionYellow);
				} else if (StorageFilledSlots >= 2) {
					Replay_Anim(this, BANIM_ACTIVE_THREE, HealthRatio <= Rule->ConditionYellow);
				} else if (StorageFilledSlots >= 1) {
					Replay_Anim(this, BANIM_ACTIVE_TWO, HealthRatio <= Rule->ConditionYellow);
				} else if (StorageFilledSlots >= 0) {
					Replay_Anim(this, BANIM_ACTIVE_ONE, HealthRatio <= Rule->ConditionYellow);
				}
			} else {
				Begin_Anim(BANIM_IDLE, HealthRatio <= Rule->ConditionYellow);
				Begin_Anim(BANIM_ACTIVE_ONE, HealthRatio <= Rule->ConditionYellow);
				Replay_Anim(this, BANIM_ACTIVE_TWO, HealthRatio <= Rule->ConditionYellow);
				Replay_Anim(this, BANIM_ACTIVE_THREE, HealthRatio <= Rule->ConditionYellow);
				Replay_Anim(this, BANIM_ACTIVE_FOUR, HealthRatio <= Rule->ConditionYellow);
			}

			if (Class->OrePurifier) {
				House->NumOrePurifiers++;
			}
			if (Class->InfantryGainSelfHeal) {
				House->InfantrySelfHeal += Class->InfantryGainSelfHeal;
			}
			if (Class->UnitsGainSelfHeal) {
				House->UnitsSelfHeal += Class->UnitsGainSelfHeal;
			}
			if (Class->IsHelipad) {
				House->AirportDocks += Class->NumberOfDocks;
				Map.FUN_006A60E0(3);
			}

			if (Class->SuperWeapon != SUPER_NONE) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				Begin_Anim(Super_Uses_Charged_Art() ? BANIM_SUPER_THREE : BANIM_SUPER_ONE,
					HealthRatio <= Rule->ConditionYellow);
#else
				for (int i = 0; i < House->SuperWeapon.Count(); i++) {
					SuperClass * super = House->SuperWeapon[i];
					if (super->Class->Type == Class->SuperWeapon) {
						if (super->Control.Value() / 15 * 60 <= 4) {
							Begin_Anim(BANIM_SUPER_THREE, HealthRatio <= Rule->ConditionYellow);
						} else {
							Begin_Anim(BANIM_SUPER_ONE, HealthRatio <= Rule->ConditionYellow);
						}
					}
				}
#endif
			}

			if (Is_Turret_Equipped() && !Class->IsTurretAnimAVoxel) {
				if (TurretIndex != -1) {
					int idx = TurretIndex;
					TurretIndex = -1;
					Set_Turret_Index(idx);
				} else {
					Replay_Anim(this, BANIM_TURRET, false);
				}
				Set_Turret_Frame();
			}

			if (Class->LightIntensity) {
				if (LightSource == NULL) {
					LightSource = new LightSourceClass(Center_Coord(), Class->LightVisibility, Class->LightIntensity, Class->LightRedTint, Class->LightGreenTint, Class->LightBlueTint);
				}
				LightSource->Enable();
			}
			if (Class->IsLaserFencePost) {
				Toggle_Laser_Fence_Post(false);
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (Class->IsSensorArray) SensorArrayActivate(CELL_NONE);
			if (Class->DetectDisguise) DisguiseDetectorActivate(CELL_NONE);
#else
			if (Class->IsSensorArray) {
				DisguiseDetectorActivate(CELL_NONE);
			}
			if (Class->DetectDisguise) {
				SensorArrayActivate(CELL_NONE);
			}
#endif
			IsReadyToCommence = true;
		}

		if (Class->IsPowered) {
			FUN_004547C0();
		}

		if (Class->RevealToAll && !House->Is_Player_Control()) {
			if (!captured) {
				UpdateSight(false, false, true, PlayerPtr, 0);
				Map.RevealArea3(PositionCoord, 0, LastSightRange + 3, false);
			}
			RadarEventClass::Create(RADAREVENT_SUPERWEAPON_DETECTED, PositionCoord.As_Cell());
		}

		if (!House->Is_Player_Control() && !House->Is_Ally(PlayerPtr) && !Session.MultiplayerObserver && Session.Type != GAME_NORMAL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (FirstActiveSWIdx() != SUPER_NONE) {
#else
			if (Class->SuperWeapon == SUPER_NONE || SuperWeapons[Class->SuperWeapon]->Class->AuxBuilding == NULL || House->ABQuantity.Value(SuperWeapons[Class->SuperWeapon]->Class->AuxBuilding->HeapID) != 0) {
#endif
				switch (Class->SuperWeapon) {
					case SUPER_MULTI_MISSILE:
						VoxClass::Play("EVA_NuclearSiloDetected");
						break;

					case SUPER_IRON_CURTAIN:
						VoxClass::Play("EVA_IronCurtainDetected");
						break;

					case SUPER_LIGHTNING_STORM:
						VoxClass::Play("EVA_WeatherDeviceReady");
						break;

					case SUPER_PSYCHIC_DOMINATOR:
						VoxClass::Play("EVA_PsychicDominatorDetected");
						break;

					case SUPER_GENETIC_CONVERTER:
						VoxClass::Play("EVA_GeneticMutatorDetected");
						break;

					case SUPER_CHRONO_SPHERE:
						VoxClass::Play("EVA_ChronosphereDetected");
						break;

					default:
						break;
				}
			}
		}

		if (Class->IsWeaponsFactory && Class->Naval && ArchiveTarget == NULL) {
			Cell cell = Map.Nearby_Location(Get_Cell(), SPEED_FLOAT, -1, MZONE_WATER, false, Point2D(5, 5));
			cell = Cell(cell.X + 2, cell.Y + 2);
			if (cell != CELL_NONE) {
				Assign_Rally_Point(cell, false);
			}
		}

		House->IsRecalcNeeded = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!ActuallyPlacedOnMap) ArtCompletion.Open(Frame);
#endif
		ActuallyPlacedOnMap = true;
		House->RecalcPower = true;
		House->RecalcRadar = true;

		if (Techno_Type_Class()->GapGenerator) {
			CreateGap();
		}

		if (Class->FreeUnit != NULL && !ScenarioInit && !captured && !Debug_Map && (!House->Is_Human_Player() || PurchasePrice == 0 || PurchasePrice > Class->Raw_Cost())) {
			Cell cell = Adjacent_Cell(Center_Coord().As_Cell(), FACING_S);

			bool placed = false;
			UnitClass * unit = new UnitClass(Class->FreeUnit, House);
			if (unit != NULL) {
				if (!unit->Unlimbo(Coord(cell), DIR_W)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					Cell originCell = PositionCoord.As_Cell();
					cell = Map.Nearby_Location(originCell, unit->Class->Speed, Map.Get_Cell_Zone(&originCell, unit->Class->MZone), unit->Class->MZone, false, Point2D(1,1), true, true, false, false);
#else
					cell = Map.Nearby_Location(PositionCoord.As_Cell(), SPEED_WHEEL, Map.Get_Cell_Zone(&PositionCoord.As_Cell(), unit->Class->MZone), unit->Class->MZone, false, Point2D(1,1), true, true, false, false);
#endif

					if (cell == CELL_NONE || !unit->Unlimbo(Coord(cell), DIR_SW)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						Cell originCell = PositionCoord.As_Cell();
						Cell newcell = Map.Nearby_Location(originCell, unit->Class->Speed, Map.Get_Cell_Zone(&originCell, unit->Class->MZone), unit->Class->MZone, false, Point2D(1,1), false, true, false, false);
#else
						Cell newcell = Map.Nearby_Location(PositionCoord.As_Cell(), SPEED_WHEEL, Map.Get_Cell_Zone(&PositionCoord.As_Cell(), unit->Class->MZone), unit->Class->MZone, false, Point2D(1,1), false, true, false, false);
#endif

						if (newcell == CELL_NONE || !unit->Unlimbo(Coord(newcell), DIR_SW)) {
							House->Refund_Money(unit->Class->GetRefund(House, true));
							delete unit;
						} else {
							placed = true;
						}
					} else {
						placed = true;
					}
				} else {
					placed = true;
				}

				if (placed) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					unit->QueueMission(unit->Class->Harvester ? MISSION_HARVEST : MISSION_GUARD_AREA, false);
#else
					unit->QueueMission(MISSION_HARVEST, false);
#endif
					unit->Commence();
				}
			} else {
				House->Refund_Money(Class->FreeUnit->GetRefund(House, true));
			}
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!Rule->IsSeparate && Class->IsHoverPad && !captured && Rule->PadAircraft.Count() && Rule->PadAircraft[0]) {
#else
		if (!Rule->IsSeparate && Class->IsHoverPad && !captured) {
#endif
			ScenarioInit++;
			AircraftClass * air = new AircraftClass(Rule->PadAircraft[0], House);
			if (air) {
				air->HeightAGL = 0;
				if (air->Unlimbo(Center_Coord(), ProducedHeading(*air,*this))) {
					air->QueueMission(MISSION_GUARD, false);
					air->Transmit_Message(RADIO_HELLO, this);
					Transmit_Message(RADIO_TETHER, air);
				}
			}
			ScenarioInit--;
		}
	}
}

// FUNCTION: GAMEMD 0x00446FF0
void BuildingClass::Repair(int control)
{
	switch (control) {
		case -1:
			IsRepairing = (IsRepairing == false);
			break;

		case 1:
			if (IsRepairing) return;
			IsRepairing = true;
			break;

		case 0:
			if (!IsRepairing) return;
			IsRepairing = false;
			break;

		default:
			break;
	}

	VocType soundid;
	if (IsRepairing) {
		if (Strength == Class->MaxStrength) {
			soundid = Rule->ScoldSound;
		} else {
			soundid = Rule->GenericClick;
			if (House->Is_Player_Control()) {
				Clicked_As_Target();
			}
			IsWrenchVisible = true;
			if (House->Is_Player_Control()) {
				VoxClass::Play("EVA_Repairing", -1, -1);
			}
		}
	} else {
		soundid = Rule->GenericClick;
	}
	if (House->Is_Player_Control()) {
		VocClass::PlayAt(soundid, PositionCoord, NULL);
	}
}

void BuildingClass::Begin_Anim(BAnimType anim, bool damaged, int delay)
{
	bool garrisoned = GetOccupantCount() > 0;
	char const * name = damaged ? Class->AnimData[anim].AnimDamaged : (garrisoned ? Class->AnimData[anim].AnimGarrisoned : Class->AnimData[anim].Anim);
	if (name != NULL && *name) {
		PlayAnim(name, anim, damaged, garrisoned, false);
	}
}

// FUNCTION: GAMEMD 0x00447110
void BuildingClass::Sell_Back(int control)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (BeforeRaid >= 0 || Class->Fort.Intact.Enabled()) return;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->IsFirestormWall && (House->FirestormDefenseActivated || !control)) return;
#endif
	if (HasBuildupData) {
		bool decon = false;
		switch (control) {
			case -1:
				decon = (Get_Mission() != MISSION_DECONSTRUCTION);
				break;

			case 1:
				if (Get_Mission() == MISSION_DECONSTRUCTION) return;
				if (IsGoingToBlow) return;
				decon = true;
				break;

			case 0:
				if (Get_Mission() != MISSION_DECONSTRUCTION) return;
				decon = false;
				break;

			default:
				break;
		}

		if (decon) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			AresPrism::Cancel(*this);
#endif
			QueueMission(MISSION_DECONSTRUCTION, false);
			Commence();
		}
		if (House->Is_Player_Control()) {
			VocClass::PlayGlobal(Rule->GenericClick, 1.0f, 0x2000);
		}
	} else {
		if (Class->IsFirestormWall) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (AttachedBomb != NULL) {
			AttachedBomb->Detonate();
			if (!IsActive || Strength <= 0) return;
		}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			House->Refund_Money(Refund_Amount());
#else
			Class->Cost_Of(House);
			House->Is_Human_Player();
#endif
			Limbo();
			Delete_Me();
		}
	}
}

// FUNCTION: GAMEMD 0x00447210
ActionType BuildingClass::What_Action(ObjectClass const * object, bool disallow_force) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (House==PlayerPtr && object && !disallow_force && !Keyboard->Down(Options.KeyForceAttack1) &&
		!Keyboard->Down(Options.KeyForceAttack2) && !Keyboard->Down(Options.KeySelect1) && !Keyboard->Down(Options.KeySelect2)) {
		if (object==this && Cargo.How_Many() && GameExtensions::Counters::Slots::Carrier(*this)) return ACTION_SELF;
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (object==this && PlayerPtr!=House && GameExtensions::Garrison::Controls(*this,PlayerPtr)) return ACTION_SELF;
	if (Class->Fort.Trench[0] && object && object->Fetch_RTTI() == RTTI_BUILDING && House->Is_Player_Control()
		&& AresDefence::Transfer(*const_cast<BuildingClass *>(this),
			*static_cast<BuildingClass *>(const_cast<ObjectClass *>(object)), false)) return ACTION_ENTER;
#endif
	if (Class->IsInvisibleInGame) {
		return(ACTION_NONE);
	}

	if (object->Fetch_RTTI() == RTTI_BUILDING && ((BuildingClass *)object)->Class->IsInvisibleInGame) {
		return(ACTION_NONE);
	}

	ActionType action = BASECLASS::What_Action(object, disallow_force);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (object==this && House==PlayerPtr && action!=ACTION_TOGGLE_SELECT && !IsAbsorbAllowed() &&
		GameExtensions::RuleViews::CanDeployFire(Class) && Can_Attack_Now()) return ACTION_SELF;
#endif

	if (action == ACTION_TOGGLE_SELECT) {
		return(action);
	}

	if (action == ACTION_SELF) {
		if (Class->GapGenerator && PlayerPtr == House) {
			if (!GapSuperCharged && House->Power_Output() - House->Power_Drain() <= Class->ExtraDrain) {
				goto none;
			}
			action = ACTION_SELF;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		} else if ((IsAbsorbAllowed() && Passenger_Cargo().How_Many() > 0) || GetOccupantCount() > 0) {
#else
		} else if ((IsAbsorbAllowed() && Cargo.How_Many() > 0) || GetOccupantCount() > 0) {
#endif
			action = ACTION_SELF;
		} else if (Class->ToBuild == RTTI_NONE) {
			action = ACTION_NONE;
		}
		if (action == ACTION_SELF && Class->ToBuild != RTTI_NONE && IsLeader) {
			action = ACTION_NONE;
		}
	} else if (action == ACTION_ATTACK) {
		if (PrimaryWeapon != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (Class->IsEMPulseCannon) {
#else
			if (!PrimaryWeapon->Bullet->IsAntiGround || Class->IsEMPulseCannon) {
#endif
				action = ACTION_NONE;
			}
			if (CurrentMission == MISSION_DECONSTRUCTION) {
none:
				action = ACTION_NONE;
			}
		}
	}

	if (action == ACTION_MOVE || action == ACTION_NOMOVE) {
		if (!Can_Player_Move()) {
			action = ACTION_SELECT;
		} else if (Class->ToBuild == RTTI_INFANTRYTYPE || Class->ToBuild == RTTI_UNITTYPE || Class->ToBuild == RTTI_AIRCRAFTTYPE
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			|| GameExtensions::RuleViews::JustHasRallyPoint(Class)
#endif
		) {
			bool altdown = (Keyboard->Down(Options.KeyForceMove1) || Keyboard->Down(Options.KeyForceMove2));
			if (!altdown) {
				action = ACTION_SELECT;
			} else {
				Cell cell = object->Center_Coord().As_Cell();
				if (Class->ToBuild != RTTI_AIRCRAFTTYPE
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					&& !GameExtensions::RuleViews::DirectRally()
#endif
				) {
					if (!Is_In_Same_Zone(cell)) {
						action = ACTION_NOMOVE;
					}
					if (!Map[cell].IsUnderBridge && Map[cell].Passability != PASSABLE_LAND) {
						action = ACTION_NOMOVE;
					}
				}
			}
		}
	}

	if (action == ACTION_ATTACK && object->Class_Of()->IsImmune) {
		action = ACTION_NOMOVE;
	}
	return(action);
}

// FUNCTION: GAMEMD 0x00447540
ActionType BuildingClass::What_Action(Cell const & cell, bool check_fog, bool disallow_force) const
{
	if (Class->IsInvisibleInGame) {
		return(ACTION_NONE);
	}

	ActionType action;

	if (Class->UndeploysInto != NULL && check_fog) {
		action = BASECLASS::What_Action(cell, false, disallow_force);
		if (!Map.Is_Shrouded(Map[cell].Center_Coord())) {
			if (action == ACTION_MOVE && Map[cell].Land_Type() == LAND_TIBERIUM && Class->ResourceDestination && Class->ResourceGatherer) {
				return(ACTION_HARVEST);
			}
		}
	} else {
		action = BASECLASS::What_Action(cell, check_fog, disallow_force);
	}

	if (action == ACTION_MOVE || action == ACTION_NOMOVE) {
		if (!Can_Player_Move() && action == ACTION_MOVE) {
			action = ACTION_NONE;
		} else if (Is_Move_Override()) {
			if (!(Keyboard->Down(Options.KeyForceMove1) || Keyboard->Down(Options.KeyForceMove2))) {
				action = ACTION_NONE;
			} else if (Class->ToBuild != RTTI_AIRCRAFTTYPE
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				&& !GameExtensions::RuleViews::DirectRally()
#endif
			) {
				if (!Is_In_Same_Zone(cell)) {
					action = ACTION_NOMOVE;
				}
				if (!Map[cell].IsUnderBridge && Map[cell].Passability != PASSABLE_LAND) {
					action = ACTION_NOMOVE;
				}
			}
		}
	}

	if (action == ACTION_ATTACK && PrimaryWeapon != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->IsEMPulseCannon) {
#else
		if (!PrimaryWeapon->Bullet->IsAntiGround || Class->IsEMPulseCannon) {
#endif
			action = ACTION_NONE;
		}
		if (CurrentMission == MISSION_DECONSTRUCTION) {
			action = ACTION_NONE;
		}
	}

	if (action != ACTION_ATTACK && Is_Move_Override() && House->Is_Player_Control()) {
		action = ACTION_MOVE;
	}
	return(action);
}

// FUNCTION: GAMEMD 0x00447780
void BuildingClass::Begin_Mode(BStateType bstate)
{
	QueueBState = bstate;
	if (BState == BSTATE_NONE || bstate == BSTATE_CONSTRUCTION || ScenarioInit) {
		QueueBState = BSTATE_NONE;
		BState = bstate;
		BuildingTypeClass::AnimControlType const * ctrl = Fetch_Anim_Control();

		if (ScenarioInit) {
			Begin_Anim(BANIM_IDLE, HealthRatio <= Rule->ConditionYellow);
		}
		if (ScenarioInit) {
			Begin_Anim(BANIM_ACTIVE_ONE, HealthRatio <= Rule->ConditionYellow);
		}
		if (ScenarioInit) {
			Begin_Anim(BANIM_ACTIVE_TWO, HealthRatio <= Rule->ConditionYellow);
		}
		if (ScenarioInit) {
			Begin_Anim(BANIM_ACTIVE_THREE, HealthRatio <= Rule->ConditionYellow);
		}
		if (ScenarioInit) {
			Begin_Anim(BANIM_ACTIVE_FOUR, HealthRatio <= Rule->ConditionYellow);
		}

		int rate = ctrl->Rate;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (bstate == BSTATE_CONSTRUCTION)
			rate = Class->FactoryRules.FrameDelay(ctrl->Count, Get_Mission() == MISSION_DECONSTRUCTION, Rule->BuildupTime);
#endif
		if (Class->Normalized && bstate != BSTATE_CONSTRUCTION) {
			rate = Options.Normalize_Delay(rate);
		}
		Animation.Set_Rate(rate);
		Animation.Set_Stage(ctrl->Start);
	}
}

// FUNCTION: GAMEMD 0x00447AC0
Coord BuildingClass::Center_Coord(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A retiring target can outlive its type. Route cleanup can still ask
	// for the last known position, but the foundation is no longer available.
	if (!Class) return PositionCoord;
#endif
	int h = (Class->Height(false) * (CELL_LEPTON_H / 2)) - (CELL_LEPTON_H / 2);
	int w = (Class->Width() * (CELL_LEPTON_W / 2)) - (CELL_LEPTON_W / 2);

	return(PositionCoord + Coord(w, h));
}

// FUNCTION: GAMEMD 0x00447B20
Coord BuildingClass::Docking_Coord(TechnoClass * docker) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->IsDockUnload) {
		const auto &offset = Class->DockUnloadCell;
		return Coord(Get_Cell() + Cell(offset.X, offset.Y), PositionCoord.Z);
	}
#endif
	if (Class->IsWeeder) {
		Cell cell = PositionCell + Cell(2, 1);
		Coord coord = Coord(cell, 0);
		coord.Z = PositionCoord.Z;
		return(coord);
	}

	Coord coord;

	if (Class->IsRefinery) {
		return(BASECLASS::Docking_Coord(docker) + Coord(CELL_LEPTON_W / 2, 0, 0));
	} else if (Class->Bunker && docker != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->Width() & 1) return Center_Coord();
#endif
		Dir256 dir = ::Direction(Center_Coord(), docker->Center_Coord()).As_Dir256();
		if (dir >= 0 && dir < 0x40) {
			return(Center_Coord() + Coord(CELL_LEPTON_W / 2, -CELL_LEPTON_H / 2, 0));
		} else if (dir >= 0x40 && dir < 0x80) {
			return(Center_Coord() + Coord(CELL_LEPTON_W / 2, CELL_LEPTON_H / 2, 0));
		} else if (dir >= 0x80 && dir < 0xC0) {
			return(Center_Coord() + Coord(-CELL_LEPTON_W / 2, CELL_LEPTON_H / 2, 0));
		} else {
			return(Center_Coord() + Coord(-CELL_LEPTON_W / 2, -CELL_LEPTON_H / 2, 0));
		}
	} else if (!Class->IsHelipad && !Class->IsCanUnitRepair) {
		return(BASECLASS::Docking_Coord(docker));
	} else {
		switch (Class->NumberOfDocks) {
			case 0:
				return(Center_Coord());

			case 1:
				return(Center_Coord() + Class->DockingOffsets[0]);

			default:
				int index = FindLinkIndex(docker);
				if (index >= 0 && index < Class->NumberOfDocks) {
					return(Center_Coord() + Class->DockingOffsets[index]);
				}
				return(Center_Coord());
		}
	}
	return(coord);
}

// FUNCTION: GAMEMD 0x00447E00
int BuildingClass::DistanceToDockingCoord(TechnoClass * docker) const
{
	return(Docking_Coord(docker).Distance_To(docker->Center_Coord()));
}

// FUNCTION: GAMEMD 0x00447E90
Coord BuildingClass::Destination_Coord(TechnoClass * docker) const
{
	if (Class->IsHelipad) {
		return(Docking_Coord(docker));
	}
	if (Class->IsCanUnitRepair || Class->Bunker) {
		return(Docking_Coord(docker));
	}
	return(Center_Coord());
}

// FUNCTION: GAMEMD 0x00447F10
FireErrorType BuildingClass::Can_Fire(AbstractClass * target, int which, bool check_range) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Contested && GameExtensions::Units::Roster()) return FIRE_ILLEGAL;
	if (Occupants.Count() && GameExtensions::Garrison::firing!=this &&
		GameExtensions::Garrison::Independent(*this)) return FIRE_REARM;
#endif
	if (Class->CanBeOccupied && (!Class->CanOccupyFire || !GetOccupantCount())) {
		return(FIRE_ILLEGAL);
	}
	if (IsBeingDrained()) {
		return(FIRE_ILLEGAL);
	}
	if (Class->IsEMPulseCannon) {
		return(FIRE_CANT);
	}
	if (Get_Mission() == MISSION_DECONSTRUCTION || Get_Mission() == MISSION_CONSTRUCTION) {
		return(FIRE_ILLEGAL);
	}
	if (!IsPowerOnline()) {
		return(FIRE_CANT);
	}
	if (DelayBeforeFiring) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!PrismSupportTarget || !Class->Prism.BreakSupport || !AresPrism::CanAttack(*Class))
#endif
		return(FIRE_REARM);
	}

	FireErrorType canfire = TechnoClass::Can_Fire(target, which, check_range);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A repair pulse is aimed at the depot's own cell. Release a healed
	// trigger before wasting another charge. Leave explicit orders alone.
	if (canfire == FIRE_OK && ShouldLoseTargetNow && target == TarCom && target != this) {
		const auto* slot = Get_Class_Weapon_Data(which);
		const auto* gun = slot ? slot->Weapon : nullptr;
		if (gun && gun->AreaFire && gun->Attack < 0) {
			const auto* patient = As_Techno(target);
			if (patient && House->Is_Ally(patient) && patient->HealthRatio >= Rule->ConditionGreen)
				return FIRE_ILLEGAL;
		}
	}
#endif
	if (canfire == FIRE_OK && Is_Turret_Equipped()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto* data=Get_Class_Weapon_Data(which);
		if (data && data->Weapon && data->Weapon->OmniFire) return FIRE_OK;
#endif
		DirType towards = Aim_Direction(target);
		DirType by = Class->IsTurretAnimAVoxel ? DIR_MIN : DIR_STEP_32;
		if (!PrimaryFacing.Current().Is_Complete_Turn(towards, by)) {
			return(FIRE_FACING);
		}
	}
	return(canfire);
}

// FUNCTION: GAMEMD 0x00448070
bool BuildingClass::FUN_00448070(bool demote)
{
	RTTIType type = Class->ToBuild;
	if (type == RTTI_NONE) {
		return(false);
	}
	bool was = IsLeader;
	int count = House->Buildings.Count();
	BuildingClass * building;
	for (int index = 0; index < count; index++) {
		building = House->Buildings[index];
		if (!building->IsInLimbo && building->IsLeader) {
			if (building->Class->ToBuild == type) {
				if ((Class->Naval && building->Class->Naval) || (!Class->Naval && !building->Class->Naval)) {
					if (demote) {
						building->IsLeader = false;
						IsLeader = true;
					}
					goto done;
				}
			}
		}
	}
	IsLeader = true;
done:
	if (Class->ToBuild == RTTI_BUILDINGTYPE) {
		House->FUN_0050DB00(this);
	}
	return(IsLeader != was);
}

// FUNCTION: GAMEMD 0x00448160
bool BuildingClass::Toggle_Primary(void)
{
	if (Class->ToBuild == RTTI_NONE) {
		return(IsLeader);
	}
	if (IsLeader) {
		IsLeader = false;
	} else {
		int count = House->Buildings.Count();
		for (int index = 0; index < count; index++) {
			BuildingClass * building = House->Buildings[index];
			if (!building->IsInLimbo && building->Class->ToBuild == Class->ToBuild &&
				((Class->Naval && building->Class->Naval) || (!Class->Naval && !building->Class->Naval))) {
				building->IsLeader = false;
			}
		}
		IsLeader = true;
		if (House->Is_Player_Control()) {
			VoxClass::Play("EVA_PrimaryBuildingSelected", -1, -1);
		}
		if (Class->ToBuild == RTTI_BUILDINGTYPE) {
			House->FUN_0050DB00(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			GameExtensions::Yard::Building(*this, true);
#endif
		}
	}
	Mark(MARK_CHANGE);
	return(IsLeader);
}

// FUNCTION: GAMEMD 0x00448260
bool BuildingClass::Captured(HouseClass * newowner, bool announce)
{
	if (newowner != House) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->Tunnel.ID || GameExtensions::Site::Order(*this)) return false;
		// A deployed vehicle keeps its vehicle capture semantics.
		if (announce && IsStrange()) announce = false;
		GameExtensions::UpgradeWork::Cancel(*this,true);
		SiegeHit=SiegeReview=-1;
		YR::Common::Engine::OwnerTransfer transfer(*this, newowner);
		BeforeRaid = -1;
#endif
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		if (AttachedBomb != NULL && !Class->CanBeOccupied) {
			AttachedBomb->Disarm();
		}
#endif
		if (Class->IsCloakGenerator) {
			newowner->HasCloakGenerator = true;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AresIncome::Capture(*this, *newowner);
		if (House != newowner && House->FirestormDefenseActivated) AresFirestorm::Offline(*this);
		if (Prism.Root && (!Class->Prism.Allies || !PrismSupportTarget ||
			!newowner->Is_Ally(PrismSupportTarget->House) || !newowner->Is_Ally(Prism.Root->House)))
			AresPrism::Cancel(*this);
#else
		if (House->Class->IsMultiplayPassive) {
			int startup_cash = Class->ProduceCashStartup;
			if (startup_cash) {
				newowner->Refund_Money(startup_cash);
				CashProductionTimer = Class->ProduceCashDelay;
			}
		}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (House != newowner) Clear_Radar_Viewers();
#else
		if (SpiedBy & (1 << newowner->Class->House)) {
			SpiedBy -= (1 << newowner->Class->House);
			if (Class->IsRadar) {
				Update_Radar_Spied();
			}
		}
#endif
		IsLeader = false;
		if (Class->IsLaserFencePost) {
			Update_Laser_Fence_Connections(0);
		}
		if (House->Is_Player_Control() || newowner->Is_Player_Control()) {
			if (!newowner->Class->IsMultiplayPassive && announce) {
				if (Class->NeedsEngineer) {
					if (House != newowner) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						const char *label = newowner->Is_Player_Control() ? Class->CaptureLabel : Class->LostLabel;
						if (*label && PlayerPtr) {
							const auto text = StringTable::LoadString(label, nullptr, __FILE__, __LINE__);
							if (text && *text) Session.Messages.Add_Message(nullptr, 0, text, PlayerPtr->Scheme,
								TextPrintType(0x4046), int(Rule->MessageDelay * TICKS_PER_MINUTE), false);
						}
#endif
						if (House->Is_Player_Control()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							if (Class->LostEvaEvent >= 0) VoxClass::PlayIndex(Class->LostEvaEvent, -1, -1);
							else if (Class->LostEvaEvent == -2)
#endif
							VoxClass::Play("EVA_TechBuildingLost", -1, -1);
						}
						if (newowner->Is_Player_Control()) {
							if (newowner->Is_Player_Control()) {
								int capture_event = Class->CaptureEvaEvent;
								if (capture_event != -1) {
									VoxClass::PlayIndex(capture_event, -1, -1);
								}
							}
						}
					}
				} else if (RadarEventClass::Create(RADAREVENT_BUILDING_CAPTURED, Get_Cell())) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					VoxClass::Play(GameExtensions::RuleViews::CaptureVoice(newowner->Is_Player_Control()), -1, -1);
#else
					VoxClass::Play("EVA_BuildingCaptured", -1, -1);
#endif
				}
			}
			Map.PowerClass::IsToRedraw = true;
			Map.Flag_To_Redraw(GS_REDRAW_DIRTY);
		}
		IsToDisplay = true;
		HasEngineer = true;
		if (Class->NeedsEngineer) {
			Power_On();
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if ((Session.Type == GAME_INTERNET || YR::Spawn::StatisticsEnabled()) && !Techno_Type_Class()->DontScore) {
#else
		if (Session.Type == GAME_INTERNET && !Techno_Type_Class()->DontScore) {
#endif
			newowner->CapturedBuildings.Increment_Unit_Total(Class->HeapID);
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Capture can sever the radio links. Keep the successful registrations
		// until the building itself has changed hands, in native dock order.
		using DockTransfer = YR::Common::Relations::Engine::DockTransfer;
		std::vector<DockTransfer> reestablish, redirects;
		if (GameExtensions::RuleViews::SyncDockedOwner(Class)) {
			for (int index = 0; index < RadioLinkCount(); ++index) {
				auto *contact = FUN_0065AD30(index);
				if (!contact || !(contact->AbstractFlags & 4)) continue;
				DockTransfer dock(*contact);
				const auto reply = Transmit_Message(RADIO_NEED_TO_MOVE, contact);
				contact = dock.ResolveContact();
				if (!contact) continue;
				if (reply == RADIO_ROGER && (Class->IsWeaponsFactory ||
					::Distance(contact->Center_Coord(), Docking_Coord(contact)) < CELL_LEPTON / 4) &&
					dock.Capture(newowner)) {
					if (reestablish.empty()) reestablish.reserve(RadioLinkCount());
					reestablish.push_back(dock);
				} else if ((contact = dock.ResolveContact()) != nullptr) {
					// An inbound full counter harvester loses its return mission
					// when RUN_AWAY replaces ENTER with GUARD. Only restart the
					// existing harvest mission after releasing this exact link.
					auto* truck=Class->IsRefinery && contact->Fetch_RTTI()==RTTI_UNIT
						? static_cast<UnitClass*>(contact) : nullptr;
					const bool retry=truck && truck->Class->Harvester && !truck->Class->Weeder &&
						truck->House==House && !truck->IsDumping && !truck->IsTethered &&
						truck->MissionQueue==MISSION_NONE && truck->Get_Mission()==MISSION_ENTER &&
						GameExtensions::Counters::Gather(*truck,-1)>=1.;
					Transmit_Message(RADIO_RUN_AWAY, contact);
					if (auto *remaining = dock.ResolveContact()) Transmit_Message(RADIO_OVER_OUT, remaining);
					if (retry) redirects.push_back(dock);
				}
			}
		}
#else
		DynamicVectorClass<Reestablish *> reestablish;
		for (int index = 0; index < RadioLinkCount(); index++) {
			TechnoClass * contact = FUN_0065AD30(index);
			if (contact != NULL) {
				bool captured = false;
				bool was_tethered = false;
				if (!(contact->AbstractFlags & 4)) {
					contact = NULL;
				} else if (Transmit_Message(RADIO_NEED_TO_MOVE, contact) == RADIO_ROGER &&
					(Class->IsWeaponsFactory || ::Distance(contact->Center_Coord(), Docking_Coord(contact)) < CELL_LEPTON / 4)) {
					was_tethered = contact->IsTethered;
					contact->Captured(newowner);
					captured = true;
				}
				if (!captured) {
					Transmit_Message(RADIO_RUN_AWAY, contact);
					Transmit_Message(RADIO_OVER_OUT, contact);
				} else {
					Reestablish * record = new Reestablish(contact, was_tethered);
					reestablish.Add(record);
				}
			}
		}
#endif

		if (Factory != NULL) {
			Factory->Abandon();
			delete Factory;
			Factory = NULL;
		}
		House->Active_Remove(this);
		HouseClass * oldowner = House;
		TargetClass tocap = this;
		IsCaptured = true;
		if (Rule->BuildConst.Is_In_List(Class)) {
			oldowner->ConYards.Delete(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			oldowner->Bias_Base_Spawn();
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			ProductionAdmission::LostYard(*oldowner,Fetch_ID());
#endif
		}
		if (Class->IsCanUnitRepair) {
			oldowner->UnitRepairStations.Delete(this);
		}
		if (Class->Grinding) {
			oldowner->Grinders.Delete(this);
		}
		if (IsAbsorbAllowed()) {
			oldowner->Absorbers.Delete(this);
		}
		if (Class->Bunker) {
			oldowner->Bunkers.Delete(this);
		}
		if (Class->CanBeOccupied && Class->Level > -1) {
			oldowner->Occupiables.Delete(this);
		}
		if (Class->Cloning) {
			oldowner->CloningVats.Delete(this);
		}
		if (Class->SecretLab) {
			oldowner->SecretLabs.Delete(this);
		}
		if (Class->PsychicDetectionRadius > 0) {
			oldowner->PsychicDetectionBuildings.Delete(this);
		}
		if (Class->FactoryPlant) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (oldowner->FactoryPlants.RemoveAll(this)) oldowner->CalculateCostMultipliers();
#else
			oldowner->FactoryPlants.Delete(this);
			oldowner->CalculateCostMultipliers();
#endif
		}
		oldowner->Buildings.Delete(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		BuildingIndex::SuperMembership(*oldowner,*this,false);
		// Only completed sites have contributed these bonuses. Grand_Opening
		// will add them once to the new owner when construction finishes.
		const bool wasOpen = ActuallyPlacedOnMap;
		if (wasOpen) {
#endif
		if (Class->OrePurifier) {
			oldowner->NumOrePurifiers--;
		}
		if (Class->InfantryGainSelfHeal && ActuallyPlacedOnMap) {
			House->InfantrySelfHeal -= Class->InfantryGainSelfHeal;
			if (House->InfantrySelfHeal < 0) House->InfantrySelfHeal = 0;
		}
		if (Class->UnitsGainSelfHeal && ActuallyPlacedOnMap) {
			House->UnitsSelfHeal -= Class->UnitsGainSelfHeal;
			if (House->UnitsSelfHeal < 0) House->UnitsSelfHeal = 0;
		}
		if (Class->IsHelipad) {
			oldowner->AirportDocks -= Class->NumberOfDocks;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		}
#endif
		if (Class->IsCloakGenerator) {
			Disable_Cloak_Generator();
			CurrentCloakRadius = 1;
			Cloaking_AI(true);
		}
		if (Class->GapGenerator) {
			DestroyGap();
		}
		vt_entry_48C(false, false, false, NULL);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (SensorActive) SensorArrayDeactivate(CELL_NONE);
		if (DisguiseDetectorActive) DisguiseDetectorDeactivate(CELL_NONE);
		if (PulseIndex>=0) Cancel_Pulse_Mission(*this);
		// TechnoClass::Captured queues guard. Do not let it interrupt the
		// current buildup, including a capture on the last animation frame.
		const bool buildingUp = !wasOpen && CurrentMission == MISSION_CONSTRUCTION && BState == BSTATE_CONSTRUCTION;
		const bool buildupReady = IsReadyToCommence;
		if (buildingUp) IsReadyToCommence = false;
		if (!BASECLASS::Captured(newowner)) return false;
		PulseIndex = LastSuperWeaponIndex = -1;
#else
		BASECLASS::Captured(newowner);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->IsSensorArray) SensorArrayActivate(CELL_NONE);
		if (Class->DetectDisguise) DisguiseDetectorActivate(CELL_NONE);
		AresRequirements::Capture(*this, *newowner);
#endif
		if (Class->IsCloakGenerator && IsPowerOnline()) {
			Enable_Cloak_Generator();
		}
		if (Class->GapGenerator && IsPowerOnline()) {
			CreateGap();
		}
		FUN_00448070(false);
		oldowner->ToCapture = this;
		oldowner->Recalc_Center();
		House->Recalc_Center();
		if (House->ToCapture == this) {
			House->ToCapture = NULL;
		}
		if (oldowner->Is_Player_Control() && Class->IsConstructionYard) {
			Map.PendingObjectPtr = NULL;
			Map.PendingObject = NULL;
			Map.PendingHouse = HOUSE_NONE;
			Map.Set_Cursor_Shape(NULL);
		}
		House->Active_Add(this);
		IsRepairing = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!buildingUp)
#endif
		Grand_Opening(true);
		if (Class->IsLaserFencePost) {
			Init_Laser_Fence();
			Init_Laser_Fence_Frame();
		}
		if (House->Is_Player_Control()) {
			UpdateSight(false, false, false, NULL, 0);
			Map.Flag_To_Redraw(GS_REDRAW_TACTICAL);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		SpiedBy &= ~newowner->Spy_Mask();
#else
		if (SpiedBy & (1 << newowner->Class->House)) {
			SpiedBy &= ~(1 << newowner->Class->House);
		}
#endif
		Update_Anim_Appearance();
		if (Rule->BuildConst.Is_In_List(Class)) {
			newowner->ConYards.Add(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			newowner->Bias_Base_Spawn();
#endif
		}
		if (Class->IsCanUnitRepair) {
			newowner->UnitRepairStations.Add(this);
		}
		if (Class->Grinding) {
			newowner->Grinders.Add(this);
		}
		if (IsAbsorbAllowed()) {
			newowner->Absorbers.Add(this);
		}
		if (Class->Bunker) {
			newowner->Bunkers.Add(this);
		}
		if (Class->CanBeOccupied && Class->Level > -1) {
			newowner->Occupiables.Add(this);
		}
		if (Class->Cloning) {
			newowner->CloningVats.Add(this);
		}
		if (Class->SecretLab) {
			newowner->SecretLabs.Add(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (newowner != oldowner) AresRequirements::PickBoon(*this, true);
#endif
		}
		if (Class->PsychicDetectionRadius > 0) {
			newowner->PsychicDetectionBuildings.Add(this);
		}
		if (Class->FactoryPlant) {
			newowner->FactoryPlants.Add(this);
			newowner->CalculateCostMultipliers();
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (newowner->Buildings.Add(this)) BuildingIndex::SuperMembership(*newowner,*this,true);
#else
		newowner->Buildings.Add(this);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AresPowers::Refresh(*this);
		if (Class->IsFirestormWall) AresFirestorm::Links(Get_Cell(), this);
		if (wasOpen) {
#endif
		if (Class->OrePurifier) {
			House->NumOrePurifiers++;
		}
		if (Class->InfantryGainSelfHeal) {
			House->InfantrySelfHeal += Class->InfantryGainSelfHeal;
		}
		if (Class->UnitsGainSelfHeal) {
			House->UnitsSelfHeal += Class->UnitsGainSelfHeal;
		}
		if (Class->IsHelipad) {
			House->AirportDocks += Class->NumberOfDocks;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		}
#endif
		if (Class->ToBuild != RTTI_NONE) {
			oldowner->Update_Factories(Class->ToBuild, Class->Naval, 0);
			newowner->Update_Factories(Class->ToBuild, Class->Naval, 0);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		for (const auto &dock : reestablish) dock.Reconnect(*this, newowner);
		// Reuse the native dock selection only after ownership has settled.
		for (const auto &dock : redirects) {
			auto *truck = static_cast<UnitClass *>(dock.ResolveContact());
			if (!truck || truck->House != oldowner || !truck->IsActive || truck->IsInLimbo ||
				truck->Strength <= 0 || truck->HasAnyLink() ||
				(truck->MissionQueue != MISSION_NONE && truck->MissionQueue != MISSION_GUARD) ||
				(truck->Get_Mission() != MISSION_ENTER && truck->Get_Mission() != MISSION_GUARD)) continue;
			auto *next = truck->TryNearestDockBuilding((TypeList<BuildingTypeClass *> *)&truck->Class->Dock, 0, 0);
			if (!next || next == this || next->House != oldowner) continue;
			truck->QueueMission(MISSION_ENTER, false);
			truck->Assign_Destination(next, true);
		}
#else
		for (int i = 0; i < reestablish.Count(); i++) {
			Transmit_Message(RADIO_HELLO, reestablish[i]->Contact);
			if (reestablish[i]->WasTethered) {
				IsTethered = true;
				reestablish[i]->Contact->IsTethered = true;
			}
		}
#endif
		if (Session.Type != GAME_NORMAL && !newowner->Is_Human_Player() && InitialOwner != newowner &&
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			InitialOwner && InitialOwner->Class &&
			!InitialOwner->Class->IsMultiplayPassive &&
			GameExtensions::Battle::Advice::Actor(YR_B_ECON_CAPTURE_SELL,*this)) {
#else
			!InitialOwner->Class->IsMultiplayPassive) {
#endif
			Sell_All_Upgrades();
		}
		oldowner->Production_Status_Changed();
		newowner->Production_Status_Changed();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::Yard::Lost(*this);
		if (buildingUp && CurrentMission == MISSION_CONSTRUCTION && BState == BSTATE_CONSTRUCTION) {
			MissionQueue = MISSION_NONE;
			QueueBState = BSTATE_NONE;
			IsReadyToCommence = buildupReady;
		}
		if (Class->IsPowered || Class->PoweredSpecial) FUN_004549B0();
		transfer.Commit();
#endif
		return(true);
	}
	return(false);
}


// FUNCTION: GAMEMD 0x00449410
int BuildingClass::Sort_Y(void) const
{
	int y = BASECLASS::Sort_Y();
	return(y + (Class->IsTurretAnimAVoxel != 0 ? 32 : 0) - (Class->IsGate != 0 ? 16 : 0));
}

// FUNCTION: GAMEMD 0x00449440
MoveType BuildingClass::Can_Enter_Cell(CellClass const * cell, FacingType dir, int cell_height, CellClass const *, bool) const
{
	Cell c = cell->CellID;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->UndeploysInto && IsDown && CurrentMission != MISSION_NONE) {
		const auto* vehicle = Class->UndeploysInto;
		if (unsigned(vehicle->Speed) >= SPEED_COUNT || unsigned(vehicle->MZone) >= MZONE_COUNT) return MOVE_NO;
		return cell->Is_Clear_To_Move(vehicle->Speed, false, false, -1, vehicle->MZone) ? MOVE_OK : MOVE_NO;
	}
#else
	if (Class->UndeploysInto && IsDown) {
		return(Map[c].Is_Clear_To_Build(Class->Speed, (BuildingTypeClass *)Class, House) ? MOVE_OK : MOVE_NO);
	}
#endif
	return(Class->Legal_Placement(c, House) ? MOVE_OK : MOVE_NO);
}

// FUNCTION: GAMEMD 0x004494C0
bool BuildingClass::Can_Demolish(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (BeforeRaid >= 0 || Class->Fort.Intact.Enabled()) return false;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->IsFirestormWall && House->FirestormDefenseActivated) return false;
#endif
	if (IsBeingDrained() || Class->IsUnsellable) {
		return(false);
	}
	if (HasBuildupData && BState != BSTATE_CONSTRUCTION && Get_Mission() != MISSION_DECONSTRUCTION && Get_Mission() != MISSION_CONSTRUCTION) {
		return(true);
	}
	if (Class->IsFirestormWall && !House->FirestormDefenseActivated) {
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00449540
bool BuildingClass::Clear_Weapons_Factory_Bib(void)
{
	if (Class->IsWeaponsFactory) {
		Cell exit = Class->ExitList[10];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->CustomFoundation && exit == REFRESH_EOL) exit = Cell(Class->Width(), Class->Height() / 2);
#endif
		Cell cell = exit + PositionCell;
		Cell cell2 = Cell(cell.X - 1, cell.Y);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		cell2=GameExtensions::RuleViews::FactoryDoor(*this,cell2);
		if (!Map.Is_Valid(cell2)) return true;
#endif
		Coord coord = cell2.As_Coord();
		CellClass * cellptr = &Map[cell2];

		TechnoClass * tech = cellptr->Cell_Techno(Point2D(0, 0), false, this);
		if (tech != NULL) {
			DebugString("Weapons factory clearing %s from bib\n", (const char *)tech->Techno_Type_Class()->IniName);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (Rule->ExtendedScatterAction) {
				cellptr->Incoming_Traffic(this,false);
				return true;
			}
#endif
			cellptr->Incoming(COORD_NONE, true, true);
			for (FacingType f = FACING_FIRST; f < FACING_COUNT; f++) {
				CellClass * cptr = &cellptr->Adjacent_Cell(f);
				TechnoClass * tech = cptr->Cell_Techno(Point2D(0, 0), false, this);
				if (tech != NULL) {
					DebugString("Weapons factory clearing %s from bib area\n", (const char *)tech->Techno_Type_Class()->IniName);
					cptr->Incoming(coord, true, true);
				}
			}
			return(true);
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x004496B0
int BuildingClass::Do_MISSION_GUARD(void)
{
	if (Techno_Type_Class()->IsGattling) {
		GattlingRateDown(MissionAccumulateTime);
		MissionAccumulateTime = 0;
	}

	if (Is_Weapon_Equipped()) {
		IsReadyToCommence = true;
		if (!Class->IsEMPulseCannon) {
			bool idle = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (Class->SuperWeapon != -1 && FirstActiveSWIdx() == SUPER_NONE) {
#else
			if (Class->SuperWeapon != -1 && SuperWeapons[Class->SuperWeapon]->Class->AuxBuilding && House->ABQuantity.Value(SuperWeapons[Class->SuperWeapon]->Class->AuxBuilding->HeapID) == 0) {
#endif
				idle = true;
			} else if (Class->SuperWeapon == -1) {
				idle = true;
			}
			if (idle) {
				if (!Class->CanBeOccupied || GetOccupantCount() > 0) {
					if (TarCom != NULL) {
						QueueMission(MISSION_ATTACK, false);
						Commence();
						return(1);
					}
				}
			}
		}
	} else {
		if (Class->IsHasStupidGuardMode) {
			return(100);
		}

		switch (Status) {
			case 0:
				Begin_Mode(BSTATE_IDLE);
				Status = 1;
				break;

			case 1:
				if (Class->IsCanUnitRepair || Class->IsCanUnitReload || Class->Bunker) {
					for (int index = 0; index < RadioLinkCount(); index++) {
						TechnoClass * contact = FUN_0065AD30(index);
						if (contact != NULL && contact->Is_Techno() &&
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							((Class->IsCanUnitReload && contact->Fetch_RTTI() == RTTI_AIRCRAFT &&
								contact->Strength < contact->TClass->MaxStrength && !contact->In_Air()) ||
								(contact->Mission == MISSION_ENTER && Distance_To(contact) < CELL_LEPTON / 4))) {
#else
							contact->Mission == MISSION_ENTER && Distance_To(contact) < CELL_LEPTON / 4) {
#endif
							if (Transmit_Message(RADIO_NEED_TO_MOVE, contact) == RADIO_ROGER) {
								QueueMission(MISSION_REPAIR, false);
								return(1);
							}
						}
					}
				}
				if (Class->IsWeaponsFactory) {
					Clear_Weapons_Factory_Bib();
				}
				break;

			default:
				break;
		}

		if (Class->IsCanUnitReload && HasAnyLink()) {
			if (Transmit_Message(RADIO_PREPARED) != RADIO_ROGER && Transmit_Message(RADIO_NEED_TO_MOVE) == RADIO_ROGER) {
				QueueMission(MISSION_REPAIR, false);
			}
		}
		if (Class->IsCanUnitRepair) {
			return(Current_Mission_Control().Normal_Delay() + Random_Pick(0, 2));
		}
		return(Current_Mission_Control().Normal_Delay() * 3 + Random_Pick(0, 2));
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto delay=GameExtensions::RuleViews::Retry(Class);
	if (delay.low>=0) return delay.high==delay.low ? delay.low : Random_Pick(delay.low,delay.high);
#endif
	return(Current_Mission_Control().AA_Delay() + Random_Pick(0, 2));
}

// FUNCTION: GAMEMD 0x00449A40
int BuildingClass::Do_MISSION_GUARD_AREA(void)
{
	return(Do_MISSION_GUARD());
}

// FUNCTION: GAMEMD 0x00449A50
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static void Advance_Site_Queue(BuildingClass& b,FactoryClass& order)
{
	if (GameExtensions::Lines::ManagedBuilding(*b.House,b.Fetch_ID())) {
		GameExtensions::Lines::Placed(*b.House,b.Fetch_ID());
		return;
	}
	if (b.House==PlayerPtr) Map.Abandon_Production(RTTI_BUILDINGTYPE,b.Class->HeapID,&order);
	order.Resume_Queue();
}
static void Retire_Site_Particles(BuildingClass& b)
{
	auto* system=b.ParticleSystems[2];
	if (system && system->Class==b.Class->NaturalParticleSystem && GameExtensions::Site::ContinuousParticles(b))
		system->IsMarkedForDeletion=true;
}

void GameExtensions::Site::UpdateParticles(BuildingClass& b,FactoryClass& order)
{
	if (!b.Class->NaturalParticleSystem) return;
	if (!b.IsActive || b.Strength<=0 || b.IsInLimbo || b.Cloak!=UNCLOAKED ||
		order.Is_Suspended() || order.Is_On_Hold() || order.Has_Completed()) {
		Retire_Site_Particles(b);
		return;
	}
	// Native Unlimbo owns the initial emitter. A fading system continues to
	// own its particles until the engine retires it, even after we replace it.
	auto* current=b.ParticleSystems[2];
	if (current && (!current->IsMarkedForDeletion || current->Class!=b.Class->NaturalParticleSystem)) return;
	if (ContinuousParticles(b))
		b.ParticleSystems[2]=new ParticleSystemClass(b.Class->NaturalParticleSystem,
			b.PositionCoord+b.Class->NaturalParticleLocation,&Map[b.Get_Coord()],nullptr,COORD_NONE,nullptr);
}

void GameExtensions::Site::Lost(BuildingClass& b,FactoryClass& order)
{
	// Explicit cancellation owns the refund and queue under ScenarioInit.
	Retire_Site_Particles(b);
	if (!GameActive || ScenarioInit || order.Get_Object()!=&b) return;
	order.Detach(&b);
	if (!order.Is_AI_Site() && !Core::Delivery(order)) Advance_Site_Queue(b,order);
}
bool GameExtensions::Site::Finish(BuildingClass& b,FactoryClass& order)
{
	if (b.Strength<=0 || Order(b)!=&order || !order.Completed()) return false;
	Retire_Site_Particles(b);
	b.House->Tracking_Active_Add(&b,false);
	b.House->Active_Add(&b);
	b.House->IsRecalcNeeded=true;
	if (Core::Delivery(order)) {
		b.House->Just_Built(&b);
	} else if (order.Is_AI_Site()) {
		if (b.House->BuildStructure==b.Class->HeapID) b.House->BuildStructure=STRUCT_NONE;
		b.House->Just_Built(&b);
	} else Advance_Site_Queue(b,order);
	return true;
}
#endif

int BuildingClass::Do_MISSION_CONSTRUCTION(void)
{
	switch (Status) {
		case 0:
			Begin_Mode(BSTATE_CONSTRUCTION);
			Transmit_Message(RADIO_BUILDING);
			{
				int sound = Class->BuildupSound;
				if (sound == -1) {
					sound = Rule->Construction;
				}
				if (sound != -1) {
					VocClass::PlayAt(sound, PositionCoord, &Audio7);
				}
			}
			IsToDisplay = true;
			Status = 1;
			break;

		case 1:
			IsToDisplay = true;
			FUN_00750D40(PositionCoord, &Audio7);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (auto* order=GameExtensions::Site::Order(*this)) {
				// AI yards own delivery, including their sound and queue teardown.
				if (order->Is_AI_Site() || !GameExtensions::Site::Finish(*this,*order)) {
					IsReadyToCommence=false;
					return 1;
				}
				IsReadyToCommence=true;
			}
#endif
			if (IsReadyToCommence) {
				Transmit_Message(RADIO_COMPLETE);
				Transmit_Message(RADIO_OVER_OUT);
				Begin_Mode(BSTATE_IDLE);
				Grand_Opening();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// A deploy-to-fire unit leaves its target suspended during
				// construction. Respect a later order or a detached target.
				if (SuspendedMission == MISSION_NONE && SuspendedTarCom) {
					if (MissionQueue == MISSION_NONE) {
						TarCom = SuspendedTarCom;
						QueueMission(MISSION_ATTACK, false);
					}
					SuspendedTarCom = nullptr;
				} else
#endif
					QueueMission(MISSION_GUARD, false);
				if (!Class->IsLaserFence) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (ConstructionFacing<0) {
						if (auto* b=GameExtensions::RuleViews::BuildingPolicy(Class);b && (b->random || b->face>=0))
							ConstructionFacing=GameExtensions::RuleViews::StartFacing(*b,ConstructionFacing);
					}
					PrimaryFacing.Set(ConstructionFacing<0 ? Class->StartFace : Dir256(ConstructionFacing));
#else
					PrimaryFacing.Set(Class->StartFace);
#endif
				}
				Class->Free_Buildup_Data();
				Audio7.EndLooping();
			}
			break;

		default:
			break;
	}
	return(1);
}

// FUNCTION: GAMEMD 0x00449BC0
bool BuildingClass::Can_Be_Undeployed(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (CurrentMission==MISSION_DECONSTRUCTION && GameExtensions::MapActions::Selling(Status))
		return false;
#endif
	if (Class->UndeploysInto) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// An accepted 511 order is already committed. Later changes to the
		// redeploy option must not turn the running pack animation into a sale.
		if (CurrentMission == MISSION_DECONSTRUCTION && GameExtensions::MapActions::Packing(Status))
			return true;
		if (Class->CanSellUndeploy()) return ArchiveTarget != nullptr;
#endif
		if (!Class->IsConstructionYard) {
			return(true);
		}
		if (ArchiveTarget && House->Is_Human_Player()) {
			if (Yard_Repack_Enabled() &&
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				(MindControlledBy == NULL || GameExtensions::TechnoFeatures(PH_ALLOW_DEPLOY_CONTROLLED_MCV))
#else
				MindControlledBy == NULL
#endif
			) {
				return(true);
			}
		}
	}
	return(false);
}


// FUNCTION: GAMEMD 0x00449C30
int BuildingClass::Do_MISSION_DECONSTRUCTION(void)
{
	int i;
	Repair(0);
	bool selected = IsSelected;
	enum { INITIAL, HOLDING, DURING };
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// MissionClass saves Status. Keep all three existing phases unchanged,
	// and carry a completed prepayment through both waiting states, including
	// after load when the original rules or extension may no longer be active.
	enum { HOLDING_PAID = 3, DURING_PAID = 4 };
	namespace Script = GameExtensions::MapActions;
	// Latch the choice before any early refund or subsequent target invalidation.
	if (Status == INITIAL && !UpgradeLevel && Class->CanSellUndeploy())
		Status = ArchiveTarget ? Script::PackInitial : Script::SaleInitial;
	const auto settle = [this](bool begin, int native) {
		if (Status == DURING_PAID || Status == HOLDING_PAID || Script::PaidSale(Status)) return;
		const auto* api = GameExtensions::RefundService();
		const auto flags = api ? api->sale_flags(api->state, Class->Name()) : 0u;
		if (begin) {
			if (!(flags & YR_REFUND_EARLY)) return;
			native = Refund_Amount();
			// Mark even zero before crediting the house.
			Status = Status==Script::SaleInitial ? int(Script::SaleHoldingPaid) : int(HOLDING_PAID);
		}
		const int amount = api ? api->amount(api->state, Class->Name(), YR_REFUND_SELL,
			native, Class->Soylent, Strength, Class->MaxStrength) : native;
		House->Refund_Money(amount);
		if ((flags & YR_REFUND_DISPLAY) && amount >= 0) GameExtensions::ShowIncome(this, amount);
	};
#endif
	switch (Status) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	case Script::SaleInitial:
	case Script::PackInitial:
#endif
	case INITIAL:
		if (Can_Be_Undeployed() && (Class->IsArtillary || Class->IsTickTank)) {
			Assign_Target(NULL);
		}
		if (Can_Be_Undeployed() && Class->UndeploysInto != NULL) {
			VoiceDeploy();
			if (Techno_Type_Class()->DeploySound != -1) {
				VocClass::PlayAt(Techno_Type_Class()->DeploySound, PositionCoord);
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		else if (!UpgradeLevel) settle(true, 0);
#endif
		if (SlaveManager != NULL && ArchiveTarget != Get_Cell_Ptr()
			&& Is_Target_Cell(ArchiveTarget) && As_Cell(ArchiveTarget)->Land_Type() == LAND_TIBERIUM) {
			SlaveManager->FUN_006B0DB0();
		}
		if (BunkerLinkedItem != NULL) UnloadBunker();
		if (UpgradeLevel) {
			TechnoClass * upgrade = (TechnoClass *)Upgrades[UpgradeLevel - 1]->Create_One_Of(House);
			House->Refund_Money(upgrade->Refund_Amount());
			delete upgrade;
			Remove_Upgrade();
			House->RecalcPower = true;
			House->RecalcRadar = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (IsOwnedByPlayer) VoxClass::Play(GameExtensions::RuleViews::SoldVoice(Class,"EVA_StructureSold"));
#else
			if (IsOwnedByPlayer) VoxClass::Play("EVA_StructureSold");
#endif
			QueueMission(MISSION_GUARD, false);
			return(1);
		}
		IsReadyToCommence = false;
		SendToEachLink(RADIO_RUN_AWAY);
		if (Class->IsLaserFencePost) Toggle_Laser_Fence_Post(false);
		Remove_Damage_Fires();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Status == HOLDING_PAID || Status == Script::SaleHoldingPaid) break;
		if (Status == Script::SaleInitial) {
			Status = Script::SaleHolding;
			break;
		}
		if (Status == Script::PackInitial) {
			Status = Script::PackHolding;
			break;
		}
#endif
		Status = HOLDING;
		break;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	case Script::SaleHolding:
	case Script::SaleHoldingPaid:
	case Script::PackHolding:
	case HOLDING_PAID:
#endif
	case HOLDING:
		SendToEachLink(RADIO_OVER_OUT);
		if (!IsTethered) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const bool selling = !Can_Be_Undeployed();
			const bool hasChoice = Class->CanSellUndeploy();
			// Only buildings using the new choice have a latched order.
			// Keep the original survivor policy for ordinary deployables.
			const bool releaseSurvivors = hasChoice ? selling : (!ArchiveTarget || !Class->UndeploysInto);
			if (releaseSurvivors) {
#else
			if (ArchiveTarget == NULL || Class->UndeploysInto == NULL) {
#endif
				int count = How_Many_Survivors();
				bool engineer = false;
				Cell const * list = Occupy_List();
				int num_cells = 0;
				while (list[num_cells] != REFRESH_EOL) {
					++num_cells;
				}
				Cell origin = PositionCell;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (Class->Tunnel.ID) BuildingIndex::Remove(this);
#endif
				if ((Class->UnitAbsorb || Class->InfantryAbsorb) && Cargo.How_Many() > 0) {
					FootClass * passenger = Cargo.Detach_Object();
					do {
						if (passenger != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							if ((Class->Tunnel.ID || Class->CustomFoundation) && *list == REFRESH_EOL) list = Occupy_List();
#endif
							Cell exit_cell = origin + *list++;
							Coord exit = Coord(exit_cell) + Coord(0, 36, 0);
							if (passenger->Fetch_RTTI() == RTTI_UNIT) {
								exit = Map[exit].Center_Coord();
							} else {
								exit = Map[exit].Closest_Free_Spot(exit, false, false);
							}
							++ScenarioInit;
							passenger->IsOnBridge = IsOnBridge;
							Coord position = PositionCoord;
							position.Z = Get_Cell_Ptr()->Center_Coord().Z;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							if (Class->Tunnel.ID) {
								const auto spot = Map.Nearby_Location(exit_cell, passenger->Techno_Type_Class()->Speed);
								if (spot != CELL_NONE) {
									position = Map[spot].Center_Coord();
									if (passenger->RTTI == RTTI_INFANTRY) position = Map.Closest_Free_Spot(position);
								}
							}
#endif
							if (!IsSurvivorless && passenger->Unlimbo(position, PrimaryFacing.Current().As_Dir256())) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								if (Class->Tunnel.ID && Class->LeaveTransportSound >= 0)
									VocClass::PlayIndexAtPos(Class->LeaveTransportSound, PositionCoord, 0);
								if ((!Class->Tunnel.ID || passenger->RTTI == RTTI_INFANTRY) && !passenger->CountedAsOwnedSpecial) {
#else
								if (!passenger->CountedAsOwnedSpecial) {
#endif
									++passenger->House->CurInfantry;
									passenger->CountedAsOwnedSpecial = true;
								}
								passenger->Absorbed = false;
								passenger->Scatter(COORD_NONE, true, false);
								if (!House->Is_Human_Player()) passenger->QueueMission(MISSION_HUNT, false);
							} else {
								passenger->RegisterDestruction(NULL);
								delete passenger;
							}
							--ScenarioInit;
							passenger = Cargo.Detach_Object();
						}
					} while (passenger != NULL);
				}
				list = Occupy_List();
				if (GetOccupantCount() > 0) FUN_00457DE0(false, true);
				while (count) {
					InfantryTypeClass const * crew = Crew_Type();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (!crew || (engineer && crew->IsEngineer)) { --count; continue; }
#else
					while (crew->IsEngineer && engineer) crew = Crew_Type();
#endif
					if (crew->IsEngineer) engineer = true;
					InfantryClass * infantry = NULL;
					if (crew != NULL) infantry = new InfantryClass(crew, House);
					if (infantry != NULL) {
						++ScenarioInit;
						Cell cell = PositionCell + list[Scen->RandomNumber(0, num_cells - 1)];
						Coord position = Coord(cell) + Coord(0, 36, 0);
						position = Map[position].Closest_Free_Spot(position, false, false);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						// Classify before Tracking_Active_Add so removal uses the same rule.
						if (infantry->Class->IsNominal) infantry->IsTechnician = true;
#endif
						if (position == COORD_NONE || !infantry->Unlimbo(position, DIR_N)) {
							delete infantry;
						} else {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
							if (infantry->Class->IsNominal) infantry->IsTechnician = true;
#endif
							--ScenarioInit;
							infantry->Scatter(COORD_NONE, true, false);
							++ScenarioInit;
							infantry->QueueMission(MISSION_MOVE, false);
						}
						--ScenarioInit;
					}
					count--;
				}
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (releaseSurvivors) IsSurvivorless = true;
			if (House->Is_Player_Control() && (!IsStrange() || hasChoice)) {
				if (IsOwnedByPlayer && selling) {
					const int sound=GameExtensions::RuleViews::SiteSound(Class,Rule->SellSound,0);
					if (sound>=0) VocClass::PlayAt(sound,PositionCoord);
				}
				if ((!hasChoice || !selling) && Class->PackupSound != -1)
					VocClass::PlayAt(Class->PackupSound, PositionCoord, &Audio7);
#else
			if (House->Is_Player_Control() && !IsStrange()) {
				if (!Can_Be_Undeployed()) VocClass::PlayAt(Rule->SellSound, PositionCoord);
				if (Class->PackupSound != -1) VocClass::PlayAt(Class->PackupSound, PositionCoord, &Audio7);
#endif
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (Status == Script::SaleHolding) Status = Script::SaleDuring;
			else if (Status == Script::SaleHoldingPaid) Status = Script::SaleDuringPaid;
			else if (Status == Script::PackHolding) Status = Script::PackDuring;
			else Status = Status == HOLDING_PAID ? int(DURING_PAID) : int(DURING);
#else
			Status = DURING;
#endif
			Begin_Mode(BSTATE_CONSTRUCTION);
			IsReadyToCommence = false;
			if (selected) Select();
		}
		break;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	case Script::SaleDuring:
	case Script::SaleDuringPaid:
	case Script::PackDuring:
	case DURING_PAID:
#endif
	case DURING:
		FUN_00750D40(PositionCoord, &Audio7);
		if (IsReadyToCommence) {
			House->IsRecalcNeeded = true;
			Assign_Target(NULL);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const bool packing = Can_Be_Undeployed();
			if (IsOwnedByPlayer && !packing)
				VoxClass::Play(GameExtensions::RuleViews::SoldVoice(Class,"EVA_StructureSold"));
			if (packing) {
#else
			if (IsOwnedByPlayer && Class->UndeploysInto == NULL) VoxClass::Play("EVA_StructureSold");
			if (Can_Be_Undeployed()) {
#endif
				auto start=Class->StartFace;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (ConstructionFacing>=0) start=Dir256(ConstructionFacing);
#endif
				if (Class->IsArtillary && (BarrelPitch.Current() != Class->StartPitch || PrimaryFacing.Current() != start)) {
					BarrelPitch.Set_Desired(Class->StartPitch);
					PrimaryFacing.Set_Desired(start);
					return(1);
				}
				++ScenarioInit;
				UnitClass * unit = new UnitClass(Class->UndeploysInto, House);
				--ScenarioInit;
				if (unit != NULL) {
					double ratio = HealthRatio;
					int refund = Refund_Amount();
					AbstractClass * archive = ArchiveTarget;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					const bool redeploy = AutoPackOwner == House->Fetch_ID() && Status == Script::PackDuring &&
						GameExtensions::RulesActive() && Is_Target_Cell(archive);
#endif
					Coord place;
					if (Class->Width() <= 2 && Class->Height(false) <= 2) {
						place = PositionCoord;
					} else {
						Coord adjacent = Adjacent_Cell(PositionCoord, DIR_SE);
						place = Coord_Snap(adjacent);
					}
					if (LightSource != NULL) LightSource->Disable(false);
					DynamicVectorClass<TechnoClass *> targetters;
					for (i = 0; i < Technos.Count(); i++) {
						TechnoClass * techno = Technos[i];
						if (techno->TarCom != NULL && techno->TarCom->Fetch_RTTI() == RTTI_BUILDING
							&& techno->TarCom == this && techno->IsActive && techno != this && techno != unit) {
							targetters.Add(techno);
						}
					}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (MindControlledBy || MindControlledByHouse || MindControlledByAUnit)
						YR::Common::Conversion::Engine::LimboForPacking(*this);
					else
#endif
						Limbo();
					Dir256 facing = Class->Deploy_Facing();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					++ScenarioInit;
					const bool placed = unit->Unlimbo(place, facing);
					--ScenarioInit;
					if (placed) {
#else
					if (unit->Unlimbo(place, facing)) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						unit->Set_Health_Ratio(ratio);
#else
						unit->Strength = (int)(unit->Class_Of()->MaxStrength * ratio);
						unit->Strength = unit->Strength > 1 ? unit->Strength : 1;
#endif
						unit->EstimatedHealth = unit->Strength;
						if (SlaveManager != NULL) SlaveManager->SetOwner(unit);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						YR::Common::Conversion::Engine::CommitLinks({*this, *unit, *Class});
#else
						unit->Group = Group;
						unit->Veterancy = Veterancy;
#endif
						if (Class->IsArtillary) unit->BarrelPitch.Set(Class->StartPitch);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (EMPLockRemaining) AresEMP::Transfer(*this, *unit);
						else
#endif
						if (archive != NULL) {
							unit->Assign_Destination(archive, true);
							unit->QueueMission(MISSION_MOVE, false);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							if (redeploy) unit->Plan_Deploy(As_Cell(archive)->CellID, 45u*15u);
#endif
						}
						if (Tag != NULL) {
							unit->Attach_Tag(Tag);
							--Tag->AttachCount;
							Tag = NULL;
						}
						unit->QueuedVoiceSoundController = QueuedVoiceSoundController;
						unit->QueuedVoiceIndex = QueuedVoiceIndex;
						unit->PlayingVoiceIndex = PlayingVoiceIndex;
						QueuedVoiceSoundController.SetEvent(NULL, NULL);
						QueuedVoiceIndex = -1;
						PlayingVoiceIndex = -1;
						if (selected) {
							bool feedback = AllowVoice;
							AllowVoice = false;
							unit->Select();
							AllowVoice = feedback;
						}
						for (i = 0; i < targetters.Count(); i++) targetters[i]->Assign_Target(unit);
					} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						delete unit;
						settle(false, refund);
#else
						House->Refund_Money(refund);
#endif
					}
				} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					settle(false, Refund_Amount());
#else
					House->Refund_Money(Refund_Amount());
#endif
				}
				Detach_All(true);
				Audio7.EndLooping();
				Delete_Me();
			} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (AttachedBomb != NULL) {
					AttachedBomb->Sell();
					if (!IsActive || Strength <= 0) return 1;
				}
#endif
				WhoLastHurtMe = HOUSE_NONE;
				RegisterDestruction(NULL);
				if (LightSource != NULL) LightSource->Disable(false);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				settle(false, Refund_Amount());
#else
				House->Refund_Money(Refund_Amount());
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				AresIncome::Remove(*House, *this, true);
				YR::Common::Engine::Sold(*this);
				Limbo();
#else
				Limbo();
				StorageClass * storage = &Storage;
				int slot = storage->First_Used_Slot();
				while (slot != -1) {
					int amount = (int)storage->Decrease_Amount(storage->Get_Amount(slot), slot);
					House->Give_Tiberium(amount, slot);
					slot = storage->First_Used_Slot();
				}
#endif
				Delete_Me();
				if (Class->IsCloakGenerator) {
					Disable_Cloak_Generator();
					CurrentCloakRadius = 1;
					Cloaking_AI(true);
				}
			}
		}
		break;
	}
	return(1);
}



// FUNCTION: GAMEMD 0x0044ABD0
void BuildingClass::FireLaser(Coord coords)
{
	RGBClass black(0, 0, 0);
	LaserDrawClass * laser = new LaserDrawClass(Fire_Coord(0, Coord(0, 0, 0)), coords, 0, true, House->LaserColor, black, black, Rule->PrismSupportDuration, false, true, 1.0f, 0.0f);
	if (laser) {
		laser->IsHouseColor = true;
		laser->Thickness = 3;
	}
	Arm = Rule->PrismSupportDelay;
	SupportingPrisms = 0;
}

void __fastcall Remember_Radar_Event_Cell(Cell const & cell);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool FactoryDefense::Armed(const MissionClass& actor)
{
	if (actor.RTTI != RTTI_BUILDING) return false;
	const auto& site = static_cast<const BuildingClass&>(actor);
	return site.Class && site.Class->IsWeaponsFactory && site.Is_Weapon_Equipped();
}

void FactoryDefense::Tick(BuildingClass& site)
{
	// The door owns Status and Timer. The weapon still uses Can_Fire and its own rearm timer.
	if (site.CurrentMission != MISSION_UNLOAD || !site.TarCom || site.EMPLockRemaining ||
		site.IsInLimbo || site.Strength <= 0 || site.MissionQueue != MISSION_NONE || !Armed(site)) return;
	if (site.Class->IsEMPulseCannon || (site.Class->CanBeOccupied && !site.GetOccupantCount()) ||
		(site.Class->SuperWeapon != -1 && site.FirstActiveSWIdx() != SUPER_NONE)) return;
	site.Do_MISSION_ATTACK();
}
#endif

// FUNCTION: GAMEMD 0x0044ACF0
int BuildingClass::Do_MISSION_ATTACK(void)
{
	enum { SAM_READY, SAM_FIRING };
	AircraftClass * air;

	if (Class->IsSAM) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// During an exit, evaluate aim and fire in one step without storing SAM
		// phases in the door's state machine.
		int phase = SAM_READY;
		int& sam = CurrentMission == MISSION_UNLOAD ? phase : Status;
#else
		int& sam = Status;
#endif
		switch (sam) {


			case SAM_READY:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (!BatteryOnline && Class->IsPowered && Class->Drain > 0 && House->Power_Fraction() < 1) {
#else
				if ((Class->IsPowered && Class->Drain > 0 && House->Power_Fraction() < 1)) {
#endif
					return(1);
				}
				air = As_Aircraft(TarCom);
				if (TarCom == NULL || !air || air->Get_Height() == 0) {
					Assign_Target(NULL);
					sam = SAM_READY;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (CurrentMission == MISSION_UNLOAD) return 1;
#endif
					QueueMission(MISSION_GUARD, false);
					Commence();
					return(1);
				} else {
					if (!PrimaryFacing.Is_Rotating()) {
						if (DirType(DIR_STEP_8) >= (PrimaryFacing.Current() - Aim_Direction(TarCom))) {
							sam = SAM_FIRING;
						} else {
							PrimaryFacing.Set_Desired(Aim_Direction(TarCom));
						}
					}
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (CurrentMission != MISSION_UNLOAD || sam != SAM_FIRING) return 1;
				[[fallthrough]];
#else
				return(1);
#endif

			case SAM_FIRING:
				air = As_Aircraft(TarCom);
				if (TarCom == NULL || !air || air->Get_Height() == 0) {
					Assign_Target(NULL);
					sam = SAM_READY;
				} else {
					FireErrorType error = Can_Fire(TarCom, 0, true);
					if (error == FIRE_ILLEGAL || error == FIRE_CANT || error == FIRE_RANGE) {
						Assign_Target(NULL);
						sam = SAM_READY;
					} else {
						if (error == FIRE_FACING) {
							sam = SAM_READY;
						} else {
							if (error == FIRE_OK) {
								Fire_At(TarCom, 0);
								Fire_At(TarCom, 1);
								sam = SAM_READY;
							}
						}
					}
				}
				return(1);

			default:
				break;
		}

		return(Current_Mission_Control().AA_Delay() + Random_Pick(0, 2));

	}

	if (TarCom == NULL) {
		Assign_Target(NULL);
		SupportingPrisms = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (CurrentMission == MISSION_UNLOAD) return 1;
		if (GameExtensions::Battle::Rescan(*this,YR_B_SCAN_SITE_LOST)>0) return 1;
#endif
		if (IsNotWarpingIn()) FUN_00705D60();
		if (Get_Mission() != MISSION_WAIT) {
			QueueMission(MISSION_GUARD, false);
			Commence();
		}
		return(1);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool prismAttack = AresPrism::CanAttack(*Class);
	int primary = prismAttack ? (IsOverpowered && Get_Secondary_Weapon() ? 1 : 0) : What_Weapon_Should_I_Use(TarCom);
#else
	int primary = What_Weapon_Should_I_Use(TarCom);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (CurrentMission != MISSION_UNLOAD) IsReadyToCommence = true;
#else
	IsReadyToCommence = true;
#endif

	FireErrorType fire = Can_Fire(TarCom, primary, true);

	if (fire == FIRE_FACING && Is_Turret_Equipped() && Class->IsTurretAnimAVoxel) {
		DirType dir = Aim_Direction(TarCom);
		if (Class->ROT == 0 || PrimaryFacing.Current().Is_Complete_Turn(dir, DirType((Dir256)Class->ROT))) {
			PrimaryFacing.Set(dir);
			fire = Can_Fire(TarCom, primary, true);
		}
	}

	switch (fire) {
		case FIRE_ILLEGAL:
		case FIRE_CANT:
		case FIRE_RANGE:
		case FIRE_AMMO:
			Assign_Target(NULL);
			SupportingPrisms = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (CurrentMission == MISSION_UNLOAD) return 1;
			if (GameExtensions::Battle::Rescan(*this,YR_B_SCAN_SITE_LOST)>0) return 1;
#endif
			if (IsNotWarpingIn()) FUN_00705D60();
			if (Get_Mission() == MISSION_WAIT) return(1);
			if (Class->IsGattling) {
				GattlingRateDown(MissionAccumulateTime);
				MissionAccumulateTime = 0;
			}
			QueueMission(MISSION_GUARD, false);
			Commence();
			break;

		case FIRE_FACING:
			if (TarCom != NULL) {
				PrimaryFacing.Set_Desired(Aim_Direction(TarCom));
			}
			if (Class->IsGattling) {
				GattlingRateUp(MissionAccumulateTime);
				MissionAccumulateTime = 0;
			}
			return(2);

		case FIRE_REARM:
			if (TarCom != NULL) {
				PrimaryFacing.Set_Desired(Aim_Direction(TarCom));
			}
			if (Class->IsGattling) {
				GattlingRateUp(MissionAccumulateTime);
				MissionAccumulateTime = 0;
			} else {
				TurretAnimFrame++;
			}
			return(2);

		case FIRE_BUSY:
			if (Class->IsGattling) {
				GattlingRateDown(MissionAccumulateTime);
				MissionAccumulateTime = 0;
			}
			return(1);

		case FIRE_CLOAKED:
			Do_Uncloak(false);
			if (Class->IsGattling) {
				GattlingRateDown(MissionAccumulateTime);
				MissionAccumulateTime = 0;
			}
			break;

		case FIRE_OK:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (prismAttack) {
				AresPrism::Start(*this);
			} else
#endif
			if (UpgradeLevel != 0 && Upgrades[0] != NULL) {
				if (Upgrades[0]->Is_Two_Shooter()) {
					Fire_At(TarCom, 0);
					Fire_At(TarCom, 1);
				}
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
			} else if (Class == Rule->PrismType) {
				BuildingClass * best = NULL;
				int best_distance = INT_MAX;
				Coord center = Render_Coord();
				if (SupportingPrisms < Rule->PrismSupportMax) {
					int count = House->Buildings.Count();
					for (int i = 0; i < count; i++) {
						BuildingClass * building = House->Buildings[i];
						if (building == NULL) continue;
						if (!building->IsActive) continue;
						if (building->Class != Rule->PrismType) continue;
						if (building->Arm != 0) continue;
						if (building->DelayBeforeFiring != 0) continue;
						if (building->IsBeingDrained()) continue;
						if (building->Get_Mission() == MISSION_ATTACK) continue;
						if (building == this) continue;
						Coord coord = building->Render_Coord();
						TPoint3D<float> delta(center.X - coord.X, coord.Y - center.Y, center.Z - coord.Z);
						int distance = (int)delta.Length();
						if (distance <= Weapon_Range(1)) {
							if (best == NULL) {
								best = building;
								best_distance = distance;
							} else if (distance < best_distance) {
								best = building;
								best_distance = distance;
							}
						}

					}
				}
				if (best != NULL) {
					SupportingPrisms++;
					best->Start_Delayed_Fire(2, Fire_Coord(0, Coord(0, 0, 0)));
				} else {
					CoordStruct coord;
					coord.X = 0;
					Start_Delayed_Fire(1, coord);
				}
#endif
			} else if (Class->IsAnimDelayedFire
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				&& !GameExtensions::Battle::SkipBurstCharge(*this,primary)
#endif
			) {
				CoordStruct coord;
				coord.X = primary;
				Start_Delayed_Fire(1, coord);
			} else {
				Fire_At(TarCom, primary);
			}
			if (Class->IsGattling) {
				GattlingRateUp(MissionAccumulateTime);
				MissionAccumulateTime = 0;
			} else {
				TurretAnimFrame++;
			}
			return(1);

		default:
			break;
	}
	if (TarCom != NULL) {
		PrimaryFacing.Set_Desired(Aim_Direction(TarCom));
	}
	MissionAccumulateTime = 0;
	return(1);
}

// FUNCTION: GAMEMD 0x0044B760
int BuildingClass::Do_MISSION_CAPTURE(void)
{
	return(MissionClass::Do_MISSION_CAPTURE());
}

// FUNCTION: GAMEMD 0x0044B770
int BuildingClass::Do_MISSION_HARVEST(void)
{
	return(MissionClass::Do_MISSION_HARVEST());
}

// FUNCTION: GAMEMD 0x0044B780
int BuildingClass::Do_MISSION_REPAIR(void)
{
	if (Class->Bunker) {
		UpdateBunker();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (TankBunkerState>0 && TankBunkerState<6)
			return GameExtensions::RuleViews::BunkerDelay(Class,TICKS_PER_SECOND);
#endif
	}

	if (Class->IsConstructionYard) {
		switch (Status) {
			case 0:
				Begin_Mode(BSTATE_ACTIVE);
				PlayNthAnim(BANIM_PRE_PRODUCTION, HealthRatio <= Rule->ConditionYellow, false);
				Status = 2;
				break;

			case 2:
				if (!HasAnyLink()) {
					QueueMission(MISSION_GUARD, false);
					End_Anim(BANIM_PRE_PRODUCTION);
				}
				break;

			default:
				break;
		}
		return(1);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Status 3 means treatment completed. A blocked exit must not consume
	// another charge or promote the same patient a second time.
	const auto finishService = [this]() {
		auto *patient = Cargo.Detach_Object();
		if (!patient) return true;
		if (Exit_Object(patient, CELL_NONE) != 2) {
			Cargo.Attach(patient);
			Status = 3;
			return false;
		}
		patient->IsInTransport = false;
		patient->Transporter = nullptr;
		if (FUN_0065AD30(0) == patient) Transmit_Message(RADIO_OVER_OUT, patient);
		return true;
	};
	if ((Class->IsHospital || Class->IsArmory) && Status == 3) {
		if (!finishService()) return 5;
		QueueMission(MISSION_GUARD, false);
		return 1;
	}
#endif
	if (Class->IsHospital) {
		switch (Status) {
			case 0:
				Status = 2;
				IsReadyToCommence = false;
				BuildingStage.Set_Stage(0);
				BuildingStage.Set_Rate(1);
				if (Class->MaxAmmo != -1) {
					Ammo--;
					Ammo = MAX(Ammo, 0);
				}
				break;

			case 2:
				BuildingStage.Graphic_Logic();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (BuildingStage.Fetch_Stage() >= GameExtensions::RuleViews::ServiceDelay(Class,int(Rule->IRepairRate*TICKS_PER_MINUTE))) {
#else
				if (BuildingStage.Fetch_Stage() >= (Rule->IRepairRate * TICKS_PER_MINUTE)) {
#endif
					IsReadyToCommence = false;
					BuildingStage.Set_Stage(0);
					switch (Transmit_Message(RADIO_REPAIR)) {
						case RADIO_ALL_DONE:
							if (House->Is_Player_Control()) {
								if (RadarEventClass::Create(RADAREVENT_UNIT_REPAIRED, Get_Cell())) {
									VoxClass::Play("EVA_UnitRepaired");
								}
								VocClass::PlayAt(Rule->HealCrateSound, PositionCoord);
							}

						case RADIO_NEGATIVE:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							if (!finishService()) return 5;
#else
							Exit_Object(Cargo.Detach_Object(), CELL_NONE);
#endif
							QueueMission(MISSION_GUARD, false);
							break;

						case RADIO_CANT:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							if (!finishService()) return 5;
#else
							Exit_Object(Cargo.Detach_Object(), CELL_NONE);
#endif
							return(1);

						default:
							break;
					}
				}
				return(1);

			default:
				break;
		}
		return(Current_Mission_Control().Normal_Delay());
	}

	if (Class->IsArmory) {
		switch (Status) {
			case 0:
				Status = 2;
				IsReadyToCommence = false;
				BuildingStage.Set_Stage(0);
				BuildingStage.Set_Rate(1);
				Ammo--;
				Ammo = MAX(Ammo, 0);
				break;

			case 2:
				BuildingStage.Graphic_Logic();
				if (BuildingStage.Fetch_Stage() >= (Rule->IRepairRate * TICKS_PER_MINUTE)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					FootClass *contact = Cargo.Attached_Object();
					if (!contact) { QueueMission(MISSION_GUARD, false); return 1; }
#else
					FootClass * contact = (FootClass *)FUN_0065AD30(0);
#endif
					if (contact->Veterancy.Is_Dumbass()) {
						contact->Veterancy.Set_Veteran(true);
					} else {
						contact->Veterancy.Set_Elite(true);
					}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (!finishService()) return 5;
#else
					Exit_Object(Cargo.Detach_Object(), CELL_NONE);
#endif
					QueueMission(MISSION_GUARD, false);
				}
				break;

			default:
				break;
		}
		return(Current_Mission_Control().Normal_Delay());
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A dual-purpose airport still needs the per-aircraft service path.
	const auto *firstDock = Class->IsCanUnitRepair && Class->IsCanUnitReload && RadioLinkCount()
		? FUN_0065AD30(0) : nullptr;
	if (Class->IsCanUnitRepair && (!Class->IsCanUnitReload || (firstDock && firstDock->Fetch_RTTI() != RTTI_AIRCRAFT))) {
#else
	if (Class->IsCanUnitRepair) {
#endif
		switch (Status) {
			case 0:
				{
					if (!HasAnyLink()) {
						End_Anim(BANIM_PRODUCTION);
						End_Anim(BANIM_SPECIAL_TWO);
						PlayNthAnim(BANIM_SPECIAL_THREE, HealthRatio <= Rule->ConditionYellow, false);
						PlayNthAnim(BANIM_ACTIVE_ONE, HealthRatio <= Rule->ConditionYellow, false);
						QueueMission(MISSION_GUARD, true);
						return(1);
					}
					IsReadyToCommence = false;
					int distance = 100;
					FootClass * tech = (FootClass *)FUN_0065AD30(0);
					IPersistPtr persist(tech->Locomotion);
					CLSID clsid;
					persist->GetClassID(&clsid);
					if (clsid == CLSID_HoverLocomotion) {
						distance = 200;
					}
					if (clsid == CLSID_ShipLocomotion) {
						distance = 200;
					}
					if (Transmit_Message(RADIO_NEED_TO_MOVE) == RADIO_ROGER && DistanceToDockingCoord(FUN_0065AD30(0)) < distance) {
						Status = 1;
						return(TICKS_PER_SECOND/4);
					}
					if (!House->IonSensitivesShouldBeOffline()) {
						tech->Locomotion->Power_On();
					}
					break;
				}

			case 1:
				{
					if (!HasAnyLink()) {
						if (Anim_Active(BANIM_PRODUCTION) || Anim_Active(BANIM_SPECIAL_TWO)) {
							PlayNthAnim(BANIM_SPECIAL_THREE, HealthRatio <= Rule->ConditionYellow, false);
							PlayNthAnim(BANIM_ACTIVE_ONE, HealthRatio <= Rule->ConditionYellow, false);
							End_Anim(BANIM_PRODUCTION);
							End_Anim(BANIM_SPECIAL_TWO);
						}
						if (!Anim_Active(BANIM_SPECIAL_THREE)) {
							IsReadyToCommence = true;
							QueueMission(MISSION_GUARD, true);
						}
						return(1);
					}
					if (Anim_Active(BANIM_PRODUCTION)) {
						return(1);
					}

					FootClass * radio = (FootClass *)FUN_0065AD30(0);
					if (DistanceToDockingCoord(FUN_0065AD30(0)) < 200) {
						if (radio->Locomotion->Is_Powered()) {
							if (!radio->Locomotion->Is_Moving()) {
								radio->Locomotion->Power_Off();
							}
							return(1);
						}
						if (!radio->Locomotion->Is_Powered()) {
							if (((FootClass *)FUN_0065AD30(0))->NavCom != NULL) {
								((FootClass *)FUN_0065AD30(0))->AbortMotion();
							}
						}
					}

					if (Transmit_Message(RADIO_NEED_TO_MOVE) == RADIO_ROGER) {
						TechnoClass * client = FUN_0065AD30(0);
						bool damaged = client->HealthRatio < Rule->ConditionGreen;
						bool manual_reload = client->Techno_Type_Class()->IsManualReload;
						RadioMessageType msg = Transmit_Message(RADIO_REPAIR);
						bool roger = msg == RADIO_ROGER;
						bool all_done = msg == RADIO_ALL_DONE;
						if (!damaged && !manual_reload || !roger && !all_done) {
							if (client->HealthRatio == Rule->ConditionGreen) {
								if (!((FootClass *)client)->Locomotion->Is_Powered()) {
									FootClass * mover = As_Foot(FUN_0065AD30(0));
									mover->Locomotion->Power_On();
									if (mover->ArchiveTarget != NULL && !mover->House->Is_Human_Player()) {
										mover->QueueMission(MISSION_MOVE, false);
										mover->Assign_Destination(mover->ArchiveTarget, true);
										mover->ArchiveTarget = NULL;
										mover->QueueUpToEnter = NULL;
										Transmit_Message(RADIO_OVER_OUT);
									} else {
										Cell exit = Find_Exit_Cell(FUN_0065AD30(0), CELL_NONE);
										if (ArchiveTarget != NULL) {
											exit = Target_Cell(ArchiveTarget);
										}
										if (exit != CELL_NONE) {
											mover->QueueMission(MISSION_MOVE, false);
											mover->Assign_Destination(&Map[exit], true);
											mover->ArchiveTarget = NULL;
											Transmit_Message(RADIO_OVER_OUT);
											mover->QueueUpToEnter = NULL;
										}
									}
								}
							}
						} else {
							if (client->IsUseless && !client->House->Is_Human_Player()) {
								client->Sell_Back(1);
								Status = 0;
								IsReadyToCommence = true;
							} else {
								if (IsOwnedByPlayer) VoxClass::Play("EVA_Repairing");
								Status = 2;
								PlayNthAnim(BANIM_SPECIAL_ONE, HealthRatio <= Rule->ConditionYellow, false);
								End_Anim(BANIM_ACTIVE_ONE);
								End_Anim(BANIM_IDLE);
								IsReadyToCommence = false;
								BuildingStage.Set_Stage(0);
								BuildingStage.Set_Rate(1);
							}
						}
					} else if (!House->IonSensitivesShouldBeOffline() && !((FootClass *)FUN_0065AD30(0))->Locomotion->Is_Powered()) {
						((FootClass *)FUN_0065AD30(0))->Locomotion->Power_On();
					}
				}
				break;

			case 2:
				if (!HasAnyLink()) {
					End_Anim(BANIM_PRODUCTION);
					End_Anim(BANIM_SPECIAL_TWO);
					PlayNthAnim(BANIM_SPECIAL_THREE, HealthRatio <= Rule->ConditionYellow, false);
					PlayNthAnim(BANIM_ACTIVE_ONE, HealthRatio <= Rule->ConditionYellow, false);
					Status = 1;
					return(1);
				}

				if (BuildingStage.Fetch_Rate() == 0) {
					BuildingStage.Just_Set_Rate(1);
				}
				BuildingStage.Graphic_Logic();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (BuildingStage.Fetch_Stage() >= GameExtensions::RuleViews::ServiceDelay(Class,int(Rule->URepairRate*TICKS_PER_MINUTE)) && Transmit_Message(RADIO_NEED_TO_MOVE) == RADIO_ROGER) {
#else
				if (BuildingStage.Fetch_Stage() >= (Rule->URepairRate * TICKS_PER_MINUTE) && Transmit_Message(RADIO_NEED_TO_MOVE) == RADIO_ROGER) {
#endif
					IsReadyToCommence = false;
					BuildingStage.Set_Stage(0);

					switch (Transmit_Message(RADIO_REPAIR)) {
						case RADIO_ROGER:
							break;

						case RADIO_CANT:
							if (IsOwnedByPlayer && House->Available_Money() == 0) {
								VoxClass::Play("EVA_InsufficientFunds");
							}
							End_Anim(BANIM_PRODUCTION);
							End_Anim(BANIM_SPECIAL_TWO);
							PlayNthAnim(BANIM_SPECIAL_THREE, HealthRatio <= Rule->ConditionYellow, false);
							PlayNthAnim(BANIM_ACTIVE_ONE, HealthRatio <= Rule->ConditionYellow, false);
							Status = 1;
							break;

						case RADIO_ALL_DONE:
						default:
							{
								if (IsOwnedByPlayer) {
									if (RadarEventClass::Create(RADAREVENT_UNIT_REPAIRED, Get_Cell())) {
										VoxClass::Play("EVA_UnitRepaired");
									}
								}
								End_Anim(BANIM_PRODUCTION);
								End_Anim(BANIM_SPECIAL_TWO);
								PlayNthAnim(BANIM_SPECIAL_THREE, HealthRatio <= Rule->ConditionYellow, false);
								PlayNthAnim(BANIM_ACTIVE_ONE, HealthRatio <= Rule->ConditionYellow, false);
								Status = 1;

								FootClass * foot = As_Foot(Contact_With_Whom());
								if (foot->ArchiveTarget != NULL && !foot->House->Is_Human_Player()) {
									foot->QueueMission(MISSION_MOVE, false);
									foot->Assign_Destination(foot->ArchiveTarget, true);
									foot->ArchiveTarget = NULL;
									Transmit_Message(RADIO_OVER_OUT);
									foot->QueueUpToEnter = NULL;
								} else {
									Cell exit = Find_Exit_Cell(FUN_0065AD30(0), CELL_NONE);
									if (ArchiveTarget != NULL) {
										exit = Target_Cell(ArchiveTarget);
									}
									if (exit != CELL_NONE) {
										foot->QueueMission(MISSION_MOVE, false);
										foot->Assign_Destination(&Map[exit], true);
										Transmit_Message(RADIO_OVER_OUT);
										foot->QueueUpToEnter = NULL;
										return(1);
									}
								}
								return(1);
							}
					}
				}
				return(1);

			default:
				break;
		}
		return(Current_Mission_Control().Normal_Delay());
	}

	if (Class->IsCanUnitReload) {
		bool reloading = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		YR::ECS::DockService service;
#endif
		for (int index = 0; index < RadioLinkCount(); index++) {
			TechnoClass * techno = FUN_0065AD30(index);
			if (techno != NULL) {
				if (Transmit_Message(RADIO_PREPARED, techno) != RADIO_ROGER || techno->Strength != techno->Techno_Type_Class()->MaxStrength) {
					if (techno->Get_Mission() == MISSION_ENTER) continue;
					if (Transmit_Message(RADIO_NEED_TO_MOVE, techno) != RADIO_ROGER) continue;
					reloading = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					// Reuse the existing per-port visit and sleep until the earliest deadline.
					const bool aircraft = techno->Fetch_RTTI() == RTTI_AIRCRAFT;
					const YR::ECS::Magazine magazine(*techno);
					auto interval = [&]() {
						// The radio call can finish the last round. Read capacity
						// and select the repair interval only when scheduling.
						if (aircraft) {
							const auto* type = static_cast<AircraftTypeClass const *>(techno->Techno_Type_Class());
							if (magazine.rounds < type->MaxAmmo) return type->Dock_Reload_Delay();
						}
						return GameExtensions::RuleViews::ServiceDelay(Class,int(Rule->ReloadRate*TICKS_PER_MINUTE));
					};
					if (aircraft && !magazine.timer.Is_Active()) magazine.timer = interval();
					if (techno->Get_Mission() != MISSION_SLEEP) {
						techno->QueueMission(MISSION_SLEEP, false);
						service.WakeIn(aircraft ? 1 : interval());
						continue;
					}
					if (aircraft && service.Waiting(magazine)) continue;
					if (Transmit_Message(RADIO_RELOAD, techno) == RADIO_ROGER ||
						(GameExtensions::RuleViews::ServiceDelay(Class,0)>=0 && Transmit_Message(RADIO_REPAIR, techno)==RADIO_ROGER)) {
						const int delay = interval();
						if (aircraft) magazine.timer = delay;
						service.WakeIn(delay);
						continue;
					}
#else
					if (techno->Get_Mission() != MISSION_SLEEP) {
						techno->QueueMission(MISSION_SLEEP, false);
						continue;
					}
					if (Transmit_Message(RADIO_RELOAD, techno) == RADIO_ROGER) continue;
					if (Transmit_Message(RADIO_REPAIR, techno) == RADIO_ROGER) continue;
#endif
				}
				techno->Enter_Idle_Mode(false, true);
				techno->Set_Mission(MISSION_GUARD);
				techno->Advance_Waypoint_Path();
			}
		}
		if (reloading) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (service.next) return service.next;
#endif
			return(int(Rule->ReloadRate * TICKS_PER_MINUTE));
		}
		QueueMission(MISSION_GUARD, false);
		return(3);
	}

	return(TICKS_PER_SECOND);
}

// FUNCTION: GAMEMD 0x0044C980
int BuildingClass::Do_MISSION_MISSILE(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto* pulseType = PulseIndex>=0 && PulseIndex<SuperWeaponTypes.Count() ? SuperWeaponTypes[PulseIndex] : nullptr;
	if (!IsPowerOnline() || (PulseIndex>=0 && (!pulseType || pulseType->Type!=SUPER_EMPULSE ||
		!Class->IsEMPulseCannon || Class->IsNukeSilo || Deactivated || IsBeingWarpedOut() ||
		!IsActive || Strength<=0 || IsInLimbo || (MissionQueue!=MISSION_NONE && MissionQueue!=MISSION_MISSILE))) ||
		(Class->IsNukeSilo && (LastSuperWeaponIndex < 0 ||
		LastSuperWeaponIndex >= SuperWeaponTypes.Count() || !SuperWeaponTypes[LastSuperWeaponIndex]->Weapon))) {
		if (PulseIndex>=0) {
			Cancel_Pulse_Mission(*this);
			if (MissionQueue!=MISSION_NONE && MissionQueue!=MISSION_MISSILE) return 1;
		}
		QueueMission(MISSION_GUARD, false);
		return 1;
	}
	auto miss = LastSuperWeaponIndex >= 0 && LastSuperWeaponIndex < SuperWeaponTypes.Count() ?
		SuperWeaponTypes[LastSuperWeaponIndex] : nullptr;
	auto pulse = pulseType ? &pulseType->Powers : nullptr;
	Cell nukeTarget = MissileTarget == CELL_NONE ? House->NukeDest : MissileTarget;
	Cell pulseTarget = pulse ? PulseTarget : House->EMPDest;
#endif
	if (Class->IsNukeSilo) {
		enum { INITIAL, DOOR_OPENING, LAUNCH_UP, LAUNCH_DOWN, DONE_LAUNCH };
		switch (Status) {
		case INITIAL: {
			IsReadyToCommence = false;
			Begin_Mode(BSTATE_ACTIVE);
			Status = DOOR_OPENING;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			int warn = miss->Powers.Warning;
			if (warn == -2 || (warn >= 0 && warn < AnimTypes.Count()))
				PsiWarnAnim = HouseClass::PsiWarn(House, &Map[nukeTarget], NULL, warn == -2 ? "PSIWARN" : AnimTypes[warn]->Name());
			return 1;
#else
			PsiWarnAnim = HouseClass::PsiWarn(House, &Map[House->NukeDest], NULL, "PSIWARN");
#endif
		}
		case DOOR_OPENING:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!IsReadyToCommence && Fetch_Anim_Control()->Count > 1) return 1;
#endif
			if (IsReadyToCommence) {
				Begin_Mode(BSTATE_AUX1);
				Status = LAUNCH_UP;
			}
		case LAUNCH_UP: {
			Cell center = Center_Coord();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			AbstractClass * target = &Map[nukeTarget];
#else
			AbstractClass * target = &Map[House->NukeDest];
#endif
			WeaponTypeClass const * weapon = SuperWeaponTypes[LastSuperWeaponIndex]->Weapon;
			BulletTypeClass const * bullet_type = weapon->Bullet;
			WarheadTypeClass const * warhead = weapon->WarheadPtr;
			int strength = weapon->Attack;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			BulletClass * bullet = Create_Bullet(bullet_type, target, this, strength, warhead, 255, weapon->IsBright);
#else
			BulletClass * bullet = Create_Bullet(bullet_type, target, this, strength, warhead, 255, true);
#endif
			if (bullet != NULL) {
				bullet->Set_Weapon_Type((WeaponTypeClass *)weapon);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				bullet->MissileIndex = LastSuperWeaponIndex;
#endif
				if (PsiWarnAnim != NULL) {
					PsiWarnAnim->FUN_00424C90(bullet);
					PsiWarnAnim = NULL;
				}
				bullet->Limbo();
				Coord launch = Fire_Coord(0, Coord(0, 0, 0));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				TVelocity3D<double> velocity(0., 0., 10.);
				if (!bullet_type->Vertical) {
					auto delta = target->Center_Coord() - launch;
					int distance = Point2D(delta).Length();
					int speed = MAX(1, weapon->Get_Speed(distance));
					velocity.Set(delta.X, delta.Y, delta.Z);
					velocity.Set_Speed(speed);
					DirType pitch;
					if (bullet_type->IsArcing && Calculate_Projectile_Pitch(true, speed, distance, delta.Z, Rule->Gravity, pitch))
						velocity.Set_Pitch(pitch);
				}
				if (!bullet->Unlimbo(launch, velocity)) {
#else
				if (!bullet->Unlimbo(launch, TVelocity3D<double>(DirType(DIR_N), DirType(DIR_N), 10))) {
#endif
					delete bullet;
					bullet = NULL;
				} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (auto type = AresPowers::Animation(miss->Powers.TakeOff, Rule->NukeTakeOff))
						(new AnimClass(type, launch))->ZAdjust = -100;
#else
					AnimClass * anim = new AnimClass(Rule->NukeTakeOff, launch);
					anim->ZAdjust = -100;
#endif
				}
				Status = LAUNCH_DOWN;
			}
			return 1;
		}
		case LAUNCH_DOWN:
			Begin_Mode(BSTATE_AUX2);
			Status = DONE_LAUNCH;
			return 6;
		case DONE_LAUNCH:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			LastSuperWeaponIndex = -1;
			MissileTarget = CELL_NONE;
#endif
			Begin_Mode(BSTATE_IDLE);
			QueueMission(MISSION_GUARD, false);
			return 4 * TICKS_PER_SECOND;
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Class->IsEMPulseCannon && miss) {
		Fire_At(&Map[nukeTarget], 0);
#else
	if (LastSuperWeaponIndex != -1) {
		Fire_At(&Map[House->NukeDest], 0);
#endif
		QueueMission(MISSION_GUARD, false);
	}
	if (Class->IsEMPulseCannon) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		enum { INITIAL=PulseInitial, EM_PULSE=PulseBall, FIRE=PulseFire, DONE=PulseDone };
#else
		enum { INITIAL, EM_PULSE, FIRE, DONE };
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		int slot=0;
		WeaponTypeClass* weapon=nullptr;
		if (Status!=DONE) {
			if (pulseType)
				weapon=GameExtensions::Battle::PulseWeapon(*this,*pulseType,pulseTarget,
					Status==FIRE || (Status==EM_PULSE && pulse->Delay<=0) ? YR_B_PULSE_FIRE : YR_B_PULSE_AIM,slot);
			else if (pulseTarget!=CELL_NONE && Map.Is_Valid(pulseTarget) && Map.In_Radar(pulseTarget))
				weapon=PrimaryWeapon;
			if (!weapon || !weapon->Bullet || !weapon->WarheadPtr || unsigned(Status)>FIRE) {
				GameExtensions::Battle::EndPulse(*this);
				Status=DONE;
				return 1;
			}
		}
#endif
		switch (Status) {
		case INITIAL: {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			DirType aim_direction = Aim_Direction(&Map[pulseTarget]);
#else
			DirType aim_direction = Aim_Direction(&Map[House->EMPDest]);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			DirType barrel_pitch = Pulse_Flight(*this, &Map[pulseTarget], *weapon, slot).pitch;
#else
			DirType barrel_pitch = Barrel_Pitch(&Map[House->EMPDest]);
#endif
			if (DIR_MIN < (PrimaryFacing.Current() - aim_direction)) {
				PrimaryFacing.Set_Desired(aim_direction);
			} else {
				if (DIR_MIN < (BarrelPitch.Current() - barrel_pitch)) {
					BarrelPitch.Set_Desired(barrel_pitch);
				} else {
					Status = EM_PULSE;
				}
			}
			return 1;
		}
		case EM_PULSE:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (auto type = AresPowers::Animation(!pulse || pulse->PulseBall == -2 ?
				int(Anim_From_Name("PULSBALL")) : pulse->PulseBall, nullptr))
				new AnimClass(type, Fire_Coord(slot, Coord(0, 0, 0)));
			Status = FIRE;
			if (!pulse || pulse->Delay > 0) return pulse ? pulse->Delay : 32;
			goto fire_now;
#else
			new AnimClass(AnimTypes[Anim_From_Name("PULSBALL")], Fire_Coord(0, Coord(0, 0, 0)));
			Status = FIRE;
			return 32;
#endif
		case DONE:
			BarrelPitch.Set_Desired(DIR_E);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			GameExtensions::Battle::EndPulse(*this);
#endif
			Begin_Mode(BSTATE_IDLE);
			QueueMission(MISSION_GUARD, false);
			return 4 * TICKS_PER_SECOND;
		case FIRE: {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		fire_now:
			if (!Debug_Map) {
				auto *target = &Map[pulseTarget];
				auto flight = Pulse_Flight(*this, target, *weapon, slot);
				BarrelPitch.Set_Desired(flight.pitch);
				auto *bullet = Create_Bullet(weapon->Bullet, target, this, weapon->Attack, weapon->WarheadPtr,
					3 * flight.speed / 4, weapon->IsBright);
				if (!bullet) { GameExtensions::Battle::EndPulse(*this); Status = DONE; return 1; }
				bullet->Set_Weapon_Type(weapon);
				TVelocity3D<double> velocity(0.0, 0.0, 0.0);
				velocity.Set_Yaw(::Direction(flight.origin, flight.destination));
				velocity.Set_Speed(flight.speed);
				velocity.Set_Pitch(flight.pitch);
				if (bullet->Class->IsArcing && GameExtensions::Battle::Enabled(YR_B_PITCH)) {
					GameExtensions::Battle::Pitch(*bullet,{flight.origin.X,flight.origin.Y,flight.origin.Z},
						{flight.destination.X,flight.destination.Y,flight.destination.Z},velocity.X,velocity.Y,velocity.Z,true);
				}
				if (bullet->Unlimbo(flight.origin, velocity)) {
#else
			Coord ucoord;
			WeaponTypeClass const * weapon = PrimaryWeapon;
			CellClass * target = &Map[House->EMPDest];
			CellClass * target2 = &Map[House->EMPDest];
			if (!Debug_Map && House->EMPDest != CELL_NONE) {
				BarrelPitch.Set_Desired(Barrel_Pitch(target));
				Coord fire = Fire_Coord(0, Coord(0, 0, 0));
				Map.Get_Height_GL(House->EMPDest);
				DirType yaw = ::Direction(fire, House->EMPDest.As_Coord());
				MPHType speed = Calculate_Projectile_Speed(Distance(target), Rule->Gravity);
				BulletClass * bullet = Create_Bullet(weapon->Bullet, target, this, weapon->Attack, weapon->WarheadPtr, 3 * speed / 4, weapon->IsBright);
				TVelocity3D<double> velocity;
				velocity.Set(0, 0, 0);
				velocity.Set_Yaw(yaw);
				velocity.Set_Speed(speed);
				ucoord = Turret_Coord();
				Coord disp = target2->Center_Coord() - ucoord;
				int distance2 = disp.X * disp.X + disp.Y * disp.Y;
				DirType pitch;
				bool valid = Calculate_Projectile_Pitch(Should_Use_High_Arc(0), speed, fastmath::sqrt(distance2), disp.Z, Rule->Gravity, pitch);
				if (!valid) {
					valid = Calculate_Projectile_Pitch(Should_Use_High_Arc(0), speed * 10 / 8, fastmath::sqrt(distance2), disp.Z, Rule->Gravity, pitch);
					if (!valid) {
						pitch = DirType(Dir256(DIR_NW + 26));
						valid = true;
					}
				}
				velocity.Set_Pitch(pitch);
				if (valid && bullet->Unlimbo(ucoord, velocity)) {
#endif
					if (Is_Turret_Equipped() && Techno_Type_Class()->TurretRecoil) {
						TurretRecoil.Fire();
						BarrelRecoil.Fire();
					}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (weapon->Sound.Count() && !Techno_Type_Class()->IsGattling) {
						VocClass::PlayAt(weapon->Sound.Pick(NonCriticalRandomNumber), flight.origin);
#else
					if (!Techno_Type_Class()->IsGattling) {
						VocClass::PlayAt(weapon->Sound.Pick(NonCriticalRandomNumber), Fire_Coord(0, Coord(0, 0, 0)));
#endif
					}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					GameExtensions::Battle::EndPulse(*this,YR_B_PULSE_FIRED,slot,weapon);
#endif
					Status = DONE;
					return 1;
				} else {
					bullet->Release();
				}
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			GameExtensions::Battle::EndPulse(*this);
#endif
			Begin_Mode(BSTATE_IDLE);
			QueueMission(MISSION_GUARD, false);
			return 4 * TICKS_PER_SECOND;
		}
		}
	}
	return Current_Mission_Control().Normal_Delay();
}

// FUNCTION: GAMEMD 0x0044D5D0
bool BuildingClass::Revealed(HouseClass * house)
{
	if (BASECLASS::Revealed(house)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExtensions::Site::Order(*this)) return true;
#endif
		if (!ScenarioInit) {
			House->JustBuiltStructure = Class->HeapID;
			House->IsBuiltSomething = true;
		}
		House->IsRecalcNeeded = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Reveal during insertion precedes the first mission. A full radio
		// rack must not trigger Grand_Opening before the first buildup frame.
		if (GameExtensions::Site::ReadyPlacement::product==this) return true;
#endif
		if (!HasAnyLink() && House->Is_Human_Player() && Get_Mission() != MISSION_CONSTRUCTION && MissionQueue != MISSION_CONSTRUCTION) {
			Grand_Opening();
		} else {
			if (!HasAnyLink() && !House->Is_Human_Player() && house == House && Get_Mission() != MISSION_CONSTRUCTION) {
				Grand_Opening();
			}
		}
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0044D6A0
bool BuildingClass::Enter_Idle_Mode(bool initial, bool)
{
	MissionType mission = MISSION_GUARD;
	if (!initial || ScenarioInit || Debug_Map) {
		Begin_Mode(BSTATE_IDLE);
		mission = MISSION_GUARD;
	} else {
		Begin_Mode(BSTATE_CONSTRUCTION);
		mission = MISSION_CONSTRUCTION;
	}
	QueueMission(mission, false);
	return(false);
}

// FUNCTION: GAMEMD 0x0044D700
int BuildingClass::Pip_Count(void) const
{
	switch (Class->PipScale) {
		case PIPSCALE_TIBERIUM:
			if (Class->IsWeeder) {
				return(int(Class->Max_Pips() * House->Weed_Fraction()));
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (AresIncome::CanStore(*Class)) return BASECLASS::Pip_Count();
#endif
			return(0);
	}
	return(BASECLASS::Pip_Count());
}

// FUNCTION: GAMEMD 0x0044D760
void BuildingClass::Death_Announcement(TechnoClass const * source) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int voice = Class->Loss_Voice();
	if (voice >= 0 && House->Is_Player_Control()) VoxClass::PlayIndex(voice);
#endif
	if (source != NULL && House->Is_Player_Control()) {
		Cell cell = Destination_Coord().As_Cell();
		Remember_Radar_Event_Cell(cell);
	}
}

// FUNCTION: GAMEMD 0x0044D7D0
DirType BuildingClass::Fire_Direction(void) const
{
	if (TarCom == NULL) {
		return((Dir256)DirType(PrimaryFacing.Current()).Round_To_256());
	}
	if (Is_Turret_Equipped() && !Class->IsTurretAnimAVoxel) {
		return(PrimaryFacing.Current().As_Dir32() * (0x10000 / 32));
	}
	return(Aim_Direction(TarCom));
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool Factory_Exit_Stopped(UnitClass &unit)
{
	if (!unit.IsActive || unit.IsInLimbo || unit.Strength <= 0 || unit.IsSinking || unit.IsCrashing ||
		unit.IsInTransport || unit.IsFalling || unit.IsAttackedByLocomotor || unit.Deactivated ||
		!unit.Locomotion || unit.Is_Immobilized() || unit.Movement_Blocked(true)) return false;
	const Coord destination = unit.Locomotion->Destination();
	return destination == COORD_NONE || destination == unit.PositionCoord;
}

static void Retry_Factory_Exit(BuildingClass &factory, Cell const &door)
{
	auto *contact = factory.Contact_With_Whom();
	if (!contact || contact->RTTI != RTTI_UNIT || contact->House != factory.House || !Map.Is_Valid(door)) return;
	auto &unit = *static_cast<UnitClass *>(contact);
	if (!Factory_Exit_Stopped(unit)) return;
	factory.Clear_Weapons_Factory_Bib();
	if (factory.Contact_With_Whom() != contact || !Factory_Exit_Stopped(unit)) return;
	auto &exit = Map[door];
	if (unit.NavCom != &exit) unit.Assign_Destination(&exit, true);
	else unit.Locomotion->Move_To(exit.Center_Coord());
}

static void Recover_Factory_Exit(BuildingClass &factory)
{
	if (factory.IsTethered || factory.MissionQueue != MISSION_GUARD) return;
	if (auto *contact = factory.Contact_With_Whom()) {
		if (contact->RTTI != RTTI_UNIT || contact->IsTethered || contact->House != factory.House) return;
		factory.Transmit_Message(RADIO_OVER_OUT, contact);
		contact->Scatter(factory.PositionCoord, true, true);
	}
	if (factory.HasAnyLink()) return;
	// A lost radio link leaves no reverse reference. Only when this door
	// finishes closing, inspect its interior lane from the door to the spawn
	// cell, bounded by the foundation. Recover at most one vehicle per cycle.
	const Cell spawn = factory.Exit_Coord(0).As_Cell();
	Cell pos = spawn;
	const auto origin = factory.Get_Cell();
	const int custom = GameExtensions::RuleViews::FactoryDirection(factory.Class);
	const int direction = custom < 0 ? FACING_E : custom;
	const int width = factory.Class->Width(), height = factory.Class->Height();
	if (unsigned(spawn.X - origin.X) >= unsigned(width) || unsigned(spawn.Y - origin.Y) >= unsigned(height)) return;
	switch (direction) {
	case FACING_N: pos.Y = origin.Y + 1; break;
	case FACING_E: pos.X = origin.X + width - 2; break;
	case FACING_S: pos.Y = origin.Y + height - 2; break;
	case FACING_W: pos.X = origin.X + 1; break;
	default: return;
	}
	const Cell step = AdjacentCell[(direction + 4) & 7];
	int remaining = (spawn.X - pos.X) * step.X + (spawn.Y - pos.Y) * step.Y;
	for (; remaining >= 0; --remaining, pos = pos + step) {
		if (!Map.Is_Valid(pos)) continue;
		auto *unit = Map[pos].Cell_Unit();
		if (!unit || unit->House != factory.House || unit->Get_Cell() != pos || unit->IsTethered ||
			unit->HasAnyLink() || Map[pos].Cell_Building() != &factory || !Factory_Exit_Stopped(*unit)) continue;
		const auto heightAGL = unit->Get_Height_AGL();
		bool occupies = false;
		if (heightAGL < 0 || heightAGL > LEVEL_LEPTON_H || GameExtensions::Modules::ScatterParent(*unit, occupies)) continue;
		if (factory.Transmit_Message(RADIO_HELLO, unit) == RADIO_ROGER) {
			factory.Transmit_Message(RADIO_TETHER, unit);
			factory.QueueMission(MISSION_UNLOAD, false);
		}
		return;
	}
}
#endif

// FUNCTION: GAMEMD 0x0044D880
int BuildingClass::Do_MISSION_UNLOAD(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Counters::Slots::ReleaseOne(*this)) return 15;
	if (GetOccupantCount() > 0) Evacuate_Garrison();
#else
	if (GetOccupantCount() > 0) {
		FUN_00457DE0(false, false);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// An unload command must not become a fire command when the last
		// passenger leaves in this same tick.
		if (GameExtensions::RuleViews::CanDeployFire(Class)) {
			QueueMission(MISSION_GUARD,false);
			return 1;
		}
#endif
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (IsAbsorbAllowed() && Passenger_Cargo().How_Many() > 0) {
		const bool fastExit=GameExtensions::Modules::Movement(*Class,YR_MOVE_BUILDING_EXIT,0)!=0;
		int remaining=Passenger_Cargo().How_Many();
		do {
		FootClass * passenger = Passenger_Cargo().Detach_Object();
		const YR::Common::Engine::UnloadScope unloading(passenger);
#else
	if (IsAbsorbAllowed() && Cargo.How_Many() > 0) {
		FootClass * passenger = Cargo.Detach_Object();
#endif
		if (passenger != NULL) {
			DirType opposite = PrimaryFacing.Current().Right_180();
			bool prefer_far = true;
			int attempt = 0;
			int toface = opposite.Round_To_8();

			bool placed = false;
			for (; attempt < FACING_COUNT; ++attempt) {
				FacingType facing = Facing_Add(toface, attempt);
				Cell near_cell = Adjacent_Cell(Get_Cell(), facing);
				Cell far_cell = Adjacent_Cell(near_cell, facing);
				bool far_allowed = passenger->Can_Enter_Cell(&Map[far_cell], facing, Get_Cell_Height(), NULL, true) == MOVE_OK;
				bool near_allowed = passenger->Can_Enter_Cell(&Map[near_cell], facing, Get_Cell_Height(), NULL, true) == MOVE_OK;
				if (!near_allowed || (!far_allowed && prefer_far)) {
					if (prefer_far && attempt + 1 == FACING_COUNT) {
						attempt = 0;
						prefer_far = false;
					}
					continue;
				}
				if (Map[near_cell].IsUnderBridge) continue;
				++ScenarioInit;
				Coord position = Coord(near_cell);
				if (passenger->Fetch_RTTI() == RTTI_INFANTRY) {
					position = Map.Closest_Free_Spot(position);
				} else {
					near_cell = Map.Nearby_Location(near_cell, passenger->Techno_Type_Class()->Speed);
					position = Coord(Cell(Map[near_cell].Center_Coord()));
				}
				placed = passenger->Unlimbo(position, DirType(facing).As_Dir256());
				--ScenarioInit;
				if (placed) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (Class->Tunnel.ID && Class->LeaveTransportSound >= 0)
						VocClass::PlayIndexAtPos(Class->LeaveTransportSound, PositionCoord, 0);
					const bool infantryAbsorbed = Class->InfantryAbsorb && passenger->RTTI == RTTI_INFANTRY;
					if (!Class->Tunnel.ID && (infantryAbsorbed || (Class->UnitAbsorb && passenger->RTTI == RTTI_UNIT))) {
						const int sound = Class->LeaveBioReactorSound;
						VocClass::PlayAt(sound >= 0 ? sound : Rule->LeaveBioReactorSound, Center_Coord(), 0);
					}
					if (infantryAbsorbed) {
#else
					if (Class->InfantryAbsorb) {
						VocClass::PlayAt(Rule->LeaveBioReactorSound, Center_Coord(), NULL);
#endif
						if (passenger->House->IsHuman) {
							passenger->ShouldEnterAbsorber = false;
						}
						if (!passenger->CountedAsOwnedSpecial) {
							passenger->House->CurInfantry++;
							passenger->CountedAsOwnedSpecial = true;
						}
						passenger->Absorbed = false;
					}
					passenger->QueueMission(MISSION_MOVE, false);
					if (prefer_far) {
						passenger->Assign_Destination(&Map[far_cell], true);
					} else {
						passenger->Assign_Destination(&Map[near_cell], true);
					}
					if (Class->ExtraPower > 0) {
						House->RecalcPower = true;
					}
				}
				break;
			}
			if (!placed) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				Passenger_Cargo().Attach(passenger);
#else
				Cargo.Attach(passenger);
#endif
				passenger->Hidden();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				break;
#endif
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		} while (fastExit && --remaining>0 && Passenger_Cargo().How_Many()==remaining);
#endif
		return(Current_Mission_Control().Normal_Delay() + Random_Pick(0, 2));
	}

	if (Class->IsWeaponsFactory) {
		Coord coord(0, 0, 0);
		if (!Class->Naval) {
			Cell exit = Class->ExitList[10];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (Class->CustomFoundation && exit == REFRESH_EOL) exit = Cell(Class->Width(), Class->Height() / 2);
#endif
			Cell cell = exit + PositionCell;
			Cell cell2 = Cell(cell.X - 1, cell.Y);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			cell2=GameExtensions::RuleViews::FactoryDoor(*this,cell2);
#endif
			coord = Coord(cell2);
		}
		enum {
			INITIAL,
			CLEAR_BIB,
			OPEN,
			LEAVE,
			CLOSE
		};
		switch (Status) {
			case INITIAL: {
				FootClass * unit = (FootClass *)Contact_With_Whom();
				if (unit) {
					unit->QueueMission(MISSION_GUARD, false);
					unit->Commence();
				}
				Door.Open_Door(Class->DeployTime);
				Status = Class->Naval ? CLOSE : CLEAR_BIB;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (unit && GameExtensions::AirportExit::DirectExit(*this,*unit)) Status = OPEN;
#endif
				IsToDisplay = true;
				End_Anim(BANIM_IDLE);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				PlayFactoryExit(*this,unit);
#else
				PlayNthAnim(BANIM_PRODUCTION, HealthRatio <= Rule->ConditionYellow, false);
#endif
				break;
			}

			case CLEAR_BIB:
				if (!Clear_Weapons_Factory_Bib()) {
					DebugString("Weapons factory bib clear - kicking out unit\n");
					Status = OPEN;
				}
				break;

			case OPEN:
				if (Door.Is_Door_Open()) {
					FootClass * unit = (FootClass *)Contact_With_Whom();
					if (unit) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (GameExtensions::AirportExit::DirectExit(*this,*unit)) {
							GameExtensions::AirportExit::Dispatch(*this,*static_cast<UnitClass*>(unit));
							Status = LEAVE;
							break;
						}
#endif
						unit->QueueMission(MISSION_MOVE, false);

						IPersistPtr persist(unit->Locomotion);
						CLSID clsid;
						persist->GetClassID(&clsid);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						// Track 66 always drives east. A custom factory uses its
						// actual door for both pathfinding and the radio tether.
						if (GameExtensions::RuleViews::FactoryDirection(Class)>=0 && Map.Is_Valid(coord.As_Cell())) {
							unit->Assign_Destination(&Map[coord.As_Cell()]);
						} else
#endif
						if (clsid == CLSID_TunnelLocomotion || clsid == CLSID_TeleportLocomotion) {
							IPiggybackPtr piggy(unit->Locomotion);
							if (piggy != NULL && piggy->Is_Piggybacking()) {
								piggy->End_Piggyback(&unit->Locomotion);
							}
							ILocomotionPtr walk(CLSID_DriveLocomotion);
							walk->Link_To_Object(unit);
							piggy = IPiggybackPtr(walk);
							if (piggy != NULL) {
								piggy->Begin_Piggyback(unit->Locomotion);
								unit->Locomotion = walk;
								CoordStruct cs = coord;

								unit->Locomotion->Force_Track(DriveLocomotionClass::OUT_OF_WEAPON_FACTORY, cs);
							} else {
								int damage = unit->Strength;
								unit->Take_Damage(damage, 0, Rule->C4Warhead, NULL, true);
							}
						} else if (clsid != CLSID_DriveLocomotion) {
							unit->Assign_Destination(&Map[Get_Cell() + Cell(4, 1)]);
						} else {
							CoordStruct cs;
							cs.X = coord.X;
							cs.Y = coord.Y;
							cs.Z = coord.Z;
							unit->Locomotion->Force_Track(DriveLocomotionClass::OUT_OF_WEAPON_FACTORY, cs);
						}
						unit->Set_Speed(0.5);
						Status = LEAVE;
					} else {
						Door.Close_Door(Class->DeployTime);
						Status = CLOSE;
					}
				}
				break;

			case LEAVE:
				if (!IsTethered) {
					Door.Close_Door(Class->DeployTime);
					Status = CLOSE;
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				else if (!Class->Naval) Retry_Factory_Exit(*this, coord.As_Cell());
#endif
				break;

			case CLOSE:
				if (Door.Is_Door_Closed() || Class->Naval) {
					Enter_Idle_Mode(false, true);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (!Class->Naval) Recover_Factory_Exit(*this);
					// Turret animation does not raise the normal idle completion signal.
					if (FactoryDefense::Armed(*this)) IsReadyToCommence = true;
#endif
					IsToDisplay = true;
				}
				break;

			default:
				break;
		}
		return(Current_Mission_Control().Normal_Delay() + Random_Pick(0, 2));
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!IsAbsorbAllowed() && GameExtensions::RuleViews::CanDeployFire(Class)) {
		auto* cell=Get_Cell_Ptr();
		if (!cell) { QueueMission(MISSION_GUARD,false); return 1; }
		if (TarCom!=cell) Assign_Target(cell);
		const int slot=Class->DeployFireWeapon>=0 ? Class->DeployFireWeapon : What_Weapon_Should_I_Use(cell);
		const auto* data=slot>=0 && slot<(std::max)(2,Class->WeaponCount) ? Get_Class_Weapon_Data(slot) : nullptr;
		const auto error=data && data->Weapon ? Can_Fire(cell,slot,true) : FIRE_ILLEGAL;
		if (error==FIRE_ILLEGAL) { Assign_Target(nullptr); QueueMission(MISSION_GUARD,false); return 1; }
		const int delay=GameExtensions::RuleViews::BuildingPolicy(Class)->delay;
		if (error==FIRE_OK) {
			const bool once=data->Weapon->FireOnce;
			const YR::Common::Combat::Engine::Identity identity(this);
			Fire_At(cell,slot);
			if (!identity.Matches(this)) return 1;
			if (once) { QueueMission(MISSION_GUARD,false); return 1; }
		}
		return delay>=0 ? delay : 14+Random_Pick(0,2);
	}
#endif
	if (Class->GapGenerator && Class->SuperGapRadiusInCells) {
		if (!GapSuperCharged) {
			DestroyGap();
			GapRadius = Class->SuperGapRadiusInCells;
			if (IsPowerOnline()) {
				CreateGap();
				GapSuperCharged = true;
				HasExtraPowerDrain = true;
				House->RecalcPower = true;
			} else {
				GapRadius = Class->GapRadiusInCells;
				CreateGap();
			}
		} else {
			DestroyGap();
			GapSuperCharged = false;
			HasExtraPowerDrain = false;
			GapRadius = Class->GapRadiusInCells;
			CreateGap();
			House->RecalcPower = true;
		}
	}

	QueueMission(MISSION_GUARD, false);
	return(1);
}

// FUNCTION: GAMEMD 0x0044E3A0
bool BuildingClass::Is_Blocked_By_Occupier(void)
{
	Cell cell = Get_Cell();
	Cell const * list = Occupy_List();
	bool blocked = false;
	while (*list != REFRESH_EOL) {
		Cell newcell = cell + *list;
		list++;
		ObjectClass * optr = Map[newcell].Cell_Occupier();
		while (optr != NULL) {
			if (this != optr) {
				blocked = true;
				break;
			}
			optr = optr->Next;
		}
	}
	return(blocked);
}

// FUNCTION: GAMEMD 0x0044E440
int BuildingClass::Do_MISSION_OPEN(void)
{
	if (Class->IsGate) {
		enum {
			START_OPENING,
			OPENING,
			OPEN,
			START_CLOSING,
			CLOSING,
			CLOSED
		};
		switch (Status) {
			case START_OPENING:
				if (Door.Is_Door_Open()) {
					GateTimer = int(Class->GateCloseDelay * TICKS_PER_MINUTE);
					Status = OPEN;
					break;
				}
				if (!Door.Is_Door_Opening()) {
					if (Door.Is_Door_Closing()) {
						Door.Reverse();
					} else {
						Door.Open_Door(Class->DeployTime);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						VocClass::PlayAt(Class->Fort.GateDown == -2 ? Rule->GateDownSound : static_cast<VocType>(Class->Fort.GateDown), PositionCoord, NULL);
#else
						VocClass::PlayAt(Rule->GateDownSound, PositionCoord, NULL);
#endif
						Rect redrawrect = Get_Render_Rect();
						TacticalMap->Register_Dirty_Area(redrawrect, false);
					}
				}
				Status = OPENING;
				GateTimer = int(Class->GateCloseDelay * TICKS_PER_MINUTE);
				return(0);

			case START_CLOSING:
				Door.Close_Door(Class->DeployTime);
				Status = CLOSING;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				VocClass::PlayAt(Class->Fort.GateUp == -2 ? Rule->GateUpSound : static_cast<VocType>(Class->Fort.GateUp), PositionCoord, NULL);
#else
				VocClass::PlayAt(Rule->GateUpSound, PositionCoord, NULL);
#endif
				return(0);

			case OPEN:
				if (!Is_Blocked_By_Occupier()) {
					if (GateTimer.Progress() == 1.0) {
						Status = START_CLOSING;
					}
				} else {
					GateTimer = int(Class->GateCloseDelay * TICKS_PER_MINUTE);
				}
				break;

			case OPENING:
				if (Door.Is_Door_Open()) {
					Status = OPEN;
				}

			case CLOSING:
				if (Door.Is_Door_Closed()) {
					Enter_Idle_Mode();
					Status = CLOSED;
					IsToDisplay = true;
				}
				if (!Door.Is_Ready_To_Open()) {
					int stage = int(Door.Percent_Complete() * Class->GateStages);
					if (stage != GateFrame) {
						GateFrame = stage;
						IsToDisplay = true;
					}
				}
				return(0);
		}

		return(Current_Mission_Control().Normal_Delay() + Random_Pick(0, 2));
	}

	QueueMission(MISSION_GUARD, false);
	return(1);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static long long ReactorOutput(const CargoClass& cargo, int fallback, long long output)
{
	const auto* api = GameExtensions::Lookup<YR_ReactorPowerV1>(YR_REACTOR_POWER_SERVICE, 1);
	if (!api || !api->power || !api->active || !api->active(api->state)) return output;

	// The native count cannot distinguish mixed infantry. Inspect only this
	// plant's occupants during power calculation, never the global foot list.
	long long total = output;
	auto* rider = cargo.Attached_Object();
	for (int left = cargo.How_Many(); left > 0 && rider; --left) {
		if (rider->RTTI == RTTI_INFANTRY) {
			const auto* type = rider->Techno_Type_Class();
			const int replacement = type ? api->power(api->state, type->Name()) : -1;
			if (replacement >= 0) total += static_cast<long long>(replacement) - fallback;
		}
		rider = static_cast<FootClass*>(rider->Next);
	}
	return total;
}
#endif

// FUNCTION: GAMEMD 0x0044E7B0
int BuildingClass::Power_Output(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Grid_Output(nullptr,nullptr);
}

int BuildingClass::Grid_Output(long long* aiSupply,long long* aiDrain,int* currentDrain) const
{
	// The paired grid query resolves the foundation once. An EMP blocks
	// generation, but does not switch off an existing consumer.
	if (!currentDrain && EMPLockRemaining) return 0;
	const bool foundation = GameExtensions::Site::Order(*this) != nullptr;
	if (currentDrain) *currentDrain = IsOn && !IsBeingWarpedOut() && !foundation ? Online_Drain() : 0;
	if (foundation || EMPLockRemaining) return 0;
	// The count term can exceed INT_MAX even if individual replacements
	// reduce it to a small final value. Keep the native and custom parts wide.
	long long power = Class->Power;
#else
	int power = Class->Power;
#endif
	if (!IsBeingWarpedOut()) {
		if (HasExtraPowerBonus) {
			power += Class->ExtraPower;
		}
		if (IsAbsorbAllowed() && Class->ExtraPower > 0) {
			int n = Cargo.How_Many();
			if (n > 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				power += static_cast<long long>(Class->ExtraPower) * n;
#else
				power += Class->ExtraPower * n;
#endif
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (IsOn && Class->InfantryAbsorb && Cargo.Is_Something_Attached() &&
			IsAbsorbAllowed() && GameExtensions::RulesActive())
			power = ReactorOutput(Cargo, (std::max)(0, Class->ExtraPower), power);
		const auto* enh=GameExtensions::RulesActive() && IsOn && House ?
			GameExtensions::Lookup<YR_PowerEnhancerV1>(YR_POWER_ENHANCER_SERVICE,1) : nullptr;
		double additions=0.,aiAdditions=0.;
		long long budget=0;
		const auto* policy=GameExtensions::RuleViews::BuildingService();
		const bool estimate=IsOn && aiSupply && aiDrain && policy;
		// One source query per installed component. The AI view reuses
		// the same occupants, health and enhancements without changing supply.
		const auto apply=[&](const BuildingTypeClass* type,long long value) -> long long {
			double scale=1.;
			int64_t extra=0;
			if (!enh || !enh->adjust || !enh->source || !enh->configure || !enh->reset ||
				!enh->adjust(type->HeapID,const_cast<BuildingClass*>(this),BuildingIndex::CountEnhancers,&scale,&extra) ||
				!std::isfinite(scale)) {scale=1.;extra=0;}
			if (!policy) {
				additions+=double(extra);
				return static_cast<long long>((std::clamp)(std::round(double(value)*scale),-1.e18,1.e18));
			}
			YR_PowerPartV1 result{};
			policy->component(GameExtensions::RuleViews::SiteFor(type),value,type->Power,type->Drain,scale,extra,&result);
			additions+=double(result.extra);
			if (estimate) {
				budget+=result.budget;
				*aiDrain+=result.loadDelta;
				aiAdditions+=double(result.budgetExtra);
			}
			return result.supply;
		};
		power=apply(Class,power);
#endif
		if (UpgradeLevel != 0) {
			for (int i = 0; i < BUILDING_UPGRADE_MAX; i++) {
				if (Upgrades[i] != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					power += apply(Upgrades[i],Upgrades[i]->Power);
#else
					power += Upgrades[i]->Power;
#endif
				}
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!IsOn) return 0;
		double loss=1.;
		if (GameExtensions::RulesActive()) {
			const auto* view=GameExtensions::RuleViews::Type(Class);
			if (view && (view->facility_rules.present&1u)) loss=view->facility_rules.power_plant_damage_factor;
			else {
				uint32_t bits{};
				if (GameExtensions::TechnoPolicy::PowerPlantDamageFactor(Class,bits)) {
					float factor{};
					memcpy(&factor,&bits,sizeof(factor));
					loss=factor;
				}
			}
		}
		const auto supply=[&](long long watts,double extra) {
			if (policy) return policy->output(watts,HealthRatio,loss,extra);
			if (extra==0.) watts=(std::clamp)(watts,0LL,2147483647LL);
			return GameExtensions::SiteValues::ScaledPower(watts,HealthRatio,loss,extra);
		};
		const int real=supply(power,additions);
		if (estimate && (budget!=power || aiAdditions!=additions)) *aiSupply+=supply(budget,aiAdditions)-real;
		return real;
#else
		if (power > 0 && IsOn) return(int(power * HealthRatio));
#endif
	}
	return(0);
}

// FUNCTION: GAMEMD 0x0044E880
int BuildingClass::Power_Drain(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return IsOn && !IsBeingWarpedOut() && !GameExtensions::Site::Order(*this) ? Online_Drain() : 0;
}

int BuildingClass::Online_Drain() const
{
		long long drain = Class->Drain;
#else
	if (!IsBeingWarpedOut() && IsOn) {
		int drain = Class->Drain;
#endif
		if (HasExtraPowerDrain) {
			drain += Class->ExtraDrain;
		}
		if (UpgradeLevel != 0) {
			for (int i = 0; i < BUILDING_UPGRADE_MAX; i++) {
				if (Upgrades[i] != NULL) {
					drain += Upgrades[i]->Drain;
				}
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		return YR::ECS::HouseGrid::Signed(drain);
#else
		return(drain);
	}
	return(0);
#endif
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool Can_Restore_Active_Anim(BuildingClass const &building)
{
	return building.IsActive && building.Strength > 0 && !building.IsInLimbo &&
		!building.IsBeingWarpedOut() && building.Get_Mission() != MISSION_DECONSTRUCTION &&
		building.MissionQueue != MISSION_DECONSTRUCTION;
}
#endif

// FUNCTION: GAMEMD 0x0044E8F0
void BuildingClass::Detach(AbstractClass const * target, bool all)
{
	BASECLASS::Detach(target, all);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (SecondaryRally==target) SecondaryRally=nullptr;
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (all && (PrismSupportTarget == target || Prism.Root == target)) AresPrism::Cancel(*this);
	if (all && SecretProduction && SecretProduction == target) {
		SecretProduction = nullptr;
		BuildingIndex::Synchronize(this);
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (all && WhomToRepay == target && !YR::Game::PassengerLimbo::Boarding(target)) {
#else
	if (WhomToRepay == target) {
#endif
		WhomToRepay = NULL;
	}
	if (AnimToTrack == target) {
		AnimToTrack = NULL;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A live Techno cannot be a factory controller, light, animation or type.
	// Keep the common object links above and the Techno lists below.
	if (!target || !target->Is_Techno())
#endif
	{
		if (Factory == target) {
			Factory = NULL;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (IndependentFactory == target) IndependentFactory = nullptr;
		if (IndependentInfantry == target) IndependentInfantry = nullptr;
		if (IndependentAircraft == target) IndependentAircraft = nullptr;
#endif
		if (BuildingLight == target) {
			BuildingLight = NULL;
		}
		if (LightSource == target) {
			LightSource = NULL;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (target && target == PsiWarnAnim) PsiWarnAnim = nullptr;
		if (Class && Anims[BANIM_PRODUCTION] == target) {
#else
		if (Anims[BANIM_PRODUCTION] == target) {
#endif
			Replay_Anim(this, BANIM_IDLE, HealthRatio <= Rule->ConditionYellow);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class && Class->Grinding && Anims[BANIM_SPECIAL_ONE] == target && Can_Restore_Active_Anim(*this)) {
#else
		if (Class->Grinding && Anims[BANIM_SPECIAL_ONE] == target) {
#endif
			Replay_Anim(this, BANIM_ACTIVE_ONE, HealthRatio <= Rule->ConditionYellow);
		}
		if (target != NULL && ((AbstractClass *)target)->What_Am_I() == RTTI_ANIM) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// One subscription covers every alias in the fixed slots.
			for (int i = 0; i < 8; ++i)
				if (DamageFireAnims[i] == target) DamageFireAnims[i] = nullptr;
			auto* expired = static_cast<AnimClass*>(const_cast<AbstractClass*>(target));
			if (Class && expired->IsBuildingAnim) Detach_Anim(expired);
			for (int i = 0; i < BANIM_COUNT; ++i)
				if (Anims[i] == expired) Anims[i] = nullptr;
			return;
#else
			for (int i = 0; i < 8; i++) {
				if (DamageFireAnims[i] == target) {
					DamageFireAnims[i] = NULL;
					return;
				}
			}
			if (((AnimClass *)target)->IsBuildingAnim) {
				Detach_Anim((AnimClass *)target);
				return;
			}
#endif
		}
		if (Class == target) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Retire_Building_Links(*this);
			Retire_Building_Placement(*this);
#endif
			Class = NULL;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool changed_upgrades = Class == NULL;
#endif
		for (int j = 0; j < BUILDING_UPGRADE_MAX; j++) {
			if (Upgrades[j] == target) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				AresIncome::Uninstall(*this, j);
#endif
				Upgrades[j] = NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				changed_upgrades = true;
#endif
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (changed_upgrades) {
			if (House) BuildingIndex::SuperMembership(*House,*this,!IsInLimbo);
			GameExtensions::Units::UpgradeHub(*this);
			BuildingIndex::Synchronize(this);
		}
#endif
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (all) {
		// One reverse link represents every occurrence of this provider.
		if (target && target->Is_Techno()) Overpowerers.RemoveAll(static_cast<const TechnoClass *>(target));
	} else {
		Overpowerers.Delete((TechnoClass *)target);
	}
#else
	Overpowerers.Delete((InfantryClass *)target);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if ((all || ScenarioInit) && Occupants.Count() && target && target->Fetch_RTTI()==RTTI_INFANTRY) {
        // Detach is delivered by reverse links. Only this small ordered
        // roster knows which index must shift when a seat disappears.
        const int seat=Occupants.data.ID(static_cast<InfantryClass*>(const_cast<AbstractClass*>(target)));
        if (seat>=0 && Occupants.Delete_Index(seat)) {
            if (FiringOccupantIndex>seat) --FiringOccupantIndex;
            if (unsigned(FiringOccupantIndex)>=unsigned(Occupants.Count())) FiringOccupantIndex=0;
            if (Occupants.Count()<2) { Contested=false; ContestDelay=0; }
        }
    }
#else
	if (ScenarioInit) {
		Occupants.Delete((InfantryClass *)target);
	}
#endif
}

// FUNCTION: GAMEMD 0x0044EB10
InfantryTypeClass const * BuildingClass::Crew_Type(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int chance = Class->EngineerChance >= 0 ? Class->EngineerChance :
		(Class->ToBuild == RTTI_BUILDINGTYPE ? 25 : 0);
	if (Class->IsCrew && !IsCaptured && chance > 0 && Scen->RandomNumber(1, 100) <= chance)
		return House->Default_Engineer();
#else
	if (!IsCaptured && Percent_Chance(25) && Class->ToBuild == RTTI_BUILDINGTYPE) {
		return(Rule->Engineer);
	}
#endif
	return(BASECLASS::Crew_Type());
}

// FUNCTION: GAMEMD 0x0044EB60
void BuildingClass::Abandon_Orphaned_Production(FactoryClass * factory)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (factory != NULL && !IsInLimbo && factory->Get_Object() != this) {
		TechnoClass * object = factory->Get_Object();
		bool limbo = IsInLimbo;
#else
	if (factory != NULL) {
		TechnoClass * object = factory->Get_Object();
		bool limbo = IsInLimbo;
#endif
		IsInLimbo = true;
		if (object != NULL && !object->Techno_Type_Class()->Who_Can_Build_Me(true, false, false, House)) {
			House->Abandon_Production(Class->ToBuild, object->Techno_Type_Class()->Fetch_Heap_ID(), false, false);
		}
		IsInLimbo = limbo;
	}
}

// FUNCTION: GAMEMD 0x0044EBF0
void BuildingClass::Detach_All(bool all)
{
	if (all) {
		if (Factory) {
			Factory->Abandon();
			delete (FactoryClass *)Factory;
			Factory = 0;
		}

		if (House) {
			if (Class->ToBuild == RTTI_BUILDINGTYPE) {
				Abandon_Orphaned_Production(House->BuildingFactory);
				Abandon_Orphaned_Production(House->Primary_Unused1);
				Abandon_Orphaned_Production(House->Primary_Unused2);
				Abandon_Orphaned_Production(House->Primary_Unused3);
				Abandon_Orphaned_Production(House->Primary_ForDefenses);
			} else {
				FactoryClass * factory = House->Fetch_Factory(Class->ToBuild, Class->Naval, 0);
				if (factory) {
					Abandon_Orphaned_Production(factory);
				}
			}
		}
	}

	if (!all) {
		for (int index = 0; index < RadioLinkCount(); index++) {
			TechnoClass * link = FUN_0065AD30(index);
			if (link && !House->Is_Ally(link)) {
				Transmit_Message(RADIO_OVER_OUT, link);
			}
		}
	} else {
		SendToEachLink(RADIO_OVER_OUT);
	}

	BASECLASS::Detach_All(all);
}

// FUNCTION: GAMEMD 0x0044EF80
int BuildingClass::Flush_For_Placement(TechnoClass * techno, Cell const & cell)
{
	if (techno) {
		return(((BuildingTypeClass const *)techno->Class_Of())->Flush_For_Placement(cell, House));
	}
	return(-1);
}

// FUNCTION: GAMEMD 0x0044EFB0
Cell BuildingClass::Find_Exit_Cell(TechnoClass * techno, Cell preferred) const
{
	Cell const * ptr;
	Cell cell;
	Cell origin = PositionCell;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (const auto* view=GameExtensions::RuleViews::Type(Class); view && view->has_exit) {
		cell=origin+Cell(view->exit_x,view->exit_y);
		if (Map.In_Radar(cell) && techno->Can_Enter_Cell(&Map[cell])==MOVE_OK) return cell;
	} else
#endif
	{
		if (Class->IsGDIBarracks) {
			cell = origin + Cell(1, 2);
			if (Map.In_Radar(cell) && techno->Can_Enter_Cell(&Map[cell]) == MOVE_OK) {
				return(cell);
			}
		}

		if (Class->IsNODBarracks) {
			cell = origin + Cell(2, 2);
			if (Map.In_Radar(cell) && techno->Can_Enter_Cell(&Map[cell]) == MOVE_OK) {
				return(cell);
			}
		}

		if (Class->IsYuriBarracks) {
			cell = origin + Cell(2, 1);
			if (Map.In_Radar(cell) && techno->Can_Enter_Cell(&Map[cell]) == MOVE_OK) {
				return(cell);
			}
		}
	}

	if (Class->Naval && Class->IsWeaponsFactory) {
		cell = Docking_Coord(techno).As_Cell();
		cell.X++;
		cell.Y++;
		if (Map.In_Radar(cell) && techno->Can_Enter_Cell(&Map[cell], FACING_NONE, -1, NULL, false) == MOVE_OK) {
			return(cell);
		}
		cell.Y--;
		if (Map.In_Radar(cell) && techno->Can_Enter_Cell(&Map[cell], FACING_NONE, -1, NULL, false) == MOVE_OK) {
			return(cell);
		}
		cell.Y++;
		cell.X--;
		if (Map.In_Radar(cell) && techno->Can_Enter_Cell(&Map[cell], FACING_NONE, -1, NULL, false) == MOVE_OK) {
			return(cell);
		}
	}

	if (preferred != CELL_NONE && Map.In_Radar(preferred) && techno->Can_Enter_Cell(&Map[preferred], FACING_NONE, -1, NULL, false) == MOVE_OK) {
		return(preferred);
	}

	ptr = Class->ExitList;
	if (ptr != NULL && !Class->IsHospital) {
		while (*ptr != REFRESH_EOL) {
			cell = *ptr++ + origin;
			if (Map.In_Radar(cell) && techno->Can_Enter_Cell(&Map[cell], FACING_NONE, -1, NULL, false) == MOVE_OK) {
				return(cell);
			}
		}
	} else {
		int x1, x2;
		int y1, y2;

		y2 = Class->Height();
		for (x1 = -1; x1 <= Class->Width(); x1++) {
			cell = origin + Cell(x1, y2);
			if (Map.In_Radar(cell) && techno->Can_Enter_Cell(&Map[cell]) == MOVE_OK) {
				return(cell);
			}
			cell = origin + Cell(x1, -1);
			if (Map.In_Radar(cell) && techno->Can_Enter_Cell(&Map[cell]) == MOVE_OK) {
				return(cell);
			}
		}

		x2 = Class->Width();
		for (y1 = -1; y1 <= Class->Height(); y1++) {
			cell = origin + Cell(x2, y1);
			if (Map.In_Radar(cell) && techno->Can_Enter_Cell(&Map[cell]) == MOVE_OK) {
				return(cell);
			}
			cell = origin + Cell(-1, y1);
			if (Map.In_Radar(cell) && techno->Can_Enter_Cell(&Map[cell]) == MOVE_OK) {
				return(cell);
			}
		}
	}
	return(CELL_NONE);
}

// FUNCTION: GAMEMD 0x0044F5C0
bool BuildingClass::Can_Player_Move(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (EMPLockRemaining && !Class->UndeploysInto) return false;
#else
	if ((int)EMPLockRemaining > 0) {
		return(false);
	}
#endif
	if (Is_Move_Override()) {
		return(true);
	}
	if (Class->IsConstructionYard) {
		if (!House->Is_Human_Player() || !Yard_Repack_Enabled() ||
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			(MindControlledBy != NULL && !GameExtensions::TechnoFeatures(PH_ALLOW_DEPLOY_CONTROLLED_MCV))
#else
			MindControlledBy != NULL
#endif
		) {
			return(false);
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Class->UndeploysInto && !GameExtensions::TechnoFlag(Class, PH_NO_MANUAL_MOVE);
#else
	return(Class->UndeploysInto != NULL);
#endif
}

// FUNCTION: GAMEMD 0x0044F640
Coord BuildingClass::Exit_Coord(int index) const
{
	if (Class->ExitCoordinate != COORD_NONE) {
		return(Class->ExitCoordinate + PositionCoord);
	}
	return(Center_Coord());
}

// FUNCTION: GAMEMD 0x0044F6E0
Cell BuildingClass::Check_Point(CheckPointType cp) const
{
	int xoffset = 6;
	int yoffset = 5;
	Cell cell = Center_Coord().As_Cell();

	switch (cp) {
		case CHECK_STACK:
			xoffset = 0;
			break;

		case CHECK_CROSSWIND:
			yoffset = 0;
			break;

		case CHECK_DOWNWIND:
		default:
			break;
	}

	if ((cell.X - Map.MapRect.X) > Map.MapRect.Width/2)  {
		xoffset = -xoffset;
	}

	if ((cell.Y - Map.MapRect.Y) > Map.MapRect.Height/2)  {
		yoffset = -yoffset;
	}

	return(cell + Cell(xoffset, yoffset));
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void BuildingClass::Clear_Radar_Viewers()
{
	if (!House || !RadarViewers) return;
	// A viewer can have several independent sources. Only visit bits set on this site.
	while (RadarViewers) {
		const unsigned index = std::countr_zero(RadarViewers);
		const unsigned bit = 1u << index;
		RadarViewers &= ~bit;
		auto &count = House->RadarSources[index];
		if (count && !--count && !(House->PermanentRadar & bit)) House->RadarSpied &= ~bit;
	}
	Map.Flag_To_Redraw(GS_REDRAW_ALL);
}
#endif

// FUNCTION: GAMEMD 0x0044F7A0
void BuildingClass::Update_Radar_Spied(void)
{
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	House->RadarSpied = 0;
	int count = House->Buildings.Count();
	for (int index = 0; index < count; index++) {
		BuildingClass * obj = House->Buildings[index];
		if (obj && !obj->IsInLimbo && obj->Class->IsRadar) {
			House->RadarSpied |= obj->SpiedBy;
		}
	}
#endif
	Map.Flag_To_Redraw(GS_REDRAW_ALL);
}

// FUNCTION: GAMEMD 0x0044F820
void BuildingClass::Read_INI(CCINIClass & ini)
{
	BuildingClass * b;
	HouseClass * bhptr;
	StructType classid;
	Cell cell;
	char buf[128];
	char * trigname;

	int i;
	StructType upgrades[BUILDING_UPGRADE_MAX];

	ini.Reset();

	for (i = 0; i < BUILDING_UPGRADE_MAX; i++) {
		upgrades[i] = STRUCT_NONE;
	}

	int len = ini.Entry_Count(INI_NAME);
	for (int index = 0; index < len; index++) {
		char const * entry = ini.Get_Entry(INI_NAME, index);

		ini.Get_String(INI_NAME, entry, NULL, buf, sizeof(buf));

		int bhouse = HouseClass::FindIndexByName(strtok(buf, ","));
		if (bhouse == -1) {
			continue;
		}
		bhptr = Houses[bhouse];
		if (bhptr == NULL) {
			continue;
		}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		// The x64 map roster already resolves player seats on every peer.
		// Filtering by the local viewer would produce different buildings.
		if (Session.Type != GAME_NORMAL && bhptr == PlayerPtr) {
			continue;
		}
#endif

		classid = BuildingTypeClass::From_Name(strtok(NULL, ","));

		if (classid != STRUCT_NONE) {
			int strength;
			Dir256 facing;

			strength = atoi(strtok(NULL, ","));

			if (NewINIFormat >= 4) {
				int x = atoi(strtok(NULL, ","));
				int y = atoi(strtok(NULL, ","));
				cell = Cell(x, y);
			} else {
				cell = Cell(atoi(strtok(NULL, ",")));
			}

			facing = (Dir256)atoi(strtok(NULL, ","));

			trigname = strtok(NULL, ",");

			bool sellable = false;
			char * token_pointer = strtok(NULL, ",");
			if (token_pointer) {
				sellable = atoi(token_pointer) != 0;
			}

			bool rebuild = false;
			token_pointer = strtok(NULL, ",");
			if (token_pointer) {
				rebuild = atoi(token_pointer) != 0;
			}

			bool online = true;
			token_pointer = strtok(NULL, ",");
			if (token_pointer) {
				online = atoi(token_pointer) != 0;
			}

			int upgradecount = 0;
			token_pointer = strtok(NULL, ",");
			if (token_pointer) {
				upgradecount = atoi(token_pointer);
			}

			int spotlight = LIGHT_BEHAVIOR_SWEEP;
			token_pointer = strtok(NULL, ",");
			if (token_pointer) {
				spotlight = atoi(token_pointer);
			}

			for (i = 0; i < BUILDING_UPGRADE_MAX; i++) {
				token_pointer = strtok(NULL, ",");
				if (token_pointer) {
					upgrades[i] = BuildingTypeClass::From_Name(token_pointer);
				}
			}

			bool repair = false;
			token_pointer = strtok(NULL, ",");
			if (token_pointer) {
				repair = atoi(token_pointer) != 0;
			}

			bool nominal = false;
			token_pointer = strtok(NULL, ",");
			if (token_pointer) {
				nominal = atoi(token_pointer) != 0;
			}

			b = new BuildingClass(BuildingTypes[classid], bhptr);
			if (b) {

				TagTypeClass * tp = TagTypeClass::From_Name(trigname);
				if (tp) {
					TagClass * tt = Find_Or_Make(tp);
					if (tt) {
						b->Attach_Tag(tt);
					}
				}
				b->IsAllowedToSell = sellable;
				b->IsToRebuild = rebuild;
				b->IsToRepair = repair;
				b->IsNominal = nominal;

				strength = MIN(strength, 256);
				b->Strength = b->Class->MaxStrength * (strength / 256.0);
				if (b->Strength > b->Class->MaxStrength-3) b->Strength = b->Class->MaxStrength;
				b->EstimatedHealth = b->Strength;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const bool entered = [&] {
					GameExtensions::Battle::ImportScope importing(b);
					return b->Unlimbo(Coord(cell), facing);
				}();
				if (entered) {
#else
				if (b->Unlimbo(Coord(cell), facing)) {
#endif

					if (b->BuildingLight) {
						b->BuildingLight->Set_Behavior_Type((LightBehaviorType)spotlight);
					}

					if (online) {
						b->Turn_On();
					} else {
						b->Turn_Off();
					}

					b->IsALemon = false;

					if (b->Class->NeedsEngineer && !b->HasEngineer) {
						b->Power_Off();
					}

					if (upgradecount) {
						for (i = 0; i < upgradecount; i++) {
							if (upgrades[i] != STRUCT_NONE) {
								BuildingTypeClass * utype = BuildingTypes[upgrades[i]];
								BuildingClass * u = new BuildingClass(utype, bhptr);
								u->Unlimbo(Coord(cell), facing);
							}
						}
					}
					if (b->Is_Turret_Equipped()) {
						b->Set_Turret_Frame();
					}
				} else {
					delete b;
				}
			}
		}
	}
}

char const * const BuildingClass::INI_NAME = "Structures";

// FUNCTION: GAMEMD 0x0044FE60
void BuildingClass::Write_All(CCINIClass & ini)
{
	ini.Clear(INI_NAME);

	for (int index = 0; index < Buildings.Count(); index++) {
		BuildingClass * building = Buildings[index];
		if (!building->IsInLimbo && !building->Class->IsLaserFence) {
			building->Write_INI(ini);
		}
	}
}

// FUNCTION: GAMEMD 0x0044FEC0
void BuildingClass::Write_INI(CCINIClass & ini)
{
	char	uname[10];
	char	buf[127];

	sprintf(uname, "%d", Fetch_ID());
	int behavior;
	if (BuildingLight != NULL) {
		behavior = BuildingLight->Behavior;
	} else {
		behavior = 0;
	}

	char const * tag_name;
	if (Tag != NULL && Tag->Class != NULL) {
		tag_name = (char const *)Tag->Class->IniName;
	} else {
		tag_name = "None";
	}
	sprintf(buf, "%s,%s,%d,%d,%d,%d,%s,%d,%d,%d,%d,%d",
		(char const *)House->IniName,
		(char const *)Class->IniName,
		(int)(HealthRatio*256 + .5),
		Get_Cell().X,
		Get_Cell().Y,
		PrimaryFacing.Current().As_Dir256(),
		tag_name,
		IsAllowedToSell,
		IsToRebuild,
		IsOn,
		UpgradeLevel,
		behavior
	);

	for (int i = 0; i < BUILDING_UPGRADE_MAX; i++) {
		sprintf(&buf[strlen(buf)], ",%s", Upgrades[i] != NULL ? (char const *)Upgrades[i]->IniName : "None");
	}

	sprintf(&buf[strlen(buf)], ",%d", IsToRepair != 0);
	sprintf(&buf[strlen(buf)], ",%d", IsNominal != 0);
	ini.Put_String(INI_NAME, uname, buf);
}

// FUNCTION: GAMEMD 0x004500A0
Coord BuildingClass::Target_Coord(void) const
{
	Coord center = Center_Coord();
	return(Class->TargetCoordOffset + center);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool Can_Dock_Order(const BuildingClass& pad, const AircraftTypeClass& plane, const TechnoClass* product)
{
	return (!plane.Dock.Count() || plane.Dock.Is_In_List(pad.Class)) && (GameExtensions::AirportExit::Proxy(&plane) || pad.HasFreeLink(product));
}
#endif

// FUNCTION: GAMEMD 0x004500F0
void BuildingClass::Factory_AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (EMPLockRemaining || !IsPoweredOn) return;
	if (Factory && GameExtensions::Core::Yard(*Factory)) {
		auto* order=Factory;
		if (order->Get_Object()) {
			if ((!order->Has_Completed() && !GameExtensions::Core::NeedsPlacement(*order)) || PlacementDelay!=0) return;
			const int retry=GameExtensions::Core::LaunchAI(*order,*this);
			if (Factory!=order) return;
			if (retry>0) {
				PlacementDelay=retry;
				return;
			}
		}
		delete order;
		Factory=nullptr;
		return;
	}
	// A yard owns this order even after its product leaves limbo. The
	// yard registers delivery once, then lets the construction mission open it.
	if (Factory && Factory->Is_AI_Site()) {
		auto* order=Factory;
		auto* product=order->Get_Object();
		if (!product) {
			delete order;
			Factory=nullptr;
			return;
		}
		if (!product->IsInLimbo) {
			if (!order->Has_Completed()) return;
			auto& site=*static_cast<BuildingClass*>(product);
			if (!GameExtensions::Site::Finish(site,*order)) return;
			site.IsReadyToCommence=true;
			VocClass::PlayIndexAtPos(Class->CreateUnitSound,PositionCoord,0);
			if (Factory==order) {
				delete order;
				Factory=nullptr;
			}
			return;
		}
		if (order->Is_Suspended() || PlacementDelay!=0) return;
		const auto target=House->BuildStructure;
		auto* owner=House;
		const auto id=static_cast<BuildingClass*>(product)->Class->HeapID;
		const int result=Exit_Object(product,CELL_NONE);
		// Placement can detach the order or transfer the yard.
		if (Factory!=order || House!=owner || order->Get_Object()!=product) return;
		if (House->BuildStructure==STRUCT_NONE)
			House->BuildStructure=target!=STRUCT_NONE ? target : StructType(id);
		if (result==1 && product->IsInLimbo) {
			PlacementDelay=MAX(1,int(Rule->PlacementDelay*TICKS_PER_MINUTE));
			return;
		}
		if (result==2 && !product->IsInLimbo) return;
		if (static_cast<BuildingClass*>(product)->Class->Naval) House->NodeLogic_1F0=false;
		order->Abandon();
		delete order;
		Factory=nullptr;
		return;
	}
	// Suspended orders own their product until resumed or explicitly cancelled.
	if (Factory && Factory->Is_Suspended() && !Factory->Has_Completed()) return;
#endif
	if (Factory != NULL && Factory->Has_Completed() && PlacementDelay == 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Factory->Redeem_Production(this)) return;
#endif
		TechnoClass * product = Factory->Get_Object();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        auto** aircraftLine=product && product->Fetch_RTTI()==RTTI_AIRCRAFT && !House->Is_Human_Player() ?
            House->AI_Production_Slot(RTTI_AIRCRAFTTYPE,false) : nullptr;
        if (aircraftLine && *aircraftLine==Factory) {
			auto& plane = *static_cast<const AircraftTypeClass*>(product->Techno_Type_Class());
			if (plane.IsAirportBound && !Can_Dock_Order(*this, plane, product)) {
				// Another aircraft may have landed since the order began. Transfer the
				// completed order intact, preserving the house's single queue pointer.
				std::uint64_t cursor = 0;
				while (auto next = BuildingIndex::NextFactory(House, RTTI_AIRCRAFTTYPE, Class->Naval, cursor)) {
					cursor = next.Token;
					auto* pad = next.Building;
					if (pad == this || pad->Factory || pad->House != House || !pad->IsActive || pad->IsInLimbo ||
						pad->IsBeingWarpedOut() || pad->Deactivated || !pad->IsPoweredOn || !pad->IsPowerOnline() ||
						pad->MissionQueue == MISSION_DECONSTRUCTION || pad->MissionQueue == MISSION_CONSTRUCTION ||
						!GameExtensions::Airport::Allows(*pad->Class, plane) ||
						!Can_Dock_Order(*pad, plane, product)) continue;
					pad->Factory = Factory;
					Factory = nullptr;
					return;
				}
				PlacementDelay = MAX(1, int(Rule->PlacementDelay * TICKS_PER_MINUTE));
				return;
			}
		}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		switch (YR::Common::Production::Engine::Orders::Exit(*Factory,*this,product)) {
#else
		switch (Exit_Object(product, CELL_NONE)) {
#endif
			case 0:
				if (product->Fetch_RTTI() == RTTI_BUILDING && ((BuildingClass *)product)->Class->Naval) {
					product->Owner_HouseClass()->NodeLogic_1F0 = false;
				}
				Factory->Abandon();
				delete (FactoryClass *)Factory;
				Factory = 0;
				break;

			case 1:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                if (product && product->Fetch_RTTI()==RTTI_BUILDING) {
                    if (const int retry=GameExtensions::Placing::AIDelay(*product)) {
                        PlacementDelay=retry;
                        break;
                    }
                }
#endif
				PlacementDelay = int(Rule->PlacementDelay * TICKS_PER_MINUTE);
				break;

			case 2:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// Human placement sends RADIO_COMPLETE via HouseClass::Place_Object.
				// The AI's successful direct placement bypasses that callback.
				if (Class->ToBuild == RTTI_BUILDINGTYPE && product && product->Fetch_RTTI() == RTTI_BUILDING &&
					!House->Is_Human_Player()) Transmit_Message(RADIO_COMPLETE, this);
#endif
				VocClass::PlayIndexAtPos(Class->CreateUnitSound, PositionCoord, 0);
				House->Just_Built(product);
				Factory->Completed();
				delete (FactoryClass *)Factory;
				Factory = 0;
				break;

			default:
				break;
		}
	}

	if (House->IsStarted && Get_Mission() != MISSION_CONSTRUCTION && Get_Mission() != MISSION_DECONSTRUCTION && Class->ToBuild != RTTI_NONE) {
		if (Factory != NULL) {
			if (PlacementDelay == 0 && !Factory->Is_Building()) {
				Factory->Abandon();
				delete (FactoryClass *)Factory;
				Factory = 0;
			}
		} else {
			if (House->IsStarted && House->Available_Money() > 10) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				FactoryClass ** slot = nullptr;
				if (!Rule->AllowParallelAIQueues && !House->Is_Human_Player()) {
					slot = House->AI_Production_Slot(Class->ToBuild, Class->Naval);
					if (slot && *slot) return;
				}
#endif
				TechnoTypeClass const * techno = House->Suggest_New_Object(Class->ToBuild, Class->Naval);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (techno && Class->ToBuild==RTTI_BUILDINGTYPE && !House->Is_Human_Player()) {
					// The planner keeps this target until opening. A parallel yard
					// must not create a second foundation for the same request.
					auto* current=House->Factory_Producing_This(techno);
					if (current && (current->Is_AI_Site() ||
						GameExtensions::Core::PendingYard(*House,techno->Fetch_Heap_ID()))) return;
					if (House->DefensePluginHost>=0 && techno->Fetch_RTTI()==RTTI_BUILDINGTYPE &&
						static_cast<const BuildingTypeClass*>(techno)->BuildCat==5 &&
						GameExtensions::UpgradeWork::DefenseReserved(*House)) return;
					if (GameExtensions::Core::Full(*House,*techno)) return;
				}
				if (!House->Is_Human_Player() && GameExtensions::Airport::NativeSite(*Class)) {
					// Both requests retain their real type and existing deficit bookkeeping.
					// Alternate preference without consuming simulation RNG; each idle
					// airport considers at most these two already selected requests.
					auto* jumpjet = House->BuildAirportUnit != UNIT_NONE ? UnitTypes[House->BuildAirportUnit] : nullptr;
					if (jumpjet && (!GameExtensions::Airport::Native(*jumpjet) ||
						House->Factory_Producing_This(jumpjet))) jumpjet = nullptr;
					auto eligible = [&](TechnoTypeClass const* candidate) {
						if (!candidate || !GameExtensions::Airport::Allows(*this, *candidate) ||
							!AresFactories::Allows(*Class, *candidate)) return false;
						if (candidate->Fetch_RTTI() == RTTI_AIRCRAFTTYPE) {
							auto& plane = *static_cast<const AircraftTypeClass*>(candidate);
							if (plane.IsAirportBound && !Can_Dock_Order(*this, plane, nullptr)) return false;
						}
						return true;
					};
					auto* first = (Frame / TICKS_PER_SECOND) & 1 ? jumpjet : techno;
					auto* second = first == jumpjet ? techno : jumpjet;
					techno = eligible(first) ? first : eligible(second) ? second : nullptr;
				}
				GameExtensions::Battle::Offer offer(*this,techno);
                if (techno && Rule->AllowParallelAIQueues && !House->Is_Human_Player()) {
                    auto** lane=House->AI_Production_Slot(Class->ToBuild,Class->Naval);
                    const int decision=GameExtensions::Battle::ParallelLine(*this,*techno,lane && *lane);
                    if (decision<0 || (decision==1 && (!lane || *lane))) return;
                    if (decision==1) slot=lane;
                }
				if (techno && (!GameExtensions::Airport::Allows(*this, *techno) ||
					!AresFactories::Allows(*Class, *techno))) return;
				if ((slot || offer.changed) && techno && techno->Fetch_RTTI() == RTTI_AIRCRAFTTYPE) {
					auto& plane = *static_cast<const AircraftTypeClass*>(techno);
					if (plane.IsAirportBound && !Can_Dock_Order(*this, plane, nullptr)) return;
				}
#endif
				if (techno != NULL) {
					if (techno->Fetch_RTTI() == RTTI_UNITTYPE) {
						if (Class->Naval) {
							if (!techno->Naval) return;
						}
						if (techno->Naval) {
							if (!Class->Naval) return;
						}
					}
					Factory = new FactoryClass;
					if (Factory != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						GameExtensions::Core::Admission admission(this);
#endif
						if (!Factory->Set(*techno, *House, false)) {
							delete (FactoryClass *)Factory;
							Factory = 0;
						} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							if (slot) *slot = Factory;
							if (Class->ToBuild==RTTI_BUILDINGTYPE) {
								GameExtensions::Site::BindAI(*Factory);
								if (GameExtensions::Core::Yard(*Factory)) GameExtensions::Core::Producer(*Factory,*this);
							}
#endif
							House->Production_Begun(Factory->Get_Object());
							Factory->Start(false);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							offer.Finish(Factory);
#endif
						}
					}
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x004503E0
void BuildingClass::Rotation_AI(void)
{
}

// FUNCTION: GAMEMD 0x004503F0
void BuildingClass::Run_Delayed_Fire(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Prism.Root) {
		AresPrism::Tick(*this);
		return;
	}
#endif
	if (PrismStage != 0) {
		if (--DelayBeforeFiring <= 0) {
			DelayBeforeFiring = 0;
			switch (PrismStage) {
				case 1:
					if (TarCom != NULL) {
						if (Can_Fire(TarCom, PrismTargetCoords.X, true) == FIRE_OK) {
							BulletClass * bullet = Fire_At(TarCom, PrismTargetCoords.X);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
							if (bullet != NULL && SupportingPrisms != 0) {
								bullet->DamageMultiplier = (unsigned)((Rule->PrismSupportModifier * SupportingPrisms + 100) << 8) / 100;
								SupportingPrisms = 0;
							}
#else
							(void)bullet;
#endif
						}
					}
					break;

				case 2:
					FireLaser(PrismTargetCoords);
					break;

				default:
					break;
			}
			PrismStage = 0;
		}
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void BuildingClass::Begin_Prism_Charge()
{
	const bool damaged = HealthRatio <= Rule->ConditionYellow;
	const auto &special = Class->AnimData[BANIM_SPECIAL_ONE];
	const char *name = damaged ? special.AnimDamaged : special.Anim;
	if (!name || !*name) return;
	End_Anim(BANIM_ACTIVE_ONE);
	PlayAnim(name, BANIM_SPECIAL_ONE, damaged, false, false);
}

int BuildingClass::Count_Prism_Support(bool clear)
{
	int count = 0;
	for (BuildingClass * supporter = Prism.First; supporter; supporter = supporter->Prism.Next) {
		if (supporter->IsActive &&
			!supporter->IsInLimbo && supporter->Strength > 0 && supporter->IsPoweredOn &&
			supporter->IsPowerOnline() && !supporter->Deactivated && !supporter->IsBeingWarpedOut() &&
			!supporter->IsBeingDrained() && supporter->CurrentMission != MISSION_ATTACK &&
			supporter->CurrentMission != MISSION_CONSTRUCTION && supporter->CurrentMission != MISSION_DECONSTRUCTION) ++count;
	}
	if (clear) AresPrism::Cancel(*this);
	return count;
}
#endif

// FUNCTION: GAMEMD 0x004504F0
void BuildingClass::Start_Delayed_Fire(int stage, CoordStruct const & coords)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AresPrism::Cancel(*this);
#endif
	DelayBeforeFiring = Class->DelayedFireDelay;
	PrismStage = stage;
	PrismTargetCoords = coords;
	End_Anim(BANIM_ACTIVE_ONE);
	Replay_Anim(this, BANIM_SPECIAL_ONE, HealthRatio <= Rule->ConditionYellow);
}

// FUNCTION: GAMEMD 0x00450590
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static int ChargerLevel(const TechnoClass* source)
{
	if (!source) return 0;
	if (!GameExtensions::RuleViews::HaveImpacts()) return 1;
	const auto* slot=source->Get_Class_Weapon_Data(1);
	const auto* weapon=slot ? slot->Weapon : nullptr;
	if (!weapon || !weapon->WarheadPtr) return 1;
	const auto* v=GameExtensions::RuleViews::Impact(weapon->WarheadPtr->Name());
	return v ? v->electric : 1;
}
static bool CanSustain(const BuildingClass& site)
{
	const auto* policy=GameExtensions::RuleViews::SiteFor(site.Class);
	const auto* api=GameExtensions::RuleViews::BuildingService();
	if (!api) return site.Overpowerers.Count()>=2;
	// Only a power deficit needs this check. The live charger links may
	// switch weapon or target between updates. A count alone loses levels.
	int64_t level=0;
	for (int i=site.Overpowerers.Count()-1;i>=0;--i) {
		auto* source=site.Overpowerers[i];
		if (source && source->TarCom==&site) level+=ChargerLevel(source);
	}
	return api->charge(policy,level,0,0)!=0;
}
#endif
void BuildingClass::Update_Overpowerers(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (BatteryOverpower) { IsOverpowered = true; return; }
	int64_t level=0;
	for (int i=Overpowerers.Count()-1;i>=0;--i) {
		auto* source=Overpowerers[i];
		if (!source || source->TarCom!=this) Overpowerers.Delete_Index(i);
		else level+=ChargerLevel(source);
	}
	const auto* policy=GameExtensions::RuleViews::SiteFor(Class);
	const auto* api=GameExtensions::RuleViews::BuildingService();
	const bool grid=House->Power_Fraction()==1. && IsOn;
	IsOverpowered=api ? api->charge(policy,level,grid,1)!=0 : level>=3 || (grid && level>=1);
#else
	for (int i = Overpowerers.Count() - 1; i >= 0; i--) {
		if (Overpowerers[i]->TarCom != this) {
			Overpowerers.Delete_Index(i);
		}
	}
	int count = Overpowerers.Count();
	if (count >= 3 || (House->Power_Fraction() == 1.0 && IsOn && count >= 1)) {
		IsOverpowered = true;
	} else {
		IsOverpowered = false;
	}
#endif
}

// FUNCTION: GAMEMD 0x00450630
void BuildingClass::Repair_AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// PlayerAutoRepair starts each eligible building directly, independently
	// of the AI's IQ, budget threshold and one-start-per-house latch. Only
	// ExtendedPlayerRepair owns the synchronized player switch and HUD.
	const bool playerRepair = (IsRepairing || (Strength < Class->MaxStrength &&
		(Rule->PlayerAutoRepair || !House->DidRepair))) && House->Is_Human_Player();
	const int automatic = playerRepair ? GameExtensions::Battle::Advice::Actor(YR_B_ECON_AUTO_REPAIR,*this) : -1;
	if (automatic==0) {
		if (IsRepairing) Repair(0);
		return;
	}
	if (playerRepair && Rule->PlayerAutoRepair) {
		// As in the original hook, skip manual-click audio and use the normal
		// paid repair ticks below. The synchronized off switch above wins.
		if (!IsRepairing) {
			const auto mission = Get_Mission();
			if (mission != MISSION_CONSTRUCTION && mission != MISSION_DECONSTRUCTION && Can_Repair())
				IsRepairing = true;
		}
	} else if ((automatic==1 || House->IQ >= Rule->IQRepairSell) &&
		Get_Mission()!=MISSION_CONSTRUCTION && Get_Mission()!=MISSION_DECONSTRUCTION) {
#else
	if (House->IQ >= Rule->IQRepairSell && Get_Mission() != MISSION_CONSTRUCTION && Get_Mission() != MISSION_DECONSTRUCTION) {
#endif
		if (Can_Repair()) {
			if (House->Available_Money() >= Rule->RepairThreshhold) {
				if (!House->DidRepair) {
					if (!IsRepairing && (IsCaptured || IsToRepair || House->Is_Human_Player())) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                        if (!GameExtensions::AIField::PermitRepair(*this)) return;
#endif
						House->DidRepair = true;
						Repair(1);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                        GameExtensions::AIField::RepairResult(*this,IsRepairing);
#endif
						if (!House->Is_Human_Player()) {
							House->RepairTimer = Random_Pick((int)(House->RepairDelay * (TICKS_PER_MINUTE / 4)), (int)(House->RepairDelay * TICKS_PER_MINUTE * 2));
						}
					}
				}
			} else {
				if (
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					automatic!=1 &&
#endif
					(Session.Type != GAME_NORMAL || IsAllowedToSell) &&
					IsTickedOff &&
					(unsigned)House->Control.IQ >= (unsigned)Rule->IQSellBack &&
					(unsigned)Random_Pick(0, 50) < (unsigned)House->Control.TechLevel &&
					Tag == NULL &&
					Class->ToBuild != RTTI_BUILDINGTYPE &&
					HealthRatio < Rule->ConditionRed)
				{
					Sell_Back(1);
				}
			}
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (IsRepairing && Frame % MAX(1, int(Rule->RepairRate * TICKS_PER_MINUTE)) == 0) {
#else
	if (IsRepairing && (Frame % (int)(Rule->RepairRate * TICKS_PER_MINUTE)) == 0) {
#endif
		IsWrenchVisible = (IsWrenchVisible == false);
		int cost = Class->Repair_Cost();
		int step = Class->Repair_Step();
		int shapenum = Shape_Number();

		if (House->Available_Money() >= cost) {
			House->Spend_Money(cost);
			Strength += step;
			EstimatedHealth += step;
			if (Strength >= Class->MaxStrength) {
				EstimatedHealth = Strength = Class->MaxStrength;
				IsRepairing = false;
			}
			Set_Anim_Damage_State(HealthRatio <= Rule->ConditionYellow);
			if (HealthRatio > Rule->ConditionYellow && ParticleSystems[ATTACHED_PARTICLE_DAMAGE] != NULL) {
				ParticleSystems[ATTACHED_PARTICLE_DAMAGE]->Delete_Me();
			}
			if (Shape_Number() != shapenum) {
				IsToDisplay = true;
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		} else if (House->Is_Human_Player() && !Rule->RepairStopOnInsufficientFunds) {
			IsWrenchVisible = true;
#endif
		} else {
			IsRepairing = false;
		}
	}
}

// FUNCTION: GAMEMD 0x004509D0
void BuildingClass::Animation_AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (BState==BSTATE_CONSTRUCTION) {
		if (auto* order=GameExtensions::Site::Order(*this)) {
			GameExtensions::Site::UpdateParticles(*this,*order);
			const auto& anim=Class->Anims[BSTATE_CONSTRUCTION];
			const int stage=anim.Start+(anim.Count>1 ? (anim.Count-1)*order->Completion()/54 : 0);
			if (stage!=Animation.Fetch_Stage()) {
				Animation.Set_Stage(stage);
				Mark(MARK_CHANGE);
			}
			IsReadyToCommence=false;
			return;
		}
	}
#endif
	bool stagechange = Animation.Graphic_Logic();
	bool toloop = false;

	Update_Anim_Appearance();

	if (Class->IsCanUnitRepair && Get_Mission() != MISSION_REPAIR && (Anims[BANIM_PRODUCTION] != NULL || Anims[BANIM_SPECIAL_TWO] != NULL) && !Class->Naval) {
		Replay_Anim(this, BANIM_SPECIAL_THREE, HealthRatio <= Rule->ConditionYellow);
		End_Anim(BANIM_PRODUCTION);
		End_Anim(BANIM_SPECIAL_TWO);
	}

	if (Class->ExtraPower > 0 && Class->InfantryAbsorb && ActuallyPlacedOnMap && BState != BSTATE_CONSTRUCTION) {
		if (Cargo.GetTotalSize() > 0) {
			if (Anim_Active(BANIM_ACTIVE_ONE)) {
				End_Anim(BANIM_ACTIVE_ONE);
			}
			if (!Anim_Active(BANIM_ACTIVE_TWO)) {
				Begin_Anim(BANIM_ACTIVE_TWO, HealthRatio <= Rule->ConditionYellow);
			}
		} else {
			if (Anim_Active(BANIM_ACTIVE_TWO)) {
				End_Anim(BANIM_ACTIVE_TWO);
			}
			if (!Anim_Active(BANIM_ACTIVE_ONE)) {
				Begin_Anim(BANIM_ACTIVE_ONE, HealthRatio <= Rule->ConditionYellow);
			}
		}
	}

	if (Class->IsSiloDamage) {
		int amount = 0;
		if (Class->Capacity > 0) {
			amount = (int)((double)(4 * (int)Storage.Get_Total_Amount()) / Class->Capacity + 0.5);
		}
		int stage = amount < 0 ? 0 : (amount > 3 ? 3 : amount);
		AnimClass * anim = Anims[BANIM_SPECIAL_ONE];
		if (stage != 0) {
			if (anim == NULL) {
				Replay_Anim(this, BANIM_SPECIAL_ONE, HealthRatio <= Rule->ConditionYellow);
			}
			Anims[BANIM_SPECIAL_ONE]->Animation.Set_Stage(stage);
		} else {
			if (anim != NULL) {
				End_Anim(BANIM_SPECIAL_ONE);
			}
		}
	}

	if (Class->IsRefinery) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int level = Storage_Level();
#else
		int level = (int)Storage.Get_Total_Amount();
		if (level != 0) {
			level = (4 * (int)Storage.Get_Total_Amount()) / Class->Capacity;
		}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Only query when the fill level changes. Remember the observed level
		// even when all four normal animations stay active.
		if (StorageFilledSlots!=level && GameExtensions::Battle::Enabled(YR_B_ECONOMY) &&
			GameExtensions::Battle::Economy::Query(YR_B_ECON_REFINERY,Class->Fetch_Heap_ID(),Class->Fetch_RTTI(),0,House,this))
			StorageFilledSlots=level;
#endif
		if (StorageFilledSlots != level) {
			if (StorageFilledSlots >= 3) {
				End_Anim(BANIM_ACTIVE_FOUR);
			} else if (StorageFilledSlots >= 2) {
				End_Anim(BANIM_ACTIVE_THREE);
			} else if (StorageFilledSlots >= 1) {
				End_Anim(BANIM_ACTIVE_TWO);
			} else if (StorageFilledSlots >= 0) {
				End_Anim(BANIM_ACTIVE_ONE);
			}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
			level = (int)Storage.Get_Total_Amount();
			if (level != 0) {
				level = (4 * (int)Storage.Get_Total_Amount()) / Class->Capacity;
			}
#endif
			StorageFilledSlots = level;
			if (StorageFilledSlots >= 3) {
				Replay_Anim(this, BANIM_ACTIVE_FOUR, HealthRatio <= Rule->ConditionYellow);
			} else if (StorageFilledSlots >= 2) {
				Replay_Anim(this, BANIM_ACTIVE_THREE, HealthRatio <= Rule->ConditionYellow);
			} else if (StorageFilledSlots >= 1) {
				Replay_Anim(this, BANIM_ACTIVE_TWO, HealthRatio <= Rule->ConditionYellow);
			} else if (StorageFilledSlots >= 0) {
				Replay_Anim(this, BANIM_ACTIVE_ONE, HealthRatio <= Rule->ConditionYellow);
			}
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->SuperWeapon != SUPER_NONE && Get_Mission() != MISSION_CONSTRUCTION &&
		Get_Mission() != MISSION_DECONSTRUCTION && MissionQueue != MISSION_DECONSTRUCTION &&
		(Anim_Active(BANIM_SUPER_ONE) || Anim_Active(BANIM_SUPER_THREE))) {
		const bool charged = Super_Uses_Charged_Art();
		const auto previous = charged ? BANIM_SUPER_ONE : BANIM_SUPER_THREE;
		if (Anim_Active(previous)) {
			const bool damaged = HealthRatio <= Rule->ConditionYellow;
			const auto transition = charged ? BANIM_SUPER_TWO : BANIM_SUPER_FOUR;
			End_Anim(previous);
			Replay_Anim(this, transition, damaged);
			if (!Anim_Active(transition))
				Replay_Anim(this, charged ? BANIM_SUPER_THREE : BANIM_SUPER_ONE, damaged);
		}
	}
#else
	if (Class->SuperWeapon != SUPER_NONE && Get_Mission() != MISSION_CONSTRUCTION && Get_Mission() != MISSION_DECONSTRUCTION && Class->ChargedAnimTime <= 990.0f) {
		for (int i = 0; i < House->SuperWeapon.Count(); i++) {
			SuperClass * super = House->SuperWeapon[i];
			if (super->Class->Type == Class->SuperWeapon) {
				if (super->Control.Value() * (1.0f / 900.0f) <= Class->ChargedAnimTime) {
					if (Anim_Active(BANIM_SUPER_ONE)) {
						End_Anim(BANIM_SUPER_ONE);
						Replay_Anim(this, BANIM_SUPER_TWO, HealthRatio <= Rule->ConditionYellow);
					}
				} else {
					if (Anim_Active(BANIM_SUPER_THREE)) {
						End_Anim(BANIM_SUPER_THREE);
						Replay_Anim(this, BANIM_SUPER_FOUR, HealthRatio <= Rule->ConditionYellow);
					}
				}
			}
		}
	}
#endif

	if (!Is_Turret_Equipped() || Get_Mission() == MISSION_CONSTRUCTION || Get_Mission() == MISSION_DECONSTRUCTION) {
		if (stagechange) {
			BuildingTypeClass::AnimControlType const * ctrl = Fetch_Anim_Control();
			int sellLength=23;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (Get_Mission()==MISSION_DECONSTRUCTION && !ArchiveTarget && Class->UndeploysInto)
				if (auto* policy=GameExtensions::RuleViews::BuildingPolicy(Class)) sellLength=policy->sell;
#endif
			if (Animation.Fetch_Stage() == ctrl->Start+ctrl->Count-1 || (ArchiveTarget == NULL && Class->UndeploysInto != NULL && Get_Mission() == MISSION_DECONSTRUCTION && Animation.Fetch_Stage() == sellLength)) {
				IsReadyToCommence = true;
			}
			if (Animation.Fetch_Stage() >= ctrl->Start+ctrl->Count) {
				toloop = true;
			}
			IsToDisplay = true;
		} else {
			if (BState == BSTATE_NONE || Animation.Fetch_Rate() == 0) {
				IsReadyToCommence = true;
			}
		}
	}

	if (IsIronCurtained()) {
		IsToDisplay = true;
	}

	if (Is_Turret_Equipped()) {
		Set_Turret_Frame();
	}

	if (toloop) {
		BuildingTypeClass::AnimControlType const * ctrl = Fetch_Anim_Control();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (BState == BSTATE_CONSTRUCTION) {
			Animation.Set_Rate(Class->FactoryRules.FrameDelay(ctrl->Count, Get_Mission() == MISSION_DECONSTRUCTION, Rule->BuildupTime));
		} else if (BState == BSTATE_IDLE) {
			Animation.Set_Rate(Options.Normalize_Delay(ctrl->Rate));
#else
		if (BState == BSTATE_CONSTRUCTION || BState == BSTATE_IDLE) {
			Animation.Set_Rate(Options.Normalize_Delay(ctrl->Rate));
#endif
		} else {
			Animation.Set_Rate(ctrl->Rate);
		}
		Animation.Set_Stage(ctrl->Start);
		Mark(MARK_CHANGE);
	}
}

// FUNCTION: GAMEMD 0x00451330
int BuildingClass::How_Many_Survivors(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Modules::CrewScope::blocked==this) return 0;
#endif
	if (IsSurvivorless || !Class->IsCrew) return(0);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int divisor = House->Survivor_Divisor();
	if (divisor <= 0) return 0;
	int count = Class->GetRefund(House, false) / divisor;
	if (IsCaptured) count /= 2;
#else
	int divisor;
	if (House->ActLike == 0) {
		divisor = Rule->AlliedSurvivorDivisor;
	} else if (House->ActLike == 1) {
		divisor = Rule->SovietSurvivorDivisor;
	} else if (House->ActLike == 2) {
		divisor = Rule->ThirdSurvivorDivisor;
	} else {
		return(0);
	}
	if (divisor == 0) return(0);
	if (IsCaptured) divisor *= 2;
	int count = Class->GetRefund(House, false) / divisor;
#endif
	if (count < 1) return(1);
	if (count > 5) return(5);
	return(count);
}

// FUNCTION: GAMEMD 0x004513D0
void const * BuildingClass::Get_Image_Data(void) const
{
#if defined(YR_X64_DX11)
	if (!YR::Display::Uses_Buildup(*this)) {
#else
	if (BState != BSTATE_CONSTRUCTION && ActuallyPlacedOnMap) {
#endif
		return(Class->Get_Image_Data());
	}
	return(Class->Get_Buildup_Data());
}

// FUNCTION: GAMEMD 0x00451400
bool BuildingClass::Add_Upgrade(void)
{
	if (Strength != Class->MaxStrength) {
		Strength = Class->MaxStrength;
		Set_Anim_Damage_State(false);
		if (HealthRatio > Rule->ConditionYellow) {
			if (ParticleSystems[ATTACHED_PARTICLE_DAMAGE]) {
				ParticleSystems[ATTACHED_PARTICLE_DAMAGE]->Delete_Me();
			}
		}
		for (int i = BANIM_ACTIVE_ONE; i <= BANIM_ACTIVE_FOUR; i++) {
			if (Anims[i] == NULL) {
				PlayNthAnim((BAnimType)i, false, false);
			}
		}
		IsToDisplay = true;
	}

	if (Class == Rule->WallTower) {
		int index = TurretIndex + 1;
		if (index > 2) index = 0;
		Set_Turret_Index(index);
		UpgradeLevel++;
		return(true);
	}

	if (UpgradeLevel == Class->Upgrades) {
		return(false);
	}

	UpgradeLevel++;
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	PlayNthAnim((BAnimType)(UpgradeLevel - 1), HealthRatio <= Rule->ConditionYellow, false);
#endif
	return(true);
}

// FUNCTION: GAMEMD 0x00451690
bool BuildingClass::Remove_Upgrade(void)
{
	if (UpgradeLevel == 0) {
		return(false);
	}

	bool super = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto removed = Upgrades[UpgradeLevel-1];
	if (removed && (removed->SuperWeapon != SUPER_NONE || removed->SuperWeapon2 != SUPER_NONE || removed->ExtraSupers.Count())) {
#else
	if (Upgrades[UpgradeLevel-1] != NULL && Upgrades[UpgradeLevel-1]->SuperWeapon != SUPER_NONE) {
#endif
		super = true;
	}

	if (Upgrades[UpgradeLevel-1] != NULL && Upgrades[UpgradeLevel-1]->IsTurretEquipped) {
		End_Anim(BANIM_TURRET);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		End_Anim(BAnimType(UpgradeLevel - 1));
		Cash.Next = 0;
		Cash.Due[0] = Cash.Due[1] = Cash.Due[2] = 0;
#endif
		Upgrades[UpgradeLevel-1] = NULL;
		UpgradeLevel = 0;
		TurretIndex = -1;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (House) BuildingIndex::SuperMembership(*House,*this,!IsInLimbo);
		GameExtensions::Units::UpgradeHub(*this);
		BuildingIndex::Synchronize(this);
#endif
		if (super) House->Update_Present_Super_Weapons();
		return(true);
	}

	End_Anim((BAnimType)(UpgradeLevel-1));
	Upgrades[--UpgradeLevel] = NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (House) BuildingIndex::SuperMembership(*House,*this,!IsInLimbo);
	AresIncome::Uninstall(*this, UpgradeLevel);
	// A fixed-level part is installed on an empty host. Its skipped levels
	// are not independently sellable parts.
	if (removed && removed->PowersUpToLevel > 1 && UpgradeLevel && !Upgrades[UpgradeLevel - 1])
		UpgradeLevel = 0;
	GameExtensions::Units::UpgradeHub(*this);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	BuildingIndex::Synchronize(this);
#endif
	if (super) House->Update_Present_Super_Weapons();
	return(true);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static int Upgrade_Art_Slot(BuildingClass const &site, int slot)
{
	const auto *part = site.Upgrades[slot];
	if (part && part->PowersUpToLevel > slot + 1 && part->PowersUpToLevel <= BUILDING_UPGRADE_MAX)
		return part->PowersUpToLevel - 1;
	return slot;
}
#endif

// FUNCTION: GAMEMD 0x00451750
void BuildingClass::PlayNthAnim(BAnimType anim, bool damaged, bool garrisoned, int delay)
{
	char const * name;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (unsigned(anim) < BUILDING_UPGRADE_MAX && Upgrades[anim]) {
		const auto &art = Class->AnimData[Upgrade_Art_Slot(*this, anim)];
		// Fall back per instance so different upgrades on identical buildings
		// cannot overwrite each other's art after damage or repair.
		name = damaged && *art.AnimDamaged ? art.AnimDamaged : art.Anim;
		if (!*name) name = Upgrades[anim]->Graphic_Name();
		if (*name) PlayAnim(name, anim, damaged, garrisoned, delay);
		return;
	}
#endif
	if (damaged) {
		name = Class->AnimData[anim].AnimDamaged;
	} else if (garrisoned) {
		name = Class->AnimData[anim].AnimGarrisoned;
	} else {
		name = Class->AnimData[anim].Anim;
	}
	if (name != NULL && *name) {
		PlayAnim(name, anim, damaged, garrisoned, delay);
	}
}

// FUNCTION: GAMEMD 0x004517D0
static const BuildingTypeClass::AnimDataType& ProductionArt(const BuildingClass& site,int anim,const char* name)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (unsigned(anim)<BUILDING_UPGRADE_MAX) {
		anim = Upgrade_Art_Slot(site, anim);
		if (const auto* art=GameExtensions::RuleViews::UpgradeArt(site.Class,anim)) return *art;
	}
	if (anim==BANIM_PRODUCTION && name)
		if (const auto* roof=GameExtensions::RuleViews::RoofArt(site.Class,name)) return *roof;
#endif
	return site.Class->AnimData[anim];
}

static const BuildingTypeClass::AnimDataType& ActiveProductionArt(BuildingClass& site,int i)
{
	auto* anim=site.Anims[i];
	return ProductionArt(site,i,i==BANIM_PRODUCTION && anim && anim->Type ? anim->Type->Name() : nullptr);
}

void BuildingClass::Set_Anim_Coords(void)
{
	Coord render = Render_Coord();
	for (int i = 0; i < BANIM_COUNT; i++) {
		AnimClass * anim = Anims[i];
		if (anim != NULL) {
			const auto& art=ActiveProductionArt(*this,i);
			anim->Set_Coord(TacticalMap->Pixel_To_Coord_Absolute(art.Location) + render);
#if defined(YR_X64_DX11)
			if (YR::Display::waterSettings.Reflecting())
				YR::Display::buildingWaterLines.Bind(anim, YR::Display::Building_Profile(*Class),
					art.Location.X, art.Location.Y);
#endif
		}
	}
}

// FUNCTION: GAMEMD 0x00451890
void BuildingClass::PlayAnim(char const * name, BAnimType anim, bool damaged, bool garrisoned, int delay)
{
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	Set_Anim_Damage_State(damaged);
#endif
	const auto& art=ProductionArt(*this,anim,name);
	AnimType animtype = AnimTypeClass::From_Name(name);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Compare the borrowed fields, not their contents. PlayNthAnim always passes
	// the ordinary fields, even when the two variants have identical names.
	if (anim == BANIM_PRODUCTION && &art != &Class->AnimData[anim] &&
		(name == art.Anim || name == art.AnimDamaged || name == art.AnimGarrisoned)) {
		const bool local = !Session.Record && !Session.Play && !Session.Attract &&
			(Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH);
		const AnimTypeClass* roof = animtype == ANIM_NONE ? nullptr : AnimTypes[animtype];
		if (!YR::ProductionAnimation::RoofAvailable(roof,local)) {
			if (*Class->AnimData[anim].Anim) End_Anim(BANIM_IDLE);
			PlayNthAnim(anim,damaged,false,delay);
			return;
		}
		End_Anim(BANIM_IDLE);
	}
	Set_Anim_Damage_State(damaged);
#endif
	if (animtype != ANIM_NONE) {
		Coord coord (Render_Coord() + TacticalMap->Pixel_To_Coord_Absolute(art.Location));
		AnimClass * animptr = new AnimClass(AnimTypes[animtype], coord, delay, 1, ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ZREAD));

		animptr->ZAdjust = art.ZAdjust;
		animptr->YSortAdjust = art.YSort;
		animptr->IsBuildingAnim = true;

		if (IsFogged) {
			animptr->IsFogged = true;
		}

		Set_Anim_Translucency(TranslucencyLevel);

		if (Anims[anim] != NULL) {
			animptr->Animation.Set_Stage(Anims[anim]->Animation.Fetch_Stage());
			AnimClass * oldanim = Anims[anim];
			Anims[anim] = NULL;
			delete oldanim;
		}

		Anims[anim] = animptr;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		animptr->ParentBuilding = this;
#endif
#if defined(YR_X64_DX11)
		if (YR::Display::waterSettings.Reflecting())
			YR::Display::buildingWaterLines.Bind(animptr, YR::Display::Building_Profile(*Class),
				art.Location.X, art.Location.Y);
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Offline technology keeps its current artwork. Disable advances,
		// including replacement damage art, until the engineer powers it on.
		if (art.Powered && ((Class->NeedsEngineer && !HasEngineer) ||
			(!(IsPoweredOn && IsPowerOnline()) && Class->IsPowered))) {
#else
		if (!(IsPoweredOn && IsPowerOnline()) && Class->IsPowered && art.Powered) {
#endif
			animptr->Disable();
		}

		if (animptr->Type->ShouldUseCellDrawer) {
			animptr->LightConvert = GetRemapColour();
			int cellbrightness = Get_Cell_Ptr()->Brightness;
			int brightness = Apparent_Brightness(cellbrightness);
			if (IsIronCurtained() || (Targeting_Airstrike() != NULL && Targeting_Airstrike()->Target == As_Building(this))) {
				brightness = GetEffectTintIntensity(brightness);
			}
			animptr->TintColor = brightness;
		}

		if (anim == BANIM_TURRET && Class->IsBarrelAnimAVoxel) {
			animptr->Make_Invisible();
		}

		if (IsBeingWarpedOut()) {
			animptr->Paused = true;
		}
	}
}

// FUNCTION: GAMEMD 0x00451B40
void BuildingClass::Detach_Anim(AnimClass * anim)
{
	if (IsActive) {
		for (int i = 0; i < BANIM_COUNT; i++) {
			if (Anims[i] == anim) {
				Anims[i] = NULL;
				switch (i) {
					case BANIM_SPECIAL_ONE:
						if (Class->IsCanUnitRepair) {
							if (HasAnyLink() && Mission == MISSION_REPAIR) {
								Replay_Anim(this, BANIM_SPECIAL_TWO, HealthRatio <= Rule->ConditionYellow);
							} else {
								Replay_Anim(this, BANIM_IDLE, HealthRatio <= Rule->ConditionYellow);
							}
						} else if (Class->IsAnimDelayedFire && anim->TimeToDie) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							if (!Can_Restore_Active_Anim(*this)) break;
#endif
							Begin_Anim(BANIM_ACTIVE_ONE, HealthRatio <= Rule->ConditionYellow);
						}
						break;

					case BANIM_SPECIAL_THREE:
						if (Class->IsCanUnitRepair && anim->TimeToDie) {
							Replay_Anim(this, BANIM_IDLE, HealthRatio <= Rule->ConditionYellow);
						}
						break;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					case BANIM_SUPER_TWO:
					case BANIM_SUPER_FOUR:
						// A launch, reset or capture may occur during the transition.
						if (anim->TimeToDie && Can_Restore_Active_Anim(*this))
							Replay_Anim(this, Super_Uses_Charged_Art() ? BANIM_SUPER_THREE : BANIM_SUPER_ONE,
								HealthRatio <= Rule->ConditionYellow);
						break;
#else
					case BANIM_SUPER_TWO:
						if (anim->TimeToDie) {
							Replay_Anim(this, BANIM_SUPER_THREE, HealthRatio <= Rule->ConditionYellow);
						}
						break;

					case BANIM_SUPER_FOUR:
						if (anim->TimeToDie) {
							Replay_Anim(this, BANIM_SUPER_ONE, HealthRatio <= Rule->ConditionYellow);
						}
						break;
#endif
				}
				break;
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00451E40
void BuildingClass::End_Anim(BAnimType anim)
{
	if (anim == BANIM_ALL) {
		for (int i = 0; i < BANIM_COUNT; i++) {
			AnimClass * animation = Anims[i];
			if (animation != NULL) {
				Anims[i] = NULL;
				delete animation;
			}
		}
	} else {
		AnimClass * animation = Anims[anim];
		if (animation != NULL) {
			Anims[anim] = NULL;
			delete animation;
		}
	}
}

// FUNCTION: GAMEMD 0x00451EA0
void BuildingClass::HideNthAnim(BAnimType anim)
{
	if (anim == BANIM_ALL) {
		for (int i = 0; i < BANIM_COUNT; i++) {
			if (Anims[i] != NULL) {
				Anims[i]->Make_Invisible();
			}
		}
	} else {
		AnimClass * animation = Anims[anim];
		if (animation != NULL) {
			animation->Make_Invisible();
		}
	}
}

// FUNCTION: GAMEMD 0x00451EE0
void BuildingClass::Set_Anim_Damage_State(bool damaged)
{
	if (IsDamagedAnims != damaged) {
		IsDamagedAnims = damaged;
		for (int i = 0; i < BANIM_COUNT; i++) {
			if (Anims[i] != NULL) {
				PlayNthAnim((BAnimType)i, damaged, false);
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00451F60
void BuildingClass::Set_Anim_Drawer(ConvertClass * drawer, int brightness)
{
	for (int i = 0; i < BANIM_COUNT; i++) {
		AnimClass * anim = Anims[i];
		if (anim != NULL) {
			if (anim->Type != NULL && anim->Type->ShouldUseCellDrawer) {
				anim->LightConvert = (LightConvertClass *)drawer;
				anim->TintColor = brightness;
			}
			Set_Anim_Translucency(TranslucencyLevel);
		}
	}
}

// FUNCTION: GAMEMD 0x00452000
void BuildingClass::Update_Anim_Appearance(void)
{
	ConvertClass * drawer = GetRemapColour();
	Brightness = Tinted_Brightness(Get_Cell_Ptr()->Brightness);
	Set_Anim_Drawer(drawer, Brightness);
	Set_Anim_Translucency(TranslucencyLevel);
}

// FUNCTION: GAMEMD 0x00452170
void BuildingClass::Set_Anim_Translucency(int translucency)
{
	int trans = translucency;
	if (trans == 15 && Visual_Character() == VISUAL_HIDDEN) {
		trans = 16;
	}

	for (int i = 0; i < BANIM_COUNT; i++) {
		if (Anims[i] != NULL) {
			Anims[i]->TranslucencyLevel = trans;
		}
	}
}

// FUNCTION: GAMEMD 0x004521C0
void BuildingClass::DisableTemporal(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Several temporal sources can disable the same building before one restore.
	RestorePowerAfterTemporal |= IsOn;
#endif
	IsOn = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (House && Class->FactoryPlant) GameExtensions::Counters::PlantRosterChanged(*House);
	if (Class->IsPowerProvider || BuildingIndex::IsEnhancer(Class->HeapID) || GameExtensions::Shield::WatchBuilding(Class->HeapID)) BuildingIndex::Synchronize(this);
#endif
	for (int i = 0; i < BANIM_COUNT; i++) {
		AnimClass * anim = Anims[i];
		if (anim != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (GameExtensions::Battle::Enabled(YR_B_SPECIAL_RULE) && !anim->UnderTemporal &&
				ActiveProductionArt(*this,i).Powered && !GameExtensions::Battle::Special::RuleValue(*this,6,1,0,1,nullptr,nullptr,i)) continue;
#endif
			anim->Paused = true;
			anim->Unpaused = false;
			anim->PausedAnimFrame = anim->Animation.Fetch_Stage();
			anim->UnderTemporal = true;
		}
	}
}

// FUNCTION: GAMEMD 0x00452210
void BuildingClass::EnableTemporal(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	IsOn = RestorePowerAfterTemporal;
	RestorePowerAfterTemporal = false;
	if (House && Class->FactoryPlant) GameExtensions::Counters::PlantRosterChanged(*House);
	if (Class->IsPowerProvider || BuildingIndex::IsEnhancer(Class->HeapID) || GameExtensions::Shield::WatchBuilding(Class->HeapID)) BuildingIndex::Synchronize(this);
#else
	IsOn = true;
#endif
	for (int i = 0; i < BANIM_COUNT; i++) {
		AnimClass * anim = Anims[i];
		if (anim != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!anim->UnderTemporal && GameExtensions::Battle::Enabled(YR_B_SPECIAL_RULE)) continue;
#endif
			anim->Paused = false;
			anim->Unpaused = true;
			anim->UnderTemporal = false;
		}
	}
}

// FUNCTION: GAMEMD 0x00452250
unsigned BuildingClass::vt_entry_504(void)
{
	return(0);
}

// FUNCTION: GAMEMD 0x00452260
void BuildingClass::Turn_On(void)
{
	if (!IsOn && EMPLockRemaining == 0) {
		IsOn = true;
		IsToDisplay = true;
		House->RecalcPower = true;
		House->RecalcRadar = true;
		House->IsRecalcNeeded = true;
		Power_On();

		if (Class->ToBuild != RTTI_NONE) {
			House->Update_Factories(Class->ToBuild, Class->Naval, 0);
		}

		if (House->Is_Player_Control()) {
			VoxClass::Play("EVA_BuildingOnLine", -1, -1);
		}
	}
}

// FUNCTION: GAMEMD 0x00452360
void BuildingClass::Turn_Off(void)
{
	if (IsOn && (Class->Drain > 0 || Class->IsPowered)) {
		IsOn = false;
		IsToDisplay = true;
		House->RecalcPower = true;
		House->RecalcRadar = true;
		House->IsRecalcNeeded = true;
		Power_Off();

		if (House->Is_Player_Control()) {
			VoxClass::Play("EVA_BuildingOffLine", -1, -1);
		}

		if (Class->ToBuild != RTTI_NONE) {
			House->Update_Factories(Class->ToBuild, Class->Naval, 0);
		}
	}
}

// FUNCTION: GAMEMD 0x00452410
void BuildingClass::Power_On(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!IsOn || EMPLockRemaining) return;
#endif
	IsPoweredOn = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Factory) Factory->Set_Local_Power(IsPowerOnline());
	if (House && Class->FactoryPlant) GameExtensions::Counters::PlantRosterChanged(*House);
	if (Class->IsPowerProvider || BuildingIndex::IsEnhancer(Class->HeapID) || GameExtensions::Shield::WatchBuilding(Class->HeapID)) BuildingIndex::Synchronize(this);
	if (Class->IsSensorArray) SensorArrayActivate(CELL_NONE);
	if (Class->DetectDisguise) DisguiseDetectorActivate(CELL_NONE);
#endif
	if (LightSource != NULL) {
		LightSource->Enable();
	}
	if (Class->IsLaserFencePost) {
		Toggle_Laser_Fence_Post(false);
	}
	for (int i = 0; i < BANIM_COUNT; i++) {
		if (ActiveProductionArt(*this,i).Powered && Anims[i] != NULL) {
			Anims[i]->Enable();
		}
	}
}

// FUNCTION: GAMEMD 0x00452480
void BuildingClass::Power_Off(void)
{
	IsPoweredOn = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Factory) Factory->Set_Local_Power(false);
	if (House && Class->FactoryPlant) GameExtensions::Counters::PlantRosterChanged(*House);
	if (Class->IsPowerProvider || BuildingIndex::IsEnhancer(Class->HeapID) || GameExtensions::Shield::WatchBuilding(Class->HeapID)) BuildingIndex::Synchronize(this);
	if (House && House->FirestormDefenseActivated) AresFirestorm::Offline(*this);
	AresPrism::Cancel(*this);
	if (SensorActive) SensorArrayDeactivate(CELL_NONE);
	if (DisguiseDetectorActive) DisguiseDetectorDeactivate(CELL_NONE);
#endif
	if (LightSource != NULL) {
		LightSource->Disable();
	}
	Disable_Cloak_Generator();
	if (Class->GapGenerator && GeneratingGap) {
		DestroyGap();
	}
	if (Class->IsLaserFencePost) {
		Toggle_Laser_Fence_Post(false);
	}
	for (int i = 0; i < BANIM_COUNT; i++) {
		if (ActiveProductionArt(*this,i).Powered && Anims[i] != NULL) {
			Anims[i]->Disable();
		}
	}
}

// FUNCTION: GAMEMD 0x00452540
bool BuildingClass::Open_Gate(void)
{
	if (!Class->IsGate) {
		return(true);
	}
	if (Get_Mission() == MISSION_OPEN && !Door.Is_Door_Closing() && !Door.Is_Door_Closed()) {
		return(Is_Gate_Open());
	}
	Set_Mission(MISSION_NONE);
	QueueMission(MISSION_OPEN, false);
	Commence();
	return(false);
}

// FUNCTION: GAMEMD 0x004525F0
bool BuildingClass::Is_Gate_Open(void) const
{
	if (!Class->IsGate) {
		return(true);
	}
	if (Get_Mission() == MISSION_OPEN && Door.Is_Door_Open()) {
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00452630
bool BuildingClass::Can_Repair(void) const
{
	if (Strength == 0) {
		return(false);
	}
	if (!Class->ClickRepairable) {
		return(false);
	}
	if (IsStrange()) {
		return(false);
	}
	return(BASECLASS::Can_Repair());
}

// FUNCTION: GAMEMD 0x00452670
bool BuildingClass::Can_Upgrade(BuildingTypeClass const * upgrade, HouseClass const * upgrader) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!upgrade || !upgrader || !House || !Class) return false;
	const auto* policy = GameExtensions::Units::Policy();
	const int decision = policy && policy->upgrade && GameExtensions::RulesActive()
		? policy->upgrade(upgrade->IniName, Class->IniName) : 0;
	if (!GameExtensions::RuleViews::AcceptUpgrade(*upgrade,*this,*upgrader,decision)) return false;
	if (decision > 0 || GameExtensions::RuleViews::ExtendedUpgrade(upgrade->Name())) {
		int levels = upgrade->PowersUpToLevel == -1 ? 1 : upgrade->PowersUpToLevel;
		if (levels < 1 || levels > BUILDING_UPGRADE_MAX || UpgradeLevel < 0 ||
			UpgradeLevel > BUILDING_UPGRADE_MAX - levels || UpgradeLevel + levels > Class->Upgrades) return false;
		if (upgrade->BuildLimit == 0 || (upgrade->BuildLimit > 0 &&
			BuildingIndex::UpgradeCount(House, upgrade->HeapID) >= unsigned(upgrade->BuildLimit))) return false;
	}
#else
	if (upgrader != House || stricmp(upgrade->PowersUpBuilding, Class->IniName)) {
		goto failed;
	}
#endif

	if (upgrade->PowersUpToLevel != -1) {
		if (upgrade->PowersUpToLevel <= 0 || upgrade->PowersUpToLevel > BUILDING_UPGRADE_MAX) {
			goto failed;
		}
	} else {
		if (UpgradeLevel < Class->Upgrades) {
			return(true);
		}
	}

	if (UpgradeLevel == 0) {
		return(true);
	}

failed:
	return(false);
}

// FUNCTION: GAMEMD 0x004526F0
WeaponDataStruct const * BuildingClass::Get_Class_Weapon_Data(int which) const
{
	const auto resolve=[&](const WeaponDataStruct* native) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		return GameExtensions::Obs::FinalWeapon(*this,which,native);
#else
		return native;
#endif
	};
	if (UpgradeLevel != 0) {
		for (int i = 0; i < UpgradeLevel; i++) {
			if (Upgrades[i] != NULL) {
				WeaponDataStruct const * weapon = Upgrades[i]->GetWeapon(which);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// Numbered slots belong to each upgrade's own weapon bank.
				if (weapon && weapon->Weapon) {
#else
				if (weapon->Weapon != NULL) {
#endif
					return resolve(weapon);
				}
			}
		}
	}
	if (CanOccupyFire() && FiringOccupantIndex < Occupants.Count()) {
		InfantryClass * occupant = Occupants[FiringOccupantIndex];
		if (occupant->Veterancy.Is_Elite()) {
			if (occupant->Class->EliteOccupyWeapon.Weapon != NULL) {
				return resolve(&occupant->Class->EliteOccupyWeapon);
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (occupant->Class->OccupyWeapon.Weapon && GameExtensions::Garrison::Independent(*this))
				return resolve(&occupant->Class->OccupyWeapon);
#endif
			return resolve(occupant->Get_Class_Weapon_Data(0));
		}
		if (occupant->Class->OccupyWeapon.Weapon != NULL) {
			return resolve(&occupant->Class->OccupyWeapon);
		}
		return resolve(occupant->Get_Class_Weapon_Data(0));
	}
	return(BASECLASS::Get_Class_Weapon_Data(which));
}

// FUNCTION: GAMEMD 0x004527D0
bool BuildingClass::Is_Turret_Equipped(void) const
{
	if (Class->IsTurretEquipped) {
		return(true);
	}
	if (UpgradeLevel != 0) {
		for (int i = 0; i < UpgradeLevel; i++) {
			if (Upgrades[i] != NULL && Upgrades[i]->IsTurretEquipped) {
				return(true);
			}
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00452820
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void BuildingClass::Rotate_Overpowerer(TechnoClass * infantry)
#else
void BuildingClass::Rotate_Overpowerer(InfantryClass * infantry)
#endif
{
	Overpowerers.Delete(infantry);
	Overpowerers.Add(infantry);
}

// FUNCTION: GAMEMD 0x004528A0
bool BuildingClass::Is_In_Psychic_Range(AbstractClass const * target)
{
	Coord a = Center_Coord();
	Coord b = target->Center_Coord();
	int distance = Coord(a - b).Length();
	return(distance <= Class->PsychicDetectionRadius << 8);
}

// FUNCTION: GAMEMD 0x00452940
bool BuildingClass::Is_Cell_In_Psychic_Range(CellClass const * cell)
{
	Coord a = Center_Coord();
	Coord b = cell->Cell_Coord();
	int distance = Coord(a - b).Length();
	return(distance <= Class->PsychicDetectionRadius << 8);
}

// FUNCTION: GAMEMD 0x004529E0
void BuildingClass::Init_Laser_Fence(void)
{
	if (!ScenarioInit && Class->IsLaserFencePost) {
		if (IsActive && !IsInLimbo) {
			Connect_Laser_Fence(FACING_N);
			Connect_Laser_Fence(FACING_E);
			Connect_Laser_Fence(FACING_S);
			Connect_Laser_Fence(FACING_W);
			Toggle_Laser_Fence_Post(true);
		}
	}
}

// FUNCTION: GAMEMD 0x00452A40
void BuildingClass::Update_Laser_Fence_Connections(int explode)
{
	if (!ScenarioInit && Class->IsLaserFencePost) {
		bool do_explode = false;
		if (explode == (int)true) {
			do_explode = true;
		}
		FacingType dir = FACING_N;
		Cell origin = Center_Coord().As_Cell();

		static int _facing_bits[] = { 1 << 0, 1 << 1, 1 << 2, 1 << 3 };

		for (int i = 0; i < ARRAY_SIZE(_facing_bits); i++) {
			Cell adjacent = Adjacent_Cell(origin, dir);
			BuildingClass * building = Map[adjacent].Cell_Building();
			if (building != NULL && building->Class->IsLaserFence) {
				if (Owner() == building->Owner()) {
					if ((building->PrimaryFacing.Current().As_Axis()) == (dir & 3)) {
						LaserFenceFrame |= _facing_bits[i];
						Disconnect_Laser_Fence(dir, do_explode);
					}
				}
			}
			dir = Facing_Add(dir, FACING_90);
		}
	}
}

// FUNCTION: GAMEMD 0x00452BB0
BuildingClass * BuildingClass::Find_Laser_Fence_Post(FacingType dir, bool connected, int xrange)
{
	int range = 1;

	if (xrange < 0) {
		if (Class->IsLaserFencePost) {
			range = Class->ThreatRange >> 8;
			range = MAX(range, 1);
		}
	} else {
		range = xrange;
	}

	unsigned face = (unsigned)dir % 4;
	Cell working_cell = Center_Coord().As_Cell();
	BuildingClass * result = NULL;

	for (int i = 0; i < range; i++) {
		working_cell = Adjacent_Cell(working_cell, dir);
		BuildingClass * building = Map[working_cell].Cell_Building();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (connected && !building) break;
#endif
		if (building) {
			if (building->Class->IsLaserFencePost) {
				if (Owner() == building->Owner()) {
					result = building;
				}
			}

			if (!connected) break;
			if (!building->Class->IsLaserFence)	break;
			if (Owner() != building->Owner()) break;
			if ((building->PrimaryFacing.Current().As_Axis()) != (int)face) break;
		}
	}

	return(result);
}

// FUNCTION: GAMEMD 0x00452D40
void BuildingClass::Init_All_Laser_Fences(void)
{
	for (int i = 0; i < Buildings.Count(); i++) {
		BuildingClass * building = Buildings[i];
		if (building != NULL && building->Class->IsLaserFencePost) {
			building->Init_Laser_Fence();
		}
	}
}

// FUNCTION: GAMEMD 0x00452DC0
void BuildingClass::Connect_Laser_Fence(FacingType dir)
{
	BuildingClass * building;

	if (!ScenarioInit && Class->IsLaserFencePost) {
		int range;
		if (Class->IsLaserFencePost) {
			range = Class->ThreatRange >> 8;
			range = MAX(range, 1);
		} else {
			range = 1;
		}

		BuildingClass * post = Find_Laser_Fence_Post(dir, false, -1);
		if (post != NULL && post->Mission != MISSION_DECONSTRUCTION) {
			int fenceid;
			for (fenceid = 0; fenceid < BuildingTypes.Count(); fenceid++) {
				if (BuildingTypes[fenceid]->IsLaserFence) {
					break;
				}
			}

			if (fenceid < BuildingTypes.Count()) {
				Cell working_cell = Center_Coord().As_Cell();
				bool linked = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				while (range-- > 0) {
#else
				while (range > 0) {
#endif
					working_cell = Adjacent_Cell(Cell(working_cell), dir);
					building = Map[working_cell].Cell_Building();
					if (building == post) {
						linked = true;
						break;
					}

					building = (BuildingClass *)BuildingTypes[fenceid]->Create_One_Of(Owner_HouseClass());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (!building) break;
#endif
					if (!building->Unlimbo(Coord(working_cell), DirType((FacingType)(dir & 3)).As_Dir256())) {
						delete building;
						break;
					}
				}

				if (!linked) {
					Disconnect_Laser_Fence(dir, false);
					return;
				}

				working_cell = Center_Coord();
				do {
					CellClass * cptr = &Map[working_cell];
					if (cptr->Tiberium_Type_Here() != TIBERIUM_NONE) {
						cptr->Reduce_Tiberium(12);
					}
					if (cptr->Overlay == OVERLAY_VEINS) {
						cptr->Reduce_Weed();
					}
					working_cell = Adjacent_Cell(working_cell, dir);
					building = Map[working_cell].Cell_Building();
				} while (building != post);
			}
		}
	}
}



// FUNCTION: GAMEMD 0x00453060
void BuildingClass::Disconnect_Laser_Fence(FacingType dir, bool explode)
{
	if (Class->IsLaserFencePost) {
		int range = Class->ThreatRange >> 8;
		if (range <= 1) range = 1;
		unsigned face = (unsigned)dir % 4;
		Cell working_cell = Center_Coord().As_Cell();
		for (int i = 0; i < range; ++i) {
			working_cell = Adjacent_Cell(working_cell, dir);
			BuildingClass * building = Map[working_cell].Cell_Building();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!building) break;
#endif
			if (building) {
				if (!building->Class->IsLaserFence) return;
				if (Owner() != building->Owner()) return;
				if ((unsigned)(building->PrimaryFacing.Current().As_Dir8() & 3) != face) return;
				if (explode) {
					Combat_Lighting(building->Center_Coord(), building->Strength, Rule->C4Warhead, false, 0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					int damage = building->Strength;
					building->Take_Damage(damage, 0, Rule->C4Warhead, NULL, true, true, NULL);
#else
					building->Take_Damage(building->Strength, 0, Rule->C4Warhead, NULL, true, true, NULL);
#endif
				} else {
					building->Delete_Me();
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00453240
void BuildingClass::Unlimbo_Laser_Fence_Helper(Cell const & cell)
{
	CellClass * cptr = &Map[cell];
	if (cptr != NULL) {
		BuildingClass * fence = cptr->Cell_Building();
		if (fence != NULL && fence->Class->IsLaserFence) {
			int facing = fence->PrimaryFacing.Current().As_Axis();
			BuildingClass * building = NULL;
			Cell old_cell = cell;

			Cell working_cell = Adjacent_Cell(old_cell, (FacingType)facing);
			while (working_cell.X != old_cell.X || working_cell.Y != old_cell.Y) {
				building = Map[working_cell].Cell_Building();
				if (building == NULL) {
					break;
				}
				if (building->Class->IsLaserFencePost) {
					building->Disconnect_Laser_Fence(FacingType(facing | FACING_180), false);
					break;
				}
				if (!building->Class->IsLaserFence) {
					building = NULL;
					break;
				}
				old_cell = working_cell;
				working_cell = Adjacent_Cell(old_cell, (FacingType)facing);
			}
			if (building == NULL) {
				fence->Delete_Me();
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00453370
void BuildingClass::Init_Laser_Fence_Frame(void)
{
	if (!ScenarioInit && Class->IsLaserFencePost) {
		LaserFenceFrame = 0;
	}
}

inline Cell Next_Cell(Cell const & cell, Cell const & adj) { return cell + adj; }

// FUNCTION: GAMEMD 0x004533A0
void BuildingClass::Toggle_Laser_Fence_Post(bool force)
{
	if (Class->IsLaserFencePost && IsActive && !IsInLimbo) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		DynamicVectorClass<Cell> changed;
#endif

		int range = Class->ThreatRange >> 8;
		range = MAX(range, 1);

		bool on = false;
		if (IsPowerOnline() && IsPoweredOn && Mission != MISSION_DECONSTRUCTION && Mission != MISSION_CONSTRUCTION) {
			on = true;
		}

		FacingType dir = FACING_N;
		for (int i = 0; i < FACING_COUNT / 2; i++, dir = Facing_Add(dir, FACING_90)) {

			Cell working_cell = Adjacent_Cell(Center_Coord().As_Cell(), dir);
			BuildingClass * building = Map[working_cell].Cell_Building();
			int face = dir & 3;

			if (building == NULL) continue;
			if (!building->Class->IsLaserFence) continue;
			if (Owner() != building->Owner()) continue;
			if ((building->PrimaryFacing.Current().As_Axis()) != face) continue;

			BuildingClass * first = building;
			BuildingClass * last = building;

			if (!force) {
				if (on) {
					if (building->LaserFenceFrame < 8) continue;
				} else {
					if (building->LaserFenceFrame >= 8) continue;
				}
			}

			BuildingClass * post = NULL;
			if (on) {
				post = Find_Laser_Fence_Post(dir, true, -1);
			}

			int first_frame = 12;
			int mid_frame = 12;
			int last_frame = 12;
			if (face == 2) {
				first_frame = 8;
				mid_frame = 8;
				last_frame = 8;
			}

			bool post_on = false;
			if (on && post != NULL && post->IsPowerOnline() && post->IsPoweredOn
					&& post->Mission != MISSION_DECONSTRUCTION && post->Mission != MISSION_CONSTRUCTION) {

				post_on = true;
				switch (dir) {
					case FACING_N:
						first_frame = 5;
						mid_frame = 4;
						last_frame = 6;
						break;

					case FACING_S:
						first_frame = 6;
						mid_frame = 4;
						last_frame = 5;
						break;

					case FACING_E:
						first_frame = 1;
						mid_frame = 0;
						last_frame = 2;
						break;

					case FACING_W:
						first_frame = 2;
						mid_frame = 0;
						last_frame = 1;
						break;

					default:
						break;
				}
			}

			int index = 0;
			while (building != NULL) {
				if (index >= range) break;
				if (!building->Class->IsLaserFence) break;
				if (Owner() != building->Owner()) break;
				if ((building->PrimaryFacing.Current().As_Axis()) != face) break;

				last = building;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if ((building->LaserFenceFrame < 8) != post_on) changed.Add(working_cell);
#endif
				if (building == first) {
					building->LaserFenceFrame = first_frame;
				} else {
					building->LaserFenceFrame = mid_frame;
				}
				building->IsToDisplay = true;

				if (post_on) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					AresFirestorm::Burn(working_cell, *building);
#else
					ObjectClass * occupier = Map[working_cell].Cell_Occupier();
					while (occupier != NULL) {
						RTTIType rtti = occupier->RTTI;
						if (rtti > RTTI_NONE && (rtti <= RTTI_AIRCRAFT || rtti == RTTI_INFANTRY)) {
							ObjectClass * next = occupier->Next;
							if (occupier->Strength > 0) {
								occupier->Take_Damage(occupier->Strength, 0, Rule->C4Warhead, building, true, true);
							}
							occupier = next;
						} else {
							occupier = occupier->Next;
						}
					}
#endif
				}

				index++;
				working_cell = Next_Cell(working_cell, AdjacentCell[(int)dir & 0x07]);
				building = Map[working_cell].Cell_Building();
			}

			if (post_on && last != NULL) {
				if (first == last) {
					if (face == 2) {
						last->LaserFenceFrame = 3;
					} else {
						last->LaserFenceFrame = 7;
					}
				} else {
					last->LaserFenceFrame = last_frame;
				}
				last->IsToDisplay = true;
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Map.CellSubzones && changed.Count()) Map.Recalc_Cells_In_List(changed);
#endif
	}
}


static inline Coord Ground_Fire_Offset(Point2D const & point)
{
	Coord offset;
	static_cast<TPoint2D<int> &>(offset) = point;
	offset.Z = 0;
	return(offset);
}

// FUNCTION: GAMEMD 0x00453840
Coord BuildingClass::Fire_Coord(int which, Point3D base) const
{
	if (Class->CanBeOccupied && GetOccupantCount() > 0) {
		Coord pt = Ground_Fire_Offset(TacticalMap->Pixel_To_Lepton(Class->Occupant_Muzzle(FiringOccupantIndex)));
		return(pt + Render_Coord());
	}
	if (Class->PrimaryFirePixelOffset != Point2D(0xFFFF, 0xFFFF)) {
		if (Class->PrimaryFireDualOffset) {
			Coord pt = Ground_Fire_Offset(TacticalMap->Pixel_To_Lepton(Class->PrimaryFirePixelOffset));
			return(BASECLASS::Fire_Coord(which, Point3D(0, 0, 0)) + pt);
		}
		Coord pt = Ground_Fire_Offset(TacticalMap->Pixel_To_Lepton(Class->PrimaryFirePixelOffset));
		return(pt + Render_Coord());
	}
	if (Class->IsBarrelAnimAVoxel) {
		return(Voxel_Fire_Coord(which, true));
	}

	Coord coord = BASECLASS::Fire_Coord(which, Point3D(0, 0, 0));
	if (Class->IsTurretAnimAVoxel) {
		Point2D pt(Class->AnimData[BANIM_TURRET].Location.X, Class->AnimData[BANIM_TURRET].Location.Y);
		coord += TacticalMap->Pixel_To_Lepton(pt);
	}
	return(coord);
}


// FUNCTION: GAMEMD 0x00453A70
Coord BuildingClass::Turret_Coord(int which) const
{
	if (!Class->CanBeOccupied || GetOccupantCount() <= 0) {
		if (Class->PrimaryFirePixelOffset != Point2D(0xFFFF, 0xFFFF)) {
			Coord pt(TacticalMap->Pixel_To_Lepton(Class->PrimaryFirePixelOffset), 0);
			return(Render_Coord() + pt);
		}
	} else {
		Coord pt(TacticalMap->Pixel_To_Lepton(Class->Occupant_Muzzle(FiringOccupantIndex)), 0);
		return(pt + Render_Coord());
	}
	if (Class->IsBarrelAnimAVoxel) {
		return(Voxel_Fire_Coord(which, false));
	}

	Coord coord = BASECLASS::Turret_Coord(which);
	if (Class->IsTurretAnimAVoxel) {
		Point2D pt(Class->AnimData[BANIM_TURRET].Location.X, Class->AnimData[BANIM_TURRET].Location.Y);
		coord += TacticalMap->Pixel_To_Lepton(pt);
	}
	return(coord);
}


// FUNCTION: GAMEMD 0x00453BF0
Coord BuildingClass::Voxel_Fire_Coord(int which, bool just_fired) const
{
	WeaponTypeClass *weapon = Get_Class_Weapon_Data(which)->Weapon;
	int burst;
	if (just_fired) {
		if (BurstIndex == 0) {
			burst = weapon->Burst - 1;
		} else {
			burst = BurstIndex - 1;
		}
	} else {
		burst = BurstIndex;
	}

	int yoffset;
	if (burst == 0) {
		yoffset = +Class->VoxelBarrelOffsetToBarrelEnd.Y;
	}
	else if (burst == 1) {
		yoffset = -Class->VoxelBarrelOffsetToBarrelEnd.Y;
	} else {
		yoffset = 0;
	}
	Vector3 vec(Class->VoxelBarrelOffsetToBarrelEnd.X, yoffset, Class->VoxelBarrelOffsetToBarrelEnd.Z);

	Vector3 v = Get_Barrel_Matrix() * vec;

	Coord coord = Coord(v.X, -v.Y, v.Z);

	coord = Render_Coord() + coord;

	Point2D lpt(Class->AnimData[BANIM_TURRET].Location.X, Class->AnimData[BANIM_TURRET].Location.Y);
	coord += TacticalMap->Pixel_To_Lepton(lpt);

	return(coord);
}

// FUNCTION: GAMEMD 0x00453D60
void BuildingClass::Set_Occupy_Bit(Coord const & coord)
{
	Map[coord.As_Cell()].Flag.Occupy.Building = true;
}

// FUNCTION: GAMEMD 0x00453DC0
void BuildingClass::Clear_Occupy_Bit(Coord const & coord)
{
	Map[coord.As_Cell()].Flag.Occupy.Building = false;
}

// FUNCTION: GAMEMD 0x00453E20
HRESULT STDMETHODCALLTYPE BuildingClass::Load(IStream * stream)
{
#if defined(YR_X64_DX11)
	YR::ECS::InvalidateBuildingView();
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::UpgradeWork::Forget(*this);
	if (Class && !ObjectLinks::Unresolved(this)) {
		// A failed image never reaches the normal tactical detach. Only an
		// existing destination could have been added to this frame's view.
		if (TacticalMap) TacticalMap->Detach(this, true);
		Retire_Building_Links(*this);
		Retire_Building_Placement(*this);
	}
	Overpowerers.Clear();
	Occupants.Clear();
	HRESULT result = NativeSave::LoadTechnoImage(*this, stream, RTTI_BUILDINGTYPE);
	if (FAILED(result)) {
		Factory = nullptr;
		IndependentFactory = nullptr;
		IndependentInfantry = nullptr;
		IndependentAircraft = nullptr;
		LightSource = nullptr;
		return result;
	}
#else
	TargetTracker.Remove_Index(Fetch_ID());
	HRESULT result = BASECLASS::Load(stream);
#endif
	if (SUCCEEDED(result)) {
		int index;
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		int count;
		HRESULT hr;
		new (this) BuildingClass(NoInitClass());
		TargetTracker.Add_Index(Fetch_ID(), this);
		Swizzle_Pointer(&Class);
#endif
		Swizzle_Pointer(&Factory);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Swizzle_Pointer(&YR_RAW_LINK(SecondaryRally));
		Swizzle_Pointer(&IndependentFactory);
		Swizzle_Pointer(&IndependentInfantry);
		Swizzle_Pointer(&IndependentAircraft);
#endif
		Swizzle_Pointer(&YR_RAW_LINK(WhomToRepay));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Swizzle_Pointer(&Stock.Space.Prev);
		Swizzle_Pointer(&Stock.Space.Next);
		Swizzle_Pointer(&Stock.Supply.Prev);
		Swizzle_Pointer(&Stock.Supply.Next);
#endif
		Swizzle_Pointer(&YR_RAW_LINK(AnimToTrack));
		Swizzle_Pointer(&YR_RAW_LINK(PsiWarnAnim));
		Swizzle_Pointer(&YR_RAW_LINK(BuildingLight));
		Audio7.Init();
		Audio8.Init();
		Swizzle_Pointer(&SecretProduction);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Swizzle_Pointer(&YR_RAW_LINK(PrismSupportTarget));
		Swizzle_Pointer(&Prism.Root);
		Swizzle_Pointer(&Prism.First);
		Swizzle_Pointer(&Prism.Prev);
		Swizzle_Pointer(&Prism.Next);
#else

		hr = stream->Read(&count, sizeof(count), NULL);
		if (FAILED(hr)) {
			return(hr);
		}

		for (index = 0; index < count; index++) {
			InfantryClass * obj;
			hr = stream->Read(&obj, sizeof(obj), NULL);
			if (FAILED(hr)) {
				return(hr);
			}
			Overpowerers.Add(obj);
		}

		for (index = 0; index < count; index++) {
			Swizzle_Pointer(YR_LOAD_SLOT(Overpowerers, index));
		}

		hr = stream->Read(&count, sizeof(count), NULL);
		if (FAILED(hr)) {
			return(hr);
		}

		for (index = 0; index < count; index++) {
			InfantryClass * obj;
			hr = stream->Read(&obj, sizeof(obj), NULL);
			if (FAILED(hr)) {
				return(hr);
			}
			Occupants.Add(obj);
		}

		for (index = 0; index < count; index++) {
			Swizzle_Pointer(YR_LOAD_SLOT(Occupants, index));
		}
#endif

		for (index = 0; index < BANIM_COUNT; index++) {
			Swizzle_Pointer(&YR_RAW_LINK(Anims)[index]);
		}

		for (index = 0; index < ARRAY_SIZE(Upgrades); index++) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Empty slots need no fixup. Every saved ID must resolve to a
			// building type before any requests are published.
			result = NativeSave::RequestReference(Upgrades[index], RTTI_BUILDINGTYPE);
			if (FAILED(result)) return result;
#else
			Swizzle_Pointer(&Upgrades[index]);
#endif
		}

		for (index = 0; index < ARRAY_SIZE(YR_RAW_LINK(DamageFireAnims)); index++) {
			Swizzle_Pointer(&YR_RAW_LINK(DamageFireAnims)[index]);
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Swizzle_Pointer(&LightSource);
		if (unsigned(UpgradeLevel) > ARRAY_SIZE(Upgrades)) return Swizzler.Fail(STG_E_INVALIDHEADER);
		if (PlacementForm< -1 || PlacementForm>=BuildingTypes.Count()) return Swizzler.Fail(STG_E_INVALIDHEADER);
		if (!PluginOrder.Valid() || PluginOrder.type>=BuildingTypes.Count()) return Swizzler.Fail(STG_E_INVALIDHEADER);
		if (SiegeHit< -1 || SiegeReview< -1) return Swizzler.Fail(STG_E_INVALIDHEADER);
		if (ConstructionFacing < -1 || ConstructionFacing>255 || !GameExtensions::RuleViews::ValidPresentation(PresentationState) ||
			ContestDelay<0 || unsigned(PaveRetry)>30 || AutoSellCountdown < -1 || AutoSellSpyCount < -1 || TransferCredit < 0 ||
			(TransferCredit && unsigned(TransferReceiver) >= 32) ||
			DrainWeaponName[sizeof(DrainWeaponName)-1]) return Swizzler.Fail(STG_E_INVALIDHEADER);
		if (FAILED(result = Load_Reference_Vector(stream, Overpowerers.data, true)) ||
			FAILED(result = Load_Reference_Vector(stream, Occupants.data, true)) ||
			FAILED(result = GameExtensions::Units::LoadHub(*this,stream)) ||
			FAILED(result = GameExtensions::UpgradeWork::LoadBatch(*this,stream))) {
			Overpowerers.Clear();
			Occupants.Clear();
			return Swizzler.Fail(result);
		}
		return NativeSave::RegisterLoadedTechno(*this);
#else
        LightSource = NULL;
#endif
    }
    return(result);
}

// FUNCTION: GAMEMD 0x00454190
HRESULT STDMETHODCALLTYPE BuildingClass::Save(IStream * stream, BOOL cleardirty)
{
	HRESULT result = BASECLASS::Save(stream, cleardirty);
	if (SUCCEEDED(result)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (FAILED(result = Save_Reference_Vector(stream, Overpowerers))) return result;
		if (FAILED(result = Save_Reference_Vector(stream, Occupants))) return result;
		if (FAILED(result = GameExtensions::Units::SaveHub(*this,stream))) return result;
		return GameExtensions::UpgradeWork::SaveBatch(*this,stream);
#else
		int index;
		HRESULT hr;
		int count = Overpowerers.Count();

		hr = stream->Write(&count, sizeof(count), NULL);
		if (FAILED(hr)) {
			return(hr);
		}

		for (index = 0; index < count; index++) {
			hr = stream->Write(&Overpowerers[index], sizeof(Overpowerers[index]), NULL);
			if (FAILED(hr)) {
				return(hr);
			}
		}

		count = Occupants.Count();

		hr = stream->Write(&count, sizeof(count), NULL);
		if (FAILED(hr)) {
			return(hr);
		}

		for (index = 0; index < count; index++) {
			hr = stream->Write(&Occupants[index], sizeof(Occupants[index]), NULL);
			if (FAILED(hr)) {
				return(hr);
			}
		}
#endif
	}
	return(result);
}

// FUNCTION: GAMEMD 0x00454250
bool BuildingClass::Ready_To_Next_Mission(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// SAM aiming and an idle turret can both lack an animation boundary.
	if (MissionQueue == MISSION_UNLOAD && (CurrentMission == MISSION_ATTACK ||
		CurrentMission == MISSION_GUARD) && FactoryDefense::Armed(*this)) return true;
#endif
	if (IsReadyToCommence) {
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00454260
void BuildingClass::Compute_CRC(CRCEngine & crc) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(BeforeRaid);
    if (SecondaryRally) {
        const TargetClass point(SecondaryRally);
        crc(point.ID); crc(int(point.RTTI));
    }
	if (PlacementForm>=0) crc(PlacementForm);
	if (PluginOrder.type>=0 || PluginOrder.delay>=0 || PluginOrder.cursor) {
		crc(PluginOrder.type); crc(PluginOrder.owner); crc(PluginOrder.cost); crc(PluginOrder.paid);
		crc(PluginOrder.frames); crc(PluginOrder.elapsed); crc(PluginOrder.delay); crc(PluginOrder.cursor);
		crc(int(PluginOrder.approved)); crc(int(PluginOrder.approved>>32));
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(ConstructionFacing);
	crc(PulseIndex); crc(LastSuperWeaponIndex); crc(BatteryOnline); crc(BatteryOverpower);
	if (PulseIndex >= 0) crc(&PulseTarget, sizeof(Cell));
	if (LastSuperWeaponIndex >= 0) crc(&MissileTarget, sizeof(Cell));
#endif
	if (PaveRetry) crc(PaveRetry);
	crc(DeliveryNoBase);
#endif
	BASECLASS::Compute_CRC(crc);
	crc((int)CountDown);
	crc((int)CashProductionTimer);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    crc(static_cast<int>(AITemporaryWave));crc(static_cast<int>(AITemporaryWave>>32));
    crc(AITemporaryOwner);crc(AITemporaryThreat);crc(AITemporarySale);
	crc(Cash.Next);
	crc(Cash.Due[0]); crc(Cash.Due[1]); crc(Cash.Due[2]);
	crc(Stock.Registered);
	crc(Stock.Space.Next ? Stock.Space.Next->ID : 0);
	crc(Stock.Supply.Next ? Stock.Supply.Next->ID : 0);
	crc(Storage.Get_Amount(0)); crc(Storage.Get_Amount(1));
	crc(Storage.Get_Amount(2)); crc(Storage.Get_Amount(3));
#endif
	crc(BState);
	crc(QueueBState);
	crc(WhoLastHurtMe);
	if (WhomToRepay != NULL) {
		crc(WhomToRepay->Fetch_ID());
	}
	crc(LastStrength);
	if (AnimToTrack != NULL) {
		crc(AnimToTrack->Fetch_ID());
	}
	crc((int)PlacementDelay);
	crc(TurretIndex);
	crc(LaserFenceFrame);
	crc(FirestormWallFrame);
	crc(IsOn);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(RestorePowerAfterTemporal);
#endif
	crc(IsPoweredOn);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(SensorActive); crc(DisguiseDetectorActive);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(SupportingPrisms);
	crc(PrismStage);
	crc(PrismSupportTarget != NULL ? PrismSupportTarget->Fetch_ID() : -1);
	if (Prism.Root) {
		crc(Prism.Root->Fetch_ID());
		crc(int(Prism.Start)); crc(int(Prism.Wait)); crc(Prism.Depth); crc(Prism.Charging);
		crc(Prism.Modifier); crc(&Prism.Damage, sizeof(Prism.Damage));
		crc(DelayBeforeFiring);
	}
#endif
	crc(IsToRebuild);
	crc(IsToRepair);
	crc(IsAllowedToSell);
	crc(IsReadyToCommence);
	crc(IsRepairing);
	crc(IsWrenchVisible);
	crc(IsGoingToBlow);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(int(RadarViewers)); crc(BoonPicked);
	crc(SecretProduction ? int(SecretProduction->Fetch_RTTI()) : -1);
	crc(SecretProduction ? SecretProduction->Fetch_Heap_ID() : -1);
#endif
	crc(IsSurvivorless);
	crc(IsCharging);
	crc(IsCharged);
	crc(IsCaptured);
	crc(ActuallyPlacedOnMap);
	crc(HasEngineer);
	crc(HasOpened);
	crc(IsDamagedAnims);
	crc(Brightness);
	crc(UpgradeLevel);
}

// FUNCTION: GAMEMD 0x004544A0
VisualType BuildingClass::Visual_Character(bool raw, HouseClass const * house) const
{
	if (TranslucencyLevel != 0) {
		if (TranslucencyLevel > 10) {
			if (raw) {
				if (house != NULL) {
					if (Map[PositionCoord.As_Cell()].Is_Sensed(house->HeapID)) {
						return(VISUAL_SHADOWY);
					}
				}
			} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (YR::View::SharesCloak(*this) || !MainWindow || Is_Sensed_By_Player()) {
#else
				if (IsOwnedByPlayer || Is_Sensed_By_Player() || !MainWindow || (Session.Type != GAME_NORMAL && House != NULL && PlayerPtr != NULL && PlayerPtr->Is_Ally(House) && House->Is_Ally(PlayerPtr))) {
#endif
					return(VISUAL_SHADOWY);
				}
			}
			return(VISUAL_HIDDEN);
		}

		if (TranslucencyLevel > 5) {
			return(VISUAL_DARKEN);
		}

		return(VISUAL_INDISTINCT);
	}

	return(BASECLASS::Visual_Character(raw, house));
}

// FUNCTION: GAMEMD 0x004545D0
void BuildingClass::FUN_004545D0(void)
{
	End_Anim(BANIM_SUPER_LOW_POWER);
	for (int i = 0; i < BANIM_COUNT; i++) {
		if (ActiveProductionArt(*this,i).Powered) {
			if (Anims[i] != NULL) {
				Anims[i]->Enable();
			}
		} else if (ActiveProductionArt(*this,i).PoweredLight) {
			if (Anims[i] == NULL && ActuallyPlacedOnMap) {
				if (!Class->IsAnimDelayedFire || i != BANIM_SPECIAL_ONE) {
					Replay_Anim(this, (BAnimType)i, HealthRatio <= Rule->ConditionYellow);
				}
			}
		} else if (ActiveProductionArt(*this,i).PoweredEffect) {
			if (AnimStates[i]) {
				AnimStates[i] = false;
				Replay_Anim(this, (BAnimType)i, HealthRatio <= Rule->ConditionYellow);
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00454730
void BuildingClass::FUN_00454730(void)
{
	End_Anim(BANIM_LOW_POWER);
	for (int i = 0; i < BANIM_COUNT; i++) {
		if (ActiveProductionArt(*this,i).PoweredSpecial) {
			Replay_Anim(this, (BAnimType)i, HealthRatio <= Rule->ConditionYellow);
		}
	}
}

// FUNCTION: GAMEMD 0x004547C0
void BuildingClass::FUN_004547C0(void)
{
	for (int i = 0; i < BANIM_COUNT; i++) {
		if (ActiveProductionArt(*this,i).Powered) {
			if (Anims[i] != NULL) {
				Anims[i]->Disable();
			}
		} else if (ActiveProductionArt(*this,i).PoweredLight) {
			if (Anims[i] != NULL) {
				End_Anim((BAnimType)i);
				if (i == BANIM_SPECIAL_ONE) {
					if (Class->IsAnimDelayedFire && Class->AnimData[BANIM_ACTIVE_ONE].Powered) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (!Can_Restore_Active_Anim(*this)) continue;
#endif
						Replay_Anim(this, BANIM_ACTIVE_ONE, HealthRatio <= Rule->ConditionYellow);
					}
				}
			}
		} else if (ActiveProductionArt(*this,i).PoweredEffect) {
			if (Anims[i] != NULL) {
				AnimStates[i] = true;
				End_Anim((BAnimType)i);
				if (i == BANIM_SUPER_THREE) {
					Replay_Anim(this, BANIM_SUPER_LOW_POWER, HealthRatio <= Rule->ConditionYellow);
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00454930
void BuildingClass::FUN_00454930(void)
{
	Replay_Anim(this, BANIM_LOW_POWER, HealthRatio <= Rule->ConditionYellow);
	for (int i = 0; i < BANIM_COUNT; i++) {
		if (ActiveProductionArt(*this,i).PoweredSpecial) {
			End_Anim((BAnimType)i);
		}
	}
}

// FUNCTION: GAMEMD 0x004549B0
void BuildingClass::FUN_004549B0(void)
{
	if (IsPowerOnline()) {
		if (Class->PowersUnit != NULL && !RegisteredAsPoweredUnitSource) {
			RegisteredAsPoweredUnitSource = true;
			House->FUN_0050E010(Class->PowersUnit);
		}

		if (Class->IsCloakGenerator && CloakGeneratorState <= 0 && CurrentCloakRadius != Class->CloakRadiusInCells) {
			CloakGeneratorState = 1;
			if (CurrentCloakRadius == Class->CloakRadiusInCells) {
				CurrentCloakRadius = 0;
			}
			IsToDisplay = true;
		}

		if (Class->GapGenerator && !GeneratingGap) {
			CreateGap();
		}

		if (Class->IsPowered && Class->Drain > 0) {
			FUN_004545D0();
		}

		if (Class->PoweredSpecial) {
			FUN_00454730();
		}
	} else {
		if (Class->PowersUnit != NULL && RegisteredAsPoweredUnitSource) {
			RegisteredAsPoweredUnitSource = false;
			House->LostPoweredCenter(Class->PowersUnit);
		}

		if (CaptureManager != NULL) {
			CaptureManager->FreeAll();
		}

		if (LocomotorTarget != NULL) {
			ReleaseLocomotor(true);
		}

		if (Class->IsCloakGenerator && CloakGeneratorState >= 0 && CurrentCloakRadius != 0) {
			CloakGeneratorState = -1;
			IsToDisplay = true;
		}

		if (Class->GapGenerator && GeneratingGap) {
			DestroyGap();
			if (GapSuperCharged) {
				GapSuperCharged = false;
				HasExtraPowerDrain = false;
				House->RecalcPower = true;
				GapRadius = Class->GapRadiusInCells;
				CreateGap();
			}
		}

		if (Class->IsPowered && Class->Drain > 0) {
			FUN_004547C0();
		}

		if (Class->PoweredSpecial) {
			HouseClass * house = House;
			if ((int)house->PowerBlackoutTimer != 0 || house->IsBeingDrained) {
				FUN_00454930();
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00454CE0
void __fastcall Adjust_House_Power(HouseClass * house)
{
}

// FUNCTION: GAMEMD 0x00454CF0
void BuildingClass::Enable_Cloak_Generator(void)
{
	if (Class->IsCloakGenerator) {
		CloakGeneratorState = 1;
		if (CurrentCloakRadius == Class->CloakRadiusInCells) {
			CurrentCloakRadius = 0;
		}
		IsToDisplay = true;
	}
}

// FUNCTION: GAMEMD 0x00454D30
void BuildingClass::Disable_Cloak_Generator(void)
{
	if (Class->IsCloakGenerator) {
		CloakGeneratorState = -1;
		if (CurrentCloakRadius == 0) {
			CurrentCloakRadius = Class->CloakRadiusInCells;
		}
		IsToDisplay = true;
	}
}

// FUNCTION: GAMEMD 0x00454D70
void __fastcall Cloak_Cell_Occupiers(CellClass * cellptr)
{
	ObjectClass * occupier = cellptr->Cell_Occupier();
	while (occupier != NULL) {
		RTTIType rtti = occupier->RTTI;
		if (rtti == RTTI_UNIT || rtti == RTTI_INFANTRY || rtti == RTTI_AIRCRAFT) {
			((FootClass *)occupier)->Sensed();
		}
		occupier = occupier->Next;
	}
}

// FUNCTION: GAMEMD 0x00454DB0
void BuildingClass::Cloaking_AI(bool fast)
{
	if (Class == NULL) {
		return;
	}

	Cell center = Center_Coord().As_Cell();

	if (Cloak == CLOAKING) {
		if (TranslucencyLevel < 15) {
			TranslucencyLevel++;
			if (TranslucencyLevel == 1 || TranslucencyLevel == 6 || TranslucencyLevel == 11) {
				IsToDisplay = true;
			}
			Set_Anim_Translucency(TranslucencyLevel);
			if (TranslucencyLevel == 15) {
				Cloak = CLOAKED;
				if (ParticleSystems[2] != NULL) {
					delete ParticleSystems[2];
					ParticleSystems[2] = NULL;
				}
			}
		}
	}
	else if (Cloak == UNCLOAKING) {
		if (TranslucencyLevel >= 0) {
			if (TranslucencyLevel > 0) {
				TranslucencyLevel--;
			}
			if (TranslucencyLevel == 0 || TranslucencyLevel == 5 || TranslucencyLevel == 10) {
				IsToDisplay = true;
			}
			Set_Anim_Translucency(TranslucencyLevel);
			if (TranslucencyLevel == 0) {
				Cloak = UNCLOAKED;
				if (ParticleSystems[2] == NULL && Class->NaturalParticleLocation != COORD_NONE) {
					Coord coord = Coord(Class->NaturalParticleLocation);
					ParticleSystems[2] = new ParticleSystemClass(Class->NaturalParticleSystem, PositionCoord + coord, &Map[Get_Coord()], NULL, COORD_NONE, NULL);
				}
			}
		}
	}

	if (Cloak == CLOAKED && Should_Uncloak()) {
		Do_Uncloak();
	}

	if (Cloak == UNCLOAKED && Is_Ready_To_Cloak()) {
		Do_Cloak();
	}

	if (CloakGeneratorState != 0 && Class->IsCloakGenerator) {
		HousesType houseid = House->HeapID;
		BSurface * cloaking_surface = CloakingSurface;
		int width = cloaking_surface->Get_Width();
		int width_half = width / 2;

		if (CloakGeneratorState > 0) {
			if (CurrentCloakRadius == Class->CloakRadiusInCells) {
				CloakGeneratorState = 0;
			} else {
				CurrentCloakRadius++;
				cloaking_surface->Fill(0);
				cloaking_surface->Draw_Circle(Point2D(width_half, width_half), CurrentCloakRadius, cloaking_surface->Get_Rect(), 1);
				char * data = (char *)cloaking_surface->Lock();
				Cell origin = center - Cell(width_half, width_half);

				for (int y = 0; y < width; y++) {
					for (int x = 0; x < width; x++) {
						if (*data++ != 0) {
							Cell current = origin + Cell(x, y);
							CellClass * cellptr = &Map[current];
							if (!cellptr->Is_Cloaked(houseid)) {
								cellptr->Cloaked_By(houseid);
								Cloak_Cell_Occupiers(cellptr);
								BuildingClass * building = cellptr->Cell_Building();
								if (building != NULL && building->House->HeapID == houseid) {
									if (building->Center_Coord().As_Cell() == current) {
										CurrentCloakRadius--;
										return;
									}
								}
							}
						}
					}
				}
			}
		}
		else if (CurrentCloakRadius == 0) {
			CloakGeneratorState = 0;
		}
		else {
			CurrentCloakRadius--;
			cloaking_surface->Fill(2);
			cloaking_surface->Draw_Circle(Point2D(width_half, width_half), Class->CloakRadiusInCells, cloaking_surface->Get_Rect(), 0);
			if (CurrentCloakRadius != 0) {
				cloaking_surface->Draw_Circle(Point2D(width_half, width_half), CurrentCloakRadius, cloaking_surface->Get_Rect(), 1);
			}
			char * data = (char *)cloaking_surface->Lock();
			Cell origin = center - Cell(width_half, width_half);

			for (int y = 0; y < width; y++) {
				for (int x = 0; x < width; x++) {
					if (*data++ == 0) {
						Cell current = origin + Cell(x, y);
						CellClass * cellptr = &Map[current];
						if (cellptr->Is_Cloaked(houseid)) {
							cellptr->Uncloaked_By(houseid);
							Cloak_Cell_Occupiers(cellptr);
							BuildingClass * building = cellptr->Cell_Building();
							if (building != NULL && building->House->HeapID == houseid) {
								if (building->Center_Coord().As_Cell() == current && !fast) {
									CurrentCloakRadius++;
									return;
								}
							}
						}
					}
				}
			}

			if (CurrentCloakRadius == 0) {
				for (int i = 0; i < ::Buildings.Count(); i++) {
					BuildingClass * building = ::Buildings[i];
					if (building->IsActive && building != this && building->Class->IsCloakGenerator && building->IsPowerOnline()) {
						if (building->CloakGeneratorState == 0) {
							Cell diff = center - building->Center_Coord().As_Cell();
							int dy = diff.Y;
							int dx = diff.X;
							if (dy*dy + dx*dx < 4 * ((Class->CloakRadiusInCells + 2) * (Class->CloakRadiusInCells + 2))) {
								building->Enable_Cloak_Generator();
								if (building->CurrentCloakRadius != 0) {
									building->CurrentCloakRadius--;
								}
							}
						}
					}
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x004555D0
bool BuildingClass::IsPowerOnline(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!IsOn && ((Rule && Rule->TogglePowerAllowed) || !CanSustain(*this))) goto off;
#else
	if (!IsOn && Overpowerers.Count() < 2) goto off;
#endif
	if ((int)EMPLockRemaining > 0) goto off;
	if (Strength == 0) goto off;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!BatteryOnline && Class->IsPowered && Class->Drain > 0 && House->Power_Fraction() < 1.0 && !CanSustain(*this)) goto off;
	if (!BatteryOnline && Class->PoweredSpecial) {
#else
	if (Class->IsPowered && Class->Drain > 0 && House->Power_Fraction() < 1.0 && Overpowerers.Count() < 2) goto off;
	if (Class->PoweredSpecial) {
#endif
		HouseClass * house = House;
		if ((int)house->PowerBlackoutTimer != 0 || house->IsBeingDrained) goto off;
	}
	if (Class->NeedsEngineer && !HasEngineer) goto off;
	if (Get_Mission() == MISSION_CONSTRUCTION) goto off;
	if (Get_Mission() != MISSION_DECONSTRUCTION) return true;
off:
	return false;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void AresSensorCoverage(Cell center, int radius, HousesType house, bool add, bool disguise)
{
	// Delete_All_Objects retires the whole cell array. Earlier objects may
	// already be gone and no sensor state survives this pass.
	if (YR::Common::Engine::MapDisposal::Active() || unsigned(house) >= 24 || radius <= 0) return;
	const int extent = radius > MAP_CELL_W + MAP_CELL_H ? MAP_CELL_W + MAP_CELL_H : radius;
	const int x0 = MAX(0, center.X - extent + 1), x1 = MIN(int(MAP_CELL_W), center.X + extent);
	const int y0 = MAX(0, center.Y - extent + 1), y1 = MIN(int(MAP_CELL_H), center.Y + extent);
	for (int y = y0; y < y1; ++y) {
		const int dy = y - center.Y;
		const int width2 = extent * extent - dy * dy;
		for (int x = x0; x < x1; ++x) {
			const int dx = x - center.X;
			if (dx * dx >= width2) continue;
			const int index = y * MAP_CELL_W + x;
			auto *cell = index < Map.Array.Length() ? Map.Array[index] : nullptr;
			if (!cell) continue;
			if (disguise) {
				if (add) cell->Disguise_Sensed_By(house);
				else if (YR::Common::Coverage::Sensed(*cell, house, true)) cell->Disguise_Unsensed_By(house);
				continue;
			}
			const bool sensed = YR::Common::Coverage::Sensed(*cell, house);
			if (add) cell->Sensed_By(house);
			else if (sensed) cell->Unsensed_By(house);
			if (sensed == YR::Common::Coverage::Sensed(*cell, house)) continue;
			Cloak_Cell_Occupiers(cell);
			if (auto *building = cell->Cell_Building(); building && building->House != PlayerPtr)
				building->IsToDisplay = true;
		}
	}
}
#endif
// FUNCTION: GAMEMD 0x004556D0
void BuildingClass::SensorArrayDeactivate(Cell cell)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!SensorActive || !House) return;
	SensorActive = false;
	if (cell == CELL_NONE) cell = Center_Coord().As_Cell();
	AresSensorCoverage(cell, Class->SensorsSight, House->HeapID, false);
#else
	int radius = Class->CloakRadiusInCells;
	int dist = radius * radius;
	HousesType houseid = House->HeapID;
	if (cell == CELL_NONE) {
		cell = Center_Coord().As_Cell();
	}
	for (int y = -radius; y < radius; y++) {
		for (int x = -radius; x < radius; x++) {
			Cell newcell = Cell(cell.X + x, cell.Y + y);
			if (x * x + y * y < dist) {
				CellClass * cellptr = &Map[newcell];
				cellptr->Unsensed_By(houseid);
				Cloak_Cell_Occupiers(cellptr);
			}
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x00455820
void BuildingClass::DisguiseDetectorActivate(Cell cell)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DisguiseDetectorActive || !House || !IsPoweredOn || !IsPowerOnline() || Deactivated || IsInLimbo || IsBeingWarpedOut()) return;
	DisguiseDetectorActive = true;
	if (cell == CELL_NONE) cell = Center_Coord().As_Cell();
	AresSensorCoverage(cell, Class->DetectDisguiseRange, House->HeapID, true, true);
#else
	if (IsPowerOnline()) {
		int radius = Class->SensorsSight;
		int dist = radius * radius;
		HousesType houseid = House->HeapID;
		if (cell == CELL_NONE) {
			cell = Center_Coord().As_Cell();
		}
		for (int y = -radius; y < radius; y++) {
			for (int x = -radius; x < radius; x++) {
				Cell newcell = Cell(cell.X + x, cell.Y + y);
				if (x * x + y * y < dist) {
					CellClass * cellptr = &Map[newcell];
					cellptr->Sensed_By(houseid);
					Cloak_Cell_Occupiers(cellptr);
				}
			}
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x00455980
void BuildingClass::DisguiseDetectorDeactivate(Cell cell)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!DisguiseDetectorActive || !House) return;
	DisguiseDetectorActive = false;
	if (cell == CELL_NONE) cell = Center_Coord().As_Cell();
	AresSensorCoverage(cell, Class->DetectDisguiseRange, House->HeapID, false, true);
#else
	int radius = Class->DetectDisguiseRange;
	int dist = radius * radius;
	HousesType houseid = House->HeapID;
	if (cell == CELL_NONE) {
		cell = Center_Coord().As_Cell();
	}
	for (int y = -radius; y < radius; y++) {
		for (int x = -radius; x < radius; x++) {
			Cell newcell = Cell(cell.X + x, cell.Y + y);
			if (x * x + y * y < dist) {
				CellClass * cellptr = &Map[newcell];
				cellptr->Disguise_Unsensed_By(houseid);
			}
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x00455A80
void BuildingClass::SensorArrayActivate(Cell cell)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (SensorActive || !House || !IsPoweredOn || !IsPowerOnline() || Deactivated || IsInLimbo || IsBeingWarpedOut()) return;
	SensorActive = true;
	if (cell == CELL_NONE) cell = Center_Coord().As_Cell();
	AresSensorCoverage(cell, Class->SensorsSight, House->HeapID, true);
#else
	if (IsPowerOnline()) {
		int radius = Class->DetectDisguiseRange;
		int dist = radius * radius;
		HousesType houseid = House->HeapID;
		if (cell == CELL_NONE) {
			cell = Center_Coord().As_Cell();
		}
		for (int y = -radius; y < radius; y++) {
			for (int x = -radius; x < radius; x++) {
				Cell newcell = Cell(cell.X + x, cell.Y + y);
				if (x * x + y * y < dist) {
					CellClass * cellptr = &Map[newcell];
				cellptr->Disguise_Sensed_By(houseid);
				}
			}
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x00455B90
int BuildingClass::Get_Firestorm_Wall_Frame(void)
{
	unsigned frame = 0;
	CellClass * cellptr = &Map[Get_Coord()];
	for (int i = FACING_N; i < FACING_COUNT; i += FACING_90) {
		BuildingClass * building = cellptr->Adjacent_Cell((FacingType)i).Cell_Building();
		if (building != NULL && building->Class->IsFirestormWall) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (building->House != House) continue;
#endif
			if (!building->IsInLimbo && building->IsActive) {
				frame |= 1 << (i >> 1);
			}
		}
	}
	return(frame);
}

// FUNCTION: GAMEMD 0x00455C20
Rect BuildingClass::Get_Render_Rect(void)
{
	Coord render = Render_Coord();
	Point2D tac(TacticalMap->TacPixelX, TacticalMap->TacPixelY);
	Rect rect;

	if (render == LastRenderCoord && tac == LastRenderOffset) {
		rect = LastRenderRect;
	} else {
		Point2D pixel;
#if defined(YR_X64_DX11)
		YR::Display::ProjectObject(*this, render, pixel);
#else
		TacticalMap->Coord_To_Pixel(render, pixel);
#endif
		rect = Class->Get_Draw_Rect() + pixel;
		LastRenderCoord = render;
		LastRenderOffset = tac;
		LastRenderRect = rect;
	}

	return(rect);
}

// FUNCTION: GAMEMD 0x00455D50
void BuildingClass::Assign_Destination(AbstractClass * target, bool immediate)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (!target) SecondaryRally=nullptr;
#endif
	if (CurrentMission != MISSION_DECONSTRUCTION) {
		if (Is_Move_Override() || Class->IsConstructionYard) {
			ArchiveTarget = target;
		}
		BASECLASS::Assign_Destination(target, immediate);
	}
}

// FUNCTION: GAMEMD 0x00455DA0
bool BuildingClass::Is_Move_Override(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// The same predicate controls the cursor, cell orders and the rally line.
	if (GameExtensions::RuleViews::JustHasRallyPoint(Class)) return true;
	if (Class->ToBuild != RTTI_UNITTYPE && Class->ToBuild != RTTI_INFANTRYTYPE && !AresFactories::IsCloner(*Class) && !Class->IsCanUnitRepair) {
#else
	if (Class->ToBuild != RTTI_UNITTYPE && Class->ToBuild != RTTI_INFANTRYTYPE && !Class->Cloning && !Class->IsCanUnitRepair) {
#endif
		return(false);
	}
	return(true);
}

// FUNCTION: GAMEMD 0x00455DD0
BuildingClass * Find_Unit_Repair_Facility(HouseClass * house, TechnoClass * obj)
{
	BuildingClass * best_bld = NULL;
	int best_dist = 0x7FFFFFFF;

	static int max_dist = int(CELL_LEPTON_DIAG * 20.0);

	int count = house->UnitRepairStations.Count();
	for (int i = 0; i < count; i++) {
		BuildingClass * bld = house->UnitRepairStations[i];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        // A reader may defer on stale facts. Never radio an invalid roster entry.
        if (!bld || !bld->IsActive || bld->IsInLimbo || bld->Strength <= 0 ||
            bld->House != house || !bld->Class) continue;
#endif
		if (obj->Transmit_Message(RADIO_CAN_LOAD, bld) != RADIO_STATIC) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Filter before choosing the nearest station so a denied station
			// cannot mask another valid candidate in this native search.
			if (!GameExtensions::Battle::Advice::Actor(YR_B_ECON_STATION,*obj,bld)) continue;
#endif
			int dist = (bld->Get_Coord() - obj->Get_Coord()).Length();
			if (dist < best_dist && dist < max_dist) {
				best_bld = bld;
				best_dist = dist;
			}
		}
	}
	return(best_bld);
}

// FUNCTION: GAMEMD 0x00455F10
void BuildingClass::Reserve_Base_Area(bool skip_inner_cells)
{
	int spacing = Rule->AIBaseSpacing;
	int width = 2 * spacing + Class->Width();
	int height = 2 * spacing + Class->Height();

	unsigned owner = 1 << House->HeapID;
	Cell top_left = PositionCoord.As_Cell() - Cell(spacing, spacing);

	for (int x = top_left.X; x < top_left.X + width; x++) {
		for (int y = top_left.Y; y < top_left.Y + height; y++) {
			Map[Cell(x, y)].OccupiedBy |= owner;
		}
	}

	Rect & base_rect = House->Base.BaseAreaRect;
	if (base_rect.X == 0) {
		base_rect.X = top_left.X;
	}
	if (base_rect.Y == 0) {
		base_rect.Y = top_left.Y;
	}
	if (top_left.X < base_rect.X) {
		int old_x = base_rect.X;
		base_rect.X = top_left.X;
		base_rect.Width += old_x - top_left.X;
	}
	if (top_left.X + width > base_rect.Width + base_rect.X) {
		base_rect.Width = top_left.X - base_rect.X + width;
	}
	if (top_left.Y < base_rect.Y) {
		int old_y = base_rect.Y;
		base_rect.Y = top_left.Y;
		base_rect.Height += old_y - top_left.Y;
	}
	if (top_left.Y + height > base_rect.Height + base_rect.Y) {
		base_rect.Height = top_left.Y - base_rect.Y + height;
	}

	if (!skip_inner_cells) {
		for (int x = top_left.X - 1; x < top_left.X + width + 2; x++) {
			for (int y = top_left.Y - 1; y < top_left.Y + height + 2; y++) {
				Cell cell = Cell(x, y);
				int mask = Map[cell].Occupation_Mask(House->HeapID);
				if (mask == (1 << FACING_COUNT) - 1) {
					House->Base.InnerCells.Delete(cell);
				} else if (mask > 0) {
					if (House->Base.InnerCells.ID(cell) == -1) {
						House->Base.InnerCells.Add(cell);
					}
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x004561F0
void BuildingClass::Release_Base_Area(void)
{
	int spacing = Rule->AIBaseSpacing;
	int width = 2 * spacing + Class->Width();
	int height = 2 * spacing + Class->Height();

	unsigned owner = 1 << House->HeapID;
	Cell top_left = PositionCoord.As_Cell() - Cell(spacing, spacing);

	int x, y;

	for (x = top_left.X; x < top_left.X + width; x++) {
		for (y = top_left.Y; y < top_left.Y + height; y++) {
			Map[Cell(x, y)].OccupiedBy &= ~owner;
		}
	}

	for (x = top_left.X - spacing; x < top_left.X + width + spacing * 2; x++) {
		for (y = top_left.Y - spacing; y < top_left.Y + height + spacing * 2; y++) {
			BuildingClass * building = Map[Cell(x, y)].Cell_Building();
			if (building != NULL && building != this) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (building->Class->FactoryRules.ExtendsBase(
					(!building->Class->UndeploysInto || !building->Class->ResourceGatherer) && !building->IsStrange())) {
					building->Reserve_Base_Area(true);
				}
#else
				if (building->Class->UndeploysInto == NULL || !building->Class->ResourceGatherer) {
					if (!building->IsStrange()) {
						building->Reserve_Base_Area(true);
					}
				}
#endif
			}
		}
	}

	for (x = top_left.X - 1; x < top_left.X + width + 2; x++) {
		for (y = top_left.Y - 1; y < top_left.Y + height + 2; y++) {
			Cell cell = Cell(x, y);
			int mask = Map[cell].Occupation_Mask(House->HeapID);
			if (mask == (1 << FACING_COUNT) - 1) {
				House->Base.InnerCells.Delete(cell);
			} else if (mask > 0) {
				if (House->Base.InnerCells.ID(cell) == -1) {
					House->Base.InnerCells.Add(cell);
				}
			} else {
				House->Base.InnerCells.Delete(cell);
				Map[cell].OccupiedBy &= ~owner;
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00456580
void BuildingClass::Radar_Track(void)
{
	const FOUNDATION_LIST & list = Map.Get_Foundation(Class);
	for (int i = 0; i < list.Count(); i++) {
		Point2D pt = list[i] + RadarPos;
		Map.Radar_Track(this, pt);
	}
	IsRadarTracked = true;
}

// FUNCTION: GAMEMD 0x004565E0
void BuildingClass::Radar_Untrack(void)
{
	const FOUNDATION_LIST & list = Map.Get_Foundation(Class);
	for (int i = 0; i < list.Count(); i++) {
		Point2D pt = list[i] + RadarPos;
		Map.Radar_Untrack(this, pt);
	}
	IsRadarTracked = false;
}

// FUNCTION: GAMEMD 0x00456640
void BuildingClass::Plot_On_Radar(void) const
{
	const FOUNDATION_LIST & list = Map.Get_Foundation(Class);
	for (int i = 0; i < list.Count(); i++) {
		Point2D pt = list[i] + RadarPos;
		Map.Radar_Pixel(pt);
	}
}

// FUNCTION: GAMEMD 0x004566B0
int BuildingClass::GetRadialIndicatorRange(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->RadialIndicatorRadius >= 0) return Class->RadialIndicatorRadius;
	if (Class->IsSensorArray) return Class->SensorsSight;
	if (const int r=GameExtensions::RuleViews::RadialRange(Class); r>=0) return r;
#endif
	int range = 0;
	if (Class->PsychicDetectionRadius > 0) {
		range = Class->PsychicDetectionRadius;
	} else if (Class->GapGenerator) {
		range = GapSuperCharged ? Class->SuperGapRadiusInCells : Class->GapRadiusInCells;
	} else if (Class->IsSensorArray || Class->IsCloakGenerator) {
		range = Class->CloakRadiusInCells;
	} else {
		WeaponDataStruct const * weapon = TechnoClass::GetTurretWeapon();
		if (FUN_0070E240(weapon) && weapon->Weapon->Range > 0) {
			range = weapon->Weapon->Range / 256;
		}
	}
	return(range);
}

// FUNCTION: GAMEMD 0x00456750
void BuildingClass::Draw_Radial_Indicator(DWORD which)
{
#if defined(YR_X64_DX11)
	YR::Display::Draw_Building_Radial(*this, (which & 0xff) != 0);
#else
	int range = GetRadialIndicatorRange();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (range>0 && IsOn && House && GameExtensions::Battle::Ring(*this,House->Is_Player_Control())) {
#else
	if (range > 0 && IsOn && House->Is_Player_Control()) {
#endif
		if (Class->ConcentricRadialIndicator) {
			static RGBClass white(255, 255, 255);
			RGBClass color = House->RemapColorRGB;
			unsigned pulse = (timeGetTime() >> 1) & 0x3ff;
			if (!(pulse & 0x200)) {
				if (!(pulse & 0x100)) {
					color.Adjust(~pulse & 0xff, white);
				}
				DrawRadialIndicator(Center_Coord(), color, (float)range, false, false, false, true);
			}
			int radius = (int)(((double)range + 0.5) / fastmath::sqrt(2.0) * 60.0);
			unsigned size = (radius * pulse) >> 10;
			if (size > 32) {
				DrawRadialIndicator(Center_Coord(), House->RemapColorRGB, (float)size, false, false, true, true);
			}
		} else {
			DrawRadialIndicator(Center_Coord(), House->RemapColorRGB, (float)range, *(bool *)&which, true, false, true);
		}
	}
#endif
}

// SYNTHETIC: GAMEMD 0x00456970 SYMBOL
// _$E297


// The screen-space rasterizer has no dependency on a building, weapon,
// player, current camera, wall clock or global surface.
static void Paint_Radial_Pixels(Surface& dest, const Rect& clip, Point2D point, int radius,
	RGBClass color, bool draw_line, bool adjust_color, int tick)
{
	Rect bounds = Rect(point.X - radius, point.Y - radius / 2, radius * 2, radius);
	Rect clipped = Intersect(bounds, clip);
	if (clipped.Width > 0 && clipped.Height > 0) {
		RGBClass black;
		RGBClass ring = color;
		if (adjust_color) {
			ring.Adjust(50, black);
		}
		dest.Draw_Ellipse(point, radius, radius / 2, clip, DSurface::Build_Hicolor_Pixel(ring));
		dest.Draw_Ellipse(point, radius - 1, radius / 2 - 1, clip, DSurface::Build_Hicolor_Pixel(ring));

		if (draw_line) {
			static double intensities[4] = {0.05, 0.2, 0.4, 1.0};

			double radius_x = radius;
			double radius_y = radius / 2;

			for (int i = 0; i < 4; i++) {
				double angle = (double)(tick + i) * 0.005;
				angle = angle - (double)(int)(angle * 0.15915494309189535) * 6.283185307179586;
				Point2D end;

				if (fabs(angle - 1.5707963267948966) < 0.001) {
					end = point + Point2D(0, -radius_y);
				} else if (fabs(angle - 4.71238898038469) < 0.001) {
					end = point + Point2D(0, radius_y);
				} else {
					double slope = fastmath::tan(angle);
					double radius_y_sq = radius_y * radius_y;
					double radius_x_sq = radius_x * radius_x;
					double xdist = fastmath::sqrt(1.0 / (slope * slope / radius_y_sq + 1.0 / radius_x_sq));
					double ydist = fastmath::sqrt((1.0 - xdist * xdist / radius_x_sq) * radius_y_sq);
					double xoffset = angle > 1.5707963267948966 && angle < 4.71238898038469 ? -xdist : xdist;
					if (angle < 3.141592653589793) {
						ydist = -ydist;
					}
					end = point + Point2D(xoffset, ydist);
				}

				dest.Draw_Depth_Antialiased_Line(clip, point - clip.TopLeft, end - clip.TopLeft, color, -500, -500, 0, 1, 1, 1, (float)intensities[i]);
			}
		}
	}
}

#if defined(YR_X64_DX11)
namespace YR::Display {
RadialRaster::RadialRaster(const Coord& world)
	: dest(LogicalSurface), clip(TacticalRect), center{}, tick(::Frame)
{
	if (!TacticalMap || !dest) { dest = nullptr; return; }
	Point2D point;
	TacticalMap->Coord_To_Pixel(world, point);
	center = {point.X + clip.X, point.Y + clip.Y};
}

static void Paint_Radial(Surface& dest, const Rect& clip, const ECS::RadialRing& ring)
{
	Paint_Radial_Pixels(dest, clip, Point2D(ring.center.x, ring.center.y), ring.radius,
		RGBClass(ring.color.r, ring.color.g, ring.color.b), ring.sweep, ring.shade, ring.tick);
}

void RadialRaster::Draw(const RGBClass& color, float radius, bool sweep, bool shade, bool pixels, bool whole) const
{
	if (!dest || !(radius >= 0 && radius < float(INT_MAX))) return;
	if (whole) radius = float(int(radius));
	const double size = pixels ? radius : (double(radius) + 0.5) / fastmath::sqrt(2.0) * 60.0;
	if (size < 1.0 || size > INT_MAX / 2) return;
	Paint_Radial(*dest, clip, {center, int(size), tick,
		{color.Get_Red(), color.Get_Green(), color.Get_Blue()}, sweep, shade});
}
} // namespace YR::Display
#endif

// FUNCTION: GAMEMD 0x00456980
void __fastcall DrawRadialIndicator(Coord center, RGBClass color, float radius_in, bool draw_line, bool adjust_color, bool in_pixels, bool whole)
{
#if defined(YR_X64_DX11)
	YR::Display::RadialRaster(center).Draw(color, radius_in, draw_line, adjust_color, in_pixels, whole);
#else
	if (whole) {
		radius_in = (float)(int)radius_in;
	}
	int radius;
	if (in_pixels) {
		radius = (int)radius_in;
	} else {
		radius = (int)(((double)radius_in + 0.5) / fastmath::sqrt(2.0) * 60.0);
	}

	Point2D point;
	TacticalMap->Coord_To_Pixel(center, point);
	point += TacticalRect.TopLeft;

	Paint_Radial_Pixels(*LogicalSurface, TacticalRect, point, radius, color, draw_line, adjust_color, ::Frame);
#endif
}

// FUNCTION: GAMEMD 0x00456E00
void BuildingClass::Clicked_As_Target(int count)
{
	if (count) {
		IsToDisplay = true;
	}

	BASECLASS::Clicked_As_Target(count);

	Update_Anim_Appearance();
}

// FUNCTION: GAMEMD 0x00456F80
int BuildingClass::Apparent_Brightness(int brightness) const
{
	if ((Flashing.FlashCount & 2) == 2) {
		return(brightness > 1500 ? brightness - 500 : brightness + 500);
	}
	return(brightness);
}

// FUNCTION: GAMEMD 0x00456FB0
int BuildingClass::Tinted_Brightness(int cellbrightness)
{
	int brightness = Apparent_Brightness(cellbrightness);
	if (IsIronCurtained() || (Targeting_Airstrike() != NULL && Targeting_Airstrike()->Target == As_Building(this))) {
		brightness = GetEffectTintIntensity(brightness);
	}
	return(brightness);
}

// FUNCTION: GAMEMD 0x00457020
bool BuildingClass::Is_Radar_Visible(DetectedType & detected) const
{
	if (!Class->IsInvisible && !IsInLimbo) {
		if (House->Is_Player_Control()) {
			return(IsDiscoveredByPlayer ? true : false);
		}
		if (!Map.In_Local_Radar(Center_Coord().As_Cell(), true)) {
			return(false);
		}

		int height = Class->Height() * CELL_LEPTON_H - CELL_LEPTON;
		int width = Class->Width() * CELL_LEPTON_W - CELL_LEPTON;
		bool shrouded = Map.Is_Shrouded(PositionCoord) && Map.Is_Shrouded(PositionCoord + Coord(width, height)) && MainWindow;

		if (Cloak != CLOAKED && TranslucencyLevel != 15 && !IsFogged && !shrouded) {
			return(true);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!IsFogged && !shrouded && !Class->IsInvisibleInGame && YR::View::SharesCloak(*this))
			return true;
#endif
		if (!Is_Sensed_By_Player()) {
			return(false);
		}
		if (!PlayerPtr->Is_Ally(House) && !IsFogged && !shrouded) {
			detected = DETECTED_CLOAKED;
		}
		return(true);
	}
	return(false);
}


// FUNCTION: GAMEMD 0x004571E0
void BuildingClass::Infiltrate(HouseClass * house)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!House || !house || House == house || House->Is_Ally(house)) return;
	const auto refreshVeteranCameos = [house] {
		if (house != PlayerPtr && !house->Is_Player_Control()) return;
		// Sidebar chrome and production strips are cached separately. A
		// training change need not add or remove any buildable, so Recalc()
		// alone cannot invalidate the existing PCX/SHP product pictures.
		Map.SidebarClass::IsToRedraw = true;
		for (auto& strip : Map.Column) strip.IsToRedraw = true;
		Map.Flag_To_Redraw();
	};
    struct AchievementSpyScope {
        const BuildingTypeClass* type;HouseClass* actor;HouseClass* previous;int before;
        ~AchievementSpyScope() {GameExtensions::Control::EventInfiltrated(*type,*actor,previous,int64_t(actor->Available_Money())-before);}
    } achievementSpy{Class,house,House,house->Available_Money()};
	const auto spy=GameExtensions::Counters::Active(YR_CT_SPY) ?
		GameExtensions::Counters::Run(YR_CT_SPY,house,Class->Name(),nullptr,this,1.,House) : 0u;
	if (House->Class && _stricmp(House->Class->IniName,"Neutral") && GameExtensions::RulesActive()) {
		const auto* policy = GameExtensions::Units::Policy();
		if (policy && policy->infiltrated)
			policy->infiltrated(Class->Name(),Auto_Sell_Control(*House),&AutoSellSpyCount);
	}
	if (!GameExtensions::Battle::LayerInput(*this,this,nullptr,house)) return;
	if (Class->Requirements.CustomSpy) {
		const auto &effect = Class->Intelligence;
		const unsigned viewer = house->Spy_Mask();
		if (effect.ResetRadar) House->ReshroudMap();
		if (effect.RevealRadar && Class->IsRadar && viewer) {
			if (effect.KeepRadar) House->PermanentRadar |= viewer;
			else if (!(RadarViewers & viewer)) {
				RadarViewers |= viewer;
				++House->RadarSources[house->HeapID];
			}
			if (!(House->RadarSpied & viewer)) House->Update_Spied_Radar(house);
		}
		if (effect.RevealProduction) SpiedBy |= viewer;
		if (effect.Outage > 0) House->CreatePowerOutage(effect.Outage);
		if (effect.Amount > 0 || effect.Percentage > 0) {
			int cash = effect.StolenMoney(House->Available_Money());
			if (house->Credits > INT_MAX - cash) cash = INT_MAX - house->Credits;
			if (cash) {
				const unsigned before = House->CreditsSpent;
				House->Spend_Money(cash);
				const unsigned paid = House->CreditsSpent - before;
				house->Refund_Money(paid < unsigned(cash) ? int(paid) : cash);
			}
		}
		if (effect.ResetWeapons) {
			auto reset = [&](int id) {
				if (unsigned(id) < unsigned(House->SuperWeapon.Count()))
					if (auto *power = House->SuperWeapon[id]; power && power->IsPresent) power->Reset();
			};
			auto resetType = [&](BuildingTypeClass const *provider) {
				if (!provider) return;
				reset(provider->SuperWeapon);
				reset(provider->SuperWeapon2);
				for (int i = 0; i < provider->ExtraSupers.Count(); ++i) reset(provider->ExtraSupers[i]);
			};
			resetType(Class);
			for (int i = 0; i < UpgradeLevel && i < BUILDING_UPGRADE_MAX; ++i) resetType(Upgrades[i]);
		}
		if (unsigned(effect.Weapon) < unsigned(house->SuperWeapon.Count())) {
			auto *power = house->SuperWeapon[effect.Weapon];
			if (power && (!power->IsPresent || effect.PermanentWeapon)) {
				const bool granted = !power->IsPresent || power->IsOneTime;
				power->Grant(!effect.PermanentWeapon, house == PlayerPtr, false);
				if (power->IsPresent && effect.PermanentWeapon) {
					power->IsOneTime = false;
					power->SetOnHold(false);
					power->NeedsBuilding = false;
					if (granted) power->Reset();
				}
				if (power->IsPresent && house == PlayerPtr && AresSW::Visible(*power)) {
					Map.Add(RTTI_SPECIAL, effect.Weapon);
					Map.RepaintSidebar(SidebarClass::GetObjectTabIdx(RTTI_SPECIAL, effect.Weapon, false));
				}
			}
		}
		if (effect.Delay) {
			const int delay = effect.Delay > 0 ? effect.Delay : int(Rule->C4Delay * TICKS_PER_MINUTE);
			IsGoingToBlow = true;
			WhomToRepay = nullptr;
			CountDown = delay;
			Clicked_As_Target(delay / 2);
		}
		house->StolenTechs |= Class->Requirements.SpyTech;
		house->SpyVeterancy |= effect.Veteran;
		if (Class->Requirements.UndoReverse) AresRequirements::Undo(*House);
		house->Production_Status_Changed();
		if (effect.Veteran) refreshVeteranCameos();
		if (const auto* site=GameExtensions::RuleViews::SiteFor(Class)) {
			// Copy all inputs before any launch. Never read this building or
			// its borrowed policy after an effect has been committed.
			auto* const defender=House;
			const int defenseSlot=defender->HeapID,spySlot=house->HeapID,type=Class->HeapID;
			const int jam=site->jam,victim=site->victimWeapon,spyWeapon=site->infiltratorWeapon;
			const Cell cell=Center_Coord().As_Cell();
			YR_PlanItemV1 effects[3];
			unsigned count=0;
			if (jam>0) effects[count++]={1,defenseSlot,spySlot,type,jam,0,nullptr};
			if (victim>=0) effects[count++]={2,defenseSlot,spySlot,type,victim,0,nullptr};
			if (spyWeapon>=0) effects[count++]={3,defenseSlot,spySlot,type,spyWeapon,0,nullptr};
			if (!count) return;
			int order=GameExtensions::Pipeline::Order(GameExtensions::Pipeline::Get(),effects,count);
			if (!order) return;
			int duration=-1;
			if (jam>0) {
				const int left=House->RadarBlackoutTimer.Value();
				duration=GameExtensions::B2::Choose(YR_B2_RADAR_TIME,defenseSlot,type,
					left,jam,(std::max)(left,jam),0,INT_MAX);
			}
			const auto alive=[](HouseClass* side,int slot) {
				return unsigned(slot)<unsigned(Houses.Count()) && Houses[slot]==side;
			};
			const auto strike=[&](HouseClass* side,int slot,int id) {
				if (!alive(side,slot)) return;
				if (unsigned(id)>=unsigned(side->SuperWeapon.Count())) return;
				auto* sw=side->SuperWeapon[id];
				if (!sw || !sw->Class || sw->Firing) return;
				const auto timer=sw->Control;
				const bool ready=sw->Is_Ready();
				sw->SetReadiness(true);
				sw->Launch(cell,side==PlayerPtr);
				if (!alive(side,slot) || unsigned(id)>=unsigned(side->SuperWeapon.Count()) ||
					side->SuperWeapon[id]!=sw) return;
				sw->Reset();
				sw->Control=timer;
				sw->SetReadiness(ready);
			};
			if (order<0) {
				const bool spyFirst=victim>=0 && spyWeapon>=0 && GameExtensions::B2::Choose(
					YR_B2_SPY_FIRST,defenseSlot,spySlot,victim,spyWeapon,0);
				order=spyFirst ? 231 : 321;
			}
			for (;order;order/=10) {
				switch (order%10) {
				case 1:
					if (duration>=0 && alive(defender,defenseSlot) && duration!=defender->RadarBlackoutTimer.Value())
						defender->Create_Radar_Outage(duration);
					break;
				case 2: strike(defender,defenseSlot,victim); break;
				case 3: strike(house,spySlot,spyWeapon); break;
				}
			}
		}
		return;
	}
#endif
	bool announce = false;
	if (House != house) {
		if (House->Is_Player_Control() || house->Is_Player_Control()) {
			if (RadarEventClass::Create(RADAREVENT_BUILDING_INFILTRATED, PositionCell)) {
				announce = true;
			}
		}
		if (Class->IsRadar) {
			House->ReshroudMap();
			if (House->Is_Player_Control() && !House->SpySatActive && announce) {
				VoxClass::Play("EVA_RadarSabotaged", -1, -1);
			}
			if (house->Is_Player_Control() && !House->SpySatActive && announce) {
				VoxClass::Play("EVA_BuildingInfRadarSabotaged", -1, -1);
			}
		} else if (Class->Power > 0) {
			House->CreatePowerOutage(Rule->SpyPowerBlackout);
			if (House->Is_Player_Control() && announce) {
				VoxClass::Play("EVA_PowerSabotaged", -1, -1);
			} else if (house->Is_Player_Control() && announce) {
				VoxClass::Play("EVA_BuildingInfiltrated", -1, -1);
				VoxClass::Play("EVA_EnemyBasePoweredDown", -1, -1);
			}
		} else if (Rule->BuildTech.Is_In_List(Class)) {
			if (Class->AIBasePlanningSide == 0) {
				house->Side0TechInfiltrated = true;
			} else if (Class->AIBasePlanningSide == 1) {
				house->Side1TechInfiltrated = true;
			} else {
				house->Side2TechInfiltrated = true;
			}
			house->IsRecalcNeeded = true;
			if (House->Is_Player_Control() && announce) {
				VoxClass::Play("EVA_TechnologyStolen", -1, -1);
			}
			if (house->Is_Player_Control() && announce) {
				VoxClass::Play("EVA_BuildingInfiltrated", -1, -1);
				VoxClass::Play("EVA_NewTechnologyAcquired", -1, -1);
			}
		} else if (Class->SuperWeapon != SUPER_NONE) {
			House->SuperWeapon[Class->SuperWeapon]->Reset();
			if (House->Is_Player_Control() || (house->Is_Player_Control() && announce)) {
				VoxClass::Play("EVA_BuildingInfiltrated", -1, -1);
			}
		} else if (Class->Capacity > 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (spy&YR_CT_HANDLED) {
				Mark(MARK_CHANGE);
				return;
			}
#endif
			int stolen = (int)(House->Available_Money() * Rule->SpyMoneyStealPercent);
			House->Spend_Money(stolen);
			house->Refund_Money(stolen);
			if (House->Is_Player_Control() && announce) {
				VoxClass::Play("EVA_CashStolen", -1, -1);
			}
			if (house->Is_Player_Control() && announce) {
				VoxClass::Play("EVA_BuildingInfCashStolen", -1, -1);
			}
		} else if (Class->ToBuild == RTTI_UNITTYPE) {
			house->WarFactoryInfiltrated = true;
			house->IsRecalcNeeded = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			refreshVeteranCameos();
#else
			if (house->Is_Player_Control()) {
				Map.SidebarClass::IsToRedraw = true;
			}
#endif
			if (House->Is_Player_Control() && announce) {
				VoxClass::Play("EVA_TechnologyStolen", -1, -1);
			}
			if (house->Is_Player_Control() && announce) {
				VoxClass::Play("EVA_BuildingInfiltrated", -1, -1);
				VoxClass::Play("EVA_NewTechnologyAcquired", -1, -1);
			}
		} else if (Class->ToBuild == RTTI_INFANTRYTYPE) {
			house->BarracksInfiltrated = true;
			house->IsRecalcNeeded = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			refreshVeteranCameos();
#else
			if (house->Is_Player_Control()) {
				Map.SidebarClass::IsToRedraw = true;
			}
#endif
			if (House->Is_Player_Control() && announce) {
				VoxClass::Play("EVA_TechnologyStolen", -1, -1);
			}
			if (house->Is_Player_Control() && announce) {
				VoxClass::Play("EVA_BuildingInfiltrated", -1, -1);
				VoxClass::Play("EVA_NewTechnologyAcquired", -1, -1);
			}
		}
		Mark(MARK_CHANGE);
	}
}

// FUNCTION: GAMEMD 0x004575B0
void BuildingClass::Sell_All_Upgrades(void)
{
	char level = UpgradeLevel;
	while (level > 0) {
		int refund = Upgrades[level - 1]->GetRefund(House, true);
		House->Refund_Money(refund);
		Remove_Upgrade();
		House->RecalcPower = true;
		House->RecalcRadar = true;
		level = UpgradeLevel;
	}
	Sell_Back(true);
}

// FUNCTION: GAMEMD 0x00457620
bool BuildingClass::IsStrange(void) const
{
	return(Class->IsVehicle());
}

// FUNCTION: GAMEMD 0x00457630
int BuildingClass::FirstActiveSWIdx(void) const
{
	if (Class->SuperWeapon != SUPER_NONE) {
		BuildingTypeClass const * aux = SuperWeapons[Class->SuperWeapon]->Class->AuxBuilding;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (aux != NULL && !House->Has_Building_Prerequisite(aux->HeapID)) {
#else
		if (aux != NULL && House->ABQuantity.Value(aux->HeapID) == 0) {
#endif
			return(SUPER_NONE);
		}
	}
	return(Class->SuperWeapon);
}

// FUNCTION: GAMEMD 0x00457690
int BuildingClass::SecondActiveSWIdx(void) const
{
	if (Class->SuperWeapon2 != SUPER_NONE) {
		BuildingTypeClass const * aux = SuperWeapons[Class->SuperWeapon2]->Class->AuxBuilding;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (aux != NULL && !House->Has_Building_Prerequisite(aux->HeapID)) {
#else
		if (aux != NULL && House->ABQuantity.Value(aux->HeapID) == 0) {
#endif
			return(SUPER_NONE);
		}
	}
	return(Class->SuperWeapon2);
}

// FUNCTION: GAMEMD 0x004576F0
void BuildingClass::GotHijacked(void)
{
	for (int i = 0; i < Infantry.Count(); i++) {
		InfantryClass * infantry = Infantry[i];
		BuildingClass * building = Map[infantry->Destination_Coord()].Cell_Building();
		if (infantry->IsActive && building != NULL && building == this) {
			if (infantry->NavCom == NULL || infantry->NavCom == building) {
				infantry->Scatter(COORD_NONE, true, true);
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00457770
bool BuildingClass::Is_Ready_To_Cloak(void) const
{
	if (BASECLASS::Is_Ready_To_Cloak()) {
		Cell cell = PositionCell;
		int width = Class->Width();
		int height = Class->Height();
		for (int x = -1; x <= width; x++) {
			for (int y = -1; y <= height; y++) {
				TechnoClass * tech = Map[cell + Cell(x, y)].Cell_Techno();
				if (tech == (TechnoClass *)this) {
					tech = Map[cell + Cell(x, y)].Cell_Infantry();
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (tech && !House->Is_Ally(tech->House)) {
#else
				if (tech != NULL && tech->House != House) {
#endif
					if (tech->TClass->IsScanner) {
						return(false);
					}
				}
			}
		}
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x004578C0
bool BuildingClass::Should_Uncloak(void) const
{
	if (!BASECLASS::Should_Uncloak()) {
		Cell cell = PositionCell;
		int width = Class->Width();
		int height = Class->Height();
		for (int x = -1; x <= width; x++) {
			for (int y = -1; y <= height; y++) {
				TechnoClass * tech = Map[cell + Cell(x, y)].Cell_Techno();
				if (tech == (TechnoClass *)this) {
					tech = Map[cell + Cell(x, y)].Cell_Infantry();
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (tech && !House->Is_Ally(tech->House)) {
#else
				if (tech != NULL && tech->House != House) {
#endif
					if (tech->TClass->IsScanner) {
						return(true);
					}
				}
			}
		}
		return(false);
	}
	return(true);
}

// FUNCTION: GAMEMD 0x00457A10
bool BuildingClass::Should_Fog(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (IsFogged) return false;
#endif
	Cell cell = PositionCell;
	Cell const * occupy = Class->Occupy_List();
	while (*occupy != REFRESH_EOL) {
		if (!Map[*occupy + cell].IsFogged) {
			return(false);
		}
		occupy++;
	}
	return(true);
}

// FUNCTION: GAMEMD 0x00457AA0
void BuildingClass::Make_Fogged(DynamicVectorClass<FoggedObjectClass *> * fogged_objects, CellClass * cellptr, bool fade)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (IsFogged) return;
#endif
	Cell const * occupy = Class->Occupy_List();

	Unselect();
	FoggedObjectClass * fogged_object = new FoggedObjectClass(this, fade);

	Cell cell = PositionCell;
	while (*occupy != REFRESH_EOL) {
		CellClass * cptr = &Map[cell + *occupy];
		if (cellptr != NULL && cptr == cellptr) {
			fogged_objects->Add(fogged_object);
		} else {
			DynamicVectorClass<FoggedObjectClass *> * new_fogged_objects = cptr->FoggedObjects;
			if (new_fogged_objects != NULL) {
				new_fogged_objects->Add(fogged_object);
			} else {
				cptr->FoggedObjects = new DynamicVectorClass<FoggedObjectClass *>;
				cptr->FoggedObjects->Resize(1);
				cptr->FoggedObjects->Set_Growth_Step(1);
				cptr->FoggedObjects->Add(fogged_object);
			}
		}
		occupy++;
	}
}

// FUNCTION: GAMEMD 0x00457C90
int BuildingClass::IronCurtain(int duration, HouseClass * source, bool force_shield)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    GameExtensions::AchievementCombat::Curtain::Target(duration,force_shield);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (force_shield) {
		duration = Class->ShieldDuration(duration);
		if (!duration) return RESULT_NONE;
	}
#endif
	if (IsGoingToBlow) {
		IsGoingToBlow = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		DestructionSettled = BountyAwarded = false;
#endif
		CountDown = 0;
		WhomToRepay = NULL;
	}
	return(TechnoClass::IronCurtain(duration, source, force_shield));
}

// FUNCTION: GAMEMD 0x00457CE0
bool BuildingClass::CanBeOccupiedBy(InfantryClass * infantry) const
{
	if (infantry == NULL || !Class->CanBeOccupied) return(false);
	if (CurrentMission == MISSION_CONSTRUCTION || CurrentMission == MISSION_DECONSTRUCTION) return(false);
	if (!Map.In_Local_Radar(Center_Coord())) return(false);
	if (IsBeingWarpedOut()) return(false);

	if (infantry->Class->Occupier) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->Fort.Occupiers.Any() && !Class->Fort.Occupiers.ContainsType(*infantry->Class)) return false;
		if (Class->Fort.Raidable && GetOccupantCount()) {
			const auto* first = YR::Common::Relations::Occupant(*this, 0);
			if (!first || infantry->House != first->House) return false;
		}
		if (GetOccupantCount() >= Class->MaxNumberOccupants) return false;
		if (!Class->Fort.Raidable && !GameExtensions::Garrison::AllowsOccupier(*this,infantry->House)) return false;
#else
		if (House != infantry->House && !House->Class->IsMultiplayPassive) return(false);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Is_Red_HP() && Class->Level == -1) return(false);
#else
		if (GetOccupantCount() == Class->MaxNumberOccupants) return(false);
		if (Is_Red_HP()) return(false);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (infantry->IsMindControlled() && !GameExtensions::Units::KeepControl()) return false;
		if (infantry->SquadHead>=0 && !GameExtensions::Units::SquadFits(*infantry,*this,true)) return false;
#else
		if (infantry->IsMindControlled()) return(false);
#endif
	} else {
		if (!infantry->Class->Assaulter) return(false);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->Defence.AssaulterLevel < 0 ||
			Class->Defence.AssaulterLevel > infantry->Class->Defence.AssaulterLevel) return false;
#endif
		if (House->Is_Ally(infantry)) return(false);
		if (GetOccupantCount() == 0) return(false);
	}
	return(true);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// A player order is reversible. Destruction and forced evacuation keep
// their original failure policy in FUN_00457DE0.
void BuildingClass::Evacuate_Garrison(HouseClass * issuer)
{
	const int count = GetOccupantCount();
	if (!count) return;
	const Cell origin = Get_Cell();
	const int width = Class->Width(), height = Class->Height(false);
	for (int i = count - 1; i >= 0; --i) {
		auto * passenger = Occupants[i];
		// Campaign play can put several houses under the local player's
		// control, and the old withdrawal scope covered every one of them.
		if (issuer && passenger->House != issuer &&
			!(Session.Type == GAME_NORMAL && issuer->Is_Player_Control() &&
				passenger->House->Is_Player_Control())) continue;
		// Each passenger can have a different movement zone, and an earlier
		// success can fill the last infantry spot in the chosen cell.
		int x = 0, y = 0;
		if (!GameExtensions::Garrison::ExitCell(origin.X, origin.Y, width, height,
			[&](int cx, int cy) {
				const Cell at(cx, cy);
				return Map.In_Radar(at) && passenger->Can_Enter_Cell(&Map[at], FACING_NONE, -1, nullptr, true) == MOVE_OK;
			}, x, y)) continue;

		const Coord position = Map[Cell(x, y)].Center_Coord();
		++ScenarioInit;
		const bool released = passenger->Unlimbo(position, DIR_N);
		--ScenarioInit;
		if (!released) continue;

		Occupants.Delete_Index(i);
		if (passenger->CounterData) GameExtensions::Garrison::Mark(*passenger, 0, 0, 0);
		if (passenger->House->IsHuman) {
			passenger->ShouldGarrisonStructure = false;
			passenger->ShouldEnterOccupiable = false;
		}
		passenger->Assign_Target(nullptr);
		passenger->Scatter(Center_Coord(), true, true);
	}
	if (GetOccupantCount() == count) return;
	FiringOccupantIndex = 0;
	AresDefence::SyncRaid(*this);
	UpdateThreatInCell(Get_Cell_Ptr());
	Mark(MARK_CHANGE);
}
#endif


// FUNCTION: GAMEMD 0x00457DE0
void BuildingClass::FUN_00457DE0(bool hunt, bool force)
{
	FiringOccupantIndex = 0;
	int occupied = GetOccupantCount();
	if (occupied == 0) return;

	Coord coord = COORD_NONE;
	Cell exit_cell = CELL_NONE;
	int width = Class->Width();
	int height = Class->Height(false);
	bool found = false;

	Cell cell = Get_Cell();
	cell.X += width;
	cell.Y += height;
	InfantryClass * occupant = Occupants[0];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int exitX=0,exitY=0;
	found=GameExtensions::Garrison::ExitCell(Get_Cell().X,Get_Cell().Y,width,height,
		[&](int x,int y) { const Cell at(x,y); return Map.In_Radar(at) &&
			occupant->Can_Enter_Cell(&Map[at],FACING_NONE,-1,NULL,true)==MOVE_OK; },exitX,exitY);
	if (found) exit_cell=Cell(exitX,exitY);
	else if (force) exit_cell=Get_Cell()+Cell(width-1,height-1);
	else { KillOccupants(NULL); return; }
#else
	if (occupant->Can_Enter_Cell(&Map[cell], FACING_NONE, -1, NULL, true) == MOVE_OK) {
		found = true;
		exit_cell = cell;
	}
	while (!found) {
		if (cell.Y <= Get_Cell().Y - 1) break;
		cell.Y--;
		if (occupant->Can_Enter_Cell(&Map[cell], FACING_NONE, -1, NULL, true) == MOVE_OK) {
			found = true;
			exit_cell = cell;
		}
	}

	cell = Get_Cell();
	cell.X += width;
	cell.Y += height;
	while (!found) {
		if (cell.X <= Get_Cell().X - 1) break;
		cell.X--;
		if (occupant->Can_Enter_Cell(&Map[cell], FACING_NONE, -1, NULL, true) == MOVE_OK) {
			found = true;
			exit_cell = cell;
		}
	}

	cell = Get_Cell();
	cell.X--;
	cell.Y--;
	while (!found) {
		if (cell.X >= Get_Cell().X + width) break;
		cell.X++;
		if (occupant->Can_Enter_Cell(&Map[cell], FACING_NONE, -1, NULL, true) == MOVE_OK) {
			found = true;
			exit_cell = cell;
		}
	}

	cell = Get_Cell();
	cell.X--;
	cell.Y--;
	while (!found) {
		if (cell.Y >= Get_Cell().Y + height) {
			if (force) {
				exit_cell = Get_Cell() + Cell(width - 1, height - 1);
				break;
			}
			KillOccupants(NULL);
			return;
		}
		cell.Y++;
		if (occupant->Can_Enter_Cell(&Map[cell], FACING_NONE, -1, NULL, true) == MOVE_OK) {
			found = true;
			exit_cell = cell;
		}
	}

#endif
	CellClass * cellptr = &Map[exit_cell];
	coord = cellptr->Center_Coord();
	ScenarioInit++;
	int count = Occupants.Count();
	for (int index = count - 1; index >= 0; index--) {
		InfantryClass * infantry = Occupants[index];
		bool unlimboed = infantry->Unlimbo(coord, DIR_N);
		if (unlimboed) {
			HouseClass * house = infantry->House;
			if (house->IsHuman) {
				infantry->ShouldGarrisonStructure = false;
				infantry->ShouldEnterOccupiable = false;
			}
			infantry->Assign_Target(NULL);
			infantry->Scatter(Center_Coord(), true, true);
			if (hunt) {
				TeamClass * team = infantry->Team;
				if (team != NULL) {
					team->Remove(infantry, -1, false);
				}
				infantry->QueueMission(MISSION_HUNT, false);
			}
		} else {
			infantry->Delete_Me();
		}
	}
	ScenarioInit--;
	Occupants.Delete_All();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AresDefence::SyncRaid(*this);
#endif
	UpdateThreatInCell(Get_Cell_Ptr());
}

// FUNCTION: GAMEMD 0x004581F0
int BuildingClass::GetOccupantCount(void) const
{
	return(Occupants.Count());
}

// FUNCTION: GAMEMD 0x00458200
void BuildingClass::FUN_00458200(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->Fort.Raidable) {
		if (Class->Level == -1 && Is_Red_HP() && GetOccupantCount()) FUN_00457DE0(false, false);
		AresDefence::SyncRaid(*this);
		return;
	}
#endif
	if (Class->Level == -1) {
		if (Is_Red_HP()) {
			FUN_00457DE0(false, false);
		}
		HouseClass * civilian = NULL;
		int count = Houses.Count();
		SideType side = SideClass::From_Name("Civilian");
		for (int i = 0; i < count; i++) {
			if (Houses[i]->Class->Side == side) {
				civilian = Houses[i];
				break;
			}
		}
		if (GetOccupantCount() == 0 && House != civilian) {
			if (House->Is_Player_Control()) {
				VocClass::PlayGlobal(Rule->BuildingAbandonedSound, 1.0f, 0x2000);
				if (RadarEventClass::Create(RADAREVENT_GARRISON_ABANDONED, Get_Cell())) {
					VoxClass::Play("EVA_StructureAbandoned", -1, -1);
				}
			}
			FUN_00458330();
			Captured(civilian, false);
		}
		if (GetOccupantCount() > 0 && House == civilian) {
			FUN_00458330();
			Captured(Occupants[0]->House, false);
		}
	}
}

// FUNCTION: GAMEMD 0x00458330
void BuildingClass::FUN_00458330(void)
{
	if (Anims[BANIM_IDLE] != NULL) {
		Begin_Anim(BANIM_IDLE, HealthRatio <= Rule->ConditionYellow);
	}
	if (Anims[BANIM_ACTIVE_ONE] != NULL) {
		Begin_Anim(BANIM_ACTIVE_ONE, HealthRatio <= Rule->ConditionYellow);
	}
	if (Anims[BANIM_ACTIVE_TWO] != NULL) {
		Begin_Anim(BANIM_ACTIVE_TWO, HealthRatio <= Rule->ConditionYellow);
	}
	if (Anims[BANIM_ACTIVE_THREE] != NULL) {
		Begin_Anim(BANIM_ACTIVE_THREE, HealthRatio <= Rule->ConditionYellow);
	}
	if (Anims[BANIM_ACTIVE_FOUR] != NULL) {
		Begin_Anim(BANIM_ACTIVE_FOUR, HealthRatio <= Rule->ConditionYellow);
	}
}

// FUNCTION: GAMEMD 0x004585C0
void BuildingClass::KillOccupants(TechnoClass *killer)
{
	FiringOccupantIndex = 0;
	if (killer == NULL) {
		for (int index = Occupants.Count() - 1; index >= 0; --index) {
			Occupants[index]->Delete_Me();
		}
	} else {
		for (int index = Occupants.Count() - 1; index >= 0; --index) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			auto *slot = killer->Get_Class_Weapon_Data(0);
			if (slot && slot->Weapon && slot->Weapon->AssaultAnim && TacticalMap &&
				index < Class->MaxNumberOccupants) {
				const Coord coord=Coord(TacticalMap->Pixel_To_Lepton(Class->Occupant_Muzzle(index)),0)+Render_Coord();
				auto *anim = new AnimClass(slot->Weapon->AssaultAnim, coord, 0, 1, ShapeFlags_Type(0x600), 0, false);
				anim->ZAdjust = -200;
			}
			Occupants[index]->RegisterDestruction(killer);
#else
			Coord coord(TacticalMap->Pixel_To_Lepton(Class->MuzzleFlash[index]), 0);
			coord = coord + Render_Coord();
			AnimClass *anim = new AnimClass(killer->Get_Class_Weapon_Data(0)->Weapon->AssaultAnim, coord, 0, 1,
			                                ShapeFlags_Type(0x600), 0, false);
			anim->ZAdjust = -200;
			killer->RegisterDestruction(Occupants[index]);
#endif
			Occupants[index]->Delete_Me();
		}
	}
	int capacity = Occupants.Length();
	Occupants.Clear();
	Occupants.Resize(capacity, 0);
	UpdateThreatInCell(Get_Cell_Ptr());
}

// FUNCTION: GAMEMD 0x00458750
void BuildingClass::Produce_Cash(void)
{
	CashProductionTimer = Class->ProduceCashDelay;
	if (!House->Class->IsMultiplayPassive && IsPowerOnline()) {
		int amount = Class->ProduceCashAmount;
		if (amount > 0) {
			House->Refund_Money(amount);
		} else {
			House->Spend_Money(-amount);
		}
	}
}

// FUNCTION: GAMEMD 0x004587D0
bool BuildingClass::FUN_004587D0(ObjectTypeClass const * type)
{
	TechnoClass * object = (TechnoClass *)type->Create_One_Of(House);
	return(Exit_Object(object, CELL_NONE) ? true : false);
}

// FUNCTION: GAMEMD 0x00458810
Matrix3D BuildingClass::Get_Barrel_Matrix(void) const
{
	Matrix3D matrix;
	matrix.Make_Identity();

	matrix.Translate_X(Class->VoxelBarrelOffsetToBuildingPivotPoint.X);
	matrix.Translate_Y(Class->VoxelBarrelOffsetToBuildingPivotPoint.Y);
	matrix.Translate_Z(Class->VoxelBarrelOffsetToBuildingPivotPoint.Z);

	matrix.Rotate_Z(PrimaryFacing.Current().As_Radian32());

	matrix.Translate_X(Class->VoxelBarrelOffsetToRotatePivotPoint.X);
	matrix.Translate_Y(Class->VoxelBarrelOffsetToRotatePivotPoint.Y);
	matrix.Translate_Z(Class->VoxelBarrelOffsetToRotatePivotPoint.Z);

	matrix.Rotate_Y(-(BarrelPitch.Current().As_Radian32()));

	matrix.Translate_X(Class->VoxelBarrelOffsetToPitchPivotPoint.X);
	matrix.Translate_Y(Class->VoxelBarrelOffsetToPitchPivotPoint.Y);
	matrix.Translate_Z(Class->VoxelBarrelOffsetToPitchPivotPoint.Z);

	float scale = Class->VoxelBarrelScale;
	matrix.Scale_X(scale);
	matrix.Scale_Y(scale);
	matrix.Scale_Z(scale);

	return(matrix);
}

// FUNCTION: GAMEMD 0x004589C0
int BuildingClass::Storage_Level(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->Capacity <= 0) return 0;
	const int amount = (int)Storage.Get_Total_Amount();
	return int(4LL * amount / Class->Capacity);
#else
	if ((int)Storage.Get_Total_Amount() == 0) {
		return(0);
	}
	return((int)Storage.Get_Total_Amount() * 4 / Class->Capacity);
#endif
}

// FUNCTION: GAMEMD 0x00458A00
bool BuildingClass::FUN_00458A00(CellClass const * cell)
{
	if (cell->Cell_Building() != this) {
		return(false);
	}
	if (Class->NumberImpassableRows == -1) {
		return(true);
	}
	if (Class->Bunker && BunkerLinkedItem != NULL) {
		return(true);
	}
	int x = cell->CellID.X;
	int cx = Get_Cell().X;
	int rows = Class->NumberImpassableRows;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	switch (GameExtensions::RuleViews::RowDirection(Class)) {
		case 0: return cell->CellID.Y>=Get_Cell().Y+Class->Height()-rows;
		case 4: return cell->CellID.Y<Get_Cell().Y+rows;
		case 6: return x>=cx+Class->Width()-rows;
	}
#endif
	return(rows + cx > x ? true : false);
}

// FUNCTION: GAMEMD 0x00458A80
bool BuildingClass::ForceCreate(Coord & coord, unsigned direction)
{
	Cell const * offset = Occupy_List(false);
	Cell origin = coord.As_Cell();
	DynamicVectorClass<TechnoClass *> displaced;
	int a, b, c;

	while (*offset != REFRESH_EOL) {
		Cell cell = *offset++ + origin;
		CellClass * cellptr = &Map[cell];
		if (cellptr->Overlay != OVERLAY_NONE) {
			cellptr->Overlay = OVERLAY_NONE;
			cellptr->OverlayData = 0;
			cellptr->Rubble = NULL;
		}
		ObjectClass * object = cellptr->Cell_Occupier();
		while (object != NULL) {
			if (!(object->AbstractFlags & 1) || object->Fetch_RTTI() == RTTI_BUILDING) {
				for (a = displaced.Count() - 1; a >= 0; a--) {
					TechnoClass * techno = displaced[a];
					Coord loc = techno->PositionCoord;
					if (!techno->Unlimbo(loc, DIR_N)) {
						techno->Delete_Me();
					}
				}
				goto failed;
			}
			displaced.Add((TechnoClass *)object);
			object->Limbo();
			object = cellptr->Cell_Occupier();
		}
	}

	if (!Unlimbo(coord, (Dir256)direction)) {
		Delete_Me();
		for (b = displaced.Count() - 1; b >= 0; b--) {
			TechnoClass * techno = displaced[b];
			Coord loc = techno->PositionCoord;
			if (!techno->Unlimbo(loc, DIR_N)) {
				techno->Delete_Me();
			}
		}
failed:
		displaced.Clear();
		return(false);
	}

	for (c = displaced.Count() - 1; c >= 0; c--) {
		TechnoClass * techno = displaced[c];
		Cell where = techno->Get_Cell();
		Cell spot = Map.Nearby_Location(where, techno->Techno_Type_Class()->Speed);
		if (!techno->Unlimbo(Map[spot].Center_Coord(), DIR_N)) {
			techno->Delete_Me();
		}
	}
	return(true);
}

// FUNCTION: GAMEMD 0x00458DB0
bool BuildingClass::Is_Weapon_Equipped(void) const
{
	if (CanOccupyFire()) {
		return(true);
	}
	return(TechnoClass::Is_Weapon_Equipped());
}

// FUNCTION: GAMEMD 0x00458DD0
bool BuildingClass::CanOccupyFire(void) const
{
	return(Class->CanBeOccupied && Class->CanOccupyFire && GetOccupantCount() > 0);
}

// FUNCTION: GAMEMD 0x00458E00
int BuildingClass::GetOccupyRangeBonus(void) const
{
	if (Class->Width() < Class->Height()) {
		return(Class->Width() / 2);
	}
	return(Class->Height() / 2);
}

// FUNCTION: GAMEMD 0x00458E50
void BuildingClass::UpdateBunker(void)
{
	TechnoClass * unit = BunkerLinkedItem ? BunkerLinkedItem : FUN_0065AD30(0);
	if (unit == NULL) {
		TankBunkerState = 0;
		QueueMission(MISSION_GUARD, false);
		return;
	}
	if (unit->Fetch_RTTI() != RTTI_UNIT) {
		TankBunkerState = 0;
		QueueMission(MISSION_GUARD, false);
		return;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto* vehicle = static_cast<UnitClass*>(unit);
	if (!vehicle->Locomotion && TankBunkerState < 6) return;
#endif
	switch (TankBunkerState) {
		case 0: {
			if (unit->Get_Cell_Ptr()->Cell_Building() != this) {
				break;
			}
			if (((FootClass *)unit)->Locomotion->Is_Moving()) {
				break;
			}
			Cell const * list = Occupy_List(false);
			Cell cell = Get_Cell();
			while (*list != REFRESH_EOL) {
				CellClass * cellptr = &Map[*list + cell];
				TechnoClass * other = cellptr->Cell_Techno(Point2D(128, 128), false, this);
				if (other != NULL && other != unit) {
					other->Scatter(Center_Coord(), true, false);
				}
				list++;
			}
			TankBunkerState = 1;
			break;
		}

		case 1: {
			bool blocked = false;
			Cell const * list = Occupy_List(false);
			Cell cell = Get_Cell();
			while (*list != REFRESH_EOL) {
				CellClass * cellptr = &Map[*list + cell];
				TechnoClass * other = cellptr->Cell_Techno(Point2D(128, 128), false, this);
				if (other != NULL && other != unit) {
					blocked = true;
					if ((other->AbstractFlags & 4) && ((FootClass *)other)->NavCom == NULL) {
						TankBunkerState = 1;
						return;
					}
				}
				list++;
			}
			if (blocked) {
				break;
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!(Class->Width() & 1))
#endif
			{
				DirType dir = Direction(unit->Center_Coord());
				unit->PrimaryFacing.Set_Desired(dir.Right_180());
			}
			TankBunkerState = 2;
			break;
		}

		case 2: {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (Class->Width() & 1) {
				auto* tile = vehicle->Get_Cell_Ptr();
				if (!vehicle->Locomotion->Is_Moving() && tile && tile->Cell_Building() == this) {
					unit->PrimaryFacing.Set_Desired(DirType(DIR_S));
					TankBunkerState = 4;
				}
				break;
			}
#endif
			if (unit->PrimaryFacing.Is_Rotating()) {
				break;
			}
			unsigned v = ((unsigned)unit->PrimaryFacing.Current().Raw >> 7) + 1 & 0x1fe;
			int track;
			if (v == 0x40) {
				track = 0x43;
			} else if (v == 0x1c0) {
				track = 0x46;
			} else {
				track = 0x44;
				if (v != 0xc0) {
					track = 0x45;
				}
			}
			Coord center = Center_Coord();
			((FootClass *)unit)->Locomotion->Force_Track(track, center);
			((FootClass *)unit)->Set_Speed(1.0);
			TankBunkerState = 3;
			break;
		}

		case 3:
			if (unit->Get_Cell_Ptr()->Cell_Building() != this) {
				break;
			}
			if (((FootClass *)unit)->Locomotion->Is_Moving()) {
				break;
			}
			unit->PrimaryFacing.Set_Desired(DirType(DIR_S));
			TankBunkerState = 4;
			break;

		case 4:
			if (unit->PrimaryFacing.Is_Rotating()) {
				break;
			}
			Replay_Anim(this, BANIM_SPECIAL_ONE, HealthRatio <= Rule->ConditionYellow);
			Replay_Anim(this, BANIM_SPECIAL_TWO, HealthRatio <= Rule->ConditionYellow);
			TankBunkerState = 5;
			break;

		case 5:
			BunkerLinkedItem = unit;
			unit->BunkerLinkedItem = this;
			unit->Group = -1;
			unit->Unselect();
			TankBunkerState = 6;
			BunkerLinkedItem->QueueMission(MISSION_GUARD, true);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (const int sound=GameExtensions::RuleViews::SiteSound(Class,Rule->BunkerWallsUpSound,1);sound>=0)
				VocClass::PlayAt(sound,PositionCoord);
#else
			if (Rule->BunkerWallsUpSound != -1) {
				VocClass::PlayAt(Rule->BunkerWallsUpSound, PositionCoord);
			}
#endif
			break;

		default:
			break;
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
// Odd widths have a center tile. The half-cell drive track would strand
// the vehicle. Resolve once, on exit, using the native bounded search and
// the vehicle's own movement zone. A failed manual exit is retryable.
bool CenterBunkerExit(BuildingClass& site, bool forced)
{
	TechnoClass* linked = site.BunkerLinkedItem;
	if (!site.Class || !(site.Class->Width() & 1) || !linked || linked->Fetch_RTTI() != RTTI_UNIT) return false;
	auto& unit = *static_cast<UnitClass*>(linked);
	if (unit.BunkerLinkedItem != &site) {
		site.BunkerLinkedItem = nullptr;
		site.TankBunkerState = 0;
		return true;
	}
	Cell dest = CELL_NONE;
	if (unit.Class && unit.Locomotion && unit.IsActive && unit.Strength > 0 && !unit.IsInLimbo) {
		const int facing=GameExtensions::B2::Choose(YR_B2_BUNKER_ORIGIN,site.Fetch_ID(),
			unit.Fetch_ID(),forced,0,-1,0,7);
		Cell exit=facing<0 ? site.Get_Cell()+Cell(-1,1) : Adjacent_Cell(site.Get_Cell(),FacingType(facing));
		if (!Map.Is_Valid(exit)) exit = site.Get_Cell();
		dest = Map.Nearby_Location(exit,unit.Class->Speed,-1,unit.Class->MZone,false,
			Point2D(1,1),false,false,false,true,exit,false,false);
	}
	if (dest == CELL_NONE && !forced) return true;
	const int id = unit.Fetch_ID();
	if (forced) {
		unit.BunkerLinkedItem = nullptr;
		site.BunkerLinkedItem = nullptr;
		site.TankBunkerState = 0;
		site.Transmit_Message(RADIO_OVER_OUT);
	} else {
		site.ClearBunker();
	}
	if (TargetTracker[id] != &unit) return true;
	if (unit.Locomotion && unit.IsActive && unit.Strength > 0 && !unit.IsInLimbo && !unit.BunkerLinkedItem) {
		unit.Locomotion->Power_On();
		if (dest != CELL_NONE) {
			unit.Assign_Destination(&Map[dest],false);
			unit.QueueMission(MISSION_MOVE,false);
		} else {
			unit.QueueMission(MISSION_GUARD,false);
		}
	}
	return true;
}
}
#endif

// FUNCTION: GAMEMD 0x004593A0
void BuildingClass::UnloadBunker(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (CenterBunkerExit(*this,true)) return;
#endif
	TechnoClass * unit = BunkerLinkedItem;
	if (unit != NULL && unit->Fetch_RTTI() == RTTI_UNIT) {
		((FootClass *)unit)->Locomotion->Power_On();
		Coord center = Center_Coord() + Coord(-128, 128, 0);
		((FootClass *)unit)->Locomotion->Force_Track(0x47, center);
		((FootClass *)unit)->Set_Speed(1.0);
		unit->BunkerLinkedItem = NULL;
		BunkerLinkedItem = NULL;
		Transmit_Message(RADIO_OVER_OUT);
	}
}

// FUNCTION: GAMEMD 0x00459470
void BuildingClass::ClearBunker(void)
{
	End_Anim(BANIM_SPECIAL_ONE);
	End_Anim(BANIM_SPECIAL_TWO);
	if (BunkerLinkedItem != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (const int sound=GameExtensions::RuleViews::SiteSound(Class,Rule->BunkerWallsDownSound,-1);sound>=0)
			VocClass::PlayAt(sound,PositionCoord);
#else
		if (Rule->BunkerWallsDownSound != -1) {
			VocClass::PlayAt(Rule->BunkerWallsDownSound, PositionCoord);
		}
#endif
		Replay_Anim(this, BANIM_SPECIAL_THREE, HealthRatio <= Rule->ConditionYellow);
		Replay_Anim(this, BANIM_SPECIAL_FOUR, HealthRatio <= Rule->ConditionYellow);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		Transmit_Message(RADIO_OVER_OUT);
#endif
		BunkerLinkedItem->BunkerLinkedItem = NULL;
		BunkerLinkedItem = NULL;
		TankBunkerState = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Transmit_Message(RADIO_OVER_OUT);
#endif
		QueueMission(MISSION_GUARD, false);
	}
}

// FUNCTION: GAMEMD 0x004595C0
void BuildingClass::EmptyBunker(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (CenterBunkerExit(*this,false)) return;
#endif
	End_Anim(BANIM_SPECIAL_ONE);
	End_Anim(BANIM_SPECIAL_TWO);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (const int sound=GameExtensions::RuleViews::SiteSound(Class,Rule->BunkerWallsDownSound,-1);sound>=0)
		VocClass::PlayAt(sound,PositionCoord);
#else
	if (Rule->BunkerWallsDownSound != -1) {
		VocClass::PlayAt(Rule->BunkerWallsDownSound, PositionCoord);
	}
#endif
	Replay_Anim(this, BANIM_SPECIAL_THREE, HealthRatio <= Rule->ConditionYellow);
	Replay_Anim(this, BANIM_SPECIAL_FOUR, HealthRatio <= Rule->ConditionYellow);
	TechnoClass * unit = BunkerLinkedItem;
	if (unit == NULL) {
		unit = BunkerLinkedItem;
	}
	if (unit == NULL) {
		TankBunkerState = 0;
		QueueMission(MISSION_GUARD, false);
		return;
	}
	if (unit->Fetch_RTTI() == RTTI_UNIT) {
		unit->BunkerLinkedItem = NULL;
		((FootClass *)unit)->Locomotion->Power_On();
		Coord center = Center_Coord() + Coord(-128, 128, 0);
		((FootClass *)unit)->Locomotion->Force_Track(0x47, center);
		((FootClass *)unit)->Set_Speed(1.0);
		Cell exit = Get_Cell() + Cell(-1, 1);
		CellClass * dest = &Map[Map.Nearby_Location(exit, unit->Techno_Type_Class()->Speed)];
		unit->Assign_Destination(dest, true);
		unit->QueueMission(MISSION_MOVE, false);
		BunkerLinkedItem = NULL;
		TankBunkerState = 0;
		QueueMission(MISSION_GUARD, false);
		Transmit_Message(RADIO_OVER_OUT);
	}
}

// FUNCTION: GAMEMD 0x00459840
TechnoTypeClass const * BuildingClass::FUN_00459840(void) const
{
	if (Class->SecretInfantry != NULL) {
		return(Class->SecretInfantry);
	}
	if (Class->SecretUnit != NULL) {
		return(Class->SecretUnit);
	}
	if (Class->SecretBuilding != NULL) {
		return(Class->SecretBuilding);
	}
	return(SecretProduction);
}

// FUNCTION: GAMEMD 0x00459870
int BuildingClass::Anti_Air(void) const
{
	return(Class->AntiAirValue);
}

// FUNCTION: GAMEMD 0x00459880
int BuildingClass::Anti_Armor(void) const
{
	return(Class->AntiArmorValue);
}

// FUNCTION: GAMEMD 0x00459890
int BuildingClass::Anti_Infantry(void) const
{
	return(Class->AntiInfantryValue);
}

// FUNCTION: GAMEMD 0x004598A0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool BuildingClass::Has_Deploy_Occupants() const
{
	return GetOccupantCount() > 0 || (Class->Tunnel.ID && Passenger_Cargo().Is_Something_Attached());
}

CargoClass const &BuildingClass::Passenger_Cargo() const
{
	if (Class->Tunnel.ID) {
		if (auto *host = BuildingIndex::TunnelHost(*this)) return host->Cargo;
	}
	return Cargo;
}

CargoClass &BuildingClass::Passenger_Cargo()
{
	return const_cast<CargoClass &>(static_cast<BuildingClass const *>(this)->Passenger_Cargo());
}

bool BuildingClass::Accepts_Passenger(RadioClass *from) const
{
	if (!from) return false;
	auto *type = from->Techno_Type_Class();
	if (!Class->Tunnel.ID) {
		if (from->Is_Techno()) {
			auto& leader=*static_cast<TechnoClass*>(from);
			if (leader.SquadHead>=0 && !GameExtensions::Units::SquadFits(leader,*this,false)) return false;
		}
		return Class->Has_Room(Cargo,type);
	}
	if (!type || !IsOn || Strength <= 0 || IsInLimbo || !House || !House->Is_Ally(from) ||
		Get_Mission() == MISSION_CONSTRUCTION || Get_Mission() == MISSION_DECONSTRUCTION ||
		BState == BSTATE_CONSTRUCTION || IsBeingWarpedOut() || IsWarpingIn() ||
		(from->Fetch_RTTI() != RTTI_INFANTRY && from->Fetch_RTTI() != RTTI_UNIT) ||
		!(type->Size <= Class->Tunnel.MaxSize)) return false;
	auto *host = BuildingIndex::TunnelHost(*this);
	return host && Class->Has_Room(host->Cargo, type);
}

void BuildingClass::Absorb_Passenger(FootClass *passenger)
{
	Passenger_Cargo().Attach(passenger);
	if (passenger && passenger->SquadHead>=0 && !Class->Tunnel.ID)
		GameExtensions::Units::SquadEntered(*passenger,*this,false);
	if (Class->Tunnel.ID && Class->EnterTransportSound >= 0)
		VocClass::PlayIndexAtPos(Class->EnterTransportSound, PositionCoord, 0);
}
#endif

bool BuildingClass::IsAbsorbAllowed(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->Grinding) return false;
#endif
	return(Class->UnitAbsorb || Class->InfantryAbsorb);
}

// FUNCTION: GAMEMD 0x004598D0
bool BuildingClass::FUN_004598D0(void) const
{
	if (Class->UndeploysInto != NULL && Class->ResourceGatherer) {
		return(false);
	}
	return(IsStrange() ? false : true);
}

static inline bool _Same(Coord const & a, TPoint3D<int> const & b) {return(a == b);}
static inline bool _Usable(Coord const & a) {return(a != COORD_NONE && !(a == CELL_CENTER_COORD));}

// FUNCTION: GAMEMD 0x00459900
void BuildingClass::UpdateRefinerySmokeSystems(void)
{
	ParticleSystemTypeClass const * type = Class->RefinerySmokeParticleSystem;
	if (type != NULL) {
		int frames = Class->RefinerySmokeFrames;
		{
		Coord offset = Class->RefinerySmokeOffsetOne;
		if (offset != COORD_NONE && !_Same(offset, CELL_CENTER_COORD)) {
			ParticleSystemClass * psys = new ParticleSystemClass(type, PositionCoord + offset, NULL, this, COORD_NONE, NULL);
			psys->FUN_006301F0(frames);
		}
		}
		{
		Coord offset = Class->RefinerySmokeOffsetTwo;
		if (_Usable(offset)) {
			ParticleSystemClass * psys = new ParticleSystemClass(type, PositionCoord + offset, NULL, this, COORD_NONE, NULL);
			psys->FUN_006301F0(frames);
		}
		}
		{
		Coord offset = Class->RefinerySmokeOffsetThree;
		if (_Usable(offset)) {
			ParticleSystemClass * psys = new ParticleSystemClass(type, PositionCoord + offset, NULL, this, COORD_NONE, NULL);
			psys->FUN_006301F0(frames);
		}
		}
		{
		Coord offset = Class->RefinerySmokeOffsetFour;
		if (_Usable(offset)) {
			ParticleSystemClass * psys = new ParticleSystemClass(type, PositionCoord + offset, NULL, this, COORD_NONE, NULL);
			psys->FUN_006301F0(frames);
		}
		}
	}
}

// FUNCTION: GAMEMD 0x00459C00
bool BuildingClass::CanBeSelectedNow(void) const
{
	if (!Class->IsVehicle()) {
		return(false);
	}
	return(TechnoClass::CanBeSelectedNow());
}

#pragma warning(push)
#pragma warning(disable : 4716)
// FUNCTION: GAMEMD 0x00459C20
int BuildingClass::VoiceDeploy(void)
{
	if (Is_Target_Cell(ArchiveTarget)) {
		if (As_Cell(ArchiveTarget)->Land_Type() == LAND_TIBERIUM && Class->ResourceDestination && Class->ResourceGatherer && Class->VoiceHarvest != -1) {
			QueueVoice(Class->VoiceHarvest);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			return 1;
#endif
		} else {
			return(TechnoClass::VoiceDeploy());
		}
	} else {
		return(TechnoClass::VoiceDeploy());
	}
}
#pragma warning(pop)

// FUNCTION: GAMEMD 0x00459CA0
bool BuildingClass::FUN_00459CA0(void) const
{
	Cell const * list = Class->ExitList;
	Cell origin = Get_Cell();
	Cell cell;
	if (list != NULL) {
		while (*list != REFRESH_EOL) {
			cell = origin + *list++;
			if (Map.In_Radar(cell) && Map[cell].Cell_Occupier() == NULL && Map[cell].Is_Clear_To_Move(SPEED_FOOT, false, false)) {
				return(true);
			}
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00459D80
// TechnoClass::Is_In_Team

// FUNCTION: GAMEMD 0x00459D90
// TechnoClass::Is_In_Same_Zone_As

// FUNCTION: GAMEMD 0x00459DA0
// TechnoClass::Get_Z_Gradient

// FUNCTION: GAMEMD 0x00459DB0
// TechnoClass::GetLastFlightMapCoords

// FUNCTION: GAMEMD 0x00459DC0
// TechnoClass::SetLastFlightMapCoords

// FUNCTION: GAMEMD 0x00459DD0
// TechnoClass::Is_Allowed_To_Leave_Map

// FUNCTION: GAMEMD 0x00459DE0
// TechnoClass::Advance_Waypoint_Path

// FUNCTION: GAMEMD 0x00459DF0
// TechnoClass::EnterGrinder

// FUNCTION: GAMEMD 0x00459E00
// TechnoClass::EnterBioReactor

// FUNCTION: GAMEMD 0x00459E10
// TechnoClass::EnterTankBunker

// FUNCTION: GAMEMD 0x00459E20
// TechnoClass::EnterBattleBunker

// FUNCTION: GAMEMD 0x00459E30
// TechnoClass::GarrisonStructure

// FUNCTION: GAMEMD 0x00459E40
// TechnoClass::IsParalyzed

// FUNCTION: GAMEMD 0x00459E50
// TechnoClass::Crash

// FUNCTION: GAMEMD 0x00459E60
// TechnoClass::Draw_Action_Line

// FUNCTION: GAMEMD 0x00459E70
// BuildingClass::Fetch_Object_Size

// FUNCTION: GAMEMD 0x00459E80
// BuildingClass::GetClassID

// FUNCTION: GAMEMD 0x00459EC0
// BuildingClass::Fetch_RTTI

// FUNCTION: GAMEMD 0x00459ED0
// BuildingClass::Full_Name

// FUNCTION: GAMEMD 0x00459EE0
// BuildingClass::Class_Of

// FUNCTION: GAMEMD 0x00459EF0
// BuildingClass::Render_Coord

// SYNTHETIC: GAMEMD 0x00459F20
// ??_GBuildingClass@@UAEPAXI@Z

// FUNCTION: GAMEMD 0x00459F40
// As_Building

// TEMPLATE: GAMEMD 0x00459F60
// ??8?$TPoint3D@H@@QBE_NABV0@@Z

// TEMPLATE: GAMEMD 0x00459F90
// ?Clear@?$DynamicVectorClass@PBVParticleSystemTypeClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x00459FC0
// ?ID@?$DynamicVectorClass@PBVParticleSystemTypeClass@@@@UAEHPBQBVParticleSystemTypeClass@@@Z
// TEMPLATE: GAMEMD 0x00459FE0
// ?GetItem@?$VectorClass@PBVParticleSystemTypeClass@@@@UBEPBVParticleSystemTypeClass@@H@Z

// TEMPLATE: GAMEMD 0x00459FF0
// ?Clear@?$DynamicVectorClass@PAVInfantryClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x0045A020
// ?ID@?$DynamicVectorClass@PAVInfantryClass@@@@UAEHPBQAVInfantryClass@@@Z
// TEMPLATE: GAMEMD 0x0045A040
// ?GetItem@?$VectorClass@PAVInfantryClass@@@@UBEPAVInfantryClass@@H@Z

// TEMPLATE: GAMEMD 0x0045A050
// ??C?$_com_ptr_t@V?$_com_IIID@UILocomotion@@$1?_GUID_070f3290_9841_11d1_b709_00a024ddafd1@@3U__s_GUID@@A@@@@QBEPAUILocomotion@@XZ

// TEMPLATE: GAMEMD 0x0045A070
// ?Clear@?$DynamicVectorClass@PAVFoggedObjectClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x0045A0A0
// ?ID@?$DynamicVectorClass@PAVFoggedObjectClass@@@@UAEHPBQAVFoggedObjectClass@@@Z
// TEMPLATE: GAMEMD 0x0045A0C0
// ?GetItem@?$VectorClass@PAVFoggedObjectClass@@@@UBEPAVFoggedObjectClass@@H@Z

// TEMPLATE: GAMEMD 0x0045A0D0
// ?Clear@?$DynamicVectorClass@PAVReestablish@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x0045A100
// ?ID@?$DynamicVectorClass@PAVReestablish@@@@UAEHPBQAVReestablish@@@Z
// TEMPLATE: GAMEMD 0x0045A120
// ?GetItem@?$VectorClass@PAVReestablish@@@@UBEPAVReestablish@@H@Z

// TEMPLATE: GAMEMD 0x0045A130
// ??0?$TRect@H@@QAE@ABV?$TPoint2D@H@@HH@Z

// TEMPLATE: GAMEMD 0x0045A160
// ?_Release@?$_com_ptr_t@V?$_com_IIID@UIPiggyback@@$1?_GUID_92fea800_a184_11d1_b70a_00a024ddafd1@@3U__s_GUID@@A@@@@AAEXXZ

// TEMPLATE: GAMEMD 0x0045A170
// ?_AddRef@?$_com_ptr_t@V?$_com_IIID@UIPiggyback@@$1?_GUID_92fea800_a184_11d1_b70a_00a024ddafd1@@3U__s_GUID@@A@@@@AAEXXZ

// TEMPLATE: GAMEMD 0x0045A180
// ??8?$VectorClass@PBVParticleSystemTypeClass@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x0045A1C0
// ?Resize@?$VectorClass@PBVParticleSystemTypeClass@@@@UAE_NHPBQBVParticleSystemTypeClass@@@Z
// TEMPLATE: GAMEMD 0x0045A270
// ?Clear@?$VectorClass@PBVParticleSystemTypeClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x0045A2A0
// ?ID@?$VectorClass@PBVParticleSystemTypeClass@@@@UAEHABQBVParticleSystemTypeClass@@@Z
// TEMPLATE: GAMEMD 0x0045A2E0
// ?ID@?$VectorClass@PBVParticleSystemTypeClass@@@@UAEHPBQBVParticleSystemTypeClass@@@Z

// TEMPLATE: GAMEMD 0x0045A300
// ?Resize@?$DynamicVectorClass@PBVParticleSystemTypeClass@@@@UAE_NHPBQBVParticleSystemTypeClass@@@Z
// TEMPLATE: GAMEMD 0x0045A3B0
// ?ID@?$DynamicVectorClass@PBVParticleSystemTypeClass@@@@UAEHABQBVParticleSystemTypeClass@@@Z

// TEMPLATE: GAMEMD 0x0045A3E0
// ??8?$VectorClass@PAVInfantryClass@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x0045A420
// ?Resize@?$VectorClass@PAVInfantryClass@@@@UAE_NHPBQAVInfantryClass@@@Z
// TEMPLATE: GAMEMD 0x0045A4D0
// ?Clear@?$VectorClass@PAVInfantryClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x0045A500
// ?ID@?$VectorClass@PAVInfantryClass@@@@UAEHABQAVInfantryClass@@@Z
// TEMPLATE: GAMEMD 0x0045A540
// ?ID@?$VectorClass@PAVInfantryClass@@@@UAEHPBQAVInfantryClass@@@Z

// TEMPLATE: GAMEMD 0x0045A560
// ?Resize@?$DynamicVectorClass@PAVInfantryClass@@@@UAE_NHPBQAVInfantryClass@@@Z
// TEMPLATE: GAMEMD 0x0045A610
// ?ID@?$DynamicVectorClass@PAVInfantryClass@@@@UAEHABQAVInfantryClass@@@Z

// TEMPLATE: GAMEMD 0x0045A640
// ??8?$VectorClass@PAVFoggedObjectClass@@@@UBE_NABV0@@Z

// TEMPLATE: GAMEMD 0x0045A680
// ?Resize@?$DynamicVectorClass@PAVFoggedObjectClass@@@@UAE_NHPBQAVFoggedObjectClass@@@Z
// TEMPLATE: GAMEMD 0x0045A730
// ?ID@?$DynamicVectorClass@PAVFoggedObjectClass@@@@UAEHABQAVFoggedObjectClass@@@Z

// TEMPLATE: GAMEMD 0x0045A760
// ??8?$VectorClass@PAVReestablish@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x0045A7A0
// ?Resize@?$VectorClass@PAVReestablish@@@@UAE_NHPBQAVReestablish@@@Z
// TEMPLATE: GAMEMD 0x0045A850
// ?Clear@?$VectorClass@PAVReestablish@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x0045A880
// ?ID@?$VectorClass@PAVReestablish@@@@UAEHABQAVReestablish@@@Z
// TEMPLATE: GAMEMD 0x0045A8C0
// ?ID@?$VectorClass@PAVReestablish@@@@UAEHPBQAVReestablish@@@Z

// TEMPLATE: GAMEMD 0x0045A8E0
// ?Resize@?$DynamicVectorClass@PAVReestablish@@@@UAE_NHPBQAVReestablish@@@Z
// TEMPLATE: GAMEMD 0x0045A990
// ?ID@?$DynamicVectorClass@PAVReestablish@@@@UAEHABQAVReestablish@@@Z

// SYNTHETIC: GAMEMD 0x0045A9C0
// ??_G?$VectorClass@PBVParticleSystemTypeClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x0045AA10
// ??_G?$DynamicVectorClass@PBVParticleSystemTypeClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x0045AA60
// ??_G?$VectorClass@PAVInfantryClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x0045AAB0
// ??_G?$DynamicVectorClass@PAVInfantryClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x0045AB00
// ??_G?$DynamicVectorClass@PAVFoggedObjectClass@@@@UAEPAXI@Z
// TEMPLATE: GAMEMD 0x0045AB50
// ?Resize@?$VectorClass@PAVFoggedObjectClass@@@@UAE_NHPBQAVFoggedObjectClass@@@Z
// TEMPLATE: GAMEMD 0x0045AC00
// ?Clear@?$VectorClass@PAVFoggedObjectClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x0045AC30
// ?ID@?$VectorClass@PAVFoggedObjectClass@@@@UAEHABQAVFoggedObjectClass@@@Z
// TEMPLATE: GAMEMD 0x0045AC70
// ?ID@?$VectorClass@PAVFoggedObjectClass@@@@UAEHPBQAVFoggedObjectClass@@@Z
// SYNTHETIC: GAMEMD 0x0045AC90
// ??_G?$VectorClass@PAVFoggedObjectClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x0045ACE0
// ??_G?$VectorClass@PAVReestablish@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x0045AD30
// ??_G?$DynamicVectorClass@PAVReestablish@@@@UAEPAXI@Z
// TEMPLATE: GAMEMD 0x0045AD80
// ??0?$VectorClass@PBVParticleSystemTypeClass@@@@QAE@HPBQBVParticleSystemTypeClass@@@Z
// TEMPLATE: GAMEMD 0x0045ADD0
// ?Delete_Index@?$DynamicVectorClass@PAVAbstractClass@@@@QAE_NH@Z
// TEMPLATE: GAMEMD 0x0045AE10
// ?Delete_Index@?$DynamicVectorClass@PAVBuildingClass@@@@QAE_NH@Z
// TEMPLATE: GAMEMD 0x0045AE50
// ??0?$VectorClass@PAVReestablish@@@@QAE@HPBQAVReestablish@@@Z
// TEMPLATE: GAMEMD 0x0045AEA0
// ?_QueryInterface@?$_com_ptr_t@V?$_com_IIID@UIPersist@@$1?_GUID_0000010c_0000_0000_c000_000000000046@@3U__s_GUID@@A@@@@AAEJABV?$_com_ptr_t@V?$_com_IIID@UILocomotion@@$1?_GUID_070f3290_9841_11d1_b709_00a024ddafd1@@3U__s_GUID@@A@@@@@Z

FacingType DAT_00818CB8[4] = {FACING_N, FACING_E, FACING_S, FACING_W};

// TEMPLATE: GAMEMD 0x0045AF20
// ?_QueryInterface@?$_com_ptr_t@V?$_com_IIID@UIPiggyback@@$1?_GUID_92fea800_a184_11d1_b70a_00a024ddafd1@@3U__s_GUID@@A@@@@AAEJABV?$_com_ptr_t@V?$_com_IIID@UILocomotion@@$1?_GUID_070f3290_9841_11d1_b709_00a024ddafd1@@3U__s_GUID@@A@@@@@Z
