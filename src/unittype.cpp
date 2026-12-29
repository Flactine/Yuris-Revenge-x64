// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#ifdef YR_UNIT_GLB
#include "game/glb/render.h"
#endif
#include "unittype.h"
#include "geometry.h"
#include "_map.h"
#include "_mixfile.h"
#include "_palette.h"
#include "_rules.h"
#include "bsurface.h"
#include "convert.h"
#include "face.h"
#include "findmake.h"
#include "globals.h"
#include "inline.h"
#include "mixfile.h"
#include "mouse.h"
#include "rules.h"
#include "sun.h"
#include "tracker.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "swizzle.h"
#include "game/extensions/yrpp_drive_rules.hpp"
#include "shapeset.h"
#endif
#include "unit.h"
#include "ccini.h"
#include "color.hh"

#include <cstdio>
#include <cstring>
#include <stdlib.h>

ConvertClass * EightBitDrawer;

// SYNTHETIC: GAMEMD 0x00746EC0 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x00746EE0 SYMBOL
// _$E16
// SYNTHETIC: GAMEMD 0x00746F10 SYMBOL
// _$E19
// SYNTHETIC: GAMEMD 0x00746F30 SYMBOL
// _$E22
// SYNTHETIC: GAMEMD 0x00746F50 SYMBOL
// _$E25
// SYNTHETIC: GAMEMD 0x00746F70 SYMBOL
// _$E28
// SYNTHETIC: GAMEMD 0x00746F90 SYMBOL
// _$E31
// SYNTHETIC: GAMEMD 0x00746FB0 SYMBOL
// _$E34
// SYNTHETIC: GAMEMD 0x00746FF0 SYMBOL
// _$E37
// SYNTHETIC: GAMEMD 0x00747020 SYMBOL
// _$E40
// SYNTHETIC: GAMEMD 0x00747050 SYMBOL
// _$E43
// SYNTHETIC: GAMEMD 0x00747080 SYMBOL
// _$E46
// SYNTHETIC: GAMEMD 0x00747090 SYMBOL
// _$E49

#include "filesystem.h"

// SYNTHETIC: GAMEMD 0x007470B0 SYMBOL
// _$E52

// FUNCTION: GAMEMD 0x007470D0
UnitTypeClass::UnitTypeClass(char const * ininame) :
	BASECLASS(ininame, SPEED_NONE),
	MovementRestrictedTo((LandType)-1),
	HalfDamageSmokeLocation(0, 0, 0),
	Passive(false),
	CrateGoodie(false),
	Harvester(false),
	Weeder(false),
	IsFireAnim(false),
	HasTurret(false),
	DeployToFire(false),
	IsSimpleDeployer(false),
	IsTilter(true),
	UseTurretShadow(false),
	TooBigToFitUnderBridge(false),
	CanBeach(false),
	SmallVisceroid(false),
	LargeVisceroid(false),
	CarriesCrate(false),
	NonVehicle(false),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	CarryallAllowed(-1),
#endif
	StandingFrames(0),
	DeathFrames(0),
	DeathFrameRate(1),
	StartStandFrame(-1),
	StartWalkFrame(-1),
	StartFiringFrame(-1),
	StartDeathFrame(-1),
	MaxDeathCounter(-1),
	Facings(8),
	WalkFrames(12),
	FiringFrames(0),
	HeapID((UnitType)-1),
	AltImage(NULL)
{
	Create_ID();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// An unset vehicle deploy slot tries Primary first. An explicit 1
	// must continue to select Secondary even when Primary could fire.
	DeployFireWeapon = -1;
	WaterImage = nullptr;
	DriveRules={};
#endif
	Rotation = 32;
	UnitTypes.Add(this);
	HeapID = (UnitType)UnitTypes.ID(this);
	for (int i = 0; i < 2; i++) FiringSyncFrame[i] = -1;
	for (int j = 0; j < 4; j++) BurstDelay[j] = -1;
	ImmuneToPsionics = false;
	ImmuneToPsionicWeapons = false;
	ImmuneToPoison = false;
	Parasiteable = true;
	Organic = false;
	ConsideredAircraft = false;
	Bunkerable = true;
}

// FUNCTION: GAMEMD 0x007472C0
UnitTypeClass::UnitTypeClass(NoInitClass const & x) :
	BASECLASS(x),
	AltImageFile(x)
{
}

