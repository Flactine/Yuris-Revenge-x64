// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "airctype.h"
#include "_mixfile.h"
#include "_rules.h"
#include "aircraft.h"
#include "findmake.h"
#include "globals.h"
#include "incdec.h"
#include "mixfile.h"
#include "rules.h"
#include "sun.h"
#include "tracker.h"
#include "animtype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "anim.h"
#include "game/extensions/flight_path.h"
#include "weapon.h"
#include "warhead.h"
#endif
#include "swizzle.h"
#include "ccini.h"
#include "techtype.h"
#include <math.h>

// SYNTHETIC: GAMEMD 0x0041C6A0 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x0041C6D0 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x0041C6F0 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x0041C710 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x0041C730 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x0041C750 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x0041C770 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x0041C7B0 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x0041C7E0 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x0041C810 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x0041C840 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x0041C850 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x0041C870 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x0041C890 SYMBOL
// _$E41

#include "filesystem.h"

void const * AircraftTypeClass::LRotorData = NULL;
void const * AircraftTypeClass::RRotorData = NULL;

// FUNCTION: GAMEMD 0x0041C8B0
AircraftTypeClass::AircraftTypeClass(char const * ininame) :
	BASECLASS(ininame, SPEED_WINGED),
	IsLandable(false),
	IsRotorEquipped(false),
	IsRotorCustom(false),
	IsCarryall(false),
	HeapID(AIRCRAFT_NONE),
	IsFlyBy(false),
	IsFlyBack(false),
	IsAirportBound(false),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ReloadRate(-1.0),
	CarryallSizeLimit(-1), CarryallAllowed(-1), CrashSpin(true), SmokeChanceRed(10), SmokeChanceDead(80), SmokeAnim(nullptr),
	CustomMissile(false), AircraftAnimsRead(false), Missile{},
	MissileWarhead(nullptr), MissileEliteWarhead(nullptr), MissileWeapon(nullptr), MissileEliteWeapon(nullptr),
	MissileTakeOffAnim(nullptr), MissileTrailerAnim(nullptr), MissileTrailerSeparation(3),
#endif
	IsFighter(false)
{
	Create_ID();

	AircraftTypes.Add(this);
	HeapID = AircraftType(AircraftTypes.ID(this));

	Parasiteable = true;
	ConsideredAircraft = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Crashable = true;
#endif
	IsMoveToShroud = false;
	Rotation = 32;
	Trailer = NULL;
	SpawnDelay = 3;
	ImmuneToPsionics = false;
	ImmuneToPsionicWeapons = false;
	ImmuneToPoison = false;
	Organic = false;
	Bunkerable = false;
}

// FUNCTION: GAMEMD 0x0041C9F0
AircraftTypeClass::AircraftTypeClass(NoInitClass const & x) :
	BASECLASS(x)
{
}

// FUNCTION: GAMEMD 0x0041CA20
AircraftTypeClass::~AircraftTypeClass(void)
{
	Detach_This_From_All(this, true);
	AircraftTypes.Delete(this);
}

// FUNCTION: GAMEMD 0x0041CAA0
AircraftType AircraftTypeClass::From_Name(char const * name)
{
	if (name != NULL) {
		for (AircraftType classid = AIRCRAFT_FIRST; classid < AircraftTypes.Count(); classid++) {
			if (stricmp(AircraftTypes[classid]->Name(), name) == 0) {
				return(classid);
			}
		}
	}
	return(AIRCRAFT_NONE);
}

// FUNCTION: GAMEMD 0x0041CAF0
void AircraftTypeClass::One_Time(void)
{
	LRotorData = FileSystem::LoadFile("LROTOR.SHP", false);
	RRotorData = FileSystem::LoadFile("RROTOR.SHP", false);
}

// FUNCTION: GAMEMD 0x0041CB20
ObjectClass * AircraftTypeClass::Create_One_Of(HouseClass * house) const
{
	return(new AircraftClass(this, house));
}

