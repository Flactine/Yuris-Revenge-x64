// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b2_economy.inc"
#endif
#include "globals.h"
#include "geometry.h"
#include <math.h>

#include "techtype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/unit_spawn.h"
#endif
#include "voc.h"

#include "_map.h"
#include "_mixfile.h"
#include "_rules.h"
#include "_tactica.h"
#include "airctype.h"
#include "animtype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_drop.h"
#include "game/common_config.h"
#include "game/ares_emp.h"
#include "game/extensions/build_speed.h"
#include "game/extensions/rules_session.h"
#include "game/extensions/airport.h"
#include "game/extensions/rule_views.h"
#include "game/extensions/yrpp_b.h"
#include "game/extensions/yrpp_b3_early.inc"
#include "game/extensions/counter_runtime.h"
#include "game/extensions/techno_policy.h"
#include "game/extensions/service_lookup.h"
#include "warhead.h"
#endif
#include "building.h"
#include "builtype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/building_index.h"
#endif
#include "bullet.h"
#include "bullettype.h"
#include "cell.h"
#include "combat.h"
#include "fastmath.h"
#include "findmake.h"
#include "ilocos.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ini_type_value.h"
#endif
#include "infatype.h"
#include "mixfile.h"
#include "notify.h"
#include "psystype.h"
#include "rules.h"
#include "scheme.h"
#include "session.h"
#include "swizzle.h"
#include "tactical.h"
#include "tracker.h"
#include "unittype.h"
#include "vanimtype.h"
#include "weapon.h"

// SYNTHETIC: GAMEMD 0x007108E0 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x00710910 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x00710930 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x00710950 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x00710970 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x00710990 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x007109B0 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x007109F0 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x00710A20 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x00710A50 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x00710A80 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x00710A90 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x00710AB0 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x00710AD0 SYMBOL
// _$E41


extern char DAT_00889F64[];

#include "filesystem.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "shapeset.h"
#endif

// FUNCTION: GAMEMD 0x00710AF0
TechnoTypeClass::TechnoTypeClass(char const * ininame, SpeedType speed) :
	BASECLASS(ininame),
	WalkRate(1),
	IdleRate(0),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AirRate(0),
#endif
	SpecialThreatValue(0),
	MyEffectivenessCoefficient(0),
	TargetEffectivenessCoefficient(0),
	TargetSpecialThreatCoefficient(0),
	TargetStrengthCoefficient(0),
	TargetDistanceCoefficient(0),
	ThreatAvoidanceCoefficient(0),
	SlowdownDistance(500),
	DeaccelerationFactor(.002),
	AccelerationFactor(.03),
	CloakingSpeed(7),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	CloakStages(0), CloakSound(VOC_NONE), DecloakSound(VOC_NONE),
	CloakAllowed(true), SensorWarn(true), CloakDeployed(false), CloakPowered(false),
#endif
	DebrisTypes(),
	DebrisMaximums(),
	Locomotor(CLSID_TeleportLocomotion),
	VoxelCenterY(0),
	VoxelCenterX(0),
	Weight(1),
	PhysicalSize(2),
	Size(1),
	SizeLimit(0),
	HoverAttack(false),
	VHPScan(0),
	InitialMission(MISSION_HUNT),
	RollAngle(DEG_TO_RAD(30)),
	PitchSpeed(.25),
	PitchAngle(DEG_TO_RAD(20)),
	BuildLimit(0x7FFFFFFF),
	Category(CATEGORY_NONE),
	DeployTime(0),
	FireAngle(8),
	PipScale(PIPSCALE_NONE),
	PipsDrawForAll(false),
	LeptonMindControlOffset(70),
	PixelSelectionBracketDelta(0),
	PipWrap(0),
	Dock(),
	DeploysInto(NULL),
	UndeploysInto(NULL),
	PowersUnit(NULL),
	PoweredUnit(false),
	VoiceSelect(),
	VoiceSelectEnslaved(),
	VoiceSelectDeactivated(),
	VoiceMove(),
	VoiceAttack(),
	VoiceSpecialAttack(),
	VoiceDie(),
	VoiceFeedback(),
	MoveSound(),
	DieSound(),
	AuxSound1(VOC_NONE),
	AuxSound2(VOC_NONE),
	CreateSound(-1),
	DamageSound(-1),
	ImpactWaterSound(-1),
	ImpactLandSound(-1),
	CrashingSound(-1),
	SinkingSound(-1),
	VoiceFalling(-1),
	VoiceCrashing(-1),
	VoiceSinking(-1),
	VoiceEnter(-1),
	VoiceCapture(-1),
	TurretRotateSound(-1),
	EnterTransportSound(-1),
	LeaveTransportSound(-1),
	DeploySound(-1),
	UndeploySound(-1),
	ChronoInSound(-1),
	ChronoOutSound(-1),
	VoiceHarvest(-1),
	VoicePrimaryWeaponAttack(-1),
	VoicePrimaryEliteWeaponAttack(-1),
	VoiceSecondaryWeaponAttack(-1),
	VoiceSecondaryEliteWeaponAttack(-1),
	VoiceDeploy(-1),
	VoiceUndeploy(-1),
	EnterGrinderSound(-1),
	LeaveGrinderSound(-1),
	EnterBioReactorSound(-1),
	LeaveBioReactorSound(-1),
	ActivateSound(-1),
	DeactivateSound(-1),
	MindClearedSound(-1),
	MZone(MZONE_NORMAL),
	ThreatRange(0),
	MaxDebris(0),
	MinDebris(0),
	DebrisAnims(),
	MaxPassengers(0),
	OpenTopped(false),
	SightRange(0),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	BaseSightRange(0),
#endif
	ResourceGatherer(false),
	ResourceDestination(false),
	RevealToAll(false),
	Drainable(false),
	SensorsSight(0),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	SeaSensorRadius(0), SeaDepth(-1),
	DesignatorRange(-1), InhibitorRange(-1),
#endif
	DetectDisguiseRange(0),
	BombSight(0),
	LeadershipRating(5),
	NavalTargeting(0),
	LandTargeting(0),
	BuildTimeMultiplier(1.0f),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	BuildTime{-1, -1, -1, -1, -1, -1},
	ParachuteAnim(nullptr),
	Flight{-2, -2, 1, 1, 0, 0, -2, -2, nullptr, nullptr, false, false},
	PassengersBySize(true), Healing{0, 0, {1, 1, 1}, {1., 1., 1.}}, GroupAs{}, Cursors{},
	HijackerEnterSound(-1), HijackerLeaveSound(-1), HijackerKillPilots(0),
	HijackerAllowed(true), HijackerOneTime(false), HijackerBreakMindControl(true),
	CanDrive(false), CanBeDriven(true), AnyOperator(false),
	EMPSparkles(nullptr), Effect(AresEffects::Definition::Defaults()), EMPModifier(1.0), CurtainModifier(1.0), RadialIndicatorRadius(-1), SlamSound(-2), EMPThreshold(-1), ImmuneToEMP(-1),
	ImmuneToBerserk(-1), BerserkROFMultiplier(-1.0), HasEMPSparkles(false),
	Conversion{},
	TurretROT(-1),
	DeployDir(-1),
	Harvest{-1, -1, -1, -1, -2},
#endif
	MindControlRingOffset(140),
	Cost(0),
	Soylent(0),
	FlightLevel(-1),
	AirstrikeTeam(0),
	EliteAirstrikeTeam(0),
	AirstrikeTeamType(NULL),
	EliteAirstrikeTeamType(NULL),
	AirstrikeRechargeTime(0),
	EliteAirstrikeRechargeTime(0),
	Level(255),
	Prerequisite(),
	PrerequisiteOverride(),
	Risk(0),
	Reward(0),
	MaxSpeed(MPH_IMMOBILE),
	Speed(speed),
	InitialAmmo(-1),
	MaxAmmo(-1),
	IFVMode(0),
	AirRangeBonus(0),
	BerserkFriendly(false),
	SprayAttack(false),
	Pushy(false),
	Natural(false),
	Unnatural(false),
	CloseRange(false),
	Reload(0),
	EmptyReload(-1),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ReloadAmount(1),
	EmptyReloadAmount(0),
	HasEmptyReloadAmount(false),
	ReloadInTransport(-1),
	NoAmmoWeapon(-1),
	NoAmmoAmount(0),
#endif
	ReloadIncrement(0),
	RadialFireSegments(0),
	DeployFireWeapon(1),
	DeployFire(false),
	DeployToLand(false),
	MobileFire(true),
	OpportunityFire(false),
	DistributedFire(false),
	DamageReducesReadiness(false),
	ReadinessReductionMultiplier(0),
	UnloadingClass(NULL),
	DeployingAnim(NULL),
	AttackFriendlies(false),
	AttackCursorOnFriendlies(false),
	UndeployDelay(-1),
	PreventAttackMove(false),
	Ownable(0),
	AIBasePlanningSide(-1),
	StupidHunt(false),
	IsAllowedToStartInMultiplayer(true),
	CameoFilename(DAT_00889F64),
	CameoData(NULL),
	CameoAllocated(false),
	AltCameoFilename(DAT_00889F64),
	AltCameoData(NULL),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Icon{}, Insignia{},
#endif
	AltCameoAllocated(false),
	Rotation(0),
	ROT(0),
	TurretOffset(0),
	CanBeHidden(true),
	Points(0),
	Explosion(),
	DestroyAnim(),
	NaturalParticleSystem(NULL),
	NaturalParticleLocation(0, 0, 0),
	RefinerySmokeParticleSystem(NULL),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	HasDamageSmoke(false), HasDamageSparks(false), HasSparkFlag(false),
#endif
	DamageParticleSystems(),
	DestroyParticleSystems(),
	DamageSmokeOffset(0, 0, 0),
	DamSmkOffScrnRel(false),
	DestroySmokeOffset(0, 0, 0),
	RefinerySmokeOffsetOne(0, 0, 0),
	RefinerySmokeOffsetTwo(0, 0, 0),
	RefinerySmokeOffsetThree(0, 0, 0),
	RefinerySmokeOffsetFour(0, 0, 0),
	ShadowIndex(0),
	Capacity(0),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	TiberiumSpill(false),
	Bounty(false), BountyDisplay(-1), BountyValues{},
#endif
	TurretNotExportedOnGround(false),
	Gunner(false),
	HasTurretTooltips(false),
	TurretCount(0),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	WeaponCount(0), NumberedWeapons(false), GunnerModes(nullptr),
#endif
	IsChargeTurret(false),
	ClearAllWeapons(false),
	IsTypeImmune(false),
	IsMoveToShroud(true),
	IsTrainable(true),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Experience{true, false, false, 1., 1., 0., 1., 0., 1.},
	PilotCount(-1), TechnicianChance(-1), EngineerChance(-1), LostVoice(-2),
	PilotChance{-1, -1, -1}, PassengerChance{-1, -1, -1},
	PromotePassengers(false), ProtectedDriver(false), KeepAlive(-1), AresOwnedCount(0),
	ImmuneToAbduction(false), PassengerTurret(false), DriverMinHealth(-1.0),
	PromotionSounds{-2, -2}, PromotionVoices{-2, -2}, PromotionFlash{-1, -1},
#endif
	IsDamageSparks(false),
	IsTargetLaser(false),
	IsImmuneToVeins(false),
	IsTiberiumHeal(false),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	IsTiberiumProof(true),
	TiberiumRemains(-1),
	TiberiumTransmogrify(-1),
#endif
	IsCloakStop(false),
	IsTrain(false),
	IsDropship(false),
	IsToProtect(false),
	IsDisableable(true),
	IsUnbuildable(false),
	IsDoubleOwned(false),
	IsInvisible(false),
	IsRadarVisible(false),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	RadarJamRadius(0),
#endif
	IsLeader(false),
	IsScanner(false),
	IsNominal(false),
	DontScore(false),
	DamageSelf(false),
	IsTurretEquipped(false),
	TurretRecoil(false),
	TurretAnimData(2, 1, 1, 1),
	BarrelAnimData(2, 1, 1, 1),
	IsRepairable(true),
	IsCrew(false),
	Naval(false),
	IsRemappable(false),
	IsCloakable(false),
	GapGenerator(false),
	GapRadiusInCells(0),
	SuperGapRadiusInCells(0),
	Teleporter(false),
	IsGattling(false),
	WeaponStages(0),
	RateUp(0),
	RateDown(0),
	IsSelfHealing(false),
	IsExploding(false),
	DeathWeapon(NULL),
	DeathWeaponDamageModifier(1.0f),
	IsNoAutoFire(false),
	TurretSpins(false),
	TiltCrashJumpjet(false),
	Normalized(false),
	IsManualReload(false),
	IsVisibleLoad(false),
	IsLightningRod(false),
	IsHunterSeeker(false),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	SeekerIgnore(false), ShiftAllowed(true), ShiftVehicle(false), ShiftCrushable(true), HSBuilding(false),
	SeekerStats{-1,-1,-1,-1,-1}, RodModifier(1.0f),
	NoManualFire(false), NoManualUnload(false), NoManualEnter(false), NoSelfGuardArea(false),
	PassiveGuard(true), PassiveCloak(true), OmniCrusherAggressive(true), GattlingCycle(false),
	CivilianEnemy(false), AlternateTheaterArt(false), FakeOf(nullptr),
	DrainLocal(false), DrainAmount(0), CrushDamage{}, CrushDamageWarhead(nullptr),
#endif
	IsCrusher(false),
	OmniCrusher(false),
	OmniCrushResistant(false),
	IsTiltsWhenCrushes(true),
	IsSubterranean(false),
	IsAutoCrush(false),
	CanDisguise(false),
	PermaDisguise(false),
	DetectDisguise(false),
	DisguiseWhenStill(false),
	CanApproachTarget(true),
	CanRecalcApproachTarget(true),
	ImmuneToRadiation(false),
	DefaultToGuardArea(false),
	Warpable(true),
	ReselectIfLimboed(false),
	RejoinTeamIfLimboed(false),
	Slaved(false),
	Enslaves(NULL),
	SlavesNumber(0),
	SlaveRegenRate(0),
	SlaveReloadRate(0),
	OpenTransportWeapon(-1),
	Spawned(false),
	Spawns(NULL),
	SpawnsNumber(0),
	SpawnRegenRate(0),
	SpawnReloadRate(0),
	MissileSpawn(false),
	Underwater(false),
	BalloonHover(false),
	SuppressionThreshold(0),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    JumpjetTurnRate(Rule ? Rule->JumpjetTurnRate : 3),
    JumpjetSpeed(Rule ? Rule->JumpjetSpeed : 30),
    JumpjetClimb(Rule ? float(Rule->JumpjetClimb) : 5.0f),
    JumpjetCrash(5.0f),
    JumpjetHeight(Rule ? Rule->JumpjetCruiseHeight : 400),
    JumpjetAccel(Rule ? float(Rule->JumpjetAcceleration) : 0.25f),
    JumpjetWobbles(Rule ? float(Rule->JumpjetWobblesPerSecond) : 0.25f),
#else
	JumpjetTurnRate(4),
	JumpjetSpeed(14),
	JumpjetClimb(5.0f),
	JumpjetCrash(5.0f),
	JumpjetHeight(500),
	JumpjetAccel(2.0f),
	JumpjetWobbles(0.15f),
#endif
	JumpjetNoWobbles(false),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    JumpjetDeviation(Rule ? Rule->JumpjetWobbleDeviation : 40),
    ExplicitTypeKeys(0), JumpjetRotateOnCrash(true), JumpjetCrashROT(-1),
#else
	JumpjetDeviation(40),
#endif
	JumpJet(false),
	Crashable(false),
	NoShadow(false),
	CanPassiveAquire(true),
	CanRetaliate(true),
	RequiresStolenThirdTech(false),
	RequiresStolenSovietTech(false),
	RequiresStolenAlliedTech(false),
	RequiredHouses(-1),
	ForbiddenHouses(-1),
	SecretHouses(-1),
	UseBuffer(false),
	IsSelectableCombatant(false),
	IsAccelerates(true),
	DisableVoxelCache(false),
	DisableShadowCache(false),
	ZFudgeCliff(10),
	ZFudgeColumn(5),
	ZFudgeTunnel(10),
	ZFudgeBridge(0),
	Palette(NULL)
{
	int i;

	PaletteFile[0] = '\0';
	IsSentient = true;

	DebrisTypes.Clear();
	DebrisAnims.Clear();
	DebrisMaximums.Clear();
	Dock.Clear();

	for (i = 0; i < INLINE_WEAPONS; i++) {
		Weapons[i].Weapon = NULL;
		Weapons[i].BarrelLength = 0;
		Weapons[i].BarrelThickness = 0;
		Weapons[i].FireFLH = Point3D(0, 0, 0);
		Weapons[i].TurretLocked = false;
	}
	for (i = 0; i < INLINE_WEAPONS; i++) {
		EliteWeapons[i].Weapon = NULL;
		EliteWeapons[i].BarrelLength = 0;
		EliteWeapons[i].BarrelThickness = 0;
		EliteWeapons[i].FireFLH = Point3D(0, 0, 0);
		EliteWeapons[i].TurretLocked = false;
	}
	for (i = 0; i < 5; i++) {
		AlternativeFLH[i] = TPoint3D<int>(0, 0, 0);
	}
	SecondSpawnOffset = TPoint3D<int>(0, 0, 0);
	for (i = 0; i < 6; i++) {
		WeaponStage[i] = 0;
		EliteStage[i] = 0;
	}
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	for (i = 0; i < MAX_WEAPONS; i++) {
		TurretWeapon[i] = -1;
	}
#endif

	AbstractTypePtrTracker.Add(this);
	TechnoTypes.Add(this);
}

