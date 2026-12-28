// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#include "ilocos.h"
#include "warhead.h"
#include "_warhead.h"
#include "animtype.h"
#include "ccini.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ini_type_value.h"
#include "game/extensions/yrpp_b3_early.inc"
#endif
#include "findmake.h"
#include "globals.h"
#include "partsys.h"
#include "psystype.h"
#include "session.h"
#include "geometry.h"
#include "stimer.h"
#include "sun.h"
#include "swizzle.h"
#include "tracker.h"
#include "vector.h"
#include "vanimtype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "house.h"
#include "game/ares_emp.h"
#include "scenario.h"
#include "techno.h"
#include "techtype.h"
#endif
#include "incdec.h"

// SYNTHETIC: GAMEMD 0x0075CC90 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x0075CCC0 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x0075CCE0 SYMBOL
// _$E41
// SYNTHETIC: GAMEMD 0x0075CD00 SYMBOL
// _$E44
// SYNTHETIC: GAMEMD 0x0075CD20 SYMBOL
// _$E47
// SYNTHETIC: GAMEMD 0x0075CD40 SYMBOL
// _$E50
// SYNTHETIC: GAMEMD 0x0075CD60 SYMBOL
// _$E53
// SYNTHETIC: GAMEMD 0x0075CDA0 SYMBOL
// _$E56
// SYNTHETIC: GAMEMD 0x0075CDD0 SYMBOL
// _$E59
// SYNTHETIC: GAMEMD 0x0075CE00 SYMBOL
// _$E62
// SYNTHETIC: GAMEMD 0x0075CE30 SYMBOL
// _$E65
// SYNTHETIC: GAMEMD 0x0075CE40 SYMBOL
// _$E68
// SYNTHETIC: GAMEMD 0x0075CE60 SYMBOL
// _$E71

// FUNCTION: GAMEMD 0x0075CE80
float _Parse_Percentage(const char * string)
{
	if (strchr(string, '%')) {
		return((double)atoi(string) / 100);
	}

	return(atof(string));
}


// FUNCTION: GAMEMD 0x0075CEC0
WarheadTypeClass::WarheadTypeClass(char const * ininame) :
	BASECLASS(ininame),
	Deform(0),
	ProneDamage(1.),
	DeformThreshhold(0),
	ExplosionSet(),
	InfantryDeath(0),
	SpreadFactor(0),
	CellInset(0),
	PercentAtMax(1),
	CausesDelayKill(false),
	DelayKillFrames(5),
	DelayKillAtMax(1),
	CombatLightSize(0),
	Particle(NULL),
	IsWallDestroyer(false),
	WallAbsoluteDestroyer(false),
	PenetratesBunker(false),
	IsWoodDestroyer(false),
	IsTiberiumDestroyer(false),
	IsOrganic(false),
	IsSparky(false),
	Sonic(false),
	IsFire(false),
	IsConventional(false),
	IsRocker(false),
	DirectRocker(false),
	IsBright(false),
	CLDisableRed(false),
	CLDisableGreen(false),
	CLDisableBlue(false),
	IsEMEffect(false),
	MindControl(false),
	Poison(false),
	IvanBomb(false),
	ElectricAssault(false),
	Parasite(false),
	Temporal(false),
	IsLocomotor(false),
	Locomotor(CLSID_TeleportLocomotion),
	Airstrike(false),
	Psychedelic(false),
	BombDisarm(false),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	UnlimboDetonate(false), ReturnExact(false), ReturnKeepTarget(true), ReturnKeepSelected(true),
#endif
	Paralyzes(0),
	Culling(false),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	RelativeDamage(false),
	RelativePercent{},
	CullingBelowHealth{0, 0, -1},
	CullingChance{100, 100, 100},
#endif
	MakesDisguise(false),
	NukeMaker(false),
	Radiation(false),
	PsychicDamage(false),
	AffectsAllies(true),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AffectsEnemies(true),
	AffectsOwner(-1),
	AllowZeroDamage(false), Malicious(true), PreventScatter(false), SuppressUnitLost(false), PreventScatterExplicit(false),
	EffectsRequireDamage(false), EffectsRequireVerses(true),
	KillDriver(false), RemoveDriverVeterancy(false), DriverChance(1.0), DriverBelow(1.0), DriverOwner(DriverHouse::Special),
	FlashDuration(0), SonarDuration(0), DisableWeaponsDuration(0),
	EMPDuration(0), EMPCap(-1),
	TemporalWarpAway(nullptr), InfDeathAnim(nullptr), TemporalHealthFactor(0.0), DeployedDamage(1.0), PermanentControl(false),
	CurtainDuration(0), CurtainCap(-1), CurtainFlash(-1), Impact{}, DieOverride(-2), VoiceOverride(-2),
	SuppressVehicleDeath(false), SuppressInfantryDeath(false), EMPSparkles(nullptr), Effect(AresEffects::Definition::Defaults()), HasEMPSparkles(false),
	DamageAirThreshold(0), MaxAffect(-1),
