// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#include "rect.h"
#include "geometry.h"
#include "suprtype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "house.h"
#include "super.h"
#include <new>
#endif
#include "_map.h"
#include "_mixfile.h"
#include "building.h"
#include "builtype.h"
#include "cell.h"
#include "findmake.h"
#include "globals.h"
#include "mixfile.h"
#include "mouse.h"
#include "noinit.h"
#include "sun.h"
#include "swizzle.h"
#include "weapon.h"
#include "voc.h"

// SYNTHETIC: GAMEMD 0x006CE360 SYMBOL
// _$E2

#include "filesystem.h"

extern char DAT_00889F64[];

// SYNTHETIC: GAMEMD 0x006CE380 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x006CE3B0 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x006CE3D0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x006CE3F0 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x006CE410 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x006CE430 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x006CE450 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x006CE490 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x006CE4C0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x006CE4F0 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x006CE520 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x006CE530 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x006CE550 SYMBOL
// _$E41

// FUNCTION: GAMEMD 0x006CE570
SuperWeaponType Special_From_Name(char const * name)
{
	static const char * _names[SUPER_COUNT] = {
		"MultiMissile",
		"IronCurtain",
		"LightningStorm",
		"ChronoSphere",
		"ChronoWarp",
		"ParaDrop",
		"AmerParaDrop",
		"PsychicDominator",
		"SpyPlane",
		"GeneticConverter",
		"ForceShield",
		"PsychicReveal",
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		"Firestorm", "GenericWarhead", "SonarPulse", "DropPod", "UnitDelivery",
		"Battery", "EMPulse", "HunterSeeker",
#endif
	};

	for (int i = SUPER_FIRST; i < SUPER_COUNT; i++) {
		if (strcmpi(_names[i], name) == 0) {
			return(SuperWeaponType)(i);
		}
	}
	return(SUPER_NONE);
}

// FUNCTION: GAMEMD 0x006CE5B0
SuperWeaponTypeClass::SuperWeaponTypeClass(char const * ininame) :
	BASECLASS(ininame),
	Weapon(NULL),
	VoxRecharge(VOX_NONE),
	VoxCharging(VOX_NONE),
	VoxImpatient(VOX_NONE),
	VoxSuspend(VOX_NONE),
	RechargeTime(4500),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	SpyPlaneCount(1),
	ActivationSound(-2),
	SWChargeToDrainRatio(0.0),
	SWUnstoppable(false),
#endif
	Type(SUPER_NONE),
	CameoData(NULL),
	Action(ACTION_NONE),
	SpecialSound(-1),
	StartSound(-1),
	AuxBuilding(NULL),
	SidebarImage(),
	UseChargeDrain(false),
	IsPowered(true),
	DisableableFromShell(false),
	FlashSidebarTabFrames(-1),
	AIDefendAgainst(false),
	PreClick(false),
	PostClick(false),
	PreDependent(-1),
	ShowTimer(false),
	IsManualControl(false),
	Range(0),
	LineMultiplier(0)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Icon = {};
#endif
	Create_ID();
	HeapID = (SuperWeaponType)SuperWeaponTypes.Count();
	SuperWeaponTypes.Add(this);
	SidebarImage = IniName;
}

// FUNCTION: GAMEMD 0x006CE700
SuperWeaponTypeClass::SuperWeaponTypeClass(NoInitClass const & x) :
	BASECLASS(x),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	SW(x), Powers(x), Delivery(x),
#endif
	SidebarImage(x),
	CameoData(NULL)
{
}

// FUNCTION: GAMEMD 0x006CE740
SuperWeaponTypeClass::~SuperWeaponTypeClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AresSW::ResetHover();
#endif
	SuperWeaponTypes.Delete(this);
}