// FUNCTION: GAMEMD 0x00711840
TechnoTypeClass::TechnoTypeClass(NoInitClass const & x) :
	BASECLASS(x),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ProductionRules(x),
	Defence(x),
	InitialPayload(x), Passengers(x), SurvivorBySide(x),
	Operators(x), PoweredBy(x),
#endif
	VeteranAbilities(x),
	EliteAbilities(x),
	DebrisTypes(x),
	DebrisMaximums(x),
	Dock(x),
	VoiceSelect(x),
	VoiceSelectEnslaved(x),
	VoiceSelectDeactivated(x),
	VoiceMove(x),
	VoiceAttack(x),
	VoiceSpecialAttack(x),
	VoiceDie(x),
	VoiceFeedback(x),
	MoveSound(x),
	DieSound(x),
	DebrisAnims(x),
	Prerequisite(x),
	PrerequisiteOverride(x),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Requirements(x),
#endif
	CameoFilename(NULL),
	AltCameoFilename(NULL),
	Explosion(x),
	DestroyAnim(x),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	DamageParticleSystems(x), DamageSmoke(x), DamageSparks(x), DestroyParticleSystems(x),
#else
	DamageParticleSystems(),
	DestroyParticleSystems(),
#endif
	TurretAnimData(2, 1, 1, 1),
	BarrelAnimData(2, 1, 1, 1)
{
	bool found = false;
	for (int i = 0; i < TechnoTypes.Count(); i++) {
		if (TechnoTypes[i] == this) {
			found = true;
			break;
		}
	}
	if (!found) {
		TechnoTypes.Add(this);
	}
}

// FUNCTION: GAMEMD 0x00711AE0
TechnoTypeClass::~TechnoTypeClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    GameExtensions::Units::ForgetTurnType(*this);
	delete[] GunnerModes;
#endif
	if (CameoAllocated && CameoData != NULL) {
		delete (char *)CameoData;
		CameoData = NULL;
		CameoAllocated = false;
	}
	if (AltCameoAllocated && AltCameoData != NULL) {
		delete (char *)AltCameoData;
		AltCameoData = NULL;
		AltCameoAllocated = false;
	}
	AbstractTypePtrTracker.Delete(this);
	TechnoTypes.Delete(this);
}

// FUNCTION: GAMEMD 0x00711E80
bool TechnoTypeClass::CanUseWaypoint(void) const
{
	return(true);
}

// FUNCTION: GAMEMD 0x00711E90
bool TechnoTypeClass::CanAttackMove(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!PreventAttackMove && (Weapons[0].Weapon != NULL ||
		GameExtensions::TechnoFeatures(PH_ATTACK_MOVE_IGNORE_WEAPON_CHECK))) return true;
#else
	if (Weapons[0].Weapon != NULL) {
		if (!PreventAttackMove) {
			return(true);
		}
	}
#endif
	return(false);
}

// FUNCTION: GAMEMD 0x00711EB0
int TechnoTypeClass::Raw_Cost(void) const
{
	return(Cost);
}