// FUNCTION: GAMEMD 0x0041CB50
bool AircraftTypeClass::CanUseWaypoint(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return GameExtensions::FlightPath::For(this).extended;
#else
	return(false);
#endif
}

// FUNCTION: GAMEMD 0x0041CB60
bool AircraftTypeClass::CanAttackMove(void) const
{
	return(false);
}

// FUNCTION: GAMEMD 0x0041CB70
Cell const * AircraftTypeClass::Occupy_List(bool) const
{
	static Cell const _list[] = {Cell(0,0), REFRESH_EOL};
	return(_list);
}

// SYNTHETIC: GAMEMD 0x0041CBD0 SYMBOL
// _$E76

// FUNCTION: GAMEMD 0x0041CBE0
bool AircraftTypeClass::Create_And_Place(Cell const &, HouseClass *) const
{
	return(false);
}

// FUNCTION: GAMEMD 0x0041CBF0
Point3D AircraftTypeClass::Lepton_Dimensions(void) const
{
	return(Point3D(CELL_LEPTON_W, CELL_LEPTON_H, LEVEL_LEPTON_H * 2));
}

// FUNCTION: GAMEMD 0x0041CC20
bool AircraftTypeClass::Read_INI(CCINIClass & ini)
{
	ini.Reset();
	if (BASECLASS::Read_INI(ini)) {

		IsLandable = ini.Get_Bool(Name(), "Landable", IsLandable);
		IsAirportBound = ini.Get_Bool(Name(), "AirportBound", IsAirportBound);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ReloadRate = ini.Get_Float(Name(), "ReloadRate", ReloadRate);
		Read_Aircraft_Effects(ini);
#endif
		IsFighter = ini.Get_Bool(Name(), "Fighter", IsFighter);
		IsCarryall = ini.Get_Bool(Name(), "Carryall", IsCarryall);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (ini.Is_Present(Name(), "Carryall.Allowed"))
			CarryallAllowed = ini.Get_Bool(Name(), "Carryall.Allowed", true) != 0;
#endif
		IsRotorEquipped = ArtINI.Get_Bool(Graphic_Name(), "Rotors", IsRotorEquipped);
		IsRotorCustom = ArtINI.Get_Bool(Graphic_Name(), "CustomRotor", IsRotorCustom);
		Trailer = TGet_Class(ArtINI, Graphic_Name(), "Trailer", Trailer);
		SpawnDelay = ArtINI.Get_Int(Graphic_Name(), "SpawnDelay", SpawnDelay);
		IsFlyBy = ini.Get_Bool(Name(), "FlyBy", IsFlyBy);
		IsFlyBack = ini.Get_Bool(Name(), "FlyBack", IsFlyBack);
		return(true);
	}
	return(false);
}