// FUNCTION: GAMEMD 0x006CE7C0
HRESULT STDMETHODCALLTYPE SuperWeaponTypeClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_SuperWeaponTypeClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x006CE800
HRESULT STDMETHODCALLTYPE SuperWeaponTypeClass::Load(IStream *stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	SW.Clear(); Powers.Clear(); Delivery.Clear();
#endif
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) SuperWeaponTypeClass(NoInitClass());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Drop saved container addresses before any stream operation can fail.
		new (&SW.Required) TypeList<int>(); new (&SW.Forbidden) TypeList<int>();
		new (&SW.Aux) TypeList<int>(); new (&SW.Negative) TypeList<int>();
		new (&SW.Designators) AresFactories::Mask(); new (&SW.Inhibitors) AresFactories::Mask();
		new (&Powers.Overpower) AresFactories::Mask(); new (&Powers.Online) AresFactories::Mask();
		new (&Powers.Cannons) AresFactories::Mask(); new (&Powers.Launchers) AresFactories::Mask();
		new (&Powers.Sounds) TypeList<int>(); new (&Powers.Clouds) TypeList<int>();
		new (&Powers.Bolts) TypeList<int>(); new (&Powers.Debris) TypeList<int>();
		new (&Delivery.Planes) TypeList<AresDelivery::Plane>();
		new (&Delivery.Payload) AresDrop::Units(); new (&Delivery.Pods) AresDrop::Units();
		new (&Delivery.Delivery) AresDrop::Units(); new (&Delivery.Counts) TypeList<int>();
		if (FAILED(result = SW.Load(stream)) || FAILED(result = Powers.Load(stream)) ||
			FAILED(result = Delivery.Load(stream))) return result;
#endif

		Swizzle_Pointer(&Weapon);
		Swizzle_Pointer(&AuxBuilding);

		char fullname[_MAX_FNAME+_MAX_EXT];
		_makepath(fullname, NULL, NULL, SidebarImage, ".SHP");
		CameoData = (ShapeSet const *)FileSystem::LoadFile(fullname, false);
		if (CameoData == NULL) {
			CameoData = (ShapeSet const *)FileSystem::LoadFile("XXICON.SHP", false);
		}

		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x006CE8D0