// FUNCTION: GAMEMD 0x007472F0
UnitTypeClass::~UnitTypeClass(void)
{
	Detach_This_From_All(this, true);
	UnitTypes.Delete(this);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void UnitTypeClass::Detach(AbstractClass const *target, bool all)
{
	BASECLASS::Detach(target, all);
	if (all && target == WaterImage) WaterImage = nullptr;
}

UnitTypeClass * UnitTypeClass::Water_Art(LandType land, bool bridge) const
{
	// Types can reference later entries in VehicleTypes. Check the final art
	// format and loaded assets here, without following another WaterImage.
	auto* art = WaterImage;
	if (bridge || land != LAND_WATER || !art || art->IsVoxel != IsVoxel) return nullptr;
#ifdef YR_UNIT_GLB
	if (YR::Glb::Find(art)) return art;
#endif
	if (IsVoxel)
		return art->Voxel.VoxLib && art->Voxel.MotLib && art->Voxel.MotLib->Get_Frame_Count() > 0 ? art : nullptr;
	auto* shape = static_cast<const ShapeSet*>(art->Get_Image_Data());
	return shape && shape->Get_Count() > 0 ? art : nullptr;
}
#endif

// FUNCTION: GAMEMD 0x00747370
UnitType UnitTypeClass::From_Name(char const * name)
{
	if (name != NULL) {
		for (int classid = 0; classid < UnitTypes.Count(); classid++) {
			if (stricmp(UnitTypes[classid]->Name(), name) == 0) {
				return(UnitType(classid));
			}
		}
	}
	return(UNIT_NONE);
}

// FUNCTION: GAMEMD 0x007473C0
bool UnitTypeClass::CanUseWaypoint(void) const
{
	return(BASECLASS::CanUseWaypoint());
}

// FUNCTION: GAMEMD 0x007473D0
bool UnitTypeClass::CanAttackMove(void) const
{
	return(BASECLASS::CanAttackMove());
}

// FUNCTION: GAMEMD 0x007473E0
void UnitTypeClass::One_Time(void)
{
	if (EightBitSurface == NULL) {
		EightBitSurface = new BSurface(256, 256, 1);
		EightBitSurface->Fill(0);
	}
	if (EightBitDrawer == NULL) {
		EightBitDrawer = new ConvertClass(GamePalette, GamePalette, *EightBitSurface, 1, false);
	}
	SmallVisceroidShapes = FileSystem::LoadFile("VISC_SML.SHP", false);
	LargeVisceroidShapes = FileSystem::LoadFile("VISC_LRG.SHP", false);
}

// FUNCTION: GAMEMD 0x007474B0
bool UnitTypeClass::Create_And_Place(Cell const & cell, HouseClass * house) const
{
	UnitClass * unit = new UnitClass(this, house);
	if (unit != NULL) {
		DirType dir = Random_Dir(DIR_N, DIR_MAX);
		return(unit->Unlimbo(cell, dir.As_Dir256()));
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00747560
ObjectClass * UnitTypeClass::Create_One_Of(HouseClass * house) const
{
	return(new UnitClass(this, house));
}

// FUNCTION: GAMEMD 0x00747590
Point3D UnitTypeClass::Pixel_Dimensions(void) const
{
	int width = MaxSize - (MaxSize / 4);
	width = min(width, 60);
	int height = MaxSize - (MaxSize / 4);
	height = min(height, 60);
	return(Point3D(width, width, height));
}

// FUNCTION: GAMEMD 0x007475D0
Point3D UnitTypeClass::Lepton_Dimensions(void) const
{
	return(Point3D(CELL_LEPTON_W, CELL_LEPTON_H, LEVEL_LEPTON_H * 2));
}

// FUNCTION: GAMEMD 0x00747600
TPoint2D<int> UnitTypeClass::Turret_Adjust(Dir256 dir, TPoint2D<int> const & xy) const
{
	return(xy);
}

// FUNCTION: GAMEMD 0x00747620
bool UnitTypeClass::Read_INI(CCINIClass & ini)
{
	ini.Reset();
	if (BASECLASS::Read_INI(ini)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// The locomotor GUID normalizes to Drive. Keep the original choice and
		// layer only this INI, including in network games with no extension DLL.
		const YR_SidebarConfigV2 input{"",&ini,[](void* source,uint32_t layer,const char* section,
		    const char* key,char* buffer,uint32_t size)->int32_t {
			return layer==YR_INI_RULES ? static_cast<CCINIClass*>(source)->Get_String(
				section,key,"",buffer,int(size)) : 0;
		},nullptr};
		static_cast<YR_DrivePlanV1&>(DriveRules)=YRpp::Drive::Parameters(input,Name(),DriveRules);
		DriveRules.dynamics=YRpp::Drive::Dynamics(input,Name(),DriveRules.dynamics);
		if (ini.Is_Present(Name(), "WaterImage")) {
			char name[128];
			ini.Get_String(Name(), "WaterImage", "", name, sizeof name);
			// Resolve only declared types. Find_Or_Make would create a phantom
			// vehicle on a typo. From_Name runs once per explicit INI override.
			const auto id = *name ? From_Name(name) : UNIT_NONE;
			WaterImage = id == UNIT_NONE || UnitTypes[id] == this ? nullptr : UnitTypes[id];
		}
#endif
		CrateGoodie = ini.Get_Bool(Name(), "CrateGoodie", CrateGoodie);
		DeployToFire = ini.Get_Bool(Name(), "DeployToFire", DeployToFire);
		IsSimpleDeployer = ini.Get_Bool(Name(), "IsSimpleDeployer", IsSimpleDeployer);
		Harvester = ini.Get_Bool(Name(), "Harvester", Harvester);
		Weeder = ini.Get_Bool(Name(), "Weeder", Weeder);

		if (Speed == (SpeedType)-1) {
			Speed = IsCrusher ? (SpeedType)1 : (SpeedType)2;
		}

		Speed = ini.Get_SpeedType(Name(), "SpeedType", Speed);

		IsTilter = ini.Get_Bool(Name(), "IsTilter", IsTilter);
		CarriesCrate = ini.Get_Bool(Name(), "CarriesCrate", CarriesCrate);
		HasTurret = !IsTurretEquipped;
		TooBigToFitUnderBridge = ini.Get_Bool(Name(), "TooBigToFitUnderBridge", TooBigToFitUnderBridge);

		HalfDamageSmokeLocation = ini.Get_Point(Name(), "HalfDamageSmokeLocation", HalfDamageSmokeLocation);

		InitialMission = (MissionType)15;
		if (Harvester || Weeder) {
			InitialMission = (MissionType)10;
		}

		UseTurretShadow = ArtINI.Get_Bool(Graphic_Name(), "UseTurretShadow", UseTurretShadow);
		WalkFrames = ArtINI.Get_Int(Graphic_Name(), "WalkFrames", WalkFrames);
		FiringFrames = ArtINI.Get_Int(Graphic_Name(), "FiringFrames", FiringFrames);
		Passive = ini.Get_Bool(Name(), "Passive", Passive);
		MovementRestrictedTo = ini.Get_LandType(Name(), "MovementRestrictedTo", MovementRestrictedTo);
		CanBeach = ini.Get_Bool(Name(), "CanBeach", CanBeach);
		SmallVisceroid = ini.Get_Bool(Name(), "SmallVisceroid", SmallVisceroid);
		LargeVisceroid = ini.Get_Bool(Name(), "LargeVisceroid", LargeVisceroid);
		NonVehicle = ini.Get_Bool(Name(), "NonVehicle", NonVehicle);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (ini.Is_Present(Name(), "Carryall.Allowed")) CarryallAllowed = ini.Get_Bool(Name(), "Carryall.Allowed", Can_Be_Lifted(-1, false));
#endif

		if (FiringFrames > 0) {
			StandingFrames = 1;
		}

		StandingFrames = ArtINI.Get_Int(Graphic_Name(), "StandingFrames", StandingFrames);
		DeathFrames = ArtINI.Get_Int(Graphic_Name(), "DeathFrames", DeathFrames);
		DeathFrameRate = ArtINI.Get_Int(Graphic_Name(), "DeathFrameRate", DeathFrameRate);

		if (DeathFrameRate < 1) {
			DeathFrameRate = 1;
		}

		if (!FiringFrames && !IsTurretEquipped) {
			Facings = 1;
		}

		Facings = ArtINI.Get_Int(Graphic_Name(), "Facings", Facings);

		if (StartWalkFrame == -1) {
			StartWalkFrame = 0;
		}

		if (StartStandFrame == -1) {
			StartStandFrame = StandingFrames == 0 ? StartWalkFrame : Facings * WalkFrames;
		}

		if (StartFiringFrame == -1) {
			StartFiringFrame = FiringFrames == 0 ? StartStandFrame : Facings * (StandingFrames + WalkFrames);
		}

		if (StartDeathFrame == -1) {
			StartDeathFrame = DeathFrames == 0 ? -1 : Facings * (FiringFrames + WalkFrames + 1);
			MaxDeathCounter = StartDeathFrame + DeathFrames;
		}

		StartStandFrame = ArtINI.Get_Int(Graphic_Name(), "StartStandFrame", StartStandFrame);
		StartWalkFrame = ArtINI.Get_Int(Graphic_Name(), "StartWalkFrame", StartWalkFrame);
		StartFiringFrame = ArtINI.Get_Int(Graphic_Name(), "StartFiringFrame", StartFiringFrame);
		StartDeathFrame = ArtINI.Get_Int(Graphic_Name(), "StartDeathFrame", StartDeathFrame);
		MaxDeathCounter = ArtINI.Get_Int(Graphic_Name(), "MaxDeathCounter", MaxDeathCounter);

		for (int i = 0; i < 2; i++) {
			char buffer[20];
			sprintf(buffer, "FiringSyncFrame%d", i);
			FiringSyncFrame[i] = ArtINI.Get_Int(Graphic_Name(), buffer, FiringSyncFrame[i]);
		}

		for (int j = 0; j < 4; j++) {
			char buffer[20];
			sprintf(buffer, "BurstDelay%d", j);
			BurstDelay[j] = ini.Get_Int(Name(), buffer, BurstDelay[j]);
		}

		char defvalue[25];
		strcpy(defvalue, AltImageFile);
		ini.Get_String(Name(), "AltImage", defvalue, AltImageFile, sizeof(AltImageFile));

		char filename[260];
		_makepath(filename, NULL, NULL, AltImageFile, ".SHP");
		AltImage = FileSystem::LoadFile(filename, false);

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		if (*this == "FV") {
			int index = ini.Get_Int(Name(), "NormalTurretIndex", 0);
			Set_Turret_Weapon(index, ini.Get_Int(Name(), "NormalTurretWeapon", -1));
			index = ini.Get_Int(Name(), "RepairTurretIndex", 1);
			Set_Turret_Weapon(index, ini.Get_Int(Name(), "RepairTurretWeapon", -1));
			index = ini.Get_Int(Name(), "MachineGunTurretIndex", 2);
			Set_Turret_Weapon(index, ini.Get_Int(Name(), "MachineGunTurretWeapon", -1));
			index = ini.Get_Int(Name(), "FlakTurretIndex", 3);
			Set_Turret_Weapon(index, ini.Get_Int(Name(), "FlakTurretWeapon", -1));
			index = ini.Get_Int(Name(), "PistolTurretIndex", 0);
			Set_Turret_Weapon(index, ini.Get_Int(Name(), "PistolTurretWeapon", -1));
			index = ini.Get_Int(Name(), "SniperTurretIndex", 0);
			Set_Turret_Weapon(index, ini.Get_Int(Name(), "SniperTurretWeapon", -1));
			index = ini.Get_Int(Name(), "ShockTurretIndex", 0);
			Set_Turret_Weapon(index, ini.Get_Int(Name(), "ShockTurretWeapon", -1));
			index = ini.Get_Int(Name(), "ExplodeTurretIndex", 0);
			Set_Turret_Weapon(index, ini.Get_Int(Name(), "ExplodeTurretWeapon", -1));
			index = ini.Get_Int(Name(), "BrainBlastTurretIndex", 0);
			Set_Turret_Weapon(index, ini.Get_Int(Name(), "BrainBlastTurretWeapon", -1));
			index = ini.Get_Int(Name(), "RadCannonTurretIndex", 0);
			Set_Turret_Weapon(index, ini.Get_Int(Name(), "RadCannonTurretWeapon", -1));
			index = ini.Get_Int(Name(), "ChronoTurretIndex", 0);
			Set_Turret_Weapon(index, ini.Get_Int(Name(), "ChronoTurretWeapon", -1));
			index = ini.Get_Int(Name(), "TerroristExplodeTurretIndex", 0);
			Set_Turret_Weapon(index, ini.Get_Int(Name(), "TerroristExplodeTurretWeapon", -1));
			index = ini.Get_Int(Name(), "CowTurretIndex", 0);
			Set_Turret_Weapon(index, ini.Get_Int(Name(), "CowTurretWeapon", -1));
			index = ini.Get_Int(Name(), "InitiateTurretIndex", 0);
			Set_Turret_Weapon(index, ini.Get_Int(Name(), "InitiateTurretWeapon", -1));
			index = ini.Get_Int(Name(), "VirusTurretIndex", 0);
			Set_Turret_Weapon(index, ini.Get_Int(Name(), "VirusTurretWeapon", -1));
			index = ini.Get_Int(Name(), "YuriPrimeTurretIndex", 0);
			Set_Turret_Weapon(index, ini.Get_Int(Name(), "YuriPrimeTurretWeapon", -1));
			index = ini.Get_Int(Name(), "GuardianTurretIndex", 0);
			Set_Turret_Weapon(index, ini.Get_Int(Name(), "GuardianTurretWeapon", -1));
		}
#endif
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00747EB0
Coord const UnitTypeClass::Coord_Fixup(Coord const & coord) const
{
	Coord fix = coord;
	if (fix.Z < Map.Get_Height_GL(fix)) {
		fix.Z = Map.Get_Height_GL(fix);
	}
	return(fix);
}

// FUNCTION: GAMEMD 0x00747F20
int UnitTypeClass::Repair_Step(void) const
{
	return(Rule->RepairStep);
}

// FUNCTION: GAMEMD 0x00747F30
HRESULT STDMETHODCALLTYPE UnitTypeClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_UnitTypeClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x00747F70
void UnitTypeClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
	crc(MovementRestrictedTo);
	crc(Passive);
	crc(CrateGoodie);
	crc(Harvester);
	crc(Weeder);
	crc(IsFireAnim);
	crc(HasTurret);
	crc(IsTilter);
	crc(IsSimpleDeployer);
	crc(UseTurretShadow);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(int(CarryallAllowed));
	if (DriveRules.enabled) {
		crc(&static_cast<const YR_DrivePlanV1&>(DriveRules),sizeof(YR_DrivePlanV1));
		if (DriveRules.dynamics.enabled) crc(&DriveRules.dynamics,sizeof(DriveRules.dynamics));
	}
#endif
}

// FUNCTION: GAMEMD 0x00748010
HRESULT STDMETHODCALLTYPE UnitTypeClass::Load(IStream * stream)
{
	HRESULT result = BASECLASS::Load(stream);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (FAILED(result)) WaterImage = nullptr;
#endif
	if (SUCCEEDED(result)) {
		new (this) UnitTypeClass(NoInitClass());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if ((DriveRules.struct_size || DriveRules.enabled || DriveRules.dynamics.struct_size || DriveRules.dynamics.enabled) &&
			(!YRpp::Drive::Valid(DriveRules) || !YRpp::Drive::Valid(DriveRules.dynamics))) {
			WaterImage=nullptr;
			return Swizzler.Fail(STG_E_INVALIDHEADER);
		}
		Swizzle_Pointer(&WaterImage);
#endif

		Fetch_Voxel_Image();
		Fetch_Normal_Image();

		if (AltImage != NULL) {
			char filename[260];
			_makepath(filename, NULL, NULL, AltImageFile, ".SHP");
			AltImage = FileSystem::LoadFile(filename, false);
		}

		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x007480B0
HRESULT STDMETHODCALLTYPE UnitTypeClass::Save(IStream *stream, int cleardirty)
{
	HRESULT result = BASECLASS::Save(stream, cleardirty);
	if (SUCCEEDED(result)) {
		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x007480D0
UnitTypeClass * UnitTypeClass::Find_Or_Make(char const * name)
{
	return(TFind_Or_Make<UnitTypeClass>(name, UnitTypes));
}

// FUNCTION: GAMEMD 0x00748160
int UnitTypeClass::Fetch_Object_Size(void) const
{
	return(sizeof(UnitTypeClass));
}

// FUNCTION: GAMEMD 0x00748170
// UnitTypeClass::Fetch_RTTI

// FUNCTION: GAMEMD 0x00748180
// UnitTypeClass::Fetch_Heap_ID

// SYNTHETIC: GAMEMD 0x00748190
// ??_GUnitTypeClass@@UAEPAXI@Z

void const * UnitTypeClass::LargeVisceroidShapes = NULL;

void const * UnitTypeClass::SmallVisceroidShapes = NULL;
