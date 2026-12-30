// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#include "rect.h"
#include "globals.h"
#include "geometry.h"
#include "houstype.h"
#include "ccini.h"
#include "crc.h"
#include "findmake.h"
#include "side.h"
#include "sun.h"
#include "swizzle.h"
#include "tracker.h"
#include "vector.h"
#include <cmath>

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "builtype.h"
#include "scenario.h"
#include <algorithm>
#endif
#include "airctype.h"
#include "infatype.h"
#include "unittype.h"

// SYNTHETIC: GAMEMD 0x005111E0 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x00511200 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x00511230 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x00511250 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x00511270 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x00511290 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x005112B0 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x005112D0 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x00511310 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x00511340 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x00511370 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x005113A0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x005113B0 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x005113D0 SYMBOL
// _$E41

// FUNCTION: GAMEMD 0x005113F0
HouseTypeClass::HouseTypeClass(char const * ininame) :
	BASECLASS(ininame),
	HeapID(HOUSE_NONE),
	House(HOUSE_NONE),
	Side(SIDE_NONE),
	Scheme(0),
	FirepowerBias(1.0),
	GroundspeedBias(1.0),
	AirspeedBias(1.0),
	ArmorBias(1.0),
	ROFBias(1.0),
	CostBias(1.0),
	BuildSpeedBias(1.0),
	ArmorInfantryMult(1.0f),
	ArmorUnitsMult(1.0f),
	ArmorAircraftMult(1.0f),
	ArmorBuildingsMult(1.0f),
	ArmorDefensesMult(1.0f),
	CostInfantryMult(1.0f),
	CostUnitsMult(1.0f),
	CostAircraftMult(1.0f),
	CostBuildingsMult(1.0f),
	CostDefensesMult(1.0f),
	SpeedInfantryMult(1.0f),
	SpeedUnitsMult(1.0f),
	SpeedAircraftMult(1.0f),
	BuildtimeInfantryMult(1.0f),
	BuildtimeUnitsMult(1.0f),
	BuildtimeAircraftMult(1.0f),
	BuildtimeBuildingsMult(1.0f),
	BuildtimeDefensesMult(1.0f),
	IncomeMult(1.0f),
	Prefix('A'),
	IsMultiplay(false),
	IsMultiplayPassive(false),
	IsWallOwner(true),
	IsSmartAI(false)
{
	Create_ID();
	Suffix[0] = '\0';
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	HasPowerPlants = false;
	HasStartingUnits = StartWithConstructionYard = false;
	ListIndex = 100;
	RandomWeight = 1;
	AIRandomWeight = -1;
	GivesBounty = true;
	CanBeDriven = -1;
	Degrades = -1;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	UI = {};
#endif
	MenuStatus[0] = FlagFile[0] = 0;
	Drop.Aircraft = nullptr;
	Drop.Animation = nullptr;
#endif
	HouseTypes.Add(this);
	House = (HousesType)HouseTypes.ID(this);
	HeapID = (HousesType)HouseTypes.ID(this);
}

// FUNCTION: GAMEMD 0x00511650
HouseTypeClass::HouseTypeClass(NoInitClass const & x) :
	BASECLASS(x),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ParentCountry(x)
#else
	ParentCountry(x),
	VeteranInfantry(x),
	VeteranUnits(x),
	VeteranAircraft(x)
#endif
{
}

// FUNCTION: GAMEMD 0x005116A0
HouseTypeClass::~HouseTypeClass(void)
{
	Detach_This_From_All(this, true);
	HouseTypes.Delete(this);
}

// FUNCTION: GAMEMD 0x005117D0
HousesType HouseTypeClass::From_Name(char const * name)
{
	if (stricmp(name, "<random>") == 0) {
		return((HousesType)-2);
	}
	if (name != NULL) {
		for (int house = HOUSE_FIRST; house < HouseTypes.Count(); house++) {
			HouseTypeClass *ptr = HouseTypes[house];
			if (stricmp(ptr->Full_Name(), name) == 0 || stricmp(ptr->Name(), name) == 0) {
				return(ptr->House);
			}
		}
	}
	return(HOUSE_NONE);
}

