// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "geometry.h"
#include "ares_factories.h"
#include "extensions/rule_views.h"
#include "extensions/yrpp_a.h"
#include "houstype.h"
#include "building_index.h"
#include "globals.h"
#include "ccini.h"
#include "house.h"
#include "building.h"
#include "builtype.h"
#include "infatype.h"
#include "airctype.h"
#include "unittype.h"
#include "swizzle.h"
#include "crc.h"
#include "extensions/techno_policy.h"
#include <cmath>
#include <new>

namespace AresFactories {
namespace {
int Key(AbstractClass const &type)
{
    int slot;
    switch (type.Fetch_RTTI()) {
    case RTTI_INFANTRYTYPE: slot = 0; break;
    case RTTI_UNITTYPE: slot = 1; break;
    case RTTI_AIRCRAFTTYPE: slot = 2; break;
    case RTTI_BUILDINGTYPE: slot = 3; break;
    default: return -1;
    }
    const int id = static_cast<TechnoTypeClass const &>(type).Fetch_Heap_ID();
    return static_cast<unsigned>(id) <= static_cast<unsigned>(INT_MAX) / 4 ? id * 4 + slot : -1;
}

TechnoTypeClass *Lookup(char const *name, RTTIType required = RTTI_NONE)
{
    if (required == RTTI_NONE || required == RTTI_INFANTRYTYPE) {
        const int i = InfantryTypeClass::From_Name(name);
        if (i >= 0 && i < InfantryTypes.Count()) return InfantryTypes[i];
    }
    if (required == RTTI_NONE || required == RTTI_UNITTYPE) {
        const int i = UnitTypeClass::From_Name(name);
        if (i >= 0 && i < UnitTypes.Count()) return UnitTypes[i];
    }
    if (required == RTTI_NONE) {
        const int i = AircraftTypeClass::From_Name(name);
        if (i >= 0 && i < AircraftTypes.Count()) return AircraftTypes[i];
    }
    if (required == RTTI_NONE || required == RTTI_BUILDINGTYPE) {
        const int i = BuildingTypeClass::From_Name(name);
        if (i >= 0 && i < BuildingTypes.Count()) return BuildingTypes[i];
    }
    return nullptr;
}

bool Available(BuildingClass const &source, HouseClass const &owner)
{
    return source.House == &owner && source.IsActive && !source.IsInLimbo && source.Strength > 0 &&
        source.CurrentMission != MISSION_CONSTRUCTION && source.CurrentMission != MISSION_DECONSTRUCTION &&
        source.MissionQueue != MISSION_DECONSTRUCTION && !source.IsBeingWarpedOut();
}
}

TechnoTypeClass *LookupType(char const *name)
{
    return Lookup(name);
}

void Mask::Read(CCINIClass const &ini, char const *section, char const *key, bool mixed, bool cloneSource)
{
    char line[INIClass::MAX_LINE_LENGTH];
    if (!ini.Get_String(section, key, "", line, sizeof(line))) return;
    Words.Clear();
    char *ctx = nullptr;
    for (auto *name = strtok_s(line, ", \t", &ctx); name; name = strtok_s(nullptr, ", \t", &ctx)) {
        auto *type = Lookup(name, mixed ? RTTI_NONE : RTTI_BUILDINGTYPE);
        if (!type) continue;
        const int id = mixed ? Key(*type) : type->Fetch_Heap_ID();
        if (id < 0) continue;
        if (id / 32 >= Words.Length() && !Words.Resize(id / 32 + 1)) return;
        while (Words.Count() <= id / 32) if (!Words.Add(0u)) return;
        Words[id / 32] |= 1u << (id & 31);
        if (cloneSource) static_cast<BuildingTypeClass *>(type)->FactoryRules.CustomSource = true;
    }
}

bool Mask::Contains(int id) const
{
    return id >= 0 && id / 32 < Words.Count() && (Words[id / 32] & (1u << (id & 31)));
}

void Mask::Detach(int id)
{
    if (Contains(id)) Words[id / 32] &= ~(1u << (id & 31));
}

void Mask::DetachType(AbstractClass const &type) { Detach(Key(type)); }
bool Mask::ContainsType(AbstractClass const &type) const { return Contains(Key(type)); }

void Mask::CRC(CRCEngine &crc) const
{
    crc(Words.Count());
    for (int i = 0; i < Words.Count(); ++i) crc(static_cast<int>(Words[i]));
}

void Product::Read(CCINIClass const &ini, TechnoTypeClass const &type)
{
    auto *section = type.Name();
    PlantMultiplier = ini.Get_Float(section, "FactoryPlant.Multiplier", static_cast<float>(PlantMultiplier));
    if (type.Fetch_RTTI() != RTTI_UNITTYPE && type.Fetch_RTTI() != RTTI_INFANTRYTYPE) return;
    BuiltAt.Read(ini, section, "BuiltAt", false);
    ClonedAt.Read(ini, section, "ClonedAt", false, true);
    Cloneable = ini.Get_Bool(section, "Cloneable", Cloneable);
    char name[128];
    if (ini.Get_String(section, "ClonedAs", "", name, sizeof(name))) ClonedAs = Lookup(name, type.Fetch_RTTI());
}

void Product::Detach(AbstractClass const *target)
{
    if (ClonedAs == target) ClonedAs = nullptr;
    if (target->Fetch_RTTI() == RTTI_BUILDINGTYPE) {
        const int id = static_cast<BuildingTypeClass const *>(target)->HeapID;
        BuiltAt.Detach(id);
        ClonedAt.Detach(id);
    }
}

HRESULT Product::Load(IStream *stream)
{
    new (&BuiltAt) Mask();
    new (&ClonedAt) Mask();
    auto hr = BuiltAt.Words.Load(stream);
    if (FAILED(hr) || FAILED(hr = ClonedAt.Words.Load(stream))) return hr;
    Swizzle_Pointer(&ClonedAs);
    return S_OK;
}

HRESULT Product::Save(IStream *stream) const
{
    auto hr = BuiltAt.Words.Save(stream);
    return FAILED(hr) ? hr : ClonedAt.Words.Save(stream);
}

void Product::CRC(CRCEngine &crc) const
{
    crc(static_cast<float>(PlantMultiplier));
    crc(Cloneable);
    crc(ClonedAs ? Key(*ClonedAs) : -1);
    BuiltAt.CRC(crc);
    ClonedAt.CRC(crc);
}

void Facility::Read(CCINIClass const &ini, char const *section)
{
    BuildupTime = ini.Get_Float(section, "BuildupTime", BuildupTime);
    SellTime = ini.Get_Float(section, "SellTime", SellTime);
    if (ini.Is_Present(section, "AIBaseNormal")) AIBaseNormal = ini.Get_Bool(section, "AIBaseNormal", AIBaseNormal > 0);
    if (ini.Is_Present(section, "AIInnerBase")) AIInnerBase = ini.Get_Bool(section, "AIInnerBase", AIInnerBase > 0);
    ExplicitOnly = ini.Get_Bool(section, "Factory.ExplicitOnly", ExplicitOnly);
    VehicleCloning = ini.Get_Bool(section, "CloningFacility", VehicleCloning);
    Infantry = ini.Get_Float(section, "Academy.InfantryVeterancy", Infantry);
    Aircraft = ini.Get_Float(section, "Academy.AircraftVeterancy", Aircraft);
    Vehicle = ini.Get_Float(section, "Academy.VehicleVeterancy", Vehicle);
    Building = ini.Get_Float(section, "Academy.BuildingVeterancy", Building);
    Types.Read(ini, section, "Academy.Types", true);
    Ignore.Read(ini, section, "Academy.Ignore", true);
}

void Facility::Detach(AbstractClass const *target)
{
    const auto id = Key(*target);
    Types.Detach(id);
    Ignore.Detach(id);
}

HRESULT Facility::Load(IStream *stream)
{
    auto hr = Types.Words.Load(stream);
    return FAILED(hr) ? hr : Ignore.Words.Load(stream);
}

HRESULT Facility::Save(IStream *stream) const
{
    auto hr = Types.Words.Save(stream);
    return FAILED(hr) ? hr : Ignore.Words.Save(stream);
}

void Facility::CRC(CRCEngine &crc) const
{
    crc(Infantry); crc(Aircraft); crc(Vehicle); crc(Building);
    crc(ExplicitOnly); crc(VehicleCloning);
    crc(BuildupTime); crc(SellTime); crc(AIBaseNormal); crc(AIInnerBase);
    Types.CRC(crc);
    Ignore.CRC(crc);
}

int Facility::FrameDelay(int count, bool selling, float globalMinutes) const
{
    const double minutes = selling && SellTime >= 0 ? SellTime : BuildupTime >= 0 ? BuildupTime : globalMinutes;
    const double frames = count > 0 ? minutes * TICKS_PER_MINUTE / count : 1.0;
    return !(frames >= 1.0) ? 1 : frames >= INT_MAX ? INT_MAX : static_cast<int>(frames);
}

float Facility::Bonus(TechnoTypeClass const &type,bool countryFilter) const
{
    const int key = Key(type);
    if (!countryFilter && ((Types.Any() && !Types.Contains(key)) || Ignore.Contains(key))) return 0;
    switch (type.Fetch_RTTI()) {
    case RTTI_INFANTRYTYPE: return Infantry;
    case RTTI_UNITTYPE: return type.ConsideredAircraft ? Aircraft : type.Organic ? Infantry : Vehicle;
    case RTTI_AIRCRAFTTYPE: return Aircraft;
    case RTTI_BUILDINGTYPE: return Building;
    default: return 0;
    }
}

bool Allows(BuildingTypeClass const &factory, TechnoTypeClass const &type)
{
    if (type.Fetch_RTTI() != RTTI_INFANTRYTYPE && type.Fetch_RTTI() != RTTI_UNITTYPE) return true;
    auto const &sites = type.ProductionRules.BuiltAt;
    return sites.Any() ? sites.Contains(factory.HeapID) : !factory.FactoryRules.ExplicitOnly;
}

bool IsCloner(BuildingTypeClass const &type)
{
    return type.ToBuild == RTTI_NONE && (type.Cloning || type.FactoryRules.VehicleCloning || type.FactoryRules.CustomSource);
}

bool CanClone(BuildingTypeClass const &building, TechnoTypeClass const &type)
{
    if (!type.ProductionRules.Cloneable || building.ToBuild != RTTI_NONE) return false;
    auto const &sites = type.ProductionRules.ClonedAt;
    if (sites.Any()) return sites.Contains(building.HeapID);
    if (type.Fetch_RTTI() == RTTI_INFANTRYTYPE) return building.Cloning;
    return type.Fetch_RTTI() == RTTI_UNITTYPE && building.FactoryRules.VehicleCloning && building.Naval == type.Naval;
}

float CostFactor(TechnoTypeClass const &type, float plantFactor)
{
    const double scale = type.ProductionRules.PlantMultiplier;
    if (scale == 1.0 || !std::isfinite(scale)) return plantFactor;
    const double adjusted = 1.0 + (static_cast<double>(plantFactor) - 1.0) * scale;
    return adjusted > 0 ? static_cast<float>(adjusted) : 0.0f;
}

void Promote(TechnoClass &object, TechnoTypeClass const &type)
{
    if (!object.House || !type.IsTrainable || object.Veterancy.Experience >= 2) return;
    std::uint64_t cursor = 0;
    while (auto next = BuildingIndex::NextProvider(object.House, true, cursor)) {
        cursor = next.Token;
        auto &source = *next.Building;
        if (!Available(source, *object.House)) continue;
        const int country=object.House->Class ? int(object.House->Class->HeapID) : -1;
        const int accepted=GameExtensions::RuleViews::AcademyFilter(source.Class,country,type);
        if (!accepted) continue;
        float bonus = source.Class->FactoryRules.Bonus(type,accepted>0);
        if (bonus > object.Veterancy.Experience) {
            object.Veterancy.Experience = bonus > 2 ? 2 : bonus;
            if (bonus >= 2) return;
        }
    }
}

void Clone(HouseClass &owner, TechnoTypeClass const &type)
{
    if (!type.ProductionRules.Cloneable || (type.Fetch_RTTI() != RTTI_UNITTYPE && type.Fetch_RTTI() != RTTI_INFANTRYTYPE)) return;
    const auto last = BuildingIndex::LastToken();
    std::uint64_t cursor = 0;
    while (auto next = BuildingIndex::NextProvider(&owner, false, cursor)) {
        cursor = next.Token;
        if (cursor > last) break;
        auto &source = *next.Building;
        if (!Available(source, owner) || !CanClone(*source.Class, type) ||
            (GameExtensions::TechnoPolicy::CloningPowerRequired(source.Class) && !source.IsPowerOnline()) ||
            source.Get_Mission() == MISSION_UNLOAD || source.MissionQueue == MISSION_UNLOAD) continue;
        auto *copy = type.ProductionRules.ClonedAs;
        if (!copy || copy->Fetch_RTTI() != type.Fetch_RTTI()) copy = &type;
        auto *obj = static_cast<TechnoClass *>(copy->Create_One_Of(&owner));
        if (!obj) continue;
        AresRequirements::ApplySpyTraining(owner, *obj);
        GameExtensions::Modules::CloneStrength(*source.Class,*obj);
        if (source.Exit_Object(obj, CELL_NONE) != 2) delete obj;
    }
}
}