// FUNCTION: GAMEMD 0x00711EC0
int TechnoTypeClass::Get_Ownable(void) const
{
	if (IsDoubleOwned && Session.Type != GAME_NORMAL) {
		return(0x7FFFFFFF);
	}
	return(Ownable);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void TechnoTypeClass::FlightSettings::Read(CCINIClass const &ini, char const *section)
{
	auto sound = [&](char const *key, int &value) {
		if (ini.Is_Present(section, key)) value = ini.Get_VocType(section, key, VOC_NONE);
	};
	sound("VoiceAirstrikeAttack", AttackVoice);
	sound("VoiceAirstrikeAbort", AbortVoice);
	sound("DigInSound", DigInSound);
	sound("DigOutSound", DigOutSound);
	if (ini.Is_Present(section, "DigIn")) {
		HasDigIn = true;
		DigIn = TGet_Class(ini, section, "DigIn", static_cast<AnimTypeClass *>(nullptr));
	}
	if (ini.Is_Present(section, "DigOut")) {
		HasDigOut = true;
		DigOut = TGet_Class(ini, section, "DigOut", static_cast<AnimTypeClass *>(nullptr));
	}
	ChuteRate = ini.Get_Int(section, "FallRate.Parachute", ChuteRate);
	FreeRate = ini.Get_Int(section, "FallRate.NoParachute", FreeRate);
	ChuteMax = ini.Get_Int(section, "FallRate.ParachuteMax", ChuteMax);
	FreeMax = ini.Get_Int(section, "FallRate.NoParachuteMax", FreeMax);
}

int TechnoTypeClass::FlightSettings::Fall_Speed(int speed, bool chute, int global) const
{
	const int limit = chute ? ChuteMax : FreeMax;
	const int cap = limit < 0 ? limit : global;
	const auto next = static_cast<long long>(speed) - (chute ? ChuteRate : FreeRate);
	return next < cap ? cap : next > INT_MAX ? INT_MAX : static_cast<int>(next);
}

int TechnoTypeClass::Cloaking_Stages() const
{
	if (CloakStages > 0) return CloakStages;
	return Rule->CloakingStages > 0 ? Rule->CloakingStages : 1;
}

VocType TechnoTypeClass::Cloaking_Sound(bool decloaking) const
{
	if (!decloaking) return CloakSound != VOC_NONE ? CloakSound : Rule->CloakSound;
	if (DecloakSound != VOC_NONE) return DecloakSound;
	return Rule->DecloakSound != VOC_NONE ? Rule->DecloakSound : Rule->CloakSound;
}

static int Production_Ticks(double value)
{
	if (!(value > 0)) return 0;
	return value >= INT_MAX ? INT_MAX : static_cast<int>(value);
}

int TechnoTypeClass::Build_Time_For(HouseClass const &owner, bool factoryBonus) const
{
	const auto &settings = BuildTime;
	int ticks = Production_Ticks(Time_To_Build() * owner.FUN_0050C0A0(this));
	ticks = Production_Ticks(ticks * BuildTimeMultiplier);
	const double power = owner.Power_Fraction();
	if (power < 1.0) {
		const double penalty = settings.LowPowerPenalty >= 0 ? settings.LowPowerPenalty : Rule->LowPowerPenaltyModifier;
		const double low = settings.MinLowPower >= 0 ? settings.MinLowPower : Rule->MinLowPowerProductionSpeed;
		const double high = settings.MaxLowPower >= 0 ? settings.MaxLowPower : Rule->MaxLowPowerProductionSpeed;
		double rate = 1.0 - (1.0 - power) * penalty;
		if (rate < low) rate = low;
		if (rate > high) rate = high;
		ticks = Production_Ticks(ticks / (rate >= 0.01 ? rate : 0.01));
	}

	const double factor = settings.MultipleFactory >= 0 ? settings.MultipleFactory : Rule->MultipleFactory;
	const auto kind = Fetch_RTTI();
	if (factoryBonus && factor > 0 && factor != 1 && ticks) {
		// Ares truncates after each factory. A single power would round differently.
		const auto lane = GameExtensions::Airport::Kind(*this);
		const bool naval = kind == RTTI_UNITTYPE && Naval;
		int count = GameExtensions::Counters::SpeedFactories(owner,lane,naval);
		while (count > 1) {
			const int next = Production_Ticks(ticks * factor);
			if (next == ticks) break;
			ticks = next;
			--count;
		}
	}
	if (kind == RTTI_BUILDINGTYPE && settings.Speed < 0 && static_cast<BuildingTypeClass const *>(this)->IsWall)
		ticks = Production_Ticks(ticks * Rule->WallBuildSpeedCoefficient);
	// This is the shared epilogue for actual products and sidebar estimates.
	if (GameExtensions::RulesActive()) {
		const auto* speed = GameExtensions::Lookup<YR_BuildSpeedV1>(YR_BUILD_SPEED_SERVICE, 1);
		if (speed && speed->scale) {
			static_assert(DIFF_EASY == 0 && DIFF_NORMAL == 1 && DIFF_HARD == 2);
			const bool human = owner.Is_Human_Player();
			const uint32_t level = human ? 0u : static_cast<uint32_t>(owner.AI_Difficulty());
			return speed->scale(speed->state, Name(), human, level, ticks);
		}
	}
	return ticks;
}
#endif
// FUNCTION: GAMEMD 0x00711EE0
int TechnoTypeClass::Time_To_Build(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int price = BuildTime.Cost >= 0 ? BuildTime.Cost : Cost;
	const double speed = BuildTime.Speed >= 0 ? BuildTime.Speed : Rule->BuildSpeedBias;
	return Production_Ticks(price * speed * (TICKS_PER_MINUTE / 1000.));
#else
	return(Cost * Rule->BuildSpeedBias * (TICKS_PER_MINUTE / 1000.));
#endif
}

// FUNCTION: GAMEMD 0x00711F00
int TechnoTypeClass::Cost_Of(HouseClass * house) const
{
	if (house != NULL) {
		float a = house->FUN_0050BDF0(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		float b = AresFactories::CostFactor(*this, house->FUN_0050BEB0(this));
#else
		float b = house->FUN_0050BEB0(this);
#endif
		return(Raw_Cost() * b * a);
	}
	return(Raw_Cost());
}

// FUNCTION: GAMEMD 0x00711F60
int TechnoTypeClass::GetRefund(HouseClass * house, bool unknown) const
{
	float refund = Rule->RefundPercent;
	if (unknown) {
		refund = 1.0f;
	}
	if (house != NULL) {
		float a = house->FUN_0050BDF0(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		float b = AresFactories::CostFactor(*this, house->FUN_0050BEB0(this));
#else
		float b = house->FUN_0050BEB0(this);
#endif
		if (Soylent != 0) {
			return(Soylent * a);
		}
		int c = Raw_Cost() * b * a;
		if (house->Is_Human_Player()) {
			c = c * refund;
		}
		return(c);
	}
	return(Raw_Cost() * refund);
}

// FUNCTION: GAMEMD 0x00712040
void const * TechnoTypeClass::Get_Cameo_Data(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return AltCameoData && Use_Alternate_Icon() ? AltCameoData : CameoData;
#else
	if (PlayerPtr != NULL && PlayerPtr->BarracksInfiltrated) {
		if (Fetch_RTTI() == RTTI_INFANTRYTYPE && AltCameoData != NULL && IsTrainable) {
			return(AltCameoData);
		}
	}
	if (PlayerPtr != NULL && PlayerPtr->WarFactoryInfiltrated) {
		if (Fetch_RTTI() == RTTI_UNITTYPE || (Fetch_RTTI() == RTTI_BUILDINGTYPE && UndeploysInto != NULL)) {
			if (AltCameoData != NULL && IsTrainable) {
				return(AltCameoData);
			}
		}
	}
	return(CameoData);
#endif
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool TechnoTypeClass::Use_Alternate_Icon() const
{
	if (!IsTrainable || !PlayerPtr) return false;
	if (AresRequirements::SpyVeteran(*PlayerPtr, *this)) return true;
	const auto type = Fetch_RTTI();
	return (PlayerPtr->BarracksInfiltrated && type == RTTI_INFANTRYTYPE)
		|| (PlayerPtr->WarFactoryInfiltrated && !Naval && type == RTTI_BUILDINGTYPE && UndeploysInto);
}
#endif
// FUNCTION: GAMEMD 0x007120D0
int TechnoTypeClass::Repair_Cost(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Keep the original integer rounding, including the minimum charge.
	const int steps = Rule->RepairStep > 0 ? MaxStrength / Rule->RepairStep : 1;
	const int raw = Raw_Cost();
	int cost = (raw / (steps > 0 ? steps : 1)) * Rule->RepairPercent;
	if (GameExtensions::Battle::Enabled(YR_B_ECONOMY) &&
		GameExtensions::Battle::Economy::Query(YR_B_ECON_REPAIR,Fetch_Heap_ID(),Fetch_RTTI(),MAX(cost,1)))
		cost=GameExtensions::Battle::Economy::RepairQuote(Fetch_Heap_ID(),Fetch_RTTI(),raw,MaxStrength,
			Rule->RepairStep,Rule->RepairPercent,MAX(cost,1));
#else
	int cost = (Raw_Cost()/(MaxStrength/Rule->RepairStep)) * Rule->RepairPercent;
#endif
	return(MAX(cost, 1));
}

// FUNCTION: GAMEMD 0x00712120
int TechnoTypeClass::Repair_Step(void) const
{
	return(Rule->RepairStep);
}

// FUNCTION: GAMEMD 0x00712130
bool TechnoTypeClass::Is_Two_Shooter(void) const
{
	WeaponTypeClass *pri = Weapons[0].Weapon;

	if (pri != NULL) {
		WeaponTypeClass *sec = Weapons[1].Weapon;

		if (pri == sec || pri->Burst > 1) {
			return(true);
		}

		if (sec != NULL && sec->Burst > 1) {
			return(true);
		}
	}
	return(false);
}

int __fastcall Palette_Scheme_Count(void);
void __cdecl FUN_004068E0(char const * format, ...);
void Exit_Process(int);
bool FUN_00717AE0(VoxelLibrary * library);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void Trace_Startup(char const *stage, HRESULT result);

// Ares 3.0p1 new/gunner. IFVMode and the legacy *TurretWeapon values are
// zero based. Only the numeric suffixes on Weapon* keys start at one.
void TechnoTypeClass::Read_Gunner_Modes(CCINIClass const &ini)
{
	const char *section = IniName;
	auto warning = [&](const char *key, int value, const char *reason) {
		char message[192];
		sprintf_s(message, "[%s] %s=%d %s", section, key, value, reason);
		Trace_Startup(message, E_INVALIDARG);
		OutputDebugStringA(message);
		OutputDebugStringA("\n");
	};
	auto count = [&](const char *key, int fallback) {
		const int n = ini.Get_Int(section, key, fallback);
		if (n >= 0 && n <= MAX_WEAPONS) return n;
		warning(key, n, "outside 0..127");
		return n < 0 ? 0 : int(MAX_WEAPONS);
	};
	Gunner = ini.Get_Bool(section, "Gunner", Gunner);
	const bool wasNumbered=NumberedWeapons || TurretCount>0;
	TurretCount = count("TurretCount", TurretCount);
	const int size = count("WeaponCount", WeaponCount);
	const bool before=NumberedWeapons;
	const int multi=GameExtensions::B3::Early(ini,section,before,YR_PLAN_MULTI_WEAPON);
	NumberedWeapons=multi<0 ? ini.Get_Bool(section,"MultiWeapon",before) : multi!=0;
	const bool numbered=NumberedWeapons || TurretCount>0;
	// TPoint3D's default constructor leaves its coordinates untouched.
	// A missing WeaponNFLH must never inherit stack data on a mode change.
	const auto clearSlot=[](YRWeaponDataStruct& slot) {
		slot.Weapon=nullptr;
		slot.FireFLH=Point3D(0,0,0);
		slot.BarrelLength=slot.BarrelThickness=0;
		slot.TurretLocked=false;
	};
	// A mode transition changes the meaning of the first two slots. On
	// shrink retire the discarded inline tail too, so later growth cannot
	// resurrect a stale weapon or FLH. Only affected slots at layer load;
	// tracking each individual key would add state and still require clearing.
	if ((before || NumberedWeapons) && (wasNumbered!=numbered || size<WeaponCount)) {
		const bool reset=wasNumbered!=numbered;
		const int end=reset && WeaponCount<2 ? 2 : WeaponCount;
		for (int i=reset ? 0 : size;i<end;++i) {
			if (i<INLINE_WEAPONS) {
				clearSlot(Weapons[i]);
				clearSlot(EliteWeapons[i]);
			} else if (GunnerModes) {
				clearSlot(GunnerModes[i].Normal);
				clearSlot(GunnerModes[i].Elite);
			}
		}
	}
	if (size != WeaponCount || (size && !GunnerModes)) {
		auto *next = size ? new GunnerMode[size] : nullptr;
		// Only when the configured count changes. Copy the retained prefix
		// and initialize the new tail in the same pass, never during a shot.
		const int common=GunnerModes ? (size < WeaponCount ? size : WeaponCount) : 0;
		for (int i=0;i<size;++i) {
			if (i<common) next[i]=GunnerModes[i];
			else {
				clearSlot(next[i].Normal);
				clearSlot(next[i].Elite);
			}
		}
		delete[] GunnerModes;
		GunnerModes = next;
		WeaponCount = size;
	}
	if (!Gunner || Fetch_RTTI() != RTTI_UNITTYPE) {
		// A map can disable Gunner and lower the turret count in the same layer.
		for (int i = 0; i < WeaponCount; ++i)
			if (GunnerModes[i].Turret >= TurretCount) GunnerModes[i].Turret = -1;
		return;
	}
	auto assign = [&](int slot, int turret, const char *key) {
		if (turret < -1 || turret >= TurretCount) {
			warning(key, turret, "is not a valid turret");
		} else {
			Set_Turret_Weapon(turret, slot);
		}
	};
	// Read the original mappings first. A map that only overrides an unrelated
	// setting must not reapply defaults or write to a negative slot.
	static constexpr const char *legacy[] = {
		"Normal", "Repair", "MachineGun", "Flak", "Pistol", "Sniper", "Shock", "Explode",
		"BrainBlast", "RadCannon", "Chrono", "TerroristExplode", "Cow", "Initiate", "Virus",
		"YuriPrime", "Guardian"
	};
	char key[48];
	for (int i = 0; i < int(sizeof(legacy) / sizeof(legacy[0])); ++i) {
		sprintf(key, "%sTurretWeapon", legacy[i]);
		const int slot = ini.Get_Int(section, key, -1);
		if (slot == -1) continue;
		if (unsigned(slot) >= unsigned(WeaponCount)) {
			warning(key, slot, "is not a valid weapon");
			continue;
		}
		sprintf(key, "%sTurretIndex", legacy[i]);
		assign(slot, ini.Get_Int(section, key, i < 4 ? i : 0), key);
	}
	for (int i = 0; i < WeaponCount; ++i) {
		auto &mode = GunnerModes[i];
		if (mode.Turret >= TurretCount) mode.Turret = -1;
		sprintf(key, "WeaponTurretIndex%d", i + 1);
		if (ini.Is_Present(section, key)) assign(i, ini.Get_Int(section, key, mode.Turret), key);
		sprintf(key, "WeaponUIName%d", i + 1);
		if (ini.Is_Present(section, key)) {
			char label[33]{};
			ini.Get_String(section, key, "", label, sizeof(label));
			if (!stricmp(label, "none") || !stricmp(label, "<none>")) label[0] = 0;
			if (strlen(label) >= sizeof(mode.Label)) {
				warning(key, int(strlen(label)), "exceeds the CSF label length limit");
			} else {
				memset(mode.Label, 0, sizeof(mode.Label));
				strcpy(mode.Label, label);
			}
		}
	}
}

HRESULT TechnoTypeClass::Load_Gunner_Modes(IStream *stream)
{
	if (unsigned(WeaponCount) > MAX_WEAPONS || unsigned(TurretCount) > MAX_WEAPONS) return STG_E_INVALIDHEADER;
	if (!WeaponCount) return S_OK;
	auto *next = new GunnerMode[WeaponCount];
	auto hr = Read_Exact(stream, next, ULONG(sizeof(GunnerMode) * WeaponCount));
	if (FAILED(hr)) { delete[] next; return hr; }
	for (int i = 0; i < WeaponCount; ++i) {
		if (next[i].Label[31] || next[i].Turret < -1 || next[i].Turret >= TurretCount) {
			delete[] next;
			return STG_E_INVALIDHEADER;
		}
	}
	delete[] GunnerModes;
	GunnerModes = next;
	for (int i = INLINE_WEAPONS; i < WeaponCount; ++i) {
		Swizzle_Pointer(&GunnerModes[i].Normal.Weapon);
		Swizzle_Pointer(&GunnerModes[i].Elite.Weapon);
	}
	return S_OK;
}

HRESULT TechnoTypeClass::Save_Gunner_Modes(IStream *stream) const
{
	if (unsigned(WeaponCount) > MAX_WEAPONS || unsigned(TurretCount) > MAX_WEAPONS ||
		(WeaponCount && !GunnerModes)) return STG_E_INVALIDHEADER;
	return WeaponCount ? Write_Exact(stream, GunnerModes, ULONG(sizeof(GunnerMode) * WeaponCount)) : S_OK;
}
#endif

static inline int Read_Sound(CCINIClass const & ini, char const * section, char const * key, int fallback)
{
	char sound[128];
	if (ini.Get_String(section, key, "", sound, sizeof(sound)) != 0) {
		int index = VocClass::FindIndex(sound);
		if (index != -1)
			return index;
	}
	return fallback;
}

static inline int _Scale_To_256(int val)
{
	val = MIN(val, 100);
	val = MAX(val, 0);
	val = ((val * (MPH_LIGHT_SPEED + 1)) / 100);
	val = MIN(val, MPH_LIGHT_SPEED);
	return (val);
}

// FUNCTION: GAMEMD 0x00712170
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void TechnoTypeClass::Read_Jumpjet_Controls(CCINIClass const &ini)
{
    const bool defaults=ini.Is_Present("JumpjetControls");
    const bool local=ini.Is_Present(IniName);
    if (!defaults && !local) return;
    // Fixed fields, keyed lookups only. Rules and map use the same binding.
    auto bind=[&]<class T>(int bit,const char* globalKey,const char* typeKey,
                           T& field,T low={},T high={}) {
        if (local && YR::Config::ReadValue(ini,IniName,typeKey,field,low,high))
            ExplicitTypeKeys|=1u<<bit;
        else if (defaults && !(ExplicitTypeKeys & (1u<<bit)))
            YR::Config::ReadValue(ini,"JumpjetControls",globalKey,field,low,high);
    };
    bind(0,"TurnRate","JumpjetTurnRate",JumpjetTurnRate,1,255);
    bind(1,"Speed","JumpjetSpeed",JumpjetSpeed,1,INT_MAX/50);
    bind(2,"Climb","JumpjetClimb",JumpjetClimb,0.f,65535.f);
    bind(3,"Crash","JumpjetCrash",JumpjetCrash,0.f,65535.f);
    bind(4,"CruiseHeight","JumpjetHeight",JumpjetHeight,0,INT_MAX/2);
    bind(5,"Acceleration","JumpjetAccel",JumpjetAccel,0.f,65535.f);
    bind(6,"WobblesPerSecond","JumpjetWobbles",JumpjetWobbles,0.f,65535.f);
    bind(7,"NoWobbles","JumpjetNoWobbles",JumpjetNoWobbles);
    bind(8,"WobbleDeviation","JumpjetDeviation",JumpjetDeviation,0,INT_MAX/2);
    if (local) YR::Config::ReadValue(ini,IniName,"CrashROT",JumpjetCrashROT,-1,255);
    const int previous=int(JumpjetRotateOnCrash) | ((ExplicitTypeKeys&(1u<<9)) ? 2 : 0);
    int rotation{};
    if (GameExtensions::RuleViews::LayerOption(ini,PH_LAYER_ROTATION,previous,rotation,IniName)) {
        JumpjetRotateOnCrash=(rotation&1)!=0;
        ExplicitTypeKeys=(ExplicitTypeKeys&~(1u<<9)) | ((rotation&2) ? 1u<<9 : 0);
    } else bind(9,"RotateOnCrash","JumpjetRotateOnCrash",JumpjetRotateOnCrash);
    if (GameExtensions::Battle::Enabled(YR_B_RULE_LAYER)) {
        const int parsed=int(JumpjetRotateOnCrash) | ((ExplicitTypeKeys&(1u<<9)) ? 2 : 0);
        rotation=GameExtensions::Battle::RuleLayer(YR_B_LAYER_ROTATION,previous,parsed,Fetch_Heap_ID());
        JumpjetRotateOnCrash=(rotation&1)!=0;
        ExplicitTypeKeys=(ExplicitTypeKeys&~(1u<<9)) | ((rotation&2) ? 1u<<9 : 0);
    }
}
#endif

bool TechnoTypeClass::Read_INI(CCINIClass & ini)
{
	ini.Reset();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    Read_Jumpjet_Controls(ini);
    // This layer can supply just a global section, with no type section.
    auto bindDefault=[&]<class T>(unsigned bit,const char* section,const char* key,T& value) {
        constexpr T low=(std::numeric_limits<T>::lowest)(), high=(std::numeric_limits<T>::max)();
        if (YR::Config::ReadValue(ini,IniName,key,value,low,high))
            ExplicitTypeKeys|=1u<<bit;
        else if (!(ExplicitTypeKeys & (1u<<bit)))
            YR::Config::ReadValue(ini,section,key,value,low,high);
    };
    bindDefault(10,"General","DefaultToGuardArea",DefaultToGuardArea);
    bindDefault(11,"AudioVisual","LeptonMindControlOffset",LeptonMindControlOffset);
    bindDefault(12,"AudioVisual","MindControlRingOffset",MindControlRingOffset);
#endif
	if (BASECLASS::Read_INI(ini)) {
		LandTargeting = ini.Get_Int(IniName, "LandTargeting", LandTargeting);
		NavalTargeting = ini.Get_Int(IniName, "NavalTargeting", NavalTargeting);
		Speed = ini.Get_SpeedType(IniName, "SpeedType", Speed);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		CanBeHidden = YR::Common::Config::Key{ArtINI, IniName, "CanBeHidden"}.Boolean(CanBeHidden);
#else
		CanBeHidden = ArtINI.Get_Bool(IniName, "CanBeHidden", CanBeHidden);
#endif
		IsTypeImmune = ini.Get_Bool(IniName, "TypeImmune", IsTypeImmune);
		WalkRate = ini.Get_Int(IniName, "WalkRate", WalkRate);
		IdleRate = ini.Get_Int(IniName, "IdleRate", IdleRate);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AirRate = ini.Get_Int(IniName, "AirRate", AirRate);
		if (AirRate < 0) AirRate = 0;
#endif
		IsMoveToShroud = ini.Get_Bool(IniName, "MoveToShroud", IsMoveToShroud);
		IsTrain = ini.Get_Bool(IniName, "IsTrain", IsTrain);
		IsDoubleOwned = ini.Get_Bool(IniName, "DoubleOwned", IsDoubleOwned);
		ThreatRange = ini.Get_Lepton(IniName, "GuardRange", ThreatRange);
		IsExploding = ini.Get_Bool(IniName, "Explodes", IsExploding);
		DeathWeapon = TGet_Class(ini, IniName, "DeathWeapon", DeathWeapon);
		DeathWeaponDamageModifier = ini.Get_Float(IniName, "DeathWeaponDamageModifier", DeathWeaponDamageModifier);
		FlightLevel = ini.Get_Int(IniName, "FlightLevel", FlightLevel);
		IsDropship = ini.Get_Bool(IniName, "IsDropship", IsDropship);
		{
			const double pitch = ini.Get_Float(IniName, "PitchAngle", -1.0);
			if (pitch != -1.0)
				PitchAngle = pitch * (3.14159265358979323846 / 180.0);
			const double roll = ini.Get_Float(IniName, "RollAngle", -1.0);
			if (roll != -1.0)
				RollAngle = roll * (3.14159265358979323846 / 180.0);
		}
		PitchSpeed = ini.Get_Float(IniName, "PitchSpeed", PitchSpeed);
		Locomotor = ini.Get_CLSID(IniName, "Locomotor", Locomotor);
		CloakingSpeed = ini.Get_Int(IniName, "CloakingSpeed", CloakingSpeed);
		ThreatAvoidanceCoefficient = ini.Get_Float(IniName, "ThreatAvoidanceCoefficient", ThreatAvoidanceCoefficient);
		SlowdownDistance = ini.Get_Int(IniName, "SlowdownDistance", SlowdownDistance);
		DeaccelerationFactor = ini.Get_Float(IniName, "DeaccelerationFactor", DeaccelerationFactor);
		AccelerationFactor = ini.Get_Float(IniName, "AccelerationFactor", AccelerationFactor);
		Weight = ini.Get_Float(IniName, "Weight", Weight);
		PhysicalSize = ini.Get_Float(IniName, "PhysicalSize", PhysicalSize);
		Size = ini.Get_Float(IniName, "Size", Size);
		SizeLimit = ini.Get_Float(IniName, "SizeLimit", SizeLimit);
		HoverAttack = ini.Get_Bool(IniName, "HoverAttack", HoverAttack);
		VHPScan = ini.Get_VHPScan(IniName, "VHPScan", VHPScan);
		MaxDebris = ini.Get_Int(IniName, "MaxDebris", MaxDebris);
		MinDebris = ini.Get_Int(IniName, "MinDebris", MinDebris);
		if (MinDebris < 0)
			MinDebris = 0;
		if (MaxDebris < MinDebris)
			MaxDebris = MinDebris;

		DebrisTypes = TGet_TypeList<VoxelAnimTypeClass>(ini, IniName, "DebrisTypes", DebrisTypes);
		DebrisMaximums = ini.Get_IntList(IniName, "DebrisMaximums", DebrisMaximums);
		DebrisAnims = TGet_TypeList<AnimTypeClass>(ini, IniName, "DebrisAnims", DebrisAnims);

		HasTurretTooltips = ini.Get_Bool(IniName, "HasTurretTooltips", HasTurretTooltips);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Read_Gunner_Modes(ini);
#else
		TurretCount = ini.Get_Int(IniName, "TurretCount", TurretCount);
		WeaponCount = ini.Get_Int(IniName, "WeaponCount", WeaponCount);
#endif
		IsChargeTurret = ini.Get_Bool(IniName, "IsChargeTurret", IsChargeTurret);
		ClearAllWeapons = ini.Get_Bool(IniName, "ClearAllWeapons", ClearAllWeapons);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (TurretCount>0 || NumberedWeapons) {
#else
		if (TurretCount > 0) {
#endif
			for (int index = 0; index < WeaponCount; index++) {
				char key[12], elite[16];
				sprintf(key, "Weapon%d", index + 1);
				sprintf(elite, "EliteWeapon%d", index + 1);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				auto &normalData = index < INLINE_WEAPONS ? Weapons[index] : GunnerModes[index].Normal;
				auto &eliteData = index < INLINE_WEAPONS ? EliteWeapons[index] : GunnerModes[index].Elite;
				normalData.Weapon = TGet_Class(ini, IniName, key, normalData.Weapon);
				eliteData.Weapon = TGet_Class(ini, IniName, elite, eliteData.Weapon);
				if (NumberedWeapons && !TurretCount && ClearAllWeapons)
					normalData.Weapon=eliteData.Weapon=nullptr;
#else
				Weapons[index].Weapon = TGet_Class(ini, IniName, key, Weapons[index].Weapon);
				EliteWeapons[index].Weapon = TGet_Class(ini, IniName, elite, EliteWeapons[index].Weapon);
#endif
			}
		} else if (!ClearAllWeapons) {
			Weapons[0].Weapon = TGet_Class(ini, IniName, "Primary", Weapons[0].Weapon);
			Weapons[1].Weapon = TGet_Class(ini, IniName, "Secondary", Weapons[1].Weapon);
			EliteWeapons[0].Weapon = TGet_Class(ini, IniName, "ElitePrimary", EliteWeapons[0].Weapon);
			EliteWeapons[1].Weapon = TGet_Class(ini, IniName, "EliteSecondary", EliteWeapons[1].Weapon);
		}
		if (ClearAllWeapons) {
			Weapons[0].Weapon = 0;
			Weapons[1].Weapon = 0;
			EliteWeapons[0].Weapon = 0;
			EliteWeapons[1].Weapon = 0;
		}

		VoiceMove = ini.Get_VocType_List(ini, IniName, "VoiceMove", VoiceMove);
		VoiceSelect = ini.Get_VocType_List(ini, IniName, "VoiceSelect", VoiceSelect);
		VoiceSelectEnslaved = ini.Get_VocType_List(ini, IniName, "VoiceSelectEnslaved", VoiceSelectEnslaved);
		VoiceSelectDeactivated = ini.Get_VocType_List(ini, IniName, "VoiceSelectDeactivated", VoiceSelectDeactivated);
		VoiceAttack = ini.Get_VocType_List(ini, IniName, "VoiceAttack", VoiceAttack);
		VoiceSpecialAttack = ini.Get_VocType_List(ini, IniName, "VoiceSpecialAttack", VoiceSpecialAttack);
		VoiceDie = ini.Get_VocType_List(ini, IniName, "VoiceDie", VoiceDie);
		VoiceFeedback = ini.Get_VocType_List(ini, IniName, "VoiceFeedback", VoiceFeedback);

		AuxSound1 = (VocType)Read_Sound(ini, IniName, "AuxSound1", AuxSound1);
		AuxSound2 = (VocType)Read_Sound(ini, IniName, "AuxSound2", AuxSound2);
		CreateSound = Read_Sound(ini, IniName, "CreateSound", CreateSound);
		DamageSound = Read_Sound(ini, IniName, "DamageSound", DamageSound);
		ImpactWaterSound = Read_Sound(ini, IniName, "ImpactWaterSound", ImpactWaterSound);
		ImpactLandSound = Read_Sound(ini, IniName, "ImpactLandSound", ImpactLandSound);
		CrashingSound = Read_Sound(ini, IniName, "CrashingSound", CrashingSound);
		SinkingSound = Read_Sound(ini, IniName, "SinkingSound", SinkingSound);
		VoiceFalling = Read_Sound(ini, IniName, "VoiceFalling", VoiceFalling);
		VoiceCrashing = Read_Sound(ini, IniName, "VoiceCrashing", VoiceCrashing);
		VoiceSinking = Read_Sound(ini, IniName, "VoiceSinking", VoiceSinking);
		VoiceEnter = Read_Sound(ini, IniName, "VoiceEnter", VoiceEnter);
		VoiceCapture = Read_Sound(ini, IniName, "VoiceCapture", VoiceCapture);
		IsCloakStop = ini.Get_Bool(IniName, "CloakStop", IsCloakStop);
		Capacity = ini.Get_Int(IniName, "Storage", Capacity);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		TiberiumSpill = ini.Get_Bool(IniName, "TiberiumSpill", TiberiumSpill);
		Bounty = ini.Get_Bool(IniName, "Bounty", Bounty);
		if (ini.Is_Present(IniName, "Bounty.Display"))
			BountyDisplay = ini.Get_Bool(IniName, "Bounty.Display", false);
		if (ini.Is_Present(IniName, "Bounty.Value"))
			BountyValues[0] = BountyValues[1] = BountyValues[2] = ini.Get_Int(IniName, "Bounty.Value", 0);
		BountyValues[0] = ini.Get_Int(IniName, "Bounty.RookieValue", BountyValues[0]);
		BountyValues[1] = ini.Get_Int(IniName, "Bounty.VeteranValue", BountyValues[1]);
		BountyValues[2] = ini.Get_Int(IniName, "Bounty.EliteValue", BountyValues[2]);
#endif
		BuildLimit = ini.Get_Int(IniName, "BuildLimit", BuildLimit);
		Category = ini.Get_CategoryType(IniName, "Category", Category);

		Dock = TGet_TypeList<BuildingTypeClass>(ini, IniName, "Dock", Dock);
		DeploysInto = TGet_Class(ini, IniName, "DeploysInto", DeploysInto);
		UndeploysInto = TGet_Class(ini, IniName, "UndeploysInto", UndeploysInto);
		PowersUnit = TGet_Class(ini, IniName, "PowersUnit", PowersUnit);
		PoweredUnit = ini.Get_Bool(IniName, "PoweredUnit", PoweredUnit);
		IsLightningRod = ini.Get_Bool(IniName, "LightningRod", IsLightningRod);
		IsManualReload = ini.Get_Bool(IniName, "ManualReload", IsManualReload);
		TurretSpins = ini.Get_Bool(IniName, "TurretSpins", TurretSpins);
		TiltCrashJumpjet = ini.Get_Bool(IniName, "TiltCrashJumpjet", TiltCrashJumpjet);
		IsTurretEquipped = ini.Get_Bool(IniName, "Turret", IsTurretEquipped);
		TurretRotateSound = Read_Sound(ini, IniName, "TurretRotateSound", TurretRotateSound);
		EnterTransportSound = Read_Sound(ini, IniName, "EnterTransportSound", EnterTransportSound);
		LeaveTransportSound = Read_Sound(ini, IniName, "LeaveTransportSound", LeaveTransportSound);
		MoveSound = ini.Get_VocType_List(ini, IniName, "MoveSound", MoveSound);
		DieSound = ini.Get_VocType_List(ini, IniName, "DieSound", DieSound);
		DeploySound = Read_Sound(ini, IniName, "DeploySound", DeploySound);
		UndeploySound = Read_Sound(ini, IniName, "UndeploySound", UndeploySound);
		ChronoInSound = Read_Sound(ini, IniName, "ChronoInSound", ChronoInSound);
		ChronoOutSound = Read_Sound(ini, IniName, "ChronoOutSound", ChronoOutSound);
		VoiceHarvest = Read_Sound(ini, IniName, "VoiceHarvest", VoiceHarvest);
		VoicePrimaryWeaponAttack = Read_Sound(ini, IniName, "VoicePrimaryWeaponAttack", VoicePrimaryWeaponAttack);
		VoicePrimaryEliteWeaponAttack = Read_Sound(ini, IniName, "VoicePrimaryEliteWeaponAttack", VoicePrimaryEliteWeaponAttack);
		VoiceSecondaryWeaponAttack = Read_Sound(ini, IniName, "VoiceSecondaryWeaponAttack", VoiceSecondaryWeaponAttack);
		VoiceSecondaryEliteWeaponAttack = Read_Sound(ini, IniName, "VoiceSecondaryEliteWeaponAttack", VoiceSecondaryEliteWeaponAttack);
		VoiceDeploy = Read_Sound(ini, IniName, "VoiceDeploy", VoiceDeploy);
		VoiceUndeploy = Read_Sound(ini, IniName, "VoiceUndeploy", VoiceUndeploy);
		EnterGrinderSound = Read_Sound(ini, IniName, "EnterGrinderSound", EnterGrinderSound);
		LeaveGrinderSound = Read_Sound(ini, IniName, "LeaveGrinderSound", LeaveGrinderSound);
		EnterBioReactorSound = Read_Sound(ini, IniName, "EnterBioReactorSound", EnterBioReactorSound);
		LeaveBioReactorSound = Read_Sound(ini, IniName, "LeaveBioReactorSound", LeaveBioReactorSound);
		ActivateSound = Read_Sound(ini, IniName, "ActivateSound", ActivateSound);
		DeactivateSound = Read_Sound(ini, IniName, "DeactivateSound", DeactivateSound);
		MindClearedSound = Read_Sound(ini, IniName, "MindClearedSound", MindClearedSound);

		Explosion = TGet_TypeList<AnimTypeClass>(ini, IniName, "Explosion", Explosion);
		DestroyAnim = TGet_TypeList<AnimTypeClass>(ini, IniName, "DestroyAnim", DestroyAnim);
		NaturalParticleSystem = TGet_Class(ini, IniName, "NaturalParticleSystem", NaturalParticleSystem);
		RefinerySmokeParticleSystem = TGet_Class(ini, IniName, "RefinerySmokeParticleSystem", RefinerySmokeParticleSystem);
		NaturalParticleLocation = ini.Get_Offset(IniName, "NaturalParticleLocation", NaturalParticleLocation);
		DamageParticleSystems = TGet_TypeList<ParticleSystemTypeClass>(ini, IniName, "DamageParticleSystems", DamageParticleSystems);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (ini.Is_Present(IniName, "DamageSparks")) {
			IsDamageSparks = ini.Get_Bool(IniName, "DamageSparks", IsDamageSparks);
			HasSparkFlag = true;
		}
		auto readParticles = [&](const char *key, bool &specified, ParticleList &out) {
			if (!ini.Is_Present(IniName, key)) return;
			specified = true;
			out = TGet_TypeList<ParticleSystemTypeClass>(ini, IniName, key, ParticleList());
		};
		readParticles("DamageSmokeParticleSystems", HasDamageSmoke, DamageSmoke);
		readParticles("DamageSparksParticleSystems", HasDamageSparks, DamageSparks);
#endif
		DestroyParticleSystems = TGet_TypeList<ParticleSystemTypeClass>(ini, IniName, "DestroyParticleSystems", DestroyParticleSystems);
		DamageSmokeOffset = ini.Get_Offset(IniName, "DamageSmokeOffset", DamageSmokeOffset);
		DamSmkOffScrnRel = ini.Get_Bool(IniName, "DamSmkOffScrnRel", DamSmkOffScrnRel);
		DestroySmokeOffset = ini.Get_Offset(IniName, "DestroySmokeOffset", DestroySmokeOffset);
		RefinerySmokeOffsetOne = ini.Get_Offset(IniName, "RefinerySmokeOffsetOne", RefinerySmokeOffsetOne);
		RefinerySmokeOffsetTwo = ini.Get_Offset(IniName, "RefinerySmokeOffsetTwo", RefinerySmokeOffsetTwo);
		RefinerySmokeOffsetThree = ini.Get_Offset(IniName, "RefinerySmokeOffsetThree", RefinerySmokeOffsetThree);
		RefinerySmokeOffsetFour = ini.Get_Offset(IniName, "RefinerySmokeOffsetFour", RefinerySmokeOffsetFour);
		IsNominal = ini.Get_Bool(IniName, "Nominal", IsNominal);
		DontScore = ini.Get_Bool(IniName, "DontScore", DontScore);
		DamageSelf = ini.Get_Bool(IniName, "DamageSelf", DamageSelf);
		IsCloakable = ini.Get_Bool(IniName, "Cloakable", IsCloakable);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		CloakAllowed = ini.Get_Bool(IniName, "Cloakable.Allowed", CloakAllowed);
		CloakDeployed = ini.Get_Bool(IniName, "Cloakable.Deployed", CloakDeployed);
		CloakPowered = ini.Get_Bool(IniName, "Cloakable.Powered", CloakPowered);
		CloakStages = ini.Get_Int(IniName, "Cloakable.Stages", CloakStages);
		CloakSound = ini.Get_VocType(IniName, "CloakSound", CloakSound);
		DecloakSound = ini.Get_VocType(IniName, "DecloakSound", DecloakSound);
#endif
		GapGenerator = ini.Get_Bool(IniName, "GapGenerator", GapGenerator);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GapRadiusInCells = ini.Get_Int(IniName, "GapRadiusInCells", GapRadiusInCells);
#else
		GapRadiusInCells = static_cast<char>(ini.Get_Int(IniName, "GapRadiusInCells", GapRadiusInCells));
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		SuperGapRadiusInCells = ini.Get_Int(IniName, "SuperGapRadiusInCells", SuperGapRadiusInCells);
#else
		SuperGapRadiusInCells = static_cast<char>(ini.Get_Int(IniName, "SuperGapRadiusInCells", SuperGapRadiusInCells));
#endif
		Teleporter = ini.Get_Bool(IniName, "Teleporter", Teleporter);
		IsScanner = ini.Get_Bool(IniName, "Sensors", IsScanner);
		IsGattling = ini.Get_Bool(IniName, "IsGattling", IsGattling);
		WeaponStages = ini.Get_Int(IniName, "WeaponStages", WeaponStages);
		RateUp = ini.Get_Int(IniName, "RateUp", RateUp);
		RateDown = ini.Get_Int(IniName, "RateDown", RateDown);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (IsGattling) {
			if (WeaponStages < 0) WeaponStages = 0;
			if (WeaponStages > int(_countof(WeaponStage))) WeaponStages = int(_countof(WeaponStage));
#else
		if (IsGattling && WeaponStages > 1) {
#endif
			for (int index = 0; index < WeaponStages; ++index) {
				char key[8], elite_key[12];
				sprintf(key, "Stage%d", index + 1);
				sprintf(elite_key, "EliteStage%d", index + 1);
				WeaponStage[index] = ini.Get_Int(IniName, key, WeaponStage[index]);
				EliteStage[index] = ini.Get_Int(IniName, elite_key, EliteStage[index]);
			}
		}
		PipScale = ini.Get_PipScaleType(IniName, "PipScale", PipScale);
		PipsDrawForAll = ini.Get_Bool(IniName, "PipsDrawForAll", PipsDrawForAll);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		LeptonMindControlOffset = ini.Get_Int(IniName, "LeptonMindControlOffset", LeptonMindControlOffset);
#endif
		PixelSelectionBracketDelta = ini.Get_Int(IniName, "PixelSelectionBracketDelta", PixelSelectionBracketDelta);
		PipWrap = ini.Get_Int(IniName, "PipWrap", PipWrap);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Requirements.Read(ini, *this);
#else
		Prerequisite = ini.Get_BuildingType_List(ini, IniName, "Prerequisite", Prerequisite);
		PrerequisiteOverride = ini.Get_BuildingType_List(ini, IniName, "PrerequisiteOverride", PrerequisiteOverride);
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		BaseSightRange = ini.Get_Int(IniName, "Sight", BaseSightRange);
		SightRange = BaseSightRange;
#else
		SightRange = ini.Get_Int(IniName, "Sight", SightRange);
#endif
		ReselectIfLimboed = ini.Get_Bool(IniName, "ReselectIfLimboed", ReselectIfLimboed);
		RejoinTeamIfLimboed = ini.Get_Bool(IniName, "RejoinTeamIfLimboed", RejoinTeamIfLimboed);
		SensorsSight = ini.Get_Int(IniName, "SensorsSight", SensorsSight);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		SensorWarn = ini.Get_Bool(IniName, "SensorArray.Warn", SensorWarn);
#endif
		DetectDisguiseRange = ini.Get_Int(IniName, "DetectDisguiseRange", DetectDisguiseRange);
		BombSight = ini.Get_Int(IniName, "BombSight", BombSight);
		LeadershipRating = ini.Get_Int(IniName, "LeadershipRating", LeadershipRating);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		MindControlRingOffset = ini.Get_Int(IniName, "MindControlRingOffset", MindControlRingOffset);
#endif
		BuildTimeMultiplier = ini.Get_Float(IniName, "BuildTimeMultiplier", BuildTimeMultiplier);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ProductionRules.Read(ini, *this);
		Defence.Read(ini, IniName);
		DesignatorRange = ini.Get_Int(IniName, "DesignatorRange", DesignatorRange);
		InhibitorRange = ini.Get_Int(IniName, "InhibitorRange", InhibitorRange);
		InitialPayload.Read(ini, *this);
		Insignia.Read(ini, IniName);
		Passengers.Read(ini, IniName);
		if (Fetch_RTTI() == RTTI_UNITTYPE)
			PassengersBySize = ini.Get_Bool(IniName, "Passengers.BySize", PassengersBySize);
		Healing.Read(ini, IniName);
		Cursors.Read(ini, IniName, Fetch_RTTI() == RTTI_BUILDINGTYPE);
		if (ini.Is_Present(IniName, "GroupAs"))
			ini.Get_String(IniName, "GroupAs", "", GroupAs, sizeof(GroupAs));
		CanDrive = ini.Get_Bool(IniName, "CanDrive", CanDrive);
		CanBeDriven = ini.Get_Bool(IniName, "CanBeDriven", CanBeDriven);
		HijackerAllowed = ini.Get_Bool(IniName, "VehicleThief.Allowed", HijackerAllowed);
		HijackerOneTime = ini.Get_Bool(IniName, "VehicleThief.OneTime", HijackerOneTime);
		HijackerBreakMindControl = ini.Get_Bool(IniName, "VehicleThief.BreakMindControl", HijackerBreakMindControl);
		HijackerKillPilots = ini.Get_Int(IniName, "VehicleThief.KillPilots", HijackerKillPilots);
		if (ini.Is_Present(IniName, "VehicleThief.EnterSound"))
			HijackerEnterSound = Read_Sound(ini, IniName, "VehicleThief.EnterSound", -1);
		if (ini.Is_Present(IniName, "VehicleThief.LeaveSound"))
			HijackerLeaveSound = Read_Sound(ini, IniName, "VehicleThief.LeaveSound", -1);
		char op[16];
		if (ini.Get_String(IniName, "Operator", "", op, sizeof(op))) {
			AnyOperator = _stricmp(op, "_ANY_") == 0;
			if (AnyOperator || !_stricmp(op, "none")) Operators.Words.Clear();
			else Operators.Read(ini, IniName, "Operator", true);
		}
		if (Fetch_RTTI() == RTTI_UNITTYPE && ini.Is_Present(IniName, "PoweredBy")) {
			PoweredBy.Words.Clear();
			PoweredBy.Read(ini, IniName, "PoweredBy", false);
			BuildingIndex::RegisterSources(*this);
		}
		Conversion.Read(ini, *this);
		TurretROT = ini.Get_Int(IniName, "TurretROT", TurretROT);
		if (TurretROT < 0 || TurretROT > 127) TurretROT = -1;
		DeployDir = ini.Get_Int(IniName, "DeployDir", DeployDir);
		if (DeployDir < 0 || DeployDir > 7) DeployDir = -1;
		ParachuteAnim = AresDrop::ReadChute(ini, IniName, ParachuteAnim);
		Flight.Read(ini, IniName);
		if (ini.Is_Present(IniName, "ImmuneToEMP")) ImmuneToEMP = ini.Get_Bool(IniName, "ImmuneToEMP", ImmuneToEMP > 0);
		if (ini.Is_Present(IniName, "ImmuneToBerserk")) ImmuneToBerserk = ini.Get_Bool(IniName, "ImmuneToBerserk", ImmuneToBerserk > 0);
		BerserkROFMultiplier = ini.Get_Float(IniName, "Berserk.ROFMultiplier", BerserkROFMultiplier);
		EMPModifier = ini.Get_Float(IniName, "EMP.Modifier", EMPModifier);
		CurtainModifier = ini.Get_Float(IniName, "IronCurtain.Modifier", CurtainModifier);
		RadialIndicatorRadius = ini.Get_Int(IniName, "RadialIndicatorRadius", RadialIndicatorRadius);
		if (ini.Is_Present(IniName, "SlamSound")) SlamSound = ini.Get_VocType(IniName, "SlamSound", VOC_NONE);
		EMPThreshold = AresEMP::ReadThreshold(ini, IniName, EMPThreshold);
		Effect.Read(ini, IniName);
		AresEMP::ReadSparkles(ini, IniName, EMPSparkles, HasEMPSparkles);
		Harvest.LongScan = ini.Get_Int(IniName, "Harvester.LongScan", Harvest.LongScan);
		Harvest.ShortScan = ini.Get_Int(IniName, "Harvester.ShortScan", Harvest.ShortScan);
		Harvest.ScanCorrection = ini.Get_Int(IniName, "Harvester.ScanCorrection", Harvest.ScanCorrection);
		Harvest.TooFarDistance = ini.Get_Int(IniName, "Harvester.TooFarDistance", Harvest.TooFarDistance);
		Harvest.KickDelay = ini.Get_Int(IniName, "Harvester.KickDelay", Harvest.KickDelay);
		BuildTime.Speed = ini.Get_Float(IniName, "BuildTime.Speed", BuildTime.Speed);
		BuildTime.Cost = ini.Get_Int(IniName, "BuildTime.Cost", BuildTime.Cost);
		BuildTime.LowPowerPenalty = ini.Get_Float(IniName, "BuildTime.LowPowerPenalty", BuildTime.LowPowerPenalty);
		BuildTime.MinLowPower = ini.Get_Float(IniName, "BuildTime.MinLowPower", BuildTime.MinLowPower);
		BuildTime.MaxLowPower = ini.Get_Float(IniName, "BuildTime.MaxLowPower", BuildTime.MaxLowPower);
		BuildTime.MultipleFactory = ini.Get_Float(IniName, "BuildTime.MultipleFactory", BuildTime.MultipleFactory);
#endif
		RevealToAll = ini.Get_Bool(IniName, "RevealToAll", RevealToAll);
		Drainable = ini.Get_Bool(IniName, "Drainable", Drainable);
		OpenTopped = ini.Get_Bool(IniName, "OpenTopped", OpenTopped);
		ResourceGatherer = ini.Get_Bool(IniName, "ResourceGatherer", ResourceGatherer);
		ResourceDestination = ini.Get_Bool(IniName, "ResourceDestination", ResourceDestination);
		CanDisguise = ini.Get_Bool(IniName, "CanDisguise", CanDisguise);
		PermaDisguise = ini.Get_Bool(IniName, "PermaDisguise", PermaDisguise);
		DetectDisguise = ini.Get_Bool(IniName, "DetectDisguise", DetectDisguise);
		DisguiseWhenStill = ini.Get_Bool(IniName, "DisguiseWhenStill", DisguiseWhenStill);
		CanPassiveAquire = ini.Get_Bool(IniName, "CanPassiveAquire", CanPassiveAquire);
		CanRetaliate = ini.Get_Bool(IniName, "CanRetaliate", CanRetaliate);
		CanApproachTarget = ini.Get_Bool(IniName, "CanApproachTarget", CanApproachTarget);
		CanRecalcApproachTarget = ini.Get_Bool(IniName, "CanRecalcApproachTarget", CanRecalcApproachTarget);
		RequiresStolenThirdTech = ini.Get_Bool(IniName, "RequiresStolenThirdTech", RequiresStolenThirdTech);
		RequiresStolenSovietTech = ini.Get_Bool(IniName, "RequiresStolenSovietTech", RequiresStolenSovietTech);
		RequiresStolenAlliedTech = ini.Get_Bool(IniName, "RequiresStolenAlliedTech", RequiresStolenAlliedTech);
		RequiredHouses = ini.Get_Owners(IniName, "RequiredHouses", RequiredHouses);
		SecretHouses = ini.Get_Owners(IniName, "SecretHouses", SecretHouses);
		ForbiddenHouses = ini.Get_Owners(IniName, "ForbiddenHouses", ForbiddenHouses);
		Level = ini.Get_Int(IniName, "TechLevel", Level);
		AirstrikeTeam = ini.Get_Int(IniName, "AirstrikeTeam", AirstrikeTeam);
		EliteAirstrikeTeam = ini.Get_Int(IniName, "EliteAirstrikeTeam", AirstrikeTeam);
		AirstrikeTeamType = TGet_Class(ini, IniName, "AirstrikeTeamType", AirstrikeTeamType);
		EliteAirstrikeTeamType = TGet_Class(ini, IniName, "EliteAirstrikeTeamType", AirstrikeTeamType);
		AirstrikeRechargeTime = ini.Get_Int(IniName, "AirstrikeRechargeTime", AirstrikeRechargeTime);
		EliteAirstrikeRechargeTime = ini.Get_Int(IniName, "EliteAirstrikeRechargeTime", AirstrikeRechargeTime);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		MaxSpeed=YR::Config::ReadSpeed(ini,IniName,MaxSpeed);
#else
		int maxspeed = ini.Get_Int(IniName, "Speed", -1);
		if (maxspeed != -1) {
			MaxSpeed = MPHType(_Scale_To_256(maxspeed));
		}
#endif
		Cost = ini.Get_Int(IniName, "Cost", Cost);
		Soylent = ini.Get_Int(IniName, "Soylent", Soylent);
		UnloadingClass = TGet_Class(ini, IniName, "UnloadingClass", UnloadingClass);
		DeployingAnim = TGet_Class(ini, IniName, "DeployingAnim", DeployingAnim);
		InitialAmmo = ini.Get_Int(IniName, "InitialAmmo", InitialAmmo);
		MaxAmmo = ini.Get_Int(IniName, "Ammo", MaxAmmo);
		IFVMode = ini.Get_Int(IniName, "IFVMode", IFVMode);
		AirRangeBonus = ini.Get_Lepton(IniName, "AirRangeBonus", AirRangeBonus);
		RadialFireSegments = ini.Get_Int(IniName, "RadialFireSegments", RadialFireSegments);
		DeployFireWeapon = ini.Get_Int(IniName, "DeployFireWeapon", DeployFireWeapon);
		DeployFire = ini.Get_Bool(IniName, "DeployFire", DeployFire);
		DeployToLand = ini.Get_Bool(IniName, "DeployToLand", DeployToLand);
		MobileFire = ini.Get_Bool(IniName, "MobileFire", MobileFire);
		OpportunityFire = ini.Get_Bool(IniName, "OpportunityFire", OpportunityFire);
		DistributedFire = ini.Get_Bool(IniName, "DistributedFire", DistributedFire);
		Reload = ini.Get_Int(IniName, "Reload", Reload);
		EmptyReload = ini.Get_Int(IniName, "EmptyReload", EmptyReload);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ReloadAmount = ini.Get_Int(IniName, "ReloadAmount", ReloadAmount);
		if (ini.Is_Present(IniName, "EmptyReloadAmount")) {
			EmptyReloadAmount = ini.Get_Int(IniName, "EmptyReloadAmount", ReloadAmount);
			HasEmptyReloadAmount = true;
		}
		if (ini.Is_Present(IniName, "ReloadInTransport"))
			ReloadInTransport = ini.Get_Bool(IniName, "ReloadInTransport", ReloadInTransport > 0);
		NoAmmoWeapon = ini.Get_Int(IniName, "NoAmmoWeapon", NoAmmoWeapon);
		if (NoAmmoWeapon < -1 || NoAmmoWeapon > 1) NoAmmoWeapon = -1;
		NoAmmoAmount = ini.Get_Int(IniName, "NoAmmoAmount", NoAmmoAmount);
#endif
		ReloadIncrement = ini.Get_Int(IniName, "ReloadIncrement", ReloadIncrement);
		DamageReducesReadiness = ini.Get_Bool(IniName, "DamageReducesReadiness", DamageReducesReadiness);
		ReadinessReductionMultiplier = ini.Get_Float(IniName, "ReadinessReductionMultiplier", ReadinessReductionMultiplier);
		BerserkFriendly = ini.Get_Bool(IniName, "BerserkFriendly", BerserkFriendly);
		SprayAttack = ini.Get_Bool(IniName, "SprayAttack", SprayAttack);
		Pushy = ini.Get_Bool(IniName, "Pushy", Pushy);
		Natural = ini.Get_Bool(IniName, "Natural", Natural);
		Unnatural = ini.Get_Bool(IniName, "Unnatural", Unnatural);
		CloseRange = ini.Get_Bool(IniName, "CloseRange", CloseRange);
		PreventAttackMove = ini.Get_Bool(IniName, "PreventAttackMove", PreventAttackMove);
		Reward = Points = ini.Get_Int(IniName, "Points", Points);
		Risk = ini.Get_Int(IniName, "ThreatPosed", Risk);
		Ownable = ini.Get_Owners(IniName, "Owner", Ownable);
		AIBasePlanningSide = ini.Get_Int(IniName, "AIBasePlanningSide", AIBasePlanningSide);
		IsTrainable = ini.Get_Bool(IniName, "Trainable", IsTrainable);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Experience.FromPassengers = ini.Get_Bool(IniName, "Experience.FromPassengers", Experience.FromPassengers);
		Experience.PromotePassengers = ini.Get_Bool(IniName, "Experience.PromotePassengers", Experience.PromotePassengers);
		Experience.FromAirstrike = ini.Get_Bool(IniName, "Experience.FromAirstrike", Experience.FromAirstrike);
		Experience.Passenger = ini.Get_Float(IniName, "Experience.PassengerModifier", Experience.Passenger);
		Experience.Airstrike = ini.Get_Float(IniName, "Experience.AirstrikeModifier", Experience.Airstrike);
		Experience.MindControlSelf = ini.Get_Float(IniName, "Experience.MindControlSelfModifier", Experience.MindControlSelf);
		Experience.MindControlVictim = ini.Get_Float(IniName, "Experience.MindControlVictimModifier", Experience.MindControlVictim);
		Experience.SpawnOwner = ini.Get_Float(IniName, "Experience.SpawnOwnerModifier", Experience.SpawnOwner);
		Experience.Spawn = ini.Get_Float(IniName, "Experience.SpawnModifier", Experience.Spawn);
		LostVoice = ini.Get_VoxType(IniName, "EVA.Lost", (VoxType)LostVoice);
		PilotCount = ini.Get_Int(IniName, "Survivor.Pilots", PilotCount);
		TechnicianChance = ini.Get_Int(IniName, "Crew.TechnicianChance", TechnicianChance);
		EngineerChance = ini.Get_Int(IniName, "Crew.EngineerChance", EngineerChance);
		PilotChance[0] = ini.Get_Int(IniName, "Survivor.RookiePilotChance", PilotChance[0]);
		PilotChance[1] = ini.Get_Int(IniName, "Survivor.VeteranPilotChance", PilotChance[1]);
		PilotChance[2] = ini.Get_Int(IniName, "Survivor.ElitePilotChance", PilotChance[2]);
		PassengerChance[0] = ini.Get_Int(IniName, "Survivor.RookiePassengerChance", PassengerChance[0]);
		PassengerChance[1] = ini.Get_Int(IniName, "Survivor.VeteranPassengerChance", PassengerChance[1]);
		PassengerChance[2] = ini.Get_Int(IniName, "Survivor.ElitePassengerChance", PassengerChance[2]);
		// Probe the registered side keys once per INI layer. Allocate only up to the last override.
		for (int side = 0; side < Sides.Count(); ++side) {
			char key[40];
			sprintf_s(key, "Survivor.Side%d", side);
			InfantryTypeClass *survivor = nullptr;
			if (!YR::Common::Config::Key{ini, IniName, key}.Existing(InfantryTypes, survivor)) continue;
			if (!survivor && side >= SurvivorBySide.Count()) continue;
			while (SurvivorBySide.Count() <= side) {
				if (!SurvivorBySide.Add(nullptr)) return false;
			}
			SurvivorBySide[side] = survivor;
		}
		PromotePassengers = ini.Get_Bool(IniName, "Promote.IncludePassengers", PromotePassengers);
		ProtectedDriver = ini.Get_Bool(IniName, "ProtectedDriver", ProtectedDriver);
		if (ini.Is_Present(IniName, "KeepAlive")) KeepAlive = ini.Get_Bool(IniName, "KeepAlive", false);
		ImmuneToAbduction = ini.Get_Bool(IniName, "ImmuneToAbduction", ImmuneToAbduction);
		PassengerTurret = ini.Get_Bool(IniName, "PassengerTurret", PassengerTurret);
		DriverMinHealth = ini.Get_Float(IniName, "ProtectedDriver.MinHealth", DriverMinHealth);
		PromotionSounds[0] = ini.Get_VocType(IniName, "Promote.EliteSound", (VocType)PromotionSounds[0]);
		PromotionSounds[1] = ini.Get_VocType(IniName, "Promote.VeteranSound", (VocType)PromotionSounds[1]);
		PromotionVoices[0] = ini.Get_VoxType(IniName, "EVA.ElitePromoted", (VoxType)PromotionVoices[0]);
		PromotionVoices[1] = ini.Get_VoxType(IniName, "EVA.VeteranPromoted", (VoxType)PromotionVoices[1]);
		PromotionFlash[0] = ini.Get_Int(IniName, "Promote.EliteFlash", PromotionFlash[0]);
		PromotionFlash[1] = ini.Get_Int(IniName, "Promote.VeteranFlash", PromotionFlash[1]);
#endif
		IsCrew = ini.Get_Bool(IniName, "Crewed", IsCrew);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		Gunner = ini.Get_Bool(IniName, "Gunner", Gunner);
#endif
		Naval = ini.Get_Bool(IniName, "Naval", Naval);
		IsRepairable = ini.Get_Bool(IniName, "Repairable", IsRepairable);
		IsInvisible = ini.Get_Bool(IniName, "Invisible", IsInvisible);
		IsRadarVisible = ini.Get_Bool(IniName, "RadarVisible", IsRadarVisible);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		RadarJamRadius = ini.Get_Int(IniName, "RadarJamRadius", RadarJamRadius);
		if (RadarJamRadius < 0) RadarJamRadius = 0;
#endif
		IsSelfHealing = ini.Get_Bool(IniName, "SelfHealing", IsSelfHealing);
		IsNoAutoFire = ini.Get_Bool(IniName, "NoAutoFire", IsNoAutoFire);
		ROT = ini.Get_Int(IniName, "ROT", ROT);
		MaxPassengers = ini.Get_Int(IniName, "Passengers", MaxPassengers);
		FireAngle = ini.Get_Int(IniName, "FireAngle", FireAngle);
		DeployTime = ini.Get_Float(IniName, "DeployTime", DeployTime);
		UndeployDelay = ini.Get_Int(IniName, "UndeployDelay", UndeployDelay);
		IsDisableable = ini.Get_Bool(IniName, "Disableable", IsDisableable);
		IsToProtect = ini.Get_Bool(IniName, "ToProtect", IsToProtect);
		IsTiberiumHeal = ini.Get_Bool(IniName, "TiberiumHeal", IsTiberiumHeal);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		IsTiberiumProof = ini.Get_Bool(IniName, "TiberiumProof", IsTiberiumProof);
		if (ini.Is_Present(IniName, "TiberiumRemains"))
			TiberiumRemains = ini.Get_Bool(IniName, "TiberiumRemains", TiberiumRemains > 0);
		TiberiumTransmogrify = ini.Get_Int(IniName, "TiberiumTransmogrify", TiberiumTransmogrify);
#endif
		IsImmuneToVeins = ini.Get_Bool(IniName, "ImmuneToVeins", IsImmuneToVeins);
		IsAllowedToStartInMultiplayer = ini.Get_Bool(IniName, "AllowedToStartInMultiplayer", IsAllowedToStartInMultiplayer);
		StupidHunt = ini.Get_Bool(IniName, "StupidHunt", StupidHunt);
		IsTargetLaser = ini.Get_Bool(IniName, "TargetLaser", IsTargetLaser);
		IsHunterSeeker = ini.Get_Bool(IniName, "HunterSeeker", IsHunterSeeker);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		SeekerIgnore = ini.Get_Bool(IniName, "HunterSeeker.Ignore", SeekerIgnore);
		ShiftAllowed = ini.Get_Bool(IniName, "Chronoshift.Allow", ShiftAllowed);
		ShiftVehicle = ini.Get_Bool(IniName, "Chronoshift.IsVehicle", ShiftVehicle);
		ShiftCrushable = ini.Get_Bool(IniName, "Chronoshift.Crushable", ShiftCrushable);
		RodModifier = ini.Get_Float(IniName, "LightningRod.Modifier", RodModifier);
		if (Fetch_RTTI() == RTTI_UNITTYPE) {
			static char const *keys[] = {"HunterSeeker.DetonateProximity", "HunterSeeker.DescendProximity",
				"HunterSeeker.AscentSpeed", "HunterSeeker.DescentSpeed", "HunterSeeker.EmergeSpeed"};
			for (int i = 0; i < 5; ++i) SeekerStats[i] = ini.Get_Int(IniName, keys[i], SeekerStats[i]);
		}
#endif
		IsCrusher = ini.Get_Bool(IniName, "Crusher", IsCrusher);
		OmniCrusher = ini.Get_Bool(IniName, "OmniCrusher", OmniCrusher);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		NoManualFire = ini.Get_Bool(IniName, "NoManualFire", NoManualFire);
		NoManualUnload = ini.Get_Bool(IniName, "NoManualUnload", NoManualUnload);
		NoManualEnter = ini.Get_Bool(IniName, "NoManualEnter", NoManualEnter);
		if (Fetch_RTTI() == RTTI_INFANTRYTYPE)
			NoSelfGuardArea = ini.Get_Bool(IniName, "NoSelfGuardArea", NoSelfGuardArea);
		PassiveGuard = ini.Get_Bool(IniName, "CanPassiveAquire.Guard", PassiveGuard);
		PassiveCloak = ini.Get_Bool(IniName, "CanPassiveAquire.Cloak", PassiveCloak);
		OmniCrusherAggressive = ini.Get_Bool(IniName, "OmniCrusher.Aggressive", OmniCrusherAggressive);
		GattlingCycle = ini.Get_Bool(IniName, "Gattling.Cycle", GattlingCycle);
		CivilianEnemy = ini.Get_Bool(IniName, "CivilianEnemy", CivilianEnemy);
		char fakeName[128];
		if (ini.Get_String(IniName, "FakeOf", "", fakeName, sizeof(fakeName)))
			FakeOf = AresFactories::LookupType(fakeName);
		DrainLocal = ini.Get_Bool(IniName, "Drain.Local", DrainLocal);
		DrainAmount = ini.Get_Int(IniName, "Drain.Amount", DrainAmount);
		if (ini.Is_Present(IniName, "CrushDamage"))
			CrushDamage[0] = CrushDamage[1] = CrushDamage[2] = ini.Get_Int(IniName, "CrushDamage", 0);
		CrushDamage[0] = ini.Get_Int(IniName, "CrushDamage.Rookie", CrushDamage[0]);
		CrushDamage[1] = ini.Get_Int(IniName, "CrushDamage.Veteran", CrushDamage[1]);
		CrushDamage[2] = ini.Get_Int(IniName, "CrushDamage.Elite", CrushDamage[2]);
		CrushDamageWarhead = TGet_Class(ini, IniName, "CrushDamage.Warhead", CrushDamageWarhead);
#endif
		OmniCrushResistant = ini.Get_Bool(IniName, "OmniCrushResistant", OmniCrushResistant);
		IsAutoCrush = ini.Get_Bool(IniName, "AutoCrush", IsAutoCrush);
		ImmuneToRadiation = ini.Get_Bool(IniName, "ImmuneToRadiation", ImmuneToRadiation);
		Underwater = ini.Get_Bool(IniName, "Underwater", Underwater);
		BalloonHover = ini.Get_Bool(IniName, "BalloonHover", BalloonHover);
		Slaved = ini.Get_Bool(IniName, "Slaved", Slaved);
		Enslaves = TGet_Class(ini, IniName, "Enslaves", Enslaves);
		SlaveRegenRate = ini.Get_Int(IniName, "SlaveRegenRate", SlaveRegenRate);
		SlavesNumber = ini.Get_Int(IniName, "SlavesNumber", SlavesNumber);
		SlaveReloadRate = ini.Get_Int(IniName, "SlaveReloadRate", SlaveReloadRate);
		OpenTransportWeapon = ini.Get_Int(IniName, "OpenTransportWeapon", OpenTransportWeapon);
		Spawned = ini.Get_Bool(IniName, "Spawned", Spawned);
		Spawns = TGet_Class(ini, IniName, "Spawns", Spawns);
		SpawnRegenRate = ini.Get_Int(IniName, "SpawnRegenRate", SpawnRegenRate);
		SpawnsNumber = ini.Get_Int(IniName, "SpawnsNumber", SpawnsNumber);
		SpawnReloadRate = ini.Get_Int(IniName, "SpawnReloadRate", SpawnReloadRate);
		MissileSpawn = ini.Get_Bool(IniName, "MissileSpawn", MissileSpawn);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		DefaultToGuardArea = ini.Get_Bool(IniName, "DefaultToGuardArea", DefaultToGuardArea);
#endif
		Warpable = ini.Get_Bool(IniName, "Warpable", Warpable);
		Parasiteable = ini.Get_Bool(IniName, "Parasiteable", Parasiteable);
		ImmuneToPsionics = ini.Get_Bool(IniName, "ImmuneToPsionics", ImmuneToPsionics);
		ImmuneToPsionicWeapons = ini.Get_Bool(IniName, "ImmuneToPsionicWeapons", ImmuneToPsionicWeapons);
		ConsideredAircraft = ini.Get_Bool(IniName, "ConsideredAircraft", ConsideredAircraft);
		Bunkerable = ini.Get_Bool(IniName, "Bunkerable", Bunkerable);
		Organic = ini.Get_Bool(IniName, "Organic", Organic);
		ImmuneToPoison = ini.Get_Bool(IniName, "ImmuneToPoison", ImmuneToPoison);
		SuppressionThreshold = ini.Get_Int(IniName, "SuppressionThreshold", SuppressionThreshold);
		NoShadow = ini.Get_Bool(IniName, "NoShadow", NoShadow);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		JumpjetTurnRate = ini.Get_Int(IniName, "JumpjetTurnRate", JumpjetTurnRate);
		JumpjetSpeed = ini.Get_Int(IniName, "JumpjetSpeed", JumpjetSpeed);
		JumpjetClimb = ini.Get_Float(IniName, "JumpjetClimb", JumpjetClimb);
		JumpjetCrash = ini.Get_Float(IniName, "JumpjetCrash", JumpjetCrash);
		JumpjetHeight = ini.Get_Int(IniName, "JumpjetHeight", JumpjetHeight);
		JumpjetAccel = ini.Get_Float(IniName, "JumpjetAccel", JumpjetAccel);
		JumpjetWobbles = ini.Get_Float(IniName, "JumpjetWobbles", JumpjetWobbles);
		JumpjetNoWobbles = ini.Get_Bool(IniName, "JumpjetNoWobbles", JumpjetNoWobbles);
		JumpjetDeviation = ini.Get_Int(IniName, "JumpjetDeviation", JumpjetDeviation);
#endif
		JumpJet = ini.Get_Bool(IniName, "JumpJet", JumpJet);
		Crashable = ini.Get_Bool(IniName, "Crashable", Crashable);
		AttackFriendlies = ini.Get_Bool(IniName, "AttackFriendlies", AttackFriendlies);
		AttackCursorOnFriendlies = ini.Get_Bool(IniName, "AttackCursorOnFriendlies", AttackCursorOnFriendlies);
		TurretRecoil = ini.Get_Bool(IniName, "TurretRecoil", TurretRecoil);
		TurretAnimControl * turret = &TurretAnimData;
		turret->FUN_00717A30(ini.Get_Int(IniName, "TurretTravel", turret->FUN_00717A40()));
		turret->FUN_00717A50(ini.Get_Int(IniName, "TurretCompressFrames", turret->FUN_00717A70()));
		turret->FUN_00717AB0(ini.Get_Int(IniName, "TurretHoldFrames", turret->FUN_00717AD0()));
		turret->FUN_00717A80(ini.Get_Int(IniName, "TurretRecoverFrames", turret->FUN_00717AA0()));
		TurretAnimControl * barrel = &BarrelAnimData;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// A map may override any one recoil property. Keep the other barrel
		// values from the preceding rules layer, independently of the turret.
		barrel->FUN_00717A30(ini.Get_Int(IniName, "BarrelTravel", barrel->FUN_00717A40()));
		barrel->FUN_00717A50(ini.Get_Int(IniName, "BarrelCompressFrames", barrel->FUN_00717A70()));
		barrel->FUN_00717AB0(ini.Get_Int(IniName, "BarrelHoldFrames", barrel->FUN_00717AD0()));
		barrel->FUN_00717A80(ini.Get_Int(IniName, "BarrelRecoverFrames", barrel->FUN_00717AA0()));
#else
		*barrel = *turret;
		barrel->FUN_00717A30(ini.Get_Int(IniName, "BarrelTravel", turret->FUN_00717A40()));
		barrel->FUN_00717A50(ini.Get_Int(IniName, "BarrelCompressFrames", turret->FUN_00717A70()));
		barrel->FUN_00717AB0(ini.Get_Int(IniName, "BarrelHoldFrames", turret->FUN_00717AD0()));
		barrel->FUN_00717A80(ini.Get_Int(IniName, "BarrelRecoverFrames", turret->FUN_00717AA0()));
#endif
		IsTiltsWhenCrushes = ini.Get_Bool(IniName, "TiltsWhenCrushes", IsTiltsWhenCrushes);
		IsAccelerates = ini.Get_Bool(IniName, "Accelerates", IsAccelerates);
		ZFudgeCliff = ini.Get_Int(IniName, "ZFudgeCliff", ZFudgeCliff);
		ZFudgeColumn = ini.Get_Int(IniName, "ZFudgeColumn", ZFudgeColumn);
		ZFudgeTunnel = ini.Get_Int(IniName, "ZFudgeTunnel", ZFudgeTunnel);
		ZFudgeBridge = ini.Get_Int(IniName, "ZFudgeBridge", ZFudgeBridge);
		VeteranAbilities = ini.Get_Abilities(IniName, "VeteranAbilities", VeteranAbilities);
		EliteAbilities = ini.Get_Abilities(IniName, "EliteAbilities", EliteAbilities);
		MyEffectivenessCoefficient = ini.Get_Float(IniName, "MyEffectivenessCoefficient", MyEffectivenessCoefficient == 0 ? Rule->MyEffectivenessCoefficientDefault : MyEffectivenessCoefficient);
		TargetEffectivenessCoefficient = ini.Get_Float(IniName, "TargetEffectivenessCoefficient", TargetEffectivenessCoefficient == 0 ? Rule->TargetEffectivenessCoefficientDefault : TargetEffectivenessCoefficient);
		TargetSpecialThreatCoefficient = ini.Get_Float(IniName, "TargetSpecialThreatCoefficient", TargetSpecialThreatCoefficient == 0 ? Rule->TargetSpecialThreatCoefficientDefault : TargetSpecialThreatCoefficient);
		TargetStrengthCoefficient = ini.Get_Float(IniName, "TargetStrengthCoefficient", TargetStrengthCoefficient == 0 ? Rule->TargetStrengthCoefficientDefault : TargetStrengthCoefficient);
		TargetDistanceCoefficient = ini.Get_Float(IniName, "TargetDistanceCoefficient", TargetDistanceCoefficient == 0 ? Rule->TargetDistanceCoefficientDefault : TargetDistanceCoefficient);
		SpecialThreatValue = ini.Get_Float(IniName, "SpecialThreatValue", SpecialThreatValue);
		IsSelectableCombatant = ini.Get_Bool(IniName, "IsSelectableCombatant", IsSelectableCombatant);
		UseBuffer = ArtINI.Get_Bool(IniName, "UseBuffer", UseBuffer);
		IsLeader = false;
		if (Weapons[0].Weapon != NULL && Weapons[0].Weapon->Attack > 0) {
			IsLeader = true;
		}
		char filename[512];
		_makepath(filename, NULL, NULL, GraphicName, ".SHP");
		if (ImageAllocated && ImageData) {
			delete (char *)ImageData;
			ImageData = NULL;
			ImageAllocated = false;
		}
		if (Fetch_RTTI() != RTTI_BUILDINGTYPE) {
			ImageData = FileSystem::LoadFile(filename, false);
		}
		ArtINI.Get_String(GraphicName, "Palette", "", PaletteFile, sizeof(PaletteFile));
		Load_Palette();
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		if (Palette_Scheme_Count() > 1) {
			FUN_004068E0("You have violated the limit of having only one extra building palette.\n");
			Exit_Process(-1);
		}
#endif
		TurretOffset = ArtINI.Get_Int(GraphicName, "TurretOffset", TurretOffset);
		Rotation = ArtINI.Get_Int(GraphicName, "RotCount", Rotation);
		IsRemappable = ArtINI.Get_Bool(GraphicName, "Remapable", IsRemappable);
		Normalized = ArtINI.Get_Bool(GraphicName, "Normalized", Normalized);
		IsVisibleLoad = ArtINI.Get_Bool(GraphicName, "VisibleLoad", IsVisibleLoad);
		ShadowIndex = ArtINI.Get_Int(GraphicName, "ShadowIndex", ShadowIndex);
		DisableVoxelCache = ArtINI.Get_Bool(GraphicName, "DisableVoxelCache", DisableVoxelCache);
		DisableShadowCache = ArtINI.Get_Bool(GraphicName, "DisableShadowCache", DisableShadowCache);
		char cameo[32];
		ArtINI.Get_String(GraphicName, "Cameo", "", cameo, sizeof(GraphicName));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Icon.Read(ArtINI, GraphicName, false);
#endif
		if (strlen(cameo)) {
			strcpy(CameoFilename, cameo);
			_makepath(filename, NULL, NULL, CameoFilename, ".SHP");
			if (!CameoData)
				CameoData = FileSystem::LoadFile(filename, false);
		}
		if (!CameoData)
			CameoData = FileSystem::LoadFile("XXICON.SHP", false);
		ArtINI.Get_String(GraphicName, "AltCameo", "", cameo, sizeof(GraphicName));
		if (strlen(cameo)) {
			strcpy(AltCameoFilename, cameo);
			_makepath(filename, NULL, NULL, AltCameoFilename, ".SHP");
			if (!AltCameoData)
				AltCameoData = FileSystem::LoadFile(filename, false);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (HasMultipleTurrets() || NumberedWeapons) {
#else
		if (HasMultipleTurrets()) {
#endif
			for (int index = 0; index < WeaponCount; ++index) {
				char prefix[32], key[128];
				sprintf(prefix, "Weapon%d", index + 1);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				auto &normalData = index < INLINE_WEAPONS ? Weapons[index] : GunnerModes[index].Normal;
				auto &eliteData = index < INLINE_WEAPONS ? EliteWeapons[index] : GunnerModes[index].Elite;
#else
				YRWeaponDataStruct &normalData = Weapons[index];
				YRWeaponDataStruct &eliteData = EliteWeapons[index];
#endif
				sprintf(key, "%sFLH", prefix);
				normalData.FireFLH = ArtINI.Get_Point(GraphicName, key, normalData.FireFLH);
				sprintf(key, "%sBarrelLength", prefix);
				normalData.BarrelLength = ArtINI.Get_Int(GraphicName, key, normalData.BarrelLength);
				sprintf(key, "%sBarrelThickness", prefix);
				normalData.BarrelThickness = ArtINI.Get_Int(GraphicName, key, normalData.BarrelThickness);
				sprintf(key, "%sTurretLocked", prefix);
				normalData.TurretLocked = ArtINI.Get_Bool(GraphicName, key, normalData.TurretLocked);
				sprintf(prefix, "EliteWeapon%d", index + 1);

				sprintf(key, "%sFLH", prefix);
				eliteData.FireFLH = ArtINI.Get_Point(GraphicName, key, normalData.FireFLH);
				sprintf(key, "%sBarrelLength", prefix);
				eliteData.BarrelLength = ArtINI.Get_Int(GraphicName, key, normalData.BarrelLength);
				sprintf(key, "%sBarrelThickness", prefix);
				eliteData.BarrelThickness = ArtINI.Get_Int(GraphicName, key, normalData.BarrelThickness);
				sprintf(key, "%sTurretLocked", prefix);
				eliteData.TurretLocked = ArtINI.Get_Bool(GraphicName, key, normalData.TurretLocked);
			}
		} else {
			Weapons[0].FireFLH = ArtINI.Get_Point(GraphicName, "PrimaryFireFLH", Weapons[0].FireFLH);
			Weapons[0].BarrelLength = ArtINI.Get_Int(GraphicName, "PBarrelLength", Weapons[0].BarrelLength);
			Weapons[0].BarrelThickness = ArtINI.Get_Int(GraphicName, "PBarrelThickness", Weapons[0].BarrelThickness);
			Weapons[1].FireFLH = ArtINI.Get_Point(GraphicName, "SecondaryFireFLH", Weapons[1].FireFLH);
			Weapons[1].BarrelLength = ArtINI.Get_Int(GraphicName, "SBarrelLength", Weapons[1].BarrelLength);
			Weapons[1].BarrelThickness = ArtINI.Get_Int(GraphicName, "SBarrelThickness", Weapons[1].BarrelThickness);
			EliteWeapons[0].FireFLH = ArtINI.Get_Point(GraphicName, "ElitePrimaryFireFLH", Weapons[0].FireFLH);
			EliteWeapons[0].BarrelLength = ArtINI.Get_Int(GraphicName, "ElitePBarrelLength", Weapons[0].BarrelLength);
			EliteWeapons[0].BarrelThickness = ArtINI.Get_Int(GraphicName, "ElitePBarrelThickness", Weapons[0].BarrelThickness);
			EliteWeapons[1].FireFLH = ArtINI.Get_Point(GraphicName, "EliteSecondaryFireFLH", Weapons[1].FireFLH);
			EliteWeapons[1].BarrelLength = ArtINI.Get_Int(GraphicName, "EliteSBarrelLength", Weapons[1].BarrelLength);
			EliteWeapons[1].BarrelThickness = ArtINI.Get_Int(GraphicName, "EliteSBarrelThickness", Weapons[1].BarrelThickness);
		}
		for (int index = 0; index < 5; ++index) {
			char key[0x20];
			sprintf(key, "AlternateFLH%d", index);
			AlternativeFLH[index] = ArtINI.Get_Point(GraphicName, key, Weapons[0].FireFLH);
		}
		TurretNotExportedOnGround = ArtINI.Get_Bool(GraphicName, "TurretNotExportedOnGround", TurretNotExportedOnGround);
		SecondSpawnOffset = ArtINI.Get_Point(GraphicName, "SecondSpawnOffset", SecondSpawnOffset);
		MZone = ini.Get_MZoneType(IniName, "MovementZone", MZone);
		IsSubterranean = MZone == MZONE_SUBTERANNEAN;

		if (IsVoxel) {
			Fetch_Voxel_Image();
		} else if (IsTurretEquipped) {
			Fetch_Aux_Voxel_Image();
		}

		if (Voxel.VoxLib != NULL && FUN_00717AE0(Voxel.VoxLib)) {
			VoxelCenterY = Voxel.VoxLib->Get_Layer_Info(0, 0).YSize * 0.5f + 0.5;
			VoxelCenterX = Voxel.VoxLib->Get_Layer_Info(0, 0).XSize * 0.5f;
		}

		return true;
	}
	return false;
}

// FUNCTION: GAMEMD 0x00716150
bool TechnoTypeClass::Legal_Placement(Cell const & pos, HouseClass * house) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    return Legal_Placement_Except(pos, house, nullptr);
}

bool TechnoTypeClass::Legal_Placement_Except(Cell const &pos, HouseClass *house, TechnoClass const *ignore) const
{
#endif
	if (pos == CELL_NONE) return(0);

	Cell const * offset = Occupy_List(true);
	bool build = (Fetch_RTTI() == RTTI_BUILDINGTYPE);
	bool any_blocked = false;
	bool any_clear = false;

	BuildingTypeClass * bptr = (BuildingTypeClass *)this;

	while (offset != NULL && *offset != REFRESH_EOL) {
		Cell cell = pos + *offset++;

		if (build) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (bptr->CustomFoundation && (unsigned(cell.X) >= MAP_CELL_W ||
				unsigned(cell.Y) >= MAP_CELL_H || cell.X + cell.Y * MAP_CELL_W >= Map.Array.Length() ||
				!Map.Is_Valid(cell))) {
				any_blocked = true;
				continue;
			}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!Map[cell].Is_Clear_To_Build(bptr->Speed, bptr, house, ignore)) {
#else
			if (!Map[cell].Is_Clear_To_Build(bptr->Speed, bptr, house)) {
#endif
				any_blocked = true;
			} else {
				any_clear = true;
			}
		} else {
			if (!Map[cell].Is_Clear_To_Move(Speed, false, false)) {
				any_blocked = true;
			} else {
				any_clear = true;
			}
		}
	}

	if (build && bptr->ToTile != NULL) {
		return(any_clear);
	}
	return(any_blocked == 0);
}

// FUNCTION: GAMEMD 0x00716290
int TechnoTypeClass::Max_Pips(void) const
{
	switch (PipScale) {
		case PIPSCALE_POWER:
			return(10);

		case PIPSCALE_AMMO:
			return(MaxAmmo);

		case PIPSCALE_CHARGE:
			return(Weapons[0].Weapon->Attack);

		case PIPSCALE_TIBERIUM:
			return(Fetch_RTTI() == RTTI_INFANTRYTYPE ? 3 : 5);

		case PIPSCALE_PASSENGERS:
			return(MaxPassengers);

	}
	return(0);
}

// FUNCTION: GAMEMD 0x007162F0
HRESULT STDMETHODCALLTYPE TechnoTypeClass::Load(IStream * stream)
{
	int i;

	Dock.Clear();
	DebrisTypes.Clear();
	DebrisAnims.Clear();
	VoiceSelect.Clear();
	VoiceSelectEnslaved.Clear();
	VoiceSelectDeactivated.Clear();
	VoiceMove.Clear();
	VoiceAttack.Clear();
	VoiceSpecialAttack.Clear();
	VoiceDie.Clear();
	VoiceFeedback.Clear();
	MoveSound.Clear();
	DieSound.Clear();
	Explosion.Clear();
	DestroyAnim.Clear();
	Prerequisite.Clear();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ProductionRules.BuiltAt.Words.Clear();
	ProductionRules.ClonedAt.Words.Clear();
	InitialPayload.Types.Clear();
	InitialPayload.Counts.Clear();
	Passengers.Allowed.Words.Clear();
	Passengers.Disallowed.Words.Clear();
	Operators.Words.Clear(); PoweredBy.Words.Clear();
	delete[] GunnerModes;
	GunnerModes = nullptr;
	SurvivorBySide.Clear();
	DamageSmoke.Clear(); DamageSparks.Clear(); DamageParticleSystems.Clear(); DestroyParticleSystems.Clear();
#endif
	PrerequisiteOverride.Clear();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Requirements.Negative.Clear();
	Requirements.Alternatives.Clear();
#endif
	DebrisMaximums.Clear();

	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Discard raw list addresses before any nested read can fail.
		new (&SurvivorBySide) TypeList<InfantryTypeClass const *>();
		new (&DamageSmoke) ParticleList();
		new (&DamageSparks) ParticleList();
		new (&DamageParticleSystems) ParticleList();
		new (&DestroyParticleSystems) ParticleList();
		new (&InitialPayload) AresPayload::Manifest();
		Insignia.Reload();
		new (&Passengers) AresPayload::Boarding();
		new (&Operators) AresFactories::Mask();
		new (&PoweredBy) AresFactories::Mask();
		// A truncated gunner table can fail before Product::Load initializes its lists.
		new (&ProductionRules.BuiltAt) AresFactories::Mask();
		new (&ProductionRules.ClonedAt) AresFactories::Mask();
		GunnerModes = nullptr;
		if (FAILED(result = Load_Gunner_Modes(stream))) return result;
		if (FAILED(result = ProductionRules.Load(stream))) return result;
		if (FAILED(result = InitialPayload.Load(stream))) return result;
		if (FAILED(result = Passengers.Load(stream))) return result;
		if (FAILED(result = Operators.Words.Load(stream))) return result;
		if (FAILED(result = PoweredBy.Words.Load(stream))) return result;
		if (FAILED(result = SurvivorBySide.Load(stream))) return result;
		for (int side = 0; side < SurvivorBySide.Count(); ++side) Swizzle_Pointer(&SurvivorBySide[side]);
#endif
		Swizzle_Pointer(&DeploysInto);
		Swizzle_Pointer(&UndeploysInto);
		Swizzle_Pointer(&PowersUnit);
		Swizzle_Pointer(&NaturalParticleSystem);
		Swizzle_Pointer(&RefinerySmokeParticleSystem);
		Swizzle_Pointer(&Spawns);
		Swizzle_Pointer(&Enslaves);
		Swizzle_Pointer(&DeathWeapon);
		Swizzle_Pointer(&AirstrikeTeamType);
		Swizzle_Pointer(&EliteAirstrikeTeamType);
		Swizzle_Pointer(&UnloadingClass);
		Swizzle_Pointer(&DeployingAnim);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Swizzle_Pointer(&ParachuteAnim);
		Swizzle_Pointer(&Flight.DigIn);
		Swizzle_Pointer(&Flight.DigOut);
		Swizzle_Pointer(&Effect.Animation);
		Swizzle_Pointer(&EMPSparkles);
		Swizzle_Pointer(&CrushDamageWarhead);
		Swizzle_Pointer(&FakeOf);
		Conversion.Swizzle();
#endif

		Dock.Load(stream);
		DebrisTypes.Load(stream);
		DebrisAnims.Load(stream);
		VoiceSelect.Load(stream);
		VoiceSelectEnslaved.Load(stream);
		VoiceSelectDeactivated.Load(stream);
		VoiceMove.Load(stream);
		VoiceAttack.Load(stream);
		VoiceSpecialAttack.Load(stream);
		VoiceDie.Load(stream);
		VoiceFeedback.Load(stream);
		MoveSound.Load(stream);
		DieSound.Load(stream);
		Explosion.Load(stream);
		DestroyAnim.Load(stream);
		DebrisMaximums.Load(stream);
		Prerequisite.Load(stream);
		PrerequisiteOverride.Load(stream);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Swizzle_Pointer(&Requirements.ReversedAs);
		if (FAILED(result = Requirements.Negative.Load(stream)) ||
			FAILED(result = Requirements.Alternatives.Load(stream))) return result;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (FAILED(result = DamageParticleSystems.Load(stream)) || FAILED(result = DestroyParticleSystems.Load(stream)) ||
			FAILED(result = DamageSmoke.Load(stream)) || FAILED(result = DamageSparks.Load(stream))) return result;
		for (int j = 0; j < DamageSmoke.Count(); ++j) Swizzle_Pointer(&DamageSmoke[j]);
		for (int j = 0; j < DamageSparks.Count(); ++j) Swizzle_Pointer(&DamageSparks[j]);
#else
		DamageParticleSystems.Load(stream);
		DestroyParticleSystems.Load(stream);
#endif

		for (i = 0; i < Dock.Count(); i++) {
			Swizzle_Pointer(&Dock[i]);
		}
		for (i = 0; i < Explosion.Count(); i++) {
			Swizzle_Pointer(&Explosion[i]);
		}
		for (i = 0; i < DestroyAnim.Count(); i++) {
			Swizzle_Pointer(&DestroyAnim[i]);
		}
		for (i = 0; i < DebrisTypes.Count(); i++) {
			Swizzle_Pointer(&DebrisTypes[i]);
		}
		for (i = 0; i < DebrisAnims.Count(); i++) {
			Swizzle_Pointer(&DebrisAnims[i]);
		}
		for (i = 0; i < INLINE_WEAPONS; i++) {
			Swizzle_Pointer(&Weapons[i].Weapon);
		}
		for (i = 0; i < INLINE_WEAPONS; i++) {
			Swizzle_Pointer(&EliteWeapons[i].Weapon);
		}
		for (i = 0; i < DamageParticleSystems.Count(); i++) {
			Swizzle_Pointer(&DamageParticleSystems[i]);
		}
		for (i = 0; i < DestroyParticleSystems.Count(); i++) {
			Swizzle_Pointer(&DestroyParticleSystems[i]);
		}

		char buffer[256];
		char fname[_MAX_PATH];

		_makepath(fname, NULL, NULL, (const char *)GraphicName, ".SHP");
		ImageData = FileSystem::LoadFile(fname, false);

		ArtINI.Get_String((const char *)GraphicName, "Cameo", "XXICON", buffer, sizeof(buffer));
		if (stricmp(buffer, "XXICON") == 0) {
			ArtINI.Get_String((const char *)IniName, "Cameo", "XXICON", buffer, sizeof(buffer));
		}
		_makepath(fname, NULL, NULL, buffer, ".SHP");
		CameoData = NULL;
		CameoData = FileSystem::LoadFile(fname, false);
		if (CameoData == NULL) {
			CameoData = FileSystem::LoadFile("XXICON.SHP", false);
		}

		ArtINI.Get_String((const char *)GraphicName, "AltCameo", DAT_00889F64, buffer, sizeof(buffer));
		_makepath(fname, NULL, NULL, buffer, ".SHP");
		AltCameoData = NULL;
		AltCameoData = FileSystem::LoadFile(fname, false);

		ArtINI.Get_String((const char *)GraphicName, "Palette", DAT_00889F64, PaletteFile, sizeof(PaletteFile));
		if (PaletteFile[0] != '\0') {
			Palette = ColorScheme::GeneratePalette(PaletteFile);
		}

		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x00716DC0
HRESULT STDMETHODCALLTYPE TechnoTypeClass::Save(IStream *stream, BOOL cleardirty)
{
	HRESULT result = BASECLASS::Save(stream, cleardirty);
	if (SUCCEEDED(result)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (FAILED(result = Save_Gunner_Modes(stream))) return result;
		if (FAILED(result = ProductionRules.Save(stream))) return result;
		if (FAILED(result = InitialPayload.Save(stream))) return result;
		if (FAILED(result = Passengers.Save(stream))) return result;
		if (FAILED(result = Operators.Words.Save(stream))) return result;
		if (FAILED(result = PoweredBy.Words.Save(stream))) return result;
		if (FAILED(result = SurvivorBySide.Save(stream))) return result;
#endif
		Dock.Save(stream);
		DebrisTypes.Save(stream);
		DebrisAnims.Save(stream);
		VoiceSelect.Save(stream);
		VoiceSelectEnslaved.Save(stream);
		VoiceSelectDeactivated.Save(stream);
		VoiceMove.Save(stream);
		VoiceAttack.Save(stream);
		VoiceSpecialAttack.Save(stream);
		VoiceDie.Save(stream);
		VoiceFeedback.Save(stream);
		MoveSound.Save(stream);
		DieSound.Save(stream);
		Explosion.Save(stream);
		DestroyAnim.Save(stream);
		DebrisMaximums.Save(stream);
		Prerequisite.Save(stream);
		PrerequisiteOverride.Save(stream);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (FAILED(result = Requirements.Negative.Save(stream)) ||
			FAILED(result = Requirements.Alternatives.Save(stream))) return result;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (FAILED(result = DamageParticleSystems.Save(stream)) || FAILED(result = DestroyParticleSystems.Save(stream)) ||
			FAILED(result = DamageSmoke.Save(stream)) || FAILED(result = DamageSparks.Save(stream))) return result;
#else
		DamageParticleSystems.Save(stream);
		DestroyParticleSystems.Save(stream);
#endif

		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x007170A0
HRESULT STDMETHODCALLTYPE TechnoTypeClass::GetSizeMax(ULARGE_INTEGER *pcbSize)
{
	HRESULT res = BASECLASS::GetSizeMax(pcbSize);
	if (SUCCEEDED(res)) {
		pcbSize->LowPart += sizeof(int) + (sizeof(VoiceSelect[0]) * VoiceSelect.Count());
		pcbSize->LowPart += sizeof(int) + (sizeof(VoiceSelectEnslaved[0]) * VoiceSelectEnslaved.Count());
		pcbSize->LowPart += sizeof(int) + (sizeof(VoiceSelectDeactivated[0]) * VoiceSelectDeactivated.Count());
		pcbSize->LowPart += sizeof(int) + (sizeof(VoiceMove[0]) * VoiceMove.Count());
		pcbSize->LowPart += sizeof(int) + (sizeof(VoiceAttack[0]) * VoiceAttack.Count());
		pcbSize->LowPart += sizeof(int) + (sizeof(VoiceSpecialAttack[0]) * VoiceSpecialAttack.Count());
		pcbSize->LowPart += sizeof(int) + (sizeof(VoiceDie[0]) * VoiceDie.Count());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		pcbSize->LowPart += sizeof(int) + sizeof(SurvivorBySide[0]) * SurvivorBySide.Count();
		pcbSize->LowPart += 2 * sizeof(int) + sizeof(DamageSmoke[0]) * (DamageSmoke.Count() + DamageSparks.Count());
#endif
		pcbSize->LowPart += sizeof(int) + (sizeof(VoiceFeedback[0]) * VoiceFeedback.Count());
		pcbSize->LowPart += sizeof(int) + (sizeof(MoveSound[0]) * MoveSound.Count());
		pcbSize->LowPart += sizeof(int) + (sizeof(DieSound[0]) * DieSound.Count());
		pcbSize->LowPart += sizeof(int) + (sizeof(Explosion[0]) * Explosion.Count());
		pcbSize->LowPart += sizeof(int) + (sizeof(DestroyAnim[0]) * DestroyAnim.Count());
		pcbSize->LowPart += sizeof(int) + (sizeof(DebrisTypes[0]) * DebrisTypes.Count());
		pcbSize->LowPart += sizeof(int) + (sizeof(DebrisAnims[0]) * DebrisAnims.Count());
		pcbSize->LowPart += sizeof(int) + (sizeof(Dock[0]) * Dock.Count());
		pcbSize->LowPart += sizeof(int) + (sizeof(DebrisMaximums[0]) * DebrisMaximums.Count());
		pcbSize->LowPart += sizeof(int) + (sizeof(DamageParticleSystems[0]) * DamageParticleSystems.Count());
		pcbSize->LowPart += sizeof(int) + (sizeof(DestroyParticleSystems[0]) * DestroyParticleSystems.Count());
		res = S_OK;
	}
	return(res);
}

// FUNCTION: GAMEMD 0x007171A0
void TechnoTypeClass::Compute_CRC(class CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
	crc(ThreatAvoidanceCoefficient);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    crc(DefaultToGuardArea); crc(LeptonMindControlOffset); crc(MindControlRingOffset);
    crc(int(ExplicitTypeKeys)); crc(JumpjetTurnRate); crc(JumpjetSpeed);
    crc(JumpjetClimb); crc(JumpjetCrash); crc(JumpjetHeight); crc(JumpjetAccel);
    crc(JumpjetWobbles); crc(JumpjetNoWobbles); crc(JumpjetDeviation); crc(JumpjetRotateOnCrash); crc(JumpjetCrashROT);
#endif
	crc(SlowdownDistance);
	crc(DeaccelerationFactor);
	crc(AccelerationFactor);
	crc(CloakingSpeed);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(CloakStages);
	crc(CloakAllowed); crc(SensorWarn); crc(SensorsSight);
	crc(Experience.FromPassengers); crc(Experience.PromotePassengers); crc(Experience.FromAirstrike);
	crc(Experience.Passenger); crc(Experience.Airstrike); crc(Experience.MindControlSelf);
	crc(Experience.MindControlVictim); crc(Experience.SpawnOwner); crc(Experience.Spawn);
	crc(PilotCount); crc(TechnicianChance); crc(EngineerChance);
	crc(PilotChance[0]); crc(PilotChance[1]); crc(PilotChance[2]);
	crc(PassengerChance[0]); crc(PassengerChance[1]); crc(PassengerChance[2]);
	crc(SurvivorBySide.Count());
	for (int i = 0; i < SurvivorBySide.Count(); ++i) crc(SurvivorBySide[i] ? int(SurvivorBySide[i]->HeapID) : -1);
	crc(PromotePassengers); crc(ProtectedDriver); crc(DriverMinHealth);
	crc(KeepAlive); crc(AresOwnedCount); crc(ImmuneToAbduction); crc(PassengerTurret);
	crc(PromotionSounds[0]); crc(PromotionSounds[1]);
	crc(PromotionVoices[0]); crc(PromotionVoices[1]);
	crc(PromotionFlash[0]); crc(PromotionFlash[1]);
	crc(VeteranAbilities[ABILITY_PROTECTED_DRIVER]); crc(EliteAbilities[ABILITY_PROTECTED_DRIVER]);
	crc(int(ImmuneToBerserk)); crc(BerserkROFMultiplier);
	crc(VeteranAbilities[ABILITY_RAD_IMMUNE]); crc(EliteAbilities[ABILITY_RAD_IMMUNE]);
	crc(VeteranAbilities[ABILITY_UNWARPABLE]); crc(EliteAbilities[ABILITY_UNWARPABLE]);
	crc(VeteranAbilities[ABILITY_POISON_IMMUNE]); crc(EliteAbilities[ABILITY_POISON_IMMUNE]);
	crc(VeteranAbilities[ABILITY_PSIONIC_WEAPON_IMMUNE]); crc(EliteAbilities[ABILITY_PSIONIC_WEAPON_IMMUNE]);
	crc(VeteranAbilities[ABILITY_PSIONICS_IMMUNE]); crc(EliteAbilities[ABILITY_PSIONICS_IMMUNE]);
	crc(CloakDeployed);
	crc(CloakPowered);
	crc(IsCloakStop);
#endif
	crc(DebrisTypes.Count());
	crc(DebrisAnims.Count());
	crc(Dock.Count());
	crc(DebrisMaximums.Count());
	crc((char*)&Locomotor, sizeof(Locomotor));
	crc(VoxelCenterY);
	crc(VoxelCenterX);
	crc(Weight);
	crc(PhysicalSize);
	crc(Size);
	crc(SizeLimit);
	crc(HoverAttack);
	crc(InitialMission);
	crc(IsImmuneToVeins);
	crc(IsTiberiumHeal);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(IsTiberiumProof);
	crc(int(TiberiumRemains));
	crc(TiberiumTransmogrify);
#endif
	crc(IsTargetLaser);
	crc(RollAngle);
	crc(PitchAngle);
	crc(PitchSpeed);
	crc(FlightLevel);
	crc(BuildLimit);
	crc(Category);
	crc(DeployTime);
	crc(FireAngle);
	crc(PipScale);
	crc(VoiceSelect.Count());
	crc(VoiceSelectEnslaved.Count());
	crc(VoiceMove.Count());
	crc(VoiceAttack.Count());
	crc(VoiceSpecialAttack.Count());
	crc(VoiceDie.Count());
	crc(VoiceFeedback.Count());
	crc(MoveSound.Count());
	crc(DieSound.Count());
	crc(DamageParticleSystems.Count());
	crc(DestroyParticleSystems.Count());
	crc(MZone);
	crc(ThreatRange);
	crc(MaxDebris);
	crc(MinDebris);
	crc(MaxPassengers);
	crc(SightRange);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(BaseSightRange);
#endif
	crc(Cost);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(ParachuteAnim ? int(ParachuteAnim->HeapID) : -1);
	crc(Flight.AttackVoice); crc(Flight.AbortVoice);
	crc(Flight.ChuteRate); crc(Flight.FreeRate); crc(Flight.ChuteMax); crc(Flight.FreeMax);
	crc(Flight.HasDigIn); crc(Flight.HasDigOut); crc(Flight.DigInSound); crc(Flight.DigOutSound);
	if (Flight.DigIn) crc(Flight.DigIn->Name());
	if (Flight.DigOut) crc(Flight.DigOut->Name());
	Effect.CRC(crc);
	crc(EMPSparkles ? int(EMPSparkles->HeapID) : -1);
	crc(EMPModifier); crc(CurtainModifier); crc(RadialIndicatorRadius); crc(EMPThreshold); crc(int(ImmuneToEMP)); crc(HasEMPSparkles);
	crc(VeteranAbilities[ABILITY_EMP_IMMUNE]); crc(EliteAbilities[ABILITY_EMP_IMMUNE]);
	crc(Harvest.LongScan);
	crc(Harvest.ShortScan);
	crc(Harvest.ScanCorrection);
	crc(Harvest.TooFarDistance);
	crc(Harvest.KickDelay);
	crc(BuildTime.Speed);
	crc(BuildTime.Cost);
	crc(BuildTime.LowPowerPenalty);
	crc(BuildTime.MinLowPower);
	crc(BuildTime.MaxLowPower);
	crc(BuildTime.MultipleFactory);
#endif
	crc(Soylent);
	crc(Level);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ProductionRules.CRC(crc);
	Defence.CRC(crc);
	crc(DesignatorRange); crc(InhibitorRange);
	InitialPayload.CRC(crc);
	crc(AirRate);
	Passengers.Allowed.CRC(crc);
	Passengers.Disallowed.CRC(crc);
	crc(PassengersBySize);
	crc(Healing.Interval);
	crc(Healing.CombatDelay);
	crc(Healing.Amount, sizeof(Healing.Amount));
	crc(Healing.Limit, sizeof(Healing.Limit));
	crc(GroupAs, int(strlen(GroupAs)));
	Operators.CRC(crc); PoweredBy.CRC(crc);
	crc(IFVMode); crc(Gunner); crc(TurretCount); crc(WeaponCount); crc(NumberedWeapons);
	if (GunnerModes) {
		for (int i = 0; i < WeaponCount; ++i) {
			auto const &mode = GunnerModes[i];
			crc(mode.Turret);
			crc(mode.Label, sizeof(mode.Label));
			auto normal = GetWeapon(i)->Weapon;
			auto elite = i < INLINE_WEAPONS ? EliteWeapons[i].Weapon : mode.Elite.Weapon;
			crc(normal ? normal->Fetch_ID() : -1);
			crc(elite ? elite->Fetch_ID() : -1);
			if (NumberedWeapons) {
				const auto& a=GetWeapon(i)->FireFLH;
				const auto& b=(i<INLINE_WEAPONS ? EliteWeapons[i] : mode.Elite).FireFLH;
				crc(a.X); crc(a.Y); crc(a.Z);
				crc(b.X); crc(b.Y); crc(b.Z);
			}
		}
	}
	crc(AnyOperator); crc(CanDrive); crc(CanBeDriven);
	crc(HijackerAllowed); crc(HijackerOneTime); crc(HijackerBreakMindControl);
	crc(HijackerKillPilots); crc(HijackerEnterSound); crc(HijackerLeaveSound);
	Conversion.CRC(crc);
	crc(TurretROT);
	crc(DeployDir);
#endif
	crc(Prerequisite.Count());
	crc(PrerequisiteOverride.Count());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Requirements.CRC(crc);
#endif
	crc(Risk);
	crc(Reward);
	crc(MaxSpeed);
	crc(Speed);
	crc(MaxAmmo);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(ReloadAmount);
	crc(HasEmptyReloadAmount);
	crc(EmptyReloadAmount);
	crc(int(ReloadInTransport));
	crc(NoAmmoWeapon);
	crc(NoAmmoAmount);
#endif
	crc(AirRangeBonus);
	crc((int)Ownable);
	crc(AIBasePlanningSide);
	crc(Rotation);
	crc(ROT);
	crc(TurretOffset);
	crc(Points);
	crc(Explosion.Count());
	crc(DestroyAnim.Count());
	crc(ShadowIndex);
	crc(Capacity);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(TiberiumSpill);
	crc(Bounty);
	crc(BountyValues[0]);
	crc(BountyValues[1]);
	crc(BountyValues[2]);
#endif
	crc(IsTrain);
	crc(IsDropship);
	crc(IsToProtect);
	crc(IsDisableable);
	crc(IsUnbuildable);
	crc(IsDoubleOwned);
	crc(IsInvisible);
	crc(IsRadarVisible);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(RadarJamRadius);
#endif
	crc(IsLeader);
	crc(IsScanner);
	crc(IsNominal);
	crc(DontScore);
	crc(DamageSelf);
	crc(IsTurretEquipped);
	crc(IsRepairable);
	crc(IsCrew);
	crc(IsRemappable);
	crc(IsCloakable);
	crc(GapGenerator);
	crc(GapRadiusInCells);
	crc(SuperGapRadiusInCells);
	crc(Teleporter);
	crc(IsSelfHealing);
	crc(IsExploding);
	crc(IsNoAutoFire);
	crc(TurretSpins);
	crc(Normalized);
	crc(IsManualReload);
	crc(IsVisibleLoad);
	crc(IsLightningRod);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(SeekerIgnore); crc(ShiftAllowed); crc(ShiftVehicle); crc(ShiftCrushable); crc(HSBuilding);
	crc(SeekerStats, sizeof(SeekerStats)); crc(RodModifier);
	crc(NoManualFire); crc(NoManualUnload); crc(NoManualEnter); crc(NoSelfGuardArea);
	crc(PassiveGuard); crc(PassiveCloak); crc(OmniCrusherAggressive); crc(GattlingCycle);
	crc(CivilianEnemy); crc(AlternateTheaterArt); crc(FakeOf ? FakeOf->Fetch_ID() : -1);
	crc(DrainLocal); crc(DrainAmount); crc(CrushDamage, sizeof(CrushDamage));
	crc(CrushDamageWarhead ? CrushDamageWarhead->Fetch_ID() : -1);
#endif
	crc(DisableVoxelCache);
	crc(DisableShadowCache);
	crc(MobileFire);
	crc(OpportunityFire);
	crc(DistributedFire);
}

// FUNCTION: GAMEMD 0x007177C0
YRWeaponDataStruct const * TechnoTypeClass::GetWeapon(int index) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (unsigned(index) >= INLINE_WEAPONS)
		return GunnerModes && unsigned(index) < unsigned(WeaponCount) ? &GunnerModes[index].Normal : nullptr;
#endif
	return(&Weapons[index]);
}

// FUNCTION: GAMEMD 0x007177E0
YRWeaponDataStruct * TechnoTypeClass::GetEliteWeapon(int index)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (unsigned(index) >= INLINE_WEAPONS)
		return GunnerModes && unsigned(index) < unsigned(WeaponCount) ? &GunnerModes[index].Elite : nullptr;
#endif
	return(&EliteWeapons[index]);
}

// FUNCTION: GAMEMD 0x00717800
int TechnoTypeClass::GetFlightLevel(void) const
{
	if (FlightLevel == -1) {
		return(Rule->FlightLevel);
	}
	return(FlightLevel);
}

// FUNCTION: GAMEMD 0x00717820
void TechnoTypeClass::Load_Palette(void)
{
	if (PaletteFile[0]) {
		Palette = ColorScheme::GeneratePalette(PaletteFile);
	}
}

// FUNCTION: GAMEMD 0x00717840
void TechnoTypeClass::FUN_00717840(void)
{
	for (int index = 0; index < TechnoTypes.Count(); index++) {
		TechnoTypes[index]->Load_Palette();
	}
}

// FUNCTION: GAMEMD 0x00717880
bool TechnoTypeClass::HasMultipleTurrets(void) const
{
	return(TurretCount > 0);
}

// FUNCTION: GAMEMD 0x00717890
void TechnoTypeClass::Set_Turret_Weapon(int index, int weapon)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GunnerModes && unsigned(weapon) < unsigned(WeaponCount) && index >= -1 && index < TurretCount)
		GunnerModes[weapon].Turret = index;
#else
	TurretWeapon[weapon] = index;
#endif
}

// FUNCTION: GAMEMD 0x007178B0
int TechnoTypeClass::Get_Turret_Weapon(int weapon) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!GunnerModes || unsigned(weapon) >= unsigned(WeaponCount)) return -1;
	const int turret = GunnerModes[weapon].Turret;
	return unsigned(turret) < unsigned(TurretCount) ? turret : -1;
#else
	return(TurretWeapon[weapon]);
#endif
}

// FUNCTION: GAMEMD 0x007178C0
Coord TechnoTypeClass::GetParticleSysOffset(void) const
{
	if (DamSmkOffScrnRel) {
		Point2D pixel = Point2D(DamageSmokeOffset.X, DamageSmokeOffset.Y);
		Coord coord;
		coord = Coord(TacticalMap->Pixel_To_Lepton(pixel), 0);
		int h = DamageSmokeOffset.Z * 10;
		coord.X -= h;
		coord.Y -= h;
		int height = (int)(fastmath::sqrt((double)h * (double)h * 2) * 0.58);
		if (DamageSmokeOffset.Z < 0) {
			coord.Z += height;
		} else {
			coord.Z -= height;
		}
		return (coord);
	}
	return (DamageSmokeOffset);
}

// SYNTHETIC: GAMEMD 0x007179A0
// ??_GTechnoTypeClass@@UAEPAXI@Z

// FUNCTION: GAMEMD 0x007179C0
// ??1AbilityFlagsType@@QAE@XZ

// FUNCTION: GAMEMD 0x007179D0
AbilityFlagsType AbilityFlagsType::operator=(AbilityFlagsType const & that)
{
	if (this != &that) {
		memcpy(this, &that, sizeof(*this));
	}
	return(*this);
}

// FUNCTION: GAMEMD 0x00717A30
void TurretControl::FUN_00717A30(int travel)
{
	Travel = travel;
}

// FUNCTION: GAMEMD 0x00717A40
int TurretControl::FUN_00717A40(void) const
{
	return(Travel);
}

// FUNCTION: GAMEMD 0x00717A50
void TurretControl::FUN_00717A50(int frames)
{
	CompressFrames = (frames > 0) ? frames : 1;
}

// FUNCTION: GAMEMD 0x00717A70
int TurretControl::FUN_00717A70(void) const
{
	return(CompressFrames);
}

// FUNCTION: GAMEMD 0x00717A80
void TurretControl::FUN_00717A80(int frames)
{
	RecoverFrames = (frames > 0) ? frames : 1;
}

// FUNCTION: GAMEMD 0x00717AA0
int TurretControl::FUN_00717AA0(void) const
{
	return(RecoverFrames);
}

// FUNCTION: GAMEMD 0x00717AB0
void TurretControl::FUN_00717AB0(int frames)
{
	HoldFrames = (frames > 0) ? frames : 1;
}

// FUNCTION: GAMEMD 0x00717AD0
int TurretControl::FUN_00717AD0(void) const
{
	return(HoldFrames);
}

// FUNCTION: GAMEMD 0x00717AE0
bool FUN_00717AE0(VoxelLibrary * library)
{
	return(!library->Load_Failed());
}

// TEMPLATE: GAMEMD 0x00717AF0
// ??0?$TypeList@PBVParticleSystemTypeClass@@@@QAE@XZ
// TEMPLATE: GAMEMD 0x00717B20
// ?Save@?$TypeList@PBVParticleSystemTypeClass@@@@QBEXPAUIStream@@@Z
// SYNTHETIC: GAMEMD 0x00717B70
// ??_G?$TypeList@PBVParticleSystemTypeClass@@@@UAEPAXI@Z
// TEMPLATE: GAMEMD 0x00717BC0
// ??0?$DynamicVectorClass@PBVVoxelAnimTypeClass@@@@QAE@ABVNoInitClass@@@Z
// TEMPLATE: GAMEMD 0x00717BD0
// ??0?$DynamicVectorClass@H@@QAE@ABVNoInitClass@@@Z
// TEMPLATE: GAMEMD 0x00717BE0
// ??0?$DynamicVectorClass@PBVBuildingTypeClass@@@@QAE@ABVNoInitClass@@@Z
// TEMPLATE: GAMEMD 0x00717BF0
// ??0?$DynamicVectorClass@PBVAnimTypeClass@@@@QAE@ABVNoInitClass@@@Z
// TEMPLATE: GAMEMD 0x00717C00
// ??4?$VectorClass@PBVParticleSystemTypeClass@@@@QAEAAV0@ABV0@@Z
// TEMPLATE: GAMEMD 0x00717C70
// ??0?$DynamicVectorClass@PBVParticleSystemTypeClass@@@@QAE@IPBQBVParticleSystemTypeClass@@@Z
// TEMPLATE: GAMEMD 0x00717CD0
// ?Add@?$DynamicVectorClass@PBVParticleSystemTypeClass@@@@QAE_NABQBVParticleSystemTypeClass@@@Z
// TEMPLATE: GAMEMD 0x00717D20
// ??0?$TypeList@PBVParticleSystemTypeClass@@@@QAE@ABV0@@Z
// TEMPLATE: GAMEMD 0x00717DB0
// ?Delete_Index@?$DynamicVectorClass@PAVTechnoTypeClass@@@@QAE_NH@Z

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void TechnoTypeClass::Resolve_Damage_Particles()
{
	if (!HasDamageSmoke) DamageSmoke.Reset_Active();
	if (!HasDamageSparks) DamageSparks.Reset_Active();
	if (HasDamageSmoke && HasDamageSparks) return;
	for (int i = 0; i < DamageParticleSystems.Count(); ++i) {
		const auto *system = DamageParticleSystems[i];
		if (!system) continue;
		if (!HasDamageSmoke && system->BehavesLike == PSYS_BEHAVIOR_SMOKE) DamageSmoke.Add(system);
		if (!HasDamageSparks && system->BehavesLike == PSYS_BEHAVIOR_SPARK) DamageSparks.Add(system);
	}
}

int TechnoTypeClass::Loss_Voice() const
{
	if (DontScore || IsInsignificant || Spawned || (LostVoice == -2 && Fetch_RTTI() == RTTI_BUILDINGTYPE)) return -1;
	return LostVoice;
}

void TechnoTypeClass::Detach(AbstractClass const *target, bool all)
{
	BASECLASS::Detach(target, all);
	if (all && target) ProductionRules.Detach(target);
	if (all && target) {
		InitialPayload.Detach(target);
		if (Passengers.Allowed.Any()) Passengers.Allowed.DetachType(*target);
		if (Passengers.Disallowed.Any()) Passengers.Disallowed.DetachType(*target);
	}
	if (all && target && Operators.Any()) Operators.DetachType(*target);
	if (all && target && PoweredBy.Any() && target->Fetch_RTTI() == RTTI_BUILDINGTYPE) {
		const int id = static_cast<BuildingTypeClass const *>(target)->HeapID;
		if (PoweredBy.Contains(id)) {
			PoweredBy.Detach(id);
			BuildingIndex::RegisterSources(*this);
		}
	}
	if (all && target && SurvivorBySide.Count() && target->Fetch_RTTI() == RTTI_INFANTRYTYPE) {
		for (int i = 0; i < SurvivorBySide.Count(); ++i)
			if (SurvivorBySide[i] == target) SurvivorBySide[i] = nullptr;
	}
	if (all && target && target->Fetch_RTTI() == RTTI_PARTICLESYSTEMTYPE) {
		auto remove = [target](ParticleList &list) {
			for (int i = list.Count() - 1; i >= 0; --i) if (list[i] == target) list.Delete_Index(i);
		};
		remove(DamageParticleSystems); remove(DestroyParticleSystems); remove(DamageSmoke); remove(DamageSparks);
	}
	if (all && target) Conversion.Detach(target);
	if (all && target == Requirements.ReversedAs) Requirements.ReversedAs = nullptr;
	if (all && target == ParachuteAnim) ParachuteAnim = nullptr;
	if (all && target == Flight.DigIn) Flight.DigIn = nullptr;
	if (all && target == Flight.DigOut) Flight.DigOut = nullptr;
	if (all && target == EMPSparkles) EMPSparkles = nullptr;
	if (all && target == CrushDamageWarhead) CrushDamageWarhead = nullptr;
	if (all && target == FakeOf) FakeOf = nullptr;
	if (target == Effect.Animation) Effect.Animation = nullptr;
}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void AresInsignia::Badge::Reload()
{
	Image = File[0] ? static_cast<ShapeSet const *>(FileSystem::LoadFile(File, false)) : nullptr;
}

void AresInsignia::Badge::Read(CCINIClass const &ini, const char *section, const char *fileKey, const char *frameKey)
{
	if (ini.Is_Present(section, fileKey)) {
		char name[128];
		ini.Get_String(section, fileKey, "", name, sizeof(name));
		File[0] = 0;
		if (name[0] && _stricmp(name, "<none>") && strlen(name) + 5 <= sizeof(File))
			sprintf_s(File, "%s.shp", name);
		Reload();
	}
	// Zero is reserved for "automatic", including for types not yet read from INI.
	if (ini.Is_Present(section, frameKey)) {
		int index = ini.Get_Int(section, frameKey, -1);
		Frame = index >= 0 && index < INT_MAX ? index + 1 : 0;
	}
}

int AresInsignia::Badge::Resolve(ShapeSet const *&image, int fallback) const
{
	const auto *chosen = Image ? Image : image;
	int index = Frame ? Frame - 1 : (Image ? 0 : fallback);
	if (chosen && index >= 0 && index < chosen->Get_Count()) {
		image = chosen;
		return index;
	}
	return image && fallback >= 0 && fallback < image->Get_Count() ? fallback : -1;
}

void AresInsignia::Read(CCINIClass const &ini, const char *section)
{
	Rookie.Read(ini, section, "Insignia.Rookie", "InsigniaFrame.Rookie");
	Veteran.Read(ini, section, "Insignia.Veteran", "InsigniaFrame.Veteran");
	Elite.Read(ini, section, "Insignia.Elite", "InsigniaFrame.Elite");
	if (ini.Is_Present(section, "Insignia.ShowEnemy")) {
		OverrideVisibility = true;
		ShowEnemy = ini.Get_Bool(section, "Insignia.ShowEnemy", true);
	}
}

void AresInsignia::Reload()
{
	Rookie.Reload();
	Veteran.Reload();
	Elite.Reload();
}
#endif