#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void AircraftTypeClass::Read_Aircraft_Effects(CCINIClass const &ini)
{
	CarryallSizeLimit = ini.Get_Int(Name(), "Carryall.SizeLimit", CarryallSizeLimit);
	CrashSpin = ini.Get_Bool(Name(), "CrashSpin", CrashSpin);
	SmokeChanceRed = ini.Get_Int(Name(), "Smoke.ChanceRed", SmokeChanceRed);
	SmokeChanceDead = ini.Get_Int(Name(), "Smoke.ChanceDead", SmokeChanceDead);
	if (!AircraftAnimsRead) {
		AircraftAnimsRead = true;
		const auto smoke = AnimTypeClass::From_Name("SGRYSMK1");
		const auto takeoff = AnimTypeClass::From_Name("V3TAKOFF");
		const auto trail = AnimTypeClass::From_Name("V3TRAIL");
		if (smoke != ANIM_NONE) SmokeAnim = AnimTypes[smoke];
		if (takeoff != ANIM_NONE) MissileTakeOffAnim = AnimTypes[takeoff];
		if (trail != ANIM_NONE) MissileTrailerAnim = AnimTypes[trail];
	}
	SmokeAnim = TGet_Class(ini, Name(), "Smoke.Anim", SmokeAnim);
	const char *section = Name();
	CustomMissile = ini.Get_Bool(section, "Missile.Custom", CustomMissile);
	if (CustomMissile) {
		Missile.Type = this;
		Missile.PauseFrames = ini.Get_Int(section, "Missile.PauseFrames", Missile.PauseFrames);
		Missile.TiltFrames = ini.Get_Int(section, "Missile.TiltFrames", Missile.TiltFrames);
		Missile.PitchInitial = ini.Get_Float(section, "Missile.PitchInitial", Missile.PitchInitial);
		Missile.PitchFinal = ini.Get_Float(section, "Missile.PitchFinal", Missile.PitchFinal);
		Missile.TurnRate = ini.Get_Float(section, "Missile.TurnRate", Missile.TurnRate);
		Missile.RaiseRate = ini.Get_Float(section, "Missile.RaiseRate", Missile.RaiseRate);
		Missile.Acceleration = ini.Get_Float(section, "Missile.Acceleration", Missile.Acceleration);
		Missile.Altitude = ini.Get_Int(section, "Missile.Altitude", Missile.Altitude);
		Missile.BodyLength = ini.Get_Int(section, "Missile.BodyLength", Missile.BodyLength);
		Missile.LazyCurve = ini.Get_Bool(section, "Missile.LazyCurve", Missile.LazyCurve);
		Missile.Damage = ini.Get_Int(section, "Missile.Damage", Missile.Damage);
		Missile.EliteDamage = ini.Get_Int(section, "Missile.EliteDamage", Missile.EliteDamage);
		MissileWarhead = TGet_Class(ini, section, "Missile.Warhead", MissileWarhead);
		MissileEliteWarhead = TGet_Class(ini, section, "Missile.EliteWarhead", MissileEliteWarhead);
		MissileWeapon = TGet_Class(ini, section, "Missile.Weapon", MissileWeapon);
		MissileEliteWeapon = TGet_Class(ini, section, "Missile.EliteWeapon", MissileEliteWeapon);
	}

	MissileTakeOffAnim = TGet_Class(ini, section, "Missile.TakeOffAnim", MissileTakeOffAnim);
	MissileTrailerAnim = TGet_Class(ini, section, "Missile.TrailerAnim", MissileTrailerAnim);
	MissileTrailerSeparation = ini.Get_Int(section, "Missile.TrailerSeparation", MissileTrailerSeparation);
}

RocketStruct const * AircraftTypeClass::Rocket_Data() const
{
	if (CustomMissile) return &Missile;
	if (this == Rule->V3Rocket.Type) return &Rule->V3Rocket;
	if (this == Rule->CMisl.Type) return &Rule->CMisl;
	return &Rule->DMisl;
}

void AircraftTypeClass::Missile_Takeoff(Coord const & position) const
{
	if (MissileTakeOffAnim)
		new AnimClass(MissileTakeOffAnim, position, 2, 1, ShapeFlags_Type(0x600), -10, false);
}

void AircraftTypeClass::Detach(AbstractClass const * target, bool all)
{
	BASECLASS::Detach(target, all);
	if (!all) return;
	if (SmokeAnim == target) SmokeAnim = nullptr;
	if (MissileWarhead == target) MissileWarhead = nullptr;
	if (MissileEliteWarhead == target) MissileEliteWarhead = nullptr;
	if (MissileWeapon == target) MissileWeapon = nullptr;
	if (MissileEliteWeapon == target) MissileEliteWeapon = nullptr;
	if (MissileTakeOffAnim == target) MissileTakeOffAnim = nullptr;
	if (MissileTrailerAnim == target) MissileTrailerAnim = nullptr;
}