// FUNCTION: GAMEMD 0x00511850
bool HouseTypeClass::Read_INI(CCINIClass & ini)
{
	ini.Reset();

	if (BASECLASS::Read_INI(ini)) {
		char buffer[32];
		ini.Get_String(Name(), "Suffix", "", buffer, sizeof(Suffix));
		if (strlen(buffer) != 0) {
			strcpy(Suffix, buffer);
		}

		ini.Get_String(Name(), "ParentCountry", Name(), buffer, sizeof(ParentCountry));
		ParentCountry = CountryName(buffer);

		Scheme = ini.Get_Scheme_Index(Name(), "Color", Scheme);

		char prefix[2];
		buffer[0] = Prefix;
		buffer[1] = '\0';
		ini.Get_String(Name(), "Prefix", buffer, prefix, sizeof(prefix));
		Prefix = prefix[0];

		FirepowerBias = ini.Get_Float(Name(), "Firepower", FirepowerBias);
		GroundspeedBias = ini.Get_Float(Name(), "Groundspeed", GroundspeedBias);
		AirspeedBias = ini.Get_Float(Name(), "Airspeed", AirspeedBias);
		ArmorBias = ini.Get_Float(Name(), "Armor", ArmorBias);
		ROFBias = ini.Get_Float(Name(), "ROF", ROFBias);
		CostBias = ini.Get_Float(Name(), "Cost", CostBias);
		BuildSpeedBias = ini.Get_Float(Name(), "BuildTime", BuildSpeedBias);

		IsMultiplay = ini.Get_Bool(Name(), "Multiplay", IsMultiplay);
		IsMultiplayPassive = ini.Get_Bool(Name(), "MultiplayPassive", IsMultiplayPassive);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (ini.Is_Present(Name(), "Degrades")) Degrades = ini.Get_Bool(Name(), "Degrades", !IsMultiplayPassive);
		if (ini.Is_Present(Name(), "CanBeDriven"))
			CanBeDriven = ini.Get_Bool(Name(), "CanBeDriven", IsMultiplayPassive);
#endif
		IsWallOwner = ini.Get_Bool(Name(), "WallOwner", IsWallOwner);
		IsSmartAI = ini.Get_Bool(Name(), "SmartAI", IsSmartAI);

		ArmorInfantryMult = ini.Get_Float(Name(), "ArmorInfantryMult", ArmorInfantryMult);
		ArmorUnitsMult = ini.Get_Float(Name(), "ArmorUnitsMult", ArmorUnitsMult);
		ArmorAircraftMult = ini.Get_Float(Name(), "ArmorAircraftMult", ArmorAircraftMult);
		ArmorBuildingsMult = ini.Get_Float(Name(), "ArmorBuildingsMult", ArmorBuildingsMult);
		ArmorDefensesMult = ini.Get_Float(Name(), "ArmorDefensesMult", ArmorDefensesMult);
		CostInfantryMult = ini.Get_Float(Name(), "CostInfantryMult", CostInfantryMult);
		CostUnitsMult = ini.Get_Float(Name(), "CostUnitsMult", CostUnitsMult);
		CostAircraftMult = ini.Get_Float(Name(), "CostAircraftMult", CostAircraftMult);
		CostBuildingsMult = ini.Get_Float(Name(), "CostBuildingsMult", CostBuildingsMult);
		CostDefensesMult = ini.Get_Float(Name(), "CostDefensesMult", CostDefensesMult);
		SpeedInfantryMult = ini.Get_Float(Name(), "SpeedInfantryMult", SpeedInfantryMult);
		SpeedUnitsMult = ini.Get_Float(Name(), "SpeedUnitsMult", SpeedUnitsMult);
		SpeedAircraftMult = ini.Get_Float(Name(), "SpeedAircraftMult", SpeedAircraftMult);
		BuildtimeInfantryMult = ini.Get_Float(Name(), "BuildTimeInfantryMult", BuildtimeInfantryMult);
		BuildtimeUnitsMult = ini.Get_Float(Name(), "BuildTimeUnitsMult", BuildtimeUnitsMult);
		BuildtimeAircraftMult = ini.Get_Float(Name(), "BuildTimeAircraftMult", BuildtimeAircraftMult);
		BuildtimeBuildingsMult = ini.Get_Float(Name(), "BuildTimeBuildingsMult", BuildtimeBuildingsMult);
		BuildtimeDefensesMult = ini.Get_Float(Name(), "BuildTimeDefensesMult", BuildtimeDefensesMult);
		IncomeMult = ini.Get_Float(Name(), "IncomeMult", IncomeMult);

		VeteranInfantry = TGet_TypeList<InfantryTypeClass>(ini, Name(), "VeteranInfantry", VeteranInfantry);
		VeteranUnits = TGet_TypeList<UnitTypeClass>(ini, Name(), "VeteranUnits", VeteranUnits);
		VeteranAircraft = TGet_TypeList<AircraftTypeClass>(ini, Name(), "VeteranAircraft", VeteranAircraft);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Drop.Read(ini, Name());
		ListIndex = ini.Get_Int(Name(), "ListIndex", ListIndex);
		RandomWeight = ini.Get_Int(Name(), "RandomSelectionWeight", RandomWeight);
		AIRandomWeight = ini.Get_Int(Name(), "AIRandomSelectionWeight", AIRandomWeight);
		GivesBounty = ini.Get_Bool(Name(), "GivesBounty", GivesBounty);
		if (ini.Is_Present(Name(), "MenuText.Status"))
			ini.Get_String(Name(), "MenuText.Status", "", MenuStatus, sizeof(MenuStatus));
		if (ini.Is_Present(Name(), "File.Flag"))
			ini.Get_String(Name(), "File.Flag", "", FlagFile, sizeof(FlagFile));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		UI.Read(ini, Name());
#endif
		StartWithConstructionYard = ini.Get_Bool(Name(), "StartInMultiplayer.WithConst", StartWithConstructionYard);
		if (ini.Is_Present(Name(), "StartInMultiplayer.Types")) {
			AresDrop::ReadUnits(ini, Name(), "StartInMultiplayer.Types", StartingUnits);
			HasStartingUnits = true;
		}
		if (ini.Is_Present(Name(), "AI.PowerPlants")) {
			SideClass::Read_Buildings(ini, Name(), "AI.PowerPlants", PowerPlants);
			HasPowerPlants = true;
		}
		if (ini.Is_Present(Name(), "VeteranBuildings")) {
			TypeList<BuildingTypeClass const *> entries;
			SideClass::Read_Buildings(ini, Name(), "VeteranBuildings", entries);
			VeteranBuildingBits.Clear();
			if (entries.Count()) {
				VeteranBuildingBits.Resize((BuildingTypes.Count() + 31) / 32);
				for (int i = 0; i < entries.Count(); ++i) {
					const int id = entries[i]->HeapID;
					if (id < 0 || id >= BuildingTypes.Count()) continue;
					while (VeteranBuildingBits.Count() <= id / 32) {
						if (!VeteranBuildingBits.Add(0u)) return false;
					}
					VeteranBuildingBits[id / 32] |= 1u << (id & 31);
				}
			}
		}
#endif

		SideType oldside = Side;
		Side = ini.Get_Side(Name(), "Side", Side);

		if (Side != oldside) {
			if (oldside != SIDE_NONE) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				Sides[oldside]->Houses.Delete(static_cast<int>(House));
#else
				Sides[oldside]->Houses.Delete_Index((int &)House);
#endif
			}
			if (Side != SIDE_NONE) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				Sides[Side]->Houses.Add(static_cast<int>(House));
#else
				Sides[Side]->Houses.Add((int &)House);
#endif
			}
		}
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00512170
void HouseTypeClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
	crc(House);
	crc(Side);
	crc(Scheme);
	crc(FirepowerBias);
	crc(GroundspeedBias);
	crc(AirspeedBias);
	crc(ArmorBias);
	crc(ROFBias);
	crc(CostBias);
	crc(BuildSpeedBias);
	crc(Suffix, strlen(Suffix));
	crc(Prefix);
	crc(IsMultiplay);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Drop.CRC(crc);
	crc(RandomWeight);
	crc(AIRandomWeight);
	crc(GivesBounty);
	crc(int(CanBeDriven)); crc(int(Degrades));
	crc(HasStartingUnits);
	crc(StartWithConstructionYard);
	for (int i = 0; i < StartingUnits.Count(); ++i) {
		auto *type = StartingUnits[i];
		crc(type ? int(type->Fetch_RTTI()) : -1);
		crc(type ? type->Fetch_Heap_ID() : -1);
	}
	crc(HasPowerPlants);
	for (int i = 0; i < PowerPlants.Count(); ++i) crc(PowerPlants[i] ? int(PowerPlants[i]->HeapID) : -1);
	for (int i = 0; i < VeteranBuildingBits.Count(); ++i) crc(static_cast<int>(VeteranBuildingBits[i]));
