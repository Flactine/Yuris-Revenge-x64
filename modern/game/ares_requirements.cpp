// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "extensions/rules_session.h"
#include "extensions/rule_views.h"
#include "extensions/unit_runtime.h"
#include "extensions/counter_runtime.h"
#include "extensions/airport.h"
#include "extensions/production_lines.h"
#include "ares_triggers.h"
#include "geometry.h"
#include "ares_requirements.h"
#include "ecs/technology_inputs.h"
#include <unordered_map>
#include <unordered_set>
#include "common_production.h"
#include "ares_factories.h"
#include "building_index.h"
#include "_rules.h"
#include "airctype.h"
#include "building.h"
#include "factory.h"
#include "builtype.h"
#include "ccini.h"
#include "crc.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "infatype.h"
#include "rules.h"
#include "scenario.h"
#include "suprtype.h"
#include "unittype.h"
#include "vox.h"
#include <climits>
#include <cctype>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include "game/common_counts.h"

namespace AresRequirements {
namespace {
constexpr char const *Names[] = {"Power", "Factory", "Barracks", "Radar", "Tech", "Proc"};
constexpr int End = INT_MIN, Unknown = INT_MAX;
constexpr int Unit = 0x10000000, Infantry = 0x20000000, Aircraft = 0x30000000;
// Encoded IDs include the category. Only membership is queried, never
// iteration order. No per-product or per-house copy of the rules.
using Inputs = std::unordered_set<int>;
auto& InputSets()
{
    static std::unordered_map<RulesClass const*, Inputs> sets;
    return sets;
}
void Observe(Inputs& inputs, int member)
{
    if (member >= Unit && member < 0x40000000) inputs.insert(member);
}

unsigned Bit(int id) { return static_cast<unsigned>(id) < 32 ? 1u << id : 0; }
template<class F>
void Tokens(CCINIClass const &ini, char const *section, char const *key, F emit)
{
    char line[INIClass::MAX_LINE_LENGTH], *context = nullptr;
    if (!ini.Get_String(section, key, "", line, sizeof(line))) return;
    for (auto *s = strtok_s(line, ", \t", &context); s; s = strtok_s(nullptr, ", \t", &context)) {
        if (_stricmp(s, "none") && _stricmp(s, "<none>")) emit(s);
    }
}
template<class F>
void Mask(CCINIClass const &ini, char const *section, char const *key, unsigned &result, F id)
{
    if (!ini.Is_Present(section, key)) return;
    result = 0;
    Tokens(ini, section, key, [&](char const *s) { result |= Bit(id(s)); });
}
int Technology(char const *name)
{
    char *end = nullptr;
    const auto id = std::strtol(name, &end, 10);
    return end && !*end && id >= 0 && id < 32 ? int(id) : -1;
}
int Theater(char const *name)
{
    constexpr char const *names[] = {"TEMPERATE", "SNOW", "URBAN", "DESERT", "NEWURBAN", "LUNAR"};
    for (int i = 0; i < THEATER_COUNT; ++i) if (!_stricmp(name, names[i])) return i;
    return -1;
}

int FindGroup(RulesClass const &rules, char const *name)
{
    for (int i = 0; i < 6; ++i) if (!_stricmp(name, Names[i])) return i;
    for (int i = 6; i < rules.RequirementGroups.Count(); ++i)
        if (!_stricmp(name, rules.RequirementGroups[i].Name)) return i;
    return -1;
}

void List(CCINIClass const &ini, char const *section, char const *key, TypeList<int> &result)
{
    if (!ini.Is_Present(section, key)) return;
    result.Clear();
    Tokens(ini, section, key, [&](char const *name) {
        const int group = FindGroup(*Rule, name);
        if (group >= 0) result.Add(-1 - group);
        else {
            const int id = BuildingTypeClass::From_Name(name);
            result.Add(id < 0 ? Unknown : id);
        }
    });
}
bool ActualOrPlanned(HouseClass const &owner, int id,
    DynamicVectorClass<BuildingTypeClass const *> const *planned, int count)
{
    if (id < 0 || id >= BuildingTypes.Count() || !BuildingTypes[id]) return false;
    if (!planned) return owner.Has_Building_Prerequisite(id);
    if ((BuildingTypes[id]->PowersUpBuilding[0] || GameExtensions::Units::Universal(BuildingTypes[id]->Name()))
        && owner.Has_Building_Prerequisite(id)) return true;
    for (int i = 0; i < count; ++i) if ((*planned)[i] == BuildingTypes[id]) return true;
    return false;
}
bool Test(HouseClass const &owner, int value, DynamicVectorClass<BuildingTypeClass const *> const *planned, int count)
{
    if (value >= 0) return ActualOrPlanned(owner, value, planned, count);
    const int index = -(value + 1);
    auto *group = index < Rule->RequirementGroups.Count() ? &Rule->RequirementGroups[index] : nullptr;
    if (group) {
        auto &data = Rule->RequirementMembers;
        if (group->Start < 0 || group->Count < 0 || group->Start > data.Count() - group->Count) return false;
        for (int i = 0; i < group->Count; ++i) {
            const int member = data[group->Start + i];
            const int id = member & 0x0fffffff;
            switch (member & 0x70000000) {
                case Unit: if (YR::Common::Active(owner, {RTTI_UNITTYPE, id}) > 0) return true; break;
                case Infantry: if (YR::Common::Active(owner, {RTTI_INFANTRYTYPE, id}) > 0) return true; break;
                case Aircraft: if (YR::Common::Active(owner, {RTTI_AIRCRAFTTYPE, id}) > 0) return true; break;
                case 0: if (ActualOrPlanned(owner, id, planned, count)) return true; break;
            }
        }
    }
    if (index >= 6) return false;
    if (index == 5 && (!group || !group->OverrideAlternates) && Rule->PrerequisiteProcAlternate &&
        YR::Common::Active(owner, {RTTI_UNITTYPE, Rule->PrerequisiteProcAlternate->HeapID}) > 0) return true;
    if (group && group->OverrideBuildings) return false;
    TypeList<int> const *defaults[] = {&Rule->PrerequisitePower, &Rule->PrerequisiteFactory, &Rule->PrerequisiteBarracks,
        &Rule->PrerequisiteRadar, &Rule->PrerequisiteTech, &Rule->PrerequisiteProc};
    auto &members = *defaults[index];
    for (int i = 0; i < members.Count(); ++i)
        if (ActualOrPlanned(owner, members[i], planned, count)) return true;
    if (planned && !members.Count()) {
        TypeList<BuildingTypeClass const *> const *fallback[] = {&Rule->BuildPower, &Rule->BuildWeapons,
            &Rule->BuildBarracks, &Rule->BuildRadar, &Rule->BuildTech, &Rule->BuildRefinery};
        auto &types = *fallback[index];
        for (int i = 0; i < types.Count(); ++i)
            if (types[i] && ActualOrPlanned(owner, types[i]->HeapID, planned, count)) return true;
    }
    return false;
}
}

void ForgetInputs(RulesClass const& rules)
{
    InputSets().erase(&rules);
}

void RestoreInputs(RulesClass const& rules)
{
    // Saves contain the flat list, not the reverse index. One pass over those
    // IDs after fixups replaces reparsing layered INIs or walking every type.
    auto& inputs = InputSets()[&rules];
    inputs.clear();
    for (int i = 0; i < rules.RequirementMembers.Count(); ++i)
        Observe(inputs, rules.RequirementMembers[i]);
}

void MobilePresenceChanged(HouseClass& owner, TechnoTypeClass const& type, int id)
{
    if (owner.IsRecalcNeeded || !Rule || unsigned(id) >= unsigned(Unit)) return;
    int category;
    switch (type.Fetch_RTTI()) {
        case RTTI_UNITTYPE: category = Unit; break;
        case RTTI_INFANTRYTYPE: category = Infantry; break;
        case RTTI_AIRCRAFTTYPE: category = Aircraft; break;
        default: return;
    }
    // The legacy Proc fallback can be detached independently of the groups.
    // Do not retain a pointer, or read it while restoring the rules image.
    if (category == Unit && Rule->PrerequisiteProcAlternate == &type &&
        (Rule->RequirementGroups.Count() <= 5 || !Rule->RequirementGroups[5].OverrideAlternates)) {
        owner.Production_Status_Changed();
        return;
    }
    auto const& sets = InputSets();
    const auto active = sets.find(Rule);
    if (active != sets.end() && active->second.contains(category | id))
        owner.Production_Status_Changed();
}

void ReadGroups(RulesClass &rules, CCINIClass const &ini)
{
    constexpr char section[] = "GenericPrerequisites";
    auto &groups = rules.RequirementGroups;
    auto &data = rules.RequirementMembers;
    auto define = [&](char const *key) {
        Group group{};
        if (!key || !*key || strlen(key) >= sizeof(group.Name)) return;
        strcpy_s(group.Name, key);
        groups.Add(group);
    };
    if (!groups.Count()) for (auto *name : Names) define(name);
    const int count = ini.Entry_Count(section);
    for (int n = 0; n < count; ++n) {
        auto *key = ini.Get_Entry(section, n);
        if (!key) continue;
        const int index = FindGroup(rules, key);
        // INI lookups are case-sensitive, even though group references aren't.
        if (index < 0) define(key);
        else strcpy_s(groups[index].Name, key);
    }
    TypeList<int> merged;
    auto& inputs = InputSets()[&rules];
    inputs.clear();
    auto append = [&](int member) {
        if (merged.Add(member)) Observe(inputs, member);
    };
    for (int i = 0; i < groups.Count(); ++i) {
        auto &group = groups[i];
        group.Name[sizeof(group.Name) - 1] = 0;
        char key[112];
        char title[sizeof(group.Name)];
        strcpy_s(title, group.Name);
        for (int j = 0; title[j]; ++j) {
            auto c = static_cast<unsigned char>(title[j]);
            title[j] = char(j ? std::tolower(c) : std::toupper(c));
        }
        sprintf_s(key, "Prerequisite%sAlternate", title);
        const bool buildings = ini.Is_Present(section, group.Name);
        const bool alternates = ini.Is_Present("General", key);
        const int start = merged.Count();
        for (int j = 0; j < group.Count; ++j) {
            const int value = data[group.Start + j];
            if (!(value >= Unit ? alternates : buildings)) append(value);
        }
        if (buildings) {
            group.OverrideBuildings = true;
            Tokens(ini, section, group.Name, [&](char const *name) {
                int id = BuildingTypeClass::From_Name(name);
                if (id >= 0) append(id);
            });
        }
        if (alternates) {
            group.OverrideAlternates = true;
            Tokens(ini, "General", key, [&](char const *name) {
                int id = UnitTypeClass::From_Name(name);
                if (id >= 0) append(Unit | id);
                else if ((id = InfantryTypeClass::From_Name(name)) >= 0) append(Infantry | id);
                else if ((id = AircraftTypeClass::From_Name(name)) >= 0) append(Aircraft | id);
            });
        }
        group.Start = start;
        group.Count = merged.Count() - start;
    }
    data = merged;
}

void SpyLab::Read(CCINIClass const &ini, char const *key)
{
    Fake = ini.Get_Bool(key, "Fake", Fake);
    GenerateOnCapture = ini.Get_Bool(key, "SecretLab.GenerateOnCapture", GenerateOnCapture);
    if (ini.Is_Present(key, "SecretLab.PossibleBoons")) {
        CustomBoons = true;
        Boons.Clear();
        Tokens(ini, key, "SecretLab.PossibleBoons", [&](char const *name) {
            int id;
            if ((id = InfantryTypeClass::From_Name(name)) >= 0) Boons.Add(InfantryTypes[id]);
            else if ((id = UnitTypeClass::From_Name(name)) >= 0) Boons.Add(UnitTypes[id]);
            else if ((id = BuildingTypeClass::From_Name(name)) >= 0) Boons.Add(BuildingTypes[id]);
            else if ((id = AircraftTypeClass::From_Name(name)) >= 0) Boons.Add(AircraftTypes[id]);
        });
    }
    ResetRadar = ini.Get_Bool(key, "SpyEffect.ResetRadar", ResetRadar);
    RevealRadar = ini.Get_Bool(key, "SpyEffect.RevealRadar", RevealRadar);
    KeepRadar = ini.Get_Bool(key, "SpyEffect.KeepRadar", KeepRadar);
    RevealProduction = ini.Get_Bool(key, "SpyEffect.RevealProduction", RevealProduction);
    ResetWeapons = ini.Get_Bool(key, "SpyEffect.ResetSuperweapons", ResetWeapons);
    PermanentWeapon = ini.Get_Bool(key, "SpyEffect.SuperWeaponPermanent", PermanentWeapon);
    char name[128];
    if (ini.Get_String(key, "SpyEffect.SuperWeapon", "", name, sizeof(name)))
        Weapon = SuperWeaponTypeClass::From_Name(name);
    Amount = ini.Get_Int(key, "SpyEffect.StolenMoneyAmount", Amount);
    Percentage = ini.Get_Float(key, "SpyEffect.StolenMoneyPercentage", Percentage);
    Outage = ini.Get_Int(key, "SpyEffect.PowerOutageDuration", Outage);
    Delay = ini.Get_Int(key, "SpyEffect.SabotageDelay", Delay);
    auto rank = [&](char const *entry, unsigned flag) {
        if (ini.Get_Bool(key, entry, (Veteran & flag) != 0)) Veteran |= flag;
        else Veteran &= ~flag;
    };
    rank("SpyEffect.InfantryVeterancy", InfantryRank);
    rank("SpyEffect.VehicleVeterancy", VehicleRank);
    rank("SpyEffect.NavalVeterancy", NavalRank);
    rank("SpyEffect.AircraftVeterancy", AircraftRank);
    rank("SpyEffect.BuildingVeterancy", BuildingRank);
}

void SpyLab::CRC(CRCEngine &crc) const
{
    crc(Percentage); crc(Amount); crc(Outage); crc(Delay); crc(Weapon); crc(int(Veteran));
    crc(ResetRadar); crc(RevealRadar); crc(KeepRadar); crc(RevealProduction);
    crc(ResetWeapons); crc(PermanentWeapon); crc(Fake); crc(CustomBoons); crc(GenerateOnCapture);
    crc(Boons.Count());
    for (int i = 0; i < Boons.Count(); ++i) {
        crc(Boons[i] ? int(Boons[i]->Fetch_RTTI()) : -1);
        crc(Boons[i] ? Boons[i]->Fetch_Heap_ID() : -1);
    }
}

int SpyLab::StolenMoney(int available) const
{
    if (available <= 0 || (!(Percentage > 0) && Amount <= 0)) return 0;
    const int cap = Amount > 0 && Amount < available ? Amount : available;
    if (Percentage > 0 && Percentage < 1) {
        const int share = int(available * Percentage);
        return share < cap ? share : cap;
    }
    return cap;
}

bool SpyVeteran(HouseClass const &owner, TechnoTypeClass const &type)
{
    if (!type.IsTrainable || (!owner.SpyVeterancy && !owner.WarFactoryInfiltrated && !owner.BarracksInfiltrated))
        return false;
    switch (type.Fetch_RTTI()) {
        case RTTI_UNITTYPE:
            if (type.Naval) return owner.SpyVeterancy & NavalRank;
            // A Jumpjet is still a UnitType. Only the configured airport
            // products (native queue or local line) share aircraft training.
            if (GameExtensions::Airport::Restricted(type)) return owner.SpyVeterancy & AircraftRank;
            return owner.WarFactoryInfiltrated || (owner.SpyVeterancy & VehicleRank);
        case RTTI_INFANTRYTYPE: return owner.BarracksInfiltrated || (owner.SpyVeterancy & InfantryRank);
        case RTTI_AIRCRAFTTYPE: return owner.SpyVeterancy & AircraftRank;
        case RTTI_BUILDINGTYPE:
            return (owner.SpyVeterancy & BuildingRank)
                || (owner.WarFactoryInfiltrated && !type.Naval && type.UndeploysInto);
        default: return false;
    }
}

void ApplySpyTraining(HouseClass const &owner, TechnoClass &product)
{
    // Factory orders can predate the infiltration. Recheck at delivery, but
    // never replace a higher academy rank or train a captured product.
    if (product.House == &owner && product.Veterancy.Experience < 1 && product.TClass &&
        SpyVeteran(owner, *product.TClass)) product.Veterancy.Set_Veteran(true);
}

TechnoTypeClass const *PickVirtualBoon(HouseClass &owner, BuildingTypeClass const &type)
{
    if (!type.SecretLab || !owner.Class || owner.Class->IsMultiplayPassive) return nullptr;
    if (type.SecretInfantry) return type.SecretInfantry;
    if (type.SecretUnit) return type.SecretUnit;
    if (type.SecretBuilding) return type.SecretBuilding;
    const auto &cfg=type.Intelligence;
    TechnoTypeClass const *selected=nullptr;
    const unsigned country = Bit(owner.Class->House);
    // One pass per assignment. Reservoir sampling avoids a scratch list or a second buildability test.
    int choices = 0;
    auto consider = [&](auto const &pool) {
        for (int i = 0; i < pool.Count(); ++i) {
            TechnoTypeClass const *boon = pool[i];
            if (!boon || !(boon->Requirements.LabRequired & country) ||
                (boon->Requirements.LabForbidden & country) || owner.Check_Build_Options(boon, false, true, true) > 0) continue;
            if (++choices == 1 || Scen->RandomNumber(1, choices) == 1)
                selected = boon;
        }
    };
    if (cfg.CustomBoons) consider(cfg.Boons);
    else {
        consider(Rule->SecretInfantry);
        consider(Rule->SecretUnits);
        consider(Rule->SecretBuildings);
    }
    return selected;
}

void PickBoon(BuildingClass &building, bool captured)
{
    auto *owner = building.House;
    auto *type = building.Class;
    if (!owner || !owner->Class || owner->Class->IsMultiplayPassive || !type || !type->SecretLab ||
        type->SecretInfantry || type->SecretUnit || type->SecretBuilding) return;
    const auto &cfg = type->Intelligence;
    if (building.BoonPicked && !(captured && cfg.GenerateOnCapture)) return;
    building.BoonPicked = true;
    building.SecretProduction = nullptr;
    BuildingIndex::Synchronize(&building);
    building.SecretProduction = const_cast<TechnoTypeClass *>(PickVirtualBoon(*owner, *type));
    BuildingIndex::Synchronize(&building);
}

void Config::Read(CCINIClass const &ini, TechnoTypeClass &type)
{
    const char *key = type.Name();
    Mask(ini, key, "Prerequisite.RequiredTheaters", Theaters, Theater);
    Mask(ini, key, "Prerequisite.StolenTechs", Stolen, Technology);
    Mask(ini, key, "SpyEffect.StolenTechIndex", SpyTech, Technology);
    Mask(ini, key, "FactoryOwners", Owners, HouseTypeClass::From_Name);
    Mask(ini, key, "FactoryOwners.Forbidden", Forbidden, HouseTypeClass::From_Name);
    Mask(ini, key, "SecretLab.RequiredHouses", LabRequired, HouseTypeClass::From_Name);
    Mask(ini, key, "SecretLab.ForbiddenHouses", LabForbidden, HouseTypeClass::From_Name);
    AllPlans = ini.Get_Bool(key, "FactoryOwners.HasAllPlans", AllPlans);
    Permanent = ini.Get_Bool(key, "FactoryOwners.Permanent", Permanent);
    CustomSpy = ini.Get_Bool(key, "SpyEffect.Custom", CustomSpy);
    ReverseVictims = ini.Get_Bool(key, "ReverseEngineersVictims", ReverseVictims);
    Reversible = ini.Get_Bool(key, "CanBeReversed", Reversible);
    UndoReverse = ini.Get_Bool(key, "SpyEffect.UndoReverseEngineer", UndoReverse);
    char name[128];
    if (ini.Get_String(key, "ReversedAs", "", name, sizeof(name))) {
        int id;
        if (!_stricmp(name, "none") || !_stricmp(name, "<none>")) ReversedAs = nullptr;
        else if ((id = InfantryTypeClass::From_Name(name)) >= 0) ReversedAs = InfantryTypes[id];
        else if ((id = UnitTypeClass::From_Name(name)) >= 0) ReversedAs = UnitTypes[id];
        else if ((id = BuildingTypeClass::From_Name(name)) >= 0) ReversedAs = BuildingTypes[id];
        else if ((id = AircraftTypeClass::From_Name(name)) >= 0) ReversedAs = AircraftTypes[id];
    }
    List(ini, key, "Prerequisite.Negative", Negative);
    List(ini, key, "PrerequisiteOverride", type.PrerequisiteOverride);
    List(ini, key, "Prerequisite", type.Prerequisite);
    List(ini, key, "Prerequisite.List0", type.Prerequisite);

    // Each INT_MIN ends one conjunction, including a deliberately empty one.
    int previous = 0;
    for (int i = 0; i < Alternatives.Count(); ++i) if (Alternatives[i] == End) ++previous;
    const int requested = ini.Get_Int(key, "Prerequisite.Lists", previous);
    if (requested <= 0) { Alternatives.Clear(); return; }
    TypeList<int> merged;
    int cursor = 0;
    // More lists than declared keys imply an empty (satisfied) list. No need to allocate arbitrary padding.
    const int bound = previous + ini.Entry_Count(key) + 1;
    for (int index = 1; index <= requested && index <= bound; ++index) {
        char entry[64];
        sprintf_s(entry, "Prerequisite.List%d", index);
        const bool override = ini.Is_Present(key, entry);
        if (override) {
            TypeList<int> list;
            List(ini, key, entry, list);
            for (int i = 0; i < list.Count(); ++i) merged.Add(list[i]);
        }
        while (cursor < Alternatives.Count()) {
            const int item = Alternatives[cursor++];
            if (item == End) break;
            if (!override) merged.Add(item);
        }
        merged.Add(End);
    }
    Alternatives = merged;
}

void Config::CRC(CRCEngine &crc) const
{
    crc(int(Theaters)); crc(int(Stolen)); crc(int(Owners)); crc(int(Forbidden)); crc(int(SpyTech));
    crc(AllPlans); crc(Permanent); crc(CustomSpy);
    crc(int(LabRequired)); crc(int(LabForbidden));
    crc(ReverseVictims); crc(Reversible); crc(UndoReverse);
    crc(ReversedAs ? int(ReversedAs->Fetch_RTTI()) : -1);
    crc(ReversedAs ? ReversedAs->Fetch_Heap_ID() : -1);
    crc(Negative.Count()); crc(Alternatives.Count());
    for (int i = 0; i < Negative.Count(); ++i) crc(Negative[i]);
    for (int i = 0; i < Alternatives.Count(); ++i) crc(Alternatives[i]);
}

bool Owns(HouseClass const &owner, int value) { return Test(owner, value, nullptr, 0); }

bool Allowed(HouseClass const &owner, TechnoTypeClass const &type)
{
    const auto &cfg = type.Requirements;
    if (cfg.Theaters != ~0u && (!Scen || !(cfg.Theaters & Bit(Scen->Theater)))) return false;
    if ((cfg.Stolen & owner.StolenTechs) != cfg.Stolen && !Reversed(owner, type)) return false;
    for (int i = 0; i < cfg.Negative.Count(); ++i) if (Owns(owner, cfg.Negative[i])) return false;
    return true;
}

static bool Matches(HouseClass const &owner, TechnoTypeClass const &type,
    DynamicVectorClass<BuildingTypeClass const *> const *planned, int count)
{
    if (planned && (count < 0 || count > planned->Count())) return false;
    const auto &primary = type.Prerequisite;
    bool ok = true;
    for (int i = 0; i < primary.Count(); ++i)
        if (!Test(owner, primary[i], planned, count)) { ok = false; break; }
    if (ok) return true;
    const auto &extra = type.Requirements.Alternatives;
    ok = true;
    for (int i = 0; i < extra.Count(); ++i) {
        if (extra[i] == End) {
            if (ok) return true;
            ok = true;
        } else if (ok) ok = Test(owner, extra[i], planned, count);
    }
    return false;
}

// Four independent type registries share a sparse, house-local bit vector.
static int ReverseKey(TechnoTypeClass const &type)
{
    const int id = type.Fetch_Heap_ID();
    if (id < 0 || id >= INT_MAX / 4) return -1;
    switch (type.Fetch_RTTI()) {
        case RTTI_INFANTRYTYPE: return 4 * id;
        case RTTI_UNITTYPE: return 4 * id + 1;
        case RTTI_AIRCRAFTTYPE: return 4 * id + 2;
        case RTTI_BUILDINGTYPE: return 4 * id + 3;
        default: return -1;
    }
}

bool Reversed(HouseClass const &owner, TechnoTypeClass const &type)
{
    if (!owner.ReversedTypes.Count()) return false;
    const int key = ReverseKey(type);
    return key >= 0 && key / 32 < owner.ReversedTypes.Count() && (owner.ReversedTypes[key / 32] & Bit(key & 31));
}

bool Reverse(BuildingClass const &building, TechnoTypeClass const &victim)
{
    const auto kind = victim.Fetch_RTTI();
    if (!building.House || !building.Class || !building.Class->Grinding ||
        !building.Class->Requirements.ReverseVictims || !victim.Requirements.Reversible ||
        (kind != RTTI_UNITTYPE && kind != RTTI_INFANTRYTYPE)) return false;
    if (!Reverse(*building.House,victim)) return false;
    if (building.Tag) AresTriggers::Reverse(const_cast<BuildingClass &>(building), victim);
    return true;
}

bool Reverse(HouseClass &owner, TechnoTypeClass const &victim)
{
    if (!victim.Requirements.Reversible) return false;
    const auto kind=victim.Fetch_RTTI();
    const auto &target = victim.Requirements.ReversedAs ? *victim.Requirements.ReversedAs : victim;
    const int key = ReverseKey(target);
    if (key < 0 || Reversed(owner, target)) return false;
    auto &bits = owner.ReversedTypes;
    if (bits.Length() <= key / 32 && !bits.Resize(key / 32 + 1)) return false;
    while (bits.Count() <= key / 32) if (!bits.Add(0u)) return false;
    bits[key / 32] |= Bit(key & 31);
    owner.Production_Status_Changed();
    if (owner.Is_Player_Control()) {
        if (kind==RTTI_UNITTYPE || kind==RTTI_INFANTRYTYPE)
            VoxClass::Play(kind == RTTI_UNITTYPE ? "EVA_ReverseEngineeredVehicle" : "EVA_ReverseEngineeredInfantry", -1, -1);
        VoxClass::Play("EVA_NewTechnologyAcquired", -1, -1);
    }
    return true;
}

void Undo(HouseClass &owner)
{
    if (!owner.ReversedTypes.Count()) return;
    owner.ReversedTypes.Clear();
    owner.Production_Status_Changed();
    if (owner.Is_Player_Control()) VoxClass::Play("EVA_TechnologyStolen", -1, -1);
}

unsigned NativePlans(HouseTypeClass const *country)
{
    if (!country) return 0;
    const int parent = country->ParentCountry.Buffer[0] ? HouseTypeClass::From_Name(country->ParentCountry) : -1;
    return Bit(parent >= 0 ? parent : int(country->House));
}

Provider Source(BuildingClass const &building, int slot)
{
    const bool all = building.Class->Requirements.AllPlans;
    if (!all && slot < 0) return {};
    auto *owner = building.InitialOwner;
    if (!owner || !owner->Class || !Bit(owner->Class->House)) return {};
    return {int(owner->Class->House), all};
}

void OwnerPlans::Adjust(Provider source, int slot, bool add)
{
    auto change = [&](int category) {
        auto &count = Sources[category][source.Country];
        const unsigned bit = Bit(source.Country);
        if (add) { if (!count++) Masks[category] |= bit; }
        else if (count && !--count) Masks[category] &= ~bit;
    };
    if (source.All) change(8);
    else if (slot >= 0) change(slot);
}

void Capture(BuildingClass const &building, HouseClass &owner)
{
    if (!building.InitialOwner || !building.InitialOwner->Class) return;
    bool permanent = building.Class->Requirements.Permanent;
    for (int i = 0; !permanent && i < building.UpgradeLevel && i < BUILDING_UPGRADE_MAX; ++i)
        if (building.Upgrades[i]) permanent = building.Upgrades[i]->Requirements.Permanent;
    if (permanent) {
        owner.PermanentPlans |= Bit(building.InitialOwner->Class->House);
        owner.Production_Status_Changed();
    }
}

bool FactoryAllowed(HouseClass const &owner, TechnoTypeClass const &type)
{
    const auto &cfg = type.Requirements;
    if (!(cfg.Owners | cfg.Forbidden)) return true;
    const auto kind = GameExtensions::Airport::Kind(type);
    if (kind == RTTI_BUILDINGTYPE && !owner.Is_Human_Player()) return true;
    const unsigned allowed = (cfg.Owners ? cfg.Owners : ~0u) & ~cfg.Forbidden;
    if (allowed & owner.PermanentPlans) return true;
    return (allowed & (BuildingIndex::FactoryCountries(&owner, kind, false) |
                       BuildingIndex::FactoryCountries(&owner, kind, true) |
                       GameExtensions::Counters::VirtualFactoryPlans(owner,kind,false) |
                       GameExtensions::Counters::VirtualFactoryPlans(owner,kind,true))) != 0;
}
}