HRESULT STDMETHODCALLTYPE SuperWeaponTypeClass::Save(IStream *stream, int cleardirty)
{
	HRESULT result = BASECLASS::Save(stream, cleardirty);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (SUCCEEDED(result) && (FAILED(result = SW.Save(stream)) || FAILED(result = Powers.Save(stream)) ||
		FAILED(result = Delivery.Save(stream)))) return result;
#endif
	if (SUCCEEDED(result)) {
		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x006CE8F0
RTTIType SuperWeaponTypeClass::Fetch_RTTI(void) const
{
	return(RTTI_SUPERWEAPONTYPE);
}

// FUNCTION: GAMEMD 0x006CE900
int SuperWeaponTypeClass::Fetch_Object_Size(void) const
{
	return(sizeof(*this));
}

// FUNCTION: GAMEMD 0x006CE910
void SuperWeaponTypeClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
	crc(HeapID);
	crc(Action);
	crc(VoxRecharge);
	crc(VoxCharging);
	crc(VoxImpatient);
	crc(VoxSuspend);
	crc(IsPowered);
	crc(DisableableFromShell);
	crc(PreClick);
	crc(PostClick);
	crc(PreDependent);
	crc(ShowTimer);
	crc(RechargeTime);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(SpyPlaneCount);
#endif
	crc(Type);
	crc(UseChargeDrain);
	crc(IsManualControl);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(SWChargeToDrainRatio);
	crc(SWUnstoppable);
	SW.CRC(crc); Powers.CRC(crc); Delivery.CRC(crc);
#endif
}

// FUNCTION: GAMEMD 0x006CEA10
int SuperWeaponTypeClass::Fetch_Heap_ID(void) const
{
	return(HeapID);
}

// FUNCTION: GAMEMD 0x006CEA20
bool SuperWeaponTypeClass::Read_INI(CCINIClass & ini)
{
	ini.Reset();
	if (BASECLASS::Read_INI(ini)) {
		Weapon = TGet_Class(ini, IniName, "WeaponType", Weapon);
		Action = ini.Get_ActionType(IniName, "Action", Action);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Icon.Read(ini, IniName, true);
#endif
		IsPowered = ini.Get_Bool(IniName, "IsPowered", IsPowered);
		DisableableFromShell = ini.Get_Bool(IniName, "DisableableFromShell", DisableableFromShell);
		FlashSidebarTabFrames = ini.Get_Int(IniName, "FlashSidebarTabFrames", FlashSidebarTabFrames);
		AIDefendAgainst = ini.Get_Bool(IniName, "AIDefendAgainst", AIDefendAgainst);
		PreClick = ini.Get_Bool(IniName, "PreClick", PreClick);
		PostClick = ini.Get_Bool(IniName, "PostClick", PostClick);
		ShowTimer = ini.Get_Bool(IniName, "ShowTimer", ShowTimer);

		SpecialSound = ini.Get_VocType(IniName, "SpecialSound", (VocType)SpecialSound);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		SpyPlaneCount = ini.Get_Int(IniName, "SpyPlane.Count", SpyPlaneCount);
		if (ini.Is_Present(IniName, "SW.ActivationSound")) {
			ActivationSound = ini.Get_VocType(IniName, "SW.ActivationSound", VOC_NONE);
		}
#endif
		StartSound = ini.Get_VocType(IniName, "StartSound", (VocType)StartSound);

		Range = ini.Get_Float(IniName, "Range", Range);
		LineMultiplier = ini.Get_Int(IniName, "LineMultiplier", LineMultiplier);

		char type_name[40];
		char dependent_name[40];
		ini.Get_String(IniName, "Type", "", type_name, sizeof(type_name));
		if (strlen(type_name) != 0) {
			SuperWeaponType type = Special_From_Name(type_name);
			if (type != SUPER_NONE) Type = type;
		}

		ini.Get_String(IniName, "PreDependent", "", dependent_name, sizeof(dependent_name));
		if (strlen(dependent_name) != 0) {
			SuperWeaponType type = Special_From_Name(dependent_name);
			if (type != SUPER_NONE) PreDependent = type;
		}

		AuxBuilding = TGet_Class(ini, IniName, "AuxBuilding", AuxBuilding);
		UseChargeDrain = ini.Get_Bool(IniName, "UseChargeDrain", UseChargeDrain);
		IsManualControl = ini.Get_Bool(IniName, "ManualControl", IsManualControl);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		SWChargeToDrainRatio = ini.Get_Float(IniName, "SW.ChargeToDrainRatio", SWChargeToDrainRatio);
		SWUnstoppable = ini.Get_Bool(IniName, "SW.Unstoppable", SWUnstoppable);
		if (Type == SUPER_CHRONO_SPHERE) PreClick = true;
		if (Type == SUPER_CHRONO_WARP) PostClick = true;
		if (Action == ACTION_NONE && Type >= SUPER_FIRST && Type < SUPER_COUNT) {
			static constexpr ActionType defaults[SUPER_COUNT] = {
				ACTION_NUKE_BOMB, ACTION_IRON_CURTAIN, ACTION_LIGHTNING_STORM, ACTION_CHRONOSPHERE,
				ACTION_CHRONO_WARP, ACTION_PARA_DROP, ACTION_AMER_PARA_DROP, ACTION_PSYCHIC_DOMINATOR,
				ACTION_SPY_PLANE, ACTION_GENETIC_CONVERTER, ACTION_FORCE_SHIELD, ACTION_PSYCHIC_REVEAL,
				ACTION_NONE, ACTION_NUKE_BOMB, ACTION_PSYCHIC_REVEAL, ACTION_PARA_DROP,
				ACTION_PARA_DROP, ACTION_NONE, ACTION_NUKE_BOMB, ACTION_NONE
			};
			Action = defaults[Type];
		}
		SW.Read(ini, *this);
		Powers.Read(ini, *this);
		Delivery.Read(ini, *this);
		if (Type == SUPER_FIRESTORM || Type == SUPER_BATTERY) {
			Action = ACTION_NONE;
			PreClick = PostClick = IsManualControl = false;
			UseChargeDrain = true;
		}
#endif

		double recharge = ini.Get_Float(IniName, "RechargeTime");
		if (recharge != 0.0) {
			RechargeTime = (float)recharge * 900.0f;
		}

		char sidebar_image[256];
		ini.Get_String(IniName, "SidebarImage", (char *)SidebarImage, sidebar_image, sizeof(sidebar_image));
		SidebarImage = sidebar_image;

		char fullname[_MAX_FNAME+_MAX_EXT];
		_makepath(fullname, NULL, NULL, SidebarImage, ".SHP");
		CameoData = (ShapeSet const *)FileSystem::LoadFile(fullname, false);
		if (CameoData == NULL) {
			CameoData = (ShapeSet const *)FileSystem::LoadFile("XXICON.SHP", false);
		}

		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x006CEE60
SuperWeaponType SuperWeaponTypeClass::From_Name(char const * name)
{
	if (name != NULL) {
		for (int classid = SUPER_FIRST; classid < SuperWeaponTypes.Count(); classid++) {
			if (stricmp(SuperWeaponTypes[classid]->IniName, name) == 0) {
				return(SuperWeaponType)classid;
			}
		}
	}
	return(SUPER_NONE);
}

// FUNCTION: GAMEMD 0x006CEEB0
SuperWeaponTypeClass * SuperWeaponTypeClass::From_Action(ActionType action)
{
	for (int classid = SUPER_FIRST; classid < SuperWeaponTypes.Count(); classid++) {
		if (SuperWeaponTypes[classid]->Action == action) {
			return(SuperWeaponTypes[classid]);
		}
	}
	return(NULL);
}

// FUNCTION: GAMEMD 0x006CEEF0
SuperWeaponTypeClass * SuperWeaponTypeClass::Find_Or_Make(const char * name)
{
	return(TFind_Or_Make<SuperWeaponTypeClass>(name, SuperWeaponTypes));
}

// FUNCTION: GAMEMD 0x006CEF80
ActionType SuperWeaponTypeClass::What_Action(Cell const & cell, ObjectClass * object)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (PlayerPtr && unsigned(HeapID) < unsigned(PlayerPtr->SuperWeapon.Count()))
		return (SW.Shroud || !Map.Is_Shrouded(Coord(cell))) && AresSW::PreviewTarget(*PlayerPtr->SuperWeapon[HeapID], cell) ? Action : ACTION_NO_FORCE_SHIELD;
#endif
	if (Type == 10) {
		if (Is_Target_Building(object)) {
			BuildingClass * building = (object->RTTI == RTTI_BUILDING ? (BuildingClass *)object : NULL);
			if (building->House->Is_Ally(PlayerPtr)) {
				return(Action);
			}
		}
		return((ActionType)0x46);
	}
	return(Action);
}


// SYNTHETIC: GAMEMD 0x006CEFE0
// ??_GSuperWeaponTypeClass@@UAEPAXI@Z

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void SuperWeaponTypeClass::Detach(AbstractClass const *target, bool all)
{
	BASECLASS::Detach(target, all);
	if (!all || !target) return;
	Delivery.Detach(target);
	Powers.Detach(target);
	SW.Designators.DetachType(*target);
	SW.Inhibitors.DetachType(*target);
	switch (target->Fetch_RTTI()) {
		case RTTI_UNITTYPE: case RTTI_INFANTRYTYPE: case RTTI_AIRCRAFTTYPE: case RTTI_BUILDINGTYPE:
			AresSW::ResetHover();
			break;
		default: break;
	}
}
#endif