int AircraftTypeClass::Dock_Reload_Delay() const
{
	// Get_Float parses through a float. Restore that precision after scaling
	// so 0.02 minutes produces 18 ticks, not a truncated 17.9999996.
	const double minutes = ReloadRate >= 0.0 ? ReloadRate : Rule->ReloadRate;
	const double ticks = static_cast<float>(minutes * TICKS_PER_MINUTE);
	if (!(ticks >= 1.0)) return 1;
	return ticks >= INT_MAX ? INT_MAX : static_cast<int>(ticks);
}

#endif
// FUNCTION: GAMEMD 0x0041CDB0
void AircraftTypeClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
	crc(IsRotorEquipped);
	crc(IsRotorCustom);
	crc(IsLandable);
	crc(IsAirportBound);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(ReloadRate);
	crc(CarryallSizeLimit); crc(CarryallAllowed); crc(Crashable); crc(CrashSpin);
	crc(SmokeChanceRed); crc(SmokeChanceDead);
	if (SmokeAnim) crc(SmokeAnim->Name());
	crc(CustomMissile); crc(MissileTrailerSeparation);
	if (CustomMissile) {
		crc(Missile.PauseFrames); crc(Missile.TiltFrames); crc(Missile.PitchInitial); crc(Missile.PitchFinal);
		crc(Missile.TurnRate); crc(Missile.RaiseRate); crc(Missile.Acceleration); crc(Missile.Altitude);
		crc(Missile.Damage); crc(Missile.EliteDamage); crc(Missile.BodyLength); crc(Missile.LazyCurve);
	}
	if (MissileWarhead) crc(MissileWarhead->Name());
	if (MissileEliteWarhead) crc(MissileEliteWarhead->Name());
	if (MissileWeapon) crc(MissileWeapon->Name());
	if (MissileEliteWeapon) crc(MissileEliteWeapon->Name());
	if (MissileTakeOffAnim) crc(MissileTakeOffAnim->Name());
	if (MissileTrailerAnim) crc(MissileTrailerAnim->Name());
#endif
	crc(IsFighter);
	crc(HeapID);
}

// FUNCTION: GAMEMD 0x0041CE20
HRESULT STDMETHODCALLTYPE AircraftTypeClass::Load(IStream * stream)
{
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) AircraftTypeClass(NoInitClass());

		Swizzle_Pointer(&Trailer);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Missile.Type = CustomMissile ? this : nullptr;
		Swizzle_Pointer(&SmokeAnim);
		Swizzle_Pointer(&MissileWarhead);
		Swizzle_Pointer(&MissileEliteWarhead);
		Swizzle_Pointer(&MissileWeapon);
		Swizzle_Pointer(&MissileEliteWeapon);
		Swizzle_Pointer(&MissileTakeOffAnim);
		Swizzle_Pointer(&MissileTrailerAnim);
#endif

		Fetch_Voxel_Image();
		Fetch_Normal_Image();

		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x0041CE90
HRESULT STDMETHODCALLTYPE AircraftTypeClass::Save(IStream *stream, BOOL cleardirty)
{
	HRESULT result = BASECLASS::Save(stream, cleardirty);
	if (SUCCEEDED(result)) {
		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x0041CEB0
HRESULT STDMETHODCALLTYPE AircraftTypeClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_AircraftTypeClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x0041CEF0
AircraftTypeClass * AircraftTypeClass::Find_Or_Make(char const * name)
{
	return(TFind_Or_Make<AircraftTypeClass>(name, AircraftTypes));
}

// FUNCTION: GAMEMD 0x0041CF80
// ObjectTypeClass::Coord_Fixup

// FUNCTION: GAMEMD 0x0041CFA0
// ObjectTypeClass::Get_Image_Data

// FUNCTION: GAMEMD 0x0041CFB0
// AircraftTypeClass::Fetch_RTTI

// FUNCTION: GAMEMD 0x0041CFC0
// AircraftTypeClass::Fetch_Object_Size

// FUNCTION: GAMEMD 0x0041CFD0
// AircraftTypeClass::Fetch_Heap_ID

// SYNTHETIC: GAMEMD 0x0041CFE0
// ??_GAircraftTypeClass@@UAEPAXI@Z