#endif
}

// FUNCTION: GAMEMD 0x00512280
HRESULT STDMETHODCALLTYPE HouseTypeClass::IsDirty(void)
{
	return(false);
}

// FUNCTION: GAMEMD 0x00512290
HRESULT STDMETHODCALLTYPE HouseTypeClass::Load(IStream * stream)
{
	VeteranInfantry.Clear();
	VeteranUnits.Clear();
	VeteranAircraft.Clear();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	PowerPlants.Clear();
	StartingUnits.Clear();
	Drop.Clear();
	VeteranBuildingBits.Clear();
#endif
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) HouseTypeClass(NoInitClass());

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (FAILED(result = VeteranInfantry.Load(stream)) || FAILED(result = VeteranUnits.Load(stream)) ||
			FAILED(result = VeteranAircraft.Load(stream)) || FAILED(result = PowerPlants.Load(stream)) ||
			FAILED(result = VeteranBuildingBits.Load(stream)) || FAILED(result = Drop.Load(stream)) ||
			FAILED(result = StartingUnits.Load(stream))) return result;
		for (int i = 0; i < StartingUnits.Count(); ++i) Swizzle_Pointer(&StartingUnits[i]);
		for (int i = 0; i < PowerPlants.Count(); ++i) Swizzle_Pointer(&PowerPlants[i]);