#endif
	Bullets(false),
	IsVeinhole(false),
	ShakeXlo(0),
	ShakeXhi(0),
	ShakeYlo(0),
	ShakeYhi(0),
	DebrisTypes(),
	DebrisMaximums(),
	MaxDebris(0),
	MinDebris(0)
{
	Create_ID();

	DebrisTypes.Clear();
	DebrisMaximums.Clear();

	Warheads.Add(this);
	AbstractTypePtrTracker.Add(this);

	for (ArmorType armor = ARMOR_FIRST; armor < ARMOR_COUNT; armor++) {
		Modifier[armor] = 1;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ArmorFlags[armor] = AresArmor::All;
		ArmorOverrides[armor] = 0;
#endif
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Impact.Ripple = Impact.Bridge = -1;
	Impact.Rock = true;
	Impact.Flash = ininame && !_stricmp(ininame, "NUKE") ? 30 : 0;
	AresArmor::Read(*this, nullptr);
#endif
}

// FUNCTION: GAMEMD 0x0075D1B0
WarheadTypeClass::WarheadTypeClass(NoInitClass const & x) :
	BASECLASS(x),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	DebrisTypes(),
	DebrisMaximums()
#else
	DebrisTypes(x),
	DebrisMaximums(x)
#endif
{
}

// FUNCTION: GAMEMD 0x0075D230
WarheadTypeClass::~WarheadTypeClass(void)
{
	Detach_This_From_All(this, true);
	Warheads.Delete(this);
	AbstractTypePtrTracker.Delete(this);
}

// FUNCTION: GAMEMD 0x0075D3A0
bool WarheadTypeClass::Read_INI(CCINIClass & ini)
{
	ini.Reset();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (YR::Config::ReadValue(ini,Name(),"PreventScatter",PreventScatter))
        PreventScatterExplicit=true;
    else if (!PreventScatterExplicit)
        YR::Config::ReadValue(ini,"CombatDamage","Warhead.PreventScatter",PreventScatter);
#endif
	if (ini.Is_Present(Name())) {
		SpreadFactor = ini.Get_Float(Name(), "CellSpread", SpreadFactor);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Bound range conversions and radiation coordinates even for malformed INI values.
		if (!(SpreadFactor >= 0)) SpreadFactor = 0;
		if (SpreadFactor > MAP_CELL_W + MAP_CELL_H / 2) SpreadFactor = MAP_CELL_W + MAP_CELL_H / 2;
#endif
		CellInset = ini.Get_Float(Name(), "CellInset", CellInset);
		PercentAtMax = ini.Get_Float(Name(), "PercentAtMax", PercentAtMax);
		CausesDelayKill = ini.Get_Bool(Name(), "CausesDelayKill", CausesDelayKill);
		DelayKillFrames = ini.Get_Int(Name(), "DelayKillFrames", DelayKillFrames);
		DelayKillAtMax = ini.Get_Float(Name(), "DelayKillAtMax", DelayKillAtMax);
		CombatLightSize = ini.Get_Float(Name(), "CombatLightSize", CombatLightSize);
		Particle = TGet_Class(ini, Name(), "Particle", Particle);

		IsConventional = ini.Get_Bool(Name(), "Conventional", IsConventional);
		IsWallDestroyer = ini.Get_Bool(Name(), "Wall", IsWallDestroyer);
		WallAbsoluteDestroyer = ini.Get_Bool(Name(), "WallAbsoluteDestroyer", WallAbsoluteDestroyer);
		PenetratesBunker = ini.Get_Bool(Name(), "PenetratesBunker", PenetratesBunker);
		IsWoodDestroyer = ini.Get_Bool(Name(), "Wood", IsWoodDestroyer);
		IsTiberiumDestroyer = ini.Get_Bool(Name(), "Tiberium", IsTiberiumDestroyer);
		IsSparky = ini.Get_Bool(Name(), "Sparky", IsSparky);
		Sonic = ini.Get_Bool(Name(), "Sonic", Sonic);
		IsRocker = ini.Get_Bool(Name(), "Rocker", IsRocker);
		DirectRocker = ini.Get_Bool(Name(), "DirectRocker", DirectRocker);
		IsFire = ini.Get_Bool(Name(), "Fire", IsFire);
		IsBright = ini.Get_Bool(Name(), "Bright", IsBright);
		CLDisableRed = ini.Get_Bool(Name(), "CLDisableRed", CLDisableRed);
		CLDisableGreen = ini.Get_Bool(Name(), "CLDisableGreen", CLDisableGreen);
		CLDisableBlue = ini.Get_Bool(Name(), "CLDisableBlue", CLDisableBlue);

		ExplosionSet = TGet_TypeList<AnimTypeClass>(ini, Name(), "AnimList", ExplosionSet);

		InfantryDeath = ini.Get_Int(Name(), "InfDeath", InfantryDeath);

		Deform = ini.Get_Float(Name(), "Deform", Deform);
		DeformThreshhold = ini.Get_Int(Name(), "DeformThreshhold", DeformThreshhold);

		IsEMEffect = ini.Get_Bool(Name(), "EMEffect", IsEMEffect);
		MindControl = ini.Get_Bool(Name(), "MindControl", MindControl);
		Poison = ini.Get_Bool(Name(), "Poison", Poison);
		IvanBomb = ini.Get_Bool(Name(), "IvanBomb", IvanBomb);
		ElectricAssault = ini.Get_Bool(Name(), "ElectricAssault", ElectricAssault);
		Parasite = ini.Get_Bool(Name(), "Parasite", Parasite);
		Temporal = ini.Get_Bool(Name(), "Temporal", Temporal);
		IsLocomotor = ini.Get_Bool(Name(), "IsLocomotor", IsLocomotor);
		Locomotor = ini.Get_CLSID(Name(), "Locomotor", Locomotor);
		Airstrike = ini.Get_Bool(Name(), "Airstrike", Airstrike);
		Psychedelic = ini.Get_Bool(Name(), "Psychedelic", Psychedelic);
		BombDisarm = ini.Get_Bool(Name(), "BombDisarm", BombDisarm);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		YR_ReturnPlanV1 plan{};
		const int prior=int(UnlimboDetonate)|(int(ReturnExact)<<1)|(int(ReturnKeepTarget)<<2)|(int(ReturnKeepSelected)<<3);
		if (GameExtensions::B3::ReturnPlan(ini,Name(),prior,plan)) {
			UnlimboDetonate=plan.enabled!=0;
			ReturnExact=plan.exact!=0;
			ReturnKeepTarget=plan.keep_target!=0;
			ReturnKeepSelected=plan.keep_selected!=0;
		} else {
			UnlimboDetonate=ini.Get_Bool(Name(),"UnlimboDetonate",UnlimboDetonate);
			ReturnExact=ini.Get_Bool(Name(),"UnlimboDetonate.ForceLocation",ReturnExact);
			ReturnKeepTarget=ini.Get_Bool(Name(),"UnlimboDetonate.KeepTarget",ReturnKeepTarget);
			ReturnKeepSelected=ini.Get_Bool(Name(),"UnlimboDetonate.KeepSelected",ReturnKeepSelected);
		}
#endif
		Paralyzes = ini.Get_Int(Name(), "Paralyzes", Paralyzes);
		Culling = ini.Get_Bool(Name(), "Culling", Culling);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Ares 3.0p1 new/warheads/{relativedamage,culling}.html use integer percentages.
		const auto percent = [&](char const * key, int previous, int minimum) {
			const int value = ini.Get_Int(Name(), key, previous);
			return static_cast<signed char>(value < minimum ? minimum : value > 100 ? 100 : value);
		};
		RelativeDamage = ini.Get_Bool(Name(), "RelativeDamage", RelativeDamage);
		auto &rel = RelativePercent;
		rel.Buildings = percent("RelativeDamage.Buildings", rel.Buildings, -100);
		rel.Aircraft = percent("RelativeDamage.Aircraft", rel.Aircraft, -100);
		rel.Infantry = percent("RelativeDamage.Infantry", rel.Infantry, -100);
		rel.Vehicles = percent("RelativeDamage.Vehicles", rel.Vehicles, -100);
		rel.Terrain = percent("RelativeDamage.Terrain", rel.Terrain, -100);
		CullingBelowHealth[0] = percent("Culling.RookieBelowHealth", CullingBelowHealth[0], -2);
		CullingBelowHealth[1] = percent("Culling.VeteranBelowHealth", CullingBelowHealth[1], -2);
		CullingBelowHealth[2] = percent("Culling.EliteBelowHealth", CullingBelowHealth[2], -2);
		if (ini.Is_Present(Name(), "Culling.Chance")) {
			CullingChance[0] = CullingChance[1] = CullingChance[2] = percent("Culling.Chance", 100, 0);
		}
		CullingChance[0] = percent("Culling.RookieChance", CullingChance[0], 0);
		CullingChance[1] = percent("Culling.VeteranChance", CullingChance[1], 0);
		CullingChance[2] = percent("Culling.EliteChance", CullingChance[2], 0);
#endif
		MakesDisguise = ini.Get_Bool(Name(), "MakesDisguise", MakesDisguise);
		NukeMaker = ini.Get_Bool(Name(), "NukeMaker", NukeMaker);

		ProneDamage = ini.Get_Float(Name(), "ProneDamage", ProneDamage);
		Radiation = ini.Get_Bool(Name(), "Radiation", Radiation);
		PsychicDamage = ini.Get_Bool(Name(), "PsychicDamage", PsychicDamage);
		AffectsAllies = ini.Get_Bool(Name(), "AffectsAllies", AffectsAllies);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AffectsEnemies = ini.Get_Bool(Name(), "AffectsEnemies", AffectsEnemies);
		if (ini.Is_Present(Name(), "AffectsOwner")) AffectsOwner = ini.Get_Bool(Name(), "AffectsOwner", AffectsAllies);
		AllowZeroDamage = ini.Get_Bool(Name(), "AllowZeroDamage", AllowZeroDamage);
		Malicious = ini.Get_Bool(Name(), "Malicious", Malicious);
		SuppressUnitLost = ini.Get_Bool(Name(), "UnitLost.Suppress", SuppressUnitLost);
		EffectsRequireDamage = ini.Get_Bool(Name(), "EffectsRequireDamage", EffectsRequireDamage);
		KillDriver = ini.Get_Bool(Name(), "KillDriver", KillDriver);
		RemoveDriverVeterancy = ini.Get_Bool(Name(), "KillDriver.RemoveVeterancy", RemoveDriverVeterancy);
		DriverChance = ini.Get_Float(Name(), "KillDriver.Chance", DriverChance);
		DriverBelow = ini.Get_Float(Name(), "KillDriver.KillBelowPercent", DriverBelow);
		char driverOwner[32];
		if (ini.Get_String(Name(), "KillDriver.Owner", "", driverOwner, sizeof(driverOwner))) {
			if (!_stricmp(driverOwner, "neutral")) DriverOwner = DriverHouse::Neutral;
			else if (!_stricmp(driverOwner, "civilian")) DriverOwner = DriverHouse::Civilian;
			else DriverOwner = DriverHouse::Special;
		}
		EffectsRequireVerses = ini.Get_Bool(Name(), "EffectsRequireVerses", EffectsRequireVerses);
		// Zero is the existing unconfigured value, including in saved rules.
		// A negative value disables only the built-in repair flash. Ordinary
		// hit effects already require a positive duration.
		if (ini.Is_Present(Name(), "Flash.Duration")) {
			const int frames = ini.Get_Int(Name(), "Flash.Duration", FlashDuration);
			FlashDuration = frames > 0 ? frames : -1;
		}
		SonarDuration = ini.Get_Int(Name(), "Sonar.Duration", SonarDuration);
		EMPDuration = ini.Get_Int(Name(), "EMP.Duration", EMPDuration);
		EMPCap = ini.Get_Int(Name(), "EMP.Cap", EMPCap);
		CurtainDuration = ini.Get_Int(Name(), "IronCurtain.Duration", CurtainDuration);
		CurtainCap = ini.Get_Int(Name(), "IronCurtain.Cap", CurtainCap);
		if (ini.Is_Present(Name(), "IronCurtain.Flash"))
			CurtainFlash = ini.Get_Bool(Name(), "IronCurtain.Flash", CurtainFlash != 0);
		SuppressVehicleDeath = ini.Get_Bool(Name(), "DeathWeapon.SuppressVehicles", SuppressVehicleDeath);
		SuppressInfantryDeath = ini.Get_Bool(Name(), "DeathWeapon.SuppressInfantry", SuppressInfantryDeath);
		SuppressDeaths.Read(ini, Name(), "DeathWeapon.Suppress", true);
		const auto sound = [&](char const *key, int previous) {
			char name[128];
			if (!ini.Get_String(Name(), key, "", name, sizeof(name))) return previous;
			if (!_stricmp(name, "<none>") || !_stricmp(name, "none")) return -1;
			return int(ini.Get_VocType(Name(), key, (VocType)previous));
		};
		DieOverride = sound("DieSound.Override", DieOverride);
		VoiceOverride = sound("VoiceDie.Override", VoiceOverride);
		Effect.Read(ini, Name());
		AresEMP::ReadSparkles(ini, Name(), EMPSparkles, HasEMPSparkles);
		PermanentControl = ini.Get_Bool(Name(), "MindControl.Permanent", PermanentControl);
		const double factor = ini.Get_Float(Name(), "Temporal.HealthFactor", TemporalHealthFactor);
		TemporalHealthFactor = factor > 0 ? (factor < 1 ? factor : 1) : 0;
		DeployedDamage = ini.Get_Float(Name(), "Damage.Deployed", DeployedDamage);
		auto animation = [&](char const *key, AnimTypeClass const *&field) {
			char id[128];
			if (ini.Get_String(Name(), key, "", id, sizeof(id)))
				field = !_stricmp(id, "none") || !_stricmp(id, "<none>") ? nullptr : AnimTypeClass::Find_Or_Make(id);
		};
		animation("Temporal.WarpAway", TemporalWarpAway);
		animation("InfDeathAnim", InfDeathAnim);
		auto &impact = Impact;
		impact.Moves = ini.Get_Bool(Name(), "PreImpactAnim.Moves", impact.Moves);
		impact.Flash = ini.Get_Int(Name(), "NukeFlash.Duration", impact.Flash);
		if (impact.Flash < 0) impact.Flash = 0;
		impact.Cannon = ini.Get_Bool(Name(), "IonCannon", impact.Cannon);
		impact.Rock = ini.Get_Bool(Name(), "IonCannon.Rock", impact.Rock);
		if (ini.Is_Present(Name(), "IonCannon.Ripple")) {
			const int frames = ini.Get_Int(Name(), "IonCannon.Ripple", impact.Frames());
			impact.Ripple = frames < 0 ? 0 : frames > 79 ? 79 : frames;
		}
		if (ini.Is_Present(Name(), "BridgeAbsoluteDestroyer"))
			impact.Bridge = ini.Get_Bool(Name(), "BridgeAbsoluteDestroyer", impact.Bridge > 0);
		if (ini.Is_Present(Name(), "IonCannon.Damage")) {
			impact.HasDamage = true;
			impact.Damage = ini.Get_Int(Name(), "IonCannon.Damage", impact.Damage);
		}
		// Explicit none must survive rules layering and suppress each individual fallback.
		if (ini.Is_Present(Name(), "PreImpactAnim")) {
			impact.HasPreAnim = true;
			animation("PreImpactAnim", impact.PreAnim);
		}
		if (ini.Is_Present(Name(), "IonCannon.Blast")) {
			impact.HasBlast = true;
			animation("IonCannon.Blast", impact.Blast);
		}
		if (ini.Is_Present(Name(), "IonCannon.Beam")) {
			impact.HasBeam = true;
			animation("IonCannon.Beam", impact.Beam);
		}
		char secondary[128];
		if (ini.Get_String(Name(), "IonCannon.Warhead", "", secondary, sizeof(secondary))) {
			impact.HasSecondary = true;
			impact.Secondary = !_stricmp(secondary, "<none>") || !_stricmp(secondary, "none")
				? nullptr : WarheadTypeClass::Find_Or_Make(secondary);
		}
		DisableWeaponsDuration = ini.Get_Int(Name(), "DisableWeapons.Duration", DisableWeaponsDuration);
		DamageAirThreshold = ini.Get_Int(Name(), "DamageAirThreshold", DamageAirThreshold);
		MaxAffect = ini.Get_Int(Name(), "CellSpread.MaxAffect", MaxAffect);
#endif
		Bullets = ini.Get_Bool(Name(), "Bullets", Bullets);
		IsVeinhole = ini.Get_Bool(Name(), "Veinhole", IsVeinhole);

		ShakeXlo = ini.Get_Int(Name(), "ShakeXlo", ShakeXlo);
		ShakeXhi = ini.Get_Int(Name(), "ShakeXhi", ShakeXhi);
		ShakeYlo = ini.Get_Int(Name(), "ShakeYlo", ShakeYlo);
		ShakeYhi = ini.Get_Int(Name(), "ShakeYhi", ShakeYhi);

		MaxDebris = ini.Get_Int(Name(), "MaxDebris", MaxDebris);
		MinDebris = ini.Get_Int(Name(), "MinDebris", MinDebris);
		if (MinDebris < 0) {
			MinDebris = 0;
		}
		if (MaxDebris < MinDebris) {
			MaxDebris = MinDebris;
		}

		DebrisTypes = TGet_TypeList<VoxelAnimTypeClass>(ini, Name(), "DebrisTypes", DebrisTypes);
		DebrisMaximums = ini.Get_IntList(IniName, "DebrisMaximums", DebrisMaximums);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AresArmor::Read(*this, &ini);
#else
		char buffer[128];
		if (ini.Get_String(Name(), "Verses", "100%%,100%%,100%%,100%%,100%%,100%%,100%%,100%%,100%%,100%%,100%%", buffer, sizeof(buffer))) {
			char * aval = strtok(buffer, ",");
			for (ArmorType armor = ARMOR_FIRST; armor < ARMOR_COUNT; armor++) {
				Modifier[armor] = _Parse_Percentage(aval);
				aval = strtok(NULL, ",");
			}
		}

#endif
		IsOrganic = (Modifier[ARMOR_MEDIUM] == 0 && Modifier[ARMOR_WOOD] == 0);

		return(true);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// New definitions apply even when the map omits this warhead's section.
	if (ini.Is_Present("ArmorTypes")) AresArmor::Read(*this, nullptr);
#endif
	return(false);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool WarheadTypeClass::SuppressesDeath(TechnoTypeClass const &type) const
{
	return (SuppressVehicleDeath && type.Fetch_RTTI() == RTTI_UNITTYPE) ||
		(SuppressInfantryDeath && type.Fetch_RTTI() == RTTI_INFANTRYTYPE) ||
		SuppressDeaths.ContainsType(type);
}

int WarheadTypeClass::Relative_Damage(ObjectClass const & victim, int damage) const
{
	if (!damage || victim.Strength <= 0) return 0;
	int percent;
	switch (victim.Fetch_RTTI()) {
	case RTTI_BUILDING: percent = RelativePercent.Buildings; break;
	case RTTI_AIRCRAFT: percent = RelativePercent.Aircraft; break;
	case RTTI_INFANTRY: percent = RelativePercent.Infantry; break;
	case RTTI_TERRAIN: percent = RelativePercent.Terrain; break;
	case RTTI_UNIT: {
		auto const *type = victim.Techno_Type_Class();
		percent = type->Organic ? RelativePercent.Infantry :
			type->ConsideredAircraft ? RelativePercent.Aircraft : RelativePercent.Vehicles;
		break;
	}
	default: return 0;
	}
	if (!percent) return 0;
	const int health = percent < 0 ? victim.Strength : victim.Class_Of()->MaxStrength;
	const int amount = static_cast<int>(static_cast<long long>(health) * abs(percent) / 100);
	return damage < 0 ? -amount : amount;
}

bool WarheadTypeClass::Should_Cull(ObjectClass const & victim, TechnoClass const * source) const
{
	if (!Culling || victim.Strength <= 0 || !victim.Is_Techno()) return false;
	const int rank = !source ? 0 : source->Veterancy.Is_Elite() ? 2 : source->Veterancy.Is_Veteran() ? 1 : 0;
	const int chance = CullingChance[rank];
	if (!chance) return false;
	const int threshold = CullingBelowHealth[rank];
	if (threshold > 0) {
		if (100LL * victim.Strength >= static_cast<long long>(threshold) * victim.Class_Of()->MaxStrength) return false;
	} else if (victim.GetHealthStatus() > -threshold) {
		return false;
	}
	return chance == 100 || Scen->RandomNumber(1, 100) <= chance;
}
#endif

// FUNCTION: GAMEMD 0x0075DEC0
void WarheadTypeClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(AffectsAllies); crc(AffectsEnemies); crc((int)AffectsOwner);
	if (UnlimboDetonate) crc(1 | (int(ReturnExact)<<1) | (int(ReturnKeepTarget)<<2) | (int(ReturnKeepSelected)<<3));
	crc(AllowZeroDamage); crc(Malicious); crc(PreventScatter); crc(PreventScatterExplicit); crc(SuppressUnitLost);
	crc(EffectsRequireDamage); crc(EffectsRequireVerses);
	crc(KillDriver); crc(RemoveDriverVeterancy); crc(DriverChance); crc(DriverBelow); crc((int)DriverOwner);
	crc(FlashDuration); crc(SonarDuration); crc(DisableWeaponsDuration);
	crc(EMPDuration); crc(EMPCap);
	crc(CurtainDuration); crc(CurtainCap); crc(CurtainFlash); crc(DieOverride); crc(VoiceOverride);
	crc(SuppressVehicleDeath); crc(SuppressInfantryDeath); SuppressDeaths.CRC(crc);
	crc(Impact.Flash); crc(Impact.Ripple); crc(Impact.Damage); crc(Impact.Bridge);
	crc(Impact.Moves); crc(Impact.Cannon); crc(Impact.Rock); crc(Impact.HasPreAnim);
	crc(Impact.HasBlast); crc(Impact.HasBeam); crc(Impact.HasSecondary); crc(Impact.HasDamage);
	crc(Impact.PreAnim ? int(Impact.PreAnim->HeapID) : -1);
	crc(Impact.Blast ? int(Impact.Blast->HeapID) : -1);
	crc(Impact.Beam ? int(Impact.Beam->HeapID) : -1);
	if (Impact.Secondary) crc(Impact.Secondary->Name());
	crc(HasEMPSparkles); Effect.CRC(crc);
	crc(EMPSparkles ? int(EMPSparkles->HeapID) : -1);
	crc(PermanentControl); crc(TemporalHealthFactor); crc(DeployedDamage);
	crc(TemporalWarpAway ? int(TemporalWarpAway->HeapID) : -1);
	crc(InfDeathAnim ? int(InfDeathAnim->HeapID) : -1);
	crc(DamageAirThreshold); crc(MaxAffect);
#endif
	crc(IsWallDestroyer);
	crc(IsWoodDestroyer);
	crc(IsTiberiumDestroyer);
	crc(IsOrganic);
	crc(IsSparky);
	crc(Sonic);
	crc(IsFire);
	crc(IsConventional);
	crc(IsRocker);
	crc(DirectRocker);
	crc(IsBright);
	crc(CLDisableRed);
	crc(CLDisableGreen);
	crc(CLDisableBlue);
	crc(Deform);
	crc(DeformThreshhold);
	crc(ProneDamage);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(RelativeDamage);
	crc(&RelativePercent, sizeof(RelativePercent));
	crc(Culling);
	crc(CullingBelowHealth, sizeof(CullingBelowHealth));
	crc(CullingChance, sizeof(CullingChance));
#endif
	crc(IsVeinhole);
	crc(ShakeXlo);
	crc(ShakeXhi);
	crc(ShakeYlo);
	crc(ShakeYhi);
	crc(&Locomotor, sizeof(Locomotor));
	for (int armor = ARMOR_FIRST; armor < ARMOR_COUNT; armor++) {
		crc(Modifier[armor]);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(ArmorFlags, sizeof(ArmorFlags));
	crc(CustomVerses.Count());
	for (int i = 0; i < CustomVerses.Count(); ++i) {
		crc(CustomVerses[i].Value);
		crc(static_cast<int>(CustomVerses[i].Flags));
	}
#endif

	crc(ExplosionSet.Count());
	crc(InfantryDeath);
}

// FUNCTION: GAMEMD 0x0075E080
HRESULT STDMETHODCALLTYPE WarheadTypeClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_WarheadTypeClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x0075E0C0
HRESULT STDMETHODCALLTYPE WarheadTypeClass::Load(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ExplosionSet.Clear();
	CustomVerses.Clear();
	SuppressDeaths.Words.Clear();
#endif
	DebrisTypes.Clear();
	DebrisMaximums.Clear();
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) WarheadTypeClass(NoInitClass());

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (FAILED(result = ExplosionSet.Load(stream)) || FAILED(result = DebrisTypes.Load(stream)) ||
			FAILED(result = DebrisMaximums.Load(stream)) || FAILED(result = AresArmor::Load(*this, stream)) ||
			FAILED(result = SuppressDeaths.Words.Load(stream))) return result;
#else
		ExplosionSet.Load(stream);
		DebrisTypes.Load(stream);
		DebrisMaximums.Load(stream);
#endif

		for (int i = 0; i < ExplosionSet.Count(); i++) {
			Swizzle_Pointer(&ExplosionSet[i]);
		}
		for (int j = 0; j < DebrisTypes.Count(); j++) {
			Swizzle_Pointer(&DebrisTypes[j]);
		}
		Swizzle_Pointer(&Particle);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Swizzle_Pointer(&Effect.Animation);
		Swizzle_Pointer(&EMPSparkles);
		Swizzle_Pointer(&TemporalWarpAway);
		Swizzle_Pointer(&InfDeathAnim);
		Swizzle_Pointer(&Impact.PreAnim);
		Swizzle_Pointer(&Impact.Blast);
		Swizzle_Pointer(&Impact.Beam);
		Swizzle_Pointer(&Impact.Secondary);
#endif

		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x0075E2C0
HRESULT STDMETHODCALLTYPE WarheadTypeClass::Save(IStream * stream, BOOL cleardirty)
{
	HRESULT result = BASECLASS::Save(stream, cleardirty);
	if (SUCCEEDED(result)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (FAILED(result = ExplosionSet.Save(stream)) || FAILED(result = DebrisTypes.Save(stream)) ||
			FAILED(result = DebrisMaximums.Save(stream)) || FAILED(result = CustomVerses.Save(stream)) ||
			FAILED(result = SuppressDeaths.Words.Save(stream))) return result;
#else
		ExplosionSet.Save(stream);
		DebrisTypes.Save(stream);
		DebrisMaximums.Save(stream);
#endif

		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x0075E3B0
WarheadTypeClass * WarheadTypeClass::Find_Or_Make(const char * name)
{
	return(TFind_Or_Make<WarheadTypeClass>(name, Warheads));
}

// FUNCTION: GAMEMD 0x0075E440
void WarheadTypeClass::Detach(AbstractClass const * target, bool all)
{
	if (target == (AbstractClass *)Particle) {
		Particle = NULL;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (target == EMPSparkles) EMPSparkles = nullptr;
	if (target == TemporalWarpAway) TemporalWarpAway = nullptr;
	if (target == InfDeathAnim) InfDeathAnim = nullptr;
	if (target == Impact.PreAnim) Impact.PreAnim = nullptr;
	if (target == Impact.Blast) Impact.Blast = nullptr;
	if (target == Impact.Beam) Impact.Beam = nullptr;
	if (target == Impact.Secondary) Impact.Secondary = nullptr;
	if (all && target && SuppressDeaths.Any()) SuppressDeaths.DetachType(*target);
	if (target == Effect.Animation) Effect.Animation = nullptr;
#endif
	ExplosionSet.Delete((AnimTypeClass *)target);
}

// FUNCTION: GAMEMD 0x0075E4A0
WarheadTypeClass * WarheadTypeClass::From_Name(char const * name)
{
	for (int index = 0; index < Warheads.Count(); index++) {
		if (stricmp(Warheads[index]->Name(), name) == 0) {
			return(Warheads[index]);
		}
	}
	return(NULL);
}

// FUNCTION: GAMEMD 0x0075E4F0
int WarheadTypeClass::Fetch_Object_Size(void) const
{
	return(sizeof(*this));
}

// FUNCTION: GAMEMD 0x0075E500
RTTIType WarheadTypeClass::Fetch_RTTI(void) const
{
	return(RTTI_WARHEADTYPE);
}

// SYNTHETIC: GAMEMD 0x0075E510
// ??_GWarheadTypeClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x0075E690
// ??0?$TypeList@PBVVoxelAnimTypeClass@@@@QAE@ABVNoInitClass@@@Z

// TEMPLATE: GAMEMD 0x0075E6A0
// ??0?$TypeList@H@@QAE@ABVNoInitClass@@@Z

// TEMPLATE: GAMEMD 0x0075E6B0
// ??0?$DynamicVectorClass@PBVVoxelAnimTypeClass@@@@QAE@ABV0@@Z

#include <math.h>

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool WarheadTypeClass::Affects_House(HouseClass const* attacker, HouseClass const* victim) const
{
	if (!attacker || !victim) return true;
	if (attacker == victim) return AffectsOwner < 0 ? AffectsAllies : AffectsOwner != 0;
	if (AffectsAllies == AffectsEnemies) return AffectsEnemies;
	return attacker->Is_Ally(victim) ? AffectsAllies : AffectsEnemies;
}

bool WarheadTypeClass::Affects_Air(int height, bool aboveBridge, bool useBridge) const
{
	if (useBridge && aboveBridge && height >= BRIDGE_LEPTON_HEIGHT) height -= BRIDGE_LEPTON_HEIGHT;
	return height > DamageAirThreshold;
}
#endif