namespace YR::Common::Production {
Reason Prerequisites(HouseClass const &owner, TechnoTypeClass const &type)
{
    if (!YR::Common::OnSimulationThread()) return Reason::Restricted;
    return GameExtensions::ProductionAllowed(owner, type) && AresRequirements::Matches(owner, type, nullptr, 0)
        ? Reason::Allowed : Reason::MissingPrerequisite;
}

Reason Build(HouseClass const &owner, TechnoTypeClass const &type, bool includeInProgress)
{
    if (!YR::Common::OnSimulationThread()) return Reason::Restricted;
    const int result = owner.Can_Build(&type, false, includeInProgress);
    return result > 0 ? Reason::Allowed : result < 0 ? Reason::AtLimit : Reason::Restricted;
}

Reason Limit(HouseClass &owner, TechnoTypeClass const &type)
{
    if (!YR::Common::OnSimulationThread()) return Reason::Restricted;
    return owner.FUN_0050B370(&type) ? Reason::QueueLimit : Reason::Allowed;
}

Producer FindProducer(HouseClass &owner, TechnoTypeClass const &type, FactoryUse use)
{
    if (!YR::Common::OnSimulationThread()) return {nullptr, Reason::Restricted};
    const auto kind = type.Fetch_RTTI();
    const bool naval = kind == RTTI_UNITTYPE && type.Naval;
    const bool explicitSites = (kind == RTTI_UNITTYPE || kind == RTTI_INFANTRYTYPE) &&
        type.ProductionRules.BuiltAt.Any();
    const int ownable = owner.IsHuman ? 0 : type.Get_Ownable();
    BuildingClass *site = nullptr;
    // Only this owner's matching production lane, in house order. Live power,
    // queued sale and leader changes can disqualify any number of candidates.
    const auto lane = GameExtensions::Airport::Kind(type);
    for (std::uint64_t token = 0; auto candidate = BuildingIndex::NextFactory(&owner, lane, naval, token);) {
        token = candidate.Token;
        auto *factory = candidate.Building;
        if (factory->House != &owner || factory->IsInLimbo || !factory->IsActive ||
            factory->Mission == MISSION_DECONSTRUCTION || factory->MissionQueue == MISSION_DECONSTRUCTION ||
            GameExtensions::Lines::Replaces(*factory,type) ||
            (!owner.IsHuman && !(factory->Class->Get_Ownable() & ownable)) ||
            !GameExtensions::Airport::Allows(*factory,type) || !AresFactories::Allows(*factory->Class, type)) continue;
        if (use == FactoryUse::Sidebar) {
            if (!factory->IsOn || factory->EMPLockRemaining) continue;
            // Forced mode only checks the house-wide owned or lifetime cap.
            if (!site && owner.Can_Build(&type, true, true) <= 0) return {nullptr, Reason::AtLimit};
        }
        site = factory;
        if (explicitSites || site->IsLeader) break;
    }
    return {site, site ? Reason::Allowed : Reason::NoFactory};
}

bool CameoPreview(HouseClass& owner,TechnoTypeClass const& type) {
    const auto* rule=GameExtensions::RuleViews::Type(&type);
    if (!rule || !rule->cameo_always || owner.Check_Build_Options(&type,false,true,false,true)<=0) return false;
    if (owner.Class && unsigned(owner.Class->House)<32 &&
        (rule->cameo_required_houses & type.Get_Ownable() & (1u<<unsigned(owner.Class->House)))) return true;
    // Only explicit override types, resolved once at bind; each ownership count is O(1).
    for (const auto* other:rule->cameo_overrides) if (YR::Common::TriggerCount(owner,*other)>0) return true;
    return false;
}
Reason Visible(HouseClass &owner, TechnoTypeClass const &type)
{
    const auto producer = FindProducer(owner, type, FactoryUse::Visibility);
    // The sidebar keeps a capped item visible, including an order in progress.
    if (!producer.Site) return producer.Status;
    const auto result=Build(*producer.Site->House,type,true);
    return result==Reason::Restricted && CameoPreview(owner,type) ? Reason::Allowed:result;
}

Reason Sidebar(HouseClass &owner, TechnoTypeClass const &type, bool buildingBusy)
{
    if (!YR::Common::OnSimulationThread()) return Reason::Restricted;
    if (type.Fetch_RTTI() == RTTI_BUILDINGTYPE) {
        if (!GameExtensions::QueueBuildings()) {
            if (buildingBusy) return Reason::BuildingBusy;
        } else {
            const int lane = static_cast<BuildingTypeClass const&>(type).BuildCat;
            auto* factory = owner.Fetch_Factory(RTTI_BUILDINGTYPE,type.Naval,lane);
            if (factory && factory->Has_Completed() && !factory->Is_Currently_Producing(&type))
                return Reason::BuildingBusy;
        }
    }
    const auto producer = FindProducer(owner, type, FactoryUse::Sidebar);
    if (!producer.Site) return producer.Status;
    const auto build = Build(owner, type, false);
    return build == Reason::Allowed ? Limit(owner, type) : build;
}
}

bool AresRequirements::Satisfied(HouseClass const &owner, TechnoTypeClass const &type,
    DynamicVectorClass<BuildingTypeClass const *> const *planned, int count)
{
    using namespace YR::Common::Production;
    return planned ? Matches(owner, type, planned, count) : Prerequisites(owner, type) == Reason::Allowed;
}