#else
		VeteranInfantry.Load(stream);
		VeteranUnits.Load(stream);
		VeteranAircraft.Load(stream);
#endif

		for (int i = 0; i < VeteranInfantry.Count(); i++) {
			Swizzle_Pointer(&VeteranInfantry[i]);
		}
		for (int j = 0; j < VeteranUnits.Count(); j++) {
			Swizzle_Pointer(&VeteranUnits[j]);
		}
		for (int k = 0; k < VeteranAircraft.Count(); k++) {
			Swizzle_Pointer(&VeteranAircraft[k]);
		}

		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x00512480
HRESULT STDMETHODCALLTYPE HouseTypeClass::Save(IStream * stream, BOOL cleardirty)
{
	HRESULT result = BASECLASS::Save(stream, cleardirty);
	if (SUCCEEDED(result)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (FAILED(result = VeteranInfantry.Save(stream)) || FAILED(result = VeteranUnits.Save(stream)) ||
			FAILED(result = VeteranAircraft.Save(stream)) || FAILED(result = PowerPlants.Save(stream)) ||
			FAILED(result = VeteranBuildingBits.Save(stream)) || FAILED(result = Drop.Save(stream)) ||
			FAILED(result = StartingUnits.Save(stream))) return result;
#else
		VeteranInfantry.Save(stream);
		VeteranUnits.Save(stream);
		VeteranAircraft.Save(stream);
#endif

		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x00512570
HRESULT STDMETHODCALLTYPE HouseTypeClass::GetSizeMax(ULARGE_INTEGER *pcbSize)
{
	if (pcbSize == NULL) {
		return(E_POINTER);
	}

	pcbSize->HighPart = 0;
	pcbSize->LowPart = sizeof(int) + sizeof(*this);

	return(S_OK);
}

// FUNCTION: GAMEMD 0x005125A0
HRESULT STDMETHODCALLTYPE HouseTypeClass::QueryInterface(REFIID riid, LPVOID * ppvObject)
{
	if (ppvObject == NULL) {
		return(E_POINTER);
	}

	*ppvObject = NULL;

	if (riid == IID_IUnknown) {
		*ppvObject = (IUnknown *)(IPersistStream *)this;
	}
	if (riid == IID_IPersist) {
		*ppvObject = (IPersistStream *)this;
	}
	if (riid == IID_IPersistStream) {
		*ppvObject = (IPersist *)this;
	}
	if (riid == IID_IRTTITypeInfo) {
		*ppvObject = (IRTTITypeInfo *)this;
	}
	if (*ppvObject == NULL) {
		return(E_NOINTERFACE);
	}

	AddRef();
	return(S_OK);
}

// FUNCTION: GAMEMD 0x00512640
HRESULT STDMETHODCALLTYPE HouseTypeClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_HouseTypeClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x00512680
HouseTypeClass * HouseTypeClass::Find_Or_Make(char const * ininame)
{
	return(TFind_Or_Make<HouseTypeClass>(ininame, HouseTypes));
}

// FUNCTION: GAMEMD 0x00512710
RTTIType HouseTypeClass::Fetch_RTTI(void) const
{
	return(RTTI_HOUSETYPE);
}

// FUNCTION: GAMEMD 0x00512720
int HouseTypeClass::Fetch_Object_Size(void) const
{
	return(sizeof(*this));
}

// FUNCTION: GAMEMD 0x00512730
int HouseTypeClass::Fetch_Heap_ID(void) const
{
	return(HeapID);
}

// FUNCTION: GAMEMD 0x00512740
ULONG STDMETHODCALLTYPE HouseTypeClass::AddRef(void)
{
	return(1);
}

// FUNCTION: GAMEMD 0x00512750
ULONG STDMETHODCALLTYPE HouseTypeClass::Release(void)
{
	return(1);
}

// SYNTHETIC: GAMEMD 0x00512760
// ??_GHouseTypeClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x005128A0
// ?Clear@?$DynamicVectorClass@PBVInfantryTypeClass@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x005128D0
// ?ID@?$DynamicVectorClass@PBVInfantryTypeClass@@@@UAEHPBQBVInfantryTypeClass@@@Z
// TEMPLATE: GAMEMD 0x005128F0
// ?GetItem@?$VectorClass@PBVInfantryTypeClass@@@@UBEPBVInfantryTypeClass@@H@Z

// TEMPLATE: GAMEMD 0x00512900
// ?Clear@?$DynamicVectorClass@PBVUnitTypeClass@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x00512930
// ?ID@?$DynamicVectorClass@PBVUnitTypeClass@@@@UAEHPBQBVUnitTypeClass@@@Z
// TEMPLATE: GAMEMD 0x00512950
// ?GetItem@?$VectorClass@PBVUnitTypeClass@@@@UBEPBVUnitTypeClass@@H@Z

// TEMPLATE: GAMEMD 0x00512960
// ??0?$TypeList@PBVAircraftTypeClass@@@@QAE@XZ

// TEMPLATE: GAMEMD 0x00512990
// ?Clear@?$DynamicVectorClass@PBVAircraftTypeClass@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x005129C0
// ?ID@?$DynamicVectorClass@PBVAircraftTypeClass@@@@UAEHPBQBVAircraftTypeClass@@@Z
// TEMPLATE: GAMEMD 0x005129E0
// ?GetItem@?$VectorClass@PBVAircraftTypeClass@@@@UBEPBVAircraftTypeClass@@H@Z

// SYNTHETIC: GAMEMD 0x005129F0
// ??_G?$TypeList@PBVInfantryTypeClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00512A40
// ??_G?$TypeList@PBVUnitTypeClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00512A90
// ??_G?$TypeList@PBVAircraftTypeClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00512AE0
// ??_G?$VectorClass@PBVInfantryTypeClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00512B30
// ??_G?$VectorClass@PBVUnitTypeClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x00512B80
// ??_G?$VectorClass@PBVAircraftTypeClass@@@@UAEPAXI@Z
// TEMPLATE: GAMEMD 0x00512BD0
// ??4?$VectorClass@PBVInfantryTypeClass@@@@QAEAAV0@ABV0@@Z
// TEMPLATE: GAMEMD 0x00512C40
// ??8?$VectorClass@PBVInfantryTypeClass@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x00512C80
// ?Resize@?$VectorClass@PBVInfantryTypeClass@@@@UAE_NHPBQBVInfantryTypeClass@@@Z

// TEMPLATE: GAMEMD 0x00512D30
// ?Clear@?$VectorClass@PBVInfantryTypeClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x00512D60
// ?ID@?$VectorClass@PBVInfantryTypeClass@@@@UAEHABQBVInfantryTypeClass@@@Z
// TEMPLATE: GAMEMD 0x00512DA0
// ?ID@?$VectorClass@PBVInfantryTypeClass@@@@UAEHPBQBVInfantryTypeClass@@@Z
// TEMPLATE: GAMEMD 0x00512DC0
// ??0?$DynamicVectorClass@PBVInfantryTypeClass@@@@QAE@IPBQBVInfantryTypeClass@@@Z
// SYNTHETIC: GAMEMD 0x00512E20
// ??_G?$DynamicVectorClass@PBVInfantryTypeClass@@@@UAEPAXI@Z
// TEMPLATE: GAMEMD 0x00512E70
// ?Resize@?$DynamicVectorClass@PBVInfantryTypeClass@@@@UAE_NHPBQBVInfantryTypeClass@@@Z
// TEMPLATE: GAMEMD 0x00512F20
// ?Add@?$DynamicVectorClass@PBVInfantryTypeClass@@@@QAE_NABQBVInfantryTypeClass@@@Z
// TEMPLATE: GAMEMD 0x00512F70
// ?ID@?$DynamicVectorClass@PBVInfantryTypeClass@@@@UAEHABQBVInfantryTypeClass@@@Z
// TEMPLATE: GAMEMD 0x00512FA0
// ??4?$VectorClass@PBVUnitTypeClass@@@@QAEAAV0@ABV0@@Z
// TEMPLATE: GAMEMD 0x00513010
// ??8?$VectorClass@PBVUnitTypeClass@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x00513050
// ?Resize@?$VectorClass@PBVUnitTypeClass@@@@UAE_NHPBQBVUnitTypeClass@@@Z

// TEMPLATE: GAMEMD 0x00513100
// ?Clear@?$VectorClass@PBVUnitTypeClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x00513130
// ?ID@?$VectorClass@PBVUnitTypeClass@@@@UAEHABQBVUnitTypeClass@@@Z
// TEMPLATE: GAMEMD 0x00513170
// ?ID@?$VectorClass@PBVUnitTypeClass@@@@UAEHPBQBVUnitTypeClass@@@Z
// TEMPLATE: GAMEMD 0x00513190
// ??0?$DynamicVectorClass@PBVUnitTypeClass@@@@QAE@IPBQBVUnitTypeClass@@@Z
// SYNTHETIC: GAMEMD 0x005131F0
// ??_G?$DynamicVectorClass@PBVUnitTypeClass@@@@UAEPAXI@Z
// TEMPLATE: GAMEMD 0x00513240
// ?Resize@?$DynamicVectorClass@PBVUnitTypeClass@@@@UAE_NHPBQBVUnitTypeClass@@@Z
// TEMPLATE: GAMEMD 0x005132F0
// ?Add@?$DynamicVectorClass@PBVUnitTypeClass@@@@QAE_NABQBVUnitTypeClass@@@Z
// TEMPLATE: GAMEMD 0x00513340
// ?ID@?$DynamicVectorClass@PBVUnitTypeClass@@@@UAEHABQBVUnitTypeClass@@@Z
// TEMPLATE: GAMEMD 0x00513370
// ??4?$VectorClass@PBVAircraftTypeClass@@@@QAEAAV0@ABV0@@Z
// TEMPLATE: GAMEMD 0x005133E0
// ??8?$VectorClass@PBVAircraftTypeClass@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x00513420
// ?Resize@?$VectorClass@PBVAircraftTypeClass@@@@UAE_NHPBQBVAircraftTypeClass@@@Z

// TEMPLATE: GAMEMD 0x005134D0
// ?Clear@?$VectorClass@PBVAircraftTypeClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x00513500
// ?ID@?$VectorClass@PBVAircraftTypeClass@@@@UAEHABQBVAircraftTypeClass@@@Z
// TEMPLATE: GAMEMD 0x00513540
// ?ID@?$VectorClass@PBVAircraftTypeClass@@@@UAEHPBQBVAircraftTypeClass@@@Z
// TEMPLATE: GAMEMD 0x00513560
// ??0?$DynamicVectorClass@PBVAircraftTypeClass@@@@QAE@IPBQBVAircraftTypeClass@@@Z
// SYNTHETIC: GAMEMD 0x005135C0
// ??_G?$DynamicVectorClass@PBVAircraftTypeClass@@@@UAEPAXI@Z
// TEMPLATE: GAMEMD 0x00513610
// ?Resize@?$DynamicVectorClass@PBVAircraftTypeClass@@@@UAE_NHPBQBVAircraftTypeClass@@@Z
// TEMPLATE: GAMEMD 0x005136C0
// ?Add@?$DynamicVectorClass@PBVAircraftTypeClass@@@@QAE_NABQBVAircraftTypeClass@@@Z
// TEMPLATE: GAMEMD 0x00513710
// ?ID@?$DynamicVectorClass@PBVAircraftTypeClass@@@@UAEHABQBVAircraftTypeClass@@@Z

// TEMPLATE: GAMEMD 0x00513740
// ??0?$TypeList@PBVUnitTypeClass@@@@QAE@ABV0@@Z

// TEMPLATE: GAMEMD 0x005137D0
// ??0?$TypeList@PBVAircraftTypeClass@@@@QAE@ABV0@@Z

// TEMPLATE: GAMEMD 0x00513860
// ??0?$DynamicVectorClass@PBVInfantryTypeClass@@@@QAE@ABV0@@Z

// TEMPLATE: GAMEMD 0x005138F0
// ??0?$VectorClass@PBVInfantryTypeClass@@@@QAE@HPBQBVInfantryTypeClass@@@Z
// TEMPLATE: GAMEMD 0x00513940
// ??0?$VectorClass@PBVUnitTypeClass@@@@QAE@HPBQBVUnitTypeClass@@@Z
// TEMPLATE: GAMEMD 0x00513990
// ??0?$VectorClass@PBVAircraftTypeClass@@@@QAE@HPBQBVAircraftTypeClass@@@Z

// FUNCTION: GAMEMD 0x005139E0
// HouseTypeClass::QueryInterface

// FUNCTION: GAMEMD 0x005139F0
// HouseTypeClass::AddRef

// FUNCTION: GAMEMD 0x00513A00
// HouseTypeClass::Release

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool HouseTypeClass::Starts_Veteran(int id) const
{
	return id >= 0 && id / 32 < VeteranBuildingBits.Count() && (VeteranBuildingBits[id / 32] & (1u << (id & 31)));
}

void HouseTypeClass::Detach(AbstractClass const *target, bool all)
{
	BASECLASS::Detach(target, all);
	if (!all || !target) return;
	Drop.Detach(target);
	if (target->Fetch_RTTI() == RTTI_UNITTYPE || target->Fetch_RTTI() == RTTI_INFANTRYTYPE)
		for (int i = StartingUnits.Count() - 1; i >= 0; --i)
			if (StartingUnits[i] == target) StartingUnits.Delete_Index(i);
	if (target->Fetch_RTTI() != RTTI_BUILDINGTYPE) return;
	for (int i = PowerPlants.Count() - 1; i >= 0; --i)
		if (PowerPlants[i] == target) PowerPlants.Delete_Index(i);
	const int id = static_cast<BuildingTypeClass const *>(target)->HeapID;
	if (Starts_Veteran(id)) VeteranBuildingBits[id / 32] &= ~(1u << (id & 31));
}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
int HouseTypeClass::Menu_Countries(HouseTypeClass *(&items)[YR::ECS::Country::Slots])
{
	int count = 0;
	for (int i = 0; i < HouseTypes.Count() && i < YR::ECS::Country::Slots; ++i) {
		auto *type = HouseTypes[i];
		if (type && type->IsMultiplay && type->ListIndex >= 0 && type->UIName && *type->UIName) items[count++] = type;
	}
	std::sort(items, items + count, [](auto *a, auto *b) {
		return a->ListIndex == b->ListIndex ? a->House < b->House : a->ListIndex < b->ListIndex;
	});
	return count;
}

int HouseTypeClass::Pick_Country(bool ai)
{
	struct Entry { int ID; unsigned long long End; } pool[YR::ECS::Country::Slots];
	unsigned long long total = 0;
	int count = 0, fallback = -1;
	for (int i = 0; i < HouseTypes.Count() && i < YR::ECS::Country::Slots; ++i) {
		auto *type = HouseTypes[i];
		if (!type || !type->IsMultiplay) continue;
		if (fallback < 0) fallback = i;
		const int weight = ai && type->AIRandomWeight >= 0 ? type->AIRandomWeight : type->RandomWeight;
		if (weight <= 0) continue;
		total += weight;
		pool[count++] = {i, total};
	}
	if (!count) return fallback < 0 ? 0 : fallback;
	unsigned long long pick;
	if (total <= INT_MAX) {
		pick = Scen->RandomNumber(0, static_cast<int>(total) - 1);
	} else {
		// Avoid overflowing the signed 32-bit ranged generator on large combined weights.
		const auto limit = ~0ull - (~0ull % total);
		do {
			pick = (static_cast<unsigned long long>(static_cast<unsigned>(Scen->RandomNumber())) << 32);
			pick |= static_cast<unsigned>(Scen->RandomNumber());
		} while (pick >= limit);
		pick %= total;
	}
	int lo = 0, hi = count - 1;
	while (lo < hi) {
		const int mid = (lo + hi) / 2;
		if (pick < pool[mid].End) hi = mid;
		else lo = mid + 1;
	}
	return pool[lo].ID;
}
#endif
